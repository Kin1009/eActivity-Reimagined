/* CG100+: Graph&Table, the Graph tab and the graph-window helpers.

   Graph tab: the plot covers x 3-381 and rows 27-213 for the window
   (under the tab bar too); 3 px curves in pure blue, red, green; axes black
   with 3 px ticks at each scale step. Standard window: -10..10 both ways.
   Full Screen: the frame is the whole panel (os.h). Lists, tables and their
   markers hang on the real edges. The graph keeps the window's scales and
   keeps it centred, and the plot goes on to the panel's sides and from the
   status bar to the bottom edge (PX0..PY1), so more of the plane shows
   around it; labels, sketches and pointers go there too. G-Solve, Zoom and
   the View Window still work on the window alone. */
#include "gt.h"
#include "letters.h"
#include "theme.h"


int gt_shade_fn = -1, gt_shade_fn2 = -1;     /* ∫dx: down to the axis, or to graph 2 */
double gt_shade_lo, gt_shade_hi;
bool gt_guide_on;
double gt_guide_x, gt_guide_y;
bool gt_no_tabs;
bool gt_bare_axes;            /* Recursion: no x, y letters, no x numbers that do not fit */
bool gt_graph_full;           /* after a tool: the tab bar stays away */
void (*gt_extra_draw)(void);  /* V110CONIC: drawn over the curves (Conic Graphs' curve and kept lines) */
void (*gt_tabs_draw)(void);   /* V110CONIC: the tab bar in place of Graph&Table's */
void (*gt_under_draw)(void);    /* V110DYNA: under the grid */
void (*gt_split_right)(void);   /* V110KEYS: Recursion's table in the half window */
void (*gt_data_under)(void);   /* V110KEYS: ... and what goes under the grid */
void (*gt_data_draw)(void);    /* V110KEYS: Statistics' graphs, drawn as the curves are (in the kept picture) */
uint32_t gt_data_key;          /* ... their part of its number: another one when they change */
bool gt_plain_axes;            /* ... no grid, x ticks, numbers or letters (a bar graph) */
bool gt_no_y;                  /* ... no "y" at the y axis (measured: a graph of one variable) */
void (*gt_status_draw)(void);  /* V110CONIC: the status bar in place of Graph&Table's */
#define NMARK 16
double gt_mark_x[NMARK], gt_mark_y[NMARK];
bool gt_mark_left[NMARK];     /* which side of the point its label is */
int8_t gt_mark_dy[NMARK];
int gt_nmark;                 /* points kept with OK in Trace and Sketch */           /* trace/G-Solve: no tab bar, the graph goes to the bottom */
int gt_hilite = -1, gt_hilite2 = -1, gt_label2 = -1;        /* G-Solve graph selection: this one is drawn yellow */
double gt_xmin = -6.3, gt_xmax = 6.3, gt_xscl = 1, gt_ymin = -3.1, gt_ymax = 3.1, gt_yscl = 1;
/* A status bar with a prompt: the battery stays, the text starts at x 39 */
void gt_status_prompt(char const *text)
{
    drect(FR_X, FR_Y, FR_X + FR_W - 1, FR_Y + 22, OS_BLACK);
    dsubimage(FR_X, FR_Y, &img_gt_status_select, 0, 0, 30, 23, DIMAGE_NONE);
    os_text(FR_X + 39, FR_Y + 3, OSF_MENU, OS_WHITE, text);
}

//--- Graph tab ------------------------------------------------------------------


/* (a value exactly between two dots goes up, whatever the last bits say:
   measured on the ticks after a cursor-key move) */
int gt_to_px(double v) { return !(v > -20000) ? -20000 : v > 20000 ? 20000 : (int)floor(v + 0.5 + 1e-7); }
int gt_sx(double x) { return GX0 + gt_to_px((x - gt_xmin) / (gt_xmax - gt_xmin) * (GX1 - GX0)); }
int gt_sy(double y) { return GY1 - gt_to_px((y - gt_ymin) / (gt_ymax - gt_ymin) * (GY1 - GY0)); }

/* V1GRAPH: a column's x (a row's y) rounded to 12 digits of the window's width, as the OS's
   decimal sums give it: x = -6.3 + 249 x 12.6/378 is 2.0000000000000009 in binary, so
   sqrt(4-x^2) had no value at the circle's end (a gap at x=2, Trace "Y=" blank, the
   root at 2 Not Found), where the OS has exactly 2 and draws down to the axis */
double gt_clean(double v, double span)
{
    static double last = 0, p = 1;
    if(!(span > 0)) return v;
    if(span != last) {
        int k = 12 - (int)floor(log10(span));
        p = 1;
        for(int i = 0; i < k && i < 300; i++) p *= 10;
        last = span;
        if(k < 0) p = 0;
    }
    if(p == 0) return v;
    double s = v * p;
    if(!(fabs(s) < 9e15)) return v;
    return round(s) / p;
}
static double frac_col_x(double col) { return gt_clean(gt_xmin + (col - GX0) * (gt_xmax - gt_xmin) / (GX1 - GX0), gt_xmax - gt_xmin); }
/* the x of a column and the y of a row */
double gt_col_x(int col) { return frac_col_x(col); }
double gt_row_y(int row) { return gt_clean(gt_ymin + (GY1 - row) * (gt_ymax - gt_ymin) / (GY1 - GY0), gt_ymax - gt_ymin); }

static void clamp(int *v, int lo, int hi)
{
    if(*v < lo) *v = lo;
    if(*v > hi) *v = hi;
}

bool gt_split_live;              /* V1APPS3: the half window's own tools (gt_split_enter) */
static void plot(int x, int y, uint16_t c)
{
    if(gt_split_live && x > GX0 + GT_SPLIT_W) return;      /* V1APPS3: not over the table */
    if(x >= 0 && x < FR_W && y >= 23 && y < FR_H)
        gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}

static int brush = 1;      /* a line's half width: 0 thin, 1 normal, 2 thick */
static void dot3(int x, int y, uint16_t c)
{
    /* thick lines stay inside the plot, columns 3..381 and rows 27..213
       (measured: at the bottom a dot centred below it is not drawn at all) */
    if(y > PY1 + gt_dyna) return;           /* (measured: in Dyna Graph one a row below still shows its top) */
    int r = brush;
    /* OPT1: the square clipped once, not each of its pixels tested (one colour: the same pixels) */
    int x0 = x - r < PX0 ? PX0 : x - r, x1 = x + r > PX1 ? PX1 : x + r;
    int y0 = y - r < PY0 ? PY0 : y - r, y1 = y + r > PY1 ? PY1 : y + r;
    for(int yy = y0; yy <= y1; yy++) for(int xx = x0; xx <= x1; xx++) plot(xx, yy, c);
}

static void seg3(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sxs = x0 < x1 ? 1 : -1, sys = y0 < y1 ? 1 : -1, e = dx + dy;
    while(1) {
        dot3(x0, y0, c);
        if(x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if(e2 >= dy) { e += dy; x0 += sxs; }
        if(e2 <= dx) { e += dx; y0 += sys; }
    }
}

/* The OS's graph line (measured, exact on y=x²-2x-3, sin x and 2x+1): the
   curve is sampled every third column from column 3, and the samples are
   joined by 3 px lines; where a line passes exactly between two pixels it
   takes the one nearer its first point */
void gt_curve_line(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0), ix = x1 < x0 ? -1 : 1, iy = y1 < y0 ? -1 : 1;
    int n = dx > dy ? dx : dy, m = dx > dy ? dy : dx;
    dot3(x0, y0, c);
    for(int k = 1; k <= n; k++) {
        int j = (2 * k * m + n - 1) / (2 * n);
        if(dy >= dx) dot3(x0 + ix * j, y0 + iy * k, c);
        else dot3(x0 + ix * k, y0 + iy * j, c);
    }
}

int gt_gw = GW;
static bool split_draw;         /* GT4: drawing the Table tab's half window */
static uint32_t eval_wrote;     /* the variables gt_eval has set (the kept picture puts them back) */
static bool memo_on;
static expr_t const *memo_e;
static char memo[256];

/* GT4: a y= row's own forms (the manual's "special format input"), the text
   rewritten for member m of the row's family (gt_member):
     "x^2,[0,2]"          a domain: no value outside 0..2
     "Ax^2-1,[A=1,2,3]"   a parameter list: one curve per value, A set to it
     "Ax^2-1(A=1)"        one value
     "{1,2,3}x^2"         a list in the formula: one curve per element
   Measured: each family member is drawn (the row's colour, then the next ones
   of the cycle), Trace's UP / DOWN go through them; the Table of such a row
   is "Invalid Graph Type". Returns the number of members (1 for a plain
   row), 0 when the form is wrong (Syntax / Dimension: nothing drawn). */
int gt_member;
bool gt_dim_hit;                        /* APPS1: a row's lists of different lengths were met (Dimension ERROR) */
static bool dim_bad;
typedef struct { bool dom; double lo, hi; int var; double val; } rowform_t;
static int top_split(char *s, char **parts, int max)     /* at the top-level commas, in place */
{
    int n = 0, depth = 0;
    parts[n++] = s;
    for(char *p = s; *p; p++) {
        if(*p == '(' || *p == '[' || *p == '{') depth++;
        else if(*p == ')' || *p == ']' || *p == '}') depth--;
        else if(*p == ',' && depth == 0) { *p = 0; if(n < max) parts[n++] = p + 1; else return 0; }
    }
    return n;
}
static int row_form(char *a, int size, int m, rowform_t *f)
{
    f->dom = false; f->var = -1;
    if(!strchr(a, ',') && !strchr(a, '{') && !strstr(a, "=")) return 1;
    int n = 1, len = (int)strlen(a), depth = 0;
    char tmp[256], *parts[24];
    /* ", [ ... ]" at the end */
    for(int i = 0; i < len; i++) {
        char c = a[i];
        if(c == '(' || c == '[' || c == '{') depth++;
        else if(c == ')' || c == ']' || c == '}') depth--;
        else if(c == ',' && depth == 0) {
            if(a[i + 1] != '[' || a[len - 1] != ']') return 0;
            snprintf(tmp, sizeof tmp, "%s", a + i + 2);
            tmp[strlen(tmp) - 1] = 0;
            a[i] = 0;
            len = i;
            if(tmp[0] >= 'A' && tmp[0] <= 'Z' && tmp[1] == '=') {
                int k = top_split(tmp + 2, parts, 24);
                if(!k) return 0;
                n = k;
                f->var = tmp[0] - 'A';
                if(!ev_value(parts[m < k ? m : 0], &f->val)) return 0;
            }
            else {
                if(top_split(tmp, parts, 24) != 2) return 0;
                if(!ev_value(parts[0], &f->lo) || !ev_value(parts[1], &f->hi)) return 0;
                f->dom = true;
            }
            break;
        }
    }
    /* "(A=1)" at the end */
    if(f->var < 0 && len > 4 && a[len - 1] == ')') {
        int d = 0, i = len - 1;
        for(; i >= 0; i--) { if(a[i] == ')') d++; else if(a[i] == '(' && !--d) break; }
        if(i >= 0 && a[i + 1] >= 'A' && a[i + 1] <= 'Z' && a[i + 2] == '=') {
            a[len - 1] = 0;
            if(!ev_value(a + i + 3, &f->val)) return 0;
            f->var = a[i + 1] - 'A';
            a[i] = 0;
        }
    }
    /* lists: each {..} becomes its element m (all the same length) */
    if(strchr(a, '{')) {
        char out[256];
        int o = 0, nl = 0;
        for(char *p = a; *p && o < (int)sizeof out - 4; ) {
            if(*p != '{') { out[o++] = *p++; continue; }
            char *q = p + 1;
            int dd = 1;
            while(*q && dd) { if(*q == '{') dd++; else if(*q == '}') dd--; if(dd) q++; }
            if(!*q) return 0;
            *q = 0;
            snprintf(tmp, sizeof tmp, "%s", p + 1);
            int k = top_split(tmp, parts, 24);
            if(!k) return 0;
            if(nl && k != nl) { dim_bad = true; return 0; }     /* Dimension ERROR */
            nl = k;
            o += snprintf(out + o, sizeof out - o, "(%s)", parts[m < k ? m : 0]);
            if(o >= (int)sizeof out) return 0;
            p = q + 1;
        }
        out[o] = 0;
        snprintf(a, size, "%s", out);
        if(nl > n) n = nl;
    }
    return n;
}

/* the number of curves row i draws (GT4: 1, or its family's size; 0 none) */
int gt_members(int i)
{
    char a[256];
    rowform_t f;
    if(m2_empty(gt_fn[i].e)) return 0;
    m2_to_ascii(gt_fn[i].e, a, sizeof a);
    dim_bad = false;
    int n = row_form(a, sizeof a, 0, &f);
    if(!n && dim_bad) gt_dim_hit = true;
    return n > 20 ? 20 : n;
}
/* a domain or a family: the Table says Invalid Graph Type (measured) */
bool gt_has_form(int i)
{
    char a[256];
    rowform_t f;
    if(m2_empty(gt_fn[i].e)) return false;
    m2_to_ascii(gt_fn[i].e, a, sizeof a);
    int n = row_form(a, sizeof a, 0, &f);
    return n != 1 || f.dom || f.var >= 0;
}

/* V1GRAPH: a graph row that can't be read (2+, or an "=" in it: y1=x^2+Y^2=4) has no values: Syntax ERROR when
   it is drawn (measured); the "=" check is the OS's (Calculate reads it as a relation, 1 or 0) */
bool gt_syntax_hit;
static bool has_top_eq(char const *a)
{
    int depth = 0;
    for(; *a; a++) {
        if(*a == '(' || *a == '{' || *a == '[') depth++;
        else if(*a == ')' || *a == '}' || *a == ']') depth--;
        else if(*a == '=' && depth <= 0) return true;
    }
    return false;
}
/* e's value with variable var (ev_vars: x 26, theta 27, T 19, Y 24) set to v */
/* V110TRACE: values past 1e9 count (locating an asymptote: its x from where the values really end) */
static bool gt_eval_nocap;
/* V110SLIDER: the formula's text made once for many values outside a curve (Modify's words); returns what it was */
bool gt_memo(bool on)
{
    bool was = memo_on;
    memo_on = on;
    memo_e = NULL;
    return was;
}
double gt_eval(expr_t const *e, int var, double v, bool *ok)
{
    char ascii[256];
    char const *a = ascii;
    /* speed: while one curve is drawn (y_curve) its formula's text is made
       once, not for every point; a formula used inside it (y1 in y2) is not kept */
    static int depth, memo_m, memo_n;
    static bool memo_eq;
    static rowform_t memo_f;
    rowform_t f;
    int n;
    bool eq;
    if(memo_on && !depth) {
        if(e != memo_e || gt_member != memo_m) {
            m2_to_ascii(e, memo, sizeof memo);
            memo_eq = has_top_eq(memo);
            memo_n = row_form(memo, sizeof memo, gt_member, &memo_f);
            memo_e = e; memo_m = gt_member;
        }
        a = memo; f = memo_f; n = memo_n; eq = memo_eq;
    }
    else {
        m2_to_ascii(e, ascii, sizeof ascii);
        eq = has_top_eq(ascii);
        n = row_form(ascii, sizeof ascii, gt_member, &f);
    }
    if(eq) { gt_syntax_hit = true; *ok = false; return 0; }
    if(!n || gt_member >= n || (f.dom && !(v >= f.lo && v <= f.hi))) { *ok = false; return 0; }
    eval_wrote |= 1u << var;
    ev_vars[var].d = v; ev_vars[var].exact = false; ev_vars[var].n = 0; ev_vars[var].im = 0;
    value_t keep;
    if(f.var >= 0) {
        keep = ev_vars[f.var];
        ev_vars[f.var].d = f.val; ev_vars[f.var].exact = false; ev_vars[f.var].n = 0; ev_vars[f.var].im = 0;
    }
    double r;
    depth++;
    *ok = ev_value(a, &r) && !isnan(r) && (gt_eval_nocap || fabs(r) < 1e9);
    if(ev_value_err == EV_SYNTAX) gt_syntax_hit = true;
    depth--;
    if(f.var >= 0) ev_vars[f.var] = keep;
    return r;
}

double gt_fval(int i, double x, bool *ok) { return gt_eval(gt_fn[i].e, 26, x, ok); }
/* V110AUDITGRAPH: the value to read (Trace, the Table), however large: from 10^9 on it was ERROR (e^x at 21) */
double gt_eval_any(expr_t const *e, int var, double x, bool *ok)
{
    bool was = gt_eval_nocap;
    gt_eval_nocap = true;
    double y = gt_eval(e, var, x, ok);
    gt_eval_nocap = was;
    return y;
}
double gt_fval_any(int i, double x, bool *ok) { return gt_eval_any(gt_fn[i].e, 26, x, ok); }

/* r=, Param and X= graphs: r(theta) and (Xt(T), Yt(T)) over the View
   Window's T range, X(Y) row by row; joined like y= graphs (not measured) */
static double tmin = 0, tmax = 2 * M_PI, tpitch = M_PI / 50;

/* CG100+ (UX2): an Equation row, lhs = rhs in x and Y. Its two sides as text. */
bool gt_eq_sides(expr_t const *e, char *l, char *r, int size)
{
    m2_to_ascii(e, l, size);
    int depth = 0;
    for(char *p = l; *p; p++) {
        if(*p == '(' || *p == '{' || *p == '[') depth++;
        else if(*p == ')' || *p == '}' || *p == ']') depth--;
        else if(*p == '=' && depth == 0) {
            *p = 0;
            snprintf(r, size, "%s", p + 1);
            return l[0] && r[0];
        }
    }
    return false;
}
#define eq_sides gt_eq_sides
double gt_eq_f(char const *l, char const *r, double x, double y, bool *ok)
{
    double a = 0, b = 0;
    eval_wrote |= (1u << 26) | (1u << 24);
    ev_vars[26].d = x; ev_vars[26].exact = false; ev_vars[26].n = 0; ev_vars[26].im = 0;
    ev_vars[24].d = y; ev_vars[24].exact = false; ev_vars[24].n = 0; ev_vars[24].im = 0;
    *ok = ev_value(l, &a) && ev_value(r, &b) && !isnan(a - b) && fabs(a - b) < 1e12;
    return a - b;
}

/* V110IMPLICIT (CG100+): an Equation row, any relation in x and Y (x^2+y^2=9, xy=4, y^2=x^3-x, sin x=cos y,
   x^2/4+y^2/9<=1). The row is read as one text, lhs - rhs, whose values ev_box gives over a whole box of the
   plane at once (interval arithmetic, as HP's Advanced Graphing): a box where lhs - rhs can't be 0 holds no
   curve and is left at once, and the window is split in quarters only where it may be, down to boxes of 3
   dots, where the curve is joined through the box's edges at the sign changes (marching squares; a saddle's
   middle value says which corners join). A box that may only touch 0 (a double root, (x-y)^2=0, the lone
   point of x^2+y^2=0) or that reaches the edge of where the row has values is looked at dot by dot. A text
   the boxes can't read (a long one, nCr, a list) is worked out point by point (ev_value) in boxes of 6. */
static char eq_txt[200];
static int eq_rel;                  /* gt_rel_text's index: 0 =, 1 >, 2 <, 3 >=, 4 <= */
static double frac_row_y(double row) { return gt_clean(gt_ymin + (GY1 - row) * (gt_ymax - gt_ymin) / (GY1 - GY0), gt_ymax - gt_ymin); }
/* row i as eq_txt and eq_rel; false: not an Equation row with one relation */
static bool eq_prep(int i)
{
    char a[200];
    if(gt_fn[i].type != GT_EQ || m2_empty(gt_fn[i].e)) return false;
    m2_to_ascii(gt_fn[i].e, a, sizeof a);
    int depth = 0;
    for(char *p = a; *p; p++) {
        if(*p == '(' || *p == '{' || *p == '[') depth++;
        else if(*p == ')' || *p == '}' || *p == ']') depth--;
        else if(!depth && (*p == '=' || *p == '<' || *p == '>')) {
            int k = *p == '=' ? 0 : *p == '>' ? 1 : 2, w = 1;
            if(p[1] == '=') k += 2, w = 2;
            else if(p[1] == '>') return false;          /* not equal */
            *p = 0;
            if(!a[0] || !p[w] || strpbrk(p + w, "=<>")) return false;
            snprintf(eq_txt, sizeof eq_txt, "(%s)-(%s)", a, p + w);
            eq_rel = k;
            return true;
        }
    }
    return false;
}
static void eq_set(double x, double y)
{
    eval_wrote |= (1u << 26) | (1u << 24);
    ev_vars[26].d = x; ev_vars[26].exact = false; ev_vars[26].n = 0; ev_vars[26].im = 0;
    ev_vars[24].d = y; ev_vars[24].exact = false; ev_vars[24].n = 0; ev_vars[24].im = 0;
}
/* lhs - rhs at a point of the plane (eq_ptx: of the text t) */
static bool eq_ptx(char const *t, double x, double y, double *f)
{
    double hi;
    int r = ev_box(t, x, x, y, y, f, &hi);
    if(r < 0) {
        eq_set(x, y);
        r = ev_value(t, f);
        if(!r && ev_value_err == EV_SYNTAX) gt_syntax_hit = true;
    }
    return r > 0 && fabs(*f) < 1e12;
}
static bool eq_pt(double x, double y, double *f) { return eq_ptx(eq_txt, x, y, f); }
/* ... at a point given in dots (columns and rows, fractions too), and over a box of dots */
static bool eq_dot(double u, double v, double *f) { return eq_pt(frac_col_x(u), frac_row_y(v), f); }
static int eq_box(double u0, double u1, double v0, double v1, double *lo, double *hi)
{
    return ev_box(eq_txt, frac_col_x(u0), frac_col_x(u1), frac_row_y(v1), frac_row_y(v0), lo, hi);
}
static void (*eq_out)(double u0, double v0, double u1, double v1);     /* a piece of the curve, in dots */
/* the boxes' corners worked out once (a box shares each with three others), while a curve is walked */
static struct eq_c { int key; bool ok; double f; } *eq_cache;
static bool eq_corner(int u, int v, double *f)
{
    int key = (u - PX0 + 3) / 3 * 128 + (v - PY0 + 3) / 3;
    struct eq_c *c = eq_cache ? &eq_cache[key & 1023] : NULL;
    if(c && c->key == key) { *f = c->f; return c->ok; }
    bool ok = eq_dot(u, v, f);
    if(c) *c = (struct eq_c){ key, ok, *f };
    return ok;
}
static uint8_t *eq_bits;            /* an inequality's dots (eq_fill) */
/* a sign change between dots (u0,v0) and (u1,v1) where a pole may be (1/x, tan x): the half with the change is
   kept while the boxes (every fourth halving) say a pole is in it; false: the values grow (near 0 they shrink),
   or still one in the last 3/4096 of a dot: a pole, not 0 */
static bool eq_edge(double u0, double v0, double u1, double v1, double f0, double f1, double *U, double *V)
{
    double m0 = fmax(fabs(f0), fabs(f1));
    for(int n = 0; ; n++) {
        double lo, hi, um = (u0 + u1) / 2, vm = (v0 + v1) / 2, fm;
        int r = n & 3 ? EV_BOX_JUMP : eq_box(fmin(u0, u1), fmax(u0, u1), fmin(v0, v1), fmax(v0, v1), &lo, &hi);
        if(r > 0 && !(r & EV_BOX_JUMP)) break;
        if(!r || n == 12 || fmin(fabs(f0), fabs(f1)) > m0 || !eq_dot(um, vm, &fm)) return false;
        if((fm < 0) == (f0 < 0)) u0 = um, v0 = vm, f0 = fm;
        else u1 = um, v1 = vm, f1 = fm;
    }
    double t = f0 / (f0 - f1);
    *U = u0 + t * (u1 - u0); *V = v0 + t * (v1 - v0);
    return true;
}
static void eq_leaf(int u, int v, int s, int r, double lo, double hi)
{
    static int8_t const cu[4] = { 0, 1, 1, 0 }, cv[4] = { 0, 0, 1, 1 };
    double f[4], pu[4], pv[4], m;
    bool ok[4];
    int n = 0;
    for(int k = 0; k < 4; k++) ok[k] = eq_corner(u + cu[k] * s, v + cv[k] * s, &f[k]);
    for(int k = 0; k < 4; k++) {
        int j = (k + 1) & 3;
        if(!ok[k] || !ok[j] || (f[k] < 0) == (f[j] < 0)) continue;
        double t = f[k] / (f[k] - f[j]), U = u + s * (cu[k] + t * (cu[j] - cu[k])), V = v + s * (cv[k] + t * (cv[j] - cv[k]));
        /* a jump (a pole) changes sign too: in a box, halved down to it; point by point, the value between is not small */
        if(r > 0 && (r & EV_BOX_JUMP) && !eq_edge(u + s * cu[k], v + s * cv[k], u + s * cu[j], v + s * cv[j], f[k], f[j], &U, &V)) continue;
        if(r < 0 && (!eq_dot(U, V, &m) || fabs(m) > 0.75 * fmax(fabs(f[k]), fabs(f[j])))) continue;
        pu[n] = U; pv[n] = V; n++;
    }
    if(n == 4 && eq_dot(u + s / 2.0, v + s / 2.0, &m) && (m < 0) != (f[0] < 0)) {
        eq_out(pu[3], pv[3], pu[0], pv[0]);
        eq_out(pu[1], pv[1], pu[2], pv[2]);
    }
    else if(n >= 2) {
        eq_out(pu[0], pv[0], pu[1], pv[1]);
        if(n == 4) eq_out(pu[2], pv[2], pu[3], pv[3]);
    }
    else if(r > 0 && (lo == 0 || hi == 0 || (r & (EV_BOX_PART | EV_BOX_JUMP)) == EV_BOX_PART))
        for(int k = 0; k < s * s; k++) {
            int a = u + k % s, b = v + k / s, r2 = eq_box(a - .45, a + .45, b - .45, b + .45, &lo, &hi);
            if(r2 > 0 && lo <= 0 && hi >= 0 && (lo == 0 || hi == 0 || (r2 & (EV_BOX_PART | EV_BOX_JUMP)) == EV_BOX_PART)) eq_out(a, b, a, b);
        }
}
static void eq_cell(int u, int v, int s)
{
    double lo = 0, hi = 0;
    int r = eq_box(u, u + s, v, v + s, &lo, &hi);
    if(!r || (r > 0 && (lo > 0 || hi < 0))) return;
    bool leaf = s <= 6;         /* boxes of 6 (in quarters of 3: their corners are cheaper than their own boxes) */
    if(r >= 0 || !leaf) s /= 2;
    for(int k = 0; k < (r < 0 && leaf ? 1 : 4); k++)
        if(leaf) eq_leaf(u + (k & 1) * s, v + (k >> 1) * s, s, r, lo, hi);
        else eq_cell(u + (k & 1) * s, v + (k >> 1) * s, s);
}
/* an inequality: the dots u..u+s-1, v..v+s-1 where it holds, set in eq_bits */
static bool holds(int rel, double a, double b);
static void eq_fill(int u, int v, int s)
{
    double lo, hi, f;
    int r = eq_box(u - .5, u + s - .5, v - .5, v + s - .5, &lo, &hi), w = PX1 - PX0 + 1;
    if(!r) return;
    bool all = r == EV_BOX_OK && holds(eq_rel, lo, 0) && holds(eq_rel, hi, 0);
    if(r == EV_BOX_OK && !all && !holds(eq_rel, lo, 0) && !holds(eq_rel, hi, 0)) return;
    if(!all && s > (r < 0 ? 4 : 1)) {
        s /= 2;
        for(int k = 0; k < 4; k++) eq_fill(u + (k & 1) * s, v + (k >> 1) * s, s);
        return;
    }
    if(!all && !(eq_dot(u + (s - 1) / 2.0, v + (s - 1) / 2.0, &f) && holds(eq_rel, f, 0))) return;
    for(int b = v; b < v + s && b <= PY1; b++)
        for(int a = u; a < u + s && a <= PX1; a++) {
            int k = (b - PY0) * w + a - PX0;
            eq_bits[k >> 3] |= 1 << (k & 7);
        }
}
/* every piece of row i's curve to eq_out (false: not an Equation row) */
static bool eq_walk(int i)
{
    if(!eq_prep(i)) return false;
    if((eq_cache = malloc(1024 * sizeof *eq_cache))) memset(eq_cache, 0xff, 1024 * sizeof *eq_cache);
    for(int v = PY0; v <= PY1; v += 48)
        for(int u = PX0; u <= PX1; u += 48) eq_cell(u, v, 48);
    free(eq_cache);
    eq_cache = NULL;
    return true;
}
static uint16_t eq_col;
static int eq_style, eq_n;
static void eq_draw(double u0, double v0, double u1, double v1)
{
    gt_step(eq_n++, (int)floor(u0 + .5), (int)floor(v0 + .5), (int)floor(u1 + .5), (int)floor(v1 + .5), eq_col, eq_style);
}
static void eq_curve(int i)
{
    eq_col = gt_fcol(i);
    eq_style = gt_fn[i].style;
    eq_n = 1;
    eq_out = eq_draw;
    if(!eq_walk(i)) gt_syntax_hit = true;       /* no relation, or two (as a y= row with two: Syntax ERROR) */
}

