/* CG100+ symbolic core, part 4: trig equations in an interval (ALG11).
   cas_trigsolve(eq, s, lo, hi, half) finds every root numerically (sign
   changes, then touching roots), then writes each exactly where it can:
   k pi/q, or a base angle from the equation's own exact kernel values plus a
   whole number of periods; otherwise a decimal. half = the angle unit's half
   turn (pi, 180 or 200): the functions take radians, so s is scaled. */
#include "cas.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define TMP S_K3
#define MAXR 64
#define STEPS 6000

static double F(cx f, int s, double t)
{
    static double sv[S_COUNT];
    static int last = -1;               /* PERF2: only the letter set last time goes back to NAN */
    if(last < 0) for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    else sv[last] = NAN;
    sv[s] = t;
    last = s;
    return cas_eval(f, sv);
}

static cx k_abs(cx k) { return cas_eval(k, NULL) < 0 ? c_neg(k) : k; }

static bool linear(cx u, int s, cx *a, cx *b)
{
    cx c[2];
    if(c_free_of(u, s) || cas_poly(u, s, c, 1) != 1) return false;
    *a = c[1]; *b = c[0];
    return true;
}

static cx rebuild(cx a, cx const *v)
{
    switch(c_type(a)) {
    case C_ADD: return c_sum(v, c_n(a));
    case C_MUL: return c_prod(v, c_n(a));
    case C_POW: return c_pow(v[0], v[1]);
    case C_FN: return c_fn(c_kind(a), v[0]);
    }
    return a;
}
static cx replace(cx a, cx u, cx w)
{
    if(!c_cmp(a, u)) return w;
    int n = c_n(a);
    if(!n) return a;
    cx v[n];
    bool ch = false;
    for(int i = 0; i < n; i++) { v[i] = replace(c_arg(a, i), u, w); if(v[i] != c_arg(a, i)) ch = true; }
    return ch ? rebuild(a, v) : a;
}

/* the argument of every sin, cos, tan times k */
static cx to_radians(cx a, cx k)
{
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN))
        return c_fn(c_kind(a), c_mul(k, to_radians(c_arg(a, 0), k)));
    int n = c_n(a);
    if(!n) return a;
    cx v[n];
    bool ch = false;
    for(int i = 0; i < n; i++) { v[i] = to_radians(c_arg(a, i), k); if(v[i] != c_arg(a, i)) ch = true; }
    return ch ? rebuild(a, v) : a;
}

/* sin/cos/tan of a linear argument */
static int kernels(cx a, int s, cx *k, int n, int max)
{
    cx p, q;
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN)
       && linear(c_arg(a, 0), s, &p, &q)) {
        for(int i = 0; i < n; i++) if(!c_cmp(k[i], a)) return n;
        if(n < max) k[n++] = a;
        return n;
    }
    for(int i = 0; i < c_n(a); i++) n = kernels(c_arg(a, i), s, k, n, max);
    return n;
}

/* an exact number close to v: p/q or +-sqrt(p/q), small q */
static cx exact_value(double v)
{
    for(int q = 1; q <= 24; q++) {
        double p = round(v * q);
        if(fabs(v - p / q) < 1e-11) return c_rat((int64_t)p, q);
        double p2 = round(v * v * q);
        if(p2 > 0 && fabs(v * v - p2 / q) < 1e-11) {
            cx r = c_sqrt(c_rat((int64_t)p2, q));
            return v < 0 ? c_neg(r) : r;
        }
    }
    return 0;
}

/* root r (radians) of f: an exact form, or 0 */
static cx logged[8][2];
static int nlogged;
static cx half_;                    /* the angle unit's half turn, for the working */

/* an angle in radians as the user's unit shows it */
static cx in_unit(cx a)
{
    if(c_type(half_) == C_SYM) return a;
    cx d = c_div(c_mul(a, half_), c_sym(S_PI));
    return c_type(d) == C_NUM ? d : c_flt(cas_eval(d, NULL));
}

/* an expression in radians written back in the user's unit (exact) */
static cx arg_in_unit(cx a)
{
    return c_type(half_) == C_SYM ? a : c_div(c_mul(a, half_), c_sym(S_PI));
}

/* UX4: the kernel values the roots came from, written after the search (log_summary) */
static cx logged_base[8];
static int hit_k;                   /* the logged value the last exact_root used, -1: none */
static void log_kernel(cx K, cx val, cx base, int fk)
{
    (void)fk;
    for(int i = 0; i < nlogged; i++) if(!c_cmp(logged[i][0], K) && !c_cmp(logged[i][1], val)) { hit_k = i; return; }
    if(nlogged < 8) { logged[nlogged][0] = K; logged[nlogged][1] = val; logged_base[nlogged] = base; hit_k = nlogged++; }
}

static cx exact_root(cx f, int s, double r, cx const *ks, int nk, bool radians, double tiny)
{
    cx pi = c_sym(S_PI);
    double unit = radians ? M_PI : 1;
    for(int i = 0; i < nk; i++) {
        cx K = ks[i], A = c_arg(K, 0), a, b;
        if(!linear(A, s, &a, &b)) continue;     /* V200CRASH: (its memory full after many roots) a and b were never set */
        double vA = cas_eval(cas_subst(A, s, c_flt(r)), NULL), v = F(K, s, r);
        if(!isfinite(v) || fabs(v) > 1e6) continue;     /* UX3: tan at its asymptote (1/tan x = 0): no kernel value */
        /* the kernel's exact value: from the equation in that kernel alone, else by its look */
        cx val = 0, g = replace(f, K, c_sym(TMP));
        if(c_free_of(g, s)) {
            int e0 = cas_error;
            cx sol = cas_solve(g, TMP);
            if(cas_error) { cas_error = e0; sol = 0; }
            for(int j = 0; sol && j < c_n(sol); j++) {
                double w = cas_eval(c_arg(sol, j), NULL);
                if(fabs(w - v) < 1e-9 * (1 + fabs(v))) { val = c_arg(sol, j); break; }
            }
        }
        if(!val) val = exact_value(v);
        if(!val) continue;
        int fk = c_kind(K);
        cx base = c_fn(fk == F_SIN ? F_ASIN : fk == F_COS ? F_ACOS : F_ATAN, val);
        double bv = cas_eval(base, NULL), per = fk == F_TAN ? M_PI : 2 * M_PI;
        cx cand[2] = { base, fk == F_SIN ? c_sub(pi, base) : c_neg(base) };
        int nc = fk == F_TAN ? 1 : 2;
        for(int j = 0; j < nc; j++) {
            double cv = j ? (fk == F_SIN ? M_PI - bv : -bv) : bv;
            double n = round((vA - cv) / per);
            if(fabs(vA - cv - n * per) > 1e-8) continue;
            cx Aex = c_add(cand[j], c_mul(c_int((int64_t)n), fk == F_TAN ? pi : c_mul(c_int(2), pi)));
            cx x = c_div(c_sub(Aex, b), a);
            double xv = cas_eval(x, NULL);
            if(fabs(xv - r) < 1e-8 * (1 + fabs(r))) { log_kernel(K, val, base, fk); return x; }
        }
    }
    for(int q = 1; q <= 24; q++) {
        double k = round(r * q / unit), c = k * unit / q;
        /* close, and f really is 0 there (touching roots are only found to ~1e-8) */
        if(fabs(r - c) < 1e-6 * (1 + fabs(r)) && fabs(F(f, s, c)) < tiny)
            return radians ? c_mul(c_rat((int64_t)k, q), pi) : c_rat((int64_t)k, q);
    }
    return 0;
}

/* UX3: is f undefined at s = x? Each bottom of a fraction, tan's cos, ln's argument and each
   even root's argument is worked out at x EXACTLY (cas_simplify of the substitution), so
   sin 360 deg is 0 and not -2.4e-16; a decimal x (or a value the simplifier leaves) is tested
   with a small tolerance. k: the factor that turns the angles into radians (0: radians).
   When undefined, the Working gets the root and the reason, and true is returned. */
static int at_x(cx b, int s, cx x, cx k, double *val)
{
    cx br = k ? to_radians(b, k) : b;
    int e0 = cas_error;
    cx v = cas_simplify(cas_subst(br, s, x));
    if(cas_error) { cas_error = e0; v = 0; }
    if(v && c_is(v, 0)) { *val = 0; return 0; }
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    sv[s] = cas_eval(x, NULL);                                  /* x in the user's unit: br turns it into radians */
    double d = v ? cas_eval(v, NULL) : cas_eval(br, sv);
    if(!isfinite(d)) d = cas_eval(br, sv);
    *val = d;
    if(v && c_type(v) == C_NUM) return d < 0 ? -1 : 1;         /* exact and not 0 */
    if(!isfinite(d)) return 2;                                    /* not real (or undefined inside) */
    return fabs(d) < 1e-9 ? 0 : d < 0 ? -1 : 1;
}

static int undef_walk(cx a, int s, cx x, cx k, cx *why)
{
    if(c_free_of(a, s)) return 0;
    double d;
    if(c_type(a) == C_POW) {
        int64_t p, q;
        cx b = c_arg(a, 0);
        if(c_rational(c_arg(a, 1), &p, &q) && p < 0 && c_type(b) == C_FN && c_kind(b) == F_TAN) {
            /* 1/tan u is cot u: undefined where sin u = 0, and 0 (not undefined) where cos u = 0 */
            cx sn = c_fn(F_SIN, c_arg(b, 0));
            if(at_x(sn, s, x, k, &d) == 0) { *why = c_rel(R_EQ, sn, c_int(0)); return 1; }
            return undef_walk(c_arg(b, 0), s, x, k, why);
        }
        if(c_rational(c_arg(a, 1), &p, &q)) {
            int z = at_x(b, s, x, k, &d);
            if(p < 0 && z == 0) { *why = c_rel(R_EQ, b, c_int(0)); return 1; }
            if(q % 2 == 0 && z == -1) { *why = c_rel(R_LT, b, c_int(0)); return 3; }
        }
    }
    if(c_type(a) == C_FN && c_kind(a) == F_TAN) {
        cx c = c_fn(F_COS, c_arg(a, 0));
        if(at_x(c, s, x, k, &d) == 0) { *why = c_rel(R_EQ, c, c_int(0)); return 2; }
    }
    if(c_type(a) == C_FN && c_kind(a) == F_LN) {
        int z = at_x(c_arg(a, 0), s, x, k, &d);
        if(z == 0 || z == -1) { *why = c_rel(R_LE, c_arg(a, 0), c_int(0)); return 4; }
    }
    for(int i = 0; i < c_n(a); i++) { int r = undef_walk(c_arg(a, i), s, x, k, why); if(r) return r; }
    return 0;
}

static char const *const undef_what[] = { "", "A denominator is 0 there:", "tan is undefined there:",
    "A square root of a negative there:", "ln of 0 or a negative there:" };
