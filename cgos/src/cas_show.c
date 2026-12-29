/* CG100+: a symbolic result written as Casio's natural display.
   Conventions (as the OS writes its own exact results, extended to letters):
   - a sum in a letter goes in descending powers, the constant last; a sum of
     numbers puts the rational part first and is one fraction: (6+√2)/2;
   - a term is sign, number, roots of numbers (one root per index: √6, not
     √2√3), π, letters and their powers, functions, then bracketed sums;
   - anything to a negative power, and the denominator of the coefficient, go
     under one fraction bar; x^(1/2) is √x, x^(1/n) an n-th root. */
#include "cas.h"
#include "math2d.h"
#include "eval.h"
#include <stdio.h>
#include <string.h>

static cursor_t *C;

static void show(cx a);
static void str(char const *s) { m2_insert_string(C, s); }
static void put_int(int64_t n)
{
    char b[24];
    snprintf(b, sizeof b, "%lld", (long long)n);
    str(b);
}

/* CQ1: ln 2 + ln 5 is written ln(10), (ln 3 - ln 2)/2 as ln(3/2)/2: the logs
   of whole numbers in one sum that share everything else become one log,
   shown through a stand-in symbol */
#define LN_SYM (S_F0 + 14)
static int64_t ln_p, ln_q;
static bool ln_busy;

static bool ln_term(cx t, cx *coef, cx *rest, int64_t *arg)
{
    int n = c_type(t) == C_MUL ? c_n(t) : 1;
    for(int i = 0; i < n; i++) {
        cx f = c_type(t) == C_MUL ? c_arg(t, i) : t;
        if(c_type(f) != C_FN || c_kind(f) != F_LN || !c_integer(c_arg(f, 0), arg) || *arg < 2) continue;
        cx r = c_div(t, f);
        *coef = c_int(1); *rest = r;
        if(c_type(r) == C_NUM) { *coef = r; *rest = c_int(1); }
        else if(c_type(r) == C_MUL && c_type(c_arg(r, 0)) == C_NUM) { *coef = c_arg(r, 0); *rest = c_div(r, *coef); }
        return true;
    }
    return false;
}

/* the sum a with its like logs as one (0: nothing to join); sets ln_p, ln_q */
static cx ln_joined(cx a)
{
    int n = c_n(a), first = -1, cnt = 0;
    if(n > 24) return 0;
    cx coef[24], rest[24];
    int64_t arg[24], K[24], D = 1, g = 0, p, q;
    bool in[24];
    for(int i = 0; i < n; i++) {
        in[i] = ln_term(c_arg(a, i), &coef[i], &rest[i], &arg[i]);
        if(in[i] && first < 0) first = i;
    }
    if(first < 0) return 0;
    {   /* WA1: a number beside ln(a)/ln(b) is k ln(b)/ln(b): 1 + ln 3/ln 2 shows as ln 6/ln 2 */
        cx r0 = rest[first], L;
        int64_t b, e;
        if(c_type(r0) == C_POW && c_integer(c_arg(r0, 1), &e) && e == -1 && c_type(L = c_arg(r0, 0)) == C_FN && c_kind(L) == F_LN
           && c_integer(c_arg(L, 0), &b) && b > 1)
            for(int i = 0; i < n; i++)
                if(!in[i] && c_type(c_arg(a, i)) == C_NUM) { in[i] = true; coef[i] = c_arg(a, i); rest[i] = r0; arg[i] = b; }
    }
    for(int i = 0; i < n; i++) {
        in[i] = in[i] && c_cmp(rest[i], rest[first]) == 0;
        if(!in[i]) continue;
        cnt++;
        if(!c_rational(coef[i], &p, &q) || !q) return 0;
        int64_t x = D, y = q;
        while(y) { int64_t m = x % y; x = y; y = m; }
        if(D / x > 1000 / q) return 0;
        D = D / x * q;
    }
    if(cnt < 2) return 0;
    for(int i = 0; i < n; i++) {
        if(!in[i]) continue;
        c_rational(coef[i], &p, &q);
        if(__builtin_mul_overflow(p, D / q, &K[i])) return 0;
        int64_t x = g, y = K[i] < 0 ? -K[i] : K[i];
        while(y) { int64_t m = x % y; x = y; y = m; }
        g = x;
    }
    if(!g) return 0;                /* V200CRASH: every coefficient 0: it divided by it */
    int64_t P = 1, Q = 1;
    for(int i = 0; i < n; i++) {
        if(!in[i]) continue;
        int64_t k = K[i] / g, *w = k > 0 ? &P : &Q;
        if(k < 0) k = -k;
        if(k > 40) return 0;
        for(int j = 0; j < k; j++) { if(*w > 1000000000 / arg[i]) return 0; *w *= arg[i]; }
    }
    int sign = 1;
    if(P == 1) { sign = -1; P = Q; Q = 1; }
    { int64_t x = P, y = Q; while(y) { int64_t m = x % y; x = y; y = m; } P /= x; Q /= x; }
    if(P == 1 && Q == 1) return 0;
    cx sum = c_mul(c_rat(sign * g, D), c_mul(c_sym(LN_SYM), rest[first]));
    for(int i = 0; i < n; i++) if(!in[i]) sum = c_add(sum, c_arg(a, i));
    ln_p = P; ln_q = Q;
    return sum;
}

