/* THEME1: CG100+'s themes. A theme is one palette table (theme.c, palettes[]).

   How it works: every screen is still drawn in Casio's own colours (white
   page, black text, Casio's blue, the graph colours...), so VRAM, the screen
   tests and the Light theme are exactly as before. The palette is applied on
   the way to the display: dupdate() and cg_update_rect() are wrapped (link
   option --wrap in CMakeLists.txt) and send each row through theme_row(),
   which gives every Casio colour its palette colour:
     white -> bg, black -> ink, Casio's blue -> accent, the graph colours ->
     red/green/..., Casio's greys -> muted, its light-blue fill -> hi;
     the status bar's rows and a tab bar's rows -> bar / bar_ink;
     a lit list row (theme_sel_rect) -> sel / sel_ink;
     the screen under a popup (theme_popup_dim) -> itself, darkened to dim;
     round the 384 x 216 frame -> bezel;
     every other colour (icons, pictures) is put on the palette's scale from
     ink to bg, its lightness turned over when the palette is dark.
   With Light nothing is mapped (dupdate is gint's own), so it costs nothing.

   A new theme = one more entry at the END of palettes[] in theme.c (the
   saved setting is its index: never reorder). tests/themetest.py checks
   every palette's text pairs (WCAG >= 4.5) and every screen it draws. */
#pragma once
#include "cg.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char const *name;
    uint16_t bg, ink;          /* the page and its text (Casio: white, black) */
    uint16_t bar, bar_ink;     /* status bar and tab bar (Casio: black, white) */
    uint16_t sel, sel_ink;     /* the lit row of a list (Casio: black, white) */
    uint16_t accent;           /* Casio's blue: titles, brackets, checks, the Blue graph colour */
    uint16_t muted;            /* Casio's grey text and rules */
    uint16_t hi;               /* Casio's light-blue fill (black text on it) */
    uint16_t dim;              /* the dots that dim the screen behind a popup */
    uint16_t bezel;            /* round the frame (not in Full Screen) */
    uint16_t red, green, magenta, cyan, yellow;   /* the graph colours (Plot/Line Color) */
    uint16_t ic1, ic2, ic3;    /* THEME2: icon colours: Casio's blues, its reds/oranges, its yellows/greens (theme.c recolour) */
    uint8_t extras;            /* FEMBOY: 1 = the palette's own extras (theme.c: gradient bars, hearts,
                                  sparkles, the heart cursor, pastel icons, the splash line; theme.c fbx: 5, Syrup's, only the bars and a drip) */
} palette_t;
#define EX_SYRUP 5
#define TH_FEMBOY 12            /* the first of the section LGBTQ+ */
#define TH_PRIDE 40             /* the rainbow (its flag is the section's picture) */
/* V200PRIDE: palette t is in the Theme picker's section LGBTQ+ (its own extras, and not Syrup's); its flag's colour (RGB565) at k of
   d along it, -1: it has none */
bool theme_pride(int t);
int theme_flag(int t, int k, int d);

extern palette_t const palettes[];
/* V110MYTHEME: custom themes, numbers TH_CUSTOM up (the saved Theme setting; far past palettes[], so a new built-in
   theme never takes one), from CG100P.THM (mytheme.c). A theme is five colours; theme_derive works the rest out
   (text colours, greys, graph colours, icons). TH_EDIT is the one being edited. Any theme's palette: theme_pal(t) */