static bool undefined_at(cx f, int s, cx x, cx k)
{
    cx why = 0;
    int r = undef_walk(f, s, x, k, &why);
    if(!r) return false;
    cas_work("Rejected (undefined):", c_rel(R_EQ, c_sym(s), x));
    cas_work(undef_what[r], why);
    return true;
}

bool cas_undefined_at(cx f, int s, cx x)
{
    if(c_type(f) == C_REL) f = c_sub(c_arg(f, 0), c_arg(f, 1));
    return undefined_at(f, s, x, cas_angle_unit ? c_div(c_sym(S_PI), cas_trig_half()) : 0);
}

/* UX4: the equation in one function of one angle: as it is, else after the double angle formulae
   and/or sin^2 = 1 - cos^2 (or cos^2 = 1 - sin^2). Its top (the bottoms multiplied out) in *top,
   the function in *K, the identity used in *id (NULL: none). false: not possible */
static bool no_root_of(cx a, int sym)        /* no fractional power of anything with sym in it */
{
    if(c_type(a) == C_POW && !c_free_of(c_arg(a, 0), sym)) {
        int64_t p, q;
        if(!c_rational(c_arg(a, 1), &p, &q) || q != 1) return false;
    }
    for(int i = 0; i < c_n(a); i++) if(!no_root_of(c_arg(a, i), sym)) return false;
    return true;
}
static bool single(cx f, int s, cx *K)
{
    cx ks[8];
    int nk = kernels(f, s, ks, 0, 8);
    for(int i = 0; i < nk; i++) {
        cx g = replace(f, ks[i], c_sym(TMP));
        if(c_free_of(g, s) && no_root_of(g, TMP)) { *K = ks[i]; return true; }
    }
    return false;
}
/* the top of g over one bottom, multiplied out */
static cx numer(cx g)
{
    cx t = cas_together(g);
    if(cas_error || !t) return 0;
    cx nu = t;
    if(c_type(t) == C_MUL) {
        cx v[24];
        int n = 0;
        for(int i = 0; i < c_n(t) && n < 24; i++) {
            cx a = c_arg(t, i);
            int64_t p, q;
            if(c_type(a) == C_POW && c_rational(c_arg(a, 1), &p, &q) && p < 0) continue;
            v[n++] = a;
        }
        nu = n ? c_prod(v, n) : c_int(1);
    }
    else if(c_type(t) == C_POW) {
        int64_t p, q;
        if(c_rational(c_arg(t, 1), &p, &q) && p < 0) nu = c_int(1);
    }
    return cas_expand(nu);
}

/* UX4: the equation in one function of one angle (or a product of such factors): f as typed (in the
   user's unit), after the double angle formulae and/or sin^2 = 1 - cos^2 (or cos^2 = 1 - sin^2) if it
   needs them. The top (bottoms multiplied out) in *top; one factor: tops[0], Ks[0]; factorised: *fac
   and each factor with its function. The identity used in *id (NULL: none). false: not possible */
#define MAXFAC 4
static cx id_ref;                   /* the identity line's value: "Divide by cos x" */

/* V1TRIG: sec, cosec and cot typed (cas_show_recip): the equation in one function by the identities a textbook
   uses. Each term is k sin^a cos^b tan^c of one angle u. In tan: a+b even and not above 0, k tan^(a+c) (1+tan²)^(-(a+b)/2)
   (sec²=1+tan², cosec²=1+cot², cot=1/tan: 2sec²x = 3tan x + 3, cosec²x - cot x = 3, cot x = √3). In cos: a+c even and
   not below 0, k (1-cos²)^((a+c)/2) cos^(b-c) (tan²=sec²-1, sec=1/cos: tan²x - 3sec x + 3 = 0). In sin likewise
   (cot²=cosec²-1, cosec=1/sin). *lab: the identities used */
static bool recip_rewrite(cx g, int s, cx *out, char *lab, int size)
{
    if(!cas_show_recip) return false;
    int nt = c_type(g) == C_ADD ? c_n(g) : 1;
    cx u = 0, k[12];
    int A[12], B[12], Cc[12];
    bool neg = false;
    if(nt > 12) return false;
    for(int i = 0; i < nt; i++) {
        cx t = c_type(g) == C_ADD ? c_arg(g, i) : g;
        int nf = c_type(t) == C_MUL ? c_n(t) : 1;
        A[i] = B[i] = Cc[i] = 0;
        k[i] = c_int(1);
        for(int j = 0; j < nf; j++) {
            cx x = c_type(t) == C_MUL ? c_arg(t, j) : t, base = x;
            int64_t e = 1;
            if(c_free_of(x, s)) { k[i] = c_mul(k[i], x); continue; }
            if(c_type(x) == C_POW) { base = c_arg(x, 0); if(!c_integer(c_arg(x, 1), &e) || e > 20 || e < -20) return false; }
            if(c_type(base) != C_FN || (c_kind(base) != F_SIN && c_kind(base) != F_COS && c_kind(base) != F_TAN)) return false;
            if(!u) u = c_arg(base, 0);
            else if(c_cmp(u, c_arg(base, 0))) return false;
            if(c_kind(base) == F_SIN) A[i] += (int)e; else if(c_kind(base) == F_COS) B[i] += (int)e; else Cc[i] += (int)e;
            if(c_kind(base) != F_TAN && e < 0) neg = true;
        }
    }
    if(!neg || !u) return false;
    cx T = c_fn(F_TAN, u), terms[12];
    for(int route = 0; route < 3; route++) {
        bool ok = true, i1 = false, i2 = false, i3 = false;
        for(int i = 0; i < nt && ok; i++) {
            int a = A[i], b = B[i], c = Cc[i];
            if(route == 0) {            /* tan */
                if(a + b > 0 || (a + b) % 2) { ok = false; break; }
                if(a + b < 0) { if(a < 0) i2 = true; else i1 = true; }
                if(a < 0 || a + c < 0) i3 = true;
                terms[i] = c_mul(k[i], c_mul(c_powi(T, a + c), c_powi(c_add(c_int(1), c_powi(T, 2)), -(a + b) / 2)));
            }
            else {                      /* cos (route 1) or sin (route 2) */
                cx S = c_fn(F_SIN, u), Co = c_fn(F_COS, u);
                int other = route == 1 ? a + c : b - c, mine = route == 1 ? b - c : a + c;
                if(other < 0 || other % 2) { ok = false; break; }
                bool pair = c || (route == 1 ? a > 0 && b < 0 : b > 0 && a < 0);    /* tan or cot in the term */
                if(pair && other) i1 = true;               /* tan²=sec²-1 / cot²=cosec²-1 */
                else if(other) i2 = true;                  /* sin²=1-cos² / cos²=1-sin² */
                if(mine < 0) i3 = true;                    /* sec=1/cos / cosec=1/sin */
                cx M = route == 1 ? Co : S;
                terms[i] = c_mul(k[i], c_mul(c_powi(c_sub(c_int(1), c_powi(M, 2)), other / 2), c_powi(M, mine)));
            }
        }
        if(!ok || cas_error) continue;
        int e0 = cas_error;
        cx h = cas_expand(c_sum(terms, nt));
        if(cas_error || !h) { cas_error = e0; continue; }
        {   /* times the kernel's lowest negative power: no bottoms left (2cos²x - 3cos x + 1 = 0, not cos x times it) */
            cx M = route == 0 ? T : c_fn(route == 1 ? F_COS : F_SIN, u);
            int lo = 0, n2 = c_type(h) == C_ADD ? c_n(h) : 1;
            for(int i = 0; i < n2; i++) {
                cx t = c_type(h) == C_ADD ? c_arg(h, i) : h;
                int nf = c_type(t) == C_MUL ? c_n(t) : 1;
                for(int j = 0; j < nf; j++) {
                    cx x = c_type(t) == C_MUL ? c_arg(t, j) : t;
                    int64_t e;
                    if(c_type(x) == C_POW && !c_cmp(c_arg(x, 0), M) && c_integer(c_arg(x, 1), &e) && e < lo) lo = (int)e;
                }
            }
            if(lo < 0) h = cas_expand(c_mul(h, c_powi(M, -lo)));
            if(cas_error || !h) { cas_error = e0; continue; }
        }
        *out = h;
        static char const *const nm[3][3] = {
            { "sec\xe5\xc2=1+tan\xe5\xc2", "cosec\xe5\xc2=1+cot\xe5\xc2", "cot=1/tan" },
            { "tan\xe5\xc2=sec\xe5\xc2-1", "sin\xe5\xc2=1-cos\xe5\xc2", "sec=1/cos" },
            { "cot\xe5\xc2=cosec\xe5\xc2-1", "cos\xe5\xc2=1-sin\xe5\xc2", "cosec=1/sin" } };
        bool use[3] = { i1, i2, i3 };
        int n = snprintf(lab, size, "Use");
        bool first = true;
        for(int j = 0; j < 3; j++) if(use[j] && n < size) { n += snprintf(lab + n, size - n, "%s%s", first ? " " : ", ", nm[route][j]); first = false; }
        if(first) return false;
        return true;
    }
    return false;
}

static bool has_tan(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) == F_TAN) return true;
    for(int i = 0; i < c_n(a); i++) if(has_tan(c_arg(a, i))) return true;
    return false;
}

