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

/* V200EDGES: a list draws the row that is only partly on its page too, cut at the page's edge (edge.c):
   for(i = top, y = 48; i < n && page_row(y, 24, 48, TO_PAGE); i++, y += 24, page_row_end()) { ... } */
#define PAGE_END (FR_H - 1)             /* the last row of a page without tabs: page_row's TO_PAGE */
#define TABS_END at_bottom(191)         /* ... and above a tab bar: TO_TABS (less code at each call) */
enum { TO_PAGE = -1, TO_TABS = -2 };
bool page_row(int y, int h, int y0, int y1);
void page_row_end(void);

/* V200READING: a page that is read (readpage.c): its title is its first line and goes with the text, so what is read has the whole
   screen. p is the place, kept by the page: 0 shows the title at row 24 and the text from row body on; later the text begins at READ_TOP.
       os_clear(), the status bar;  if(!p) the title;
       for(i = read_line(&r, p), y = read_y(&r, p); i < r.n && page_row(y, high(i), y0, TO_PAGE); y += high(i++), page_row_end()) line i at y;
       read_bar(&r, p);  ...  p = read_key(&r, key, p);
   stays: the title doesn't go (a table wider than the screen, whose arrows stand beside it) */
#define READ_TOP 24
typedef struct { int n, body, end; int (*high)(int i); bool stays; } read_page_t;      /* n lines; end: the row they must end before; line i's height */
int read_line(read_page_t const *r, int p);             /* the first line on show */
int read_y(read_page_t const *r, int p);                /* its top */
int read_fits(read_page_t const *r, int p);             /* the line after the last whole one */
int read_last(read_page_t const *r);                    /* the last place: the end of the text is on show */
int read_key(read_page_t const *r, int k, int p);       /* UP DOWN a line, PGUP PGDOWN what is on show less a line; other keys: p in its limits */
void read_bar(read_page_t const *r, int p);             /* the scroll bar, when there is more than the page holds */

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

/* V200CATBACK (keywait.c). Every press is kept, whatever the program does meanwhile, and comes at the next key waits.
   os_key_next: the one that comes next, -1 none; os_leaving: is a BACK, HOME or AC among them: work that only fills the screen it
   leaves can be left out. os_keys_taken: the keys up to now were the app's own (a script, an animation): none of them comes.
   os_typed: every editor calls it where the key just given put a character in: held, the key goes on typing. Not for what puts in a
   template or a word, and not when there was no room */
int os_key_next(void);
bool os_leaving(void);
void os_keys_taken(void);
void os_typed(void);
bool os_type_again(void);       /* the key just given is one held, typing on: an editor with a SHIFT or ALPHA of its own puts it back */
void os_type_stop(void);        /* a panel opens over the line: the key held types no more (a popup's own "release") */
void keypad_mod_put(int m);     /* calc.c: SHIFT or ALPHA as they were */

/* V200HOLD: keys held down in a list. list_step: UP or DOWN (LEFT or RIGHT) by one, round to the other end on a fresh
   press only: a held key stops at the end (extras; Casio's own goes round). page_on: call it after PAGE UP or
   PAGE DOWN has moved to row at of n: the key goes on while held until the end is reached (cg.h, key_hold_on).
   A screen where a page key is a switch, or goes to the first / last field, does not call it */
extern bool os_extras;
/* V200GLIDE: a held arrow has come to the last row it can go to: the selector slows down on its way there (menuanim.c).
   (weak: one of them, whichever files a test is built from) */
__attribute__((weak)) bool os_list_end;
static inline int list_step(int k, int sel, int n)
{
    if(n <= 0) return sel;
    bool stay = os_extras && key_held_ms() > 0, up = k == K_UP || k == K_LEFT;
    os_list_end = stay && sel == (up ? 1 : n - 2);
    if(up) return sel > 0 ? sel - 1 : stay ? sel : n - 1;
    if(k == K_DOWN || k == K_RIGHT) return sel < n - 1 ? sel + 1 : stay ? sel : 0;
    return sel;
}
static inline void page_on(int k, int at, int n)
{
    if((k == K_PGUP && at > 0) || (k == K_PGDOWN && at < n - 1)) key_hold_on();
}
/* ... and only the panel's rows y0 to y1 (of the 224) sent, when nothing has changed since the last frame but in them, and in
   them only in the columns x0 to x1 (inside a popup's panel: a theme maps no more than those) */
void os_update_rows(int y0, int y1, int x0, int x1);
void os_fill(int x0, int y0, int x1, int y1, uint16_t c);      /* (popup.c) */

