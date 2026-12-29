/* V200ANIM: the power-off effects (System > Display Settings > Power-off > Effect): a finished picture goes to black, or,
   run backwards, comes out of it (Start-up Animation). Row by row, from a picture that is only read a row at a time, so
   the same code runs in CG100+ (offstyle.c) and in the OS hook's payload (hook/offhook.c), where no whole frame fits.
   No float, no library, no memory but fx_mem_t.

   fx_start(effect, mem), then for each moment: fx_at(ms) and fx_row(y, out, src) for the rows of fx_lit(); every other
   row is black. At 0 the picture is whole, at fx_ms(effect) all is black. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* (the saved numbers, SI_OFFFX: only append) */
enum { FX_CRT, FX_FADE, FX_SHUTTER, FX_DISSOLVE, FX_GLITCH, FX_RINGS, FX_COUNT };
#define FX_W 396
#define FX_H 224
#define FX_COLS (FX_W / 4)
#define FX_ROOTS 3365       /* V200CRASH: up to Rings' outer edge, 232 x 232 / 16 (it was 3300, and its edge read past them) */

typedef struct {
    int16_t fall[FX_COLS];              /* Dissolve: rows each column of blocks has fallen; -1: gone */
    uint8_t late[FX_COLS], rnd[256];
    int8_t shift[FX_H]; uint8_t how[FX_H];     /* Glitch: each row's band */
    int16_t r0[10], r1[10];             /* Rings: what is left of each */
    uint8_t root[1024 + FX_ROOTS];      /* square roots: below 1024, then of 16 i */
} fx_mem_t;

/* row y of the picture, FX_W pixels, 4-byte aligned */
typedef uint16_t const *(*fx_src_t)(int y);

extern bool fx_whole;                  /* the picture is all in memory, row after row, and src(0) is its start */
int fx_ms(int fx);
void fx_start(int fx, fx_mem_t *mem);
void fx_at(int ms);
void fx_lit(int *y0, int *y1);          /* the rows that may not be black [y0, y1) */
void fx_row(int y, uint16_t *out, fx_src_t src);
/* CRT and Shutter over a picture that can't be read (the OS hook's Your Screen): the row is black or light, whatever the
   picture is: fx_row with a src of black rows. False: the picture still stands there */
bool fx_covers(int y);
