/* CG100+: Calculate's evaluator, exact where Casio is exact.

   Values: a double, plus (when exact) up to EV_TERMS terms p/q x sqrt(s) x
   pi^k with s square-free and k 0 or 1. Integers, fraction templates, roots,
   pi and trig at multiples of pi/12 (15 degrees) stay exact; decimals, e,
   ln/log and anything that does not fit fall back to the double.

   Display rules found on the real OS 02.20 (scrape, Calculate/type/...):
   - results with a root or pi are shown exactly: 2√2, 5√3/6, (6+√2)/2,
     (7/12)π (a fraction followed by π);
   - a rational result is a fraction only if the line used a fraction
     template, a root or pi (½+⅓ = ⅚, sin(π÷6) = ½); otherwise a decimal
     (7÷4 = 1.75, 1÷3+1÷6 = 0.5, log₉3 = 0.5); a decimal point in the line
     makes the result a decimal (0.1+0.2 = 0.3);
   - √ of a negative number: Non-Real ERROR; overflow, ÷0: Math ERROR.
   Decimals: Norm1, 10 significant digits; 0.01 <= |x| < 10^10 plain,
   otherwise mantissa ×10 and a superscript exponent of at least two digits
   (E6FC E6FD/E6FE, then E5C0-E5C9). */
#include "eval.h"
#include "cost.h"
#include "osfont.h"
#include "matrix.h"
#include "fn_list.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif

/* CX1 (fn_cplx.c): complex powers, logs and |z|, a complex answer's exact parts, this line's own form */
value_t cx_pow(value_t a, value_t b);
value_t cx_ln(value_t a, bool ten);
value_t cx_abs(value_t a);
value_t cx_exact(double x);
extern int cx_form;                     /* 1 >a+bi, 2 >r<theta, 3 >DMS; 0: the Complex Mode setting */

int ev_angle = ANGLE_RAD;
int ev_complex;
char const *ev_reason;          /* why the last line failed (+ mode shows it) */
value_t ev_vars[29];
/* letters.h: while ev_letters() reads a line, the variables it read from the memory (bits as ev_vars); a function's
   own variable (\xe5\x51, Seq(, \xe6\xbb, d/dx, FMin() is bound and is not one of them */
static bool lt_on;
static uint32_t lt_read, lt_bound;
uint32_t ev_bind(int var) { uint32_t was = lt_bound; if(var >= 0) lt_bound |= 1u << var; return was; }
void ev_unbind(uint32_t was) { lt_bound = was; }
value_t ev_ans;

static char const *p;
static int err;
static bool saw_decimal;     /* a decimal point was typed */
static bool saw_exact;       /* a fraction template, root or pi was typed */
static bool force_exact;     /* FORMAT: show the standard (exact) form whatever was typed */
static bool frac_flip;       /* FORMAT a b/c <-> d/c: not the Fraction Result setting's form */

#define LIM 1000000000000000LL   /* 10^15: beyond this, exact parts give up */

//--- Exact arithmetic ------------------------------------------------------------

static bool ovf;
static int64_t gcd64(int64_t a, int64_t b)
{
    /* NB1: unsigned, so -INT64_MIN is not undefined; a gcd of 2^63 (INT64_MIN with 0 or itself) does not fit:
       ovf, as an overflowing product, and the value falls back to its double */
    uint64_t x = a < 0 ? 0 - (uint64_t)a : (uint64_t)a, y = b < 0 ? 0 - (uint64_t)b : (uint64_t)b;
    while(y) { uint64_t t = x % y; x = y; y = t; }
    if(x > (uint64_t)INT64_MAX) { ovf = true; return 1; }
    return (int64_t)x;
}

static bool small(int64_t v) { return v > -LIM && v < LIM; }

/* Checked 64-bit products and sums: an overflow sets ovf, and the next
   norm() refuses (the value then falls back to its double) (ovf is declared above gcd64) */
static int64_t M(int64_t a, int64_t b)
{
    int64_t r;
    if(__builtin_mul_overflow(a, b, &r)) { ovf = true; return 0; }
    return r;
}
static int64_t A(int64_t a, int64_t b)
{
    int64_t r;
    if(__builtin_add_overflow(a, b, &r)) { ovf = true; return 0; }
    return r;
}

/* p/q in lowest terms with q > 0; false if too big */
static bool norm(int64_t pp, int64_t qq, int64_t *p_, int64_t *q_)
{
    if(ovf) { ovf = false; return false; }
    if(qq == 0) return false;
    if(qq < 0) { pp = -pp; qq = -qq; }
    int64_t a = gcd64(pp, qq);
    if(a > 1) { pp /= a; qq /= a; }
    if(!small(pp) || !small(qq)) return false;
    *p_ = pp; *q_ = qq;
    return true;
}

static value_t inexact(double d)
{
    value_t v; v.dec = 0;
    memset(&v, 0, sizeof v);
    v.d = d;
    return v;
}

static value_t rational(int64_t num, int64_t den)
{
    value_t v = inexact((double)num / (double)den);
    v.exact = true;
    if(num == 0) return v;
    v.n = 1;
    v.t[0].s = 1;
    if(!norm(num, den, &v.t[0].p, &v.t[0].q)) return inexact(v.d);
    return v;
}

static value_t pi_value(void)
{
    value_t v = rational(1, 1);
    v.t[0].pi = 1;
    v.d = M_PI;
    return v;
}

static double term_d(ev_term_t const *t)
{
    return (double)t->p / (double)t->q * sqrt((double)t->s) * (t->pi ? M_PI : 1);
}

/* Add term t into v (merging like terms); false if there is no room */
static bool add_term(value_t *v, ev_term_t t)
{
    if(t.p == 0) return true;
    for(int i = 0; i < v->n; i++) {
        if(v->t[i].s == t.s && v->t[i].pi == t.pi) {
            int64_t pp = A(M(v->t[i].p, t.q), M(t.p, v->t[i].q));
            int64_t qq = M(v->t[i].q, t.q);
            if(!norm(pp, qq, &v->t[i].p, &v->t[i].q)) return false;
            if(v->t[i].p == 0) {
                memmove(&v->t[i], &v->t[i + 1], (v->n - i - 1) * sizeof *v->t);
                v->n--;
            }
            return true;
        }
    }
    if(v->n == EV_TERMS) return false;
    v->t[v->n++] = t;
    return true;
}

static value_t cplx(double re, double im)
{
    value_t v = inexact(re);
    v.im = im;
    return v;
}

static value_t v_add(value_t a, value_t b)
{
    if(a.kind == EVK_LIST || b.kind == EVK_LIST) return lst_op('+', a, b);       /* LST1 */
    if(a.kind || b.kind) return mat_add(a, b);
    value_t r = inexact(a.d + b.d);
    if(a.im || b.im) return cplx(a.d + b.d, a.im + b.im);
    if(!a.exact || !b.exact) return r;
    r = a;
    r.d = a.d + b.d;
    for(int i = 0; i < b.n; i++)
        if(!add_term(&r, b.t[i])) return inexact(a.d + b.d);
    return r;
}

static value_t v_neg(value_t a)
{
    if(a.kind == EVK_LIST) return lst_op('*', a, rational(-1, 1));              /* LST1 */
    if(a.kind) return mat_neg(a);
    a.d = -a.d;
    a.im = -a.im;
    for(int i = 0; i < a.n; i++) a.t[i].p = -a.t[i].p;
    return a;
}

static value_t v_sub(value_t a, value_t b) { return v_add(a, v_neg(b)); }

/* s1 * s2 = k^2 * s, s square-free */
static bool sqrt_mul(int64_t s1, int64_t s2, int64_t *k, int32_t *s)
{
    int64_t n = M(s1, s2);
    if(ovf) { ovf = false; return false; }
    if(n > 100000000 || n < 0) return false;
    int64_t m = n, kk = 1;
    for(int64_t f = 2; f * f <= m; f++)
        while(m % (f * f) == 0) { m /= f * f; kk *= f; }
    *k = kk; *s = (int32_t)m;
    return true;
}

static value_t v_mul(value_t a, value_t b)
{
    if(a.kind == EVK_LIST || b.kind == EVK_LIST) return lst_op('*', a, b);       /* LST1 */
    if(a.kind || b.kind) return mat_mul(a, b);
    if(a.im || b.im) return cplx(a.d * b.d - a.im * b.im, a.d * b.im + a.im * b.d);
    value_t r = inexact(a.d * b.d);
    if(!a.exact || !b.exact) return r;
    value_t x = rational(0, 1);
    x.d = a.d * b.d;
    for(int i = 0; i < a.n; i++)
        for(int j = 0; j < b.n; j++) {
            ev_term_t t;
            int64_t k;
            if(a.t[i].pi + b.t[j].pi > 1) return r;
            if(!sqrt_mul(a.t[i].s, b.t[j].s, &k, &t.s)) return r;
            t.pi = a.t[i].pi + b.t[j].pi;
            if(!norm(M(M(a.t[i].p, b.t[j].p), k), M(a.t[i].q, b.t[j].q), &t.p, &t.q))
                return r;
            if(!add_term(&x, t)) return r;
        }
    return x;
}

/* 1/b: one term, or two root terms without pi (by the conjugate) */
static value_t v_inv(value_t b)
{
    value_t r = inexact(1 / b.d);
    if(!b.exact) return r;
    if(b.n == 1 && !b.t[0].pi) {
        value_t x = rational(0, 1);
        ev_term_t t = { 0, 0, b.t[0].s, 0 };
        if(!norm(b.t[0].q, M(b.t[0].p, b.t[0].s), &t.p, &t.q)) return r;
        add_term(&x, t);
        x.d = 1 / b.d;
        return x;
    }
    if(b.n == 2 && !b.t[0].pi && !b.t[1].pi) {
        /* 1/(u + v) = (u - v)/(u^2 - v^2), with u^2 and v^2 rational */
        value_t conj = b;
        conj.t[1].p = -conj.t[1].p;
        conj.d = term_d(&conj.t[0]) + term_d(&conj.t[1]);
        value_t den = v_mul(b, conj);
        if(!den.exact || den.n != 1 || den.t[0].s != 1) return r;
        value_t x = v_mul(conj, rational(den.t[0].q, den.t[0].p));
        x.d = 1 / b.d;
        return x;
    }
    return r;
}

static bool is_zero(value_t v) { return v.exact ? v.n == 0 : (v.d == 0 && v.im == 0); }

static value_t v_div(value_t a, value_t b)
{
    if(a.kind == EVK_LIST || b.kind == EVK_LIST) return lst_op('/', a, b);       /* LST1 */
    if(a.kind || b.kind) return mat_div(a, b);
    if(err) return inexact(0);                  /* CX1: the first error stands (OS: (4-5)÷√(-2) is Non-Real ERROR) */
    if(is_zero(b)) { err = EV_MATH, ev_reason = "You divided by zero"; return inexact(0); }
    if(a.im || b.im) {
        double den = b.d * b.d + b.im * b.im;
        return cplx((a.d * b.d + a.im * b.im) / den, (a.im * b.d - a.d * b.im) / den);
    }
    value_t r = v_mul(a, v_inv(b));
    r.d = a.d / b.d;
    if(!r.exact) r = inexact(a.d / b.d);
    return r;
}

static bool is_rational(value_t v, int64_t *num, int64_t *den)
{
    if(!v.exact) return false;
    if(v.n == 0) { *num = 0; *den = 1; return true; }
    if(v.n != 1 || v.t[0].s != 1 || v.t[0].pi) return false;
    *num = v.t[0].p; *den = v.t[0].q;
    return true;
}

/* Exact integer k-th root of n >= 0, or -1 */
static int64_t iroot(int64_t n, int k)
{
    if(n < 0) return -1;
    int64_t r = (int64_t)llround(pow((double)n, 1.0 / k));
    for(int64_t c = r - 1; c <= r + 1; c++) {
        if(c < 0) continue;
        int64_t x = 1;
        bool big = false;
        for(int i = 0; i < k && x <= n; i++) {
            if(__builtin_mul_overflow(x, c, &x)) { big = true; break; }
        }
        if(!big && x == n) return c;
    }
    return -1;
}

/* sqrt of a rational: k/q sqrt(s) */
static value_t v_sqrt(value_t a)
{
    if(a.kind) return mat_bad();
    if(a.im) {
        /* principal root of a complex number */
        double r = sqrt(a.d * a.d + a.im * a.im), re = sqrt((r + a.d) / 2), im = sqrt((r - a.d) / 2);
        return cplx(re, a.im < 0 ? -im : im);
    }
    if(a.d < 0) {
        if(ev_complex) return cplx(0, sqrt(-a.d));
        err = EV_NONREAL, ev_reason = "Square root of a negative number";
        return inexact(0);
    }
    int64_t num, den;
    if(is_rational(a, &num, &den)) {
        if(num == 0) return rational(0, 1);
        int64_t k;
        int32_t s;
        /* sqrt(num/den) = sqrt(num * den) / den */
        if(sqrt_mul(num, den, &k, &s)) {
            value_t x = rational(0, 1);
            ev_term_t t = { 0, 0, s, 0 };
            if(norm(k, den, &t.p, &t.q)) {
                add_term(&x, t);
                x.d = sqrt(a.d);
                return x;
            }
        }
    }
    return inexact(sqrt(a.d));
}

static value_t v_pow(value_t a, value_t b)
{
    if(a.kind == EVK_LIST || b.kind == EVK_LIST) return lst_op('^', a, b);       /* LST1 */
    if(a.kind || b.kind) return mat_pow(a, b);
    if(err) return inexact(0);                  /* CX1: the first error stands (OS) */
    int64_t en, ed;
    if(a.im && is_rational(b, &en, &ed) && ed == 1 && en >= -64 && en <= 64) {
        value_t r = cplx(1, 0), base = a;
        if(en < 0) { base = v_div(cplx(1, 0), a); en = -en; }
        for(int64_t i = 0; i < en; i++) r = v_mul(r, base);
        return r;
    }
    if(a.im || b.im || (ev_complex && a.d < 0 && b.d != floor(b.d))) return cx_pow(a, b);     /* CX1: principal value */
    double d = pow(a.d, b.d);
    if(fabs(d) >= 1e100 && isfinite(a.d) && isfinite(b.d)) { err = EV_MATH, ev_reason = "The answer is 10^100 or more"; return inexact(0); }   /* WA1: 5/e^(e^8) is not 0 (the OS: past 10^100 mid-way is Math ERROR) */
    if(is_zero(a) && b.d < 0) { err = EV_MATH, ev_reason = "Zero to a negative power"; return inexact(0); }
    if(is_zero(a) && !b.im && b.d == 0) { err = EV_MATH, ev_reason = "0 to the power 0 has no value"; return inexact(0); }   /* as the OS */
    if(is_rational(b, &en, &ed) && a.exact) {
        if(ed == 1 && en >= -64 && en <= 64) {
            value_t r = rational(1, 1), base = en < 0 ? v_inv(a) : a;
            for(int64_t i = 0; i < (en < 0 ? -en : en) && r.exact; i++) r = v_mul(r, base);
            r.d = d;
            if(r.exact) return r;
        }
        int64_t an, ad;
        if(ed > 1 && ed <= 16 && is_rational(a, &an, &ad) && an >= 0) {
            int64_t rn = iroot(an, (int)ed), rd = iroot(ad, (int)ed);
            if(rn >= 0 && rd > 0) {
                value_t root = rational(rn, rd);
                value_t r = v_pow(root, rational(en, 1));
                r.d = d;
                return r;
            }
        }
    }
    if(a.d < 0 && b.d != floor(b.d)) {
        /* (-8)^(1/3): an odd root of a negative number is real */
        double rr = 1 / b.d;
        if(fabs(rr - round(rr)) < 1e-9 && fmod(fabs(round(rr)), 2) == 1) return inexact(-pow(-a.d, b.d));
        err = EV_NONREAL, ev_reason = "Even root of a negative number";
        return inexact(0);
    }
    return inexact(d);
}

