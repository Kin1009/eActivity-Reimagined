/* V200CARET: the typing cursor (Display Settings > Cursor): it glides to its new place, blinks softly, has other shapes.

   math2d.c draws it, at its place and in its shape, into VRAM as it always did, with the pixels under it kept (m2_blink). All
   that happens here is on the way to the panel, so no screen knows of it:
   - a frame in which the cursor has moved goes out with the cursor still where the panel has it (caret_frame), and the key
     wait then moves it in steps (caret_step): the typed character is there at once, only the cursor catches up;
   - the steps are time-outs of the key wait itself. A key is seen as soon as without them, and ends the glide without
     anything being drawn: the next frame's glide goes on from where the cursor is;
   - a step sends the cursor's old and new box, their pixels taken from the finished frame and, where the cursor itself stands
     in it, from what is under it. So nothing it passes over can be damaged: the panel's pixels are never read back;
   - Fade and Pulse mix the two pictures of the cursor's box, with it and without it, in the panel's own colours. */
#include "os.h"
#include "settings.h"
#include "theme.h"
#include "math2d.h"
#include "menuanim.h"
#include "caret.h"
#include <stdlib.h>
#include <string.h>

typedef struct { int16_t x, y, w, h; } box_t;
typedef struct { int16_t lx, L, top, bot; int8_t app; uint8_t kind; bool ins; } line_t;
#define PX 3000                         /* pixels of a cursor's box with its sides */
#define STEP_MS 8                       /* (the wait wakes at the clock's ticks: 16 ms) */
#define FULL 8                          /* a mix: eighths */
#define PYTHON 12                       /* (home.c: PYTHON_APP) */

static uint16_t *buf;                   /* four of PX: the box without the cursor, with it, and what a patch covers */
#define OFF_PX  (buf)
#define ON_PX   (buf + PX)
#define SAV_REST (buf + 2 * PX)
#define SAV_AT  (buf + 3 * PX)
static uint16_t row_px[DWIDTH] __attribute__((aligned(4)));

static box_t rest, at, from;            /* its place; where the panel has it; where the glide began */
static box_t rest_s;                    /* rest with the theme's sides (off, on) */
static line_t line;                     /* the line it was in */
static bool have;                       /* the last frame had a cursor */
static bool gliding, cut, timed;
static uint32_t t0;
static uint32_t frame_at;               /* when the last frame with a cursor went out */
static int steady;                      /* V201HOLD: this glide's time when keys come one after another; 0: glide_ms(), slower at its end */
static uint16_t *frame, *patched;       /* the last frame; ... still with the cursor elsewhere in it */
static box_t pat_at;
static uint8_t level = FULL;            /* how much of it the panel shows */
static uint16_t ink, page, ink_lit;
static int side;
bool caret_demo;

static bool saver(void) { return set_v[SI_POWERMODE] == 0; }
int caret_shape(void) { return os_extras && set_v[SI_CARETSHAPE] < SHAPE_COUNT ? set_v[SI_CARETSHAPE] : SHAPE_CASIO; }
bool caret_smooth(void) { return os_extras && !saver() && set_v[SI_CARET] && set_v[SI_CARET] < CARET_SPEEDS; }
int caret_blink_style(void)
{
    int b = os_extras && set_v[SI_CARETBLINK] < BLINK_COUNT ? set_v[SI_CARETBLINK] : BLINK_CASIO;
    return saver() && b != BLINK_SOLID ? BLINK_CASIO : b;
}
static int glide_ms(void) { int s = set_v[SI_CARET]; return s == CARET_SLOW ? 95 : s == CARET_FAST ? 35 : 60; }

/* ---- boxes */
static box_t sides(box_t b)
{
    int x0 = b.x - side, x1 = b.x + b.w + side;
    if(x0 < FR_X) x0 = FR_X;
    if(x1 > FR_X + FR_W) x1 = FR_X + FR_W;
    return (box_t){ (int16_t)x0, b.y, (int16_t)(x1 - x0), b.h };
}
static box_t part = { 0, 0, DWIDTH, DHEIGHT };
static bool same_box(box_t const *a, box_t const *b) { return a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h; }

