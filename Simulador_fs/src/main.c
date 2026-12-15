#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include "simulador.h"
#include "fat.h"
#include "ext.h"
#include "ntfs.h"

#define NUM_SEMENTES 10
#define CLUSTERS_BASE 4096
#define CLUSTER_BYTES_BASE 4096

static uint64_t rng_state = 1;

static void rng_seed(uint64_t s) {
    rng_state = s ? s : 1;
}

static uint32_t rng_next(void) {
    rng_state = rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(rng_state >> 32);
}

static double rng_uniform(void) {
    return (double)rng_next() / 4294967296.0;
}

static int64_t gerar_tamanho_arquivo(void) {
    double u = rng_uniform();
    if (u < 0.30) {
        return 128 + (int64_t)(rng_uniform() * 560.0);
    } else if (u < 0.80) {
        return 2048 + (int64_t)(rng_uniform() * 63488.0);
    } else {
        return 131072 + (int64_t)(rng_uniform() * 1400000.0);
    }
}

typedef struct {
    MetricasSistema fat;
    MetricasSistema ext;
    MetricasSistema ntfs;
} ResultadoSemente;

static ResultadoSemente executar_semente(uint64_t semente, int total_clusters, int tam_cluster, double ocupacao_alvo) {
    rng_seed(semente);

    SistemaFAT *fat = (SistemaFAT *)calloc(1, sizeof(SistemaFAT));
    SistemaEXT *ext = (SistemaEXT *)calloc(1, sizeof(SistemaEXT));
    SistemaNTFS *ntfs = (SistemaNTFS *)calloc(1, sizeof(SistemaNTFS));

    fat_init(fat, total_clusters, tam_cluster);
    ext_init(ext, total_clusters, tam_cluster);
    ntfs_init(ntfs, total_clusters, tam_cluster);

    int vivos[MAX_ARQUIVOS];
    int qtd_vivos = 0;
    int prox_id = 0;

    int max_ops = 4000;
    for (int step = 0; step < max_ops && prox_id < MAX_ARQUIVOS; step++) {
        double oc_ext = disco_taxa_ocupacao(&ext->disco);
        double oc_fat = disco_taxa_ocupacao(&fat->disco);
        double oc_atual = (oc_ext > oc_fat) ? oc_ext : oc_fat;

        if (oc_atual >= ocupacao_alvo && step > 300) {
            if (qtd_vivos > 10 && rng_uniform() < 0.45) {
                int idx = (int)(rng_uniform() * qtd_vivos);
                int id_rem = vivos[idx];
                fat_remover(fat, id_rem);
                ext_remover(ext, id_rem);
                ntfs_remover(ntfs, id_rem);
                vivos[idx] = vivos[--qtd_vivos];
                continue;
            }
        }

        double r = rng_uniform();
        if (qtd_vivos == 0 || r < 0.55) {
            int id = prox_id++;
            int64_t tam = gerar_tamanho_arquivo();
            int ok1 = fat_criar(fat, id, tam);
            int ok2 = ext_criar(ext, id, tam);
            int ok3 = ntfs_criar(ntfs, id, tam);
            if (ok1 || ok2 || ok3) {
                vivos[qtd_vivos++] = id;
            }
        } else if (r < 0.80) {
            int idx = (int)(rng_uniform() * qtd_vivos);
            int id_grow = vivos[idx];
            int64_t delta = 1024 + (int64_t)(rng_uniform() * 32768.0);
            fat_aumentar(fat, id_grow, delta);
            ext_aumentar(ext, id_grow, delta);
            ntfs_aumentar(ntfs, id_grow, delta);
        } else {
            int idx = (int)(rng_uniform() * qtd_vivos);
            int id_rem = vivos[idx];
            fat_remover(fat, id_rem);
            ext_remover(ext, id_rem);
            ntfs_remover(ntfs, id_rem);
            vivos[idx] = vivos[--qtd_vivos];
        }

        if (oc_atual >= ocupacao_alvo && step > 1200) {
            break;
        }
    }

    ResultadoSemente res;
    res.fat = fat_metricas(fat);
    res.ext = ext_metricas(ext);
    res.ntfs = ntfs_metricas(ntfs);

    fat_free(fat);
    ext_free(ext);
    ntfs_free(ntfs);
    free(fat);
    free(ext);
    free(ntfs);
    return res;
}

static void calc_stats(const double *vals, int n, double *media, double *dp) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += vals[i];
    *media = s / n;
    double sq = 0.0;
    for (int i = 0; i < n; i++) {
        double d = vals[i] - *media;
        sq += d * d;
    }
    *dp = (n > 1) ? sqrt(sq / (n - 1)) : 0.0;
}

