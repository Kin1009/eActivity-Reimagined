/* CG100+: no waiting for a key to be let go (calculator only; the simulator's
   keys are a script).

   lib's key_wait_release() stops everything until no key is down, then 30 ms
   more. Every popup calls it before it draws and again before it returns, so
   a menu did not appear, and a choice was not acted on, until the finger was
   off the key: a tenth of a second or two on every menu, whatever the
   drawing costs. A key pressed before the last one was let go was lost too.

   Here (os.h turns the three calls into these) "release" only notes that
   whatever is held now must not count again: until the next fresh press,
   key_wait() drops the held key's auto-repeat. Nothing waits.

   OS_KEYS_WAIT 1 in os.h brings lib's waiting back. */
#include "usblink.h"
#include "os.h"
#include "parts.h"
#include "vars.h"
#include "apps.h"
#include "math2d.h"
#include "boot.h"
#include "owner.h"
#include "theme.h"
#include "batt.h"
#include "settings.h"
#include "subject.h"
#include "casapp.h"
#include "notes.h"
#include "menuanim.h"
#include "batlog.h"
#include "tlog.h"
#include "offfx.h"
#include "offstyle.h"
#include "elog.h"
#include "lock.h"
#include "keepscr.h"
#include "caret.h"
#include "coldstr.h"
#include "giac_run.h"
#include "stall.h"
#include "selftest.h"
#include <stdlib.h>
#include <string.h>
#ifndef M2_HOST
#include "backlight.h"
#include "power.h"
extern int volatile mpy129_ticks;       /* (py_run.c) */
#include <gint/cpu.h>
#endif

/* INP1: SHIFT then AC (OFF) turns the calculator off from any screen, as on the
   OS. Every key CG100+ takes goes through here (the simulator's key_wait too).
   SHIFT reaches the app as usual (its indicator shows); AC after it does not:
   the state is saved, the calculator goes off until ON, then the same screen
   comes back and the app is handed a second SHIFT, which takes its SHIFT off
   again (as the OS has it after ON).

   PWR1: off is the OS's own power-off (lib/power.c: PowerOff, the function the
   OS's SHIFT+AC and Auto Power Off call, found in OS 02.20 and 02.00 and run
   through a world switch as the file calls are). Before, CG100+ only turned
   the backlight off, blacked the panel and kept scanning keys: the CPU and the
   panel stayed on and an "off" calculator drained its batteries in hours. The
   old dark loop is kept for an OS that PowerOff is not known on (os_hw_off).
   The save also records the open app (vars_resume), so if CG100+ is started
   again after a reset (or after the OS restarted on ON) it opens that app, in
   the state it was saved with. */
int os_cur_app = -1;            /* main.c: the app running, -1 on HOME */
int os_cur_subject = -1;
int os_last_app = -1;           /* V1APPS: main.c: the app opened last (an app keeps its place only if
                                   it is opened again next, as on the OS) */
static bool shift_on;
/* BOOT1: a key handed on: the next key the app gets (BOOT3: the key that
   stopped the power-off picture; KEYS1: one pressed during a capture's box) */
static int boot_key = -1;
static uint8_t early_n, early_at;       /* V200CATBACK: presses kept, the next to hand on (below) */
static void watch_on(void);
static bool shift_held;         /* V110DAILY: os_key_filter */
static int handed = -1;         /* V110DAILY: os_key_filter: the key after a held SHIFT, the next key */
int os_key_handed(void) { int h = handed; handed = -1; return h; }

void os_hw_off(void);           /* below; the simulator has its own (sim.c) */
void (*os_hw_wake)(void);       /* BOOT2: run the moment the OS's off returns (lib: cg_power_wake) */
void os_hw_dim(bool dim);       /* BAT1: likewise */
void os_hw_dark(void);          /* V103POWER: the backlight dark before the OS's off (sim.c: logged) */

/* BAT1: what happens while nobody presses a key, as on the OS:
   - after IDLE_MS the pause save (SAVE1, INP1);
   - after the Backlight time (System > Power Properties: powertime.c) the backlight dims (backlight_dim(): the OS's own dimmed state).
     Any key brings it back and also does what it does;
   - after the Auto Power Off time (the same page) CG100+ turns off the
     way SHIFT+AC does (os_power_off: save, the OS's power-off, ON brings
     it back).
   The idle time counts from the last key, or from the end of a long step
   (a solve that took 40 s does not dim the screen the moment it shows).
   Nothing here runs while the program works: only from the key waits
   (os_key_wait below; the simulator's PAUSE=, sim.c). */
/* SAVE1: after a burst of keys, a pause of IDLE_MS saves what changed
   (vars_idle: the open app's state, then the file if its checksum moved) */
/* INP1: 5 s (was 1.5 s). On the calculator the save is a flash write through the
   OS (remove, create, write: a world switch). Started 1.5 s into any pause it
   came just as a student began the next key, and that key waited for it: the
   "random lag". 5 s is a real stop (reading the paper, writing). Leaving
   CG100+, SHIFT+AC and a load still save at once. */
#define IDLE_MS 5000
/* V200SNAP: on a calculator whose storage is slow (a piece of the save took longer than SLOW_MS) the save waits for a
   longer rest: a key tapped wholly inside a piece is lost, whatever comes after it */
#define SLOW_MS 60
#define IDLE_SLOW_MS 15000
static int idle_ms = IDLE_MS;
static bool since;              /* keys since the last save check */
static uint32_t last;           /* when the last key came */
static uint32_t key_at;         /* BAT1: the idle time counts from here */
static bool dimmed;

/* V200SNAP: nothing of our own while a student is typing. What asks the OS for something (the pause save, the battery's
   reading, the battery log) holds the keys while the OS is at it, so it waits until no key has come for CALM_MS, and
   after SHIFT or ALPHA until the key they are for has come (MOD_MS at most: left on and put down, the state is still
   saved). calm_left(): ms until then */
#define CALM_MS 1000
#define MOD_MS 60000
static bool alpha_on;           /* ALPHA was the last key */
static int calm_left(void)
{
    int left = (shift_on || alpha_on || shift_held || keypad_mod() ? MOD_MS : CALM_MS) - (int)(cg_ms() - last);
    return left > 0 ? left : 0;
}
/* BATLOG1: how long the backlight has been dimmed, for the battery log */
static uint32_t dim_at, dim_total;
/* V200POWER: with the extras the backlight goes by the time since the last key alone:
   - it dims while the program works too (work_light, from the tick: a long solve, a script), and is back with the answer;
   - what a screen does by itself (a timed wait ran out: an animation, a turning graph) is no use of the calculator: it does
     not put the dimming or Auto Power Off off;
   - on a dimmed screen nothing moves: the timed waits wait for a key, and the cursor stays shown.
   os_key_wait_watch: a timed wait that looks for something else than a key (a cable) goes on */
static bool os_wait_live;
static bool ran_out;            /* the last wait ended by its time, not by a key */
static volatile bool work_dim;  /* dimmed by work_light */
int os_quiet_ms(void) { return (int)(cg_ms() - last); }
bool os_dimmed(void) { return dimmed; }
uint32_t os_dim_total_ms(void) { return dim_total + (dimmed ? cg_ms() - dim_at : 0); }
static void undim_count(void)
{
    if(dimmed) dim_total += cg_ms() - dim_at;
    dim_at = cg_ms();
}

/* V200SNAP: the pause save, a piece at a time: each step is one storage call at most (save.c), and the key waits look
   at the keys between two of them. A key: the rest stays marked and is written in the next pause. save_at: what is
   being written: 1 the shared store and the open app's state (vars.c), 2 the settings and their files, 3 the error
   log; 0 nothing. The cable's link is closed once for all the pieces */
static uint8_t save_at;
static bool save_old, save_held, save_drew;     /* finishing an earlier pause's; the link held; the OS was at the panel */
static uint32_t save_ms, save_t0, save_next;     /* save_next: cg_ms() before which the next piece does not start */
static tlog_t save_log;
static uint8_t slow_pieces;     /* one now and then is the OS clearing a block: three in a row are slow storage */
static int save_gap(void)
{
    int g = (int)(save_next - cg_ms());
    return g > 0 && g <= 200 ? g : 0;
}

static int os_calls(void)
{
#ifdef M2_HOST
    return 0;
#else
    return cg_protect_info().os_calls;
#endif
}