static bool one_function(cx f, int s, cx *top, cx *fac, cx *tops, cx *Ks, int *nfac, char const **id)
{
    int err = cas_error, w = cas_work_n();
    *id = NULL;
    *fac = 0;
    *nfac = 0;
    cx g = f, K;
    id_ref = 0;
    static char rlab[60];
    {
        cx h;
        int e0 = cas_error;
        if(recip_rewrite(g, s, &h, rlab, sizeof rlab) && single(h, s, &K)) { g = h; *id = rlab; }      /* V1TRIG */
        cas_error = e0;
    }
    if(!single(g, s, &K)) {
        /* a sin u + b cos u = 0: divided by cos u, a tan u + b = 0 */
        cx ks[8];
        int nk = kernels(g, s, ks, 0, 8);
        if(nk == 2 && c_kind(ks[0]) != F_TAN && c_kind(ks[1]) != F_TAN && c_kind(ks[0]) != c_kind(ks[1]) && !c_cmp(c_arg(ks[0], 0), c_arg(ks[1], 0))) {
            cx sn = c_kind(ks[0]) == F_SIN ? ks[0] : ks[1], cs = c_kind(ks[0]) == F_SIN ? ks[1] : ks[0];
            cx a = cas_simplify(replace(replace(g, sn, c_int(1)), cs, c_int(0)));
            cx b = cas_simplify(replace(replace(g, sn, c_int(0)), cs, c_int(1)));
            if(!cas_error && c_free_of(a, s) && c_free_of(b, s) && !c_is(a, 0) && !c_is(b, 0)) {
                cx rest = cas_simplify(c_sub(g, c_add(c_mul(a, sn), c_mul(b, cs))));
                if(!cas_error && c_is(rest, 0)) {
                    g = c_add(c_mul(a, c_fn(F_TAN, c_arg(sn, 0))), b);
                    *id = "Divide by";
                    id_ref = cs;
                }
            }
            cas_error = err;
        }
    }
    bool tan_id = false;
    if(!single(g, s, &K)) {
        /* V110MATHS1: tan u with sin u or cos u (2tan x = 3cos x, tan x = 2sin x): tan u = sin u/cos u, then times cos u */
        cx ks[8];
        int nk = kernels(g, s, ks, 0, 8), t = -1;
        bool same = nk > 1;
        for(int i = 0; i < nk; i++) {
            if(c_kind(ks[i]) == F_TAN) t = i;
            if(c_cmp(c_arg(ks[i], 0), c_arg(ks[0], 0))) same = false;
        }
        if(same && t >= 0) {
            cx u = c_arg(ks[t], 0), Co = c_fn(F_COS, u), h = replace(g, ks[t], c_mul(c_fn(F_SIN, u), c_powi(Co, -1)));
            for(int i = 0; i < 2 && !tan_id && !cas_error; i++) {
                h = cas_expand(c_mul(h, Co));
                cx c[9];
                /* no tan and no cos below a line left */
                if(!cas_error && h && kernels(h, s, ks, 0, 8) <= 2 && cas_poly(replace(h, Co, c_sym(TMP)), TMP, c, 8) >= 0
                   && !has_tan(h)) { g = h; tan_id = true; *id = "Use tan=sin/cos"; }
            }
        }
        cas_error = err;
        cas_work_trim(w);
    }
    if(!single(g, s, &K) && !tan_id) {
        cx e = cas_trigexpand(g);
        cas_work_trim(w);
        if(cas_error || !e) { cas_error = err; return false; }
        if(c_cmp(e, f)) { g = cas_simplify(e); *id = "Use the double angle formulae"; }
        if(cas_error) { cas_error = err; return false; }
    }
    if(!single(g, s, &K)) {
        /* sin and cos of one angle: one of them squared away */
        cx ks[8];
        int nk = kernels(g, s, ks, 0, 8);
        for(int i = 0; i < nk; i++) {
            if(c_kind(ks[i]) != F_SIN && c_kind(ks[i]) != F_COS) continue;
            cx other = c_fn(c_kind(ks[i]) == F_SIN ? F_COS : F_SIN, c_arg(ks[i], 0));
            cx h = cas_simplify(replace(g, ks[i], c_sqrt(c_sub(c_int(1), c_powi(other, 2)))));
            if(cas_error) { cas_error = err; continue; }
            cx K2;
            if(single(h, s, &K2) && !c_cmp(K2, other)) {
                g = h;
                if(tan_id) *id = c_kind(ks[i]) == F_SIN ? "Use tan=sin/cos, then sin\xe5\xc2=1-cos\xe5\xc2" : "Use tan=sin/cos, then cos\xe5\xc2=1-sin\xe5\xc2";
                else *id = c_kind(ks[i]) == F_SIN ? (*id ? "Double angles, then sin\xe5\xc2=1-cos\xe5\xc2" : "Use sin\xe5\xc2=1-cos\xe5\xc2")
                                             : (*id ? "Double angles, then cos\xe5\xc2=1-sin\xe5\xc2" : "Use cos\xe5\xc2=1-sin\xe5\xc2");
                break;
            }
        }
    }
    cx nu = numer(g);
    if(cas_error || !nu) { cas_error = err; return false; }
    *top = nu;
    if(single(nu, s, &K)) {
        cx c[9];                                    /* the highest power with a + sign: 2cos^2 x - cos x - 1 = 0 */
        int d = cas_poly(replace(nu, K, c_sym(TMP)), TMP, c, 8);
        if(!cas_error && d > 0 && cas_eval(c[d], NULL) < 0) { cx m = cas_expand(c_neg(nu)); if(!cas_error && m) nu = m; }
        cas_error = err;
        *top = nu;
        tops[0] = nu; Ks[0] = K; *nfac = 1;
        return true;
    }
    /* a product of factors, each in one function: cos x(2sin x - 1) = 0 (a function in every term
       taken out, else the factor engine) */
    cx fa = 0;
    if(c_type(nu) == C_ADD) {
        cx ks[8];
        int nk = kernels(nu, s, ks, 0, 8);
        for(int i = 0; i < nk && !fa; i++) {
            bool all = true;
            for(int j = 0; j < c_n(nu) && all; j++) {
                cx t = c_arg(nu, j);
                bool in = !c_cmp(t, ks[i]);
                if(c_type(t) == C_POW && !c_cmp(c_arg(t, 0), ks[i])) in = true;
                for(int m = 0; c_type(t) == C_MUL && m < c_n(t); m++) {
                    cx u = c_arg(t, m);
                    if(!c_cmp(u, ks[i]) || (c_type(u) == C_POW && !c_cmp(c_arg(u, 0), ks[i]))) in = true;
                }
                all = in;
            }
            if(!all) continue;
            cx rest = cas_expand(cas_simplify(c_div(nu, ks[i])));
            if(cas_error || !rest) { cas_error = err; continue; }
            fa = c_raw(C_MUL, (cx[]){ ks[i], rest }, 2);
        }
    }
    if(!fa) fa = cas_factor(nu);
    cas_work_trim(w);
    if(cas_error || !fa || c_type(fa) != C_MUL) { cas_error = err; return false; }
    for(int i = 0; i < c_n(fa); i++) {
        cx a = c_arg(fa, i);
        if(c_free_of(a, s)) continue;
        int64_t p, q;
        if(c_type(a) == C_POW && c_rational(c_arg(a, 1), &p, &q) && q == 1 && p > 0) a = c_arg(a, 0);
        if(*nfac == MAXFAC || !single(a, s, &K)) { cas_error = err; *nfac = 0; return false; }
        tops[*nfac] = a;
        Ks[(*nfac)++] = K;
    }
    if(*nfac < 2) { cas_error = err; *nfac = 0; return false; }
    *fac = fa;
    return true;
}

/* UX4: "x = a, b, c" (values as refs); more than a line holds: "and d, e" on the next */
static void work_values(char const *label, cx lhs, cx const *v, int n)
{
    char t[100];
    cx ref[CAS_WORK_REFS];
    for(int i = 0; i < n || !i; ) {
        int k = 0, nr = 0, i0 = i;
        if(!i) { ref[nr++] = lhs; k += snprintf(t, sizeof t, "\x06" "0 = "); }
        else k += snprintf(t, sizeof t, "and ");
        for(; i < n && nr < CAS_WORK_REFS && k < (int)sizeof t - 8; i++) {
            if(i > i0) k += snprintf(t + k, sizeof t - k, ", ");
            t[k++] = 6; t[k++] = (char)('0' + nr); t[k] = 0;
            ref[nr++] = v[i];
        }
        cas_work_text(i0 ? "" : label, t, ref, nr);
        if(!n) break;
    }
}
/* V110MATHS1: fn(a s + b) = v as it is written out: the range of a s + b, its values there, then what is done to
   each to get s ("Subtract 30, then \xb9 2"). x: the values of s in order; keep: those that are roots (the rest are
   rejected on the next line). Just s in the bracket: the values alone */
static void angle_steps(cx A, int s, cx a, cx b, cx lo, cx hi, cx const *x, int n, cx const *keep, int nkeep)
{
    int e0 = cas_error;
    bool one = c_is(a, 1), zero = c_is(b, 0);
    int64_t p = 0, q = 1;
    cx u[2 * MAXR];
    if((one && zero) || !n) goto plain;
    cx L = cas_simplify(c_add(c_mul(a, lo), b)), H = cas_simplify(c_add(c_mul(a, hi), b));
    for(int i = 0; i < n; i++) u[i] = cas_simplify(c_add(c_mul(a, x[i]), b));
    if(cas_error || !L || !H) goto plain;
    if(cas_eval(L, NULL) > cas_eval(H, NULL)) { cx t = L; L = H; H = t; }
    cas_work("New range:", c_rel(R_LE, c_rel(R_LE, L, A), H));
    work_values("In the new range:", A, u, n);
    if(!nkeep) return;
    char t[72];
    cx ref[2];
    int k = 0, nr = 0;
    if(!zero) {
        bool neg = cas_eval(b, NULL) < 0;
        k += snprintf(t, sizeof t, neg ? "Add \x06" "0" : "Subtract \x06" "0");
        ref[nr++] = neg ? c_neg(b) : b;
        if(!one) k += snprintf(t + k, sizeof t - k, ", then ");
    }
    if(!one) {
        bool times = c_rational(a, &p, &q) && p == 1 && q > 1;      /* x/2: times 2 */
        k += snprintf(t + k, sizeof t - k, times ? "\xa9 \x06%d" : "\xb9 \x06%d", nr);
        ref[nr++] = times ? c_int(q) : a;
    }
    cas_work_text("", t, ref, nr);
    work_values("", c_sym(s), keep, nkeep);
    return;
plain:
    cas_error = e0;
    if(nkeep) work_values("In the range:", c_sym(s), keep, nkeep);
}
/* a sin, cos or tan of something else than x alone (sin 2x) in e: a question about its roots, not its ratios */
static bool other_angle(cx e, int s)
{
    if(c_type(e) == C_FN && c_kind(e) <= F_TAN && c_type(c_arg(e, 0)) != C_SYM && !c_free_of(e, s)) return true;
    if(c_type(e) == C_NUM || c_type(e) == C_FLT || c_type(e) == C_SYM) return false;
    for(int i = 0; i < c_n(e); i++) if(other_angle(c_arg(e, i), s)) return true;
    return false;
}
/* V110MATHS1: "given that x is obtuse, find the exact value of tan x" (AQA 7357/1 Jun19 Q12b): each root of
   sin, cos or tan A = v (v exact, the angle not a special one): acute, obtuse or reflex, and its other two
   ratios, exact, their signs the quadrant's. H: half a turn */