#define TH_CUSTOMS 6
#define TH_CUSTOM  200
#define TH_EDIT    (TH_CUSTOM + TH_CUSTOMS)
enum { TC_BG, TC_TEXT, TC_PRIMARY, TC_SECOND, TC_ACCENT, TC_COUNT };
#define TH_NAME 16
typedef struct { char name[TH_NAME]; uint32_t c[TC_COUNT]; } theme_def_t;     /* (0xRRGGBB) */
palette_t const *theme_pal(int t);
int theme_customs(void);
theme_def_t *theme_def(int t);              /* NULL: no memory */
void theme_customs_set(int n);              /* the first n are there: worked out */
void theme_derive(int t);
void theme_def_of(int t, theme_def_t *d);
uint16_t theme_bar2(int t, bool ink);
uint32_t theme_hsv(int h, int s, int v);    /* h 0-359, s and v 0-255 -> 0xRRGGBB */
void theme_to_hsv(uint32_t c, int *h, int *s, int *v);
int theme_contrast(uint16_t a, uint16_t b);     /* WCAG contrast x 10 */
int mytheme_load(void) __attribute__((weak));   /* mytheme.c: the file read again; how many themes */
#define TH_ON_BAR2 7            /* the tab bar's rows in a custom theme (its Secondary colour) */
extern int const theme_count;
/* the active theme: 0 = Light (Casio's own colours, nothing mapped) */
extern int theme_cur;
void theme_set(int t);
enum { BACK_MEDIUM, BACK_SOFT, BACK_STRONG, BACK_STRENGTHS };
void theme_back(uint16_t *px, int strength);         /* BACKPIC: the picture behind the page (backpic.c); theme_set takes it away */
/* V110FILES: Graph Colours (Standard / Colour-blind Safe) as set: after the setting or the theme changes */
void theme_graph_colours(void);
bool theme_graph_cb(void);          /* Colour-blind Safe is on */
/* V103THEME2: palette t's page is darker than its text (the Theme picker lists light themes first) */
bool theme_dark(int t);

/* What a Casio colour becomes in the active theme, on the page (0), in a
   status/tab bar row (1) or on a lit row (TH_ON_SEL: colours of an icon) */
#define TH_ON_SEL 2
#define TH_ON_TAB 3            /* THEME2: the active tab of a tab bar */
uint16_t theme_map(uint16_t c, int bar);
/* V200SMOOTH: a smooth line's edge (lines.c): k 32nds of colour c over what is there (both as in VRAM). VRAM gets the mix
   of Casio's colours; in a theme that value is noted with its two colours, and is shown as the mix of the theme's own two
   (a value another pair has already is moved by a step nobody sees), so a finished edge is never recoloured. The notes are
   on the heap (20 KB in a theme, none in Light). theme_blend_tidy(), at HOME: starts again when there are many, and
   theme_blend_age moves on: a picture kept from before has to be drawn again */
uint16_t theme_blend(uint16_t c, uint16_t back, int k);
void theme_blend_tidy(void);
extern uint8_t theme_blend_age;
/* k 32nds of a, the rest b */
static inline uint16_t theme_mix32(uint16_t a, uint16_t b, int k)
{
    unsigned x = (a | (unsigned)a << 16) & 0x07e0f81f, y = (b | (unsigned)b << 16) & 0x07e0f81f;
    x = ((x * k + y * (32 - k) + 0x02008010) >> 5) & 0x07e0f81f;
    return (uint16_t)(x | x >> 16);
}
/* n pixels of VRAM row y from column x0, mapped into dst (the display's copy) */
void theme_row(uint16_t *dst, uint16_t const *src, int x0, int n, int y);
/* Once per frame, before theme_row: tags the lit rows, finds the status bar and a tab bar */
void theme_frame(void);
/* ... and whether VRAM row y was found to be a bar's (tests) */
bool theme_bar_row(int y);
/* THEME2: ... and whether (x, y) is on the active tab (tests) */
bool theme_tab_at(int x, int y);
/* THEME2: the frame into fb (DWIDTH x DHEIGHT), as the panel shows it: theme_frame,
   then only the rows that changed since the last call are mapped (the others are
   fb's already). Returns how many were. The calculator sends fb by one DMA. */
int theme_present(uint16_t *fb);
void theme_present_in(uint16_t *fb, int y0, int y1, int x0, int x1);
bool theme_make_ready(void);        /* V200SNAP: the frame mapped, not sent; and sent, with one transfer (calculator) */
void theme_show_ready(void);
uint16_t const *theme_ready_frame(void);    /* that frame (after theme_make_ready() said true) */
void theme_show_last(void);
/* ... rows y0..y1 mapped again at the next theme_present (sent another way) */
void theme_dirty(int y0, int y1);

