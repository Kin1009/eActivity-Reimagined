/* CG100+: Graph&Table's Tools > Sketch and Modify (measured on OS 02.20 in
   the emulator: tests/gtref/). What is sketched is drawn over the graphs and
   kept until Clear Screen or the graph is drawn again. */
#include "gt.h"
#include "vars.h"
#include "cas.h"
#include "conic.h"
#include "lines.h"
bool eq_types_something(int k);         /* equation.c: a key that types */
bool keypad_type(cursor_t *c, int k);

/* Settings > Plot/Line Color (green to begin with) and Sketch Line */
#define SKETCH_COL popup_colours[gt_set.plot]

//--- what has been sketched -----------------------------------------------------

enum { SK_LINE,        /* through (x, y), slope a */
       SK_VERT, SK_HORIZ,
       SK_SEG,         /* (x, y) to (a, b) */
       SK_DOT, SK_CIRCLE,  /* centre (x, y), radius a */
       SK_INVERSE,     /* of graph fn */
       SK_TEXT };      /* from the point (x, y) */
typedef struct {
    uint8_t kind, fn, colour, style;      /* as set when it was drawn */
    double x, y;
    union { struct { double a, b; }; char text[16]; };
} sketch_t;
#define NSK 96
static sketch_t sk[NSK];
static int nsk;

void gt_sketch_clear(void) { nsk = 0; gt_shade_fn = gt_shade_fn2 = -1; }

static bool add(int kind, double x, double y, double a, double b)
{
    if(nsk >= NSK) return false;
    sk[nsk] = (sketch_t){ .kind = kind, .colour = gt_set.plot, .style = gt_set.sketch, .x = x, .y = y };
    sk[nsk].a = a;
    sk[nsk].b = b;
    nsk++;
    return true;
}

/* V200SMOOTH */
static bool smooth_seg(double x0, double y0, double x1, double y1, uint16_t c, int style)
{
    if(!gt_ln_begin(c, style)) return false;
    ln_move(x0, y0); ln_to(x1, y1);
    ln_end();
    return true;
}
static int inv_fi;
static bool inv_at(double row, double *col)
{
    bool ok;
    *col = gt_px(gt_fval(inv_fi, gt_frac_y(row), &ok));
    return ok && !isnan(*col);
}
static void line_through(double x0, double y0, double m, uint16_t c, int style)
{
    double a = gt_frac_x(CX0 - 1), b = gt_frac_x(CX1 + 1);
    if(!m ? smooth_seg(CX0 - 1, gt_sy(y0), CX1 + 1, gt_sy(y0), c, style)
        : smooth_seg(CX0 - 1, gt_py(y0 + m * (a - x0)), CX1 + 1, gt_py(y0 + m * (b - x0)), c, style)) return;
    int px = 0, py = 0;
    for(int x = CX0; x <= CX1; x += 3) {
        double v = y0 + m * (gt_col_x(x) - x0);
        int y = gt_sy(v);
        if(y < -400) y = -400;
        if(y > 600) y = 600;
        if(x > CX0) gt_step((x - CX0) / 3, px, py, x, y, c, style);
        px = x; py = y;
    }
}

/* x = f(y): the graph's own samples with the two axes' values changed over */
static void inverse(int fi, uint16_t c, int style)
{
    inv_fi = fi;
    if(gt_ln_curve(inv_at, true, c, style)) return;
    int px = 0, py = 0;
    bool have = false;
    for(int y = PY1; y >= PY0; y -= 3) {
        bool ok;
        double v = gt_fval(fi, gt_row_y(y), &ok);
        if(!ok || fabs(v) > 1e9) { have = false; continue; }
        int x = gt_sx(v);
        if(have) gt_step((PY1 - y) / 3, px, py, x, y, c, style);
        px = x; py = y; have = true;
    }
}

/* a circle in the plane (an ellipse on unequal dots) */
#define CIRCLE_STEPS 60
static double cir[3];
static bool cir_at(double t, double *x, double *y) { *x = gt_px(cir[0] + cir[2] * cos(t)); *y = gt_py(cir[1] + cir[2] * sin(t)); return true; }
static void circle(double cx, double cy, double r, uint16_t c, int style)
{
    cir[0] = cx; cir[1] = cy; cir[2] = r;
    if(gt_ln_param(cir_at, NULL, 0, 2 * M_PI, 2 * M_PI / CIRCLE_STEPS, c, style)) return;
    int px = 0, py = 0;
    for(int i = 0; i <= CIRCLE_STEPS; i++) {
        double a = 2 * M_PI * i / CIRCLE_STEPS;
        int x = gt_sx(cx + r * cos(a)), y = gt_sy(cy + r * sin(a));
        if(i) gt_step(i, px, py, x, y, c, style);
        px = x; py = y;
    }
}

/* a vertical or horizontal line, in steps of 3 dots from the bottom or the
   left (measured: the Broken pattern) */
static void upright(int at, bool vertical, uint16_t c, int style)
{
    if(vertical ? smooth_seg(at, PY1 + 1, at, PY0 - 1, c, style) : smooth_seg(PX0 - 1, at, PX1 + 1, at, c, style)) return;
    int from = vertical ? PY1 : PX0, to = vertical ? PY0 : PX1, d = vertical ? -3 : 3;
    for(int a = from, s = 0; d * (to - a) > 0; a += d, s++) {
        int b = d * (to - a - d) > 0 ? a + d : to;
        if(vertical) gt_step(s, at, a, at, b, c, style);
        else gt_step(s, a, at, b, at, c, style);
    }
}

static void draw_one(sketch_t const *s)
{
    int x = gt_sx(s->x), y = gt_sy(s->y);
    uint16_t c = popup_colours[s->colour];
    switch(s->kind) {
    case SK_LINE: line_through(s->x, s->y, s->a, c, s->style); break;
    case SK_VERT: upright(x, true, c, s->style); break;
    case SK_HORIZ: upright(y, false, c, s->style); break;
    case SK_SEG:
        if(smooth_seg(gt_px(s->x), gt_py(s->y), gt_px(s->a), gt_py(s->b), c, s->style)) break;
        gt_step(1, x, y, gt_sx(s->a), gt_sy(s->b), c, s->style == GT_BROKEN || s->style == GT_DOT ? GT_NORMAL : s->style); break;
    case SK_DOT:       /* a point plotted on anything drawn rubs it out (measured) */
        if(x >= 0 && x < FR_W && y >= 0 && y < FR_H)
            gt_dot3(x, y, gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] == OS_WHITE ? c : OS_WHITE);
        break;
    case SK_CIRCLE: circle(s->x, s->y, s->a, c, s->style); break;
    case SK_INVERSE: if(s->fn < gt_nfn && gt_yfn(s->fn)) inverse(s->fn, c, s->style); break;
    case SK_TEXT:      /* (V110KEYS, measured: on white, 18 rows from the point down) */
        if(!s->text[0]) break;
        drect(FR_X + x, FR_Y + y, FR_X + x + os_text_width(OSF_MENU, s->text) - 1, FR_Y + y + 17, OS_WHITE);
        os_text(FR_X + x, FR_Y + y, OSF_MENU, c, s->text);
        break;
    }
}

bool gt_sketch_off;             /* EACT3: a card of eActivity: not what is sketched in the app */
void gt_sketch_draw(void)
{
    if(gt_sketch_off) return;
    for(int i = 0; i < nsk; i++) draw_one(&sk[i]);
}

//--- the pointer ------------------------------------------------------------------

/* The arrows move it 3 dots; the number keys jump to nine places, as they
   lie on the keypad, 120 columns and 60 rows apart (measured: 3 and 4) */
