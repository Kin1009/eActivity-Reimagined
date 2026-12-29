/* CG100+ symbolic core, part 10: Equation > Simultaneous (Curves). Equations of any kind in the letters they
   have, at least as many equations as letters: every point that fits them all.
   1. Rearrange: an equation gives one unknown (y first) in terms of the others; it goes into the rest, again and
      again, until one equation in one unknown is left (two unknowns: y1(x) = y2(x)).
   2. That one is solved exactly, or scanned outwards from 0 for where it crosses or touches 0.
   3. What cannot be rearranged: Newton's method on all the equations at once, from many starts.
   Every point is put back into the equations as typed before it counts. sin x = cos x has no end of them: the ones
   nearest 0, and that there are more. */
#include "cas.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

#define MV ANY_MAX
#define ME (MV + 4)                     /* equations held at once (a bottom that is 0 adds one) */
int cas_any_sym[MV], cas_any_n;         /* the unknowns: x, Y, Z, then the others by the alphabet */
int cas_any_more;
#define SYM cas_any_sym
#define pref(p) ((p) + 1 < nv ? (p) + 1 : 0)                    /* rearranged for y first, x last */

/* Which point is the first: x nearest 0 (the positive one of a pair), then y the same way ...; or the leftmost */
enum { FIRST_NEAR_0, FIRST_LEFTMOST };
#define ANY_FIRST FIRST_NEAR_0

bool (*cas_any_stop)(void);             /* asked now and then: true stops the search (AC); NULL: never */

static cx num[MV];                      /* the equations as left - right, angles in radians */
static int nv, ne;                      /* unknowns, equations */
static cx xpr[MV];                      /* unknown j in terms of those left; 0: not found yet */
static int ord[MV], nord;               /* the unknowns found, in order */
static cx best[ANY_POINTS][MV];         /* the points, the first one first */
static double seen[ANY_POINTS][MV];
static int points, fresh, pairs;        /* kept; new ones altogether */
static bool stuck, inf, wide, stopped;
static bool cut, beyond, lost;          /* a scan was full; f changes sign further out; more points than room */

static bool stop(void)
{
    if(!stopped && cas_any_stop && cas_any_stop()) stopped = true;
    return stopped;
}

static double val(cx f, double const *x)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    for(int j = 0; j < nv; j++) sv[SYM[j]] = x[j];
    return cas_eval(f, sv);
}

/* The largest term: what "0" is measured against */
static double size(cx f, double const *x)
{
    double m = 1;
    for(int i = 0; c_type(f) == C_ADD && i < c_n(f); i++) {
        double a = fabs(val(c_arg(f, i), x));
        if(a > m) m = a;
    }
    return m;
}

static bool fits(double const *x, double tol)
{
    for(int i = 0; i < ne; i++) {
        double r = val(num[i], x);
        if(!isfinite(r) || fabs(r) > tol * size(num[i], x)) return false;
    }
    return true;
}

/* a before b, by ANY_FIRST */
static bool before(double const *a, double const *b)
{
    for(int j = 0; j < nv; j++) {
        bool left = ANY_FIRST == FIRST_LEFTMOST;
        double p = left ? a[j] : fabs(a[j]), q = left ? b[j] : fabs(b[j]), tol = 1e-8 * (1 + fabs(p));
        if(fabs(p - q) > tol) return p < q;
        if(fabs(a[j] - b[j]) > tol) return a[j] > b[j];
    }
    return false;
}

static void point(cx const *c, double const *d)
{
    if(cas_mem_hit) return;             /* the arena is full: nothing worked out since is right */
    int at = points;
    for(int k = points - 1; k >= 0; k--) {
        bool same = true;
        for(int j = 0; j < nv; j++) if(fabs(seen[k][j] - d[j]) > 1e-6 * (1 + fabs(d[j]))) same = false;
        if(same) return;
        if(before(d, seen[k])) at = k;
    }
    fresh++;
    if(points == ANY_POINTS) {
        lost = true;
        if(at == points) return;        /* after all there is room for */
        points--;
    }
    for(int k = points; k > at; k--) { memcpy(best[k], best[k - 1], sizeof *best); memcpy(seen[k], seen[k - 1], sizeof *seen); }
    memcpy(best[at], c, nv * sizeof *c);
    memcpy(seen[at], d, nv * sizeof *d);
    points++;
}

