#ifndef FAT_H
#define FAT_H

#include "simulador.h"

#define FAT_LIVRE -1
#define FAT_FIM   -2

typedef struct {
    Disco disco;
    int *tabela;
    int primeiro_cluster[MAX_ARQUIVOS];
    int64_t tamanho_bytes[MAX_ARQUIVOS];
    int ativo[MAX_ARQUIVOS];
} SistemaFAT;

void fat_init(SistemaFAT *fs, int total_clusters, int tam_cluster_bytes);
void fat_free(SistemaFAT *fs);
int fat_criar(SistemaFAT *fs, int id, int64_t bytes);
int fat_aumentar(SistemaFAT *fs, int id, int64_t bytes_adicionais);
void fat_remover(SistemaFAT *fs, int id);
MetricasSistema fat_metricas(const SistemaFAT *fs);

#endif
