/* V110MYTHEME: custom themes. The file they are in (CG100P.THM, plain text, THEMES.md), and the editor: System >
   Display Settings > Theme > New Theme, or TOOLS on a theme there.

   The file: a theme is a "name=" line and five colours, "background=", "text=", "primary=" (the bar at the top),
   "secondary=" (the tab bar at the bottom), "accent=" (what is lit), each #rrggbb, #rgb or r,g,b. Empty lines and
   lines that start with # or ; are skipped; a line that says nothing known is skipped too and the Theme list says so
   once. The calculator writes a theme back into its own lines: the rest of the file (comments, other themes, lines it
   did not understand) stays as it was typed. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "settings.h"
#include "lang.h"
#include "mytheme.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define THM_FILE "CG100P.THM"
#define THM_MAX  16384
#define THM_HEAD "# CG100+ themes. Colours: #rrggbb or r,g,b\n\n"

extern bopti_image_t img_sys_status;
void calc_save_settings(void);

//--- The file ----------------------------------------------------------------------

static char const *const keys[TC_COUNT] = { "background", "text", "primary", "secondary", "accent" };
static int bad_n, bad_line;             /* the lines skipped, the first one's number */
static bool too_many, too_big;
static int told;                        /* what the Theme list has said already */

static bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static int hexv(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
}

/* s[0..n): #rrggbb, #rgb (the # may be left out) or r,g,b */
static bool colour(char const *s, int n, uint32_t *out)
{
    if(memchr(s, ',', n)) {
        uint32_t c = 0;
        int i = 0;
        for(int k = 0; k < 3; k++) {
            int v = 0, d = 0;
            while(i < n && blank(s[i])) i++;
            while(i < n && s[i] >= '0' && s[i] <= '9' && d < 4) { v = 10 * v + s[i++] - '0'; d++; }
            while(i < n && blank(s[i])) i++;
            if(!d || v > 255 || (k < 2 ? i >= n || s[i++] != ',' : i != n)) return false;
            c = c << 8 | (uint32_t)v;
        }
        *out = c;
        return true;
    }
    if(n && *s == '#') { s++; n--; }
    if(n != 3 && n != 6) return false;
    uint32_t c = 0;
    for(int i = 0; i < n; i++) {
        int v = hexv(s[i]);
        if(v < 0) return false;
        c = n == 3 ? c << 8 | (uint32_t)(v * 17) : c << 4 | (uint32_t)v;
    }
    *out = c;
    return true;
}

/* a new theme's colours that the file does not give: a white page, black or white text, everything else as the one before */
static void fill_in(theme_def_t *d, int got)
{
    if(!(got & 1)) d->c[TC_BG] = 0xFFFFFF;
    if(!(got & 2)) {
        uint32_t b = d->c[TC_BG];
        d->c[TC_TEXT] = ((b >> 16) * 3 + (b >> 8 & 255) * 6 + (b & 255)) / 10 > 127 ? 0x000000 : 0xFFFFFF;
    }
    for(int i = TC_PRIMARY; i < TC_COUNT; i++) if(!(got >> i & 1)) d->c[i] = d->c[i - 1];
}

