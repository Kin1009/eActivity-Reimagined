/* CG100+ symbolic core, part 7: series (CLC09 Maclaurin, CLC10 binomial).
   cas_series(f, s, n): the Maclaurin terms up to s^n, f^(k)(0)/k! each (exact,
   by repeated differentiation). cas_binomial(f, s, n, &valid): f = c (a + b s)^p
   expanded the same way, plus where it is valid (|s| < |a/b| when p is not a
   whole number >= 0; valid = 0 for every s). */
#include "cas.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define MAXN 12

static cx at0(cx d, int s)
{
    return cas_simplify(cas_subst(d, s, c_int(0)));
}

static cx series_(cx f, int s, int n, bool top);

cx cas_series(cx f, int s, int n) { return series_(f, s, n, true); }

/* PFIX1: "sin(5x) = 5x+..." (the series up to s^n, then the dots) */
static void series_line(cx t, cx st)
{
    cas_work_text("", "\x06" "0 = \x06" "1+\xe5\x94", (cx[]){ t, st }, 2);
}

/* a product: the factors' series multiplied, terms above s^n dropped.
   PFIX1: top: one Working line per factor's series (and per sin, cos, ... inside a sum), then the product */
static cx product_series(cx f, int s, int n, bool top)
{
    cx r = c_int(1), c[2 * MAXN + 2];
    for(int pass = 0; pass < 2; pass++)
    for(int i = 0; i < c_n(f); i++) {
        cx t = c_arg(f, i);
        bool below = c_type(t) == C_POW && c_type(c_arg(t, 1)) == C_NUM && c_float(c_arg(t, 1)) < 0;
        if(below != (pass == 1)) continue;          /* PFIX1: the top's factors, then the bottom's */
        cx st = c_free_of(t, s) ? t : series_(t, s, n, false);
        if(!st) return 0;
        if(top && !c_free_of(t, s)) {
            if(c_type(t) == C_ADD) {
                cx q[MAXN + 1];         /* (V200CRASH: cas_poly fills all of them; it was 2) */
                for(int j = 0; j < c_n(t); j++) {
                    cx u = c_arg(t, j), k = 0;
                    if(c_type(u) == C_MUL && c_type(c_arg(u, 0)) == C_NUM) { k = c_arg(u, 0); u = c_div(u, k); }
                    if(c_free_of(u, s) || cas_poly(u, s, q, MAXN) >= 0) continue;
                    cx su = series_(u, s, n, false);
                    if(!su) return 0;
                    series_line(u, su);
                }
            }
            series_line(t, st);
        }
        r = cas_expand(c_mul(r, st));
        int d = cas_poly(r, s, c, 2 * MAXN + 1);
        if(d < 0) return 0;
        cx keep[MAXN + 1];
        int nk = 0;
        for(int k = 0; k <= d && k <= n; k++) if(!c_is(c[k], 0)) keep[nk++] = c_mul(c[k], c_powi(c_sym(s), k));
        r = nk ? c_sum(keep, nk) : c_int(0);
    }
    return r;
}

static cx series_(cx f, int s, int n, bool top)
{
    if(n < 0 || n > MAXN) return 0;
    int nonconst = 0;
    if(c_type(f) == C_MUL) for(int i = 0; i < c_n(f); i++) if(!c_free_of(c_arg(f, i), s)) nonconst++;
    if(nonconst >= 2) {
        cx r = product_series(f, s, n, top);
        if(top && r) cas_work("Multiply the factors' series:", r);
        return r;
    }
    cx terms[MAXN + 1], d = f;
    int nt = 0;
    int64_t fact = 1;
    static char const *const lab[] = { "f(0)=", "f'(0)=", "f''(0)=", "f'''(0)=" };
    for(int k = 0; k <= n; k++) {
        if(k) { d = cas_simplify(cas_diff(d, s)); fact *= k; }
        if(cas_error) return 0;
        cx v = at0(d, s);
        if(cas_error) return 0;
        if(!isfinite(cas_eval(v, NULL)) && c_free_of(v, S_I)) {
            /* f or a derivative has no value at 0: no Maclaurin series */
            bool letters = false;
            for(int q = 0; q < 26; q++) if(!c_free_of(v, q)) letters = true;
            if(!letters) { cas_error = CAS_MATH; return 0; }
        }
        if(k < 4 && top) cas_work(lab[k], v);
        if(!c_is(v, 0)) terms[nt++] = c_mul(c_div(v, c_int(fact)), c_powi(c_sym(s), k));
    }
    return nt ? c_sum(terms, nt) : c_int(0);
}

//--- PFIX1: small angles ---------------------------------------------------------------------------
/* f with sin u ~ u, tan u ~ u, cos u ~ 1 - u^2/2 for u = k s (radians), written as a mark scheme has it:
   the approximations used, the substituted fraction, one fraction, factorised, cancelled, then y ~ ...
   (or, when it is not a polynomial after cancelling, the series to first and second order) */
#define APPROX "\xe6\xb1"
char const *cas_small_why;

static bool sa_trig(cx a, int s)
{
    return c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN) && !c_free_of(c_arg(a, 0), s);
}

static bool sa_has(cx a, int s)
{
    if(sa_trig(a, s)) return true;
    for(int i = 0; i < c_n(a); i++) if(sa_has(c_arg(a, i), s)) return true;
    return false;
}

/* every sin, cos, tan of s in a, in the order met; false: one is not of k s */
static bool sa_collect(cx a, int s, cx *t, int *n, int max)
{
    if(sa_trig(a, s)) {
        cx c[2];
        if(cas_poly(c_arg(a, 0), s, c, 1) != 1 || !c_is(c[0], 0)) return false;
        for(int i = 0; i < *n; i++) if(!c_cmp(t[i], a)) return true;
        if(*n < max) t[(*n)++] = a;
        return true;
    }
    for(int i = 0; i < c_n(a); i++) if(!sa_collect(c_arg(a, i), s, t, n, max)) return false;
    return true;
}

static cx sa_approx(cx a)
{
    cx u = c_arg(a, 0);
    return c_kind(a) == F_COS ? c_sub(c_int(1), c_div(c_mul(u, u), c_int(2))) : u;
}