static void other_ratios(int fk, cx A, cx v, cx const *x, int n, double H)
{
    int e0 = cas_error;
    if(c_has_float(v) || c_type(v) == C_ADD) return;      /* (\x86 10-1)/3: its other ratios are roots inside roots */
    cx one = c_int(1), v2 = cas_simplify(c_powi(v, 2));
    cx q = cas_simplify(fk == F_TAN ? c_add(one, v2) : c_sub(one, v2));
    if(cas_error || !(cas_eval(q, NULL) > 1e-9)) { cas_error = e0; return; }
    if(fk == F_TAN) cas_work_text("", "sec\xe5\xc2(\x06" "0) = 1 + tan\xe5\xc2(\x06" "0) = \x06" "1", (cx[]){ A, q }, 2);
    else cas_work_text("", fk == F_SIN ? "cos\xe5\xc2(\x06" "0) = 1 - sin\xe5\xc2(\x06" "0) = \x06" "1" : "sin\xe5\xc2(\x06" "0) = 1 - cos\xe5\xc2(\x06" "0) = \x06" "1", (cx[]){ A, q }, 2);
    cx r = cas_simplify(c_sqrt(q));
    for(int i = 0; i < n && !cas_error; i++) {
        double d = cas_eval(x[i], NULL) * 180 / H, rad = d * M_PI / 180;
        if(!(d > 0 && d < 360)) continue;
        cx si, co, ta;
        if(fk == F_SIN) { si = v; co = cos(rad) < 0 ? c_neg(r) : r; ta = c_div(si, co); }
        else if(fk == F_COS) { co = v; si = sin(rad) < 0 ? c_neg(r) : r; ta = c_div(si, co); }
        else { ta = v; co = c_div(one, r); if(cos(rad) < 0) co = c_neg(co); si = c_mul(ta, co); }
        cx a = cas_simplify(fk == F_SIN ? co : si), b = cas_simplify(fk == F_TAN ? co : ta);
        if(cas_error) break;
        char t[90];
        snprintf(t, sizeof t, H > 4 ? "\x06" "1 = \x06" "0\x9c, %s: %s(\x06" "1) = \x06" "2, %s(\x06" "1) = \x06" "3" : "\x06" "1 = \x06" "0, %s: %s(\x06" "1) = \x06" "2, %s(\x06" "1) = \x06" "3", d < 90 ? "acute" : d < 180 ? "obtuse" : "reflex",
                 fk == F_SIN ? "cos" : "sin", fk == F_TAN ? "cos" : "tan");
        cas_work_text("", t, (cx[]){ c_flt(round(cas_eval(x[i], NULL) * (100 * HALF_UP)) / 100), A, a, b }, 4);
        /* V110MATHS2: "find the exact value of cot" (AQA 7357/2 Jun23 Q8c) */
        cx ct = fk == F_TAN || c_is(si, 0) ? 0 : cas_simplify(c_div(co, si));
        if(ct && !cas_error) cas_work_text("", "cot(\x06" "0) = cos(\x06" "0)\xb9sin(\x06" "0) = \x06" "1", (cx[]){ A, ct }, 2);
    }
    cas_error = e0;
}


/* UX4: why f has no value at x (0: it has one); *why the part that fails */
static int why_undefined(cx f, int s, cx x, cx k, cx *why)
{
    int e0 = cas_error;
    int r = undef_walk(f, s, x, k, why);
    cas_error = e0;
    return r;
}

/* NOV0FIX1: the first sin, cos or tan of something with s in it that is not linear in s (sin x²), else 0:
   its roots are not one family a turn apart, so the scan below could miss or cut them */
cx cas_trig_nonlinear(cx a, int s)
{
    cx p, q;
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN)
       && !c_free_of(c_arg(a, 0), s) && !linear(c_arg(a, 0), s, &p, &q)) return a;
    for(int i = 0; i < c_n(a); i++) { cx r = cas_trig_nonlinear(c_arg(a, i), s); if(r) return r; }
    return 0;
}

/* NOV0FIX1: a relation inside something (sin(x=1)): not an equation */
bool cas_inner_rel(cx a, bool top)
{
    if(!top && c_type(a) == C_REL) return true;
    for(int i = 0; i < c_n(a); i++) if(cas_inner_rel(c_arg(a, i), false)) return true;
    return false;
}

/* V101WORK: how long a value is written (to keep the shorter form) */
static int tlen_v101(cx a)
{
    char b[160];                       /* (on the stack: the giac build has little static RAM) */
    b[0] = 0;
    cas_text(a, b, sizeof b);
    int n = (int)strlen(b);
    return n >= (int)sizeof b - 2 ? 9999 : n;
}

/* EDXFIX5: one function of two angles, times the same thing on both sides: cos x cot x = cos x cot(3x-50),
   cos 3x = sin x (cos(90-x)). The common part is 0, or the angles are equal but for the turns: every root exactly.
   0: not that kind, or not the nr roots the search found */
static cx trig_of(int k, cx u)          /* sin cos tan, then cosec sec cot */
{
    cx f = c_fn(k % 3 == 0 ? F_SIN : k % 3 == 1 ? F_COS : F_TAN, u);
    return k < 3 ? f : c_powi(f, -1);
}
static bool fits(cx e, cx h, int s, cx k0)      /* the same at seven values of the letter */
{
    int n = 0;
    cx rad = k0 ? k0 : c_int(1);
    e = to_radians(e, rad); h = to_radians(h, rad);
    for(int i = 0; i < 7; i++) {
        double x = (0.137 + 0.713 * i) * (k0 ? 57.3 : 1), a = F(e, s, x), b = F(h, s, x);
        if(!isfinite(a) || !isfinite(b)) continue;
        if(!(fabs(a - b) < 1e-9 * (1 + fabs(a)))) return false;
        n++;
    }
    return n > 3;
}
static int put_in(cx *v, int n, cx x, double eps)       /* in order, once each */
{
    double d = cas_eval(x, NULL);
    int i = n;
    for(int j = 0; j < n; j++) if(fabs(cas_eval(v[j], NULL) - d) < eps) return n;
    if(n == MAXR) return n;
    for(; i && cas_eval(v[i - 1], NULL) > d; i--) v[i] = v[i - 1];
    v[i] = x;
    return n + 1;
}
static cx same_fn(cx eq, int s, cx lo, cx hi, cx k0, double const *roots, int nr, double tiny)
{
    static char const *const name[] = { "sin", "cos", "tan", "cosec", "sec", "cot" };
    cx ks[8], ang[2], a[2], b0, out[MAXR], v[MAXR], why;
    int in[2] = { 0 }, na = 0, ib = -1, w = cas_work_n(), no = 0, nv = 0, k = 0, turn = 0;
    char t[80];
    if(c_type(eq) != C_REL || !nr) return 0;
    for(int i = 0; i < 2; i++) {                /* f - g = 0 is f = g */
        cx z = c_arg(eq, i);
        if(c_is(c_arg(eq, !i), 0) && c_type(z) == C_ADD && c_n(z) == 2) { eq = c_rel(R_EQ, c_arg(z, 0), c_neg(c_arg(z, 1))); break; }
    }
    for(int i = 0; i < 2; i++) for(int j = 0, n = kernels(c_arg(eq, i), s, ks, 0, 8), l; j < n; j++) {
        cx u = c_arg(ks[j], 0);
        for(l = 0; l < na && c_cmp(ang[l], u); l++) ;
        if(l == 2 || !linear(u, s, &a[l], &b0)) return 0;
        if(l == na) ang[na++] = u;
        in[l] |= 1 << i;
    }
    /* B: an angle of one side only, the one with more x; the other side has only A */
    for(int i = 0; na == 2 && i < 2; i++) if(in[i] < 3 && (in[0] | in[1]) == 3 && (ib < 0 || fabs(cas_eval(a[i], NULL)) > fabs(cas_eval(a[ib], NULL)))) ib = i;
    if(ib < 0) return 0;
    cx A = ang[!ib], B = ang[ib], Af = 0, R = c_arg(eq, in[ib] - 1), O = c_arg(eq, 2 - in[ib]), g = c_int(1), T = g;
    bool mul = c_type(R) == C_MUL;
    for(int i = 0; i < (mul ? c_n(R) : 1); i++) {       /* its side is g T(B) */
        cx u = mul ? c_arg(R, i) : R;
        int n = kernels(u, s, ks, 0, 8), j = 0;
        while(j < n && c_cmp(c_arg(ks[j], 0), B)) j++;
        if(j < n) T = c_mul(T, u); else g = c_mul(g, u);
    }
    cx q = c_div(O, g), quarter = c_div(half_, c_int(2));
    while(k < 6 && !fits(T, trig_of(k, B), s, k0)) k++;
    for(; k < 6 && turn < 8; turn++) {
        Af = c_add(turn & 1 ? c_neg(A) : A, c_mul(c_int(turn >> 1), quarter));
        if(fits(q, trig_of(k, Af), s, k0)) break;
    }
    if(k == 6 || turn == 8 || cas_error) return 0;
    bool one = c_free_of(g, s);
    cx ref[3] = { g, B, Af }, per = c_mul(c_int(k % 3 == 2 ? 2 : 4), quarter), gr = to_radians(g, k0 ? k0 : c_int(1));
    if(c_cmp(O, c_mul(g, trig_of(k, Af))) || c_cmp(T, trig_of(k, B))) {
        snprintf(t, sizeof t, one ? "%s(\x06" "1) = %s(\x06" "2)" : "(\x06" "0)%s(\x06" "1) = (\x06" "0)%s(\x06" "2)", name[k], name[k]);
        cas_work_text("By the identities:", t, ref, 3);
    }
    if(!one) {                              /* the common part's own roots */
        snprintf(t, sizeof t, "\x06" "0 = 0 or %s(\x06" "1) = %s(\x06" "2)", name[k], name[k]);
        cas_work_text("So", t, ref, 3);
        cx gs[8];
        int ng = kernels(gr, s, gs, 0, 8);
        for(int i = 0; i < nr; i++) {
            if(fabs(F(gr, s, roots[i])) > 1e-7) continue;
            cx x = exact_root(gr, s, roots[i], gs, ng, !k0, tiny);
            v[nv++] = x && !(k0 && c_type(x) != C_NUM) ? x : c_flt(roots[i]);
        }
        cas_work_text("", nv ? "\x06" "0 = 0:" : "\x06" "0 = 0: none in the range", ref, 1);
        if(nv) work_values("", c_sym(s), v, nv);
        for(int i = 0; i < nv; i++) no = put_in(out, no, v[i], tiny);
    }
    double l = cas_eval(lo, NULL), h = cas_eval(hi, NULL), p = cas_eval(per, NULL), eps = 1e-7 * cas_eval(half_, NULL);
    for(int j = 0; j < (k % 3 == 2 ? 1 : 2); j++) {     /* B = Af + n per; the other angle with the same sin or cos */
        cx c1, c0;
        ref[0] = B; ref[1] = !j ? Af : k % 3 ? c_neg(Af) : c_sub(half_, Af); ref[2] = per;
        if(!linear(c_sub(B, ref[1]), s, &c1, &c0)) continue;
        double ca = cas_eval(c1, NULL), cb = cas_eval(c0, NULL), y0 = (ca * l + cb) / p, y1 = (ca * h + cb) / p;
        nv = 0;
        for(int m = (int)ceil(fmin(y0, y1) - 1e-9); m <= floor(fmax(y0, y1) + 1e-9); m++) {
            cx x = cas_simplify(c_div(c_sub(c_mul(c_int(m), per), c0), c1));
            if(cas_error) return 0;
            if(!undef_walk(eq, s, x, k0, &why)) nv = put_in(v, nv, x, eps);
        }
        cas_work_text("", k0 ? "\x06" "0 = \x06" "1 + \x06" "2n (n whole)" : "\x06" "0 = \x06" "1 + n\xa9\x06" "2 (n whole)", ref, 3);
        if(nv) work_values("", c_sym(s), v, nv); else cas_work("None in the range", 0);
        for(int i = 0; i < nv; i++) no = put_in(out, no, v[i], eps);
    }
    /* the same as the search's, no more and no fewer */
    int hit = 0;
    for(int i = 0; i < nr; i++) {
        int j = 0;
        while(j < no && fabs(cas_eval(out[j], NULL) - roots[i]) > 10 * eps) j++;
        if(j < no) hit++; else if(!undef_walk(eq, s, c_flt(roots[i]), k0, &why)) hit = -99;
    }
    if(!no || hit != no || cas_error) { cas_error = 0; cas_work_trim(w); return 0; }
    return c_list(out, no);
}

