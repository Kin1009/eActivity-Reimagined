/* CG100+ (V200G3D): 3D Graph: the rows worked out as points on their grids (g3d_in.h has the way to the picture).

   g3_points_open() reads the rows, g3_points_step() works out one row of points (or of edges) at a time, so whoever calls it
   can show how far it is, look at the keys, or draw what there is. The calculator has no floating point unit: a template is
   whole numbers but for its few sines, and an expression's parts with only one letter are worked out once (ev_grid).
   Trace and the numbers a student reads never come from here: g3_at() works them out in full, with the evaluator. */
#include "g3d_in.h"
#include "theme.h"
#include "elog.h"
#include "parts.h"

patch_t *g3_pa;
int g3_npa;
loose_t *g3_loose;
int g3_nloose;
static int caploose;

static double shape[G3_N][6];
static int err_hit;
static char *rowtext[G3_N][3];             /* the formulas as the evaluator reads them, while the app is open */
static ev_grid_t *fx[G3_N][3];             /* ... and read once, for the points (NULL: only the evaluator can) */

//--- one point ------------------------------------------------------------------------------

static void set_letter(int v, double d)
{
    value_t *x = &ev_vars[v];
    x->d = d; x->exact = false; x->n = 0; x->im = 0;
}
static bool value(char const *t, double *r)
{
    bool ok = ev_value(t, r) && isfinite(*r);
    if(!ok && (ev_value_err == EV_SYNTAX || ev_value_err == EV_ARG)) err_hit = ev_value_err;
    return ok;
}
/* expression k of row i at the letters' values */
static bool expr_at(int i, int k, double u, double v, bool quick, double *r)
{
    if(quick && fx[i][k]) { *r = ev_grid_point(fx[i][k], u, v); return !isnan(*r); }
    int t = g3_fn[i].type, l = t == G3_PARAM ? 18 : 23;         /* S and T, or X and Y */
    set_letter(l, u);
    if(t == G3_Z || t == G3_PARAM) set_letter(l + 1, v);
    return value(rowtext[i][k], r);
}
/* the last angles' cosines and sines: a rim asks for the same few again and again */
static void turn(double a, double *c, double *s)
{
    static struct { double a, c, s; } kept[4];
    static int next;
    for(int k = 0; k < 4; k++) if(kept[k].a == a && kept[k].c) { *c = kept[k].c; *s = kept[k].s; return; }
    next = (next + 1) & 3;
    kept[next].a = a;
    *c = kept[next].c = cos(a); *s = kept[next].s = sin(a);
}
static bool at(int i, double u, double v, bool quick, double o[3])
{
    g3fn_t const *f = &g3_fn[i];
    double const *q = shape[i];
    double r, c, s;
    switch(f->type) {
    case G3_Z:
        o[0] = u; o[1] = v;
        return expr_at(i, 0, u, v, quick, &o[2]);
    case G3_PARAM:
        for(int k = 0; k < 3; k++) if(!expr_at(i, k, u, v, quick, &o[k])) return false;
        return true;
    case G3_XROT: case G3_YROT:
        if(!expr_at(i, 0, u, 0, quick, &r)) return false;
        turn(v, &c, &s);
        if(f->type == G3_XROT) { o[0] = u; o[1] = r * c; o[2] = r * s; }
        else { o[0] = u * c; o[1] = r; o[2] = u * s; }
        return true;
    case G3_LINE:
        for(int k = 0; k < 3; k++) o[k] = q[k] + u * q[3 + k];
        return true;
    case G3_PLANE:
        if(q[2] != 0) { o[0] = u; o[1] = v; o[2] = -(q[0] * u + q[1] * v + q[3]) / q[2]; }
        else if(q[1] != 0) { o[0] = u; o[2] = v; o[1] = -(q[0] * u + q[3]) / q[1]; }
        else { o[1] = u; o[2] = v; o[0] = -q[3] / q[0]; }
        return true;
    case G3_SPHERE:
        o[0] = q[0] + q[3] * sin(u) * cos(v); o[1] = q[1] + q[3] * sin(u) * sin(v); o[2] = q[2] + q[3] * cos(u);
        return true;
    case G3_CYL:
        o[0] = q[3] + q[0] * sin(v); o[1] = q[4] + q[0] * cos(v); o[2] = u;
        return true;
    default:
        r = q[0] * (q[2] - u) / (q[2] - q[1]);
        o[0] = q[3] + r * cos(v); o[1] = q[4] + r * sin(v); o[2] = u;
        return true;
    }
}
bool g3_at(int i, double u, double v, double o[3]) { return at(i, u, v, false, o); }

//--- a row's grid ---------------------------------------------------------------------------