static cx sa_sub(cx a, int s)
{
    if(sa_trig(a, s)) return sa_approx(a);
    int n = c_n(a);
    if(!n || n > 24 || !sa_has(a, s)) return a;
    cx v[24];
    for(int i = 0; i < n; i++) v[i] = sa_sub(c_arg(a, i), s);
    switch(c_type(a)) {
    case C_FN: return c_fn(c_kind(a), v[0]);
    case C_ADD: return c_sum(v, n);
    case C_MUL: return c_prod(v, n);
    case C_POW: return c_pow(v[0], v[1]);
    case C_REL: return c_rel(c_kind(a), v[0], v[1]);
    case C_LIST: return c_list(v, n);
    }
    return a;
}

/* a = top / bottom: numbers p/q split, negative powers to the bottom */
static void sa_split(cx a, cx *top, cx *bot)
{
    cx t[24], b[24];
    int nt = 0, nb = 0, n = c_type(a) == C_MUL ? c_n(a) : 1;
    for(int i = 0; i < n && i < 24; i++) {
        cx f = c_type(a) == C_MUL ? c_arg(a, i) : a;
        int64_t p, q;
        if(c_type(f) == C_NUM && c_rational(f, &p, &q)) { t[nt++] = c_int(p); if(q != 1) b[nb++] = c_int(q); }
        else if(c_type(f) == C_POW && c_type(c_arg(f, 1)) == C_NUM && c_float(c_arg(f, 1)) < 0) b[nb++] = c_pow(c_arg(f, 0), c_neg(c_arg(f, 1)));
        else t[nt++] = f;
    }
    *top = nt ? c_prod(t, nt) : c_int(1);
    *bot = nb ? c_prod(b, nb) : c_int(1);
}

/* a sum with fractions in it as one fraction: 1-x^2/2 = (2-x^2)/2 */
static cx sa_clear(cx a)
{
    if(c_type(a) != C_ADD) return a;
    int64_t L = 1, p, q;
    for(int i = 0; i < c_n(a); i++) {
        cx t = c_arg(a, i), k = c_type(t) == C_NUM ? t : c_type(t) == C_MUL && c_type(c_arg(t, 0)) == C_NUM ? c_arg(t, 0) : 0;
        if(!k || !c_rational(k, &p, &q) || q == 1) continue;
        int64_t g = L, b = q;
        while(b) { int64_t r = g % b; g = b; b = r; }
        if(L / g > 1000000 / q) return a;
        L = L / g * q;
    }
    if(L == 1) return a;
    return c_raw(C_MUL, (cx[]){ c_rat(1, L), cas_expand(c_mul(a, c_int(L))) }, 2);
}

/* the substituted line as Casio text: the question's own shape, each sin, cos, tan replaced */
typedef struct { char t[100]; int n; cx ref[CAS_WORK_REFS]; int nr; bool ok; } satext_t;

static void sa_put(satext_t *o, char const *s)
{
    while(*s) { if(o->n >= (int)sizeof o->t - 1) { o->ok = false; return; } o->t[o->n++] = *s++; }
    o->t[o->n] = 0;
}
static void sa_ref(satext_t *o, cx v)
{
    if(o->nr >= CAS_WORK_REFS) { o->ok = false; return; }
    char r[3] = { 6, (char)('0' + o->nr), 0 };
    o->ref[o->nr++] = v;
    sa_put(o, r);
}
static void sa_int(satext_t *o, int64_t k)
{
    char d[24];
    int n = 0;
    do { d[n++] = (char)('0' + k % 10); k /= 10; } while(k && n < 20);
    char r[24];
    for(int i = 0; i < n; i++) r[i] = d[n - 1 - i];
    r[n] = 0;
    sa_put(o, r);
}

static void sa_expr(satext_t *o, cx a, int s, bool alone);

static bool sa_neg(cx t)
{
    if(c_type(t) == C_NUM) return c_float(t) < 0;
    return c_type(t) == C_MUL && c_type(c_arg(t, 0)) == C_NUM && c_float(c_arg(t, 0)) < 0;
}

/* one factor of a product (with something beside it: sums and replaced cos in brackets) */
static void sa_factor(satext_t *o, cx f, int s, bool alone, bool prev)
{
    if(sa_trig(f, s)) {
        cx u = c_arg(f, 0);
        bool cs = c_kind(f) == F_COS, br = !alone && (cs || c_type(u) != C_SYM || prev);
        if(br) sa_put(o, "(");
        if(cs) { sa_put(o, "1-\x01"); sa_ref(o, u); sa_put(o, "\x04" "2\x03\x02" "2\x03"); }
        else sa_ref(o, u);
        if(br) sa_put(o, ")");
        return;
    }
    if(!sa_has(f, s)) { sa_ref(o, f); return; }
    if(c_type(f) == C_ADD) { if(!alone) sa_put(o, "("); sa_expr(o, f, s, true); if(!alone) sa_put(o, ")"); return; }
    int64_t e;
    if(c_type(f) == C_POW && c_integer(c_arg(f, 1), &e) && e > 1) {
        cx b = c_arg(f, 0);
        if(sa_trig(b, s) && c_kind(b) != F_COS && c_type(c_arg(b, 0)) == C_SYM) sa_ref(o, c_arg(b, 0));
        else { sa_put(o, "("); sa_expr(o, b, s, true); sa_put(o, ")"); }
        sa_put(o, "\x04"); sa_int(o, e); sa_put(o, "\x03");
        return;
    }
    o->ok = false;                  /* a root or a function of a trig: no shape to keep */
}

/* a positive term: number, factors, over the factors with negative powers */
static void sa_term(satext_t *o, cx t, int s, bool alone)
{
    cx f[24], d[24];
    int nf = 0, nd = 0, n = c_type(t) == C_MUL ? c_n(t) : 1;
    int64_t p = 1, q = 1;
    for(int i = 0; i < n && i < 24; i++) {
        cx x = c_type(t) == C_MUL ? c_arg(t, i) : t, ex = c_type(x) == C_POW ? c_arg(x, 1) : 0;
        if(c_type(x) == C_NUM) { if(!c_rational(x, &p, &q)) o->ok = false; if(p < 0) p = -p; }
        else if(ex && c_type(ex) == C_NUM && c_float(ex) < 0) d[nd++] = c_pow(c_arg(x, 0), c_neg(ex));
        else f[nf++] = x;
    }
    bool frac = nd || q != 1;
    if(frac) sa_put(o, "\x01");
    if(p != 1 || !nf) sa_int(o, p);
    for(int i = 0; i < nf; i++) sa_factor(o, f[i], s, (frac || alone) && nf == 1 && p == 1, i > 0);
    if(frac) {
        sa_put(o, "\x02");
        if(q != 1) sa_int(o, q);
        for(int i = 0; i < nd; i++) sa_factor(o, d[i], s, nd == 1 && q == 1, i > 0);
        sa_put(o, "\x03");
    }
}

