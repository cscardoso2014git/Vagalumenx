/* Vagalume - port para Nintendo Switch (homebrew, libnx + SDL2 + SDL2_ttf).
 *
 * Controles no Switch:
 *   analogico esquerdo / direcional ... mover a foto
 *   arrastar o dedo na tela ........... mover a foto (modo portatil)
 *   A ou toque na tela ................ jogar / jogar de novo
 *   + ................................. sair
 *
 * O mesmo codigo compila no PC (Linux/macOS/Windows) para testar:
 * setas = mover, Enter/Espaco = jogar, Esc = sair, mouse arrastando = mover.
 */
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "game.h"

#ifdef __SWITCH__
#include <switch.h>
#define ASSET_DIR "romfs:/"
#define SAVE_DIR  "sdmc:/switch/Vagalume"
#else
#define ASSET_DIR "romfs/"
#define SAVE_DIR  "."
#endif
#define SAVE_FILE SAVE_DIR "/best.txt"

static const SDL_Color INK     = {255, 244, 220, 255};
static const SDL_Color GLOW    = {255, 209, 102, 255};
static const SDL_Color BTN_TXT = { 58,  33,  80, 255};

/* ------------------------------------------------------------ texturas -- */
typedef struct { SDL_Texture *t; int w, h; } Tex;

static Tex load_tex(SDL_Renderer *r, const char *name) {
    Tex out = {NULL, 0, 0};
    char path[256];
    snprintf(path, sizeof path, "%s%s", ASSET_DIR, name);
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "nao achei %s\n", path); return out; }
    uint32_t hdr[2];
    if (fread(hdr, 4, 2, f) != 2) { fclose(f); return out; }
    int w = (int)hdr[0], h = (int)hdr[1];
    size_t n = (size_t)w * h * 4;
    uint8_t *px = (uint8_t *)malloc(n);
    if (px && fread(px, 1, n, f) == n) {
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
        if (s) {
            out.t = SDL_CreateTextureFromSurface(r, s);
            out.w = w; out.h = h;
            SDL_FreeSurface(s);
            if (out.t) SDL_SetTextureBlendMode(out.t, SDL_BLENDMODE_BLEND);
        }
    }
    free(px);
    fclose(f);
    return out;
}

static void draw_tex(SDL_Renderer *r, const Tex *t, float cx, float cy, float w, float h) {
    if (!t->t) return;
    SDL_FRect d = {cx - w / 2, cy - h / 2, w, h};
    SDL_RenderCopyF(r, t->t, NULL, &d);
}

/* --------------------------------------------------------------- texto -- */
typedef struct { SDL_Texture *t; int w, h; char s[200]; } Label;

static TTF_Font *open_font(int px) {
#ifdef __SWITCH__
    PlFontData fd;
    if (R_FAILED(plGetSharedFontByType(&fd, PlSharedFontType_Standard))) return NULL;
    return TTF_OpenFontRW(SDL_RWFromMem(fd.address, fd.size), 1, px);
#else
    const char *p = getenv("VAGALUME_FONT");   /* no PC: aponte para um .ttf */
    return TTF_OpenFont(p ? p : "romfs/font.ttf", px);
#endif
}

static void label_set(SDL_Renderer *r, Label *l, TTF_Font *f, const char *s, SDL_Color c, int wrap) {
    if (!f || (l->t && strcmp(l->s, s) == 0)) return;
    if (l->t) { SDL_DestroyTexture(l->t); l->t = NULL; }
    snprintf(l->s, sizeof l->s, "%s", s);
    SDL_Surface *sf = wrap ? TTF_RenderUTF8_Blended_Wrapped(f, s, c, (Uint32)wrap)
                           : TTF_RenderUTF8_Blended(f, s, c);
    if (!sf) return;
    l->w = sf->w; l->h = sf->h;
    l->t = SDL_CreateTextureFromSurface(r, sf);
    SDL_FreeSurface(sf);
}

static void label_draw(SDL_Renderer *r, const Label *l, float x, float y) {
    if (!l->t) return;
    SDL_FRect d = {x, y, (float)l->w, (float)l->h};
    SDL_RenderCopyF(r, l->t, NULL, &d);
}