/* Every unknown has its expression: the point, if it fits */
static void finish(void)
{
    cx v[MV];
    double d[MV];
    memcpy(v, xpr, sizeof v);
    for(int a = nord - 1; a >= 0; a--)
        for(int b = a - 1; b >= 0; b--) v[ord[b]] = cas_subst(v[ord[b]], SYM[ord[a]], v[ord[a]]);
    for(int j = 0; j < nv; j++) {
        v[j] = cas_simplify(v[j]);
        if(cas_error || !v[j]) { cas_error = 0; stuck = true; return; }
        d[j] = cas_eval(v[j], NULL);
        if(!isfinite(d[j])) return;
    }
    if(fits(d, 1e-7)) point(v, d);
}

static double *sv;                      /* scan: the symbols' values */
static double at(cx f, int s, double x) { sv[s] = x; return cas_eval(f, sv); }

/* f(s) = 0 by looking outwards from 0 on both sides, to about +-1490 (Degree: +-16000): crossings, and touches.
   (cas_solve_numeric takes the same steps from the left and keeps its first 24: sin x = 1/2 would give none near 0.) */
static int reach;
static int scan(cx f, int s, cx *out, int max)
{
    double vals[S_COUNT], p[2][2] = { { 0 } }, v[2][2];         /* each side's last two points */
    int no = 0;
    for(int i = 0; i < S_COUNT; i++) vals[i] = NAN;
    sv = vals;
    v[0][0] = v[1][0] = at(f, s, 0);
    v[0][1] = v[1][1] = NAN;
    if(v[0][0] == 0) out[no++] = c_int(0);
    for(int i = 1; i <= reach && no < max && !stop(); i++)
        for(int k = 0; k < 2 && no < max; k++) {
            double x = sinh(0.004 * i) * (k ? -1 : 1), y = at(f, s, x), root = 0, *P = p[k], *V = v[k];
            bool hit = false;
            if(y == 0) { hit = V[0] != 0; root = x; }
            else if(isfinite(y) && isfinite(V[0]) && V[0] != 0 && (y < 0) != (V[0] < 0)) {
                double a = P[0], b = x;
                hit = true;
                for(int it = 0; it < 80 && hit; it++) {
                    double m = (a + b) / 2, fm = at(f, s, m);
                    if(!isfinite(fm)) hit = false;
                    else if((fm < 0) == (V[0] < 0)) a = m;
                    else b = m;
                }
                root = (a + b) / 2;
                hit = hit && fabs(at(f, s, root)) < 1e-6 * (1 + fabs(V[0]) + fabs(y));      /* not a jump */
            }
            else if(isfinite(y) && isfinite(V[1]) && fabs(V[0]) <= fabs(y) && fabs(V[0]) <= fabs(V[1]) && V[0] != 0) {
                double a = P[1], b = x;
                for(int it = 0; it < 90; it++) {
                    double m1 = a + (b - a) * 0.381966, m2 = a + (b - a) * 0.618034;
                    if(fabs(at(f, s, m1)) < fabs(at(f, s, m2))) b = m2; else a = m1;
                }
                root = (a + b) / 2;
                hit = fabs(at(f, s, root)) < 1e-12 * (1 + fabs(y));
                double q = round(root * 24) / 24;               /* (a touch is found to half the digits) */
                if(hit && fabs(q - root) < 1e-5) root = q;
            }
            if(hit) out[no++] = cas_snap_root(f, s, root);
            P[1] = P[0]; V[1] = V[0];
            P[0] = x; V[0] = y;
        }
    if(no >= max) cut = true;
    for(int k = 0; k < 2 && !cut && !beyond && !stopped; k++) {         /* any further out? */
        double was = v[k][0], x = p[k][0];
        for(int i = 0; i < 100; i++) {
            double y = at(f, s, x *= 1.0471);
            if(isfinite(y) && isfinite(was) && y != 0 && was != 0 && (y < 0) != (was < 0)) beyond = true;
            was = y;
        }
    }
    return no;
}

static int nodes(cx a)
{
    int t = 1;
    for(int i = 0; i < c_n(a); i++) t += nodes(c_arg(a, i));
    return t;
}

/* The unknowns that f does not have as just a number of them (y^2, xy, sin y), a bit each */
static int curved(cx f)
{
    int m = 0;
    for(int j = 0; j < nv; j++) {
        cx c[2];
        if(!c_free_of(f, SYM[j]) && (cas_poly(f, SYM[j], c, 1) != 1 || c_type(c[1]) != C_NUM)) m |= 1 << j;
        cas_error = 0;
    }
    return m;
}

/* Two equations with y^2: one is taken from the other so that y^2 goes (the pair still means the same). Never
   one that brings another square or product in: the two would swap them for ever. */
