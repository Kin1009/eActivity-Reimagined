/* CG100+ (V110GEOM, 1.1.0): Geometry (HOME badge G), built as CG100+'s other apps are (Prob Sim,
   Memory): its own screen, Casio's popups, TOOLS and Settings, its drawing kept in CG100P.VAR.

   Measured on OS 02.20 (scrape "Geometry/...", 130 frames; cgemu --os, 21 Dec 2026):
   - One drawing screen, white, under the status bar ("Deg" / "Rad" from Geometry's own Angle, or the
     selection's measurement in white from x 40). The pointer is a pink arrow, its tip at (191, 120) on
     opening: that is (0, 0), 25 px a unit, y up. An arrow moves it 3 px; held, after the first repeat,
     12 px a step (about 0.4 px a ms). With nothing drawn "Press [TOOLS]" and the TOOLS key's picture
     sit at the bottom right.
   - TOOLS: Draw, Draw Special, Option, Properties, File, View, Edit, Construct, Transformations,
     Animate (badge 0), Key Help (badge A); each submenu "Tools > ...", the lit tool's picture in a tab at
     the top right (and on the screen while that tool is on). Settings: Angle, Angle Unit, Length Unit,
     Grid, Grid Space, Axes, x10 Key, Show Option Numbers.
   - Keys (Key Help): 0 Key Help, ALPHA Select Figure, XTT Grasp, AC Deselect All, VARIABLE Measurement
     Box, x Undo/Redo, 1-9 Move Cursor, . Scroll, + Zoom In, - Zoom Out, FORMAT Zoom to Fit.
   - A tool takes its points with OK: a point under the pointer is used (it shows a box), a curve gives a
     point on it, else a new point. The first point shows as a small cross until the figure is done;
     points are lettered A, B, C... as they are made. Triangle, Isosceles Triangle, Rectangle and Square
     put a fixed figure on the screen at once (tick marks on the equal sides).
   - With no tool, OK on something selects it (thick, with handles; a point: a black box); OK on nothing
     keeps the selection; AC clears it. The status bar shows the selection's measurement, 9 significant
     digits cut (not rounded: 2 x pi x 1.2 shows 7.53982236).
   - VARIABLE: the measurement box at the bottom (its kind's picture in a tab, "^" for the kinds, the
     value, a lock, "^"); the value can be typed: the figure moves to fit it (with the lock: kept). */
#include "apps.h"
#include "settings.h"
#include "osfont.h"
#include "lang.h"
#include "math2d.h"
#include "theme.h"
#include "lines.h"
#include "vars.h"
#include "eval.h"
#include "gt.h"
#include "numfmt.h"
#include "cards.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern bopti_image_t img_ps_status, img_calc_status, img_calc_status_deg, img_geom_icons, img_geom_kinds, img_mod_alock;
bool keypad_type(cursor_t *c, int k);

#define PINK   0xf81f
#define BLUE   0x001f
#define YELLOW 0xffe0
#define CYAN   0x07ff
#define OX 191          /* the screen point of (0, 0) at the start, and the pointer's */
#define OY 120
#define TOP 23          /* the drawing's first row (under the status bar) */

//--- Pixels -------------------------------------------------------------------------------------

static void px(int x, int y, uint16_t c)
{
    if(x >= 0 && x < FR_W && y >= TOP && y < FR_H)
        gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}
static uint16_t getpx(int x, int y)
{
    return (x >= 0 && x < FR_W && y >= 0 && y < FR_H) ? gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] : 0;
}
static void bar(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }
/* V200CARET: the cursor of the two lines typed here, 3 x 22, before a character w wide: it blinks and glides as every other */
static void typed_cursor(int x, int y, int w)
{
    m2_blink_mark(x, y, x + 2, y + 21);
    bar(x, y, x + 2, y + 21, OS_BLACK);
    m2_blink_drawn();
    m2_blink_char(w);
}
static int put(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X; }
/* V200LANG: what the user wrote (a text, a point's name): never in another language */
static int put_own(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text_raw(FR_X + x, FR_Y + y, f, c, s) - FR_X; }
static void bits16(int x, int y, uint16_t const *r, int h, uint16_t c)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < 16; i++)
            if((r[j] >> (15 - i)) & 1) px(x + i, y + j, c);
}

//--- The figure -----------------------------------------------------------------------------------

/* Kinds. Points first (pt_kind), then the straight ones (x, y)-(x2, y2), then the round ones. */
enum { GK_PT, GK_ON, GK_MID, GK_INT, GK_XPT,                 /* free, on a curve (t), midpoint, crossing (c: which), moved by a transformation (b) */
       GK_SEG, GK_LINE, GK_RAY, GK_VEC, GK_PBIS, GK_PERP, GK_PAR, GK_ABIS, GK_TAN,
       GK_CIRC, GK_ARC, GK_SEMI, GK_POLY, GK_XF, GK_TEXT, GK_FUNC,    /* TEXT, FUNC: at (t, u) / y=f(x), string c */
       /* V101GEOM3: a measurement pasted on the drawing (kind mk of a, b, c, at (t, u)); an expression (string c, at
          (t, u)); Attached Angle (of lines a and b, n: which of its four places) */
       GK_MEAS, GK_EXPR, GK_ANG,
       GK_LOCK,         /* (never drawn or selected) the box's lock: measurement mk of a (and b) stays t (u) */
       GK_NK };
enum { F_SEL = 1, F_HIDE = 2, F_BAD = 4, F_LOCK = 8, F_DEAD = 16, F_AUTO = 32,
       F_GREEN = 64 };          /* V101GEOM3 (cgemu): what a transformation made of the selection is green */   /* F_AUTO: a point a figure tool made */
/* GK_XF (not drawn): a transformation, n = its kind; a, b the objects it uses; t, u its numbers */
enum { XF_REFL, XF_TRV, XF_TRS, XF_ROT, XF_DIL, XF_PREF };

typedef struct {
    uint8_t k, fl, n, mk;       /* kind, flags, polygon corners / transformation kind, measurement kind */
    int8_t z;                   /* Properties: 1 to the front, -1 to the back */
    uint8_t nf, ls;             /* V101GEOM3: Number Format (0: Fix2, else its row + 1); its own label (a string + 1; 0: none) */
    uint16_t id;                /* V101GEOM3: @id in an expression: MEAS, EXPR, ANG (never used again, as the OS) */
    uint16_t sq;                /* when it was selected (the order a tool reads them in) */
    int16_t a, b, c, lab;       /* parents (polygon: a = its first corner in vtx); lab: point letter + 1 */
    double t, u;                /* free point: x, y; on a curve: where; a lock's value */
    double x, y, x2, y2, r;     /* worked out: a point (x, y); a line through (x, y), (x2, y2); a circle (x, y) r;
                                   an arc's angles in x2, y2 */
} gob_t;

enum { M_NONE, M_XY, M_LEN, M_SLOPE, M_EQN, M_RAD, M_CIRC, M_AREA, M_ANGLE, M_PERIM, M_ARC, M_VEC, M_LABEL,
       M_SUPP, M_CONG, M_ON, M_EXPR, M_TEXT };
/* each kind's picture in geom_kinds.png (tools/geom_kinds.py) */

#define GMAX 200
#define VMAX 600
#define GSTR 96                 /* V110AUDITGRAPH: a function up to 95 characters (31 drew nothing, or a cut one); the rest 31 */
#define SMAX 40                 /* texts, functions, expressions and labels (16 up to V101GEOM2) */
/* V101GEOM2: TOOLS > Animate. An animation moves a point along the curve it is on (from t0 to t1, the curve's
   length one unit); traces are points whose places are marked while it runs; the table's columns are
   measurements taken at each step (one value each: a point's coordinates are two columns, X and Y) */
#define AMAX 8
#define TRMAX 8
#define TCMAX 26
typedef struct { int16_t p, c; double t0, t1; } ganim_t;
typedef struct { int16_t s[3]; uint8_t ns, m, j, rad; } gcol_t;     /* the selection measured, its kind, which value, Radian */
typedef struct {
    uint8_t na, ntr, ncol, times, steps;    /* times: Times + 1 (0: 10, as new); steps: 0 is 20 */
    ganim_t a[AMAX];
    int16_t tr[TRMAX];
    gcol_t col[TCMAX];
} ganims_t;
typedef struct {
    int n, nv, nlab, ids;       /* ids: the last @ number given */
    gob_t o[GMAX];
    int16_t v[VMAX];
    char s[SMAX][GSTR];
    ganims_t A;
} gfig_t;
static gfig_t *G, *U;           /* the figure, and the one Undo goes back to */
static bool undo_there;

static bool pt_kind(int k) { return k <= GK_XPT; }
static bool str_kind(int k) { return k == GK_TEXT || k == GK_FUNC || k == GK_EXPR; }
static bool txt_kind(int k) { return k == GK_TEXT || k == GK_MEAS || k == GK_EXPR; }     /* a box of text at (t, u) */
static bool meas_kind(int k) { return k >= GK_MEAS && k <= GK_ANG; }                     /* what Number Format changes, with an @ */
static bool ln_kind(int k) { return k >= GK_SEG && k <= GK_TAN; }
static bool rd_kind(int k) { return k >= GK_CIRC && k <= GK_SEMI; }

static void remember(void)      /* before a change: what Undo goes back to */
{
    if(!U) U = malloc(sizeof *U);
    if(U) { memcpy(U, G, sizeof *G); undo_there = true; }
}

static int add(int k, int a, int b, int c, double t, double u)
{
    if(G->n >= GMAX) return -1;
    gob_t *o = &G->o[G->n];
    memset(o, 0, sizeof *o);
    o->k = k; o->a = a; o->b = b; o->c = c; o->t = t; o->u = u;
    if(pt_kind(k)) o->lab = ++G->nlab;
    return G->n++;
}

static int add_poly(int16_t const *vs, int n)
{
    if(G->nv + n > VMAX || n < 2) return -1;
    int i = add(GK_POLY, G->nv, -1, -1, 0, 0);
    if(i < 0) return -1;
    memcpy(&G->v[G->nv], vs, n * sizeof *vs);
    G->nv += n;
    G->o[i].n = n;
    return i;
}

static double dist(double x0, double y0, double x1, double y1) { return hypot(x1 - x0, y1 - y0); }

/* V110GEOM: a polygon a tool draws has its sides as segments too, each picked on its own (cgemu: a
   triangle's side measures as a segment; ALPHA takes the whole figure) */
static int add_poly_sides(int16_t const *vs, int n)
{
    int i = add_poly(vs, n);
    if(i >= 0) for(int j = 0; j < n; j++) add(GK_SEG, vs[j], vs[(j + 1) % n], -1, 0, 0);
    return i;
}

/* where an object's t puts a point on it */
static void on_at(gob_t const *c, double t, double *x, double *y)
{
    if(ln_kind(c->k)) { *x = c->x + t * (c->x2 - c->x); *y = c->y + t * (c->y2 - c->y); }
    else if(c->k == GK_POLY) {
        int n = c->n, i = (int)floor(t) % n;
        if(i < 0) i += n;
        gob_t const *p = &G->o[G->v[c->a + i]], *q = &G->o[G->v[c->a + (i + 1) % n]];
        double f = t - floor(t);
        *x = p->x + f * (q->x - p->x); *y = p->y + f * (q->y - p->y);
    }
    else { *x = c->x + c->r * cos(t); *y = c->y + c->r * sin(t); }
}

/* the t of the place on c nearest (x, y) */
static double on_t(gob_t const *c, double x, double y)
{
    if(ln_kind(c->k)) {
        double dx = c->x2 - c->x, dy = c->y2 - c->y, l = dx * dx + dy * dy;
        double t = l > 0 ? ((x - c->x) * dx + (y - c->y) * dy) / l : 0;
        if(c->k != GK_LINE && c->k < GK_PBIS && t < 0) t = 0;
        if((c->k == GK_SEG || c->k == GK_VEC) && t > 1) t = 1;
        return t;
    }
    if(c->k == GK_POLY) {
        double best = 1e300, bt = 0;
        for(int i = 0; i < c->n; i++) {
            gob_t const *p = &G->o[G->v[c->a + i]], *q = &G->o[G->v[c->a + (i + 1) % c->n]];
            double dx = q->x - p->x, dy = q->y - p->y, l = dx * dx + dy * dy;
            double f = l > 0 ? ((x - p->x) * dx + (y - p->y) * dy) / l : 0;
            if(f < 0) f = 0;
            if(f > 1) f = 1;
            double d = dist(x, y, p->x + f * dx, p->y + f * dy);
            if(d < best) { best = d; bt = i + f; }
        }
        return bt;
    }
    return atan2(y - c->y, x - c->x);
}

/* where a line (or a circle) and another meet: up to two places */
static int meet(gob_t const *p, gob_t const *q, double *xs, double *ys)
{
    if(rd_kind(p->k) && ln_kind(q->k)) { gob_t const *s = p; p = q; q = s; }
    int n = 0;
    if(ln_kind(p->k) && ln_kind(q->k)) {
        double ax = p->x2 - p->x, ay = p->y2 - p->y, bx = q->x2 - q->x, by = q->y2 - q->y;
        double d = ax * by - ay * bx;
        if(fabs(d) < 1e-12) return 0;
        double s = ((q->x - p->x) * by - (q->y - p->y) * bx) / d;
        xs[0] = p->x + s * ax; ys[0] = p->y + s * ay;
        n = 1;
    }
    else if(ln_kind(p->k) && rd_kind(q->k)) {
        double dx = p->x2 - p->x, dy = p->y2 - p->y, l = hypot(dx, dy);
        if(l == 0) return 0;
        dx /= l; dy /= l;
        double fx = p->x - q->x, fy = p->y - q->y, b = fx * dx + fy * dy, c = fx * fx + fy * fy - q->r * q->r;
        double disc = b * b - c;
        if(disc < 0) return 0;
        double s = sqrt(disc);
        for(int i = 0; i < 2; i++) {
            double t = -b + (i ? s : -s);
            xs[n] = p->x + t * dx; ys[n] = p->y + t * dy; n++;
        }
    }
    else if(rd_kind(p->k) && rd_kind(q->k)) {
        double d = dist(p->x, p->y, q->x, q->y);
        if(d == 0 || d > p->r + q->r || d < fabs(p->r - q->r)) return 0;
        double a = (p->r * p->r - q->r * q->r + d * d) / (2 * d), h = sqrt(fmax(0, p->r * p->r - a * a));
        double mx = p->x + a * (q->x - p->x) / d, my = p->y + a * (q->y - p->y) / d;
        for(int i = 0; i < 2; i++) {
            double s = i ? -h : h;
            xs[n] = mx - s * (q->y - p->y) / d; ys[n] = my + s * (q->x - p->x) / d; n++;
        }
    }
    return n;
}

/* a transformation of a point */
static bool xf_apply(gob_t const *f, double *x, double *y)
{
    gob_t const *a = f->a >= 0 ? &G->o[f->a] : NULL, *b = f->b >= 0 ? &G->o[f->b] : NULL;
    if((a && (a->fl & F_BAD)) || (b && (b->fl & F_BAD))) return false;
    double X = *x, Y = *y;
    switch(f->n) {
    case XF_REFL: {         /* in line a */
        double dx = a->x2 - a->x, dy = a->y2 - a->y, l = dx * dx + dy * dy;
        if(l == 0) return false;
        double t = ((X - a->x) * dx + (Y - a->y) * dy) / l, fx = a->x + t * dx, fy = a->y + t * dy;
        *x = 2 * fx - X; *y = 2 * fy - Y;
        break;
    }
    case XF_TRV: *x = X + a->x2 - a->x; *y = Y + a->y2 - a->y; break;      /* by vector a */
    case XF_TRS: *x = X + f->t; *y = Y + f->u; break;                       /* by (t, u) */
    case XF_ROT: {          /* about point a by t radians */
        double c = cos(f->t), s = sin(f->t);
        *x = a->x + c * (X - a->x) - s * (Y - a->y); *y = a->y + s * (X - a->x) + c * (Y - a->y);
        break;
    }
    case XF_DIL: *x = a->x + f->t * (X - a->x); *y = a->y + f->t * (Y - a->y); break;
    case XF_PREF: *x = 2 * a->x - X; *y = 2 * a->y - Y; break;
    }
    return true;
}

/* work out every object from its parents (parents come first) */
static int meet(gob_t const *p, gob_t const *q, double *xs, double *ys);
static void eval_once(void)
{
    static bool nested;
    bool again = false;
    for(int i = 0; i < G->n; i++) {
        gob_t *o = &G->o[i];
        gob_t *A = o->a >= 0 && o->k != GK_POLY && o->a < i ? &G->o[o->a] : NULL;
        gob_t *B = o->b >= 0 && o->b < i ? &G->o[o->b] : NULL;
        gob_t *C = o->c >= 0 && o->c < i && (o->k == GK_ABIS || o->k == GK_MEAS) ? &G->o[o->c] : NULL;
        o->fl &= ~F_BAD;
        if((A && (A->fl & F_BAD)) || (B && (B->fl & F_BAD)) || (C && (C->fl & F_BAD))) { o->fl |= F_BAD; continue; }
        switch(o->k) {
        case GK_PT: o->x = o->t; o->y = o->u; break;
        case GK_ON: on_at(A, o->t, &o->x, &o->y); break;
        case GK_MID: o->x = (A->x + B->x) / 2; o->y = (A->y + B->y) / 2; break;
        case GK_INT: {
            double xs[2], ys[2];
            int m = meet(A, B, xs, ys);
            if(m <= o->c) { o->fl |= F_BAD; break; }
            o->x = xs[o->c]; o->y = ys[o->c];
            break;
        }
        case GK_XPT: o->x = A->x; o->y = A->y; if(!xf_apply(B, &o->x, &o->y)) o->fl |= F_BAD; break;
        case GK_SEG: case GK_LINE: case GK_RAY: case GK_VEC:
            o->x = A->x; o->y = A->y; o->x2 = B->x; o->y2 = B->y;
            break;
        case GK_PBIS:
            o->x = (A->x + B->x) / 2; o->y = (A->y + B->y) / 2;
            o->x2 = o->x - (B->y - A->y); o->y2 = o->y + (B->x - A->x);
            break;
        case GK_PERP: case GK_PAR: {     /* through point A, to line B */
            double dx = B->x2 - B->x, dy = B->y2 - B->y;
            o->x = A->x; o->y = A->y;
            if(o->k == GK_PERP) { o->x2 = A->x - dy; o->y2 = A->y + dx; }
            else { o->x2 = A->x + dx; o->y2 = A->y + dy; }
            break;
        }
        case GK_ABIS: {                 /* the angle A B C, at B */
            double a1 = atan2(A->y - B->y, A->x - B->x), a2 = atan2(C->y - B->y, C->x - B->x);
            double d = a2 - a1;
            while(d < 0) d += 2 * M_PI;
            double m = a1 + d / 2;
            o->x = B->x; o->y = B->y; o->x2 = B->x + cos(m); o->y2 = B->y + sin(m);
            break;
        }
        case GK_TAN: {                  /* to circle A at point B */
            o->x = B->x; o->y = B->y;
            o->x2 = B->x - (B->y - A->y); o->y2 = B->y + (B->x - A->x);
            break;
        }
        case GK_CIRC:
            o->x = A->x; o->y = A->y;
            o->r = dist(A->x, A->y, B->x, B->y);
            break;
        case GK_ARC: {                  /* centre A, from B to C anticlockwise */
            gob_t *Cc = &G->o[o->c];
            if(Cc->fl & F_BAD) { o->fl |= F_BAD; break; }
            o->x = A->x; o->y = A->y; o->r = dist(A->x, A->y, B->x, B->y);
            double d = dist(A->x, A->y, Cc->x, Cc->y);
            if(Cc->k == GK_PT && d > 0 && fabs(d - o->r) > 1e-12) {     /* (V101GEOM3, cgemu) its end point comes onto it */
                Cc->t = Cc->x = A->x + (Cc->x - A->x) * o->r / d; Cc->u = Cc->y = A->y + (Cc->y - A->y) * o->r / d;
                again = true;
            }
            o->x2 = atan2(B->y - A->y, B->x - A->x); o->y2 = atan2(Cc->y - A->y, Cc->x - A->x);
            while(o->y2 <= o->x2) o->y2 += 2 * M_PI;
            break;
        }
        case GK_SEMI:
            o->x = (A->x + B->x) / 2; o->y = (A->y + B->y) / 2; o->r = dist(A->x, A->y, B->x, B->y) / 2;
            o->x2 = atan2(A->y - o->y, A->x - o->x); o->y2 = o->x2 + M_PI;
            break;
        case GK_POLY:
            for(int j = 0; j < o->n; j++) if(G->o[G->v[o->a + j]].fl & F_BAD) o->fl |= F_BAD;
            break;
        case GK_ANG: {                  /* (x, y) where the two lines meet */
            double xs[2], ys[2];
            if(!A || !B || !meet(A, B, xs, ys)) { o->fl |= F_BAD; break; }
            o->x = xs[0]; o->y = ys[0];
            break;
        }
        }
    }
    if(again && !nested) { nested = true; eval_once(); nested = false; }
}

/* V101GEOM3 (cgemu): the box's locks hold while the figure moves. A dragged point stays where it is put (held);
   the other end of a locked length or radius comes along the line to it, of a locked slope to the nearest place on
   the line of that slope, a locked angle's other arm turns about the corner, its length kept; a point whose
   coordinates are locked (F_LOCK) does not move at all. */
/* Working arrays, on the heap with the figure (geom_load): the giac build has 512 KiB of static RAM for everything */
static struct { uint8_t held[GMAX]; int16_t xmemo[GMAX], map[GMAX], v2[VMAX]; int s[GMAX]; } *K;
static bool free_pt(int i) { return i >= 0 && G->o[i].k == GK_PT && !(G->o[i].fl & F_LOCK); }
static double lock_off;         /* how far a lock is from its value after the last solve */
static bool lock_put(int i, double x, double y)
{
    gob_t *p = &G->o[i];
    double d = fmax(fabs(p->x - x), fabs(p->y - y));
    if(d > lock_off) lock_off = d;
    if(d < 1e-12) return false;
    p->t = p->x = x; p->u = p->y = y;
    return true;
}
/* which of p, q moves: the one not held (q first); -1 neither */
static int lock_mover(int p, int q) { return free_pt(q) && !K->held[q] ? 1 : free_pt(p) && !K->held[p] ? 0 : -1; }
/* the corner two lines share (else line b's first point), and the far end of each */
static void lock_corner(gob_t const *p, gob_t const *q, int *vp, int *fp, int *vq, int *fq)
{
    *vp = p->a; *fp = p->b; *vq = q->a; *fq = q->b;
    if(p->b == q->a || p->b == q->b) { *vp = p->b; *fp = p->a; }
    if(q->b == *vp) { *vq = q->b; *fq = q->a; }
}
static bool lock_solve(void)
{
    bool any = false;
    lock_off = 0;
    for(int i = 0; i < G->n; i++) {
        gob_t const *L = &G->o[i];
        if(L->k != GK_LOCK) continue;
        gob_t const *o = &G->o[L->a];
        if(L->mk == M_ANGLE) {
            gob_t const *q = &G->o[L->b];
            int vp, fp, vq, fq;
            lock_corner(o, q, &vp, &fp, &vq, &fq);
            bool turn = free_pt(fq) && !K->held[fq];
            if(!turn && !(free_pt(fp) && !K->held[fp])) continue;
            gob_t const *P = &G->o[fp], *Vp = &G->o[vp], *Q = &G->o[fq], *Vq = &G->o[vq];
            double a = atan2(P->y - Vp->y, P->x - Vp->x), b = atan2(Q->y - Vq->y, Q->x - Vq->x);
            double r = turn ? dist(Q->x, Q->y, Vq->x, Vq->y) : dist(P->x, P->y, Vp->x, Vp->y), w = turn ? a + L->t : b - L->t;
            gob_t const *V = turn ? Vq : Vp;
            if(lock_put(turn ? fq : fp, V->x + r * cos(w), V->y + r * sin(w))) any = true;
            continue;
        }
        int p = pt_kind(o->k) ? L->a : o->a, q = pt_kind(o->k) ? L->b : o->b, m = lock_mover(p, q);
        if(m < 0) continue;
        gob_t const *S = &G->o[m ? p : q], *M = &G->o[m ? q : p];      /* stays, moves */
        double dx = M->x - S->x, dy = M->y - S->y, s = m ? 1 : -1, ux, uy;
        if(L->mk == M_VEC) { ux = s * L->t; uy = s * L->u; }
        else if(L->mk == M_SLOPE) {
            double c = cos(L->t), n = sin(L->t), l = dx * c + dy * n;
            if(fabs(l) < 1e-9) l = s * 0.01;
            ux = l * c; uy = l * n;
        }
        else {
            double d = hypot(dx, dy);
            if(d == 0) { dx = s; d = 1; }
            ux = dx * L->t / d; uy = dy * L->t / d;
        }
        if(lock_put(m ? q : p, S->x + ux, S->y + uy)) any = true;
    }
    return any;
}
static void eval_all(void)
{
    eval_once();
    for(int i = 0; i < 80 && lock_solve(); i++) eval_once();
}

/* every object that uses object i, i too: mark F_DEAD; then the figure without them */
static bool expr_uses(gob_t const *o, int id)
{
    for(char const *p = G->s[o->c]; (p = strchr(p, '@')); p++) if(atoi(p + 1) == id) return true;
    return false;
}
static bool uses(gob_t const *o, int i)
{
    if(o->k == GK_EXPR) return G->o[i].id && &G->o[i] != o && expr_uses(o, G->o[i].id);
    if(o->k == GK_POLY) {
        for(int j = 0; j < o->n; j++) if(G->v[o->a + j] == i) return true;
        return o->b == i;
    }
    return o->a == i || o->b == i || ((o->k == GK_ARC || o->k == GK_ABIS || o->k == GK_MEAS) && o->c == i);
}

static void sweep(void)
{
    for(int pass = 0; pass < 3; pass++)         /* (an expression may use one made after it) */
        for(int i = 0; i < G->n; i++)
            for(int j = 0; j < G->n; j++) if((G->o[i].fl & F_DEAD) && G->o[j].k == GK_EXPR && uses(&G->o[j], i)) G->o[j].fl |= F_DEAD;
    for(int i = 0; i < G->n; i++)
        if(G->o[i].fl & F_DEAD)
            for(int j = i + 1; j < G->n; j++) if(!(G->o[j].fl & F_DEAD) && uses(&G->o[j], i)) G->o[j].fl |= F_DEAD;
    /* (cgemu) a figure's own points go with it: one a tool made that nothing left uses */
    for(int i = 0; i < G->n; i++) {
        if(!(G->o[i].fl & F_AUTO) || (G->o[i].fl & F_DEAD)) continue;
        bool used = false, was = false;
        for(int j = i + 1; j < G->n; j++) if(uses(&G->o[j], i)) { if(G->o[j].fl & F_DEAD) was = true; else used = true; }
        if(was && !used) G->o[i].fl |= F_DEAD;
    }
    int16_t *map = K->map, *v2 = K->v2;
    int m = 0, nv = 0;
    for(int i = 0; i < G->n; i++) {
        if(G->o[i].fl & F_DEAD) { map[i] = -1; continue; }
        map[i] = m;
        gob_t o = G->o[i];
        if(o.a >= 0 && o.k != GK_POLY) o.a = map[o.a];
        if(o.b >= 0) o.b = map[o.b];
        if(o.c >= 0 && (o.k == GK_ARC || o.k == GK_ABIS || o.k == GK_MEAS)) o.c = map[o.c];
        if(o.k == GK_POLY) {
            for(int j = 0; j < o.n; j++) v2[nv + j] = map[G->v[o.a + j]];
            o.a = nv; nv += o.n;
        }
        G->o[m++] = o;
    }
    memcpy(G->v, v2, nv * sizeof *v2);
    G->n = m; G->nv = nv;
    /* V101GEOM2: the animations, traces and table columns follow their objects; an animation whose point
       or curve went goes too, and so does the table (manual: deleting an element an animation uses) */
    ganims_t *A = &G->A;
    bool lost = false;
    int k = 0;
    for(int i = 0; i < A->na; i++) {
        ganim_t a = A->a[i];
        if(map[a.p] < 0 || map[a.c] < 0) { lost = true; continue; }
        a.p = map[a.p]; a.c = map[a.c];
        A->a[k++] = a;
    }
    A->na = k;
    k = 0;
    for(int i = 0; i < A->ntr; i++) if(map[A->tr[i]] >= 0) A->tr[k++] = map[A->tr[i]];
    A->ntr = k;
    for(int i = 0; i < A->ncol; i++)
        for(int j = 0; j < A->col[i].ns; j++) {
            if(map[A->col[i].s[j]] < 0) lost = true;
            else A->col[i].s[j] = map[A->col[i].s[j]];
        }
    if(lost) A->ncol = 0;
}

//--- The view ------------------------------------------------------------------------------------

static double vcx, vcy, vs = 25;      /* the place at (OX, OY), pixels a unit */
static int mx = OX, my = OY;          /* the pointer's tip */

#define MIDX ((FR_W - 1) / 2.0)        /* the middle of the drawing, what a zoom keeps still (cgemu) */
#define BOT (os_extras ? at_bottom(193) : FR_H)      /* + : the bar of keys (geom_box.inc) is under the drawing */
#define MIDY ((TOP + BOT) / 2.0)
#define RAISE (os_extras ? 40 : 14)
static int yoff;                /* the measurement box has the keys: the drawing 14 px higher (cgemu) */
/* (a hair over, so that a half always goes the OS's way) */
/* V200CRASH: a place on the screen as a whole number. A point can lie anywhere (a huge number typed, a damaged file): far
   outside it is far outside, not a number that overflows in the sums made with it */
static int ifl(double v) { return v > 1e6 ? 1000000 : v < -1e6 ? -1000000 : isnan(v) ? -1000000 : (int)floor(v); }
static void w2s(double x, double y, double *sx, double *sy) { *sx = OX + (x - vcx) * vs + 1e-7; *sy = OY - (y - vcy) * vs - yoff + 1e-7; }
static double s2wx(double sx) { return vcx + (sx - OX) / vs; }
static double s2wy(double sy) { return vcy - (sy + yoff - OY) / vs; }

//--- Drawing ----------------------------------------------------------------------------------------