/* the themes of the text s in d, where each one's lines are in at (its first byte, the one after its last) */
static int parse(char const *s, int len, theme_def_t *d, int (*at)[2])
{
    int n = 0, line = 0, got = 0;
    bad_n = bad_line = 0;
    too_many = false;
    int i = len >= 3 && !memcmp(s, "\xef\xbb\xbf", 3) ? 3 : 0;
    while(i < len) {
        int a = i, e;
        while(i < len && s[i] != '\n') i++;
        e = i;
        if(i < len) i++;
        int next = i, start = a;
        line++;
        while(a < e && blank(s[a])) a++;
        while(e > a && blank(s[e - 1])) e--;
        if(a == e || s[a] == '#' || s[a] == ';') continue;
        char const *eq = memchr(s + a, '=', e - a);
        int k = -2;                     /* the key: -1 name, 0 to 4 a colour, -2 none known */
        uint32_t c = 0;
        int v = 0;
        if(eq) {
            int w = (int)(eq - s) - a;
            while(w && blank(s[a + w - 1])) w--;
            v = (int)(eq - s) + 1;
            while(v < e && blank(s[v])) v++;
            for(int q = -1; q < TC_COUNT; q++) {
                char const *key = q < 0 ? "name" : keys[q];
                int m = 0;
                while(m < w && key[m] && (s[a + m] | 32) == key[m]) m++;
                if(m == w && !key[m]) k = q;
            }
            if(k >= 0 && !colour(s + v, e - v, &c)) k = -2;
            if(k == -1 && v >= e) k = -2;
        }
        if(k == -2) {
            if(!bad_n++) bad_line = line;
            continue;
        }
        if(k == -1 || !n) {
            /* (a colour before any name: a theme with no name yet) */
            if(n) fill_in(&d[n - 1], got);
            if(n == TH_CUSTOMS) { too_many = true; break; }
            got = 0;
            at[n][0] = start;
            theme_def_t *t = &d[n++];
            memset(t, 0, sizeof *t);
            if(k == -1) {
                int m = 0;
                for(int q = v; q < e && m < TH_NAME - 1; q++) t->name[m++] = s[q] >= 32 && s[q] < 127 ? s[q] : '?';
            }
            else snprintf(t->name, TH_NAME, "Custom %d", n);
        }
        if(k >= 0) { d[n - 1].c[k] = c; got |= 1 << k; }
        at[n - 1][1] = next;
    }
    if(n && !too_many) fill_in(&d[n - 1], got);
    return n;
}

/* the whole file (free it), its length; NULL and 0: none, or it cannot be read */
static char *slurp(int *len)
{
    *len = 0;
    int size = file_size(THM_FILE);
    too_big = size > THM_MAX;
    if(size <= 0 || too_big) return NULL;
    char *s = malloc(size + 1);
    if(!s) return NULL;
    int n = file_read(THM_FILE, s, size);
    if(n <= 0) { free(s); return NULL; }
    /* (the OS keeps an even number of bytes: a 0 may follow the text) */
    while(n && !s[n - 1]) n--;
    s[n] = 0;
    *len = n;
    return s;
}

int mytheme_load(void)
{
    theme_def_t *d = theme_def(TH_CUSTOM);
    if(!d) return 0;
    int len, at[TH_CUSTOMS][2], n = 0;
    bool was = busy_quiet;
    busy_quiet = true;                  /* (a read nobody asked for: no busy icon, not even the OS's) */
    char *s = slurp(&len);
    busy_quiet = was;
    bad_n = 0;
    too_many = false;
    if(s) n = parse(s, len, d, at);
    free(s);
    theme_customs_set(n);
    return n;
}

void mytheme_note(void (*behind)(void))
{
    int now = too_big ? -1 : bad_n * 1000 + bad_line + too_many * 500000;
    if(now == told) return;
    told = now;
    char l[32];
    if(too_big) popup_message(THM_FILE " is too big:", "16 KB at most", behind);
    else if(bad_n) {
        snprintf(l, sizeof l, bad_n == 1 ? "Line %d of" : "%d lines (first: %d) of", bad_n == 1 ? bad_line : bad_n, bad_line);
        popup_message3(l, THM_FILE, "skipped: not understood", behind);
    }
    else if(too_many) popup_message(THM_FILE ":", "only the first 6 are shown", behind);
}

