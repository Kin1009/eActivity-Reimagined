/* V200ANIM: fxdraw.h. Each pixel is a copy, or a shift and a mask, two at a time: a frame has 16 ms (offfx.c). */
#include "fxdraw.h"
#include <string.h>

#define W FX_W
#define H FX_H
#define CX (W / 2)
#define CY (H / 2)

static fx_mem_t *m;
static int fx, now;                     /* the effect, its moment in ms */
static int lv, hh, half, seed;          /* Fade's level; CRT's half height and half length; Glitch's seed */

/* CRT: the picture closes to a line, the line to a dot */
#define CRT_SQUASH 150
#define CRT_LINE   30
#define CRT_SHRINK 110
#define CRT_DOT    50
#define SLATS      8                    /* Shutter */
#define SLAT_H     (H / SLATS)
#define RINGS      8
#define RING_W     29                   /* (8 x 29 = 232: past the panel's corners, 228) */

int fx_ms(int e)
{
    static int16_t const ms[FX_COUNT] = { CRT_SQUASH + CRT_LINE + CRT_SHRINK + CRT_DOT, 256, 336, 432, 320, 368 };
    return ms[e >= 0 && e < FX_COUNT ? e : 0];
}

static int isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 16;
    while(b > v) b >>= 2;
    for(; b; b >>= 2) {
        if(v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return (int)r;
}

static uint32_t rnd_at;
static int rnd(void) { rnd_at = rnd_at * 1103515245u + 12345u; return rnd_at >> 16 & 0x7fff; }

void fx_start(int e, fx_mem_t *mem)
{
    m = mem;
    fx = e;
    rnd_at = 20261222;
    if(fx == FX_DISSOLVE) {
        /* neighbours let go at about the same time: a random walk */
        int v = 20;
        for(int c = 0; c < FX_COLS; c++) {
            v += rnd() % 15 - 7;
            if(v < 0) v = -v;
            if(v > 63) v = 126 - v;
            m->late[c] = (uint8_t)v;
        }
        for(int i = 0; i < 256; i++) m->rnd[i] = (uint8_t)(rnd() >> 3);
    }
    if(fx == FX_RINGS) {
        for(int i = 0; i < 1024; i++) m->root[i] = (uint8_t)isqrt(i);
        for(int i = 0; i < FX_ROOTS; i++) m->root[1024 + i] = (uint8_t)isqrt(i * 16);
    }
    fx_at(0);
}

/* Q8, 0 to 256: how far from t0 to t0 + len */
static int part(int t, int t0, int len) { return t <= t0 ? 0 : t >= t0 + len ? 256 : (t - t0) * 256 / len; }

void fx_at(int ms)
{
    int end = fx_ms(fx), u = part(ms, 0, end);
    now = ms > end ? end : ms;
    switch(fx) {
    case FX_FADE:
        lv = 16 - (now * 16 + end / 2) / end;
        break;
    case FX_CRT: {
        int a = part(ms, 0, CRT_SQUASH), b = part(ms, CRT_SQUASH + CRT_LINE, CRT_SHRINK);
        hh = CY - (CY * a >> 8) * a / 256;              /* faster and faster */
        half = CX + 8 - ((CX + 8) * b >> 8) * b / 256;
        break;
    }
    case FX_DISSOLVE:
        for(int c = 0; c < FX_COLS; c++) {
            int t = u * 5 / 4 - m->late[c];             /* 0 to 256 and more */
            m->fall[c] = (int16_t)(t <= 0 ? 0 : t * t / 340 + t / 24);
        }
        lv = u < 48 ? 0 : (u - 48) * 256 / 204;         /* (blocks in 256 that are gone) */
        if(lv > 256) lv = 256;
        break;
    case FX_GLITCH:
        /* a new picture every 32 ms: bands thrown sideways, more and more of them black */
        if(now >= end) { lv = 256; break; }
        lv = 0;
        if(now / 32 == seed && ms) break;
        seed = now / 32;
        rnd_at = 77 + seed * 7919;
        for(int y = 0; y < H; ) {
            int n = 4 + rnd() % 26, d = 0, k = 0, r = rnd() & 255;
            if(ms) {
                if(r < 40 + u) d = rnd() % (8 + u / 4) - (4 + u / 8);
                if((rnd() & 255) < 60 + u / 2) k = 1;           /* its colours apart */
                if((rnd() & 255) < (u > 60 ? (u - 60) * 5 / 4 : 0)) k = 2;         /* black */
            }
            for(; n > 0 && y < H; n--, y++) { m->shift[y] = (int8_t)(d & ~1); m->how[y] = (uint8_t)k; }
        }
        break;
    case FX_RINGS:
        for(int i = 0; i < RINGS; i++) {
            /* the outer rings first */
            int p = part(u, (RINGS - 1 - i) * 18, 256 - (RINGS - 1) * 18);
            m->r0[i] = (int16_t)(i * RING_W);
            m->r1[i] = (int16_t)(i * RING_W + RING_W - ((RING_W * p + 128) >> 8));
        }
        break;
    }
}

void fx_lit(int *y0, int *y1)
{
    *y0 = 0; *y1 = H;
    if(now >= fx_ms(fx)) *y1 = 0;
    else if(fx == FX_CRT) {
        int r = hh + 3;
        if(now >= CRT_SQUASH) r = 5;
        if(r < CY) { *y0 = CY - r; *y1 = CY + r; }
    }
    else if(fx == FX_RINGS) {
        int r = 0;
        for(int i = 0; i < RINGS; i++) if(m->r1[i] > m->r0[i]) r = m->r1[i];
        if(r < CY) { *y0 = CY - r; *y1 = CY + r; }
    }
}

/* level l of 16: every channel times l, rounded up or down by a fine 2 x 2 pattern: cut off instead, the dark parts of a
   theme came apart into green and red bands. A run of one colour is worked out once */
#define SPREAD(v) (((v) | (v) << 16) & 0x07e0f81fu)
#define ONES 0x00200801u
__attribute__((optimize("O2")))
static void dim_row(uint16_t *o, uint16_t const *s, int l, int y)
{
    uint32_t const b0 = ONES * (y & 1 ? 14 : 2), b1 = ONES * (y & 1 ? 6 : 10);
    uint32_t *d = (uint32_t *)o, last = 0, t = 0, last2 = 0, t2 = 0;     /* (two: a fine pattern has two pairs in turn) */
    uint32_t const *p = (uint32_t const *)s;
    for(int n = W / 2; n > 0; n--) {
        uint32_t v = *p++;
        if(v == last) {}
        else if(v == last2) { uint32_t q = last, u = t; last = v; t = t2; last2 = q; t2 = u; }
        else {
            last2 = last; t2 = t;
            last = v;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            uint32_t a = v >> 16, b = v & 0xffff;
#else
            uint32_t b = v >> 16, a = v & 0xffff;
#endif
            a = a ? ((SPREAD(a) * l + b0) >> 4) & 0x07e0f81fu : 0;
            b = b ? ((SPREAD(b) * l + b1) >> 4) & 0x07e0f81fu : 0;
            a = (a | a >> 16) & 0xffff; b = (b | b >> 16) & 0xffff;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            t = a << 16 | b;
#else
            t = b << 16 | a;
#endif
        }
        *d++ = t;
    }
}

/* half the width of a circle of radius r, dy rows from its middle */
static inline int circle(int r, int dy)
{
    int v = r * r - dy * dy;
    return v <= 0 ? 0 : v < 1024 ? m->root[v] : m->root[1024 + (v >> 4)];
}

static void black(uint16_t *o) { memset(o, 0, W * 2); }

static void crt_row(int y, uint16_t *o, fx_src_t src)
{
    int dy = y < CY ? CY - 1 - y : y - CY;      /* 0 at the middle */
    if(now < CRT_SQUASH && dy < hh) {
        int sy = dy * CY / hh;
        memcpy(o, src(y < CY ? CY - 1 - sy : CY + sy), W * 2);
        return;
    }
    black(o);
    int open = now < CRT_SQUASH ? hh : 0;
    dy -= open;
    if(dy > 3) return;
    /* the bright edge, then the line, then the dot */
    static uint16_t const glow[4] = { 0xffff, 0xad7f, 0x3a13, 0x10a6 };
    int h = now < CRT_SQUASH ? W : half, t = part(now, CRT_SQUASH + CRT_LINE + CRT_SHRINK, CRT_DOT);
    if(now < CRT_SQUASH / 2 && open) {
        if(dy > 1) return;
        dy += 2;                                /* (dim until it is nearly closed) */
    }
    if(h < 4) h = 4 - t / 80;
    h -= dy;
    dy += t / 90;
    if(dy > 3) return;
    for(int x = CX - h < 0 ? 0 : CX - h; x < CX + h && x < W; x++) o[x] = glow[dy];
}

static void shutter_row(int y, uint16_t *o, fx_src_t src)
{
    int s = y / SLAT_H, at = y - s * SLAT_H, u = part(now, 0, fx_ms(FX_SHUTTER));
    int p = part(u, s * 10, 256 - (SLATS - 1) * 10);
    int h = SLAT_H - (SLAT_H * p >> 8) * p / 256;       /* what is left of the slat */
    int t = (SLAT_H - h) / 2;
    at -= t;
    if(at < 0 || at >= h || h < 2) { black(o); return; }
    memcpy(o, src(s * SLAT_H + at * SLAT_H / h), W * 2);
    if(p && (at == 0 || at == h - 1)) {                 /* light on its edges as it turns */
        uint32_t *q = (uint32_t *)o;
        for(int i = 0; i < W / 2; i++) q[i] |= 0x52aa52aau;
    }
}

__attribute__((optimize("O2")))
static void dissolve_row(int y, uint16_t *o, fx_src_t src, bool whole)
{
    /* (src gives one row at a time, or, in CG100+, rows of one whole picture: then a column's own row) */
    uint32_t *d = (uint32_t *)o;
    uint32_t const *s0 = (uint32_t const *)src(whole ? 0 : y);
    for(int c = 0; c < FX_COLS; c++, d += 2) {
        int r = y - m->fall[c];
        if(r < 0 || m->rnd[(c * 37 + (r >> 2) * 101) & 255] < lv) { d[0] = d[1] = 0; continue; }
        uint32_t const *s = s0 + (whole ? r * (W / 2) : 0) + c * 2;
        d[0] = s[0]; d[1] = s[1];
    }
}

static void glitch_row(int y, uint16_t *o, fx_src_t src)
{
    if(m->how[y] == 2 || lv == 256) { black(o); return; }
    int d = m->shift[y];
    uint16_t const *s = src(y);
    int l = d > 0 ? d : 0, r = d < 0 ? W + d : W;       /* [l, r) of the row is the picture, moved by d */
    if(l) memset(o, 0, l * 2);
    if(r < W) memset(o + r, 0, (W - r) * 2);
    if(m->how[y] == 0) { memcpy(o + l, s + l - d, (r - l) * 2); return; }
    /* its red a little to the left, its blue to the right */
    for(int x = l; x < r; x++) {
        int a = x - d;
        uint16_t c = s[a] & 0x07e0;
        if(a + 4 < W) c |= s[a + 4] & 0xf800;
        if(a >= 4) c |= s[a - 4] & 0x001f;
        o[x] = c;
    }
}

static void rings_row(int y, uint16_t *o, fx_src_t src)
{
    int dy = y < CY ? CY - 1 - y : y - CY;
    uint16_t const *s = NULL;
    black(o);
    for(int i = RINGS - 1; i >= 0; i--) {
        int b = m->r1[i], a = m->r0[i];
        if(b <= a) continue;
        if(b <= dy) break;
        int xb = circle(b, dy), xa = circle(a, dy);
        if(xb > CX) xb = CX;
        if(xb <= xa) continue;
        if(!s) s = src(y);
        memcpy(o + CX - xb, s + CX - xb, (xb - xa) * 2);
        memcpy(o + CX + xa, s + CX + xa, (xb - xa) * 2);
        if(now && xb < CX) {                            /* light on its edge */
            int w = xb - xa < 2 ? xb - xa : 2;
            for(int k = 0; k < w; k++) { o[CX - xb + k] |= 0x52aa; o[CX + xb - 1 - k] |= 0x52aa; }
        }
    }
}

bool fx_whole;                          /* fxdraw.h: src's rows are one after the other in memory (Dissolve) */
void fx_row(int y, uint16_t *o, fx_src_t src)
{
    if(now >= fx_ms(fx)) { black(o); return; }
    switch(fx) {
    case FX_FADE:
        if(lv <= 0) black(o);
        else if(lv >= 16) memcpy(o, src(y), W * 2);
        else dim_row(o, src(y), lv, y);
        break;
    case FX_SHUTTER:  shutter_row(y, o, src); break;
    case FX_DISSOLVE: dissolve_row(y, o, src, fx_whole); break;
    case FX_GLITCH:   glitch_row(y, o, src); break;
    case FX_RINGS:    rings_row(y, o, src); break;
    default:          crt_row(y, o, src);
    }
}

bool fx_covers(int y)
{
    if(now >= fx_ms(fx)) return true;
    if(fx == FX_CRT) return now >= CRT_SQUASH || (y < CY ? CY - 1 - y : y - CY) >= hh;
    if(fx != FX_SHUTTER) return false;
    int s = y / SLAT_H, p = part(part(now, 0, fx_ms(FX_SHUTTER)), s * 10, 256 - (SLATS - 1) * 10);
    int h = SLAT_H - (SLAT_H * p >> 8) * p / 256, at = y - s * SLAT_H - (SLAT_H - h) / 2;
    return p && (at <= 0 || at >= h - 1 || h < 2);
}