static bool pair_off(cx *f, int k)
{
    if(pairs >= 40) return false;
    for(int p = 0; p < nv; p++) {
        int j = pref(p);
        cx sq[ME];
        for(int i = 0; i < k; i++) {
            cx c[3];
            sq[i] = !c_free_of(f[i], SYM[j]) && cas_poly(f[i], SYM[j], c, 2) == 2 && c_type(c[2]) == C_NUM ? c[2] : 0;
            cas_error = 0;
        }
        for(int a = 0; a < k; a++)
            for(int i = 0; i < k; i++) {
                if(i == a || !sq[a] || !sq[i]) continue;
                cx h = cas_expand(c_sub(c_mul(sq[a], f[i]), c_mul(sq[i], f[a])));
                if(cas_error) { cas_error = 0; continue; }
                if(curved(h) & ~curved(f[i])) continue;
                f[i] = h;
                pairs++;
                return true;
            }
    }
    return false;
}

/* m equations; left: the unknowns still to find, a bit each */
static void rec(cx const *in, int m, int left);
static int scans;                       /* scans under way: one inside another looks for fewer */

/* Unknown j is e: into the k equations but skip, and on */
static void put_in(cx const *f, int k, int skip, int j, cx e, int left)
{
    cx g[ME];
    int w = 0;
    for(int i = 0; i < k; i++) if(i != skip) g[w++] = cas_subst(f[i], SYM[j], e);
    xpr[j] = e;
    ord[nord++] = j;
    rec(g, w, left & ~(1 << j));
    nord--;
    xpr[j] = 0;
}

static void rec(cx const *in, int m, int left)
{
    cx f[ME];
    int k = 0;
    if(cas_mem_hit || stop()) return;
    if(cas_error) { cas_error = 0; stuck = true; return; }
    for(int i = 0; i < m; i++) {
        cx a = cas_top(in[i]);
        if(cas_error || !a) { cas_error = 0; a = in[i]; }
        a = cas_simplify(a);
        if(cas_error || !a) { cas_error = 0; stuck = true; return; }
        bool letter = false;
        for(int j = 0; j < nv; j++) if(!c_free_of(a, SYM[j])) letter = true;
        if(letter) f[k++] = a;
        else if(!(fabs(cas_eval(a, NULL)) < 1e-9)) return;      /* 0 = 1: nothing this way */
    }
    if(!left) { finish(); return; }
    if(!k) { inf = true; return; }

    /* one with a single unknown: solve it, one that can be solved exactly first (sin x = 0 has no end) */
    for(int t = 0; t < 2 * k; t++) {
        int n = 0, j = 0, i = t % k;
        for(int q = 0; q < nv; q++) if(!c_free_of(f[i], SYM[q])) { n++; j = q; }
        if(n != 1 || (t < k && cas_has_trig(f[i], SYM[j]))) continue;
        cx r[24];
        int nr = 0;
        bool scanned = false;
        cx l = cas_has_trig(f[i], SYM[j]) ? 0 : cas_solve(f[i], SYM[j]);
        if(cas_error || !l) {
            cas_error = 0;
            nr = scan(f[i], SYM[j], r, scans ? 12 : 20);
            scanned = true;
            wide = true;                /* (it does not look past reach) */
        }
        else for(int q = 0; q < c_n(l) && nr < 24; q++) if(c_free_of(c_arg(l, q), S_I)) r[nr++] = c_arg(l, q);
        scans += scanned;
        for(int q = 0; q < nr; q++) put_in(f, k, i, j, r[q], left);
        scans -= scanned;
        return;
    }
    if(k < __builtin_popcount(left)) { stuck = inf = true; return; }

    /* rearrange one: a number in front before a letter, then the shortest */
    int bi = -1, bj = 0, bc = 1 << 30;
    cx coef = 0, rest = 0;
    for(int i = 0; i < k; i++)
        for(int p = 0; p < nv; p++) {
            int j = pref(p);
            if(!(left >> j & 1) || c_free_of(f[i], SYM[j])) continue;
            cx c[2];
            int d = cas_poly(f[i], SYM[j], c, 1);
            cas_error = 0;
            if(d != 1) continue;
            int cost = nodes(c[0]) * 8 + (c_type(c[1]) == C_NUM ? 0 : 2000 + 8 * nodes(c[1])) + p;
            if(cost < bc) { bc = cost; bi = i; bj = j; coef = c[1]; rest = c[0]; }
        }
    if(bi >= 0) {
        put_in(f, k, bi, bj, c_neg(c_div(rest, coef)), left);
        if(c_type(coef) != C_NUM && k < ME) {           /* and where what it is divided by is 0 */
            f[bi] = coef;
            f[k++] = rest;
            rec(f, k, left);
        }
        return;
    }
    if(pair_off(f, k)) { rec(f, k, left); return; }

    /* one of several branches (a circle: +sqrt, -sqrt) */
    for(int i = 0; i < k; i++)
        for(int p = 0; p < nv; p++) {
            int j = pref(p);
            if(!(left >> j & 1) || c_free_of(f[i], SYM[j]) || cas_has_trig(f[i], SYM[j])) continue;
            cx l = cas_solve(f[i], SYM[j]);
            if(cas_error || !l || !c_n(l)) { cas_error = 0; continue; }
            for(int q = 0; q < c_n(l); q++) put_in(f, k, i, j, c_arg(l, q), left);
            return;
        }
    stuck = true;
}

