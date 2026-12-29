/* V200CORE: opening and closing the parts (parts.h) */
#include "parts.h"
#include "unlz.h"
#include "inflate.h"
#include "subject.h"
#include "notes.h"
#include "elog.h"
#include "backpic.h"
#include "menuanim.h"
#include "memroom.h"
#include "theme.h"
#include "python.h"
#include <stdio.h>
#include "cg.h"
#include <stdlib.h>
#include <string.h>

char const *part_path(char const *file, char const *mark)
{
    uint8_t h[24];
    char const *there = NULL;
    for(int i = 0; i < 2; i++) {
        if(file_read_part(file + i, 0, h, sizeof h) != (int)sizeof h) continue;      /* (i = 1: past the dot) */
        if(!memcmp(h + 16, mark, 8)) return file + i;
        if(!there) there = file + i;
    }
    return there ? there : file;
}
bool solve_off(void)
{
    extern bool os_extras;
    return os_extras && !PART_THERE(solve);
}

char const *part_why(int why)
{
    return why == PART_MISSING ? "It isn't installed"
        : why == PART_OTHER ? "It's from another version of CG100+"
        : why == PART_DAMAGED ? "Its file is damaged"
        : why == PART_MEMORY ? "Not enough memory" : "";
}

/* V210PARTERR: a part's message was the last thing said, and no key has been waited for since. Its stubs gave 0 to whoever called them, and what
   those make of it ("Memory ERROR", "No Solution") isn't so: popup.c and calc.c show nothing until the next key wait (os_wait_begin) */
bool part_told;

static __attribute__((unused)) void can_not(char const *title, int why, void (*behind)(void))
{
    void popup_message(char const *l1, char const *l2, void (*behind)(void));
    static char t[48];
    if(part_told) return;
    snprintf(t, sizeof t, why == PART_DAMAGED ? "%s is damaged" : "Can't open %s", title);
    popup_message(t, why == PART_DAMAGED ? PART_REPAIR : part_why(why), behind);
    part_told = true;           /* (after it: the message waits for a key itself) */
}