//--- V110IMPLICIT (CG100+): Trace along an Equation row's curve ---------------------------------------------
/* Each LEFT / RIGHT is 3 dots along the curve (the point put back on it by Newton's steps across it): round a
   closed curve, through its upright places; RIGHT goes on the way the last RIGHT went. It stops where the curve
   crosses an axis (ROOT, Y-ICEPT) and where its slope is 0 (MAX, MIN of y: the "stationary points" an implicit
   differentiation question asks for). Settings > Derivative gives dy/dx there, -(d/dx)/(d/dy) of lhs - rhs. */
static struct { double x, y, dx, dy; bool ok; int fi; char what[16]; } et = { .fi = -1 };
static double et_kx(void) { return (GX1 - GX0) / (gt_xmax - gt_xmin); }       /* dots a unit */
static double et_ky(void) { return (GY1 - GY0) / (gt_ymax - gt_ymin); }
/* the slope of lhs - rhs at (x, y), a dot to the right and up */
static bool et_grad(double x, double y, double *gx, double *gy)
{
    double hx = .25 / et_kx(), hy = .25 / et_ky(), a, b, c, d;
    if(!eq_pt(x + hx, y, &a) || !eq_pt(x - hx, y, &b) || !eq_pt(x, y + hy, &c) || !eq_pt(x, y - hy, &d)) return false;
    *gx = (a - b) * 2;
    *gy = (c - d) * 2;
    return *gx || *gy;
}
/* (x, y) put on the curve, across it (fix 1: y kept, 2: x kept); false: no curve there */
static bool et_snap(double *x, double *y, int fix)
{
    for(int k = 0; k < 40; k++) {
        double f, gx, gy;
        if(!eq_pt(*x, *y, &f) || !et_grad(*x, *y, &gx, &gy)) return false;
        if(fix == 1) gy = 0;
        if(fix == 2) gx = 0;
        double n = gx * gx + gy * gy, s = f / n;
        if(!(n > 0) || fabs(s) * sqrt(n) > 8) return false;
        *x -= s * gx / et_kx();
        *y -= s * gy / et_ky();
        if(fabs(s) * sqrt(n) < 1e-9) return true;
    }
    return false;
}
/* y at x on the curve, from y (fix 2), checked to be a point of it */
static bool et_at(double x, double *y) { return et_snap(&x, y, 2); }
static void et_start(int fi)
{
    et.fi = fi;
    et.ok = false;
    et.what[0] = 0;
    eq_prep(fi);
    /* from the window's middle row out, the first point on the curve */
    double x = gt_col_x((GX0 + GX1) / 2);
    for(int k = 0; k < 2 * GH && !et.ok; k++) {
        double y = frac_row_y((GY0 + GY1) / 2 + (k & 1 ? -(k + 1) / 2 : k / 2)), xx = x;
        et.ok = et_snap(&xx, &y, 0) && fabs(gt_sx(xx) - gt_sx(x)) < GW / 2;
        if(et.ok) et.x = xx, et.y = y;
    }
    et.dx = 1;
    et.dy = 0;
}
/* the point where e (0 y, 1 x, 2 the slope of lhs - rhs along x, 3 another row's lhs - rhs: et_txt2) changes
   sign between two points of the curve (at an end that is 0: that end) */
static char const *et_txt2;
static double et_e(int e, double x, double y)
{
    double g = 0, a, h = 1e-7 * (gt_xmax - gt_xmin);
    if(e == 2 && (!eq_pt(x + h, y, &g) || !eq_pt(x - h, y, &a) || !((g -= a) == g))) g = 0;    /* (a fine step: 0.25 dot's is off by h^2 f''') */
    if(e == 3 && !eq_ptx(et_txt2, x, y, &g)) g = NAN;
    return e < 2 ? (e ? x : y) : g;
}
static bool et_find(int e, double x0, double y0, double x1, double y1, double *x, double *y)
{
    double a = 0, b = 1, g0 = et_e(e, x0, y0), g1 = et_e(e, x1, y1), g;
    if(!(g0 * g1 <= 0) || (!g0 && !g1)) return false;
    *x = g0 ? x1 : x0;
    *y = g0 ? y1 : y0;
    if(g0 && g1) for(int k = 0; k < 44; k++) {
        double t = (a + b) / 2;
        *x = x0 + t * (x1 - x0);
        *y = y0 + t * (y1 - y0);
        if(!et_snap(x, y, 0)) return false;
        if((et_e(e, *x, *y) < 0) == (g0 < 0)) a = t; else b = t;
    }
    else if(!et_snap(x, y, 0)) return false;
    if(e == 0) { *y = 0; return et_snap(x, y, 1); }      /* exactly on the axis */
    if(e == 1) { *x = 0; return et_snap(x, y, 2); }
    if(e == 3) return fabs(g = et_e(3, *x, *y)) <= 1e-6 * (fabs(g0) + fabs(g1));      /* a crossing, not a jump */
    /* MAX or MIN: higher (lower) than the curve 2 dots either side */
    double l = *y, r = *y, d = 2 / et_kx();
    if(!et_at(*x - d, &l) || !et_at(*x + d, &r) || (*y > l) != (*y > r) || *y == l || *y == r) return false;
    strcpy(et.what, *y > l ? "MAX" : "MIN");
    return true;
}
static void et_step(int dir)
{
    double gx, gy, x = et.x, y = et.y;
    if(!et.ok || !et_grad(x, y, &gx, &gy)) return;
    double n = hypot(gx, gy), tx = -gy / n, ty = gx / n;
    if(tx * et.dx + ty * et.dy < 0) tx = -tx, ty = -ty;
    double nx = x + 3 * dir * tx / et_kx(), ny = y + 3 * dir * ty / et_ky();
    if(!et_snap(&nx, &ny, 0) || hypot((nx - x) * et_kx(), (ny - y) * et_ky()) > 6) return;     /* the curve ends */
    et.dx = dir * (nx - x) * et_kx();
    et.dy = dir * (ny - y) * et_ky();
    /* the nearest key point on the way stops it */
    static char const *const names[3] = { "ROOT", "Y-ICEPT", "" };
    double best = 2, px = nx, py = ny;
    char w[16] = "";
    for(int e = 0; e < 3; e++) {
        double ex, ey;
        if(!et_find(e, x, y, nx, ny, &ex, &ey)) continue;
        double d = hypot((ex - x) * et_kx(), (ey - y) * et_ky()) / 3;
        if(d < 1e-6) continue;                      /* the point it stopped on */
        if(d < best - 1e-6) { best = d; px = ex; py = ey; w[0] = 0; }
        else if(d > best + 1e-6) continue;
        if(w[0]) strcat(w, ", ");
        strcat(w, e < 2 ? names[e] : et.what);
    }
    if(best < 2) nx = px, ny = py;
    strcpy(et.what, w);
    et.x = fabs(nx) < 1e-12 * (gt_xmax - gt_xmin) ? 0 : nx;
    et.y = fabs(ny) < 1e-12 * (gt_ymax - gt_ymin) ? 0 : ny;
}
static void exact_row(char const *what, char const *exs, char const *eys, int ey, int name_y, int name_y2);

static void other_curve(int i)
{
    func_t const *f = &gt_fn[i];
    if(f->type == GT_EQ) { eq_curve(i); return; }
    int px = 0, py = 0, n;
    bool have = false;
    if(f->type == GT_X) n = (PY1 - PY0) / 3 + 1;
    else {
        if(!(tpitch > 0) || tmax < tmin) return;
        n = (int)((tmax - tmin) / tpitch + 1.5);
        if(n > 2000) n = 2000;
    }
    for(int k = 0; k < n; k++) {
        bool ok = true, ok2 = true;
        double x, y;
        if(f->type == GT_X) { y = gt_row_y(PY1 - 3 * k); x = gt_eval(f->e, 24, y, &ok); }
        else {
            double t = tmin + k * tpitch;
            if(t > tmax) t = tmax;
            if(f->type == GT_R) {
                double r = gt_eval(f->e, 27, t, &ok);      /* theta in the angle unit */
                double a = ev_angle == ANGLE_RAD ? t : ev_angle == ANGLE_DEG ? t * M_PI / 180 : t * M_PI / 200;
                x = r * cos(a); y = r * sin(a);
            }
            else { x = gt_eval(f->e, 19, t, &ok); y = f->e2 ? gt_eval(f->e2, 19, t, &ok2) : 0; }
        }
        if(!ok || !ok2) { have = false; continue; }
        int cx = gt_sx(x), cy = gt_sy(y);
        if(have) gt_curve_line(px, py, cx, cy, gt_fcol(i));
        else dot3(cx, cy, gt_fcol(i));
        px = cx; py = cy; have = true;
    }
}

/* Inequalities (y>, y<, y>=, y<=, X> ...): the region in the graph's colour,
   every other pixel; Settings > Ineq Region Type: Union fills each one's,
   Intersection only where all hold (in the last one's colour). Not measured. */
static bool holds(int rel, double a, double b)
{
    return rel == 1 ? a > b : rel == 2 ? a < b : rel == 3 ? a >= b : a <= b;
}
static void shade_inequalities(void)
{
    int ineq[NFUNC], m = 0;
    for(int i = 0; i < gt_nfn; i++)
        if(gt_fn[i].on && !m2_empty(gt_fn[i].e) && ((gt_fn[i].rel && (gt_fn[i].type == GT_Y || gt_fn[i].type == GT_X))
           || (os_extras && eq_prep(i) && eq_rel))) ineq[m++] = i;
    if(!m) return;
    /* V110IMPLICIT: each row's dots in a bitmap of its own (an Equation row's from its boxes, eq_fill), then
       Union draws each in its colour, later rows over earlier ones, and Intersection draws where all hold */
    int w = PX1 - PX0 + 1, h = PY1 - PY0 + 1, nb = (w * h + 7) / 8;
    double *fx = malloc(sizeof(double) * (w + h));
    bool *okv = malloc(w + h);
    uint8_t *all = malloc(2 * nb), *bits = all + nb;
    if(!fx || !okv || !all) { free(fx); free(okv); free(all); return; }
    memset(all, 0xff, nb);
    for(int j = 0; j <= m; j++) {
        int i = ineq[j < m ? j : m - 1];
        bool y_t = gt_fn[i].type == GT_Y;
        if(j < m) {
            memset(bits, 0, nb);
            if(eq_prep(i)) {
                eq_bits = bits;
                for(int v = PY0; v <= PY1; v += 64)
                    for(int u = PX0; u <= PX1; u += 64) eq_fill(u, v, 64);
            }
            else {
                for(int c = 0; c < (y_t ? w : h); c++)
                    fx[c] = y_t ? gt_fval(i, gt_col_x(PX0 + c), &okv[c]) : gt_eval(gt_fn[i].e, 24, gt_row_y(PY0 + c), &okv[c]);
                for(int r = 0; r < h; r++)
                    for(int c = (r + PY0 + PX0) & 1; c < w; c += 2) {
                        int at = y_t ? c : r, k = r * w + c;
                        if(okv[at] && holds(gt_fn[i].rel, y_t ? gt_row_y(PY0 + r) : gt_col_x(PX0 + c), fx[at])) bits[k >> 3] |= 1 << (k & 7);
                    }
            }
        }
        else if(!gt_set.intersect) break;
        for(int r = 0; r < h; r++)
            for(int c = (r + PY0 + PX0) & 1; c < w; c += 2) {
                int k = r * w + c, in = (j < m ? bits : all)[k >> 3] >> (k & 7) & 1;
                if(j < m && !in) all[k >> 3] &= ~(1 << (k & 7));
                if(in && (j == m || !gt_set.intersect)) plot(PX0 + c, PY0 + r, gt_fcol(i));
            }
    }
    free(fx); free(okv); free(all);
}

/* "(x,y)" beside a pointer: each number cut to 6 characters (measured) */
static void coord_text(double x, double y, char *out, int size)
{
    char a[16], b[16];
    gt_cell_text(x, a, sizeof a);
    gt_cell_text(y, b, sizeof b);
    /* V1GRAPH: cut to 6 characters, then no 0s at the end (measured: (1,1.732) for sqrt 3, not (1,1.7320)) */
    char *ab[2] = { a, b };
    for(int i = 0; i < 2; i++) {
        char *s = ab[i];
        if(!strchr(s, '.') || strchr(s, 'E') || strchr(s, 0x0F)) continue;
        int n = (int)strlen(s);
        while(n > 0 && s[n - 1] == '0') s[--n] = 0;
        if(n > 0 && s[n - 1] == '.') s[--n] = 0;
    }
    snprintf(out, size, "(%s,%s)", a, b);
}

/* Tools > Graph Points (Joined): the table's rows on the graph (V110AUDITGRAPH, measured: 3 x 3 dots here too) */
static void draw_points(void)
{
    for(int i = 0; i < gt_nfn; i++) {
        if(!gt_yfn(i)) continue;
        uint16_t c = gt_fcol(i);
        int px = 0, py = 0;
        bool have = false;
        for(int r = 0; r < gt_ntx; r++) {
            bool ok;
            double v = gt_fval(i, gt_tx[r], &ok);
            if(!ok || isnan(v) || fabs(v) > 1e6) { have = false; continue; }
            int x = gt_sx(gt_tx[r]), y = gt_sy(v);
            if(y < -400) y = -400;
            if(y > 600) y = 600;
            if(have && gt_points_mode == 2) seg3(px, py, x, y, c);
            for(int dy = -1; dy <= 1; dy++)         /* (V1APPS3, measured: not past the window's top or bottom row) */
                for(int dx = -1; dx <= 1; dx++) if(y + dy >= PY0 && y + dy <= PY1) plot(x + dx, y + dy, c);
            px = x; py = y; have = true;
        }
    }
}

/* ∫dx's area */
static void set_window(double const *w);
static void shade_area(void)
{
    int c0 = gt_sx(gt_shade_lo), c1 = gt_sx(gt_shade_hi), ax = gt_sy(0);
    for(int c = c0; c <= c1; c++) {
        bool o;
        double v = gt_fval(gt_shade_fn, gt_col_x(c), &o);
        if(!o) continue;
        int to = ax;
        if(gt_shade_fn2 >= 0) {
            double v2 = gt_fval(gt_shade_fn2, gt_col_x(c), &o);
            if(!o) continue;
            to = gt_sy(v2);
        }
        int y = gt_sy(v), ya = y < to ? y : to, yb = y < to ? to : y;
        if(ya < GY0 && !os_full_screen) ya = GY0;       /* (measured: not over the window's top) */
        for(int r = ya; r <= yb; r++)
            if((c + r) & 1) plot(c, r, gt_fcol(gt_shade_fn));
    }
}

static void guides(double x, double y)
{
    int gx = gt_sx(x), gy = gt_sy(y), ax0 = gt_sx(0), ay0 = gt_sy(0);
    for(int k = 3; k < abs(gy - ay0); k += 3) {
        int r = ay0 + (gy < ay0 ? -k : k);
        if(r >= PY0 && r <= PY1) plot(gx, r, OS_BLACK);       /* (V1APPS3, measured: not above the window) */
    }
    for(int k = 3; k < abs(gx - ax0); k += 3) plot(ax0 + (gx < ax0 ? -k : k), gy, OS_BLACK);
}

static void coord_text(double x, double y, char *out, int size);

/* How many multiples of scl lie in lo..hi, and the first (counted, so that a
   scale too small to step the values cannot hang the drawing) */
static int ticks_in(double lo, double hi, double scl, double *first)
{
    double k0 = ceil(lo / scl - 1e-9), n = floor(hi / scl + 1e-9) - k0 + 1;
    *first = k0;
    return n >= 1 && n <= 400 ? (int)n : 0;
}

/* Full Screen: keep a label w pixels wide (with its shadow) on the panel */
static int fit_x(int x, int w)
{
    if(!os_full_screen) return x;
    clamp(&x, 0, FR_W - 1 - w);
    return x;
}

/* A label right of the point at column cx, gap pixels off it; Full Screen
   puts it on the left where it would run off the panel */
static int beside(int cx, int gap, int w)
{
    if(os_full_screen && cx + gap + w > FR_W - 1) return fit_x(cx - gap - w, w);
    return fit_x(cx + gap, w);
}

/* A label on the graph: a white copy one pixel down and right, then black */
static void graph_label(int x, int y, char const *t)
{
    os_text(FR_X + x + 1, FR_Y + y + 1, OSF_SMALL, OS_WHITE, t);
    os_text(FR_X + x, FR_Y + y, OSF_SMALL, OS_BLACK, t);
}

/* V110AUDITGRAPH, V110KEYS: where a point kept with OK (Trace, Graph Solve) has its coordinates: right beside it, or
   the first place that covers fewer pixels of the graph (measured: 78 of 88 points of twelve graphs as
   the emulator's) */
enum { MARK_AUTO = 100 };               /* gt_mark_dy: to be placed */
static void mark_place(int i, bool *left, int8_t *dy)
{
    static struct { int8_t left, dy; } const ord[6] = { {0,-5}, {0,-11}, {0,2}, {1,-11}, {1,2}, {1,-5} };
    int cx = gt_sx(gt_mark_x[i]), cy = gt_sy(gt_mark_y[i]), least = -1;
    char t[40];
    coord_text(gt_mark_x[i], gt_mark_y[i], t, sizeof t);
    int w = os_text_width(OSF_SMALL, t);
    *left = false;
    *dy = -11;
    for(int k = 0; k < 6; k++) {
        bool l = ord[k].left;
        int x = l ? cx - 8 - w : cx + 8, y = cy + ord[k].dy - 1, n = 0;
        if(x < 0 || x + w > PX1 + 1 || y + 10 > at_bottom(213)) continue;
        for(int r = y; r < y + 10; r++)
            for(int c = x + 1; c < x + w; c++)
                if(c >= PX0 && c <= PX1 && r >= PY0 && r <= at_bottom(190)) n += gint_vram[DWIDTH * (FR_Y + r) + FR_X + c] != OS_WHITE;
        if(ord[k].dy == -5 && l == (cx > gt_sx(0))) {              /* its own dotted line to the y axis */
            int d = abs(cx - gt_sx(0)) - 8;
            n += (d < w ? d : w) / 3;
        }
        if(least < 0 || n < least) { least = n; *left = l; *dy = ord[k].dy; }
    }
}
/* the point (x, y) kept, its coordinates to be placed */
static void mark_add(double x, double y)
{
    if(gt_nmark >= NMARK) return;
    double h = (gt_xmax - gt_xmin) / (GX1 - GX0), hy = (gt_ymax - gt_ymin) / (GY1 - GY0);
    for(int i = 0; i < gt_nmark; i++)       /* (V110KEYS: kept once, whatever the last digits say) */
        if(fabs(gt_mark_x[i] - x) < h * 1e-6 && fabs(gt_mark_y[i] - y) < hy * 1e-6) return;
    gt_mark_x[gt_nmark] = x;
    gt_mark_y[gt_nmark] = y;
    gt_mark_left[gt_nmark] = false;
    gt_mark_dy[gt_nmark++] = MARK_AUTO;
}

/* V110CONIC: Conic Graphs' labels and lines as Graph&Table draws its own */
void gt_graph_label(int x, int y, char const *t) { graph_label(x, y, t); }
int gt_beside(int cx, int gap, int w) { return beside(cx, gap, w); }
int gt_fit_x(int x, int w) { return fit_x(x, w); }
void gt_guides(double x, double y) { guides(x, y); }
void gt_coord_text(double x, double y, char *out, int size) { coord_text(x, y, out, size); }

/* One step (the s-th) of a line made of steps, in a Line Style: Broken draws
   one in three, Dot a dot at every other step's end */
void gt_step(int s, int x0, int y0, int x1, int y1, uint16_t c, int style)
{
    brush = style == GT_THICK ? 2 : style == GT_THIN ? 0 : 1;
    if(style == GT_DOT) {
        if(!(s & 1)) dot3(x1, y1, c);
    }
    else if(style != GT_BROKEN || s % 3 == 1) gt_curve_line(x0, y0, x1, y1, c);
    brush = 1;
}

/* graph i's row at column col (a fraction of one too); false: no value */
static bool y_row(int i, double col, double *row)
{
    bool ok;
    double v = gt_fval(i, frac_col_x(col), &ok);
    if(!ok || isnan(v) || fabs(v) > 1e9) return false;
    *row = GY1 - (v - gt_ymin) / (gt_ymax - gt_ymin) * (GY1 - GY0);
    return true;
}

/* Asymptotes are not joined: does the graph jump between columns a and b
   (rows ra, rb)? A continuous one's step shrinks as it is halved. */
static bool jumps(int i, double a, double ra, double b, double rb)
{
    double whole = fabs(rb - ra);
    for(int n = 0; n < 8; n++) {
        double m = (a + b) / 2, rm;
        if(!y_row(i, m, &rm)) return true;
        if(fabs(rm - ra) > fabs(rb - rm)) { b = m; rb = rm; }
        else { a = m; ra = rm; }
    }
    return fabs(rb - ra) > whole / 4;
}

static int row_of(double ry) { return ry < -2000 ? -2000 : ry > 2000 ? 2000 : (int)floor(ry + 0.5 - 1e-7); }

/* in the Line Style given (measured: Thick and Thin are other widths; Dot is
   a dot every 6th column; Broken draws one of every three steps) */
/* EZ2: holding an arrow on the Graph tab (gt_pan_quick, set for a repeat by gt_graph_key).
   Each y= curve's values at its sample columns (every third from CX0) are kept from the
   frame before; a pan moves the window by whole samples (36 dots = 12 of them), so the
   columns still on the screen take the value they had (an up or down pan: all of them,
   the same x) and only the new strip is worked out. The rows come from the values with
   the new window, so the picture is the whole graph drawn again, only cheaper (on the
   calculator each value is a formula read and worked out in software floating point).
   Kept only while nothing but the window changed (gt_content_key); when the arrow is
   let go, gt_run draws the exact frame (every value worked out again, as Casio's). */
bool gt_pan_quick;
#define NSAMP ((GW + 18) / 3 + 2)
typedef struct { uint32_t key; double x0, ux; int n; bool quick; double v[NSAMP]; uint8_t ok[NSAMP]; } samp_t;
static samp_t *samp[NFUNC];
static struct { int shift, n; bool use; double v[NSAMP]; uint8_t ok[NSAMP]; } sn;   /* the curve being drawn */
static uint32_t samp_key;           /* gt_content_key() of this frame (draw_graph) */
/* V1GRAPH: the same window drawn again (Trace, Sketch, Graph Solve, a popup closed: Full Screen's picture
   with and without the tab bar differs, so the kept picture is not the one) takes the kept values too: the
   same columns, the same values, so the same picture. The letters the plot leaves (x ...) are put back
   as the plot left them. */
static bool samp_reused;
static value_t samp_var[4];
static uint32_t samp_wrote;
/* V110SLIDER: Modify with CG100+'s extras on (gt_modify.fast): a moving graph's values for the letters before
   are kept too (samp_old), for the thin curve and for a key that changes no letter; samp_ro: the thin curve reads
   them and keeps nothing */
static samp_t *samp_old[NFUNC];
static bool samp_ro;
static bool samp_off;             /* V110DYNA: every value worked out, none kept */
static void samp_free(void) { for(int i = 0; i < NFUNC; i++) { free(samp[i]); free(samp_old[i]); samp[i] = samp_old[i] = NULL; } }
static double samp_ux(void) { return (gt_xmax - gt_xmin) / (GX1 - GX0); }
static void samp_begin(int i)
{
    sn.n = 0;
    sn.use = false;
    if(samp_off || gt_member || i < 0 || i >= NFUNC || OS_SLOW) return;
    double ux = samp_ux(), x0 = gt_col_x(CX0);
    if(gt_modify.on && gt_modify.fast) {        /* V110SLIDER: the values for the letters now, or the ones before */
        samp_t *o = samp_old[i];
        if(o && o->key == samp_key && (!samp[i] || samp[i]->key != samp_key)) { samp_old[i] = samp[i]; samp[i] = o; }
        samp_t const *s = samp[i];
        if(s && !s->quick && s->key == samp_key && s->ux == ux && s->x0 == x0) { sn.shift = 0; sn.use = samp_reused = true; }
        return;
    }
    samp_t const *s = samp[i];
    if(!gt_pan_quick && !gt_modify.on && s && !s->quick && s->key == samp_key && s->ux == ux && s->x0 == x0) { sn.shift = 0; sn.use = samp_reused = true; return; }   /* (Modify's thin curve is drawn with the letters it had) */
    if(!gt_pan_quick || !s || s->key != samp_key || !(fabs(s->ux - ux) <= 1e-12 * fabs(ux))) return;
    double k = (x0 - s->x0) / (3 * ux);
    if(!(fabs(k - round(k)) < 1e-6 && fabs(k) < 1e6)) return;
    sn.shift = (int)round(k);
    sn.use = true;
}
/* sample column x's row (y_row's), from the kept value when there is one */
static bool samp_row(int i, int x, double *row)
{
    int s = (x - CX0) / 3;
    double v;
    bool ok;
    int j = s + sn.shift;
    if(sn.use && j >= 0 && j < samp[i]->n) { v = samp[i]->v[j]; ok = samp[i]->ok[j]; }
    else v = gt_fval(i, gt_col_x(x), &ok);
    if(s < NSAMP) { sn.v[s] = v; sn.ok[s] = ok; if(s >= sn.n) sn.n = s + 1; }
    if(!ok || isnan(v) || fabs(v) > 1e9) return false;
    *row = GY1 - (v - gt_ymin) / (gt_ymax - gt_ymin) * (GY1 - GY0);
    return true;
}
static void samp_end(int i)
{
    if(samp_off || gt_member || i < 0 || i >= NFUNC || OS_SLOW || !sn.n || (gt_modify.on && !gt_modify.fast) || samp_ro) return;    /* (V1GRAPH: not Modify's letters) */
    if(gt_modify.on && samp[i] && samp[i]->key != samp_key) { samp_t *t = samp_old[i]; samp_old[i] = samp[i]; samp[i] = t; }   /* V110SLIDER */
    if(!samp[i] && !(samp[i] = malloc(sizeof *samp[i]))) return;
    samp_t *s = samp[i];
    s->key = samp_key;
    s->quick = gt_pan_quick;        /* (a held pan's values: the frame after it works every one out again, EZ2) */
    s->ux = samp_ux();
    s->x0 = gt_col_x(CX0);
    s->n = sn.n;
    memcpy(s->v, sn.v, sizeof(double) * sn.n);
    memcpy(s->ok, sn.ok, sn.n);
}

static void y_curve(int i, uint16_t c, int style)
{
    brush = style == GT_THICK ? 2 : style == GT_THIN ? 0 : 1;
    memo_on = true; memo_e = NULL;
    double pr = 0;
    bool have = false;                    /* is there a sample to join to? */
    samp_begin(i);
    for(int x = CX0; x <= CX1; x += 3) {
        double r = 0;
        bool ok = samp_row(i, x, &r);
        int s = (x - CX0) / 3;
        /* Dot, and Settings > Draw Type > Plot, join nothing: a dot at every
           other sample, or at every one */
        if(style == GT_DOT || gt_set.plot_type) {
            if(ok && !(style == GT_DOT && (s & 1)) && row_of(r) >= PY0) dot3(x, row_of(r), c);
        }
        else if(x > CX0 && (style != GT_BROKEN || s % 3 == 1)) {
            /* (wholly above or below the plot: nothing of it would show) */
            bool out = ok && have && ((r < PY0 - 2 && pr < PY0 - 2) || (r > PY1 + 2 && pr > PY1 + 2));
            bool steep = ok && have && !out && fabs(r - pr) > GH / 3;
            if(ok && have && !steep) gt_curve_line(x - 3, row_of(pr), x, row_of(r), c);
            else if(ok || have) {
                /* by a gap or an asymptote the graph is followed a column at
                   a time, up to where it stops (measured on 1/x and tan x) */
                double qr = pr;
                bool q = have;
                for(int s = x - 2; s <= x; s++) {
                    double sr = 0;
                    bool o = y_row(i, s, &sr);
                    if(o && q && !(fabs(sr - qr) > GH / 2 && jumps(i, s - 1, qr, s, sr)))
                        gt_curve_line(s - 1, row_of(qr), s, row_of(sr), c);
                    qr = sr;
                    q = o;
                }
            }
        }
        pr = r;
        have = ok;
    }
    samp_end(i);
    memo_on = false;
    brush = 1;
}

