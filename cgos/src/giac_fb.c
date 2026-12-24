/* GIAC1: giac behind CG100+'s own CAS (giac_fb.h). */
#include "giac_fb.h"
#include "advanced.h"
#include "elog.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923       /* (the calculator's math.h has no M_PI_2) */
#endif
#ifndef M_PI
#define M_PI 3.14159265358979323846         /* (nor M_PI) */
#endif
#if defined(CG_GIAC) && CG_GIAC
#include "giac_cg.h"
#define HAVE_GIAC 1
#else
#define HAVE_GIAC 0
#endif

bool giac_on(void) { return HAVE_GIAC; }

/* V1GIAC: giac's cost on the calculator, kept where the emulator can read it (cgemu's peek=, the
   address from `sh-elf-nm build-cg/cgos | grep giac_mem`): [0] 'GMEM', [1] giac calls, then for the
   heaps _uram and _ld1 (the loader's free RAM) free, used and peak used bytes after the last call,
   [8] the last call's time and [9] the longest, in ms, [10] _ld1's used bytes before giac's first call (CG100+
   alone). V1HW: [11..13] and [14..16] the same for _ld2 and _ld3: the page table's unused tail (cu-loader v1hw,
   flash mode) and the loader's old user RAM after gint-cu moved the user RAM (an add-in linked past 512 KiB);
   0 when there is none. Nothing reads it on the calculator. */
#if HAVE_GIAC && !defined(M2_HOST)
#include <gint/kmalloc.h>
#include "cg.h"
__attribute__((used)) volatile uint32_t giac_mem[17] = { 0x474D454D };
static int geval(char const *in, char *out, int size, unsigned flags)
{
    if(!giac_mem[1]) {
        kmalloc_arena_t *a = kmalloc_get_arena("_ld1");
        kmalloc_gint_stats_t *s = a ? kmalloc_get_gint_stats(a) : 0;
        if(s) giac_mem[10] = s->used_memory;
    }
    uint32_t t0 = cg_ms();
    int r = giac_cg_eval(in, out, size, flags);
    uint32_t dt = cg_ms() - t0;
    static char const *const names[4] = { "_uram", "_ld1", "_ld2", "_ld3" };
    static unsigned char const at[4] = { 2, 5, 11, 14 };
    for(int i = 0; i < 4; i++) {
        kmalloc_arena_t *a = kmalloc_get_arena(names[i]);
        kmalloc_gint_stats_t *s = a ? kmalloc_get_gint_stats(a) : 0;
        if(!s) continue;
        giac_mem[at[i]] = s->free_memory;
        giac_mem[at[i] + 1] = s->used_memory;
        giac_mem[at[i] + 2] = s->peak_used_memory;
    }
    giac_mem[1]++;
    giac_mem[8] = dt;
    if(dt > giac_mem[9]) giac_mem[9] = dt;
    return r;
}
#elif HAVE_GIAC
#define geval giac_cg_eval
#endif
#if HAVE_GIAC
/* V101CRASH: giac out of memory is the one of its errors that is not the student's maths (the error log, elog.h) */
static int gask(char const *in, char *out, int size, unsigned flags)
{
    int r = geval(in, out, size, flags);
    if(r == GIAC_CG_MEMORY) ELOG(elog_error, "giac: out of memory");
    return r;
}
#endif

/*--- CG100+'s tree as giac's text -----------------------------------------------------------*/
static char const *const fn_giac[F_COUNT] = { "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh",
    "tanh", "asinh", "acosh", "atanh", "ln", "abs", "factorial" };
static char const *const rel_giac[6] = { "=", "<", ">", "<=", ">=", "!=" };

/* a letter's name for giac: x stays x; the others get a prefix so none is one of giac's own
   names (D, E, I, O, ...) */
static void sym_giac(int s, char *t, int size)
{
    if(s < 26) snprintf(t, size, "cg_%c", 'A' + s);
    else if(s == S_X) snprintf(t, size, "x");
    else if(s == S_THETA) snprintf(t, size, "cg_theta");
    else if(s == S_R) snprintf(t, size, "cg_r");
    else if(s == S_PI) snprintf(t, size, "pi");
    else if(s == S_E) snprintf(t, size, "exp(1)");
    else if(s == S_I) snprintf(t, size, "i");
    else if(s == S_INF) snprintf(t, size, "inf");
    else if(s == S_C) snprintf(t, size, "cg_C");
    else if(s >= S_K1 && s <= S_K3) snprintf(t, size, "cg_K%d", s - S_K1 + 1);
    else if(s == S_N) snprintf(t, size, "cg_n");
    else snprintf(t, size, "cg_F%d", s - S_F0);
}

static int put(char *o, int n, int size, char const *s)
{
    if(n < 0) return -1;
    while(*s) { if(n + 1 >= size) return -1; o[n++] = *s++; }
    o[n] = 0;
    return n;
}