static void save_let_go(void)
{
    if(save_held) { save_held = false; cg_remote_release(); }
    /* A file the OS writes puts its busy spinner on the panel's status bar, past VRAM: after an OS call the frame
       goes to the panel again (VRAM and the theme's mapped frame are still the screen's) */
    if(save_drew) { save_drew = false; dupdate(); }
}

static void save_start(bool off)
{
    if(!save_at || off) {
        memset(&save_log, 0, sizeof save_log);
        save_log.a = off;
        save_ms = 0;
    }
    save_old = !off && vars_idle_busy();
    save_at = vars_idle_begin(off) ? 1 : 2;
}

/* one piece: true while there is more */
static bool save_piece(void)
{
    if(!save_at) return false;
    if(!save_held) { save_held = true; cg_remote_hold(); }
    int calls = os_calls();
    save_t0 = cg_ms();
    busy_quiet = true;          /* V110POLISH: a save of our own, in a pause: no busy icon */
    bool more = false;
    if(save_at == 1) {
        more = vars_idle_step();
        /* what a key cut short is written: and what changed since */
        if(!more && save_old) { save_old = false; more = vars_idle_begin(false); }
    }
    else if(save_at == 2) more = settings_flush_step();
    else ELOG(elog_flush);      /* V101CRASH: CG100P.LOG, if an error was caught */
    busy_quiet = false;
    if(!more) save_at = save_at < 3 ? save_at + 1 : 0;
    uint32_t took = cg_ms() - save_t0;
    if(os_calls() != calls) {
        save_drew = true;
        save_ms += took;
        save_log.v[0] = tlog_ms(save_ms);
        save_log.v[2]++;
        if(took > save_log.v[1]) save_log.v[1] = tlog_ms(took);
        if(took > 200) took = 200;      /* (as long a gap after it for the keys) */
        if(took > SLOW_MS) { if(slow_pieces < 3) slow_pieces++; }
        else if(slow_pieces) slow_pieces--;
        idle_ms = slow_pieces >= 3 ? IDLE_SLOW_MS : IDLE_MS;
    }
    save_next = cg_ms() + took;
    if(!save_at) {
        if(save_log.v[2]) tlog_add(TL_SAVE, &save_log);
        save_let_go();
    }
    return save_at != 0;
}

/* all of it at once (the simulator's IDLE) */
void os_save_now(void)
{
    save_start(false);
    while(save_piece()) {}
    since = false;
}

static void activity(void)
{
    uint32_t now = cg_ms();
    if(save_at) { save_log.v[3]++; save_let_go(); }     /* V200SNAP: the key first */
    since = true;
    last = key_at = now;
    if(dimmed) { undim_count(); dimmed = false; os_hw_dim(false); }
}

void os_awake(void) { activity(); }     /* screenrecv.c: somebody is looking, without a key */

/* BAT2: the off for dead batteries (batt.c): the OS's own, without its off message */
static bool off_quiet;
bool os_off_quiet(void) { return off_quiet; }

/* BOOT3: with CG100+'s extras the off is CG100+'s own, then the OS's real off
   without its message, over black (Sayer, 9 Dec: "remove our power on screen
   and only have a power off one"):
   - System > Display Settings > Power-off (V200ANIM: a style and an effect, offstyle.c):
     off_play (offfx.c): the screen cuts to the mark at rest, then a red
     CRT close, to black. SHIFT AC: only ON stops it (V200SNAP). Auto
     Power Off: any key stops it, the screen comes back and the key does what
     it does, as if the OS's Auto Power Off had not come yet. Off ("power-off
     can also be disabled ... just instant"): the panel black at once. Casio
     (V1PWR; Sayer, 15 Dec: "Casio's own white off screen ... Hand over to the
     OS's own off screen, not a redrawn copy"): the OS's own off with its
     message, PowerOff(1), as with the extras off (below);
   - then the save (it takes a moment, over black);
   - the off is PowerOff(0), the OS's off without its message (BAT2's off for
     dead batteries): its message (PowerOff(1)) clears the OS's screen to white
     and shows its picture for about a second;
   - the OS's own screen black (lib/power.c: PowerOff(0) puts it on the panel as it wakes);
   - os_wake_screen: the moment PowerOff returns (lib's cg_power_wake), the
     screen is put back, before anything else: that is CG100+'s first frame.
     On ON the OS's own wake paints its area white and lights the backlight
     before it returns (02.20 0x80073FB0(1): it is the OS's code, the colour a
     constant; REPORT-boot2.md), then puts its black screen up; the screen
     comes straight after. BOOT1/BOOT2 played a boot screen here: none now.
   With the extras off (Casio's own screens) the off is exactly the OS's:
   PowerOff(1) over a copy of the screen, nothing at ON. */
#ifdef M2_HOST
bool sim_power_black;           /* (lib/power.c's cg_power_black) */
void sim_frame(char const *what, uint16_t const *fb);
void sim_frame_shown(char const *what);
#else
void __real_dupdate(void);
#endif

/* gint_vram, black, to the panel past the theme (black is black): only the start's */
static void show_black(char const *what)
{
    memset(gint_vram, 0, (size_t)DWIDTH * DHEIGHT * sizeof *gint_vram);
#ifdef M2_HOST
    sim_frame(what, gint_vram);
#else
    (void)what;
    __real_dupdate();
#endif
}

/* BOOT3: started by the loader at power-on ("Start in CG100+"): the OS's wake
   has just painted its area white (as at ON): black at once, before the
   settings' files, the pictures and the rest of the start (main.c) */
static void start_watch(bool kept);
void os_power_on_black(void)
{
    if(!os_extras || !cg_power_on_start()) return;
    int place;
    bool kept = keep_show(&place);    /* V200SNAP: after a long off, the screen as it was: the app is behind it in 0.2 s */
    if(!kept) { show_black("cg-start"); start_due = start_anim_on(); }     /* V200ANIM: dupdate's first frame comes out of it */
#ifndef M2_HOST                         /* (the tests' own harness has no HOME) */
    else home_place_set(place);
#endif
    start_watch(kept);
}

/* LOCK: the app to open again when the lock screen itself is turned off (main.c) */
int os_resume_keep = -1;

/* V200SNAP: the screen is still in gint_vram, and mapped to the theme's colours before the off: one transfer */
static bool wake_shown, wake_ready;
static uint32_t on_at;
static void os_wake_screen(void)
{
#ifdef M2_HOST
    if(start_anim_on()) { theme_make_ready(); start_play(theme_ready_frame()); }      /* V200ANIM */
    sim_frame_shown("cg-wake");
#else
    on_at = cg_ms();
    off_done();
    if(start_anim_on() && wake_ready) start_play(theme_ready_frame());     /* V200ANIM */
    if(wake_ready) theme_show_ready();
    else dupdate();
#endif
    wake_shown = true;
}

int keypad_mod_keep(void);     /* calc.c */
void keypad_mod_back(int kept);
/* LOCK: the same moment with a password: its screen, never the app's */
static void lock_wake(void)
{
    on_at = cg_ms();
    off_done();
    lock_draw_wake();
    wake_shown = true;
}

static bool power_off_quiet;    /* PowerOff without its message (BAT2, BOOT2) */
bool os_power_off_message(void) { return !power_off_quiet; }

/* BOOT3: System > Display Settings > Power-off > Style (with the extras): 0 Off, 2 Casio
   (V1PWR), the others ours */
bool os_off_anim(void) { return os_extras && set_v[SI_OFFANIM] && set_v[SI_OFFANIM] != 2; }    /* V200ANIM: any of ours (offstyle.h) */
static bool os_off_casio(void) { return !os_extras || set_v[SI_OFFANIM] == 2 || (set_v[SI_OSSAVE] & 1); }   /* V200COUNTRY */

/* V200SNAP: when the keys that asked for an off went down, and what ran then (tlog.h) */
static uint32_t shift_took, ac_at;
static uint8_t shift_by, ac_by;
static bool off_ran;            /* power_off has run to ON */
static volatile bool off_due;   /* SHIFT AC came while the program worked (watch) */
static bool off_dark;           /* the backlight went dark while a calculation went on (watch) */
static tlog_t on_log;
static uint8_t on_wait;         /* ON's entry still waits for: 1 the first key, 2 its answer, 4 nothing left to do */
static bool on_note;            /* the battery log's entry for ON is still to be made */

static void on_log_end(void)
{
    if(on_wait) tlog_add(TL_ON, &on_log);
    on_wait = 0;
}
static void on_note_now(void)
{
    if(on_note) { on_note = false; batlog_on(); }
}

