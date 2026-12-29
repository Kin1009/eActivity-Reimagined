/* CG100+: the science forms' engine and screens (sci.h says what they are and how to add one).

   The screens are the Formula Solver's (x_formula.c): the same Setup and Result tabs, rows, pencil, Execute and field
   editor. Its engine is not used here: it finds roots of equations between pure numbers, and a science answer
   needs units, significant figures and a chain of steps written out. This one keeps each equation as a tree, turns it
   round for the one unknown in it and writes what a student writes: the formula, the numbers, the value. */
#include "sci.h"
#include "notes.h"
#include "board.h"
#include "coldstr.h"
#include "parts.h"
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "math2d.h"
#include "working.h"
#include "readtext.h"
#include "database.h"
#include "catalog.h"
#include "eqapp.h"
#include "undo.h"
#include "subject.h"
#include "eval.h"
#include "letters.h"
#include "printed.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_eq_execute;
bool keypad_type(cursor_t *c, int k);

#define VALUE_Y 48
#define WINDOW 144                      /* six rows */
#define GREY 0x7bef
#define BLUE 0x001f

//--- Units ------------------------------------------------------------------------------

sci_unit_t const SU_MASS[] = { { "g", 1, 0 }, { "kg", 1e3, 0 }, { "mg", 1e-3, 0 }, { "tonnes", 1e6, 0 }, { 0 } };
sci_unit_t const SU_KG[] = { { "kg", 1, 0 }, { "g", 1e-3, 0 }, { "mg", 1e-6, 0 }, { "tonnes", 1e3, 0 }, { 0 } };
sci_unit_t const SU_VOL[] = { { "cm" S3, 1e-3, 0 }, { "dm" S3, 1, 0 }, { "m" S3, 1e3, 0 }, { 0 } };
sci_unit_t const SU_VOLCM[] = { { "cm" S3, 1, 0 }, { "dm" S3, 1e3, 0 }, { "m" S3, 1e6, 0 }, { 0 } };
sci_unit_t const SU_M3[] = { { "m" S3, 1, 0 }, { "dm" S3, 1e-3, 0 }, { "cm" S3, 1e-6, 0 }, { 0 } };
sci_unit_t const SU_CONC[] = { { "mol dm" S_3, 1, 0 }, { "mmol dm" S_3, 1e-3, 0 }, { "mol cm" S_3, 1e3, 0 }, { 0 } };
sci_unit_t const SU_GDM[] = { { "g dm" S_3, 1, 0 }, { "mg dm" S_3, 1e-3, 0 }, { "g cm" S_3, 1e3, 0 }, { 0 } };
sci_unit_t const SU_PRES[] = { { "Pa", 1, 0 }, { "kPa", 1e3, 0 }, { "MPa", 1e6, 0 }, { "atm", 101325, 0 }, { 0 } };
sci_unit_t const SU_TEMP[] = { { "K", 1, 0 }, { "\x9c" "C", 1, 273 }, { 0 } };
sci_unit_t const SU_ENERGY[] = { { "J", 1, 0 }, { "kJ", 1e3, 0 }, { 0 } };
sci_unit_t const SU_KJ[] = { { "kJ", 1, 0 }, { "J", 1e-3, 0 }, { 0 } };
sci_unit_t const SU_TIME[] = { { "s", 1, 0 }, { "min", 60, 0 }, { "h", 3600, 0 }, { 0 } };
sci_unit_t const SU_LEN[] = { { "m", 1, 0 }, { "cm", 1e-2, 0 }, { "mm", 1e-3, 0 }, { "\xe6\x4bm", 1e-6, 0 }, { "nm", 1e-9, 0 }, { "km", 1e3, 0 }, { 0 } };
sci_unit_t const SU_MOL[] = { { "mol", 1, 0 }, { "mmol", 1e-3, 0 }, { 0 } };
sci_unit_t const SU_DENS[] = { { "g cm" S_3, 1, 0 }, { "kg m" S_3, 1e-3, 0 }, { 0 } };
sci_unit_t const SU_PC[] = { { "%", 1, 0 }, { 0 } };
sci_unit_t const SU_KJMOL[] = { { "kJ mol" S_1, 1, 0 }, { "J mol" S_1, 1e-3, 0 }, { 0 } };
sci_unit_t const SU_VOLT[] = { { "V", 1, 0 }, { "mV", 1e-3, 0 }, { 0 } };
sci_unit_t const SU_HZ[] = { { "s" S_1, 1, 0 }, { "Hz", 1, 0 }, { 0 } };
sci_unit_t const SU_SPEED[] = { { "m s" S_1, 1, 0 }, { 0 } };

//--- What a form holds (kept while CG100+ runs) ---------------------------------------------

typedef struct {
    char txt[SCI_NF][SCI_TXT];          /* as typed: "25.0", "1.41E-5", "NaOH", or an expression */
    double v[SCI_NF];                   /* in the unit picked; NAN: empty. A choice: its number */
    uint8_t unit[SCI_NF], sf[SCI_NF];   /* sf: its significant figures (0: none to count) */
    uint8_t acc;
    char ex[96];                        /* the SF_EXPR field, coded as a line of working */
    char alg[SCI_NALG][96];             /* the SF_ALG fields in their order, coded so too */
    struct { char cell[SCI_COLS][SCI_TXT]; double cv[SCI_COLS]; uint8_t csf[SCI_COLS]; } row[];     /* the table's rows, as many as it has */
} state_t;
static int nrow_max(void);
static size_t state_size(void);

static sci_form_t const *F;
static sci_subject_t const *ls;             /* its subject */
static state_t *S;
int sci_arg;

static char const acc_opts[] = "As the data|2 s.f.|3 s.f.|4 s.f.|1 d.p.|2 d.p.|3 d.p.|Whole number|Standard form|Std form, 2 s.f.";

static int nopts(char const *o) { int n = 1; for(; *o; o++) n += *o == '|'; return n; }
static char const *opt_at(char const *o, int i)
{
    static char t[2][40];
    static int k;
    while(i > 0 && *o) if(*o++ == '|') i--;
    int n = (int)strcspn(o, "|");
    if(n > 39) n = 39;
    k ^= 1;
    memcpy(t[k], o, n);
    t[k][n] = 0;
    return t[k];
}

static int field_of(char sym)
{
    for(int i = 0; i < F->nf; i++) if(F->f[i].sym == sym) return i;
    return -1;
}
/* a formula's letters: single bytes; numbers, signs and two-byte codes are none */
static bool ex_letter(char const *p) { return isalpha((unsigned char)*p) || (uint8_t)*p == 0x90; }
static char const *ex_next(char const *p) { uint8_t c = (uint8_t)*p; return p + ((c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0x7f) && p[1] ? 2 : 1); }
static int ex_letters(char const *s, char *l)
{
    int n = 0;
    for(; *s; s = ex_next(s)) if(ex_letter(s) && !memchr(l, *s, n) && n < 7) l[n++] = *s;
    l[n] = 0;
    return n;
}
static char ex_shown(char c) { return (uint8_t)c == 0x90 ? 'x' : (char)m2_shown_letter((uint8_t)c); }
int sci_letters(char *l)
{
    int n = ex_letters(S->ex, l);
    for(int i = 0; i < n; i++) l[i] = ex_shown(l[i]);
    return n;
}
char const *sci_ex(void) { return S->ex; }
static char *ex_of(int i)               /* the text of an expression's field */
{
    int n = 0;
    if(!(F->f[i].flags & SF_ALG)) return S->ex;
    for(int j = 0; j < i; j++) n += (F->f[j].flags & SF_ALG) != 0;
    return S->alg[n < SCI_NALG ? n : SCI_NALG - 1];
}
static char const *fname(int i)
{
    static char t[2][40];
    static int k;
    char l[8];
    if(!(F->f[i].flags & SF_LETTER)) return F->f[i].name;
    int n = sci_letters(l);
    k ^= 1;
    snprintf(t[k], sizeof t[0], F->f[i].name, F->f[i].on < n ? l[F->f[i].on] : '?');
    return t[k];
}

static bool shown(int i)
{
    sci_field_t const *f = &F->f[i];
    if((f->flags & SF_HIDE) || !f->sym) return false;
    if(f->flags & SF_LETTER) { char l[8]; return f->on < ex_letters(S->ex, l); }
    if(!f->when) return true;
    int c = field_of(f->when);
    return c < 0 || (f->on >> (int)S->v[c] & 1);
}

static int nrow_max(void) { return F->grid ? F->grid->rows : 0; }
static size_t state_size(void) { return sizeof *S + nrow_max() * sizeof *S->row; }
static void state_new(void)
{
    memset(S, 0, state_size());
    for(int i = 0; i < F->nf; i++) {
        sci_field_t const *f = &F->f[i];
        S->unit[i] = f->unit;
        S->v[i] = f->opts || (f->flags & SF_DEF) ? f->def : NAN;
        if(!f->opts && (f->flags & SF_DEF)) {
            double d = f->def, m = d;
            int e = d ? (int)floor(log10(fabs(d)) + 1e-9) : 0;
            if(d && (e < -3 || e > 5)) { m = d / pow(10, e); snprintf(S->txt[i], SCI_TXT, m == 1 ? "%.2fE%d" : "%.6gE%d", m, e); }
            else snprintf(S->txt[i], SCI_TXT, "%.6g", d);
        }
    }
    for(int r = 0; r < nrow_max(); r++) for(int c = 0; c < SCI_COLS; c++) S->row[r].cv[c] = NAN;
}

//--- Numbers as text --------------------------------------------------------------------------

/* m x 10^e, e in raised digits */
static int times_ten(char *t, int size, char const *m, int e)
{
    char d[8];
    int o = snprintf(t, size, "%s" S_X "10", m);
    snprintf(d, sizeof d, "%d", e);
    for(char *p = d; *p && o < size - 2; p++) { t[o++] = '\xe5'; t[o++] = (char)(*p == '-' ? 0xcc : 0xc0 + *p - '0'); }
    t[o] = 0;
    return o;
}
static void num_text(double v, int sf, char *t, int size)
{
    bool strip = sf <= 0;
    if(strip) sf = sf ? -sf : 5;
    if(isnan(v) || isinf(v)) { snprintf(t, size, "?"); return; }
    if(v == 0) { snprintf(t, size, "0"); return; }
    char b[40], e[8];
    snprintf(e, sizeof e, "%%.%de", sf - 1);
    v *= 1 + 1e-13;                         /* (halves go up: 0.235 is a little less in binary) */
    snprintf(b, sizeof b, e, v);            /* rounded once, here: 9.996 to 3 is 10.0 */
    char *x = strchr(b, 'e');
    int ex = atoi(x + 1);
    double r = strtod(b, NULL);
    *x = 0;
    bool plain = ex >= -3 && ex < (sf > 5 ? sf : 5);
    if(plain) { int dp = sf - 1 - ex; snprintf(e, sizeof e, "%%.%df", dp > 0 ? dp : 0); snprintf(b, sizeof b, e, r); }
    if(strip && strchr(b, '.')) { int n = (int)strlen(b); while(b[n - 1] == '0') b[--n] = 0; if(b[n - 1] == '.') b[--n] = 0; }
    if(plain) snprintf(t, size, "%s", b); else times_ten(t, size, b, ex);
}
char const *sci_n(double v, int sf)
{
    static char t[8][32];
    static int k;
    k = (k + 1) & 7;
    num_text(v, sf, t[k], sizeof t[k]);
    return t[k];
}
/* dp decimal places */
static void dp_text(double v, int dp, char *t, int size)
{
    char f[8];
    snprintf(f, sizeof f, "%%.%df", dp);
    snprintf(t, size, f, v * (1 + 1e-13));
    if(strtod(t, NULL) == 0 && t[0] == '-') memmove(t, t + 1, strlen(t));
}

/* a typed literal "1.41E-5" as it is written: 1.41x10-5 */
static void typed_text(char const *s, char *t, int size)
{
    char const *e = strchr(s, 'E');
    if(!e || !(isdigit((unsigned char)e[1]) || e[1] == '-')) { snprintf(t, size, "%s", s); return; }
    char m[SCI_TXT];
    memcpy(m, s, e - s);
    m[e - s] = 0;
    times_ten(t, size, m, atoi(e + 1));
}

char const *sci_unit_pow(char const *u, int p)
{
    static char t[2][48];
    static int k;
    char *o = t[k ^= 1];
    int n = 0;
    o[0] = 0;
    if(!p) return o;
    for(char const *s = u; *s && n < 36; ) {
        char w[12];
        int l = 0, q = 0, sg = 1;
        while(*s && *s != ' ' && (uint8_t)*s != 0xe5 && l < 10) w[l++] = *s++;
        w[l] = 0;
        while((uint8_t)*s == 0xe5) { int d = (uint8_t)s[1]; if(d == 0xcc) sg = -1; else q = 10 * q + d - 0xc0; s += 2; }
        while(*s == ' ') s++;
        q = (q ? q : 1) * sg * p;
        n += snprintf(o + n, 48 - n, "%s%s", n ? " " : "", w);
        if(q != 1) {
            char d[8];
            snprintf(d, sizeof d, "%d", q);
            for(char *c = d; *c; c++) { o[n++] = '\xe5'; o[n++] = (char)(*c == '-' ? 0xcc : 0xc0 + *c - '0'); }
            o[n] = 0;
        }
    }
    return o;
}

//--- The result: answers and lines --------------------------------------------------------------

#define NANS 14
#define NLINE 60
static struct { char name[44], val[64], unit[28]; double v; } ans[NANS];       /* v: before rounding; NAN: a text */
static int nans;
static char *ln_t[NLINE];
static int nup;                              /* and of those the first nup go above the answers */
static int nln, nck;                         /* the first nck lines are sci_check's */
static char fail1[64], fail2[128];
static bool failed;
bool sci_over;