/* the ends of an object's two ways, and how many steps the View Window's grids give them */
static void ways(int i, double r[4], int n[2])
{
    int t = g3_fn[i].type, a = VX0, b = VY0;
    double const *q = shape[i];
    n[0] = (int)g3_vw[VXG] - 1; n[1] = (int)g3_vw[VYG] - 1;
    if(t == G3_PARAM) { a = VS0; b = VT0; n[0] = (int)g3_vw[VSG] - 1; n[1] = (int)g3_vw[VTG] - 1; }
    r[0] = g3_vw[a]; r[1] = g3_vw[a + 1]; r[2] = g3_vw[b]; r[3] = g3_vw[b + 1];
    if(t == G3_PLANE && q[2] == 0) {
        if(q[1] == 0) { r[0] = r[2]; r[1] = r[3]; }
        r[2] = g3_vw[VZ0]; r[3] = g3_vw[VZ1];
    }
    if(t == G3_XROT || t == G3_YROT || t >= G3_SPHERE) { r[2] = -M_PI; r[3] = M_PI; }
    if(t == G3_SPHERE) { r[0] = 0; r[1] = M_PI; }
    if(t >= G3_CYL) { r[0] = q[1]; r[1] = q[2]; }
    if(t == G3_LINE) {          /* from face to face */
        double t0 = -1e300, t1 = 1e300;
        for(int k = 0; k < 3; k++) {
            if(q[3 + k] == 0) { if(q[k] < g3_lo(k) || q[k] > g3_hi(k)) { t0 = 0; t1 = 0; break; } continue; }
            double x = (g3_lo(k) - q[k]) / q[3 + k], y = (g3_hi(k) - q[k]) / q[3 + k];
            t0 = fmax(t0, fmin(x, y)); t1 = fmin(t1, fmax(x, y));
        }
        if(t1 < t0) t0 = t1 = 0;
        r[0] = t0; r[1] = t1; n[0] = (int)g3_vw[VXG] - 1; n[1] = 0;
    }
}
int g3_grid_steps(int i, bool second) { double r[4]; int n[2]; ways(i, r, n); return n[second]; }
void g3_grid_at(int i, int a, int b, double *u, double *v)
{
    double r[4];
    int n[2];
    ways(i, r, n);
    *u = r[0] + (r[1] - r[0]) * a / n[0];
    *v = n[1] ? r[2] + (r[3] - r[2]) * b / n[1] : 0;
}

int g3_part_count(int t) { return t == G3_PARAM ? 3 : t >= G3_Z && t <= G3_YROT ? 1 : 0; }


//--- the box's units ------------------------------------------------------------------------

static double nk[3], no[3];             /* a coordinate times nk and no added: ONE at the box's face */
static void units(void)
{
    for(int a = 0; a < 3; a++) {
        double lo = g3_lo(a), hi = g3_hi(a);
        nk[a] = 2 * ONE / (hi - lo); no[a] = -(lo + hi) / (hi - lo) * ONE;
    }
}
int32_t g3_norm(int a, double v)
{
    double lo = g3_lo(a), hi = g3_hi(a), t = (2 * v - lo - hi) / (hi - lo);
    return t > 16 ? 16 * ONE : t < -16 ? -16 * ONE : (int32_t)lround(t * ONE);
}
/* x as a whole number, -16 ONE..16 ONE, from its bits (the C library's way takes ten times as long); false: none */
static inline __attribute__((always_inline)) bool whole(double x, int32_t *o)
{
    union { double d; uint64_t u; } v = { x };
    uint32_t hi = v.u >> 32;
    int e = (int)(hi >> 20 & 0x7ff) - 1023;
    int32_t m;
    if(e < -1) m = 0;
    else if(e >= 20) { if(e == 1024) return false; m = 16 * ONE; }
    else m = (int32_t)(((((hi & 0xfffff) | 0x100000) << 10 | (uint32_t)v.u >> 22) >> (29 - e)) + 1) >> 1;
    *o = hi >> 31 ? -m : m;
    return true;
}
static inline int32_t box16(int32_t v) { return v > 16 * ONE ? 16 * ONE : v < -16 * ONE ? -16 * ONE : v; }
static bool point(int i, double u, double v, p3_t *p)
{
    double o[3];
    if(!at(i, u, v, true, o)) return false;
    for(int a = 0; a < 3; a++) if(!whole(o[a] * nk[a] + no[a], &p->c[a])) return false;
    return true;
}

//--- the patches ----------------------------------------------------------------------------

/* what is only needed while a patch is worked out */
typedef struct {
    double *U, *V;                      /* the letters' values at its points */
    double *row[3];                     /* an expression's values along a row */
    int32_t *cs, *sn;                   /* the cosines and sines of V, 1 = 2^30 (what is turned about an axis) */
    uint16_t *cut;                      /* where the domain ends between two points, in 8192nds (0xffff: not known yet) */
    bool slow;                          /* the mesh's corners first (G3_ROUGH), the points between them later */
    bool one;                           /* its points come one by one from the evaluator */
    int us;                             /* what one takes, in thousandths of a ms: a guess, then as measured: */
    int took, points;                   /* the time so far (thousandths too), and what came in it */
    int rims;                           /* its cells at the edge of the domain (-1: not counted yet) */
    int rims_took, rims_done;
} work_t;
static work_t *wk;                      /* a patch each, until the last stage is done */
#define SLOW_MS 700                     /* a surface whose points take longer comes in two goes */
/* one of a slow surface's first points along a way of n, by steps of s? The last always is */
static bool rough(int a, int s, int n) { return a % s == 0 || a == n - 1; }