/* V200SNAP: a key pressed the moment after ON, ON itself still down or not, is a key: at ON only ON and what was held
   as the calculator went off count as seen already */
static uint8_t off_rows[12];
static void keys_at_off(void)
{
#ifndef M2_HOST
    keys_raw(off_rows);
#endif
}
static void watch_from(uint8_t const rows[12]);
static void keys_at_on(void)
{
#ifndef M2_HOST
    uint8_t now[12];
    keys_raw(now);
    for(int i = 0; i < 12; i++) now[i] &= off_rows[i];
    now[K_ON >> 4] |= 1 << (7 - (K_ON & 15));
    keys_known(now);
    off_due = false;
    watch_from(now);
    key_last_at = cg_ms();      /* (the cable's link waits for a quiet moment too: lib/remote.c) */
#endif
}

/* ON while an off is under way: the calculator stays on. The looks are between the steps of the save, and one step can take longer
   than a tap (storage full: Python's files): the tick keeps it (on_hit) */
static volatile bool on_hit;
static bool on_pressed(void)
{
#ifdef M2_HOST
    return false;
#else
    keys_update();
    return key_pressed(K_ON) || on_hit;
#endif
}

/* The off is called off: the screen back as it was. What was not saved yet is still marked */
static void stay_on(bool dark)
{
    off_done();
    if(dark) os_hw_dim(false);
    dupdate();
    vars_resume = -1;
    activity();                 /* (the idle time starts again; the backlight back; the rest saved in the next pause) */
    key_wait_release();
    early_n = early_at = 0;
    watch_on();                 /* (the key that called it off was looked for by the off itself) */
}

/* V200SNAP, in this order: the picture (ready since before the key: offfx.c), the backlight dark, and only then what
   takes time: the battery log's reading and the save, a piece at a time. ON ends it at any point up to the OS's own
   off. gint_vram is not touched, so the screen after ON is one transfer. */
static void power_off(bool autooff)
{
    uint32_t t0 = ac_at ? ac_at : cg_ms();
    ac_at = 0;
    on_hit = false;
    shift_on = false;
    CARET(caret_restore)();
    os_mod_unpatch(gint_vram);  /* V103POWER: ON shows the screen without SHIFT's indicator (cgemu: 10 ms of it at ON) */
    bool own = !os_off_casio() && !off_quiet, locked = lock_draws();
    tlog_t e = { 0, { 0xFFFF, 0xFFFF, 0xFFFF, tlog_ms((int32_t)shift_took), tlog_ms((int32_t)(cg_ms() - t0)) }, shift_by, ac_by };
    if(own) {
        int k = off_dark ? -1 : off_play(autooff);      /* (dark already: a long calculation is over) */
        e.v[0] = tlog_ms((int32_t)(off_shown_at() - t0));
        if(k != -1) {           /* a key stopped it: Auto Power Off any, SHIFT AC ON */
            stay_on(off_dark);
            off_dark = false;
            if(k >= 0) boot_key = k;
            return;
        }
        /* V103POWER: the panel is black now: the backlight goes dark here, before the save, not
           when the OS gets to it. The save's file writes put the OS's busy circle on the panel
           (top right), and PowerOff itself paints its work area white (02.20 0x80307040:
           0x8007B9A4, the colour a constant) about 20 ms before its own backlight off
           (0x8030746A): cgemu showed both over the black, a white blink at the end of every off.
           The OS's wake sets the backlight again (its LCD init, then the user's level). */
        os_hw_dark();
        off_dark = false;
        e.v[1] = tlog_ms((int32_t)(cg_ms() - t0));
    }
    on_note_now();
    on_log_end();
    batlog_off();               /* BATLOG1: the reading just before the off (in the file if it is written now) */
    undim_count();              /* (the off is not dimmed time) */
    if(locked) clip_offer_drop();       /* LOCK: SHIFT 0 on the lock screen offers nothing of the app's */
    vars_resume = os_cur_subject >= 0 ? APP_COUNT + os_cur_subject : os_cur_app >= 0 ? os_cur_app : os_resume_keep;
    pt_settled();               /* V200BOOT: the OS keeps its two times in flash as it powers off */
    if((set_v[SI_OSSAVE] & 1) && !own && !off_quiet) {    /* V200COUNTRY: the OS saves its own in this off (os_save_due) */
        set_v[SI_OSSAVE] &= ~1;
        settings_files_later();
    }
    save_start(true);           /* the open app's state, the files that changed, the settings, the error log */
    while(save_piece())
        if(own && on_pressed()) { save_let_go(); stay_on(true); batlog_on(); return; }
    busy_quiet = true;
    if(off_quiet) vars_save_log();      /* BATLOG1: dead batteries: the log too, before the RAM may go */
    since = busy_quiet = false;
    power_off_quiet = own || off_quiet;    /* (V1PWR: Casio's is the OS's message) */
    wake_shown = false;
    os_hw_wake = locked ? lock_wake : os_extras ? os_wake_screen : NULL;
    bool black = own || (off_quiet && os_extras) || locked;     /* (LOCK: the OS puts its screen back at ON, before ours) */
#ifdef M2_HOST
    wake_ready = true;
    sim_power_black = black;
#else
    wake_ready = !locked && theme_make_ready();
    cg_power_black = black;
    /* (a long off starts CG100+ again. LOCK: with a password nothing of the screen stays behind to be shown) */
    if(wake_ready && os_extras && !lock_exists()) keep_screen(theme_ready_frame(), home_place());
    if(own && on_pressed()) { keep_forget(); stay_on(true); batlog_on(); return; }
#endif
    uint16_t *keep = NULL;
    theme_marks_t marks;
    if(locked) {                /* LOCK: the lock screen draws over the app's: that is kept; the cable's link is closed */
        size_t n = (size_t)DWIDTH * DHEIGHT * sizeof *gint_vram;
        theme_marks(&marks, false);
        if((keep = malloc(n))) memcpy(keep, gint_vram, n);
        lock_before_off();
    }
    e.v[2] = tlog_ms((int32_t)(cg_ms() - t0));
    tlog_add(TL_OFF, &e);
    uint32_t off_s = os_rtc_s();
    on_at = 0;
    keys_at_off();
    os_hw_off();                /* PWR1: off until ON (the screen while off is its business) */
    keys_at_on();
    off_ran = true;
    if(!on_at) on_at = cg_ms();
    os_hw_wake = NULL;
    power_off_quiet = false;
    batt_after_on();            /* BAT2: the level again once the keys are quiet */
    off_done();
    uint32_t on_s = os_rtc_s(), on_ms = cg_ms() - on_at;
    if(locked) {                /* LOCK: back only once it is open (HOME pressed there is not the app's) */
        int mod = keypad_mod_keep();
        key_wait_release();
        lock_after_on();
        keypad_mod_back(mod);   /* (else the app's second SHIFT, below, would turn its SHIFT on, not off) */
        os_home_clear();
        if(keep) memcpy(gint_vram, keep, (size_t)DWIDTH * DHEIGHT * sizeof *gint_vram);
        free(keep);
        theme_marks(&marks, true);
        theme_dirty(0, DHEIGHT - 1);
        shift_on = false;
        wake_shown = false;
        on_ms = 0xffff;
    }
    if(!wake_shown) dupdate();
    keep_forget();
    memset(&on_log, 0xff, sizeof on_log);
    on_log.a = on_log.b = 0;
    on_log.v[0] = tlog_ms((int32_t)on_ms);
    uint32_t mins = on_s > off_s ? (on_s - off_s) / 60 : 0;
    on_log.v[4] = mins > 65534 ? 65534 : (uint16_t)mins;
    on_wait = 7;
    vars_resume = -1;           /* written with the next save: a normal start opens HOME */
    key_wait_release();         /* ON is held now: it must not count as a key */
    last = key_at = cg_ms();    /* V200SNAP: (last: nothing of our own for a second) */
    dim_at = key_at;
    if(dimmed) { dimmed = false; os_hw_dim(false); }    /* DIMWAKE: the tick may have dimmed it since os_hw_off */
    shift_took = 0;
    on_note = true;             /* BATLOG1: the reading just after ON, and the minutes off: when the keys are quiet */
#ifdef M2_HOST
    on_note_now();              /* (time stands still here) */
#endif
}

