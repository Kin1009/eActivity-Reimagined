/* V200SNAP: offfx.h.

   Before, the power-off's picture was drawn when SHIFT AC came: 68 ms in which nothing happened (cgemu), and more with
   the pause save in the way. Now it is drawn while the calculator waits, 4 rows at a time, into a buffer of its own that
   is kept: at SHIFT AC one transfer shows it. Not quite ready (SHIFT AC right after the start): it goes out as far as it
   is, the rest black, and once more when it is whole.

   The frames after it are drawn ahead into a few buffers while the first picture stands, and sent by the tick's
   interrupt, one a tick: some take two ticks to draw, and sent as they came they stuttered (11 to 59 ms apart).
   VRAM is not touched, so ON puts the same screen back with one transfer. */
#include "os.h"
#include "settings.h"
#include "boot.h"
#include "owner.h"
#include "offfx.h"
#include <stdlib.h>
#include <string.h>

#define W DWIDTH
#define H DHEIGHT
#define FRAME (W * H * 2)

/* the effect the setting asks for; NULL: black at once (Off) */
static off_effect_t const *off_effect(void)
{
    return os_off_anim() ? &off_crt : NULL;
}

static off_effect_t const *ready_for;   /* what is prepared, as far as step */
static int step;                        /* -1: all of it */
static bool begun;                      /* step 0 has cleared the picture and read the name */

#ifdef M2_HOST
/* The simulator: no clock to wait on, the keys are a script. A frame every OFF_FRAME_MS of its own time (sim time does
   not move). A key written "!KEY" next in the script is one pressed while it plays: it ends the off, and stays there for
   the screen after; any other comes after the off. Every frame goes to SIM_FRAMELOG / SIM_FRAMEDIR; SIM_PANELCOST=1: a
   line per frame, "OFFCOST <ms> <instructions> <rows sent>" (this PC's instructions in the frame). */
#include <stdio.h>
bool sim_off_key_next(void);
bool sim_off_key_on(void);
void sim_frame(char const *what, uint16_t const *fb);
long long sim_instructions(void);
static uint16_t first_px[W * H], panel[W * H];
static uint16_t *first = first_px;
static bool get_first(void) { return true; }
static bool showing;
bool off_showing(void) { return showing; }
uint32_t off_shown_at(void) { return cg_ms(); }
bool off_show_first(void) { return false; }
void off_black(void) {}
void off_done(void) { showing = false; }
bool off_panel_take(void) { return true; }
void off_panel_give(void) {}
#else
#include <gint/drivers/r61524.h>
#include <gint/dma.h>
#include <gint/cpu.h>
#include <gint/kmalloc.h>
static uint16_t *first;                 /* P2: the DMA reads it */
static volatile bool showing, sending, show_due;
static volatile uint32_t shown_at;

/* a frame for the DMA: physical RAM from the loader's free heap, used through P2, its cache lines dropped (theme.c's
   get_fbuf says why); NULL: no room */
static uint16_t *frame_get(void **block)
{
    char const *arena = kmalloc_get_arena("_ld1") ? "_ld1" : NULL;
    uint32_t r = (uint32_t)(*block = kmalloc(FRAME + 32, arena));
    if(!r) return NULL;
    if(r < 0x80000000u || r >= 0xc0000000u) { kfree(*block); *block = NULL; return NULL; }
    uint32_t p1 = (r & 0x1fffffffu) | 0x80000000u;
    for(uint32_t l = p1 & ~31u; l < p1 + FRAME + 32; l += 32) __asm__ volatile("ocbp @%0" :: "r"(l) : "memory");
    return (uint16_t *)((((r + 31) & ~31u) & 0x1fffffff) | 0xa0000000);
}

static bool get_first(void)
{
    static void *block;
    if(!first) first = frame_get(&block);
    return first != NULL;
}

bool off_showing(void) { return showing; }
uint32_t off_shown_at(void) { return shown_at; }

#define CHCR0 (*(volatile uint32_t const *)0xFE00802C)
static bool dma_busy(void) { return (CHCR0 & 3) == 1; }         /* DE, and not TE yet */

bool off_show_first(void)
{
    if(showing) return true;
    if(!first) return false;
    if(sending || dma_busy()) { show_due = true; return true; }     /* a frame is on its way: right after it */
    showing = true;
    show_due = false;
    shown_at = cg_ms();
    r61524_display(first, 0, H, R61524_DMA);
    return true;
}

bool off_panel_take(void)
{
    sending = true;
    if(showing) sending = false;
    return sending;
}

void off_panel_give(void)
{
    sending = false;
    if(show_due) off_show_first();
}

void off_done(void)
{
    dma_transfer_wait(0);
    showing = show_due = false;
}

void off_black(void)
{
    dma_transfer_wait(0);
    r61524_start_frame(0, W - 1, 0, H - 1);
    volatile uint32_t *lcd = (void *)0xb4000000;
    for(int i = 0; i < W * H / 2; i++) *lcd = 0;
}
#endif

bool off_prep_due(void)
{
    if(!os_extras || set_v[SI_OFFANIM] == 2) return false;      /* the OS's own message */
    return !begun || ready_for != off_effect() || step >= 0;
}

void off_prep_drop(void)
{
    begun = false;
}