//--- Trigonometry ------------------------------------------------------------------

/* The angle as a multiple of pi (exact), or false */
static bool angle_in_pi(value_t x, int64_t *num, int64_t *den)
{
    if(!x.exact) return false;
    if(x.n == 0) { *num = 0; *den = 1; return true; }
    if(x.n != 1 || x.t[0].s != 1) return false;
    if(ev_angle == ANGLE_RAD) {
        if(!x.t[0].pi) return false;
        *num = x.t[0].p; *den = x.t[0].q;
        return true;
    }
    if(x.t[0].pi) return false;
    return norm(x.t[0].p, M(x.t[0].q, ev_angle == ANGLE_DEG ? 180 : 200), num, den);
}

static value_t surd(int64_t p, int64_t q, int s)
{
    value_t v = rational(0, 1);
    ev_term_t t = { 0, 0, s, 0 };
    norm(p, q, &t.p, &t.q);
    add_term(&v, t);
    v.d = term_d(&t);
    return v;
}

/* sin(k pi/12), k = 0..6 */
static value_t sin12(int k)
{
    switch(k) {
    case 0: return rational(0, 1);
    case 1: return v_sub(surd(1, 4, 6), surd(1, 4, 2));      /* (√6-√2)/4 */
    case 2: return rational(1, 2);
    case 3: return surd(1, 2, 2);
    case 4: return surd(1, 2, 3);
    case 5: return v_add(surd(1, 4, 6), surd(1, 4, 2));
    default: return rational(1, 1);
    }
}

static value_t trig(int fn, value_t x)
{
    double r = (ev_angle == ANGLE_DEG) ? x.d * M_PI / 180 : (ev_angle == ANGLE_GRA) ? x.d * M_PI / 200 : x.d;
    double d = fn == 0 ? sin(r) : fn == 1 ? cos(r) : tan(r);
    int64_t num, den;
    if(angle_in_pi(x, &num, &den) && (12 % den == 0)) {
        int k = (int)(((num * (12 / den)) % 24 + 24) % 24);       /* angle = k pi/12 */
        int ks = k, kc = (k + 6) % 24;                            /* cos = sin(angle + pi/2) */
        value_t s, c;
        int a = ks % 12, sign = ks < 12 ? 1 : -1;
        s = sin12(a <= 6 ? a : 12 - a);
        if(sign < 0) s = v_neg(s);
        a = kc % 12; sign = kc < 12 ? 1 : -1;
        c = sin12(a <= 6 ? a : 12 - a);
        if(sign < 0) c = v_neg(c);
        if(fn == 0) { s.d = d; return s; }
        if(fn == 1) { c.d = d; return c; }
        if(is_zero(c)) { err = EV_MATH, ev_reason = "tan is undefined here (90\x9c + 180\x9cn)"; return inexact(0); }
        value_t t = v_div(s, c);
        t.d = d;
        return t;
    }
    if(fn == 2 && fabs(cos(r)) < 1e-15) { err = EV_MATH, ev_reason = "tan is undefined here (90\x9c + 180\x9cn)"; return inexact(0); }
    return inexact(d);
}

/* asin/acos/atan: exact when the answer is a multiple of 15 degrees */
/* NB1: outside -1..1 is Non-Real ERROR, as the OS (sin\xe5\xca 3, cos\xe5\xca 3) */
static value_t atrig(int fn, value_t x)
{
    if(fn < 2 && (x.d < -1 || x.d > 1)) { err = EV_NONREAL, ev_reason = "sin\xe5\xca/cos\xe5\xca need a value from -1 to 1"; return inexact(0); }
    double r = fn == 0 ? asin(x.d) : fn == 1 ? acos(x.d) : atan(x.d);
    double k = r / M_PI * 12;
    value_t out; out.dec = 0;
    if(x.exact && fabs(k - round(k)) < 1e-9) {
        int64_t kk = llround(k);
        if(ev_angle == ANGLE_RAD) { out = v_mul(rational(kk, 12), pi_value()); }
        else out = rational(kk * (ev_angle == ANGLE_DEG ? 15 : 50) / (ev_angle == ANGLE_DEG ? 1 : 3),
                            ev_angle == ANGLE_DEG ? 1 : 1);
    }
    else out = inexact(r);
    double conv = ev_angle == ANGLE_DEG ? 180 / M_PI : ev_angle == ANGLE_GRA ? 200 / M_PI : 1;
    out.d = r * conv;
    if(ev_angle == ANGLE_GRA && x.exact) out = inexact(out.d);
    return out;
}

//--- Extensions ------------------------------------------------------------------

#define EXT_MAX 192
static struct { char const *name; uint8_t len, min, max, kind, level; void *fn; } ext[EXT_MAX];
static int next_ext;
static bool ext_ready;
enum { X_FN, X_INFIX, X_POSTFIX };

static void ext_add(char const *name, int kind, int level, int min, int max, void *fn)
{
    if(next_ext == EXT_MAX) return;
    ext[next_ext].name = name; ext[next_ext].len = (uint8_t)strlen(name);
    ext[next_ext].kind = kind; ext[next_ext].level = level;
    ext[next_ext].min = min; ext[next_ext].max = max; ext[next_ext].fn = fn;
    next_ext++;
}
void ev_register(char const *name, int min_args, int max_args, ev_fn_t fn) { ext_add(name, X_FN, 0, min_args, max_args, (void *)fn); }
void ev_register_infix(char const *token, int level, value_t (*fn)(value_t, value_t)) { ext_add(token, X_INFIX, level, 2, 2, (void *)fn); }
void ev_register_postfix(char const *token, value_t (*fn)(value_t)) { ext_add(token, X_POSTFIX, 3, 1, 1, (void *)fn); }

/* The longest registered name of this kind (and level) that the text at p starts with, or -1 */
static int ext_find(int kind, int level)
{
    int best = -1;
    /* speed: most characters start no name at all (map of the first bytes,
       made again when a name is added) */
    static uint8_t first[32];
    static int first_n;
    if(first_n != next_ext) {
        memset(first, 0, sizeof first);
        for(int i = 0; i < next_ext; i++) first[(uint8_t)ext[i].name[0] >> 3] |= 1 << (ext[i].name[0] & 7);
        first_n = next_ext;
    }
    if(!((first[(uint8_t)*p >> 3] >> (*p & 7)) & 1)) return -1;
    for(int i = 0; i < next_ext; i++)
        if(ext[i].kind == kind && (kind != X_INFIX || ext[i].level == level) && *p == ext[i].name[0] && !strncmp(p, ext[i].name, ext[i].len)
           && (best < 0 || ext[i].len > ext[best].len))
            best = i;
    return best;
}

value_t ev_real(double d) { return inexact(d); }
value_t ev_frac(int64_t num, int64_t den) { return rational(num, den); }
value_t ev_fail(int code, char const *reason) { if(!err) { err = code; ev_reason = reason; } return inexact(0); }
bool ev_whole(value_t v, int64_t *n) { int64_t d; return is_rational(v, n, &d) && d == 1; }
int ev_error(void) { return err; }
value_t ev_add(value_t a, value_t b) { return v_add(a, b); }
value_t ev_sub(value_t a, value_t b) { return v_sub(a, b); }
value_t ev_mul(value_t a, value_t b) { return v_mul(a, b); }
value_t ev_div(value_t a, value_t b) { return v_div(a, b); }
value_t ev_pow(value_t a, value_t b) { return v_pow(a, b); }
value_t ev_sqrt(value_t a) { return v_sqrt(a); }
void ev_want_exact(void) { saw_exact = true; }

//--- Parser ------------------------------------------------------------------------

static value_t expr(void);

/* HIST1: where the evaluator was when the error came up (the cursor goes there after the popup).
   inner: the error is the value's own (a function, a root), not an operator's between two values */
static char const *ev_err_p;
static bool ev_err_inner;
/* V200STOP: the outermost sum, product, integral or derivative going round: a stop leaves the cursor before what it works out, as Casio's */
static char const *ev_loop;
/* AC or SHIFT AC while someone waits (busy.c work_stop; the host harnesses have none) */
extern uint8_t work_on __attribute__((weak));
bool work_look(void) __attribute__((weak));
#ifndef __sh__
#define STOPPED() (work_look && work_on && work_look())
#else
#define STOPPED() (work_on && work_look())
#endif
bool ev_stopped(void) { return STOPPED(); }
static value_t stopped(void)
{
    if(!err && !ev_err_p) { ev_err_p = ev_loop; ev_err_inner = false; }
    return ev_fail(EV_STOP, NULL);
}
#define LOOP_IN(f) char const *loop_was = ev_loop; if(!ev_loop) ev_loop = (f)
#define LOOP_OUT() ev_loop = loop_was
#define ERR_AT(in) do { if(err && !ev_err_p) { ev_err_p = p; ev_err_inner = (in); } } while(0)
int ev_error_at(char const *ascii, bool *inner)
{
    if(!ev_err_p || ev_err_p < ascii || ev_err_p > ascii + strlen(ascii)) return -1;
    *inner = ev_err_inner;
    return (int)(ev_err_p - ascii);
}

static int var_index(char const *s, int *len)
{
    if(*s >= 'A' && *s <= 'Z') { *len = 1; return *s - 'A'; }
    if(!strncmp(s, "theta", 5)) { *len = 5; return 27; }
    if(*s == 'x') { *len = 1; return 26; }
    if(*s == 'r') { *len = 1; return 28; }
    return -1;
}

static value_t number(void)
{
    int64_t ip = 0;
    double v = 0, scale = 1;
    int any = 0, dot = 0, digits = 0;
    while((*p >= '0' && *p <= '9') || *p == '.') {
        if(*p == '.') {
            if(dot) { err = EV_SYNTAX, ev_reason = "A number has two decimal points"; return inexact(0); }
            dot = 1;
        }
        else if(dot) { scale /= 10; v += (*p - '0') * scale; }
        else { v = v * 10 + (*p - '0'); if(digits++ < 15) ip = ip * 10 + (*p - '0'); }
        any = 1;
        p++;
    }
    if(!any) { err = EV_SYNTAX, ev_reason = "Something is missing here"; return inexact(0); }
    if(dot) { saw_decimal = true; return inexact(v); }
    if(digits > 15) return inexact(v);
    return rational(ip, 1);
}

/* LST1: a function given a list is worked out again for each element: ev_again() hands the
   element's values to the function's own code through args() */
static value_t const *inject;
static int ninject;

static int args(value_t *v, int max)
{
    int n = 0;
    if(inject) { n = ninject < max ? ninject : max; memcpy(v, inject, n * sizeof *v); inject = NULL; return n; }
    while(!err) {
        if(n >= max) { err = EV_SYNTAX, ev_reason = "Too many values for this function"; return n; }
        v[n++] = expr();
        if(*p == ',') { p++; continue; }
        break;
    }
    if(*p == ')') p++;
    return n;
}

/* UX3: skip the first argument of ∫, d/dx or Σ (the function of x). It is parsed by working it
   out, but with x's stored value (often 0) ln x or 1/x gives Math ERROR there although the
   function is never worked out at that x (real OS: ∫₁³ x ln x dx = 2.943755299 with x = 0). So a
   Math or Non-Real error while skipping is dropped and the text is skipped up to the comma. */
static void skip_fn(char const *f)
{
    int e0 = err;
    char const *r0 = ev_reason;
    expr();
    if(!err || err == EV_SYNTAX || e0) return;
    if(err == EV_STOP) return;
    err = e0, ev_reason = r0;
    int depth = 0;
    for(p = f; *p; p++) {
        if(*p == '(' || *p == '[' || *p == '{') depth++;
        else if((*p == ')' || *p == ']' || *p == '}') && depth-- == 0) break;
        else if(*p == ',' && depth == 0) break;
    }
}

/* Evaluate the expression starting at f with x = t (for ∫, d/dx, Σ) */
static double eval_at(char const *f, double t)
{
    char const *save = p;
    value_t old = ev_vars[26];
    uint32_t bound = ev_bind(26);
    ev_vars[26] = inexact(t);
    p = f;
    value_t v = expr();
    p = save;
    ev_vars[26] = old;
    ev_unbind(bound);
    return v.d;
}

/* UX3: ∫ by adaptive Gauss-Kronrod (7-point Gauss inside 15-point Kronrod), as Casio's own ∫:
   the ends of the range are never worked out, so ∫₀¹ ln x dx = -1 and ∫₀¹ x ln x dx = -0.25 as on
   the real OS (the Simpson rule before UX3 worked out ln 0 there: Math ERROR). An interval is split
   until the Kronrod and Gauss values agree; a budget of splits keeps a bad integrand finite. */
static double const gk_x[8] = { 0.991455371120812639206854697526329, 0.949107912342758524526189684047851,
    0.864864423359769072789712788640926, 0.741531185599394439863864773280788, 0.586087235467691130294144845693013,
    0.405845151377397166906606412076961, 0.207784955007898467600689403773245, 0.0 };
static double const gk_wk[8] = { 0.022935322010529224963732008058970, 0.063092092629978553290700663189204,
    0.104790010322250183839876322541518, 0.140653259715525918745189590510238, 0.169004726639267902826583426598550,
    0.190350578064785409913256402421014, 0.204432940075298892414161999234649, 0.209482141084727828012999174891714 };
static double const gk_wg[4] = { 0.129484966168869693270611432679082, 0.279705391489276667901467771423780,
    0.381830050505118944950369775488975, 0.417959183673469387755102040816327 };

static double gk15(char const *f, double a, double b, double *gauss)
{
    double c = (a + b) / 2, h = (b - a) / 2, fc = eval_at(f, c);
    double k = fc * gk_wk[7], g = fc * gk_wg[3];
    for(int j = 0; j < 7 && !err; j++) {
        double x = h * gk_x[j], s = eval_at(f, c - x) + eval_at(f, c + x);
        k += gk_wk[j] * s;
        if(j & 1) g += gk_wg[j / 2] * s;
    }
    *gauss = g * h;
    return k * h;
}

static int gk_budget;
static double gk_adapt(char const *f, double a, double b, double k, double g, double eps, int depth)
{
    if(err || fabs(k - g) <= eps || depth >= 60 || gk_budget <= 0
       || b - a <= 1e-15 * (fabs(a) > fabs(b) ? fabs(a) : fabs(b))) return k;
    double m = (a + b) / 2, gl, gr;
    gk_budget -= 2;
    double kl = gk15(f, a, m, &gl), kr = gk15(f, m, b, &gr);
    return gk_adapt(f, a, m, kl, gl, eps / 1.4142, depth + 1) + gk_adapt(f, m, b, kr, gr, eps / 1.4142, depth + 1);
}

static double integrate(char const *f, double a, double b)
{
    double g, k = gk15(f, a, b, &g);
    gk_budget = 400;
    return gk_adapt(f, a, b, k, g, 1e-11 * (fabs(k) > 1e-3 ? fabs(k) : 1e-3), 0);
}

/* UX7: with + on, the variable of Casio's numeric calculus (∫, d/dx, d²/dx², Σ) is in radians whatever
   Settings > Angle says (A-level calculus is radian calculus; the CAS screens work that way). It applies when
   the text takes sin, cos or tan (or an inverse) of something with the variable in it. ev_calc_note is set
   when the rule changed the value under Deg / Gra (Calculate shows "Calculus: x in radians" under it). */