/* INP1 (keywait.c): SHIFT then AC = OFF from any screen. os_key_filter() takes
   every key (the simulator's too); os_cur_app is set by main.c's loop */
extern int os_cur_app;
extern int os_cur_subject;              /* V200SUBJ: the subject open over HOME (subject.h; os_cur_app is Database then), -1: none */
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
void os_mod_small(bool lock);   /* a small a in the status bar's ALPHA icon (popup.c) */
void os_alpha_off(void);                /* keywait.c: no ALPHA indicator after this ALPHA (V110GEOM) */
void os_mod_unpatch(uint16_t *frame);       /* keywait.c: the status-bar indicator taken out of a saved frame */
struct expr;
void clip_put(struct expr const *e);    /* a copy goes into the clipboard (NULL: empty it) */
struct expr const *clip_get(void);      /* what it holds (NULL: empty) */
extern unsigned clip_gen;               /* goes up with each copy */
/* V110DAILY: a result screen offers its lit answer each time it draws it: SHIFT 0 copies it (calc.c) */
void clip_offer(struct expr const *e);
void clip_offer_num(double d);
/* CRITSUBJECTSFIX: a result written as text, "A + B = 10001 (17)", "Hex: C8", "1.2x10^-5", "300 kB": its value into out (NULL: only asked);
   false: it has none (a sentence, a list) */