/* the box as the panel shows it, out of VRAM */
static void map_box(box_t const *b, uint16_t *o)
{
    for(int y = b->y; y < b->y + b->h; y++, o += b->w) {
        uint16_t const *v = gint_vram + DWIDTH * y + b->x;
        if(theme_cur) theme_row(o, v, b->x, b->w, y);
        else memcpy(o, v, b->w * 2);
    }
}
static void vram_box(uint16_t const *s)
{
    m2_blink_t const *b = &m2_blink;
    for(int y = 0; y < b->h; y++) memcpy(gint_vram + DWIDTH * (b->y0 + y) + b->x0, s + y * b->w, b->w * 2);
}

/* rest, and its box with and without the cursor (f: the frame that has it, not to work it out twice). False: too big, or no memory */
static bool load(uint16_t const *f)
{
    m2_blink_t const *b = &m2_blink;
    if(!buf && !(buf = malloc(4 * PX * 2))) return false;
    rest = (box_t){ (int16_t)b->x0, (int16_t)b->y0, (int16_t)b->w, (int16_t)b->h };
    side = theme_cursor_side();
    rest_s = sides(rest);
    if(rest_s.w * rest_s.h > PX) return false;
    if(f) for(int y = 0; y < rest_s.h; y++) memcpy(ON_PX + y * rest_s.w, anim_row(f, rest_s.y + y) + rest_s.x, rest_s.w * 2);
    else map_box(&rest_s, ON_PX);
    vram_box(b->under);
    theme_cursor_side();
    map_box(&rest_s, OFF_PX);
    vram_box(b->bar);
    theme_cursor_side();
    palette_t const *p = theme_cur ? theme_pal(theme_cur) : NULL;
    ink = p ? p->ink : OS_BLACK;
    page = p ? p->bg : OS_WHITE;
    ink_lit = p ? p->sel_ink : OS_WHITE;
    /* (its own colours, where it stands: a theme may give the cursor another than the text's) */
    bool i0 = false, p0 = false;
    for(int i = 0; i < b->w * b->h && !(i0 && p0); i++) {
        int k = i / b->w * rest_s.w + i % b->w + rest.x - rest_s.x;
        if(b->bar[i] == OS_BLACK && !i0) { ink = ON_PX[k]; i0 = true; }
        if(b->under[i] == OS_WHITE && !p0) { page = OFF_PX[k]; p0 = true; }
    }
    return true;
}

/* ---- a row of the panel */
/* without the cursor: the finished frame's, and under the cursor what is kept */
static void clean_row(int y, int x0, int x1, uint16_t *o)
{
    memcpy(o, anim_row(frame, y) + x0, (x1 - x0) * 2);
    if(y < rest_s.y || y >= rest_s.y + rest_s.h) return;
    uint16_t const *s = OFF_PX + (y - rest_s.y) * rest_s.w;
    for(int x = x0 > rest_s.x ? x0 : rest_s.x; x < x1 && x < rest_s.x + rest_s.w; x++) o[x - x0] = s[x - rest_s.x];
}
/* the cursor over it, in the box c, wherever that is */
static void over_row(box_t const *c, int y, int x0, int x1, uint16_t *o)
{
    int r = y - c->y, shape = caret_shape();
    if(r < 0 || r >= c->h) return;
    if(shape >= SHAPE_BLOCK && c->w > 3) {
        for(int x = x0 > c->x ? x0 : c->x; x < x1 && x < c->x + c->w; x++) {
            int k = x - c->x;
            if(shape == SHAPE_BLOCK) o[x - x0] = o[x - x0] == page ? ink : page;
            else if(shape == SHAPE_UNDERLINE || !r || r == c->h - 1 || !k || k == c->w - 1) o[x - x0] = ink;
        }
        return;
    }
    /* a bar: its ends as they are at its place, its middle as long as it is now */
    int s = r < 4 ? r : r >= c->h - 2 ? rest.h - (c->h - r) : 4;
    if(s < 0) s = 0;
    if(s >= rest.h) s = rest.h - 1;
    for(int x = x0; x < x1; x++) {
        int k = x - c->x;
        if(k < -side || k >= c->w + side) continue;
        bool in = k >= 0 && k < c->w;
        int q = rest.x - rest_s.x + (k < 0 ? k : k >= c->w ? rest.w + k - c->w : k < rest.w ? k : rest.w - 1);
        if(q < 0 || q >= rest_s.w) continue;
        uint16_t p = ON_PX[s * rest_s.w + q];
        if(m2_blink.lit) { if(in) o[x - x0] = x >= m2_blink.lx0 && x <= m2_blink.lx1 && y >= m2_blink.ly0 && y <= m2_blink.ly1 ? ink_lit : ink; }
        else if(in || (p != OFF_PX[s * rest_s.w + q] && o[x - x0] == page)) o[x - x0] = in && rest.w > 3 ? ink : p;
    }
}

