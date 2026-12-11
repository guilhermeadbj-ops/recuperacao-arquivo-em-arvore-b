#include "portavel.h"

#include "video_btree.h"
#include "tabela.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef enum { S_LIVRE, S_CARREGANDO, S_PRONTO } Estado;

typedef struct {
    int64_t frame;
    Estado estado;
    int pins;
    uint8_t *buf;
} Slot;

struct VideoBT {
    BCache *bc;
    size_t frame_bytes;
    int64_t total;
    int parte; /* bytes por chave (tamanho do item 0) */

    Slot *slots;
    int nslots, janela;
    Tabela *indice; /* numero do quadro -> Slot* */

    pthread_mutex_t mu;
    pthread_cond_t cv_trabalho, cv_pronto;
    pthread_t th;
    int th_ok, quit, erro;

    int64_t foco, urgente;
    int passo, circular;

    unsigned long carregados;
    double ms_ultimo, ms_total;
    BCStats bc_snap;
};

static double agora_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* Quadro i da janela de antecipacao (-1 se fora do video). */
static int64_t quadro_da_janela(const VideoBT *v, int i)
{
    int64_t f = v->foco + (int64_t)v->passo * i;
    if (v->circular) {
        f %= v->total;
        if (f < 0)
            f += v->total;
    } else if (f < 0 || f >= v->total) {
        return -1;
    }
    return f;
}

static int na_janela(const VideoBT *v, int64_t f)
{
    if (f == v->urgente)
        return 1;
    for (int i = 0; i < v->janela; i++)
        if (quadro_da_janela(v, i) == f)
            return 1;
    return 0;
}

static Slot *escolher_vitima(VideoBT *v)
{
    Slot *fora = NULL;
    for (int i = 0; i < v->nslots; i++) {
        Slot *s = &v->slots[i];
        if (s->pins > 0 || s->estado == S_CARREGANDO)
            continue;
        if (s->estado == S_LIVRE)
            return s;
        if (!fora && !na_janela(v, s->frame))
            fora = s;
    }
    return fora;
}

/* Remonta um quadro a partir das chaves consecutivas da arvore B+. */
static int carregar_frame(VideoBT *v, int64_t frame, uint8_t *dst)
{
    int64_t ini = frame * (int64_t)v->frame_bytes;
    int64_t chave = ini / v->parte;
    int64_t off = ini % v->parte;
    size_t escrito = 0;

    while (escrito < v->frame_bytes) {
        int tam;
        const unsigned char *d = bc_buscar(v->bc, (int)chave, &tam);
        if (!d || off >= tam)
            return 0;
        size_t uteis = (size_t)(tam - off);
        if (uteis > v->frame_bytes - escrito)
            uteis = v->frame_bytes - escrito;
        memcpy(dst + escrito, d + off, uteis);
        escrito += uteis;
        off = 0;
        chave++;
    }
    return 1;
}

static void *carregador(void *arg)
{
    VideoBT *v = arg;
    pthread_mutex_lock(&v->mu);
    while (!v->quit) {
        int64_t alvo = -1;
        if (!v->erro) {
            if (v->urgente >= 0 && !tabela_obter(v->indice, v->urgente))
                alvo = v->urgente;
            else
                for (int i = 0; i < v->janela; i++) {
                    int64_t f = quadro_da_janela(v, i);
                    if (f < 0)
                        break;
                    if (!tabela_obter(v->indice, f)) {
                        alvo = f;
                        break;
                    }
                }
        }
        Slot *s = (alvo >= 0) ? escolher_vitima(v) : NULL;
        if (!s) {
            pthread_cond_wait(&v->cv_trabalho, &v->mu);
            continue;
        }

        if (s->estado == S_PRONTO)
            tabela_remover(v->indice, s->frame);
        s->frame = alvo;
        s->estado = S_CARREGANDO;
        tabela_inserir(v->indice, alvo, s);

        pthread_mutex_unlock(&v->mu);
        double t0 = agora_ms();
        int ok = carregar_frame(v, alvo, s->buf);
        double dt = agora_ms() - t0;
        BCStats snap = bc_estatisticas(v->bc);
        pthread_mutex_lock(&v->mu);

        v->bc_snap = snap;
        if (ok) {
            s->estado = S_PRONTO;
            v->carregados++;
            v->ms_ultimo = dt;
            v->ms_total += dt;
            if (v->urgente == alvo)
                v->urgente = -1;
        } else {
            tabela_remover(v->indice, alvo);
            s->estado = S_LIVRE;
            v->erro = 1;
            fprintf(stderr, "Erro ao ler o quadro %lld da arvore B+\n", (long long)alvo);
        }
        pthread_cond_broadcast(&v->cv_pronto);
    }
    pthread_mutex_unlock(&v->mu);
    return NULL;
}

