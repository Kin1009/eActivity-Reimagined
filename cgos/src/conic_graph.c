/* CG100+ (V110CONIC): Conic Graphs' Graph tab: the curve in Graph&Table's graph window
   (gt_graph.c draws the grid, axes, labels, marks and sketches; this file draws the conic over
   them through gt_extra_draw), its Tools (View Window, Graph Solve, Trace, Modify, Zoom,
   Sketch, Pan: Graph&Table's own where the app's are the same), its Trace and its Graph Solve.

   Measured on OS 02.20 (emulator, every form; frames under Conic Graphs/ in the scrape):
   - the curve is sampled as Graph&Table samples a graph of its kind: y= forms every third
     column, X= forms every third row, circles, ellipses, polar and parametric forms over the
     View Window's T,θ range in its pitch (the parametric parabolas from -π), joined by its
     3 px line; the polar and secant forms break where the denominator changes sign;
   - Trace: y= forms step x from the middle column, X= forms y from the middle row (3 px, 0.1
     on the standard window), a circle and an ellipse T from π (the AX²+AY².. circle from 0),
     polar forms θ from 0 (r=, θ= at the bottom), parametric T (T= above X=, Y=);
   - Graph Solve: per conic, Focus .. y-Intercept; a point shows the trace pointer, its name at
     the right and X=, Y= (polar forms r=, θ=), OK its coordinates, and BACK then keeps it as a
     red dot; Directrix, Axis of Symmetry and Asymptotes draw lines in the Plot/Line Color that
     stay; LEFT/RIGHT go round the points; none: "Not Found", then the Setup tab;
   - Modify: the coefficients and Step at the bottom left, the old curve thin in the Plot/Line
     Color, LEFT/RIGHT add or take Step, a number key or EXE asks for the value.
   The polar forms' Directrix shows the OS's own text (R×cos (θ-π)=P ...) and its Asymptotes
   their angle: with CG100+'s extras on, the line's equation and the true slope instead. */
#include "apps.h"
#include "conic.h"
#include "gt.h"
#include "settings.h"
#include "osfont.h"
#include "theme.h"
#include "lines.h"
#include "math2d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLUE 0x001f
#define PINK 0xf81f

//--- the window: the app's own, swapped into Graph&Table's ----------------------------------

static double win[9] = { -6.3, 6.3, 1, -3.1, 3.1, 1, 0, 2 * M_PI, M_PI / 50 }, other[9];
static int depth;
static gt_setup_t set_keep;
static bool vwin_keep, deriv_keep;
static int nfn_keep, nmark_keep;

static void get_window(double *w)
{
    w[0] = gt_xmin; w[1] = gt_xmax; w[2] = gt_xscl; w[3] = gt_ymin; w[4] = gt_ymax; w[5] = gt_yscl;
    gt_t_range(&w[6], &w[7], &w[8]);
}
static void put_window(double const *w)
{
    gt_xmin = w[0]; gt_xmax = w[1]; gt_xscl = w[2]; gt_ymin = w[3]; gt_ymax = w[4]; gt_yscl = w[5];
    gt_t_set(w[6], w[7], w[8]);
}

static void draw_extra(void);
static bool auto_range(double *w);
static void draw_tabs(void) { conic_tabs(3); }

#define NKEEP 8
static double mk_x[NKEEP], mk_y[NKEEP];
static int nmk;

/* Settings: this app's rows (settings.c, SA_CONIC) as Graph&Table's drawing reads them */
static void apply_settings(void)
{
    gt_set.grid = set_v[SI_GRID]; gt_set.axes = set_v[SI_AXES]; gt_set.coord = set_v[SI_COORD];
    gt_set.label = set_v[SI_LABEL]; gt_set.showeq = set_v[SI_SHOWEQ]; gt_set.plot = set_v[SI_PLOTCOL];
    gt_set.sketch = set_v[SI_SKETCH]; gt_set.plot_type = set_v[SI_DRAWTYPE];
    gt_show_vwin = set_v[SI_VWIN]; gt_derivative = set_v[SI_DERIV];
}

static bool whole_keep;
void conic_graph_enter(void)
{
    if(depth++) return;
    get_window(other);
    put_window(win);
    set_keep = gt_set; vwin_keep = gt_show_vwin; deriv_keep = gt_derivative;
    apply_settings();
    nfn_keep = gt_nfn; nmark_keep = gt_nmark;
    gt_nfn = 0; gt_nmark = 0;
    for(int i = 0; i < nmk; i++) gt_keep_mark(mk_x[i], mk_y[i]);
    gt_extra_draw = draw_extra;
    gt_auto_range = auto_range;
    gt_tabs_draw = draw_tabs;
    gt_status_draw = conic_status;
    whole_keep = popup_whole_frame;
    popup_whole_frame = true;           /* (measured: the graph's popups are Graph&Table's) */
}

void conic_graph_leave(void)
{
    if(--depth) return;
    get_window(win);
    put_window(other);
    gt_set = set_keep; gt_show_vwin = vwin_keep; gt_derivative = deriv_keep;
    gt_nfn = nfn_keep; gt_nmark = 0; (void)nmark_keep;
    gt_extra_draw = NULL;
    gt_auto_range = NULL;
    gt_tabs_draw = NULL;
    gt_status_draw = NULL;
    gt_graph_full = false;
    popup_whole_frame = whole_keep;
}

void conic_window(double *w, bool set)
{
    if(set) { memcpy(win, w, sizeof win); if(!(win[8] > 0)) win[8] = M_PI / 50; }
    else if(depth) get_window(w);
    else memcpy(w, win, sizeof win);
}

bool conic_view_window(void (*under)(void), bool with_draw)
{
    conic_graph_enter();
    bool r = gt_view_window(under, with_draw);
    conic_graph_leave();
    return r;
}

//--- the conic's shape ----------------------------------------------------------------------

/* What a form's values make, in x and y: the vertex or centre (h, k); a parabola's a
   (x = a(y-k)²+h when horiz, else y = a(x-h)²+k); a circle's r; an ellipse's or hyperbola's
   half axes along x (A) and y (B), a hyperbola opening up and down when vert. Polar forms with
   E and P: the focus at the pole, the axis towards angle phi, as = EP/(1-E²) (signed) */
typedef struct {
    int kind;
    bool polar, horiz, vert;
    double h, k, a, r, A, B;
    int pf;                     /* 0 1-Ecos, 1 1+Ecos, 2 1-Esin, 3 1+Esin; -1 not one */
    double E, P, phi, as;
} geo_t;

static double ang_unit(double rad)
{
    return ev_angle == ANGLE_DEG ? rad * 180 / M_PI : ev_angle == ANGLE_GRA ? rad * 200 / M_PI : rad;
}
static double to_rad(double t)
{
    return ev_angle == ANGLE_DEG ? t * M_PI / 180 : ev_angle == ANGLE_GRA ? t * M_PI / 200 : t;
}