/* V110DYNA: Dyna Graph's curves (colour: an index of popup_colours, or -1 the row's own) */
void gt_curve_now(int i, int colour, int style)
{
    uint8_t own = gt_fn[i].colour;
    if(colour >= 0) gt_fn[i].colour = (uint8_t)colour;
    samp_off = true;
    if(gt_yfn(i)) {
        int nm = gt_members(i), keep = gt_member;
        for(gt_member = 0; gt_member < nm; gt_member++) y_curve(i, colour >= 0 ? gt_fcol(i) : gt_member_col(i, gt_member), style);
        gt_member = keep;
    }
    else {
        brush = style != GT_THIN;
        other_curve(i);
        brush = 1;
    }
    samp_off = false;
    gt_fn[i].colour = own;
}

#ifndef LABEL_NEG
#define LABEL_NEG ((char)0x87)
#endif
/* An axis number (GT5, measured on the Trig window): 10 digits cut, not
   rounded, to 6 characters: -7.853 and 7.8539 for +-5pi/2 */
static void axis_text(double v, char *t, int size)
{
    ev_num_text(v, 10, LABEL_NEG, t, size);
    char const *dot = strchr(t, '.');
    if(!dot || strchr(t, 'E') || strchr(t, 0x0F) || strlen(t) <= 6 || dot - t >= 6) return;
    int n = 6;
    while(n > 0 && t[n - 1] == '0') n--;
    if(n > 0 && t[n - 1] == '.') n--;
    t[n] = 0;
}
/* Speed: the graph's picture (frame, grid, axes, numbers, curves: all that is
   under the pointer, the guides, the sketches and the tab bar) is kept in one
   buffer the size of the screen while the Graph tab is open (gt_graph_keep),
   with a number made from everything it was drawn from. While that number is
   the same, draw_graph copies the picture back and plots nothing. Not kept:
   the table's points and Modify (they change on every key). No memory: it is
   drawn each time, as before. */
#include "settings.h"
static uint16_t *kept;
static uint32_t kept_key, kept_wrote;
static value_t kept_var[4];             /* what the plot left in T, Y, x, theta */
static uint8_t const plot_var[4] = { 19, 24, 26, 27 };
static bool keep_on;
static uint32_t key_add(uint32_t h, void const *data, int size)
{
    uint8_t const *b = data;
    while(size-- > 0) h = (h ^ *b++) * 16777619u;
    return h;
}
/* KEYS1: SHIFT . (PASTE) on the Graph tab: the clipboard's f(x), or the right side of its
   y=f(x), drawn over the graphs in the first graph colour, with no row in the list (measured
   on OS 02.20's emulator: (x+2)(x-2) copied in Calculate, y1=1 drawn, SHIFT . draws the
   parabola too and y2 stays empty). It goes when the tab is left. */
static expr_t *paste_e;
void gt_paste_clear(void)
{
    if(paste_e) m2_free(paste_e);
    paste_e = NULL;
}
bool gt_paste_graph(expr_t const *clip)
{
    if(!clip || m2_empty(clip)) return false;
    int eq = -1;
    for(int i = 0; i < clip->n; i++)
        if(clip->it[i].kind == IT_CHAR && clip->it[i].code == '=') { eq = i; break; }
    expr_t *e;
    if(eq == 1 && clip->it[0].kind == IT_CHAR && (clip->it[0].code == 'Y' || clip->it[0].code == 'y'))
        e = m2_copy_range(clip, 2, clip->n);
    else if(eq >= 0) return false;              /* not y=f(x) */
    else e = m2_copy(clip, NULL, 0);
    if(!e) return false;
    gt_paste_clear();
    paste_e = e;
    return true;
}

/* EZ2: all the picture is drawn from but the x and y range (the sample cache's key) */
static bool key_no_letters;        /* V110SLIDER: without A-Z (Modify's kept picture) */
static uint32_t content_key_tabs(bool any_tabs);
static uint32_t content_key(void) { return content_key_tabs(false); }
static uint32_t content_key_tabs(bool any_tabs)
{
    char a[256];
    double w[7] = { gt_xscl, gt_yscl, tmin, tmax, tpitch, gt_shade_lo, gt_shade_hi };
    /* (with the tab bar only the numbers under it are left out, see draw_graph:
       the picture is the same with and without it, but for the "x" of an axis
       below the window and for Full Screen) */
    int16_t n[11] = { gt_shade_fn, gt_shade_fn2, gt_gw, gt_split_live,     /* (V1APPS3: the half window) */
                      !any_tabs && (os_full_screen || gt_ymin > 0) ? gt_no_tabs : 2, gt_bare_axes,
                      os_full_screen, ev_angle, ev_complex, gt_nfn, gt_derivative };
    uint32_t h = key_add(2166136261u, w, sizeof w);
    h = key_add(h, n, sizeof n);
    h = key_add(h, &gt_set, sizeof gt_set);
    h = key_add(h, set_v, sizeof set_v);
    /* the letters' values, but not the ones a plot runs through (T Y x theta) */
    for(int v = key_no_letters ? 26 : 0; v < 29; v++)
        if(v != 19 && v != 24 && v != 26 && v != 27) h = key_add(h, &ev_vars[v], sizeof ev_vars[v]);
    for(int i = 0; i < gt_nfn; i++) {
        uint8_t f[5] = { gt_fn[i].on, gt_fn[i].rel, gt_fn[i].style, gt_fn[i].colour, gt_fn[i].type };
        h = key_add(h, f, 5);
        for(int j = 0; j < 2; j++) {
            expr_t const *e = j ? gt_fn[i].e2 : gt_fn[i].e;
            a[0] = 0;
            if(e) m2_to_ascii(e, a, sizeof a);
            h = key_add(h, a, strlen(a) + 1);
        }
    }
    if(gt_data_draw) h = key_add(key_add(h, &gt_data_key, sizeof gt_data_key), &gt_no_y, sizeof gt_no_y) + gt_plain_axes;
    if(paste_e) {                       /* KEYS1 */
        m2_to_ascii(paste_e, a, sizeof a);
        h = key_add(h, "P", 1);
        h = key_add(h, a, strlen(a) + 1);
    }
    return h;
}
static uint32_t graph_key(void)
{
    double w[4] = { gt_xmin, gt_xmax, gt_ymin, gt_ymax };
    return key_add(content_key(), w, sizeof w);
}
uint32_t gt_picture_key(void)
{
    int a = gt_shade_fn, b = gt_shade_fn2;
    double lo = gt_shade_lo, hi = gt_shade_hi;
    gt_shade_fn = gt_shade_fn2 = -1;
    gt_shade_lo = gt_shade_hi = 0;
    uint32_t h = graph_key();
    gt_shade_fn = a; gt_shade_fn2 = b;
    gt_shade_lo = lo; gt_shade_hi = hi;
    return h | 1;
}
void gt_graph_keep(bool on)
{
    keep_on = on;
    if(!on) { free(kept); kept = NULL; samp_free(); }
}
static bool graph_kept(void)
{
    if(!keep_on || OS_SLOW) return false;
    if(gt_points_mode || gt_modify.on) { gt_graph_keep(false); keep_on = true; return false; }
    if(!kept || graph_key() != kept_key) return false;
    memcpy(gint_vram, kept, sizeof(uint16_t) * DWIDTH * DHEIGHT);
    COST_ADD(COST_COPY, DWIDTH * DHEIGHT);
    /* a typed "7x" reads the x the plot ended on: leave the letters as it did */
    for(int i = 0; i < 4; i++)
        if((kept_wrote >> plot_var[i]) & 1) ev_vars[plot_var[i]] = kept_var[i];
    return true;
}
static void graph_save(void)
{
    if(!keep_on || OS_SLOW || gt_points_mode || gt_modify.on || gt_pan_quick) return;     /* (EZ2: a quick frame is not kept) */
    if(!kept) kept = malloc(sizeof(uint16_t) * DWIDTH * DHEIGHT);
    if(!kept) return;
    memcpy(kept, gint_vram, sizeof(uint16_t) * DWIDTH * DHEIGHT);
    COST_ADD(COST_COPY, DWIDTH * DHEIGHT);
    kept_key = graph_key();
    kept_wrote = eval_wrote;
    for(int i = 0; i < 4; i++) kept_var[i] = ev_vars[plot_var[i]];
}

/* V110SLIDER: Modify with CG100+'s extras on (gt_modify.fast, set by gt_modify_run): the graphs that move with
   the letters (gt_moves) are drawn last, over a picture of all the rest that is kept while only the letters change
   (in kept, under a key without A-Z), each moving graph from its kept values when its letters are ones it was
   drawn with (samp_old). So a key draws only what changed. Drawn with nothing kept (OS_SLOW) the frame is the
   same, in the same order. Only y= rows, with no domain, family, inequality or shading. */
bool gt_moves(int i)
{
    if(!gt_yfn(i)) return false;
    char a[256];
    m2_to_ascii(gt_fn[i].e, a, sizeof a);
    return gt_has_letters(i) || strstr(a, "`y");          /* (a letter, or another graph in it) */
}
static bool mod_fast(void)
{
    if(!gt_modify.on || !gt_modify.fast || gt_points_mode || gt_split_live || split_draw || gt_shade_fn >= 0 || paste_e) return false;
    for(int i = 0; i < gt_nfn; i++)
        if(gt_fn[i].on && !m2_empty(gt_fn[i].e) && (gt_fn[i].type != GT_Y || gt_fn[i].rel || gt_has_form(i))) return false;
    return true;
}
static uint32_t mod_key(void)
{
    key_no_letters = true;
    uint32_t h = graph_key() ^ 0x5a17u;
    key_no_letters = false;
    return h;
}
value_t gt_vars_spare[26];      /* V110SLIDER: one copy of the letters for Modify's thin curves and sl_starts (3 KB each) */

static void mod_curves(void)
{
    if(gt_modify.prev) {            /* the curves as they were, thin (their kept values) */
        value_t *now = gt_vars_spare;
        memcpy(now, ev_vars, sizeof gt_vars_spare);
        for(int v = 0; v < 26; v++) gt_set_var(v, gt_modify.old[v]);
        uint32_t k = samp_key;
        samp_key = content_key_tabs(true);
        samp_ro = true;
        for(int i = 0; i < gt_nfn; i++)
            if(gt_moves(i) && gt_has_letters(i)) y_curve(i, popup_colours[gt_set.plot], GT_THIN);
        samp_ro = false;
        samp_key = k;
        memcpy(ev_vars, now, sizeof gt_vars_spare);
    }
    for(int i = 0; i < gt_nfn; i++)
        if(gt_moves(i)) y_curve(i, gt_fcol(i), gt_fn[i].style);
}

static void draw_graph(void)
{
    bool mf = mod_fast();
    if(!mf && graph_kept()) goto over;
    eval_wrote = 0;
    samp_key = content_key_tabs(true);     /* V1GRAPH: the values do not depend on the tab bar */
    samp_reused = false;
    if(mf && keep_on && !OS_SLOW && kept && kept_key == mod_key()) {     /* V110SLIDER */
        memcpy(gint_vram, kept, sizeof(uint16_t) * DWIDTH * DHEIGHT);
        COST_ADD(COST_COPY, DWIDTH * DHEIGHT);
        goto moving;
    }
    os_clear();
    if(gt_status_draw) gt_status_draw();         /* V110CONIC: Conic Graphs' has no list mark */
    else os_status(&img_status_list);
    if(gt_under_draw) gt_under_draw();
    if(gt_shade_fn >= 0 && gt_shade_fn < gt_nfn && gt_shade_fn2 < gt_nfn) shade_area();
    if(gt_data_under) gt_data_under();
    double kx = (GX1 - GX0) / (gt_xmax - gt_xmin), ky = (GY1 - GY0) / (gt_ymax - gt_ymin);
    /* the values at the plot's edges (the window's own, or Full Screen's) */
    bool fs = os_full_screen;
    double vx0 = fs ? gt_col_x(PX0) : gt_xmin, vx1 = fs ? gt_col_x(PX1) : gt_xmax;
    double vy0 = fs ? gt_row_y(PY1) : gt_ymin, vy1 = fs ? gt_row_y(PY0) : gt_ymax;
    /* the last row of the plot that is not under the tab bar */
    int seen = gt_no_tabs ? FR_H - 1 : TABS_ROW - 1;
    /* the cyan grid, when both scales' lines are well apart (measured: there
       after Zoom In and Zoom Box, not on the Standard or Auto windows) */
    double k0;
    int nt;
    if(gt_set.grid != GT_GRID_OFF && !gt_plain_axes && gt_xscl > 0 && gt_yscl > 0 && gt_xscl * kx * GW / gt_gw >= 16 && gt_yscl * ky >= 14.4) {   /* (GT4: the half window keeps the whole one's grid: measured) */
        bool dots = gt_set.grid == GT_GRID_DOTS;      /* On: a 3 px dot at each crossing */
        nt = ticks_in(vx0, vx1, gt_xscl, &k0);
        double l0;
        int ny = ticks_in(vy0, vy1, gt_yscl, &l0);
        for(int i = 0; i < nt; i++) {
            int x = gt_sx((k0 + i) * gt_xscl);
            if(dots) for(int j = 0; j < ny; j++) dot3(x, gt_sy((l0 + j) * gt_yscl), theme_grid_colour());
            else for(int y = PY0; y <= PY1; y++) plot(x, y, theme_grid_colour());
        }
        for(int j = 0; !dots && j < ny; j++)
            for(int x = PX0; x <= PX1; x++) plot(x, gt_sy((l0 + j) * gt_yscl), theme_grid_colour());
    }
    /* axes and ticks */
    int ax = gt_sy(0), ay = gt_sx(0);
    bool axes = gt_set.axes != GT_AXES_OFF, numbers = gt_set.axes == GT_AXES_SCALE && !gt_plain_axes;
    bool xon = axes && ax >= PY0 && ax <= PY1, yon = axes && ay >= PX0 && ay <= PX1;
    if(xon) for(int x = gt_plain_axes && yon ? ay : PX0; x <= PX1; x++) plot(x, ax, OS_BLACK);     /* (measured: a bar graph's starts at the y axis) */
    if(yon) for(int y = PY0; y <= PY1; y++) plot(ay, y, OS_BLACK);
    /* (V110KEYS, measured: ticks less than a dot apart are a solid band) */
    bool solid_x = gt_xscl * kx < 1, solid_y = gt_yscl * ky < 1;
    bool above = vy1 < 0 && !fs;        /* V110KEYS (measured): the axis above the window: its ticks along the top, no letters */
    if(axes && !gt_plain_axes && gt_xscl > 0 && (xon || vy0 > 0 || above)) {
        /* (with the axis below the screen the ticks sit on the bottom edge) */
        int base = xon ? ax - 1 : above ? PY0 + 2 : PY1;
        for(int x = PX0; solid_x && x <= PX1; x++) for(int d = 0; d < 3; d++) plot(x, base - d, OS_BLACK);
        nt = solid_x ? 0 : ticks_in(vx0, vx1, gt_xscl, &k0);
        for(int i = 0; i < nt; i++)
            for(int d = 0; d < 3; d++) plot(gt_sx((k0 + i) * gt_xscl), base - d, OS_BLACK);
    }
    if(gt_yscl > 0 && (yon || vx0 > 0)) {
        for(int y = PY0; solid_y && y <= PY1; y++) for(int d = 1; d <= 3; d++) plot((yon ? ay : PX0 - 1) + d, y, OS_BLACK);
        nt = solid_y ? 0 : ticks_in(vy0, vy1, gt_yscl, &k0);
        for(int i = 0; i < nt; i++)
            for(int d = 1; d <= 3; d++) plot((yon ? ay : PX0 - 1) + d, gt_sy((k0 + i) * gt_yscl), OS_BLACK);
    }
    /* labels in the small font, x below the axis centred on the tick, y left
       of the axis centred on it. Measured: where the ticks are close (x under
       24 px, y under 12) only the outermost one a margin inside each end is
       numbered, else every tick that fits; "x" and "y" at the axes' ends */
    static uint16_t const xl[9] = {0x6380,0xf780,0xb600,0x1e00,0x1c00,0x3c00,0x3680,0xf780,0xe300};
    static uint16_t const yl[12] = {0x38c0,0x3cc0,0x0cc0,0x1dc0,0x1980,0x1f80,0x0f80,0x0300,0x0300,
                                    0x6700,0x7e00,0x3c00};
    char t[24];
    /* (measured: none where they would run off the bottom of the plot) */
    if(numbers && gt_xscl > 0 && xon && solid_x && (fs || ax + 11 <= PY1)) {      /* V110KEYS (measured): the window's ends */
        for(int e = 0; e < 2; e++) {
            axis_text(e ? vx1 : vx0, t, sizeof t);
            if(!e && yon && PX0 + 3 + os_text_width(OSF_SMALL, t) > ay - 12) continue;     /* (measured: not into the O) */
            graph_label(e ? PX1 - 2 - os_text_width(OSF_SMALL, t) : PX0 + 3, ax + 3, t);
        }
    }
    else if(numbers && gt_xscl > 0 && xon && (fs || ax + 11 <= PY1)) {
        bool dense;
        {
            /* V110KEYS (measured, 40 windows): the numbers are close when the ticks are less than the widest one and
               5 px apart, the outermost two ticks not counted: -9 (14 px) needs 19 px, 19 (16) 21, -20 (22) 27 */
            double a = ceil(vx0 / gt_xscl - 1e-6) + 1, b = floor(vx1 / gt_xscl + 1e-6) - 1;
            int widest = 0;
            for(double k = a; k <= b && k - a < 200; k++) {
                if(fabs(k) < 0.5) continue;
                axis_text(k * gt_xscl, t, sizeof t);
                int w = os_text_width(OSF_SMALL, t);
                if(w > widest) widest = w;
            }
            dense = gt_xscl * kx < widest + 5;
        }
        double k0 = ceil((vx0 + 1 / kx) / gt_xscl - 1e-6), k1 = floor((vx1 - 1 / kx) / gt_xscl + 1e-6);
        bool half = split_draw || gt_split_live;
        if(half || dense) {         /* V110KEYS: the whole window's outermost two too (measured: -12.6..12.6 -11 and 12) */
            /* V1APPS3 (measured: -6.3..6.3 numbers -5 and 6, -12.6..12.6 -11 and 11): the half window
               numbers the ticks whose number fits inside it, only the outermost two where they are close */
            double a = ceil(vx0 / gt_xscl - 1e-6), b = floor(vx1 / gt_xscl + 1e-6);
            k0 = 1e9; k1 = -1e9;
            for(double k = a; k <= b && k - a < 400; k++) {
                if(fabs(k) < 0.5) continue;
                axis_text(k * gt_xscl, t, sizeof t);
                int w = os_text_width(OSF_SMALL, t), at = gt_sx(k * gt_xscl) - w / 2;
                if(at < GX0 || at + w > GX1) continue;
                if(k < k0) k0 = k;
                if(k > k1) k1 = k;
            }
        }
        int n = k1 - k0 >= 0 && k1 - k0 < 200 ? (int)(k1 - k0) + 1 : 0;
        /* Full Screen: below the axis, or above it where there is no room
           left below (then none under the "x"); a number at a side edge is
           moved in to be whole, and dropped if that runs it into the one
           before */
        int ly = fs && ax + 3 + 10 > FR_H - 1 ? ax - 15 : ax + 3, last = -1000;
        if(gt_bare_axes && ly + 9 > GY1) n = 0;
        for(int i = 0; i < n; i++) {
            double k = k0 + i;
            if(dense && i != 0 && i != n - 1) continue;
            if(fabs(k) < 0.5) continue;
            axis_text(k * gt_xscl, t, sizeof t);
            int w = os_text_width(OSF_SMALL, t);
            int at = gt_sx(k * gt_xscl) - w / 2, lx = fit_x(at, w);
            if(gt_bare_axes && lx < 0) continue;
            /* (measured: a number the plot's left edge would cut is left out) */
            if(!fs && (at < GX0 || at + w > GX1 + 1)) continue;    /* (V110CONIC, measured: or the right edge) */
            if(half && at + w > GX1) continue;
            if(fs && lx != at && lx < last + 2) continue;
            if(fs && ly < ax && lx + w >= at_right(373) - 1) continue;
            graph_label(lx, ly, t);
            last = lx + w;
        }
    }
    if(numbers && gt_yscl > 0 && yon && solid_y) {
        for(int e = 0; e < 2; e++) {
            axis_text(e ? vy1 : vy0, t, sizeof t);
            int lx = ay - 1 - os_text_width(OSF_SMALL, t);
            if(lx > PX0) graph_label(lx, e ? PY0 + 4 : PY1 - 11, t);
        }
    }
    else if(numbers && gt_yscl > 0 && yon) {
        bool dense = gt_yscl * ky < 12;
        /* (GT5, measured: Initialize's 3 at 2.7 px under the top is left out,
           the Trig window's 1.5 at 5.25 px is there) */
        double m = fs ? 1 : 4.45;     /* (Full Screen moves edge ones in: see below; V1APPS3, measured: 0.3 at 4.4 px under the top is left out;
                                               V110CONIC: 50 at 4.5 px is there) */
        double k0 = ceil((vy0 + m / ky) / gt_yscl - 1e-6), k1 = floor((vy1 - m / ky) / gt_yscl + 1e-6);
        int lasty = -1000;
        int n = k1 - k0 >= 0 && k1 - k0 < 200 ? (int)(k1 - k0) + 1 : 0;
        /* Full Screen: with the axis at the left edge, where the widest
           number does not fit left of it, they all go right of it */
        bool onright = false;
        for(int i = 0; fs && i < n; i++) {
            if(dense && i != 0 && i != n - 1) continue;
            axis_text((k1 - i) * gt_yscl, t, sizeof t);
            if(ay - 1 - os_text_width(OSF_SMALL, t) < 0) onright = true;
        }
        for(int i = 0; i < n; i++) {
            double k = k1 - i;
            if(dense && i != 0 && i != n - 1) continue;
            if(fabs(k) < 0.5) continue;
            axis_text(k * gt_yscl, t, sizeof t);
            int w = os_text_width(OSF_SMALL, t);
            int py = gt_sy(k * gt_yscl) - 4, lx = ay - 1 - w;
            if(fs) {
                /* a number at the top or bottom edge is moved in to be whole;
                   with the axis at the left edge the numbers go right of it */
                if(gt_sy(k * gt_yscl) > seen) continue;
                int at = py;
                clamp(&py, 23, seen - 10);
                if(py != at && py < lasty + 11) continue;
                if(onright && py < 40) continue;       /* the "y" is there */
                if(onright) lx = fit_x(ay + 5, w);
            }
            if(gt_bare_axes && lx < 0) continue;
            /* not over the origin's O */
            if(gt_set.label && xon && py + 9 > ax + 6 && py < ax + 18) continue;
            /* (measured: none where the axis leaves no room left of it) */
            /* (speed: a number wholly under the tab bar is drawn all the same,
               the bar goes over it; so one kept picture serves both) */
            if(fs || (lx > GX0 && py >= 23 && py < OS_H)) {
                graph_label(lx, py, t);
                lasty = py;
            }
        }
    }
    /* the letters stay on the screen when their axis is off it; at the
       edges they keep the OS's distance from the frame's */
    if(gt_set.label && !gt_bare_axes && !gt_plain_axes && !above) {
        int lx = ax;
        clamp(&lx, 40, at_bottom(214));
        if(vy0 > 0) lx = at_bottom(gt_no_tabs ? 214 : 192);
        /* (V1APPS3, measured: each letter has a white shadow one dot down and right, seen where the grid runs under it) */
        for(int pass = 0; pass < 2; pass++)
        for(int r = 0; r < 9; r++)
            for(int b = 0; b < 16; b++)
                if((xl[r] >> (15 - b)) & 1) plot(at_right(373) - (GW - gt_gw) + b + !pass, lx - 13 + r + !pass, pass ? OS_BLACK : OS_WHITE);
        int ly = ay < PX0 && !fs ? PX0 - 1 : ay;     /* (V110KEYS, measured: one more to the left once the axis is off the left edge) */
        clamp(&ly, fs ? 3 : 0, at_right(367));
        for(int pass = gt_no_y ? 2 : 0; pass < 2; pass++)
        for(int r = 0; r < 12; r++)
            for(int b = 0; b < 16; b++)
                if((yl[r] >> (15 - b)) & 1) plot(ly + 4 + b + !pass, 27 + r + !pass, pass ? OS_BLACK : OS_WHITE);
    }
    /* the origin: the menu font's O below left of it (measured, Standard
       window); Full Screen: above the axis where there is no room below */
    if(gt_set.label && xon && yon && !gt_plain_axes) {
        int ox = fit_x(ay - 14, 14);
        gt_readout(ox, fs && ax + 22 > FR_H ? ax - 18 : ax + 4, OS_BLACK, "O");
        if(!fs && ox < GX0) drect(FR_X, FR_Y + ax + 1, FR_X + GX0 - 1, FR_Y + ax + 22, OS_WHITE);     /* (V110KEYS: or its left) */
        if(!fs && ax + 4 + 15 > PY1)        /* (V1APPS3, measured: cut at the window's bottom) */
            drect(FR_X + (ox > 0 ? ox : 0), FR_Y + PY1 + 1, FR_X + ox + 16, FR_Y + (PY1 + 16 < FR_H - 1 ? PY1 + 16 : FR_H - 1), OS_WHITE);
    }
    /* curves */
    if(!gt_points_mode) shade_inequalities();
    if(gt_modify.on && gt_modify.prev && !mf) {      /* Modify: the curves as they were, thin */
        value_t *now = gt_vars_spare;       /* whole values: exact ones stay exact */
        memcpy(now, ev_vars, sizeof gt_vars_spare);
        for(int v = 0; v < 26; v++) gt_set_var(v, gt_modify.old[v]);
        for(int i = 0; i < gt_nfn; i++)
            if(gt_yfn(i) && gt_has_letters(i)) y_curve(i, popup_colours[gt_set.plot], GT_THIN);
        memcpy(ev_vars, now, sizeof gt_vars_spare);
    }
    if((split_draw || gt_split_live) && !gt_points_mode) ;          /* GT4: Table with Graph, nothing drawn yet */
    else if(gt_points_mode) draw_points();
    else
    for(int pass = 0; pass < 2; pass++)       /* the highlighted graphs go on top */
    for(int i = 0; i < gt_nfn; i++) {
        if(pass == 0 && gt_fn[i].on && gt_fn[i].type && !m2_empty(gt_fn[i].e)) other_curve(i);
        if(!gt_yfn(i) || (mf && gt_moves(i))) continue;
        /* (speed: the picked graphs are drawn again over the kept picture,
           below; here every graph goes in its own colour, in one pass) */
        if(pass) continue;
        /* GT4: a family (a parameter list or a list in the formula): each
           member in the next colour of the cycle (measured: blue, red, green) */
        int nm = gt_members(i), keep_m = gt_member;
        for(int m = 0; m < nm; m++) {
            gt_member = m;
            y_curve(i, gt_member_col(i, m), gt_fn[i].style);
        }
        gt_member = keep_m;
    }
    if(gt_data_draw) gt_data_draw();         /* V110KEYS */
    if(paste_e && gt_nfn < NFUNC && !gt_points_mode && !split_draw && !gt_split_live) {      /* KEYS1: the pasted graph */
        int i = gt_nfn++;
        gt_fn[i] = (func_t){ .e = paste_e, .e2 = NULL, .on = true, .type = GT_Y, .rel = 0, .colour = GT_CYCLE[0] };
        y_curve(i, gt_fcol(i), GT_NORMAL);
        gt_fn[i] = (func_t){ 0 };
        gt_nfn--;
    }
    if(mf) {
        if(keep_on && !OS_SLOW && (kept || (kept = malloc(sizeof(uint16_t) * DWIDTH * DHEIGHT)))) {
            memcpy(kept, gint_vram, sizeof(uint16_t) * DWIDTH * DHEIGHT);
            COST_ADD(COST_COPY, DWIDTH * DHEIGHT);
            kept_key = mod_key();
        }
moving:
        mod_curves();
    }
    if(samp_reused) {
        for(int i = 0; i < 4; i++) if((samp_wrote >> plot_var[i]) & 1) ev_vars[plot_var[i]] = samp_var[i];
        eval_wrote |= samp_wrote;
    }
    else {
        samp_wrote = eval_wrote;
        for(int i = 0; i < 4; i++) samp_var[i] = ev_vars[plot_var[i]];
    }
    graph_save();
over:
    /* picked graphs are drawn in the inverse of the colour of the one
       being chosen (measured: blue gives yellow, red cyan, green magenta) */
    for(int i = 0; i < gt_nfn && !gt_points_mode; i++)
        if((i == gt_hilite || i == gt_hilite2) && gt_yfn(i)) y_curve(i, (uint16_t)~gt_fcol(gt_hilite), gt_fn[i].style);
    if(gt_extra_draw) gt_extra_draw();       /* V110CONIC */
    /* Trace and G-Solve: dotted lines from the point to both axes */
    if(gt_guide_on) guides(gt_guide_x, gt_guide_y);
    gt_sketch_draw();
    int8_t at[NMARK];
    bool left[NMARK];
    for(int i = 0; i < gt_nmark; i++) {      /* (before any is drawn: they don't mind each other) */
        at[i] = gt_mark_dy[i];
        left[i] = gt_mark_left[i];
        if(at[i] >= MARK_AUTO) mark_place(i, &left[i], &at[i]);
    }
    for(int i = 0; i < gt_nmark; i++) {
        int cx = gt_sx(gt_mark_x[i]), cy = gt_sy(gt_mark_y[i]);
        if(gt_mark_dy[i] >= MARK_AUTO && (gt_mark_y[i] < gt_ymin || gt_mark_y[i] > gt_ymax)) continue;     /* (measured) */
        if(cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1) guides(gt_mark_x[i], gt_mark_y[i]);     /* (V110AUDITGRAPH, measured: none to a point outside) */
        static uint8_t const half[9] = { 2, 3, 4, 4, 4, 4, 4, 3, 2 };
        for(int r = 0; r < 9; r++)
            for(int d = -half[r]; d <= half[r]; d++) plot(cx + d, cy - 4 + r, 0xf800);
        char t[40];
        coord_text(gt_mark_x[i], gt_mark_y[i], t, sizeof t);
        int w = os_text_width(OSF_SMALL, t);
        graph_label(left[i] ? fit_x(cx - 8 - w, w) : beside(cx, 8, w), cy + at[i], t);
    }
    if(gt_split_live) (gt_split_right ? gt_split_right : gt_split_rhs)();       /* V1APPS3: the table at the right of the half window */
    if(!gt_no_tabs) {
        drect(FR_X, FR_Y + TABS_ROW - 1, FR_X + FR_W - 1, FR_Y + TABS_ROW - 1, OS_WHITE);
        if(gt_tabs_draw) gt_tabs_draw();     /* V110CONIC */
        else os_tabs(gt_split_live || gt_points_mode ? &img_gt_tabs_table : &img_gt_tabs_graph);
    }
}

