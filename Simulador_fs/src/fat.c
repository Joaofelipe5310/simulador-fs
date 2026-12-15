#include "fat.h"
#include <stdlib.h>

void fat_init(SistemaFAT *fs, int total_clusters, int tam_cluster_bytes) {
    disco_init(&fs->disco, total_clusters, tam_cluster_bytes);
    fs->tabela = (int *)malloc((size_t)total_clusters * sizeof(int));
    for (int i = 0; i < total_clusters; i++) {
        fs->tabela[i] = FAT_LIVRE;
    }
    for (int i = 0; i < MAX_ARQUIVOS; i++) {
        fs->primeiro_cluster[i] = FAT_LIVRE;
        fs->tamanho_bytes[i] = 0;
        fs->ativo[i] = 0;
    }
}

void fat_free(SistemaFAT *fs) {
    disco_free(&fs->disco);
    if (fs->tabela) {
        free(fs->tabela);
        fs->tabela = NULL;
    }
}

static int alocar_clusters_fat(SistemaFAT *fs, int qtd, int *primeiro_out, int *ultimo_out) {
    if (qtd <= 0) {
        *primeiro_out = FAT_FIM;
        *ultimo_out = FAT_FIM;
        return 1;
    }
    int livres = fs->disco.total_clusters - disco_ocupados(&fs->disco);
    if (livres < qtd) return 0;

    int prev = -1;
    int alocados = 0;
    for (int i = 0; i < fs->disco.total_clusters && alocados < qtd; i++) {
        if (!fs->disco.bitmap[i]) {
            fs->disco.bitmap[i] = 1;
            fs->tabela[i] = FAT_FIM;
            if (prev == -1) {
                *primeiro_out = i;
            } else {
                fs->tabela[prev] = i;
            }
            prev = i;
            alocados++;
        }
    }
    *ultimo_out = prev;
    return 1;
}

int fat_criar(SistemaFAT *fs, int id, int64_t bytes) {
    if (id < 0 || id >= MAX_ARQUIVOS || fs->ativo[id]) return 0;
    int64_t csize = fs->disco.tam_cluster_bytes;
    int clusters_nec = (bytes <= 0) ? 1 : (int)((bytes + csize - 1) / csize);

    int prim = FAT_FIM, ult = FAT_FIM;
    if (!alocar_clusters_fat(fs, clusters_nec, &prim, &ult)) return 0;

    fs->ativo[id] = 1;
    fs->primeiro_cluster[id] = prim;
    fs->tamanho_bytes[id] = bytes;
    return 1;
}

int fat_aumentar(SistemaFAT *fs, int id, int64_t bytes_adicionais) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->ativo[id] || bytes_adicionais <= 0) return 0;
    int64_t csize = fs->disco.tam_cluster_bytes;
    int64_t novo_tam = fs->tamanho_bytes[id] + bytes_adicionais;
    int antigos = (fs->tamanho_bytes[id] <= 0) ? 1 : (int)((fs->tamanho_bytes[id] + csize - 1) / csize);
    int novos = (int)((novo_tam + csize - 1) / csize);
    int extras = novos - antigos;

    if (extras > 0) {
        int prim = FAT_FIM, ult = FAT_FIM;
        if (!alocar_clusters_fat(fs, extras, &prim, &ult)) return 0;
        int cur = fs->primeiro_cluster[id];
        if (cur < 0) {
            fs->primeiro_cluster[id] = prim;
        } else {
            while (fs->tabela[cur] != FAT_FIM && fs->tabela[cur] >= 0) {
                cur = fs->tabela[cur];
            }
            fs->tabela[cur] = prim;
        }
    }
    fs->tamanho_bytes[id] = novo_tam;
    return 1;
}

void fat_remover(SistemaFAT *fs, int id) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->ativo[id]) return;
    int cur = fs->primeiro_cluster[id];
    while (cur >= 0 && cur < fs->disco.total_clusters) {
        int prox = fs->tabela[cur];
        fs->tabela[cur] = FAT_LIVRE;
        fs->disco.bitmap[cur] = 0;
        if (prox == FAT_FIM) break;
        cur = prox;
    }
    fs->primeiro_cluster[id] = FAT_LIVRE;
    fs->tamanho_bytes[id] = 0;
    fs->ativo[id] = 0;
}

MetricasSistema fat_metricas(const SistemaFAT *fs) {
    MetricasSistema m = {0};
    int ativos = 0;
    double soma_frag_int = 0.0;
    double soma_frags = 0.0;
    int arq_fragmentados = 0;
    double soma_saltos = 0.0;

    int64_t csize = fs->disco.tam_cluster_bytes;

    for (int id = 0; id < MAX_ARQUIVOS; id++) {
        if (!fs->ativo[id]) continue;
        ativos++;
        int64_t tam = fs->tamanho_bytes[id];
        int clusters = (tam <= 0) ? 1 : (int)((tam + csize - 1) / csize);
        int64_t alocado = (int64_t)clusters * csize;
        soma_frag_int += (double)(alocado - tam);

        int cur = fs->primeiro_cluster[id];
        int trechos = 0;
        int prev = -2;
        while (cur >= 0 && cur < fs->disco.total_clusters) {
            if (prev == -2 || cur != prev + 1) {
                trechos++;
            }
            prev = cur;
            int prox = fs->tabela[cur];
            if (prox == FAT_FIM) break;
            cur = prox;
        }
        if (trechos <= 0) trechos = 1;
        soma_frags += trechos;
        if (trechos > 1) arq_fragmentados++;
        soma_saltos += (trechos - 1);
    }

    if (ativos > 0) {
        m.frag_interna_media = soma_frag_int / ativos;
        m.fragmentos_por_arquivo = soma_frags / ativos;
        m.perc_arquivos_fragmentados = (100.0 * arq_fragmentados) / ativos;
        m.saltos_leitura_medio = soma_saltos / ativos;
    }
    m.metadados_kib = ((double)fs->disco.total_clusters * 4.0 + (double)ativos * 32.0) / 1024.0;
    return m;
}