static int gtext(cx a, char *o, int n, int size)
{
    char t[48];
    switch(c_type(a)) {
    case C_NUM: {
        int64_t p, q;
        if(!c_rational(a, &p, &q)) return -1;
        if(q == 1) snprintf(t, sizeof t, "(%lld)", (long long)p);
        else snprintf(t, sizeof t, "(%lld/%lld)", (long long)p, (long long)q);
        return put(o, n, size, t); }
    case C_FLT:
        snprintf(t, sizeof t, "(%.17g)", c_float(a));
        return put(o, n, size, t);
    case C_SYM:
        sym_giac(c_kind(a), t, sizeof t);
        return put(o, n, size, t);
    case C_FN:
        if(c_kind(a) < 0 || c_kind(a) >= F_COUNT) return -1;
        n = put(o, n, size, fn_giac[c_kind(a)]);
        n = put(o, n, size, "(");
        n = gtext(c_arg(a, 0), o, n, size);
        return put(o, n, size, ")");
    case C_POW:
        if(c_type(c_arg(a, 0)) == C_SYM && c_kind(c_arg(a, 0)) == S_E) {
            n = put(o, n, size, "exp(");
            n = gtext(c_arg(a, 1), o, n, size);
            return put(o, n, size, ")");
        }
        n = put(o, n, size, "(");
        n = gtext(c_arg(a, 0), o, n, size);
        n = put(o, n, size, ")^(");
        n = gtext(c_arg(a, 1), o, n, size);
        return put(o, n, size, ")");
    case C_MUL: case C_ADD: case C_LIST: {
        bool list = c_type(a) == C_LIST;
        n = put(o, n, size, list ? "[" : "(");
        for(int i = 0; i < c_n(a); i++) {
            if(i) n = put(o, n, size, list ? "," : c_type(a) == C_MUL ? "*" : "+");
            n = gtext(c_arg(a, i), o, n, size);
        }
        return put(o, n, size, list ? "]" : ")");
    }
    case C_REL:
        if(c_kind(a) < 0 || c_kind(a) > R_NE) return -1;
        n = gtext(c_arg(a, 0), o, n, size);
        n = put(o, n, size, rel_giac[c_kind(a)]);
        return gtext(c_arg(a, 1), o, n, size);
    }
    return -1;
}

int giac_text(cx a, char *out, int size)
{
    if(size <= 0) return -1;
    out[0] = 0;
    return a ? gtext(a, out, 0, size) : -1;
}

/*--- giac's printed answer as CG100+'s tree --------------------------------------------------*/
/* giac prints + - * / ^, brackets, calls f(u), numbers and names. Anything else (a name CG100+
   didn't send, a function it doesn't have, rootof, undef, a list) makes the answer unusable. */
static char const *P;
static bool bad;

static void sp(void) { while(*P == ' ') P++; }
static bool eat(char c) { sp(); if(*P == c) { P++; return true; } return false; }
static cx p_expr(void);

static int name_sym(char const *t)
{
    if(!strcmp(t, "x")) return S_X;
    if(!strcmp(t, "pi")) return S_PI;
    if(!strcmp(t, "e")) return S_E;
    if(!strcmp(t, "i")) return S_I;
    if(!strcmp(t, "inf") || !strcmp(t, "infinity")) return S_INF;
    if(strncmp(t, "cg_", 3)) return -1;
    t += 3;
    if(t[0] >= 'A' && t[0] <= 'Z' && !t[1]) return t[0] - 'A';
    if(!strcmp(t, "theta")) return S_THETA;
    if(!strcmp(t, "r")) return S_R;
    if(!strcmp(t, "C")) return S_C;
    if(!strcmp(t, "n")) return S_N;
    if(t[0] == 'K' && t[1] >= '1' && t[1] <= '3' && !t[2]) return S_K1 + t[1] - '1';
    if(t[0] == 'F' && t[1] >= '0' && t[1] <= '9') {
        int k = atoi(t + 1);
        if(k >= 0 && k < 15) return S_F0 + k;
    }
    return -1;
}

#define LIST_MAX 24
static cx p_list(void)                  /* after '[': items to ']' */
{
    cx v[LIST_MAX];
    int n = 0;
    if(!eat(']')) {
        do {
            if(n == LIST_MAX) { bad = true; return 0; }
            v[n++] = p_expr();
            if(bad) return 0;
        } while(eat(','));
        if(!eat(']')) { bad = true; return 0; }
    }
    return c_list(v, n);
}

static cx p_atom(void)
{
    sp();
    if(eat('[')) return p_list();
    if(eat('(')) {
        cx a = p_expr();
        if(!eat(')')) bad = true;
        return a;
    }
    if((*P >= '0' && *P <= '9') || *P == '.') {
        char const *s = P;
        bool dec = false;
        while((*P >= '0' && *P <= '9') || *P == '.') { dec |= *P == '.'; P++; }
        if(*P == 'e' && (P[1] == '-' || P[1] == '+' || (P[1] >= '0' && P[1] <= '9'))) {
            dec = true; P += 2;
            while(*P >= '0' && *P <= '9') P++;
        }
        if(dec) return c_flt(strtod(s, NULL));
        if(P - s > 18) { bad = true; return 0; }       /* beyond CG100+'s exact numbers */
        return c_int(strtoll(s, NULL, 10));
    }
    if((*P >= 'a' && *P <= 'z') || (*P >= 'A' && *P <= 'Z') || *P == '_') {
        char t[24];
        int k = 0;
        while((*P >= 'a' && *P <= 'z') || (*P >= 'A' && *P <= 'Z') || (*P >= '0' && *P <= '9') || *P == '_') {
            if(k + 1 >= (int)sizeof t) { bad = true; return 0; }
            t[k++] = *P++;
        }
        t[k] = 0;
        sp();
        if(!strcmp(t, "list") && eat('[')) return p_list();
        if(*P == '(') {
            P++;
            cx u = p_expr();
            if(!eat(')')) { bad = true; return 0; }
            if(!strcmp(t, "exp")) return c_pow(c_sym(S_E), u);
            if(!strcmp(t, "sqrt")) return c_sqrt(u);
            if(!strcmp(t, "log")) return c_fn(F_LN, u);
            for(int f = 0; f < F_COUNT; f++) if(f != F_FACT && !strcmp(t, fn_giac[f])) return c_fn(f, u);
            bad = true;
            return 0;
        }
        int s = name_sym(t);
        if(s < 0) { bad = true; return 0; }
        return c_sym(s);
    }
    bad = true;
    return 0;
}
static cx p_unary(void);
static cx p_pow(void)
{
    cx b = p_atom();
    if(eat('^')) return c_pow(b, p_unary());       /* right to left: x^-1, a^b^c */
    return b;
}
static cx p_unary(void)
{
    if(eat('-')) return c_neg(p_unary());
    if(eat('+')) return p_unary();
    return p_pow();
}
static cx p_term(void)
{
    cx a = p_unary();
    for(;;) {
        if(bad) return 0;
        if(eat('*')) a = c_mul(a, p_unary());
        else if(eat('/')) a = c_div(a, p_unary());
        else return a;
    }
}
static cx p_expr(void)
{
    cx a = p_term();
    for(;;) {
        if(bad) return 0;
        if(eat('+')) a = c_add(a, p_term());
        else if(eat('-')) a = c_sub(a, p_term());
        else return a;
    }
}

