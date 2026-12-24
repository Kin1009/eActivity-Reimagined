/* V101CRASH: CG100P.LOG, the calculator's error log (elog.h).

   A record is made in RAM first, in 3 KiB at 0x8C7FE000, and written to storage at the next quiet moment (the
   pause save, an off, leaving CG100+): one write for an event, never one in the middle of something, none in a
   loop (the same error in the same app once a run, 24 records a run at most).

   That RAM is the unused end of the Casio Unlocked loader's own 64 KiB (0x8C7F0000: its code, data and bss end
   before 0x8C7F4000, its return record is the last 32 bytes), so no heap has it. Found in the emulator with Casio's
   OS 02.20 (REPORT-v101crash.md): the OS's start-up clears or uses 0x8C1E0000-0x8C4EFFFF and the last 4 KiB
   (0x8C7FF000 on), and leaves 0x8C4F0000-0x8C7FEFFF as it was. So a crash only leaves its record there (the crash
   handler must not call the OS), and the next start of CG100+ writes it, after AC or after RESTART. It is used
   through P2 (no cache), and a magic number, a length and a checksum say whether it is ours.

   The file is text: a first line, then records ("== date time kind", lines, an empty line), then line ends up to a
   multiple of 4 KiB. A new record goes into that room in place (one small write); with no room left the file is
   written again 4 KiB longer, and at 32 KB without the oldest quarter. Anything else in it: started again. */
#include "os.h"
#include "elog.h"
#include "batlog.h"                     /* os_rtc_s() */
#include "osfont.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AREA_ADDR 0x8C7FE000u
#define AREA_SIZE 3072
#define MAGIC     0x43554C47u           /* "CULG" */
#define CHUNK     4096
#define RUN_MAX   24                    /* records a run (crashes aside) */

typedef struct {
    uint32_t magic, len, sum;
    char text[AREA_SIZE - 12];
} area_t;

#ifndef M2_HOST
//--- the calculator's ---
#include <gint/cu.h>
#include <gint/display.h>
#include <gint/drivers/r61524.h>
#include <gint/mmu.h>
extern char const cg_build_id[];        /* lib/remote.c: "CGBUILD:<branch>-<commit>-<date>" */
extern uint32_t *gint_load_info;        /* gint: the loader's tag/value list */

static area_t *area(void)
{
    /* under the Casio Unlocked loader only: the add-in and the free RAM it names (tag 0x11) end at or under its 64 KiB */
    static area_t *a;
    if(a) return a;
    uint32_t const *p = gint_load_info;
    uint32_t end = 0;
    if(!p || ((uintptr_t)p & 3)) return NULL;
    for(int i = 0; i < 16 && p[0]; i++, p += 2)
        if(p[0] == 0x11 && p[1] > end) end = p[1];
    if(end < 0x8C200000u || end > 0x8C7F0000u) return NULL;
    return a = (area_t *)(AREA_ADDR | 0x20000000u);
}
/* text in the program itself: never something typed or read */
static bool is_fixed(char const *s) { return (uintptr_t)s - 0x00300000u < 0x00800000u; }
bool elog_ram(void) { return area() != NULL; }
#define LOG_LINE cu_log
static int log_tail(char *out, int size, int lines) { return cu_log_tail(out, size, lines); }
#else
//--- the simulator's: plain RAM (kept over its RESTART key), a small log ring ---
static area_t sim_area[2];
static area_t *area(void) { return sim_area; }
#ifdef __APPLE__
#include <mach-o/getsect.h>
extern struct mach_header_64 const _mh_execute_header;
static bool is_fixed(char const *s)
{
    unsigned long n = 0;
    char const *t = (char const *)getsegmentdata(&_mh_execute_header, "__TEXT", &n);
    return s >= t && s < t + n;
}
#else
extern char __executable_start, __data_start;
static bool is_fixed(char const *s) { return s >= &__executable_start && s < &__data_start; }
#endif
static char const cg_build_id[] = "CGBUILD:sim";
static char const *cg_os_version(void) { return "02.20.0000"; }
static char ring[8][96];
static int ring_n;
static void LOG_LINE(char const *f, ...)
{
    va_list a;
    char *l = ring[ring_n++ & 7];
    int n = snprintf(l, 24, "%u.%03u ", (unsigned)(cg_ms() / 1000), (unsigned)(cg_ms() % 1000));
    va_start(a, f);
    vsnprintf(l + n, 96 - n, f, a);
    va_end(a);
}
static int log_tail(char *out, int size, int lines)
{
    int o = 0;
    out[0] = 0;
    for(int i = ring_n > lines ? ring_n - lines : 0; i < ring_n; i++)
        if(ring_n - i <= 8 && o < size - 1) o += snprintf(out + o, size - o, "%s\n", ring[i & 7]);
    return o < size ? o : size - 1;
}
#endif