static void sa_expr(satext_t *o, cx a, int s, bool alone)
{
    if(c_type(a) != C_ADD) {
        if(sa_neg(a)) sa_put(o, "\x87");
        sa_term(o, a, s, alone && !sa_neg(a));
        return;
    }
    for(int i = 0; i < c_n(a); i++) {
        cx t = c_arg(a, i);
        bool ng = sa_neg(t);
        if(i) sa_put(o, ng ? "-" : "+");
        else if(ng) sa_put(o, "\x87");
        sa_term(o, t, s, !ng);              /* -cos 2x: -(1-(2x)^2/2) */
    }
}

/* NOV2FIX2: how many terms the substituted line has (each term of f replaced on its own) */
static int sa_count(cx f, int s)
{
    int n = c_type(f) == C_ADD ? c_n(f) : 1, k = 0;
    for(int i = 0; i < n; i++) { cx t = cas_expand(sa_sub(c_type(f) == C_ADD ? c_arg(f, i) : f, s)); k += c_type(t) == C_ADD ? c_n(t) : 1; }
    return k;
}

/* NOV2FIX2: the first (1+u)^p in a, u a sum in s with no constant (p not whole), or 0 */
static cx sa_root(cx a, int s)
{
    int64_t e;
    if(c_type(a) == C_POW && c_type(c_arg(a, 0)) == C_ADD && !c_free_of(c_arg(a, 0), s)
       && c_type(c_arg(a, 1)) == C_NUM && !c_integer(c_arg(a, 1), &e)) return a;
    if(c_type(a) == C_ADD || c_type(a) == C_MUL)
        for(int i = 0; i < c_n(a); i++) { cx r = sa_root(c_arg(a, i), s); if(r) return r; }
    return 0;
}
/* "sqrt(1-x^2/2)=(1+u)^(1/2), u=-x^2/2: ~ 1+u/2 = 1-x^2/4" (with the u^2 term when u has an x term) */
static void sa_binomial(cx N, int s)
{
    int e0 = cas_error;
    cx P = sa_root(N, s);
    if(!P) return;
    cx base = c_arg(P, 0), p = c_arg(P, 1), u = cas_expand(c_sub(base, c_int(1)));
    cx co[MAXN + 1];
    int64_t a, b;
    if(!c_free_of(cas_subst(u, s, c_int(0)), s) || !c_is(cas_simplify(cas_subst(u, s, c_int(0))), 0) || !c_rational(p, &a, &b)) return;
    bool lin = cas_poly(u, s, co, MAXN) >= 1 && !c_is(co[1], 0);
    cx to2 = series_(P, s, 2, false);
    if(!to2 || cas_error) { cas_error = e0; return; }
    char t[100];
    int n = snprintf(t, sizeof t, "\x06" "0=(1+u)\x04\x06" "1\x03, u=\x06" "2: " APPROX " 1");
    int64_t aa = a < 0 ? -a : a;
    if(aa == 1) n += snprintf(t + n, sizeof t - n, "%s\x01u\x02%d\x03", a < 0 ? "-" : "+", (int)b);
    else n += snprintf(t + n, sizeof t - n, "%s\x01%du\x02%d\x03", a < 0 ? "-" : "+", (int)aa, (int)b);
    if(lin) n += snprintf(t + n, sizeof t - n, "+\x06" "3u\x04" "2\x03");
    snprintf(t + n, sizeof t - n, "=\x06" "4");
    cx k2 = cas_simplify(c_div(c_mul(p, c_sub(p, c_int(1))), c_int(2)));
    cas_work_text("Expand:", t, (cx[]){ P, p, u, k2, to2 }, 5);
}

cx cas_smallangle(cx f, int s)
{
    cx tr[CAS_WORK_REFS];
    int nt = 0;
    cas_small_why = NULL;
    if(!sa_has(f, s)) { cas_small_why = "No sin, cos or tan of x to replace"; return 0; }
    cx ft, fb;
    sa_split(f, &ft, &fb);
    if(!sa_collect(ft, s, tr, &nt, 6) || !sa_collect(fb, s, tr, &nt, 6)) { cas_small_why = "Small angles: sin, cos, tan of kx only"; return 0; }
    /* Small angles: sin 5x ~ 5x, cos 2x ~ 1-(2x)^2/2, tan x ~ x (the ones used, as the question writes them) */
    {
        satext_t o = { .ok = true };
        for(int i = 0; i < nt; i++) {
            if(i) sa_put(&o, ", ");
            sa_ref(&o, tr[i]);
            sa_put(&o, " " APPROX " ");
            sa_factor(&o, tr[i], s, true, false);
        }
        if(o.ok) cas_work_text("Small angles:", o.t, o.ref, o.nr);
        else for(int i = 0; i < nt; i++) cas_work_text(i ? "" : "Small angles:", "\x06" "0 " APPROX " \x06" "1", (cx[]){ tr[i], sa_approx(tr[i]) }, 2);
    }
    cx g = sa_sub(f, s);
    if(cas_error) return 0;
    {
        satext_t o = { .ok = true };
        sa_expr(&o, f, s, true);
        if(o.ok) cas_work_text("Substitute:", o.t, o.ref, o.nr);
        else cas_work("Substitute:", g);
    }
    /* one fraction N/D, factorised, cancelled */
    cx nt1, nb1, dt1, db1;
    sa_split(sa_clear(cas_together(sa_sub(ft, s))), &nt1, &nb1);
    sa_split(sa_clear(cas_together(sa_sub(fb, s))), &dt1, &db1);
    cx N = cas_expand(c_mul(nt1, db1)), D = cas_expand(c_mul(nb1, dt1));
    if(cas_error) return 0;
    if(!c_is(D, 1)) {
        cas_work_text("One fraction:", "\x01\x06" "0\x02\x06" "1\x03", (cx[]){ N, D }, 2);
        cx FN = cas_factor(N), FD = cas_factor(D);
        if(!cas_error && (c_cmp(FN, N) || c_cmp(FD, D)))
            cas_work_text("Factorise:", "\x01\x06" "0\x02\x06" "1\x03", (cx[]){ FN, FD }, 2);
    }
    else if(!sa_root(N, s) || sa_count(f, s) != (c_type(N) == C_ADD ? c_n(N) : 1)) cas_work("Expand:", N);    /* NOV2FIX2: not when it expands nothing (a root of 1+u, the terms as substituted) */
    if(c_is(D, 1)) sa_binomial(N, s);       /* NOV2FIX2: a root of 1+u: the binomial step */
    cx r = cas_together(c_div(N, D));
    if(cas_error) return 0;
    cx rt, rb;
    sa_split(r, &rt, &rb);
    cx q1[MAXN + 1], q2[MAXN + 1];
    int d0 = cas_poly(D, s, q1, MAXN), d1 = cas_poly(rb, s, q2, MAXN);
    if(!c_is(D, 1) && d1 >= 0 && d1 < d0) cas_work("Cancel:", r);       /* a factor of the bottom went */    cx co[MAXN + 1];
    if(cas_poly(r, s, co, MAXN) >= 0) {
        cas_work_text("", "y " APPROX " \x06" "0", &r, 1);
        return r;
    }
    /* not a polynomial: the simplest fraction stays, and its series says y ~ a + bx */
    cx s1 = series_(r, s, 1, false), s2 = s1 ? series_(r, s, 2, false) : 0;
    if(!s1 || cas_error) return r;
    cas_work_text("To first order:", "y " APPROX " \x06" "0", &s1, 1);
    if(s2 && c_cmp(s2, s1)) cas_work_text("To second order:", "y " APPROX " \x06" "0", &s2, 1);
    /* NOV2FIX2: the answer to the order the small-angle forms give (cos x ~ 1-x^2/2: the x^2 term counts) */
    return s2 && !cas_error ? s2 : s1;
}

