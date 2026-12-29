/* V200SELFTEST: the self-test's checks, their player, the files they see and the pages (selftest.h). A part: CGTEST.CGP */
#include "os.h"
#include "selftest.h"
#include "settings.h"
#include "theme.h"
#include "osfont.h"
#include "math2d.h"
#include "parts.h"
#include "batlog.h"
#include "elog.h"
#include "batt.h"
#include "vars.h"
#include "country.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __has_include("selftest_sums.h")
#include "selftest_sums.h"              /* (build.sh makes it: the simulator's checksums, in the checks' order) */
#else
#define ST_VERSION "2.0.0"
#define ST_NSUMS 0
#define ST_N200 0
static uint32_t const st_sums[1], st_sums200[1][2];
#endif
#ifdef M2_HOST
static char const cg_build_id[] = "CGBUILD:simulator";
#else
extern char const cg_build_id[];
#endif

//--- the checks ------------------------------------------------------------------------------------------------------------
/* What each is called, the files it finds, its keys: the names of tests' keys, NAME*3 three times; "text the keys that have those letters
   and digits; 'text each of them after ALPHA; 12.5 as it stands; ~ a timed wait that ran out; @ the screen is compared */
enum { F_FILES = 1 };
typedef struct { char const *name; uint8_t files; char const *keys; } check_t;
static check_t const st_checks[] = {
#include "selftest_checks.inc"
};
#include "selftest_files.inc"
#define NCHECKS ((int)(sizeof st_checks / sizeof *st_checks))
_Static_assert(NCHECKS <= ST_MAX, "the mark's rows");

//--- the files a check sees: in memory ------------------------------------------------------------------------------------

#define NFILES 48
typedef struct { char *name; uint8_t *d; int size, room; bool folder; } vfile_t;
static vfile_t vf[NFILES];
enum { NONE = -1, FULL = -14 };         /* the OS's "no such file", "no room" */

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static bool same(char const *a, char const *b, int n)      /* the first n of a, and all of b */
{
    int i = 0;
    for(; i < n && a[i] && b[i]; i++) if(up((uint8_t)a[i]) != up((uint8_t)b[i])) return false;
    return (i == n || !a[i]) && !b[i];
}
static vfile_t *find(char const *name)
{
    for(int i = 0; i < NFILES; i++) if(vf[i].name && same(vf[i].name, name, 1 << 20)) return &vf[i];
    return NULL;
}
static bool grow(vfile_t *f, int size)
{
    if(size <= f->room) return true;
    int room = (size + 511) & ~511;
    uint8_t *d = realloc(f->d, (size_t)room);
    if(!d) return false;
    memset(d + f->room, 0, (size_t)(room - f->room));
    f->d = d;
    f->room = room;
    return true;
}
static vfile_t *make(char const *name, bool folder)
{
    char const *sep = strrchr(name, '\\');
    if(sep) {                           /* (its folder has to be there) */
        int i = 0;
        while(i < NFILES && !(vf[i].name && vf[i].folder && same(name, vf[i].name, (int)(sep - name)))) i++;
        if(i == NFILES) return NULL;
    }
    for(int i = 0; i < NFILES; i++) if(!vf[i].name) {
        if(!(vf[i].name = malloc(strlen(name) + 1))) return NULL;
        strcpy(vf[i].name, name);
        vf[i].folder = folder;
        return &vf[i];
    }
    return NULL;
}
static void drop(vfile_t *f)
{
    free(f->name);
    free(f->d);
    memset(f, 0, sizeof *f);
}
static int put(vfile_t *f, int at, void const *d, int size)
{
    if(!f) return NONE;
    if(!grow(f, at + size)) return FULL;
    memcpy(f->d + at, d, (size_t)size);
    if(at + size > f->size) f->size = at + size;
    return 0;
}
static int list(cg_file_call_t const *c)
{
    char const *sep = strrchr(c->name, '\\'), *pat = sep ? sep + 1 : c->name;
    int in = sep ? (int)(sep - c->name) + 1 : 0, n = 0;
    for(int i = 0; i < NFILES && n < c->size; i++) {
        char const *s = vf[i].name;
        if(!s) continue;
        int k = 0;
        while(k < in && s[k] && up((uint8_t)s[k]) == up((uint8_t)c->name[k])) k++;
        if(k < in || strchr(s + in, '\\')) continue;
        char const *dot = strrchr(s + in, '.');
        if(pat[0] == '*' && pat[1] ? !dot || !same(dot, pat + 1, 1 << 20) : pat[0] != '*' && !same(s + in, pat, 1 << 20)) continue;
#ifndef M2_HOST                         /* (the simulator has no list of add-ins) */
        if(c->op == CG_OP_FIND) {
            if(vf[i].folder || vf[i].size < 0x7002) continue;
            file_entry_t *e = (file_entry_t *)c->buf + n++;
            memset(e, 0, sizeof *e);
            for(k = 0; k < 15 && s[in + k]; k++) e->name[k] = s[in + k];
            e->size = (uint32_t)vf[i].size;
            continue;
        }
#endif
        file_find_t *e = (file_find_t *)c->buf + n++;
        memset(e, 0, sizeof *e);
        for(k = 0; k < FILE_NAME_MAX && s[in + k]; k++) e->name[k] = s[in + k];
        e->folder = vf[i].folder;
        e->size = (uint32_t)vf[i].size;
    }
    return n;
}

