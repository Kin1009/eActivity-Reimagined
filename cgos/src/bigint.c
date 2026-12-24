/* CG100+ (+ mode): exact whole-number arithmetic with no size limit.

   bi_line() re-reads the ASCII form of a line (see m2_to_ascii) by eval.c's
   priorities and works it out with fractions of whole numbers of any size.
   Anything else in the line (pi, sin, a root that does not come out, lists)
   makes it give up, and Calculate keeps Casio's own result.
   Numbers are base 10^9 limbs, least significant first. They live in a pool
   on the heap: a number is 1.2 KB, too much for the calculator's stack. */
#include "bigint.h"
#include "eval.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define BASE 1000000000u
#define MAXLIMBS (BI_DIGITS / 9)

typedef struct { int neg, n; uint32_t d[MAXLIMBS + 1]; } big_t;
typedef struct { big_t *n, *d; } rat_t;         /* n/d, d > 0, in lowest terms */

bool bi_too_long;
static char const *p;
static int fail;
static bool saw_dec;

//--- The pool ---------------------------------------------------------------------

#define POOL 160
static big_t *pool;
static int top;

static big_t *tmp(void)
{
    if(top >= POOL) { fail = 1; return &pool[POOL - 1]; }      /* (too deep a line: it gives up) */
    big_t *b = &pool[top++];
    b->neg = b->n = 0;
    return b;
}
static rat_t rtmp(void)
{
    rat_t r;
    r.n = tmp();
    r.d = tmp();
    r.d->n = 1; r.d->d[0] = 1;
    return r;
}
static void copy(big_t *a, big_t const *b)
{
    if(a == b) return;
    a->neg = b->neg; a->n = b->n;
    memcpy(a->d, b->d, b->n * sizeof b->d[0]);
}
static void too_long(void) { fail = 1; bi_too_long = true; }

//--- Whole numbers ----------------------------------------------------------------

static void trim(big_t *a)
{
    while(a->n > 0 && a->d[a->n - 1] == 0) a->n--;
    if(a->n == 0) a->neg = 0;
}

static void set_u(big_t *a, uint64_t v)
{
    a->neg = 0; a->n = 0;
    while(v) { a->d[a->n++] = v % BASE; v /= BASE; }
}
static void set_i(big_t *a, int64_t v)
{
    set_u(a, v < 0 ? -(uint64_t)v : (uint64_t)v);
    a->neg = v < 0;
}

