/* CGOS: the HOME screen, pixel for pixel.

   Layout (from captures of the real OS: the calculator's own screen and Casio's emulator, which match pixel for pixel): a 23-row black status bar, then a grid
   of 92 x 64 cells, 4 columns, 3 rows visible, starting at y = 24. Every cell
   (icon, badge, name) is an image cut from the real OS, in an unselected and a
   selected version: assets/home_cells.png, 21 columns x 2 rows. The scrollbar
   is 4 pixels wide at x = 374.

   Behaviour, each case checked on the emulator:
   - left / right step through the apps and wrap from the last to the first;
   - up / down move one row and wrap; a column with no app in the last row
     lands on the last app;
   - the view scrolls by the least needed to keep the selection visible;
   - page up selects the first visible app, or if already there the page
     before; page down the same with the last visible app;
   - an app's badge key (1-9, A-L) opens it directly (+ on: M, or 0, opens Solve a Question, V101FIX).
   + on: CATALOG searches everything (homesearch.h); with it off the key does nothing here, as on the OS.
   CG100+ adds the other add-ins in storage as cells after Question, the way
   Casio's HOME shows add-ins on models that have them: the add-in's own
   icon (its top 44 rows), its name below in the narrow font; the first 13
   also open with ALPHA and a letter, N-Z. Opening one hands it to the loader
   (exit code 0x40 + its place in the loader's list), which starts it and
   comes back to CG100+ when it ends. */
#include "os.h"
#include "catalog.h"
#include "theme.h"
#include "logos.h"
#include "osfont.h"
#include "settings.h"
#include "website.h"
#include "settings.h"     /* V102: SI_HOMEQ */
#include "apps.h"
#include "vars.h"
#include "elog.h"
#include "memory.h"
#include "homesearch.h"   /* V110SEARCH */
#include "country.h"      /* V200COUNTRY */
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_home_u0, img_home_u1, img_home_u2, img_home_sel, img_home_lit, img_statusbar_home, img_home_solve;
int keypad_mod(void);   /* SHIFT/ALPHA status: K_7 + ALPHA types M */
enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };
#include "x_eqx.h"
#include "usblink.h"
#include "sci.h"
#include "gt.h"         /* keypad_type */
void keypad_mod_clear(void);


#define COLS 4
#define ROWS 3
#define CELL_W 92
#define CELL_H 64
#define MAX_ADDINS 24
#define ICON_ROWS 44                      /* of the icon's 64: the name is drawn below */
static int nadd;                          /* add-in cells after the apps */
static int add_index[MAX_ADDINS];         /* place in the loader's add-in list */
static file_entry_t add_file[MAX_ADDINS];
static char add_name[MAX_ADDINS][17];
static uint16_t *add_icon[MAX_ADDINS][2]; /* unselected, selected; NULL: none (a plain tile) */


/* V101FIX (Sayer, 18 Dec 16:35: "Solve a Question is too hidden"): + on, its own cell after the last app,
   where a student with a question starts (badge M = K_7 + ALPHA; every app keeps its badge). With + off
   HOME is Casio's, cell for cell. A cell is an app, SOLVE_CELL, or an add-in. */
#define SOLVE_AT APP_COUNT   /* last app cell, before any add-ins */
#define SOLVE_CELL (-1)
static int solve_n(void) { return os_extras && set_v[SI_HOMEQ] == 1 ? 1 : 0; }    /* V102: Question on HOME */
/* USB1: + on, the Link cell after Question (badge N = K_8 + ALPHA): link.c, USB as a screen */
#define LINK_AT (APP_COUNT + solve_n())
#define LINK_CELL (-2)
static int link_n(void) { return os_extras ? 1 : 0; }
/* + on: eActivity after Link (badge O = K_9 + ALPHA). EACT2: it is an add-in of its own (EACT.g3a, built
   from ../eactivity), opened as the other add-ins are but from this cell: 35 KB less in CG100+ */
#define EACT_AT (LINK_AT + 1)
#define EACT_CELL (-3)
static int eact_n(void) { return os_extras ? 1 : 0; }
/* + on: Science after eActivity (badge P = K_4 + ALPHA): Chemistry and Biology (sci.c), which were rows of Database */
#define SCI_AT (EACT_AT + 1)
#define SCI_CELL (-4)
static int scicell_n(void) { return os_extras && sci_subjects() ? 1 : 0; }
bool cudb_run(void);     /* My Files, a row of eActivity's list: opened from here without EACT.g3a */
static int eact_index = -1;               /* EACT.g3a's place in the loader's list, -1: not in storage */
/* HOME has no input line, so it passes SHIFT and ALPHA on itself (+ on); home_alpha: the key just
   read came after ALPHA (or in A-LOCK) */
static bool home_alpha;
/* K_7 + ALPHA (or A-LOCK) types M: the Question badge. 0 alone opens it too: no app has that key */
static bool solve_key(int k) { return solve_n() && k == (home_alpha ? K_7 : K_0); }
static void mod_off(void)
{
    keypad_mod_clear();
    cursor_t c = { 0 };
    if(keypad_mod() != MOD_NONE) keypad_type(&c, K_ALPHA);      /* A-LOCK: ALPHA ends it */
}
/* V200COUNTRY: the app at each place (apps.c's numbers, the United Kingdom's order), as the OS orders HOME in
   each country; Portugal's is International's. A place keeps its key and its badge, whatever app is there */
