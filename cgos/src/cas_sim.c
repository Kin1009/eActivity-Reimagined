/* CG100+ symbolic core, part 6: simultaneous equations (K2).
   cas_simult(eqs, n, &status): unknowns are the letters in the equations
   (x, y, z first). Linear systems: exact elimination (status 1 = infinitely
   many, 2 = none). Otherwise one equation linear in some unknown gives it in
   terms of the rest, which goes into the others (A-level "one linear, one
   quadratic"); real solutions only. Result: {x=1,y=2} or a list of those. */
#include "cas.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define MAXV 3

/* PFIX4: a with sym replaced by w, nothing simplified: x^2 (4/x) + 4(4/x)^3 = 8x, the line before tidying */
#pragma weak cas_eqwork                  /* castest.c links the engine without cas_eqw.c */
cx cas_subst_raw(cx a, int sym, cx w)
{
    if(c_type(a) == C_SYM && c_kind(a) == sym) return w;
    int n = c_n(a);
    if(c_free_of(a, sym) || n == 0) return a;
    if(n > 16) return cas_subst(a, sym, w);
    cx v[16];
    for(int i = 0; i < n; i++) v[i] = cas_subst_raw(c_arg(a, i), sym, w);
    switch(c_type(a)) {
    case C_FN: return c_fn(c_kind(a), v[0]);
    case C_REL: return c_rel(c_kind(a), v[0], v[1]);
    case C_LIST: return c_list(v, n);
    default: return c_raw(c_type(a), v, n);
    }
}

/* PFIX4: the top of a as one fraction (factors with a negative power left out), expanded */
cx cas_top(cx a)
{
    a = cas_together(a);
    if(c_type(a) == C_POW && c_type(c_arg(a, 1)) == C_NUM && c_float(c_arg(a, 1)) < 0) return c_int(1);
    if(c_type(a) != C_MUL) return cas_expand(a);
    cx t = c_int(1);
    for(int i = 0; i < c_n(a); i++) {
        cx f = c_arg(a, i);
        if(c_type(f) == C_POW && c_type(c_arg(f, 1)) == C_NUM && c_float(c_arg(f, 1)) < 0) continue;
        t = c_mul(t, f);
    }
    return cas_expand(t);
}

/* PFIX4: P = 0 as a student writes it: x^4 = 64 when it has two terms, else P = 0 led by a positive term */
cx cas_poly_line(cx P, int s)
{
    cx c[13];
    int d = cas_poly(P, s, c, 12);
    if(d < 1) return c_rel(R_EQ, P, c_int(0));
    int nz = 0, k = 0;
    for(int i = 1; i <= d; i++) if(!c_is(c[i], 0)) { nz++; k = i; }
    if(nz == 1 && !c_is(c[0], 0) && c_type(c[k]) == C_NUM && c_type(c[0]) == C_NUM)
        return c_rel(R_EQ, c_powi(c_sym(s), k), c_neg(c_div(c[0], c[k])));
    if(c_type(c[d]) == C_NUM && c_float(c[d]) < 0) P = cas_expand(c_neg(P));
    return c_rel(R_EQ, P, c_int(0));
}

/* PFIX4: v = k sqrt(m) with |k| > 1 and k, m whole: k^2 m with k's sign (2 sqrt 2: 8, -2 sqrt 2: -8), else 0 */
int64_t cas_surd_whole(cx v)
{
    if(c_type(v) != C_MUL || c_n(v) != 2) return 0;
    cx k = c_arg(v, 0), r = c_arg(v, 1);
    int64_t kv, m, p, q;
    if(!c_integer(k, &kv) || kv == 1 || kv == -1 || kv == 0) return 0;
    if(c_type(r) != C_POW || !c_integer(c_arg(r, 0), &m) || !c_rational(c_arg(r, 1), &p, &q) || p != 1 || q != 2) return 0;
    if(kv > 3000000 || kv < -3000000 || m > 1000000) return 0;
    return (kv < 0 ? -1 : 1) * kv * kv * m;
}