/* CRITCALCFIX: s outside every sin, cos and tan (sin x = x/2): no value of sin x is behind the roots, so none is said */
static bool outside_trig(cx a, int s)
{
    if(c_type(a) == C_SYM) return c_kind(a) == s;
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN)) return false;
    for(int i = 0; i < c_n(a); i++) if(outside_trig(c_arg(a, i), s)) return true;
    return false;
}
static bool mixed_trig(cx f, int s)
{
    if(c_type(f) != C_MUL) return cas_has_trig(f, s) && outside_trig(f, s);
    for(int i = 0; i < c_n(f); i++) if(cas_has_trig(c_arg(f, i), s) && outside_trig(c_arg(f, i), s)) return true;
    return false;       /* (x sin x = 0: each factor has a method) */
}
/* CRITCALCFIX: f = a sin u + b cos u + c = 0 by the R form: its lines, then sin(u+alpha) = -c/R in *K and *val */
static cx rf_R, rf_in;
static bool r_method(cx f, int s, cx half, cx *K, cx *val)
{
    cx ks[8], c1[2], c2[2];
    if(kernels(f, s, ks, 0, 8) != 2 || c_cmp(c_arg(ks[0], 0), c_arg(ks[1], 0)) || c_kind(ks[0]) == F_TAN || c_kind(ks[1]) == F_TAN) return false;
    int e0 = cas_error, nw = cas_work_n();
    cx u = c_arg(ks[0], 0), sn = c_fn(F_SIN, u), cs = c_fn(F_COS, u);
    cx g = cas_expand(replace(replace(f, sn, c_sym(TMP)), cs, c_sym(S_K2)));
    if(cas_error || !c_free_of(g, s) || cas_poly(g, TMP, c1, 1) != 1 || cas_poly(c1[0], S_K2, c2, 1) != 1 || !c_free_of(c1[1], S_K2)) { cas_error = e0; return false; }
    double a = cas_eval(c1[1], NULL), b = cas_eval(c2[1], NULL), k = cas_eval(c2[0], NULL);
    if(!isfinite(a) || !isfinite(b) || !isfinite(k) || k == 0) return false;        /* (k = 0: tan u) */
    cx A = c1[1], B = c2[1], V = c_neg(c2[0]);
    if(a < 0 && b < 0) { A = c_neg(A); B = c_neg(B); V = c_neg(V); }
    cx F0 = c_add(c_mul(A, sn), c_mul(B, cs));
    if(!cas_rform(F0, s, 0, half) || cas_error) { cas_error = e0; cas_work_trim(nw); return false; }
    while(cas_work_n() > nw && (!strncmp(cas_work_label(cas_work_n() - 1), "Max R", 5) || !strncmp(cas_work_label(cas_work_n() - 1), "Min -R", 6))) cas_work_trim(cas_work_n() - 1);
    *K = c_fn(cas_rform_used <= 2 ? F_SIN : F_COS, rf_in);
    *val = cas_simplify(c_div(V, rf_R));
    if(cas_error) { cas_error = e0; cas_work_trim(nw); return false; }
    cas_work_text("So", "\x06" "0\x06" "1 = \x06" "2", (cx[]){ rf_R, *K, V }, 3);
    return true;
}