extern bool cas_show_lower;
bool cas_row_lower;                     /* CRITCALCFIX (cas.h) */
static void put_sym(int s)
{
    static char const *const names[S_F0 - 26] = {
        "\x90", "\xE6\x47", "r", "\xE6\x4F", "e", "\x7F\x50", "\x7F\x53", "C", "A", "B", "D", "n" };
    if(s == LN_SYM && ln_p) {                   /* CQ1: the one log a sum of logs was put into (put_sum) */
        m2_insert_char(C, TOK_LN);
        if(ln_q == 1) put_int(ln_p);
        else { m2_insert_frac(C); put_int(ln_p); m2_right(C); put_int(ln_q); m2_right(C); }
        str(")");
        return;
    }
    if(s >= S_F0) { str(cas_slot_name[s - S_F0] ? cas_slot_name[s - S_F0] : "?"); return; }
    /* UX4: the Formula Solver: G typed for g is shown as g (X stays: x is a letter of its own) */
    if(s < 26 && cas_row_lower) { char t[2] = { cas_letter(s), 0 }; str(t); }
    else if(s < 26) { char t[2] = { (char)((cas_show_lower && s != 'X' - 'A' ? 'a' : 'A') + s), 0 }; str(t); }
    else str(names[s - 26]);
}
bool cas_show_lower;
bool cas_show_asis;                     /* NOV0FIX3 (cas.h) */
bool cas_show_posfirst;                 /* PFIX1: Show That's Working: a sum leads with a positive term (21-θ, not -θ+21) */
bool cas_show_work;                     /* PFIX1: a Working row: a fraction's bottom leads with a positive term, -60/(r²-r) is 60/(r-r²) */
static bool in_den;                     /* PFIX1: showing a fraction's bottom (cas_show_work) */
bool cas_show_tidy;                     /* UX9: a setup form's Result: e^(-x)(A cos x+B sin x), not (A cos x+B sin x)/e^x; sqrt(4-x^2), not sqrt(-x^2+4) */
static bool in_root;                    /* UX9: showing what is under a root (cas_show_tidy) */
static bool lt_num(cx a) { return c_type(a) == C_NUM || c_type(a) == C_FLT; }
bool cas_show_fsign;                    /* HOMES3: a negative decimal factor in a term gives the term its sign */
bool cas_show_paren;            /* HOMES2: lists as (1, 2, 3) (the Equation / Vector setups' Working) */

static bool is_sym(cx a, int s) { return c_type(a) == C_SYM && c_kind(a) == s; }

/* Degree of a term in the symbol s (0 if it is not a power of s times other things) */
static int degree(cx t, int s)
{
    int64_t n;
    if(is_sym(t, s)) return 1;
    if(c_type(t) == C_POW && is_sym(c_arg(t, 0), s) && c_integer(c_arg(t, 1), &n)) return n > 1000000 ? 1000000 : n < -1000000 ? -1000000 : (int)n;    /* (only its order: V200CRASH) */
    if(c_type(t) == C_MUL) {
        int d = 0;
        for(int i = 0; i < c_n(t); i++) d += degree(c_arg(t, i), s);
        return d;
    }
    return 0;
}

/* The letter a sum is ordered by: x, then theta, then the first of A-Z, r */
static int main_symbol(cx a)
{
    static int8_t const order[] = { S_X, S_THETA, 19 /* T */, 23 /* X */, 24 /* Y */, 25 /* Z */ };
    for(unsigned i = 0; i < sizeof order; i++) if(!c_free_of(a, order[i])) return order[i];
    for(int s = 0; s < 26; s++) if(!c_free_of(a, s)) return s;
    if(!c_free_of(a, S_R)) return S_R;
    if(!c_free_of(a, S_N)) return S_N;
    if(!c_free_of(a, S_F0 + 14)) return S_F0 + 14;     /* PFIX3: x-sub-n of an iteration's Working (cas_tools.c) */
    return -1;
}

/* t = sign * (p/q) * factors */
static int split(cx t, int *sign, int64_t *p, int64_t *q, cx *f, int max)
{
    int n = 0;
    *sign = 1; *p = 1; *q = 1;
    if(c_type(t) == C_NUM) c_rational(t, p, q);
    else if(c_type(t) == C_MUL) {
        int i = 0;
        if(c_type(c_arg(t, 0)) == C_NUM) { c_rational(c_arg(t, 0), p, q); i = 1; }
        for(; i < c_n(t) && n < max; i++) f[n++] = c_arg(t, i);
    }
    else f[n++] = t;
    if(*p < 0) { *sign = -1; *p = (int64_t)-(uint64_t)*p; }
    return n;
}

static bool neg_exponent(cx e)
{
    int64_t p, q;
    if(c_rational(e, &p, &q)) return p < 0;
    if(!c_free_of(e, S_I)) return false;                /* e^(-i theta) stays a power */
    if(c_type(e) == C_MUL && c_rational(c_arg(e, 0), &p, &q)) return p < 0;
    return false;
}

bool (*cas_float_text)(double v, char *out, int size);     /* V110MATHS1: a form's answers in Casio's Fix or Sci; NULL: 10 digits */
static void put_float(double v)
{
    char b[40], *e;
    if(cas_float_text && cas_float_text(v < 0 ? -v : v, b, sizeof b)) { if(v < 0) str("\x87"); str(b); return; }
    ev_num_text(v < 0 ? -v : v, 10, '-', b, sizeof b);
    if(v < 0) str("\x87");
    if((e = strchr(b, 'E'))) {
        *e++ = 0;
        str(b);
        str("\xE6\xF4\xE6\xF5");
        m2_insert_template(C, IT_POW);
        if(*e == '-') { str("\x87"); e++; }
        str(e);
        m2_right(C);
    }
    else str(b);
}

static void put_fn(cx a)
{
    static char const *const names[F_COUNT] = { NULL, NULL, NULL, NULL, NULL, NULL, "sinh(", "cosh(", "tanh(",
        "sinh\xe5\xca(", "cosh\xe5\xca(", "tanh\xe5\xca(", NULL, NULL, NULL };
    static uint16_t const toks[F_COUNT] = { TOK_SIN, TOK_COS, TOK_TAN, TOK_ASIN, TOK_ACOS, TOK_ATAN, 0, 0, 0, 0, 0, 0, TOK_LN, 0, 0 };
    int f = c_kind(a);
    if(f == F_FACT) {                       /* UX8: k!, (k+1)! */
        cx u = c_arg(a, 0);
        bool br = c_type(u) != C_SYM;
        if(br) str("(");
        show(u);
        str(br ? ")!" : "!");
        return;
    }
    if(f == F_ABS) {
        m2_insert_template(C, IT_ABS);
        show(c_arg(a, 0));
        m2_right(C);
        return;
    }
    if(toks[f]) m2_insert_char(C, toks[f]);
    else str(names[f]);
    show(c_arg(a, 0));
    str(")");
}

