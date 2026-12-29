/* V200SMOOTH: the line drawer (lines.h). Whole numbers once a point is in 256ths of a pixel.

   Each straight piece looks only at the pixels beside it. A pixel's cover is that of an endless band as wide as the line, exact
   to 1 in 40: two edges out of ln_area (tools/mklines.py). Past an end it is a round cap's. Where two pieces go nearly the
   same way the first runs a quarter of a pixel on and needs no cap, so a curve in 380 pieces costs about as much as one line.
   The covers lie in one byte a pixel on the heap, each row wiped only as far as it is used. */
#include "os.h"
#include "gt.h"
#include "theme.h"
#include "settings.h"
#include "lines.h"
#include "lines_tab.h"
#include "parts.h"

typedef struct { int x0, y0, x1, y1, len; int ux, uy; bool cap; } piece_t;      /* 256ths; ux, uy: the way it goes, 1 = 16384 */
static struct {
    uint8_t *cov;                       /* a byte a pixel; behind it each row's first and last used */
    int16_t *l, *r;
    uint16_t *to;
    int x0, y0, w, h;                   /* the box */
    int half;                           /* half the width, 256ths */
    int on, gap, dot, phase;            /* Broken, Dot: lengths along the line */
    uint16_t c;
    bool raw, have, pend, keep;
    int x, y;                           /* where the pen is, 256ths; ix, iy: inside the box's own places */
    int ix, iy;
    piece_t p;
} L;

bool ln_smooth(void) { return os_extras && !set_v[SI_LINES]; }

/* a light colour on a light page (a dark one on a dark) is hard to see when thin: a little wider */
static int extra(uint16_t c)
{
    int k = theme_contrast(theme_cur ? theme_map(c, 0) : c, theme_cur ? theme_map(OS_WHITE, 0) : OS_WHITE);
    return k < 20 ? 128 : k < 35 ? 64 : 0;
}

static bool begin(uint16_t *to, int x0, int y0, int x1, int y1, uint16_t c, int width)
{
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if(w <= 0 || h <= 0) return false;
    int area = (w * h + 3) & ~3;
    memset(&L, 0, sizeof L);
    if(!(L.cov = part_malloc(area + 4 * h))) return false;
    L.l = (int16_t *)(L.cov + area); L.r = L.l + h;
    for(int y = 0; y < h; y++) { L.l[y] = 32767; L.r[y] = -1; }
    L.to = to; L.x0 = x0; L.y0 = y0; L.w = w; L.h = h; L.c = c;
    L.half = width / 2;
    return true;
}
bool ln_begin_raw(uint16_t *to, int x0, int y0, int x1, int y1, uint16_t c, int width)
{
    if(!begin(to, x0, y0, x1, y1, c, width)) return false;
    L.raw = true;
    return true;
}
bool ln_begin(int x0, int y0, int x1, int y1, uint16_t c, int style)
{
    if(!ln_smooth()) return false;
    int over = style & LN_OVER ? 160 : 0;
    style &= ~LN_OVER;
    /* (Normal as wide as Casio's own 3 dots, not 1.75: a graph is read at arm's length) */
    int width = over + (style == GT_THIN ? 282 : style >= LN_WIDE ? 832 : style == GT_THICK ? 1152 : 704) + extra(c);
    if(!begin(gint_vram, x0, y0, x1, y1, c, width)) return false;
    if(style == GT_BROKEN) { L.on = 6 * 256; L.gap = 6 * 256; }
    if(style == GT_DOT) { L.gap = 8 * 256; L.dot = 480 + extra(c) / 2; }
    return true;
}

bool ln_begin_own(int x0, int y0, int x1, int y1, uint16_t c, int width, int dash)
{
    if(!begin(gint_vram, x0, y0, x1, y1, c, width)) return false;
    if(dash == 1) { L.on = 6 * 256; L.gap = 4 * 256; }
    if(dash == 2) { L.gap = 6 * 256; L.dot = 330; }
    return true;
}