//--- V200BINOM: the binomial expansion as the marks want it ------------------------------------------
/* f = c (a + b s^m)^p ? */
static bool binom_form(cx f, int s, cx *c, cx *a, cx *b, cx *p, int *m)
{
    cx base = 0, k = c_int(1);
    int n = c_type(f) == C_MUL ? c_n(f) : 1;
    for(int i = 0; i < n; i++) {
        cx t = c_type(f) == C_MUL ? c_arg(f, i) : f;
        if(c_free_of(t, s)) { k = c_mul(k, t); continue; }
        if(base) return false;
        base = t;
    }
    if(!base) return false;
    cx e = c_int(1), lin = base;
    if(c_type(base) == C_POW) { lin = c_arg(base, 0); e = c_arg(base, 1); }
    if(!c_free_of(e, s)) return false;
    cx co[MAXN + 1];
    int d = cas_poly(lin, s, co, MAXN);
    if(d < 1) return false;
    for(int i = 1; i < d; i++) if(!c_is(co[i], 0)) return false;
    *c = k; *a = co[0]; *b = co[d]; *p = e; *m = d;
    return true;
}

/* one long line in pieces of cas_work_text's size: each piece after the first goes on in the same row (CAS_CONT) */
static satext_t bl;
static char const *bl_lab;
static void bl_flush(void)
{
    if(bl.n) { cas_work_text(bl_lab, bl.t, bl.ref, bl.nr); bl_lab = CAS_CONT; }
    bl.n = bl.nr = 0; bl.t[0] = 0; bl.ok = true;
}
static void bl_start(char const *lab) { bl.n = bl.nr = 0; bl.t[0] = 0; bl.ok = true; bl_lab = lab; }
static void bl_add(satext_t const *t)
{
    if(!t->ok) return;
    if(bl.n + t->n > (int)sizeof bl.t - 2 || bl.nr + t->nr > CAS_WORK_REFS) bl_flush();
    for(int i = 0; i < t->n; i++) {
        bl.t[bl.n++] = t->t[i];
        if(t->t[i] == 6) { i++; bl.t[bl.n++] = (char)(t->t[i] + bl.nr); }
    }
    bl.t[bl.n] = 0;
    for(int i = 0; i < t->nr; i++) bl.ref[bl.nr++] = t->ref[i];
}
static void bl_text(char const *s) { satext_t t = { .ok = true }; sa_put(&t, s); bl_add(&t); }

/* a power as it is written: x\x04-2\x03, nothing for 1 */
static void bl_pow(satext_t *o, cx p)
{
    if(c_is(p, 1)) return;
    bool ng = sa_neg(p);
    sa_put(o, ng ? "\x04\x87" : "\x04");
    sa_ref(o, ng ? c_neg(p) : p);
    sa_put(o, "\x03");
}
/* v in brackets unless it is a letter (or bare: a number or a letter that is not negative) */
static void bl_br(satext_t *o, cx v, bool bare)
{
    int64_t q;
    bool br = c_type(v) != C_SYM && !(bare && c_integer(v, &q) && q >= 0);
    if(br) sa_put(o, "(");
    sa_ref(o, v);
    if(br) sa_put(o, ")");
}
/* u^k: x, (3x), x\xe5\xc2, (3x)\xe5\xc2 */
static void bl_uk(satext_t *o, cx u, int k)
{
    bl_br(o, u, false);
    if(k > 1) { sa_put(o, "\x04"); sa_int(o, k); sa_put(o, "\x03"); }
}
static void bl_term(cx t, bool first)       /* a worked-out term with its sign */
{
    satext_t o = { .ok = true };
    bool ng = sa_neg(t);
    sa_put(&o, ng ? (first ? "\x87" : "-") : first ? "" : "+");
    sa_ref(&o, ng ? c_neg(t) : t);
    bl_add(&o);
}
static void bl_sum(char const *lab, cx const *t, int n, bool more)
{
    bl_start(lab);
    if(!*lab) bl_text("= ");
    bool first = true;
    for(int k = 0; k < n; k++) if(!c_is(t[k], 0)) { bl_term(t[k], first); first = false; }
    if(more) bl_text("+...");
    bl_flush();
}

static cx times_front(cx f, int s, int n, cx *valid);
static bool quiet_all;          /* a bracket in front follows: no "All 8 terms:" */

static cx nchoose(cx p, int k)             /* p(p-1)...(p-k+1)/k! */
{
    cx c = c_int(1);
    for(int i = 0; i < k; i++) c = cas_simplify(c_div(c_mul(c, c_sub(p, c_int(i))), c_int(i + 1)));
    return c;
}