/* Does this need brackets as the base of a power? */
static bool plain_base(cx b)
{
    int64_t p, q;
    if(c_type(b) == C_SYM || c_type(b) == C_FN) return true;
    return c_rational(b, &p, &q) && q == 1 && p >= 0;
}

static void put_pow(cx b, cx e)
{
    int64_t p, q, bp, bq;
    if(c_rational(e, &p, &q) && p > 0 && q > 1 && !(cas_show_asis && c_type(b) == C_NUM)) {
        /* a root; a number under it takes the power inside: 2^(2/3) is the cube root of 4 */
        cx inside = b;
        bool whole = false;
        if(p > 1) {
            if(c_rational(b, &bp, &bq) && bq == 1 && bp > 0 && bp < 100 && p < 6) inside = c_powi(b, (int)p);
            else whole = true;
        }
        if(!whole) {
            if(q == 2) m2_insert_sqrt(C);
            else { m2_insert_template(C, IT_NROOT); put_int(q); m2_right(C); }
            bool was = in_root;
            in_root = cas_show_tidy;
            show(inside);
            in_root = was;
            m2_right(C);
            return;
        }
    }
    bool in = ((cas_edx && cas_edx()) || (cas_gcse && cas_gcse())) && c_type(b) == C_FN && c_type(c_arg(b, 0)) != C_SYM && (c_kind(b) == F_SIN || c_kind(b) == F_COS || c_kind(b) == F_TAN);
    if(plain_base(b) && !in) show(b);
    else { str("("); show(b); str(")"); }
    m2_insert_template(C, IT_POW);
    show(e);
    m2_right(C);
}

static void put_factor(cx f)
{
    switch(c_type(f)) {
    case C_SYM: put_sym(c_kind(f)); break;
    case C_POW: put_pow(c_arg(f, 0), c_arg(f, 1)); break;
    case C_FN: put_fn(f); break;
    case C_FLT: put_float(c_float(f)); break;
    case C_NUM: {                           /* (a line not tidied yet, 3 × 1/50: the bottom was left out) */
        int64_t p, q;
        c_rational(f, &p, &q);
        if(p < 0) str("(-");
        if(q != 1) { m2_insert_frac(C); put_int(p < 0 ? -p : p); m2_right(C); put_int(q); m2_right(C); } else put_int(p < 0 ? -p : p);
        if(p < 0) str(")");
        break; }
    default:
        if(c_type(f) == C_ADD && !ln_busy) {            /* CQ1: logs that join into one need no brackets */
            cx j = ln_joined(f);
            if(j && c_type(j) != C_ADD) { ln_busy = true; show(j); ln_busy = false; ln_p = 0; break; }
        }
        str("("); show(f); str(")"); break;
    }
}

/* Where a factor goes in a product: roots of numbers, pi, e and its powers,
   letters and their powers, i, functions, the rest */
static int rank(cx f)
{
    cx b = (c_type(f) == C_POW) ? c_arg(f, 0) : f;
    if(c_type(f) == C_POW && c_type(b) == C_NUM) return 0;
    if(c_type(f) == C_FLT) return 0;                /* UX4: a decimal leads, 4.123105626cos(x+75.96), not cos(...)4.12 */
    if(c_type(b) == C_SYM) {
        int s = c_kind(b);
        /* 2pi x, 6xe^(3x), 2xi: e alone sits with pi, e to a power after the letters */
        return s == S_PI ? 1 : s == S_E ? (c_type(f) == C_POW ? 3 : 1) : s == S_I ? 4 : 2;
    }
    if(c_type(b) == C_FN) return 5;
    return 6;
}

/* V1TRIG: sec, cosec, tan and cot of one argument, the powers a term's sin and cos make (put_term) */
typedef struct { cx u; int8_t sec, cosec, tan, cot; } recip_t;
#define RT_MAX 4
/* cas_show_recip (cas.h, defined in cas.c): 1/cos²x is sec²x, sin x/cos²x is sec x tan x */
static void put_recip_one(char const *name, uint16_t tok, cx u, int pw)
{
    if(!pw) return;
    /* EDXCALC: the square on the function, not on the angle: (sec(x/2)) squared (Edexcel's 9MA0/01 Jun24 Q3b: "M1A0") */
    bool in = pw > 1 && cas_edx && cas_edx() && c_type(u) != C_SYM;
    if(in) str("(");
    if(tok) m2_insert_char(C, tok);
    else str(name);
    show(u);
    str(")");
    if(in) str(")");
    if(pw > 1) { m2_insert_template(C, IT_POW); put_int(pw); m2_right(C); }
}
static void put_recips(recip_t const *rt, int nrt)
{
    for(int i = 0; i < nrt; i++) {
        put_recip_one("sec(", 0, rt[i].u, rt[i].sec);
        put_recip_one("cosec(", 0, rt[i].u, rt[i].cosec);
        put_recip_one(NULL, TOK_TAN, rt[i].u, rt[i].tan);
        put_recip_one("cot(", 0, rt[i].u, rt[i].cot);
    }
}
/* V1TRIG: the term's sin, cos and tan factors as sec, cosec, tan and cot where every one of them goes
   (sin^a cos^b of one argument: tan^a sec^(-b-a), cot^b cosec^(-a-b), or sec^-b cosec^-a); f keeps the rest.
   false (f untouched) when one of them would stay a sin or cos, or a power is not whole */