static uint8_t const orders[3][APP_COUNT] = {
    { 0, 3, 2, 10, 4, 9, 7, 8, 6, 1, 5, 12, 13, 14, 15, 11, 16, 20, 17, 18, 19 },     /* International, Portugal: OS 02.20 */
    { 0, 4, 3, 1, 6, 9, 2, 5, 13, 7, 10, 15, 14, 8, 16, 12, 11, 18, 17, 19, 20 },     /* United States */
    { 0, 3, 2, 10, 4, 12, 1, 5, 6, 18, 19, 13, 17, 16, 11, 14, 8, 15, 7, 9, 20 },     /* International: OS 02.00 (its screenshots) */
};
static int place_app(int p)
{
    return country_cur == CTRY_UK ? p : orders[country_cur == CTRY_US ? 1 : country_os200() ? 2 : 0][p];
}
static int app_place(int a)
{
    int p = 0;
    while(p < APP_COUNT - 1 && place_app(p) != a) p++;
    return p;
}
static int cell_item(int c)
{
    if(solve_n() && c == SOLVE_AT) return SOLVE_CELL;
    if(link_n() && c == LINK_AT) return LINK_CELL;
    if(eact_n() && c == EACT_AT) return EACT_CELL;
    if(scicell_n() && c == SCI_AT) return SCI_CELL;
    int a = c >= APP_COUNT ? c - solve_n() - link_n() - eact_n() - scicell_n() : c;
    return a < APP_COUNT ? place_app(a) : a;   /* (>= APP_COUNT: an add-in) */
}
static int app_cell(int a)
{
    return app_place(a);
}
static int add_n(void) { return os_extras ? nadd : 0; }
#define CELLS (APP_COUNT + add_n() + solve_n() + link_n() + eact_n() + scicell_n())
#define ADD_AT (APP_COUNT + solve_n() + link_n() + eact_n() + scicell_n())     /* the first add-in's cell */
#define TOTAL_ROWS ((CELLS + COLS - 1) / COLS)
#define MAX_SCROLL (TOTAL_ROWS - ROWS)

/* THEME1: the lit tile (rows 5-42 of the cell, x 6-85, its corners rounded
   over 3 rows: measured) takes the theme's selection colours; its name under
   it stays on the page */
static void lit_tile(int x, int y)
{
    theme_sel_rect(x + 6, y + 8, x + 85, y + 39);
    for(int i = 0; i < 3; i++) {
        theme_sel_rect(x + 9 - i, y + 5 + i, x + 82 + i, y + 5 + i);
        theme_sel_rect(x + 9 - i, y + 42 - i, x + 82 + i, y + 42 - i);
    }
}

/* V101FIX: the Solve a Question cell, a picture as Casio's cells are (assets/home_solve.png, unselected
   over selected: the icon in the apps' colours, the lit tile, the name "Question" in the
   narrow font, black on the page; "Solve a Question" is 112 px in it, a cell has 90) */
/* A cell's shortcut badge as Casio draws it: a 13 x 13 disc at (71, 7), the letter cut out of it. Drawn
   before lit_tile(), which gives the lit tile its theme colours. */
static void draw_badge(int x, int y, char c, bool selected)
{
    uint16_t disc = selected ? OS_WHITE : OS_BLACK, tile = selected ? OS_BLACK : OS_WHITE;
    drect(x + 71, y + 7, x + 83, y + 19, tile);
    for(int r = 0; r < 13; r++) {
        int e = r < 6 ? r : 12 - r, in = e < 3 ? 3 - e : 0;
        drect(x + 71 + in, y + 7 + r, x + 83 - in, y + 7 + r, disc);
    }
    char b[2] = { c, 0 };
    os_text(x + 77 - os_text_width(OSF_BOLD, b) / 2, y + 4, OSF_BOLD, tile, b);
}

static void draw_solve(int x, int y, bool selected)
{
    dsubimage(x, y, &img_home_solve, 0, selected ? CELL_H : 0, CELL_W, CELL_H, DIMAGE_NONE);
    draw_badge(x, y, 'M', selected);      /* (the picture itself has another one) */
    if(selected) lit_tile(x, y);
}

/* The add-ins in storage. The place in the list is what the loader goes by, so the list is read
   once, at the start, with the loader's own filter and order (file_list), before anything here can
   delete a file; the files MPM's menu hides are skipped but counted. Name and icons are read where
   MPM reads them in the g3a header: the name at 0x40 (16 bytes, no NUL needed), the icons, 92 x 64
   RGB565 big-endian, at 0x1000 (unselected) and 0x4000 (selected). One OS call per add-in. */
#define G3A_NAME 0x40
#define G3A_UNS  0x1000
#define G3A_SEL  0x4000
#define ICON_PX  (92 * ICON_ROWS)
#define G3A_READ (G3A_SEL + ICON_PX * 2)
#define LOADER_MAX 256                    /* the loader's list holds no more */