cx giac_parse(char const *s)
{
    int e0 = cas_error;
    char const *w0 = cas_why;
    P = s;
    bad = false;
    cx a = p_expr();
    sp();
    if(bad || *P || !a || cas_error != e0) { cas_error = e0; cas_why = w0; return 0; }
    return a;
}

/*--- CG100+'s own check -----------------------------------------------------------------------*/
/* g = f at 8 points: 1 at 4 or more (and not one point against), 0 at a point against, -1 too few points
   where f is a number to tell */
static int num_same(cx g, cx f, int v)
{
    static double const xs[8] = { 0.37, 1.29, 2.71, -0.83, 4.13, -2.37, 0.61, 3.33 };
    double sv[S_COUNT];
    int good = 0;
    for(int k = 0; k < 8; k++) {
        for(int s = 0; s < S_COUNT; s++) sv[s] = 0.55 + ((s * 7 + k * 5) % 13) * 0.29;   /* other letters: 0.55 .. 4.03 */
        sv[v] = xs[k];
        double b = cas_eval(f, sv);
        if(!isfinite(b)) continue;                 /* f isn't defined there */
        double a = cas_eval(g, sv);
        if(!isfinite(a) || fabs(a - b) > 1e-7 * (1 + fabs(b))) return 0;
        good++;
    }
    return good >= 4 ? 1 : -1;
}

/* the points first: on the calculator, CG100+'s simplify of a long antiderivative's derivative can take
   minutes. Only when the points can't tell, the symbolic check */
bool giac_same(cx g, cx f, int v)
{
    int k = num_same(g, f, v);
    if(k >= 0) return k;
    int e0 = cas_error;
    char const *w0 = cas_why;
    cx d = cas_simplify(c_sub(g, f));
    bool same = d && !cas_error && c_is(d, 0);
    cas_error = e0; cas_why = w0;
    return same;
}

/*--- a definite integral's value, against a numerical one -------------------------------------*/
/* Simpson's rule until two runs agree; false where f isn't a finite number of v alone on [a, b] */
static bool simpson(cx f, int v, double a, double b, double *out)
{
    double sv[S_COUNT], prev = NAN;
    for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;       /* another letter: no number */
    for(int n = 64; n <= 4096; n *= 2) {
        double h = (b - a) / n, sum = 0;
        for(int i = 0; i <= n; i++) {
            sv[v] = a + i * h;
            double y = cas_eval(f, sv);
            if(!isfinite(y)) return false;
            sum += y * (i == 0 || i == n ? 1 : (i & 1) ? 4 : 2);
        }
        sum *= h / 3;
        if(isfinite(prev) && fabs(sum - prev) <= 1e-10 * (1 + fabs(sum))) { *out = sum; return true; }
        prev = sum;
    }
    return false;
}

/* tanh-sinh (double exponential) quadrature: also where f grows at an end (sqrt(x) at 0, 1/sqrt(x));
   levels h = 1, 1/2, ... 1/256 until two agree. false: no agreement, or f isn't finite inside */
static bool tanh_sinh(cx f, int v, double a, double b, double *out)
{
    double sv[S_COUNT], c = (a + b) / 2, d = (b - a) / 2, prev = NAN;
    for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;
    for(int k = 0; k <= 8; k++) {
        double h = ldexp(1.0, -k), sum = 0;
        int n = (int)(3.2 / h);
        for(int j = -n; j <= n; j++) {
            double t = j * h, u = M_PI_2 * sinh(t), ch = cosh(u);
            double x = tanh(u), w = M_PI_2 * cosh(t) / (ch * ch);
            double p = c + d * x;
            if(w < 1e-300 || p <= fmin(a, b) || p >= fmax(a, b)) continue;     /* the ends themselves: never */
            sv[v] = p;
            double y = cas_eval(f, sv);
            if(!isfinite(y)) return false;
            sum += w * y;
        }
        sum *= h * d;
        if(k >= 3 && fabs(sum - prev) <= 1e-10 * (1 + fabs(sum))) { *out = sum; return true; }
        prev = sum;
    }
    return false;
}