static bool recip_split(cx *f, int *n, recip_t *rt, int *nrt)
{
    int a[RT_MAX] = { 0 }, b[RT_MAX] = { 0 }, ng = 0;
    cx u[RT_MAX];
    bool any_neg = false, trig[24] = { 0 };
    for(int i = 0; i < *n && i < 24; i++) {
        cx x = f[i], base = x;
        int64_t e = 1;
        if(c_type(x) == C_POW) { base = c_arg(x, 0); if(c_type(base) != C_FN) continue; if(!c_integer(c_arg(x, 1), &e)) { if(c_kind(base) <= F_TAN) return false; continue; } }
        if(c_type(base) != C_FN) continue;
        int k = c_kind(base);
        if(k != F_SIN && k != F_COS && k != F_TAN) continue;
        cx arg = c_arg(base, 0);
        int g = 0;
        while(g < ng && c_cmp(u[g], arg)) g++;
        if(g == ng) { if(ng == RT_MAX) return false; u[ng++] = arg; }
        if(k == F_SIN) a[g] += (int)e;
        else if(k == F_COS) b[g] += (int)e;
        else { a[g] += (int)e; b[g] -= (int)e; }
        if(k != F_TAN && e < 0) any_neg = true;
        trig[i] = true;
    }
    if(!any_neg) return false;
    for(int g = 0; g < ng; g++) {
        recip_t r = { u[g], 0, 0, 0, 0 };
        if(b[g] < 0 && a[g] >= 0 && a[g] <= -b[g]) { r.tan = a[g]; r.sec = -b[g] - a[g]; }
        else if(a[g] < 0 && b[g] >= 0 && b[g] <= -a[g]) { r.cot = b[g]; r.cosec = -a[g] - b[g]; }
        else if(a[g] < 0 && b[g] < 0) { r.sec = -b[g]; r.cosec = -a[g]; }
        else return false;
        if(r.sec > 9 || r.cosec > 9 || r.tan > 9 || r.cot > 9) return false;
        rt[g] = r;
    }
    *nrt = ng;
    int m = 0;
    for(int i = 0; i < *n; i++) if(i >= 24 || !trig[i]) f[m++] = f[i];
    *n = m;
    return true;
}

/* k times the factors (all with positive exponents), side by side; V1TRIG: rt's sec, cosec... first among the functions */
static void put_product_rt(int64_t k, cx *f, int n, recip_t const *rt, int nrt);
static void put_product(int64_t k, cx *f, int n) { put_product_rt(k, f, n, NULL, 0); }
static void put_product_rt(int64_t k, cx *f, int n, recip_t const *rt, int nrt)
{
    int64_t p, q, bp, bq;
    if(k != 1 || (n == 0 && nrt == 0)) put_int(k);
    /* EDXALG: a number put in for a letter (as is): 9 x 1/9 and 3 x (-5), not 91 (its bottom lost) and 3-5 */
    for(int i = 0, any = k != 1; i < n; i++) {
        if(c_type(f[i]) != C_NUM || !c_rational(f[i], &p, &q)) continue;
        if(!any && p == 1 && q == 1 && n > 1) { for(int j = i; j + 1 < n; j++) f[j] = f[j + 1]; n--; i--; any = 0; continue; }     /* cos(pi /2), not cos(1pi /2) */
        if(any) str("\xa9");
        any = 1;
        if(p < 0) str("(\x87");
        if(q != 1) { m2_insert_frac(C); put_int(p < 0 ? -p : p); m2_right(C); put_int(q); m2_right(C); }
        else put_int(p < 0 ? -p : p);
        if(p < 0) str(")");
        for(int j = i; j + 1 < n; j++) f[j] = f[j + 1];
        n--; i--;
    }
    /* NOV0FIX3: 2×9^(5/2), not 29^(5/2); V1SOLVE2: always (3×2^(2t) read as 32^(2t), Parametric Curve's
       dy/dx), but not before a root of a number (3√2) */
    if(k != 1 && (n || nrt)) {
        for(int i = 0; i < n; i++)
            if(c_type(f[i]) == C_NUM) { str("\xa9"); break; }
            else if(c_type(f[i]) == C_POW && c_type(c_arg(f[i], 0)) == C_NUM
               && !(c_rational(c_arg(f[i], 1), &p, &q) && p == 1 && q == 2 && !cas_show_asis)) { str("\xa9"); break; }
    }
    /* square roots of numbers: one root of their product */
    int64_t rad = 1;
    for(int i = 0; i < n; i++)
        if(c_type(f[i]) == C_POW && c_rational(c_arg(f[i], 0), &bp, &bq) && c_rational(c_arg(f[i], 1), &p, &q)
           && p == 1 && q == 2 && bq == 1 && rad < 1000000 && !__builtin_mul_overflow(rad, bp, &p)) { rad = p; f[i] = 0; }
    if(rad > 1) { m2_insert_sqrt(C); put_int(rad); m2_right(C); }
    /* and so are cube roots and on, when there are two or more: 2x the cube root of 15, not of 3 times of 5 */
    for(int ix = 3; ix <= 6 && !cas_show_asis; ix++) {
        int64_t in = 1;
        int m = 0;
        for(int pass = 0; pass < 2; pass++)
            for(int i = 0; i < n; i++) {
                if(!f[i] || c_type(f[i]) != C_POW || !c_rational(c_arg(f[i], 0), &bp, &bq) || !c_rational(c_arg(f[i], 1), &p, &q)
                   || q != ix || p < 1 || p >= q || bq != 1 || bp < 2 || bp > 1000) continue;
                if(pass) { if(m >= 2 && in < 1000000000) f[i] = 0; continue; }
                for(int j = 0; j < p && in < 1000000000; j++) in *= bp;
                m++;
            }
        if(m < 2 || in >= 1000000000) continue;
        m2_insert_template(C, IT_NROOT); put_int(ix); m2_right(C);
        put_int(in);
        m2_right(C);
    }
    for(int r = 0; r <= 6; r++) {
        if(r == 5) put_recips(rt, nrt);
        for(int i = 0; i < n; i++)
            if(f[i] && rank(f[i]) == r) {
                /* EDXCALC: 8×4.5 as substituted, not 84.5 (a fraction or whole number: above) */
                if(c_type(f[i]) == C_FLT && k != 1) str("\xa9");
                put_factor(f[i]);
            }
    }
}