static geo_t geo_of(int f, double const *c)
{
    geo_t g = { .kind = conic_forms[f].kind, .polar = conic_forms[f].type == CN_POLAR, .pf = -1 };
    double A = c[0], B = c[1], C = c[2], D = c[3];
    switch(f) {
    case 0: g.horiz = true; g.a = A; g.k = B; g.h = C; break;
    case 1: g.horiz = true; g.a = A; g.k = -B / (2 * A); g.h = C - B * B / (4 * A); break;
    case 2: g.a = A; g.h = B; g.k = C; break;
    case 3: g.a = A; g.h = -B / (2 * A); g.k = C - B * B / (4 * A); break;
    case 4: g.h = A; g.k = B; g.r = C; break;
    case 5: g.h = -B / (2 * A); g.k = -C / (2 * A); g.r = sqrt(B * B + C * C - 4 * A * D) / (2 * A); break;
    case 6: case 7: g.A = A; g.B = B; g.h = C; g.k = D; break;
    case 8: g.vert = true; g.B = A; g.A = B; g.k = C; g.h = D; break;
    case 13: g.h = A; g.k = 0; g.r = fabs(A); break;
    case 14: g.h = 0; g.k = A; g.r = fabs(A); break;
    case 15: g.h = B * cos(to_rad(C)); g.k = B * sin(to_rad(C)); g.r = fabs(A); break;
    case 24: g.horiz = true; g.a = A; g.h = B; g.k = C; break;
    case 25: g.a = A; g.h = B; g.k = C; break;
    case 26: g.h = A; g.k = B; g.r = C; break;
    case 27: case 28: g.A = A; g.B = B; g.h = C; g.k = D; break;
    case 29: g.vert = true; g.B = A; g.A = B; g.h = C; g.k = D; break;
    }
    if(g.polar && f != 13 && f != 14 && f != 15) {
        static double const phis[4] = { 0, M_PI, M_PI / 2, 3 * M_PI / 2 };
        g.pf = (f - 9) % 4;
        if(f >= 16) g.pf = (f - 16) % 4;
        g.E = A; g.P = B; g.phi = phis[g.pf];
        double ux = cos(g.phi), uy = sin(g.phi);
        ux = fabs(ux) < 1e-12 ? 0 : ux; uy = fabs(uy) < 1e-12 ? 0 : uy;
        if(g.kind == CK_PARABOLA) {
            /* the vertex half way from the pole to the directrix (at distance P, behind) */
            double p = g.P / 2;          /* focus - vertex, along u */
            g.h = -p * ux; g.k = -p * uy;
            g.horiz = ux != 0;
            g.a = 1 / (4 * p) * (g.horiz ? ux : uy);
        }
        else {
            g.as = g.E * g.P / (1 - g.E * g.E);
            g.h = g.as * g.E * ux; g.k = g.as * g.E * uy;
            double maj = fabs(g.as), mnr = fabs(g.as) * sqrt(fabs(1 - g.E * g.E));
            g.A = ux != 0 ? maj : mnr;
            g.B = ux != 0 ? mnr : maj;
            g.vert = ux == 0;
        }
    }
    return g;
}

/* a polar form's r at θ (radians); false where the denominator is 0 */
static bool polar_r(int f, double const *c, double t, double *r)
{
    double d;
    switch(f) {
    case 13: *r = 2 * c[0] * cos(t); return true;
    case 14: *r = 2 * c[0] * sin(t); return true;
    case 15: {
        double b = c[1], s = t - to_rad(c[2]), q = c[0] * c[0] - b * b * sin(s) * sin(s);
        if(q < 0) return false;
        *r = b * cos(s) + sqrt(q);
        return true;
    }
    }
    int pf = (f >= 16 ? f - 16 : f - 9) % 4;
    d = pf == 0 ? 1 - c[0] * cos(t) : pf == 1 ? 1 + c[0] * cos(t) : pf == 2 ? 1 - c[0] * sin(t) : 1 + c[0] * sin(t);
    if(fabs(d) < 1e-13) return false;
    *r = c[0] * c[1] / d;
    return true;
}

//--- drawing --------------------------------------------------------------------------------

static int row_of(double ry) { return ry < -2000 ? -2000 : ry > 2000 ? 2000 : (int)floor(ry + 0.5 - 1e-7); }
static int col_of(double cx) { return cx < -2000 ? -2000 : cx > 2000 ? 2000 : (int)floor(cx + 0.5 + 1e-7); }     /* (measured: a half goes right) */
static double frow(double y) { return GY1 - (y - gt_ymin) / (gt_ymax - gt_ymin) * (GY1 - GY0); }
static double fcol(double x) { return GX0 + (x - gt_xmin) / (gt_xmax - gt_xmin) * (GX1 - GX0); }

static int seg_style;
static uint16_t seg_col;
static int seg_n;
static void seg(int x0, int y0, int x1, int y1)
{
    if(gt_set.plot_type) { gt_dot3(x1, y1, seg_col); return; }      /* Settings > Draw Type > Plot */
    gt_step(1, x0, y0, x1, y1, seg_col, seg_style);
    seg_n++;
}

/* y = f(x), branch s (a hyperbola's two halves) */
static bool y_of(geo_t const *g, int s, double x, double *y)
{
    if(g->kind == CK_PARABOLA) { *y = g->a * (x - g->h) * (x - g->h) + g->k; return true; }
    double u = (x - g->h) / g->A;               /* (Y-K)²/B² - (X-H)²/A² = 1 */
    *y = g->k + (s ? -1 : 1) * g->B * sqrt(1 + u * u);
    return true;
}
static bool x_of(geo_t const *g, int s, double y, double *x)
{
    if(g->kind == CK_PARABOLA) { *x = g->a * (y - g->k) * (y - g->k) + g->h; return true; }
    double u = (y - g->k) / g->B;
    *x = g->h + (s ? -1 : 1) * g->A * sqrt(1 + u * u);
    return true;
}

/* How a form is drawn and traced */
enum { DR_Y, DR_X, DR_T, DR_POLAR, DR_PARAM };
static int draw_way(int f)
{
    if(f == 2 || f == 3 || f == 8) return DR_Y;
    if(f == 0 || f == 1 || f == 7) return DR_X;
    if(f == 4 || f == 5 || f == 6) return DR_T;
    if(f >= 9 && f <= 23) return DR_POLAR;
    return DR_PARAM;
}
static int branches(int f) { return f == 7 || f == 8 ? 2 : 1; }