static void full_peek_mark(void)
{
    for(int r = 0; r < FULL_PEEK_H; r++)
        for(int c = 0; c < FULL_PEEK_W; c++)
            if((full_peek[r * ((FULL_PEEK_W + 7) / 8) + c / 8] >> (7 - c % 8)) & 1)
                gint_vram[DWIDTH * (FR_Y + at_bottom(213) + r) + FR_X + at_right(332) + c] = OS_BLACK;
}

static void full_marks(void)
{
    for(int r = 0; r < FULL_ICON_H; r++)
        for(int c = 0; c < FULL_ICON_W; c++)
            gint_vram[DWIDTH * (FR_Y + 2 + r) + FR_X + at_right(320) + c] =
                (full_icon[r * ((FULL_ICON_W + 7) / 8) + c / 8] >> (7 - c % 8)) & 1 ? OS_BLACK : OS_WHITE;
    full_peek_mark();
}

void gt_graph_screen(void)
{
    if(!gt_graph_full) { draw_graph(); return; }
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    full_marks();
}

/* behind a popup the status bar has no "tab" chevron (measured) */
void gt_behind_graph(void)
{
    if(!gt_graph_full) { draw_graph(); return; }
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    full_peek_mark();
}

/* Behind a tool's popups: the graph without the tab bar or the status
   chevron, as it was when the tool was chosen (it is redrawn on leaving) */
static double held[6];
void gt_hold_graph(void)
{
    double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
    memcpy(held, w, sizeof w);
}
void gt_behind_tool(void)
{
    double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
    set_window(held);
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    full_peek_mark();
    set_window(w);
}

/* Trace (measured, Standard window): the graph without the tab bar, the
   status bar "[OK]: Show coordinates", the function in its colour (menu
   font, one line) at (0, 24), a 19 x 19 magenta pointer on the point, the
   coordinates (4 digits, small font) at pointer + (9, 2), X= at (0, 198)
   and Y= at (192, 198) in the menu font. LEFT/RIGHT move 3 pixels; UP/DOWN
   change graph; BACK leaves. */
void gt_plot(int x, int y, uint16_t c) { plot(x, y, c); }
void gt_dot3(int x, int y, uint16_t c) { dot3(x, y, c); }
void gt_draw_bare(void)
{
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
}

static uint32_t const pointer[19] = {0x01fc0,0x01fc0,0x018c0,0x018c0,0x018c0,0x018c0,0x7f8ff,0x7faff,0x60703,0x60f83,0x60703,0x7faff,0x7f8ff,0x018c0,0x018c0,0x018c0,0x018c0,0x01fc0,0x01fc0};

static uint16_t pointer_colour = 0xf81f;

static void draw_pointer(int cx, int cy)
{
    /* the pointer is opaque inside its outline: V1GRAPH: 0xffdf, not white (measured: (248, 248, 248) on
       Trace's and Graph Solve's pointer, where the page is (248, 252, 248)) */
    for(int r = 0; r < 19; r++) {
        int a = 0, z = 18;
        while(a < 18 && !((pointer[r] >> (18 - a)) & 1)) a++;
        while(z > a && !((pointer[r] >> (18 - z)) & 1)) z--;
        for(int b = a; b <= z; b++) plot(cx - 9 + b, cy - 9 + r, 0xffdf);
    }
    for(int r = 0; r < 19; r++)
        for(int b = 0; b < 19; b++)
            if((pointer[r] >> (18 - b)) & 1) plot(cx - 9 + b, cy - 9 + r, pointer_colour);
}

void gt_pointer(int cx, int cy, uint16_t c)
{
    pointer_colour = c;
    draw_pointer(cx, cy);
    pointer_colour = 0xf81f;
}
void gt_full_marks(void) { full_marks(); }                     /* Recursion */
void gt_full_peek(void) { full_peek_mark(); }                  /* ST3: Statistics' graph behind a popup */

static void fn_label_at(int i, int y);
void gt_fn_label(int i) { fn_label_at(i, 24); }

static void fn_label_at(int i, int y)
{
    if(!gt_set.showeq) return;     /* Settings > Show Equation */
    char lin[96], t[110];
    void (*label)(expr_t const *, char *, int) = os_extras ? m2_to_label : m2_to_os;     /* V110AUDITGRAPH: the OS writes x^(3), as in Dyna Graph */
    label(gt_fn[i].e, lin, sizeof lin);           /* EZ3: its letters as the function list draws them (V1GRAPH: 1⌟x) */
    snprintf(t, sizeof t, "\xE6\xF1%d=%s", i + 1, lin);
    if(gt_fn[i].type == GT_R) snprintf(t, sizeof t, "r%d=%s", i + 1, lin);       /* GT4 (measured) */
    if(gt_fn[i].type == GT_PARAM) {                                              /* GT4: "f1=cos(T),sin(T)" (measured) */
        char l2[96] = "";
        if(gt_fn[i].e2) label(gt_fn[i].e2, l2, sizeof l2);
        snprintf(t, sizeof t, "f%d=%s,%s", i + 1, lin, l2);
    }
    if(gt_fn[i].type == GT_EQ) snprintf(t, sizeof t, "Eq%d:%s", i + 1, lin);     /* V1GRAPH: as the Function tab names it */
    gt_readout(0, y, gt_fcol(i), t);
}

static struct { int fi, col; double x; bool coords; int m; } tr;     /* m: GT4, the member of a family */

/* V110TRACE (CG100+ extras): a graph's key points (further on, after Graph Solve's searches) */
enum { KP_MAX = 1, KP_MIN = 2, KP_ROOT = 4, KP_ISECT = 8, KP_YICEPT = 16, KP_ASYM = 32 };
#define KP_N 40
typedef struct { double x, y; uint8_t kinds; int8_t fb; bool exact; char xs[24], ys[24]; } kp_t;
typedef struct { int x0, y0, x1, y1; } kp_box_t;
static kp_t *kp;                /* (on the heap while Trace or Key Points is open: static RAM is tight) */
static int nkp, kp_fi = -1, kp_m = -1;
/* the horizontal asymptotes (Key Points) */
static double kp_hy[2];
static char kp_ht[2][24];
static int kp_nh;
static int tr_kp = -1;            /* the key point Trace is on, or -1 */
static void kp_compute(int fi);
/* the key points' memory back (leaving Trace or Key Points) */
static kp_box_t *kp_box_heap(bool on);
static void kp_release(void)
{
    free(kp);
    kp = NULL;
    nkp = 0;
    kp_fi = -1;
    kp_box_heap(false);
}
static int kp_on(double x);
static void kp_exact(int i);
static void kp_trace_rows(void);
static void kp_step(bool right);
static void kp_dashes(int x0, int y0, bool down, uint16_t c);

/* GT4: member m of row i's family: the row's colour, then the cycle on from it */
uint16_t gt_member_col(int i, int m)
{
    if(!m) return gt_fcol(i);
    char const *cyc = GT_CYCLE;
    int at = 0;
    for(int k = 0; k < 5; k++) if((uint8_t)cyc[k] == gt_fn[i].colour) at = k;
    return popup_colours[(uint8_t)cyc[(at + m) % 5]];
}

/* GT4: Trace along an r= or Param row: T (theta) from the View Window's
   minimum in steps of its pitch (measured on r=cos(theta), Xt=cos(T),
   Yt=sin(T): the point's coordinates cut to 6 characters, trailing zeros
   off; readouts r= and theta= on the bottom row; T= above X= and Y=) */
static bool trace_tvar(int i) { return gt_fn[i].on && (gt_fn[i].type == GT_R || gt_fn[i].type == GT_PARAM) && !m2_empty(gt_fn[i].e); }
static bool eq_row(int i) { return os_extras && gt_fn[i].on && gt_fn[i].type == GT_EQ && !m2_empty(gt_fn[i].e); }     /* V110IMPLICIT */
static bool trace_row(int i) { return gt_yfn(i) || trace_tvar(i) || eq_row(i); }
static double tr_t;
static bool t_point(int i, double t, double *x, double *y, double *a)
{
    bool ok = true, ok2 = true;
    func_t const *f = &gt_fn[i];
    if(f->type == GT_EQ) { *x = *a = et.x; *y = et.y; return et.ok; }      /* V110IMPLICIT */
    if(f->type == GT_R) {
        double r = gt_eval(f->e, 27, t, &ok);
        double an = ev_angle == ANGLE_RAD ? t : ev_angle == ANGLE_DEG ? t * M_PI / 180 : t * M_PI / 200;
        *a = r; *x = r * cos(an); *y = r * sin(an);
    }
    else { *x = gt_eval(f->e, 19, t, &ok); *y = f->e2 ? gt_eval(f->e2, 19, t, &ok2) : 0; *a = *x; }
    return ok && ok2;
}
/* PFIX4: a Param graph's point at T and the T range (Sketch > Tangent / Normal on a Param graph) */
bool gt_t_point(int i, double t, double *x, double *y) { double a; return gt_fn[i].type == GT_PARAM && t_point(i, t, x, y, &a); }
void gt_t_range(double *lo, double *hi, double *pitch) { *lo = tmin; *hi = tmax; *pitch = tpitch; }
void gt_t_set(double lo, double hi, double pitch) { tmin = lo; tmax = hi; tpitch = pitch; }     /* V110CONIC */
static void trim_text(double v, char *out, int size)
{
    gt_cell_text(v, out, size);
    if(strchr(out, '.') && !strchr(out, 'E')) {
        int n = (int)strlen(out);
        while(n > 1 && out[n - 1] == '0') out[--n] = 0;
        if(out[n - 1] == '.') out[n - 1] = 0;
    }
}
/* the readouts: 10 digits after the point below 1 (measured: Y=0.0627905195) */
static void t_num(double v, char *out, int size)
{
    if(fabs(v) < 1) v = round(v * 1e10) / 1e10;
    ev_num_text(v, 10, (char)0x87, out, size);
}
static void trace_t_screen(void)
{
    double x = 0, y = 0, a = 0;
    bool ok = t_point(tr.fi, tr_t, &x, &y, &a);
    gt_no_tabs = true;
    gt_guide_on = ok;
    gt_guide_x = x;
    gt_guide_y = y;
    draw_graph();
    gt_guide_on = false;
    gt_no_tabs = false;
    os_status(&img_gt_status_trace);
    gt_fn_label(tr.fi);
    char ts[24], as[24] = "", bs[24] = "", t[64];
    t_num(tr_t, ts, sizeof ts);
    if(ok) {
        t_num(a, as, sizeof as);
        t_num(y, bs, sizeof bs);
        int cx = gt_sx(x), cy = gt_sy(y);
        if(cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1) {
            draw_pointer(cx, cy);
            plot(cx, cy, 0xffff);       /* V1GRAPH: open in the middle, as the y= Trace's (r= and Param not measured) */
            if(tr.coords && gt_set.coord) {
                char p[16], q[16];
                trim_text(x, p, sizeof p);
                trim_text(y, q, sizeof q);
                snprintf(t, sizeof t, "(%s,%s)", p, q);
                graph_label(beside(cx, 9, os_text_width(OSF_SMALL, t)), cy + 2, t);
            }
        }
    }
    if(!gt_set.coord) return;
    if(gt_fn[tr.fi].type == GT_R) {
        snprintf(t, sizeof t, "r=%s", as);
        gt_readout(0, at_bottom(198), OS_BLACK, t);
        snprintf(t, sizeof t, "\xE6\x47=%s", ts);
        gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    }
    else {
        if(gt_fn[tr.fi].type == GT_EQ) {          /* V110IMPLICIT: a key point's name; Settings > Derivative's dy/dx */
            double gx, gy;
            exact_row(et.what, "", "", at_bottom(180), at_bottom(174), at_bottom(156));
            if(gt_derivative && ok && et_grad(x, y, &gx, &gy) && gy) {
                double d = -gx * et_ky() / (gy * et_kx());
                gt_cell_text(fabs(d) < 1e-8 ? 0 : round(d * 1e8) / 1e8, ts, sizeof ts);
                snprintf(t, sizeof t, "d\xe6\xf0/d\x90=%s", ts);
                gt_readout(at_mid_x(192), at_bottom(174), OS_BLACK, t);
            }
        }
        else {
        snprintf(t, sizeof t, "T=%s", ts);
        gt_readout(0, at_bottom(174), OS_BLACK, t);
        }
        snprintf(t, sizeof t, "X=%s", as);
        gt_readout(0, at_bottom(198), OS_BLACK, t);
        snprintf(t, sizeof t, "Y=%s", bs);
        gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    }
}

static int calc_rad_fn(int fi);              /* UX7 */
static void calc_rad_text(int x, int y);
static bool tr_behind;              /* V110KEYS (measured): behind the X: box the pointer is not there */
static void trace_screen(void)
{
    if(trace_tvar(tr.fi) || eq_row(tr.fi)) { trace_t_screen(); return; }      /* GT4; V110IMPLICIT */
    bool ok;
    double y = gt_fval_any(tr.fi, tr.x, &ok);
    kp_t const *kpp = tr_kp >= 0 && tr_kp < nkp ? &kp[tr_kp] : NULL;     /* V110TRACE: on a key point */
    if(kpp) { ok = !(kpp->kinds & KP_ASYM); y = kpp->y; }
    gt_no_tabs = true;
    gt_guide_on = ok;
    gt_guide_x = tr.x;
    gt_guide_y = y;
    draw_graph();
    gt_guide_on = false;
    gt_no_tabs = false;
    if(kpp && !ok) kp_dashes(gt_sx(tr.x), 0, true, OS_BLACK);      /* V110TRACE: an asymptote's line */
    if(!gt_split_live) os_status(&img_gt_status_trace);      /* (V1APPS3, measured: the half window's Trace keeps the status bar) */
    gt_fn_label(tr.fi);
    char xs[24], ys[24] = "ERROR", t[64];      /* V1GRAPH: no value there: "Y=ERROR" (measured: sqrt(4-x^2) at x=2.1) */
    gt_num_text(tr.x, xs, sizeof xs);
    if(ok) {
        gt_num_text(y, ys, sizeof ys);
        int cx = gt_sx(tr.x), cy = gt_sy(y);
        if(!tr_behind) draw_pointer(cx, cy);
        if(!gt_split_live && !tr_behind) plot(cx, cy, 0xffff);           /* V1GRAPH: Trace's pointer is open in the middle (measured: x^2 at x=1; G-Solve's is not; V1APPS3: the half window's is not) */
        if(tr.coords && gt_set.coord && !gt_split_live && cy >= PY0 && cy <= PY1) {     /* (V110KEYS, measured: none for a point outside) */
            coord_text(tr.x, y, t, sizeof t);
            graph_label(beside(cx, 9, os_text_width(OSF_SMALL, t)), cy + 2, t);
        }
    }
    if(gt_derivative && ok) {      /* Settings > Derivative (measured) */
        bool o1, o2;
        double h = (gt_xmax - gt_xmin) * 1e-6;
        int was = calc_rad_fn(tr.fi);                   /* UX7: dy/dx in radians with + on */
        double d = (gt_fval(tr.fi, tr.x + h, &o1) - gt_fval(tr.fi, tr.x - h, &o2)) / (2 * h);
        bool rad = false;
        if(was != ev_angle) {
            ev_angle = was;
            bool p1, p2;
            double d0 = (gt_fval(tr.fi, tr.x + h, &p1) - gt_fval(tr.fi, tr.x - h, &p2)) / (2 * h);
            rad = !(p1 && p2) || fabs(d - d0) > 1e-8 * (fabs(d) > 1 ? fabs(d) : 1);
        }
        if(o1 && o2 && rad) calc_rad_text(0, at_bottom(174));
        if(o1 && o2) {
            char s[24];
            gt_cell_text(fabs(d) < 1e-8 ? 0 : round(d * 1e8) / 1e8, s, sizeof s);
            snprintf(t, sizeof t, "d\xe6\xf0/d\x90=%s", s);
            gt_readout(at_mid_x(192), at_bottom(174), OS_BLACK, t);
        }
    }
    kp_trace_rows();               /* V110TRACE: a key point's names and exact values */
    if(!gt_set.coord) return;      /* Settings > Coord */
    snprintf(t, sizeof t, "X=%s", xs);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    snprintf(t, sizeof t, "Y=%s", ys);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
}

static void trace_frame(void) { trace_screen(); dupdate(); }
static void behind_trace(void) { tr_behind = true; trace_screen(); tr_behind = false; }

/* Trace: LEFT/RIGHT move 3 columns, UP/DOWN change graph, a number goes to
   that x, OK keeps the point with its coordinates, BACK leaves */
void gt_trace(void)
{
    tr.fi = 0;
    while(tr.fi < gt_nfn && (!trace_row(tr.fi))) tr.fi++;       /* GT4: r= and Param too */
    if(tr.fi >= gt_nfn) return;
    tr_t = tmin;
    tr.col = (GX0 + GX1) / 2;
    tr.x = gt_col_x(tr.col);
    tr.coords = true;
    tr.m = 0;
    /* V1APPS3 (measured): the half window's Trace goes along the table's x values, from the first
       row whichever row is lit; LEFT / RIGHT stop at the ends, OK and the number keys do nothing */
    int row = 0;
    bool by_rows = gt_split_live || gt_points_mode;     /* (V110AUDITGRAPH, measured: Graph Points' Trace too; OK shows the coordinates there) */
    if(by_rows) {
        if(!gt_ntx) return;
        tr.x = gt_tx[0];
        tr.col = gt_sx(tr.x);
    }
    /* V110TRACE (+ on): LEFT / RIGHT stop on the key points they pass (not in the half window, whose
       Trace goes by the table's rows) */
    bool smart = os_extras && !by_rows;
    tr_kp = -1;
    et.fi = -1;
    kp_release();
    key_wait_release();
    while(1) {
        if(fabs(tr.x) < 1e-12 * (gt_xmax - gt_xmin)) tr.x = 0;
        gt_member = tr.m;
        if(eq_row(tr.fi) && et.fi != tr.fi) et_start(tr.fi);     /* V110IMPLICIT */
        if(eq_row(tr.fi)) eq_prep(tr.fi);
        bool shown = false;
        if(!smart || !gt_yfn(tr.fi)) tr_kp = -1;
        else if(kp_fi != tr.fi || kp_m != tr.m) {
            /* the frame first, then the graph's key points (a few hundred values) */
            tr_kp = -1;
            trace_screen();
            dupdate();
            kp_compute(tr.fi);
            gt_exact_begin();
            tr_kp = kp_on(tr.x);
            shown = tr_kp < 0;
        }
        if(tr_kp >= 0 && !kp[tr_kp].exact) {
            gt_exact_slow = trace_frame;      /* the decimals first when a trig solve is to come */
            kp_exact(tr_kp);
            gt_exact_slow = NULL;
        }
        if(!shown) {
            trace_screen();
            dupdate();
        }
        int k = key_wait();
        if(k == K_EXE) k = K_OK;        /* V110AUDITGRAPH (measured): it shows the coordinates too (it left Trace) */
        if(k == K_BACK || k == K_AC || k == K_HOME) break;
        if(by_rows && k != K_UP && k != K_DOWN && (gt_split_live || k != K_OK)) {
            if(k == K_RIGHT && row + 1 < gt_ntx) row++;
            if(k == K_LEFT && row > 0) row--;
            tr.x = gt_tx[row];
            tr.col = gt_sx(tr.x);
            continue;
        }
        if((k == K_RIGHT || k == K_LEFT) && eq_row(tr.fi)) { et_step(k == K_RIGHT ? 1 : -1); continue; }    /* V110IMPLICIT */
        if((k == K_RIGHT || k == K_LEFT) && trace_tvar(tr.fi)) {     /* GT4: T / theta by the pitch */
            tr_t += k == K_RIGHT ? tpitch : -tpitch;
            if(tr_t > tmax) tr_t = tmax;
            if(tr_t < tmin) tr_t = tmin;
            if(fabs(tr_t) < 1e-12) tr_t = 0;
            continue;
        }
        if((k == K_RIGHT || k == K_LEFT) && smart && gt_yfn(tr.fi) && kp_fi == tr.fi) {
            kp_step(k == K_RIGHT);          /* V110TRACE */
            continue;
        }
        if(k == K_RIGHT || k == K_LEFT) {
            tr.col += k == K_RIGHT ? 3 : -3;
            clamp(&tr.col, TX0, TX1);
            tr.x = gt_col_x(tr.col);
        }
        if(k == K_OK && gt_nmark < NMARK && (trace_tvar(tr.fi) || eq_row(tr.fi))) {      /* GT4 */
            double x, y, a;
            if(t_point(tr.fi, tr_t, &x, &y, &a)) { gt_mark_x[gt_nmark] = x; gt_mark_y[gt_nmark] = y; gt_mark_left[gt_nmark] = true; gt_mark_dy[gt_nmark] = -11; gt_nmark++; }
            continue;
        }
        if(k == K_OK && gt_nmark < NMARK) {
            bool ok;
            double y = gt_fval_any(tr.fi, tr.x, &ok);
            if(ok) mark_add(tr.x, y);
        }
        int typed = popup_value_key(k);     /* V110AUDITGRAPH (measured): every key that types: SHIFT 7 is π, not 7 */
        if(typed < 0) continue;
        if(typed) {
            double v;
            if(eq_row(tr.fi)) {             /* V110IMPLICIT: the point of the curve at that x nearest the one shown */
                double y = et.y;
                if(gt_ask_number("X:", &v, k, behind_trace) && (eq_prep(tr.fi), et_at(v, &y))) { et.x = v; et.y = y; et.ok = true; et.what[0] = 0; }
            }
            else if(trace_tvar(tr.fi)) {          /* GT4: the T (theta) to go to (not measured) */
                if(gt_ask_number(gt_fn[tr.fi].type == GT_R ? "\xE6\x47:" : "T:", &v, k, trace_screen)) tr_t = v;
            }
            else if(gt_ask_x("X:", &v, k, behind_trace)) {
                tr.x = v;
                tr.col = gt_sx(v);
                tr_kp = smart && kp_fi == tr.fi ? kp_on(v) : -1;     /* V110TRACE */
            }
        }
        if(k == K_DOWN || k == K_UP) {
            /* GT4: through a family's members first (measured: DOWN from the
               last goes round to the first of the next graph) */
            if(k == K_DOWN && tr.m + 1 < gt_members(tr.fi)) { tr.m++; continue; }
            if(k == K_UP && tr.m > 0) { tr.m--; continue; }
            int d = k == K_DOWN ? 1 : gt_nfn - 1;
            for(int s = 0; s < gt_nfn; s++) {
                tr.fi = (tr.fi + d) % gt_nfn;
                if(trace_row(tr.fi)) break;
            }
            int nm = gt_members(tr.fi);
            tr.m = k == K_UP && nm > 1 ? nm - 1 : 0;
        }
    }
    gt_member = 0;
    gt_graph_full = true;
    tr_kp = -1;
    kp_release();
}
void gt_behind_func(void) { gt_draw_functions(NULL, -1); }

int gt_first_graph(void)
{
    for(int i = 0; i < gt_nfn; i++)
        if(gt_yfn(i)) return i;
    return -1;
}

int gt_step_graph(int fi, bool down)
{
    for(int s = 0; s < gt_nfn; s++) {
        fi = (fi + (down ? 1 : gt_nfn - 1)) % gt_nfn;
        if(gt_yfn(fi)) break;
    }
    return fi;
}

/* a Tangent or Normal line's point, labelled: right and above; left and
   below if that would sit on an earlier label */
void gt_keep_mark(double x, double y)
{
    if(gt_nmark >= NMARK) return;
    bool over = false;
    for(int i = 0; i < gt_nmark; i++)
        if(abs(gt_sx(gt_mark_x[i]) - gt_sx(x)) < 40 && abs(gt_sy(gt_mark_y[i]) - gt_sy(y)) < 12) over = true;
    gt_mark_x[gt_nmark] = x; gt_mark_y[gt_nmark] = y;
    gt_mark_left[gt_nmark] = over; gt_mark_dy[gt_nmark] = over ? 2 : -11;
    gt_nmark++;
}

static double zoom_hist[8][6];
static int nzoom_hist;
/* Zoom Original goes back to the window as it was before the first zoom since
   the graph was drawn or the window was set */
static double orig[6];
static bool zoomed;

static void push_window(void)
{
    if(nzoom_hist == 8) { memmove(zoom_hist, zoom_hist + 1, sizeof zoom_hist[0] * 7); nzoom_hist--; }
    double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
    memcpy(zoom_hist[nzoom_hist++], w, sizeof w);
}

/* the graph drawn anew, as for a new window, loses the sketches and the
   points marked on it (measured) */
static void window_changed(void)
{
    gt_sketch_clear();
    gt_nmark = 0;
}

static void set_window(double const *w)
{
    gt_xmin = w[0]; gt_xmax = w[1]; gt_xscl = w[2]; gt_ymin = w[3]; gt_ymax = w[4]; gt_yscl = w[5];
}


//--- Popups with values (View Window, Table Setting) -------------------------

/* Their button rows are pills (cut from the OS); the values are underlined */
static int pill_row;           /* the item popup_art draws, and which picture */
static uint8_t const *pill_off, *pill_on;
static int pill_x, pill_w;

static void pill_picture(int i, int y, bool sel)
{
    if(i != pill_row) return;
    uint8_t const *b = sel ? pill_on : pill_off;
    if(sel) theme_sel_pill(OS_X + pill_x, OS_Y + y - 3, OS_X + pill_x + pill_w - 1, OS_Y + y - 3 + PILL_TABLE_OFF_H - 1);
    int nb = (pill_w + 7) / 8;
    for(int r = 0; r < PILL_TABLE_OFF_H; r++)
        for(int c = 0; c < pill_w; c++) {
            bool black = (b[r * nb + c / 8] >> (7 - c % 8)) & 1;
            /* only the pill itself: the dotted line above it stays */
            int first = 0, last = pill_w - 1;
            while(first < pill_w && !((b[r * nb + first / 8] >> (7 - first % 8)) & 1)) first++;
            while(last > first && !((b[r * nb + last / 8] >> (7 - last % 8)) & 1)) last--;
            if(c >= first && c <= last)
                gint_vram[DWIDTH * (OS_Y + y - 3 + r) + OS_X + pill_x + c] = black ? OS_BLACK : OS_WHITE;
        }
}

static void pill_art(int i, int y, bool sel)
{
    pill_picture(i, y, sel);
    if(lang_cur && i == pill_row) lang_button(OS_X + pill_x, OS_Y + y - 3, pill_w, 24, pill_x == 286 ? LANG_ID(560, "Draw") : "Display Table");
}
void gt_pill_set(int row, bool draw)
{
    pill_row = row;
    pill_off = draw ? pill_draw_off : pill_table_off;
    pill_on = draw ? pill_draw_on : pill_table_on;
    pill_x = draw ? 286 : 209;
    pill_w = draw ? PILL_DRAW_ON_W : PILL_TABLE_ON_W;
}