extern char const fn_why_integer[], fn_why_range[], fn_why_big[];       /* fn_prob.c: the OS's own words for them */
bool os_extras __attribute__((weak)) = false;     /* apps.c's own wins; host harnesses: Casio's rule */
bool ev_calc_note;
static bool name_at(char const *s, char const *f, int var)
{
    if(s > f && ((s[-1] >= 'a' && s[-1] <= 'z') || (s[-1] >= 'A' && s[-1] <= 'Z') || s[-1] == '`')) return false;
    if(var == 26) return *s == 'x' && !(s[1] >= 'a' && s[1] <= 'z');
    if(var == 27) return !strncmp(s, "theta", 5);
    if(var == 28) return *s == 'r' && !(s[1] >= 'a' && s[1] <= 'z');
    return var >= 0 && var < 26 && *s == 'A' + var && !(s[1] >= 'a' && s[1] <= 'z');
}
bool ev_trig_of_var(char const *f, char const *end, int var)
{
    if(!end) end = f + strlen(f);
    for(char const *s = f; s + 4 <= end; s++) {
        if(strncmp(s, "sin(", 4) && strncmp(s, "cos(", 4) && strncmp(s, "tan(", 4)) continue;
        int depth = 0;
        for(char const *q = s + 3; q < end && *q; q++) {
            if(*q == '(') depth++;
            else if(*q == ')') { if(!--depth) break; }
            else if(name_at(q, f, var)) return true;
        }
    }
    return false;
}
int ev_calc_rad_begin(char const *f, char const *end, int var)
{
    int was = ev_angle;
    if(os_extras && ev_angle != ANGLE_RAD && ev_trig_of_var(f, end, var)) ev_angle = ANGLE_RAD;
    return was;
}
void ev_calc_rad_note(double rad, double set, bool set_ok)
{
    if(!set_ok || !(fabs(rad - set) <= 1e-10 * (fabs(rad) > 1 ? fabs(rad) : 1))) ev_calc_note = true;
}

/* A double that is really a simple fraction becomes exact (Casio shows
   ∫₀¹x²dx = ⅓). EX1: within tol of p/q, q at most maxq, |p| at most maxp; a loose fit turns e^3-1 into 83003/4349 */
static value_t rationalise_fit(double v, double tol, double maxq, double maxp)
{
    double x = v, h0 = 1, h1 = 0, k0 = 0, k1 = 1;
    for(int i = 0; i < 20; i++) {
        double a = floor(x);
        double h = a * h0 + h1, k = a * k0 + k1;
        h1 = h0; h0 = h; k1 = k0; k0 = k;
        if(k > maxq || fabs(h) > maxp) break;
        if(fabs(v - h / k) < tol * (fabs(v) > 1 ? fabs(v) : 1)) {
            value_t r = rational((int64_t)h, (int64_t)k);
            r.d = v;
            return r;
        }
        if(x - a < 1e-12) break;
        x = 1 / (x - a);
    }
    return inexact(v);
}

/* EX1: Casio's numeric calculus (∫, d/dx) as a fraction only when it is one to the integrator's own
   accuracy, with a small bottom. With + on never: the CAS works the line exactly (calc.c exact_calc),
   so a fraction is shown only when the CAS says the value is rational, not from a decimal fit */
static value_t rationalise_calc(double v)
{
    return os_extras ? inexact(v) : rationalise_fit(v, 1e-10, 1000, 1e6);
}

/* v rounded to sig significant digits (Rnd: what the display shows) */
static double round_sig(double v, int sig)
{
    if(v == 0 || isnan(v) || isinf(v)) return v;
    int e = (int)floor(log10(fabs(v)));
    double scale = pow(10, sig - 1 - e);
    double r = round(v * scale) / scale;
    return isinf(r) || isnan(r) ? v : r;
}

static value_t primary(void);
static value_t ev_again(char const *at, value_t const *a, int n)
{
    char const *save = p;
    p = at;
    inject = a; ninject = n;
    value_t v = primary();
    inject = NULL;
    p = save;
    return v;
}

/* the built-in functions (OPT1: at file level, for the line cache) */
static struct { char const *name; int fn, nargs; } const fns[] = {
    { "asin(", 1, 1 }, { "acos(", 2, 1 }, { "atan(", 3, 1 }, { "sin(", 4, 1 }, { "cos(", 5, 1 },
    { "tan(", 6, 1 }, { "sqrt(", 7, 1 }, { "ln(", 8, 1 }, { "log(", 9, 1 }, { "logb(", 10, 2 },
    { "root(", 11, 2 }, { "mixed(", 12, 3 }, { "abs(", 13, 1 }, { "GCD(", 14, 2 },
    { "LCM(", 15, 2 }, { "Int(", 16, 1 }, { "Frac(", 17, 1 }, { "Intg(", 18, 1 },
    { "sinh(", 19, 1 }, { "cosh(", 20, 1 }, { "tanh(", 21, 1 },
    { "asinh(", 22, 1 }, { "acosh(", 23, 1 }, { "atanh(", 24, 1 }, { "Rnd(", 25, 1 }, { "RndFix(", 26, 2 },
    { "cosec(", 27, 1 }, { "sec(", 28, 1 }, { "cot(", 29, 1 },       /* NOV0FIX1: typed from the search (+ on) */
};

/* A built-in function's value from its arguments (numbers: lists and matrices are dealt with before).
   OPT1: out of primary(), so that the line cache (ev_value) works a function out with the same code */
static value_t fn_apply(int fn, value_t const *a)
{
    if(a[0].im && ((fn >= 1 && fn <= 6) || (fn >= 19 && fn <= 24) || fn >= 27)) { err = EV_NONREAL, ev_reason = "This needs real numbers"; return inexact(0); }   /* CX1: sin(i) */
    if(a[0].im && fn == 13) return cx_abs(a[0]);                                       /* CX1: |3+4i| */
    if((fn == 8 || fn == 9) && (a[0].im || (ev_complex && a[0].d < 0))) return cx_ln(a[0], fn == 9);   /* CX1: ln(-1) */
    if((fn == 8 || fn == 9) && a[0].d < 0) { err = EV_NONREAL, ev_reason = "ln and log of a negative number are not real"; return inexact(0); }   /* CX1: as the OS */
    switch(fn) {
    case 1: case 2: case 3: return atrig(fn - 1, a[0]);
    case 4: case 5: case 6: return trig(fn - 4, a[0]);
    case 27: case 28: case 29: {            /* NOV0FIX1: cosec = 1/sin, sec = 1/cos, cot = cos/sin */
        value_t d = trig(fn == 28 ? 1 : 0, a[0]);
        if(err) return inexact(0);
        if(is_zero(d) || fabs(d.d) < 1e-15) { err = EV_MATH, ev_reason = "1/0: undefined at this angle"; return inexact(0); }
        return v_div(fn == 29 ? trig(1, a[0]) : rational(1, 1), d); }
    case 7: saw_exact = true; return v_sqrt(a[0]);
    case 8: if(a[0].d <= 0) { err = EV_MATH, ev_reason = "ln of zero or a negative number"; return inexact(0); } return inexact(log(a[0].d));
    case 9: {
        if(a[0].d <= 0) { err = EV_MATH, ev_reason = "log of zero or a negative number"; return inexact(0); }
        double l = log10(a[0].d);
        if(a[0].exact && fabs(l - round(l)) < 1e-12) return rational(llround(l), 1);
        return inexact(l); }
    case 10:
        if(a[0].d <= 0 || a[0].d == 1 || a[1].d <= 0) { err = EV_MATH, ev_reason = "log base must be positive and not 1"; return inexact(0); }
        return inexact(log(a[1].d) / log(a[0].d));
    case 11: {
        saw_exact = true;
        if(is_zero(a[0])) { err = EV_MATH, ev_reason = "There is no 0th root"; return inexact(0); }
        int64_t nn, nd;
        if(is_rational(a[0], &nn, &nd) && nd == 1 && a[1].d < 0 && (nn % 2)) {
            value_t r = v_neg(v_pow(v_neg(a[1]), v_inv(a[0])));
            return r;
        }
        return v_pow(a[1], v_inv(a[0])); }
    case 13: {
        if(a[0].exact && a[0].n <= 1) { value_t r = a[0]; if(r.n) r.t[0].p = r.t[0].p < 0 ? -r.t[0].p : r.t[0].p; r.d = fabs(r.d); return r; }
        return a[0].d < 0 ? v_neg(a[0]) : a[0]; }
    case 14: case 15: {
        int64_t x1, d1, x2, d2;
        /* KINBIG (measured, OS 02.20): ten digits at most, in the answer too; the extras go as far as they can */
        bool r1 = is_rational(a[0], &x1, &d1), r2 = is_rational(a[1], &x2, &d2);
        for(int i = 0; i < 2; i++)
            if(fabs(a[i].d) >= 1e10 && !(os_extras && (i ? r2 : r1))) return ev_fail(EV_MATH, fn_why_range);
        if(!r1 || !r2 || d1 != 1 || d2 != 1) return ev_fail(EV_MATH, fn_why_integer);
        int64_t g = gcd64(x1, x2);
        if(fn == 14) return rational(g, 1);
        if(g == 0) return rational(0, 1);
        double m = fabs((double)(x1 / g) * (double)x2);         /* (past 2^63 the product went round) */
        if(m >= 1e10 && !os_extras) return ev_fail(EV_MATH, fn_why_big);
        if(m >= 1e18) return inexact(m);
        return rational((x1 < 0 ? -x1 : x1) / g * (x2 < 0 ? -x2 : x2), 1); }
    case 16: case 17: case 18:
        if(fabs(a[0].d) >= 1e18) return fn == 17 ? rational(0, 1) : a[0];       /* KINBIG: Int(10^50) was -9.2x10^18 */
        if(fn == 16) return rational((int64_t)trunc(a[0].d), 1);
        if(fn == 17) return v_sub(a[0], rational((int64_t)trunc(a[0].d), 1));
        return rational((int64_t)floor(a[0].d), 1);
    case 19: return inexact(sinh(a[0].d));
    case 20: return inexact(cosh(a[0].d));
    case 21: return inexact(tanh(a[0].d));
    case 22: return inexact(asinh(a[0].d));
    case 23: if(a[0].d < 1) { err = EV_MATH, ev_reason = "cosh\xe5\xca needs a value of 1 or more"; return inexact(0); } return inexact(acosh(a[0].d));
    case 24: if(a[0].d <= -1 || a[0].d >= 1) { err = EV_MATH, ev_reason = "tanh\xe5\xca needs a value between -1 and 1"; return inexact(0); } return inexact(atanh(a[0].d));
    case 25: return a[0].exact && a[0].n <= 1 && (a[0].n == 0 || (a[0].t[0].s == 1 && !a[0].t[0].pi && a[0].t[0].q == 1)) ? a[0] : inexact(round_sig(a[0].d, 10));
    case 26: {
        int64_t k;
        if(!ev_whole(a[1], &k) || k < 0 || k > 9) { err = EV_MATH, ev_reason = "RndFix needs 0 to 9 decimal places"; return inexact(0); }
        double sc = pow(10, (double)k);
        return inexact(round(a[0].d * sc) / sc); }
    case 12: {
        saw_exact = true;
        value_t f = v_div(a[1], a[2]);
        return a[0].d < 0 ? v_sub(a[0], f) : v_add(a[0], f); }
    }
    return inexact(0);
}

static value_t primary(void)
{
    if(!inject && lst_starts(p)) return lst_primary(&p, expr);  /* LST1: {..}, List 1, Seq( */
    if(mat_starts(p)) return mat_primary(&p, expr);        /* [[..]], Mat A, Vct A */
    if(!strncmp(p, "sigma(", 6)) {
        p += 6;
        char const *f = p;
        skip_fn(f);
        char const *f_end = p;                   /* UX7 */
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        int len, vi = var_index(p, &len);
        if(vi < 0) { err = EV_SYNTAX; return inexact(0); }
        p += len;
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        value_t lo = expr();
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        value_t hi = expr();
        if(*p == ')') p++;
        if(err) return inexact(0);
        if(lo.d != floor(lo.d) || hi.d != floor(hi.d) || hi.d - lo.d > 100000) { err = EV_MATH, ev_reason = "\xe5Q needs whole-number limits (at most 100000 terms)"; return inexact(0); }
        value_t old = ev_vars[vi], sum = rational(0, 1);
        uint32_t bound = ev_bind(vi);
        char const *save = p;
        LOOP_IN(f);
        int was = ev_calc_rad_begin(f, f_end, vi);  /* UX7 */
        for(int64_t k = (int64_t)lo.d; k <= (int64_t)hi.d && !err; k++) {
            ev_vars[vi] = rational(k, 1);
            p = f;
            sum = v_add(sum, expr());
        }
        if(was != ev_angle) {                   /* UX7: the same sum in the setting, for the note */
            ev_angle = was;
            int e0 = err;
            value_t s2 = rational(0, 1);
            for(int64_t k = (int64_t)lo.d; k <= (int64_t)hi.d && !err; k++) {
                ev_vars[vi] = rational(k, 1);
                p = f;
                s2 = v_add(s2, expr());
            }
            if(!e0) { ev_calc_rad_note(sum.d, s2.d, !err); if(err != EV_STOP) err = EV_OK; }
        }
        LOOP_OUT();
        p = save;
        ev_vars[vi] = old;
        ev_unbind(bound);
        return sum;
    }
    if(!strncmp(p, "deriv(", 6)) {
        p += 6;
        char const *f = p;
        skip_fn(f);
        char const *at_p = p;                    /* UX7: where f ends */
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        value_t at = expr();
        if(*p == ')') p++;
        if(err) return inexact(0);
        /* Richardson-extrapolated central differences */
        double a = at.d, h = 1e-3 * (fabs(a) > 1 ? fabs(a) : 1);
        int was = ev_calc_rad_begin(f, at_p, 26);     /* UX7 */
        double d1 = (eval_at(f, a + h) - eval_at(f, a - h)) / (2 * h);
        double d2 = (eval_at(f, a + h / 2) - eval_at(f, a - h / 2)) / h;
        double d = (4 * d2 - d1) / 3;
        if(was != ev_angle) {
            ev_angle = was;
            if(!err) {
                double s1 = (eval_at(f, a + h) - eval_at(f, a - h)) / (2 * h);
                double s2 = (eval_at(f, a + h / 2) - eval_at(f, a - h / 2)) / h;
                ev_calc_rad_note(d, (4 * s2 - s1) / 3, !err);
                if(err != EV_STOP) err = EV_OK;
            }
        }
        if(err) return inexact(0);
        saw_exact = true;
        return rationalise_calc(d);
    }
    if(!strncmp(p, "integ(", 6)) {
        p += 6;
        char const *f = p;
        skip_fn(f);                              /* skip the integrand */
        char const *f_end = p;                   /* UX7 */
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        value_t lo = expr();
        if(*p != ',') { err = EV_SYNTAX; return inexact(0); }
        p++;
        value_t hi = expr();
        if(*p == ')') p++;
        if(err) return inexact(0);
        int was = ev_calc_rad_begin(f, f_end, 26);     /* UX7 */
        LOOP_IN(f);
        double r = integrate(f, lo.d, hi.d);
        if(was != ev_angle) {
            ev_angle = was;
            if(!err) { double r2 = integrate(f, lo.d, hi.d); ev_calc_rad_note(r, r2, !err); if(err != EV_STOP) err = EV_OK; }
        }
        LOOP_OUT();
        if(err) return inexact(0);
        saw_exact = true;
        return rationalise_calc(r);
    }
    if(*p == '(') {
        p++;
        if(*p == '(') saw_exact = true;        /* "((" is a fraction template */
        value_t v = expr();
        if(*p == ')') p++;
        return v;
    }
    for(unsigned i = 0; i < sizeof fns / sizeof *fns; i++) {
        if(*p != fns[i].name[0]) continue;      /* OPT1: a number or x starts no name (it was 29 strlen and strncmp) */
        size_t n = strlen(fns[i].name);
        if(strncmp(p, fns[i].name, n)) continue;
        p += n;
        char const *fn_at = p - n;              /* LST1 */
        value_t a[3];
        int got = args(a, 3);               /* KINBIG (measured): GCD(1/0,3) is Math ERROR, not Syntax ERROR */
        if(!err && got != fns[i].nargs) { err = EV_SYNTAX, ev_reason = "Wrong number of values for this function"; return inexact(0); }
        if(err) return inexact(0);              /* CX1: the first error stands (OS: ln(√(-2)) is Non-Real ERROR) */
        if(!err && lst_any(a, fns[i].nargs)) return lst_each(fn_at, a, fns[i].nargs, ev_again);    /* LST1 */
        if(fns[i].fn == 13 && a[0].kind) return mat_abs(a[0]);
        for(int k = 0; k < fns[i].nargs; k++) if(a[k].kind) return mat_bad();
        return fn_apply(fns[i].fn, a);
    }
    int xi = ext_find(X_FN, 0);
    if(xi >= 0) {
        char const *name_at = p;                /* LST1 */
        p += ext[xi].len;
        value_t a[8];
        int n = 0;
        if(*p == ')') p++;                      /* no values */
        else n = args(a, 8);
        if(err) return inexact(0);
        if(n < ext[xi].min || n > ext[xi].max) { err = EV_SYNTAX, ev_reason = "Wrong number of values for this function"; return inexact(0); }
        { value_t r; if(lst_call(ext[xi].name, name_at, a, n, ev_again, &r)) return r; }      /* LST1 */
        for(int k = 0; k < n; k++) if(a[k].kind && !mat_function(ext[xi].name)) return mat_bad();
        return ((ev_fn_t)ext[xi].fn)(a, n);
    }
    if(!strncmp(p, "pi", 2)) { p += 2; saw_exact = true; return pi_value(); }
    if(*p == 'i' && strncmp(p, "integ(", 6)) { p++; return cplx(0, 1); }
    if(!strncmp(p, "Ans", 3)) { p += 3; return ev_ans; }
    if(*p == 'e') { p++; return inexact(M_E); }
    int len, vi = var_index(p, &len);
    if(vi >= 0) { p += len; if(lt_on && !(lt_bound >> vi & 1)) lt_read |= 1u << vi; return ev_vars[vi]; }
    return number();
}