/* theme slot (-1: a new one) written as d, or taken out (d NULL). The theme's place, or -1: not saved */
static int store(int slot, theme_def_t const *d)
{
    int len, at[TH_CUSTOMS][2], n = 0;
    char *s = slurp(&len);
    if(too_big || (!s && file_size(THM_FILE) > 0)) { free(s); return -1; }
    theme_def_t *all = malloc(TH_CUSTOMS * sizeof *all);
    char *o = malloc(len + 256);
    int r = -1;
    if(all && o) {
        if(s) n = parse(s, len, all, at);
        /* (the file is not the one the list was made from: nothing in it is written over) */
        if(slot >= 0 && (slot >= n || strcmp(all[slot].name, theme_def(TH_CUSTOM + slot)->name))) slot = d ? -1 : TH_CUSTOMS;
        if(slot < TH_CUSTOMS && (slot >= 0 || n < TH_CUSTOMS)) {
            int a = slot >= 0 ? at[slot][0] : n ? at[n - 1][1] : len, b = slot >= 0 ? at[slot][1] : a, m = 0;
            if(!len) m = snprintf(o, 256, "%s", THM_HEAD);
            memcpy(o + m, s ? s : "", a);
            m += a;
            if(d) {
                if(slot < 0 && a) m += snprintf(o + m, 4, o[m - 1] == '\n' ? "\n" : "\n\n");
                m += snprintf(o + m, 32, "name=%s\n", d->name);
                for(int i = 0; i < TC_COUNT; i++) m += snprintf(o + m, 32, "%s=#%06lx\n", keys[i], (unsigned long)d->c[i]);
            }
            memcpy(o + m, s ? s + b : "", len - b);
            m += len - b;
            if(m <= THM_MAX && file_write_exact(THM_FILE, o, m) == 0) r = slot >= 0 ? slot : n;
        }
    }
    free(o); free(all); free(s);
    if(r >= 0) mytheme_load();
    return r;
}

bool mytheme_delete(int t, void (*behind)(void))
{
    if(store(t - TH_CUSTOM, NULL) >= 0) return true;
    popup_message("Can't delete the theme:", "storage can't be written", behind);
    return false;
}

//--- The editor ------------------------------------------------------------------------

static char const *const names[TC_COUNT + 1] = { "Background", "Text", "Primary", "Secondary", "Accent", "Name" };
static char const *const roles[TC_COUNT + 1] = {
    "The page behind everything", "Letters, numbers and lines", "The bar at the top",
    "The tab bar at the bottom", "What is selected", "Its name in the Theme list",
};
static theme_def_t *E;                  /* the theme being edited (TH_EDIT's) */
static int row;

static uint16_t raw_c(uint16_t c)       /* (never one of the theme layer's tags: a raw box keeps its colours) */
{
    if(c == TH_T_SHADOW || c == TH_T_EDGE) return 0x00e2;
    return c >= 0x0040 && c <= 0x00e0 && !(c & 0x1f) ? c ^ 0x0001 : c == TH_T_SEL_INK || c == TH_T_BLK_INK ? c ^ 0x0020 : c;
}
static uint16_t c565(uint32_t c) { return raw_c((uint16_t)((c >> 8 & 0xf800) | (c >> 5 & 0x07e0) | (c >> 3 & 0x1f))); }
static void box(int x, int y, int w, int h, uint16_t c) { drect(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + h - 1, raw_c(c)); }
static void txt(int x, int y, osfont_t f, uint16_t c, char const *s) { os_text(FR_X + x, FR_Y + y, f, c, s); }
static void raw(int x, int y, int w, int h) { theme_raw_rect(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + h - 1); }

/* a colour in its frame (as Casio's Plot Color swatch: 28 x 17) */
static void swatch(int x, int y, uint32_t c, uint16_t edge)
{
    drect(FR_X + x, FR_Y + y, FR_X + x + 27, FR_Y + y + 16, edge);
    box(x + 1, y + 1, 26, 15, c565(c));
    raw(x + 1, y + 1, 26, 15);
}