/* -------------------------------------------------------------- recorde -- */
static int load_best(void) {
    int b = 0;
    FILE *f = fopen(SAVE_FILE, "r");
    if (f) { if (fscanf(f, "%d", &b) != 1) b = 0; fclose(f); }
    return b < 0 ? 0 : b;
}

static void save_best(int b) {
#ifdef __SWITCH__
    mkdir("sdmc:/switch", 0777);
    mkdir(SAVE_DIR, 0777);
#endif
    FILE *f = fopen(SAVE_FILE, "w");
    if (f) { fprintf(f, "%d\n", b); fclose(f); }
}

/* -------------------------------------------------------------- entrada -- */
typedef struct {
    int   start, quit, has_move_to;
    float move_to, move_by;     /* move_by: pixels por passo de 1/60 s */
} Input;

#ifdef __SWITCH__
static int g_touch_prev = 0;

static void read_input(PadState *pad, Input *in) {
    padUpdate(pad);
    u64 down = padGetButtonsDown(pad), held = padGetButtons(pad);
    if (down & HidNpadButton_Plus) in->quit = 1;
    if (down & HidNpadButton_A)    in->start = 1;

    HidAnalogStickState st = padGetStickPos(pad, 0);
    float ax = st.x / 32767.0f, m = fabsf(ax);
    ax = (m < 0.15f) ? 0.0f : copysignf((m - 0.15f) / 0.85f, ax);   /* zona morta */
    in->move_by = ax * 16.0f;
    if (held & HidNpadButton_Left)  in->move_by -= 14.0f;
    if (held & HidNpadButton_Right) in->move_by += 14.0f;

    HidTouchScreenState ts = {0};
    int touching = hidGetTouchScreenStates(&ts, 1) && ts.count > 0;
    if (touching) {
        in->has_move_to = 1;
        in->move_to = (float)ts.touches[0].x;       /* tela de toque: 1280x720 */
        if (!g_touch_prev) in->start = 1;           /* toque novo = "Jogar"   */
    }
    g_touch_prev = touching;
}
#else
static int g_mouse_prev = 0;

static void read_input(void *unused, Input *in) {
    (void)unused;
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    if (k[SDL_SCANCODE_ESCAPE]) in->quit = 1;
    if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_SPACE]) in->start = 1;
    if (k[SDL_SCANCODE_LEFT])  in->move_by -= 14.0f;
    if (k[SDL_SCANCODE_RIGHT]) in->move_by += 14.0f;
    int mx, my;
    int btn = (SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) != 0;
    if (btn) { in->has_move_to = 1; in->move_to = (float)mx; if (!g_mouse_prev) in->start = 1; }
    g_mouse_prev = btn;
}
#endif

/* ---------------------------------------------------------------- jogo --- */
typedef struct {
    SDL_Renderer *ren;
    Tex bg, player, good, wasp, glow_gold, glow_red, dot, heart;
    TTF_Font *f_score, *f_title, *f_msg, *f_btn, *f_hint;
    Label l_score, l_title, l_msg, l_btn, l_hint;
} Gfx;

