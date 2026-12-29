/* CG100+ (V110PYTHON): the Python app's scripts (python.h): the interpreter (cgos/mpy) runs on a stack of its own, so
   that input() can wait for its line in the Shell, HOME can leave it waiting there and a script never meets the end of
   CG100+'s stack; and the drawing screen of casioplot, 384 x 192 under the status bar.
   Measured on OS 02.20 (tests/v101python_ref): the busy circle while a script runs; AC stops it; the drawing stays on
   the screen when the script ends, until BACK or AC; an error, or input(), brings the Shell back. */
#include "python.h"
#include "osfont.h"
#include "cudb.h"
#include "parts.h"
#include "elog.h"
#include <stdlib.h>
#include <string.h>
#include "../mpy129/mpy129.h"

#include "batlog.h"                     /* os_rtc_s(), os_dimmed() */
#ifdef M2_HOST
#include <ucontext.h>
int sim_key_running(void);              /* sim.c: the next key of the script of keys (none left: the picture) */
#else
#include <gint/kmalloc.h>
#endif

#define DRAW_W 384
#define DRAW_H 192

bool py_waiting, py_drawn;
static uint16_t *canvas;

//--- the scripts' own stack -----------------------------------------------------------------

#ifdef M2_HOST
#define STACK (1024 * 1024)
static ucontext_t c_app, c_py;
static char *stack;
static void to_script(void) { swapcontext(&c_app, &c_py); }
static void to_app(void) { swapcontext(&c_py, &c_app); }
#else
#define STACK MPY_STACK
static char *stack;
static void *sp_app, *sp_py;
/* r8-r14 and pr on the stack that is left, its sp in *from, and on with the other's (cgos/mpy/switch.S) */
void mpy_switch(void **from, void *to);
static void to_script(void) { mpy_switch(&sp_app, sp_py); }
static void to_app(void) { mpy_switch(&sp_py, sp_app); }
#endif

/* what the script asks of the app's side: a file (the OS's calls stay on CG100+'s own stack) or a line */
static enum { W_DONE, W_FILE, W_INPUT, W_CALL } want;
static int (*w_call)(void);
static char const *w_line, *w_name;
static char *w_file;
static int w_n;
static char const *w_answer;

/* PY129: the + has MicroPython 1.29; without it the app is Casio's, 1.9.4. Fixed while an interpreter lives */
static bool plus;
/* V200CORE: the interpreters are a part (parts.h), and neither is opened to hear that it doesn't run. One that does may be closed
   meanwhile, when another part needs the memory: what it has on the heap is good again when it is back at its addresses */
static bool on;
static bool live(void) { return on; }
bool py_part(void (*behind)(void)) { return os_extras ? PART_READY(pyplus, behind) : PART_READY(python, behind); }
static bool on_part;
static bool start(void)
{
    /* (1 MB for the scripts, the interpreter, and what the app itself needs: py_start made other parts that are only open go) */
    on_part = (plus ? PART_OPEN(pyplus) : PART_OPEN(python)) == PART_OK;
    on = on_part && (plus ? mpy129_start() : mpy_start());
    return on;
}
static void stop(void) { if(live()) { if(plus) mpy129_stop(); else mpy_stop(); } on = false; }

static void script(void)
{
    while(1) {
        if(plus) mpy129_line(w_line);
        else mpy_line(w_line);
        want = W_DONE;
        to_app();
    }
}

static bool stack_make(void)
{
    if(stack) return true;
#ifdef M2_HOST
    stack = malloc(STACK);
    if(!stack) return false;
    getcontext(&c_py);
    c_py.uc_stack.ss_sp = stack;
    c_py.uc_stack.ss_size = STACK;
    c_py.uc_link = NULL;
    makecontext(&c_py, script, 0);
#else
    /* (the OS's stack memory: always mapped, as an interrupt needs) */
    stack = kmalloc(STACK, kmalloc_get_arena("_ostk") ? "_ostk" : NULL);
    if(!stack) return false;
    uint32_t *sp = (uint32_t *)((uint32_t)(stack + STACK) & ~7u);
    *--sp = (uint32_t)script;                       /* pr */
    for(int i = 0; i < 7; i++) *--sp = 0;           /* r14 .. r8 */
    sp_py = sp;
#endif
    return true;
}

