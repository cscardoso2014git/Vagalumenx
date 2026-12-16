/* Vagalume - logica do jogo (C puro, sem SDL/libnx).
 * Port fiel do Vagalume.html, escalado de ~400x800 (celular) para 1280x720.
 * Tudo roda em passos fixos de 1/60 s, como o requestAnimationFrame original. */
#ifndef VAGALUME_GAME_H
#define VAGALUME_GAME_H

#include <stdint.h>

#define GAME_W 1280
#define GAME_H 720

/* ---- Ajustes (mexa aqui para balancear) ---- */
#define SCALE        1.5f                 /* escala dos sprites vs. original   */
#define JAR_SIZE     (70.0f * SCALE)      /* diametro do jogador               */
#define JAR_Y        (GAME_H - 70.0f * SCALE)
#define LIVES_START  3
#define SPAWN_BASE   34                   /* original: 55 (tela estreita)      */
#define SPAWN_MIN    12                   /* original: 18                      */
#define SPAWN_DIV    3.0f                 /* original: 2                       */
#define SPEED_SCALE  (GAME_H / 800.0f)    /* velocidade relativa a altura      */

#define MAX_ITEMS 64
#define MAX_STARS 40

enum { EV_CATCH = 1, EV_HIT = 2, EV_END = 4 };

typedef struct { float x, y, w, h; } Jar;
typedef struct { float x, y, v, ph; int wasp; } Item;
typedef struct { float x, y, r; } Star;

typedef struct {
    Jar  jar;
    Item items[MAX_ITEMS];
    int  nitems;
    Star stars[MAX_STARS];
    int  score, lives, best, t, spawn;
    int  running;   /* 1 = jogando; 0 = painel (menu/fim) */
    int  over;      /* 1 = painel mostra "Fim de jogo"    */
    int  new_best;
    uint32_t rng;
} Game;

void game_init(Game *g, uint32_t seed, int best);
void game_start(Game *g);                 /* equivale ao botao "Jogar" */
void game_move_to(Game *g, float x);      /* posiciona (toque / mouse) */
void game_move_by(Game *g, float dx);     /* analogico / direcional    */
int  game_update(Game *g);                /* 1 passo; devolve EV_*     */

#endif