static void draw_scene(Gfx *gx, const Game *g, float tt) {
    SDL_Renderer *r = gx->ren;
    SDL_RenderCopy(r, gx->bg.t, NULL, NULL);

    /* estrelas */
    if (gx->dot.t) {
        SDL_SetTextureColorMod(gx->dot.t, INK.r, INK.g, INK.b);
        for (int i = 0; i < MAX_STARS; i++) {
            const Star *s = &g->stars[i];
            float a = 0.4f + 0.3f * sinf(tt / 40.0f + s->x);
            SDL_SetTextureAlphaMod(gx->dot.t, (Uint8)(a * 255));
            draw_tex(r, &gx->dot, s->x, s->y, s->r * 2, s->r * 2);
        }
        SDL_SetTextureAlphaMod(gx->dot.t, 255);
    }

    /* fotos que caem */
    for (int i = 0; i < g->nitems; i++) {
        const Item *o = &g->items[i];
        if (o->wasp) {
            draw_tex(r, &gx->glow_red, o->x, o->y, 32 * SCALE * 2, 32 * SCALE * 2);
            draw_tex(r, &gx->wasp, o->x, o->y, (float)gx->wasp.w, (float)gx->wasp.h);
        } else {
            float rr = (34.0f + 4.0f * sinf(tt / 8.0f + o->ph)) * SCALE;
            draw_tex(r, &gx->glow_gold, o->x, o->y, rr * 2, rr * 2);
            draw_tex(r, &gx->good, o->x, o->y, (float)gx->good.w, (float)gx->good.h);
        }
    }

    /* jogador */
    draw_tex(r, &gx->player, g->jar.x, g->jar.y, (float)gx->player.w, (float)gx->player.h);

    /* HUD: pontos (esq.) e vidas (dir.) */
    char buf[200];
    snprintf(buf, sizeof buf, "%d", g->score);
    label_set(r, &gx->l_score, gx->f_score, buf, INK, 0);
    label_draw(r, &gx->l_score, 27, 18);
    float hh = 34.0f, hw = gx->heart.h ? gx->heart.w * hh / gx->heart.h : hh;
    float hy = 18 + (gx->l_score.h ? (gx->l_score.h - hh) / 2 : 6) + hh / 2;
    for (int i = 0; i < g->lives; i++)
        draw_tex(r, &gx->heart, GAME_W - 27 - hw / 2 - i * (hw + 10), hy, hw, hh);
}

static void draw_panel(Gfx *gx, const Game *g) {
    SDL_Renderer *r = gx->ren;
    char buf[200];

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 43, 27, 61, 209);                 /* rgba(43,27,61,.82) */
    SDL_FRect all = {0, 0, GAME_W, GAME_H};
    SDL_RenderFillRectF(r, &all);

    label_set(r, &gx->l_title, gx->f_title, g->over ? "Fim de jogo" : "Vagalume", GLOW, 0);

    if (g->over) {
        snprintf(buf, sizeof buf, "Você pegou %d %s. %s", g->score, g->score == 1 ? "foto" : "fotos",
                 g->new_best ? "Novo recorde!" : "");
        if (!g->new_best) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "Recorde: %d.", g->best);
    } else {
        snprintf(buf, sizeof buf,
                 "Mova a foto com o analógico, o direcional ou arrastando o dedo na tela, "
                 "e pegue as fotos que caem. Fuja da foto com borda vermelha!");
        if (g->best) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), " Recorde: %d.", g->best);
    }
#if SDL_TTF_VERSION_ATLEAST(2, 20, 0)
    if (gx->f_msg) TTF_SetFontWrappedAlign(gx->f_msg, TTF_WRAPPED_ALIGN_CENTER);
#endif
    label_set(r, &gx->l_msg, gx->f_msg, buf, INK, 760);
    label_set(r, &gx->l_btn, gx->f_btn, g->over ? "Jogar de novo" : "Jogar", BTN_TXT, 0);
    label_set(r, &gx->l_hint, gx->f_hint, "Aperte A ou toque na tela   |   + para sair", INK, 0);

    const float gap = 21.0f;
    float bw = gx->l_btn.w + 2 * 57.0f, bh = gx->l_btn.h + 2 * 21.0f;
    float total = gx->l_title.h + gap + gx->l_msg.h + gap + bh + gap + gx->l_hint.h;
    float y = (GAME_H - total) / 2;

    label_draw(r, &gx->l_title, (GAME_W - gx->l_title.w) / 2.0f, y);   y += gx->l_title.h + gap;
    label_draw(r, &gx->l_msg,   (GAME_W - gx->l_msg.w) / 2.0f,   y);   y += gx->l_msg.h + gap;

    /* botao "pilula" dourado */
    float bx = (GAME_W - bw) / 2;
    if (gx->dot.t) {
        SDL_SetTextureColorMod(gx->dot.t, GLOW.r, GLOW.g, GLOW.b);
        draw_tex(r, &gx->dot, bx + bh / 2, y + bh / 2, bh, bh);
        draw_tex(r, &gx->dot, bx + bw - bh / 2, y + bh / 2, bh, bh);
        SDL_SetTextureColorMod(gx->dot.t, 255, 255, 255);
    }
    SDL_SetRenderDrawColor(r, GLOW.r, GLOW.g, GLOW.b, 255);
    SDL_FRect mid = {bx + bh / 2, y, bw - bh, bh};
    SDL_RenderFillRectF(r, &mid);
    label_draw(r, &gx->l_btn, bx + (bw - gx->l_btn.w) / 2, y + (bh - gx->l_btn.h) / 2);
    y += bh + gap;

    if (gx->l_hint.t) SDL_SetTextureAlphaMod(gx->l_hint.t, 170);
    label_draw(r, &gx->l_hint, (GAME_W - gx->l_hint.w) / 2.0f, y);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    int rc = 1;