static uint16_t mix(uint16_t c, uint16_t d, int a)      /* a of d, in 32nds */
{
    int r = c >> 11, g = c >> 5 & 63, b = c & 31;
    r += ((d >> 11) - r) * a / 32; g += ((d >> 5 & 63) - g) * a / 32; b += ((d & 31) - b) * a / 32;
    return r << 11 | g << 5 | b;
}
static uint16_t colour(int c) { return c ? popup_colours[c % POPUP_COLOURS] : g3_ink; }

static patch_t *patch(int obj, int flags, int cu, int cv, bool flat_u, bool flat_v)
{
    if(g3_npa == G3_MAXP) return NULL;
    patch_t *q = &g3_pa[g3_npa];
    memset(q, 0, sizeof *q);
    q->flags = flags; q->obj = obj;
    q->su = flat_u ? 1 : (cu + 39) / cu; q->sv = flat_v ? 1 : (cv + 39) / cv;
    if(cu > 24 && cu < 40) q->su = 1;           /* (memory: no more than about 50 steps) */
    if(cv > 24 && cv < 40) q->sv = 1;
    q->nu = cu * q->su + 1; q->nv = cv * q->sv + 1;
    q->ru = q->su * (cu < 16 ? 1 : 2); q->rv = q->sv * (cv < 16 ? 1 : 2);
    g3fn_t const *f = &g3_fn[obj];
    q->line = colour(f->line);
    q->edge = f->area ? ~popup_colours[f->area % POPUP_COLOURS] : 0xffe0;       /* (measured: yellow for blue, cyan for red) */
    int n = q->nu * q->nv;
    /* one block: the points, their places, their sides, the colours, the poles */
    uint8_t *m = calloc(1, n * (sizeof(p3_t) + sizeof(s3_t) + 4 + 3) + 2 * cu);
    if(!m) { err_hit = EV_MEMORY; return NULL; }
    q->p = (p3_t *)m; m += n * sizeof(p3_t);
    q->s = (s3_t *)m; m += n * sizeof(s3_t);
    q->J = (int32_t *)m; m += n * 4;
    q->fill = (uint16_t *)m; m += 2 * cu;
    q->brk = m; q->top = m + n; q->end = m + 2 * n;
    for(int k = 0; k < n; k++) q->s[k].code = BAD;
    /* (measured: the area colour, whiter by an equal step each cell, up to three fifths) */
    for(int k = 0; k < cu; k++) q->fill[k] = mix(colour(f->area), OS_WHITE, 20 * (2 * k + 1) / (2 * cu));
    memset(&wk[g3_npa], 0, sizeof *wk);
    g3_npa++;
    return q;
}

/* the patch's letters' values, and the cosines and sines of what is turned */
static bool letters(patch_t const *q, work_t *w, double const r[4])
{
    int t = g3_fn[q->obj].type, nu = q->nu, nv = q->nv;
    bool round_ = q->flags & P_WRAP;
    w->U = malloc((nu + 4 * nv) * sizeof(double) + (round_ ? 2 * nv * sizeof(int32_t) : 0));
    if(!w->U) return false;
    w->V = w->U + nu;
    for(int k = 0; k < 3; k++) w->row[k] = w->V + (k + 1) * nv;
    for(int a = 0; a < nu; a++) w->U[a] = r[0] + (r[1] - r[0]) * a / (nu - 1);
    for(int a = 0; a < nv; a++) w->V[a] = r[2] + (r[3] - r[2]) * a / (nv - 1);
    if(q->end_) w->U[0] = w->U[1] = r[q->end_ - 1];
    if(t == G3_LINE) { w->V[0] = r[0]; w->V[1] = r[1]; }
    if(!round_) return true;
    w->cs = (int32_t *)(w->V + 4 * nv); w->sn = w->cs + nv;
    /* the angle goes from -pi to pi: a half is enough, a step at a time */
    double d = 2 * M_PI / (nv - 1), cd = cos(d), sd = sin(d), c = 1, s = 0;
    int m = (nv - 1) / 2;
    if((nv - 1) & 1) { c = cos(d / 2); s = sin(d / 2); }
    for(int k = 0; m + k < nv; k++) {
        int hi = nv - 1 - (nv - 1) / 2 + k, lo = m - k;
        if(hi >= nv) break;
        w->cs[hi] = w->cs[lo] = (int32_t)(c * (1 << 30));
        w->sn[hi] = (int32_t)(s * (1 << 30)); w->sn[lo] = -w->sn[hi];
        double c2 = c * cd - s * sd;
        s = s * cd + c * sd; c = c2;
    }
    return true;
}

static bool uses(int i, char const *letters_)
{
    for(int k = 0; k < 3; k++) if(rowtext[i][k] && strpbrk(rowtext[i][k], letters_)) return true;
    return false;
}

