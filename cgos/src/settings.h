/* CG100+: the Settings menu every app shares, and the values it sets (one
   versioned record saved to CG100P.CFG). Items, options and defaults are
   Casio's (manual "Settings Menu Details", OS 02.20 frames).

   An app shows its own list:
       static uint8_t const items[] = { SI_ANGLE, SI_GRID, SI_AXES, ... };
       settings_run(items, sizeof items, draw_behind);
   and reads values with the getters below (set_get(SI_GRID) ...). The values
   are shared by every app, as on the real OS (Angle set in Calculate shows
   in Graph&Table). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "os.h"

enum {
    /* General */
    SI_ANGLE,        /* 0 Degree, 1 Radian, 2 Gradian (ev_angle follows) */
    SI_COMPLEX,      /* 0 Real, 1 a+bi, 2 r∠θ (ev_complex follows) */
    SI_DISPLAY,      /* SD_FIX + n (n 0-9), SD_SCI + n (Sci n+1, n 0-9), SD_NORM1, SD_NORM2 */
    SI_FRAC,         /* Fraction Result: 0 improper (d/c), 1 mixed (a b/c) */
    SI_SIMPLIFY,     /* 0 Auto, 1 Manual */
    SI_PIRT,         /* √π Result: on/off */
    SI_X10,          /* ×10 Key: 0 ×10^ (Power), 1 ×10 (Sci), 2 ×10□ (Sci) */
    SI_OPTNUM,       /* Show Option Numbers */
    SI_FMTKEY,       /* FORMAT Key: 0 Toggle, 1 Menu */
    /* CG100+'s own (last in Calculate's list) */
    SI_BIGINT,       /* Unlimited Integers */
    SI_REASONS,      /* Error Reasons */
    SI_EXACTLOG,     /* Exact ln and e */
    /* Graph */
    SI_TABLEGRAPH, SI_VWIN, SI_INEQ, SI_DERIV, SI_COORD, SI_GRID, SI_AXES, SI_LABEL,
    SI_SHOWEQ, SI_SIMUL, SI_PLOTCOL, SI_SKETCH, SI_DRAWTYPE, SI_BACKGROUND,
    /* Statistics */
    SI_VIEWWIN, SI_Q1Q3, SI_SUBNAME, SI_LISTFILE,
    /* Recursion */
    SI_SIGMA,
    /* Spreadsheet */
    SI_AUTOCALC, SI_EDITBOX, SI_CURSOR,
    /* Financial */
    SI_PAYMENT, SI_DAYS, SI_INTEREST,
    /* Prob Sim */
    SI_MAXSCALE, SI_ANIM,
    /* Dyna Graph */
    SI_LOOP, SI_LOCUS, SI_SPEED,
    /* 3D Graph */
    SI_3DAXES, SI_BOX, SI_3DLABEL,
    /* Geometry (its own Angle, Grid and Axes: other defaults, no Gradian) */
    SI_GEO_ANGLE, SI_ANGLEUNIT, SI_LENUNIT, SI_GEO_GRID, SI_GRIDSPACE, SI_GEO_AXES,
    /* not a row: Display > Engineer Symbol */
    SI_ENG,
    /* THEME1: System > Display Settings > Theme (index into theme.c's palettes) */
    SI_THEME,
    /* BOOT1: System > Power Properties > Start in CG100+ (0 Off, 1 On): the
       loader starts CG100+ when the calculator is switched on (start flag file) */
    SI_BOOTSTART,
    /* CLK1: System > Battery Settings > Power Mode (0 Battery Saver, 1 Normal, 2 Fast:
       lib/clock.h's CG_CLOCK_* values). Normal, the default, never touches the clock */
    SI_POWERMODE,
    /* EZ3: Calculate's Settings &gt; Lowercase Letters (on): ALPHA letters drawn as a, b, c (math2d.c
       m2_lower). Last, so a CG100P.CFG from before it reads as before (and gets the default) */
    SI_LOWER,
    /* BOOT3: System > CG100+ > Power-off Effect (was Power-off Animation) (0 Off, 1 On, the
       default): CG100+'s power-off picture (boot.c). Off: the off at once, over
       black. V1PWR: 1 reads "CG100+", and 2 "Casio": the OS's own off message
       (PowerOff(1), as with the extras off); the list shows CG100+, Casio, Off.
       With the Casio Unlocked OS image's hook (oshook.c) the choice holds when
       the calculator is switched off outside CG100+ too. BOOT2's Boot Screen in the same place (its Off turned the
       power-off picture off too: it reads as Power-off Animation Off). Appended
       after SI_LOWER: older CG100P.CFG files load */
    SI_OFFANIM,
    /* APPS1: System > CSV Format (Separator 0 Comma 1 Semi-Colon, Decimal Separator 0 Period
       1 Comma, Import Sub Name 0 Off 1 On) and System > Capture Format (0 Memory 1 Bitmap).
       System settings, as Theme: appended, so older CG100P.CFG files load */
    SI_CSVSEP, SI_CSVDEC, SI_CSVSUB, SI_CAPTURE,
    /* SET2: System > CG100+ > Level (0 Student, the default; 1 Advanced): which tube CG100+ is
       in (advanced.h, cg_advanced). Appended: older CG100P.CFG files load as Student */
    SI_LEVEL,
    /* GIAC2: System > CG100+ > giac Digits (0 12, the default; 1 20, 2 30, 3 50, 4 100): the digits of giac(...)'s
       decimals in the Advanced tube of a giac build (advanced.h, adv_digits). Appended: older CG100P.CFG files load */
    SI_GIACDIGITS,
    /* V1HOOKS: System > CG100+ > Battery Warning (1 On, the default; 0 Off): CG100+'s own
       "Low Batteries!" when the batteries first read low (batt.c). The OS's refusals and the
       dead-battery off stay. Appended: older CG100P.CFG files load as On */
    SI_BATTWARN,
    /* V1ONB: the welcome tour's version this CG100+ has shown (onboard.h, ONB_VERSION); 0, the factory
       value, shows it at start. Not a row. Appended: a CG100P.CFG from before it reads 0, so an update
       from an older CG100+ shows the tour too */
    SI_WELCOME,
    /* V101INDEX: System > CG100+ > Answer Form (0 Standard, the default; 1 Index): symbolic answers with letters
       under a fraction bar written with negative and fractional indices instead (cas_show.c). + on only.
       Appended: older CG100P.CFG files load as Standard */
    SI_ANSFORM,
    /* V102 (Sayer, 19 Dec: not plastered on HOME, a toggle in onboarding): System > CG100+ > Question on HOME,
       Off by default. On: HOME's Solve a Question cell after Calculate (badge 0). Appended: older files load as Off */
    SI_HOMEQ,
    /* V110FILES: System > CG100+ > Colour-blind Safe (0 Off, the default; 1 On): the graph colours
       Red, Green, Magenta, Cyan and Yellow told apart with protanopia, deuteranopia and tritanopia too, in every
       theme (theme.c cb_cols, tools/cbpalette.py; theme_graph_colours). + on only. Appended: older files load */
    SI_GRAPHCOL,
    /* V110FILES: System > CG100+ > Large Text (0 Off, the default; 1 On): menus and lists in the maths font's
       letters (the larger ones Calculate types in, set close: OSF_LARGE), where every row of the list fits (popup.c). + on only. Appended */
    SI_LARGETEXT,
    /* V110MYTHEME: System > Display Settings > Opening Animations, until V200HOMETILE Menu Animations (0 Off, the default; 1 On): menuanim.c. + on only,
       never in Battery Saver. Appended */
    SI_MENUANIM,
    /* V110EDEXCEL: Calculate's SETTINGS > Exam Board (board.h: 0 AQA, the default; 1 Edexcel), asked in the welcome
       tour: Database > Formulae, Solve a Question's answers. + on only. Appended: older files load as AQA */
    SI_BOARD,
    /* V200LANG: System > Language: 0 English (an older file: nothing changes for its owner), 1 as the OS, 2 + n:
       language n, on an OS whose own cannot be read (lang.c). Not a row. Appended */
    SI_LANG,
    /* V200BOOT: System > Power Properties > Auto Power Off, Backlight with the extras (powertime.c): the choice + 1,
       0 Casio's own (an older file: what the calculator has now); and Casio's two values as CG100+ left them.
       Not rows. Appended */
    SI_OFFTIME, SI_DIMTIME, SI_CASIOTIMES,
    /* V200COUNTRY: System > Country: 0 United Kingdom (an older file: nothing moves for its owner), 1 as the OS,
       2 + n: country n, on an OS whose own cannot be read (country.c). Not a row. Appended */
    SI_REGION,
    /* V200COUNTRY: 1: Language or Country was changed here and the OS has not saved it yet: the next off is its own,
       with its message (os_save_due). Not a row. Appended.
       V200KINFIX, V200CABLE: + 2, + 4: Link's "When plugged in" is Nothing, Remote (usblink.c: CG100P.CFG has no value left for it) */
    SI_OSSAVE,
    /* V200ANIM: SI_MENUANIM is a choice now: 0 Off, 1 Slide (what On was; a new CG100+, or a file from before the
       setting: this), 2 Fade, 3 Zoom, 4 Push, 5 CRT (menuanim.h). Animation Speed: 0 Fast, 1 Normal, 2 Relaxed. Appended */
    SI_ANIMSPEED,
    /* V200ANIM: System > Display Settings > Power-off. SI_OFFANIM is its Style (offfx.h OS_*: 0 Off, 1 CG100+, 2 Casio as
       before, 3 Your Screen, 4 Theme, 5 Minimal, 6 Name, 7 Your Own), SI_OFFFX its Effect (FX_*: 0 CRT, as before).
       Start-up Animation: 0 Your Screen (it was called None), the default, 1 CG100+, 2 Fade, 3 CRT, 4 Your Own. Appended */
    SI_OFFFX, SI_STARTANIM,
    /* V200STOP: Calculate's SETTINGS > EXE on Old Line: EXE on a lit calculation of the history: 0 Copy, the default:
       into the input line, as OK does; 1 Work Out Again: Casio's way. + on only. Appended: older files load as Copy */
    SI_OLDEXE,
    /* V200CARET: System > Display Settings > Cursor (caret.h): Smooth Cursor: 0 Off, 1 Slow, 2 Medium (the default), 3 Fast; Blink: 0 Casio,
       1 Fade (the default), 2 Pulse, 3 Solid; Shape: 0 Casio, 1 Thin, 2 Block, 3 Outline, 4 Underline. + on only. Past the 80th value:
       in the file's second part (settings.c, cfg2_t). Appended */
    SI_CARET, SI_CARETBLINK, SI_CARETSHAPE,
    /* V200SMOOTH: Graph Lines (0 Smooth, the default; 1 Casio, OS 02.20's own pixels): every graph's and drawing's lines
       (lines.h). System > Display Settings, and last in each graph app's Settings. + on only. Appended */
    SI_LINES,
    /* V200DIM: Behind Menus (theme.h BM_*): 0 Automatic, the default: Darken in a theme, Casio's dots in Light; 1 Casio;
       2 Darken; 3 Darken More. System > Display Settings. + on only. Appended */
    SI_BEHIND,
    /* V200SUBJ: the subjects a person takes, SI_SUBJ + SJ_* (subject.h): 0 this file has none (carried over from SI_BOARD, which stays
       for an older CG100+), 1 not taken, 2 + its board. Not rows: My Subjects. NSJ_MAX of them, some for subjects to come. Appended */