static int cmp_abs(big_t const *a, big_t const *b)
{
    if(a->n != b->n) return a->n < b->n ? -1 : 1;
    for(int i = a->n - 1; i >= 0; i--)
        if(a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1;
    return 0;
}

/* r may be a or b, here and below */
static void add_abs(big_t *r, big_t const *a, big_t const *b)
{
    uint32_t c = 0;
    int n = a->n > b->n ? a->n : b->n, an = a->n, bn = b->n;
    for(int i = 0; i < n; i++) {
        c += (i < an ? a->d[i] : 0) + (i < bn ? b->d[i] : 0);      /* (below 2^31) */
        r->d[i] = c >= BASE ? c - BASE : c;
        c = c >= BASE;
    }
    r->n = n;
    if(c) r->d[r->n++] = c;
    if(r->n > MAXLIMBS) { r->n = MAXLIMBS; too_long(); }
}

/* |a| >= |b| */
static void sub_abs(big_t *r, big_t const *a, big_t const *b)
{
    int32_t c = 0;
    int n = a->n, bn = b->n;
    for(int i = 0; i < n; i++) {
        c += (int32_t)a->d[i] - (int32_t)(i < bn ? b->d[i] : 0);
        if(c < 0) { r->d[i] = (uint32_t)(c + (int32_t)BASE); c = -1; }
        else { r->d[i] = (uint32_t)c; c = 0; }
    }
    r->n = n;
}

static void add(big_t *r, big_t const *a, big_t const *b, int bneg)
{
    int neg = a->neg;
    if(neg == bneg) add_abs(r, a, b);
    else if(cmp_abs(a, b) >= 0) sub_abs(r, a, b);
    else { sub_abs(r, b, a); neg = bneg; }
    r->neg = neg;
    trim(r);
}

static void mul(big_t *r, big_t const *a, big_t const *b)
{
    static uint32_t t[2 * MAXLIMBS + 2];
    int an = a->n, bn = b->n, neg = a->neg != b->neg;
    if(an + bn > MAXLIMBS + 1) { if(an && bn) too_long(); return; }
    memset(t, 0, sizeof t[0] * (an + bn + 1));
    for(int i = 0; i < an; i++) {
        uint64_t c = 0;
        for(int j = 0; j < bn; j++) {
            c += (uint64_t)a->d[i] * b->d[j] + t[i + j];
            uint64_t q = c / BASE;
            t[i + j] = (uint32_t)(c - q * BASE); c = q;
        }
        t[i + bn] = (uint32_t)c;
    }
    r->n = an + bn;
    memcpy(r->d, t, sizeof t[0] * r->n);
    r->neg = neg;
    trim(r);
    if(r->n > MAXLIMBS) { r->n = MAXLIMBS; too_long(); }
}

static void mul_small(big_t *a, uint32_t k)
{
    uint64_t c = 0;
    for(int i = 0; i < a->n; i++) {
        c += (uint64_t)a->d[i] * k;
        uint64_t q = c / BASE;
        a->d[i] = (uint32_t)(c - q * BASE); c = q;
    }
    while(c) {
        if(a->n >= MAXLIMBS) { too_long(); return; }
        a->d[a->n++] = c % BASE; c /= BASE;
    }
    trim(a);
}

/* a / small divisor; returns the remainder */
static uint32_t div_small(big_t *a, uint32_t d)
{
    uint64_t r = 0;
    for(int i = a->n - 1; i >= 0; i--) {
        r = r * BASE + a->d[i];
        uint64_t q = r / d;
        a->d[i] = (uint32_t)q;
        r -= q * d;
    }
    trim(a);
    return (uint32_t)r;
}
static uint32_t mod_small(big_t const *a, uint32_t d)
{
    uint64_t r = 0;
    for(int i = a->n - 1; i >= 0; i--) r = (r * BASE + a->d[i]) % d;
    return (uint32_t)r;
}

/* |a| = q |b| + m, 0 <= m < |b| (Knuth's algorithm D). q or m may be NULL, or a or b */
static void divide(big_t *q, big_t *m, big_t const *a, big_t const *b)
{
    static uint32_t u[2 * MAXLIMBS + 3], v[MAXLIMBS + 1], w[2 * MAXLIMBS + 2];
    if(b->n == 0) { fail = 1; return; }
    int n = b->n, k = a->n - n;
    if(cmp_abs(a, b) < 0) {
        if(m) { copy(m, a); m->neg = 0; }
        if(q) set_u(q, 0);
        return;
    }
    uint32_t f = BASE / (b->d[n - 1] + 1);              /* v's first limb at least BASE/2 */
    uint64_t c = 0;
    for(int i = 0; i < a->n; i++) { c += (uint64_t)a->d[i] * f; u[i] = c % BASE; c /= BASE; }
    u[a->n] = (uint32_t)c;
    c = 0;
    for(int i = 0; i < n; i++) { c += (uint64_t)b->d[i] * f; v[i] = c % BASE; c /= BASE; }
    for(int j = k; j >= 0; j--) {
        uint64_t t = (uint64_t)u[j + n] * BASE + u[j + n - 1];
        uint64_t qh = t / v[n - 1], rh = t - qh * v[n - 1];
        while(qh >= BASE || (n > 1 && qh * v[n - 2] > rh * BASE + u[j + n - 2])) {
            qh--; rh += v[n - 1];
            if(rh >= BASE) break;
        }
        uint64_t carry = 0;
        int64_t bor = 0;
        for(int i = 0; i < n; i++) {
            carry += qh * v[i];
            uint64_t cq = carry / BASE;
            int64_t s = (int64_t)u[i + j] - (int64_t)(carry - cq * BASE) + bor;
            bor = s < 0 ? -1 : 0;
            u[i + j] = (uint32_t)(s < 0 ? s + BASE : s);
            carry = cq;
        }
        int64_t s = (int64_t)u[j + n] - (int64_t)carry + bor;
        u[j + n] = (uint32_t)(s < 0 ? s + BASE : s);
        if(s < 0) {                                     /* one too many: b is added back */
            qh--;
            uint32_t cc = 0;
            for(int i = 0; i < n; i++) {
                cc += u[i + j] + v[i];
                u[i + j] = cc >= BASE ? cc - BASE : cc;
                cc = cc >= BASE;
            }
            u[j + n] = (u[j + n] + cc) % BASE;
        }
        w[j] = (uint32_t)qh;
    }
    if(m) {
        uint64_t r = 0;
        for(int i = n - 1; i >= 0; i--) { r = r * BASE + u[i]; m->d[i] = (uint32_t)(r / f); r %= f; }
        m->n = n; m->neg = 0;
        trim(m);
    }
    if(q) {
        memcpy(q->d, w, sizeof w[0] * (k + 1));
        q->n = k + 1; q->neg = 0;
        trim(q);
    }
}

static bool is_one(big_t const *a) { return a->n == 1 && a->d[0] == 1 && !a->neg; }

/* r = gcd(|a|, |b|) */
static void gcd(big_t *r, big_t const *a, big_t const *b)
{
    int at = top;
    big_t *x = tmp(), *y = tmp();
    copy(x, a); copy(y, b);
    x->neg = y->neg = 0;
    while(y->n > 2 && !fail) {
        divide(NULL, x, x, y);
        big_t *t = x; x = y; y = t;
    }
    if(y->n && !fail) {                                 /* the end in plain numbers */
        divide(NULL, x, x, y);
        uint64_t u = y->d[0] + (y->n > 1 ? (uint64_t)y->d[1] * BASE : 0);
        uint64_t v = x->n ? x->d[0] + (x->n > 1 ? (uint64_t)x->d[1] * BASE : 0) : 0;
        while(v) { uint64_t t = u % v; u = v; v = t; }
        set_u(x, u);
    }
    copy(r, x);
    top = at;
}

static bool to_u32(big_t const *a, uint32_t *v)
{
    *v = a->n ? a->d[0] : 0;
    return a->n <= 1 && !a->neg;
}

static void ipow(big_t *r, big_t const *a, uint32_t n)
{
    int at = top;
    big_t *b = tmp(), *acc = tmp();
    copy(b, a);
    set_u(acc, 1);
    if(b->n == 0 || is_one(b)) { if(n) copy(acc, b); n = 0; }
    if(b->n == 1 && b->d[0] == 1 && b->neg) { if(n & 1) copy(acc, b); n = 0; }
    while(n && !fail) {
        if(n & 1) mul(acc, acc, b);
        n >>= 1;
        if(n) mul(b, b, b);
    }
    copy(r, acc);
    top = at;
}

/* log10 |a| */
static double lg(big_t const *a)
{
    if(!a->n) return -1e9;
    double m = 0;
    for(int i = a->n - 1; i >= 0 && i >= a->n - 3; i--) m = m * 1e9 + a->d[i];
    return log10(m) + 9.0 * (a->n > 3 ? a->n - 3 : 0);
}

/* r = the k-th root of a >= 0, if it comes out (Newton from above) */
static bool root(big_t *r, big_t const *a, uint32_t k)
{
    if(k == 1 || a->n == 0 || is_one(a)) { copy(r, a); return true; }
    if(k == 0 || a->neg) return false;
    double l = lg(a) / k;
    if(l < 0.3) return false;                           /* (below 2) */
    int at = top, e = (int)l - 14;
    big_t *x = tmp(), *t = tmp(), *y = tmp();
    if(e < 0) e = 0;
    set_u(x, (uint64_t)(pow(10, l - e) * (1 + 1e-9)) + 2);
    for(; e >= 9; e -= 9) mul_small(x, BASE);
    for(; e > 0; e--) mul_small(x, 10);
    while(!fail) {                                      /* y = ((k-1) x + a / x^(k-1)) / k, down to the root */
        ipow(t, x, k - 1);
        divide(t, NULL, a, t);
        copy(y, x);
        mul_small(y, k - 1);
        add(y, y, t, 0);
        div_small(y, k);
        if(cmp_abs(y, x) >= 0) break;
        copy(x, y);
    }
    if(!fail) ipow(t, x, k);
    bool ok = !fail && cmp_abs(t, a) == 0;
    copy(r, x);
    top = at;
    return ok;
}

//--- Fractions --------------------------------------------------------------------

static bool whole(rat_t a) { return is_one(a.d); }

static void lowest(rat_t r)
{
    if(fail || is_one(r.d)) return;
    if(r.d->neg) { r.d->neg = 0; if(r.n->n) r.n->neg = !r.n->neg; }
    int at = top;
    big_t *g = tmp();
    gcd(g, r.n, r.d);
    if(!fail && !is_one(g)) {
        int neg = r.n->neg;
        divide(r.n, NULL, r.n, g);
        divide(r.d, NULL, r.d, g);
        r.n->neg = r.n->n ? neg : 0;
    }
    top = at;
}
static void rcopy(rat_t r, rat_t a) { copy(r.n, a.n); copy(r.d, a.d); }

static void radd(rat_t r, rat_t a, rat_t b, bool minus)
{
    if(whole(a) && whole(b)) { add(r.n, a.n, b.n, minus ? b.n->n && !b.n->neg : b.n->neg); return; }
    int at = top;
    big_t *x = tmp(), *y = tmp();
    mul(x, a.n, b.d);
    mul(y, b.n, a.d);
    mul(r.d, a.d, b.d);
    add(r.n, x, y, minus ? y->n && !y->neg : y->neg);
    top = at;
    lowest(r);
}
static void rmul(rat_t r, rat_t a, rat_t b)
{
    bool w = whole(a) && whole(b);
    mul(r.n, a.n, b.n);
    if(!w) { mul(r.d, a.d, b.d); lowest(r); }
}
static void rinv(rat_t r)
{
    if(!r.n->n) { fail = 1; return; }
    int at = top;
    big_t *t = tmp();
    copy(t, r.n); copy(r.n, r.d); copy(r.d, t);
    top = at;
    r.n->neg = r.d->neg;
    r.d->neg = 0;
}
static void rdiv(rat_t r, rat_t a, rat_t b)
{
    int at = top;
    rat_t t = rtmp();
    rcopy(t, b);
    rinv(t);
    if(!fail) rmul(r, a, t);
    top = at;
}

/* r ^ (n/d): whole powers, and roots that come out */
static void rpow(rat_t r, rat_t e)
{
    uint32_t n, d;
    int neg = e.n->neg;
    e.n->neg = 0;
    if(!to_u32(e.d, &d)) { fail = 1; return; }
    if(!to_u32(e.n, &n)) {
        /* (a power past 10^9 comes out only for 0, 1 and -1) */
        if(whole(r) && r.n->n == 1 && r.n->d[0] == 1 && d == 1) n = e.n->d[0] & 1;
        else { if(d == 1 && !neg && r.n->n) too_long(); fail = 1; return; }
    }
    if(!r.n->n && !n) { fail = 1; return; }             /* 0^0 */
    if(d > 1) {
        bool odd = (d & 1) && r.n->neg;                 /* (the cube root of -8) */
        if(odd) r.n->neg = 0;
        if(!root(r.n, r.n, d) || !root(r.d, r.d, d)) { fail = 1; return; }
        if(odd) r.n->neg = 1;
    }
    ipow(r.n, r.n, n);
    if(!whole(r)) ipow(r.d, r.d, n);
    if(neg && !fail) rinv(r);
}

/* towards zero (down with floor_) */
static void rint_(rat_t r, bool floor_)
{
    if(whole(r)) return;
    int neg = r.n->neg;
    divide(r.n, NULL, r.n, r.d);                        /* (in lowest terms: it never comes out) */
    set_u(r.d, 1);
    if(neg && floor_) {
        int at = top;
        big_t *one = tmp();
        set_u(one, 1);
        r.n->neg = 0;
        add_abs(r.n, r.n, one);
        top = at;
    }
    r.n->neg = r.n->n ? neg : 0;
}

//--- Ans and the memories ---------------------------------------------------------

/* The long value behind ev_ans (29) and ev_vars[0..28]: it counts while the double is the one it was kept with */
typedef struct { uint32_t *d; int nn, nd, neg; double at; } kept_t;
static kept_t kept[30];
static kept_t last;                     /* the last line's value */
static int last_var;

static void kept_free(kept_t *k) { free(k->d); memset(k, 0, sizeof *k); }
static bool kept_set(kept_t *k, big_t const *n, big_t const *d, double at)
{
    kept_free(k);
    k->d = malloc(sizeof(uint32_t) * (n->n + d->n));
    if(!k->d) return false;
    memcpy(k->d, n->d, sizeof(uint32_t) * n->n);
    memcpy(k->d + n->n, d->d, sizeof(uint32_t) * d->n);
    k->nn = n->n; k->nd = d->n; k->neg = n->neg; k->at = at;
    return true;
}
static value_t const *slot(int i) { return i == 29 ? &ev_ans : &ev_vars[i]; }

/* Ans and the memories as they were before the evaluator worked the line out: it has stored its own answer
   by the time bi_line runs, and "Ans x 2" there would read that */
static value_t before[30];
static bool before_set;
void bi_before(void)
{
    for(int i = 0; i < 30; i++) before[i] = *slot(i);
    before_set = true;
}

static void memory(rat_t r, int i)
{
    value_t const *v = before_set ? &before[i] : slot(i);
    kept_t const *k = &kept[i];
    if(v->kind || v->im != 0) { fail = 1; return; }
    if(k->d && k->at == v->d) {
        memcpy(r.n->d, k->d, sizeof(uint32_t) * k->nn);
        memcpy(r.d->d, k->d + k->nn, sizeof(uint32_t) * k->nd);
        r.n->n = k->nn; r.d->n = k->nd; r.n->neg = k->neg;
        return;
    }
    if(v->exact && v->n == 0) return;                   /* 0 */
    if(v->exact && v->n == 1 && v->t[0].s == 1 && !v->t[0].pi) {
        set_i(r.n, v->t[0].p);
        set_u(r.d, (uint64_t)v->t[0].q);
        return;
    }
    fail = 1;                                           /* (a decimal: its last digits are not known) */
}

//--- The line ---------------------------------------------------------------------

static void expr(rat_t r);
static void unary(rat_t r);

static void number(rat_t r)
{
    bool any = false;
    int places = -1;
    uint32_t a = 0, k = 1;
    for(; (*p >= '0' && *p <= '9') || *p == '.'; p++) {
        if(*p == '.') { if(places >= 0) { fail = 1; return; } places = 0; saw_dec = true; continue; }
        any = true;
        a = a * 10 + (*p - '0'); k *= 10;
        if(places >= 0) places++;
        if(k == BASE) {
            int at = top;
            big_t *t = tmp();
            set_u(t, a);
            mul_small(r.n, k); add(r.n, r.n, t, 0);
            top = at;
            a = 0; k = 1;
        }
    }
    if(!any) { fail = 1; return; }
    if(k > 1) {
        int at = top;
        big_t *t = tmp();
        set_u(t, a);
        mul_small(r.n, k); add(r.n, r.n, t, 0);
        top = at;
    }
    for(; places > 0; places--) mul_small(r.d, 10);
    lowest(r);
}

/* the values of a function, after its "(" */
static int args(rat_t *a, int max)
{
    int n = 0;
    while(!fail) {
        if(n == max) { fail = 1; break; }
        a[n] = rtmp();
        expr(a[n++]);
        if(*p == ',') { p++; continue; }
        if(*p == ')') p++;
        else if(*p) fail = 1;
        break;
    }
    return n;
}

/* Rmdr and MOD: never negative; Int/: towards zero (as the OS: fn_num.c) */
static void rmdr(rat_t r, rat_t a, rat_t b)
{
    if(!whole(a) || !whole(b) || !b.n->n) { fail = 1; return; }
    int neg = a.n->neg, at = top;
    big_t *m = tmp(), *d = tmp();
    copy(d, b.n);
    d->neg = 0;
    divide(NULL, m, a.n, d);
    if(neg && m->n) sub_abs(m, d, m);
    trim(m);
    copy(r.n, m);
    top = at;
}
static void intdiv(rat_t r, rat_t a, rat_t b)
{
    if(!whole(a) || !whole(b) || !b.n->n) { fail = 1; return; }
    int neg = a.n->neg != b.n->neg;
    divide(r.n, NULL, a.n, b.n);
    r.n->neg = r.n->n ? neg : 0;
}

/* a^e mod m */
static void mod_exp(rat_t r, rat_t a, rat_t e, rat_t m)
{
    if(!whole(e) || e.n->neg) { fail = 1; return; }
    rmdr(a, a, m);
    if(fail) return;
    int at = top;
    /* (a product must fit: the modulus has half the digits at most) */
    if(2 * m.n->n > MAXLIMBS) { too_long(); return; }
    big_t *x = tmp(), *b = tmp(), *n = tmp();
    m.n->neg = 0;
    set_u(x, 1); copy(b, a.n); copy(n, e.n);
    divide(NULL, x, x, m.n);
    while(n->n && !fail) {
        uint32_t bits = div_small(n, 1u << 16);
        for(int i = 0; i < 16 && (bits || n->n); i++, bits >>= 1) {
            if(bits & 1) { mul(x, x, b); divide(NULL, x, x, m.n); }
            mul(b, b, b); divide(NULL, b, b, m.n);
        }
    }
    copy(r.n, x);
    top = at;
}

static void choose(rat_t r, rat_t a, rat_t b, bool comb)
{
    uint32_t n, k;
    if(!whole(a) || !whole(b) || !to_u32(a.n, &n) || !to_u32(b.n, &k) || k > n) { fail = 1; return; }
    if(comb && k > n - k) k = n - k;
    set_u(r.n, 1);
    for(uint32_t i = 1; i <= k && !fail; i++) {
        mul_small(r.n, comb ? n - k + i : n - i + 1);
        if(comb) div_small(r.n, i);
    }
}

static struct { char const *name; int fn, nargs; } const fns[] = {
    { "GCD(", 1, 2 }, { "LCM(", 2, 2 }, { "MOD(", 3, 2 }, { "MOD_Exp(", 4, 3 }, { "abs(", 5, 1 }, { "Int(", 6, 1 },
    { "Intg(", 7, 1 }, { "Frac(", 8, 1 }, { "sqrt(", 9, 1 }, { "root(", 10, 2 }, { "mixed(", 11, 3 },
};

static void call(rat_t r, int fn, rat_t *a)
{
    int at = top;
    switch(fn) {
    case 1: case 2:
        if(!whole(a[0]) || !whole(a[1])) { fail = 1; return; }
        gcd(r.n, a[0].n, a[1].n);
        if(fn == 1 || !r.n->n || fail) break;           /* (LCM with 0: 0, as the gcd of two zeros) */
        if(!a[0].n->n || !a[1].n->n) { set_u(r.n, 0); break; }
        divide(a[0].n, NULL, a[0].n, r.n);
        a[0].n->neg = a[1].n->neg = 0;
        mul(r.n, a[0].n, a[1].n);
        break;
    case 3: rmdr(r, a[0], a[1]); break;
    case 4: mod_exp(r, a[0], a[1], a[2]); break;
    case 5: rcopy(r, a[0]); r.n->neg = 0; break;
    case 6: case 7: rcopy(r, a[0]); rint_(r, fn == 7); break;
    case 8: {
        rat_t t = rtmp();
        rcopy(t, a[0]);
        rint_(t, false);
        radd(r, a[0], t, true);
        break; }
    case 9: case 10: {
        rat_t e = rtmp();
        if(fn == 9) set_u(e.n, 2);
        else rcopy(e, a[0]);
        rcopy(r, a[fn == 10]);
        rinv(e);
        if(!fail) rpow(r, e);
        break; }
    case 11: {                                          /* a b/c */
        int neg = a[0].n->neg;
        rdiv(r, a[1], a[2]);
        if(!fail) radd(r, a[0], r, neg);
        break; }
    }
    top = at;
}

static void primary(rat_t r)
{
    if(*p == '(') {
        p++;
        expr(r);
        if(*p == ')') p++;
        else if(*p) fail = 1;
        return;
    }
    for(int i = 0; i < (int)(sizeof fns / sizeof *fns); i++) {
        if(strncmp(p, fns[i].name, strlen(fns[i].name))) continue;
        p += strlen(fns[i].name);
        rat_t a[3];
        if(args(a, 3) != fns[i].nargs) fail = 1;
        if(!fail) call(r, fns[i].fn, a);
        return;
    }
    if(!strncmp(p, "Ans", 3)) { p += 3; memory(r, 29); return; }
    /* a memory (eval.c var_index). A function's name read as memories, "FCD(", stops at its first comma */
    if(*p >= 'A' && *p <= 'Z') { memory(r, *p++ - 'A'); return; }
    if(!strncmp(p, "theta", 5)) { p += 5; memory(r, 27); return; }
    if(*p == 'x' || *p == 'r') { memory(r, *p++ == 'x' ? 26 : 28); return; }
    number(r);
}

/* postfix ! */
static void postfix(rat_t r)
{
    primary(r);
    while(!fail && *p == '!') {
        p++;
        uint32_t n;
        if(!whole(r) || r.n->neg) { fail = 1; return; }
        if(!to_u32(r.n, &n)) { too_long(); return; }
        set_u(r.n, 1);
        for(uint32_t k = 2; k <= n && !fail; k++) mul_small(r.n, k);
    }
}

static void power(rat_t r)
{
    postfix(r);
    if(!fail && *p == '^') {
        p++;
        int at = top;
        rat_t e = rtmp();
        power(e);
        if(!fail) rpow(r, e);
        top = at;
    }
}

static void unary(rat_t r)
{
    int neg = 0;
    for(; *p == '-' || *p == '~' || *p == '+'; p++) neg ^= *p != '+';
    power(r);
    if(neg && r.n->n) r.n->neg = !r.n->neg;
}

/* 2(1+2), 5A: tighter than x and / (eval.c implied) */
static void implied(rat_t r)
{
    unary(r);
    while(!fail && (*p == '(' || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) {
        int at = top;
        rat_t b = rtmp();
        unary(b);
        if(!fail) rmul(r, r, b);
        top = at;
    }
}

static void level9(rat_t r)
{
    implied(r);
    while(!fail && *p == '`' && (p[1] == 'P' || p[1] == 'C')) {
        bool comb = p[1] == 'C';
        p += 2;
        int at = top;
        rat_t b = rtmp();
        implied(b);
        if(!fail) choose(r, r, b, comb);
        top = at;
    }
}

static void term(rat_t r)
{
    level9(r);
    while(!fail) {
        char op = *p;
        if(op == '`' && (p[1] == 'R' || p[1] == 'Q')) op = *++p;
        else if(op != '*' && op != '/') break;
        p++;
        int at = top;
        rat_t b = rtmp();
        level9(b);
        if(fail) return;
        if(op == '*') rmul(r, r, b);
        else if(op == '/') rdiv(r, r, b);
        else if(op == 'R') rmdr(r, r, b);
        else intdiv(r, r, b);
        top = at;
    }
}

static void expr(rat_t r)
{
    term(r);
    while(!fail && (*p == '+' || *p == '-')) {
        bool minus = *p++ == '-';
        int at = top;
        rat_t t = rtmp();
        term(t);
        if(!fail) radd(r, r, t, minus);
        top = at;
    }
}

//--- The result -------------------------------------------------------------------

/* Casio's negative sign 0x87, then the digits */
static char *text(big_t const *a)
{
    char *s = malloc(9 * (a->n ? a->n : 1) + 3);
    if(!s) return NULL;
    int k = 0;
    if(a->neg) s[k++] = (char)0x87;
    if(a->n == 0) { s[k++] = '0'; s[k] = 0; return s; }
    k += sprintf(s + k, "%u", (unsigned)a->d[a->n - 1]);
    for(int i = a->n - 2; i >= 0; i--) k += sprintf(s + k, "%09u", (unsigned)a->d[i]);
    return s;
}

static bool begin(void)
{
    if(!pool) pool = malloc(POOL * sizeof *pool);
    top = 0;
    fail = 0;
    bi_too_long = false;
    saw_dec = false;
    return pool != NULL;
}
static void end(void) { free(pool); pool = NULL; }

void bi_free(bi_out_t *o)
{
    free(o->num); free(o->den);
    o->num = o->den = NULL;
}

/* m (ten digits) x 10^(x-9), as numfmt.c writes it */
static void sci_text(int neg, uint64_t m, int x, char *out, int size)
{
    char t[12], e[12];
    snprintf(t, sizeof t, "%09u", (unsigned)(m % 1000000000u));
    int l = 9;
    while(l > 0 && t[l - 1] == '0') l--;
    t[l] = 0;
    snprintf(out, size, "%s%u%s%s\xe6\xfc\xe6%s", neg ? "\x87" : "", (unsigned)(m / 1000000000u), l ? "." : "", t, x < 0 ? "\xfe" : "\xfd");
    snprintf(e, sizeof e, "%02d", x < 0 ? -x : x);
    int k = (int)strlen(out);
    for(char const *q = e; *q && k + 3 <= size; q++) { out[k++] = (char)0xE5; out[k++] = (char)(0xC0 + *q - '0'); out[k] = 0; }
}
void bi_sci(char const *digits, char *out, int size)
{
    int neg = *digits < '0' || *digits > '9';
    digits += neg;
    uint64_t m = 0;
    int x = (int)strlen(digits) - 1;
    for(int i = 0; i < 11; i++) m = m * 10 + (i <= x ? digits[i] - '0' : 0);
    m = (m + 5) / 10;
    if(m >= 10000000000ULL) { m /= 10; x++; }
    sci_text(neg, m, x, out, size);
}

/* the double nearest to 10 and more digits of n/d; its ten digits and power in sci */
static double value(big_t const *n, big_t const *d, char *sci, int size)
{
    sci[0] = 0;
    if(!n->n) { snprintf(sci, size, "0"); return 0; }
    double small = -1;
    if(is_one(d) && n->n <= 2) small = (n->n > 1 ? n->d[1] * 1e9 : 0) + n->d[0];      /* (exact below 2^53) */
    /* q = n x 10^k / d with 18 digits or so */
    int at = top, k = 18 - (int)floor(lg(n) - lg(d)), e = -k;
    big_t *a = tmp(), *b = tmp();
    copy(a, n); copy(b, d);
    a->neg = 0;
    big_t *up = k > 0 ? a : b;
    for(int i = k < 0 ? -k : k; i > 0 && !fail; i -= 9) {
        static uint32_t const ten[9] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000 };
        mul_small(up, i >= 9 ? BASE : ten[i]);
    }
    if(!fail) divide(a, NULL, a, b);
    top = at;
    if(fail) {                                          /* (too long to scale: by logarithms) */
        fail = 0; bi_too_long = false;
        double l = lg(n) - lg(d), f = floor(l);
        set_u(a, (uint64_t)(pow(10, l - f) * 1e12)); e = (int)f - 12;
    }
    uint64_t m = 0;
    for(int i = a->n - 1; i >= 0; i--) m = m * BASE + a->d[i];
    double v = (double)m;
    int x = e;
    while(m >= 100000000000ULL) { m /= 10; x++; }       /* 11 digits, then rounded to 10 */
    m = (m + 5) / 10; x++;
    if(m >= 10000000000ULL) { m /= 10; x++; }
    x += 9;
    sci_text(n->neg, m, x, sci, size);
    if(small >= 0) v = small;
    else if(x > 299) v = 1e300;
    else if(x < -299) v = 0;
    else v = e < -300 ? v * 1e-200 * pow(10, e + 200) : v * pow(10, e);
    return n->neg ? -v : v;
}

bool bi_line(char const *ascii, bi_out_t *o)
{
    if(!begin()) { before_set = false; return false; }
    p = ascii;
    rat_t r = rtmp();
    expr(r);
    int var = -1;
    if(!fail && *p == '`' && p[1] == '>') {             /* the store */
        p += 2;
        if(*p >= 'A' && *p <= 'Z' && !p[1]) var = *p++ - 'A';
        else if(!strcmp(p, "theta")) { var = 27; p += 5; }
        else if((*p == 'x' || *p == 'r') && !p[1]) var = *p++ == 'x' ? 26 : 28;
    }
    bool ok = !fail && !*p;
    before_set = false;
    if(ok) {
        bi_out_t t = { .var = var, .decimal = saw_dec };
        t.num = text(r.n);
        t.den = whole(r) ? NULL : text(r.d);
        ok = t.num && (t.den || whole(r));
        if(ok) {
            t.digits = (int)strlen(t.num) - r.n->neg;
            t.d = value(r.n, r.d, t.sci, sizeof t.sci);
            ok = kept_set(&last, r.n, r.d, t.d);
            last_var = var;
        }
        if(ok) *o = t;
        else bi_free(&t);
    }
    end();
    return ok;
}

static void keep_at(int i)
{
    kept_t *k = &kept[i];
    kept_free(k);
    k->d = malloc(sizeof(uint32_t) * (last.nn + last.nd));
    if(!k->d) return;
    memcpy(k->d, last.d, sizeof(uint32_t) * (last.nn + last.nd));
    k->nn = last.nn; k->nd = last.nd; k->neg = last.neg;
    k->at = slot(i)->d;
}
void bi_keep(void)
{
    if(!last.d) return;
    keep_at(29);
    if(last_var >= 0) keep_at(last_var);
}
void bi_drop(void) { kept_free(&kept[29]); }

void bi_set_ans(char const *digits)
{
    if(!begin()) return;
    p = digits;
    rat_t r = rtmp();
    term(r);                    /* a whole number, or num/den */
    if(!fail && !*p && kept_set(&last, r.n, r.d, 0)) { last_var = -1; keep_at(29); }
    end();
}

//--- Prime factors ----------------------------------------------------------------

/* arithmetic mod an odd m < 2^63, in Montgomery's form (no 128-bit type on the calculator) */
static uint64_t mg_m, mg_i, mg_r2;      /* m, -1/m mod 2^64, 2^128 mod m */

static void mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32;
    uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, mid = (ll >> 32) + (uint32_t)lh + (uint32_t)hl;
    *lo = (mid << 32) | (uint32_t)ll;
    *hi = ah * bh + (lh >> 32) + (hl >> 32) + (mid >> 32);
}
static uint64_t mg_mul(uint64_t a, uint64_t b)
{
    uint64_t hi, lo, h2, l2;
    mul64(a, b, &hi, &lo);
    mul64(lo * mg_i, mg_m, &h2, &l2);
    uint64_t r = hi + h2 + (lo != 0);
    return r >= mg_m ? r - mg_m : r;
}
static void mg_set(uint64_t m)
{
    mg_m = m;
    uint64_t inv = m;
    for(int i = 0; i < 5; i++) inv *= 2 - m * inv;
    mg_i = -inv;
    uint64_t r = 1;
    for(int i = 0; i < 128; i++) { r <<= 1; if(r >= m) r -= m; }
    mg_r2 = r;
}
/* n odd, above the trial divisors' square */
static bool prime64(uint64_t n)
{
    static uint8_t const base[12] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37 };     /* (enough below 2^64) */
    mg_set(n);
    uint64_t one = mg_mul(1, mg_r2), m1 = n - one, d = n - 1;
    int s = 0;
    while(!(d & 1)) { d >>= 1; s++; }
    for(int i = 0; i < 12; i++) {
        uint64_t b = mg_mul(base[i], mg_r2), x = one;
        for(uint64_t e = d; e; e >>= 1) { if(e & 1) x = mg_mul(x, b); b = mg_mul(b, b); }
        if(x == one || x == m1) continue;
        int k = 1;
        for(; k < s; k++) { x = mg_mul(x, x); if(x == m1) break; }
        if(k >= s) return false;
    }
    return true;
}
static uint64_t gcd_u64(uint64_t a, uint64_t b) { while(b) { uint64_t t = a % b; a = b; b = t; } return a; }
/* a factor of the composite n (Pollard's rho, Brent's form) */
static uint64_t rho(uint64_t n)
{
    mg_set(n);
    for(uint64_t c = 1; ; c++) {
        uint64_t y = 2, x = y, q = mg_mul(1, mg_r2), g = 1, ys = y;
        for(int r = 1; g == 1; r *= 2) {
            x = y;
            for(int i = 0; i < r; i++) { y = mg_mul(y, y) + c; if(y >= n) y -= n; }
            for(int k = 0; k < r && g == 1; k += 64) {
                ys = y;
                for(int i = 0; i < 64 && i < r - k; i++) {
                    y = mg_mul(y, y) + c; if(y >= n) y -= n;
                    q = mg_mul(q, x > y ? x - y : y - x);
                }
                g = gcd_u64(q, n);
            }
        }
        if(g == n)
            do {
                ys = mg_mul(ys, ys) + c; if(ys >= n) ys -= n;
                g = gcd_u64(x > ys ? x - ys : ys - x, n);
            } while(g == 1);
        if(g != n) return g;
    }
}

