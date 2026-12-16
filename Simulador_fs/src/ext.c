#include "ext.h"
#include <stdlib.h>
#include <string.h>

static int calcular_blocos_ponteiros(int num_dados, int p) {
    if (num_dados <= EXT_DIRETOS) return 0;
    int rem = num_dados - EXT_DIRETOS;
    int meta = 0;

    int n1 = (rem < p) ? rem : p;
    meta += 1;
    rem -= n1;
    if (rem <= 0) return meta;

    int cap2 = p * p;
    int n2 = (rem < cap2) ? rem : cap2;
    meta += 1 + (n2 + p - 1) / p;
    rem -= n2;
    if (rem <= 0) return meta;

    int n3 = rem;
    int l2 = (n3 + p - 1) / p;
    int l1 = (l2 + p - 1) / p;
    meta += 1 + l1 + l2;
    return meta;
}

void ext_init(SistemaEXT *fs, int total_clusters, int tam_cluster_bytes) {
    disco_init(&fs->disco, total_clusters, tam_cluster_bytes);
    fs->num_grupos = (total_clusters + EXT_CLUSTERS_POR_GRUPO - 1) / EXT_CLUSTERS_POR_GRUPO;
    for (int i = 0; i < MAX_ARQUIVOS; i++) {
        memset(&fs->inodes[i], 0, sizeof(InodeEXT));
        for (int j = 0; j < EXT_DIRETOS; j++) fs->inodes[i].diretos[j] = -1;
        fs->inodes[i].indireto_simples = -1;
        fs->inodes[i].indireto_duplo = -1;
        fs->inodes[i].indireto_triplo = -1;
    }
}

void ext_free(SistemaEXT *fs) {
    disco_free(&fs->disco);
    for (int i = 0; i < MAX_ARQUIVOS; i++) {
        if (fs->inodes[i].lista_blocos) {
            free(fs->inodes[i].lista_blocos);
            fs->inodes[i].lista_blocos = NULL;
        }
        if (fs->inodes[i].meta_lista) {
            free(fs->inodes[i].meta_lista);
            fs->inodes[i].meta_lista = NULL;
        }
    }
}

static int alocar_um_cluster_grupo(SistemaEXT *fs, int grupo_pref) {
    int total = fs->disco.total_clusters;
    int g_ini = (grupo_pref % fs->num_grupos) * EXT_CLUSTERS_POR_GRUPO;
    int g_fim = g_ini + EXT_CLUSTERS_POR_GRUPO;
    if (g_fim > total) g_fim = total;

    for (int i = g_ini; i < g_fim; i++) {
        if (!fs->disco.bitmap[i]) {
            fs->disco.bitmap[i] = 1;
            return i;
        }
    }
    for (int i = 0; i < total; i++) {
        if (!fs->disco.bitmap[i]) {
            fs->disco.bitmap[i] = 1;
            return i;
        }
    }
    return -1;
}

static int alocar_contiguo_preferencial(SistemaEXT *fs, int qtd, int grupo_pref, int ultimo_bloco, int *dest) {
    int total = fs->disco.total_clusters;
    int livres = total - disco_ocupados(&fs->disco);
    if (livres < qtd) return 0;

    int alocados = 0;

    if (ultimo_bloco >= 0) {
        int pos = ultimo_bloco + 1;
        while (pos < total && alocados < qtd && !fs->disco.bitmap[pos]) {
            fs->disco.bitmap[pos] = 1;
            dest[alocados++] = pos;
            pos++;
        }
    }

    int g_ini = (grupo_pref % fs->num_grupos) * EXT_CLUSTERS_POR_GRUPO;
    int g_fim = g_ini + EXT_CLUSTERS_POR_GRUPO;
    if (g_fim > total) g_fim = total;

    while (alocados < qtd) {
        int faltam = qtd - alocados;
        int best_ini = -1, best_len = 0;

        int i = g_ini;
        while (i < g_fim) {
            if (!fs->disco.bitmap[i]) {
                int j = i;
                while (j < g_fim && !fs->disco.bitmap[j] && (j - i) < faltam) j++;
                if ((j - i) > best_len) {
                    best_len = j - i;
                    best_ini = i;
                }
                i = j;
            } else {
                i++;
            }
        }

        if (best_len == 0) {
            i = 0;
            while (i < total) {
                if (!fs->disco.bitmap[i]) {
                    int j = i;
                    while (j < total && !fs->disco.bitmap[j] && (j - i) < faltam) j++;
                    if ((j - i) > best_len) {
                        best_len = j - i;
                        best_ini = i;
                    }
                    i = j;
                } else {
                    i++;
                }
            }
        }

        for (int k = 0; k < best_len; k++) {
            fs->disco.bitmap[best_ini + k] = 1;
            dest[alocados++] = best_ini + k;
        }
    }
    return 1;
}

