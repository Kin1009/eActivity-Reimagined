/* CG100+: Computer Science's screens (cs.h): the topics, a topic's tools, a tool's form and its result.

   The form and the result are Base-N's tools' of job basen1, now for every topic: blue title, labelled rows, the lit row
   black with the pencil, choices from a popup, Execute; then the answer, a blue "Working" and lines in the letters of what is
   read (V200FONT, readtext.h: three sizes; until then in the small maths font), bits a cell each and tables' columns as wide as they need. UP/DOWN scroll, LEFT/RIGHT move a table wider than the screen, BACK goes
   back to the form with everything still typed in. */
#include "cs.h"
#include "coldstr.h"
#include "basen.h"
#include "osfont.h"
#include "lang.h"
#include "eqapp.h"
#include "catalog.h"
#include "notes.h"
#include "database.h"
#include "theme.h"
#include "readtext.h"
#include "undo.h"
#include "subject.h"
#include "sci.h"
#include "cs_cpp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#ifdef M2_HOST
extern char *getenv(char const *);
#endif

extern bopti_image_t img_sys_status, img_eq_execute;
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);
void keypad_mod_clear(void);
enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };    /* calc.c's */

#define BLUE 0x001f

static cs_topic_t const *const own[] = {
    &cs_basen,
    &cs_boolean, &cs_trace, &cs_algo, &cs_data, &cs_theory, &cs_net, &cs_facts,       /* (compsci.c has them in this order too) */
    CPP_TOPICS,             /* the C++ pages, a topic a chapter (cs_cpp.c) */
};
#define NAQA 8                          /* the topics before those */
#define NOWN (int)(sizeof own / sizeof *own)
/* Another subject on these screens (V200DISC: Discrete, a part of its own) brings its topics with the call that opens it, and
   they go with it: no address of that part may stay here. NULL: Computer Science */
static cs_subject_t const *sub;
#define NTOPICS (sub ? sub->n : NOWN)
#define TOPIC(i) (sub ? sub->topic[i] : own[i])
#define MAXOWN 200                      /* its tools' rows are kept behind ours */
#define MAXTOOLS (MAXOWN + 48)
#define PROG(kind) ((kind) == CF_PROG)
#define LINE(row) ((row) >= 100)
#define TABLE(k) ((k) == L_CELLS || (k) == L_HEADS)

/* A tool's rows as typed: on the heap from its first use, kept while CG100+ runs */
typedef struct { char v[CS_NF][CS_VLEN]; uint8_t c[CS_NF], np; char p[][CS_LLEN]; } state_t;
static state_t *states[MAXTOOLS];
static state_t *S;
static cs_tool_t const *T;
static uint8_t shared[4];               /* the choices that several tools share */
static uint8_t *choice(int i) { return T->f[i].share ? &shared[T->f[i].share] : &S->c[i]; }

static int tool_no(cs_tool_t const *t)
{
    int n = sub ? MAXOWN : 0;
    for(int i = 0; i < NTOPICS; i++) {
        cs_topic_t const *p = TOPIC(i);
        if(t >= p->t && t < p->t + p->n) return n + (int)(t - p->t);
        n += p->n;
    }
    return 0;
}
static bool has_prog(void) { return T->nf && PROG(T->f[T->nf - 1].kind); }

/* values: "a;b;c", the lines of a program split by newlines */
static void fill(char const *s)
{
    for(int i = 0; i < T->nf; i++) {
        char const *e = s ? strchr(s, ';') : NULL;
        int n = !s ? 0 : e ? (int)(e - s) : (int)strlen(s);
        if(PROG(T->f[i].kind)) {
            S->np = 0;
            memset(S->p, 0, CS_LINES * CS_LLEN);
            char const *p = s, *end = s + n;
            while(s && p < end && S->np < CS_LINES) {
                int m = 0;
                while(p + m < end && p[m] != '\n') m++;
                int take = m < CS_LLEN ? m : CS_LLEN - 1;
                memcpy(S->p[S->np], p, take);
                S->p[S->np++][take] = 0;
                p += m + 1;
            }
        }
        else if(T->f[i].kind == CF_CHOICE) *choice(i) = s ? (uint8_t)atoi(s) : 0;
        else if(T->f[i].kind == CF_SHEET) cs_sheet_fill(T->f[i].sheet, s, s ? n : -1);
        else {
            if(n > CS_VLEN - 1) n = CS_VLEN - 1;
            memcpy(S->v[i], s ? s : "", n);
            S->v[i][n] = 0;
        }
        s = e ? e + 1 : NULL;
    }
}
static bool enter_tool(cs_tool_t const *t)
{
    T = t;
    int k = tool_no(t);
    if(!states[k]) {
        states[k] = calloc(1, sizeof(state_t) + (has_prog() ? CS_LINES * CS_LLEN : 0));
        S = states[k];
        if(!S) return false;
        for(int i = 0; i < t->nf; i++) {
            if(t->f[i].kind == CF_CHOICE) S->c[i] = (uint8_t)atoi(t->f[i].def);
            else if(!PROG(t->f[i].kind) && t->f[i].kind != CF_SHEET) snprintf(S->v[i], CS_VLEN, "%s", t->f[i].def);
        }
    }
    S = states[k];
    return true;
}

char const *cs_txt(int i) { return S->v[i]; }
int cs_opt(int i) { return *choice(i); }
char const *cs_page(void) { return T->page; }
int cs_nlines(void) { return S->np; }
char const *cs_line(int k) { return S->p[k]; }

bool cs_int(char const *s, long *v)
{
    while(*s == ' ') s++;
    char const *d = *s == '-' ? s + 1 : s;
    if(*d < '0' || *d > '9' || strlen(d) > 10) return false;
    char *e;
    long long x = strtoll(s, &e, 10);
    while(*e == ' ') e++;
    if(*e || x > 2147483647LL || x < -2147483647LL) return false;
    *v = (long)x;
    return true;
}
int cs_list(char const *s, char (*out)[20], int max)
{
    int n = 0;
    while(*s == ' ') s++;
    if(!*s) return 0;
    while(1) {
        while(*s == ' ') s++;
        int k = (int)strcspn(s, ","), m = k;
        while(m && s[m - 1] == ' ') m--;
        if(n >= max || m > 19) return -1;
        memcpy(out[n], s, m);
        out[n++][m] = 0;
        s += k;
        if(!*s) break;
        s++;
    }
    while(n && !out[n - 1][0]) n--;             /* (a comma at the end) */
    return n;
}

static void opt_text(char const *opts, int k, char *out, int size)
{
    char const *p = opts;
    for(int i = 0; i < k && p; i++) { p = strchr(p, '|'); if(p) p++; }
    if(!p) p = "";
    int n = 0;
    while(p[n] && p[n] != '|' && n < size - 1) { out[n] = p[n] == '\x1f' ? '|' : p[n]; n++; }       /* (\x1f: a | to type) */
    out[n] = 0;
}
static int opt_count(char const *opts)
{
    int n = 1;
    for(char const *p = opts; *p; p++) n += *p == '|';
    return n;
}
static char const *label_of(int i)
{
    char const *l = T->label ? T->label(i) : NULL;
    return l ? l : T->f[i].label;
}
static bool visible(int i) { return !T->shown || T->shown(i); }

//--- The result: its lines, one after another in a block that grows -----------------------------------

/* What the tool wrote stays as it is (ln, src lines of rtext). show_lines() makes the rows on the screen of it (dl), again when the letters'
   size changes: words go to the next row where the row ends, a table's columns are as wide as their widest cell */
#define MAXL 700
#define PITCH 18                        /* the height of a line in the small maths font */
enum { L_BLACK, L_BLUE, L_ANSWER, L_CELLS, L_HEADS, L_PIC, L_FIXED, L_BITS, L_BOLD = 8 };      /* FIXED: a letter a cell (code); BITS: a label, bits a cell each */
typedef struct { uint32_t at; uint8_t kind, high; } line_t;      /* high: L_PIC: its pixels - PITCH; L_BITS: the label's letters */
typedef struct { uint32_t at; uint16_t len, src, w; uint8_t kind, bars, high; bool more; } show_t;     /* len bytes from at; bars: over each other; more: not a line's first;
                                                                                        w: a table's columns in colw */