/* V200BINOM: the letters the line s reads from memory (bit 0-25 A-Z, 26 x, 27 theta, 28 r), its names read as primary() reads them */
uint32_t ev_letters_in(char const *s)
{
    char const *save = p;
    uint32_t seen = 0;
    for(p = s; *p; ) {
        int len = 0, vi;
        for(unsigned i = 0; i < sizeof fns / sizeof *fns && !len; i++)
            if(!strncmp(p, fns[i].name, strlen(fns[i].name))) len = (int)strlen(fns[i].name);
        for(int i = 0; i < next_ext; i++)
            if(ext[i].len > len && !strncmp(p, ext[i].name, ext[i].len)) len = ext[i].len;
        static char const *const own[] = { "sigma(", "deriv(", "integ(", "pi", "Ans", "deg" };
        for(unsigned i = 0; i < sizeof own / sizeof *own && !len; i++)
            if(!strncmp(p, own[i], strlen(own[i]))) len = (int)strlen(own[i]);
        if(!len && (vi = var_index(p, &len)) >= 0) seen |= 1u << vi;
        p += len > 0 ? len : 1;
    }
    p = save;
    return seen;
}

/* Postfix: the sexagesimal mark, a°b°c° = a + b/60 + c/3600; n! */
/* LST1: n! of one element of a list (as the loop in postfix() works it out) */
static value_t fact_of(value_t v)
{
    int64_t n, d;
    if(!is_rational(v, &n, &d) || d != 1 || n < 0 || n > 69) /* KINBIG (measured, OS 02.20): the OS's words for a decimal and for a negative; 70! is Math ERROR */
        return ev_fail(EV_MATH, v.d != floor(v.d) ? fn_why_integer : v.d < 0 ? fn_why_range : "n! needs a whole number from 0 to 69");
    value_t r = rational(1, 1);
    double f = 1;
    for(int64_t k = 2; k <= n; k++) { r = v_mul(r, rational(k, 1)); f *= (double)k; }
    if(!r.exact) r = inexact(f);
    r.d = f;
    return r;
}

static int ev_busy;             /* LST1: inside a line: a nested ev_value() must leave this line's lists and matrices alone */

static value_t postfix(void)
{
    value_t v = primary();
    ERR_AT(true);
    while(*p == '!') {                          /* WA1: always n! ("3! = 4"); not-equal is "<>" (math2d.c) */
        p++;
        if(v.kind == EVK_LIST) { v = lst_postfix(fact_of, v); continue; }      /* LST1 */
        v = fact_of(v);
    }
    for(int xi; !err && (xi = ext_find(X_POSTFIX, 0)) >= 0; ) {
        p += ext[xi].len;
        if(v.kind == EVK_LIST) { v = lst_postfix((value_t (*)(value_t))ext[xi].fn, v); continue; }     /* LST1 */
        v = ((value_t (*)(value_t))ext[xi].fn)(v);
    }
    if(!strncmp(p, "deg", 3)) {
        p += 3;
        int64_t scale = 60;
        for(int k = 0; k < 2; k++) {
            char const *q = p;
            if(!((*q >= '0' && *q <= '9') || *q == '.')) break;
            value_t part = number();
            if(strncmp(p, "deg", 3)) { p = q; err = 0; break; }
            p += 3;
            value_t f = v_div(part, rational(scale, 1));
            v = v.d < 0 ? v_sub(v, f) : v_add(v, f);
            scale *= 60;
        }
    }
    return v;
}

static value_t power(void)
{
    value_t b = postfix();
    if(*p == '^') {
        p++;
        bool neg = false;                       /* V110KEYS (measured): 2^-3 on a one-line field, 2^--3 and 2^+3 too */
        for(; *p == '-' || *p == '~' || *p == '+'; p++) neg ^= *p != '+';
        value_t e = power();
        return v_pow(b, neg ? v_neg(e) : e);
    }
    return b;
}

static value_t unary(void)
{
    if(*p == '-' || *p == '~') { p++; return v_neg(unary()); }
    if(*p == '+') { p++; return unary(); }
    return power();
}

static bool starts_value(char c)
{
    return c == '(' || c == '[' || c == '{' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
        || c == '.';
}

/* Implied multiplication (2π, 5A, 2√3, 2(1+2)) binds tighter than × and ÷:
   6÷2(1+2) = 1 and 1÷2π = 0.159 (manual, Appendix: Calculation Priority Sequence) */
static value_t implied(void)
{
    value_t v = unary();
    ERR_AT(false);
    while(!err && starts_value(*p) && ext_find(X_INFIX, 14) < 0 && ext_find(X_INFIX, 15) < 0) {     /* CX1: And, Or, Xor end it */
        /* a number cannot follow a value: (2)3 and 2pi3 are Syntax ERRORs on
           the OS (so is 2(-)3: the negative sign does not start a factor) */
        if((*p >= '0' && *p <= '9') || *p == '.') { err = EV_SYNTAX, ev_reason = "A number can't follow a value:\nput \xa9 between them"; break; }     /* NOV1FIX2: fits the box */
        v = v_mul(v, unary());
    }
    ERR_AT(false);
    return v;
}


/* WA1: after ">": a list, matrix or vector store target ("{1,2}>List 1" in the ASCII other apps and tests write);
   ">" before a variable ("B>A") is the relation, the store being "`>" */
static bool store_target(char const *s)
{
    return !strncmp(s, "List", 4) || !strncmp(s, "Mat", 3) || !strncmp(s, "Vct", 3) || !strncmp(s, "Dim(", 4);
}

/* Registered operators of one priority level, left to right, over next() */
static value_t infix_level(int level, value_t (*next)(void))
{
    value_t v = next();
    for(int xi; !err && (xi = ext_find(X_INFIX, level)) >= 0; ) {
        if(level == 13 && *p == '>' && p[1] != '=' && store_target(p + 1)) break;     /* the store (above) */
        p += ext[xi].len;
        value_t b = next();
        if(err) break;
        if(v.kind == EVK_LIST || b.kind == EVK_LIST) { v = lst_infix((value_t (*)(value_t, value_t))ext[xi].fn, v, b); continue; }     /* LST1 */
        if(v.kind || b.kind) return mat_bad();
        v = ((value_t (*)(value_t, value_t))ext[xi].fn)(v, b);
    }
    ERR_AT(false);
    return v;
}

static value_t level9(void) { return infix_level(9, implied); }      /* nPr, nCr, the polar mark */

static value_t term(void)
{
    value_t v = level9();
    while(!err) {
        int xi;
        if(*p == '*') { p++; v = v_mul(v, level9()); }
        else if(*p == '/') { p++; v = v_div(v, level9()); }
        else if((xi = ext_find(X_INFIX, 11)) >= 0) {
            p += ext[xi].len;
            value_t b = level9();
            if(!err && (v.kind == EVK_LIST || b.kind == EVK_LIST)) v = lst_infix((value_t (*)(value_t, value_t))ext[xi].fn, v, b);     /* LST1 */
            else
            if(!err) v = ((value_t (*)(value_t, value_t))ext[xi].fn)(v, b);
        }
        else break;
    }
    ERR_AT(false);
    return v;
}

static value_t sum(void)
{
    value_t v = term();
    while(!err && (*p == '+' || *p == '-')) {
        char op = *p++;
        value_t t = term();
        v = (op == '+') ? v_add(v, t) : v_sub(v, t);
    }
    ERR_AT(false);
    return v;
}

static value_t level13(void) { return infix_level(13, sum); }        /* relations */
static value_t level14(void) { return infix_level(14, level13); }    /* And */
static value_t expr(void)                                           /* Or, Xor */
{
    if(STOPPED()) return stopped();
    return infix_level(15, level14);
}

//--- Display -------------------------------------------------------------------------
#include "numfmt.h"
#include "settings.h"

static void put_int(cursor_t *c, int64_t n)
{
    char buf[24];
    snprintf(buf, sizeof buf, "%lld", (long long)n);
    m2_insert_string(c, buf);
}

/* A decimal as the Display setting writes it (numfmt.c) */
static void decimal(double v, cursor_t *c)
{
    char buf[48];
    nf_text(v, buf, sizeof buf);
    m2_insert_string(c, buf);
}

static int digits_of(int64_t n)
{
    int d = 1;
    if(n < 0) n = -n;
    while(n >= 10) { n /= 10; d++; }
    return d;
}

/* The sum of root terms with integer coefficients n[i] (rational term first) */
static void put_sum(cursor_t *c, value_t const *v, int64_t const *n, bool first_sign)
{
    for(int i = 0; i < v->n; i++) {
        int64_t k = n[i];
        if(k < 0) m2_insert_string(c, (i == 0 && first_sign) ? "\x87" : "-");
        else if(i > 0) m2_insert_string(c, "+");
        if(k < 0) k = -k;
        if(v->t[i].s == 1 || k != 1) put_int(c, k);
        if(v->t[i].s != 1) {
            m2_insert_sqrt(c);
            put_int(c, v->t[i].s);
            m2_right(c);
        }
    }
}

/* Exact display, or false if Casio would show a decimal */
static bool exact_form(value_t v, cursor_t *c)
{
    if(!v.exact || (saw_decimal && !force_exact)) return false;
    /* in Fix, Sci or with engineering symbols a whole number is written as a decimal */
    bool as_decimal = set_display < SD_NORM1 || set_v[SI_ENG];
    if(v.n == 0) { if(as_decimal) return false; m2_insert_string(c, "0"); return true; }

    bool any_pi = false, any_root = false;
    for(int i = 0; i < v.n; i++) {
        if(v.t[i].pi) any_pi = true;
        if(v.t[i].s != 1) any_root = true;
    }
    if(!set_pirt() && (any_pi || any_root)) return false;      /* Settings > π√ Result off */
    if(any_pi) {
        /* only (p/q)π */
        if(v.n != 1 || v.t[0].s != 1) return false;
        int64_t pp = v.t[0].p, qq = v.t[0].q;
        if(digits_of(pp) + digits_of(qq) > 10 || (as_decimal && qq == 1 && pp == 0)) return false;
        if(pp < 0) { m2_insert_string(c, "\x87"); pp = -pp; }
        if(qq == 1) { if(pp != 1) put_int(c, pp); }
        else {
            m2_insert_frac(c);
            put_int(c, pp);
            m2_right(c);
            put_int(c, qq);
            m2_right(c);
        }
        m2_insert_string(c, CH_PI);
        return true;
    }

    /* rational term first, then roots in decreasing order. NB1 (measured, OS 02.20): sin 75° =
       (√6+√2)/4, √2+√3 = √3+√2, √2+1 = 1+√2 */
    for(int i = 0; i < v.n; i++)
        for(int j = i + 1; j < v.n; j++)
            if((v.t[j].s == 1 && v.t[i].s != 1) || (v.t[i].s != 1 && v.t[j].s > v.t[i].s)) { ev_term_t t = v.t[i]; v.t[i] = v.t[j]; v.t[j] = t; }
    int64_t D = 1;
    for(int i = 0; i < v.n; i++) {
        D = M(D / gcd64(D, v.t[i].q), v.t[i].q);
        if(ovf) { ovf = false; return false; }
        if(!small(D)) return false;
    }
    int64_t n[EV_TERMS], digits = digits_of((int64_t)D);
    for(int i = 0; i < v.n; i++) {
        n[i] = M(v.t[i].p, D / v.t[i].q);
        if(ovf) { ovf = false; return false; }
        digits += digits_of(n[i]) + (v.t[i].s != 1 ? digits_of(v.t[i].s) : 0);
    }
    if(digits > 10) return false;
    if(any_root) {
        /* NB1 (measured, OS 02.20; the User's Guide's limits for the root form): a√b/c only with
           a < 100, b < 1000 and c < 100, else a decimal (√4215, √1001 = 31.63858404, 100√2,
           √2/100 are decimals; 99√2, √2/99, 3√111 are not) */
        if(D >= 100 || v.n > 2) return false;           /* (and two terms at most: 2+√5-√3 = 2.50401717) */
        for(int i = 0; i < v.n; i++)
            if(v.t[i].s != 1 && (v.t[i].s >= 1000 || n[i] >= 100 || n[i] <= -100)) return false;
    }
    if(!any_root && D == 1) { if(as_decimal) return false; put_sum(c, &v, n, true); return true; }
    if(!any_root && !saw_exact && !force_exact) return false;          /* 7÷4 = 1.75 */
    if(!any_root) {
        /* Casio counts a fraction as a mixed number: whole, numerator,
           denominator and the separators must fit in 10 (4609/2520 =
           1⌟2089⌟2520 is 11: shown as a decimal) */
        int64_t a = n[0] < 0 ? -n[0] : n[0], whole = a / D, rem = a % D;
        int len = digits_of(rem) + digits_of(D) + 1 + (whole ? digits_of(whole) + 1 : 0);
        if(len > 10) return false;
        if(whole && (set_fracmixed() != 0) != frac_flip) {     /* Fraction Result: a b/c */
            if(n[0] < 0) m2_insert_string(c, "\x87");
            m2_insert_template(c, IT_MIXED);
            put_int(c, whole); m2_right(c);
            put_int(c, rem); m2_right(c);
            put_int(c, D); m2_right(c);
            return true;
        }
    }
    if(D == 1) { put_sum(c, &v, n, true); return true; }

    /* a fraction: all negative -> sign in front */
    bool neg = true;
    for(int i = 0; i < v.n; i++) if(n[i] > 0) neg = false;
    if(neg) {
        m2_insert_string(c, "\x87");
        for(int i = 0; i < v.n; i++) n[i] = -n[i];
    }
    m2_insert_frac(c);
    put_sum(c, &v, n, true);
    m2_right(c);
    put_int(c, (int64_t)D);
    m2_right(c);
    return true;
}

//--- Entry ---------------------------------------------------------------------------

