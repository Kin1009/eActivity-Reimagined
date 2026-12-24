/* V101WORK: an equation solved the way the mark scheme works it (solve(, Solve Exact, Solve a Question: all
   cas_line's solve(): logs (any base, the power, addition and subtraction laws, a log equal to a number),
   exponentials (logs taken, the same base, hidden quadratics in a^x), hidden quadratics in x^2, sqrt x, 1/x,
   modulus (two cases, each checked), fractions (multiplied out, denominators checked) and nCr. Each step is a
   Working line; each root is put back: those outside the equation's domain are named with the reason. 0: not
   one of these, with no lines left, so the older routes run (and the sign change search only where no exact
   method exists). Sayer 18 Dec: 2 log5(3x-2) - log5 x = 2 only said "Found by a sign change search". */
#include "cas.h"
#include "giac_fb.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define R0 "\x06" "0"
#define R1 "\x06" "1"
#define R2 "\x06" "2"
#define NMAX 8

bool cas_eqw_logs;                  /* the last cas_eqwork's lines have logs (shown as log_b, not ln/ln b) */
bool cas_eqw_noreal;                /* the last cas_eqwork found no real roots of a polynomial in U: complex ones only */
static int V;                       /* the unknown */
static char NM[4];                  /* its name, Casio text */
static int UL;                      /* the letter for the substitution (U, or W when the unknown is U) */

static int nt(cx a) { return c_type(a) == C_ADD ? c_n(a) : 1; }
static cx tm(cx a, int i) { return c_type(a) == C_ADD ? c_arg(a, i) : a; }
static int nf(cx a) { return c_type(a) == C_MUL ? c_n(a) : 1; }
static cx fa(cx a, int i) { return c_type(a) == C_MUL ? c_arg(a, i) : a; }
static bool has_fn(cx a, int f)
{
    if(c_type(a) == C_FN && (f < 0 ? c_kind(a) <= F_ATANH : c_kind(a) == f)) return true;
    for(int i = 0; i < c_n(a); i++) if(has_fn(c_arg(a, i), f)) return true;
    return false;
}
/* a power whose exponent holds the unknown (2^x, e^(2x)) */
static bool has_vexp(cx a)
{
    if(c_type(a) == C_POW && !c_free_of(c_arg(a, 1), V)) return true;
    for(int i = 0; i < c_n(a); i++) if(has_vexp(c_arg(a, i))) return true;
    return false;
}
static double at(cx e, cx r)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = i < 26 ? 3.7 : NAN;     /* (a letter: only a log's base, any base will do) */
    sv[V] = cas_eval(r, NULL);
    return cas_eval(e, sv);
}
/* the root fits the equation as typed: 1 yes, 0 no, -1 it can't be told (too big for a double) */
static int fits(cx eq, cx r)
{
    double l = at(c_arg(eq, 0), r), rr = at(c_arg(eq, 1), r);
    if(isnan(l) || isnan(rr)) return 0;
    if(!isfinite(l) || !isfinite(rr)) return -1;
    return fabs(l - rr) <= 1e-8 * (1 + fabs(l) + fabs(rr));
}
static void name_of(int v)
{
    if(v >= 0 && v < 26) { NM[0] = (char)('A' + v); NM[1] = 0; }
    else if(v == S_THETA) strcpy(NM, "\xe6\x47");
    else strcpy(NM, "x");
    UL = v == 20 ? 22 : 20;
}
#ifdef M2_HOST
#include <stdlib.h>
#define WHY(s) do { if(getenv("EQW_DEBUG")) fprintf(stderr, "EQW %s:%d %s\n", __func__, __LINE__, s); } while(0)
#else
#define WHY(s) do { } while(0)
#endif
static void say(char const *t) { cas_work(t, 0); }
static void say3(char const *lab, char const *txt, cx a, cx b, cx c)
{
    cx r[3] = { a, b ? b : a, c ? c : a };
    cas_work_text(lab, txt, r, 3);
}
static cx rej[NMAX];                /* the roots a method rejected (with its reason): a sign change search may find them */
static int nrej;
static void reject(cx r) { if(nrej < NMAX) rej[nrej++] = r; }
static cx X(void) { return c_sym(V); }
static cx U(void) { return c_sym(UL); }
static cx EQ(cx a, cx b) { return c_rel(R_EQ, a, b); }

/* top and bottom: a as one fraction, its parts */
static void num_den(cx a, cx *n, cx *d)
{
    a = cas_together(a);
    cx nn[24], dd[24];
    int a1 = 0, a2 = 0;
    for(int i = 0; i < nf(a) && a1 < 24 && a2 < 24; i++) {
        cx q = fa(a, i);
        int64_t p, r;
        if(c_type(q) == C_POW && c_rational(c_arg(q, 1), &p, &r) && p < 0) dd[a2++] = c_pow(c_arg(q, 0), c_neg(c_arg(q, 1)));
        else if(c_type(q) == C_NUM && c_rational(q, &p, &r) && r != 1) { nn[a1++] = c_int(p); dd[a2++] = c_int(r); }
        else nn[a1++] = q;
    }
    *n = a1 ? c_prod(nn, a1) : c_int(1);
    *d = a2 ? c_prod(dd, a2) : c_int(1);
}

/* "x=a or x=b" (the letter sym, or the unknown when lab is 0) */
static void roots_line(char const *pre, cx lhs, cx const *rt, int n)
{
    char t[120];
    int len = snprintf(t, sizeof t, "%s", pre);
    cx ref[CAS_WORK_REFS];
    int k = 0;
    if(n > CAS_WORK_REFS - 1) n = CAS_WORK_REFS - 1;
    ref[k++] = lhs;
    for(int i = 0; i < n && len < (int)sizeof t - 12; i++) { ref[k++] = rt[i]; len += snprintf(t + len, sizeof t - len, i ? " or \x06" "0=\x06%c" : "\x06" "0=\x06%c", '1' + i); }
    cas_work_text("", t, ref, k);
}

static int cmpd(void const *a, void const *b) { double x = *(double const *)a, y = *(double const *)b; return x < y ? -1 : x > y; }
static void sort_roots(cx *rt, int n)
{
    struct { double v; cx r; } s[16];
    if(n > 16) return;
    for(int i = 0; i < n; i++) { s[i].v = cas_eval(rt[i], NULL); s[i].r = rt[i]; }
    qsort(s, n, sizeof *s, cmpd);
    for(int i = 0; i < n; i++) rt[i] = s[i].r;
}

/* f = 0, f a polynomial in w: its lines (whole coefficients, a positive lead; factorised, else the quadratic
   formula) and its real roots, exact, in rt; -1 when they can't be found exactly */
static int poly_roots(cx f, int w, cx *rt, int max, bool show)
{
    cx c[7];
    int d = cas_poly(f, w, c, 6);
    if(d < 1 || cas_error) return -1;
    int64_t L = 1, p, q;
    for(int i = 0; i <= d; i++) if(c_rational(c[i], &p, &q)) { int64_t a = L, b = q; while(b) { int64_t t = a % b; a = b; b = t; } L = L / a * q; if(L > 1000000) return -1; }
    if(L > 1) f = cas_expand(c_mul(c_int(L), f));
    if(cas_eval(c[d], NULL) < 0) f = cas_expand(c_neg(f));
    d = cas_poly(f, w, c, 6);
    if(d < 1 || cas_error) return -1;
    if(show && d > 1) cas_work("", EQ(f, c_int(0)));
    cx r;
    if(d == 1) {
        rt[0] = cas_simplify(c_neg(c_div(c[0], c[1])));
        return cas_error ? -1 : 1;
    }
    cx fac = cas_factor(f);
    bool split = fac && !cas_error && (c_type(fac) == C_MUL || c_type(fac) == C_POW);
    if(split && show) cas_work("", EQ(fac, c_int(0)));
    else if(d == 2 && show) {
        cas_work("Quadratic formula", 0);
        cas_work("b\xe5\xc2" "-4ac=", cas_simplify(c_sub(c_mul(c[1], c[1]), c_mul(c_int(4), c_mul(c[2], c[0])))));
    }
    cas_error = 0;
    r = cas_solve(EQ(f, c_int(0)), w);
    if(!r || cas_error || c_type(r) != C_LIST) return -1;
    if(c_has_float(r) && !c_has_float(f)) {
        /* (the giac build: giac finds them exactly; the lines are still ours) */
        cx g = giac_on() ? giac_solve_poly(EQ(f, c_int(0)), w) : 0;
        if(!g || c_has_float(g)) return -1;
        r = g;
    }
    int n = 0;
    for(int i = 0; i < c_n(r) && n < max; i++) if(c_free_of(c_arg(r, i), S_I)) rt[n++] = c_arg(r, i);
    sort_roots(rt, n);
    if(!n && d == 2 && show) say("b\xe5\xc2" "-4ac<0: no real roots");
    return n;
}

