/* Teste headless da logica: bot joga, e um jogador parado perde.
 * gcc -O2 -Wall -Isource tests/sim_test.c source/game.c -lm -o /tmp/sim && /tmp/sim */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static int play(uint32_t seed, int smart, int *frames, int *best_lives_lost) {
    Game g; game_init(&g, seed, 0); game_start(&g);
    int f = 0, caught = 0, hits = 0;
    while (g.running && f < 60 * 60 * 10) {
        if (smart) {                       /* pega a foto boa mais baixa e foge das vespas */
            float bx = g.jar.x, by = -1e9f;
            for (int i = 0; i < g.nitems; i++)
                if (!g.items[i].wasp && g.items[i].y > by && g.items[i].y < g.jar.y) { by = g.items[i].y; bx = g.items[i].x; }
            float d = bx - g.jar.x; if (d > 18) d = 18; if (d < -18) d = -18;
            for (int i = 0; i < g.nitems; i++) {
                Item *w = &g.items[i];
                float dy = g.jar.y - w->y;
                if (w->wasp && dy > -40 && dy < 220 && fabsf(w->x - (g.jar.x + d)) < 85)
                    d = (w->x > g.jar.x) ? -18 : 18;      /* desvia */
            }
            game_move_by(&g, d);
        }
        int ev = game_update(&g); f++;
        caught += !!(ev & EV_CATCH); hits += !!(ev & EV_HIT);
        for (int i = 0; i < g.nitems; i++) {
            if (g.items[i].x < -100 || g.items[i].x > GAME_W + 100) { printf("item fora do mundo!\n"); exit(1); }
        }
    }
    *frames = f; *best_lives_lost = hits;
    return g.score;
}

int main(void) {
    int fr, hits;
    int idle = play(7, 0, &fr, &hits);
    printf("parado : pontos=%d, frames=%d (%.1fs), acertos em vespa=%d\n", idle, fr, fr / 60.0, hits);
    if (hits != 3 && fr < 60 * 600) { printf("FALHA: jogador parado deveria perder 3 vidas\n"); return 1; }
    for (uint32_t s = 1; s <= 3; s++) {
        int sc = play(s * 101, 1, &fr, &hits);
        printf("bot #%u : pontos=%d, frames=%d (%.1fs), vidas perdidas=%d\n", s, sc, fr, fr / 60.0, hits);
        if (sc < 5 || hits != 3) { printf("FALHA: bot deveria pontuar e eventualmente perder\n"); return 1; }
    }
    Game g; game_init(&g, 5, 10); game_start(&g); g.score = 11; g.lives = 1;
    g.nitems = 1; g.items[0] = (Item){g.jar.x, g.jar.y, 0, 0, 1};
    int ev = game_update(&g);
    if (!(ev & EV_END) || !g.over || !g.new_best || g.best != 11) { printf("FALHA: novo recorde\n"); return 1; }
    printf("OK\n");
    return 0;
}
