/* V200GIAC: the giac part's own side (giac_part.h): what it begins with, its start, and what giac's code and the C library ask of the
   system here, which is a table of CG100+'s functions and nothing else. GPL-3.0-or-later, like giac. */
#include "giac_part.h"
#include "giac_cg.h"
#include <gint/timer.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>

extern uint8_t giac_image_end[], giac_vars[], giac_vars_end[], giac_init[], giac_init_len[];      /* giac.ld */
extern void (*giac_ctors[])(void), (*giac_ctors_end[])(void);

_Static_assert((int)GIAC_OK == GIAC_CG_OK && (int)GIAC_SYNTAX == GIAC_CG_SYNTAX && (int)GIAC_MATH == GIAC_CG_MATH && (int)GIAC_MEMORY == GIAC_CG_MEMORY
    && (int)GIAC_BREAK == GIAC_CG_BREAK && (int)GIAC_LONG == GIAC_CG_LONG, "giac_part.h's codes are giac_cg.h's");

static giac_host_t const *host;

static int start(giac_host_t const *h)
{
    if(h->size < sizeof *h) return 0;
    host = h;
    for(void (**f)(void) = giac_ctors; f < giac_ctors_end; f++) (*f)();
    return giac_cg_init();
}

static int eval(char const *in, char *out, int size, unsigned flags, unsigned limit_ms, int digits)
{
    if(digits) giac_cg_digits(digits);
    giac_cg_limit_ms(limit_ms);
    int r = giac_cg_eval(in, out, size, flags);
    giac_cg_limit_ms(0);
    return r;
}

/* giac looks at AC every 100 ms itself: a tap between two looks would be lost (V200STOP). Its own break flags (giac_cg_os.c) */
extern volatile char ctrl_c, interrupted;
static void halt(void) { ctrl_c = interrupted = 1; }

__attribute__((section(".giac_head"), used)) giac_part_t const giac_part = {
    sizeof(giac_part_t), giac_image_end, giac_vars, giac_vars_end, giac_init, (uint32_t)(uintptr_t)giac_init_len, start, eval, halt
};

/*--- memory -------------------------------------------------------------------------------------------------*/
void *malloc(size_t n) { return host->alloc(n ? n : 1); }
void *calloc(size_t n, size_t size)
{
    if(size && n > 0x7fffffffu / size) host->fail();
    void *p = malloc(n * size);
    return memset(p, 0, n * size);
}
void *realloc(void *p, size_t n)
{
    if(!p) return malloc(n);
    if(!n) { host->release(p); return NULL; }
    return host->resize(p, n);
}
void free(void *p) { if(p) host->release(p); }

/*--- time (giac_cg_os.c is written for gint's timers and lib/cg.h) ------------------------------------------*/
uint32_t cg_ms(void) { return host->ms(); }
void cg_sleep_ms(int ms) { host->sleep(ms); }

/* giac has one timer, its look at AC and the time limit every 100 ms */
static gint_call_t tick_call;
static int tick_ms;
static void tick(void) { gint_call(tick_call); }
int timer_configure(int timer, uint64_t us, gint_call_t call)
{
    (void)timer;
    if(tick_ms) return -1;
    tick_call = call;
    tick_ms = (int)(us / 1000);
    return 0;
}
void timer_start(int id) { (void)id; host->tick(tick, tick_ms); }
void timer_pause(int id) { (void)id; host->tick(NULL, 0); }
void timer_stop(int id) { (void)id; host->tick(NULL, 0); tick_ms = 0; }

/*--- the C library's system: no files, no console, no way out but one ---------------------------------------*/
__attribute__((noreturn)) void abort(void) { host->fail(); }
__attribute__((noreturn)) void exit(int code) { (void)code; host->fail(); }
__attribute__((noreturn)) void _Exit(int code) { (void)code; host->fail(); }
__attribute__((noreturn)) void _exit(int code) { (void)code; host->fail(); }
__attribute__((noreturn)) void __assert_fail(char const *e, char const *file, int line, char const *fn)
{
    (void)e; (void)file; (void)line; (void)fn;
    host->fail();
}
ssize_t write(int fd, void const *buf, size_t n) { (void)fd; (void)buf; return (ssize_t)n; }
ssize_t read(int fd, void *buf, size_t n) { (void)fd; (void)buf; (void)n; return 0; }
off_t lseek(int fd, off_t at, int whence) { (void)fd; (void)at; (void)whence; errno = EBADF; return -1; }
int open(char const *path, int flags, ...) { (void)path; (void)flags; errno = ENOENT; return -1; }
int close(int fd) { (void)fd; return 0; }
int unlink(char const *path) { (void)path; errno = ENOENT; return -1; }