/* V200SNAP: SHIFT and AC while the program works (a calculation, a plot, a redraw): nothing scans the keys then, so an off
   asked for did nothing until the work was done, and a tap was lost. The tick's interrupt looks (lib: cg_tick_hook, every
   16 ms): SHIFT AC puts the power-off's first picture up at once, and what the program draws from then on does not reach
   the panel; a calculation AC can stop, stops (os_off_asked()); at the next key wait the off goes on from there. One that
   goes on for BUSY_OFF_MS: black, the backlight dark. ON takes it all back */
#define BUSY_OFF_MS 2500
#define TAP_MS 1000             /* a tap nothing saw is handed on, this old at most */
static uint8_t by_now = TR_APP; /* TR_*: what the program does (0 in the key waits) */
static uint32_t step_t0, step_end;      /* the last idle step, and what it was */
static uint8_t step_by;
#ifdef M2_HOST
static void watch_from(uint8_t const rows[12]) { (void)rows; }
static void start_watch(bool kept) { (void)kept; }
static void watch_on(void) {}
void os_keys_taken(void) {}
int os_key_next(void) { return -1; }       /* (the simulator's keys come when they are asked for) */
bool os_key_there(void) { return false; }
bool os_leaving(void) { return false; }
bool os_off_asked(void) { return false; }
#else
static bool busy_shift;         /* SHIFT is on, as the next key will find it */
static uint32_t busy_shift_at;  /* ... since */
static uint8_t seen[12];
/* V200CATBACK: no press is lost. Nothing scans the keys while the program draws, searches, opens a part or saves, so a key tapped wholly
   inside such work was gone (BACK in the search of HOME: "it did nothing, then it worked"). The tick sees it, it is kept, and handed on at
   the next key waits in its order, as the OS does with its own 16. Only two things are not: what was tapped over TAP_MS ago in a
   calculation (work_begin: the ring turned, and who waits taps at anything), but for one BACK or HOME; and what an app took itself
   (os_keys_taken: a script, an animation that keys do not end) */
#define TAPS 16
static volatile struct { uint8_t key; bool work; uint32_t at; } tap_q[TAPS];
static volatile uint8_t tap_n;
static uint8_t early[TAPS];
static bool in_step;            /* os_idle_step runs: the keys are kept, no more (it may be drawing the off's picture itself) */
static int early_key(void)
{
    return early_at < early_n ? early[early_at++] : -1;
}
static bool leaves(int k) { return k == K_BACK || k == K_HOME || k == K_AC; }
/* (in the interrupt, or with it off) */
static void tap(int k)
{
    if(k == K_ON) return;
    int i = tap_n < TAPS ? tap_n++ : leaves(k) ? TAPS - 1 : -1;     /* (full: the way out is worth more than the last of them) */
    if(i < 0) return;
    tap_q[i].key = (uint8_t)k;
    tap_q[i].work = work_on;
    tap_q[i].at = cg_ms();
}
static int fresh_key(uint8_t const now[12])
{
    for(int r = 0; r < 12; r++) {
        int b = now[r] & ~seen[r];
        if(b) return r << 4 | (7 - __builtin_ctz(b));       /* (V103PERF: a long work asks at every other step) */
    }
    return -1;
}

bool os_off_asked(void) { return off_due; }

/* A script runs (py_run.c). The interpreter counts its steps between two looks at AC, and one step may be a sort or a file: so the
   tick asks for the next look (mpy129_ticks: 0), sees an AC tapped between two of them, and tells stall.c that the script goes on.
   With an AC waiting it does not: a script that never comes to look still gets stall.c's way out */
static volatile bool script_on, script_ac;
void os_script_on(bool on)
{
    script_ac = false;
    script_on = on;
}
bool os_script_ac(void)
{
    cpu_atomic_start();
    bool ac = script_ac;
    script_ac = false;
    if(key_down(K_AC)) {        /* (seen here: the tick must not count the same press again) */
        ac = true;
        seen[K_AC >> 4] |= 1 << (7 - (K_AC & 15));
    }
    cpu_atomic_end();
    return ac;
}

static void watch_from(uint8_t const rows[12])
{
    cpu_atomic_start();
    memcpy(seen, rows, sizeof seen);
    busy_shift = shift_on;
    tap_n = 0;
    cpu_atomic_end();
}
/* the keys as the last scan had them: one that went down after it is still to come */
static void watch_on(void)
{
    uint8_t rows[12];
    keys_seen(rows);
    watch_from(rows);
}
void os_keys_taken(void)
{
    keys_update();
    early_n = early_at = 0;
    watch_on();
}
int os_key_next(void)
{
    uint8_t now[12];
    int k = -1;
    if(boot_key >= 0) return boot_key;
    if(early_at < early_n) return early[early_at];
    cpu_atomic_start();
    if(tap_n) k = tap_q[0].key;
    else { keys_raw(now); k = fresh_key(now); }
    cpu_atomic_end();
    return k;
}
bool os_key_there(void)
{
    key_fresh_down();           /* (a key let go is noted, and the held one's repeat goes on being counted: cg.h) */
    int k = os_key_next();
    return (k >= 0 && k != K_ON && k != K_AC) || key_repeat_left() == 0;       /* (AC is the tick's: "Break") */
}
bool os_leaving(void)
{
    uint8_t now[12];
    for(int i = early_at; i < early_n; i++) if(leaves(early[i])) return true;
    for(int i = 0; i < tap_n; i++) if(leaves(tap_q[i].key)) return true;
    keys_raw(now);
    int k = fresh_key(now);
    return leaves(k);
}

/* in the tick's interrupt; a frame on its way to the panel comes first (the backlight's commands take the same bus) */
static void work_light(bool down)
{
    uint32_t t = cg_ms();
    if(down) key_at = t;
    int dim = os_dim_ms();
    bool want = dim > 0 && dim < os_off_ms() && (int)(t - key_at) >= dim;
    if(want == dimmed || off_panel_busy()) return;
    undim_count();
    dimmed = work_dim = want;
    os_hw_dim(want);
}

#define WORK_HALT_GIAC() do { if(work_in_giac) giac_halt(); } while(0)     /* (giac_run.c) */
static void watch(void)
{
    uint8_t now[12];
    keys_raw(now);
    if(key_in(now, K_ON) && !key_in(seen, K_ON)) on_hit = true;
    if(by_now == TR_WAIT && !in_step) { memcpy(seen, now, sizeof seen); return; }       /* (the key wait sees them itself) */
    int fresh = fresh_key(now);
    for(int r = 0; r < 12; r++) seen[r] &= now[r];
    if(fresh >= 0) seen[fresh >> 4] |= 1 << (7 - (fresh & 15));     /* (two at once: the other at the next tick, or watch_take) */
    if(in_step) { if(fresh >= 0) tap(fresh); return; }
    if(script_on) {
        mpy129_ticks = 0;
        if(!script_ac && !off_due) STALL_ALIVE();
    }
    if(off_due) {
        if(fresh == K_ON) {
            off_due = false;
            busy_shift = false;
            off_done();
            if(off_dark) { off_dark = false; os_hw_dim(false); }
            theme_show_last();
        }
        else if(os_off_casio()) ;
        else if(!off_showing()) off_show_first();
        else if(!off_dark && (int)(cg_ms() - off_shown_at()) > BUSY_OFF_MS) { off_dark = true; off_black(); os_hw_dark(); }
        return;
    }
    if(os_extras) {
        bool down = false;
        for(int r = 0; r < 12; r++) if(now[r]) down = true;
        work_light(down);
    }
    if(fresh < 0) { work_tick(); return; }
    if(fresh == K_AC && work_on && !busy_shift) {       /* V200STOP: AC ends the work, and what was typed ahead of it goes too */
        if(!work_halt) { work_halt = WORK_BREAK; WORK_HALT_GIAC(); }
        tap_n = 0;
        return;
    }
    if(fresh == K_AC && script_on && !busy_shift) { script_ac = true; tap_n = 0; return; }
    if(!(fresh == K_AC && busy_shift)) tap(fresh);
    if(fresh == K_SHIFT) { busy_shift = !busy_shift; busy_shift_at = cg_ms(); return; }
    if(fresh == K_AC && busy_shift) {
        off_due = true;
        if(work_on) { work_halt = WORK_OFF; WORK_HALT_GIAC(); }
        ac_at = cg_ms();
        ac_by = by_now;
        if(!os_off_casio()) off_show_first();
        return;
    }
    busy_shift = false;
}

