/* V200SELFTEST: System > Version > TOOLS > Self-test: the calculator presses CG100+'s own keys and compares the screens with checksums
   that the simulator made from the same source when CG100+ was built.

   strun.c (in the core) starts and ends it and holds back what a check must not touch; selftest.c (a part, CGTEST.CGP) has the
   checks, their files, the player and the pages. Each check is a start of CG100+ of its own:
   - Start saves what leaving CG100+ saves, puts a mark in RAM that a start leaves alone, and leaves with code 3: the loader starts CG100+
     again. The start that finds the mark runs one check as a new CG100+ would be, and leaves the same way, to the next.
   - From the mark's start on no file call reaches storage (cg_file_fake): files are in memory and gone with it. So nothing of
     the student's can change, whatever ends the check: AC, a crash, RESTART, an empty battery.
   - A check that finds the calculator in another state than it left it can't be: one fault names one check.
   A check never uses what differs from one calculator to the next (the clock, a random number, the time a step takes).
   ADD A CHECK: a row in st_checks (selftest.c), "@" in its keys where the screen is compared; tests/v200selftest.py. */
#ifndef SELFTEST_H
#define SELFTEST_H
#include <stdbool.h>
#include <stdint.h>

#define ST_LOG "CG100T.LOG"
#define ST_LOG_HEAD "CG100T.LOG 1\n"

enum { ST_NOT, ST_GOOD, ST_WRONG, ST_ERROR, ST_PART, ST_ENDED };      /* how a check went: not run; as expected; another screen; CG100+
                                                                       noted an error; a part isn't installed; it ended CG100+ */
typedef struct {
    uint8_t how, good, all, first;      /* screens as expected, compared; the first that was not (from 1) */
    uint32_t drawn;                     /* that one's checksum */
    uint16_t ms10;                      /* the time, 1/100 s */
    uint16_t before, after;             /* memory free, 256 bytes each */
    uint8_t errors, picture;            /* picture: there is one in My files */
} st_row_t;

enum { ST_IDLE, ST_GO, ST_RUNS, ST_DONE, ST_AC, ST_CABLE };
#define ST_MAX 150
#define ST_PICTURES 10                  /* My files\Selftest 1.png ... at most */
typedef struct {
    uint32_t magic, build;              /* build: whose mark it is */
    uint8_t state, bright, lang, pictures;
    uint16_t at, n;                     /* the check that runs or is next, how many */
    uint32_t when, began;               /* the clock */
    int16_t batt[2];                    /* its reading before and after */
    uint16_t colour[6];                 /* the page's while it runs: ground, ink, bar, bar's ink, done, faint */
    st_row_t row[ST_MAX];
    uint32_t sum;
} st_mark_t;

#ifdef M2_HOST
#define ST_WEAK __attribute__((weak))   /* (some tests' programs are built without these two files) */
#else
#define ST_WEAK
#endif
extern bool st_on ST_WEAK;              /* a check runs */
extern bool volatile st_ac;             /* AC was pressed: it stops at the next key */
extern bool st_due;                     /* one has ended: its result is to be shown */
extern st_mark_t *st_mark;              /* (NULL: neither) */

/* strun.c */
void st_boot(void);                     /* main.c, before anything reads a file */
void st_settings(void) ST_WEAK;                 /* the settings of a check: the same on every calculator */
bool st_can(void);                      /* there is RAM that a start leaves alone */
void st_leave(int state);               /* the mark as it is now, and out: CG100+ starts again. Does not return */
uint32_t st_free(void);                 /* bytes, with everything closed that can be */
/* ... and its files: a part leaves file calls to the core */
int st_log_read(char *log, int max);
bool st_log_write(char const *log, int size);
bool st_log_there(void);
int st_find_real(char const *pattern, void *out, int max);          /* on storage, during a check too, as the next */
bool st_picture_write(int number, void const *png, int size);
void st_pictures_drop(void);
/* selftest.c, the part */
int st_file(void const *call) ST_WEAK;          /* cg_file_fake while a check runs */
void st_begin(void);                    /* the check's files, the page while it runs */
int st_key(int ms) ST_WEAK;                     /* the key waits' next key (ms < 0: until there is one) */
bool st_page(void);                     /* System's page; true: HOME was pressed */
void st_show(void);                     /* after a run: its result, saved and shown */
#endif