/* V200SMOOTH: Graph Lines Smooth: a line as thin as Casio's, a selected one 3 wide */
static bool smooth_seg(double x0, double y0, double x1, double y1, int w, uint16_t c)
{
    int const b[4] = { 0, TOP, FR_W - 1, FR_H - 1 };
    return ln_line(b, x0, y0, x1, y1, c, w ? GT_THIN + LN_WIDE : GT_THIN);
}
static void seg_px(int x0, int y0, int x1, int y1, uint16_t c)
{
    if(smooth_seg(x0, y0, x1, y1, 0, c)) return;
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    while(1) {
        px(x0, y0, c);
        if(x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if(e2 >= dy) { e += dy; x0 += sx; }
        if(e2 <= dx) { e += dx; y0 += sy; }
    }
}

/* the part of (x0, y0) + t (dx, dy), t in [t0, t1], on the screen (screen coordinates) */
static bool clip(double x0, double y0, double dx, double dy, double *t0, double *t1)
{
    double p[4] = { -dx, dx, -dy, dy }, q[4] = { x0, FR_W - 1 - x0, y0 - (TOP - yoff) - 1, FR_H - yoff - 1 - y0 };
    for(int i = 0; i < 4; i++) {
        if(p[i] == 0) { if(q[i] < 0) return false; continue; }
        double r = q[i] / p[i];
        if(p[i] < 0) { if(r > *t1) return false; if(r > *t0) *t0 = r; }
        else { if(r < *t0) return false; if(r < *t1) *t1 = r; }
    }
    return true;
}

/* a line object on the screen: its two ends in screen pixels */
static bool line_ends(gob_t const *o, int *xa, int *ya, int *xb, int *yb)
{
    double sx0, sy0, sx1, sy1;
    w2s(o->x, o->y, &sx0, &sy0); w2s(o->x2, o->y2, &sx1, &sy1);
    double dx = sx1 - sx0, dy = sy1 - sy0;
    if(dx == 0 && dy == 0) return false;
    double t0 = (o->k == GK_SEG || o->k == GK_VEC || o->k == GK_RAY) ? 0 : -1e9, t1 = (o->k == GK_SEG || o->k == GK_VEC) ? 1 : 1e9;
    if(!clip(sx0, sy0, dx, dy, &t0, &t1)) return false;
    *xa = ifl(sx0 + t0 * dx + 0.5); *ya = ifl(sy0 + t0 * dy + 0.5);
    *xb = ifl(sx0 + t1 * dx + 0.5); *yb = ifl(sy0 + t1 * dy + 0.5);
    return true;
}

/* a selected line's: from both ends to its middle (V101GEOM3, cgemu: the halves mirror each other) */
static void seg_both(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for(int n = (dx > -dy ? dx : -dy) / 2; n >= 0; n--) {
        px(x0, y0, c);
        if(n || (dx > -dy ? x0 != x1 : y0 != y1)) px(x1, y1, c);
        int e2 = 2 * e;
        if(e2 >= dy) { e += dy; x0 += sx; x1 -= sx; }
        if(e2 <= dx) { e += dx; y0 += sy; y1 -= sy; }
    }
}

static void thick_seg(int x0, int y0, int x1, int y1, int w, uint16_t c)
{
    if(smooth_seg(x0, y0, x1, y1, w, c)) return;
    if(w == 1) {
        /* (cgemu) a selected line: four lines a pixel apart across it (from 1 above or left to 2 below or
           right), three if it is level or upright */
        bool steep = abs(y1 - y0) > abs(x1 - x0), axis = x0 == x1 || y0 == y1;
        for(int i = -1; i <= (axis ? 1 : 2); i++) {
            if(steep) seg_both(x0 + i, y0, x1 + i, y1, c);
            else seg_both(x0, y0 + i, x1, y1 + i, c);
        }
        return;
    }
    w--;                        /* 2: a round one's pieces, a diamond 3 across */
    for(int i = -w; i <= w; i++)
        for(int j = -w; j <= w; j++)
            if(abs(i) + abs(j) <= w) seg_px(x0 + i, y0 + j, x1 + i, y1 + j, c);
}

/* V101GEOM3: a whole circle, the OS's own steps (cgemu: 9 sizes, every pixel): whole pixels, an eighth turned round */
static void circle_px(int cx, int cy, int r, int w, uint16_t c)
{
    if(w) r++;          /* a selected one: the next circle out, three pixels deep (11 sizes) */
    for(int x = 0, y = r, d = 2 - r; x <= y; x++) {
        for(int q = 0; q < (w ? 24 : 8); q++) {
            int Y0 = y - q / 8, i = q & 1 ? x : -x, j = q & 2 ? Y0 : -Y0, X = cx + (q & 4 ? j : i), Y = cy + (q & 4 ? i : j);
            if(X < 0 || X >= FR_W || Y < TOP - 16 || Y >= FR_H) continue;
            px(X, Y, c);
        }
        if(d < 0) d += 4 * x + 6;
        else { d += 4 * (x - y) + 8; y--; }
    }
}

/* a circle or an arc (angles a0..a1 anticlockwise, world) of radius r pixels round (cx, cy) */
static int n5;                  /* an attached angle: always 6 */
static void round_px(double cx, double cy, double r, double a0, double a1, bool whole, int w, uint16_t c)
{
    if(r <= 0 || r > 20000) return;
    { int const b[4] = { 0, TOP, FR_W - 1, FR_H - 1 };
      if(ln_arc(b, cx, cy, r, whole ? 0 : a0, whole ? 2 * M_PI : a1, c, w ? GT_THIN + LN_WIDE : GT_THIN)) return; }
    if(whole) { circle_px(ifl(cx + .5), ifl(cy + .5), ifl(r + .5), w, c); return; }
    /* (V101GEOM3, cgemu: 3 arcs, every pixel) an arc: straight pieces, one for each whole 5 degrees */
    double span = a1 - a0;
    int m = n5 ? n5 : fabs(span) < 100 ? (int)(span * 36 / M_PI + 1e-6) : 0;
    if(m < 1) m = 1;
    int lx = 0, ly = 0;
    for(int i = 0; i <= m; i++) {
        double a = a0 + span * i / m;
        int x = ifl(cx + r * cos(a) + 0.5), y = ifl(cy - r * sin(a) + 0.5);
        if(i) { if(w) thick_seg(lx, ly, x, y, 1, c); else seg_px(lx, ly, x, y, c); }
        lx = x; ly = y;
    }
}

/* the small diamond of a point */
static void dot(int x, int y, uint16_t c)
{
    for(int j = -2; j <= 2; j++)
        for(int i = -2 + abs(j); i <= 2 - abs(j); i++) px(x + i, y + j, c);
}

/* a name as the OS counts them (cgemu): m letters from a0 on: A ... Z, AA, AB; vectors r ... w, rr, rs */
static void col_name(char *s, int L, char a0, int m)
{
    char t[8];
    int n = 0;
    for(L++; L > 0 && n < 7; L = (L - 1) / m) t[n++] = a0 + (L - 1) % m;
    while(n) *s++ = t[--n];
    *s = 0;
}
static void label_text(gob_t const *o, char *s)
{
    if(o->ls) { strcpy(s, G->s[o->ls - 1]); return; }
    if(!o->lab) { s[0] = 0; return; }
    int p = o->lab >> 12;
    bool v = o->k == GK_VEC;                                /* (V101GEOM3, cgemu) vectors are r ... w, then rr, rs */
    col_name(s, (o->lab & 0xfff) - 1, v ? 'r' : 'A', v ? 6 : 26);
    s += strlen(s);
    for(int k = 0; k < p && k < 3; k++) *s++ = '\'';
    *s = 0;
}

//--- Measurements -------------------------------------------------------------------------------

/* kinds, in the order of the measurement box's list */
static int8_t const m_icon[] = { -1, 4, 0, 1, 2, 5, 6, 7, 9, 8, 6, 2, 3, 10, 11, 12, 2, 13 };

/* V101GEOM2: m_vals' capture: while m_ncap >= 0, num() and xy_num() keep their numbers here (the table) */
static double m_cap[2];
static int m_ncap = -1;
#define M_CAPTURE(v) if(m_ncap >= 0) { if(m_ncap < 2) m_cap[m_ncap++] = (v); strcpy(s, "0"); return; }

/* 9 significant digits, cut (the OS's: 2 x pi x 1.2 is 7.53982236) */
double nf_round15(double v);
/* V101GEOM3: a pasted measurement's numbers in its Number Format (0 Norm1, 1 Norm2, 2-11 Fix0-Fix9); a Fix's zeros at
   the end go (cgemu: "Slope:-0.5", "Radius:1.2" in Fix2) */
static int m_fmt = -1;
static void fmt_num(double v, char *s)
{
    char t[40];
    nf_format(nf_round15(v), m_fmt == 0 ? NF_NORM1 : m_fmt == 1 ? NF_NORM2 : NF_FIX(m_fmt - 2), false, t, sizeof t);
    char *d = strchr(t, '.');
    if(d && m_fmt >= 2) {
        char *q = d + 1;
        while(*q >= '0' && *q <= '9') q++;
        char *z = q;
        while(z[-1] == '0') z--;
        if(z[-1] == '.') z--;
        memmove(z, q, strlen(q) + 1);
    }
    strcpy(s, !strcmp(t, "\x87" "0") ? "0" : t);
}
static void num9(double v, char *s);
/* (V101GEOM3, cgemu) and never over 10 characters: -0.7777777, 0.02777777 */
static void num(double v, char *s)
{
    M_CAPTURE(v)
    num9(v, s);
    char const *d = strchr(s, '.');
    if(m_fmt < 0 && d && !strchr(s, 'E') && d - s < 10 && strlen(s) > 10) { s[10] = 0; if(s[9] == '.') s[9] = 0; }
}
static void num9(double v, char *s)
{
    if(m_fmt >= 0) { fmt_num(v, s); return; }
    v = nf_round15(v);
    if(v == 0) { strcpy(s, "0"); return; }
    if(v < 0) { *s++ = '-'; v = -v; }
    int e = (int)floor(log10(v));
    double m = v / pow(10, e - 8);
    if(m >= 999999999.5) { e++; m /= 10; }
    long d = (long)(m + 0.05);      /* (cgemu: 1.199999999845 is 1.2, but nothing past ten figures rounds up) */
    char dg[12];
    for(int i = 8; i >= 0; i--) { dg[i] = '0' + d % 10; d /= 10; }
    dg[9] = 0;
    int last = 8;
    while(last > 0 && dg[last] == '0') last--;
    if(e > 9 || e < -9) {
        *s++ = dg[0];
        if(last > 0) { *s++ = '.'; for(int i = 1; i <= last; i++) *s++ = dg[i]; }
        sprintf(s, "E%+03d", e);
        return;
    }
    if(e < 0) {
        *s++ = '0'; *s++ = '.';
        for(int i = -1; i > e; i--) *s++ = '0';
        for(int i = 0; i <= last; i++) *s++ = dg[i];
    }
    else {
        for(int i = 0; i <= (e > last ? e : last); i++) {
            *s++ = i <= 8 ? dg[i] : '0';
            if(i == e && i < last) *s++ = '.';
        }
    }
    *s = 0;
}

static int sel_list(int *s, int max)
{
    int n = 0;
    for(int i = 0; i < G->n; i++) if((G->o[i].fl & F_SEL) && G->o[i].k != GK_XF) { if(n < max) s[n] = i; n++; }
    return n;
}

static double poly_area(gob_t const *o)
{
    double a = 0;
    for(int j = 0; j < o->n; j++) {
        gob_t const *p = &G->o[G->v[o->a + j]], *q = &G->o[G->v[o->a + (j + 1) % o->n]];
        a += p->x * q->y - q->x * p->y;
    }
    return fabs(a) / 2;
}
static double poly_perim(gob_t const *o)
{
    double l = 0;
    for(int j = 0; j < o->n; j++) {
        gob_t const *p = &G->o[G->v[o->a + j]], *q = &G->o[G->v[o->a + (j + 1) % o->n]];
        l += dist(p->x, p->y, q->x, q->y);
    }
    return l;
}

static int ang_force = -1;      /* V101GEOM2: a table column's own unit (the one when it was added) */
static int angle_unit(void) { return ang_force >= 0 ? ang_force : set_get(SI_GEO_ANGLE); }    /* 0 Degree, 1 Radian */
static double ang_out(double rad) { return angle_unit() ? rad : rad * 180 / M_PI; }

/* V110GEOM: a figure picked whole (ALPHA, Select Figure: a polygon with its corners and sides, a
   semicircle or an arc with its points) measures as that figure (cgemu: a triangle's area) */
static bool m_part(gob_t const *f, int j)
{
    gob_t const *o = &G->o[j];
    int16_t ps[16];
    int np = 0;
    if(f->k == GK_POLY) for(int i = 0; i < f->n && np < 16; i++) ps[np++] = G->v[f->a + i];
    else { ps[np++] = f->a; ps[np++] = f->b; if(f->k == GK_ARC) ps[np++] = f->c; }
    bool a = false, b = false;
    for(int i = 0; i < np; i++) { if(ps[i] == j) return true; a |= ps[i] == o->a; b |= ps[i] == o->b; }
    return o->k == GK_SEG && a && b;
}
static bool all_sel;            /* V101GEOM3 (cgemu): after Select All a figure with its points measures nothing (after ALPHA it does) */
static int m_reduce(int *s, int ns, bool *fig)
{
    *fig = false;
    if(ns < 2 || all_sel) return ns;
    for(int i = 0; i < ns; i++) {
        gob_t const *f = &G->o[s[i]];
        if(f->k != GK_POLY && !rd_kind(f->k)) continue;
        bool all = true;
        for(int j = 0; j < ns && all; j++) if(j != i && !m_part(f, s[j])) all = false;
        if(all) { s[0] = s[i]; *fig = true; return 1; }
    }
    return ns;
}

/* the kinds a selection can show in the palette's order (cgemu), how many, and the one shown first */
static int m_kinds(int *s, int ns, int *k, int *def)
{
    int n = 0;
    bool fig;
    *def = 0;
    ns = m_reduce(s, ns, &fig);
    if(ns == 1) {
        gob_t const *o = &G->o[s[0]];
        if(o->k == GK_TEXT) k[n++] = M_TEXT;
        else if(o->k == GK_MEAS || o->k == GK_ANG) k[n++] = M_LABEL;
        else if(o->k == GK_EXPR) { k[n++] = M_LABEL; k[n++] = M_EXPR; *def = 1; }
        else if(pt_kind(o->k)) { k[n++] = M_XY; k[n++] = M_LABEL; }
        else if(o->k == GK_SEG) { k[n++] = M_LEN; k[n++] = M_SLOPE; k[n++] = M_EQN; k[n++] = M_LABEL; }
        else if(o->k == GK_VEC) { k[n++] = M_LEN; k[n++] = M_SLOPE; k[n++] = M_VEC; k[n++] = M_LABEL; *def = 2; }
        else if(ln_kind(o->k)) { k[n++] = M_SLOPE; k[n++] = M_EQN; k[n++] = M_LABEL; *def = 1; }
        else if(o->k == GK_POLY || (fig && o->k == GK_SEMI)) { k[n++] = M_PERIM; k[n++] = M_AREA; *def = 1; }
        else if(fig && o->k == GK_ARC) n = 0;
        else if(rd_kind(o->k)) { k[n++] = M_RAD; k[n++] = M_CIRC; k[n++] = M_AREA; k[n++] = M_EQN; k[n++] = M_LABEL; }
    }
    else if(ns == 2) {
        gob_t const *a = &G->o[s[0]], *b = &G->o[s[1]];
        if(pt_kind(a->k) && pt_kind(b->k)) k[n++] = M_LEN;
        else if(ln_kind(a->k) && ln_kind(b->k)) { k[n++] = M_ANGLE; k[n++] = M_SUPP; k[n++] = M_CONG; k[n++] = M_LEN; }
        else if((pt_kind(a->k) && (ln_kind(b->k) || rd_kind(b->k))) || ((ln_kind(a->k) || rd_kind(a->k)) && pt_kind(b->k))) { k[n++] = M_LEN; k[n++] = M_ON; }
    }
    else if(ns == 3) {
        int p = 0;
        for(int i = 0; i < 3; i++) p += pt_kind(G->o[s[i]].k);
        if(p == 3) { k[n++] = M_PERIM; k[n++] = M_AREA; *def = 1; }
    }
    return n;
}

static int mkind = -1;          /* the measurement box's kind: an index into the selection's kinds, -1 its first */
#define MSEL 40
/* the selection as the measurement box reads it: its kinds (nk), the one shown (*m, an index in *ki) */
static int m_now(int *s, int *ns, int *k, int *nk, int *ki)
{
    int def = 0, n = sel_list(s, MSEL);     /* (V200CRASH: 0 with nothing selected too) */
    if(n > MSEL) n = 0;
    bool fig;
    *nk = n ? m_kinds(s, n, k, &def) : 0;
    *ns = n ? m_reduce(s, n, &fig) : 0;
    *ki = mkind >= 0 && mkind < *nk ? mkind : def;
    return *nk ? k[*ki] : M_NONE;
}

static int expr_value(gob_t const *o, double *v, int deep);
static double line_slope(gob_t const *o) { return (o->y2 - o->y) / (o->x2 - o->x); }
static bool seg_like(int k) { return k == GK_SEG || k == GK_VEC; }

/* how far (x, y) is from line object o (a segment: from its nearest point) */
static double pt_line_d(gob_t const *o, double x, double y)
{
    double dx = o->x2 - o->x, dy = o->y2 - o->y, l = dx * dx + dy * dy;
    if(l == 0) return dist(x, y, o->x, o->y);
    double t = ((x - o->x) * dx + (y - o->y) * dy) / l;
    if(seg_like(o->k) || o->k == GK_RAY) { if(t < 0) t = 0; }
    if(seg_like(o->k) && t > 1) t = 1;
    return dist(x, y, o->x + t * dx, o->y + t * dy);
}

/* the angle between two line objects (radians): at a shared end, the one between them; else 0..pi/2 */
static double two_angle(gob_t const *o, gob_t const *p)
{
    double ax = o->x, ay = o->y, bx = o->x2, by = o->y2, cx = p->x, cy = p->y, dx = p->x2, dy = p->y2;
    double vx0, vy0, vx1, vy1;
    bool shared = true;
    if(ax == cx && ay == cy) { vx0 = bx - ax; vy0 = by - ay; vx1 = dx - cx; vy1 = dy - cy; }
    else if(ax == dx && ay == dy) { vx0 = bx - ax; vy0 = by - ay; vx1 = cx - dx; vy1 = cy - dy; }
    else if(bx == cx && by == cy) { vx0 = ax - bx; vy0 = ay - by; vx1 = dx - cx; vy1 = dy - cy; }
    else if(bx == dx && by == dy) { vx0 = ax - bx; vy0 = ay - by; vx1 = cx - dx; vy1 = cy - dy; }
    else { shared = false; vx0 = bx - ax; vy0 = by - ay; vx1 = dx - cx; vy1 = dy - cy; }
    double t = fabs(atan2(vx0 * vy1 - vy0 * vx1, vx0 * vx1 + vy0 * vy1));
    if(!shared && t > M_PI / 2) t = M_PI - t;
    return t;
}

/* a point's coordinate: 4 decimals, cut (cgemu: 3.57770876 is 3.5777; with -0.89442719 the pair
   is cut to 13 characters, "3.5777,-0.894") */
static void xy_num(double v, char *s)
{
    M_CAPTURE(v)
    if(m_fmt >= 0) { fmt_num(v, s); return; }
    v = nf_round15(v);
    double a = floor(fabs(v) * 1e4 + 1e-6);
    if(a == 0) { strcpy(s, "0"); return; }
    if(a >= 1e14) { num(v, s); return; }
    long long w = (long long)(a / 1e4), f = (long long)(a - (double)w * 1e4);
    sprintf(s, "%s%lld", v < 0 ? "-" : "", w);
    if(f) {
        char d[8];
        sprintf(d, "%04lld", f);
        for(int i = 3; i > 0 && d[i] == '0'; i--) d[i] = 0;
        sprintf(s + strlen(s), ".%s", d);
    }
}

/* an equation's numbers: 3 significant digits, rounded (V101GEOM3, cgemu: Y=-1.06X+0.427) */
static void num3(double v, char *s)
{
    if(m_fmt < 0 && nf_round15(v) != 0) {
        double p = pow(10, 2 - (int)floor(log10(fabs(v)) + 1e-12));
        v = (v < 0 ? -1 : 1) * floor(fabs(v) * p + .5) / p;
    }
    num(v, s);
}
static void eq_term(char *out, double v, char const *x)
{
    char a[24];
    if(nf_round15(v) == 0) return;
    num3(fabs(v), a);
    sprintf(out + strlen(out), "%s%s%s", v < 0 ? "-" : "+", strcmp(a, "1") || !*x ? a : "", x);
}

/* V101GEOM3: a pasted measurement's name (cgemu), or the one typed for it */
static void meas_label(gob_t const *o, char *s)
{
    static char const *const nm[] = { "", "Coord:", "Length:", "Slope:", "Eq:", "Radius:", "Circumf:", "Area:", "\x7F\x54:",
        "Perimeter:", "Circumf:", "Eq:", "", "\x10:", "", "", "" };
    strcpy(s, o->ls ? G->s[o->ls - 1] : o->k == GK_EXPR ? "EXPR=" : o->mk == M_LEN && o->b >= 0 ? "Distance:" : nm[o->mk]);
}

/* Attached Angle: directions of its two arms (n: 0 the angle between the lines, 1 and 3 beside it, 2 opposite) */
static double two_angle(gob_t const *o, gob_t const *p);
static void ang_arms(gob_t const *o, double *ux, double *uy, double *wx, double *wy)
{
    double d[2][2];
    for(int i = 0; i < 2; i++) {
        gob_t const *l = &G->o[i ? o->b : o->a];
        double e1 = dist(o->x, o->y, l->x, l->y), e2 = dist(o->x, o->y, l->x2, l->y2);
        double fx = e2 >= e1 ? l->x2 : l->x, fy = e2 >= e1 ? l->y2 : l->y, r = fmax(e1, e2);
        d[i][0] = r > 0 ? (fx - o->x) / r : 1; d[i][1] = r > 0 ? (fy - o->y) / r : 0;
    }
    int a = o->n == 2 || o->n == 3 ? -1 : 1, b = o->n == 1 || o->n == 2 ? -1 : 1;
    *ux = a * d[0][0]; *uy = a * d[0][1]; *wx = b * d[1][0]; *wy = b * d[1][1];
}
static double two_angle_at(gob_t const *o)
{
    double a, b, c, d;
    ang_arms(o, &a, &b, &c, &d);
    return fabs(atan2(a * d - b * c, a * c + b * d));
}

static bool m_text(int *s, int ns, int m, char *out);
/* an expression's value: 1 worked out, 0 a syntax error, -1 an @ with nothing (or itself) behind it */
/* p at a number with its x10 exponent ("3E4", "1.5E-3"): its length, *e the mark's place; 0: none */
static int exp_num(char const *p, int *e)
{
    int n = 0;
    while((p[n] >= '0' && p[n] <= '9') || p[n] == '.') n++;
    if(!n || p[n] != '\x0F') return 0;
    *e = n++;
    if(p[n] == '-' || p[n] == '+') n++;
    int d = n;
    while(p[n] >= '0' && p[n] <= '9') n++;
    return n > d ? n : 0;
}
/* (cgemu) after EXE a number with an exponent stands in brackets, "6/(3E4)", unless it already does */
static void exp_brackets(char *t, int size)
{
    for(int i = 0, e; t[i]; i++) {
        int l = (i && ((t[i - 1] >= '0' && t[i - 1] <= '9') || t[i - 1] == '.')) ? 0 : exp_num(t + i, &e), n = strlen(t);
        if(!l) continue;
        if(!(i && t[i - 1] == '(' && t[i + l] == ')') && n + 2 < size) {
            memmove(t + i + l + 2, t + i + l, n - i - l + 1);
            memmove(t + i + 1, t + i, l);
            t[i] = '('; t[i + l + 1] = ')';
            l += 2;
        }
        i += l - 1;
    }
}
static int expr_ascii(gob_t const *o, char const *p, char *a, int size, int deep)
{
    static struct { char const *k, *v; } const w[] = { { "\xA9", "*" }, { "\xB9", "/" }, { "\x86", "sqrt" }, { "\xE6\x4F", "pi" },
        { "\xE5\xC2", "^2" }, { "\x0F", "*10^" } };
    int n = 0;
    while(*p && n < size - 32) {
        if(*p == '@') {
            int id = atoi(++p);
            while(*p >= '0' && *p <= '9') p++;
            int xy = *p == 'X' ? 0 : *p == 'Y' ? 1 : -1;
            if(xy >= 0) p++;
            gob_t const *m = NULL;
            for(int i = 0; i < G->n; i++) if(id && G->o[i].id == id) m = &G->o[i];
            if(!m || m == o || (m->fl & F_BAD) || deep > 8) return -1;
            double v[2] = { NAN, NAN };
            bool two = m->k == GK_MEAS && (m->mk == M_XY || m->mk == M_VEC);
            if(m->k == GK_EXPR) { int r = expr_value(m, v, deep + 1); if(r != 1) return r; }
            else if(m->k == GK_ANG) v[0] = ang_out(two_angle_at(m));
            else {
                int s[3] = { m->a, m->b, m->c }, f = m_fmt, nc = m_ncap;
                double c0 = m_cap[0], c1 = m_cap[1];
                char t[96];
                m_fmt = -1; m_ncap = 0; m_cap[0] = m_cap[1] = NAN;
                m_text(s, m->b < 0 ? 1 : m->c < 0 ? 2 : 3, m->mk, t);
                v[0] = m_cap[0]; v[1] = m_cap[1];
                m_fmt = f; m_ncap = nc; m_cap[0] = c0; m_cap[1] = c1;
            }
            if(two != (xy >= 0) || isnan(v[xy > 0])) return -1;
            char t[32];                 /* (the evaluator has no E) */
            sprintf(t, "%.14e", v[xy > 0]);
            char *q = strchr(t, 'e');
            int e10 = q ? atoi(q + 1) : 0;
            if(q) *q = 0;
            n += sprintf(a + n, e10 ? "(%s*10^(%d))" : "(%s)", t, e10);
            continue;
        }
        int e, l = n && ((a[n - 1] >= '0' && a[n - 1] <= '9') || a[n - 1] == '.') ? 0 : exp_num(p, &e);
        if(l) {                         /* (cgemu) one number: 6/3E4 is 6/30000, 3E2 squared 90000 */
            a[n++] = '('; memcpy(a + n, p, e); n += e;
            memcpy(a + n, "*10^(", 5); n += 5;
            memcpy(a + n, p + e + 1, l - e - 1); n += l - e - 1;
            a[n++] = ')'; a[n++] = ')';
            p += l;
            continue;
        }
        int j = 0;
        while(j < 6 && strncmp(p, w[j].k, strlen(w[j].k))) j++;
        if(j < 6) { n += sprintf(a + n, "%s", w[j].v); p += strlen(w[j].k); }
        else a[n++] = *p++;
    }
    a[n] = 0;
    return 1;
}
static int expr_try(gob_t const *o, char const *t, double *v, int deep)
{
    char *a = malloc(512);
    if(!a) return 0;
    int r = expr_ascii(o, t, a, 512, deep), ang = ev_angle;
    ev_angle = angle_unit() ? ANGLE_RAD : ANGLE_DEG;
    if(r == 1) r = a[0] && ev_value(a, v) && !isnan(*v);
    ev_angle = ang;
    free(a);
    return r;
}
static int expr_value(gob_t const *o, double *v, int deep) { return expr_try(o, G->s[o->c], v, deep); }

/* the value of kind m for the selection, as text (false: none) */
static bool m_text(int *s, int ns, int m, char *out)
{
    char a[40], b[40];
    gob_t const *o = &G->o[s[0]], *p = ns > 1 ? &G->o[s[1]] : NULL;
    out[0] = 0;
    switch(m) {
    case M_XY: xy_num(o->x, a); xy_num(o->y, b); sprintf(out, "%s,%s", a, b); if(m_fmt < 0) out[13] = 0; return true;
    case M_LEN:
        if(ns == 1) { num(dist(o->x, o->y, o->x2, o->y2), out); return true; }
        if(pt_kind(o->k) && pt_kind(p->k)) { num(dist(o->x, o->y, p->x, p->y), out); return true; }
        if(ln_kind(o->k) && ln_kind(p->k)) {
            /* (cgemu: two sides of a triangle, 0) the nearest two points */
            double xs[2], ys[2], d;
            if(meet(o, p, xs, ys) && pt_line_d(o, xs[0], ys[0]) < 1e-9 && pt_line_d(p, xs[0], ys[0]) < 1e-9) d = 0;
            else {
                d = fmin(fmin(pt_line_d(o, p->x, p->y), pt_line_d(o, p->x2, p->y2)),
                         fmin(pt_line_d(p, o->x, o->y), pt_line_d(p, o->x2, o->y2)));
                if(!seg_like(o->k) || !seg_like(p->k)) {
                    double c = fabs(sin(two_angle(o, p)));
                    if(c > 1e-12) d = 0;
                }
            }
            num(d, out);
            return true;
        }
        if(!pt_kind(o->k)) { gob_t const *t = o; o = p; p = t; }
        num(rd_kind(p->k) ? fabs(dist(o->x, o->y, p->x, p->y) - p->r) : pt_line_d(p, o->x, o->y), out);     /* V101GEOM2: to a circle too (cgemu: 0) */
        return true;
    case M_ON:
        if(!pt_kind(o->k)) { gob_t const *t = o; o = p; p = t; }
        strcpy(out, (rd_kind(p->k) ? fabs(dist(o->x, o->y, p->x, p->y) - p->r) : pt_line_d(p, o->x, o->y)) < 1e-9 ? "Yes" : "No");
        return true;
    case M_CONG:
        strcpy(out, fabs(dist(o->x, o->y, o->x2, o->y2) - dist(p->x, p->y, p->x2, p->y2)) < 1e-9 ? "Yes" : "No");
        return true;
    case M_SLOPE:
        if(o->x2 == o->x) return true;
        num(line_slope(o), out); return true;
    case M_EQN:
        if(rd_kind(o->k)) {
            /* (cgemu) X²+Y²-1.44=0 */
            strcpy(out, "X\xE5\xC2+Y\xE5\xC2");
            eq_term(out, -2 * o->x, "X"); eq_term(out, -2 * o->y, "Y");
            eq_term(out, o->x * o->x + o->y * o->y - o->r * o->r, "");
            strcat(out, "=0");
            return true;
        }
        if(fabs(o->x2 - o->x) < 1e-12) { num3(o->x, a); sprintf(out, "X=%s", a); return true; }
        {
            /* (cgemu) Y=-0.5X+2.4 */
            double k = line_slope(o), c = o->y - k * o->x;
            strcpy(out, "Y=");
            if(nf_round15(k) != 0) { num3(k, a); sprintf(out + 2, "%sX", strcmp(a, "1") ? strcmp(a, "-1") ? a : "-" : ""); }
            if(nf_round15(k) == 0) num3(c, out + 2);
            else eq_term(out, c, "");
            return true;
        }
    case M_RAD: num(o->r, out); return true;
    case M_CIRC: num(o->k == GK_CIRC ? 2 * M_PI * o->r : o->r * (o->y2 - o->x2), out); return true;
    case M_ARC: num(o->r * (o->y2 - o->x2), out); return true;
    case M_AREA:
        if(ns == 3) {
            gob_t const *q = &G->o[s[2]];
            num(fabs((p->x - o->x) * (q->y - o->y) - (q->x - o->x) * (p->y - o->y)) / 2, out);
            return true;
        }
        if(o->k == GK_POLY) num(poly_area(o), out);
        else num(o->k == GK_CIRC ? M_PI * o->r * o->r : o->r * o->r * (o->y2 - o->x2) / 2, out);
        return true;
    case M_PERIM:
        if(ns == 3) {
            gob_t const *q = &G->o[s[2]];
            num(dist(o->x, o->y, p->x, p->y) + dist(p->x, p->y, q->x, q->y) + dist(q->x, q->y, o->x, o->y), out);
            return true;
        }
        num(o->k == GK_POLY ? poly_perim(o) : o->r * (o->y2 - o->x2) + 2 * o->r, out);
        return true;
    case M_VEC: num(o->x2 - o->x, a); num(o->y2 - o->y, b); sprintf(out, "%s,%s", a, b); return true;
    case M_ANGLE: case M_SUPP: {
        double t;
        if(ns == 1) t = o->y2 - o->x2;
        else t = two_angle(o, p);
        if(m == M_SUPP) t = M_PI - t;
        num(ang_out(t), out);
        return true;
    }
    case M_LABEL: case M_TEXT:
        if(o->k == GK_TEXT) strcpy(out, G->s[o->c]);
        else if(o->k == GK_MEAS || o->k == GK_EXPR) meas_label(o, out);
        else label_text(o, out);
        return true;
    case M_EXPR: {
        double v;
        if(m_ncap >= 0) { num(expr_value(o, &v, 0) == 1 ? v : NAN, out); return true; }
        strcpy(out, G->s[o->c]);
        return true;
    }
    }
    return false;
}

/* V101GEOM3: the unit after kind m's number (Settings > Angle Unit, Length Unit; cgemu: the status bar and the
   drawing, not the box) */
static char const *m_unit(int m)
{
    static char const *const len[8] = { "mm", "cm", "m", "km", "in", "ft", "yd", "mile" };
    static char sq[8];
    if(m == M_ANGLE || m == M_SUPP) return !set_get(SI_ANGLEUNIT) ? "" : angle_unit() ? "rad" : "\x9C";
    int u = set_get(SI_LENUNIT);
    if(u < 0 || u > 7) return "";
    if(m == M_AREA) { sprintf(sq, "%s\xE5\xC2", len[u]); return sq; }
    return m == M_LEN || m == M_RAD || m == M_CIRC || m == M_ARC || m == M_PERIM ? len[u] : "";
}

/* the text of a MEAS, EXPR or ANG in its Number Format; a TEXT's own */
static void txt_string(gob_t const *o, char *out)
{
    int keep = m_fmt;
    out[0] = 0;
    if(o->k == GK_TEXT) { strcpy(out, G->s[o->c]); return; }
    m_fmt = o->nf ? o->nf - 1 : 4;
    if(o->k == GK_MEAS) {
        int s[3] = { o->a, o->b, o->c }, ns = o->b < 0 ? 1 : o->c < 0 ? 2 : 3;
        bool two = o->mk == M_XY || o->mk == M_VEC;
        char t[96];
        meas_label(o, out);
        if(m_text(s, ns, o->mk, t)) sprintf(out + strlen(out), two ? "(%s)" : "%s%s", t, m_unit(o->mk));
    }
    else if(o->k == GK_EXPR) {
        double v;
        meas_label(o, out);
        if(expr_value(o, &v, 0) == 1) num(v, out + strlen(out));
    }
    else {
        double v = two_angle_at(o);
        num(ang_out(v), out);
        strcat(out, m_unit(M_ANGLE));
    }
    m_fmt = keep;
}

//--- The screen ---------------------------------------------------------------------------------------

/* tools (Draw 1-8, Draw Special 1-7, View 2-7, Construct 1-8, Transformations 1-6): picture tool - 1 */
enum { T_NONE, T_POINT, T_SEG, T_LINE, T_RAY, T_VEC, T_CIRC, T_ARC, T_SEMI,
       T_TRI, T_ISO, T_RECT, T_SQ, T_POLY, T_NGON, T_FUNC,
       T_ZBOX, T_PAN, T_SCROLL, T_ZIN, T_ZOUT, T_ZFIT,
       T_PBIS, T_PERP, T_MID, T_INT, T_ABIS, T_PAR, T_TAN, T_ATT,
       T_REFL, T_TRV, T_TRS, T_ROT, T_DIL, T_PREF, T_N };

static int tool;                /* on now (its picture in the tab) */
static int npick;               /* points or objects taken so far for it */
static int pick[16];            /* each: an object, or -1: a new place */
static double pkx[16], pky[16];
static int ngon_n = 5;
static int hv = -1;             /* under the pointer */
static bool mbox;               /* the measurement box is up */
static bool mraise;
static bool mdeg;               /* (cgemu) UP out of the box: the status bar keeps "Deg" (BACK out of it, or the
                                   box shut, shows the measurement again) */      /* (cgemu) the drawing 14 px up for the box, from VARIABLE until the box shuts,
                                   or a BACK straight after the VARIABLE that opened it */
static int mfocus;              /* 0 the drawing, 1 the kinds' "^", 2 the value, 3 the lock, 4 the right "^" */
static bool grasp;              /* XTT: the selection moves with the pointer */
static bool go_home;
static char msg[40];            /* a word in the status bar for one key */

static uint16_t const arrow[24] = { 0x8000, 0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xff00, 0xff80, 0xffc0,
    0xffe0, 0xfff0, 0xfff8, 0xfff0, 0xffc0, 0xff00, 0xff80, 0xf380, 0xc1c0, 0x01c0, 0x00e0, 0x00e0, 0x0070, 0x0060 };

/* the TOOLS key's picture (17 x 17, measured at 359, 189) */
static void tools_key(int x, int y)
{
    static uint8_t const w[17] = { 5, 9, 13, 13, 15, 15, 17, 17, 17, 17, 17, 15, 15, 13, 13, 9, 5 };
    for(int j = 0; j < 17; j++) {
        int h = w[j] / 2;
        for(int i = 8 - h; i <= 8 + h; i++) {
            bool hole = j >= 7 && j <= 9 && (i == 2 || i == 3 || i == 4 || i == 7 || i == 8 || i == 9 || i == 12 || i == 13 || i == 14);
            if(!hole) px(x + i, y + j, OS_BLACK);
        }
    }
}

/* the tool's tab at the top right (rows 24-65; its left edge rounded) */
static void tool_tab(int icon)
{
    static int8_t const e0[42] = { 5, 3, 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 5 };
    static int8_t const e1[42] = { 44, 5, 3, 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 5, 44 };
    int x0 = at_right(339);
    for(int j = 0; j < 42; j++) {
        int y = 24 + j;
        int a = e0[j], b = j == 0 || j == 41 ? FR_W - 1 - x0 : e1[j];
        for(int i = a; i <= b; i++) px(x0 + i, y, OS_BLACK);
        if(j > 0 && j < 41) {
            for(int i = b + 1; i < FR_W - x0; i++) px(x0 + i, y, OS_WHITE);
            if(j >= 1 && j <= 40)
                dsubimage(FR_X + x0 + b + 1, FR_Y + y, &img_geom_icons, b + 1 - 1, (icon * 40) + j - 1, 44 - b, 1, DIMAGE_NONE);
        }
    }
}

static bool no_word;            /* the status bar without its angle word (under Settings) */
/* what a tool asks for, in the status bar (cgemu) */
static char const *tool_prompt(void)
{
    switch(tool) {
    case T_REFL: return "Select Axis";
    case T_TRS: return "Select Vector";
    case T_ROT: return "Select Center of Rotation";
    case T_DIL: return "Select Center of Dilation";
    case T_PREF: return "Select Center Point";
    case T_TAN: return "Select Curve";
    case T_ATT: return "Select Display Position";
    }
    return NULL;
}
static bool hv_off;             /* V101GEOM2: after Go, nothing is lit under the pointer until the next key (cgemu) */
/* V101GEOM2 (cgemu): how a selected object under the pointer is lit: 0 not (after OK, ALPHA or XTT picked it), 1 its
   marks dithered (under a popup, after a tool was chosen or the box was put back), 2 dithered and its line yellow (after
   the pointer moved, or a TOOLS action without a tool) */
static int qlev = 2;
static bool in_popup;
static bool err_up;             /* V101GEOM2: under an error message the status bar has its angle word (cgemu: att) */
/* (cgemu) with a transformation tool on, only what it can pick is lit: a line for Reflection, a vector for Translation */
static int tools_q;              /* (cgemu) what a TOOLS action leaves: Animate's 2, a dialog's 1 */
static int qnow(void)
{
    if(tool) return tool == T_REFL || tool == T_TRS ? hv >= 0 && (tool == T_REFL ? ln_kind(G->o[hv].k) : G->o[hv].k == GK_VEC) ? qlev : 0 : 0;
    return in_popup && !err_up && qlev < 1 ? 1 : qlev;      /* TODOQ */
}
static bool anim_on;            /* V101GEOM2: Go is running: no pointer, no word in the status bar (cgemu) */
/* V101GEOM2 (cgemu): a point's coordinates show the minus as Casio's negative sign (narrower: status bar, box) */
static void neg_sign(char *t, int m)
{
    if(m != M_XY && m != M_SLOPE && m != M_EQN && m != M_VEC) return;
    char u[96];
    int j = 0;
    for(int i = 0; t[i] && j < 94; i++) u[j++] = t[i] == '-' && (m != M_EQN || !i || strchr("=,(", t[i - 1])) ? (char)0x87 : t[i];     /* (an equation's X-1: a minus) */
    u[j] = 0;
    strcpy(t, u);
}
static void b_status(void);      /* geom_box.inc: with the + on */
static void status_bar(void)
{
    if(os_extras) { b_status(); return; }
    os_status(&img_ps_status);
    if(no_word || anim_on) return;
    int s[MSEL], ns, k[8], nk, ki, m = err_up ? M_NONE : m_now(s, &ns, k, &nk, &ki);
    char t[96];
    if(m && meas_kind(G->o[s[0]].k)) m = M_NONE;     /* (cgemu: "Deg" with a pasted measurement selected) */
    if(m && G->o[s[0]].k == GK_TEXT) m = M_NONE;
    if(m == M_LABEL && !mbox) m = k[0];     /* (cgemu) its name chosen in the box, the box shut: the radius, the length... */
    char const *p = msg[0] ? msg : tool_prompt();
    if(p) put(39, 3, OSF_MENU, OS_WHITE, p);
    else if(!(mbox && mfocus) && !mdeg && !grasp && m && m_text(s, ns, m, t) && t[0]) {
        neg_sign(t, m);
        strcat(t, m_unit(m));
        put(39, 3, OSF_MENU, OS_WHITE, t);
    }
    else {
        int ms[MSEL], mns, mk[8], mnk, mki;
        if(mbox && mfocus == 2 && !in_popup && ((mki = m_now(ms, &mns, mk, &mnk, &mki)) == M_LABEL || mki == M_TEXT))        /* (cgemu) the box on a name: the alpha lock */
            dsubimage(FR_X + 16, FR_Y, &img_mod_alock, 0, 0, 23, 23, DIMAGE_NONE);
        dsubimage(FR_X + 77, FR_Y, angle_unit() ? &img_calc_status : &img_calc_status_deg, 77, 0, 25, 23, DIMAGE_NONE);
    }
}

static void grid_axes(void)
{
    int gr = set_get(SI_GEO_GRID), ax = set_get(SI_GEO_AXES);
    double sp = set_gridspace / 100.0;
    if(gr != 1 && sp > 0 && sp * vs >= 4) {
        double x0 = floor(s2wx(0) / sp) * sp, y0 = floor(s2wy(FR_H) / sp) * sp;
        for(double x = x0; x <= s2wx(FR_W) + sp; x += sp) {
            double sx, sy;
            w2s(x, 0, &sx, &sy);
            int X = ifl(sx + 0.5);
            if(gr == 2) for(int y = TOP; y < FR_H; y++) px(X, y, 0xc618);
            else for(double y = y0; y <= s2wy(TOP) + sp; y += sp) { w2s(x, y, &sx, &sy); px(X, ifl(sy + 0.5), 0x8410); }
        }
        if(gr == 2) for(double y = y0; y <= s2wy(TOP) + sp; y += sp) {
            double sx, sy;
            w2s(0, y, &sx, &sy);
            int Y = ifl(sy + 0.5);
            for(int x = 0; x < FR_W; x++) px(x, Y, 0xc618);
        }
    }
    if(ax != 1) {
        double sx, sy;
        w2s(0, 0, &sx, &sy);
        int X = ifl(sx + 0.5), Y = ifl(sy + 0.5);
        for(int x = 0; x < FR_W; x++) px(x, Y, OS_BLACK);
        for(int y = TOP; y < FR_H; y++) px(X, y, OS_BLACK);
        if(ax == 2 && sp > 0 && sp * vs >= 4) {
            for(double x = floor(s2wx(0) / sp) * sp; x <= s2wx(FR_W); x += sp) { w2s(x, 0, &sx, &sy); px(ifl(sx + .5), Y - 1, OS_BLACK); px(ifl(sx + .5), Y + 1, OS_BLACK); }
            for(double y = floor(s2wy(FR_H) / sp) * sp; y <= s2wy(TOP); y += sp) { w2s(0, y, &sx, &sy); px(X - 1, ifl(sy + .5), OS_BLACK); px(X + 1, ifl(sy + .5), OS_BLACK); }
        }
    }
}

static void spt_xy(double x, double y, int *X, int *Y)
{
    double sx, sy;
    w2s(x, y, &sx, &sy);
    *X = ifl(sx + 0.5); *Y = ifl(sy + 0.5);
}
static void spt(gob_t const *o, int *x, int *y) { spt_xy(o->x, o->y, x, y); }

/* the marks on an object (measured, cgemu): under the pointer, hollow squares 19 px across with a 4 px
   edge; selected, filled squares 13 px across; both inverting what is under them */
static void xbox(int cx, int cy, bool hollow)
{
    int a = hollow ? 9 : 6;
    for(int j = -a; j <= a; j++)
        for(int i = -a; i <= a; i++)
            if(!hollow || abs(j) > 5 || abs(i) > 5)
                px(cx + i, cy + j, getpx(cx + i, cy + j) == OS_BLACK ? OS_WHITE : OS_BLACK);
}
/* V101GEOM2 (cgemu): the pointer over a selected object: its marks' 19 px squares with every other pixel
   inverted (black and white only), the even ones on an even row (V101GEOM3) */
static void dither(int cx, int cy)
{
    for(int j = -9; j <= 9; j++)
        for(int i = -9; i <= 9; i++) {
            if(!((i + cy + j) & 1)) continue;
            uint16_t c = getpx(cx + i, cy + j);
            if(c == OS_BLACK || c == OS_WHITE) px(cx + i, cy + j, c == OS_BLACK ? OS_WHITE : OS_BLACK);
        }
}
/* style: 1 under the pointer (hollow), 2 selected (filled), 3 / 4 selected under the pointer (a line's, a
   circle's), 5 none, 7 selected under the pointer, only its marks lit */
static void handle(int x, int y, int style)
{
    if(!style || style == 5 || os_extras) return;       /* (+ : blue says it, geom_box.inc) */
    xbox(x, y, style == 1);
    if(style >= 3) dither(x, y);
}

/* the equal sides' tick marks (fixed figures): count across the middle of p-q */
static void ticks(int x0, int y0, int x1, int y1, int n)
{
    double dx = x1 - x0, dy = y1 - y0, l = hypot(dx, dy);
    if(l < 1) return;
    dx /= l; dy /= l;
    for(int k = 0; k < n; k++) {
        double o = (k - (n - 1) / 2.0) * 6, cx = (x0 + x1) / 2.0 + o * dx, cy = (y0 + y1) / 2.0 + o * dy;
        seg_px(ifl(cx - 9 * dy + .5), ifl(cy + 9 * dx + .5), ifl(cx + 9 * dy + .5), ifl(cy - 9 * dx + .5), OS_BLACK);
    }
}

static double fval(gob_t const *o, double x, bool *ok);
/* V101GEOM3 (cgemu): a text, pasted measurement or expression: its box, 21 rows, 16 up from its place */
#define TXT_H 21
#define ANG_ARM 29
#define ANG_R 24
#define ANG_L 48
static bool medit_expr(void);
static int txt_box(gob_t const *o, char *s, int *x, int *y)
{
    txt_string(o, s);
    spt_xy(o->t, o->u, x, y);
    *x += 1; *y -= 16;
    return os_text_raw_width(OSF_MENU, s);
}
static void txt_tag(int x, int y, char const *s)        /* an @ label, white on black, up to x */
{
    int w = os_text_width(OSF_MENU, s);
    bar(x - w, y, x - 1, y + TXT_H - 1, OS_BLACK);
    put(x - w, y + 3, OSF_MENU, OS_WHITE, s);
}
static void txt_draw(gob_t const *o, int style)        /* 0 plain, 1 under the pointer, 2 selected, 3 both */
{
    char s[160];
    int x, y, w = txt_box(o, s, &x, &y);
    if(!w) return;
    if(style == 1) { bar(x - 3, y - 3, x + w + 2, y + TXT_H + 2, OS_BLACK); }
    if(style == 3)
        for(int j = y - 3; j < y + TXT_H + 3; j++) for(int i = x - 3; i < x + w + 3; i++) if((i - x + j - y) & 1) px(i, j, getpx(i, j) == OS_BLACK ? OS_WHITE : OS_BLACK);
    bar(x, y, x + w - 1, y + TXT_H - 1, style >= 2 ? OS_BLACK : OS_WHITE);
    put_own(x, y + 3, OSF_MENU, style & 1 && qlev == 2 ? YELLOW : style > 1 ? OS_WHITE : OS_BLACK, s);
}
static void txt_tags(gob_t const *o)
{
    char s[160], t[16];
    int x, y;
    if(!txt_box(o, s, &x, &y)) return;
    {
        if(o->k == GK_MEAS && (o->mk == M_XY || o->mk == M_VEC)) {
            sprintf(t, "@%dY", o->id); txt_tag(x, y, t);
            int w2 = os_text_width(OSF_MENU, t);
            sprintf(t, "@%dX", o->id); txt_tag(x - w2 - 1, y, t);
        }
        else { sprintf(t, "@%d", o->id); txt_tag(x, y, t); }
    }
}

/* Attached Angle (cgemu): two arms 28 px long from the corner, an arc 25 px round it, the angle in the middle of a
   place 48 px along; the same size at every zoom. 1 yellow and a hollow square on the arc, 2 thick and a filled one */
static void ang_place(gob_t const *o, double *cx, double *cy, double *a0, double *a1)
{
    double ux, uy, wx, wy;
    ang_arms(o, &ux, &uy, &wx, &wy);
    w2s(o->x, o->y, cx, cy);
    double p = atan2(uy, ux), q = atan2(wy, wx);
    while(q < p) q += 2 * M_PI;
    if(q - p > M_PI) { double t = p; p = q; q = t + 2 * M_PI; }
    *a0 = p; *a1 = q;
}
static void ang_draw(gob_t const *o, int style, uint16_t c)
{
    double cx, cy, a0, a1;
    ang_place(o, &cx, &cy, &a0, &a1);
    int w = style >= 2, X = ifl(cx + .5), Y = ifl(cy + .5);
    if((style & 1) && qlev == 2) c = YELLOW;
    if(style == 1) {
        double m = (a0 + a1) / 2;
        handle(ifl(cx + ANG_R * cos(m) + .5), ifl(cy - ANG_R * sin(m) + .5), style);
    }
    for(int i = 0; i < 2; i++) {
        double a = i ? a1 : a0;
        int x = ifl(cx + ANG_ARM * cos(a) + .5), y = ifl(cy - ANG_ARM * sin(a) + .5);
        if(w) thick_seg(X, Y, x, y, 1, c); else seg_px(X, Y, x, y, c);
    }
    n5 = 6; round_px(cx, cy, ANG_R, a0, a1, false, w, c); n5 = 0;
    if(w) {                 /* (cgemu) a selected one's mark inverts the arc */
        double m = (a0 + a1) / 2;
        handle(ifl(cx + ANG_R * cos(m) + .5), ifl(cy - ANG_R * sin(m) + .5), style);
    }
}
static void ang_text(gob_t const *o)
{
    char s[64];
    double cx, cy, a0, a1;
    txt_string(o, s);
    ang_place(o, &cx, &cy, &a0, &a1);
    double m = (a0 + a1) / 2;
    int w = os_text_width(OSF_MENU, s), x = ifl(cx + ANG_L * cos(m)) - (w + 1) / 2 + 2, y = ifl(cy - ANG_L * sin(m)) - 22;
    bar(x, y, x + w - 1, y + TXT_H - 1, OS_WHITE);
    put(x, y + 3, OSF_MENU, OS_BLACK, s);
}

/* V101GEOM2 (cgemu): a selected curve's marks invert on top of the points (a point on a selected segment at its
   mark): 1 its line only, 2 its marks only, 0 both */
static int hmode;
static void draw_curve(gob_t const *o, int style)      /* 0 plain, 1 under the pointer, 2 selected, 3 both, 5 its line yellow, 7 both (only the marks lit) */
{
    if(os_extras && style == 5) return;      /* + : what is selected is blue, and stays so under the pointer */
    uint16_t c = os_extras && (style >= 2 || (style == 1 && (qlev == 2 || tool))) ? BLUE : (style == 1 || style == 5) && (qlev == 2 || tool) ? YELLOW : o->fl & F_GREEN ? 0x07e0 : OS_BLACK;
    int w = style >= 2 ? 1 : 0;
    if(o->k == GK_ANG) { if(hmode != 2) ang_draw(o, style == 5 ? 1 : style == 7 ? 2 : style, OS_BLACK); return; }
    if(o->k == GK_FUNC) {
        bool had = false;
        int ly = 0;
        if(hmode != 1 && style) for(int q = 1; q < 4; q++) {       /* (V101GEOM3, cgemu) its marks at the quarters of the screen */
            bool ok;
            double x = q * (FR_W - 1) / 4.0, y = fval(o, vcx + (x - OX) / vs, &ok), sx, sy;
            w2s(0, y, &sx, &sy);
            if(ok && fabs(sy) < 30000) handle((int)(x + .5), ifl(sy + .5), style);
        }
        if(hmode == 2) return;
        bool smooth = ln_begin(0, TOP, FR_W - 1, FR_H - 1, w ? OS_BLACK : c, w ? GT_THIN + LN_WIDE : GT_THIN);
        double before = 0;
        for(int x = 0; x < FR_W; x++) {
            bool ok;
            double y = fval(o, s2wx(x), &ok), sx, sy;
            w2s(0, y, &sx, &sy);
            if(smooth) {
                if(!ok || fabs(sy) >= 30000 || (had && fabs(sy - before) >= FR_H)) { ln_lift(); had = false; }
                if(ok && fabs(sy) < 30000) { ln_to(x, sy); before = sy; had = true; }
                continue;
            }
            if(ok && fabs(sy) < 30000) {
                int Y = ifl(sy + .5);
                if(had && abs(Y - ly) < FR_H) { if(w) thick_seg(x - 1, ly, x, Y, 1, c); else seg_px(x - 1, ly, x, Y, c); }
                ly = Y; had = true;
            }
            else had = false;
        }
        if(smooth) ln_end();
        return;
    }
    if(ln_kind(o->k)) {
        int xa, ya, xb, yb;
        if(!line_ends(o, &xa, &ya, &xb, &yb)) return;
        if(hmode != 2) { if(w) thick_seg(xa, ya, xb, yb, 1, c); else seg_px(xa, ya, xb, yb, c); }
        if(o->k == GK_SEG || o->k == GK_VEC || o->k == GK_RAY) {      /* the marks a third of the way from each end (a ray: of A B, cgemu) */
            int ax, ay, bx, by;
            spt_xy(o->x, o->y, &ax, &ay); spt_xy(o->x2, o->y2, &bx, &by);
            xa = ax; ya = ay; xb = bx; yb = by;
        }
        if(o->k == GK_VEC && hmode != 2) {
            double sx0, sy0, sx1, sy1;
            w2s(o->x, o->y, &sx0, &sy0); w2s(o->x2, o->y2, &sx1, &sy1);
            double l = hypot(sx1 - sx0, sy1 - sy0), ux = (sx1 - sx0) / l, uy = (sy1 - sy0) / l;
            for(int s = -6; s <= 6 && l > 0; s += 12) {     /* (V101GEOM3, cgemu) 12 px back and 6 to each side */
                int ex = ifl(sx1 - 12 * ux - s * uy + .5), ey = ifl(sy1 - 12 * uy + s * ux + .5);
                int tx = ifl(sx1 + .5), ty = ifl(sy1 + .5);
                if(w) thick_seg(tx, ty, ex, ey, 1, c); else seg_px(tx, ty, ex, ey, c);
            }
        }
        if(hmode == 1) return;
        handle((xa * 2 + xb + 1) / 3, (ya * 2 + yb + 1) / 3, style); handle((xa + xb * 2 + 1) / 3, (ya + yb * 2 + 1) / 3, style);
        if(style == 7 && line_ends(o, &xa, &ya, &xb, &yb)) thick_seg(xa, ya, xb, yb, 1, c);   /* (cgemu) its line over the marks */
    }
    else if(rd_kind(o->k)) {
        double cx, cy;
        w2s(o->x, o->y, &cx, &cy);
        if(hmode != 2) round_px(cx, cy, o->r * vs, o->x2, o->y2, o->k == GK_CIRC, w, c);
        if(o->k == GK_CIRC && hmode != 1) {
            int r = ifl(o->r * vs * 0.7071 + 0.5), X = ifl(cx + .5), Y = ifl(cy + .5);
            if(style == 3) style = 4;
            handle(X - r, Y - r, style); handle(X + r, Y - r, style); handle(X - r, Y + r, style); handle(X + r, Y + r, style);
        }
        else if(hmode != 1)             /* (V101GEOM3, cgemu) an arc's: a third of the way from each end */
            for(int i = 1; i <= 2; i++) {
                double a = o->x2 + (o->y2 - o->x2) * i / 3;
                handle(ifl(cx + o->r * vs * cos(a) + .5), ifl(cy - o->r * vs * sin(a) + .5), style);
            }
    }
    else if(o->k == GK_POLY && hmode != 2) {
        for(int j = 0; j < o->n; j++) {
            int x0, y0, x1, y1;
            spt(&G->o[G->v[o->a + j]], &x0, &y0); spt(&G->o[G->v[o->a + (j + 1) % o->n]], &x1, &y1);
            if(w) thick_seg(x0, y0, x1, y1, 1, c); else seg_px(x0, y0, x1, y1, c);
            int nt = (o->c >> (2 * j)) & 3;
            if(nt && style != 1 && style != 5 && j < 8) ticks(x0, y0, x1, y1, nt);
        }
    }
}

static void draw_point(int i, int style)
{
    gob_t const *o = &G->o[i];
    int x, y;
    spt(o, &x, &y);
    if(style >= 2 && (y < 23 || (mbox && y >= at_bottom(190)))) return;     /* (cgemu) a selected point above the drawing or under the measurement box: no part of its box shows */
    if(style >= 2 && os_extras) {       /* + : a blue ring */
        for(int j = -5; j <= 5; j++) for(int k = -5; k <= 5; k++) { int d = j * j + k * k; if(d <= 28) px(x + k, y + j, d > 8 ? BLUE : OS_WHITE); }
        return;
    }
    if(style >= 2) {
        /* selected: a box inverting what is there, with a white hole (V101GEOM2, cgemu: under the pointer the hole
           is yellow and the box dithered) */
        for(int j = -6; j <= 6; j++) for(int k = -6; k <= 6; k++)
            px(x + k, y + j, k * k + j * j <= 10 ? style == 3 ? YELLOW : OS_WHITE : getpx(x + k, y + j) == OS_BLACK ? OS_WHITE : OS_BLACK);
        if(style >= 3) dither(x, y);
    }
    else if(style == 1 && os_extras) {  /* + : a thin ring round it */
        for(int j = -7; j <= 7; j++) for(int k = -7; k <= 7; k++) { int d = j * j + k * k; if(d <= 56 && d > 34) px(x + k, y + j, qlev == 2 || tool ? BLUE : OS_BLACK); }
        dot(x, y, OS_BLACK);
    }
    else if(style == 1) {
        /* under the pointer: a yellow dot in a black ring 19 px across, 4 thick */
        for(int j = -9; j <= 9; j++) for(int k = -9; k <= 9; k++)       /* inverting what is there */
            if(abs(j) >= 6 || abs(k) >= 6) px(x + k, y + j, getpx(x + k, y + j) == OS_BLACK ? OS_WHITE : OS_BLACK);
        dot(x, y, qlev == 2 || tool ? YELLOW : OS_BLACK);
    }
    else dot(x, y, o->fl & F_GREEN ? 0x07e0 : OS_BLACK);
}

/* a point's letter: away from the lines that meet there */
static void draw_label(int i)
{
    gob_t const *o = &G->o[i];
    if(!o->ls && !((pt_kind(o->k) || o->k == GK_VEC) && o->lab)) return;
    int x, y;
    if(!pt_kind(o->k)) {        /* V101GEOM3 (cgemu): a line's or a circle's own name */
        if(o->k > GK_POLY || o->k == GK_XF) return;
        char t[36];
        label_text(o, t);
        double sx, sy;
        if(ln_kind(o->k)) { w2s((o->x + o->x2) / 2, (o->y + o->y2) / 2, &sx, &sy); put_own(ifl(sx + .5) + ((o->x2 - o->x) * (o->y2 - o->y) > 1e-12 ? -os_text_raw_width(OSF_MENU, t) : 3), ifl(sy + .5) - 15, OSF_MENU, OS_BLACK, t); }     /* (cgemu) on its upper side */
        else if(rd_kind(o->k)) { w2s(o->x, o->y + o->r, &sx, &sy); put_own(ifl(sx + .5) - os_text_raw_width(OSF_MENU, t) / 2, ifl(sy + .5) + 1, OSF_MENU, OS_BLACK, t); }
        return;
    }
    spt(o, &x, &y);
    /* the OS's side: away from the middle of the screen (191.5, 119.5), where the drawing is now (V101GEOM3, cgemu:
       after Zoom to Fit too) */
    double dx, dy;
    w2s(o->x, o->y, &dx, &dy);
    dx -= MIDX; dy += yoff - MIDY;
    char s[36];
    label_text(o, s);
    int w = os_text_raw_width(OSF_MENU, s);
    int lx = dx > 0 ? x + 2 : x - w;
    int ly = dy < 1e-6 ? y - 14 : y + 2;
    if(ly >= TOP - 1 && ly + 14 <= FR_H - yoff + 1) put_own(lx, ly, OSF_MENU, o->fl & F_GREEN ? 0x07e0 : OS_BLACK, s);     /* (cgemu) all of it or none */
}

/* the first point of a figure being drawn: a small cross */
static void cross(int x, int y)
{
    for(int k = -2; k <= 2; k++) { px(x + k, y, OS_BLACK); px(x, y + k, OS_BLACK); }
}

static void rubber(void);
static void box_figure(void);
static int gx0, gy0;
static bool gpan;
static void grasp_box(int *x0, int *y0, int *x1, int *y1);
static void bits32(int x, int y, uint32_t const *r, int h, int w, uint16_t c);
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
/* Grasp's pointer (cgemu: XTT), its top left at the pointer */
static uint32_t const hand[23] = { 0x00f78000, 0x1fffc000, 0x3f8ce000, 0x71c66000, 0xe0e33000, 0xc4713000, 0xce381800, 0xcf101800,
    0xfb800c00, 0x71800c00, 0x01c00c00, 0x78c00c00, 0xfcc00c00, 0xcec00c00, 0xc7c00600, 0xe1800600, 0x70000300, 0x38000300,
    0x1e000000, 0x07c00000, 0x00f80000, 0x003f0000, 0x00070000 };
static uint32_t const hand_in[23] = { 0x00000000, 0x00000000, 0x00730000, 0x0e398000, 0x1f1cc000, 0x3b8ec000, 0x31c7e000, 0x30efe000, 0x007ff000, 0x007ff000, 0x003ff000, 0x003ff000, 0x003ff000, 0x303ff000, 0x383ff800, 0x1e7ff800, 0x0ffffc00, 0x07fffc00, 0x01ffff00, 0x003fff00, 0x0007ff00, 0x0000ff00, 0x0000ff00 };       /* white inside */
static void set_tool(int t);
static bool att_start(int a, int b);
static void mbox_draw(void);
static void trace_draw(void);

/* the zoom box (cgemu, V101GEOM3): from the point picked towards the pointer, as big as reaches it, twice as wide as high */
static void zoom_box(int *ax, int *ay, int *bx, int *by)
{
    spt_xy(pkx[0], pky[0], ax, ay);
    int dx = mx - *ax, dy = my - *ay, h = imax(abs(dy), (abs(dx) + 1) / 2);
    *bx = *ax + (dx < 0 ? -2 : 2) * h; *by = *ay + (dy < 0 ? -h : h);
}
static void inv_px(int x, int y) { px(x, y, getpx(x, y) == OS_BLACK ? OS_WHITE : OS_BLACK); }
static gob_t att;               /* V101GEOM3: Attached Angle being placed */
static bool msg3;               /* (cgemu) Animate > Table with none: no "Press [TOOLS]" behind the message */
static void draw_all(void);
static void draw_screen(void)
{
    if(tool != T_ZBOX) { draw_all(); return; }
    /* V110AUDITGRAPH (cgemu): the zoom box is drawn with nothing lit; what was selected still is after it */
    uint8_t was[GMAX];
    int h = hv;
    hv = -1;
    for(int i = 0; i < G->n; i++) { was[i] = (G->o[i].fl & F_SEL) != 0; G->o[i].fl &= ~F_SEL; }
    draw_all();
    for(int i = 0; i < G->n; i++) if(was[i]) G->o[i].fl |= F_SEL;
    hv = h;
}
static void b_paper(void), b_ask_draw(void), b_live(void), b_info(void), b_measure(void), b_hints(void);
static bool b_asks(void);
static bool b_measure_key(int k);
static void draw_all(void)
{
    yoff = mbox && mraise ? RAISE : 0;
    os_clear();
    theme_canvas();
    bar(0, TOP, FR_W - 1, FR_H - 1, OS_WHITE);
    if(os_extras) b_paper();
    grid_axes();
    bool late = !err_up;            /* (cgemu) a curve under the pointer is drawn over the texts, the points and the letters */
    for(int z = -1; z <= 1; z++)
        for(int pass = 0; pass < 2; pass++)
            for(int i = 0; i < G->n; i++) {
                gob_t const *o = &G->o[i];
                if((o->fl & (F_HIDE | F_BAD)) || pt_kind(o->k) || o->k == GK_XF || o->z != z || txt_kind(o->k)) continue;
                bool s = o->fl & F_SEL;
                if(late && i == hv && !s) continue;
                int h = i == hv && !err_up && (!s || qnow());
                if(pass == (s || h)) { hmode = s; draw_curve(o, s ? h ? qnow() == 2 ? 3 : 7 : 2 : h ? 1 : 0); hmode = 0; }
            }
    for(int z = -1; z <= 1; z++)
        for(int i = 0; i < G->n; i++) {
            gob_t const *o = &G->o[i];
            if((o->fl & (F_HIDE | F_BAD)) || o->z != z) continue;
            if(o->k == GK_ANG) ang_text(o);
            if(!txt_kind(o->k)) continue;
            bool s = o->fl & F_SEL;
            if(i == hv && !err_up && !tool) continue;
            txt_draw(o, s * 2);
        }
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        if((o->fl & (F_HIDE | F_BAD)) || !pt_kind(o->k)) continue;
        if(!(o->fl & F_SEL)) draw_point(i, 0);
    }
    if(late && hv >= 0 && !pt_kind(G->o[hv].k) && !txt_kind(G->o[hv].k) && !(G->o[hv].fl & (F_SEL | F_HIDE | F_BAD))) { hmode = 2; draw_curve(&G->o[hv], 1); hmode = 1; draw_curve(&G->o[hv], 1); hmode = 0; }
    if(hv >= 0 && pt_kind(G->o[hv].k) && !(G->o[hv].fl & (F_SEL | F_HIDE | F_BAD))) draw_point(hv, 1);
    /* (V101GEOM3, cgemu) a selected point lit under the pointer: its mark under the letters */
    int lit = hv >= 0 && !err_up && qnow() && (G->o[hv].fl & F_SEL) && !(G->o[hv].fl & (F_HIDE | F_BAD)) && !txt_kind(G->o[hv].k) ? hv : -1;
    if(lit >= 0 && pt_kind(G->o[lit].k)) draw_point(lit, qnow() == 2 ? 3 : 4);
    for(int i = 0; i < G->n; i++)
        if(!(G->o[i].fl & (F_HIDE | F_BAD)) && G->o[i].k != GK_XF) draw_label(i);
    for(int i = 0; i < G->n; i++) {         /* (V101GEOM3, cgemu) the marks over the letters, inverting them */
        gob_t const *o = &G->o[i];
        if((o->fl & (F_HIDE | F_BAD)) || !pt_kind(o->k) || !(o->fl & F_SEL) || i == lit) continue;
        draw_point(i, 2);
    }
    hmode = 2;
    for(int z = -1; z <= 1; z++)
        for(int i = 0; i < G->n; i++) {
            gob_t const *o = &G->o[i];
            if((o->fl & (F_HIDE | F_BAD)) || pt_kind(o->k) || o->k == GK_XF || o->z != z || !(o->fl & F_SEL) || txt_kind(o->k) || i == lit) continue;
            draw_curve(o, 2);
        }
    hmode = 0;
    if(grasp && !gpan) {            /* where the selection goes: a box inverting what is there (V101GEOM3, cgemu) */
        int x0, y0, x1, y1, dx = mx - gx0, dy = my - gy0;
        grasp_box(&x0, &y0, &x1, &y1);
        for(int x = x0; x <= x1; x++) { inv_px(x + dx, y0 + dy); if(y1 > y0) inv_px(x + dx, y1 + dy); }
        for(int y = y0 + 1; y < y1; y++) { inv_px(x0 + dx, y + dy); if(x1 > x0) inv_px(x1 + dx, y + dy); }
    }
    if(tool == T_ATT) { ang_draw(&att, 0, PINK); ang_text(&att); }
    if(lit >= 0 && !pt_kind(G->o[lit].k)) { hmode = 2; draw_curve(&G->o[lit], qnow() == 2 ? 3 : 7); hmode = 0; if(qnow() == 2) draw_curve(&G->o[lit], 5); }
    if(hv >= 0 && txt_kind(G->o[hv].k) && !err_up && !tool) txt_draw(&G->o[hv], G->o[hv].fl & F_SEL ? 3 : 1);
    if(medit_expr()) for(int i = 0; i < G->n; i++) if(G->o[i].id && txt_kind(G->o[i].k) && !(G->o[i].fl & (F_HIDE | F_BAD))) txt_tags(&G->o[i]);
    trace_draw();
    rubber();
    if(G->n == 0 && !mbox && !msg3 && !os_extras) {
        put(at_right(355) - os_text_width(OSF_MENU, "Press [TOOLS]"), at_bottom(189), OSF_MENU, OS_BLACK, "Press [TOOLS]");
        tools_key(at_right(359), at_bottom(189));
    }
    /* (V110AUDITGRAPH, cgemu: no tool's picture under a list or a dialog) */
    if(os_extras) {}
    else if(!in_popup && grasp && tool != T_PAN) tool_tab(35);
    else if(!in_popup && tool && tool <= T_PREF && tool != T_ATT) tool_tab(tool - 1);
    if(tool == T_ZBOX && npick) {   /* the zoom box (pink) */
        int ax, ay, bx, by;
        zoom_box(&ax, &ay, &bx, &by);
        for(int x = imin(ax, bx); x <= imax(ax, bx); x++) { px(x, ay, PINK); px(x, by, PINK); }
        for(int y = imin(ay, by); y <= imax(ay, by); y++) { px(ax, y, PINK); px(bx, y, PINK); }
    }
    status_bar();
    if(os_extras) {                 /* + : the pointer under the cards and the bar of keys */
        if(!anim_on && !err_up && !in_popup && grasp) { bits32(mx, my, hand_in, 23, 24, 0xffdf); bits32(mx, my, hand, 23, 24, PINK); }
        else if(!anim_on && !err_up && !in_popup && !mbox && !b_asks() && tool != T_SCROLL && tool != T_ATT) bits16(mx, my, arrow, 24, PINK);
        if(!anim_on) { if(b_asks()) b_ask_draw(); else if(!mbox) b_info(); }
        if(!anim_on && !err_up && !in_popup) b_live();
        if(mbox) b_measure();
        b_hints();
        return;
    }
    if(anim_on || err_up) { if(mbox && !os_extras) mbox_draw(); return; }     /* (cgemu: no pointer under an error message) */
    if(grasp) {
        bits32(mx, my, hand_in, 23, 24, 0xffdf);
        bits32(mx, my, hand, 23, 24, PINK);
    }
    else if(!(mbox && mfocus) && tool != T_SCROLL && tool != T_ATT) bits16(mx, my, arrow, 24, PINK);
    if(mbox && !os_extras) mbox_draw();
}