static void out_clear(void)
{
    for(int i = 0; i < nln; i++) free(ln_t[i]);
    nln = nck = nup = nans = 0;
    failed = sci_over = false;
}
void sci_line(char const *fmt, ...)
{
    char t[240];
    va_list a;
    va_start(a, fmt);
    if(vsnprintf(t, sizeof t, fmt, a) >= (int)sizeof t || nln == NLINE) sci_over = true;
    va_end(a);
    if(nln == NLINE) return;
    char *p = malloc(strlen(t) + 1);
    if(p) { strcpy(p, t); ln_t[nln++] = p; }
}
void sci_check(char const *fmt, ...)
{
    char t[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    bool up = t[0] == '!';
    if(up && lang_cur) snprintf(t, sizeof t, "%s", TR(t));              /* (the ! is in the language's table too) */
    if(t[0] != '!') up = false;
    for(int i = 0; i < nck; i++) if(!strcmp(ln_t[i], t + up)) return;
    int n = nln, to = up && nup < 2 ? nup : nck;          /* (two at most: the first answer stays on the screen) */
    sci_line("%s", t + up);
    if(nln == n) return;
    char *p = ln_t[n];
    memmove(ln_t + to + 1, ln_t + to, (size_t)(n - to) * sizeof *ln_t);
    ln_t[to] = p;
    if(up && nup < 2) nup++;
    nck++;
}
bool sci_fail(char const *l1, char const *l2)
{
    snprintf(fail1, sizeof fail1, "%s", l1);
    snprintf(fail2, sizeof fail2, "%s", l2 ? l2 : "");
    failed = true;
    return false;
}
bool sci_failed(void) { return failed; }
/* m x 10^e whatever its size, to sf figures */
static void std_text(double v, int sf, char *t, int size)
{
    char f[8], b[40];
    snprintf(f, sizeof f, "%%.%de", sf - 1);
    snprintf(b, sizeof b, f, v * (1 + 1e-13));
    char *x = strchr(b, 'e');
    int e = atoi(x + 1);
    *x = 0;
    times_ten(t, size, b, e);
}
/* the answer's text: the row Accuracy, or sf (0: 3; -2: 2 d.p.) */
static void ans_text(double v, int sf, char *t, int size)
{
    static int8_t const acc[] = { 0, 2, 3, 4, -1, -2, -3, -10, -9, -11 };
    int a = acc[S->acc];
    if((a == -9 || a == -11) && v != 0 && isfinite(v)) { std_text(v, a == -11 ? 2 : sf > 0 ? sf : 3, t, size); return; }
    if(!a && sf == SCI_PLAIN) { num_text(v, -9, t, size); return; }
    if(a == -10 && fabs(v) < 1e9) { dp_text(v, 0, t, size); return; }
    if(a < -3) a = 0;
    if(!a) a = sf ? sf : 3;
    if(a < 0) dp_text(v, -a, t, size); else num_text(v, a, t, size);
}
void sci_ans_text(char const *name, char const *text)
{
    if(nans == NANS) { sci_over = true; return; }
    snprintf(ans[nans].name, sizeof ans[0].name, "%s", name);
    if(snprintf(ans[nans].val, sizeof ans[0].val, "%s", text) >= (int)sizeof ans[0].val) sci_over = true;
    ans[nans].unit[0] = 0;
    ans[nans].v = NAN;
    nans++;
}
/* the figures of a value as typed; a whole number has 3 at least where the subject says so (73.4 from 4700/64, not 73) */
static bool whole3(void) { return ls->whole3; }
static int typed_sf(int n, double v, char const *txt)
{
    return !n || n >= 3 || v != floor(v) || strpbrk(txt, ".E") || !whole3() ? n : 3;
}
static int min_i(int a, int b) { return a < b ? a : b; }
static int lead(double v) { return v ? (int)floor(log10(fabs(v)) + 1e-9) + 1 : 0; }
int sci_table_sf;
static int least_sf(void)
{
    int n = 99, e = -99;
    double sum = 0;
    for(int i = 0; i < F->nf && !sci_table_sf; i++) if(shown(i) && !(F->f[i].flags & SF_EXACT) && !isnan(S->v[i]) && S->sf[i]) n = min_i(n, typed_sf(S->sf[i], S->v[i], S->txt[i]));
    for(int r = 0; r < nrow_max(); r++) for(int c = 0; c < F->grid->cols; c++)
        if(F->grid->kind[c] == 'n' && !isnan(S->row[r].cv[c]) && S->row[r].csf[c]) {
            int k = typed_sf(S->row[r].csf[c], S->row[r].cv[c], S->row[r].cell[c]), p = lead(S->row[r].cv[c]) - k;
            n = min_i(n, k);
            sum += S->row[r].cv[c];
            if(p > 0 && !strchr(S->row[r].cell[c], 'E')) p = 0;
            if(p > e) e = p;
        }
    if(sci_table_sf == 2) n = lead(sum) - e;            /* 46+46+33.3=125, not 130 */
    return n == 99 ? 3 : n < 2 ? 2 : n > 5 ? 5 : n;
}
/* The figures of an answer, for all three subjects (AQA's rule: those of the value with the fewest; one figure isn't enough).
   Noughts at the end of a whole number count (500: 3); a sum goes by its last place, but has 2 figures, unless one says it all
   (6, for 26-20); 99.96 % never becomes 100 %. Not in GCSE Maths: that rounds as its papers do. */
static int fair_sf(double v, int sf, char const *unit)
{
    if(ls == &sci_gcse) return sf;
    char const *x = sci_n(v, -8);
    if(sf == 1 && strcmp(sci_n(v, -1), x)) sf = 2;
    while(sf > 0 && sf < 6 && *unit == '%' && strcmp(x, "100") && !strcmp(sci_n(v, -sf), "100")) sf++;
    return sf;
}
void sci_ans(char const *name, double v, char const *unit, int sf)
{
    if(nans == NANS) return;
    char t[34];
    ans_text(v, sf ? sf : fair_sf(v, least_sf(), unit ? unit : ""), t, sizeof t);
    int i = nans;
    sci_ans_text(name, t);
    snprintf(ans[i].unit, sizeof ans[0].unit, "%s", unit ? unit : "");
    ans[i].v = v;
}
/* the answer before rounding, to sf figures, in brackets; false: it says no more than the answer */
static bool fuller(int i, int sf, char *u, int size)
{
    char r[30], *t = ans[i].val;
    if(!isfinite(ans[i].v)) return false;
    num_text(ans[i].v, -sf, r, sizeof r);
    snprintf(u, size, "(%s)", r);
    char const *q = r;                      /* 4.80 says what 4.8 does */
    while(*q && *q == *t) q++, t++;
    while(*t == '0' || *t == '.') t++;
    return strcmp(q, t) != 0;
}

//--- Equations ------------------------------------------------------------------------------------

typedef struct { char op, s; int8_t a, b; double v; } nd_t;
static nd_t nd[100];
static int nnd;
static char const *ps;
static int mk(char op, int a, int b)
{
    if(nnd == 100) nnd = 99;                /* (a form's equation is far shorter: tests/scitest.py runs them all) */
    nd[nnd] = (nd_t){ .op = op, .a = (int8_t)a, .b = (int8_t)b };
    return nnd++;
}
static int mk_n(double v) { int i = mk('n', 0, 0); nd[i].v = v; return i; }
static int p_sum(void);
static int p_atom(void)
{
    static struct { char n[6]; char op; } const fn[] = { { "sqrt(", 'q' }, { "log(", 'l' }, { "ln(", 'L' }, { "exp(", 'e' }, { "abs(", 'a' },
        { "sinr(", 'i' }, { "cosr(", 'c' }, { "sin(", 'S' }, { "cos(", 'C' }, { "tan(", 'T' } };
    if(!strncmp(ps, "pi", 2)) { ps += 2; return mk_n(M_PI); }
    for(int i = 0; i < 10; i++) if(!strncmp(ps, fn[i].n, strlen(fn[i].n))) {
        ps += strlen(fn[i].n);
        int a = p_sum();
        if(*ps == ')') ps++;
        return mk(fn[i].op, a, 0);
    }
    if(*ps == '(') { ps++; int a = p_sum(); if(*ps == ')') ps++; return a; }
    if(*ps == '-') { ps++; return mk('~', p_atom(), 0); }
    if(isdigit((unsigned char)*ps) || *ps == '.') { char *e; double v = strtod(ps, &e); ps = e; return mk_n(v); }
    int i = mk('s', 0, 0);
    nd[i].s = *ps++;
    return i;
}
static int p_pow(void) { int a = p_atom(); if(*ps == '^') { ps++; return mk('^', a, p_pow()); } return a; }
static int p_mul(void)
{
    int a = p_pow();
    while(*ps == '*' || *ps == '/') { char o = *ps++; a = mk(o, a, p_pow()); }
    return a;
}
static int p_sum(void)
{
    int a = p_mul();
    while(*ps == '+' || *ps == '-') { char o = *ps++; a = mk(o, a, p_mul()); }
    return a;
}
static int kids(char op) { return op == 'n' || op == 's' ? 0 : strchr("+-*/^", op) ? 2 : 1; }
static int count(int n, char s)
{
    int k = kids(nd[n].op);
    return nd[n].op == 's' ? nd[n].s == s : (k > 0 ? count(nd[n].a, s) : 0) + (k > 1 ? count(nd[n].b, s) : 0);
}

/* s is inside an abs(): either sign would do, so it is not worked out from it (a "?F:" equation can say which) */
static bool in_abs(int n, char s)
{
    int k = kids(nd[n].op);
    return k && ((nd[n].op == 'a' && count(n, s)) || in_abs(nd[n].a, s) || (k > 1 && in_abs(nd[n].b, s)));
}

/* angles are in degrees whatever the calculator's setting (sinr, cosr: radians, for x=A cos(wt)). Turned round: j k the
   inverses in radians, 1 2 3 those in degrees, always the first angle: a form with a second one says so itself */
#define DEG (M_PI / 180)
static double val[SCI_NF];              /* in the equations' units; NAN: not known */
/* what is left of terms that cancel: 0.054-0.054 is 0, not -6.94e-18 */
__attribute__((noinline)) double sci_z(double v, double of) { return fabs(v) < 1e-12 * of ? 0 : v; }
static double value(int n)
{
    nd_t const *p = &nd[n];
    if(p->op == 'n') return p->v;
    if(p->op == 's') { int i = field_of(p->s); return i < 0 ? NAN : val[i]; }
    double a = value(p->a), b = kids(p->op) > 1 ? value(p->b) : 0;
    switch(p->op) {
    case '+': return sci_z(a + b, fabs(a) + fabs(b));
    case '-': return sci_z(a - b, fabs(a) + fabs(b));
    case '*': return a * b;
    case '/': return b ? a / b : NAN;
    case '^': return pow(a, b);
    case '~': return -a;
    case 'q': return sqrt(a);
    case 'l': return a > 0 ? log10(a) : NAN;        /* (not -infinity: something divided by it would be 0) */
    case 'L': return a > 0 ? log(a) : NAN;
    case 'e': return exp(a);
    case 'S': return sci_z(sin(a * DEG), 1);
    case 'C': return sci_z(cos(a * DEG), 1);
    case 'T': return tan(a * DEG);
    case 'i': return sci_z(sin(a), 1);
    case 'c': return sci_z(cos(a), 1);
    case '1': return asin(a) / DEG;
    case '2': return acos(a) / DEG;
    case '3': return atan(a) / DEG;
    case 'j': return asin(a);
    case 'k': return acos(a);
    default: return fabs(a);
    }
}
/* the figures a sum keeps: -641-150-736-1450-242+728 is -2491 though every value has 3; a product keeps the least */
typedef struct { bool ex, sum; int sf, e;
    bool mr;                                /* exact, but a constant (a whole Mr), not a count */
} fig_t;       /* ex: exact; sum: only added (or times a count); sf 0: not known; e: the
                                                           last figure's place (1450 g: units, though it may have 3 figures) */
static fig_t fig[SCI_NF];
static uint8_t fsf[SCI_NF];             /* a typed value's figures in the equations' unit */
static fig_t figures(int n)
{
    nd_t const *p = &nd[n];
    if(p->op == 'n') return (fig_t){ .ex = true };
    if(p->op == 's') { int i = field_of(p->s); return i < 0 ? (fig_t){ .ex = true } : fig[i]; }
    fig_t a = figures(p->a), b = kids(p->op) > 1 ? figures(p->b) : (fig_t){ .ex = true };
    if(a.ex && b.ex) return a;
    if(p->op == '~') return a;
    if(p->op == '+' || p->op == '-') {
        double x = value(p->a), y = value(p->b);
        int e = -99, f = -99;
        if(!a.ex) { if(!a.sf) return (fig_t){ 0 }; e = a.sum ? a.e : lead(x) - a.sf; }
        if(!b.ex) { if(!b.sf) return (fig_t){ 0 }; f = b.sum ? b.e : lead(y) - b.sf; }
        if(f > e) e = f;
        f = lead(value(n)) - e;
        return (fig_t){ .sum = (a.ex || a.sum) && (b.ex || b.sum), .sf = f < 1 ? 1 : f, .e = e };
    }
    if(p->op == '*' || p->op == '/') {
        bool ca = a.ex, cb = b.ex;
        double c = a.ex ? value(p->a) : b.ex ? value(p->b) : 0;
        fig_t k = ca ? a : b;
        if(ca) a = b;
        if(c != floor(c) || c > 99 || (p->op == '/' && !cb) || ((ca || cb) && k.mr)) a.sum = false;       /* a constant, not a count */
        if(!ca && !cb) a = (fig_t){ .sf = !a.sf || !b.sf ? 0 : a.sf < b.sf ? a.sf : b.sf };
        if(a.sum && p->op == '/') a.e = lead(value(n)) - a.sf;           /* halved, it keeps its figures: 0.012/2 = 0.0060 */
        else if(a.sum) { int f = lead(value(n)) - a.e; a.sf = f < 1 ? 1 : f; }
        return a;
    }
    return (fig_t){ 0 };
}
/* cur = from, for s (once in cur): the tree that s is */
static int turn(int from, int cur, char s)
{
    while(nd[cur].op != 's') {
        nd_t p = nd[cur];
        bool left = count(p.a, s) > 0;
        switch(p.op) {
        case '+': from = mk('-', from, left ? p.b : p.a); break;
        case '-': from = left ? mk('+', from, p.b) : mk('-', p.a, from); break;
        case '*': from = mk('/', from, left ? p.b : p.a); break;
        case '/': from = left ? mk('*', from, p.b) : mk('/', p.a, from); break;
        case '^':
            if(!left) from = nd[p.a].op == 'n' && nd[p.a].v == 10 ? mk('l', from, 0) : mk('/', mk('L', from, 0), mk('L', p.a, 0));
            else if(nd[p.b].op == 'n' && nd[p.b].v == 2) from = mk('q', from, 0);
            else from = mk('^', from, mk('/', mk_n(1), p.b));
            break;
        case '~': from = mk('~', from, 0); break;
        case 'q': from = mk('^', from, mk_n(2)); break;
        case 'l': from = mk('^', mk_n(10), from); break;
        case 'L': from = mk('e', from, 0); break;
        case 'e': from = mk('L', from, 0); break;
        case 'S': from = mk('1', from, 0); break;
        case 'C': from = mk('2', from, 0); break;
        case 'T': from = mk('3', from, 0); break;
        case 'i': from = mk('j', from, 0); break;
        case 'c': from = mk('k', from, 0); break;
        default: break;                     /* abs: the positive one */
        }
        cur = left || kids(p.op) == 1 ? p.a : p.b;
    }
    /* -(a) / b is written -a/b, --a a, a--b a+b */
    while(nd[from].op == '~' && nd[nd[from].a].op == '~') from = nd[nd[from].a].a;
    return from;
}

/* the tree as a line: letters (num false) or the numbers put in */
static char tb[240];
static int tn;
static void tx(char const *s) { while(*s && tn < (int)sizeof tb - 2) tb[tn++] = *s++; tb[tn] = 0; }
static bool given(int i) { return !isnan(S->v[i]); }
static void val_text(int i, char *t, int size)       /* field i's value as a line puts it in */
{
    sci_unit_t const *u = F->f[i].units ? &F->f[i].units[S->unit[i]] : NULL;
    if(shown(i) && given(i) && S->txt[i][0] && (!u || (u->k == 1 && !u->a)) && strspn(S->txt[i], "0123456789.E-") == strlen(S->txt[i]))
        typed_text(S->txt[i], t, size);
    else num_text(val[i], 0, t, size);
}
/* V200LANGTEXT: field i as the Working writes it, its word in the language ("c(stock)"); in t: the lookup's own place is taken again soon */
static char const *sh_of(int i, char *t, int size)
{
    char const *s = F->f[i].sh ? F->f[i].sh : F->f[i].name;
    if(!lang_cur) return s;
    snprintf(t, (size_t)size, "%s", TR(s));
    return t;
}
static void tree(int n, bool num, int prec)
{
    nd_t const *p = &nd[n];
    if(p->op == 'n' && p->v == M_PI) { tx("\xe6\x4f"); return; }
    if(p->op == 'n') { char t[24]; snprintf(t, sizeof t, "%.10g", p->v); tx(t); return; }
    if(p->op == 's') {
        int i = field_of(p->s);
        char t[64];
        if(!num) { tx(sh_of(i, t, sizeof t)); return; }
        val_text(i, t, sizeof t);
        bool wrap = (t[0] == '-' && prec > 0) || (prec > 2 && strstr(t, S_X));
        if(wrap) tx("(");
        tx(t);
        if(wrap) tx(")");
        return;
    }
    if(p->op == '/') { if(prec > 3) tx("("); tx("\1"); tree(p->a, num, 0); tx("\2"); tree(p->b, num, 0); tx("\2"); if(prec > 3) tx(")"); return; }
    if(p->op == '^') { tree(p->a, num, 4); tx("\4"); tree(p->b, num, 0); tx("\2"); return; }
    if(p->op == 'q' || p->op == 'l' || p->op == 'L' || p->op == 'e' || p->op == 'a' || strchr("SCTic123jk", p->op)) {
        if(p->op == 'e') { tx("e\4"); tree(p->a, num, 0); tx("\2"); return; }
        if(p->op == 'q') { tx("\3"); tree(p->a, num, 0); tx("\2"); return; }
        if(p->op == 'a') { tx("|"); tree(p->a, num, 0); tx("|"); return; }
        tx(p->op == 'l' ? "log(" : p->op == 'L' ? "ln(" : strchr("Si", p->op) ? "sin(" : strchr("Cc", p->op) ? "cos(" : p->op == 'T' ? "tan("
           : strchr("1j", p->op) ? "sin" S_1 "(" : strchr("2k", p->op) ? "cos" S_1 "(" : p->op == '3' ? "tan" S_1 "(" : "(");
        tree(p->a, num, 0);
        tx(num && strchr("ic", p->op) ? " rad)" : num && strchr("SCT", p->op) ? "\x9c)" : ")");
        return;
    }
    int my = p->op == '*' ? 2 : 1;
    bool wrap = prec > my || (prec == 1 && p->op == '~');
    if(wrap) tx("(");
    if(p->op == '~') { tx("-"); tree(p->a, num, 2); }
    else {
        tree(p->a, num, p->op == '*' ? 2 : 0);
        tx(p->op == '*' ? S_X : p->op == '+' ? "+" : "-");
        tree(p->b, num, p->op == '+' ? 1 : p->op == '-' ? 2 : 2);
    }
    if(wrap) tx(")");
}

/* an equation's condition; *soft: the field that must be empty ("?F:"), or 0 */
static char const *eq_body(char const *e, bool *on, char *soft)
{
    *on = true;
    *soft = 0;
    while(e[0] && e[1] && e[2] == ':') {
        if(e[0] == '?') *soft = e[1];
        else { int c = field_of(e[0]); if(c >= 0 && (int)S->v[c] != e[1] - '0') *on = false; }
        e += 3;
    }
    return e;
}
static int symbols(char const *e, uint32_t *all)         /* how many unknowns, *all: every field in it */
{
    uint32_t seen = 0;
    int n = 0;
    for(; *e; e++) {
        if(!isalpha((unsigned char)*e)) continue;
        int l = 0;
        while(isalpha((unsigned char)e[l])) l++;
        if(l > 1) { e += l - 1; continue; }              /* a function */
        int i = field_of(*e);
        if(i < 0 || (seen >> i & 1)) continue;
        seen |= 1u << i;
        n += isnan(val[i]);
    }
    *all = seen;
    return n;
}

static uint32_t seen;                                   /* the fields an answer used */
static uint32_t soft_used;                      /* the empty fields taken as their usual value */
static uint32_t real, gdep[SCI_NF], sdep[SCI_NF];        /* bit i: a typed value (or worked out from one); what each came from: values, steps */
static struct { uint8_t eq, f; double v; } step[30];
static int nstep;
static uint32_t three;                                  /* known to 3 figures at most: SF_3, and what came from one */
static uint32_t conv_done;                              /* the values whose conversion is a line already */

static void load(void)
{
    real = seen = conv_done = three = soft_used = 0;
    nstep = 0;
    for(int i = 0; i < F->nf; i++) {
        sci_field_t const *f = &F->f[i];
        gdep[i] = sdep[i] = 0;
        if(f->flags & SF_3) three |= 1u << i;
        fig[i] = (fig_t){ .ex = true };
        fsf[i] = 0;
        if(f->opts) { val[i] = S->v[i]; continue; }
        if(!shown(i)) { val[i] = f->flags & SF_DEF ? f->def * (f->units ? f->units[f->unit].k : 1) : NAN; continue; }
        val[i] = S->v[i];
        if(isnan(val[i])) continue;
        if(f->units) val[i] = val[i] * f->units[S->unit[i]].k + f->units[S->unit[i]].a;
        if(!(f->flags & SF_EXACT) || !(f->flags & SF_DEF)) { real |= 1u << i; gdep[i] = 1u << i; }     /* (a count typed is a value too) */
        if((f->flags & SF_MR) && val[i] == floor(val[i]) && !strchr(S->txt[i], '.')) {       /* Mr 28 is 28.0 */
            if(!S->sf[i]) { fig[i].mr = true; continue; }
            fsf[i] = S->sf[i] < 3 ? 3 : S->sf[i];
            fig[i] = (fig_t){ .sf = fsf[i] };
            continue;
        }
        if(!(f->flags & SF_EXACT) && S->sf[i]) {
            if(f->units && f->units[S->unit[i]].a) {        /* 25 C is 298 K: as many decimals, not figures */
                int e = lead(S->v[i]) - S->sf[i];
                fsf[i] = (uint8_t)(lead(val[i]) - e);
            }
            else fsf[i] = (uint8_t)typed_sf(S->sf[i], S->v[i], S->txt[i]);
            int e = lead(val[i]) - fsf[i];
            if(e > 0 && !strchr(S->txt[i], 'E') && (!f->units || f->units[S->unit[i]].k == 1)) e = 0;
            fig[i] = (fig_t){ .sum = true, .sf = fsf[i], .e = e };
        }
    }
}
bool sci_has(char sym) { int i = field_of(sym); return i >= 0 && !isnan(val[i]); }
double sci_v(char sym) { int i = field_of(sym); if(i < 0) return NAN; seen |= 1u << i; return val[i]; }
double sci_peek(char sym) { int i = field_of(sym); return i < 0 ? NAN : val[i]; }
void sci_set(char sym, double v) { int i = field_of(sym); if(i >= 0) { val[i] = v; real |= 1u << i; } }
int sci_opt(char sym) { int i = field_of(sym); return i < 0 ? 0 : (int)S->v[i]; }
char const *sci_unit(char sym) { int i = field_of(sym); return i < 0 || !F->f[i].units ? "" : F->f[i].units[S->unit[i]].name; }
int sci_sf(char sym) { int i = field_of(sym); return i < 0 || isnan(S->v[i]) ? 0 : S->sf[i]; }
char const *sci_typed(char sym) { int i = field_of(sym); if(i < 0) return ""; seen |= 1u << i; return S->txt[i]; }
char const *sci_alg(char sym) { int i = field_of(sym); if(i < 0 || !shown(i) || isnan(S->v[i])) return ""; seen |= 1u << i; return ex_of(i); }
char const *sci_sum(char sym)
{
    int i = field_of(sym);
    char const *t = i < 0 || !shown(i) || isnan(S->v[i]) ? "" : S->txt[i];
    char *e;
    strtod(t, &e);                      /* (1.5E-3 is a number, 1000-700 a sum) */
    return *e ? t : NULL;
}
char const *sci_cell(int r, int c) { return r < nrow_max() ? S->row[r].cell[c] : ""; }
double sci_num(int r, int c) { return r < nrow_max() ? S->row[r].cv[c] : NAN; }

static bool in_limits(int i, double v)
{
    int fl = F->f[i].flags;
    if(!isfinite(v)) return false;
    if((fl & SF_POS) && v <= 0) return false;
    if((fl & (SF_GE0 | SF_PCT)) && v < 0) return false;
    if((fl & SF_PCT) && v > 100.0001) return false;
    return true;
}
static char const *limit_words(int i)
{
    int fl = F->f[i].flags;
    if((fl & SF_PCT) && F->f[i].units && F->f[i].units[S->unit[i]].k == 100) return "must be from 0 to 1";
    return fl & SF_PCT ? "must be from 0 to 100" : fl & SF_POS ? "must be more than 0" : "can't be negative";
}
/* a % under 1, on a row that has "(0 to 1)" too: 0.74 may be a proportion */
static bool low_percent(int i)
{
    sci_unit_t const *u = F->f[i].units;
    return u && !F->f[i].opts && !isnan(S->v[i]) && !strcmp(u[S->unit[i]].name, "%") && u[1].name && u[1].k == 100 && S->v[i] != 0 && fabs(S->v[i]) < 1;
}
/* the values typed: within their limits */
static bool check_given(int *at)
{
    for(int i = 0; i < F->nf; i++) {
        if(shown(i) && F->f[i].opts && (F->f[i].flags & SF_ASK) && !S->v[i]) { *at = i; return sci_fail("Choose first:", F->f[i].name); }
        if(!shown(i) || F->f[i].opts || isnan(S->v[i])) continue;
        if(low_percent(i) && strspn(S->txt[i], "0123456789.E-") != strlen(S->txt[i])) {
            *at = i;
            return sci_fail(F->f[i].name, "is in %. Choose (0 to 1)");
        }
        if(!in_limits(i, val[i])) {
            *at = i;
            if(F->f[i].units && F->f[i].units[S->unit[i]].a) return sci_fail(F->f[i].name, "is below absolute zero (-273 \x9c" "C)");
            return sci_fail(fname(i), limit_words(i));
        }
        if((F->f[i].flags & SF_WHOLE) && val[i] != floor(val[i])) { *at = i; return sci_fail(fname(i), "must be a whole number"); }
    }
    return true;
}

static uint32_t absent;                         /* what a "?F:" equation says is not there: a flask when not diluted */
static bool do_eq(int e, char const *body, uint32_t all)
{
    int u = -1;
    if(all & absent) return false;
    for(int i = 0; i < F->nf; i++) if((all >> i & 1) && isnan(val[i])) u = i;
    if(u < 0 || nstep == 30) return false;
    if((F->f[u].flags & SF_ASK) && soft_used) return false;     /* (not from a yield nobody gave) */
    if(!(all & real)) return false;                     /* constants alone say nothing */
    nnd = 0;
    ps = body;
    int l = p_sum();
    ps++;                                               /* = */
    int r = p_sum();
    char s = F->f[u].sym;
    if(count(l, s) + count(r, s) != 1 || in_abs(l, s) || in_abs(r, s)) return false;
    int t = count(l, s) ? turn(r, l, s) : turn(l, r, s);
    double v = value(t);
    if(v != 0 && fabs(v) < 1e-300) v = 0;
    if(!in_limits(u, v)) {
        char b[80];
        if(isfinite(v)) snprintf(b, sizeof b, "%s would be %s", F->f[u].name, sci_n(v, 3));
        else snprintf(b, sizeof b, "%s can't be worked out", F->f[u].name);
        sci_fail("Check the values:", b);
        return true;
    }
    val[u] = v;
    fig[u] = figures(t);
    real |= 1u << u;
    for(int i = 0; i < F->nf; i++) if((all >> i & 1) && i != u) { gdep[u] |= gdep[i]; sdep[u] |= sdep[i]; }
    sdep[u] |= 1u << nstep;
    if(all & three) three |= 1u << u;
    step[nstep].eq = (uint8_t)e;
    step[nstep].f = (uint8_t)u;
    step[nstep++].v = v;
    return true;
}

static double widest(int n)                             /* the largest of the terms that a sum adds */
{
    if(nd[n].op != '+' && nd[n].op != '-') return fabs(value(n));
    return fmax(widest(nd[n].a), widest(nd[n].b));
}

static void convert_line(int i)                         /* a typed value in the equations' unit */
{
    sci_field_t const *f = &F->f[i];
    if((conv_done >> i & 1) || !shown(i) || !given(i)) return;
    conv_done |= 1u << i;
    char st[64];
    char const *sh = sh_of(i, st, sizeof st);
    char t[40];
    if((f->flags & SF_MR) && isalpha((unsigned char)S->txt[i][0] == '(' ? 'A' : (unsigned char)S->txt[i][0])) {
        sci_mol_t m;
        char a[160], p[64];
        if(sci_formula(S->txt[i], &m)) {
            sci_mr_sum(&m, a, sizeof a);
            sci_pretty(S->txt[i], p, sizeof p);
            sci_line("Mr of %s=%s=%.1f", p, a, S->v[i]);
        }
        return;
    }
    if(!f->units) return;
    sci_unit_t const *u = &f->units[S->unit[i]], *b = f->units;
    if(f->units == SU_TEMP && val[i] < 150) sci_line("Check the unit: %s K is %s \x9c" "C", sci_n(val[i], -7), sci_n(val[i] - 273, -7));
    if(u->k == 1 && !u->a) return;
    while(b->name && (b->k != 1 || b->a)) b++;
    typed_text(S->txt[i], t, sizeof t);
    if(strspn(S->txt[i], "0123456789.E-") != strlen(S->txt[i])) num_text(S->v[i], 0, t, sizeof t);
    if(u->a) sci_line("%s=%s+%.10g=%s %s", sh, t, u->a, sci_n(val[i], -7), b->name ? b->name : "");
    else sci_line("%s=%s %s=%s %s", sh, t, u->name, sci_n(val[i], -7), b->name ? b->name : "");
}

static int out_sf(int u)
{
    int n = 99;
    if(fig[u].sum && fig[u].sf) return fig[u].sf > 7 ? 7 : fig[u].sf;
    for(int i = 0; i < F->nf; i++) if((gdep[u] >> i & 1) && fsf[i] && fsf[i] < n) n = fsf[i];
    if(n != 99 && fig[u].sf > n) n = fig[u].sf;
    int most = three >> u & 1 ? 3 : 5;
    return n == 99 ? 3 : n < 2 ? 2 : n > most ? most : n;
}
static double in_unit(int i)                            /* field i's value in the unit picked */
{
    sci_unit_t const *u = F->f[i].units ? &F->f[i].units[S->unit[i]] : NULL;
    return u ? (val[i] - u->a) / u->k : val[i];
}
static int ans_sf(int u)                                /* the figures field u is answered to */
{
    double v = fabs(in_unit(u));
    if(F->f[u].flags & SF_DP2) return -2;
    if((F->f[u].flags & SF_CNT) && v >= 0.5 && v < 9999999) return lead(floor(v + 0.5));
    if(F->f[u].flags & SF_LOG) return out_sf(u) < 3 ? 3 : out_sf(u);
    bool any = false;                                   /* counts only, and it comes out whole: 16, not 16.0 */
    for(int i = 0; i < F->nf; i++) any |= (gdep[u] >> i & 1) && fsf[i];
    if(!any && v >= 1 && v < 1e5 && v == floor(v)) return lead(v);
    return fair_sf(in_unit(u), out_sf(u), F->f[u].units ? F->f[u].units[S->unit[u]].name : "");
}
static void step_lines(int k, bool final)
{
    int u = step[k].f;
    bool on;
    char soft;
    char const *body = eq_body(F->eq[step[k].eq], &on, &soft);
    uint32_t all;
    double keep = val[u];
    symbols(body, &all);
    for(int i = 0; i < F->nf; i++) if((all >> i & 1) && i != u) convert_line(i);
    nnd = 0;
    ps = body;
    int l = p_sum();
    ps++;
    int r = p_sum();
    char s = F->f[u].sym;
    int t = count(l, s) ? turn(r, l, s) : turn(l, r, s);
    char const *sh = F->f[u].sh ? F->f[u].sh : F->f[u].name;
    sci_unit_t const *b = F->f[u].units, *w = b ? &b[S->unit[u]] : NULL;
    while(b && b->name && (b->k != 1 || b->a)) b++;
    char const *bn = b && b->name ? b->name : "";
    if(all & soft_used)                                 /* a 100 % or a 0 nobody typed changes nothing: only a copy */
        for(int i = 0; i < F->nf; i++) if((all >> i & 1) && !(soft_used >> i & 1) && i != u && val[i] == keep && F->f[i].units == F->f[u].units) { t = mk('s', 0, 0); nd[t].s = F->f[i].sym; break; }
    if(nd[t].op == 's' && !final) return;
    tn = 0;
    tree(t, false, 0);
    bool once = strlen(sh) == strlen(F->f[u].name);     /* ("Theoretical mass: theoretical mass=": once) */
    for(char const *a = sh, *b1 = F->f[u].name; once && *a; a++, b1++) once = tolower((unsigned char)*a) == tolower((unsigned char)*b1);
    char st[64];
    sh = sh_of(u, st, sizeof st);
    if(once) sci_line("%s=%s", sh, tb);
    else sci_line("%s: %s=%s", F->f[u].name, sh, tb);
    tn = 0;
    tb[0] = 0;
    if(nd[t].op != 's') { tree(t, true, 0); tx("="); }
    char v[40], a[34];
    num_text(keep, final ? -7 : -5, v, sizeof v);
    bool conv = w && (w->k != 1 || w->a) && shown(u);
    ans_text(in_unit(u), ans_sf(u), a, sizeof a);
    if(!final) sci_line("  =%s%s %s", tb, v, bn);
    else if(conv) sci_line("  =%s%s %s=%s %s", tb, v, bn, a, w->name);
    else if(!strcmp(a, v)) sci_line("  =%s%s %s", tb, v, bn);
    else sci_line("  =%s%s=%s %s", tb, v, a, bn);
}

void sci_ans_in(char sym, char const *name, double v)
{
    int i = field_of(sym);
    if(i < 0) return;
    sci_unit_t const *u = F->f[i].units ? &F->f[i].units[S->unit[i]] : NULL;
    sci_ans(name ? name : F->f[i].name, u ? (v - u->a) / u->k : v, u ? u->name : "", 0);
}
void sci_conv(char const *syms) { for(; *syms; syms++) { int i = field_of(*syms); if(i >= 0) convert_line(i); } }

static void not_enough(void)
{
    /* the equation nearest to being usable: name what is missing in it */
    int best = 99;
    char b[128] = "Fill in one more value";
    for(int e = 0; F->eq && F->eq[e]; e++) {
        bool on;
        char soft;
        uint32_t all;
        char const *body = eq_body(F->eq[e], &on, &soft);
        if(!on || soft) continue;
        int n = symbols(body, &all), names = 0, o;
        if(n < 2 || !(all & real)) continue;
        char t[128];
        o = snprintf(t, sizeof t, "Also fill in: ");
        for(int i = 0; i < F->nf; i++) if((all >> i & 1) && isnan(val[i]) && shown(i) && !(F->f[i].flags & SF_SOFT) && o < 60)
            o += snprintf(t + o, sizeof t - o, "%s%s%s%s", names ? " " : "", names ? TR("or") : "", names ? " " : "", TR(F->f[i].name)), names++;     /* (each name in the language: the list as a whole is in no table) */
        bool ask = false;
        for(int i = 0; i < F->nf; i++) ask |= (all >> i & 1) && isnan(val[i]) && shown(i) && (F->f[i].flags & SF_ASK);
        if(ask) {                                       /* the equation's numbers first */
            names = 2;
            o = snprintf(t, sizeof t, "Fill in: ");
            for(int i = 0, c = 0; i < F->nf; i++) if((all >> i & 1) && isnan(val[i]) && shown(i) && (F->f[i].flags & SF_ASK) && o < 50)
                o += snprintf(t + o, sizeof t - o, "%s%s", c++ ? ", " : "", TR(F->f[i].name));
        }
        if(names > 1 && n < best) { best = n; strcpy(b, t); }
    }
    sci_fail("Not enough values", b);
}

static bool typed(int i)                                /* a value the student gave, not a constant or a count */
{
    return shown(i) && !F->f[i].opts && !((F->f[i].flags & SF_EXACT) && (!whole3() || (F->f[i].flags & SF_DEF))) && !isnan(S->v[i]);
}
/* what a quantity of these units can be in a question, for a row with no .lo and .hi of its own */
static struct { sci_unit_t const *u; float lo, hi; } const usual[] = {
    { SU_CONC, 0, 60 }, { SU_DENS, 1e-5, 25 }, { SU_GDM, 0, 5000 }, { SU_KJMOL, -20000, 20000 }, { SU_VOL, 5e-5, 1e5 }, { SU_VOLCM, 0.05, 1e12 }, { SU_MOL, 0, 1e7 } };

static bool doubt(int i, double lo, double hi)
{
    sci_field_t const *f = &F->f[i];
    if(lo == hi || (val[i] >= lo && val[i] <= hi)) return false;
    char t[40], w[44] = "";
    typed_text(S->txt[i], t, sizeof t);
    if(!given(i) || strspn(S->txt[i], "0123456789.E-") != strlen(S->txt[i])) snprintf(t, sizeof t, "%s", sci_n(in_unit(i), 3));
    /* the units that would make it usual */
    if(given(i) && f->units) for(int k = 0, n = 0; f->units[k].name && n < 4; k++) {
        double x = S->v[i] * f->units[k].k + f->units[k].a;
        if(k != S->unit[i] && x >= lo && x <= hi) { snprintf(w + strlen(w), sizeof w - strlen(w), "%s%s", n ? ", " : ". Is it in ", f->units[k].name); n++; }
    }
    sci_check("!Check the %s: %s=%s %s%s%s", f->units ? "unit" : "value", f->name, t, f->units ? f->units[S->unit[i]].name : "", w, w[0] ? "?" : "");
    return true;
}
void sci_doubt(char sym, double lo, double hi)
{
    int i = field_of(sym);
    if(i >= 0 && shown(i) && !isnan(val[i])) doubt(i, lo, hi);
}

/* by the answers: values far from what is usual, values not used, what was counted */
static void checks(void)
{
    char un[60] = "";
    int ones = 0;
    bool odd = false;
    for(int i = 0; i < F->nf; i++) {                    /* the numbers of an equation, each 1: perhaps nobody balanced it */
        sci_field_t const *f = &F->f[i];
        if((f->flags & SF_ASK) && f->ph && !strncmp(f->ph, "(1, 2", 5) && shown(i) && given(i) && (seen >> i & 1)) ones = val[i] == 1 && ones >= 0 ? ones + 1 : -1;
    }
    if(ones > 1) sci_check("!Taken as 1 : 1. Is the equation balanced?");
    for(int i = 0; i < F->nf; i++) {
        sci_field_t const *f = &F->f[i];
        double lo = (double)f->lo, hi = (double)f->hi;
        if((f->flags & SF_MR) && lo == hi) { lo = 0.99; hi = 1e5; }
        for(unsigned k = 0; lo == hi && f->units && k < sizeof usual / sizeof *usual; k++) if(usual[k].u == f->units) { lo = (double)usual[k].lo; hi = (double)usual[k].hi; }
        if(!shown(i) || f->opts || isnan(val[i])) continue;
        if(!given(i) && !(seen >> i & 1)) continue;
        char t[40];
        typed_text(S->txt[i], t, sizeof t);
        if(given(i) || !odd) odd |= doubt(i, lo, hi);       /* (what comes from an odd value is odd too: said once) */
        if(given(i) && low_percent(i)) sci_check("%s: %s %%. A proportion? Choose (0 to 1)", f->name, t);
        if(typed(i) && !(seen >> i & 1)) snprintf(un + strlen(un), sizeof un - strlen(un), "%s%s", un[0] ? ", " : "", fname(i));
    }
    if(un[0]) sci_check("Not used: %s", un);
    for(int i = 0; i < F->nf; i++) if(F->f[i].say && shown(i) && (F->f[i].flags & SF_SOFT ? soft_used >> i & 1 : given(i)) && (seen >> i & 1)) sci_check(F->f[i].say, S->txt[i]);
}

bool sci_solve_eqs(void)
{
    if(!F->eq) return true;
    uint32_t start = 0;
    for(int i = 0; i < F->nf; i++) if(!isnan(val[i])) start |= 1u << i;
    soft_used = 0;
    absent = 0;
    while(!failed) {
        bool did = false;
        for(int pass = 0; pass < 2 && !did; pass++)
            for(int e = 0; F->eq[e] && !did; e++) {
                bool on;
                char soft;
                uint32_t all;
                char const *body = eq_body(F->eq[e], &on, &soft);
                if(!on || (soft != 0) != (pass == 1)) continue;
                if(soft && !isnan(val[field_of(soft)])) continue;
                if(symbols(body, &all) == 1) did = do_eq(e, body, all);
                if(did && soft) absent |= 1u << field_of(soft);
            }
        if(did) continue;
        int open = -1;
        for(int i = F->nf - 1; i >= 0; i--)
            if((F->f[i].flags & SF_SOFT) && shown(i) && isnan(val[i])) { open = i; break; }
        if(open < 0) break;
        val[open] = F->f[open].def;
        soft_used |= 1u << open;
    }
    if(failed) return false;
    uint32_t agree = 0;
    /* an equation with every value known that was not used to find one: the values must agree */
    for(int e = 0; F->eq[e]; e++) {
        bool on, used = false;
        char soft;
        uint32_t all;
        char const *body = eq_body(F->eq[e], &on, &soft);
        if(!on || soft || symbols(body, &all)) continue;
        for(int k = 0; k < nstep; k++) used |= step[k].eq == e;
        if(used || !(all & real) || (all & soft_used)) continue;
        agree |= all;
        nnd = 0;
        ps = body;
        int l = p_sum();
        ps++;
        int r = p_sum();
        double a = value(l), b = value(r), rounding = 1e-9 * fmax(widest(l), widest(r));     /* 0=31-5.7*5.5 */
        if(fabs(a - b) > rounding && fabs(a - b) > 0.02 * (fabs(a) > fabs(b) ? fabs(a) : fabs(b))) {
            char t[80];
            for(int i = 0; i < F->nf; i++) if(F->f[i].sym == body[0]) { snprintf(t, sizeof t, "%s: %s or %s?", F->f[i].name, sci_n(a, 3), sci_n(b, 3)); }
            return sci_fail("The values don't agree", t);
        }
    }
    /* the answers: what was empty; the steps of the working when there is nothing else */
    uint32_t want = 0, need = 0;
    for(int pass = 0; pass < 2 && !want; pass++)
        for(int i = 0; i < F->nf; i++)
            if(!(start >> i & 1) && !(soft_used >> i & 1) && !isnan(val[i]) && !(F->f[i].flags & (SF_HIDE | SF_IN))
               && (pass || !(F->f[i].flags & SF_STEP)) && shown(i) && gdep[i]) want |= 1u << i;
    if(!want) {
        bool empty = false;
        for(int i = 0; i < F->nf; i++) empty |= shown(i) && isnan(S->v[i]) && !(F->f[i].flags & SF_SOFT);
        if(!empty) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
        for(int i = 0; i < F->nf; i++) if(soft_used >> i & 1) val[i] = NAN;
        not_enough();
        return false;
    }
    for(int i = 0; i < F->nf; i++) if(want >> i & 1) need |= sdep[i];
    for(int k = 0; k < nstep; k++) if(need >> k & 1) {
        bool on;
        char soft;
        uint32_t all;
        symbols(eq_body(F->eq[step[k].eq], &on, &soft), &all);
        seen |= all;
    }
    for(int k = 0; k < nstep; k++) if(agree >> step[k].f & 1) agree |= gdep[step[k].f];
    seen |= agree;
    /* the equation's numbers are missing and something typed could not be used, or their rows were asked for */
    bool idle = false;
    for(int i = 0; i < F->nf; i++) idle |= typed(i) && !(seen >> i & 1);
    for(int i = 0; i < F->nf; i++) if((F->f[i].flags & SF_ASK) && shown(i) && isnan(val[i])) {
        int w = F->f[i].when ? field_of(F->f[i].when) : -1;
        if(!idle && (w < 0 || S->v[w] == F->f[w].def)) continue;
        char t[128];
        int o = snprintf(t, sizeof t, "Fill in: ");
        for(int j = i, c = 0; j < F->nf; j++) if((F->f[j].flags & SF_ASK) && shown(j) && isnan(val[j]) && o < 50) o += snprintf(t + o, sizeof t - o, "%s%s", c++ ? ", " : "", TR(F->f[j].name));
        out_clear();
        return sci_fail("Not enough values", t);
    }
    for(int k = 0; k < nstep; k++) if(need >> k & 1) step_lines(k, want >> step[k].f & 1);
    for(int i = 0; i < F->nf; i++) if(want >> i & 1) {
        double w = fabs(val[i] - round(val[i]));
        if((F->f[i].flags & SF_WHOLE) && w > 0.05 && w > 0.05 * fabs(val[i])) {
            char t[60];
            snprintf(t, sizeof t, "%s would be %s", F->f[i].name, sci_n(val[i], 3));
            if(F->f[i].flags & SF_SOFT) return sci_fail("The values don't agree", t);
            sci_check("!Check the values: %s", t);
        }
        sci_ans(F->f[i].name, in_unit(i), F->f[i].units ? F->f[i].units[S->unit[i]].name : "", ans_sf(i));
    }
    return true;
}

//--- Drawing: rows --------------------------------------------------------------------------------

enum { I_HEAD, I_GRID, I_FIELD, I_ACC, I_EXEC };
static struct { uint8_t t, i; } it[SCI_NF + SCI_ROWS + 4];
static int nit, line, col, off;

static int grid_cols(void) { return F->grid->cols - (F->grid->more && !sci_opt(F->grid->more)); }
static bool row_filled(int r)
{
    for(int c = 0; c < grid_cols(); c++) if(F->grid->kind[c] != 's' && S->row[r].cell[c][0]) return true;
    return false;
}
static int grid_rows(void)
{
    if(F->grid->names) return F->grid->rows;
    int n = 0;
    for(int r = 0; r < F->grid->rows; r++) if(row_filled(r)) n = r + 1;
    return n < F->grid->rows ? n + 1 : n;
}
static bool numbers(void)                       /* it has numbers to round (Balance an Equation has none) */
{
    if(F->exact) return false;
    if(F->grid && strchr(F->grid->kind, 'n')) return true;
    for(int i = 0; i < F->nf; i++) if(F->f[i].sym && !(F->f[i].flags & SF_MR)) return true;
    return false;
}
static void items(void)
{
    nit = 0;
    if(F->sync) F->sync();
    if(F->grid) {
        it[nit].t = I_HEAD; it[nit++].i = 0;
        for(int r = 0; r < grid_rows(); r++) { it[nit].t = I_GRID; it[nit++].i = (uint8_t)r; }
    }
    for(int i = 0; i < F->nf; i++) if(shown(i)) { it[nit].t = I_FIELD; it[nit++].i = (uint8_t)i; }
    if(numbers()) it[nit++].t = I_ACC;
    it[nit++].t = I_EXEC;
    if(line >= nit) line = nit - 1;
    if(F->grid && line < 1) line = 1;
}

/* a coded string (sci.h) as an expression: 1 a fraction, 3 a root, 4 a power, 2 to the next part */
static expr_t *coded(char const *s)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return NULL;
    cursor_t c = { e, 0 };
    while(*s) {
        unsigned ch = (uint8_t)*s++;
        if(ch == 2) m2_right(&c);
        else if(ch == 1) m2_insert_template(&c, IT_FRAC);
        else if(ch == 3) m2_insert_template(&c, IT_SQRT);
        else if(ch == 4) m2_insert_template(&c, IT_POW);
        else if(ch >= 0x81 && ch <= 0x83 && *s == '(') { m2_insert_char(&c, (uint16_t)(TOK_SIN + ch - 0x81)); s++; }    /* sin( cos( tan( */
        else {
            if((ch == 0xe5 || ch == 0xe6 || ch == 0xe7 || ch == 0xe9 || ch == 0x7f) && *s) ch = ch << 8 | (uint8_t)*s++;
            m2_insert_char(&c, (uint16_t)ch);
        }
    }
    m2_set_small(e);
    return e;
}

