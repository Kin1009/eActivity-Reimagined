/* cg: start-up, clock, memory. */
#include "cg.h"
#include "usbflash.h"
#include "codemap.h"
#include "clock.h"

#include <gint/clock.h>
#include <gint/cpu.h>
#include <gint/dma.h>
#include <gint/drivers/r61524.h>
#include <gint/hardware.h>
#include <gint/kmalloc.h>
#include <gint/mpu/tmu.h>
#include <gint/timer.h>
#include <stdlib.h>
#include <string.h>
#include <gint/usb.h>
#if defined(GINT_CU) && GINT_CU >= 1
#include <gint/cu.h>
#include <gint/intc.h>
#include <gint/mpu/intc.h>
#include <gint/mpu/keysc.h>
#include "idle.h"
#endif

/* Provided by the CG100 gint fork: which OS address table gint picked. */
extern int gint_cg100_get_CASIOWIN_API(void);

#define TICK_MS 4
#define KEYSC ((volatile uint16_t *)0xa44b0000)

static char g_os[11];
static volatile uint32_t g_ms;
static int g_timer = -1;
static volatile int g_tick = TICK_MS;   /* BAT1: ms per tick now (cg_tick_ms) */
static volatile bool g_chord_on = true;
static volatile int g_chord_ms;
static volatile bool g_abort_armed;
volatile bool cg_abort_meant;           /* V101CRASH (cg.h) */

/* Set to true before cg_init() to show each start-up step on screen. If the
   add-in dies while starting, the last line shown names the step. */
bool cg_trace = false;
/* The remote link is opened by cg_init() unless this is set to false first. */
bool cg_remote = true;

static void trace(int step, char const *what)
{
    if(!cg_trace)
        return;
    if(step == 1)
        dclear(C_WHITE);
    dprint(8, 8 + 14 * (step - 1), C_BLACK, "start %d: %s", step, what);
    dupdate();
}

char const *cg_os_version(void)
{
    if(!g_os[0]) {
        char const *v = (char const *)0x80020020;
        for(int i = 0; i < 10; i++)
            g_os[i] = (v[i] >= 0x20 && v[i] < 0x7f) ? v[i] : '?';
    }
    return g_os;
}

static bool supported(void)
{
    if(gint[HWCALC] != HWCALC_FXCG100)
        return false;
    char const *v = cg_os_version();
    int api = gint_cg100_get_CASIOWIN_API();
    return (!memcmp(v, "02.20.0000", 10) && api == 3)
        || (!memcmp(v, "02.00.0000", 10) && api == 2);
}

/* gint's fxcg50.ld names where each part of the image starts (the code at 0x00300000, then the load
   addresses of .data, .ilram and .xyram) and how long it is. The image is as long as the part that ends
   last. V101TLB: written afresh (the earlier copy followed CGDoom's code). */
extern char srom[], ldata[], sdata[], lilram[], silram[], lxyram[], sxyram[];

uint32_t cg_image_size(void)
{
    uintptr_t const part[4][2] = {
        { 0x00300000u, (uintptr_t)srom },
        { (uintptr_t)ldata, (uintptr_t)sdata },
        { (uintptr_t)lilram, (uintptr_t)silram },
        { (uintptr_t)lxyram, (uintptr_t)sxyram },
    };
    uintptr_t top = 0x00300000u;
    for(int i = 0; i < 4; i++)
        if(part[i][0] + part[i][1] > top) top = part[i][0] + part[i][1];
    return (uint32_t)(top - 0x00300000u);
}

/* 250 Hz unless cg_tick_ms() changed it. Also watches the kill chord, so it works inside an endless loop:
   SHIFT (0x71) + 7 (0x41) + 3 (0x23) + AC (0x07), read from the raw matrix. */
static void chord_step(int ms)
{
    bool chord = g_chord_on
        && (KEYSC[3] & 0x4000)    /* row 7, column 6: SHIFT */
        && (KEYSC[2] & 0x0040)    /* row 4, column 6: 7 */
        && (KEYSC[1] & 0x0010)    /* row 2, column 4: 3 */
        && (KEYSC[0] & 0x0001);   /* row 0, column 0: AC */
    g_chord_ms = chord ? g_chord_ms + ms : 0;
    if(g_chord_ms >= 2000 && g_abort_armed) {
        g_abort_armed = false;
        cg_abort_meant = true;
        abort();   /* gint runs the destructors, then returns to MPM */
    }
}