bool giac_value_ok(cx f, int v, cx lo, cx hi, cx val)
{
    double a = cas_eval(lo, NULL), b = cas_eval(hi, NULL), w = cas_eval(val, NULL), q;
    if(!isfinite(a) || !isfinite(b) || !isfinite(w)) return false;
    if(simpson(f, v, a, b, &q) && fabs(w - q) <= 1e-7 * (1 + fabs(q))) return true;
    return tanh_sinh(f, v, a, b, &q) && fabs(w - q) <= 1e-7 * (1 + fabs(q));
}

/*--- how many distinct real roots a polynomial has: Sturm's sequence (CG100+'s own count) -----------*/
#define PMAX 16
static int pdeg(double const *a, int n) { while(n > 0 && a[n] == 0) n--; return n; }
static double pmax(double const *a, int n) { double m = 0; for(int i = 0; i <= n; i++) m = fmax(m, fabs(a[i])); return m; }
static void pscale(double *a, int n) { double m = pmax(a, n); if(m > 0) for(int i = 0; i <= n; i++) a[i] /= m; }

/* c[0..n] (c[n] != 0): the number of distinct real roots, or -1 when doubles can't tell (a repeated root,
   or a remainder too near 0 to say) */
int giac_sturm_count(double const *c, int n)
{
    static double s[PMAX + 2][PMAX + 1];
    int d[PMAX + 2], k = 2;
    if(n < 1 || n > PMAX || c[n] == 0) return -1;
    for(int i = 0; i <= n; i++) s[0][i] = c[i];
    for(int i = 1; i <= n; i++) s[1][i - 1] = i * c[i];
    d[0] = n; d[1] = n - 1;
    pscale(s[0], d[0]); pscale(s[1], d[1]);
    while(d[k - 1] > 0) {
        double r[PMAX + 1];
        int dr = d[k - 2];
        for(int i = 0; i <= dr; i++) r[i] = s[k - 2][i];
        double const *b = s[k - 1];
        int db = d[k - 1];
        for(int i = dr; i >= db; i--) {            /* r mod b */
            double q = r[i] / b[db];
            for(int j = 0; j <= db; j++) r[i - db + j] -= q * b[j];
            r[i] = 0;
        }
        dr = db - 1;
        double m = pmax(r, dr);
        if(m <= 1e-7) return -1;                   /* 0 (a repeated root) or too near it to tell */
        for(int i = 0; i <= dr; i++) { r[i] = -r[i] / m; if(fabs(r[i]) <= 1e-13) r[i] = 0; }
        dr = pdeg(r, dr);
        for(int i = 0; i <= dr; i++) s[k][i] = r[i];
        d[k] = dr;
        k++;
    }
    int vneg = 0, vpos = 0;
    double pn = 0, pp = 0;
    for(int i = 0; i < k; i++) {
        double lp = s[i][d[i]], ln = (d[i] & 1) ? -lp : lp;
        if(pp != 0 && (lp > 0) != (pp > 0)) vpos++;
        if(pn != 0 && (ln > 0) != (pn > 0)) vneg++;
        pp = lp; pn = ln;
    }
    return vneg - vpos;
}

/*--- a limit's value, against f's values close to the point ----------------------------------------*/
/* one side: f at a +- 10^-k (k = 1..10), or at +-10^k for an infinite a: two in a row within 1e-5 of L.
   *defined: f is a number somewhere on that side */
static bool limit_side(cx f, int v, double a, int dir, double L, bool *defined)
{
    double sv[S_COUNT], tol = 1e-5 * (1 + fabs(L));
    int near = 0;
    for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;
    *defined = false;
    for(int k = 1; k <= 10; k++) {
        double h = pow(10, k);
        sv[v] = isinf(a) ? (a > 0 ? h : -h) : a + dir / h;
        double y = cas_eval(f, sv);
        if(!isfinite(y)) { near = 0; continue; }
        *defined = true;
        near = fabs(y - L) <= tol ? near + 1 : 0;
        if(near == 2) return true;
    }
    return false;
}

/* L (a number) is the limit of f as v goes to a (a number, or +-infinity): from both sides where f is defined */
bool giac_limit_ok(cx f, int v, double a, double L)
{
    bool d1, d2;
    if(!isfinite(L) || isnan(a)) return false;
    if(isinf(a)) return limit_side(f, v, a, 1, L, &d1);
    bool r = limit_side(f, v, a, 1, L, &d1), l = limit_side(f, v, a, -1, L, &d2);
    return (r || !d1) && (l || !d2) && (d1 || d2);
}

/* the number of nodes of a tree: how long an answer is */
int giac_size(cx a)
{
    int n = 1;
    if(c_type(a) == C_FN || c_type(a) == C_POW || c_type(a) == C_MUL || c_type(a) == C_ADD || c_type(a) == C_REL || c_type(a) == C_LIST)
        for(int i = 0; i < c_n(a); i++) n += giac_size(c_arg(a, i));
    return n;
}

/* a sin, cos or tan (or inverse) of a number: its value depends on the angle unit (giac works in radians) */
__attribute__((unused))     /* used only with giac (HAVE_GIAC) */
static bool number_trig(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) <= F_ATAN) {
        cx u = c_arg(a, 0);
        bool letters = false;
        for(int s = 0; s < S_COUNT && !letters; s++) if(s != S_PI && s != S_E && !c_free_of(u, s)) letters = true;
        if(!letters) return true;
    }
    if(c_type(a) == C_FN || c_type(a) == C_POW || c_type(a) == C_MUL || c_type(a) == C_ADD || c_type(a) == C_REL || c_type(a) == C_LIST)
        for(int i = 0; i < c_n(a); i++) if(number_trig(c_arg(a, i))) return true;
    return false;
}