/* The step d from x where the equations are r: (J'J + lam) d = -J'r; false: none */
static bool step(double *x, double const *r, double lam, double *d)
{
    double J[MV][MV], A[MV][MV + 1];    /* (J: an equation a row) */
    int n = nv;
    for(int j = 0; j < n; j++) {
        double h = 1e-6 * (1 + fabs(x[j])), o = x[j];
        for(int i = 0; i < ne; i++) {
            x[j] = o + h;
            double up = val(num[i], x);
            x[j] = o - h;
            J[i][j] = (up - val(num[i], x)) / (2 * h);
        }
        x[j] = o;
    }
    for(int i = 0; i < n; i++) {
        for(int j = 0; j <= n; j++) {
            A[i][j] = 0;
            for(int q = 0; q < ne; q++) A[i][j] += J[q][i] * (j < n ? J[q][j] : -r[q]);
        }
        A[i][i] += lam * (1e-12 + A[i][i]);
    }
    for(int c = 0; c < n; c++) {
        int p = c;
        for(int i = c + 1; i < n; i++) if(fabs(A[i][c]) > fabs(A[p][c])) p = i;
        if(!(fabs(A[p][c]) > 1e-300)) return false;
        for(int q = 0; q <= n; q++) { double t = A[p][q]; A[p][q] = A[c][q]; A[c][q] = t; }
        for(int i = 0; i < n; i++) {
            double m = A[i][c] / A[c][c];
            for(int q = c; q <= n && i != c; q++) A[i][q] -= m * A[c][q];
        }
    }
    for(int j = 0; j < n; j++) d[j] = A[j][n] / A[j][j];
    return true;
}

/* All at once: damped Newton from starts spreading out from 0 */
static void newton(void)
{
    uint32_t rnd = 12345;
    int const was = fresh;
    for(int st = 0; st < 160 && fresh - was < (inf ? 12 : ANY_POINTS); st++) {
        double x[MV], r[MV], sc = 0.5 * pow(1.03, st), lam = 1e-3, e = 0;
        for(int j = 0; j < nv; j++) {
            rnd = rnd * 1103515245u + 12345u;
            x[j] = sc * (((rnd >> 8) & 0xffff) / 32768.0 - 1);
        }
        for(int i = 0; i < ne; i++) { r[i] = val(num[i], x); e += r[i] * r[i]; }
        if(!isfinite(e)) continue;
        for(int it = 0; it < 60 && e != 0 && lam <= 1e12; it++) {
            double y[MV], ry[MV], d[MV], e2 = 0, far = 0;
            if(stop()) return;
            if(!step(x, r, lam, d)) break;
            for(int j = 0; j < nv; j++) { y[j] = x[j] + d[j]; far += fabs(d[j]) / (1 + fabs(x[j])); }
            for(int i = 0; i < ne; i++) { ry[i] = val(num[i], y); e2 += ry[i] * ry[i]; }
            if(!(isfinite(e2) && e2 <= e)) { lam *= 10; continue; }
            memcpy(x, y, sizeof x);
            memcpy(r, ry, sizeof r);
            e = e2;
            lam *= 0.1;
            if(far < 1e-14) break;
        }
        if(!fits(x, 1e-10)) continue;
        cx c[MV];
        double d[MV];
        for(int j = 0; j < nv; j++) {                   /* 1.9999999999 as 2 when 2 fits */
            c[j] = c_flt(d[j] = x[j]);
            for(int q = 1; q <= 12; q++) {
                double p = round(x[j] * q);
                if(fabs(x[j] - p / q) < 1e-7 && fabs(p) < 1e8) { c[j] = c_rat((int64_t)p, q); d[j] = p / q; break; }
            }
        }
        if(!fits(d, 1e-12)) for(int j = 0; j < nv; j++) c[j] = c_flt(d[j] = x[j]);
        point(c, d);
    }
}

