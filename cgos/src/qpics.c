/* V200KINBIG: the pictures of Question's list, after Kin1009's idea and style, drawn smaller so that five rows stay on
   the screen (tools/mkqpics.py, which makes qpics.h). They are unpacked together when the list first draws one (QPIC_N
   x 374 bytes of heap), and one is drawn only with its row: a list that moves copies the others.
   In the part of Question itself (CGMATHS.CGP): only its lists and its search by words draw them. */
#include <gint/display.h>
#include <stdlib.h>
#include "os.h"
#include "inflate.h"
#include "x_solve.h"
#include "coldstr.h"
#include "qpics.h"
#include "qpics_draw.h"
#include "parts.h"

#define BYTES (QPIC_W / 2 * QPIC_H)
static uint8_t *pics;

/* type t's picture, unpacked; NULL: no memory */
static uint8_t const *qpic(int t)
{
    if(!pics) {
        uint8_t *p = malloc(QPIC_N * BYTES);
        if(p && zinflate_packed(p, QPIC_N * BYTES, qpic_z, sizeof qpic_z) != QPIC_N * BYTES) { free(p); p = NULL; }
        if(!p) return NULL;
        pics = p;
    }
    return pics + (t >= 0 && t < XS_N && qpic_of[t] ? qpic_of[t] - 1 : QPIC_N - 1) * BYTES;
}
bool qpic_draw(int t, int x, int y, bool lit)
{
    LATE(solve);
    uint8_t const *s = qpic(t);
    if(!s) return false;
    uint16_t const *pal = qpic_pal[lit];
    uint16_t *d = gint_vram + DWIDTH * (OS_Y + y) + OS_X + x;
    for(int r = 0; r < QPIC_H; r++, d += DWIDTH - QPIC_W)
        for(int c = 0; c < QPIC_W / 2; c++, s++) { *d++ = pal[*s >> 4]; *d++ = pal[*s & 15]; }
    return true;
}
void qpic_draw_large(int t, int x, int y, bool lit)
{
    LATE(solve);
    if(x < 0 || y < 0 || x + 2 * QPIC_W > DWIDTH) return;
    if(PART_IS_OPEN(qbig) && qbig_draw(t, x, y, qpic_pal[lit])) return;
    uint8_t const *s = qpic(t);         /* (without the part, or no memory: the small one doubled) */
    if(!s) return;
    for(int r = 0; r < 2 * QPIC_H && y + r < DHEIGHT; r++)
        for(int c = 0; c < 2 * QPIC_W; c++) {
            uint8_t b = s[r / 2 * (QPIC_W / 2) + c / 4];
            gint_vram[DWIDTH * (y + r) + x + c] = qpic_pal[lit][c & 2 ? b & 15 : b >> 4];
        }
}
void qpic_free(void) { LATE(solve); free(pics); pics = NULL; }