/* the point at T (DR_T, DR_PARAM: radians or the angle unit as T is) */
static bool t_point_raw(int f, geo_t const *g, double const *c, double t, double *x, double *y)
{
    double tr = to_rad(t);
    switch(f) {
    case 4: case 5: case 15: case 26: *x = g->h + g->r * cos(tr); *y = g->k + g->r * sin(tr); return true;
    case 6: case 27: *x = g->h + c[0] * cos(tr); *y = g->k + c[1] * sin(tr); return true;
    case 24: *x = c[1] + c[0] * t * t; *y = c[2] + t; return true;
    case 25: *x = c[1] + t; *y = c[2] + c[0] * t * t; return true;
    case 28: case 29: {
        double cs = cos(tr);
        if(fabs(cs) < 1e-13) return false;
        double sec = 1 / cs, tn = tan(tr);
        if(f == 28) { *x = c[2] + c[0] * sec; *y = c[3] + c[1] * tn; }
        else { *x = c[2] + c[1] * tn; *y = c[3] + c[0] * sec; }
        return true;
    }
    }
    double r;
    if(!polar_r(f, c, tr, &r)) return false;
    *x = r * cos(tr); *y = r * sin(tr);
    return true;
}
/* ... with sin π = 0, as Casio's decimals have it */
static bool t_point(int f, geo_t const *g, double const *c, double t, double *x, double *y)
{
    if(!t_point_raw(f, g, c, t, x, y)) return false;
    double big = fabs(g->h) + fabs(g->k) + fabs(g->r) + fabs(g->A) + fabs(g->B);
    if(fabs(*x) < 1e-13 * (big + 1)) *x = 0;
    if(fabs(*y) < 1e-13 * (big + 1)) *y = 0;
    return true;
}
/* the sign that breaks a curve: a polar form's denominator, a secant's cosine */
static int t_side(int f, double const *c, double t)
{
    double tr = to_rad(t);
    if(f == 28 || f == 29) return cos(tr) >= 0;
    if(f >= 9 && f <= 12) return 1;
    if(f >= 16) {
        int pf = (f - 16) % 4;
        double d = pf == 0 ? 1 - c[0] * cos(tr) : pf == 1 ? 1 + c[0] * cos(tr) : pf == 2 ? 1 - c[0] * sin(tr) : 1 + c[0] * sin(tr);
        return d >= 0;
    }
    return 1;
}
static void t_range(int f, double *lo, double *hi, double *pitch)
{
    (void)f;
    gt_t_range(lo, hi, pitch);
}
/* (measured: drawing a parametric parabola turns the window's T from 0 .. 2π to -π .. π, for good) */
void conic_window_for(int f)
{
    gt_t_follow(win + 6);
    double pi = ev_angle == ANGLE_DEG ? 180 : ev_angle == ANGLE_GRA ? 200 : M_PI;
    if((f == 24 || f == 25) && win[6] == 0 && fabs(win[7] - 2 * pi) < 1e-9) { win[6] = -pi; win[7] = pi; }
}

/* V200SMOOTH: the form being drawn, as gt.h's gt_ln_curve and gt_ln_param ask for it */
static struct { int f, s; geo_t g; double const *c; } cu;
static bool cu_y(double col, double *row) { double y; y_of(&cu.g, cu.s, gt_frac_x(col), &y); *row = frow(y); return true; }
static bool cu_x(double row, double *col) { double x; x_of(&cu.g, cu.s, gt_frac_y(row), &x); *col = fcol(x); return true; }
static bool cu_t(double t, double *x, double *y)
{
    if(!t_point(cu.f, &cu.g, cu.c, t, x, y)) return false;
    *x = fcol(*x); *y = frow(*y);
    return fabs(*x) < 1e9 && fabs(*y) < 1e9;
}
static int cu_side(double t) { return t_side(cu.f, cu.c, t); }
static void curve(int f, double const *c, uint16_t col, int style)
{
    geo_t g = geo_of(f, c);
    if(ln_smooth() && !gt_set.plot_type) {
        cu.f = f; cu.c = c; cu.g = g;
        int w = draw_way(f);
        double a, b, p;
        t_range(f, &a, &b, &p);
        if(w != DR_Y && w != DR_X) {
            if(!(p > 0) || b < a || gt_ln_param(cu_t, cu_side, a, b, p, col, style)) return;
        }
        else {
            bool done = true;
            for(cu.s = 0; cu.s < branches(f); cu.s++) done = done && gt_ln_curve(w == DR_Y ? cu_y : cu_x, w == DR_X, col, style);
            if(done) return;
        }
    }
    seg_col = col; seg_style = style;
    int way = draw_way(f);
    if(way == DR_Y) {
        for(int s = 0; s < branches(f); s++) {
            double pr = 0;
            for(int x = CX0; x <= CX1; x += 3) {
                double y, r;
                y_of(&g, s, gt_col_x(x), &y);
                r = frow(y);
                bool out = x > CX0 && ((r < PY0 - 2 && pr < PY0 - 2) || (r > PY1 + 2 && pr > PY1 + 2));
                if(x > CX0 && !out) seg(x - 3, row_of(pr), x, row_of(r));
                else if(x == CX0 && gt_set.plot_type) gt_dot3(x, row_of(r), col);
                pr = r;
            }
        }
        return;
    }
    if(way == DR_X) {
        int n = (PY1 - PY0) / 3 + 1;
        for(int s = 0; s < branches(f); s++) {
            int px = 0, py = 0;
            for(int k = 0; k < n; k++) {
                double y = gt_row_y(PY1 - 3 * k), x;
                x_of(&g, s, y, &x);
                int cx = col_of(fcol(x)), cy = PY1 - 3 * k;
                if(k) seg(px, py, cx, cy);
                px = cx; py = cy;
            }
        }
        return;
    }
    double lo, hi, pitch;
    t_range(f, &lo, &hi, &pitch);
    if(!(pitch > 0) || hi < lo) return;
    int n = (int)((hi - lo) / pitch + 1.5);
    if(n > 2000) n = 2000;
    int px = 0, py = 0, side = -1;
    bool have = false;
    for(int k = 0; k < n; k++) {
        double t = lo + k * pitch, x, y;
        if(t > hi) t = hi;
        int sd = t_side(f, c, t);
        if(!t_point(f, &g, c, t, &x, &y)) { have = false; continue; }
        int cx = col_of(fcol(x)), cy = row_of(frow(y));
        /* (measured: across an asymptote no line, unless one end is in the window: Zoom Auto's) */
        bool seen = (px >= PX0 && px <= PX1 && py >= PY0 && py <= PY1) || (cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1);
        if(have && (sd == side || seen)) seg(px, py, cx, cy);
        else { if(style == GT_THIN) gt_plot(cx, cy, col); else gt_dot3(cx, cy, col); }
        px = cx; py = cy; have = true; side = sd;
    }
}

/* Zoom Auto (measured): a y= form keeps the x range and takes the curve's y range over it, an X= form
   the other way round, the rest the box their T,θ points fill */