/* the lines of a polynomial in U already shown: factorised, else the quadratic formula */
static void upoly_lines(cx poly)
{
    cx fac = cas_factor(poly), c[5];
    if(fac && !cas_error && (c_type(fac) == C_MUL || c_type(fac) == C_POW)) cas_work("Factorise:", EQ(fac, c_int(0)));
    else if(!cas_error && cas_poly(poly, UL, c, 4) == 2) {
        cas_work("Quadratic formula", 0);
        cas_work("b\xe5\xc2" "-4ac=", cas_simplify(c_sub(c_mul(c[1], c[1]), c_mul(c_int(4), c_mul(c[2], c[0])))));
    }
    cas_error = 0;
}

/* every root a sign change search finds is one of ours (or we may have lost one: then not this route) */
static bool numeric_agrees(cx eq, cx const *keep, int nk)
{
    int e0 = cas_error, nw = cas_work_n();
    cx r = cas_solve_numeric(eq, V);
    cas_work_trim(nw);
    bool ok = true;
    if(r && !cas_error && c_type(r) == C_LIST)
        for(int i = 0; i < c_n(r) && ok; i++) {
            double x = cas_eval(c_arg(r, i), NULL);
            if(!isfinite(x)) continue;
            ok = false;
            for(int j = 0; j < nk + nrej && !ok; j++) { double y = cas_eval(j < nk ? keep[j] : rej[j - nk], NULL); ok = fabs(x - y) <= 1e-6 * (1 + fabs(x)); }
        }
    cas_error = e0;
    return ok;
}

/* the last lines: the answer (or none), and the list */
static cx finish(cx eq, cx *keep, int nk)
{
    for(int i = 0; i < nk; i++) if(!fits(eq, keep[i])) { WHY("a root does not fit"); return 0; }      /* (a step went wrong: not this route) */
    if(!numeric_agrees(eq, keep, nk)) { WHY("numeric disagrees"); return 0; }
    sort_roots(keep, nk);
    if(!nk) { say(cas_eqw_noreal ? "No real roots" : "No solution"); return c_list(NULL, 0); }
    roots_line(nk == 1 ? "Exactly one solution: " : "Solutions: ", X(), keep, nk);
    return c_list(keep, nk);
}

//--- Logs ------------------------------------------------------------------------------------------