void gt_pointer_move(int k, int *col, int *row)
{
    static uint8_t const num[9] = { K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    if(k == K_RIGHT) *col += 3;
    if(k == K_LEFT) *col -= 3;
    if(k == K_UP) *row -= 3;
    if(k == K_DOWN) *row += 3;
    for(int i = 0; i < 9; i++)
        if(k == num[i]) {
            *col = (GX0 + GX1) / 2 + (i % 3 - 1) * (gt_split_live ? 60 : 120);     /* (V1APPS3, measured: 60 in the half window) */
            *row = (GY0 + GY1) / 2 - (i / 3 - 1) * 60;
        }
    if(*col < TX0) *col = TX0;
    if(*col > TX1) *col = TX1;
    if(*row < PY0) *row = PY0;
    if(*row > PY1) *row = PY1;
}

static void point_at(int col, int row, double *x, double *y)
{
    *x = gt_col_x(col);
    *y = gt_row_y(row);
    if(fabs(*x) < 1e-12 * (gt_xmax - gt_xmin)) *x = 0;
    if(fabs(*y) < 1e-12 * (gt_ymax - gt_ymin)) *y = 0;
}

static void readouts(char const *what, double x, double y)
{
    char t[48], a[24];
    if(!gt_split_live)          /* (V1APPS3, measured: not in the half window, the table is there) */
        os_text(FR_X + at_right(379) - os_text_width(OSF_MENU, what), FR_Y + at_bottom(150), OSF_MENU, OS_BLACK, what);
    gt_num_text(x, a, sizeof a);
    snprintf(t, sizeof t, "X=%s", a);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    gt_num_text(y, a, sizeof a);
    snprintf(t, sizeof t, "Y=%s", a);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
}

/* the centre's mark while the circle's other point is picked */
static void centre_mark(int x, int y)
{
    for(int d = -4; d <= 4; d++)
        for(int e = -1; e <= 1; e++) { gt_plot(x + d, y + e, 0xf81f); gt_plot(x + e, y + d, 0xf81f); }
}

static bool leaves(int k) { return k == K_BACK || k == K_AC || k == K_HOME; }

/* Plot, Line, Circle, Vertical, Horizontal and Pen (kind: the menu's index) */
static void draw_tool(int kind)
{
    static char const *const names[10] = { "", "", "", "", "Plot", "Line", "Circle", "Vertical",
                                           "Horizontal", "PEN" };
    int col = (GX0 + GX1) / 2, row = (GY0 + GY1) / 2;
    bool second = false;          /* the first of two points is down */
    double x0 = 0, y0 = 0;
    key_wait_release();
    while(1) {
        double x, y;
        point_at(col, row, &x, &y);
        gt_draw_bare();
        gt_status_prompt(kind == 4 ? "Select Plot point" : kind >= 7 && kind <= 8 ? "Select run position"
            : kind == 6 ? (second ? "Select point on circle" : "Select center point")
            : second ? "Select terminal point" : "Select start point");
        int live = nsk;
        if(second && kind == 5) add(SK_SEG, x0, y0, x, y);
        if(kind == 7) add(SK_VERT, x, y, 0, 0);
        if(kind == 8) add(SK_HORIZ, x, y, 0, 0);
        readouts(names[kind], x, y);
        if(nsk > live) { draw_one(&sk[live]); nsk = live; }
        if(second && kind == 6) centre_mark(gt_sx(x0), gt_sy(y0));
        gt_pointer(col, row, SKETCH_COL);
        dupdate();
        int k = key_wait();
        if(leaves(k)) return;
        if(k == K_OK || k == K_EXE) {
            if(kind == 4) add(SK_DOT, x, y, 0, 0);
            else if(kind == 7) add(SK_VERT, x, y, 0, 0);
            else if(kind == 8) add(SK_HORIZ, x, y, 0, 0);
            else {
                if(second && kind == 5) add(SK_SEG, x0, y0, x, y);
                if(second && kind == 6) add(SK_CIRCLE, x0, y0, hypot(x - x0, y - y0), 0);
                x0 = x; y0 = y;
                second = !second;
            }
            continue;
        }
        int c0 = col, r0 = row;
        gt_pointer_move(k, &col, &row);
        if(k != K_LEFT && k != K_RIGHT && k != K_UP && k != K_DOWN) {          /* (V110AUDITGRAPH, measured: a number key moves a line only its own way) */
            if(kind == 7) row = r0;
            if(kind == 8) col = c0;
        }
        if(kind == 9 && second && (col != c0 || row != r0)) {
            /* the pen draws as it goes; a straight run stays one stroke */
            double nx, ny;
            point_at(col, row, &nx, &ny);
            sketch_t *s = nsk ? &sk[nsk - 1] : NULL;
            if(s && s->kind == SK_SEG && s->a == x && s->b == y
               && (gt_sx(s->x) == c0) == (col == c0) && (gt_sy(s->y) == r0) == (row == r0)
               && (col == c0 || (gt_sx(s->x) < c0) == (c0 < col))
               && (row == r0 || (gt_sy(s->y) < r0) == (r0 < row))) {
                s->a = nx;
                s->b = ny;
            }
            else add(SK_SEG, x, y, nx, ny);
        }
    }
}

/* Text: typed at the pointer, which moves along behind it */
static void text_tool(void)
{
    int col = (GX0 + GX1) / 2, row = (GY0 + GY1) / 2;
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    int live = -1;                 /* the sketch being typed */
    key_wait_release();
    while(1) {
        double x, y;
        int w = live >= 0 ? os_text_width(OSF_MENU, sk[live].text) : 0;
        point_at(col + w, row, &x, &y);
        gt_draw_bare();
        os_status(&img_status_list);
        readouts("Text", x, y);
        gt_pointer(col + w, row, SKETCH_COL);
        dupdate();
        int k = key_wait();
        if(leaves(k)) break;
        if(k == K_OK || k == K_EXE || k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN) {
            if(live >= 0) col += w;
            live = -1;
            m2_clear(e);
            c.e = e;            /* (the cursor may have been inside a fraction that is gone now) */
            c.pos = 0;
            gt_pointer_move(k, &col, &row);
            continue;
        }
        if(!keypad_type(&c, k)) continue;
        if(live < 0) {
            point_at(col, row, &x, &y);
            if(!add(SK_TEXT, x, y, 0, 0)) continue;
            live = nsk - 1;
        }
        m2_to_linear(e, sk[live].text, sizeof sk[live].text);
    }
    m2_free(e);
}

//--- Tangent and Normal lines ----------------------------------------------------

/* PFIX4 (+ on): the line as an equation, y=mx+c (x=a when upright), its numbers to 8 places */
static void line_eq(double x, double y, double m, bool up, char *t, int size)
{
    char a[24], b[24];
    if(up) { ev_num_text(round(x * 1e8) / 1e8, 10, (char)0x87, a, sizeof a); snprintf(t, size, "Line: x=%s", a); return; }
    m = round(m * 1e8) / 1e8;
    double c = round((y - m * x) * 1e8) / 1e8;
    if(m == 0) { ev_num_text(c, 10, (char)0x87, b, sizeof b); snprintf(t, size, "Line: y=%s", b); return; }
    ev_num_text(m, 10, (char)0x87, a, sizeof a);
    if(m == 1) a[0] = 0;
    if(m == -1) { a[0] = (char)0x87; a[1] = 0; }
    ev_num_text(fabs(c), 10, (char)0x87, b, sizeof b);
    snprintf(t, size, "Line: y=%s\x90%s%s", a, c == 0 ? "" : c < 0 ? "\x87" : "+", c == 0 ? "" : b);
}

/* V1GRAPH: Sketch > Tangent / Normal. Vanilla: y= graphs, as the OS (measured): the pointer and Y= show
   where the graph has a value even with no line (an end, x=2 on y=sqrt(4-x^2)); Y=ERROR where it has none.
   + on: also Eq rows (a circle typed whole: the points at this x, UP/DOWN between them) and Param rows; a
   graph's end where it turns upright gets the upright tangent (x=2); and where the point is exact (a short
   decimal x or T, an exact y) the line is worked exactly (NOV2FIX1: y=-32x+16, not -32.00000013x), surds
   kept, each checked against the numbers, with TOOLS > Show Working as a student writes it: dy/dx, its value,
   the gradient of the radius on a circle, y - y1 = m(x - x1), y = mx + c and ax + by + c = 0 */
void working_view(struct expr const *q, struct expr *const *work, int nwork);   /* calc.c */
extern char working_title[48];
static bool short_frac(double x, int64_t *p, int64_t *q)
{
    for(int64_t d = 1; d <= 1000; d++) {
        double n = round(x * d);
        if(fabs(x * d - n) < 1e-9 && fabs(n) < 1e12) { *p = (int64_t)n; *q = d; return true; }
    }
    return false;
}
/* the rows a tangent can be put on: y= rows; with + on, Param and Eq rows too */
static bool tan_row(int i)
{
    if(gt_yfn(i)) return true;
    return os_extras && gt_fn[i].on && !m2_empty(gt_fn[i].e)
        && (gt_fn[i].type == GT_EQ || (gt_fn[i].type == GT_PARAM && gt_fn[i].e2 && !m2_empty(gt_fn[i].e2)));
}
static int tan_kind(int i) { return gt_fn[i].type == GT_PARAM ? 1 : gt_fn[i].type == GT_EQ ? 2 : 0; }
static int tan_step(int fi, bool down)
{
    for(int s = 0; s < gt_nfn; s++) {
        fi = (fi + (down ? 1 : gt_nfn - 1)) % gt_nfn;
        if(tan_row(fi)) break;
    }
    return fi;
}

/* an Eq row's points at x, top first: F(x, Y) quadratic in Y (a circle) by its roots, else by rows */
static char *eq_l, *eq_r;
static int eq_fi = -1;
static bool eq_text(int fi)
{
    if(eq_fi == fi && eq_l) return true;
    if(!eq_l && !(eq_l = malloc(512))) return false;
    eq_r = eq_l + 256;
    eq_fi = -1;
    if(!gt_eq_sides(gt_fn[fi].e, eq_l, eq_r, 256)) return false;
    eq_fi = fi;
    return true;
}
static double eqF(double x, double y, bool *ok) { return gt_eq_f(eq_l, eq_r, x, y, ok); }
static double snap(double v)
{
    int64_t p, q;
    if(short_frac(v, &p, &q) && fabs(v - (double)p / q) < 1e-9 * (1 + fabs(v))) return (double)p / q;
    return v;
}
static double eqx;
static bool eq_at(double y, double *v) { bool ok; *v = eqF(eqx, y, &ok); return ok; }
static int eq_points(int fi, double x, double *ys, int max)
{
    if(!eq_text(fi)) return 0;
    eqx = x;
    double q[2];
    int const nq = gt_quad_ys(eq_at, q);
    if(nq >= 0) {
        for(int i = 0; i < nq && i < max; i++) ys[i] = snap(q[i]);
        return nq < max ? nq : max;
    }
    int n = 0;
    bool okp = false;
    double fp = 0, yp = 0;
    for(int row = PY0; row <= PY1 + 3 && n < max; row += 3) {
        bool o;
        double y = gt_row_y(row), v = eqF(x, y, &o);
        if(o && okp && (v == 0 || (v < 0) != (fp < 0)) && fabs(v) + fabs(fp) < 1e6) {
            double hi = yp, lo = y, fh = fp;
            for(int k = 0; k < 50; k++) {
                double m = (hi + lo) / 2, fm = eqF(x, m, &o);
                if(!o || m == hi || m == lo) break;
                if((fm < 0) == (fh < 0)) hi = m, fh = fm; else lo = m;
            }
            ys[n++] = snap((hi + lo) / 2);
        }
        okp = o; fp = v; yp = y;
    }
    return n;
}

/* the exact line (+ on) */
static struct { int fi, kind; double at, y; bool normal, ok, up; double m, yv; char line[48]; } ex = { .fi = -1 };
static expr_t **ex_rows;
static int ex_n;
static void ex_free(void)
{
    for(int i = 0; i < ex_n; i++) m2_free(ex_rows[i]);
    free(ex_rows);
    ex_rows = NULL;
    ex_n = 0;
}
static bool only_letter(cx f, int s)
{
    for(int k = 0; k < S_PI; k++) if(k != s && !c_free_of(f, k)) return false;
    return true;
}
static bool near(double a, double b, double tol) { return isfinite(a) && fabs(a - b) <= tol * (1 + fabs(b)); }
static bool exact_ok(cx a) { return a && !cas_error && !c_has_float(a) && isfinite(cas_eval(a, NULL)); }
static int64_t gcd64(int64_t a, int64_t b) { if(a < 0) a = -a; if(b < 0) b = -b; while(b) { int64_t r = a % b; a = b; b = r; } return a; }
/* ax + by + c = 0 in whole numbers, when the line is rational and slanted: sp, spaces round the signs
   (Working) or none (the readout); false when it is not */
static bool int_form(cx g, cx px, cx py, bool sp, char *t, int n)
{
    char *p = t;
    char const *pl = sp ? " + " : "+", *mi = sp ? " \x87 " : "\x87";
    int64_t gp, gq, xp, xq, yp, yq;
    if(!g || !c_rational(g, &gp, &gq) || !c_rational(px, &xp, &xq) || !c_rational(py, &yp, &yq) || !gp) return false;
    if(gq < 0) gp = -gp, gq = -gq;
    if(xq < 0) xp = -xp, xq = -xq;
    if(yq < 0) yp = -yp, yq = -yq;
    /* y - py = (gp/gq)(x - px):  gp x - gq y + (gq py - gp px) = 0, all times xq yq */
    double L = (double)gq * xq * yq;
    if(fabs((double)gp * xp * yq) + fabs((double)gq * yp * xq) + fabs((double)gp) * xq * yq + L > 1e15) return false;
    int64_t A = gp * xq * yq, B = -gq * xq * yq, C = gq * yp * xq - gp * xp * yq;
    int64_t d = gcd64(gcd64(A, B), C);
    if(d > 1) A /= d, B /= d, C /= d;
    if(A < 0) A = -A, B = -B, C = -C;
    #define PUT(...) do { int k_ = snprintf(p, n, __VA_ARGS__); if(k_ < 0 || k_ >= n) return false; p += k_; n -= k_; } while(0)
    if(A == 1) PUT("x"); else PUT("%lldx", (long long)A);
    if(B == -1 || B == 1) PUT("%sy", B < 0 ? mi : pl); else PUT("%s%lldy", B < 0 ? mi : pl, (long long)(B < 0 ? -B : B));
    if(C) PUT("%s%lld", C < 0 ? mi : pl, (long long)(C < 0 ? -C : C));
    PUT(sp ? " = 0" : "=0");
    #undef PUT
    return true;
}
static cx put_xy(cx F, cx x0, cx y0) { return cas_simplify(cas_subst(cas_subst(F, S_X, x0), 24, y0)); }
/* kind 0 y=: at is x; 1 Param: at is T; 2 Eq: at is x, yn the point's y. mn, yn: the numbers (checked
   against). work: the Working rows rendered (TOOLS). Sets ex. */
static bool exact_at_now(int kind, int fi, double at, double yn, double mn, bool upn, bool normal, bool work)
{
    if(!work && ex.fi == fi && ex.kind == kind && ex.at == at && ex.y == yn && ex.normal == normal) return ex.ok;
    ex.fi = fi; ex.kind = kind; ex.at = at; ex.y = yn; ex.normal = normal; ex.ok = false;
    ex_free();
    int64_t p, q;
    if(!os_extras || fi < 0 || !gt_fn[fi].e || !short_frac(at, &p, &q) || !cas_here()) return false;
    cas_reset();
    cas_work_reset();
    char t[256];
    cx a0 = c_rat(p, q), X = c_sym(S_X), Y = c_sym(24);
    cx px = 0, py = 0, mt = 0;              /* the point, the tangent's gradient (0: upright) */
    bool up = false;
    m2_to_ascii(gt_fn[fi].e, t, sizeof t);
    cx f = cas_parse(t);
    if(!f || cas_error || c_has_float(f) || (ev_angle != ANGLE_RAD && (cas_has_trig(f, S_X) || cas_has_trig(f, 19) || cas_has_trig(f, 24))))
        goto fail;
    if(kind == 0) {
        if(!only_letter(f, S_X)) goto fail;
        cx d = cas_diff(f, S_X);
        cx df = d ? cas_factor(d) : 0;          /* 4(x-2)³, as the chain rule gives it */
        if(df && !cas_error) { char u[200], v[200]; if(cas_text(df, u, sizeof u) > cas_text(d, v, sizeof v) + 6) df = d; }
        else { cas_error = 0; df = d; }
        px = a0;
        mt = d ? cas_simplify(cas_subst(d, S_X, a0)) : 0;
        py = cas_simplify(cas_subst(f, S_X, a0));
        if(!exact_ok(mt) || !exact_ok(py)) goto fail;
        cas_work("dy/dx =", df);
        cas_work_text("", "At x=\x06" "0: dy/dx = \x06" "1", (cx[]){ a0, mt }, 2);
        cas_work_text("", "y = \x06" "0", (cx[]){ py }, 1);
    }
    else if(kind == 1) {
        if(!gt_fn[fi].e2 || !only_letter(f, 19)) goto fail;
        m2_to_ascii(gt_fn[fi].e2, t, sizeof t);
        cx g = cas_parse(t);
        if(!g || cas_error || c_has_float(g) || !only_letter(g, 19) || (ev_angle != ANGLE_RAD && cas_has_trig(g, 19))) goto fail;
        px = cas_simplify(cas_subst(f, 19, a0));
        py = cas_simplify(cas_subst(g, 19, a0));
        if(!exact_ok(px) || !exact_ok(py)) goto fail;
        char at_t[48];
        snprintf(at_t, sizeof at_t, "At %c=\x06" "0: x = \x06" "1, y = \x06" "2", m2_shown_letter('T'));    /* t with Lowercase Letters */
        cas_work_text("", at_t, (cx[]){ a0, px, py }, 3);
        cx dxv = cas_simplify(cas_subst(cas_diff(f, 19), 19, a0));
        if(!exact_ok(dxv)) goto fail;
        char const *why;
        mt = cas_paramdiff_at(f, g, c_rel(R_EQ, c_sym(19), a0), 19, &why);
        if(cas_error) goto fail;
        if(!mt) { if(!c_is(dxv, 0)) goto fail; up = true; }
        else if(c_type(mt) == C_LIST || !exact_ok(mt)) goto fail;
    }
    else {
        if(c_type(f) != C_REL) goto fail;
        cx F = cas_simplify(c_sub(c_arg(f, 0), c_arg(f, 1)));
        for(int k = 0; k < S_PI; k++) if(k != S_X && k != 24 && !c_free_of(F, k)) goto fail;
        px = a0;
        int64_t yp, yq;
        if(short_frac(yn, &yp, &yq)) py = c_rat(yp, yq);
        else {                                  /* y from the curve at x (a surd on a circle) */
            int e0 = cas_error;
            cx r = cas_solve(c_rel(R_EQ, cas_subst(F, S_X, a0), c_int(0)), 24);
            if(cas_error || !r) goto fail;
            cas_error = e0;
            for(int i = 0; c_type(r) == C_LIST && i < c_n(r); i++)
                if(exact_ok(c_arg(r, i)) && near(cas_eval(c_arg(r, i), NULL), yn, 1e-7)) py = cas_simplify(c_arg(r, i));
            if(!py) goto fail;
        }
        cx on = put_xy(F, px, py);
        if(!on || cas_error || !(c_is(on, 0) || fabs(cas_eval(on, NULL)) < 1e-9)) goto fail;
        cx Fx = cas_diff(F, S_X), Fy = cas_diff(F, 24);
        cx Fxx = cas_simplify(cas_diff(Fx, S_X)), Fyy = cas_simplify(cas_diff(Fy, 24)), Fxy = cas_simplify(cas_diff(Fx, 24));
        cx fx0 = put_xy(Fx, px, py), fy0 = put_xy(Fy, px, py);
        if(!exact_ok(fx0) || !exact_ok(fy0)) goto fail;
        int64_t a1, b1, a2, b2;
        if(c_is(Fxy, 0) && c_rational(Fxx, &a1, &b1) && c_rational(Fyy, &a2, &b2) && a1 && a1 * b2 == a2 * b1) {
            /* a circle: the tangent is at right angles to the radius */
            cx xc = cas_simplify(c_sub(px, c_div(fx0, Fxx))), yc = cas_simplify(c_sub(py, c_div(fy0, Fyy)));
            cx r2 = cas_simplify(c_add(c_powi(c_sub(px, xc), 2), c_powi(c_sub(py, yc), 2)));
            if(!exact_ok(xc) || !exact_ok(yc) || !exact_ok(r2)) goto fail;
            cx cl = c_rel(R_EQ, c_add(c_powi(c_sub(X, xc), 2), c_powi(c_sub(Y, yc), 2)), r2);
            cas_work("Circle:", cl);
            cas_work_text("", "Centre (\x06" "0, \x06" "1), radius \x06" "2", (cx[]){ xc, yc, cas_simplify(c_sqrt(r2)) }, 3);
            cas_work_text("", "Point (\x06" "0, \x06" "1)", (cx[]){ px, py }, 2);
            cx dx = cas_simplify(c_sub(px, xc)), dy = cas_simplify(c_sub(py, yc));
            if(c_is(dx, 0)) {
                cas_work("The radius is upright: the tangent is level", 0);
                mt = c_int(0);
            }
            else {
                cx mr = cas_simplify(c_div(dy, dx));
                if(!exact_ok(mr)) goto fail;
                if(c_is(dx, 1)) cas_work_text("", "Gradient of radius = \x06" "0", &mr, 1);
                else cas_work_text("", "Gradient of radius = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ dy, dx, mr }, 3);
                if(c_is(mr, 0)) { cas_work("The radius is level: the tangent is upright", 0); up = true; }
                else {
                    mt = cas_simplify(c_div(c_int(-1), mr));
                    if(!normal) cas_work_text("", "Tangent gradient = -1 \xb9 \x06" "0 = \x06" "1", (cx[]){ mr, mt }, 2);
                    else cas_work("The normal is along the radius", 0);
                }
            }
        }
        else {
            cx d = cas_implicit(f, S_X, 24);
            if(!d || cas_error) goto fail;
            if(c_is(fy0, 0)) { cas_work_text("", "At (\x06" "0, \x06" "1): the tangent is upright", (cx[]){ px, py }, 2); up = true; }
            else {
                mt = cas_simplify(c_neg(c_div(fx0, fy0)));
                if(!exact_ok(mt)) goto fail;
                cas_work_text("", "At (\x06" "0, \x06" "1): dy/dx = \x06" "2", (cx[]){ px, py, mt }, 3);
            }
        }
    }
    if(up) mt = 0;
    /* checked against the numbers */
    if(kind != 0 && !near(cas_eval(px, NULL), kind == 1 ? cas_eval(px, NULL) : at, 1e-9)) goto fail;
    if(kind != 1 && !near(cas_eval(py, NULL), yn, 1e-6)) goto fail;
    cx g = mt;                                  /* the line's gradient (0: upright) */
    bool lup = up;
    if(normal) {
        if(up) { g = c_int(0); lup = false; }
        else if(c_is(mt, 0)) { g = 0; lup = true; }
        else {
            g = cas_simplify(c_div(c_int(-1), mt));
            if(!exact_ok(g)) goto fail;
            cas_work_text("", "Normal gradient = -1 \xb9 \x06" "0 = \x06" "1", (cx[]){ mt, g }, 2);
        }
    }
    if(lup != upn || (!lup && !near(cas_eval(g, NULL), mn, 1e-4))) goto fail;
    /* the line through the point, as a student writes it (NOV2FIX1's lines) */
    if(lup) cas_work_text("", "x = \x06" "0", &px, 1);
    else {
        cx line = cas_simplify(c_add(c_mul(g, X), c_sub(py, c_mul(g, px))));
        if(!line || cas_error) goto fail;
        if(!c_is(g, 0)) cas_work_text("", "y - \x06" "0 = \x06" "1(x - \x06" "2)", (cx[]){ py, g, px }, 3);
        cas_work("y =", line);
    }
    char u[48];
    if(!lup && int_form(g, px, py, true, u, sizeof u)) cas_work_text("", u, NULL, 0);
    /* the readout: y=mx+c (its numbers exact as decimals: -0.125, 1.5); a fraction that does not end as a
       decimal (1/3): ax+by+c=0; surds: the numbers */
    ex.line[0] = 0;
    int64_t mp, mq, cp, cq;
    cx c0 = lup ? 0 : cas_simplify(c_sub(py, c_mul(g, px)));
    if(!lup && c_rational(g, &mp, &mq) && c_rational(c0, &cp, &cq)) {
        int64_t d = (mq < 0 ? -mq : mq) * (cq < 0 ? -cq : cq);
        while(d % 2 == 0) d /= 2;
        while(d % 5 == 0) d /= 5;
        if(d != 1 && int_form(g, px, py, false, u, sizeof u)) snprintf(ex.line, sizeof ex.line, "Line: %s", u);
    }
    if(work) {
        bool low = cas_show_lower;
        cas_show_lower = true;                  /* y, not the letter Y */
        cas_render_work();
        cas_show_lower = low;
        ex_rows = cas_work_rows;
        ex_n = cas_work_nrows;
        cas_work_rows = NULL;
        cas_work_nrows = 0;
    }
    ex.up = lup;
    ex.m = lup ? 0 : cas_eval(g, NULL);
    ex.yv = cas_eval(py, NULL);
    ex.ok = true;
    return true;
fail:
    cas_error = 0;
    return false;
}
static bool exact_at(int kind, int fi, double at, double yn, double mn, bool upn, bool normal, bool work)
{
    work_begin();
    bool ok = exact_at_now(kind, fi, at, yn, mn, upn, normal, work);
    if(work_end()) { ex_free(); ex.ok = ok = false; cas_error = 0; }       /* V200STOP: AC: the decimals on the screen stay */
    return ok;
}
static void tangent_screen(void);
static struct { int fi, col, kind, k; bool normal, xset; double t, xv, y; } tg;
static double tg_x, tg_y, tg_m;
static bool tg_up, tg_ok, tg_pt;
/* V1GRAPH: a row as the Function tab shows it (Lowercase Letters: y, t), into the Working's first line */
void shown_letters(expr_t *e)
{
    if(!e) return;
    for(int i = 0; i < e->n; i++) {
        item_t *t = &e->it[i];
        if(t->kind == IT_CHAR) { uint16_t k = m2_shown_code(e, i); if(k != t->code) t->code = k; }
        shown_letters(t->a); shown_letters(t->b); shown_letters(t->c); shown_letters(t->d);
    }
}
static void insert_shown(cursor_t *c, expr_t const *e)
{
    expr_t *k = m2_copy(e, NULL, 0);
    if(!k) { m2_insert_expr(c, e); return; }
    shown_letters(k);
    m2_insert_expr(c, k);
    m2_free(k);
}
/* TOOLS (+ on, an exact line shown): Show Working, as Calculate's TOOLS has it */
static void tangent_tools(void)
{
    if(!os_extras || !tg_ok || !ex.ok || ex.fi != tg.fi) return;
    popitem_t it[1] = { { "Show Working", NULL, 0 } };
    if(popup_list("Tools", it, 1, 0, tangent_screen) != 0) return;
    if(!exact_at(ex.kind, ex.fi, ex.at, ex.y, tg_m, tg_up, ex.normal, true) || !ex_n) return;
    expr_t *q = m2_new(NULL, 0, false);
    if(!q) return;
    cursor_t c = { q, 0 };
    char t[40], a[24];
    gt_num_text(ex.at, a, sizeof a);
    if(ex.kind == 1) {
        m2_insert_string(&c, "x=");
        insert_shown(&c, gt_fn[ex.fi].e);
        m2_insert_string(&c, ", y=");
        insert_shown(&c, gt_fn[ex.fi].e2);
        snprintf(t, sizeof t, ex.normal ? ", normal at %c=%s" : ", tangent at %c=%s", m2_shown_letter('T'), a);
    }
    else {
        if(ex.kind == 0) m2_insert_string(&c, "y=");
        insert_shown(&c, gt_fn[ex.fi].e);
        snprintf(t, sizeof t, ex.normal ? ", normal at x=%s" : ", tangent at x=%s", a);
    }
    m2_insert_string(&c, t);
    strcpy(working_title, ex.normal ? "Working: Normal Line" : "Working: Tangent Line");
    working_view(q, ex_rows, ex_n);
    working_title[0] = 0;
    m2_free(q);
}

/* "Select run position" (measured): a trace pointer on the graph with the
   line drawn live; OK keeps the line (and marks the point), and another can
   be placed; BACK leaves. PFIX4 (+ on): on a Param graph the pointer moves on
   T by the pitch; a number key types the X (or T) to go to; the line's
   equation is shown under the graph */
static void tangent_screen(void)
{
    double x, y = 0, m = 0, h;
    bool pt = false, ok = false, up = false;
    if(tg.kind == 1) {
        double x1, y1, x2, y2;
        h = 1e-6 * (fabs(tg.t) + 1);
        pt = gt_t_point(tg.fi, tg.t, &x, &y);
        ok = pt && gt_t_point(tg.fi, tg.t + h, &x2, &y2) && gt_t_point(tg.fi, tg.t - h, &x1, &y1);
        double dx = (x2 - x1) / (2 * h), dy = (y2 - y1) / (2 * h);
        if(ok) {
            up = fabs(dx) < 1e-9 * (1 + fabs(dy));
            m = up ? 0 : dy / dx;
        }
        if(pt) tg.col = gt_sx(x);
    }
    else {
        x = tg.xset ? tg.xv : gt_col_x(tg.col);
        if(fabs(x) < 1e-12 * (gt_xmax - gt_xmin)) x = 0;
        if(tg.kind == 0) {
            bool o1, o2;
            h = 1e-5 * (gt_xmax - gt_xmin);
            y = gt_fval(tg.fi, x, &pt);
            double y2 = gt_fval(tg.fi, x + h, &o1), y1 = gt_fval(tg.fi, x - h, &o2);
            ok = pt && o1 && o2;
            if(ok) m = (y2 - y1) / (2 * h);
            else if(pt && (o1 || o2) && os_extras) {
                /* + on: one side only (a graph's end): upright when it steepens without bound there */
                double s = o1 ? 1 : -1, ya = o1 ? y2 : y1, yb;
                bool ob;
                yb = gt_fval(tg.fi, x + s * h / 100, &ob);
                double s1 = (ya - y) / h, s2 = ob ? (yb - y) / (h / 100) : 0;
                if(ob && fabs(s2) > 5 * fabs(s1) && fabs(s2) > 100) ok = up = true;
            }
            if(ok && !up && fabs(m) < 1e-9) m = 0;
        }
        else {
            double ys[8];
            int n = eq_points(tg.fi, x, ys, 8);
            if(tg.k >= n) tg.k = n - 1;
            if(tg.k < 0) tg.k = 0;
            if(n) {
                bool o[4];
                y = ys[tg.k];
                pt = true;
                double hx = 1e-6 * (gt_xmax - gt_xmin), hy = 1e-6 * (gt_ymax - gt_ymin);
                double fx = (eqF(x + hx, y, &o[0]) - eqF(x - hx, y, &o[1])) / (2 * hx);
                double fy = (eqF(x, y + hy, &o[2]) - eqF(x, y - hy, &o[3])) / (2 * hy);
                ok = o[0] && o[1] && o[2] && o[3];
                if(ok) {
                    up = fabs(fy) <= 1e-7 * fabs(fx);
                    m = up ? 0 : -fx / fy;
                    if(fabs(m) < 1e-9) m = 0;
                }
            }
        }
    }
    if(ok && tg.normal) { if(up) up = false, m = 0; else if(m == 0) up = true; else m = -1 / m; }
    bool exact = ok && exact_at(tg.kind, tg.fi, tg.kind == 1 ? tg.t : x, y, m, up, tg.normal, false);
    if(exact) { y = ex.yv; m = ex.m; }
    gt_guide_on = pt;
    gt_guide_x = x;
    gt_guide_y = y;
    gt_draw_bare();
    gt_guide_on = false;
    gt_status_prompt("Select run position");
    gt_fn_label(tg.fi);
    char t[56], a[24];
    char const *what = tg.normal ? "Normal" : "Tangent";
    if(!gt_split_live)          /* (V1APPS3, measured: not in the half window, the table is there) */
        os_text(FR_X + at_right(379) - os_text_width(OSF_MENU, what), FR_Y + at_bottom(150), OSF_MENU, OS_BLACK, what);
    if(tg.kind == 1) {
        gt_num_text(tg.t, a, sizeof a);
        snprintf(t, sizeof t, "T=%s", a);
        gt_readout(0, at_bottom(150), OS_BLACK, t);
    }
    if(pt || tg.kind != 1) gt_num_text(x, a, sizeof a); else a[0] = 0;
    snprintf(t, sizeof t, "X=%s", a);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    if(pt) gt_num_text(y, a, sizeof a); else strcpy(a, tg.kind == 1 ? "" : "ERROR");
    snprintf(t, sizeof t, "Y=%s", a);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    if(pt) {      /* over the readouts (measured) */
        int col = tg.kind || tg.xset ? gt_sx(x) : tg.col;
        if(ok) {
            if(up) upright(col, true, SKETCH_COL, gt_set.sketch);
            else line_through(x, y, m, SKETCH_COL, gt_set.sketch);
        }
        gt_pointer(col, gt_sy(y), SKETCH_COL);
        gt_plot(col, gt_sy(y), 0xffff);         /* V1GRAPH: Sketch's pointer is open in the middle (measured: x=0, 1, 2) */
        if(os_extras && ok) {
            if(exact && ex.line[0]) snprintf(t, sizeof t, "%s", ex.line);
            else line_eq(x, y, m, up, t, sizeof t);
            gt_readout(0, at_bottom(174), OS_BLACK, t);
        }
    }
    tg_x = x; tg_y = y; tg_m = m; tg_up = up; tg_ok = ok; tg_pt = pt;
}

static void tan_start(void)
{
    tg.kind = tan_kind(tg.fi);
    if(tg.kind == 1) {
        double lo, hi, p;
        gt_t_range(&lo, &hi, &p);
        tg.t = lo <= 0 && hi >= 0 ? 0 : lo;
    }
}
static void tangent(bool normal)
{
    tg.fi = gt_first_graph();
    if(os_extras) {                             /* PFIX4, V1GRAPH: the first row a line can be put on */
        tg.fi = -1;
        for(int i = 0; i < gt_nfn && tg.fi < 0; i++) if(tan_row(i)) tg.fi = i;
    }
    if(tg.fi < 0) return;
    tg.normal = normal;
    tg.xset = false;
    tg.k = 0;
    tg.col = (GX0 + GX1) / 2;
    tan_start();
    /* V1APPS3 (measured): in the half window the pointer goes along the table's x values */
    int row = 0;
    bool by_rows = gt_split_live || gt_points_mode;     /* (V110AUDITGRAPH, measured: over Graph Points too) */
    if(by_rows && !gt_ntx) return;
    key_wait_release();
    while(1) {
        if(by_rows) { tg.xv = gt_tx[row]; tg.xset = true; }
        tangent_screen();
        dupdate();
        int k = key_wait();
        if(leaves(k)) break;
        if(by_rows && (k == K_RIGHT || k == K_LEFT)) {
            if(k == K_RIGHT && row + 1 < gt_ntx) row++;
            if(k == K_LEFT && row > 0) row--;
            continue;
        }
        if(by_rows && popup_value_key(k)) continue;
        if(tg.kind == 1 && (k == K_RIGHT || k == K_LEFT)) {
            double lo, hi, p;
            gt_t_range(&lo, &hi, &p);
            tg.t += k == K_RIGHT ? p : -p;
            if(tg.t > hi) tg.t = hi;
            if(tg.t < lo) tg.t = lo;
            if(fabs(tg.t) < 1e-12) tg.t = 0;
        }
        else if(k == K_RIGHT || k == K_LEFT) {
            if(tg.xset) tg.col = gt_sx(tg.xv);
            tg.xset = false;
            tg.col += k == K_RIGHT ? 3 : -3;
        }
        int typed = popup_value_key(k);
        if(typed < 0) continue;
        if(typed) {     /* PFIX4: the X (T) to go to (V110AUDITGRAPH: the OS's own, measured) */
            double v;
            if(tg.kind == 1 ? gt_ask_number("T:", &v, k, tangent_screen) : gt_ask_x("X:", &v, k, tangent_screen)) {
                if(tg.kind == 1) tg.t = v;
                else { tg.xv = v; tg.xset = true; }
            }
            continue;
        }
        if((k == K_OK || k == K_EXE) && tg_ok
           && add(tg_up ? SK_VERT : SK_LINE, tg_x, tg_y, tg_m, 0) && !gt_split_live)
            gt_keep_mark(tg_x, tg_y);
        if(k == K_DOWN || k == K_UP) {
            bool down = k == K_DOWN;
            if(tg.kind == 2 && tg_pt) {         /* V1GRAPH: the other points of an Eq row at this x first */
                double ys[8];
                int n = eq_points(tg.fi, tg_x, ys, 8);
                if(down && tg.k + 1 < n) { tg.k++; continue; }
                if(!down && tg.k > 0) { tg.k--; continue; }
            }
            int was = tg.kind;
            double x = tg_x;
            tg.fi = tan_step(tg.fi, down);
            tan_start();
            tg.k = down ? 0 : 7;
            if(was == 1 && tg.kind != 1 && tg_pt) { tg.xv = x; tg.xset = true; }
        }
        if(k == K_TOOLS) tangent_tools();       /* NOV2FIX1 */
    }
}

void gt_sketch(int s)
{
    if(s == 0) gt_sketch_clear();
    if(s == 1 || s == 2) tangent(s == 2);
    if(s == 3) {
        int fi = gt_first_graph();
        if(fi < 0) return;
        int ny = 0;
        for(int i = 0; i < gt_nfn; i++) ny += gt_yfn(i);
        if(ny > 1)                          /* (measured: a single graph's is drawn at once) */
            fi = gt_pick_plain(fi, "Inverse", 150);
        if(fi >= 0 && add(SK_INVERSE, 0, 0, 0, 0)) sk[nsk - 1].fn = fi;
    }
    if(s >= 4 && s <= 9) draw_tool(s);
    if(s == 10) text_tool();
}

//--- Modify ------------------------------------------------------------------------

/* Tools > Modify: the letters in the graphs' formulae are changed while they
   are drawn, each curve as it was before the last change staying on in a 1 px
   line of the sketch colour (measured). UP/DOWN pick a letter or the Step, LEFT/RIGHT change the letter by
   the step, a number types a value; BACK leaves. */
gt_modify_t gt_modify;
static double mod_step = 1;
static int mod_sel, mod_n;
static uint8_t mod_var[8];

void gt_set_var(int v, double d)
{
    ev_vars[v].d = d;
    ev_vars[v].exact = false;
    ev_vars[v].n = 0;
    ev_vars[v].im = 0;
}

static void letters(expr_t const *e, uint32_t *set)
{
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR && it->code >= 'A' && it->code <= 'Z') *set |= 1u << (it->code - 'A');
        expr_t const *sub[4] = { it->a, it->b, it->c, it->d };
        for(int q = 0; q < 4; q++)
            if(sub[q]) letters(sub[q], set);
    }
}