cx cas_trigsolve(cx eq, int s, cx lo, cx hi, cx half)
{
    cx f = eq;
    if(c_type(eq) == C_REL) {
        if(c_kind(eq) != R_EQ) return 0;
        f = c_sub(c_arg(eq, 0), c_arg(eq, 1));
    }
    bool radians = c_type(half) == C_SYM;
    half_ = half;
    nlogged = 0;
    cx f0 = f, k0 = radians ? 0 : c_div(c_sym(S_PI), half);      /* UX3: the equation as typed, for the root check */
    if(!radians) f = to_radians(f, c_div(c_sym(S_PI), half));   /* sin(A) in degrees = sin(A pi/180) */
    double a = cas_eval(lo, NULL), b = cas_eval(hi, NULL);
    if(!isfinite(a) || !isfinite(b) || b < a) { cas_error = CAS_MATH; return 0; }
    double roots[MAXR];
    int nr = 0;
    double h = (b - a) / STEPS, px = a, pv = F(f, s, a);
    /* PERF2: the scan below visits the same points as the scale loop: their values are kept
       (the same numbers, so the same roots; computed again if there is no room) */
    double *seen = malloc((STEPS + 1) * sizeof *seen);
    #define ADD(x) do { double x_ = (x); bool d_ = false; for(int i_ = 0; i_ < nr; i_++) if(fabs(roots[i_] - x_) < h) d_ = true; \
                        if(!d_ && nr < MAXR) roots[nr++] = x_; } while(0)
    double scale_f = 0;
    for(int i = 0; i <= STEPS && (i & 15 || !cas_stopped()); i++) { double v = F(f, s, a + i * h); if(seen) seen[i] = v; if(isfinite(v)) scale_f += fmin(fabs(v), 100); }
    scale_f /= STEPS + 1;                          /* typical size (asymptotes capped) */
    double tiny = 1e-9 * (1 + scale_f);
    if(isfinite(pv) && fabs(pv) < tiny) ADD(a);
    double ppv = NAN;
    for(int i = 1; i <= STEPS && (i & 15 || !cas_stopped()); i++) {
        double x = (i == STEPS) ? b : a + i * h, v = seen && i < STEPS ? seen[i] : F(f, s, x);
        if(isfinite(v) && isfinite(pv) && ((pv < 0 && v > 0) || (pv > 0 && v < 0))) {
            double l = px, r = x, lv = pv;
            for(int k = 0; k < 80; k++) {
                double m = 0.5 * (l + r), mv = F(f, s, m);
                if(!isfinite(mv)) break;
                if((lv < 0) == (mv < 0)) { l = m; lv = mv; } else r = m;
            }
            double m = 0.5 * (l + r);
            if(fabs(F(f, s, m)) < 1e-6 * (1 + scale_f)) ADD(m);      /* not an asymptote */
        }
        if(isfinite(v) && fabs(v) < tiny && (v == 0 || (fabs(v) <= fabs(pv) && fabs(v) <= fabs(F(f, s, x + h))))) ADD(x);   /* WA1: the smallest of a run (sin x = x near 0) */
        /* a touching root: |f| has a small local minimum at the previous point */
        if(isfinite(ppv) && isfinite(pv) && isfinite(v) && fabs(pv) <= fabs(ppv) && fabs(pv) <= fabs(v)
           && fabs(pv) < 1e-2 * (1 + scale_f) && (pv < 0) == (v < 0) && (pv < 0) == (ppv < 0)) {
            double l = px - h, r = x;
            for(int k = 0; k < 100; k++) {
                double m1 = l + (r - l) * 0.381966, m2 = l + (r - l) * 0.618034;
                if(fabs(F(f, s, m1)) < fabs(F(f, s, m2))) r = m2; else l = m1;
            }
            double m = 0.5 * (l + r);
            if(fabs(F(f, s, m)) < 1e-10 * (1 + scale_f)) ADD(m);
        }
        ppv = pv; px = x; pv = v;
    }
    free(seen);
    if(cas_stopped()) { cas_error = CAS_MEMORY; return 0; }     /* V200STOP */
    /* sort */
    for(int i = 1; i < nr; i++) { double t = roots[i]; int j = i; while(j > 0 && roots[j - 1] > t) { roots[j] = roots[j - 1]; j--; } roots[j] = t; }
    cx ks[8];
    int nk = kernels(f, s, ks, 0, 8);
    {
        cas_work("Every root in", c_rel(R_LE, c_rel(R_LE, lo, c_sym(s)), hi));
    }
    bool const mixed = mixed_trig(f0, s);
    if(!mixed && c_type(f0) == C_MUL && outside_trig(f0, s)) {      /* x sin x = 0 */
        cas_work("A product is 0 when one of its factors is 0", 0);
        for(int i = 0; i < c_n(f0); i++) {
            cx t = c_arg(f0, i), v[8];
            int nv = 0;
            if(c_free_of(t, s) || cas_has_trig(t, s)) continue;
            for(int j = 0; j < nr && nv < 8; j++) if(fabs(F(t, s, roots[j])) < 1e-7) { cx x = exact_value(roots[j]); v[nv++] = x ? x : c_flt(roots[j]); }
            cas_work_text("", nv ? "\x06" "0 = 0:" : "\x06" "0 = 0: none in the range", &t, 1);
            if(nv) work_values("", c_sym(s), v, nv);
        }
    }
    /* UX4: the method as written: the identity, the equation in one function (or factorised), its roots */
    cx top = 0, fac = 0, tops[MAXFAC], Ks[MAXFAC], fx = f;
    int nfac = 0, np = 0;
    char const *id = NULL;
    cx pk[8], pval[8];                                /* each function and a value it takes */
    /* EDXFIX5: two angles, one with something added (3x-50): the double angles make a hopeless polynomial of it */
    cx two, a0, b0;
    cas_mark_t mark = cas_mark();
    {
        bool offs = false;
        for(int i = 0; i < nk; i++) if(linear(c_arg(ks[i], 0), s, &a0, &b0) && !c_is(b0, 0)) offs = true;
        if(offs && (two = same_fn(eq, s, lo, hi, k0, roots, nr, tiny))) return two;
        cas_error = 0;
    }
    int w9 = cas_work_n();
    bool how = !mixed && one_function(f0, s, &top, &fac, tops, Ks, &nfac, &id);
    if(!how) {                                      /* (what it built goes: "The expression is too large to work on") */
        cas_error = 0;
        cas_work_trim(w9);
        cas_keep(mark, NULL, 0);
        if(!mixed && (two = same_fn(eq, s, lo, hi, k0, roots, nr, tiny))) return two;
        cas_error = 0;
        cas_work_trim(w9);
        if(!mixed && r_method(f0, s, half, &pk[0], &pval[0])) np = 1;
    }
    if(how) {
        if(id && id_ref) cas_work_text(id, "\x06" "0", &id_ref, 1);
        else if(id) cas_work(id, 0);
        if(fac) cas_work("Factorise:", c_rel(R_EQ, fac, c_int(0)));
        else cas_work("In one function:", c_rel(R_EQ, top, c_int(0)));
        for(int j = 0; j < nfac; j++) {
            int err = cas_error;
            cx rs = cas_solve(replace(tops[j], Ks[j], c_sym(TMP)), TMP);
            if(cas_error || !rs || c_type(rs) != C_LIST) { cas_error = err; continue; }
            for(int i = 0; i < c_n(rs) && np < 6; i++) {
                cx v = c_arg(rs, i);
                {   /* V101WORK: a surd under a sum rationalised: cos x = 1/(2+\x86 2)+\x86 2/(2+\x86 2) is \x86 2/2 (so x = \xe6\x4f/4) */
                    int e1 = cas_error, nw1 = cas_work_n();
                    cx w = c_has_float(v) ? 0 : cas_simplify_more(v);
                    cas_work_trim(nw1);
                    if(w && !cas_error && fabs(cas_eval(w, NULL) - cas_eval(v, NULL)) < 1e-12 && tlen_v101(w) < tlen_v101(v)) v = w;
                    cas_error = e1;
                }
                pk[np] = Ks[j]; pval[np++] = v;
            }
        }
        if(np) {                                    /* "So cos x = -1/4 or cos x = 1" */
            char t[100];
            cx ref[CAS_WORK_REFS];
            int k = 0;
            for(int i = 0; i < np; i++) {
                if(i) k += snprintf(t + k, sizeof t - k, " or ");
                t[k++] = 6; t[k++] = (char)('0' + 2 * i); t[k++] = ' '; t[k++] = '='; t[k++] = ' ';
                t[k++] = 6; t[k++] = (char)('0' + 2 * i + 1); t[k] = 0;
                ref[2 * i] = pk[i]; ref[2 * i + 1] = pval[i];
            }
            cas_work_text("So", t, ref, 2 * np);
        }
        /* its functions first, so the roots are written in them (cos\xe5\xca(-1/4), not \xe6\x4f-sin\xe5\xca(\x86(15)/4)) */
        cx k2[8];
        int n2 = 0;
        for(int j = 0; j < nfac && n2 < 8; j++) {
            cx K = radians ? Ks[j] : to_radians(Ks[j], k0);
            bool dup = false;
            for(int i = 0; i < n2; i++) if(!c_cmp(k2[i], K)) dup = true;
            if(!dup) k2[n2++] = K;
        }
        for(int i = 0; i < nk && n2 < 8; i++) {
            bool dup = false;
            for(int j = 0; j < n2; j++) if(!c_cmp(k2[j], ks[i])) dup = true;
            if(!dup) k2[n2++] = ks[i];
        }
        memcpy(ks, k2, sizeof k2[0] * n2);
        nk = n2;
        if(nfac == 1) fx = radians ? top : to_radians(top, k0);
    }
    cx out[MAXR], rej[MAXR];
    int no = 0, nrej = 0, from[MAXR];
    int w0 = cas_work_n();
    for(int i = 0; i < nr; i++) {
        hit_k = -1;
        cx x = exact_root(fx, s, roots[i], ks, nk, radians, tiny);
        if(!x && fx != f) { hit_k = -1; x = exact_root(f, s, roots[i], ks, nk, radians, tiny); }
        if(x && !radians && c_type(x) != C_NUM) x = 0;     /* degrees: exact only when rational */
        cx r = x ? x : c_flt(roots[i]);
        if(undefined_at(f0, s, r, k0)) { cas_work_trim(w0); rej[nrej++] = r; continue; }   /* UX3: sin 360 = 0 exactly: cosec undefined */
        from[no] = hit_k;
        out[no++] = r;
    }
    bool deg = !radians;
    char const *others[3][2] = {
        { "The others: 180\x9c minus it; add or take away 360\x9c", "The others: \xe6\x4f minus it; add or take away 2\xe6\x4f" },
        { "The others: 360\x9c minus it; add or take away 360\x9c", "The others: 2\xe6\x4f minus it; add or take away 2\xe6\x4f" },
        { "The others: add or take away 180\x9c", "The others: add or take away \xe6\x4f" } };
    if(np) {
        /* UX4: each value: its principal value, the rule for the others, the ones in the range, the ones rejected */
        double H = cas_eval(half, NULL), lv = cas_eval(lo, NULL), hv = cas_eval(hi, NULL);
        if(radians) H = M_PI;
        for(int i = 0; i < np; i++) {
            int fk = c_kind(pk[i]), row = fk == F_SIN ? 0 : fk == F_COS ? 1 : 2;
            double v = cas_eval(pval[i], NULL);
            cx A = c_arg(pk[i], 0), a, b;
            if(!isfinite(v)) continue;
            if(fk != F_TAN && fabs(v) > 1 + 1e-12) {
                cas_work_text("", fk == F_SIN ? "\x06" "0 = \x06" "1: no solution (sin is between -1 and 1)"
                                              : "\x06" "0 = \x06" "1: no solution (cos is between -1 and 1)", (cx[]){ pk[i], pval[i] }, 2);
                continue;
            }
            if(!linear(A, s, &a, &b)) continue;
            int err = cas_error;
            cx base = c_fn(fk == F_SIN ? F_ASIN : fk == F_COS ? F_ACOS : F_ATAN, pval[i]);
            cx bu = radians ? cas_simplify(base) : in_unit(base);
            if(cas_error) { cas_error = err; continue; }
            cas_work_text("", deg ? "\x06" "0 = \x06" "1: principal value \x06" "2 = \x06" "3\x9c"
                                  : "\x06" "0 = \x06" "1: principal value \x06" "2 = \x06" "3", (cx[]){ pk[i], pval[i], A, bu }, 4);
            cas_work(others[row][radians], 0);
            /* every value of the angle in the range, from the principal one */
            double bv = cas_eval(base, NULL) * H / M_PI, per = (fk == F_TAN ? 1 : 2) * H;
            double av = cas_eval(a, NULL), b0 = cas_eval(b, NULL);
            if(!isfinite(bv) || !isfinite(av) || av == 0) continue;
            double A1 = av * lv + b0, A2 = av * hv + b0;
            if(A1 > A2) { double t = A1; A1 = A2; A2 = t; }
            if((A2 - A1) / per > 4 * MAXR) continue;    /* V200CRASH: 0 to 99999999999 went through every turn: a freeze */
            double c2[2] = { bv, fk == F_SIN ? H - bv : -bv };
            cx inr[MAXR], rj[MAXR], why = 0;
            int ni = 0, nj = 0, wr = 0;
            for(int c = 0; c < (fk == F_TAN ? 1 : 2); c++)
                for(double n = ceil((A1 - c2[c]) / per - 1e-9); n <= floor((A2 - c2[c]) / per + 1e-9) && ni + nj < MAXR - 1; n++) {
                    double x = (c2[c] + n * per - b0) / av;
                    cx m = 0;
                    int mo = -1;
                    for(int o = 0; o < no && !m; o++) if(fabs(cas_eval(out[o], NULL) - x) < 1e-6 * (1 + fabs(x))) m = out[o], mo = o;
                    if(m && c_type(m) == C_FLT) out[mo] = m = c_flt(x);        /* CRITCALCFIX: a touching root is only found to 8 figures */
                    if(m && !c_has_float(m) && c_type(m) != C_NUM) {
                        /* V101WORK: from the principal value exactly, when that is shorter (\xe6\x4f/4, not acos(1/(2+\x86 2)+..)) */
                        int e1 = cas_error;
                        cx Hc = radians ? c_sym(S_PI) : half, perc = c_mul(c_int(fk == F_TAN ? 1 : 2), Hc);
                        cx cc = c == 0 ? bu : fk == F_SIN ? c_sub(Hc, bu) : c_neg(bu);
                        cx xe = cas_simplify(c_div(c_sub(c_add(cc, c_mul(c_int((int64_t)n), perc)), b), a));
                        if(xe && !cas_error && (radians || c_type(xe) == C_NUM) && fabs(cas_eval(xe, NULL) - x) < 1e-9 * (1 + fabs(x))
                           && tlen_v101(xe) < tlen_v101(m)) out[mo] = m = xe;
                        cas_error = e1;
                    }
                    if(m) {
                        bool dup = false;
                        for(int j = 0; j < ni; j++) if(inr[j] == m) dup = true;
                        if(!dup) inr[ni++] = m;
                        continue;
                    }
                    cx xc = 0;                          /* not a root: the value exactly, and why */
                    for(int q = 1; q <= 24 && !xc; q++) {
                        double kq = round(x * q / (radians ? M_PI : 1));
                        if(fabs(x * q / (radians ? M_PI : 1) - kq) < 1e-9 * q) xc = radians ? c_mul(c_rat((int64_t)kq, q), c_sym(S_PI)) : c_rat((int64_t)kq, q);
                    }
                    if(!xc) xc = c_flt(x);
                    cx w = 0;
                    int r = why_undefined(f0, s, xc, k0, &w);
                    if(!r) continue;
                    bool dup = false;
                    for(int j = 0; j < nj; j++) if(!c_cmp(rj[j], xc)) dup = true;
                    if(dup) continue;
                    rj[nj++] = xc;
                    if(!wr) { wr = r; why = w; }
                }
            /* in order */
            for(int p = 1; p < ni; p++) for(int j = p; j > 0 && cas_eval(inr[j - 1], NULL) > cas_eval(inr[j], NULL); j--) { cx t = inr[j]; inr[j] = inr[j - 1]; inr[j - 1] = t; }
            for(int p = 1; p < nj; p++) for(int j = p; j > 0 && cas_eval(rj[j - 1], NULL) > cas_eval(rj[j], NULL); j--) { cx t = rj[j]; rj[j] = rj[j - 1]; rj[j - 1] = t; }
            {
                cx all[2 * MAXR];
                int na = 0;
                for(int p = 0, j = 0; p < ni || j < nj; )
                    all[na++] = j == nj || (p < ni && cas_eval(inr[p], NULL) < cas_eval(rj[j], NULL)) ? inr[p++] : rj[j++];
                angle_steps(A, s, a, b, lo, hi, all, na, inr, ni);
            }
            if(c_type(A) == C_SYM && c_type(bu) != C_NUM && !other_angle(eq, s) && !(radians && !c_has_float(bu) && c_free_of(bu, S_PI) == false)) other_ratios(fk, A, pval[i], inr, ni, H);
            if(!ni && !nj) cas_work("None in the range", 0);
            if(nj) {
                work_values("Rejected:", c_sym(s), rj, nj);
                cas_work(undef_what[wr], why);
            }
        }
        return c_list(out, no);
    }
    if(mixed) nlogged = 0;
    if(!nlogged && no) cas_work("No exact method: found numerically", 0);
    /* UX4: each value: its principal value, the values in the range */
    for(int j = 0; j < nlogged; j++) {
        int fk = c_kind(logged[j][0]), row = fk == F_SIN ? 0 : fk == F_COS ? 1 : 2;
        cx A = cas_simplify(arg_in_unit(c_arg(logged[j][0], 0)));
        cas_work("Solve", c_rel(R_EQ, c_fn(fk, A), logged[j][1]));
        cas_work("Principal value:", c_rel(R_EQ, A, in_unit(logged_base[j])));
        cas_work(others[row][radians], 0);
        cx in[MAXR];
        int ni = 0;
        for(int i = 0; i < no; i++) if(from[i] == j) in[ni++] = out[i];
        cx a, b;
        if(ni && linear(A, s, &a, &b)) angle_steps(A, s, a, b, lo, hi, in, ni, in, ni);
        else if(ni) work_values("In the range:", c_sym(s), in, ni);
    }
    if(nlogged) {                       /* a root that none of those values gives */
        cx rest[MAXR];
        int n = 0;
        for(int i = 0; i < no; i++) if(from[i] < 0 && !(c_type(f0) == C_MUL && c_n(f0) && outside_trig(f0, s))) rest[n++] = out[i];
        if(n) work_values("Found numerically:", c_sym(s), rest, n);
    }
    for(int i = 0; i < nrej; i++) undefined_at(f0, s, rej[i], k0);     /* the rejected, each with its reason */
    return c_list(out, no);
}

