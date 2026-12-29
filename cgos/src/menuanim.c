/* V110MYTHEME, V200ANIM: menu animations (System > Display Settings; never in Battery Saver or with the extras off). V200HOMETILE: two
   settings: Opening Animations (what appears and closes: apps, pages, tabs, menus, popups) and Selector Animation (what moves in a screen
   that stays: the lit row or tile, a list under it, a switch).

   The frame is drawn first, as always; only its way to the panel changes. The frame before it is kept (was), so every
   step is put together from the two finished pictures, pixel by pixel, in the panel's own colours: no screen draws
   anything twice, no colour is worked out that is in neither picture (Fade's mixes apart), it is the same in every
   theme, and the last thing sent is always the whole frame as it is.

   The selector is found, not told: between two frames of a list the pixels that differ are the row that was lit and the
   row that is lit now. So its glide (glide()) is one piece of code for every list, menu, tile, tab, button and cell. While
   it is on its way a pixel under it is the lit row's, from the picture in which that row is lit, and any other is the
   other picture's: text changes colour exactly at its edge.

   Never slower to use: how far a step is comes from the clock; a key pressed meanwhile (key_fresh_down) ends it at
   once and is the next key.

   V200GLIDE: while an arrow is held the selector (or the list under it) goes on at an even speed, in steps that end before
   the next repeat is due (hold_*): a row takes as long as from one repeat to the next. It slows down when the key is let go,
   and on its way to the last row. No time for two steps: the row jumps, as without animations. */
#include "os.h"
#include "settings.h"
#include "theme.h"
#include "menuanim.h"
#include "math2d.h"
#include "caret.h"
#include <stdlib.h>
#include <string.h>

typedef struct { int16_t x0, y0, x1, y1; } box_t;
#define W DWIDTH
#define H DHEIGHT
#define PX0 FR_X
#define PX1 (FR_X + FR_W - 1)
#define PY0 (FR_Y + 24)
#define PY1 (FR_Y + FR_H - 1)

enum { AN_NONE, AN_POPUP, AN_TAB, AN_APP, AN_POPDOWN, AN_THEME, AN_PAGE };

static void const *tabs, *tabs_was;
static int8_t ring_px;
static box_t ring, ring_was;            /* a frame round the cell that is lit */
static box_t pan, pan_was, lit_box, home_box, home_was, tog, settle;     /* x1 = 0: none; home_was: HOME's tile in the last frame */
static int8_t dims, dims_was, app_was = -2;
static int16_t theme_was = -1;
bool anim_at_once;                      /* this frame came at once on purpose: a list's other end (the simulator tells the tests) */
static bool shake, none, cleared, tog_on, tick, going_back, turned;
static uint16_t *was;                   /* the last frame, as the panel shows it */
static bool was_ok, full_was;
static struct { box_t b; uint16_t c; int8_t app; } cell;     /* the box the selector went to last: a table's cell is named by no screen */
static bool fresh;                      /* V200ANIMALL: a key came, and this is what it did (not a screen that moves by itself) */
bool anim_viewed;                       /* the last frame was, and so is this one: a graph's window (the simulator tells the tests) */
static bool view, view_was;             /* ... a graph's window: it zooms, moves and traces in its place, at once */
static bool line_here, line_was;        /* ... a line is typed in it, with a cursor that does not blink (the search) */
static bool at_home, home_shown;        /* ... HOME's tiles; the last frame had them */
static int rows_new;                    /* how many rows differ from the last frame (diff) */
static bool instead;                    /* ... a popup that takes another one's place */
static bool held, all_sent;             /* V200GLIDE: this frame is a held arrow's; its steps have sent all of it */
static uint16_t const *owed;            /* this frame is still to be kept: there was no time for it between two repeats */
static int part0, part1 = H - 1;        /* the rows that can differ */
static uint16_t row_px[W] __attribute__((aligned(4)));
static int16_t d0[H], d1[H];            /* the columns that differ in each row; d1 < 0: none */

static box_t in_frame(int x0, int y0, int x1, int y1)
{
    box_t b = { (int16_t)(x0 < PX0 ? PX0 : x0), (int16_t)(y0 < FR_Y ? FR_Y : y0), (int16_t)(x1 > PX1 ? PX1 : x1), (int16_t)(y1 > PY1 ? PY1 : y1) };
    return b;
}
static bool meets(box_t const *a, box_t const *b) { return a->x0 <= b->x1 && b->x0 <= a->x1 && a->y0 <= b->y1 && b->y0 <= a->y1; }
static box_t both(box_t a, box_t const *b)
{
    if(b->x0 < a.x0) a.x0 = b->x0;
    if(b->y0 < a.y0) a.y0 = b->y0;
    if(b->x1 > a.x1) a.x1 = b->x1;
    if(b->y1 > a.y1) a.y1 = b->y1;
    return a;
}
void anim_clear(void) { dims = 0; tabs = NULL; ring.x1 = pan.x1 = lit_box.x1 = tog.x1 = 0; shake = false; cleared = true; }
/* V200ANIMALL: the status bar drawn: a whole page of its own, also one that is a picture and never clears the screen (the
   Periodic Table): a popup that was over it is gone */
void anim_status(void) { if(!cleared) anim_clear(); }
void anim_view(void) { anim_status(); view = true; }
void anim_line(void) { line_here = true; }
void anim_key(void) { fresh = true; }
void anim_popup(void) { if(dims < 9) dims++; ring.x1 = pan.x1 = lit_box.x1 = tog.x1 = 0; shake = false; }
void anim_panel(int x0, int y0, int x1, int y1) { pan = in_frame(x0, y0, x1, y1); }
void anim_tabs(void const *img) { if(!dims) tabs = img; }
void anim_lit(int x0, int y0, int x1, int y1)
{
    /* (one named in pieces, the tile's or a popup's rounded bar: all of them) */
    box_t b = in_frame(x0, y0, x1, y1);
    if(lit_box.x1 && b.y0 <= lit_box.y1 + 1 && lit_box.y0 <= b.y1 + 1 && b.x0 <= lit_box.x1 && lit_box.x0 <= b.x1) b = both(b, &lit_box);
    if(!lit_box.x1 || b.y1 - b.y0 >= lit_box.y1 - lit_box.y0) lit_box = b;
}
void anim_home(int x0, int y0, int x1, int y1) { home_box = in_frame(x0, y0, x1, y1); at_home = true; }
void anim_toggle(int x0, int y0, int x1, int y1, bool on)
{
    if(!lit_box.x1 || y0 < lit_box.y0 || y1 > lit_box.y1) return;
    tog = in_frame(x0, y0, x1, y1);
    tog_on = on;
}
void anim_ring(int x0, int y0, int x1, int y1, int px) { ring = in_frame(x0, y0, x1, y1); ring_px = (int8_t)px; }
void anim_card(int x0, int y0, int x1, int y1) { anim_ring(x0, y0, x1, y1, 0); anim_lit(x0, y0, x1, y1); }
void anim_shake(void) { shake = true; }
void anim_settle(int y0, int y1) { settle = in_frame(0, FR_Y + y0, W - 1, FR_Y + y1); }
void anim_tick(void) { tick = true; }
void anim_back(void) { going_back = true; }
void anim_turn(void) { turned = true; }
void anim_none(void) { none = true; }
void anim_forget(void) { was_ok = false; owed = NULL; }

static bool may(void) { return os_extras && set_v[SI_POWERMODE] != 0; }
bool anim_opens(void) { return may() && set_v[SI_MENUANIM] && set_v[SI_MENUANIM] < ANIM_STYLES; }
bool anim_glides(void) { return may() && set_v[SI_SELANIM] == 1; }
bool anim_on(void) { return anim_opens() || anim_glides(); }

/* how long a screen takes; the selector and the other small things take less */
static int screen_ms(void) { int s = set_v[SI_ANIMSPEED]; return s == ANIM_FAST ? 50 : s == ANIM_RELAXED ? 180 : 90; }
static int small_ms(void) { int s = set_v[SI_ANIMSPEED]; return s == ANIM_FAST ? 40 : s == ANIM_RELAXED ? 130 : 70; }

/* what is left of d after ms of all: fast first, then slower */
static int ease(int d, int ms, int all)
{
    int t = all - ms;
    return t > 0 ? d * t / all * t / all : 0;
}
static int ease_fine(int d, int ms, int all)        /* (small distances: rounded once) */
{
    int t = all - ms;
    return t > 0 ? (d * t * t + (d < 0 ? -1 : 1) * all * all / 2) / (all * all) : 0;
}

/* ---- the kept frame */
void anim_free(void) { anim_step_free(); free(was); was = NULL; was_ok = false; owed = NULL; }
static bool playing, gave;
bool anim_at_home(void) { return at_home; }
int anim_held(void) { return playing ? 0 : (was ? W * H * 2 : 0) + anim_step_held(); }

__attribute__((optimize("O2")))
static void copy_row(uint16_t *d, uint16_t const *s, int n)
{
    if(!(((uintptr_t)d | (uintptr_t)s) & 3) && !(n & 7)) {
        uint32_t *a = (uint32_t *)d;
        uint32_t const *b = (uint32_t const *)s;
        for(n >>= 3; n > 0; n--, a += 4, b += 4) { a[0] = b[0]; a[1] = b[1]; a[2] = b[2]; a[3] = b[3]; }
        return;
    }
    memcpy(d, s, n * 2);
}

void anim_keep(uint16_t const *f)
{
    owed = NULL;
    if(!anim_on()) { if(was) anim_free(); return; }
    if(home_shown) gave = false;
    if(!was && !gave) was = malloc(W * H * 2);
    if(!was) return;
    for(int y = 0; y < H; y++) copy_row(was + W * y, anim_row(f, y), W);
    was_ok = true;
    full_was = os_full_screen;
}
void anim_keep_box(int x0, int y0, int x1, int y1, uint16_t const *px, int stride)
{
    if(!was || !was_ok) return;
    for(int y = y0; y <= y1; y++, px += stride) memcpy(was + W * y + x0, px, (x1 - x0 + 1) * 2);
}

/* ---- where the two frames differ */
__attribute__((optimize("O2")))
static int row_diff(uint16_t const *a, uint16_t const *b, int *l, int *r)
{
    uint32_t const *p = (uint32_t const *)a, *q = (uint32_t const *)b;
    int i = 0, n = W / 2;
    for(; i + 6 <= n; i += 6)
        if((p[i] ^ q[i]) | (p[i + 1] ^ q[i + 1]) | (p[i + 2] ^ q[i + 2]) | (p[i + 3] ^ q[i + 3]) | (p[i + 4] ^ q[i + 4]) | (p[i + 5] ^ q[i + 5])) break;
    i *= 2;
    while(i < W && a[i] == b[i]) i++;
    if(i >= W) return 0;
    int e = W - 1;
    while(a[e] == b[e]) e--;
    *l = i; *r = e;
    return 1;
}
static box_t diff(uint16_t const *f)
{
    box_t b = { W, -1, -1, -1 };
    rows_new = 0;
    for(int y = 0; y < H; y++) {
        int l, r;
        d1[y] = -1;
        if(y < part0 || y > part1) continue;
        if(!row_diff(was + W * y, anim_row(f, y), &l, &r)) continue;
        d0[y] = (int16_t)l; d1[y] = (int16_t)r;
        rows_new++;
        if(b.y0 < 0) b.y0 = (int16_t)y;
        b.y1 = (int16_t)y;
        if(l < b.x0) b.x0 = (int16_t)l;
        if(r > b.x1) b.x1 = (int16_t)r;
    }
    return b;
}