/* Is a (odd, no small factor) a prime? Miller and Rabin's test with 12 bases: certain below 3x10^23, and
   no known number fools it above */
static bool prime_big(big_t const *a)
{
    static uint8_t const base[12] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37 };
    int at = top, s = 0;
    bool ok = true;
    rat_t r = rtmp(), b = rtmp(), e = rtmp(), m = rtmp();
    big_t *m1 = tmp(), *one = tmp();
    set_u(one, 1);
    sub_abs(m1, a, one); m1->neg = 0; trim(m1);
    copy(e.n, m1);
    while(e.n->n && !(e.n->d[0] & 1)) { div_small(e.n, 2); s++; }
    for(int i = 0; i < 12 && ok && !fail; i++) {
        set_u(b.n, base[i]); copy(m.n, a);
        mod_exp(r, b, e, m);
        if(is_one(r.n) || !cmp_abs(r.n, m1)) continue;
        int k = 1;
        for(; k < s && !fail; k++) { mul(r.n, r.n, r.n); divide(NULL, r.n, r.n, a); if(!cmp_abs(r.n, m1)) break; }
        if(k >= s) ok = false;
    }
    top = at;
    return ok && !fail;
}

typedef struct { char *s; int n, cap; } out_t;
static void put(out_t *o, char const *f, int k)
{
    int l = (int)strlen(f);
    if(o->n + l + 16 > o->cap) {
        char *t = realloc(o->s, o->n + l + 256);
        if(!t) { fail = 1; return; }
        o->s = t; o->cap = o->n + l + 256;
    }
    if(o->n) o->s[o->n++] = (char)0xA9;
    memcpy(o->s + o->n, f, l);
    o->n += l;
    if(k > 1) {
        char e[12];
        snprintf(e, sizeof e, "%d", k);
        for(char const *q = e; *q; q++) { o->s[o->n++] = (char)0xE5; o->s[o->n++] = (char)(0xC0 + *q - '0'); }
    }
    o->s[o->n] = 0;
}
static void put_u64(out_t *o, uint64_t f, int k)
{
    char t[24];
    snprintf(t, sizeof t, "%llu", (unsigned long long)f);
    put(o, t, k);
}