/* a key wait begins: what was tapped while nobody looked (a key still down, the wait finds itself). True: an off, and
   the app had taken the SHIFT before it (it gets a second one, as in os_key_filter) */
/* V200SNAP: started by the loader at ON: a key pressed while CG100+ starts is a key too, and ON's times are logged */
static void start_watch(bool kept)
{
    uint8_t on[12] = { 0 };
    on[K_ON >> 4] = 1 << (7 - (K_ON & 15));
    watch_from(on);
    memset(&on_log, 0xff, sizeof on_log);
    on_at = 0;
    on_log.v[0] = tlog_ms((int32_t)cg_ms());
    on_log.a = 1;
    on_log.b = kept;
    on_wait = 7;
    key_last_at = cg_ms();
    cg_tick_hook = watch;
}

static bool watch_take(void)
{
    if(!cg_tick_hook) { watch_on(); cg_tick_hook = watch; }     /* (what is still held from before CG100+ is no press) */
    uint8_t now[12];
    cpu_atomic_start();         /* a key that went down since the last tick: it waits its turn behind those kept */
    keys_raw(now);
    if(by_now != TR_WAIT || in_step)
        for(int k; (k = fresh_key(now)) >= 0; seen[k >> 4] |= 1 << (7 - (k & 15))) tap(k);
    memcpy(seen, now, sizeof seen);
    by_now = TR_WAIT;
    in_step = false;
    cpu_atomic_end();
    if(off_due) {
        bool had = shift_on;
        off_due = false;
        for(int i = 0; i < tap_n; i++) if(tap_q[i].key == K_SHIFT) { shift_by = TR_APP; shift_took = ac_at - busy_shift_at; break; }
        early_n = early_at = 0;
        power_off(false);
        return had;
    }
    int n = 0, was = early_n - early_at;
    uint8_t keys[TAPS];
    bool out = false;
    for(int i = 0; i < tap_n; i++) {
        int k = tap_q[i].key;
        if(tap_q[i].work && (int)(cg_ms() - tap_q[i].at) > TAP_MS) {
            if((k != K_BACK && k != K_HOME) || out) continue;
            out = true;
        }
        keys[n++] = (uint8_t)k;
    }
    if(tap_n) {
        bool down = false;
        if(n == 1 && !was && key_in(now, keys[0])) {    /* the only one, still down: a new press for the scan. (With others before it,
                                                           it is up again by the time they are done: kept like them) */
            down = true;
            n--;
            now[keys[n] >> 4] &= ~(1 << (7 - (keys[n] & 15)));
        }
        memmove(early, early + early_at, (size_t)was);
        early_at = 0;
        early_n = (uint8_t)was;
        for(int i = 0; i < n; i++) if(early_n < TAPS) early[early_n++] = keys[i];
        for(int i = 0; i < tap_n; i++) down |= key_in(now, tap_q[i].key);
        if(down) keys_known(now);
    }
    tap_n = 0;
    return false;
}
#endif

/* V200STOP: the AC that stopped the work: still down, it is not a new press for the key wait after it */
void work_key_used(void)
{
#ifndef M2_HOST
    uint8_t now[12];
    keys_raw(now);
    keys_known(now);
    key_wait_release();
#endif
}

void os_power_off(void) { power_off(false); }

void os_power_off_dead(void)
{
    off_quiet = true;
    power_off(false);
    off_quiet = false;
}

/* KEYS1: a capture asked for, taken when the app next waits for a key */
static bool capt_due;
/* KEYS1: SHIFT's, ALPHA's and CLIP's indicator in the status bar on every
   screen, as on the OS (measured: HOME, Catalog, Settings, Tools, the View
   Window, Graph&Table's list and tabs). An editor's line keeps its own
   (keypad_mod_icon); here it is drawn when a key wait starts, over whatever
   the screen drew, and taken off again if the screen is not drawn again. */
static bool alpha_lock_key;     /* ... after SHIFT (A-LOCK) */
static int mod_before;          /* keypad_mod() when SHIFT or ALPHA came */
static bool mod_shown;
static int mod_x, mod_y;
static uint16_t mod_under[23 * 23], mod_drawn[23 * 23];
extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock, img_mod_clip;

static void mod_patch(uint16_t *buf, bool get)
{
    for(int r = 0; r < 23; r++)
        for(int c = 0; c < 23; c++) {
            uint16_t *p = &gint_vram[DWIDTH * (mod_y + r) + mod_x + c];
            if(get) buf[23 * r + c] = *p;
            else *p = buf[23 * r + c];
        }
}

bool os_shift_arrows;           /* EACT3: the screen has a use for SHIFT and an arrow key (eActivity's page) */
bool os_mod_own;                /* V1APPS: the screen draws its own (File Name) */
/* V110GEOM: ALPHA is a command there (Geometry's Select Figure): no ALPHA indicator after it */
void os_alpha_off(void) { alpha_on = alpha_lock_key = false; }
int os_key_last = -1;           /* V110SEARCH: os.h */
bool os_from_search;                       /* V110SEARCH: an app opened by HOME's search (home.c home_open_app) */
static void mod_indicator(void)
{
    bool changed = false;
    if(mod_shown) {
        mod_shown = false;
        uint16_t now[23 * 23];
        mod_patch(now, true);
        if(!memcmp(now, mod_drawn, sizeof now)) { mod_patch(mod_under, false); changed = true; }
    }
    int m = keypad_mod();               /* 1 SHIFT, 2 ALPHA, 3 A-LOCK, 4 A-LOCK + SHIFT */
    bool keypad = m != mod_before;      /* an editor's line took the key */
    bopti_image_t const *img = NULL;
    if(os_mod_own) ;
    else if(shift_on) img = !keypad || m == 1 || m == 4 ? &img_mod_shift : NULL;
    else if(keypad_clip()) img = &img_mod_clip;
    else if(alpha_on) {
        if(keypad) img = m == 2 ? &img_mod_alpha : m == 3 ? &img_mod_alock : NULL;
        else img = alpha_lock_key ? &img_mod_alock : &img_mod_alpha;
    }
    if(img) {
        mod_x = FR_X + 16;
        mod_y = FR_Y;
        mod_patch(mod_under, true);
        dsubimage(mod_x, mod_y, img, 0, 0, 23, 23, DIMAGE_NONE);     /* (23 columns: see keypad_mod_icon) */
        mod_patch(mod_drawn, true);
        mod_shown = changed = true;
    }
    if(changed) dupdate();
}

void os_mod_unpatch(uint16_t *frame)
{
    if(!mod_shown) return;
    /* V103POWER: an editor draws the same icon itself (keypad_mod_icon), so what was under
       ours is that icon again (cgemu: Calculate's ON showed SHIFT's for 15 ms, until its
       redraw): then each row is the plain status bar's colour, from its right end */
    bool own = !memcmp(mod_under, mod_drawn, sizeof mod_drawn);
    for(int r = 0; r < 23; r++) {
        uint16_t *row = &frame[DWIDTH * (mod_y + r) + mod_x];
        if(!own) memcpy(row, &mod_under[23 * r], 23 * sizeof *mod_under);
        else for(int c = 0; c < 23; c++) row[c] = frame[DWIDTH * (mod_y + r) + DWIDTH - 1];
    }
}

void os_wait_begin(void)
{
    if(capt_due) {
        capt_due = false;
        os_capture();
    }
    popup_closing = 0;      /* V110AUDITGRAPH */
    part_told = false;      /* V210PARTERR: the person has the screen again */
    mod_indicator();
    anim_wait();            /* V200ANIM */
    CARET(caret_wait)();
}

/* V110DAILY: HOME pressed in an app: the waits below give it again (popups and edit lines close, the app
   returns) until main.c's loop has the app back. A loop that never takes HOME gets it HOME_TRIES times, then the
   keys are its own again (as before) */
#define HOME_TRIES 40
static int home_due;
static bool home_nest;
int os_home_forced(void)
{
    if(!home_due || (os_cur_app < 0 && !home_nest)) return -1;
    if(++home_due > HOME_TRIES) { home_due = 0; return -1; }
    return K_HOME;
}
void os_home_clear(void) { home_due = 0; work_left(); }
/* a screen HOME opens over itself (Solve a Question, the search): HOME there comes back to HOME too */
void os_home_nest(bool on) { home_nest = on; home_due = 0; }

