#include "portavel.h"

#include "raiz_util.h"
#include "bmais_layout.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int descobrir_raiz(const char *arquivo, long *nos_lidos)
{
    FILE *f = fopen(arquivo, "rb");
    if (!f)
        return -1;
    setvbuf(f, NULL, _IONBF, 0);
    FSEEK64(f, 0, SEEK_END);
    int64_t nnos = FTELL64(f) / BM_TAM_NO;
    if (nos_lidos)
        *nos_lidos = (long)nnos;
    if (nnos <= 0) {
        fclose(f);
        return -1;
    }

    unsigned char *referenciado = calloc((size_t)nnos, 1);
    unsigned char *interno = calloc((size_t)nnos, 1);
    if (!referenciado || !interno) {
        free(referenciado);
        free(interno);
        fclose(f);
        return -1;
    }

    for (int64_t i = 0; i < nnos; i++) {
        unsigned char cab[12];
        int64_t base = i * BM_TAM_NO;
        if (FSEEK64(f, base, SEEK_SET) != 0 || fread(cab, 1, sizeof cab, f) != sizeof cab)
            break;
        if (cab[0] != 0) /* folha */
            continue;
        int n;
        memcpy(&n, cab + 4, sizeof n);
        if (n < 0 || n > BM_MAX)
            continue;
        int filhos[BM_MAX + 1];
        if (FSEEK64(f, base + BM_OFF_FILHOS, SEEK_SET) != 0
            || fread(filhos, sizeof(int), (size_t)n + 1, f) != (size_t)n + 1)
            break;
        interno[i] = 1;
        for (int j = 0; j <= n; j++)
            if (filhos[j] >= 0 && filhos[j] < nnos)
                referenciado[filhos[j]] = 1;
    }
    fclose(f);

    int raiz = -1, candidatos = 0;
    for (int64_t i = 0; i < nnos; i++)
        if (interno[i] && !referenciado[i]) {
            raiz = (int)i; /* se houver mais de um (arquivo truncado), fica o ultimo */
            candidatos++;
        }
    if (candidatos == 0 && nnos == 1)
        raiz = 0; /* arvore de uma unica folha */
    if (candidatos > 1)
        fprintf(stderr, "aviso: %d candidatas a raiz (arquivo incompleto?); usando %d\n",
                candidatos, raiz);

    free(referenciado);
    free(interno);
    return raiz;
}

int ler_raiz_arquivo(const char *raiz_dat)
{
    FILE *f = fopen(raiz_dat, "rb");
    int r = -1;
    if (!f)
        return -1;
    if (fread(&r, sizeof r, 1, f) != 1)
        r = -1;
    fclose(f);
    return r;
}

int gravar_raiz_arquivo(const char *raiz_dat, int raiz)
{
    FILE *f = fopen(raiz_dat, "wb");
    if (!f)
        return 0;
    int ok = fwrite(&raiz, sizeof raiz, 1, f) == 1;
    fclose(f);
    return ok;
}