#define TRIAL 60000                     /* the trial divisors: what is left of a shorter number is split below */

char *bi_factors(char const *digits, bool *rest)
{
    *rest = false;
    if(!begin()) return NULL;
    p = digits;
    rat_t r = rtmp();
    unary(r);
    big_t *a = r.n;
    if(fail || *p || !whole(r) || a->neg || a->n == 0 || is_one(a)) { end(); return NULL; }
    out_t o = { 0 };
    for(uint32_t f = 2; f < TRIAL && !is_one(a) && !fail; f += f == 2 ? 1 : 2) {
        if(f > 7 && (f % 3 == 0 || f % 5 == 0 || f % 7 == 0)) continue;
        if(a->n == 1 && (uint64_t)f * f > a->d[0]) break;               /* what is left is prime */
        int k = 0;
        while(mod_small(a, f) == 0) { div_small(a, f); k++; }
        if(k) put_u64(&o, f, k);
    }
    if(!is_one(a) && a->n <= 2) {                       /* below 10^18: all of it, smallest first */
        uint64_t st[16], pr[16];
        int ns = 0, np = 0;
        st[ns++] = a->d[0] + (a->n > 1 ? (uint64_t)a->d[1] * BASE : 0);
        while(ns) {
            uint64_t v = st[--ns];
            if(v < (uint64_t)TRIAL * TRIAL || prime64(v)) { pr[np++] = v; continue; }
            uint64_t g = rho(v);
            st[ns++] = g; st[ns++] = v / g;
        }
        for(int i = 1; i < np; i++)
            for(int j = i; j > 0 && pr[j] < pr[j - 1]; j--) { uint64_t t = pr[j]; pr[j] = pr[j - 1]; pr[j - 1] = t; }
        for(int i = 0; i < np; ) {
            int k = 1;
            while(i + k < np && pr[i + k] == pr[i]) k++;
            put_u64(&o, pr[i], k);
            i += k;
        }
    }
    else if(!is_one(a) && !fail) {
        *rest = a->n > 12 || !prime_big(a);             /* (the test of a longer number takes too long) */
        char *t = text(a);
        if(t) put(&o, t, 1);
        else fail = 1;
        free(t);
    }
    bool bad = fail;
    end();
    if(bad) { free(o.s); return NULL; }
    return o.s;
}