static int64_t ln_int(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) == F_LN) { int64_t b; return c_integer(c_arg(a, 0), &b) && b >= 2 ? b : 0; }
    if(c_type(a) != C_ADD) return 0;
    int64_t m = 1;
    for(int i = 0; i < c_n(a); i++) { int64_t b = ln_int(c_arg(a, i)); if(!b || m > 100000) return 0; m *= b; }
    return m;
}
static cx LB;                       /* the base: a whole number, a letter, or 0 (ln) */
static cx LOG(cx p)
{
    cx l = c_fn_raw(F_LN, p);
    if(!LB) return l;
    return c_raw(C_MUL, (cx[]){ l, c_raw(C_POW, (cx[]){ c_fn_raw(F_LN, LB), c_int(-1) }, 2) }, 2);
}
/* 1/ln b: the base b */
static bool base_of(cx q, cx *b)
{
    if(c_type(q) != C_POW || !c_is(c_arg(q, 1), -1)) return false;
    cx a = c_arg(q, 0);
    int64_t w = ln_int(a);
    if(w) { *b = c_int(w); return true; }
    if(c_type(a) == C_FN && c_kind(a) == F_LN && c_type(c_arg(a, 0)) == C_SYM && c_kind(c_arg(a, 0)) < 26 && c_kind(c_arg(a, 0)) != V) { *b = c_arg(a, 0); return true; }
    return false;
}
/* q = ln n, or a sum of k ln p (ln 72 = 3 ln 2 + 2 ln 3): the number n */
static cx ln_number(cx q)
{
    if(c_type(q) == C_FN && c_kind(q) == F_LN) return c_free_of(c_arg(q, 0), V) && !has_fn(c_arg(q, 0), F_LN) ? c_arg(q, 0) : 0;
    if(c_type(q) != C_ADD) return 0;
    cx n = c_int(1);
    for(int i = 0; i < c_n(q); i++) {
        cx t = c_arg(q, i), k = c_int(1), g = 0;
        for(int j = 0; j < nf(t); j++) {
            cx f = fa(t, j);
            if(c_type(f) == C_NUM) k = c_mul(k, f);
            else if(!g && c_type(f) == C_FN && c_kind(f) == F_LN && c_type(c_arg(f, 0)) == C_NUM) g = c_arg(f, 0);
            else return 0;
        }
        if(!g) return 0;
        n = c_mul(n, c_pow(g, k));
    }
    return n;
}
typedef struct { cx k, g; } lg_t;
typedef struct { lg_t l[NMAX]; int n; cx num; } lside_t;
static int nbase;
static bool log_side(cx s, lside_t *o)
{
    o->n = 0;
    o->num = c_int(0);
    for(int i = 0; i < nt(s); i++) {
        cx t = tm(s, i), k = c_int(1), g = 0, b = 0;
        if(!has_fn(t, F_LN)) { if(!c_free_of(t, V)) return false; o->num = c_add(o->num, t); continue; }
        for(int j = 0; j < nf(t); j++) {
            cx q = fa(t, j);
            cx nn;
            if(c_type(q) == C_FN && c_kind(q) == F_LN && !g) g = c_arg(q, 0);
            else if(!b && base_of(q, &b)) ;
            else if(c_type(q) == C_NUM) k = c_mul(k, q);
            else if(!g && c_type(q) == C_ADD && (nn = ln_number(q))) g = nn;
            else return false;
        }
        int64_t p, r;
        if(!g || !c_rational(k, &p, &r) || o->n >= NMAX) return false;
        if(has_fn(g, F_LN) || has_vexp(g)) return false;
        if(!nbase++) LB = b;
        else if((!b) != (!LB) || (b && c_cmp(b, LB))) return false;
        o->l[o->n].k = k;
        o->l[o->n++].g = g;
    }
    return true;
}
/* the product of g^k over a side's logs (a fraction for negative k), as written */
static cx log_prod(lside_t const *s, bool *neg, bool *pos2, cx *Tout, cx *Bout)
{
    cx top[NMAX], bot[NMAX], cst = c_int(1);
    int nt1 = 0, nb = 0, npos = 0;
    for(int i = 0; i < s->n; i++) {
        int64_t p, q;
        c_rational(s->l[i].k, &p, &q);
        if(p < 0) *neg = true; else npos++;
        cx g = s->l[i].g, k = p < 0 ? c_neg(s->l[i].k) : s->l[i].k;
        if(c_free_of(g, V)) { cst = c_mul(cst, c_pow(g, s->l[i].k)); continue; }
        cx gk = c_is(k, 1) ? g : c_raw(C_POW, (cx[]){ g, k }, 2);
        if(p < 0) bot[nb++] = gk; else top[nt1++] = gk;
    }
    if(npos > 1) *pos2 = true;
    int64_t cp, cq;
    if(c_rational(cst, &cp, &cq)) {
        if(cp != 1) { for(int i = nt1; i > 0; i--) top[i] = top[i - 1]; top[0] = c_int(cp); nt1++; }
        if(cq != 1) { for(int i = nb; i > 0; i--) bot[i] = bot[i - 1]; bot[0] = c_int(cq); nb++; }
    }
    else { for(int i = nt1; i > 0; i--) top[i] = top[i - 1]; top[0] = cst; nt1++; }
    cx T = nt1 == 0 ? c_int(1) : nt1 == 1 ? top[0] : c_raw(C_MUL, top, nt1);
    *Tout = T;
    *Bout = c_int(1);
    if(!nb) return T;
    cx B = nb == 1 ? bot[0] : c_raw(C_MUL, bot, nb);
    *Bout = B;
    return c_raw(C_MUL, (cx[]){ T, c_raw(C_POW, (cx[]){ B, c_int(-1) }, 2) }, 2);
}
/* a side's logs after the power law: each k log g as log g^k (a sum as written) */
static cx log_const(lside_t const *s)       /* the logs of numbers on a side as one number (1: none) */
{
    cx c = c_int(1);
    for(int i = 0; i < s->n; i++) if(c_free_of(s->l[i].g, V)) c = c_mul(c, c_pow(s->l[i].g, s->l[i].k));
    return c;
}
static int log_items(lside_t const *s)      /* the logs a side shows after the power law */
{
    int n = !c_is(log_const(s), 1);
    for(int i = 0; i < s->n; i++) n += !c_free_of(s->l[i].g, V);
    return n;
}
static cx power_side(lside_t const *s, bool with_num)
{
    cx t = with_num ? s->num : c_int(0), c = log_const(s);
    for(int i = 0; i < s->n; i++) {
        int64_t p, q;
        cx g = s->l[i].g;
        if(c_free_of(g, V)) continue;
        c_rational(s->l[i].k, &p, &q);
        cx k = p < 0 ? c_neg(s->l[i].k) : s->l[i].k;
        cx l = LOG(c_is(k, 1) ? g : c_raw(C_POW, (cx[]){ g, k }, 2));
        t = p < 0 ? c_sub(t, l) : c_add(t, l);
    }
    if(!c_is(c, 1)) t = c_add(t, LOG(c));
    return t;
}
static cx mulr(cx a, cx b)      /* a b as written: the number first, a product's factors kept */
{
    if(c_is(b, 1)) return a;
    if(c_is(a, 1)) return b;
    if(c_type(a) == C_NUM) { cx t = a; a = b; b = t; }
    cx f[NMAX + 2];
    int n = 0;
    if(c_type(b) == C_NUM) f[n++] = b;
    for(int i = 0; i < nf(a) && n < NMAX; i++) f[n++] = fa(a, i);
    if(c_type(b) != C_NUM) for(int i = 0; i < nf(b) && n < NMAX + 1; i++) f[n++] = fa(b, i);
    if(c_type(b) == C_NUM && c_type(a) == C_MUL && c_type(c_arg(a, 0)) == C_NUM) return c_mul(a, b);
    return c_raw(C_MUL, f, n);
}
static cx m_logs(cx eq, char const *typed)
{
    lside_t L, R;
    nbase = 0;
    LB = 0;
    if(!log_side(c_arg(eq, 0), &L) || !log_side(c_arg(eq, 1), &R)) { WHY("bail"); return 0; }
    bool any = false;
    for(int i = 0; i < L.n; i++) any |= !c_free_of(L.l[i].g, V);
    for(int i = 0; i < R.n; i++) any |= !c_free_of(R.l[i].g, V);
    if(!any) { WHY("bail"); return 0; }
    /* change of base: the typed bases (log_4 x and log_2 x are both in base 2 here) */
    if(typed && LB) {
        int64_t seen[4];
        int ns = 0;
        for(char const *p = strstr(typed, "logb("); p && ns < 4; p = strstr(p + 5, "logb(")) {
            int64_t b = 0;
            char const *s = p + 5;
            while(*s >= '0' && *s <= '9') b = b * 10 + (*s++ - '0');
            if(*s != ',' || b < 2) continue;
            bool dup = false;
            for(int i = 0; i < ns; i++) dup |= seen[i] == b;
            if(!dup) seen[ns++] = b;
        }
        int64_t B;
        for(int i = 0; ns > 1 && i < ns; i++)
            if(c_integer(LB, &B) && seen[i] != B) {
                int64_t m = 0, w = B;
                for(int j = 1; j < 40 && w <= seen[i]; j++, w *= B) if(w == seen[i]) m = j;
                cx u = c_sym(UL), lb = LB;
                LB = c_int(seen[i]);
                cx lhs = LOG(u);
                LB = lb;
                if(m > 1) cas_work("Change of base:", EQ(lhs, c_raw(C_MUL, (cx[]){ LOG(u), c_raw(C_POW, (cx[]){ c_int(m), c_int(-1) }, 2) }, 2)));
            }
    }
    /* the power law */
    bool pw = false;
    for(int i = 0; i < L.n; i++) pw |= !c_free_of(L.l[i].g, V) && !c_is(L.l[i].k, 1) && !c_is(L.l[i].k, -1);
    for(int i = 0; i < R.n; i++) pw |= !c_free_of(R.l[i].g, V) && !c_is(R.l[i].k, 1) && !c_is(R.l[i].k, -1);
    int64_t p, q;
    bool frac = false;
    for(int i = 0; i < L.n; i++) { c_rational(L.l[i].k, &p, &q); frac |= q != 1; }
    for(int i = 0; i < R.n; i++) { c_rational(R.l[i].k, &p, &q); frac |= q != 1; }
    bool nums = !c_is(L.num, 0) || !c_is(R.num, 0);
    if(nums && R.n && !c_free_of(c_arg(eq, 1), V)) {
        /* logs with the unknown on both sides and a number: the logs to the left */
        for(int i = 0; i < R.n && L.n < NMAX; i++) { L.l[L.n] = R.l[i]; L.l[L.n++].k = c_neg(R.l[i].k); }
        R.n = 0;
        R.num = c_sub(R.num, L.num);
        L.num = c_int(0);
        if(!pw) cas_work("Logs on one side:", EQ(power_side(&L, false), R.num));
    }
    else if(nums && !c_is(L.num, 0)) {
        if(!R.n) { R.num = c_sub(R.num, L.num); L.num = c_int(0); }
        else if(!L.n) { lside_t t = L; L = R; R = t; R.num = c_sub(R.num, L.num); L.num = c_int(0); }
        else { WHY("bail"); return 0; }
    }
    else if(nums && !L.n) { lside_t t = L; L = R; R = t; }
    if(!R.n && L.n == 1 && !c_is(L.l[0].k, 1)) {
        /* k log g = number: divide by k (3 ln(2x-1) = 6: ln(2x-1) = 2) */
        cx k = L.l[0].k;
        if(frac) cas_work("Collect the logs:", EQ(c_raw(C_MUL, (cx[]){ k, LOG(L.l[0].g) }, 2), R.num));
        R.num = cas_simplify(c_div(R.num, k));
        L.l[0].k = c_int(1);
        cas_work("Divide by", k);
        cas_work("", EQ(LOG(L.l[0].g), R.num));
        pw = frac = false;
    }
    if(frac) { WHY("bail"); return 0; }
    if(pw) cas_work("Power law:", EQ(power_side(&L, true), power_side(&R, true)));
    bool neg = false, pos2 = false;
    cx TL, BL, TR = 0, BR = c_int(1);
    cx PL = log_prod(&L, &neg, &pos2, &TL, &BL);
    bool negR = false, posR = false;
    cx PR = R.n ? log_prod(&R, &negR, &posR, &TR, &BR) : 0;
    neg |= negR && log_items(&R) > 1;
    pos2 |= posR;
    if(log_items(&L) > 1 || log_items(&R) > 1) {
        char const *law = neg && pos2 ? "Addition and subtraction laws:" : neg ? "Subtraction law:" : "Addition law:";
        cas_work(law, EQ(LOG(PL), PR ? LOG(PR) : R.num));
    }
    cx lhs, rhs;
    if(PR) {
        cas_work("Same log both sides, so", EQ(PL, PR));
        lhs = PL; rhs = PR;
    }
    else {
        cx b = LB ? LB : c_sym(S_E);
        cx pw2 = c_raw(C_POW, (cx[]){ b, R.num }, 2), val = cas_simplify(c_pow(b, R.num));
        if(cas_error) { WHY("bail"); return 0; }
        cas_work("Undo the log:", EQ(PL, c_cmp(pw2, val) && !c_is(R.num, 1) ? pw2 : val));
        lhs = PL; rhs = val;
        num_den(val, &TR, &BR);
    }
    (void)lhs; (void)rhs;
    if(!c_is(BL, 1) || !c_is(BR, 1)) cas_work("Clear the fraction:", EQ(mulr(TL, BR), mulr(TR, BL)));
    cx f = cas_expand(c_sub(c_mul(TL, BR), c_mul(TR, BL)));
    if(cas_error || (!c_free_of(f, S_E) && has_vexp(f))) { WHY("bail"); return 0; }
    cx rt[NMAX], keep[NMAX];
    int n = poly_roots(f, V, rt, NMAX, true), nk = 0;
    if(n < 0) { WHY("bail"); return 0; }
    if(n) roots_line("", X(), rt, n);
    /* each root: every log of the unknown has a value there */
    for(int i = 0; i < n; i++) {
        int bad = -1;
        double gv = 0;
        for(int j = 0; j < L.n + R.n && bad < 0; j++) {
            lg_t const *l = j < L.n ? &L.l[j] : &R.l[j - L.n];
            if(c_free_of(l->g, V)) continue;
            gv = at(l->g, rt[i]);
            if(!(gv > 0)) bad = j;
        }
        if(bad < 0) { keep[nk++] = rt[i]; continue; }
        lg_t const *l = bad < L.n ? &L.l[bad] : &R.l[bad - L.n];
        reject(rt[i]);
        cx inside = cas_simplify(cas_subst(l->g, V, rt[i]));
        (void)inside; (void)gv;
        say3("", "Reject " R0 ": " R2 ">0 is needed for " R1, EQ(X(), rt[i]), LOG(l->g), l->g);
    }
    cas_eqw_logs = true;
    return finish(eq, keep, nk);
}