#ifdef CG_LATE_TEST
void late_test_open(char const *name);          /* (tests/latetest.py: a simulator whose parts are closed until something opens them) */
bool late_test_is_open(late_t const *p);
bool late_test_uses(late_t const *p, int more);
void late_test_peek(bool on);
#endif
#if !defined CG_COLD
static void const *in_row(uint8_t const *row, int at) { void const *p; memcpy(&p, row + at, sizeof p); return p; }
/* what coldlink.py does for the calculator */
part_kept_t const *part_kept(part_keep_t const *k)
{
    static struct { part_keep_t const *k; part_kept_t v; } was[64];
    int w = 0;
    for(; w < 64 && was[w].k; w++) if(was[w].k == k) return &was[w].v;
    if(w == 64) { fprintf(stderr, "part_kept: more tables than places\n"); abort(); }
    char const **t = NULL;
    int n = 0;
    char *raw = NULL;
#ifdef CG_LATE_TEST
    static long raws[8][64];
    late_test_peek(true);                   /* (and here copies, as on the calculator: the part may be closed) */
    if(k->raw && k->n == 1 && k->size <= (int)sizeof raws[0]) { raw = (char *)raws[w & 7]; memcpy(raw, k->at, k->size); }
    #define KEEP(s) strdup(s)
#else
    #define KEEP(s) (s)
#endif
    for(int pass = 0; pass < 2; pass++) {
        if(pass && !(t = malloc((size_t)(n * k->texts + 1) * sizeof *t))) break;
        n = 0;
        for(int i = 0; i < k->n; i++) {
            uint8_t const *a = (uint8_t const *)k->at + i * k->size;
            bool deep = k->in[0].size, deeper = k->in[1].size;
            for(int g = 0; g < (deep ? a[k->in[0].cnt] : 1); g++) {
                uint8_t const *b = deep ? (uint8_t const *)in_row(a, k->in[0].ptr) + g * k->in[0].size : a;
                for(int j = 0; j < (deeper ? b[k->in[1].cnt] : 1); j++, n++) {
                    uint8_t const *c = deeper ? (uint8_t const *)in_row(b, k->in[1].ptr) + j * k->in[1].size : b;
                    for(int x = 0; pass && x < k->texts; x++) { char const *s = in_row(c, k->text[x]); t[n * k->texts + x] = s ? KEEP(s) : ""; if(raw) memcpy(raw + i * k->size + k->text[x], &t[n * k->texts + x], sizeof s); }
                }
            }
        }
    }
    was[w].k = k;
    was[w].v = (part_kept_t){ t ? n : 0, t, raw ? raw : k->raw ? k->at : NULL };
#ifdef CG_LATE_TEST
    late_test_peek(false);
#endif
    return &was[w].v;
}
char *part_texts(part_keep_t const *k, int *len)
{
    char *o = NULL;
    int n = 0;
#ifdef CG_LATE_TEST
    late_test_peek(true);
#endif
    for(int pass = 0; pass < 2; pass++) {
        if(pass && !(o = malloc((size_t)n + 1))) break;
        n = 0;
        for(int i = 0; i < k->n; i++) {
            uint8_t const *a = (uint8_t const *)k->at + i * k->size;
            bool deep = k->in[0].size, deeper = k->in[1].size;
            for(int g = 0; g < (deep ? a[k->in[0].cnt] : 1); g++) {
                uint8_t const *b = deep ? (uint8_t const *)in_row(a, k->in[0].ptr) + g * k->in[0].size : a;
                for(int j = 0; j < (deeper ? b[k->in[1].cnt] : 1); j++) {
                    uint8_t const *c = deeper ? (uint8_t const *)in_row(b, k->in[1].ptr) + j * k->in[1].size : b;
                    #define PUT_(s) do { char const *s_ = (s); size_t l_ = strlen(s_); if(pass) memcpy(o + n, s_, l_); n += (int)l_; } while(0)
                    #define END_(c) do { if(pass) o[n] = (c); n++; } while(0)
                    char const *t = in_row(c, k->text[0]), *const *l = k->texts > 1 ? in_row(c, k->text[1]) : NULL;
                    if(t) PUT_(t);
                    END_(0);
                    if(k->texts < 2) continue;
                    for(int x = 0; l && l[x]; x++) { if(x) END_('\n'); PUT_(l[x]); }
                    END_(0);
                    #undef PUT_
                    #undef END_
                }
            }
        }
    }
#ifdef CG_LATE_TEST
    late_test_peek(false);
#endif
    *len = o ? n : 0;
    return o;
}
#endif

#if defined CG_COLD && !defined M2_HOST
#include "cg.h"
#include "../../lib/codemap.h"
#include "giac_run.h"
#include <gint/kmalloc.h>

char *part_texts(part_kept_t const *k, int *len)
{
    uint8_t const *z = k->raw;              /* (coldlink.py: how many packed bytes, the bytes) */
    char *o = part_malloc((size_t)k->n + 1);
    *len = o && zinflate_packed((uint8_t *)o, k->n, z + 4, z[0] << 24 | z[1] << 16 | z[2] << 8 | z[3]) == k->n ? k->n : 0;
    return o;
}
extern part_t const part_list[];
extern char const part_set[];           /* "CGSET:1a2b3c4d" */
enum { PARTS_MAX = 24, PAGE = 4096, HEAD = 96, ROW = 32 };
enum { READ_PIECE = 64 * 1024 };      /* about 36 ms on the calculator */
enum { PIECES = 16, LEAST = 5 * PAGE, IO = 32 * 1024 };
static struct { void *raw, **more; uint32_t used; bool vars; } open_[PARTS_MAX];        /* more: the blocks of a part that is in pieces */
uint32_t parts_turn;
/* A part that would not open: its stubs say so at once, with no look at storage each time. part_open_ (its app is
   opened) looks again, and so does the next stub after parts_look_again */
static uint8_t part_failed[PARTS_MAX];
static uint8_t part_seen[PARTS_MAX];        /* its file: 1 there, 2 not; 0 nobody asked yet */
static uint8_t giac_seen;                   /* the same for giac's */
static uint32_t missed;                     /* V200SELFTEST: those that were asked for and not there */

static int index_of(late_t const *p)
{
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) if(part_list[i].pack == p) return i;
    return -1;
}