/* Drawing (all do nothing in Light):
   - the dots of popup_dim();
   - a lit row's box (VRAM coordinates, ends included): when the frame is
     shown (theme_frame), the black and white in it become sel and sel_ink,
     so whatever is drawn on the bar after it (text, badges, checks) follows.
     os_clear() and popup_dim() forget boxes not shown yet (what is under a
     popup is not lit);
   - black that stays the ink inside a lit row (the Black swatch) */
uint16_t theme_dim_colour(void);
void theme_sel_rect(int x0, int y0, int x1, int y1);
void theme_sel_pill(int x0, int y0, int x1, int y1);      /* ... a button with round ends (its rows go from their first black pixel to
   their last); the glide finds it by itself, as in the frames without the call */
/* THEME2: a box drawn in its own colours, never mapped (the Theme picker's
   preview cards); forgotten with the lit rows (theme_sel_drop: os_clear) */
void theme_raw_rect(int x0, int y0, int x1, int y1);
/* V110GEOM: this frame's last rows are no tab bar (Geometry's measurement box); forgotten with the lit rows */
void theme_no_tabbar(void);
/* V101GEOM3: this frame is a drawing (Geometry): a black box on it is a figure's own (a selected measurement), no lit
   row, except in a popup's panel (theme_popup_rect); forgotten with the lit rows */
void theme_canvas(void);
bool theme_raw_at(int x, int y);
/* V103THEME: a page Casio draws black (the Periodic Table): call it once the
   page and everything on it is drawn, before any popup. Its black is tagged as
   the page and its white as the page's text, so nothing in it is taken for a
   lit row, and it is shown as the theme's dark page (a dark theme's own page,
   a light theme's ink colour), with every other colour on that page's scale
   from dark to light (Casio's colours were made for black: the tiles keep
   their kinds apart). Tags live in VRAM, so a frame shown again keeps them and
   a redraw without the mark drops them. */
void theme_black_page(int x0, int y0, int x1, int y1);
void theme_black_drop(void);
/* V103THEME2: a lit row Casio draws in its blue with white text (Statistics' selected title): call it once
   the row is drawn; shown as the theme's lit row */
void theme_blue_sel(int x0, int y0, int x1, int y1);    /* (os_clear: the page is no longer black) */
/* (theme_blue_sel's bar, its tags Casio's blue and white again, before the other tags are undone:
   the simulator's SIM_THEMECHECK) */
void theme_blue_untag(void);
/* V103THEME: a popup's panel (screen coordinates, ends included) over a dimmed
   screen: the page's colours even over a bar's rows (a tab bar under its
   bottom), and never taken for the active tab. Forgotten with the lit rows
   (os_clear, popup_dim) and once the screen is no longer dimmed. */
void theme_popup_rect(int x0, int y0, int x1, int y1);
void theme_popup_shadow(void);         /* ... the last one told has Casio's shadow (popup_surface) */
bool theme_popup_at(int x, int y);     /* (tests) */
/* ... palette t's status bar colour at column i of w (Femboy: its gradient) */
uint16_t theme_card_bar(int t, int i, int w, int y);    /* (y: the dither's row, V103THEME2) */
void theme_sel_drop(void);
/* LOCK: what is known of a screen's rows (lit, bars, a popup's panel), kept while another screen is shown and
   put back with it */
#define SEL_MAX 16
#define RAW_MAX 8
#define POP_MAX 4
#define TAB_ROWS 32
typedef struct {
    int16_t sel[SEL_MAX][4], raw[RAW_MAX][4], pop[POP_MAX][5], tab[2][TAB_ROWS], blk[4];
    int v[8];
    bool b[4], lit[DHEIGHT];
} theme_marks_t;
void theme_marks(theme_marks_t *m, bool put);
uint16_t theme_ink_colour(void);
/* the graph grid (Casio's cyan lines and dots): in a theme, a quiet mix of
   the palette's cyan and page, so a Cyan graph still stands out from it */
uint16_t theme_grid_colour(void);
/* A tagged pixel's Casio colour (tests: frames in a theme compare with Light's) */
uint16_t theme_untag(uint16_t c);