//--- What is under the pointer ---------------------------------------------------------------------

static double seg_d(double px_, double py_, double x0, double y0, double x1, double y1)
{
    double dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
    double t = l > 0 ? ((px_ - x0) * dx + (py_ - y0) * dy) / l : 0;
    if(t < 0) t = 0;
    if(t > 1) t = 1;
    return hypot(px_ - x0 - t * dx, py_ - y0 - t * dy);
}

static double curve_d(gob_t const *o, int x, int y)
{
    if(ln_kind(o->k)) {
        int xa, ya, xb, yb;
        if(!line_ends(o, &xa, &ya, &xb, &yb)) return 1e9;
        return seg_d(x, y, xa, ya, xb, yb);
    }
    if(rd_kind(o->k)) {
        double cx, cy;
        w2s(o->x, o->y, &cx, &cy);
        double d = fabs(hypot(x - cx, y - cy) - o->r * vs);
        if(o->k != GK_CIRC) {
            double a = atan2(cy - y, x - cx);
            while(a < o->x2) a += 2 * M_PI;
            if(a > o->y2 + 1e-9) return 1e9;
        }
        return d;
    }
    if(o->k == GK_POLY) {
        double best = 1e9;
        for(int j = 0; j < o->n; j++) {
            int x0, y0, x1, y1;
            spt(&G->o[G->v[o->a + j]], &x0, &y0); spt(&G->o[G->v[o->a + (j + 1) % o->n]], &x1, &y1);
            double d = seg_d(x, y, x0, y0, x1, y1);
            if(d < best) best = d;
        }
        return best;
    }
    if(txt_kind(o->k)) {
        char s[160];
        int X, Y, w = txt_box(o, s, &X, &Y);
        return w && x >= X - 3 && x < X + w + 3 && y >= Y - 3 && y < Y + TXT_H + 3 ? 1 : 1e9;
    }
    if(o->k == GK_ANG) {
        double cx, cy, a0, a1, d = 1e9;
        ang_place(o, &cx, &cy, &a0, &a1);
        for(int i = 0; i < 2; i++) { double a = i ? a1 : a0; d = fmin(d, seg_d(x, y, cx, cy, cx + ANG_ARM * cos(a), cy - ANG_ARM * sin(a))); }
        double a = atan2(cy - y, x - cx);
        while(a < a0) a += 2 * M_PI;
        if(a <= a1) d = fmin(d, fabs(hypot(x - cx, y - cy) - ANG_R));
        return d;
    }
    if(o->k == GK_FUNC) {
        bool ok;
        double v = fval(o, s2wx(x), &ok), sx, sy;
        w2s(0, v, &sx, &sy);
        return ok ? fabs(sy - y) : 1e9;
    }
    return 1e9;
}

