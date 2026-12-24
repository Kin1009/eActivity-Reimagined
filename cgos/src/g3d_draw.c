/* CG100+ (V110G3D): 3D Graph's picture.

   Casio's (measured on OS 02.20): an orthographic view of the box, its area colour in cells that get lighter one
   way, painted three quarters opaque so that what is behind shows, the mesh in the line colour, black axes and
   edges in their right depth. Casio paints flat cells one after another: a sphere is a 24-sided polygon and a
   surface leaves the box in teeth. Here
   - every object is a grid of points at least 40 steps round, and between them a cubic (Catmull-Rom) through
     them, as fine as the zoom needs: outlines and mesh lines are curves;
   - what sticks out of the box is cut exactly at its faces, and the cut is a line;
   - the edge of a formula's domain (a dome's rim) is found on the grid's edges, and the surface goes to it;
   - every pixel keeps what covers it sorted by depth (a list of pieces a pixel, a band of rows at a time), so
     surfaces cross along a clean line and nothing depends on the order of drawing.
   No light and no shading. The calculator has no floating point unit: after g3_sample() all of it is whole numbers. */
#include "g3d.h"
#include "theme.h"

#define ONE 65536                       /* the box is -ONE..ONE on each axis */
#define BAD 64
#define RULE_HAIR 5e-4                  /* (measured, and the scale a hair under 1024 / n: which side of a pixel's edge a corner falls) */
#define SHOWN (GX1 - GX0)
typedef struct { int32_t c[3]; } p3_t;
typedef struct { int16_t x, y, w; uint16_t code; } s3_t;        /* a sixteenth of a pixel; depth: nearer is more */

enum { P_FLAT = 1, P_WRAP = 2, P_CURVE = 4, P_THICK = 8, P_TWICE = 32 };        /* TWICE: X from minus to plus turned about the y axis covers its surface twice */
typedef struct {
    uint8_t flags, obj;
    int16_t nu, nv, su, sv;             /* points each way, and how many steps a cell of the mesh has */
    uint16_t line, edge, *fill;         /* edge: Draw Cross Section's line */
    p3_t *p;
    s3_t *s;
    int32_t *J;                         /* which side of the surface is seen: its outline is where this is 0 */
    uint8_t *brk;                       /* cells a pole goes through: left open */
    uint8_t *top, *end;                 /* the rows each cell is on in this frame, from PY0 (none: top after end) */
} patch_t;
#define MAXP 9
static patch_t pa[MAXP];
static int npa;
/* the surface between the last points of a grid and the edge of the formula's domain */
#define LU 3
#define LV 5
typedef struct { uint8_t p, cell, mesh; p3_t g[LU][LV]; } loose_t;
static loose_t *loose;
static uint32_t *inv;                   /* 2^24 / k, for the edges' slopes */
static int nloose, caploose;

double g3_theta = 20, g3_phi = 70;
int g3_zoom = 18;
bool g3_axes = true, g3_box = true, g3_label = true;
int g3_cross = -1;
double g3_cross_at;
uint16_t g3_page = OS_WHITE, g3_ink = OS_BLACK;
double const *g3_mark_line;
bool g3_frame_only;                     /* behind a popup only the box, the axes and the letters stay (measured) */

//--- the objects on their grids -----------------------------------------------------------

static double lo_(int a) { return g3_vw[a == 2 ? VZ0 : a * 3]; }
static double hi_(int a) { return g3_vw[a == 2 ? VZ1 : a * 3 + 1]; }
static int32_t norm(int a, double v)
{
    double t = (2 * v - lo_(a) - hi_(a)) / (hi_(a) - lo_(a));
    return t > 16 ? 16 * ONE : t < -16 ? -16 * ONE : (int32_t)lround(t * ONE);
}

static double shape[G3_N][6];
static int err_hit;
static char *rowtext[G3_N][3];             /* the formulas as the evaluator reads them, while the app is open */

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

bool g3_at(int i, double u, double v, double o[3])
{
    g3fn_t const *f = &g3_fn[i];
    double const *q = shape[i];
    double r;
    switch(f->type) {
    case G3_Z:
        set_letter(23, o[0] = u); set_letter(24, o[1] = v);
        return value(rowtext[i][0], &o[2]);
    case G3_PARAM:
        set_letter(18, u); set_letter(19, v);
        for(int k = 0; k < 3; k++) if(!value(rowtext[i][k], &o[k])) return false;
        return true;
    case G3_XROT: case G3_YROT:
        set_letter(23, u);
        if(!value(rowtext[i][0], &r)) return false;
        if(f->type == G3_XROT) { o[0] = u; o[1] = r * cos(v); o[2] = r * sin(v); }
        else { o[0] = u * cos(v); o[1] = r; o[2] = u * sin(v); }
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
            if(q[3 + k] == 0) { if(q[k] < lo_(k) || q[k] > hi_(k)) { t0 = 0; t1 = 0; break; } continue; }
            double x = (lo_(k) - q[k]) / q[3 + k], y = (hi_(k) - q[k]) / q[3 + k];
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

static bool point(int i, double u, double v, p3_t *p)
{
    double o[3];
    if(!g3_at(i, u, v, o)) return false;
    for(int a = 0; a < 3; a++) p->c[a] = norm(a, o[a]);
    return true;
}

static uint16_t mix(uint16_t c, uint16_t d, int a)      /* a of d, in 32nds */
{
    int r = c >> 11, g = c >> 5 & 63, b = c & 31;
    r += ((d >> 11) - r) * a / 32; g += ((d >> 5 & 63) - g) * a / 32; b += ((d & 31) - b) * a / 32;
    return r << 11 | g << 5 | b;
}
static uint16_t colour(int c) { return c ? popup_colours[c % POPUP_COLOURS] : g3_ink; }

static patch_t *patch(int obj, int flags, int cu, int cv, bool flat_u, bool flat_v)
{
    if(npa == MAXP) return NULL;
    patch_t *q = &pa[npa];
    memset(q, 0, sizeof *q);
    q->flags = flags; q->obj = obj;
    q->su = flat_u ? 1 : (cu + 39) / cu; q->sv = flat_v ? 1 : (cv + 39) / cv;
    if(cu > 24 && cu < 40) q->su = 1;           /* (memory: no more than about 50 steps) */
    if(cv > 24 && cv < 40) q->sv = 1;
    q->nu = cu * q->su + 1; q->nv = cv * q->sv + 1;
    g3fn_t const *f = &g3_fn[obj];
    q->line = colour(f->line);
    q->edge = f->area ? ~popup_colours[f->area % POPUP_COLOURS] : 0xffe0;       /* (measured: yellow for blue, cyan for red) */
    int n = q->nu * q->nv;
    /* one block: the points, their places, their sides, the colours, the poles */
    uint8_t *m = calloc(1, n * (sizeof(p3_t) + sizeof(s3_t) + 4 + 3) + 2 * cu);
    if(!m) { err_hit = EV_MEMORY; return NULL; }
    npa++;
    q->p = (p3_t *)m; m += n * sizeof(p3_t);
    q->s = (s3_t *)m; m += n * sizeof(s3_t);
    q->J = (int32_t *)m; m += n * 4;
    q->fill = (uint16_t *)m; m += 2 * cu;
    q->brk = m; q->top = m + n; q->end = m + 2 * n;
    /* (measured: the area colour, whiter by an equal step each cell, up to three fifths) */
    for(int k = 0; k < cu; k++) q->fill[k] = mix(colour(f->area), OS_WHITE, 20 * (2 * k + 1) / (2 * cu));
    return q;
}

static loose_t *new_loose(void)
{
    if(nloose == caploose) {
        loose_t *l = realloc(loose, (caploose + 64) * sizeof *l);
        if(!l) return NULL;
        loose = l; caploose += 64;
    }
    return &loose[nloose++];
}

/* the domain's edge between a point with a value and one with none */
static void find_edge(int o, double const a[2], double const b[2], double out[2])
{
    double t0 = 0, t1 = 1;
    for(int k = 0; k < 13; k++) {
        double t = (t0 + t1) / 2, r[3];
        if(g3_at(o, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, r)) t0 = t;
        else t1 = t;
    }
    for(int k = 0; k < 2; k++) out[k] = a[k] + (b[k] - a[k]) * t0;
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
            if(!point(pa[pi].obj, in[0] + (out[0] - in[0]) * w, in[1] + (out[1] - in[1]) * w, p)) {
                if(j) *p = p[-1];
                else if(s) *p = l->g[s - 1][j];
                else { nloose--; return; }
            }
        }
    }
}