/* V200CATBACK (idle.h): when a key was last down, as far as anybody looked: every tick, and the sleeps */
static volatile uint32_t g_down_at;
static bool matrix_down(void)
{
    for(int i = 0; i < 6; i++)
        if(KEYSC[i]) { g_down_at = cg_ms(); return true; }
    return false;
}
void cg_keys_unsettled(void) { g_down_at = cg_ms(); }

void (*cg_tick_hook)(void);
static int tick(void)
{
    g_ms += g_tick;
    matrix_down();
    chord_step(g_tick);
    if(cg_tick_hook) cg_tick_hook();
    return TIMER_CONTINUE;
}

/* GINT1: on the CG100+ gint, real time from its free-running clock */
#if defined(GINT_CU) && GINT_CU >= 1
static bool g_cu;               /* cu_clock running: cg_ms() is real time */
static uint32_t g_cu0;          /* cu_clock_ms() at cg_init */
static cg_kw_t g_kw;            /* the key wake's state (idle.h) */
#endif

volatile uint32_t *cg_mark_at;
void cg_mark(int id)
{
    if(cg_mark_at) *cg_mark_at = id ? 0x4D4B0000u | (uint32_t)id : 0;
}

void cg_kill_chord(bool enabled)
{
    g_chord_on = enabled;
}

uint32_t cg_ms(void)
{
#if defined(GINT_CU) && GINT_CU >= 1
    if(g_cu)
        return cu_clock_ms() - g_cu0;
#endif
    return g_ms;
}

/* V200G3D: between two ticks, from how far the tick's own timer has counted down */
uint32_t cg_us(void)
{
#if defined(GINT_CU) && GINT_CU >= 1
    if(g_cu)
        return (uint32_t)cu_clock_us();
#endif
    uint32_t ms, all, left;
    if(g_timer < 0)
        return g_ms * 1000;
    do {
        ms = g_ms;
        all = g_timer < 3 ? SH7305_TMU.TMU[g_timer].TCOR : SH7305_ETMU[g_timer - 3].TCOR;
        left = g_timer < 3 ? SH7305_TMU.TMU[g_timer].TCNT : SH7305_ETMU[g_timer - 3].TCNT;
    } while(ms != g_ms);
    uint32_t us = g_tick * 1000;
    if(!all || left > all)
        return ms * 1000;
    return ms * 1000 + (uint32_t)((uint64_t)us * (all - left) / all);
}

/* BATLOG1: how long the CPU has slept (the key waits' sleeps and cg_sleep_ms)
   since cg_init: the battery log's awake / asleep split (cg.h) */
static uint32_t g_slept;
uint32_t cg_slept_ms(void) { return g_slept; }

void cg_sleep_ms(int ms)
{
    if(ms > 0) {
        uint32_t t0 = cg_ms();
        sleep_us((uint64_t)ms * 1000);
        g_slept += cg_ms() - t0;
    }
}

/* BAT1: the clock's timer at ms per tick */
static void clock_start(int ms)
{
    g_tick = ms;
    g_timer = timer_configure(TIMER_ANY, (uint64_t)ms * 1000, GINT_CALL(tick));
    if(g_timer >= 0)
        timer_start(g_timer);
}

void cg_tick_ms(int ms)
{
    if(ms <= 0)
        ms = TICK_MS;
    if(g_timer < 0 || ms == g_tick)
        return;
    timer_stop(g_timer);
    g_timer = -1;
    clock_start(ms);
}

void cg_remote_idle(void);

/* BAT1: asleep until the next tick. sleep() also ends on any other
   interrupt (USB, DMA), so it goes back to sleep until the clock has moved. */
static void idle_tick(void)
{
    cg_clock_wait();        /* CLK1: waiting: back to the power mode's own clock */
    cg_remote_idle();
    uint32_t t = g_ms, t0 = cg_ms();
    if(g_timer < 0)
        sleep_us((uint64_t)g_tick * 1000);
    else
        while(g_ms == t)
            sleep();
    g_slept += cg_ms() - t0;
}

