/* CGOS: shared definitions. The real OS draws 384 x 216; the panel is
   396 x 224, so everything is drawn at an offset with a black border. */
#ifndef CGOS_H
#define CGOS_H

#include "cg.h"

#define OS_W   384
#define OS_H   216
#define OS_X   ((DWIDTH - OS_W) / 2)
#define OS_Y   ((DHEIGHT - OS_H) / 2)

/* System > Display Settings > Full Screen (CG100+ option, off by default).

   Every app draws in the FRAME: the OS's 384 x 216 in the middle of the
   396 x 224 panel (black band around it), or with Full Screen the whole
   panel. Frame coordinates start at the frame's top left corner, so the
   OS's own coordinates hang on the real left and top edges unchanged. What
   the OS places from the right or the bottom edge goes through at_right()
   / at_bottom(), so it keeps the same indent from that edge; only the room
   in between grows. Nothing is stretched.

   What is centred on the screen (popups and dialogs; the middle of a plot)
   goes through at_mid_x() / at_mid_y(). popup.c draws straight at OS_X,
   OS_Y, which is the same thing: the middle of the panel in both modes.

   A screen not written for this (only OS_X, OS_Y, over a black clear) must
   run with os_full_screen false: m2_draw, popup_swatch and popup_toggle
   take frame coordinates. */
extern bool os_full_screen;
/* Backlight Level in CG100+: 0 = the OS setting, else fine level 1..34 (lib/backlight.h) */
extern int os_backlight;

#define FR_X   (os_full_screen ? 0 : OS_X)         /* the frame on the panel */
#define FR_Y   (os_full_screen ? 0 : OS_Y)
#define FR_W   (os_full_screen ? DWIDTH : OS_W)    /* its size */
#define FR_H   (os_full_screen ? DHEIGHT : OS_H)
#define FR_DR  (FR_W - OS_W)                       /* how much it grew: 0 or 12 */
#define FR_DB  (FR_H - OS_H)                       /* 0 or 8 */

/* x, y as measured in the OS's 384 x 216 -> frame coordinates */
static inline int at_right(int x)  { return x + FR_DR; }
static inline int at_bottom(int y) { return y + FR_DB; }
static inline int at_mid_x(int x)  { return x + FR_DR / 2; }
static inline int at_mid_y(int y)  { return y + FR_DB / 2; }

/* V101FIX: ONE WIDTH FOR EVERY LIST (Sayer, 18 Dec: his rule wins over Casio's, so it
   holds with SIM_VANILLA too). With no scrollbar a list's lit bar and its rows run the
   whole width, to the frame's right edge (x 383; 395 in Full Screen). With one, its 3 px
   thumb sits flush on that edge (x 381-383) and the bar runs up to it, one column short
   (x 379) so the two never run together. Every list takes its x from here:
   list_end(has a scrollbar) for the bar, LIST_SB_X for the thumb's middle column. */
static inline int list_end(bool sb) { return sb ? FR_W - 5 : FR_W - 1; }
#define LIST_SB_X (FR_W - 2)
/* ... and a popup's list (popup coordinates, inside its panel: x 31 to 351, the 2 px
   margin of its left side kept on the right): the bar to 351, or to 347 when the list
   scrolls and its thumb is at 349-351. A popup that scrolls sets popup_scrolls while
   its rows are drawn (popup_row reads it) and clears it after. */
extern bool popup_scrolls;
#define POP_BAR_END (popup_bar_end ? popup_bar_end : popup_scrolls ? 347 : 351)
extern int popup_bar_end;           /* V101GEOM3: 346: Geometry's lists that scroll and its OK / Cancel; Financial's Date behind its entry (cgemu) */

/* Keys on the calculator: key_wait_release() does not wait (keywait.c).
   OS_KEYS_WAIT 1: lib's own, which stops until the key is let go. */
#define OS_KEYS_WAIT 0
#if !defined(M2_HOST) && !OS_KEYS_WAIT
void os_keys_released(void);
int os_key_wait(void);
int os_key_wait_timeout(int ms);
#define key_wait_release() os_keys_released()
#define key_wait() os_key_wait()
#define key_wait_timeout(ms) os_key_wait_timeout(ms)
#endif

/* INP1 (keywait.c): SHIFT then AC = OFF from any screen. os_key_filter() takes
   every key (the simulator's too); os_cur_app is set by main.c's loop */
