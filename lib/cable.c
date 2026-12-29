/* cg: who has the USB cable: cable.h. The rules for our own link's times are linkplan.h's.

   V200CABLE, the fault this ends (24 Dec 2026, a computer's log full of "device descriptor read, error -110"): coming back from the
   OS, gint_world_switch() powers the USB module and puts back the registers it had before, and usb_close() leaves "pull-up on" in
   them. So once the link had been open, every file call and every battery reading plugged in a device that nobody answered:
   55 times in a minute on HOME, in the middle of whatever Casio's USB Flash or the computer was doing. */
#include "cg.h"
#include "cable.h"
#include "linkplan.h"
#include "scrusb.h"
#include "usbflash.h"
#include <gint/gint.h>
#include <gint/drivers.h>
#include <gint/clock.h>
#include <gint/intc.h>
#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#include <gint/mpu/usb.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static bool g_open;             /* the module is on for our link, with or without a computer */
static bool g_want;             /* cg_remote_start: the add-in is up */
static bool g_casio;            /* a session of Casio's */
static scr_t *g_screen;         /* Screen Receiver is on */
static fast_t *g_fast;          /* ... for our own program on the computer */
static bool g_told;             /* "a computer answered" is noted, since the cable went in */
static uint32_t g_check;        /* cg_ms() of the next look */
static uint32_t g_since;        /* opened then */
static uint32_t g_closed_at;
static int g_hold;              /* cg_remote_hold calls not released */
static bool g_was;              /* ... and it was open before the first */
static bool g_heard;            /* a message came since the cable went in, the last at g_heard_at */
static uint32_t g_heard_at;
static int g_closes;            /* times it was closed with nobody talking, since then */
static bool g_out;              /* no cable at the last look */
#define LOOK_MS   1000          /* open: is the cable still in, has a computer come */
#define PROBE_MS  10000         /* an OS whose port is not known: open to look, this often */

__attribute__((weak)) bool cg_link_wanted(void) { return true; }

//--- What happened ---------------------------------------------------------------------

static struct { uint32_t ms; char const *what; uint16_t n; } notes[CG_CABLE_NOTES];
static uint8_t note_at, note_n;

void cg_cable_note(char const *what)
{
    int last = (note_at + CG_CABLE_NOTES - 1) % CG_CABLE_NOTES, before = (last + CG_CABLE_NOTES - 1) % CG_CABLE_NOTES;
    uint32_t now = cg_ms();
    /* a link in use is closed and opened at every save: one pair, counted */
    if(note_n >= 2 && notes[before].what == what && !strncmp(what, "link", 4) && !strncmp(notes[last].what, "link", 4)) {
        notes[before].ms = now;
        if(notes[before].n < 0xffff) notes[before].n++;
        __typeof__(notes[0]) t = notes[before];
        notes[before] = notes[last];
        notes[last] = t;
        return;
    }
    notes[note_at].ms = now;
    notes[note_at].what = what;
    notes[note_at].n = 1;
    note_at = (uint8_t)((note_at + 1) % CG_CABLE_NOTES);
    if(note_n < CG_CABLE_NOTES) note_n++;
}

int cg_cable_text(char *out, int size)
{
    int o = 0;
    if(size > 0) out[0] = 0;
    for(int i = note_n; i > 0; i--) {
        int k = (note_at + CG_CABLE_NOTES - i) % CG_CABLE_NOTES;
        uint32_t ago = cg_ms() - notes[k].ms;
        char l[96];
        int n = snprintf(l, sizeof l, "%u.%u s ago: %s", (unsigned)(ago / 1000), (unsigned)(ago / 100 % 10), notes[k].what);
        if(notes[k].n > 1) n += snprintf(l + n, sizeof l - (size_t)n, " (%u times)", (unsigned)notes[k].n);
        if(o + n + 2 > size) break;
        memcpy(out + o, l, (size_t)n);
        o += n;
        out[o++] = '\n';
        out[o] = 0;
    }
    return o;
}

//--- The module ------------------------------------------------------------------------