char const *ev_message(int code)
{
    switch(code) {
    case EV_SYNTAX:  return "Syntax ERROR";
    case EV_NONREAL: return "Non-Real ERROR";
    case EV_DIM:     return "Dimension ERROR";
    case EV_ARG:     return "Argument ERROR";
    case EV_MEMORY:  return "Memory ERROR";
    case EV_TYPE:    return "Invalid Type";
    case EV_NODATA:  return "No Data";
    case EV_NEEDMAT: return "Input value must be a matrix";
    case EV_NEEDMATVEC: return "Input value must be a matrix\nor vector";
    case EV_NEEDLIST: return "Input value must be a list";
    case EV_POLAR:   return "Invalid Polar Form";                   /* CX1 */
    case EV_STACK:   return "Stack ERROR";                          /* GT4 */
    case EV_STOP:    return "Break";                                /* V200STOP */
    default:         return "Math ERROR";
    }
}

static void show(value_t v, int mode, expr_t *out);
static value_t rationalise_fit(double v, double tol, double maxq, double maxp);
bool ev_last_auto;
/* V200STOP: the letter the last ev_line stored in (-1: none), and what it was: Calculate puts it back if AC comes while
   the answer's exact form is still being worked out */
int ev_stored = -1;
value_t ev_stored_was;

int ev_line(char const *ascii, expr_t *out)
{
    COST(COST_EVAL);
    if(!ext_ready) { ext_ready = true; ev_init(); }
    p = ascii;
    ev_err_p = NULL;
    ev_loop = NULL;
    ev_stored = -1;
    ovf = false;
    ev_reason = NULL;
    err = EV_OK;
    ev_calc_note = false;                           /* UX7 */
    saw_decimal = saw_exact = false;
    cx_form = 0;                                    /* CX1 */
    mat_begin();
    ev_busy++;
    value_t v = expr();
    ev_busy--;
    ev_loop = NULL;
    if(!err && STOPPED()) stopped();     /* (AC as the last term went by: nothing is stored) */
    if(!err && ((*p == '`' && p[1] == '>') || (*p == '>' && store_target(p + 1)))) {     /* WA1: the store "→" is "`>" (math2d.c); ">" before a variable is the relation */
        p += *p == '>' ? 1 : 2;
        if(!lst_store(&p, &v, expr) && !mat_store(&p, &v, expr)) {     /* LST1: lst_store first */
            int len, vi = var_index(p, &len);
            if(vi < 0) err = EV_SYNTAX;
            else { p += len; ev_stored = vi; ev_stored_was = ev_vars[vi]; ev_vars[vi] = v; }
        }
    }
    if(!err && *p) err = EV_SYNTAX, ev_reason = "Something is in the wrong place";
    ERR_AT(false);
    if(!err && v.kind) {                 /* a matrix: Mat Ans, not Ans */
        mat_finish(v);
        mat_show(v, 0, out);
        return EV_OK;
    }
    if(!err && (isnan(v.d) || isinf(v.d) || fabs(v.d) >= 1e100)) err = EV_MATH, ev_reason = "The answer is 10^100 or more";
    if(err) return err;
    ev_ans = v;
    ev_last_auto = saw_exact && !saw_decimal;
    show(v, 0, out);
    if(cx_form == 3 && !v.im) ev_show(v, 4, out);  /* CX1: >DMS */
    return EV_OK;
}

/* x as (p/q) with q <= maxq */
static bool near_ratio(double x, int maxq, int64_t *p, int64_t *q)
{
    for(int d = 1; d <= maxq; d++) {
        double m = floor(x * d + 0.5);
        if(fabs(m) < 1e9 && fabs(x * d - m) < 1e-11 * (fabs(x * d) + 1)) { *p = (int64_t)m; *q = d; return true; }
    }
    return false;
}

/* (p/q)·√s·π^pi in its exact form, else x as a decimal */
static void polar_part(double x, int64_t p, int64_t q, int32_t s, int pi, bool try_exact, cursor_t *c)
{
    value_t e = { .d = x, .exact = true, .n = 1, .t = { { p, q, s, (int8_t)pi } } };
    if(!try_exact || !exact_form(e, c)) decimal(x, c);      /* (false: nothing written) */
}

/* Complex Mode r∠θ: r as a square root and θ as a part of π where they are
   (5√2∠¼π, 2∠½π; 0.9880316241∠π) */
static void polar(value_t v, int mode, cursor_t *c)
{
    double r = hypot(v.d, v.im), th = atan2(v.im, v.d);
    bool ex = mode != 2;                    /* CX1: exact after a decimal too (OS: 0.5+0.5i = (sqrt 2/2)<(1/4)pi) */
    bool fx = force_exact;
    force_exact = ex;
    saw_exact = true;
    int64_t p = 0, q = 1;
    bool rx = ex && near_ratio(r * r, 36, &p, &q) && p > 0 && p < 100000;
    int64_t k = 1, s = rx ? p * q : 1;
    for(int64_t f = 2; rx && f * f <= s; f++)
        while(s % (f * f) == 0) { s /= f * f; k *= f; }
    int64_t g = rx ? gcd64(k, q) : 1;
    polar_part(r, k / g, q / g, (int32_t)s, 0, rx, c);
    m2_insert_string(c, "\x7f\x54");
    double turn = th / 3.14159265358979323846;
    int64_t tp = 0, tq = 1;
    bool tx = ex && near_ratio(turn, 12, &tp, &tq);
    if(ev_angle == ANGLE_RAD) polar_part(th, tp, tq, 1, 1, tx, c);
    else decimal(turn * (ev_angle == ANGLE_DEG ? 180 : 200), c);
    force_exact = fx;                       /* CX1 */
}

/* CX1: one part of an a+bi answer in its exact form: a root or pi even after a decimal
   (OS: sqrt(0.5)+i = sqrt(2)/2+i), a fraction as for a real answer (OS: 0.5+0.5i stays) */
static bool cx_part(double x, cursor_t *c)
{
    value_t e = cx_exact(x);
    bool fx = force_exact;
    for(int i = 0; i < e.n; i++) if(e.t[i].s != 1 || e.t[i].pi) force_exact = true;
    bool ok = exact_form(e, c);
    force_exact = fx;
    return ok;
}

/* mode 0: as Calculate shows it after EXE; 1: standard (exact) form if
   there is one; 2: decimal */
static void show(value_t v, int mode, expr_t *out)
{
    if(v.kind) { mat_show(v, mode, out); return; }
    cursor_t c = { out, 0 };
    m2_clear(out);
    double mag = fabs(v.d) > 1 ? fabs(v.d) : 1;
    if(fabs(v.im) < 1e-12 * mag) v.im = 0;
    if(v.im && fabs(v.d) < 1e-12 * fabs(v.im)) v.d = 0;
    int cm = cx_form == 1 || cx_form == 2 ? cx_form : ev_complex;     /* CX1: >a+bi, >r<theta */
    if(cm == 2 && (v.im != 0 || v.d < 0 || cx_form == 2)) { polar(v, mode, &c); return; }
    if(v.im) {
        bool re = v.d != 0 || set_display < SD_SCI;      /* Fix keeps a zero real part */
        if(re && !(mode != 2 && cx_part(v.d, &c))) decimal(v.d, &c);     /* CX1: exact parts */
        double b = v.im;
        if(b < 0) m2_insert_string(&c, re ? "-" : "\x87");
        else if(re) m2_insert_string(&c, "+");
        if(fabs(b) != 1 && !(mode != 2 && cx_part(fabs(b), &c))) decimal(fabs(b), &c);
        m2_insert_string(&c, "\x7f\x50");
        return;
    }
    force_exact = (mode == 1);
    if(mode == 1 && !v.exact) {
        value_t r = rationalise_fit(v.d, 1e-13, 10000, 1e15);     /* 0.1+0.2 -> 3/10, 1÷7.0 -> 1/7; EX1: no loose fit */
        if(r.exact) v = r;
    }
    bool ok = mode != 2 && exact_form(v, &c);
    force_exact = false;
    if(!ok) {
        m2_clear(out);
        c.e = out; c.pos = 0;
        decimal(v.d, &c);
    }
}

/* ENG: mantissa and an exponent that is a multiple of 3 (rev: the one above,
   mantissa cut to 10 digits); written with the superscript exponent.
   V110KEYS (measured): on a value already shown this way (was: its exponent)
   each moves it three places on, as far as the ten digits go */
#define ENG_NONE 1000
static int eng_shown(expr_t const *e)
{
    for(int i = 0; i + 3 < e->n; i++)
        if(e->it[i].kind == IT_CHAR && e->it[i].code == 0xE6FC) {
            int x = (e->it[i + 2].code - 0xE5C0) * 10 + e->it[i + 3].code - 0xE5C0;
            return e->it[i + 1].code == 0xE6FE ? -x : x;
        }
    return ENG_NONE;
}
static void eng(double v, bool rev, int was, cursor_t *c)
{
    char buf[64];
    int n = 0;
    if(v < 0) { buf[n++] = (char)0x87; v = -v; }
    int e = v == 0 ? 0 : (int)floor(log10(v));
    int e3 = (e >= 0 ? e / 3 : -((-e + 2) / 3)) * 3;
    if(rev && e3 != e) e3 += 3;
    if(was != ENG_NONE && v != 0) {
        e3 = was + (rev ? 3 : -3);
        double t = v / pow(10, e3) * (1 + 1e-12);
        if(e3 > 99 || e3 < -99 || t >= 1e10 || t < 1e-9) e3 = was;
    }
    double m = v / pow(10, e3);
    /* 10 significant digits (ENG rounds, reverse ENG cuts) */
    int ip = (int)floor(m), id = ip ? (int)floor(log10(ip)) + 1 : 1;
    int frac = (rev ? 10 - id - (ip == 0 ? 0 : 0) : 10 - id);
    if(rev && ip == 0) { frac = 10 - 1; }
    double scale = pow(10, frac);
    double mm = rev ? floor(m * scale + 1e-6) / scale : floor(m * scale + 0.5) / scale;
    long long whole = (long long)floor(mm);
    long long f = llround((mm - whole) * scale);
    n += snprintf(buf + n, sizeof buf - n, "%lld", whole);
    if(f) {
        char fd[24];
        char raw[24];                      /* f in frac digits, zeros in front (no "%0*lld": fxlibc has no '*') */
        int rl = snprintf(raw, sizeof raw, "%lld", f), z = frac > rl ? frac - rl : 0;
        if(z > (int)sizeof fd - 1 - rl) z = 0;
        memset(fd, '0', z);
        memcpy(fd + z, raw, rl + 1);
        int l = (int)strlen(fd);
        while(l > 0 && fd[l - 1] == '0') fd[--l] = 0;
        n += snprintf(buf + n, sizeof buf - n, ".%s", fd);
    }
    buf[n++] = (char)0xE6; buf[n++] = (char)0xFC;
    buf[n++] = (char)0xE6; buf[n++] = (char)(e3 < 0 ? 0xFE : 0xFD);
    char ed[8];
    int k = snprintf(ed, sizeof ed, "%02d", e3 < 0 ? -e3 : e3);
    for(int i = 0; i < k; i++) { buf[n++] = (char)0xE5; buf[n++] = (char)(0xC0 + ed[i] - '0'); }
    buf[n] = 0;
    m2_insert_string(c, buf);
}

/* Sexagesimal: d°mm'ss" with the seconds to at most two decimals
   (1°45'00", 2°49'42.34") */
static void sexa(double v, cursor_t *c)
{
    char buf[48];
    int n = 0;
    if(v < 0) { buf[n++] = (char)0x87; v = -v; }
    long long cs = llround(v * 360000);            /* hundredths of a second */
    long long d = cs / 360000, m = (cs / 6000) % 60, s = (cs / 100) % 60, h = cs % 100;
    n += snprintf(buf + n, sizeof buf - n, "%lld\x9c%02lld'%02lld", d, m, s);
    if(h) n += snprintf(buf + n, sizeof buf - n, h % 10 ? ".%02lld" : ".%lld", h % 10 ? h : h / 10);
    snprintf(buf + n, sizeof buf - n, "\"");
    m2_insert_string(c, buf);
}

void ev_show(value_t v, int mode, expr_t *out)
{
    if(v.kind) { mat_show(v, mode, out); return; }
    if(mode <= 2) { show(v, mode, out); return; }
    if(mode == 3) {
        /* an improper fraction in the other form than Fraction Result's,
           otherwise the standard form */
        frac_flip = true;
        show(v, 1, out);
        frac_flip = false;
        return;
    }
    int was = eng_shown(out);
    m2_clear(out);
    cursor_t c = { out, 0 };
    if(mode == 4) {
        /* too big to write as d°m's" (Casio keeps the number as it is) */
        if(fabs(v.d) >= 1e6) { show(v, 0, out); return; }
        sexa(v.d, &c);
        return;
    }
    eng(v.d, mode == 6, was, &c);
}

/* As ev_show's exact form, but a fraction whose two terms are both negative keeps the signs on top, (-1-√22)/3,
   as the OS writes a root in Equation and an inequality's ends; ev_show takes the minus out in front, as Calculate */
void ev_show_top(value_t v, expr_t *out)
{
    ev_show(v, 1, out);
    if(v.n != 2 || v.t[0].p >= 0 || v.t[1].p >= 0) return;
    if(out->n != 2 || out->it[0].kind != IT_CHAR || out->it[1].kind != IT_FRAC) return;
    uint16_t minus = out->it[0].code;
    value_t w = v;
    w.d = -w.d;
    w.t[0].p = -w.t[0].p;
    w.t[1].p = -w.t[1].p;
    ev_show(w, 1, out);
    if(out->n != 1 || out->it[0].kind != IT_FRAC) return;
    expr_t *top = out->it[0].a;
    for(int i = 0; i < top->n; i++)
        if(top->it[i].kind == IT_CHAR && top->it[i].code == '+') top->it[i].code = '-';
    cursor_t c = { top, 0 };
    m2_insert_char(&c, minus);
}

/* A plain numeric value of a line (graphs, tables): no display, Ans kept */

/* OPT1: the line cache. A graph, a table or a numeric tool works the same text out for hundreds of
   values of x; each time the text was read again (the strncmp of every name, a value_t handed up a
   dozen levels). A text made only of numbers, variables, pi, e, + - * / ^, brackets, implied
   products and the built-in functions (fns[]) is read once into a list of steps, which a later call
   with the same text runs: the same v_add, v_mul, v_pow, fn_apply ... calls, on the same values, in
   the same order as the reading would make them. Anything else is not kept (the reading as before).
   A step that sets an error stops the run, and the line is read again the old way, so an error's
   value, reason and place are the reading's own. ec_* mirror primary() .. expr() rule for rule. */