bool py_live(void) { return live(); }

/* V210PARTERR: HOME leaves the interpreter as it is, with its megabyte, until another app opens; a form opened from HOME's search is none, and
   Further Maths found no memory. What it holds is the core's to free: its part may be closed. The Shell keeps its lines and starts anew at the
   next one (python.c, shell_line). Not a script that waits at input() */
char *mpy129_heap;
uint8_t *mpy129_pystack;
int mpy129_heap_n;
unsigned py_held(void) { return on && plus && mpy129_heap && !py_waiting && os_cur_app != 12 ? (unsigned)mpy129_heap_n + (canvas ? DRAW_W * DRAW_H * 2 : 0) : 0; }
bool py_give(void)
{
    if(!py_held()) return false;
    free(mpy129_heap);
    free(mpy129_pystack);
    mpy129_heap = NULL;
    mpy129_pystack = NULL;
    free(canvas);           /* MEMKEEP: a drawing's 150 KB went on being held */
    canvas = NULL;
    on = py_drawn = false;
#ifndef M2_HOST
    if(stack) kfree(stack);
    stack = NULL;
#endif
    PART_FORGET(pyplus);
    return true;
}

/* V200REAL: a script that can't start says in CG100P.LOG which piece of memory it was, and how large (elog.h adds what there is) */
static bool refused(char const *what)
{
    ELOG(elog_error, what);
    py_stop();
    return false;
}

bool py_start(void)
{
    py_stop();
    mpy_pystack = os_extras ? 8192 : 4096;      /* (CG100+: a recursion twice as deep) */
    plus = os_extras;
    /* (the stack after the room is made, not before: 48 KB were refused with 1.5 MB in parts that were only open) */
    parts_make_room(1350 * 1024);
    if(!stack_make()) return refused("Python: no memory for the script's stack, 48 KB");
    if(!start()) return refused(on_part ? "Python: no memory for the script, 64 KB or more" : "Python: its part would not open");
    return true;
}

void py_stop(void)
{
    stop();
    /* (a script left waiting is dropped with its stack) */
#ifdef M2_HOST
    free(stack);
#else
    if(stack) kfree(stack);
#endif
    stack = NULL;
    PART_FORGET(python);
    PART_FORGET(pyplus);
    free(canvas);
    canvas = NULL;
    py_waiting = py_drawn = false;
}

/* the steps left until the interpreter looks at AC (mpy129/port.c); here, since the tick's interrupt sets it (keywait.c) */
int volatile mpy129_ticks;

static uint32_t busy_at;
static int turn;
static bool stopped;
#ifdef M2_HOST
static int held = -1, polls;            /* a key pressed while the script runs, for getkey() */
#endif

static int go(void)
{
    busy_at = cg_ms();
    stopped = false;
#ifndef M2_HOST
    os_script_on(true);
#endif
    while(1) {
        to_script();
        if(want == W_CALL) w_n = w_call();
        else if(want == W_FILE) {
            char p[FX_PATH + 1];
            w_file = !plus ? py_file_text(w_name, &w_n) : py_fs_path(w_name, p) ? py_file_text(p, &w_n) : NULL;
        }
        else break;
    }
#ifdef M2_HOST
    held = -1;
    polls = 0;
#endif
    py_waiting = want == W_INPUT;
    if(py_waiting || !mpy_ok) py_drawn = false;
#ifndef M2_HOST
    os_script_on(false);
    os_keys_taken();                    /* what was pressed meanwhile was the script's */
#endif
    return py_waiting ? PY_INPUT : PY_DONE;
}

int py_run_line(char const *line)
{
    w_line = line;
    return go();
}
int py_answer(char const *s)
{
    w_answer = s;
    return go();
}

bool py_syntax_ok(char const *s, int n)
{
    bool was = live();
    if(!was) plus = os_extras;
    if(!was && !start()) return true;
    bool ok = plus ? mpy129_syntax_ok(s, n) : mpy_syntax_ok(s, n);
    if(!was) stop();
    return ok;
}