/* a formula as it was typed, to the coded string; false: something in it that is not for a form (sin, a list) */
static bool to_coded(expr_t const *e, char *o, int *n, int size)
{
    for(int i = 0; i < e->n; i++) {
        item_t const *t = &e->it[i];
        if(*n > size - 6) return false;
        if(t->kind == IT_CHAR) {
            if(t->code >= TOK_SIN && t->code <= TOK_TAN) { o[(*n)++] = (char)(0x81 + t->code - TOK_SIN); o[(*n)++] = '('; continue; }
            if(t->code >= TOK_BASE) return false;
            if(t->code > 255) o[(*n)++] = (char)(t->code >> 8);
            o[(*n)++] = (char)t->code;
            continue;
        }
        if(t->kind == IT_NROOT) {           /* (b)^(1/a) */
            o[(*n)++] = '(';
            if(!to_coded(t->b, o, n, size - 8)) return false;
            memcpy(o + *n, ")\4\1""1\2", 5); *n += 5;
            if(!to_coded(t->a, o, n, size - 2)) return false;
            o[(*n)++] = 2; o[(*n)++] = 2;
            continue;
        }
        if(t->kind != IT_FRAC && t->kind != IT_SQRT && t->kind != IT_POW) return false;
        o[(*n)++] = t->kind == IT_FRAC ? 1 : t->kind == IT_SQRT ? 3 : 4;
        if(!to_coded(t->a, o, n, size)) return false;
        o[(*n)++] = 2;
        if(t->kind == IT_FRAC) { if(!to_coded(t->b, o, n, size)) return false; o[(*n)++] = 2; }
    }
    return *n < size;
}
bool sci_ascii(char const *cd, char *out, int size)
{
    expr_t *e = coded(cd);
    if(!e) return false;
    m2_to_ascii(e, out, size);
    m2_free(e);
    return true;
}
/* on one line, for its row: (a+b)/c, \x86(a), a^2 */
static void ex_flat(char const *s, char *o, int size)
{
    int n = 0, d = 0;
    char st[16];
    while(*s && n < size - 6) {
        char const *e = ex_next(s);
        if(*s >= 1 && *s <= 4 && *s != 2) {
            int len = 0;                /* one letter or number needs no brackets */
            while(s[1 + len] > 4 && (isalnum((unsigned char)s[1 + len]) || s[1 + len] == '.')) len++;
            bool br = s[1 + len] != 2, fr = *s == 1;
            if(*s == 3) { o[n++] = '\x86'; br = true; }
            if(*s == 4) {
                if(!br && len == 1 && (s[1] == '2' || s[1] == '3')) { o[n++] = '\xe5'; o[n++] = (char)(0xc0 + s[1] - '0'); s += 3; continue; }
                o[n++] = '^';
            }
            if(br) o[n++] = '(';
            if(d < 15) st[d++] = (char)((fr ? 2 : 0) | br);
        }
        else if(*s == 2) {
            char was = d ? st[--d] : 0;
            if(was & 1) o[n++] = ')';
            if(was & 2) {
                int len = 0;
                while(s[1 + len] > 4 && (isdigit((unsigned char)s[1 + len]) || s[1 + len] == '.')) len++;
                if(!len && ex_letter(s + 1)) len = 1;       /* a/2b would be read as (a/2)b */
                o[n++] = '/';
                if(s[1 + len] != 2) o[n++] = '(';
                if(d < 15) st[d++] = s[1 + len] != 2;
            }
        }
        else if(ex_letter(s)) o[n++] = ex_shown(*s);
        else if((uint8_t)*s >= 0x81 && (uint8_t)*s <= 0x83) { memcpy(o + n, &"sincostan"[((uint8_t)*s - 0x81) * 3], 3); n += 3; }
        else { o[n++] = *s; if(e == s + 2) o[n++] = s[1]; }
        s = e;
    }
    o[n] = 0;
}
char const *sci_flat(char const *cd) { static char t[2][96]; static int k; k ^= 1; ex_flat(cd, t[k], sizeof t[0]); return t[k]; }
bool sci_ex_value(char const *cd, double const *v, double *out)
{
    static char last[96], ascii[200];
    char l[8];
    int n = ex_letters(cd, l);
    value_t keep[8];
    if(strcmp(last, cd)) {
        expr_t *e = coded(cd);
        if(!e) return false;
        m2_to_ascii(e, ascii, sizeof ascii);
        m2_free(e);
        snprintf(last, sizeof last, "%s", cd);
    }
    if(n && !v) return false;
    for(int i = 0; i < n; i++) {
        int k = (uint8_t)l[i] == 0x90 || l[i] == 'x' ? 26 : toupper((unsigned char)l[i]) - 'A';
        keep[i] = ev_vars[k];
        ev_vars[k] = ev_real(v[i]);
    }
    int was = ev_angle;
    ev_angle = ANGLE_DEG;                       /* degrees, whatever the setting is */
    bool ok = ev_value(ascii, out) && isfinite(*out);
    ev_angle = was;
    for(int i = n - 1; i >= 0; i--) ev_vars[(uint8_t)l[i] == 0x90 || l[i] == 'x' ? 26 : toupper((unsigned char)l[i]) - 'A'] = keep[i];
    return ok;
}

