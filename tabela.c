#include "tabela.h"

#include <stdlib.h>

typedef struct Entrada {
    int64_t chave;
    void *valor;
    struct Entrada *prox;
} Entrada;

struct Tabela {
    Entrada **baldes;
    size_t nb;
    size_t n;
};

static size_t indice(const Tabela *t, int64_t chave)
{
    uint64_t x = (uint64_t)chave;
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    return (size_t)(x % t->nb);
}

Tabela *tabela_criar(size_t baldes)
{
    Tabela *t = malloc(sizeof *t);
    if (!t)
        return NULL;
    t->nb = baldes ? baldes : 61;
    t->n = 0;
    t->baldes = calloc(t->nb, sizeof *t->baldes);
    if (!t->baldes) {
        free(t);
        return NULL;
    }
    return t;
}

void tabela_destruir(Tabela *t, void (*liberar)(void *))
{
    if (!t)
        return;
    for (size_t i = 0; i < t->nb; i++) {
        Entrada *e = t->baldes[i];
        while (e) {
            Entrada *prox = e->prox;
            if (liberar)
                liberar(e->valor);
            free(e);
            e = prox;
        }
    }
    free(t->baldes);
    free(t);
}

void *tabela_obter(const Tabela *t, int64_t chave)
{
    for (Entrada *e = t->baldes[indice(t, chave)]; e; e = e->prox)
        if (e->chave == chave)
            return e->valor;
    return NULL;
}

int tabela_inserir(Tabela *t, int64_t chave, void *valor)
{
    size_t i = indice(t, chave);
    for (Entrada *e = t->baldes[i]; e; e = e->prox)
        if (e->chave == chave) {
            e->valor = valor;
            return 0;
        }
    Entrada *e = malloc(sizeof *e);
    if (!e)
        return -1;
    e->chave = chave;
    e->valor = valor;
    e->prox = t->baldes[i];
    t->baldes[i] = e;
    t->n++;
    return 0;
}

void *tabela_remover(Tabela *t, int64_t chave)
{
    Entrada **p = &t->baldes[indice(t, chave)];
    while (*p) {
        if ((*p)->chave == chave) {
            Entrada *e = *p;
            void *v = e->valor;
            *p = e->prox;
            free(e);
            t->n--;
            return v;
        }
        p = &(*p)->prox;
    }
    return NULL;
}

size_t tabela_tamanho(const Tabela *t)
{
    return t->n;
}