/* arcsin, arccos and arctan as k of them: what they give is in the angle unit (cas_trig_radians sees to what
   sin, cos and tan take) */
static cx arcs(cx a, cx k)
{
    int n = c_n(a);
    if(!n) return a;
    cx v[n];
    for(int i = 0; i < n; i++) v[i] = arcs(c_arg(a, i), k);
    if(c_type(a) == C_ADD) return c_sum(v, n);
    if(c_type(a) == C_MUL) return c_prod(v, n);
    if(c_type(a) == C_POW) return c_pow(v[0], v[1]);
    if(c_type(a) != C_FN) return a;
    cx f = c_fn(c_kind(a), v[0]);
    return c_kind(a) >= F_ASIN && c_kind(a) <= F_ATAN ? c_mul(k, f) : f;
}

static bool trig_in(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) <= F_ATAN) return true;
    for(int i = 0; i < c_n(a); i++) if(trig_in(c_arg(a, i))) return true;
    return false;
}

static int search(cx const *eqs, int n, bool numbers, int *bad)
{
    static signed char const others[] = { S_X, 24, 25 };
    cas_mem_hit = 0;
    stuck = inf = wide = stopped = cut = beyond = lost = false;
    nord = points = fresh = pairs = scans = nv = 0;
    ne = n;
    reach = cas_angle_unit ? 2600 : 2000;
    for(int i = 0; i < n; i++) {
        *bad = i;
        if(c_type(eqs[i]) != C_REL || c_kind(eqs[i]) != R_EQ) return ANY_NOTEQ;
        num[i] = cas_subst(c_sub(c_arg(eqs[i], 0), c_arg(eqs[i], 1)), 23, c_sym(S_X));      /* ALPHA X: the same as x */
    }
    *bad = -1;
    for(int q = 0; q < 3 + S_PI; q++) {
        int s = q < 3 ? others[q] : q - 3;
        bool in = false;
        if(q >= 3 && (s == S_X || s == 24 || s == 25)) continue;
        for(int i = 0; i < n; i++) if(!c_free_of(num[i], s)) in = true;
        if(!in) continue;
        if(nv == n) return ANY_LETTER;
        SYM[nv++] = s;
    }
    cas_any_n = nv;
    bool trig = false;
    for(int i = 0; i < n; i++) {
        if(trig_in(num[i])) trig = true;
        num[i] = cas_trig_radians(num[i]);
        if(cas_angle_unit) num[i] = arcs(num[i], c_div(cas_trig_half(), c_sym(S_PI)));
    }
    memset(xpr, 0, sizeof xpr);
    cas_angle_unit = 0;                 /* (from here on they are in radians: sin(pi x/180) in Degree) */
    if(!nv) return fits(NULL, 1e-9) ? ANY_INFINITE : ANY_NONE;
    if(numbers) stuck = true;
    else rec(num, n, (1 << nv) - 1);
    cas_error = 0;
    if(stopped) return ANY_STOPPED;
    if(cas_mem_hit) return ANY_MEMORY;  /* the caller empties the arena and asks for numbers only */
    if(stuck) {
        int was = fresh;
        newton();
        if(stopped) return ANY_STOPPED;
        if(fresh - was < 12) inf = false;       /* a whole curve of points gives a new one from every start */
    }
    if(inf) return ANY_INFINITE;
    if(!points) return stuck || wide ? ANY_NOTFOUND : ANY_NONE;
    /* sin x = 0 with cos x = x + 1: the scan was full, but few of its points fit */
    cas_any_more = lost || ((cut || stuck) && trig && points >= ANY_SHOWN) || (beyond && trig && !cut) ? ANY_MORE
                 : cut || beyond || stuck ? ANY_MAYBE : ANY_ALL;
    return ANY_FOUND;
}

int cas_any(cx const *eqs, int n, cx out[][ANY_MAX], int *np, bool numbers, int *bad)
{
    int unit = cas_angle_unit;
    cas_any_n = 0;
    cas_any_more = ANY_ALL;
    int r = search(eqs, n, numbers, bad);
    cas_angle_unit = unit;
    *np = 0;
    if(r != ANY_FOUND) return r;
    *np = cas_any_more == ANY_MORE && points > ANY_SHOWN ? ANY_SHOWN : points;
    /* a sine left in an answer would read sin(17pi/180) in Degree: its value */
    for(int k = 0; k < *np; k++)
        for(int j = 0; j < nv; j++) out[k][j] = unit && trig_in(best[k][j]) ? c_flt(seen[k][j]) : best[k][j];
    return r;
}
