/* Player de video yuv420p que le os bytes diretamente da arvore B+.
 *
 *  - SDL2 apenas exibe; os quadros vem de video_btree (busca na arvore B+).
 *  - Reproducao normal/invertida, velocidades de 0.125x a 8x, passo a passo,
 *    saltos, loop, filtros, tela cheia e captura de quadro. */
#include "portavel.h"

#include <SDL2/SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raiz_util.h"
#include "video_btree.h"

static const double VELOCIDADES[] = {0.125, 0.25, 0.5, 1, 2, 4, 8};
#define N_VEL ((int)(sizeof VELOCIDADES / sizeof VELOCIDADES[0]))

static const char *NOMES_FILTRO[] = {"nenhum", "cinza", "negativo", "sepia",
                                     "bordas (Sobel)", "espelho horizontal",
                                     "espelho vertical"};
#define N_FILTROS ((int)(sizeof NOMES_FILTRO / sizeof NOMES_FILTRO[0]))

/* ---------------------------------------------------------------- filtros */

static void filtro_bordas(const uint8_t *y, uint8_t *dy, int w, int h)
{
    memset(dy, 0, (size_t)w * (size_t)h);
    for (int j = 1; j < h - 1; j++) {
        const uint8_t *r0 = y + (size_t)(j - 1) * w, *r1 = r0 + w, *r2 = r1 + w;
        uint8_t *o = dy + (size_t)j * w;
        for (int i = 1; i < w - 1; i++) {
            int gx = (r0[i + 1] + 2 * r1[i + 1] + r2[i + 1]) - (r0[i - 1] + 2 * r1[i - 1] + r2[i - 1]);
            int gy = (r2[i - 1] + 2 * r2[i] + r2[i + 1]) - (r0[i - 1] + 2 * r0[i] + r0[i + 1]);
            int m = abs(gx) + abs(gy);
            o[i] = (uint8_t)(m > 255 ? 255 : m);
        }
    }
}

static void espelha_linhas(const uint8_t *s, uint8_t *d, int w, int h)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            d[(size_t)j * w + i] = s[(size_t)j * w + (w - 1 - i)];
}

static void inverte_linhas(const uint8_t *s, uint8_t *d, int w, int h)
{
    for (int j = 0; j < h; j++)
        memcpy(d + (size_t)j * w, s + (size_t)(h - 1 - j) * w, (size_t)w);
}

/* dst e src sao quadros completos yuv420p (planos Y, U, V em sequencia). */
static void aplicar_filtro(int filtro, const uint8_t *src, uint8_t *dst, int w, int h)
{
    size_t ny = (size_t)w * (size_t)h, nc = ny / 4;
    const uint8_t *sy = src, *su = src + ny, *sv = su + nc;
    uint8_t *dy = dst, *du = dst + ny, *dv = du + nc;

    switch (filtro) {
    case 1: /* cinza: mantem a luminancia, zera a crominancia */
        memcpy(dy, sy, ny);
        memset(du, 128, nc);
        memset(dv, 128, nc);
        break;
    case 2: /* negativo */
        for (size_t i = 0; i < ny; i++)
            dy[i] = (uint8_t)(255 - sy[i]);
        for (size_t i = 0; i < nc; i++) {
            du[i] = (uint8_t)(255 - su[i]);
            dv[i] = (uint8_t)(255 - sv[i]);
        }
        break;
    case 3: /* sepia: luminancia original, crominancia fixa amarronzada */
        memcpy(dy, sy, ny);
        memset(du, 100, nc);
        memset(dv, 155, nc);
        break;
    case 4: /* bordas */
        filtro_bordas(sy, dy, w, h);
        memset(du, 128, nc);
        memset(dv, 128, nc);
        break;
    case 5: /* espelho horizontal */
        espelha_linhas(sy, dy, w, h);
        espelha_linhas(su, du, w / 2, h / 2);
        espelha_linhas(sv, dv, w / 2, h / 2);
        break;
    case 6: /* espelho vertical */
        inverte_linhas(sy, dy, w, h);
        inverte_linhas(su, du, w / 2, h / 2);
        inverte_linhas(sv, dv, w / 2, h / 2);
        break;
    default:
        memcpy(dst, src, ny + 2 * nc);
    }
}

