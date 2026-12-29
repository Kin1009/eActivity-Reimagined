/* V110POLISH: the status bar's busy icon (Casio's turning ring of dots), in one place.
   Shown by CG100+ itself: a picture being opened (cudb.c), Prob Sim's runs (probsim.c), and storage being written.
   That last one was the OS's: every BFile write draws the OS's own hourglass (02.20: 0x8005B01C) straight to the
   panel, white dots on a black 30 x 22 box at the panel's top right, past VRAM and past the theme: a black square on a
   coloured bar, in the wrong place in Full Screen, left there until the next frame. Now, in a theme or in Full Screen,
   the OS is told not to (its "hourglass on" word, lib/files.c) and this icon is shown for the call, drawn like
   everything else: Casio's black and white in VRAM, the theme's bar and bar text on the panel. In Casio's own frame and
   colours it stays the OS's, to the pixel. A save in a pause or at the off (busy_quiet) shows nothing: nobody asked
   for it, and nothing waits for it. */
#include "os.h"
#include "theme.h"
#include "menuanim.h"
#include <string.h>
#include "cg.h"
#include "stall.h"
#include "selftest.h"

static uint32_t const ring[4][22] = {       /* its four turns, 30 x 22 (tools/mkpsanim.py measured them) */
    { 0x00000000, 0x0000c000, 0x0001e000, 0x0001e600, 0x0038cf00, 0x00380f00, 0x00380600, 0x00000000, 0x00000180, 0x006003c0, 0x006003c0,
      0x00000180, 0x00000000, 0x00000000, 0x00180600, 0x00180600, 0x0000c000, 0x0000c000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 },
    { 0x00000000, 0x00000000, 0x0000c000, 0x0000ce00, 0x00180e00, 0x00180e00, 0x00000000, 0x00000000, 0x00000180, 0x006003c0, 0x006003c0,
      0x00000180, 0x00000000, 0x00000600, 0x00180f00, 0x0018cf00, 0x0001e600, 0x0001e000, 0x0000c000, 0x00000000, 0x00000000, 0x00000000 },
    { 0x00000000, 0x00000000, 0x0000c000, 0x0000c000, 0x00180600, 0x00180600, 0x00000000, 0x00000000, 0x00600000, 0x00f00180, 0x00f00180,
      0x00600000, 0x00000000, 0x00180700, 0x003c0700, 0x003cc700, 0x0019e000, 0x0001e000, 0x0000c000, 0x00000000, 0x00000000, 0x00000000 },
    { 0x00000000, 0x0000c000, 0x0001e000, 0x0019e000, 0x003cc600, 0x003c0600, 0x00180000, 0x00000000, 0x00600000, 0x00f00180, 0x00f00180,
      0x00600000, 0x00000000, 0x00000000, 0x001c0600, 0x001c0600, 0x001cc000, 0x0000c000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 },
};
bool busy_quiet;

static int busy_x(void) { return FR_X + (FR_W > 384 ? FR_W - 30 : 354); }

void busy_draw(int phase)
{
    int x = busy_x();
    STALL_ALIVE();
    drect(x, FR_Y + 1, x + 29, FR_Y + 22, OS_BLACK);
    for(int j = 0; j < 22; j++) {
        uint32_t r = ring[phase & 3][j];
        uint16_t *q = gint_vram + DWIDTH * (FR_Y + 1 + j) + x;
        for(int i = 0; r; i++, r <<= 1) if(r >> 31) q[i] = OS_WHITE;
    }
}

