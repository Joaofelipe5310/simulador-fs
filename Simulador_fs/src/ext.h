#ifndef EXT_H
#define EXT_H

#include "simulador.h"

#define EXT_DIRETOS 12
#define EXT_INODE_BYTES 128
#define EXT_CLUSTERS_POR_GRUPO 256

typedef struct {
    int usado;
    int64_t tamanho_bytes;
    int num_blocos_dados;
    int grupo;
    int diretos[EXT_DIRETOS];
    int indireto_simples;
    int indireto_duplo;
    int indireto_triplo;
    int *lista_blocos;
    int cap_lista;
    int blocos_ponteiros;
    int *meta_lista;
    int meta_qtd;
    int meta_cap;
} InodeEXT;

typedef struct {
    Disco disco;
    InodeEXT inodes[MAX_ARQUIVOS];
    int num_grupos;
} SistemaEXT;

void ext_init(SistemaEXT *fs, int total_clusters, int tam_cluster_bytes);
void ext_free(SistemaEXT *fs);
int ext_criar(SistemaEXT *fs, int id, int64_t bytes);
int ext_aumentar(SistemaEXT *fs, int id, int64_t bytes_adicionais);
void ext_remover(SistemaEXT *fs, int id);
MetricasSistema ext_metricas(const SistemaEXT *fs);

#endif