bool cas_show_logb;
/* PFIX4: ln of a whole number, or a sum of them (ln 10 = ln 2 + ln 5): that number, else 0 */
static int64_t ln_whole(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) == F_LN) { int64_t b; return c_integer(c_arg(a, 0), &b) && b >= 2 ? b : 0; }
    if(c_type(a) != C_ADD) return 0;
    int64_t m = 1;
    for(int i = 0; i < c_n(a); i++) { int64_t b = ln_whole(c_arg(a, i)); if(!b || m > 100000) return 0; m *= b; }
    return m;
}

/* V101INDEX: Answer Form Index (Calculate's Settings > Answer Form; cas.h): a term's letters under a fraction bar are
   written as negative indices instead, so nothing stacks: 1/x² is x⁻², 3/(2x³) is (3/2)x⁻³, 1/√x is x^(-1/2),
   (x+1)/(x-1)² is (x+1)(x-1)⁻², a fraction inside a bracket, a root or an index the same. Only the display: the
   tree (and so the value, Ans and the Working's maths) is the one Standard shows. A bottom with no letter (ln 2, π,
   a whole number) stays the term's number part: a small fraction in front, as numbers are shown in Standard. */
bool cas_show_index;
bool (*cas_index_on)(void);
static bool ix_letter(cx a)              /* a letter anywhere: not π, e, i or ∞ (numbers in a bottom) */
{
    if(c_type(a) == C_SYM) { int s = c_kind(a); return s != S_PI && s != S_E && s != S_I && s != S_INF; }
    for(int i = 0; i < c_n(a); i++) if(ix_letter(c_arg(a, i))) return true;
    return false;
}
/* true when the term was written in index form (f: its factors; num/den as put_term split them) */
static bool put_term_index(int64_t p, int64_t q, cx *f, int n, recip_t const *rt, int nrt)
{
    cx nf[n + 1], lf[n + 1], df[n + 1];      /* number part's top, its bottom; the factors with a letter */
    int nnf = 0, nlf = 0, ndf = 0, nneg = 0;
    for(int i = 0; i < n; i++) {
        bool neg = c_type(f[i]) == C_POW && neg_exponent(c_arg(f[i], 1));
        if(ix_letter(f[i])) { lf[nlf++] = f[i]; nneg += neg; }
        else if(neg) df[ndf++] = c_pow(c_arg(f[i], 0), c_neg(c_arg(f[i], 1)));
        else nf[nnf++] = f[i];
    }
    if(!nneg) return false;                 /* nothing with a letter under the bar: as Standard */
    if(q != 1 || ndf) {
        /* the number part, a small fraction in front: (3/2)x⁻³, (√3/2)x⁻¹, (1/ln 2)x⁻¹ */
        m2_insert_frac(C);
        put_product(p, nf, nnf);
        m2_right(C);
        put_product(q, df, ndf);
        m2_right(C);
        put_product_rt(1, lf, nlf, rt, nrt);
        return true;
    }
    /* a whole number in front (2(x+1)(x-1)⁻², 3×2⁻ˣ): what was on top first, in Casio's order, then what was under
       the bar, as negative indices in the same order: (x+1)(x-1)⁻², (1-ln x)x⁻², not x⁻²(1-ln x) */
    cx top[n + 1], neg[n + 1];
    int nt = 0, nn = 0;
    for(int i = 0; i < nnf; i++) top[nt++] = nf[i];
    for(int i = 0; i < nlf; i++) {
        if(c_type(lf[i]) == C_POW && neg_exponent(c_arg(lf[i], 1))) neg[nn++] = lf[i];
        else top[nt++] = lf[i];
    }
    if(!nt && !nrt) { put_product(p, neg, nn); return true; }      /* (3×2⁻ˣ: put_product's ×) */
    put_product_rt(p, top, nt, rt, nrt);
    for(int i = 0; i < nn; i++)          /* x×2⁻ˣ, not x2⁻ˣ (a number's power after a letter) */
        if(c_type(c_arg(neg[i], 0)) == C_NUM) { str("\xa9"); break; }
    put_product(1, neg, nn);
    return true;
}

/* V101INDEX: Index only where it is not taller than the fraction it replaces ("shorter or flatter"): √x/(x+1)²'s
   derivative stays one fraction rather than become (1/2)x^(-1/2)(1-x)(x+1)⁻², whose stacked index beside a stacked
   1/2 stands taller. Each term is drawn both ways aside and measured (the terms inside it are then drawn in Index
   without measuring again) */
static void put_term_plain(int64_t p, int64_t q, cx *f, int n, recip_t const *rt, int nrt);
static bool ix_measuring;
static int term_height(int64_t p, int64_t q, cx *f, int n, recip_t const *rt, int nrt, bool index)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return -1;
    cursor_t c = { e, 0 }, *was = C;
    C = &c;
    bool ix = cas_show_index;
    cas_show_index = index;
    if(index) put_term_index(p, q, f, n, rt, nrt);
    else put_term_plain(p, q, f, n, rt, nrt);
    cas_show_index = ix;
    C = was;
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    m2_free(e);
    return up + down;
}
static bool put_term_index_flat(int64_t p, int64_t q, cx *f, int n, recip_t const *rt, int nrt)
{
    bool any = false;
    for(int i = 0; i < n && !any; i++)
        any = c_type(f[i]) == C_POW && neg_exponent(c_arg(f[i], 1)) && ix_letter(f[i]);
    if(!any) return false;
    if(!ix_measuring) {
        ix_measuring = true;
        int hi = term_height(p, q, f, n, rt, nrt, true), hs = term_height(p, q, f, n, rt, nrt, false);
        ix_measuring = false;
        if(hi < 0 || hs < 0 || hi > hs) return false;
    }
    return put_term_index(p, q, f, n, rt, nrt);
}