/* a small calculator screen in the theme: bars, a list with its lit row, a popup, tabs */
#define SW 140
#define SH 112
static void sample(int x, int y)
{
    palette_t const *p = theme_pal(TH_EDIT);
    uint16_t b2 = theme_bar2(TH_EDIT, false), i2 = theme_bar2(TH_EDIT, true);
    drect(FR_X + x - 1, FR_Y + y - 1, FR_X + x + SW, FR_Y + y + SH, OS_BLACK);
    box(x, y, SW, SH, p->bg);
    box(x, y, SW, 13, p->bar);
    txt(x + 4, y + 1, OSF_SMALL, raw_c(p->bar_ink), "CG100+");
    txt(x + 4, y + 16, OSF_SMALL, raw_c(p->accent), "Title");
    txt(x + 6, y + 30, OSF_SMALL, raw_c(p->ink), "Text 123");
    box(x, y + 43, SW, 14, p->sel);
    txt(x + 6, y + 45, OSF_SMALL, raw_c(p->sel_ink), "Selected");
    txt(x + 6, y + 60, OSF_SMALL, raw_c(p->ink), "x+y=5");
    txt(x + 6, y + 74, OSF_SMALL, raw_c(p->muted), "Hint");
    box(x + 68, y + 24, 66, 64, p->ink);
    box(x + 70, y + 26, 62, 60, p->bg);
    txt(x + 74, y + 29, OSF_SMALL, raw_c(p->ink), "Menu");
    box(x + 72, y + 43, 58, 14, p->sel);
    txt(x + 76, y + 45, OSF_SMALL, raw_c(p->sel_ink), "Edit");
    txt(x + 76, y + 60, OSF_SMALL, raw_c(p->ink), lang_fit("Delete", OSF_SMALL, 52));
    box(x, y + SH - 14, SW, 14, b2);
    bool lit = theme_contrast(p->sel, b2) > theme_contrast(p->bg, b2);      /* (theme_set's active tab) */
    box(x + 4, y + SH - 14, 44, 12, lit ? p->sel : p->bg);
    txt(x + 14, y + SH - 13, OSF_SMALL, raw_c(lit ? p->sel_ink : p->ink), "Tab");
    txt(x + 64, y + SH - 13, OSF_SMALL, raw_c(i2), "Tab");
    raw(x, y, SW, SH);
}
#define SX at_right(238)
#define SY 52

/* what a line under the colours says: a warning first (the colour is kept; what is shown is moved: theme_derive) */
static char const *foot(int i)
{
    if(theme_contrast(c565(E->c[TC_TEXT]), c565(E->c[TC_BG])) < 45) return "Hard to read on this Background: adjusted";
    if(i == TC_ACCENT && theme_contrast(c565(E->c[TC_ACCENT]), c565(E->c[TC_BG])) < 14) return "Too close to Background: adjusted";
    return roles[i];
}

static void page(char const *title)
{
    os_clear();
    os_status(&img_sys_status);
    txt(0, 24, OSF_MATH, 0x001f, title);
}

void mytheme_files(void)
{
    static char const *const l[9] = {
        "Your themes are text in CG100P.THM",
        "To share one, copy its lines. A theme:",
        "name=Ocean", "background=#081828", "text=#e0f0ff", "primary=#103050", "secondary=#0a2038", "accent=64,192,240",
        "Colours: #rrggbb or r,g,b. 6 at most",
    };
    page("Theme Files");
    for(int i = 0; i < 9; i++) {
        bool in = i > 1 && i < 8;
        txt(in ? 24 : 8, 48 + 18 * i, OSF_MENU, in ? 0x001f : OS_BLACK, l[i]);
    }
    dupdate();
    key_wait_release();
    key_wait();
}

static void draw_edit(void)
{
    page("Edit Theme");
    for(int i = 0; i <= TC_COUNT; i++) {
        int y = 48 + 24 * i;
        bool hl = i == row;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + at_right(229), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + at_right(229), FR_Y + y + 23);
        }
        char v[12];
        char const *s = v;
        if(i < TC_COUNT) {
            swatch(8, y + 4, E->c[i], fg);
            snprintf(v, sizeof v, "%06lX", (unsigned long)E->c[i]);
        }
        else s = E->name;
        txt(i < TC_COUNT ? 44 : 8, y + 3, OSF_MENU, fg, names[i]);
        txt(at_right(224) - os_text_width(OSF_MENU, s), y + 3, OSF_MENU, fg, s);
    }
    sample(SX, SY);
    txt(8, at_bottom(195), OSF_MENU, OS_BLACK, foot(row));
}

