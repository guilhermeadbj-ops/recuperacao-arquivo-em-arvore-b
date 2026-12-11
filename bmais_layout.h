/* Layout em disco de um no da arvore B+ (struct tNo de bmais.c, 64 bits,
 * little-endian):
 *   0   bool eh_folha (+3 bytes de preenchimento)
 *   4   int  n
 *   8   int  proxima
 *   12  int  chaves[100]
 *   412 tItem itens[100]   (cada tItem: int chave | 1024 dados | int tamanho)
 *   103612 int filhos[101]
 * Total: 104016 bytes por no. O no N comeca em N * 104016. */
#ifndef BMAIS_LAYOUT_H
#define BMAIS_LAYOUT_H

#include "bmais.h"

#define BM_MAX BMAIS_MAX
#define BM_OFF_CHAVES 12
#define BM_OFF_ITENS (BM_OFF_CHAVES + 4 * BM_MAX)
#define BM_ITEM_BYTES 1032
#define BM_OFF_FILHOS (BM_OFF_ITENS + BM_MAX * BM_ITEM_BYTES)
#define BM_TAM_NO (BM_OFF_FILHOS + 4 * (BM_MAX + 1))

_Static_assert(BMAIS_MAX == 100, "layout assume BMAIS_MAX == 100");
_Static_assert(sizeof(tItem) == BM_ITEM_BYTES, "tItem com tamanho inesperado");

#endif
