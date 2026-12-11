/* Tabela de dispersao (hash) com encadeamento: chave int64 -> ponteiro. */
#ifndef TABELA_H
#define TABELA_H

#include <stddef.h>
#include <stdint.h>

typedef struct Tabela Tabela;

Tabela *tabela_criar(size_t baldes);
void tabela_destruir(Tabela *t, void (*liberar)(void *));
void *tabela_obter(const Tabela *t, int64_t chave);          /* NULL se ausente */
int tabela_inserir(Tabela *t, int64_t chave, void *valor);   /* substitui se existir; 0 = ok */
void *tabela_remover(Tabela *t, int64_t chave);              /* devolve o valor removido */
size_t tabela_tamanho(const Tabela *t);

#endif
