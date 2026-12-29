/* V200GIAC: giac_run.h. giac is 3 MB of code: too much to unpack into RAM as the other parts are, so its file stays where it is and its pages are
   mapped to the pieces of flash that hold it (lib/codemap.c). The OS moves files about whenever it writes storage. So the pages are mapped for
   the length of one call and no longer: where the pieces are is asked before each, and they are gone again before anything can call the OS.
   No list of who writes is needed, and no page is ever old. */
#include "giac_run.h"
#include "parts.h"
#include "os.h"
#include <string.h>

#if !defined M2_HOST && defined CG_COLD
#include "cg.h"
#include "../../lib/codemap.h"
#include <gint/cu.h>
#include <gint/kmalloc.h>
#include <gint/timer.h>
#include <setjmp.h>

enum { PAGE = 4096, HEAD = 128, PAGES_MAX = GIAC_PART_MAX / PAGE, CHUNKS = 24, CHUNK = 128 << 10, SPARE = 48 << 10,
       /* V210CAS: the OS's stack, which add-ins are on too, has 368 KB, and nothing notices its end. A sum that goes round for ever goes
          deeper each time (simplify after integrate(1/(2+cos(x)),x) did) */
       DEEP = 300 << 10 };
static giac_part_t const *const part = (giac_part_t const *)GIAC_PART_BASE;

/* what it costs, for the emulator's peek (tests/giacparttest.py): 'GMEM', sums asked, the heap it holds now (its variables too), the most it held,
   the last look for its pieces, look through the file and start in us, sums thrown out, the last sum and the longest in ms, starts, looks through,
   and the pieces its file was in the last time and a mark of where they were */
/* (and where the stack was when it was asked, and the deepest it was) */
__attribute__((used)) volatile uint32_t giac_mem[16] = { 0x474D454D };

static uint8_t *vars_raw, *vars_at;         /* the block its variables are in (NULL: it is not started), and their addresses */
static uint32_t vars_size, used;
static uint8_t head_was[HEAD];              /* the header of the file that was looked through last */
static bool looked, running;
static uint8_t failed;                      /* why it can't be used: not tried again until giac_look_again */

/*--- giac's memory: blocks of the heap, each with an allocator of its own, so that all of it can be taken back at once ------------------------*/
static struct { kmalloc_arena_t a; void *raw; uint32_t size; int n; } chunk[CHUNKS];
static int cur;
static jmp_buf out_of_it;
static bool thrown;
static int timer_ = -1;