extern int os_cur_app;
extern bool os_shift_unused;            /* V110KEYS (measured): this K_SHIFT is SHIFT and a key without a use for it: a graph loses its tab bar */
extern bool os_shift_exe, os_hotkeys;   /* V110KEYS: keywait.c, os_key_filter */
int os_message_wait(void);              /* any key closes a message (that key); SHIFT and ALPHA leave it up */
extern int os_key_last;         /* V110SEARCH (keywait.c): the last key an app was given (HOME: it was left with HOME) */
extern bool os_from_search;     /* V110SEARCH (keywait.c; home.c sets it): an app opened by HOME's search: BACK where it opened leaves it */
extern int os_last_app;
int os_key_filter(int k);
/* KEYS1 (capture.c): SHIFT x10, Casio's screen capture (os_key_filter calls it) */
void os_capture(void);
/* KEYS1 (calc.c): the clipboard, shared by every input line. While CLIP (SHIFT 0) is on,
   os_key_filter tags each key but SHIFT, ALPHA and HOME with K_CLIPKEY, so that an
   editor that checks OK, AC or BACK itself hands it on to keypad_type / field_type,
   which take it; an editor that does not hand it on ends CLIP at the next key */
#define K_CLIPKEY 0x400
/* V110DAILY: Undo and Redo, one key pair for every editor: SHIFT BACK and SHIFT OK (nothing on the OS: measured
   in Calculate, OS 02.20). os_key_filter hands them on as these codes (CG100+'s extras only); an input line takes
   them in keypad_type (calc.c), a grid of cells (lists, matrices, the Spreadsheet...) in its own loop (undo_grid) */
#define K_UNDO 0x300
#define K_REDO 0x301
/* V110DAILY: HOME goes HOME from anywhere in an app, as on the OS (measured: from a popup, an error box, an edit
   line): after HOME, every key wait in the app gives HOME again until the app has returned (main.c clears it) */
int os_home_forced(void);
void os_home_clear(void);
void os_home_nest(bool on);
int keypad_clip_filter(int k);
bool keypad_clip(void);
/* the status bar's SHIFT / ALPHA / alpha-lock / CLIP icon at x, y (screen coordinates) */
void keypad_mod_icon(int x, int y);
int keypad_mod(void);
void keypad_mod_clear(void);
/* V110AUDITUI (cgemu: Distribution's and Conic Graphs' fields): SHIFT 0, and SHIFT . with nothing copied, type
   nothing: on a lit value they leave it as it is (they started an empty line in its place) */
bool keypad_types_none(int k);
void keypad_mod_used(bool one);     /* keywait.c: a key goes to the app with SHIFT or ALPHA on */
extern char const *os_back_to;                /* EACT3 (popup.c): the eActivity page HOME goes back to, at the status bar's right */
extern bool os_shift_arrows;               /* keywait.c: SHIFT stays on for an arrow key, the screen uses it */
extern bool os_mod_own;                 /* keywait.c: the screen draws SHIFT/ALPHA itself (V1APPS) */
void os_alpha_off(void);                /* keywait.c: no ALPHA indicator after this ALPHA (V110GEOM) */
void os_mod_unpatch(uint16_t *frame);       /* keywait.c: the status-bar indicator taken out of a saved frame */
struct expr;
void clip_put(struct expr const *e);    /* a copy goes into the clipboard (NULL: empty it) */
struct expr const *clip_get(void);      /* what it holds (NULL: empty) */
extern unsigned clip_gen;               /* goes up with each copy */
/* V110DAILY: a result screen offers its lit answer each time it draws it: SHIFT 0 copies it (calc.c) */
void clip_offer(struct expr const *e);
void clip_offer_num(double d);
bool clip_offered(void);
void clip_offer_drop(void);
void clip_offer_copy(void);
int os_key_handed(void);
/* BAT1 (keywait.c): the clock's tick in CG100+ (lib: cg_tick_ms), and while off */
#define OS_TICK_MS  16
#define OFF_TICK_MS 64
/* The OS's Power Properties: Backlight (dim after ms with no key; 0 = never)
   and Auto Power Off (ms) */
int os_dim_ms(void);
int os_off_ms(void);
/* V200BOOT: Casio's own two values, in the OS's RAM on the calculator (keywait.c; the simulator: sim.c). Only
   Casio's choices are written: 600000 / 3600000, 30000 / 60000 / 180000 */