static void rodar_configuracao(FILE *csv, const char *cenario, int total_clusters, int tam_cluster, double ocupacao) {
    double fat_fi[NUM_SEMENTES], ext_fi[NUM_SEMENTES], ntfs_fi[NUM_SEMENTES];
    double fat_fa[NUM_SEMENTES], ext_fa[NUM_SEMENTES], ntfs_fa[NUM_SEMENTES];
    double fat_pf[NUM_SEMENTES], ext_pf[NUM_SEMENTES], ntfs_pf[NUM_SEMENTES];
    double fat_sl[NUM_SEMENTES], ext_sl[NUM_SEMENTES], ntfs_sl[NUM_SEMENTES];
    double fat_md[NUM_SEMENTES], ext_md[NUM_SEMENTES], ntfs_md[NUM_SEMENTES];

    for (int s = 0; s < NUM_SEMENTES; s++) {
        uint64_t seed = 1000ULL + (uint64_t)s * 97ULL;
        ResultadoSemente r = executar_semente(seed, total_clusters, tam_cluster, ocupacao);
        fat_fi[s] = r.fat.frag_interna_media;      ext_fi[s] = r.ext.frag_interna_media;      ntfs_fi[s] = r.ntfs.frag_interna_media;
        fat_fa[s] = r.fat.fragmentos_por_arquivo;  ext_fa[s] = r.ext.fragmentos_por_arquivo;  ntfs_fa[s] = r.ntfs.fragmentos_por_arquivo;
        fat_pf[s] = r.fat.perc_arquivos_fragmentados; ext_pf[s] = r.ext.perc_arquivos_fragmentados; ntfs_pf[s] = r.ntfs.perc_arquivos_fragmentados;
        fat_sl[s] = r.fat.saltos_leitura_medio;    ext_sl[s] = r.ext.saltos_leitura_medio;    ntfs_sl[s] = r.ntfs.saltos_leitura_medio;
        fat_md[s] = r.fat.metadados_kib;           ext_md[s] = r.ext.metadados_kib;           ntfs_md[s] = r.ntfs.metadados_kib;
    }

    const char *nomes_fs[3] = {"FAT", "EXT", "NTFS"};
    double *arr_fi[3] = {fat_fi, ext_fi, ntfs_fi};
    double *arr_fa[3] = {fat_fa, ext_fa, ntfs_fa};
    double *arr_pf[3] = {fat_pf, ext_pf, ntfs_pf};
    double *arr_sl[3] = {fat_sl, ext_sl, ntfs_sl};
    double *arr_md[3] = {fat_md, ext_md, ntfs_md};

    for (int f = 0; f < 3; f++) {
        double m_fi, d_fi, m_fa, d_fa, m_pf, d_pf, m_sl, d_sl, m_md, d_md;
        calc_stats(arr_fi[f], NUM_SEMENTES, &m_fi, &d_fi);
        calc_stats(arr_fa[f], NUM_SEMENTES, &m_fa, &d_fa);
        calc_stats(arr_pf[f], NUM_SEMENTES, &m_pf, &d_pf);
        calc_stats(arr_sl[f], NUM_SEMENTES, &m_sl, &d_sl);
        calc_stats(arr_md[f], NUM_SEMENTES, &m_md, &d_md);

        fprintf(csv, "%s,%d,%d,%.0f,%s,%.2f,%.2f,%.3f,%.3f,%.2f,%.2f,%.3f,%.3f,%.2f,%.2f\n",
                cenario, total_clusters, tam_cluster / 1024, ocupacao * 100.0, nomes_fs[f],
                m_fi, d_fi, m_fa, d_fa, m_pf, d_pf, m_sl, d_sl, m_md, d_md);
    }
}

int main(void) {
    FILE *csv = fopen("resultados/metricas_simulacao.csv", "w");
    if (!csv) {
        perror("Erro ao abrir resultados/metricas_simulacao.csv");
        return 1;
    }

    fprintf(csv, "cenario,total_clusters,cluster_kib,ocupacao_perc,sistema,"
                 "frag_int_media,frag_int_dp,frags_arq_media,frags_arq_dp,"
                 "perc_frag_media,perc_frag_dp,saltos_media,saltos_dp,"
                 "metadados_kib_media,metadados_kib_dp\n");

    rodar_configuracao(csv, "base", CLUSTERS_BASE, CLUSTER_BYTES_BASE, 0.70);

    rodar_configuracao(csv, "ocupacao_50", CLUSTERS_BASE, CLUSTER_BYTES_BASE, 0.50);
    rodar_configuracao(csv, "ocupacao_70", CLUSTERS_BASE, CLUSTER_BYTES_BASE, 0.70);
    rodar_configuracao(csv, "ocupacao_90", CLUSTERS_BASE, CLUSTER_BYTES_BASE, 0.90);

    int volume_total_bytes = CLUSTERS_BASE * CLUSTER_BYTES_BASE;
    int clusters_kib[4] = {1, 4, 16, 64};
    for (int i = 0; i < 4; i++) {
        int cbytes = clusters_kib[i] * 1024;
        int nclusters = volume_total_bytes / cbytes;
        char nome[32];
        snprintf(nome, sizeof(nome), "cluster_%d", clusters_kib[i]);
        rodar_configuracao(csv, nome, nclusters, cbytes, 0.70);
    }

    fclose(csv);
    printf("Simulacao concluida com sucesso! Resultados salvos em resultados/metricas_simulacao.csv\n");
    return 0;
}