static void send_box(uint16_t const *f, int x0, int y0, int x1, int y1)
{
    if(x1 < x0 || y1 < y0) return;
    anim_begin(x0, y0, x1, y1);
    for(int y = y0; y <= y1; y++) anim_put(anim_row(f, y) + x0, x1 - x0 + 1);
    anim_end();
}
/* the rows of y0-y1 that differ, but those of the box b */
static void send_rest(uint16_t const *f, int y0, int y1, box_t const *b)
{
    for(int y = y0; y <= y1; ) {
        int e = y, l = W, r = -1;
        while(e <= y1 && d1[e] >= 0 && !(b && e >= b->y0 && e <= b->y1)) {
            if(d0[e] < l) l = d0[e];
            if(d1[e] > r) r = d1[e];
            e++;
        }
        if(e == y) { y++; continue; }
        send_box(f, l, y, r, e - 1);
        y = e;
    }
}

/* V200GLIDE: what differs left and right of the box b, on its own rows */
static void send_beside(uint16_t const *f, box_t const *b)
{
    for(int y = b->y0; y <= b->y1; y++) {
        if(d1[y] < 0) continue;
        if(d0[y] < b->x0) send_box(f, d0[y], y, d1[y] < b->x0 ? d1[y] : b->x0 - 1, y);
        if(d1[y] > b->x1) send_box(f, d0[y] > b->x1 ? d0[y] : b->x1 + 1, y, d1[y], y);
    }
}

/* ---- V200GLIDE: the steps of a held key. n of them for a row, the last one there. They are as far apart as the repeats
   allow (gap / n), so the steps of one row and the next follow evenly, and the last is on the panel before the next repeat is
   due: with less time (the screen took long to draw) they are fewer or closer. cost: what a step took the last time */
#define HOLD_ALL 1024
#define HOLD_STEP 15                    /* ms: no more steps than the panel can show (V200TEAR: it was 8), two in the quickest repeats */
#define HOLD_SPARE 3                    /* ms: the end of the frame, and the key wait */
static struct { uint32_t t0, o0; int n, dt, gap, last, from; bool out; } hp;
static int8_t hold_cost[2] = { 2, 6 };  /* the selector's, a list's */

static bool hold_begin(int what)
{
    int left = key_repeat_left(), cost = hold_cost[what], dt = cost + 1 > HOLD_STEP ? cost + 1 : HOLD_STEP;
    hp.gap = key_repeat_gap(key_held_ms(), key_accel);
    hp.out = false;
    hp.last = HOLD_ALL;
    hp.t0 = cg_ms();
    if(left < 0 || os_list_end) {       /* let go already, or the last row: nothing comes after it */
        hp.out = true;
        hp.o0 = hp.t0;
        hp.from = HOLD_ALL;
        return true;
    }
    int room = left - HOLD_SPARE - cost;
    for(hp.n = hp.gap / dt; hp.n > 1 && (hp.n - 1) * dt > room; hp.n--) {}
    if(hp.n < 2) {
        if(hold_cost[what] > 2) hold_cost[what]--;      /* (one slow step is not for ever) */
        return false;
    }
    hp.dt = hp.gap / hp.n;
    if((hp.n - 1) * hp.dt > room) hp.dt = room / (hp.n - 1);
    return true;
}
/* what is left of the way now, of HOLD_ALL; 0: it is there */
static int hold_left(void)
{
    uint32_t now = cg_ms();
    if(!hp.out && key_repeat_left() < 0) {
        hp.out = true;
        hp.o0 = now;
        hp.from = hp.last;
    }
    if(hp.out) {                        /* from the speed it had down to none */
        int all = 2 * hp.from * hp.gap / HOLD_ALL, t = all - (int)(now - hp.o0) - HOLD_STEP;
        return hp.last = t > 0 ? hp.from * t / all * t / all : 0;
    }
    int i = 1 + (int)(now - hp.t0) / hp.dt;
    return hp.last = i < hp.n ? HOLD_ALL * (hp.n - i) / hp.n : 0;
}
static uint32_t hold_next(void)
{
    uint32_t now = cg_ms();
    return hp.out ? now + HOLD_STEP : hp.t0 + ((now - hp.t0) / hp.dt + 1) * hp.dt;
}
static void hold_took(int what, uint32_t t)
{
    anim_show();
    int ms = (int)(cg_ms() - t);
    if(ms > 60) ms = 60;
    if(ms > hold_cost[what]) hold_cost[what] = (int8_t)ms;
    else if(ms < hold_cost[what] - 1) hold_cost[what]--;
}
static int part_of(int d, int left) { return (d * left + (d < 0 ? -HOLD_ALL : HOLD_ALL) / 2) / HOLD_ALL; }

/* ---- the selector's glide */
#define KEEPS 2
static struct {
    bool on;                            /* a key cut it short: the panel has the selector at s */
    box_t s, u;                         /* u: all of it, where it was and where it goes */
    struct { box_t b; uint16_t *px; } k[KEEPS];     /* rows it still covers, as they look lit */
} gl;

static void gl_drop(void)
{
    gl.on = false;
    for(int i = 0; i < KEEPS; i++) { free(gl.k[i].px); gl.k[i].px = NULL; }
}

#define ROUND 13
typedef struct {
    box_t a, b;                         /* lit before, lit now */
    uint16_t fill;                      /* the selector's own colour, between them */
    int16_t ca[ROUND], cb[ROUND];       /* the corners of a and of b: columns left out on their first rows (a button is all round) */
    int go;                             /* how far it is from a's shape to b's, of 256 */
    int ring;                           /* a frame this thick, not a filled box */
    bool moved;                         /* the rows moved as well: what was there before is no use */
} sel_t;

/* n pixels of src from column x into row_px, cut to [l, r] */
static inline void over(uint16_t const *src, int x0, int x1, int l, int r)
{
    if(x0 < l) x0 = l;
    if(x1 > r) x1 = r;
    if(x1 >= x0) memcpy(row_px + x0, src + x0, (x1 - x0 + 1) * 2);
}

static uint16_t page_colour(void) { return theme_cur ? theme_pal(theme_cur)->bg : OS_WHITE; }
static inline int edge_row(box_t const *b, int y) { return y - b->y0 < b->y1 - y ? y - b->y0 : b->y1 - y; }
/* a lit tile's row y from src (its column 0), without the tile's own rounded corners (c): they show the page, and in the
   middle of the selector they were notches between two of HOME's apps, and a button's were dashes (Sayer, 23 Dec) */
static void over_tile(int16_t const *c, uint16_t const *src, box_t const *b, int y, int l, int r)
{
    int e = edge_row(b, y), in = e < ROUND ? c[e] : 0;
    over(src, b->x0 + in, b->x1 - in, l, r);
}
/* the selector's own corner on its row e: a's shape becomes b's on the way */
static inline int sel_in(sel_t const *g, int e) { return e < ROUND ? g->ca[e] + ((g->cb[e] - g->ca[e]) * g->go + 128) / 256 : 0; }

static struct { bool on; sel_t g; box_t s; } tabgl;      /* the lit tab, on its way in the tab bar */

/* the box u with the selector at s */
static void sel_draw(uint16_t const *f, sel_t const *g, box_t const *s, box_t const *u)
{
    anim_begin(u->x0, u->y0, u->x1, u->y1);
    for(int y = u->y0; y <= u->y1; y++) {
        uint16_t const *n = anim_row(f, y), *o = was + W * y;
        over(n, u->x0, u->x1, u->x0, u->x1);
        if(g->ring) {
            /* (what is in the cells is the new frame's at once: only the frame moves) */
            box_t const *b = &g->b;
            int t = g->ring;
            if(y >= b->y0 && y <= b->y1) {
                if(y < b->y0 + t || y > b->y1 - t) over(o, b->x0, b->x1, u->x0, u->x1);
                else { over(o, b->x0, b->x0 + t - 1, u->x0, u->x1); over(o, b->x1 - t + 1, b->x1, u->x0, u->x1); }
            }
            if(y >= s->y0 && y <= s->y1) {
                bool all = y < s->y0 + t || y > s->y1 - t;
                for(int x = s->x0; x <= s->x1; x++) if((all || x < s->x0 + t || x > s->x1 - t) && x >= u->x0 && x <= u->x1) row_px[x] = g->fill;
            }
            anim_put(row_px + u->x0, u->x1 - u->x0 + 1);
            continue;
        }
        if(y >= g->b.y0 && y <= g->b.y1) {
            if(!g->moved) over(o, g->b.x0, g->b.x1, u->x0, u->x1);
            else for(int x = g->b.x0; x <= g->b.x1; x++) if(x >= u->x0 && x <= u->x1) row_px[x] = page_colour();
        }
        if(y >= s->y0 && y <= s->y1) {
            int c = sel_in(g, edge_row(s, y));
            int l = s->x0 + c, r = s->x1 - c;
            if(l < u->x0) l = u->x0;
            if(r > u->x1) r = u->x1;
            for(int x = l; x <= r; x++) row_px[x] = g->fill;
            for(int i = 0; i < KEEPS; i++) {
                box_t const *k = &gl.k[i].b;
                if(gl.k[i].px && y >= k->y0 && y <= k->y1)
                    over_tile(g->ca, gl.k[i].px + (y - k->y0) * (k->x1 - k->x0 + 1) - k->x0, k, y, l, r);
            }
            if(!g->moved && y >= g->a.y0 && y <= g->a.y1) over_tile(g->ca, o, &g->a, y, l, r);
            if(y >= g->b.y0 && y <= g->b.y1) over_tile(g->cb, n, &g->b, y, l, r);
            /* (two tabs share the columns of the arrow between them, half of it in each picture: under the selector it is neither's) */
            if(tabgl.on) for(int x = g->a.x0 > g->b.x0 ? g->a.x0 : g->b.x0, i = 0; i < 8; i++, x++) if(x >= l && x <= r) row_px[x] = g->fill;
        }
        anim_put(row_px + u->x0, u->x1 - u->x0 + 1);
    }
    anim_end();
}

