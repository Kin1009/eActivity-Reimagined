/* The Question app's pictures at the size it shows them, 68 x 44 (tools/mkqpics.py makes them with the small ones; doubled, those
   were blurred). A pack of CGMATHS.CGP; without it the app doubles the small ones (qpics.c). */
#include <gint/display.h>
#include <stdlib.h>
#include "os.h"
#include "coldstr.h"
#include "inflate.h"
#include "x_solve.h"
#include "qpics_draw.h"
#include "qpics_big.h"

bool qbig_draw(int t, int x, int y, uint16_t const pal[16])
{
    LATE(qbig);
    int k = t >= 0 && t < XS_N && qbig_of[t] ? qbig_of[t] - 1 : QBIG_N - 1;
    uint8_t *p = malloc(QBIG_W / 2 * QBIG_H), *s = p;
    if(!p) return false;
    bool ok = zinflate_packed(p, QBIG_W / 2 * QBIG_H, qbig_z + qbig_at[k], qbig_at[k + 1] - qbig_at[k]) == QBIG_W / 2 * QBIG_H;
    if(ok) for(int r = 0; r < QBIG_H && y + r < DHEIGHT; r++) {
        uint16_t *d = gint_vram + DWIDTH * (y + r) + x;
        for(int c = 0; c < QBIG_W / 2; c++, s++) { *d++ = pal[*s >> 4]; *d++ = pal[*s & 15]; }
    }
    free(p);
    return ok;
}