VideoBT *vb_abrir(const char *arquivo, int raiz, int largura, int altura, int janela)
{
    if (largura <= 0 || altura <= 0 || (largura & 1) || (altura & 1)) {
        fprintf(stderr, "yuv420p exige largura e altura pares e positivas.\n");
        return NULL;
    }
    if (janela < 1)
        janela = 1;

    VideoBT *v = calloc(1, sizeof *v);
    if (!v)
        return NULL;
    v->bc = bc_abrir(arquivo, raiz);
    if (!v->bc) {
        fprintf(stderr, "Nao foi possivel abrir a arvore (raiz %d invalida?)\n", raiz);
        free(v);
        return NULL;
    }

    size_t y = (size_t)largura * (size_t)altura;
    v->frame_bytes = y + y / 2;

    /* tamanho total: chaves 0..K, todas com 'parte' bytes exceto, talvez, a ultima */
    int tam0 = 0, tamK = 0;
    int ultima = bc_ultima_chave(v->bc);
    if (!bc_buscar(v->bc, 0, &tam0) || tam0 <= 0 || ultima < 0
        || !bc_buscar(v->bc, ultima, &tamK)) {
        fprintf(stderr, "Arvore vazia ou sem a chave 0.\n");
        bc_fechar(v->bc);
        free(v);
        return NULL;
    }
    v->parte = tam0;
    int64_t bytes = (int64_t)ultima * v->parte + tamK;
    v->total = bytes / (int64_t)v->frame_bytes;
    if (v->total <= 0) {
        fprintf(stderr, "O conteudo (%lld bytes) nao completa um quadro %dx%d.\n",
                (long long)bytes, largura, altura);
        bc_fechar(v->bc);
        free(v);
        return NULL;
    }

    v->janela = janela;
    v->nslots = janela + 2;
    v->slots = calloc((size_t)v->nslots, sizeof *v->slots);
    v->indice = tabela_criar(61);
    int ok = v->slots && v->indice;
    for (int i = 0; ok && i < v->nslots; i++) {
        v->slots[i].frame = -1;
        v->slots[i].buf = malloc(v->frame_bytes);
        ok = v->slots[i].buf != NULL;
    }
    v->foco = 0;
    v->passo = 1;
    v->urgente = -1;
    pthread_mutex_init(&v->mu, NULL);
    pthread_cond_init(&v->cv_trabalho, NULL);
    pthread_cond_init(&v->cv_pronto, NULL);
    if (!ok || pthread_create(&v->th, NULL, carregador, v) != 0) {
        fprintf(stderr, "Memoria insuficiente para o cache de quadros.\n");
        v->th_ok = 0;
        vb_fechar(v);
        return NULL;
    }
    v->th_ok = 1;
    return v;
}

void vb_fechar(VideoBT *v)
{
    if (!v)
        return;
    if (v->th_ok) {
        pthread_mutex_lock(&v->mu);
        v->quit = 1;
        pthread_cond_broadcast(&v->cv_trabalho);
        pthread_mutex_unlock(&v->mu);
        pthread_join(v->th, NULL);
    }
    if (v->slots)
        for (int i = 0; i < v->nslots; i++)
            free(v->slots[i].buf);
    free(v->slots);
    tabela_destruir(v->indice, NULL);
    bc_fechar(v->bc);
    pthread_mutex_destroy(&v->mu);
    pthread_cond_destroy(&v->cv_trabalho);
    pthread_cond_destroy(&v->cv_pronto);
    free(v);
}

int64_t vb_total_frames(const VideoBT *v) { return v->total; }
size_t vb_tamanho_frame(const VideoBT *v) { return v->frame_bytes; }

void vb_foco(VideoBT *v, int64_t frame, int passo, int circular)
{
    pthread_mutex_lock(&v->mu);
    v->foco = frame;
    v->passo = passo ? passo : 1;
    v->circular = circular;
    pthread_cond_broadcast(&v->cv_trabalho);
    pthread_mutex_unlock(&v->mu);
}

int vb_pronto(VideoBT *v, int64_t frame)
{
    pthread_mutex_lock(&v->mu);
    Slot *s = tabela_obter(v->indice, frame);
    int r = s && s->estado == S_PRONTO;
    pthread_mutex_unlock(&v->mu);
    return r;
}

const uint8_t *vb_tentar(VideoBT *v, int64_t frame)
{
    const uint8_t *r = NULL;
    pthread_mutex_lock(&v->mu);
    Slot *s = tabela_obter(v->indice, frame);
    if (s && s->estado == S_PRONTO) {
        s->pins++;
        r = s->buf;
    } else if (!s && frame >= 0 && frame < v->total) {
        v->urgente = frame;
        pthread_cond_broadcast(&v->cv_trabalho);
    }
    pthread_mutex_unlock(&v->mu);
    return r;
}

void vb_soltar(VideoBT *v, int64_t frame)
{
    pthread_mutex_lock(&v->mu);
    Slot *s = tabela_obter(v->indice, frame);
    if (s && s->pins > 0)
        s->pins--;
    pthread_cond_broadcast(&v->cv_trabalho); /* pode ter liberado uma vitima */
    pthread_mutex_unlock(&v->mu);
}

const uint8_t *vb_obter(VideoBT *v, int64_t frame)
{
    if (frame < 0 || frame >= v->total)
        return NULL;
    pthread_mutex_lock(&v->mu);
    for (;;) {
        Slot *s = tabela_obter(v->indice, frame);
        if (s && s->estado == S_PRONTO) {
            s->pins++;
            pthread_mutex_unlock(&v->mu);
            return s->buf;
        }
        if (v->erro) {
            pthread_mutex_unlock(&v->mu);
            return NULL;
        }
        if (!s) {
            v->urgente = frame;
            pthread_cond_broadcast(&v->cv_trabalho);
        }
        pthread_cond_wait(&v->cv_pronto, &v->mu);
    }
}

int vb_erro(VideoBT *v)
{
    pthread_mutex_lock(&v->mu);
    int e = v->erro;
    pthread_mutex_unlock(&v->mu);
    return e;
}

void vb_stats(VideoBT *v, VBStats *st)
{
    pthread_mutex_lock(&v->mu);
    st->total_frames = v->total;
    st->carregados = v->carregados;
    st->ms_ultimo = v->ms_ultimo;
    st->ms_medio = v->carregados ? v->ms_total / (double)v->carregados : 0;
    st->bc = v->bc_snap;
    st->prontos = 0;
    for (int i = 0; i < v->nslots; i++)
        if (v->slots[i].estado == S_PRONTO)
            st->prontos++;
    pthread_mutex_unlock(&v->mu);
}