static char const *app_now;             /* NULL: HOME */
static char const *popup_now;
static uint32_t screen_now;
static uint32_t seen[RUN_MAX];          /* what has been logged this run */
static uint8_t seen_n;
static bool due, this_key, writing;     /* records for the file; one made since the last key; in elog_flush */

static uint32_t fnv(uint32_t h, char const *s, int n)
{
    while(n-- > 0) h = (h ^ (uint8_t)*s++) * 0x01000193u;
    return h;
}

/* the records waiting: the area's text, empty if it is not ours or damaged */
#define TAIL_SIZE 420       /* the log's last lines, taken apart after the area: the giac build has no static RAM to spare */
static char *tail_buf(area_t *a) { return (char *)(a + 1); }

static area_t *waiting(void)
{
    area_t *a = area();
    if(a && (a->magic != MAGIC || a->len > sizeof a->text || a->sum != fnv(a->len, a->text, (int)a->len))) {
        a->len = 0;
        a->sum = fnv(0, a->text, 0);
        a->magic = MAGIC;
    }
    return a;
}

//--- A record ------------------------------------------------------------------------

/* text added at the end of the area, printable ASCII and line ends only; the checksum is the caller's (done()) */
static void put(area_t *a, char const *f, ...)
{
    char line[176];
    va_list v;
    va_start(v, f);
    int n = vsnprintf(line, sizeof line, f, v);
    va_end(v);
    if(n > (int)sizeof line - 1) n = sizeof line - 1;
    for(int i = 0; i < n && a->len < sizeof a->text; i++) {
        char c = line[i];
        a->text[a->len++] = c == '\n' || (c >= 0x20 && c < 0x7f) ? c : '?';
    }
}

