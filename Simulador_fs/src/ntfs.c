#include "ntfs.h"
#include <string.h>

void ntfs_init(SistemaNTFS *fs, int total_clusters, int tam_cluster_bytes) {
    disco_init(&fs->disco, total_clusters, tam_cluster_bytes);
    int64_t bytes_mft = (int64_t)((double)(total_clusters * (int64_t)tam_cluster_bytes) * 0.125);
    fs->clusters_mft_reservados = (int)((bytes_mft + tam_cluster_bytes - 1) / tam_cluster_bytes);
    for (int i = 0; i < fs->clusters_mft_reservados && i < total_clusters; i++) {
        fs->disco.bitmap[i] = 1;
    }
    memset(fs->mft, 0, sizeof(fs->mft));
}

void ntfs_free(SistemaNTFS *fs) {
    disco_free(&fs->disco);
}

static int alocar_best_fit_runs(SistemaNTFS *fs, RegistroMFT *reg, int clusters_nec) {
    int total = fs->disco.total_clusters;
    int livres = total - disco_ocupados(&fs->disco);
    if (livres < clusters_nec) return 0;

    int best_ini = -1, best_len = total + 1;
    int i = fs->clusters_mft_reservados;
    while (i < total) {
        if (!fs->disco.bitmap[i]) {
            int j = i;
            while (j < total && !fs->disco.bitmap[j]) j++;
            int len = j - i;
            if (len >= clusters_nec && len < best_len) {
                best_len = len;
                best_ini = i;
            }
            i = j;
        } else {
            i++;
        }
    }

    if (best_ini != -1) {
        for (int k = 0; k < clusters_nec; k++) fs->disco.bitmap[best_ini + k] = 1;
        if (reg->num_runs > 0 && reg->runs[reg->num_runs - 1].inicio + reg->runs[reg->num_runs - 1].tamanho == best_ini) {
            reg->runs[reg->num_runs - 1].tamanho += clusters_nec;
        } else if (reg->num_runs < MAX_RUNS) {
            reg->runs[reg->num_runs].inicio = best_ini;
            reg->runs[reg->num_runs].tamanho = clusters_nec;
            reg->num_runs++;
        }
        return 1;
    }

    int faltam = clusters_nec;
    i = fs->clusters_mft_reservados;
    while (i < total && faltam > 0) {
        if (!fs->disco.bitmap[i]) {
            int j = i;
            while (j < total && !fs->disco.bitmap[j] && (j - i) < faltam) j++;
            int len = j - i;
            for (int k = 0; k < len; k++) fs->disco.bitmap[i + k] = 1;
            if (reg->num_runs > 0 && reg->runs[reg->num_runs - 1].inicio + reg->runs[reg->num_runs - 1].tamanho == i) {
                reg->runs[reg->num_runs - 1].tamanho += len;
            } else if (reg->num_runs < MAX_RUNS) {
                reg->runs[reg->num_runs].inicio = i;
                reg->runs[reg->num_runs].tamanho = len;
                reg->num_runs++;
            }
            faltam -= len;
            i = j;
        } else {
            i++;
        }
    }
    return (faltam == 0);
}

int ntfs_criar(SistemaNTFS *fs, int id, int64_t bytes) {
    if (id < 0 || id >= MAX_ARQUIVOS || fs->mft[id].usado) return 0;
    RegistroMFT *reg = &fs->mft[id];
    memset(reg, 0, sizeof(RegistroMFT));

    if (bytes <= NTFS_LIMITE_RESIDENTE) {
        reg->usado = 1;
        reg->residente = 1;
        reg->tamanho_bytes = bytes;
        reg->num_runs = 0;
        return 1;
    }

    int64_t csize = fs->disco.tam_cluster_bytes;
    int clusters_nec = (int)((bytes + csize - 1) / csize);
    if (!alocar_best_fit_runs(fs, reg, clusters_nec)) return 0;

    reg->usado = 1;
    reg->residente = 0;
    reg->tamanho_bytes = bytes;
    return 1;
}