static char *rtext;
static line_t *ln;
static show_t *dl;
static uint16_t *colw;                  /* the tables' columns: how many, then each one's pixels */
static int text_n, text_size, nl, ln_size, nd, dl_size, ncolw, colw_size;
static bool lost;                       /* no memory for a line */

static void lines_free(void)
{
    free(rtext); free(ln); free(dl); free(colw);
    rtext = NULL; ln = NULL; dl = NULL; colw = NULL;
    text_n = text_size = nl = ln_size = nd = dl_size = ncolw = colw_size = 0;
    lost = false;
}
static int bars_deep(char const *s, int n)
{
    int d = 0, m = 0;
    for(; n-- > 0; s++) { if(*s == 1 && ++d > m) m = d; if(*s == 2) d--; }
    return m;
}
static void put(int kind, char const *s)
{
    int n = (int)strlen(s) + 1;
    if(nl >= MAXL || lost) { lost = true; return; }
    if(text_n + n > text_size) {
        int z = text_size * 2 + 2048 + n;
        char *t = realloc(rtext, z);
        if(!t) { lost = true; return; }
        rtext = t; text_size = z;
    }
    if(nl == ln_size) {
        line_t *l = realloc(ln, (ln_size + 64) * sizeof *l);
        if(!l) { lost = true; return; }
        ln = l; ln_size += 64;
    }
    ln[nl++] = (line_t){ (uint32_t)text_n, (uint8_t)kind, 0 };
    memcpy(rtext + text_n, s, n);
    text_n += n;
}
void cs_put(int kind, char const *s) { put(kind ? kind : L_FIXED, s); }

/* the cells a text takes: bars take none, a two-byte sign one */
static int cells(char const *s, int n)
{
    int c = 0;
    for(int i = 0; i < n; i++) {
        unsigned char u = (unsigned char)s[i];
        if(u == 1 || u == 2) continue;
        if((u == 0xe5 || u == 0xe6) && i + 1 < n) i++;
        c++;
    }
    return c;
}

#define PRINT(kind) do { char b[400]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); put(kind, TR(b)); } while(0)
void cs_say(char const *fmt, ...) { PRINT(L_BLACK); }
void cs_note(char const *fmt, ...) { PRINT(L_BLUE); }
void cs_answer(char const *fmt, ...) { PRINT(L_ANSWER); }
void cs_working(void) { put(L_BLUE | L_BOLD, TR("Working")); }

/* "label" then the bits right-aligned so that column c of every row is the same bit */
void cs_row(char const *lab, char const *bitsx, int width)
{
    char t[2 * CS_LW + 2];
    int k = 0, n = (int)strlen(bitsx), lw = lang_cur && 12 + width <= CS_LW ? 12 : 9;       /* (words of a language are longer) */
    lab = TR(lab);
    if(lw + width > CS_LW) {            /* too wide: the label on a line of its own, the bits from the left */
        if(lab[0]) cs_say("%s", lab);
        lab = "";
        lw = 0;
        if(width > CS_LW) width = CS_LW;
    }
    while(lab[k] && k < CS_LW - 1 && cells(lab, k + 1) < lw) { t[k] = lab[k]; k++; }
    int c = cells(t, k), two = k - c;           /* two: bytes that are no cell of their own (an accent's first) */
    while(k < lw + two) t[k++] = ' ';
    for(int i = n; i < width && k < CS_LW + two; i++) t[k++] = ' ';
    for(int i = 0; i < n && k < CS_LW + two; i++) t[k++] = bitsx[i];
    t[k] = 0;
    int const was = nl;
    put(L_BITS, t);
    if(nl > was) ln[was].high = (uint8_t)lw;
}

//--- Tables: the cells as text, one after another, until the widths are known -------------------------

static char *tb;
static int tb_n, tb_size, tb_cols, tb_cells;
void cs_tab(int cols) { tb_cols = cols; tb_n = tb_cells = 0; }
void cs_cell(char const *fmt, ...)
{
    char b[200];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if(lang_cur && !strchr(fmt, '%')) snprintf(b, sizeof b, "%s", TR(fmt));     /* (a word of ours; what comes through a % is the student's) */
    int n = (int)strlen(b) + 1;
    if(tb_n + n > tb_size) {
        char *t = realloc(tb, tb_size * 2 + 1024 + n);
        if(!t) { lost = true; return; }
        tb = t; tb_size = tb_size * 2 + 1024 + n;
    }
    memcpy(tb + tb_n, b, n);
    tb_n += n;
    tb_cells++;
}
/* a table row's text: the cells centred, | where a line goes down */
void cs_tab_end(void)
{
    if(!tb || !tb_cols) return;
    uint8_t *w = calloc(1, tb_cols);
    if(!w) { lost = true; return; }
    char const *p = tb;
    for(int i = 0; i < tb_cells; i++, p += strlen(p) + 1) {
        int c = cells(p, (int)strlen(p));
        if(c > 200) c = 200;
        if(c > w[i % tb_cols]) w[i % tb_cols] = (uint8_t)c;
    }
    char row[1200];
    int k = 0;
    p = tb;
    for(int i = 0; i < tb_cells; i++, p += strlen(p) + 1) {
        int c = i % tb_cols, n = (int)strlen(p), pad = w[c] - cells(p, n);
        if(!c) { k = 0; row[k++] = '\6'; }
        if(k + n + pad + 3 < (int)sizeof row) {
            for(int j = 0; j < pad / 2; j++) row[k++] = ' ';
            memcpy(row + k, p, n);
            k += n;
            for(int j = 0; j < pad - pad / 2; j++) row[k++] = ' ';
            row[k++] = '\6';
        }
        if(c == tb_cols - 1) { row[k] = 0; put(i < tb_cols ? L_HEADS : L_CELLS, row); }
    }
    free(w);
    free(tb);
    tb = NULL;
    tb_n = tb_size = tb_cells = 0;
}

//--- Drawings: their lines, boxes and words as text in one line of the result, drawn when it is on show --

static char *pic;
static int pic_n, pic_size, pic_h;
static void pic_add(char const *s)
{
    int n = (int)strlen(s);
    if(pic_n + n + 1 > pic_size) {
        char *t = realloc(pic, pic_size * 2 + 1024 + n);
        if(!t) { lost = true; return; }
        pic = t; pic_size = pic_size * 2 + 1024 + n;
    }
    memcpy(pic + pic_n, s, n + 1);
    pic_n += n;
}
void cs_pic(int h) { pic_n = 0; pic_h = h < PITCH ? PITCH : h > 270 ? 270 : h; pic_add(" "); }
void cs_pline(int x0, int y0, int x1, int y1, int c) { char b[60]; snprintf(b, sizeof b, "l%d,%d,%d,%d,%d;", x0, y0, x1, y1, c); pic_add(b); }
void cs_prect(int x0, int y0, int x1, int y1, int c) { char b[60]; snprintf(b, sizeof b, "r%d,%d,%d,%d,%d;", x0, y0, x1, y1, c); pic_add(b); }
void cs_ptext(int x, int y, int c, char const *fmt, ...)
{
    char b[100], t[60];
    va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    snprintf(b, sizeof b, "t%d,%d,%d,%s;", x, y, c, t);
    pic_add(b);
}
void cs_pic_end(void)
{
    if(!pic) return;
    int was = nl;
    put(L_PIC, pic);
    if(nl > was) ln[was].high = (uint8_t)(pic_h - PITCH);
    free(pic);
    pic = NULL;
    pic_n = pic_size = 0;
}

static void *mem[24];
static int nmem;
void *cs_mem(int size)
{
    void *p = nmem < (int)(sizeof mem / sizeof *mem) ? calloc(1, size) : NULL;
    if(p) mem[nmem++] = p;
    else cs_err("Not enough memory", "Try a shorter question");
    return p;
}
static void mem_free(void) { while(nmem) free(mem[--nmem]); }

//--- Drawing ------------------------------------------------------------------------------------------

#define ROW0 48
#define VIS 7                           /* rows 48..215 */