/* text with its powers raised and its fractions stacked: \4 .. \2, \1 .. \2 .. \2, and ^ as an answer has it. x after it; on false: only measured */
static int put_maths(int x, int y, osfont_t f, uint16_t c, char const *s, bool on)
{
    osfont_t sm = f == OSF_MATH ? OSF_MENU : OSF_SMALL;
    char t[2][72];
    if(ls != &sci_gcse || !strpbrk(s, "\1\3\4^")) return on ? eq_put(x, y, f, c, s) : x + os_text_width(f, s);
    while(*s) {
        int n = (int)strcspn(s, "\1\2\3\4^"), k = *s == 1 ? 2 : 1, w[2] = { 0, 0 };
        if(n) {
            { int m = n > 71 ? 71 : n; memcpy(t[0], s, m); t[0][m] = 0; }
            x = on ? eq_put(x, y, f, c, t[0]) : x + os_text_width(f, t[0]);
            s += n;
            continue;
        }
        char what = *s++;
        if(what == 2) { x = on ? eq_put(x, y, f, c, ")") : x + os_text_width(f, ")"); continue; }
        if(what == 3) { x = on ? eq_put(x, y, f, c, "\x86(") : x + os_text_width(f, "\x86("); continue; }
        for(int i = 0; i < k; i++) {
            int o = 0, d = 0;
            bool br = what == '^' && *s == '(';
            if(br) s++;
            for(; *s && o < 71; t[i][o++] = *s++) {
                if(what != '^' ? *s == 2 : br ? *s == ')' && !d : o && !isdigit((unsigned char)*s)) break;
                d += *s == '(' ? 1 : *s == ')' ? -1 : 0;
            }
            t[i][o] = 0;
            if(*s && (what != '^' || br)) s++;
            w[i] = os_text_width(sm, t[i]);
        }
        int wide = w[1] > w[0] ? w[1] : w[0];
        if(on && what == 1) {
            eq_put(x + 1 + (wide - w[0]) / 2, y - 2, sm, c, t[0]);
            eq_bar(x, y + 8, x + wide + 1, y + 8, c);
            eq_put(x + 1 + (wide - w[1]) / 2, y + 9, sm, c, t[1]);
        }
        else if(on) eq_put(x, f == OSF_MATH ? y - 3 : y - 1, sm, c, t[0]);
        x += wide + (what == 1 ? 3 : 1);
    }
    return x;
}
static int maths_width(osfont_t f, char const *s) { return put_maths(0, 0, f, 0, s, false); }
static int text_fit(int x, int y, int room, uint16_t fg, char const *t)     /* the maths font, or the menu's when it is too wide */
{
    bool big = maths_width(OSF_MATH, t) <= room;
    return put_maths(x, big ? y : y + 3, big ? OSF_MATH : OSF_MENU, fg, t, true);
}
static void neg(char *t) { for(; *t; t++) if(*t == '-' && (t[1] == '.' || isdigit((unsigned char)t[1]))) *t = '\x87'; }

static void pencil(int y)
{
    static uint16_t const rows[15] = { 0x0018, 0x003c, 0x001e, 0x00ce, 0x01e4, 0x03f0, 0x07f0,
        0x0fe0, 0x1fc0, 0x3f80, 0x7f00, 0xfe00, 0xfc00, 0xf800, 0xf000 };
    for(int j = 0; j < 15; j++) for(int i = 0; i < 15; i++)
        if((rows[j] >> (15 - i)) & 1) eq_bar(at_right(362 + i), y + 4 + j, at_right(362 + i), y + 4 + j, OS_WHITE);
}

