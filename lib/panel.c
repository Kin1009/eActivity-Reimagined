/* V200TEAR: a picture goes to the panel in step with its refresh, so that none is seen half old and half new (cg.h, "The panel").

   The glass is refreshed from the panel's own memory, a row at a time from the top, about 60 times a second. We write to that memory
   from the top as well, faster than it is read. A write that begins just in front of the refresh is overtaken nowhere; one that begins
   behind it catches up with it, and the glass then shows the old rows above that point and the new ones below: a tear. So a write waits
   until it can't meet the refresh on its way.

   Which row the refresh is at the panel says itself: MIPI DCS command 0x45. The OS turns the panel's tearing-effect line on at its
   start-up (0x35, 0x44: 02.20 0x80074592) and never looks at it; where that line goes on the board is not known, 0x45 needs none.
   Whether this panel answers is found out once, by watching a refresh or two (cg_panel_learn): the answers must count up evenly and start again
   every 10 to 25 ms. If they don't, nothing waits: a write is then one block sent as fast as the bus takes it, as before. */
#include "cg.h"

#include <gint/dma.h>
#include <gint/drivers/r61524.h>
#include <gint/gint.h>
#include <gint/defs/util.h>

#define PORT ((volatile uint16_t *)0xb4000000)
#define RS   (*(volatile uint8_t *)0xa405013c)        /* bit 4: 0 a command, 1 data */
#define JITTER 2        /* lines: from reading the line to the first pixel */

static cg_panel_info_t pn;
static bool off;

__attribute__((weak)) bool cg_panel_take(void) { return true; }
__attribute__((weak)) void cg_panel_give(void) {}

static void command(uint16_t c)
{
    RS &= (uint8_t)~0x10;
    synco();
    *PORT = c;
    synco();
    RS |= 0x10;
    synco();
}
static int id_now(void)
{
    command(0xda);
    (void)*PORT;
    return *PORT & 0xff;
}
static int line_now(void)
{
    command(0x45);
    (void)*PORT;                        /* (a dummy read first, as for 0xDA) */
    int hi = *PORT & 0xff;
    return hi << 8 | (*PORT & 0xff);
}

cg_panel_info_t cg_panel_info(void) { return pn; }
void cg_panel_step(bool on) { off = !on; }
int cg_panel_ms(void) { return pn.state > 0 ? (int)(pn.us + 999) / 1000 : 17; }

/* one refresh watched from its start to the next one's. False: no line counter (or none to trust) */
static bool watch(void)
{
    uint32_t t0 = cg_us(), t = t0, start = 0, q1 = 0, q3 = 0;
    int last = line_now(), v1 = 0, v3 = 0, steps = 0, top = 0;
    int first = last;
    bool moved = false, in = false;
    while((t = cg_us()) - t0 < 60000) {
        int v = line_now();
        if(v > 1023) return false;
        if(v != first) moved = true;
        if(!moved && t - t0 > 6000) return false;       /* (the blank lines may stand still, not for so long) */
        if(v < last) {                  /* the next refresh */
            if(last < DHEIGHT - 1 || v > 40) return false;
            if(in) {
                pn.us = t - start;
                pn.lines = top + 1;
                if(steps < 60 || pn.us < 10000 || pn.us > 25000 || v3 <= v1) return false;
                pn.ns = (int)((q3 - q1) * 1000 / (uint32_t)(v3 - v1));
                /* evenly: the middle's pace is the whole's (the blank lines may be a little longer) */
                int all = (int)(pn.us * 1000 / (uint32_t)pn.lines);
                return pn.lines <= 2 * DHEIGHT && pn.ns > all / 2 && pn.ns < all + all / 16;
            }
            in = true;
            start = t;
            top = 0;
        }
        else if(in && v > last) {
            steps++;
            top = v;
            if(!v1 && v >= DHEIGHT / 4) { v1 = v; q1 = t; }
            if(!v3 && v >= DHEIGHT * 3 / 4) { v3 = v; q3 = t; }
        }
        last = v;
    }
    return false;
}

void cg_panel_learn(void)
{
    if(pn.state || !cg_panel_take()) return;
    dma_transfer_wait(0);
    pn.id = id_now();
    pn.state = (pn.id == 50 || pn.id == 82) && watch() ? 1 : -1;
    cg_panel_give();
}

/* the refresh at row s (none yet: below 0; past the last: in its blank lines), rows y0-y1 written from now on, lo to hi ns a row:
   1 it shows all of them new, 2 all of them old and the next refresh all new, 0 neither */
static int meets(int s, int y0, int y1, int lo, int hi)
{
    int n = pn.lines, ns = pn.ns, rows = y1 - y0 + 1;
    if(s < y0) return (y0 - s) * ns >= hi && (y1 - s) * ns >= rows * hi ? 1 : 0;
    if(s < y1 && ((y1 - s) * ns > (y1 - y0) * lo || ns > (s + 1 - y0) * lo)) return 0;
    return (n + y0 - s) * ns >= hi && (n + y1 - s) * ns >= rows * hi ? 2 : 0;
}
/* ... with the counter at line l. Where the first row is among the blank lines it does not say: right for every place */
static bool clean(int l, int y0, int y1, int lo, int hi)
{
    int a = meets(l - (pn.lines > DHEIGHT ? pn.lines - DHEIGHT : 0), y0, y1, lo, hi);
    return a && a == meets(l + JITTER, y0, y1, lo, hi);
}

void cg_panel_wait(int y0, int y1, int lo, int hi)
{
    if(pn.state <= 0 || off) return;
    uint32_t t0 = cg_us();
    while(cg_us() - t0 < pn.us + 2000) {
        int l = line_now(), k = 0;
        if(l >= pn.lines) return;       /* (not what it was: don't wait for it) */
        if(clean(l, y0, y1, lo, hi)) break;
        do k += 2; while(k < pn.lines && !clean((l + k) % pn.lines, y0, y1, lo, hi));
        if(k >= pn.lines) break;        /* never: too slow a write */
        int us = k * pn.ns / 1000;
        if(us > 3000) cg_nap(us / 1000 - 1, 1);         /* asleep, but for the last ms or two */
        else for(uint32_t t = cg_us(); cg_us() - t < (uint32_t)us; ) {}
    }
    pn.waits++;
    pn.waited += cg_us() - t0;
}

void cg_panel_send(uint16_t const *fb, int y, int rows, bool wait)
{
    static int row_ns = 40000, timed;   /* by the DMA: until it was timed, three times: an interrupt can make it longer */
    if(timed < 3 && rows == DHEIGHT) wait = true;
    dma_transfer_wait(0);
    cg_panel_wait(y, y + rows - 1, row_ns - row_ns / 10, row_ns + row_ns / 10);
    uint32_t t = cg_us();
    r61524_display((uint16_t *)fb, y, rows, wait ? R61524_DMA_WAIT : R61524_DMA);
    if(timed >= 3 || rows < DHEIGHT) return;
    int ns = (int)(cg_us() - t) * 1000 / rows;
    if(!pn.row_ns || ns < pn.row_ns) pn.row_ns = row_ns = ns;
    timed++;
}

/* gint's dupdate(), in step with the refresh: this one is linked in its place */
void dvram_switch(void);                /* (gint's own, for two frame buffers; one: nothing) */
void dupdate(void)
{
    uint16_t *a, *b;
    dgetvram(&a, &b);
    cg_panel_send(gint_vram, 0, DHEIGHT, a == b);
    gint_call(dupdate_get_hook());
    dvram_switch();
}