/* the panel's box x0..x1 - 1, y0..y1 - 1 sent, the cursor at c (NULL: as the finished frame has it) */
static void send(int x0, int y0, int x1, int y1, box_t const *c)
{
    if(x1 <= x0 || y1 <= y0) return;
    anim_begin(x0, y0, x1 - 1, y1 - 1);
    for(int y = y0; y < y1; y++) {
        if(c) { clean_row(y, x0, x1, row_px); over_row(c, y, x0, x1, row_px); }
        else memcpy(row_px, anim_row(frame, y) + x0, (x1 - x0) * 2);
        anim_put(row_px, x1 - x0);
        anim_keep_box(x0, y, x1 - 1, y, row_px, 0);
    }
    anim_end();
}
/* the cursor from the box a to c; there: that is its place */
static void move(box_t a, box_t c, bool there)
{
    box_t p = sides(a), q = there ? rest_s : sides(c);
    box_t const *d = there ? NULL : &c;
    if(p.x <= q.x + q.w && q.x <= p.x + p.w && p.y <= q.y + q.h && q.y <= p.y + p.h) {
        int x0 = p.x < q.x ? p.x : q.x, y0 = p.y < q.y ? p.y : q.y;
        int x1 = p.x + p.w > q.x + q.w ? p.x + p.w : q.x + q.w, y1 = p.y + p.h > q.y + q.h ? p.y + p.h : q.y + q.h;
        send(x0, y0, x1, y1, d);
    }
    else {
        send(q.x, q.y, q.x + q.w, q.y + q.h, d);
        send(p.x, p.y, p.x + p.w, p.y + p.h, d);
    }
#ifdef M2_HOST
    if(caret_shown) caret_shown(c.x, c.y, c.w, c.h, FULL);
#endif
}

/* ---- a frame */
void caret_restore(void)
{
    if(!patched) return;
    uint16_t *f = patched;
    patched = NULL;
    for(int y = 0; y < pat_at.h; y++) memcpy(f + DWIDTH * (pat_at.y + y) + pat_at.x, SAV_AT + y * pat_at.w, pat_at.w * 2);
    for(int y = 0; y < rest_s.h; y++) memcpy(f + DWIDTH * (rest_s.y + y) + rest_s.x, SAV_REST + y * rest_s.w, rest_s.w * 2);
}

/* Is it still in the same line? The line starts at the same place and has its text, its top or its bottom row where it was (a
   template typed in makes it taller). A line that starts elsewhere has scrolled, or is written from the right: then only a
   small step */
static bool near_by(line_t const *n, box_t const *r)
{
    int k = os_key_last, dx = r->x - at.x, ax = abs(dx);
    if(n->app != line.app || n->kind != line.kind || n->ins || line.ins) return false;
    /* V201HOLD (Sayer, 26 Dec): EXE in Calculate and in a program: from the line's end to the start of the next one */
    if((k == K_EXE || k == K_OK) && (n->app == 0 || n->app == PYTHON)) return r->x < at.x || r->y != at.y;
    if(!caret_demo && (k == K_AC || k == K_EXE || k == K_OK)) return false;
    if(n->L != line.L && n->top != line.top && n->bot != line.bot && abs(n->top + n->bot - line.top - line.bot) > 1) return false;
    if(ax > FR_W / 2 || (n->lx != line.lx && ax > 40)) return false;
    /* round the line's ends: LEFT at its start, RIGHT at its end */
    if(!caret_demo && ((k == K_LEFT && dx > 0) || (k == K_RIGHT && dx < 0)) && (r->y == at.y || ax > 40)) return false;
    return true;
}