/* PFIX4: the real roots on one Working line, then each surd's other form (2 sqrt 2 = sqrt 8) */
static void roots_lines(cx roots, int s)
{
    cx re[CAS_WORK_REFS];
    int n = 0;
    for(int k = 0; k < c_n(roots) && n < 6; k++) if(c_free_of(c_arg(roots, k), S_I)) re[n++] = c_arg(roots, k);
    if(!n) { cas_work("No real roots", 0); return; }
    char t[100];
    int k = 0;
    for(int i = 0; i < n; i++) {
        k += snprintf(t + k, sizeof t - k, i ? " or %c = " : "%c = ", s == S_X ? 'x' : s < 26 ? cas_letter(s) : '?');
        t[k++] = 6; t[k++] = (char)('0' + i); t[k] = 0;
    }
    cas_work_text("Solve:", t, re, n);
    int64_t done[6];
    int nd = 0;
    for(int i = 0; i < n; i++) {
        int64_t w = cas_surd_whole(re[i]);
        if(w < 0) w = -w;
        bool seen = !w;
        for(int j = 0; j < nd; j++) if(done[j] == w) seen = true;
        if(seen) continue;
        done[nd++] = w;
        cx a = c_type(c_arg(re[i], 0)) == C_NUM && c_float(c_arg(re[i], 0)) < 0 ? c_neg(re[i]) : re[i];
        snprintf(t, sizeof t, "\x06" "0 = \x05%lld\x03", (long long)w);
        cas_work_text("", t, &a, 1);
    }
}

static int unknowns(cx const *f, int n, int *v)
{
    static int const order[] = { S_X, 24, 25, 23, S_THETA, S_R };   /* x, Y, Z, X, theta, r */
    int nv = 0;
    for(unsigned k = 0; k < sizeof order / sizeof *order && nv < MAXV; k++)
        for(int i = 0; i < n; i++) if(!c_free_of(f[i], order[k])) { v[nv++] = order[k]; break; }
    for(int s = 0; s < 26 && nv < MAXV; s++) {
        bool have = false;
        for(int k = 0; k < nv; k++) if(v[k] == s) have = true;
        if(have) continue;
        for(int i = 0; i < n; i++) if(!c_free_of(f[i], s)) { v[nv++] = s; break; }
    }
    return nv;
}

static bool linear_in_all(cx f, int const *v, int nv, cx *coef, cx *rest)
{
    cx g = cas_expand(f);
    for(int j = 0; j < nv; j++) {
        cx c[2];
        int d = cas_poly(g, v[j], c, 1);
        if(d < 0) return false;
        coef[j] = d == 1 ? c[1] : c_int(0);
        for(int k = 0; k < nv; k++) if(!c_free_of(coef[j], v[k])) return false;
    }
    cx r = g;
    for(int j = 0; j < nv; j++) r = cas_subst(r, v[j], c_int(0));
    *rest = r;
    return true;
}

static cx assign(int const *v, cx const *val, int nv)
{
    cx e[MAXV];
    for(int j = 0; j < nv; j++) e[j] = c_rel(R_EQ, c_sym(v[j]), val[j]);
    return c_list(e, nv);
}

/* EDXALG: equation k has only the unknown v[u] (a(4a\xe5\xc2+5a-6)=0): its roots, then each in the other equation */
static cx simult_first(cx const *eqs, cx const *f, int const *v, int k, int u)
{
    int e0 = cas_error, nw = cas_work_n(), a = v[u], b = v[1 - u];
    cx ra = cas_solve(f[k], a);
    cas_work_trim(nw);
    if(cas_error || !ra || c_type(ra) != C_LIST || c_has_float(ra)) { cas_error = e0; return 0; }
    cx sols[16];
    int ns = 0;
    cas_work(k ? "Equation 2 has one letter:" : "Equation 1 has one letter:", eqs[k]);
    cx fa = cas_factor(f[k]);
    if(fa && !cas_error && c_type(fa) != C_ADD) cas_work("", c_rel(R_EQ, fa, c_int(0)));
    cas_error = e0;
    roots_lines(ra, a);
    for(int i = 0; i < c_n(ra); i++) {
        cx va = c_arg(ra, i);
        if(!c_free_of(va, S_I)) continue;
        cx p = cas_subst(f[1 - k], a, va);
        cx top = cas_top(p);
        cas_work_text("Put it in:", "\x06" "0 = \x06" "1", (cx[]){ c_sym(a), va }, 2);
        if(!cas_error) cas_work("", cas_poly_line(top, b));
        int w = cas_work_n();
        cx rb = cas_solve(p, b), fb = cas_factor(top);
        cas_work_trim(w);
        if(cas_error || !rb || c_type(rb) != C_LIST) { cas_error = e0; cas_work_trim(nw); return 0; }
        if(fb && !cas_error && c_type(fb) == C_MUL) cas_work("Factorise:", c_rel(R_EQ, fb, c_int(0)));
        cas_error = e0;
        roots_lines(rb, b);
        for(int j = 0; j < c_n(rb) && ns < 16; j++) {
            if(!c_free_of(c_arg(rb, j), S_I)) continue;
            cx val[2];
            val[u] = va;
            val[1 - u] = c_arg(rb, j);
            sols[ns++] = assign(v, val, 2);
        }
    }
    if(!ns) { cas_work_trim(nw); return 0; }
    return ns == 1 ? sols[0] : c_list(sols, ns);
}