/* the point under the pointer (5 px), else the nearest curve (4.1 px: cgemu lights one 4.02 away), else -1 */
static int under(bool points_only)
{
    int best = -1;
    double bd = 1e9;
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        if((o->fl & (F_HIDE | F_BAD)) || !pt_kind(o->k)) continue;
        int x, y;
        spt(o, &x, &y);
        if(abs(x - mx) < 5 && abs(y - my) < 5) {
            double d = hypot(x - mx, y - my);
            if(d < bd) { bd = d; best = i; }
        }
    }
    if(points_only || (best >= 0 && !(mraise && bd > 2.5))) return best;
    if(best >= 0) {                 /* (cgemu, V101GEOM3) while the box is up a text beside a point is nearer than it */
        for(int i = 0; i < G->n; i++) if(!(G->o[i].fl & (F_HIDE | F_BAD)) && txt_kind(G->o[i].k) && curve_d(&G->o[i], mx, my) <= 1) best = i;
        return best;
    }
    for(int pass = 0; pass < 3 && (best < 0 || (pass == 2 && mraise && bd > 2.5)); pass++)     /* a polygon only where none of its sides is; a text only where no curve is */
        for(int i = 0; i < G->n; i++) {
            gob_t const *o = &G->o[i];
            if((o->fl & (F_HIDE | F_BAD)) || pt_kind(o->k) || o->k == GK_XF || (txt_kind(o->k) ? 2 : o->k == GK_POLY) != pass) continue;
            double d = curve_d(o, mx, my);
            if(d <= 4.1 && (d < bd - 1 || (o->k == GK_ANG && d <= bd + 1))) { bd = d; best = i; }
        }
    return best;
}

//--- Selecting --------------------------------------------------------------------------------------

static uint16_t sel_seq;
static bool unlit;              /* and nothing is lit until the pointer moves */
static void select_one(int i, bool on)
{
    all_sel = false;
    gob_t *o = &G->o[i];
    if(on) { o->fl |= F_SEL; o->sq = ++sel_seq; }
    else o->fl &= ~F_SEL;
    mkind = -1;
}
static void deselect_all(void) { for(int i = 0; i < G->n; i++) G->o[i].fl &= ~F_SEL; mkind = -1; }
static void select_all(void) { for(int i = 0; i < G->n; i++) if(!(G->o[i].fl & (F_HIDE | F_BAD)) && G->o[i].k != GK_XF) select_one(i, true); }

/* the selection in the order it was made */
static int sel_ordered(int *s, int max)
{
    int n = sel_list(s, max);
    if(n > max) return n;
    for(int i = 1; i < n; i++)
        for(int j = i; j > 0 && G->o[s[j]].sq < G->o[s[j - 1]].sq; j--) { int t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; }
    return n;
}

/* ALPHA, Edit > Select Figure: what is under the pointer and everything joined to it */
static void select_figure(void)
{
    int i = hv >= 0 ? hv : under(false);
    if(i < 0) return;
    select_one(i, true);
    for(bool more = true; more; ) {
        more = false;
        for(int j = 0; j < G->n; j++) {
            gob_t *o = &G->o[j];
            if((o->fl & (F_HIDE | F_BAD)) || o->k == GK_XF) continue;
            bool sel = o->fl & F_SEL;
            /* a selected figure takes its points; a figure on a selected point comes too */
            for(int m = 0; m < G->n; m++) {
                gob_t *p = &G->o[m];
                if(m == j || !(p->fl & F_SEL)) continue;
                bool link = uses(o, m) || uses(p, j);
                if(link && !sel) { select_one(j, true); sel = more = true; }
            }
        }
    }
}

//--- Tools ---------------------------------------------------------------------------------------

/* points a tool takes (0: it works on the selection) */
static int tool_points(int t)
{
    switch(t) {
    case T_POINT: return 1;
    case T_SEG: case T_LINE: case T_RAY: case T_VEC: case T_CIRC: case T_SEMI: case T_NGON: return 2;
    case T_TRI: case T_ISO: case T_RECT: case T_SQ: return 2;          /* a box's corners */
    case T_ARC: return 3;
    case T_POLY: return 99;
    }
    return 0;
}

/* a pick made into a point object (a new one as needed) */
static int pick_point(int k)
{
    int p = pick[k];
    if(p >= 0) return p;
    if(p <= -1000) {
        gob_t const *c = &G->o[-1000 - p];
        return add(GK_ON, -1000 - p, -1, -1, on_t(c, pkx[k], pky[k]), 0);
    }
    int i = add(GK_PT, -1, -1, -1, pkx[k], pky[k]);
    if(i >= 0 && tool != T_POINT) G->o[i].fl |= F_AUTO;
    return i;
}

static void figure_done(void)
{
    remember();
    int n = npick, p[16], n0 = G->n;
    if(tool == T_POLY && n >= 2 && pick[n - 1] == pick[0] && pick[0] >= 0) n--;
    if(tool >= T_TRI && tool <= T_SQ) { box_figure(); npick = 0; eval_all(); set_tool(T_NONE); return; }
    for(int k = 0; k < n; k++) p[k] = pick_point(k);
    switch(tool) {
    case T_SEG: add(GK_SEG, p[0], p[1], -1, 0, 0); break;
    case T_LINE: add(GK_LINE, p[0], p[1], -1, 0, 0); break;
    case T_RAY: add(GK_RAY, p[0], p[1], -1, 0, 0); break;
    case T_VEC: {               /* (V101GEOM3, cgemu) it has the name, its new points have none */
        int m = 0, was = G->n;
        for(int i = 0; i < G->n; i++) if(G->o[i].k == GK_VEC) m = imax(m, G->o[i].lab & 0xfff);
        for(int k = 0; k < 2; k++) if(p[k] >= n0 && G->o[p[k]].lab) { G->o[p[k]].lab = 0; G->nlab--; }
        add(GK_VEC, p[0], p[1], -1, 0, 0);
        if(G->n > was) G->o[was].lab = m + 1;
        break;
    }
    case T_CIRC: add(GK_CIRC, p[0], p[1], -1, 0, 0); break;
    case T_ARC: add(GK_ARC, p[0], p[1], p[2], 0, 0); break;
    case T_SEMI: add(GK_SEG, p[0], p[1], -1, 0, 0); add(GK_SEMI, p[0], p[1], -1, 0, 0); break;
    case T_POLY: { int16_t v[16]; for(int k = 0; k < n; k++) v[k] = p[k]; add_poly_sides(v, n); break; }
    case T_NGON: {
        /* the centre and a corner: the rest round it (A on the corner taken) */
        gob_t const *c = &G->o[p[0]], *a = &G->o[p[1]];
        int16_t v[12];
        v[0] = p[1];
        for(int k = 1; k < ngon_n; k++) {
            int f = add(GK_XF, p[0], -1, -1, 2 * M_PI * k / ngon_n, 0);
            if(f < 0) break;
            G->o[f].n = XF_ROT;
            v[k] = add(GK_XPT, p[1], f, -1, 0, 0);
            if(v[k] < 0) break;
        }
        (void)c; (void)a;
        add_poly_sides(v, ngon_n);
        break;
    }
    }
    npick = 0;
    eval_all();
}

static void tool_ok(void)
{
    if(!tool_points(tool)) return;
    int i = under(false);
    double wx = s2wx(mx), wy = s2wy(my);
    int p = -1;
    if(tool >= T_TRI && tool <= T_SQ) i = -1;
    if(i >= 0 && pt_kind(G->o[i].k)) p = i;
    else if(i >= 0 && tool != T_NGON) p = -1000 - i;
    if(tool == T_POINT) {
        if(p >= 0) return;
        remember();
        pick[0] = p; pkx[0] = wx; pky[0] = wy;
        pick_point(0);
        eval_all();
        return;
    }
    /* the same place twice: nothing (a polygon closes on its first point) */
    if(npick && p >= 0 && p == pick[npick - 1]) return;
    pick[npick] = p; pkx[npick] = wx; pky[npick] = wy;
    npick++;
    if(tool == T_POLY) {
        if((npick >= 3 && p >= 0 && p == pick[0]) || npick >= 16) figure_done();
        else if(npick >= 3 && pick[0] < 0 && hypot((s2wx(mx) - pkx[0]) * vs, (s2wy(my) - pky[0]) * vs) <= 6) { pick[npick - 1] = pick[0] = pick_point(0); figure_done(); }
        return;
    }
    if(npick >= tool_points(tool)) figure_done();
}

/* the figure so far, to the pointer */
/* the rubber band's lines: inverting, from the pixel after (x0, y0) (cgemu: over the first place's cross
   they leave white) */
static void xseg(int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0, dy = y1 - y0, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    for(int i = 1; i <= n; i++) {
        int x = x0 + (int)ceil((double)dx * i / n - .5), y = y0 + (int)ceil((double)dy * i / n - .5);
        px(x, y, getpx(x, y) == OS_BLACK ? OS_WHITE : OS_BLACK);
    }
}

static void rubber(void)
{
    if(!npick) return;
    int x[16], y[16];
    for(int k = 0; k < npick; k++) {
        double sx, sy;
        if(pick[k] >= 0) w2s(G->o[pick[k]].x, G->o[pick[k]].y, &sx, &sy);
        else w2s(pkx[k], pky[k], &sx, &sy);
        x[k] = ifl(sx + .5); y[k] = ifl(sy + .5);
        if(pick[k] < 0) cross(x[k], y[k]);
    }
    if(tool == T_ZBOX) return;
    if(tool >= T_TRI && tool <= T_SQ) {
        xseg(x[0], y[0], mx, y[0]); xseg(mx, y[0], mx, my);
        xseg(mx, my, x[0], my); if(my != y[0]) xseg(x[0], my, x[0], y[0] + (my > y[0] ? 1 : -1));
    }
    else if(tool == T_CIRC || tool == T_NGON) round_px(x[0], y[0], hypot(mx - x[0], my - y[0]), 0, 0, true, 0, OS_BLACK);
    else if(tool == T_ARC && npick == 2) {
        double r = hypot(x[1] - x[0], y[1] - y[0]), a0 = atan2(y[0] - y[1], x[1] - x[0]), a1 = atan2(y[0] - my, mx - x[0]);
        while(a1 <= a0) a1 += 2 * M_PI;
        round_px(x[0], y[0], r, a0, a1, false, 0, OS_BLACK);
    }
    else if(tool == T_ARC) seg_px(x[0], y[0], mx, my, OS_BLACK);
    else if(tool == T_SEMI) {
        double cx = (x[0] + mx) / 2.0, cy = (y[0] + my) / 2.0, a0 = atan2(cy - y[0], x[0] - cx);
        round_px(cx, cy, hypot(mx - x[0], my - y[0]) / 2, a0, a0 + M_PI, false, 0, OS_BLACK);
    }
    else {
        for(int k = 1; k < npick; k++) xseg(x[k - 1], y[k - 1], x[k], y[k]);
        xseg(x[npick - 1], y[npick - 1], mx, my);
    }
}

/* Draw Special 1-4: the figure in the box of the two places taken (cgemu: Triangle's B 0.7 of the way
   across, Isosceles' half way; a Square as tall as the box's short side, in its middle). A box with no
   width or height gives the screen-as-opened one: Triangle A(30,185) B(256,54) C(353,185) and so on. */
static void box_figure(void)
{
    static uint8_t const tk[4] = { 0, 0x05, 0x66, 0x55 };   /* tick marks per side, 2 bits each */
    double sx0, sy0, sx1, sy1;
    w2s(pkx[0], pky[0], &sx0, &sy0); w2s(pkx[1], pky[1], &sx1, &sy1);
    int x0 = ifl(fmin(sx0, sx1) + .5), x1 = ifl(fmax(sx0, sx1) + .5);
    int y0 = ifl(fmin(sy0, sy1) + .5), y1 = ifl(fmax(sy0, sy1) + .5);
    if(x0 == x1 || y0 == y1) { x0 = 30; x1 = 353; y0 = 54; y1 = 185; }
    int w = x1 - x0, h = y1 - y0, n = 4;
    double f[8];
    switch(tool) {
    case T_TRI: case T_ISO: {
        double bx = x0 + w * (tool == T_TRI ? 0.7 : 0.5);      /* (cgemu: AB 10.4523459, not on a pixel) */
        double t[6] = { x0, y1, bx, y0, x1, y1 };
        memcpy(f, t, sizeof t); n = 3;
        break;
    }
    case T_RECT: { double t[8] = { x0, y1, x0, y0, x1, y0, x1, y1 }; memcpy(f, t, sizeof t); break; }
    default: {
        int s = w < h ? w : h, l = x0 + (w - s) / 2, t0 = y0 + (h - s) / 2;
        double t[8] = { l, t0 + s, l, t0, l + s, t0, l + s, t0 + s };
        memcpy(f, t, sizeof t);
    }
    }
    int16_t v[4];
    for(int k = 0; k < n; k++) { v[k] = add(GK_PT, -1, -1, -1, s2wx(f[2 * k]), s2wy(f[2 * k + 1])); if(v[k] >= 0) G->o[v[k]].fl |= F_AUTO; }
    int i = add_poly_sides(v, n);
    if(i >= 0) G->o[i].c = tk[tool - T_TRI];
}

//--- Construct and Transformations: on the selection ------------------------------------------------

static bool is_line(int i) { return i >= 0 && ln_kind(G->o[i].k); }
static bool is_pt(int i) { return i >= 0 && pt_kind(G->o[i].k); }
static bool is_round(int i) { return i >= 0 && rd_kind(G->o[i].k); }

/* the selection fits the construction: make it (true) */
static bool construct(int t)
{
    int s[8], n = sel_ordered(s, 8);
    if(n > 8 || n == 0) return false;
    int a = -1, b = -1, made = -1;
    switch(t) {
    case T_PBIS: case T_MID:
        if(n == 1 && G->o[s[0]].k == GK_SEG) { a = G->o[s[0]].a; b = G->o[s[0]].b; }
        else if(n == 2 && is_pt(s[0]) && is_pt(s[1])) { a = s[0]; b = s[1]; }
        else return false;
        remember();
        made = add(t == T_MID ? GK_MID : GK_PBIS, a, b, -1, 0, 0);
        break;
    case T_PERP: case T_PAR:
        if(n != 2) return false;
        if(is_pt(s[0]) && is_line(s[1])) { a = s[0]; b = s[1]; }
        else if(is_line(s[0]) && is_pt(s[1])) { a = s[1]; b = s[0]; }
        else return false;
        remember();
        made = add(t == T_PERP ? GK_PERP : GK_PAR, a, b, -1, 0, 0);
        break;
    case T_INT: {
        if(n != 2 || pt_kind(G->o[s[0]].k) || pt_kind(G->o[s[1]].k) || G->o[s[0]].k == GK_POLY || G->o[s[1]].k == GK_POLY) return false;
        double xs[2], ys[2];
        int m = meet(&G->o[s[0]], &G->o[s[1]], xs, ys);
        if(!m) return false;
        remember();
        for(int k = 0; k < m; k++) made = add(GK_INT, s[0], s[1], k, 0, 0);
        break;
    }
    case T_ABIS:
        if(n == 3 && is_pt(s[0]) && is_pt(s[1]) && is_pt(s[2])) { remember(); made = add(GK_ABIS, s[0], s[1], s[2], 0, 0); break; }
        if(n == 2 && G->o[s[0]].k == GK_SEG && G->o[s[1]].k == GK_SEG) {
            gob_t const *p = &G->o[s[0]], *q = &G->o[s[1]];
            int v = p->a == q->a || p->a == q->b ? p->a : p->b == q->a || p->b == q->b ? p->b : -1;
            if(v < 0) return false;
            remember();
            made = add(GK_ABIS, p->a == v ? p->b : p->a, v, q->a == v ? q->b : q->a, 0, 0);
            break;
        }
        return false;
    case T_TAN:
        if(n != 2) return false;
        if(is_round(s[1]) && is_pt(s[0])) { a = s[1]; b = s[0]; }
        else if(is_round(s[0]) && is_pt(s[1])) { a = s[0]; b = s[1]; }
        else return false;
        if(G->o[b].k != GK_ON || G->o[b].a != a) return false;
        remember();
        made = add(GK_TAN, a, b, -1, 0, 0);
        break;
    default:
        return false;
    }
    if(made < 0) return false;
    eval_all();
    return true;
}

static int xmap(int i, int f)
{
    if(K->xmemo[i] >= 0) return K->xmemo[i];
    gob_t o = G->o[i];
    int r;
    if(pt_kind(o.k)) {
        r = add(GK_XPT, i, f, -1, 0, 0);
        if(r >= 0 && o.lab) { if(pt_kind(G->o[r].k)) G->nlab--; G->o[r].lab = o.lab + 0x1000; }     /* (cgemu) B -> B' */
    }
    else if(o.k == GK_POLY) {
        int16_t v[16];
        for(int k = 0; k < o.n && k < 16; k++) v[k] = xmap(G->v[o.a + k], f);
        r = add_poly(v, o.n);
    }
    else {
        int a = o.a >= 0 ? xmap(o.a, f) : -1, b = o.b >= 0 ? xmap(o.b, f) : -1;
        int c = (o.k == GK_ARC || o.k == GK_ABIS) && o.c >= 0 ? xmap(o.c, f) : o.c;
        r = add(o.k, a, b, c, o.t, o.u);
    }
    if(r < 0) return i;
    K->xmemo[i] = r;
    return r;
}

/* the selection's figures moved by a transformation using object use (a line, a vector, a centre; -1:
   Translation by (v1, v2)). False: nothing to move. */