#if defined(GINT_CU) && GINT_CU >= 1
extern uint8_t cg_remote_rows[12];
static bool any_down(void)
{
    if(matrix_down()) return true;
    for(int i = 0; i < 12; i++)
        if(cg_remote_rows[i]) return true;
    return false;
}
static bool settled(void) { return cg_ms() - g_down_at >= CG_KEY_SETTLE_MS; }
#endif

#if defined(GINT_CU) && GINT_CU >= 1
/* V200CATBACK: the sleep that a key ends. gint's own (cu_wait_ms) looks at the keys, then arms the interrupt, and knows of a sleep to end only
   from a moment on: a key that went down or was told of in between ended nothing, and was seen when the time was up, a second later, or
   never. Here the sleep is known first, then the interrupt is armed, then the keys are looked at: whatever comes when, one of them has it.
   (cu_keywake_available() has checked the OS's set-up and taken the event: this handler takes its place and does the same with it) */
extern void cu_csleep_once(cpu_csleep_t *ics);
static cpu_csleep_t *volatile g_sleep;
static uint8_t volatile g_woke;
static void woke(int why)
{
    g_woke |= why;
    if(g_sleep) cpu_csleep_cancel(g_sleep);
}
static void key_mask(void)
{
    ((uint8_t volatile *)SH7305_INTC.MSK)[4 * 5] = 0x80;
    intc_priority(INTC_KEYSC, 0);
}
static void key_told(void)
{
    key_mask();
    SH7305_KEYSC.KIUINTREG = 0x4800 | (SH7305_KEYSC.KIUINTREG & 0xff);
    woke(CU_WAKE_KEY);
}
static int time_up(void) { woke(CU_WAKE_TIMEOUT); return TIMER_STOP; }
/* any: another interrupt ends it too */
static int wait_for_key(int ms, bool any)
{
    static bool taken;
    if(!taken && !(taken = intc_handler_function(0xbe0, GINT_CALL(key_told)))) return cu_wait_ms(ms > g_tick ? g_tick : ms, CU_WAIT_ANY);
    cpu_csleep_t ics;
    cpu_csleep_init(&ics);
    g_woke = 0;
    g_sleep = &ics;
    int t = timer_configure(TIMER_ETMU, (uint64_t)ms * 1000, GINT_CALL(time_up));
    if(t < 0) { g_sleep = NULL; return cu_wait_ms(ms > g_tick ? g_tick : ms, CU_WAIT_ANY); }
    timer_start(t);
    intc_priority(INTC_KEYSC, 4);
    if(!any_down()) do cu_csleep_once(&ics); while(!g_woke && !any);
    cpu_atomic_start();
    g_sleep = NULL;
    int why = g_woke;
    if(!(why & CU_WAKE_TIMEOUT)) timer_stop(t);
    if(!(why & CU_WAKE_KEY)) key_mask();
    cpu_atomic_end();
    return why ? why : CU_WAKE_OTHER;
}
#endif

/* GINT1: see cg.h. The tick (the kill chord's watch while working) is paused
   during the sleep; with a key down the chord is counted here instead. */
#if defined(GINT_CU) && GINT_CU >= 1
_Static_assert(CG_WAKE_TIMEOUT == CU_WAKE_TIMEOUT && CG_WAKE_KEY == CU_WAKE_KEY
    && CG_WAKE_OTHER == CU_WAKE_OTHER, "lib/idle.h's wake reasons are gint's");
#endif

void (*cg_idle_hook)(void);