int os_casio_dim_ms(void);
int os_casio_off_ms(void);
void os_casio_set_dim_ms(int ms);
void os_casio_set_off_ms(int ms);
bool os_casio_known(void);
/* powertime.c: CG100+'s own choices for the two, with the extras: the one in use, one picked (true: the
   Backlight was longer than Auto Power Off and is now the same) */
#define PT_OFFS 9
#define PT_DIMS 8
extern char const *const pt_off_names[PT_OFFS], *const pt_dim_names[PT_DIMS];
int pt_off(void);
int pt_dim(void);
bool pt_set_off(int i);
bool pt_set_dim(int i);
void pt_start(void);            /* the settings loaded */
void pt_settled(void);          /* an off, or CG100+ left: before settings_flush() */
/* ms until the next idle step (the pause save, the dim, the off) is due; does it */
int os_idle_next(void);
void os_idle_step(void);
bool os_off_asked(void);        /* V200SNAP: SHIFT AC while the program works: what AC stops, stops (keywait.c) */
void os_save_now(void);         /* V200SNAP: the pause save, all of it at once (the simulator's IDLE) */
void os_power_off(void);
int os_resume_app(void);
/* BOOT3: started by the loader at power-on: the panel black at once (keywait.c) */
void os_power_on_black(void);
/* BOOT3: CG100+'s power-off picture is on (the extras and System > Power
   Properties > Power-off Animation, now System > CG100+ > Power-off Effect) */
bool os_off_anim(void);
void home_select(int app);
int home_place(void);
void home_place_set(int p);
void home_opened(int app);      /* V110DAILY: HOME's Recent list (home.c) */
int home_eact(void);            /* HOME_ADDIN + n for EACT.g3a, or -1: not in storage (it says so) */
bool home_is_eact(int app);      /* what home_run() gave back is EACT.g3a */

/* A new screen: black panel, white frame. Every screen starts with it. */
void os_clear(void);
/* A 384-wide bar image at row y, over the frame's width: columns before
   split stay by the left edge, the rest go to the right edge, and the gap
   repeats column split (split = OS_W: the last column) */
void os_strip(int y, bopti_image_t const *img, int split);
/* The same for one bar of a stack: rows top .. top + h - 1 of the image */
void os_strip_rows(int y, bopti_image_t const *img, int top, int h, int split);
void os_status(bopti_image_t const *img);    /* the status bar, nothing moves right */
void os_tabs(bopti_image_t const *img);      /* the tab bar, on the bottom edge */
/* V101GEOM2: unpack a packed picture kept until it is first drawn (tools/mkpacked.py ONE); the sim's are there */
int assets_unpack_img(bopti_image_t const *img);
int assets_unpack_rest(void);       /* V110CONIC: the apps' pictures, after HOME's first frame */
/* V200LANG: a picture with words in it is drawn, then its words in the language chosen (lang.c) */
#include "lang.h"
static inline void os_picture(int x, int y, bopti_image_t const *img, int left, int top, int w, int h, int flags)
{
    dsubimage(x, y, img, left, top, w, h, flags);
    if(lang_cur) lang_picture(x, y, img, left, top, w, h);
}
#undef dsubimage
#undef dimage
#define dsubimage os_picture
#define dimage(x, y, img) os_picture(x, y, img, 0, 0, (img)->width, (img)->height, DIMAGE_NONE)
#define OS_SPLIT 360        /* tab bars: the ->| arrow moves right */

#include "cost.h"

#define OS_WHITE 0xffff
#define ICON_BLUE(lit) ((lit) ? 0x9e9f : 0x037d)      /* V110POLISH: the blue of Casio's icons (measured), on the page and on a lit row */
#define OS_BLACK 0x0000

/* Speed, in a loop that unpacks a 2-bit panel (popup_panel.h, err_assets.h):
   when bit index i starts a byte of four white pixels they are stored at
   once (c: the loop's column, of w; x, y: where that pixel goes, in the
   popup's coordinates) and the loop goes on after them */
void popup_surface(int x, int y, int w, int h);       /* a panel drawn over the screen (popup coordinates): the theme's page */
#define PANEL_WHITE4(bits, i, c, w, x, y) \
    if(!((i) & 3) && (c) + 3 < (w) && (bits)[(i) >> 2] == 0x55) { \
        uint16_t *p4_ = gint_vram + DWIDTH * (OS_Y + (y)) + OS_X + (x); \
        p4_[0] = p4_[1] = p4_[2] = p4_[3] = OS_WHITE; c += 3; continue; }