/* a's pixels mixed with b's: k eighths of b, two pixels at a time (each k its own loop: k is known in it) */
#define AVG(p, q) (((p) & (q)) + ((((p) ^ (q)) & 0xf7def7deu) >> 1))
__attribute__((always_inline))
static inline void mix_loop(uint32_t *o, uint32_t const *p, uint32_t const *q, int n, int k)
{
    for(; n > 0; n--) {
        uint32_t u = *p++, v = *q++;
        if(u != v) {
            uint32_t m = AVG(u, v), e = k & 4 ? v : u;
            if(k != 4) {
                uint32_t h = AVG(m, e);             /* 2 or 6 eighths */
                m = k == 2 || k == 6 ? h : k == 3 || k == 5 ? AVG(h, m) : AVG(h, e);
            }
            u = m;
        }
        *o++ = u;
    }
}
#undef AVG
__attribute__((optimize("O2")))
static void mix_row(uint16_t *d, uint16_t const *a, uint16_t const *b, int x0, int x1, int k)
{
    uint32_t const *p = (uint32_t const *)(a + (x0 & ~1)), *q = (uint32_t const *)(b + (x0 & ~1));
    uint32_t *o = (uint32_t *)(d + (x0 & ~1));
    int n = (x1 >> 1) - (x0 >> 1) + 1;
    switch(k) {
    case 1: mix_loop(o, p, q, n, 1); break;
    case 2: mix_loop(o, p, q, n, 2); break;
    case 3: mix_loop(o, p, q, n, 3); break;
    case 4: mix_loop(o, p, q, n, 4); break;
    case 5: mix_loop(o, p, q, n, 5); break;
    case 6: mix_loop(o, p, q, n, 6); break;
    default: mix_loop(o, p, q, n, 7);
    }
}
void anim_mix(uint16_t *d, uint16_t const *a, uint16_t const *b, int k) { mix_row(d, a, b, 0, W - 1, k); }
static void mix_box(uint16_t const *f, int x0, int y0, int x1, int y1, int k)
{
    anim_begin(x0, y0, x1, y1);
    for(int y = y0; y <= y1; y++) {
        mix_row(row_px, was + W * y, anim_row(f, y), x0, x1, k);
        anim_put(row_px + x0, x1 - x0 + 1);
    }
    anim_end();
}
/* only the rows that differ, and their columns */
static void mix_rest(uint16_t const *f, int y0, int y1, int k)
{
    for(int y = y0; y <= y1; ) {
        int e = y, l = W, r = -1;
        while(e <= y1 && d1[e] >= 0) {
            if(d0[e] < l) l = d0[e];
            if(d1[e] > r) r = d1[e];
            e++;
        }
        if(e == y) { y++; continue; }
        mix_box(f, l, y, r, e - 1, k);
        y = e;
    }
}

/* one step of the glide from s0 to g->b, ms of all; *s: where the selector is now */
static void sel_step(uint16_t const *f, sel_t *g, box_t const *s0, box_t *s, int ms, int all)
{
    box_t p = *s;
    s->x0 = (int16_t)(g->b.x0 + ease_fine(s0->x0 - g->b.x0, ms, all));
    s->y0 = (int16_t)(g->b.y0 + ease_fine(s0->y0 - g->b.y0, ms, all));
    s->x1 = (int16_t)(g->b.x1 + ease_fine(s0->x1 - g->b.x1, ms, all));
    s->y1 = (int16_t)(g->b.y1 + ease_fine(s0->y1 - g->b.y1, ms, all));
    if(!memcmp(&p, s, sizeof p)) return;
    g->go = 256 - ease_fine(256, ms, all);
    box_t u = both(p, s);
    if(!memcmp(s, &g->b, sizeof *s)) send_box(f, u.x0, u.y0, u.x1, u.y1);      /* (there: with the soft corners of its own picture) */
    else sel_draw(f, g, s, &u);
}

/* The lit box among the rows y0-y1 that differ: rows whose first and last differing pixels are the selector's colour in
   this frame (now) or the last one, and not in the other. Which colour that is, the rows say: the one most of them have
   at both ends (Casio's lists light a row in black, a few in blue, a theme in its own). False: there is none, or it
   is no selector's shape */
static uint16_t lit_colour(void) { return theme_cur ? theme_pal(theme_cur)->sel : OS_BLACK; }
static bool ends(uint16_t const *p, uint16_t const *q, int y, uint16_t c)
{
    return p[d0[y]] == c && p[d1[y]] == c && q[d0[y]] != c && q[d1[y]] != c && d1[y] - d0[y] >= 11;
}
/* the rows whose change starts and ends in c, one after the other: a filled box of it */
static bool lit_box_of(uint16_t const *f, bool now, int y0, int y1, uint16_t c, box_t *b)
{
    int n = 0, miss = 0;
    *b = (box_t){ W, -1, -1, 0 };
    for(int y = y0; y <= y1; y++) {
        if(d1[y] < 0 || !ends(now ? anim_row(f, y) : was + W * y, now ? was + W * y : anim_row(f, y), y, c)) {
            if(n && ++miss > 3) { if(n >= 9) break; n = 0; *b = (box_t){ W, -1, -1, 0 }; }
            continue;
        }
        if(!n++) b->y0 = (int16_t)y;
        miss = 0;
        b->y1 = (int16_t)y;
        if(d0[y] < b->x0) b->x0 = d0[y];
        if(d1[y] > b->x1) b->x1 = d1[y];
    }
    if(n < 9 || 4 * n < 3 * (b->y1 - b->y0 + 1)) return false;
    /* it is filled, and not a panel's frame */
    int full = 0, all = 0;
    for(int y = b->y0 + 2; y <= b->y1; y += 3) {
        uint16_t const *p = now ? anim_row(f, y) : was + W * y;
        for(int x = b->x0; x <= b->x1; x += 2) { full += p[x] == c; all++; }
    }
    return 5 * full >= 2 * all;
}
static bool lit_rows(uint16_t const *f, bool now, uint16_t page, int y0, int y1, box_t *b, uint16_t *col)
{
    uint16_t cs[4];
    int n = 0, cn[4], k = 0;
    for(int y = y0; y <= y1; y++) {
        if(d1[y] < 0) continue;
        uint16_t c = (now ? anim_row(f, y) : was + W * y)[d0[y]];
        if(c == page) continue;
        for(k = 0; k < n && cs[k] != c; k++) {}
        if(k == n) { if(n == 4) continue; cs[n] = c; cn[n++] = 0; }
        cn[k] += ends(now ? anim_row(f, y) : was + W * y, now ? was + W * y : anim_row(f, y), y, c);
    }
    /* the colour most rows end in; when that is not a filled box (the lines of a table), the next */
    for(int left = n; left > 0; left--) {
        for(int i = k = 0; i < n; i++) if(cn[i] > cn[k]) k = i;
        if(cn[k] < 9) return false;
        cn[k] = 0;
        if(lit_box_of(f, now, y0, y1, *col = cs[k], b)) return true;
    }
    return false;
}
/* the same row or cells side by side: its left part was lit and its right part is, or the other way */
static bool lit_beside(uint16_t const *f, uint16_t c, int y0, int y1, box_t *a, box_t *b)
{
    int n = 0, dir = 0, l = W, r = -1, top = -1, bot = -1;
    for(int y = y0; y <= y1; y++) {
        if(d1[y] < 0) { if(n) break; continue; }
        uint16_t const *p = anim_row(f, y), *o = was + W * y;
        int k = o[d0[y]] == c && p[d0[y]] != c && p[d1[y]] == c && o[d1[y]] != c ? 1
              : p[d0[y]] == c && o[d0[y]] != c && o[d1[y]] == c && p[d1[y]] != c ? -1 : 0;
        if(!k || (dir && k != dir)) { if(n >= 9) break; n = 0; dir = 0; l = W; r = -1; continue; }
        dir = k;
        if(!n++) top = y;
        bot = y;
        if(d0[y] < l) l = d0[y];
        if(d1[y] > r) r = d1[y];
    }
    if(n < 9) return false;
    /* (its rounded corners) */
    while(top > y0 && d1[top - 1] >= 0 && d0[top - 1] >= l && d0[top - 1] <= l + 5 && d1[top - 1] <= r && d1[top - 1] >= r - 5) top--;
    while(bot < y1 && d1[bot + 1] >= 0 && d0[bot + 1] >= l && d0[bot + 1] <= l + 5 && d1[bot + 1] <= r && d1[bot + 1] >= r - 5) bot++;
    /* where the one on the left ends and the one on the right begins: the longest run from each side (text and a tile's
       number cut some rows' short) */
    int xl = -1, xr = W;
    for(int y = top; y <= bot; y++) {
        uint16_t const *p = anim_row(f, y), *o = was + W * y;
        uint16_t const *lp = dir > 0 ? o : p, *rp = dir > 0 ? p : o;
        int x = d0[y];
        while(x < W && lp[x] == c) x++;
        if(x - 1 > xl) xl = x - 1;
        x = d1[y];
        while(x >= 0 && rp[x] == c) x--;
        if(x + 1 < xr) xr = x + 1;
    }
    if(xl - l < 7 || r - xr < 7 || xr <= l || xl >= r) return false;
    box_t left = { (int16_t)l, (int16_t)top, (int16_t)xl, (int16_t)bot }, right = { (int16_t)xr, (int16_t)top, (int16_t)r, (int16_t)bot };
    *a = dir > 0 ? left : right;
    *b = dir > 0 ? right : left;
    return true;
}

/* b's corners in this frame (now) or the last one: on each of its first rows, the columns before its colour c starts */
static void corners(uint16_t const *f, bool now, box_t const *b, uint16_t c, int16_t *in)
{
    int half = (b->x1 - b->x0) / 2, high = (b->y1 - b->y0 + 1) / 2;
    for(int k = 0; k < ROUND; k++) {
        in[k] = 0;
        if(k >= high || (k && !in[k - 1])) continue;
        uint16_t const *p = (now ? anim_row(f, b->y0 + k) : was + W * (b->y0 + k)) + b->x0;
        int x = 0;
        while(x < half && p[x] != c) x++;
        /* (a corner only gets smaller; a row without the colour is a picture's) */
        if(x == half) x = k ? in[k - 1] : 0;
        in[k] = (int16_t)(k && x > in[k - 1] ? in[k - 1] : x);
    }
}
/* HOME says itself where its lit tile is: nothing to look for (in OLED the app under it was taken for the tile's end) */
static bool home_tiles(uint16_t const *f, sel_t *g, int y0, int y1)
{
    if(os_cur_app >= 0 || dims || !home_was.x1 || !home_box.x1 || !memcmp(&home_was, &home_box, sizeof home_box)) return false;
    if(meets(&home_was, &home_box)) return false;
    /* only the two tiles changed (and Femboy Dark's stars in the status bar): HOME didn't scroll */
    for(int y = y0 < PY0 ? PY0 : y0; y <= y1; y++) {
        if(d1[y] < 0) continue;
        bool a = y >= home_was.y0 && y <= home_was.y1, b = y >= home_box.y0 && y <= home_box.y1;
        if(!a && !b) return false;
        int l = a && b ? home_was.x0 < home_box.x0 ? home_was.x0 : home_box.x0 : a ? home_was.x0 : home_box.x0;
        int r = a && b ? home_was.x1 > home_box.x1 ? home_was.x1 : home_box.x1 : a ? home_was.x1 : home_box.x1;
        if(d0[y] < l || d1[y] > r) return false;
    }
    g->a = home_was;
    g->b = home_box;
    g->fill = anim_row(f, home_box.y0)[(home_box.x0 + home_box.x1) / 2];
    corners(f, true, &g->b, g->fill, g->cb);
    corners(f, false, &g->a, g->fill, g->ca);
    return true;
}
static bool sel_find(uint16_t const *f, uint16_t c, uint16_t page, int y0, int y1, sel_t *g)
{
    uint16_t ca = c;
    g->fill = c;
    g->ring = g->go = 0;
    g->moved = false;
    if(home_tiles(f, g, y0, y1)) return true;
    if(!lit_beside(f, c, y0, y1, &g->a, &g->b)
       && !(lit_rows(f, true, page, y0, y1, &g->b, &g->fill) && lit_rows(f, false, page, y0, y1, &g->a, &ca))) return false;
    box_t in = { (int16_t)(g->a.x0 + 1), (int16_t)(g->a.y0 + 1), (int16_t)(g->a.x1 - 1), (int16_t)(g->a.y1 - 1) };
    if(meets(&in, &g->b)) return false;             /* (cells side by side have a line in common) */
    corners(f, true, &g->b, g->fill, g->cb);
    corners(f, false, &g->a, ca, g->ca);
    return true;
}
/* The lit row or button of one frame by itself, when the two frames' difference doesn't tell: Casio's lit Execute stands a pixel
   left of the unlit one, and a form's rows can scroll as the selector goes on (Sayer, 23 Dec: "the morph doesnt happen on
   everything"). It is the only block of rows with a long run of the selector's colour */