/*--- asking giac -----------------------------------------------------------------------------*/
/* why the last giac_integrate()/giac_defint() gave no answer (tests, and to look into one) */
int giac_why;
char const *giac_why_text(void);

#if HAVE_GIAC
#define GIAC_STUDENT_MS 4000        /* the most a Student answer waits for giac (AC breaks it sooner) */
static char g_in[600], g_out[600];

/* giac's answer to cmd(a[, v[, lo[, hi]]]), as a tree; 0 if giac has none in CG100+'s terms */
static cx ask(char const *cmd, cx a, int v, cx lo, cx hi)
{
    char t[16];
    int n = snprintf(g_in, sizeof g_in, "%s(", cmd);
    n = gtext(a, g_in, n, sizeof g_in);
    if(v >= 0) {                                /* (v < 0: cmd(a) alone, as simplify) */
        sym_giac(v, t, sizeof t);
        n = put(g_in, n, sizeof g_in, ",");
        n = put(g_in, n, sizeof g_in, t);
    }
    if(lo) {                                    /* integrate's limits, limit's point */
        n = put(g_in, n, sizeof g_in, ",");
        n = gtext(lo, g_in, n, sizeof g_in);
    }
    if(lo && hi) {
        n = put(g_in, n, sizeof g_in, ",");
        n = gtext(hi, g_in, n, sizeof g_in);
    }
    n = put(g_in, n, sizeof g_in, ")");
    if(n < 0) return 0;
    giac_cg_limit_ms(GIAC_STUDENT_MS);
    int r = gask(g_in, g_out, sizeof g_out, 0);
    giac_cg_limit_ms(0);
    if(r != GIAC_CG_OK) { giac_why = GIAC_WHY_GIAC + r; return 0; }
    cx ans = giac_parse(g_out);
    if(!ans) giac_why = GIAC_WHY_PARSE;
    return ans;
}
char const *giac_why_text(void) { return g_out; }

/* an exact question gets an exact answer, and a real one a real one */
static bool same_kind(cx ans, cx q)
{
    return !(c_has_float(ans) && !c_has_float(q)) && !(!c_free_of(ans, S_I) && c_free_of(q, S_I));
}

/* GIAC2: giac's answer in CG100+'s tidier form: inside each function (atan, ln, sin, ...) the argument
   expanded or simplified by CG100+ where that is shorter: atan(sqrt2 (x - sqrt2/2)) is atan(sqrt2 x - 1).
   Rebuilt through CG100+'s constructors. The caller checks the result equals giac's (giac_same) */
static cx tidy_args(cx a)
{
    int t = c_type(a);
    if(t == C_NUM || t == C_FLT || t == C_SYM) return a;
    int n = c_n(a);
    if(n > 64) return a;
    cx k[64];
    for(int i = 0; i < n; i++) k[i] = tidy_args(c_arg(a, i));
    switch(t) {
    case C_FN: {
        cx best = k[0];
        int sb = giac_size(best);
        cx cand[2] = { cas_expand(k[0]), cas_simplify(k[0]) };
        for(int i = 0; i < 2; i++)
            if(cand[i] && !cas_error && !c_has_float(cand[i]) && giac_size(cand[i]) < sb) { best = cand[i]; sb = giac_size(best); }
        return c_fn(c_kind(a), best);
    }
    case C_POW: return c_pow(k[0], k[1]);
    case C_MUL: return c_prod(k, n);
    case C_ADD: return c_sum(k, n);
    default: return a;
    }
}
static cx tidy(cx F, int v)
{
    int e0 = cas_error;
    char const *w0 = cas_why;
    cx T = tidy_args(F);
    bool ok = T && !cas_error;
    cas_error = e0; cas_why = w0;
    if(!ok || giac_size(T) >= giac_size(F) || !giac_same(T, F, v)) return F;
    return T;
}

cx giac_integrate(cx f, int v)
{
    giac_why = GIAC_WHY_NONE;
    if(!f || cas_error || v < 0) return 0;
    cx F = ask("integrate", f, v, 0, 0);
    if(!F) return 0;
    if(!same_kind(F, f)) { giac_why = GIAC_WHY_KIND; return 0; }
    /* the check: F' = f */
    int e0 = cas_error;
    char const *w0 = cas_why;
    cx d = cas_diff(F, v);
    bool ok = d && !cas_error;
    cas_error = e0; cas_why = w0;
    if(!ok) { giac_why = GIAC_WHY_DIFF; return 0; }
    if(!giac_same(d, f, v)) { giac_why = GIAC_WHY_CHECK; return 0; }
    return tidy(F, v);                              /* GIAC2: checked F, in a tidier form equal to it */
}

cx giac_defint(cx f, int v, cx lo, cx hi)
{
    giac_why = GIAC_WHY_NONE;
    if(!f || cas_error || v < 0 || !lo || !hi) return 0;
    cx val = ask("integrate", f, v, lo, hi);
    if(!val) return 0;
    if(!same_kind(val, f) || !c_free_of(val, v)) { giac_why = GIAC_WHY_KIND; return 0; }
    if(!giac_value_ok(f, v, lo, hi, val)) { giac_why = GIAC_WHY_CHECK; return 0; }
    return val;
}