/* V103THEME: a popup's panel (popup coordinates: x, y, w, h) is on the page in a theme (theme.h
   theme_popup_rect), even over a tab bar's rows */
void theme_popup_rect(int x0, int y0, int x1, int y1);
#define PANEL_BOX(x, y, w, h) theme_popup_rect(OS_X + (x), OS_Y + (y), OS_X + (x) + (w) - 1, OS_Y + (y) + (h) - 1)

/* V110POLISH: the status bar's busy icon (busy.c): turn phase of it, drawn in VRAM; a storage call says when it
   writes; busy_quiet: a save nobody asked for shows none */
void busy_draw(int phase);
bool busy_file(int what);
void busy_start(void);
extern bool busy_quiet;

/* The 21 apps of the HOME screen, in the OS's order. */
#define APP_COUNT 21
extern char const *const app_names[APP_COUNT];

typedef enum { GO_HOME, GO_QUIT } os_next_t;
/* CG100+'s additions to Casio's menus are shown (always, on the calculator).
   Only the screen tests turn this off (SIM_VANILLA=1), so that every vanilla
   screen can still be compared pixel for pixel with the real OS's frame.
   It is NOT a user setting: there is no switch for it anywhere. */
extern bool os_extras;

/* What the HOME screen asks main() to do */
#define HOME_EXIT      -2      /* leave CG100+, back to the add-in list */
#define HOME_ADDIN     1000    /* + n: start add-in n of MPM's list */
/* EACT2: eActivity is an add-in of its own, EACT.g3a (../eactivity), opened from its cell on HOME. What it
   leaves in vars_resume for CG100+'s next start (an older CG100+ takes them for no app: HOME) */
#define EACT_FILE      "EACT.g3a"
#define OS_AT_EACT     100     /* eActivity was closed: HOME, its cell lit */
#define OS_IN_EACT     101     /* turned off in eActivity: open it again */

/* HOME screen. Returns the index of the app to open. */
int home_run(void);
/* The other add-ins in storage, for HOME's cells: once, at the start (home.c) */
void home_addins_load(void);
/* The OS's list popup over the screen that behind() draws (without dupdate).
   Returns the item picked, or -1 (BACK). */
int popup_menu(char const *title, char const *const *items, int n, void (*behind)(void));
/* The general list popup: values right-aligned, chevrons, checks, toggles;
   scrolls past 5 items. sel = item selected at first. */
enum { POP_CHEVRON = 1, POP_CHECK = 2, POP_CHECK_ANY = 4, POP_TOGGLE_ON = 8, POP_TOGGLE_OFF = 16,
       POP_VALUE = 32,         /* an editable value: underlined; badges grey on it */
       POP_PILL = 64,          /* a button row: popup_art draws it, no bar */
       POP_RAW = 128 };        /* V200LANG: the user's own name or text: never translated */
typedef struct { char const *label; char const *value; uint8_t flags; } popitem_t;
/* V110DAILY: a screen of values offered to SHIFT 0's Clipboard (calc.c) */
void clip_offer_rows(int n, int sel, bool (*row)(int i, popitem_t *it, struct expr *out));
int popup_list(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void));
/* V110AUDITUI: PGUP / PGDOWN in a list, as every list of the OS has them (measured in System, Memory and
   Database): the first / last row on show, then a page at a time. top: the first row on show, vis: how many
   fit, n: all of them. Any other key: sel as it was */
int list_page(int k, int sel, int top, int vis, int n);
/* + on: a screen's own menu has the numbers the pop-up lists have. menu_number: row i's, 15 x 15 at (x, y) on the row as it
   is there, in its text's colour (nothing with Show Option Numbers off). menu_num_key: the row of n that key k opens, or -1 */