/* only these rows and columns of the frame are new and go to the panel */
void caret_frame_part(uint16_t *f, int y0, int y1, int x0, int x1)
{
    part = (box_t){ (int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0 + 1), (int16_t)(y1 - y0 + 1) };
    caret_frame(f);
    part = (box_t){ 0, 0, DWIDTH, DHEIGHT };
}
static bool in_part(box_t b) { return b.x >= part.x && b.y >= part.y && b.x + b.w <= part.x + part.w && b.y + b.h <= part.y + part.h; }

/* where the glide is, ms after it began */
static box_t way(int ms)
{
    int all = steady ? steady : glide_ms();
    if(ms >= all) return rest;
    int u = 256 - ms * 256 / all, k = steady ? 256 - u : 256 - u * u / 256;        /* fast first, then slower */
#define WAY(m) (int16_t)(from.m + ((rest.m - from.m) * k + (rest.m < from.m ? -128 : 128)) / 256)
    return (box_t){ WAY(x), WAY(y), WAY(w), WAY(h) };
}

/* V201HOLD (Sayer, 26 Dec: a key held down "makes the cursor skip around rather than glide"): a held key's repeats come every
   50 ms, before a glide is over, and drawing takes part of that. So then the cursor goes at one speed: this glide takes as long
   as the last key took to come, from the frame on, and the next one starts where it is by then, drawn or not */
#define KEYS_MS 100
void caret_frame(uint16_t *f)
{
    m2_blink_t const *b = &m2_blink;
    caret_restore();
    bool was = have;
    uint32_t now = cg_ms();
    int gap = (int)(now - frame_at);
    bool held = was && gap > 0 && gap <= KEYS_MS;
    box_t shown = at, on = held && cut && timed ? way((int)(now - t0)) : at;
    gliding = cut = have = false;
    level = FULL;
    frame = f;
    if(!f || !os_extras || !b->w || !b->text || b->off || !m2_blink_live()) return;
    line_t n = { b->lx, b->L, b->top, b->bot, (int8_t)os_cur_app, b->kind, b->ins };
    box_t r = { (int16_t)b->x0, (int16_t)b->y0, (int16_t)b->w, (int16_t)b->h };
    bool go = was && caret_smooth() && !same_box(&r, &shown) && near_by(&n, &r) && load(f);
    box_t a = sides(shown), a2 = sides(on);
    /* (what the panel shows now goes with this frame only if it is in the part that is sent) */
    if(go && in_part(a) && a2.w * a2.h <= PX && in_part(a2) && !same_box(&r, &on)) { shown = on; a = a2; }
    line = n;
    rest = at = r;
    have = true;
    frame_at = now;
    if(!go || a.w * a.h > PX || !in_part(a) || !in_part(rest_s)) return;
    /* f with the cursor where the panel has it */
    at = from = shown;
    pat_at = a;
    for(int y = 0; y < a.h; y++) memcpy(SAV_AT + y * a.w, anim_row(f, a.y + y) + a.x, a.w * 2);
    for(int y = 0; y < rest_s.h; y++) memcpy(SAV_REST + y * rest_s.w, anim_row(f, rest_s.y + y) + rest_s.x, rest_s.w * 2);
    for(int y = 0; y < rest_s.h; y++) memcpy(f + DWIDTH * (rest_s.y + y) + rest_s.x, OFF_PX + y * rest_s.w, rest_s.w * 2);
    for(int y = 0; y < a.h; y++) {
        memcpy(row_px, SAV_AT + y * a.w, a.w * 2);
        int yy = a.y + y;
        if(yy >= rest_s.y && yy < rest_s.y + rest_s.h)
            for(int x = a.x > rest_s.x ? a.x : rest_s.x; x < a.x + a.w && x < rest_s.x + rest_s.w; x++)
                row_px[x - a.x] = OFF_PX[(yy - rest_s.y) * rest_s.w + x - rest_s.x];
        over_row(&at, yy, a.x, a.x + a.w, row_px);
        memcpy(f + DWIDTH * yy + a.x, row_px, a.w * 2);
    }
    patched = f;
    gliding = true;
    steady = held ? gap : 0;
    timed = held;
    t0 = now;
}
bool caret_away(void) { return cut || gliding; }