static void draw_sign(int x, int y, int which, uint16_t c)       /* the signs of cs.h: Casio's, but infinity (its small font has none) */
{
    static uint16_t const inf[6] = { 0x0cc, 0x132, 0x221, 0x221, 0x132, 0x0cc };
    if(which != 7) { bn_small_text(x, y, which == 3 ? "\xe6\xd1" : which == 4 ? "\xe6\xaa" : "\xe6\xa5", c); return; }
    for(int j = 0; j < 6; j++) for(int i = 0; i < 10; i++)
        if(inf[j] >> (9 - i) & 1) eq_bar(x + i, y + 6 + j, x + i, y + 6 + j, c);
}
/* text in the small maths font, a letter every 10 pixels, with the signs and bars of cs.h (drawings, code, a form's long values); the x after it.
   x1: nothing is drawn from there on */
static int draw_text(int x, int y, char const *s, int n, uint16_t c, int x1)
{
    int from[8], d = 0, deep = bars_deep(s, n);
    for(char const *e = s + n; s < e; s++) {
        unsigned char u = (unsigned char)*s;
        if(u == 1) { if(d < 8) from[d] = x; d++; continue; }
        if(u == 2) {
            if(--d < 0) d = 0;
            /* the outermost bar the highest */
            if(d < 8) { int lv = deep - d;
                        if(from[d] >= 0 && from[d] < x1) eq_bar(from[d] + 1, y + 2 - 3 * lv, (x < x1 ? x : x1) - 2, y + 2 - 3 * lv, c); }
            continue;
        }
        bool two = (u == 0xe5 || u == 0xe6) && s + 1 < e;
        if(x >= 0 && x + 9 < x1) {
            if((u >= 3 && u <= 5) || u == 7) draw_sign(x, y, u, c);
            else { char one[3] = { (char)u, two ? s[1] : 0, 0 }; bn_small_text(x, y, one, c); }
        }
        if(two) s++;
        x += 10;
    }
    return x;
}
/* V200FONT: the same in the letters of readtext.h: n bytes at s, y the row's top; the pixels it takes. x1 < 0: only that */
static int read_text(int x, int y, char const *s, int n, uint16_t c, int x1, bool bold)
{
    int const x0 = x, deep = bars_deep(s, n);
    int from[8], d = 0;
    char t[124];
    for(char const *e = s + n; s < e; ) {
        unsigned char u = (unsigned char)*s;
        if(u == 1) { if(d < 8) from[d] = x; d++; s++; continue; }
        if(u == 2) {
            s++;
            if(--d < 0) d = 0;
            else if(d < 8 && x1 >= 0 && from[d] < x1) { int by = y - 3 * (deep - d - 1);      /* (a capital begins two rows down in every size) */ eq_bar(from[d] + (from[d] == x0), by, (x < x1 ? x : x1) - 2, by, c); }
            continue;
        }
        int k = 0;                      /* up to the next bar: the signs are characters too */
        while(s < e && (unsigned char)*s > 2 && k < (int)sizeof t - 3) {
            u = (unsigned char)*s++;
            if((u >= 3 && u <= 5) || u == 7) { t[k++] = u == 7 ? '\x7f' : '\xe6'; t[k++] = u == 3 ? '\xd1' : u == 4 ? '\xaa' : u == 5 ? '\xa5' : '\x53'; continue; }
            t[k++] = (char)u;
            if((u >= 0xe5 || u == 0x7f) && s < e) t[k++] = *s++;
        }
        t[k] = 0;
        int const w = rt_width(t, bold);
        if(x1 >= 0 && x > -400 && x < x1) rt_text(FR_X + x, FR_Y + y, c, t, bold);
        x += w;
    }
    return x - x0;
}
static void draw_pic(int y, char const *s)
{
    static uint16_t const col[6] = { OS_BLACK, BLUE, 0xf800, 0x0480, 0x9cd3, 0xbefc };
    while(*s) {
        char what = *s++;
        if(what != 'l' && what != 'r' && what != 't') continue;
        int v[5] = { 0 }, n = what == 't' ? 3 : 5;
        for(int i = 0; i < n; i++) { char *e; v[i] = (int)strtol(s, &e, 10); s = e + (*e == ',' || *e == ';'); }
        if(what == 'r') { eq_bar(v[0] + 4, y + v[1], v[2] + 4, y + v[3], col[v[4] % 6]); continue; }
        if(what == 'l') {
            int x0 = v[0], y0 = v[1], dx = abs(v[2] - x0), dy = -abs(v[3] - y0), sx = x0 < v[2] ? 1 : -1, sy = y0 < v[3] ? 1 : -1, e = dx + dy;
            if(!dx || !dy) { eq_bar((x0 < v[2] ? x0 : v[2]) + 4, y + (y0 < v[3] ? y0 : v[3]), (x0 < v[2] ? v[2] : x0) + 4, y + (y0 < v[3] ? v[3] : y0), col[v[4] % 6]); continue; }
            while(1) {
                eq_bar(x0 + 4, y + y0, x0 + 4, y + y0, col[v[4] % 6]);
                if(x0 == v[2] && y0 == v[3]) break;
                int e2 = 2 * e;
                if(e2 >= dy) { e += dy; x0 += sx; }
                if(e2 <= dx) { e += dx; y0 += sy; }
            }
            continue;
        }
        char t[60];
        int k = 0;
        while(*s && *s != ';') { if(k < (int)sizeof t - 1) t[k++] = *s; s++; }
        if(*s) s++;
        t[k] = 0;
        if(y + v[1] < FR_H) draw_text(v[0] + 4, y + v[1], t, k, col[v[2] % 6], at_right(380));
    }
}
#ifdef M2_HOST
/* for the tests: a bar as ~( ), the signs as letters */
static void log_line(FILE *f, char const *s, int n)
{
    for(char const *e = s + n; s < e; s++) switch(*s) {
        case 1: fputs("~(", f); break;
        case 2: fputc(')', f); break;
        case 3: fputc('^', f); break;
        case 4: fputc('.', f); break;
        case 5: fputc('_', f); break;
        case 6: fputc('|', f); break;
        case 7: fputs("inf", f); break;
        case 0x10: fputs("<=", f); break;
        case 0x12: fputs(">=", f); break;
        default:
            if((unsigned char)*s == 0xe6 && s[1] && (unsigned char)s[1] == 0x91) { fputs("->", f); s++; }
            else fputc(*s, f);
    }
    fputc('\n', f);
}
#endif

static void (*err_behind)(void);
bool cs_err(char const *l1, char const *l2)
{
    lines_free();
    if(err_behind) popup_message(l1, l2, err_behind);
#ifdef M2_HOST
    else fprintf(stderr, "ERROR %s%s%s\n", l1, l2 ? " " : "", l2 ? l2 : "");
#endif
    return false;
}

static void status(void)
{
    os_clear();
    os_status(&img_sys_status);
    keypad_mod_icon(FR_X + 16, FR_Y);
}
static void pencil(int y)
{
    static uint16_t const pr[15] = { 0x0018, 0x003c, 0x001e, 0x00ce, 0x01e4, 0x03f0, 0x07f0,
        0x0fe0, 0x1fc0, 0x3f80, 0x7f00, 0xfe00, 0xfc00, 0xf800, 0xf000 };
    for(int j = 0; j < 15; j++)
        for(int i = 0; i < 15; i++)
            if((pr[j] >> (15 - i)) & 1) eq_bar(at_right(362 + i), y + 4 + j, at_right(362 + i), y + 4 + j, OS_WHITE);
}
static void side_bar(int from, int shown, int all)               /* as the Equation forms' */
{
    int track = at_bottom(214) - ROW0;
    int y0 = ROW0 + track * from / all, y1 = ROW0 + track * (from + shown) / all - 1;
    eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
    eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
}

