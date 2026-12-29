/* CG100+: a clone of the fx-CG100's OS as an add-in, started by the loader when you
   press TOOLS on the real HOME screen. Its "Add-ins" app returns 2, which
   tells the loader to show the add-in list (with "Casio OS" to leave). */
#include "os.h"
#include "apps.h"
#include "vars.h"
#include "backlight.h"
#include "theme.h"
#include "settings.h"
#include "country.h"
#include "batt.h"
#include "oshook.h"
#include "memory.h"
#include "onboard.h"
#include "elog.h"
#include "parts.h"
#include "usblink.h"
#include "memroom.h"
#include "stall.h"
#include "subject.h"
#include "lock.h"
#include "selftest.h"

bool os_full_screen;
int os_backlight;

int assets_unpack(void);

extern int os_resume_keep;      /* keywait.c */

int main(void)
{
    /* LOCK: the cable's link opens only once the password is in (below), and never on a safe
       start (DEL held, as cg_init reads it); nor does SHIFT 7 3 AC end CG100+ before that */
    bool safe = (((volatile uint16_t *)0xa44b0000)[2] & 0x0008) != 0;
    cg_remote = false;
    cg_kill_chord(false);
    if(!cg_init())
        return 1;
    mem_start();              /* V200REAL: a malloc that would fail closes idle parts (memroom.c) */
    cg_tick_ms(OS_TICK_MS);   /* BAT1: 62.5 wake-ups a second instead of 250 (os.h) */
    int rc = 0;
    st_boot();                /* V200SELFTEST: a check of the self-test: from here on nothing reaches storage */
    elog_start();             /* V101CRASH: a crash's record, left in RAM, into CG100P.LOG before anything else runs */
    stall_start();            /* V200REAL: a freeze is recorded, and AC gets out of it (stall.c) */
    calc_load_settings();
    if(st_on) st_settings();
    else os_power_on_black();      /* BOOT3: started at power-on: black over the OS's white at once */
    lang_start(settings_fresh);     /* V200LANG: System > Language, before the first text */
    country_start(settings_fresh);  /* V200COUNTRY: System > Country, before HOME */
    busy_quiet = true;        /* V110POLISH: (the start's own files) */
    busy_start();
    if(!st_on) settings_files_check();   /* BOOT1, V1PWR: the loader's start flag and the OS hook's file agree with the settings: looked
                                 at in the first quiet second (V200SNAP) */
    settings_power_apply();   /* CLK1: Power Mode (Normal: the OS's clock, never touched) */
    assets_unpack();          /* big images, LZ-packed in packed_assets.c */
    if(!st_on && backlight_init() && os_backlight > 0) backlight_set(os_backlight);
    if(!st_on) batt_start();             /* BAT2: the battery level, before the first screen (batt.c) */
    home_addins_load();         /* HOME's add-in cells, in the loader's order (home.c) */
    vars_save_if_dirty();       /* shared variables: loaded here at start */
    link_watch(true);           /* the cable as it is now: one put in later is asked about on HOME, also when an app opens first */
    int resume = os_resume_app();   /* INP1: turned off (SHIFT+AC) in an app: open it again */
    if(resume >= 0 && resume < APP_COUNT && !apps[resume].run) resume = -1;
    os_resume_keep = resume;
    lock_start_t lock = lock_start();       /* LOCK: the password, before anything can be used (lockui.c) */
    os_resume_keep = -1;
    cg_kill_chord(true);
    if(lock != LOCK_IN) goto leave;         /* Exam Mode at power-on: Casio's HOME */
    lock_link = !safe;
    if(lock_link) cg_remote_start();
    onb_first_start();              /* V1ONB: the welcome tour, the first time this CG100+ starts (onboard.c) */
    if(st_due) assets_unpack_rest(); /* (its message boxes come before HOME) */
    if(st_due) st_show();           /* V200SELFTEST: how it went */
    if(resume < 0 && !st_on) theme_splash();  /* FEMBOY: its line on HOME's status bar until a key (theme.c) */
    busy_quiet = st_on;
    if(resume >= 0) assets_unpack_rest();   /* V110CONIC: the app opens without HOME */
    if(resume >= APP_COUNT && resume < OS_AT_EACT) {   /* V200SUBJ: off in a subject: it again, over HOME */
        home_resume_subject(resume - APP_COUNT);
        resume = -1;
    }
    while(1) {
        /* PERF2: no save here: HOME is on the screen at once, and what the app left is written by
           the pause save (keywait.c: 1.5 s with no key, on HOME or in the next app), or below
           when CG100+ is left. (Saving here wrote the whole file before HOME was drawn.) */
        link_full_back();               /* V200CASIOLINK */
        int app = resume >= 0 ? resume : home_run();
        if(resume >= 0) { home_select(resume); resume = -1; }
        /* EACT2: back from eActivity (HOME), or turned off in it (open it again) */
        if(app == OS_IN_EACT) app = home_eact();
        if(app == OS_AT_EACT || app == -1) continue;
        if(app == HOME_EXIT)
            break;                  /* back to the loader's add-in list */
        if(app >= HOME_ADDIN) {
            rc = 0x40 + (app - HOME_ADDIN);   /* the loader starts it, then CG100+ again */
            if(home_is_eact(app)) lock_pass();      /* LOCK: eActivity does not ask again; other add-ins get no pass */
            break;
        }
        os_cur_app = app;
        home_opened(app);               /* V110DAILY: HOME's Recent */
        elog_app(app_names[app]);       /* V101CRASH: for the error log's records */
        memory_app_opened(app);         /* V1APPS2: Main Memory's groups for the app */
        parts_look_again();             /* V200CORE */
        os_next_t next = apps[app].run();
        os_cur_app = -1;
        os_home_clear();        /* V110DAILY: HOME has come back to HOME */
        elog_app(NULL);
        os_last_app = app;
        vars_app_leave();       /* SAVE1: the app's state record (written at the top of the loop) */
        if(next == GO_QUIT)
            break;
    }
leave:
    /* V101FIX: every key up before CG100+ ends: the EXE of "Exit CG100+?" still down reached the loader's
       add-in list, which started CG100+ again (cgemu: the exit right after the welcome tour; os.h's
       key_wait_release() only marks the key, lib's waits) */
    (key_wait_release)();
    busy_quiet = true;
    pt_settled();             /* V200BOOT: from here Casio's own screen may change its times */
    settings_flush();         /* V101FIX: a setting changed since the last pause (settings.c) */
    vars_save_log();          /* SAVE1: System's GO_QUIT and the exit popup leave here; BATLOG1: and the
                                 battery log, if the file does not have all of it (RAM is lost now) */
    elog_flush();             /* V101CRASH: errors since the last pause */
    backlight_restore();      /* the OS's own level again */
    cg_quit();
    return rc;
}