enum { EC_CONST, EC_VAR, EC_NEG, EC_ADD, EC_SUB, EC_MUL, EC_DIV, EC_POW, EC_FN };
#define EC_STEPS 96             /* (at most 127: a node's number is an int8_t) */
#define EC_CONSTS 16
#define EC_DEPTH 12
#define EC_TEXT 256
#define EC_LINES 4
typedef struct {
    char text[EC_TEXT];
    int exts;                       /* next_ext when it was read (a name registered later: read again) */
    bool ok;                        /* false: a text the cache does not take */
    bool decimal, exact;            /* saw_decimal, saw_exact as the reading sets them */
    uint8_t n, nc;
    struct { uint8_t k, a, b; } s[EC_STEPS];
    value_t c[EC_CONSTS];
} ec_line_t;
static ec_line_t ec_lines[EC_LINES];
static int ec_next;
static ec_line_t *ec;               /* the line being read */
static int ec_sp;
static bool ec_step(int k, int a, int b, int pop, int push)
{
    if(ec->n >= EC_STEPS) return false;
    ec_sp += push - pop;
    if(ec_sp > EC_DEPTH) return false;
    ec->s[ec->n].k = (uint8_t)k; ec->s[ec->n].a = (uint8_t)a; ec->s[ec->n].b = (uint8_t)b;
    ec->n++;
    return true;
}
static bool ec_const(value_t v)
{
    if(ec->nc >= EC_CONSTS) return false;
    ec->c[ec->nc] = v;
    return ec_step(EC_CONST, ec->nc++, 0, 0, 1);
}
static bool ec_expr(void);
static bool ec_primary(void)
{
    if(lst_starts(p) || mat_starts(p)) return false;
    if(!strncmp(p, "sigma(", 6) || !strncmp(p, "deriv(", 6) || !strncmp(p, "integ(", 6)) return false;
    if(*p == '(') {
        p++;
        if(*p == '(') ec->exact = true;
        if(!ec_expr()) return false;
        if(*p == ')') p++;
        return true;
    }
    for(unsigned i = 0; i < sizeof fns / sizeof *fns; i++) {
        if(*p != fns[i].name[0]) continue;
        size_t n = strlen(fns[i].name);
        if(strncmp(p, fns[i].name, n)) continue;
        p += n;
        int k = 0;                              /* as args(a, 3) */
        while(1) {
            if(k >= 3) return false;
            if(!ec_expr()) return false;
            k++;
            if(*p == ',') { p++; continue; }
            break;
        }
        if(*p == ')') p++;
        if(k != fns[i].nargs) return false;
        return ec_step(EC_FN, fns[i].fn, k, k, 1);
    }
    if(ext_find(X_FN, 0) >= 0) return false;
    if(!strncmp(p, "pi", 2)) { p += 2; ec->exact = true; return ec_const(pi_value()); }
    if(*p == 'i' || !strncmp(p, "Ans", 3)) return false;
    if(*p == 'e') { p++; return ec_const(inexact(M_E)); }
    int len, vi = var_index(p, &len);
    if(vi >= 0) { p += len; return ec_step(EC_VAR, vi, 0, 0, 1); }
    if(!((*p >= '0' && *p <= '9') || *p == '.')) return false;
    bool sd = saw_decimal;
    value_t v = number();
    if(err) return false;
    if(saw_decimal && !sd) ec->decimal = true;
    return ec_const(v);
}
static bool ec_postfix(void)
{
    if(!ec_primary()) return false;
    return *p != '!' && ext_find(X_POSTFIX, 0) < 0 && strncmp(p, "deg", 3);
}
static bool ec_power(void)
{
    if(!ec_postfix()) return false;
    if(*p == '^') {
        p++;
        bool neg = false;                       /* (as power()) */
        for(; *p == '-' || *p == '~' || *p == '+'; p++) neg ^= *p != '+';
        return ec_power() && (!neg || ec_step(EC_NEG, 0, 0, 1, 1)) && ec_step(EC_POW, 0, 0, 2, 1);
    }
    return true;
}
static bool ec_unary(void)
{
    if(*p == '-' || *p == '~') { p++; return ec_unary() && ec_step(EC_NEG, 0, 0, 1, 1); }
    if(*p == '+') { p++; return ec_unary(); }
    return ec_power();
}
static bool ec_implied(void)
{
    if(!ec_unary()) return false;
    while(starts_value(*p) && ext_find(X_INFIX, 14) < 0 && ext_find(X_INFIX, 15) < 0) {
        if((*p >= '0' && *p <= '9') || *p == '.') return false;     /* a Syntax ERROR: read the old way */
        if(!ec_unary() || !ec_step(EC_MUL, 0, 0, 2, 1)) return false;
    }
    return true;
}
static bool ec_infix(int level, bool (*next)(void)) { return next() && ext_find(X_INFIX, level) < 0; }
static bool ec_level9(void) { return ec_infix(9, ec_implied); }
static bool ec_term(void)
{
    if(!ec_level9()) return false;
    while(1) {
        if(*p == '*') { p++; if(!ec_level9() || !ec_step(EC_MUL, 0, 0, 2, 1)) return false; }
        else if(*p == '/') { p++; if(!ec_level9() || !ec_step(EC_DIV, 0, 0, 2, 1)) return false; }
        else return ext_find(X_INFIX, 11) < 0;
    }
}
static bool ec_sum(void)
{
    if(!ec_term()) return false;
    while(*p == '+' || *p == '-') {
        char op = *p++;
        if(!ec_term() || !ec_step(op == '+' ? EC_ADD : EC_SUB, 0, 0, 2, 1)) return false;
    }
    return true;
}
static bool ec_level13(void) { return ec_infix(13, ec_sum); }
static bool ec_level14(void) { return ec_infix(14, ec_level13); }
static bool ec_expr(void) { return ec_infix(15, ec_level14); }

/* the line for this text, read now if it is not kept; NULL: not one the cache takes */
static ec_line_t *ec_find(char const *ascii)
{
#ifdef M2_HOST
    static int off = -1;            /* SIM_NOEVCACHE=1: never (tests/opt1test.py compares the two) */
    if(off < 0) { extern char *getenv(char const *); off = getenv("SIM_NOEVCACHE") != NULL; }
    if(off) return NULL;
#endif
    if(inject || ev_busy || strlen(ascii) >= EC_TEXT) return NULL;
    for(int i = 0; i < EC_LINES; i++)
        if(ec_lines[i].exts == next_ext && ec_lines[i].text[0] && !strcmp(ec_lines[i].text, ascii))
            return ec_lines[i].ok ? &ec_lines[i] : NULL;
    ec = &ec_lines[ec_next];
    ec_next = (ec_next + 1) % EC_LINES;
    strcpy(ec->text, ascii);
    ec->exts = next_ext;
    ec->n = ec->nc = 0;
    ec->decimal = ec->exact = false;
    ec_sp = 0;
    char const *sp = p, *sr = ev_reason;    /* (reading it changes nothing a reading would not) */
    int se = err;
    bool sd = saw_decimal, so = ovf;
    p = ascii;
    err = EV_OK;
    ec->ok = ec_expr() && !*p && !err && ec_sp == 1;
    p = sp;
    err = se;
    saw_decimal = sd;
    ovf = so;
    ev_reason = sr;
    return ec->ok ? ec : NULL;
}

/* run the line's steps (ev_value's state already set as for a reading); false: an error was met */
static bool ec_run(ec_line_t const *l, value_t *out)
{
    value_t st[EC_DEPTH];
    int sp = 0;
    if(l->decimal) saw_decimal = true;
    if(l->exact) saw_exact = true;
    for(int i = 0; i < l->n; i++) {
        int a = l->s[i].a;
        switch(l->s[i].k) {
        case EC_CONST: st[sp++] = l->c[a]; break;
        case EC_VAR: if(ev_vars[a].kind) return false; st[sp++] = ev_vars[a]; break;
        case EC_NEG: st[sp - 1] = v_neg(st[sp - 1]); break;
        case EC_ADD: sp--; st[sp - 1] = v_add(st[sp - 1], st[sp]); break;
        case EC_SUB: sp--; st[sp - 1] = v_sub(st[sp - 1], st[sp]); break;
        case EC_MUL: sp--; st[sp - 1] = v_mul(st[sp - 1], st[sp]); break;
        case EC_DIV: sp--; st[sp - 1] = v_div(st[sp - 1], st[sp]); break;
        case EC_POW: sp--; st[sp - 1] = v_pow(st[sp - 1], st[sp]); break;
        case EC_FN: sp -= l->s[i].b; st[sp] = fn_apply(a, st + sp); sp++; break;
        }
        if(err) return false;
    }
    *out = st[0];
    return true;
}

/* V103PERF: the same steps for a graph's or a table's point, where x and all that comes of it is a plain decimal: such a value
   is its double (v NULL) and is not carried about as a value_t; what is still exact (2 in 2x, pi/3) goes through the same
   functions as in ec_run. The arithmetic is theirs, term for term, so the bits are too (tests/opt1test.py, v103perftest.py).
   1: *out is the value; 0: an error was met; -1: not for this (complex, a list, an overflow in an exact part): ec_run */
typedef struct { double d; value_t const *v; } eq_t;
static value_t const *eq_full(eq_t const *a, value_t *room)
{
    if(a->v) return a->v;
    *room = inexact(a->d);
    return room;
}
__attribute__((optimize("O2")))
static int ec_quick(ec_line_t const *l, double *out)
{
    value_t x[EC_DEPTH + 2], y[3];
    eq_t st[EC_DEPTH + 2], *t = st;             /* t: the top (st[0]: nothing) */
    if(l->decimal) saw_decimal = true;
    if(l->exact) saw_exact = true;
    for(int i = 0; i < l->n; i++) {
        int a = l->s[i].a, k = l->s[i].k;
        value_t const *v;
        if(k == EC_CONST || k == EC_VAR) {
            v = k == EC_VAR ? &ev_vars[a] : &l->c[a];
            if(v->kind || v->im) return -1;
            *++t = (eq_t){ v->d, v->exact ? v : NULL };
            continue;
        }
        if(k == EC_NEG) {
            if(!t->v) { t->d = -t->d; continue; }
            x[t - st] = v_neg(*t->v);
        }
        else if(k == EC_FN) {
            int n = l->s[i].b;
            t -= n - 1;
            if(n == 1 && !t->v) {
                double d = t->d, r = ev_angle == ANGLE_DEG ? d * M_PI / 180 : ev_angle == ANGLE_GRA ? d * M_PI / 200 : d;
                switch(a) {                     /* as fn_apply() */
                case 4: t->d = sin(r); continue;
                case 5: t->d = cos(r); continue;
                case 7: if(d < 0) return ev_complex ? -1 : 0; saw_exact = true; t->d = sqrt(d); continue;
                case 8: if(d <= 0) return ev_complex ? -1 : 0; t->d = log(d); continue;
                case 9: if(d <= 0) return ev_complex ? -1 : 0; t->d = log10(d); continue;
                case 13: if(d < 0) t->d = -d; continue;
                }
            }
            for(int j = 0; j < n; j++) y[j] = *eq_full(&t[j], &y[j]);
            x[t - st] = fn_apply(a, y);
        }
        else {
            eq_t const *b = t--;
            if(!t->v || !b->v) {
                double p = t->d, q = b->d;
                if(k == EC_ADD) p = p + q;
                else if(k == EC_SUB) p = p + -q;
                else if(k == EC_MUL) p = p * q;
                else if(k == EC_DIV) {
                    if(b->v ? b->v->n == 0 : q == 0) return 0;
                    p = p / q;
                }
                else {
                    bool zero = t->v ? t->v->n == 0 : p == 0;
                    if(p < 0 && q != floor(q)) goto full;
                    double d = pow(p, q);
                    if((fabs(d) >= 1e100 && isfinite(p) && isfinite(q)) || (zero && q <= 0)) return 0;
                    p = d;
                }
                *t = (eq_t){ p, NULL };
                continue;
            }
        full:;
            value_t const *p = eq_full(t, &y[0]), *q = eq_full(b, &y[1]);
            x[t - st] = k == EC_ADD ? v_add(*p, *q) : k == EC_SUB ? v_sub(*p, *q) : k == EC_MUL ? v_mul(*p, *q) :
                        k == EC_DIV ? v_div(*p, *q) : v_pow(*p, *q);
        }
        if(err) return 0;
        v = &x[t - st];
        if(ovf || v->kind || v->im) return -1;
        *t = (eq_t){ v->d, v->exact ? v : NULL };
    }
    *out = st[1].d;
    return 1;
}

/* V110IMPLICIT: a line's values over a box of x and Y (Graph&Table's Equation rows): interval arithmetic on
   the line cache's steps above. Every value the line takes in the box is in lo..hi (the range may be wider than
   the true one, never narrower). Returns -1: the line is not one the cache takes (use ev_value); 0: no value
   anywhere in the box; else EV_BOX_OK with EV_BOX_PART (part of the box has no value) and EV_BOX_JUMP (the line
   may jump there: a pole, tan). A box of one point (x0 == x1, y0 == y1) is the plain value, in doubles only. */
typedef struct { double a, b; } iv_t;
static int iv_fl;
#define IV_INF HUGE_VAL
static iv_t iv(double a, double b) { return a <= b ? (iv_t){ a, b } : (iv_t){ b, a }; }
static iv_t iv_none(void) { iv_fl |= 8; return (iv_t){ 0, 0 }; }
/* v cut to lo..hi (outside: no value) */
static iv_t iv_dom(iv_t v, double lo, double hi)
{
    if(v.b < lo || v.a > hi) return iv_none();
    if(v.a < lo) { v.a = lo; iv_fl |= EV_BOX_PART; }
    if(v.b > hi) { v.b = hi; iv_fl |= EV_BOX_PART; }
    return v;
}
static iv_t iv_mul(iv_t p, iv_t q)
{
    double c[4] = { p.a * q.a, p.a * q.b, p.b * q.a, p.b * q.b }, lo = IV_INF, hi = -IV_INF;
    for(int k = 0; k < 4; k++) {
        double v = isnan(c[k]) ? 0 : c[k];          /* 0 x infinity */
        if(v < lo) lo = v;
        if(v > hi) hi = v;
    }
    return (iv_t){ lo, hi };
}
static iv_t iv_inv(iv_t q)
{
    if(q.a > 0 || q.b < 0) return iv(1 / q.a, 1 / q.b);
    if(q.a == q.b) return iv_none();
    iv_fl |= EV_BOX_JUMP | EV_BOX_PART;
    return q.a == 0 ? (iv_t){ 1 / q.b, IV_INF } : q.b == 0 ? (iv_t){ -IV_INF, 1 / q.a } : (iv_t){ -IV_INF, IV_INF };
}
/* V200EQFAST: what sin, log, a power ... of a number was, kept by the number: a box's two sides are the corners of its
   quarters and of its neighbours, and after an arrow key they are the same numbers again (one table for all of them) */