static void edges(int pi, double const *U, double const *V)
{
    patch_t *q = &pa[pi];
    int nv = q->nv;
    for(int i = 0; i < q->nu - 1; i++) for(int j = 0; j < nv - 1; j++) {
        int id[4] = { i * nv + j, (i + 1) * nv + j, (i + 1) * nv + j + 1, i * nv + j + 1 }, n = 0, bad = 0;
        for(int k = 0; k < 4; k++) if(q->s[id[k]].code & BAD) bad |= 1 << k; else n++;
        double P[4][2] = { { U[i], V[j] }, { U[i + 1], V[j] }, { U[i + 1], V[j + 1] }, { U[i], V[j + 1] } };
        if(n == 4 && q->flags == 0) {
            /* a pole between two points: from over the box to under it, and no value near the middle on the way */
            for(int k = 0; k < 4 && !q->brk[id[0]]; k++) {
                int32_t a = q->p[id[k]].c[2], b = q->p[id[(k + 1) & 3]].c[2];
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
                q->brk[id[0]] = open;
            }
            continue;
        }
        if(!n || n == 4) continue;
        /* turn the cell so that its first corner has a value and the one before it has none */
        int k0 = 0;
        while((bad >> k0 & 1) || !(bad >> ((k0 + 3) & 3) & 1)) k0++;
        int run = 0;
        while(!(bad >> ((k0 + run) & 3) & 1)) run++;
        #define C(k) P[(k0 + (k)) & 3]
        double e0[2], e1[2];
        find_edge(q->obj, C(0), C(3), e0);
        find_edge(q->obj, C(run - 1), C(run), e1);
        int m = i / q->su;
        /* which of its sides are lines of the mesh: 1 the way to e0, 2 to e1 */
        int side0 = (k0 + 3) & 3, side1 = (k0 + run - 1) & 3, mesh = 0;
        #define ON_MESH(s) ((s) & 1 ? (i + ((s) == 1)) % q->su == 0 : (j + ((s) == 2)) % q->sv == 0)
        if(ON_MESH(side0)) mesh |= 1;
        if(ON_MESH(side1)) mesh |= 2;
        if(run == 3) strip(pi, m, 0, C(0), C(0), C(1), C(2));
        if(run == 3) loose[nloose - 1].mesh = 4;          /* (a whole triangle: no rim) */
        strip(pi, m, mesh, C(0), C(run - 1), e0, e1);
        if(n - run == 1) {            /* two corners across from each other */
            find_edge(q->obj, C(2), C(1), e0);
            find_edge(q->obj, C(2), C(3), e1);
            strip(pi, m, 0, C(2), C(2), e0, e1);
        }
    }
}

static bool uses(int i, char const *letters)
{
    for(int k = 0; k < 3; k++) if(rowtext[i][k] && strpbrk(rowtext[i][k], letters)) return true;
    return false;
}

void g3_free(void)
{
    for(int k = 0; k < npa; k++) free(pa[k].p);
    free(loose);
    for(int i = 0; i < G3_N; i++) for(int k = 0; k < 3; k++) { free(rowtext[i][k]); rowtext[i][k] = NULL; }
    npa = nloose = caploose = 0;
    loose = NULL;
    free(inv); inv = NULL;
}