#define NSJ_MAX 12
    SI_SUBJ, SI_SUBJ_LAST = SI_SUBJ + NSJ_MAX - 1,
    /* V200CATBACK: System > CG100+ > Key Repeat (1 On, the default; 0 Off): a key held in a line goes on typing (keywait.c os_typed).
       + on only. Appended: older files load as On */
    SI_KEYREP,
    /* V200HOMETILE: System > Display Settings > Selector Animation (1 On, the default; 0 Off): the lit row, tile, tab, button or cell glides,
       lists scroll (menuanim.c). SI_MENUANIM is for screens, menus and popups alone. Appended: a file without it as its Menu Animations were:
       Off is Off, any style On */
    SI_SELANIM,
    /* V200ONEASK: 1: "What do you study?" is answered, in the installer (CGSUBJ.TXT) or here: the welcome tour doesn't ask it again. Not a row. Appended:
       older files load as 0, not answered */
    SI_SUBJASKED,
    /* V200MENUNUM: System > CG100+ > Menu Numbers (0 Off, the default; 1 On): the numbers beside the rows of the full-screen menus (os.h,
       menu_nums); Casio's Show Option Numbers is for its pop-up lists alone. + on only. Appended: older files load as Off */
    SI_MENUNUM,
    /* V200FONT: SI_SMOOTHTEXT: no longer used (CASIOFONT: those pages are always in CASIO's letters); its place stays. SI_TEXTSIZE: Display Settings >
       Text Size, also [+] and [-] on the pages that are read (RT_* in readtext.h; Normal). + on only. Appended: a file without them starts as a new one */
    SI_SMOOTHTEXT, SI_TEXTSIZE,
    /* V200ONB: System > CG100+ > CG100+ Help (0 Off, the default, for everybody; 1 On): the pages about CG100+ (help.c), in Calculate's and HOME's
       TOOLS, SHIFT TOOLS and the search. + on only. Appended: older files load as Off */
    SI_HELP,
    /* V210CAS: CAS on HOME (casapp.h), with the documents it is made of (doc.h, DOCS_ON): Off is the default, and then nothing of either is
       to be seen (Sayer, 26 Dec: in 2.0.0, "mark it as experimental"). System > CG100+. + on only. Appended */
    SI_CASHOME,
    /* V210NOTES: System > CG100+ > Notes on HOME (1 On, the default; 0 Off): the last icon on HOME (home.c). It and its row are only there with
       notes on the calculator. + on only. Appended: a file without it starts as a new one */
    SI_NOTESHOME,
    /* BACKPIC: Display Settings > Background (bit 0: 0 Off, the default; 1 the picture in CG100P.BGP, backpic.c), and Picture Level
       (the rest: 0 Medium, 1 Soft, 2 Strong, theme.h BACK_*). + on only, and not in Light. Appended: older files load as Off, Medium */
    SI_BACKPIC,
    /* Display Settings > Top Bar (calc.c): TOPBAR_*. + on only. Appended: older files load as Auto-Hide */
    SI_TOPBAR,
    SI_COUNT
};