/* the letters of every graph that is on (CRITGRAPHFIX: of any type; what the graph runs through is none: Y, a Param's T) into mod_var; how many graphs
   have any, with the first of them in *first */
static uint32_t slide_letters(int i);
static int find_letters(int *first)
{
    uint32_t set = 0;
    int graphs = 0;
    for(int i = 0; i < gt_nfn; i++) {
        uint32_t own = 0;
        if(gt_slides(i)) own = slide_letters(i);
        if(own && !graphs++) *first = i;
        set |= own;
    }
    mod_n = 0;
    for(int v = 0; v < 26 && mod_n < 8; v++)
        if((set >> v) & 1) mod_var[mod_n++] = v;
    return graphs;
}

void gt_letter_swap(expr_t *e, int from, int to)     /* V110DYNA */
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->kind == IT_CHAR && it->code == from) it->code = to;
        expr_t *sub[4] = { it->a, it->b, it->c, it->d };
        for(int q = 0; q < 4; q++) if(sub[q]) gt_letter_swap(sub[q], from, to);
    }
}
uint32_t gt_letter_set(int i)        /* V110DYNA */
{
    uint32_t own = 0;
    letters(gt_fn[i].e, &own);
    if(gt_fn[i].type == GT_PARAM && gt_fn[i].e2) letters(gt_fn[i].e2, &own);
    return own;
}

