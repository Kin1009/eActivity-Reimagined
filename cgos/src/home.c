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
   icon (its top 44 rows), its name below in the narrow font; the first ones
   also open with ALPHA and a letter, up to Z. Opening one hands it to the loader
   (exit code 0x40 + its place in the loader's list), which starts it and
   comes back to CG100+ when it ends. */
#include "cas.h"
#include "os.h"
#include "catalog.h"
#include "theme.h"
#include "menuanim.h"
#include "logos.h"
#include "osfont.h"
#include "settings.h"
#include "website.h"
#include "settings.h"     /* V102: SI_HOMEQ */
#include "casapp.h"       /* V210CAS */
#include "apps.h"
#include "vars.h"
#include "elog.h"
#include "memory.h"
#include "homesearch.h"   /* V110SEARCH */
#include "country.h"      /* V200COUNTRY */
#include "parts.h"        /* V200CORE */
#include "usblink.h"      /* V200KINFIX */
#include "onboard.h"
#include "help.h"         /* V200UX */
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_home_u0, img_home_u1, img_home_u2, img_home_sel, img_home_lit, img_statusbar_home, img_home_solve, img_home_link, img_home_cas, img_home_notes, img_home_subj;
int keypad_mod(void);   /* SHIFT/ALPHA status: K_7 + ALPHA types M */
enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };
#include "x_eqx.h"
#include "subject.h"
#include "lang.h"
#include "vnsch.h"
#include "notes.h"        /* V210NOTES */
#include "database.h"
#include "db_assets.h"
#include "sci.h"
#include "backpic.h"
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
   where a student with a question starts. With + off
   HOME is Casio's, cell for cell. A cell is an app, SOLVE_CELL, or an add-in. */
/* The cells, in order (+ on): Casio's apps, Question, Link, eActivity, Science, the other subjects taken, the add-ins */
#define SOLVE_AT APPS
#define SOLVE_CELL (-1)
static int solve_n(void) { return os_extras && set_v[SI_HOMEQ] == 1 ? 1 : 0; }    /* V102: Question on HOME */
/* USB1: + on, the Link cell after Question: usblink.c, USB as a screen */
#define LINK_AT (SOLVE_AT + solve_n())
#define LINK_CELL (-2)
static int link_n(void) { return os_extras ? 1 : 0; }
/* + on: eActivity after Link. EACT2: it is an add-in of its own (EACT.g3a, built
   from ../eactivity), opened as the other add-ins are but from this cell: 35 KB less in CG100+ */
#define EACT_AT (LINK_AT + link_n())
#define EACT_CELL (-3)
static uint32_t gone;                     /* bit a: app a's part file is not in storage; GONE_*: Question's cell, CAS's (taken_update) */
#define GONE_SOLVE (1u << 30)
#define GONE_CAS (1u << 31)
#define GONE_SCI (1u << 29)               /* Vietnamese, and its science's part is not there */
static int eact_index = -1;               /* EACT.g3a's place in the loader's list, -1: not in storage */
static int eact_n(void) { return os_extras && eact_index >= 0 ? 1 : 0; }  /* show only when EACT.g3a is installed */
/* + on: Science after eActivity: Biology, Chemistry and Physics (sci.c),
   those of My Subjects, together; with none of them taken (the tour was skipped, say) all three: Science is always there */
#define SCI_AT (EACT_AT + eact_n())
#define SCI_CELL (-4)
static uint8_t scis;                      /* how many of them are taken (taken_update) */
static int scicell_n(void) { return os_extras && scis ? 1 : 0; }
static bool is_science(int s) { return s == SJ_BIO || s == SJ_CHEM || s == SJ_PHYS; }
#define SUBJ_AT (SCI_AT + scicell_n())
#define CAS_AT (SUBJ_AT + (os_extras ? ntaken : 0))      /* CAS's, when chosen */
#define ADD_AT (CAS_AT + cas_n())      /* the first add-in's */
bool cudb_run(void);     /* My Files, a row of eActivity's list: opened from here without EACT.g3a */
/* HOME has no input line, so it passes SHIFT and ALPHA on itself (+ on); home_alpha: the key just
   read came after ALPHA (or in A-LOCK) */