/* the patches of row i: one, a cylinder's three */
static void row_patches(int i)
{
    g3fn_t const *f = &g3_fn[i];
    int t = f->type, n[2], first = g3_npa;
    double r[4];
    for(int k = 0; k < g3_part_count(t); k++) {
        char a[256];
        m2_to_ascii(f->e[k], a, sizeof a);
        rowtext[i][k] = strdup(a);
        if(!rowtext[i][k]) { err_hit = EV_MEMORY; return; }
    }
    ways(i, r, n);
    if(t == G3_LINE) { if(r[0] < r[1]) patch(i, P_FLAT | P_CURVE | P_THICK, 1, 1, true, true); }
    else if(t == G3_PARAM && (!uses(i, "S") || !uses(i, "T"))) {            /* a curve (measured: one pixel wide) */
        bool s = uses(i, "S");
        if(s) { r[2] = r[0]; r[3] = r[1]; }
        patch(i, P_CURVE | (s ? 0 : P_ALONG_T), 1, n[s ? 0 : 1], true, false);
    }
    else patch(i, t == G3_PLANE ? P_FLAT : t >= G3_SPHERE || t == G3_XROT || t == G3_YROT ? P_WRAP : 0,
               n[0], n[1], t == G3_PLANE || t >= G3_CYL, t == G3_PLANE);
    if(t == G3_YROT && first < g3_npa && r[0] < 0 && r[1] > 0) g3_pa[first].flags |= P_TWICE;
    if(t == G3_CYL) for(int k = 0; k < 2; k++) {            /* its two ends: spokes (measured) */
        patch_t *q = patch(i, P_WRAP | P_FLAT, 1, n[1], true, false);
        if(q) { q->end_ = k + 1; q->fill[0] = g3_pa[first].fill[k ? n[0] - 1 : 0]; }
    }
    for(int k = first; k < g3_npa && !err_hit; k++) {
        patch_t *q = &g3_pa[k];
        work_t *w = &wk[k];
        if(!letters(q, w, r)) { err_hit = EV_MEMORY; return; }
        w->us = 3;
        w->rims = t >= G3_LINE || q->flags & P_CURVE ? 0 : -1;
        if(t >= G3_LINE) continue;
        /* its expressions read once; one that can't be: every point by the evaluator. A few tried for their time */
        bool turned = t == G3_XROT || t == G3_YROT;
        for(int m = 0; m < g3_part_count(t); m++) {
            int l = t == G3_PARAM ? 18 : 23;
            if(q->flags & P_CURVE) fx[i][m] = q->flags & P_ALONG_T ? ev_grid_open(rowtext[i][m], l, l + 1, w->V, q->nv) : ev_grid_open(rowtext[i][m], l + 1, l, w->V, q->nv);
            else fx[i][m] = turned ? ev_grid_open(rowtext[i][m], l, -1, w->V, 1) : ev_grid_open(rowtext[i][m], l, l + 1, w->V, q->nv);
            if(!fx[i][m]) w->one = true;
        }
        {
            double o[3];
            uint32_t t0 = cg_us(), t1;
            int tries = 0;
            do {
                at(i, w->U[(q->nu / 3 + 5 * tries) % q->nu], w->V[(q->nv / 3 + 7 * tries) % q->nv], true, o);
                tries++;
            } while((t1 = cg_us()) - t0 < 4000 && tries < 30 && !err_hit && !work_stop());
            w->us = (int)(t1 - t0) / tries + 10;
            if(turned) { w->one = false; w->us = w->us / q->nv + 3; }           /* (one radius a row) */
            else if(q->flags & P_CURVE) { if(w->one) for(int m = 0; m < 3; m++) { ev_grid_close(fx[i][m]); fx[i][m] = NULL; } }
            else w->slow = q->nu * q->nv * (w->us / 10) / 100 > SLOW_MS;
            if(t == G3_Z && !w->one && w->us > 60) {    /* (in a row a point can be far quicker: one letter's part is worked out once) */
                t0 = cg_us();
                ev_grid_row(fx[i][0], w->U[q->nu / 3], w->row[2]);
                w->us = (int)(cg_us() - t0) / q->nv + 10;
                w->slow = q->nu * q->nv * (w->us / 10) / 100 > SLOW_MS;
            }
        }
    }
}

//--- one row of points ------------------------------------------------------------------------