static uint32_t slide_letters(int i)
{
    int t = gt_fn[i].type;
    return gt_letter_set(i) & ~(t == GT_PARAM ? 1u << 19 : t == GT_X || t == GT_EQ ? 1u << 24 : 0);
}
bool gt_has_letters(int i) { return slide_letters(i) != 0; }

/* V110SLIDER (CG100+'s extras on): Modify's sliders.
   Each letter's row gets a thin bar showing where its value lies in its Slider Range (Modify's TOOLS > Slider
   Range: amin and amax, named as View Window names Xmin; -5 to 5 at first). LEFT/RIGHT stop at the ends; a value
   typed outside widens the range. The ranges and the Step are kept in CG100P.VAR. A letter that multiplies the
   graph (y=a f(x), y=f(bx)) and is 0 starts at 1, so the graph is there to move.
   At the top, what the picked letter does to its graph, in the words of AQA's mark schemes (as Transformation's
   working writes them, cas_tools.c): "Translation by the vector" (a column vector), "Stretch parallel to the
   y-axis, scale factor 2", "Reflection in the x-axis". Each is found by checking the graph's own values: the
   letter's values are tried at 9 x across the window and the words are shown only when the graph at the letter's
   value is exactly (to 7 digits) the graph at its plain value (0 for a translation, 1 for a stretch) moved,
   stretched or reflected that way. Anything else (the letter in two places, a curve that is neither) says
   nothing: a wrong description is worse than none. */