/* V110KEYS (measured in every app, popups and HOME): SHIFT and a key without a SHIFT legend does nothing (an arrow is
   the arrow); ALPHA and a key without a letter is the plain key. No digit picks a row of a popup, or an app of HOME,
   after either. SHIFT EXE is Calculate's alone, SHIFT DEL (INS) a typed line's */
bool os_shift_exe;              /* Calculate's line waits for the key */
bool os_shift_unused;
static bool os_message;         /* a message is up */
int os_message_wait(void)
{
    int k = K_SHIFT;
    os_message = true;
    while(k == K_SHIFT || k == K_ALPHA) k = key_wait();
    os_message = false;
    return k;
}
bool os_hotkeys;                /* a question or a choice waits: digits pick */
static bool line_live;
bool eq_types_something(int k);
static bool shift_dead(int k)
{
    switch(k) {
    case K_BACK: case K_HOME: case K_CATALOG: case K_VARIABLE: case K_PGUP: case K_PGDOWN:
    case K_SETTINGS: case K_TOOLS: case K_NEXTTAB: case K_PREVTAB: case K_OK: return true;
    case K_EXE: return !os_shift_exe;
    case K_DEL: return !line_live;
    }
    return false;
}
static bool plain_key(int k)
{
    return k != K_SHIFT && k != K_ALPHA && k != K_FORMAT && !eq_types_something(k);
}

/* V200CATBACK: a key that typed a character goes on typing while it is held (lib: key_type_on; Key Repeat in System > CG100+). The editor
   says so where the character goes in (os_typed), so a key that chooses, opens or does something never repeats, nor does one that found
   no room. SHIFT and ALPHA are over after one key: a repeat finds them as the press did, and types the same */
static bool typed;
static int rep_key = -1, rep_mod;
static bool rep_shift, rep_alpha, rep_lock;
static bool held;       /* a release was asked for: no repeats until a fresh press */
static void type_repeats(void) { key_type_repeats = os_extras && set_v[SI_KEYREP] != 0; }
void os_typed(void)
{
    if(!key_type_repeats || os_key_last != rep_key || !eq_types_something(rep_key)) return;
    typed = true;
    held = false;
    key_type_on(rep_key);
}
static bool again;
bool os_type_again(void) { return again; }
void os_type_stop(void) { typed = again = false; key_type_off(); key_wait_release(); }
static void repeat_as_pressed(int k)
{
    typed = again = false;
    if(k == rep_key && key_held_ms() > 0 && key_type_repeats && eq_types_something(k)) {
        shift_on = rep_shift;
        alpha_on = rep_alpha;
        alpha_lock_key = rep_lock;
        keypad_mod_put(rep_mod);
        again = true;
        return;
    }
    rep_key = k;
    rep_shift = shift_on;
    rep_alpha = alpha_on;
    rep_lock = alpha_lock_key;
    rep_mod = keypad_mod();
}

int os_key_filter(int k)
{
    key_del_repeats = key_accel = os_extras;        /* KEYS1: held DEL repeats with CG100+'s extras (lib/keys.c) */
    type_repeats();
    if(k < 0) return k;
    popup_closing = 0;
    os_shift_unused = false;
    activity();
    anim_key();                 /* V200ANIMALL */
    keypad_mod_used(false);
    repeat_as_pressed(k);
    line_live = m2_line_live || (line_live && shift_on);
    if(!os_extras && shift_on && k == K_HOME) { shift_on = false; os_shift_unused = true; return K_SHIFT; }
    if(k == K_HOME && (os_cur_app >= 0 || home_nest)) home_due = 1;      /* V110DAILY */
    /* V110DAILY: SHIFT 0 on an answer an app offers (calc.c clip_offer): SHIFT is held back from the app
       (its indicator shown) until the next key; 0 then opens Clipboard > Copy, anything else (SHIFT again too)
       reaches the app as SHIFT and then that key, as before */
    if(shift_held) {
        shift_held = false;
        if(k == K_0) { shift_on = false; clip_offer_copy(); return K_SWALLOWED; }
        handed = k;
        shift_on = false;
        k = K_SHIFT;
    }
    else if(k == K_SHIFT && !shift_on && !alpha_on && !keypad_mod() && clip_offered()) {
        shift_held = shift_on = true;
        mod_before = keypad_mod();
        return K_SWALLOWED;
    }
    if(k != K_SHIFT && k != K_ALPHA) clip_offer_drop();
    if(shift_on && os_extras && (k == K_BACK || k == K_OK)) {
        /* V110DAILY: SHIFT BACK Undo, SHIFT OK Redo (os.h) */
        shift_on = false;
        keypad_mod_clear();
        return k == K_BACK ? K_UNDO : K_REDO;
    }
    ELOG(elog_key, k);           /* V101CRASH: an error from here on is another event */
    /* V200SNAP: how long this key waited, and for what (tlog.h): right after a step of our own it may have come at any
       point of it */
    bool behind = (int)(cg_ms() - step_end) < 5;
    uint32_t down = behind ? step_t0 : key_last_at;
    uint8_t by = behind ? step_by : TR_WAIT;
    if(k == K_SHIFT) { shift_took = cg_ms() - down; shift_by = by; }
    if(k == K_AC && shift_on) {
        ac_at = down;
        ac_by = by;
        os_power_off();
        return K_SHIFT;
    }
    /* V110AUDITGRAPH: SHIFT and a key it has no use for does nothing on the OS (measured in every app of the graph
       group, and HOME): the app gets a second SHIFT, as after OFF. CG100+ has them open what they open */
    if(os_message && k != K_SHIFT && k != K_ALPHA && shift_dead(k)) shift_on = false;      /* it closes the message */
    if(shift_on && !os_extras && shift_dead(k)) {
        shift_on = false;
        os_shift_unused = true;
        return K_SHIFT;
    }
    if((shift_on || (alpha_on && !alpha_lock_key)) && (os_hotkeys || (!os_extras && os_cur_app < 0 && !home_nest))
       && eq_types_something(k)) {
        k = shift_on ? K_SHIFT : K_ALPHA;
        shift_on = alpha_on = false;
        return k;
    }
    if(alpha_on && plain_key(k)) keypad_mod_clear();
    if(shift_on && !os_shift_arrows && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT)) keypad_mod_clear();     /* (EACT3: eActivity's page has a use for them) */
    if(k == K_EXP10 && shift_on) {
        /* KEYS1: SHIFT x10 (the camera printed over the key): the screen capture, from
           any screen, as on the OS (capture.c). The app gets a second SHIFT, as after OFF,
           and the capture is taken at its next key wait: the screen without SHIFT's
           indicator, as the OS's box shows it */
        shift_on = false;
        capt_due = true;
        return K_SHIFT;
    }
    k = keypad_clip_filter(k);          /* KEYS1: CLIP is on (calc.c) */
    if(k == K_SHIFT || k == K_ALPHA) mod_before = keypad_mod();
    alpha_lock_key = k == K_ALPHA && shift_on;
    alpha_on = k == K_ALPHA ? (alpha_lock_key || !alpha_on) : false;
    shift_on = k == K_SHIFT ? !shift_on : false;
    cg_clock_work();            /* CLK1: a key starts work: Fast raises the clock (lib/clock.c) */
    os_key_last = k;            /* V110SEARCH */
    keypad_mod_used(k != K_SHIFT && k != K_ALPHA);     /* V110AUDITUI */
    return k;
}

/* V202DIM (Sayer, 26 Dec: "im interacting with calc and its dimming"): a key held down is use of the calculator, also one that
   does not repeat: the wait hears of it once, as it goes down. For HELD_MS after the last press at most: a key that something
   leans on in a bag must not keep the calculator on */
#define HELD_MS 300000
static void held_counts(void)
{
#ifndef M2_HOST
    uint8_t now[12];
    uint32_t const t = cg_ms();
    if((int)(t - key_at) < 5000 || (int)(t - last) >= HELD_MS) return;     /* (the keys are read only once it is quiet: while typing it costs nothing) */
    keys_raw(now);
    for(int r = 0; r < 12; r++) if(now[r]) { key_at = t; return; }
#endif
}