void (*gt_form_art)(int i, int y, bool sel);
/* The popup on show, so a dialog can be put over it */
gt_form_t gt_form;
void gt_behind_form(void)
{
    popup_art = gt_form_art ? gt_form_art : pill_art;
    popup_draw(gt_form.title, gt_form.it, gt_form.n, gt_form.sel, gt_form.under);
    popup_art = NULL;
}

int gt_form_run(char const *title, popitem_t const *it, int n, int sel, void (*under)(void))
{
    popup_art = gt_form_art ? gt_form_art : pill_art;
    sel = popup_list(title, it, n, sel, under);
    popup_art = NULL;
    return sel;
}

bool (*gt_value_hook)(double v, char *out, int size);     /* Recursion cuts instead */

/* A value as these popups write it: 10 characters, cut not rounded
   (GT5, measured on the Trig window: 9.42477796, -9.4247779, 1.57079632,
   0.04986655, 2.85714285); else 8 digits, at most 8 decimals */
void gt_value_text(double v, char *out, int size)
{
    if(gt_value_hook && gt_value_hook(v, out, size)) return;
    if(v != 0 && (fabs(v) < 0.01 || fabs(v) >= 1e10)) { gt_x10_text(v, 10, false, out, size); return; }     /* V110AUDITGRAPH (measured) */
    ev_num_text(v, 10, (char)0x87, out, size);     /* (V110CONIC, measured: rounded to ten digits, then cut) */
    char const *dot = strchr(out, '.');
    if(dot && !strchr(out, 'E') && !strchr(out, 0x0F) && dot - out < 10 && size > 10) {
        int n = (int)strlen(out);
        if(n > 10) n = 10;
        while(n > 0 && out[n - 1] == '0') n--;
        if(n > 0 && out[n - 1] == '.') n--;
        out[n] = 0;
        return;
    }
    if(!dot && !strchr(out, 'E') && !strchr(out, 0x0F) && strlen(out) <= 10) return;
    for(int sig = 8; sig > 0; sig--) {
        ev_num_text(v, sig, (char)0x87, out, size);
        char const *dot = strchr(out, '.');
        if(!dot || strchr(out, 'E') || strchr(out, 0x0F)) break;
        if(strlen(dot + 1) <= 8) break;
    }
}

/* Edit a value in the entry dialog over the form: OK on the row shows the
   old value with the cursor before it; a typed key (popup_typed) starts
   afresh. True if *v was given a new number. */
char const *gt_form_why;                    /* CG100+'s Error Reasons line for it, or NULL */
char const *(*gt_form_check)(double *v);    /* V110G3D: a value that can't be: its message, then back to what was typed; may round it */
bool gt_form_edit(char const *label, double *v)
{
    int first = popup_typed;
    bool thin = false;                  /* V110KEYS (measured): the old value's ×10 is the thin one */
    expr_t *e = m2_new(NULL, 0, false);
    if(first < 0) {
        cursor_t c = { e, 0 };
        char old[24];
        /* (GT5, measured: the line shows 13 digits, -9.424777960769) */
        if(gt_value_hook) gt_value_text(*v, old, sizeof old);
        else if(*v != 0 && (fabs(*v) < 0.01 || fabs(*v) >= 1e10)) {      /* V110AUDITGRAPH (measured): 2×10-03, 1×10+12 */
            int e = (int)floor(log10(fabs(*v)) + 1e-12);
            ev_num_text(*v / pow(10, e), 13, (char)0x87, old, 17);
            snprintf(old + strlen(old), 7, "\x0f%c%02d", e < 0 ? 0x87 : '+', e < 0 ? -e : e);
        }
        else ev_num_text(*v, *v < 0 ? 13 : 14, (char)0x87, old, sizeof old);     /* (V110G3D, measured: 3.1415926535898: 15 places) */
        m2_insert_string(&c, old);
        thin = strchr(old, 0x0F) != NULL;
        first = -2;
    }
    bool ok;
    while(m2_value_line = thin, ok = popup_input(label, e, gt_behind_form, first), m2_value_line = false, ok) {
        if(m2_empty(e)) { first = -1; continue; }       /* V110DYNA (measured): EXE on nothing does nothing */
        char ascii[128];
        double val;
        m2_to_ascii(e, ascii, sizeof ascii);
        /* a (-) sign straight after a digit is an error, as on the OS */
        bool bad = false;
        for(char const *p = ascii; *p; p++)
            if(*p == '~' && p > ascii && ((p[-1] >= '0' && p[-1] <= '9') || p[-1] == '.')) bad = true;
        bool good = !bad && ev_value(ascii, &val);
        char const *no = good ? gt_form_check ? gt_form_check(&val) : NULL : bad ? "Syntax ERROR" : ev_message(ev_value_err);
        if(!no) { *v = val; break; }
        popup_message(no, os_extras && set_reasons ? gt_form_why : NULL, gt_behind_form);
        gt_form_why = NULL;
        first = gt_form_check ? -2 : -3;    /* back to what was typed, the cursor where it was (3D Graph, measured: before it) */
    }
    m2_free(e);
    return ok;
}

/* Pre-set Windows. Trigonometric goes by the angle unit; Square (a menu of
   its own) makes the dots square, keeping the y axis (Y Base) or the x axis
   (X Base) as it is. True if a window was set. */
bool gt_vw_preset;
/* the title's first part is an ellipsis: three 2 px dots drawn over the
   cell its stand-in glyph takes */
static int dots_x = 64;
static void title_dots(int i, int y, bool sel)
{
    (void)y; (void)sel;
    if(i || lang_cur) return;               /* (V200LANG: popup.c draws them, where that title is) */
    for(int r = 45; r < 63; r++) {         /* and the rest sits a dot further right */
        uint16_t *p = &gint_vram[DWIDTH * (FR_Y + at_mid_y(r)) + FR_X + at_mid_x(0)];
        for(int x = 340; x > dots_x + 12; x--) p[x] = p[x - 1];
    }
    for(int x = dots_x - 4; x < dots_x + 12; x++)
        for(int r = 45; r < 63; r++)
            gt_plot(at_mid_x(x), at_mid_y(r), (x - dots_x) % 4 < 2 && x >= dots_x && x < dots_x + 10 && (r == 53 || r == 54)
                                                  ? OS_BLACK : OS_WHITE);
}
void gt_dots_title(int x) { popup_art = x ? title_dots : NULL; popup_art_whole = x != 0; dots_x = x ? x : 64; }
/* Trigonometric: three half turns each side in the angle unit, scale a
   quarter turn; y -1.6 to 1.6, scale 0.5 (measured, Radian and Degree) */
static void trig_window(int angle, double w[6])
{
    double half = angle == ANGLE_DEG ? 180 : angle == ANGLE_GRA ? 200 : M_PI;
    double const t[6] = { -3 * half, 3 * half, half / 2, -1.6, 1.6, 0.5 };
    memcpy(w, t, sizeof t);
}

/* GT5 (CG100+): SHIFT SETTINGS swaps Degree and Radian; a window that is the
   Trig preset of the old unit becomes the new unit's (sin x stays a sine) */
void gt_angle_toggle(void)
{
    double w[6];
    trig_window(ev_angle, w);
    bool trig = gt_xmin == w[0] && gt_xmax == w[1] && gt_xscl == w[2] && gt_ymin == w[3]
                && gt_ymax == w[4] && gt_yscl == w[5];
    settings_angle_toggle();
    if(trig) { trig_window(ev_angle, w); set_window(w); }
}

static bool preset_menu(void (*under)(void))
{
    static popitem_t const pre[4] = { { "Initialize", NULL, 0 }, { "Trigonometric", NULL, 0 },
                                      { LANG_ID(556, "Standard"), NULL, 0 }, { "Square", NULL, POP_CHEVRON } };
    static popitem_t const base[2] = { { "Y Base", NULL, 0 }, { "X Base", NULL, 0 } };
    int p = 0, b = 0;
    while(1) {
        popup_bar_short = gt_data_draw != NULL;     /* V110KEYS (measured): Statistics' lit row is the shorter one */
        p = popup_list("View Window > Pre-set Windows", pre, 4, p, under);
        popup_bar_short = false;
        if(p < 0) return false;
        if(p < 3) break;
        popup_art = title_dots;
        popup_art_whole = true;
        b = popup_list("\xe6\x9e > Pre-set Windows > Square", base, 2, 0, under);
        popup_art_whole = false;
        popup_art = NULL;
        if(b >= 0) break;
    }
    push_window();
    if(p == 0) { double const w[6] = { -6.3, 6.3, 1, -3.1, 3.1, 1 }; set_window(w); }
    if(p == 1) { double w[6]; trig_window(ev_angle, w); set_window(w); }
    if(p == 2) { double const w[6] = { -10, 10, 1, -10, 10, 1 }; set_window(w); }
    if(p == 3 && b == 0) {
        double c = (gt_xmin + gt_xmax) / 2, h = (gt_ymax - gt_ymin) * (GX1 - GX0) / (GY1 - GY0) / 2;
        gt_xmin = c - h; gt_xmax = c + h;
    }
    if(p == 3 && b == 1) {
        double c = (gt_ymin + gt_ymax) / 2, h = (gt_xmax - gt_xmin) * (GY1 - GY0) / (GX1 - GX0) / 2;
        gt_ymin = c - h; gt_ymax = c + h;
    }
    return true;
}

/* View Window (measured): [Draw], Pre-set Windows >, x Minimum, x Maximum,
   x Scale, x Dot Value, y Minimum, y Maximum, y Scale, T,θ Minimum/Maximum/
   Pitch. The Draw button is there when the popup opens on the way to the
   graph, not from the graph's own Tools. True if Draw was pressed. */
bool gt_view_window(void (*under)(void), bool with_draw)
{
    static char v[10][24];
    int sel = 0, d = with_draw ? 1 : 0;
    while(1) {
        double dot = (gt_xmax - gt_xmin) / (GX1 - GX0);
        double vv[10] = { gt_xmin, gt_xmax, gt_xscl, dot, gt_ymin, gt_ymax, gt_yscl, tmin, tmax, tpitch };
        for(int q = 0; q < 10; q++) gt_value_text(vv[q], v[q], 24);
        static char const *const names[10] = { "\x90 Minimum", "\x90 Maximum", "\x90 Scale",
            "\x90 Dot Value", "\xE6\xF0 Minimum", "\xE6\xF0 Maximum", "\xE6\xF0 Scale",
            "T,\xE6\x47 Minimum", "T,\xE6\x47 Maximum", "T,\xE6\x47 Pitch" };
        static popitem_t it[12];
        int n = 0;
        if(with_draw) it[n++] = (popitem_t){ "", NULL, POP_PILL };
        it[n++] = (popitem_t){ "Pre-set Windows", NULL, POP_CHEVRON };
        for(int q = 0; q < 10; q++) it[n++] = (popitem_t){ names[q], v[q], POP_VALUE };
        gt_pill_set(with_draw ? 0 : -1, true);
        sel = gt_form_run("View Window", it, n, sel, under);
        if(sel < 0) return false;
        gt_form.title = "View Window"; gt_form.it = it; gt_form.n = n; gt_form.sel = popup_from; gt_form.under = under;
        if(with_draw && sel == 0) return true;
        if(sel == d) {
            if(preset_menu(under)) {
                sel = 0;                             /* back on the first row, Draw */
                zoomed = false;
                gt_vw_preset = true;
            }
            continue;
        }
        int q = sel - d - 1;
        double *dst[10] = { &gt_xmin, &gt_xmax, &gt_xscl, &dot, &gt_ymin, &gt_ymax, &gt_yscl, &tmin, &tmax, &tpitch };
        char label[32];
        snprintf(label, sizeof label, "%s:", names[q]);
        double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
        double val = *dst[q];
        if(gt_form_edit(label, &val)) {
            window_changed();
            push_window();
            zoomed = false;
            if(q == 3) { double cx = (gt_xmin + gt_xmax) / 2; if(val > 0) { gt_xmin = cx - val * (GX1 - GX0) / 2; gt_xmax = cx + val * (GX1 - GX0) / 2; } }
            else *dst[q] = val;
            if(!os_extras) gt_vw_preset = true;      /* V110AUDITGRAPH (measured): any change drops the graph; CG100+ draws it in the new window */
            /* (the ends may cross while both are being typed) */
            if(gt_xmax == gt_xmin || gt_ymax == gt_ymin) set_window(w);
            if(sel < n - 1) sel++;
        }
    }
}


/* Zoom (Tools > Zoom): In/Out by the factors (2, 2) about the centre, Auto
   (y range from the graphs over the x range), Square, Integer (1 per dot),
   Round (dot 0.1), Original (as first drawn), Previous. */
double gt_zfx = 2, gt_zfy = 2;       /* (APPS1: Statistics' graphs use them too) */
static void draw_pointer(int cx, int cy);

/* "Select center position" (Zoom In/Out, measured): trace-like pointer on
   the first graph, X=/Y= readout, IN/OUT at the bottom right; OK picks */
static char const *pick_status = "Select center position";
static int pick_col, pick_row;     /* where the pointer was left */
static bool box_on;                /* Zoom Box: a box from (box_col, box_row) */
static int box_col, box_row;
static double box_x, box_y;
static bool pick_center(char const *what, double *px, double *py)
{
    /* a free pointer from the middle of the window (measured: X=0 Y=0 on the
       Standard window); arrows move it 3 px */
    int col = (GX0 + GX1) / 2, row = gt_sy((gt_ymin + gt_ymax) / 2);
    if(box_on) { col = pick_col; row = pick_row; }
    key_wait_release();
    while(1) {
        double x = gt_col_x(col);
        double y = gt_row_y(row);
        if(fabs(x) < 1e-12 * (gt_xmax - gt_xmin)) x = 0;
        if(fabs(y) < 1e-12 * (gt_ymax - gt_ymin)) y = 0;
        gt_no_tabs = true;
        draw_graph();
        gt_no_tabs = false;
        gt_status_prompt(pick_status);
        if(box_on) {
            int x0 = box_col < col ? box_col : col, x1 = box_col < col ? col : box_col;
            int y0 = box_row < row ? box_row : row, y1 = box_row < row ? row : box_row;
            int in = gt_data_draw != NULL;      /* V110KEYS (measured): a dot thicker over Statistics' graphs */
            for(int x = x0 - 1; x <= x1 + 1; x++) for(int d = -1; d <= in; d++) { plot(x, y0 + d, 0xf81f); plot(x, y1 - d, 0xf81f); }
            for(int y = y0 - 1; y <= y1 + 1; y++) for(int d = -1; d <= in; d++) { plot(x0 + d, y, 0xf81f); plot(x1 - d, y, 0xf81f); }
        }
        draw_pointer(col, row);
        char t[48], a[24];
        gt_num_text(x, a, sizeof a); snprintf(t, sizeof t, "X=%s", a);
        gt_readout(0, at_bottom(198), OS_BLACK, t);
        gt_num_text(y, a, sizeof a); snprintf(t, sizeof t, "Y=%s", a);
        gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
        int w = os_text_width(OSF_MENU, what);
        gt_readout(at_right(379) - w, at_bottom(174), OS_BLACK, what);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) return false;
        if(k == K_OK || k == K_EXE) { *px = x; *py = y; pick_col = col; pick_row = row; return true; }
        gt_pointer_move(k, &col, &row);         /* (V110AUDITGRAPH, measured: the number keys jump here too) */
    }
}

/* Zoom Box: two corners picked with the pointer, the box drawn from the first */
static void zoom_box(void)
{
    double x0, y0, x1, y1;
    pick_status = "Select range start point";
    bool ok = pick_center("BOX", &x0, &y0);
    if(ok) {
        pick_status = "Select range end point";
        box_on = true;
        box_x = x0; box_y = y0;
        box_col = pick_col; box_row = pick_row;
        do ok = pick_center("BOX", &x1, &y1);
        while(ok && (x0 == x1 || y0 == y1));        /* V110KEYS (measured): OK on no box at all stays there */
        box_on = false;
    }
    pick_status = "Select center position";
    if(!ok) return;
    push_window();
    zoomed = true;
    gt_xmin = x0 < x1 ? x0 : x1; gt_xmax = x0 < x1 ? x1 : x0;
    gt_ymin = y0 < y1 ? y0 : y1; gt_ymax = y0 < y1 ? y1 : y0;
}

/* Zoom In/Out Factors (measured): two value rows in the popup */
static void zoom_factors(void) { gt_zoom_factors(gt_behind_tool); }
void gt_zoom_factors(void (*under)(void))
{
    int sel = 0;
    while(1) {
        static char v[2][24];
        static popitem_t it[2];
        gt_value_text(gt_zfx, v[0], 24);
        gt_value_text(gt_zfy, v[1], 24);
        it[0] = (popitem_t){ "X factor", v[0], POP_VALUE };
        it[1] = (popitem_t){ "Y factor", v[1], POP_VALUE };
        gt_pill_set(-1, false);
        sel = gt_form_run("Zoom In/Out Factors", it, 2, sel, under);
        if(sel < 0) return;
        gt_form.title = "Zoom In/Out Factors"; gt_form.it = it; gt_form.n = 2; gt_form.sel = popup_from; gt_form.under = under;
        double val = sel ? gt_zfy : gt_zfx;
        if(gt_form_edit(sel ? "Y factor:" : "X factor:", &val) && val > 0) {
            if(sel) gt_zfy = val;
            else gt_zfx = val;
            if(sel < 1) sel++;
        }
    }
}

/* 1, 2 or 5 times a power of ten, at most v */
double gt_nice_scale(double v);
static double nice_scale(double v)
{
    if(!(v > 0)) return 1;
    double p = pow(10, floor(log10(v) + 1e-9));
    return v >= 5 * p * (1 - 1e-9) ? 5 * p : v >= 2 * p * (1 - 1e-9) ? 2 * p : p;
}

double gt_nice_scale(double v) { return nice_scale(v); }       /* EACT3 */
static double round_to(double v, double unit) { return round(v / unit) * unit; }

/* V1APPS3: Zoom Auto's scales (measured on 40 windows and graphs): from half the range h, the
   power of ten p with 1 < h/p <= 10; p, or 2p when h/p is 9 or more, or 5p when h is p times 10
   exactly (h 6.3 gives 1, 9.01 gives 2, 10 gives 5, 10.5 gives 10, 68 gives 10, 100 gives 50) */
static double auto_scale(double lo, double hi)
{
    double h = (hi - lo) / 2;
    if(!(h > 0)) return 1;
    double p = pow(10, floor(log10(h) - 1e-12)), m = h / p;
    return m >= 10 * (1 - 1e-12) ? 5 * p : m >= 9 ? 2 * p : p;
}

/* Zoom Square and Zoom Round open the scales up when the ticks would crowd
   (measured: 5 became 10 at 7 px a tick) */
static void open_scales(void)
{
    for(int i = 0; i < 20 && gt_xscl > 0 && gt_xscl * (GX1 - GX0) / (gt_xmax - gt_xmin) < 9; i++) gt_xscl = nice_scale(gt_xscl * 2.5);
    for(int i = 0; i < 20 && gt_yscl > 0 && gt_yscl * (GY1 - GY0) / (gt_ymax - gt_ymin) < 9; i++) gt_yscl = nice_scale(gt_yscl * 2.5);
}

/* Zoom (items as listed): 0 Auto, 1 Box, 2 In, 3 Out, 4 Square, 5 Integer,
   6 Round, 7 Original, 8 In/Out Factors, 9 Previous */
bool (*gt_auto_range)(double *lim);      /* V110CONIC: Zoom Auto's xmin, xmax, ymin, ymax from an app's own curve */
void gt_zoom(int z)
{
    double cx = (gt_xmin + gt_xmax) / 2, cy = (gt_ymin + gt_ymax) / 2;
    double hx = (gt_xmax - gt_xmin) / 2, hy = (gt_ymax - gt_ymin) / 2;
    if(z == 9) { if(nzoom_hist) set_window(zoom_hist[--nzoom_hist]); return; }
    if(z == 7) { if(zoomed) { push_window(); set_window(orig); zoomed = false; } return; }
    /* (V110CONIC, measured: Conic Graphs' points stay while the centre or box is picked; draw_extra takes them off) */
    if(z != 8 && !(gt_extra_draw && (z == 1 || z == 2 || z == 3 || z == 5))) window_changed();
    if(!zoomed && z <= 6) {
        double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
        memcpy(orig, w, sizeof w);
    }
    if(z == 8) { zoom_factors(); return; }
    if(z == 1) { zoom_box(); return; }
    if(z == 2 || z == 3 || z == 5) {
        double px, py;
        if(!pick_center(z == 2 ? "IN" : z == 3 ? "OUT" : "INTEGER", &px, &py)) return;
        cx = px; cy = py;
    }
    if(z == 0 && gt_auto_range) {
        double w[4] = { gt_xmin, gt_xmax, gt_ymin, gt_ymax };
        if(!gt_auto_range(w)) return;
        zoomed = true;
        push_window();
        gt_xmin = w[0]; gt_xmax = w[1]; gt_ymin = w[2]; gt_ymax = w[3];
        gt_xscl = auto_scale(gt_xmin, gt_xmax);
        gt_yscl = auto_scale(gt_ymin, gt_ymax);
        return;
    }
    if(z == 0) {
        /* the x range stays; y runs exactly from the lowest value to the highest */
        double lo = 1e300, hi = -1e300;
        for(int i = 0; i < gt_nfn; i++) {
            if(!gt_yfn(i)) continue;
            if(gt_split_live || gt_points_mode) {             /* V1APPS3 (measured): the half window's: the table's points */
                for(int r = 0; r < gt_ntx; r++) {
                    bool ok;
                    double v = gt_fval(i, gt_tx[r], &ok);
                    if(ok && !isnan(v) && fabs(v) < 1e50) { if(v < lo) lo = v; if(v > hi) hi = v; }
                }
                continue;
            }
            for(int x = GX0; x <= GX1; x++) {
                bool ok;
                double v = gt_fval(i, gt_col_x(x), &ok);
                if(ok && !isnan(v) && fabs(v) < 1e50) { if(v < lo) lo = v; if(v > hi) hi = v; }
            }
        }
        if(lo > hi) return;
        zoomed = true;
        push_window();
        if(lo == hi) { lo -= 1; hi += 1; }
        gt_ymin = lo; gt_ymax = hi;
        gt_xscl = auto_scale(gt_xmin, gt_xmax);
        gt_yscl = auto_scale(gt_ymin, gt_ymax);
        return;
    }
    zoomed = true;
    push_window();
    if(z == 6) {
        /* the dots rounded to 2 digits; the left and bottom edges stay, written
           to as many decimals (measured: gives -138.19 and 0.73 from Square) */
        double *lo[2] = { &gt_xmin, &gt_ymin }, *hi[2] = { &gt_xmax, &gt_ymax };
        int n[2] = { GX1 - GX0, GY1 - GY0 };
        for(int a = 0; a < 2; a++) {
            double d = (*hi[a] - *lo[a]) / n[a];
            double unit = pow(10, floor(log10(d) + 1e-9) - 1);
            d = round_to(d, unit);
            *lo[a] = round_to(*lo[a], unit);
            *hi[a] = *lo[a] + n[a] * d;
        }
        open_scales();
        return;
    }
    switch(z) {
    case 2: hx /= gt_zfx; hy /= gt_zfy; break;
    case 3: hx *= gt_zfx; hy *= gt_zfy; break;
    case 4:       /* equal dots: the narrower axis is widened */
        if(gt_split_live) { hx = hy * (GX1 - GX0) / (GY1 - GY0); break; }     /* V1APPS3 (measured): the half window's x follows y */
        if(hx / (GX1 - GX0) > hy / (GY1 - GY0)) hy = hx * (GY1 - GY0) / (GX1 - GX0);
        else hx = hy * (GX1 - GX0) / (GY1 - GY0);
        break;
    /* V1APPS3 (measured): a third of a unit a dot (-63 to 63 by -31 to 31; the half window -31 to 31) */
    case 5: hx = (GX1 - GX0) / 6.0; hy = (GY1 - GY0) / 6.0; cx = round(cx); cy = round(cy);
        gt_xscl = gt_yscl = 10; break;
    default: nzoom_hist--; return;
    }
    gt_xmin = cx - hx; gt_xmax = cx + hx; gt_ymin = cy - hy; gt_ymax = cy + hy;
    if(z == 4) open_scales();
}


/* The Graph tab's own keys (measured): the cursor keys move the window 36
   dots, + and - zoom about its middle by the In/Out factors; PAGE DOWN hides
   the tab bar, PAGE UP brings it back, and so does leaving the tab: any
   other key hides it too. */
void gt_graph_key(int k)
{
    if(k == K_PGUP) { gt_graph_full = false; return; }
    gt_graph_full = true;
    /* EZ2: a held arrow repeats as the OS's (500 ms, then every 50 ms) and each repeat's frame
       is the quick one (gt_pan_quick, y_curve's kept values). CG100+ (+ on): the longer it
       is held, the further each step goes: 36 dots (Casio's) for the first second, 72 in
       the next, then 144: across the screen in about half a second, then twice and four
       times that, so any part of a graph is a couple of seconds away. A tap is still
       Casio's 36. (Steps stay whole multiples of 36: the sample columns line up.) V110DAILY: 108 between
       72 and 144 (past 1.5 s), and the repeats themselves speed up evenly after 1.5 s (lib/cg.h's
       key_repeat_gap), so the pan gathers speed without a jump. */
    int held = key_held_ms(), step = 36;
    bool arrow = k == K_RIGHT || k == K_LEFT || k == K_UP || k == K_DOWN;
    if(arrow && os_extras)
        step = held >= GT_PAN_FAST_MS ? 144 : held > GT_PAN_MID2_MS ? 108 : held >= GT_PAN_MID_MS ? 72 : 36;
    gt_pan_quick = arrow && held > 0;
    int dx = k == K_RIGHT ? step : k == K_LEFT ? -step : 0, dy = k == K_UP ? step : k == K_DOWN ? -step : 0;
    /* (V1APPS3, measured: the half window moves as far as the whole one would, 36 of its 378 dots) */
    double ux = (gt_xmax - gt_xmin) / (gt_split_live ? GW : GX1 - GX0), uy = (gt_ymax - gt_ymin) / (GY1 - GY0);
    gt_xmin += dx * ux; gt_xmax += dx * ux;
    gt_ymin += dy * uy; gt_ymax += dy * uy;
    if(dx || dy || k == K_PLUS || k == K_MINUS) window_changed();
    if(k == K_PLUS || k == K_MINUS) {
        if(!zoomed) { double w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
                      memcpy(orig, w, sizeof w); zoomed = true; }
        push_window();
        double cx = (gt_xmin + gt_xmax) / 2, cy = (gt_ymin + gt_ymax) / 2;
        double hx = (gt_xmax - gt_xmin) / 2, hy = (gt_ymax - gt_ymin) / 2;
        hx = k == K_PLUS ? hx / gt_zfx : hx * gt_zfx;
        hy = k == K_PLUS ? hy / gt_zfy : hy * gt_zfy;
        gt_xmin = cx - hx; gt_xmax = cx + hx; gt_ymin = cy - hy; gt_ymax = cy + hy;
    }
}

bool gt_zoom_menu(void (*under)(void))
{
    static popitem_t const zl[10] = { { "Zoom Auto", NULL, 0 }, { "Zoom Box", NULL, 0 },
        { "Zoom In", NULL, 0 }, { "Zoom Out", NULL, 0 }, { "Zoom Square", NULL, 0 },
        { "Zoom Integer", NULL, 0 }, { "Zoom Round", NULL, 0 }, { "Zoom Original", NULL, 0 },
        { "Zoom In/Out Factors", NULL, 0 }, { "Zoom Previous", NULL, 0 } };
    int z = popup_list("Tools > Zoom", zl, 10, 0, under);
    if(z < 0) return false;
    gt_hold_graph();
    gt_zoom(z);
    return true;
}

void gt_behind_modify(void)     /* (measured: no peek mark here) */
{
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
}

/* Tools > Pan (measured: "Select grab location", the arrow starting at the
   middle, moving 3 px a press). OK takes hold: the arrows then drag the graph
   with the pointer, and OK lets go (the second prompt is not measured) */