void menu_number(int x, int y, int i, uint16_t ink);
int menu_num_key(int k, int n);
#define MENU_X (os_extras && !popup_num_dx() ? 21 : 18)          /* where the row's words begin */
int popup_value_key(int k);        /* 1: k starts a number, -1: SHIFT or ALPHA, kept, 0: neither */
int popup_list_top(char const *title, popitem_t const *items, int n, int sel, int *top, void (*behind)(void));
/* BAT1: Casio's compact choice popup (System > Power Properties), popup.c */
int popup_choose(char const *title, char const *const *items, int n, int checked, void (*behind)(void));
/* V200BOOT: a long one opened on the choice in use */
int popup_choose_at(char const *title, char const *const *items, int n, int checked, void (*behind)(void));
/* KEYS1: the same, title centred, no check column (SHIFT 0's Clipboard popup) */
int popup_plain(char const *title, char const *const *items, int n, void (*behind)(void));
void popup_dim(void);
/* behind() and popup_dim() on the first pass of a popup's key loop only
   (bool first = true before the loop): the panel drawn after it must cover
   everything the loop draws */
void popup_under(void (*behind)(void), bool *first);
/* set round popup_draw: only the panel is drawn (the dimmed screen is there) */
extern bool popup_keep_under;
/* set with a popup_art that draws outside its own row (a title): popup_list
   then draws the whole panel on every key */
extern bool popup_art_whole;
/* A message in the error panel, one or two lines (l2 may be NULL); any key closes it */
/* Text too wide for the panel wraps between words; the panel grows, and from 8 lines UP and DOWN scroll it */
void popup_message(char const *l1, char const *l2, void (*behind)(void));
/* Calculate's error box: false (nothing drawn) when msg and why fit its own rows */
bool popup_reason(char const *msg, char const *why, void (*behind)(void));
void popup_message3(char const *l1, char const *l2, char const *l3, void (*behind)(void));
extern int popup_msg3_y;
struct expr;
/* The list popups' colour swatches: a label "\x03<n>Name" draws swatch n */
#define POPUP_COLOURS 7
extern uint16_t popup_colours[POPUP_COLOURS];  /* (V110FILES: Graph Colours sets them, theme_graph_colours) */
/* The swatch and the settings switch are also used on app screens: x, y are
   frame coordinates. Everything else here that takes x, y (popup_frame,
   popup_row, popup_badge, popup_art) works in the popup's own, centred ones. */
void popup_swatch(int x, int y, uint16_t fill, uint16_t edge);
void popup_style_icon(int x, int y, bool lighter, uint16_t ink, uint16_t bg);  /* V101SHEET2: Paint Style's pictures */   /* 28 x 17 */
void popup_toggle(int x, int y, bool on, uint16_t c);            /* 26 x 15 */
/* popup_list with the whole frame (its cut panel's bottom edge breaks over a
   white graph) and the rule under the title; set by Distribution, measured
   there. Off for the other apps, which draw as before. */
extern bool popup_whole_frame;
/* V101PROBSIM: with popup_whole_frame, a panel that fits this many rows (1-4; 0: the usual five)
   (measured: Prob Sim's four-choice lists, "Marble Types:", "Refresh Frequency:") */
extern int popup_fit;
extern bool popup_scrolls;         /* V101FIX: see list_end() */
extern bool popup_bar_short;       /* V110GEOM: popup_list's bar to 347 though it does not scroll */
extern char const *popup_filename_foot;  /* V110GEOM: popup_filename in Geometry's Text panel, this help under it */
/* popup_list ended because a key was typed on a POP_VALUE row: the key, else -1 */
extern int popup_typed;
extern int popup_drop;
extern bool popup_right_picks, popup_settings_key;   /* v110g3d: see popup.c */
/* the row that was lit when popup_list's last key picked one (a badge key
   picks another row without lighting it first) */
extern int popup_from;
/* popup_ask's title row: 45; Graph&Table's "Delete All?" was measured at 49 */
extern int popup_ask_title_y;
extern bool popup_ask_framed;
extern bool popup_ask_stretched;    /* V101SHEET2: popup_ask_title_y moved, the panel still stretched */
extern bool popup_title_left;
/* V1APPS: with popup_title_left, the title in blue and this after it in black
   (the CSV file lists' "Load \\DATA"); labels "\x04Name" and "\x05Name" draw a
   folder or a file icon first; a list of no items shows "No Data" */
extern char const *popup_title_more;
extern int popup_closing;       /* a menu being left whole, from any depth (popup.c) */
extern int popup_exit_key;      /* the key that made popup_list return -1 (BACK, AC...) */
/* V1APPS: the CSV dialogs: "Complete!" with its green tick; "CSV error / in row
   [r] / or column [c]"; the File Name entry (letters with the alpha lock on,
   digits; max characters; false: BACK) */