static int tick(void (*fn)(void), int ms);
static __attribute__((noreturn)) void throw_out(int code)
{
    work_in_giac = false;
    tick(NULL, 0);
    thrown = true;
    giac_mem[7]++;
    longjmp(out_of_it, code + 1);
}
static __attribute__((noreturn)) void fail(void) { throw_out(GIAC_MATH); }
static void hold(int more)
{
    giac_mem[2] += (uint32_t)more;
    if(giac_mem[2] > giac_mem[3]) giac_mem[3] = giac_mem[2];
}
static void *from(int i, size_t n)
{
    void *p = chunk[i].raw ? chunk[i].a.malloc(n, chunk[i].a.data) : NULL;
    if(p) { chunk[i].n++; cur = i; }
    return p;
}
static void chunk_free(int i)
{
    kfree(chunk[i].raw);
    hold(-(int)chunk[i].size);
    chunk[i].raw = NULL;
}
static void *alloc(size_t n)
{
    uint32_t sp = (uint32_t)__builtin_frame_address(0);
    if(sp < giac_mem[15]) giac_mem[15] = sp;
    if(giac_mem[14] - sp > DEEP) throw_out(GIAC_LONG);
    void *p = from(cur, n);
    for(int i = 0; i < CHUNKS && !p; i++) if(i != cur) p = from(i, n);
    if(p) return p;
    int i = 0;
    while(i < CHUNKS && chunk[i].raw) i++;
    if(i == CHUNKS || n > GIAC_PART_MAX) throw_out(GIAC_MEMORY);
    /* (later ones larger, so that they are enough; what CG100+ itself needs to go on is left alone) */
    uint32_t least = (uint32_t)n + 1024, size = CHUNK << i / 4;
    if(size < least) size = least;
    void *raw = parts_alloc(size), *spare = raw ? parts_alloc(SPARE) : NULL;
    if(!spare) {
        kfree(raw);
        size = least;
        raw = parts_alloc(size);
        spare = raw ? parts_alloc(SPARE) : NULL;
    }
    kfree(spare);
    if(!spare) { kfree(raw); throw_out(GIAC_MEMORY); }
    memset(&chunk[i], 0, sizeof chunk[i]);
    chunk[i].raw = chunk[i].a.start = raw;
    chunk[i].a.end = (uint8_t *)raw + size;
    chunk[i].size = size;
    kmalloc_init_arena(&chunk[i].a, false);
    hold((int)size);
    if(!(p = from(i, n))) throw_out(GIAC_MEMORY);
    return p;
}
static int chunk_of(void *p)
{
    if(chunk[cur].raw && p >= chunk[cur].a.start && p < chunk[cur].a.end) return cur;
    for(int i = 0; i < CHUNKS; i++) if(chunk[i].raw && p >= chunk[i].a.start && p < chunk[i].a.end) return i;
    fail();
}
static void release(void *p)
{
    int i = chunk_of(p);
    chunk[i].a.free(p, chunk[i].a.data);
    chunk[i].n--;
}
static void *resize(void *p, size_t n)
{
    int i = chunk_of(p);
    void *q = chunk[i].a.realloc(p, n, chunk[i].a.data);
    if(q) return q;
    /* (how long it was only the allocator knows: at most to the end of its block) */
    size_t most = (size_t)((uint8_t *)chunk[i].a.end - (uint8_t *)p);
    q = alloc(n);
    memcpy(q, p, n < most ? n : most);
    release(p);
    return q;
}

/*--- the rest of what it asks ------------------------------------------------------------------------------------------------------------------*/
static void (*tick_fn)(void);
static int tick_now(void)
{
    if(tick_fn) tick_fn();
    return TIMER_CONTINUE;
}
static int tick(void (*fn)(void), int ms)
{
    if(timer_ >= 0) { timer_stop(timer_); timer_ = -1; }
    tick_fn = fn;
    if(!fn) return 0;
    timer_ = timer_configure(TIMER_ANY, (uint64_t)ms * 1000, GINT_CALL(tick_now));
    if(timer_ < 0) return -1;
    timer_start(timer_);
    return 0;
}
static uint32_t now(void) { return cg_ms(); }
static void nap(int ms) { cg_sleep_ms(ms); }
static giac_host_t const host = { sizeof host, alloc, resize, release, now, nap, tick, fail };

/*--- its file and its pages --------------------------------------------------------------------------------------------------------------------*/
static uint32_t word(uint8_t const *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* the header is whole: CRC-32 with its own place counted as 0 */
static bool head_ok(uint8_t const *h, int size)
{
    uint32_t c = ~0u;
    for(int i = 0; i < HEAD; i++) {
        c ^= i >= 92 && i < 96 ? 0 : h[i];
        for(int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1));
    }
    return !memcmp(h, "CGPARTS\1", 8) && word(h + 8) == (uint32_t)size && word(h + 12) == HEAD && ~c == word(h + 92)
        && word(h + 108) == GIAC_PART_HEAD && word(h + 124) == GIAC_PART_IN_PLACE && word(h + 112) == (uint32_t)size - GIAC_PART_HEAD
        && !(word(h + 112) & 31);
}

/* every word of the image is the one that was built: once for a file, not at every use */
__attribute__((optimize("O2")))
static bool image_ok(uint8_t const *h, uint32_t len)
{
    uint32_t a = 0, b = 0;
    uint32_t const *w = (uint32_t const *)GIAC_PART_BASE;
    for(uint32_t n = len / 32; n; n--, w += 8) {
        b += a += w[0]; b += a += w[1]; b += a += w[2]; b += a += w[3];
        b += a += w[4]; b += a += w[5]; b += a += w[6]; b += a += w[7];
    }
    return a == word(h + GIAC_PART_SUMS) && b == word(h + GIAC_PART_SUMS + 4);
}