/* coldlink.py's word_sum: over the packed bytes, whole words, then the bytes left. Turned by one bit, for that is one instruction */
__attribute__((optimize("O2")))
static uint32_t sum(uint8_t const *p, int n)
{
    uint32_t s = 0x43472B;
    uint32_t const *w = (uint32_t const *)p;
    #define ADD(v) s = (s << 1 | s >> 31) + (v)
    for(; n >= 32; n -= 32) { ADD(*w++); ADD(*w++); ADD(*w++); ADD(*w++); ADD(*w++); ADD(*w++); ADD(*w++); ADD(*w++); }
    for(; n >= 4; n -= 4) ADD(*w++);
    for(p = (uint8_t const *)w; n > 0; n--) ADD(*p++);
    #undef ADD
    return s;
}

/* Is anything running in it, or in a part that calls it? The stubs count the calls (coldlink.py, stubs) */
static bool busy(part_t const *q)
{
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) if((q->users >> i & 1) && part_list[i].pack->done[1]) return true;
    return false;
}
bool part_uses(late_t const *p, int more)
{
    if(index_of(p) < 0 || !*p->done) return false;
    p->done[1] += more;
    return true;
}
/* Calls into it that will never return: a script that was stopped, with the stack it ran on */
extern struct part_call { int32_t *part, *back; } part_calls[], *part_top;
void part_forget_(late_t const *p)
{
    struct part_call *to = part_calls;
    if(index_of(p) < 0) return;
    for(struct part_call *c = part_calls; c < part_top; c++) if(c->part != p->done) *to++ = *c;
    part_top = to;
    p->done[1] = 0;
}

/* V210PARTERR: a part in as many blocks of the heap as it takes. It is only ever read at its own addresses, page by page through the table
   (codemap.h), so its memory need not be in one piece; the heap has long-lived blocks here and there, and after a few apps "Can't open Further
   Maths" was said with 1.5 MB free, none of it 700 KB long. Its pages and the one behind them (cg100.cmake), for the packed bytes' end */
static uint32_t pages_of(part_t const *q) { return ((uint32_t)q->len + PAGE - 1) / PAGE + 1; }
static void scatter_free(int i)
{
    part_t const *q = &part_list[i];
    cg_codemap_part(q->pack->ram, pages_of(q) * PAGE, NULL);
    for(int k = 0; k < PIECES; k++) if(open_[i].more[k]) kfree(open_[i].more[k]);
    kfree(open_[i].more);
    open_[i].more = NULL;
}
static bool scatter(int i)
{
    part_t const *q = &part_list[i];
    uint8_t *at = q->pack->ram;
    uint32_t left = pages_of(q);
    void **more = kmalloc(PIECES * sizeof *more, "_ld1");
    if(!more) return false;
    memset(more, 0, PIECES * sizeof *more);
    open_[i].more = more;
    for(int k = 0; left && k < PIECES; k++) {
        /* (the small blocks first: what works in the part wants some of 96 KB) */
        uint32_t most = mem_smallest(LEAST), want = left * PAGE + CG_PLACE - 1;
        if(!most) break;
        if(want > most) want = most & ~3u;
        uint8_t *raw = kmalloc(want, "_ld1");
        if(!raw) break;
        more[k] = raw;
        uint8_t *mem = cg_codemap_place(at, raw);
        uint32_t n = (uint32_t)(raw + want - mem) / PAGE;
        if(n > left) n = left;
        if(!cg_codemap_part(at, n * PAGE, mem)) break;
        at += n * PAGE;
        left -= n;
    }
    if(left) scatter_free(i);
    return !left;
}

static void shut(int i)
{
    part_t const *q = &part_list[i];
    *q->pack->done = 0;
    if(open_[i].more) scatter_free(i);
    else {
        cg_codemap_part(q->pack->ram, (uint32_t)q->len, NULL);
        kfree(open_[i].raw);
    }
    open_[i].raw = NULL;
}