/* One term without its sign */
static void put_term(int64_t p, int64_t q, cx *f, int n)
{
    if(cas_show_logb && q == 1 && n == 2) {
        /* PFIX4: ln a / ln b as log_b a (log a when b is 10) */
        for(int k = 0; k < 2; k++) {
            cx d = f[k], l = f[1 - k];
            int64_t b;
            /* V101WORK: a letter base too (log_a x: 7357/3 Jun18 Q7) */
            cx lb = c_type(d) == C_POW ? c_arg(d, 0) : 0;
            bool letter = lb && c_type(lb) == C_FN && c_kind(lb) == F_LN && c_type(c_arg(lb, 0)) == C_SYM && c_kind(c_arg(lb, 0)) < 26;
            if(c_type(d) != C_POW || !c_is(c_arg(d, 1), -1) || !(letter || (b = ln_whole(c_arg(d, 0))))) continue;
            if(c_type(l) != C_FN || c_kind(l) != F_LN) continue;
            if(p != 1) put_int(p);
            if(!letter && b == 10) { m2_insert_char(C, TOK_LOG); show(c_arg(l, 0)); str(")"); return; }
            m2_insert_template(C, IT_LOGB);
            if(letter) show(c_arg(lb, 0)); else put_int(b);
            m2_right(C);
            show(c_arg(l, 0));
            m2_right(C);
            return;
        }
    }
    recip_t rt[RT_MAX];
    int nrt = 0;
    cx g[n + 1];
    memcpy(g, f, n * sizeof *f);
    if(cas_show_recip && recip_split(g, &n, rt, &nrt)) f = g;     /* V1TRIG */
    if(cas_show_index && put_term_index_flat(p, q, f, n, rt, nrt)) return;      /* V101INDEX */
    put_term_plain(p, q, f, n, rt, nrt);
}

/* the term as a fraction: what has a negative power under the bar (Standard) */
static void put_term_plain(int64_t p, int64_t q, cx *f, int n, recip_t const *rt, int nrt)
{
    cx num[n + 1], den[n + 1];
    int nn = 0, nd = 0;
    for(int i = 0; i < n; i++) {
        if(c_type(f[i]) == C_POW && neg_exponent(c_arg(f[i], 1))
           && !((cas_show_posfirst || cas_show_tidy) && c_type(c_arg(f[i], 0)) == C_SYM && c_kind(c_arg(f[i], 0)) == S_E && !lt_num(c_arg(f[i], 1))))   /* PFIX1: Ae^(-kt) as typed (UX9: in every form's Result) */
            den[nd++] = c_pow(c_arg(f[i], 0), c_neg(c_arg(f[i], 1)));
        else num[nn++] = f[i];
    }
    if(q == 1 && nd == 0) { put_product_rt(p, num, nn, rt, nrt); return; }
    m2_insert_frac(C);
    if(p == 1 && nn == 1 && nrt == 0 && c_type(num[0]) == C_ADD) show(num[0]);     /* and alone on top */
    else put_product_rt(p, num, nn, rt, nrt);
    m2_right(C);
    if(q == 1 && nd == 1 && c_type(den[0]) == C_ADD) { bool was = in_den; in_den = cas_show_work; show(den[0]); in_den = was; }    /* a sum alone under the bar: no brackets */
    else put_product(q, den, nd);
    m2_right(C);
}

static void put_signed_term(cx t, bool first)
{
    int sign, n;
    int64_t p, q;
    cx f[24];
    if(c_type(t) == C_FLT) {
        double v = c_float(t);
        if(!first) str(v < 0 ? "-" : "+");
        else if(v < 0) str("\x87");
        put_float(v < 0 ? -v : v);
        return;
    }
    n = split(t, &sign, &p, &q, f, 24);
    if(cas_show_work && sign < 0 && q == 1) {
        /* PFIX1: -60/(r²-r) is 60/(r-r²): the sign into a bottom that has a negative term */
        int di = -1, nden = 0;
        for(int i = 0; i < n; i++)
            if(c_type(f[i]) == C_POW && neg_exponent(c_arg(f[i], 1))) { nden++; if(c_type(c_arg(f[i], 0)) == C_ADD && c_is(c_arg(f[i], 1), -1)) di = i; }
        if(nden == 1 && di >= 0) {
            cx b = c_arg(f[di], 0);
            bool negterm = false;
            for(int i = 0; i < c_n(b); i++) {
                int sg;
                int64_t p_, q_;
                cx f_[24];
                split(c_arg(b, i), &sg, &p_, &q_, f_, 24);
                if(sg < 0) negterm = true;
            }
            int e0 = cas_error;
            cx nb = negterm ? cas_expand(c_neg(b)) : 0;
            if(nb && !cas_error && c_type(nb) == C_ADD) { f[di] = c_pow(nb, c_int(-1)); sign = 1; }
            cas_error = e0;
        }
    }
    for(int i = 0; i < n && cas_show_fsign; i++)      /* HOMES3: -2.5e^x, not +-2.5e^x */
        if(c_type(f[i]) == C_FLT && c_float(f[i]) < 0) { f[i] = c_flt(-c_float(f[i])); sign = -sign; }
    if(n == 1 && c_type(f[0]) == C_ADD && p == 1 && q == 1) {
        /* a bracketed sum standing alone as a term */
        if(!first) str(sign < 0 ? "-" : "+");
        else if(sign < 0) str("\x87");
        str("("); show(f[0]); str(")");
        return;
    }
    if(cas_show_recip && sign < 0 && n == 1 && c_type(f[0]) == C_FN && c_kind(f[0]) == F_LN) {
        /* V1TRIG: -ln|cos u| is ln|sec u| (the integral of tan u as printed) */
        cx in = c_arg(f[0], 0);
        bool ab = c_type(in) == C_FN && c_kind(in) == F_ABS;
        cx cs = ab ? c_arg(in, 0) : in;
        if(c_type(cs) == C_FN && c_kind(cs) == F_COS) {
            if(!first) str("+");
            if(q != 1) m2_insert_frac(C);
            if(p != 1) put_int(p);
            m2_insert_char(C, TOK_LN);
            if(ab) m2_insert_template(C, IT_ABS);
            str("sec(");
            show(c_arg(cs, 0));
            str(")");
            if(ab) m2_right(C);
            str(")");
            if(q != 1) { m2_right(C); put_int(q); m2_right(C); }
            return;
        }
    }
    if(!first) str(sign < 0 ? "-" : "+");
    else if(sign < 0) str("\x87");
    put_term(p, q, f, n);
}