void cg_idle_for(int ms)
{
#if defined(GINT_CU) && GINT_CU >= 1
    static bool looked;
    if(!looked && (ms < 0 || ms >= 100) && !any_down()) { looked = true; cg_panel_learn(); }      /* V200TEAR */
    if(!g_cu || g_timer < 0) {
        idle_tick();
        return;
    }
    cg_clock_wait();
    cg_remote_idle();
    bool down = any_down(), kw_ok = cu_keywake_available(), armed;
    extern bool key_all_up;                 /* (keys.c) */
    key_all_up = !down;
    /* V110FIXES: every tick only while a host talks; a link nobody uses sleeps as with no cable (a
       message's interrupt ends the sleep) */
    ms = cg_idle_plan(&g_kw, ms, down || !settled(), kw_ok, cg_remote_busy(),
        cg_clock_level() == CG_CLOCK_HIGH, g_tick, CG_CLOCK_DROP_MS, &armed);
    if(ms <= 0)
        return;
    /* (V200CATBACK: not settled: the scanner may tell of a key or not, and says nothing about itself either way) */
    bool learn = settled();
    if(!learn) armed = !down && kw_ok && g_kw.kw == CG_KW_WORKS;
    if(cg_idle_hook) cg_idle_hook();
    uint32_t t0 = cg_ms();
    timer_pause(g_timer);
    int why = armed ? wait_for_key(ms, true) : cu_wait_ms(ms, CU_WAIT_ANY);
    timer_start(g_timer);
    g_slept += cg_ms() - t0;
    bool now_down = any_down();
    if(down || now_down)
        chord_step((int)(cg_ms() - t0));
    if(learn) cg_idle_learn(&g_kw, armed, kw_ok, why, now_down);
#else
    (void)ms;
    idle_tick();
#endif
}

/* V200POWER: see cg.h */
void cg_nap(int ms, int poll)
{
    if(ms <= 0) return;
#if defined(GINT_CU) && GINT_CU >= 1
    if(g_cu) {
        bool armed = g_kw.kw == CG_KW_WORKS && !any_down() && cu_keywake_available();
        if(!armed && ms > poll) ms = poll;
        if(armed && ms > g_tick && !settled()) ms = g_tick;     /* (V200CATBACK: the scanner may miss that one, idle.h) */
        uint32_t t0 = cg_ms();
        if(armed) wait_for_key(ms, false);              /* (the tick does not end it) */
        else cu_wait_ms(ms, 0);
        g_slept += cg_ms() - t0;
        return;
    }
#endif
    cg_sleep_ms(ms > poll ? poll : ms);
}

void cg_idle(void)
{
    cg_clock_wait();        /* CLK1: waiting: back to the power mode's own clock
                               (again in the paths below; a second call is a no-op) */
#if defined(GINT_CU) && GINT_CU >= 1
    if(g_cu) {
        cg_idle_for(g_tick);
        return;
    }
#endif
    idle_tick();
}

void cg_update_rect(int x0, int y0, int x1, int y1)
{
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    if(x1 < x0 || y1 < y0)
        return;
    int w = x1 - x0 + 1;
    dma_transfer_wait(0);
    cg_panel_wait(y0, y1, 60 * w, 400 * w + 4000);      /* V200TEAR */
    r61524_display_rect(gint_vram, x0, x1, y0, y1);
}

size_t cg_ram_free(void)
{
    /* V1HW: the loader's areas and, after gint-cu's user RAM move, the old user RAM (_ld1.._ld3, REPORT-v1hw.md) */
    static char const *const arenas[] = { "_uram", "_ld1", "_ld2", "_ld3" };
    size_t total = 0;
    for(int i = 0; i < 4; i++) {
        kmalloc_arena_t *a = kmalloc_get_arena(arenas[i]);
        if(!a)
            continue;
        kmalloc_gint_stats_t *s = kmalloc_get_gint_stats(a);
        if(s)
            total += s->free_memory;
    }
    return total;
}

/* BOOT1: the loader's info list (r5 at the start; gint keeps it as
   gint_load_info): u32 pairs, tag then value, tag 0 last. Tag 0x20 with value 1:
   the loader started this add-in at power-on (cu-loader, "Start in CG100+").
   Anything odd (no list, not in RAM, no end in 16 pairs): no. */
extern uint32_t *gint_load_info;
/* the value of one tag, or 0 */
static uint32_t load_info_tag(uint32_t tag)
{
    uintptr_t a = (uintptr_t)gint_load_info;
    if(!a || (a & 3) || a < 0x8C000000u || a > 0x8CFFFF80u)
        return 0;
    uint32_t const *p = gint_load_info;
    for(int i = 0; i < 16; i++, p += 2) {
        if(p[0] == 0)
            return 0;
        if(p[0] == tag)
            return p[1];
    }
    return 0;
}
bool cg_power_on_start(void)
{
    return load_info_tag(0x20) == 1;
}
/* V103POWER: any tag's value (0: not in the list), e.g. 0x21, the loader's
   hand-over request (V1OSAPP): a loader new enough for the start hook */