/* ---- the glide */
int caret_next(void)
{
    if(!gliding) return -1;
    if(!timed) { timed = true; t0 = cg_ms(); }
    return STEP_MS;
}
static void land(void)
{
    box_t a = at;
    gliding = cut = false;
    at = rest;
    move(a, rest, true);
}
void caret_step(void)
{
    if(!gliding) return;
    if(patched) { panel_done(); caret_restore(); }
    box_t c = way((int)(cg_ms() - t0));
    if(same_box(&c, &at)) return;
    if(same_box(&c, &rest)) { land(); return; }
    box_t a = at;
    at = c;
    move(a, c, false);
}
void caret_pause(void) { caret_restore(); }
void caret_wait(void)
{
    /* the key drew nothing: the cursor is where it belongs */
    if(cut) { panel_done(); land(); }
}

/* ---- the blink */
/* the cursor's picture mixed with what is under it, k eighths of it */
static uint16_t mix(uint16_t a, uint16_t b, int k)
{
    uint32_t x = (a | (uint32_t)a << 16) & 0x07e0f81f, y = (b | (uint32_t)b << 16) & 0x07e0f81f;
    x = (x * (FULL - k) + y * k) >> 3 & 0x07e0f81f;
    return (uint16_t)(x | x >> 16);
}
static void show(int k)
{
    if(k == level) return;
    level = (uint8_t)k;
    anim_begin(rest_s.x, rest_s.y, rest_s.x + rest_s.w - 1, rest_s.y + rest_s.h - 1);
    uint16_t const *p = OFF_PX, *q = ON_PX;
    for(int y = 0; y < rest_s.h; y++, p += rest_s.w, q += rest_s.w) {
        if(k == FULL) memcpy(row_px, q, rest_s.w * 2);
        else for(int x = 0; x < rest_s.w; x++) row_px[x] = p[x] == q[x] ? p[x] : mix(p[x], q[x], k);
        anim_put(row_px, rest_s.w);
    }
    anim_end();
#ifdef M2_HOST
    if(caret_shown) caret_shown(rest.x, rest.y, rest.w, rest.h, k);
#endif
}
#define HALF 500                        /* Casio's rhythm: 0.5 s there, 0.5 s gone */
#define FADE 32                         /* a step of Fade; Pulse's is slower */
#define NEVER 86400000
#define PULSE_LOW 2
static int look(int ms, int *left)
{
    int st = caret_blink_style();
    *left = NEVER;
    if(st == BLINK_SOLID) return FULL;
    if(ms < HALF) { *left = HALF - ms; return FULL; }
    int p = (ms - HALF) % HALF, half = (ms - HALF) / HALF & 1;       /* half 0: it goes */
    if(st == BLINK_PULSE) {
        int n = FULL - PULSE_LOW, s = HALF / n, k = p / s;
        if(k >= n) k = n - 1;
        *left = k == n - 1 ? HALF - p : s - p % s;
        return half ? PULSE_LOW + k + 1 : FULL - k - 1;
    }
    int k = p / FADE;
    if(k > 3) k = 3;
    *left = k == 3 ? HALF - p : FADE - p % FADE;
    return half ? 2 * (k + 1) : FULL - 2 * (k + 1);
}
int caret_blink_left(int ms) { int left; look(ms, &left); return left; }
void caret_blink(int ms)
{
    int left, k = look(ms, &left);
    if(k == level) return;
    if(level == FULL && !load(NULL)) return;
    show(k);
}

void caret_key(void)
{
    if(level != FULL) show(FULL);
    if(!gliding) return;
    caret_restore();
    gliding = false;
    cut = true;
}