static int todo, done;
int g3_sample(void (*progress)(int))
{
    g3_free();
    err_hit = 0;
    todo = done = 0;
    value_t *keep = &gt_vars_spare[0];
    static int const used[4] = { 18, 19, 23, 24 };
    for(int k = 0; k < 4; k++) keep[k] = ev_vars[used[k]];
    for(int i = 0; i < G3_N && !err_hit; i++) {
        g3fn_t const *f = &g3_fn[i];
        if(!g3_is_on(i) || !(f->type < G3_LINE || g3_shape(f, shape[i]))) continue;
        for(int k = 0; k < g3_part_count(f->type); k++) {
            char a[256];
            m2_to_ascii(f->e[k], a, sizeof a);
            rowtext[i][k] = strdup(a);
        }
        int t = f->type, n[2];
        double r[4];
        ways(i, r, n);
        int first = npa;
        if(t == G3_LINE) { if(r[0] < r[1]) patch(i, P_FLAT | P_CURVE | P_THICK, 1, 1, true, true); }
        else if(t == G3_PARAM && (!uses(i, "S") || !uses(i, "T"))) {            /* a curve (measured: one pixel wide) */
            bool s = uses(i, "S");
            int k = s ? 0 : 1;
            if(s) { r[2] = r[0]; r[3] = r[1]; }
            patch(i, P_CURVE | (s ? 0 : 16), 1, n[k], true, false);
        }
        else patch(i, t == G3_PLANE ? P_FLAT : t >= G3_SPHERE || t == G3_XROT || t == G3_YROT ? P_WRAP : 0,
                   n[0], n[1], t == G3_PLANE || t >= G3_CYL, t == G3_PLANE);
        if(t == G3_YROT && first < npa && r[0] < 0 && r[1] > 0) pa[first].flags |= P_TWICE;
        if(t == G3_CYL) for(int k = 0; k < 2; k++) {            /* its two ends: spokes (measured) */
            patch_t *q = patch(i, P_WRAP | P_FLAT, 1, n[1], true, false);
            if(q && first < npa) q->fill[0] = pa[first].fill[k ? n[0] - 1 : 0];
        }
        for(int k = first; k < npa && !err_hit; k++) {
            patch_t *q = &pa[k];
            double *U = malloc((q->nu + q->nv) * sizeof(double)), *V = U + q->nu;
            if(!U) { err_hit = EV_MEMORY; break; }
            for(int a = 0; a < q->nu; a++) U[a] = r[0] + (r[1] - r[0]) * a / (q->nu - 1);
            for(int a = 0; a < q->nv; a++) V[a] = r[2] + (r[3] - r[2]) * a / (q->nv - 1);
            bool curve = q->flags & P_CURVE, along_s = curve && !(q->flags & 16), holes = false;
            for(int a = 0; a < q->nu && !err_hit; a++) {
                for(int b = 0; b < q->nv; b++) {
                    int at = a * q->nv + b;
                    bool ok = true;
                    if(t == G3_LINE) ok = point(i, r[b], 0, &q->p[at]);
                    else if(curve) { if(a) q->p[at] = q->p[b]; else ok = along_s ? point(i, V[b], 0, &q->p[at]) : point(i, 0, V[b], &q->p[at]); }
                    else if(k > first) {                /* a cylinder's end: from the middle out */
                        ok = point(i, r[k - first - 1], V[b], &q->p[at]);
                        if(!a) { q->p[at].c[0] = norm(0, shape[i][3]); q->p[at].c[1] = norm(1, shape[i][4]); }
                    }
                    else if(a && (t == G3_CYL || t == G3_XROT || t == G3_YROT) && b && (q->s[a * q->nv].code & BAD)) ok = false;
                    else ok = point(i, U[a], V[b], &q->p[at]);
                    if(!ok) { q->s[at].code = BAD; holes = true; }
                }
                if(progress) progress((i * 1000 + 1000 * (a + 1) / q->nu) / G3_N);
            }
            (void)holes;
            if(!curve && t < G3_LINE && !err_hit) edges(k, U, V);
            free(U);
        }
    }
    for(int k = 0; k < 4; k++) ev_vars[used[k]] = keep[k];
    if(err_hit) { int e = err_hit; g3_free(); return e; }
    return 0;
}

//--- places on the screen -----------------------------------------------------------------

static int32_t M[3][3];                 /* pixels x 4096 for x and y, 1 = 16384 for the depth */
static int cx_, cy_;
static int near_px;                     /* two pixels of depth: how far a line is in front of its surface */

double g3_ct, g3_st, g3_cp, g3_sp;      /* of the two angles, worked out once a frame */
static void aim(void)
{
    double t = g3_theta * M_PI / 180, p = g3_phi * M_PI / 180, s = 1024.0 / g3_zoom * 4096;
    double ct = cos(t), st = sin(t), cp = cos(p), sp = sin(p);
    g3_ct = ct; g3_st = st; g3_cp = cp; g3_sp = sp;
    double const m[3][3] = { { -s * st, s * ct, 0 }, { s * ct * cp, s * st * cp, -s * sp }, { 16384 * ct * sp, 16384 * st * sp, 16384 * cp } };
    for(int a = 0; a < 3; a++) for(int b = 0; b < 3; b++) M[a][b] = (int32_t)lround(m[a][b]);
    cx_ = 16 * at_mid_x(192); cy_ = 16 * at_mid_y(121);
    near_px = 16384 * 2 * g3_zoom / 1024;
    if(near_px > 1200) near_px = 1200;
}
static int code_of(p3_t const *p)
{
    int c = 0;
    for(int a = 0; a < 3; a++) { if(p->c[a] > ONE) c |= 1 << (2 * a); if(p->c[a] < -ONE) c |= 2 << (2 * a); }
    return c;
}
static int clamp16(int v) { return v > 32000 ? 32000 : v < -32000 ? -32000 : v; }
static void place(p3_t const *p, s3_t *s)
{
    int64_t x = 0, y = 0, w = 0;
    for(int a = 0; a < 3; a++) { x += (int64_t)M[0][a] * p->c[a]; y += (int64_t)M[1][a] * p->c[a]; w += (int64_t)M[2][a] * p->c[a]; }
    /* (measured: a point's pixel is the whole part of its place) */
    s->x = clamp16((int)((x + (1 << 20)) >> 24) + cx_);
    s->y = clamp16((int)((y + (1 << 20)) >> 24) + cy_);
    s->w = clamp16((int)(w >> 16));
}
bool g3_project(double const p[3], int *x, int *y)
{
    p3_t q;
    s3_t s;
    aim();
    for(int a = 0; a < 3; a++) {
        double t = (hi_(a) - lo_(a)) * 1e-9;
        if(!(p[a] >= lo_(a) - t && p[a] <= hi_(a) + t)) return false;
        q.c[a] = norm(a, p[a]);
    }
    place(&q, &s);
    *x = s.x >> 4; *y = s.y >> 4;
    return true;
}

//--- a band of rows: every pixel's pieces, the farthest first --------------------------------

typedef struct { int16_t w; uint16_t c, next, a; } node_t;     /* a: how much it covers, in 32nds; 64: a line; from 256: a surface drawn twice */
#define LINE 64
static int fill_a = 24;
#define BOXLINE 33
static node_t *node;
static int nnode, capnode;
static uint16_t *head;
#define BAND 24
static int bw, by0, by1, bx0, bx1;      /* its rows and columns, ends included */
static bool full;
static int16_t row0[BAND], row1[BAND];  /* the columns something is in, a row */
#define NINV 512
#define HOT __attribute__((optimize("O2")))

static inline int slope(int dx, int dy) { return dy < NINV ? (int)(((int64_t)dx * (int32_t)inv[dy]) >> 10) : (dx * 16384) / dy; }

static inline __attribute__((always_inline)) void put_at(uint16_t *at, int w, uint16_t c, int a)
{
    if(a >= 256) for(int k = *at; k; k = node[k].next)          /* (one skin of the two: not a mix of both) */
        if((node[k].a & ~63) == (a & ~63) && abs(node[k].w - w) < near_px / 3) return;
    while(*at) {
        node_t *n = &node[*at];
        if(a & LINE && n->a & LINE && n->c == c && w - n->w < 500 && n->w - w < 500) return;    /* the same line twice */
        if(n->w > w) break;
        at = &n->next;
    }
    if(nnode >= capnode) { full = true; return; }
    node[nnode] = (node_t){ w, c, *at, a };
    *at = nnode++;
}

/* a convex piece, three or four corners in order: each side gives a row its end, so two pieces that share a side
   leave no gap and paint no pixel twice. wx, wy: how its depth goes, 16 to a unit */