bool clip_value(char const *s, struct expr *out);
bool clip_offered(void);
void clip_offer_drop(void);
void clip_offer_copy(void);
#define K_SWALLOWED (-3)        /* os_key_filter: the key was used up there; the wait goes on */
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
int os_key_wait_watch(int ms);  /* V200POWER (keywait.c): a timed wait that goes on on a dimmed screen: the cable is looked for */
bool os_dimmed(void);
int os_quiet_ms(void);          /* since the last key */
bool os_script_off_due(void);
int os_script_off(void);
void os_script_on(bool on);     /* a script runs: the tick has it look at AC (keywait.c) */
bool os_script_ac(void);        /* AC was tapped since the last look, or is down */
bool os_script_save_due(void);
int os_script_save(void);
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
void home_resume_subject(int s);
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
bool pic_quick(int x, int y, bopti_image_t const *img, int left, int top, int w, int h, int flags);     /* V103PERF: blit.c; false: it is gint's to draw */
static inline void os_picture(int x, int y, bopti_image_t const *img, int left, int top, int w, int h, int flags)
{
#ifndef M2_HOST
    if(!img->data) return;      /* V200REAL: a packed one there was no memory to unpack: nothing, not what lies at address 0 */
    if(!pic_quick(x, y, img, left, top, w, h, flags))
#endif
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
#define OS_OFF_INK(lit) ((lit) ? 0xc618 : 0x8410)     /* a row that can't be used here (+ on only) */

void popup_surface(int x, int y, int w, int h);       /* a panel drawn over the screen (popup coordinates): the theme's page */
/* V103PERF: rows r0 .. r1 - 1 of a panel kept as two bits a pixel (popup_panel.h, err_assets.h; w columns), its row 0 at screen x, y: 0 leaves
   what is there, 1 is white, 2 and 3 are c2 and c3. What is not left in columns c0 .. c1 - 1 of rows b0 .. b1 - 1 is white (a panel without its sign) */
typedef struct { uint16_t c2, c3; int16_t b0, b1, c0, c1; } panel_ink_t;
void os_panel(uint8_t const *bits, int w, int r0, int r1, int x, int y, panel_ink_t const *ink);
extern panel_ink_t const panel_plain, panel_sign, panel_blank;     /* a list's; the message's with its triangle; ... without it */

/* V103THEME: a popup's panel (popup coordinates: x, y, w, h) is on the page in a theme (theme.h
   theme_popup_rect), even over a tab bar's rows */
void theme_popup_rect(int x0, int y0, int x1, int y1);
#define PANEL_BOX(x, y, w, h) theme_popup_rect(OS_X + (x), OS_Y + (y), OS_X + (x) + (w) - 1, OS_Y + (y) + (h) - 1)

/* V110POLISH: the status bar's busy icon (busy.c): turn phase of it, drawn in VRAM; a storage call says when it
   writes; busy_quiet: a save nobody asked for shows none */
/* V200STOP (busy.c): work that may take over WORK_SHOW_MS. work_begin() .. work_end() around it (they nest: the outer one
   counts); work_stop() in its loops: true once AC or SHIFT AC was pressed: stop and give back what was taken. The
   evaluators (ev_*, cas_*) ask by themselves and fail then. After work_end() != 0 nothing of the work may be kept or
   shown as an answer: put back what it changed, then work_break(how, behind): Casio's "Break". The AC that stopped it
   is used up. The turning icon comes by itself; no work draws its own */
enum { WORK_BREAK = 1, WORK_OFF, WORK_KEY };       /* WORK_KEY: work_any_key() was said, and a key was pressed: it is the next key */
void work_any_key(void);        /* after work_begin: any key ends it, not only AC (V200EQFAST: a picture the key will change) */
bool os_key_there(void);        /* keywait.c: a key has been pressed, or the one held is about to repeat */
extern uint8_t volatile work_halt;
extern uint8_t work_on;
extern bool volatile work_in_giac;     /* giac works: the tick turns the icon, nothing else asks (keywait.c) */
void work_tick(void);
void work_icon_now(void);       /* the icon now, not after WORK_SHOW_MS (a panel that says it takes long) */
void work_icon_keep(void);       /* in the frame that is sent while the work goes on (a progress bar) */
void work_begin(void);
void work_icon_own(void);       /* after work_begin: the app turns the icon itself, with its frames (busy_draw) */
bool work_look(void);
int work_end(void);
void work_break(int how, void (*behind)(void));
bool work_no_message(char const *t);   /* popup.c */
void work_key_used(void);       /* keywait.c */
/* V200EQFAST: the loading bar (busy.c), with the + on, for a graph, a search or a table that takes long: work_meter(LEFT) after
   work_begin(), then what is done of it. The bar comes only when the pace so far says that it takes over 0.4 s in all and
   LEFT ms more. work_done(k, n): k of n parts of the piece at hand; work_part(a, b, n): what follows is parts a to b of n,
   until work_whole() (they nest). Inside another work nothing is counted unless that one asks for work_meter() too */
#define METER_LEFT 250
#define METER_AGAIN 700         /* a finer picture of what is on the screen already */
typedef struct { int lo, hi; } work_span_t;
void work_meter(int left);
void work_done(int k, int n);
work_span_t work_part(int from, int to, int of);
void work_whole(work_span_t was);
bool work_bar_in(uint16_t *frame);     /* theme.c: a frame is sent with the bar in it, then as it was, and the bar goes */
void work_bar_out(uint16_t *frame, bool in);
void work_bar_rest(void);               /* keywait.c: a wait for a key begins: a full bar that no frame took away goes */
bool theme_panel_rows(int x0, int x1, int y0, int y1, uint16_t const *px);     /* px: DWIDTH a row, the panel's own colours */
uint16_t const *theme_panel_now(void);          /* the frame on the panel, NULL: not kept */
uint16_t theme_bar_accent(uint16_t on);
static inline bool work_stop(void) { return work_on && work_look(); }
static inline bool work_halted(void) { return work_on && work_halt; }     /* (nothing worked out now may be kept) */
/* Deep inside an app: work_leave(work_end()): the message, over the screen as it is, then every wait gets BACK, nothing
   is worked out, drawn or said, until the app's own loop asks work_left() (true once) and shows what it goes back to */
extern bool work_leaving;
void work_leave(int how);
bool work_left(void);
int work_back(void);            /* the waits: K_BACK while work_leaving, else -1 */
#ifdef M2_HOST
void sim_work_begin(void);      /* sim.c: SIM_STOPAT, SIM_LOOKMS */
void sim_work_look(void);
extern bool sim_work_looks;
#endif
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
       POP_RAW = 128,          /* V200LANG: the user's own name or text: never translated */
       POP_OFF = 256 };        /* + on: can't be used here: grey (its part file is not installed) */
typedef struct { char const *label; char const *value; uint16_t flags; } popitem_t;
/* V110DAILY: a screen of values offered to SHIFT 0's Clipboard (calc.c) */
void clip_offer_rows(int n, int sel, bool (*row)(int i, popitem_t *it, struct expr *out));
int popup_list(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void));
/* V110AUDITUI: PGUP / PGDOWN in a list, as every list of the OS has them (measured in System, Memory and
   Database): the first / last row on show, then a page at a time. top: the first row on show, vis: how many
   fit, n: all of them. Any other key: sel as it was */