void gt_pan(void)
{
    static uint16_t const arrow[24] = { 0x8000,0xc000,0xe000,0xf000,0xf800,0xfc00,0xfe00,0xff00,0xff80,
        0xffc0,0xffe0,0xfff0,0xfff8,0xfff0,0xffc0,0xff00,0xff80,0xf380,0xc1c0,0x01c0,0x00e0,0x00e0,0x0070,0x0060 };
    static uint32_t const hand[24] = { 0x001fe0, 0x01fff0, 0x03f330, 0x03333e, 0x03333f, 0x033333, 0x033333, 0x033333, 0x033333, 0x7b3333, 0xff3333, 0xcf0003, 0xc70003, 0xe30003, 0x710003, 0x380003, 0x180003, 0x1c0003, 0x0c0003, 0x060003, 0x070006, 0x038006, 0x01c00c, 0x00c00c };
    int col = (GX0 + GX1) / 2, row = (GY0 + GY1) / 2;
    bool grabbed = false;
    double was[6];                          /* V110KEYS (measured): BACK while it is held puts the graph back */
    /* while it is held the picture itself is dragged (measured), from a copy
       of the rows below the status bar */
    int const PICT_ROWS = FR_H - 24;
    uint16_t *pict = NULL;
    int at_col = 0, at_row = 0;
    key_wait_release();
    while(1) {
        gt_no_tabs = true;
        if(grabbed && pict) {
            os_clear();
            int ox = col - at_col, oy = row - at_row;
            /* only what was in the plot moves, and only inside it */
            int xa = ox < 0 ? PX0 - ox : PX0, xb = ox > 0 ? PX1 - ox : PX1;    /* (speed: a row at a time) */
            for(int y = 3; y < PICT_ROWS && xa <= xb; y++) {
                if(y + oy < 3 || y + oy >= PICT_ROWS) continue;
                memcpy(gint_vram + DWIDTH * (FR_Y + 24 + y + oy) + FR_X + xa + ox, pict + y * FR_W + xa,
                       sizeof *pict * (xb - xa + 1));
            }
        }
        else draw_graph();
        gt_no_tabs = false;
        gt_status_prompt(grabbed ? "Use cursor keys to drag" : "Select grab location");
        gt_readout(at_right(379) - os_text_width(OSF_MENU, "PAN"), at_bottom(174), OS_BLACK, "PAN");
        if(grabbed)
            for(int r = 0; r < 24; r++) {
                int a = 0, z = 23;      /* opaque inside its outline */
                while(a < 23 && !((hand[r] >> (23 - a)) & 1)) a++;
                while(z > a && !((hand[r] >> (23 - z)) & 1)) z--;
                for(int b = a; b <= z && hand[r]; b++)
                    plot(col - 12 + b, row - 12 + r, (hand[r] >> (23 - b)) & 1 ? 0xf81f : OS_WHITE);
            }
        else
            for(int r = 0; r < 24; r++)
                for(int b = 0; b < 16; b++)
                    if((arrow[r] >> (15 - b)) & 1) plot(col + b, row + r, 0xf81f);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) { if(grabbed) set_window(was); break; }
        if(k == K_OK || k == K_EXE) {
            grabbed = !grabbed;
            if(grabbed) {
                memcpy(was, (double const[6]){ gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl }, sizeof was);
                if(!pict) pict = malloc(sizeof *pict * FR_W * PICT_ROWS);
                gt_no_tabs = true;
                draw_graph();
                gt_no_tabs = false;
                for(int y = 0; pict && y < PICT_ROWS; y++)
                    memcpy(pict + y * FR_W, gint_vram + DWIDTH * (FR_Y + 24 + y) + FR_X, sizeof *pict * FR_W);
                at_col = col;
                at_row = row;
            }
            continue;
        }
        int dx = k == K_RIGHT ? 3 : k == K_LEFT ? -3 : 0;
        int dy = k == K_DOWN ? 3 : k == K_UP ? -3 : 0;
        col += dx; row += dy;
        clamp(&col, TX0, TX1);
        clamp(&row, PY0, PY1);
        if(grabbed) {
            double ux = (gt_xmax - gt_xmin) / (GX1 - GX0), uy = (gt_ymax - gt_ymin) / (GY1 - GY0);
            gt_xmin -= dx * ux; gt_xmax -= dx * ux;
            gt_ymin += dy * uy; gt_ymax += dy * uy;
            if(dx || dy) window_changed();
        }
    }
    free(pict);
}


//--- G-Solve --------------------------------------------------------------------

/* Measured (Root): selecting a graph shows "[↑]/[↓]: Select graph" with the
   graph in yellow and the function label; OK finds the first result from
   the left; the result name (ROOT, MAX...) is right-aligned to x 378 at
   y 174 (menu font); the readout as in Trace; coordinates appear on OK. */
static int picked;              /* the graph last picked, for dialogs over it */
static bool nf_picked;          /* V1GRAPH: Not Found goes over the "Select graph" screen */
static void not_found(void);
static void behind_pick(void)
{
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    os_status(&img_gt_status_select);
}

static void integral_text(int x, int y, char const *t);
static int integral_width(char const *t);

static bool gs_eq;              /* V110IMPLICIT: Graph Solve takes Equation rows too (not its integrals) */
static bool pickable(int i) { return gt_yfn(i) || (gs_eq && eq_row(i)); }
static bool pick_hilite = true;
static int pick_what_y = 174;
static int pick_graph(int start, char const *what, char const *prompt, int other)
{
    int fi = start;
    while(1) {
        gt_hilite = pick_hilite ? fi : -1;
        gt_hilite2 = other;
        gt_no_tabs = true;
        draw_graph();
        gt_no_tabs = false;
        gt_hilite = gt_hilite2 = -1;
        os_status(&img_gt_status_select);
        if(prompt) {
            gt_status_prompt(prompt);
        }
        gt_fn_label(fi);
        if(what[0] == '\xe6') integral_text(at_right(379) - integral_width(what), at_bottom(174), what);
        else os_text(FR_X + at_right(379) - os_text_width(OSF_MENU, what), FR_Y + at_bottom(pick_what_y), OSF_MENU, OS_BLACK, what);
        dupdate();
        int k = key_wait();
        if(k == K_OK || k == K_EXE) { picked = fi; return fi; }
        if(k == K_BACK || k == K_AC || k == K_HOME) return -1;
        if(k == K_DOWN || k == K_UP) {
            int d = k == K_DOWN ? 1 : gt_nfn - 1;
            for(int s = 0; s < gt_nfn; s++) {
                fi = (fi + d) % gt_nfn;
                if(pickable(fi)) break;
            }
        }
    }
}

int gt_pick_plain(int fi, char const *what, int y)
{
    pick_hilite = false;
    pick_what_y = y;
    fi = pick_graph(fi, what, NULL, -1);
    pick_what_y = 174;
    pick_hilite = true;
    return fi;
}

static int next_graph(int fi)
{
    for(int s = 0; s < gt_nfn; s++) {
        fi = (fi + 1) % gt_nfn;
        if(pickable(fi)) break;
    }
    return fi;
}

/* The second graph of two: OK on the first one again starts over */
static int pick_second(int first, char const *what)
{
    int fb;
    do fb = pick_graph(next_graph(first), what, "Select second graph", first);
    while(fb == first && next_graph(first) != first);
    return fb == first ? -1 : fb;
}

/* g(x) for the solver: f_a(x) - f_b(x) (b < 0: just f_a), or f_a'(x) */
/* V110IMPLICIT: Graph Solve on an Equation row a: lhs - rhs along the line y = gs_c (gs_line 1), x = gs_c
   (2: x is the y here) or along graph b (3), whose zeros find_zeros finds as for a y= graph */
static int gs_line;
static double gs_c;
static double gs_y;             /* x-Cal: the y looked for */
static double gfun(int a, int b, int deriv, double x, bool *ok)
{
    bool o1 = true, o2 = true;
    double v;
    if(gs_line) {
        double y = gs_line == 1 ? gs_c : gs_line == 2 ? x : gt_fval(b, x, &o1);
        *ok = o1 && eq_pt(gs_line == 2 ? gs_c : x, y, &v);
        return v;
    }
    if(deriv) {
        double h = (gt_xmax - gt_xmin) * 1e-6;
        v = (gt_fval(a, x + h, &o1) - gt_fval(a, x - h, &o2)) / (2 * h);
    }
    else {
        v = gt_fval(a, x, &o1) - gs_y;
        if(b >= 0) v -= gt_fval(b, x, &o2);
    }
    *ok = o1 && o2 && !isnan(v);
    return v;
}

/* Zeros of g over the window, left to right: sign changes between pixel
   columns refined by bisection; a sample that is exactly zero is a zero; a
   touching zero (x² at 0: no sign change) is found where |g| has a local
   minimum that refines (golden section) to practically 0. */
static int find_zeros(int a, int b, int deriv, double *out, int max)
{
    int n = 0, cols = GX1 - GX0;
    double step = (gt_xmax - gt_xmin) / cols, scale = 0;
    static double gx_[GW + 1];
    static bool ok_[GW + 1];
    for(int i = 0; i <= cols; i++) {
        gx_[i] = gfun(a, b, deriv, gt_col_x(GX0 + i), &ok_[i]);
        if(ok_[i] && fabs(gx_[i]) > scale && fabs(gx_[i]) < 1e30) scale = fabs(gx_[i]);
    }
    double tiny = 1e-9 * (scale > 1 ? scale : 1);
    for(int i = 0; i <= cols && n < max; i++) {
        double x = gt_col_x(GX0 + i);
        if(!ok_[i]) continue;
        if(gx_[i] == 0) { out[n++] = x; continue; }
        if(i > 0 && ok_[i - 1] && gx_[i - 1] != 0 && (gx_[i - 1] < 0) != (gx_[i] < 0)) {
            double lo = x - step, hi = x, glo = gx_[i - 1];
            for(int it = 0; it < 80; it++) {
                double m = (lo + hi) / 2;
                bool om;
                double gm = gfun(a, b, deriv, m, &om);
                if(!om) break;
                if(gm == 0) { lo = hi = m; break; }
                if((gm < 0) == (glo < 0)) { lo = m; glo = gm; } else hi = m;
            }
            double r = (lo + hi) / 2;
            /* a jump through infinity (tan, 1/x) is not a zero */
            bool o2;
            if(fabs(gfun(a, b, deriv, r, &o2)) < 1e-6 * (scale > 1 ? scale : 1) || deriv) {
                if(fabs(r) < 1e-10) r = 0;
                out[n++] = r;
            }
            continue;
        }
        if(i > 0 && i < cols && ok_[i - 1] && ok_[i + 1] && fabs(gx_[i]) <= fabs(gx_[i - 1])
           && fabs(gx_[i]) < fabs(gx_[i + 1]) && (gx_[i - 1] < 0) == (gx_[i] < 0)
           && (gx_[i + 1] < 0) == (gx_[i] < 0)) {
            double lo = x - step, hi = x + step, gr = 0.6180339887498949;
            for(int it = 0; it < 80; it++) {
                double m1 = hi - gr * (hi - lo), m2 = lo + gr * (hi - lo);
                bool o1, o2;
                if(fabs(gfun(a, b, deriv, m1, &o1)) < fabs(gfun(a, b, deriv, m2, &o2))) hi = m2; else lo = m1;
            }
            double r = (lo + hi) / 2;
            bool o;
            if(fabs(gfun(a, b, deriv, r, &o)) < tiny) {
                if(fabs(r) < 1e-7 * (gt_xmax - gt_xmin)) r = 0;
                out[n++] = r;
            }
        }
    }
    return n;
}

/* V1GRAPH: turning points of graph a over the window, left to right. y is worked out once per column; where
   it rises then stops rising (or falls then stops falling) the turning point is between the columns either
   side, found by halving on the derivative's sign as before. Half the work of looking for the derivative's
   zeros column by column (each column cost two values), and a flat inflection (x^3 at 0) is not one (the OS:
   Not Found; that search gave a Minimum there) */
static int find_turns(int a, double *out, int max)
{
    int n = 0, cols = GX1 - GX0;
    static double v_[GW + 1];
    static bool ok_[GW + 1];
    for(int i = 0; i <= cols; i++) v_[i] = gt_fval(a, gt_col_x(GX0 + i), &ok_[i]), ok_[i] = ok_[i] && !isnan(v_[i]);
    for(int i = 1; i < cols && n < max; i++) {
        if(!(ok_[i - 1] && ok_[i] && ok_[i + 1])) continue;
        double d1 = v_[i] - v_[i - 1], d2 = v_[i + 1] - v_[i];
        if(!((d1 > 0 && d2 <= 0) || (d1 < 0 && d2 >= 0))) continue;
        double lo = gt_col_x(GX0 + i - 1), hi = gt_col_x(GX0 + i + 1);
        bool o1, o2;
        double glo = gfun(a, -1, 1, lo, &o1), ghi = gfun(a, -1, 1, hi, &o2);
        if(!o1 || !o2 || glo == 0 || ghi == 0 || (glo < 0) == (ghi < 0)) {
            /* no sign change at the ends (a corner, or the derivative has no value there): the middle column */
            out[n++] = gt_col_x(GX0 + i);
            continue;
        }
        for(int it = 0; it < 80; it++) {
            double m = (lo + hi) / 2;
            if(m == lo || m == hi) break;
            bool om;
            double gm = gfun(a, -1, 1, m, &om);
            if(!om) break;
            if(gm == 0) { lo = hi = m; break; }
            if((gm < 0) == (glo < 0)) { lo = m; glo = gm; } else hi = m;
        }
        double r = (lo + hi) / 2;
        if(fabs(r) < 1e-10) r = 0;
        out[n++] = r;
    }
    return n;
}

/* CG100+: the exact coordinates of the result shown (gt_exact_point), "" where there are none */
static char gs_xs[24], gs_ys[24];

/* CG100+: a result's name at the right (row name_y), its exact values (blue) on row ey; the name moves up
   to row name_y2 where they reach it (Graph Solve; V110TRACE: Trace on a key point, Key Points) */
static void exact_row(char const *what, char const *exs, char const *eys, int ey, int name_y, int name_y2)
{
    char t[64];
    int w = os_text_width(OSF_MENU, what);
    if(exs[0] || eys[0]) {
        /* CG100+: the exact values on a row of their own, the OS's decimals under them */
        int ex = 0;
        if(exs[0]) {
            snprintf(t, sizeof t, "X=%s", exs);
            gt_readout(0, ey, 0x001f, t);
            ex = os_text_width(OSF_MENU, t);
        }
        if(eys[0]) {
            snprintf(t, sizeof t, "Y=%s", eys);
            int yx = at_mid_x(192) > ex + 8 ? at_mid_x(192) : ex + 8;
            gt_readout(yx, ey, 0x001f, t);
            ex = yx + os_text_width(OSF_MENU, t);
        }
        if(ex + 6 > at_right(379) - w) name_y = name_y2;       /* the name moves up out of their way */
    }
    if(what[0]) gt_readout(at_right(379) - w, name_y, OS_BLACK, what);
}
static bool gs_no_update;       /* EZ2: drawn under a popup: no frame of its own */

static void show_result(int fi, double x, double y, char const *what)
{
    gt_no_tabs = true;
    gt_guide_on = true;
    gt_guide_x = x;
    gt_guide_y = y;
    draw_graph();
    gt_guide_on = false;
    gt_no_tabs = false;
    os_status(&img_gt_status_trace);
    gt_fn_label(fi);
    if(gt_label2 >= 0) fn_label_at(gt_label2, 43);
    int col = gt_sx(x), cy = gt_sy(y);
    draw_pointer(col, cy);
    char xs[24], ys[24], t[64];
    exact_row(what, gs_xs, gs_ys, at_bottom(180), at_bottom(174), at_bottom(156));
    gt_num_text(x, xs, sizeof xs);
    gt_num_text(y, ys, sizeof ys);
    snprintf(t, sizeof t, "X=%s", xs);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    snprintf(t, sizeof t, "Y=%s", ys);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    if(!gs_no_update) dupdate();
}

/* PERF2: the result with its decimals only, while its exact values are worked out */
static int ss_fi;
static double ss_x, ss_y;
static char const *ss_what;
static void show_decimals(void) { show_result(ss_fi, ss_x, ss_y, ss_what); }
static void behind_result(void) { gs_no_update = true; show_decimals(); gs_no_update = false; }

/* Ask for a number in the entry dialog; false if cancelled or not a number */
static bool ask_number(char const *label, double *v, int first, void (*under)(void), bool inside)
{
    expr_t *e = m2_new(NULL, 0, false);
    bool ok;
    while((ok = popup_input(label, e, under, first))) {
        if(m2_empty(e)) { first = -1; continue; }       /* V110AUDITGRAPH (measured): EXE on nothing does nothing */
        char ascii[128];
        m2_to_ascii(e, ascii, sizeof ascii);
        int lt = lt_ask ? lt_value(ascii, v) : ev_value(ascii, v) ? LT_OK : LT_BAD;     /* (an extra's: letters.h) */
        char const *no = lt == LT_LETTER ? LT_WHY : lt != LT_OK ? ev_message(ev_value_err) : inside && (*v < gt_xmin || *v > gt_xmax) ? "Out of Domain" : NULL;
        if(!no) break;
        popup_message(no, NULL, under);
        first = -2;                         /* (measured) back to what was typed, the cursor before it */
    }
    m2_free(e);
    return ok;
}
bool gt_ask_number(char const *label, double *v, int first, void (*under)(void)) { return ask_number(label, v, first, under, false); }

/* V110AUDITGRAPH: the same for an x: outside the window the OS says Out of Domain (measured: Trace, y-Cal, ∫dx's
   bounds, Tangent and Normal). CG100+'s extras take any x: the value there is right */
bool gt_ask_x(char const *label, double *v, int first, void (*under)(void))
{
    return ask_number(label, v, first, under, !os_extras);
}

/* ∫dx is written with the maths italic x (measured) */
#define INTDX "\xe6\xbb" "d\x90"
static int integral_width(char const *t) { return os_text_width(OSF_MENU, t); }
static void integral_text(int x, int y, char const *t) { gt_readout(x, y, OS_BLACK, t); }

static double simpson(int fi, double lo, double hi, bool *ok)
{
    int N = 600;
    double h = (hi - lo) / N, sum = 0;
    *ok = true;
    for(int i = 0; i <= N; i++) {
        bool o;
        double v = gt_fval(fi, lo + i * h, &o);
        if(!o) { *ok = false; return 0; }
        sum += v * (i == 0 || i == N ? 1 : (i & 1) ? 4 : 2);
    }
    return sum * h / 3;
}

/* UX7: with + on, ∫dx and dy/dx of a graph with trig of x work x in radians whatever the angle setting
   (A-level calculus); the graph itself follows the setting, as on the OS. Switches ev_angle and returns the
   setting to put back. */
static int calc_rad_fn(int fi)
{
    char t[300];
    m2_to_ascii(gt_fn[fi].e, t, sizeof t);
    return ev_calc_rad_begin(t, NULL, 26);
}
/* simpson() under that rule; *rad: the rule changed the value */
static double calc_area(int fi, double lo, double hi, bool *ok, bool *rad)
{
    int was = calc_rad_fn(fi);
    double a = simpson(fi, lo, hi, ok);
    if(was != ev_angle) {
        ev_angle = was;
        bool o2;
        double a2 = simpson(fi, lo, hi, &o2);
        if(*ok && (!o2 || fabs(a - a2) > 1e-9 * (fabs(a) > 1 ? fabs(a) : 1))) *rad = true;
    }
    return a;
}
static void calc_rad_text(int x, int y) { gt_readout(x, y, 0x001f, EV_CALC_NOTE + 10); }   /* "x in radians" */

/* ten characters, cut (Casio: -32/3 shows -10.666666; V110KEYS, measured: 3.77123616 beside -3.7712361, -0.885618 for -0.88561808) */
static void area_text(double r, bool ok, char *a, int size)
{
    if(!ok) { snprintf(a, size, "?"); return; }
    if(fabs(r) < 1e-12) r = 0;
    double sc = pow(10, 9 - (r < 0) - (fabs(r) < 10 ? 1 : 1 + (int)floor(log10(fabs(r)) + 1e-12)));
    r = trunc(r * sc + (r < 0 ? -1e-4 : 1e-4)) / sc;
    /* V1GRAPH: Norm1 writes under 0.01 and from 10^10 with the small E and two exponent digits
       (measured: y=x^2 from 0 to 0.3 gives "9E-03") */
    if(r != 0 && (fabs(r) < 0.01 || fabs(r) >= 1e10)) {
        int e = (int)floor(log10(fabs(r)) + 1e-12);
        char m[24];
        ev_num_text(r / pow(10, e), 8, (char)0x87, m, sizeof m);
        snprintf(a, size, "%s\x0f%c%02d", m, e < 0 ? (char)0x87 : '+', e < 0 ? -e : e);
        return;
    }
    ev_num_text(r, 9, (char)0x87, a, size);
}

/* The bound-picking screen: bound 0 is a, 1 is b (the line stays at a) */
static struct { int fi, stage, col; double a, x; bool typing; } ig;

static void integral_screen(void)
{
    bool ok;
    double y = gt_fval(ig.fi, ig.x, &ok);
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    gt_status_prompt(ig.stage ? "Select upper bound" : "Select lower bound");
    gt_fn_label(ig.fi);
    if(ig.stage) {
        int la = gt_sx(ig.a);
        for(int r = PY0; r <= PY1; r++) for(int d = -1; d <= 1; d++) plot(la + d, r, 0x07e0);
    }
    char t[48], v[24];
    if(ig.stage) {
        /* (measured: a is the smaller, whichever was picked first, and ∫dx goes from a to b) */
        double lo = ig.a < ig.x ? ig.a : ig.x, hi = ig.a < ig.x ? ig.x : ig.a;
        gt_num_text(lo, v, sizeof v); snprintf(t, sizeof t, "a=%s", v);
        gt_readout(0, at_bottom(174), OS_BLACK, t);
        gt_num_text(hi, v, sizeof v); snprintf(t, sizeof t, "b=%s", v);
        gt_readout(at_mid_x(192), at_bottom(174), OS_BLACK, t);
        bool oi = true, rad = false;
        /* V1GRAPH: not worked out under the entry box (it hides it; typing the upper bound was 6 ms over the OS) */
        if(ig.typing) v[0] = 0; else area_text(calc_area(ig.fi, lo, hi, &oi, &rad), oi, v, sizeof v);       /* UX7 */
        snprintf(t, sizeof t, INTDX "=%s", v);
        integral_text(0, at_bottom(198), t);
    }
    else {
        gt_num_text(ig.x, v, sizeof v); snprintf(t, sizeof t, "X=%s", v);
        gt_readout(0, at_bottom(198), OS_BLACK, t);
    }
    if(ok) gt_num_text(y, v, sizeof v);
    snprintf(t, sizeof t, "Y=%s", ok ? v : "ERROR");      /* V110AUDITGRAPH (measured: ln x at 0) */
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    integral_text(at_right(379) - integral_width(INTDX), at_bottom(174), INTDX);
    /* V1GRAPH: the solid line at the lower bound goes under the readouts, the dashed one at the
       pointer over them, in both stages, and the pointer's middle is left open (measured: y=x^2,
       lower bound at x=0 and 0.3, upper at 0 and 0.3) */
    for(int r = PY0; r <= PY1; r++)
            if((r - (GY0 - 1) + 9) % 9 < 6) for(int d = -1; d <= 1; d++) plot(gt_sx(ig.x) + d, r, 0x07e0);
    if(ok) { draw_pointer(gt_sx(ig.x), gt_sy(y)); gt_plot(gt_sx(ig.x), gt_sy(y), 0xffff); }
}

/* PFIX3: with + on, where graph fi crosses the x-axis between lo and hi (x in radians under the UX7 rule):
   the crossings x[], each part's integral part[] (n crossings, n + 1 parts); 0 when it does not cross */
#define AREA_MAX 6
static int area_parts(int fi, double lo, double hi, double *x, double *part)
{
    if(!os_extras || !(lo < hi)) return 0;
    int was = calc_rad_fn(fi), n = 0;
    bool o;
    double px = lo, pv = gt_fval(fi, lo, &o);
    if(!o) pv = NAN;
    for(int k = 1; k <= 600 && n < AREA_MAX; k++) {
        double t = lo + (hi - lo) * k / 600, v = gt_fval(fi, t, &o);
        if(!o) v = NAN;
        if(v == 0 && k < 600) continue;         /* exactly on the axis: the last value off it is kept (px, pv) */
        if(isfinite(pv) && isfinite(v) && ((pv < 0 && v > 0) || (pv > 0 && v < 0))) {
            double l = px, h = t, lv = pv;
            for(int it = 0; it < 60; it++) {
                double m = (l + h) / 2, mv = gt_fval(fi, m, &o);
                if(!o || mv == 0) { l = h = m; break; }
                if((lv < 0) == (mv < 0)) { l = m; lv = mv; } else h = m;
            }
            double r = (l + h) / 2;
            if(fabs(r) < 1e-12 * (hi - lo)) r = 0;
            if(r > lo + 1e-9 * (hi - lo) && r < hi - 1e-9 * (hi - lo)) x[n++] = r;
        }
        if(!(pv == 0 && v == 0)) { px = t; pv = v; }
    }
    for(int j = 0; j <= n && n; j++) {
        bool ok = true;
        part[j] = simpson(fi, j ? x[j - 1] : lo, j < n ? x[j] : hi, &ok);
        if(!ok) n = 0;
    }
    ev_angle = was;
    return n;
}

/* The result: the area shaded, LOWER=, UPPER= and ∫dx=. With a second graph
   (Intersection) the area between the two */
/* V110AUDITGRAPH (measured): a bound picked among the roots and crossings shows six characters, cut (-1.224, 1.2247) */
static void bound_text(double v, bool cut, char *a, int size)
{
    ev_num_text(v, 10, (char)0x87, a, size);
    if(!cut || strchr(a, 0x0F) || !strchr(a, '.') || strchr(a, '.') - a > 5) return;
    if(strlen(a) > 6) a[6] = 0;
    if(a[strlen(a) - 1] == '.') a[strlen(a) - 1] = 0;
}
/* ... and the area is shown beside ∫dx with this sign for it */
static void area_sign(int x, int y)
{
    for(int r = 1; r <= 14; r++) {
        int l = 8 - (r - 1) / 2;
        for(int c = l; c <= 19; c++)
            plot(x + c, y + r, r == 1 || r == 14 || c == l || c == 19 ? OS_BLACK
                : r > 2 && r < 13 && c >= l + 2 && c <= 17 && !((x + c + y + r) & 1) ? 0x07e0 : OS_WHITE);
    }
}

static void integral_of(int fi, int fb, double lo, double hi, double size)
{
    bool ok, ok2 = true, rad = false;
    double area = calc_area(fi, lo, hi, &ok, &rad);                 /* UX7 */
    if(fb >= 0) area -= calc_area(fb, lo, hi, &ok2, &rad);
    ok = ok && ok2;
    double cx_[AREA_MAX], part[AREA_MAX + 1];
    int ncross = fb < 0 && ok ? area_parts(fi, lo < hi ? lo : hi, lo < hi ? hi : lo, cx_, part) : 0;    /* PFIX3 */
    key_wait_release();
    while(1) {
        gt_no_tabs = true;
        gt_shade_fn = fi;
        gt_shade_fn2 = fb;
        gt_shade_lo = lo < hi ? lo : hi;
        gt_shade_hi = lo < hi ? hi : lo;
        draw_graph();
        gt_no_tabs = false;
        os_status(&img_status_list);
        char t[48], a[24];
        bound_text(lo, !isnan(size), a, sizeof a); snprintf(t, sizeof t, "LOWER=%s", a);
        gt_readout(0, at_bottom(174), OS_BLACK, t);
        bound_text(hi, !isnan(size), a, sizeof a); snprintf(t, sizeof t, "UPPER=%s", a);
        gt_readout(at_mid_x(192), at_bottom(174), OS_BLACK, t);
        area_text(area, ok, a, sizeof a);
        snprintf(t, sizeof t, INTDX "=%s", a);
        integral_text(0, at_bottom(198), t);
        if(!isnan(size)) {
            area_sign(at_mid_x(192), at_bottom(198));
            area_text(size, ok, a, sizeof a);
            snprintf(t, sizeof t, "=%s", a);
            gt_readout(at_mid_x(192) + 24, at_bottom(198), OS_BLACK, t);
        }
        if(rad) calc_rad_text(at_right(379) - os_text_width(OSF_MENU, EV_CALC_NOTE + 10), at_bottom(198));   /* UX7 */
        if(ncross) {
            /* PFIX3: it crosses the x-axis: where, and the area = the parts' sizes added (the integral is not the area),
               at the top, each on white just as wide as its words */
            char v[24];
            int len = snprintf(t, sizeof t, "Crosses at x=");
            for(int j = 0; j < ncross; j++) {
                gt_num_text(cx_[j], v, sizeof v);
                int was = len;
                len += snprintf(t + len, sizeof t - len, "%s%s", j ? ", " : "", v);
                if(os_text_width(OSF_MENU, t) > 360 && j) { snprintf(t + was, sizeof t - was, ", ..."); break; }   /* what fits */
            }
            drect(FR_X, FR_Y + 24, FR_X + os_text_width(OSF_MENU, t) + 1, FR_Y + 45, OS_WHITE);
            gt_readout(0, 24, OS_BLACK, t);
            /* V110AUDITGRAPH: the total ran off the edge: then the parts to 6 digits, then the total alone */
            double tot = 0;
            for(int j = 0; j <= ncross; j++) tot += fabs(part[j]);
            for(int fit = ncross > 2 ? 2 : 0; fit < 3; fit++) {
                len = snprintf(t, sizeof t, "Area=");
                for(int j = 0; j <= ncross && fit < 2; j++) {
                    if(fit && fabs(part[j]) >= 0.01) ev_num_text(fabs(part[j]), 6, (char)0x87, v, sizeof v);
                    else area_text(fabs(part[j]), true, v, sizeof v);
                    len += snprintf(t + len, sizeof t - len, "%s%s", j ? "+" : "", v);
                }
                area_text(tot, true, v, sizeof v);
                snprintf(t + len, sizeof t - len, "%s%s", fit > 1 ? "" : "=", v);
                if(os_text_width(OSF_MENU, t) <= FR_W - 4) break;
            }
            drect(FR_X, FR_Y + 46, FR_X + os_text_width(OSF_MENU, t) + 1, FR_Y + 67, OS_WHITE);
            gt_readout(0, 46, OS_BLACK, t);
        }
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) return;      /* (V110AUDITGRAPH, measured: EXE stays; the shading does too, until the graph is drawn anew) */
    }
}

