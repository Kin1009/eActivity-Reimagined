/* V200SELFTEST: what the self-test needs in the core (selftest.h) */
#include "os.h"
#include "selftest.h"
#include "settings.h"
#include "subject.h"
#include "onboard.h"
#include "parts.h"
#include "country.h"
#include "lang.h"
#include "batlog.h"
#include "elog.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool st_on, st_due;
bool volatile st_ac;
st_mark_t *st_mark;

/* The settings of a new CG100+, but nothing that moves or fades by the clock, and what the calculator is set to left out */
void st_settings(void)
{
    settings_fresh = false;             /* (lang_start and country_start take the calculator's for a new CG100+) */
    set_v[SI_LANG] = 2 + LANG_EN;
    set_v[SI_REGION] = 2 + CTRY_UK;
    set_v[SI_WELCOME] = ONB_VERSION;
    set_v[SI_HOMEQ] = 1;
    subject_carry(0);
    set_v[SI_SUBJ + SJ_GCSE] = SUBJ_ON(0);
}

/* The self-test's own files. A part leaves file calls to the core (tests/latetest.py): only what it hands over from the heap goes in */
int st_log_read(char *log, int max) { return file_read(ST_LOG, log, max); }
bool st_log_write(char const *log, int size) { return file_write_exact(ST_LOG, log, size) >= 0; }
bool st_log_there(void) { return file_size(ST_LOG) > 0; }
/* during a check, past the answers from RAM: */
int st_find_real(char const *pattern, void *out, int max)
{
    int (*was)(cg_file_call_t const *) = cg_file_fake;
    cg_file_fake = NULL;
    int n = file_find(pattern, out, max);
    cg_file_fake = was;
    return n;
}

#ifndef M2_HOST
static void picture_name(char *t, int size, int number) { snprintf(t, (size_t)size, "My files\\Selftest %d.png", number); }
void st_pictures_drop(void)
{
    char name[32];
    for(int i = 1; i <= ST_PICTURES; i++) {
        picture_name(name, sizeof name, i);
        if(file_size(name) >= 0) file_delete(name);
    }
}
bool st_picture_write(int number, void const *png, int size)
{
    int (*was)(cg_file_call_t const *) = cg_file_fake;
    char name[32];
    picture_name(name, sizeof name, number);
    cg_file_fake = NULL;                /* the one file a check really writes */
    file_mkdir("My files");
    bool ok = file_write_exact(name, png, size) >= 0;
    if(!ok) file_delete(name);
    cg_file_fake = was;
    return ok;
}

#include "backlight.h"
#include "memroom.h"
#include <gint/hardware.h>

/* The end of keepscr.c's RAM, 4 KB: past what stall.c puts there, and an off (which fills all of it) does not come in a run. Through
   P2, as there: what is written is in the RAM at once */
#define MARK ((st_mark_t *)0xAC7FD000u)
#define MAGIC 0x43475354u               /* "CGST" */
#define SOON_S 60                       /* the loader starts CG100+ again in about a second */
_Static_assert(sizeof(st_mark_t) <= 4096, "the mark's room");
extern char const cg_build_id[];

static uint32_t words(st_mark_t const *m)
{
    uint32_t s = 0;
    uint32_t const *p = (uint32_t const *)m;
    for(unsigned i = 0; i < offsetof(st_mark_t, sum) / 4; i++) s = (s << 5 | s >> 27) ^ p[i];
    return s;
}
static uint32_t build_sum(void)
{
    uint32_t s = 0;
    for(char const *p = cg_build_id; *p; p++) s = s * 31 + (uint8_t)*p;
    return s;
}
static void put_mark(void)
{
    st_mark->magic = MAGIC;
    st_mark->build = build_sum();
    st_mark->when = os_rtc_s();
    st_mark->sum = words(st_mark);
    MARK->magic = 0;
    for(unsigned i = 1; i < sizeof *st_mark / 4; i++) ((uint32_t volatile *)MARK)[i] = ((uint32_t *)st_mark)[i];
    MARK->magic = MAGIC;
}

bool st_can(void) { return elog_ram(); }

void st_leave(int state)
{
    if(st_on && state == ST_GO) {       /* AC just now: the next start would not hear of it */
        uint8_t rows[12];
        keys_raw(rows);
        if(st_ac || key_in(rows, K_AC)) state = ST_AC;
    }
    st_mark->state = (uint8_t)state;
    put_mark();
    exit(3);                            /* (as lib/remote.c: the loader starts it again) */
}

/* the tick's interrupt, in place of keywait.c's: a short tap of AC in the middle of a check's work counts, and ends the work */
static void tick(void)
{
    uint8_t rows[12];
    keys_raw(rows);
    if(!key_in(rows, K_AC)) return;
    st_ac = true;
    if(work_on) work_halt = WORK_BREAK;
}

void st_boot(void)
{
    if(!elog_ram() || MARK->magic != MAGIC) return;
    if(!(st_mark = malloc(sizeof *st_mark))) return;
    memcpy(st_mark, MARK, sizeof *st_mark);
    MARK->magic = 0;                    /* once */
    int late = (int)(os_rtc_s() - st_mark->when);
    if(st_mark->sum != words(st_mark) || st_mark->build != build_sum()) { free(st_mark); st_mark = NULL; return; }
    if(st_mark->state == ST_GO && late > -600 && late < SOON_S && PART_OPEN(test) == PART_OK) {
        st_mark->state = ST_RUNS;       /* found so at another start: this one ended before its time */
        put_mark();
        extern late_t const late_test;
        part_uses(&late_test, 1);       /* it answers the file calls: open to the end */
        st_on = true;
        st_ac = key_in(cg_start_keys, K_AC);    /* held while CG100+ started: cg_init() has waited for its release */
        cg_keys_off = true;
        cg_tick_hook = tick;
        cg_file_fake = (int (*)(cg_file_call_t const *))st_file;
        busy_quiet = true;              /* and no OS hourglass over the page: main.c's busy_start comes later */
        busy_start();
        settings_default_anim = settings_default_start = 0;
        if(backlight_init() && st_mark->bright > 0) backlight_set(st_mark->bright);
        st_begin();
        return;
    }
    if(st_mark->state == ST_RUNS && st_mark->at < ST_MAX) st_mark->row[st_mark->at].how = ST_ENDED;
    st_due = true;
}

uint32_t st_free(void)
{
    mem_area_t a;
    uint32_t n = 0;
    while(parts_close_one()) ;
    for(int i = 0; mem_area(i, &a); i++) n += a.free;
    return n;
}
#else
bool st_can(void) { return true; }
uint32_t st_free(void) { return 0; }
void st_boot(void) {}
#endif
