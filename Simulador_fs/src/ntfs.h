#ifndef NTFS_H
#define NTFS_H

#include "simulador.h"

#define NTFS_REGISTRO_MFT_BYTES 1024
#define NTFS_LIMITE_RESIDENTE 700
#define MAX_RUNS 512

typedef struct {
    int inicio;
    int tamanho;
} RunNTFS;

typedef struct {
    int usado;
    int residente;
    int64_t tamanho_bytes;
    int num_runs;
    RunNTFS runs[MAX_RUNS];
} RegistroMFT;

typedef struct {
    Disco disco;
    int clusters_mft_reservados;
    RegistroMFT mft[MAX_ARQUIVOS];
} SistemaNTFS;

void ntfs_init(SistemaNTFS *fs, int total_clusters, int tam_cluster_bytes);
void ntfs_free(SistemaNTFS *fs);
int ntfs_criar(SistemaNTFS *fs, int id, int64_t bytes);
int ntfs_aumentar(SistemaNTFS *fs, int id, int64_t bytes_adicionais);
void ntfs_remover(SistemaNTFS *fs, int id);
MetricasSistema ntfs_metricas(const SistemaNTFS *fs);

#endif