/* the colour picker: a wheel (hue round it, stronger to its edge) and a brightness bar */
#define WR 56                           /* the wheel's radius */
#define WD (2 * WR + 1)
#define WX 10
#define WY 58
static uint16_t *wheel;                 /* its pixels at full brightness; 1: outside it */
static struct { int i, x, y, v, n; char hex[7]; } P;

static int root(int n)
{
    int r = 0;
    for(int b = 1 << 14; b; b >>= 1) if((r + b) * (r + b) <= n) r += b;
    return r;
}
static uint32_t at_wheel(int x, int y, int v)
{
    /* (whole numbers: 12,769 of them each time the wheel is made; the angle within 0.1 degree) */
    int r = root(65025 * (x * x + y * y)) / WR;
    int a = x < 0 ? -x : x, b = y < 0 ? -y : y;
    int q = (a > b ? b : a) * 1024 / (a > b ? a : b ? b : 1);
    int h = (45 * q + (q * (1024 - q) >> 10) * (14364 + (3890 * q >> 10)) / 1024 + 512) >> 10;
    if(b > a) h = 90 - h;
    if(x < 0) h = 180 - h;
    if(y > 0 && h) h = 360 - h;
    return theme_hsv(h % 360, r > 255 ? 255 : r, v);
}
static void wheel_make(void)
{
    wheel = malloc(WD * WD * 2);
    if(!wheel) return;
    for(int y = -WR; y <= WR; y++)
        for(int x = -WR; x <= WR; x++)
            wheel[(y + WR) * WD + x + WR] = x * x + y * y > WR * WR + WR ? 1 : c565(at_wheel(x, y, 255));
}
/* where the colour is on the wheel */
static void to_wheel(uint32_t c)
{
    int h, s;
    theme_to_hsv(c, &h, &s, &P.v);
    P.x = (int)floor(cos(h * .017453292519943) * s * WR / 255 + .5);
    P.y = (int)-floor(sin(h * .017453292519943) * s * WR / 255 + .5);
}

static void draw_pick(void)
{
    uint16_t bg = raw_c(theme_pal(TH_EDIT)->bg);
    page(names[P.i]);
    if(wheel) {
        for(int y = 0; y < WD; y++) {
            uint16_t *q = gint_vram + DWIDTH * (FR_Y + WY + y) + FR_X + WX;
            uint16_t const *w = wheel + WD * y;
            for(int x = 0; x < WD; x++) q[x] = w[x] == 1 ? bg : w[x];
        }
        /* the mark: a white ring in a black one, seen on every colour */
        int cx = WX + WR + P.x, cy = WY + WR + P.y;
        for(int y = -5; y <= 5; y++)
            for(int x = -5; x <= 5; x++) {
                int r = x * x + y * y;
                if(r >= 9 && r <= 30) gint_vram[DWIDTH * (FR_Y + cy + y) + FR_X + cx + x] = r < 18 ? OS_WHITE : OS_BLACK;
            }
        raw(WX - 5, WY - 5, WD + 10, WD + 10);
        for(int k = 0; k < 5; k++) {    /* (the mark may stand 5 pixels over the wheel's box: the page there is raw too) */
            uint16_t *v = gint_vram + DWIDTH * FR_Y + FR_X;
            for(int j = -5; j < WD + 5; j++) {
                uint16_t *e[4] = { v + DWIDTH * (WY - 5 + k) + WX + j, v + DWIDTH * (WY + WD + k) + WX + j,
                                   v + DWIDTH * (WY + j) + WX - 5 + k, v + DWIDTH * (WY + j) + WX + WD + k };
                int ox[4] = { j, j, k - 5, WD + k }, oy[4] = { k - 5, WD + k, j, j };
                for(int q = 0; q < 4; q++) {
                    int dx = ox[q] - WR - P.x, dy = oy[q] - WR - P.y, r = dx * dx + dy * dy;
                    if(r < 9 || r > 30) *e[q] = bg;
                }
            }
        }
    }
    /* brightness: this colour from bright (top) to black */
    int bx = 138, by = WY + 14, bh = WD - 28;
    drect(FR_X + bx - 1, FR_Y + by - 1, FR_X + bx + 14, FR_Y + by + bh, OS_BLACK);
    int h, s, v;
    theme_to_hsv(at_wheel(P.x, P.y, 255), &h, &s, &v);
    for(int y = 0; y < bh; y++) box(bx, by + y, 14, 1, c565(theme_hsv(h, s, 255 - 255 * y / (bh - 1))));
    raw(bx, by, 14, bh);
    int my = by + (255 - P.v) * (bh - 1) / 255;
    for(int k = 0; k < 5; k++) drect(FR_X + bx + 17 + k, FR_Y + my - k, FR_X + bx + 17 + k, FR_Y + my + k, OS_BLACK);
    txt(bx + 2, WY - 6, OSF_MENU, OS_BLACK, "+");
    txt(bx + 2, WY + WD - 13, OSF_MENU, OS_BLACK, "-");
    /* the colour as it is, its hex number */
    swatch(185, WY + 10, E->c[P.i], OS_BLACK);
    char t[8];
    if(P.n) snprintf(t, sizeof t, "%s_", P.hex);
    else snprintf(t, sizeof t, "%06lX", (unsigned long)E->c[P.i]);
    txt(199 - os_text_width(OSF_MENU, t) / 2, WY + 34, OSF_MENU, OS_BLACK, t);
    sample(SX, SY);
    txt(8, at_bottom(177), OSF_MENU, 0x001f, "Arrows and + -, or type its number: 0-9 A-F");
    txt(8, at_bottom(195), OSF_MENU, OS_BLACK, foot(P.i));
}