static bool same_name(char const *a, char const *b)
{
    for(; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if(x != y) return false;
    }
    return *a == *b;
}

/* one icon, or NULL: no memory, or a picture of one colour (the toolchain's default) */
static uint16_t *icon_get(uint8_t const *p)
{
    bool blank = true;
    for(int i = 2; i < ICON_PX * 2 && blank; i += 2) blank = p[i] == p[0] && p[i + 1] == p[1];
    uint16_t *ic = blank ? NULL : malloc(ICON_PX * 2);
    if(ic) for(int i = 0; i < ICON_PX; i++) ic[i] = (uint16_t)(p[2 * i] << 8 | p[2 * i + 1]);
    return ic;
}

void home_addins_load(void)
{
    static char const *const hidden[] = { "CGOS.g3a", "system.g3a", "KSharp.g3a" };
    nadd = 0;
    eact_index = -1;
    if(!os_extras) return;
    file_entry_t *f = malloc(LOADER_MAX * sizeof *f);
    uint8_t *buf = malloc(G3A_READ);
    int n = f && buf ? file_list("*.g3a", f, LOADER_MAX) : 0;
    for(int i = 0; i < n && nadd < MAX_ADDINS; i++) {
        bool skip = false;
        for(int h = 0; h < 3; h++) skip |= same_name(f[i].name, hidden[h]);
        if(same_name(f[i].name, EACT_FILE)) { eact_index = i; continue; }     /* its cell is eActivity's */
        if(skip || file_read_part(f[i].name, 0, buf, G3A_READ) != G3A_READ) continue;
        int k = nadd++;
        add_index[k] = i;
        add_file[k] = f[i];
        int len = 0;
        for(; len < 16 && buf[G3A_NAME + len]; len++) {
            char c = (char)buf[G3A_NAME + len];
            add_name[k][len] = c >= 0x20 && c < 0x7f ? c : '?';
        }
        add_name[k][len] = 0;
        if(!len) {                        /* no name inside: the file's, without ".g3a" */
            strcpy(add_name[k], f[i].name);
            char *dot = strrchr(add_name[k], '.');
            if(dot && dot != add_name[k]) *dot = 0;
        }
        add_icon[k][0] = icon_get(buf + G3A_UNS);
        add_icon[k][1] = add_icon[k][0] ? icon_get(buf + G3A_SEL) : NULL;
    }
    free(buf);
    free(f);
}

/* Its file is as it was at the start. If not (deleted in Memory), the cell goes: the loader would
   only say that it can't read it. The others keep their place in the loader's list. */
static bool addin_there(int k)
{
    if(file_size(add_file[k].name) == (int)add_file[k].size) return true;
    free(add_icon[k][0]);
    free(add_icon[k][1]);
    nadd--;
    for(; k < nadd; k++) {
        add_index[k] = add_index[k + 1];
        add_file[k] = add_file[k + 1];
        memcpy(add_name[k], add_name[k + 1], sizeof *add_name);
        memcpy(add_icon[k], add_icon[k + 1], sizeof *add_icon);
    }
    return false;
}

/* ALPHA + these type Q-Z: the badges after Question's M, Link's N, eActivity's O and Science's P */
#define ADD_KEYS 10
static int const add_keys[ADD_KEYS] = {
    K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0,
};
static bool link_key(int k) { return k == K_8 && link_n() && home_alpha; }
static bool eact_key(int k) { return k == K_9 && eact_n() && home_alpha; }
static bool sci_key(int k) { return k == K_4 && scicell_n() && home_alpha; }