static bool lit_seen(uint16_t const *f, bool now, uint16_t c, int y0, int y1, box_t *b)
{
    box_t r = { W, 0, -1, 0 };
    int found = 0, n = 0;
    for(int y = y0; y <= y1 + 1; y++) {
        uint16_t const *p = y > y1 ? NULL : now ? anim_row(f, y) : was + W * y;
        int l = -1, e = -1;
        for(int x = PX0; p && x + 39 <= PX1; ) {        /* (a run of 40: looked for from its far end, so most pixels are skipped) */
            int k = 39;
            while(k >= 0 && p[x + k] == c) k--;
            if(k >= 0) { x += k + 1; continue; }
            if(l < 0) { l = x; while(l > PX0 && p[l - 1] == c) l--; }
            for(e = x + 39; e < PX1 && p[e + 1] == c; e++) {}
            x = e + 2;
        }
        if(l >= 0) {
            /* (an unlit button's outline touches the row next to it: far narrower, not its edge) */
            if(!n || e - l > r.x1 - r.x0 + 2 * ROUND) { r = (box_t){ (int16_t)l, (int16_t)y, (int16_t)e, 0 }; n = 0; }
            n++;
            if(l < r.x0) r.x0 = (int16_t)l;
            if(e > r.x1) r.x1 = (int16_t)e;
            if(e - l >= r.x1 - r.x0 - 2 * ROUND) r.y1 = (int16_t)y;
            continue;
        }
        if(n && p && p[r.x0 + 6] == c && p[r.x1 - 6] == c) { n++; continue; }   /* (its words leave no long run: its two sides are lit) */
        if(n >= 12) { if(n > 60 || found++) return false; *b = r; }
        n = 0;
    }
    return found == 1;
}
static bool lit_alone(uint16_t const *f, sel_t *g, uint16_t c, int y0, int y1)
{
    box_t a, b;
    if(dims || c == page_colour() || !lit_seen(f, true, c, y0, y1, &b) || !lit_seen(f, false, c, y0, y1, &a) || !memcmp(&a, &b, sizeof a)) return false;
    memset(g, 0, sizeof *g);
    box_t in = { (int16_t)(a.x0 + 1), (int16_t)(a.y0 + 1), (int16_t)(a.x1 - 1), (int16_t)(a.y1 - 1) };
    g->moved = meets(&in, &b);                      /* (a row above a button shares a line with it) */
    g->a = a;
    g->b = b;
    g->fill = c;
    for(int y = y0; y <= y1 && !g->moved; y++)
        g->moved = d1[y] >= 0 && !(y >= a.y0 - 2 && y <= a.y1 + 2) && !(y >= b.y0 - 2 && y <= b.y1 + 2);
    corners(f, true, &g->b, c, g->cb);
    corners(f, false, &g->a, c, g->ca);
    return true;
}
/* a selector that is a frame round its cell (Spreadsheet, the Periodic Table), named by its screen; ring_px 0: a card, which
   is filled, in another colour than its edge */
static bool ring_find(uint16_t const *f, sel_t *g)
{
    if(!ring.x1 || !ring_was.x1 || !memcmp(&ring, &ring_was, sizeof ring)) return false;
    g->a = ring_was;
    g->b = ring;
    g->ring = ring_px;
    if(!ring_px) {
        box_t const *a = &g->a, *b = &g->b;
        if(meets(a, b)) return false;
        int m = (b->x0 + b->x1) / 2;
        corners(f, true, b, anim_row(f, b->y0)[m], g->cb);
        corners(f, false, a, was[W * a->y0 + (a->x0 + a->x1) / 2], g->ca);
        g->fill = anim_row(f, b->y0 + 3)[m];
        g->go = 0;
        /* (something else changed on the way: the rows scrolled too) */
        g->moved = false;
        box_t u = both(*a, b);
        for(int y = u.y0; y <= u.y1 && !g->moved; y++)
            g->moved = d1[y] >= 0 && !(y >= a->y0 && y <= a->y1) && !(y >= b->y0 && y <= b->y1);
        return true;
    }
    g->moved = false;
    g->fill = anim_row(f, ring.y0)[ring.x0 + 2];
    memset(g->ca, 0, sizeof g->ca);
    memset(g->cb, 0, sizeof g->cb);
    return true;
}

/* a key cut the glide at s: the rows it covers but the new one are kept as they look lit: the next frame does not have them */
static void gl_cut(sel_t const *g, box_t const *at, box_t const *way)
{
    box_t s = *at, u = *way, c[KEEPS + 1];
    uint16_t *px[KEEPS + 1];
    int n = 0;
    if(meets(&s, &g->a)) {
        int w = g->a.x1 - g->a.x0 + 1, h = g->a.y1 - g->a.y0 + 1;
        if((px[0] = malloc(w * h * 2))) {
            for(int y = 0; y < h; y++) memcpy(px[0] + y * w, was + W * (g->a.y0 + y) + g->a.x0, w * 2);
            c[n++] = g->a;
        }
    }
    for(int i = 0; i < KEEPS; i++) {
        if(gl.k[i].px && n < KEEPS && meets(&s, &gl.k[i].b)) { c[n] = gl.k[i].b; px[n++] = gl.k[i].px; }
        else free(gl.k[i].px);
        gl.k[i].px = NULL;
    }
    for(int i = 0; i < n; i++) { gl.k[i].b = c[i]; gl.k[i].px = px[i]; }
    gl.u = gl.on ? both(gl.u, &u) : u;
    anim_stay(gl.u.y0, gl.u.y1);        /* (from here on the kept frame is one the panel doesn't show) */
    gl.on = true;
    gl.s = s;
}
/* V200GLIDE: the same while the key is held */
static bool glide_held(uint16_t const *f, sel_t *g)
{
    if(!hold_begin(0)) return false;
    box_t const a = g->a, b = g->b;
    box_t s = a, u = both(a, &b);
    send_rest(f, 0, H - 1, &u);
    send_beside(f, &u);
    while(1) {
        uint32_t t = cg_ms();
        int left = hold_left();
        box_t p = s;
        s.x0 = (int16_t)(b.x0 + part_of(a.x0 - b.x0, left));
        s.y0 = (int16_t)(b.y0 + part_of(a.y0 - b.y0, left));
        s.x1 = (int16_t)(b.x1 + part_of(a.x1 - b.x1, left));
        s.y1 = (int16_t)(b.y1 + part_of(a.y1 - b.y1, left));
        if(!left) {
            /* (rows that moved too, or a way across and down: what the selector did not pass is sent as well) */
            box_t e = g->moved || (a.x0 != b.x0 && a.y0 != b.y0) ? u : both(p, &b);
            send_box(f, e.x0, e.y0, e.x1, e.y1);
            anim_until("hold", 0, 0, t);
            all_sent = true;
            return false;
        }
        g->go = 256 - left / 4;
        if(memcmp(&p, &s, sizeof p)) {
            box_t e = both(p, &s);
            if(!memcmp(&s, &b, sizeof s)) send_box(f, e.x0, e.y0, e.x1, e.y1);
            else sel_draw(f, g, &s, &e);
            hold_took(0, t);
        }
        anim_until("hold", s.x0 - b.x0, s.y0 - b.y0, hold_next());
        if(key_fresh_down()) { gl_cut(g, &s, &u); return true; }
    }
}

/* the selector goes from g->a (or where a key cut its last glide short) to g->b. True: cut short again */
static bool glide(uint16_t const *f, sel_t *g)
{
    int k = os_key_last, all = small_ms();
    box_t s = g->a;
    bool on = gl.on && gl.s.x1 && !none;
    if(on) s = gl.s;
    /* the end of a list to its start: not across the screen, and not over a page that is another one now. It is there at once: a mix of the
       two pages melted one row's icon into another's (Sayer, 25 Dec) */
    int gap = g->b.y0 > g->a.y1 ? g->b.y0 - g->a.y1 : g->a.y0 - g->b.y1, high = g->b.y1 - g->b.y0 + 1, other = 0;
    for(int y = PY0; y <= PY1; y++) other += d1[y] >= 0 && !(y >= g->a.y0 - 2 && y <= g->a.y1 + 2) && !(y >= g->b.y0 - 2 && y <= g->b.y1 + 2);
    bool wrap = (gap > high || other > high) && ((k == K_DOWN && g->b.y0 < g->a.y0) || (k == K_UP && g->b.y0 > g->a.y0) || (k == K_RIGHT && g->b.y1 < g->a.y0) || (k == K_LEFT && g->b.y0 > g->a.y1));
    if(!wrap && (k == K_RIGHT || k == K_LEFT) && g->a.y0 != g->b.y0 && ((os_cur_app < 0 && !dims) || (ring.x1 && !ring_px))) wrap = true;   /* (HOME, cards: the next row's first tile) */
    if(wrap) { anim_at_once = true; return false; }
    cell.b = g->b;
    cell.c = g->fill;
    cell.app = ring.x1 ? -1 : (int8_t)os_cur_app;
    if(held) return glide_held(f, g);
    box_t u = both(g->a, &g->b);
    send_rest(f, 0, H - 1, &u);
    uint32_t t0 = cg_ms();
    box_t s0 = s;
    bool cut = false;
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;       /* (the first step has moved already) */
        if(ms >= all) break;
        sel_step(f, g, &s0, &s, ms, all);
        anim_step("sel", s.x0 - g->b.x0, s.y0 - g->b.y0);
        if(key_fresh_down()) { cut = true; break; }
    }
    if(cut) { gl_cut(g, &s, &u); return true; }
    return false;
}

/* V200EDGES: a row past the page's cut edge that no frame has but as the lit one: its two colours change places. y: which of its rows. V200HOMETILE:
   not outside its round corners (in): they show the page (turned into the selector's colour they were four small marks beside HOME's tile) */
static void unlit(box_t const *s, int16_t const *in, int y, uint16_t c, uint16_t page)
{
    int e = edge_row(s, y), k = e < ROUND ? in[e] : 0;
    for(int x = s->x0 + k; x <= s->x1 - k; x++) row_px[x] = row_px[x] == c ? page : row_px[x] == page ? c : row_px[x];
    for(int x = 0; x < k; x++) row_px[s->x0 + x] = row_px[s->x1 - x] = page;       /* (nor the soft pixels between the two) */
}