/* (1+u)^p, p not a positive whole number: "= 1+(-2)(3x)+(-2)(-3)/2!(3x)^2+...", the numbers put in and the brackets
   kept; the left side is written first */
void cas_binom_general(cx p, cx u, int terms)
{
    satext_t o = { .ok = true };
    bool ng = sa_neg(u);
    bl_start("");
    sa_put(&o, ng ? "(1-" : "(1+");
    sa_ref(&o, ng ? c_neg(u) : u);
    sa_put(&o, ")");
    bl_pow(&o, p);
    sa_put(&o, " = 1");
    bl_add(&o);
    for(int k = 1; k < terms; k++) {
        satext_t t = { .ok = true };
        sa_put(&t, "+");
        if(k > 1) sa_put(&t, "\x01");
        for(int i = 0; i < k; i++) bl_br(&t, i ? cas_simplify(c_sub(p, c_int(i))) : p, k == 1);
        if(k > 1) { sa_put(&t, "\x02"); sa_int(&t, k); sa_put(&t, "!\x03"); }
        bl_uk(&t, u, k);
        bl_add(&t);
    }
    bl_text("+...");
    bl_flush();
}

/* (a+v)^p = a^p(1+u)^p, the factor out with its own value (nothing when a = 1) */
void cas_binom_factor(cx a, cx v, cx p, cx u)
{
    if(c_is(a, 1)) return;
    satext_t o = { .ok = true }, w = { .ok = true };
    for(int i = 0; i < 2; i++) {
        cx r = i ? u : v;
        bool ng = sa_neg(r);
        if(i) { sa_put(&o, " = "); sa_ref(&o, a); bl_pow(&o, p); }
        sa_put(&o, i ? "(1" : "(");
        if(!i) sa_ref(&o, a);
        sa_put(&o, ng ? "-" : "+");
        sa_ref(&o, ng ? c_neg(r) : r);
        sa_put(&o, ")");
        bl_pow(&o, p);
    }
    if(o.ok) cas_work_text("Take out the factor:", o.t, o.ref, o.nr);
    sa_ref(&w, a);
    bl_pow(&w, p);
    sa_put(&w, " = ");
    sa_ref(&w, cas_simplify(c_pow(a, p)));
    if(w.ok) cas_work_text("", w.t, w.ref, w.nr);
}

/* (a+u)^n, n a positive whole number, its first terms: 2^5+5C1\xa9" "2^4(3x)+..., then each nCr, power of a and power of u worked out */
static void binom_whole(cx a, cx u, int64_t n, int terms, bool more)
{
    bool one = c_is(a, 1);
    for(int pass = 0; pass < 2; pass++) {
        bl_start("");
        bl_text("= ");
        for(int k = 0; k < terms; k++) {
            satext_t o = { .ok = true };
            if(k) sa_put(&o, "+");
            if(k == 0 || (!one && k < n)) {
                if(k) { if(pass) sa_ref(&o, nchoose(c_int(n), k)); else { sa_int(&o, n); sa_put(&o, "\x1c"); sa_int(&o, k); } sa_put(&o, "\xa9"); }
                if(pass || one) sa_ref(&o, cas_simplify(c_powi(a, (int)(n - k))));
                else { sa_ref(&o, a); if(n - k > 1) { sa_put(&o, "\x04"); sa_int(&o, n - k); sa_put(&o, "\x03"); } }
                if(k && pass) sa_put(&o, "\xa9");
            }
            else if(k < n) {
                if(pass) sa_ref(&o, nchoose(c_int(n), k)); else { sa_int(&o, n); sa_put(&o, "\x1c"); sa_int(&o, k); }
                if(pass) sa_put(&o, "\xa9");
            }
            if(k && pass) { cx w = cas_expand(c_powi(u, k)); if(sa_neg(w) || c_type(w) == C_ADD) bl_br(&o, w, false); else sa_ref(&o, w); }
            else if(k) bl_uk(&o, u, k);
            bl_add(&o);
        }
        if(more) bl_text("+...");
        bl_flush();
    }
}

cx cas_binom_first;             /* the terms asked for when f has more of them (a whole power), else 0 */
cx cas_binom_t[MAXN + 1];       /* the terms asked for by rising power (0s among them), cas_binom_n of them; cas_binom_more: there are more */
int cas_binom_n;
bool cas_binom_more;

/* f = P (a+bx)^n with P a short sum in s (the bracket in front) */
static bool front_form(cx f, int s, cx *P, cx *B)
{
    if(c_type(f) != C_MUL) return false;
    int at = -1;
    double best = 0;
    for(int i = 0; i < c_n(f); i++) {
        cx t = c_arg(f, i);
        if(c_type(t) != C_POW || c_free_of(t, s)) continue;
        int64_t e;
        double w = c_type(c_arg(t, 1)) != C_NUM ? 1e9 : c_integer(c_arg(t, 1), &e) && e > 0 ? (double)e : 1e8;
        if(c_type(c_arg(t, 0)) != C_ADD) continue;
        if(w > best) { best = w; at = i; }
    }
    if(at < 0) return false;
    *B = c_arg(f, at);
    cx r = c_int(1);
    for(int i = 0; i < c_n(f); i++) if(i != at) r = c_mul(r, c_arg(f, i));
    *P = cas_expand(r);
    return !cas_error;
}