/* ------------------------------------------------------------- utilidades */

static uint8_t limita(double x)
{
    return (uint8_t)(x < 0 ? 0 : (x > 255 ? 255 : x + 0.5));
}

/* Salva o quadro exibido como PPM (conversao BT.709, faixa limitada). */
static int salvar_ppm(const uint8_t *yuv, int w, int h, const char *nome)
{
    FILE *f = fopen(nome, "wb");
    if (!f)
        return 0;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    size_t ny = (size_t)w * (size_t)h;
    const uint8_t *py = yuv, *pu = yuv + ny, *pv = pu + ny / 4;
    uint8_t *linha = malloc((size_t)w * 3);
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            double Y = 1.164 * (py[(size_t)j * w + i] - 16);
            double U = pu[(size_t)(j / 2) * (w / 2) + i / 2] - 128;
            double V = pv[(size_t)(j / 2) * (w / 2) + i / 2] - 128;
            linha[3 * i] = limita(Y + 1.793 * V);
            linha[3 * i + 1] = limita(Y - 0.213 * U - 0.533 * V);
            linha[3 * i + 2] = limita(Y + 2.112 * U);
        }
        fwrite(linha, 1, (size_t)w * 3, f);
    }
    free(linha);
    fclose(f);
    return 1;
}

static double mover(double pos, double delta, int64_t total, int circular)
{
    double p = pos + delta;
    if (circular) {
        p = fmod(p, (double)total);
        if (p < 0)
            p += (double)total;
    } else if (p < 0) {
        p = 0;
    } else if (p > (double)(total - 1)) {
        p = (double)(total - 1);
    }
    return p;
}

static void uso(const char *p)
{
    fprintf(stderr,
            "Uso: %s <arvore.dat> [opcoes]\n"
            "  --raiz raiz.dat   arquivo com a raiz (senao a raiz e descoberta no arquivo)\n"
            "  --largura N       (padrao 3840)\n"
            "  --altura N        (padrao 2160)\n"
            "  --fps N           quadros por segundo (padrao 30)\n"
            "  --cache N         quadros antecipados em memoria (padrao 12, ~12 MB cada em 4K)\n"
            "  --threads N       threads que leem quadros da arvore em paralelo (padrao 4, max %d)\n"
            "  --loop            reproducao circular\n",
            p, VB_MAX_CARREGADORES);
}

/* ------------------------------------------------------------------- main */