/* (as whole numbers: in software floating point a comparison is a call, and so is memcmp) */
typedef union { double d; uint64_t u; uint32_t h[2]; } bits_t;
static inline bool same_bits(double a, double b) { bits_t x = { .d = a }, y = { .d = b }; return x.u == y.u; }
static inline bool no_num(double a) { bits_t x = { .d = a }; return x.u << 1 > 0xffe0000000000000ull; }
typedef struct { double x, e, r; double (*f)(double); } fk_t;
#define FK_N 512
static fk_t *fk;
static fk_t *fk_at(double (*f)(double), double x, double e)
{
    bits_t v = { .d = x };
    uint32_t h = (v.h[0] ^ v.h[1] * 0x9e3779b1u ^ (uint32_t)(uintptr_t)f * 5) * 0x85ebca6bu;
    fk_t *k = &fk[h >> 23];
    if(k->f == f && same_bits(k->x, x) && same_bits(k->e, e)) return k;
    k->x = x; k->e = e; k->f = f;
    k->r = f ? f(x) : pow(x, e);
    return k;
}
static double fkeep(double (*f)(double), double x) { return fk ? fk_at(f, x, 0)->r : f(x); }
static double pkeep(double x, double e) { return fk ? fk_at(NULL, x, e)->r : pow(x, e); }
/* a function rising (or falling) over all of v */
static inline bool iv_pt(iv_t const *v) { return same_bits(v->a, v->b); }
static iv_t iv_mono(iv_t v, double (*f)(double)) { double a = fkeep(f, v.a); return v.a == v.b ? (iv_t){ a, a } : iv(a, fkeep(f, v.b)); }
/* sin over v (radians) */
static iv_t iv_sin(iv_t v)
{
    if(!(v.b - v.a < 2 * M_PI)) return (iv_t){ -1, 1 };
    iv_t r = iv_mono(v, sin);
    if(v.a == v.b) return r;
    if(M_PI / 2 + 2 * M_PI * ceil((v.a - M_PI / 2) / (2 * M_PI)) <= v.b) r.b = 1;
    if(-M_PI / 2 + 2 * M_PI * ceil((v.a + M_PI / 2) / (2 * M_PI)) <= v.b) r.a = -1;
    return r;
}
/* t^e for a number e: e = k/d with d odd is a real root (as Calculate: (-8)^(1/3) = -2), else t >= 0 */
/* 0: not such a k/d; 1: k even; 2: k odd */
static int iv_root(double e)
{
    for(int d = 1; d < 10; d += 2) {
        double k = e * d;
        if(fabs(k - round(k)) > 1e-9 || fabs(k) > 1e6) continue;
        return fmod(fabs(round(k)), 2) == 1 ? 2 : 1;
    }
    return 0;
}
/* root: iv_root(q) for a number q */
static iv_t iv_pow(iv_t p, iv_t q, int root)
{
    if(root) {
        double e = q.a;
        bool odd = root == 2;
        double fa = pkeep(fabs(p.a), e), fb = iv_pt(&p) ? fa : pkeep(fabs(p.b), e);
        if(odd && p.a < 0) fa = -fa;
        if(odd && p.b < 0) fb = -fb;
        if(e == 0) return (iv_t){ 1, 1 };
        if(p.a < 0 && p.b > 0) {
            if(e < 0) { iv_fl |= EV_BOX_JUMP | EV_BOX_PART; return odd ? (iv_t){ -IV_INF, IV_INF } : (iv_t){ fa < fb ? fa : fb, IV_INF }; }
            return odd ? (iv_t){ fa, fb } : (iv_t){ 0, fa > fb ? fa : fb };
        }
        if(e < 0 && (p.a == 0 || p.b == 0)) { if(p.a == p.b) return iv_none(); iv_fl |= EV_BOX_JUMP | EV_BOX_PART; }
        return iv(fa, fb);
    }
    p = iv_dom(p, 0, IV_INF);
    if(iv_fl & 8) return p;
    return iv_mono(iv_mul(q, iv_mono(p, log)), exp);
}
static double iv_ang(void) { return ev_angle == ANGLE_RAD ? 1 : ev_angle == ANGLE_DEG ? M_PI / 180 : M_PI / 200; }
/* function fn of u; what it can't do is not asked for (iv_knows) */
static bool iv_knows(int fn) { return (fn >= 1 && fn <= 9) || fn == 13 || (fn >= 27 && fn <= 29); }
static iv_t iv_fn(int fn, iv_t u, double ang)
{
    switch(fn) {
    case 1: case 2:             /* asin, acos (in the angle unit) */
        u = iv_mono(iv_dom(u, -1, 1), fn == 1 ? asin : acos);
        return (iv_t){ u.a / ang, u.b / ang };
    case 3: u = iv_mono(u, atan); return (iv_t){ u.a / ang, u.b / ang };
    case 4: case 5: case 6: case 27: case 28: case 29: {
        u = iv_pt(&u) ? iv(u.a * ang, u.a * ang) : (iv_t){ u.a * ang, u.b * ang };
        if(fn == 6) {                    /* tan: a pole between */
            if(!(u.b - u.a < M_PI) || M_PI / 2 + M_PI * ceil((u.a - M_PI / 2) / M_PI) <= u.b) {
                if(u.a == u.b) return iv_none();
                iv_fl |= EV_BOX_JUMP | EV_BOX_PART;
                return (iv_t){ -IV_INF, IV_INF };
            }
            return iv_mono(u, tan);
        }
        iv_t s = { 0, 0 }, c = { 0, 0 };
        if(fn != 5 && fn != 28) s = iv_sin(u);
        if(fn != 4 && fn != 27) c = iv_sin((iv_t){ u.a + M_PI / 2, u.b + M_PI / 2 });
        return fn == 4 ? s : fn == 5 ? c : fn == 27 ? iv_inv(s) : fn == 28 ? iv_inv(c) : iv_mul(c, iv_inv(s));
    }
    case 7: return iv_mono(iv_dom(u, 0, IV_INF), sqrt);
    case 8: case 9:
        u = iv_mono(iv_dom(u, 0, IV_INF), log);
        return fn == 9 ? (iv_t){ u.a / 2.302585092994046, u.b / 2.302585092994046 } : u;
    case 13: return u.a >= 0 ? u : u.b <= 0 ? (iv_t){ -u.b, -u.a } : (iv_t){ 0, -u.a > u.b ? -u.a : u.b };
    }
    return u;
}
/* one step: p (and q) are its arguments. (For two plain numbers the ends are worked out once) */
__attribute__((optimize("O2")))
static iv_t iv_op(int k, int fn, iv_t p, iv_t q, double ang, int root)
{
    switch(k) {
    case EC_NEG: return (iv_t){ -p.b, -p.a };
    case EC_ADD: { double a = p.a + q.a; return (iv_t){ a, iv_pt(&p) && iv_pt(&q) ? a : p.b + q.b }; }
    case EC_SUB: { double a = p.a - q.b; return (iv_t){ a, iv_pt(&p) && iv_pt(&q) ? a : p.b - q.a }; }
    case EC_DIV: case EC_MUL:
        if(k == EC_DIV) q = iv_inv(q);
        if(iv_pt(&p) && iv_pt(&q)) { double a = p.a * q.a; if(no_num(a)) a = 0; return (iv_t){ a, a }; }
        return iv_mul(p, q);
    case EC_POW: return iv_pow(p, q, root < 0 ? q.a == q.b ? iv_root(q.a) : 0 : root);
    }
    return iv_fn(fn, p, ang);
}

/* The line as it is asked for thousands of times (V200EQFAST): its steps as nodes, the same one only once (cos(x) twice). What holds
   only x, or only Y, is worked out once for each side of a box and kept by its two ends (a slot): most lines are f(x) + g(y), and
   what is left for a box is one sum. The numbers are those of the steps one by one, to the last bit. */
typedef struct {
    uint8_t k, fn, dep;                 /* EC_*; dep: 1 x, 2 Y */
    int8_t p, q;                        /* its arguments, nodes before it */
    int8_t at;                          /* in its slot (what a node that holds more letters, or the line itself, asks for), or -1 */
    int8_t root;                        /* EC_POW: iv_root of a number */
    iv_t v;
} bn_t;
typedef struct { double a, b; uint8_t set, fl; iv_t r[]; } bs_t;
#define BS_N 256
typedef struct {
    char text[EC_TEXT];
    int exts, angle;
    double ang;
    uint8_t n, first3, none, fl;                /* fl: flags of the parts without letters */
    bool ok;                            /* false: a line for box_steps */
    uint8_t nf[2];                      /* how many a slot keeps, x and Y */
    uint32_t vars;                      /* the other letters in it */
    double var[29];
    uint8_t *slot[2];
    bn_t g[EC_STEPS];
} box_t;
static box_t *bx[2];
static int bx_at;
#define BS_SIZE(b, w) (sizeof(bs_t) + (b)->nf[w] * sizeof(iv_t))
static char const *box_text;             /* ev_box_hold */
static box_t *box_held;
static void box_drop(int i)
{
    if(!bx[i]) return;
    if(bx[i] == box_held) box_held = NULL;
    free(bx[i]->slot[0]); free(bx[i]->slot[1]); free(bx[i]);
    bx[i] = NULL;
}
void ev_box_forget(void)
{
    box_drop(0); box_drop(1);
    free(fk);
    fk = NULL;
}
static bool box_same(box_t const *b)
{
    if(b->angle != ev_angle || b->exts != next_ext) return false;
    for(int v = 0; b->vars >> v; v++)
        if((b->vars >> v) & 1 && (ev_vars[v].kind || ev_vars[v].im || memcmp(&b->var[v], &ev_vars[v].d, sizeof(double)))) return false;
    return true;
}
static bool box_read(box_t *b, ec_line_t const *l)
{
    int st[EC_DEPTH], sp = 0;
    for(int i = 0; i < l->n; i++) {
        int k = l->s[i].k, a = l->s[i].a;
        bn_t q = { .k = (uint8_t)k, .p = -1, .q = -1, .at = -1, .root = -1 };
        if(k == EC_CONST || (k == EC_VAR && a != 26 && a != 24)) {
            value_t const *c = k == EC_CONST ? &l->c[a] : &ev_vars[a];
            if(c->kind || c->im) return false;
            if(k == EC_VAR) { b->vars |= 1u << a; b->var[a] = c->d; }
            q.k = EC_CONST;
            q.v = (iv_t){ c->d, c->d };
        }
        else if(k == EC_VAR) { q.fn = (uint8_t)a; q.dep = a == 26 ? 1 : 2; }
        else {
            if(k == EC_FN) { if(l->s[i].b != 1 || !iv_knows(a)) return false; q.fn = (uint8_t)a; }
            if(k != EC_NEG && k != EC_FN) q.q = (int8_t)st[--sp];
            q.p = (int8_t)st[--sp];
            q.dep = b->g[q.p].dep | (q.q >= 0 ? b->g[q.q].dep : 0);
            if(k == EC_POW && !b->g[q.q].dep) q.root = (int8_t)iv_root(b->g[q.q].v.a);
            if(!q.dep) {
                iv_fl = 0;
                q.v = iv_op(k, q.fn, b->g[q.p].v, q.q >= 0 ? b->g[q.q].v : (iv_t){ 0, 0 }, b->ang, q.root);
                if(iv_fl & 8 || isnan(q.v.a) || isnan(q.v.b)) b->none = 1;
                b->fl |= iv_fl;
                q.k = EC_CONST; q.p = q.q = q.root = -1; q.fn = 0;
            }
        }
        int j = 0;
        while(j < b->n && (b->g[j].k != q.k || b->g[j].fn != q.fn || b->g[j].p != q.p || b->g[j].q != q.q
                           || (q.k == EC_CONST && memcmp(&b->g[j].v, &q.v, sizeof q.v)))) j++;
        if(j == b->n) b->g[b->n++] = q;
        st[sp++] = j;
    }
    /* the last node is the line (one worked out before it is moved up: x-x) */
    if(st[0] != b->n - 1) return false;
    for(int i = 0; i < b->n; i++) {
        bn_t *g = &b->g[i];
        for(int j = 0; j < 2; j++) {
            int a = j ? g->q : g->p;
            if(a >= 0 && g->dep == 3 && b->g[a].dep && b->g[a].dep != 3 && b->g[a].at < 0) b->g[a].at = (int8_t)b->nf[b->g[a].dep - 1]++;
        }
    }
    bn_t *g = &b->g[b->n - 1];
    if(g->dep == 1 || g->dep == 2) g->at = (int8_t)b->nf[g->dep - 1]++;
    while(b->first3 < b->n && b->g[b->first3].dep != 3) b->first3++;
    for(int w = 0; w < 2; w++) if(b->nf[w] && !(b->slot[w] = calloc(BS_N, BS_SIZE(b, w)))) return false;
    return true;
}
/* the line of this text; NULL: not one for box_find (box_steps does it) */
static box_t *box_find(char const *ascii)
{
    if(inject || ev_busy) return NULL;
    for(int k = 0; k < 2; k++) {
        box_t *b = bx[bx_at ^ k];
        if(!b || strcmp(b->text, ascii)) continue;
        if(!box_same(b)) { box_drop(bx_at ^ k); break; }
        bx_at ^= k;
        return b->ok ? b : NULL;
    }
    ec_line_t const *l = ec_find(ascii);
    if(!l) return NULL;
    if(!fk && (fk = malloc(FK_N * sizeof *fk))) memset(fk, 0xff, FK_N * sizeof *fk);
    bx_at ^= 1;
    if(bx[bx_at]) box_drop(bx_at);
    box_t *b = bx[bx_at] = calloc(1, sizeof *b);
    if(!b) return NULL;
    strcpy(b->text, ascii);
    b->exts = next_ext;
    b->angle = ev_angle;
    b->ang = iv_ang();
    b->ok = box_read(b, l);
    return b->ok ? b : NULL;
}
/* the parts with only x (w 0) or only Y between a and c */
__attribute__((optimize("O2")))
static bs_t *box_side(box_t *b, int w, double a, double c)
{
    bits_t h = { .d = a }, i = { .d = c };
    uint32_t n = (h.h[0] ^ h.h[1] * 0x9e3779b1u ^ i.h[0] * 0xc2b2ae35u ^ i.h[1] * 0x27d4eb2fu) * 0x85ebca6bu;
    bs_t *s = (bs_t *)(b->slot[w] + (n >> 24) * BS_SIZE(b, w));
    if(s->set && same_bits(s->a, a) && same_bits(s->b, c)) return s;
    s->a = a; s->b = c; s->set = 1;
    iv_fl = 0;
    for(int j = 0; j < b->n && !(iv_fl & 8); j++) {
        bn_t *g = &b->g[j];
        if(g->dep != w + 1) continue;
        g->v = g->k == EC_VAR ? iv(a, c) : iv_op(g->k, g->fn, b->g[g->p].v, g->q >= 0 ? b->g[g->q].v : (iv_t){ 0, 0 }, b->ang, g->root);
        if(no_num(g->v.a) || no_num(g->v.b)) iv_fl |= 8;
        if(g->at >= 0) s->r[g->at] = g->v;
    }
    s->fl = (uint8_t)iv_fl;
    return s;
}
__attribute__((optimize("O2")))
static int box_run(box_t *b, double x0, double x1, double y0, double y1, double *lo, double *hi)
{
    if(b->none) return 0;
    bs_t *s[2] = { NULL, NULL };
    int fl = b->fl;
    for(int w = 0; w < 2; w++) if(b->nf[w]) {
        s[w] = w ? box_side(b, 1, y0, y1) : box_side(b, 0, x0, x1);
        if(s[w]->fl & 8) return 0;
        fl |= s[w]->fl;
    }
    iv_fl = 0;
#define BOX_V(j) (b->g[j].at >= 0 ? s[b->g[j].dep - 1]->r[b->g[j].at] : b->g[j].v)
    for(int j = b->first3; j < b->n; j++) {
        bn_t *g = &b->g[j];
        if(g->dep != 3) continue;
        g->v = iv_op(g->k, g->fn, BOX_V(g->p), g->q >= 0 ? BOX_V(g->q) : (iv_t){ 0, 0 }, b->ang, g->root);
        if(iv_fl & 8 || no_num(g->v.a) || no_num(g->v.b)) return 0;
    }
    iv_t r = BOX_V(b->n - 1);
    *lo = r.a;
    *hi = r.b;
    return EV_BOX_OK | ((fl | iv_fl) & (EV_BOX_PART | EV_BOX_JUMP));
}
/* step by step: what box_find doesn't take */
static int box_steps(ec_line_t const *l, double x0, double x1, double y0, double y1, double *lo, double *hi)
{
    iv_t st[EC_DEPTH];
    int sp = 0;
    double ang = iv_ang();
    iv_fl = 0;
    for(int i = 0; i < l->n; i++) {
        int k = l->s[i].k, a = l->s[i].a;
        if(k == EC_CONST || k == EC_VAR) {
            value_t const *c = k == EC_CONST ? &l->c[a] : &ev_vars[a];
            if(k == EC_VAR && a == 26) st[sp++] = iv(x0, x1);
            else if(k == EC_VAR && a == 24) st[sp++] = iv(y0, y1);
            else { if(c->im || c->kind) return -1; st[sp++] = (iv_t){ c->d, c->d }; }
        }
        else {
            iv_t q = { 0, 0 };
            if(k == EC_FN) { sp -= l->s[i].b; if(l->s[i].b != 1 || !iv_knows(a)) return -1; }     /* (logb, root, the hyperbolic functions ...: point by point) */
            else { if(k != EC_NEG) q = st[--sp]; sp--; }
            st[sp] = iv_op(k, a, st[sp], q, ang, -1);
            sp++;
        }
        if(iv_fl & 8) return 0;
        if(isnan(st[sp - 1].a) || isnan(st[sp - 1].b)) return 0;
    }
    *lo = st[0].a;
    *hi = st[0].b;
    return EV_BOX_OK | (iv_fl & (EV_BOX_PART | EV_BOX_JUMP));
}
/* the same text is about to be asked for many times, and neither it nor a letter changes meanwhile (NULL: that is over) */
int ev_box_hold(char const *ascii)
{
    if(!ext_ready) { ext_ready = true; ev_init(); }
    box_held = ascii ? box_find(ascii) : NULL;
    box_text = box_held ? ascii : NULL;
    return box_held ? box_held->g[box_held->n - 1].dep : 3;
}
int ev_box(char const *ascii, double x0, double x1, double y0, double y1, double *lo, double *hi)
{
    if(ascii == box_text && box_held) return box_run(box_held, x0, x1, y0, y1, lo, hi);
    if(!ext_ready) { ext_ready = true; ev_init(); }
    box_t *b = box_find(ascii);
    if(b) return box_run(b, x0, x1, y0, y1, lo, hi);
    ec_line_t const *l = ec_find(ascii);
    return l ? box_steps(l, x0, x1, y0, y1, lo, hi) : -1;
}