static void unmap(int n) { cg_codemap_pages((void *)GIAC_PART_BASE, n, NULL); }

/* asks where the file is and maps it: PART_OK, *n pages (unmap them before anything else), or why not */
static int map(int *n)
{
    uint8_t *h = parts_alloc(HEAD + PAGES_MAX * 4);
    if(!h) return PART_MEMORY;
    uint32_t t0 = (uint32_t)cu_clock_us();
    int size = file_pages(part_path(GIAC_PART_FILE, GIAC_PART_MARK), h, HEAD, GIAC_PART_HEAD, (uint32_t *)(h + HEAD), PAGES_MAX), why = PART_OK;
    if(size < 0) why = size == -1 ? PART_MISSING : PART_DAMAGED;
    else if(size < HEAD || memcmp(h, "CGPARTS\1", 8)) why = PART_DAMAGED;
    else if(memcmp(h + 16, GIAC_PART_MARK, 8)) why = PART_OTHER;
    else if(size > GIAC_PART_MAX || !head_ok(h, size)) why = PART_DAMAGED;
    if(!why) {
        uint32_t len = word(h + 112);
        *n = (int)((len + PAGE - 1) / PAGE);
        uint32_t const *at = (uint32_t const *)(h + HEAD);
        uint32_t pieces = 1, mark = at[0];
        for(int i = 1; i < *n; i++) { pieces += at[i] != at[i - 1] + PAGE; mark = mark * 31 + at[i]; }
        giac_mem[12] = pieces;
        giac_mem[13] = mark;
        if(!cg_codemap_pages((void *)GIAC_PART_BASE, *n, (uint32_t *)(h + HEAD))) why = PART_MEMORY;
        giac_mem[4] = (uint32_t)cu_clock_us() - t0;
        if(!why && (!looked || memcmp(h, head_was, HEAD))) {
            /* another file than the one that was started, or none was yet */
            t0 = (uint32_t)cu_clock_us();
            giac_close();
            looked = image_ok(h, len);
            giac_mem[5] = (uint32_t)cu_clock_us() - t0;
            giac_mem[11]++;
            memcpy(head_was, h, HEAD);
            if(!looked) { why = PART_DAMAGED; unmap(*n); }
        }
    }
    kfree(h);
    return why;
}

/* its variables, as the image has them, and its own start: once, and again after giac_close */
static bool begin(void)
{
    if(vars_raw) return true;
    uint32_t t0 = (uint32_t)cu_clock_us();
    vars_size = (uint32_t)(part->vars_end - part->vars);
    uint8_t *raw = parts_alloc(vars_size + CG_PLACE - 1);
    if(!raw) return false;
    uint8_t *mem = cg_codemap_place(part->vars, raw);
    memset(mem, 0, vars_size);
    memcpy(mem, part->init, part->vars_init);
    vars_at = part->vars;
    if(!cg_codemap_part(vars_at, vars_size, mem)) { kfree(raw); return false; }
    vars_raw = raw;
    hold((int)vars_size);
    bool ok = part->start(&host);
    giac_mem[6] = (uint32_t)cu_clock_us() - t0;
    giac_mem[10]++;
    return ok;
}

void giac_close(void)
{
    if(!vars_raw) return;
    cg_codemap_part(vars_at, vars_size, NULL);
    kfree(vars_raw);
    vars_raw = NULL;
    hold(-(int)vars_size);
    for(int i = 0; i < CHUNKS; i++) if(chunk[i].raw) chunk_free(i);
    cur = 0;
}
uint32_t giac_held(void) { return giac_mem[2]; }
bool giac_idle(uint32_t *when) { *when = used; return vars_raw && !running; }
void giac_look_again(void) { failed = PART_OK; }
void giac_new_files(void) { looked = false; failed = PART_OK; giac_file_again(); }
/* CG100+ itself has changed that file since it was looked at last (an upload over the cable to CG100+, the Memory app's Delete) */
static void see(void)
{
    cg_file_watch = GIAC_PART_FILE;
    if(!cg_file_touched) return;
    cg_file_touched = false;
    giac_new_files();
    parts_look_again();
}