static void grow(double v, double *lo, double *hi)
{
    if(!(fabs(v) < 1e50)) return;
    if(v < *lo) *lo = v;
    if(v > *hi) *hi = v;
}
static bool auto_range(double *w)
{
    int f = conic_form, way = draw_way(f);
    double const *c = conic_co[f];
    geo_t g = geo_of(f, c);
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300, x, y;
    if(!conic_valid(f)) return false;
    if(way == DR_Y) {
        x0 = w[0]; x1 = w[1];
        for(int s = 0; s < branches(f); s++)
            for(int i = GX0; i <= GX1; i++) { y_of(&g, s, gt_col_x(i), &y); grow(y, &y0, &y1); }
    }
    else if(way == DR_X) {
        y0 = w[2]; y1 = w[3];
        for(int s = 0; s < branches(f); s++)
            for(int i = GY0; i <= GY1; i++) { x_of(&g, s, gt_row_y(i), &x); grow(x, &x0, &x1); }
    }
    else {
        double lo, hi, pitch;
        t_range(f, &lo, &hi, &pitch);
        if(!(pitch > 0)) return false;
        for(int k = 0; k <= 2000 && lo + k * pitch <= hi + 1e-9 * pitch; k++)
            if(t_point(f, &g, c, lo + k * pitch, &x, &y)) { grow(x, &x0, &x1); grow(y, &y0, &y1); }
    }
    if(!(x0 < x1) || !(y0 < y1)) return false;
    w[0] = x0; w[1] = x1; w[2] = y0; w[3] = y1;
    return true;
}

/* the lines Graph Solve leaves (Directrix, Axis of Symmetry, Asymptotes): through (x, y) with
   slope m, or upright where vert */
typedef struct { double x, y, m; bool vert; } kline_t;
static kline_t kl[NKEEP];
static int nkl;
static bool modify_on, modify_prev;
static double modify_old[4];

static void line_draw(kline_t const *l, uint16_t c)
{
    int const b[4] = { PX0, PY0, PX1, PY1 };        /* V200SMOOTH */
    double u = PX0 - 1, v = PX1 + 1;
    if(l->vert ? ln_line(b, fcol(l->x), PY0 - 1, fcol(l->x), PY1 + 1, c, GT_NORMAL)
       : ln_line(b, u, frow(l->y + l->m * (gt_frac_x(u) - l->x)), v, frow(l->y + l->m * (gt_frac_x(v) - l->x)), c, GT_NORMAL)) return;
    if(l->vert) { int x = col_of(fcol(l->x)); gt_curve_line(x, PY0, x, PY1, c); return; }
    double x0 = gt_col_x(PX0), x1 = gt_col_x(PX1);
    int r0 = row_of(frow(l->y + l->m * (x0 - l->x))), r1 = row_of(frow(l->y + l->m * (x1 - l->x)));
    if(l->m < 0 && r1 - r0 < PX1 - PX0) gt_curve_line(PX1, r1, PX0, r0, c);       /* (measured) */
    else gt_curve_line(PX0, r0, PX1, r1, c);
}

/* Where a Graph Solve point's coordinates go, and a kept point's: right and above, left and above, right
   and below, left and below or left beside, whichever covers the fewest pixels of the graph drawn so far, without the
   kept points (measured: 47 points in the emulator; a kept point's label on the left counts one column
   more). In draw_extra: the curves and lines are there, the guides, points and labels not yet */
static void label_place(int cx, int cy, int w, bool kept, int *tx, int *ty)
{
    int least = 1 << 30;
    static char const ord[] = "aAbBC";       /* above, below, beside; capitals: at the left */
    for(int i = 0; ord[i]; i++) {
        char o = ord[i];
        bool l = o < 'a';
        o |= 32;
        int x = l ? cx - 8 - w : cx + 8, y = o == 'a' ? cy - 11 : o == 'b' ? cy + 2 : cy - 5, n = 0;
        if(x + w > PX1 + 1) continue;
        int c0 = l || kept ? x : x - 1, c1 = c0 + w;
        for(int r = y; r < y + 10; r++)
            for(int c = c0; c < c1; c++)
                if(c >= PX0 && c <= PX1 && r >= PY0 && r <= PY1) n += gint_vram[DWIDTH * (FR_Y + r) + FR_X + c] != OS_WHITE;
        if(o == 'c' && gt_sx(0) < x) n += w * 2 / 3;   /* (its own dotted line to the axis runs through it) */
        if(n < least) { least = n; *tx = x; *ty = y; }
    }
}
static void point_text(double x, double y, char *out, int size);
static bool shown;                 /* Graph Solve's point has its coordinates: (shown_px, shown_py), placed at (lab_x, lab_y) */
static double shown_px, shown_py;
static int lab_x, lab_y;

static void conic_marks_clear(void) { nmk = nkl = 0; if(depth) gt_nmark = 0; }

static void draw_extra(void)
{
    static double at[4];
    if(at[0] != gt_xmin || at[1] != gt_xmax || at[2] != gt_ymin || at[3] != gt_ymax) {
        if(at[0] != at[1]) conic_marks_clear();     /* (measured: a pan or zoom takes them away) */
        at[0] = gt_xmin; at[1] = gt_xmax; at[2] = gt_ymin; at[3] = gt_ymax;
    }
    if(!gt_nmark && nmk) conic_marks_clear();      /* (a zoom that moved nothing) */
    int f = conic_form;
    if(modify_on && modify_prev) curve(f, modify_old, popup_colours[gt_set.plot % POPUP_COLOURS], GT_THIN);
    if(conic_valid(f)) curve(f, conic_co[f], popup_colours[conic_colour % POPUP_COLOURS], GT_NORMAL);
    for(int i = 0; i < nkl; i++) line_draw(&kl[i], popup_colours[gt_set.plot % POPUP_COLOURS]);
    char t[40];
    for(int i = 0; i < gt_nmark; i++) {
        int cx = gt_sx(gt_mark_x[i]), cy = gt_sy(gt_mark_y[i]), x = 0, y = 0;
        point_text(gt_mark_x[i], gt_mark_y[i], t, sizeof t);
        label_place(cx, cy, os_text_width(OSF_SMALL, t), true, &x, &y);
        gt_mark_left[i] = x < cx;
        gt_mark_dy[i] = (int8_t)(y - cy);
    }
    if(shown) {
        point_text(shown_px, shown_py, t, sizeof t);
        label_place(gt_sx(shown_px), gt_sy(shown_py), os_text_width(OSF_SMALL, t), false, &lab_x, &lab_y);
    }
}

void conic_graph_reset(void)
{
    conic_marks_clear();
    gt_sketch_clear();
}

//--- labels and readouts --------------------------------------------------------------------

/* the form as the OS writes it at the top left, in blue (measured: the list's text, moved) */
#define num_text gt_num_text
#define cell_text gt_cell_text
static void point_text(double x, double y, char *out, int size)
{
    char a[24], b[24];
    cell_text(x, a, sizeof a);
    cell_text(y, b, sizeof b);
    snprintf(out, size, "(%s,%s)", a, b);
}

