/* EACT3: cards and the bar of keys (cards.h) */
#include "cards.h"
#include "gt.h"
#include "cudb.h"
#include "theme.h"
#include "catalog.h"
#include <stdlib.h>
#include <string.h>

static void dot(int x, int y, uint16_t c, int c0, int c1)
{
    if(x >= 0 && x < FR_W && y >= c0 && y <= c1 && y >= 0 && y < FR_H) gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}
void card_fill(int x0, int y0, int x1, int y1, uint16_t c, int c0, int c1)
{
    if(y0 < c0) y0 = c0;
    if(y1 > c1) y1 = c1;
    for(int y = y0; y <= y1; y++) for(int x = x0; x <= x1; x++) dot(x, y, c, c0, c1);
}
/* the first column of row d (from the top or bottom edge) of a corner of radius r */
static int corner(int d, int r)
{
    for(int x = 0; x < r; x++) if((r - x) * (r - x) + (r - d) * (r - d) <= r * r + r / 2) return x;
    return r;
}
void card_frame(int x0, int y0, int x1, int y1, bool on, int c0, int c1)
{
    int const r = 6, w = on ? 2 : 1;
    uint16_t const edge = on ? OS_BLACK : CARD_EDGE, in = on ? CARD_FILL : OS_WHITE;
    for(int y = y0 < c0 ? c0 : y0; y <= y1 && y <= c1; y++) {
        int d = y - y0 < y1 - y ? y - y0 : y1 - y, a = d < r ? corner(d, r) : 0;
        int b = d < w ? 9999 : d - w < r - w ? w + corner(d - w, r - w) : w;     /* (the inside's) */
        for(int x = x0 + a; x <= x1 - a; x++) dot(x, y, x - x0 < b || x1 - x < b ? edge : in, c0, c1);
    }
}

int card_text(int x, int y, int w, uint16_t c, bool bold, char const *s, int c0, int c1)
{
    char t[100];
    snprintf(t, sizeof t, "%s", s);
    if(w > 0 && os_text_raw_width(OSF_MENU, t) + bold > w) {
        int room = w - bold - os_text_raw_width(OSF_MENU, "..."), at = (int)strlen(t);
        while(at > 0 && os_text_raw_width(OSF_MENU, t) > room) {
            int k = 0, last = 0;
            while(k < at) { last = k; k += cudb_char_len(t + k); }
            t[at = last] = 0;
        }
        if(at < (int)sizeof t - 4) strcat(t, "...");
    }
    int tw = os_text_raw_width(OSF_MENU, t) + bold;
    /* (a row cut by the status bar is drawn whole, the bar goes over it) */
    if(y > 0 && y <= c1 && y + 17 >= c0) for(int b = 0; b <= bold; b++) os_text_raw(FR_X + x + b, FR_Y + y, OSF_MENU, c, t);
    return x + tw;
}

/* which choice a key is (0 up), counted from the top of the whole list as Casio's popups do (popup.c pick_key):
   1 to 9, 0 the tenth, then A to E with ALPHA; -1: none */
int card_key(int k, int n)
{
    static uint8_t const keys[15] = { K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_0, K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE };
    bool const alpha = keypad_mod() == 2 || keypad_mod() == 3;
    if(!os_extras) return -1;
    for(int i = alpha ? 10 : 0; i < (alpha ? 15 : 10) && i < n; i++) if(k == keys[i]) return i;
    return -1;
}
int card_number(int x, int y, int i, uint16_t ink, uint16_t bg, int c0, int c1)
{
    static uint8_t const wide[15] = { 5, 3, 2, 1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 3, 5 };
    if(popup_num_dx() || !os_extras || i > 14) return 0;       /* (Settings > Show Option Numbers off) */
    char const t[2] = { i < 9 ? '1' + i : i == 9 ? '0' : 'A' + i - 10, 0 };
    for(int r = 0; r < 15; r++) for(int c = wide[r]; c < 15 - wide[r]; c++) dot(x + c, y + r, ink, c0, c1);
    if(y + 3 >= c0 && y + 12 <= c1) os_text_raw(FR_X + x + (16 - os_text_raw_width(OSF_SMALL, t)) / 2, FR_Y + y + 3, OSF_SMALL, bg, t);
    return 19;
}

int card_cap(int x, int y, char const *key, uint16_t ink, uint16_t bg)
{
    bool tab = !strcmp(key, "~"), lr = !strcmp(key, "<>");
    int w = tab ? 20 : lr ? 26 : os_text_raw_width(OSF_SMALL, key) + 9;
    #define D(px, py) dot(x + (px), y + (py), ink, 0, FR_H - 1)
    for(int r = 0; r < 16; r++) {
        int a = r == 0 || r == 15 ? 2 : r == 1 || r == 14 ? 1 : 0;
        for(int i = a; i < w - a; i++) dot(x + i, y + r, r == 0 || (r >= 13 && r != 14) || i <= a || i >= w - 1 - a ? ink : bg, 0, FR_H - 1);
    }
    if(tab) {
        for(int i = 4; i <= 11; i++) { D(i, 6); D(i, 7); }
        for(int i = 0; i < 4; i++) for(int j = 3 + i; j <= 10 - i; j++) D(8 + i, j);
        for(int j = 2; j <= 11; j++) { D(14, j); D(15, j); }
    }
    else if(lr) for(int i = 0; i < 4; i++) for(int j = -i; j <= i; j++) { D(5 + i, 7 + j); D(20 - i, 7 + j); }
    else os_text_raw(FR_X + x + 5, FR_Y + y + 2, OSF_SMALL, ink, key);
    #undef D
    return w;
}