static double sl_lo[26], sl_hi[26];          /* sl_lo >= sl_hi: -5 to 5 */
static bool sl_loaded;
static double lo_of(int v) { double d = ev_vars[v].d, l = sl_lo[v] < sl_hi[v] ? sl_lo[v] : -5; return d < l ? d : l; }
static double hi_of(int v) { double d = ev_vars[v].d, h = sl_lo[v] < sl_hi[v] ? sl_hi[v] : 5; return d > h ? d : h; }
static void sl_load(void)
{
    if(sl_loaded) return;
    sl_loaded = true;
    vread_t r;
    if(!vr_begin(&r, VA_APP_SLIDER, 1)) return;
    double st = vr_d(&r), lo[26], hi[26];
    for(int v = 0; v < 26; v++) { lo[v] = vr_d(&r); hi[v] = vr_d(&r); }
    if(!vr_done(&r) || !(st > 0)) return;
    mod_step = st;
    memcpy(sl_lo, lo, sizeof lo);
    memcpy(sl_hi, hi, sizeof hi);
}
static void sl_save(void)
{
    vpack_t w;
    vp_begin(&w, 1);
    vp_d(&w, mod_step);
    for(int v = 0; v < 26; v++) { vp_d(&w, sl_lo[v]); vp_d(&w, sl_hi[v]); }
    vp_end(&w, VA_APP_SLIDER);
}
static bool uses(int i, int v)
{
    uint32_t set = 0;
    letters(gt_fn[i].e, &set);
    return (set >> v) & 1;
}
/* graph sl_fi with letter sl_var = L, at x */
static int sl_fi, sl_var;
static double fat(double L, double x, bool *ok)
{
    value_t keep = ev_vars[sl_var];
    gt_set_var(sl_var, L);
    double y = gt_fval(sl_fi, x, ok);
    ev_vars[sl_var] = keep;
    if(isnan(y) || fabs(y) > 1e9) *ok = false;
    return y;
}
static bool sl_near(double a, double b) { return fabs(a - b) <= 1e-7 * (1 + fabs(a) + fabs(b)); }
#define NP 12
static uint32_t rl_start;           /* Modify opened so many times: other rows, perhaps */
static double xs[NP], b0[NP], b1[NP], P[3][NP];
static bool o0[NP], o1[NP], po[3][NP];
static double const probe[3] = { 2.5, -1.75, 0.6 };
enum { R_NONE, R_TY, R_SY, R_TX, R_SX };
static struct { uint32_t key; int kind; double k, x0, h; bool inv; } rl;     /* h: R_SY's fixed line y=h */
static double slope(double L, double x, bool *ok)
{
    double h = (gt_xmax - gt_xmin) * 1e-5;
    bool a, b;
    double s = (fat(L, x + h, &a) - fat(L, x - h, &b)) / (2 * h);
    *ok = a && b;
    return s;
}
static double sl_snap(double v)
{
    for(int q = 1; q <= 12; q++) {
        double p = round(v * q);
        if(fabs(v - p / q) < 1e-6 * (1 + fabs(v))) return p / q;
    }
    return v;
}
/* the graph at L is the graph at L=0 moved by (-k L, 0) (R_TX), or the graph at L=1 stretched about x=x0 (R_SX:
   x0 + (x-x0)m at L is x at 1, m = L, or 1/L with inv), at each probe and at L itself; 5 x at least */