static bool transform(int t, int use, double v1, double v2)
{
    int *s = K->s;
    int n = sel_ordered(s, GMAX);
    if(n == 0 || (n == 1 && s[0] == use)) return false;
    static uint8_t const xk[6] = { XF_REFL, XF_TRS, XF_TRV, XF_ROT, XF_DIL, XF_PREF };
    int f = add(GK_XF, use, -1, -1, v1, v2);
    if(f < 0) return false;
    G->o[f].n = xk[t - T_REFL];
    G->o[f].lab = 0;
    for(int k = 0; k < G->n; k++) K->xmemo[k] = -1;
    for(int k = 0; k < n; k++) if(s[k] != use && !txt_kind(G->o[s[k]].k) && G->o[s[k]].k != GK_ANG) { int r = xmap(s[k], f); if(r != s[k]) G->o[r].fl |= F_GREEN; }
    for(int k = 0; k < n; k++) {        /* (cgemu) an endless line's copy: its two points are not shown (unless they were chosen too) */
        gob_t const *o = &G->o[s[k]];
        if(o->k != GK_LINE || K->xmemo[s[k]] < 0) continue;
        int p[2] = { o->a, o->b };
        for(int j = 0; j < 2; j++) if(K->xmemo[p[j]] > f && !(G->o[p[j]].fl & F_SEL)) G->o[K->xmemo[p[j]]].fl |= F_HIDE;
    }
    eval_all();
    return true;
}

//--- Popups --------------------------------------------------------------------------------------

static void (*scr)(void);       /* V101GEOM2: the screen under a popup when it is not the drawing (Edit Animations, the table) */
static void behind(void) { in_popup = true; if(scr) scr(); else draw_screen(); in_popup = false; }

static int art_icon0 = -1;      /* the submenu's first item's picture (-1: none) */
static int art_nicons, art_from;
static void art_tab(int i, int y, bool sel)
{
    (void)y;
    if(sel && art_icon0 >= 0 && i >= art_from && i < art_nicons) tool_tab(art_icon0 + i);
}

static int box_s = -1;          /* + : the item of the next list, picked already (geom_box.inc) */
/* a Tools list (the rule under the title; chevron rows by mask; pictures from icon0) */
static int menu_at(char const *title, char const *const *items, int n, unsigned chev, int icon0, int nicons, int sel)
{
    if(box_s >= 0) { int s = box_s; box_s = -1; return s < 15 ? s : 0; }     /* (picked in the + 's TOOLS) */
    popitem_t it[12];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ items[i], NULL, (chev >> i) & 1 ? POP_CHEVRON : 0 };
    bool whole = popup_whole_frame, aw = popup_art_whole;
    void (*art)(int, int, bool) = popup_art;
    popup_whole_frame = true;
    art_icon0 = icon0; art_nicons = nicons;
    if(icon0 >= 0) { popup_art = art_tab; popup_art_whole = true; }
    int top = 0;
    int r = popup_list_top(title, it, n, sel, &top, behind);
    popup_whole_frame = whole; popup_art = art; popup_art_whole = aw;
    if(r < 0 && popup_exit_key == K_HOME) go_home = true;
    return r;
}
static int menu(char const *title, char const *const *items, int n, unsigned chev, int icon0, int nicons)
{
    return menu_at(title, items, n, chev, icon0, nicons, 0);
}

static void say(char const *s) { strncpy(msg, s, sizeof msg - 1); }

static void settings(void)
{
    int n;
    uint8_t const *items = settings_items(SA_GEOM, &n);
    no_word = true;
    settings_run(items, n, behind);
    no_word = false;
}

/* Key Help (measured: the OS's list, five lines in view, "1 OK" under them) */
/* (Casio's codes, as the OS: the variable x 0x90, theta E6 47, times A9; cgemu glyph match) */
static char const *const help_keys[] = { "[0]", "[ALPHA]", "[\x90,\xE6\x47,T,Y]", "[AC]", "[VARIABLE]", "[\xA9]", "[1]-[9]", "[.]", "[+]", "[-]", "[FORMAT]" };
static char const *const help_does[] = { "Key Help", "Select Figure", "Grasp", "Deselect All", "Measurement Box", "Undo/Redo",
    "Move Cursor", "Scroll", "Zoom In", "Zoom Out", "Zoom to Fit" };
#define HELP_N 11
static void key_help(void)
{
    int top = 0;
    bool first = true;
    no_word = true;                 /* (cgemu: no "Deg" under Key Help) */
    key_wait_release();
    while(1) {
        popup_under(behind, &first);
        popup_frame(35, 169);
        int tw = os_text_width(OSF_MENU, "Key Help");
        os_text(OS_X + 191 - tw / 2, OS_Y + 45, OSF_MENU, OS_BLACK, "Key Help");
        for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + 68) + OS_X + x] = OS_BLACK;
        for(int r = 0; r < 5; r++) {
            int i = top + r, y = OS_Y + 74 + 18 * r;
            os_text(OS_X + 43, y, OSF_MENU, OS_BLACK, help_keys[i]);
            os_text(OS_X + 161, y, OSF_MENU, OS_BLACK, ":");
            os_text(OS_X + 172, y, OSF_MENU, OS_BLACK, help_does[i]);
        }
        /* the scroll bar */
        int t0 = 74, h = 89, y0 = t0 + h * top / HELP_N, y1 = t0 + h * (top + 5) / HELP_N - 1;
        for(int y = y0; y <= y1; y++)
            for(int x = 350; x <= 352; x++)
                if(x == 351 || (y != y0 && y != y1)) gint_vram[DWIDTH * (OS_Y + y) + OS_X + x] = OS_BLACK;
        /* the OK bar: as a list's lit row, but ending at 346 */
        for(int r = 169; r <= 194; r++)
            for(int x = r == 169 || r == 194 ? 32 : 31; x <= (r == 169 || r == 194 ? 345 : 346); x++)
                gint_vram[DWIDTH * (OS_Y + r) + OS_X + x] = OS_BLACK;
        popup_badge(40, 171, 0, true);
        os_text(OS_X + 67 + popup_num_dx(), OS_Y + 173, OSF_MENU, OS_WHITE, "OK");
        dupdate();
        int k = key_wait();
        if(k == K_UP && top > 0) top--;
        else if(k == K_DOWN && top < HELP_N - 5) top++;
        else if(k == K_OK || k == K_EXE || k == K_1 || k == K_BACK || k == K_AC) break;
        else if(k == K_HOME) { go_home = true; break; }
    }
    no_word = false;
    key_wait_release();
}

/* the OS's one-value dialog (measured, cgemu: Number of Sides, Rotation, Dilation, Function): the title,
   a dotted rule at 108, the label, the value over a 2 px underline at 168 (short: Number of Sides', on
   296-326, the value right-aligned). False: BACK. */
static int ask_key = -1;        /* V101GEOM2: a key already typed (a digit on Edit Animations' Times) */
static char const *ask_err;     /* ... and the error out of range ("Out of Domain"; else Range ERROR) */
/* (cgemu) "Times(0=inf)": the dialog's title draws its infinity 18 px wide, bolder than the menu font's (7F 53) */
static uint32_t const inf_big[8] = { 0x3c1e0000, 0x7f7f0000, 0xe7f38000, 0xc1c18000, 0xc1c18000, 0xe7f38000, 0x7f7f0000, 0x3c1e0000 };
static void ask_title(char const *title, int mv)
{
    char t[40];
    strncpy(t, title, sizeof t - 1); t[sizeof t - 1] = 0;
    char *b = strchr(t, 1);
    if(b) *b = 0;
    int x = os_text(OS_X + 48, OS_Y + 67 + mv, OSF_MENU, OS_BLACK, t);
    if(!b) return;
    for(int j = 0; j < 8; j++) for(int i = 0; i < 18; i++) if((inf_big[j] >> (31 - i)) & 1) gint_vram[DWIDTH * (OS_Y + 71 + mv + j) + x + 1 + i] = OS_BLACK;
    os_text(x + 19, OS_Y + 67 + mv, OSF_MENU, OS_BLACK, b + 1);
}
static char const *ask_t, *ask_l;     /* the dialog an error shows over (ask_value) */
static expr_t *ask_e;
static bool ask_s;
extern bool keypad_flat;        /* calc.c: x² and ^ as characters */
static bool ask_3;              /* (cgemu) a whole number up to 3 digits ([2~100]): the line 18 px longer */
static void b_entry(char const *title, char const *label, expr_t const *e, cursor_t const *c);      /* geom_box.inc: with the + on */
static void ask_draw(cursor_t *c)
{
    if(os_extras) { b_entry(ask_t, ask_l, ask_e, c); return; }
    int w, up, dn, x0 = ask_s ? ask_3 ? 270 : 288 : 54, lim = ask_3 ? 3 : 2;
    m2_measure(ask_e, &w, &up, &dn);
    /* V110AUDITGRAPH: a fraction or a root is taller than the line: the box grows down to hold it (it was
       drawn over "f(x)=" and through the line). The OS's line is flat and never needs it */
    int hi = up > 8 ? up - 6 : 0, lo = dn > 28 ? dn - 22 : 0;
    if(ask_s || !ask_e->n) hi = lo = 0;
    int mv = hi + lo > 24 ? 24 - hi - lo : 0;       /* ... then up, */
    if(mv < -24) { mv = -24; if(lo > 48) lo = 48; hi = 48 - lo; }       /* and that is the screen's height */
    popup_frame(53 + mv, 132 + hi + lo);
    ask_title(ask_t, mv);
    for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + 108 + mv) + OS_X + x] = OS_BLACK;
    os_text(OS_X + 48, OS_Y + 115 + mv, OSF_MENU, OS_BLACK, ask_l);
    bool nb = m2_no_box;
    m2_no_box = true;           /* (cgemu) an empty value shows only the cursor */
    /* (cgemu, V101GEOM2) right-aligned with a cell for the cursor after it: "5" inked 291-303, the cursor 306-308;
       empty, no cursor at all; the cursor shows about 260 ms after a key there, here at once */
    bool full = ask_s && ask_e->n >= lim;       /* (V110AUDITGRAPH, cgemu: a full line has no cursor cell either) */
    int cw = !w ? 0 : c && !full ? 20 : 2;       /* (cgemu) under an error (no cursor) the cursor's cell goes: "55" ends at 322 */
    m2_draw(ask_e, at_mid_x(ask_s ? 326 - (w + cw < 30 ? 30 : w + cw) : 54), at_mid_y(144) + hi + mv, ask_s && (!ask_e->n || full) ? NULL : c);
    m2_no_box = nb;
    for(int x = x0; x <= 326; x++) for(int y = 168 + mv + hi + lo; y <= 169 + mv + hi + lo; y++) gint_vram[DWIDTH * (OS_Y + y) + OS_X + x] = OS_BLACK;
}
static void ask_behind(void) { if(!os_extras) { behind(); popup_dim(); } ask_draw(NULL); }
static bool ask(char const *title, char const *label, expr_t *e, bool shrt)
{
    cursor_t c = { e, shrt ? 0 : e->n };       /* (V110AUDITGRAPH, measured: after an error the cursor is before the value) */
    bool first = true;
    key_wait_release();
    ask_t = title; ask_l = label; ask_e = e; ask_s = shrt;
    if(ask_key >= 0) { keypad_type(&c, ask_key); ask_key = -1; }
    while(1) {
        if(!os_extras) popup_under(behind, &first);
        ask_draw(&c);
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) { key_wait_release(); return true; }
        if(k == K_BACK || k == K_HOME) { if(k == K_HOME) go_home = true; key_wait_release(); return false; }
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(shrt && ((k >= K_1 && k <= K_9 && k != K_PLUS && k != K_MINUS) || k == K_0) && e->n >= (ask_3 ? 3 : 2)) continue;     /* (measured: the line is full) */
        keypad_type(&c, k);
    }
}

/* a number from ask(); out of [lo, hi] (or not whole): the OS's error, asked again */
static bool ask_value(char const *title, char const *range, double *v, double lo, double hi, bool whole)
{
    expr_t *e = m2_new(NULL, 0, false);
    bool ok = false;
    ask_3 = whole && hi >= 100;
    mdeg = true;                /* (V101GEOM3, cgemu) the angle unit while it asks */
    while(e && ask(title, range, e, whole)) {
        char a[64];
        double x;
        m2_to_ascii(e, a, sizeof a);
        if(!a[0]) continue;
        if(ev_value(a, &x) && fabs(x) >= lo && fabs(x) <= hi && (!whole || x == floor(x))) { *v = x; ok = true; break; }
        popup_message(ev_value(a, &x) ? ask_err ? ask_err : "Range ERROR" : "Syntax ERROR", NULL, ask_behind);
    }
    mdeg = false;
    m2_free(e);
    return ok;
}

static void zoom(double f, double cx, double cy)
{
    double wx = s2wx(cx), wy = s2wy(cy);
    vs *= f;
    if(vs < 1e-6) vs = 1e-6;
    if(vs > 1e7) vs = 1e7;
    vcx = wx - (cx - OX) / vs; vcy = wy + (cy - OY) / vs;
}

/* View > Zoom to Fit, FORMAT: everything in view */
static void zoom_fit(void)
{
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        if((o->fl & (F_HIDE | F_BAD)) || o->k == GK_XF) continue;
        double r = rd_kind(o->k) ? o->r : 0;
        if(pt_kind(o->k) || rd_kind(o->k)) {
            x0 = fmin(x0, o->x - r); x1 = fmax(x1, o->x + r); y0 = fmin(y0, o->y - r); y1 = fmax(y1, o->y + r);
        }
    }
    if(x0 > x1) return;
    /* (V101GEOM3, cgemu) 1.3 times the figure fills the screen; a single point goes to the middle */
    double w = x1 - x0, h = y1 - y0;
    if(w < 1e-9 && h < 1e-9) { vcx = x0; vcy = y0; return; }
    vs = fmin(w > 1e-9 ? (FR_W - 1) / (1.3 * w) : 1e7, h > 1e-9 ? (BOT - TOP - 2) / (1.3 * h) : 1e7);
    vcx = (x0 + x1) / 2 - (MIDX - OX) / vs; vcy = (y0 + y1) / 2 + (MIDY - OY) / vs;
}

static void trace_clear(void);
static void clear_all(void) { remember(); G->n = G->nv = G->nlab = 0; tool = npick = 0; memset(&G->A, 0, sizeof G->A); trace_clear(); }

static void delete_sel(void)
{
    int s[1];
    if(!sel_list(s, 1)) return;
    remember();
    for(int i = 0; i < G->n; i++) if(G->o[i].fl & F_SEL) G->o[i].fl |= F_DEAD;
    sweep();
    eval_all();
}

static void undo(void)
{
    if(!undo_there || !U) return;
    gfig_t *t = malloc(sizeof *t);
    if(!t) return;
    memcpy(t, G, sizeof *G); memcpy(G, U, sizeof *G); memcpy(U, t, sizeof *G);
    free(t);
    tool = npick = 0;
    eval_all();
}

static void set_tool(int t)
{
    tool = t; npick = 0;
}


static void need(char const *a, char const *b) { err_up = true; popup_message(a, b, behind); err_up = false; }
/* Construct > Attached Angle: RIGHT, UP the next of its four places, LEFT, DOWN the one before, OK there (cgemu) */
static bool att_start(int a, int b)
{
    double xs[2], ys[2];
    if(!meet(&G->o[a], &G->o[b], xs, ys)) return false;
    memset(&att, 0, sizeof att);
    att.k = GK_ANG; att.a = a; att.b = b; att.c = -1;
    att.x = xs[0]; att.y = ys[0];
    set_tool(T_ATT);
    return true;
}
static bool ask_ok(char const *q)
{
    static char const *const it[2] = { "OK", "Cancel" };
    int ty = popup_ask_title_y;
    popup_ask_title_y = 49;     /* (cgemu: as Graph&Table's) */
    popup_bar_end = 346;
    bool ok = popup_ask(q, it, 2, behind) == 0;
    popup_bar_end = 0;
    popup_ask_title_y = ty;
    return ok;
}

/* a free string for a text or a function (-1: all in use) */
static int new_str(void)
{
    for(int j = 0; j < SMAX; j++) {
        bool used = false;
        for(int i = 0; i < G->n; i++) if((str_kind(G->o[i].k) && G->o[i].c == j) || G->o[i].ls == j + 1) used = true;
        if(!used) return j;
    }
    return -1;
}

/* Option > Text (cgemu: "Text:" with the alpha lock on, 31 characters): at the pointer */
/* (V200LANG: the OS's Geometry puts this together of two texts; E-CON5's one text, the same in English, is abridged) */
static char const *symbol_foot(void)
{
    static char t[64];
    snprintf(t, sizeof t, LANG_RAW("[CATALOG]: %s"), TR(LANG_ID(2915, "Input Symbol")));
    return lang_cur ? t : "[CATALOG]: Input Symbol";
}
static void add_text(void)
{
    char t[32] = "";
    popup_filename_title = NULL;
    popup_filename_foot = symbol_foot();
    bool ok = popup_filename("Text:", t, 31, behind);
    popup_filename_foot = NULL;
    if(!ok || !t[0]) return;
    int j = new_str();
    if(j < 0) { need("Memory ERROR", NULL); return; }
    remember();
    strcpy(G->s[j], t);
    add(GK_TEXT, -1, -1, j, s2wx(mx), s2wy(my));
}

/* V101GEOM3: a name or a text typed again over the old one (cgemu: the box on a name, OK) */
static void edit_label(gob_t *o)
{
    char t[36] = "";
    if(o->k == GK_TEXT) strcpy(t, G->s[o->c]);
    else if(o->k == GK_MEAS || o->k == GK_EXPR) meas_label(o, t);
    else label_text(o, t);
    popup_filename_title = NULL;
    popup_filename_foot = symbol_foot();
    popup_filename_empty = o->k != GK_TEXT;
    bool ok = popup_filename(o->k == GK_TEXT ? "Text:" : "Label:", t, o->k == GK_TEXT ? 31 : 14, behind);
    popup_filename_foot = NULL;
    popup_filename_empty = false;
    if(!ok) return;
    remember();
    if(o->k == GK_TEXT) { strcpy(G->s[o->c], t); return; }
    int j = o->ls ? o->ls - 1 : new_str();
    if(j < 0) { need("Memory ERROR", NULL); return; }
    strcpy(G->s[j], t);
    o->ls = j + 1;
}

/* Option > Number Format (cgemu): the pasted measurements, expressions and attached angles selected; without one
   nothing opens */
static void number_format(void)
{
    static char const *const nm[12] = { "Norm1: 1.23\xa9" "10\xe5\xcc\xe5\xc3", "Norm2: 0.00123", "Fix0: 0.", "Fix1: 0.1", "Fix2: 0.12",
        "Fix3: 0.123", "Fix4: 0.1234", "Fix5: 0.12345", "Fix6: 0.123456", "Fix7: 0.1234567", "Fix8: 0.12345678", "Fix9: 0.123456789" };
    int f = -1;
    for(int i = 0; i < G->n && f < 0; i++) if((G->o[i].fl & F_SEL) && meas_kind(G->o[i].k)) f = G->o[i].nf ? G->o[i].nf - 1 : 4;
    if(f < 0) { tools_q = 2; return; }
    popitem_t it[12];
    for(int i = 0; i < 12; i++) it[i] = (popitem_t){ nm[i], NULL, POP_CHECK_ANY | (i == f ? POP_CHECK : 0) };
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    popup_bar_end = 346;
    int r = popup_list("Number Format", it, 12, 0, behind);
    popup_bar_end = 0;
    popup_whole_frame = whole;
    tools_q = 2;
    if(r < 0) { if(popup_exit_key == K_HOME) go_home = true; return; }
    remember();
    for(int i = 0; i < G->n; i++) if((G->o[i].fl & F_SEL) && meas_kind(G->o[i].k)) G->o[i].nf = r + 1;
}

/* Draw Special > Function f(x) (always in radians: "Angle unit is Rad." while it is asked) */
static void add_func(void)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    say("Angle unit is Rad.");
    keypad_flat = true;         /* V110AUDITGRAPH (cgemu): the OS's line is flat: x², x^3 */
    while(ask("Function", "f(\x90)=", e, false)) {
        char a[300];
        m2_to_ascii(e, a, sizeof a);
        /* V110AUDITGRAPH (cgemu): Syntax ERROR over the box, and back to what was typed */
        double v;
        ev_value_err = 0;
        bool bad = !a[0] || (!ev_value(a, &v) && ev_value_err == EV_SYNTAX);
        int j = bad || strlen(a) >= GSTR ? -1 : new_str();
        if(j < 0) {
            msg[0] = 0;
            popup_message(bad ? "Syntax ERROR" : "Memory ERROR", NULL, ask_behind);
            say("Angle unit is Rad.");
            continue;
        }
        remember();
        strcpy(G->s[j], a);
        add(GK_FUNC, -1, -1, j, 0, 0);
        break;
    }
    keypad_flat = false;
    msg[0] = 0;
    m2_free(e);
}

/* f(x) at x, in radians (Geometry's own; x and the angle unit are put back) */
static double fval(gob_t const *o, double x, bool *ok)
{
    value_t keep = ev_vars[26];
    int ang = ev_angle;
    ev_vars[26].d = x; ev_vars[26].exact = false; ev_vars[26].n = 0; ev_vars[26].im = 0;
    ev_angle = ANGLE_RAD;
    double r;
    *ok = ev_value(G->s[o->c], &r) && !isnan(r) && fabs(r) < 1e9;
    ev_vars[26] = keep;
    ev_angle = ang;
    return r;
}

/* Properties: to the front, to the back, All Text (to the front) */
static void layer(int s)
{
    remember();
    for(int i = 0; i < G->n; i++)
        if(s == 2 ? G->o[i].k == GK_TEXT : (G->o[i].fl & F_SEL) != 0) G->o[i].z = s == 1 ? -1 : 1;
}

/* Transformations > Translation (Enter Vector): the OS's form (cgemu): "Translation" in blue, the
   vector's two values in brackets, Execute; the value being typed at the bottom right */
/* the OS's button, w by 23, its top left at (x, y) */
static void pill(int x, int y, int w, bool sel, char const *t)
{
    static uint8_t const in[12] = { 8, 6, 4, 3, 2, 2, 1, 1, 0, 0, 0, 0 };
    if(lang_cur) { int more = os_text_width(OSF_MENU, t) + 20 - w; x -= more; w += more; }      /* V200LANG: (conic_pill) */
    for(int r = 0; r < 23; r++) {
        int q = r < 12 ? r : 22 - r, a = in[q], e = q == 0 ? w : q < 5 ? 2 : 1;
        for(int i = a; i < w - a; i++) px(x + i, y + r, sel || i < a + e || i >= w - a - e ? OS_BLACK : OS_WHITE);
    }
    os_text(OS_X + x + w / 2 - os_text_width(OSF_MENU, t) / 2, OS_Y + y + 4, OSF_MENU, sel ? OS_WHITE : OS_BLACK, t);
}
static bool trans_form(double *vx, double *vy)
{
    if(os_extras) return ask_value("Slide by", "Right (a minus: left)", vx, 0, 1e99, false) && ask_value("Slide by", "Up (a minus: down)", vy, 0, 1e99, false);
    double v[2] = { 0, 0 };
    int row = 0;
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return false;
    cursor_t c = { e, 0 };
    bool typing = false, done = false;
    key_wait_release();
    while(1) {
        os_clear();
        os_status(&img_ps_status);
        os_text(OS_X, OS_Y + 24, OSF_MATH, BLUE, "Translation");
        for(int j = 0; j < 2; j++) {
            int y = 60 + 24 * j;
            char t[24];
            num(v[j], t);
            if(row == j) bar(36, y, 107, y + 20, OS_BLACK);
            os_text(OS_X + 108 - os_text_width(OSF_MENU, t), OS_Y + y + 3, OSF_MENU, row == j ? OS_WHITE : OS_BLACK, t);
        }
        for(int y = 63; y <= 99; y++) { px(18, y, OS_BLACK); px(120, y, OS_BLACK); }
        for(int x = 18; x <= 24; x++) { px(x, 63, OS_BLACK); px(x, 99, OS_BLACK); px(x + 96, 63, OS_BLACK); px(x + 96, 99, OS_BLACK); }
        pill(288, 132, 89, row == 2, "Execute");
        if(row < 2) {
            if(typing) { int w, up, dn; m2_measure(e, &w, &up, &dn); (void)w; m2_draw(e, at_mid_x(0), at_mid_y(168), &c); }
            else { char t[24]; num(v[row], t); os_text(OS_X + 378 - os_text_width(OSF_MATH, t), OS_Y + 168, OSF_MATH, OS_BLACK, t); }
        }
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; break; }
        if(k == K_BACK && !typing) break;
        if((k == K_EXE || k == K_OK) && row == 2) { *vx = v[0]; *vy = v[1]; done = true; break; }
        if(k == K_EXE || k == K_OK || ((k == K_UP || k == K_DOWN) && typing)) {
            if(typing) {
                char a[64];
                double x;
                m2_to_ascii(e, a, sizeof a);
                if(a[0] && !ev_value(a, &x)) { popup_message("Syntax ERROR", NULL, NULL); continue; }
                if(a[0]) v[row] = x;
                typing = false;
            }
            if(k == K_UP && row > 0) row--;
            else if(k != K_UP && row < 2) row++;
            continue;
        }
        if(k == K_BACK) { typing = false; continue; }
        if(k == K_UP) { if(row > 0) row--; continue; }
        if(k == K_DOWN) { if(row < 2) row++; continue; }
        if(row < 2 && k != K_LEFT && k != K_RIGHT) {
            if(!typing) { m2_clear(e); c.e = e; c.pos = 0; typing = true; }
            if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; }
            else keypad_type(&c, k);
        }
    }
    m2_free(e);
    key_wait_release();
    return done;
}


//--- View > View Window (cgemu, OS 02.20) -----------------------------------------------------------

/* the Confirm button, row 5 (cgemu: 89 x 23 at 259, 169; lit black) */
static void vw_art(int i, int y, bool sel) { if(i == 4) pill(259, y - 3, 88, sel, "Confirm"); }

static popitem_t vw_it[5];
static int vw_sel;
static void vw_behind(void)
{
    popup_art = vw_art;
    popup_bar_short = popup_whole_frame = true; popup_bar_end = 346;
    popup_draw("View Window", vw_it, 5, vw_sel, draw_screen);
    popup_art = NULL;
    popup_bar_short = popup_whole_frame = false; popup_bar_end = 0;
}

/* a row's value typed (as Graph&Table's View Window: the old value to edit, or the key typed) */
static bool vw_edit(char const *label, double *v)
{
    int first = popup_typed;
    expr_t *e = m2_new(NULL, 0, false);
    if(first < 0) {
        cursor_t c = { e, 0 };
        char old[24];
        ev_num_text(*v, 13, (char)0x87, old, sizeof old);
        m2_insert_string(&c, old);
        first = -2;
    }
    bool ok;
    if(os_extras) ask_key = first;
    while((ok = os_extras ? ask("View Window", label, e, false) : popup_input(label, e, vw_behind, first))) {
        char ascii[128];
        double val;
        m2_to_ascii(e, ascii, sizeof ascii);
        if(ev_value(ascii, &val)) { *v = val; break; }
        popup_message("Syntax ERROR", NULL, os_extras ? ask_behind : vw_behind);
        first = -1;
    }
    m2_free(e);
    return ok;
}

static void view_window(void)
{
    static char v[3][24];
    double w[3] = { s2wx(0), s2wx(FR_W - 1), s2wy((TOP + FR_H) / 2.0) };
    static char const *const names[3] = { "\x90 Minimum", "\x90 Maximum", "\xE6\xF0 Middle" };
    vw_sel = 0;
    no_word = true;
    while(1) {
        for(int q = 0; q < 3; q++) gt_value_text(w[q], v[q], 24);
        vw_it[0] = (popitem_t){ "Pre-set Windows", NULL, POP_CHEVRON };
        for(int q = 0; q < 3; q++) vw_it[q + 1] = (popitem_t){ names[q], v[q], POP_VALUE };
        vw_it[4] = (popitem_t){ "", NULL, POP_PILL };
        popup_art = vw_art;
        popup_bar_short = popup_whole_frame = true; popup_bar_end = 346;
        int s = popup_list("View Window", vw_it, 5, vw_sel, draw_screen);
        popup_art = NULL;
        popup_bar_short = popup_whole_frame = false; popup_bar_end = 0;
        if(s < 0) break;
        vw_sel = s;
        if(s == 0) {
            static popitem_t const pre[1] = { { "Initialize", NULL, 0 } };
            popup_bar_short = popup_whole_frame = true; popup_bar_end = 346;
            int p = popup_list("View Window > Pre-set Windows", pre, 1, 0, draw_screen);
            popup_bar_short = popup_whole_frame = false; popup_bar_end = 0;
            if(p == 0) {
                /* the start's window: (0, 0) at (191, 120), 25 pixels a unit */
                w[0] = -OX / 25.0; w[1] = (FR_W - 1 - OX) / 25.0; w[2] = -((TOP + FR_H) / 2.0 - OY) / 25.0;
            }
            continue;
        }
        if(s == 4) {
            if(!(w[1] > w[0])) { popup_message("Range ERROR", NULL, vw_behind); continue; }
            vs = (FR_W - 1) / (w[1] - w[0]);
            vcx = w[0] + OX / vs;
            vcy = w[2] + ((TOP + FR_H) / 2.0 - OY) / vs;
            break;
        }
        char label[32];
        snprintf(label, sizeof label, "%s:", names[s - 1]);
        if(vw_edit(label, &w[s - 1]) && vw_sel < 4) vw_sel++;
    }
    no_word = false;
}

static char key_char(int k);
//--- Animation (V101GEOM2) ---------------------------------------------------------------------------
/* Measured in cgemu --os (OS 02.20, 21 Dec 2026):
   - Add Animation: a point and the curve it is on (a segment, line, ray, circle, arc, semicircle), both
     selected; anything else: "First select the applicable figure.". Replace Animation: the others go first.
   - Go: the selection goes, no pointer, no word in the status bar; the point steps from t0 to t1 in Steps
     places (t = k / (Steps - 1)), the first at once, the next about 250 ms after the key, then one every
     500 ms; 500 ms after the last the drawing is as it was. Go (repeat) starts again at t0, Times times
     (0: until AC or BACK). AC or BACK stops it. A circle's t is a turn from its rightmost point
     anticlockwise; an arc's and a semicircle's from their first end.
   - Trace: the selected points (all of them, the old ones dropped). OS 02.20 in cgemu marks nothing while
     Go runs (every frame only black and white); the manual's parabola is drawn as CG100+'s extra (not
     vanilla): each trace point's places stay marked until the next Go.
   - Edit Animations: the maths font, "Edit Animations" in blue, rows " Times   :10", " Steps   :20",
     " Animations", "  C", "    t0   :0", "    t1   :1", " Traces", "  D"; seven in view. The lit row is
     black with a picture on its right: > (Times, Steps: a dialog, "Times(0=inf)" [0~20], "Steps"
     [2~100], else "Out of Domain"), a pencil (t0, t1: typed in place, -10 to 10), ... (Animations, a
     point, Traces: TOOLS > Delete). A change clears the table.
   - Add Table (TOOLS, or the box's right "^" > Add Table): the selection's measurement (the box's
     kind) as columns, worked out at each step: a point X and Y. The table: headers in boxes 109 px
     wide every 114 px (the lit one black), bars between, seven rows of values cut to 6 characters in
     12 px cells; LEFT/RIGHT the lit column, UP/DOWN the rows; TOOLS: Store (List, Spreadsheet), Delete
     (Delete, Delete All). */