/* SI_OSSAVE's fourth bit (no value left in CG100P.CFG): Memory's Tools > Hide Hidden Files is off (explorer.c) */
#define OSSAVE_DOTFILES 8

/* SI_TOPBAR: see-through and away while Calculate's history is looked through; see-through; Casio's */
#define TOPBAR_AUTO  0
#define TOPBAR_CLEAR 1
#define TOPBAR_SOLID 2

/* SI_DISPLAY values */
#define SD_FIX   0
#define SD_SCI   10
#define SD_NORM1 20
#define SD_NORM2 21

extern bool settings_fresh;     /* V200LANG: no CG100P.CFG: a new CG100+ */
/* Every value, indexed by SI_*. Grid Space is set_gridspace (hundredths). */
extern uint8_t set_v[SI_COUNT];
extern int32_t set_gridspace;
/* BOOT1: the start flag file (CUSTART.BIN) made to agree with Start in CG100+:
   written when it is On, deleted when Off. Nothing is written if it already agrees. */
bool settings_start_on(void);
void settings_start_sync(void);
/* CLK1: the CPU clock follows Power Mode (Normal whenever CG100+'s extras are off) */
void settings_power_apply(void);
/* APPS1: System > Reset > Settings: every app's Settings item and System's CSV Format back
   to the factory values (Display, Power, Battery, Capture Format and CG100+'s own stay), saved */