static void sincronizar_ponteiros_inode(SistemaEXT *fs, InodeEXT *in, int novos_meta, int antigos_meta) {
    int diff = novos_meta - antigos_meta;
    for (int k = 0; k < diff; k++) {
        int c = alocar_um_cluster_grupo(fs, in->grupo);
        if (c >= 0) {
            if (in->meta_qtd >= in->meta_cap) {
                int nova_cap = (in->meta_cap == 0) ? 4 : in->meta_cap * 2;
                int *nl = (int *)realloc(in->meta_lista, (size_t)nova_cap * sizeof(int));
                if (nl) {
                    in->meta_lista = nl;
                    in->meta_cap = nova_cap;
                }
            }
            if (in->meta_qtd < in->meta_cap) {
                in->meta_lista[in->meta_qtd++] = c;
            }
            if (in->indireto_simples == -1) in->indireto_simples = c;
            else if (in->indireto_duplo == -1 && in->num_blocos_dados > EXT_DIRETOS + (fs->disco.tam_cluster_bytes / TAM_PONTEIRO)) in->indireto_duplo = c;
            else if (in->indireto_triplo == -1 && novos_meta > 2) in->indireto_triplo = c;
        }
    }
    for (int i = 0; i < EXT_DIRETOS; i++) {
        in->diretos[i] = (i < in->num_blocos_dados) ? in->lista_blocos[i] : -1;
    }
    in->blocos_ponteiros = novos_meta;
}

int ext_criar(SistemaEXT *fs, int id, int64_t bytes) {
    if (id < 0 || id >= MAX_ARQUIVOS || fs->inodes[id].usado) return 0;
    int64_t csize = fs->disco.tam_cluster_bytes;
    int p = (int)(csize / TAM_PONTEIRO);
    int num_dados = (bytes <= 0) ? 1 : (int)((bytes + csize - 1) / csize);
    int num_meta = calcular_blocos_ponteiros(num_dados, p);

    int livres = fs->disco.total_clusters - disco_ocupados(&fs->disco);
    if (livres < num_dados + num_meta) return 0;

    InodeEXT *in = &fs->inodes[id];
    in->grupo = id % fs->num_grupos;
    in->lista_blocos = (int *)malloc((size_t)num_dados * sizeof(int));
    in->cap_lista = num_dados;

    if (!alocar_contiguo_preferencial(fs, num_dados, in->grupo, -1, in->lista_blocos)) {
        free(in->lista_blocos);
        in->lista_blocos = NULL;
        return 0;
    }

    in->usado = 1;
    in->tamanho_bytes = bytes;
    in->num_blocos_dados = num_dados;
    sincronizar_ponteiros_inode(fs, in, num_meta, 0);
    return 1;
}