/* the rows on show: the visible fields, a program's lines (100 +), Execute (-1) */
static int rows[CS_NF + CS_LINES + 1], nrows, line, top;
static bool fresh;                      /* the lit row's next typed key replaces its value */
static void list_rows(void)
{
    nrows = 0;
    for(int i = 0; i < T->nf; i++) {
        if(!visible(i)) continue;
        if(!PROG(T->f[i].kind)) { rows[nrows++] = i; continue; }
        int n = S->np < CS_LINES ? S->np + 1 : CS_LINES;
        for(int j = 0; j < n; j++) rows[nrows++] = 100 + j;
    }
    rows[nrows++] = -1;
    if(line >= nrows) line = nrows - 1;
}
static char *value(int r) { return LINE(r) ? S->p[r - 100] : S->v[r]; }
static int kind_of(int r) { return LINE(r) ? CF_PROG : T->f[r].kind; }

static void draw_form(void)
{
    list_rows();
    status();
    eq_title(T->title);
    if(T->hint) {
        int w = os_text_width(OSF_MENU, T->hint), x = at_right(374) - w;
        if(x > os_text_width(OSF_MATH, T->title) + 8) eq_put(x, 27, OSF_MENU, BLUE, T->hint);
    }
    bool sb = nrows > VIS;
    if(line < top) top = line;
    if(line >= top + VIS) top = line - VIS + 1;
    if(top > nrows - VIS) top = sb ? nrows - VIS : 0;
    for(int r = top, y = ROW0; r < nrows && page_row(y, 24, ROW0, TO_PAGE); r++, y += 24, page_row_end()) {
        int i = rows[r];
        bool lit = r == line;
        if(i < 0) {
            dsubimage(FR_X + at_right(289) - (sb ? 6 : 0), FR_Y + y, &img_eq_execute, 0, lit ? 24 : 0, 90, 24, DIMAGE_NONE);
            continue;
        }
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) eq_bar(0, y, list_end(sb), y + 23, OS_BLACK);     /* V101FIX (the scrollbar is the results') */
        int x, kind = kind_of(i);
        if(PROG(kind)) {
            char t[8];
            snprintf(t, sizeof t, "%d", i - 100 + 1);
            eq_put(i - 100 < 9 ? 14 : 4, y + 3, OSF_MENU, lit ? OS_WHITE : BLUE, t);
            x = 36;
        }
        else x = eq_put(18, y, OSF_MATH, fg, label_of(i));
        if(kind == CF_CHOICE) {
            char t[48];
            char const *l = label_of(i);
            opt_text(T->f[i].opts, *choice(i), t, sizeof t);
            if(l[0] && l[strlen(l) - 1] != '=') x += 6;
            eq_put(x + 6, y + 3, OSF_MENU, fg, t);
        }
        else if(kind == CF_SHEET) {
            char t[48];
            cs_sheet_text(T->f[i].sheet, t, sizeof t);
            eq_put(x + 6, y + 3, OSF_MENU, fg, t);
        }
        else {
            char const *v = value(i);
            char shown[2 * CS_VLEN + 40];
            if(kind == CF_BOOL) { cs_bool_show(v, shown, sizeof shown); v = shown; }
            int room = at_right(358) - x, len = (int)strlen(v), n = cells(v, len);
            bool big = 18 * n <= room && kind < CF_WORD;
            if(big) eq_put(x, y, OSF_MATH, fg, v);
            else {                      /* too long for the big font: the small one, its end if need be */
                int fit = room / 10;
                char const *s = v;
                if(n > fit && kind != CF_BOOL) s = v + n - fit;
                draw_text(x - (n > fit && kind == CF_BOOL ? 10 * (n - fit) : 0), y + 4, s, (int)strlen(s), fg, at_right(360));
            }
            if(lit && !fresh) {         /* typing: the cursor after the value */
                int w = big ? 18 * n : 10 * (n < room / 10 ? n : room / 10);
                eq_bar(x + w, y + 2, x + w + 1, y + 21, fg);
            }
        }
        if(lit) pencil(y);
    }
    if(sb) side_bar(top, VIS, nrows);
}

static int rtop, rx;                    /* the place in the page (os.h, read_page_t); a table's pixels off to the left */
static int height(int i) { return dl[i].high; }
#define RIGHT at_right(374)             /* text ends before it */
#define PAD 5                           /* beside a cell's text */
#define INDENT 12                       /* a line's second row and on */

static void show_add(show_t s)
{
    if(nd == dl_size) {
        show_t *d = realloc(dl, (dl_size + 64) * sizeof *d);
        if(!d) { lost = true; return; }
        dl = d; dl_size += 64;
    }
    int const k = s.kind & 7;
    s.bars = (uint8_t)bars_deep(rtext + s.at, s.len);
    s.high = (uint8_t)(k == L_PIC ? PITCH + ln[s.src].high : (k == L_FIXED ? PITCH : rt_high() + TABLE(k)) + 3 * s.bars);
    dl[nd++] = s;
}
static int char_len(char const *s) { return ((unsigned char)*s >= 0xe5 || *s == 0x7f) && s[1] ? 2 : 1; }
/* line i's words in rows as wide as the page */
static void show_words(int i)
{
    char const *s = rtext + ln[i].at;
    int const k = ln[i].kind & 7;
    bool const bold = rt_sized() && (k == L_ANSWER || (ln[i].kind & L_BOLD));
    int const room = (k == L_ANSWER ? at_right(370) : RIGHT) - 4;       /* (V1SMALL: an answer's, as it was) */
    int n = (int)strlen(s), at = 0;
    bool more = false;
    do {
        int const wide = room - (more ? INDENT : 0);
        int take = 0, x = 0, blanks = 0;
        while(at + take < n) {          /* a word more, with the blanks before it */
            int e = at + take;
            while(e < n && s[e] == ' ') e++;
            blanks = e - at - take;
            while(e < n && s[e] != ' ') e++;
            int const w = read_text(0, 0, s + at + take, e - at - take, 0, -1, bold);
            if(x + w > wide) break;
            x += w;
            take = e - at;
        }
        if(!take) {                     /* one word wider than the row: as much of it as there is room for */
            take = blanks;
            while(at + take < n) {
                int const m = char_len(s + at + take);
                if(read_text(0, 0, s + at, take + m, 0, -1, bold) > wide && take > blanks) break;
                take += m;
            }
        }
        show_add((show_t){ .at = ln[i].at + at, .len = (uint16_t)take, .src = (uint16_t)i, .kind = ln[i].kind, .more = more });
        at += take;
        while(at < n && s[at] == ' ') at++;
        more = true;
    } while(at < n);
}
/* the next cell of a table's row: its text without the blanks round it; false: no more */
static bool next_cell(char const **p, char const **s, int *n)
{
    char const *a = *p;
    if(*a == 6) a++;
    if(!*a) return false;
    char const *e = a;
    while(*e && *e != 6) e++;
    *p = e;
    while(a < e && *a == ' ') a++;
    while(e > a && e[-1] == ' ' && !(e - a > 1 && (unsigned char)e[-2] >= 0xe5)) e--;
    *s = a;
    *n = (int)(e - a);
    return true;
}
/* the table from line i on; the line after it */
static int show_table(int i)
{
    int j = i, cols = 0, n;
    char const *p = rtext + ln[i].at, *s;
    while(next_cell(&p, &s, &n)) cols++;
    if(ncolw + cols + 1 > colw_size) {
        uint16_t *w = realloc(colw, (colw_size + cols + 65) * sizeof *w);
        if(!w) { lost = true; return nl; }
        colw = w; colw_size += cols + 65;
    }
    uint16_t *w = colw + ncolw;
    memset(w, 0, (cols + 1) * sizeof *w);
    w[0] = (uint16_t)cols;
    do {
        p = rtext + ln[j].at;
        for(int c = 0; c < cols && next_cell(&p, &s, &n); c++) {
            int const x = read_text(0, 0, s, n, 0, -1, false) + 2 * PAD + 1;
            if(x > w[c + 1]) w[c + 1] = (uint16_t)x;
        }
        show_add((show_t){ .at = ln[j].at, .len = (uint16_t)strlen(rtext + ln[j].at), .src = (uint16_t)j, .kind = ln[j].kind, .w = (uint16_t)ncolw });
        j++;
    } while(j < nl && (ln[j].kind & 7) == L_CELLS);
    ncolw += cols + 1;
    return j;
}
static void show_lines(void)
{
    rt_page();
    nd = ncolw = 0;
    for(int i = 0; i < nl; ) {
        int const k = ln[i].kind & 7;
        if(TABLE(k)) { i = show_table(i); continue; }
        if(k == L_PIC || k == L_FIXED || k == L_BITS) show_add((show_t){ .at = ln[i].at, .len = (uint16_t)strlen(rtext + ln[i].at), .src = (uint16_t)i, .kind = ln[i].kind });
        else show_words(i);
        i++;
    }
}
static int table_wide(show_t const *d) { int w = 1; for(int c = 1; c <= colw[d->w]; c++) w += colw[d->w + c]; return w; }
static int wide(void)                   /* the widest table's pixels */
{
    int w = 0;
    for(int i = 0; i < nd; i++) if(TABLE(dl[i].kind & 7) && (!i || dl[i].w != dl[i - 1].w || !TABLE(dl[i - 1].kind & 7))) { int const t = table_wide(&dl[i]); if(t > w) w = t; }
    return w;
}