int os_idle_next(void)
{
    held_counts();
    uint32_t now = cg_ms();
    int idle = (int)(now - key_at), dim = os_dim_ms(), off = os_off_ms(), left, calm = calm_left();
    if(!dimmed && dim > 0 && dim < off) left = dim - idle;
    else left = off - idle;
    if(since) {
        int s = idle_ms - (int)(now - last);
        if(s < calm) s = calm;
        if(s < left) left = s;
    }
    int b = batt_next();        /* BAT2: the battery's next reading */
    if(b >= 0 && b < calm) b = calm;
    if(b >= 0 && b < left) left = b;
    b = batlog_next();          /* BATLOG1: the log's next entry */
    if(b >= 0 && b < calm) b = calm;
    if(b >= 0 && b < left) left = b;
    if(save_at) {               /* V200SNAP: the save's next piece */
        int s = save_gap();
        if(s < calm) s = calm;
        if(s < left) left = s;
    }
#ifndef M2_HOST
    if(on_note && calm < left) left = calm;
    /* the power-off's picture: before SHIFT AC comes, so after SHIFT at once */
    if(off_prep_due()) { if(shift_on) left = 0; else if(calm < left) left = calm; }
    if((on_wait & 4) && !since && !save_at && !on_note) { on_log.v[3] = tlog_ms((int32_t)(now - on_at)); on_wait &= ~4; if(!on_wait) { on_wait = 1; on_log_end(); } }
#endif
    return left > 0 ? left : 0;
}

/* One thing at a time, and the waits look at the keys between two: the battery's reading, the log's entry, a piece of
   the pause save (SAVE1; settings too, V101FIX). The simulator's time stands still meanwhile: there all of the save */
void os_idle_step(void)
{
#ifndef M2_HOST
    cg_mark(CG_MARK_IDLE);      /* V110FIXES: a hang from here on is named at the next start (elog.c) */
#endif
#ifndef M2_HOST
    if(off_prep_due() && (shift_on || !calm_left())) {
        uint32_t t0 = cg_ms();
        while(off_prep_due() && (int)(cg_ms() - t0) < 6) off_prep_step();
        cg_mark(0);
        return;
    }
#endif
    step_t0 = cg_ms();
    step_by = TR_BATT;
    if(!calm_left()) {
        on_note_now();
        if(since && (int)(cg_ms() - last) >= idle_ms) { since = false; save_start(false); }
        if(batt_next() == 0) batt_step();       /* BAT2: (it may turn the calculator off: dead batteries) */
        batlog_step();          /* BATLOG1: every 5 minutes */
        if(save_at) {
#ifdef M2_HOST
            while(save_piece()) {}
#else
            step_by = TR_SAVE;
            if(!save_gap()) save_piece();
#endif
        }
    }
    step_end = cg_ms();
#ifndef M2_HOST
    cg_mark(0);
#endif
    held_counts();
    int idle = (int)(cg_ms() - key_at), dim = os_dim_ms(), off = os_off_ms();
    if(idle >= off) {
        /* V200BOOT: not while a computer talks to CG100+ over the cable: looked at again in a second */
        if(cg_remote_busy()) { key_at = cg_ms() - (uint32_t)(off - 1000); return; }
        power_off(true);
        return;
    }
    if(!dimmed && dim > 0 && dim < off && idle >= dim) {
        dimmed = true;
        dim_at = cg_ms();
        os_hw_dim(true);
        if(os_extras && m2_blink_live()) {     /* the cursor stays shown, whole */
            CARET(caret_key)();
            if(m2_blink.off) m2_blink_set(false);
        }
    }
}

/* the app to open at start instead of HOME (after an off), APP_COUNT + a subject (V200SUBJ), or -1 */
int os_resume_app(void)
{
    vars_init();
    int a = vars_resume;
    vars_resume = -1;
    return (a >= 0 && a < APP_COUNT + NSJ) || a == APP_COUNT + CAS_PLACE || a == APP_COUNT + NOTES_PLACE || a == OS_AT_EACT || a == OS_IN_EACT ? a : -1;
}

#ifndef M2_HOST
/* BAT1: the OS's own settings, from its RAM (OS 02.20; found from the Power
   Properties screen's code at 0x803A02E4): Auto Power Off is the u32 at
   0xFD8017BC in half-seconds (1200 = 10 min, 7200 = 60 min; the screen writes
   it), Backlight the u8 at 0x8C0B11BC in 30 s steps (1, 2, 6 = 30 s, 1 min,
   3 min; the OS's key loop dims at 60 half-seconds per step). Anything else:
   the OS's defaults (10 min, 30 s). */
static bool os_ram_ok(void)
{
    return !memcmp((void const *)0x80020020, "02.20.0000", 10);
}

bool os_casio_known(void) { return os_ram_ok(); }

int os_casio_dim_ms(void)
{
    int v = os_ram_ok() ? *(volatile uint8_t const *)0x8C0B11BC : 1;
    if(v > 6) v = 1;
    return v * 30000;           /* 0: the OS does not dim */
}

int os_casio_off_ms(void)
{
    uint32_t v = os_ram_ok() ? *(volatile uint32_t const *)0xFD8017BC : 1200;
    if(v < 1200 || v > 7200) v = 1200;
    return (int)v * 500;
}

void os_casio_set_dim_ms(int ms)
{
    /* the OS's setter (0x8029CD54) keeps 30 s x value within Auto Power Off */
    if(os_ram_ok()) *(volatile uint8_t *)0x8C0B11BC = (uint8_t)(ms / 30000);
}

void os_casio_set_off_ms(int ms)
{
    if(os_ram_ok()) *(volatile uint32_t *)0xFD8017BC = (uint32_t)(ms / 500);  /* as the OS's screen writes it */
}

void os_hw_dark(void)
{
    backlight_off();            /* duty 0, as the OS's own panel off starts (0x80074672) */
}

void os_hw_dim(bool dim)
{
    if(dim) backlight_dim();
    else backlight_on();
}

/* PWR1: the OS's PowerOff (lib/power.c). It comes back with the OS's backlight
   level on, as at start: CG100+'s own on top (main.c). No key was scanned while
   the OS had the calculator: keys_at_on() above says which are not new. */
void os_hw_off(void)
{
    /* V200CARET: AC that went down in one file call of the save and up before the next is still held for the OS: its off
       with the message waits for it to be let go, the screen on, until another key (cgemu) */
    void cg_os_keys_drop(void);     /* (lib/usbflash.c) */
    cg_os_keys_drop();
    cg_power_wake = os_hw_wake;
    bool ok = cg_power_off_with(os_power_off_message());
    cg_power_wake = NULL;
    if(ok) {
        if(backlight_init() && os_backlight > 0) backlight_set(os_backlight);
        return;
    }
    /* Any other OS: INP1/BAT1's off, a dark screen with the backlight off and
       the CPU asleep between key scans (not a real off: it still drains) */
    dclear(0x0000);
    dupdate();
    backlight_off();
    /* BAT1: ON only; a scan every OFF_TICK_MS, asleep in between (cg_idle
       also closes the cable link if no cable is in) */
    cg_tick_ms(OFF_TICK_MS);
    keys_update();
    while(1) {
        cg_idle();
        keys_update();
        if(key_pressed(K_ON)) break;
    }
    cg_tick_ms(OS_TICK_MS);
    if(os_hw_wake) os_hw_wake();
    backlight_on();
}
#endif

#if !defined(M2_HOST) && !OS_KEYS_WAIT
#undef key_wait
#undef key_wait_timeout
#undef key_wait_release

void os_keys_released(void) { if(!typed) held = true; }      /* (typed: a cell's first digit: its line opens with it) */

/* k as key_wait gave it: itself, or -2 for the repeat of a key held since
   before the release */
static int taken(int k)
{
    if(k < 0 || !held) return k;
    if(!key_pressed(k)) return -2;
    held = false;
    return k;
}

/* BAT1: a key wait that starts more than BUSY_MS after the last one ended
   follows a long step: the idle time starts again from now */