//--- what the interpreter asks for (mpy.h) ---------------------------------------------------

static bool did_draw;           /* since the last look at the keys (mpy_draw_key) */
void mpy_app_out(char const *s, unsigned n, bool error) { did_draw = true; py_shell_out(s, (int)n, error); }

int mpy_app_input(char *out, int max)
{
    want = W_INPUT;
    to_app();
    if(!w_answer) return -1;
    int n = (int)strlen(w_answer);
    if(n > max) n = max;
    memcpy(out, w_answer, n);
    return n;
}

char *mpy_app_file(char const *name, int *n)
{
    char const *rom = py_rom_file(name, n);
    if(rom) {
        char *t = malloc(*n + 1);
        if(t) memcpy(t, rom, *n + 1);
        return t;
    }
    w_name = name;
    want = W_FILE;
    to_app();
    *n = w_n;
    return w_file;
}
int py_app_call(int (*f)(void))
{
    w_call = f;
    want = W_CALL;
    to_app();
    return w_n;
}
bool mpy_app_dir(char const *name)
{
    int n;
    return !strcmp(name, "matplotlib") && py_rom_file("matplotlib\\pyplot.py", &n);
}

/* the busy circle, a turn on (busy.c) */
void py_busy(void) { busy_draw(turn++); }

/* PY129: time. (The simulator's clock stands still while a script runs: a pause and every look at the keys move it) */
#ifdef M2_HOST
static uint32_t slept;
uint32_t mpy_app_ms(void) { return cg_ms() + slept; }
void mpy_app_sleep(int ms) { slept += ms; }
#else
uint32_t mpy_app_ms(void) { return cg_ms(); }
/* V200POWER: when the script last waited by itself: a pause, or a look at the keys */
static uint32_t waited_at;
void mpy_app_sleep(int ms) { waited_at = cg_ms(); cg_nap(ms, 10); }      /* (a key ends it early: the caller looks at AC and goes on) */
#endif
uint32_t mpy_app_clock(void) { return os_rtc_s(); }

bool py_ac(void)
{
#ifndef M2_HOST
    if(os_script_ac() || os_off_asked()) stopped = true;
#endif
    return stopped;
}

/* AC, looked for every few milliseconds */
bool mpy_app_ac(void)
{
    uint32_t now = cg_ms();
#ifdef M2_HOST
    /* (the simulator's keys are a list: the next one comes a while into a script that goes on, as after a wait) */
    if(plus) slept++;
    if(++polls > 3000) {
        polls = 0;
        py_busy();
        held = sim_key_running();
    }
    if(held == K_AC) { held = -1; stopped = true; }
#else
    static uint32_t last;
    if(now - last >= 10) {
        last = now;
        keys_update();
        if(os_script_ac() || os_off_asked()) stopped = true;
        /* V200POWER: a script that only waits for someone: Auto Power Off as on any screen; it goes on at ON */
        if(plus && !stopped && now - waited_at < 1000 && os_script_off_due()) { py_app_call(os_script_off); waited_at = busy_at = cg_ms(); }
        else if(plus && !stopped && os_script_save_due()) { py_app_call(os_script_save); busy_at = cg_ms(); }
    }
#endif
    if((int)(now - busy_at) >= 200 && !(plus && os_dimmed())) {     /* V200POWER: nothing turns on a dimmed screen */
        busy_at = now;
        py_busy();
        cg_update_rect(FR_X + at_right(354), FR_Y, FR_X + at_right(383), FR_Y + 22);
    }
    if(!stopped) return false;
    stopped = false;
    return true;
}

//--- the drawing screen ---------------------------------------------------------------------