/* (a table wider than the screen: the title stays, with the arrows that say so) */
static read_page_t res_page(void) { return (read_page_t){ nd, ROW0, FR_H, height, wide() > RIGHT - 4 }; }

/* a label, then bits, each in a cell so that a column is the same bit in every row */
static void draw_bits(int y, show_t const *d)
{
    char const *s = rtext + d->at;
    int lab = ln[d->src].high, n = lab, cell = 10;
    while(n && s[n - 1] == ' ') n--;
    read_text(4, y, s, n, OS_BLACK, RIGHT, false);
    if(4 + 10 * lab + 12 * (d->len - lab) <= RIGHT) while(cell < 12 && rt_width("0", false) > cell) cell++;
    for(int i = lab, x = 4 + 10 * lab; i < d->len; i++, x += cell) {
        char const one[2] = { s[i], 0 };
        int const w = rt_width(one, false);
        if(*one == ' ') continue;
        if(w > cell + 1) bn_small_text(x, y + (rt_high() - 16) / 2, one, OS_BLACK);
        else rt_text(FR_X + x + (cell - w) / 2, FR_Y + y, OS_BLACK, one, false);
    }
}
static void draw_cells(int y, int i, bool first)
{
    show_t const *d = &dl[i];
    int const h = d->high, k = d->kind & 7;
    uint16_t const *w = colw + d->w;
    char const *p = rtext + d->at, *s;
    int x = 4 - rx, n, end = x + table_wide(d) - 1, e = end < RIGHT ? end : RIGHT - 1, b = x < 4 ? 4 : x;
    if(x >= 4) eq_bar(x, y, x, y + h - 1, OS_BLACK);
    for(int c = 1; c <= w[0]; c++) {
        if(next_cell(&p, &s, &n)) {
            int const tw = read_text(0, 0, s, n, 0, -1, false), tx = x + (w[c] + 1 - tw) / 2;
            /* (one that the page's edge goes through: not drawn, as a letter there never was) */
            if(tx >= 2 && tx + tw <= RIGHT + 6) read_text(tx, y + 3 * d->bars, s, n, k == L_HEADS ? BLUE : OS_BLACK, RIGHT + 6, false);
            else if(tx < RIGHT && tx + tw > 4) {
                int cx = tx;
                for(int q = 0; q < n; ) {
                    int m = (unsigned char)s[q] < 3 ? 1 : char_len(s + q), cw = read_text(0, 0, s + q, m, 0, -1, false);
                    if(cx >= 4 && cx + cw <= RIGHT) read_text(cx, y + 3 * d->bars, s + q, m, k == L_HEADS ? BLUE : OS_BLACK, RIGHT, false);
                    cx += cw;
                    q += m;
                }
            }
        }
        x += w[c];
        if(x >= 4 && x < RIGHT) eq_bar(x, y, x, y + h - 1, OS_BLACK);
    }
    if(k == L_HEADS || first) eq_bar(b, y, e, y, OS_BLACK);
    eq_bar(b, y + h - (k == L_HEADS ? 2 : 1), e, y + h - 1, k == L_HEADS ? OS_BLACK : 0xad55);
    if(i + 1 == nd || (dl[i + 1].kind & 7) != L_CELLS) eq_bar(b, y + h - 1, e, y + h - 1, OS_BLACK);
}

static void draw_result(void)
{
    rt_page();
    status();
    read_page_t const pg = res_page();
    int const w = wide(), room = RIGHT - 4;
    if(!rtop || pg.stays) eq_title(T->title);
    if(rx > w - room) rx = w - room;
    if(rx < 0) rx = 0;
    int const i0 = read_line(&pg, rtop), y0 = read_y(&pg, rtop);
    for(int i = i0, y = y0; i < nd && page_row(y, height(i), y0, TO_PAGE); y += height(i), i++, page_row_end()) {
        show_t const *d = &dl[i];
        char const *s = rtext + d->at;
        int const k = d->kind & 7;
        if(k == L_PIC) draw_pic(y, s);
        else if(k == L_FIXED) draw_text(4, y + 2 + 3 * d->bars, s, d->len, OS_BLACK, RIGHT);
        else if(k == L_BITS) draw_bits(y, d);
        else if(TABLE(k)) draw_cells(y, i, i == i0);
        else read_text(4 + (d->more ? INDENT : 0), y + 3 * d->bars, s, d->len, k == L_BLUE ? BLUE : OS_BLACK, RIGHT, rt_sized() && (k == L_ANSWER || (d->kind & L_BOLD)));
#ifdef M2_HOST
        if(getenv("SIM_TEXTLOG")) { fprintf(stderr, d->more ? "BNLINE   " : "BNLINE "); log_line(stderr, s, d->len); }
#endif
    }
    if(rx > 0) eq_put(at_right(344), 27, OSF_MENU, BLUE, "<");
    if(rx < w - room) eq_put(at_right(360), 27, OSF_MENU, BLUE, ">");
    read_bar(&pg, rtop);
    rt_sign();
}
/* the place in the text that is at the top (0: the title), and back to one */
static int show_place(void)
{
    read_page_t const pg = res_page();
    int const i = read_line(&pg, rtop);
    return rtop && i < nd ? (int)dl[i].at + 1 : 0;
}
static void show_from(uint32_t at)
{
    if(!at) { rtop = 0; return; }
    int j = nd - 1;
    while(j > 0 && dl[j].at + 1 > at) j--;
    read_page_t const pg = res_page();
    rtop = pg.stays ? j : j + 1;
    if(rtop > read_last(&pg)) rtop = read_last(&pg);
}
/* V200FONT: other letters: the line at the top stays there */
static void show_again(void)
{
    uint32_t const at = (uint32_t)rt_hold(show_place());
    show_lines();
    show_from(at);
}

//--- Keys ---------------------------------------------------------------------------------------------