void settings_reset_setup(void);
bool settings_text(int item, char const **label, char *out, int size);      /* a row's label and value (memview.c) */
static inline int set_get(int item) { return set_v[item]; }

/* Getters for the apps (graph apps: Grid 0 On 1 Off 2 Line; Axes 0 On 1 Off 2 Scale) */
#define set_grid()      set_v[SI_GRID]
#define set_axes()      set_v[SI_AXES]
#define set_label()     set_v[SI_LABEL]
#define set_coord()     set_v[SI_COORD]
#define set_deriv()     set_v[SI_DERIV]
#define set_showeq()    set_v[SI_SHOWEQ]
#define set_plotcol()   set_v[SI_PLOTCOL]     /* index into popup_colours */
#define set_sketch()    set_v[SI_SKETCH]      /* 0 Normal 1 Thick 2 Broken 3 Dot 4 Thin */
#define set_drawtype()  set_v[SI_DRAWTYPE]    /* 0 Connect 1 Plot */
#define set_optnum()    set_v[SI_OPTNUM]

/* Getters for the number formats (numfmt.c, Calculate) */
#define set_fracmixed() set_v[SI_FRAC]        /* Fraction Result: a b/c */
#define set_pirt()      set_v[SI_PIRT]
#define set_x10()       set_v[SI_X10]
bool set_x10_sci(void);         /* it is on (2) Sci Notation, for math2d.c */
#define set_simplify()  set_v[SI_SIMPLIFY]    /* 1 Manual */

/* The names Calculate uses (lvalues) */
#define set_reasons     set_v[SI_REASONS]
#define set_exactlog    set_v[SI_EXACTLOG]
#define set_bigint      set_v[SI_BIGINT]
#define set_format_menu set_v[SI_FMTKEY]
#define set_display     set_v[SI_DISPLAY]

/* The Settings popup with the items an app shows (Casio's order), over the
   screen draw_behind draws. Uses popup_whole_frame as the caller set it.
   Saves CG100P.CFG when it closes if anything changed. */
