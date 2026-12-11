#include "portavel.h"

#include "bmais_cache.h"
#include "bmais_layout.h"
#include "tabela.h"

#include <stdlib.h>
#include <string.h>

#define NULO (-1)
#define N_FOLHAS 8
#define ALTURA_MAX 32

typedef struct {
    int num, n, proxima;
    unsigned long uso;
    unsigned char *itens; /* n * BM_ITEM_BYTES */
} Folha;

typedef struct {
    int num, n;
    int chaves[BM_MAX];
    int filhos[BM_MAX + 1];
} Interno;

struct BCache {
    FILE *f;
    int raiz, altura;
    int64_t nnos;
    Tabela *internos; /* numero do no -> Interno* */
    Folha folhas[N_FOLHAS];
    unsigned long relogio;
    BCStats st;
};

static int ler(BCache *bc, int64_t pos, void *dst, size_t len)
{
    return FSEEK64(bc->f, pos, SEEK_SET) == 0 && fread(dst, 1, len, bc->f) == len;
}

static int chave_do_item(const Folha *f, int i)
{
    int k;
    memcpy(&k, f->itens + (size_t)i * BM_ITEM_BYTES, sizeof k);
    return k;
}

static const Interno *obter_interno(BCache *bc, int num)
{
    Interno *in = tabela_obter(bc->internos, num);
    if (in) {
        bc->st.interno_acertos++;
        return in;
    }
    if (num < 0 || num >= bc->nnos)
        return NULL;

    unsigned char cab[BM_OFF_ITENS];
    int64_t base = (int64_t)num * BM_TAM_NO;
    if (!ler(bc, base, cab, sizeof cab) || cab[0] != 0) /* cab[0] != 0: folha */
        return NULL;

    int n;
    memcpy(&n, cab + 4, sizeof n);
    if (n < 0 || n > BM_MAX)
        return NULL;

    in = malloc(sizeof *in);
    if (!in)
        return NULL;
    in->num = num;
    in->n = n;
    memcpy(in->chaves, cab + BM_OFF_CHAVES, sizeof in->chaves);
    if (!ler(bc, base + BM_OFF_FILHOS, in->filhos, (size_t)(n + 1) * sizeof(int))
        || tabela_inserir(bc->internos, num, in) != 0) {
        free(in);
        return NULL;
    }
    bc->st.interno_leituras++;
    return in;
}

static Folha *obter_folha(BCache *bc, int num)
{
    Folha *vitima = &bc->folhas[0];
    for (int i = 0; i < N_FOLHAS; i++) {
        Folha *f = &bc->folhas[i];
        if (f->num == num) {
            f->uso = ++bc->relogio;
            bc->st.folha_acertos++;
            return f;
        }
        if (f->uso < vitima->uso)
            vitima = f;
    }
    if (num < 0 || num >= bc->nnos)
        return NULL;

    vitima->num = NULO;
    unsigned char cab[12];
    int64_t base = (int64_t)num * BM_TAM_NO;
    if (!ler(bc, base, cab, sizeof cab) || cab[0] == 0)
        return NULL;
    int n, prox;
    memcpy(&n, cab + 4, sizeof n);
    memcpy(&prox, cab + 8, sizeof prox);
    if (n < 0 || n > BM_MAX)
        return NULL;
    if (n > 0 && !ler(bc, base + BM_OFF_ITENS, vitima->itens, (size_t)n * BM_ITEM_BYTES))
        return NULL;

    vitima->num = num;
    vitima->n = n;
    vitima->proxima = prox;
    vitima->uso = ++bc->relogio;
    bc->st.folha_leituras++;
    return vitima;
}

static int no_eh_folha(BCache *bc, int num)
{
    unsigned char b;
    return ler(bc, (int64_t)num * BM_TAM_NO, &b, 1) ? (b != 0 ? 1 : 0) : -1;
}