int main(int argc, char **argv)
{
    if (argc < 2) {
        uso(argv[0]);
        return 1;
    }
    const char *arvore = argv[1], *raiz_dat = NULL;
    int w = 3840, h = 2160, fps = 30, cache = 12, threads = 4, loop = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--raiz") && i + 1 < argc)
            raiz_dat = argv[++i];
        else if (!strcmp(argv[i], "--largura") && i + 1 < argc)
            w = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--altura") && i + 1 < argc)
            h = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc)
            fps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cache") && i + 1 < argc)
            cache = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--threads") && i + 1 < argc)
            threads = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--loop"))
            loop = 1;
        else {
            uso(argv[0]);
            return 1;
        }
    }
    if (fps <= 0)
        fps = 30;

    int raiz = raiz_dat ? ler_raiz_arquivo(raiz_dat) : -1;
    if (raiz < 0) {
        printf("Procurando a raiz da arvore no arquivo...\n");
        fflush(stdout);
        raiz = descobrir_raiz(arvore, NULL);
    }
    if (raiz < 0) {
        fprintf(stderr, "Raiz da arvore nao encontrada.\n");
        return 1;
    }
    printf("raiz: no %d\n", raiz);

    VideoBT *vb = vb_abrir(arvore, raiz, w, h, cache, threads);
    if (!vb)
        return 1;
    const int64_t total = vb_total_frames(vb);
    const size_t frame_bytes = vb_tamanho_frame(vb);
    printf("%lld quadros %dx%d (%.1f s a %d fps)\n", (long long)total, w, h,
           (double)total / fps, fps);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
        vb_fechar(vb);
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    int jw = 1280, jh = (int)((int64_t)1280 * h / w);
    SDL_Window *janela = SDL_CreateWindow("Player B+", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, jw, jh, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *rend = janela ? SDL_CreateRenderer(janela, -1,
                                                     SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC)
                                : NULL;
    SDL_Texture *tex = rend ? SDL_CreateTexture(rend, SDL_PIXELFORMAT_IYUV,
                                                SDL_TEXTUREACCESS_STREAMING, w, h)
                            : NULL;
    uint8_t *trab = malloc(frame_bytes); /* quadro filtrado */
    if (!tex || !trab) {
        fprintf(stderr, "Falha ao iniciar SDL/memoria: %s\n", SDL_GetError());
        free(trab);
        if (tex)
            SDL_DestroyTexture(tex);
        if (rend)
            SDL_DestroyRenderer(rend);
        if (janela)
            SDL_DestroyWindow(janela);
        SDL_Quit();
        vb_fechar(vb);
        return 1;
    }
    SDL_RenderSetLogicalSize(rend, w, h); /* mantem a proporcao ao redimensionar */

    printf("Teclas: ESPACO pausa | setas esq/dir passo | cima/baixo velocidade | R inverte\n"
           "        L loop | PgUp/PgDn +-1 s | Home/End | 0-6 filtros | S salva PPM | F tela cheia | Q sai\n");

    double pos = 0, acum = 0, freq = (double)SDL_GetPerformanceFrequency();
    int dir = 1, tocando = 1, vel_i = 3, filtro = 0, rodando = 1, tela_cheia = 0;
    int64_t exibido = -1, pin = -1, foco_f = -1;
    int exibido_filtro = -1, foco_passo = 0, foco_loop = -1, esperando = 0;
    const uint8_t *buf_exibido = NULL;
    uint64_t t_ant = SDL_GetPerformanceCounter(), t_titulo = t_ant;
    int trocas = 0;
    double fps_real = 0;

    while (rodando) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                rodando = 0;
            } else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                int64_t atual = (int64_t)pos;
                if (k == SDLK_ESCAPE || k == SDLK_q) {
                    rodando = 0;
                } else if (k == SDLK_SPACE) {
                    tocando = !tocando;
                    if (tocando && !loop && dir > 0 && atual >= total - 1)
                        pos = 0;
                    if (tocando && !loop && dir < 0 && atual <= 0)
                        pos = (double)(total - 1);
                } else if (k == SDLK_RIGHT || k == SDLK_LEFT) {
                    tocando = 0;
                    pos = mover(floor(pos), k == SDLK_RIGHT ? 1 : -1, total, loop);
                } else if (k == SDLK_UP) {
                    if (vel_i < N_VEL - 1)
                        vel_i++;
                } else if (k == SDLK_DOWN) {
                    if (vel_i > 0)
                        vel_i--;
                } else if (k == SDLK_r) {
                    dir = -dir;
                } else if (k == SDLK_l) {
                    loop = !loop;
                } else if (k == SDLK_HOME) {
                    pos = 0;
                } else if (k == SDLK_END) {
                    pos = (double)(total - 1);
                } else if (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) {
                    pos = mover(pos, k == SDLK_PAGEDOWN ? fps : -fps, total, loop);
                } else if (k >= SDLK_0 && k < SDLK_0 + N_FILTROS) {
                    filtro = (int)(k - SDLK_0);
                } else if (k == SDLK_f) {
                    tela_cheia = !tela_cheia;
                    SDL_SetWindowFullscreen(janela, tela_cheia ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                } else if (k == SDLK_s && buf_exibido) {
                    char nome[64];
                    snprintf(nome, sizeof nome, "frame_%06lld.ppm", (long long)exibido);
                    printf(salvar_ppm(buf_exibido, w, h, nome) ? "salvo: %s\n" : "falha ao salvar %s\n", nome);
                }
            }
        }

        uint64_t agora = SDL_GetPerformanceCounter();
        double dt = (double)(agora - t_ant) / freq;
        t_ant = agora;

        /* Avanca a reproducao em passos inteiros de quadros. Ate 1x, mostra todos
         * os quadros (intervalo = 1/(vel*fps)); acima de 1x, pula quadros: mostra
         * 1 a cada 'passo' quadros, mantendo ~fps quadros por segundo na tela.
         * Assim a leitura da arvore custa o mesmo que a 1x e o quadro seguinte
         * e exatamente o que o carregador antecipa (foco + passo).
         * Se o proximo quadro ainda nao foi lido, espera por ele (sem acumular
         * atraso para nao dar saltos depois). */
        esperando = 0;
        const int passo_exib = VELOCIDADES[vel_i] > 1 ? (int)(VELOCIDADES[vel_i] + 0.5) : 1;
        const double intervalo = passo_exib / (VELOCIDADES[vel_i] * fps);
        if (tocando) {
            acum += dt;
            if (acum >= intervalo) {
                double novo = pos + (double)dir * passo_exib;
                if (novo >= (double)total) {
                    if (loop)
                        novo = fmod(novo, (double)total);
                    else {
                        novo = (double)(total - 1);
                        tocando = 0;
                    }
                } else if (novo < 0) {
                    if (loop) {
                        novo = fmod(novo, (double)total) + (double)total;
                        if (novo >= (double)total)
                            novo -= (double)total;
                    } else {
                        novo = 0;
                        tocando = 0;
                    }
                }
                int64_t nf = (int64_t)novo;
                if (!tocando || nf == (int64_t)pos || vb_pronto(vb, nf)) {
                    pos = novo;
                    acum -= intervalo;
                } else {
                    esperando = 1;
                }
                if (acum > intervalo)
                    acum = intervalo; /* sem rajadas de recuperacao */
            }
        } else {
            acum = 0;
        }

        int64_t atual = (int64_t)pos;
        if (atual >= total)
            atual = total - 1;
        int passo = dir * passo_exib;
        if (atual != foco_f || passo != foco_passo || loop != foco_loop) {
            vb_foco(vb, atual, passo, loop);
            foco_f = atual;
            foco_passo = passo;
            foco_loop = loop;
        }

        if (atual != exibido || filtro != exibido_filtro) {
            const uint8_t *q = vb_tentar(vb, atual);
            if (q) {
                const uint8_t *fonte = q;
                if (filtro) {
                    aplicar_filtro(filtro, q, trab, w, h);
                    fonte = trab;
                }
                size_t ny = (size_t)w * (size_t)h;
                if (SDL_UpdateYUVTexture(tex, NULL, fonte, w, fonte + ny, w / 2,
                                         fonte + ny + ny / 4, w / 2) != 0) {
                    fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
                    rodando = 0;
                }
                if (pin >= 0)
                    vb_soltar(vb, pin);
                pin = atual;
                if (atual != exibido)
                    trocas++;
                exibido = atual;
                exibido_filtro = filtro;
                buf_exibido = fonte;
            } else {
                esperando = 1;
            }
        }

        if (vb_erro(vb)) {
            fprintf(stderr, "Erro de leitura na arvore B+; encerrando.\n");
            rodando = 0;
        }

        if (exibido >= 0) {
            SDL_RenderClear(rend);
            SDL_RenderCopy(rend, tex, NULL, NULL);
            SDL_RenderPresent(rend);
        }

        double desde = (double)(agora - t_titulo) / freq;
        if (desde >= 0.5) {
            fps_real = trocas / desde;
            trocas = 0;
            t_titulo = agora;
            VBStats st;
            vb_stats(vb, &st);
            char titulo[256];
            snprintf(titulo, sizeof titulo,
                     "Player B+ | quadro %lld/%lld | %s%.3gx %s | filtro: %s | %.1f fps | "
                     "cache %d | leitura %.0f ms/quadro%s",
                     (long long)exibido + 1, (long long)total, dir < 0 ? "<< " : "",
                     VELOCIDADES[vel_i], tocando ? "" : "(pausa)", NOMES_FILTRO[filtro], fps_real,
                     st.prontos, st.ms_medio, esperando ? " | carregando..." : "");
            SDL_SetWindowTitle(janela, titulo);
        }
        SDL_Delay(1);
    }

    if (pin >= 0)
        vb_soltar(vb, pin);
    vb_fechar(vb);
    free(trab);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(rend);
    SDL_DestroyWindow(janela);
    SDL_Quit();
    return 0;
}