int ntfs_aumentar(SistemaNTFS *fs, int id, int64_t bytes_adicionais) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->mft[id].usado || bytes_adicionais <= 0) return 0;
    RegistroMFT *reg = &fs->mft[id];
    int64_t csize = fs->disco.tam_cluster_bytes;
    int64_t novo_tam = reg->tamanho_bytes + bytes_adicionais;

    if (reg->residente) {
        if (novo_tam <= NTFS_LIMITE_RESIDENTE) {
            reg->tamanho_bytes = novo_tam;
            return 1;
        }
        int clusters_nec = (int)((novo_tam + csize - 1) / csize);
        if (!alocar_best_fit_runs(fs, reg, clusters_nec)) return 0;
        reg->residente = 0;
        reg->tamanho_bytes = novo_tam;
        return 1;
    }

    int antigos = (int)((reg->tamanho_bytes + csize - 1) / csize);
    int novos = (int)((novo_tam + csize - 1) / csize);
    int extras = novos - antigos;

    if (extras > 0) {
        int contiguo_ok = 0;
        if (reg->num_runs > 0) {
            RunNTFS *ult = &reg->runs[reg->num_runs - 1];
            int fim_ult = ult->inicio + ult->tamanho;
            if (fim_ult + extras <= fs->disco.total_clusters) {
                contiguo_ok = 1;
                for (int k = 0; k < extras; k++) {
                    if (fs->disco.bitmap[fim_ult + k]) {
                        contiguo_ok = 0;
                        break;
                    }
                }
                if (contiguo_ok) {
                    for (int k = 0; k < extras; k++) fs->disco.bitmap[fim_ult + k] = 1;
                    ult->tamanho += extras;
                }
            }
        }
        if (!contiguo_ok) {
            if (!alocar_best_fit_runs(fs, reg, extras)) return 0;
        }
    }

    reg->tamanho_bytes = novo_tam;
    return 1;
}

void ntfs_remover(SistemaNTFS *fs, int id) {
    if (id < 0 || id >= MAX_ARQUIVOS || !fs->mft[id].usado) return;
    RegistroMFT *reg = &fs->mft[id];
    if (!reg->residente) {
        for (int r = 0; r < reg->num_runs; r++) {
            for (int k = 0; k < reg->runs[r].tamanho; k++) {
                int idx = reg->runs[r].inicio + k;
                if (idx >= fs->clusters_mft_reservados && idx < fs->disco.total_clusters) {
                    fs->disco.bitmap[idx] = 0;
                }
            }
        }
    }
    memset(reg, 0, sizeof(RegistroMFT));
}

MetricasSistema ntfs_metricas(const SistemaNTFS *fs) {
    MetricasSistema m = {0};
    int ativos = 0;
    double soma_frag_int = 0.0;
    double soma_frags = 0.0;
    int arq_fragmentados = 0;
    double soma_saltos = 0.0;

    int64_t csize = fs->disco.tam_cluster_bytes;

    for (int id = 0; id < MAX_ARQUIVOS; id++) {
        const RegistroMFT *reg = &fs->mft[id];
        if (!reg->usado) continue;
        ativos++;

        if (reg->residente) {
            soma_frag_int += 0.0;
            soma_frags += 1.0;
            soma_saltos += 0.0;
        } else {
            int clusters = (int)((reg->tamanho_bytes + csize - 1) / csize);
            int64_t alocado = (int64_t)clusters * csize;
            soma_frag_int += (double)(alocado - reg->tamanho_bytes);

            int trechos = (reg->num_runs > 0) ? reg->num_runs : 1;
            soma_frags += trechos;
            if (trechos > 1) arq_fragmentados++;
            soma_saltos += (trechos - 1);
        }
    }

    if (ativos > 0) {
        m.frag_interna_media = soma_frag_int / ativos;
        m.fragmentos_por_arquivo = soma_frags / ativos;
        m.perc_arquivos_fragmentados = (100.0 * arq_fragmentados) / ativos;
        m.saltos_leitura_medio = soma_saltos / ativos;
    }
    m.metadados_kib = ((double)fs->clusters_mft_reservados * (double)csize) / 1024.0;
    return m;
}