/* what is being typed: a number (te) or a formula (fs, fp: where the cursor is) */
static expr_t *te;
static cursor_t *tc;
static char fs[SCI_TXT];
static int fp;
static bool typing_f, caps;             /* caps: letters of a diagram, always capitals (a table's column 'v') */
static bool editing(void) { return te || typing_f; }
static int edit_extra(void)
{
    int w, up, down;
    if(!te) return 0;
    m2_measure(te, &w, &up, &down);
    return up > 6 || down > 24 ? up + (down > 24 ? down : 24) + 2 - 24 : 0;
}
static void draw_edit(int x, int x1, int y, int rh)
{
    if(typing_f) {
        char p[64], a[SCI_TXT];
        sci_pretty(fs, p, sizeof p);
        memcpy(a, fs, fp);
        a[fp] = 0;
        bool big = os_text_width(OSF_MATH, p) + 3 <= x1 - x;
        osfont_t f = big ? OSF_MATH : OSF_MENU;
        eq_put(x, big ? y : y + 3, f, OS_BLACK, p);
        sci_pretty(a, p, sizeof p);
        int cx = x + os_text_width(f, p);
        eq_bar(cx, y + 2, cx + 1, y + 21, OS_BLACK);
        return;
    }
    int w, up, down;
    m2_measure(te, &w, &up, &down);
    field_line(te, tc, x, x1, rh > 24 ? y + 1 + up : y, rh > 24 ? y : y - up, y + rh - 1);
}

static void cell_text(int r, int c, char *t, int size)
{
    if(F->grid->kind[c] == 's') {
        int o = S->row[r].cell[c][0] ? S->row[r].cell[c][0] - '0' : r && S->row[r - 1].cell[c][0] ? S->row[r - 1].cell[c][0] - '0' : 0;
        snprintf(t, size, "%s", row_filled(r) || S->row[r].cell[c][0] || (it[line].t == I_GRID && it[line].i == r) ? opt_at(F->grid->sides, o) : "");
    }
    else if(F->grid->kind[c] == 'f' || F->grid->kind[c] == 't') sci_pretty(S->row[r].cell[c], t, size);
    else { typed_text(S->row[r].cell[c], t, size); neg(t); }
}
static int col_x(int c)
{
    int x0 = F->grid->names ? 118 : 0;
    for(int r = 0; F->grid->names && r < F->grid->rows; r++) { int w = os_text_width(OSF_MENU, F->grid->names[r]) + 10; if(w > x0) x0 = w; }
    return x0 + (list_end(true) - x0) * c / grid_cols();
}

static int label_w;                     /* the values' column */
static void status_hint(char const *h)
{
    int w = os_text_width(OSF_MENU, h);
    eq_bar(36, 1, 43 + w > 232 ? 43 + w : 232, 22, OS_WHITE);
    eq_put(40, 3, OSF_MENU, OS_BLACK, h);
}
static void draw_form(void)
{
    eq_blank();
    eq_title(F->name);
    items();
    int extra = edit_extra(), total = nit * 24;
    int first = F->grid && line == 1 ? 0 : line;
    if(first * 24 < off) off = first * 24;
    int next = (line < nit - 1 ? line + 2 : line + 1) * 24 + extra;
    if(next - off > WINDOW) off = next - WINDOW;
    bool sb = total > WINDOW;
    label_w = 0;
    for(int k = 0; k < nit; k++) if(it[k].t == I_FIELD) {
        int w = os_text_width(OSF_MENU, fname(it[k].i));
        if(w > label_w && w <= 166) label_w = w;
    }
    int const acc_w = os_text_width(OSF_MENU, "Accuracy");      /* (a translation of it may be the widest: a form that is only a table) */
    if(label_w < acc_w) label_w = acc_w;
    if(label_w < 80) label_w = 80;
    int ex = -1, ex1 = 0, ey = 0;
    for(int k = 0; k < nit; k++, page_row_end()) {
        int y = VALUE_Y + 24 * k - off + (k > line ? extra : 0), h = k == line ? 24 + extra : 24, i = it[k].i;
        if(!page_row(y, h, VALUE_Y, TO_TABS)) continue;
        bool on = k == line, lit = on && !editing();
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        char t[64];
        if(it[k].t == I_EXEC) { dsubimage(FR_X + at_right(289), FR_Y + y, &img_eq_execute, 0, lit ? 24 : 0, 90, 24, DIMAGE_NONE); continue; }
        if(it[k].t == I_HEAD) {
            for(int c = 0; c < grid_cols(); c++) eq_put(col_x(c) + 6, y + 4, OSF_MENU, EQ_BLUE, F->grid->head[c]);
            eq_bar(0, y + 23, list_end(sb), y + 23, GREY);
            continue;
        }
        if(it[k].t == I_GRID) {
            if(F->grid->names) eq_put(4, y + 3, OSF_MENU, OS_BLACK, F->grid->names[i]);
            for(int c = 0; c < grid_cols(); c++) {
                int x = col_x(c), x1 = c + 1 < grid_cols() ? col_x(c + 1) - 1 : list_end(sb);
                if(c) eq_bar(x, y, x, y + h - 1, GREY);
                bool here = on && c == col;
                if(here && editing()) { ex = x + 4; ex1 = x1; ey = y; continue; }
                if(here) { eq_bar(x + (c > 0), y, x1, y + 23, OS_BLACK); }
                cell_text(i, c, t, sizeof t);
                text_fit(x + 4, y, x1 - x - 6, here ? OS_WHITE : OS_BLACK, t);
            }
            continue;
        }
        if(lit) eq_bar(0, y, list_end(sb), y + 23, OS_BLACK);
        int ly = y + extra / 2 * on;
        if(it[k].t == I_ACC) {
            eq_put(18, y + 3, OSF_MENU, fg, "Accuracy");
            eq_put(18 + label_w + 10, y + 3, OSF_MENU, fg, opt_at(acc_opts, S->acc));
            if(lit) db_chevron(y, fg);
            continue;
        }
        sci_field_t const *f = &F->f[i];
        int x = eq_put(18, ly + 3, OSF_MENU, fg, fname(i)) + 10, xv = 18 + label_w + 10;
        if(xv > x) x = xv;
        if(f->opts) {
            eq_put(x, y + 3, OSF_MENU, fg, opt_at(f->opts, (int)S->v[i]));
            if(lit) db_chevron(y, fg);
            continue;
        }
        char const *u = f->units ? f->units[S->unit[i]].name : "";
        bool many = f->units && f->units[1].name;
        char mr[16] = "";
        if((f->flags & SF_MR) && !isnan(S->v[i]) && (isalpha((unsigned char)S->txt[i][0]) || S->txt[i][0] == '(')) {
            snprintf(mr, sizeof mr, "%.1f", S->v[i]);
            u = mr;
        }
        int ur = at_right(358), ux = ur - os_text_width(OSF_MENU, u);
        if(lit && many) {               /* the unit: LEFT and RIGHT change it */
            ux -= 15;
            eq_put(ux - 15, ly + 3, OSF_MENU, fg, "\xe6\x90");
            eq_put(ur - 11, ly + 3, OSF_MENU, fg, "\xe6\x91");
        }
        if(on && editing()) { ex = x; ex1 = u[0] && !mr[0] ? ux - 6 : at_right(377); ey = y; if(!mr[0]) eq_put(ux, ly + 3, OSF_MENU, fg, u); continue; }
        eq_put(ux, ly + 3, OSF_MENU, fg, u);
        if(lit) pencil(y);
        if(isnan(S->v[i])) { if(f->ph && x + maths_width(OSF_MENU, f->ph) < ux - 6) put_maths(x, y + 3, OSF_MENU, lit ? fg : GREY, f->ph, true); continue; }
        if(f->flags & (SF_EXPR | SF_ALG)) { bool lw = m2_lower; m2_lower &= !(f->flags & SF_CAPS); ex_flat(ex_of(i), t, sizeof t); m2_lower = lw; }
        else if(mr[0]) sci_pretty(S->txt[i], t, sizeof t); else { typed_text(S->txt[i], t, sizeof t); neg(t); }
        int room = lit && many ? ux - 21 : ux - 6, w = os_text_width(OSF_MENU, t), le = 18 + os_text_width(OSF_MENU, fname(i)) + 8;
        if(x + w > room) x = room - w > le ? room - w : le;         /* a long one starts further left */
        text_fit(x, y, room - x, fg, t);
    }
    if(ex >= 0) draw_edit(ex, ex1, ey, 24 + extra);
    if(te && it[line].t == I_FIELD && (F->f[it[line].i].flags & SF_ALG)) status_hint("[TOOLS]: < \x10 > \x12 =");
    else if(typing_f && !caps && fp && isalpha((unsigned char)fs[fp - 1])) status_hint("[\xe6\x92][\xe6\x93]: Co or CO");
    else if(!editing() && it[line].t == I_GRID && F->grid->kind[col] == 's') status_hint("[OK]: changes it");
    else if(!editing() && it[line].t == I_FIELD && !F->f[it[line].i].opts && !isnan(S->v[it[line].i])) status_hint("[DEL]: make unknown");
    if(sb) {
        int track = at_bottom(192) - VALUE_Y, y0 = VALUE_Y + track * off / total, y1 = y0 + track * WINDOW / total - 1;
        eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
        eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    }
    eq_tab_bar(TB_SETUP);
}

//--- Drawing: the result ----------------------------------------------------------------------------

typedef struct { int8_t a; uint8_t h; wvline_t w; } rrow_t;      /* a: an answer; -1: a line; -2: "Working" */
static rrow_t *rr;
static int nrr, rtop;
static expr_t *rex[NLINE];
static int nrex;

static void rows_free(void)
{
    for(int i = 0; i < nrex; i++) m2_free(rex[i]);
    free(rr);
    rr = NULL;
    nrex = nrr = 0;
}
static bool two_rows(int i)
{
    int w = 6 + os_text_width(OSF_MENU, ans[i].name) + 12 + maths_width(OSF_MATH, ans[i].val) + 6 + os_text_width(OSF_MENU, ans[i].unit);
    if(w > at_right(372)) return true;
    char u[36];                             /* 370 for 365.5: two figures lose so much that the fuller value gets its room */
    return fuller(i, 3, u, sizeof u) && fuller(i, 4, u, sizeof u) && w + 10 + os_text_width(OSF_MENU, u) > at_right(372);
}
/* V200VI: a line in the language: whole, before it is cut into rows (a piece of it is in no table), then the words in its
   fractions, roots and powers ("speed=" distance over time) and its units: those are drawn letter by letter, not looked up */
static char const *line_shown(char const *en, char *o, int size)
{
    if(!lang_cur) return en;
    char const *s = TR(en);
    bool const whole = strcmp(s, en) != 0, formula = strchr(en, '=') != NULL;
    char line[400];
    snprintf(line, sizeof line, "%s", s);       /* (its own place: the next lookups take TR's) */
    int k = 0, depth = 0;
    for(char const *p = line; *p && k < size - 2; ) {
        uint8_t const c = (uint8_t)*p;
        int l = 0, end;
        while(((p[l] | 32) >= 'a' && (p[l] | 32) <= 'z') || (l && p[l] == ' ')) l++;
        end = l;
        while(end && p[end - 1] == ' ') end--;
        bool const unit = !whole && k > 1 && o[k - 1] == ' ' && o[k - 2] >= '0' && o[k - 2] <= '9';      /* "3 days=" */
        /* "mass=density x volume=": a word with a sign on both sides */
        uint8_t const pre = k ? (uint8_t)o[k - 1] : '=', post = (uint8_t)p[l];
        bool const factor = !whole && formula && strchr("=+-(\2\x87\x99\xa9\xb9", pre) && (!post || strchr("=+-)\1\x87\x99\xa9\xb9", post));
        if((depth > 0 || unit || factor) && end > 2 && end < 60 && (uint8_t)p[l] < 0xe5) {
            char w[60];
            memcpy(w, p, (size_t)end);
            w[end] = 0;
            char const *t = TR(w);
            int const n = (int)strlen(t);
            if(k + n + 1 < size) { memcpy(o + k, t, (size_t)n); k += n; }
            p += end;
            continue;
        }
        int n = l ? l : (c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0xe9 || c == 0x7f) && p[1] ? 2 : 1;
        if(c == 1) depth += 2;                  /* (a fraction has two parts, each ended by a 2) */
        else if(c == 3 || c == 4) depth++;
        else if(c == 2 && depth) depth--;
        if(k + n >= size) break;
        memcpy(o + k, p, (size_t)n);
        k += n;
        p += n;
        /* a word after an accented letter is the rest of a translated one */
        if(n == 2) while((*p | 32) >= 'a' && (*p | 32) <= 'z' && k < size - 1) o[k++] = *p++;
    }
    o[k] = 0;
    return o;
}
static void lines_to_rows(int from, int to)
{
    char shown_as[480];
    bool lw = m2_lower;
    m2_lower = false;
    for(int i = from; i < to && nrr < 236; i++) {
        expr_t *e = rex[nrex] = coded(line_shown(ln_t[i], shown_as, sizeof shown_as));
        if(!e) break;
        nrex++;
        wvline_t L[8];
        int n = wv_wrap(e, L, 0, 8, FR_W - 20);
        for(int j = 0; j < n && nrr < 240; j++) { rr[nrr].a = -1; rr[nrr].h = (uint8_t)wv_line_h(&L[j]); rr[nrr++].w = L[j]; }
    }
    m2_lower = lw;
}
static void rows_build(void)
{
    rows_free();
    rtop = 0;
    rr = malloc(256 * sizeof *rr);
    if(!rr) return;
    lines_to_rows(0, nup);
    for(int i = 0; i < nans; i++) { rr[nrr].a = (int8_t)i; rr[nrr++].h = two_rows(i) ? 44 : 26; }
    lines_to_rows(nup, nck);
    if(nln > nck) { rr[nrr].a = -2; rr[nrr++].h = 21; }
    lines_to_rows(nck, nln);
#ifdef M2_HOST
    if(getenv("SIM_TEXTLOG")) {             /* the whole result, for tests and bin/play (x 900: not where it is drawn) */
        for(int i = 0; i < nans; i++) fprintf(stderr, "TEXT 900 %d %s = %s %s\n", i, ans[i].name, ans[i].val, ans[i].unit);
        for(int i = 0; i < nln; i++) {
            fprintf(stderr, "TEXT 900 %d | ", 20 + i);
            char st[12];
            int d = 0;
            for(char const *p = ln_t[i]; *p; p++) {
                if(*p == 1 && d < 11) { st[d++] = '/'; fputs("{", stderr); }
                else if(*p == 3 && d < 11) { st[d++] = ')'; fputs("sqrt(", stderr); }
                else if(*p == 4 && d < 11) { st[d++] = '}'; fputs("^{", stderr); }
                else if(*p == 2 && d) { char c = st[d - 1]; if(c == '/') { fputs("}/{", stderr); st[d - 1] = '}'; } else { fputc(c, stderr); d--; } }
                else fputc(*p, stderr);
            }
            fputc('\n', stderr);
        }
    }
#endif
}
static int row_high(int i) { return rr[i].h; }
static read_page_t res_page(void) { return (read_page_t){ nrr, VALUE_Y, VALUE_Y + WINDOW + 3, row_high, false }; }      /* (3: the gap under a line) */
static void draw_rows(void)
{
    read_page_t const pg = res_page();
    int const y1 = VALUE_Y + WINDOW, end = read_fits(&pg, rtop), y0 = read_y(&pg, rtop);
    int y = y0;
    bool lw = m2_lower;
    m2_lower = false;
    for(int i = read_line(&pg, rtop); i < nrr && (i < end || page_row(y, rr[i].h, y0, TO_TABS)); page_row_end(), y += rr[i++].h) {
        rrow_t const *r = &rr[i];
        if(r->a == -2) { eq_put(4, y + 1, OSF_MENU, EQ_BLUE, "Working"); eq_bar(4 + os_text_width(OSF_MENU, "Working") + 8, y + 10, list_end(true) - 4, y + 10, GREY); continue; }
        if(r->a < 0) { wv_draw_at(&r->w, 4, y, OS_BLACK, y0, i < end ? y1 : TABS_END); continue; }
        char t[sizeof ans[0].val];
        bool two = r->h > 30;
        strcpy(t, ans[r->a].val);
        neg(t);
        int nx = eq_put(6, y + 4, OSF_MENU, OS_BLACK, ans[r->a].name);
        int uw = os_text_width(OSF_MENU, ans[r->a].unit), vw = maths_width(OSF_MATH, t);
        bool big = vw + uw + 20 < at_right(372);
        if(!big) vw = maths_width(OSF_MENU, t);
        int x = two ? at_right(370) - uw - 6 - vw : nx + 12, vy = two ? y + 19 : y, x0 = x;
        x = put_maths(x, big ? vy : vy + 3, big ? OSF_MATH : OSF_MENU, EQ_BLUE, t, true) + 6;
        x = eq_put(x, vy + 4, OSF_MENU, EQ_BLUE, ans[r->a].unit);
        char u[36];                         /* what it was before rounding: at the right, or left of the value on a second row */
        for(int sf = 8; sf > 3 && fuller(r->a, sf, u, sizeof u); sf--) {
            int w = os_text_width(OSF_MENU, u);
            if((two ? 16 + w + 10 : x + 10 + w) > (two ? x0 : at_right(372))) continue;
            eq_put(two ? 16 : at_right(372) - w, vy + 4, OSF_MENU, GREY, u);
            break;
        }
    }
    m2_lower = lw;
    read_bar(&pg, rtop);
}
static void draw_result(void)
{
    eq_blank();
    if(!rtop) eq_title(F->name);
    draw_rows();
    eq_tab_bar(TB_SOLVED);
}
//--- Pages: tables to read, notes ---------------------------------------------------------------------

extern bopti_image_t img_sys_status;
/* V200FONT: in the letters of readtext.h; GCSE's rows with fractions and powers in them stay Casio's, on the same base line */
static char const *const *pg_rows;          /* the page's rows, or NULL: the note's lines */
static char const *pg_title, *pg_note;
static char *lines[40];                     /* the note, wrapped at its spaces: '-' begins a sentence, ' ' goes on */
static int pg_n, pg_top;
static char pg_sep='|';      /* between a note's sentences */
static int line_high(int i) { (void)i; return rt_sized() ? rt_high() + 3 : 22; }
static read_page_t page_now(void) { return (read_page_t){ pg_n, VALUE_Y, FR_H, line_high, false }; }
static bool page_maths(char const *s) { return !rt_sized() || (ls == &sci_gcse && strpbrk(s, "\1\3\4^")); }
static int page_put(int x, int y, uint16_t c, char const *s, bool bold)
{
    if(page_maths(s)) return put_maths(x, y + 1 + rt_base() - 14, OSF_MENU, c, s, true);
    return x + rt_text(FR_X + x, FR_Y + y + 1, c, pg_rows ? TR(s) : s, bold);      /* (a note is in the language already) */
}
static int page_width(char const *s, bool bold) { return page_maths(s) ? maths_width(OSF_MENU, s) : rt_width(TR(s), bold); }