/* the form at the top left, with the readouts' white shadow (measured: its letters, not a fraction's line) */
static void formula_label(void)
{
    if(!gt_set.showeq) return;
    int m = conic_label_of[conic_form], dx = 0, dy = 0;
    if(m == 255) { m = conic_text_of[conic_form]; dx = -15; dy = 12; }
    conic_mask_shadow(m, dx, dy);
    conic_mask(m, dx, dy, BLUE);
}

static void readout(int x, int y, char const *head, double v)
{
    char t[48], a[24];
    num_text(v, a, sizeof a);
    snprintf(t, sizeof t, "%s=%s", head, a);
    gt_readout(x, y, OS_BLACK, t);
}
static void readout_err(int x, int y, char const *head)
{
    char t[24];
    snprintf(t, sizeof t, "%s=ERROR", head);
    gt_readout(x, y, OS_BLACK, t);
}
#define THETA "\xE6\x47"

/* a point's polar readouts: r >= 0 and θ in 0 .. 2π (as the angle unit has it) */
static void polar_readouts(double x, double y, bool raw, double rr, double tt)
{
    double r = hypot(x, y), t = r == 0 ? 0 : atan2(y, x);
    if(t < 0) t += 2 * M_PI;
    if(fabs(t - 2 * M_PI) < 1e-12) t = 0;
    if(raw) { r = rr; t = tt; }
    readout(0, at_bottom(198), "r", r);
    readout(at_mid_x(192), at_bottom(198), THETA, ang_unit(t));
}

static void keep_mark(double x, double y)
{
    if(nmk < NKEEP) { mk_x[nmk] = x; mk_y[nmk] = y; nmk++; }
    gt_keep_mark(x, y);
}

static void coords_beside(double x, double y)
{
    char t[40];
    point_text(x, y, t, sizeof t);
    int cx = gt_sx(x), cy = gt_sy(y);
    int w = os_text_width(OSF_SMALL, t);
    (void)w;
    gt_point_label(cx, cy, t);          /* (measured: always at the right, cut off at the edge) */
}

static void name_right(char const *what)
{
    char const *nl = strchr(what, '\n');
    if(nl) {
        char a[24];
        int n = (int)(nl - what);
        memcpy(a, what, n); a[n] = 0;
        gt_readout(at_right(379) - os_text_width(OSF_MENU, a), at_bottom(150), OS_BLACK, a);
        what = nl + 1;
    }
    gt_readout(at_right(379) - os_text_width(OSF_MENU, what), at_bottom(174), OS_BLACK, what);
}

//--- Trace ----------------------------------------------------------------------------------

static void trace(void)
{
    int f = conic_form, way = draw_way(f), s = 0;
    double const *c = conic_co[f];
    geo_t g = geo_of(f, c);
    double lo, hi, pitch;
    t_range(f, &lo, &hi, &pitch);
    int col = GX0 + (GX1 - GX0) / 2, row = GY0 + (GY1 - GY0) / 2, k = 0;
    double t0 = (f == 4 || f == 6) ? ang_unit(M_PI) : lo;
    if(f == 4 || f == 6) { hi = t0 + (hi - lo); lo = t0; }     /* (measured: from π, once round) */
    key_wait_release();
    while(1) {
        double x = 0, y = 0, t = t0 + k * pitch;
        bool ok = true;
        if(way == DR_Y) { x = gt_col_x(col); y_of(&g, s, x, &y); }
        else if(way == DR_X) { y = gt_row_y(row); x_of(&g, s, y, &x); }
        else ok = t_point(f, &g, c, t, &x, &y);
        if(ok && !(fabs(x) < 1e15 && fabs(y) < 1e15)) ok = false;
        gt_guide_on = ok && ((gt_sy(y) >= PY0 && gt_sy(y) <= PY1) || (gt_sx(x) >= PX0 && gt_sx(x) <= PX1)); gt_guide_x = x; gt_guide_y = y;
        gt_draw_bare();
        gt_guide_on = false;
        os_status(&img_gt_status_trace);
        formula_label();
        if(ok) {
            int cx = gt_sx(x), cy = gt_sy(y);
            gt_pointer(cx, cy, PINK);
            gt_plot(cx, cy, OS_WHITE);
            if(gt_set.coord) coords_beside(x, y);
        }
        if(gt_set.coord) {
            if(f == 15) polar_readouts(x, y, false, 0, 0);     /* (measured: its point goes round the circle's own centre) */
            else if(way == DR_POLAR) {
                double r;
                if(polar_r(f, c, to_rad(t), &r)) readout(0, at_bottom(198), "r", r);
                else readout_err(0, at_bottom(198), "r");
                readout(at_mid_x(192), at_bottom(198), THETA, t);
            }
            else {
                if(way == DR_PARAM) readout(0, at_bottom(174), "T", t);
                if(ok) { readout(0, at_bottom(198), "X", x); readout(at_mid_x(192), at_bottom(198), "Y", y); }
                else { readout_err(0, at_bottom(198), "X"); readout_err(at_mid_x(192), at_bottom(198), "Y"); }
            }
        }
        dupdate();
        int key = key_wait();
        if(key == K_BACK || key == K_AC) break;
        if(key == K_HOME) { conic_go_home = true; break; }
        if((key == K_OK || key == K_EXE) && ok) { keep_mark(x, y); continue; }     /* (measured: a red point that stays) */
        int d = key == K_RIGHT ? 1 : key == K_LEFT ? -1 : 0;
        if(way == DR_Y) col += 3 * d;
        else if(way == DR_X) row -= 3 * d;
        else if(d > 0 && t0 + (k + 1) * pitch <= hi + 1e-9 * fabs(pitch)) k++;
        else if(d < 0 && k > 0) k--;
        if((key == K_UP || key == K_DOWN) && branches(f) > 1) s ^= 1;
    }
}

//--- Graph Solve ----------------------------------------------------------------------------

enum { GS_FOCUS, GS_DIRECTRIX, GS_VERTEX, GS_SYMMETRY, GS_LATUS, GS_ECC, GS_XICEPT, GS_YICEPT,
       GS_CENTER, GS_RADIUS, GS_ASYMPTOTES };
static uint8_t const gs_lists[4][8] = {
    { GS_FOCUS, GS_DIRECTRIX, GS_VERTEX, GS_SYMMETRY, GS_LATUS, GS_ECC, GS_XICEPT, GS_YICEPT },
    { GS_CENTER, GS_RADIUS, GS_XICEPT, GS_YICEPT },
    { GS_FOCUS, GS_VERTEX, GS_CENTER, GS_ECC, GS_XICEPT, GS_YICEPT },
    { GS_FOCUS, GS_VERTEX, GS_CENTER, GS_ASYMPTOTES, GS_ECC, GS_XICEPT, GS_YICEPT } };