/* GIAC2: a cubic a x^3 + b x^2 + c x + d (cf[0..3], numbers) with three different real roots, which giac
   gives only as rootof: Viete's trig form, x = -b/(3a) + 2 sqrt(-p/3) cos((theta + 2 pi k)/3), k = 0, 1, 2,
   for the depressed t^3 + p t + q, cos(theta) = (3q/(2p)) sqrt(-3/p); only where theta is a simple multiple
   of pi (m/n pi, n <= 12: the textbook cubics, as x^3-3x+1 and 8x^3-6x-1), else 0 and the decimals stay.
   Radian only: CG100+'s values are in radians, so a cos(2pi/9) shown in Degree would read wrong. The roots
   are checked by the caller as giac's are (each makes the cubic 0, all different, as many as Sturm counts) */
static cx cubic_trig(cx const *cf)
{
    if(cas_angle_unit != 0) return 0;
    int e0 = cas_error;
    char const *w0 = cas_why;
    cx a = cf[3], b = cf[2], c = cf[1], d = cf[0];
    cx p = c_div(c_sub(c_mul(c_int(3), c_mul(a, c)), c_mul(b, b)), c_mul(c_int(3), c_mul(a, a)));
    cx q = c_div(c_add(c_sub(c_mul(c_int(2), c_powi(b, 3)), c_mul(c_int(9), c_mul(a, c_mul(b, c)))),
                       c_mul(c_int(27), c_mul(c_mul(a, a), d))),
                 c_mul(c_int(27), c_powi(a, 3)));
    if(cas_error) { cas_error = e0; cas_why = w0; return 0; }
    double pn = cas_eval(p, NULL), qn = cas_eval(q, NULL);
    if(!(pn < 0) || !(4 * pn * pn * pn + 27 * qn * qn < 0)) return 0;     /* not three different real roots */
    double u = 3 * qn / (2 * pn) * sqrt(-3 / pn);
    if(!(fabs(u) < 1)) return 0;
    double phi = acos(u) / M_PI;                    /* theta / pi, in (0, 1) */
    int m = -1, n;
    for(n = 1; n <= 12; n++) {
        double t = phi * n;
        long r = lround(t);
        if(fabs(t - r) < 1e-9) { m = (int)r; break; }
    }
    if(m < 0) return 0;                             /* theta not a simple multiple of pi: decimals */
    cx A = cas_simplify(c_mul(c_int(2), c_sqrt(c_div(c_neg(p), c_int(3)))));
    cx sh = cas_simplify(c_div(c_neg(b), c_mul(c_int(3), a)));
    cx r[3];
    for(int k = 0; k < 3; k++) {
        int num = m + 2 * k * n, den = 3 * n;       /* the angle (num/den) pi, put in [0, pi]: cos(2pi - t) = cos t */
        if(num > den) num = 2 * den - num;
        r[k] = cas_simplify(c_add(sh, c_mul(A, c_fn(F_COS, c_mul(c_rat(num, den), c_sym(S_PI))))));
    }
    if(cas_error) { cas_error = e0; cas_why = w0; return 0; }
    return c_list(r, 3);
}

/* GIAC2: a polynomial equation in v whose coefficients have other letters (cf[0..deg], deg >= 3), which CG100+
   can't solve: giac's roots (free of v, exact, no i), checked at 8 sets of values for the other letters. At
   each set where the coefficients are numbers and Sturm can count (no repeated root there): every root of
   giac's that is a real number there makes the polynomial 0, and the different real ones are as many as
   Sturm counts. At least 4 such sets, 2 of them with real roots; one set against and the answer is turned
   away. In increasing order where that order is the same at every set where all of them are real (else
   giac's order: x = A against x = 1 depends on A). 0 if not */
static cx solve_letters(cx eq, int v, cx const *cf, int deg)
{
    for(int i = 0; i <= deg; i++)
        if(c_has_float(cf[i]) || !c_free_of(cf[i], S_I)) return 0;
    cx L = ask("solve", eq, v, 0, 0);
    if(!L) return 0;
    int n = c_type(L) == C_LIST ? c_n(L) : -1;
    if(n < 1 || n > PMAX) { giac_why = GIAC_WHY_COUNT; return 0; }
    cx root[PMAX];
    for(int i = 0; i < n; i++) {
        root[i] = c_arg(L, i);
        if(c_has_float(root[i]) || !c_free_of(root[i], S_I) || !c_free_of(root[i], v)) { giac_why = GIAC_WHY_KIND; return 0; }
    }
    static double const vals[8] = { 2.3, 0.37, 5.7, -1.9, -0.61, 13.1, 0.83, -7.3 };
    double sv[S_COUNT], allx[8][PMAX];
    int nall = 0;
    int good = 0, with_roots = 0;
    for(int k = 0; k < 8; k++) {
        for(int t = 0; t < S_COUNT; t++) sv[t] = vals[(k + 3 * t) % 8];     /* each letter its own value */
        sv[v] = NAN;
        double c[PMAX + 1];
        bool numbers = true;
        for(int i = 0; i <= deg; i++) { c[i] = cas_eval(cf[i], sv); if(!isfinite(c[i])) numbers = false; }
        if(!numbers || c[deg] == 0) continue;
        int count = giac_sturm_count(c, deg);
        if(count < 0) continue;                     /* a repeated root at these values: Sturm can't tell */
        double xv[PMAX], x[PMAX];
        int nr = 0;
        bool all_real = true;
        for(int i = 0; i < n; i++) {
            xv[i] = cas_eval(root[i], sv);
            if(isnan(xv[i])) { all_real = false; continue; }    /* not a real number for these values */
            if(!isfinite(xv[i])) { giac_why = GIAC_WHY_CHECK; return 0; }
            double val = 0, scale = 0;
            for(int j = deg; j >= 0; j--) { val = val * xv[i] + c[j]; scale = scale * fabs(xv[i]) + fabs(c[j]); }
            if(fabs(val) > 1e-9 * scale) { giac_why = GIAC_WHY_CHECK; return 0; }
            bool again = false;
            for(int j = 0; j < nr; j++) if(fabs(xv[i] - x[j]) <= 1e-7 * (1 + fabs(xv[i]))) again = true;
            if(!again) x[nr++] = xv[i];
        }
        if(nr != count) { giac_why = GIAC_WHY_COUNT; return 0; }
        good++;
        with_roots += nr > 0;
        if(all_real) memcpy(allx[nall++], xv, sizeof(double) * n);
    }
    if(good < 4 || with_roots < 2) { giac_why = GIAC_WHY_COUNT; return 0; }
    if(nall > 0) {
        int ord[PMAX];                              /* the order at the first set, then the same at every set? */
        for(int i = 0; i < n; i++) ord[i] = i;
        for(int i = 1; i < n; i++)
            for(int j = i; j > 0 && allx[0][ord[j]] < allx[0][ord[j - 1]]; j--) { int t = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = t; }
        bool same = true;
        for(int k = 1; k < nall && same; k++)
            for(int i = 1; i < n; i++) if(allx[k][ord[i]] < allx[k][ord[i - 1]]) same = false;
        if(same) {
            cx sorted[PMAX];
            for(int i = 0; i < n; i++) sorted[i] = root[ord[i]];
            return c_list(sorted, n);
        }
    }
    return c_list(root, n);
}