uint32_t cg_load_tag(uint32_t tag)
{
    return load_info_tag(tag);
}


/* fxlibc leaves %f/%e/%g out of printf unless asked (it saves space) */
extern void __printf_enable_fp(void);

uint8_t cg_start_keys[12];

bool cg_init(void)
{
    __printf_enable_fp();
    /* No OS call, heap or UTLB change before this check. */
    if(!supported()) {
        dclear(C_WHITE);
        dtext(8, 8, C_BLACK, "This add-in needs an fx-CG100 on OS 02.20 or 02.00.");
        dprint(8, 24, C_BLACK, "This OS: %s", cg_os_version());
        dupdate();
        sleep_ms(4000);
        return false;
    }

    /* The OS heap is replaced by a refusing arena (noosheap.c); drop it from
       the list too, so malloc() only ever uses our own RAM. */
    trace(1, "calculator and OS accepted");
    kmalloc_arena_t *os = kmalloc_get_arena("_os");
    if(os)
        kmalloc_remove_arena(os);

    /* DEL held: safe start, before the UTLB is touched. */
    bool safe = (KEYSC[2] & 0x0008) != 0;   /* row 4, column 3 */
    /* CLK1: the clock the OS left, read before anything is changed (clock.h).
       Not on a safe start: then the clock is never touched (a way back to the
       OS's clock if a power mode ever gave trouble: set Normal, start again) */
    if(!safe)
        cg_clock_init();
    trace(2, safe ? "protecting code pages (safe start)" : "protecting code pages");
    /* V101TLB: the code's pages stay mapped while the OS runs (codemap.h; from flash the loader
       does it). A safe start keeps the OS's own exception table. */
    cg_codemap_init(safe, cg_image_size());
#ifdef CG_CODEMAP_TEST
    cg_codemap_test();
#endif
    trace(3, "starting the clock");

    g_ms = 0;
    g_abort_armed = true;
    clock_start(TICK_MS);
    if(g_timer < 0)
        g_abort_armed = false;
#if defined(GINT_CU) && GINT_CU >= 1
    /* GINT1: the free-running clock (cg_ms) and the tickless key waits */
    g_cu = cu_clock_start();
    g_cu0 = g_cu ? cu_clock_ms() : 0;
    g_kw = (cg_kw_t){ CG_KW_UNSEEN, 0, 0 };
#endif

    /* BAT1: gint's own keyboard driver scans the keys 128 times a second
       for getkey(), which add-ins on this base never use (keys.c reads the
       chip itself, the kill chord is watched above). Its timer woke the CPU
       128 times a second for nothing: stop it. */
    {
        extern int16_t keysc_tid;
        if(keysc_tid >= 0) {
            timer_stop(keysc_tid);
            keysc_tid = -1;
        }
    }

    /* The remote link (screenshots and key presses from the laptop). Skipped
       on a safe start. */
    if(cg_remote && !safe) {
        trace(4, "opening the USB link");
        cg_remote_start();
    }
    trace(5, "waiting for keys to be released");
    /* V103POWER: only when a key is down. Its three clean scans 10 ms apart were 30 ms
       of every start (cgemu, the start in CG100+ at power-on: 2213 to 2243 ms) with
       nothing held; a key still down (ON, EXE from the menu) is waited for as before. */
    keys_raw(cg_start_keys);
    if(key_any_down())
        key_wait_release();
    keys_update();
    trace(6, "started");
    return true;
}

void cg_quit(void)
{
    cg_clock_os();          /* CLK1: the OS's exact clock before anything else */
    key_wait_release();
    cg_os_keys_drop();      /* V101GEOM3: a key pressed during a save is not the loader's list's first key */
    cg_remote_stop();
    g_abort_armed = false;
    if(g_timer >= 0) {
        timer_stop(g_timer);
        g_timer = -1;
    }
}

/* Put MPM's page layout back on every way out, abort() included: gint runs
   destructors after exit() and after abort(). */
__attribute__((destructor))
static void cg_unprotect(void)
{
    g_abort_armed = false;
    cg_clock_os();          /* CLK1: (gint's CPG driver also restores it as it leaves) */
    cg_codemap_quit();      /* V101TLB: the loader's page map and the OS's exception table back */
}