/* the key typed into a row: a character, or 0 */
static char typed_char(int k, int mod, int kind)
{
    bool letters = kind >= CF_WORD;
    if(mod == MOD_ALPHA || mod == MOD_ALOCK) {
        static int const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN,
            K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
        if(!letters) return 0;
        for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
        if(k == K_DOT) return ' ';
        return 0;
    }
    if(mod != MOD_NONE) return 0;
    static int const digit[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for(int i = 0; i < 10; i++) if(digit[i] == k) return (char)('0' + i);
    switch(k) {
    case K_XTT: return 'A';
    case K_FRAC: return 'B';
    case K_SQRT: return 'C';
    case K_POW: return 'D';
    case K_SQUARE: return 'E';
    case K_EXP: return 'F';
    case K_MINUS: return '-';
    case K_DOT: return kind == CF_BOOL ? '*' : '.';
    case K_PLUS: return letters ? '+' : 0;
    case K_MUL: return letters ? '*' : 0;
    case K_DIV: return letters ? '/' : 0;
    case K_LPAR: return letters ? '(' : 0;
    case K_RPAR: return letters ? ')' : 0;
    case K_COMMA: return letters ? ',' : 0;
    }
    return 0;
}
char cs_typed_char(int k, int mod, int kind) { return typed_char(k, mod, kind); }
static void step(void);
static void add_text(int r, char const *s)
{
    char *v = value(r);
    step();
    int max = (LINE(r) ? CS_LLEN : CS_VLEN) - 1, n = fresh ? 0 : (int)strlen(v);
    fresh = false;
    while(*s && n < max) v[n++] = *s++;
    v[n] = 0;
    if(LINE(r) && r - 100 == S->np && n) S->np++;
}
/* a program loses line j */
static void drop_line(int j)
{
    if(j >= S->np) return;
    memmove(S->p[j], S->p[j + 1], (size_t)(S->np - 1 - j) * CS_LLEN);
    S->p[--S->np][0] = 0;
}
static bool execute(void)
{
    lines_free();
    rtop = rx = 0;
    err_behind = draw_form;
    bool ok = T->run();
    if(ok && lost) cs_note("(no room for the rest)");
    err_behind = NULL;
    mem_free();
    if(ok) show_lines();
    key_wait_release();
    return ok && nl;
}
/* OK on a typed row: what goes in it, from a list */
static void pick_word(int r)
{
    static char w[32][24];
    popitem_t it[32];
    int n = opt_count(T->words);
    for(int j = 0; j < n && j < 32; j++) {
        char t[48];
        opt_text(T->words, j, t, sizeof t);
        char *e = strchr(t + 1, '\t');              /* "shown TAB typed" */
        if(e) *e = 0;
        snprintf(w[j], sizeof w[j], "%s", t);
        it[j] = (popitem_t){ w[j], NULL, 0 };
    }
    static int sel;
    int p = popup_list("Insert", it, n, sel < n ? sel : 0, draw_form);
    if(p < 0) return;
    sel = p;
    char t[48];
    opt_text(T->words, p, t, sizeof t);
    char *e = strchr(t + 1, '\t');
    add_text(r, e ? e + 1 : t);
}
/* CRITSUBJECTSFIX: SHIFT BACK, SHIFT OK in a form (undo.h): what a row held before it was typed over or deleted, an example, Clear All.
   One step is all that is typed in a row until another one is lit (stepped) */
static bool stepped;
static int state_bytes(void) { return (int)sizeof(state_t) + (has_prog() ? CS_LINES * CS_LLEN : 0); }
static void *f_snap(int *size)
{
    int n = 1 + (int)sizeof shared + state_bytes();
    for(int i = 0; i < T->nf; i++) if(T->f[i].kind == CF_SHEET) n += cs_sheet_bytes(T->f[i].sheet);
    uint8_t *p = malloc(n), *o = p;
    if(!p) return NULL;
    *size = n;
    *o++ = (uint8_t)line;
    memcpy(o, shared, sizeof shared); o += sizeof shared;
    memcpy(o, S, state_bytes()); o += state_bytes();
    for(int i = 0; i < T->nf; i++) if(T->f[i].kind == CF_SHEET) { cs_sheet_save(T->f[i].sheet, o); o += cs_sheet_bytes(T->f[i].sheet); }
    return p;
}
static void f_put(void const *d, int size)
{
    uint8_t const *o = d;
    (void)size;
    line = *o++;
    memcpy(shared, o, sizeof shared); o += sizeof shared;
    memcpy(S, o, state_bytes()); o += state_bytes();
    for(int i = 0; i < T->nf; i++) if(T->f[i].kind == CF_SHEET) { cs_sheet_load(T->f[i].sheet, o); o += cs_sheet_bytes(T->f[i].sheet); }
    list_rows();
    fresh = rows[line] < 100;
    stepped = false;
}
static undo_grid_t const f_undo = { f_snap, f_put, 1 };
static void step(void) { if(!stepped) undo_grid_save(&f_undo); stepped = true; }

static bool find_here(bool result);
static bool topic_here(note_hit_t *h);
static bool form_tools(void)               /* true: HOME */
{
    popitem_t it[6];
    int act[6], n = 0, r = rows[line];
    note_hit_t topic;
    if(T->example) { it[n] = (popitem_t){ "Example", NULL, 0 }; act[n++] = 0; }
    if(LINE(r)) {
        it[n] = (popitem_t){ "Insert Line", NULL, 0 }; act[n++] = 1;
        it[n] = (popitem_t){ "Delete Line", NULL, 0 }; act[n++] = 2;
    }
    it[n] = (popitem_t){ "Clear All", NULL, 0 }; act[n++] = 3;
    if(notes_lead(false, T->name, &topic)) { it[n] = (popitem_t){ "Topic Notes", NULL, 0 }; act[n++] = 5; }
    it[n] = (popitem_t){ "Search", NULL, 0 }; act[n++] = 4;
    int p = popup_list("TOOLS", it, n, 0, draw_form);
    if(p < 0 || (act[p] == 3 && !popup_clear_all(draw_form))) return false;
    if(act[p] == 4) { draw_form(); return find_here(false); }
    if(act[p] == 5) return topic_here(&topic);
    stepped = false;
    step();
    stepped = false;
    if(act[p] == 0) { fill(T->example); line = top = 0; fresh = true; }
    if(act[p] == 1 && S->np < CS_LINES && r - 100 < S->np) {
        memmove(S->p[r - 99], S->p[r - 100], (size_t)(S->np - (r - 100)) * CS_LLEN);
        S->p[r - 100][0] = 0;
        S->np++;
        fresh = false;
    }
    if(act[p] == 2) drop_line(r - 100);
    if(act[p] == 3) {
        for(int i = 0; i < T->nf; i++) {
            if(PROG(T->f[i].kind)) { S->np = 0; memset(S->p, 0, CS_LINES * CS_LLEN); }
            else if(T->f[i].kind == CF_CHOICE) *choice(i) = (uint8_t)atoi(T->f[i].def);
            else if(T->f[i].kind == CF_SHEET) cs_sheet_fill(T->f[i].sheet, NULL, -1);
            else snprintf(S->v[i], CS_VLEN, "%s", T->f[i].def);
        }
        line = top = 0;
        fresh = true;
    }
    return false;
}

/* CRITSUBJECTSFIX: SHIFT 0 on a result: its answers, and the value of the one picked (calc.c, clip_value) */
static bool clip_row(int i, popitem_t *it, expr_t *out)
{
    if(i < 0 || i >= nl || (ln[i].kind & 7) != L_ANSWER) return false;
    char const *s = rtext + ln[i].at;
    if(!clip_value(s, out)) return false;
    *it = (popitem_t){ s, NULL, 0 };
    return true;
}

/* a tool's screens; true: HOME */
static int go_line = -1;                /* V200SUBJSEARCH: the line of a page of facts to begin at */
static bool run_form(void)
{
    line = top = 0;
    fresh = true;
    bool result = !T->nf && execute(), home = false, locked = false;
    if(result && go_line > 0 && go_line < nl) show_from(ln[go_line].at + 1);
    go_line = -1;
    if(!T->nf && !result) return false;
    undo_grid_drop();
    stepped = false;
    key_wait_release();
    while(1) {
        if(!result) list_rows();
        bool nodes = !result && line < nrows && rows[line] >= 0 && kind_of(rows[line]) == CF_NODES;
        if(nodes != locked) { cs_lock(nodes); locked = nodes; }
        if(result) draw_result(); else draw_form();
        dupdate();
        if(result) clip_offer_rows(nl, 0, clip_row);
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        int mod = keypad_mod();
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(mod == MOD_SHIFT || mod == MOD_ALPHA) keypad_mod_clear();
        int const r = result || line >= nrows ? -1 : rows[line];
        if(k == K_CATALOG && (r < 0 || kind_of(r) == CF_CHOICE || kind_of(r) == CF_SHEET)) {      /* (no value is typed there) */
            if(locked) cs_lock(locked = false);
            if(find_here(result)) { home = true; break; }
            continue;
        }
        if(result) {
            if(k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDOWN) { read_page_t const pg = res_page(); rtop = read_key(&pg, k, rtop); }
            else if(rt_tools(k, draw_result)) show_again();
            else if(k == K_LEFT) rx -= 50;
            else if(k == K_RIGHT) rx += 50;
            else if(k == K_BACK || k == K_EXE || k == K_AC || k == K_PREVTAB) {
                if(!T->nf) break;
                result = false;
            }
            continue;
        }
        list_rows();
        int i = rows[line];
        if(k == K_BACK) break;
        if(k == K_TOOLS) { if(locked) cs_lock(locked = false); if(form_tools()) { home = true; break; } continue; }
        if(k == K_UNDO || k == K_REDO) { undo_grid(&f_undo, k); locked = false; continue; }      /* (SHIFT let go of the letters' lock) */
        if(k == K_UP || k == K_DOWN || k == K_EXE || k == K_OK) stepped = false;
        if(k == K_UP || k == K_DOWN) { line = list_step(k, line, nrows); fresh = line < nrows && rows[line] < 100; continue; }
        if(i < 0) {
            if(k == K_EXE || k == K_OK) result = execute();
            continue;
        }
        int kind = kind_of(i);
        if(kind == CF_CHOICE) {
            cs_field_t const *f = &T->f[i];
            if(k == K_EXE || k == K_OK || k == K_RIGHT) {
                popitem_t it[16];
                static char names[16][40];
                int n = opt_count(f->opts);
                for(int j = 0; j < n && j < 16; j++) {
                    opt_text(f->opts, j, names[j], sizeof names[j]);
                    it[j] = (popitem_t){ names[j], NULL, j == *choice(i) ? POP_CHECK : 0 };
                }
                int p = popup_list(label_of(i), it, n, *choice(i), draw_form);
                if(p >= 0) { step(); stepped = false; *choice(i) = (uint8_t)p; line++; list_rows(); if(line >= nrows) line = nrows - 1; fresh = rows[line] < 100; }
            }
            continue;
        }
        if(kind == CF_SHEET) {
            if(k == K_EXE || k == K_OK || k == K_RIGHT || typed_char(k, mod, CF_WORD)) {
                if(cs_sheet_edit(T->f[i].sheet)) { home = true; break; }
                stepped = false;
                line++;
                list_rows();
                fresh = true;
            }
            continue;
        }
        if(k == K_OK && T->words && kind >= CF_WORD) { pick_word(i); continue; }
        if(k == K_EXE || k == K_OK) {
            line = (line + 1) % nrows;
            if(PROG(kind) && i - 100 == S->np) line = nrows - 1;     /* EXE on the empty last line: on to Execute */
            fresh = rows[line] < 100;
            continue;
        }
        char *v = value(i);
        if(k == K_AC || k == K_DEL) step();
        if(k == K_AC) { v[0] = 0; fresh = false; if(LINE(i) && i - 100 == S->np - 1) S->np--; continue; }
        if(k == K_DEL) {
            if(fresh) v[0] = 0;
            else if(v[0]) v[strlen(v) - 1] = 0;
            else if(LINE(i)) { drop_line(i - 100); if(line && rows[line - 1] >= 100) line--; }
            if(LINE(i) && i - 100 == S->np - 1 && !v[0]) S->np--;
            fresh = false;
            continue;
        }
        if((kind == CF_WORD || PROG(kind)) && mod == MOD_NONE && (k == K_XTT || k == K_FRAC)) {
            char const *s = k == K_XTT ? T->xtt : T->frac;
            if(s) { add_text(i, s); continue; }
            if(k == K_XTT) { add_text(i, "X"); continue; }
            continue;
        }
        if(kind == CF_WORD && mod == MOD_NONE && (k == K_POW || k == K_SQUARE) && T->xtt && T->xtt[0] == 'X') { add_text(i, k == K_POW ? "^" : "^2"); continue; }      /* V200DISC */
        if((kind == CF_WORD || PROG(kind)) && mod == MOD_NONE && (k == K_SQRT || k == K_POW || k == K_SQUARE || k == K_EXP)) continue;
        char c = typed_char(k, mod, kind);
        if(c) add_text(i, (char[2]){ c, 0 });
    }
    if(locked) cs_lock(false);
    undo_grid_drop();
    lines_free();
    return home;
}

//--- The lists ----------------------------------------------------------------------------------------

static cs_topic_t const *lt;
static bool list_find(void);
static char const *topic_name(int i, bool list) { return list ? TOPIC(i)->list : TOPIC(i)->name; }
static char const *tool_name(int i, bool list) { return list ? lt->t[i].list : lt->t[i].name; }

/* V200SUBJSEARCH: a topic found by the search: its list, over the results */
static bool topic_open(int g)
{
    int at = 0, top = 0;
    while(1) {
        cs_topic_t const *const t = lt = TOPIC(g);
        menu_find = list_find;
        int p = menu_list(t->name, tool_name, t->n, &at, &top);
        if(p < 0) return p == -2;
        if(enter_tool(&t->t[at]) && run_form()) return true;
    }
}
/* CATALOG in the subject's lists and forms. What is found opens over this screen with the same variables, so they are put back; a result is
   worked out again */
static bool over_this(bool result, bool (*open)(void *), void *arg)
{
    cs_subject_t const *sub0 = sub;
    cs_topic_t const *lt0 = lt;
    cs_tool_t const *T0 = T;
    state_t *S0 = S;
    int const line0 = line, top0 = top, at0 = result ? show_place() : 0, rx0 = rx;
    bool const fresh0 = fresh;
    lines_free();
    bool home = open(arg);
    sub = sub0; lt = lt0; T = T0; S = S0;
    if(result && !home) { execute(); show_from((uint32_t)at0); rx = rx0; }
    line = line0; top = top0; fresh = fresh0;
    stepped = false;
    return home;
}
static bool open_find(void *f) { return find_in_subject(f); }
static bool find_here(bool result)
{
    find_t *f = calloc(1, sizeof *f);
    if(!f) return false;
    f->subject = sub ? SJ_FURTHER : SJ_CS;
    f->name = sub ? sub->title : subjects[SJ_CS].name;
    f->first = sci_count() + NSJ + (sub ? cs_facts_first() + cs_facts.n + CPP_PAGES : 0);      /* (as catalog.c numbers them) */
    f->open = topic_open;
    for(int i = 0; i < NTOPICS; i++) find_topic(f, TOPIC(i)->name, TOPIC(i)->n);
    bool const home = over_this(result, open_find, f);
    free(f);
    return home;
}
/* V210NOTES: as in sci.c */
static bool open_notes(void *s) { (void)s; return notes_run(SJ_CS); }
static bool open_topic(void *h) { note_hit_t const *const n = h; return notes_open(n->src - NS_TOPIC, n->id, n->line); }
static bool topic_here(note_hit_t *h) { return over_this(false, open_topic, h); }
static bool list_find(void) { return find_here(false); }

#ifdef M2_HOST
void cs_fit_all(void)
{
    LANG_OURS;
    for(int k = 0; k < 2; k++, sub = &dm_subject) for(int i = 0; i < NTOPICS; i++) {
        menu_name_fit(TOPIC(i)->name, TOPIC(i)->list);
        for(int j = 0; j < TOPIC(i)->n; j++) menu_name_fit(TOPIC(i)->t[j].name, TOPIC(i)->t[j].list);
    }
    sub = NULL;
}
#endif
/* Computer Science has two lists: AQA A-level's topics, and the C++ pages (HSG Tin hoc). In Vietnamese the app opens on the C++
   pages with AQA's a row below them; in the other languages it is the other way round. Another subject has its topics only */
enum { R_NOTES = -1, R_SEARCH = -2, R_OTHER = -3 };
static int8_t code[NOWN + 2];           /* what each row on show is: a topic's number, or R_ */
static bool cpp_root, in_cpp;
static char const *root_row(int i, bool list)
{
    int const c = code[i];
    if(c >= 0) return topic_name(c, list);
    if(c == R_NOTES) return "Notes";
    if(c == R_SEARCH) return "Search";
    return cpp_root ? "A-level (AQA)" : "C++ Programming";
}
static int root_rows(void)
{
    int n = 0;
    if(in_cpp) {
        code[n++] = R_SEARCH;
        for(int i = NAQA; i < NOWN; i++) code[n++] = (int8_t)i;
    }
    else {
        if(!sub && notes_there(SJ_CS)) code[n++] = R_NOTES;
        for(int i = 0; i < (sub ? sub->n : NAQA); i++) code[n++] = (int8_t)i;
    }
    if(!sub && in_cpp == cpp_root) code[n++] = R_OTHER;
    return n;
}
static bool run_subject(char const *title)
{
    LANG_OURS;
    static int g, at, top, deep;        /* HOME left it in a list of topics, in a topic, in a tool */
    static int sel[2], first[2];        /* each list's lit row and first row on show */
    static bool was;                    /* ... of the other subject */
    int in = db_resume && was == !!sub ? deep : 0;
    was = !!sub;
    cpp_root = !sub && lang_cur == LANG_VI;
    if(!db_resume) g = at = top = 0, sel[0] = sel[1] = first[0] = first[1] = 0, in_cpp = cpp_root;
    if(sub) in_cpp = false;
    db_resume = false;
    while(1) {
        if(!in) {
            deep = 0;
            menu_find = list_find;
            int const n = root_rows();
            char const *head = sub || in_cpp == cpp_root ? title : in_cpp ? "C++ Programming" : "A-level (AQA)";
            int p = menu_list(head, root_row, n, &sel[in_cpp], &first[in_cpp]);
            if(p == -2) return true;
            if(p < 0) {
                if(!sub && in_cpp != cpp_root) { in_cpp = cpp_root; continue; }
                return false;
            }
            if(code[p] == R_NOTES) { if(over_this(false, open_notes, NULL)) return true; continue; }
            if(code[p] == R_SEARCH) { if(find_here(false)) return true; continue; }
            if(code[p] == R_OTHER) { in_cpp = !in_cpp; continue; }
            g = code[p];
            at = top = 0;
        }
        while(1) {
            lt = TOPIC(g);
            if(in < 2) {
                deep = 1;
                menu_find = list_find;
                int p = menu_list(lt->name, tool_name, lt->n, &at, &top);
                if(p == -2) return true;
                if(p < 0) break;
            }
            in = 0;
            deep = 2;
            if(enter_tool(&lt->t[at]) && run_form()) return true;
        }
        in = 0;
    }
}

/* (each of these may be opened by a search over the other subject's screens: that is on show again after it) */
static bool back_to(cs_subject_t const *was, bool home) { sub = was; return home; }
bool cs_run(void)
{
    LATE(cs);
    cs_subject_t const *was = sub;
    sub = NULL;
    return back_to(was, run_subject("Computer Science"));
}
bool cs_run_for(cs_subject_t const *s)
{
    LATE(cs);
    cs_subject_t const *was = sub;
    sub = s;
    db_resume = false;
    return back_to(was, run_subject(s->title));
}

static cs_tool_t const *tool_at(int k)
{
    for(int i = 0; i < NTOPICS; i++) { cs_topic_t const *p = TOPIC(i); if(k < p->n) return &p->t[k]; k -= p->n; }
    return &TOPIC(0)->t[0];
}
void cs_num(char *t, int size, double v)
{
    char s[24];
    snprintf(s, sizeof s, "%.6g", v);
    char *e = strchr(s, 'e');
    if(!e) { snprintf(t, size, "%s", s); return; }
    *e = 0;
    snprintf(t, size, "%s\xa9" "10^%d", s, atoi(e + 1));
}
bool cs_open_tool(int i)
{
    return cs_open_at(i, -1);
}
bool cs_open_at(int i, int from)
{
    LATE(cs);
    LANG_OURS;
    cs_subject_t const *was = sub;
    sub = NULL;
    go_line = from;
    bool home = enter_tool(tool_at(i)) && run_form();
    go_line = -1;
    return back_to(was, home);
}
bool cs_open_for(cs_subject_t const *s, int i)
{
    LATE(cs);
    LANG_OURS;
    cs_subject_t const *was = sub;
    sub = s;
    return back_to(was, enter_tool(tool_at(i)) && run_form());
}

bool cs_numbers(void (*behind)(void))
{
    LATE(cs);
    cs_topic_t const *t = &cs_basen;
    static int sel;
    while(1) {
        popitem_t it[16];
        for(int i = 0; i < t->n && i < 16; i++) it[i] = (popitem_t){ t->t[i].name, NULL, 0 };
        int p = popup_list("Computer Science", it, t->n, sel, behind);
        if(p < 0) return false;
        sel = p;
        if(enter_tool(&t->t[p]) && run_form()) return true;
    }
}

#ifdef M2_HOST
/* tests: SIM_CSTOOL="name" (its example) or "name;value;value...": the result on stderr, as SIM_BNTOOL's */
static int tools_n(void) { int n = 0; for(int i = 0; i < NTOPICS; i++) n += TOPIC(i)->n; return n; }
static void harness_run(char const *s, cs_tool_t const *t)
{
    int n = (int)strcspn(s, ";");
    sub = NULL;
    for(int k = 0; !t && k < 2; k++) {
        if(k) sub = &dm_subject;
        for(int i = 0; !t && i < tools_n(); i++) {
            cs_tool_t const *q = tool_at(i);
            if((int)strlen(q->name) == n && !strncmp(q->name, s, n)) t = q;
        }
    }
    if(!t) { fprintf(stderr, "ERROR no such tool\n"); return; }
    enter_tool(t);
    if(s[n] == ';') fill(s + n + 1);
    else if(t->example) fill(t->example);
    lines_free();
    err_behind = NULL;
    t->run();
    show_lines();
    for(int i = 0; i < nd; i++) {
        fprintf(stderr, dl[i].more ? "%c+  " : "%c ", " #=||P  "[dl[i].kind & 7]);
        log_line(stderr, rtext + dl[i].at, dl[i].len);
    }
    mem_free();
}
bool cs_harness(void)
{
    LATE(cs);
    char const *s = getenv("SIM_CSTOOL"), *b = getenv("SIM_BNTOOL");
    if(getenv("SIM_CSLIST")) {
        for(int k = 0; k < 2; k++, sub = &dm_subject) for(int i = 0; i < NTOPICS; i++) for(int j = 0; j < TOPIC(i)->n; j++) fprintf(stderr, "CS\t%s\t%s\t%d\n", TOPIC(i)->name, TOPIC(i)->t[j].name, TOPIC(i)->t[j].nf);
        exit(0);
    }
    if(getenv("SIM_CSWIDE")) {                  /* choices that run under the pencil of a lit row */
        for(int s2 = 0; s2 < 2; s2++, sub = &dm_subject) for(int k = 0; k < tools_n(); k++) {
            enter_tool(tool_at(k));
            for(int i = 0; i < T->nf; i++) if(T->f[i].kind == CF_CHOICE) {
                char const *l = T->f[i].label, *o = T->f[i].opts;
                for(int c = 0, n = 1; c < n; c++) {
                    char t[48];
                    opt_text(o, c, t, sizeof t);
                    char const *p = o;
                    for(int z = 0; z <= c && p; z++) { p = strchr(p, '|'); if(p) p++; }
                    if(p) n++;
                    int x = 18 + os_text_width(OSF_MATH, l) + 12 + os_text_width(OSF_MENU, t);
                    if(x > 372) fprintf(stderr, "WIDE %s / %s %s: %d\n", T->name, l, t, x);
                }
            }
        }
        exit(0);
    }
    if(getenv("SIM_CSSTDIN")) {                 /* many runs in one go: a line each, a new line in it as \\n */
        static char in[8192];
        while(fgets(in, sizeof in, stdin)) {
            char *o = in;
            for(char *p = in; *p && *p != '\n'; p++) { if(p[0] == '\\' && p[1] == 'n') { *o++ = '\n'; p++; } else *o++ = *p; }
            *o = 0;
            harness_run(in, NULL);
            fprintf(stderr, "END\n");
        }
        exit(0);
    }
    if(!s && !b) return false;
    harness_run(s ? s : b, s ? NULL : &cs_basen.t[atoi(b)]);
    if(getenv("SIM_TEXTW"))             /* V1SMALL: each answer row's width (v1smalltest: it fits) */
        for(int i = 0; i < nd; i++) if((dl[i].kind & 7) == 2) fprintf(stderr, "W %d %d\n", (dl[i].more ? INDENT : 0) + read_text(0, 0, rtext + dl[i].at, dl[i].len, 0, -1, rt_sized()), at_right(370) - 4);
    exit(0);
}
#endif