extern gint_driver_t drv_usb;                   /* gint */
extern void usb_pipe_init_transfers(void);

/* No pull-up, whatever gint put back. The module's clock stays on, as gint always left it: off here and on again for the next
   call is 3 ms of waiting each time (v200powertest) */
static void module_quiet(void)
{
    if(g_open || cg_screen_on() || !drv_usb.hpowered()) return;
    SH7305_USB.SYSCFG.word = 0;
}

static void link_close(char const *why)
{
    if(g_open) {
        cg_mark(CG_MARK_LINK);
        /* usb_close() waits, for ever, for every transfer to end: one cut off by the computer going away
           never does. Everything here is sent and waited for in place, so none is ours any more */
        usb_pipe_init_transfers();
        /* off the bus first, its interrupts too (V200REAL): these registers are what gint puts back after the next OS call */
        intc_priority(INTC_USB, 0);
        SH7305_USB.INTENB0.word = 0;
        SH7305_USB.BRDYENB = 0;
        SH7305_USB.BEMPENB = 0;
        SH7305_USB.SYSCFG.DPRPU = 0;
        SH7305_USB.SYSCFG.USBE = 0;
        usb_close();
        cg_mark(0);
        g_closed_at = cg_ms();
        cg_cable_note(why);
    }
    g_open = false;
    memset(cg_remote_rows, 0, sizeof cg_remote_rows);
}

static bool link_open(void)
{
    if(g_open) return true;
    if(g_hold || g_casio || cg_screen_on()) return false;
    cg_remote_opening();    /* (a file is read once: before, never while it is open) */
    cg_clock_os();          /* CLK1: the USB link only ever runs at the OS's clock */
    usb_interface_t const *interfaces[] = { &usb_ff_bulk, NULL };
    cg_mark(CG_MARK_LINK);
    g_open = (usb_open(interfaces, GINT_CALL_NULL) == 0);       /* (does not wait for a computer) */
    cg_mark(0);
    g_since = cg_ms();
    if(g_open) cg_cable_note("link opened");
    return g_open;
}

/* VBUS as the module sees it (valid while it is on). It bounces as a plug goes in or out: gone is gone three times */
static bool vbus(void)
{
    for(int i = 0; i < 3; i++) {
        if(SH7305_USB.INTSTS0.VBSTS) return true;
        sleep_us(5000);
    }
    return false;
}

/* Closed because nobody was there, or for a session: not back in a moment, as after a save */
static uint32_t later(void)
{
    if(!g_closes) g_closes = 1;
    return cg_ms() + (uint32_t)cg_link_wait(g_closes++);
}

//--- The OS ----------------------------------------------------------------------------

/* Every hold is followed by one release; they nest: one close for several calls */
void cg_remote_hold(void)
{
    if(g_hold++) return;
    g_was = g_open;
    link_close("link closed: the OS has work");
}

void cg_remote_release(void)
{
    if(g_hold <= 0 || --g_hold || !g_was) return;
    uint32_t now = cg_ms();
    if(cg_link_recent(g_heard, g_heard_at, now, CG_LINK_USED_MS)) { g_check = now; return; }    /* (at the next key wait) */
    g_check = now + cg_link_wait(g_closes++);
}

int cg_os_run(gint_call_t call)
{
    cg_remote_hold();
    if(cg_screen_on()) scr_usb_hold(true);
    int r = gint_world_switch(call);
    if(cg_screen_on()) scr_usb_hold(false);
    module_quiet();
    cg_remote_release();
    return r;
}

//--- Screen Receiver -------------------------------------------------------------------

/* The key wait looks at the screen a few rows at a time, with a look at the keys between them: the rows as the panel has them (theme
   and all), compared with those it saw last. What the computer doesn't have goes out in rectangles, one while the next is made, as
   soon as there is room (scrproto.h). Rows are the middle SCR_W x SCR_H of the screen. */
static bool screen_new;         /* something was drawn since the last look was begun */
static uint8_t screen_y;        /* its next row, 0: none begun */
static uint32_t screen_wait;    /* the last key wait, or look without one */
#define SLICE 8
#define UNWAITED_MS 100
#define UNWAITED_FAST_MS 50
#define FAST_PATIENCE_MS 20

