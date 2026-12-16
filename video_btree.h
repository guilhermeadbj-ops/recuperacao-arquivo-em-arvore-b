/* Acesso a quadros yuv420p guardados numa arvore B+.
 *
 * Varias threads carregadoras (cada uma com a sua BCache) leem os quadros da
 * arvore (bc_buscar, chave a chave) em paralelo para um cache de quadros
 * indexado por tabela de dispersao e antecipam os proximos quadros na
 * direcao/velocidade da reproducao. */
#ifndef VIDEO_BTREE_H
#define VIDEO_BTREE_H

#include <stdint.h>

#include "bmais_cache.h"

typedef struct VideoBT VideoBT;

typedef struct {
    int64_t total_frames;
    unsigned long carregados; /* quadros lidos da arvore ate agora */
    double ms_ultimo, ms_medio;
    int prontos; /* quadros prontos no cache */
    BCStats bc;
} VBStats;

#define VB_MAX_CARREGADORES 16

/* janela = quantos quadros sao antecipados (o cache tem janela + 2);
 * carregadores = numero de threads que leem quadros da arvore ao mesmo tempo. */
VideoBT *vb_abrir(const char *arquivo, int raiz, int largura, int altura, int janela,
                  int carregadores);
void vb_fechar(VideoBT *v);

int64_t vb_total_frames(const VideoBT *v);
size_t vb_tamanho_frame(const VideoBT *v);

/* Informa onde esta a reproducao: o carregador antecipa frame, frame+passo,
 * frame+2*passo... (passo negativo = reproducao invertida). */
void vb_foco(VideoBT *v, int64_t frame, int passo, int circular);

int vb_pronto(VideoBT *v, int64_t frame);
/* Nao bloqueia: devolve o quadro (fixado no cache) ou NULL se ainda nao
 * foi carregado. Cada sucesso deve ser seguido de vb_soltar. */
const uint8_t *vb_tentar(VideoBT *v, int64_t frame);
void vb_soltar(VideoBT *v, int64_t frame);

/* Bloqueia ate o quadro estar pronto (ou ocorrer erro -> NULL). */
const uint8_t *vb_obter(VideoBT *v, int64_t frame);

int vb_erro(VideoBT *v);
void vb_stats(VideoBT *v, VBStats *s);

#endif