HOT static void piece(s3_t const *const *v, int n, int wx, int wy, uint16_t col)
{
    static int32_t xl[BAND], xr[BAND];
    int lo = v[0]->w, hi = lo, yl = v[0]->y, yh = yl;
    for(int k = 1; k < n; k++) {
        int w = v[k]->w, y = v[k]->y;
        if(w < lo) lo = w;
        if(w > hi) hi = w;
        if(y < yl) yl = y;
        if(y > yh) yh = y;
    }
    int y0 = (yl + 7) >> 4, y1 = (yh + 7) >> 4;         /* rows whose middle is inside */
    if(y0 < by0) y0 = by0;
    if(y1 > by1 + 1) y1 = by1 + 1;
    if(y0 >= y1) return;
    for(int r = y0 - by0; r < y1 - by0; r++) { xl[r] = 0x7fffffff; xr[r] = -0x7fffffff; }
    for(int k = 0; k < n; k++) {
        s3_t const *a = v[k], *b = v[k + 1 < n ? k + 1 : 0];
        if(a->y > b->y) { s3_t const *t = a; a = b; b = t; }
        int from = (a->y + 7) >> 4, to = (b->y + 7) >> 4;
        if(from < y0) from = y0;
        if(to > y1) to = y1;
        if(from >= to) continue;
        int sl = slope(b->x - a->x, b->y - a->y);
        int32_t x = a->x * 16384 + sl * (16 * from + 8 - a->y);
        for(int r = from - by0; r < to - by0; r++, x += 16 * sl) {
            if(x < xl[r]) xl[r] = x;
            if(x > xr[r]) xr[r] = x;
        }
    }
    s3_t const *a = v[0];
    for(int r = y0 - by0; r < y1 - by0; r++) {
        int x0 = (xl[r] + (8 << 14) - 1) >> 18, x1 = (xr[r] + (8 << 14) - 1) >> 18;
        if(x0 < bx0) x0 = bx0;
        if(x1 > bx1 + 1) x1 = bx1 + 1;
        if(x0 >= x1) continue;
        int w = a->w + (int)(((int64_t)wx * (16 * x0 + 8 - a->x) + (int64_t)wy * (16 * (r + by0) + 8 - a->y)) >> 4);
        if(x0 < row0[r]) row0[r] = x0;
        if(x1 - 1 > row1[r]) row1[r] = x1 - 1;
        uint16_t *at = &head[r * bw + x0 - bx0];
        for(int x = x0; x < x1; x++, w += wx) put_at(at++, w < lo ? lo : w > hi ? hi : w, col, fill_a);
    }
}
/* the way the depth goes along two lines across a piece; false: it is seen from its side */
static bool lean(int abx, int aby, int abw, int acx, int acy, int acw, int *wx, int *wy)
{
    if((abs(abx) | abs(acx) | abs(aby) | abs(acy)) < 1024) {
        int det = abx * acy - acx * aby;
        if(!det) return false;
        int32_t r = (1 << 26) / det;            /* (one division, not two) */
        *wx = (int)(((int64_t)(abw * acy - acw * aby) * r) >> 22);
        *wy = (int)(((int64_t)(abx * acw - acx * abw) * r) >> 22);
        return true;
    }
    int64_t det = (int64_t)abx * acy - (int64_t)acx * aby;
    if(!det) return false;
    *wx = (int)(((int64_t)abw * acy - (int64_t)acw * aby) * 16 / det);
    *wy = (int)(((int64_t)abx * acw - (int64_t)acx * abw) * 16 / det);
    return true;
}
static void tri(s3_t const *a, s3_t const *b, s3_t const *c, uint16_t col)
{
    s3_t const *v[3] = { a, b, c };
    int wx, wy;
    if(lean(b->x - a->x, b->y - a->y, b->w - a->w, c->x - a->x, c->y - a->y, c->w - a->w, &wx, &wy)) piece(v, 3, wx, wy, col);
}
/* a cell in one go; false: its corners turn both ways (the surface folds there), so by triangles */
static bool quad(s3_t const *a, s3_t const *b, s3_t const *c, s3_t const *d, uint16_t col)
{
    int bx = b->x - a->x, by = b->y - a->y, cx = c->x - a->x, cy = c->y - a->y, dx = d->x - a->x, dy = d->y - a->y;
    if((abs(bx) | abs(by) | abs(cx) | abs(cy) | abs(dx) | abs(dy)) >= 1024) return false;
    int abc = bx * cy - cx * by, acd = cx * dy - dx * cy, abd = bx * dy - dx * by, bcd = abc + acd - abd;
    if(!((abc > 0 && acd > 0 && abd > 0 && bcd > 0) || (abc < 0 && acd < 0 && abd < 0 && bcd < 0))) return false;
    s3_t const *v[4] = { a, b, c, d };
    int wx, wy;
    if(lean(cx, cy, c->w - a->w, dx - bx, dy - by, d->w - b->w, &wx, &wy)) piece(v, 4, wx, wy, col);
    return true;
}

static void dot(int x, int y, int w, uint16_t c, int a)
{
    if(x < bx0 || x > bx1 || y < by0 || y > by1) return;
    int r = y - by0;
    if(x < row0[r]) row0[r] = x;
    if(x > row1[r]) row1[r] = x;
    put_at(&head[r * bw + x - bx0], w, c, a);
}
static bool on_top;                     /* a cross section's line: before everything (measured) */
/* one pixel in each column (or row) whose middle it passes, so a curve in short pieces is as thin as in one */
static void line2(s3_t const *a, s3_t const *b, uint16_t c, int cover, int wide)
{
    if((a->y > b->y ? a->y : b->y) < 16 * (by0 - wide) || (a->y < b->y ? a->y : b->y) > 16 * (by1 + 1 + wide)) return;
    int dx = b->x - a->x, dy = b->y - a->y, ax = abs(dx), ay = abs(dy);
    if(!(ax | ay)) return;
    if(5 * ax < 6 * ay && 5 * ay < 6 * ax) dot(a->x >> 4, a->y >> 4, a->w + near_px, c, cover);     /* (steep meets flat) */
    bool flat = ax >= ay;
    if((flat ? dx : dy) < 0) { s3_t const *t = a; a = b; b = t; dx = -dx; dy = -dy; }
    int n = flat ? dx : dy, m0 = flat ? a->x : a->y, m1 = flat ? b->x : b->y, o0 = flat ? a->y : a->x;
    int sl = (flat ? dy : dx) * 16384 / n, sw = ((b->w - a->w) * 1024) / n;
    int from = (m0 + 7) >> 4, to = (m1 + 7) >> 4;
    int f0 = flat ? bx0 : by0 - wide, t1 = (flat ? bx1 : by1 + wide) + 1;
    if(from < f0) from = f0;
    if(to > t1) to = t1;
    for(int m = from; m < to; m++) {
        int d = 16 * m + 8 - m0, o = (o0 * 16384 + sl * d) >> 18, w = on_top ? 32000 : a->w + ((sw * d) >> 10) + near_px;
        int k0 = -wide, k1 = wide;
        if(wide) {                      /* (measured: a square three pixels wide goes along it) */
            int p = (o0 * 16384 + sl * (d - 16)) >> 18, q = (o0 * 16384 + sl * (d + 16)) >> 18;
            k0 += (p < q ? p : q) - o; k1 += (p > q ? p : q) - o;
        }
        for(int k = k0; k <= k1; k++) if(flat) dot(m, o + k, w, c, cover); else dot(o + k, m, w, c, cover);
    }
}