BCache *bc_abrir(const char *arquivo, int raiz)
{
    FILE *f = fopen(arquivo, "rb");
    if (!f)
        return NULL;
    setvbuf(f, NULL, _IONBF, 0); /* leituras grandes e diretas, sem buffer extra */

    BCache *bc = calloc(1, sizeof *bc);
    if (!bc) {
        fclose(f);
        return NULL;
    }
    bc->f = f;
    bc->raiz = raiz;
    FSEEK64(f, 0, SEEK_END);
    bc->nnos = FTELL64(f) / BM_TAM_NO;
    bc->internos = tabela_criar(4093);
    for (int i = 0; i < N_FOLHAS; i++) {
        bc->folhas[i].num = NULO;
        bc->folhas[i].itens = malloc((size_t)BM_MAX * BM_ITEM_BYTES);
        if (!bc->folhas[i].itens) {
            bc_fechar(bc);
            return NULL;
        }
    }
    if (!bc->internos || raiz < 0 || raiz >= bc->nnos) {
        bc_fechar(bc);
        return NULL;
    }

    /* altura = niveis ate a folha seguindo sempre o primeiro filho */
    int num = raiz, h = 1;
    for (;;) {
        int folha = no_eh_folha(bc, num);
        if (folha < 0 || h > ALTURA_MAX) {
            bc_fechar(bc);
            return NULL;
        }
        if (folha)
            break;
        const Interno *in = obter_interno(bc, num);
        if (!in) {
            bc_fechar(bc);
            return NULL;
        }
        num = in->filhos[0];
        h++;
    }
    bc->altura = h;
    return bc;
}

void bc_fechar(BCache *bc)
{
    if (!bc)
        return;
    for (int i = 0; i < N_FOLHAS; i++)
        free(bc->folhas[i].itens);
    tabela_destruir(bc->internos, free);
    if (bc->f)
        fclose(bc->f);
    free(bc);
}

int bc_altura(const BCache *bc) { return bc->altura; }
BCStats bc_estatisticas(const BCache *bc) { return bc->st; }

const unsigned char *bc_buscar(BCache *bc, int chave, int *tam)
{
    bc->st.buscas++;

    /* 1) alguma folha em cache cobre o intervalo desta chave? */
    Folha *folha = NULL;
    for (int i = 0; i < N_FOLHAS; i++) {
        Folha *s = &bc->folhas[i];
        if (s->num != NULO && s->n > 0 && chave >= chave_do_item(s, 0)
            && chave <= chave_do_item(s, s->n - 1)) {
            s->uso = ++bc->relogio;
            bc->st.folha_acertos++;
            folha = s;
            break;
        }
    }

    /* 2) senao, desce da raiz (nos internos vem da tabela de dispersao) */
    if (!folha) {
        int num = bc->raiz;
        for (int nivel = 0; nivel < bc->altura - 1; nivel++) {
            const Interno *in = obter_interno(bc, num);
            if (!in)
                return NULL;
            int i = 0;
            while (i < in->n && chave >= in->chaves[i])
                i++;
            num = in->filhos[i];
        }
        folha = obter_folha(bc, num);
        if (!folha)
            return NULL;
    }

    /* 3) busca binaria dentro da folha */
    int lo = 0, hi = folha->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int k = chave_do_item(folha, mid);
        if (k == chave) {
            const unsigned char *item = folha->itens + (size_t)mid * BM_ITEM_BYTES;
            int t;
            memcpy(&t, item + BM_ITEM_BYTES - 4, sizeof t);
            if (t < 0 || t > 1024)
                return NULL;
            if (tam)
                *tam = t;
            return item + 4;
        }
        if (k < chave)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return NULL;
}

int bc_ultima_chave(BCache *bc)
{
    int num = bc->raiz;
    for (int nivel = 0; nivel < bc->altura - 1; nivel++) {
        const Interno *in = obter_interno(bc, num);
        if (!in)
            return -1;
        num = in->filhos[in->n];
    }
    Folha *f = obter_folha(bc, num);
    return (f && f->n > 0) ? chave_do_item(f, f->n - 1) : -1;
}