/* lib/files.c, about each OS storage call (what: 1 writes, 0 only reads, -1 it is over): true: the OS's hourglass off */
bool busy_file(int what)
{
    static bool shown;
    static int phase;
    static uint32_t turned;
    int x = busy_x(), y = FR_Y + 1;
    if(what < 0) {
        if(shown) { shown = theme_busy = false; cg_update_rect(x, y, x + 29, y + 21); }
        return false;
    }
    if(!os_extras || !(busy_quiet || theme_cur || FR_W > 384)) return false;
    if(what && !busy_quiet && theme_status_bar()) {
        uint16_t keep[22][30];          /* VRAM stays the screen's: only the panel shows the icon */
        for(int j = 0; j < 22; j++) memcpy(keep[j], gint_vram + DWIDTH * (y + j) + x, sizeof keep[j]);
        if((uint32_t)(cg_ms() - turned) >= 200) { phase++; turned = cg_ms(); }
        busy_draw(phase);
        shown = theme_busy = true;
        cg_update_rect(x, y, x + 29, y + 21);
        for(int j = 0; j < 22; j++) memcpy(gint_vram + DWIDTH * (y + j) + x, keep[j], sizeof keep[j]);
    }
    return true;
}

void busy_start(void) { cg_file_busy = busy_file; }

/* V200STOP: work that may take long, in one place (os.h: work_begin, work_stop, work_end).
   Measured on OS 02.20: the ring is there as soon as the work starts and turns once a second; AC ends the work at once
   with "Break", and what was typed stays. Here it comes after WORK_SHOW_MS, so that work nobody waits for does not
   flash it. AC is seen by the tick's interrupt (keywait.c watch(), every 16 ms), a short tap too; the work asks for it
   with work_stop() wherever it goes round. Once stopped every evaluator fails at once until work_end(), so the loops
   above them run out by themselves and give back what they took; whoever began the work drops the half answer. */
#define WORK_SHOW_MS 100
#define WORK_TURN_MS 1000
uint8_t volatile work_halt;
uint8_t work_on;
static uint8_t looks, work_phase;
static bool work_bar, work_shown;
static bool work_quiet;                 /* SHIFT AC stopped the last one: the calculator goes off, "Break" is not said */
static uint32_t work_next;
static bool work_keys;                  /* work_any_key */
static bool work_waited;                /* a message waited for its key in the middle of the work */

static void work_icon(void)
{
    int x = busy_x(), y = FR_Y + 1;
    uint16_t keep[22][30];              /* VRAM stays the program's, half a screen perhaps: only the panel has the ring */
    for(int j = 0; j < 22; j++) memcpy(keep[j], gint_vram + DWIDTH * (y + j) + x, sizeof keep[j]);
    busy_draw(work_phase++);
    work_shown = theme_busy = true;
    cg_update_rect(x, y, x + 29, y + 21);
    for(int j = 0; j < 22; j++) memcpy(gint_vram + DWIDTH * (y + j) + x, keep[j], sizeof keep[j]);
}

/* ---- V200EQFAST: the loading bar (os.h, work_meter): three rows along the status bar's lower edge, where nothing is
   written on any page. It is drawn on the panel alone, from the work's own looks: VRAM is the program's, half a picture.
   It shows the part of the work that is done, glides to it, and never goes back. A frame that is sent has it (work_bar_in);
   with the picture it is full, then fades. */
#define METER_ONE 65536
#define METER_ALL_MS 400
#define METER_FIRST_MS 100      /* judged from here on */
#define METER_SURE_MS 200       /* ... and until here only what is far longer */
#define METER_STEP_MS 32
#define METER_SEEN_MS 250
#define BAR_ROWS 3
static struct {
    bool on, up, due;           /* counted; on the panel; full, to go with the next frame */
    uint8_t depth, alpha;       /* alpha: 32nds */
    int left, lo, hi, at, pos;  /* at: done; pos: shown (of METER_ONE) */
    uint32_t t0, step, since;
} meter;
bool volatile work_no_bar __attribute__((used));               /* (v200eqfastemutest.py: the time a graph takes without it) */
static uint16_t bar_clean[BAR_ROWS][DWIDTH];    /* the panel's rows without it */

