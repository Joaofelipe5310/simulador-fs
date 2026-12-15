#ifndef SIMULADOR_H
#define SIMULADOR_H

#include <stdint.h>
#include <stddef.h>

#define MAX_ARQUIVOS 1024
#define TAM_PONTEIRO 4

typedef struct {
    int total_clusters;
    int tam_cluster_bytes;
    uint8_t *bitmap;
} Disco;

typedef struct {
    int id;
    int ativo;
    int64_t tamanho_bytes;
    int grupo_preferido;
} ArquivoInfo;

typedef struct {
    double frag_interna_media;
    double fragmentos_por_arquivo;
    double perc_arquivos_fragmentados;
    double saltos_leitura_medio;
    double metadados_kib;
} MetricasSistema;

typedef enum {
    OP_CRIAR,
    OP_AUMENTAR,
    OP_REMOVER
} TipoOperacao;

typedef struct {
    TipoOperacao tipo;
    int arquivo_id;
    int64_t bytes;
} Operacao;

void disco_init(Disco *d, int total_clusters, int tam_cluster_bytes);
void disco_free(Disco *d);
int disco_ocupados(const Disco *d);
double disco_taxa_ocupacao(const Disco *d);

#endif