#define BUSY_MS 1000
static uint32_t wait_end;
static bool wait_start(void)    /* true: an off the app had taken the SHIFT of */
{
    stall_back();
    key_del_repeats = key_accel = os_extras;        /* KEYS1 (lib/keys.c) */
    type_repeats();
    os_wait_begin();
    work_bar_rest();
    uint32_t now = cg_ms();
    if((int)(now - wait_end) > BUSY_MS && !(os_extras && ran_out)) key_at = now;
    if(work_dim && !ran_out) { undim_count(); dimmed = false; os_hw_dim(false); }      /* the answer is there */
    work_dim = false;
    if((on_wait & 3) == 2) {    /* V200SNAP: the first key after ON has its answer */
        on_log.v[2] = tlog_ms((int32_t)(now - on_at));
        on_wait &= ~2;
        if(!on_wait) { on_wait = 1; on_log_end(); }
    }
    return watch_take();
}
/* out of the wait with k past the filter */
static int wait_leave(int k)
{
    by_now = TR_APP;
    wait_end = cg_ms();
    watch_on();
    return k;
}
static int wait_done(int k)
{
    wait_end = cg_ms();
    ran_out = k < 0;
    if(k < 0) caret_pause();
    if(k >= 0) m2_blink_key();          /* INP2: the cursor is shown again */
    if(k >= 0 && (on_wait & 1)) { on_log.v[1] = tlog_ms((int32_t)(key_last_at - on_at)); on_wait &= ~1; }
    watch_on();                 /* (no tick came while the wait slept: this key is not new to watch()) */
    by_now = TR_APP;
    off_ran = false;
    k = os_key_filter(k);
    if(!off_ran && !tap_n) busy_shift = shift_on;       /* (after an off keys_at_on() has said what is new) */
    return k;
}

/* V200CATBACK: one of our own steps between two looks at the keys: what is tapped in it is kept, as in the app's work */
static bool idle_step(void)
{
    watch_on();
    in_step = true;
    os_idle_step();
    return watch_take();
}

/* INP2: the cursor of any input line blinks here (math2d.h, m2_blink), 0.5 s
   off, 0.5 s on, as on the OS; with no cursor drawn since the last key
   (a list, a popup, a result) there is no timer at all */
#define BLINK_MS 500
#define LATE_MS 60          /* no key for so long: time to unpack a pack (up to 30 ms) before the next */
int os_key_wait(void)
{
    if(st_on) return st_key(-1);        /* V200SELFTEST */
    { int h = os_home_forced(); if(h < 0) h = work_back(); if(h >= 0) return h; }     /* V110DAILY, V200STOP */
    if(wait_start()) return wait_leave(K_SHIFT);
    uint32_t bt = cg_ms();
    while(1) {
        by_now = TR_WAIT;
        if(boot_key < 0) boot_key = early_key();
        if(boot_key >= 0) { int b = boot_key; boot_key = -1; if((b = wait_done(b)) != K_SWALLOWED) return b; }
        if(handed >= 0) { int h = wait_done(os_key_handed()); if(h != K_SWALLOWED) return h; }
        int next = os_idle_next(), t = next;
        int glide = caret_next();       /* V200CARET: a step of the cursor's way (caret.c); it blinks when it is there */
        if(glide >= 0) {
            int k = taken(key_wait_timeout(glide));
            if(k == -1) { caret_step(); bt = cg_ms(); }
            if(k < 0) continue;
            if((k = wait_done(k)) == K_SWALLOWED) { if(wait_start()) return wait_leave(K_SHIFT); continue; }
            return k;
        }
        bool blink = m2_blink_live() && !(dimmed && os_extras), soft = blink && m2_blink.text && caret_blink_style() != BLINK_CASIO;
        int gone = (int)(cg_ms() - bt), left = soft ? caret_blink_left(gone) : BLINK_MS - gone;
        if(left < 0) left = 0;
        if(blink && left < next) t = left;
        else blink = false;
        if(!late_quiet && t > LATE_MS) t = LATE_MS;
        int k = taken(key_wait_timeout(t));
        uint8_t down = 0;       /* V200DIM: a key that came this very moment is the wait's: "seen" here, a short tap was lost */
        if(k == -1 && !late_quiet) {                    /* (coldstr.h: the search's and the formulas' tables) */
            uint8_t now[12];
            keys_raw(now);
            for(int r = 0; r < 12; r++) down |= now[r];
            if(!down) {
                watch_on();
                by_now = TR_APP;
                late_step();
                if(watch_take()) return wait_leave(K_SHIFT);
                continue;
            }
        }
        if(k == -1 && blink && !down) {
            if(soft) { caret_blink((int)(cg_ms() - bt)); continue; }
            m2_blink_set(!m2_blink.off);
            bt = cg_ms();
            continue;
        }
        if(k == -1) {
            if((!down || os_idle_next() == 0) && idle_step()) return wait_leave(K_SHIFT);
            continue;
        }
        if(k == -2) continue;
        if((k = wait_done(k)) == K_SWALLOWED) { if(wait_start()) return wait_leave(K_SHIFT); continue; }    /* V110DAILY */
        return k;
    }
}

int os_key_wait_timeout(int ms)
{
    if(st_on) return st_key(ms);        /* V200SELFTEST */
    { int h = os_home_forced(); if(h < 0) h = work_back(); if(h >= 0) return h; }     /* V110DAILY, V200STOP */
    if(wait_start()) return wait_leave(K_SHIFT);
    uint32_t t0 = cg_ms();
    while(1) {
        by_now = TR_WAIT;
        if(boot_key < 0) boot_key = early_key();
        if(boot_key >= 0) { int b = boot_key; boot_key = -1; if((b = wait_done(b)) != K_SWALLOWED) return b; }
        if(handed >= 0) { int h = wait_done(os_key_handed()); if(h != K_SWALLOWED) return h; }
        int left = ms - (int)(cg_ms() - t0), next = os_idle_next();
        if(left < 0) left = 0;
        bool still = dimmed && os_extras && !os_wait_live;
        /* V200CARET: the cursor's glide here too, its blink only on the Cursor page */
        int glide = caret_next(), t = still || next < left ? next : left, gone = (int)(cg_ms() - t0);
        bool demo = !still && glide < 0 && caret_demo && m2_blink_live() && m2_blink.text, soft = demo && caret_blink_style() != BLINK_CASIO;
        int look = glide >= 0 ? glide : soft ? caret_blink_left(gone) : demo ? BLINK_MS - gone % BLINK_MS : t;
        int k = taken(key_wait_timeout(look < t ? look : t));
        if(k == -2) continue;
        if(k == -1 && glide >= 0) caret_step();
        else if(k == -1 && soft) caret_blink((int)(cg_ms() - t0));
        else if(k == -1 && demo && (gone = (int)(cg_ms() - t0) / BLINK_MS & 1) != m2_blink.off) m2_blink_set(gone);
        if(k == -1) {
            if(os_idle_next() == 0 && idle_step()) return wait_leave(K_SHIFT);
            if((int)(cg_ms() - t0) < ms || (dimmed && os_extras && !os_wait_live)) continue;
        }
        if((k = wait_done(k)) == K_SWALLOWED) { if(wait_start()) return wait_leave(K_SHIFT); continue; }    /* V110DAILY */
        return k;
    }
}

int os_key_wait_watch(int ms)
{
    os_wait_live = true;
    int k = os_key_wait_timeout(ms);
    os_wait_live = false;
    return k;
}

#ifndef M2_HOST
/* V200POWER: a script that waits for a key itself (py_run.c): Auto Power Off's time has come; the off, back at ON */
bool os_script_off_due(void)
{
    return (int)(cg_ms() - key_at) >= os_off_ms() && !cg_remote_busy();
}
/* ... and one that has run for as long as a pause: what changed before it is saved once, as in a pause */
bool os_script_save_due(void)
{
    return since && (int)(cg_ms() - last) >= idle_ms;
}
int os_script_save(void)
{
    os_save_now();
    return 0;
}
int os_script_off(void)
{
    by_now = TR_WAIT;
    power_off(true);
    (key_wait_release)();       /* (lib's: ON is not a key for the script) */
    os_keys_taken();
    wait_end = cg_ms();
    by_now = TR_APP;
    return 0;
}
#endif

/* KEYS1: the capture box's time (capture.c): the first key pressed in it is the next
   key the app gets, as the OS has it */
void os_capture_hold(int ms)
{
    if(st_on) { st_key(ms); return; }
    uint32_t t0 = cg_ms();
    int left;
    while((left = ms - (int)(cg_ms() - t0)) > 0) {
        int k = taken(key_wait_timeout(left));
        if(k >= 0 && boot_key < 0) boot_key = k;
    }
}
#elif defined(M2_HOST)
/* KEYS1: the simulator: a key next in the script ends it (the keys come at once there),
   a PAUSE= lets its time pass, the end of the script shows the box */
bool sim_boot_key_next(void);
void os_capture_hold(int ms)
{
    if(sim_boot_key_next()) return;
    key_wait_timeout(ms);
}
#else
void os_capture_hold(int ms) { key_wait_timeout(ms); }      /* (lib's waits: OS_KEYS_WAIT) */
#endif