/* whole numbers along a row: base + step x b, 65536ths */
static void line_row(p3_t *p, int nv, int a, double base, double step)
{
    double lim = 1e12;
    base = base * 65536 + 32768; step *= 65536;
    if(!(fabs(base) < lim && fabs(step) < lim / 64)) { for(int b = 0; b < nv; b++) { double v = (base + step * b) / 65536; p[b].c[a] = v > 16 * ONE ? 16 * ONE : v < -16 * ONE ? -16 * ONE : (int32_t)v; } return; }
    int64_t v = (int64_t)base, d = (int64_t)step;
    for(int b = 0; b < nv; b++, v += d) p[b].c[a] = v >> 16 > 16 * ONE ? 16 * ONE : v >> 16 < -16 * ONE ? -16 * ONE : (int32_t)(v >> 16);
}
/* ... middle + radius x table[b] */
static void round_row(p3_t *p, int nv, int a, double middle, double radius, int32_t const *table)
{
    double m = middle * nk[a] + no[a], r = radius * nk[a];
    if(!(fabs(m) < 1e9 && fabs(r) < 1e9)) {          /* (a circle far larger than the box) */
        for(int b = 0; b < nv; b++) if(!whole(m + r * table[b] / (1 << 30), &p[b].c[a])) p[b].c[a] = 0;
        return;
    }
    int32_t c = (int32_t)(m * 2), l = (int32_t)(r * 2);          /* (halves: two roundings add up to less than one) */
    for(int b = 0; b < nv; b++) p[b].c[a] = box16((c + (int32_t)(((int64_t)l * table[b]) >> 30) + 1) >> 1);
}
static void all_row(p3_t *p, int nv, int a, double v)
{
    int32_t c;
    if(!whole(v * nk[a] + no[a], &c)) c = 0;
    for(int b = 0; b < nv; b++) p[b].c[a] = c;
}

/* row a of patch k: every point (only: every only-th, a slow expression's rough stage; skip: those are there already) */
static void sample_row(int k, int a, int only, int skip)
{
    patch_t *q = &g3_pa[k];
    work_t const *w = &wk[k];
    int i = q->obj, t = g3_fn[i].type, nv = q->nv;
    double const *f = shape[i];
    p3_t *p = &q->p[a * nv];
    s3_t *s = &q->s[a * nv];
    double u = w->U[a], r;
    if(w->one || only > 1 || skip) {
        bool curve = q->flags & P_CURVE;
        if(curve && a) { memcpy(p, q->p, nv * sizeof *p); for(int b = 0; b < nv; b++) s[b].code = q->s[b].code; return; }
        for(int b = 0; b < nv && !err_hit; b++) {
            if(only > 1 && !rough(b, only, nv)) continue;
            if(skip && rough(b, skip, nv)) continue;
            if(work_stop()) { err_hit = EV_STOP; return; }
            double x = curve ? q->flags & P_ALONG_T ? 0 : w->V[b] : u, y = curve && !(q->flags & P_ALONG_T) ? 0 : w->V[b];
            s[b].code = point(i, x, y, &p[b]) ? 0 : BAD;
        }
        return;
    }
    for(int b = 0; b < nv; b++) s[b].code = 0;
    if(q->flags & P_CURVE && t == G3_PARAM) {
        if(a) { memcpy(p, q->p, nv * sizeof *p); for(int b = 0; b < nv; b++) s[b].code = q->s[b].code; return; }
        u = 0;
    }
    switch(t) {
    case G3_Z: case G3_PARAM:
        if(t == G3_Z) { all_row(p, nv, 0, u); line_row(p, nv, 1, w->V[0] * nk[1] + no[1], (w->V[1] - w->V[0]) * nk[1]); }
        for(int m = t == G3_Z ? 2 : 0; m < 3; m++) {
            double *o = w->row[m];
            ev_grid_row(fx[i][t == G3_Z ? 0 : m], u, o);
            for(int b = 0; b < nv; b++) if(!whole(o[b] * nk[m] + no[m], &p[b].c[m])) s[b].code = BAD;
        }
        return;
    case G3_XROT: case G3_YROT:
        if(!expr_at(i, 0, u, 0, true, &r)) { for(int b = 0; b < nv; b++) s[b].code = BAD; return; }
        if(t == G3_XROT) { all_row(p, nv, 0, u); round_row(p, nv, 1, 0, r, w->cs); round_row(p, nv, 2, 0, r, w->sn); }
        else { round_row(p, nv, 0, 0, u, w->cs); all_row(p, nv, 1, r); round_row(p, nv, 2, 0, u, w->sn); }
        return;
    case G3_LINE:
        for(int b = 0; b < nv; b++) point(i, w->V[b], 0, &p[b]);
        return;
    case G3_PLANE: {
        double d = (w->V[nv - 1] - w->V[0]) / (nv - 1), v0 = w->V[0];
        int up = f[2] != 0 ? 2 : f[1] != 0 ? 1 : 0, x = up ? 0 : 1, y = up == 2 ? 1 : 2;       /* the axis it is a function along */
        all_row(p, nv, x, u);
        line_row(p, nv, y, v0 * nk[y] + no[y], d * nk[y]);
        if(up == 2) line_row(p, nv, 2, -(f[0] * u + f[1] * v0 + f[3]) / f[2] * nk[2] + no[2], -f[1] * d / f[2] * nk[2]);
        else all_row(p, nv, up, up ? -(f[0] * u + f[3]) / f[1] : -f[3] / f[0]);
        return; }
    case G3_SPHERE:
        r = f[3] * sin(u);
        round_row(p, nv, 0, f[0], r, w->cs); round_row(p, nv, 1, f[1], r, w->sn);
        all_row(p, nv, 2, f[2] + f[3] * cos(u));
        return;
    case G3_CYL:
        r = q->end_ && !a ? 0 : f[0];           /* (an end: from the middle out) */
        round_row(p, nv, 0, f[3], r, w->sn); round_row(p, nv, 1, f[4], r, w->cs);
        all_row(p, nv, 2, u);
        return;
    default:
        r = f[0] * (f[2] - u) / (f[2] - f[1]);
        round_row(p, nv, 0, f[3], r, w->cs); round_row(p, nv, 1, f[4], r, w->sn);
        all_row(p, nv, 2, u);
    }
}

