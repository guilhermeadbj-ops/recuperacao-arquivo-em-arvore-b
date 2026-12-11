/* Descobre a raiz da arvore B+ e (opcionalmente) grava o raiz.dat. */
#include "portavel.h"

#include "raiz_util.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Uso: %s <arvore.dat> [raiz.dat]\n", argv[0]);
        return 1;
    }
    long nos = 0;
    int raiz = descobrir_raiz(argv[1], &nos);
    if (raiz < 0) {
        fprintf(stderr, "Nao foi possivel descobrir a raiz.\n");
        return 1;
    }
    printf("nos no arquivo: %ld\nraiz: no %d\n", nos, raiz);
    if (argc == 3) {
        if (!gravar_raiz_arquivo(argv[2], raiz)) {
            fprintf(stderr, "Falha ao gravar %s\n", argv[2]);
            return 1;
        }
        printf("gravado em %s\n", argv[2]);
    }
    return 0;
}