/* CRITCALCFIX: linear equations solved as a student writes it: (1), (2), a multiple of each where one is needed, added or
   subtracted, the letter that is left, put back. Only whole-number and fraction coefficients. M: the rows, their last
   column the right side; false: not written (the caller says one line instead) */
bool cas_simult_steps;
typedef struct { cx a[MAXV + 1]; int id; } eqn_t;
static int el_nv, el_next;
static int const *el_v;
static cx el_val[MAXV];                 /* the letters found, 0: not yet */

static cx el_show(eqn_t const *e)
{
    cx t[MAXV];
    int n = 0;
    for(int j = 0; j < el_nv; j++) if(!c_is(e->a[j], 0)) t[n++] = c_mul(e->a[j], c_sym(el_v[j]));
    return c_rel(R_EQ, n > 1 ? c_raw(C_ADD, t, n) : n ? t[0] : c_int(0), e->a[el_nv]);
}
static int el_count(eqn_t const *e, int *u) { int n = 0; for(int j = 0; j < el_nv; j++) if(!c_is(e->a[j], 0)) { n++; *u = j; } return n; }
/* one letter left in e: its value */
static void el_one(eqn_t const *e, int u)
{
    el_val[u] = cas_simplify(c_div(e->a[el_nv], e->a[u]));
    if(!c_is(e->a[u], 1)) cas_work("", c_rel(R_EQ, c_sym(el_v[u]), el_val[u]));
}
/* the letters found put into e */
static void el_put(eqn_t *e)
{
    char t[120];
    cx ref[CAS_WORK_REFS];
    int n = 0, nr = 0, u = 0;
    cx num = c_int(0);
    for(int j = 0; j < el_nv; j++) {
        if(!el_val[j] || c_is(e->a[j], 0)) continue;
        n += snprintf(t + n, sizeof t - n, n ? ", \x06%d = \x06%d" : "Put \x06%d = \x06%d", nr, nr + 1);
        ref[nr++] = c_sym(el_v[j]);
        ref[nr++] = el_val[j];
        num = c_add(num, c_mul(e->a[j], el_val[j]));
        e->a[j] = c_int(0);
    }
    if(!n) return;
    num = cas_simplify(num);
    eqn_t raw = *e;
    e->a[el_nv] = cas_simplify(c_sub(e->a[el_nv], num));
    snprintf(t + n, sizeof t - n, " in (%d):", e->id);
    if(nr < CAS_WORK_REFS - 1 && !c_is(num, 0)) {
        cx l = el_show(&raw), lt = c_arg(l, 0);
        cas_work_text("", t, ref, nr);
        cas_work("", c_rel(R_EQ, c_raw(C_ADD, (cx[]){ num, lt }, 2), c_arg(l, 1)));
        if(el_count(e, &u) == 1 && c_is(e->a[u], 1)) cas_work("", el_show(e));
    }
    else { cas_work_text("", t, ref, nr); cas_work("", el_show(e)); }
}
/* the whole numbers p, q (positive, no common factor) that make |x| p = |y| q */
static bool el_mult(cx x, cx y, int64_t *p, int64_t *q)
{
    cx r = c_div(y, x);
    if(!c_rational(r, p, q)) return false;
    if(*p < 0) *p = -*p;
    return *p > 0 && *p <= 100000 && *q <= 100000;
}
static bool el_solve(eqn_t *e, int m)
{
    int u;
    for(int i = 0; i < m; i++) if(el_count(&e[i], &u) == 1) {       /* one letter only */
        el_one(&e[i], u);
        eqn_t rest[MAXV];
        int n = 0;
        for(int k = 0; k < m; k++) if(k != i) { rest[n] = e[k]; el_put(&rest[n++]); }
        return !n || el_solve(rest, n);
    }
    if(m < 2) return false;
    /* the letter and the equation that need the smallest multiples; a tie: the last letter, so x is found first */
    int64_t best = 0, p, q;
    int L = -1, P = 0;
    for(int j = el_nv - 1; j >= 0; j--)
        for(int i = 0; i < m; i++) {
            int64_t cost = 0;
            if(c_is(e[i].a[j], 0)) continue;
            for(int k = 0; k < m; k++) {
                if(k == i || c_is(e[k].a[j], 0)) continue;
                if(!el_mult(e[i].a[j], e[k].a[j], &p, &q)) return false;
                cost += p + q;
            }
            if(cost && (L < 0 || cost < best)) { best = cost; L = j; P = i; }
        }
    if(L < 0) return false;
    eqn_t rest[MAXV];
    int n = 0;
    for(int k = 0; k < m; k++) {
        if(k == P) continue;
        if(c_is(e[k].a[L], 0)) { rest[n++] = e[k]; continue; }
        int i1 = P < k ? P : k, i2 = P < k ? k : P;
        if(!el_mult(e[i1].a[L], e[i2].a[L], &p, &q)) return false;
        eqn_t f[2] = { e[i1], e[i2] };
        char nm[2][16], t[60];
        int64_t mu[2] = { p, q };
        for(int g = 0; g < 2; g++) {
            if(mu[g] == 1) snprintf(nm[g], sizeof nm[g], "(%d)", f[g].id);
            else snprintf(nm[g], sizeof nm[g], "%lld\xa9(%d)", (long long)mu[g], f[g].id);
            for(int j = 0; j <= el_nv; j++) f[g].a[j] = c_mul(f[g].a[j], c_int(mu[g]));
            if(mu[g] != 1) { snprintf(t, sizeof t, "%s:", nm[g]); cas_work(t, el_show(&f[g])); }
        }
        bool add = c_is(c_add(f[0].a[L], f[1].a[L]), 0), turn = false;
        cx d = 0;
        for(int j = 0; j < el_nv && !add && !d; j++) { cx x = c_sub(f[0].a[j], f[1].a[j]); if(!c_is(x, 0)) d = x; }
        if(d && cas_eval(d, NULL) < 0) turn = true;
        for(int j = 0; j <= el_nv; j++) rest[n].a[j] = add ? c_add(f[0].a[j], f[1].a[j]) : turn ? c_sub(f[1].a[j], f[0].a[j]) : c_sub(f[0].a[j], f[1].a[j]);
        rest[n].id = el_next++;
        if(m > 2) snprintf(t, sizeof t, "(%d) = %s%s%s:", rest[n].id, nm[turn], add ? "+" : "-", nm[!turn]);
        else snprintf(t, sizeof t, "%s%s%s:", nm[turn], add ? "+" : "-", nm[!turn]);
        cas_work(t, el_show(&rest[n]));
        n++;
    }
    if(cas_error || !el_solve(rest, n)) return false;
    el_put(&e[P]);
    if(el_count(&e[P], &u) != 1) return false;
    el_one(&e[P], u);
    return true;
}
static bool el_lines(cx M[MAXV][MAXV + 1], int n, int const *v, cx const *val)
{
    eqn_t e[MAXV];
    int e0 = cas_error, nw = cas_work_n();
    char t[8];
    el_nv = n; el_v = v; el_next = n + 1;
    for(int i = 0; i < n; i++) {
        int64_t p, q;
        for(int j = 0; j <= n; j++) { if(!c_rational(M[i][j], &p, &q)) return false; e[i].a[j] = M[i][j]; }
        e[i].id = i + 1;
        el_val[i] = 0;
    }
    for(int i = 0; i < n; i++) { snprintf(t, sizeof t, "(%d)", i + 1); cas_work(t, el_show(&e[i])); }
    bool ok = el_solve(e, n);
    for(int i = 0; i < n && ok; i++) ok = el_val[i] && !c_cmp(el_val[i], val[i]);
    if(!ok || cas_error) { cas_error = e0; cas_work_trim(nw); return false; }
    return true;
}