//--- the edge of the domain ----------------------------------------------------------------------

static loose_t *new_loose(void)
{
    if(g3_nloose == caploose) {
        loose_t *l = realloc(g3_loose, (caploose + 64) * sizeof *l);
        if(!l) return NULL;
        g3_loose = l; caploose += 64;
    }
    return &g3_loose[g3_nloose++];
}

/* between a point with a value (a) and one with none (b); two cells share that side: *kept is its answer */
static void find_edge(int o, double const a[2], double const b[2], uint16_t *kept, double out[2])
{
    if(*kept == 0xffff) {
        int t = 0;
        for(int s = 4096; s; s >>= 1) {
            double w = (t + s) * (1 / 8192.), r[3];
            if(at(o, a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w, true, r)) t += s;
        }
        *kept = t;
    }
    for(int k = 0; k < 2; k++) out[k] = a[k] + (b[k] - a[k]) * (*kept * (1 / 8192.));
}
/* from the side a-b, which has values, to the edge c-d (a to c, b to d): the steps get shorter towards the edge,
   where a root's surface is steepest */
static void strip(int pi, int cell, int mesh, double const *a, double const *b, double const *c, double const *d)
{
    loose_t *l = new_loose();
    if(!l) return;
    l->p = pi; l->cell = cell; l->mesh = mesh;
    double out[2], in[2];
    for(int s = 0; s < LU; s++) {
        double t = (double)s / (LU - 1);
        for(int k = 0; k < 2; k++) { in[k] = a[k] + (b[k] - a[k]) * t; out[k] = c[k] + (d[k] - c[k]) * t; }
        for(int j = 0; j < LV; j++) {
            double w = 1 - (double)j / (LV - 1);
            w = 1 - w * w;
            p3_t *p = &l->g[s][j];
            if(!point(g3_pa[pi].obj, in[0] + (out[0] - in[0]) * w, in[1] + (out[1] - in[1]) * w, p)) {
                if(j) *p = p[-1];
                else if(s) *p = l->g[s - 1][j];
                else { g3_nloose--; return; }
            }
        }
    }
}


