/* CG100+: Edexcel's mechanics and vectors for Solve a Question (x_solve.c has the rest, and AQA's). Its papers
   leave letters in (m, g, mu, U, the angle, 2a), so everything here is worked with the CAS: a letter stays a letter
   to the last line, and only a value with none left is written as a decimal. Each part's lines are the ones Pearson's
   mark schemes pay for: the equation as taught, the same with the numbers put in, the answer.
   A combination that can't be done says so: nothing is guessed. */
#include "x_solve_in.h"
#include "x_formula.h"
#include "distmath.h"
#include "board.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

#define MU "\xe6\x4b"
#define SQ "\xe5\xc2"
#define LE "\x10"
#define GE "\x12"
#define DIV "\xb9"
#define TIMES "\xa9"
#define ROOT "\x86"
#define THETA "\xe6\x47"
#define BETA "\xe6\x41"
#define LAMBDA "\xe6\x4a"
#define DEG "\x9c"
#define MINUS "\x87"
#define S1 "\xe5\xd1"
#define S2 "\xe5\xd2"
#define S3 "\xe5\xd3"
#define HALF "\x01" "1\x02" "2\x03"
#define MS2 "m/s" SQ
enum { L_G = 6, L_M = 12, L_T = 19, L_U = 20 };        /* letters as the CAS numbers them */

//--- Values ----------------------------------------------------------------------------------

static double val(cx v) { return v ? cas_eval(v, NULL) : NAN; }       /* NAN: letters left in it */
static bool isnum(cx v) { return isfinite(val(v)); }
/* its size with every letter 1 (lengths in a, forces in mg: only ratios are asked of it) and g 9.8 */
static double val1(cx v)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = 1;
    sv[L_G] = 9.8;
    return v ? cas_eval(v, sv) : NAN;
}
/* the letters 0..S_COUNT-1 in v, without those of skip (-1: none); *first one of them */
static int letters(cx v, int skip, int *first)
{
    int n = 0;
    for(int s = S_COUNT - 1; s >= 0; s--) {
        if(s == skip || (s >= S_R && s < S_F0) || c_free_of(v, s)) continue;
        n++;
        if(first) *first = s;
    }
    return n;
}
static cx simp(cx v) { return cas_simplify(v); }
static __attribute__((noinline)) cx simp_mul(cx a, cx b) { return simp(c_mul(a, b)); }
static __attribute__((noinline)) cx simp_less(cx a, cx b) { return simp(c_sub(a, b)); }
static __attribute__((noinline)) cx simp_add(cx a, cx b) { return simp(c_add(a, b)); }
static __attribute__((noinline)) cx simp_neg(cx a) { return simp(c_neg(a)); }
static cx slot(int i, char const *name) { cas_slot_name[i] = name; return c_sym(S_F0 + i); }
static bool ends(double d, int places)      /* d is a decimal of so many places */
{
    double k = d * pow(10, places);
    return fabs(k - round(k)) < 1e-7 && fabs(d) < 1e7;
}
/* the decimals in v (no whole-number value) to 5 figures */
static cx round_in(cx v)
{
    int t = c_type(v);
    if(t == C_FLT) {
        return c_flt(c_sf(c_float(v), 5));
    }
    if((t != C_ADD && t != C_MUL && t != C_POW && t != C_FN) || !c_has_float(v)) return v;
    cx k[12];
    int n = c_n(v);
    if(n > 12) return v;
    for(int i = 0; i < n; i++) k[i] = round_in(c_arg(v, i));
    return t == C_ADD ? c_sum(k, n) : t == C_MUL ? c_prod(k, n) : t == C_POW ? c_pow(k[0], k[1]) : c_fn(c_kind(v), k[0]);
}
/* v as a Working line shows it: 39.2 (not 196/5), 12/13 kept, letters' decimals short */
static cx shown(cx v)
{
    double d = val(v);
    int64_t p, q;
    if(!isfinite(d)) return round_in(v);
    if(c_rational(v, &p, &q)) return q == 1 ? v : ends(d, 4) ? c_flt(d) : q <= 999 && llabs(p) < 100000 ? v : round_in(c_flt(d));
    return c_has_float(v) || (c_rational(simp_mul(v, v), &p, &q) && q > 9999) ? round_in(c_flt(d)) : v;
}

//--- A line put together from pieces ----------------------------------------------------------
/* cas_work_text's marks, with a times sign only where one is needed: 5x9.8, mg, 5g, 2a cos(theta) */

typedef struct { char t[100]; cx r[10]; int nr, len; char last; bool over; } lb;    /* last: 0 nothing before, 'd' a number, 'l' a letter */

static void ls(lb *b, char const *s)                    /* text as it is: = + - and words */
{
    int l = strlen(s);
    if(b->len + l >= (int)sizeof b->t) { b->over = true; return; }
    memcpy(b->t + b->len, s, l + 1);
    b->len += l;
    b->last = 0;
}
static void lb0(lb *b, char const *s) { memset(b, 0, sizeof *b); ls(b, s); }
static void lcx(lb *b, cx v)
{
    if(b->nr >= 10 || !v) { b->over = true; return; }
    char m[3] = { 6, (char)('0' + b->nr), 0 };
    b->r[b->nr++] = v;
    ls(b, m);
}
static void lname(lb *b, char const *n) { ls(b, n); b->last = 'l'; }      /* a letter: m, g, P */
static void lv(lb *b, cx v)                             /* a value, multiplied to what is before it */
{
    v = shown(v);
    int t = c_type(v);
    bool letter = t == C_SYM || (t == C_POW && c_type(c_arg(v, 0)) == C_SYM), sum = t == C_ADD;
    if(b->last && !letter && !sum) ls(b, TIMES);
    lcx(b, v);
    b->last = letter ? 'l' : sum ? 'l' : 'd';
}
static void ltrig(lb *b, char const *t)                 /* sin 35 deg, cos(theta) */
{
    if(b->last == 'd') ls(b, TIMES);
    else if(b->last == 'l') ls(b, " ");
    ls(b, t);
    b->last = 'd';
}
static void lunit(lb *b, char const *u) { if(u && *u) { if(strcmp(u, DEG)) ls(b, " "); ls(b, u); } }
static void le(lb *b)                                   /* the line written */
{
    if(b->over) return;                                 /* (never half a line) */
    cas_work_text("", b->t, b->r, b->nr);
    take();
}
static bool same_line(lb const *a, lb const *b)
{
    if(a->nr != b->nr || strcmp(a->t, b->t)) return false;
    for(int i = 0; i < a->nr; i++) if(c_cmp(a->r[i], b->r[i])) return false;
    return true;
}
#define W(t, ...) work_line(t, (cx[]){ __VA_ARGS__ }, sizeof((cx[]){ __VA_ARGS__ }) / sizeof(cx))
static void work_line(char const *t, cx const *r, int n)
{
    cx s[10];
    for(int i = 0; i < n; i++) s[i] = shown(r[i]);
    cas_work_text("", t, s, n);
    take();
}
/* the line as an answer row under label l (NULL: none) */
static void lanswer(lb *b, char const *l)
{
    expr_t *e = m2_new(NULL, 0, false), *w = text_row(plab(l ? l : ""));
    if(e && w && !b->over) {
        bool low = cas_show_lower;
        cas_show_lower = true;
        cas_work_text("", b->t, b->r, b->nr);
        cas_work_row_expr(cas_work_n() - 1, e);
        cas_work_reset();
        cas_show_lower = low;
        cursor_t c = { w, w->n };
        m2_insert_expr(&c, e);
        S->shown(NULL, w);
        w = NULL;
    }
    m2_free(e);
    m2_free(w);
}
/* an answer: a Working line and a row. A number to the accuracy asked with its unit; letters exactly.
   exact: a fraction or a root stays one (mu = 8/19), its decimal on FORMAT */
static void out_(char const *name, cx v, char const *unit, bool exact)
{
    double d = val(v);
    lb b;
    lb0(&b, name);
    int64_t p, q;
    bool frac = c_rational(v, &p, &q) ? q != 1 && !ends(d, 4) && q <= 9999 : !c_has_float(v);
    if(isfinite(d) && !(exact && frac)) {
        char n[40];
        fmt_acc(d, n, sizeof n);
        ls(&b, n);
        lunit(&b, unit);
        le(&b);
        if(unit && !strcmp(unit, DEG)) { char t[80]; snprintf(t, sizeof t, "%s%s" DEG, name, n); answer_p(t); return; }
        ans_num(name, d, unit);
        return;
    }
    v = shown(v);
    lcx(&b, v);
    if(isfinite(d)) lunit(&b, unit);
    le(&b);
    if(isfinite(d)) val_p(name, v);
    else { lb r; lb0(&r, ""); lcx(&r, v); lanswer(&r, name); }
}
static void out(char const *name, cx v, char const *unit) { out_(name, v, unit, false); }

static cx dec(cx v) { return isnum(v) ? round_in(c_flt(val(v))) : v; }      /* a force: 3.77, not 49/13 */
/* v = k * unit, unit a product of letters (mg, g), written the way the question does: 12/13 mg, g/13 (5-12mu);
   false: v isn't that */
static bool lof(lb *b, cx v, cx unit, char const *un)
{
    cx k = simp(c_div(v, unit));
    if(cas_error) { cas_error = 0; return false; }
    for(int s = 0; s < S_X; s++) if(!c_free_of(unit, s) && !c_free_of(k, s)) return false;
    k = cas_expand(k);
    if(c_type(k) != C_ADD) {
        if(!c_free_of(k, S_THETA)) { ls(b, un); ls(b, " "); lcx(b, k); return true; }       /* mg cos(theta) */
        if(c_is(k, -1)) ls(b, MINUS); else if(!c_is(k, 1)) lcx(b, shown(k));
        ls(b, un);
        return true;
    }
    if(c_has_float(k)) return false;
    for(int L = 1; L <= 400; L++) {                     /* whole numbers in the bracket */
        cx e = cas_expand(c_mul(c_int(L), k));
        bool whole = c_type(e) == C_ADD;
        for(int i = 0; whole && i < c_n(e); i++) {
            cx t = c_arg(e, i), n = c_type(t) == C_MUL ? c_arg(t, 0) : t;
            int64_t p, q;
            if(c_rational(n, &p, &q) && q != 1) whole = false;
        }
        if(!whole) continue;
        char t[40];
        if(L == 1) snprintf(t, sizeof t, "%s", un); else snprintf(t, sizeof t, "\x01%s\x02%d\x03", un, L);
        ls(b, t);
        ls(b, "(");
        lcx(b, e);
        ls(b, ")");
        return true;
    }
    return false;
}

/* the one unknown s of eq (= 0), eq straight in s; 0: it isn't */
static cx linear_root(cx eq, int s)
{
    cx k = simp(cas_diff(eq, s));
    if(cas_error || !k || !c_free_of(k, s) || c_is(k, 0)) return 0;
    cx v = simp(c_div(c_neg(cas_subst(eq, s, c_int(0))), k));
    return cas_error ? 0 : v;
}
/* every real root of eq (= 0) in s, up to max */
static int roots_of(cx eq, int s, cx *out, int max)
{
    cx r = linear_root(eq, s);
    if(r) { out[0] = r; return 1; }
    if(cas_error) return 0;
    int n = 0, wn = cas_work_n();
    r = zeros_of(eq, s);
    if(!r || cas_error) { cas_error = 0; r = letters(eq, s, NULL) ? 0 : cas_solve_numeric(c_rel(R_EQ, eq, c_int(0)), s); }
    cas_work_trim(wn);
    if(!r || cas_error) { cas_error = 0; return 0; }
    int m = c_type(r) == C_LIST ? c_n(r) : 1;
    for(int i = 0; i < m && n < max; i++) {
        cx v = c_type(r) == C_LIST ? c_arg(r, i) : r;
        if(c_type(v) == C_REL) v = c_arg(v, 1);
        if(!c_free_of(v, s) || !c_free_of(v, S_I)) continue;
        out[n++] = simp(v);
    }
    return n;
}

//--- An angle as the question gives it ----------------------------------------------------------

typedef struct {
    bool known;
    cx s, k, t;                         /* sin, cos, tan */
    double deg;
    char sn[40], kn[40], tn[40];        /* as a line names them: sin(theta) */
    char sv[40], kv[40];                /* in degrees: sin 35 deg ("": the values s and k) */
} trig_t;
#define TRIG_CHOICE 4                   /* degrees, sin, cos, tan: the forms' Given: list */

static bool trig_of(A, int how, int f, char const *nm, trig_t *t)
{
    memset(t, 0, sizeof *t);
    snprintf(t->sn, sizeof t->sn, "sin %s", nm);
    snprintf(t->kn, sizeof t->kn, "cos %s", nm);
    snprintf(t->tn, sizeof t->tn, "tan %s", nm);
    if(!a[f][0]) {
        t->s = c_fn(F_SIN, c_sym(S_THETA));
        t->k = c_fn(F_COS, c_sym(S_THETA));
        t->t = c_div(t->s, t->k);
        t->deg = NAN;
        return true;
    }
    bool ok = true;
    cx g = parse(a[f], f, &ok), one = c_int(1), half = c_rat(1, 2);
    if(!ok) return false;
    double v = val(g);
    if(!isfinite(v)) return fail("Math ERROR", "A number, or empty to keep " THETA, f);
    double th = how == 0 ? v * DM_PI / 180 : how == 1 ? asin(v) : how == 2 ? acos(v) : atan(v);
    if(!(th >= -1e-12 && th < DM_PI / 2 - 1e-9)) return fail("Range ERROR", how ? "Its angle: from 0" DEG " to 90" DEG : "From 0" DEG " to 90" DEG, f);
    t->known = true;
    t->deg = th * 180 / DM_PI;
    cx g2 = c_mul(g, g);
    #define RT(e) simp(c_pow(e, half))
    if(how == 0) {
        int w = fabs(v - 30) < 1e-12 ? 1 : fabs(v - 45) < 1e-12 ? 2 : fabs(v - 60) < 1e-12 ? 3 : v == 0 ? 0 : -1;
        t->s = w >= 0 ? RT(c_rat(w, 4)) : c_flt(sin(th));
        t->k = w >= 0 ? RT(c_rat(4 - w, 4)) : c_flt(cos(th));
        char n[24];
        nb(v, 10, n);
        snprintf(t->sv, sizeof t->sv, "sin %s" DEG, n);
        snprintf(t->kv, sizeof t->kv, "cos %s" DEG, n);
    }
    else if(how == 1) { t->s = g; t->k = RT(c_sub(one, g2)); }
    else if(how == 2) { t->k = g; t->s = RT(c_sub(one, g2)); }
    else { t->k = simp(c_div(one, RT(c_add(one, g2)))); t->s = simp_mul(g, t->k); }
    t->t = how == 3 ? g : simp(c_div(t->s, t->k));
    return cas_error ? fail("Math ERROR", NULL, f) : true;
}
static void lsin(lb *b, trig_t const *t, bool nums)
{
    if(!nums || !t->known) ltrig(b, t->sn); else if(t->sv[0]) ltrig(b, t->sv); else lv(b, t->s);
}
static void lcos(lb *b, trig_t const *t, bool nums)
{
    if(!nums || !t->known) ltrig(b, t->kn); else if(t->kv[0]) ltrig(b, t->kv); else lv(b, t->k);
}
/* "tan = 3/4: sin = 3/5, cos = 4/5" */
static void trig_line(trig_t const *t, int how)
{
    if(!t->known || !how) return;
    char s[90];
    snprintf(s, sizeof s, "%s = \x06" "0, %s = \x06" "1", t->sn, t->kn);
    W(s, t->s, t->k);
}

//--- Vectors in i, j (k) ------------------------------------------------------------------------

static void lijk(lb *b, cx const *v, int n)             /* 3i-2j+(p+3)k */
{
    static char const *const u[3] = { "i", "j", "k" };
    bool any = false;
    for(int c = 0; c < n; c++) {
        cx w = shown(v[c]);
        if(c_is(w, 0) || val(w) == 0) continue;
        bool neg = isnum(w) ? val(w) < 0 : c_type(w) == C_MUL && isnum(c_arg(w, 0)) && val(c_arg(w, 0)) < 0;
        if(neg) { ls(b, MINUS); w = c_neg(w); }
        else if(any) ls(b, "+");
        if(!c_is(w, 1)) {
            bool br = c_type(w) == C_ADD && !any;       /* (after + the brackets come by themselves) */
            if(br && !neg) { ls(b, "("); lcx(b, w); ls(b, ")"); } else lcx(b, w);
        }
        ls(b, u[c]);
        any = true;
    }
    if(!any) ls(b, "0");
}
static void lsq(lb *b, cx v)                            /* v squared: its size (a minus goes), a fraction in brackets */
{
    if(isnum(v) && val(v) < 0) v = simp_neg(v);
    v = shown(v);
    int64_t p, q = 1;
    bool br = c_type(v) != C_FLT && (!c_rational(v, &p, &q) || q != 1) && c_type(v) != C_SYM;
    if(br) ls(b, "(");
    lcx(b, v);
    ls(b, br ? ")" SQ : SQ);
}
static void lsize(lb *b, char const *nm, cx const *v, int n)    /* |v|=root of the squares */
{
    lb0(b, nm);
    ls(b, ROOT "(");
    for(int c = 0; c < n; c++) { if(c) ls(b, "+"); lsq(b, v[c]); }
    ls(b, ")");
    le(b);
}
/* the direction of a vector with numbers: from i, or from -i when it points left; and its bearing */
static void direction_lines(double x, double y, char const *what)
{
    if(x == 0 && y == 0) return;
    char t[120], n[40], ax[40], ay[40], bn[40];
    double ang = x == 0 ? 90 : atan(fabs(y) / fabs(x)) * 180 / DM_PI, be = atan2(x, y) * 180 / DM_PI;
    if(be < 0) be += 360;
    fmt_acc(ang, n, sizeof n);
    fmt_acc(be, bn, sizeof bn);
    nb(fabs(x), 6, ax);
    nb(fabs(y), 6, ay);
    if(x == 0 || y == 0) snprintf(t, sizeof t, "%s: along %s%s", what, x < 0 || y < 0 ? MINUS : "", x == 0 ? "j" : "i");
    else {
        linef("tan" THETA "=%s" DIV "%s, " THETA "=%s" DEG, ay, ax, n);
        snprintf(t, sizeof t, "%s: %s" DEG " %s %si", what, n, y > 0 ? "above" : "below", x < 0 ? MINUS : "");
    }
    line(t, false);
    answer_p(t);
    snprintf(t, sizeof t, "Bearing (j is north)=%s%s" DEG, brg0(bn), bn);
    line(t, false);
    answer_p(t);
}
/* a condition on the vector (x, y): 1 in the direction of p i + q j, 2 parallel to it, 3 perpendicular, 4 on a bearing
   of p degrees. Its lines; the equation (= 0), 0 when it can't be made */