void popup_complete(char const *text, void (*behind)(void));
void popup_progress(char const *name, int permille);
void popup_csv_error(int row, int col, void (*behind)(void));
bool popup_filename(char const *label, char *name, int max, void (*behind)(void));
extern bool popup_filename_empty;   /* V101GEOM3: EXE with nothing typed is taken */
extern char const *popup_filename_title;
void popup_filename_again(void);    /* V101SHEET2: the last dialog taken, dimmed (under a question after it) */   /* V101SHEET2: set, popup_filename has this title over the label (taller) */
/* the popup as popup_list draws it, without showing it (to put a dialog over it) */
void popup_draw(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void));
void popup_draw_top(char const *title, popitem_t const *items, int n, int sel, int top, void (*behind)(void));
/* When set, popup_list calls it after each row: pictures a label cannot hold */
extern void (*popup_art)(int i, int y, bool sel);
/* V110PYTHON: a popup_list whose rows have badges and keys of their own: no numbers are drawn (popup_art draws the
   badges), and a key gives the row it goes to (with POP_PICK: it picks it), or -1 */
#define POP_PICK 0x4000
#define POP_TOP  0x2000         /* ... and the list scrolls to have it first */
extern int (*popup_key)(int k);
extern bool popup_ask_letters;  /* popup_ask: the number keys do nothing */
extern int popup_exit_also;     /* another key that closes popup_list, as BACK (0: none) */
/* ... and popup_filename with the app's own letters: its status bar's icon, the character a key types (0: none, -1:
   SHIFT or ALPHA, taken), and where the name's line starts (0: as always) */
extern void (*popup_filename_icon)(void);
extern int (*popup_filename_type)(int k);
extern int popup_filename_x;
extern bool popup_art_rule;     /* V110FILES: popup_art only draws a rule (Large Text may use the whole row) */
/* For popups with their own rows (Distribution's Tail list) */
void popup_frame(int y, int h);
void popup_row(int y, bool sel, bool dotted, bool checked);
extern int popup_row_more;      /* set while rows taller than 25 are drawn, 0 after */
void popup_badge(int x, int y, int k, bool sel);
int popup_num_dx(void);         /* V110KEYS (measured): 0; -24 with Show Option Numbers off: the text after a badge moves left */
/* "Enter Value": popup_input with the title at the top of a taller panel */
bool popup_value(char const *title, struct expr *e, void (*behind)(void), int first);
/* A question ("Delete All?" OK / Cancel) in the smaller dialog */
int popup_ask(char const *title, char const *const *items, int n, void (*behind)(void));
void popup_ask_draw(char const *title, char const *const *items, int n, int sel);
extern bopti_image_t const *popup_fn_icon;
/* Number entry dialog; e is edited in place (first: a key already typed, or -1); true on EXE */
struct expr;
bool popup_input(char const *label, struct expr *e, void (*behind)(void), int first);
extern int popup_input_x;          /* V101SHEET2: with popup_input_right, the value from this x (0: right-aligned) */
extern int popup_input_pos;             /* V110AUDITGRAPH: where popup_input left its cursor; first -3: opens there */
extern int popup_input_n;          /* V110AUDITMATHS: with popup_input_right, the underline's least length in characters */
extern bool popup_input_right;      /* V101SHEET: popup_input's value right-aligned on a short underline */
/* Calculate */
os_next_t calc_run(void);
/* CG100+: Calculate's search (SHIFT CATALOG) over the screen behind() draws, from HOME. True: the pick
   was typed in Calculate's line (open Calculate to show it); false: nothing typed (a screen opened and
   was left, a "say where" row, or BACK) */
bool calc_search(void (*behind)(void));
/* Settings saved by Calculate's Settings menu (CG100P.CFG): read at start-up */
void calc_load_settings(void);
/* System (System Manager + the CG100+ page) */
os_next_t sys_run(void);
/* Graph&Table */
os_next_t gt_run(void);
/* Equation */
os_next_t eq_run(void);
/* Distribution */
os_next_t dist_run(void);
/* Statistics */
os_next_t stat_run(void);
/* An app that is not built yet. */
os_next_t app_placeholder(int app);
os_next_t app_coming(int app);       /* V101FIX: "Coming in a future update" */

#endif