/* CG100+'s own parts are read where they are; giac's (it is not on every calculator, and the simulator has none) counts as not there */
int st_file(void const *call)
{
    cg_file_call_t const *c = call;
    bool reads = c->op == CG_OP_READ || c->op == CG_OP_READ_PART || c->op == CG_OP_SIZE || c->op == CG_OP_PAGES;
    int len = (int)strlen(c->name);
    if(reads && len > 6 && !strncmp(c->name + (c->name[0] == '.'), "CG", 2) && !strcmp(c->name + len - 4, ".CGP") && strcmp(c->name + (c->name[0] == '.'), "CGGIAC.CGP")) return CG_FILE_REAL;
    if(c->op == CG_OP_FINDALL && !strcmp(c->name, "*.CGP")) {           /* (parts.c looks for them) */
        file_find_t *e = c->buf;
        int n = st_find_real(c->name, e, c->size), k = 0;
        for(int i = 0; i < n; i++) if(strcmp(e[i].name + (e[i].name[0] == '.'), "CGGIAC.CGP")) e[k++] = e[i];
        return n < 0 ? n : k;
    }
    vfile_t *f = c->op == CG_OP_FIND || c->op == CG_OP_FINDALL ? NULL : find(c->name);
    int n;
    switch(c->op) {
    case CG_OP_SIZE: return f ? f->size : NONE;
    case CG_OP_READ:
    case CG_OP_READ_PART:
        if(!f) return NONE;
        n = f->size - (c->op == CG_OP_READ ? 0 : c->offset);
        if(n > c->size) n = c->size;
        if(n > 0) memcpy(c->buf, f->d + (c->op == CG_OP_READ ? 0 : c->offset), (size_t)n);
        return n > 0 ? n : 0;
    case CG_OP_FIND:
    case CG_OP_FINDALL: return list(c);
    case CG_OP_DELETE: if(f) drop(f); return 0;
    case CG_OP_MKDIR: return f || make(c->name, true) ? 0 : NONE;
    case CG_OP_WRITE:
        if(!f) f = make(c->name, false);
        if(f) f->size = 0;
        return put(f, 0, c->buf, c->size);
    case CG_OP_CREATE:
        if(!f) f = make(c->name, false);
        if(f) f->size = 0;
        return f ? 0 : NONE;
    case CG_OP_WRITE_PART:
        if(c->offset == 0) {
            if(!f) f = make(c->name, false);
            if(!f) return NONE;
            f->size = 0;
            if(!grow(f, c->total)) return FULL;
            f->size = c->total;
        }
        return put(f, c->offset, c->buf, c->size);
    case CG_OP_WRITE_AT: return put(f, c->offset, c->buf, c->size);
    case CG_OP_RENAME: {
        if(!f || find(c->to)) return NONE;
        int was = (int)strlen(f->name);
        for(int i = 0; i < NFILES; i++) {           /* (a folder: what is in it too) */
            char *s = vf[i].name;
            if(!s || (&vf[i] != f && !(f->folder && (int)strlen(s) > was && s[was] == '\\' && !strncmp(s, c->name, (size_t)was)))) continue;
            char *t = malloc(strlen(s) - (size_t)was + strlen(c->to) + 1);
            if(!t) return FULL;
            strcpy(t, c->to);
            strcat(t, s + was);
            if(&vf[i] != f) { free(s); vf[i].name = t; continue; }
            vf[i].name = t;                         /* (its old name last: c->name may be it) */
        }
        return 0;
    }
    }
    return NONE;
}
static uint32_t held(void)              /* memory the files have: not the app's */
{
    uint32_t n = 0;
    for(int i = 0; i < NFILES; i++) if(vf[i].name) n += (uint32_t)vf[i].room;
    return n;
}

