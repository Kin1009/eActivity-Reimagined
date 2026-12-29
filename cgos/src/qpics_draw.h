/* Question's pictures (qpics.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* type t's picture (34 x 22), its top left corner at x, y of the OS's screen; one without its own gets a plain one.
   false: no memory for them, nothing drawn */
bool qpic_draw(int t, int x, int y, bool lit);
void qpic_draw_large(int t, int x, int y, bool lit);     /* 68 x 44, at the panel's x, y (question.c, which has asked for the part qbig) */
#define QBIG_W 68
#define QBIG_H 44
bool qbig_draw(int t, int x, int y, uint16_t const pal[16]);     /* qpics_big.c */
void qpic_free(void);