/* (3+2x)(1-5x)^7: the bracket's expansion, then each term of P times it, the powers above x^n left out */
static cx times_front(cx f, int s, int n, cx *valid)
{
    cx P, B, c, a, b, p, q[MAXN + 1], t[MAXN + 1];
    int m, d;
    if(!front_form(f, s, &P, &B) || (d = cas_poly(P, s, q, MAXN)) < 1 || !binom_form(B, s, &c, &a, &b, &p, &m) || m > 1 || c_is(a, 0)) return 0;
    if(n > MAXN) n = MAXN;
    quiet_all = true;
    cx S = cas_binomial(B, s, n, valid);
    quiet_all = false;
    if(!S || cas_error) return 0;
    int got = cas_binom_n, last = got - 1 + (cas_binom_more ? 0 : d);
    if(last > n) last = n;
    for(int k = 0; k <= MAXN; k++) t[k] = c_int(0);
    satext_t o = { .ok = true };
    sa_ref(&o, P);
    cas_work_text("Multiply by", last < n || !cas_binom_more ? "\x06" "0:" : "\x06" "0 (higher powers left out):", o.ref, 1);
    for(int i = 0; i <= d; i++) {
        if(c_is(q[i], 0)) continue;
        cx part[MAXN + 1], pi = c_mul(q[i], c_powi(c_sym(s), i));
        int np = 0;
        for(int k = 0; k < got && i + k <= last; k++) {
            part[np] = cas_expand(c_mul(pi, cas_binom_t[k]));
            t[i + k] = c_add(t[i + k], part[np++]);
        }
        if(!np) continue;
        bl_start("");
        satext_t h = { .ok = true };
        sa_ref(&h, pi);
        sa_put(&h, "\xa9(");
        bl_add(&h);
        bool first = true;
        for(int k = 0; k < np; k++) if(!c_is(cas_binom_t[k], 0)) { bl_term(cas_binom_t[k], first); first = false; }
        bl_text(") = ");
        first = true;
        for(int k = 0; k < np; k++) if(!c_is(part[k], 0)) { bl_term(part[k], first); first = false; }
        bl_flush();
    }
    int64_t pn;
    bool more = cas_binom_more || got - 1 + d > last || (c_integer(p, &pn) && pn + d > last);
    for(int k = 0; k <= last; k++) cas_binom_t[k] = t[k] = cas_expand(t[k]);
    cas_binom_n = last + 1;
    cas_binom_more = more;
    if(cas_error) return 0;
    bl_sum("Add:", t, last + 1, more);
    cx r = c_sum(t, last + 1);
    cas_binom_first = more && !*valid ? r : 0;
    return r;
}

cx cas_binomial(cx f, int s, int n, cx *valid)
{
    cx c, a, b, p;
    int m;
    *valid = 0;
    cas_binom_first = 0;
    cas_binom_n = 0;
    if(!binom_form(f, s, &c, &a, &b, &p, &m)) return times_front(f, s, n, valid);
    if(c_is(a, 0)) return 0;
    int64_t pn = 0;
    bool whole = c_integer(p, &pn) && pn >= 0;
    if(whole && pn > 1000) return 0;
    if(n > MAXN) n = MAXN;
    int all = whole && pn <= MAXN ? (int)pn : n;       /* the last term worked out */
    if(n > all) n = all;
    bool cut = whole && n < pn;
    /* UX4: written as taught, powers as powers (no caret) */
    char et[80];
    if(m == 1) strcpy(et, "(a+bx)\x04n\x03 with a = \x06" "0, b = \x06" "1, n = \x06" "2");
    else snprintf(et, sizeof et, "(a+bx\x04%d\x03)\x04n\x03 with a = \x06" "0, b = \x06" "1, n = \x06" "2", m);
    cas_work_text("Expand", et, (cx[]){ a, b, p }, 3);
    cx xm = c_powi(c_sym(s), m), u = cas_simplify(c_mul(b, xm)), t[MAXN + 1], fac = c;
    if(whole) {
        if(pn > 1) binom_whole(a, u, pn, n + 1, cut);
        for(int k = 0; k <= all; k++) t[k] = cas_simplify(c_mul(c_mul(nchoose(p, k), c_powi(a, (int)(pn - k))), cas_expand(c_powi(u, k))));
    }
    else {
        cx ap = cas_simplify(c_pow(a, p));
        u = cas_simplify(c_div(u, a));
        cas_binom_factor(a, c_mul(b, xm), p, u);
        cas_binom_general(p, u, n + 1);
        for(int k = 0; k <= n; k++) t[k] = cas_simplify(c_mul(nchoose(p, k), cas_expand(c_powi(u, k))));
        fac = cas_simplify(c_mul(c, ap));
    }
    if(cas_error) return 0;
    if(!whole || pn > 1) bl_sum("", t, n + 1, cut || !whole);
    if(!c_is(fac, 1)) {
        for(int k = 0; k <= all; k++) t[k] = cas_expand(c_mul(fac, t[k]));
        satext_t o = { .ok = true };
        sa_put(&o, "\x06" "0:");
        o.ref[o.nr++] = fac;
        cas_work_text("Multiply by", o.t, o.ref, o.nr);
        bl_sum("", t, n + 1, cut || !whole);
    }
    if(!whole) {
        cx r = c_fn(F_ABS, c_div(a, b));
        if(m > 1) r = cas_simplify(c_pow(r, c_rat(1, m)));
        *valid = c_rel(R_LT, c_fn(F_ABS, c_sym(s)), r);
        int64_t q;
        if(c_rational(p, &pn, &q)) cas_work("n is not a positive whole number, so the terms never end", 0);
        cas_work_text("Valid while", "|\x06" "1| < 1: \x06" "0", (cx[]){ *valid, u }, 2);
    }
    cx sum[MAXN + 1];
    int nt = 0, nf = 0;
    for(int k = 0; k <= all; k++) {
        if(k == n + 1) nf = nt;
        if(!c_is(t[k], 0)) sum[nt++] = t[k];
    }
    if(cas_error) return 0;
    for(int k = 0; k <= n; k++) cas_binom_t[k] = t[k];
    cas_binom_n = n + 1;
    cas_binom_more = cut || !whole;
    if(cut) {
        cas_binom_first = pn > MAXN ? c_sum(sum, nt) : c_sum(sum, nf);
        if(pn <= MAXN && !quiet_all) { char l[24]; snprintf(l, sizeof l, "All %d terms:", (int)pn + 1); bl_sum(l, t, all + 1, false); }
    }
    return nt ? c_sum(sum, nt) : c_int(0);
}

/* A coefficient: the term in s^w of P (c0 s^m0 + c1 s^m1)^N, P the bracket in front (or none), and with val (or 0) the
   letter in it that makes the coefficient val: "the coefficient of x^2 in (3+kx)(1-5x)^7 is 1477, find k". Its Working:
   the terms of the bracket that are needed, every way of making s^w, the equation, the letter. The term; k = ..., or a
   list of them; 0 with cas_coef_why. */