/* where a-b (a inside) crosses a face of the box */
static void cross_face(p3_t const *a, p3_t const *b, int ax, int32_t lim, p3_t *o)
{
    int32_t d = b->c[ax] - a->c[ax], n = lim - a->c[ax];
    while(d > 32767 || d < -32767) { d >>= 1; n >>= 1; }
    int t = d ? n * 32768 / d : 0;       /* (times, not a shift: n can be negative) */
    for(int k = 0; k < 3; k++) o->c[k] = a->c[k] + (int32_t)(((int64_t)(b->c[k] - a->c[k]) * t) >> 15);
    o->c[ax] = lim;
}
static void line3(p3_t a, p3_t b, uint16_t c, int cover, int wide)
{
    int ca = code_of(&a), cb = code_of(&b);
    for(int k = 0; (ca | cb) && k < 6; k++) {
        if(ca & cb) return;
        if(!((ca | cb) >> k & 1)) continue;
        int32_t lim = k & 1 ? -ONE : ONE;
        if(ca >> k & 1) { cross_face(&b, &a, k / 2, lim, &a); ca = code_of(&a); }
        else { cross_face(&a, &b, k / 2, lim, &b); cb = code_of(&b); }
    }
    s3_t p, q;
    place(&a, &p); place(&b, &q);
    line2(&p, &q, c, cover, wide);
}

static uint16_t cut_line;               /* the line where a face cuts the surface */
static void tri3(p3_t const *a, p3_t const *b, p3_t const *c, s3_t const *A, s3_t const *B, s3_t const *C, uint16_t col)
{
    int all = A->code | B->code | C->code;
    if(A->code & B->code & C->code) return;
    if(!all) { tri(A, B, C, col); return; }
    p3_t v[2][12] = { { *a, *b, *c } };
    int n = 3, w = 0;
    for(int k = 0; k < 6 && n; k++) {
        if(!(all >> k & 1)) continue;
        int ax = k / 2, sg = k & 1 ? -1 : 1, m = 0;
        for(int i = 0; i < n; i++) {
            p3_t const *p = &v[w][i], *q = &v[w][(i + 1) % n];
            bool in = sg * p->c[ax] <= ONE, nx = sg * q->c[ax] <= ONE;
            if(in) v[!w][m++] = *p;
            if(in && !nx) cross_face(p, q, ax, sg * ONE, &v[!w][m++]);
            if(!in && nx) cross_face(q, p, ax, sg * ONE, &v[!w][m++]);
        }
        w = !w; n = m;
    }
    if(n < 3) return;
    s3_t s[12];
    for(int i = 0; i < n; i++) place(&v[w][i], &s[i]);
    for(int i = 1; i < n - 1; i++) tri(&s[0], &s[i], &s[i + 1], col);
    for(int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        for(int k = 0; k < 6; k++)
            if(all >> k & 1 && v[w][i].c[k / 2] == (k & 1 ? -ONE : ONE) && v[w][j].c[k / 2] == (k & 1 ? -ONE : ONE)) { line2(&s[i], &s[j], cut_line, LINE | 28, 0); break; }
    }
}

/* the line through a cell where f, given at its corners (round it), is 0 */
static void contour(int64_t const f[4], p3_t const *const p[4], uint16_t c, int cover, int wide)
{
    p3_t q[4];
    int n = 0;
    for(int k = 0; k < 4; k++) {
        int64_t a = f[k], b = f[(k + 1) & 3];
        if((a < 0) == (b < 0)) continue;
        int64_t d = a - b;
        while(a > 32767 || a < -32767 || d > 32767 || d < -32767) { a >>= 1; d >>= 1; }
        int t = d ? (int)a * 32768 / (int)d : 0;
        for(int i = 0; i < 3; i++) q[n].c[i] = p[k]->c[i] + (int32_t)(((int64_t)(p[(k + 1) & 3]->c[i] - p[k]->c[i]) * t) >> 15);
        n++;
    }
    if(n >= 2) line3(q[0], q[1], c, cover, wide);
    if(n == 4) line3(q[2], q[3], c, cover, wide);
}

/* a piece of a surface as points: its area, and what else goes through it */
static int32_t cross_n;
static void lattice(patch_t const *q, p3_t const *p, s3_t const *s, int nu, int nv, int step, uint16_t col, int32_t const *J)
{
    for(int i = 0; i < nu - 1; i++) for(int j = 0; j < nv - 1; j++) {
        int a = i * step + j, b = a + step, c = b + 1, d = a + 1;
        if(s[a].code & s[b].code & s[c].code & s[d].code) continue;
        if((s[a].code | s[b].code | s[c].code | s[d].code) || !quad(&s[a], &s[b], &s[c], &s[d], col)) {
            tri3(&p[a], &p[b], &p[c], &s[a], &s[b], &s[c], col);
            tri3(&p[a], &p[c], &p[d], &s[a], &s[c], &s[d], col);
        }
        p3_t const *const r[4] = { &p[a], &p[b], &p[c], &p[d] };
        if(J && ((J[a] ^ J[b]) | (J[a] ^ J[c]) | (J[a] ^ J[d])) < 0) {
            int64_t f[4] = { J[a], J[b], J[c], J[d] };
            if(f[0] && f[1] && f[2] && f[3]) contour(f, r, q->line, LINE | 28, 0);
        }
        if(g3_cross >= 0) {
            int64_t f[4];
            for(int k = 0; k < 4; k++) f[k] = r[k]->c[g3_cross] - cross_n;
            on_top = true;
            contour(f, r, q->edge, LINE | 32, 1);
            on_top = false;
        }
    }
}

//--- a frame ------------------------------------------------------------------------------

#define KMAX 8
static int fine;                        /* steps between two points of a grid */
static int16_t basis[KMAX + 1][4];      /* Catmull-Rom's weights, 1 = 16384 */