//--- Exponentials --------------------------------------------------------------------------------

/* t = k * b^(m x + c) with one base: k, b, m, c (b a number or e) */
static bool exp_term(cx t, cx *k, cx *b, cx *m, cx *c)
{
    *k = c_int(1); *b = 0;
    for(int i = 0; i < nf(t); i++) {
        cx q = fa(t, i);
        if(c_free_of(q, V)) { *k = c_mul(*k, q); continue; }
        if(c_type(q) != C_POW || *b || !c_free_of(c_arg(q, 0), V)) return false;
        cx e = c_arg(q, 1), cf[3];
        if(cas_poly(e, V, cf, 1) != 1) return false;
        *b = c_arg(q, 0); *m = cf[1]; *c = cf[0];
    }
    return *b != 0;
}
/* b as B^e with B the least whole number (8 = 2^3); e 1 when none */
static cx base_split(cx b, int64_t *B)
{
    int64_t n;
    *B = 0;
    if(!c_integer(b, &n) || n < 2) return c_int(1);
    for(int64_t r = 2; r <= n && r < 1000; r++) {
        int64_t v = r;
        int e = 1;
        while(v < n && e < 62) { v *= r; e++; }
        if(v == n) { *B = r; return c_int(e); }
    }
    *B = n;
    return c_int(1);
}
/* r as a power of B (1/8 = 2^-3): the exponent, or 0 */
static cx power_of(cx r, int64_t B)
{
    int64_t p, q;
    if(!c_rational(r, &p, &q) || p <= 0) return 0;
    int e = 0;
    while(p % B == 0 && p > 1) { p /= B; e++; }
    while(q % B == 0 && q > 1) { q /= B; e--; }
    return p == 1 && q == 1 ? c_int(e) : 0;
}
static cx log_value(cx b, cx r)      /* b^x = r: x */
{
    if(c_type(b) == C_SYM && c_kind(b) == S_E) return c_fn(F_LN, r);
    return cas_simplify(c_div(c_fn(F_LN, r), c_fn(F_LN, b)));
}
static cx m_exp(cx eq)
{
    cx f = c_sub(c_arg(eq, 0), c_arg(eq, 1));
    cx ks[NMAX], bs[NMAX], ms[NMAX], cs[NMAX], cst = c_int(0);
    int n = 0;
    for(int i = 0; i < nt(f); i++) {
        cx t = tm(f, i);
        if(c_free_of(t, V)) { cst = c_add(cst, t); continue; }
        if(n >= NMAX || !exp_term(t, &ks[n], &bs[n], &ms[n], &cs[n])) return 0;
        n++;
    }
    if(!n) return 0;
    for(int i = 0; i < n; i++) if(c_has_float(ms[i])) return 0;
    bool e_all = true;
    for(int i = 0; i < n; i++) e_all &= c_type(bs[i]) == C_SYM && c_kind(bs[i]) == S_E;
    /* one power each side (or a power = a number): take logs */
    cx l = c_arg(eq, 0), r = c_arg(eq, 1);
    cx k1, b1, m1, c1, k2, b2, m2, c2;
    bool one_l = nt(l) == 1 && exp_term(l, &k1, &b1, &m1, &c1), one_r = nt(r) == 1 && exp_term(r, &k2, &b2, &m2, &c2);
    if((one_l && c_free_of(r, V)) || (one_r && c_free_of(l, V))) {
        if(!one_l) { cx t = l; l = r; r = t; k1 = k2; b1 = b2; m1 = m2; c1 = c2; }
        cx e1 = c_add(c_mul(m1, X()), c1), P = c_raw(C_POW, (cx[]){ b1, e1 }, 2);
        if(!c_is(k1, 1)) { r = cas_simplify(c_div(r, k1)); cas_work("Divide:", EQ(P, r)); }
        double rv = cas_eval(r, NULL);
        if(!(rv > 0) && isfinite(rv)) {
            say3("", R0 ">0 for every " R1 ", so no solution", P, X(), 0);
            return c_list(NULL, 0);
        }
        int64_t B, Br;
        cx eb = base_split(b1, &B), er = B ? power_of(r, B) : 0;
        cx lin;
        if(B && er && !(c_type(b1) == C_SYM)) {
            /* the same base: 9^x = 27 is 3^(2x) = 3^3 */
            cx left = cas_expand(c_mul(eb, e1));
            char t[60];
            snprintf(t, sizeof t, "%d\x04" R0 "\x03=%d\x04" R1 "\x03", (int)B, (int)B);
            say3("Same base:", t, left, er, 0);
            cas_work("So", EQ(left, er));
            lin = c_sub(left, er);
            (void)Br;
        }
        else if(c_type(b1) == C_SYM) {
            cx L1 = c_fn(F_LN, r);
            cas_work("Take ln of both sides:", EQ(e1, L1));
            lin = c_sub(e1, L1);
        }
        else {
            cx L1 = c_mul(e1, c_fn_raw(F_LN, b1)), L2 = c_fn(F_LN, r);
            cas_work("Take ln of both sides:", EQ(L1, L2));
            lin = c_sub(c_mul(e1, c_fn(F_LN, b1)), L2);
        }
        cx cf[3];
        if(cas_poly(cas_expand(lin), V, cf, 1) != 1 || cas_error) return 0;
        cx x = cas_simplify(c_neg(c_div(cf[0], cf[1])));
        if(cas_error) return 0;
        cx keep[1] = { x };
        return finish(eq, keep, 1);
    }
    if(one_l && one_r && n == 2 && c_is(cst, 0)) {
        /* a^f = b^g: logs of both sides, then x collected */
        cx e1 = c_add(c_mul(m1, X()), c1), e2 = c_add(c_mul(m2, X()), c2);
        cx A = c_add(c_mul(e1, c_fn(F_LN, b1)), c_fn(F_LN, k1)), Bv = c_add(c_mul(e2, c_fn(F_LN, b2)), c_fn(F_LN, k2));
        if(cas_eval(k1, NULL) <= 0 || cas_eval(k2, NULL) <= 0) return 0;
        cx sl = c_is(k1, 1) ? c_mul(e1, c_fn_raw(F_LN, b1)) : A, sr = c_is(k2, 1) ? c_mul(e2, c_fn_raw(F_LN, b2)) : Bv;
        if(c_type(b1) == C_SYM) sl = c_is(k1, 1) ? e1 : A;
        if(c_type(b2) == C_SYM) sr = c_is(k2, 1) ? e2 : Bv;
        int64_t Ba, Bb;
        cx ea = base_split(b1, &Ba), eb2 = base_split(b2, &Bb), cf[3];
        if(Ba && Ba == Bb && c_is(k1, 1) && c_is(k2, 1)) {
            /* the same base: 4^(x+1) = 8^x is 2^(2x+2) = 2^(3x) */
            cx l2 = cas_expand(c_mul(ea, e1)), r2 = cas_expand(c_mul(eb2, e2));
            char t[60];
            snprintf(t, sizeof t, "%d\x04" R0 "\x03=%d\x04" R1 "\x03", (int)Ba, (int)Ba);
            say3("Same base:", t, l2, r2, 0);
            cas_work("So", EQ(l2, r2));
            if(cas_poly(cas_expand(c_sub(l2, r2)), V, cf, 1) != 1 || cas_error) return 0;
            cx x = cas_simplify(c_neg(c_div(cf[0], cf[1])));
            if(cas_error) return 0;
            cx keep[1] = { x };
            return finish(eq, keep, 1);
        }
        cas_work("Take ln of both sides:", EQ(sl, sr));
        if(cas_poly(cas_expand(c_sub(A, Bv)), V, cf, 1) != 1 || cas_error) return 0;
        if(cas_eval(cf[1], NULL) < 0) { cf[1] = c_neg(cf[1]); cf[0] = c_neg(cf[0]); }
        cas_work("Collect the x terms:", EQ(c_mul(X(), cas_simplify(cf[1])), cas_simplify(c_neg(cf[0]))));
        cx x = cas_simplify(c_neg(c_div(cf[0], cf[1])));
        if(cas_error) return 0;
        cx keep[1] = { x };
        return finish(eq, keep, 1);
    }
    /* a hidden polynomial in u = B^(g x): every base a power of one whole number B (or all e) */
    if(n < 2) return 0;
    int64_t B0 = 0;
    cx mm[NMAX], kk[NMAX];
    for(int i = 0; i < n; i++) {
        if(e_all) { mm[i] = ms[i]; kk[i] = c_mul(ks[i], c_pow(c_sym(S_E), cs[i])); continue; }
        int64_t B;
        cx eb = base_split(bs[i], &B);
        if(!B) return 0;
        if(!B0) B0 = B; else if(B != B0) return 0;
        mm[i] = c_mul(eb, ms[i]);
        kk[i] = c_mul(ks[i], c_pow(c_int(B), c_mul(eb, cs[i])));
    }
    /* g: the gcd of the x coefficients (rationals) */
    int64_t gp = 0, gq = 1;
    for(int i = 0; i < n; i++) {
        int64_t p, q;
        if(!c_rational(mm[i], &p, &q)) return 0;
        if(p < 0) p = -p;
        /* gcd(gp/gq, p/q) = gcd(gp q, p gq) / (gq q) */
        int64_t a = gp * q, b = p * gq, d = gq * q;
        while(b) { int64_t t = a % b; a = b; b = t; }
        gp = a; gq = d;
        int64_t t1 = gp, t2 = gq;
        while(t2) { int64_t t = t1 % t2; t1 = t2; t2 = t; }
        gp /= t1; gq /= t1;
    }
    if(!gp) return 0;
    cx g = c_rat(gp, gq);
    int pmin = 0, pmax = 0, pw[NMAX];
    for(int i = 0; i < n; i++) {
        int64_t k;
        if(!c_integer(c_div(mm[i], g), &k) || k > 6 || k < -6) return 0;
        pw[i] = (int)k;
        if(k < pmin) pmin = (int)k;
        if(k > pmax) pmax = (int)k;
    }
    if(pmax - pmin < 2 || pmax - pmin > 4) return 0;
    /* u's base shown: B^g when it is whole (4^x), else B^(gx) */
    cx ub, ue;
    int64_t bg;
    if(e_all) { ub = c_sym(S_E); ue = c_mul(g, X()); }
    else if(gq == 1 && gp < 20 && c_integer(c_pow(c_int(B0), g), &bg) && bg < 100000) { ub = c_int(bg); ue = X(); }
    else { ub = c_int(B0); ue = c_mul(g, X()); }
    cx unit = c_raw(C_POW, (cx[]){ ub, ue }, 2);
    cas_work("Let U =", unit);
    cx poly = cst;
    for(int i = 0; i < n; i++) {
        cx ut = c_mul(kk[i], c_powi(U(), pw[i]));
        poly = c_add(poly, ut);
        /* each power written with U (16^x = U^2, 2^(2x+3) = 8U) when it is not plainly a power of U */
        cx orig = c_raw(C_POW, (cx[]){ bs[i], c_add(c_mul(ms[i], X()), cs[i]) }, 2);
        bool plain = !c_cmp(bs[i], ub) && c_is(cs[i], 0);
        if(!plain) cas_work("", EQ(orig, c_div(ut, ks[i])));
    }
    if(pmin < 0) {
        cas_work("Then", EQ(poly, c_int(0)));
        cas_work("Multiply by", c_powi(U(), -pmin));
        poly = cas_expand(c_mul(poly, c_powi(U(), -pmin)));
    }
    poly = cas_expand(poly);
    {
        cx c[7];
        int d = cas_poly(poly, UL, c, 6);
        if(d < 1) return 0;
        if(cas_eval(c[d], NULL) < 0) poly = cas_expand(c_neg(poly));
    }
    cas_work(pmax - pmin == 2 ? "A quadratic in U:" : pmax - pmin == 3 ? "A cubic in U:" : "A quartic in U:", EQ(poly, c_int(0)));
    cx rt[NMAX], keep[NMAX];
    int nr = poly_roots(poly, UL, rt, NMAX, false), nk = 0;
    if(nr < 0) return 0;
    upoly_lines(poly);
    if(nr) roots_line("", U(), rt, nr);
    else cas_eqw_noreal = true;
    for(int i = 0; i < nr; i++) {
        double uv = cas_eval(rt[i], NULL);
        if(!(uv > 0)) { say3("", R0 " has no solution: " R1 ">0", EQ(unit, rt[i]), unit, 0); continue; }
        cx x = c_div(log_value(ub, rt[i]), cas_simplify(c_div(ue, X())));
        x = cas_simplify(x);
        if(cas_error) return 0;
        say3("", R0 ", so " R1, EQ(unit, rt[i]), EQ(X(), x), 0);
        keep[nk++] = x;
    }
    return finish(eq, keep, nk);
}

