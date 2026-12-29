/* CG100+ (V110G3D, V200G3D): 3D Graph's picture from its points (g3d_in.h has the way from a row to it).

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
   While it is turned the same points, lines and cuts are drawn quickly: straight from point to point, the cells sorted
   whole and painted over each other. Everything is in the same place in both, so the full picture just takes over.
   No light and no shading. The calculator has no floating point unit: all of it is whole numbers. */
#include "g3d_in.h"
#include "theme.h"
#include "elog.h"
#include "lines.h"
#include "parts.h"

#define RULE_HAIR 5e-4                  /* (measured, and the scale a hair under 1024 / n: which side of a pixel's edge a corner falls) */
#define HOT __attribute__((optimize("O2")))
static uint32_t *inv;                   /* 2^24 / k, for the edges' slopes */

double g3_theta = 20, g3_phi = 70;
int g3_zoom = 18;
bool g3_axes = true, g3_box = true, g3_label = true;
int g3_cross = -1;
double g3_cross_at;
uint16_t g3_page = OS_WHITE, g3_ink = OS_BLACK;
double const *g3_mark_line;
bool g3_frame_only;                     /* behind a popup only the box, the axes and the letters stay (measured) */

/* a picture's memory: parts that are only open go for it. SIM_G3ROOM: no block over that many bytes, to look at what is drawn then */
static void *memory(size_t size, bool zeros)
{
#ifdef M2_HOST
    extern char *getenv(char const *);
    char const *most = getenv("SIM_G3ROOM");
    if(most && size > (size_t)atoi(most)) return NULL;
#endif
    void *p = part_malloc(size);
    return p && zeros ? memset(p, 0, size) : p;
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
HOT static void place(p3_t const *p, s3_t *s)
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
        double t = (g3_hi(a) - g3_lo(a)) * 1e-9;
        if(!(p[a] >= g3_lo(a) - t && p[a] <= g3_hi(a) + t)) return false;
        q.c[a] = g3_norm(a, p[a]);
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
#define BAND 64
static int bw, by0, by1, bx0, bx1;      /* its rows and columns, ends included */
static bool full;
static int32_t *side_l, *side_r;        /* a piece's ends in each row, while a frame is drawn */
static uint16_t *page;                  /* what is drawn on */
static bool quickly;
static bool smooth;                     /* V200SMOOTH: Graph Lines Smooth */
#define ROUGHEST 4
static int coarse;                      /* how few points the quick picture has (quick_picture) */
static int16_t row0[BAND], row1[BAND];  /* the columns something is in, a row */
#define NINV 512

static inline __attribute__((always_inline)) int nth(int i, int n) { return n == 1 ? i : (int)((uint32_t)i * (inv[n] + 1) >> 24); }      /* i / n, both small */
static inline int slope(int dx, int dy) { return dy < NINV ? (int)(((int64_t)dx * (int32_t)inv[dy]) >> 10) : (dx * 16384) / dy; }

static inline __attribute__((always_inline)) void put_at(uint16_t *at, int w, uint16_t c, int a)
{
    if(a >= 256) for(int k = *at; k; k = node[k].next)          /* (one skin of the two: not a mix of both) */
        if((node[k].a & ~63) == (a & ~63) && abs(node[k].w - w) < near_px / 3) return;
    while(*at) {
        node_t *n = &node[*at];
        int d = n->w - w;
        if(d <= -500) { at = &n->next; continue; }
        if(d < 500 && a & LINE && n->a & LINE && n->c == c) {    /* the same line twice: the most it covers, as near as the nearer */
            if(!smooth) return;
            if(a <= n->a) a = n->a;
            if(w <= n->w) { n->a = a; return; }
            *at = n->next;
            continue;
        }
        if(d > 0) break;
        at = &n->next;
    }
    if(nnode >= capnode) { full = true; return; }
    node[nnode] = (node_t){ w, c, *at, a };
    *at = nnode++;
}

/* the quick picture: straight onto the page, three quarters of the colour (two pixels at a time). l, r: each row's ends */
typedef uint32_t __attribute__((may_alias)) two_t;
HOT static void paint(uint16_t *row, int32_t const *l, int32_t const *r, int rows, int lo, int hi, uint16_t col)
{
    uint32_t c = col - ((col & 0xe79c) >> 2), c2 = c << 16 | c, m2 = 0xe79ce79c;
    for(; rows; rows--, row += DWIDTH) {
        int x0 = (*l++ + (8 << 14) - 1) >> 18, x1 = (*r++ + (8 << 14) - 1) >> 18;
        if(x0 < lo) x0 = lo;
        if(x1 > hi) x1 = hi;
        int n = x1 - x0;
        if(n <= 0) continue;
        uint16_t *v = row + x0;
        if((uintptr_t)v & 2) { *v = ((*v & 0xe79c) >> 2) + c; v++; n--; }
        for(int k = n >> 1; k; k--) { *(two_t *)v = ((*(two_t *)v & m2) >> 2) + c2; v += 2; }
        if(n & 1) *v = ((*v & 0xe79c) >> 2) + c;
    }
}
static inline uint16_t over(unsigned c, unsigned n, int a)          /* n over c, a 32nds of it */
{
    if(a == 32) return n;
    if(a == BOXLINE) {                  /* the box's lines let a trace of what is behind through (measured) */
        int r_ = n >> 11, g_ = n >> 5 & 63, b_ = n & 31;
        r_ += (((int)(c >> 11) - r_) * 3 + 32) >> 6; g_ += (((int)(c >> 5 & 63) - g_) * 3 + 32) >> 6; b_ += (((int)(c & 31) - b_) * 3 + 32) >> 6;
        return r_ << 11 | g_ << 5 | b_;
    }
    unsigned rb = c & 0xf81f, g = c & 0x07e0;
    rb += ((n & 0xf81f) - rb) * a >> 5;
    g += ((n & 0x07e0) - g) * a >> 5;
    return (rb & 0xf81f) | (g & 0x07e0);
}

/* A full picture's work in units of about UNIT_US on the calculator, counted cell by cell: what a bar shows and how often the
   keys are looked at. The step is asked about 40 times; once it says no, nothing more is drawn */
#define UNIT_US 28
#define SHOW 12                         /* four rows' pixels put together, where a surface is */
#define LOOSE 16                        /* a strip at the edge of a domain */
static bool (*step_)(int, int);
static int work_all, work_gone, work_told, work_top, work_end_;      /* the rows with a surface in them */
static bool stopped;
static void worked(int n)
{
    work_gone += n;
    if(!step_ || stopped || work_gone - work_told < work_all / 40) return;
    work_told = work_gone;
    if(work_gone < work_all) stopped = !step_(work_gone, work_all);
}

/* put_at for a row of an area: most of a full picture's time goes here. inside: the depth is known to stay between lo and hi */
static inline __attribute__((always_inline)) void area(uint16_t *at, int count, int w, int wx, bool inside, int lo, int hi, uint16_t col)
{
    node_t *all = node;
    int n = nnode, a = fill_a;
    if(count > capnode - n) { count = capnode - n; full = true; }
    for(; count > 0; count--, w += wx) {
        int d = inside ? w : w < lo ? lo : w > hi ? hi : w;
        uint16_t *to = at++;
        unsigned next;
        while((next = *to) && all[next].w <= d) to = &all[next].next;
        all[n].w = d; all[n].c = col; all[n].next = next; all[n].a = a;
        *to = n++;
    }
    nnode = n;
}

/* a convex piece, three or four corners in order: each side gives a row its end, so two pieces that share a side
   leave no gap and paint no pixel twice. turn: more than 0 when they go round clockwise, so the sides going down are its
   right ones. wx, wy: how its depth goes, 16 to a unit */
HOT static void piece(s3_t const *const *v, int n, int turn, int wx, int wy, uint16_t col)
{
    int yl = v[0]->y, yh = yl;
    for(int k = 1; k < n; k++) { int y = v[k]->y; if(y < yl) yl = y; if(y > yh) yh = y; }
    int y0 = (yl + 7) >> 4, y1 = (yh + 7) >> 4;         /* rows whose middle is inside */
    if(y0 < by0) y0 = by0;
    if(y1 > by1 + 1) y1 = by1 + 1;
    if(y0 >= y1) return;
    int32_t *xl = side_l - by0, *xr = side_r - by0;
    for(int k = 0; k < n; k++) {
        s3_t const *a = v[k], *b = v[k + 1 < n ? k + 1 : 0];
        int32_t *side = turn > 0 ? xr : xl;
        if(a->y > b->y) { s3_t const *t = a; a = b; b = t; side = turn > 0 ? xl : xr; }
        int from = (a->y + 7) >> 4, to = (b->y + 7) >> 4;
        if(from < y0) from = y0;
        if(to > y1) to = y1;
        if(from >= to) continue;
        int sl = slope(b->x - a->x, b->y - a->y);
        int32_t x = a->x * 16384 + sl * (16 * from + 8 - a->y), *at = side + from;
        sl *= 16;
        for(int m = to - from; m; m--, x += sl) *at++ = x;
    }
    s3_t const *a = v[0];
    int l = bx0, h = bx1 + 1;
    if(quickly) { paint(&page[DWIDTH * (FR_Y + y0) + FR_X], xl + y0, xr + y0, y1 - y0, l, h, col); return; }
    int lo = a->w, hi = lo;
    for(int k = 1; k < n; k++) { int w = v[k]->w; if(w < lo) lo = w; if(w > hi) hi = w; }
    for(int y = y0; y < y1; y++) {
        int x0 = (xl[y] + (8 << 14) - 1) >> 18, x1 = (xr[y] + (8 << 14) - 1) >> 18, r = y - by0;
        if(x0 < l) x0 = l;
        if(x1 > h) x1 = h;
        if(x0 >= x1) continue;
        int w = a->w + (int)(((int64_t)wx * (16 * x0 + 8 - a->x) + (int64_t)wy * (16 * y + 8 - a->y)) >> 4);
        if(x0 < row0[r]) row0[r] = x0;
        if(x1 - 1 > row1[r]) row1[r] = x1 - 1;
        uint16_t *at = &head[r * bw + x0 - bx0];
        int n = x1 - x0, last = w + wx * (n - 1);
        if(fill_a >= 256) { for(; n; n--, w += wx) put_at(at++, w < lo ? lo : w > hi ? hi : w, col, fill_a); }
        else if(w >= lo && w <= hi && last >= lo && last <= hi) area(at, n, w, wx, true, lo, hi, col);
        else area(at, n, w, wx, false, lo, hi, col);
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
    int wx = 0, wy = 0, bx = b->x - a->x, by = b->y - a->y, cx = c->x - a->x, cy = c->y - a->y;
    int64_t turn = (int64_t)bx * cy - (int64_t)cx * by;
    if(turn && (quickly || lean(bx, by, b->w - a->w, cx, cy, c->w - a->w, &wx, &wy))) piece(v, 3, turn > 0 ? 1 : -1, wx, wy, col);
}
/* a cell in one go; false: its corners turn both ways (the surface folds there), so by triangles */
static bool quad(s3_t const *a, s3_t const *b, s3_t const *c, s3_t const *d, uint16_t col)
{
    int bx = b->x - a->x, by = b->y - a->y, cx = c->x - a->x, cy = c->y - a->y, dx = d->x - a->x, dy = d->y - a->y;
    if((abs(bx) | abs(by) | abs(cx) | abs(cy) | abs(dx) | abs(dy)) >= 1024) return false;
    int abc = bx * cy - cx * by, acd = cx * dy - dx * cy, abd = bx * dy - dx * by, bcd = abc + acd - abd;
    if(!((abc > 0 && acd > 0 && abd > 0 && bcd > 0) || (abc < 0 && acd < 0 && abd < 0 && bcd < 0))) return false;
    s3_t const *v[4] = { a, b, c, d };
    int wx = 0, wy = 0;
    if(quickly || lean(cx, cy, c->w - a->w, dx - bx, dy - by, d->w - b->w, &wx, &wy)) piece(v, 4, abc, wx, wy, col);
    return true;
}

static void dot(int x, int y, int w, uint16_t c, int a)
{
    if(x < bx0 || x > bx1 || y < by0 || y > by1) return;
    if(quickly) { uint16_t *v = &page[DWIDTH * (FR_Y + y) + FR_X + x]; *v = over(*v, c, a & 63); return; }
    int r = y - by0;
    if(x < row0[r]) row0[r] = x;
    if(x > row1[r]) row1[r] = x;
    put_at(&head[r * bw + x - bx0], w, c, a);
}
static bool on_top;                     /* a cross section's line: before everything (measured) */
/* V200SMOOTH: Graph Lines Smooth: a line with edges mixed by how much of each pixel it covers (lines.h), across it in every column
   (or row) whose middle it passes. Its colour is on the theme's page already (g3_page), so the mix is plain */
#define THIN3 128                       /* half its width, 256ths of a pixel */
#define WIDE3 400
/* by the slope, 16ths: the cosine of the angle, 256ths, and ln_area's row */
static uint8_t const cosine[17] = { 255, 255, 254, 252, 248, 244, 240, 235, 229, 223, 217, 211, 205, 199, 193, 187, 181 };
static uint8_t const row_[17] = { 0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 14, 15, 15 };
/* a thin line covers three pixels across it at most: how much, 32nds, for each slope and each 32nd of a pixel its middle can
   be at. Of the mesh (28 of 32 opaque) and of the box and axes. Behind inv, on the heap while there is a graph */
typedef uint8_t thin_t[2][17][32][4];
static thin_t *thin;
static void thin_table(void)
{
    for(int e = 0; e < 2; e++) for(int k = 0; k < 17; k++) for(int f = 0; f < 32; f++) for(int p = 0; p < 4; p++) {
        int d = ((p - 1) * 256 + 128 - 8 * f - 4) * cosine[k] >> 8, v = ln_band(ln_area[row_[k]], THIN3, d < 0 ? -d : d);
        (*thin)[e][k][f][p] = p == 3 || v < 0 ? 0 : (v * (e ? 32 : 28) + 128) >> 8;
    }
}
static int reach(int wide) { return !smooth ? wide : wide ? 3 : 1; }        /* how many rows from its middle something of it can be */
HOT static void soft(s3_t const *a, s3_t const *b, uint16_t c, int cover, int wide, int ext)
{
    int dx = b->x - a->x, dy = b->y - a->y, ax = abs(dx), ay = abs(dy);
    bool flat = ax >= ay;
    if(!(ax | ay)) return;
    if(5 * ax < 6 * ay && 5 * ay < 6 * ax) ext = 8;         /* (steep meets flat: no notch) */
    if((flat ? dx : dy) < 0) { s3_t const *t = a; a = b; b = t; dx = -dx; dy = -dy; }
    int n = flat ? dx : dy, m0 = flat ? a->x : a->y, m1 = flat ? b->x : b->y, o0 = flat ? a->y : a->x, r = reach(wide);
    int from = (m0 + 7 - ext) >> 4, to = (m1 + 7 + ext) >> 4, f0 = flat ? bx0 : by0, t1 = (flat ? bx1 : by1) + 1;
    int lo = flat ? by0 : bx0, hi = flat ? by1 : bx1;
    if(from < f0) from = f0;
    if(to > t1) to = t1;
    if(from >= to) return;
    int sl = slope(flat ? dy : dx, n), k = (abs(sl) + 512) >> 10, o = o0 * 16384 + sl * (16 * from + 8 - m0);
    if(!wide && quickly) {              /* straight onto the page */
        uint8_t const (*cov)[4] = (*thin)[(cover & 63) > 28][k];
        int across = flat ? DWIDTH : 1, on = flat ? 1 : DWIDTH;
        uint16_t *line = &page[DWIDTH * FR_Y + FR_X + from * on - across];
        uint32_t const M_ = 0x07e0f81f, c2 = (c | (uint32_t)c << 16) & M_;     /* (the three colours apart in one number: one product mixes them) */
        sl *= 16;
        if(flat) { lo *= DWIDTH; hi *= DWIDTH; }
        for(int m = to - from; m; m--, o += sl, line += on) {
            int p = o >> 18;
            if(flat) p *= DWIDTH;
            if(p <= lo || p >= hi) continue;
            uint8_t const *v = cov[o >> 13 & 31];
            uint16_t *at = line + p;
            #define MIX(q) { uint32_t u = *at; u = (u | u << 16) & M_; u = (u + ((c2 - u) * (q) >> 5)) & M_; *at = u | u >> 16; }
            if(v[0] > 2) MIX(v[0])
            at += across; MIX(v[1])
            at += across; if(v[2] > 2) MIX(v[2])
        }
        return;
    }
    int sw = n < NINV ? (int)((int64_t)(b->w - a->w) * (int32_t)inv[n] >> 14) : ((b->w - a->w) * 1024) / n;
    if(!wide) {
        uint8_t const (*cov)[4] = (*thin)[(cover & 63) > 28][k];
        int w = on_top ? 32000 << 10 : a->w * 1024 + sw * (16 * from + 8 - m0) + near_px * 1024, dw = on_top ? 0 : 16 * sw;
        int across = flat ? bw : 1;
        if(flat) {                      /* (the rows it is in: a little too much costs less than each pixel's own) */
            int p = o >> 18, q = (o + 16 * sl * (to - 1 - from)) >> 18;
            if(p > q) { int t = p; p = q; q = t; }
            for(p = p <= lo ? lo : p - 1; p <= q + 1 && p <= hi; p++) { int y = p - by0; if(from < row0[y]) row0[y] = from; if(to - 1 > row1[y]) row1[y] = to - 1; }
        }
        sl *= 16;
        for(int m = from; m < to; m++, o += sl, w += dw) {
            uint8_t const *v = cov[o >> 13 & 31];
            int p = (o >> 18) - 1, e = p + 2, d = w >> 10;
            if(v[0] <= 2 || p < lo) { p++; v++; }               /* (a 16th or less: nobody sees it) */
            if(e > hi || v[e - p] <= 2) e--;
            if(p > e || p < lo || e > hi) { if(p < lo) { v += lo - p; p = lo; } if(e > hi) e = hi; if(p > e) continue; }
            uint16_t *at = flat ? &head[(p - by0) * bw + m - bx0] : &head[(m - by0) * bw + p - bx0];
            if(!flat) { int y = m - by0; if(p < row0[y]) row0[y] = p; if(e > row1[y]) row1[y] = e; }
            for(; p <= e; p++, v++, at += across) put_at(at, d, c, LINE | *v);
        }
        return;
    }
    int cs = cosine[k], half = wide ? WIDE3 : THIN3, a32 = cover & 63, line = cover & ~63;
    uint8_t const *t = ln_area[row_[k]];
    if(a32 > 32) a32 = 32;
    for(int m = from; m < to; m++, o += 16 * sl) {
        int at = o >> 10, p = at >> 8, p0 = p - r, p1 = p + r;     /* its middle, 256ths */
        if(p0 < lo) p0 = lo;
        if(p1 > hi) p1 = hi;
        int w = on_top ? 32000 : a->w + ((sw * (16 * m + 8 - m0)) >> 10) + near_px;
        for(p = p0; p <= p1; p++) {
            int d = ((p * 256 + 128 - at) * cs) >> 8, v = ln_band(t, half, d < 0 ? -d : d);
            v = (v * a32 + 128) >> 8;
            if(v <= 0) continue;
            if(flat) dot(m, p, w, c, line | v); else dot(p, m, w, c, line | v);
        }
    }
}
/* one pixel in each column (or row) whose middle it passes, so a curve in short pieces is as thin as in one */
HOT static void line2(s3_t const *a, s3_t const *b, uint16_t c, int cover, int wide)
{
    if((a->y > b->y ? a->y : b->y) < 16 * (by0 - reach(wide)) || (a->y < b->y ? a->y : b->y) > 16 * (by1 + 1 + reach(wide))) return;
    if(smooth && (wide || !quickly || coarse < ROUGHEST)) { soft(a, b, c, cover | LINE, wide, 0); return; }
    int dx = b->x - a->x, dy = b->y - a->y, ax = abs(dx), ay = abs(dy);
    if(!(ax | ay)) return;
    if(5 * ax < 6 * ay && 5 * ay < 6 * ax) dot(a->x >> 4, a->y >> 4, a->w + near_px, c, cover);     /* (steep meets flat) */
    bool flat = ax >= ay;
    if((flat ? dx : dy) < 0) { s3_t const *t = a; a = b; b = t; dx = -dx; dy = -dy; }
    int n = flat ? dx : dy, m0 = flat ? a->x : a->y, m1 = flat ? b->x : b->y, o0 = flat ? a->y : a->x;
    int from = (m0 + 7) >> 4, to = (m1 + 7) >> 4;
    int f0 = flat ? bx0 : by0 - wide, t1 = (flat ? bx1 : by1 + wide) + 1;
    if(from < f0) from = f0;
    if(to > t1) to = t1;
    if(quickly && !wide) {              /* the same pixels, straight onto the page */
        int sl = slope(flat ? dy : dx, n), o = o0 * 16384 + sl * (16 * from + 8 - m0), lo = flat ? by0 : bx0, hi = flat ? by1 : bx1, k = cover & 63;
        unsigned rb = (c & 0xf81f) * k, g = (c & 0x07e0) * k;
        uint16_t *at = &page[DWIDTH * FR_Y + FR_X];
        for(int m = from; m < to; m++, o += 16 * sl) {
            int p = o >> 18;
            if(p < lo || p > hi) continue;
            uint16_t *v = flat ? at + DWIDTH * p + m : at + DWIDTH * m + p;
            unsigned u = *v;
            *v = (((u & 0xf81f) * (32 - k) + rb) >> 5 & 0xf81f) | (((u & 0x07e0) * (32 - k) + g) >> 5 & 0x07e0);
        }
        return;
    }
    int sl = (flat ? dy : dx) * 16384 / n, sw = ((b->w - a->w) * 1024) / n;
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

/* the grid by steps of s, of n points: the one after i, the one before it. The last point is always one */
static inline int next_(int i, int s, int n) { return i + s < n - 1 || i == n - 1 ? i + s : n - 1; }
static inline int prev_(int i, int s) { return i ? nth(i - 1, s) * s : 0; }

static void cell_rows(patch_t *q);
/* a new view (or a new size of the frame): no point is in its place any more */
static void new_view(void)
{
    static double was[5];
    double now[5] = { g3_theta, g3_phi, g3_zoom, cx_, cy_ };
    if(!memcmp(was, now, sizeof was)) return;
    memcpy(was, now, sizeof was);
    for(int k = 0; k < g3_npa; k++) g3_pa[k].placed = false;
}
/* the points' places, and which side is seen at each; only every su-th and sv-th for a quick picture of the mesh */
HOT static void prepare(patch_t *q, int su, int sv)
{
    int nv = q->nv;
    if(q->placed) { if(!quickly) cell_rows(q); return; }
    q->placed = su == 1 && sv == 1 && g3_points_stage() > G3_POINTS;
    for(int i = 0; i < q->nu; i = next_(i, su, q->nu)) for(int j = 0; j < nv; j = next_(j, sv, nv)) {
        s3_t *s = &q->s[i * nv + j];
        p3_t const *p = &q->p[i * nv + j];
        if(s->code & BAD) continue;
        s->code = code_of(p);
        place(p, s);
    }
    if(!quickly) cell_rows(q);
    if(q->flags & (P_FLAT | P_CURVE)) return;
    for(int i = 0; i < q->nu; i = next_(i, su, q->nu)) for(int j = 0; j < nv; j = next_(j, sv, nv)) {
        int i0 = prev_(i, su), i1 = i < q->nu - 1 ? next_(i, su, q->nu) : i, j0 = prev_(j, sv), j1 = j < nv - 1 ? next_(j, sv, nv) : j;
        if(q->flags & P_WRAP) { if(!j) j0 = prev_(nv - 1, sv); if(j == nv - 1) j1 = sv; }
        s3_t const *a = &q->s[i0 * nv + j], *b = &q->s[i1 * nv + j], *c = &q->s[i * nv + j0], *d = &q->s[i * nv + j1];
        q->J[i * nv + j] = (a->code | b->code | c->code | d->code) & BAD ? 0 :
            (int32_t)(((int64_t)(b->x - a->x) * (d->y - c->y) - (int64_t)(b->y - a->y) * (d->x - c->x)) >> 2);
    }
    /* at a pole (a sphere's end, a cone's point) the side is its neighbours' */
    for(int e = 0; e < 2 && q->nu > 2; e++) for(int j = 0; j < nv; j = next_(j, sv, nv)) {
        int32_t *J = &q->J[(e ? q->nu - 1 : 0) * nv + j];
        if(abs(*J) < 4) *J = q->J[(e ? prev_(q->nu - 1, su) : su) * nv + j];
    }
}

/* the rows each cell is on: every band of the picture asks */
static void cell_rows(patch_t *q)
{
    int nv = q->nv, wide = q->flags & P_THICK ? 1 : 0, m = (smooth ? 16 * reach(wide) + 8 : 16 * (wide + 1)) + (fine > 1 && !(q->flags & P_FLAT && !(q->flags & P_WRAP)) ? 160 : 0);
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

static int cell_work(patch_t const *q) { return q->flags & P_FLAT && !(q->flags & P_WRAP) ? 5 : 8 + 5 * fine * fine; }
/* about how long the first full picture will take, before its points are known (ms) */
int g3_render_ms(void)
{
    int n = 0;
    fine = 48 / g3_zoom / 5 + 1;
    for(int k = 0; k < g3_npa; k++) n += (g3_pa[k].nu - 1) * (g3_pa[k].nv - 1) * cell_work(&g3_pa[k]);
    return (n + n / 4 + 40 * SHOW) * UNIT_US / 1000 + 20;
}
/* the same, now that every cell's rows are: a cell on two bands is drawn in both */
static void count_work(void)
{
    work_all = g3_frame_only ? 0 : g3_nloose * LOOSE * 5 / 4; work_gone = work_told = 0;
    work_top = PY1 + 1; work_end_ = PY0;
    for(int k = 0; k < g3_npa && !g3_frame_only; k++) {
        patch_t const *q = &g3_pa[k];
        int n = 0;
        for(int id = 0; id < (q->flags & P_CURVE ? 1 : q->nu - 1) * q->nv; id++) if(id % q->nv != q->nv - 1 && q->top[id] <= q->end[id]) {
            n += q->end[id] / BAND - q->top[id] / BAND + 1;
            if(PY0 + q->top[id] < work_top) work_top = PY0 + q->top[id];
            if(PY0 + q->end[id] > work_end_) work_end_ = PY0 + q->end[id];
        }
        work_all += n * cell_work(q);
    }
    int rows = work_end_ >= work_top ? work_end_ - work_top + 1 : 0;
    work_all += rows / 4 * SHOW + (PY1 - PY0 + 1 - rows) / 4 * (SHOW / 3);
}

static void draw_patch(patch_t const *q)
{
    int nv = q->nv, wide = q->flags & P_THICK ? 1 : 0, k1 = fine + 1;
    bool curve = q->flags & P_CURVE;
    cut_line = q->line;
    fill_a = q->flags & P_TWICE ? 24 | (q->obj + 1) << 8 : 24;
    int f = q->flags & P_FLAT && !(q->flags & P_WRAP) ? 1 : fine;
    int r0 = by0 - PY0, r1 = by1 - PY0, soft_ = smooth ? reach(wide) - wide : 0;
    for(int i = 0; i < (curve ? 1 : q->nu - 1); i++) for(int j = 0; j < nv - 1; j++) {
        int id = i * nv + j;
        if(q->top[id] > r1 || q->end[id] < r0) continue;
        if(stopped) return;
        worked(cell_work(q));
        s3_t const *a = &q->s[id], *b = &q->s[id + nv], *c = b + 1, *d = a + 1;
        uint16_t col = q->fill[i / q->su];
        bool mu = i % q->su == 0, mv = j % q->sv == 0;          /* its first sides are lines of the mesh */
        bool lu = i == q->nu - 2, lv = j == nv - 2 && !(q->flags & P_WRAP);
        if(q->flags & P_WRAP && q->flags & P_FLAT) mu = false;          /* (a cylinder's end: the side's mesh has its rim) */
        p3_t const *p = &q->p[id];
        /* (a smooth line's edge reaches into this band, but nothing of the cell's area) */
        bool only_line = q->top[id] + soft_ > r1 || (q->end[id] - soft_ < r0 && q->end[id] < PY1 - PY0);
        if(f == 1) {
            if(!curve && !only_line) lattice(q, p, a, 2, 2, nv, col, q->flags & P_FLAT ? NULL : &q->J[id]);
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
        if(!curve && !only_line) lattice(q, fp, fs, k1, k1, k1, col, q->flags & P_FLAT ? NULL : fj);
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
    patch_t const *q = &g3_pa[l->p];
    s3_t s[LU * LV];
    p3_t const *p = &l->g[0][0];
    int lo = 32000, hi = -32000;
    for(int k = 0; k < LU * LV; k++) {
        s[k].code = code_of(&p[k]);
        place(&p[k], &s[k]);
        if(s[k].y < lo) lo = s[k].y;
        if(s[k].y > hi) hi = s[k].y;
    }
    if(hi < 16 * by0 - 16 || lo > 16 * by1 + 32 || stopped) return;
    if(!quickly) worked(LOOSE);
    cut_line = q->line;
    fill_a = q->flags & P_TWICE ? 24 | (q->obj + 1) << 8 : 24;
    lattice(q, p, s, LU, LV, LV, q->fill[l->cell], NULL);
    if(l->mesh & 4) return;
    #define RIM(m, n) do { if(s[m].code | s[n].code) line3(p[m], p[n], q->line, LINE | 28, 0); else line2(&s[m], &s[n], q->line, LINE | 28, 0); } while(0)
    for(int k = 0; k < LU - 1; k++) RIM(k * LV + LV - 1, (k + 1) * LV + LV - 1);
    for(int k = 0; k < LV - 1; k++) {
        if(l->mesh & 1) RIM(k, k + 1);
        if(l->mesh & 2) RIM((LU - 1) * LV + k, (LU - 1) * LV + k + 1);
    }
}

/* Casio's own lines (the box, the axes, a cross section's grid): in pieces, each from pixel to pixel (measured: an
   edge in four, an axis in 24). Their places are worked out once a frame, to the exact pixel */
typedef struct { uint8_t pieces, cover; uint16_t c; int16_t p[25][3]; } rule_t;      /* (smooth: 16ths of a pixel) */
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
    if(smooth) {
        if(cover == BOXLINE) r->cover = LINE | 31;
        for(int m = 0; m < 3; m++) {
            /* (straight up or level: on whole pixels, as sharp as the grid of a plane graph) */
            bool still = m < 2 && abs(by[m] * pieces + over[m]) < 6554;
            int mid = 16 * (m ? my : mx);
            for(int i = 0; i <= pieces; i++) {
                int v = still ? from[m] | 0x8000 : from[m] + by[m] * i + over[m] * i / pieces;
                r->p[i][m] = m == 2 ? v - under : clamp16(mid + (still ? (v >> 16) * 16 + 8 : v >> 12));
            }
        }
        return;
    }
    for(int i = 0; i <= pieces; i++) {
        int32_t v[3];
        for(int m = 0; m < 3; m++) v[m] = from[m] + by[m] * i + over[m] * i / pieces;
        r->p[i][0] = clamp16(mx + (v[0] >> 16)); r->p[i][1] = clamp16(my + (v[1] >> 16)); r->p[i][2] = v[2] - under;
    }
}
static void ruled(rule_t const *r, int from, int to)          /* its pieces from..to - 1 */
{
    for(int k = from; k < to; k++) {
        int16_t const *a = r->p[k], *b = r->p[k + 1];
        if(smooth) {
            s3_t const p = { a[0], a[1], a[2] - near_px, 0 }, q = { b[0], b[1], b[2] - near_px, 0 };
            if((p.y > q.y ? p.y : q.y) >= 16 * (by0 - 2) && (p.y < q.y ? p.y : q.y) <= 16 * (by1 + 3)) soft(&p, &q, r->c, r->cover, 0, k ? 0 : 4);
            continue;
        }
        int x = a[0], y = a[1], dx = b[0] - x, dy = b[1] - y, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        if((y > by1 && y + dy > by1) || (y < by0 && y + dy < by0)) continue;
        int px = x, py = y, ex = n, ey = n, ax = 2 * abs(dx), ay = 2 * abs(dy), sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
        for(int i = 0; i <= n; i++) {
            dot(px, py, quickly || !n ? a[2] : a[2] + (b[2] - a[2]) * i / n, r->c, k == 23 && i == n ? BOXLINE : r->cover);
            ex += ax; ey += ay;         /* (to the nearest pixel, a half away from the start) */
            if(ex >= 2 * n) { ex -= 2 * n; px += sx; }
            if(ey >= 2 * n) { ey -= 2 * n; py += sy; }
        }
    }
}

static bool axis_ends(int ax, p3_t *a, p3_t *b)
{
    for(int k = 0; k < 3; k++) {
        if(k == ax) { a->c[k] = -ONE; b->c[k] = ONE; continue; }
        if(g3_lo(k) > 0 || g3_hi(k) < 0) return false;
        a->c[k] = b->c[k] = g3_norm(k, 0);
    }
    return true;
}

/* them all, for the frame */
static void rule_all(void)
{
    p3_t p, q;
    nrule = 0;
    if(g3_cross >= 0 && !g3_frame_only) {
        cross_n = g3_norm(g3_cross, g3_cross_at);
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

static void mark_line(void)
{
    p3_t a, b;
    for(int k = 0; k < 3; k++) { a.c[k] = g3_norm(k, g3_mark_line[k]); b.c[k] = g3_norm(k, g3_mark_line[3 + k]); }
    line3(a, b, 0xffe0, 32, 1);
}
static void draw_band(void)
{
    for(int y = 0; y <= by1 - by0; y++) { row0[y] = 32000; row1[y] = -1; }
    nnode = 1;
    full = false;
    if(!g3_frame_only) for(int k = 0; k < g3_npa; k++) draw_patch(&g3_pa[k]);
    if(!g3_frame_only) for(int k = 0; k < g3_nloose; k++) draw_loose(&g3_loose[k]);
    if(g3_mark_line) mark_line();
    for(int k = 0; k < nrule; k++) ruled(&rules[k], 0, rules[k].pieces);
}

/* the page is clean: only what something is in is painted, and its lists are emptied for the next rows */
static void wipe_band(void)
{
    for(int r = 0; r <= by1 - by0; r++) if(row0[r] <= row1[r]) memset(&head[r * bw + row0[r] - bx0], 0, (row1[r] - row0[r] + 1) * sizeof *head);
}
HOT static void show_band(void)
{
    for(int y = by0; y <= by1 && !stopped; y++) {
        if(!(y & 3)) worked(y >= work_top && y <= work_end_ ? SHOW : SHOW / 3);
        int x0 = row0[y - by0], x1 = row1[y - by0];
        if(x0 > x1) continue;               /* nothing in this row */
        uint16_t const *h = &head[(y - by0) * bw + x0 - bx0];
        uint16_t *v = &page[DWIDTH * (FR_Y + y) + FR_X + x0];
        if(smooth) {                    /* (all three colours in one product: a twentieth of a second less) */
            uint32_t const M_ = 0x07e0f81f, pg = (g3_page | (uint32_t)g3_page << 16) & M_;
            for(int n = x1 - x0 + 1; n; n--, v++) {
                int k = *h++;
                if(!k) continue;
                uint32_t u = pg;
                do {
                    node_t const *q = &node[k];
                    uint32_t w = q->c;
                    w = (w | w << 16) & M_;
                    u = (u + ((w - u) * (q->a & 63) >> 5)) & M_;
                    k = q->next;
                } while(k);
                *v = u | u >> 16;
            }
            continue;
        }
        for(int x = x0; x <= x1; x++, v++) {
            if(!*h) { h++; continue; }
            unsigned c = g3_page;
            for(int k = *h++; k; k = node[k].next) {
                node_t const *n = &node[k];
                c = over(c, n->c, n->a & 63);
            }
            *v = c;
        }
    }
}

//--- while it is turned ---------------------------------------------------------------------

/* The cells between the points (every point, or fewer when that takes too long: coarse), the rims and the pieces of the
   box's and axes' lines, painted from the farthest to the nearest: each is sorted by its middle's depth into one of NSLOT
   lists. A side that two cells share is drawn with the nearer one, whose colour would cover half of the line */
#define NSLOT 1024
/* coarse, 0: every point; 1: every second; 2: the mesh's corners, of a curved one
                                           with many every second; 3: of a flat one too; ROUGHEST: and Graph Lines Smooth
                                           has the mesh a pixel wide without edges, till the full picture */
#define SLOW_MS 70                      /* a quick picture that takes longer: a coarser one next (ten a second with the rest) */
#define FAST_MS 26
typedef struct { uint16_t next, i; uint8_t j, k; } todo_t;      /* k: a patch, ITEM_FINE: a single cell of it; ITEM_LOOSE; ITEM_RULE */
enum { ITEM_LOOSE = 32, ITEM_RULE, ITEM_FINE = 64 };
static todo_t *item;
static uint16_t *slot;
static int nitem, capitem;
static uint8_t *due[G3_MAXP];           /* a patch's cells that are still to be painted */
static void sort_in(int w, int k, int i, int j)
{
    if(nitem >= capitem) return;
    int s = (w + 32768) >> 6;
    s = s < 0 ? 0 : s >= NSLOT ? NSLOT - 1 : s;
    item[nitem] = (todo_t){ slot[s], i, j, k };
    slot[s] = nitem++;
}
static void quick_side(patch_t const *q, int m, int n)
{
    int wide = q->flags & P_THICK ? 1 : 0, a = wide ? 32 : LINE | 28;
    if(q->s[m].code | q->s[n].code) line3(q->p[m], q->p[n], q->line, a, wide);
    else line2(&q->s[m], &q->s[n], q->line, a, wide);
}
static void quick_cell(patch_t const *q, uint8_t *w, int i, int j, int step_u, int step_v, bool one)
{
    int nv = q->nv, su = next_(i, step_u, q->nu) - i, sv = next_(j, step_v, nv) - j, a = i * nv + j, b = a + su * nv, c = b + sv, d = a + sv;
    w[a] = 0;
    if(q->flags & P_CURVE) { quick_side(q, a, d); return; }
    s3_t const *s = q->s;
    int mi = nth(i, q->su), mj = nth(j, q->sv), ni = nth(i + su, q->su), nj = nth(j + sv, q->sv);
    uint16_t col = q->fill[mi];
    int all = s[a].code | s[b].code | s[c].code | s[d].code;
    cut_line = q->line;
    if(all || !quad(&s[a], &s[b], &s[c], &s[d], col)) {
        tri3(&q->p[a], &q->p[b], &q->p[c], &s[a], &s[b], &s[c], col);
        tri3(&q->p[a], &q->p[c], &q->p[d], &s[a], &s[c], &s[d], col);
    }
    int32_t const *J = q->J;
    if(!(q->flags & P_FLAT) && !one && ((J[a] ^ J[b]) | (J[a] ^ J[c]) | (J[a] ^ J[d])) < 0 && J[a] && J[b] && J[c] && J[d]) {
        int64_t const f[4] = { J[a], J[b], J[c], J[d] };
        p3_t const *const r[4] = { &q->p[a], &q->p[b], &q->p[c], &q->p[d] };
        contour(f, r, q->line, LINE | 28, 0);
    }
    if(!(q->flags & P_WRAP && q->flags & P_FLAT)) {     /* (a cylinder's end: the side's mesh has its rim) */
        if(mi * q->su == i && !(i && w[prev_(i, step_u) * nv + j])) quick_side(q, a, d);
        if(ni * q->su == i + su && !(i + su < q->nu - 1 && w[b])) quick_side(q, b, c);
    }
    if(mj * q->sv == j && !(j && w[i * nv + prev_(j, step_v)])) quick_side(q, a, b);
    if(nj * q->sv == j + sv && !(j + sv < nv - 1 && w[d])) quick_side(q, d, c);
}
static void cross_line(patch_t const *q, int su, int sv)        /* over all the rest (measured) */
{
    int nv = q->nv;
    if(q->flags & P_CURVE) return;
    on_top = true;
    for(int i = 0; i < q->nu - 1; i = next_(i, su, q->nu)) for(int j = 0; j < nv - 1; j = next_(j, sv, nv)) {
        int a = i * nv + j, b = next_(i, su, q->nu) * nv + j, dv = next_(j, sv, nv) - j, c = b + dv, d = a + dv;
        if((q->s[a].code | q->s[b].code | q->s[c].code | q->s[d].code) & BAD || q->s[a].code & q->s[b].code & q->s[c].code & q->s[d].code) continue;
        p3_t const *const r[4] = { &q->p[a], &q->p[b], &q->p[c], &q->p[d] };
        int64_t f[4];
        for(int k = 0; k < 4; k++) f[k] = r[k]->c[g3_cross] - cross_n;
        contour(f, r, q->edge, LINE | 32, 1);
    }
    on_top = false;
}
/* where the formula stops a coarse cell has a corner without a value, or a pole goes through it: the single cells in it that
   have all four and no pole */
static void single_cells(patch_t *q, int k, int i, int j, int su, int sv)
{
    int nv = q->nv;
    for(int m = i; m < i + su; m++) for(int n = j; n < j + sv; n++) {
        int at[4] = { m * nv + n, m * nv + nv + n, m * nv + nv + n + 1, m * nv + n + 1 }, any = 0, all = ~0, w = 0;
        if(q->brk[at[0]]) continue;
        for(int c = 0; c < 4; c++) {
            s3_t *s = &q->s[at[c]];
            if(!(s->code & BAD)) { s->code = code_of(&q->p[at[c]]); place(&q->p[at[c]], s); }
            any |= s->code; all &= s->code; w += s->w;
        }
        if(any & BAD || all) continue;
        sort_in(w >> 2, k | ITEM_FINE, m, n);
        due[k][at[0]] = 1;
    }
}
static int step_of(patch_t const *q, int n, int s, int rough, bool round)
{
    if(rough == 1 && s % 2 == 0) return 2;
    return !rough ? 1 : rough == 1 || n - 1 < 16 * s || round || (q->flags & P_FLAT && rough < 3) ? s : 2 * s;       /* (a round one with fewer corners would look smaller) */
}
/* false: there is no memory for it, and nothing is drawn */
static bool quick_picture(void)
{
    uint32_t t0 = cg_us();
    bool part = g3_points_stage() <= G3_POINTS;       /* (the mesh's corners are all there is) */
#ifdef M2_HOST
    extern char *getenv(char const *);
    if(getenv("SIM_G3QUICK")) coarse = getenv("SIM_G3QUICK")[0] - '0';     /* 0 to 3: to look at it */
#endif
    int rough = part ? 1 : coarse, npa = g3_frame_only ? 0 : g3_npa, nloose = g3_frame_only ? 0 : g3_nloose;
    size_t points = 0;
    for(int k = 0; k < npa; k++) points += g3_pa[k].nu * g3_pa[k].nv;
    capitem = 1 + nloose + 12 * 4 + 3 * 24 + 50 * 4;
    int su_[G3_MAXP], sv_[G3_MAXP];
    bool pole_[G3_MAXP];
    for(int k = 0; k < npa; k++) {
        patch_t const *q = &g3_pa[k];
        su_[k] = part ? q->ru : step_of(q, q->nu, q->su, rough, false); sv_[k] = part ? q->rv : step_of(q, q->nv, q->sv, rough, q->flags & P_WRAP);
        pole_[k] = memchr(q->brk, 1, q->nu * q->nv);
        capitem += nloose || pole_[k] ? (q->nu - 1) * (q->nv - 1) : ((q->nu - 1) / su_[k] + 1) * ((q->nv - 1) / sv_[k] + 1);
    }
    item = memory(capitem * sizeof *item, false);
    slot = memory(NSLOT * sizeof *slot, true);
    uint8_t *w = memory(points + 1, true);
    bool ok = item && slot && w;
    for(int k = 0, n = 0; k < npa; n += g3_pa[k].nu * g3_pa[k].nv, k++) due[k] = w + n;
    nitem = 1;
    if(ok) {
        for(int k = 0; k < npa; k++) {
            patch_t *q = &g3_pa[k];
            int su = su_[k], sv = sv_[k], nv = q->nv;
            bool poles = pole_[k];
            prepare(q, su, sv);
            /* (a surface drawn twice over: the half that reaches farther) */
            int i0 = 0, i1 = q->flags & P_CURVE ? su : q->nu - 1;
            if(q->flags & P_TWICE) { int m = (int)((q->nu - 1) * -g3_vw[VX0] / (g3_vw[VX1] - g3_vw[VX0])) / su * su; if(2 * m >= q->nu - 1) i1 = m; else i0 = m; }
            for(int i = i0; i < i1; i = next_(i, su, q->nu)) for(int j = 0; j < nv - 1; j = next_(j, sv, nv)) {
                int du = next_(i, su, q->nu) - i, dv = next_(j, sv, nv) - j;
                s3_t const *a = &q->s[i * nv + j], *b = a + du * nv, *c = b + dv, *d = a + dv;
                int any = a->code | b->code | c->code | d->code;
                if(any & BAD) { if(!part && du * dv > 1) single_cells(q, k, i, j, du, dv); continue; }
                if(a->code & b->code & c->code & d->code) continue;
                bool open = g3_points_stage() != G3_DONE && (any & 0x30) == 0x30;       /* (from over the box to under it: a pole, as far as is known yet) */
                if(poles) for(int m = 0; m < du * dv; m++) open |= q->brk[(i + m / dv) * nv + j + m % dv];
                if(open) { if(!part && du * dv > 1) single_cells(q, k, i, j, du, dv); continue; }
                sort_in((a->w + b->w + c->w + d->w) >> 2, k, i, j);
                due[k][i * nv + j] = 1;
            }
        }
        for(int k = 0; k < nloose; k++) {
            s3_t s;
            place(&g3_loose[k].g[LU / 2][LV / 2], &s);
            sort_in(s.w, ITEM_LOOSE, k, 0);
        }
        for(int k = 0; k < nrule; k++) for(int m = 0; m < rules[k].pieces; m++) sort_in((rules[k].p[m][2] + rules[k].p[m + 1][2]) >> 1, ITEM_RULE, k, m);
        for(int s = 0, some = 0; s < NSLOT; s++) for(int n = slot[s]; n; n = item[n].next) {
            if(step_ && !(++some & 127)) step_(s, NSLOT);
            todo_t const *t = &item[n];
            if(t->k == ITEM_RULE) ruled(&rules[t->i], t->j, t->j + 1);
            else if(t->k == ITEM_LOOSE) draw_loose(&g3_loose[t->i]);
            else {
                int k = t->k & (ITEM_FINE - 1);
                bool one = t->k & ITEM_FINE;
                quick_cell(&g3_pa[k], due[k], t->i, t->j, one ? 1 : su_[k], one ? 1 : sv_[k], one);
            }
        }
        if(g3_cross >= 0) for(int k = 0; k < npa; k++) cross_line(&g3_pa[k], su_[k], sv_[k]);
        if(g3_mark_line) mark_line();
    }
    free(item); free(slot); free(w);
    int ms = (int)(cg_us() - t0) / 1000;
    if(part || !ok) return ok;
    if(ms > SLOW_MS && coarse < (smooth ? ROUGHEST : 3)) coarse++;
    else if(ms < FAST_MS && coarse) coarse--;
    return true;
}
/* ... with fewer points if there is no memory for them all */
static bool quick_or_coarser(void)
{
    int was = coarse;
    quickly = true;
    by0 = PY0; by1 = PY1;
    for(int k = 0; k < 4; k++) {
        if(quick_picture()) return true;
        if(coarse < 3) coarse++;
    }
    coarse = was;
    return false;
}

//--- the picture ----------------------------------------------------------------------------

static void bands(int y0, int y1)
{
    int before = work_gone;
    by0 = y0; by1 = y1;
    draw_band();
    /* too many pieces for the memory there is: half the rows at a time */
    if(full && y1 > y0 && !stopped) { wipe_band(); work_gone = before; bands(y0, (y0 + y1) / 2); bands((y0 + y1) / 2 + 1, y1); return; }
    if(!stopped) show_band();
    wipe_band();
}

void g3_draw_free(void) { free(inv); inv = NULL; thin = NULL; }

bool g3_no_room;
/* V200G3DBOX: an empty box is no picture: false, and g3_no_room says why */
static bool no_room(void)
{
    ELOG(elog_error, "3D Graph: no memory for the picture");        /* V200REAL: CG100P.LOG says so too */
    ELOG(elog_doing, NULL, 0);
    free(fp); fp = NULL; g3_no_room = true;
    return false;
}

bool g3_render(uint16_t *to, bool quick, bool (*step)(int, int))
{
    page = to; quickly = quick; step_ = step; stopped = g3_no_room = false;
    smooth = ln_smooth();
    ELOG(elog_doing, "3D picture", quick ? 1 : 2);
    aim();
    new_view();
    bx0 = PX0; bx1 = PX1; bw = bx1 - bx0 + 1;
    fine = 48 / g3_zoom / 5 + 1;        /* (a step of the grid is about 4 pixels at Zoom Original / 2) */
    if(fine > KMAX) fine = KMAX;
    for(int k = 0; k <= fine; k++) {
        int t = 16384 * k / fine, t2 = (t * t) >> 14, t3 = (int)(((int64_t)t2 * t) >> 14);
        basis[k][0] = (2 * t2 - t - t3) / 2; basis[k][2] = (t + 4 * t2 - 3 * t3) / 2; basis[k][3] = (t3 - t2) / 2;
        basis[k][1] = 0;
        basis[k][1] = 16384 - basis[k][0] - basis[k][2] - basis[k][3];
    }
    int rows = PY1 - PY0 + 1;           /* (a full one looks at a band of them, but may have to be a quick one) */
    /* one block, what needs an address divisible by 4 first (the processor stops at one that isn't) */
    fp = memory(MAXRULE * sizeof *rules + FINE2 * (sizeof *fp + sizeof *fs + sizeof *fj) + 2 * rows * sizeof *side_l, false);
    if(!inv && (inv = memory(NINV * sizeof *inv + sizeof *thin, false))) {
        for(int k = 1; k < NINV; k++) inv[k] = (1u << 24) / k;
        thin = (thin_t *)(inv + NINV);
        thin_table();
    }
    if(!fp || !inv) return no_room();
    fj = (int32_t *)(fp + FINE2); side_l = fj + FINE2; side_r = side_l + rows; fs = (s3_t *)(side_r + rows);
    rules = (void *)(fs + FINE2);
    rule_all();
    if(quick) { if(!quick_or_coarser()) return no_room(); free(fp); ELOG(elog_doing, NULL, 0); return true; }
    if(!g3_frame_only) for(int k = 0; k < g3_npa; k++) prepare(&g3_pa[k], 1, 1);
    head = memory(BAND * bw * sizeof *head, true);
    for(capnode = 64000; capnode >= 4000 && !(node = memory(capnode * sizeof *node, false)); capnode /= 2) ;
    if(!head || !node) {                /* no memory for every pixel's pieces: the quick picture, with every point if it can be */
        free(head); free(node);
        head = NULL; node = NULL;
        int was = coarse;
        coarse = 0;
        bool ok = quick_or_coarser();
        coarse = was;
        if(!ok) return no_room();
        free(fp);
        ELOG(elog_doing, NULL, 0);
        return true;
    }
    count_work();
    for(int y = PY0; y <= PY1 && !stopped; y += BAND) bands(y, y + BAND - 1 > PY1 ? PY1 : y + BAND - 1);
    free(head); free(node); free(fp);
    head = NULL; node = NULL;
    ELOG(elog_doing, NULL, 0);
    return !stopped;
}