static cx direction_eq(int kind, cx x, cx y, cx p, cx q, char const *nm)
{
    char t[100];
    if(kind == 4) {
        double be = val(p);
        if(!isfinite(be)) { fail("Missing Value", "The bearing in degrees", -1); return 0; }
        be = fmod(fmod(be, 360) + 360, 360);
        double m8 = be / 45;
        char n[24];
        nb(be, 10, n);
        if(fabs(m8 - round(m8)) < 1e-9) {
            static signed char const e[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
            int k = (int)round(m8) & 7;
            p = c_int(e[k]);
            q = c_int(e[(k + 2) & 7]);
        }
        else { p = c_flt(sin(be * DM_PI / 180)); q = c_flt(cos(be * DM_PI / 180)); }
        if(!c_is(q, 0) && !c_is(p, 0)) {
            linef("Bearing %s%s" DEG ": tan %s" DEG "=i part" DIV "j part", brg0(n), n, n);
            W("\x06" "0 = \x01\x06" "1\x02\x06" "2\x03", simp(c_div(p, q)), x, y);
        }
        else { snprintf(t, sizeof t, "Bearing %s%s" DEG ": the %s part is 0", brg0(n), n, c_is(q, 0) ? "j" : "i"); line(t, false); }
    }
    else {
        if(c_is(p, 0) && c_is(q, 0)) { fail("Missing Value", "Fill in the direction's i, j", -1); return 0; }
        lb b;
        lb0(&b, nm);
        ls(&b, kind == 3 ? " perpendicular to " : kind == 2 ? " parallel to " : " is a positive multiple of ");
        lijk(&b, (cx[]){ p, q }, 2);
        le(&b);
        if(kind == 3) {                                 /* turned a quarter: the same as parallel to (-q, p) */
            cx r = c_neg(q);
            q = p;
            p = r;
        }
        if(c_is(p, 0) || c_is(q, 0)) line(c_is(p, 0) ? "so its i part is 0" : "so its j part is 0", false);
        else if(!(c_is(p, 1) && c_is(q, 1))) W("\x01\x06" "0\x02\x06" "1\x03 = \x01\x06" "2\x02\x06" "3\x03", x, p, y, q);
        else line("so the i part = the j part", false);
    }
    cx eq = c_is(p, 0) ? x : c_is(q, 0) ? y : mul_sub(q, x, c_mul(p, y));
    if(!c_is(p, 0) && !c_is(q, 0)) W("\x06" "0 = \x06" "1", simp_mul(q, x), simp_mul(p, y));
    eq = cas_expand(simp(eq));
    if(cas_error) { fail("Math ERROR", NULL, -1); return 0; }
    W("\x06" "0 = 0", eq);
    return eq;
}
/* (x, y) with numbers points the way kind asks (in the direction of, on a bearing: not the opposite way) */
static bool same_way(int kind, double x, double y, cx p, cx q)
{
    if(kind != 1 && kind != 4) return true;
    double u = val(p), v = val(q);
    if(kind == 4) { double be = u * DM_PI / 180; u = sin(be); v = cos(be); }
    return !(isfinite(x) && isfinite(y)) || x * u + y * v > 0;
}

//--- Forces on a slope ----------------------------------------------------------------------------

/* fields: 0 Given: 1 its value 2 m 3 Motion: 4 Force: 5 P 6 its angle 7 mu 8 a 9 R 10 F 11 g: 12 Accuracy */
enum { SM_CHOOSE, SM_REST, SM_LETGO, SM_DOWN, SM_UP, SM_SLIPDOWN, SM_SLIPUP };
enum { SF_NONE, SF_UP, SF_DOWN, SF_FLAT, SF_ANGLE };
enum { V_M, V_P, V_MU, V_A, V_R, V_F, V_N };
static struct {
    cx x[V_N], g;                       /* 0: not known yet */
    trig_t th, be;                      /* the slope; P's angle above it */
    int force, dir;                     /* dir: +1 up the slope (level: with P), -1 down it: the way it moves or is about to */
    bool level, moving, side;           /* side: F's way is known (against dir); else F is found with its way */
    bool fdown;                         /* at rest: F acts down the slope */
} sl;
static char const *const sl_name[V_N] = { "m", "P", MU, "a", "R", "F" };
static cx sl_v(int i) { return sl.x[i] ? sl.x[i] : slot(i, sl_name[i]); }
static void sl_l(lb *b, int i, bool nums)
{
    if(!nums || !sl.x[i]) { lname(b, sl_name[i]); return; }
    if((i == V_R || i == V_F) && !isnum(sl.x[i])) {     /* 12/13 mg */
        if(b->last) ls(b, TIMES);
        lb c = *b;
        if(lof(&c, sl.x[i], c_mul(c_sym(L_M), c_sym(L_G)), "mg")) { *b = c; b->last = 'l'; return; }
        b->last = 0;
    }
    lv(b, i == V_R || i == V_F || i == V_P ? dec(sl.x[i]) : sl.x[i]);
}
static void sl_mg(lb *b, bool nums) { sl_l(b, V_M, nums); if(nums) lv(b, sl.g); else lname(b, "g"); }
/* P's part up the slope and out of it */
static cx sl_pa(void)
{
    cx P = sl_v(V_P);
    return sl.force == SF_NONE ? c_int(0) : sl.force == SF_UP ? P : sl.force == SF_DOWN ? c_neg(P)
         : c_mul(P, sl.force == SF_FLAT ? sl.th.k : sl.be.k);
}
static cx sl_pn(void)
{
    cx P = sl_v(V_P);
    return sl.force == SF_FLAT ? c_neg(c_mul(P, sl.th.s)) : sl.force == SF_ANGLE ? c_mul(P, sl.be.s) : c_int(0);
}
static cx sl_eq(int e)
{
    cx mg = c_mul(sl_v(V_M), sl.g);
    if(e == 0) return c_sub(c_add(sl_v(V_R), sl_pn()), c_mul(mg, sl.th.k));
    if(e == 2) return c_sub(sl_v(V_F), c_mul(sl_v(V_MU), sl_v(V_R)));
    cx net = c_sub(sl_pa(), c_mul(mg, sl.th.s));
    if(!sl.side) return c_sub(net, sl_v(V_F));                      /* at rest: F + down the slope */
    if(sl.dir < 0) net = c_neg(net);
    net = c_sub(net, sl_v(V_F));
    return sl.moving ? c_sub(net, c_mul(sl_v(V_M), sl_v(V_A))) : net;
}
static void sl_lp(lb *b, bool nums, bool across)                    /* P's part: P cos(theta) */
{
    sl_l(b, V_P, nums);
    if(sl.force == SF_FLAT && !sl.level) { if(across) lcos(b, &sl.th, nums); else lsin(b, &sl.th, nums); }
    if(sl.force == SF_ANGLE) { if(across) lcos(b, &sl.be, nums); else lsin(b, &sl.be, nums); }
}
static void sl_line(int e, bool nums, lb *b)
{
    lb0(b, "");
    if(e == 2) { sl_l(b, V_F, nums); ls(b, "="); sl_l(b, V_MU, nums); sl_l(b, V_R, nums); return; }
    if(e == 0) {
        sl_l(b, V_R, nums);
        if(sl.force == SF_ANGLE) { ls(b, "+"); sl_lp(b, nums, false); }
        ls(b, "=");
        sl_mg(b, nums);
        if(!sl.level) lcos(b, &sl.th, nums);
        if(sl.force == SF_FLAT && !sl.level) { ls(b, "+"); sl_lp(b, nums, false); }
        return;
    }
    bool pull = sl.force != SF_NONE, pup = pull && sl.force != SF_DOWN;
    if(sl.side && sl.moving) {                                       /* forces the way it moves, less the others, = ma */
        bool up = sl.dir > 0, any = false;
        if(pull && pup == up) { sl_lp(b, nums, true); any = true; }
        if(!sl.level && !up) { if(any) ls(b, "+"); sl_mg(b, nums); lsin(b, &sl.th, nums); any = true; }
        if(pull && pup != up) { ls(b, MINUS); sl_lp(b, nums, true); }
        if(!sl.level && up) { ls(b, MINUS); sl_mg(b, nums); lsin(b, &sl.th, nums); }
        if(!(nums && sl.x[V_F] && c_is(sl.x[V_F], 0))) { ls(b, MINUS); sl_l(b, V_F, nums); }
        ls(b, "=");
        sl_l(b, V_M, nums);
        sl_l(b, V_A, nums);
        return;
    }
    /* balanced: up the slope = down the slope */
    bool fd = sl.side ? sl.dir > 0 : sl.fdown, any = false;
    if(pup) { sl_lp(b, nums, true); any = true; }
    if(!fd) { if(any) ls(b, "+"); sl_l(b, V_F, nums); any = true; }
    if(!any) ls(b, "0");
    ls(b, "=");
    any = false;
    if(!sl.level) { sl_mg(b, nums); lsin(b, &sl.th, nums); any = true; }
    if(pull && !pup) { if(any) ls(b, "+"); sl_lp(b, nums, true); any = true; }
    if(fd) { if(any) ls(b, "+"); sl_l(b, V_F, nums); any = true; }
    if(!any) ls(b, "0");
}
static void sl_lines(int e)
{
    lb g, n;
    sl_line(e, false, &g);
    sl_line(e, true, &n);
    le(&g);
    if(!same_line(&g, &n)) le(&n);
}
static char const *sl_unit(int i)
{
    static char const *const u[V_N] = { "kg", "N", "", MS2, "N", "N" };
    return u[i];
}
static void sl_heading(int e)
{
    head(e == 2 ? (sl.moving ? "Friction: it slides, so F=" MU "R" : "About to slip: F=" MU "R")
         : e == 0 ? (sl.level ? "Vertically" : "Perpendicular to the slope")
         : sl.moving ? (sl.level ? "Along the ground: F=ma" : sl.dir > 0 ? "Up the slope: F=ma" : "Down the slope: F=ma")
         : sl.level ? "Along the ground: balanced" : "Along the slope: balanced");
}
static cx sl_unit_mg(void) { return c_mul(c_sym(L_M), c_sym(L_G)); }
static bool sl_in(char const *n, cx v, cx unit, char const *un)
{
    lb b, r;
    lb0(&b, n);
    lb0(&r, "");
    if(isnum(v) || !lof(&b, v, unit, un) || !lof(&r, v, unit, un)) return false;
    le(&b);
    lanswer(&r, n);
    return true;
}
static void sl_answer(int i)
{
    char n[12];
    snprintf(n, sizeof n, "%s=", sl_name[i]);
    cx v = sl.x[i];
    if(i == V_A) {
        v = cas_factor(v);
        if(!v || cas_error) { cas_error = 0; v = sl.x[i]; }
        int l;
        if(letters(v, -1, &l) == 1 && l == L_G) {       /* a = g(3-4mu)/5 with mu a number: in g, then its value */
            lb b;
            lb0(&b, "a=");
            if(!lof(&b, v, c_sym(L_G), "g")) lcx(&b, shown(v));
            le(&b);
            v = simp(cas_subst(v, L_G, c_rat(49, 5)));
        }
        sl.x[i] = v;
        double d = val(v);
        if(!sl_in(n, v, c_sym(L_G), "g")) out(n, v, sl_unit(i));
        if(!sl.level) {
            linef(fabs(d) < 1e-9 ? "a=0: it moves at a constant speed" : d < 0 ? "a is negative: it is slowing down" : "(a is %s the slope)", sl.dir > 0 ? "up" : "down");
            if(fabs(d) < 1e-9) answer_text("(constant speed)");
            else if(d < 0) answer_text("(it is slowing down)");
            else answer_text(sl.dir > 0 ? "(up the slope)" : "(down the slope)");
        }
        else if(fabs(d) < 1e-9) answer_text("(constant speed)");
        else if(d < 0) { line("a is negative: it is slowing down", false); answer_text("(it is slowing down)"); }
        if(isfinite(d)) carry_num("a=", d); else carry("a=", v);
        return;
    }
    if(!((i == V_R || i == V_F || i == V_P) && sl_in(n, v, sl_unit_mg(), "mg"))) out_(n, v, sl_unit(i), i == V_MU);
    if(i == V_F && !sl.side && !sl.level) {
        char const *w = isfinite(val1(v)) && val1(v) < 1e-12 ? "No friction is needed" : sl.fdown ? "Friction acts down the slope" : "Friction acts up the slope";
        line(sl.fdown ? "It would slide up without F:" : "It would slide down without F:", false);
        line(w, false);
        answer_text(w);
    }
}
/* equation e's one unknown (-1: none or more than one) */
static int sl_one(cx e)
{
    int u = -1;
    for(int i = 0; i < V_N; i++) if(!sl.x[i] && !c_free_of(e, S_F0 + i)) { if(u >= 0) return -1; u = i; }
    return u;
}
static bool sl_solve(void)
{
    bool used[3] = { false, false, !sl.side };
    for(int pass = 0; pass < 8; pass++) {
        bool did = false;
        for(int e = 0; e < 3; e++) {
            if(used[e]) continue;
            cx q = sl_eq(e);
            int u = sl_one(q);
            if(u < 0) {
                bool none = true;
                for(int i = 0; i < V_N; i++) if(!sl.x[i] && !c_free_of(q, S_F0 + i)) none = false;
                if(none) {                              /* everything in it known: it must hold */
                    used[e] = true;
                    double d = val(simp(q));
                    if(isfinite(d) && fabs(d) > 0.02 * (1 + fabs(val1(sl_v(V_R))))) return fail("Math ERROR", "The values don't fit together:\ncheck them and Motion", -1);
                }
                continue;
            }
            cx r = linear_root(q, S_F0 + u);
            if(!r) return fail("Math ERROR", NULL, -1);
            if(u == V_F && !sl.side && val1(r) < 0) { r = simp_neg(r); sl.fdown = false; }
            else if(u == V_F && !sl.side) sl.fdown = val1(r) > 1e-12;
            if(u == V_P && sl.side && val1(r) < -1e-9) return fail("Math ERROR", "P comes out below 0: check Motion\nand which way P acts", 4);
            sl_heading(e);
            sl_lines(e);
            sl.x[u] = r;
            if(!solved()) return false;
            if((u == V_R || u == V_F || u == V_MU || u == V_M) && val1(r) < -1e-9)
                return fail("Math ERROR", u == V_R ? "R is negative: it leaves the slope" : u == V_F || u == V_MU ? "Friction is negative: check Motion\nand the values" : "m is negative: check the values", -1);
            sl_answer(u);
            next_part();
            used[e] = did = true;
            if(e == 1 && !sl.side) used[1] = true;
        }
        if(did) continue;
        /* P (or m) in both directions, F = mu R: R in terms of it, put into the other */
        if(sl.side && !used[0] && !used[1] && !used[2] && sl.x[V_MU] && !sl.x[V_R] && !sl.x[V_F]) {
            int u = !sl.x[V_P] && sl.force != SF_NONE ? V_P : V_M;
            if(!sl.x[u] && (sl.x[V_M] || u == V_M) && (!sl.moving || sl.x[V_A])) {
                cx R = linear_root(sl_eq(0), S_F0 + V_R), F = R ? simp_mul(sl.x[V_MU], R) : 0;
                cx q = F ? cas_subst(sl_eq(1), S_F0 + V_F, F) : 0, r = q ? linear_root(q, S_F0 + u) : 0;
                if(!r) return fail("Math ERROR", "Can't find it from these values", -1);
                sl_heading(1);
                sl_lines(1);
                line(sl.level ? "Up: " : "Perpendicular to the slope:", false);
                sl_lines(0);
                W("F=" MU "R=\x06" "0", isnum(F) ? dec(F) : F);
                line("Put F into the first equation:", false);
                sl.x[u] = r;
                if(val1(r) < 0) return fail("Math ERROR", "No such force: check Motion", -1);
                sl_answer(u);
                next_part();
                continue;
            }
        }
        /* what the question leaves as a letter: mu, then P */
        if(sl.side && !sl.x[V_MU] && !sl.x[V_A] && sl.moving) { sl.x[V_MU] = slot(V_MU, MU); continue; }
        if(sl.force != SF_NONE && !sl.x[V_P] && !sl.x[V_A] && sl.moving) { sl.x[V_P] = slot(V_P, "P"); continue; }
        break;
    }
    return true;
}
/* at rest unless mu < tan(theta): for a block let go with no other force */
static void sl_stays(void)
{
    head("Let go from rest");
    W("It slides only if " MU " < tan " THETA "=\x06" "0", sl.th.t);
    lb b;
    lb0(&b, MU GE);
    lcx(&b, shown(sl.th.t));
    ls(&b, ": it stays at rest");
    le(&b);
    lanswer(&b, "If ");
    next_part();
}
static bool em_slope(A, uint8_t const *ch)
{
    static uint8_t const at[V_N] = { 2, 5, 7, 8, 9, 10 };
    memset(&sl, 0, sizeof sl);
    int mo = ch[3];
    if(!cas_ready() || !trig_of(a, ch[0], 1, THETA, &sl.th)) return false;
    if(mo == SM_CHOOSE) return fail("Missing Value", "Motion: choose how it moves", 3);
    bool ok = true, let = false;
    sl.force = ch[4];
    for(int i = 0; i < V_N; i++) if(a[at[i]][0]) { sl.x[i] = parse(a[at[i]], at[i], &ok); if(ok && letters(sl.x[i], -1, NULL)) let = true; }
    if(!ok) return false;
    if(sl.force == SF_NONE && sl.x[V_P] && !c_is(sl.x[V_P], 0)) return fail("Missing Value", "Force: choose which way P acts", 4);
    if(sl.force != SF_NONE && sl.x[V_P] && c_is(sl.x[V_P], 0)) { sl.force = SF_NONE; }
    if(sl.force == SF_NONE) sl.x[V_P] = c_int(0);
    if(sl.force == SF_ANGLE) {
        if(!a[6][0]) return fail("Missing Value", "P's angle: above the slope", 6);
        if(!trig_of(a, 0, 6, BETA, &sl.be)) return false;
    }
    for(int i = 0; i < V_N; i++) if(sl.x[i] && i != V_A && val(sl.x[i]) < 0) return fail("Range ERROR", "0 or more: Motion and Force say\nwhich way it acts", at[i]);
    if(sl.x[V_M] && c_is(sl.x[V_M], 0)) return fail("Range ERROR", "m: more than 0", 2);
    sl.level = sl.th.known && sl.th.deg < 1e-9;
    bool mlet = false;
    if(!sl.x[V_M] && !(sl.x[V_R] && isnum(sl.x[V_R])) && !(sl.x[V_F] && isnum(sl.x[V_F])) && !(sl.force != SF_NONE && sl.x[V_P] && isnum(sl.x[V_P]))) sl.x[V_M] = c_sym(L_M);   /* (no mass given: m) */
    if(sl.x[V_M] && letters(sl.x[V_M], -1, NULL)) mlet = true;
    sl.g = ch[11] == 3 ? c_int(10) : ch[11] == 2 || (mlet && ch[11] != 1) ? c_sym(L_G) : ch[11] == 1 ? c_rat(981, 100) : c_rat(49, 5);
    if(!sl.th.known && (mo == SM_SLIPDOWN || mo == SM_REST) && sl.force == SF_NONE && sl.x[V_MU]) {
        /* the steepest slope it can rest on */
        double m = val(sl.x[V_MU]);
        head("On the point of slipping: F=" MU "R");
        line("R=mg cos " THETA ", F=mg sin " THETA, false);
        line("mg sin " THETA "=" MU "mg cos " THETA, false);
        W("so tan " THETA "=" MU "=\x06" "0", sl.x[V_MU]);
        if(isfinite(m)) out(THETA "=", c_flt(atan(m) * 180 / DM_PI), DEG);
        else { lb b; lb0(&b, ""); lcx(&b, sl.x[V_MU]); lanswer(&b, "tan " THETA "="); }
        return !cas_error;
    }
    if(!sl.th.known && !let && sl.x[V_A] && sl.x[V_MU] && isnum(sl.x[V_A]) && (mo == SM_DOWN || mo == SM_UP) && sl.force != SF_FLAT) {
        /* the slope from its acceleration: the Formula Solver's search (its a and P are up the slope) */
        static signed char const map[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
        static char b[9][200];
        memset(b, 0, sizeof b);
        snprintf(b[1], sizeof b[1], "%s", a[2][0] ? a[2] : "1");
        snprintf(b[2], sizeof b[2], "%s", ch[11] == 1 ? "9.81" : "9.8");
        snprintf(b[3], sizeof b[3], "%s", a[7]);
        if(sl.force != SF_NONE && !a[5][0]) return fail("Missing Value", "Give P, or the slope", 5);
        snprintf(b[4], sizeof b[4], sl.force == SF_DOWN ? "~(%.180s)" : "%.180s", sl.force == SF_NONE ? "0" : a[5]);
        snprintf(b[5], sizeof b[5], mo == SM_DOWN ? "~(%.180s)" : "%.180s", a[8]);
        if(sl.force == SF_ANGLE) snprintf(b[8], sizeof b[8], "%s", a[6]);
        return t_mech((char const (*)[200])b, mo == SM_DOWN ? 3 : 2, map, 9);
    }
    if(sl.x[V_A] && !c_is(sl.x[V_A], 0) && mo != SM_DOWN && mo != SM_UP) return fail("Math ERROR", "It has an acceleration: Motion is\nMoving up or Moving down", 3);
    trig_line(&sl.th, ch[0]);
    sl.moving = mo == SM_DOWN || mo == SM_UP;
    sl.side = mo != SM_REST && mo != SM_LETGO;
    sl.dir = mo == SM_DOWN || mo == SM_SLIPDOWN ? -1 : 1;
    if(sl.level) {
        if(sl.force == SF_FLAT) sl.force = SF_UP;       /* (on level ground: the same thing) */
        sl.dir = sl.force == SF_DOWN ? -1 : 1;
    }
    if(mo == SM_LETGO) {
        /* the pull along against the greatest friction */
        if(!sl.x[V_MU] || !isnum(sl.x[V_MU])) {
            if(sl.force != SF_NONE || !sl.th.known || sl.level) return fail("Missing Value", MU ": needed to know if it slides", 7);
            sl_stays();
            sl.moving = sl.side = true;
            sl.dir = -1;
            return sl_solve();
        }
        if(sl.force != SF_NONE && !sl.x[V_P]) return fail("Missing Value", "P: needed to know if it slides", 5);
        cx mg = c_mul(sl_v(V_M), sl.g), along = simp_less(sl_pa(), c_mul(mg, sl.th.s)), R = linear_root(sl_eq(0), S_F0 + V_R);
        if(!R || cas_error) return fail("Math ERROR", NULL, -1);
        if(val1(R) < 0) return fail("Math ERROR", "R is negative: it leaves the slope", -1);
        if(letters(simp(c_div(along, mg)), -1, NULL) || !sl.x[V_M]) return fail("Math ERROR", "Needs the numbers (P, m, " THETA ") to\nknow if it slides", -1);
        cx top = simp_mul(sl.x[V_MU], R);
        bool down = val1(along) < 0;
        cx size = down ? simp_neg(along) : along;
        head("Does it slide?");
        sl_lines(0);
        W("R=\x06" "0", dec(R));
        W("Greatest friction " MU "R=\x06" "0", dec(top));
        lb b;
        lb0(&b, sl.level ? "Force along the ground=" : down ? "Force down the slope=" : "Force up the slope=");
        lcx(&b, dec(size));
        le(&b);
        if(val1(size) <= val1(top) + 1e-9) {
            line("Not more than the greatest friction,", false);
            line("so it stays at rest", false);
            answer_p("It stays at rest: a=0");
            sl.x[V_R] = R;
            sl.x[V_F] = size;
            out("F=", size, "N");
            line("(F is only as big as it needs to be)", false);
            return !cas_error;
        }
        line("More than the greatest friction,", false);
        line(sl.level ? "so it slides" : down ? "so it slides down" : "so it slides up", false);
        answer_p(sl.level ? "It slides" : down ? "It slides down the slope" : "It slides up the slope");
        next_part();
        sl.moving = sl.side = true;
        sl.dir = down ? -1 : 1;
        return sl_solve();
    }
    if(mo == SM_REST && sl.x[V_F] && !sl.x[V_P]) return fail("Math ERROR", "F can act up or down: Motion is\nAbout to slip up, or down", 3);
    cx mu = sl.x[V_MU];
    if(mo == SM_REST) sl.x[V_MU] = mu ? mu : 0;
    cx a0 = sl.x[V_A];
    if(!sl.moving) sl.x[V_A] = c_int(0);
    if(!sl_solve()) return false;
    (void)a0;
    if(part == 'a') return fail("Missing Value", "Not enough given to find it", -1);
    if(mo == SM_REST && sl.x[V_F] && sl.x[V_R]) {
        cx need = simp(c_div(sl.x[V_F], sl.x[V_R]));
        if(!solved()) return false;
        double n = val(need);
        head("At rest: F" LE MU "R");
        W(MU GE "\x01" "F\x02" "R\x03 = \x06" "0", need);
        if(!sl.th.known && sl.force == SF_NONE) { line("so " MU GE "tan " THETA, false); answer_p(MU GE "tan " THETA); }
        else if(mu && isnum(mu) && isfinite(n) && val(mu) < n - 1e-9) {
            line("But " MU " is less than this: it can't rest", false);
            answer_p("It can't stay at rest: " MU " is too small");
        }
        else { lb b; lb0(&b, ""); lcx(&b, shown(need)); lanswer(&b, MU GE); }
        next_part();
    }
    if((mo == SM_DOWN) && sl.force == SF_NONE && sl.th.known && !isnum(sl.x[V_MU] ? sl.x[V_MU] : c_int(0))) sl_stays();
    if(sl.force == SF_ANGLE && val1(sl.x[V_R] ? sl.x[V_R] : c_int(1)) < 0) return fail("Math ERROR", "R is negative: it leaves the slope", -1);
    return solved();
}

//--- Projectiles --------------------------------------------------------------------------------

/* fields: 0 U 1 Given: 2 its value 3 Across 4 Up 5 h 6 g 7 through x 8 y 9 air time 10 at time 11 R 12 H 13 landing speed
   14 Accuracy */
static cx pj_U, pj_g, pj_h;
static trig_t pj_th;
static bool pj_col, pj_uk;              /* velocity as a column; U known (a number, or the letter typed) */
static cx pj_ux(void) { return simp_mul(pj_U, pj_th.k); }
static cx pj_uy(void) { return simp_mul(pj_U, pj_th.s); }
static void pj_across(lb *b) { if(pj_col) { lv(b, pj_ux()); return; } lv(b, pj_U); lcos(b, &pj_th, true); }
static void pj_up(lb *b) { if(pj_col) { lv(b, pj_uy()); return; } lv(b, pj_U); lsin(b, &pj_th, true); }
static void pj_half_g(lb *b) { if(isnum(pj_g)) { ls(b, HALF); b->last = 'd'; lv(b, pj_g); } else { ls(b, HALF); lcx(b, pj_g); } b->last = 'd'; }

static void pj_equations(void)
{
    lb b;
    head("The motion: across, and up");
    lb0(&b, "Across (no force): x="); pj_across(&b); ls(&b, TIMES "t"); le(&b);
    lb0(&b, "Up: y="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
}
/* 1/cos^2 = 1 + tan^2: y = x tan - g x^2 (1 + tan^2) / (2U^2) */
static void pj_path(void)
{
    cx x = c_sym(S_X), ux = pj_ux();
    pj_equations();
    lb b;
    lb0(&b, "t = \x01x\x02"); pj_across(&b); ls(&b, "\x03, put into y:"); le(&b);
    lb0(&b, "y = "); pj_up(&b);
    ls(&b, TIMES "\x01x\x02"); b.last = 0; pj_across(&b); ls(&b, "\x03" MINUS); pj_half_g(&b);
    ls(&b, "(\x01x\x02"); b.last = 0; pj_across(&b); ls(&b, "\x03)" SQ);
    le(&b);
    if(pj_th.known || pj_col) {
        cx k1 = simp(c_div(pj_uy(), ux)), k2 = simp(c_div(pj_g, c_times(2, c_mul(ux, ux))));
        if(cas_error) { cas_error = 0; return; }
        lb0(&b, "y = ");
        bool flat = c_is(k1, 0);
        if(!flat) { int64_t p, q; if(!c_is(k1, 1)) lcx(&b, c_rational(k1, &p, &q) && q <= 99 ? k1 : shown(k1)); ls(&b, "x"); }
        ls(&b, MINUS);
        int64_t p, q;
        if(c_rational(k2, &p, &q) && q <= 99999 && p <= 999) {
            char t[60], n[24];
            if(p == 1) snprintf(n, sizeof n, "x" SQ); else snprintf(n, sizeof n, "%dx" SQ, (int)p);
            if(q == 1) snprintf(t, sizeof t, "%s", n); else snprintf(t, sizeof t, "\x01%s\x02%d\x03", n, (int)q);
            ls(&b, t);
        }
        else lcx(&b, round_in(isnum(k2) ? c_mul(c_flt(val(k2)), c_mul(x, x)) : c_mul(k2, c_mul(x, x))));
        le(&b);
        lanswer(&b, "Path: ");
    }
    else {
        line("1" DIV "cos" SQ THETA "=1+tan" SQ THETA ":", false);
        lb0(&b, "y = x tan " THETA MINUS "\x01"); lcx(&b, shown(pj_g)); ls(&b, "x" SQ "\x02" "2"); b.last = 'd';
        if(isnum(pj_U)) { ls(&b, TIMES); lcx(&b, shown(pj_U)); ls(&b, SQ); } else { lcx(&b, pj_U); ls(&b, SQ); }
        ls(&b, "\x03(1+tan" SQ THETA ")"); le(&b);
        lanswer(&b, "");
    }
    next_part();
}
/* a time after it is down: said above the place it would have (nan: letters, no word) */
static void pj_landed(double t, double ux, double uy, double g, double h)
{
    double T = (uy + sqrt(uy * uy + 2 * g * h)) / g;
    if(ux < 0 || !(t > T + 1e-9)) return;
    char s[80], n[40];
    fmt_acc(T, n, sizeof n);
    snprintf(s, sizeof s, "Landed: t=%s s", n);
    line(s, false);
    answer_text(plab(s));
}
/* both known now, as numbers or letters: the usual answers in the order they are asked */
static bool pj_all(A, bool found)
{
    lb b;
    bool nums = isnum(pj_ux()) && isnum(pj_uy()) && isnum(pj_g) && isnum(pj_h);
    double ux = val(pj_ux()), uy = val(pj_uy()), g = val(pj_g), h = val(pj_h);
    cx two = c_int(2);
    if(!found) pj_path();
    if(a[10][0]) {
        bool ok = true;
        cx t = parse(a[10], 10, &ok);
        if(!ok) return false;
        head("At the time given");
        if(isnum(t) && val(t) < 0) return fail("Range ERROR", "At t: 0 or more", 10);
        pj_landed(val(t), ux, uy, g, h);
        lb0(&b, "x="); pj_across(&b); lv(&b, t); le(&b);
        out("x=", simp_mul(pj_ux(), t), "m");
        lb0(&b, "y="); pj_up(&b); lv(&b, t); ls(&b, MINUS); pj_half_g(&b); ls(&b, TIMES); b.last = 0; lv(&b, t); ls(&b, SQ); le(&b);
        out("y=", simp_less(c_mul(pj_uy(), t), mul_div(pj_g, c_mul(t, t), two)), "m");
        lb0(&b, "Speed up: "); pj_up(&b); ls(&b, MINUS); b.last = 0; lv(&b, pj_g); lv(&b, t); le(&b);
        cx vy = simp_less(pj_uy(), c_mul(pj_g, t));
        W("=\x06" "0; across still \x06" "1", vy, pj_ux());
        if(nums && isnum(t)) {
            double y = val(vy);
            out("Speed=", c_flt(hypot(ux, y)), "m/s");
            char s[80], n[40];
            fmt_acc(atan2(fabs(y), ux) * 180 / DM_PI, n, sizeof n);
            snprintf(s, sizeof s, "Direction: %s" DEG " %s the horizontal", n, y < 0 ? "below" : "above");
            line(s, false);
            answer_p(s);
        }
        next_part();
    }
    if(a[7][0] && !a[8][0]) {                           /* x given: when, and how high */
        bool ok = true;
        cx x0 = parse(a[7], 7, &ok);
        if(!ok) return false;
        cx t = simp(c_div(x0, pj_ux()));
        head("At that distance across");
        pj_landed(val(t), ux, uy, g, h);
        lb0(&b, ""); lcx(&b, shown(x0)); ls(&b, "="); pj_across(&b); ls(&b, TIMES "t"); le(&b);
        out("t=", t, "s");
        lb0(&b, "y="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
        out("y=", simp_less(c_mul(pj_uy(), t), mul_div(pj_g, c_mul(t, t), two)), "m");
        line("(y: above the start)", false);
        next_part();
    }
    if(a[8][0] && !a[7][0] && nums) {                   /* y given: when */
        double y;
        if(!value_of(a[8], &y, 8, "A number")) return false;
        double D = uy * uy - 2 * g * y;
        head("At that height");
        lb0(&b, ""); lcx(&b, shown(c_flt(y))); ls(&b, "="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
        if(D < 0) { line("No root: it never gets that high", false); answer_p("It never gets that high"); }
        else {
            double t1 = (uy - sqrt(D)) / g, t2 = (uy + sqrt(D)) / g;
            if(t1 > 1e-12) out("Going up: t=", c_flt(t1), "s");
            if(t2 > 1e-12) out("Coming down: t=", c_flt(t2), "s");
            if(t1 > 1e-12 && t2 > t1) out("Time above it=", c_flt(t2 - t1), "s");
        }
        next_part();
    }
    bool level = c_is(pj_h, 0);
    if(nums && uy * uy + 2 * g * h < 0) return fail("Math ERROR", "It never comes down that far", 5);
    /* time in the air, range */
    head("Lands: how long, how far");
    cx T;
    lb0(&b, ""); lcx(&b, shown(c_neg(pj_h))); ls(&b, "="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
    if(level) {
        if(nums && uy <= 0) return fail("Math ERROR", "It is not thrown up: no time in the air", 2);
        T = simp(mul_div(two, pj_uy(), pj_g));
        line("t is not 0, so divide by t:", false);
        lb0(&b, "t = \x01" "2"); b.last = 'd'; pj_up(&b); ls(&b, "\x02"); lcx(&b, shown(pj_g)); ls(&b, "\x03"); le(&b);
    }
    else {
        T = nums ? c_flt((uy + sqrt(uy * uy + 2 * g * h)) / g)
                 : simp(c_div(c_add(pj_uy(), c_pow(simp_add(c_mul(pj_uy(), pj_uy()), c_mul(two, c_mul(pj_g, pj_h))), c_rat(1, 2))), pj_g));
        line("(the root more than 0)", false);
    }
    out("t=", T, "s");
    cx R = simp_mul(pj_ux(), T);
    lb0(&b, "R="); pj_across(&b); ls(&b, TIMES "t"); le(&b);
    out("R=", R, "m");
    next_part();
    if(!nums || uy > 0) {
        head("Greatest height: going up v=0");
        lb0(&b, "0=("); pj_up(&b); ls(&b, ")" SQ MINUS "2"); b.last = 'd'; lv(&b, pj_g); ls(&b, "s"); le(&b);
        cx s = simp(mul_div(pj_uy(), pj_uy(), c_mul(two, pj_g)));
        if(!level) { W("s=\x06" "0 above the start", s); s = simp_add(s, pj_h); line("Add the start's height:", false); }
        out("H=", s, "m");
        next_part();
    }
    if(nums) {
        double vy = -sqrt(uy * uy + 2 * g * h), V = hypot(ux, vy);
        char s[90], n[40], m[40];
        head("Speed as it lands");
        nb(-vy, 5, n); nb(ux, 5, m);
        linef("Down: %s; across still %s", n, m);
        snprintf(s, sizeof s, "Speed=" ROOT "(%s" SQ "+%s" SQ ")", m, n); line(s, false);
        out("Landing speed=", c_flt(V), "m/s");
        fmt_acc(atan2(-vy, ux) * 180 / DM_PI, n, sizeof n);
        snprintf(s, sizeof s, "at %s" DEG " below the horizontal", n); line(s, false); answer_text(s);
        next_part();
        carry_num("t=", val(T));
        carry_num("V=", V);
    }
    return solved();
}
/* what Pearson asks for in words at the end of a projectile question: a limitation, a refinement, air resistance */
static void pj_model(void)
{
    line("If asked: the model", true);
    line("Its limits: it leaves out air resistance,", false);
    line("wind and spin; the ball is a particle, so", false);
    line("its size is left out; g is not exactly", false);
    line("9.8 and is taken as constant.", false);
    line("With air resistance: it slows the ball, so", false);
    line("it goes less high and less far; to go as", false);
    line("far, it must start faster.", false);
    line("That model still leaves out wind, spin,", false);
    line("the ball's size, and g changing.", false);
}
/* the greatest height for each angle found; the angles as answers */
static void pj_angles(double const *T, int n, double x0)
{
    char t[100], n1[40];
    double U = val(pj_U), g = val(pj_g), h = val(pj_h);
    for(int i = 0; i < n; i++) {
        fmt_acc(atan(T[i]) * 180 / DM_PI, n1, sizeof n1);
        snprintf(t, sizeof t, THETA "=%s" DEG, n1);
        line(t, false);
        answer_p(t);
    }
    next_part();
    if(!isfinite(U)) return;
    head("Greatest height: going up v=0");
    int hi = 0;
    for(int i = 1; i < n; i++) if(T[i] > T[hi]) hi = i;
    if(n > 1) line("The bigger angle goes higher:", false);
    double sn = T[hi] / sqrt(1 + T[hi] * T[hi]), H = U * U * sn * sn / (2 * g), xt = U * U * sn * sqrt(1 - sn * sn) / g;
    nb(sn, 5, n1);
    linef("sin " THETA "=%s", n1);
    lb b;
    lb0(&b, "0=("); lv(&b, pj_U); ls(&b, TIMES); ls(&b, n1); ls(&b, ")" SQ MINUS "2"); b.last = 'd'; lv(&b, pj_g); ls(&b, "s"); le(&b);
    if(h != 0) line("(and the start's height added)", false);
    out(n > 1 ? "Greatest possible H=" : "H=", c_flt(H + h), "m");
    if(isfinite(x0) && xt > x0 + 1e-9) line("(reached after the point, not before it)", false);
    next_part();
}
/* it passes (x0, y0), measured from the start: t from across, put into up, tan(theta) */
static bool pj_point(A, cx x0, cx y0, bool lands)
{
    lb b;
    cx two = c_int(2);
    head(lands ? "Where it lands" : "Through the point given");
    lb0(&b, "Across: "); lcx(&b, shown(x0)); ls(&b, "="); pj_across(&b); ls(&b, TIMES "t"); le(&b);
    cx T0 = simp(c_div(x0, pj_ux()));
    if(cas_error) return fail("Math ERROR", NULL, 7);
    lb0(&b, "t = "); lcx(&b, shown(T0)); le(&b);
    lanswer(&b, "");
    part_head("Up, with that t");
    lb0(&b, "Up: "); lcx(&b, shown(y0)); ls(&b, "="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
    if(pj_th.known && pj_uk) {                          /* nothing to find: is it on the path? */
        cx y = simp_less(c_mul(pj_uy(), T0), mul_div(pj_g, c_mul(T0, T0), two));
        out("There y=", y, "m");
        double d = val(y) - val(y0), near = 1 + fabs(val(y0));      /* (0.015 m below is not through it) */
        if(isfinite(d)) {
            char const *w = fabs(d) < 1e-6 * near ? "So it passes through the point" : fabs(d) < 0.005 * near ? d > 0 ? "So it passes just above the point" : "So it passes just below the point" : d > 0 ? "So it passes above the point" : "So it passes below the point";
            line(w, false);
            answer_text(w);
        }
        next_part();
        return pj_all(a, false);
    }
    cx Tn = slot(6, pj_th.tn);
    cx q = simp(mul_div(pj_g, c_mul(x0, x0), c_mul(two, c_mul(pj_U, pj_U))));       /* g x^2 / 2U^2 */
    if(!pj_th.known) {
        lb0(&b, ""); lcx(&b, shown(y0)); ls(&b, "="); lcx(&b, shown(x0)); ls(&b, " tan " THETA MINUS); pj_half_g(&b); ls(&b, "("); lcx(&b, shown(T0)); ls(&b, ")" SQ); le(&b);
        line("1" DIV "cos" SQ THETA "=1+tan" SQ THETA ":", false);
        lb0(&b, ""); lcx(&b, shown(y0)); ls(&b, "="); lcx(&b, shown(x0)); ls(&b, " tan " THETA MINUS); if(!c_is(q, 1)) lcx(&b, shown(q)); ls(&b, "(1+tan" SQ THETA ")"); le(&b);
        /* q tan^2 - x tan + (q + y) = 0, in whole numbers where it can be */
        cx co[3] = { q, simp_neg(x0), simp_add(q, y0) };
        int64_t p[3], d[3];
        if(c_rational(co[0], &p[0], &d[0]) && c_rational(co[1], &p[1], &d[1]) && c_rational(co[2], &p[2], &d[2])) {
            int64_t L = 1, G = 0;
            #define GCD(u, v) ({ int64_t u_ = llabs(u), v_ = llabs(v); while(v_) { int64_t w_ = u_ % v_; u_ = v_; v_ = w_; } u_; })
            for(int i = 0; i < 3; i++) L = L / GCD(L, d[i]) * d[i];
            for(int i = 0; i < 3; i++) G = GCD(G, p[i] * (L / d[i]));
            if(G && L < 100000) for(int i = 0; i < 3; i++) co[i] = c_int(p[i] * (L / d[i]) / G);
        }
        lb0(&b, "");
        if(!c_is(co[0], 1)) lcx(&b, shown(co[0]));
        ls(&b, "tan" SQ THETA);
        ls(&b, MINUS);
        cx m = simp_neg(co[1]);
        if(!c_is(m, 1)) lcx(&b, shown(m));
        ls(&b, " tan " THETA);
        double c2 = val(co[2]);
        if(!c_is(co[2], 0)) { ls(&b, isfinite(c2) && c2 < 0 ? MINUS : "+"); lcx(&b, shown(isfinite(c2) && c2 < 0 ? c_neg(co[2]) : co[2])); }
        ls(&b, "=0");
        le(&b);
        lanswer(&b, "");
        next_part();
        (void)Tn;
        double A2 = val(co[0]), B2 = val(co[1]);
        if(!isfinite(A2) || !isfinite(B2) || !isfinite(c2)) {
            line("(With U or " THETA " given too, this finds", false);
            line("the other)", false);
            return !cas_error;
        }
        double D = B2 * B2 - 4 * A2 * c2;
        head("Solve for tan " THETA);
        if(D < -1e-9) { line("No real root: it can't reach that point", false); answer_p("It can't reach that point"); return true; }
        if(D < 0) D = 0;
        double r[2] = { (-B2 - sqrt(D)) / (2 * A2), (-B2 + sqrt(D)) / (2 * A2) };
        int n = 0;
        char s[90], n1[40], n2[40];
        double keep[2];
        for(int i = 0; i < (D > 0 ? 2 : 1); i++) if(r[i] > 0) keep[n++] = r[i];
        if(!n) { line("No angle above the horizontal", false); answer_p("No angle above the horizontal"); return true; }
        nb(keep[0], 6, n1);
        if(n > 1) { nb(keep[1], 6, n2); snprintf(s, sizeof s, "tan " THETA "=%s or %s", n1, n2); } else snprintf(s, sizeof s, "tan " THETA "=%s", n1);
        line(s, false);
        answer_p(s);
        pj_angles(keep, n, lands ? NAN : val(x0));
        return !cas_error;
    }
    /* U from the angle */
    cx rise = simp_less(c_mul(x0, pj_th.t), y0);
    lb0(&b, ""); lcx(&b, shown(y0)); ls(&b, "="); lcx(&b, shown(simp_mul(x0, pj_th.t))); ls(&b, MINUS "\x01"); lcx(&b, shown(simp(mul_div(pj_g, c_mul(x0, x0), c_mul(two, c_mul(pj_th.k, pj_th.k)))))); ls(&b, "\x02U" SQ "\x03"); le(&b);
    if(isnum(rise) && val(rise) <= 0) return fail("Math ERROR", "At that angle no speed reaches it", 8);
    cx U2 = simp(mul_div(pj_g, c_mul(x0, x0), c_mul(two, c_mul(rise, c_mul(pj_th.k, pj_th.k)))));
    if(!solved()) return false;
    W("U" SQ "=\x06" "0", U2);
    pj_U = simp(c_pow(U2, c_rat(1, 2)));
    out("U=", pj_U, "m/s");
    pj_uk = true;
    next_part();
    return isnum(pj_U) ? pj_all(a, true) : true;
}
static bool pj_solve(A)
{
    lb b;
    bool ok = true;
    cx two = c_int(2), R = a[11][0] ? parse(a[11], 11, &ok) : 0, H = a[12][0] ? parse(a[12], 12, &ok) : 0, tf = a[9][0] ? parse(a[9], 9, &ok) : 0;
    cx x0 = a[7][0] ? parse(a[7], 7, &ok) : 0, y0 = a[8][0] ? parse(a[8], 8, &ok) : 0;
    if(!ok) return false;
    if(R && isnum(R) && !(val(R) > 0)) return fail("Range ERROR", "R: more than 0", 11);
    if(tf && isnum(tf) && !(val(tf) > 0)) return fail("Range ERROR", "Air time: more than 0", 9);
    if(x0 && isnum(x0) && !(val(x0) > 0)) return fail("Range ERROR", "x: more than 0", 7);
    bool both = pj_uk && pj_th.known;
    if(both) {
        if(R || H || tf) return fail("Too Many Values", "With U and " THETA " leave the air time,\nR and H empty: they are found", R ? 11 : H ? 12 : 9);
        return x0 && y0 ? pj_point(a, x0, y0, false) : pj_all(a, false);
    }
    if(x0 && y0) {
        if(R || H || tf) return fail("Too Many Values", "With the point leave the air time,\nR and H empty", R ? 11 : H ? 12 : 9);
        return pj_point(a, x0, y0, false);
    }
    bool level = c_is(pj_h, 0);
    NOT_USED(7); NOT_USED(8);                           /* (one of the two alone: only pj_all() has a use for it) */
    if(tf && R) {
        NOT_USED(12);                                       /* both parts of the velocity */
        cx ux = simp(c_div(R, tf)), uy = simp(c_div(c_sub(mul_div(pj_g, c_mul(tf, tf), two), pj_h), tf));
        head("Across, and up, from the air time");
        W("\x06" "0 = U cos " THETA TIMES "\x06" "1", R, tf);
        W("U cos " THETA "=\x06" "0", ux);
        W("\x06" "0 = U sin " THETA TIMES "\x06" "1" MINUS HALF TIMES "\x06" "2" TIMES "\x06" "1" SQ, c_neg(pj_h), tf, pj_g);
        W("U sin " THETA "=\x06" "0", uy);
        W("U=" ROOT "(\x06" "0" SQ "+\x06" "1" SQ ")", ux, uy);
        out("U=", simp(c_pow(mul_add(ux, ux, c_mul(uy, uy)), c_rat(1, 2))), "m/s");
        W("tan " THETA "=\x06" "0", simp(c_div(uy, ux)));
        if(isnum(uy) && isnum(ux)) out(THETA "=", c_flt(atan2(val(uy), val(ux)) * 180 / DM_PI), DEG);
        return solved();
    }
    if(R && level) {
        /* U^2 sin cos = gR/2 */
        head("Where it lands: y=0");
        lb0(&b, "Across: "); lcx(&b, shown(R)); ls(&b, "="); pj_across(&b); ls(&b, TIMES "t"); le(&b);
        lb0(&b, "Up: 0="); pj_up(&b); ls(&b, TIMES "t" MINUS); pj_half_g(&b); ls(&b, TIMES "t" SQ); le(&b);
        lb0(&b, "t is not 0: t = \x01" "2"); b.last = 'd'; pj_up(&b); ls(&b, "\x02"); lcx(&b, shown(pj_g)); ls(&b, "\x03"); le(&b);
        lb0(&b, ""); lcx(&b, shown(R)); ls(&b, "="); pj_across(&b); ls(&b, TIMES "\x01" "2"); b.last = 'd'; pj_up(&b); ls(&b, "\x02"); lcx(&b, shown(pj_g)); ls(&b, "\x03"); le(&b);
        cx K = simp(mul_div(pj_g, R, two));
        lb0(&b, "U" SQ " sin " THETA " cos " THETA "="); lcx(&b, shown(K)); le(&b);
        lanswer(&b, "");
        next_part();
        if(H) {
            cx M = simp_mul(two, c_mul(pj_g, H));
            head("With the greatest height: v=0");
            lb0(&b, "0=(U sin " THETA ")" SQ MINUS "2"); b.last = 'd'; lv(&b, pj_g); lv(&b, H); le(&b);
            W("U" SQ " sin" SQ THETA "=\x06" "0", M);
            cx T = simp(c_div(M, K));
            line("Divide this by the one before:", false);
            W("tan " THETA "=\x01\x06" "0\x02\x06" "1\x03 = \x06" "2", M, K, T);
            cx s2 = simp(mul_div(T, T, c_add(c_int(1), c_mul(T, T))));
            W("sin" SQ THETA "=\x01" "tan" SQ THETA "\x02" "1+tan" SQ THETA "\x03 = \x06" "0", s2);
            cx U2 = simp(c_div(M, s2));
            W("U" SQ "=\x06" "0" DIV "\x06" "1", M, s2);
            out_("U" SQ "=", U2, "", true);
            out("U=", simp(c_pow(U2, c_rat(1, 2))), "m/s");
            if(isnum(T)) out(THETA "=", c_flt(atan(val(T)) * 180 / DM_PI), DEG);
            next_part();
            return solved();
        }
        if(pj_th.known) {
            head("The speed U");
            cx U2 = simp(c_div(K, c_mul(pj_th.s, pj_th.k)));
            if(cas_error) return fail("Math ERROR", "It is not thrown up: no range", 2);
            W("U" SQ "=\x06" "0", U2);
            pj_U = simp(c_pow(U2, c_rat(1, 2)));
            pj_uk = true;
            out("U=", pj_U, "m/s");
            next_part();
            return isnum(pj_U) ? pj_all(a, true) : true;
        }
        if(a[0][0] && isnum(pj_U) && isnum(K)) {
            double s = 2 * val(K) / (val(pj_U) * val(pj_U));
            head("The angle");
            line("2 sin " THETA " cos " THETA "=sin 2" THETA ":", false);
            W("sin 2" THETA "=\x06" "0", c_flt(s));
            if(s > 1 + 1e-12) { line("More than 1: it can't go that far", false); answer_p("It can't go that far"); return true; }
            double d = asin(s > 1 ? 1 : s) * 90 / DM_PI, T[2] = { tan(d * DM_PI / 180), tan((90 - d) * DM_PI / 180) };
            pj_angles(T, fabs(d - 45) < 1e-6 ? 1 : 2, NAN);
            return !cas_error;
        }
        line("(With U, " THETA " or the greatest height", false);
        line("given too, the rest is found)", false);
        return !cas_error;
    }
    if(R && !H) return pj_point(a, R, simp_neg(pj_h), true);
    if(H && !R && !tf && (pj_th.known || a[0][0])) {
        cx s = simp_less(H, pj_h), M = simp_mul(two, c_mul(pj_g, s));
        if(isnum(s) && !(val(s) > 0)) return fail("Range ERROR", "H: more than the start's height", 12);
        head("Greatest height: going up v=0");
        lb0(&b, "0=("); pj_up(&b); ls(&b, ")" SQ MINUS "2"); b.last = 'd'; lv(&b, pj_g); lv(&b, s); le(&b);
        if(pj_th.known) {
            if(c_is(pj_th.s, 0)) return fail("Math ERROR", "It is not thrown up", 2);
            cx U2 = simp(c_div(M, c_mul(pj_th.s, pj_th.s)));
            W("U" SQ "=\x06" "0", U2);
            pj_U = simp(c_pow(U2, c_rat(1, 2)));
            pj_uk = true;
            out("U=", pj_U, "m/s");
            next_part();
            return isnum(pj_U) ? pj_all(a, true) : true;
        }
        cx s2 = simp(c_div(M, c_mul(pj_U, pj_U)));
        W("sin" SQ THETA "=\x06" "0", s2);
        if(isnum(s2)) {
            if(val(s2) > 1 + 1e-12) { line("More than 1: it can't go that high", false); answer_p("It can't go that high"); return true; }
            out(THETA "=", c_flt(asin(sqrt(fmin(1, val(s2)))) * 180 / DM_PI), DEG);
        }
        return !cas_error;
    }
    if(tf && !H && (pj_th.known || a[0][0])) {
        cx uy = simp(c_div(c_sub(mul_div(pj_g, c_mul(tf, tf), two), pj_h), tf));
        head("Up, over the air time");
        lb0(&b, ""); lcx(&b, shown(c_neg(pj_h))); ls(&b, "="); pj_up(&b); lv(&b, tf); ls(&b, MINUS); pj_half_g(&b); ls(&b, TIMES); b.last = 0; lv(&b, tf); ls(&b, SQ); le(&b);
        W("U sin " THETA "=\x06" "0", uy);
        if(pj_th.known) {
            if(c_is(pj_th.s, 0)) return fail("Math ERROR", "It is not thrown up", 2);
            pj_U = simp(c_div(uy, pj_th.s));
            pj_uk = true;
            if(isnum(pj_U) && val(pj_U) <= 0) return fail("Math ERROR", "No such speed: check the values", 9);
            out("U=", pj_U, "m/s");
            next_part();
            return isnum(pj_U) ? pj_all(a, true) : true;
        }
        double s = val(simp(c_div(uy, pj_U)));
        if(isfinite(s)) {
            if(fabs(s) > 1) return fail("Math ERROR", "No such angle: check the values", 9);
            out(THETA "=", c_flt(asin(s) * 180 / DM_PI), DEG);
        }
        return !cas_error;
    }
    if(R || H || tf) {
        if(letters(pj_U, -1, NULL) && a[0][0]) return fail("Math ERROR", "Can't do these with letters", 0);
        return fail("Missing Value", "Give U or " THETA ", or two of the air\ntime, R and H", R ? 11 : H ? 12 : 9);
    }
    /* U and the angle as letters: the results in them */
    return pj_all(a, false);
}
static bool em_proj(A, uint8_t const *ch)
{
    if(!cas_ready() || !trig_of(a, ch[1], 2, THETA, &pj_th)) return false;
    bool ok = true;
    pj_h = a[5][0] ? parse(a[5], 5, &ok) : c_int(0);
    pj_g = a[6][0] ? parse(a[6], 6, &ok) : c_rat(49, 5);
    if(!ok) return false;
    if(isnum(pj_g) && !(val(pj_g) > 0)) return fail("Range ERROR", "g: more than 0", 6);
    pj_col = a[3][0] || a[4][0];
    pj_uk = pj_col || a[0][0];
    if(a[13][0]) {                                      /* the landing speed given: U from it (energy) */
        double V, U2;
        if(a[0][0] || pj_col) return fail("Too Many Values", "With U, leave the landing speed\nempty: it is found", 13);
        if(!value_of(a[13], &V, 13, "A number") || !isnum(pj_h) || !isnum(pj_g)) return fail("Math ERROR", "Numbers only with a landing speed", 13);
        U2 = V * V - 2 * val(pj_g) * val(pj_h);
        if(!(U2 > 0)) return fail("Math ERROR", "It would land faster than that", 13);
        head("U from the landing speed");
        W("V" SQ "=U" SQ "+2" TIMES "\x06" "0" TIMES "\x06" "1", pj_g, pj_h);
        pj_U = c_flt(sqrt(U2));
        out("U=", pj_U, "m/s");
        next_part();
        pj_uk = true;
        if(!pj_th.known) return fail("Missing Value", "Give its angle too", 2);
        if(!pj_all(a, true)) return false;
        pj_model();
        return true;
    }
    if(pj_col) {
        if(a[0][0] || a[2][0]) return fail("Too Many Values", "U and " THETA ", or Across and Up:\nnot both", a[0][0] ? 0 : 2);
        cx ux = a[3][0] ? parse(a[3], 3, &ok) : c_int(0), uy = a[4][0] ? parse(a[4], 4, &ok) : c_int(0);
        if(!ok) return false;
        pj_U = c_int(1);                                /* (ux and uy are U cos and U sin with U = 1) */
        pj_th.known = true;
        pj_th.k = ux;
        pj_th.s = uy;
        if(c_is(ux, 0)) {
            if(a[7][0] || a[11][0]) return fail("Math ERROR", "It goes straight up: no distance across", 3);
            return fail("Math ERROR", "Straight up: use Constant Acceleration", 3);
        }
        pj_th.t = simp(c_div(uy, ux));
    }
    else {
        pj_U = a[0][0] ? parse(a[0], 0, &ok) : slot(7, "U");
        if(!ok) return false;
        pj_U = cas_subst(pj_U, L_U, slot(7, "U"));      /* (the letter typed: shown as the question has it) */
        if(isnum(pj_U) && !(val(pj_U) > 0)) return fail("Range ERROR", "U: more than 0", 0);
    }
    if(!pj_solve(a)) return false;
    if(!solved()) return false;
    pj_model();
    return true;
}

//--- A rod or ladder on rough ground ----------------------------------------------------------------

/* fields: 0 Held by: 1 Given: 2 its value 3 length 4 peg from A 5 weight 6 its place from A 7 load 8 load from A 9 mu
   10 Accuracy. Exact, in the rod's weight Mg unless that is given; lengths as typed (2a) */
static bool ld_mg;
static void ld_force(lb *b, cx v)                       /* 2Mg, 6/5 Mg, 40 */
{
    if(!ld_mg) { lv(b, v); return; }
    int64_t p, q;                                       /* 57/25 Mg, as the papers print it, not 2.28Mg */
    if(c_rational(v, &p, &q) && q != 1 && q <= 999 && llabs(p) < 100000) { if(b->last) ls(b, TIMES); lcx(b, v); }
    else if(!c_is(v, 1)) lv(b, v);
    else if(b->last) ls(b, TIMES);
    ls(b, "Mg");
    b->last = 'l';
}
static void ld_len(lb *b, char const *typed, cx v)      /* a length, as typed: 1.5a */
{
    ls(b, TIMES);
    char t[24];
    int n = 0;
    for(; typed && *typed && n < 22; typed++) {
        if(!((*typed >= 'A' && *typed <= 'Z') || (*typed >= '0' && *typed <= '9') || *typed == '.')) { n = 0; break; }
        t[n++] = *typed >= 'A' ? (char)(*typed + 32) : *typed;
    }
    t[n] = 0;
    b->last = 0;
    if(n) ls(b, t); else lv(b, v);
    b->last = 'l';
}
static void ld_out(char const *name, cx v)
{
    if(!ld_mg) { out(name, v, "N"); return; }
    lb b;
    lb0(&b, name);
    ld_force(&b, v);
    le(&b);
    lb0(&b, "");
    double d = val(v);
    if(isfinite(d) && c_has_float(v)) { char n[40]; fmt_acc(d, n, sizeof n); ls(&b, n); ls(&b, "Mg"); }
    else ld_force(&b, v);
    lanswer(&b, name);
}
static bool em_ladder(A, uint8_t const *ch)
{
    bool ok = true, wall = !ch[0];
    trig_t th;
    if(!cas_ready() || !trig_of(a, ch[1], 2, THETA, &th)) return false;
    if(th.known && th.deg < 1e-7) return fail("Range ERROR", THETA ": between 0" DEG " and 90" DEG, 2);
    cx two = c_int(2), L = parse(a[3], 3, &ok), c = a[4][0] && !wall ? parse(a[4], 4, &ok) : L;
    cx W0 = a[5][0] ? parse(a[5], 5, &ok) : c_int(1), G0 = a[6][0] ? parse(a[6], 6, &ok) : c_div(L, two);
    cx w = a[7][0] ? parse(a[7], 7, &ok) : c_int(0), d = a[8][0] ? parse(a[8], 8, &ok) : 0, mu = a[9][0] ? parse(a[9], 9, &ok) : 0;
    if(!ok) return false;
    ld_mg = !a[5][0];
    if(!ld_mg) { cx g = c_rat(49, 5); W0 = simp(cas_subst(W0, L_G, g)); w = simp(cas_subst(w, L_G, g)); }      /* (20g) */
    if(ld_mg) {                                         /* 2, 2M and 2Mg are the same load */
        w = simp(cas_subst(cas_subst(w, L_M, c_int(1)), L_G, c_int(1)));
        if(letters(w, -1, NULL)) return fail("Math ERROR", "Load: a number of M, e.g. 2 for 2M", 7);
    }
    double Lv = val1(L), cv = val1(c), dv = d ? val1(d) : 0, gv = val1(G0);
    if(!(Lv > 0)) return fail("Range ERROR", "Length: more than 0", 3);
    for(int i = 5; i <= 7; i += 2) if(val1(i == 5 ? W0 : w) < 0) return fail("Range ERROR", "0 or more", i);
    if(!(cv > 0 && cv <= Lv + 1e-9)) return fail("Range ERROR", "From A: on the rod (lengths all in\nthe same letter)", 4);
    if(!(dv >= 0 && dv <= Lv + 1e-9)) return fail("Range ERROR", "From A: on the rod (lengths all in\nthe same letter)", 8);
    if(!(gv > 0 && gv < Lv)) return fail("Range ERROR", "From A: on the rod", 6);
    if(mu && isnum(mu) && !(val(mu) > 0)) return fail("Range ERROR", MU ": more than 0", 9);
    bool load = a[7][0] && !c_is(w, 0), climb = load && !d;
    if(climb && (!mu || !th.known || !wall)) return fail("Missing Value", mu ? "Load from A: where the load is" : "Load from A: where the load is\n(or " MU ", to find how far up)", 8);
    char const *P = wall ? "S" : "T", *up = "Up: R", *held = wall ? "S: the wall's push on the rod" : "T: the string's pull, or the peg's push";
    char t[100];
    lb b;
    cx tot = simp_add(W0, w);
    if(climb) {
        /* a person as far up as mu lets them: F = mu R = S, then moments */
        cx R = tot, F = simp_mul(mu, R), D = slot(8, "d");
        head("Vertically and across, F=" MU "R");
        lb0(&b, "Up: R="); ld_force(&b, W0); ls(&b, "+"); ld_force(&b, w); le(&b);
        ld_out("R=", R);
        lb0(&b, "Across: S=F=" MU "R="); lv(&b, mu); ls(&b, TIMES); b.last = 0; ld_force(&b, R); le(&b);
        ld_out("S=", F);
        part_head("Moments about A (the foot)");
        trig_line(&th, ch[1]);
        lb0(&b, "S"); ld_len(&b, a[3], L); ltrig(&b, "sin " THETA); ls(&b, "="); ld_force(&b, W0); ld_len(&b, a[6], simp(G0)); ltrig(&b, "cos " THETA);
        ls(&b, "+"); ld_force(&b, w); ls(&b, TIMES "d"); b.last = 'l'; ltrig(&b, "cos " THETA); le(&b);
        cx dd = linear_root(mul_sub(F, c_mul(L, th.t), mul_add(W0, G0, c_mul(w, D))), S_F0 + 8);
        if(!dd || cas_error) return fail("Math ERROR", NULL, -1);
        if(val1(dd) < 0) { line("d is negative: it slips with no load", false); answer_p("It slips even with no load"); return true; }
        out_("d=", dd, "from A", true);
        if(val1(dd) >= Lv) { line("More than the length: safe to the top", false); answer_text("(more than the length: safe to the top)"); }
        return !cas_error;
    }
    cx mom = simp_add(c_mul(W0, G0), load ? c_mul(w, d) : c_int(0)), cf = simp(c_div(mom, c));   /* T = cf cos, S = cf cot */
    if(cas_error || letters(cf, -1, NULL)) return ld_mg && !cas_error ? fail("Math ERROR", "Lengths: all in the same letter", 3) : fail("Math ERROR", "The rod's weight: a number, or empty\nfor Mg", 5);
    if(mu && !th.known) {
        if(!wall) return fail("Missing Value", "Its angle: needed with a string or peg", 2);
        /* limiting: the least angle */
        th.t = simp(c_div(cf, c_mul(mu, tot)));
    }
    if(!load) NOT_USED(8);
    head("Moments about A (the foot)");
    trig_line(&th, ch[1]);
    line(held, false);
    lb0(&b, P); ld_len(&b, wall || !a[4][0] ? a[3] : a[4], c); if(wall) ltrig(&b, "sin " THETA);
    ls(&b, "="); ld_force(&b, W0); ld_len(&b, a[6], simp(G0)); ltrig(&b, "cos " THETA);
    if(load) { ls(&b, "+"); ld_force(&b, w); ld_len(&b, a[8], d); ltrig(&b, "cos " THETA); }
    le(&b);
    if(wall) {
        lb0(&b, "S=");
        ld_force(&b, cf);
        ltrig(&b, "cot " THETA);
        le(&b);
        if(!th.known) lanswer(&b, "");
    }
    else { lb0(&b, "T="); ld_force(&b, cf); ltrig(&b, "cos " THETA); le(&b); if(!th.known) lanswer(&b, ""); }
    cx T = 0, R = 0, F = 0;
    if(th.known) {
        T = simp(wall ? c_div(cf, th.t) : c_mul(cf, th.k));
        lb0(&b, P); ls(&b, "="); ld_force(&b, cf); if(!b.over) { ls(&b, TIMES); b.last = 0; }
        if(wall) { lv(&b, simp(c_div(c_int(1), th.t))); } else lcos(&b, &th, true);
        le(&b);
        snprintf(t, sizeof t, "%s=", P);
        ld_out(t, T);
    }
    part_head("Vertically: up = down");
    lb0(&b, up); if(!wall) ls(&b, "+T cos " THETA);
    ls(&b, "="); ld_force(&b, W0); if(load) { ls(&b, "+"); b.last = 0; ld_force(&b, w); }
    le(&b);
    if(th.known || wall) {
        R = simp_less(tot, wall ? c_int(0) : c_mul(T, th.k));
        if(!wall) { lb0(&b, "R="); ld_force(&b, tot); ls(&b, MINUS); b.last = 0; ld_force(&b, T); ls(&b, TIMES); b.last = 0; lcos(&b, &th, true); le(&b); }
        ld_out("R=", R);
    }
    else { lb0(&b, "R="); ld_force(&b, tot); ls(&b, MINUS); b.last = 0; ld_force(&b, cf); ls(&b, " cos" SQ THETA); le(&b); lanswer(&b, ""); }
    next_part();
    if(R && val1(R) <= 1e-12) { line("R is not more than 0: it lifts off", false); answer_p("R" LE "0: it lifts off the ground"); return !cas_error; }
    head("Across: the friction F");
    lb0(&b, wall ? "Across: F=S" : "Across: F=T sin " THETA); le(&b);
    if(th.known) {
        F = wall ? T : simp_mul(T, th.s);
        if(!wall) { lb0(&b, "F="); ld_force(&b, T); ls(&b, TIMES); b.last = 0; lsin(&b, &th, true); le(&b); }
        ld_out("F=", F);
    }
    else { lb0(&b, "F="); ld_force(&b, cf); ls(&b, wall ? " cot " THETA : " cos " THETA " sin " THETA); le(&b); lanswer(&b, ""); }
    line("Which way, and why:", false);
    if(wall) {
        line("The wall pushes the rod away. Friction", false);
        line("is the only other force across, so it", false);
        line("balances S: it acts towards the wall.", false);
        answer_text("F: towards the wall");
    }
    else {
        line("T's part across acts one way (the way T", false);
        line("leans). Friction is the only other force", false);
        line("across, so it acts the opposite way.", false);
        answer_text("F: against T across");
    }
    next_part();
    if(th.known) {
        cx m = simp(c_div(F, R));
        if(board()->edx) {                              /* at rest first: a "show that mu >= ..." gets no mark from F=mu R */
            head("At rest: F" LE MU "R");
            lb0(&b, ""); ld_force(&b, F); ls(&b, LE MU TIMES); b.last = 0; ld_force(&b, R); le(&b);
            out_(MU GE, m, "", true);
            line("About to slip (limiting): F=" MU "R, so", false);
        }
        else {
            head("Limiting equilibrium: F=" MU "R");
            lb0(&b, ""); ld_force(&b, F); ls(&b, "=" MU TIMES); b.last = 0; ld_force(&b, R); le(&b);
        }
        out_(MU "=", m, "", true);
        if(!board()->edx) line("(only at rest, not limiting: " MU GE " this)", false);
        if(mu && isnum(mu) && isnum(m)) {
            char const *s = val(mu) >= val(m) - 1e-9 ? "The " MU " given is enough: it rests" : "The " MU " given is too small: it slips";
            line(s, false);
            answer_text(s);
        }
        part_head("Resultant force at A");
        lb0(&b, ROOT "(R" SQ "+F" SQ ")"); le(&b);
        lb0(&b, "="); ls(&b, ROOT "(("); ld_force(&b, R); ls(&b, ")" SQ "+("); b.last = 0; ld_force(&b, F); ls(&b, ")" SQ ")"); le(&b);
        ld_out("Resultant=", simp(c_pow(mul_add(R, R, c_mul(F, F)), c_rat(1, 2))));
        next_part();
    }
    else if(wall) {
        cx k = simp(c_div(cf, tot));
        if(board()->edx) {
            head("At rest: F" LE MU "R");
            lb0(&b, ""); ld_force(&b, cf); ls(&b, " cot " THETA LE MU TIMES); b.last = 0; ld_force(&b, tot); le(&b);
            if(!mu) { lb0(&b, MU GE); lcx(&b, shown(k)); ls(&b, " cot " THETA); le(&b); lanswer(&b, ""); }
            line(mu ? "The least angle, about to slip: F=" MU "R" : "About to slip (limiting): F=" MU "R, so", false);
        }
        else {
            head("Limiting equilibrium: F=" MU "R");
            lb0(&b, ""); ld_force(&b, cf); ls(&b, " cot " THETA "=" MU TIMES); b.last = 0; ld_force(&b, tot); le(&b);
        }
        if(mu) {
            W("tan " THETA "=\x06" "0", th.t);
            if(isnum(th.t)) out(THETA "=", c_flt(atan(val(th.t)) * 180 / DM_PI), DEG);
        }
        else { lb0(&b, MU "="); lcx(&b, shown(k)); ls(&b, " cot " THETA); le(&b); lanswer(&b, ""); }
        next_part();
    }
    line("If asked: the model changed", true);
    linef("Centre of mass nearer B: the weight's");
    linef("moment about A is larger, so %s is larger.", P);
    snprintf(t, sizeof t, "Nearer A: a smaller moment, a smaller %s.", P); line(t, false);
    line("Uniform: its weight acts at the middle.", false);
    line("Rod: it doesn't bend, no thickness.", false);
    return solved();
}

//--- Variable acceleration ----------------------------------------------------------------------------

/* fields: 0 Given: 1 s, v or a 2 j part 3 start t 4 start v 5 j 6 start s 7 j 8 at t 9 Find when: 10 is: 11 p 12 q 13 Accuracy */
enum { VC_I, VC_J, VC_PAR, VC_DIR, VC_PERP, VC_BEAR };
static char const *const va_nm[3] = { "s", "v", "a" };
static char const *const va_un[3] = { "m", "m/s", MS2 };
/* the constant of integration not found yet: c, or c1 and c2 for the i and j parts */
static cx va_c(bool two, int c) { return slot(9 + c, !two ? "c" : c ? "c" S2 : "c" S1); }
static bool va_open(cx const *q, bool two) { return !c_free_of(q[0], S_F0 + 9) || (two && !c_free_of(q[1], S_F0 + 10)); }
static void va_line(int k, cx const *q, bool two, char const *before)    /* "v=...": a Working line */
{
    lb b;
    lb0(&b, before);
    ls(&b, va_nm[k]);
    ls(&b, "=");
    if(two) lijk(&b, q, 2); else lcx(&b, shown(q[0]));
    le(&b);
}
static void va_answer(int k, cx const *q, bool two)
{
    char l[8];
    snprintf(l, sizeof l, "%s=", va_nm[k]);
    if(two) { lb b; lb0(&b, ""); lijk(&b, q, 2); lanswer(&b, l); }
    else val_p(l, q[0]);
}
/* s, v, a at time t1 */
static void va_at(cx q[3][2], bool two, cx t1)
{
    bool no_s = false;
    for(int k = 0; k < 3; k++) {
        if(!q[k][0] || va_open(q[k], two)) { no_s = true; continue; }
        cx v[2] = { simp(cas_subst(q[k][0], L_T, t1)), two ? simp(cas_subst(q[k][1], L_T, t1)) : 0 };
        if(cas_error) { cas_error = 0; line("(no value at that time)", false); continue; }
        double x = val(v[0]), y = two ? val(v[1]) : 0;
        if(two) {
            va_line(k, v, true, "");
            lb b;
            lb0(&b, "");
            lijk(&b, v, 2);
            ls(&b, " "); ls(&b, va_un[k]);
            char l[8];
            snprintf(l, sizeof l, "%s=", va_nm[k]);
            lanswer(&b, l);
            if(isfinite(x) && isfinite(y)) {
                char const *n = k == 0 ? "Distance from O=" : k == 1 ? "Speed=" : "|a|=";
                lsize(&b, n, v, 2);
                out(n, c_flt(hypot(x, y)), va_un[k]);
            }
        }
        else { char l[8]; snprintf(l, sizeof l, "%s=", va_nm[k]); out(l, v[0], va_un[k]); }
    }
    if(no_s) line("(s or v with +c: fill in its start values)", false);
}
static bool em_varacc(A, uint8_t const *ch)
{
    int g = ch[0] < 3 ? ch[0] : 0;
    bool two = a[2][0] != 0, ok = true;
    if(!cas_ready()) return false;
    cx f[2] = { parse(a[1], 1, &ok), two ? parse(a[2], 2, &ok) : 0 }, T0 = a[3][0] ? parse(a[3], 3, &ok) : c_int(0);
    if(!ok) return false;
    for(int c = 0; c < 2; c++) if(f[c] && !c_free_of(f[c], S_X) && c_free_of(f[c], L_T)) f[c] = cas_subst(f[c], S_X, c_sym(L_T));   /* (t typed as x) */
    cx q[3][2] = { { 0 } };
    for(int c = 0; c < 2; c++) q[g][c] = f[c];
    for(int k = g; k < 2; k++) {
        head(k == 0 ? "v=ds/dt: differentiate" : "a=dv/dt: differentiate");
        for(int c = 0; c < (two ? 2 : 1); c++) {
            q[k + 1][c] = simp(cas_diff(q[k][c], L_T));
            if(cas_error) return fail("Math ERROR", NULL, 1);
        }
        cas_work_reset();
        va_line(k + 1, q[k + 1], two, "");
        va_answer(k + 1, q[k + 1], two);
        next_part();
    }
    for(int k = g; k > 0; k--) {
        int si = k == 2 ? 4 : 6;
        head(k == 2 ? "v=" "\xe6\xbb" "a dt: integrate" : "s=" "\xe6\xbb" "v dt: integrate");
        bool have = a[si][0] || (two && a[si + 1][0]);
        if(have && !a[si][0]) return fail("Missing Value", "Fill in its i part too", si);
        if(have && two && !a[si + 1][0]) return fail("Missing Value", "Fill in its j part too\n(a letter if not given)", si + 1);
        for(int c = 0; c < (two ? 2 : 1); c++) {
            cx I = cas_integrate(q[k][c], L_T);
            cas_work_reset();                           /* (not its own "Take out 6" lines) */
            if(!I || cas_error) return fail("Math ERROR", "No exact integral found", 1);
            cx C0 = va_c(two, c);
            char const *ij = c ? "j: " : two ? "i: " : "";
            char t[80];
            if(have) {
                cx v0 = parse(a[si + c], si + c, &ok);
                if(!ok) return false;
                C0 = simp_less(v0, cas_subst(I, L_T, T0));
                bool l0 = letters(v0, -1, NULL) != 0;    /* (its own letter c: not "c=c") */
                snprintf(t, sizeof t, l0 ? "%sit is \x06" "1 at t=\x06" "2" : "%s\x06" "0+c=\x06" "1 at t=\x06" "2: c=\x06" "3", ij);
                W(t, I, v0, T0, C0);
            }
            else { snprintf(t, sizeof t, "%s\x06" "0+%s", ij, cas_slot_name[9 + c]); W(t, I); }
            q[k - 1][c] = have ? simp_add(I, C0) : c_add(I, C0);
            if(cas_error) return fail("Math ERROR", NULL, si);
        }
        if(have) va_line(k - 1, q[k - 1], two, "");
        va_answer(k - 1, q[k - 1], two);
        next_part();
        if(!have) break;
    }
    cx T1 = a[8][0] ? parse(a[8], 8, &ok) : 0;
    if(!ok) return false;
    int when = ch[9], is = ch[10];
    if(when) {
        int k = when - 1;
        if(!q[k][0] || va_open(q[k], two))
            return fail("Missing Value", k == 0 ? "s needs its start value: Start s" : "v needs its start value: Start v", k == 0 ? 6 : 4);
        if(!two && is != VC_I) return fail("Math ERROR", "In a straight line choose p", 10);
        cx p = a[11][0] ? parse(a[11], 11, &ok) : c_int(0), r = a[12][0] ? parse(a[12], 12, &ok) : c_int(0);
        if(!ok) return false;
        cx v[2] = { q[k][0], two ? q[k][1] : c_int(0) };
        int sym = L_T, l = -1, nl = letters(v[0], L_T, &l), nj = two ? letters(v[1], L_T, nl ? NULL : &l) : 0;
        static char const *const what[3] = { "position s", "velocity v", "acceleration a" };
        char t[100];
        headf("When the %s is as asked", what[k]);
        va_line(k, v, two, "");
        if(T1 && (nl || nj)) {                          /* the time is given: a letter is asked for */
            sym = l;
            for(int c = 0; c < (two ? 2 : 1); c++) v[c] = simp(cas_subst(v[c], L_T, T1));
            if(cas_error) return fail("Math ERROR", NULL, 8);
            snprintf(t, sizeof t, "At t=\x06" "0:");
            W(t, T1);
            va_line(k, v, two, "");
        }
        cx eq;
        if(is == VC_I || is == VC_J) {
            cx w = v[is == VC_J], want = is == VC_J ? r : p;
            snprintf(t, sizeof t, "%s\x06" "0 = \x06" "1", two ? is == VC_J ? "j part: " : "i part: " : "");
            W(t, w, want);
            eq = simp_less(w, want);
        }
        else eq = direction_eq(is == VC_DIR ? 1 : is == VC_PAR ? 2 : is == VC_PERP ? 3 : 4, v[0], v[1], p, r, va_nm[k]);
        if(!eq || cas_error) return cas_error ? fail("Math ERROR", NULL, 11) : false;
        if(c_free_of(eq, sym)) return fail("Math ERROR", c_is(eq, 0) ? "It is so at every time" : "It is never so", 10);
        if(letters(eq, sym, NULL)) return fail("Math ERROR", sym == L_T ? "Another letter is in it: fill in At t\nto find the letter" : "Two letters: one equation finds one", 8);
        cx root[8];
        int n = roots_of(eq, sym, root, 8), kept = 0;
        int kind = is == VC_DIR ? 1 : is == VC_BEAR ? 4 : 2;
        cx good[8];
        for(int i = 0; i < n; i++) {
            double x = val(cas_subst(v[0], sym, root[i])), y = val(cas_subst(v[1], sym, root[i])), z = val(root[i]);
            char const *why = NULL;
            if(!isfinite(z)) continue;
            if(sym == L_T && z < -1e-12) why = "before the start (t<0)";
            else if(cas_error || !isfinite(x) || !isfinite(y)) { cas_error = 0; why = "it has no value there"; }
            else if(!same_way(kind, x, y, p, r)) why = "it points the opposite way";
            if(why) { snprintf(t, sizeof t, "Not %s=\x06" "0: %s", sym == L_T ? "t" : "\x06" "1", why); W(t, root[i], c_sym(sym)); }
            else good[kept++] = root[i];
        }
        if(!kept) { line("No value fits", false); answer_p("It never happens"); return true; }
        for(int i = 0; i < kept; i++) {
            char nm[4] = { (char)(sym < 26 ? 'a' + sym : 'x'), '=', 0 };
            out_(nm, good[i], sym == L_T ? "s" : "", sym != L_T);
        }
        next_part();
        if(sym == L_T) {
            for(int i = 0; i < kept; i++) {
                lb b;
                lb0(&b, "When t="); lcx(&b, shown(good[i])); ls(&b, ":");
                if(i == 0) head("Then");
                le(&b);
                if(kept > 1) lanswer(&b, "");
                va_at(q, two, good[i]);
            }
            next_part();
            T1 = 0;
        }
        else if(kept == 1) for(int j = 0; j < 3; j++) for(int c = 0; c < 2; c++) if(q[j][c]) q[j][c] = simp(cas_subst(q[j][c], sym, good[0]));
    }
    if(T1) {
        head("At the time given");
        va_at(q, two, T1);
        if(!two && q[0][0]) answer_text("(displacement)");
        if(two && isnum(T1)) {
            int k = q[1][0] && !va_open(q[1], two) ? 1 : -1;
            double x = k < 0 ? NAN : val(cas_subst(q[k][0], L_T, T1)), y = k < 0 ? NAN : val(cas_subst(q[k][1], L_T, T1));
            if(isfinite(x) && isfinite(y)) direction_lines(x, y, "Moving");
        }
    }
    return solved();
}

//--- Forces as vectors -----------------------------------------------------------------------------------

/* fields: F1 0 1 2, F2 3 4 5, F3 6 7 8 (heading, i, j), 9 The resultant: 10 p 11 q, 12 m, u 13 14 15, 16 t, 17 Accuracy */
static bool em_fma(A, uint8_t const *ch)
{
    if(!cas_ready()) return false;
    cx F[3][2], R[2] = { c_int(0), c_int(0) };
    bool ok = true;
    int nF = 0;
    for(int k = 0; k < 3; k++) {
        int b = 3 * k;
        for(int c = 0; c < 2; c++) F[k][c] = a[b + 1 + c][0] ? parse(a[b + 1 + c], b + 1 + c, &ok) : c_int(0);
        if(!ok) return false;
        if(!a[b + 1][0] && !a[b + 2][0]) continue;
        for(int c = 0; c < 2; c++) R[c] = simp_add(R[c], F[k][c]);
        nF++;
    }
    if(!nF) return fail("Missing Value", "Fill in F" S1 "'s i and j", 1);
    lb b;
    head(nF > 1 ? "Resultant: add the forces" : "The force");
    if(nF > 1) {
        lb0(&b, "R=");
        bool first = true;
        for(int k = 0; k < 3; k++) {
            if(!a[3 * k + 1][0] && !a[3 * k + 2][0]) continue;
            ls(&b, first ? "(" : "+("); lijk(&b, F[k], 2); ls(&b, ")");
            first = false;
        }
        le(&b);
    }
    lb0(&b, ""); lijk(&b, R, 2); ls(&b, " N");
    lanswer(&b, "R=");
    { lb r; lb0(&r, "R="); lijk(&r, R, 2); ls(&r, " N"); le(&r); }
    next_part();
    int kind = ch[9], l1 = -1;
    if(kind) {
        cx p = a[10][0] ? parse(a[10], 10, &ok) : c_int(0), q = a[11][0] ? parse(a[11], 11, &ok) : c_int(0);
        if(!ok) return false;
        cx eq[2];
        int ne = 1;
        head(kind == 5 ? "Equilibrium: R=0" : "The way it acts (and moves from rest)");
        if(kind == 5) { ne = 2; for(int c = 0; c < 2; c++) { eq[c] = R[c]; W(c ? "j part: \x06" "0 = 0" : "i part: \x06" "0 = 0", R[c]); } }
        else if(!(eq[0] = direction_eq(kind, R[0], R[1], p, q, "R"))) return false;
        for(int c = 0; c < ne; c++) {
            int n = letters(eq[c], -1, &l1);
            if(!n) {
                double d = val(eq[c]);
                if(ne == 1 && ((isfinite(d) && fabs(d) > 1e-9) || !same_way(kind, val(R[0]), val(R[1]), p, q))) { line("Not true for this R", false); answer_p("R does not act that way"); }
                else if(ne == 1) { line("True for this R", false); answer_p("R does act that way"); }
                else if(fabs(d) > 1e-9) return fail("Math ERROR", "These forces can't balance", 1);
                continue;
            }
            if(n > 1) {
                lb0(&b, ""); lcx(&b, shown(eq[c])); ls(&b, "=0");
                lanswer(&b, "");
                line("(with one of the letters given, type it", false);
                line("in to find the rest)", false);
                continue;
            }
            cx r[4];
            if(roots_of(eq[c], l1, r, 4) != 1) return fail("Math ERROR", "Can't solve for the letter", 1);
            char nm[4] = { (char)(l1 < 26 ? 'a' + l1 : 'x'), '=', 0 };
            for(int j = 0; j < 2; j++) R[j] = simp(cas_subst(R[j], l1, r[0]));
            if(ne == 2 && c == 0) eq[1] = simp(cas_subst(eq[1], l1, r[0]));
            if(!same_way(kind, val(R[0]), val(R[1]), p, q)) return fail("Math ERROR", "It would point the opposite way", 10);
            out_(nm, r[0], "", true);
        }
        if(kind != 5 && letters(eq[0], -1, NULL) == 1) { lb0(&b, "So R="); lijk(&b, R, 2); ls(&b, " N"); le(&b); }
        next_part();
        if(kind == 5) return solved();       /* (R=0: no direction, no acceleration) */
    }
    bool nums = isnum(R[0]) && isnum(R[1]);
    double x = val(R[0]), y = val(R[1]);
    if(nums) {
        head("Its size and direction");
        lsize(&b, "|R|=", R, 2);
        out("|R|=", c_flt(hypot(x, y)), "N");
        direction_lines(x, y, "Direction");
        carry_num("Ri", x); carry_num("Rj", y);
        next_part();
    }
    else {
        line("(R has a letter in it: its size and", false);
        line("direction need the letter's value)", false);
    }
    head("Equilibrium: the force that balances");
    cx N[2] = { simp_neg(R[0]), simp_neg(R[1]) };
    lb0(&b, "F=" MINUS "R="); lijk(&b, N, 2); ls(&b, " N"); le(&b);
    lb0(&b, ""); lijk(&b, N, 2); ls(&b, " N"); lanswer(&b, "To balance: ");
    next_part();
    if(!a[12][0]) return solved();
    cx m = parse(a[12], 12, &ok);
    if(!ok) return false;
    if(isnum(m) && !(val(m) > 0)) return fail("Range ERROR", "m: more than 0", 12);
    cx ac[2] = { simp(c_div(R[0], m)), simp(c_div(R[1], m)) };
    head("F=ma: a=R" DIV "m");
    lb0(&b, "a=("); lijk(&b, R, 2); ls(&b, ")" DIV); lcx(&b, shown(m)); le(&b);
    lb0(&b, "a="); lijk(&b, ac, 2); ls(&b, " " MS2); le(&b);
    lb0(&b, ""); lijk(&b, ac, 2); ls(&b, " " MS2); lanswer(&b, "a=");
    if(isnum(ac[0]) && isnum(ac[1])) { out("|a|=", c_flt(hypot(val(ac[0]), val(ac[1]))), MS2); carry_num("a=", hypot(val(ac[0]), val(ac[1]))); }
    next_part();
    if(!a[16][0]) return solved();
    cx u[2] = { a[14][0] ? parse(a[14], 14, &ok) : c_int(0), a[15][0] ? parse(a[15], 15, &ok) : c_int(0) }, t = parse(a[16], 16, &ok);
    if(!ok) return false;
    if(isnum(t) && val(t) < 0) return fail("Range ERROR", "t: 0 or more", 16);
    cx v[2], s[2];
    for(int c = 0; c < 2; c++) {
        v[c] = simp_add(u[c], c_mul(ac[c], t));
        s[c] = simp_add(c_mul(u[c], t), mul_div(ac[c], c_mul(t, t), c_int(2)));
    }
    head("v=u+at");
    lb0(&b, "v=("); lijk(&b, u, 2); ls(&b, ")+"); lcx(&b, shown(t)); ls(&b, "("); lijk(&b, ac, 2); ls(&b, ")"); le(&b);
    lb0(&b, "v="); lijk(&b, v, 2); ls(&b, " m/s"); le(&b);
    lb0(&b, ""); lijk(&b, v, 2); ls(&b, " m/s"); lanswer(&b, "v=");
    if(isnum(v[0]) && isnum(v[1])) out("Speed=", c_flt(hypot(val(v[0]), val(v[1]))), "m/s");
    part_head("s=ut+at" SQ DIV "2");
    lb0(&b, "s=("); lijk(&b, u, 2); ls(&b, ")" TIMES); lcx(&b, shown(t)); ls(&b, "+" HALF "("); lijk(&b, ac, 2); ls(&b, ")" TIMES); lcx(&b, shown(t)); ls(&b, SQ); le(&b);
    lb0(&b, "s="); lijk(&b, s, 2); ls(&b, " m"); le(&b);
    lb0(&b, ""); lijk(&b, s, 2); ls(&b, " m"); lanswer(&b, "s=");
    if(isnum(s[0]) && isnum(s[1])) {
        lsize(&b, "Distance=", s, 2);
        out("Distance from the start=", c_flt(hypot(val(s[0]), val(s[1]))), "m");
    }
    return solved();
}

//--- A speed-time graph in stages ----------------------------------------------------------------------------

/* fields: 0 start speed, stages 1 2 3 4 / 5 6 7 8 / 9 10 11 12 (heading, time, end speed, acceleration), 13 total time,
   14 total distance, 15 Accuracy */
static cx st_x[9];                      /* t, v, a of the three stages; 0: unknown */
static char const *const st_name[9] = { "t" S1, "v" S1, "a" S1, "t" S2, "v" S2, "a" S2, "t" S3, "v" S3, "a" S3 };
static int st_unknown(cx e, int *u)     /* how many unknowns (blanks and letters) e has */
{
    int n = 0;
    for(int s = 0; s < S_COUNT; s++) if((s <= S_X || s >= S_F0) && !c_free_of(e, s)) { if(n < 6) u[n] = s; n++; }
    return n;
}
static bool st_found(cx v) { for(int i = 0; i < 9; i++) if(!c_free_of(v, S_F0 + i)) return false; return true; }
static void st_put(cx *eq, int ne, int s, cx v)
{
    for(int i = 0; i < ne; i++) if(eq[i]) eq[i] = simp(cas_subst(eq[i], s, v));
    for(int i = 0; i < 9; i++) st_x[i] = simp(cas_subst(st_x[i], s, v));
}
static bool em_stages(A)
{
    if(!cas_ready()) return false;
    bool ok = true;
    int ns = 0;
    for(int k = 0; k < 3; k++) if(a[4 * k + 2][0] || a[4 * k + 3][0] || a[4 * k + 4][0]) { if(ns < k) return fail("Missing Value", "Fill in the stages in order", 4 * ns + 2); ns = k + 1; }
    if(!ns) return fail("Missing Value", "Fill in stage 1", 2);
    cx u0 = a[0][0] ? parse(a[0], 0, &ok) : c_int(0);
    for(int i = 0; i < 9; i++) {
        int f = 4 * (i / 3) + 2 + i % 3;
        cx n = slot(i, st_name[i]);
        st_x[i] = a[f][0] ? parse(a[f], f, &ok) : n;
        if(!ok) return false;
        if(i % 3 < 2 && isnum(st_x[i]) && val(st_x[i]) < 0) return fail("Range ERROR", "0 or more", f);
        if(i % 3 == 2) {                                /* a letter V twice is one unknown; a = 0: the speed stays */
            cx v0 = i / 3 ? st_x[i - 3 - 1] : u0;
            if(c_is(st_x[i], 0) && !a[f - 1][0]) st_x[i - 1] = v0;
        }
    }
    cx T = a[13][0] ? parse(a[13], 13, &ok) : 0, D = a[14][0] ? parse(a[14], 14, &ok) : 0;
    if(!ok) return false;
    cx eq[5] = { 0 }, dist[3], half = c_rat(1, 2), st = c_int(0), sd = c_int(0);
    int ne = 0;
    lb b;
    head("Distance = area under the graph");
    /* each stage as it was given, before anything is found */
    for(int k = 0; k < ns; k++) {
        cx v0 = k ? st_x[3 * k - 2] : u0, v1 = st_x[3 * k + 1], t = st_x[3 * k];
        dist[k] = c_mul(half, c_mul(c_add(v0, v1), t));
        eq[ne++] = simp_less(c_sub(v1, v0), c_mul(st_x[3 * k + 2], t));
        st = c_add(st, t);
        sd = c_add(sd, dist[k]);
        char h[24];
        snprintf(h, sizeof h, "Stage %d: ", k + 1);
        lb0(&b, h);
        if(!c_cmp(v0, v1)) { lcx(&b, shown(v0)); ls(&b, TIMES); lcx(&b, shown(t)); ls(&b, " (rectangle)"); }
        else if(c_is(v0, 0) || c_is(v1, 0)) { ls(&b, HALF TIMES); lcx(&b, shown(c_is(v0, 0) ? v1 : v0)); ls(&b, TIMES); lcx(&b, shown(t)); ls(&b, " (triangle)"); }
        else { ls(&b, HALF "("); lcx(&b, shown(v0)); ls(&b, "+"); lcx(&b, shown(v1)); ls(&b, ")" TIMES); lcx(&b, shown(t)); ls(&b, " (trapezium)"); }
        le(&b);
    }
    if(T) { eq[ne++] = simp_less(st, T); }
    if(D) { eq[ne++] = simp_less(sd, D); }
    if(!solved()) return false;
    if(T) W("Times: \x06" "0 = \x06" "1", st, T);
    /* one unknown at a time; else one written in the others and put in */
    struct { int s; cx v; } later[6];
    int nl = 0;
    bool said = false;
    for(int pass = 0; pass < 24; pass++) {
        int at = -1, best = 99, u[6];
        for(int i = 0; i < ne; i++) {
            if(!eq[i]) continue;
            int n = st_unknown(eq[i], u);
            if(!n) {
                double d = val(eq[i]);
                if(!isfinite(d) || fabs(d) > 1e-6) return fail("Math ERROR", "These don't fit together: check them", -1);
                eq[i] = 0;
                continue;
            }
            if(n < best) { best = n; at = i; }
        }
        if(at < 0) break;
        int n = st_unknown(eq[at], u);
        if(n == 1) {
            cx r[8], keep = 0;
            int nr = roots_of(eq[at], u[0], r, 8), nk = 0;
            bool acc = u[0] >= S_F0 && (u[0] - S_F0) % 3 == 2;
            if(D && at == ne - 1 && !said) { line("Total distance:", false); W("\x06" "0 = \x06" "1", simp_add(eq[at], D), D); said = true; }
            for(int i = 0; i < nr; i++) {
                double z = val(r[i]);
                if(!isfinite(z) || (!acc && z < -1e-9)) continue;
                /* a root that makes another time or speed negative is no answer */
                bool bad = false;
                for(int j = 0; j < 9 && !bad; j++) if(j % 3 != 2 && j < 3 * ns) { double y = val(simp(cas_subst(st_x[j], u[0], r[i]))); if(isfinite(y) && y < -1e-9) bad = true; }
                for(int j = 0; j < nl && !bad; j++) if(later[j].s < S_F0 || (later[j].s - S_F0) % 3 != 2) { double y = val(simp(cas_subst(later[j].v, u[0], r[i]))); if(isfinite(y) && y < -1e-9) bad = true; }
                cas_error = 0;
                if(!bad && !(nk && fabs(val(keep) - z) < 1e-9)) { if(!nk) keep = r[i]; nk++; }
            }
            if(!nk) return fail("Math ERROR", "No time or speed fits: check the values", -1);
            if(nk > 1) return fail("Math ERROR", "Two answers fit: give one more value", -1);
            for(int j = 0; j < nl; j++) later[j].v = simp(cas_subst(later[j].v, u[0], keep));
            eq[at] = 0;
            st_put(eq, ne, u[0], keep);
            if(u[0] < S_F0) {                           /* a letter the question has: V, T */
                char nm[4] = { u[0] < 26 ? (char)('a' + u[0]) : 'x', '=', 0 };
                out(nm, keep, "");
            }
            else { char nm[10]; snprintf(nm, sizeof nm, "%s=", st_name[u[0] - S_F0]); lb0(&b, nm); lcx(&b, shown(keep)); le(&b); }
            continue;
        }
        /* write one unknown in terms of the rest: one the equation is straight in */
        bool did = false;
        for(int i = (n < 6 ? n : 6) - 1; i >= 0 && !did; i--) {         /* (the blanks before the question's letters) */
            cx r = linear_root(eq[at], u[i]);
            if(cas_error) { cas_error = 0; continue; }
            if(!r || nl >= 6) continue;
            int left = 0;
            for(int j = 0; j < ne; j++) if(eq[j] && j != at) left++;
            if(!left) {                                 /* the last one: a blank in terms of the question's letters */
                bool blank = u[i] >= S_F0;
                for(int j = 0; j < n && j < 6; j++) if(j != i && u[j] >= S_F0) blank = false;
                if(!blank) break;
            }
            eq[at] = 0;
            for(int j = 0; j < nl; j++) later[j].v = simp(cas_subst(later[j].v, u[i], r));
            later[nl].s = u[i];
            later[nl++].v = r;
            st_put(eq, ne, u[i], r);
            char nm[16];
            if(u[i] < S_F0) snprintf(nm, sizeof nm, "%c = \x06" "0", u[i] < 26 ? 'a' + u[i] : 'x'); else snprintf(nm, sizeof nm, "%s = \x06" "0", st_name[u[i] - S_F0]);
            W(nm, r);
            did = true;
        }
        if(!did) break;
        if(!solved()) return false;
    }
    cas_error = 0;
    next_part();
    /* the answers: each stage, then the totals (in the question's letters if it must be) */

    cx cum = c_int(0), tcum = c_int(0);
    bool all = true;
    for(int k = 0; k < ns; k++) {
        cx v0 = k ? st_x[3 * k - 2] : u0, v1 = st_x[3 * k + 1], t = st_x[3 * k], ac = st_x[3 * k + 2];
        headf("Stage %d", k + 1);
        np_used = false;
        if(st_found(t)) out("Time=", t, "s"); else all = false;
        if(st_found(v1)) out("End speed=", v1, "m/s"); else all = false;
        if(isnum(v0) && isnum(v1) && isnum(t) && val(t) > 0) {
            ac = simp(c_div(c_sub(v1, v0), t));
            if(!c_is(ac, 0)) W("a = \x01\x06" "0" MINUS "\x06" "1\x02\x06" "2\x03", dec(v1), dec(v0), dec(t));
        }
        if(st_found(ac)) { out("a=", ac, MS2); if(isnum(ac) && val(ac) < 0) { char n[40], s[80]; fmt_acc(-val(ac), n, sizeof n); snprintf(s, sizeof s, "(a deceleration of %s " MS2 ")", n); line(s, false); answer_text(s); } }
        cx d = simp_mul(half, c_mul(c_add(v0, v1), t));
        if(st_found(d)) {
            out("Distance=", d, "m");
            cum = simp_add(cum, d);
            tcum = simp_add(tcum, t);
            if(k && all && isnum(tcum)) {
                char s[60], n[40];
                nb(val(tcum), 6, n);
                snprintf(s, sizeof s, "Distance in the first %s s=", n);
                out(s, cum, "m");
            }
        }
        else all = false;
        next_part();
    }
    if(!all) {
        for(int i = 0; i < ne; i++) if(eq[i]) { lb0(&b, ""); lcx(&b, shown(eq[i])); ls(&b, "=0"); le(&b); lanswer(&b, ""); }
        line("(not enough given to find the rest)", false);
        if(part == 'b' + ns && !ne) return fail("Missing Value", "Not enough given to find it", -1);
        answer_text("(not enough given to find the rest)");
        return true;
    }
    if(isnum(cum) && val(tcum) > 0) {
        head("Average speed");
        W("\x01\x06" "0\x02\x06" "1\x03", cum, tcum);
        out("Average speed=", simp(c_div(cum, tcum)), "m/s");
    }
    return solved();
}

//--- Vectors: points A, B, C, D ---------------------------------------------------------------------------

static bool vc_points(A, int at, int n, cx P[][3], bool *three, bool *have)       /* at: the first heading's field */
{
    bool ok = true;
    *three = false;
    for(int k = 0; k < n; k++) {
        have[k] = false;
        for(int c = 0; c < 3; c++) {
            int f = at + 4 * k + 1 + c;
            P[k][c] = a[f][0] ? parse(a[f], f, &ok) : c_int(0);
            if(!ok) return false;
            if(a[f][0]) { have[k] = true; if(c == 2) *three = true; }
        }
    }
    return true;
}
static void vc_sub(cx const *p, cx const *q, cx *d) { for(int c = 0; c < 3; c++) d[c] = simp_less(q[c], p[c]); }
static cx vc_len2(cx const *d) { return simp_add(mul_add(d[0], d[0], c_mul(d[1], d[1])), c_mul(d[2], d[2])); }
static bool vc_nums(cx const *d) { return isnum(d[0]) && isnum(d[1]) && isnum(d[2]); }
/* e = k d, both with numbers: k (NAN: not parallel) */
static double vc_ratio(cx const *d, cx const *e, cx *k)
{
    int at = -1;
    for(int c = 0; c < 3; c++) if(fabs(val(d[c])) > 1e-12) { at = c; break; }
    if(at < 0) return NAN;
    *k = simp(c_div(e[at], d[at]));
    for(int c = 0; c < 3; c++) if(fabs(val(e[c]) - val(*k) * val(d[c])) > 1e-9 * (1 + fabs(val(e[c])))) return NAN;
    return val(*k);
}
static void vc_side(char const *nm, cx const *P, cx const *Q, cx *d, bool three)      /* AB = OB - OA, |AB| */
{
    int n = three ? 3 : 2;
    lb b;
    char t[60];
    vc_sub(P, Q, d);
    headf("%s and its length", nm);
    linef("%s=O%c" MINUS "O%c", nm, nm[1], nm[0]);
    lb0(&b, "=("); lijk(&b, Q, n); ls(&b, ")" MINUS "("); lijk(&b, P, n); ls(&b, ")"); le(&b);
    snprintf(t, sizeof t, "%s=", nm);
    lb0(&b, t); lijk(&b, d, n); le(&b);
    lb0(&b, ""); lijk(&b, d, n); lanswer(&b, t);
    cx L = vc_len2(d);
    if(isnum(L)) {
        snprintf(t, sizeof t, "|%s|=", nm);
        lsize(&b, t, d, n);
        out_(t, simp(c_pow(L, c_rat(1, 2))), "", true);
    }
    next_part();
}
/* EDXFIX2: AC=AB+BC, or a side as it was given */
static void vc_given(char const *nm, cx const *d, cx const *u, cx const *v, int n)
{
    lb b;
    char t[40];
    headf("%s and its length", nm);
    snprintf(t, sizeof t, "%s=", nm);
    if(u) {
        bool sum = !strcmp(nm, "AC");
        line(sum ? "AC=AB+BC" : "BC=AC" MINUS "AB", false);
        lb0(&b, "=("); lijk(&b, u, n); ls(&b, sum ? ")+(" : ")" MINUS "("); lijk(&b, v, n); ls(&b, ")"); le(&b);
    }
    lb0(&b, t); lijk(&b, d, n); le(&b);
    if(u) { lb0(&b, ""); lijk(&b, d, n); lanswer(&b, t); }
    cx L = vc_len2(d);
    if(isnum(L)) {
        snprintf(t, sizeof t, "|%s|=", nm);
        lsize(&b, t, d, n);
        out_(t, simp(c_pow(L, c_rat(1, 2))), "", true);
    }
    next_part();
}
/* cos of the angle at X from the sides beside it (b, c squared) and the one opposite (a squared), the cosine rule */
static bool vc_angle(char const *nm, cx b2, cx c2, cx a2)
{
    cx root = simp(c_pow(c_mul(b2, c2), c_rat(1, 2))), cs = simp(c_div(c_sub(c_add(b2, c2), a2), c_times(2, root)));
    if(cas_error) return false;
    char t[80], n[40];
    headf("Angle %s: the cosine rule", nm);
    snprintf(t, sizeof t, "cos %c = \x01\x06" "0+\x06" "1" MINUS "\x06" "2\x02" "2" TIMES "\x06" "3\x03 = \x06" "4", nm[1]);
    cas_work_text("", t, (cx[]){ c2, b2, a2, root, cs }, 5);         /* (cs exact: "show that cos ABC = 9/10") */
    take();
    snprintf(t, sizeof t, "cos %s=", nm);
    val_p(t, cs);
    nb(acos(fmax(-1, fmin(1, val(cs)))) * 180 / DM_PI, 6, n);
    snprintf(t, sizeof t, "Angle %s=%s" DEG, nm, n); line(t, false); answer_p(t);
    next_part();
    return true;
}
static bool em_vect(A, uint8_t const *ch)
{
    cx P[4][3], AB[3], AC[3], BC[3], CD[3], DA[3], DC[3];
    bool three, have[4];
    int sides = ch[0];                      /* 1: AB and BC typed, 2: AB and AC */
    if(!cas_ready() || !vc_points(a, 1, sides ? 2 : 4, P, &three, have)) return false;
    if(sides) {
        if(!have[0]) return fail("Missing Value", "Fill in the vector AB", 2);
        if(!have[1]) return fail("Missing Value", sides == 1 ? "Fill in the vector BC" : "Fill in the vector AC", 6);
        int n = three ? 3 : 2;
        have[2] = true;
        have[3] = false;
        for(int c = 0; c < 3; c++) {        /* (A at the origin) */
            AB[c] = simp(P[0][c]);
            BC[c] = sides == 1 ? simp(P[1][c]) : simp_less(P[1][c], P[0][c]);
            AC[c] = sides == 2 ? simp(P[1][c]) : simp_add(P[0][c], P[1][c]);
        }
        if(sides == 1) vc_given("AC", AC, AB, BC, n); else vc_given("BC", BC, AC, AB, n);
        vc_given("AB", AB, NULL, NULL, n);
        if(sides == 1) vc_given("BC", BC, NULL, NULL, n); else vc_given("AC", AC, NULL, NULL, n);
    }
    else {
        if(!have[1]) return fail("Missing Value", "Fill in B's x, y (and z)", 6);
        if(have[3] && !have[2]) return fail("Missing Value", "Fill in C before D", 10);
        vc_side("AB", P[0], P[1], AB, three);
        if(!have[2]) return solved();
        vc_side("AC", P[0], P[2], AC, three);
        vc_side("BC", P[1], P[2], BC, three);
    }
    int l = -1, nl = 0;
    for(int c = 0; c < 3; c++) {
        int f, n = letters(AB[c], -1, &f);
        if(n) { nl += n; l = f; }
        n = letters(AC[c], -1, &f);
        if(n) { if(l != f || n > 1) nl += n; l = f; nl = nl ? nl : 1; }
    }
    if(l >= 0) {
        /* a letter: found if A, B, C are in a straight line */
        head("If A, B, C are in a straight line");
        line("AC=k AB, the same k in every part", false);
        static char const u[3] = { 'i', 'j', 'k' };
        cx K = 0;
        char t[80];
        for(int c = 0; c < 3 && !K; c++) if(isnum(AB[c]) && isnum(AC[c]) && val(AB[c]) != 0) {
            K = simp(c_div(AC[c], AB[c]));
            snprintf(t, sizeof t, "%c: \x06" "0 = k" TIMES "\x06" "1, k=\x06" "2", u[c]);
            W(t, AC[c], AB[c], K);
        }
        cx found = 0;
        for(int c = 0; c < 3 && K; c++) {               /* (every part must agree before a value is shown) */
            cx e = simp_less(AC[c], c_mul(K, AB[c])), v = !letters(e, -1, NULL) ? 0 : letters(e, -1, NULL) == 1 && !c_free_of(e, l) ? linear_root(e, l) : 0;
            if((isnum(e) && fabs(val(e)) > 1e-9) || (v && found && fabs(val(found) - val(v)) > 1e-9)) {
                line("The other parts need another k:", false);
                line("they are never in a straight line", false);
                answer_p("Never in a straight line");
                return !cas_error;
            }
            if(v) found = v;
        }
        found = 0;
        for(int c = 0; c < 3 && K; c++) {
            cx e = simp_less(AC[c], c_mul(K, AB[c]));
            if(letters(e, -1, NULL) == 0) continue;
            cx r = letters(e, -1, NULL) == 1 && !c_free_of(e, l) ? linear_root(e, l) : 0;
            if(!r) { K = 0; break; }
            snprintf(t, sizeof t, "%c: \x06" "0 = \x06" "1" TIMES "\x06" "2", u[c]);
            W(t, AC[c], K, AB[c]);
            if(!found) {
                found = r;
                char nm[4] = { l < 26 ? (char)('a' + l) : 'x', '=', 0 };
                out_(nm, r, "", true);
            }
        }
        if(!found) { line("(one unknown letter, in one or two parts,", false); line("can be found this way)", false); }
        line("The triangle's angle and area need the", false);
        line("letter's value: type it in its place", false);
        answer_text("(type its value for angles and area)");
        return solved();
    }
    cx k;
    double r = vc_ratio(AB, AC, &k);
    if(val(vc_len2(AB)) < 1e-18 || val(vc_len2(AC)) < 1e-18 || val(vc_len2(BC)) < 1e-18) return fail("Math ERROR", "Two of the points are the same", -1);
    if(isfinite(r)) {
        head("Is it a triangle?");
        W("AC=\x06" "0 AB: parallel, and both from A", k);
        line("so A, B, C are in a straight line", false);
        answer_p("A, B, C are in a straight line");
        next_part();
        if(!have[3]) return !cas_error;
    }
    else if(!have[3]) {
        double s[3] = { val(vc_len2(AB)), val(vc_len2(AC)), val(vc_len2(BC)) };
        int same = 0;
        for(int i = 0; i < 3; i++) same += fabs(s[i] - s[(i + 1) % 3]) < 1e-9 * (s[i] + s[(i + 1) % 3]);
        char const *kind = same == 3 ? "equilateral" : same ? "isosceles" : "scalene";
        char t[80];
        head("The triangle by its sides");
        line(same == 3 ? "All three sides the same length" : same ? "Two sides the same length" : "All three sides different lengths", false);
        snprintf(t, sizeof t, "ABC is %s", kind); line(t, false); answer_p(t);
        double g = fmax(s[0], fmax(s[1], s[2]));
        if(fabs(s[0] + s[1] + s[2] - 2 * g) < 1e-9 * g) {
            line("The two shorter sides squared add up to", false);
            line("the longest squared: a right angle", false);
            answer_text("(right-angled)");
        }
        next_part();
    }
    if(!isfinite(r)) {
        /* cos A from the cosine rule (9MA0 has no scalar product), then 1/2 bc sin A */
        cx b2 = vc_len2(AC), c2 = vc_len2(AB), a2 = vc_len2(BC);
        cx cs = simp(c_div(c_sub(c_add(b2, c2), a2), c_times(2, simp(c_pow(c_mul(b2, c2), c_rat(1, 2))))));
        cx area = simp_mul(c_rat(1, 2), c_pow(simp_less(c_mul(b2, c2), c_powi(c_div(c_sub(c_add(b2, c2), a2), c_int(2)), 2)), c_rat(1, 2)));
        if(!solved()) return false;
        /* EDXFIX2: every angle, the one between the two sides given first (AB and BC meet at B) */
        for(int i = 0; i < 3; i++) {
            int at = sides == 1 ? (i == 0 ? 1 : i == 1 ? 0 : 2) : i;
            if(!(at == 0 ? vc_angle("BAC", b2, c2, a2) : at == 1 ? vc_angle("ABC", a2, c2, b2) : vc_angle("ACB", a2, b2, c2))) return fail("Math ERROR", NULL, -1);
        }
        head("Area");
        line("Triangle: |AB||AC| sin A" DIV "2", false);
        W("sin A = " ROOT "(1" MINUS "cos" SQ "A) = \x06" "0", simp(c_pow(c_sub(c_int(1), c_mul(cs, cs)), c_rat(1, 2))));
        out_("Triangle ABC=", area, "", true);
        line("Parallelogram with sides AB, AC: twice it", false);
        out_("Parallelogram (sides AB, AC)=", simp(c_times(2, area)), "", true);
        next_part();
    }
    if(have[3]) {
        if(!vc_nums(P[3])) return fail("Math ERROR", "D: numbers only", 14);
        vc_side("CD", P[2], P[3], CD, three);
        vc_side("DA", P[3], P[0], DA, three);
        cx half = c_rat(1, 2), len[4] = { vc_len2(AB), vc_len2(BC), vc_len2(CD), vc_len2(DA) }, per = c_int(0);
        for(int c = 0; c < 3; c++) DC[c] = simp_neg(CD[c]);
        cx AD[3] = { simp_neg(DA[0]), simp_neg(DA[1]), simp_neg(DA[2]) }, k1 = 0, k2 = 0;
        double p1 = vc_ratio(AB, DC, &k1), p2 = vc_ratio(BC, AD, &k2);
        head("The four-sided shape ABCD");
        bool eqs = fabs(val(len[0]) - val(len[1])) < 1e-9 * val(len[0]);
        double dot = val(AB[0]) * val(BC[0]) + val(AB[1]) * val(BC[1]) + val(AB[2]) * val(BC[2]);
        char const *kind;
        if(isfinite(p1)) W("DC=\x06" "0 AB: parallel", k1);
        if(isfinite(p2)) W("AD=\x06" "0 BC: parallel", k2);
        cx kl;
        if(isfinite(vc_ratio(AB, BC, &kl)) && isfinite(p1)) kind = "all in one line, no shape";
        else if(isfinite(p1) && isfinite(p2)) {
            line(eqs ? "both pairs parallel, sides equal" : "both pairs parallel", false);
            bool rt = fabs(dot) < 1e-9 * val(len[0]);
            kind = eqs ? rt ? "a square" : "a rhombus" : rt ? "a rectangle" : "a parallelogram";
        }
        else kind = isfinite(p1) || isfinite(p2) ? "a trapezium (one pair parallel)" : "no sides parallel";
        char const *od = "ABCD";
        double p = isfinite(p1) ? p1 : p2;
        if(isfinite(p) && p < 0 && !strchr(kind, ',')) {                  /* (opposite ways: the other two sides cross) */
            line("They go opposite ways, so two sides cross", false);
            answer_p("ABCD crosses itself");
            od = isfinite(p1) ? "ABDC" : "ACBD";
            if(fabs(p + 1) < 1e-9) kind = "a parallelogram";
        }
        char t[80];
        snprintf(t, sizeof t, "%s: %s", od, kind); line(t, false); answer_text(od[1] == 'B' && od[2] == 'C' ? plab(t) : t);
        part_head("All the way round");
        for(int i = 0; i < 4; i++) per = c_add(per, simp(c_pow(len[i], half)));
        line("|AB|+|BC|+|CD|+|DA|", false);
        out_("Perimeter=", simp(per), "", true);
        next_part();
    }
    return solved();
}
/* D on the line through two points, with CD parallel to a direction (9MA0/02 Jun22 Q13b). Fields: line through 0-3,
   and 4-7, C 8-11, the direction 12-15 */
static bool em_vline(A)
{
    cx P[4][3], d[3], e[3];
    bool three, have[4];
    if(!cas_ready() || !vc_points(a, 0, 4, P, &three, have)) return false;
    if(!have[1]) return fail("Missing Value", "Fill in the line's 2nd point", 5);
    if(!have[3]) return fail("Missing Value", "Fill in the direction", 13);
    for(int i = 0; i < 4; i++) if(!vc_nums(P[i])) return fail("Math ERROR", "Numbers only: find the letter first\n(Vectors: Points A, B, C, D)", 4 * i + 1);
    int n = three ? 3 : 2;
    vc_sub(P[0], P[1], d);
    if(val(vc_len2(d)) < 1e-18 || val(vc_len2(P[3])) < 1e-18) return fail("Math ERROR", "The two points are the same, or the\ndirection is 0", -1);
    cx lm = slot(0, LAMBDA), mu = slot(1, MU);
    lb b;
    cx D[3];
    for(int c = 0; c < 3; c++) { D[c] = simp_add(P[0][c], c_mul(lm, d[c])); e[c] = simp_less(D[c], P[2][c]); }
    head("D is on the line: " LAMBDA " times along it");
    lb0(&b, "OD="); lijk(&b, D, n); le(&b);
    lb0(&b, "CD=OD" MINUS "OC="); lijk(&b, e, n); le(&b);
    lb0(&b, "CD=" MU "("); lijk(&b, P[3], n); ls(&b, ")"); le(&b);
    next_part();
    /* two of the parts give k and mu, the third checks them */
    head("Match the parts");
    static char const u[3] = { 'i', 'j', 'k' };
    char t[60];
    for(int c = 0; c < n; c++) { snprintf(t, sizeof t, "%c: \x06" "0 = \x06" "1" MU, u[c]); W(t, e[c], P[3][c]); }
    cx kv = 0, mv = 0;
    for(int c = 0; c < n && !kv; c++) for(int j = 0; j < n && !kv; j++) {
        if(j == c) continue;
        cx det = simp_less(c_mul(d[c], P[3][j]), c_mul(d[j], P[3][c]));
        if(fabs(val(det)) < 1e-12) continue;
        cx f = c_sub(P[2][c], P[0][c]), g = c_sub(P[2][j], P[0][j]);
        kv = simp(c_div(mul_sub(f, P[3][j], c_mul(g, P[3][c])), det));
        int w = fabs(val(P[3][c])) > 1e-12 ? c : j;
        mv = simp(c_div(cas_subst(e[w], S_F0, kv), P[3][w]));
    }
    if(!kv || cas_error) { answer_p("CD is never parallel to it"); line("The line has that direction itself:", false); line("no single D", false); return true; }
    for(int c = 0; c < n; c++) if(fabs(val(cas_subst(e[c], S_F0, kv)) - val(mv) * val(P[3][c])) > 1e-9) {
        line("The parts don't agree: no such D", false);
        answer_p("No such point D");
        return true;
    }
    (void)mu;
    W(LAMBDA "=\x06" "0, " MU "=\x06" "1", kv, mv);
    out_(LAMBDA "=", kv, "", true);
    for(int c = 0; c < 3; c++) D[c] = simp(cas_subst(D[c], S_F0, kv));
    lb0(&b, "OD="); lijk(&b, D, n); le(&b);
    lb0(&b, ""); lijk(&b, D, n); lanswer(&b, "OD=");
    lsize(&b, "|OD|=", D, n);
    out_("|OD|=", simp(c_pow(vc_len2(D), c_rat(1, 2))), "", true);
    return solved();
}
em_calls_t const em_calls = { em_slope, em_proj, em_ladder, em_varacc, em_fma, em_stages, em_vect, em_vline };