/* ∫dx (measured): bounds picked like Trace ("Select lower bound") or typed;
   the area between the graph and the x-axis shaded as a checkerboard in the
   graph's colour, under the axes; LOWER= at (0, 174), UPPER= at (192, 174),
   ∫dx= at (0, 198) with 8 digits */
static void integral(int fi)
{
    double b[2];
    ig.fi = fi;
    ig.col = (GX0 + GX1) / 2;
    for(int s = 0; s < 2; s++) {
        ig.stage = s;
        ig.x = s ? b[0] : gt_col_x(ig.col);
        if(s) { ig.a = b[0]; ig.col = gt_sx(b[0]); }
        while(1) {
            if(fabs(ig.x) < 1e-12 * (gt_xmax - gt_xmin)) ig.x = 0;
            ig.typing = false;
            integral_screen();
            dupdate();
            int k = key_wait();
            if(k == K_BACK || k == K_AC || k == K_HOME) return;
            if(k == K_RIGHT || k == K_LEFT) {
                ig.col += k == K_RIGHT ? 3 : -3;
                clamp(&ig.col, TX0, TX1);
                ig.x = gt_col_x(ig.col);
            }
            /* V1GRAPH: an upper bound equal to the lower is refused: the pointer goes there and
               "Select upper bound" stays (measured: y=x^2, lower 0 then 0 EXE, lower 2 then 2 EXE EXE) */
            if(k == K_EXE || k == K_OK) {
                bool ok;
                gt_fval(fi, ig.x, &ok);
                if(!ok || (s && ig.x == b[0])) continue;      /* V110AUDITGRAPH (measured): no bound where the graph has no value */
                b[s] = ig.x;
                break;
            }
            int typed = popup_value_key(k);     /* V110AUDITGRAPH (measured): every key that types */
            if(typed < 0) continue;
            if(typed) {
                double v;
                ig.typing = true;
                if(gt_ask_x(s ? "Upper Bound:" : "Lower Bound:", &v, k, integral_screen)) {
                    bool ok;
                    gt_fval(fi, v, &ok);
                    if(!ok || (s && v == b[0])) { ig.x = v; ig.col = gt_sx(v); continue; }
                    b[s] = v;
                    break;
                }
            }
        }
    }
    integral_of(fi, -1, b[0] < b[1] ? b[0] : b[1], b[0] < b[1] ? b[1] : b[0], NAN);
}

/* ∫dx Root, Intersection and Mixed (measured): the bounds are picked among
   the roots and/or intersections, LEFT/RIGHT stepping through them; a dashed
   green line follows the pointer for the lower bound, a solid one stays there
   while the upper is picked. Mixed's value after two good bounds has not been
   measured: it integrates the first graph. */
#define NBOUND 64
static struct { double x; uint8_t mask; } bnd[NBOUND];     /* mask: graph a 1, b 2 */
static int nbnd;
static struct { int kind, fa, fb, stage, at; double a; } iv;

static void add_bounds(int a, int b, uint8_t mask)
{
    double z[NBOUND];
    int n = find_zeros(a, b, 0, z, NBOUND);
    for(int i = 0; i < n; i++) {
        int j = 0;
        while(j < nbnd && bnd[j].x < z[i] - 1e-6) j++;
        if(j < nbnd && fabs(bnd[j].x - z[i]) <= 1e-6) { bnd[j].mask |= mask; continue; }
        if(nbnd == NBOUND) return;
        memmove(bnd + j + 1, bnd + j, (nbnd - j) * sizeof *bnd);
        bnd[j].x = z[i];
        bnd[j].mask = mask;
        nbnd++;
    }
}

static char const *const ivname[4] = { "", "\xe6\xbb" "d\x90 ROOT", "\xe6\xbb" "d\x90 ISECT",
                                       "\xe6\xbb" "d\x90 MIXED" };

static bool iv_quiet;              /* behind the error message: no pointer */
static void bound_screen(void)
{
    double x = bnd[iv.at].x;
    int mask = bnd[iv.at].mask, g = mask & 1 ? iv.fa : iv.fb;
    bool ok;
    double y = gt_fval(g, x, &ok);
    if(fabs(y) < 1e-10) y = 0;
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    gt_status_prompt(iv.stage ? "Select upper bound" : "Select lower bound");
    int ly = 24;
    if(mask & 1) { fn_label_at(iv.fa, ly); ly += 19; }
    if(mask & 2) fn_label_at(iv.fb, ly);
    char t[48], v[24];
    gt_num_text(x, v, sizeof v); snprintf(t, sizeof t, "X=%s", v);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    gt_num_text(y, v, sizeof v); snprintf(t, sizeof t, "Y=%s", v);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
    /* the bound's line goes over the readouts, under the pointer */
    for(int s = 0; s <= (iv.stage != 0); s++)       /* (V110AUDITGRAPH, measured: the lower bound's solid one, and the dashed one goes on) */
        for(int r = PY0, lx = gt_sx(s ? iv.a : x); r <= PY1; r++)
            if(s || (r - (GY0 - 1) + 9) % 9 < 6)
                for(int d = -1; d <= 1; d++) plot(lx + d, r, 0x07e0);
    if(!iv_quiet) {
        draw_pointer(gt_sx(x), gt_sy(y));
        plot(gt_sx(x), gt_sy(y), OS_WHITE);         /* (V110KEYS, measured: open in the middle) */
    }
    integral_text(at_right(379) - integral_width(ivname[iv.kind]), at_bottom(174), ivname[iv.kind]);
}

static void integral_between(int kind, int fa, int fb)
{
    iv.kind = kind; iv.fa = fa; iv.fb = fb;
    nbnd = 0;
    if(kind != 2) add_bounds(fa, -1, 1);
    if(kind == 3 && fb >= 0) add_bounds(fb, -1, 2);
    if(kind != 1 && fb >= 0) add_bounds(fa, fb, 3);
    if(!nbnd) { not_found(); return; }
    iv.at = 0;
    for(iv.stage = 0; iv.stage < 2; iv.stage++) {
        key_wait_release();
        while(1) {
            bound_screen();
            dupdate();
            int k = key_wait();
            if(k == K_BACK || k == K_AC || k == K_HOME) return;
            if(k == K_RIGHT && iv.at < nbnd - 1) iv.at++;
            if(k == K_LEFT && iv.at > 0) iv.at--;
            if(k == K_OK || k == K_EXE) {
                if(!iv.stage) { iv.a = bnd[iv.at].x; break; }
                if(bnd[iv.at].x > iv.a) break;
                iv_quiet = true;
                popup_message("Wrong argument size", "relationship.", bound_screen);
                iv_quiet = false;
                key_wait_release();
            }
        }
    }
    /* V110AUDITGRAPH (measured): Mixed too is between the two graphs. The area: each part between two bounds
       counts as positive */
    double size = 0;
    bool ok = true, ok2 = true, rad;
    for(int i = 0; i < iv.at; i++) {
        if(bnd[i].x < iv.a) continue;
        double p = calc_area(fa, bnd[i].x, bnd[i + 1].x, &ok, &rad);
        if(kind != 1 && fb >= 0) p -= calc_area(fb, bnd[i].x, bnd[i + 1].x, &ok2, &rad);
        size += fabs(p);
    }
    integral_of(fa, kind != 1 ? fb : -1, iv.a, bnd[iv.at].x, size);
}

/* GT4: Graph Solve with no y= graph but an r= one (measured on r=1+cos(theta)):
   x-Cal asks "r:" and gives each theta of the T range where r is that, y-Cal
   asks "theta:" and gives r; LEFT / RIGHT between results, OK the point's
   coordinates. Root, Max, Min, Intersection and y-Intercept do nothing. */
static int r_fi;
static double r_t, r_val;
static bool r_coords;
static char const *r_name;
static void r_result_screen(void)
{
    double x, y, a;
    bool ok = t_point(r_fi, r_t, &x, &y, &a);
    gt_no_tabs = true;
    gt_guide_on = ok; gt_guide_x = x; gt_guide_y = y;
    draw_graph();
    gt_guide_on = false;
    gt_no_tabs = false;
    os_status(&img_gt_status_trace);
    gt_fn_label(r_fi);
    char rs[24], ts[24], t[64];
    if(ok) {
        int cx = gt_sx(x), cy = gt_sy(y);
        draw_pointer(cx, cy);
        if(r_coords && gt_set.coord) {
            char p[16], q[16];
            trim_text(x, p, sizeof p);
            trim_text(y, q, sizeof q);
            snprintf(t, sizeof t, "(%s,%s)", p, q);
            graph_label(beside(cx, 9, os_text_width(OSF_SMALL, t)), cy + 2, t);
        }
    }
    gt_readout(at_right(379) - os_text_width(OSF_MENU, r_name), at_bottom(174), OS_BLACK, r_name);
    t_num(r_val, rs, sizeof rs);
    t_num(r_t, ts, sizeof ts);
    snprintf(t, sizeof t, "r=%s", rs);
    gt_readout(0, at_bottom(198), OS_BLACK, t);
    snprintf(t, sizeof t, "\xE6\x47=%s", ts);
    gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t);
}
static void gsolve_r(int kind, int fi)
{
    double ts[64];
    int n = 0;
    double v;
    r_fi = fi;
    if(kind == 6) {
        if(!gt_ask_number("r:", &v, -1, gt_draw_bare)) return;
        double step = tpitch / 4, tp = tmin, x, y, rp = 0;
        bool okp = tpitch > 0 && t_point(fi, tp, &x, &y, &rp);
        for(int i = 1; tpitch > 0 && n < 64 && tmin + i * step <= tmax + step / 2; i++) {
            double t = tmin + i * step, r;
            if(t > tmax) t = tmax;
            bool ok = t_point(fi, t, &x, &y, &r);
            if(ok && okp && (rp - v == 0 || (rp - v < 0) != (r - v < 0))) {
                double lo = tp, hi = t, glo = rp - v;
                for(int it = 0; it < 80; it++) {
                    double m = (lo + hi) / 2, rm;
                    t_point(fi, m, &x, &y, &rm);
                    if((rm - v < 0) == (glo < 0) && rm - v != 0) { lo = m; glo = rm - v; } else hi = m;
                }
                ts[n++] = (lo + hi) / 2;
            }
            tp = t; rp = r; okp = ok;
        }
    }
    else {
        if(!gt_ask_number("\xE6\x47:", &v, -1, gt_draw_bare)) return;
        ts[n++] = v;
    }
    if(!n) { nf_picked = false; not_found(); return; }
    int cur = 0;
    r_coords = false;
    r_name = kind == 6 ? "X-CAL" : "Y-CAL";
    while(1) {
        double x, y;
        r_t = ts[cur];
        if(fabs(r_t) < 1e-12) r_t = 0;
        if(!t_point(fi, r_t, &x, &y, &r_val)) r_val = 0;
        if(kind == 6) r_val = v;
        r_result_screen();
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME || k == K_EXE) break;
        if(k == K_OK) r_coords = true;
        if(k == K_RIGHT && cur < n - 1) cur++;
        if(k == K_LEFT && cur > 0) cur--;
    }
}

/* PFIX2: is c (a turning point found by the slope's sign) next to a vertical asymptote? |f| grows
   without limit within a pixel of it. *ax: the asymptote's x (where |1/f| is least), rounded */
static bool near_asymptote(int fi, double c, double h, double *ax);

/* V1GRAPH: the first vertical asymptote in the window, for + on's "No maximum in this window"
   (find_turns no longer finds a false turn beside one): a column with no value, or a change of sign,
   between two columns both further from the x-axis than the window is tall */
static bool window_asymptote(int fi, double *ax)
{
    double h = (gt_xmax - gt_xmin) / (GX1 - GX0), tall = gt_ymax - gt_ymin;
    bool okp = false, gap = false;
    double vp = 0;
    for(int i = 0; i <= GX1 - GX0; i++) {
        double x = gt_col_x(GX0 + i);
        bool ok;
        double v = gt_fval(fi, x, &ok);
        ok = ok && isfinite(v);
        if(!ok) { if(okp) gap = fabs(vp) > tall; okp = false; continue; }
        if(fabs(v) > tall && (gap || (okp && fabs(vp) > tall && (v < 0) != (vp < 0)))
           && near_asymptote(fi, gap ? x - h : x - h / 2, h, ax)) return true;
        okp = true; vp = v; gap = false;
    }
    return false;
}

static bool near_asymptote_raw(int fi, double c, double h, double *ax);
static bool near_asymptote(int fi, double c, double h, double *ax)
{
    if(!near_asymptote_raw(fi, c, h, ax)) return false;
    double x = *ax, tol = 1e-3 * h;
    for(int d = 0; d <= 6; d++) {       /* the roundest x that close: 1, not 0.999999 */
        double p = pow(10, d), r = round(x * p) / p;
        if(fabs(r - x) < tol) { x = r; break; }
    }
    if(fabs(x) < tol) x = 0;
    *ax = x;
    return true;
}
/* V110TRACE: near_asymptote's x as found (not rounded) */
/* golden section: the x in [lo, hi] where g is least, g = |1/f| (mode 0: a pole; no value counts as one), -f
   (mode 1: a maximum) or f (mode -1: a minimum; no value: never there) */
static double gs_least(int fi, double lo, double hi, int its, int mode)
{
    double gr = 0.6180339887498949;
    for(int it = 0; it < its; it++) {
        double m[2] = { hi - gr * (hi - lo), lo + gr * (hi - lo) }, a[2];
        for(int j = 0; j < 2; j++) {
            bool ok;
            double v = gt_fval(fi, m[j], &ok);
            ok = ok && isfinite(v);
            a[j] = mode ? (ok ? -mode * v : INFINITY) : (ok ? fabs(1 / v) : 0);
        }
        if(a[0] < a[1]) hi = m[1]; else lo = m[0];
    }
    return (lo + hi) / 2;
}
static bool near_asymptote_raw(int fi, double c, double h, double *ax)
{
    bool ok;
    double ref = gt_ymax - gt_ymin, big = 0;
    for(int s = -1; s <= 1; s += 2) {
        double v = gt_fval(fi, c + s * h, &ok);
        if(ok && isfinite(v) && fabs(v) > ref) ref = fabs(v);
    }
    for(int k = 0; k <= 30; k++) for(int s = -1; s <= 1; s += 2) {
        double v = gt_fval(fi, c + s * h * ldexp(1, -k), &ok);
        if(!ok || !isfinite(v)) big = INFINITY;
        else if(fabs(v) > big) big = fabs(v);
    }
    if(!(big > 1000 * ref)) return false;
    *ax = gs_least(fi, c - h, c + h, 80, 0);
    return true;
}


//--- V110TRACE (CG100+ extras): the key points of a y= graph in the window ---------------------
/* Roots, maxima, minima, the y-intercept, crossings with the other y= graphs that are on, and vertical
   asymptotes, left to right. They are found by Graph Solve's own searches (find_turns, find_zeros,
   near_asymptote), so Trace stops on the very points Graph Solve gives, and their exact values are
   Graph Solve's (gt_exact_one, checked against the decimals). Points at the same x are one point with
   every name. Trace (+ on) stops on each as it passes; Graph Solve > Key Points labels them all. */

static double kp_h(void) { return (gt_xmax - gt_xmin) / (GX1 - GX0); }
static double kp_tol(void) { return 1e-4 * kp_h(); }

static void kp_add(double x, int kind, int fb)
{
    double tol = kp_tol();
    for(int i = 0; i < nkp; i++)
        if(fabs(kp[i].x - x) <= tol) {
            kp[i].kinds |= kind;
            if(kind == KP_ISECT && kp[i].fb < 0) kp[i].fb = fb;
            return;
        }
    if(nkp >= KP_N) return;
    int at = nkp;
    while(at > 0 && kp[at - 1].x > x) { kp[at] = kp[at - 1]; at--; }
    kp[at] = (kp_t){ .x = x, .kinds = kind, .fb = kind == KP_ISECT ? fb : -1 };
    nkp++;
}

/* the asymptote at an edge of the domain where f runs off without limit (ln x at 0): f's size still
   grows by more than 1 over the last thousandth of the distance; e: the edge, side: +1 the values right */
static bool edge_asymptote(int fi, double e, int side, double h)
{
    double prev = 0, a30 = 0;
    for(int k = 0; k <= 40; k++) {
        bool ok;
        double v = gt_fval(fi, e + side * h * ldexp(1, -k), &ok);
        v = fabs(v);
        if(!ok || !isfinite(v) || v < prev) return false;
        prev = v;
        if(k == 30) a30 = v;
    }
    return prev - a30 > 1;
}

/* the edge between x0 (no value) and x0 + side h (a value), by halving: the last x with no value, or NAN
   when x0 + side h has none either */
static double kp_edge(int fi, double x0, int side, double h)
{
    bool ok;
    double v = gt_fval(fi, x0 + side * h, &ok);
    if(!ok || !isfinite(v)) return NAN;
    double bad = x0, good = x0 + side * h;
    for(int it = 0; it < 200; it++) {
        double m = (bad + good) / 2;
        if(m == bad || m == good) break;
        v = gt_fval(fi, m, &ok);
        if(ok && isfinite(v)) good = m; else bad = m;
    }
    return bad;
}

/* where |1/f| is least in lo..hi (values past 1e9 counted; no value counts as 0): the pole inside */
static double kp_pole(int fi, double lo, double hi)
{
    gt_eval_nocap = true;
    double p = gs_least(fi, lo, hi, 120, 0);
    gt_eval_nocap = false;
    return p;
}

/* An asymptote by x0 (values past 1e9 counted): where the values run off on both sides of a point with no
   value (1/x at 0) or with a huge one (tan x at pi/2, found by near_asymptote_raw), or on one side of the
   edge of a stretch with no values (ln x at 0). *ax: its x. False when the values do not run off */
static bool kp_asym_at(int fi, double x0, double h, double *ax)
{
    bool ok;
    gt_eval_nocap = true;
    double v = gt_fval(fi, x0, &ok);
    bool found = false;
    if(ok && isfinite(v)) { *ax = x0; found = true; }        /* (near_asymptote_raw checked it runs off) */
    else {
        double L = kp_edge(fi, x0, -1, h), R = kp_edge(fi, x0, 1, h);
        bool upL = !isnan(L) && edge_asymptote(fi, L, -1, h), upR = !isnan(R) && edge_asymptote(fi, R, 1, h);
        if(!isnan(L) && !isnan(R)) {
            /* a point (or a hair) with no value between values: both sides run off, or it is that narrow */
            if((upL && upR) || ((upL || upR) && R - L <= 1e-9 * h)) { *ax = (L + R) / 2; found = true; }
        }
        else if(upL) { *ax = L; found = true; }
        else if(upR) { *ax = R; found = true; }
    }
    gt_eval_nocap = false;
    return found;
}

/* the vertical asymptotes of graph fi in the window, left to right: where its values change sign through
   infinity, peak past the window's height (1/x^2), or stop at an edge they run off from (ln x) */
static int kp_asymptotes(int fi, double *out, int max)
{
    int cols = GX1 - GX0, n = 0;
    double h = kp_h(), tall = gt_ymax - gt_ymin;
    double *v_ = malloc((GW + 1) * (sizeof(double) + 1));
    if(!v_) return 0;
    bool *ok_ = (bool *)(v_ + GW + 1);
    for(int i = 0; i <= cols; i++) {
        v_[i] = gt_fval(fi, gt_col_x(GX0 + i), &ok_[i]);
        ok_[i] = ok_[i] && isfinite(v_[i]);
    }
    for(int i = 0; i < cols && n < max; i++) {
        double xi = gt_col_x(GX0 + i), ax = 0;
        bool found = false;
        double x0 = NAN, p = NAN;
        /* a change of sign through infinity between two columns, or a peak past the window: the pole by
           golden section, then checked to run off there (near_asymptote_raw) */
        if(ok_[i] && ok_[i + 1] && fabs(v_[i]) > tall && fabs(v_[i + 1]) > tall && (v_[i] < 0) != (v_[i + 1] < 0))
            p = kp_pole(fi, xi, xi + h);
        else if(i > 0 && ok_[i - 1] && ok_[i] && ok_[i + 1] && fabs(v_[i]) > tall
                && fabs(v_[i]) >= fabs(v_[i - 1]) && fabs(v_[i]) > fabs(v_[i + 1]))
            p = kp_pole(fi, xi - h, xi + h);
        else if(!ok_[i] && (ok_[i + 1] || (i > 0 && ok_[i - 1]))) x0 = xi;
        if(!isnan(p)) {
            gt_eval_nocap = true;
            if(near_asymptote_raw(fi, p, h, &ax)) x0 = ax;
            gt_eval_nocap = false;
        }
        if(!isnan(x0)) found = kp_asym_at(fi, x0, h, &ax);
        if(!found) continue;
        if(fabs(ax) < 1e-9 * h) ax = 0;
        if(ax < gt_xmin || ax > gt_xmax) continue;
        if(n && fabs(ax - out[n - 1]) <= h) continue;
        out[n++] = ax;
    }
    free(v_);
    return n;
}

/* graph fi's key points (the member gt_member of a family) */
static void kp_compute(int fi)
{
    bool memo_was = memo_on;
    memo_on = true;             /* (the formula's text made once, not for every value) */
    memo_e = NULL;
    nkp = 0;
    kp_fi = fi;
    kp_m = gt_member;
    if(!kp && !(kp = malloc(KP_N * sizeof *kp))) { memo_on = memo_was; return; }
    double h = kp_h(), c[64], as[16];
    int na = kp_asymptotes(fi, as, 16);
    int m = find_turns(fi, c, 64);
    for(int i = 0; i < m; i++) {
        bool ok, okl, okr, by = false;
        double x = c[i], ax;
        for(int k = 0; k < na; k++) by |= fabs(as[k] - x) <= 2 * h;
        double y0 = gt_fval(fi, x, &ok), yl = gt_fval(fi, x - h, &okl), yr = gt_fval(fi, x + h, &okr);
        if(by || !ok || !okl || !okr || near_asymptote(fi, x, h, &ax)) continue;
        bool isMax = y0 >= yl && y0 >= yr, isMin = y0 <= yl && y0 <= yr;
        if(isMax == isMin) continue;
        /* the slope rises to it and falls after it (a maximum), or the other way: not a jump (tan x) */
        bool od1, od2;
        double dl = gfun(fi, -1, 1, x - h / 2, &od1), dr = gfun(fi, -1, 1, x + h / 2, &od2);
        if(!od1 || !od2 || (isMax ? !(dl >= 0 && dr <= 0) : !(dl <= 0 && dr >= 0)) || (dl == 0 && dr == 0)) continue;
        /* a corner between two columns (|x-a|): the slope does not go through 0 there; the
           highest (lowest) point of the two columns either side, by golden section */
        double s = fabs(gfun(fi, -1, 1, x, &ok)), unit = (gt_ymax - gt_ymin) / (gt_xmax - gt_xmin);
        if(ok && s > 1e-3 * unit && s < 1e3 * unit) {
            x = gs_least(fi, x - h, x + h, 100, isMax ? 1 : -1);
            if(fabs(x) < 1e-10) x = 0;
        }
        kp_add(x, isMax ? KP_MAX : KP_MIN, -1);
    }
    m = find_zeros(fi, -1, 0, c, 64);
    for(int i = 0; i < m; i++) kp_add(c[i], KP_ROOT, -1);
    if(gt_members(fi) <= 1)
        for(int j = 0; j < gt_nfn; j++) {
            if(j == fi || !gt_yfn(j) || gt_members(j) > 1) continue;
            m = find_zeros(fi, j, 0, c, 64);
            for(int i = 0; i < m; i++) kp_add(c[i], KP_ISECT, j);
        }
    if(gt_xmin <= 0 && gt_xmax >= 0) {
        bool ok;
        double y = gt_fval(fi, 0, &ok);
        if(ok && isfinite(y)) kp_add(0, KP_YICEPT, -1);
    }
    for(int i = 0; i < na; i++) {
        /* (not where a point with a value already is) */
        bool clash = false;
        for(int k = 0; k < nkp; k++) clash |= fabs(kp[k].x - as[i]) <= kp_tol();
        if(!clash) kp_add(as[i], KP_ASYM, -1);
    }
    int n = 0;
    for(int i = 0; i < nkp; i++) {
        kp_t p = kp[i];
        bool ok = true;
        p.y = p.kinds & (KP_ROOT | KP_ASYM) ? 0 : gt_fval(fi, p.x, &ok);
        if(fabs(p.y) < 1e-10) p.y = 0;
        /* a maximum and a minimum at one x: neither */
        if((p.kinds & (KP_MAX | KP_MIN)) == (KP_MAX | KP_MIN)) p.kinds &= ~(KP_MAX | KP_MIN);
        if(ok && isfinite(p.y) && p.kinds) kp[n++] = p;      /* (no value after all, or no name left: not a point) */
    }
    nkp = n;
    memo_on = memo_was;
}

/* the point at x (within a hair), or -1 */
static int kp_on(double x)
{
    double tol = kp_tol();
    for(int i = 0; i < nkp; i++) if(fabs(kp[i].x - x) <= tol) return i;
    return -1;
}

/* Graph Solve's kind (gt_gsolve) for a point's first name */
static int kp_gkind(kp_t const *p)
{
    return p->kinds & KP_MAX ? 1 : p->kinds & KP_MIN ? 2 : p->kinds & KP_ROOT ? 0 : p->kinds & KP_ISECT ? 3 :
           p->kinds & KP_YICEPT ? 5 : -1;
}

/* its names as Graph Solve's ("MIN, Y-ICEPT") */
static void kp_names(kp_t const *p, char *out, int size)
{
    static char const *const nm[6] = { "MAX", "MIN", "ROOT", "INTSECT", "Y-ICEPT", "ASYMPTOTE" };
    out[0] = 0;          /* (size: room for all six) */
    (void)size;
    for(int b = 0; b < 6; b++)
        if(p->kinds & (1 << b)) {
            if(out[0]) strcat(out, ", ");
            strcat(out, nm[b]);
        }
}

/* a point's exact values, worked out once (gt_exact_one, in Graph Solve's CAS session) */
static void kp_exact(int i)
{
    kp_t *p = &kp[i];
    if(p->exact) return;
    p->xs[0] = p->ys[0] = 0;
    int kind = kp_gkind(p);         /* (an asymptote's x: decimals only, to keep the add-in under 2 MiB) */
    if(kind >= 0) gt_exact_one(kind, kp_fi, kind == 3 ? p->fb : -1, p->x, p->y, p->xs, p->ys, sizeof p->xs);
    p->exact = true;
}

/* Trace on a key point (+ on): its names and exact values over the readouts, as Graph Solve shows them;
   on an asymptote, its line */
static void kp_trace_rows(void)
{
    if(tr_kp < 0 || tr_kp >= nkp) return;
    kp_t const *p = &kp[tr_kp];
    char names[48];
    kp_names(p, names, sizeof names);
    int up = gt_derivative ? 24 : 0;     /* (over dy/dx's row) */
    exact_row(names, p->exact ? p->xs : "", p->exact ? p->ys : "", at_bottom(180 - up), at_bottom(174 - up), at_bottom(156 - up));
}

/* a broken line across the plot: dashes of 4 dots, gaps of 3 */
static void kp_dashes(int x0, int y0, bool down, uint16_t c)
{
    int lo = down ? PY0 : PX0, hi = down ? PY1 : PX1;
    for(int v = lo; v <= hi; v++)
        if((v - lo) % 7 < 4) plot(down ? x0 : v, down ? v : y0, c);
}

/* LEFT / RIGHT in Trace (+ on): three columns on, as the OS, but stopping on a key point passed on the
   way; from a key point on to the next column (tr.col is the column at or left of the point) */