static bool moved(int kind, double L, double const *y, bool const *yo)
{
    int c = 0;
    double m = rl.inv ? 1 / L : L;
    for(int j = 0; j < NP; j++) {
        bool q;
        if(!yo[j]) continue;
        double w = kind == R_TX ? fat(0, xs[j] + rl.k * L, &q) : fat(1, rl.x0 + (xs[j] - rl.x0) * m, &q);
        if(!q) continue;
        if(!sl_near(w, y[j])) return false;
        c++;
    }
    return c >= 4;
}
static bool moved_all(int kind)
{
    for(int p = 0; p < 3; p++) if(!moved(kind, probe[p], P[p], po[p])) return false;
    return true;
}
/* y = f + D(L) (R_TY, *d = D(L)) or H + s(L)(f - H) (R_SY, *d = s(L)) at L, from the values y */
static bool shifted(int kind, double const *y, bool const *yo, double *d)
{
    int c = 0, h = 0;
    double first = 0;
    while(h < NP - 1 && !o0[h]) h++;
    for(int j = 0; j < NP; j++) {
        if(!yo[j] || !o0[j]) continue;
        double t;
        if(kind == R_TY) t = y[j] - b0[j];
        else {
            if(!sl_near(b0[j], b0[h])) return false;     /* (y at 0 the same everywhere) */
            if(!o1[j] || sl_near(b1[j], b0[h])) continue;
            t = (y[j] - b0[h]) / (b1[j] - b0[h]);
        }
        if(c++ && !sl_near(t, first)) return false;
        if(c == 1) first = t;
    }
    *d = first;
    if(kind == R_SY) rl.h = sl_snap(b0[h]);
    return c >= 4;
}
static int classify(void)
{
    double w = gt_xmax - gt_xmin, d;
    for(int j = 0; j < NP; j++) {
        xs[j] = gt_xmin + (j + 0.5731) * w / NP;
        b0[j] = fat(0, xs[j], &o0[j]);
        b1[j] = fat(1, xs[j], &o1[j]);
        for(int p = 0; p < 3; p++) P[p][j] = fat(probe[p], xs[j], &po[p][j]);
    }
    int ty = 0, sy = 0;
    for(int p = 0; p < 3; p++) {
        ty += shifted(R_TY, P[p], po[p], &d) && !sl_near(d, 0);
        sy += shifted(R_SY, P[p], po[p], &d) && sl_near(d, probe[p]);
    }
    if(ty == 3) return R_TY;
    if(sy == 3) return R_SY;
    /* a translation: F(x, L) = G(x + kL), k = F_L / F_x where the graph is steepest, then made exact */
    int jb = -1;
    double best = 0, sb = 0;
    for(int j = 0; j < NP; j++) {
        bool q;
        double s = slope(0, xs[j], &q);
        if(q && fabs(s) > best) { best = fabs(s); sb = s; jb = j; }
    }
    if(jb >= 0 && best > 1e-6 && o1[jb]) {
        bool a, b;
        double x = xs[jb], k = (fat(1e-4, x, &a) - fat(-1e-4, x, &b)) / 2e-4 / sb;
        for(int it = 0; it < 4 && a && b; it++) {
            double g = fat(0, x + k, &a) - b1[jb], s = slope(0, x + k, &b);
            if(!a || !b || s == 0) break;
            k -= g / s;
        }
        rl.k = sl_snap(k);
        if(fabs(rl.k) > 1e-9 && moved_all(R_TX)) return R_TX;
    }
    /* a stretch: F(x, L) = G(L(x - x0)) or G((x - x0)/L): F_L / F_x at L=1 is (x - x0) or -(x - x0) */
    int ja = -1;
    best = 0; jb = -1;
    double sl[NP];
    for(int j = 0; j < NP; j++) {
        bool q;
        sl[j] = slope(1, xs[j], &q);
        if(!q) sl[j] = 0;
        if(fabs(sl[j]) > best) { best = fabs(sl[j]); ja = j; }
    }
    best = 0;
    for(int j = 0; j < NP; j++) if(abs(j - ja) >= 3 && fabs(sl[j]) > best) { best = fabs(sl[j]); jb = j; }
    if(ja < 0 || jb < 0 || best < 1e-6) return R_NONE;
    bool a, b, c, e;
    double ra = (fat(1 + 1e-4, xs[ja], &a) - fat(1 - 1e-4, xs[ja], &b)) / 2e-4 / sl[ja];
    double rb = (fat(1 + 1e-4, xs[jb], &c) - fat(1 - 1e-4, xs[jb], &e)) / 2e-4 / sl[jb];
    double al = (rb - ra) / (xs[jb] - xs[ja]);
    if(!(a && b && c && e) || !(fabs(fabs(al) - 1) < 1e-3)) return R_NONE;
    rl.inv = al < 0;
    rl.x0 = xs[ja] - ra / (rl.inv ? -1 : 1);
    double m = rl.inv ? 1 / probe[0] : probe[0];          /* made exact at one point: F(x, 2.5) */
    for(int it = 0; it < 4 && po[0][ja]; it++) {
        double u = rl.x0 + (xs[ja] - rl.x0) * m, g = fat(1, u, &a) - P[0][ja], s = slope(1, u, &b) * (1 - m);
        if(!a || !b || s == 0) break;
        rl.x0 -= g / s;
    }
    rl.x0 = sl_snap(rl.x0);
    return moved_all(R_SX) ? R_SX : R_NONE;
}
/* a number as the words write it: whole, or p/q (q to 12), else 10 digits */
static void sl_num(double v, char *t, int size)
{
    for(int q = 1; q <= 12; q++) {
        double p = round(v * q);
        if(fabs(v * q - p) < 1e-9 * q * (1 + fabs(v)) && fabs(p) < 1e6) {
            int n = (int)fabs(p);
            if(q == 1) snprintf(t, size, "%s%d", p < 0 ? "\x87" : "", n);
            else snprintf(t, size, "%s%d/%d", p < 0 ? "\x87" : "", n, q);
            return;
        }
    }
    ev_num_text(v, 10, (char)0x87, t, size);
}
static void sl_vector(int x, int y, char const *a, char const *b)
{
    int wa = os_text_width(OSF_MENU, a), wb = os_text_width(OSF_MENU, b), w = wa > wb ? wa : wb;
    for(int pass = 0; pass < 2; pass++)
        for(int r = 0; r < 34; r++) {
            int e = r < 4 ? 4 - r : r > 29 ? r - 29 : 0, d = e * e / 4, o = !pass;
            uint16_t c = pass ? OS_BLACK : OS_WHITE;
            gt_plot(x + d + o, y - 2 + r + o, c);
            gt_plot(x + w + 10 - d + o, y - 2 + r + o, c);
        }
    gt_readout(x + 6 + (w - wa) / 2, y, OS_BLACK, a);
    gt_readout(x + 6 + (w - wb) / 2, y + 16, OS_BLACK, b);
}
/* CRITGRAPHFIX: the sentence is about the two curves on the screen: from the thin one (the letter's value before, L0) to the graph now.
   It was measured from the graph at the letter's plain value (0, 1), which isn't there: a from 2 to 3 said (3,0) beside curves 1 apart.
   Nothing is said while there is one curve only, or when another letter was the last to change */
