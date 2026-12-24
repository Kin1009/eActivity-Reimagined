/* CG100+ (V1DB): the Database app (HOME's G), as OS 02.20 draws it. With + on it is the Periodic Table
   alone (HOME names it so): the constants are in Catalog, people's files in eActivity (cudb.c, home.c).

   Measured on the fx-CG100 emulator with Casio's own OS 02.20 (tests/v1db_ref):
   - The menu: the empty status bar; "Database" in blue (y 23-47); rows of 48 px
     from y 48: Periodic Table, Fundamental Physical Constants (two lines), each
     with its icon and a chevron; the lit row black. OK or RIGHT opens a row,
     BACK and HOME go to HOME. The pictures are the OS's own (assets/db).
   - Periodic Table and Physical Constants: dbtable.c / dbconst.c.
   The element and constant data are read from the OS itself, as its fonts are
   (db_os.c): nothing of Casio's is in CG100+. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "db_assets.h"
#include "database.h"
#include "cudb.h"
#include "homesearch.h"   /* V110SEARCH */
#include <string.h>

extern bopti_image_t img_sys_status;

/* a picture (or rows sy .. sy + h - 1 of it) at frame (x, y) */
void db_blit(int id, int x, int y, int sy, int h)
{
    int w, ih;
    uint16_t const *p = db_img(id, &w, &ih);
    if(!p) return;
    if(h < 0 || sy + h > ih) h = ih - sy;
    for(int r = 0; r < h; r++) {
        int yy = FR_Y + y + r;
        if(yy < 0 || yy >= DHEIGHT) continue;
        uint16_t const *s = p + (sy + r) * w;
        uint16_t *d = gint_vram + DWIDTH * yy + FR_X + x;
        int n = w;
        if(FR_X + x + n > DWIDTH) n = DWIDTH - FR_X - x;
        /* (magenta: the panel's round corners, where the screen behind shows) */
        for(int c = 0; c < n; c++) if(s[c] != 0xF81F) d[c] = s[c];
    }
}

/* V103THEME: a dialog's picture (Store, Search, Not Found...): db_blit, and in a theme its box is a
   popup's panel (theme.h theme_popup_rect: on the page even over the bottom bar) */
void db_panel(int id, int x, int y)
{
    int w, ih;
    if(!db_img(id, &w, &ih)) return;
    theme_popup_rect(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + ih - 1);
    /* V200LANG: the pictures have the English screen behind them round their edges */
    if(lang_cur && (id == DBI_CSTORE || id == DBI_CDLG)) db_blit_rect(id, x, y + 1, 0, 1, w, id == DBI_CDLG ? 145 : 143);
    else db_blit(id, x, y, 0, -1);
}

/* the part (sx, sy) w x h of a picture at frame (x, y) */
void db_blit_rect(int id, int x, int y, int sx, int sy, int w, int h)
{
    int iw, ih;
    uint16_t const *p = db_img(id, &iw, &ih);
    if(!p || sx < 0 || sy < 0 || sx + w > iw || sy + h > ih) return;
    for(int r = 0; r < h; r++) {
        int yy = FR_Y + y + r;
        if(yy < 0 || yy >= DHEIGHT) continue;
        uint16_t const *s = p + (sy + r) * iw + sx;
        uint16_t *d = gint_vram + DWIDTH * yy + FR_X + x;
        for(int c = 0; c < w && FR_X + x + c < DWIDTH; c++) if(s[c] != 0xF81F) d[c] = s[c];
    }
}

/* the status bar (System's), with text in white after the battery */
void db_status(char const *text)
{
    os_status(&img_sys_status);
    if(text && text[0]) {
        /* cut to the bar */
        char t[80];
        int n = text[0] == LANG_MARK && text[1] == LANG_MARK ? 2 : 0, w = 0;     /* V200LANG: LANG_RAW: a file's own title */
        while(text[n] && n < (int)sizeof t - 1) {
            int k = cudb_char_len(text + n);
            char one[3] = { text[n], k > 1 ? text[n + 1] : 0, 0 };
            int cw = os_text_width(OSF_MENU, one);
            if(40 + w + cw > at_right(380)) break;
            w += cw;
            n += k;
        }
        memcpy(t, text, n);
        t[n] = 0;
        os_text(FR_X + 39, FR_Y + 3, OSF_MENU, OS_WHITE, t);
    }
}

//--- The menu ------------------------------------------------------------------------

static int menu_sel;

