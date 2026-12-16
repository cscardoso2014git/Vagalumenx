#include "game.h"
#include <math.h>

static float rnd(Game *g) {               /* xorshift32 -> [0,1) */
    uint32_t x = g->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g->rng = x ? x : 0x9E3779B9u;
    return (x >> 8) * (1.0f / 16777216.0f);
}

static void reset(Game *g) {
    g->jar.x = GAME_W / 2.0f;
    g->jar.y = JAR_Y;
    g->jar.w = g->jar.h = JAR_SIZE;
    g->nitems = 0;
    g->score = 0;
    g->lives = LIVES_START;
    g->t = 0;
    g->spawn = 0;
    g->new_best = 0;
}

void game_init(Game *g, uint32_t seed, int best) {
    g->rng = seed ? seed : 0x1234567u;
    g->best = best;
    g->running = 0;
    g->over = 0;
    reset(g);
    for (int i = 0; i < MAX_STARS; i++) {
        g->stars[i].x = rnd(g) * GAME_W;
        g->stars[i].y = rnd(g) * GAME_H * 0.7f;
        g->stars[i].r = (rnd(g) * 1.4f + 0.3f) * SCALE;
    }
}

void game_start(Game *g) {
    reset(g);
    g->over = 0;
    g->running = 1;
}

static float clampx(const Game *g, float x) {
    float lo = g->jar.w / 2, hi = GAME_W - g->jar.w / 2;
    return x < lo ? lo : (x > hi ? hi : x);
}

void game_move_to(Game *g, float x) { if (g->running) g->jar.x = clampx(g, x); }
void game_move_by(Game *g, float dx) { if (g->running) g->jar.x = clampx(g, g->jar.x + dx); }

static void add_item(Game *g) {
    if (g->nitems >= MAX_ITEMS) return;
    float p = .18f + g->score / 400.0f; if (p > .4f) p = .4f;
    float sp = g->score / 60.0f;        if (sp > 3.5f) sp = 3.5f;
    Item *o = &g->items[g->nitems++];
    o->wasp = rnd(g) < p;
    o->x = 40 + rnd(g) * (GAME_W - 80);
    o->y = -30;
    o->v = ((1.6f + rnd(g) * 1.2f) + sp) * SPEED_SCALE;
    o->ph = rnd(g) * 6;
}

static void end_game(Game *g) {
    g->running = 0;
    g->over = 1;
    if (g->score > g->best) { g->best = g->score; g->new_best = 1; }
}

int game_update(Game *g) {
    int ev = 0;
    if (!g->running) return 0;
    g->t++;
    if (--g->spawn <= 0) {
        add_item(g);
        int s = (int)(SPAWN_BASE - g->score / SPAWN_DIV);
        g->spawn = s < SPAWN_MIN ? SPAWN_MIN : s;
    }
    for (int i = g->nitems - 1; i >= 0; i--) {
        Item *o = &g->items[i];
        o->y += o->v;
        o->x += sinf((g->t + o->ph * 30) / 22.0f) * 1.2f;
        int hit = o->y > g->jar.y - g->jar.h / 2 && o->y < g->jar.y + g->jar.h / 2 &&
                  fabsf(o->x - g->jar.x) < g->jar.w / 2;
        int remove = 0;
        if (hit) {
            remove = 1;
            if (o->wasp) {
                ev |= EV_HIT;
                if (--g->lives <= 0) { end_game(g); ev |= EV_END; }
            } else { g->score++; ev |= EV_CATCH; }
        } else if (o->y > GAME_H + 40) remove = 1;
        if (remove) g->items[i] = g->items[--g->nitems];  /* ordem nao importa */
    }
    return ev;
}
