/* Busca na arvore B+ (somente leitura) com cache.
 *
 * Mesmo algoritmo de bmais_buscar (descida pelas chaves separadoras ate a
 * folha), mas:
 *  - nos internos ficam em uma tabela de dispersao (so chaves e filhos,
 *    ~800 bytes por no, em vez de 104 KB);
 *  - folhas recentes ficam num pequeno cache LRU; chaves sequenciais caem
 *    quase sempre na folha ja lida;
 *  - de cada no le-se apenas a parte necessaria (sem ler o no inteiro). */
#ifndef BMAIS_CACHE_H
#define BMAIS_CACHE_H

typedef struct BCache BCache;

typedef struct {
    unsigned long buscas;
    unsigned long folha_acertos, folha_leituras;
    unsigned long interno_acertos, interno_leituras;
} BCStats;

BCache *bc_abrir(const char *arquivo, int raiz);
void bc_fechar(BCache *bc);

/* Devolve ponteiro para os dados da chave (valido ate a proxima chamada
 * de bc_buscar) e o tamanho em *tam; NULL se a chave nao existe. */
const unsigned char *bc_buscar(BCache *bc, int chave, int *tam);

int bc_altura(const BCache *bc);
int bc_ultima_chave(BCache *bc); /* maior chave; -1 em erro */
BCStats bc_estatisticas(const BCache *bc);

#endif