char const *cas_coef_why;
static cx no_coef(char const *why) { cas_coef_why = why; return 0; }
static void term_name(char *o, int size, int64_t r)        /* before a colon: the x^2 term */
{
    if(r == 0) snprintf(o, size, "Number term:");
    else if(r == 1) snprintf(o, size, "x term:");
    else snprintf(o, size, "x\x04%d\x03 term:", (int)r);
}
/* the bracket's term with c1 s^m1 taken j times, the numbers put in (nl: n's letter, as nCj) */
static void put_bterm(satext_t *o, cx const *cf, cx const *mono, cx N, int64_t n, bool whole, int64_t j)
{
    cx a = mono[0], v = mono[1];
    if(j == 0) { bl_br(o, a, true); if(!c_is(a, 1)) bl_pow(o, N); return; }
    if(whole) {
        if(j < n) { sa_int(o, n); sa_put(o, "\x1c"); sa_int(o, j); }
        if(j < n && !c_is(a, 1)) { sa_put(o, "\xa9"); bl_br(o, a, true); bl_pow(o, c_int(n - j)); }
        bl_uk(o, v, (int)j);
        return;
    }
    if(!c_is(a, 1)) { bl_br(o, a, true); bl_pow(o, N); sa_put(o, "\xa9"); }
    if(j > 1) sa_put(o, "\x01");
    for(int i = 0; i < j; i++) bl_br(o, i ? cas_simplify(c_sub(N, c_int(i))) : N, j == 1);
    if(j > 1) { sa_put(o, "\x02"); sa_int(o, j); sa_put(o, "!\x03"); }
    bl_uk(o, cas_simplify(c_div(v, cf[0])), (int)j);
}
static cx coef_at(cx const *cf, cx N, int64_t n, bool whole, int j)
{
    cx C = nchoose(N, j);
    return cas_simplify(c_mul(C, c_mul(whole ? c_powi(cf[0], (int)(n - j)) : c_pow(cf[0], c_sub(N, c_int(j))), c_powi(cf[1], j))));
}