static bool home_alpha;
/* 0 alone opens Question: no app has that key */
static bool solve_key(int k) { return solve_n() && !home_alpha && k == K_0; }
static void mod_off(void)
{
    keypad_mod_clear();
    cursor_t c = { 0 };
    if(keypad_mod() != MOD_NONE) keypad_type(&c, K_ALPHA);      /* A-LOCK: ALPHA ends it */
}
/* V200COUNTRY: the app at each place (apps.c's numbers, the United Kingdom's order), as the OS orders HOME in
   each country; Portugal's is International's. A place keeps its key and its badge, whatever app is there */
static uint8_t const orders[2][APP_COUNT] = {
    { 0, 3, 2, 10, 4, 9, 7, 8, 6, 1, 5, 12, 13, 14, 15, 11, 16, 20, 17, 18, 19 },     /* International, Portugal: OS 02.20 */
    { 0, 4, 3, 1, 6, 9, 2, 5, 13, 7, 10, 15, 14, 8, 16, 12, 11, 18, 17, 19, 20 },     /* United States */
};
/* V200KINFIX: OS 02.00's HOME has no E-CON5 (its own screens, in every country): the apps after it move up a place, and
   take that place's key and badge; the rest of the order is 02.20's */
#define APPS (APP_COUNT - country_os200())
static int place_app(int p)
{
    if(country_cur == CTRY_UK) return p;
    uint8_t const *o = orders[country_cur == CTRY_US];
    for(int i = 0; country_os200() && i <= p; i++) if(o[i] == ECON5) return o[p + 1];
    return o[p];
}
static int app_place(int a)
{
    int p = 0;
    while(p < APPS - 1 && place_app(p) != a) p++;
    return p;
}
/* V200SUBJ: + on, the subjects that are taken and have screens of their own (subject.h), after Science, in the list's order;
   the sciences are in its cell */
#define SUBJ_CELL (-16)                 /* + the subject */
static uint8_t taken[NSJ];
static int ntaken;
/* V210NOTES: + on, Notes, the last cell of all, behind the add-ins too: no other icon is anywhere else because of it. Only with notes on the calculator
   (notes.h), and while System > CG100+ > Notes on HOME is On, as it is at first */
#define NOTES_CELL (-6)
static bool notes_n;
/* V210CAS: the CAS app's, after the subjects', only when chosen (System > CG100+ > CAS on HOME, Off by default) */
#define CAS_CELL (-5)
static int cas_n(void) { return os_extras && set_v[SI_CASHOME] == 1 ? 1 : 0; }
bool app_missing(int a)
{
    if(!os_extras) return false;
    return (a == 12 && !PART_THERE(pyplus)) || ((a == 14 || a == 15) && !PART_THERE(apps)) || (a == 16 && !PART_THERE(probsim));     /* Python, Financial, Geometry, Prob Sim */
}
static bool taken_update(bool look)     /* false: they are what they were. look: also whether each one's part is there (storage is searched) */
{
    uint8_t now[NSJ];
    int n = 0;
    int ns = 0;
    for(int s = 0; s < NSJ; s++) if(subjects[s].cell && subject_shown(s) && (!look || subjects[s].there())) {
        if(is_science(s)) ns++;
        else now[n++] = (uint8_t)s;
    }
    if(vn_mode() && !ns) ns = look ? PART_THERE(vn) : scis;      /* (Vietnam's science is there without the A-level files) */
    bool const nt = os_extras && set_v[SI_NOTESHOME] == 1 && (look ? notes_home_can() : notes_n);
    uint32_t g = gone;
    if(look && os_extras) {
        g = 0;
        for(int a = 0; a < APP_COUNT; a++) if(app_missing(a)) g |= 1u << a;
        if(solve_off()) g |= GONE_SOLVE;
        if(cas_n() && !PART_THERE(casapp)) g |= GONE_CAS;
        if(vn_mode() && !PART_THERE(vn)) g |= GONE_SCI;
    }
    if(!os_extras) g = 0;
    bool const same = g == gone;
    gone = g;
    if(n == ntaken && !scis == !ns && !memcmp(now, taken, (size_t)n) && nt == notes_n) return !same;
    notes_n = nt;
    scis = (uint8_t)ns;
    memcpy(taken, now, sizeof taken);
    ntaken = n;
    return true;
}
static int cells_n(void);
static int cell_item(int c)
{
    if(notes_n && c == cells_n() - 1) return NOTES_CELL;
    if(solve_n() && c == SOLVE_AT) return SOLVE_CELL;
    if(c < APPS) return place_app(c);
    if(link_n() && c == LINK_AT) return LINK_CELL;
    if(eact_n() && c == EACT_AT) return EACT_CELL;
    if(scicell_n() && c == SCI_AT) return SCI_CELL;
    if(cas_n() && c == CAS_AT) return CAS_CELL;
    if(c < ADD_AT) return SUBJ_CELL + taken[c - SUBJ_AT];
    return c - ADD_AT + APP_COUNT;      /* an add-in */
}
static int app_cell(int a)
{
    return app_place(a);
}
#define IS_SUBJ(it) ((it) <= SUBJ_CELL + NSJ - 1)
static int subj_cell(int s)             /* -1: it has none. A science: the Science cell */
{
    if(is_science(s)) return scicell_n() && subject_shown(s) && subjects[s].there() ? SCI_AT : -1;
    for(int i = 0; i < ntaken; i++) if(taken[i] == s) return SUBJ_AT + i;
    return -1;
}
static int add_n(void) { return os_extras ? nadd : 0; }
#define CELLS (ADD_AT + add_n() + notes_n)
static int cells_n(void) { return CELLS; }
#define TOTAL_ROWS ((CELLS + COLS - 1) / COLS)
#define MAX_SCROLL (TOTAL_ROWS - ROWS)

