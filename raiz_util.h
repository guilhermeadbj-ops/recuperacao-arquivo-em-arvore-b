#ifndef RAIZ_UTIL_H
#define RAIZ_UTIL_H

/* O arquivo de dados nao guarda a raiz (ela vai em "raiz.dat"). Quando esse
 * arquivo nao existe, a raiz e o unico no interno que nenhum outro no
 * referencia como filho. Varre so os cabecalhos/filhos dos nos.
 * Devolve o numero do no raiz, ou -1 em erro. */
int descobrir_raiz(const char *arquivo, long *nos_lidos);

/* Le o int gravado por bmais (raiz.dat). -1 em erro. */
int ler_raiz_arquivo(const char *raiz_dat);

/* Grava a raiz no formato esperado por bmais_abrir. */
int gravar_raiz_arquivo(const char *raiz_dat, int raiz);

#endif