/* the open part used least recently that nothing runs in; false: there is none */
static bool shut_idle(int keep)
{
    int best = -1;
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++)
        if(i != keep && open_[i].raw && (best < 0 || open_[i].used < open_[best].used) && !busy(&part_list[i])) best = i;
    uint32_t when;
    if(giac_idle(&when) && (best < 0 || when < open_[best].used)) { giac_close(); return true; }
    if(best >= 0) shut(best);
    return best >= 0;
}
/* V210PARTERR: then the pictures the screen keeps (MEMKEEP: the Background too), and what a script left */
static bool shut_one(int keep) { return shut_idle(keep) || theme_give() || anim_give() || back_give() || py_give(); }
/* MEMKEEP: room for something that is nice to have: only parts are closed for it, nothing else is given up. false: there is none */
bool parts_spare_room(uint32_t size)
{
    mem_area_t a;
    if(!mem_big(&a)) return false;
    while(a.largest < size) if(!shut_idle(-1) || !mem_big(&a)) return false;
    return true;
}

static void *room(uint32_t size, int keep)
{
    void *p;
    while(!(p = kmalloc(size, "_ld1")) && shut_one(keep)) { }
    return p;
}
bool parts_close_one(void) { return shut_one(-1); }
uint32_t parts_idle(void)
{
    uint32_t n = 0;
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) if(open_[i].raw && !busy(&part_list[i])) n += (uint32_t)part_list[i].len;
    uint32_t when;
    if(giac_idle(&when)) n += giac_held();      /* (V200GIAC: shut_one closes it too) */
    return n + (uint32_t)(theme_held() + anim_held() + back_held()) + py_held();
}
int parts_open_names(char *t, int size)
{
    int n = 0;
    t[0] = 0;
    for(int i = 0; i < PARTS_MAX && part_list[i].pack && n < size; i++)
        if(open_[i].raw) n += snprintf(t + n, (size_t)(size - n), "%s%s %dK%s", n ? ", " : "", part_list[i].title, (int)(part_list[i].len >> 10), busy(&part_list[i]) ? " in use" : "");
    return n;
}

int parts_missed(char *t, int size)
{
    int n = 0, k = 0;
    t[0] = 0;
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++)
        if(missed >> i & 1) { if(k < size) k += snprintf(t + k, (size_t)(size - k), "%s%s", n ? ", " : "", part_list[i].title); n++; }
    return n;
}

void *parts_alloc(uint32_t size) { return room(size, -1); }
void parts_make_room(uint32_t size)
{
    void *p = room(size, -1);
    if(p) kfree(p);
}

/* The memory of a part's variables: zeros from its first opening on, and never given back, for they keep their values while it is closed */
static bool vars(int i)
{
    part_t const *q = &part_list[i];
    uint32_t size = ((uint32_t)(q->vars_end - q->vars) + PAGE - 1) & ~(uint32_t)(PAGE - 1);
    if(open_[i].vars || !size) return true;
    uint8_t *raw = room(size + CG_PLACE - 1, i);
    if(!raw) return false;
    uint8_t *mem = cg_codemap_place(q->vars, raw);
    krealloc(raw, (size_t)(mem - raw) + size);          /* (shorter: it stays where it is) */
    memset(mem, 0, size);
    open_[i].vars = cg_codemap_part(q->vars, size, mem);
    if(!open_[i].vars) kfree(raw);
    return open_[i].vars;
}