void os_wait_begin(void);               /* keywait.c */

//--- the player --------------------------------------------------------------------------------------------------------------

static struct { char name[9]; uint8_t code; } const keys[] = {
    { "ON", K_ON }, { "HOME", K_HOME }, { "PREVTAB", K_PREVTAB }, { "UP", K_UP }, { "NEXTTAB", K_NEXTTAB }, { "PGUP", K_PGUP },
    { "SETTINGS", K_SETTINGS }, { "BACK", K_BACK }, { "LEFT", K_LEFT }, { "OK", K_OK }, { "RIGHT", K_RIGHT }, { "PGDOWN", K_PGDOWN },
    { "SHIFT", K_SHIFT }, { "ALPHA", K_ALPHA }, { "VARIABLE", K_VARIABLE }, { "DOWN", K_DOWN }, { "CATALOG", K_CATALOG }, { "TOOLS", K_TOOLS },
    { "DEL", K_DEL }, { "DIV", K_DIV }, { "COMMA", K_COMMA }, { "EXP10", K_EXP10 }, { "FORMAT", K_FORMAT }, { "EXE", K_EXE }, { "AC", K_AC },
    { "XTT", K_XTT }, { "FRAC", K_FRAC }, { "SQRT", K_SQRT }, { "POW", K_POW }, { "SQUARE", K_SQUARE }, { "EXP", K_EXP }, { "SIN", K_SIN },
    { "COS", K_COS }, { "TAN", K_TAN }, { "LPAR", K_LPAR }, { "RPAR", K_RPAR }, { "MUL", K_MUL }, { "PLUS", K_PLUS }, { "MINUS", K_MINUS },
};
/* A to Z, then 0 to 9 */
static uint8_t const legend[36] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9,
    K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0,  K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
static int key_of(char c)
{
    c = (char)up(c);
    return c >= 'A' && c <= 'Z' ? legend[c - 'A'] : c >= '0' && c <= '9' ? legend[26 + c - '0'] : c == '.' ? K_DOT : c == '-' ? K_MINUS : -1;
}

enum { END = -10, LOOK = -11, LATE = -12 };
static char const *at;                  /* the next of the check's keys */
static bool typed, alpha_next;          /* in a word: its letters */
static char alpha;                      /* ... ' : ALPHA before each */
static int again, again_key;

static int next(void)
{
    if(again > 0) { again--; return again_key; }
    while(1) {
        if(typed) {
            if(*at && *at != ' ') {
                if(alpha == '\'' && !alpha_next) { alpha_next = true; return K_ALPHA; }
                alpha_next = false;
                return key_of(*at++);
            }
            typed = false;
        }
        while(*at == ' ') at++;
        if(!*at) return END;
        if(*at == '@') { at++; return LOOK; }
        if(*at == '~') { at++; return LATE; }
        if(*at == '"' || *at == '\'') { alpha = *at++; typed = true; continue; }
        if((*at >= '0' && *at <= '9') || *at == '.') { alpha = 0; typed = true; continue; }
        for(unsigned i = 0; i < sizeof keys / sizeof *keys; i++) {
            int n = (int)strlen(keys[i].name);
            if(strncmp(at, keys[i].name, (size_t)n) || (at[n] && at[n] != ' ' && at[n] != '*')) continue;
            at += n;
            if(*at == '*') {
                for(at++; *at >= '0' && *at <= '9'; at++) again = again * 10 + *at - '0';
                again--;
                again_key = keys[i].code;
            }
            return keys[i].code;
        }
        return END;                     /* (no such key: tests/v200selftest.py) */
    }
}