/* THEME1: the lit tile (rows 5-42 of the cell, x 6-85, its corners rounded
   over 3 rows: measured) takes the theme's selection colours; its name under
   it stays on the page */
static void lit_tile(int x, int y)
{
    theme_sel_rect(x + 6, y + 8, x + 85, y + 39);
    anim_home(x + 6, y + 5, x + 85, y + 42);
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

/* V201HOMEKEYS in ours: the letters go on by place after Casio's apps, up to Z, whatever is in the cells: one that isn't
   there (eActivity not in storage, Question switched off, no E-CON5 on OS 02.00) leaves no letter out. 0: past Z */
#define LETTER_AT 20                    /* the cell of L, the last of Casio's letters */
#define LETTERS 15                      /* L-Z */
static int place_letter(int cell) { return cell < LETTER_AT + LETTERS ? 'L' + cell - LETTER_AT : 0; }
static void draw_place(int x, int y, int cell, bool selected)
{
    int l = place_letter(cell);
    if(l) draw_badge(x, y, l, selected);
}

/* V200KINFIX: + on, an app that is not built yet is grey (Kin1009's idea), and so is one whose part file is not in storage:
   Casio's own dimmed grey for its icon's lines, its badge and its name, a light one for its colours; on the lit tile the grey
   is on the black, every other dot of the icon (a theme's grey there is nearly its white) */
static void grey_cell(int x, int y, bool selected)
{
    for(int r = 5; r < CELL_H; r++)
        for(int c = 0; c < CELL_W; c++) {
            uint16_t *v = gint_vram + DWIDTH * (y + r) + x + c;
            int g = (*v >> 5 & 63) * 2 + (*v >> 11) + (*v & 31);
            if(selected && r < 43) { if(g > 60 && c > 8 && c < 83) *v = c < 70 && (r + c) & 1 ? OS_BLACK : 0x8410; }
            else if(g < 180) *v = g < 60 ? 0x8410 : 0xc618;
        }
}

static void draw_solve(int x, int y, bool selected)
{
    dsubimage(x, y, &img_home_solve, 0, selected ? CELL_H : 0, CELL_W, CELL_H, DIMAGE_NONE);
    if(lang_cur) {      /* V200LANGTEXT: the picture's own name is English */
        char const *t = TR("Question");
        os_fill(x, y + 44, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
        os_text_raw(x + (CELL_W - os_text_raw_width(OSF_NARROW, t)) / 2, y + 45, OSF_NARROW, OS_BLACK, t);
    }
    draw_place(x, y, SOLVE_AT, selected);      /* (the picture itself has another one) */
    if(gone & GONE_SOLVE) grey_cell(x, y, selected);
    if(selected) lit_tile(x, y);
}

static void cell_text(int x, int y, bool selected, char const *t)
{
    int w = os_text_raw_width(OSF_NARROW, t);
    os_text_raw(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, selected ? OS_WHITE : OS_BLACK, t);
}

/* V200KINFIX: its icon (tools/mklink.py), drawn as Casio's: assets/home_link.png, unselected over selected */
static void draw_own(int x, int y, bool selected, bopti_image_t const *img, int cell, char const *name)
{
    assets_unpack_rest();
    if(selected) dsubimage(x, y, img, 0, CELL_H, CELL_W, CELL_H, DIMAGE_NONE);
    else {      /* (speed: the picture is only here, the rest is the page) */
        os_fill(x, y, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
        dsubimage(x + 14, y + 8, img, 14, 8, 64, 32, DIMAGE_NONE);
    }
    draw_place(x, y, cell, selected);
    cell_text(x, y, false, name);
    if(cell == CAS_AT && gone & GONE_CAS) grey_cell(x, y, selected);
    if(selected) lit_tile(x, y);
}
static void draw_link(int x, int y, bool selected) { draw_own(x, y, selected, &img_home_link, LINK_AT, "Link"); }
static void draw_cas(int x, int y, bool selected) { draw_own(x, y, selected, &img_home_cas, CAS_AT, "CAS"); }     /* tools/mkcas.py */
static void draw_notes(int x, int y, bool selected) { draw_own(x, y, selected, &img_home_notes, CELLS - 1, "Notes"); }     /* tools/mknotes.py */

/* V200SUBJ: assets/home_subj.png (tools/mksubjects.py): a column for each subject with a cell, in the list's order */
static void draw_subject(int s, int x, int y, bool selected)
{
    int c = 0;
    for(int i = 0; i < s; i++) c += subjects[i].cell != NULL;
    assets_unpack_img(&img_home_subj);
    if(selected) dsubimage(x, y, &img_home_subj, CELL_W * c, CELL_H, CELL_W, CELL_H, DIMAGE_NONE);
    else {
        os_fill(x, y, x + CELL_W - 1, y + CELL_H - 1, OS_WHITE);
        dsubimage(x + 14, y + 6, &img_home_subj, CELL_W * c + 14, 6, 64, 36, DIMAGE_NONE);
    }
    draw_place(x, y, subj_cell(s), selected);
    if(selected) lit_tile(x, y);
    char const *t = TR(subjects[s].cell);
    int w = os_text_raw_width(OSF_NARROW, t);
    os_text_raw(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, OS_BLACK, t);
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
            snprintf(add_name[k], sizeof add_name[k], "%s", f[i].name);       /* (a file's name can be longer) */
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

/* ALPHA + these type L-Z: the badges of the cells from LETTER_AT on */
static uint8_t const letter_keys[LETTERS] = {
    K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0,
};

/* eActivity's cell (a page with thick lines of text) and Science's (a flask): logos.h; the name in the narrow font */
static void draw_logo_cell(int x, int y, bool selected, int logo, int cell, char const *name)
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
    draw_place(x, y, cell, selected);
    int w = os_text_width(OSF_NARROW, name);
    os_text(x + (CELL_W - w) / 2, y + 45, OSF_NARROW, OS_BLACK, name);
    if(cell == SCI_AT && gone & GONE_SCI) grey_cell(x, y, selected);
    if(selected) lit_tile(x, y);
}
static void draw_eact(int x, int y, bool selected) { draw_logo_cell(x, y, selected, LOGO_EACT, EACT_AT, "eActivity"); }
static void draw_sci(int x, int y, bool selected) { draw_logo_cell(x, y, selected, LOGO_SCI, SCI_AT, "Science"); }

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
    draw_place(x, y, ADD_AT + k, selected);
    if(selected) lit_tile(x, y);
    int len = (int)strlen(add_name[k]);
    char t[17];
    memcpy(t, add_name[k], len + 1);
    while(len > 1 && os_text_raw_width(OSF_NARROW, t) > CELL_W - 2) t[--len] = 0;
    /* many add-ins have the same picture twice: the lit name shows which one is selected */
    if(selected) {
        drect(x, y + ICON_ROWS, x + CELL_W - 1, y + CELL_H - 2, OS_BLACK);
        theme_sel_rect(x, y + ICON_ROWS, x + CELL_W - 1, y + CELL_H - 2);
    }
    cell_text(x, y, selected, t);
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
    while(n < RECENT && recent[n] >= 0) { names[n] = recent[n] < APP_COUNT ? app_names[recent[n]] : subjects[recent[n] - APP_COUNT].name; n++; }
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

static void draw_cell(int i, int x, int y, bool selected)
{
    cell_part(i, x, y, selected, 0, 0, CELL_W, CELL_H);
    /* V200COUNTRY: the pictures have the United Kingdom's badges: the character of the app's place here (measured:
       nothing else of a cell differs), from the cell that has it */
    int p = app_place(i);
    if(p != i) cell_part(p, x, y, selected, 74, 9, 7, 9);
    cell_name(i, x, y);
    if(os_extras && (!apps[i].run || gone >> i & 1)) grey_cell(x, y, selected);
    if(selected) lit_tile(x, y);
}

/* V200COUNTRY: the country's badge in the status bar: "UK" is in its picture; the others' letters in the same box,
   none for International */
static void draw_country_badge(void)
{
    if(country_cur == CTRY_UK) return;
    if(country_cur == CTRY_INT) drect(FR_X + 39, FR_Y + 2, FR_X + 73, FR_Y + 19, OS_BLACK);
    else {
        char const *const t = country_cur == CTRY_US ? "US" : "PT";
        drect(FR_X + 41, FR_Y + 4, FR_X + 71, FR_Y + 17, OS_BLACK);
        os_text_raw(FR_X + 57 - os_text_raw_width(OSF_MENU, t) / 2, FR_Y + 3, OSF_MENU, OS_WHITE, t);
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
    theme_blend_tidy();         /* V200SMOOTH */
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
        if(it == CAS_CELL) { draw_cas(x, y, i == sel); continue; }
        if(it == NOTES_CELL) { draw_notes(x, y, i == sel); continue; }
        if(IS_SUBJ(it)) { draw_subject(it - SUBJ_CELL, x, y, i == sel); continue; }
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

void home_preview(void) { taken_update(false); draw_screen(); }      /* (mytheme.c) */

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
        else if(it == CAS_CELL) draw_cas(x, y, i == sel);
        else if(it == NOTES_CELL) draw_notes(x, y, i == sel);
        else if(IS_SUBJ(it)) draw_subject(it - SUBJ_CELL, x, y, i == sel);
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
    if(a < 0 || a >= APP_COUNT || app_coming(a, draw_screen)) return HS_BACK;
    if(a != PYTHON_APP && !python_leave(draw_screen)) return HS_BACK;      /* V110PYTHON */
    bool was = os_from_search;
    void (*behind)(void) = catalog_behind;      /* (CATALOG in the app clears it: HOME behind the search again) */
    os_from_search = true;
    os_cur_app = a;
    home_opened(a);             /* V110MERGE: an app the search opened is in HOME's Recent too (V110DAILY) */
    ELOG(elog_app, app_names[a]);
    memory_app_opened(a);
    parts_look_again();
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

/* EACT2: eActivity: its add-in, for the loader. Not in storage: say so; My Files needs no add-in */
int home_eact(void)
{
    if(eact_index >= 0 && file_size(EACT_FILE) > 0) return HOME_ADDIN + eact_index;
    static char const *const items[] = { "Open My Files", "Cancel" };
    if(!eact_n() || popup_ask(EACT_FILE " is not in storage", items, 2, draw_screen) == 0) cudb_run();     /* (never there: its cell isn't either, so this is a search's "My files") */
    return -1;
}
bool home_is_eact(int app) { return eact_index >= 0 && app == HOME_ADDIN + eact_index; }
/* V200SNAP: which tile is lit and how far the page has scrolled, kept over a long off (keepscr.c) */
int home_place(void) { return scroll << 8 | sel; }
void home_place_set(int p) { taken_update(false); if((p & 255) >= CELLS) taken_update(true); if((p & 255) < CELLS && p >> 8 < TOTAL_ROWS) { sel = p & 255; scroll = p >> 8; } }
/* V200UX: Question put on HOME or taken off it (System > CG100+, the tour): the lit cell stays the one it was */
static int8_t had = -1;
static void solve_moved(void)
{
    int const now = solve_n();
    if(had >= 0 && now != had) {
        if(now && sel >= SOLVE_AT) sel++;
        else if(!now && sel > SOLVE_AT) sel--;
    }
    had = (int8_t)now;
}
/* INP1: the app opened without HOME (a resume after SHIFT+AC): lit when HOME comes back */
void home_select(int app)
{
    solve_moved();
    if(app >= 0 && app < APP_COUNT) sel = app_cell(app);
    if((app == OS_AT_EACT || app == OS_IN_EACT) && eact_n()) sel = EACT_AT;
}

/* V200SUBJ: a subject over HOME: its lists, opened where HOME left them the last time. For what asks which app is open it is Database
   (its files, its keys: its screens were there) */
static int8_t subj_left = -1;               /* HOME was pressed in it */
static void subject_open(int s)
{
    if(!python_leave(draw_screen)) return;
    os_cur_app = 11;
    os_cur_subject = s;
    home_opened(APP_COUNT + s);
    ELOG(elog_app, subjects[s].name);
    memory_app_opened(11);
    parts_look_again();
    os_key_last = -1;
    db_resume = subj_left == s;
    subj_left = subjects[s].run() ? (int8_t)s : -1;
    db_resume = false;
    db_img_free();
    os_cur_app = os_cur_subject = -1;
    os_home_clear();
    ELOG(elog_app, NULL);
    os_last_app = 11;
    vars_app_leave();
    hs_files_forget();
}
/* The Science cell: a list of those taken; BACK in one comes back to the list, HOME leaves both, and the cell
   opens the one HOME left again */
static void science_list(void);
static void vn_science_open(void)
{
    bool old = false;
    for(int i = 0; i < NSJ; i++) old |= is_science(i) && subject_shown(i) && subjects[i].there();
    while(1) {
        os_cur_app = 11;
        ELOG(elog_app, "Science");
        memory_app_opened(11);
        parts_look_again();
        os_key_last = -1;
        int const r = vn_open(false, old);
        db_img_free();
        os_cur_app = -1;
        os_home_clear();
        ELOG(elog_app, NULL);
        os_last_app = 11;
        vars_app_leave();
        hs_files_forget();
        if(r != VN_OLD) return;
        science_list();
        if(subj_left >= 0) return;
    }
}
static void science_open(void)
{
    if(!python_leave(draw_screen)) return;
    if(!vn_mode() || (subj_left >= 0 && is_science(subj_left))) science_list();
    else if(PART_READY(vn, draw_screen)) vn_science_open();
    else science_list();                    /* (it has said which file is missing: the English pages are still here) */
}
static void science_list(void)
{
    static int at;
    bool in = subj_left >= 0 && is_science(subj_left) && subject_shown(subj_left) && subjects[subj_left].there();
    while(1) {
        char const *names[NSJ];
        int s[NSJ], n = 0;
        for(int i = 0; i < NSJ; i++) if(is_science(i) && subject_shown(i) && subjects[i].there()) { names[n] = TR(subjects[i].name); s[n++] = i; }
        if(!n) return;
        if(in) { for(int i = 0; i < n; i++) if(s[i] == subj_left) at = i; }
        else if(sci_list_pick(names, n, &at) < 0) return;
        in = false;
        subject_open(s[at]);
        if(subj_left >= 0) return;
    }
}
/* V210NOTES: the same for Notes */
static void notes_app_open(void)
{
    if(!python_leave(draw_screen)) return;
    os_cur_app = 11;
    os_cur_subject = NOTES_PLACE;
    ELOG(elog_app, "Notes");
    memory_app_opened(11);
    parts_look_again();
    os_key_last = -1;
    notes_home();
    db_img_free();
    os_cur_app = os_cur_subject = -1;
    os_home_clear();
    ELOG(elog_app, NULL);
    os_last_app = 11;
    vars_app_leave();
    hs_files_forget();
}
/* V210CAS: the CAS app over HOME or its search. For what asks which app is open it is Database, as a subject is; HOME: true */
void cas_app_here(bool on)
{
    os_cur_app = on ? 11 : -1;
    os_cur_subject = on ? CAS_PLACE : -1;
}
bool cas_app_open(void)
{
    if(!PART_READY(casapp, draw_screen) || !python_leave(draw_screen)) return false;
    cas_app_here(true);
    ELOG(elog_app, "CAS");
    memory_app_opened(11);
    parts_look_again();
    os_key_last = -1;
    bool home = calc_cas();
    cas_app_here(false);
    os_home_clear();
    ELOG(elog_app, NULL);
    os_last_app = 11;
    vars_app_leave();
    hs_files_forget();
    return home;
}
/* ... after an off in it (main.c) */
void home_resume_subject(int s)
{
    if(s == CAS_PLACE) {                    /* V210CAS */
        for(int i = 0; i < CELLS; i++) if(cell_item(i) == CAS_CELL) sel = i;
        cas_app_open();
        return;
    }
    taken_update(true);
    if(s == NOTES_PLACE) {                  /* V210NOTES */
        if(!notes_n) return;
        sel = CELLS - 1;
        notes_app_open();
        return;
    }
    if(subj_cell(s) < 0) return;
    sel = subj_cell(s);
    subject_open(s);
}

static int home_pick(void)
{
    static bool looked;
    /* speed: while the view does not scroll, a move draws two cells (each is
       a whole 92 x 64 picture), not the screen */
    int was = -1, was_scroll = -1;
    key_wait_release();
    country_check();
    solve_moved();
    if(os_last_app == 17) parts_files_changed();      /* (Memory: a part may have been deleted or renamed) */
    {   /* the lit cell stays the one it is when there are more or fewer before it */
        int it = sel < CELLS ? cell_item(sel) : 0;
        if(taken_update(looked)) {          /* (the first HOME is on the screen before storage is searched: below) */
            sel = 0;
            for(int i = 0; i < CELLS; i++) if(cell_item(i) == it) sel = i;
        }
        if(sel >= CELLS) sel = CELLS - 1;
        if(scroll > MAX_SCROLL) scroll = MAX_SCROLL;
    }
    keep_visible();
    hs_files_forget();          /* V110SEARCH: after an app, the search reads My files again */
    link_watch(true);
    while(1) {
        cas_free();
        if(back_again()) was = -1;  /* MEMKEEP */
        if(set_full_waits && !cg_screen_on()) { link_full_back(); was = -1; }      /* V200CASIOLINK */
        if(was >= 0 && was_scroll == scroll && !OS_SLOW) cells(was);
        else draw();
        was = sel; was_scroll = scroll;
        assets_unpack_rest();       /* V110CONIC: the apps' pictures, while HOME is on the screen (once) */
        if(!looked) {
            looked = true;
            busy_quiet = true;              /* (nobody asked for these reads: no busy icon, not even the OS's) */
            subject_take();                 /* the installer's answers, put there since the last start */
            bool other = taken_update(true);
            busy_quiet = false;
            if(other) { if(sel >= CELLS) sel = 0; if(scroll > MAX_SCROLL) scroll = MAX_SCROLL; keep_visible(); was = -1; continue; }
        }
    wait:;
        /* V200KINFIX: a cable put in while HOME is showing: "Select Connection Mode", as on Casio's HOME */
        int k = link_watched() ? os_key_wait_watch(link_look()) : key_wait();
        if(k < 0) {
            if(set_full_waits && !cg_screen_on()) { link_watch(false); continue; }
            if(!link_watched() || !link_watch(false)) goto wait;
            if(python_leave(draw_screen)) link_box(draw_screen);
            parts_files_changed();      /* (a computer may have changed the files) */
            taken_update(true);
            was = -1;
            continue;
        }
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
        /* ALPHA and a letter M-Z (L too, where it isn't one of Casio's apps'): the cell that has it; with none there the key does
           nothing (not its number's app) */
        int add = -1;
        for(int i = 0; i < LETTERS; i++) if(k == letter_keys[i] && (i ? home_alpha : APPS <= LETTER_AT)) add = i;
        if(add >= 0 && (!os_extras || LETTER_AT + add >= CELLS)) continue;
        if(add >= 0) {
            int s0 = scroll;
            was = sel;
            sel = LETTER_AT + add;
            keep_visible();
            if(scroll == s0 && !OS_SLOW) cells(was);
            else draw();
            was = sel; was_scroll = scroll;
            k = K_EXE;
        }

        if((k == K_OK || k == K_EXE) && cell_item(sel) == LINK_CELL) {
            /* USB1: Link opens as an app would; HOME or BACK comes back here */
            if(python_leave(draw_screen)) link_run(-1);
            parts_files_changed();
            taken_update(true);
            link_watch(true);
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE) && cell_item(sel) == CAS_CELL) {
            cas_app_open();
            link_watch(true);
            key_wait_release();
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE) && cell_item(sel) == SCI_CELL) {
            /* Science opens as an app would; HOME or BACK comes back here */
            science_open();
            was = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE) && cell_item(sel) == EACT_CELL) {
            /* eActivity opens as an app would; HOME or BACK comes back here */
            int e = home_eact();
            if(e >= 0) return e;
            link_watch(true);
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
            link_watch(true);
            goto searched;
        }
        if(k == K_OK || k == K_EXE) {
            int it = cell_item(sel);
            if(IS_SUBJ(it) || it == NOTES_CELL) {
                catalog_home_exit = search_lit = -1;
                if(it == NOTES_CELL) notes_app_open();
                else subject_open(it - SUBJ_CELL);
                if(catalog_home_exit >= 0 || search_lit >= 0) goto searched;     /* V200SUBJSEARCH: its search went on everywhere */
                link_watch(true);
                key_wait_release();
                was = -1;
                continue;
            }
            if(it < APP_COUNT && app_coming(it, draw_screen)) { was = -1; continue; }
            if(it < APP_COUNT) return it;
            if(addin_there(it - APP_COUNT)) return HOME_ADDIN + add_index[it - APP_COUNT];
            /* (deleted since: its cell is gone) */
            if(sel >= CELLS) sel = CELLS - 1;
            if(scroll > MAX_SCROLL) scroll = MAX_SCROLL;
            keep_visible();
            was = -1;
            continue;
        }
        if(k == K_TOOLS && os_extras) {
            /* V200UX: what HOME had only as a key or a search row, in a list. Exit is first: TOOLS OK leaves, as with the + off */
            static popitem_t const items[] = { { "Exit CG100+", 0, 0 }, { "Search", 0, 0 }, { "Welcome Tour", 0, 0 },
                { "CG100+ Help", 0, 0 }, { "Recent Apps", 0, POP_CHEVRON } };
            /* (V200ONB: Help only if it is wanted) */
            popitem_t shown[5];
            int n = 0;
            for(int i = 0; i < 5; i++) if(i == 3 ? set_v[SI_HELP] : i != 4 || recent[0] >= 0) shown[n++] = items[i];
            int t = popup_list("Tools", shown, n, 0, draw_screen);
            int const it = cell_item(sel);
            if(t == 3 && !set_v[SI_HELP]) t = 4;
            was = -1;
            if(t == 0) return HOME_EXIT;
            if(t == 1) k = K_CATALOG;
            else if(t == 4) k = K_HOME;
            else {
                if(t == 2) onb_run();
                if(t == 3) help_run();
                /* (the tour's subjects and Question: other cells, the same one lit) */
                solve_moved();
                taken_update(true);
                sel = 0;
                for(int i = 0; i < CELLS; i++) if(cell_item(i) == it) sel = i;
                if(scroll > MAX_SCROLL) scroll = MAX_SCROLL;
                keep_visible();
                continue;
            }
        }
        if(k == K_HOME && os_extras) {
            /* V110DAILY: Recent (above) */
            int a = recent_pick();
            if(a >= APP_COUNT) {            /* V200SUBJ */
                if(subj_cell(a - APP_COUNT) >= 0) sel = subj_cell(a - APP_COUNT);
                keep_visible();
                draw();
                catalog_home_exit = search_lit = -1;
                subject_open(a - APP_COUNT);
                if(catalog_home_exit >= 0 || search_lit >= 0) goto searched;
                link_watch(true);
                key_wait_release();
                was = -1;
                continue;
            }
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
            solve_moved();
            if(taken_update(true)) { if(sel >= CELLS) sel = 0; if(scroll > MAX_SCROLL) scroll = MAX_SCROLL; keep_visible(); }      /* (My Subjects, found there) */
            if(search_lit >= 0) { sel = app_cell(search_lit); keep_visible(); search_lit = -1; }     /* (as after the app) */
            country_check();
            was = -1;
            continue;
        }
        bool asked = false;
        for(int i = 0; i < APPS; i++)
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
                if(app_coming(a, draw_screen)) { asked = true; break; }
                return a;
            }
        if(asked) { was = -1; continue; }

        int row = sel / COLS, col = sel % COLS;
        if(k == K_RIGHT || k == K_LEFT) sel = list_step(k, sel, CELLS);     /* V200HOLD */
        if(k == K_DOWN) {
            row = list_step(k, row, TOTAL_ROWS);
            sel = row * COLS + col;
            if(sel >= CELLS) sel = CELLS - 1;
        }
        if(k == K_UP) {
            row = list_step(k, row, TOTAL_ROWS);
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
        page_on(k, sel, CELLS);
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