void settings_run(uint8_t const *items, int n, void (*draw_behind)(void));
/* Calculate's list (its SETTINGS key) */
void settings_menu(void (*draw_behind)(void));
void settings_menu_cas(void (*draw_behind)(void));
/* Each app's list, Casio's order (n in *n) */
enum { SA_CALC, SA_EQUATION, SA_DIST, SA_STAT, SA_GT, SA_NUMINEQ, SA_RECUR, SA_CONIC,
       SA_3D, SA_DYNA, SA_SHEET, SA_FIN, SA_GEOM, SA_PROBSIM, SA_MATRIX, SA_APPS };       /* SA_MATRIX: Calculate's Vector and Matrix tabs (V110KEYS) */
uint8_t const *settings_items(int app, int *n);
void settings_app(int app, void (*draw_behind)(void));     /* ... shown: its SETTINGS key */

/* The mode words (Fix3, a+bi ...) over Calculate's status bar pictures;
   os_status calls it */
void settings_status_art(bopti_image_t const *img);

void os_save_due(void);             /* V200COUNTRY: settings.c */
void calc_save_settings(void);     /* V101FIX: marks the change; settings_flush() writes it */
void settings_files_later(void);   /* V101FIX: and CUSTART.BIN / CUHOOKS.BIN (Start in CG100+, Power-off Effect) */
void settings_files_check(void);
void settings_flush(void);         /* V101FIX: what changed, written now (CG100+ is left) */
bool settings_flush_step(void);    /* V200SNAP: ... one piece of it (the pause save, the off): true while there is more */
bool settings_unsaved(void);
void calc_load_settings(void);
void settings_angle_toggle(void);     /* GT5: SHIFT SETTINGS */
/* SET2: the values pushed to the parts that keep their own copy (ev_angle, ev_complex, m2_lower),
   after a value is set outside settings_run (System > CG100+) */
void settings_apply(void);
/* SET2: settings_run with row sel lit (a setting picked in search) */
void settings_run_at(uint8_t const *items, int n, int sel, void (*draw_behind)(void));

/* SET2: every setting by its name, for the search (catalog.c): Casio's in each app's Settings list
   and in System, and CG100+'s own (System > CG100+). The label ("Grid"), where it is
   ("Graph&Table Settings"), words a student may type for it; open goes straight to it (the
   app's Settings list with the row lit, or the System page with its row lit) and returns true
   when it was left with HOME */
enum { SP_BACKLIGHT, SP_POWER, SP_BATTERY, SP_CSV, SP_CAPTURE, SP_LANGUAGE, SP_COUNTRY, SP_USER, SP_RESET, SP_CG, SP_DISPLAY,
       SP_TEST, SP_VERSION, SP_THEME, SP_CURSOR, SP_OFF, SP_CALC };    /* SP_CALC: no page of System's: Calculate's Settings, on a row of CG100+'s */
#define CG_FULL 254          /* Display Settings' Full Screen row (not in set_v: os_full_screen) */
#define CG_TOUR 253          /* V200UX: CG100+'s Welcome Tour and CG100+ Help rows */
#define CG_HELP 252
extern bool set_full_waits;  /* V200CASIOLINK: Full Screen is chosen, but waits for Screen Receiver to end (usblink.c) */
static inline bool full_wanted(void) { return os_full_screen || set_full_waits; }
int settings_search_count(void);
char const *settings_search_label(int i);
char const *settings_search_where(int i);
char const *settings_search_keys(int i);
bool settings_search_named(int i, bool (*is)(char const *name));  /* is() of a name row i has: a System page or a row on one */
bool settings_search_page(int i);          /* a row found by its own name only: under everything, till that is typed */
bool settings_search_geo(int i);
int settings_search_pride0(void);           /* V200PRIDE: the row of the Theme picker's section LGBTQ+; its themes' after it, the last ones */
int settings_search_geo0(void);             /* the first Geometry row */            /* V110GEOM: a Geometry row (found by its words, GEOMETRY typed) */
bool settings_search_open(int i, void (*draw_behind)(void));
extern uint8_t settings_default_angle;     /* GT5: the angle with no saved settings: 0 Degree */
extern uint8_t settings_default_topbar;    /* the Top Bar with no saved one: TOPBAR_* */
extern uint8_t settings_default_full;      /* V110FIXES: Full Screen with no CG100P.CFG: 1 On (the simulator: only SIM_FULLDEF=1) */
extern uint8_t settings_default_start;     /* V200ONB: Start in CG100+ with no settings file yet: 1 On (the simulator: only SIM_STARTDEF=1) */
extern uint8_t settings_default_anim;      /* V200ANIM: Opening and Selector Animations with no saved value: 1 Slide, On (the simulator: only SIM_ANIMDEF=1) */
extern uint8_t settings_default_lower;     /* EZ3: Lowercase Letters with no saved value: 1 On (the suites' SIM_LOWER=0: Off) */