static int hex_key(int k)
{
    static uint8_t const hk[16] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9,
        K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP };    /* (A to F: the keys with those letters) */
    for(int i = 0; i < 16; i++) if(hk[i] == k) return i;
    return -1;
}

static void show_edit(void) { theme_derive(TH_EDIT); theme_set(TH_EDIT); }

/* colour i picked; false: left with HOME */
static bool pick(int i)
{
    uint32_t was = E->c[i];
    memset(&P, 0, sizeof P);
    P.i = i;
    to_wheel(was);
    wheel_make();
    bool ok = true;
    key_wait_release();
    while(1) {
        draw_pick();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { ok = false; break; }
        int h = hex_key(k);
        if(h >= 0) {
            P.hex[P.n++] = "0123456789ABCDEF"[h];
            P.hex[P.n] = 0;
            if(P.n < 6) continue;
        }
        else if(k == K_DEL && P.n) { P.hex[--P.n] = 0; continue; }
        else if(k == K_BACK || k == K_AC) {
            if(P.n) { P.n = 0; continue; }          /* (the typing first) */
            E->c[i] = was;
            show_edit();
            break;
        }
        else if((k == K_OK || k == K_EXE) && P.n != 3) {
            if(P.n) continue;                       /* (a number half typed) */
            break;
        }
        if(P.n) {                                   /* 6 letters, or 3 and OK */
            colour(P.hex, P.n, &E->c[i]);
            P.n = 0;
            to_wheel(E->c[i]);
            show_edit();
            continue;
        }
        int x = P.x, y = P.y, v = P.v;
        if(k == K_LEFT) P.x -= 4;
        else if(k == K_RIGHT) P.x += 4;
        else if(k == K_UP) P.y -= 4;
        else if(k == K_DOWN) P.y += 4;
        else if(k == K_PLUS || k == K_PGUP) P.v = P.v + 16 > 255 ? 255 : P.v + 16;
        else if(k == K_MINUS || k == K_PGDOWN) P.v = P.v == 255 ? 240 : P.v < 16 ? 0 : P.v - 16;
        else continue;
        if(P.v != v) key_hold_on();             /* V200HOLD: brighter and darker while held */
        if(P.x != x || P.y != y) {
            if(P.x > -2 && P.x < 2) P.x = 0;        /* (the middle, white and greys, can be met from anywhere) */
            if(P.y > -2 && P.y < 2) P.y = 0;
            int r = root(P.x * P.x + P.y * P.y);
            if(r > WR) { P.x = P.x * WR / r; P.y = P.y * WR / r; }
            if(P.v < 48) P.v = 128;                 /* (black is black all over the wheel: a colour to be seen) */
        }
        if(P.x == x && P.y == y && P.v == v) continue;
        E->c[i] = at_wheel(P.x, P.y, P.v);
        show_edit();
    }
    free(wheel);
    wheel = NULL;
    return ok;
}