static bool screen_due(void)
{
    /* (nobody reads it, or everything is there: the wait sleeps, and Auto Power Off comes in its time) */
    if(g_fast) return g_fast->watched && (screen_new || g_fast->again || g_fast->looking || g_fast->sending) && !fast_late(g_fast, cg_ms());
    scr_t const *s = g_screen;
    if(s->missed) return false;
    return s->state == SCR_READY ? screen_new || scr_wants(s) : s->state == SCR_CHECK && !s->out_n;
}

static void screen_rows(int n)
{
    static uint16_t row[DWIDTH] __attribute__((aligned(4)));    /* (scr_row takes it by words, from an even pixel) */
    for(; n && screen_y < SCR_H; n--, screen_y++) {
        cg_remote_row(row, screen_y + (DHEIGHT - SCR_H) / 2);
        scr_row(g_screen, screen_y, row + (DWIDTH - SCR_W) / 2);
    }
    if(screen_y < SCR_H) return;
    screen_y = 0;
    scr_seen(g_screen, cg_ms());
}

/* What it found, one packet of it. The interrupt goes on with the last one while this one is made */
static void screen_send(void)
{
    uint32_t now = cg_ms();
    if(!scr_room(g_screen) || !scr_due(g_screen, now) || !scr_make(g_screen, now)) return;
    scr_usb_lock();
    scr_go(g_screen);
    scr_usb_unlock();
}

/* Our own program: a message is written while the last one goes out. A picture that is begun is finished first, whatever is drawn */
static void fast_idle(uint32_t patience)
{
    uint32_t t = cg_ms();
    if(!g_fast->watched) return;
    do {
        if(g_fast->sending) {
            if(!fast_free(g_fast)) {
                if(cg_ms() - t >= patience) return;     /* (it doesn't read just now) */
                continue;
            }
            fast_make(g_fast, cg_ms());
            scr_usb_lock();
            g_fast->made++;
            scr_usb_go();
            scr_usb_unlock();
            t = cg_ms();
            continue;
        }
        if(screen_new || (g_fast->again && !g_fast->looking)) {
            if(!fast_ready(g_fast)) return;
            screen_new = false;
            fast_look(g_fast);
        }
        if(!g_fast->looking) return;
        for(int i = 0; i < SLICE; i++) {
            cg_remote_row(fast_line(g_fast), g_fast->row);
            fast_seen(g_fast);
        }
    } while(!key_fresh_down());
}

/* A plug bounces: out is out three times */
static bool plug_out(void)
{
    for(int i = 0; i < 3; i++) {
        if(i) sleep_us(5000);
        if(cg_usb_cable() != 0) return false;
    }
    return true;
}

static void screen_begin(void) { screen_new = false; screen_y = 0; }

void cg_screen_drawn(void)
{
    if(!cg_screen_on()) return;
    screen_new = true;          /* (a look that is half done starts again) */
    uint32_t now = cg_ms();
    if(g_fast) {
        if((int32_t)(now - screen_wait) < UNWAITED_FAST_MS || g_hold) return;
        screen_wait = now;
        fast_idle(FAST_PATIENCE_MS);
        return;
    }
    if((int32_t)(now - screen_wait) < UNWAITED_MS || !scr_room(g_screen) || g_hold) return;
    screen_wait = now;          /* a script that draws, an animation: ten times a second */
    screen_begin();
    screen_rows(SCR_H);
    screen_send();
}

static void screen_idle(void)
{
    uint32_t now = screen_wait = cg_ms();
    if(scr_usb_plug_moved() || (int32_t)(now - g_check) >= 0) {
        g_check = now + LOOK_MS;
        if(plug_out()) {
            cg_screen_stop("Screen Receiver ended: the cable is out");
            g_out = true;
            return;
        }
    }
    if(g_fast) { fast_idle(FAST_PATIENCE_MS); return; }
    scr_usb_lock();
    scr_tick(g_screen, now);
    scr_usb_unlock();
    if(!scr_room(g_screen)) return;
    if(screen_new) screen_begin();
    else if(!screen_y) { screen_send(); return; }       /* the rest of the last look, or all the colours again */
    do {
        screen_rows(SLICE);
        if(!screen_y) { screen_send(); return; }
    } while(!key_fresh_down());
}