static p3_t ctrl(patch_t const *q, int i, int j)
{
    int nv = q->nv, i1 = i < 0 ? 0 : i >= q->nu ? q->nu - 1 : i;
    if(q->flags & P_WRAP) j = j < 0 ? j + nv - 1 : j >= nv ? j - nv + 1 : j;
    int j1 = j < 0 ? 0 : j >= nv ? nv - 1 : j;
    p3_t r = q->p[i1 * nv + j1];
    int di = i1 < i ? -1 : i1 > i ? 1 : 0, dj = j1 < j ? -1 : j1 > j ? 1 : 0;
    /* past an end: carried on from the last three points */
    if(di && q->nu > 2) for(int k = 0; k < 3; k++) r.c[k] = 3 * r.c[k] - 3 * q->p[(i1 + di) * nv + j1].c[k] + q->p[(i1 + 2 * di) * nv + j1].c[k];
    else if(di) for(int k = 0; k < 3; k++) r.c[k] = 2 * r.c[k] - q->p[(i1 + di) * nv + j1].c[k];
    if(dj && nv > 2) for(int k = 0; k < 3; k++) r.c[k] += 2 * q->p[i1 * nv + j1].c[k] - 3 * q->p[i1 * nv + j1 + dj].c[k] + q->p[i1 * nv + j1 + 2 * dj].c[k];
    return r;
}
static void weigh(p3_t const *a, int step, int16_t const *b, p3_t *o)
{
    for(int k = 0; k < 3; k++) {
        int64_t v = 0;
        for(int m = 0; m < 4; m++) v += (int64_t)a[m * step].c[k] * b[m];
        o->c[k] = (int32_t)(v >> 14);
    }
}

static void cell_rows(patch_t *q);
static void prepare(patch_t *q)
{
    int nv = q->nv;
    for(int k = 0; k < q->nu * nv; k++) {
        s3_t *s = &q->s[k];
        if(s->code & BAD) continue;
        s->code = code_of(&q->p[k]);
        place(&q->p[k], s);
    }
    cell_rows(q);
    if(q->flags & (P_FLAT | P_CURVE)) return;
    for(int i = 0; i < q->nu; i++) for(int j = 0; j < nv; j++) {
        int i0 = i ? i - 1 : 0, i1 = i < q->nu - 1 ? i + 1 : i, j0 = j - 1, j1 = j + 1;
        if(q->flags & P_WRAP) { if(j0 < 0) j0 = nv - 2; if(j1 >= nv) j1 = 1; }
        else { if(j0 < 0) j0 = 0; if(j1 >= nv) j1 = nv - 1; }
        s3_t const *a = &q->s[i0 * nv + j], *b = &q->s[i1 * nv + j], *c = &q->s[i * nv + j0], *d = &q->s[i * nv + j1];
        q->J[i * nv + j] = (a->code | b->code | c->code | d->code) & BAD ? 0 :
            (int32_t)(((int64_t)(b->x - a->x) * (d->y - c->y) - (int64_t)(b->y - a->y) * (d->x - c->x)) >> 2);
    }
    /* at a pole (a sphere's end, a cone's point) the side is its neighbours' */
    for(int e = 0; e < 2 && q->nu > 2; e++) for(int j = 0; j < nv; j++) {
        int32_t *J = &q->J[(e ? q->nu - 1 : 0) * nv + j];
        if(abs(*J) < 4) *J = J[e ? -nv : nv];
    }
}

/* the rows each cell is on: every band of the picture asks */
static void cell_rows(patch_t *q)
{
    int nv = q->nv, wide = q->flags & P_THICK ? 1 : 0, m = 16 * (wide + 1) + (fine > 1 && !(q->flags & P_FLAT && !(q->flags & P_WRAP)) ? 160 : 0);
    int l = 16 * bx0 - m, r = 16 * bx1 + 16 + m, t = 16 * PY0, h = PY1 - PY0;
    for(int i = 0; i < (q->flags & P_CURVE ? 1 : q->nu - 1); i++) for(int j = 0; j < nv - 1; j++) {
        int id = i * nv + j;
        s3_t const *a = &q->s[id], *b = &q->s[id + nv], *c = b + 1, *d = a + 1;
        int lo = a->y < b->y ? a->y : b->y, hi = a->y > b->y ? a->y : b->y, xl = a->x < b->x ? a->x : b->x, xh = a->x > b->x ? a->x : b->x;
        q->top[id] = 255; q->end[id] = 0;
        if((a->code | b->code | c->code | d->code) & BAD || (a->code & b->code & c->code & d->code) || q->brk[id]) continue;
        if(c->y < lo) lo = c->y;
        if(c->y > hi) hi = c->y;
        if(d->y < lo) lo = d->y;
        if(d->y > hi) hi = d->y;
        if(c->x < xl) xl = c->x;
        if(c->x > xh) xh = c->x;
        if(d->x < xl) xl = d->x;
        if(d->x > xh) xh = d->x;
        lo = (lo - m - t) >> 4; hi = (hi + m - t) >> 4;
        if(xh < l || xl > r || hi < 0 || lo > h) continue;
        q->top[id] = lo < 0 ? 0 : lo; q->end[id] = hi > h ? h : hi;
    }
}

#define FINE2 ((KMAX + 1) * (KMAX + 1))
static p3_t *fp;                        /* a cell cut finely: FINE2 each, one block, while a frame is drawn */
static s3_t *fs;
static int32_t *fj;