static int root(unsigned v)
{
    unsigned r = 0, b = 1u << 30;
    while(b > v) b >>= 2;
    for(; b; b >>= 2) { if(v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; }
    return (int)r;
}
#define near_side ln_near
#define band ln_band
static inline void put(int x, int y, int v)
{
    if(v <= 0) return;
    uint8_t *row = L.cov + y * L.w;
    int l = L.l[y], r = L.r[y];
    if(r < 0) { L.l[y] = L.r[y] = x; row[x] = v; return; }
    if(x < l) { if(l - x > 1) memset(row + x + 1, 0, l - x - 1); L.l[y] = x; row[x] = v; return; }
    if(x > r) { if(x - r > 1) memset(row + r + 1, 0, x - r - 1); L.r[y] = x; row[x] = v; return; }
    if(v > row[x]) row[x] = v;
}

#define ON 64                           /* how far a piece runs past an end without a cap */
__attribute__((optimize("O2")))
static void draw(piece_t const *p, bool cap)
{
    int half = L.half, R = half + 192, dx = p->x1 - p->x0, dy = p->y1 - p->y0;
    bool flat = abs(dx) >= abs(dy);
    /* m: along the axis it follows more, o: the other */
    int m0 = flat ? p->x0 : p->y0, m1 = flat ? p->x1 : p->y1, o0 = flat ? p->y0 : p->x0, dm = flat ? dx : dy, dO = flat ? dy : dx;
    int um = flat ? p->ux : p->uy, uo = flat ? p->uy : p->ux;
    int slope = dO * 16384 / dm, h = R * 16384 / abs(um), lo = m0 < m1 ? m0 : m1, hi = m0 < m1 ? m1 : m0;
    uint8_t const *t = ln_area[(abs(uo) * 22) >> 14 > 15 ? 15 : (abs(uo) * 22) >> 14];
    int ma = (lo - R + 255) >> 8, mb = (hi + R) >> 8, mn = flat ? L.w : L.h, on = flat ? L.h : L.w;
    if(ma < 0) ma = 0;
    if(mb > mn - 1) mb = mn - 1;
    for(int m = ma; m <= mb; m++) {
        int q = m * 256, at = q < lo ? lo : q > hi ? hi : q, oc = o0 + (((at - m0) * slope) >> 14);
        int a = (oc - h + 255) >> 8, b = (oc + h) >> 8;
        if(a < 0) a = 0;
        if(b > on - 1) b = on - 1;
        int rm = q - m0, ro = a * 256 - o0, along = rm * um + ro * uo, off = rm * uo - ro * um;
        for(int o = a; o <= b; o++, ro += 256, along += 256 * uo, off -= 256 * um) {
            int s = along >> 14, d = off >> 14, v;
            if(d < 0) d = -d;
            if(s < 0 && p->cap) v = band(ln_area[0], half, root(rm * rm + ro * ro));
            else if(s > p->len && cap) { int em = rm - dm, eo = ro - dO; v = band(ln_area[0], half, root(em * em + eo * eo)); }
            else if(s < -ON || s > p->len + ON) continue;
            else v = band(t, half, d);
            if(flat) put(m, o, v); else put(o, m, v);
        }
    }
}
static void flush(void) { if(L.pend) draw(&L.p, true); L.pend = false; }
/* the pen's next place, 256ths, inside the box or near it */
static void go(int x, int y)
{
    piece_t n = { .x0 = L.ix, .y0 = L.iy, .x1 = x, .y1 = y };
    int dx = x - n.x0, dy = y - n.y0;
    if(abs(dx) + abs(dy) < 24) return;          /* (nothing to see yet: with the next) */
    n.len = abs(dx) < 23000 && abs(dy) < 23000 ? root(dx * dx + dy * dy) : root((dx >> 3) * (dx >> 3) + (dy >> 3) * (dy >> 3)) * 8;
    n.ux = dx * 16384 / n.len; n.uy = dy * 16384 / n.len;
    n.cap = true;
    if(L.pend) {
        n.cap = (n.ux * L.p.ux + n.uy * L.p.uy) >> 14 < 15600;      /* (a turn of more than 18 degrees) */
        draw(&L.p, n.cap);
    }
    L.p = n;
    L.pend = true;
    L.ix = x; L.iy = y;
}
static void disc(int x, int y, int half)
{
    int R = half + 192;
    for(int r = (y - R + 255) >> 8; r <= (y + R) >> 8; r++) for(int c = (x - R + 255) >> 8; c <= (x + R) >> 8; c++)
        if(r >= 0 && r < L.h && c >= 0 && c < L.w) put(c, r, near_side(ln_area[0], half - root((c * 256 - x) * (c * 256 - x) + (r * 256 - y) * (r * 256 - y))));
}
/* from the pen to (x, y), 256ths: in dashes or dots when the style has them */
static void along(int x, int y)
{
    if(!L.gap) { go(x, y); return; }
    int x0 = L.dot ? L.p.x0 : L.ix, y0 = L.dot ? L.p.y0 : L.iy, dx = x - x0, dy = y - y0;
    int len = abs(dx) < 23000 && abs(dy) < 23000 ? root(dx * dx + dy * dy) : root((dx >> 3) * (dx >> 3) + (dy >> 3) * (dy >> 3)) * 8;
    if(len < 24) return;
    int all = L.on + L.gap;
    for(int s = 0; s < len; ) {
        int to = L.phase < L.on ? L.on : all, n = to - L.phase;
        bool on = L.phase < L.on;
        if(n > len - s) n = len - s;
        s += n;
        int X = x0 + (int)((int64_t)dx * s / len), Y = y0 + (int)((int64_t)dy * s / len);
        if(on) go(X, Y);
        L.phase += n;
        if(L.phase >= all) {
            L.phase = 0;
            if(L.dot) disc(X, Y, L.dot);
        }
        if(!L.dot && !on) { flush(); L.ix = X; L.iy = Y; }
    }
    if(L.dot) { L.p.x0 = x; L.p.y0 = y; }
    else if(L.phase >= L.on) flush();
}
static void pen(int x, int y)
{
    L.ix = x - L.x0 * 256; L.iy = y - L.y0 * 256;
    if(L.dot) { L.p.x0 = L.ix; L.p.y0 = L.iy; }
}

/* floor(v * 256 + .5), to +-30000 (no number at all: far away). V200EQFAST: from the number's own bits, a tenth of the time */
int ln_256(double v)
{
    union { double d; uint64_t u; } a = { .d = v };
    int e = (int)(a.u >> 52) & 2047, far = 30000 * 256;
    bool minus = a.u >> 63;
    if(e >= 1023 + 15) return !minus && e < 2047 ? far : e == 2047 && !minus && !(a.u << 12) ? far : -far;
    if(e < 1023 - 11) return 0;
    uint64_t m = (a.u & 0xfffffffffffffull) | 0x10000000000000ull;
    int sh = 52 + 1023 - 9 - e;                 /* to 512ths */
    int n = (int)(m >> sh);
    if(minus) n = -n - ((m & ((1ull << sh) - 1)) != 0);
    n = (n + 1) >> 1;
    return n > far ? far : n < -far ? -far : n;
}
void ln_lift(void) { flush(); L.have = false; }
static bool near_box(int x, int y)
{
    return x >= (L.x0 - 12) * 256 && x <= (L.x0 + L.w + 11) * 256 && y >= (L.y0 - 12) * 256 && y <= (L.y0 + L.h + 11) * 256;
}
void ln_move8(int x, int y)
{
    if(L.have && abs(x - L.x) + abs(y - L.y) < 3) return;       /* (it is there: the line goes on) */
    flush();
    L.x = x; L.y = y;
    L.have = true;
    if(near_box(x, y)) pen(x, y);
}
void ln_to8(int x, int y)
{
    if(!L.have) { ln_move8(x, y); return; }
    int lx = L.x, ly = L.y;
    bool in0 = near_box(lx, ly), in1 = near_box(x, y);
    L.x = x; L.y = y;
    if(in0 && in1) { along(x - L.x0 * 256, y - L.y0 * 256); return; }
    /* only the part of it by the box: k 65536ths of the way */
    int const d[2] = { x - lx, y - ly }, at[2] = { lx, ly };
    int const lo[2] = { (L.x0 - 12) * 256, (L.y0 - 12) * 256 }, hi[2] = { (L.x0 + L.w + 11) * 256, (L.y0 + L.h + 11) * 256 };
    int k0 = 0, k1 = 65536;
    for(int i = 0; i < 2; i++) {
        if(!d[i]) { if(at[i] < lo[i] || at[i] > hi[i]) return; continue; }
        int a = (int)((int64_t)(lo[i] - at[i]) * 65536 / d[i]), b = (int)((int64_t)(hi[i] - at[i]) * 65536 / d[i]);
        if(a > b) { int t = a; a = b; b = t; }
        if(a > k0) k0 = a;
        if(b < k1) k1 = b;
    }
    if(k0 < k1) {
        if(!in0) { flush(); pen(lx + (int)((int64_t)d[0] * k0 >> 16), ly + (int)((int64_t)d[1] * k0 >> 16)); }
        along(lx + (int)((int64_t)d[0] * k1 >> 16) - L.x0 * 256, ly + (int)((int64_t)d[1] * k1 >> 16) - L.y0 * 256);
    }
    else if(in1) { flush(); pen(x, y); }    /* (it only touches the box's edge: the next one starts there, not at the last pen's place) */
    if(!in1) flush();
}
void ln_move(double x, double y) { ln_move8(ln_256(x), ln_256(y)); }
void ln_to(double x, double y) { ln_to8(ln_256(x), ln_256(y)); }
void ln_dot(double x, double y)
{
    int X = ln_256(x), Y = ln_256(y);
    if(near_box(X, Y)) disc(X - L.x0 * 256, Y - L.y0 * 256, L.dot ? L.dot : L.half);
}

__attribute__((optimize("O2")))
void ln_end(void)
{
    flush();
    int fx = L.raw ? 0 : FR_X, fy = L.raw ? 0 : FR_Y;
    for(int y = 0; y < L.h; y++) {
        int l = L.l[y], r = L.r[y];
        uint8_t const *v = L.cov + y * L.w;
        uint16_t *to = L.to + DWIDTH * (fy + L.y0 + y) + fx + L.x0;
        for(int x = l; x <= r; x++) {
            int k = v[x];
            if(!k) {                    /* (a steep curve's row is mostly empty: four at a time) */
                if(!((uintptr_t)(v + x) & 3)) while(x + 4 <= r && !*(uint32_t const *)(void const *)(v + x)) x += 4;
                if(!v[x]) continue;
                k = v[x];
            }
            k = (k + 4) >> 3;
            if(k >= 31) to[x] = L.c;
            else if(k) to[x] = L.raw ? theme_mix32(L.c, to[x], k) : theme_blend(L.c, to[x], k);
        }
    }
    if(!L.keep) free(L.cov);
    L.cov = NULL;
}

/* V200EQFAST: the drawn line moved with the plot: its covers are kept (ln_end_keep, the caller frees them) and, a box as large
   begun, put back dx, dy pixels further left and up (ln_from); what is drawn then joins them */
void *ln_end_keep(void)
{
    void *cov = L.cov;
    bool keep = cov && !L.raw;
    if(keep) L.keep = true;
    ln_end();
    return keep ? cov : NULL;
}
void ln_from(void const *kept, int dx, int dy)
{
    int area = (L.w * L.h + 3) & ~3;
    uint8_t const *cov = kept;
    int16_t const *l = (int16_t const *)(void const *)(cov + area), *r = l + L.h;
    for(int y = 0; y < L.h; y++) {
        int from = y + dy;
        if(from < 0 || from >= L.h || r[from] < 0) continue;
        int a = l[from] - dx, b = r[from] - dx;
        if(a < 0) a = 0;
        if(b > L.w - 1) b = L.w - 1;
        if(a > b) continue;
        memcpy(L.cov + y * L.w + a, cov + from * L.w + a + dx, b - a + 1);
        L.l[y] = a; L.r[y] = b;
    }
}

/* a path that needs only the part of the box round (x0, y0) to (x1, y1) */
static bool begin_in(int const b[4], double x0, double y0, double x1, double y1, uint16_t c, int style)
{
    if(!ln_smooth()) return false;
    double q[4] = { fmin(x0, x1) - 5, fmin(y0, y1) - 5, fmax(x0, x1) + 5, fmax(y0, y1) + 5 };
    int k[4];
    for(int i = 0; i < 4; i++) k[i] = i < 2 ? (q[i] > b[i] ? (int)q[i] : b[i]) : q[i] < b[i] ? (int)q[i] : b[i];
    if(k[0] > k[2] || k[1] > k[3]) { k[0] = k[2] = b[0]; k[1] = k[3] = b[1]; }         /* (nothing of it shows) */
    return ln_begin(k[0], k[1], k[2], k[3], c, style);
}
bool ln_line(int const b[4], double x0, double y0, double x1, double y1, uint16_t c, int style)
{
    /* level or upright: on whole pixels, as the grid's lines */
    if(fabs(x1 - x0) < .02) x0 = x1 = floor(x0 + .5);
    if(fabs(y1 - y0) < .02) y0 = y1 = floor(y0 + .5);
    if(!begin_in(b, x0, y0, x1, y1, c, style)) return false;
    ln_move(x0, y0); ln_to(x1, y1);
    ln_end();
    return true;
}
bool ln_disc(int const b[4], double cx, double cy, double r, uint16_t c)
{
    if(!begin_in(b, cx - r, cy - r, cx + r, cy + r, c, GT_NORMAL)) return false;
    L.half = (int)(r * 256);
    ln_dot(cx, cy);
    ln_end();
    return true;
}
void ln_arc_to(double cx, double cy, double r, double a0, double a1)
{
    /* pieces that leave the circle by a 20th of a pixel at most, turned from one to the next */
    double st = r > 2 ? acos(1 - .05 / r) * 2 : .3;
    double m = fabs(a1 - a0) / st;
    int n = m < 1999 ? (int)m + 1 : 2000;
    double s = (a1 - a0) / n, cs = cos(s), sn = sin(s), x = r * cos(a0), y = r * sin(a0);
    ln_to(cx + x, cy - y);
    for(int i = 0; i < n; i++) {
        double t = x * cs - y * sn;
        y = x * sn + y * cs; x = t;
        ln_to(cx + x, cy - y);
    }
}
bool ln_arc(int const b[4], double cx, double cy, double r, double a0, double a1, uint16_t c, int style)
{
    if(!begin_in(b, cx - r, cy - r, cx + r, cy + r, c, style)) return false;
    ln_arc_to(cx, cy, r, a0, a1);
    ln_end();
    return true;
}