static void note_free(void) { if(!pg_rows) while(pg_n) free(lines[--pg_n]); }
/* at: a place in the note; its line now */
static int note_wrap(int at)
{
    int line = 0;
    note_free();
    for(char const *p = pg_note; *p && pg_n < 40; ) {
        char t[120];
        int o = 0, sp = -1;
        bool dot = p == pg_note || p[-1] == pg_sep;
        while(p[o] && p[o] != pg_sep && o < 110) {
            uint8_t const c = (uint8_t)p[o];
            int const n = (c == 0x7f || c >= 0xe5) && p[o + 1] ? 2 : 1;     /* (a character is never cut in two) */
            memcpy(t + o, p + o, (size_t)n);
            t[o + n] = 0;
            if(rt_width(t, false) > FR_W - 30) break;
            if(c == ' ') sp = o;
            o += n;
        }
        bool cut = p[o] && p[o] != pg_sep;
        if(cut && sp > 0) o = sp;
        char *l = malloc(o + 3);
        if(!l) break;
        l[0] = dot ? '-' : ' ';
        memcpy(l + 1, p, o);
        l[o + 1] = 0;
        if(p - pg_note <= at) line = pg_n;
        lines[pg_n++] = l;
        p += o;
        if(*p == ' ' || *p == pg_sep) p++;
    }
    return line;
}
static int note_at(int line)                /* where line begins in the note */
{
    int at = 0;
    for(int i = 0; i < line; i++) at += (int)strlen(lines[i] + 1) + 1;
    return at;
}
static void page_draw(void)
{
    rt_page();
    os_clear();
    if(pg_top) os_status(&img_sys_status); else db_title(pg_title);
    read_page_t const pg = page_now();
    int const y0 = read_y(&pg, pg_top), high = line_high(0);
    for(int r = read_line(&pg, pg_top), y = y0; r < pg_n && page_row(y, high, y0, TO_PAGE); r++, y += high, page_row_end()) {
        char const *s = pg_rows ? pg_rows[r] : lines[r];
        if(!pg_rows) { if(s[0] == '-') eq_bar(6, y + rt_base() - 6, 8, y + rt_base() - 4, EQ_BLUE); page_put(14, y, OS_BLACK, s + 1, false); continue; }
        char const *tab = strchr(s, '\t');
        bool const head = s[0] == '#', bold = head && rt_sized();
        uint16_t const c = head ? EQ_BLUE : OS_BLACK;
        char a[64];
        snprintf(a, sizeof a, "%s", s + head);
        if(tab && tab - s - head < (int)sizeof a) a[tab - s - head] = 0;
        page_put(6, y, c, a, bold);
        if(tab) page_put(at_right(head ? 376 : 368) - page_width(tab + 1, bold), y, c, tab + 1, bold);
        if(head) eq_bar(0, y + high - 1, list_end(true), y + high - 1, GREY);
    }
    read_bar(&pg, pg_top);
    rt_sign();
}
/* what is on the page, and its rows; at: a place in the note; its line */
static int page_set(char const *title, char const *const *page, char const *note, int at)
{
    pg_title = title;
    pg_rows = page;
    pg_note = note;
    pg_n = 0;
    rt_page();
    if(!page) return note_wrap(at);
    while(page[pg_n]) pg_n++;
    return 0;
}
static bool find_here(void);
static bool topic_here(note_hit_t *h);
/* from: the line of its text (V200SUBJSEARCH) that is to be the first on show; 0: from its title on */
static bool read_page(char const *title, char const *const *page, char const *note, int from)
{
    bool keep = rr != NULL;
    rrow_t *rr0 = rr;
    int nrr0 = nrr, rtop0 = rtop, nrex0 = nrex;
    char *own = lang_list(note);            /* V200LANGTEXT: whole, then wrapped */
    if(own) note = own;
    int start = 0;                          /* where that line begins in a note */
    if(note) for(int k = from; k > 0 && note[start]; start++) k -= note[start] == pg_sep;
    pg_top = page_set(title, page, note, start);
    if(from > 0) pg_top = page ? from + 1 : pg_top + 1; else pg_top = 0;
    read_page_t const first = page_now();
    if(pg_top > read_last(&first)) pg_top = read_last(&first);
    bool home = false;
    key_wait_release();
    while(1) {
        page_draw();
        dupdate();
        int k = key_wait();
        if(k == K_CATALOG) {                /* (the result under it is worked out again, and other pages are read meanwhile) */
            read_page_t const pg = page_now();
            int const was = !pg_top ? 0 : note ? note_at(read_line(&pg, pg_top)) + 1 : pg_top;
            note_free();
            pg_title = pg_note = NULL;
            pg_rows = NULL;
            home = find_here();
            rr0 = rr; nrr0 = nrr; rtop0 = rtop; nrex0 = nrex;
            keep = rr != NULL;
            if(home) { pg_n = 0; break; }
            int const l = page_set(title, page, note, was - (was > 0));
            pg_top = !was ? 0 : note ? l + 1 : was;
            continue;
        }
        if(k == K_HOME) { home = true; break; }
        if(k == K_BACK || k == K_AC || (note && (k == K_OK || k == K_EXE))) break;
        read_page_t const pg = page_now();
        int const at = note && pg_top ? note_at(read_line(&pg, pg_top)) : 0;
        if(rt_tools(k, page_draw)) {
            if(note) { int const was = rt_hold(at + (pg_top > 0)), l = note_wrap(was - (was > 0)); pg_top = was ? l + 1 : 0; }
            read_page_t const now = page_now();
            if(pg_top > read_last(&now)) pg_top = read_last(&now);
        }
        else pg_top = read_key(&pg, k, pg_top);
    }
    note_free();
    free(own);
    pg_title = pg_note = NULL;              /* (they are the subject's: tests/latetest.py) */
    pg_rows = NULL;
    if(keep) { rr = rr0; nrr = nrr0; rtop = rtop0; nrex = nrex0; }
    return home;
}

/* a page to read from outside the forms (vnsch.c): the sentences are divided by \037, for a | is maths there; true: HOME */
bool sci_note_page(char const *title, char const *note)
{
    LATE(sci);
    pg_sep = '\037';
    bool const home = read_page(title, NULL, note, 0);
    pg_sep = '|';
    return home;
}

//--- Graphs ---------------------------------------------------------------------------------------------

static double gx0, gx1, gy0, gy1;
#define GX0 62
#define GY1 196                             /* the axes' corner, on the screen */
static int px_x(double x) { return GX0 + (int)lround((x - gx0) / (gx1 - gx0) * (at_right(376) - GX0)); }
static int px_y(double y) { return at_bottom(GY1) - (int)lround((y - gy0) / (gy1 - gy0) * (at_bottom(GY1) - 34)); }
void sci_axes(double x0, double x1, double y0, double y1, char const *xn, char const *yn)
{
    gx0 = x0; gx1 = x1; gy0 = y0; gy1 = y1;
    os_clear();
    db_status(F->name);
    int b = at_bottom(GY1), r = at_right(380);
    if(!xn) return;
    char const *t;
    if(yn) {
        eq_bar(GX0 - 1, 30, GX0, b, OS_BLACK);
        t = sci_n(y1, 0);
        eq_put(GX0 - 6 - os_text_width(OSF_MENU, t), 28, OSF_MENU, OS_BLACK, t);
        t = sci_n(y0, 0);
        eq_put(GX0 - 6 - os_text_width(OSF_MENU, t), b - 10, OSF_MENU, OS_BLACK, t);
        eq_put(4, 46, OSF_MENU, EQ_BLUE, yn);
    }
    eq_bar(GX0 - 1, b, r, b + 1, OS_BLACK);
    t = sci_n(x1, 0);
    eq_put(r - os_text_width(OSF_MENU, t), b + 4, OSF_MENU, OS_BLACK, t);
    t = sci_n(x0, 0);
    eq_put(GX0, b + 4, OSF_MENU, OS_BLACK, t);
    eq_put((GX0 + r - os_text_width(OSF_MENU, xn)) / 2, b + 4, OSF_MENU, EQ_BLUE, xn);
}
void sci_plot(double x0, double y0, double x1, double y1, uint16_t c)
{
    int a = px_x(x0), b = px_y(y0), p = px_x(x1), q = px_y(y1);
    int n = abs(p - a) > abs(q - b) ? abs(p - a) : abs(q - b);
    for(int i = 0; i <= n; i++) {
        int x = a + (n ? (p - a) * i / n : 0), y = b + (n ? (q - b) * i / n : 0);
        eq_bar(x, y, x, y + 1, c);
    }
}
void sci_dot(double x, double y, uint16_t c) { int a = px_x(x), b = px_y(y); eq_bar(a - 2, b - 2, a + 2, b + 2, c); }
void sci_ring(double x, double y, bool full)
{
    int a = px_x(x), b = px_y(y);
    for(int j = -5; j <= 5; j++) for(int i = -5; i <= 5; i++) {
        int d = i * i + j * j;
        if(d <= 28) eq_bar(a + i, b + j, a + i, b + j, full || d > 14 ? 0x001f : OS_WHITE);
    }
}
void sci_tick(double x, double y)
{
    if(!isnan(x)) { int a = px_x(x), b = at_bottom(GY1); char const *t = sci_n(x, 0); eq_bar(a, b + 1, a, b + 4, OS_BLACK); eq_put(a - os_text_width(OSF_MENU, t) / 2, b + 4, OSF_MENU, OS_BLACK, t); }
    if(!isnan(y)) { int b = px_y(y); char const *t = sci_n(y, 0); eq_bar(GX0 - 5, b, GX0 - 1, b, OS_BLACK); eq_put(GX0 - 8 - os_text_width(OSF_MENU, t), b - 9, OSF_MENU, OS_BLACK, t); }
}
void sci_note_at(double x, double y, char const *s) { eq_put(px_x(x) + 6, px_y(y) - 8, OSF_MENU, OS_BLACK, s); }

//--- Typing -----------------------------------------------------------------------------------------------

/* "1.41*10^(-5)" or "1.41E-5" or "25.0": a literal: its canonical text; false: an expression */
static bool literal(char const *a0, char *t)
{
    /* the evaluator's text of it: (2.0*10^(~4)), -(2.0*10^3), ~ and - a minus */
    char b[40], *a = b;
    int m = 0;
    if(strlen(a0) > 38) return false;
    for(char const *p = a0; *p; p++) b[m++] = *p == '~' ? '-' : *p;
    b[m] = 0;
    int sg = *a == '-' && a[1] == '(';
    if(a[sg] == '(' && b[m - 1] == ')') {
        int d = 0, i = sg;
        for(; a[i]; i++) { d += (a[i] == '(') - (a[i] == ')'); if(!d) break; }
        if(i == m - 1) { b[m - 1] = 0; if(sg) b[1] = '-'; a++; }
    }
    int n = 0, dots = 0, digits = 0;
    if(*a == '-') t[n++] = *a++;
    while(isdigit((unsigned char)*a) || *a == '.') { dots += *a == '.'; digits += *a != '.'; if(n > 14) return false; t[n++] = *a++; }
    t[n] = 0;
    if(!digits || dots > 1) return false;
    if(!*a) return true;
    if(!strncmp(a, "*10^", 4)) a += 4;
    else if(*a == 'E') a++;
    else return false;
    bool br = *a == '(';
    if(br) a++;
    char *e;
    long x = strtol(a, &e, 10);
    if(e == a) return false;
    if(br) { if(*e != ')') return false; e++; }
    if(*e || x > 99 || x < -99) return false;
    snprintf(t + n, 6, "E%ld", x);
    return true;
}
static int sig_of(char const *s)                /* a literal's significant figures; 0: none to count (zero) */
{
    int n = 0;
    bool on = false;
    bool dot = false;
    int zeros = 0;
    for(; *s && *s != 'E'; s++) {
        dot |= *s == '.';
        if(isdigit((unsigned char)*s)) { on |= *s != '0'; n += on; zeros = *s == '0' ? zeros + on : 0; }
    }
    /* 12000 or 100000: the noughts at the end may only hold the place: 3 at least */
    if(!dot && zeros && n > 3) n = n - zeros > 3 ? n - zeros : 3;
    return n;
}
static int sig_expr(char const *s)              /* an expression's: the least of its decimals */
{
    int n = 99;
    while(*s) {
        if(isdigit((unsigned char)*s)) {
            char b[24];
            int l = 0;
            bool dot = false;
            while((isdigit((unsigned char)*s) || *s == '.') && l < 23) { dot |= *s == '.'; b[l++] = *s++; }
            b[l] = 0;
            while(isdigit((unsigned char)*s) || *s == '.') s++;
            int k = sig_of(b);
            if((dot || l > 2) && k && k < n) n = k;
        }
        else s++;
    }
    return n == 99 ? 3 : n;
}

static bool is_digit_key(int k) { return k == K_0 || k == K_1 || k == K_2 || k == K_3 || k == K_4 || k == K_5 || k == K_6 || k == K_7 || k == K_8 || k == K_9; }
/* the letter a key types in a formula: with ALPHA any; without it the keys that mean nothing else in one */
static char f_letter(int k)
{
    int m = keypad_mod();
    char l = db_letter_of(k);
    if(m == 2 || m == 3) return l;
    if(m || is_digit_key(k) || k == K_POW || k == K_LPAR || k == K_RPAR || k == K_PLUS || k == K_MINUS) return 0;
    return l;
}

/* a key typed on a row of choices: the one that starts with that digit (2: order 2) or its word (Two); on a table's side the
   2nd. -1: none (2 on "one battery|equal, in series" is a number meant for another row: it would change the rows under it) */
static int typed_choice(char const *o, int k, bool side)
{
    static int const key[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    int d = 0, n = nopts(o);
    bool num = false;
    while(d < 10 && key[d] != k) d++;
    if(d == 10) return -1;
    for(int j = 0; j < n; j++) {
        char const *t = opt_at(o, j);
        if(d && d < 4 && !strncmp(t, d == 1 ? "One" : d == 2 ? "Two" : "Three", 3)) return j;
        if(!isdigit((unsigned char)t[0])) continue;
        num = true;
        if(atoi(t) == d) return j;
    }
    return side && !num && d >= 1 && d <= n ? d - 1 : -1;
}
static bool types(int k) { return is_digit_key(k) || eq_types_something(k) || field_starts(k); }

enum { E_BACK, E_DONE, E_HOME };
/* DOWN (UP) with nothing below (above) it in the entry ends it and goes there, as in Statistics' lists: 24 DOWN 42 is two numbers.
   gone: +1, -1; 0: another key ended it */
static int gone;
static int enter_formula(char *txt, int first, bool sum)
{
    int k = first;
    snprintf(fs, sizeof fs, "%s", first >= 0 ? "" : txt);
    fp = (int)strlen(fs);
    typing_f = true;
    gone = 0;
    int rc = E_BACK;
    while(1) {
        if(k < 0) { draw_form(); dupdate(); k = key_wait(); }
        int n = (int)strlen(fs);
        char c = f_letter(k), l2[2] = { 0, 0 };
        if(k == K_HOME) { rc = E_HOME; break; }
        if(k == K_BACK) break;
        if(k == K_EXE || k == K_OK) { strcpy(txt, fs); rc = E_DONE; break; }
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); k = -1; continue; }
        if(k == K_AC) { fs[0] = 0; fp = 0; }
        else if(k == K_DEL) { if(fp) { memmove(fs + fp - 1, fs + fp, n - fp + 1); fp--; } }
        else if(k == K_LEFT) { if(fp) fp--; }
        else if(k == K_RIGHT) { if(fp < n) fp++; }
        else if(k == K_UP || k == K_DOWN) {
            if(caps || !fp || !isalpha((unsigned char)fs[fp - 1])) { gone = k == K_DOWN ? 1 : -1; strcpy(txt, fs); rc = E_DONE; break; }
            fs[fp - 1] ^= 32;
        }
        else if(c) l2[0] = caps ? c : sci_auto_case(fs, fp, c);
        else if(is_digit_key(k)) l2[0] = k == K_0 ? '0' : k == K_1 ? '1' : k == K_2 ? '2' : k == K_3 ? '3' : k == K_4 ? '4' : k == K_5 ? '5' : k == K_6 ? '6' : k == K_7 ? '7' : k == K_8 ? '8' : '9';
        else if(k == K_LPAR) l2[0] = '(';
        else if(k == K_RPAR) l2[0] = ')';
        else if(k == K_DOT) l2[0] = '.';
        else if(k == K_POW) l2[0] = '^';
        else if(k == K_PLUS && (sum || strchr(fs, '^'))) l2[0] = '+';
        else if(k == K_MINUS) l2[0] = '-';
        if(l2[0] && n < SCI_TXT - 1) { memmove(fs + fp + 1, fs + fp, n - fp + 1); fs[fp++] = l2[0]; os_typed(); }
        k = -1;
    }
    typing_f = false;
    return rc;
}