static void bar_off(void);
void work_meter(int left)
{
#ifndef M2_HOST
    if(st_on) return;           /* V200SELFTEST: the panel has the self-test's page */
#endif
    if(meter.on) { meter.depth = work_on; return; }
    if(work_on != 1 || !os_extras || work_no_bar || work_leaving || key_held_ms() > 0) return;        /* (a held key: the next picture comes) */
    if(meter.up) bar_off();
    meter.on = true;
    meter.depth = 1;
    meter.left = left;
    meter.lo = meter.at = 0;
    meter.hi = METER_ONE;
    meter.t0 = meter.step = cg_ms();
}
void work_done(int k, int n)
{
    if(!meter.on || work_on != meter.depth || n <= 0) return;
    int d = meter.hi - meter.lo;
    if(n > 32767) { k /= n / 16384; n /= n / 16384; }
    k = k >= n ? meter.hi : meter.lo + (int)((unsigned)d * (unsigned)k / (unsigned)n);
    if(k > meter.at) meter.at = k;
}
work_span_t work_part(int from, int to, int of)
{
    work_span_t was = { meter.lo, meter.hi };
    if(meter.on && work_on == meter.depth && of > 0) {
        int d = meter.hi - meter.lo;
        meter.hi = meter.lo + d * to / of;
        meter.lo += d * from / of;
    }
    return was;
}
void work_whole(work_span_t was)
{
    if(!meter.on || work_on != meter.depth) return;
    if(meter.hi > meter.at) meter.at = meter.hi;
    meter.lo = was.lo;
    meter.hi = was.hi;
}

/* columns x0..x1 of the bar into px: a track, the accent up to pos with an end three pixels soft */
static void bar_mix(uint16_t *px, int x0, int x1)
{
    static uint16_t on, accent;
    uint16_t back = bar_clean[1][DWIDTH / 2];
    if(on != back || !accent) { on = back; accent = theme_bar_accent(back); }
    int end = (int)((unsigned)meter.pos * (unsigned)(FR_W + 3) >> 11);         /* in 32nds of a pixel */
    for(int x = x0; x <= x1; x++) {
        int k = (end - 32 * (x - FR_X)) / 3;
        k = k < 0 ? 0 : k > 32 ? 32 : k;
        k = (6 + 26 * k / 32) * meter.alpha / 32;
        for(int r = 0; r < BAR_ROWS; r++) px[DWIDTH * r + x] = theme_mix32(accent, bar_clean[r][x], k);
    }
}
#define BAR_Y (FR_Y + 23 - BAR_ROWS)
static void bar_send(int x0, int x1)
{
    static uint16_t px[BAR_ROWS * DWIDTH];
    if(x0 < FR_X) x0 = FR_X;
    if(x1 > FR_X + FR_W - 1) x1 = FR_X + FR_W - 1;
    if(x0 > x1 || os_dimmed()) return;
    bar_mix(px, x0, x1);
    theme_panel_rows(x0, x1, BAR_Y, BAR_Y + BAR_ROWS - 1, px);
}
#ifdef M2_HOST
int work_bar_at(void) { return meter.up ? meter.pos * 1000 / METER_ONE : -1; }      /* (sim.c's SIM_BARLOG) */
#endif
static void bar_off(void)
{
    bool up = meter.up;
    meter.up = meter.due = false;
    if(up) theme_panel_rows(FR_X, FR_X + FR_W - 1, BAR_Y, BAR_Y + BAR_ROWS - 1, bar_clean[0]);
}
static void bar_all(void) { bar_send(FR_X, FR_X + FR_W - 1); }