//--- R form (ALG12) ------------------------------------------------------------------------

/* f = A sin(u) + B cos(u) (u linear in s) -> R sin(u+-a) or R cos(u+-a).
   form 1..4 = sin(+), sin(-), cos(+), cos(-); 0 = the one with 0 < a < 90 deg,
   sin first when A > 0. half = the angle unit's half turn. */
char const *cas_rform_why;          /* WA1: why the picked form does not fit (no CAS error); UX7: with an answer, which form fits */
int cas_rform_used;                 /* UX7: the form answered (1..4) and -R in front */
bool cas_rform_neg;

/* a line that names the form, with the question's angle for x: R sin(2x+a) */
static void rform_line(char const *t, cx u)
{
    char b[120];
    int n = 0;
    if(c_type(u) == C_SYM && c_kind(u) == S_X) { cas_work(t, 0); return; }
    for(; *t && n < (int)sizeof b - 5; t++) {
        bool in = c_type(u) == C_ADD && n && b[n - 1] == ' ';        /* sin (2x+30) */
        if(*t != 'x') { b[n++] = *t; continue; }
        if(in) b[n++] = '(';
        b[n++] = 6; b[n++] = '0';
        if(in) b[n++] = ')';
    }
    b[n] = 0;
    cas_work_text("", b, &u, 1);
}
cx cas_rform(cx f, int s, int form, cx half)
{
    static char why[80];
    static char const *const fname[5] = { "", "R sin(x+\xe6\x40)", "R sin(x-\xe6\x40)", "R cos(x+\xe6\x40)", "R cos(x-\xe6\x40)" };
    cas_rform_why = NULL;
    cas_rform_used = 0;
    cas_rform_neg = false;
    cx ks[8];
    int nk = kernels(f, s, ks, 0, 8);
    if(nk < 1 || nk > 2) return 0;
    cx u = c_arg(ks[0], 0);
    for(int i = 1; i < nk; i++) if(c_cmp(c_arg(ks[i], 0), u)) return 0;
    cx S = c_sym(TMP), Cc = c_sym(S_K2);
    cx g = replace(replace(f, c_fn(F_SIN, u), S), c_fn(F_COS, u), Cc), c1[2], c2[2];
    if(!c_free_of(g, s)) return 0;
    g = cas_expand(g);
    if(cas_poly(g, TMP, c1, 1) < 0 || cas_poly(c1[0], S_K2, c2, 1) < 0) return 0;
    cx A = c1[1], B = c2[1], K0 = c2[0];
    /* NOV1FIX3: a constant as well (k + a sin t + b cos t: AQA 7357/1 Jun23 Q12b, 7 + cos t - 4 sin t) */
    if(!c_free_of(A, S_K2) || !c_free_of(K0, TMP) || !c_free_of(K0, S_K2) || (c_is(A, 0) && c_is(B, 0))) return 0;
    bool konst = !c_is(K0, 0);
    if(konst && !isfinite(cas_eval(K0, NULL))) return 0;
    double a = cas_eval(A, NULL), b = cas_eval(B, NULL);
    if(!isfinite(a) || !isfinite(b) || (a == 0 && b == 0)) return 0;
    cx R = c_sqrt(c_add(c_mul(A, A), c_mul(B, B)));
    /* WA1: R cos(alpha) = P and R sin(alpha) = Q for each form; it fits with alpha in
       [0, 90 deg] when P, Q have the same sign (both <= 0: -R in front) */
    cx P[5], Q[5]; double p[5], q[5];
    P[1] = A; Q[1] = B;                         /* R sin(x+a) = R cos a sin x + R sin a cos x */
    P[2] = A; Q[2] = c_neg(B);                  /* R sin(x-a) = R cos a sin x - R sin a cos x */
    P[3] = B; Q[3] = c_neg(A);                  /* R cos(x+a) = R cos a cos x - R sin a sin x */
    P[4] = B; Q[4] = A;                         /* R cos(x-a) = R cos a cos x + R sin a sin x */
    for(int i = 1; i <= 4; i++) { p[i] = cas_eval(P[i], NULL); q[i] = cas_eval(Q[i], NULL); }
    #define FITS_POS(i) (p[i] >= 0 && q[i] >= 0)
    #define FITS_NEG(i) (p[i] <= 0 && q[i] <= 0)
    if(!form) {
        /* R > 0 first (sin first when a > 0), else -R */
        static int const pref_s[] = { 1, 2, 4, 3 }, pref_c[] = { 4, 3, 1, 2 };
        int const *pr = a > 0 ? pref_s : pref_c;
        for(int i = 0; i < 4 && !form; i++) if(FITS_POS(pr[i])) form = pr[i];
        for(int i = 0; i < 4 && !form; i++) if(FITS_NEG(pr[i])) form = pr[i];
        if(!form) form = 1;
    }
    bool signed_alpha = false;
    if(!FITS_POS(form) && !FITS_NEG(form) && p[form] != 0 && q[form] != 0) {
        /* UX7: the picked form has no acute alpha (a sin x + b cos x, b < 0 as R sin(x+alpha)): never an error.
           The answer in that form with a signed alpha (-90 < alpha < 90 deg: 2√3 sin(x+(-60))), and the form
           that fits with an acute alpha named in one plain line */
        int alt = (form & 1) ? form + 1 : form - 1;
        snprintf(why, sizeof why, "a%s0, b%s0: %s%s fits", a > 0 ? ">" : "<", b > 0 ? ">" : "<",
                 FITS_POS(alt) ? "" : "-", fname[alt]);
        cas_rform_why = why;
        signed_alpha = true;
    }
    else if(!FITS_POS(form) && !FITS_NEG(form)) {
        /* no acute alpha: name the forms that fit */
        int fi[2], n = 0;
        bool ng[2];
        for(int i = 1; i <= 4 && n < 2; i++) if(FITS_POS(i)) { ng[n] = false; fi[n++] = i; }
        for(int i = 1; i <= 4 && n < 2; i++) if(FITS_NEG(i)) { ng[n] = true; fi[n++] = i; }
        snprintf(why, sizeof why, "No acute \xe6\x40 for this form. Fits:\n%s%s or %s%s", ng[0] ? "-" : "", fname[fi[0]], ng[1] ? "-" : "", fname[fi[1]]);
        cas_rform_why = why;
        return 0;
    }
    bool negR = signed_alpha ? p[form] < 0 : !FITS_POS(form);
    cx Pa = negR ? c_neg(P[form]) : P[form], Qa = negR ? c_neg(Q[form]) : Q[form];
    double pa = fabs(p[form]), qa = signed_alpha ? (negR ? -q[form] : q[form]) : fabs(q[form]);
    cas_rform_used = form;
    cas_rform_neg = negR;
    #undef FITS_POS
    #undef FITS_NEG
    bool radians = c_type(half) == C_SYM;
    half_ = half;
    cx quarter = radians ? c_div(c_sym(S_PI), c_int(2)) : c_div(half, c_int(2));
    /* alpha: exact when atan gives a multiple of pi (or tan^-1(q/p) in radians), else a decimal in the unit */
    cx alpha, tabs = 0;
    double av = atan2(qa, pa);
    if(qa == 0) alpha = c_int(0);
    else if(pa == 0) alpha = quarter;
    else {
        tabs = cas_simplify(c_div(Qa, Pa));
        cx at = c_fn(F_ATAN, tabs);
        if(c_type(at) != C_FN) alpha = in_unit(at);
        else if(radians) alpha = at;                /* tan^-1(3/4) */
        else alpha = c_flt(av * cas_eval(half, NULL) / M_PI);
    }
    int fn = form <= 2 ? F_SIN : F_COS;
    cx A_ = u;                                  /* typed in the user's unit already */
    bool plus = form == 1 || form == 3;
    cx inner = c_is(alpha, 0) ? A_ : plus ? c_add(A_, alpha) : c_sub(A_, alpha);
    cx res = c_mul(R, c_fn(fn, inner));
    if(negR) res = c_neg(res);
    rf_R = negR ? c_neg(R) : R;             /* (r_method: a decimal for tan^-1(4/3)) */
    rf_in = c_type(alpha) != C_FN ? inner : plus ? c_add(A_, c_flt(av)) : c_sub(A_, c_flt(av));
    if(konst) {
        cas_work("The constant stays:", K0);
        cas_work("The rest:", cas_simplify(c_sub(f, K0)));
        res = c_raw(C_ADD, (cx[]){ K0, res }, 2);
    }
    static char const *const expand_s[5] = { "", "R sin(x+\xe6\x40)=R cos\xe6\x40 sin x+R sin\xe6\x40 cos x",
        "R sin(x-\xe6\x40)=R cos\xe6\x40 sin x-R sin\xe6\x40 cos x", "R cos(x+\xe6\x40)=R cos\xe6\x40 cos x-R sin\xe6\x40 sin x",
        "R cos(x-\xe6\x40)=R cos\xe6\x40 cos x+R sin\xe6\x40 sin x" };
    if(negR) cas_work("No R>0 fits: write it as -(R form)", c_neg(f));
    rform_line(expand_s[form], u);
    cas_work("R cos\xe6\x40" "=", Pa);
    cas_work("R sin\xe6\x40" "=", Qa);
    /* NOV1FIX3: R = √(1²+4²) = √17, as written for the mark */
    if(c_type(Pa) == C_NUM && c_type(Qa) == C_NUM) {
        cas_work_text("", "R=\x86(\x06" "0\xe5\xc2+\x06" "1\xe5\xc2)", (cx[]){ Pa, Qa }, 2);
        cas_work_mark_asis();
    }
    cas_work("R=", R);
    if(tabs) cas_work("tan\xe6\x40" "=", tabs);          /* HOMES4: alpha, as R sin(x+alpha) is written */
    cas_work("\xe6\x40" "=", alpha);
    if(c_type(alpha) == C_FN) cas_work("\xe6\x40" " (decimal)=", c_flt(signed_alpha && !radians ? av * cas_eval(half, NULL) / M_PI : av));
    if(signed_alpha) rform_line(why, u);          /* UX7: "a>0, b<0: R sin(x-alpha) fits" */
    /* max R where the inside is 90 deg (sin) or 0 (cos); min -R 180 deg further (swapped for -R) */
    cx at_max = fn == F_SIN ? quarter : c_int(0), at_min = c_add(at_max, half);
    if(negR) { cx t = at_max; at_max = at_min; at_min = t; }
    cx co[2];
    if(cas_poly(A_, s, co, 1) == 1) {
        cx xmax = c_div(c_sub(c_sub(at_max, plus ? alpha : c_neg(alpha)), co[0]), co[1]);
        cx xmin = c_div(c_sub(c_sub(at_min, plus ? alpha : c_neg(alpha)), co[0]), co[1]);
        /* into one turn of x: 0 <= x < period */
        cx per = c_div(c_mul(c_int(2), radians ? c_sym(S_PI) : half), co[1]);
        if(cas_eval(per, NULL) < 0) per = c_neg(per);
        for(int k = 0; k < 4 && cas_eval(xmax, NULL) < 0; k++) xmax = c_add(xmax, per);
        for(int k = 0; k < 4 && cas_eval(xmin, NULL) < 0; k++) xmin = c_add(xmin, per);
        for(int k = 0; k < 4 && cas_eval(xmax, NULL) >= cas_eval(per, NULL); k++) xmax = c_sub(xmax, per);
        for(int k = 0; k < 4 && cas_eval(xmin, NULL) >= cas_eval(per, NULL); k++) xmin = c_sub(xmin, per);
        cas_work("Max R when", c_rel(R_EQ, c_sym(s), xmax));
        cas_work("Min -R when", c_rel(R_EQ, c_sym(s), xmin));
    }
    return res;
}