/* GIAC1: the real roots of a polynomial equation with number coefficients (degree 3 or more), from giac,
   checked: each a real number (exact, no i) that makes the polynomial 0, all different, and as many as
   Sturm's sequence counts. A list in increasing order (empty: no real roots), or 0 */
cx giac_solve_poly(cx eq, int v)
{
    giac_why = GIAC_WHY_NONE;
    if(!eq || cas_error || v < 0) return 0;
    cx p = eq;
    if(c_type(eq) == C_REL) {
        if(c_kind(eq) != R_EQ) return 0;
        p = c_sub(c_arg(eq, 0), c_arg(eq, 1));
    }
    cx cf[PMAX + 1];
    double c[PMAX + 1];
    int e0 = cas_error;
    char const *w0 = cas_why;
    int deg = p && !cas_error ? cas_poly(cas_expand(p), v, cf, PMAX) : -1;
    if(cas_error) { cas_error = e0; cas_why = w0; return 0; }
    if(deg < 3) return 0;
    for(int i = 0; i <= deg; i++) {
        int64_t a, b;
        if(!c_rational(cf[i], &a, &b)) return solve_letters(eq, v, cf, deg);   /* GIAC2: other letters */
        c[i] = (double)a / (double)b;
    }
    int count = giac_sturm_count(c, deg);
    if(count < 0) { giac_why = GIAC_WHY_COUNT; return 0; }
    cx L = ask("solve", eq, v, 0, 0);
    if((!L || c_type(L) != C_LIST || c_n(L) != count) && deg == 3 && count == 3) {
        cx T = cubic_trig(cf);                      /* GIAC2: giac's rootof: the trig form, checked below */
        if(T) { L = T; giac_why = GIAC_WHY_NONE; }
    }
    if(!L) return 0;
    if(c_type(L) != C_LIST || c_n(L) != count || count > PMAX) { giac_why = GIAC_WHY_COUNT; return 0; }
    double x[PMAX];
    cx root[PMAX];
    for(int i = 0; i < count; i++) {
        root[i] = c_arg(L, i);
        if(c_has_float(root[i]) || !c_free_of(root[i], S_I) || !c_free_of(root[i], v)) { giac_why = GIAC_WHY_KIND; return 0; }
        x[i] = cas_eval(root[i], NULL);
        double val = 0, scale = 0;
        for(int k = deg; k >= 0; k--) { val = val * x[i] + c[k]; scale = scale * fabs(x[i]) + fabs(c[k]); }
        if(!isfinite(x[i]) || fabs(val) > 1e-9 * scale) { giac_why = GIAC_WHY_CHECK; return 0; }
        for(int j = 0; j < i; j++)
            if(fabs(x[i] - x[j]) <= 1e-7 * (1 + fabs(x[i]))) { giac_why = GIAC_WHY_CHECK; return 0; }
    }
    for(int i = 1; i < count; i++)                  /* in increasing order, as CG100+ lists roots */
        for(int j = i; j > 0 && x[j] < x[j - 1]; j--) {
            double t = x[j]; x[j] = x[j - 1]; x[j - 1] = t;
            cx u = root[j]; root[j] = root[j - 1]; root[j - 1] = u;
        }
    return c_list(root, count);
}

/* GIAC1: the limit of f as v goes to at (a number or +-infinity) from giac: finite, exact, and f's values on
   both sides close to the point agree with it (giac_limit_ok); 0 if not */
cx giac_limit(cx f, int v, cx at)
{
    giac_why = GIAC_WHY_NONE;
    if(!f || cas_error || v < 0 || !at) return 0;
    double a = cas_eval(at, NULL);
    if(isnan(a)) return 0;
    cx L = ask("limit", f, v, at, 0);
    if(!L) return 0;
    if(!same_kind(L, f) || !c_free_of(L, v) || !c_free_of(L, S_INF) || c_type(L) == C_LIST) { giac_why = GIAC_WHY_KIND; return 0; }
    if(!giac_limit_ok(f, v, a, cas_eval(L, NULL))) { giac_why = GIAC_WHY_CHECK; return 0; }
    return L;
}