/* V200LANG: the pictures' words in the language on show: its lines from the OS's (the Constants' two, or one) */
static void row_words(int i, int y, bool lit)
{
    drect(FR_X + 36, FR_Y + y, FR_X + 351, FR_Y + y + 47, lit ? OS_BLACK : OS_WHITE);
    char const *a = TR(i ? "Fundamental" : "Periodic Table"), *b = i ? TR(LANG_ID(3058, "Physical Constants")) : "";
    uint16_t fg = lit ? OS_WHITE : OS_BLACK;
    os_text_raw(FR_X + 36, FR_Y + y + (*b ? 7 : 16), OSF_MENU, fg, a);
    os_text_raw(FR_X + 36, FR_Y + y + 26, OSF_MENU, fg, b);
}

static void draw_menu(void)
{
    os_clear();
    os_status(&img_sys_status);
    if(lang_cur) os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Database");
    else db_blit(DBI_TITLE, 0, 23, 0, -1);
    for(int i = 0; i < 2; i++) {
        int y = 48 + 48 * i;
        /* V103THEME: in Full Screen the row's picture parts at its chevron, which keeps to the right
           edge, and the gap is the row's own colour (a white strip ran through the lit row) */
        int sy = 96 * i + 48 * (menu_sel == i);
        if(FR_DR) {
            db_blit_rect(DBI_ROWS, 0, y, 0, sy, 352, 48);
            drect(FR_X + 352, FR_Y + y, FR_X + at_right(352) - 1, FR_Y + y + 47, menu_sel == i ? OS_BLACK : OS_WHITE);
            db_blit_rect(DBI_ROWS, at_right(352), y, 352, sy, OS_W - 352, 48);
        }
        else db_blit(DBI_ROWS, 0, y, sy, 48);
        if(lang_cur) row_words(i, y, menu_sel == i);
        if(menu_sel == i) {             /* V101FIX: the lit bar to the right edge (Casio's picture stops at x 377) */
            drect(FR_X + at_right(378), FR_Y + y, FR_X + list_end(false), FR_Y + y + 47, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 47);
        }
    }
}

/* V110SEARCH: what HOME's search opens here: the Periodic Table (an element's page) or the Physical
   Constants (one lit); BACK there goes back to the search */
static int preset_what = -1, preset_arg = -1;
void db_preset(int what, int arg) { preset_what = what; preset_arg = arg; }

/* V110AUDITMATHS (measured): after HOME, Database opens where it was left: the constant to copy, the element */
bool db_resume;
static bool left_in, left_at;           /* HOME was pressed inside the lit row's part; on the menu */
static bool part_run(void)
{
    bool home = menu_sel == 0 ? db_table_run() : menu_sel == 1 ? db_const_run() : menu_sel == 2 ? cudb_run()
              : learn_run();            /* V110LEARN */
    db_resume = false;
    left_in = home;
    key_wait_release();
    return home;
}

os_next_t db_run(void)
{
    key_wait_release();
    if(preset_what >= 0) {
        int what = preset_what, arg = preset_arg;
        preset_what = -1;
        bool home = what == 0 ? (arg >= 1 ? db_elem_open(arg) : db_table_run()) : arg >= 0 ? db_const_open(arg) : db_const_run();
        db_img_free();
        os_key_last = home ? K_HOME : K_BACK;
        return GO_HOME;
    }
    if(os_extras) {
        /* + on: HOME's Periodic Table: the constants are in Catalog > Sci Constants and
           My files is eActivity (home.c), so the table opens at once and BACK goes to HOME */
        db_resume = left_in && !os_from_search;     /* V110AUDITMATHS: left by HOME: on the same element again */
        menu_sel = 0;
        part_run();
        db_img_free();
        return GO_HOME;
    }
    db_resume = left_in && !os_from_search && menu_sel < 2;
    if(os_last_app != os_cur_app) db_resume = left_at = false;
    if(!db_resume && (!left_at || os_from_search || menu_sel >= 2)) menu_sel = 0;
    left_in = left_at = false;
    bool home = db_resume && part_run();
    while(!home) {
        int n = 2;
        draw_menu();
        dupdate();
        int k = key_wait();
        left_at = k == K_HOME;
        if(k == K_HOME || (k == K_BACK && os_from_search)) break;       /* V110AUDITMATHS: BACK does nothing here, as on the OS (but from HOME's search it is the results again) */
        if(k == K_UP) menu_sel = (menu_sel + n - 1) % n;
        if(k == K_DOWN) menu_sel = (menu_sel + 1) % n;
        menu_sel = list_page(k, menu_sel, 0, n, n);
        if(k == K_OK || k == K_RIGHT || k == K_EXE) {
            home = part_run();
            key_wait_release();
        }
    }
    db_img_free();
    return GO_HOME;
}