//--- CQ1: plain solve( on a trig equation; the angle unit for the engines -------------------

int cas_angle_unit;                 /* 0 radians, 1 degrees, 2 gradians (cas_cmd.c sets it from Settings) */

cx cas_trig_half(void)
{
    return cas_angle_unit == 1 ? c_int(180) : cas_angle_unit == 2 ? c_int(200) : c_sym(S_PI);
}

/* NOV4FIX2: the first sin, cos or tan with π inside its bracket (F_SIN ..), or -1 */
int cas_pi_in_trig(cx a)
{
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN) && !c_free_of(c_arg(a, 0), S_PI)) return c_kind(a);
    for(int i = 0; i < c_n(a); i++) { int k = cas_pi_in_trig(c_arg(a, i)); if(k >= 0) return k; }
    return -1;
}

/* s inside sin, cos or tan (sec, cosec and cot are powers of those) */
bool cas_has_trig(cx a, int s)
{
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN) && !c_free_of(c_arg(a, 0), s)) return true;
    for(int i = 0; i < c_n(a); i++) if(cas_has_trig(c_arg(a, i), s)) return true;
    return false;
}

/* AS2: a letter (x, K, ...) anywhere in a (pi and e are not letters) */
bool cas_has_letter(cx a)
{
    if(c_type(a) == C_SYM && c_kind(a) < S_PI) return true;
    for(int i = 0; i < c_n(a); i++) if(cas_has_letter(c_arg(a, i))) return true;
    return false;
}

static bool has_trig_fn(cx a)
{
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN)) return true;
    for(int i = 0; i < c_n(a); i++) if(has_trig_fn(c_arg(a, i))) return true;
    return false;
}

/* AS2: in Degree, sin, cos, tan of a number as its exact value when it has one (cos 60 = 1/2,
   so the cosine rule typed with cos(60) solves exactly); other numbers are left as typed */
cx cas_trig_exact_values(cx a)
{
    if(cas_angle_unit != 1 || !a) return a;
    if(c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN) && !cas_has_letter(c_arg(a, 0))) {
        int e0 = cas_error;
        cx t = cas_simplify(c_fn(c_kind(a), c_mul(c_div(c_sym(S_PI), c_int(180)), c_arg(a, 0))));
        if(cas_error || !t || has_trig_fn(t)) { cas_error = e0; return a; }
        return t;
    }
    int n = c_n(a);
    if(!n) return a;
    cx v[n];
    bool ch = false;
    for(int i = 0; i < n; i++) { v[i] = cas_trig_exact_values(c_arg(a, i)); if(v[i] != c_arg(a, i)) ch = true; }
    if(ch && c_type(a) == C_REL) return c_rel(c_kind(a), v[0], v[1]);
    if(ch && c_type(a) == C_LIST) return c_list(v, n);
    return ch ? rebuild(a, v) : a;
}

/* f with its angles in radians whatever the unit is (for values) */
cx cas_trig_radians(cx f)
{
    return cas_angle_unit ? to_radians(f, c_div(c_sym(S_PI), cas_trig_half())) : f;
}


char const *cas_solve_note;         /* WA1: a line for under the answer (cas_line shows it), or NULL */
cx cas_turn_hi;                     /* WA1: the end of "one turn" for x when it is not 2 half turns (statpts in Degree) */

/* WA1: fn(k s + c) = V with another letter in V (sin(x) = A, A sin(x) = 1, sin(2x) = A): every value in one
   turn of s from 0, built from the principal value p = fn^-1(V): sin p, half-p; cos p, turn-p; tan p, p+half,
   each moved by whole periods of s. Which values fall in the turn is decided with the letters at 0.3 (or 3 when
   that gives no p); cas_note says what to do with a value below 0. 0 when the equation is not of that form. */
static cx solve_trig_letter(cx eq, int s, cx half)
{
    if(c_type(eq) == C_REL && c_kind(eq) != R_EQ) return 0;
    cx f = c_type(eq) == C_REL ? c_sub(c_arg(eq, 0), c_arg(eq, 1)) : eq;
    cx ks[4], k, c, co[2];
    if(kernels(f, s, ks, 0, 4) != 1) return 0;
    cx K = ks[0], u = c_arg(K, 0);
    if(!linear(u, s, &k, &c)) return 0;
    cx g = cas_expand(replace(f, K, c_sym(TMP)));
    if(cas_error || !c_free_of(g, s) || cas_poly(g, TMP, co, 1) != 1 || c_is(co[1], 0)) return 0;
    cx V = cas_simplify(c_neg(c_div(co[0], co[1])));
    if(cas_error) return 0;
    double sv[S_COUNT], kn = cas_eval(k, NULL), cn = cas_eval(c, NULL), hn = cas_eval(half, NULL), vn = NAN;
    if(!isfinite(kn) || !isfinite(cn) || kn == 0) return 0;
    int fk = c_kind(K);
    for(int t = 0; t < 2 && !(isfinite(vn) && (fk == F_TAN || fabs(vn) <= 1)); t++) {
        for(int i = 0; i < S_COUNT; i++) sv[i] = t ? 3 : 0.3;
        vn = cas_eval(V, sv);
    }
    if(!isfinite(vn) || (fk != F_TAN && fabs(vn) > 1)) return 0;
    double pn = (fk == F_SIN ? asin(vn) : fk == F_COS ? acos(vn) : atan(vn)) * hn / M_PI;     /* in the unit */
    cx p = c_fn(fk == F_SIN ? F_ASIN : fk == F_COS ? F_ACOS : F_ATAN, V);
    cx turn = c_mul(c_int(2), half);
    double tn = 2 * hn, per = tn / fabs(kn);
    cx U[2] = { p, fk == F_SIN ? c_sub(half, p) : fk == F_COS ? c_sub(turn, p) : c_add(p, half) };
    double Un[2] = { pn, fk == F_SIN ? hn - pn : fk == F_COS ? tn - pn : pn + hn };
    cx out[16]; double on[16];
    int n = 0;
    half_ = half;
    for(int b = 0; b < 2; b++) {
        double x0 = (Un[b] - cn) / kn;
        double m0 = floor(x0 / per + 1e-12);
        for(int m = 0; n < 16; m++) {
            double xv = x0 + (m - m0) * per;
            if(xv >= tn - 1e-9 * tn) break;
            bool dup = false;
            for(int i = 0; i < n; i++) if(fabs(on[i] - xv) < 1e-9 * tn) dup = true;
            if(dup) continue;
            cx xe = cas_simplify(c_add(c_div(c_sub(U[b], c), k), c_mul(c_int((int64_t)(m - m0)), c_div(turn, k_abs(k)))));
            if(cas_error) return 0;
            out[n] = xe; on[n++] = xv;
        }
    }
    for(int i = 1; i < n; i++) for(int j = i; j > 0 && on[j - 1] > on[j]; j--) {
        cx t = out[j]; out[j] = out[j - 1]; out[j - 1] = t; double d = on[j]; on[j] = on[j - 1]; on[j - 1] = d;
    }
    cas_work("Solve", c_rel(R_EQ, K, V));
    cas_work("Principal value:", c_rel(R_EQ, u, p));
    work_values("In the range:", c_sym(s), out, n);
    cas_solve_note = c_type(half) == C_SYM ? "A value below 0: add a whole turn" : cas_angle_unit == 2 ? "A value below 0: add 400" : "A value below 0: add 360";
    return c_list(out, n);
}

/* an equation with s inside sin/cos/tan and no other letter: every root in
   one turn from 0 (trigsolve's default). 0 when it is not one. */
cx cas_solve_trig(cx eq, int s)
{
    if(c_type(eq) == C_REL && c_kind(eq) != R_EQ) return 0;
    if(!cas_has_trig(eq, s)) return 0;
    cx half = cas_trig_half();
    for(int q = 0; q < S_PI; q++) if(q != s && !c_free_of(eq, q)) return solve_trig_letter(eq, s, half);
    return cas_trigsolve(eq, s, c_int(0), cas_turn_hi ? cas_turn_hi : c_mul(c_int(2), half), half);
}

