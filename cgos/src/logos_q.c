/* The Question app's 56 drawn pictures, in a pack of CGMATHS.CGP beside its others (qpics_big.c). They are drawn by the
   core's logo_put. */
#include "coldstr.h"
#include "logos.h"
#include "logos_q_data.h"

_Static_assert(sizeof logos_q / sizeof *logos_q == LOGO_Q_COUNT, "logos.h and tools/mklogos.py differ");

bool logo_q_draw(int k, int x, int y, bool lit)
{
    LATE(qbig);
    return k >= 0 && k < LOGO_Q_COUNT && logo_put(&logos_q[k], x, y, lit);
}
