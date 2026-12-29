/* eActivity as an add-in of its own (EACT.g3a). CG100+ ends with this add-in's place in the loader's list
   (home.c home_eact), the loader starts it, and starts CG100+ again when it ends. The settings, the theme
   and the variables are CG100+'s own files: read at the start here, written before the end. */
#include "os.h"
#include "vars.h"
#include "backlight.h"
#include "settings.h"
#include "batt.h"
#include "usblink.h"
#include "elog.h"
#include "homesearch.h"
#include "mytheme.h"
#include "country.h"
#include "memroom.h"
#include "stall.h"
#include "parts.h"

bool os_full_screen;
int os_backlight;

int assets_unpack(void);
int assets_unpack_rest(void);
void rawpack_init(void);
bool ea_run(void);              /* eact.c */

/* HOME's (home.c is not in this add-in): usblink.c reads the add-ins again after USB Flash */
void home_addins_load(void) { }
int home_place(void) { return 0; }       /* (keywait.c: HOME's lit tile over a long off) */
/* ... and HOME's search and New Theme's preview, which only HOME and System open */
int home_open_app(int a) { (void)a; return 0; }
void home_preview(void) { }
/* ... and the Self-test, which System opens and which starts CG100+ again (selftest.h): never on in here */
#include "selftest.h"
#include "coldstr.h"
static int32_t test_done = 1;
late_t const late_test = { .done = &test_done };
/* ... and Python 1.29, whose memory parts.c would give back */
static int32_t py_done;
late_t const late_pyplus = { .done = &py_done };
int st_key(int ms) { (void)ms; return K_AC; }
bool st_page(void) { return false; }

int main(void)
{
    cg_remote = false;
    if(!cg_init())
        return 1;
    mem_start();                /* a malloc that would fail closes idle parts (memroom.c) */
    cg_tick_ms(OS_TICK_MS);
    elog_start();
    stall_start();
    calc_load_settings();
    lang_start(settings_fresh);
    country_start(settings_fresh);  /* CATALOG in the country's order */
    settings_power_apply();
    assets_unpack();
    rawpack_init();
    assets_unpack_rest();       /* the apps' pictures: no HOME to wait for */
    if(backlight_init() && os_backlight > 0) backlight_set(os_backlight);
    batt_start();
    link_watch(true);           /* the cable as it is now (usblink.c) */
    os_resume_app();            /* (reads the variables; what it says is for CG100+) */
    os_cur_app = OS_IN_EACT;    /* turned off here and started again: CG100+ comes back here */
    /* EACT is a separate add-in: CGOS owns its password lock, not this app. */
    elog_app("eActivity");
    ea_run();
    elog_app(NULL);
    os_cur_app = -1;
    vars_app_leave();
    vars_resume = OS_AT_EACT;   /* HOME comes back with eActivity's cell lit */
    (key_wait_release)();
    settings_flush();
    vars_save_log();
    elog_flush();
    backlight_restore();
    cg_quit();
    return 0;
}
