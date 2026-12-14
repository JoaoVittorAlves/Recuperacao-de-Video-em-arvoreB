/*
 * Player de video yuv420p que le os bytes DIRETAMENTE da arvore B+ (bmais_buscar).
 *
 * Estruturas e tecnicas:
 *  - Arvore B+ em disco: cada frame ocupa varias chaves consecutivas (pedacos de 1 KB).
 *    Frame N comeca no byte N*frame_size => chave (N*frame_size)/chunk.
 *  - Tabela de dispersao (hash com encadeamento + LRU) como cache de frames ja lidos:
 *    chave = numero do frame. Torna retroceder/rebobinar/loop quase instantaneos.
 *  - Filtros aplicados direto nos planos Y/U/V (sem converter para RGB).
 *
 * Uso: player_bmais <arvore.dat> <raiz.dat> <largura> <altura> [fps]
 */
#include <SDL2/SDL.h>

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bmais.h"

/* No Windows o player e compilado como app de janela (-mwindows) e nao tem console:
 * a mensagem vai para stderr e tambem para uma caixa de dialogo (funciona sem SDL_Init). */
static void erro(const char *fmt, ...)
{
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    fprintf(stderr, "%s\n", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Player B+", msg, NULL);
}

/* ------------------------- tabela de dispersao (cache de frames) ------------------------- */
#define HASH_BUCKETS 31
#define CACHE_FRAMES 12            /* 12 x ~11,9 MiB ~ 142 MiB */

typedef struct Entrada {
    long frame;
    uint8_t *dados;
    uint64_t uso;                  /* para LRU */
    struct Entrada *prox;
} Entrada;

typedef struct {
    Entrada *balde[HASH_BUCKETS];
    int quantidade;
    uint64_t relogio;
    uint64_t acertos, falhas;
} Cache;

static unsigned hash_frame(long f) { return (unsigned)((uint64_t)f * 2654435761u) % HASH_BUCKETS; }

static Entrada *cache_buscar(Cache *c, long frame)
{
    for (Entrada *e = c->balde[hash_frame(frame)]; e; e = e->prox)
        if (e->frame == frame) { e->uso = ++c->relogio; c->acertos++; return e; }
    c->falhas++;
    return NULL;
}

/* Remove a entrada menos recentemente usada e devolve seu buffer para reuso. */
static uint8_t *cache_despejar(Cache *c)
{
    Entrada *vit = NULL, **vit_ptr = NULL;
    for (int b = 0; b < HASH_BUCKETS; b++)
        for (Entrada **p = &c->balde[b]; *p; p = &(*p)->prox)
            if (!vit || (*p)->uso < vit->uso) { vit = *p; vit_ptr = p; }
    uint8_t *buf = vit->dados;
    *vit_ptr = vit->prox;
    free(vit);
    c->quantidade--;
    return buf;
}

static Entrada *cache_inserir(Cache *c, long frame, uint8_t *dados)
{
    Entrada *e = malloc(sizeof *e);
    if (!e)
        return NULL;
    e->frame = frame; e->dados = dados; e->uso = ++c->relogio;
    unsigned h = hash_frame(frame);
    e->prox = c->balde[h]; c->balde[h] = e;
    c->quantidade++;
    return e;
}

static void cache_liberar(Cache *c)
{
    for (int b = 0; b < HASH_BUCKETS; b++)
        while (c->balde[b]) {
            Entrada *e = c->balde[b];
            c->balde[b] = e->prox;
            free(e->dados);
            free(e);
        }
    c->quantidade = 0;
}

/* ------------------------------------ leitura via B+ ------------------------------------ */
typedef struct {
    BMais arvore;
    size_t chunk;          /* bytes por chave (tamanhoDados da chave 0) */
    size_t frame_size;
    long   frames;         /* total de frames no arquivo */
} Video;

/* Le um frame completo chamando bmais_buscar para cada chave que o compoe. */
static int ler_frame(Video *v, long frame, uint8_t *dest)
{
    static tItem item;
    uint64_t off = (uint64_t)frame * v->frame_size;
    int chave = (int)(off / v->chunk);
    size_t pular = (size_t)(off % v->chunk), copiado = 0;

    while (copiado < v->frame_size) {
        if (!bmais_buscar(&v->arvore, chave, &item)) return -1;
        size_t disp = (size_t)item.tamanhoDados;
        if (pular >= disp) return -1;
        size_t n = disp - pular;
        if (n > v->frame_size - copiado) n = v->frame_size - copiado;
        memcpy(dest + copiado, item.dados + pular, n);
        copiado += n; pular = 0; chave++;
    }
    return 0;
}

/* Descobre quantas chaves existem (chaves sao 0..N-1 sem buracos): busca exponencial + binaria. */
static long contar_chaves(BMais *a, tItem *ultimo)
{
    if (!bmais_buscar(a, 0, ultimo)) return 0;
    long lo = 0, hi = 1;
    while (bmais_buscar(a, (int)hi, ultimo)) { lo = hi; hi *= 2; if (hi > INT32_MAX) { hi = INT32_MAX; break; } }
    while (hi - lo > 1) {
        long mid = (lo + hi) / 2;
        if (bmais_buscar(a, (int)mid, ultimo)) lo = mid; else hi = mid;
    }
    bmais_buscar(a, (int)lo, ultimo);
    return lo + 1;
}

/* ---------------------------------------- filtros ---------------------------------------- */
enum { F_CINZA = 1, F_NEGATIVO = 2, F_ESPELHO = 4 };

static void aplicar_filtros(uint8_t *f, int w, int h, int flags, int brilho)
{
    size_t ys = (size_t)w * h, us = ys / 4;
    uint8_t *Y = f, *U = f + ys, *V = f + ys + us;

    if (brilho)
        for (size_t i = 0; i < ys; i++) {
            int x = Y[i] + brilho;
            Y[i] = (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x);
        }
    if (flags & F_NEGATIVO)
        for (size_t i = 0; i < ys; i++) Y[i] = 255 - Y[i];       /* U/V mantidos: inverte a luminancia */
    if (flags & F_CINZA) { memset(U, 128, us); memset(V, 128, us); }
    if (flags & F_ESPELHO) {
        for (int y = 0; y < h; y++) {
            uint8_t *r = Y + (size_t)y * w;
            for (int x = 0; x < w / 2; x++) { uint8_t t = r[x]; r[x] = r[w - 1 - x]; r[w - 1 - x] = t; }
        }
        for (int p = 0; p < 2; p++) {
            uint8_t *pl = p ? V : U;
            for (int y = 0; y < h / 2; y++) {
                uint8_t *r = pl + (size_t)y * (w / 2);
                for (int x = 0; x < w / 4; x++) { uint8_t t = r[x]; r[x] = r[w / 2 - 1 - x]; r[w / 2 - 1 - x] = t; }
            }
        }
    }
}

/* ------------------------------------------ main ------------------------------------------ */
int main(int argc, char **argv)
{
    if (argc < 5 || argc > 6) {
        erro("Uso: %s <arvore.dat> <raiz.dat> <largura> <altura> [fps]\n"
             "Exemplo: %s C:/videoB/arquivo.dat C:/videoB/raizABM.dat 3840 2160 30", argv[0], argv[0]);
        return 1;
    }
    int width = atoi(argv[3]), height = atoi(argv[4]);
    double fps_base = argc == 6 ? atof(argv[5]) : 30.0;
    if (width <= 0 || height <= 0 || (width % 4) || (height % 2) || fps_base <= 0) {
        erro("Parametros invalidos (largura multipla de 4, altura par).");
        return 1;
    }

    Video v;
    if (!bmais_abrir_leitura(&v.arvore, argv[1], argv[2])) {
        erro("Nao foi possivel abrir a arvore:\n%s\n%s", argv[1], argv[2]);
        return 1;
    }
    static tItem ultimo;
    long chaves = contar_chaves(&v.arvore, &ultimo);
    if (chaves == 0) { erro("Arvore vazia."); return 1; }
    tItem primeiro;
    bmais_buscar(&v.arvore, 0, &primeiro);
    v.chunk = (size_t)primeiro.tamanhoDados;
    v.frame_size = (size_t)width * height * 3 / 2;
    uint64_t total_bytes = (uint64_t)(chaves - 1) * v.chunk + (uint64_t)ultimo.tamanhoDados;
    v.frames = (long)(total_bytes / v.frame_size);
    printf("Chaves: %ld | chunk: %zu B | bytes: %llu | frame: %zu B | frames: %ld (%.1f s a %.0f fps)\n",
           chaves, v.chunk, (unsigned long long)total_bytes, v.frame_size, v.frames,
           v.frames / fps_base, fps_base);
    fflush(stdout);
    if (v.frames == 0) { erro("Menos de um frame completo (%llu bytes).", (unsigned long long)total_bytes); return 1; }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        erro("SDL_Init: %s", SDL_GetError()); return 1;
    }
    SDL_Window *win = SDL_CreateWindow("Player B+", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       width > 1280 ? 1280 : width,
                                       width > 1280 ? (int)((long)height * 1280 / width) : height,
                                       SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED) : NULL;
    if (win && !ren) ren = SDL_CreateRenderer(win, -1, 0);
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, width, height) : NULL;
    if (!tex) { erro("SDL: %s", SDL_GetError()); return 1; }
    SDL_RenderSetLogicalSize(ren, width, height);

    Cache cache; memset(&cache, 0, sizeof cache);
    uint8_t *trabalho = malloc(v.frame_size);       /* copia com filtros aplicados */
    if (!trabalho) { erro("Sem memoria para um frame (%zu bytes).", v.frame_size); return 1; }

    long atual = 0;
    int dir = 1, pausado = 0, loop = 1, filtros = 0, brilho = 0, rodando = 1, redesenhar = 1;
    int fim = 0;            /* parou no ultimo frame (ou no primeiro, em reverso) com loop desligado */
    double fps = fps_base;
    const double freq = (double)SDL_GetPerformanceFrequency();
    double proximo = SDL_GetPerformanceCounter() / freq;
    double ult_titulo = 0, ult_leitura_ms = 0;

    while (rodando) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) rodando = 0;
            else if (e.type == SDL_KEYDOWN) {
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: case SDLK_q: rodando = 0; break;
                case SDLK_SPACE:
                    if (pausado && fim) {   /* play depois do fim: recomeca, como um player comum */
                        atual = dir > 0 ? 0 : v.frames - 1;
                        redesenhar = 1;
                    }
                    pausado = !pausado; fim = 0; break;
                case SDLK_r: dir = -dir; break;
                case SDLK_l:
                    loop = !loop;
                    if (loop && fim) { fim = 0; pausado = 0; }   /* religou o loop parado no fim: continua */
                    break;
                case SDLK_RIGHT: pausado = 1; fim = 0; atual = (atual + 1) % v.frames; redesenhar = 1; break;
                case SDLK_LEFT:  pausado = 1; fim = 0; atual = (atual + v.frames - 1) % v.frames; redesenhar = 1; break;
                case SDLK_HOME: atual = 0; fim = 0; redesenhar = 1; break;
                case SDLK_END:  atual = v.frames - 1; fim = 0; redesenhar = 1; break;
                case SDLK_UP:   if (fps < 480) fps *= 2; break;
                case SDLK_DOWN: if (fps > 1)   fps /= 2; break;
                case SDLK_0:    fps = fps_base; break;
                case SDLK_g: filtros ^= F_CINZA; redesenhar = 1; break;
                case SDLK_n: filtros ^= F_NEGATIVO; redesenhar = 1; break;
                case SDLK_m: filtros ^= F_ESPELHO; redesenhar = 1; break;
                case SDLK_RIGHTBRACKET: if (brilho < 100) brilho += 20; redesenhar = 1; break;
                case SDLK_LEFTBRACKET:  if (brilho > -100) brilho -= 20; redesenhar = 1; break;
                case SDLK_c: filtros = 0; brilho = 0; redesenhar = 1; break;
                }
            }
        }
        if (!rodando) break;

        double agora = SDL_GetPerformanceCounter() / freq;
        int avancar = !pausado && agora >= proximo;
        if (avancar) {
            long n = atual + dir;
            if (n >= v.frames || n < 0) {
                if (loop) n = (n < 0) ? v.frames - 1 : 0; else { pausado = 1; fim = 1; n = atual; avancar = 0; }
            }
            atual = n;
            proximo += 1.0 / fps;
            if (proximo < agora - 0.25) proximo = agora;     /* nao acumula atraso */
        }

        if (avancar || redesenhar) {
            redesenhar = 0;
            double t0 = SDL_GetPerformanceCounter() / freq;
            Entrada *en = cache_buscar(&cache, atual);
            if (!en) {
                uint8_t *buf = cache.quantidade >= CACHE_FRAMES ? cache_despejar(&cache) : malloc(v.frame_size);
                if (!buf) { erro("Sem memoria para o cache de frames."); break; }
                if (ler_frame(&v, atual, buf) != 0) {
                    erro("Erro lendo o frame %ld da arvore.", atual);
                    free(buf); break;
                }
                en = cache_inserir(&cache, atual, buf);
                if (!en) { erro("Sem memoria para o cache de frames."); free(buf); break; }
            }
            const uint8_t *f = en->dados;
            if (filtros || brilho) {
                memcpy(trabalho, f, v.frame_size);
                aplicar_filtros(trabalho, width, height, filtros, brilho);
                f = trabalho;
            }
            size_t ys = (size_t)width * height;
            SDL_UpdateYUVTexture(tex, NULL, f, width, f + ys, width / 2, f + ys + ys / 4, width / 2);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
            ult_leitura_ms = (SDL_GetPerformanceCounter() / freq - t0) * 1000.0;
        } else {
            SDL_Delay(1);
        }

        if (agora - ult_titulo > 0.25) {
            ult_titulo = agora;
            char t[256];
            snprintf(t, sizeof t, "Frame %ld/%ld | %.1f fps %s%s | %s | %s%s%s br%+d | cache %llu/%llu | %.0f ms/frame",
                     atual + 1, v.frames, fps, dir > 0 ? ">" : "< (reverso)",
                     fim ? " [fim - ESPACO recomeca]" : pausado ? " [pausa]" : "",
                     loop ? "loop" : "sem loop",
                     filtros & F_CINZA ? "cinza " : "", filtros & F_NEGATIVO ? "neg " : "",
                     filtros & F_ESPELHO ? "espelho" : "", brilho,
                     (unsigned long long)cache.acertos, (unsigned long long)(cache.acertos + cache.falhas),
                     ult_leitura_ms);
            SDL_SetWindowTitle(win, t);
        }
    }

    cache_liberar(&cache);
    free(trabalho);
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    bmais_fechar(&v.arvore);
    return 0;
}