static void sl_say(double L0, double const *y0, bool const *yo0, double L, double const *y, bool const *yo);
static void sl_words(void)
{
    if(mod_sel >= mod_n) return;
    int v = mod_var[mod_sel], fi = -1;
    for(int i = 0; i < gt_nfn; i++)
        if(gt_yfn(i) && uses(i, v)) { if(fi >= 0) return; fi = i; }     /* (in one graph only) */
    if(fi < 0) return;
    sl_fi = fi;
    sl_var = v;
    uint32_t key = 2166136261u;
    for(int u = 0; u < 26; u++) if(u != v) key = (key ^ (uint32_t)(int64_t)(ev_vars[u].d * 4096)) * 16777619u;
    key = ((key ^ (uint32_t)(v * 64 + fi)) * 16777619u) ^ (uint32_t)(int64_t)(gt_xmin * 4096 + gt_xmax * 8192) ^ 1;
    bool memo = gt_memo(true);
    if(rl.key != key) { rl.kind = classify(); rl.key = key; }       /* (as soon as a letter is picked: its first step is quick then) */
    double L0 = gt_modify.old[v];
    bool say = gt_modify.prev && L0 != ev_vars[v].d;
    for(int u = 0; u < 26 && say; u++) if(u != v && uses(fi, u) && gt_modify.old[u] != ev_vars[u].d) say = false;
    if(!say) { gt_memo(memo); return; }
    double L = ev_vars[v].d;
    /* (speed: the graph as it was is the last key's graph as it is) */
    static struct { uint32_t key; double y[NP]; bool yo[NP]; } at[2];
    static int cur;
    uint32_t now[2] = { 2166136261u, 2166136261u };             /* all the letters: before, now */
    for(int n = 0; n < 2; n++) {
        for(int u = 0; u < 26; u++) {
            double val = u == v && !n ? L0 : ev_vars[u].d;
            for(unsigned k = 0; k < sizeof val; k++) now[n] = (now[n] ^ ((uint8_t const *)&val)[k]) * 16777619u;
        }
        now[n] = (now[n] ^ rl_start ^ fi) * 16777619u ^ (uint32_t)(int64_t)(gt_xmin * 4096 + gt_xmax * 8192);
    }
    int b = at[cur].key == now[0] ? cur : at[!cur].key == now[0] ? !cur : -1;
    if(b < 0) {
        b = cur;
        at[b].key = now[0];
        for(int j = 0; j < NP; j++) at[b].y[j] = fat(L0, xs[j], &at[b].yo[j]);
    }
    if(at[!b].key != now[1]) {
        at[!b].key = now[1];
        for(int j = 0; j < NP; j++) at[!b].y[j] = fat(L, xs[j], &at[!b].yo[j]);
    }
    cur = !b;
    sl_say(L0, at[b].y, at[b].yo, L, at[!b].y, at[!b].yo);
    gt_memo(memo);
}
static void sl_say(double L0, double const *y0, bool const *yo0, double L, double const *y, bool const *yo)
{
    double d, d0;
    char l1[48] = "", l2[48] = "", a[24], b[24];
    int top = gt_modify.fi >= 0 && gt_set.showeq ? 42 : 24;
    if(rl.kind == R_TY || rl.kind == R_TX) {
        if(rl.kind == R_TY ? !shifted(R_TY, y, yo, &d) || !shifted(R_TY, y0, yo0, &d0) : !moved(R_TX, L, y, yo) || !moved(R_TX, L0, y0, yo0)) return;
        if(rl.kind == R_TY && sl_near(d, d0)) return;
        sl_num(rl.kind == R_TY ? 0 : -rl.k * (L - L0), a, sizeof a);
        sl_num(rl.kind == R_TY ? sl_snap(d - d0) : 0, b, sizeof b);
        char const *t = "Translation by the vector";
        gt_readout(0, top + 8, OS_BLACK, t);
        sl_vector(os_text_width(OSF_MENU, t) + 10, top, a, b);
        return;
    }
    if(rl.kind == R_SY) { if(!shifted(R_SY, y, yo, &d) || !shifted(R_SY, y0, yo0, &d0)) return; }
    else if(rl.kind == R_SX) {
        if(L == 0 || L0 == 0 || !moved(R_SX, L, y, yo) || !moved(R_SX, L0, y0, yo0)) return;
        d = rl.inv ? L : 1 / L; d0 = rl.inv ? L0 : 1 / L0;
    }
    else return;
    if(d == 0 || d0 == 0) return;           /* (from or to the flat line at 0: no stretch does that) */
    d = sl_snap(d / d0);
    if(sl_near(d, 1)) return;
    /* the line that stays put: the axis, or (a translation in the formula too) the line y=h or x=x0 */
    bool sy = rl.kind == R_SY;
    double at = sy ? rl.h : rl.x0;
    char line[24];
    sl_num(at, b, sizeof b);
    if(sl_near(at, 0)) snprintf(line, sizeof line, "%s-axis", sy ? "x" : "y");
    else snprintf(line, sizeof line, "line %s=%s", sy ? "y" : "x", b);
    sl_num(fabs(d), a, sizeof a);
    if(sl_near(d, -1)) snprintf(l1, sizeof l1, "Reflection in the %s", line);
    else if(d < 0) {
        snprintf(l1, sizeof l1, "Reflection in the %s and a stretch", line);
        snprintf(l2, sizeof l2, "parallel to the %s-axis, scale factor %s", sy ? "y" : "x", a);
    }
    else {
        snprintf(l1, sizeof l1, "Stretch parallel to the %s-axis,", sy ? "y" : "x");
        if(sl_near(at, 0)) snprintf(l2, sizeof l2, "scale factor %s", a);
        else snprintf(l2, sizeof l2, "scale factor %s, with %s fixed", a, line + 5);
    }
    gt_readout(0, top, OS_BLACK, l1);
    if(l2[0]) gt_readout(0, top + 16, OS_BLACK, l2);
}
/* the bar: the range's ends, 0 when it is inside, the value's thumb in the row's colour */
static void sl_bar(int x, int y, int v, uint16_t col)
{
    double lo = lo_of(v), hi = hi_of(v), d = ev_vars[v].d;
    int yc = y + 8, w = 80;
    for(int c = -1; c <= w + 1; c++) { gt_plot(x + c, yc - 1, OS_WHITE); gt_plot(x + c, yc + 1, OS_WHITE); }
    for(int c = 0; c <= w; c++) gt_plot(x + c, yc, OS_BLACK);
    int z = lo < 0 && hi > 0 ? x + (int)lround(-lo / (hi - lo) * w) : -1;
    for(int r = -3; r <= 3; r++) {
        gt_plot(x, yc + r, OS_BLACK);
        gt_plot(x + w, yc + r, OS_BLACK);
        if(z >= 0 && r >= -2 && r <= 2) gt_plot(z, yc + r, OS_BLACK);
    }
    int t = x + (hi > lo ? (int)lround((d - lo) / (hi - lo) * w) : 0);
    for(int r = -6; r <= 6; r++)
        for(int c = -4; c <= 4; c++) {
            bool edge = abs(r) == 6 || abs(c) == 4, corner = abs(r) >= 5 && abs(c) >= 3;
            if(!corner) gt_plot(t + c, yc + r, edge ? OS_WHITE : col);
        }
}

static void modify_screen(void)
{
    static uint8_t const mark[7] = { 2, 4, 6, 7, 6, 4, 2 };
    gt_draw_bare();
    gt_status_prompt(mod_sel == mod_n ? "Direct input only" : "Use [\xe6\x90]/[\xe6\x91]keys, or input.");
    if(gt_modify.fi >= 0) gt_fn_label(gt_modify.fi);      /* only one graph: named */
    int bx = 0;
    for(int i = 0; i <= mod_n; i++) {
        int y = at_bottom(199 - 15 * (mod_n - i));
        char t[40], a[24];
        double v = i < mod_n ? ev_vars[mod_var[i]].d : mod_step;
        gt_num_text(v, a, sizeof a);
        uint16_t col = i == mod_sel ? 0xf81f : i == mod_n ? 0x001f : OS_BLACK;
        if(i < mod_n) {         /* (measured: the letter has 13 px) */
            snprintf(t, sizeof t, "%c", m2_shown_letter('A' + mod_var[i]));       /* V110SLIDER: a, as the formula draws it */
            gt_readout(11, y, col, t);
            snprintf(t, sizeof t, "=%s", a);
            gt_readout(24, y, col, t);
            int w = 24 + os_text_width(OSF_MENU, t) + 12;
            if(w > bx) bx = w;
        }
        else {
            snprintf(t, sizeof t, "Step=%s", a);
            gt_readout(10, y, col, t);
        }
        if(i == mod_sel)
            for(int r = 0; r < 7; r++)
                for(int b = 0; b < mark[r]; b++) gt_plot(2 + b, y + 4 + r, 0xf81f);
    }
    gt_readout(at_right(379) - os_text_width(OSF_MENU, "MODIFY"), at_bottom(174), OS_BLACK, "MODIFY");
    if(!os_extras) return;
    for(int i = 0; i < mod_n; i++)
        sl_bar(bx, at_bottom(199 - 15 * (mod_n - i)), mod_var[i], i == mod_sel ? 0xf81f : OS_BLACK);
    sl_words();
}