/* the screen as the panel would have it */
#define PX (DWIDTH * DHEIGHT)
static uint16_t const *frame_row(uint16_t *line, int y)
{
    if(!theme_cur) return gint_vram + DWIDTH * y;
    theme_row(line, gint_vram + DWIDTH * y, 0, DWIDTH, y);
    return line;
}
static uint32_t screen_sum(void)
{
    static uint16_t line[DWIDTH];
    uint32_t s = 0x43475354;
    batt_frame();
    if(theme_cur) theme_frame();
    for(int y = 0; y < DHEIGHT; y++) {
        uint16_t const *p = frame_row(line, y);
        for(int x = 0; x < DWIDTH; x += 2) s = ((s << 5 | s >> 27) ^ ((uint32_t)p[x] << 16 | p[x + 1])) * 0x9E3779B1u;
    }
    return s;
}

/* What was drawn, as a PNG in My files: CG100+ opens it itself, and so does a computer. Up to 256 colours as they are, more of them (a
   photo) as 8 x 8 x 4. Each row is its difference from the one above and only runs are packed: 2 to 10 KB a screen */
typedef struct { uint8_t *d; int n, max; uint32_t bits; int nbits; } out_t;
static void byte(out_t *o, int b) { if(o->n < o->max) o->d[o->n] = (uint8_t)b; o->n++; }
static void bits(out_t *o, uint32_t v, int n)       /* the lowest first */
{
    o->bits |= v << o->nbits;
    for(o->nbits += n; o->nbits >= 8; o->nbits -= 8, o->bits >>= 8) byte(o, o->bits & 0xff);
}
static void huff(out_t *o, uint32_t v, int n) { while(n--) bits(o, v >> n & 1, 1); }
static void be32(out_t *o, uint32_t v) { for(int i = 24; i >= 0; i -= 8) byte(o, (int)(v >> i & 0xff)); }
static void run(out_t *o, int v, int n)             /* n of the byte v */
{
    while(n > 0) {
        if(v < 144) huff(o, 0x30u + (uint32_t)v, 8); else huff(o, 0x190u + (uint32_t)v - 144, 9);
        n--;
        while(n >= 3) {
            int len = n > 258 ? 258 : n, l = len - 3, eb = 0, code;
            if(len == 258) code = 285;
            else if(l < 8) code = 257 + l;
            else { while(l >> (eb + 3)) eb++; code = 257 + 4 * eb + (l >> eb); }
            if(code < 280) huff(o, (uint32_t)code - 256, 7); else huff(o, 0xC0u + (uint32_t)code - 280, 8);
            bits(o, (uint32_t)l & ((1u << eb) - 1), eb);
            huff(o, 0, 5);                          /* the byte before */
            n -= len;
        }
    }
}
static int chunk(out_t *o, char const *name) { be32(o, 0); for(int i = 0; i < 4; i++) byte(o, name[i]); return o->n; }
static void chunk_end(out_t *o, int at)
{
    uint32_t c = ~0u, n = (uint32_t)(o->n - at);
    if(o->n > o->max) return;
    for(int i = at - 4; i < o->n; i++) { c ^= o->d[i]; for(int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
    for(int i = 0; i < 4; i++) o->d[at - 8 + i] = (uint8_t)(n >> (24 - 8 * i));
    be32(o, ~c);
}
static uint8_t c332(uint16_t c) { return (uint8_t)(c >> 13 << 5 | (c >> 8 & 7) << 2 | (c >> 3 & 3)); }
static int colour(uint16_t *pal, int *n, uint16_t c)
{
    for(int i = 0; i < *n; i++) if(pal[i] == c) return i;
    if(*n == 256) return -1;
    pal[*n] = c;
    return (*n)++;
}
static bool png(out_t *o)
{
    static uint8_t const head[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    uint16_t *line = malloc(DWIDTH * 2), *pal = malloc(512);
    uint8_t *above = calloc(2, DWIDTH), *row = above + DWIDTH;
    int n = 0;
    bool many = false, ok = line && pal && above;
    for(int y = 0; ok && y < DHEIGHT && !many; y++) {
        uint16_t const *p = frame_row(line, y);
        for(int x = 0; x < DWIDTH && !many; x++) many = !(x && p[x] == p[x - 1]) && colour(pal, &n, p[x]) < 0;
    }
    if(ok) {
        for(unsigned i = 0; i < sizeof head; i++) byte(o, head[i]);
        int at = chunk(o, "IHDR");
        be32(o, DWIDTH); be32(o, DHEIGHT);
        byte(o, 8); byte(o, 3); byte(o, 0); byte(o, 0); byte(o, 0);
        chunk_end(o, at);
        at = chunk(o, "PLTE");
        if(many) n = 256;
        for(int i = 0; i < n; i++) {
            int r = many ? i >> 5 : pal[i] >> 11, g = many ? i >> 2 & 7 : pal[i] >> 5 & 63, b = many ? i & 3 : pal[i] & 31;
            byte(o, r * 255 / (many ? 7 : 31)); byte(o, g * 255 / (many ? 7 : 63)); byte(o, b * 255 / (many ? 3 : 31));
        }
        chunk_end(o, at);
        at = chunk(o, "IDAT");
        byte(o, 0x78); byte(o, 0x01);
        bits(o, 3, 3);                  /* one block, the fixed codes */
        uint32_t a = 1, b = 0;
        int same_n = 0, same_v = 0;
        for(int y = 0; y < DHEIGHT; y++) {
            uint16_t const *p = frame_row(line, y);
            for(int x = 0; x < DWIDTH; x++) row[x] = many ? c332(p[x]) : x && p[x] == p[x - 1] ? row[x - 1] : (uint8_t)colour(pal, &n, p[x]);
            for(int x = -1; x < DWIDTH; x++) {
                int v = x < 0 ? 2 : (uint8_t)(row[x] - above[x]);       /* (2: from the row above) */
                a = (a + (uint32_t)v) % 65521;
                b = (b + a) % 65521;
                if(same_n && v != same_v) { run(o, same_v, same_n); same_n = 0; }
                same_v = v;
                same_n++;
            }
            memcpy(above, row, DWIDTH);
        }
        run(o, same_v, same_n);
        huff(o, 0, 7);
        if(o->nbits) bits(o, 0, 8 - o->nbits);
        be32(o, b << 16 | a);
        chunk_end(o, at);
        chunk_end(o, chunk(o, "IEND"));
    }
    free(line);
    free(pal);
    free(above);
    return ok && o->n <= o->max;
}

static int first_sum(int check)         /* where a check's checksums begin: as many as there are @ before */
{
    int n = 0;
    for(int i = 0; i < check; i++) for(char const *p = st_checks[i].keys; *p; p++) n += *p == '@';
    return n;
}
static int now_at;                      /* the check that runs */
static uint32_t t0;
static uint32_t took;
static uint8_t left;
static bool begun;

#ifdef M2_HOST
void sim_selftest(int what, int check, int look, uint32_t sum);
void sim_selftest_png(int check, int look, void const *d, int n);
static void look(void)
{
    static int n;
    sim_selftest(0, now_at, n, screen_sum());
    out_t o = { malloc(60000), 0, 60000, 0, 0 };
    if(o.d && png(&o)) sim_selftest_png(now_at, n, o.d, o.n);
    free(o.d);
    n++;
}
static void ended(void) { sim_selftest(1, now_at, 0, 0); }
static bool stopped(void) { return false; }
#else
#include "usbflash.h"
void cg_panel_plain(void);
void panel_done(void);
static bool on_200;                     /* OS 02.00 */
static int picture(int number);

static uint32_t expected(int k)
{
    for(int i = 0; on_200 && i < ST_N200; i++) if(st_sums200[i][0] == (uint32_t)k) return st_sums200[i][1];
    return st_sums[k];
}

static void look(void)
{
    st_row_t *r = &st_mark->row[now_at];
    int k = first_sum(now_at) + r->all;
    uint32_t s = screen_sum();
    r->all++;
    if(k < ST_NSUMS && expected(k) == s) { r->good++; return; }
    if(r->first) return;
    r->first = r->all;
    r->drawn = s;
    char t[8];
    if(parts_missed(t, sizeof t)) return;       /* (what isn't installed is not drawn: no fault, no picture) */
    if(st_mark->pictures < ST_PICTURES && picture(st_mark->pictures + 1)) r->picture = ++st_mark->pictures;
}
static void ended(void)
{
    st_row_t *r = &st_mark->row[now_at];
    uint32_t t = took / 10;
    char why[40];
    r->ms10 = t > 65535 ? 65535 : (uint16_t)t;
    elog_flush();
    vfile_t *f = find(ELOG_FILE);
    for(int i = 0; f && i + 3 < f->size; i++) if(!memcmp(f->d + i, "\n== ", 4)) r->errors++;
    r->how = r->good < r->all ? parts_missed(why, sizeof why) ? ST_PART : ST_WRONG : r->errors ? ST_ERROR : ST_GOOD;
    uint32_t n = held();
    r->after = (uint16_t)((st_free() + n) >> 8);
    st_mark->at++;
    st_leave(st_mark->at < st_mark->n ? ST_GO : ST_DONE);
}
/* AC on the calculator itself ends it, and a cable: the check's own keys do not come this way */
static bool stopped(void)
{
    uint8_t rows[12];
    keys_raw(rows);
    if(st_ac || key_in(rows, K_AC)) st_leave(ST_AC);
    if(cg_usb_cable() == 1) st_leave(ST_CABLE);
    return false;
}
#endif

int st_key(int ms)
{
    int k = os_home_forced();
    if(k < 0) k = work_back();
    if(k >= 0) return k;
    if(!begun) {
        begun = true;
        t0 = cg_ms();
#ifndef M2_HOST
        st_mark->row[now_at].before = (uint16_t)((st_free() + held()) >> 8);
#endif
    }
    os_wait_begin();
    while(1) {
        cg_key_looks++;
        stopped();
        k = os_key_handed();
        if(k < 0) k = next();
        if(k == LOOK) { look(); continue; }
        if(k == END) {                  /* out of the app first: the memory it does not give back */
            if(!left) took = cg_ms() - t0;
            if(left++ == 2) ended();
            k = K_HOME;
        }
        if(k == LATE) { if(ms < 0) continue; return -1; }
        m2_blink_key();
        k = os_key_filter(k);
        if(k == K_SWALLOWED) { os_wait_begin(); continue; }
        return k;
    }
}

static void files(int check)
{
    if(!(st_checks[check].files & F_FILES)) return;
    make("My files", true);
    for(unsigned i = 0; i < sizeof st_files / sizeof *st_files; i++) put(make(st_files[i].name, false), 0, st_files[i].d, st_files[i].size);
}

#ifdef M2_HOST
int st_checks_n(void) { return NCHECKS; }
char const *st_title(int i) { return st_checks[i].name; }
void st_host(int check) { now_at = check; files(check); at = st_checks[check].keys; }
#else
static void draw_runs(void);
void st_begin(void)
{
    now_at = st_mark->at;
    on_200 = country_os200();
    memset(&st_mark->row[now_at], 0, sizeof *st_mark->row);
    draw_runs();
    files(now_at);
    at = st_checks[now_at].keys;
}

static void draw_runs(void)
{
    uint16_t const *c = st_mark->colour;
    char t[40];
    for(int i = 0; i < PX; i++) gint_vram[i] = c[0];
    drect(0, 0, DWIDTH - 1, 23, c[2]);
    os_text(10, 3, OSF_MENU, c[3], "Self-test");
    os_text(24, 84, OSF_MENU, c[1], st_checks[now_at].name);
    drect(24, 112, DWIDTH - 25, 123, c[5]);
    drect(24, 112, 24 + (DWIDTH - 49) * (now_at + 1) / st_mark->n, 123, c[4]);
    snprintf(t, sizeof t, "%d of %d", now_at + 1, (int)st_mark->n);
    os_text(24, 134, OSF_MENU, c[1], t);
    os_text(24, 190, OSF_MENU, c[1], "Hold AC: Stop");
    cg_panel_plain();
    panel_done();
    memset(gint_vram, 0, PX * 2);
}

static int picture(int number)
{
    out_t o = { malloc(60000), 0, 60000, 0, 0 };
    bool ok = o.d && png(&o) && st_picture_write(number, o.d, o.n);
    free(o.d);
    return ok;
}
#endif

//--- the pages -----------------------------------------------------------------------------------------------------------------

extern bopti_image_t img_sys_status;
#define LINE_Y 52
#define LINE_H 18
#define LINES ((FR_H - LINE_Y) / LINE_H)

#define ST_MINUTES 2
static void head(void)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Self-test");
}

/* the result: the log's first record from the line after its head to "--" */
static bool result_page(char *log)
{
    char *line[LINES + ST_MAX];
    int n = 0, top = 0;
    char *p = strstr(log, "\n== ");
    if(p) p = strchr(p + 1, '\n');
    while(p && n < (int)(sizeof line / sizeof *line)) {
        *p++ = 0;
        if(!*p || !strncmp(p, "--", 2)) break;
        line[n++] = p;
        p = strchr(p, '\n');
    }
    while(1) {
        head();
        for(int i = 0; i < LINES && top + i < n; i++) os_text(FR_X + 8, FR_Y + LINE_Y + i * LINE_H, OSF_NARROW, OS_BLACK, line[top + i]);
        if(n > LINES) {
            int h = FR_H - LINE_Y - 4, len = h * LINES / n, y = FR_Y + LINE_Y + (h - len) * top / (n - LINES);
            drect(FR_X + LIST_SB_X - 1, y, FR_X + LIST_SB_X + 1, y + len, OS_BLACK);
        }
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_BACK || k == K_LEFT || k == K_EXE || k == K_OK || k == K_AC) return false;
        if(k == K_DOWN && top < n - LINES) top++;
        if(k == K_UP && top > 0) top--;
    }
}
#define LOG_MAX 24576
static bool last_result(void)
{
    char *log = malloc(LOG_MAX);
    int n = log ? st_log_read(log, LOG_MAX - 1) : -1;
    bool home = false;
    if(n > 0) { log[n] = 0; home = result_page(log); }
    free(log);
    return home;
}

static int sel, rows;
static void draw_page(void)
{
    char t[80];
    head();
    os_text(FR_X + 8, FR_Y + LINE_Y, OSF_NARROW, OS_BLACK, "CG100+ presses its own keys in every app, and");
    snprintf(t, sizeof t, "compares %d screens. It takes about %d minutes.", ST_NSUMS, ST_MINUTES);
    os_text(FR_X + 8, FR_Y + LINE_Y + 18, OSF_NARROW, OS_BLACK, t);
    os_text(FR_X + 8, FR_Y + LINE_Y + 36, OSF_NARROW, OS_BLACK, "Nothing of yours is used or changed.");
    snprintf(t, sizeof t, "CG100+ %s %s", ST_VERSION, cg_build_id + 8);
    os_text(FR_X + 8, FR_Y + LINE_Y + 58, OSF_NARROW, OS_BLACK, t);
    for(int i = 0; i < rows; i++) {
        int y = 136 + 24 * i;
        if(sel == i) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 18, FR_Y + y, OSF_MATH, sel == i ? OS_WHITE : OS_BLACK, i ? "Last Result" : "Start");
    }
}