/* ---- a list scrolls: its rows move and the selector stays where it is */
static bool scroll(uint16_t const *f, box_t const *d)
{
    int k = os_key_last;
    if(k != K_UP && k != K_DOWN) return false;
    bool tiles = at_home && !dims;          /* (what is drawn, not os_cur_app: HOME's search opens Question's page over HOME) */
    /* V200GLIDE: a table: its lit cell is where it was, and all the columns move */
    bool grid = !tiles && !lit_box.x1 && !dims && cell.b.x1 && cell.app == os_cur_app;
    box_t s = tiles ? home_box : grid ? cell.b : lit_box;
    uint16_t c = grid ? cell.c : lit_colour();
    if(!s.x1) return false;
    int dir = k == K_DOWN ? 1 : -1, h0 = s.y1 - s.y0 + 1;
    if(h0 < 12 || h0 > 60 || s.x1 - s.x0 < (grid ? 24 : 60)) return false;
    /* HOME: rows of tiles, all of its width moves */
    int rx0 = tiles || grid ? PX0 : s.x0, rx1 = tiles || grid ? FR_X + LIST_SB_X - 3 : s.x1;
    int m = (s.y0 + s.y1) / 2;
    int end = PY1;
    if(ring.x1 && !ring_px) { c = anim_row(f, m)[s.x0 + 2]; end = FR_Y + at_bottom(193) - 1; }     /* (a card's fill; the bar of keys stays) */
    int lx = anim_row(f, m)[s.x0 + 2] == c ? s.x0 + 2 : s.x1 - 2;      /* (a menu's number stands at its left end) */
    if(was[W * m + lx] != c || anim_row(f, m)[lx] != c) return false;
    if(grid) for(int i = 0; i < 4; i++) {
        int y = i & 1 ? s.y0 + 1 : s.y1 - 1, x = i & 2 ? s.x0 + 1 : s.x1 - 1;
        if(was[W * y + x] != c || anim_row(f, y)[x] != c) return false;
    }
    int y0 = W, y1 = -1, l0 = 0, l1 = 0, h = 0;
    for(int y = d->y0 < PY0 ? PY0 : d->y0; y <= d->y1 && y <= end; y++) if(d1[y] >= 0 && d0[y] < rx1 - 8) { if(y0 == W) y0 = y; y1 = y; }
    /* the rows' pitch: the lit box's height, or a little more or less (their boxes may touch, or stand apart) */
    static int8_t const tries[] = { 0, -1, -2, 1, 2, -3, 3, -4, 4 };
    /* (under a table is the lit cell's value: a block or two fewer) */
    /* (V200EDGES: a list may end in a cut row, at the bottom, the top or both: without it) */
    for(unsigned i = 0; i < (grid ? 3 : tiles ? 1 : 4) * sizeof tries && !h; i++) {
        int p = (tiles ? 64 + FR_DB / 2 : h0) + tries[i % sizeof tries], same = 0, all = 0;
        l0 = s.y0; l1 = s.y1;
        while(l0 > y0 && l0 - p >= PY0 - 6) l0 -= p;
        while(l1 < y1 && l1 + p <= end + 1) l1 += p;
        if(l0 < PY0) l0 = PY0;
        if(l1 > end) l1 = end;
        int less = (int)(i / sizeof tries);
        if(grid) l1 -= p * less;
        else {
            if(less & 1) l1 = s.y1 + (l1 - s.y1 - 1) / p * p;
            if(less & 2) l0 = s.y0 - (s.y0 - l0 - 1) / p * p;
        }
        if(l1 < s.y1 || l0 > s.y0) continue;
        if(l1 - l0 + 1 < 2 * p) continue;
        for(int y = l0; y <= l1; y += 3) {
            int o = y + dir * p;
            if(o < l0 || o > l1 || (y >= s.y0 && y <= s.y1) || (o >= s.y0 && o <= s.y1)) continue;
            all++;
            same += !memcmp(anim_row(f, y) + rx0 + 2, was + W * o + rx0 + 2, (rx1 - rx0 - 8) * 2);
        }
        if(all >= 6 && 10 * same >= 9 * all) h = p;
    }
    if(!h) return false;
    /* V200EDGES: a row cut at the page's top or bottom moves with the others: rows past the whole ones that changed, and
       are where the scroll took them (under the selector they can't be told: lit there, not here) */
    for(int e = 0; e < 2 && !tiles && !grid; e++) {
        int a = e ? l1 + 1 : y0, b = e ? y1 : l0 - 1, bad = 0;
        if(a > b || b - a + 1 >= h) continue;
        for(int y = a; y <= b; y++) {
            int n = y - h, o = y;                           /* (going down: the new frame's row and the old one's) */
            if(!e) { n = y; o = y + h; }
            if(dir < 0) { int t = n; n = o; o = t; }
            if((n >= s.y0 && n <= s.y1) || (o >= s.y0 && o <= s.y1)) continue;
            bad += !!memcmp(anim_row(f, n) + rx0 + 2, was + W * o + rx0 + 2, (rx1 - rx0 - 8) * 2);
        }
        if(bad > 1) continue;
        if(e) l1 = b; else l0 = a;
    }
    if(tiles) { l0 = PY0; l1 = PY1; }
    /* the line under a list's title is not a row's: it stays, and the rows go under it */
    else for(int y = l0 + 3; y >= l0 - 1 && y >= PY0; y--) {
        uint16_t const *p = anim_row(f, y);
        if(memcmp(p + rx0, was + W * y + rx0, (rx1 - rx0 + 1) * 2)) continue;   /* (the scroll bar beside it may differ) */
        uint16_t page = page_colour();
        int ink = 0;
        for(int x = rx0; x <= rx1; x++) ink += p[x] != page;
        if(4 * ink > rx1 - rx0) { l0 = y + 1; break; }
    }
    int16_t in_s[ROUND];
    corners(f, true, &s, c, in_s);
    int ms_all = small_ms(), last = h + 1;
    if(held && !hold_begin(1)) return true;
    /* what is beside the list (the scroll bar) and past its ends, at once */
    for(int y = 0; y < H; y++) {
        if(d1[y] < 0) continue;
        if(y < l0 || y > l1) send_box(f, d0[y], y, d1[y], y);
        else if(d1[y] > rx1) send_box(f, d0[y] > rx1 ? d0[y] : rx1 + 1, y, d1[y], y);
        if(held && y >= l0 && y <= l1 && d0[y] < rx0) send_box(f, d0[y], y, d1[y] < rx0 ? d1[y] : rx0 - 1, y);
    }
    uint32_t t0 = cg_ms();
    while(1) {
        uint32_t t = cg_ms();
        int ms = (int)(t - t0) + ANIM_STEP_MS;
        int e = held ? part_of(h, hold_left()) : ms < ms_all ? ease_fine(h, ms, ms_all) : 0;
        if(!e && held) {
            send_box(f, rx0, l0, rx1, l1);
            hold_took(1, t);
            anim_until("rows", 0, 0, t);
            all_sent = true;
        }
        if(!e) return true;
        if(e != last) {
            last = e;
            uint16_t page = page_colour();
            anim_begin(rx0, l0, rx1, l1);
            for(int y = l0; y <= l1; y++) {
                /* this row of the list, in the new frame's place (ny) and in the old one's (oy); the item lit in one of them
                   is not lit in the other */
                int ny = y - dir * e, oy = ny + dir * h;
                bool has_n = ny >= l0 && ny <= l1, has_o = oy >= l0 && oy <= l1;
                bool lit_n = has_n && ny >= s.y0 && ny <= s.y1, lit_o = has_o && oy >= s.y0 && oy <= s.y1;
                uint16_t const *pn = has_n ? anim_row(f, ny) : NULL, *po = has_o ? was + W * oy : NULL;
                uint16_t const *p = pn ? pn : po;
                if(p) memcpy(row_px + rx0, p + rx0, (rx1 - rx0 + 1) * 2);
                else for(int x = rx0; x <= rx1; x++) row_px[x] = page;
                if(p == pn && lit_n) {                  /* (under the selector: the item as it was before it was lit) */
                    if(po && !lit_o) over(po, s.x0, s.x1, rx0, rx1);
                    else unlit(&s, in_s, ny, c, page);
                }
                else if(p == po && lit_o) unlit(&s, in_s, oy, c, page);
                if(y >= s.y0 && y <= s.y1) {
                    int near = edge_row(&s, y), in = near < ROUND ? in_s[near] : 0;
                    for(int x = s.x0 + in; x <= s.x1 - in; x++) row_px[x] = c;
                    if(lit_n) over_tile(in_s, pn, &s, ny, s.x0 + in, s.x1 - in);
                    else if(lit_o) over_tile(in_s, po, &s, oy, s.x0 + in, s.x1 - in);
                }
                anim_put(row_px + rx0, rx1 - rx0 + 1);
            }
            anim_end();
            if(held) hold_took(1, t);
        }
        if(held) anim_until("rows", 0, dir * e, hold_next());
        else anim_step("scroll", 0, dir * e);
        if(key_fresh_down()) return true;
    }
}

/* ---- small things in place */
/* a switch: its knob (a hole in the pill) slides from one end to the other. The pill whole: its left half as when it is
   on, its right half as when it is off */