/* USB1: the Link cell, drawn: a plug and its cable in the apps' colours, its name in the narrow font */
static void draw_link(int x, int y, bool selected)
{
    drect(x, y, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
    if(selected) {
        drect(x + 6, y + 8, x + 85, y + 39, OS_BLACK);
        for(int i = 0; i < 3; i++) {
            drect(x + 9 - i, y + 5 + i, x + 82 + i, y + 5 + i, OS_BLACK);
            drect(x + 9 - i, y + 42 - i, x + 82 + i, y + 42 - i, OS_BLACK);
        }
    }
    uint16_t ink = selected ? OS_WHITE : OS_BLACK, col = selected ? 0x7E1F : 0x041F;
    /* the plug: a body, the metal end with its two windows, the cable curling away */
    drect(x + 22, y + 17, x + 41, y + 30, col);
    drect(x + 42, y + 19, x + 57, y + 28, ink);
    drect(x + 45, y + 21, x + 48, y + 22, selected ? OS_BLACK : OS_WHITE);
    drect(x + 51, y + 21, x + 54, y + 22, selected ? OS_BLACK : OS_WHITE);
    drect(x + 12, y + 22, x + 21, y + 25, col);
    drect(x + 9, y + 12, x + 12, y + 25, col);
    /* the calculator's end: a socket with an arrow into it */
    drect(x + 64, y + 14, x + 79, y + 33, ink);
    drect(x + 66, y + 16, x + 77, y + 31, selected ? OS_BLACK : OS_WHITE);
    drect(x + 69, y + 19, x + 74, y + 28, col);
    draw_badge(x, y, 'N', selected);
    if(selected) lit_tile(x, y);
    int w = os_text_width(OSF_NARROW, "Link");
    os_text(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, OS_BLACK, "Link");
}

/* eActivity's cell (a page with thick lines of text) and Science's (a flask): logos.h; the name in the narrow font */
static void draw_logo_cell(int x, int y, bool selected, int logo, char badge, char const *name)
{
    drect(x, y, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
    if(selected) {
        drect(x + 6, y + 8, x + 85, y + 39, OS_BLACK);
        for(int i = 0; i < 3; i++) {
            drect(x + 9 - i, y + 5 + i, x + 82 + i, y + 5 + i, OS_BLACK);
            drect(x + 9 - i, y + 42 - i, x + 82 + i, y + 42 - i, OS_BLACK);
        }
    }
    logo_draw(logo, x + 34, y + 8, selected);
    draw_badge(x, y, badge, selected);
    if(selected) lit_tile(x, y);
    int w = os_text_width(OSF_NARROW, name);
    os_text(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, OS_BLACK, name);
}
static void draw_eact(int x, int y, bool selected) { draw_logo_cell(x, y, selected, LOGO_EACT, 'O', "eActivity"); }
static void draw_sci(int x, int y, bool selected) { draw_logo_cell(x, y, selected, LOGO_SCI, 'P', "Science"); }

static void draw_addin(int k, int x, int y, bool selected)
{
    uint16_t const *src = add_icon[k][selected] ? add_icon[k][selected] : add_icon[k][0];
    uint16_t page = selected ? OS_BLACK : OS_WHITE, mark = selected ? OS_WHITE : OS_BLACK;
    drect(x, y, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
    if(src)
        for(int r = 0; r < ICON_ROWS; r++)
            memcpy(gint_vram + DWIDTH * (y + r) + x, src + 92 * r, 92 * 2);
    else {
        /* no picture: a plain tile with the name's first letter */
        if(selected) {
            drect(x + 6, y + 8, x + 85, y + 39, OS_BLACK);
            for(int i = 0; i < 3; i++) {
                drect(x + 9 - i, y + 5 + i, x + 82 + i, y + 5 + i, OS_BLACK);
                drect(x + 9 - i, y + 42 - i, x + 82 + i, y + 42 - i, OS_BLACK);
            }
        }
        char c[2] = { add_name[k][0], 0 };
        if(c[0] >= 'a' && c[0] <= 'z') c[0] -= 32;
        drect(x + 31, y + 9, x + 60, y + 38, mark);
        drect(x + 33, y + 11, x + 58, y + 36, page);
        os_text(x + 46 - os_text_width(OSF_BOLD, c) / 2, y + 15, OSF_BOLD, mark, c);
    }
    if(k < ADD_KEYS) draw_badge(x, y, 'Q' + k, selected);
    if(selected) lit_tile(x, y);
    int len = (int)strlen(add_name[k]);
    char t[17];
    memcpy(t, add_name[k], len + 1);
    while(len > 1 && os_text_raw_width(OSF_NARROW, t) > CELL_W - 2) t[--len] = 0;
    int w = os_text_raw_width(OSF_NARROW, t);
    /* many add-ins have the same picture twice: the lit name shows which one is selected */
    if(selected) {
        drect(x, y + ICON_ROWS, x + CELL_W - 1, y + CELL_H - 2, OS_BLACK);
        theme_sel_rect(x, y + ICON_ROWS, x + CELL_W - 1, y + CELL_H - 2);
    }
    os_text_raw(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, selected ? OS_WHITE : OS_BLACK, t);
}

/* Badge keys: 1-9 then A-L (the letters printed above these keys), by place. */
static int const badge_keys[APP_COUNT] = {
    K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9,
    K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP,
    K_COMMA, K_SIN, K_COS, K_TAN, K_LPAR, K_RPAR,
};

static int sel = 0, scroll = 0;

/* V110DAILY: HOME pressed on HOME (+ on; nothing on the OS) shows "Recent", the apps opened last, the one just
   left first. OK or its number opens it where it was left; BACK or HOME closes the list. Nothing is added to
   HOME's own screen. main.c tells it each app opened (home_opened) */
#define RECENT 4
static int8_t recent[RECENT] = { -1, -1, -1, -1 };
static void draw_screen(void);
void home_opened(int app)
{
    int i = 0;
    while(i < RECENT - 1 && recent[i] != app) i++;
    memmove(recent + 1, recent, i);
    recent[0] = (int8_t)app;
}
static int recent_pick(void)
{
    char const *names[RECENT];
    int n = 0;
    while(n < RECENT && recent[n] >= 0) { names[n] = app_names[recent[n]]; n++; }
    int r = n ? popup_plain("Recent", names, n, draw_screen) : -1;
    return r >= 0 ? recent[r] : -1;
}

static void keep_visible(void)
{
    int row = sel / COLS;
    if(row < scroll) scroll = row;
    if(row >= scroll + ROWS) scroll = row - ROWS + 1;
}

/* The app icons in 8-bit palette images (an image holds at most 256
   colours): unselected cells 0-7, 8-15 and 16-21, and the selected row. */
static void cell_part(int i, int x, int y, bool selected, int dx, int dy, int w, int h)
{
    if(selected) {
        if(i) assets_unpack_rest();         /* V110FMMECH: the start unpacks only Calculate's lit cell, the one HOME opens on */
        dsubimage(x + dx, y + dy, i ? &img_home_sel : &img_home_lit, CELL_W * i + dx, dy, w, h, DIMAGE_NONE);
        return;
    }
    bopti_image_t const *img = i < 8 ? &img_home_u0 : i < 16 ? &img_home_u1 : &img_home_u2;
    if(i >= 16) assets_unpack_rest();        /* V110CONIC: the last cells on HOME's first frame */
    int first = i < 8 ? 0 : i < 16 ? 8 : 16;
    dsubimage(x + dx, y + dy, img, CELL_W * (i - first) + dx, dy, w, h, DIMAGE_NONE);
}
/* + on: Database is the Periodic Table alone (My files went to eActivity), so its cell says so */
#define APP_DB 11
static void cell_name(int i, int x, int y)
{
    if(i != APP_DB || !os_extras) return;
    drect(x, y + 44, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
    /* at the font's own spacing it is the cell's whole width and runs into its neighbours' names:
       a pixel less between letters (not at the space) leaves a gap as Casio's names have */
    char name[32];
    snprintf(name, sizeof name, "%s", TR("Periodic Table"));
    if(lang_cur) {                          /* V200LANG: in one word's room where it is longer: its first letters and a dot */
        int n = (int)strlen(name), w = os_text_raw_width(OSF_NARROW, name);
        bool cut = w > CELL_W - 2;
        while(n > 1 && w > CELL_W - 2) { name[--n] = '.'; name[n + 1] = 0; w = os_text_raw_width(OSF_NARROW, name); }
        if(cut && n > 1 && name[n - 1] == ' ') { name[n - 1] = '.'; name[n] = 0; w = os_text_raw_width(OSF_NARROW, name); }
        os_text_raw(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, OS_BLACK, name);
        return;
    }
    int adv[sizeof name], w = 0;
    for(int k = 0; name[k]; k++) {
        char one[2] = { name[k], 0 };
        adv[k] = os_text_width(OSF_NARROW, one) - (name[k] == ' ' ? 0 : 1);
        w += adv[k];
    }
    int px = x + (CELL_W - w) / 2;
    for(int k = 0; name[k]; k++) {
        char one[2] = { name[k], 0 };
        os_text(px, y + 45, OSF_NARROW, OS_BLACK, one);
        px += adv[k];
    }
}

static uint16_t grey_pixel(uint16_t p)
{
    if(p == OS_BLACK || p == OS_WHITE) return p;
    int r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
    int y = (r * 30 + g * 59 + b * 11) / 100;
    return (uint16_t)((y * 31 / 63) << 11 | (y << 5) | (y * 31 / 63));
}

static void grey_cell(int x, int y)
{
    for(int r = 0; r < CELL_H; r++)
        for(int c = 0; c < CELL_W; c++)
            gint_vram[DWIDTH * (y + r) + x + c] =
                grey_pixel(gint_vram[DWIDTH * (y + r) + x + c]);
}

static void draw_cell(int i, int x, int y, bool selected)
{
    cell_part(i, x, y, selected, 0, 0, CELL_W, CELL_H);
    /* V200COUNTRY: the pictures have the United Kingdom's badges: the character of the app's place here (measured:
       nothing else of a cell differs), from the cell that has it */
    int p = app_place(i);
    if(p != i) cell_part(p, x, y, selected, 74, 9, 7, 9);
    if(selected) lit_tile(x, y);
    cell_name(i, x, y);
    if(os_extras && app_unimplemented(i)) {
        grey_cell(x, y);
        if(selected) return;
        int w = os_text_width(OSF_NARROW, app_names[i]);
        os_text(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, 0x8410, app_names[i]);
    }
}

/* V200COUNTRY: the country's badge in the status bar: "UK" is in its picture; the others' letters in the same box,
   none for International */
static void draw_country_badge(void)
{
    if(country_cur == CTRY_UK) return;
    if(country_cur == CTRY_INT) drect(FR_X + 39, FR_Y + 2, FR_X + 73, FR_Y + 19, OS_BLACK);
    else {
        /* (letters of its own, in none of the fonts) */
        static uint32_t const letters[2][12] = {
            { 0xfc1fe, 0xfe1fe, 0xc7030, 0xc3030, 0xc7030, 0xfe030, 0xfc030, 0xc0030, 0xc0030, 0xc0030, 0xc0030, 0xc0030 },   /* PT */
            { 0xc30fc, 0xc31fe, 0xc3186, 0xc3180, 0xc31c0, 0xc30f8, 0xc307c, 0xc300e, 0xc3006, 0xc3186, 0xff1fe, 0x3c0fc },   /* US */
        };
        drect(FR_X + 41, FR_Y + 4, FR_X + 71, FR_Y + 17, OS_BLACK);
        for(int r = 0; r < 12; r++)
            for(int i = 0; i < 20; i++)
                if(letters[country_cur == CTRY_US][r] >> (19 - i) & 1) dpixel(FR_X + 47 + i, FR_Y + 5 + r, OS_WHITE);
    }
}

/* V200COUNTRY: another country since HOME was last on the screen: Calculate is lit again, as on the OS */
static void country_check(void)
{
    static uint8_t shown = 0xff;
    if(shown != 0xff && shown != country_cur) {
        sel = scroll = 0;
        os_last_app = -1;       /* (and System opens at its first row again: measured) */
    }
    shown = country_cur;
}

static void draw_screen(void)
{
    os_clear();
    /* the title stays in the middle; the battery and "UK" stay left */
    os_status(&img_statusbar_home);
    draw_country_badge();
    if(os_full_screen)
        dsubimage(FR_X + at_mid_x(130), FR_Y, &img_statusbar_home, 130, 0, 124, 23, DIMAGE_NONE);

    for(int i = scroll * COLS; i < CELLS && i < (scroll + ROWS) * COLS; i++) {
        /* Full Screen: the cells keep their size; the room between the
           columns and the rows grows, so the outer ones keep their indent */
        int col = i % COLS, row = i / COLS - scroll;
        int x = FR_X + CELL_W * col + FR_DR * col / (COLS - 1);
        int y = FR_Y + 24 + CELL_H * row + FR_DB * row / (ROWS - 1);
        int it = cell_item(i);
        if(it == SOLVE_CELL) { draw_solve(x, y, i == sel); continue; }
        if(it == LINK_CELL) { draw_link(x, y, i == sel); continue; }
        if(it == EACT_CELL) { draw_eact(x, y, i == sel); continue; }
        if(it == SCI_CELL) { draw_sci(x, y, i == sel); continue; }
        if(it >= APP_COUNT) { draw_addin(it - APP_COUNT, x, y, i == sel); continue; }
        draw_cell(it, x, y, i == sel);
    }

    /* Track 190 rows from y = 24; the thumb covers the visible share. */
    /* V101FIX: the lists' 3 px thumb, flush on the right edge (os.h list_end; it was
       Casio's 4 px one at x 374-377, its corners cut) */
    int track = at_bottom(190), bx = FR_X + LIST_SB_X;
    int thumb = track * ROWS / TOTAL_ROWS;
    int top = FR_Y + 24 + track * scroll / TOTAL_ROWS;
    drect(bx, top, bx, top + thumb - 1, OS_BLACK);
    drect(bx - 1, top + 1, bx + 1, top + thumb - 2, OS_BLACK);
}

void home_preview(void) { draw_screen(); }      /* (mytheme.c) */

static void draw(void)
{
    draw_screen();
    dupdate();
}

/* the cell that was lit and the one lit now (the view has not scrolled) */
static void cells(int was)
{
    for(int n = 0; n < 2; n++) {
        int i = n ? sel : was, col = i % COLS, row = i / COLS - scroll;
        int x = FR_X + CELL_W * col + FR_DR * col / (COLS - 1);
        int y = FR_Y + 24 + CELL_H * row + FR_DB * row / (ROWS - 1);
        int it = cell_item(i);
        if(it == SOLVE_CELL) draw_solve(x, y, i == sel);
        else if(it == LINK_CELL) draw_link(x, y, i == sel);
        else if(it == EACT_CELL) draw_eact(x, y, i == sel);
        else if(it == SCI_CELL) draw_sci(x, y, i == sel);
        else if(it >= APP_COUNT) draw_addin(it - APP_COUNT, x, y, i == sel);
        else draw_cell(it, x, y, i == sel);
    }
    dupdate();
}

/* V110SEARCH: HOME's search opens apps over HOME, as main.c's loop opens them; the app is lit when HOME
   comes back. BACK where the search opened it leaves it (os_from_search), back to the search's list */
int home_addins(void) { return nadd; }
char const *home_addin_name(int i) { return i >= 0 && i < nadd ? add_name[i] : ""; }
#define PYTHON_APP 12
bool python_leave(void (*behind)(void));   /* python.c */
static int search_lit = -1;                /* the app HOME left by HOME from the search (lit), or -1 */
int home_open_app(int a)
{
    if(a < 0 || a >= APP_COUNT) return HS_BACK;
    if(a != PYTHON_APP && !python_leave(draw_screen)) return HS_BACK;      /* V110PYTHON */
    bool was = os_from_search;
    void (*behind)(void) = catalog_behind;      /* (CATALOG in the app clears it: HOME behind the search again) */
    os_from_search = true;
    os_cur_app = a;
    home_opened(a);             /* V110MERGE: an app the search opened is in HOME's Recent too (V110DAILY) */
    ELOG(elog_app, app_names[a]);
    memory_app_opened(a);
    os_key_last = -1;
    os_next_t next = apps[a].run();
    os_cur_app = -1;
    os_home_clear();            /* V110MERGE: as main.c's loop (V110DAILY); HOME is told by os_key_last */
    ELOG(elog_app, NULL);
    os_last_app = a;
    vars_app_leave();
    os_from_search = was;
    catalog_behind = behind;
    hs_files_forget();          /* (an app may have written to My files) */
    if(next == GO_QUIT) return HS_QUIT;
    if(os_key_last == K_HOME) search_lit = a;    /* HOME lights it, as after the app opened from HOME */
    return os_key_last == K_HOME ? HS_HOME : HS_BACK;
}

/* INP1: the app opened without HOME (a resume after SHIFT+AC): lit when HOME comes back */
void home_select(int app)
{
    if(app >= 0 && app < APP_COUNT) sel = app_cell(app);
    if((app == OS_AT_EACT || app == OS_IN_EACT) && eact_n()) sel = EACT_AT;
}

/* EACT2: eActivity: its add-in, for the loader. Not in storage: say so; My Files needs no add-in */
int home_eact(void)
{
    if(eact_index >= 0 && file_size(EACT_FILE) > 0) return HOME_ADDIN + eact_index;
    static char const *const items[] = { "Open My Files", "Cancel" };
    if(eact_n() && popup_ask(EACT_FILE " is not in storage", items, 2, draw_screen) == 0) cudb_run();
    return -1;
}
bool home_is_eact(int app) { return eact_index >= 0 && app == HOME_ADDIN + eact_index; }
/* V200SNAP: which tile is lit and how far the page has scrolled, kept over a long off (keepscr.c) */
int home_place(void) { return scroll << 8 | sel; }
void home_place_set(int p) { if((p & 255) < CELLS && p >> 8 < CELLS) { sel = p & 255; scroll = p >> 8; } }

static int home_pick(void)
{
    /* speed: while the view does not scroll, a move draws two cells (each is
       a whole 92 x 64 picture), not the screen */
    int was = -1, was_scroll = -1;
    key_wait_release();
    country_check();
    keep_visible();
    hs_files_forget();          /* V110SEARCH: after an app, the search reads My files again */
    while(1) {
        if(was >= 0 && was_scroll == scroll && !OS_SLOW) cells(was);
        else draw();
        was = sel; was_scroll = scroll;
        assets_unpack_rest();       /* V110CONIC: the apps' pictures, while HOME is on the screen (once) */
        int k = key_wait();

        home_alpha = false;
        if(os_extras) {
            if(k == K_SHIFT || k == K_ALPHA) {
                cursor_t c = { 0 };
                keypad_type(&c, k);
                continue;
            }
            int m = keypad_mod();
            home_alpha = m == MOD_ALPHA || m == MOD_ALOCK;
            keypad_mod_clear();
        }
        /* ALPHA and a letter Q-Z: an add-in; with none there the key does nothing (not its number's app) */
        int add = -1;
        if(home_alpha && k != K_7 && k != K_8 && k != K_9 && k != K_4) {
            for(int i = 0; i < ADD_KEYS; i++) if(k == add_keys[i]) add = i;
            if(add >= add_n()) continue;
        }
        if(add >= 0) {
            int s0 = scroll;
            was = sel;
            sel = ADD_AT + add;
            keep_visible();
            if(scroll == s0 && !OS_SLOW) cells(was);
            else draw();
            was = sel; was_scroll = scroll;
            k = K_EXE;
        }

        if((k == K_OK || k == K_EXE || link_key(k)) && cell_item(link_key(k) ? LINK_AT : sel) == LINK_CELL) {
            /* USB1: Link opens as an app would; HOME or BACK comes back here */
            if(link_key(k)) {
                int s0 = scroll;
                was = sel;
                sel = LINK_AT;
                keep_visible();
                if(scroll == s0 && !OS_SLOW) cells(was);
                else draw();
            }
            link_run();
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE || sci_key(k)) && cell_item(sci_key(k) ? SCI_AT : sel) == SCI_CELL) {
            /* Science opens as an app would; HOME or BACK comes back here */
            if(sci_key(k)) {
                int s0 = scroll;
                was = sel;
                sel = SCI_AT;
                keep_visible();
                if(scroll == s0 && !OS_SLOW) cells(was);
                else draw();
            }
            science_run();
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE || eact_key(k)) && cell_item(eact_key(k) ? EACT_AT : sel) == EACT_CELL) {
            /* eActivity opens as an app would; HOME or BACK comes back here */
            if(eact_key(k)) {
                int s0 = scroll;
                was = sel;
                sel = EACT_AT;
                keep_visible();
                if(scroll == s0 && !OS_SLOW) cells(was);
                else draw();
            }
            int e = home_eact();
            if(e >= 0) return e;
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE || solve_key(k)) && cell_item(solve_key(k) ? SOLVE_AT : sel) == SOLVE_CELL) {
            /* V101FIX: Solve a Question opens over HOME; BACK comes back here */
            if(solve_key(k)) {
                int s0 = scroll;
                was = sel;
                sel = SOLVE_AT;
                keep_visible();
                if(scroll == s0 && !OS_SLOW) cells(was);
                else draw();
            }
            os_home_nest(true);         /* V110DAILY: HOME from any of its screens */
            catalog_solve_home = true;  /* V110MATHS1: its search lists what HOME's does, opened as from there */
            catalog_home_exit = search_lit = -1;
            xq_solve(draw_screen);
            catalog_solve_home = false;
            os_home_nest(false);
            goto searched;
        }
        if(k == K_OK || k == K_EXE) {
            int it = cell_item(sel);
            if(it < APP_COUNT) {
                if(os_extras && app_unimplemented(it)) {
                    popup_message("Coming in a future update.", app_names[it], draw_screen);
                    was = -1;
                    continue;
                }
                return it;
            }
            if(addin_there(it - APP_COUNT)) return HOME_ADDIN + add_index[it - APP_COUNT];
            if(sel >= CELLS) sel = CELLS - 1;
            if(scroll > MAX_SCROLL) scroll = MAX_SCROLL;
            keep_visible();
            was = -1;
            continue;
        }
        if(k == K_HOME && os_extras) {
            /* V110DAILY: Recent (above) */
            int a = recent_pick();
            if(a >= 0) { sel = app_cell(a); keep_visible(); return a; }
            was = -1;
            continue;
        }
        if(k == K_TOOLS) {
            /* a question sized like the OS's own (Delete All?), not a 5-row list for one item */
            static char const *const items[] = { "OK", "Cancel" };
            if(popup_ask("Exit CG100+?", items, 2, draw_screen) == 0)
                return HOME_EXIT;
            was = -1;
            continue;
        }
        if(k == K_SETTINGS) {
            /* V1APPS: the OS's Get Started page (Website, the calculator's ID, a QR code) */
            website_page();
            was = -1;
            continue;
        }
        if(k == K_CATALOG && os_extras) {
            /* G3 (CG100+): every question starts here, so the search does too. CATALOG and SHIFT
               (SHIFT CATALOG, as in Calculate) do nothing on the OS's HOME. A command picked is
               typed in Calculate's line and Calculate opens; anything else comes back here */
            /* V110SEARCH: what is picked opens over the search (Calculate too); HOME after Calculate lights it */
            search_lit = -1;
            os_home_nest(true);         /* V110DAILY: HOME from any of its screens (V110MERGE: and from what it opened) */
            calc_search(draw_screen);
            os_home_nest(false);
        searched:
            /* System's exit picked there, or an add-in */
            if(catalog_home_exit == HOME_EXIT) return HOME_EXIT;
            if(catalog_home_exit >= HOME_ADDIN && catalog_home_exit < HOME_ADDIN_PICK) return catalog_home_exit;     /* (eActivity) */
            if(catalog_home_exit >= HOME_ADDIN_PICK && catalog_home_exit - HOME_ADDIN_PICK < nadd)
                return HOME_ADDIN + add_index[catalog_home_exit - HOME_ADDIN_PICK];
            if(search_lit >= 0) { sel = app_cell(search_lit); keep_visible(); search_lit = -1; }     /* (as after the app) */
            country_check();
            was = -1;
            continue;
        }
        bool asked = false;
        for(int i = 0; i < APP_COUNT; i++)
            if(k == badge_keys[i]) {
                int a = place_app(i);
                /* V110PYTHON: (measured) the question comes over HOME as it was, Python still lit */
                if(a != PYTHON_APP && !python_leave(draw_screen)) { asked = true; break; }
                int s0 = scroll;
                was = sel;
                sel = app_cell(a);
                keep_visible();
                if(scroll == s0 && !OS_SLOW) cells(was);     /* PERF2: the two cells, as a move */
                else draw();
                if(os_extras && app_unimplemented(a)) {
                    popup_message("Coming in a future update.", app_names[a], draw_screen);
                    was = -1;
                    continue;
                }
                return a;
            }
        if(asked) { was = -1; continue; }

        int row = sel / COLS, col = sel % COLS;
        if(k == K_RIGHT) sel = (sel + 1) % CELLS;
        if(k == K_LEFT)  sel = (sel + CELLS - 1) % CELLS;
        if(k == K_DOWN) {
            row = (row + 1) % TOTAL_ROWS;
            sel = row * COLS + col;
            if(sel >= CELLS) sel = CELLS - 1;
        }
        if(k == K_UP) {
            row = (row + TOTAL_ROWS - 1) % TOTAL_ROWS;
            sel = row * COLS + col;
            if(sel >= CELLS) sel = CELLS - 1;
        }
        if(k == K_PGUP) {
            int first = scroll * COLS;
            if(sel == first) {
                scroll = (scroll > ROWS) ? scroll - ROWS : 0;
                first = scroll * COLS;
            }
            sel = first;
        }
        if(k == K_PGDOWN) {
            int last = (scroll + ROWS) * COLS - 1;
            if(last >= CELLS) last = CELLS - 1;
            if(sel == last) {
                scroll = (scroll + ROWS < MAX_SCROLL) ? scroll + ROWS : MAX_SCROLL;
                last = (scroll + ROWS) * COLS - 1;
                if(last >= CELLS) last = CELLS - 1;
            }
            sel = last;
        }
        keep_visible();
    }
}

/* V110PYTHON: what is opened next. Python stays as HOME left it until another app opens; its file's changes are asked
   about first, over HOME (measured: "Save this file?"); BACK there, and HOME stays */
int home_run(void)
{
    mod_off();
    theme_splash();             /* show the Femboy welcome line on every HOME entry */
    while(1) {
        int a = home_pick();
        mod_off();          /* ALPHA does not go on into the app */
        if(a == PYTHON_APP || python_leave(draw_screen)) return a;
    }
}