static void start(void)
{
    char const *a = NULL, *b = "";
#ifndef M2_HOST
    char const *v = cg_os_version();
    if(memcmp(v, "02.20.0000", 10) && memcmp(v, "02.00.0000", 10)) { a = "Its screens are for OS 02.20 and"; b = "02.00: not for this calculator's."; }
    else if(!st_can()) { a = "Install CG100+ again with the"; b = "newest Casio Unlocked first."; }
    else if(cg_usb_cable() == 1 || cg_remote_open()) a = "Take the USB cable out first.";
    else if(batt_level == 17 || batt_level == 18) a = "The batteries are too low.";
#endif
    if(!ST_NSUMS) { a = "This CG100+ was built without the"; b = "screens to compare with."; }
    if(a) { popup_message(a, b, draw_page); return; }
#ifndef M2_HOST
    palette_t const *p = theme_pal(theme_cur);
    if(!(st_mark = calloc(1, sizeof *st_mark))) return;
    st_pictures_drop();                 /* the last run's */
    st_mark->n = NCHECKS;
    st_mark->colour[0] = p->bg; st_mark->colour[1] = p->ink; st_mark->colour[2] = p->bar; st_mark->colour[3] = p->bar_ink;
    st_mark->colour[4] = p->accent; st_mark->colour[5] = p->hi;
    st_mark->began = os_rtc_s();
    st_mark->bright = (uint8_t)(os_backlight > 0 ? os_backlight : 0);
    st_mark->batt[0] = (int16_t)os_batlog_adc();
    busy_quiet = true;                  /* as main.c when CG100+ is left */
    settings_flush();
    vars_save_log();
    elog_flush();
    st_leave(ST_GO);
#endif
}