/* V200G3D (eval.h): a line over a grid of two letters. The steps of the line cache as a list of nodes, each with the letters
   it depends on: what has none is worked out once (a value_t: a power's exact exponent counts), what has one of them once
   for each of its values, and only the rest at every point. In doubles, by the rules of the same functions: NAN where they
   set an error. What is not one of the few written out below goes through fn_apply and v_pow themselves. */
typedef struct {
    uint8_t k, fn, dep;             /* EC_*; dep: 1 the first letter, 2 the second */
    int8_t a[3];                    /* its arguments, nodes before it */
    int8_t at;                      /* dep 0: its value_t; else its row of values */
} gn_t;
struct ev_grid {
    int8_t lu, lv;
    uint8_t n;
    int16_t nv;
    int cx;                         /* Complex Mode */
    double deg;                     /* an angle to radians */
    gn_t *g;
    value_t *c;
    double const *V;                /* the second letter's values (the caller's) */
    double *r;                      /* n rows of nv + 1: the values, the last for one point */
    char *text;
};
static double gr_op(ev_grid_t const *g, gn_t const *q, double x, double y, double z)
{
    if(isnan(x) || (q->a[1] >= 0 && isnan(y)) || (q->a[2] >= 0 && isnan(z))) return NAN;
    double r;
    switch(q->k) {
    case EC_NEG: return -x;
    case EC_ADD: return x + y;
    case EC_SUB: return x - y;
    case EC_MUL: return x * y;
    case EC_DIV: return y == 0 ? NAN : x / y;
    case EC_POW:
        if(x == 0 && y <= 0) return NAN;
        if(y == 2) r = x * x;
        else if(y == 3) r = x * x * x;
        else if(x > 0 || y == floor(y)) r = pow(x, y);
        else break;
        return fabs(r) >= 1e100 ? NAN : r;
    case EC_FN:
        switch(q->fn) {
        case 4: return sin(x * g->deg);
        case 5: return cos(x * g->deg);
        case 7: return x < 0 ? NAN : sqrt(x);
        case 8: return x <= 0 ? NAN : log(x);
        case 13: return fabs(x);
        }
    }
    value_t a[3];
    double const d[3] = { x, y, z };
    for(int k = 0; k < 3; k++) a[k] = q->a[k] >= 0 && !g->g[q->a[k]].dep ? g->c[g->g[q->a[k]].at] : inexact(d[k]);
    int was = err;
    err = EV_OK;
    value_t v = q->k == EC_POW ? v_pow(a[0], a[1]) : fn_apply(q->fn, a);
    bool bad = err || v.im || v.kind;
    err = was;
    ovf = false;
    return bad ? NAN : v.d;
}
/* nodes that depend on what is in dep, for the values from..to - 1 of the second letter */
static void gr_run(ev_grid_t *g, int dep, int from, int to)
{
    int w = g->nv + 1;
    for(int i = 0; i < g->n; i++) {
        gn_t const *q = &g->g[i];
        if(q->dep != dep || q->k == EC_VAR) continue;
        double const *p[3];
        double c[3];
        int s[3];
        for(int k = 0; k < 3; k++) {
            gn_t const *a = q->a[k] < 0 ? NULL : &g->g[q->a[k]];
            c[k] = a && !a->dep ? g->c[a->at].d : 0;
            s[k] = a && a->dep & 2;
            p[k] = a && a->dep ? g->r + a->at * w + (s[k] ? from : 0) : &c[k];
        }
        double *o = g->r + q->at * w + (dep & 2 ? from : 0);
        for(int j = dep & 2 ? from : to - 1; j < to; j++, o++) {
            *o = gr_op(g, q, *p[0], *p[1], *p[2]);
            p[0] += s[0]; p[1] += s[1]; p[2] += s[2];
        }
    }
}
void ev_grid_close(ev_grid_t *g)
{
    if(!g) return;
    free(g->g); free(g->c); free(g->r); free(g->text); free(g);
}
ev_grid_t *ev_grid_open(char const *ascii, int lu, int lv, double const *V, int nv)
{
    if(!ext_ready) { ext_ready = true; ev_init(); }
    ec_line_t const *l = lt_on ? NULL : ec_find(ascii);
    if(!l) return NULL;
    ev_grid_t *g = calloc(1, sizeof *g);
    if(!g) return NULL;
    int nc = 0, nr = 0, sp = 0;
    int8_t st[EC_DEPTH];
    g->lu = lu; g->lv = lv; g->nv = nv; g->V = V; g->n = l->n;
    g->cx = ev_complex;
    g->deg = ev_angle == ANGLE_DEG ? M_PI / 180 : ev_angle == ANGLE_GRA ? M_PI / 200 : 1;
    g->g = calloc(l->n, sizeof *g->g);
    g->c = calloc(l->n, sizeof *g->c);
    g->text = strdup(ascii);
    if(!g->g || !g->c || !g->text) { ev_grid_close(g); return NULL; }
    int was = err;
    bool ok = true;
    err = EV_OK;
    for(int i = 0; i < l->n && ok; i++) {
        gn_t *q = &g->g[i];
        int a = l->s[i].a, na = l->s[i].k == EC_FN ? l->s[i].b : l->s[i].k == EC_NEG ? 1 : l->s[i].k <= EC_VAR ? 0 : 2;
        q->k = l->s[i].k; q->fn = a;
        q->a[0] = q->a[1] = q->a[2] = -1;
        sp -= na;
        for(int k = 0; k < na; k++) { q->a[k] = st[sp + k]; q->dep |= g->g[st[sp + k]].dep; }
        if(q->k == EC_VAR) q->dep = a == lu ? 1 : a == lv ? 2 : 0;
        if(q->dep) q->at = nr++;
        else {                      /* the same for every point */
            value_t x[3], *v = &g->c[q->at = nc++];
            for(int k = 0; k < na; k++) x[k] = g->c[g->g[q->a[k]].at];
            switch(q->k) {
            case EC_CONST: *v = l->c[a]; break;
            case EC_VAR: *v = ev_vars[a]; break;
            case EC_NEG: *v = v_neg(x[0]); break;
            case EC_ADD: *v = v_add(x[0], x[1]); break;
            case EC_SUB: *v = v_sub(x[0], x[1]); break;
            case EC_MUL: *v = v_mul(x[0], x[1]); break;
            case EC_DIV: *v = v_div(x[0], x[1]); break;
            case EC_POW: *v = v_pow(x[0], x[1]); break;
            default: *v = fn_apply(a, x);
            }
            ok = !err && !v->im && !v->kind;        /* (an error everywhere: ev_value says which) */
        }
        st[sp++] = i;
    }
    err = was;
    ovf = false;
    g->r = ok ? malloc((nr ? nr : 1) * (nv + 1) * sizeof(double)) : NULL;
    if(!g->r) { ev_grid_close(g); return NULL; }
    for(int i = 0; i < g->n; i++) if(g->g[i].k == EC_VAR && g->g[i].dep == 2)
        for(int j = 0; j < nv; j++) g->r[g->g[i].at * (nv + 1) + j] = V[j];
    gr_run(g, 2, 0, nv);
    return g;
}
/* a complex number on the way may end as a real one: there the line itself is asked */
static double gr_again(ev_grid_t const *g, double u, double v)
{
    double r;
    value_t ku = ev_vars[g->lu], kv = ku;
    ev_vars[g->lu] = inexact(u);
    if(g->lv >= 0) { kv = ev_vars[g->lv]; ev_vars[g->lv] = inexact(v); }
    bool ok = ev_value(g->text, &r) && isfinite(r);
    if(g->lv >= 0) ev_vars[g->lv] = kv;
    ev_vars[g->lu] = ku;
    return ok ? r : NAN;
}
static void gr_first(ev_grid_t *g, double u)      /* what depends on the first letter alone */
{
    for(int i = 0; i < g->n; i++) if(g->g[i].k == EC_VAR && g->g[i].dep == 1) g->r[g->g[i].at * (g->nv + 1)] = u;
    gr_run(g, 1, 0, 1);
}
void ev_grid_row(ev_grid_t *g, double u, double *out)
{
    gn_t const *q = &g->g[g->n - 1];
    gr_first(g, u);
    gr_run(g, 3, 0, g->nv);
    for(int j = 0; j < g->nv; j++) {
        double r = q->dep ? g->r[q->at * (g->nv + 1) + (q->dep & 2 ? j : 0)] : g->c[q->at].d;
        out[j] = isfinite(r) ? r : g->cx ? gr_again(g, u, g->lv < 0 ? 0 : g->V[j]) : NAN;
    }
}
double ev_grid_point(ev_grid_t *g, double u, double v)
{
    gn_t const *q = &g->g[g->n - 1];
    int w = g->nv + 1;
    for(int i = 0; i < g->n; i++) if(g->g[i].k == EC_VAR && g->g[i].dep == 2) g->r[g->g[i].at * w + g->nv] = v;
    gr_first(g, u);
    gr_run(g, 2, g->nv, w);
    gr_run(g, 3, g->nv, w);
    double r = q->dep ? g->r[q->at * w + (q->dep & 2 ? g->nv : 0)] : g->c[q->at].d;
    if(isfinite(r)) return r;
    return g->cx ? gr_again(g, u, v) : NAN;
}

int ev_value_err;
bool ev_value(char const *ascii, double *out)
{
    COST(COST_EVAL);
    if(!ext_ready) { ext_ready = true; ev_init(); }
    if(STOPPED()) { ev_value_err = EV_STOP; *out = 0; return false; }      /* V200STOP */
    char const *sp = p;
    int se = err;
    p = ascii;
    ovf = false;
    err = EV_OK;
    saw_decimal = saw_exact = false;
    ec_line_t const *l = lt_on ? NULL : ec_find(ascii);      /* OPT1: read once (above) */
    if(!ev_busy) mat_begin();
    ev_busy++;
    value_t v; v.dec = 0;
    char const *sr = ev_reason;
    int q = l ? ec_quick(l, &v.d) : 0;      /* V103PERF */
    if(q > 0) v.im = 0, v.kind = 0;
    else if(q < 0) ovf = false, err = EV_OK, ev_reason = sr;
    if(q > 0) p += strlen(p);
    else if(!l || !q || !ec_run(l, &v)) {
        if(l) { ovf = false; err = EV_OK; saw_decimal = saw_exact = false; ev_reason = sr; }   /* an error: the reading's own */
        v = expr();
    }
    else p += strlen(p);                    /* (all of it read, as expr() leaves it) */
    ev_busy--;
    bool ok = !err && !*p && !v.im && !v.kind;
    ev_value_err = err ? err : *p ? EV_SYNTAX : ok ? EV_OK : EV_MATH;     /* V1GRAPH */
    *out = v.d;
    p = sp;
    err = se;
    return ok;
}

uint32_t ev_letters(char const *ascii)
{
    double v;
    bool was = lt_on;
    uint32_t r0 = lt_read, b0 = lt_bound;
    lt_on = true;
    lt_read = lt_bound = 0;
    ev_value(ascii, &v);
    uint32_t got = lt_read;
    lt_on = was;
    lt_read = r0;
    lt_bound = b0;
    return got;
}

/* A number as plain text with sig significant digits, trailing zeros cut
   (no float printf: fxlibc cannot print doubles). neg: the minus to use. */
/* V103PERF: an axis, a table, a readout write dozens of numbers a frame, and each took a pow, a log10 and thirty 64-bit divisions
   without an FPU. A power of ten is pow's own value, kept; the exponent is found among them, and by log10 where v is so near one
   that its rounding decides (so every text is what it was: tests/v103perftest.py) */
#define P10 24
static double p10(int e)
{
    static double kept[2 * P10 + 1];
    if(e < -P10 || e > P10) return pow(10, e);
    double *k = &kept[e + P10];
    if(!*k) *k = pow(10, e);
    return *k;
}
static int e10(double v)
{
    int b;
    frexp(v, &b);                                   /* 2^(b-1) <= v < 2^b */
    int e = ((b - 1) * 1233) >> 12;                 /* (log10 2: this or one more) */
    if(e < -P10 || e >= P10) return (int)floor(log10(v));
    if(v >= p10(e + 1)) e++;
    if(v < p10(e) * (1 + 1e-9) || v > p10(e + 1) * (1 - 1e-9)) return (int)floor(log10(v));
    return e;
}
void ev_num_text(double v, int sig, char neg, char *out, int size)
{
    char buf[48];
    int n = 0;
    if(isnan(v) || isinf(v)) { snprintf(out, size, "?"); return; }
    if(v == 0) { snprintf(out, size, "0"); return; }
    if(v < 0) { buf[n++] = neg; v = -v; }
    int e = e10(v);
    double scaled = v / p10(e - (sig - 1));
    if(neg == '-' && sig < 10) scaled *= 1 + 1e-13;     /* EDXFIX9: a Working's 2.675 to 3 figures is 2.68 (Casio's own display: as measured) */
    long long m = (long long)(scaled + 0.5);
    long long lim = 1; for(int i = 0; i < sig; i++) lim *= 10;
    if(m >= lim) { m /= 10; e++; }
    char d[20];
    uint32_t part = (uint32_t)(m % 1000000000);     /* nine digits at a time */
    m /= 1000000000;
    for(int i = sig - 1, k = 0; i >= 0; i--) {
        if(k++ == 9) { part = (uint32_t)(m % 1000000000); m /= 1000000000; k = 1; }
        d[i] = '0' + part % 10;
        part /= 10;
    }
    int last = sig - 1;
    while(last > 0 && d[last] == '0') last--;
    if(e >= sig || e < -4) {
        buf[n++] = d[0];
        if(last > 0) { buf[n++] = '.'; for(int i = 1; i <= last; i++) buf[n++] = d[i]; }
        n += snprintf(buf + n, sizeof buf - n, "E%d", e);
    }
    else if(e >= 0) {
        for(int i = 0; i <= e; i++) buf[n++] = i <= last || i <= e ? d[i] : '0';
        if(last > e) { buf[n++] = '.'; for(int i = e + 1; i <= last; i++) buf[n++] = d[i]; }
    }
    else {
        buf[n++] = '0'; buf[n++] = '.';
        for(int i = 0; i < -e - 1; i++) buf[n++] = '0';
        for(int i = 0; i <= last; i++) buf[n++] = d[i];
    }
    if(n > size - 1) n = size - 1;
    memcpy(out, buf, n);
    out[n] = 0;
}

/* GT4: a value worked out inside the line being evaluated (a function
   memory's formula: fn_fnmem.c). Errors stay raised for the line. */
bool ev_inner(char const *ascii, value_t *out)
{
    char const *save = p;
    p = ascii;
    value_t v = expr();
    if(!err && *p) err = EV_SYNTAX, ev_reason = "Something is in the wrong place";
    p = save;
    *out = v;
    return !err;
}