//--- Hidden quadratics in x^2, sqrt x, 1/x ---------------------------------------------------------------

/* sqrt(a+b sqrt c) as sqrt m + sqrt n when a^2-b^2 c is a square d^2 (m, n = (a+-d)/2), else 0 */
static cx denest(cx u)
{
    if(c_type(u) != C_ADD || c_n(u) != 2) return 0;
    int64_t ap, aq, bp = 1, bq = 1, cp, cq;
    cx A = c_arg(u, 0), B = c_arg(u, 1);
    if(!c_rational(A, &ap, &aq)) { cx t = A; A = B; B = t; if(!c_rational(A, &ap, &aq)) return 0; }
    /* B = b sqrt c: b its number, c the square of the rest (a whole number) */
    cx R = B;
    if(c_type(B) == C_MUL) {
        cx rest[8];
        int nr = 0;
        for(int i = 0; i < c_n(B); i++) {
            int64_t p, q;
            if(c_rational(c_arg(B, i), &p, &q)) { bp *= p; bq *= q; }
            else if(nr < 8) rest[nr++] = c_arg(B, i);
            else return 0;
        }
        if(!nr) return 0;
        R = nr == 1 ? rest[0] : c_raw(C_MUL, rest, nr);
    }
    cx RR = cas_simplify(c_mul(R, R));
    if(cas_error || !c_rational(RR, &cp, &cq) || cq != 1 || cp < 2 || !(cas_eval(R, NULL) > 0)) { cas_error = 0; return 0; }
    cx a = c_rat(ap, aq), b = c_rat(bp, bq);
    cx n2 = cas_simplify(c_sub(c_mul(a, a), c_mul(c_mul(b, b), c_int(cp))));
    int64_t np, nq;
    if(cas_error || !c_rational(n2, &np, &nq) || np < 0) return 0;
    int64_t sp = (int64_t)llround(sqrt((double)np)), sq = (int64_t)llround(sqrt((double)nq));
    if(sp * sp != np || sq * sq != nq) return 0;
    cx d = c_rat(sp, sq);
    cx m = cas_simplify(c_div(c_add(a, d), c_int(2))), n = cas_simplify(c_div(c_sub(a, d), c_int(2)));
    if(cas_error || cas_eval(m, NULL) <= 0 || cas_eval(n, NULL) < 0) return 0;
    cx r = cas_simplify(bp > 0 ? c_add(c_pow(m, c_rat(1, 2)), c_pow(n, c_rat(1, 2))) : c_sub(c_pow(m, c_rat(1, 2)), c_pow(n, c_rat(1, 2))));
    if(cas_error || fabs(cas_eval(r, NULL) - sqrt(cas_eval(u, NULL))) > 1e-9 * (1 + fabs(cas_eval(r, NULL)))) { cas_error = 0; return 0; }
    return r;
}