static bool leaves(int k, cursor_t *c)
{
    gone = 0;
    if((k != K_DOWN && k != K_UP) || keypad_mod() || (k == K_DOWN ? m2_down(c) : m2_up(c))) return false;
    gone = k == K_DOWN ? 1 : -1;
    return true;
}
static int enter_number(char *txt, double *v, uint8_t *sf, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    char before[96] = "";
    if(!e) return E_BACK;
    te = e;
    tc = &c;
    field_printed = true;
    int rc = E_BACK;
    if(first >= 0) {
        field_type(&c, first, draw_form);
        if(field_popup_key(first) && m2_empty(e)) goto out;
    }
    else if(!isnan(*v)) {
        char t[40], *x;
        if(strspn(txt, "0123456789.E-") == strlen(txt)) snprintf(t, sizeof t, "%s", txt); else snprintf(t, sizeof t, "%.10g", *v);
        x = strpbrk(t, "Ee");
        if(x) *x = 0;
        neg(t);
        m2_insert_string(&c, t);
        if(F->lets && txt[0] && isalpha((unsigned char)txt[strlen(txt) - 1])) m2_insert_char(&c, txt[strlen(txt) - 1] == 'x' ? 0x90 : (uint16_t)toupper((unsigned char)txt[strlen(txt) - 1]));
        if(x) { m2_insert_string(&c, S_X "10"); m2_insert_template(&c, IT_POW); neg(x + 1); m2_insert_string(&c, x[1] == '+' ? x + 2 : x + 1); m2_right(&c); }
        m2_to_ascii(e, before, sizeof before);
    }
    while(1) {
        draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { rc = E_HOME; break; }
        if(k == K_BACK) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(k != K_EXE && k != K_OK && !leaves(k, &c)) {
            /* the box of the x10 key takes digits only and drops the rest (as the OS does): 5x10^3 x 2 became 5x10^32.
               In a form the next sign leaves the box, and what can't follow is said */
            bool plain = !keypad_mod(), other = !plain || !(is_digit_key(k) || (k == K_MINUS && !c.pos));
            if(m2_in_exp10(&c) && other && (eq_types_something(k) || field_starts(k))) {
                if(!c.e->n) { eq_error("The power is empty", "Type it first: a whole number", draw_form); continue; }
                if(plain && (k == K_DOT || k == K_EXP10)) { eq_error("The power is a whole number", "RIGHT leaves it", draw_form); continue; }
                while(m2_in_exp10(&c)) m2_right(&c);
            }
            field_type(&c, k, draw_form);
            continue;
        }
        if(m2_empty(e)) { *v = NAN; txt[0] = 0; *sf = 0; rc = E_DONE; break; }
        char a[160], lit[SCI_TXT];
        pn_close(e);
        m2_to_ascii(e, a, sizeof a);
        if(before[0] && !strcmp(a, before)) { rc = E_DONE; break; }
        double lv;
        char let = 0;                       /* 3a: the number, and its letter in the text */
        int al = (int)strlen(a);
        if(it[line].t == I_FIELD && F->lets && al && isalpha((unsigned char)a[al - 1]) && !strpbrk(a + 1, "+-") && (al == 1 || isdigit((unsigned char)a[al - 2]) || a[al - 2] == '*')) {
            let = (char)tolower((unsigned char)a[al - 1]);
            a[al - 1] = 0;
            if(al > 1 && a[al - 2] == '*') a[al - 2] = 0;
            if(!a[0]) strcpy(a, "1");
        }
        lt_begin();
        if(lt_value(a, &lv) == LT_LETTER) { eq_error(LT_TITLE, it[line].t == I_GRID && F->grid->kind[col] == 'y' ? "Leave it empty: it is found" : LT_WHY, draw_form); continue; }      /* never a 0 in silence */
        value_t keep = ev_ans;
        expr_t *res = m2_new(NULL, 0, false);
        int r = ev_line(a, res);
        m2_free(res);
        double d = ev_ans.d;
        if(r == EV_OK && (ev_ans.im || ev_ans.kind)) r = ev_ans.im ? EV_NONREAL : EV_SYNTAX;
        ev_ans = keep;
        if(r == EV_OK && !isfinite(d)) r = EV_MATH;
        if(r != EV_OK) { eq_error(ev_message(r), NULL, draw_form); continue; }
        *v = d;
        if(literal(a, lit)) { strcpy(txt, lit); *sf = (uint8_t)sig_of(lit); }
        else {
            char t[64];
            m2_to_linear(e, t, sizeof t);
            if(strlen(t) < 14 && !strpbrk(t, "E") && !lt_note()[0]) strcpy(txt, t); else snprintf(txt, SCI_TXT, "%.8g", d);
            *sf = (uint8_t)sig_expr(a);
        }
        if(let) { int n = (int)strlen(txt); if(n < SCI_TXT - 1) { if(!strcmp(txt, "1")) n = 0; txt[n] = let; txt[n + 1] = 0; } }
        rc = E_DONE;
        break;
    }
out:
    field_printed = false;
    te = NULL;
    m2_free(e);
    return rc;
}

/* a formula or a calculation, kept as it was typed */
static int enter_expr(int i, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    if(!e) return E_BACK;
    te = e;
    tc = &c;
    field_printed = true;
    int rc = E_BACK;
    char *ex = ex_of(i);
    bool alg = F->f[i].flags & SF_ALG, lw = m2_lower;
    m2_lower &= !(F->f[i].flags & SF_CAPS);
    if(first >= 0) {
        field_type(&c, first, draw_form);
        if(field_popup_key(first) && m2_empty(e)) goto out;
    }
    else if(ex[0]) {
        expr_t *was = coded(ex);
        if(was) { m2_insert_expr(&c, was); m2_free(was); }
    }
    while(1) {
        draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { rc = E_HOME; break; }
        if(k == K_BACK) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(alg && k == K_TOOLS) {           /* the signs that no key has */
            static popitem_t const sg[] = { { "<", NULL, 0 }, { "\x10", NULL, 0 }, { ">", NULL, 0 }, { "\x12", NULL, 0 }, { "=", NULL, 0 } };
            int r = popup_list("Sign", sg, 5, 0, draw_form);
            if(r >= 0) m2_insert_char(&c, (uint16_t)(uint8_t)sg[r].label[0]);
            continue;
        }
        if(k != K_EXE && k != K_OK && !leaves(k, &c)) { field_type(&c, k, draw_form); continue; }
        if(m2_empty(e)) { ex[0] = 0; S->v[i] = NAN; rc = E_DONE; break; }
        char t[96], l[8];
        int n = 0;
        pn_close(e);
        if(!to_coded(e, t, &n, sizeof t) || (alg && (memchr(t, 0x81, n) || memchr(t, 0x82, n) || memchr(t, 0x83, n)))) { eq_error("Can't use this here", "Only + - " S_X " \xb9, powers and roots", draw_form); continue; }
        t[n] = 0;
        if(alg) { strcpy(ex, t); S->v[i] = 1; rc = E_DONE; break; }     /* (the calc reads it, and says what is wrong) */
        double v[8] = { 2.13, 1.37, 1.71, 1.19, 1.53, 1.29, 1.43 }, x;
        int nl = ex_letters(t, l);
        ev_value_err = EV_OK;
        if(!sci_ex_value(t, v, &x) && ev_value_err == EV_SYNTAX) { eq_error(ev_message(EV_SYNTAX), NULL, draw_form); continue; }
        int room = 0;                       /* a row for each letter */
        for(int j = 0; j < F->nf; j++) if((F->f[j].flags & SF_LETTER) && F->f[j].on >= room) room = F->f[j].on + 1;
        if(nl > room) { eq_error(room ? "Too many letters" : "No letters here", room ? "At most 5" : "Type the numbers", draw_form); continue; }
        char was[8];
        ex_letters(S->ex, was);
        if(strcmp(was, l)) for(int j = 0; j < F->nf; j++) if(F->f[j].flags & SF_LETTER) { S->v[j] = NAN; S->txt[j][0] = 0; S->sf[j] = 0; }   /* other letters: their old values are not these */
        strcpy(S->ex, t);
        S->v[i] = 1;
        rc = E_DONE;
        break;
    }
out:
    m2_lower = lw;
    field_printed = false;
    te = NULL;
    m2_free(e);
    return rc;
}

/* the lit field or cell, typed in (first: the key that started it, -1: OK) */
static int enter(int first)
{
    if(it[line].t == I_GRID) {
        int r = it[line].i;
        char kd = F->grid->kind[col], *t = S->row[r].cell[col];
        int rc;
        if(kd == 'f' || kd == 't' || kd == 'v') {
            char was[SCI_TXT];
            strcpy(was, t);
            caps = kd == 'v';
            rc = enter_formula(t, first, false);
            caps = false;
            sci_mol_t m;
            if(rc == E_DONE && t[0] && kd == 'f' && !sci_formula(t, &m)) { eq_error("Not a formula", "Check capitals, eg Co or CO", draw_form); strcpy(t, was); return E_BACK; }
        }
        else rc = enter_number(t, &S->row[r].cv[col], &S->row[r].csf[col], first);
        for(int c = 0; rc == E_DONE && c < grid_cols(); c++)              /* its side: as the row above */
            if(F->grid->kind[c] == 's' && !S->row[r].cell[c][0]) { S->row[r].cell[c][0] = r && S->row[r - 1].cell[c][0] ? S->row[r - 1].cell[c][0] : '0'; S->row[r].cell[c][1] = 0; }
        return rc;
    }
    int i = it[line].i;
    sci_field_t const *f = &F->f[i];
    if(f->flags & (SF_EXPR | SF_ALG)) return enter_expr(i, first);
    bool has = isalpha((unsigned char)S->txt[i][0]) || S->txt[i][0] == '(';
    if((f->flags & SF_MR) && (first < 0 ? has : f_letter(first) || first == K_LPAR)) {
        char t[SCI_TXT];
        strcpy(t, S->txt[i]);
        int rc = enter_formula(t, first, false);
        if(rc != E_DONE) return rc;
        sci_mol_t m;
        if(!t[0]) { S->txt[i][0] = 0; S->v[i] = NAN; return rc; }
        if(!sci_formula(t, &m) || !m.nel) { eq_error("Not a formula", "Check capitals, eg Co or CO", draw_form); return E_BACK; }
        strcpy(S->txt[i], t);
        S->v[i] = sci_mr(&m);
        S->sf[i] = 0;
        return rc;
    }
    return enter_number(S->txt[i], &S->v[i], &S->sf[i], first);
}

//--- A form --------------------------------------------------------------------------------------------------

static void drop_row(int r)                 /* an empty row of a list: the ones below move up */
{
    for(; r < F->grid->rows - 1; r++) {
        S->row[r] = S->row[r + 1];
    }
    memset(S->row[r].cell, 0, sizeof S->row[0].cell);
    memset(S->row[r].csf, 0, sizeof S->row[0].csf);
    for(int c = 0; c < SCI_COLS; c++) S->row[r].cv[c] = NAN;
}
/* an emptied row stays while the cursor is on it (a value typed there replaces the old one, and the next is not lost),
   and closes up when the cursor leaves it (leave: before the form is worked out, wherever the cursor is) */
static void close_up(bool leave)
{
    items();
    if(!F->grid || F->grid->names) return;
    for(int r = grid_rows() - 1; r >= 0; r--) {
        bool any = r == grid_rows() - 1 || (it[line].t == I_GRID && it[line].i == r && !leave);
        for(int c = 0; c < F->grid->cols; c++) any |= F->grid->kind[c] != 's' && S->row[r].cell[c][0];      /* (a column not shown now too) */
        if(any) continue;
        drop_row(r);
        if(line > r + 1) line--;
    }
    if(grid_rows() < F->grid->rows) memset(S->row[grid_rows()].cell, 0, sizeof S->row[0].cell);      /* (its side) */
    items();
}

static bool execute(void)
{
    int at = -1;
    out_clear();
    close_up(true);
    load();
    sci_arg = F->arg;
    bool ok = check_given(&at) && (F->calc ? F->calc() : sci_solve_eqs()) && !failed;
    if(ok && sci_over) ok = sci_fail("Too long to show here", "Do it in parts, or a smaller power");
    if(ok && !nans) ok = sci_fail("Not enough values", "Fill in one more value");
    if(ok) { checks(); rows_build(); return true; }
    for(int k = 0; k < nit; k++) if(at >= 0 && it[k].t == I_FIELD && it[k].i == at) line = k;
    eq_error(fail1, fail2[0] ? fail2 : NULL, draw_form);
    return false;
}

/* CRITSUBJECTSFIX: SHIFT BACK, SHIFT OK in a form (undo.h): a value typed over or deleted, a unit, a choice, a row of its table, Clear All */
static void *u_snap(int *size)
{
    uint8_t *p = malloc(*size = 2 + (int)state_size());
    if(p) { p[0] = (uint8_t)line; p[1] = (uint8_t)col; memcpy(p + 2, S, state_size()); }
    return p;
}
static void u_put(void const *d, int size)
{
    uint8_t const *p = d;
    (void)size;
    memcpy(S, p + 2, state_size());
    line = p[0]; col = p[1];
    items();
    if(line >= nit) line = nit - 1;
}
static undo_grid_t const f_undo = { u_snap, u_put, 2 };
/* SHIFT 0 on a result: its answers, the value of the one picked is copied */
static bool clip_row(int i, popitem_t *it, expr_t *out)
{
    if(i < 0 || i >= nans || !clip_value(ans[i].val, out)) return false;
    *it = (popitem_t){ ans[i].name, ans[i].val, 0 };
    return true;
}

static bool tools(bool result)              /* true: HOME */
{
    popitem_t p[5];
    int act[5], n = 0;
    note_hit_t topic;
    if(result && F->graph) { p[n] = (popitem_t){ "Graph", NULL, 0 }; act[n++] = 2; }
    if(F->note) { p[n] = (popitem_t){ "Notes", NULL, 0 }; act[n++] = 1; }
    if(notes_lead(false, F->name, &topic)) { p[n] = (popitem_t){ "Topic Notes", NULL, 0 }; act[n++] = 4; }      /* V210NOTES */
    if(!result) { p[n] = (popitem_t){ "Clear All", NULL, 0 }; act[n++] = 0; }
    p[n] = (popitem_t){ "Search", NULL, 0 }; act[n++] = 3;       /* V200SUBJSEARCH: (CATALOG on a number's row is Casio's Catalog) */
    int r = popup_list("Tools", p, n, 0, result ? draw_result : draw_form);
    if(r < 0) return false;
    if(act[r] == 0 && popup_clear_all(draw_form)) { undo_grid_save(&f_undo); state_new(); line = off = col = 0; }
    if(act[r] == 1) return read_page(F->name, NULL, F->note, 0);
    if(act[r] == 3) { if(result) draw_result(); else draw_form(); return find_here(); }
    if(act[r] == 4) return topic_here(&topic);
    if(act[r] == 2) {
        F->graph();
        dupdate();
        key_wait_release();
        return key_wait() == K_HOME;
    }
    return false;
}

static int first_col(void) { int c = 0; while(c < grid_cols() - 1 && F->grid->kind[c] == 's') c++; return c; }
/* the cell after the one just typed */
static bool table_full(void) { return F->grid && !F->grid->names && row_filled(F->grid->rows - 1); }
/* past the last row of a full table: Execute, where another value is refused (it went into the first field) */
static void past_table(void) { if(it[line].t != I_GRID && table_full()) line = nit - 1; }
static void next_cell(void)
{
    if(F->grid->down) { line++; past_table(); return; }
    if(col < grid_cols() - 1) { col++; return; }
    col = first_col();
    line++;
    past_table();
}