int list_page(int k, int sel, int top, int vis, int n);
/* V200MENUNUM: System > CG100+ > Menu Numbers (off as it starts): the rows of a full-screen menu have the numbers of the OS's own lists.
   menu_number: row i's, on the row as it is there, its top at y, h high (from the 37th on: none). menu_num_key: the row of n that key k
   opens, or -1. MENU_X: where the rows' words begin, with a number or not; MENU_DX: how far that is from where they begin without */
bool menu_nums(void);
void menu_number(int y, int h, int i, bool lit);
int menu_num_key(int k, int n);
#define MENU_NUM_X 9            /* the 24 px badge's: from the lit row's end as in the pop-up lists */
#define MENU_DX (menu_nums() ? MENU_NUM_X + 27 - 18 : 0)
#define MENU_X (18 + MENU_DX)
/* V200READING: a list over the whole screen, 24 px rows with chevrons as Physical Constants' (the subjects' topics and forms, Formulae): the row
   picked, -1 BACK, -2 HOME; *at the lit row and *top the first one on show, kept for the next time. Every row has the big letters. name(i, false):
   row i's name; name(i, true): a shorter one for a row it is too long for, or NULL. A row whose names are both too long has two small lines */
typedef char const *(*menu_name_t)(int i, bool list);
int menu_list(char const *title, menu_name_t name, int n, int *at, int *top);
void menu_name_fit(char const *full, char const *list);     /* (the simulator's) */
/* V200SUBJSEARCH: set before menu_list, for that one list: what CATALOG opens there (catalog.h, find_in_subject); true: HOME */
extern bool (*menu_find)(void);
extern bool menu_small;             /* V210NOTES: the same: smaller letters, for long names; "4.2.1<tab>Trees" has its number in a column */
int popup_pick(int k, int n, bool alpha);       /* the row of n a list's number or letter key picks (alpha: after ALPHA), or -1 */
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
extern bool popup_tip;          /* V200UX: set before a message that is a tip, not a mistake: a blue i, no red triangle */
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
void popup_progress_bar(int permille, int was);     /* only its bar, longer than it was */
void popup_csv_error(int row, int col, void (*behind)(void));
bool popup_filename(char const *label, char *name, int max, void (*behind)(void));
extern bool popup_filename_end;     /* V200UX: the cursor after the old name, which is lit: a letter typed takes its place, an arrow or DEL keeps it */
extern bool popup_filename_space;   /* V200NOTEFIND: [.] types a space */
extern bool popup_filename_empty;   /* V101GEOM3: EXE with nothing typed is taken */
extern char const *popup_filename_title;
void popup_filename_done(void);     /* V210DOC: a part's, before it is left: its words are forgotten */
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
extern bool (*popup_ask_off)(void);     /* V200CABLE: popup_ask closes by itself (-1) once this says so; NULL: never */
extern int popup_exit_also;     /* another key that closes popup_list, as BACK (0: none) */
/* ... and popup_filename with the app's own letters: its status bar's icon, the character a key types (0: none, -1:
   SHIFT or ALPHA, taken), and where the name's line starts (0: as always) */
extern void (*popup_filename_icon)(void);
extern int (*popup_filename_type)(int k);
extern int popup_filename_x;
extern bool popup_art_rule;     /* V110FILES: popup_art only draws a rule (Large Text may use the whole row) */
/* For popups with their own rows (Distribution's Tail list) */
void popup_frame(int y, int h);
/* CRITDATAFIX: Input Descriptions' panel: five of the n lines (line(i); a tab first: indented) from top on, over an OK row;
   UP, DOWN and the page keys move. behind draws the screen under it. The key that closed it */
int popup_lines(char const *(*line)(int i), int n, int top, void (*behind)(void));
void popup_row(int y, bool sel, bool dotted, bool checked);
extern int popup_row_more;      /* set while rows taller than 25 are drawn, 0 after */
void popup_badge(int x, int y, int k, bool sel);
int popup_num_dx(void);         /* V110KEYS (measured): 0; -24 with Show Option Numbers off: the text after a badge moves left */
/* "Enter Value": popup_input with the title at the top of a taller panel */
bool popup_value(char const *title, struct expr *e, void (*behind)(void), int first);
/* A question ("Delete All?" OK / Cancel) in the smaller dialog */
int popup_ask(char const *title, char const *const *items, int n, void (*behind)(void));
bool popup_clear_all(void (*behind)(void));     /* a form's TOOLS > Clear All asks first, as the OS's Delete All does: true: OK */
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
/* An app that is not built yet (Exam Mode, E-CON5): "Coming in a future update." over behind, and true */
bool app_coming(int app, void (*behind)(void));

#endif