/* the calculator's own screens in the theme, whole: HOME, a popup over it, System's list; any key the next */
static void preview(void)
{
    static char const *const items[4] = { "Preview", "Copy Colours From", "Save", "Exit" };
    popitem_t it[4];
    memset(it, 0, sizeof it);
    for(int i = 0; i < 4; i++) it[i].label = items[i];
    for(int n = 0; n < 3; n++) {
        if(n == 0 && home_preview) home_preview();
        else if(n == 1) popup_draw("Tools", it, 4, 1, home_preview);
        else sys_preview();
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_HOME) return;
    }
}

static int free_name(char *out)
{
    for(int n = 1; ; n++) {
        snprintf(out, TH_NAME, "Custom %d", n);
        int i = 0;
        while(i < theme_customs() && strcmp(theme_def(TH_CUSTOM + i)->name, out)) i++;
        if(i == theme_customs()) return n;
    }
}

int mytheme_edit(int from, bool copy, bool *home, void (*behind)(void))
{
    *home = false;
    if(copy && theme_customs() >= TH_CUSTOMS) {
        popup_message("6 custom themes at most:", "delete one first", behind);
        return -1;
    }
    E = theme_def(TH_EDIT);
    if(!E) return -1;
    theme_def_of(from, E);
    if(copy) free_name(E->name);
    else snprintf(E->name, TH_NAME, "%s", theme_def(from)->name);
    theme_def_t was = *E;
    int slot = copy ? -1 : from - TH_CUSTOM;
    row = 0;
    show_edit();
    key_wait_release();
    while(1) {
        draw_edit();
        dupdate();
        int k = key_wait();
        bool save = false;
        if(k == K_UP || k == K_DOWN) row = list_step(k, row, TC_COUNT + 1);     /* V200HOLD */
        if(k == K_OK || k == K_EXE || k == K_RIGHT) {
            if(row < TC_COUNT) { if(!pick(row)) *home = true; }
            else {
                char n[TH_NAME];
                snprintf(n, sizeof n, "%s", E->name);
                popup_filename_end = true;
                if(popup_filename("Theme Name", n, TH_NAME - 1, draw_edit)) strcpy(E->name, n);
                popup_filename_end = false;
            }
        }
        if(k == K_TOOLS) {
            static char const *const tools[3] = { "Preview", "Copy Colours From", "Save" };
            int p = popup_menu("Tools", tools, 3, draw_edit);
            if(p == 0) preview();
            if(p == 1) {
                int n = theme_count + theme_customs();
                popitem_t *it = calloc(n, sizeof *it);
                for(int i = 0; it && i < n; i++) it[i].label = theme_pal(i < theme_count ? i : TH_CUSTOM + i - theme_count)->name;
                int c = it ? popup_list("Copy Colours From", it, n, 0, draw_edit) : -1;
                free(it);
                if(c >= 0) { theme_def_of(c < theme_count ? c : TH_CUSTOM + c - theme_count, E); show_edit(); }
            }
            save = p == 2;
        }
        bool changed = memcmp(&was, E, sizeof was) != 0;
        if(k == K_HOME || os_home_forced() >= 0) { *home = true; save = changed; }      /* (HOME keeps the work) */
        if(k == K_BACK || k == K_LEFT) {
            if(!changed) return -1;
            static char const *const yn[2] = { "Save", "Don't Save" };
            int p = popup_plain("Save Theme?", yn, 2, draw_edit);
            if(p == 1) return -1;
            save = p == 0;
        }
        if(save) {
            int r = store(slot, E);
            if(r >= 0) return TH_CUSTOM + r;
            popup_message("Can't save the theme:", "storage can't be written", draw_edit);
        }
        if(*home) return -1;
    }
}
