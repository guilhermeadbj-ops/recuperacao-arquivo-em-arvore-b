/* Testes sem SDL: compara busca com cache x bmais_buscar e o acesso a
 * quadros (avanco, retrocesso, saltos, circular) com o arquivo de referencia. */
#include "portavel.h"

#include "bmais.h"
#include "bmais_cache.h"
#include "raiz_util.h"
#include "video_btree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int falhas;
#define CHECA(c, ...)                                                          \
    do {                                                                       \
        if (!(c)) {                                                            \
            printf("FALHOU: " __VA_ARGS__);                                    \
            printf("\n");                                                      \
            falhas++;                                                          \
        }                                                                      \
    } while (0)

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "Uso: %s arvore.dat raiz.dat ref.yuv largura altura\n", argv[0]);
        return 1;
    }
    int w = atoi(argv[4]), h = atoi(argv[5]);
    size_t fb = (size_t)w * h * 3 / 2;

    int raiz_ok = ler_raiz_arquivo(argv[2]);
    int raiz = descobrir_raiz(argv[1], NULL);
    printf("raiz do professor: %d | raiz descoberta: %d\n", raiz_ok, raiz);
    CHECA(raiz == raiz_ok, "raiz descoberta difere");

    /* 1) busca com cache == bmais_buscar, para todas as chaves + ausentes */
    BMais a;
    CHECA(bmais_abrir(&a, argv[1], argv[2]), "bmais_abrir");
    BCache *bc = bc_abrir(argv[1], raiz);
    CHECA(bc != NULL, "bc_abrir");
    int ultima = bc_ultima_chave(bc);
    printf("altura: %d | ultima chave: %d\n", bc_altura(bc), ultima);
    tItem it;
    for (int k = -3; k <= ultima + 3; k++) {
        int tam = -1;
        const unsigned char *d = bc_buscar(bc, k, &tam);
        int ok = bmais_buscar(&a, k, &it);
        CHECA((d != NULL) == ok, "existencia da chave %d", k);
        if (d && ok)
            CHECA(tam == it.tamanhoDados && !memcmp(d, it.dados, (size_t)tam), "dados da chave %d", k);
    }
    /* acesso aleatorio */
    srand(1);
    for (int i = 0; i < 20000; i++) {
        int k = rand() % (ultima + 1), tam;
        const unsigned char *d = bc_buscar(bc, k, &tam);
        CHECA(d && bmais_buscar(&a, k, &it) && !memcmp(d, it.dados, (size_t)tam), "aleatoria %d", k);
    }
    bc_fechar(bc);
    bmais_fechar(&a);

    /* 2) quadros */
    FILE *ref = fopen(argv[3], "rb");
    int nth = getenv("CARREGADORES") ? atoi(getenv("CARREGADORES")) : 4;
    VideoBT *v = vb_abrir(argv[1], raiz, w, h, 6, nth);
    CHECA(v != NULL, "vb_abrir");
    if (!v)
        return 1;
    int64_t total = vb_total_frames(v);
    FSEEK64(ref, 0, SEEK_END);
    CHECA(total == FTELL64(ref) / (int64_t)fb, "total de quadros %lld", (long long)total);
    printf("quadros: %lld\n", (long long)total);

    unsigned char *esp = malloc(fb);
#define VERIFICA(f)                                                            \
    do {                                                                       \
        const uint8_t *p = vb_obter(v, (f));                                   \
        FSEEK64(ref, (int64_t)(f) * (int64_t)fb, SEEK_SET);                    \
        CHECA(p && fread(esp, 1, fb, ref) == fb && !memcmp(p, esp, fb),        \
              "quadro %lld", (long long)(f));                                  \
        if (p)                                                                 \
            vb_soltar(v, (f));                                                 \
    } while (0)

    vb_foco(v, 0, 1, 0);
    for (int64_t f = 0; f < total; f++) { /* avanco com antecipacao */
        VERIFICA(f);
        vb_foco(v, f + 1 < total ? f + 1 : f, 1, 0);
    }
    vb_foco(v, total - 1, -1, 0);
    for (int64_t f = total - 1; f >= 0; f--) { /* retrocesso */
        VERIFICA(f);
        vb_foco(v, f, -1, 0);
    }
    for (int i = 0; i < 300; i++) { /* saltos */
        int64_t f = rand() % total;
        vb_foco(v, f, (i % 2) ? 2 : -3, 0);
        VERIFICA(f);
    }
    vb_foco(v, total - 2, 1, 1); /* circular */
    for (int i = 0; i < 6; i++) {
        int64_t f = (total - 2 + i) % total;
        VERIFICA(f);
        vb_foco(v, (f + 1) % total, 1, 1);
    }
    /* pino: quadro fixado nao pode ser sobrescrito */
    const uint8_t *fixo = vb_obter(v, 3);
    unsigned char *copia = malloc(fb);
    memcpy(copia, fixo, fb);
    for (int64_t f = 10; f < 40 && f < total; f++) {
        vb_foco(v, f, 1, 0);
        VERIFICA(f);
    }
    CHECA(!memcmp(copia, fixo, fb), "quadro fixado foi alterado");
    vb_soltar(v, 3);

    VBStats st;
    vb_stats(v, &st);
    printf("quadros carregados: %lu | %.2f ms/quadro | folhas lidas %lu (acertos %lu) | internos lidos %lu\n",
           st.carregados, st.ms_medio, st.bc.folha_leituras, st.bc.folha_acertos, st.bc.interno_leituras);
    vb_fechar(v);
    free(esp);
    free(copia);
    fclose(ref);

    printf(falhas ? "\n%d FALHAS\n" : "\nTODOS OS TESTES PASSARAM\n", falhas);
    return falhas != 0;
}