#ifdef __SWITCH__
    romfsInit();
    plInitialize(PlServiceType_User);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
#endif

    if (SDL_Init(SDL_INIT_VIDEO) < 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); goto out; }
    if (TTF_Init() < 0) { fprintf(stderr, "TTF_Init: %s\n", TTF_GetError()); goto out_sdl; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

    SDL_Window *win = SDL_CreateWindow("Vagalume", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       GAME_W, GAME_H, SDL_WINDOW_SHOWN);
    if (!win) { fprintf(stderr, "janela: %s\n", SDL_GetError()); goto out_ttf; }
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); SDL_DestroyWindow(win); goto out_ttf; }
    SDL_RenderSetLogicalSize(ren, GAME_W, GAME_H);

    Gfx gx;
    memset(&gx, 0, sizeof gx);
    gx.ren = ren;
    gx.bg        = load_tex(ren, "bg.rgba");
    gx.player    = load_tex(ren, "player.rgba");
    gx.good      = load_tex(ren, "good.rgba");
    gx.wasp      = load_tex(ren, "wasp.rgba");
    gx.glow_gold = load_tex(ren, "glow_gold.rgba");
    gx.glow_red  = load_tex(ren, "glow_red.rgba");
    gx.dot       = load_tex(ren, "dot.rgba");
    gx.heart     = load_tex(ren, "heart.rgba");
    gx.f_score = open_font(34);
    gx.f_title = open_font(84);
    gx.f_msg   = open_font(30);
    gx.f_btn   = open_font(34);
    gx.f_hint  = open_font(24);

    Game g;
    game_init(&g, (uint32_t)SDL_GetPerformanceCounter(), load_best());

    const double STEP = 1000.0 / 60.0;
    double acc = 0;
    Uint32 prev = SDL_GetTicks();
    int lockout = 0, quit = 0;

    while (!quit
#ifdef __SWITCH__
           && appletMainLoop()
#endif
    ) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) quit = 1;

        Input in;
        memset(&in, 0, sizeof in);
#ifdef __SWITCH__
        read_input(&pad, &in);
#else
        read_input(NULL, &in);
#endif
        if (in.quit) break;

        Uint32 now = SDL_GetTicks();
        acc += now - prev;
        prev = now;
        if (acc > STEP * 5) acc = STEP * 5;

        if (lockout > 0) lockout--;
        if (!g.running && in.start && lockout == 0) { game_start(&g); acc = 0; }

        while (acc >= STEP) {
            if (in.has_move_to) game_move_to(&g, in.move_to);
            if (in.move_by != 0.0f) game_move_by(&g, in.move_by);
            int ev = game_update(&g);
            if (ev & EV_END) {
                lockout = 30;                       /* evita reiniciar sem querer */
                if (g.new_best) save_best(g.best);
            }
            acc -= STEP;
        }

        draw_scene(&gx, &g, now / (1000.0f / 60.0f));
        if (!g.running) draw_panel(&gx, &g);
        SDL_RenderPresent(ren);
    }

    rc = 0;
    TTF_CloseFont(gx.f_score); TTF_CloseFont(gx.f_title); TTF_CloseFont(gx.f_msg);
    TTF_CloseFont(gx.f_btn);   TTF_CloseFont(gx.f_hint);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
out_ttf:
    TTF_Quit();
out_sdl:
    SDL_Quit();
out:
#ifdef __SWITCH__
    plExit();
    romfsExit();
#endif
    return rc;
}