void card_hints(char const *const *h)
{
    /* (not drect, and no white in the third row: theme.c finds an open tab by that) */
    card_fill(0, CARD_BAR, FR_W - 1, FR_H - 1, OS_BLACK, 0, FR_H - 1);
    int x = 6, y = CARD_BAR + 4;
    for(; h[0]; h += 2) {
        int tw = os_text_width(OSF_MENU, h[1]), kw = !strcmp(h[0], "~") ? 20 : !strcmp(h[0], "<>") ? 26 : os_text_raw_width(OSF_SMALL, h[0]) + 9;
        if(x + kw + 4 + tw > FR_W - 2) break;
        x += card_cap(x, y, h[0], OS_WHITE, OS_BLACK) + 4;
        os_text(FR_X + x, FR_Y + y - 1, OSF_MENU, OS_WHITE, h[1]);
        x += tw + 10;
    }
}

void card_chevron(int x, int y, uint16_t c, bool back)
{
    for(int i = 0; i < 5; i++) for(int k = 0; k < 2; k++) {
        int a = (back ? 4 - i : i) + k;
        dot(x + a, y + i, c, 0, FR_H - 1);
        dot(x + a, y + 8 - i, c, 0, FR_H - 1);
    }
}

/* (Financial, Geometry) */
void card_box(int x0, int y0, int x1, int y1, int r, int w, uint16_t edge, uint16_t in)
{
    for(int y = y0; y <= y1; y++) {
        int d = y - y0 < y1 - y ? y - y0 : y1 - y, a = d < r ? corner(d, r) : 0;
        drect(FR_X + x0 + a, FR_Y + y, FR_X + x1 - a, FR_Y + y, edge);
        if(d < w) continue;
        int b = w + (d - w < r - w ? corner(d - w, r - w) : 0);
        if(in != edge) drect(FR_X + x0 + b, FR_Y + y, FR_X + x1 - b, FR_Y + y, in);
    }
}
uint16_t card_lit(void) { return theme_cur ? TH_T_SEL : OS_BLACK; }
uint16_t card_lit_ink(void) { return theme_cur ? TH_T_SEL_INK : OS_WHITE; }
int card_say(int x, int y, osfont_t f, uint16_t c, int where, char const *s)
{
    int w = os_text_width(f, s);
    os_text(FR_X + x - (where == 1 ? w / 2 : where ? w : 0), FR_Y + y, f, c, s);
    return w;
}
void card_head(char const *t, char const *right)
{
    drect(FR_X + 24, FR_Y, FR_X + FR_W - 1, FR_Y + 22, OS_BLACK);
    card_say(40, 3, OSF_MENU, OS_WHITE, 0, t);
    if(right) card_say(FR_W - 7, 3, OSF_MENU, OS_WHITE, 2, right);
    keypad_mod_icon(FR_X + 16, FR_Y);
}

//--- something typed -------------------------------------------------------------------------------

/* rows it needs over and under a line of digits */
static void over_under(expr_t const *e, int *w, int *hi, int *lo)
{
    int up = 0, dn = 0;
    *w = *hi = *lo = 0;
    if(m2_empty(e)) return;
    m2_measure(e, w, &up, &dn);
    if(up > 8) *hi = up - 2;
    if(dn > 22) *lo = dn - 20;
}
int card_tall(expr_t const *e)
{
    int w, hi, lo;
    over_under(e, &w, &hi, &lo);
    return hi + lo > 90 ? 114 : 24 + hi + lo;
}
void card_field(int x, int y, int w, int tall, expr_t const *e, cursor_t const *c)
{
    int ew, hi, lo;
    card_fill(x, y, x + w - 1, y + tall - 1, OS_WHITE, 0, FR_H - 1);
    if(m2_empty(e)) { if(c) card_fill(x, y + 1, x + 2, y + 22, OS_BLACK, 0, FR_H - 1); return; }
    over_under(e, &ew, &hi, &lo);
    if(!hi && !lo) { field_flat(e, c, x, x + w - 1, y); return; }
    /* a fraction or a root: the whole of it, and the end of a long one */
    int y0, y1, x0, x1, over = c && ew + 6 > w && (c->e != e || c->pos > e->n / 2) ? ew + 6 - w : 0;
    m2_clip_get(&y0, &y1, &x0, &x1);
    m2_clip(y, y + tall - 1);
    m2_clip_x(x, x + w - 1);
    m2_draw(e, x - over, y + hi, c);
    m2_clip(y0, y1);
    m2_clip_x(x0, x1);
}
int card_strip(char const *name, char const *what, int tall)
{
    int x0 = at_mid_x(4), y1 = at_bottom(190), y0 = y1 - tall - 30;
    card_box(x0, y0, x0 + 375, y1, 7, 2, OS_BLACK, OS_WHITE);
    card_say(x0 + 12, y0 + 4, OSF_MENU, OS_BLACK, 0, name);
    if(what) card_say(x0 + 364, y0 + 4, OSF_MENU, OS_BLACK, 2, what);
    return y0 + 25;
}