static cx m_hidden(cx eq)
{
    cx f = cas_expand(c_sub(c_arg(eq, 0), c_arg(eq, 1)));
    int n = nt(f);
    cx k[NMAX];
    int64_t ep[NMAX], eq_[NMAX];
    if(n < 2 || n > NMAX) return 0;
    int nz = 0;
    for(int i = 0; i < n; i++) {
        cx t = tm(f, i), e = c_int(0);
        k[i] = c_int(1);
        for(int j = 0; j < nf(t); j++) {
            cx q = fa(t, j);
            if(c_free_of(q, V)) { k[i] = c_mul(k[i], q); continue; }
            if(c_type(q) == C_SYM) { e = c_int(1); continue; }
            if(c_type(q) == C_POW && c_type(c_arg(q, 0)) == C_SYM && c_kind(c_arg(q, 0)) == V) { e = c_arg(q, 1); continue; }
            return 0;
        }
        if(!c_rational(e, &ep[i], &eq_[i])) return 0;
        if(ep[i]) nz++;
    }
    /* the gcd of the exponents, signed so that they are positive */
    int sgn = 0;
    int64_t gp = 0, gq = 1;
    bool plain = true;
    for(int i = 0; i < n; i++) {
        if(!ep[i]) continue;
        int s = ep[i] < 0 ? -1 : 1;
        if(!sgn) sgn = s; else if(s != sgn) return 0;
        if(eq_[i] != 1 || ep[i] < 0) plain = false;
        int64_t p = ep[i] < 0 ? -ep[i] : ep[i], q = eq_[i];
        int64_t a = gp * q, b = p * gq, d = gq * q;
        while(b) { int64_t t = a % b; a = b; b = t; }
        gp = a; gq = d;
        int64_t t1 = gp, t2 = gq;
        while(t2) { int64_t t = t1 % t2; t1 = t2; t2 = t; }
        gp /= t1; gq /= t1;
    }
    if(!gp || nz < 2) return 0;
    if(plain && gp == 1 && gq == 1) return 0;      /* an ordinary polynomial: its own route */
    cx g = c_rat(sgn * gp, gq), unit = c_pow(X(), g);
    int deg = 0;
    cx poly = c_int(0);
    for(int i = 0; i < n; i++) {
        int64_t d;
        if(!c_integer(c_div(c_rat(ep[i], eq_[i]), g), &d) || d < 0 || d > 4) return 0;
        if(d > deg) deg = (int)d;
        poly = c_add(poly, c_mul(k[i], c_powi(U(), (int)d)));
    }
    if(deg < 2) return 0;
    cas_work("Let U =", unit);
    cas_work(deg == 2 ? "A quadratic in U:" : deg == 3 ? "A cubic in U:" : "A quartic in U:", EQ(poly, c_int(0)));
    cx rt[NMAX], keep[NMAX];
    int nr = poly_roots(poly, UL, rt, NMAX, false), nk = 0;
    if(nr < 0) return 0;
    upoly_lines(poly);
    if(nr) roots_line("", U(), rt, nr);
    else { say("No real values of U"); cas_eqw_noreal = true; }
    /* back to x: U = x^(s/t) */
    int64_t s = sgn * gp, t = gq;
    for(int i = 0; i < nr; i++) {
        double uv = cas_eval(rt[i], NULL);
        cx e = EQ(unit, rt[i]);
        if(uv == 0 && s < 0) { say3("", R0 " has no solution", e, 0, 0); continue; }
        if(uv < 0 && (t % 2 == 0 || s % 2 == 0)) {
            say3("", R0 " has no solution: " R1 "\x12" "0", e, unit, 0);
            continue;
        }
        cx x = (s == 2 && t == 1) ? denest(rt[i]) : 0;
        if(!x) x = cas_simplify(c_pow(rt[i], c_rat(t, s)));
        if(cas_error) return 0;
        if(s % 2 == 0 && uv > 0) {
            cx x2 = cas_simplify(c_neg(x));
            say3("", R0 ", so " R1 " or " R2, e, EQ(X(), x2), EQ(X(), x));
            if(nk + 2 > NMAX) return 0;
            keep[nk++] = x2;
            keep[nk++] = x;
        }
        else {
            say3("", R0 ", so " R1, e, EQ(X(), x), 0);
            if(nk + 1 > NMAX) return 0;
            keep[nk++] = x;
        }
    }
    /* (two U values can give one x) */
    int m = 0;
    for(int i = 0; i < nk; i++) { bool dup = false; for(int j = 0; j < m; j++) dup |= !c_cmp(keep[j], keep[i]); if(!dup) keep[m++] = keep[i]; }
    return finish(eq, keep, m);
}

//--- Modulus ------------------------------------------------------------------------------------------