static void draw_patch(patch_t const *q)
{
    int nv = q->nv, wide = q->flags & P_THICK ? 1 : 0, k1 = fine + 1;
    bool curve = q->flags & P_CURVE;
    cut_line = q->line;
    fill_a = q->flags & P_TWICE ? 24 | (q->obj + 1) << 8 : 24;
    int f = q->flags & P_FLAT && !(q->flags & P_WRAP) ? 1 : fine;
    int r0 = by0 - PY0, r1 = by1 - PY0;
    for(int i = 0; i < (curve ? 1 : q->nu - 1); i++) for(int j = 0; j < nv - 1; j++) {
        int id = i * nv + j;
        if(q->top[id] > r1 || q->end[id] < r0) continue;
        s3_t const *a = &q->s[id], *b = &q->s[id + nv], *c = b + 1, *d = a + 1;
        uint16_t col = q->fill[i / q->su];
        bool mu = i % q->su == 0, mv = j % q->sv == 0;          /* its first sides are lines of the mesh */
        bool lu = i == q->nu - 2, lv = j == nv - 2 && !(q->flags & P_WRAP);
        if(q->flags & P_WRAP && q->flags & P_FLAT) mu = false;          /* (a cylinder's end: the side's mesh has its rim) */
        p3_t const *p = &q->p[id];
        if(f == 1) {
            if(!curve) lattice(q, p, a, 2, 2, nv, col, q->flags & P_FLAT ? NULL : &q->J[id]);
            #define SIDE(m, n) do { if((m)->code | (n)->code) line3(q->p[(m) - q->s], q->p[(n) - q->s], q->line, wide ? 32 : LINE | 28, wide); \
                else line2(m, n, q->line, wide ? 32 : LINE | 28, wide); } while(0)
            if(mu) SIDE(a, d);
            if(curve) continue;
            if(mv) SIDE(a, b);
            if(lu) SIDE(b, c);
            if(lv) SIDE(d, c);
            continue;
        }
        /* the cubic through the points round it */
        bool plain = false;             /* (no value next to it: straight) */
        p3_t g[16], h[4 * (KMAX + 1)];
        for(int x = 0; x < 4 && !plain; x++) for(int y = 0; y < 4; y++) {
            int ii = i + x - 1, jj = j + y - 1;
            if(ii >= 0 && ii < q->nu && jj >= 0 && jj < nv && q->s[ii * nv + jj].code & BAD) { plain = true; break; }
            g[4 * x + y] = ctrl(q, ii, jj);
        }
        if(plain) for(int x = 0; x < 4; x++) for(int y = 0; y < 4; y++) for(int m = 0; m < 3; m++)
            g[4 * x + y].c[m] = p[0].c[m] + (x - 1) * (p[nv].c[m] - p[0].c[m]) + (y - 1) * (p[1].c[m] - p[0].c[m])
                + (x - 1) * (y - 1) * (p[nv + 1].c[m] - p[nv].c[m] - p[1].c[m] + p[0].c[m]);
        for(int x = 0; x < 4; x++) for(int y = 0; y < k1; y++) weigh(&g[4 * x], 1, basis[y], &h[x * k1 + y]);
        for(int x = 0; x < (curve ? 1 : k1); x++) for(int y = 0; y < k1; y++) {
            int at = x * k1 + y;
            weigh(&h[y], k1, basis[x], &fp[at]);
            fs[at].code = code_of(&fp[at]);
            place(&fp[at], &fs[at]);
            int32_t const *J = &q->J[id];
            int64_t j0 = (int64_t)J[0] * (f - y) + (int64_t)J[1] * y, j1 = (int64_t)J[nv] * (f - y) + (int64_t)J[nv + 1] * y;
            fj[at] = J[0] && J[1] && J[nv] && J[nv + 1] ? (int32_t)((j0 * (f - x) + j1 * x) / (f * f)) : 0;
        }
        if(!curve) lattice(q, fp, fs, k1, k1, k1, col, q->flags & P_FLAT ? NULL : fj);
        #define ALONG(m, n) do { if(fs[m].code | fs[n].code) line3(fp[m], fp[n], q->line, wide ? 32 : LINE | 28, wide); \
            else line2(&fs[m], &fs[n], q->line, wide ? 32 : LINE | 28, wide); } while(0)
        for(int y = 0; y < f; y++) {
            if(mu) ALONG(y, y + 1);
            if(curve) continue;
            if(lu) ALONG(f * k1 + y, f * k1 + y + 1);
            if(mv) ALONG(y * k1, (y + 1) * k1);
            if(lv) ALONG(y * k1 + f, (y + 1) * k1 + f);
        }
    }
}

static void draw_loose(loose_t const *l)
{
    patch_t const *q = &pa[l->p];
    s3_t s[LU * LV];
    p3_t const *p = &l->g[0][0];
    int lo = 32000, hi = -32000;
    for(int k = 0; k < LU * LV; k++) {
        s[k].code = code_of(&p[k]);
        place(&p[k], &s[k]);
        if(s[k].y < lo) lo = s[k].y;
        if(s[k].y > hi) hi = s[k].y;
    }
    if(hi < 16 * by0 - 16 || lo > 16 * by1 + 32) return;
    cut_line = q->line;
    fill_a = q->flags & P_TWICE ? 24 | (q->obj + 1) << 8 : 24;
    lattice(q, p, s, LU, LV, LV, q->fill[l->cell], NULL);
    if(l->mesh & 4) return;
    for(int k = 0; k < LU - 1; k++) line3(l->g[k][LV - 1], l->g[k + 1][LV - 1], q->line, LINE | 28, 0);
    for(int k = 0; k < LV - 1; k++) {
        if(l->mesh & 1) line3(l->g[0][k], l->g[0][k + 1], q->line, LINE | 28, 0);
        if(l->mesh & 2) line3(l->g[LU - 1][k], l->g[LU - 1][k + 1], q->line, LINE | 28, 0);
    }
}

/* Casio's own lines (the box, the axes, a cross section's grid): in pieces, each from pixel to pixel (measured: an
   edge in four, an axis in 24). Their places are worked out once a frame, to the exact pixel */
typedef struct { uint8_t pieces, cover; uint16_t c; int16_t p[25][3]; } rule_t;
#define MAXRULE 65
static rule_t *rules;
static int nrule;
static void rule(p3_t a, p3_t b, uint16_t c, int cover, int pieces)
{
    if(nrule == MAXRULE) return;
    rule_t *r = &rules[nrule++];
    double k = 1024.0 / g3_zoom * (1 - 3e-5) / ONE, ct = g3_ct, st = g3_st, cp = g3_cp, sp = g3_sp;
    double e[2][3];
    for(int i = 0; i < 2; i++) {
        int32_t const *q = i ? b.c : a.c;
        e[i][0] = k * (q[1] * ct - q[0] * st); e[i][1] = k * ((q[0] * ct + q[1] * st) * cp - q[2] * sp);
        e[i][2] = ((q[0] * ct + q[1] * st) * sp + q[2] * cp) / 4;
    }
    double hair = pieces == 24 ? -1e-6 : RULE_HAIR;     /* (measured: an axis just on a pixel's edge is above it) */
    /* 65536ths of a pixel: the ends to the nearest above, the way between by whole steps and what is left over */
    int32_t from[3], by[3], over[3];
    e[0][0] += RULE_HAIR; e[1][0] += RULE_HAIR; e[0][1] += hair; e[1][1] += hair;
    for(int m = 0; m < 3; m++) {
        double u = m < 2 ? 65536 : 1;
        from[m] = (int32_t)floor(e[0][m] * u);
        int32_t d = (int32_t)floor(e[1][m] * u) - from[m];
        by[m] = d / pieces; over[m] = d - by[m] * pieces;
    }
    int mx = at_mid_x(192), my = at_mid_y(121), under = cover == (LINE | 32) ? 60 : 0;      /* (an axis in a face: under it) */
    r->pieces = pieces; r->cover = cover; r->c = c;
    for(int i = 0; i <= pieces; i++) {
        int32_t v[3];
        for(int m = 0; m < 3; m++) v[m] = from[m] + by[m] * i + over[m] * i / pieces;
        r->p[i][0] = clamp16(mx + (v[0] >> 16)); r->p[i][1] = clamp16(my + (v[1] >> 16)); r->p[i][2] = v[2] - under;
    }
}
static void ruled(rule_t const *r)
{
    for(int k = 0; k < r->pieces; k++) {
        int16_t const *a = r->p[k], *b = r->p[k + 1];
        int x = a[0], y = a[1], dx = b[0] - x, dy = b[1] - y, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        if((y > by1 && y + dy > by1) || (y < by0 && y + dy < by0)) continue;
        for(int i = 0; i <= n; i++) {
            int px = n ? (2 * i * abs(dx) + n) / (2 * n) : 0, py = n ? (2 * i * abs(dy) + n) / (2 * n) : 0;
            dot(dx < 0 ? x - px : x + px, dy < 0 ? y - py : y + py, a[2] + (n ? (b[2] - a[2]) * i / n : 0), r->c, k == 23 && i == n ? BOXLINE : r->cover);
        }
    }
}

