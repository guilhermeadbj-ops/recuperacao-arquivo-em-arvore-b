/* Recupera o video guardado na arvore B+: le as chaves 0, 1, 2... e grava
 * os bytes (campo 'dados', tamanhoDados bytes) num arquivo yuv420p. */
#include "portavel.h"

#include "bmais.h"
#include "bmais_cache.h"
#include "raiz_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void uso(const char *p)
{
    fprintf(stderr,
            "Uso: %s <arvore.dat> <saida.yuv> [--raiz raiz.dat] [--original] [--max N]\n"
            "  --original  usa bmais_buscar do professor (lento: le nos inteiros)\n"
            "  --max N     recupera apenas as N primeiras chaves\n",
            p);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        uso(argv[0]);
        return 1;
    }
    const char *arvore = argv[1], *saida = argv[2], *raiz_dat = NULL;
    int original = 0;
    long long max = -1;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--raiz") && i + 1 < argc)
            raiz_dat = argv[++i];
        else if (!strcmp(argv[i], "--original"))
            original = 1;
        else if (!strcmp(argv[i], "--max") && i + 1 < argc)
            max = atoll(argv[++i]);
        else {
            uso(argv[0]);
            return 1;
        }
    }

    int raiz;
    if (raiz_dat && (raiz = ler_raiz_arquivo(raiz_dat)) >= 0) {
        printf("raiz lida de %s: no %d\n", raiz_dat, raiz);
    } else {
        printf("Procurando a raiz no arquivo...\n");
        raiz = descobrir_raiz(arvore, NULL);
        if (raiz < 0) {
            fprintf(stderr, "Raiz nao encontrada.\n");
            return 1;
        }
        printf("raiz: no %d\n", raiz);
    }

    FILE *out = fopen(saida, "wb");
    if (!out) {
        perror(saida);
        return 1;
    }
    setvbuf(out, NULL, _IOFBF, 1 << 22);

    BCache *bc = NULL;
    BMais arv;
    if (original) {
        /* bmais_abrir precisa de um raiz.dat valido */
        const char *tmp = raiz_dat ? raiz_dat : "raiz_descoberta.dat";
        if (!raiz_dat)
            gravar_raiz_arquivo(tmp, raiz);
        if (!bmais_abrir(&arv, arvore, tmp)) {
            fprintf(stderr, "bmais_abrir falhou\n");
            return 1;
        }
    } else {
        bc = bc_abrir(arvore, raiz);
        if (!bc) {
            fprintf(stderr, "Falha ao abrir a arvore com a raiz %d\n", raiz);
            return 1;
        }
    }

    long long ultima = -1;
    if (bc)
        ultima = bc_ultima_chave(bc);
    long long passo_msg = ultima > 0 ? ultima / 20 + 1 : 100000;

    long long chaves = 0, bytes = 0;
    for (long long k = 0; max < 0 || k < max; k++) {
        const unsigned char *dados;
        int tam;
        tItem item;
        if (original) {
            if (!bmais_buscar(&arv, (int)k, &item))
                break;
            dados = item.dados;
            tam = item.tamanhoDados;
        } else {
            dados = bc_buscar(bc, (int)k, &tam);
            if (!dados)
                break;
        }
        if (fwrite(dados, 1, (size_t)tam, out) != (size_t)tam) {
            perror("escrita");
            return 1;
        }
        chaves++;
        bytes += tam;
        if (k % passo_msg == 0 && ultima > 0)
            printf("\r%3lld%%", 100 * k / ultima);
        fflush(stdout);
    }
    fclose(out);
    printf("\nchaves recuperadas: %lld\nbytes gravados: %lld (%s)\n", chaves, bytes, saida);
    if (bytes % 12441600 == 0)
        printf("= %lld quadros 3840x2160 yuv420p\n", bytes / 12441600);

    if (bc) {
        BCStats s = bc_estatisticas(bc);
        printf("buscas: %lu | folhas lidas: %lu | nos internos lidos: %lu\n", s.buscas,
               s.folha_leituras, s.interno_leituras);
        bc_fechar(bc);
    } else {
        bmais_fechar(&arv);
    }
    return 0;
}