static int count_abs(cx a, cx *in)
{
    int n = 0;
    if(c_type(a) == C_FN && c_kind(a) == F_ABS) { *in = c_arg(a, 0); n++; }
    for(int i = 0; i < c_n(a); i++) n += count_abs(c_arg(a, i), in);
    return n;
}
static int case_roots(char const *lab, cx A, cx B, cx *rt, int max)
{
    cas_work(lab, EQ(A, B));
    cx f = cas_expand(c_sub(A, B));
    if(c_free_of(f, V)) { say(c_is(f, 0) ? "True for every x" : "No solution"); return c_is(f, 0) ? -1 : 0; }
    int n = poly_roots(f, V, rt, max, cas_poly(f, V, (cx[7]){ 0 }, 6) > 1);
    if(n > 0 && !(n == 1 && !c_cmp(A, X()) && c_free_of(B, V))) roots_line("", X(), rt, n);
    return n;
}
static cx m_abs(cx eq)
{
    cx l = c_arg(eq, 0), r = c_arg(eq, 1), il = 0, ir = 0;
    int nl = count_abs(l, &il), nr = count_abs(r, &ir);
    cx A, B, rt[NMAX], cand[NMAX], keep[NMAX];
    int nc = 0;
    if(nl == 1 && nr == 1 && c_type(l) == C_FN && c_type(r) == C_FN) {
        /* |A| = |B|: A = B or A = -B */
        A = il; B = ir;
        int n1 = case_roots("Either", A, B, rt, NMAX);
        if(n1 < 0) return 0;
        for(int i = 0; i < n1; i++) cand[nc++] = rt[i];
        int n2 = case_roots("Or", A, c_neg(B), rt, NMAX - nc);
        if(n2 < 0) return 0;
        for(int i = 0; i < n2; i++) cand[nc++] = rt[i];
        B = 0;
    }
    else if(nl + nr == 1) {
        if(nr) { cx t = l; l = r; r = t; il = ir; }
        /* a|A| + P = Q: |A| = (Q - P)/a */
        cx ab = c_fn(F_ABS, il);
        cx f = cas_expand(c_sub(l, r));
        /* f = a|A| + other */
        cx h = 0;
        {
            cx a = c_int(0), other = c_int(0);
            for(int i = 0; i < nt(f); i++) {
                cx t = tm(f, i);
                bool has = false;
                for(int j = 0; j < nf(t); j++) if(!c_cmp(fa(t, j), ab)) has = true;
                if(has) a = c_add(a, cas_simplify(c_div(t, ab)));
                else other = c_add(other, t);
            }
            if(c_is(a, 0) || !c_free_of(a, V) || has_fn(other, F_ABS)) return 0;
            h = cas_simplify(c_div(c_neg(other), a));
        }
        if(cas_error) return 0;
        if(c_cmp(l, ab) || c_cmp(r, h)) cas_work("Modulus on its own:", EQ(ab, h));
        B = h; A = il;
        if(c_free_of(B, V) && cas_eval(B, NULL) < 0) { say3("", R0 "\x12" "0, so no solution", ab, 0, 0); return c_list(NULL, 0); }
        int n1 = case_roots("Either", A, B, rt, NMAX);
        if(n1 < 0) return 0;
        for(int i = 0; i < n1; i++) cand[nc++] = rt[i];
        int n2 = case_roots("Or", A, c_neg(B), rt, NMAX - nc);
        if(n2 < 0) return 0;
        for(int i = 0; i < n2; i++) cand[nc++] = rt[i];
    }
    else return 0;
    int nk = 0;
    for(int i = 0; i < nc; i++) {
        bool dup = false;
        for(int j = 0; j < nk; j++) dup |= !c_cmp(keep[j], cand[i]);
        if(dup) continue;
        if(B && !c_free_of(B, V)) {
            cx bv = cas_simplify(cas_subst(B, V, cand[i]));
            if(cas_eval(bv, NULL) < 0) { reject(cand[i]); say3("", "Reject " R0 ": " R1 "<0", EQ(X(), cand[i]), EQ(B, bv), 0); continue; }
            say3("", "Check " R0 ": " R1 "\x12" "0", EQ(X(), cand[i]), EQ(B, bv), 0);
        }
        keep[nk++] = cand[i];
    }
    return finish(eq, keep, nk);
}

//--- Fractions ------------------------------------------------------------------------------------------

static cx m_frac(cx eq)
{
    cx l = c_arg(eq, 0), r = c_arg(eq, 1), dens[NMAX];
    int nd = 0;
    for(int s = 0; s < 2; s++) {
        cx side = s ? r : l;
        for(int i = 0; i < nt(side); i++) {
            cx t = tm(side, i);
            for(int j = 0; j < nf(t); j++) {
                cx q = fa(t, j);
                int64_t p, qq;
                if(c_free_of(q, V)) continue;
                if(c_type(q) == C_POW && c_rational(c_arg(q, 1), &p, &qq)) {
                    if(qq != 1) return 0;
                    if(p < 0) {
                        cx b = c_arg(q, 0);
                        if(cas_poly(b, V, (cx[7]){ 0 }, 6) < 1) return 0;
                        int k = 0;
                        while(k < nd && c_cmp(c_arg(dens[k], 0), b)) k++;
                        if(k == nd) { if(nd == NMAX) return 0; dens[nd++] = c_raw(C_POW, (cx[]){ b, c_int(-p) }, 2); }
                        else { int64_t e0; c_integer(c_arg(dens[k], 1), &e0); if(-p > e0) dens[k] = c_raw(C_POW, (cx[]){ b, c_int(-p) }, 2); }
                    }
                    continue;
                }
                if(c_type(q) == C_SYM || c_type(q) == C_ADD) { if(cas_poly(q, V, (cx[7]){ 0 }, 6) < 0) return 0; continue; }
                return 0;
            }
        }
    }
    if(!nd) return 0;
    cx D[NMAX];
    for(int i = 0; i < nd; i++) { int64_t e; c_integer(c_arg(dens[i], 1), &e); D[i] = e == 1 ? c_arg(dens[i], 0) : dens[i]; }
    cx Dall = nd == 1 ? D[0] : c_raw(C_MUL, D, nd), Dv = c_int(1);
    for(int i = 0; i < nd; i++) Dv = c_mul(Dv, c_pow(c_arg(dens[i], 0), c_arg(dens[i], 1)));
    cx Lp = cas_expand(cas_simplify(c_mul(l, Dv))), Rp = cas_expand(cas_simplify(c_mul(r, Dv)));
    if(cas_error || cas_poly(Lp, V, (cx[7]){ 0 }, 6) < 0 || cas_poly(Rp, V, (cx[7]){ 0 }, 6) < 0) return 0;
    cas_work("Multiply both sides by", Dall);
    cas_work("", EQ(Lp, Rp));
    cx rt[NMAX], keep[NMAX];
    int n = poly_roots(cas_expand(c_sub(Lp, Rp)), V, rt, NMAX, true), nk = 0;
    if(n < 0) return 0;
    if(n) roots_line("", X(), rt, n);
    for(int i = 0; i < n; i++) {
        int bad = -1;
        for(int j = 0; j < nd && bad < 0; j++) if(c_is(cas_simplify(cas_subst(c_arg(dens[j], 0), V, rt[i])), 0)) bad = j;
        if(bad < 0) { keep[nk++] = rt[i]; continue; }
        reject(rt[i]);
        say3("", "Reject " R0 ": it makes " R1, EQ(X(), rt[i]), EQ(c_arg(dens[bad], 0), c_int(0)), 0);
    }
    return finish(eq, keep, nk);
}

//--- nCr --------------------------------------------------------------------------------------------

static int fact_k;                  /* the largest r of an nCr */
static cx unfact(cx a)
{
    int n = c_n(a);
    if(!n || n > 24) return a;
    cx v[24];
    for(int i = 0; i < n; i++) v[i] = unfact(c_arg(a, i));
    if(c_type(a) == C_MUL) {
        /* n! / (n-k)! as n(n-1)...(n-k+1) */
        for(int i = 0; i < n; i++) {
            if(!v[i] || c_type(v[i]) != C_FN || c_kind(v[i]) != F_FACT) continue;
            for(int j = 0; j < n; j++) {
                if(!v[j] || c_type(v[j]) != C_POW || !c_is(c_arg(v[j], 1), -1)) continue;
                cx d = c_arg(v[j], 0);
                if(c_type(d) != C_FN || c_kind(d) != F_FACT) continue;
                int64_t k;
                if(!c_integer(cas_simplify(c_sub(c_arg(v[i], 0), c_arg(d, 0))), &k) || k < 0 || k > 8) continue;
                cx p = c_int(1);
                for(int m = 0; m < k; m++) p = c_mul(p, c_sub(c_arg(v[i], 0), c_int(m)));
                if(k > fact_k) fact_k = (int)k;
                v[i] = p; v[j] = c_int(1);
            }
        }
        return c_prod(v, n);
    }
    if(c_type(a) == C_ADD) return c_sum(v, n);
    if(c_type(a) == C_POW) return c_pow(v[0], v[1]);
    if(c_type(a) == C_REL) return c_rel(c_kind(a), v[0], v[1]);
    return a;
}
static cx m_ncr(cx eq)
{
    fact_k = 0;
    cx e = unfact(eq);
    if(has_fn(e, F_FACT) || cas_error || !fact_k) { WHY("bail"); return 0; }
    cas_work("Write out the combinations:", e);
    cx f = cas_expand(c_sub(c_arg(e, 0), c_arg(e, 1)));
    cx rt[NMAX], keep[NMAX];
    int n = poly_roots(f, V, rt, NMAX, true), nk = 0;
    if(n < 0) { WHY("bail"); return 0; }
    if(n) roots_line("", X(), rt, n);
    cx bad[NMAX];
    int nb = 0;
    for(int i = 0; i < n; i++) {
        int64_t w;
        if(c_integer(rt[i], &w) && w >= fact_k) { keep[nk++] = rt[i]; continue; }
        reject(rt[i]);
        bad[nb++] = rt[i];
    }
    if(nb) {
        char t[100];
        cx ref[CAS_WORK_REFS];
        int len = snprintf(t, sizeof t, "Reject "), k = 0;
        ref[k++] = X();
        for(int i = 0; i < nb && i < 4; i++) { ref[k++] = bad[i]; len += snprintf(t + len, sizeof t - len, i ? ", \x06" "0=\x06%c" : "\x06" "0=\x06%c", '1' + i); }
        snprintf(t + len, sizeof t - len, ": %s must be a whole number, at least %d", NM, fact_k);
        cas_work_text("", t, ref, k);
    }
    return finish(eq, keep, nk);
}