static bool slide_switch(uint16_t const *f)
{
    int w = tog.x1 - tog.x0 + 1, all = small_ms(), last = -1, my = (tog.y0 + tog.y1) / 2, h0 = -1, h1 = -1;
    bool on = tog_on;
    uint16_t const *a = (on ? anim_row(f, my) : was + W * my) + tog.x0, *b = (on ? was + W * my : anim_row(f, my)) + tog.x0;
    for(int x = w / 2; x < w; x++) if(a[x] != b[x]) { if(h0 < 0) h0 = x; h1 = x; }
    int span = h0 - (w - 1 - h1);
    if(w == 28) {                       /* (Calculate's menu: Casio's lit On is another picture, not the pill: a mix) */
        for(uint32_t t = cg_ms(), prev = 0; ; ) {
            uint32_t n = 2 + (cg_ms() - t) * 6 / all;
            if(n >= 8) return false;
            if(n != prev) mix_box(f, tog.x0, tog.y0, tog.x1, tog.y1, (int)n);
            prev = n;
            anim_step("switch", (int)n, 0);
            if(key_fresh_down()) return false;
        }
    }
    if(h0 < 0 || span <= 0) return false;
    uint32_t t0 = cg_ms();
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        if(ms >= all) return false;
        int e = ease_fine(span, ms, all), back = on ? e : span - e;     /* the knob this far left of where On has it */
        if(back != last) {
            last = back;
            anim_begin(tog.x0, tog.y0, tog.x1, tog.y1);
            for(int y = tog.y0; y <= tog.y1; y++) {
                uint16_t const *pn = (on ? anim_row(f, y) : was + W * y) + tog.x0, *pf = (on ? was + W * y : anim_row(f, y)) + tog.x0;
                memcpy(row_px, pn, w / 2 * 2);
                memcpy(row_px + w / 2, pf + w / 2, (w - w / 2) * 2);
                for(int x = w / 2; x < w; x++) if(pn[x] != pf[x]) row_px[x - back] = pn[x];
                anim_put(row_px, w);
            }
            anim_end();
        }
        anim_step("switch", back, 0);
        if(key_fresh_down()) return false;
    }
}
/* a mark (a tick, a dot): grows from its middle */
static bool pop_in(uint16_t const *f, box_t const *d)
{
    int all = small_ms(), last = -1, w = d->x1 - d->x0 + 1, h = d->y1 - d->y0 + 1;
    uint32_t t0 = cg_ms();
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        if(ms >= all) return false;
        int k = 256 - ease(160, ms, all);       /* its size, in 256ths */
        if(k != last) {
            last = k;
            int cx = d->x0 + d->x1, cy = d->y0 + d->y1, inv = 65536 / k;
            anim_begin(d->x0, d->y0, d->x1, d->y1);
            for(int y = 0; y < h; y++) {
                int sy = (cy * 128 + ((2 * (d->y0 + y) - cy) * inv >> 1) + 128) >> 8;
                uint16_t const *n = sy >= d->y0 && sy <= d->y1 ? anim_row(f, sy) : NULL;
                uint16_t const *o = was + W * (d->y0 + y);
                for(int x = 0; x < w; x++) {
                    int sx = (cx * 128 + ((2 * (d->x0 + x) - cx) * inv >> 1) + 128) >> 8;
                    row_px[x] = n && sx >= d->x0 && sx <= d->x1 ? n[sx] : o[d->x0 + x];
                }
                anim_put(row_px, w);
            }
            anim_end();
        }
        anim_step("pop", k, 0);
        if(key_fresh_down()) return false;
    }
}
/* a tick: drawn from its left end to its right */
static bool draw_tick(uint16_t const *f, box_t const *d)
{
    int all = 2 * small_ms(), w = d->x1 - d->x0 + 1, last = 0;
    uint32_t t0 = cg_ms();
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        if(ms >= all) return false;
        int n = w * ms / all;
        if(n > last) { send_box(f, d->x0 + last, d->y0, d->x0 + n - 1, d->y1); last = n; }
        anim_step("tick", w - n, 0);
        if(key_fresh_down()) return false;
    }
}
/* a value: the new one rolls up into its place as the old one leaves */
static bool roll(uint16_t const *f, box_t const *d)
{
    int all = small_ms(), last = -1, h = d->y1 - d->y0 + 1;
    uint32_t t0 = cg_ms();
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        int e = ms < all ? ease_fine(h, ms, all) : 0;
        if(!e) return false;
        if(e != last) {
            last = e;
            anim_begin(d->x0, d->y0, d->x1, d->y1);
            for(int y = d->y0; y <= d->y1; y++) {
                int o = y + h - e;
                anim_put((o <= d->y1 ? was + W * o : anim_row(f, y - e)) + d->x0, d->x1 - d->x0 + 1);
            }
            anim_end();
        }
        anim_step("roll", 0, e);
        if(key_fresh_down()) return false;
    }
}
/* an answer, a line of working, search results: they come up the last few pixels */
static bool settle_in(uint16_t const *f, box_t const *d)
{
    int y0 = d->y0 > settle.y0 ? d->y0 : settle.y0, y1 = d->y1 < settle.y1 ? d->y1 : settle.y1;
    int all = small_ms(), last = -1;
    while(y0 < y1 && (d1[y0] < 0 || d1[y0] - d0[y0] < 4)) y0++;     /* (the line typed loses its cursor: it stays) */
    if(y1 - y0 < 8) return false;
    send_rest(f, 0, y0 - 1, NULL);
    send_rest(f, y1 + 1, H - 1, NULL);
    uint32_t t0 = cg_ms();
    while(1) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        int e = ms < all ? ease_fine(8, ms, all) : 0;
        if(!e) return false;
        if(e != last) {
            last = e;
            anim_begin(d->x0, y0, d->x1, y1);
            for(int y = y0; y <= y1; y++) anim_put((y - e >= y0 ? anim_row(f, y - e) : was + W * y) + d->x0, d->x1 - d->x0 + 1);
            anim_end();
        }
        anim_step("settle", 0, e);
        if(key_fresh_down()) return false;
    }
}

/* ---- whole screens and popups: the box r of the panel goes from was to f */
static void send_moved(uint16_t const *f, int x0, int y0, int x1, int y1, int dx, int dy)
{
    if(x1 < x0 || y1 < y0) return;
    anim_begin(x0, y0, x1, y1);
    for(int y = y0; y <= y1; y++) anim_put(anim_row(f, y - dy) + x0 - dx, x1 - x0 + 1);
    anim_end();
}
static void send_outside(uint16_t const *f, box_t const *r)
{
    send_box(f, 0, 0, W - 1, r->y0 - 1);
    send_box(f, 0, r->y0, r->x0 - 1, r->y1);
    send_box(f, r->x1 + 1, r->y0, W - 1, r->y1);
    send_box(f, 0, r->y1 + 1, W - 1, H - 1);
}

typedef struct {
    box_t r;
    bool popup, back;                   /* back: closing, or going back: the opening the other way round */
    bool left;                          /* the new screen is to the left */
    box_t from;                         /* Zoom: what it grows out of (or shrinks into) */
} go_t;

/* Slide: what is new comes the last 48 pixels (a popup 28), over what was there */
static int slide(uint16_t const *f, go_t const *g, int ms, int all)
{
    box_t const *r = &g->r;
    if(g->popup && g->back) {
        int d = 28 * ms / all * ms / all;
        anim_begin(r->x0, r->y0, r->x1, r->y1);
        for(int y = r->y0; y <= r->y1; y++) anim_put((y - d >= r->y0 ? was + W * (y - d) : anim_row(f, y)) + r->x0, r->x1 - r->x0 + 1);
        anim_end();
        anim_step("slide", 0, d);
        return 1;
    }
    int d = ease(g->popup ? 28 : 48, ms, all);
    if(!d) return 0;
    if(g->popup) send_moved(f, r->x0, r->y0 + d, r->x1, r->y1, 0, d);
    else if(g->left) send_moved(f, r->x0, r->y0, r->x1 - d, r->y1, -d, 0);
    else send_moved(f, r->x0 + d, r->y0, r->x1, r->y1, d, 0);
    anim_step("slide", g->popup ? 0 : g->left ? -d : d, g->popup ? d : 0);
    return 1;
}

/* Push: the old screen goes out as the new one comes in, edge to edge; a popup comes up from under the screen */
static int push(uint16_t const *f, go_t const *g, int ms, int all)
{
    box_t const *r = &g->r;
    int w = r->x1 - r->x0 + 1;
    if(g->popup) {
        int far = PY1 + 1 - r->y0, d = g->back ? far * ms / all * ms / all : ease(far, ms, all);
        uint16_t const *p = g->back ? was : f, *u = g->back ? f : was;
        anim_begin(r->x0, r->y0, r->x1, PY1);
        for(int y = r->y0; y <= PY1; y++) {
            int s = y - d;
            anim_put((s >= r->y0 && s <= r->y1 ? anim_row(p, s) : anim_row(u, y)) + r->x0, w);
        }
        anim_end();
        anim_step("push", 0, d);
        return d || g->back;
    }
    int d = ease(w, ms, all) & ~1;
    if(!d) return 0;
    anim_begin(r->x0, r->y0, r->x1, r->y1);
    for(int y = r->y0; y <= r->y1; y++) {
        uint16_t const *n = anim_row(f, y) + r->x0, *o = was + W * y + r->x0;
        if(g->left) { anim_put(n + d, w - d); anim_put(o, d); }
        else { anim_put(o + w - d, d); anim_put(n, w - d); }
    }
    anim_end();
    anim_step("push", g->left ? -d : d, 0);
    return 1;
}

/* Fade: one melts into the other, in eighths */
static int fade_was;
static int fade(uint16_t const *f, int ms, int all)
{
    int k = 1 + 7 * ms / all;
    if(k > 7) return 0;
    if(k != fade_was) mix_rest(f, 0, H - 1, k);
    fade_was = k;
    anim_step("fade", k, 0);
    return 1;
}

/* the box r of the frame f, squeezed into b, over the frame u; only the rows and columns of the box v are sent */
__attribute__((optimize("O2")))
static void squeeze(uint16_t const *f, box_t const *r, box_t const *b, uint16_t const *u, box_t const *v, uint16_t edge)
{
    static int16_t at[W];
    int bw = b->x1 - b->x0 + 1, bh = b->y1 - b->y0 + 1;
    int sx = ((r->x1 - r->x0 + 1) << 12) / bw, sy = ((r->y1 - r->y0 + 1) << 12) / bh;
    for(int x = 0, p = (r->x0 << 12) + sx / 2; x < bw; x++, p += sx) at[x] = (int16_t)(p >> 12);
    anim_begin(v->x0, v->y0, v->x1, v->y1);
    for(int y = v->y0; y <= v->y1; y++) {
        if(y < b->y0 || y > b->y1) { anim_put(anim_row(u, y) + v->x0, v->x1 - v->x0 + 1); continue; }
        if(v->x0 < b->x0) anim_put(anim_row(u, y) + v->x0, b->x0 - v->x0);
        uint16_t const *s = anim_row(f, r->y0 + (((y - b->y0) * sy + sy / 2) >> 12));
        if(y == b->y0 || y == b->y1) for(int x = 0; x < bw; x++) row_px[x] = edge;
        else {
            for(int x = 0; x < bw; x++) row_px[x] = s[at[x]];
            row_px[0] = row_px[bw - 1] = edge;
        }
        anim_put(row_px, bw);
        if(v->x1 > b->x1) anim_put(anim_row(u, y) + b->x1 + 1, v->x1 - b->x1);
    }
    anim_end();
}
/* Zoom: it grows out of what opened it (the icon, the row), and shrinks back into it */
static box_t zoom_was;
static int zoom(uint16_t const *f, go_t const *g, int ms, int all)
{
    box_t const *r = &g->r, *o = &g->from;
    int e = g->back ? 256 * ms / all * ms / all : ease(256, ms, all);       /* 256: all the way at the icon */
    if(!e && !g->back) return 0;
    box_t b = { (int16_t)(r->x0 + (o->x0 - r->x0) * e / 256), (int16_t)(r->y0 + (o->y0 - r->y0) * e / 256),
                (int16_t)(r->x1 + (o->x1 - r->x1) * e / 256), (int16_t)(r->y1 + (o->y1 - r->y1) * e / 256) };
    if(memcmp(&b, &zoom_was, sizeof b)) {
        uint16_t edge = theme_cur ? theme_pal(theme_cur)->muted : 0x8410;
        if(g->back) squeeze(was, r, &b, f, zoom_was.x1 ? &zoom_was : r, edge);
        else squeeze(f, r, &b, was, &b, edge);
        zoom_was = b;
    }
    anim_step("zoom", e, 0);
    return 1;
}

/* CRT: a bright line across the middle opens into the new screen, as the power-off's closes (boot.c); going back,
   the old screen closes into the line and the line into nothing */
#define CRT_CORE 0xffff
#define CRT_RIM  0xf8c1                 /* the power-off's red */
static int crt_was;
static int crt(uint16_t const *f, go_t const *g, int ms, int all)
{
    box_t const *r = &g->r;
    int hh = (r->y1 - r->y0 + 1) / 2, cy = (r->y0 + r->y1 + 1) / 2, w = r->x1 - r->x0 + 1, cx = (r->x0 + r->x1 + 1) / 2;
    int t = g->back ? all - ms : ms, t1 = all * 3 / 10;     /* until t1 the line grows, then it opens */
    uint16_t const *in = g->back ? was : f, *out = g->back ? f : was;
    int half = t < t1 ? w / 2 * t / t1 : w / 2, open = t < t1 ? 0 : hh - ease(hh, t - t1, all - t1);
    if(!g->back && open >= hh) return 0;
    int reach = open + 2 > hh ? hh : open + 2, y0 = cy - reach, y1 = cy + reach - 1;
    int v = g->back && crt_was > reach ? crt_was : reach;
    crt_was = reach;
    anim_begin(r->x0, cy - v, r->x1, cy + v - 1);
    for(int y = cy - v; y < cy + v; y++) {
        uint16_t const *u = anim_row(out, y) + r->x0;
        if(y < y0 || y > y1) { anim_put(u, w); continue; }
        int dy = y < cy ? cy - 1 - y : y - cy;              /* 0 at the middle */
        if(open && dy < open) { anim_put(anim_row(in, y < cy ? cy - 1 - dy * hh / open : cy + dy * hh / open) + r->x0, w); continue; }
        uint16_t c = dy - open < 1 ? CRT_CORE : CRT_RIM;
        memcpy(row_px, u, w * 2);
        int l = cx - r->x0 - half, e = cx - r->x0 + half;
        if(c == CRT_RIM) { l += 3; e -= 3; }
        for(int x = l < 0 ? 0 : l; x < e && x < w; x++) row_px[x] = c;
        anim_put(row_px, w);
    }
    anim_end();
    anim_step("crt", half, open);
    return 1;
}