//--- Our link --------------------------------------------------------------------------

/* cg_init: nothing is opened yet, the add-in has files to read first: the first key wait does (rule 3) */
bool cg_remote_start(void)
{
    module_quiet();
    g_want = true;
    g_check = cg_ms();
    g_out = cg_usb_cable() == 0;
    return false;
}

void cg_remote_stop(void)
{
    g_want = false;
    cg_screen_stop("Screen Receiver ended: CG100+ leaves");
    link_close("link closed: CG100+ leaves");
}

/* BAT1: from cg_idle(), so only while the add-in waits for keys */
void cg_remote_idle(void)
{
    if(cg_screen_on()) { screen_idle(); return; }
    if(!g_want || g_hold || g_casio) return;
    if(!cg_link_wanted()) {
        if(g_open) link_close("link closed: Remote is off");
        g_closes = 0;
        g_check = cg_ms();
        return;
    }
    uint32_t now = cg_ms();
    if((int32_t)(now - g_check) < 0) {
        /* waiting to open an unused link again: a cable pulled out and put back starts afresh */
        static uint32_t look;
        if(g_open || (int32_t)(now - look) < LOOK_MS) return;
        look = now;
        int c = cg_usb_cable();
        if(c == 0) g_out = true;
        if(c != 1 || !g_out) return;
    }
    int cable = cg_usb_cable();         /* 1, 0, or -1: not known on this OS */
    if(g_open) {
        g_check = now + LOOK_MS;
        if(usb_is_open() && !g_told) { g_told = true; cg_cable_note("a computer answered"); }
        if(cable == 0 || !vbus()) {
            link_close("link closed: the cable is out");
            g_out = true;
            g_check = now + (cable < 0 ? PROBE_MS : LOOK_MS);
        }
        else if(!usb_is_open() && (int32_t)(now - g_since) >= CG_LINK_HOST_MS) {
            link_close("link closed: no computer answered");    /* a charger, or a computer asleep */
            g_check = later();
        }
        return;
    }
    if(cable == 0) { g_out = true; g_check = now + LOOK_MS; return; }
    if(cable == 1 && g_out) { g_out = g_told = g_heard = false; g_closes = 0; }
    else if(g_closes > 1 && (int32_t)(now - key_last_at) < CG_LINK_KEYS_MS) { g_check = now + LOOK_MS; return; }
    /* V200SNAP: opening it takes a while: not in the second after a key (or after ON), unless it is in use */
    if(key_last_at && !cg_link_recent(g_heard, g_heard_at, now, CG_LINK_USED_MS) && (int32_t)(now - key_last_at) < 1000) return;
    if(g_closed_at && now - g_closed_at < CG_LINK_GAP_MS) return;
    if(!link_open()) {
        g_check = now + PROBE_MS;
        return;
    }
    g_check = cg_ms() + LOOK_MS;
    if(cable == 1) return;
    /* the port is not known: open for a moment to read VBUS */
    sleep_us(10000);
    if(!vbus()) {
        link_close("link closed: no cable");
        g_check = cg_ms() + PROBE_MS;
    }
}

/* sys.c: the key wait looks at the link every tick (else it sleeps as with no cable: a message's
   interrupt wakes it) */
bool cg_remote_busy(void)
{
    if(cg_screen_on()) return screen_due();
    if(!g_open) return false;   /* (asked at every wake: not even the clock is read then) */
    uint32_t now = cg_ms();
    return (cg_link_recent(g_heard, g_heard_at, now, CG_LINK_BUSY_MS)
        || (int32_t)(now - g_since) < CG_LINK_ENUM_MS || cg_files_sandbox);
}