cx cas_bincoef(cx f, int s, cx w, cx val)
{
    int64_t r, n = 0, nn, dd, m[2];
    cx P = c_int(1), B = f, x = c_sym(s), cf[2], mono[2];
    cas_coef_why = NULL;
    if(!c_integer(w, &r) || r < -40 || r > 40) return no_coef("Power of x: a whole number");
    if(c_type(f) != C_POW && !front_form(f, s, &P, &B)) return no_coef("A bracket to a power, e.g. (1-5x)\xe5\xc7");
    cx N = c_arg(B, 1), base = c_arg(B, 0);
    if(c_type(base) != C_ADD) base = cas_expand(base);
    if(c_type(base) != C_ADD || c_n(base) != 2) return no_coef("The bracket to a power has two terms, e.g. 1-5x");
    for(int i = 0; i < 2; i++) {
        mono[i] = c_arg(base, i);
        cx e = cas_simplify(c_div(c_mul(x, cas_diff(mono[i], s)), mono[i]));
        if(cas_error || !c_integer(e, &m[i])) return no_coef("The bracket to a power: two powers of x, e.g. 2x+3/x");
        cf[i] = cas_simplify(c_div(mono[i], c_powi(x, (int)m[i])));
    }
    if(m[0] == m[1]) return no_coef("The bracket to a power has x in it once");
    if(m[1] == 0) { cx h = mono[0]; mono[0] = mono[1]; mono[1] = h; h = cf[0]; cf[0] = cf[1]; cf[1] = h; m[1] = m[0]; m[0] = 0; }
    bool whole = c_integer(N, &n) && n > 0;
    int nl = c_type(N) == C_SYM && c_kind(N) < 26 && c_kind(N) != s ? c_kind(N) : -1;
    if((whole && n > 200) || (!whole && nl < 0 && !c_rational(N, &nn, &dd))) return no_coef("Power: a number, or a letter to find");
    if(!whole && m[0] != 0) return no_coef("With this power the bracket needs a number, e.g. 1-5x");
    if(nl >= 0 && !val) return no_coef("Fill in Coefficient to find the power");
    /* the front bracket's terms, by power, and which term of the bracket goes with each */
    int np = c_type(P) == C_ADD ? c_n(P) : 1;
    if(np > 8) return no_coef("In front: up to 8 terms");
    cx pt[8], pc[8];
    int64_t pd[8], need[8];
    for(int i = 0; i < np; i++) {
        pt[i] = c_type(P) == C_ADD ? c_arg(P, i) : P;
        cx e = cas_simplify(c_div(c_mul(x, cas_diff(pt[i], s)), pt[i]));
        if(cas_error || !c_integer(e, &pd[i])) return no_coef("In front: powers of x, e.g. 3+kx");
        pc[i] = cas_simplify(c_div(pt[i], c_powi(x, (int)pd[i])));
    }
    for(int i = 1; i < np; i++) for(int j = i; j > 0 && pd[j] < pd[j - 1]; j--) {
        cx h = pt[j]; pt[j] = pt[j - 1]; pt[j - 1] = h; h = pc[j]; pc[j] = pc[j - 1]; pc[j - 1] = h;
        int64_t d = pd[j]; pd[j] = pd[j - 1]; pd[j - 1] = d;
    }
    bool front = np > 1 || !c_is(P, 1);
    int nw = cas_work_n();
    cx found[8];
    int nf = 0;
    /* n unknown: (1+3x)^n: n(n-1)/2! \xa9 9 = 189, n(n-1) = 42; then each whole number tried, in the exact coefficient */
    if(nl >= 0 && !front && c_is(cf[0], 1) && r > 0 && r % m[1] == 0 && r / m[1] <= 4 && !cas_has_letter(val) && !cas_has_letter(cf[1])) {
        int j = (int)(r / m[1]);
        cx bj = cas_simplify(c_powi(cf[1], j)), K = val;
        satext_t o = { .ok = true }, q = { .ok = true };
        if(j > 1) sa_put(&o, "\x01");
        for(int i = 0; i < j; i++) {
            K = c_mul(K, c_int(i + 1));
            for(int e = 0; e < 2; e++) {
                satext_t *z = e ? &q : &o;
                if(i) sa_put(z, "(");
                sa_ref(z, c_sym(nl));
                if(i) { sa_put(z, "-"); sa_int(z, i); sa_put(z, ")"); }
            }
        }
        if(j > 1) { sa_put(&o, "\x02"); sa_int(&o, j); sa_put(&o, "!\x03"); }
        sa_put(&o, "\xa9");
        sa_ref(&o, bj);
        sa_put(&o, " = ");
        sa_ref(&o, val);
        sa_put(&q, " = ");
        sa_ref(&q, cas_simplify(c_div(K, bj)));
        if(o.ok && q.ok && !cas_error) { cas_work_text("Coefficient:", o.t, o.ref, o.nr); cas_work_text("So", q.t, q.ref, q.nr); }
    }
    nw = cas_work_n();
    int64_t n0 = whole ? n : 1, n1 = nl >= 0 ? 100 : n0;
    for(n = n0; n <= n1; n++) {
        if(nl >= 0) { N = c_int(n); whole = true; }
        cx T = c_int(0);
        int ways = 0;
        for(int i = 0; i < np; i++) {
            int64_t up = r - pd[i] - (whole ? m[0] * n : 0), by = m[1] - m[0];
            need[i] = up % by == 0 && up / by >= 0 && up / by <= (whole ? n : 40) ? up / by : -1;
            if(need[i] < 0) continue;
            ways++;
            T = c_add(T, c_mul(pc[i], coef_at(cf, N, n, whole, (int)need[i])));
        }
        T = cas_expand(T);
        if(cas_error) return 0;
        if(nl >= 0) {
            if(cas_has_letter(T) || cas_has_letter(val)) return no_coef("One unknown letter only");
            if(!ways || fabs(cas_eval(T, NULL) - cas_eval(val, NULL)) > 1e-9 * (1 + fabs(cas_eval(val, NULL))) || !c_is(cas_simplify(c_sub(T, val)), 0)) continue;
            if(nf == 8) break;
        }
        else if(!ways) { cas_work_trim(nw); return no_coef("There is no term in this power of x"); }
        /* the Working */
        char l[40], t[90];
        if(nl >= 0) {
            snprintf(t, sizeof t, "\x06" "0 = %d:", (int)n);
            cas_work_text(nf ? "or" : "Try", t, (cx[]){ c_sym(nl) }, 1);
        }
        if(front) cas_work_text("Terms needed from", "\x06" "0:", (cx[]){ nl >= 0 ? c_raw(C_POW, (cx[]){ base, N }, 2) : B }, 1);
        for(int i = np - 1; i >= 0; i--) {
            if(need[i] < 0) continue;
            satext_t o = { .ok = true };
            term_name(l, sizeof l, r - pd[i]);
            sa_put(&o, l);
            sa_put(&o, " ");
            int at = o.n;
            put_bterm(&o, cf, mono, N, n, whole, need[i]);
            cx v = cas_expand(c_mul(coef_at(cf, N, n, whole, (int)need[i]), c_powi(x, (int)(r - pd[i]))));
            if(need[i] || !c_is(v, 1)) { sa_put(&o, " = "); sa_ref(&o, v); }
            else { o.n = at; o.t[at] = 0; sa_put(&o, "1"); }
            if(o.ok) cas_work_text("", o.t, o.ref, o.nr);
        }
        if(front) {
            char h[60];
            if(r == 0) snprintf(h, sizeof h, "number term:"); else if(r == 1) snprintf(h, sizeof h, "x term:"); else snprintf(h, sizeof h, "x\x04%d\x03 term:", (int)r);
            cas_work_text(ways > 1 ? "Every way of making the" : "The one way of making the", h, NULL, 0);
            for(int i = 0; i < np; i++) {
                if(need[i] < 0) continue;
                cx v = cas_expand(c_mul(coef_at(cf, N, n, whole, (int)need[i]), c_powi(x, (int)(r - pd[i]))));
                satext_t o = { .ok = true };
                sa_ref(&o, pt[i]);
                sa_put(&o, "\xa9");
                sa_ref(&o, v);          /* (brackets where it is negative) */
                sa_put(&o, " = ");
                sa_ref(&o, cas_expand(c_mul(pt[i], v)));
                if(o.ok) cas_work_text("", o.t, o.ref, o.nr);
            }
        }
        if(nl >= 0) { cas_work_text("Coefficient:", "\x06" "0, as given", &T, 1); found[nf++] = c_rel(R_EQ, c_sym(nl), c_int(n)); continue; }
        if(!val) { if(front) cas_work("Coefficient:", T); return cas_expand(c_mul(T, c_powi(x, (int)r))); }
        /* the letter: T = val */
        int L = -1;
        for(int k = 0; k < 26; k++) if(k != s && (!c_free_of(T, k) || !c_free_of(val, k))) {
            if(L >= 0) { cas_work_trim(nw); return no_coef("One unknown letter only"); }
            L = k;
        }
        if(L < 0) { cas_work_trim(nw); return no_coef("Put a letter in a bracket for the number to find"); }
        cas_work_text("Coefficient:", "\x06" "0 = \x06" "1", (cx[]){ T, val }, 2);
        cx eq = cas_expand(c_sub(T, val)), co[MAXN + 1];
        int d = cas_poly(eq, L, co, MAXN), low = 0;
        for(int k = 1; k < d; k++) if(!c_is(co[k], 0)) low = k;
        if(d >= 1 && !low && !c_is(co[0], 0) && !(c_is(co[d], 1) && c_is(T, 1))) {      /* -35k = -98, or k^2 = 4 */
            cx K = c_neg(co[0]), Lp = c_powi(c_sym(L), d);
            if(!c_free_of(T, L) && c_cmp(T, c_mul(co[d], Lp))) cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ c_mul(co[d], Lp), K }, 2);
            if(d > 1 && !c_is(co[d], 1)) cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ Lp, cas_simplify(c_div(K, co[d])) }, 2);
        }
        else if(d > 1) cas_work_text("", "\x06" "0 = 0", &eq, 1);
        int nw2 = cas_work_n();
        cx sol = cas_solve(c_rel(R_EQ, eq, c_int(0)), L);
        cas_work_trim(nw2);
        if(!sol || cas_error) { cas_error = 0; return no_coef("This equation can't be solved exactly"); }
        int k = c_type(sol) == C_LIST ? c_n(sol) : 1;
        for(int i = 0; i < k && nf < 8; i++) {
            cx v = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            if(!c_free_of(v, S_I) || !isfinite(cas_eval(v, NULL))) continue;
            found[nf++] = c_rel(R_EQ, c_sym(L), v);
        }
        if(!nf) return no_coef("No real number gives this coefficient");
        if(nf == 1) cas_work("So", found[0]);
        else {
            satext_t o = { .ok = true };
            for(int i = 0; i < nf; i++) { if(i) sa_put(&o, " or "); sa_ref(&o, found[i]); }
            cas_work_text("So", o.t, o.ref, o.nr);
        }
        break;
    }
    if(!nf) return no_coef("No whole number n up to 100 gives this coefficient");
    return nf == 1 ? found[0] : c_list(found, nf);
}