/* the bright tab goes along the bar as its page comes */

/* all the steps of the chosen style. Ends early at a key */
static void go(uint16_t const *f, go_t const *g, int style)
{
    int all = screen_ms();
    uint32_t t0 = cg_ms();
    fade_was = -1;
    zoom_was.x1 = 0;
    crt_was = 0;
    while(1) {
        int ms = (int)(cg_ms() - t0) + (style == ANIM_SLIDE ? ANIM_STEP_MS - 8 : ANIM_STEP_MS), more;       /* (the first step has moved already; Slide's less, and it ends when it did with 8 ms a step) */
        if(ms >= all) return;
        if(tabgl.on) sel_step(f, &tabgl.g, &tabgl.g.a, &tabgl.s, ms, all);
        switch(style) {
        case ANIM_FADE: more = fade(f, ms, all); break;
        case ANIM_ZOOM: more = zoom(f, g, ms, all); break;
        case ANIM_PUSH: more = push(f, g, ms, all); break;
        case ANIM_CRT:  more = crt(f, g, ms, all); break;
        default:        more = slide(f, g, ms, all);
        }
        if(!more || key_fresh_down()) return;
    }
}

/* an error: the popup shakes once */
static void shake_it(uint16_t const *f, box_t const *r)
{
    static int8_t const at[] = { 3, 4, 1, -3, -3, 0, 2, 2, 0, -1, 0 };
    int last = 0;
    if(r->x0 < 8 || r->x1 > W - 9) return;
    send_outside(f, r);
    uint32_t t0 = cg_ms();
    while(1) {
        unsigned k = (cg_ms() - t0) / 14;
        if(k >= sizeof at) return;
        int d = at[k];
        if(d != last) {
            last = d;
            anim_begin(r->x0 - 4, r->y0, r->x1 + 4, r->y1);
            for(int y = r->y0; y <= r->y1; y++) {
                uint16_t const *n = anim_row(f, y);
                memcpy(row_px + r->x0 - 4, n + r->x0 - 4, (r->x1 - r->x0 + 9) * 2);
                /* (what it uncovers: the dots beside it go on) */
                for(int x = 0; x < d; x++) row_px[r->x0 + x] = n[r->x0 - 2 + (x & 1)];
                for(int x = 0; x < -d; x++) row_px[r->x1 - x] = n[r->x1 + 2 - (x & 1)];
                memcpy(row_px + r->x0 + d, n + r->x0, (r->x1 - r->x0 + 1) * 2);
                anim_put(row_px + r->x0 - 4, r->x1 - r->x0 + 9);
            }
            anim_end();
        }
        anim_step("shake", d, 0);
        if(key_fresh_down()) return;
    }
}

/* ---- the frame */
/* what this frame opens or closes; the frame is the last one from here on */
static bool writes(int k);
static bool caret_here(void) { return m2_blink_shown() || caret_away(); }     /* a text cursor in this frame (on its way: V200CARET) */
static int kind(void)
{
    int k = os_key_last, r = AN_NONE;
    instead = false;
    if(app_was != os_cur_app) { if(app_was != -2) r = AN_APP; }
    else if(dims > dims_was) { if(pan.x1 && k != K_UP && k != K_DOWN) r = AN_POPUP; }
    else if(dims < dims_was) { if(pan_was.x1 && (!dims || (fresh && pan.x1 && memcmp(&pan, &pan_was, sizeof pan)))) r = AN_POPDOWN; }
    else if(!dims && tabs && tabs_was && tabs != tabs_was) r = AN_TAB;
    /* V200ANIMALL: a popup in place of another one: a question after a list, the next question */
    else if(dims && fresh && pan.x1 && pan_was.x1 && k != K_UP && k != K_DOWN && !line_here && !(writes(k) && (m2_line_live || line_was)) && memcmp(&pan, &pan_was, sizeof pan)) { r = AN_POPUP; instead = true; }
    if(!r && theme_was >= 0 && theme_was != theme_cur) r = AN_THEME;
    app_was = (int8_t)os_cur_app;
    dims_was = dims;
    tabs_was = tabs;
    theme_was = (int16_t)theme_cur;
    return r;
}

bool eq_types_something(int k);         /* equation.c: a key that types */
static bool arrow(int k) { return k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT || k == K_PGUP || k == K_PGDOWN; }
static bool moves(int k)
{
    return arrow(k) || k == K_OK || k == K_EXE
        || k == K_BACK || k == K_NEXTTAB || k == K_PREVTAB;
}
/* V200ANIMALL: a key that writes: a digit or a letter while there is a text cursor, or that starts a line. Without one it is a
   shortcut (a menu's number) */
static bool writes(int k) { return k == K_DEL || (!moves(k) && eq_types_something(k)); }
static bool typed(int k) { return writes(k) && (k == K_DEL || m2_line_live || line_here || line_was || caret_here()); }
/* a page of an app's in place of another: most of its rows and its title are new */
static bool new_page(void)
{
    int n = 0, top = 0;
    for(int y = PY0; y <= PY1; y++) if(d1[y] >= 0) { n++; if(y < PY0 + 24) top++; }
    return top >= 8 && 2 * n >= PY1 - PY0;
}
/* V200ANIMALL: the same by the title in the status bar (between SHIFT's place and the battery's): it does not matter how the screen draws itself or which key it was */
static bool new_title(uint16_t const *f)
{
    int n = 0, t = 0;
    for(int y = PY0; y <= PY1; y++) n += d1[y] >= 0;
    if(2 * n < PY1 - PY0) return false;
    for(int y = FR_Y; y < PY0; y++) t += d1[y] >= 0 && memcmp(was + W * y + PX0 + 40, anim_row(f, y) + PX0 + 40, 270 * 2);
    return t >= 6;
}
/* a short fade: a form that moved up, a list at another letter. Never an arrow's or a page key's: rows of icons melted into each other */
static bool melt(uint16_t const *f)
{
    for(uint32_t t0 = cg_ms(), all = small_ms(), last = 0; ; ) {
        uint32_t n = 2 + (cg_ms() - t0) * 8 / all;
        if(n >= 8) return false;
        if(n != last) mix_rest(f, 0, H - 1, (int)n);
        last = n;
        anim_step("wrap", (int)n, 0);
        if(key_fresh_down()) return false;
    }
}

/* a popup's page in place of another in the same panel (deeper, or back): its title and its rows are new */
static bool new_sub(void)
{
    if(!pan.x1 || memcmp(&pan, &pan_was, sizeof pan)) return false;
    int n = 0, top = 0;
    for(int y = pan.y0; y <= pan.y1; y++) if(d1[y] >= 0) { n++; if(y < pan.y0 + 26) top++; }
    return top >= 8 && 2 * n >= pan.y1 - pan.y0;
}

/* the lit tab goes along the bar */
static bool tab_find(uint16_t const *f, int t)
{
    enum { X0 = 26, X1 = 357 };                 /* the tabs: beside them is an arrow, there only while there are more that way */
    uint16_t c = theme_cur ? theme_map(0xffff, TH_ON_TAB) : 0xffff;
    int16_t l[24], r[24];
    int n = PY1 - t + 1;
    if(n > 24) return false;
    /* (above the words: one tab was lit and the other is. When the bar moved on under the lit one, it is the left one both times) */
    uint16_t const *now = anim_row(f, t + 1), *old = was + W * (t + 1);
    if((old[X0 + 80] == c) == (now[X0 + 80] == c) || (old[X1 - 80] == c) == (now[X1 - 80] == c)) return false;
    memcpy(l, d0 + t, n * 2); memcpy(r, d1 + t, n * 2);
    for(int y = t; y <= PY1; y++) {
        uint16_t const *p = anim_row(f, y), *o = was + W * y;
        int a = X0, b = X1;
        while(a <= X1 && p[a] == o[a]) a++;
        while(b > a && p[b] == o[b]) b--;
        d0[y] = (int16_t)a; d1[y] = (int16_t)(a > X1 ? -1 : b);
    }
    bool there = lit_beside(f, c, t, PY1, &tabgl.g.a, &tabgl.g.b);
    memcpy(d0 + t, l, n * 2); memcpy(d1 + t, r, n * 2);
    if(!there) return false;
    tabgl.s = tabgl.g.a;
    tabgl.g.fill = c;
    memset(tabgl.g.ca, 0, sizeof tabgl.g.ca);
    memset(tabgl.g.cb, 0, sizeof tabgl.g.cb);
    tabgl.g.ring = 0;
    tabgl.g.moved = false;
    return true;
}
/* ... by itself, its page there at once (Opening Animations Off) */
static bool tab_glide(uint16_t const *f)
{
    int t = FR_Y + at_bottom(193), all = small_ms();
    diff(f);
    if(!tab_find(f, t)) return false;
    tabgl.on = true;
    send_rest(f, 0, t - 1, NULL);
    for(uint32_t t0 = cg_ms(); ; ) {
        int ms = (int)(cg_ms() - t0) + ANIM_STEP_MS;
        if(ms >= all) return false;
        sel_step(f, &tabgl.g, &tabgl.g.a, &tabgl.s, ms, all);
        anim_step("tab", tabgl.s.x0 - tabgl.g.b.x0, 0);
        if(key_fresh_down()) return false;
    }
}