/* One block for all of it: the packed bytes are read to its end and unpacked to its start (coldlink.py has tried that they don't meet) */
static int open_part(int i)
{
    part_t const *q = &part_list[i];
    uint32_t size = ((uint32_t)q->len + PAGE - 1) & ~(uint32_t)(PAGE - 1);
    uint32_t at = (uint32_t)(q->len + (q->zlen >> 8) + 64 - q->zlen + 3) & ~3u, all = at + (uint32_t)q->zlen;
    /* (V200DIM took the variables of every part at the first opening of any, 246 KB, as one taken later lay in the way of a part in one block.
       V210PARTERR: it can be in several now, and nobody pays for what isn't opened) */
    uint32_t const most = all > size ? all : size;
    uint8_t *raw = NULL, *io = NULL;
    if(vars(i)) while(1) {
        mem_area_t a;
        bool big = mem_big(&a);
        if((!big || a.largest >= most + CG_PLACE - 1) && (raw = kmalloc(most + CG_PLACE - 1, "_ld1"))) break;
        /* (the file is read by way of a block of its own: the OS writes only to the heap's addresses) */
        if(big && a.free >= (pages_of(q) + 2) * PAGE + IO && all <= pages_of(q) * PAGE && a.largest >= IO && (io = kmalloc(IO, "_ld1"))) {
            if(scatter(i)) { raw = open_[i].more[0]; break; }
            kfree(io);
            io = NULL;
        }
        if(!shut_one(i)) break;
    }
    if(!raw) { ELOG(elog_part, q->file, q->name, PART_MEMORY, 0, (int)most, 0, 0); return PART_MEMORY; }
    uint8_t *mem = io ? q->pack->ram : cg_codemap_place(q->pack->ram, raw), *z = mem + at;
    char const *const file = part_path(q->file, part_set + 6);
    int const step = io ? IO : READ_PIECE;
    /* the sum the add-in was linked with says whether it will do; what the file says it is, only why it won't */
    /* V200CATBACK: in pieces: no key is seen while the OS reads, and one tapped in the middle of a long read would be lost */
    int why = PART_OK, n = 0;
    uint32_t got_sum = 0;
    while(n < q->zlen) {
        int got = file_read_part(file, q->at + n, io ? io : z + n, q->zlen - n < step ? q->zlen - n : step);
        if(got <= 0) { if(!n) n = got; break; }
        if(io) memcpy(z + n, io, (size_t)got);
        n += got;
    }
    if(n != q->zlen || (got_sum = sum(z, n)) != q->sum) {
        /* (V210PARTERR: nothing read, but its first bytes are there: cut off before this block, not "not installed") */
        uint8_t *head = io ? io : mem;
        int h = file_read_part(file, 0, head, HEAD);
        why = n < 0 && h < 0 ? PART_MISSING : h == HEAD && !memcmp(head, "CGPARTS\1", 8) && memcmp(head + 16, part_set + 6, 8) ? PART_OTHER : PART_DAMAGED;
    }
    else if(unlz(mem, z, n) != q->len) why = PART_DAMAGED;
    /* (cg_codemap_part writes the memory back out of the data cache; at the new addresses nothing older may be in the instruction cache) */
    else if(!io && !cg_codemap_part(q->pack->ram, size, mem)) why = PART_MEMORY;
    kfree(io);
    if(why) {
        if(io) scatter_free(i); else kfree(raw);
        if(why != PART_MISSING) ELOG(elog_part, q->file, q->name, why, n < 0 ? 0 : n, (int)q->zlen, got_sum, q->sum);        /* V210PARTERR (not installed is no error) */
        return why;
    }
    open_[i].raw = raw;
    uint32_t a = (uint32_t)q->pack->ram;
    if(io) for(uint32_t l = a; l < a + size; l += 32) __asm__ volatile("ocbwb @%0" :: "r"(l) : "memory");      /* (written at these addresses) */
    __asm__ volatile("synco" ::: "memory");
    for(uint32_t l = a; l < a + size; l += 32) __asm__ volatile("icbi @%0" :: "r"(l) : "memory");
    *q->pack->done = 1;
    return PART_OK;
}

int part_open_(late_t const *p, char const *name)
{
    (void)name;
    int i = index_of(p);
    if(i < 0) return PART_OK;           /* (not a part: it is in the add-in) */
    if(!*p->done) {
        int why = open_part(i);
        part_failed[i] = why == PART_MEMORY ? 0 : (uint8_t)why;      /* (there may be memory the next time, and asking for it reads nothing) */
        if(why == PART_MISSING) { part_seen[i] = 2; missed |= 1u << i; }
        if(why) return why;
    }
    open_[i].used = ++parts_turn;
    return PART_OK;
}
bool part_is_open_(late_t const *p) { return index_of(p) < 0 || *p->done; }
bool part_ready_(late_t const *p, char const *name, void (*behind)(void))
{
    int why = part_open_(p, name), i = index_of(p);
    if(why) can_not(part_list[i].title, why, behind);
    return !why;
}
bool part_need_at(int32_t *done) { for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) if(part_list[i].pack->done == done) return part_need(part_list[i].pack); return false; }
bool part_need(late_t const *p)
{
    int i = index_of(p);
    if(i < 0 || *p->done) return true;
    int why = part_failed[i] ? part_failed[i] : part_open_(p, "");
    if(why) can_not(part_list[i].title, why, NULL);
    return !why;
}