bool cas_show_kfirst;               /* NOV1FIX3: the next sum shown has its constant first (7+√17cos(t+α)) */
/* V1TRIG: the power of K in term t (K, K^n or a product with one of them and the rest free of K's letter), -1: not so */
static int kernel_pow(cx t, cx K)
{
    int64_t e;
    if(!c_cmp(t, K)) return 1;
    if(c_type(t) == C_POW && !c_cmp(c_arg(t, 0), K) && c_integer(c_arg(t, 1), &e) && e > 0 && e < 50) return (int)e;
    if(c_type(t) == C_MUL) {
        int p = 0;
        for(int i = 0; i < c_n(t); i++) {
            int q = kernel_pow(c_arg(t, i), K);
            if(q > 0) { if(p) return -1; p = q; }
        }
        return p;
    }
    return 0;
}
/* V1TRIG: the one sin, cos or tan of s that every term of the sum a is a whole power of (or free of s), else 0 */
static cx one_kernel(cx a, int s)
{
    cx K = 0;
    int nk = 0;
    for(int i = 0; i < c_n(a); i++) {
        cx t = c_arg(a, i);
        if(c_free_of(t, s)) continue;
        int nf = c_type(t) == C_MUL ? c_n(t) : 1;
        for(int j = 0; j < nf; j++) {
            cx x = c_type(t) == C_MUL ? c_arg(t, j) : t, b = c_type(x) == C_POW ? c_arg(x, 0) : x;
            if(c_free_of(x, s)) continue;
            if(c_type(b) != C_FN || (c_kind(b) != F_SIN && c_kind(b) != F_COS && c_kind(b) != F_TAN)) return 0;
            if(!K) K = b;
            else if(c_cmp(K, b)) return 0;
            int64_t e;
            if(c_type(x) == C_POW && (!c_integer(c_arg(x, 1), &e) || e <= 0)) return 0;
        }
        nk++;
    }
    return nk >= 2 ? K : 0;
}
static void put_sum(cx a)
{
    bool kfirst = cas_show_kfirst;
    cas_show_kfirst = false;
    if(!ln_busy) {
        cx j = ln_joined(a);
        if(j) { ln_busy = true; show(j); ln_busy = false; ln_p = 0; return; }
    }
    int n = c_n(a), s = main_symbol(a);
    cx t[n];
    int key[n];
    cx K = s >= 0 && !cas_show_ascending ? one_kernel(a, s) : 0;
    if(K) {                                         /* V1TRIG: only when the highest power is a + term (sin x - sin³x/3 stays) */
        int top = -1, hp = -1;
        for(int i = 0; i < n; i++) { int p = kernel_pow(c_arg(a, i), K); if(p > hp) { hp = p; top = i; } }
        int sg;
        int64_t p_, q_;
        cx f_[24];
        if(top >= 0) split(c_arg(a, top), &sg, &p_, &q_, f_, 24);
        if(top < 0 || sg < 0) K = 0;
    }
    for(int i = 0; i < n; i++) {
        t[i] = c_arg(a, i);
        key[i] = (s >= 0) ? -degree(t[i], s) : (c_type(t[i]) == C_NUM ? -1 : !c_free_of(t[i], S_I) ? 1 : 0);   /* UX9: sqrt3+i, not i+sqrt3 */
        if(K) key[i] = -kernel_pow(t[i], K);          /* V1TRIG: 3sin²x+4sin x-4, in descending powers of the one function */
        if(s >= 0 && c_free_of(t[i], s)) key[i] = 1000 + (c_type(t[i]) == C_NUM ? 1 : 0);   /* constants last */
        if(cas_show_ascending && s >= 0) key[i] = c_free_of(t[i], s) ? -1000 : degree(t[i], s);   /* series: 1+3x+3x^2 */
        if(kfirst && s >= 0 && c_free_of(t[i], s)) key[i] = -1000;
        int sg;
        int64_t p_, q_;
        cx f_[24];
        split(t[i], &sg, &p_, &q_, f_, 24);
        key[i] = 2 * key[i] + (sg < 0);                /* same degree: positive terms first (x ln x - x) */
        if(cas_show_recip) {                           /* V1TRIG: sec u + tan u, cosec u + cot u: the sec or cosec first */
            cx tt = t[i];
            bool sc = c_type(tt) == C_POW && c_is(c_arg(tt, 1), -1) && c_type(c_arg(tt, 0)) == C_FN
                      && (c_kind(c_arg(tt, 0)) == F_SIN || c_kind(c_arg(tt, 0)) == F_COS);
            key[i] = 2 * key[i] + !sc;
        }
    }
    for(int i = 1; i < n; i++) {                       /* stable sort by key */
        cx tt = t[i]; int k = key[i], j = i;
        while(j > 0 && key[j - 1] > k) { t[j] = t[j - 1]; key[j] = key[j - 1]; j--; }
        t[j] = tt; key[j] = k;
    }
    if(s >= 0 && n >= 2) {
        /* b^2-4ac rather than -4ac+b^2: when the terms are not all powers of
           one letter, a positive term leads */
        bool poly = true;
        for(int i = 0; i < n; i++) {
            cx c[2];
            if(cas_poly(t[i], s, c, 1) < 0 && degree(t[i], s) == 0) poly = false;
            for(int k = 0; k < 26; k++) if(k != s && !c_free_of(t[i], k)) poly = false;
        }
        int sign0, signi;
        int64_t p, q;
        cx f[24];
        split(t[0], &sign0, &p, &q, f, 24);
        if(!poly && sign0 < 0)
            for(int i = 1; i < n; i++) {
                int nf = split(t[i], &signi, &p, &q, f, 24);
                bool plain = true;            /* letters and their whole powers only: b^2, not a root */
                for(int k = 0; k < nf; k++) {
                    int64_t e;
                    if(!(c_type(f[k]) == C_SYM || (c_type(f[k]) == C_POW && c_type(c_arg(f[k], 0)) == C_SYM && c_integer(c_arg(f[k], 1), &e)))) plain = false;
                }
                if(signi > 0 && plain) { cx tt = t[i]; memmove(t + 1, t, i * sizeof *t); t[0] = tt; break; }
            }
    }
    if((cas_show_posfirst || in_den || in_root) && n >= 2) {
        /* PFIX1: a positive term leads (Show That's Working; a fraction's bottom in any Working) */
        int sg;
        int64_t p_, q_;
        cx f_[24];
        split(t[0], &sg, &p_, &q_, f_, 24);
        if(sg < 0)
            for(int i = 1; i < n; i++) {
                split(t[i], &sg, &p_, &q_, f_, 24);
                if(sg > 0) { cx tt = t[i]; memmove(t + 1, t, i * sizeof *t); t[0] = tt; break; }
            }
    }
    if(s < 0 && !cas_show_asis) {
        /* numbers only: one fraction over the common denominator */
        int64_t D = 1, p, q;
        int sign;
        cx f[24];
        bool ok = true;
        for(int i = 0; i < n; i++) {
            if(c_type(t[i]) == C_FLT) { ok = false; break; }
            int nf = split(t[i], &sign, &p, &q, f, 24);
            for(int j = 0; j < nf; j++) if(c_type(f[j]) == C_POW && neg_exponent(c_arg(f[j], 1))) ok = false;
            int64_t g = D, b = q;
            while(b) { int64_t r = g % b; g = b; b = r; }
            if(D / g > 1000000 / q) ok = false; else D = D / g * q;
        }
        if(ok && D > 1) {
            cx scaled = c_mul(a, c_int(D));
            m2_insert_frac(C);
            show(scaled);
            m2_right(C);
            put_int(D);
            m2_right(C);
            return;
        }
    }
    for(int i = 0; i < n; i++) put_signed_term(t[i], i == 0);
}