static int an_times(void) { return G->A.times ? G->A.times - 1 : 10; }
static int an_steps(void) { return G->A.steps ? G->A.steps : 20; }

/* animation a's point at f (0 .. 1 of its run) */
static void an_place(ganim_t const *a, double f)
{
    gob_t *p = &G->o[a->p];
    gob_t const *c = &G->o[a->c];
    double t = a->t0 + (a->t1 - a->t0) * f;
    p->t = c->k == GK_CIRC ? 2 * M_PI * t : (c->k == GK_ARC || c->k == GK_SEMI) ? c->x2 + t * (c->y2 - c->x2) :
           c->k == GK_POLY ? t * c->n : t;
}
/* every animation at step k of n */
static void an_step(int k, int n)
{
    double f = n > 1 ? (double)k / (n - 1) : 0;
    for(int i = 0; i < G->A.na; i++) { an_place(&G->A.a[i], f); eval_all(); }
}
static double an_keep[AMAX];
static void an_save(void) { for(int i = 0; i < G->A.na; i++) an_keep[i] = G->o[G->A.a[i].p].t; }
static void an_restore(void) { for(int i = 0; i < G->A.na; i++) G->o[G->A.a[i].p].t = an_keep[i]; eval_all(); }

/* the traces' marks (CG100+'s extra), world places on the heap */
static float *trxy;
static int ntrxy, trcap;
static void trace_clear(void) { free(trxy); trxy = NULL; ntrxy = trcap = 0; }
static void trace_mark(void)
{
    for(int i = 0; i < G->A.ntr; i++) {
        gob_t const *o = &G->o[G->A.tr[i]];
        if(o->fl & F_BAD) continue;
        if(ntrxy >= trcap) {
            float *n = realloc(trxy, (trcap + 256) * 2 * sizeof *n);
            if(!n) return;
            trxy = n; trcap += 256;
        }
        trxy[2 * ntrxy] = o->x; trxy[2 * ntrxy + 1] = o->y; ntrxy++;
    }
}
static void trace_draw(void)
{
    for(int i = 0; i < ntrxy; i++) {
        int x, y;
        spt_xy(trxy[2 * i], trxy[2 * i + 1], &x, &y);
        dot(x, y, BLUE);
    }
}

/* a point on a curve and that curve, selected: the animation's pair (false: not such a pair) */
static bool an_pair(int *p, int *c)
{
    int s[3];
    if(sel_list(s, 3) != 2) return false;
    for(int k = 0; k < 2; k++) {
        gob_t const *o = &G->o[s[k]];
        int other = s[1 - k];
        gob_t const *q = &G->o[other];
        if(o->k == GK_ON && o->a == other && (ln_kind(q->k) || rd_kind(q->k) || q->k == GK_POLY)) { *p = s[k]; *c = other; return true; }
    }
    return false;
}

static void an_add(bool replace)
{
    int p, c;
    if(!an_pair(&p, &c)) { need("First select", "the applicable figure."); return; }
    remember();
    ganims_t *A = &G->A;
    if(replace) A->na = 0;
    int i = 0;
    while(i < A->na && A->a[i].p != p) i++;
    if(i >= AMAX) return;
    A->a[i] = (ganim_t){ p, c, 0, 1 };
    if(i == A->na) A->na++;
    A->ncol = 0;
}

static void an_trace(void)
{
    int s[TRMAX], n = 0;
    for(int i = 0; i < G->n && n < TRMAX; i++) if((G->o[i].fl & F_SEL) && pt_kind(G->o[i].k)) s[n++] = i;
    if(!n) { need("First select point(s).", NULL); return; }
    remember();
    for(int i = 0; i < n; i++) G->A.tr[i] = s[i];
    G->A.ntr = n;
    G->A.ncol = 0;
}

/* Go: once (runs 1) or Times times (0: until AC or BACK) */
static void an_go(int runs)
{
    if(!G->A.na) { need("First configure", "animation settings."); return; }
    int n = an_steps();
    deselect_all();
    set_tool(T_NONE);
    an_save();
    trace_clear();
    anim_on = true;
    hv = -1;
    bool stop = false;
    for(int r = 0; !stop && (runs == 0 || r < runs); r++)
        for(int k = 0; k < n && !stop; k++) {
            an_step(k, n);
            if(os_extras) trace_mark();
            draw_screen();
            dupdate();
            int key = key_wait_timeout(500);      /* (cgemu --raw, OS beside the calculator build: every 500 ms) */
            if(key == K_AC || key == K_BACK) stop = true;
            else if(key == K_HOME) { go_home = stop = true; }
        }
    if(!stop) key_wait_timeout(500);
    anim_on = false;
    an_restore();
    hv_off = true;
}

//--- Edit Animations ---

enum { ER_TIMES, ER_STEPS, ER_ANIMS, ER_ANIM, ER_T0, ER_T1, ER_TRACES, ER_TRACE };
static uint8_t ed_k[3 + 3 * AMAX + 1 + TRMAX], ed_i[3 + 3 * AMAX + 1 + TRMAX];
static int ed_n, ed_sel, ed_top;
static bool ed_typing;
static char ed_tx[24];
static int ed_cur;
static void ed_rows(void)
{
    int n = 0;
    ed_k[n++] = ER_TIMES; ed_k[n++] = ER_STEPS; ed_k[n++] = ER_ANIMS;
    for(int i = 0; i < G->A.na; i++) { ed_k[n] = ER_ANIM; ed_i[n++] = i; ed_k[n] = ER_T0; ed_i[n++] = i; ed_k[n] = ER_T1; ed_i[n++] = i; }
    ed_k[n++] = ER_TRACES;
    for(int i = 0; i < G->A.ntr; i++) { ed_k[n] = ER_TRACE; ed_i[n++] = i; }
    ed_n = n;
    if(ed_sel >= n) ed_sel = n - 1;
    if(ed_sel < ed_top) ed_top = ed_sel;
    if(ed_sel > ed_top + 6) ed_top = ed_sel - 6;
}
static void ed_text(int r, char *t)
{
    int i = ed_i[r];
    char v[24];
    switch(ed_k[r]) {
    case ER_TIMES: sprintf(t, " Times   :%d", an_times()); break;
    case ER_STEPS: sprintf(t, " Steps   :%d", an_steps()); break;
    case ER_ANIMS: strcpy(t, " Animations"); break;
    case ER_TRACES: strcpy(t, " Traces"); break;
    case ER_ANIM: case ER_TRACE:
        strcpy(t, "  ");
        label_text(&G->o[ed_k[r] == ER_ANIM ? G->A.a[i].p : G->A.tr[i]], t + 2);
        break;
    default:
        if(ed_typing && r == ed_sel) strcpy(v, ed_tx);
        else num(ed_k[r] == ER_T0 ? G->A.a[i].t0 : G->A.a[i].t1, v);
        sprintf(t, "    t%d   :%s", ed_k[r] == ER_T1, v);
    }
}
static uint32_t const ed_chev[10] = { 0xc0000000, 0xe0000000, 0x70000000, 0x38000000, 0x1c000000, 0x1c000000, 0x38000000, 0x70000000, 0xe0000000, 0xc0000000 };
static uint32_t const ed_more[17] = { 0x03e00000, 0x0ff80000, 0x3ffe0000, 0x3ffe0000, 0x7fff0000, 0x7fff0000, 0xffff8000, 0xc6318000, 0xc6318000, 0xc6318000, 0xffff8000, 0x7fff0000, 0x7fff0000, 0x3ffe0000, 0x3ffe0000, 0x0ff80000, 0x03e00000 };
static uint32_t const ed_pen[15] = { 0x00180000, 0x003c0000, 0x001e0000, 0x00ce0000, 0x01e40000, 0x03f00000, 0x07f00000, 0x0fe00000, 0x1fc00000, 0x3f800000, 0x7f000000, 0xfe000000, 0xfc000000, 0xf8000000, 0xf0000000 };
static void sbar(int y0, int h, int top, int vis, int n)
{
    int a = y0 + h * top / n, b = y0 + h * (top + vis) / n - 1;
    for(int y = a; y <= b; y++) for(int x = LIST_SB_X - 1; x <= LIST_SB_X + 1; x++) if(x == LIST_SB_X || (y != a && y != b)) px(x, y, OS_BLACK);
}
static void ed_draw(void)
{
    os_clear();
    os_status(&img_ps_status);
    bar(0, TOP, FR_W - 1, FR_H - 1, OS_WHITE);
    put(0, 24, OSF_MATH, BLUE, "Edit Animations");
    bool sb = ed_n > 7;
    for(int i = ed_top, y = 48; i < ed_n && page_row(y, 24, 48, TO_PAGE); i++, y += 24, page_row_end()) {
        int k = ed_k[i];
        bool lit = i == ed_sel && !ed_typing;
        char t[40];
        ed_text(i, t);
        int E = list_end(sb) - (sb ? 0 : FR_W - 378);       /* the lit bar's end (377 here) */
        if(lit) bar(0, y, E, y + 23, OS_BLACK);
        put(0, y, OSF_MATH, lit ? OS_WHITE : OS_BLACK, t);
        if(lit) {       /* (from the bar's end: the calculator's and Full Screen's frame is wider) */
            int A = sb ? E - 2 : E;
            if(k == ER_TIMES || k == ER_STEPS) bits32(A - 11, y + 7, ed_chev, 10, 6, OS_WHITE);
            else if(k == ER_T0 || k == ER_T1) bits32(A - 15, y + 4, ed_pen, 15, 16, OS_WHITE);
            else bits32(A - 17, y + 3, ed_more, 17, 18, OS_WHITE);
        }
        if(ed_typing && i == ed_sel) typed_cursor(18 * (10 + ed_cur), y, 18);     /* (cgemu: 3 x 22, blinking) */
    }
    if(sb) sbar(47, 169, ed_top, 7, ed_n);
}

/* a dialog's number for Times or Steps (lo .. hi, whole) */
static void ed_value(char const *title, char const *range, int lo, int hi, int key, uint8_t *to, int add)
{
    double v = 0;
    ask_key = key; ask_err = "Out of Domain";
    if(ask_value(title, range, &v, lo, hi, true) && v >= lo) { *to = (int)v + add; G->A.ncol = 0; }
    ask_err = NULL; ask_key = -1;
}

static void edit_anims(void)
{
    void (*was)(void) = scr;
    scr = ed_draw;
    ed_sel = ed_top = 0;
    ed_typing = false;
    remember();
    key_wait_release();
    while(!go_home) {
        ed_rows();
        ed_draw();
        dupdate();
        int key = key_wait(), k = ed_k[ed_sel], i = ed_i[ed_sel];
        if(key == K_HOME) { go_home = true; break; }
        char c = key_char(key);
        if(ed_typing) {
            int n = strlen(ed_tx);
            if(c && c != ',' && n < 20) { memmove(ed_tx + ed_cur + 1, ed_tx + ed_cur, n - ed_cur + 1); ed_tx[ed_cur++] = c; }
            else if(key == K_DEL && ed_cur > 0) { memmove(ed_tx + ed_cur - 1, ed_tx + ed_cur, n - ed_cur + 1); ed_cur--; }
            else if(key == K_LEFT && ed_cur > 0) ed_cur--;
            else if(key == K_RIGHT && ed_cur < n) ed_cur++;
            else if(key == K_AC) { ed_tx[0] = 0; ed_cur = 0; }
            else if(key == K_BACK) ed_typing = false;
            else if(key == K_EXE || key == K_OK) {
                double v;
                if(!ev_value(ed_tx, &v)) { popup_message("Syntax ERROR", NULL, behind); continue; }
                if(v < -10 || v > 10) { popup_message("Out of Domain", NULL, behind); continue; }
                if(k == ER_T0) G->A.a[i].t0 = v; else G->A.a[i].t1 = v;
                G->A.ncol = 0;
                ed_typing = false;
                if(ed_sel < ed_n - 1) ed_sel++;
            }
            continue;
        }
        if(key == K_BACK) break;
        if(key == K_UP || key == K_DOWN) ed_sel = list_step(key, ed_sel, ed_n);
        else if(k == ER_TIMES && (key == K_OK || key == K_EXE || (c >= '0' && c <= '9')))
            ed_value("Times(0=\x01)", "[0~20]:", 0, 20, key == K_OK || key == K_EXE ? -1 : key, &G->A.times, 1);
        else if(k == ER_STEPS && (key == K_OK || key == K_EXE || (c >= '0' && c <= '9')))
            ed_value("Steps", "[2~100]:", 2, 100, key == K_OK || key == K_EXE ? -1 : key, &G->A.steps, 0);
        else if((k == ER_T0 || k == ER_T1) && (key == K_OK || key == K_EXE)) {
            num(k == ER_T0 ? G->A.a[i].t0 : G->A.a[i].t1, ed_tx); ed_cur = 0; ed_typing = true;
        }
        else if((k == ER_T0 || k == ER_T1) && c && c != ',') { ed_tx[0] = c; ed_tx[1] = 0; ed_cur = 1; ed_typing = true; }
        else if(key == K_TOOLS && (k == ER_ANIMS || k == ER_ANIM || k == ER_TRACES || k == ER_TRACE)) {
            static char const *const it[1] = { "Delete" };
            if(menu("Tools", it, 1, 0, -1, 0) != 0) continue;
            ganims_t *A = &G->A;
            if(k == ER_ANIMS) A->na = 0;
            else if(k == ER_TRACES) A->ntr = 0;
            else if(k == ER_ANIM) { memmove(&A->a[i], &A->a[i + 1], (A->na - i - 1) * sizeof *A->a); A->na--; }
            else { memmove(&A->tr[i], &A->tr[i + 1], (A->ntr - i - 1) * sizeof *A->tr); A->ntr--; }
            A->ncol = 0;
        }
    }
    scr = was;
    key_wait_release();
}

//--- The animation table ---

static char const *col_head(gcol_t const *c)
{
    switch(c->m) {
    case M_XY: case M_VEC: return c->j ? "Y" : "X";
    case M_LEN: return "Length";
    case M_SLOPE: return "Slope";
    case M_RAD: return "Radius";
    case M_CIRC: case M_ARC: return "Circumf";
    case M_AREA: return "Area";
    case M_PERIM: return "Perimeter";
    case M_ANGLE: return "Angle";
    case M_SUPP: return "Supp Angle";
    case M_EXPR: return "EXPR";
    }
    return "";
}
/* the numbers of kind m for selection s (two for a point's X, Y or a vector): how many */
static int m_vals(int *s, int ns, int m, double *v)
{
    char t[48];
    m_ncap = 0;
    m_cap[0] = m_cap[1] = NAN;
    bool ok = m_text(s, ns, m, t);
    int n = m_ncap;
    m_ncap = -1;
    v[0] = m_cap[0]; v[1] = m_cap[1];
    return ok ? n : 0;
}
static bool tabled(int m) { return m == M_XY || m == M_VEC || m == M_LEN || m == M_SLOPE || m == M_RAD || m == M_CIRC ||
                                   m == M_ARC || m == M_AREA || m == M_PERIM || m == M_ANGLE || m == M_SUPP || m == M_EXPR; }

/* a value cut to 6 characters (cgemu: 0.18947368 is 0.1894, -0.0631578 -0.063, 0.7370 0.737) */
static void cell6(double v, char *s)
{
    if(isnan(v)) { s[0] = 0; return; }
    if(fabs(v) < 1e-10) v = 0;      /* (cgemu: a circle's last place, sin 2 pi, is 0) */
    char t[32];
    num(v, t);
    int ip = strcspn(t, ".");
    if(!strchr(t, 'E') && ip <= 6) {
        t[6] = 0;
        if(strchr(t, '.')) {
            int n = strlen(t);
            while(t[n - 1] == '0') t[--n] = 0;
            if(t[n - 1] == '.') t[--n] = 0;
        }
        if(!strcmp(t, "-0") || !strcmp(t, "-")) strcpy(t, "0");
    }
    strcpy(s, t);
}

static double *tv;              /* the values, row by row */
static int tv_rows, tcol, ttop, tleft;
static void tab_compute(void)
{
    int n = an_steps(), nc = G->A.ncol;
    free(tv);
    tv = malloc(sizeof *tv * (n * nc + 1));
    tv_rows = tv ? n : 0;
    if(!tv) return;
    an_save();
    work_begin();                           /* V200STOP */
    for(int k = 0; k < n && !work_stop(); k++) {
        an_step(k, n);
        for(int c = 0; c < nc; c++) {
            gcol_t *g = &G->A.col[c];
            int s[3] = { g->s[0], g->s[1], g->s[2] };
            double v[2];
            ang_force = g->rad;
            tv[k * nc + c] = m_vals(s, g->ns, g->m, v) > g->j ? v[g->j] : NAN;
            ang_force = -1;
        }
    }
    int how = work_end();
    an_restore();
    if(how) { free(tv); tv = NULL; tv_rows = 0; work_break(how, NULL); }        /* (back to the figure) */
}

/* the OS's table cells: s right-aligned in k cells of 12 px from x (each character centred in its cell) */
static void cells12(int x, int y, int k, uint16_t c, char const *s)
{
    int n = strlen(s);
    for(int i = 0; i < n; i++) {
        char ch[2] = { s[i], 0 };
        int cx = x + 12 * (k - n + i);
        if(ch[0] == '-') { bar(cx + 3, y + 7, cx + 8, y + 8, c); continue; }      /* (cgemu: the table's minus is 6 px) */
        put(cx + (12 - os_text_width(OSF_MENU, ch)) / 2, y, OSF_MENU, c, ch);
    }
}

static void tab_draw(void)
{
    int nc = G->A.ncol, vis = nc - tleft < 3 ? nc - tleft : 3;
    os_clear();
    os_status(&img_ps_status);
    bar(0, TOP, FR_W - 1, FR_H - 1, OS_WHITE);
    for(int c = 0; c < vis; c++) {
        int x0 = 22 + 114 * c;
        bool lit = tleft + c == tcol;
        char const *h = col_head(&G->A.col[tleft + c]);
        if(lit) bar(x0, 24, x0 + 108, 42, OS_BLACK);
        put(x0 + 54 - (os_text_width(OSF_MENU, h) + 1) / 2, 25, OSF_MENU, lit ? OS_WHITE : OS_BLACK, h);
    }
    for(int c = 0; c <= vis; c++) bar(18 + 114 * c, 48, 20 + 114 * c, at_bottom(210), OS_BLACK);
    for(int r = ttop, y = 48; r < tv_rows && page_row(y, 24, 48, TO_PAGE); r++, y += 24, page_row_end())
        for(int c = 0; c < vis; c++) {
            char t[32];
            cell6(tv[r * nc + tleft + c], t);
            cells12(39 + 114 * c, y + 1, 6, OS_BLACK, t);
        }
    if(tv_rows > 7) sbar(48, 167, ttop, 7, tv_rows);
}

/* the lit column's values into List n (1-26) */
static void tab_store_list(void)
{
    double v = 0;
    ask_err = "Out of Domain";
    bool ok = ask_value("Store in List Memory", "List[1~26]:", &v, 1, 26, true) && v >= 1;
    ask_err = NULL;
    if(!ok) return;
    double *d = malloc(sizeof *d * (tv_rows + 1));
    if(!d) return;
    for(int r = 0; r < tv_rows; r++) { d[r] = tv[r * G->A.ncol + tcol]; if(isnan(d[r])) d[r] = 0; }
    vars_list_store((int)v, d, tv_rows);
    free(d);
}

bool sheet_store_table(char const *name, char const *const *heads, double const *v, int rows, int cols);
static void tab_store_sheet(void)
{
    char nm[9] = "";
    popup_filename_title = "Store in Spreadsheet";
    bool ok = popup_filename("Spreadsheet Name:", nm, 8, behind);
    popup_filename_title = NULL;
    if(!ok || !nm[0]) return;
    char const *h[TCMAX];
    for(int c = 0; c < G->A.ncol; c++) h[c] = col_head(&G->A.col[c]);
    if(!sheet_store_table(nm, h, tv, tv_rows, G->A.ncol)) popup_message("Memory ERROR", NULL, behind);
}

static void tab_run(void)
{
    void (*was)(void) = scr;
    scr = tab_draw;
    tab_compute();
    if(tcol >= G->A.ncol) tcol = G->A.ncol - 1;
    if(tcol < 0) tcol = 0;
    ttop = 0;
    key_wait_release();
    while(!go_home && G->A.ncol && tv) {
        int nc = G->A.ncol;
        if(tcol >= nc) tcol = nc - 1;
        if(tcol < tleft) tleft = tcol;
        if(tcol > tleft + 2) tleft = tcol - 2;
        if(tleft > nc - 3) tleft = nc > 3 ? nc - 3 : 0;
        tab_draw();
        dupdate();
        int key = key_wait();
        if(key == K_HOME) { go_home = true; break; }
        if(key == K_BACK) break;
        if(key == K_LEFT && tcol > 0) tcol--;
        else if(key == K_RIGHT && tcol < nc - 1) tcol++;
        else if(key == K_UP && ttop > 0) ttop--;
        else if(key == K_DOWN && ttop < tv_rows - 7) ttop++;
        else if(key == K_TOOLS) {
            static char const *const top[2] = { "Store", "Delete" };
            static char const *const st[2] = { "List", "Spreadsheet" };
            static char const *const de[2] = { "Delete", "Delete All" };
            int r, s;
        again:
            r = menu("Tools", top, 2, 3, -1, 0);
            if(r < 0) continue;
            s = menu(r ? "Tools > Delete" : "Tools > Store", r ? de : st, 2, 0, -1, 0);
            if(s < 0) { if(popup_exit_key == K_BACK && !go_home) goto again; continue; }
            if(r == 0 && s == 0) tab_store_list();
            else if(r == 0) tab_store_sheet();
            else if(s == 0) {
                ganims_t *A = &G->A;
                memmove(&A->col[tcol], &A->col[tcol + 1], (A->ncol - tcol - 1) * sizeof *A->col);
                A->ncol--;
                tab_compute();
            }
            else {
                int ty = popup_ask_title_y;
                popup_ask_title_y = 49;         /* (cgemu: as Graph&Table's) */
                if(ask_ok("Delete All?")) G->A.ncol = 0;
                popup_ask_title_y = ty;
            }
        }
    }
    free(tv); tv = NULL;
    scr = was;
    key_wait_release();
}

/* the selection's measurement of kind m (-1: the box's) as table columns, then the table */
static void tab_add(int m)
{
    int s[MSEL], ns, k[8], nk, ki;
    int mm = m_now(s, &ns, k, &nk, &ki);
    if(m < 0) m = mm;
    if(!G->A.na) { need("First configure", "animation settings."); return; }
    if(!nk || !tabled(m) || ns > 3) { need("First select", "the applicable figure."); return; }
    double v[2];
    int nv = m_vals(s, ns, m, v);
    if(nv < 1) nv = 1;
    for(int j = 0; j < nv && G->A.ncol < TCMAX; j++) {
        gcol_t *g = &G->A.col[G->A.ncol++];
        memset(g, 0, sizeof *g);
        for(int i = 0; i < ns; i++) g->s[i] = s[i];
        g->ns = ns; g->m = m; g->j = j; g->rad = angle_unit();
    }
    tcol = G->A.ncol - nv;
    if(tcol < 0) tcol = 0;
    tab_run();
}

static void add_expr(void);
static void file_open(void);
static void file_save(void);
static void file_delete_(void);
static int b_tools(void);
static bool b_grid;
enum { BX_MOVE = 0xf0, BX_GRID, BX_SETTINGS };      /* + : cards that are not in Casio's lists */
static void canvas_key(int k);
static void tools_menu(void)
{
    /* V110AUDITGRAPH (measured): TOOLS always opens on Draw; the row is kept only for BACK out of a list */
    static char const *const top[11] = { "Draw", "Draw Special", "Option", "Properties", "File", "View", "Edit",
        "Construct", "Transformations", "Animate", "Key Help" };
    int last = 0, r, s = -1;
again:
    if(os_extras) {
        int c = b_tools();
        if(c < 0) return;
        if(c == BX_MOVE) { canvas_key(K_XTT); return; }
        if(c == BX_GRID) { b_grid = !b_grid; return; }
        if(c == BX_SETTINGS) { settings(); return; }
        r = c >> 4;
        box_s = (c & 15) == 15 ? -1 : c & 15;
    }
    else r = menu_at("Tools", top, 11, 0x3ff, -1, 0, last);
    if(r < 0) return;
    last = r;
    s = -1;
    switch(r) {
    case 0: {
        static char const *const it[8] = { "Point", "Line Segment", "Line", "Ray", "Vector", "Circle", "Arc", "Semicircle, by Diameter" };
        s = menu("Tools > Draw", it, 8, 0, 0, 8);
        if(s >= 0) set_tool(T_POINT + s);
        break;
    }
    case 1: {
        static char const *const it[7] = { "Triangle", "Isosceles Triangle", "Rectangle", "Square", "Polygon", "Regular n-gon", "Function f(\x90)" };
        s = menu("Tools > Draw Special", it, 7, 0, 8, 7);
        if(s < 0) break;
        if(s <= 4) set_tool(T_TRI + s);
        else if(s == 5) {
            double v = ngon_n;
            ask_err = "Out of Domain";
            bool ok = ask_value("Number of Sides", "[3~12]:", &v, 3, 12, true);
            ask_err = NULL;
            if(ok) { ngon_n = (int)v; set_tool(T_NGON); }
        }
        else add_func();
        break;
    }
    case 2: {
        static char const *const it[7] = { "Text", "Expression", "Number Format", "Clear Constraint", "Show All", "Hide", "Area Calc" };
        s = menu("Tools > Option", it, 7, 0, -1, 0);
        if(s == 0) add_text();
        else if(s == 1) add_expr();
        else if(s == 2) number_format();
        else if(s == 6) need("Create at least one figure", "with a fill color.");     /* (cgemu: no figure has a fill colour here) */
        else if(s == 3) {
            remember();
            for(int i = 0; i < G->n; i++) {
                gob_t *o = &G->o[i];
                if(o->fl & F_SEL) o->fl &= ~F_LOCK;
                if(o->k == GK_LOCK && ((G->o[o->a].fl & F_SEL) || (o->b >= 0 && (G->o[o->b].fl & F_SEL)))) o->fl |= F_DEAD;
            }
            sweep();
        }
        else if(s == 4) { for(int i = 0; i < G->n; i++) if(G->o[i].k != GK_LOCK) G->o[i].fl &= ~F_HIDE; }
        else if(s == 5) { remember(); for(int i = 0; i < G->n; i++) if(G->o[i].fl & F_SEL) G->o[i].fl = (G->o[i].fl & ~F_SEL) | F_HIDE; }
        break;
    }
    case 3: {
        static char const *const it[3] = { "to the front", "to the back", "All Text" };
        s = menu("Tools > Properties", it, 3, 0, -1, 0);
        if(s >= 0) layer(s);
        break;
    }
    case 4: {
        static char const *const it[4] = { "New", LANG_ID(2267, "Open"), "Save As", "Delete" };
        s = menu("Tools > File", it, 4, 0x0a, -1, 0);
        /* (V110AUDITGRAPH, measured: nothing drawn, nothing asked) */
        if(s == 0) { if(!G->n || ask_ok("Clear current image?")) { clear_all(); vcx = vcy = 0; vs = 25; } }
        else if(s == 1) file_open();
        else if(s == 2) file_save();
        else if(s == 3) file_delete_();
        break;
    }
    case 5: {
        static char const *const it[7] = { "View Window", "Zoom Box", "Pan", "Scroll", "Zoom In", "Zoom Out", "Zoom to Fit" };
        art_from = 1;
        s = menu("Tools > View", it, 7, 0, 14, 7);
        art_from = 0;
        if(s == 0) view_window();
        else if(s == 4) zoom(2, MIDX, MIDY);
        else if(s == 5) zoom(0.5, MIDX, MIDY);
        else if(s == 6) zoom_fit();
        else if(s >= 1) set_tool(T_ZBOX + s - 1);
        break;
    }
    case 6: {
        static char const *const it[6] = { "Undo/Redo", "Select All", "Deselect All", "Select Figure", "Delete", "Clear All" };
        s = menu("Tools > Edit", it, 6, 0, -1, 0);
        if(s == 0) undo();
        else if(s == 1) { select_all(); all_sel = true; unlit = true; }
        else if(s == 2) deselect_all();
        else if(s == 3) select_figure();
        else if(s == 4) delete_sel();
        else if(s == 5 && ask_ok("Clear All?")) clear_all();
        break;
    }
    case 7: {
        static char const *const it[8] = { "Perpendicular Bisector", "Perpendicular Line", "Midpoint", "Intersection Point",
            "Angle Bisector", "Parallel Line", "Tangent", "Attached Angle" };
        s = menu("Tools > Construct", it, 8, 0, 21, 8);
        if(s < 0) break;
        if(T_PBIS + s == T_TAN) { set_tool(T_TAN); break; }
        if(T_PBIS + s == T_ATT) { int q[3]; if(sel_list(q, 3) == 2 && G->o[q[0]].k == GK_SEG && G->o[q[1]].k == GK_SEG && att_start(q[0], q[1])) break; need("First select 2 segments.", NULL); break; }
        if(!construct(T_PBIS + s)) {
            static char const *const why[6][2] = { { "First select a segment.", NULL }, { "First select a line and point.", NULL },
                { "First select", "2 points or a segment." }, { "First select", "the applicable figure." },
                { "First select 2 segments.", NULL }, { "First select a line and point.", NULL } };
            need(why[s][0], why[s][1]);
        }
        break;
    }
    case 8: {
        static char const *const it[6] = { "Reflection", "Translation (Enter Vector)", "Translation (Select Vector)", "Rotation",
            "Dilation", "Point Reflection" };
        s = menu("Tools > Transformations", it, 6, 0, 29, 6);
        if(s < 0) break;
        int t = T_REFL + s, q[1];
        if(!sel_list(q, 1)) { need("Condition ERROR", NULL); break; }
        double a = 0, b = 0;
        if(t == T_TRV) { if(trans_form(&a, &b)) { remember(); transform(t, -1, a, b); } }
        else set_tool(t);
        break;
    }
    case 9: {
        static char const *const it[8] = { "Add Animation", "Replace Animation", "Trace", "Edit Animation", "Go (once)",
            "Go (repeat)", "Add Table", "Display Table" };
        s = menu("Tools > Animate", it, 8, 0, -1, 0);
        if(s >= 0) tools_q = 2;
        if(s == 0 || s == 1) an_add(s == 1);
        else if(s == 2) an_trace();
        else if(s == 3) edit_anims();
        else if(s == 4) an_go(1);
        else if(s == 5) an_go(an_times());
        else if(s == 6) tab_add(-1);
        else if(s == 7) { if(G->A.ncol) tab_run(); else { msg3 = err_up = true; popup_msg3_y = 86; popup_message3("First configure", "animation settings and", "create a table.", behind); popup_msg3_y = 78; msg3 = err_up = false; } }
        break;
    }
    case 10: key_help(); break;
    }
    if(r < 10 && s < 0 && popup_exit_key == K_BACK && !go_home && (!os_extras || r == 9)) goto again;
}