static uint8_t const gs_count[4] = { 8, 4, 6, 7 };
static char const *const gs_item[11] = { "Focus", "Directrix", "Vertex", "Axis of Symmetry", "Latus Rectum",
    "Eccentricity", "x-Intercept", "y-Intercept", "Center", "Radius", "Asymptotes" };
static char const *const gs_name[11] = { "FOCUS", "DIRECTRIX", "VERTEX", "SYMMETRY", "LATUS\nRECTUM",
    "ECCENTRICITY", "X-ICEPT", "Y-ICEPT", "CENTER", "RADIUS", "ASYMPTOTES" };

#define NPT 4
typedef struct { double x, y; bool raw; double r, t; } gpt_t;

/* a polar EP form's point at θ (radians), false where there is none */
static bool polar_pt(int f, double const *c, double t, gpt_t *p)
{
    double r;
    if(!polar_r(f, c, t, &r)) return false;
    *p = (gpt_t){ r * cos(t), r * sin(t) };
    if(fabs(p->x) < 1e-12) p->x = 0;
    if(fabs(p->y) < 1e-12) p->y = 0;
    return true;
}

static int sort_add(gpt_t *pt, int n, double x, double y, bool by_y)
{
    gpt_t p = { x, y };
    int i = n;
    while(i > 0 && (by_y ? pt[i - 1].y > y : pt[i - 1].x > x)) { pt[i] = pt[i - 1]; i--; }
    pt[i] = p;
    return n + 1;
}

/* the points of x = 0 or y = 0 on the curve (axis 0: y = 0, x-Intercept) */
static int intercepts(int f, geo_t const *g, double const *c, int axis, gpt_t *pt)
{
    int n = 0;
    if(g->pf >= 0) {          /* (measured: along the axis θ = φ+π first, across it θ ascending) */
        bool along = (axis == 0) == (g->pf < 2);
        double ts[2];
        if(along) { ts[0] = g->phi + M_PI; ts[1] = g->phi; }
        else { ts[0] = axis == 0 ? 0 : M_PI / 2; ts[1] = ts[0] + M_PI; }
        for(int i = 0; i < 2; i++) {
            gpt_t p;
            if(!polar_pt(f, c, fmod(ts[i], 2 * M_PI), &p)) continue;
            if(n && fabs(p.x - pt[0].x) < 1e-12 && fabs(p.y - pt[0].y) < 1e-12) continue;
            pt[n++] = p;
        }
        return n;
    }
    double q;
    bool by_y = axis == 1;
    /* across: u the coordinate that is 0, then the other one's solutions */
    double h = by_y ? g->k : g->h, k = by_y ? g->h : g->k;
    #define ADD(v) do { double v_ = (v); if(fabs(v_) < 1e-13) v_ = 0; n = by_y ? sort_add(pt, n, 0, v_, true) : sort_add(pt, n, v_, 0, false); } while(0)
    switch(g->kind) {
    case CK_PARABOLA:
        if(g->horiz != by_y) {           /* the axis the parabola's value is along */
            ADD(g->a * k * k + h);
        }
        else {
            q = -k / g->a;
            if(q > 1e-15) { ADD(h - sqrt(q)); ADD(h + sqrt(q)); }
            else if(fabs(q) <= 1e-15) ADD(h);
        }
        break;
    case CK_CIRCLE:
        q = g->r * g->r - k * k;
        if(q > 1e-15) { ADD(h - sqrt(q)); ADD(h + sqrt(q)); }
        else if(fabs(q) <= 1e-15) ADD(h);
        break;
    case CK_ELLIPSE: {
        double a = by_y ? g->B : g->A, b = by_y ? g->A : g->B;
        q = 1 - k * k / (b * b);
        if(q > 1e-15) { ADD(h - a * sqrt(q)); ADD(h + a * sqrt(q)); }
        else if(fabs(q) <= 1e-15) ADD(h);
        break;
    }
    case CK_HYPERBOLA: {
        double a = by_y ? g->B : g->A, b = by_y ? g->A : g->B;
        bool opens_along = g->vert == by_y;
        q = opens_along ? 1 + k * k / (b * b) : k * k / (b * b) - 1;
        if(q > 1e-15) { ADD(h - a * sqrt(q)); ADD(h + a * sqrt(q)); }
        else if(fabs(q) <= 1e-15) ADD(h);
        break;
    }
    }
    #undef ADD
    return n;
}

static void short_num(double v, char *out, int size)
{
    gt_cell_text(v, out, size);
    if(!strchr(out, '.') || strchr(out, 'E') || strchr(out, 0x0F)) return;
    int n = (int)strlen(out);
    while(n > 0 && out[n - 1] == '0') out[--n] = 0;
    if(n > 0 && out[n - 1] == '.') out[--n] = 0;
}

static void keep_line(kline_t l)
{
    for(int i = 0; i < nkl; i++)
        if(kl[i].vert == l.vert && kl[i].x == l.x && kl[i].y == l.y && kl[i].m == l.m) return;
    if(nkl < NKEEP) kl[nkl++] = l;
}

/* the polar forms' Directrix as the OS writes it (measured) */
static char const *const polar_dir[4] = { "R" CH_MUL "cos (" THETA "-" CH_PI ")=P", "R" CH_MUL "cos " THETA "=P",
    "R" CH_MUL "cos (" THETA "-(3" CH_PI ")\xBB" "2)=P", "R" CH_MUL "cos (" THETA "-" CH_PI "\xBB" "2)=P" };

static void not_found(void)
{
    popup_message("Not Found", NULL, gt_behind_graph);
    conic_next_tab = 2;
}