int ext_aumentar(SistemaEXT *fs, int id, int64_t bytes_adicionais) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->inodes[id].usado || bytes_adicionais <= 0) return 0;
    InodeEXT *in = &fs->inodes[id];
    int64_t csize = fs->disco.tam_cluster_bytes;
    int p = (int)(csize / TAM_PONTEIRO);

    int64_t novo_tam = in->tamanho_bytes + bytes_adicionais;
    int novos_dados = (int)((novo_tam + csize - 1) / csize);
    int extras_dados = novos_dados - in->num_blocos_dados;
    int novos_meta = calcular_blocos_ponteiros(novos_dados, p);
    int extras_meta = novos_meta - in->blocos_ponteiros;

    if (extras_dados + extras_meta > 0) {
        int livres = fs->disco.total_clusters - disco_ocupados(&fs->disco);
        if (livres < extras_dados + extras_meta) return 0;

        if (extras_dados > 0) {
            int *novo_arr = (int *)realloc(in->lista_blocos, (size_t)novos_dados * sizeof(int));
            if (!novo_arr) return 0;
            in->lista_blocos = novo_arr;
            in->cap_lista = novos_dados;

            int ult = (in->num_blocos_dados > 0) ? in->lista_blocos[in->num_blocos_dados - 1] : -1;
            alocar_contiguo_preferencial(fs, extras_dados, in->grupo, ult, &in->lista_blocos[in->num_blocos_dados]);
        }

        int ant_meta = in->blocos_ponteiros;
        in->num_blocos_dados = novos_dados;
        sincronizar_ponteiros_inode(fs, in, novos_meta, ant_meta);
    }

    in->tamanho_bytes = novo_tam;
    return 1;
}

void ext_remover(SistemaEXT *fs, int id) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->inodes[id].usado) return;
    InodeEXT *in = &fs->inodes[id];

    for (int i = 0; i < in->num_blocos_dados; i++) {
        int b = in->lista_blocos[i];
        if (b >= 0 && b < fs->disco.total_clusters) {
            fs->disco.bitmap[b] = 0;
        }
    }
    for (int i = 0; i < in->meta_qtd; i++) {
        int b = in->meta_lista[i];
        if (b >= 0 && b < fs->disco.total_clusters) {
            fs->disco.bitmap[b] = 0;
        }
    }
    free(in->meta_lista);

    free(in->lista_blocos);
    memset(in, 0, sizeof(InodeEXT));
    for (int j = 0; j < EXT_DIRETOS; j++) in->diretos[j] = -1;
    in->indireto_simples = -1;
    in->indireto_duplo = -1;
    in->indireto_triplo = -1;
}

MetricasSistema ext_metricas(const SistemaEXT *fs) {
    MetricasSistema m = {0};
    int ativos = 0;
    double soma_frag_int = 0.0;
    double soma_frags = 0.0;
    int arq_fragmentados = 0;
    double soma_saltos = 0.0;
    int total_blocos_indiretos = 0;

    int64_t csize = fs->disco.tam_cluster_bytes;

    for (int id = 0; id < MAX_ARQUIVOS; id++) {
        const InodeEXT *in = &fs->inodes[id];
        if (!in->usado) continue;
        ativos++;

        int64_t alocado = (int64_t)in->num_blocos_dados * csize;
        soma_frag_int += (double)(alocado - in->tamanho_bytes);

        int trechos = 1;
        for (int i = 1; i < in->num_blocos_dados; i++) {
            if (in->lista_blocos[i] != in->lista_blocos[i - 1] + 1) {
                trechos++;
            }
        }
        soma_frags += trechos;
        if (trechos > 1) arq_fragmentados++;

        int saltos_totais = (trechos - 1) + in->blocos_ponteiros;
        soma_saltos += saltos_totais;
        total_blocos_indiretos += in->blocos_ponteiros;
    }

    if (ativos > 0) {
        m.frag_interna_media = soma_frag_int / ativos;
        m.fragmentos_por_arquivo = soma_frags / ativos;
        m.perc_arquivos_fragmentados = (100.0 * arq_fragmentados) / ativos;
        m.saltos_leitura_medio = soma_saltos / ativos;
    }

    double bytes_inodes = (double)MAX_ARQUIVOS * EXT_INODE_BYTES;
    double bytes_indiretos = (double)total_blocos_indiretos * (double)csize;
    double bytes_bitmaps = (double)fs->disco.total_clusters / 8.0;
    m.metadados_kib = (bytes_inodes + bytes_indiretos + bytes_bitmaps) / 1024.0;
    return m;
}