/* the record's first lines. Room is made for need bytes: the oldest record waiting goes first */
static area_t *begin(char const *kind, int need)
{
    area_t *a = waiting();
    if(!a) return NULL;
    while(a->len && a->len + need > sizeof a->text) {
        uint32_t i = 1;
        while(i < a->len && !(a->text[i] == '=' && a->text[i - 1] == '\n')) i++;
        for(uint32_t k = i; k < a->len; k++) a->text[k - i] = a->text[k];
        a->len -= i;
    }
    uint32_t s = os_rtc_s(), days = s / 86400, t = s % 86400;       /* since 1 Jan 2000 */
    int y = 2000, m = 0;
    static uint8_t const ml[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    for(;; y++) { uint32_t n = y % 4 ? 365 : 366; if(days < n) break; days -= n; }      /* (2000-2099) */
    for(; m < 11; m++) { uint32_t n = ml[m] + (m == 1 && !(y % 4)); if(days < n) break; days -= n; }
    put(a, "== %d-%02d-%02d %02d:%02d:%02d %s\n", y, m + 1, (int)days + 1, (int)(t / 3600), (int)(t / 60 % 60),
        (int)(t % 60), kind);
#if defined(CG_GIAC) && CG_GIAC
    put(a, "build %s giac, OS %s\n", cg_build_id + 8, cg_os_version());
#else
    put(a, "build %s normal, OS %s\n", cg_build_id + 8, cg_os_version());
#endif
    put(a, "in %s, screen %08X", app_now ? app_now : "HOME", (unsigned)screen_now);
    if(popup_now) put(a, ", popup %s", popup_now);
    put(a, "\n");
    return a;
}

static void finish(area_t *a)
{
    char *tail = tail_buf(a);
    int n = log_tail(tail, TAIL_SIZE, 8);
    char *l = tail;
    for(int i = 0; i <= n; i++)
        if(tail[i] == '\n' || !tail[i]) {
            tail[i] = 0;
            if(*l) put(a, "log %s\n", l);
            l = tail + i + 1;
        }
    put(a, "\n");
    a->sum = fnv(a->len, a->text, (int)a->len);
}

/* one record for what, unless it is the same event (since the last key) or the same error again */
static void record(char const *what)
{
    if(writing || this_key) return;
    uint32_t h = fnv(0x811C9DC5u, what, (int)strlen(what));
    if(app_now) h = fnv(h, app_now, (int)strlen(app_now));
    for(int i = 0; i < seen_n; i++) if(seen[i] == h) return;
    if(seen_n >= RUN_MAX) return;
    seen[seen_n++] = h;
    area_t *a = begin("error", 900);
    if(!a) return;
    put(a, "%s\n", what);
    finish(a);
    due = this_key = true;
}

void elog_error(char const *what) { record(what); }

void elog_message(char const *l1, char const *l2)
{
    bool damaged = !strcmp(l1, "File damaged");
    if(!damaged && strcmp(l1, "Not enough memory") && strcmp(l1, "Memory ERROR")) return;
    char t[80];
    if(damaged && l2) snprintf(t, sizeof t, "%s: %s", l1, l2);
    else snprintf(t, sizeof t, "%s", l1);
    record(t);
}

/* lib/files.c's calls, by its op numbers (-1: no memory for a transfer). A file that is not there is not an error
   when it is only looked for */
void elog_file(int op, int rc, int size, char const *name)
{
    static char const *const ops[] = { "read", "write", "size", "delete", "write part", "read part", "list", "new folder",
        "list", "rename", "create", "write part" };
    /* V200SNAP: a second copy that can't be written (a full storage) is no loss: the file itself is, and says so */
    if(name && (!strcmp(name, "CG100P.VA2") || !strcmp(name, "CG100P.CF2"))) return;
    if(writing || (rc == -1 && (op == 0 || op == 2 || op == 3 || op == 5))) return;
    char t[96];
    bool own = name && !strncmp(name, "CG100P.", 7) && strlen(name) <= 12;
    if(op < 0 || op > 11) snprintf(t, sizeof t, "no memory for a file transfer: %d bytes", size);
    else snprintf(t, sizeof t, "file %s failed: %d, %d bytes%s%s", ops[op], rc, size, own ? ", " : "", own ? name : "");
    record(t);
}

void elog_app(char const *name)
{
    app_now = name;
    popup_now = NULL;
    LOG_LINE("open %s", name ? name : "HOME");
}
void elog_screen(void const *from) { screen_now = (uint32_t)(uintptr_t)from; popup_now = NULL; }
void elog_popup(char const *title) { popup_now = title && is_fixed(title) ? title : NULL; }
void elog_key(void) { this_key = false; }

//--- The file --------------------------------------------------------------------------

#define HEAD_LEN ((int)sizeof ELOG_HEAD - 1)

/* how much of the file is records: 0 if it is not ours (then it is started again) */
static int used_of(char const *b, int n)
{
    if(n < HEAD_LEN || memcmp(b, ELOG_HEAD, HEAD_LEN)) return 0;
    for(int i = 0; i < n; i++) if(b[i] != '\n' && (b[i] < 0x20 || b[i] > 0x7e)) return 0;
    while(n > HEAD_LEN && b[n - 1] == '\n') n--;
    return n > HEAD_LEN && n < ELOG_CAP ? n + 1 : HEAD_LEN;     /* (with its line end) */
}

void elog_flush(void)
{
    if(!due) return;
    due = false;                        /* one try for an event: a full storage is not tried again and again */
    area_t *a = waiting();
    if(!a || !a->len) return;
    writing = true;
    int size = file_size(ELOG_FILE), len = (int)a->len, rc = -1;
    if(size > ELOG_CAP || size < 0) size = 0;
    char *b = malloc(ELOG_CAP + 2);
    if(b) {
        int used = size && file_read(ELOG_FILE, b, size) == size ? used_of(b, size) : 0;
        bool whole = !used;
        if(whole) { memcpy(b, ELOG_HEAD, HEAD_LEN); used = HEAD_LEN; }
        if(used > HEAD_LEN && used + 1 < ELOG_CAP) b[used++] = '\n';      /* an empty line between records */
        if(used + len > ELOG_CAP) {
            /* full: the oldest records go, down to three quarters, so that it is not done for every record */
            int from = used + len - ELOG_CAP * 3 / 4;
            while(from < used && !(b[from] == '=' && b[from + 1] == '=' && b[from - 1] == '\n')) from++;
            memmove(b + HEAD_LEN, b + from, used - from);
            used = HEAD_LEN + used - from;
            whole = true;
        }
        int at = used & ~1;             /* the OS writes even sizes at even places */
        for(int i = 0; i < len; i++) b[used + i] = a->text[i];
        used += len;
        if(used > size) whole = true;
        int end = whole ? (used + CHUNK - 1) / CHUNK * CHUNK : (used + 1) & ~1;
        if(end > ELOG_CAP) end = ELOG_CAP;
        memset(b + used, '\n', end - used);
        rc = whole ? file_write(ELOG_FILE, b, end) : file_write_part(ELOG_FILE, at, b + at, end - at, size);
        free(b);
    }
    if(rc >= 0) { a->len = 0; a->sum = fnv(0, a->text, 0); }
    writing = false;                    /* (it failed: the records stay for the next event or the next start) */
}

//--- A crash -----------------------------------------------------------------------------

/* code addresses only: the calls that led here, never the data between them */
static uint32_t code_end(void)
{
#ifdef M2_HOST
    return 0x00400000u;
#else
    extern char srom[];
    return 0x00300000u + (uint32_t)(uintptr_t)srom;
#endif
}

bool elog_crash(elog_crash_t const *c, char const *name, uint32_t const *stack, int words)
{
    area_t *a = begin("crash", 1200);
    if(!a) return false;
    put(a, "%s (%03X)\n", name, (unsigned)c->code);
    put(a, "PC %08X PR %08X TEA %08X SR %08X SP %08X\n", (unsigned)c->pc, (unsigned)c->pr, (unsigned)c->tea,
        (unsigned)c->sr, (unsigned)c->sp);
    put(a, "calls");
    for(int i = 0, n = 0; stack && i < words && n < 16; i++)
        if(stack[i] >= 0x00300000u && stack[i] < code_end() && !(stack[i] & 1)) { put(a, " %08X", (unsigned)stack[i]); n++; }
    put(a, "\n");
    finish(a);
    return true;
}

void elog_crash_screen(elog_crash_t const *c, char const *name, bool saved)
{
    char t[96];
    for(int i = 0; i < DWIDTH * DHEIGHT; i++) gint_vram[i] = OS_WHITE;
    drect(0, 0, DWIDTH - 1, 26, OS_BLACK);
    os_text(10, 5, OSF_MENU, OS_WHITE, "CG100+ stopped because of an error");
    int y = 36;
    if(saved) {
        os_text(10, y, OSF_MENU, OS_BLACK, "Saved to CG100P.LOG. Casio Unlocked");
        os_text(10, y + 18, OSF_MENU, OS_BLACK, "sends it to us next time you plug in.");
        y += 44;
    }
    os_text(10, y, OSF_MENU, OS_BLACK, "AC: leave CG100+");
    os_text(10, y + 18, OSF_MENU, OS_BLACK, "RESTART (on the back): full restart");
    y += 46;
    drect(10, y - 5, DWIDTH - 11, y - 5, 0xC618);
    snprintf(t, sizeof t, "%s (%03X) in %s", name, (unsigned)c->code, app_now ? app_now : "HOME");
    os_text(10, y, OSF_SMALL, OS_BLACK, t);
    snprintf(t, sizeof t, "PC %08X  PR %08X  TEA %08X", (unsigned)c->pc, (unsigned)c->pr, (unsigned)c->tea);
    os_text(10, y + 13, OSF_SMALL, OS_BLACK, t);
    snprintf(t, sizeof t, "SR %08X  SP %08X", (unsigned)c->sr, (unsigned)c->sp);
    os_text(10, y + 26, OSF_SMALL, OS_BLACK, t);
    os_text(10, y + 39, OSF_SMALL, OS_BLACK, cg_build_id + 8);
    y += 52;
    if(!area()) return;
    char *tail = tail_buf(area());
    int n = log_tail(tail, TAIL_SIZE, 3);
    char *l = tail;
    for(int i = 0; i <= n && y <= DHEIGHT - 14; i++)
        if(tail[i] == '\n' || !tail[i]) {
            tail[i] = 0;
            if(*l) { os_text(10, y, OSF_SMALL, 0x7BEF, l); y += 13; }
            l = tail + i + 1;
        }
}

#ifndef M2_HOST

/* RAM that is there without a TLB miss: the calculator's own, through P1 (an add-in's stack is the OS's, about
   0x8C15F000), or the user RAM as the add-in sees it */
static bool ram(uint32_t a, int bytes)
{
    if(a & 3) return false;
    if(a >= 0x8C000000u && a + bytes <= 0x8C800000u) return true;
    return a >= 0x08100000u && a + bytes <= 0x08100000u + mmu_uram_size();
}
static int stack_words(uint32_t sp)
{
    int n = 384;
    while(n > 0 && !ram(sp, n * 4)) n -= 16;
    return n;
}

static char const *exc_name(uint32_t code)
{
    switch(code) {
    case 0x040: return "TLB miss on read";
    case 0x060: return "TLB miss on write";
    case 0x0a0: return "TLB protection on read";
    case 0x0c0: return "TLB protection on write";
    case 0x0e0: return "Read address error";
    case 0x100: return "Write address error";
    case 0x160: return "Unconditional trap";
    case 0x180: return "Illegal instruction";
    case 0x1a0: return "Illegal delay slot";
    case 0x1020: return "DMA address error";
    case 0x1040: return "Add-in not fully mapped";
    case 0x1060: return "Memory init failed";
    case 0x1080: return "Stack overflow (world switch)";
    case 0x10a0: return "UBC break in bank 1 code";
    case 0x10c0: return "No such OS call here";
    default: return "Exception";
    }
}

#define KEYSC ((volatile uint16_t *)0xa44b0000)
#define R64CNT (*(volatile uint8_t *)0xa413fec0)
static bool any_key(void) { for(int i = 0; i < 6; i++) if(KEYSC[i]) return true; return false; }
/* about 1/64 s on the RTC: no interrupt or timer needed */
static void tick(void) { uint8_t t = R64CNT; for(uint32_t i = 0; i < 2000000 && R64CNT == t; i++) {} }

/* gint-cu's crash handler (src/cu/panic.c) ends in cu_panic_show(), on a stack of its own with the registers in
   cu_panic_regs(); the linker sends that call here (CMakeLists.txt, --wrap). A crash in here: gint-cu's own screen */
void __real_cu_panic_show(uint32_t code) __attribute__((noreturn));
void __real_abort(void) __attribute__((noreturn));
__attribute__((noreturn, used)) void __wrap_cu_panic_show(uint32_t code)
{
    static bool again;
    if(again) __real_cu_panic_show(code);
    again = true;
    cu_panic_regs_t const *r = cu_panic_regs();
    elog_crash_t c = { code, r->spc, r->pr, *(volatile uint32_t *)0xff00000c, r->ssr, r->r[15] };
    /* without a catcher PR is the code, and the real PR is at @r15 (as panic.c) */
    if(c.pr == code && ram(c.sp, 4)) { c.pr = *(uint32_t *)(uintptr_t)c.sp; c.sp += 4; }
    if(code >= 0x1000) c.pc = c.tea = 0;        /* gint_panic() called: PR says where */
    int n = stack_words(c.sp);
    bool saved = elog_crash(&c, exc_name(code), n > 0 ? (uint32_t const *)(uintptr_t)c.sp : NULL, n);
    elog_crash_screen(&c, exc_name(code), saved);
    r61524_display(gint_vram, 0, DHEIGHT, R61524_CPU);
    for(int i = 0; i < 320 && any_key(); i++) tick();       /* the keys held at the crash up first (5 s at most) */
    while(1) {
        if(KEYSC[0] & 0x0001) {                             /* row 0, column 0: AC */
            while(any_key()) tick();
            __real_abort();
        }
        tick();
    }
}

/* abort(): an assert, giac's C++ with nothing to catch its error, or SHIFT 7 3 AC held on a screen that hangs: a
   record in RAM for the next start (the OS is not called from here: it may be a timer's interrupt) */
__attribute__((noreturn, used)) void __wrap_abort(void)
{
    static bool again;
    if(!again) {
        again = true;
        uint32_t sp = (uint32_t)(uintptr_t)__builtin_frame_address(0) & ~3u;
        elog_crash_t c = { 0, 0, (uint32_t)(uintptr_t)__builtin_return_address(0), 0, 0, sp };
        int n = stack_words(sp);
        elog_crash(&c, cg_abort_meant ? "Stopped with SHIFT 7 3 AC" : "abort() called",
            n > 0 ? (uint32_t const *)(uintptr_t)sp : NULL, n);
    }
    __real_abort();
}
#endif

void elog_start(void)
{
#ifndef M2_HOST
    cg_file_error = elog_file;
    /* V110FIXES: 1 KiB is free after the record (AREA_ADDR + AREA_SIZE): what was running when a run
       hung (lib/cg.h, cg_mark). A clean end, and an off, leave 0 there */
    if(area()) {
        static char const *const what[] = { "stopped in: the USB link", "stopped in: a file call",
            "stopped in: the battery reading", "stopped in: the idle steps" };
        cg_mark_at = (volatile uint32_t *)((AREA_ADDR | 0x20000000u) + AREA_SIZE);
        uint32_t m = *cg_mark_at - 0x4D4B0001u;
        cg_mark(0);
        if(m < sizeof what / sizeof *what) elog_error(what[m]);
    }
#endif
    due = true;                         /* (nothing waiting: nothing written) */
    this_key = false;
    elog_flush();
}