static bool frame(uint16_t const *f, int r, box_t from, box_t was_lit)
{
    bool const opens = anim_opens(), glides = anim_glides();
    int k = os_key_last, style = set_v[SI_MENUANIM];
    go_t g = { { (int16_t)PX0, (int16_t)PY0, (int16_t)PX1, (int16_t)PY1 }, false, false, false, from };
    bool kept = was && was_ok && full_was == os_full_screen;
    if(!kept) {                         /* (no room for the last frame, or the first one: only what needs none) */
        if(r != AN_POPUP && r != AN_TAB && r != AN_APP) return false;
        style = ANIM_SLIDE;
    }
    box_t d = { 0, 0, 0, 0 };
    tabgl.on = false;
    if(r && !opens) return r == AN_TAB && kept && glides && tabs ? tab_glide(f) : false;
    if(!r) {
        /* V200ANIMALL: what a key did that is no typing. (HOME's shortcut: the app comes at once, not its tile first) */
        bool go_on = fresh && !typed(k) && k != K_SHIFT && k != K_ALPHA && !(view && view_was && !dims);
        bool still = m2_line_live || caret_here();           /* a line is typed, before or now */
        if(at_home ? home_shown && !moves(k) : k == K_HOME) return false;       /* (nor what is closed on the way to HOME) */
        if(!moves(k) && !settle.x1 && !tick && !go_on) return false;
        if(os_cur_app == 0 && !dims && (k == K_LEFT || k == K_RIGHT) && !settle.x1 && (still || !go_on)) return false;     /* Calculate's cursor */
        d = diff(f);
        if(d.y0 < 0) return false;
        bool title = go_on && !dims && !tick && k != K_UP && k != K_DOWN && !settle.x1 && (turned || new_title(f));
        bool ok = k == K_OK || k == K_EXE || (go_on && !arrow(k) && k != K_BACK && k != K_AC && k != K_FORMAT), page = cleared && !dims && (os_cur_app || (go_on && !still)) && (ok || k == K_BACK || (lit_box.x1 && was_lit.x1 && !(ring.x1 && !ring_px) && (k == K_LEFT || k == K_RIGHT))
            || (go_on && !still && !lit_box.x1 && !was_lit.x1 && !ring.x1 && (k == K_LEFT || k == K_RIGHT)));
        sel_t s;
        if(held && ((page && new_page()) || settle.x1)) return false;
        if(tick) return opens ? draw_tick(f, &d) : false;
        if(settle.x1 && !dims) return opens ? settle_in(f, &d) : false;
        /* (a tab's key: the title under the status bar can be the same) */
        if(title || (page && (new_page() || (go_on && (k == K_NEXTTAB || k == K_PREVTAB) && 2 * rows_new >= PY1 - PY0)))) {
            r = AN_PAGE;
            g.left = going_back || k == K_BACK || k == K_LEFT || k == K_PREVTAB || k == K_HOME;
            g.back = g.left;
            g.from = g.left ? lit_box : was_lit;
        }
        else if(dims && (ok || k == K_BACK) && new_sub()) {
            r = AN_PAGE;
            g.left = g.back = going_back || k == K_BACK;
            g.r = (box_t){ (int16_t)(pan.x0 + 5), (int16_t)(pan.y0 + 5), (int16_t)(pan.x1 - 6), (int16_t)(pan.y1 - 6) };
            g.from = g.left ? lit_box : was_lit;
            if(g.from.x0 < g.r.x0) g.from.x0 = g.r.x0;
            if(g.from.x1 > g.r.x1) g.from.x1 = g.r.x1;
        }
        else if(!glides && !opens) return false;
        else if(tog.x1 && d.y0 >= tog.y0 && d.y1 <= tog.y1 && d.x0 >= tog.x0 && d.x1 <= tog.x1) return glides ? slide_switch(f) : false;
        /* the lit row is where it was: the list scrolled under it (a piece of a row's picture was taken for a selector) */
        else if(glides && lit_box.x1 && !memcmp(&lit_box, &was_lit, sizeof lit_box) && scroll(f, &d)) return false;
        /* (a shortcut's: only when both screens name what is lit in them: a number or a mark is no selector) */
        else if(glides && (moves(k) || (lit_box.x1 && was_lit.x1)) && (ring_find(f, &s) || sel_find(f, lit_colour(), page_colour(), FR_Y, PY1, &s))) return glide(f, &s);
        else if(glides && scroll(f, &d)) return false;
        else if(glides && (os_cur_app >= 0 || !at_home) && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT || k == K_EXE || k == K_OK)
                && lit_alone(f, &s, lit_colour(), PY0, FR_Y + at_bottom(193) - 1)) return glide(f, &s);
        /* V200HOMETILE: from one end of a long list to the other, the next screenful: the new page is there at once, whole */
        else if(arrow(k)) { anim_at_once = true; return false; }
        else if(glides && (k == K_OK || k == K_EXE) && os_cur_app && d.y1 - d.y0 < 26 && d.x1 - d.x0 < 200 && d.y1 - d.y0 > 3 && d.x1 - d.x0 > 3) {
            if(d.x1 - d.x0 < 26) return pop_in(f, &d);
            return roll(f, &d);
        }
        /* V200ANIMALL: whatever else a key made of a good part of the screen: a form that went on to its next field, a page of
           text that moved, a list at another letter. Not a line that the arrows go along or AC clears */
        else if(opens && !held && go_on && (rows_new > 60 || (lit_box.x1 && was_lit.x1 && memcmp(&lit_box, &was_lit, sizeof lit_box))) && k != K_AC) return melt(f);
        if(!r || !opens) return false;
    }
    else if(kept && (style == ANIM_FADE || r == AN_THEME || r == AN_TAB)) diff(f);
    if(r == AN_THEME) { style = ANIM_FADE; go(f, &g, style); return false; }
    if(r == AN_POPUP || r == AN_POPDOWN) {
        g.popup = true;
        g.back = r == AN_POPDOWN;
        g.r = g.back ? pan_was : pan;
        /* the row it was opened from, when it is behind it; else out of its own middle */
        if(!g.from.x1) {
            g.from.x0 = (int16_t)(g.r.x0 + (g.r.x1 - g.r.x0) * 3 / 8); g.from.x1 = (int16_t)(g.r.x1 - (g.r.x1 - g.r.x0) * 3 / 8);
            g.from.y0 = (int16_t)(g.r.y0 + (g.r.y1 - g.r.y0) * 3 / 8); g.from.y1 = (int16_t)(g.r.y1 - (g.r.y1 - g.r.y0) * 3 / 8);
        }
        /* (it stays inside the panel's box: what is outside is dimmed with the last frame) */
        box_t *o = &g.from;
        if(o->x0 < g.r.x0) o->x0 = g.r.x0;
        if(o->x1 > g.r.x1) o->x1 = g.r.x1;
        if(o->y0 < g.r.y0) o->y0 = g.r.y0;
        if(o->y1 > g.r.y1) o->y1 = g.r.y1;
        if(o->x1 - o->x0 < 8) { o->x0 = g.r.x0; o->x1 = g.r.x1; }
        if(o->y1 - o->y0 < 4) { o->y0 = (int16_t)((g.r.y0 + g.r.y1) / 2 - 2); o->y1 = (int16_t)(o->y0 + 4); }
        if((g.back || instead) && style != ANIM_FADE) send_outside(f, &g.r);
        go(f, &g, style);
        if(r == AN_POPUP && shake && !key_fresh_down()) shake_it(f, &g.r);
        return false;
    }
    if(r == AN_APP) {
        g.left = g.back = os_cur_app < 0;
        g.from = home_box;
    }
    else if(r == AN_TAB) {
        g.left = g.back = k == K_LEFT || k == K_BACK || k == K_PREVTAB;
        g.from = (box_t){ (int16_t)(g.left ? PX0 : PX1 - 60), (int16_t)(PY1 - 40), (int16_t)(g.left ? PX0 + 60 : PX1), (int16_t)PY1 };
        if(style == ANIM_ZOOM) g.back = false;
    }
    if(!g.from.x1) g.from = (box_t){ (int16_t)(PX0 + 140), (int16_t)(PY0 + 70), (int16_t)(PX1 - 140), (int16_t)(PY1 - 70) };
    if(dims && r == AN_PAGE) {
        send_rest(f, 0, g.r.y0 - 1, NULL);
        send_rest(f, g.r.y1 + 1, H - 1, NULL);
    }
    else if(style != ANIM_FADE) {
        /* the bars first: they stay (a tab bar with its app, but in Slide, as ever) */
        send_box(f, PX0, FR_Y, PX1, FR_Y + 23);
        if(tabs && (r != AN_APP || style == ANIM_SLIDE)) {
            int t = FR_Y + at_bottom(193);
            g.r.y1 = (int16_t)(t - 1);
            if(r == AN_TAB && kept && glides && tab_find(f, t)) tabgl.on = true;
            else send_box(f, PX0, t, PX1, PY1);
        }
    }
    go(f, &g, style);
    return false;
}

int anim_frame(uint16_t const *f, int y0, int y1)
{
    static box_t lit_was;
    int r = kind();
    box_t from = lit_was, before = lit_was;
    bool cut = false;
    rows_new = 0;
    anim_at_once = false;
    /* a popup's list names its own lit row: what it opened from is the screen's */
    if(r == AN_POPDOWN) from = lit_box;
    part0 = y0;
    part1 = y1;
    /* (a held arrow: the selector and the list, nothing else; not with a glide that a key cut short, or a repeat due already) */
    int k = os_key_last, late = key_held_ms() ? key_repeat_left() : -1;
    held = key_held_ms() > 0;
    all_sent = false;
    bool play = !held || (anim_glides() && !r && !gl.on && !tick && !tog.x1 && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT) && (late < 0 || late > HOLD_STEP + HOLD_SPARE));
    if(r || dims) cell.b.x1 = 0;
    if(anim_on() && !none && play && !key_fresh_down()) {
        playing = true;
        anim_group(was && was_ok ? was : NULL, !gl.on);
        cut = frame(f, r, from, before);
        anim_ungroup(cut || all_sent);
        playing = false;
    }
    if(all_sent) for(int y = 0; y < H; y++) if(d1[y] >= 0) memcpy(was + W * y + d0[y], anim_row(f, y) + d0[y], (d1[y] - d0[y] + 1) * 2);
    os_list_end = false;
    if(!cut) gl_drop();
    lit_was = lit_box;
    pan_was = pan;
    ring_was = ring;
    if(!ring_px) ring.x1 = 0;                   /* (a card says it each time it is drawn) */
    if(os_cur_app < 0 && !dims) home_was = home_box; else home_was.x1 = 0;
    anim_viewed = view && view_was;
    if(!dims) { view_was = view; home_shown = at_home; }
    if((r || rows_new > 60) && os_key_last != K_HOME) fresh = false;       /* (a key's first new screen: what comes by itself after it is not its) */
    line_was = line_here;
    view = line_here = at_home = false;
    none = cleared = shake = tick = going_back = turned = false;
    settle.x1 = lit_box.x1 = tog.x1 = 0;        /* (a popup draws its list again without dimming what is behind it again) */
    if(!cut && !all_sent && held && anim_on() && !y0 && y1 == H - 1) {
        owed = f;
        was_ok = false;
        return ANIM_LATER;
    }
    return cut ? ANIM_CUT : all_sent ? ANIM_DONE : ANIM_SEND;
}

/* V200HOLD (theme.c, os_update_rows): may only the rows that changed be sent? A fresh press's step, which is animated, or one
   after a glide that a key cut short (the panel is still in the middle of it), is a whole frame */
bool anim_rows_ok(void) { return !gl.on && (!anim_on() || (((was && was_ok) || owed) && key_held_ms() > 0)); }
void anim_wait(void)
{
    fresh = false;
    int left = owed ? key_repeat_left() : -1;
    if(owed && (left < 0 || left > HOLD_STEP)) anim_keep(owed);
    if(!gl.on || key_fresh_down()) return;
    if(was && was_ok) send_box(was, 0, gl.u.y0, W - 1, gl.u.y1);         /* (all of these rows: a scroll bar beside them too) */
    gl_drop();
}

/* V210PARTERR (parts.c, shut_one): memory is short and no part is left to close. The kept frame and the step's picture, 355 KB, are given
   back, and none are taken again before HOME: screens change without steps until then. In a dark theme with Menu Animations the symbolic maths
   had 21 KB too few beside a form that needs it: "Memory ERROR". false: nothing to give, or a step is being drawn from them */
bool anim_give(void)
{
    if(!anim_held()) return false;
    if(gl.on) {                             /* (a glide that a key cut short: the panel gets its end first) */
        if(was && was_ok) send_box(was, 0, gl.u.y0, W - 1, gl.u.y1);
        gl_drop();
    }
    anim_free();
    return gave = true;
}