bool st_page(void)
{
    sel = 0;
    rows = 1 + st_log_there();
    while(1) {
        draw_page();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_BACK || k == K_LEFT) return false;
        if(k == K_UP || k == K_DOWN) sel = list_step(k, sel, rows);
        if(k != K_OK && k != K_EXE) continue;
        if(!sel) start();
        else if(last_result()) return true;
    }
}

/* after a run, at CG100+'s next start: the log, and its first lines on the screen */
void st_show(void)
{
#ifndef M2_HOST
    static char const *const what[] = { "not run", "as expected", "another screen", "an error was noted", "a part isn't installed", "CG100+ ended here" };
    char *log = malloc(LOG_MAX), *q = log;
    if(!st_mark || !log) return;
    int good = 0, bad = 0, ran = 0, part = 0;
    for(int i = 0; i < st_mark->n; i++) {
        st_row_t const *r = &st_mark->row[i];
        good += r->good;
        ran += r->how != ST_NOT;
        bad += r->how > ST_GOOD;
        part += r->how == ST_PART;
    }
#define PUT(...) (q += snprintf(q, (size_t)(log + LOG_MAX - q), __VA_ARGS__))
    int y, mo, d;
    uint32_t s = os_rtc_s(), took = s < st_mark->began ? 0 : s - st_mark->began, t = s % 86400;
    elog_date(s / 86400, &y, &mo, &d);
    PUT(ST_LOG_HEAD "\n== %d-%02d-%02d %02d:%02d:%02d selftest\n", y, mo, d, (int)(t / 3600), (int)(t / 60 % 60), (int)(t % 60));
    if(st_mark->state == ST_DONE && !bad && good == ST_NSUMS) PUT("All %d screens are as expected.\n", good);
    else PUT("%d of %d screens are as expected.\n", good, ST_NSUMS);
    if(st_mark->state != ST_DONE) PUT("%s after %d of %d checks.\n", st_mark->state == ST_AC ? "Stopped with AC" : st_mark->state == ST_CABLE ?
        "Stopped by the USB cable" : "CG100+ ended", ran, (int)st_mark->n);
    for(int i = 0; i < st_mark->n; i++) {
        st_row_t const *r = &st_mark->row[i];
        if(r->how <= ST_GOOD || r->how == ST_PART) continue;
        PUT("- %s: ", st_checks[i].name);
        if(r->picture) PUT("Selftest %d\n", r->picture);
        else PUT("%s\n", what[r->how]);
    }
    if(part) PUT("%d %s a part that isn't installed.\n", part, part == 1 ? "check needs" : "checks need");
    if(st_mark->pictures) PUT("What was drawn is in Database, My files.\n");
    PUT("%d min %02d s\nCG100+ %s %s\nOS %.10s\n--\n", (int)(took / 60), (int)(took % 60), ST_VERSION, cg_build_id + 8, cg_os_version());
    PUT("battery %d, then %d; state %d\n", st_mark->batt[0], os_batlog_adc(), st_mark->state);
    PUT("check: result, screens, time, KB free before and after, errors, first wrong screen and its sum\n");
    for(int i = 0; i < st_mark->n && log + LOG_MAX - q > 160; i++) {
        st_row_t const *r = &st_mark->row[i];
        if(r->how == ST_NOT) continue;
        PUT("%d %s: %s, %d/%d, %d.%02d s, %d %d, %d", i + 1, st_checks[i].name, what[r->how], r->good, r->all, r->ms10 / 100, r->ms10 % 100,
            r->before / 4, r->after / 4, r->errors);
        if(r->first) PUT(", %d %08x", r->first, (unsigned)r->drawn);
        PUT("\n");
    }
#undef PUT
    bool kept = st_log_write(log, (int)(q - log));
    result_page(log);
    free(log);
    if(!kept) popup_message("The result was not kept:", "storage is full.", head);
    free(st_mark);
    st_mark = NULL;
#endif
}