/* CLK1: the module is on for our link */
bool cg_remote_open(void) { return g_open || cg_screen_on(); }
bool cg_remote_connected(void) { return g_open && usb_is_open(); }
/* V200KINFIX: somebody talks over the link (the rig, cg100-remote), or its replay has the calculator */
bool cg_remote_used(void)
{
    return cg_files_sandbox || cg_link_recent(g_heard, g_heard_at, cg_ms(), CG_LINK_USED_MS);
}

void cg_cable_heard(void)
{
    g_heard = true;
    g_heard_at = cg_ms();
    g_closes = 0;
}

void cg_cable_lost(void)
{
    link_close("link closed: the computer stopped reading");
    g_heard = false;
    g_check = later();
}

//--- Sessions --------------------------------------------------------------------------

/* off the bus long enough for the computer to see it go, before the next is on it */
static void gap(void)
{
    uint32_t gone = cg_ms() - g_closed_at;
    if(g_closed_at && gone < CG_LINK_GAP_MS) sleep_us((uint64_t)(CG_LINK_GAP_MS - gone) * 1000);
}

bool cg_screen_on(void) { return g_screen || g_fast; }

/* usbflash.c's cg_usb_session(CG_USB_RECEIVER), or for our own program (CG_USB_VIEWER). False: no cable, or not enough memory */
bool cg_screen_start(bool ours)
{
    if(cg_screen_on() && ours == (g_fast != NULL)) return true;
    cg_screen_stop("Screen Receiver ended: for the other program");
    if(g_casio || g_hold || cg_usb_cable() != 1) return false;
    size_t own = ((ours ? sizeof(fast_t) : sizeof(scr_t)) + 31) / 32 * 32;
    uint8_t *m = malloc(own + (ours ? FAST_ROOM : SCR_ROOM));
    if(!m) return false;
    link_close("link closed: for Screen Receiver");
    gap();
    cg_clock_os();              /* CLK1: as for our link, and cg_remote_open() keeps it there */
    if(ours) fast_init(g_fast = (fast_t *)(void *)m, m + own);
    else scr_init(g_screen = (scr_t *)(void *)m, m + own);
    screen_new = true;
    screen_y = 0;
    g_check = cg_ms() + LOOK_MS;
    scr_usb_open(g_screen, g_fast);
    cg_cable_note(ours ? "Screen Receiver on, for our program" : "Screen Receiver on");
    return true;
}

void cg_screen_stop(char const *why)
{
    if(!cg_screen_on()) return;
    cg_mark(CG_MARK_LINK);
    scr_usb_close();
    cg_mark(0);
    free(g_fast ? (void *)g_fast : (void *)g_screen);
    g_screen = NULL;
    g_fast = NULL;
    g_closed_at = cg_ms();
    cg_cable_note(why);
    g_heard = false;            /* (our link, if it is wanted, not at once) */
    g_check = later();
}

/* ... and out of an add-in that ends some other way (abort) */
__attribute__((destructor)) static void screen_leave(void) { cg_screen_stop("Screen Receiver ended: CG100+ left"); }

void cg_cable_casio(bool on)
{
    if(on) {
        cg_screen_stop("Screen Receiver ended: for Casio's screen");
        link_close("link closed: for Casio's screen");
        gap();
    }
    g_casio = on;
    /* our link, if it is wanted, only when the cable has been out or nobody has pressed a key for a while */
    if(!on) { g_heard = false; g_check = later(); }
}

cg_cable_t cg_cable_state(void)
{
    if(g_casio) return CG_CABLE_CASIO;
    if(g_fast) return g_fast->watched && !fast_late(g_fast, cg_ms()) ? CG_CABLE_SHOWN : CG_CABLE_SCREEN;
    if(g_screen) return g_screen->state == SCR_READY && !g_screen->missed ? CG_CABLE_SHOWN : CG_CABLE_SCREEN;
    if(cg_usb_cable() == 0) return CG_CABLE_OUT;
    if(g_open) return usb_is_open() ? CG_CABLE_LINKED : CG_CABLE_ASKING;
    return cg_usb_cable() == 1 ? CG_CABLE_IN : CG_CABLE_OUT;
}
