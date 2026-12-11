/* Gera uma arvore B+ de teste com um video sintetico yuv420p (usando a
 * implementacao do professor) e o arquivo bruto de referencia.
 * Uso: gerar_teste <arvore.dat> <raiz.dat> <ref.yuv> <largura> <altura> <quadros> */
#include "bmais.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 7) {
        fprintf(stderr, "Uso: %s arvore.dat raiz.dat ref.yuv largura altura quadros\n", argv[0]);
        return 1;
    }
    int w = atoi(argv[4]), h = atoi(argv[5]), nq = atoi(argv[6]);
    size_t y = (size_t)w * h, fb = y * 3 / 2;
    unsigned char *q = malloc(fb);

    BMais a;
    if (!bmais_abrir(&a, argv[1], argv[2]) || !bmais_limpar(&a))
        return 1;
    FILE *ref = fopen(argv[3], "wb");
    int chave = 0;
    for (int f = 0; f < nq; f++) {
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                q[(size_t)j * w + i] = (unsigned char)(i + j + 7 * f);
        for (int j = 0; j < h / 2; j++)
            for (int i = 0; i < w / 2; i++) {
                q[y + (size_t)j * (w / 2) + i] = (unsigned char)(3 * f + i);
                q[y + y / 4 + (size_t)j * (w / 2) + i] = (unsigned char)(5 * f + j);
            }
        fwrite(q, 1, fb, ref);
        for (size_t off = 0; off < fb; off += 1024) {
            tItem it = {0};
            it.chave = chave++;
            it.tamanhoDados = (int)((fb - off) < 1024 ? (fb - off) : 1024);
            memcpy(it.dados, q + off, (size_t)it.tamanhoDados);
            if (!bmais_inserir(&a, it)) {
                fprintf(stderr, "falha ao inserir %d\n", it.chave);
                return 1;
            }
        }
    }
    bmais_fechar(&a);
    fclose(ref);
    printf("%d chaves, %d quadros %dx%d\n", chave, nq, w, h);
    return 0;
}