int part_state_(late_t const *p, char const *name)
{
    int i = index_of(p);
    if(i < 0 || *p->done) return PART_OK;
    if(!part_there_(p, name)) return PART_MISSING;
    return part_failed[i] ? part_failed[i] : PART_MEMORY;
}
bool part_quiet_(late_t const *p, char const *name)
{
    int i = index_of(p);
    if(i < 0 || *p->done) return true;
    return !part_failed[i] && part_there_(p, name) && part_open_(p, name) == PART_OK;
}

/* V210PARTERR: an app or a search opens, and nothing runs in any part yet. A form of Further Maths needs three at once, and the symbolic maths' own
   memory. While a form runs, the parts it could call can't be closed, a subject's that was only looked at before it neither; so when
   there would not be that much, they go now, the one used least recently first */
static void trim(void)
{
    #define FORMS_(i) (!strcmp(part_list[i].name, "solve") || !strcmp(part_list[i].name, "furth") || !strcmp(part_list[i].name, "cas"))
    uint32_t need = 400 * 1024;         /* (256 KB of work, what lies between the blocks, and some for the screens) */
    for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) {
        if(open_[i].raw && busy(&part_list[i])) return;
        if(FORMS_(i)) need += (uint32_t)part_list[i].len + (open_[i].vars ? 0 : (uint32_t)(part_list[i].vars_end - part_list[i].vars) + 2 * PAGE);
    }
    while(1) {
        mem_area_t a;
        if(!mem_big(&a)) return;
        uint32_t have = a.free + (uint32_t)(theme_held() + anim_held()) + py_held();
        int best = -1;
        for(int i = 0; i < PARTS_MAX && part_list[i].pack; i++) {
            if(!open_[i].raw) continue;
            if(FORMS_(i)) have += (uint32_t)part_list[i].len;
            else if(best < 0 || open_[i].used < open_[best].used) best = i;
        }
        if(best < 0 || have >= need) return;
        shut(best);
    }
    #undef FORMS_
}
/* (what is there stays there, as far as a list needs to know: one that went is found out when it is opened) */
static void trim(void);
void parts_look_again(void)
{
    trim();
    for(int i = 0; i < PARTS_MAX; i++) if(part_seen[i] == 2) part_seen[i] = 0;
    memset(part_failed, 0, sizeof part_failed);
    giac_look_again();
}
static bool part_is(char const *name, char const *file) { return !strcmp(name, file) || !strcmp(name, file + 1); }
/* One search of storage for all of them (V210NOTES: and for the subjects' notes, which are asked for again when giac's is) */
static uint8_t notes_seen;                      /* a bit each; NSJ's: looked */
static void look(void)
{
    enum { FILES = 2 * PARTS_MAX + 40 };        /* (the languages' too, and both names of each) */
    file_find_t *f = malloc(FILES * sizeof *f);
    cg_file_watch = GIAC_PART_FILE;             /* (from now on) */
    int n = f ? file_find("*.CGP", f, FILES) : -1;
    for(int k = -1; k < 0 || (k < PARTS_MAX && part_list[k].pack); k++) {
        uint8_t *seen = k < 0 ? &giac_seen : &part_seen[k];
        if(*seen == 1) continue;
        *seen = n < 0 ? 1 : 2;                  /* (no memory to look: as if it is, and opening it says) */
        for(int j = 0; j < n; j++) if(part_is(f[j].name, k < 0 ? GIAC_PART_FILE : part_list[k].file)) *seen = 1;
    }
    notes_seen = 1 << NSJ;
    for(int j = 0; j < n; j++) for(int s = 0; s < NSJ; s++) if(part_is(f[j].name, notes_file[s])) notes_seen |= (uint8_t)(1 << s);
    free(f);
}
uint32_t notes_files(void) { if(!notes_seen) look(); return notes_seen; }
void parts_files_changed(void)
{
    memset(part_seen, 0, sizeof part_seen);
    memset(part_failed, 0, sizeof part_failed);
    giac_file_again();
}
bool part_there_(late_t const *p, char const *name)
{
    (void)name;
    int i = index_of(p);
    if(i < 0 || *p->done) return true;
    if(!part_seen[i]) look();
    if(part_seen[i] != 1) missed |= 1u << i;
    return part_seen[i] == 1;
}
/* most have no giac: "not there" is kept when a search opens (parts_look_again), or each one would ask the OS, which also takes a computer
   off the cable. It is asked again after what can bring the file: a cable, and CG100+'s own file calls (giac_run.c, see) */