static bool axis_ends(int ax, p3_t *a, p3_t *b)
{
    for(int k = 0; k < 3; k++) {
        if(k == ax) { a->c[k] = -ONE; b->c[k] = ONE; continue; }
        if(lo_(k) > 0 || hi_(k) < 0) return false;
        a->c[k] = b->c[k] = norm(k, 0);
    }
    return true;
}

/* them all, for the frame */
static void rule_all(void)
{
    p3_t p, q;
    nrule = 0;
    if(g3_cross >= 0 && !g3_frame_only) {
        cross_n = norm(g3_cross, g3_cross_at);
        int o[2] = { g3_cross ? 0 : 1, g3_cross == 2 ? 1 : 2 };
        for(int d = 0; d < 2; d++) for(int k = 0; k <= 24; k++) {
            p.c[g3_cross] = q.c[g3_cross] = cross_n;
            p.c[o[d]] = -ONE; q.c[o[d]] = ONE;
            p.c[o[!d]] = q.c[o[!d]] = -ONE + ONE / 12 * k;
            rule(p, q, 0x07e0, LINE | 32, 4);
        }
    }
    if(g3_axes) for(int a = 0; a < 3; a++) if(axis_ends(a, &p, &q)) rule(p, q, g3_ink, LINE | 32, 24);
    if(g3_box) for(int a = 0; a < 8; a++) for(int b = 1; b < 8; b *= 2) {
        if(a & b) continue;
        for(int m = 0; m < 3; m++) { p.c[m] = a >> m & 1 ? ONE : -ONE; q.c[m] = (a | b) >> m & 1 ? ONE : -ONE; }
        rule(p, q, g3_ink, BOXLINE, 4);
    }
}

static void draw_band(void)
{
    for(int y = 0; y <= by1 - by0; y++) { row0[y] = 32000; row1[y] = -1; }
    nnode = 1;
    full = false;
    for(int k = 0; k < npa; k++) draw_patch(&pa[k]);
    for(int k = 0; k < nloose; k++) draw_loose(&loose[k]);
    if(g3_mark_line) {
        p3_t a, b;
        for(int k = 0; k < 3; k++) { a.c[k] = norm(k, g3_mark_line[k]); b.c[k] = norm(k, g3_mark_line[3 + k]); }
        line3(a, b, 0xffe0, 32, 1);
    }
    for(int k = 0; k < nrule; k++) ruled(&rules[k]);
}

/* the page is clean: only what something is in is painted, and its lists are emptied for the next rows */
static void wipe_band(void)
{
    for(int r = 0; r <= by1 - by0; r++) if(row0[r] <= row1[r]) memset(&head[r * bw + row0[r] - bx0], 0, (row1[r] - row0[r] + 1) * sizeof *head);
}
HOT static void show_band(void)
{
    for(int y = by0; y <= by1; y++) {
        int x0 = row0[y - by0], x1 = row1[y - by0];
        if(x0 > x1) continue;               /* nothing in this row */
        uint16_t const *h = &head[(y - by0) * bw + x0 - bx0];
        uint16_t *v = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x0];
        for(int x = x0; x <= x1; x++, v++) {
            if(!*h) { h++; continue; }
            unsigned c = g3_page;
            for(int k = *h++; k; k = node[k].next) {
                node_t const *n = &node[k];
                int a = n->a & 63;
                if(a == 32) { c = n->c; continue; }
                if(a == BOXLINE) {          /* the box's lines let a trace of what is behind through (measured) */
                    int r_ = n->c >> 11, g_ = n->c >> 5 & 63, b_ = n->c & 31;
                    r_ += (((int)(c >> 11) - r_) * 3 + 32) >> 6; g_ += (((int)(c >> 5 & 63) - g_) * 3 + 32) >> 6; b_ += (((int)(c & 31) - b_) * 3 + 32) >> 6;
                    c = r_ << 11 | g_ << 5 | b_;
                    continue;
                }
                unsigned rb = c & 0xf81f, g = c & 0x07e0;
                rb += ((n->c & 0xf81f) - rb) * a >> 5;
                g += ((n->c & 0x07e0) - g) * a >> 5;
                c = (rb & 0xf81f) | (g & 0x07e0);
            }
            *v = c;
        }
    }
}

static void bands(int y0, int y1)
{
    by0 = y0; by1 = y1;
    draw_band();
    /* too many pieces for the memory there is: half the rows at a time */
    if(full && y1 > y0) { wipe_band(); bands(y0, (y0 + y1) / 2); bands((y0 + y1) / 2 + 1, y1); return; }
    show_band();
    wipe_band();
}

bool g3_anything(void)
{
    aim();
    for(int k = 0; k < npa; k++) for(int i = 0; i < pa[k].nu * pa[k].nv; i++)
        if(!(pa[k].s[i].code & BAD) && !code_of(&pa[k].p[i])) return true;
    return false;
}

void g3_render(void)
{
    int all = npa;
    if(g3_frame_only) npa = 0;
    aim();
    bx0 = PX0; bx1 = PX1; bw = bx1 - bx0 + 1;
    fine = 48 / g3_zoom / 5 + 1;        /* (a step of the grid is about 4 pixels at Zoom Original / 2) */
    if(fine > KMAX) fine = KMAX;
    for(int k = 0; k <= fine; k++) {
        int t = 16384 * k / fine, t2 = (t * t) >> 14, t3 = (int)(((int64_t)t2 * t) >> 14);
        basis[k][0] = (2 * t2 - t - t3) / 2; basis[k][2] = (t + 4 * t2 - 3 * t3) / 2; basis[k][3] = (t3 - t2) / 2;
        basis[k][1] = 0;
        basis[k][1] = 16384 - basis[k][0] - basis[k][2] - basis[k][3];
    }
    for(int k = 0; k < npa; k++) prepare(&pa[k]);
    rules = malloc(MAXRULE * sizeof *rules + FINE2 * (sizeof *fp + sizeof *fs + sizeof *fj));
    fp = (p3_t *)(rules + MAXRULE); fj = (int32_t *)(fp + FINE2); fs = (s3_t *)(fj + FINE2);
    nrule = 0;
    if(rules) rule_all();
    head = calloc(BAND * bw, sizeof *head);
    if(!inv && (inv = malloc(NINV * sizeof *inv))) for(int k = 1; k < NINV; k++) inv[k] = (1u << 24) / k;
    for(capnode = 32000; capnode >= 4000 && !(node = malloc(capnode * sizeof *node)); capnode /= 2) ;
    if(head && node && rules && inv) for(int y = PY0; y <= PY1; y += BAND) bands(y, y + BAND - 1 > PY1 ? PY1 : y + BAND - 1);
    free(head); free(node); free(rules);
    head = NULL; node = NULL;
    npa = all;
}