static void meter_turn(void)
{
    uint32_t now = cg_ms();
    int since = (int)(now - meter.step), gone = (int)(now - meter.t0);
    if(!meter.up) {
        if(!since || gone < METER_FIRST_MS) return;
        meter.step = now;
        int part = meter.at >> 6;       /* of 1024 */
        int all = part ? (gone < 1 << 20 ? gone * 1024 / part : gone) : gone < 2 * METER_FIRST_MS ? 0 : 1 << 20;
        if(all < (gone < METER_SURE_MS ? 2 : 1) * METER_ALL_MS || all - gone < meter.left) return;
        uint16_t const *f = theme_panel_now();
        if(!f && theme_cur) return;
        for(int r = 0; r < BAR_ROWS; r++)
            if(f) memcpy(bar_clean[r], f + DWIDTH * (BAR_Y + r), sizeof bar_clean[r]);
            else memset(bar_clean[r], 0, sizeof bar_clean[r]);          /* (Casio's status bar) */
        meter.up = true;
        meter.pos = 0;
        meter.alpha = anim_opens() ? 11 : 32;
        meter.since = now;
        bar_all();
        return;
    }
    if(since < METER_STEP_MS) return;
    meter.step = now;
    int was = meter.pos, go = meter.at - was;
    meter.pos += since >= 3 * METER_STEP_MS ? go * 7 / 8 : since >= 2 * METER_STEP_MS ? go * 3 / 4 : go / 2;
    if(meter.alpha < 32) { meter.alpha = meter.alpha > 21 ? 32 : meter.alpha + 11; bar_all(); return; }
    int a = was * (FR_W + 3) / METER_ONE, b = meter.pos * (FR_W + 3) / METER_ONE;
    if(meter.pos != was) bar_send(FR_X + a - 4, FR_X + b + 1);
}
/* the work is over: full, to go with the picture (stopped: gone) */
static void meter_end(int how)
{
    bool up = meter.up;
    meter.on = false;
    if(!up) return;
    if(how) { bar_off(); return; }
    meter.pos = METER_ONE;
    meter.alpha = 32;
    meter.due = true;
    meter.step = cg_ms();
    bar_all();
}
/* the picture is there: the bar stays until it has been seen, then fades; a key ends it at once */
static void bar_fade(void)
{
    for(int left = METER_SEEN_MS - (int)(cg_ms() - meter.since); left > 0 && !key_fresh_down(); left -= METER_STEP_MS / 2) cg_sleep_ms(METER_STEP_MS / 2);
    while(meter.alpha > 8 && !key_fresh_down()) {
        meter.alpha -= 8;
        bar_all();
        cg_sleep_ms(METER_STEP_MS);
    }
    bar_off();
}
/* V103PERF: a key is waited for: no picture came after the work (Trace's key points, and none at the cursor), the full bar stayed */
void work_bar_rest(void) { if(meter.due && !work_on) bar_fade(); }
bool work_bar_in(uint16_t *f)
{
    if(!meter.up) return false;
    for(int r = 0; r < BAR_ROWS; r++) memcpy(bar_clean[r], f + DWIDTH * (BAR_Y + r), sizeof bar_clean[r]);
    if(meter.due && !(anim_opens())) { meter.up = meter.due = false; return false; }
    bar_mix(f + DWIDTH * BAR_Y, FR_X, FR_X + FR_W - 1);
    return true;
}
void work_bar_out(uint16_t *f, bool in)
{
    if(!in) return;
    for(int r = 0; r < BAR_ROWS; r++) memcpy(f + DWIDTH * (BAR_Y + r), bar_clean[r], sizeof bar_clean[r]);
    if(meter.due) bar_fade();
}

void work_begin(void)
{
    if(work_on++) return;
    work_halt = 0;
    work_quiet = false;
    looks = work_phase = 0;
    work_shown = work_waited = work_keys = false;
    work_bar = theme_status_bar();
    work_next = cg_ms() + WORK_SHOW_MS;
#ifdef M2_HOST
    sim_work_begin();
#endif
}

void work_any_key(void) { if(work_on == 1) work_keys = true; }
void work_icon_own(void) { work_bar = false; }