static void kp_step(bool right)
{
    double tol = kp_tol();
    int target = right ? tr.col + 3 : (tr.x > gt_col_x(tr.col) + tol ? tr.col : tr.col - 3);
    clamp(&target, TX0, TX1);
    double xt = gt_col_x(target);
    if(right ? xt <= tr.x + tol : xt >= tr.x - tol) return;        /* at the end of the window */
    int best = -1;
    for(int i = 0; i < nkp; i++) {
        double x = kp[i].x;
        if(right ? (x > tr.x + tol && x < xt - tol) : (x < tr.x - tol && x > xt + tol))
            if(best < 0 || (right ? x < kp[best].x : x > kp[best].x)) best = i;
    }
    if(best >= 0) {
        tr.x = kp[best].x;
        tr_kp = best;
        if(!right) tr.col = target;
        return;
    }
    tr.col = target;
    tr.x = xt;
    tr_kp = kp_on(xt);
}

/* PERF2: exactly two y= graphs to pick from: the first and the second (as the OS: its graph
   flashes for picking "if there are multiple graphs"; with two, Intersection goes straight to
   the leftmost intersection, Software User's Guide 2.00 p. 82) */
/* V1GRAPH: how many y= graphs are on (measured: with one, Graph Solve goes straight to it, no "Select graph") */
static int y_graphs(void)
{
    int n = 0;
    for(int i = 0; i < gt_nfn; i++) n += pickable(i);
    return n;
}
bool gt_gsolve_none;            /* V1GRAPH: Not Found was shown: the Function tab comes next (measured) */
static void behind_none(void)
{
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    if(nf_picked) os_status(&img_gt_status_select);
}
/* V1GRAPH (measured): Casio's error panel over the graph, then any key goes to the Function tab */
static void not_found(void)
{
    popup_message("Not Found", NULL, behind_none);
    gt_gsolve_none = true;
}

static bool two_graphs(int *a, int *b)
{
    int n = 0;
    for(int i = 0; i < gt_nfn; i++)
        if(pickable(i)) { if(n == 0) *a = i; else if(n == 1) *b = i; n++; }
    return n == 2;
}

/* V110IMPLICIT: points of an Equation row's curve where g changes sign: another Equation row's lhs - rhs
   (gs_txt2: Intersection) or the curve's slope along x (Maximum, Minimum of y). The curve's pieces (eq_walk)
   are looked at in turn; a change between a piece's ends is narrowed down along it, each point put on the
   curve. */
static double *gq_xs, *gq_ys;
static int gs_n, gs_kind;
static void gs_piece(double u0, double v0, double u1, double v1)
{
    double x, y;
    if(gs_n >= 64 || !et_find(gs_kind == 3 ? 3 : 2, frac_col_x(u0), frac_row_y(v0), frac_col_x(u1), frac_row_y(v1), &x, &y)
       || (gs_kind < 3 && et.what[1] != (gs_kind == 1 ? 'A' : 'I'))) return;
    for(int k = 0; k < gs_n; k++)
        if(fabs(gq_xs[k] - x) * et_kx() + fabs(gq_ys[k] - y) * et_ky() < 1e-6) return;
    int k = gs_n++;
    while(k > 0 && (gq_xs[k - 1] > x || (gq_xs[k - 1] == x && gq_ys[k - 1] > y))) { gq_xs[k] = gq_xs[k - 1]; gq_ys[k] = gq_ys[k - 1]; k--; }
    gq_xs[k] = fabs(x) < 1e-12 * (gt_xmax - gt_xmin) ? 0 : x;
    gq_ys[k] = fabs(y) < 1e-12 * (gt_ymax - gt_ymin) ? 0 : y;
}
/* Root, Max, Min, Intersection, y-Intercept, x-Cal, y-Cal with an Equation row: -1 BACK */
static int eq_gsolve(int kind, int fi, int fb, double *xs, double *ys)
{
    char t2[200];
    if(!eq_row(fi)) { int s = fi; fi = fb; fb = s; }
    gs_line = 0;
    gs_c = 0;
    if(kind == 6 && !gt_ask_number("Y:", &gs_c, -1, behind_pick)) return -1;
    if(kind == 7 && !gt_ask_number("X:", &gs_c, -1, behind_pick)) return -1;
    if(fb >= 0 && eq_prep(fb)) strcpy(t2, eq_txt);
    eq_prep(fi);
    if(kind == 0 || kind >= 5 || (kind == 3 && !eq_row(fb))) {
        gs_line = kind == 3 ? 3 : kind == 0 || kind == 6 ? 1 : 2;
        double x0 = gt_xmin, x1 = gt_xmax;
        if(gs_line == 2) gt_xmin = gt_ymin, gt_xmax = gt_ymax;      /* the y range is looked along */
        int n = find_zeros(fi, fb, 0, xs, 64);
        gt_xmin = x0; gt_xmax = x1;
        for(int k = 0; k < n; k++) {
            bool ok;
            ys[k] = gs_line == 1 ? gs_c : gs_line == 3 ? gt_fval(fb, xs[k], &ok) : xs[k];
            if(gs_line == 2) xs[k] = gs_c;
        }
        gs_line = 0;
        return n;
    }
    et_txt2 = t2;
    gq_xs = xs; gq_ys = ys; gs_n = 0; gs_kind = kind;
    eq_out = gs_piece;
    eq_walk(fi);
    return gs_n;
}

static void gsolve(int kind);
void gt_gsolve(int kind)
{
    gs_eq = os_extras && kind != 4;
    gsolve(kind);
    gs_eq = false;
}
static void gsolve(int kind)
{
    static char const *const names[8] = { "ROOT", "MAX", "MIN", "INTSECT", INTDX,
                                           "Y-ICEPT", "X-CAL", "Y-CAL" };
    int first = 0;
    while(first < gt_nfn && (!pickable(first))) first++;
    if(first >= gt_nfn && (kind == 6 || kind == 7)) {     /* GT4: an r= graph's x-Cal and y-Cal */
        for(int i = 0; i < gt_nfn; i++)
            if(gt_fn[i].on && gt_fn[i].type == GT_R && !m2_empty(gt_fn[i].e)) { gsolve_r(kind, i); return; }
    }
    if(first >= gt_nfn) return;
    gt_gsolve_none = false;
    nf_picked = y_graphs() > 1;
    int isub = 0;
    if(kind == 4) {           /* ∫dx: its submenu comes before the graph is picked */
        static popitem_t const sub[4] = { { "\xe6\xbb" "d\x90", NULL, 0 }, { "Root", NULL, 0 },
                                          { "Intersection", NULL, 0 }, { "Mixed", NULL, 0 } };
        isub = popup_list("Tools > Graph Solve > \xe6\xbb" "d\x90", sub, 4, 0, gt_behind_graph);
        if(isub < 0) return;
        if(isub > 0) {
            int a, b = -1;
            if(isub == 2 && !nf_picked) return;             /* V110KEYS (measured): one graph crosses nothing */
            if(isub >= 2 && two_graphs(&a, &b)) picked = a;
            else if(!nf_picked) picked = a = first;         /* V1GRAPH: one graph (measured; V110KEYS: Mixed's bounds are its roots) */
            else {
                a = pick_graph(first, ivname[isub], isub >= 2 ? "Select first graph" : NULL, -1);
                if(a < 0) return;
                if(isub >= 2 && (b = pick_second(a, ivname[isub])) < 0) return;
            }
            integral_between(isub, a, b);
            return;
        }
    }
    int fi, fb = -1;
    if(kind == 3 && !nf_picked) return;                     /* V110KEYS (measured) */
    void (*under)(void) = nf_picked ? behind_pick : gt_behind_tool;      /* (V110KEYS, measured: the tab bar is gone behind it) */
    if(kind == 3 && two_graphs(&fi, &fb)) picked = fi;
    else if(kind != 3 && !nf_picked) picked = fi = first;
    else {
        fi = pick_graph(first, names[kind], kind == 3 ? "Select first graph" : NULL, -1);
        if(fi < 0) return;
        if(kind == 3) {
            fb = pick_second(fi, names[kind]);
            if(fb < 0) return;
        }
    }
    double xs[64], ys[64];
    int n = 0;
    bool eqs = eq_row(fi) || (fb >= 0 && eq_row(fb)), asym = false;        /* V110IMPLICIT */
    double asym_x = 0;
    if(eqs && (n = eq_gsolve(kind, fi, fb, xs, ys)) < 0) return;
    if(eqs) goto found;
    if(kind == 0 || kind == 3) n = find_zeros(fi, fb, 0, xs, 64);
    if(kind == 1 || kind == 2) {
        double c[64];
        int m = find_turns(fi, c, 64);
        for(int i = 0; i < m; i++) {
            bool ok;
            double h = (gt_xmax - gt_xmin) / (GX1 - GX0);
            double y0 = gt_fval(fi, c[i], &ok), yl = gt_fval(fi, c[i] - h, &ok), yr = gt_fval(fi, c[i] + h, &ok);
            bool isMax = y0 >= yl && y0 >= yr;
            if((kind == 1) != isMax) continue;
            /* PFIX2 (CG100+ extras): a "turning point" within a pixel of a vertical asymptote is not one */
            double ax;
            if(os_extras && near_asymptote(fi, c[i], h, &ax)) { if(!asym) asym_x = ax; asym = true; continue; }
            xs[n++] = c[i];
        }
        if(os_extras && n == 0 && !asym) asym = window_asymptote(fi, &asym_x);
    }
    if(kind == 4) { integral(fi); return; }
    if(kind == 5) { xs[0] = 0; n = 1; }
    if(kind == 6) {            /* x-Cal: the x values where y = Y */
        double yv;
        if(!gt_ask_number("Y:", &yv, -1, under)) return;
        /* V110AUDITGRAPH: the zeros of f(x) - Y as Root finds them: a value met exactly on a dot gave a wrong
           second answer (x^3-x with Y=0: x=-0.9666), a touching one none (x^2 with Y=0), 1/x with Y=2 one at 0 */
        gs_y = yv;
        n = find_zeros(fi, -1, 0, xs, 64);
        gs_y = 0;
    }
    if(kind == 7) {            /* y-Cal: y at a given x */
        double xv;
        if(!gt_ask_x("X:", &xv, -1, under)) return;
        xs[0] = xv; n = 1;
    }
    for(int i = 0; i < n; i++) {
        bool ok;
        ys[i] = gt_fval(fi, xs[i], &ok);
        if(fabs(ys[i]) < 1e-10) ys[i] = 0;
    }
found:
    if(n == 0 && asym) {
        /* PFIX2: say why there is none */
        char t[40];
        snprintf(t, sizeof t, "(asymptote at x = %.6g)", asym_x);
        for(char *p = t; *p; p++) if(*p == '-') *p = '\x87';
        popup_message(kind == 1 ? "No maximum in this window" : "No minimum in this window", t, gt_behind_graph);
        return;
    }
    if(n == 0) { not_found(); return; }
    int cur = 0, exact_of = -1;
    /* CG100+: the exact values, each worked out the first time its result is shown (PERF2: the
       decimals are on the screen first; the CAS session and each equation's solutions are kept
       between results, gt_exact_one), and kept so that stepping back costs nothing more */
    enum { GS_KEPT = 12 };
    static char kept_x[GS_KEPT][24], kept_y[GS_KEPT][24];
    bool kept[GS_KEPT] = { false };
    gt_exact_begin();
    gt_label2 = fb;                   /* an intersection names both graphs */
    while(1) {
        if(os_extras && !eqs && exact_of != cur) {
            if(cur < GS_KEPT && kept[cur]) { memcpy(gs_xs, kept_x[cur], 24); memcpy(gs_ys, kept_y[cur], 24); }
            else {
                gs_xs[0] = gs_ys[0] = 0;
                ss_fi = fi; ss_x = xs[cur]; ss_y = ys[cur]; ss_what = names[kind];
                gt_exact_slow = show_decimals;      /* the OS's decimals first when a trig solve is to come */
                gt_exact_one(kind, fi, fb, xs[cur], ys[cur], gs_xs, gs_ys, sizeof gs_xs);
                gt_exact_slow = NULL;
                if(cur < GS_KEPT) { memcpy(kept_x[cur], gs_xs, 24); memcpy(kept_y[cur], gs_ys, 24); kept[cur] = true; }
            }
            exact_of = cur;
        }
        show_result(fi, xs[cur], ys[cur], names[kind]);
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) break;
        if(k == K_OK || k == K_EXE) mark_add(xs[cur], ys[cur]);       /* (V110AUDITGRAPH, measured: EXE too; the point stays on the graph) */
        if(k == K_RIGHT && cur < n - 1) cur++;
        if(k == K_LEFT && cur > 0) cur--;
        /* EZ2 (+ on): TOOLS > Show Working on a Root, Maximum, Minimum, Intersection or
           y-Intercept, as the Tangent Line's and Calculate's TOOLS have it (the method lines
           Explore's FORMAT gave) */
        if(k == K_TOOLS && os_extras && !eqs && kind != 4 && kind < 6) {
            static popitem_t const it[1] = { { "Show Working", NULL, 0 } };
            ss_fi = fi; ss_x = xs[cur]; ss_y = ys[cur]; ss_what = names[kind];
            if(popup_list("Tools", it, 1, 0, behind_result) == 0
               && !gt_point_working(kind, fi, fb, xs[cur], ys[cur]))
                popup_message("No exact working", "for this point.", behind_result);
            exact_of = -1;          /* (the Working used the CAS: the exact values are kept, shown again) */
        }
    }
    gs_xs[0] = gs_ys[0] = 0;
    gt_label2 = -1;
}


//--- V110TRACE (CG100+ extras): Graph Solve > Key Points ------------------------------------------
/* Every key point of a graph at once, labelled with its coordinates (exact where Graph Solve finds them),
   the asymptotes drawn broken with their equations: the sketch a "sketch the curve" question asks for.
   BACK leaves. (A point's names, exact values and working are Trace's and Graph Solve's: a browser of the
   points here was taken out for the add-in's 2 MiB.) */
#define KP_BOXES (KP_N * 2 + 8)
static kp_box_t *kp_box;
static int kp_nbox;
static kp_box_t *kp_box_heap(bool on)
{
    free(kp_box);
    kp_box = on ? malloc(KP_BOXES * sizeof *kp_box) : NULL;
    kp_nbox = 0;
    return kp_box;
}
static bool kp_free(int x0, int y0, int x1, int y1)
{
    if(x0 < PX0 || x1 > PX1 || y0 < PY0 + 19 || y1 > PY1) return false;      /* (the graph's name on the top row) */
    for(int i = 0; i < kp_nbox; i++)
        if(x0 <= kp_box[i].x1 && x1 >= kp_box[i].x0 && y0 <= kp_box[i].y1 && y1 >= kp_box[i].y0) return false;
    return true;
}
static void kp_take(int x0, int y0, int x1, int y1)
{
    if(kp_box && kp_nbox < KP_BOXES) kp_box[kp_nbox++] = (kp_box_t){ x0, y0, x1, y1 };
}
/* a number for a label: exact if there is one, else 6 characters as the OS's coordinates */
static void kp_num(char const *exact, double v, char *out, int size)
{
    bool small_ok = exact[0];
    for(char const *s = exact; *s; s++)        /* (the small font has no two-byte characters: no pi) */
        if((unsigned char)*s >= 0x80 && (unsigned char)*s != 0x86 && (unsigned char)*s != 0x87) small_ok = false;
    if(small_ok) { snprintf(out, size, "%s", exact); return; }
    /* 5 figures, rounded (a label to copy: 3.1416, not the cut 3.1415 of the OS's Trace label) */
    ev_num_text(fabs(v) < 1e-12 ? 0 : v, 5, (char)0x87, out, size);
}
/* a label at (x, y), w wide, if that room is free (and then kept) */
static bool kp_put(int x, int y, int w, char const *t)
{
    if(!kp_free(x, y, x + w, y + 11)) return false;
    kp_take(x, y, x + w, y + 11);
    graph_label(x, y, t);
    return true;
}
static void kp_label(int px, int py, char const *t, int pref)
{
    int w = os_text_width(OSF_SMALL, t);
    /* right and above, right and below, left and above, left and below, over, under */
    /* (clear of the pointer's arms, 9 dots each way): beside it above and below, over and under it, then
       further out */
    int cand[12][2] = { { px + 10, py - 12 }, { px + 10, py + 3 }, { px - 10 - w, py - 12 }, { px - 10 - w, py + 3 },
                        { px - w / 2, py - 22 }, { px - w / 2, py + 11 },
                        { px + 10, py - 24 }, { px + 10, py + 15 }, { px - 10 - w, py - 24 }, { px - 10 - w, py + 15 },
                        { px - w / 2, py - 34 }, { px - w / 2, py + 23 } };
    static int8_t const order[3][12] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 4, 0, 2, 5, 1, 3, 10, 6, 8, 11, 7, 9 },
                                         { 5, 1, 3, 4, 0, 2, 11, 7, 9, 10, 6, 8 } };
    for(int k = 0; k < 12; k++) {
        int *c = cand[order[pref][k]];
        if(kp_put(c[0], c[1], w, t)) return;
    }
}
static void kps_screen(void)
{
    gt_no_tabs = true;
    draw_graph();
    gt_no_tabs = false;
    gt_fn_label(kp_fi);
    kp_nbox = 0;
    kp_take(gt_sx(0) - 13, gt_sy(0) + 1, gt_sx(0) - 1, gt_sy(0) + 15);      /* (the axes' O) */
    char t[64], a[24], b[24];
    /* the asymptotes, broken, with their equations */
    for(int i = 0; i < kp_nh; i++) {
        int r = gt_sy(kp_hy[i]);
        if(r < PY0 || r > PY1) continue;
        kp_dashes(0, r, false, OS_BLACK);
        snprintf(t, sizeof t, "y=%s", kp_ht[i]);
        int w = os_text_width(OSF_SMALL, t);
        /* over its line at the right (clear of the axis' letter), else under it, else at the left */
        int at[4][2] = { { PX1 - 14 - w, r - 13 }, { PX1 - 14 - w, r + 3 }, { PX0 + 4, r - 13 }, { PX0 + 4, r + 3 } };
        for(int k = 0; k < 4 && !kp_put(at[k][0], at[k][1], w, t); k++) {}
    }
    for(int i = 0; i < nkp; i++) {
        if(!(kp[i].kinds & KP_ASYM)) continue;
        int c = gt_sx(kp[i].x);
        kp_dashes(c, 0, true, OS_BLACK);
        kp_num(kp[i].exact ? kp[i].xs : "", kp[i].x, a, sizeof a);
        snprintf(t, sizeof t, "x=%s", a);
        int w = os_text_width(OSF_SMALL, t);
        /* right of its line at the top, else left, else a row lower */
        for(int k = 0; k < 8 && !kp_put(k & 1 ? c - 3 - w : c + 3, PY0 + 19 + 12 * (k / 2), w, t); k++) {}
    }
    /* the points: a dot each, room kept round every one before any label goes down */
    for(int i = 0; i < nkp; i++) {
        if(kp[i].kinds & KP_ASYM) continue;
        int c = gt_sx(kp[i].x), r = gt_sy(kp[i].y);
        if(c < PX0 || c > PX1 || r < PY0 || r > PY1) continue;
        int keep = brush;
        brush = 2;
        dot3(c, r, OS_BLACK);
        brush = keep;
        kp_take(c - 2, r - 2, c + 2, r + 2);
    }
    for(int i = 0; i < nkp; i++) {
        if(kp[i].kinds & KP_ASYM) continue;
        int c = gt_sx(kp[i].x), r = gt_sy(kp[i].y);
        if(c < PX0 || c > PX1 || r < PY0 || r > PY1) continue;
        kp_num(kp[i].exact ? kp[i].xs : "", kp[i].x, a, sizeof a);
        kp_num(kp[i].exact ? kp[i].ys : "", kp[i].y, b, sizeof b);
        snprintf(t, sizeof t, "(%s,%s)", a, b);
        kp_label(c, r, t, kp[i].kinds & KP_MAX ? 1 : kp[i].kinds & KP_MIN ? 2 : 0);
    }
}
static char kp_one[24];         /* "Drawn with k=1", or "" */
static void kps_frame(void)
{
    kps_screen();
    if(kp_one[0]) gt_readout(10, at_bottom(199), OS_BLACK, kp_one);
    dupdate();
}

static void keypoints(void);
/* a letter that holds 0 (nobody gave k a value) flattens the sketch to a point: it is drawn with 1 here, and says so
   (9MA0/02 Oct21 Q11: k-|2x-3k| had its peak on the origin and no crossings) */
void gt_keypoints(void)
{
    value_t *was = malloc(26 * sizeof *was);    /* (3 KB: not the stack) */
    if(!was) { keypoints(); return; }
    uint32_t set = 0;
    int n = 0;
    for(int i = 0; i < gt_nfn; i++) if(gt_fn[i].on && gt_yfn(i) && !m2_empty(gt_fn[i].e)) set |= gt_letter_set(i);
    kp_one[0] = 0;
    for(int v = 0; v < 26; v++) {
        if(!(set >> v & 1) || ev_vars[v].d != 0) { set &= ~(1u << v); continue; }
        was[v] = ev_vars[v];
        ev_vars[v] = ev_real(1);
        int l = (int)strlen(kp_one);
        if(n++ < 3) snprintf(kp_one + l, sizeof kp_one - l, "%s%c=1", l ? ", " : "Drawn with ", m2_shown_letter('A' + v));
    }
    keypoints();
    for(int v = 0; v < 26; v++) if(set >> v & 1) ev_vars[v] = was[v];
    free(was);
}
static void keypoints(void)
{
    int first = gt_first_graph();
    if(first < 0) return;
    gt_gsolve_none = false;
    int fi = y_graphs() > 1 ? pick_graph(first, "KEY POINTS", NULL, -1) : first;
    if(fi < 0) return;
    gt_member = 0;
    kp_compute(fi);
    kp_box_heap(true);
    kp_nh = 0;
    if(nkp) kps_frame();                  /* the decimals first, then the exact values */
    kp_nh = gt_exact_hasym(fi, kp_hy, kp_ht, 2);
    if(!nkp && !kp_nh) { popup_message("Not Found", NULL, gt_behind_graph); kp_release(); return; }
    gt_exact_begin();
    for(int i = 0; i < nkp; i++) kp_exact(i);
#ifdef M2_HOST
    if(getenv("SIM_KPLOG")) {       /* tests (v110tracetest): every point, as worked out */
        for(int i = 0; i < nkp; i++) {
            char nm[48];
            kp_names(&kp[i], nm, sizeof nm);
            fprintf(stderr, "KP %s|%.15g|%.15g|%s|%s\n", nm, kp[i].x, kp[i].y, kp[i].xs, kp[i].ys);
        }
        for(int i = 0; i < kp_nh; i++) fprintf(stderr, "KPH %.15g|%s\n", kp_hy[i], kp_ht[i]);
    }
#endif
    key_wait_release();
    kps_frame();
    for(int k = 0; k != K_BACK && k != K_AC && k != K_HOME; k = key_wait()) {}
    kp_release();
}


//--- Out of Drawing Range -----------------------------------------------------

/* Is there anything of any graph that is on inside the window? (Types other
   than y= are taken to show.) */
static bool nothing_to_draw(void)
{
    bool any = false;
    for(int i = 0; i < gt_nfn; i++) {
        if(!gt_fn[i].on || m2_empty(gt_fn[i].e)) continue;
        if(!gt_yfn(i) || gt_fn[i].rel) return false;
        any = true;
        for(int x = CX0; x <= CX1; x += 3) {
            double r;
            if(y_row(i, x, &r) && r >= PY0 && r <= PY1) return false;
        }
    }
    return any;
}

/* the warning sign (fn_dist.c's, the same picture) */
static int8_t const warn_sign[19][3] = {
    {3,-1,-1}, {5,2,-1}, {7,4,-1}, {7,6,-1}, {8,6,0}, {8,7,1}, {9,7,1}, {9,8,1}, {9,8,1}, {9,8,1},
    {9,8,0}, {9,8,-1}, {9,7,0}, {8,7,1}, {8,6,0}, {7,6,-1}, {7,4,-1}, {5,2,-1}, {3,-1,-1},
};

/* The OS's warning when a graph is drawn from the Function tab with Show
   V-Win Settings off and nothing falls inside the window (measured): View
   Window, Auto Zoom or Cancel (which shows the empty graph) */
int gt_range_warning(char const *const *labels, int n, void (*under)(void))
{
    int sel = 0;
    bool under1 = true;
    key_wait_release();
    while(1) {
        popup_under(under, &under1);
        popup_frame(35, 87 + 25 * n);
        for(int r = 0; r < 19; r++)
            for(int k = -9; k <= 9; k++) {
                int d = k < 0 ? -k : k;
                if(d > warn_sign[r][0]) continue;
                plot(at_mid_x(141 + k), at_mid_y(43 + r),
                     d > warn_sign[r][1] || d <= warn_sign[r][2] ? OS_BLACK : 0xffe0);
            }
        os_text(OS_X + 157, OS_Y + 45, OSF_MENU, OS_BLACK, "Warning");
        for(int x = 32; x <= 344; x += 2) plot(at_mid_x(x), at_mid_y(71), OS_BLACK);
        os_text(OS_X + 43, OS_Y + 76, OSF_MENU, OS_BLACK, "Out of Drawing Range");
        for(int i = 0; i < n; i++) {
            int y = 116 + 25 * i;
            popup_row(y, i == sel, i < n - 1 && i != sel && i + 1 != sel, false);
            popup_badge(40, y - 2, i, i == sel);
            os_text(OS_X + 67 + popup_num_dx(), OS_Y + y, OSF_MENU, i == sel ? OS_WHITE : OS_BLACK, labels[i]);
        }
        dupdate();
        int k = key_wait();
        if(k == K_UP) sel = (sel + n - 1) % n;
        if(k == K_DOWN) sel = (sel + 1) % n;
        if(k == K_1 || k == K_2 || (k == K_3 && n > 2)) return k == K_1 ? 0 : k == K_2 ? 1 : 2;
        if(k == K_OK || k == K_EXE) return sel;
        if(k == K_BACK || k == K_AC || k == K_HOME) return n - 1;
    }
}
void gt_range_check(void)
{
    static char const *const labels[3] = { "View Window", "Auto Zoom", "Cancel" };
    if(!nothing_to_draw()) return;
    int sel = gt_range_warning(labels, 3, gt_draw_bare);
    if(sel == 0) gt_view_window(gt_behind_graph, false);
    if(sel == 1) gt_zoom(0);
}

//--- Settings -----------------------------------------------------------------

//--- GT4: Table with Graph ------------------------------------------------------
int gt_split_pts;
bool gt_split_graph_on;
/* the graph in the left half (the window's rows down to 167, half its
   columns: measured), under the table */
void gt_split_graph(void)
{
    int keep_w = gt_gw, keep_pm = gt_points_mode;
    gt_gw = GT_SPLIT_W;
    gt_points_mode = gt_split_pts;
    split_draw = true;
    draw_graph();
    split_draw = false;
    gt_points_mode = keep_pm;
    gt_gw = keep_w;
    drect(FR_X + GX0 + GT_SPLIT_W + 1, FR_Y + 24, FR_X + FR_W - 1, FR_Y + (gt_no_tabs ? FR_H - 1 : TABS_ROW - 1), OS_WHITE);
    if(!gt_split_graph_on && !gt_no_tabs)          /* (measured: the active graph window goes down to the tabs; Graph-Link's to the bottom) */
        drect(FR_X, FR_Y + 168, FR_X + GX0 + GT_SPLIT_W, FR_Y + TABS_ROW - 1, OS_WHITE);
}
/* V1APPS3: the half window as the active one. While entered, draw_graph draws the
   graph in the left half (gt_gw) with the table's points, and the table at its right
   (gt_split_rhs), so the full window's tools (Trace, Zoom, Sketch, the arrows) run on
   it as they are. Entering again inside is allowed (popups draw the screen behind). */
static int live_depth, live_w, live_pm;
void gt_split_enter(void)
{
    if(live_depth++) return;
    live_w = gt_gw; live_pm = gt_points_mode;
    gt_gw = GT_SPLIT_W;
    gt_points_mode = gt_split_pts;
    gt_split_live = true;
}
void gt_split_leave(void)
{
    if(!live_depth || --live_depth) return;
    gt_split_live = false;
    gt_gw = live_w;
    gt_points_mode = live_pm;
}
void gt_split_screen(void)
{
    gt_split_enter();
    gt_graph_screen();
    gt_split_leave();
}
/* Graph-Link: the pointer on the half window at (x, y) */
void gt_split_pointer(double x, double y)
{
    int keep = gt_gw;
    gt_gw = GT_SPLIT_W;
    int cx = gt_sx(x), cy = gt_sy(y);
    gt_gw = keep;
    if(cx >= GX0 && cx <= GX0 + GT_SPLIT_W && cy >= 24 && cy < TABS_ROW) draw_pointer(cx, cy);
}