/* GIAC1: simplify(a) where CG100+'s own answer r is untidy: giac's form, if it has at most 2/3 of r's nodes (and
   2 fewer), no decimal or i the question hasn't, and equals a at 8 points (giac_same); 0 if not */
cx giac_simplify(cx a, cx r)
{
    giac_why = GIAC_WHY_NONE;
    if(!a || !r || cas_error || c_type(a) == C_REL || c_type(a) == C_LIST) return 0;
    if(cas_angle_unit && number_trig(a)) return 0;      /* sin(30) in Degree: not giac's radians */
    int sr = giac_size(r);
    if(sr < 5) return 0;                                /* already short */
    cx g = ask("simplify", a, -1, 0, 0);
    if(!g) return 0;
    if(!same_kind(g, a) || c_type(g) == C_LIST || c_type(g) == C_REL) { giac_why = GIAC_WHY_KIND; return 0; }
    int sg = giac_size(g);
    if(sg * 3 > sr * 2 || sg + 2 > sr) return 0;       /* not tidier: CG100+'s stays */
    int v = cas_main_symbol(a);
    if(!giac_same(g, a, v >= 0 ? v : S_X)) { giac_why = GIAC_WHY_CHECK; return 0; }
    return g;
}
#else
cx giac_integrate(cx f, int v) { (void)f; (void)v; return 0; }
cx giac_defint(cx f, int v, cx lo, cx hi) { (void)f; (void)v; (void)lo; (void)hi; return 0; }
cx giac_solve_poly(cx eq, int v) { (void)eq; (void)v; return 0; }
cx giac_limit(cx f, int v, cx at) { (void)f; (void)v; (void)at; return 0; }
cx giac_simplify(cx a, cx r) { (void)a; (void)r; return 0; }
#endif

bool giac_ends_ok(cx F, int v, cx lo, cx hi, cx val)
{
    double sv[S_COUNT];
    for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;
    double a = cas_eval(lo, NULL), b = cas_eval(hi, NULL), w = cas_eval(val, NULL);
    sv[v] = b;
    double Fb = cas_eval(F, sv);
    sv[v] = a;
    double Fa = cas_eval(F, sv);
    return isfinite(Fa) && isfinite(Fb) && isfinite(w) && fabs(Fb - Fa - w) <= 1e-7 * (1 + fabs(w));
}

/*--- the Advanced tube's giac(...) -------------------------------------------------------------*/
int giac_line_text(char const *s, char *o, int size)
{
    int n = 0, depth = 0;
    char t[16];
    o[0] = 0;
    /* the text inside giac( ... ): up to its own closing bracket (Calculate may leave it off) */
    int len = 0;
    for(int d = 0; s[len]; len++) {
        if(s[len] == '(') d++;
        else if(s[len] == ')') { if(!d) break; d--; }
    }
    for(int i = 0; i < len; ) {
        char c = s[i];
        if(c >= 'A' && c <= 'Z') {
            int j = i;
            while(j < len && s[j] >= 'A' && s[j] <= 'Z') j++;
            if(j < len && s[j] == '(' && j - i >= 2) {          /* a command: its name in small letters */
                for(int k = i; k < j; k++) { t[0] = (char)(s[k] - 'A' + 'a'); t[1] = 0; n = put(o, n, size, t); }
            }
            else {                                              /* letters: each one CG100+'s, multiplied */
                for(int k = i; k < j; k++) {
                    if(k > i) n = put(o, n, size, "*");
                    sym_giac(s[k] - 'A', t, sizeof t);
                    n = put(o, n, size, t);
                }
            }
            i = j;
            continue;
        }
        if(c == '~') { n = put(o, n, size, "-"); i++; continue; }
        if(c == ']' && i + 1 < len && s[i + 1] == '[') { n = put(o, n, size, "],["); i += 2; continue; }   /* a matrix's rows */
        if(!strncmp(s + i, "theta", 5)) { n = put(o, n, size, "cg_theta"); i += 5; continue; }
        if(!strncmp(s + i, "log(", 4) && (i == 0 || !((s[i-1] >= 'a' && s[i-1] <= 'z')))) { n = put(o, n, size, "log10("); i += 4; continue; }
        if(c == '(') depth++;
        if(c == ')') depth--;
        t[0] = c; t[1] = 0;
        n = put(o, n, size, t);
        i++;
    }
    (void)depth;
    return n;
}

#if HAVE_GIAC
int giac_line(char const *s, char *out, int size)
{
    static char in[600];
    out[0] = 0;
    if(giac_line_text(s, in, sizeof in) < 0 || !in[0]) return GIAC_LINE_SYNTAX;
    giac_cg_limit_ms(0);                     /* Advanced: as long as it takes; AC stops it */
    giac_cg_digits(adv_digits());            /* GIAC2: System > CG100+ > giac Digits */
    int r = gask(in, out, size, 0);
    if(r == GIAC_CG_OK) return GIAC_LINE_OK;
    if(r == GIAC_CG_SYNTAX) return GIAC_LINE_SYNTAX;
    if(r == GIAC_CG_BREAK) return GIAC_LINE_BREAK;
    if(r == GIAC_CG_LONG) snprintf(out, size, "the answer is too long to show");
    return GIAC_LINE_MATH;
}
#else
int giac_line(char const *s, char *out, int size) { (void)s; if(size > 0) out[0] = 0; return GIAC_LINE_MATH; }
#endif