static int gs_pick;
static void gsolve(int item)
{
    int f = conic_form;
    double const *c = conic_co[f];
    geo_t g = geo_of(f, c);
    gpt_t pt[NPT];
    int n = 0;
    char text[48] = "";
    double fx = 0;
    switch(item) {
    case GS_FOCUS:
        if(g.pf >= 0) {
            pt[n++] = (gpt_t){ 0, 0 };
            if(g.kind != CK_PARABOLA) {
                double d = 2 * g.as * g.E;
                pt[n++] = (gpt_t){ d * cos(g.phi), d * sin(g.phi), true, d, ang_unit(g.phi) };
                if(fabs(pt[1].x) < 1e-12) pt[1].x = 0;
                if(fabs(pt[1].y) < 1e-12) pt[1].y = 0;
            }
        }
        else if(g.kind == CK_PARABOLA) {
            double p = 1 / (4 * g.a);
            pt[n++] = g.horiz ? (gpt_t){ g.h + p, g.k } : (gpt_t){ g.h, g.k + p };
        }
        else {
            double cc = g.kind == CK_ELLIPSE ? sqrt(fabs(g.A * g.A - g.B * g.B)) : sqrt(g.A * g.A + g.B * g.B);
            bool upright = g.kind == CK_ELLIPSE ? g.B > g.A : g.vert;
            if(upright) { pt[n++] = (gpt_t){ g.h, g.k + cc }; pt[n++] = (gpt_t){ g.h, g.k - cc }; }
            else { pt[n++] = (gpt_t){ g.h + cc, g.k }; pt[n++] = (gpt_t){ g.h - cc, g.k }; }
        }
        break;
    case GS_VERTEX:
        if(g.kind == CK_PARABOLA) pt[n++] = (gpt_t){ g.h, g.k };
        else if(g.kind == CK_ELLIPSE) {
            gpt_t r = { g.h + g.A, g.k }, t = { g.h, g.k + g.B }, l = { g.h - g.A, g.k }, b = { g.h, g.k - g.B };
            if(g.pf < 0) { pt[0] = r; pt[1] = t; pt[2] = l; pt[3] = b; }
            else if(g.pf < 2) { pt[0] = l; pt[1] = t; pt[2] = r; pt[3] = b; }
            else { pt[0] = b; pt[1] = l; pt[2] = t; pt[3] = r; }
            n = 4;
        }
        else if(g.pf >= 0) {
            polar_pt(f, c, fmod(g.phi + M_PI, 2 * M_PI), &pt[n]); n++;
            polar_pt(f, c, g.phi, &pt[n]); n++;
        }
        else if(g.vert) { pt[n++] = (gpt_t){ g.h, g.k + g.B }; pt[n++] = (gpt_t){ g.h, g.k - g.B }; }
        else { pt[n++] = (gpt_t){ g.h + g.A, g.k }; pt[n++] = (gpt_t){ g.h - g.A, g.k }; }
        break;
    case GS_CENTER:
        pt[n++] = (gpt_t){ g.h, g.k };
        if(fabs(pt[0].x) < 1e-12) pt[0].x = 0;
        if(fabs(pt[0].y) < 1e-12) pt[0].y = 0;
        break;
    case GS_XICEPT: n = intercepts(f, &g, c, 0, pt); break;
    case GS_YICEPT: n = intercepts(f, &g, c, 1, pt); break;
    case GS_DIRECTRIX: {
        double p = 1 / (4 * g.a);
        double at = g.horiz ? g.h - p : g.k - p;
        keep_line((kline_t){ at, at, 0, g.horiz });
        if(g.pf >= 0 && !os_extras) snprintf(text, sizeof text, "%s", polar_dir[g.pf]);
        else { char a[24]; num_text(at, a, sizeof a); snprintf(text, sizeof text, "%s=%s", g.horiz ? "X" : "Y", a); }
        break;
    }
    case GS_SYMMETRY: {
        double at = g.horiz ? g.k : g.h;
        keep_line((kline_t){ at, at, 0, !g.horiz });
        char a[24];
        num_text(at, a, sizeof a);
        snprintf(text, sizeof text, "%s=%s", g.horiz ? "Y" : "X", a);
        break;
    }
    case GS_LATUS: fx = fabs(1 / g.a); { char a[24]; num_text(fx, a, sizeof a); snprintf(text, sizeof text, "L=%s", a); } break;
    case GS_RADIUS: { char a[24]; num_text(g.r, a, sizeof a); snprintf(text, sizeof text, "r=%s", a); } break;
    case GS_ECC: {
        double e = g.pf >= 0 ? g.E : g.kind == CK_PARABOLA ? 1 : g.kind == CK_ELLIPSE
            ? sqrt(1 - pow(fmin(g.A, g.B) / fmax(g.A, g.B), 2))
            : (g.vert ? sqrt(1 + g.A * g.A / (g.B * g.B)) : sqrt(1 + g.B * g.B / (g.A * g.A)));
        char a[24];
        num_text(e, a, sizeof a);
        snprintf(text, sizeof text, "e=%s", a);
        break;
    }
    case GS_ASYMPTOTES: {
        double m = g.B / g.A;
        keep_line((kline_t){ g.h, g.k, m, false });
        keep_line((kline_t){ g.h, g.k, -m, false });
        char a[24];
        if(g.pf >= 0 && !os_extras) short_num(g.vert ? atan(m) : atan(m), a, sizeof a);    /* (measured: the angle) */
        else short_num(m, a, sizeof a);
        snprintf(text, sizeof text, "SLOPE=\xE5\xBE%s", a);
        break;
    }
    }
    bool point = !text[0];
    if(point && n == 0) { not_found(); return; }
    int cur = 0;
    bool coords = false;
    while(1) {
        gpt_t const *p = &pt[cur];
        gt_guide_on = point; gt_guide_x = p->x; gt_guide_y = p->y;
        shown = point && coords && gt_set.coord; shown_px = p->x; shown_py = p->y;
        gt_draw_bare();
        gt_guide_on = false;
        if(point) os_status(&img_gt_status_trace);
        formula_label();
        name_right(gs_name[item]);
        bool lab = shown;
        shown = false;                /* (a popup's frame behind is without it) */
        if(point) {
            int cx = gt_sx(p->x), cy = gt_sy(p->y);
            gt_pointer(cx, cy, PINK);
            if(lab) {
                char t[40];
                point_text(p->x, p->y, t, sizeof t);
                gt_graph_label(gt_fit_x(lab_x, os_text_width(OSF_SMALL, t)), lab_y, t);
            }
            if(g.polar) polar_readouts(p->x, p->y, p->raw, p->r, p->t);
            else { readout(0, at_bottom(198), "X", p->x); readout(at_mid_x(192), at_bottom(198), "Y", p->y); }
        }
        else gt_readout(0, at_bottom(198), OS_BLACK, text);
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { conic_go_home = true; break; }
        if(k == K_BACK || k == K_AC) { if(point && coords) keep_mark(p->x, p->y); break; }
        if(!point) continue;
        if(k == K_OK || k == K_EXE) coords = true;
        if(k == K_RIGHT && n > 1) { cur = (cur + 1) % n; coords = false; }
        if(k == K_LEFT && n > 1) { cur = (cur + n - 1) % n; coords = false; }
    }
}

//--- Modify ---------------------------------------------------------------------------------