/* cell i, j of patch pi, some of whose corners have no value (bad: which) */
static void rim(int pi, int i, int j, int bad)
{
    patch_t const *q = &g3_pa[pi];
    work_t const *w = &wk[pi];
    double const *U = w->U, *V = w->V;
    int nv = q->nv, id = i * nv + j, n = 4 - __builtin_popcount(bad);
    double P[4][2] = { { U[i], V[j] }, { U[i + 1], V[j] }, { U[i + 1], V[j + 1] }, { U[i], V[j + 1] } };
    /* each side's place in the list: along the first way 2 x, along the second 2 x + 1 */
    uint16_t *side[4] = { &w->cut[2 * id], &w->cut[2 * (id + nv) + 1], &w->cut[2 * (id + 1)], &w->cut[2 * id + 1] };
    /* turn the cell so that its first corner has a value and the one before it has none */
    int k0 = 0;
    while((bad >> k0 & 1) || !(bad >> ((k0 + 3) & 3) & 1)) k0++;
    int run = 0;
    while(!(bad >> ((k0 + run) & 3) & 1)) run++;
    #define C(k) P[(k0 + (k)) & 3]
    #define SIDE_(k) side[(k0 + (k)) & 3]            /* from corner k to the next */
    double e0[2], e1[2];
    find_edge(q->obj, C(0), C(3), SIDE_(3), e0);
    find_edge(q->obj, C(run - 1), C(run), SIDE_(run - 1), e1);
    int m = i / q->su;
    /* which of its sides are lines of the mesh: 1 the way to e0, 2 to e1 */
    int side0 = (k0 + 3) & 3, side1 = (k0 + run - 1) & 3, mesh = 0;
    #define ON_MESH(s) ((s) & 1 ? (i + ((s) == 1)) % q->su == 0 : (j + ((s) == 2)) % q->sv == 0)
    if(ON_MESH(side0)) mesh |= 1;
    if(ON_MESH(side1)) mesh |= 2;
    if(run == 3) strip(pi, m, 4, C(0), C(0), C(1), C(2));          /* (a whole triangle: no rim) */
    strip(pi, m, mesh, C(0), C(run - 1), e0, e1);
    if(n - run == 1) {            /* two corners across from each other */
        find_edge(q->obj, C(2), C(1), SIDE_(1), e0);
        find_edge(q->obj, C(2), C(3), SIDE_(2), e1);
        strip(pi, m, 0, C(2), C(2), e0, e1);
    }
}
/* a pole between two points of cell id: from over the box to under it, and no value near the middle on the way */
static bool pole(patch_t const *q, work_t const *w, int i, int j)
{
    int nv = q->nv, id = i * nv + j, at4[4] = { id, id + nv, id + nv + 1, id + 1 };
    double P[4][2] = { { w->U[i], w->V[j] }, { w->U[i + 1], w->V[j] }, { w->U[i + 1], w->V[j + 1] }, { w->U[i], w->V[j + 1] } };
    for(int k = 0; k < 4; k++) {
        int32_t a = q->p[at4[k]].c[2], b = q->p[at4[(k + 1) & 3]].c[2];
        if(!((a > ONE && b < -ONE) || (a < -ONE && b > ONE))) continue;
        double A[2] = { P[k][0], P[k][1] }, B[2] = { P[(k + 1) & 3][0], P[(k + 1) & 3][1] };
        bool open = true;
        for(int t = 0; t < 8 && open; t++) {
            double M[2] = { (A[0] + B[0]) / 2, (A[1] + B[1]) / 2 };
            p3_t m;
            if(!point(q->obj, M[0], M[1], &m)) break;
            if(m.c[2] >= -ONE && m.c[2] <= ONE) open = false;
            else if((m.c[2] > 0) == (a > 0)) { A[0] = M[0]; A[1] = M[1]; }
            else { B[0] = M[0]; B[1] = M[1]; }
        }
        if(open) return true;
    }
    return false;
}
/* the cells between rows i and i + 1 of patch pi; count: only how many there are at the domain's edge */
static int edge_row(int pi, int i, bool count)
{
    patch_t *q = &g3_pa[pi];
    int nv = q->nv, rims = 0;
    s3_t const *s = &q->s[i * nv], *t = s + nv;
    p3_t const *p = &q->p[i * nv];
    for(int j = 0; j < nv - 1; j++) {
        int bad = (s[j].code & BAD ? 1 : 0) | (t[j].code & BAD ? 2 : 0) | (t[j + 1].code & BAD ? 4 : 0) | (s[j + 1].code & BAD ? 8 : 0);
        if(bad == 15) continue;
        if(bad) { rims++; if(!count) rim(pi, i, j, bad); continue; }
        if(count || q->flags) continue;
        int32_t const z[4] = { p[j].c[2], p[j + 1].c[2], p[j + nv].c[2], p[j + nv + 1].c[2] };
        bool over = z[0] > ONE || z[1] > ONE || z[2] > ONE || z[3] > ONE, under = z[0] < -ONE || z[1] < -ONE || z[2] < -ONE || z[3] < -ONE;
        if(over && under) q->brk[i * nv + j] = pole(q, &wk[pi], i, j);
    }
    return rims;
}

//--- the stages ------------------------------------------------------------------------------------

static int stage, at_patch, at_row;     /* the stage under way, and the row that is next in it */
static value_t *keep_letters(void) { return &gt_vars_spare[0]; }
static uint8_t const used[4] = { 18, 19, 23, 24 };

int g3_points_stage(void) { return stage; }
bool g3_points_slow(void)
{
    for(int k = 0; wk && k < g3_npa; k++) if(wk[k].slow) return true;
    return false;
}

static void free_work(void)
{
    for(int k = 0; wk && k < G3_MAXP; k++) { free(wk[k].U); free(wk[k].cut); }
    free(wk);
    wk = NULL;
    for(int i = 0; i < G3_N; i++) for(int k = 0; k < 3; k++) { ev_grid_close(fx[i][k]); fx[i][k] = NULL; }
}
void g3_free(void)
{
    free_work();
    for(int k = 0; k < g3_npa; k++) free(g3_pa[k].p);
    free(g3_pa); free(g3_loose);
    g3_pa = NULL;
    for(int i = 0; i < G3_N; i++) for(int k = 0; k < 3; k++) { free(rowtext[i][k]); rowtext[i][k] = NULL; }
    g3_npa = g3_nloose = caploose = 0;
    g3_loose = NULL;
    stage = G3_NONE_YET;
    g3_draw_free();
}

int g3_points_open(void)
{
    g3_free();
    err_hit = 0;
    parts_make_room(1024 * 1024);       /* (the points, the cells and the picture's rows) */
    wk = calloc(G3_MAXP, sizeof *wk);
    g3_pa = calloc(G3_MAXP, sizeof *g3_pa);
    if(!wk || !g3_pa) { g3_free(); return EV_MEMORY; }
    units();
    value_t *keep = keep_letters();
    for(int k = 0; k < 4; k++) keep[k] = ev_vars[used[k]];
    for(int i = 0; i < G3_N && !err_hit; i++)
        if(g3_is_on(i) && (g3_fn[i].type < G3_LINE || g3_shape(&g3_fn[i], shape[i]))) row_patches(i);
    for(int k = 0; k < 4; k++) ev_vars[used[k]] = keep[k];
    if(err_hit) { int e = err_hit; g3_free(); return e; }
    at_patch = at_row = 0;
    stage = g3_npa ? g3_points_slow() ? G3_ROUGH : G3_POINTS : G3_DONE;
    return 0;
}

