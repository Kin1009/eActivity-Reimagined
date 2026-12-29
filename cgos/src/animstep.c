/* V200TEAR, V200HOMETILE: an animation's step on its way to the panel, the same code on the calculator and in the simulator (the simulator had
   its own, box by box, and so never showed what this one sent beside the boxes).

   A step is several boxes, worked out as they are written. Written to the panel one after the other they were seen one after the other. So
   while menuanim.c plays (anim_group), a step is put together in a picture of its own, step: what the panel shows, row by row as steps touch
   it (step_ok; from the frame before, was). anim_show() sends the rows that changed, in one go, in step with the refresh. No memory for it: box
   by box, straight to the panel. The panel itself is behind the pan_* calls (theme.c; the simulator's in sim.c). */
#include "os.h"
#include "menuanim.h"
#include <string.h>

static uint16_t *step;
static bool step_on;
static uint8_t step_ok[DHEIGHT];
static uint16_t const *step_was;
static int step_y0 = DHEIGHT, step_y1 = -1;
static struct { int x0, x1, x, y; } sb;
#ifdef M2_HOST
#include <stdlib.h>
static int sb_y1;
#endif

void anim_group(uint16_t const *was, bool fresh)
{
    step_on = false;
    if(!was) return;
    if(!step) {
        if(!(step = pan_alloc())) return;
        fresh = true;
    }
    if(fresh) memset(step_ok, 0, sizeof step_ok);
    step_was = was;
    step_on = true;
    step_y0 = DHEIGHT;
    step_y1 = -1;
}
static void step_row(int y)
{
    if(step_ok[y]) return;
    step_ok[y] = 1;
    memcpy(step + DWIDTH * y, step_was + DWIDTH * y, DWIDTH * 2);
}
void anim_show(void)
{
    if(!step_on || step_y1 < 0) return;
    int y0 = step_y0 & ~3, y1 = step_y1 | 3;            /* (the DMA sends 4 rows at a time) */
    for(int y = y0; y <= y1; y++) step_row(y);
    step_y0 = DHEIGHT;
    step_y1 = -1;
    pan_rows(step, y0, y1 - y0 + 1);
}
/* rows y0-y1 of the panel stay as the last step left them, and what is not in the step's picture yet is as the frame before had it: taken
   over now, while that frame is still kept. V200HOMETILE: a key cut a glide short, the frame it was going to was kept, and the next glide's
   steps, which are sent as whole rows, filled them from that one: pieces of a tile that was never lit on the panel stood below and beside the
   selector (Sayer, 25 Dec: "two small lines") */
void anim_stay(int y0, int y1)
{
    if(!step_on) return;
    pan_wait();
    for(int y = y0 & ~3; y <= (y1 | 3); y++) step_row(y);
}
/* the steps are over. show: no whole frame follows */
void anim_ungroup(bool show)
{
    if(show) anim_show();
    step_on = false;
}
void anim_step_free(void)
{
    if(!step) return;
    pan_free(step);
    step = NULL;
    step_on = false;
}
int anim_step_held(void) { return step ? DWIDTH * DHEIGHT * 2 : 0; }
/* pixels that went to the panel past the steps */
void anim_note(int x0, int y, int n, uint16_t const *s) { if(step && step_ok[y]) memcpy(step + DWIDTH * y + x0, s, n * 2); }

/* V200ANIM: menuanim.c: a box of the panel, its pixels in order; the cursor's (caret.c) by the CPU */
void anim_begin(int x0, int y0, int x1, int y1)
{
    sb.x0 = sb.x = x0; sb.x1 = x1; sb.y = y0;
#ifdef M2_HOST
    if(x0 < 0 || y0 < 0 || x1 >= DWIDTH || y1 >= DHEIGHT || x1 < x0 || y1 < y0) abort();
    sb_y1 = y1;
#endif
    if(!step_on) { pan_begin(x0, y0, x1, y1); return; }
    pan_wait();                         /* (the step before may still be read) */
    if(y0 < step_y0) step_y0 = y0;
    if(y1 > step_y1) step_y1 = y1;
}
__attribute__((optimize("O2")))
void anim_put(uint16_t const *s, int n)
{
    if(step_on) {
        if(n < DWIDTH) step_row(sb.y);
        else step_ok[sb.y] = 1;
        memcpy(step + DWIDTH * sb.y + sb.x, s, n * 2);
    }
    else {
        anim_note(sb.x, sb.y, n, s);
        pan_put(s, n);
    }
    if((sb.x += n) > sb.x1) { sb.x = sb.x0; sb.y++; }
#ifdef M2_HOST
    anim_sent += n;                     /* (tests: what a step works out) */
#endif
}
void anim_end(void)
{
#ifdef M2_HOST
    if(sb.x != sb.x0 || sb.y != sb_y1 + 1) abort();     /* (the box is filled, no more and no less) */
#endif
    if(!step_on) pan_end();
}