/* V200STOP: the key tick's interrupt sees every press of AC (keywait.c), while work_in_giac */
void giac_halt(void) { part->halt(); }

int giac_run(char const *in, char *out, int size, unsigned ms, int digits)
{
    if(work_stop()) return GIAC_BREAK;
    see();
    int n = 0, why = failed ? failed : giac_file_there() ? map(&n) : PART_MISSING;
    if(size > 0) out[0] = 0;
    if(why) {
        if(why != PART_MEMORY) { failed = (uint8_t)why; giac_close(); }     /* (there may be memory the next time) */
        return why == PART_MEMORY ? GIAC_MEMORY : GIAC_ABSENT;
    }
    uint32_t t0 = cg_ms();
    running = true;
    thrown = false;
    giac_mem[14] = giac_mem[15] = (uint32_t)__builtin_frame_address(0);
    int r = setjmp(out_of_it);
    if(r) r--;
    else if(!begin()) r = GIAC_MEMORY;
    else {
        work_in_giac = true;
        r = part->eval(in, out, size, 0, ms, digits);
        work_in_giac = false;
    }
    tick(NULL, 0);
    unmap(n);
    running = false;
    used = ++parts_turn;
    if(thrown) giac_close();                /* (it was left in the middle of something: a new start for the next sum) */
    else for(int i = 1; i < CHUNKS; i++) if(chunk[i].raw && !chunk[i].n) chunk_free(i);
    giac_mem[1]++;
    giac_mem[8] = cg_ms() - t0;
    if(giac_mem[8] > giac_mem[9]) giac_mem[9] = giac_mem[8];
    return r;
}

bool giac_on(void) { see(); return !failed && giac_file_there(); }
bool giac_used(void) { return giac_mem[1] != 0; }
uint32_t giac_starts(void) { return giac_mem[10]; }
int giac_state(void)
{
    see();
    giac_look_again();
    giac_file_again();
    if(giac_file_there()) {
        int n = 0, why = map(&n);
        if(!why) unmap(n);
        else if(why != PART_MEMORY) failed = (uint8_t)why;
        return why;
    }
    return failed ? failed : PART_MISSING;
}

#else       /* the simulator: giac is linked into it (sim-giac, CG_GIAC) or it is not there. SIM_NOPART=giac: not there, as parts.c's others */
void giac_new_files(void) { }
void giac_halt(void) { }
#if defined CG_GIAC && CG_GIAC
bool giac_used(void) { return true; }
#include "giac_cg.h"
void giac_host_again(void);                 /* (sim/giac_host.cc: as giac starts) */
static uint32_t starts;
static bool started;
uint32_t giac_starts(void) { return starts; }
void giac_close(void) { if(started) giac_host_again(); started = false; }
bool giac_on(void) { return part_open_(NULL, "giac") == PART_OK; }
int giac_state(void) { return part_open_(NULL, "giac"); }
int giac_run(char const *in, char *out, int size, unsigned ms, int digits)
{
    if(!giac_on()) return GIAC_ABSENT;
    if(!started) { started = true; starts++; }
    if(digits) giac_cg_digits(digits);
    giac_cg_limit_ms(ms);
    int r = giac_cg_eval(in, out, size, 0);
    giac_cg_limit_ms(0);
    return r;
}
#else
uint32_t giac_starts(void) { return 0; }
void giac_close(void) { }
bool giac_used(void) { return false; }
bool giac_on(void) { return false; }
int giac_state(void) { int why = part_open_(NULL, "giac"); return why ? why : PART_MISSING; }
int giac_run(char const *in, char *out, int size, unsigned ms, int digits) { (void)in; (void)ms; (void)digits; if(size > 0) out[0] = 0; return GIAC_ABSENT; }
#endif
#endif