static bool canvas_get(void)
{
    if(canvas) return true;
    canvas = malloc(DRAW_W * DRAW_H * 2);
    if(canvas) mpy_draw_clear();
    return canvas != NULL;
}
void mpy_draw_clear(void)
{
    if(canvas) memset(canvas, 0xff, DRAW_W * DRAW_H * 2);
}
void mpy_draw_pixel(int x, int y, uint16_t c)
{
    did_draw = true;
    if((unsigned)x < DRAW_W && (unsigned)y < DRAW_H && canvas_get()) canvas[DRAW_W * y + x] = c;
}
int mpy_draw_get(int x, int y)
{
    if((unsigned)x >= DRAW_W || (unsigned)y >= DRAW_H) return -1;
    return canvas ? canvas[DRAW_W * y + x] : 0xffff;
}

/* The text is drawn by the screen's own function, on the canvas in the screen's place */
void mpy_draw_text(int x, int y, char const *s, uint16_t c, int size)
{
    if(x < 0 || y < 0 || x >= DRAW_W || y >= DRAW_H || !canvas_get()) return;       /* (measured: nothing) */
    osfont_t f = size == 0 ? OSF_SMALL : size == 1 ? OSF_MENU : OSF_MATH;
    int h = os_text_height(f), y1 = y + h > DRAW_H ? DRAW_H : y + h;
    size_t n = (size_t)DWIDTH * h * 2;
    uint16_t *keep = malloc(n), *at = gint_vram;
    if(!keep) return;
    memcpy(keep, at, n);
    for(int r = y; r < y1; r++) memcpy(at + DWIDTH * (r - y), canvas + DRAW_W * r, DRAW_W * 2);
    for(int left = (int)strlen(s), len; *s && x < DRAW_W; s += len, left -= len) {
        char one[4] = { *s >= ' ' && *s <= '~' ? *s : ' ' };    /* (measured: a space for any other) */
        int k = 1;
        len = 1;
        if(os_extras && left > 1 && (uint8_t)s[1] >= 0x80 && f != OSF_SMALL && *s >= ' ') len = cudb_next(s, left, one, &k);
        else if(os_extras && (uint8_t)*s >= 0x80) {
            len = cudb_next(s, left, one, &k);
            /* (V200CHARS: Casio's small letters have accents, no other sign) */
            if(f == OSF_SMALL && !(k == 2 && ((uint8_t)*one == 0xe5 || (uint8_t)*one == 0xe6) && (uint8_t)one[1] <= 0x25)) { one[0] = ' '; k = 1; }
        }
        one[k] = 0;
        x = os_text_raw(x, 0, f, c, one);
    }
    for(int r = y; r < y1; r++) memcpy(canvas + DRAW_W * r, at + DWIDTH * (r - y), DRAW_W * 2);
    memcpy(at, keep, n);
    free(keep);
}

void py_draw_screen(void)
{
    os_clear();
    py_status(false);
    if(!canvas) return;
    for(int r = 0; r < DRAW_H; r++) memcpy(gint_vram + DWIDTH * (FR_Y + PY_TOP + r) + FR_X, canvas + DRAW_W * r, DRAW_W * 2);
}
void mpy_draw_show(void)
{
    did_draw = true;
    canvas_get();
    py_drawn = true;
    py_draw_screen();
    if(turn) { turn--; py_busy(); }
    dupdate();
}

/* getkey(): the key held now, row and column as on the keyboard (measured key by key: HOME 12 ... EXE 95), 0: none */
int mpy_draw_key(void)
{
#ifdef M2_HOST
    int k = held;
    if(k == K_AC) return 0;
    held = -1;
    return k < 0 ? 0 : 10 * (10 - (k >> 4)) + (k & 15);
#else
    /* V200POWER: a loop that does nothing but look at the keys (looks less than 2 ms apart, nothing drawn or written between
       them) sleeps between two looks, a key wakes it. Only with the +: Casio's own does not */
    static int looks;
    static uint32_t looked;
    keys_update();
    waited_at = cg_ms();
    if(did_draw || waited_at - looked >= 2) looks = 0;
    did_draw = false;
    if(plus && ++looks > 100) { cg_nap(10, 5); mpy129_poll(); keys_update(); }
    looked = cg_ms();
    for(int r = 9; r >= 1; r--)
        for(int c = 1; c <= 6; c++) if(key_down(r << 4 | c)) { looks = 0; return 10 * (10 - r) + c; }
    return 0;
#endif
}