void off_prep_step(void)
{
    off_effect_t const *e = off_effect();
    if(!begun || ready_for != e) {
        if(!get_first()) { begun = true; ready_for = e; step = -1; return; }
        if(ready_for && ready_for != e) ready_for->end();
        ready_for = e;
        memset(first, 0, FRAME);
        /* V110FIXES: the User Name, as Casio's message has it */
        free((void *)boot_owner);
        boot_owner = e ? owner_picture(true) : NULL;
        begun = true;
        step = e ? 0 : -1;
        return;
    }
    if(step >= 0) step = e->prep(first, step) ? step + 1 : -1;
}

static void prep_all(void)
{
    while(off_prep_due()) off_prep_step();
}

#ifdef M2_HOST
int off_play(bool any)
{
    bool log = getenv("SIM_BOOTLOG") != NULL, cost = getenv("SIM_PANELCOST") != NULL;
    prep_all();
    off_effect_t const *e = ready_for;
    showing = true;
    memset(panel, 0, sizeof panel);
    if(!e) { sim_frame("off-black", panel); return -1; }
    if(!e->begin(first)) {              /* (no room: the first picture, then black) */
        sim_frame("off-still", first);
        sim_frame("off-black", panel);
        return -1;
    }
    memcpy(panel, first, sizeof panel);
    for(int t = 0; ; t += OFF_FRAME_MS) {
        if(t > e->ms) t = e->ms;
        if(any ? sim_off_key_next() : sim_off_key_on()) {
            if(log) fprintf(stderr, "OFF cancelled at %d ms\n", t);
            return -2;
        }
        int r[2] = { 0, H };
        long long i0 = cost ? sim_instructions() : 0;
        int f = t ? e->frame(t, panel, r) : 1;
        long long i1 = cost ? sim_instructions() : 0;
        if(cost) fprintf(stderr, "OFFCOST %d %lld %d\n", t, i1 - i0, f ? r[1] - r[0] : 0);
        sim_frame(t < e->hold ? "off-still" : t >= e->ms ? "off-black" : "off-crt", panel);
        if(t >= e->ms) break;
    }
    if(log) fprintf(stderr, "OFF played\n");
    return -1;
}
#else
/* The frames drawn ahead: buffer i % bufs is frame i. The tick's interrupt sends frame out, the loop draws frame in.
   The buffer sent last may still be on its way, so it is not drawn into. The first frames take longer to draw than
   they are shown (33 ms, measured in cgemu): the hold is there to get ahead, so there is room for as many */
#define BUFS 12
static struct { uint16_t *px; void *block; int r0, r1; } buf[BUFS];
static int bufs;
static volatile int in, out;

static int hold;

static void send_next(void)             /* cg_tick_hook, in the interrupt: from the end of the hold, a frame a tick */
{
    if(out >= in || (int)(cg_ms() - shown_at) < hold) return;
    int i = out % bufs, r0 = buf[i].r0, r1 = buf[i].r1;
    if(r1 > r0) {
        if(dma_busy()) return;          /* (a whole frame takes less than a tick) */
        r61524_display(buf[i].px, r0, r1 - r0, R61524_DMA);
    }
    out = out + 1;
}

static inline uint16_t *p1(uint16_t *p) { return (uint16_t *)(((uint32_t)p & 0x1fffffff) | 0x80000000); }

int off_play(bool any)
{
    keys_update();                      /* what is held now (AC) is not a key */
    bool whole = !off_prep_due();
    if(!off_show_first() && get_first()) off_show_first();
    if(show_due) { dma_transfer_wait(0); off_show_first(); }
    if(!whole) {
        prep_all();
        if(first) {
            r61524_display(first, 0, H, R61524_DMA);    /* (it waits for the one before) */
            shown_at = cg_ms();
        }
    }
    off_effect_t const *e = ready_for;
    if(!first) { showing = true; shown_at = cg_ms(); off_black(); return -1; }
    if(!e) { dma_transfer_wait(0); return -1; }         /* black: that was it */

    for(bufs = 0; bufs < BUFS && (buf[bufs].px = frame_get(&buf[bufs].block)); bufs++) {}
    int ret = -1, n = 0;                /* frame n is the moment hold + n ticks */
    in = out = 0;
    void (*was)(void) = cg_tick_hook;
    bool room = bufs >= 3 && e->begin(first), all = !room;
    hold = e->hold;
    if(room) cg_tick_hook = send_next;
    while(1) {
        keys_update();
        int key = key_any_pressed();
        if(key == K_ON || (any && key >= 0)) { ret = key == K_ON ? -2 : key; break; }
        if(!all && in - out < bufs - 1) {
            int t = e->hold + n * OFF_FRAME_MS, r[2], i = in % bufs;
            if(t > e->ms) t = e->ms;
            /* drawn through the cache (a write past it costs about 14 cycles), then written back */
            uint16_t *px = p1(buf[i].px);
            if(!e->frame(t, px, r)) r[0] = r[1] = 0;
            for(uint32_t l = (uint32_t)(px + r[0] * W); l < (uint32_t)(px + r[1] * W); l += 32)
                __asm__ volatile("ocbp @%0" :: "r"(l) : "memory");
            buf[i].r0 = r[0]; buf[i].r1 = r[1];
            n++;
            in = in + 1;
            all = t >= e->ms;
            if(!all && in - out < bufs - 1) continue;
        }
        if(all && out >= in && (int)(cg_ms() - shown_at) >= hold) break;
        sleep();
    }
    cg_tick_hook = was;
    dma_transfer_wait(0);
    if(!room && ret == -1) off_black();
    while(bufs > 0) kfree(buf[--bufs].block);
    return ret;
}
#endif