static void work_turn(void)
{
#ifndef M2_HOST
    if(st_on) return;           /* V200SELFTEST: it comes by the clock */
#endif
    uint32_t now = cg_ms();
    if(meter.due && (int)(now - meter.step) > METER_FIRST_MS) bar_off();        /* (no frame yet, but more work after it) */
    if(work_waited) {
        work_waited = work_shown = theme_busy = false;
        work_next = now + WORK_SHOW_MS;
        return;
    }
    if((int32_t)(now - work_next) < 0) return;
    work_next = now + WORK_TURN_MS;
    if(work_bar && !os_dimmed()) {      /* (V200POWER: on a dimmed screen nothing moves) */
        work_icon();
        if(meter.up) bar_all();         /* (its box goes down to the bar's rows) */
    }
}
/* the screen has just been drawn and says that it will take a while: the icon at once */
void work_icon_now(void) { work_next = cg_ms(); work_turn(); }
/* a frame is about to be sent in the middle of the work: the ring in it, where it is (drawn over before the work's end) */
void work_icon_keep(void) { if(work_shown && work_bar) busy_draw(work_phase - 1); }
/* from the tick's interrupt while giac works: the program itself draws nothing then */
bool volatile work_in_giac;
void work_tick(void) { if(work_on && work_in_giac && !work_halt) work_turn(); }

bool work_look(void)
{
    if(!work_on) return false;
    if(work_halt) return true;
#ifdef M2_HOST
    if(sim_work_looks) sim_work_look();
    if(work_halt) return true;
#endif
    STALL_ALIVE();
#ifdef M2_HOST
    bool const due = work_keys;
#else
    /* V103PERF: a graph asks a thousand times while it is drawn, and the keys are 500 instructions to read: once a ms is as good */
    static uint32_t keys_at;
    uint32_t const now = work_keys ? cg_ms() : 0;
    bool const due = work_keys && now != keys_at;
    if(due) keys_at = now;
#endif
    if(due && os_key_there()) { if(!work_halt) work_halt = WORK_KEY; return true; }
    if(++looks & 3) return false;       /* (the clock and the icon: one look in four) */
    work_turn();
    if(meter.on) meter_turn();
    return false;
}

/* 0: the work is done; WORK_BREAK: AC; WORK_OFF: SHIFT AC (no message: the calculator goes off at the next key wait) */
int work_end(void)
{
    if(!work_on || --work_on) { if(meter.depth > work_on) meter.depth = work_on; return work_halt; }
    int how = work_halt;
    work_halt = 0;
    if(work_shown) {                    /* the bar as the screen has it, if nothing is drawn after this */
        int x = busy_x(), y = FR_Y + 1;
        work_shown = theme_busy = false;
        if(theme_status_bar()) cg_update_rect(x, y, x + 29, y + 21);
    }
    if(meter.on) meter_end(how);
    if(how == WORK_BREAK) work_key_used();
    work_quiet = how == WORK_OFF;
    return how;
}

/* Leaving goes on as work that is stopped: the evaluators, the popups and the drawing know already. A loop that takes no
   BACK gets it LEAVE_TRIES times, then the keys are its own */
#define LEAVE_TRIES 40
bool work_leaving;
static uint8_t left_tries;
void work_leave(int how)
{
    if(!how || work_on) return;
    work_break(how, NULL);
    work_halt = (uint8_t)how;
    work_on = 1;
    work_shown = false;
    work_leaving = true;
    left_tries = 0;
}
bool work_left(void)
{
    if(!work_leaving) return false;
    work_leaving = false;
    work_on = 0;
    work_halt = 0;
    return true;
}
int work_back(void)
{
    if(!work_leaving) { work_waited = work_on; return -1; }     /* (a key wait begins) */
    if(++left_tries <= LEAVE_TRIES) return K_BACK;
    work_left();
    return -1;
}

bool work_no_message(char const *t) { return (work_on && work_halt) || (work_quiet && t && !strcmp(t, "Break")); }

/* the message, over what behind() draws */
void work_break(int how, void (*behind)(void)) { if(how == WORK_BREAK && !work_on) popup_message("Break", NULL, behind); }