static int left_line, left_col;            /* where HOME left a form, and that it showed its result (database.h, db_resume) */
static bool left_result, back_in;
static bool run_form(sci_form_t const *f, int id)       /* id: its number in the index */
{
    static state_t *kept[SCI_MAX];
    F = f;
    if(f->page) back_in = false;
    if(f->page) return read_page(f->name, f->page, NULL, 0);
    if(id < 0 || id >= SCI_MAX) return false;
    if(!kept[id]) {
        kept[id] = malloc(state_size());
        if(!kept[id]) { eq_error("Memory ERROR", NULL, NULL); return false; }
        S = kept[id];
        state_new();
    }
    S = kept[id];
    if(f->sync) f->sync();
    line = off = 0;
    col = F->grid ? first_col() : 0;
    bool result = false, home = false;
    if(back_in) {
        items();
        line = left_line < nit ? left_line : 0;
        col = left_col;
        result = left_result && execute();
    }
    back_in = false;
    undo_grid_drop();
    bool undo_due = false;
    key_wait_release();
    while(1) {
        if(undo_due) { undo_due = false; undo_grid_done(&f_undo); }
        if(F->grid && col >= grid_cols()) col = first_col();
        if(!result) close_up(false);
        if(result) draw_result(); else draw_form();
        dupdate();
        if(result) clip_offer_rows(nans, 0, clip_row);
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        int const here = result || it[line].t == I_EXEC || it[line].t == I_ACC || (it[line].t == I_FIELD && F->f[it[line].i].opts) ? K_CATALOG : -1;    /* (no value is typed there) */
        if(k == K_TOOLS || k == here) {
            if(k == here ? find_here() : tools(result)) { home = true; break; }
            if(!result) items();
            continue;
        }
        if(result) {
            if(k == K_BACK || k == K_PREVTAB) result = false;
            else { read_page_t const pg = res_page(); rtop = read_key(&pg, k, rtop); }
            continue;
        }
        if(k == K_BACK || k == K_PREVTAB) break;
        if(k == K_UNDO || k == K_REDO) { undo_grid(&f_undo, k); continue; }
        if(k != K_UP && k != K_DOWN && k != K_PGUP && k != K_PGDOWN && k != K_NEXTTAB && k != K_EXE) { undo_grid_save(&f_undo); undo_due = true; }
        int t = it[line].t, i = it[line].i, first = F->grid ? 1 : 0;
        gone = 0;
        bool opt = t == I_FIELD && F->f[i].opts;
        if(k == K_UP || k == K_DOWN) line = first + list_step(k, line - first, nit - first);      /* (held: it stops at the end) */
        else if(k == K_PGDOWN) { line = line + 5 < nit ? line + 5 : nit - 1; page_on(k, line - first, nit - first); }
        else if(k == K_PGUP) { line = line - 5 > first ? line - 5 : first; page_on(k, line - first, nit - first); }
        else if(k == K_NEXTTAB) result = execute();
        else if(t == I_EXEC) {
            if(k == K_EXE || k == K_OK) result = execute();
            else if(types(k) && table_full()) eq_error("The table is full", "It has no more rows", draw_form);
        }
        else if(t == I_ACC || opt) {
            char const *o = opt ? F->f[i].opts : acc_opts;
            int n = nopts(o), now = opt ? (int)S->v[i] : S->acc;
            if(k == K_EXE) line++;
            else if(k == K_OK) {
                static char w[16][40];
                char const *l[16];
                for(int j = 0; j < n && j < 16; j++) { strcpy(w[j], opt_at(o, j)); l[j] = w[j]; }
                int r = popup_choose(opt ? F->f[i].name : "Accuracy", l, n, now, draw_form);
                if(r >= 0) now = r;
            }
            else if(k == K_LEFT) now = (now + n - 1) % n;
            else if(k == K_RIGHT) now = (now + 1) % n;
            else if(types(k)) {
                int r = typed_choice(o, k, false);
                if(r >= 0) now = r;
                else eq_error("That is not a choice", "Not a row for numbers: LEFT, RIGHT or OK", draw_form);
            }
            if(opt) S->v[i] = now; else S->acc = (uint8_t)now;
        }
        else if(t == I_GRID) {
            bool side = F->grid->kind[col] == 's';
            char letter = f_letter(k);
            bool text = F->grid->kind[col] == 'f' || F->grid->kind[col] == 't';
            int rc = E_BACK;
            if(k == K_LEFT || k == K_RIGHT) {
                if(k == K_LEFT ? col > 0 : col < grid_cols() - 1) col += k == K_RIGHT ? 1 : -1;
                /* a list beside a longer one: under its last value, as in Statistics' lists */
                while(F->grid->down && !F->grid->names && i && !S->row[i].cell[col][0] && !S->row[i - 1].cell[col][0]) i--, line--;
            }
            else if(side && k == K_OK) {
                char *c = S->row[i].cell[col], prev = i && S->row[i - 1].cell[col][0] ? S->row[i - 1].cell[col][0] : '0';
                c[0] = (c[0] ? c[0] : prev) == '0' ? '1' : '0';
                c[1] = 0;
            }
            else if(k == K_EXE) { if(!F->grid->names && !row_filled(i) && i == grid_rows() - 1) { while(it[line].t == I_GRID) line++; } else next_cell(); }
            else if(k == K_DEL || k == K_AC) { if(!side) { S->row[i].cell[col][0] = 0; S->row[i].cv[col] = NAN; S->row[i].csf[col] = 0; } }
            else if(side) {
                int r = types(k) ? typed_choice(F->grid->sides, k, true) : -1;
                if(r >= 0) { S->row[i].cell[col][0] = (char)('0' + r); S->row[i].cell[col][1] = 0; }
                else if(types(k)) eq_error("That is not a choice", "OK changes the side", draw_form);
            }
            else if(k == K_OK) rc = enter(-1);
            else if(text ? letter || is_digit_key(k) || k == K_LPAR : eq_types_something(k) || field_starts(k)) rc = enter(k);
            if(rc == E_HOME) { home = true; break; }
            if(rc == E_DONE) { items(); if(!gone) next_cell(); else if(line + gone >= first) { line += gone; past_table(); } }
        }
        else {
            sci_field_t const *f1 = &F->f[i];
            int nu = 0, rc = E_BACK;
            while(f1->units && f1->units[nu].name) nu++;
            if(k == K_EXE) line++;
            else if(k == K_DEL || k == K_AC) { S->v[i] = NAN; S->txt[i][0] = 0; S->sf[i] = 0; if(f1->flags & (SF_EXPR | SF_ALG)) ex_of(i)[0] = 0; }
            else if((k == K_LEFT || k == K_RIGHT) && nu > 1) S->unit[i] = (uint8_t)((S->unit[i] + (k == K_RIGHT ? 1 : nu - 1)) % nu);
            else if(k == K_OK || k == K_RIGHT) rc = enter(-1);
            else if(k != K_LEFT && (eq_types_something(k) || field_starts(k) || ((f1->flags & SF_MR) && f_letter(k)))) rc = enter(k);
            if(rc == E_HOME) { home = true; break; }
            if(rc == E_DONE) line += !gone ? 1 : line + gone >= first ? gone : 0;
        }
    }
    undo_grid_drop();
    rows_free();
    out_clear();
    key_wait_release();
    left_line = line; left_col = col; left_result = result;
    return home;
}

//--- Forms that more than one subject lists -------------------------------------------------------------------------

/* a second reading, and what the % is of a result worked out from them */
sci_field_t const sci_unc_f[] = {
    { 'u', "Uncertainty each time", "uncertainty", NULL, SF_POS, .ph = "(or the total)" },
    { 'n', "Number of readings", "readings", NULL, SF_DEF | SF_EXACT | SF_POS | SF_WHOLE, .def = 1, .say = "Readings counted: %s (a titre has 2)" },
    { 'x', "Value measured", "value", NULL, SF_POS },
    { 'P', "Percentage uncertainty", "%", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'v', "2nd one's uncertainty", "uncertainty", NULL, SF_POS, .ph = "(if there is one)" },
    { 'm', "2nd one's readings", "readings", NULL, SF_DEF | SF_EXACT | SF_POS | SF_WHOLE, .def = 1, .say = "Readings of the 2nd: %s" },
    { 'y', "2nd value measured", "value", NULL, SF_POS },
    { 'Q', "2nd % uncertainty", "%", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'T', "Total % uncertainty", "total %", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'r', "Result found from it", "result", NULL, SF_POS, .ph = "(optional)" },
    { 'R', "Uncertainty in result", "uncertainty", NULL, SF_POS },
};
char const *const sci_unc_e[] = { "P=100*n*u/x", "Q=100*m*v/y", "T=P+Q", "R=(P+Q)*r/100", "?Q:R=P*r/100", 0 };
bool sci_uncertain(void)
{
    if(sci_has('v') != sci_has('y') && !sci_has('Q')) return sci_fail("Not enough values", sci_has('v') ? "Fill in the 2nd value measured" : "Fill in the 2nd one's uncertainty");
    return sci_solve_eqs();
}

sci_field_t const sci_rf_f[] = {
    { 's', "Distance of the spot", "spot", SU_LEN, SF_POS, 1 },
    { 'f', "Distance of solvent", "solvent", SU_LEN, SF_POS, 1 },
    { 'R', "Rf", "Rf", NULL, SF_POS },
};
char const *const sci_rf_e[] = { "R=s/f", 0 };
bool sci_rf(void)
{
    if(sci_has('s') && sci_has('f') && sci_v('s') > sci_v('f')) return sci_fail("Check the values:", "The spot can't pass the solvent front");
    if(sci_has('R') && sci_v('R') > 1) return sci_fail("Check the values:", "Rf is never above 1");
    return sci_solve_eqs();
}

//--- The lists ---------------------------------------------------------------------------------------------------

/* The subjects, the late pack that has each one's constants (CMakeLists.txt; a new subject's file goes under LATE and
   PARTS there) and what the core keeps of it (parts.h): its forms' names and key words. A subject's tables can be
   read only after LATE_TAKE(subj[i].pack), and nothing outside this file may keep a pointer into them (coldstr.h) */
#if defined CG_COLD || defined CG_LATE_TEST
extern late_t const late_chem, late_bio, late_phys, late_gcse;
#endif
static struct { sci_subject_t const *s; late_t const *pack; } const subj[] = {
    { &sci_chem, LATE_PACK(chem) }, { &sci_bio, LATE_PACK(bio) }, { &sci_phys, LATE_PACK(phys) },
    { &sci_gcse, LATE_PACK(gcse) } };
#define NSUBJ ((int)(sizeof subj / sizeof *subj))
/* (a subject's or a form's number is the same whatever is taken or installed: what was kept of a form, a row of a search. Which of them somebody
   takes is subject.h's) */
static part_kept_t const *forms_of(int s)
{
    return s == 0 ? PART_KEPT(sci_chem_forms) : s == 1 ? PART_KEPT(sci_bio_forms) : s == 2 ? PART_KEPT(sci_phys_forms) : PART_KEPT(sci_gcse_forms);
}
static sci_subject_t const *head_of(int s)
{
    return (s == 0 ? PART_KEPT(sci_chem) : s == 1 ? PART_KEPT(sci_bio) : s == 2 ? PART_KEPT(sci_phys) : PART_KEPT(sci_gcse))->raw;
}
/* (not installed: no icon on HOME, no search finds it) */
static bool sci_there(int s) { return s == 0 ? PART_THERE(chem) : s == 1 ? PART_THERE(bio) : s == 2 ? PART_THERE(phys) : PART_THERE(gcse) && PART_THERE(cas); }

static bool sci_open_now(int s) { (void)s; return !subj[s].pack || *subj[s].pack->done; }
static int subject_of(sci_subject_t const *s) { int i = 0; while(i < NSUBJ && subj[i].s != s) i++; return i; }     /* (its address only: its part may be closed) */
static int first_id(int s)               /* the number of its first form (counted once: a search asks for each form) */
{
    static short at[NSUBJ + 1];
    if(!at[NSUBJ]) for(int i = 0; i < NSUBJ; i++) at[i + 1] = (short)(at[i] + forms_of(i)->n);
    return at[s];
}
int sci_count(void) { LATE(sci); return first_id(NSUBJ); }       /* (every way in from other files asks: coldstr.h) */
int sci_first(sci_subject_t const *s) { LATE(sci); return first_id(subject_of(s)); }
sci_row_t const *sci_form(int k, sci_subject_t const **s)
{
    LATE(sci);
    static sci_row_t const none = { "", "" };           /* (of a subject that isn't installed: nothing finds it) */
    for(int i = 0; i < NSUBJ; i++) if(k < first_id(i + 1)) {
        if(s) *s = head_of(i);
        return sci_there(i) ? (sci_row_t const *)forms_of(i)->text + k - first_id(i) : &none;
    }
    return NULL;
}

/* HOME's Science: the sciences that are taken, in one list */
static char const *const *pick_names;
static char const *pick_name(int i, bool list) { (void)list; return pick_names[i]; }
int sci_list_pick(char const *const *names, int n, int *at)
{
    LATE(sci);
    static int top;
    pick_names = names;
    if(*at >= n) *at = 0;
    return menu_list("Science", pick_name, n, at, &top);
}
static sci_group_t const *lg;
static char const *group_name(int i, bool list) { return list ? ls->groups[i].list : ls->groups[i].name; }
static char const *form_name(int i, bool list) { return list ? lg->forms[i].list : lg->forms[i].name; }
#ifdef M2_HOST
void sci_fit_all(void)
{
    LANG_OURS;
    for(int k = 0; k < NSUBJ; k++) for(int g = 0; g < subj[k].s->ngroups; g++) {
        sci_group_t const *p = &subj[k].s->groups[g];
        menu_name_fit(p->name, p->list);
        for(int j = 0; j < p->n; j++) menu_name_fit(p->forms[j].name, p->forms[j].list);
    }
}
/* for tests/scitest.py: every form's fields, options and units, as the table has them */
static void dump(void)
{
    sci_subject_t const *s;
    for(int k = 0; k < NSUBJ; k++) for(int g = 0; g < subj[k].s->ngroups; g++) for(int j = 0; j < subj[k].s->groups[g].n; j++) {
        s = subj[k].s;
        sci_form_t const *f = &s->groups[g].forms[j];
        fprintf(stderr, "SCI\t%s\t%d\t%d\t%s\t%s\t%d\n", s->name, g, j, f->name, f->keys, f->page != NULL);
        if(f->grid) fprintf(stderr, "SCIG\t%d\t%s\t%d\t%s\t%c\n", f->grid->rows, f->grid->kind, f->grid->names != NULL, f->grid->sides ? f->grid->sides : "", f->grid->more ? f->grid->more : f->grid->down ? '+' : '-');
        for(int i = 0; i < f->nf; i++) {
            sci_field_t const *q = &f->f[i];
            if(!q->sym) continue;
            int w = -1;
            for(int n = 0; q->when && n < f->nf; n++) if(f->f[n].sym == q->when) w = n;
            fprintf(stderr, "SCIF\t%s\t%u\t%d\t%d\t%g\t%d\t%s\t", q->name, (unsigned)q->flags, w, q->on, q->def, q->unit, q->opts ? q->opts : "");
            for(int u = 0; q->units && q->units[u].name; u++) fprintf(stderr, "%s%s", u ? "|" : "", q->units[u].name);
            fputc('\n', stderr);
        }
    }
}
#endif
/* a subject's screens are closed: its pack may go from the area now, so nothing here points into it any more */
static bool closed(bool home) { F = NULL; ls = NULL; lg = NULL; ps = NULL; return home; }
/* V200SUBJSEARCH: a topic found by the search: its list, over the results */
static bool topic_open(int g)
{
    int const s = subject_of(ls);           /* (as find_here has it) */
    int at = 0, top = 0;
    LATE_TAKE(subj[s].pack);
    if(!sci_open_now(s)) return false;
    ls = subj[s].s;
    while(1) {
        sci_group_t const *const G = lg = &ls->groups[g];
        menu_find = find_here;
        int p = menu_list(lg->name, form_name, lg->n, &at, &top);
        if(p < 0) return p == -2;
        int id = first_id(s) + at;
        for(int j = 0; j < g; j++) id += ls->groups[j].n;
        if(run_form(&G->forms[at], id)) return true;
    }
}
/* CATALOG in the subject's lists, its pages and forms. What is found opens over this screen with the same variables, so they are put back;
   a result is worked out again */
static uint8_t const sj_of[] = { SJ_CHEM, SJ_BIO, SJ_PHYS, SJ_GCSE };
static bool over_this(bool (*open)(void *), void *arg)
{
    int const s = subject_of(ls);
    sci_form_t const *F0 = F;
    sci_group_t const *lg0 = lg;
    state_t *S0 = S;
    int const line0 = line, col0 = col, off0 = off, top0 = rtop;
    bool const result = rr != NULL;
    rows_free();
    out_clear();
    bool home = open(arg);
    LATE_TAKE(subj[s].pack);                /* (another part may have had its memory) */
    if(!sci_open_now(s)) return true;
    ls = subj[s].s; lg = lg0; F = F0; S = S0;
    line = line0; col = col0; off = off0;
    if(result && !home) { items(); execute(); line = line0; rtop = top0; }
    return home;
}
static bool open_find(void *f) { return find_in_subject(f); }
static bool find_here(void)
{
    int const s = subject_of(ls);
    find_t *f = calloc(1, sizeof *f);
    if(!f || s == NSUBJ) { free(f); return false; }
    f->subject = sj_of[s];
    f->name = subjects[sj_of[s]].name;
    f->first = first_id(s);
    f->open = topic_open;
    for(int g = 0; g < ls->ngroups; g++) find_topic(f, ls->groups[g].name, ls->groups[g].n);
    bool const home = over_this(open_find, f);
    free(f);
    return home;
}
/* V210NOTES: the subject's notes, the first row of its list while they are there; and the topic a form belongs to, in its TOOLS */
static bool open_notes(void *s) { return notes_run(*(int *)s); }
static bool open_topic(void *h) { note_hit_t const *const n = h; return notes_open(n->src - NS_TOPIC, n->id, n->line); }
static bool topic_here(note_hit_t *h) { return over_this(open_topic, h); }
static char const *group_row(int i, bool list) { return i ? group_name(i - 1, list) : "Notes"; }
bool sci_run(sci_subject_t const *which)
{
    LATE(sci);
    LANG_OURS;
#ifdef M2_HOST
    if(getenv("SIM_SCIDUMP")) dump();
#endif
    static bool gn;                         /* V210NOTES: "Notes" is lit */
    static int g, gt, at, top, deep;       /* HOME left it: 0 in the topics, 1 in a topic's forms, 2 in a form */
    static int was_s = -1;
    int s = subject_of(which), in = db_resume && was_s == s ? deep : 0;
    if(!db_resume || was_s != s) g = gt = at = top = 0, gn = true;
    db_resume = false;
    was_s = s;
    if(s == NSUBJ) return false;
    LATE_TAKE(subj[s].pack);
    if(!sci_open_now(s)) return false;                      /* (a message has said why) */
    ls = subj[s].s;
    while(1) {
        if(!in) {
            menu_find = find_here;
            bool const notes = notes_there(sj_of[s]);
            int row = notes ? gn ? 0 : g + 1 : g;
            int p = menu_list(ls->name, notes ? group_row : group_name, ls->ngroups + notes, &row, &gt);
            deep = 0;
            gn = notes && !row;
            if(!gn) g = row - notes;
            if(p < 0) return closed(p == -2);
            if(gn) { if(over_this(open_notes, &(int){ sj_of[s] })) return closed(true); continue; }
            at = top = 0;
        }
        while(1) {
            lg = &ls->groups[g];
            if(in < 2) {
                menu_find = find_here;
                int p = menu_list(lg->name, form_name, lg->n, &at, &top);
                deep = 1;
                if(p == -2) return closed(true);
                if(p < 0) break;
            }
            back_in = in == 2;
            in = 0;
            deep = 2;
            int id = first_id(s) + at;
            for(int j = 0; j < g; j++) id += ls->groups[j].n;
            if(run_form(&lg->forms[at], id)) return closed(true);
        }
        in = 0;
    }
}
bool sci_open(int i) { LATE(sci); return sci_open_at(i, -1); }
bool sci_open_at(int i, int from)
{
    LATE(sci);
    LANG_OURS;
    int s = 0, k = i;
    while(s < NSUBJ && k >= forms_of(s)->n) k -= forms_of(s++)->n;
    if(s == NSUBJ) return false;
    LATE_TAKE(subj[s].pack);
    if(!sci_open_now(s)) return false;                      /* (a message has said why) */
    ls = subj[s].s;
    sci_group_t const *G = ls->groups;
    while(k >= G->n) k -= G++->n;
    F = &G->forms[k];
    return closed(from < 0 ? run_form(F, i) : read_page(F->name, F->page, F->page ? NULL : F->note, from));
}