//--- One power on its own: x^4=5, x^(2/3)=4, 8x^3+1=0 --------------------------------------------------

static cx m_power(cx eq)
{
    cx f = cas_expand(c_sub(c_arg(eq, 0), c_arg(eq, 1)));
    if(nt(f) != 2) return 0;
    cx pw = 0, k = c_int(1), c = 0;
    for(int i = 0; i < 2; i++) {
        cx t = tm(f, i);
        if(c_free_of(t, V)) { if(c) return 0; c = t; continue; }
        if(pw) return 0;
        for(int j = 0; j < nf(t); j++) {
            cx q = fa(t, j);
            if(c_free_of(q, V)) k = c_mul(k, q);
            else if(!pw && (c_type(q) == C_SYM || (c_type(q) == C_POW && c_type(c_arg(q, 0)) == C_SYM && c_kind(c_arg(q, 0)) == V))) pw = q;
            else return 0;
        }
    }
    if(!pw || !c) return 0;
    int64_t p, q;
    cx e = c_type(pw) == C_SYM ? c_int(1) : c_arg(pw, 1);
    if(!c_rational(e, &p, &q) || p == 0 || (q == 1 && p >= 1 && p <= 2)) return 0;    /* (x and x^2: their own route) */
    cx val = cas_simplify(c_div(c_neg(c), k));
    double vv = cas_eval(val, NULL);
    if(cas_error || !isfinite(vv)) return 0;
    cas_work("Power on its own:", EQ(pw, val));
    cx keep[2];
    int nk = 0;
    int64_t ap = p < 0 ? -p : p;
    if(vv == 0) {
        if(p < 0) { say3("", R0 " is never 0, so no solution", pw, 0, 0); return finish(eq, keep, 0); }
        keep[nk++] = c_int(0);
    }
    else if(vv < 0 && (ap % 2 == 0 || q % 2 == 0)) {
        say3("", ap % 2 == 0 ? R0 "\x12" "0 for every x, so no solution" : R0 "\x12" "0 (a square root), so no solution", pw, 0, 0);
        if(q == 1) cas_eqw_noreal = true;
    }
    else {
        cx root = vv < 0 ? cas_simplify(c_neg(c_pow(c_neg(val), c_rat(q, p)))) : cas_simplify(c_pow(val, c_rat(q, p)));
        if(cas_error) return 0;
        if(ap % 2 == 0 && q % 2 == 1) {
            keep[nk++] = cas_simplify(c_neg(root));
            keep[nk++] = root;
            roots_line(q != 1 ? "Undo the power, both signs: " : ap == 2 ? "Square root, both signs: " : "Take the root, both signs: ", X(), keep, nk);
        }
        else {
            keep[nk++] = root;
            roots_line(q == 1 && ap > 1 ? "Take the root: " : "Undo the power: ", X(), keep, nk);
        }
        if(cas_error) return 0;
    }
    return finish(eq, keep, nk);
}

//--- sinh, cosh, tanh: written in e^x ----------------------------------------------------------------

static bool has_hyp(cx a)
{
    if(c_type(a) == C_FN && (c_kind(a) == F_SINH || c_kind(a) == F_COSH || c_kind(a) == F_TANH)) return true;
    for(int i = 0; i < c_n(a); i++) if(has_hyp(c_arg(a, i))) return true;
    return false;
}
static cx hyp_e(cx a)
{
    int n = c_n(a);
    if(!n || c_free_of(a, V)) return a;
    cx v[n];
    for(int i = 0; i < n; i++) v[i] = hyp_e(c_arg(a, i));
    switch(c_type(a)) {
    case C_FN: {
        int k = c_kind(a);
        cx P = c_pow(c_sym(S_E), v[0]), M = c_pow(c_sym(S_E), c_neg(v[0]));
        if(k == F_SINH) return c_div(c_sub(P, M), c_int(2));
        if(k == F_COSH) return c_div(c_add(P, M), c_int(2));
        if(k == F_TANH) return c_div(c_sub(P, M), c_add(P, M));
        return n == 1 ? c_fn(k, v[0]) : 0; }
    case C_ADD: { cx s = c_int(0); for(int i = 0; i < n; i++) s = c_add(s, v[i]); return s; }
    case C_MUL: { cx s = c_int(1); for(int i = 0; i < n; i++) s = c_mul(s, v[i]); return s; }
    case C_POW: return c_pow(v[0], v[1]);
    case C_REL: return c_rel(c_kind(a), v[0], v[1]);
    }
    return 0;
}
static cx m_hyp(cx eq)
{
    cx e2 = hyp_e(eq);
    if(!e2 || cas_error) return 0;
    cas_work("Write in e^x:", e2);
    cx f = cas_simplify(c_sub(c_arg(e2, 0), c_arg(e2, 1))), n, d;
    num_den(f, &n, &d);
    if(!c_free_of(d, V)) { n = cas_expand(n); cas_work("Multiply by the bottom:", EQ(n, c_int(0))); }
    else n = cas_expand(c_mul(f, c_int(2)));
    cx r = m_exp(EQ(n, c_int(0)));
    return r && !cas_error ? r : 0;
}

//--- The way in --------------------------------------------------------------------------------------

cx cas_eqwork(cx eq, int v, char const *typed)
{
    cas_eqw_logs = false;
    cas_eqw_noreal = false;
#ifdef M2_HOST
    if(getenv("EQW_OFF")) return 0;
#endif
    if(!eq || c_type(eq) != C_REL || c_kind(eq) != R_EQ || v < 0) return 0;
    V = v;
    name_of(v);
    for(int s = 0; s < S_PI; s++) if(s != v && !c_free_of(eq, s)) {
        /* another letter: only a log's base (log_a) */
        bool base = false;
        if(typed) for(char const *p = strstr(typed, "logb("); p; p = strstr(p + 5, "logb(")) if(p[5] == 'A' + s && p[6] == ',') base = true;
        if(!base) return 0;
    }
    bool hyp = has_hyp(eq) && !has_fn(hyp_e(eq), -1);
    if(!hyp && has_fn(eq, -1)) return 0;    /* sin, cos, tan ... : Trig Solve's route */
    int e0 = cas_error, nw = cas_work_n();
    cx r = 0;
    nrej = 0;
    if(hyp) r = m_hyp(eq);
    else if(has_fn(eq, F_FACT)) r = m_ncr(eq);
    else if(has_fn(eq, F_ABS)) r = m_abs(eq);
    else if(has_fn(eq, F_LN)) r = m_logs(eq, typed);
    else if(has_vexp(eq)) r = m_exp(eq);
    else {
        r = m_power(eq);
        if(!r && !cas_error) { cas_work_trim(nw); nrej = 0; cas_eqw_noreal = false; r = m_hidden(eq); }
        if(!r && !cas_error) { cas_work_trim(nw); nrej = 0; cas_eqw_noreal = false; r = m_frac(eq); }
    }
    if(!r || cas_error) { cas_error = e0; cas_work_trim(nw); cas_eqw_logs = false; cas_eqw_noreal = false; return 0; }
    return r;
}