//--- The measurement box ------------------------------------------------------------------------------

static uint32_t const lock_open[21] = { 0x03f80000, 0x0ffe0000, 0x0ffe0000, 0x1e0f0000, 0x1c070000, 0x00070000, 0x00070000,
    0x00070000, 0x00070000, 0xffffe000, 0xffffe000, 0xffffe000, 0xff1fe000, 0xfe0fe000, 0xfe0fe000, 0xff1fe000, 0xffbfe000,
    0xffbfe000, 0xffffe000, 0xffffe000, 0xffffe000 };
static uint16_t const caret[6] = { 0x0c00, 0x1e00, 0x3f00, 0x7380, 0xe1c0, 0xc0c0 };

static void bits32(int x, int y, uint32_t const *r, int h, int w, uint16_t c)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < w; i++)
            if((r[j] >> (31 - i)) & 1) px(x + i, y + j, c);
}

static uint32_t const lock_shut[21] = { 0x03f80000, 0x0ffe0000, 0x0ffe0000, 0x1e0f0000, 0x1c070000, 0x1c070000, 0x1c070000,
    0x1c070000, 0x1c070000, 0xffffe000, 0xffffe000, 0xffffe000, 0xff1fe000, 0xfe0fe000, 0xfe0fe000, 0xff1fe000, 0xffbfe000,
    0xffbfe000, 0xffffe000, 0xffffe000, 0xffffe000 };

static int mpal = -1;           /* the kinds' palette (LEFT to "^", OK): its lit cell; -1 shut */
static bool medit;              /* the value being typed (black on white, a cursor) */
static char mtx[32];
static int mcur;
static bool medit_expr(void)
{
    int s[2];
    return mbox && medit && sel_list(s, 2) == 1 && G->o[s[0]].k == GK_EXPR;
}
/* a character of Casio's in a string: its bytes */
static int tok_len(char const *p)
{
    uint8_t c = *p;
    return !c ? 0 : (c == 0xE5 || c == 0xE6 || c == 0x7F || c == 0xE7) && p[1] ? 2 : 1;
}

/* (cgemu) the box draws the exponent mark as a small x and a small 10, two cells: p's text for it, s the room */
static char const *box_text(char const *p, char *s, int size)
{
    int n = 0;
    for(; *p && n < size - 4; p++) {
        if(*p == '\x0F') { memcpy(s + n, "\xE6\xF4\xE6\xF5", 4); n += 4; }
        else s[n++] = *p;
    }
    s[n] = 0;
    return s;
}
static int box_w(char const *p)
{
    char s[132];
    return os_text_width(OSF_MATH, box_text(p, s, sizeof s));
}

/* a kind's picture (44 x 40); lit: black and white swapped, blue cyan (cgemu) */
static void kind_icon(int x, int y, int icon, bool lit)
{
    if(icon < 0) return;
    dsubimage(FR_X + x, FR_Y + y, &img_geom_kinds, 0, icon * 40, 44, 40, DIMAGE_NONE);
    if(lit)
        for(int j = 0; j < 40; j++)
            for(int i = 0; i < 44; i++) {
                uint16_t c = getpx(x + i, y + j);
                px(x + i, y + j, c == OS_WHITE ? OS_BLACK : c == OS_BLACK ? OS_WHITE : c == BLUE ? CYAN : c);
            }
}

/* the palette over the drawing: up to 3 a row, the last row at the bottom, a round frame thicker
   right and below (cgemu, OS 02.20) */
static void round_frame(int L, int T, int Rr, int B)
{
    theme_shadow_rect(FR_X + L, FR_Y + T, FR_X + Rr, FR_Y + B);
    static int8_t const top[8][4] = { { 6, -8, 0, 0 }, { 4, -6, 0, 0 }, { 3, 6, -8, -5 }, { 2, 4, -6, -4 },
        { 1, 3, -5, -3 }, { 1, 2, -4, -3 }, { 0, 2, -4, -2 }, { 0, 1, -3, -1 } };
    static int8_t const bot[9][4] = { { 0, 2, -4, 0 }, { 1, 2, -4, 0 }, { 1, 3, -5, -1 }, { 2, 4, -6, -1 },
        { 3, 6, -8, -2 }, { 4, -3, 0, 0 }, { 5, -4, 0, 0 }, { 6, -5, 0, 0 }, { 7, -7, 0, 0 } };
    for(int y = T; y <= B; y++) {
        int8_t const *r = y - T < 8 ? top[y - T] : y >= B - 8 ? bot[y - (B - 8)] : (int8_t const[4]){ 0, 1, -3, 0 };
        if(r[2] == 0 && r[3] == 0) { for(int x = L + r[0]; x <= Rr + r[1]; x++) px(x, y, OS_BLACK); continue; }
        for(int x = L + r[0]; x <= L + r[1]; x++) px(x, y, OS_BLACK);
        for(int x = L + r[1] + 1; x < Rr + r[2]; x++) px(x, y, OS_WHITE);
        for(int x = Rr + r[2]; x <= Rr + r[3]; x++) px(x, y, OS_BLACK);
    }
}
static void kind_palette(int const *k, int nk, int lit)
{
    int cols = nk < 3 ? nk : 3, rows = (nk + 2) / 3, b = at_bottom(0);
    int gt = b + 159 - 41 * rows;
    round_frame(4, gt - 7, 11 + 45 * cols + 9, b + 168);
    for(int i = 0; i < nk; i++) {
        int x = 11 + 45 * (i % 3), y = gt + 41 * (i / 3);
        for(int t = 0; t <= 45; t++) { px(x + t, y, OS_BLACK); px(x + t, y + 41, OS_BLACK); }
        for(int t = 0; t <= 41; t++) { px(x, y + t, OS_BLACK); px(x + 45, y + t, OS_BLACK); }
        kind_icon(x + 1, y + 1, m_icon[k[i]], i == lit);
    }
}

/* V101GEOM3: a lock is an object of its own (GK_LOCK), so one line can keep its length and its slope; a point's
   coordinates are its own F_LOCK. (cgemu) These have one, and no others: the areas of points and of a semicircle,
   perimeters and equations stay open, and their "^" has Paste alone. */
static bool m_can(int const *s, int ns, int m)
{
    gob_t const *o = &G->o[s[0]], *q = ns > 1 ? &G->o[s[1]] : NULL;
    if(ns == 1) {
        if(pt_kind(o->k)) return m == M_XY && (o->k == GK_PT || o->k == GK_ON);
        if(o->k >= GK_SEG && o->k <= GK_VEC) return (m == M_LEN && seg_like(o->k)) || m == M_SLOPE || m == M_VEC;
        return (o->k == GK_CIRC && (m == M_RAD || m == M_CIRC || m == M_AREA)) || (o->k == GK_ARC && m == M_RAD);
    }
    if(ns != 2) return false;
    if(m == M_LEN) return pt_kind(o->k) && pt_kind(q->k);
    return (m == M_ANGLE || m == M_SUPP) && o->k >= GK_SEG && o->k <= GK_VEC && q->k >= GK_SEG && q->k <= GK_VEC;
}
static int m_kind(int m) { return m == M_CIRC || m == M_AREA ? M_RAD : m == M_SUPP ? M_ANGLE : m; }
static int lock_find(int const *s, int ns, int m)
{
    if(!m_can(s, ns, m)) return -1;
    int b = ns > 1 ? s[1] : -1;
    for(int i = 0; i < G->n; i++) {
        gob_t const *L = &G->o[i];
        if(L->k == GK_LOCK && L->mk == m_kind(m) && ((L->a == s[0] && L->b == b) || (b >= 0 && L->a == b && L->b == s[0]))) return i;
    }
    return -1;
}
static bool m_locked(int const *s, int ns, int m) { return m && (m == M_XY && ns == 1 ? (G->o[s[0]].fl & F_LOCK) != 0 : lock_find(s, ns, m) >= 0); }
static void lock_put_off(int const *s, int ns, int m)
{
    if(m == M_XY) { G->o[s[0]].fl &= ~F_LOCK; return; }
    int i = lock_find(s, ns, m);
    if(i >= 0) { G->o[i].fl |= F_DEAD; sweep(); }        /* (objects after it only: the selection's come before) */
}
/* shut, at the value the figure has now */
static void lock_shut_at(int const *s, int ns, int m)
{
    if(!m_can(s, ns, m)) return;
    gob_t *o = &G->o[s[0]];
    if(m == M_XY) { o->fl |= F_LOCK; return; }
    int i = lock_find(s, ns, m);
    if(i < 0) i = add(GK_LOCK, s[0], ns > 1 ? s[1] : -1, -1, 0, 0);
    if(i < 0) return;
    gob_t *L = &G->o[i];
    o = &G->o[L->a];
    L->mk = m_kind(m); L->fl = F_HIDE;
    if(L->mk == M_ANGLE) {
        int vp, fp, vq, fq;
        lock_corner(o, &G->o[L->b], &vp, &fp, &vq, &fq);
        gob_t const *P = &G->o[fp], *Vp = &G->o[vp], *Q = &G->o[fq], *Vq = &G->o[vq];
        L->t = atan2(Q->y - Vq->y, Q->x - Vq->x) - atan2(P->y - Vp->y, P->x - Vp->x);
        return;
    }
    gob_t const *A = pt_kind(o->k) ? o : &G->o[o->a], *B = pt_kind(o->k) ? &G->o[L->b] : &G->o[o->b];
    L->t = L->mk == M_SLOPE ? atan2(B->y - A->y, B->x - A->x) : L->mk == M_VEC ? B->x - A->x : dist(A->x, A->y, B->x, B->y);
    L->u = L->mk == M_VEC ? B->y - A->y : 0;
}
/* V101GEOM2 (cgemu): a point on a line and the line: their distance (0) shows the lock shut */
static bool m_shut(int const *s, int ns, int m)
{
    if(ns == 2 && (m == M_LEN || m == M_ON))
        for(int k = 0; k < 2; k++) if(G->o[s[k]].k == GK_ON && G->o[s[k]].a == s[1 - k]) return true;
    return m_locked(s, ns, m);
}

/* V101GEOM2: the box's right "^" (cgemu): a round-framed list over the drawing's right, its bottom at 183,
   rows 25 px apart with dotted rules between: "Add Table" (only with an animation), "Paste", "Unlock",
   "Lock"; the lit row black from 198 to 373 */
static int mmenu = -1;          /* its lit row; -1 shut */
static void m_set(int *s, int ns, int m, char const *t);
static bool mm_can;             /* it has Unlock and Lock */
static int mmenu_n(void) { return (G->A.na ? 2 : 1) + (mm_can ? 2 : 0); }
static int mmenu_id(int i) { return i + (G->A.na ? 0 : 1); }
static void mmenu_draw(void)
{
    static char const *const it[4] = { "Add Table", "Paste", "Unlock", "Lock" };
    int n = mmenu_n(), b = at_bottom(0), R = at_right(0), T = b + 183 - 25 * n - 16;
    round_frame(R + 194, T, R + 379, b + 183);
    theme_popup_rect(FR_X + R + 194, FR_Y + T, FR_X + R + 379, FR_Y + b + 183);     /* (its lit row) */
    for(int i = 0; i < n; i++) {
        int y = T + 7 + 25 * i;
        if(i) for(int x = R + 200; x <= R + 372; x += 2) px(x, y, OS_BLACK);
        if(i == mmenu) {
            bar(R + 198, y, R + 373, y + 25, OS_BLACK);
            px(R + 198, y, OS_WHITE); px(R + 373, y, OS_WHITE); px(R + 198, y + 25, OS_WHITE); px(R + 373, y + 25, OS_WHITE);
        }
        put(R + 208, y + 4, OSF_MENU, i == mmenu ? OS_WHITE : OS_BLACK, it[mmenu_id(i)]);
    }
}
static int pasted = -1;         /* V101GEOM3: just pasted */
static void mmenu_pick(int *s, int ns, int m, int i)
{
    int k = mmenu_id(i);
    if(k == 0) { tab_add(m); return; }
    if(k == 1) {
        /* V101GEOM3 (cgemu): the measurement onto the drawing, under the pointer, selected; the pointer has the keys */
        if(!m || m == M_LABEL || m == M_TEXT || m == M_ON || m == M_CONG || m == M_EXPR || ns > 3) return;
        remember();
        int j = add(GK_MEAS, s[0], ns > 1 ? s[1] : -1, ns > 2 ? s[2] : -1, s2wx(mx), s2wy(my));
        if(j < 0) return;
        G->o[j].mk = m; G->o[j].id = ++G->ids;
        deselect_all(); select_one(j, true);
        eval_all();
        mfocus = 0; qlev = 2;
        pasted = j;
        return;
    }
    if(!m) return;
    remember();
    if(k == 2) lock_put_off(s, ns, m);
    else lock_shut_at(s, ns, m);
}

/* V101GEOM3 (+ only): the exact form of a length, a radius, a circumference or a circle's area, as an exam wants it
   ("3\x86" "5/5", "12 pi/5"): from the square of the length, a fraction; nothing when the decimal is the exact one */
static bool root_form(double v2, bool pi, int times, char *out)
{
    int64_t q = 1, p = 0;
    if(!(v2 > 0) || v2 > 1e6) return false;
    for(; q <= 2500; q++) { p = (int64_t)(v2 * q + .5); if(p && fabs(v2 * q - p) < 1e-10 * (p + 1)) break; }
    if(q > 2500) return false;
    int64_t in = p * q, a = times, c = q;               /* root(p/q) = root(pq)/q */
    for(int64_t k = 2; k * k <= in; k++) while(in % (k * k) == 0) { in /= k * k; a *= k; }
    for(int64_t k = 2; k <= c; k++) while(a % k == 0 && c % k == 0) { a /= k; c /= k; }
    if((in == 1 && !pi) || in > 999 || a > 999 || c > 100) return false;
    out[0] = 0;
    if(a > 1 || (in == 1 && !pi)) sprintf(out, "%d", (int)a);
    if(in > 1) sprintf(out + strlen(out), "\x86%d", (int)in);
    if(pi) strcat(out, "\xE6\x4F");
    if(c > 1) sprintf(out + strlen(out), "/%d", (int)c);
    return true;
}
static bool m_exact(int const *s, int ns, int m, char *out)
{
    gob_t const *o = &G->o[s[0]], *p = ns > 1 ? &G->o[s[1]] : NULL;
#define SQ(x, y) ((x) * (x) + (y) * (y))
    if(m == M_LEN && ns == 1 && seg_like(o->k)) return root_form(SQ(o->x2 - o->x, o->y2 - o->y), false, 1, out);
    if(m == M_LEN && ns == 2 && pt_kind(o->k) && pt_kind(p->k)) return root_form(SQ(p->x - o->x, p->y - o->y), false, 1, out);
    if(ns != 1 || o->k != GK_CIRC) return false;
    double r2 = o->r * o->r;
    return m == M_RAD ? root_form(r2, false, 1, out) : m == M_CIRC ? root_form(r2, true, 2, out) : m == M_AREA && root_form(r2 * r2, true, 1, out);
#undef SQ
}

static void mbox_draw(void)
{
    int mf = in_popup ? 0 : mfocus;
    int y0 = at_bottom(188), R = at_right(383), b = at_bottom(0);
    int s[MSEL], ns, k[8], nk, ki, m = m_now(s, &ns, k, &nk, &ki);
    /* the kind's tab */
    for(int x = 4; x <= 43; x++) px(x, b + 173, OS_BLACK);
    static int8_t const l[5][4] = { { 2, 4, 43, 45 }, { 1, 2, 45, 46 }, { 0, 1, 46, 47 }, { 0, 0, 47, 47 }, { 0, 0, 47, 48 } };
    for(int r = 0; r < 5; r++) {
        for(int x = l[r][0]; x <= l[r][1]; x++) px(x, b + 174 + r, OS_BLACK);
        for(int x = l[r][2]; x <= l[r][3]; x++) px(x, b + 174 + r, OS_BLACK);
    }
    for(int y = b + 179; y < FR_H; y++) px(48, y, OS_BLACK);
    /* under the tab and the bar: white over the drawing */
    for(int r = 0; r < 5; r++) for(int x = l[r][1] + 1; x < l[r][2]; x++) px(x, b + 174 + r, OS_WHITE);
    bar(0, b + 179, 47, FR_H - 1, OS_WHITE);
    bar(49, y0 + 1, R - 1, FR_H - 1, OS_WHITE);
    if(m) kind_icon(2, b + 176, m_icon[m], false);
    /* the bar: its top, the round end on the right */
    for(int x = 48; x <= R - 4; x++) px(x, y0, OS_BLACK);
    static int8_t const re[6][2] = { { 4, 2 }, { 2, 1 }, { 1, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };
    for(int r = 0; r < 5; r++) for(int x = R - re[r][0]; x <= R - re[r][1]; x++) px(x, y0 + 1 + r, OS_BLACK);
    for(int y = y0 + 1; y < FR_H; y++) { px(70, y, OS_BLACK); px(R - 49, y, OS_BLACK); px(R - 21, y, OS_BLACK); }
    if(mf == 1) bar(48, y0, 70, FR_H - 1, OS_BLACK);
    if(mf == 2 && !medit) bar(70, y0 + 1, R - 49, FR_H - 1, OS_BLACK);
    if(mf == 3) bar(R - 48, y0 + 1, R - 22, FR_H - 1, OS_BLACK);
    if(mf == 4) {
        bar(R - 20, y0 + 1, R, FR_H - 1, OS_BLACK);
        for(int r = 0; r < 4; r++) for(int x = R - (r == 0 ? 3 : r == 1 ? 1 : 0); x <= R; x++) if(r < 3) px(x, y0 + 1 + r, OS_WHITE);
    }
    bits16(55, y0 + 11, caret, 6, mf == 1 ? OS_WHITE : OS_BLACK);
    bits16(R - 15, y0 + 11, caret, 6, mf == 4 ? OS_WHITE : OS_BLACK);
    bits32(R - 44, y0 + 4, m_shut(s, ns, m) ? lock_shut : lock_open, 21, 19, mf == 3 ? OS_WHITE : OS_BLACK);
    if(medit) {
        char pre[32];
        memcpy(pre, mtx, mcur); pre[mcur] = 0;
        int from = 0;               /* what fits, the cursor in it */
        while(box_w(pre + from) > R - 49 - 72 - 4) from += tok_len(pre + from);
        int x = 72 + (mcur > from ? box_w(pre + from) : 0), X = 72;
        for(int i = from; mtx[i] && X < R - 49 - 16; ) {        /* (cgemu) an expression's brackets blue while it is typed */
            char tk[4] = "", ts[8];
            int l = tok_len(mtx + i);
            memcpy(tk, mtx + i, l); tk[l] = 0;
            X = put(X, y0 + 4, OSF_MATH, m == M_EXPR && (tk[0] == '(' || tk[0] == ')') ? BLUE : OS_BLACK, box_text(tk, ts, sizeof ts));
            i += l;
        }
        char next[4] = "", nt[8];
        memcpy(next, mtx + mcur, mtx[mcur] ? tok_len(mtx + mcur) : 0);
        if(!in_popup) typed_cursor(x, y0 + 4, *next ? os_text_width(OSF_MATH, box_text(next, nt, sizeof nt)) : 18);
    }
    else {
        char t[96];
        if(m && m_text(s, ns, m, t)) {
            neg_sign(t, m);
            if(m == M_EXPR) { char raw[32]; snprintf(raw, sizeof raw, "%s", t); box_text(raw, t, sizeof t); }
            while(os_text_width(OSF_MATH, t) > R - 49 - 72) t[strlen(t) - 1] = 0;
            int xe = put(72, y0 + 4, OSF_MATH, mf == 2 ? YELLOW : BLUE, t);
            if(os_extras && m_exact(s, ns, m, t)) {         /* + : its exact form at the right, when there is room */
                int w = os_text_width(OSF_MENU, t);
                if(xe + 8 <= R - 55 - w) put(R - 55 - w, y0 + 7, OSF_MENU, mf == 2 ? OS_WHITE : OS_BLACK, t);
            }
        }
    }
    /* in a theme: the box is on the drawing's page (no tab bar), its black part a black page */
    theme_no_tabbar();
    if(mf == 1) theme_black_page(FR_X + 48, FR_Y + y0, FR_X + 70, FR_Y + FR_H - 1);
    if(mf == 2 && !medit) theme_black_page(FR_X + 70, FR_Y + y0 + 1, FR_X + R - 49, FR_Y + FR_H - 1);
    if(mf == 3) theme_black_page(FR_X + R - 48, FR_Y + y0 + 1, FR_X + R - 22, FR_Y + FR_H - 1);
    if(mf == 4) theme_black_page(FR_X + R - 20, FR_Y + y0 + 1, FR_X + R, FR_Y + FR_H - 1);
    if(mpal >= 0 && nk) kind_palette(k, nk, mpal);
    if(mmenu >= 0) {
        static int16_t const e[4][2] = { { 380, 189 }, { 381, 189 }, { 382, 190 }, { 383, 191 } };      /* (cgemu) the corner under it */
        mmenu_draw();
        for(int i = 0; i < 4 && !theme_cur; i++) px(at_right(e[i][0]), at_bottom(e[i][1]), OS_BLACK);
    }
}

/* a typed value: the figure moves to fit it, and the value is locked (cgemu: EXE shuts the lock) */
static bool two_nums(char const *t, double *v, double *w)
{
    char a[32];
    char const *c = strchr(t, ',');
    if(!c || c - t >= 31) return false;
    memcpy(a, t, c - t); a[c - t] = 0;
    return ev_value(a, v) && ev_value(c + 1, w);
}
/* point b moved along from point a to be l away */
static bool set_dist(int a, int b, double l)
{
    gob_t const *A = &G->o[a];
    if(!free_pt(b)) { if(!free_pt(a)) return false; int t = a; a = b; b = t; A = &G->o[a]; }
    gob_t *B = &G->o[b];
    double d = dist(A->x, A->y, B->x, B->y), ux = d > 0 ? (B->x - A->x) / d : 1, uy = d > 0 ? (B->y - A->y) / d : 0;
    B->t = A->x + ux * l; B->u = A->y + uy * l;
    return true;
}
static bool set_dir(int a, int b, double ang, double l)
{
    if(!free_pt(b)) return false;
    gob_t const *A = &G->o[a];
    G->o[b].t = A->x + l * cos(ang); G->o[b].u = A->y + l * sin(ang);
    return true;
}
/* (cgemu) a length typed with nothing else locked: the whole drawing grows about (0, 0) and the view
   with it, so the screen stays as it was (BC 1.34164078 set to 2: A (0, 2.4) is (0, 3.5777)) */
static bool scale_all(int sel, double f)
{
    if(!(f > 0) || !isfinite(f)) return false;
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        if(o->k == GK_LOCK && o->a != sel && o->mk != M_ANGLE && o->mk != M_SLOPE) return false;
        if(o->k == GK_FUNC) return false;
    }
    for(int i = 0; i < G->n; i++) {
        gob_t *o = &G->o[i];
        if(o->k == GK_PT || o->k == GK_TEXT) { o->t *= f; o->u *= f; }
        else if(o->k == GK_XF && o->n == XF_TRV) { o->t *= f; o->u *= f; }
    }
    vcx *= f; vcy *= f; vs /= f;
    return true;
}

static void m_set(int *s, int ns, int m, char const *t)
{
    double v = 0, w = 0;
    bool two = m == M_XY || m == M_VEC;
    if(m == M_LABEL || m == M_TEXT || m == M_EXPR || m == M_EQN || m == M_ON || m == M_CONG) return;
    if(two ? !two_nums(t, &v, &w) : !ev_value(t, &v)) { popup_message("Syntax ERROR", NULL, NULL); return; }
    gob_t *o = &G->o[s[0]];
    remember();
    bool ok = false;
    double vr = angle_unit() ? v : v * M_PI / 180;
    switch(m) {
    case M_XY: if(o->k == GK_PT) { o->t = v; o->u = w; ok = true; } break;
    case M_VEC: ok = set_dir(o->a, o->b, atan2(w, v), hypot(v, w)); break;
    case M_LEN:
        if(ns == 1 && seg_like(o->k)) ok = v > 0 && (scale_all(s[0], v / dist(o->x, o->y, o->x2, o->y2)) || set_dist(o->a, o->b, v));
        else if(ns == 2 && pt_kind(o->k) && pt_kind(G->o[s[1]].k))
            ok = v > 0 && (scale_all(-1, v / dist(o->x, o->y, G->o[s[1]].x, G->o[s[1]].y)) || set_dist(s[0], s[1], v));
        break;
    case M_PERIM:
        if(o->k == GK_POLY) ok = v > 0 && scale_all(s[0], v / poly_perim(o));
        break;
    case M_SLOPE:
        if(ns == 1 && ln_kind(o->k) && o->a >= 0 && o->b >= 0 && o->k <= GK_VEC) {
            double l = dist(o->x, o->y, o->x2, o->y2), a = atan(v);
            if(o->x2 < o->x) a += M_PI;
            ok = set_dir(o->a, o->b, a, l);
        }
        break;
    case M_RAD: case M_CIRC: case M_AREA:
        if(ns == 1 && rd_kind(o->k)) {
            double r = m == M_RAD ? v : m == M_CIRC ? v / (2 * M_PI) : sqrt(v / M_PI);
            if(o->k == GK_CIRC && v > 0 && o->r > 0 && scale_all(s[0], r / o->r)) ok = true;
            else if(v > 0 && (o->k == GK_CIRC || o->k == GK_ARC)) ok = set_dist(o->a, o->b, r);
        }
        else if(o->k == GK_POLY && m == M_AREA && v > 0 && scale_all(s[0], sqrt(v / poly_area(o)))) ok = true;
        else if(o->k == GK_POLY && m == M_AREA && v > 0) {
            /* every corner from the centre by the same factor */
            double f = sqrt(v / poly_area(o)), cx = 0, cy = 0;
            for(int j = 0; j < o->n; j++) { cx += G->o[G->v[o->a + j]].x / o->n; cy += G->o[G->v[o->a + j]].y / o->n; }
            ok = true;
            for(int j = 0; j < o->n; j++) if(!free_pt(G->v[o->a + j])) ok = false;
            if(ok) for(int j = 0; j < o->n; j++) {
                gob_t *p = &G->o[G->v[o->a + j]];
                p->t = cx + (p->x - cx) * f; p->u = cy + (p->y - cy) * f;
            }
        }
        break;
    case M_ANGLE: case M_SUPP:
        if(ns == 2 && seg_like(o->k) && seg_like(G->o[s[1]].k)) {
            /* the second turns round the end it shares with the first */
            gob_t const *p = &G->o[s[1]];
            int at = p->a == o->a || p->a == o->b ? p->a : p->b == o->a || p->b == o->b ? p->b : -1;
            if(at < 0) break;
            int far = at == p->a ? p->b : p->a, mine = at == o->a ? o->b : o->a;
            gob_t const *V = &G->o[at], *M = &G->o[mine], *F = &G->o[far];
            double t = m == M_SUPP ? M_PI - vr : vr, a0 = atan2(M->y - V->y, M->x - V->x);
            double now = atan2(F->y - V->y, F->x - V->x) - a0;
            while(now > M_PI) now -= 2 * M_PI;
            while(now < -M_PI) now += 2 * M_PI;
            ok = set_dir(at, far, a0 + (now < 0 ? -t : t), dist(V->x, V->y, F->x, F->y));
        }
        break;
    }
    if(!ok) { if(U) memcpy(G, U, sizeof *G); popup_message("Condition ERROR", NULL, NULL); return; }
    eval_once();
    lock_shut_at(s, ns, m);
    eval_all();
    if(lock_off > 1e-6) { if(U) memcpy(G, U, sizeof *G); popup_message("Condition ERROR", NULL, NULL); }      /* (against another lock) */
}

