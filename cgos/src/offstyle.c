/* V200ANIM: offstyle.h. The pictures are drawn a few rows a step while the calculator waits (offfx.c). */
#include "os.h"
#include "settings.h"
#include "theme.h"
#include "boot.h"
#include "owner.h"
#include "offstyle.h"
#include "osfont.h"
#include <stdlib.h>
#include <string.h>

#define W DWIDTH
#define H DHEIGHT
#define ROWS 4                          /* a step */
int file_read(char const *name, void *buf, int max);
int file_size(char const *name);

static uint8_t const bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
typedef struct { int r, g, b; } rgb_t;  /* 0 to 255 */
static rgb_t rgb(uint16_t c) { return (rgb_t){ (c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31 }; }
static rgb_t mix(rgb_t a, rgb_t b, int k)       /* k of 256 of b */
{
    if(k < 0) k = 0;
    if(k > 256) k = 256;
    return (rgb_t){ a.r + ((b.r - a.r) * k >> 8), a.g + ((b.g - a.g) * k >> 8), a.b + ((b.b - a.b) * k >> 8) };
}
static uint16_t dither(rgb_t c, int x, int y)
{
    int d = bayer[y & 3][x & 3], r = c.r * 2 + d, g = c.g * 4 + d, b = c.b * 2 + d;     /* 16 to a step of the panel's */
    r >>= 4; g >>= 4; b >>= 4;
    return (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
}
static int root(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while(b > v) b >>= 2;
    for(; b; b >>= 2) {
        if(v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return (int)r;
}

/* ---- Theme: a low sun over water, in the theme's own colours */
#define SUN_X 198
#define SUN_Y 118
#define SUN_R 46
#define HORIZON 142
static void theme_row_at(uint16_t *o, int y)
{
    palette_t const *p = theme_pal(theme_cur);
    rgb_t bg = rgb(p->bg), hot = rgb(p->accent), lit = rgb(theme_cur ? p->sel : p->hi), sky, sun;
    bool light = bg.r + bg.g + bg.b > 384;
    if(y < HORIZON) sky = mix(bg, lit, y * y * (light ? 90 : 110) / (HORIZON * HORIZON));
    else {
        rgb_t deep = light ? mix(bg, lit, 90) : mix(bg, (rgb_t){ 0, 0, 0 }, 90);
        sky = mix(mix(bg, lit, light ? 130 : 70), deep, (y - HORIZON) * 256 / (H - HORIZON));
    }
    sun = mix(hot, lit, (y - SUN_Y + SUN_R) * 150 / (2 * SUN_R));
    /* V200PRIDE: a flag's theme: the sun is the flag, what is on the water its mirror image */
    int top = SUN_Y - SUN_R, f = theme_flag(theme_cur, (y < HORIZON ? y : 2 * HORIZON - y) - top, HORIZON - top);
    if(f >= 0) sun = rgb((uint16_t)f);
    int d = y - HORIZON, ds = y - SUN_Y;
    /* the slits across its lower half, wider towards the water */
    bool slit = y < HORIZON && ds > 2 && (ds - 2) % 8 < 1 + ds / 9;
    /* its light on the water: short lines, narrower and fainter as they come nearer */
    int rw = 0, ra = 0;
    if(d >= 3 && (d - 3) % 7 < 3) {
        int k = (d - 3) / 7;
        static int8_t const wob[12] = { 0, 5, -4, 7, -6, 3, -3, 5, -5, 2, 0, 0 };
        rw = k < 11 ? SUN_R - 4 * k + wob[k] : 0;
        ra = 200 - k * 16;
    }
    for(int x = 0; x < W; x++) {
        rgb_t c = sky;
        int dx = x - SUN_X, ax = dx < 0 ? -dx : dx;
        if(y < HORIZON && ax < 2 * SUN_R + 30) {
            int r = root((uint32_t)(dx * dx + ds * ds) << 8);       /* Q4 */
            int in = SUN_R * 16 + 8 - r;                            /* how far inside its edge */
            if(in >= 16 && !slit) c = sun;
            else {
                int out = r - SUN_R * 16, far = 76 * 16;
                if(out < 0) out = 0;
                if(out < far) { int g = (far - out) * 256 / far; c = mix(c, hot, (g * g >> 8) * (light ? 40 : 60) >> 8); }
                if(in > 0 && !slit) c = mix(c, sun, in * 16);
            }
        }
        else if(ax < rw + 6) c = mix(c, sun, ax < rw ? ra : ra * (rw + 6 - ax) / 6);
        if(y == HORIZON) c = mix(c, hot, 90 - ax / 4);
        o[x] = dither(c, x, y);
    }
}

/* ---- Minimal: a small power sign, on black */
static void minimal_row_at(uint16_t *o, int y)
{
    enum { R = 21 * 16, T = 22 };       /* its radius, half its stroke, Q4 */
    int dy = y * 16 + 8 - (H / 2 + 1) * 16;
    if(dy < -40 * 16 || dy > 30 * 16) return;
    for(int x = W / 2 - 30; x < W / 2 + 30; x++) {
        int dx = x * 16 + 8 - W / 2 * 16, ax = dx < 0 ? -dx : dx;
        int r = root((uint32_t)(dx * dx + dy * dy)), e = r - R;
        int k = T + 8 - (e < 0 ? -e : e);                   /* the ring ... */
        if(dy < 0) { int gap = ax * 2 + dy + 60; if(gap < k) k = gap; }     /* ... open at the top */
        int s = T + 8 - ax, t = dy < -28 * 16 + 8 ? dy + 28 * 16 + 8 : 16, b = -4 * 16 - dy;    /* the stem */
        if(t < s) s = t;
        if(b < s) s = b;
        if(s > k) k = s;
        if(k <= 0) continue;
        if(k > 16) k = 16;
        o[x] = dither((rgb_t){ 13 * k, 13 * k, 14 * k }, x, y);
    }
}

/* ---- Name: the User Name, large, in CASIO's maths font: four times as large with its corners rounded, then made smaller to fit, in greys */
#define NF_X 4
#define NF_H (VI_ROWS * NF_X)
#define NF_BASE ((VI_UP + 20) * NF_X)   /* rows above the line they stand on */
static struct { uint8_t *px; int w, h, y; } line[2];    /* a line, 0 to 255 */

static void name_free(void) { for(int i = 0; i < 2; i++) { free(line[i].px); line[i].px = NULL; } }
/* the picture at p (w x h, from the top left of rows of `row` bytes) twice as large in its place: a corner between two alike neighbours is cut */
static void name_twice(uint8_t *p, int row, int w, int h)
{
    for(int y = h - 1; y >= 0; y--) for(int x = w - 1; x >= 0; x--) {      /* (from the end: what is still to be read isn't written over but for its own) */
        uint8_t *o = p + 2 * y * row + 2 * x;
        o[0] = o[1] = o[row] = o[row + 1] = p[y * row + x];
    }
}
static void name_round(uint8_t *p, int row, int w, int h)
{
    for(int y = 1; y < h - 1; y++) for(int x = 1; x < w - 1; x++) {
        uint8_t *o = p + 2 * y * row + 2 * x;
        /* (its neighbours, each at the pixel furthest from this one: those are never changed before they are read) */
        int const e = o[0] & 1, up = o[-2 * row] & 1, dn = o[2 * row] & 1, lf = o[-2] & 1, rt = o[2] & 1;
        if(up == dn || lf == rt) continue;
        int const v[4] = { up == lf ? up : e, up == rt ? up : e, dn == lf ? dn : e, dn == rt ? dn : e };
        for(int k = 0; k < 4; k++) o[(k >> 1) * row + (k & 1)] |= (uint8_t)(v[k] << 1);
        o[0] |= 4;
    }
    for(int y = 0; y < h; y++) for(int x = 0; x < w; x++) {
        uint8_t *o = p + 2 * y * row + 2 * x;
        if(o[0] & 4) for(int k = 0; k < 4; k++) { uint8_t *v = o + (k >> 1) * row + (k & 1); *v = *v >> 1 & 1; }
    }
}
static void name_line(int i, char const *t, int most, int size)
{
    uint32_t r[VI_ROWS];
    int w = 0, len, got;
    for(char const *s = t; *s; s += len) w += os_large_rows(s, &len, r) + 2;
    if(!w) return;
    int const row = NF_X * (w + 2);
    int q = size * 35 / (19 * NF_X);                                        /* Q8; (a capital is 19 rows; at size 256 it is 35) */
    if(row * q > most * 256) q = most * 256 / row;
    uint8_t *big = calloc(row, NF_H);
    int ow = (row * q >> 8) + 2, oh = (NF_H * q >> 8) + 1;
    uint8_t *out = calloc(ow, oh);
    if(!big || !out) { free(big); free(out); return; }
    int x0 = 1;
    for(char const *s = t; *s; s += len, x0 += got + 2) {
        got = os_large_rows(s, &len, r);
        for(int y = 0; y < VI_ROWS; y++) for(int j = 0; j < got; j++) if(r[y] << j & 0x80000000u) big[y * row + x0 + j] = 1;
    }
    for(int m = 1; m < NF_X; m *= 2) { name_twice(big, row, (w + 2) * m, VI_ROWS * m); name_round(big, row, (w + 2) * m, VI_ROWS * m); }
    for(int k = 0; k < row * NF_H; k++) big[k] = big[k] ? 255 : 0;
    /* each small pixel: what it covers of the large ones */
    for(int y = 0; y < oh; y++) for(int x = 0; x < ow; x++) {
        int y0 = y * 65536 / q, y1 = (y + 1) * 65536 / q, x0 = x * 65536 / q, x1 = (x + 1) * 65536 / q, s = 0, a = 0;   /* Q8 */
        for(int v = y0 >> 8; v << 8 < y1 && v < NF_H; v++) {
            int hy = (y1 < (v + 1) << 8 ? y1 : (v + 1) << 8) - (y0 > v << 8 ? y0 : v << 8);
            for(int u = x0 >> 8; u << 8 < x1; u++) {
                int hx = (x1 < (u + 1) << 8 ? x1 : (u + 1) << 8) - (x0 > u << 8 ? x0 : u << 8), k = hx * hy >> 6;
                a += k;
                if(u < row) s += k * big[v * row + u];
            }
        }
        out[y * ow + x] = (uint8_t)(a ? s / a : 0);
    }
    free(big);
    line[i].px = out; line[i].w = ow; line[i].h = oh;
    line[i].y = NF_BASE * q >> 8;       /* (for now: its base) */
}
static void name_begin(void)
{
    char t[2][OWNER_MAX];
    name_free();
    owner_read(t[0], t[1]);
    if(!t[0][0]) { memcpy(t[0], t[1], sizeof t[0]); t[1][0] = 0; }
    name_line(0, t[0], W - 48, 256);
    name_line(1, t[1], W - 120, 96);
    line[0].y = (line[1].px ? 112 : 120) - line[0].y;
    line[1].y = 164 - line[1].y;
}
static void name_row_at(uint16_t *o, int y)
{
    palette_t const *p = theme_pal(theme_cur);
    rgb_t ink = theme_cur && !theme_dark(theme_cur) ? (rgb_t){ 255, 255, 255 } : theme_cur ? rgb(p->ink) : (rgb_t){ 255, 255, 255 };
    for(int i = 0; i < 2; i++) {
        int r = y - line[i].y, x0 = (W - line[i].w) / 2;
        if(!line[i].px || r < 0 || r >= line[i].h) continue;
        rgb_t c = i ? mix((rgb_t){ 0, 0, 0 }, ink, 150) : ink;
        for(int x = 0; x < line[i].w; x++) {
            int v = line[i].px[r * line[i].w + x];
            if(v) o[x0 + x] = dither(mix((rgb_t){ 0, 0, 0 }, c, v + 1), x0 + x, y);
        }
    }
    /* a short line in the theme's colour between them, or under it */
    int ry = 134;
    if(y >= ry && y < ry + 3) for(int x = W / 2 - 24; x < W / 2 + 24; x++) o[x] = theme_cur ? p->accent : 0x4c9f;
}

/* ---- Your Own: a file made by tools/mkanim.py. All numbers big-endian:
     "CGAN", u8 1, u8 0, u16 width, u16 height, u16 frames, u16 ms a frame, u16 0, u32 bytes in all
     then each frame: u32 its bytes, and words: 2 bits what (0 pixels as they are, 1 one colour, 2 as the frame before)
     and 14 bits how many pixels, then the pixels or the colour; in all width x height of them.
   It is looked at from end to end before it is used: afterwards the drawing trusts it. */
#define OWN_HEAD 20
static int be16(uint8_t const *p) { return p[0] << 8 | p[1]; }
static uint32_t be32(uint8_t const *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

int own_check(uint8_t const *d, int n)
{
    if(n > OWN_MAX) return 3;
    if(n < OWN_HEAD || memcmp(d, "CGAN", 4) || d[4] != 1 || be32(d + 16) != (uint32_t)n) return 2;
    int w = be16(d + 6), h = be16(d + 8), frames = be16(d + 10), per = be16(d + 12), at = OWN_HEAD;
    if(w < 1 || h < 1 || !frames || per < 10) return 2;
    if(w > W || h > H) return 3;
    if(frames * per > OWN_MS) return 4;
    for(int f = 0; f < frames; f++) {
        if(n - at < 4) return 2;
        uint32_t len = be32(d + at);
        at += 4;
        if(len & 1 || len > (uint32_t)(n - at)) return 2;
        int end = at + (int)len, left = w * h;
        while(at < end) {
            int v = be16(d + at), what = v >> 14, k = v & 0x3fff;
            at += 2;
            if(!k || k > left || what == 3) return 2;
            left -= k;
            int more = what == 0 ? 2 * k : what == 1 ? 2 : 0;
            if(more > end - at) return 2;
            at += more;
        }
        if(left) return 2;
    }
    return at == n ? 0 : 2;
}
char const *own_error(int e)
{
    static char const *const t[] = { "", "No file", "File damaged", "File too big", "Longer than 2 seconds" };
    return t[e >= 0 && e < 5 ? e : 2];
}

typedef struct { uint8_t *d; int n, w, h, frames, per, at, k; } own_t;     /* at: frame k's place in d */
static own_t own_off, own_start;
/* (also found next to the My files folder: where a file dropped on the calculator lands) */
static char const *own_where(char const *name)
{
    char const *top = strrchr(name, '\\') + 1;
    return file_size(name) <= 0 && file_size(top) > 0 ? top : name;
}
static void own_free(own_t *o) { free(o->d); memset(o, 0, sizeof *o); }
static int own_load(own_t *o, char const *name)
{
    own_free(o);
    name = own_where(name);
    int n = file_size(name), e;
    if(n <= 0) return 1;
    if(n > OWN_MAX) return 3;
    if(!(o->d = malloc(n))) return 3;
    e = file_read(name, o->d, n) == n ? own_check(o->d, n) : 2;
    if(e) { own_free(o); return e; }
    o->n = n;
    o->w = be16(o->d + 6); o->h = be16(o->d + 8); o->frames = be16(o->d + 10); o->per = be16(o->d + 12);
    o->at = OWN_HEAD;
    return 0;
}
int own_find(char const *name)
{
    own_t o = { 0 };
    int e = own_load(&o, name);
    own_free(&o);
    return e;
}
static void own_rewind(own_t *o) { o->at = OWN_HEAD; o->k = 0; }
/* the next frame into pic, over the one before */
__attribute__((optimize("O2")))
static void own_next(own_t *o, uint16_t *pic)
{
    uint8_t const *p = o->d + o->at + 4, *end = p + be32(p - 4);
    uint16_t *row = pic + (H - o->h) / 2 * W + (W - o->w) / 2, *q = row, *e = row + o->w;
    while(p < end) {
        int v = be16(p), what = v >> 14, k = v & 0x3fff;
        p += 2;
        uint16_t c = what == 1 ? (uint16_t)be16(p) : 0;
        if(what == 1) p += 2;
        while(k > 0) {
            int n = e - q < k ? (int)(e - q) : k;
            k -= n;
            if(what == 2) q += n;
            else if(what == 1) while(n-- > 0) *q++ = c;
            else for(; n > 0; n--, p += 2) *q++ = (uint16_t)be16(p);
            if(q == e) { row += W; q = row; e = row + o->w; }
        }
    }
    o->at = (int)(end - o->d);
    o->k++;
}

/* ---- what is chosen */
bool off_name_set(void)
{
    char t[2][OWNER_MAX];
    owner_read(t[0], t[1]);
    return t[0][0] || t[1][0];
}
static int8_t own_bad;                  /* 1: the file is not right: CG100+'s, until something changes */
static int name_there = -1;             /* (asked once: owner_changed asks again) */
void off_styles_changed(void) { own_bad = 0; name_there = -1; own_free(&own_off); }
int off_style(void)
{
    int s = set_v[SI_OFFANIM];
    if(s >= ST_COUNT) return ST_CG;
    if(s == ST_NAME) {
        if(name_there < 0) name_there = off_name_set();
        if(!name_there) return ST_CG;
    }
    if(s == ST_OWN && own_bad) return ST_CG;
    return s;
}
/* (Rings and Shutter need a picture that fills the panel: on a small sign in the dark they are bars and circles) */
bool off_pair(int style, int e)
{
    if(style == ST_OFF || style == ST_CASIO) return false;
    if(style == ST_MINIMAL || style == ST_NAME) return e != FX_SHUTTER;
    return true;
}
int off_fx(void)
{
    int e = set_v[SI_OFFFX];
    return e < FX_COUNT && off_pair(off_style(), e) ? e : FX_CRT;
}
uint32_t off_key(void)
{
    int s = off_style();
    return (uint32_t)(s | off_fx() << 4 | (s == ST_THEME || s == ST_NAME ? theme_cur << 8 : 0) | 1 << 24);
}

/* what the picture is made of, in a word (the OS hook's file keeps it, oshook.c): the style, the effect and the theme's
   colours, the name, the file */
static uint32_t sum(uint32_t h, void const *p, int n)
{
    for(int i = 0; i < n; i++) h = (h ^ ((uint8_t const *)p)[i]) * 0x01000193;
    return h;
}
uint32_t off_sum(void)
{
    int s = off_style();
    uint32_t h = (0x811C9DC5u ^ (uint32_t)(s | off_fx() << 4)) * 0x01000193;
    if(s == ST_THEME || s == ST_NAME) {
        palette_t const *p = theme_pal(theme_cur);      /* (the colours the two pictures use) */
        uint16_t const c[5] = { p->bg, p->ink, p->sel, p->hi, p->accent };
        h = sum(h ^ (uint32_t)theme_cur, c, sizeof c);
    }
    if(s == ST_CG || s == ST_NAME) {
        char t[2][OWNER_MAX];
        memset(t, 0, sizeof t);
        owner_read(t[0], t[1]);
        for(int i = 0; i < 2; i++) h = sum(h, t[i], (int)strlen(t[i]) + 1);
    }
    if(s == ST_OWN) {
        /* (its size and its start: a file is not read whole at every start for this) */
        uint8_t b[1024];
        char const *name = own_where(OWN_OFF);
        int n = file_size(name), k = file_read(name, b, sizeof b);
        h = sum(h ^ (uint32_t)n, b, k > 0 ? k : 0);
    }
    return h;
}

static void clear_rows(uint16_t *o, int y) { memset(o + y * W, 0, W * 2); }
bool still_step(int style, uint16_t *pic, int step)
{
    if(style == ST_CG) return boot_still_step(pic, step);
    if(step == 0 && style == ST_NAME) { name_begin(); return true; }
    if(style == ST_NAME) step--;
    int y0 = step * ROWS;
    if(y0 >= H) { if(style == ST_NAME) name_free(); return false; }
    for(int y = y0; y < y0 + ROWS; y++) {
        uint16_t *o = pic + y * W;
        clear_rows(pic, y);
        if(style == ST_THEME) theme_row_at(o, y);
        else if(style == ST_MINIMAL) minimal_row_at(o, y);
        else if(style == ST_NAME) name_row_at(o, y);
    }
    return true;
}

/* ---- as an effect of offfx.c: the picture (or the file's frames), then the effect */
#ifdef M2_HOST
static uint16_t *cached(uint16_t const *p) { return (uint16_t *)p; }
static void uncache(uint16_t const *p) { (void)p; }
#else
static uint16_t *cached(uint16_t const *p) { return (uint16_t *)(((uint32_t)p & 0x1fffffff) | 0x80000000); }
/* what the cache still has of a frame written past it: dropped */
static void uncache(uint16_t const *p)
{
    uint32_t a = (uint32_t)cached(p);
    for(uint32_t l = a; l < a + W * H * 2; l += 32) __asm__ volatile("ocbp @%0" :: "r"(l) : "memory");
}
#endif

static uint16_t const *pic;             /* what goes to black */
static uint16_t const *pic_row(int y) { return pic + y * W; }
static fx_mem_t *fxm;
static int lit0, lit1;
static bool dirty;                      /* the first picture has been drawn over (a file's frames) */

static bool gen_prep(uint16_t *first, int step);
static bool gen_begin(uint16_t const *first);
static int gen_frame(int ms, uint16_t *out, int rows[2]);
static void gen_end(void) { free(fxm); fxm = NULL; }
static off_effect_t gen = { "style", 0, 0, false, gen_prep, gen_begin, gen_frame, gen_end };

off_effect_t const *off_chosen(void)
{
    if(!os_off_anim()) return NULL;
    int s = off_style(), e = off_fx();
    if(s == ST_CG && e == FX_CRT) return &off_crt;
    gen.live = s == ST_SCREEN;
    return &gen;
}

static bool gen_prep(uint16_t *first, int step)
{
    int s = off_style();
    if(step == 0) {
        if(!fxm) fxm = malloc(sizeof *fxm);
        dirty = false;
        gen.hold = s == ST_SCREEN ? 0 : OFF_HOLD_MS;
        gen.ms = gen.hold + fx_ms(off_fx());
        if(s == ST_OWN) {
            if(own_load(&own_off, OWN_OFF)) { own_bad = 1; return false; }     /* (off_key is another now: CG100+'s is made) */
            own_next(&own_off, first);
            if(own_off.frames > 1) gen.hold = own_off.frames * own_off.per;
            gen.ms = gen.hold + fx_ms(off_fx());
        }
        return s != ST_SCREEN && s != ST_OWN;
    }
    return still_step(s, first, step - 1);
}

static bool gen_begin(uint16_t const *first)
{
    if(!fxm) return false;
    if(gen.live) {
        if(!theme_make_ready()) return false;
        pic = cached(theme_ready_frame());
    }
    else { uncache(first); pic = cached(first); }
    fx_whole = true;
    fx_start(off_fx(), fxm);
    lit0 = 0; lit1 = H;
    return true;
}

/* the effect's moment t into out: the rows lit now or just before */
static int fx_frame(int t, uint16_t *out, int rows[2])
{
    int y0, y1, s0 = lit0, s1 = lit1;
    fx_at(t);
    fx_lit(&y0, &y1);
    if(y1 > y0) { if(y0 < s0) s0 = y0; if(y1 > s1) s1 = y1; }
    lit0 = y0; lit1 = y1;
    s0 &= ~3; s1 = (s1 + 3) & ~3;
    if(s1 <= s0) { rows[0] = rows[1] = 0; return 0; }
    for(int y = s0; y < s1; y++) {
        if(y >= y0 && y < y1) fx_row(y, out + y * W, pic_row);
        else clear_rows(out, y);
    }
    rows[0] = s0; rows[1] = s1;
    return 1;
}

/* a file's frames up to the one of the moment ms; false: the same one still */
static bool own_to(own_t *o, int ms, uint16_t *p)
{
    int k = ms / o->per + 1;
    if(k > o->frames) k = o->frames;
    if(k <= o->k) return false;
    while(o->k < k) own_next(o, p);
    return true;
}

static int gen_frame(int ms, uint16_t *out, int rows[2])
{
    rows[0] = rows[1] = 0;
    if(own_off.d && !gen.live && off_style() == ST_OWN && own_off.k < own_off.frames) {
        dirty = true;
        bool more = own_to(&own_off, ms, (uint16_t *)pic);
        if(ms < gen.hold) {
            if(!more) return 0;
            memcpy(out, pic, W * H * 2);
            rows[1] = H;
            return 1;
        }
    }
    if(ms < gen.hold) return 0;
    return fx_frame(ms - gen.hold, out, rows);
}
/* after it has played (or was stopped): is the first picture still there? */
bool off_first_whole(void)
{
    if(dirty) own_rewind(&own_off);
    return !dirty;
}

/* ---- the picture that goes to black, for the OS hook (oshook.c): the first one, or a file's last frame */
static uint16_t *goes;                  /* the file's frames so far */
static own_t goes_own;
static bool goes_wait;
void off_goes_done(void) { free(goes); goes = NULL; own_free(&goes_own); }
bool off_goes_wait(void) { return goes_wait; }
uint16_t const *off_goes(bool first)
{
    goes_wait = true;
    if(off_style() != ST_OWN) {
        if(off_prep_due()) { off_prep_step(); return NULL; }
        goes_wait = false;
        return off_picture();
    }
    if(first && !goes) {
        goes = calloc(W * H, 2);
        if(!goes || own_load(&goes_own, OWN_OFF)) { off_goes_done(); goes_wait = false; return NULL; }
    }
    if(goes && goes_own.k < goes_own.frames) { own_next(&goes_own, goes); return NULL; }
    goes_wait = false;
    return goes;
}

/* ---- Start-up Animation */
#define SU_HOLD 80                     /* the mark stands */
#define SU_MIX  112                     /* then the screen comes through it */
bool start_due;
static uint16_t const *su_f;            /* the first screen */
static int su_kind, su_ms;
static uint16_t *su_first;
bool start_anim_on(void) { return os_extras && set_v[SI_STARTANIM] && set_v[SI_STARTANIM] < SU_COUNT && set_v[SI_POWERMODE] != 0; }

static bool su_prep(uint16_t *first, int step) { (void)first; (void)step; return false; }
static bool su_begin(uint16_t const *first)
{
    (void)first;
    if(!fxm) fxm = malloc(sizeof *fxm);
    if(!fxm) return false;
    fx_whole = true;
    pic = su_kind == SU_CG || su_kind == SU_OWN ? cached(su_first) : cached(su_f);
    fx_start(su_kind == SU_CG ? FX_DISSOLVE : su_kind == SU_CRT ? FX_CRT : FX_FADE, fxm);
    lit0 = lit1 = 0;
    return true;
}
void anim_mix(uint16_t *d, uint16_t const *a, uint16_t const *b, int k);       /* menuanim.c: a row, k eighths of b */
static int mix_at(int t, int len, uint16_t *out, int rows[2])
{
    int k = 1 + t * 7 / len;
    if(k > 7) k = 7;
    uint16_t const *f = cached(su_f);
    for(int y = 0; y < H; y++) anim_mix(out + y * W, pic + y * W, f + y * W, k);
    rows[0] = 0; rows[1] = H;
    return 1;
}
static int su_frame(int ms, uint16_t *out, int rows[2])
{
    rows[0] = rows[1] = 0;
    if(ms >= su_ms) return 0;           /* (the screen itself is next) */
    if(su_kind == SU_OWN) {
        int len = own_start.frames * own_start.per;
        if(ms >= len) return mix_at(ms - len, SU_MIX, out, rows);
        if(!own_to(&own_start, ms, (uint16_t *)pic)) return 0;
        memcpy(out, pic, W * H * 2);
        rows[1] = H;
        return 1;
    }
    int len = fx_ms(su_kind == SU_CG ? FX_DISSOLVE : su_kind == SU_CRT ? FX_CRT : FX_FADE);
    if(ms <= len) return fx_frame(len - ms, out, rows);
    ms -= len;
    return ms < SU_HOLD ? 0 : mix_at(ms - SU_HOLD, SU_MIX, out, rows);
}
static off_effect_t su = { "start", 0, 0, false, su_prep, su_begin, su_frame, gen_end };

off_effect_t const *start_effect(uint16_t const *f)
{
    if(!start_anim_on()) return NULL;
    su_kind = set_v[SI_STARTANIM];
    su_f = f;
    if(!fxm) fxm = malloc(sizeof *fxm);     /* V200CRASH: before the frame buffers take the free RAM (su_begin was refused it) */
    if(su_kind == SU_OWN || su_kind == SU_CG) {
        if(su_kind == SU_OWN && !own_start.d && own_load(&own_start, OWN_START)) su_kind = SU_CG;
        if(!(su_first = off_first_frame())) su_kind = SU_FADE;
        else {
            memset(su_first, 0, W * H * 2);
            if(su_kind == SU_CG) {
                free((void *)boot_owner);       /* (no name on it; the off makes its own again) */
                boot_owner = NULL;
                for(int i = 0; still_step(ST_CG, su_first, i); i++) {}
            }
            else own_rewind(&own_start);
            uncache(su_first);
        }
    }
    su_ms = su_kind == SU_OWN ? own_start.frames * own_start.per + SU_MIX : su_kind == SU_CG ? fx_ms(FX_DISSOLVE) + SU_HOLD + SU_MIX
          : fx_ms(su_kind == SU_CRT ? FX_CRT : FX_FADE);
    su.ms = su_ms;
    return &su;
}
void start_changed(void) { own_free(&own_start); }