/* a letter that multiplies its graph and is 0 starts at 1 (the others that are 0 taken as 1 meanwhile) */
static void sl_starts(void)
{
    value_t *keep = gt_vars_spare;
    for(int i = 0; i < mod_n; i++) {
        int v = mod_var[i], fi = -1;
        if(ev_vars[v].d != 0) continue;
        for(int f = 0; f < gt_nfn && fi < 0; f++) if(gt_yfn(f) && uses(f, v)) fi = f;
        if(fi < 0) {            /* CRITGRAPHFIX: x^2+y^2=a with a=0 is a point, or nothing: from 1 */
            for(int f = 0; f < gt_nfn && fi < 0; f++) if(gt_fn[f].type == GT_EQ && gt_slides(f) && uses(f, v)) fi = f;
            if(fi < 0) continue;
            memcpy(keep, ev_vars, sizeof gt_vars_spare);
            for(int k = 0; k < mod_n; k++) if(k != i && ev_vars[mod_var[k]].d == 0) gt_set_var(mod_var[k], 1);
            int n0 = gt_eq_pieces(fi), n1;
            gt_set_var(v, 1);
            n1 = n0 > 4 ? 0 : gt_eq_pieces(fi);
            memcpy(ev_vars, keep, sizeof gt_vars_spare);
            if(n0 <= 4 && n1 > 4) vars_set_alpha_d(v, 1);
            continue;
        }
        memcpy(keep, ev_vars, sizeof gt_vars_spare);
        bool memo = gt_memo(true);
        for(int k = 0; k < mod_n; k++) if(k != i && ev_vars[mod_var[k]].d == 0) gt_set_var(mod_var[k], 1);
        sl_fi = fi;
        sl_var = v;
        int c = 0, flat0 = 1, flat1 = 1;
        double f0 = 0, f1 = 0;
        for(int j = 0; j < NP; j++) {
            bool a, b;
            double x = gt_xmin + (j + 0.5731) * (gt_xmax - gt_xmin) / NP, y0 = fat(0, x, &a), y1 = fat(1, x, &b);
            if(!a || !b) continue;
            if(!c++) { f0 = y0; f1 = y1; }
            flat0 &= sl_near(y0, f0);
            flat1 &= sl_near(y1, f1);
        }
        gt_memo(memo);
        memcpy(ev_vars, keep, sizeof gt_vars_spare);
        if(c >= 4 && flat0 && !flat1) vars_set_alpha_d(v, 1);
    }
}

/* TOOLS > Slider Range (V110SLIDER): the picked letter's amin and amax, in View Window's form */
static void sl_range(int v, void (*under)(void))
{
    static char n[2][8], t[2][24];
    static popitem_t it[2];
    int sel = 0;
    snprintf(n[0], 8, "%cmin", m2_shown_letter('A' + v));
    snprintf(n[1], 8, "%cmax", m2_shown_letter('A' + v));
    while(1) {
        double lo = sl_lo[v] < sl_hi[v] ? sl_lo[v] : -5, hi = sl_lo[v] < sl_hi[v] ? sl_hi[v] : 5;
        gt_value_text(lo, t[0], 24);
        gt_value_text(hi, t[1], 24);
        it[0] = (popitem_t){ n[0], t[0], POP_VALUE };
        it[1] = (popitem_t){ n[1], t[1], POP_VALUE };
        gt_pill_set(-1, false);
        sel = gt_form_run("Slider Range", it, 2, sel, under);
        if(sel < 0) return;
        gt_form.title = "Slider Range"; gt_form.it = it; gt_form.n = 2; gt_form.sel = popup_from; gt_form.under = under;
        char lab[10];
        snprintf(lab, sizeof lab, "%s:", n[sel]);
        double val = sel ? hi : lo;
        if(gt_form_edit(lab, &val) && (sel ? lo < val : val < hi)) {
            sl_lo[v] = sel ? lo : val;
            sl_hi[v] = sel ? val : hi;
            sl_save();
            if(sel < 1) sel++;
        }
    }
}

/* the values go into the shared store, the one before kept for the thin curve */
static void change(int v, double d)
{
    for(int i = 0; i < 26; i++) gt_modify.old[i] = ev_vars[i].d;
    gt_modify.prev = true;
    vars_set_alpha_d(v, d);
}

/* Copy (measured): the graph is picked, then the function memory it goes
   into, one not in use */
static popitem_t copy_it[NFUNC];
static int copy_sel;

/* behind the list: the graph with the picking prompt still up, or Modify as it was (one graph: measured) */
static bool copy_one;
static void copy_behind(void)
{
    if(copy_one) { modify_screen(); return; }
    gt_draw_bare();
    os_status(&img_gt_status_select);
}
static void copy_list(void) { popup_draw("Copy", copy_it, NFUNC, copy_sel, copy_behind); }

/* V110AUDITGRAPH (measured): a copy has the numbers in it, not the letters (it kept A and B, so it moved with the
   first), and is not drawn: Ax²+B is 2x²+3; in brackets below 0 or after what it multiplies: x(3), (-2)² */
static void put_values(expr_t *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        expr_t *sub[4] = { it->a, it->b, it->c, it->d };
        for(int q = 0; q < 4; q++) if(sub[q]) put_values(sub[q]);
        if(it->kind != IT_CHAR || it->code < 'A' || it->code > 'Z') continue;
        bool ours = false;
        for(int q = 0; q < mod_n; q++) ours |= mod_var[q] == it->code - 'A';
        if(!ours) continue;
        double v = ev_vars[it->code - 'A'].d;
        bool e10 = v != 0 && (fabs(v) < 0.01 || fabs(v) >= 1e10);
        int before = !i ? '(' : it[-1].kind == IT_CHAR ? it[-1].code : 0;
        bool br = v < 0 || e10 || !(before == '(' || before == '+' || before == '-' || before == 0x87 || before == 0x89 || before == 0x99
            || before == 0xA9 || before == 0xB9 || before == ',' || m2_opens(before));
        cursor_t c = { e, i };
        m2_delete_range(e, i, i + 1);
        if(br) m2_insert_char(&c, '(');
        expr_t *n = m2_new(NULL, 0, false);
        if(e10) conic_value_expr(n, v);
        else {
            char t[24];
            cursor_t nc = { n, 0 };
            ev_num_text(v, 10, (char)0x87, t, sizeof t);
            m2_insert_string(&nc, t);
        }
        m2_insert_expr(&c, n);
        m2_free(n);
        if(br) m2_insert_char(&c, ')');
        i = c.pos - 1;
    }
}

static void modify_copy(int fi)
{
    copy_one = gt_modify.fi >= 0;       /* (V110AUDITGRAPH, measured: asked only with letters in several) */
    if(!copy_one) fi = gt_pick_plain(fi, "Copy", 174);
    if(fi < 0) return;
    static char text[NFUNC][40];
    for(int i = 0; i < NFUNC; i++) {
        char lin[32] = "";
        if(i < gt_nfn) m2_to_shown(gt_fn[i].e, lin, sizeof lin);       /* EZ3 */
        snprintf(text[i], sizeof text[i], "\xE6\xF1%d: %s", i + 1, lin);
        copy_it[i] = (popitem_t){ text[i], NULL, 0 };
    }
    copy_sel = 0;
    while(fi >= 0 && (copy_sel = popup_list("Copy", copy_it, NFUNC, copy_sel, copy_behind)) >= 0) {
        if(copy_sel >= gt_nfn || m2_empty(gt_fn[copy_sel].e) || !gt_fn[copy_sel].on) {      /* (measured: over one that is not drawn too) */
            gt_fn_copy(fi, copy_sel);
            put_values(gt_fn[copy_sel].e);
            gt_fn[copy_sel].on = false;
            break;
        }
        popup_message("Expression in use", NULL, copy_list);
        key_wait();
    }
}

/* Modify's own Tools (measured): Copy, Zoom, Pan */
/* (V110SLIDER, CG100+'s extras: a 4th, Slider Range, for the picked letter) */
static void gt_modify_tools(int first, int v, void (*under)(void))
{
    static popitem_t const tl[4] = { { "Copy", NULL, 0 }, { "Zoom", NULL, POP_CHEVRON }, { "Pan", NULL, 0 }, { "Slider Range", NULL, 0 } };
    int t = 0;
    while((t = popup_list("Tools", tl, os_extras ? 4 : 3, t, under)) >= 0) {
        if(t == 3) sl_range(v, under);
        if(t == 0) modify_copy(first);
        if(t == 1 && !gt_zoom_menu(under)) continue;
        if(t == 2) gt_pan();
        return;
    }
}

/* False if no graph that is on has a letter in it */
bool gt_modify_run(void)
{
    int first = -1;
    int graphs = find_letters(&first);
    if(!graphs) return false;
    vars_init();
    mod_sel = 0;
    gt_modify.on = true;
    gt_modify.fast = os_extras;          /* V110SLIDER */
    gt_modify.fi = graphs == 1 ? first : -1;
    gt_modify.prev = false;
    rl.key = 0;
    rl_start++;
    if(os_extras) { sl_load(); sl_starts(); }
    key_wait_release();
    while(1) {
        modify_screen();
        dupdate();
        int k = key_wait();
        bool enter = k == K_EXE || k == K_OK;       /* V110AUDITGRAPH (measured): the lit value's empty box */
        if(leaves(k) && !enter) break;
        if(k == K_TOOLS) gt_modify_tools(first, mod_var[mod_sel < mod_n ? mod_sel : mod_n - 1], modify_screen);
        if(k == K_UP || k == K_DOWN) mod_sel = list_step(k, mod_sel, mod_n + 1);
        if((k == K_LEFT || k == K_RIGHT) && mod_sel < mod_n) {
            int u = mod_var[mod_sel];
            double was = ev_vars[u].d, v = was + (k == K_RIGHT ? mod_step : -mod_step);
            if(fabs(v) < 1e-9 * fabs(mod_step)) v = 0;
            if(os_extras) {                 /* V110SLIDER: the bar's ends stop it */
                double lo = lo_of(u), hi = hi_of(u);
                if(v > hi) v = hi;
                if(v < lo) v = lo;
                if(v == was) continue;
            }
            change(u, v);
        }
        /* (V110AUDITGRAPH, measured: every key that types, but + and -: with the extras on - starts a number) */
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(enter || (popup_value_key(k) && (keypad_mod() || (k != K_PLUS && (os_extras || k != K_MINUS))))) {
            char label[8];
            if(mod_sel < mod_n) snprintf(label, sizeof label, "%c:", m2_shown_letter('A' + mod_var[mod_sel]));
            else snprintf(label, sizeof label, "Step:");
            double v;
            if(gt_ask_number(label, &v, enter ? -1 : k, modify_screen)) {
                if(mod_sel < mod_n) {
                    int u = mod_var[mod_sel];
                    double l = sl_lo[u] < sl_hi[u] ? sl_lo[u] : -5, h = sl_lo[u] < sl_hi[u] ? sl_hi[u] : 5;
                    change(u, v);
                    if(os_extras && (v < l || v > h)) { sl_lo[u] = v < l ? v : l; sl_hi[u] = v > h ? v : h; sl_save(); }   /* V110SLIDER: typed outside: the range takes it in */
                }
                else if(v > 0) { mod_step = v; if(os_extras) sl_save(); }
            }
        }
    }
    gt_modify.on = false;
    return true;
}