/* how many points stage st works out in a row of patch k (an estimate for the edges) */
static int row_points(int k, int st, int a)
{
    patch_t const *q = &g3_pa[k];
    if(q->flags & P_CURVE && a) return 0;
    if(!wk[k].slow) return st == (g3_points_slow() ? G3_ROUGH : G3_POINTS) ? q->nv : 0;
    int n = (q->nv - 1 + q->rv - 1) / q->rv + 1;
    bool first = rough(a, q->ru, q->nu);
    if(st == G3_ROUGH) return first ? n : 0;
    return first ? q->nv - n : q->nv;
}
#define RIM_POINTS 28                   /* a cell at the edge: half of two searches, and its strip */
int g3_points_left(int last)
{
    int64_t us = 0;
    for(int st = stage; st <= last && st < G3_DONE; st++) for(int k = 0; k < g3_npa; k++) {
        bool now = st == stage;
        if(now && k < at_patch) continue;
        if(st == G3_EDGES) {
            work_t const *w = &wk[k];
            if(w->rims > w->rims_done) us += (int64_t)(w->rims - w->rims_done) * (w->rims_done > 20 ? w->rims_took / w->rims_done : RIM_POINTS * w->us);
            continue;
        }
        for(int a = now && k == at_patch ? at_row : 0; a < g3_pa[k].nu; a++) us += row_points(k, st, a) * wk[k].us;
    }
    return (int)(us / 1000);
}

/* the edge cells, counted as soon as there are enough points to see them */
static void count_rims(int st)
{
    for(int k = 0; k < g3_npa; k++) {
        patch_t const *q = &g3_pa[k];
        if(!wk[k].rims) continue;
        int n = 0;
        if(st == G3_ROUGH && wk[k].slow) {
            for(int i = 0; i + q->ru < q->nu; i += q->ru) for(int j = 0; j + q->rv < q->nv; j += q->rv) {
                s3_t const *s = &q->s[i * q->nv + j], *t = s + q->ru * q->nv;
                int bad = (s->code & BAD) + (t->code & BAD) + (s[q->rv].code & BAD) + (t[q->rv].code & BAD);
                n += bad && bad != 4 * BAD;
            }
            n *= q->ru;
        }
        else for(int i = 0; i < q->nu - 1; i++) n += edge_row(k, i, true);
        wk[k].rims = n;
    }
}

int g3_points_step(void)
{
    if(stage == G3_DONE || stage == G3_NONE_YET) return 0;
    value_t *keep = keep_letters();
    for(int k = 0; k < 4; k++) keep[k] = ev_vars[used[k]];
    patch_t const *q = &g3_pa[at_patch];
    work_t *w = &wk[at_patch];
    uint32_t t0 = cg_us();
    ELOG(elog_doing, "3D points", stage);           /* V200REAL: for CG100P.LOG, if it goes wrong here */
    int n = stage == G3_EDGES ? 0 : row_points(at_patch, stage, at_row), rims = 0;
    if(work_stop()) err_hit = EV_STOP;
    else if(stage < G3_EDGES) {
        bool first = w->slow && rough(at_row, q->ru, q->nu);
        if(w->slow) { if(n) sample_row(at_patch, at_row, stage == G3_ROUGH ? q->rv : 1, stage == G3_POINTS && first ? q->rv : 0); }
        else if(stage == G3_ROUGH || !g3_points_slow()) sample_row(at_patch, at_row, 1, 0);
    }
    else if(w->rims || !q->flags) {
        if(!w->cut && w->rims) {
            size_t n = 2 * sizeof *w->cut * q->nu * q->nv;
            if((w->cut = malloc(n))) memset(w->cut, 0xff, n);
            else err_hit = EV_MEMORY;
        }
        if(!err_hit && at_row < q->nu - 1 && g3_fn[q->obj].type < G3_LINE && !(q->flags & P_CURVE)) rims = edge_row(at_patch, at_row, false);
    }
    ELOG(elog_doing, NULL, 0);
    int took = (int)(cg_us() - t0);
    if(n) { w->took += took; w->points += n; if(w->took > 4000) w->us = w->took / w->points; }
    if(rims) { w->rims_took += took; w->rims_done += rims; }
    for(int k = 0; k < 4; k++) ev_vars[used[k]] = keep[k];
    if(err_hit) return err_hit;
    if(++at_row >= q->nu) { at_row = 0; at_patch++; }
    if(at_patch >= g3_npa) {
        at_patch = 0;
        if(stage != G3_EDGES) count_rims(stage);
        stage++;
        if(stage == G3_DONE) free_work();
    }
    return 0;
}

bool g3_anything(void)
{
    for(int k = 0; k < g3_npa; k++) for(int i = 0; i < g3_pa[k].nu * g3_pa[k].nv; i++) {
        p3_t const *p = &g3_pa[k].p[i];
        if(g3_pa[k].s[i].code & BAD) continue;
        if(abs(p->c[0]) <= ONE && abs(p->c[1]) <= ONE && abs(p->c[2]) <= ONE) return true;
    }
    return false;
}