static int mod_sel;
static double mod_step = 1;
/* the value's box: empty, OK does nothing (measured); BACK leaves the value as it was */
static void modify_screen(void);
static bool ask_value(char const *label, double *v, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    bool ok;
    while((ok = popup_input(label, e, modify_screen, first))) {
        first = -1;
        if(m2_empty(e)) continue;
        char a[160];
        m2_to_ascii(e, a, sizeof a);
        if(ev_value(a, v)) break;
        popup_message(ev_message(ev_value_err ? ev_value_err : EV_SYNTAX), NULL, modify_screen);
    }
    m2_free(e);
    return ok;
}
static void modify_screen(void)
{
    static uint8_t const mark[7] = { 2, 4, 6, 7, 6, 4, 2 };
    int f = conic_form, nr = conic_forms[f].n;
    gt_draw_bare();
    bool step_row = mod_sel == nr;
    gt_status_prompt(step_row ? "Direct input only" : "Use [\xe6\x90]/[\xe6\x91]keys, or input.");
    formula_label();
    for(int i = 0; i <= nr; i++) {
        int y = at_bottom(199 - 15 * (nr - i));
        char t[40], a[24];
        double v = i < nr ? conic_co[f][i] : mod_step;
        num_text(v, a, sizeof a);
        uint16_t col = i == mod_sel ? PINK : i == nr ? BLUE : OS_BLACK;
        if(i < nr) {
            snprintf(t, sizeof t, "%c", conic_forms[f].co[i]);
            gt_readout(11, y, col, t);
            snprintf(t, sizeof t, "=%s", a);
            gt_readout(24, y, col, t);
        }
        else {
            snprintf(t, sizeof t, "Step=%s", a);
            gt_readout(10, y, col, t);
        }
        if(i == mod_sel)
            for(int d = 1; d >= 0; d--)           /* (measured: a white shadow, then the arrow) */
                for(int r = 0; r < 7; r++)
                    for(int b = 0; b < mark[r]; b++) gt_plot(2 + b + d, y + 4 + r + d, d ? OS_WHITE : PINK);
    }
    gt_readout(at_right(379) - os_text_width(OSF_MENU, "MODIFY"), at_bottom(174), OS_BLACK, "MODIFY");
}

static void modify(void)
{
    int f = conic_form, nr = conic_forms[f].n;
    mod_sel = f >= 9 && f <= 12 ? 1 : 0;
    modify_on = true;
    conic_marks_clear();                /* (measured: the kept points and lines go) */
    key_wait_release();
    while(!conic_go_home) {
        modify_screen();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { conic_go_home = true; break; }
        if(k == K_BACK || k == K_AC) break;
        if(k == K_UP || k == K_DOWN) {
            do mod_sel = (mod_sel + (k == K_UP ? nr : 1)) % (nr + 1);
            while(mod_sel < nr && f >= 9 && f <= 12 && mod_sel == 0);
            continue;
        }
        bool step_row = mod_sel == nr;
        double v = step_row ? mod_step : conic_co[f][mod_sel], was = v;
        if((k == K_LEFT || k == K_RIGHT) && !step_row) v += k == K_RIGHT ? mod_step : -mod_step;
        else if(k == K_EXE || k == K_OK || (k != K_LEFT && k != K_RIGHT && k != K_TOOLS && k != K_SETTINGS)) {
            char lab[12];
            if(step_row) snprintf(lab, sizeof lab, "Step:");
            else snprintf(lab, sizeof lab, "%c:", conic_forms[f].co[mod_sel]);
            if(!ask_value(lab, &v, k == K_EXE || k == K_OK ? -1 : k)) continue;
        }
        if(step_row) { mod_step = v; continue; }
        if(v == was) { modify_prev = false; continue; }
        double old[4];
        memcpy(old, conic_co[f], sizeof old);
        conic_store(f, mod_sel, fabs(v) < 1e-13 ? 0 : v);
        if(!conic_valid(f)) {                /* (measured: the value stays as it was) */
            conic_store(f, mod_sel, was);
            popup_message("Invalid Setting", NULL, modify_screen);
            continue;
        }
        memcpy(modify_old, old, sizeof modify_old);
        modify_prev = true;
    }
    modify_on = false;
    modify_prev = false;
}

//--- the tab --------------------------------------------------------------------------------

static void tools(void)
{
    static popitem_t const it[7] = { { "View Window", NULL, 0 },
        { "Graph Solve", NULL, POP_CHEVRON }, { "Trace", NULL, 0 }, { "Modify", NULL, 0 },
        { "Zoom", NULL, POP_CHEVRON }, { "Sketch", NULL, POP_CHEVRON }, { "Pan", NULL, 0 } };
    static popitem_t const sl[8] = { { "Clear Screen", NULL, 0 }, { "Plot", NULL, 0 }, { "Line", NULL, 0 },
        { "Circle", NULL, 0 }, { "Vertical Line", NULL, 0 }, { "Horizontal Line", NULL, 0 },
        { "Pen", NULL, 0 }, { "Text", NULL, 0 } };
    static uint8_t const sketch_of[8] = { 0, 4, 5, 6, 7, 8, 9, 10 };
    int t = 0;
    while((t = popup_list("Tools", it, 7, t, gt_behind_graph)) >= 0) {
        gt_hold_graph();
        if(t == 0) { gt_view_window(gt_behind_tool, false); gt_graph_full = true; }
        if(t == 1) {
            int kind = conic_forms[conic_form].kind;
            popitem_t gl[8];
            for(int i = 0; i < gs_count[kind]; i++) gl[i] = (popitem_t){ gs_item[gs_lists[kind][i]], NULL, 0 };
            int s = popup_list("Tools > Graph Solve", gl, gs_count[kind], 0, gt_behind_graph);
            if(s < 0) continue;
            gsolve(gs_lists[kind][s]);
            gt_graph_full = true;
        }
        if(t == 2) { trace(); gt_graph_full = true; }
        if(t == 3) { modify(); gt_graph_full = true; }
        if(t == 4) {
            if(!gt_zoom_menu(gt_behind_graph)) continue;
            gt_graph_full = true;
        }
        if(t == 5) {
            int s = popup_list("Tools > Sketch", sl, 8, 0, gt_behind_graph);
            if(s < 0) continue;
            gt_sketch(sketch_of[s]);
            gt_graph_full = true;
            if(s == 0) conic_marks_clear();
        }
        if(t == 6) { gt_pan(); gt_graph_full = true; }
        return;
    }
    if(popup_exit_key == K_HOME) conic_go_home = true;
}

void conic_graph_tab(void)
{
    conic_graph_enter();
    gt_graph_full = false;
    while(!conic_go_home) {
        gt_graph_screen();
        dupdate();
        int k = work_left() ? K_BACK : key_wait();        /* V200STOP */
        if(k == K_HOME) { conic_go_home = true; break; }
        if(k == K_BACK || k == K_PREVTAB) break;
        if(k == K_TOOLS) {
            conic_next_tab = 3;
            tools();
            gt_graph_full = true;
            if(conic_next_tab != 3) break;
            conic_next_tab = 2;
        }
        else if(k == K_SETTINGS) {
            conic_settings(gt_behind_graph);
            apply_settings();
            gt_graph_full = true;
        }
        else if(k == K_SHIFT && os_shift_unused) gt_graph_full = true;
        else if(k != K_SHIFT && k != K_ALPHA && k != K_NEXTTAB) gt_graph_key(k);
    }
    conic_graph_leave();
}