/* FEMBOY: the extras of a palette with .extras set (Femboy, Gay and their dark ones). They are drawn
   on the way to the display too, so VRAM, every screen and every key are as in
   any other theme; each one goes only where the frame is empty (the bar's, the
   lit row's or the page's own colour all round it), so nothing is covered and
   nothing moves:
   - the status bar and tab bar: a rose-to-lavender gradient, a heart at the
     right end of the status bar;
   - a lit list row: a pastel heart in the bar's empty space after its name;
     the lit HOME tile: two sparkles in its empty corners;
   - the cursor: hot pink, a heart on its top (5 px wide: the bar's 3 and one
     each side, only over the page), blinking as the normal one;
   - pictures and icons on the page: a pastel tint;
   - theme_splash() (main.c, at the start, before HOME): a line in HOME's status
     bar until the first key (theme_key, from math2d.c's m2_blink_key: every key). */
void theme_splash(void);
void theme_key(void);
/* (tests) the splash line's text; theme_fb_plain: the extras that go over the
   frame (hearts, sparkles, the splash, the cursor's colour) left out, so a test
   finds them as the difference */
extern char const theme_splash_text[];
extern bool theme_fb_plain;
extern bool theme_busy;             /* the busy icon is on the bar: no heart there (busy.c) */
/* The see-through status bar (topbar.c's rows are the frame's first 23): take() keeps what is on those rows now,
   the bar is then drawn over them as ever, and lay() lets it show through where the bar is black. Light is mixed
   in VRAM there and then; a theme keeps the bar solid in VRAM and theme_row mixes, so what is behind gets the
   page's colours and the background picture. opaque(): a box of the bar nothing shows through (SHIFT's icon).
   drop(): a new screen (os_clear). take() is false with no room for the rows: the bar stays solid */
bool theme_glass_take(void);
void theme_glass_lay(void);
void theme_glass_opaque(int x, int y, int w, int h);
void theme_glass_drop(void);
bool theme_status_bar(void);        /* V110POLISH: the frame has the status bar (its top rows are black) */

/* The tags: colours no Casio screen or picture uses (themetest checks) */
#define TH_T_DIM     0x0040
#define TH_T_SEL     0x0060
#define TH_T_SEL_INK 0xff9f
#define TH_T_INK     0x0080
#define TH_T_GRID    0x00a0
#define TH_T_BLK     0x00c0     /* V103THEME: a black page's black (theme_black_page) */
#define TH_T_BLK_INK 0xfebf     /* ... and its white */
#define TH_T_DIM2    0x00e0     /* V200DIM: behind two popups */
#define TH_T_SHADOW  0x00e1     /* V200DIM: a popup's shadow */
#define TH_T_EDGE    0x00e3     /* ... and its outline where Casio's picture is white (theme.c shadows) */
/* the surfaces theme_map knows besides the page (0) and a bar (1) */
#define TH_ON_BLACK  4          /* V103THEME: a black page */
#define TH_ON_EDGE   5          /* V103THEME: a grey blending a lit box's edge into the page */
#define TH_ON_TABDIM 6          /* V103THEME: the active tab under a popup's dots (the page's colours, never lit) */
/* V200DIM: popup_dim in a theme: the screen as it is shown, darkened, is kept, and VRAM has TH_T_DIM for it (theme.c) */
void theme_popup_dim(void);
/* ... and with no theme, the "Darken" styles: VRAM's own pixels darker */
void theme_dim_plain(void);
/* System > Display Settings > Behind Menus (SI_BEHIND): Automatic is Darken in a theme and Casio's dots in Light */
enum { BM_AUTO, BM_CASIO, BM_DARKEN, BM_MORE, BM_STYLES };
int theme_behind_style(void);           /* the one in use, never BM_AUTO */
/* a framed box with Casio's shadow (theme_popup_rect says it of a popup's panel) */
void theme_shadow_rect(int x0, int y0, int x1, int y1);
bool theme_panel_at(int x, int y, int w, int h);        /* (x, y) of a panel w x h with its shadow: on it, not past its round corners */
uint16_t theme_untag_at(int i);         /* (the simulator: VRAM's pixel i in Casio's colours, his dots too) *//* V210PARTERR: the kept screen behind popups: its bytes if it can be given back now, and that done (parts.c) */
int theme_held(void);
bool theme_give(void);


