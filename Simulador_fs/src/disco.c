#include "simulador.h"
#include <stdlib.h>
#include <string.h>

void disco_init(Disco *d, int total_clusters, int tam_cluster_bytes) {
    d->total_clusters = total_clusters;
    d->tam_cluster_bytes = tam_cluster_bytes;
    d->bitmap = (uint8_t *)calloc((size_t)total_clusters, sizeof(uint8_t));
}

void disco_free(Disco *d) {
    if (d->bitmap) {
        free(d->bitmap);
        d->bitmap = NULL;
    }
}

int disco_ocupados(const Disco *d) {
    int count = 0;
    for (int i = 0; i < d->total_clusters; i++) {
        if (d->bitmap[i]) count++;
    }
    return count;
}

double disco_taxa_ocupacao(const Disco *d) {
    if (d->total_clusters <= 0) return 0.0;
    return (double)disco_ocupados(d) / (double)d->total_clusters;
}