cx cas_simult(cx const *eqs, int n, int *status)
{
    cx f[MAXV];
    *status = 0;
    if(n < 2 || n > MAXV) return 0;
    for(int i = 0; i < n; i++)
        f[i] = c_type(eqs[i]) == C_REL ? (c_kind(eqs[i]) == R_EQ ? c_sub(c_arg(eqs[i], 0), c_arg(eqs[i], 1)) : 0) : eqs[i];
    for(int i = 0; i < n; i++) if(!f[i]) return 0;
    int v[MAXV], nv = unknowns(f, n, v);
    if(nv != n) return 0;
    /* linear: M x = b */
    cx M[MAXV][MAXV + 1];
    bool lin = true;
    for(int i = 0; i < n && lin; i++) {
        cx r;
        lin = linear_in_all(f[i], v, nv, M[i], &r);
        if(lin) M[i][nv] = c_neg(r);
    }
    if(lin) {
        cx M0[MAXV][MAXV + 1];
        memcpy(M0, M, sizeof M0);
        int row = 0, piv[MAXV];
        for(int c = 0; c < nv && row < n; c++) {
            int p = -1;
            for(int r = row; r < n; r++) if(!c_is(M[r][c], 0)) { p = r; break; }
            if(p < 0) continue;
            for(int k = 0; k <= nv; k++) { cx t = M[p][k]; M[p][k] = M[row][k]; M[row][k] = t; }
            cx pv = M[row][c];
            for(int k = 0; k <= nv; k++) M[row][k] = c_div(M[row][k], pv);
            for(int r = 0; r < n; r++)
                if(r != row && !c_is(M[r][c], 0)) {
                    cx m = M[r][c];
                    for(int k = 0; k <= nv; k++) M[r][k] = c_sub(M[r][k], c_mul(m, M[row][k]));
                }
            piv[row++] = c;
        }
        if(cas_error) return 0;
        if(row == nv && cas_simult_steps) {
            cx val[MAXV];
            for(int r = 0; r < row; r++) val[piv[r]] = cas_simplify(M[r][nv]);
            if(!cas_error && el_lines(M0, nv, v, val)) return assign(v, val, nv);
        }
        cas_work("Linear: eliminate one unknown at a time", 0);
        for(int r = row; r < n; r++) if(!c_is(cas_simplify(M[r][nv]), 0)) { cas_work("Left with 0 = a non-zero number", 0); *status = 2; return c_list(NULL, 0); }
        if(row < nv) cas_work("An equation cancels to 0 = 0", 0);
        if(row < nv) { *status = 1; return c_list(NULL, 0); }
        cx val[MAXV];
        for(int r = 0; r < row; r++) val[piv[r]] = cas_simplify(M[r][nv]);
        return assign(v, val, nv);
    }
    if(n != 2) return 0;
    /* substitution: an equation linear in one unknown with a number in front */
    for(int i = 0; i < 2; i++)
        for(int j = 0; j < 2; j++) {
            cx c[2], g = cas_expand(f[i]);
            if(cas_poly(g, v[j], c, 1) != 1 || c_type(c[1]) != C_NUM) continue;
            int o = v[1 - j];
            cx expr = c_neg(c_div(c[0], c[1]));                    /* v[j] = expr(o) */
            cx other = cas_subst(f[1 - i], v[j], expr);
            int e0 = cas_error;
            cx roots = cas_solve(other, o);
            int single = -1;                /* EDXALG: an equation in one unknown only: solved first (below) when this way gives decimals */
            for(int k = 0; k < 2; k++) for(int u = 0; u < 2; u++) if(c_free_of(f[k], v[u]) && !c_free_of(f[k], v[1 - u])) single = 2 * k + 1 - u;
            if(single >= 0 && !cas_error && roots && c_has_float(roots) && !c_has_float(f[0]) && !c_has_float(f[1])) {
                cx r = simult_first(eqs, f, v, single / 2, single % 2);
                if(r) return r;
            }
            if(cas_error || !roots || (c_type(roots) == C_LIST && !c_n(roots))) {
                /* EDXALG: two models set equal (45+220e^(0.05t) = 10+800e^(-0.05t)): solved as the mark scheme does */
                cas_error = e0;
                cx l = c_type(eqs[1 - i]) == C_REL ? c_arg(eqs[1 - i], 0) : 0, h = l ? c_arg(eqs[1 - i], 1) : 0;
                int nw = cas_work_n();
                cx r2 = 0;
                if(l && cas_eqwork) {
                    cas_work(i ? "From equation 2:" : "From equation 1:", c_rel(R_EQ, c_sym(v[j]), expr));
                    cx both = c_rel(R_EQ, cas_subst(l, v[j], expr), cas_subst(h, v[j], expr));
                    cas_work("They are equal:", both);
                    r2 = cas_eqwork(both, o, NULL);
                }
                if(cas_error || !r2 || c_type(r2) != C_LIST || !c_n(r2)) {
                    cas_work_trim(nw);
                    cas_error = e0;
                    if(!roots) return 0;
                }
                else {
                    cx sols[8];
                    int ns = 0;
                    for(int k = 0; k < c_n(r2) && ns < 8; k++) {
                        cx val[2], ro = c_arg(r2, k);
                        if(!c_free_of(ro, S_I)) continue;
                        val[1 - j] = ro;
                        val[j] = cas_simplify(cas_subst(expr, o, ro));
                        if(cas_error) { cas_error = e0; val[j] = c_flt(cas_eval(cas_subst(expr, o, ro), NULL)); }
                        sols[ns++] = assign(v, val, 2);
                    }
                    if(ns) return ns == 1 ? sols[0] : c_list(sols, ns);
                }
            }
            cas_work(i ? "From equation 2:" : "From equation 1:", c_rel(R_EQ, c_sym(v[j]), expr));
            {   /* PFIX4: the other equation with it put in, as written; then as a polynomial (x^4 = 64); the real roots */
                cx e = eqs[1 - i];
                cas_work("Substitute:", c_type(e) == C_REL ? c_rel(R_EQ, cas_subst_raw(c_arg(e, 0), v[j], expr), cas_subst_raw(c_arg(e, 1), v[j], expr))
                                                           : c_rel(R_EQ, cas_subst_raw(e, v[j], expr), c_int(0)));
                cx top = cas_top(other);
                if(!cas_error && cas_poly(top, o, (cx[13]){ 0 }, 12) >= 1) cas_work("So", cas_poly_line(top, o));
                else cas_work("So", c_rel(R_EQ, cas_together(cas_expand(other)), c_int(0)));
                cas_error = e0;
            }
            roots_lines(roots, o);
            cx sols[16];
            int ns = 0;
            for(int k = 0; k < c_n(roots) && ns < 16; k++) {
                cx ro = c_arg(roots, k);
                if(!c_free_of(ro, S_I)) continue;
                cx val[2];
                val[1 - j] = ro;
                val[j] = cas_simplify(cas_subst(expr, o, ro));
                sols[ns++] = assign(v, val, 2);
            }
            if(ns == 0) { *status = 2; return c_list(NULL, 0); }
            for(int a = 1; a < ns; a++) {                          /* in order of the first unknown */
                cx t = sols[a]; double tv = cas_eval(c_arg(c_arg(t, 0), 1), NULL); int b = a;
                while(b > 0 && cas_eval(c_arg(c_arg(sols[b - 1], 0), 1), NULL) > tv) { sols[b] = sols[b - 1]; b--; }
                sols[b] = t;
            }
            return ns == 1 ? sols[0] : c_list(sols, ns);
        }
    return 0;
}