void giac_file_again(void) { if(giac_seen == 2) giac_seen = 0; notes_seen = 0; }
bool giac_file_there(void)
{
    if(!giac_seen) look();
    return giac_seen == 1;
}

#else
void part_forget_(late_t const *p) { (void)p; }
#ifdef CG_LATE_TEST
bool part_uses(late_t const *p, int more) { return late_test_uses(p, more); }
#else
bool part_uses(late_t const *p, int more) { (void)p; (void)more; return false; }
#endif
void parts_look_again(void) { }
void parts_files_changed(void) { }
uint32_t notes_files(void)                      /* SIM_NOTES: the folder they are in */
{
#ifdef M2_HOST
    static uint32_t seen = 1u << 31;
    extern __typeof__(notes_file) notes_file __attribute__((weak));     /* (the test programs are linked without subject.c) */
    char const *d = getenv("SIM_NOTES");
    if(!d || !&notes_file) return 0;
    for(int s = 0; seen >> 31 && s < NSJ; s++) {
        char p[512];
        snprintf(p, sizeof p, "%s/%s", d, notes_file[s]);
        FILE *f = fopen(p, "rb");
        if(f) { seen |= 1u << s; fclose(f); }
    }
    return seen &= ~(1u << 31);
#else
    return 0;
#endif
}
static int why_not(char const *name)            /* SIM_NOPART=name,name: not there; name=2: from another build, and so on (PART_*) */
{
#ifdef M2_HOST
    static char const *e_;
    if(!e_ && !(e_ = getenv("SIM_NOPART"))) e_ = "";       /* (once: a search asks for each of its rows) */
    int n = *e_ ? (int)strlen(name) : 0;
    for(char const *e = e_; *e; e += strcspn(e, ","), e += *e == ',')
        if(!strncmp(e, name, n) && (!e[n] || e[n] == ',' || e[n] == '=')) return e[n] == '=' ? atoi(e + n + 1) : PART_MISSING;
#else
    (void)name;
#endif
    return PART_OK;
}
bool part_there_(late_t const *p, char const *name) { (void)p; return why_not(name) != PART_MISSING; }
bool part_ready_(late_t const *p, char const *name, void (*behind)(void))
{
    int why = part_open_(p, name);
    if(why) can_not(name[0] == 'p' && name[1] == 'y' ? "Python" : !strcmp(name, "probsim") ? "Prob Sim" : name[0] == 'p' ? "Physics" : name[0] == 'b' ? "Biology" : name[0] == 'c' && name[1] == 'h' ? "Chemistry" : name[0] == 'g' ? "GCSE Maths" : !strcmp(name, "casapp") ? "CAS" : name[0] == 'c' && name[1] == 's' ? "Computer Science" : !strcmp(name, "docs") ? "Documents" : name[0] == 'a' ? "Geometry, Financial" : !strcmp(name, "vn") ? "Vietnam school": name[0] == 'f' && name[1] == 'u' ? "Further Maths" : "A-level Maths", why, behind);
    return !why;
}
bool part_need(late_t const *p) { (void)p; return true; }
void parts_make_room(uint32_t size) { (void)size; }
bool parts_close_one(void) { return false; }
bool parts_spare_room(uint32_t size) { (void)size; return true; }
uint32_t parts_idle(void) { return 0; }
int parts_open_names(char *t, int size) { (void)size; t[0] = 0; return 0; }
#ifdef CG_LATE_TEST
bool part_is_open_(late_t const *p) { return late_test_is_open(p); }
bool part_quiet_(late_t const *p, char const *name) { return part_open_(p, name) == PART_OK; }
int part_state_(late_t const *p, char const *name) { (void)p; return why_not(name); }
#else
bool part_is_open_(late_t const *p) { (void)p; return true; }
#endif
int part_open_(late_t const *p, char const *name)
{
    (void)p;
#ifdef CG_LATE_TEST
    late_test_open(name);
#endif
    return why_not(name);
}
#endif