static char key_char(int k)
{
    static char const d[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for(int i = 0; i < 10; i++) if(k == d[i]) return '0' + i;
    switch(k) {
    case K_DOT: return '.';
    case K_MINUS: return '-';
    case K_PLUS: return '+';
    case K_MUL: return '*';
    case K_DIV: return '/';
    case K_EXP10: return 'E';
    case K_COMMA: return ',';
    case K_LPAR: return '(';
    case K_RPAR: return ')';
    }
    return 0;
}

static void canvas_key(int k);
/* Option > Expression (cgemu): "EXPR=" at the pointer, selected, and its line in the box to type in */
static void add_expr(void)
{
    int j = new_str();
    if(j < 0) { need("Memory ERROR", NULL); return; }
    remember();
    G->s[j][0] = 0;
    int i = add(GK_EXPR, -1, -1, j, s2wx(mx), s2wy(my));
    if(i < 0) return;
    G->o[i].id = ++G->ids;
    deselect_all(); select_one(i, true);
    mbox = mraise = medit = true; mfocus = 2; mpal = mmenu = -1;
    mtx[0] = 0; mcur = 0;
}
static bool k_shift;
static char const *expr_token(int k)
{
    static char one[2];
    if(k_shift) return k == K_7 ? "\xE6\x4F" : k == K_SQUARE ? "log(" : k == K_EXP ? "ln(" : k == K_SIN ? "sin\xE5\xCA(" :
        k == K_COS ? "cos\xE5\xCA(" : k == K_TAN ? "tan\xE5\xCA(" : NULL;
    switch(k) {
    case K_MUL: return "\xA9";
    case K_DIV: case K_FRAC: return "\xB9";
    case K_SIN: return "sin(";
    case K_COS: return "cos(";
    case K_TAN: return "tan(";
    case K_SQRT: return "\x86(";
    case K_SQUARE: return "\xE5\xC2";
    case K_POW: return "^";
    case K_EXP10: return "\x0F";
    }
    one[0] = key_char(k); one[1] = 0;
    return one[0] ? one : NULL;
}
static void expr_type(char const *t)
{
    int n = strlen(mtx), l = strlen(t);
    if(n + l > 30) return;
    memmove(mtx + mcur + l, mtx + mcur, n - mcur + 1);
    memcpy(mtx + mcur, t, l);
    mcur += l;
}
/* a key while an expression is typed */
static void expr_key(gob_t *o, int k)
{
    if(k == K_SHIFT) { k_shift = !k_shift; return; }
    char const *t = expr_token(k);
    k_shift = false;
    int n = strlen(mtx), b = 0;
    while(b + tok_len(mtx + b) < mcur) b += tok_len(mtx + b);       /* the character before the cursor */
    if(k == K_CATALOG) {
        static popitem_t const at[1] = { { "@", NULL, 0 } };
        popup_whole_frame = true; popup_bar_end = 346;
        int r = popup_list("Catalog", at, 1, 0, behind);
        popup_whole_frame = false; popup_bar_end = 0;
        if(r == 0) expr_type("@");
        else if(popup_exit_key == K_HOME) go_home = true;
    }
    else if(t) expr_type(t);
    else if((k == K_PLUS || k == K_MINUS) && !t) return;
    else if(k == K_DEL && mcur > 0) { memmove(mtx + b, mtx + mcur, n - mcur + 1); mcur = b; }
    else if(k == K_LEFT && mcur > 0) mcur = b;
    else if(k == K_RIGHT && mcur < n) mcur += tok_len(mtx + mcur);
    else if(k == K_AC) { mtx[0] = 0; mcur = 0; }
    else if(k == K_BACK) medit = false;
    else if(k == K_HOME) { medit = false; go_home = true; }
    else if(k == K_EXE || k == K_OK) {
        double v;
        int r = mtx[0] ? expr_try(o, mtx, &v, 0) : 1;
        if(r != 1) {
            popup_message(r < 0 ? "Invalid Measurement" : ev_value_err == EV_SYNTAX ? "Syntax ERROR" : "Math ERROR", NULL, behind);
            return;
        }
        remember();
        exp_brackets(mtx, sizeof mtx);
        strcpy(G->s[o->c], mtx);
        medit = false;
    }
}
/* a key while the measurement box has the keys (cgemu) */
static void mbox_key(int k)
{
    int s[MSEL], ns, kk[8], nk, ki, m = m_now(s, &ns, kk, &nk, &ki);
    if(os_extras && b_measure_key(k)) return;
    if(mmenu >= 0) {
        int n = mmenu_n();
        if(k == K_UP) mmenu = list_step(k, mmenu, n);
        else if(k == K_DOWN) mmenu = list_step(k, mmenu, n);
        else if(k == K_OK || k == K_EXE) { int i = mmenu; mmenu = -1; mmenu_pick(s, ns, m, i); }
        else if(k == K_BACK || k == K_AC) mmenu = -1;
        return;
    }
    if(mpal >= 0) {
        /* (cgemu, V101GEOM3) all round: RIGHT from the last to the first, UP from the top row to the bottom one */
        if(k == K_LEFT) mpal = (mpal + nk - 1) % nk;
        else if(k == K_RIGHT) mpal = (mpal + 1) % nk;
        else if(k == K_UP) { if(mpal >= 3) mpal -= 3; else while(mpal + 3 < nk) mpal += 3; }
        else if(k == K_DOWN) { if(mpal + 3 < nk) mpal += 3; else mpal %= 3; }
        else if(k == K_OK || k == K_EXE) { mkind = mpal; mpal = -1; }
        else if(k == K_BACK) mpal = -1;
        return;
    }
    char c = key_char(k);
    int n = strlen(mtx);
    if(medit && m == M_EXPR) { expr_key(&G->o[s[0]], k); return; }
    if(medit) {
        if(c && n < 30) { memmove(mtx + mcur + 1, mtx + mcur, n - mcur + 1); mtx[mcur++] = c; }
        else if(k == K_DEL && mcur > 0) { memmove(mtx + mcur - 1, mtx + mcur, n - mcur + 1); mcur--; }
        else if(k == K_LEFT && mcur > 0) mcur--;
        else if(k == K_RIGHT && mcur < n) mcur++;
        else if(k == K_AC) { mtx[0] = 0; mcur = 0; }
        else if(k == K_EXE || k == K_OK) { medit = false; m_set(s, ns, m, mtx); }
        else if(k == K_BACK || k == K_UP) medit = false;
        return;
    }
    if((m == M_LABEL || m == M_TEXT) && mfocus == 2 && (c || k == K_OK || k == K_EXE)) { edit_label(&G->o[s[0]]); qlev = 2; return; }
    if(m == M_EXPR && (expr_token(k) || k == K_CATALOG)) { medit = true; mfocus = 2; mtx[0] = 0; mcur = 0; expr_key(&G->o[s[0]], k); return; }
    if(c && m && m != M_LABEL && m != M_TEXT) { medit = true; mfocus = 2; mtx[0] = c; mtx[1] = 0; mcur = 1; return; }
    if(k == K_UP && mfocus == 1) { if(nk) mpal = ki; }         /* (cgemu, V101GEOM3) up from a "^" opens it, down does nothing */
    else if(k == K_UP && mfocus == 4) { mm_can = m_can(s, ns, m) || m_shut(s, ns, m); mmenu = mmenu_n() - 1 - (mm_can && m_locked(s, ns, m)); }
    else if(k == K_UP || k == K_BACK) { mfocus = 0; mdeg = k == K_UP; if(my > at_bottom(186)) my = at_bottom(164); if(k == K_BACK) { qlev = 2; if(m == M_EXPR) hv_off = true; } }
    else if(k == K_LEFT) mfocus = mfocus == 1 ? 4 : mfocus - 1;
    else if(k == K_RIGHT) mfocus = mfocus == 4 ? 1 : mfocus + 1;
    else if(k == K_VARIABLE) mfocus = 2;
    else if(k == K_OK || k == K_EXE) {
        if(mfocus == 1 && nk) mpal = ki;
        else if(mfocus == 2 && m) { medit = true; if(!m_text(s, ns, m, mtx)) mtx[0] = 0; mcur = 0; }
        else if(mfocus == 4) { mm_can = m_can(s, ns, m) || m_shut(s, ns, m); mmenu = mmenu_n() - 1 - (mm_can && m_locked(s, ns, m)); }
        else if(mfocus == 3 && m) {
            if(!m_can(s, ns, m)) return;
            remember();
            if(m_locked(s, ns, m)) lock_put_off(s, ns, m);
            else lock_shut_at(s, ns, m);
        }
    }
    else if(k == K_TOOLS || k == K_SETTINGS || k == K_HOME) canvas_key(k);
}

#include "geom_box.inc"

//--- Keys ------------------------------------------------------------------------------------------

static void move_ptr(int dx, int dy)
{
    int held = key_held_ms(), step = held ? 12 : 3;
    mx += dx * step; my += dy * step;
    if(mx < 0) mx = 0;
    if(mx > FR_W - 2) mx = FR_W - 2;
    if(my < TOP + 1) my = TOP + 1;
    if(my > (mbox ? at_bottom(186) : BOT - 2)) my = mbox ? at_bottom(186) : BOT - 2;      /* (cgemu) not under the box */
}

/* XTT, Grasp (cgemu): the selection (or what is under the pointer) follows the pointer, a box round it
   showing where it goes, until OK; with nothing there the whole drawing moves (Pan) */
static void grasp_box(int *x0, int *y0, int *x1, int *y1)
{
    *x0 = *y0 = 30000; *x1 = *y1 = -30000;
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        if(!(o->fl & F_SEL) || (o->fl & (F_HIDE | F_BAD))) continue;
        double xs[2] = { o->x, o->x2 }, ys[2] = { o->y, o->y2 }, r = rd_kind(o->k) ? o->r : 0;
        int m = ln_kind(o->k) ? 2 : 1;
        if(txt_kind(o->k)) {
            char s[160];
            int X, Y, w = txt_box(o, s, &X, &Y);
            *x0 = imin(*x0, X); *x1 = imax(*x1, X + w - 4); *y0 = imin(*y0, Y - 1); *y1 = imax(*y1, Y + TXT_H - 4);
            continue;
        }
        if(o->k == GK_POLY || o->k == GK_FUNC || o->k == GK_ANG) continue;
        for(int k = 0; k < m; k++) {
            int X, Y, R = pt_kind(o->k) ? 3 : ifl(r * vs + .5);
            spt_xy(xs[k], ys[k], &X, &Y);
            if(X - R < *x0) *x0 = X - R;
            if(X + R > *x1) *x1 = X + R;
            if(Y - R < *y0) *y0 = Y - R;
            if(Y + R > *y1) *y1 = Y + R;
        }
    }
}

/* the free points (and texts) a selection moves: marked F_DEAD for the moment (put back by the caller) */
static void grasp_mark(int i)
{
    gob_t *o = &G->o[i];
    if(o->fl & F_DEAD) return;
    if(o->k == GK_ANG || (o->fl & F_LOCK)) return;
    if(o->k == GK_PT || txt_kind(o->k) || o->k == GK_ON) { o->fl |= F_DEAD; return; }
    if(o->k == GK_POLY) { for(int j = 0; j < o->n; j++) grasp_mark(G->v[o->a + j]); return; }
    if(o->a >= 0) grasp_mark(o->a);
    if(o->b >= 0 && o->k != GK_XPT) grasp_mark(o->b);
    if(o->c >= 0 && (o->k == GK_ARC || o->k == GK_ABIS)) grasp_mark(o->c);
}

static void grasp_done(void)
{
    double dx = (mx - gx0) / vs, dy = -(my - gy0) / vs;
    if(dx || dy) {
        remember();
        for(int i = 0; i < G->n; i++) if(G->o[i].fl & F_SEL) grasp_mark(i);
        for(int i = 0; i < G->n; i++) {
            gob_t *o = &G->o[i];
            K->held[i] = (o->fl & F_DEAD) != 0;
            if(!K->held[i]) continue;
            o->fl &= ~F_DEAD;
            if(o->k == GK_ON) o->t = on_t(&G->o[o->a], o->x + dx, o->y + dy);
            else { o->t += dx; o->u += dy; }
        }
        eval_all();
        memset(K->held, 0, sizeof K->held);
        if(lock_off > 1e-6 && U) memcpy(G, U, sizeof *G);       /* the locks cannot all hold there: nothing moves */
    }
    grasp = false;
    qlev = 2;
}

static void ok_key(void)
{
    if(grasp) { if(!gpan) grasp_done(); grasp = false; return; }
    if(tool == T_ATT) {
        remember();
        int j = add(GK_ANG, att.a, att.b, -1, 0, 0);
        if(j >= 0) { G->o[j].n = att.n; G->o[j].id = ++G->ids; }
        eval_all();
        set_tool(T_NONE);
        qlev = 2;
        return;
    }
    if(tool && tool_points(tool)) { tool_ok(); return; }
    int i = under(false);
    if(tool == T_ZBOX) {
        if(!npick) { pkx[0] = s2wx(mx); pky[0] = s2wy(my); pick[0] = -1; npick = 1; return; }
        int ax, ay, bx, by;
        zoom_box(&ax, &ay, &bx, &by);
        double w = abs(bx - ax), h = abs(by - ay);
        if(w >= 2 && h >= 2) {
            double cx = s2wx((bx + ax) / 2.0), cy = s2wy((by + ay) / 2.0);
            vs *= fmin(FR_W / w, (FR_H - TOP) / h);
            vcx = cx - (FR_W / 2.0 - OX) / vs; vcy = cy + (TOP + (FR_H - TOP) / 2.0 - OY) / vs;
        }
        set_tool(T_NONE);
        return;
    }
    if(tool == T_PAN) { gpan = grasp = true; gx0 = mx; gy0 = my; return; }
    if(tool == T_TAN) {
        if(i < 0 || !rd_kind(G->o[i].k)) return;
        remember();
        int p = add(GK_ON, i, -1, -1, on_t(&G->o[i], s2wx(mx), s2wy(my)), 0);
        if(p >= 0) add(GK_TAN, i, p, -1, 0, 0);
        eval_all();
        set_tool(T_NONE);
        qlev = 2;
        return;
    }
    if(tool == T_REFL || tool == T_TRS) {
        if(i < 0 || (tool == T_REFL ? !ln_kind(G->o[i].k) : G->o[i].k != GK_VEC)) return;
        remember();
        transform(tool, i, 0, 0);
        set_tool(T_NONE);
        return;
    }
    if(tool == T_ROT || tool == T_DIL || tool == T_PREF) {
        double a = 0;
        int t = tool;
        set_tool(T_NONE);
        if(t == T_ROT && !ask_value("Rotation", "Angle:", &a, 0, 1e99, false)) return;
        if(t == T_DIL && !ask_value("Dilation", "Scale:", &a, 0.1, 10, false)) return;
        if(t == T_ROT && !angle_unit()) a = a * M_PI / 180;
        remember();
        int c = i >= 0 && pt_kind(G->o[i].k) ? i : add(GK_PT, -1, -1, -1, s2wx(mx), s2wy(my));
        eval_all();
        transform(t, c, a, 0);
        set_tool(T_NONE);
        return;
    }
    if(i >= 0) { select_one(i, !(G->o[i].fl & F_SEL)); qlev = 0; }     /* (cgemu: not lit under the pointer until it moves) */
}

static void scroll(int dx, int dy) { vcx += dx * 30 / vs; vcy -= dy * 30 / vs; }

static bool ac_once;
static void canvas_key(int k)
{
    msg[0] = 0;
    bool ac = false;
    int dx = k == K_LEFT ? -1 : k == K_RIGHT ? 1 : 0, dy = k == K_UP ? -1 : k == K_DOWN ? 1 : 0;
    if(dx || dy) {
        if(!grasp) qlev = 2;
        if(tool == T_ATT) { att.n = (att.n + (dx > 0 || dy < 0 ? 1 : 3)) & 3; return; }
        if(tool == T_SCROLL) { scroll(dx, dy); return; }
        int ox = mx, oy = my;
        move_ptr(dx, dy);
        if(grasp && gpan) { vcx -= (mx - ox) / vs; vcy += (my - oy) / vs; }
        return;
    }
    if(grasp && k != K_OK && k != K_EXE) { if(k == K_BACK || k == K_AC) grasp = false; return; }
    switch(k) {
    case K_OK: case K_EXE: ok_key(); break;
    case K_BACK: if(tool == T_ATT || (!tool && !npick)) qlev = 2;      /* (cgemu: what is under the pointer lights again) */
        if(npick) npick = 0; else set_tool(T_NONE); break;
    case K_AC:
        /* (manual) AC takes the tool away, else the selection; twice with nothing selected: Clear All */
        if(tool || npick) set_tool(T_NONE);
        else { int s[1]; if(sel_list(s, 1)) deselect_all(); else if(ac_once && G->n) { if(ask_ok("Clear All?")) clear_all(); } else ac = true; }
        break;
    case K_XTT: {
        int s[1];
        if(tool) break;
        qlev = 0;
        gpan = false;
        if(!sel_list(s, 1)) { if(hv >= 0) select_one(hv, true); else gpan = true; }
        grasp = true; gx0 = mx; gy0 = my;
        break;
    }
    case K_DEL: delete_sel(); break;
    case K_ALPHA: os_alpha_off(); if(tool) set_tool(T_NONE); select_figure(); qlev = 0; break;
    case K_MUL: case K_UNDO: case K_REDO: undo(); break;
    case K_PLUS: case K_MINUS: {
        double was = vs;
        zoom(k == K_PLUS ? 2 : 0.5, MIDX, MIDY);
        if(vs != was) key_hold_on();            /* V200HOLD */
        break;
    }
    case K_FORMAT: zoom_fit(); break;
    case K_DOT: set_tool(T_SCROLL); break;
    case K_0: key_help(); break;
    case K_VARIABLE: if(os_extras) { b_open(); break; } mbox = true; mfocus = 2; mraise = true; break;
    case K_TOOLS: tools_q = 0; tools_menu(); qlev = unlit ? 0 : 2; unlit = false; break;
    case K_SETTINGS: settings(); qlev = 2; break;
    case K_HOME: go_home = true; break;
    default:
        if(k >= K_1 && k <= K_9) {
            static int8_t const col[9] = { 0, 1, 2, 0, 1, 2, 0, 1, 2 }, row[9] = { 2, 2, 2, 1, 1, 1, 0, 0, 0 };
            int d = k == K_1 ? 0 : k == K_2 ? 1 : k == K_3 ? 2 : k == K_4 ? 3 : k == K_5 ? 4 : k == K_6 ? 5 : k == K_7 ? 6 : k == K_8 ? 7 : 8;
            /* cgemu: the pointer's tip at x 66, 191, 316 and y 60, 120, 180 (rows 7-9, 4-6, 1-3) */
            mx = (66 + 125 * col[d]) * FR_W / 384; my = 60 * (1 + row[d]) * FR_H / 216;
        }
        break;
    }
    ac_once = ac;
}

//--- Saved state (CG100P.VAR) ---------------------------------------------------------------------------

#define GEOM_STATE 5             /* 5: + the files in Main Memory (V101GEOM3); 4: + pasted measurements, expressions, attached angles, names (V101GEOM3); 2: Properties' layer, texts and functions, the box's raise (V110GEOM); 3: + Animate (V101GEOM2) */
/* the figure and its view (sel: what is selected too, as a file of the OS's keeps it) */
static void fig_pack(vpack_t *wp, bool sel)
{
#define w (*wp)
    vp_d(&w, vcx); vp_d(&w, vcy); vp_d(&w, vs);
    vp_u16(&w, mx); vp_u16(&w, my);
    vp_u8(&w, mbox | mfocus << 1 | mraise << 4);
    vp_u16(&w, G->n); vp_u16(&w, G->nv); vp_u16(&w, G->nlab); vp_u16(&w, G->ids);
    for(int i = 0; i < G->n; i++) {
        gob_t const *o = &G->o[i];
        uint8_t b[5] = { o->k, sel ? o->fl : o->fl & ~F_SEL, o->n, o->mk, (uint8_t)(o->z + 1) };
        vp_bytes(&w, b, 5);
        vp_u16(&w, o->a + 1); vp_u16(&w, o->b + 1); vp_u16(&w, o->c + 1); vp_u16(&w, o->lab);
        vp_d(&w, o->t); vp_d(&w, o->u);
        vp_u8(&w, o->nf); vp_u8(&w, o->ls); vp_u16(&w, o->id);
    }
    for(int i = 0; i < G->nv; i++) vp_u16(&w, G->v[i]);
    for(int i = 0; i < SMAX; i++) { int l = strnlen(G->s[i], GSTR - 1); vp_u8(&w, l); vp_bytes(&w, (uint8_t const *)G->s[i], l); }
    ganims_t const *A = &G->A;
    uint8_t h[5] = { A->na, A->ntr, A->ncol, A->times, A->steps };
    vp_bytes(&w, h, 5);
    for(int i = 0; i < A->na; i++) { vp_u16(&w, A->a[i].p); vp_u16(&w, A->a[i].c); vp_d(&w, A->a[i].t0); vp_d(&w, A->a[i].t1); }
    for(int i = 0; i < A->ntr; i++) vp_u16(&w, A->tr[i]);
    for(int i = 0; i < A->ncol; i++) {
        gcol_t const *c = &A->col[i];
        uint8_t b[4] = { c->ns, c->m, c->j, c->rad };
        vp_bytes(&w, b, 4);
        for(int j = 0; j < 3; j++) vp_u16(&w, c->s[j] + 1);
    }
#undef w
}
static bool fig_read(vread_t *r, int ver, gfig_t *Fp, double *cx, double *cy, double *s, int *x, int *y, int *mb);
static bool geom_load(void);
static void geom_pack(void);
static bool opened;             /* Geometry has been open since CG100+ started */
static int image_size;          /* the drawing's size as the Memory app shows it (0: not worked out) */
#include "geom_file.h"

static void geom_pack(void)
{
    vpack_t w;
    vp_begin(&w, GEOM_STATE);
    fig_pack(&w, false);
    vp_u8(&w, ngfs);
    for(int i = 0; i < ngfs; i++) { vp_text(&w, gfs[i].name); vp_i32(&w, gfs[i].size); vp_i32(&w, gfs[i].n); vp_bytes(&w, gfs[i].blob, gfs[i].n); }
    vp_end(&w, VA_APP_GEOM);
}

/* (into a scratch figure on the heap, checked, then over G: a static one was 16 KB of the giac build's 512 KiB) */
static void geom_unpack(void)
{
    gfig_t *F = malloc(sizeof *F);
    double cx, cy, s;
    int x, y, mb;
    if(!F) return;
    vread_t r;
    int ver = GEOM_STATE;
    while(!vr_begin(&r, VA_APP_GEOM, ver)) if(--ver < 2) { free(F); return; }
    bool ok = fig_read(&r, ver, F, &cx, &cy, &s, &x, &y, &mb);
    if(ok && ver >= 5) {
        int nf = vr_u8(&r);
        if(nf > GFILES || (nf && !(gfs = malloc(GFILES * sizeof *gfs)))) ok = false;
        for(; ok && nf; nf--) {
            gfile_t *f = &gfs[ngfs];
            vr_text(&r, f->name, sizeof f->name);
            f->size = vr_i32(&r); f->n = vr_i32(&r);
            if(f->n > r.n || !(f->blob = malloc(f->n + 1))) { ok = false; break; }
            if(!vr_bytes(&r, f->blob, f->n)) { free(f->blob); ok = false; break; }
            ngfs++;
        }
    }
    if(ok && vr_done(&r)) {
        memcpy(G, F, sizeof *F);
        vcx = cx; vcy = cy; vs = s; mx = x; my = y;
        mbox = mb & 1; mfocus = (mb >> 1 & 7) % 5; mraise = mbox && (mb & 16);
    }
    free(F);
}
static bool fig_read(vread_t *rp, int ver, gfig_t *Fp, double *cx, double *cy, double *s, int *x, int *y, int *mb)
{
#define F (*Fp)
#define r (*rp)
    *cx = vr_d(&r); *cy = vr_d(&r); *s = vr_d(&r);
    *x = vr_u16(&r); *y = vr_u16(&r);
    *mb = vr_u8(&r);
    int n = vr_u16(&r), nv = vr_u16(&r), nl = vr_u16(&r), ids = ver >= 4 ? vr_u16(&r) : 0;
    if(n > GMAX || nv > VMAX || !(*s > 0)) return false;
    memset(&F, 0, sizeof F);
    F.n = n; F.nv = nv; F.nlab = nl; F.ids = ids;
    for(int i = 0; i < n; i++) {
        gob_t *o = &F.o[i];
        uint8_t b[5];
        vr_bytes(&r, b, 5);
        o->k = b[0]; o->fl = b[1]; o->n = b[2]; o->mk = b[3]; o->z = (int8_t)(b[4] > 2 ? 0 : b[4] - 1);
        o->a = vr_u16(&r) - 1; o->b = vr_u16(&r) - 1; o->c = vr_u16(&r) - 1; o->lab = vr_u16(&r);
        o->t = vr_d(&r); o->u = vr_d(&r);
        if(ver >= 4) { o->nf = vr_u8(&r); o->ls = vr_u8(&r); o->id = vr_u16(&r); }
        if(o->nf > 12 || o->ls > SMAX || (str_kind(o->k) && (o->c < 0 || o->c >= SMAX))) return false;
        if((o->k == GK_MEAS && (o->a < 0 || o->c >= i || (o->mk >= M_LABEL && o->mk != M_SUPP))) || (o->k == GK_ANG && (o->a < 0 || o->b < 0 || o->n > 3))) return false;
        if(o->k >= GK_NK || o->a >= (o->k == GK_POLY ? nv : i) || o->b >= i || (o->k == GK_LOCK && o->a < 0)) return false;
    }
    /* before V101GEOM3 a lock was a mark on the line or circle itself */
    for(int i = 0; i < n && ver < 5; i++) {
        gob_t *o = &F.o[i];
        if(!(o->fl & F_LOCK)) continue;
        bool rd = o->k == GK_CIRC && (o->mk == M_RAD || o->mk == M_CIRC || o->mk == M_AREA);
        if(o->k == GK_PT && o->mk == M_XY) continue;
        o->fl &= ~F_LOCK;
        if((rd || (seg_like(o->k) && o->mk == M_LEN)) && o->t > 0 && F.n < GMAX)
            F.o[F.n++] = (gob_t){ .k = GK_LOCK, .fl = F_HIDE, .mk = rd ? M_RAD : M_LEN, .a = i, .b = -1, .c = -1, .t = o->t };
    }
    for(int i = 0; i < nv; i++) { F.v[i] = vr_u16(&r); if(F.v[i] >= n) return false; }
    for(int i = 0; i < (ver >= 4 ? SMAX : 16); i++) { int l = vr_u8(&r); if(l >= GSTR) return false; vr_bytes(&r, (uint8_t *)F.s[i], l); F.s[i][l] = 0; }
    if(ver >= 3) {
        ganims_t *A = &F.A;
        uint8_t h[5];
        vr_bytes(&r, h, 5);
        if(h[0] > AMAX || h[1] > TRMAX || h[2] > TCMAX) return false;
        A->na = h[0]; A->ntr = h[1]; A->ncol = h[2]; A->times = h[3]; A->steps = h[4];
        for(int i = 0; i < A->na; i++) {
            A->a[i].p = vr_u16(&r); A->a[i].c = vr_u16(&r); A->a[i].t0 = vr_d(&r); A->a[i].t1 = vr_d(&r);
            if(A->a[i].p >= n || A->a[i].c >= n) return false;
        }
        for(int i = 0; i < A->ntr; i++) if((A->tr[i] = vr_u16(&r)) >= n) return false;
        for(int i = 0; i < A->ncol; i++) {
            gcol_t *c = &A->col[i];
            uint8_t b[4];
            vr_bytes(&r, b, 4);
            c->ns = b[0]; c->m = b[1]; c->j = b[2]; c->rad = b[3];
            for(int j = 0; j < 3; j++) { c->s[j] = vr_u16(&r) - 1; if(c->s[j] >= n) return false; }
            if(c->ns > 3 || c->j > 1) return false;
        }
    }
    return !r.bad;
#undef F
#undef r
}

static bool inited;
static bool geom_load(void)     /* the drawing and the files, the first time (false: no memory) */
{
    vars_init();
    if(!G) G = malloc(sizeof *G);
    if(!K) K = calloc(1, sizeof *K);
    if(!K) return false;
    if(G && !inited) { memset(G, 0, sizeof *G); inited = true; geom_unpack(); eval_all(); }
    return G != NULL;
}

/* V110GEOM: Geometry's pictures are unpacked when it first opens (packed_assets.c; the sim has them) */
__attribute__((weak)) int assets_unpack_lazy(void) { return 1; }

/* V101GEOM3's blink, a second each. V200POWER: the whole screen was drawn and sent every second; now it is drawn once
   more, and the box where the two pictures differ goes back and forth. A key, or -1: no room for that, draw again */
static int blink_wait(void)
{
    int k = key_wait_timeout(1000), x0 = DWIDTH, x1 = -1, y0 = DHEIGHT, y1 = -1;
    if(k >= 0) return k;
    qlev = 3 - qlev;
    size_t n = (size_t)DWIDTH * DHEIGHT * sizeof *gint_vram;
    uint16_t *was = malloc(n), *box = NULL;
    if(!was) return -1;
    memcpy(was, gint_vram, n);
    draw_screen();
    for(int y = 0; y < DHEIGHT; y++) {
        uint16_t const *a = was + DWIDTH * y, *b = gint_vram + DWIDTH * y;
        if(!memcmp(a, b, DWIDTH * sizeof *a)) continue;
        int l = 0, r = DWIDTH - 1;
        while(a[l] == b[l]) l++;
        while(a[r] == b[r]) r--;
        if(l < x0) x0 = l;
        if(r > x1) x1 = r;
        if(y < y0) y0 = y;
        y1 = y;
    }
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if(y1 >= 0) box = malloc((size_t)w * h * sizeof *box);
    for(int r = 0; box && r < h; r++) memcpy(box + w * r, was + DWIDTH * (y0 + r) + x0, w * sizeof *box);
    free(was);
    if(y1 >= 0) cg_update_rect(x0, y0, x1, y1);
    if(y1 >= 0 && !box) { while((k = key_wait_timeout(1000)) < 0) { qlev = 3 - qlev; draw_screen(); dupdate(); } return k; }
    while((k = key_wait_timeout(1000)) < 0) {
        qlev = 3 - qlev;
        if(!box) continue;
        for(int r = 0; r < h; r++)
            for(int c = 0; c < w; c++) {
                uint16_t *p = &gint_vram[DWIDTH * (y0 + r) + x0 + c], t = *p;
                *p = box[w * r + c];
                box[w * r + c] = t;
            }
        cg_update_rect(x0, y0, x1, y1);
    }
    free(box);
    return k;
}

os_next_t geom_main(void)
{
    key_wait_release();
    assets_unpack_lazy();
    if(!geom_load()) { popup_message("Memory ERROR", NULL, NULL); return GO_HOME; }
    opened = true;
    image_size = 0;
    if(mx < 0 || mx >= FR_W || my <= TOP || my >= FR_H) { mx = OX; my = OY; }
    vars_app_hook(geom_pack);
    go_home = false;
    if(os_extras && mbox) b_shut();
    b_ask = 0;
    while(!go_home) {
        yoff = mbox && mraise ? RAISE : 0;
        hv = (mbox && mfocus) || hv_off || (!qlev && !tool) || tool == T_ATT ? -1 : under(false);
        if(pasted >= 0) {
            /* (cgemu) just pasted: lit until the next key, unless the pointer was right on something */
            int x = 0, y = 0;
            if(hv >= 0 && pt_kind(G->o[hv].k)) spt(&G->o[hv], &x, &y);
            if(false && (hv < 0 || txt_kind(G->o[hv].k) || (pt_kind(G->o[hv].k) ? hypot(x - mx, y - my) : curve_d(&G->o[hv], mx, my)) >= 1)) hv = pasted;
            pasted = -1;
            yoff = RAISE;
        }

        draw_screen();
        dupdate();
        int k;
        /* (cgemu, V101GEOM3) what is under the pointer blinks: yellow for a second, black for a second */
        if(hv >= 0 && qlev && !grasp && (!tool || tool == T_REFL || tool == T_TRS || tool == T_TAN)) {
            k = blink_wait();
            if(k < 0) continue;
            if(qlev == 1) qlev = 2;
        }
        else k = key_wait();
        hv_off = false;
        if(!mbox) mdeg = false;
        if(os_extras && b_ask_key(k)) { msg[0] = 0; continue; }
        if(mbox && mfocus) { msg[0] = 0; mbox_key(k); continue; }
        if(k == K_BACK && os_from_search && !mbox && !tool && !npick && !grasp) break;     /* V110AUDITUI: opened from HOME's search: BACK is the results again */
        if(mbox && k == K_BACK && !tool && !npick) { mbox = mraise = mdeg = false; qlev = 2; continue; }
        canvas_key(k);
    }
    return GO_HOME;
}