static void show(cx a)
{
    static char const *const rel[6] = { "=", "<", ">", "\x10", "\x12", "\x11" };
    switch(c_type(a)) {
    case C_ADD: put_sum(a); break;
    case C_REL:
        show(c_arg(a, 0));
        str(rel[c_kind(a)]);
        show(c_arg(a, 1));
        break;
    case C_LIST:
        if(cas_show_paren) {
            /* HOMES2: a vector (1, 2, 3); solutions k=2, k=-2 without brackets */
            bool rels = true;
            for(int i = 0; i < c_n(a); i++) if(c_type(c_arg(a, i)) != C_REL) rels = false;
            if(!rels) str("(");
            for(int i = 0; i < c_n(a); i++) { if(i) str(", "); show(c_arg(a, i)); }
            if(!rels) str(")");
            break;
        }
        str("{");
        for(int i = 0; i < c_n(a); i++) { if(i) str(","); show(c_arg(a, i)); }
        str("}");
        break;
    default: put_signed_term(a, true); break;
    }
}

/* V1TRIG: with cas_show_recip, a product with a bracket and a sin or cos power written out term by term when every
   term is then in sec, cosec, tan, cot: (x sin x + cos x)/cos²x is x sec x tan x + sec x (the product rule's form) */
static bool has_neg_trig(cx *f, int n)
{
    for(int i = 0; i < n; i++)
        if(c_type(f[i]) == C_POW && c_type(c_arg(f[i], 0)) == C_FN && (c_kind(c_arg(f[i], 0)) == F_SIN || c_kind(c_arg(f[i], 0)) == F_COS)
           && neg_exponent(c_arg(f[i], 1))) return true;
    return false;
}
static cx recip_tidy(cx a)
{
    int sign, n;
    int64_t p, q;
    cx f[24];
    if(c_type(a) != C_MUL) return a;
    n = split(a, &sign, &p, &q, f, 24);
    bool sum = false;
    for(int i = 0; i < n; i++) if(c_type(f[i]) == C_ADD) sum = true;
    if(!sum || !has_neg_trig(f, n)) return a;
    /* the bottom that is not sin or cos (x² of (x sec²x - tan x)/x²) stays one bottom */
    cx D = c_int(1);
    for(int i = 0; i < n; i++)
        if(c_type(f[i]) == C_POW && neg_exponent(c_arg(f[i], 1))
           && !(c_type(c_arg(f[i], 0)) == C_FN && (c_kind(c_arg(f[i], 0)) == F_SIN || c_kind(c_arg(f[i], 0)) == F_COS)))
            D = c_mul(D, c_pow(c_arg(f[i], 0), c_neg(c_arg(f[i], 1))));
    int e0 = cas_error;
    cx e = cas_expand(c_mul(a, D));
    if(cas_error || !e || c_type(e) != C_ADD || c_n(e) > 4) { cas_error = e0; return a; }
    for(int i = 0; i < c_n(e); i++) {
        recip_t rt[RT_MAX];
        int nrt, m = split(c_arg(e, i), &sign, &p, &q, f, 24);
        if(has_neg_trig(f, m) && !recip_split(f, &m, rt, &nrt)) return a;
        for(int k = 0; k < m; k++) if(c_type(f[k]) == C_POW && neg_exponent(c_arg(f[k], 1))) return a;   /* nothing left under a bar */
    }
    if(c_is(D, 1)) return e;
    cx r = c_mul(e, c_pow(D, c_int(-1)));
    if(cas_error || !r || c_type(r) != C_MUL) { cas_error = e0; return a; }
    return r;
}

void cas_show(cx a, expr_t *out)
{
    cursor_t c = { out, 0 };
    m2_clear(out);
    C = &c;
    if(cas_show_recip) a = recip_tidy(a);       /* V1TRIG */
    bool ix = cas_show_index;
    if(cas_index_on && cas_index_on()) cas_show_index = true;     /* V101INDEX: the setting (with + on) */
    show(a);
    cas_show_index = ix;
}
