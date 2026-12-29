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
#include "offstyle.h"
#include "coldstr.h"
#include "theme.h"
#include <stdlib.h>
#include <string.h>

#define W DWIDTH
#define H DHEIGHT
#define FRAME (W * H * 2)

/* the effect the setting asks for; NULL: black at once (Off) */
static off_effect_t const *off_effect(void) { return off_chosen(); }

static bool begun;                      /* step 0 has cleared the picture and read the name */
static off_effect_t const *ready_for;   /* what is prepared, as far as step */
static uint32_t ready_key;              /* V200ANIM: ... for this style, effect and theme */
static bool is_ready(void) { return begun && ready_for == off_effect() && ready_key == off_key(); }
static int step;                        /* -1: all of it */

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
    /* (imp2: in the add-in's own packed text once that is unpacked, so the frames drawn ahead below have a buffer more) */
    if(!first) first = packed_ram(FRAME);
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
    if(ready_for && ready_for->live && begun) { showing = true; shown_at = cg_ms(); return true; }     /* (it is there) */
    if(!first) return false;
    if(sending || dma_busy()) { show_due = true; return true; }     /* a frame is on its way: right after it */
    showing = true;
    show_due = false;
    shown_at = cg_ms();
    r61524_display(first, 0, H, R61524_DMA);
    return true;
}

bool off_panel_busy(void) { return sending || dma_busy(); }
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

/* V200TEAR (lib/panel.c) */
bool cg_panel_take(void) { return off_panel_take(); }
void cg_panel_give(void) { off_panel_give(); }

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
    return !is_ready() || step >= 0;
}

void off_prep_drop(void)
{
    begun = false;
    off_styles_changed();
}

void off_prep_step(void)
{
    off_effect_t const *e = off_effect();
    if(!is_ready()) {
        ready_key = off_key();
        if(!get_first()) { if(ready_for && ready_for != e) ready_for->end(); begun = true; ready_for = e; step = -1; return; }
        if(ready_for && ready_for != e) ready_for->end();
        ready_for = e;
        memset(first, 0, FRAME);
        /* V110FIXES: the User Name, as Casio's message has it */
        free((void *)boot_owner);
        boot_owner = e && off_style() == ST_CG ? owner_picture(true) : NULL;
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

uint16_t *off_first_frame(void)
{
    if(!get_first()) return NULL;
    begun = false;
    return first;
}
/* a file's frames were drawn over the first picture: again from its start, in the next quiet moment */
static void played(void) { if(!off_first_whole()) begun = false; }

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
    memcpy(panel, e->live ? theme_ready_frame() : first, sizeof panel);
    for(int t = 0; ; t += OFF_FRAME_MS) {
        if(t > e->ms) t = e->ms;
        if(any ? sim_off_key_next() : sim_off_key_on()) {
            if(log) fprintf(stderr, "OFF cancelled at %d ms\n", t);
            played();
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
    played();
    return -1;
}
bool sim_boot_key_next(void);
void start_play(uint16_t const *f)
{
    off_effect_t const *e = start_effect(f);
    start_due = false;
    memset(panel, 0, sizeof panel);
    if(!e || !e->begin(NULL)) return;
    for(int t = 0; t < e->ms; t += OFF_FRAME_MS) {
        int r[2];
        if(sim_boot_key_next()) { if(getenv("SIM_BOOTLOG")) fprintf(stderr, "START cancelled at %d ms\n", t); break; }
        e->frame(t, panel, r);
        sim_frame("start-anim", panel);
    }
    e->end();
}
#else
/* The frames drawn ahead: buffer i % bufs is frame i. The tick's interrupt sends frame out, the loop draws frame in.
   The buffer sent last may still be on its way, so it is not drawn into. The first frames take longer to draw than
   they are shown (33 ms, measured in cgemu): the hold is there to get ahead, so there is room for as many */
#define BUFS 12
static struct { uint16_t *px; void *block; int r0, r1; } buf[BUFS];
static int bufs;
static volatile int in, out;

static int hold, off_from;             /* ms after shown_at of the first frame drawn */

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

/* A key that was not down when it began: found without taking it, so it is the next key of the screen after */
static uint8_t key_base[12];
static bool new_key(void)
{
    uint8_t now[12];
    bool fresh = false;
    keys_raw(now);
    for(int i = 0; i < 12; i++) { if(now[i] & ~key_base[i]) fresh = true; key_base[i] &= now[i]; }
    return fresh;
}

/* all the frames of e, one a tick from shown_at + hold on. end: -1 played, or what ended() says */
static int run(off_effect_t const *e, int (*ended)(void))
{
    for(bufs = 0; bufs < BUFS && (buf[bufs].px = frame_get(&buf[bufs].block)); bufs++) {}
    int ret = -1, n = 0;                /* frame n is the moment hold + n ticks */
    in = out = 0;
    void (*was)(void) = cg_tick_hook;
    bool room = bufs >= 3 && e->begin(first), all = !room;
    int from = off_from;
    hold = from;
    if(room) cg_tick_hook = send_next;
    while(1) {
        int k = ended();
        if(k != -1) { ret = k; break; }
        if(!all && in - out < bufs - 1) {
            int t = from + n * OFF_FRAME_MS, r[2], i = in % bufs;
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
    if(!room && ret == -1) ret = -3;
    while(bufs > 0) {
        bufs--;
        kfree(buf[bufs].block); buf[bufs].block = NULL;
    }
    return ret;
}

static bool any_key;
static int off_ended(void)
{
    keys_update();
    int key = key_any_pressed();
    return key == K_ON ? -2 : any_key && key >= 0 ? key : -1;
}

int off_play(bool any)
{
    keys_update();                      /* what is held now (AC) is not a key */
    bool whole = !off_prep_due();
    if(!off_show_first() && get_first()) off_show_first();
    if(show_due) { dma_transfer_wait(0); off_show_first(); }
    if(!whole) {
        prep_all();
        if(first && !(ready_for && ready_for->live)) {
            r61524_display(first, 0, H, R61524_DMA);    /* (it waits for the one before) */
            shown_at = cg_ms();
        }
        else { showing = true; shown_at = cg_ms(); }
    }
    off_effect_t const *e = ready_for;
    if(!first && !(e && e->live)) { showing = true; shown_at = cg_ms(); off_black(); return -1; }
    if(!e) { dma_transfer_wait(0); return -1; }         /* black: that was it */
    if(e->live) dma_transfer_wait(0);
    /* (a file's frames go out from the start: their own moments are in them) */
    off_from = off_style() == ST_OWN && e != &off_crt ? OFF_FRAME_MS : e->hold;
    if(e->live) shown_at = cg_ms();
    any_key = any;
    int ret = run(e, off_ended);
    if(ret == -3) { off_black(); ret = -1; }
    played();
    return ret;
}

static int start_ended(void) { return new_key() ? 0 : -1; }
void start_play(uint16_t const *f)
{
    start_due = false;
    memset(key_base, 0, sizeof key_base);
    keys_raw(key_base);
    off_effect_t const *e = start_effect(f);
    if(!e || !off_panel_take()) return;
    dma_transfer_wait(0);
    shown_at = cg_ms();
    off_from = 0;
    run(e, start_ended);
    off_panel_give();
    ((off_effect_t *)e)->end();
}
#endif

uint16_t const *off_picture(void)
{
    prep_all();
    return ready_for && !ready_for->live && step < 0 ? first : NULL;
}

void off_preview(void)
{
    prep_all();
    off_play(true);
    off_done();
}
void start_preview(uint16_t const *f)
{
    if(!start_anim_on()) return;
    off_black();
    start_play(f);
}
