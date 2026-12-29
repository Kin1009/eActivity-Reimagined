/* CG100+: the Settings popup every app shares, and the saved settings
   (CG100P.CFG). Items, options, defaults and order are Casio's (manual
   "Settings Menu Details"; each app's list read off the OS 02.20 frames).

   One table holds every item; an app passes the items it shows. Values are
   one array (set_v), shared by the apps as on the real OS. */
#include "os.h"
#include "eval.h"
#include "settings.h"
#include "parts.h"
#include "board.h"
#include "subject.h"
#include "notes.h"
#include "numfmt.h"
#include "osfont.h"
#include "badges.h"
#include "theme.h"
#include "advanced.h"
#include "oshook.h"
#include "save.h"
#include "cas.h"
#include "elog.h"
#include "lock.h"
#include <stddef.h>
#include <string.h>
#include "backpic.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef M2_HOST
#include <stdio.h>
#include <stdlib.h>
#include <stdio.h>
#endif

/* The factory settings: every value not named here is 0 */
#define FACTORY { [SI_ANGLE] = 0, [SI_DISPLAY] = SD_NORM1, [SI_PIRT] = 1, [SI_X10] = 2, [SI_OPTNUM] = 1, \
    [SI_VWIN] = 1, [SI_INEQ] = 1, [SI_COORD] = 1, [SI_GRID] = 2, [SI_AXES] = 2, [SI_LABEL] = 1, \
    [SI_SHOWEQ] = 1, [SI_PLOTCOL] = 4, [SI_SUBNAME] = 1, [SI_AUTOCALC] = 1, [SI_PAYMENT] = 1, \
    [SI_ANIM] = 1, [SI_SPEED] = 1, [SI_3DAXES] = 1, [SI_BOX] = 1, [SI_3DLABEL] = 1, \
    [SI_ANGLEUNIT] = 1, [SI_LENUNIT] = 8, [SI_GEO_GRID] = 1, [SI_GEO_AXES] = 1, [SI_POWERMODE] = 1, [SI_LOWER] = 1, \
    [SI_OFFANIM] = 1, [SI_BATTWARN] = 1, [SI_HOMEQ] = 1, [SI_MENUANIM] = 1, [SI_ANIMSPEED] = 1, \
    [SI_CARET] = 2, [SI_CARETBLINK] = 1, [SI_KEYREP] = 1, [SI_SELANIM] = 1, [SI_SMOOTHTEXT] = 1, [SI_TEXTSIZE] = 1, [SI_NOTESHOME] = 1, \
    [SI_SUBJ ... SI_SUBJ_LAST] = SUBJ_NO, [SI_SUBJ + SJ_MATHS] = SUBJ_ON(BD_AQA) }
uint8_t set_v[SI_COUNT] = FACTORY;
static uint8_t const factory[SI_COUNT] = FACTORY;
int32_t set_gridspace = 100;

//--- The items -----------------------------------------------------------------------

enum { T_TOG, T_LIST, T_DISP, T_FRAC, T_X10, T_FMT, T_COL, T_SKETCH, T_VALUE, T_THEME, T_SUBJ };
/* opts: the options, '\n' between them; "Long=Short" when the main list
   shows a shorter name */
typedef struct { char const *label; char const *opts; uint8_t type; } sdef_t;

#define X10_LABEL "\xa9" "10\xe6\xe9 Key"
static sdef_t const defs[SI_COUNT] = {
    [SI_ANGLE]      = { "Angle", "Degree\nRadian\nGradian", T_LIST },
    [SI_COMPLEX]    = { "Complex Mode", "Real\na+b\x7f\x50\nr\x7f\x54\xe6\x47", T_LIST },
    [SI_DISPLAY]    = { "Display", NULL, T_DISP },
    [SI_FRAC]       = { "Fraction Result", NULL, T_FRAC },
    [SI_SIMPLIFY]   = { "Simplify", "Auto\nManual", T_LIST },
    [SI_PIRT]       = { "\x86 \xe6\x4f Result", NULL, T_TOG },
    [SI_X10]        = { X10_LABEL, NULL, T_X10 },
    [SI_OPTNUM]     = { "Show Option Numbers", NULL, T_TOG },
    [SI_FMTKEY]     = { "FORMAT Key", NULL, T_FMT },
    [SI_BIGINT]     = { "Unlimited Integers", NULL, T_TOG },
    [SI_REASONS]    = { "Error Reasons", NULL, T_TOG },
    [SI_EXACTLOG]   = { "Exact ln and e", NULL, T_TOG },
    [SI_TABLEGRAPH] = { "Table with Graph", NULL, T_TOG },
    [SI_VWIN]       = { "Show V-Win Settings", NULL, T_TOG },
    [SI_INEQ]       = { "Ineq Region Type", "Intersection=Intsect\nUnion", T_LIST },
    [SI_DERIV]      = { "Derivative", NULL, T_TOG },
    [SI_COORD]      = { "Coord", NULL, T_TOG },
    [SI_GRID]       = { "Grid", "On\nOff\nLine", T_LIST },
    [SI_AXES]       = { "Axes", "On\nOff\nScale", T_LIST },
    [SI_LABEL]      = { "Label", NULL, T_TOG },
    [SI_SHOWEQ]     = { "Show Equation", NULL, T_TOG },
    [SI_SIMUL]      = { "Graph Simultaneously", NULL, T_TOG },
    [SI_PLOTCOL]    = { "Plot/Line Color", NULL, T_COL },
    [SI_SKETCH]     = { "Sketch Line", NULL, T_SKETCH },
    [SI_DRAWTYPE]   = { "Draw Type", "Connect\nPlot", T_LIST },
    [SI_BACKGROUND] = { "Background", "None\nOpen", T_LIST },
    [SI_VIEWWIN]    = { "View Window", "Auto\nManual", T_LIST },
    [SI_Q1Q3]       = { "Q1Q3 Type", "Standard\nOnData", T_LIST },
    [SI_SUBNAME]    = { "Sub Name", NULL, T_TOG },
    [SI_LISTFILE]   = { "List File", "File1\nFile2\nFile3\nFile4\nFile5\nFile6", T_LIST },
    [SI_SIGMA]      = { "\xe5\x51" "Display", NULL, T_TOG },
    [SI_AUTOCALC]   = { "Auto Recalculation", NULL, T_TOG },
    [SI_EDITBOX]    = { "Edit Box Shows", "Formula\nValue", T_LIST },
    [SI_CURSOR]     = { "Cursor Moves", "Down\nRight", T_LIST },
    [SI_PAYMENT]    = { "Payment Point", "Beginning=Begin\nEnd", T_LIST },
    [SI_DAYS]       = { "Number of Days/Year", "365\n360", T_LIST },
    [SI_INTEREST]   = { "Interest Paid", "Annually=Annual\nSemi-annually=Semi", T_LIST },
    [SI_MAXSCALE]   = { "Maximum Scale", NULL, T_TOG },
    [SI_ANIM]       = { "Animation", NULL, T_TOG },
    [SI_LOOP]       = { "Looping", NULL, T_TOG },
    [SI_LOCUS]      = { "Locus", NULL, T_TOG },
    [SI_SPEED]      = { "Processing Speed", "High\n" LANG_ID(474, "Normal") "=Norm", T_LIST },
    [SI_3DAXES]     = { "3D Axes", NULL, T_TOG },
    [SI_BOX]        = { "Box", NULL, T_TOG },
    [SI_3DLABEL]    = { "3D Label", NULL, T_TOG },
    [SI_GEO_ANGLE]  = { "Angle", "Degree\nRadian", T_LIST },
    [SI_ANGLEUNIT]  = { "Angle Unit", NULL, T_TOG },
    [SI_LENUNIT]    = { "Length Unit", "mm\ncm\nm\nkm\nin\nft\nyd\nmile\nOff", T_LIST },
    [SI_GEO_GRID]   = { "Grid", "On\nOff\nLine", T_LIST },
    [SI_GRIDSPACE]  = { "Grid Space", NULL, T_VALUE },
    [SI_GEO_AXES]   = { "Axes", "On\nOff\nScale", T_LIST },
    [SI_ENG]        = { "Engineer Symbol", NULL, T_TOG },
    [SI_THEME]      = { "Theme", NULL, T_THEME },
    [SI_BOOTSTART]  = { "Start in CG100+", NULL, T_TOG },
    [SI_POWERMODE]  = { "Power Mode", "Battery Saver\nNormal\nFast", T_LIST },
    [SI_LOWER]      = { "Lowercase Letters", NULL, T_TOG },
    [SI_OFFANIM]    = { "Power-off Style", "Off\nCG100+\nCasio\nYour Screen\nTheme\nMinimal\nName\nYour Own", T_LIST },   /* V1IMP: was "Power-off Animation", which ran into its toggle; V1PWR: a choice of three */
    [SI_CSVSEP]     = { "Separator", "Comma\nSemi-Colon", T_LIST },
    [SI_CSVDEC]     = { "Decimal Separator", "Period\nComma", T_LIST },
    [SI_CSVSUB]     = { "Import Sub Name", NULL, T_TOG },
    [SI_CAPTURE]    = { "Capture Format", "Memory\nBitmap", T_LIST },
    [SI_LEVEL]      = { "Level", "Student\nAdvanced", T_LIST },
    [SI_GIACDIGITS] = { "giac Digits", "12\n20\n30\n50\n100", T_LIST },
    [SI_BATTWARN]   = { "Battery Warning", NULL, T_TOG },        /* V1HOOKS */
    [SI_WELCOME]    = { "Welcome", NULL, T_VALUE },              /* V1ONB: not a row (onboard.c) */
    [SI_ANSFORM]    = { "Answer Form", "Standard\nIndex", T_LIST },  /* V101INDEX */
    [SI_HOMEQ]      = { "Question on HOME", NULL, T_TOG },         /* V102 */
    [SI_GRAPHCOL]   = { "Colour-blind Safe", NULL, T_TOG },   /* V110FILES */
    [SI_LARGETEXT]  = { "Large Text", NULL, T_TOG },               /* V110FILES */
    [SI_MENUANIM]   = { "Opening Animations", "Off\nSlide\nFade\nZoom\nPush\nCRT", T_LIST },     /* V110MYTHEME, V200ANIM, V200HOMETILE */
    [SI_SELANIM]    = { "Selector Animation", NULL, T_TOG },
    [SI_TEXTSIZE]   = { "Text Size", "Small\n" LANG_ID(474, "Normal") "\nLarge", T_LIST },
    [SI_MENUNUM]    = { "Menu Numbers", NULL, T_TOG },     /* V200MENUNUM */
    [SI_HELP]       = { "CG100+ Help", NULL, T_TOG },      /* V200ONB */
    [SI_ANIMSPEED]  = { "Animation Speed", "Fast\nNormal\nRelaxed", T_LIST },
    [SI_OFFFX]      = { "Power-off Effect", "CRT\nFade\nShutter\nDissolve\nGlitch\nRings", T_LIST },
    [SI_STARTANIM]  = { "Start-up", "Your Screen\nCG100+\nFade\nCRT\nYour Own", T_LIST },
    [SI_CARET]      = { "Smooth Cursor", "Off\nSlow\nMedium\nFast", T_LIST },          /* V200CARET */
    [SI_CARETBLINK] = { "Blink", "Casio\nFade\nPulse\nSolid", T_LIST },
    [SI_CARETSHAPE] = { "Shape", "Casio\nThin\nBlock\nOutline\nUnderline", T_LIST },
    [SI_BOARD]      = { "Exam Board", NULL, T_SUBJ },              /* V200SUBJ: the maths' one; My Subjects (subject.c) */
    [SI_SUBJ ... SI_SUBJ_LAST] = { "Subject", NULL, T_VALUE },
    [SI_SUBJASKED]  = { "Subjects answered", NULL, T_VALUE },     /* V200ONEASK: not a row (onboard.c) */
    [SI_LANG]       = { "Language", NULL, T_VALUE },             /* V200LANG: not a row (lang.c) */
    [SI_REGION]    = { "Country", NULL, T_VALUE },              /* V200COUNTRY: not a row (country.c) */
    [SI_OSSAVE]     = { "Saved by the OS", NULL, T_VALUE },
    [SI_OFFTIME]    = { "Auto Power Off", NULL, T_VALUE },         /* V200BOOT: not rows (powertime.c) */
    [SI_DIMTIME]    = { "Backlight", NULL, T_VALUE },
    [SI_CASIOTIMES] = { "Casio's times", NULL, T_VALUE },
    [SI_OLDEXE]     = { "Old Calculations", "Copy\nWork Out Again=Redo", T_LIST },     /* V200STOP */
    [SI_LINES]      = { "Graph Lines", "Smooth\nCasio", T_LIST },     /* V200SMOOTH */
    [SI_CASHOME]    = { "CAS (Experimental)", NULL, T_TOG },         /* V210CAS */
    [SI_NOTESHOME]  = { "Notes on HOME", NULL, T_TOG },              /* V210NOTES */
    [SI_BACKPIC]    = { "Background", NULL, T_TOG },         /* BACKPIC: a row of its own (sysapp.c) */
    [SI_BEHIND]     = { "Behind Menus", "Automatic\nCasio\nDarken\nDarken More", T_LIST },     /* V200DIM */
    [SI_KEYREP]     = { "Key Repeat", NULL, T_TOG },     /* V200CATBACK */
    [SI_TOPBAR]     = { "Top Bar", "Auto-Hide\nSee-Through\nCasio", T_LIST },
};

/* Each app's list, Casio's order (OS 02.20 frames) */
#define G_TAIL SI_COMPLEX, SI_DISPLAY, SI_FRAC, SI_BACKGROUND, SI_X10, SI_OPTNUM, SI_FMTKEY
/* V110FIXES: Calculate's list is Casio's nine rows, then (with the extras: calc_n) CG100+'s own about how
   answers are written and what is typed; giac Digits last, only in the Advanced tube of a giac build */
static uint8_t const l_calc[] = { SI_ANGLE, SI_COMPLEX, SI_DISPLAY, SI_FRAC, SI_SIMPLIFY, SI_PIRT,
    SI_X10, SI_OPTNUM, SI_FMTKEY,
    SI_BOARD, SI_ANSFORM, SI_BIGINT, SI_EXACTLOG, SI_REASONS, SI_LOWER, SI_OLDEXE, SI_GIACDIGITS };
#define CALC_CASIO 9
static int calc_n(void) { return os_extras ? (int)sizeof l_calc - !adv_digits_shown() : CALC_CASIO; }
static uint8_t const l_eq[] = { SI_ANGLE, SI_COMPLEX, SI_DISPLAY, SI_FRAC, SI_PIRT, SI_X10, SI_OPTNUM, SI_FMTKEY };
static uint8_t const l_dist[] = { SI_ANGLE, SI_GRID, SI_AXES, SI_LABEL, SI_DISPLAY, SI_FRAC, SI_BACKGROUND,
    SI_X10, SI_OPTNUM, SI_FMTKEY, SI_LINES };
static uint8_t const l_stat[] = { SI_ANGLE, SI_VIEWWIN, SI_Q1Q3, SI_SUBNAME, SI_LISTFILE, SI_COORD, SI_GRID,
    SI_AXES, SI_LABEL, SI_SHOWEQ, SI_PLOTCOL, SI_SKETCH, G_TAIL, SI_LINES };
static uint8_t const l_gt[] = { SI_ANGLE, SI_TABLEGRAPH, SI_VWIN, SI_INEQ, SI_DERIV, SI_COORD, SI_GRID, SI_AXES,
    SI_LABEL, SI_SHOWEQ, SI_SIMUL, SI_PLOTCOL, SI_SKETCH, SI_DRAWTYPE, G_TAIL, SI_LINES };
static uint8_t const l_numineq[] = { SI_ANGLE, SI_DISPLAY, SI_FRAC, SI_PIRT, SI_X10, SI_OPTNUM, SI_FMTKEY };
static uint8_t const l_recur[] = { SI_SIGMA, SI_ANGLE, SI_TABLEGRAPH, SI_VWIN, SI_COORD, SI_GRID, SI_AXES,
    SI_SHOWEQ, SI_SIMUL, SI_PLOTCOL, SI_SKETCH, SI_DRAWTYPE, G_TAIL, SI_LINES };
static uint8_t const l_conic[] = { SI_ANGLE, SI_VWIN, SI_DERIV, SI_COORD, SI_GRID, SI_AXES, SI_LABEL, SI_SHOWEQ,
    SI_PLOTCOL, SI_SKETCH, SI_DRAWTYPE, SI_COMPLEX, SI_DISPLAY, SI_BACKGROUND, SI_X10, SI_OPTNUM, SI_FMTKEY, SI_LINES };
static uint8_t const l_3d[] = { SI_ANGLE, SI_VWIN, SI_3DAXES, SI_BOX, SI_3DLABEL, SI_PLOTCOL, SI_COMPLEX,
    SI_DISPLAY, SI_FRAC, SI_X10, SI_OPTNUM, SI_FMTKEY, SI_LINES };
static uint8_t const l_dyna[] = { SI_LOOP, SI_LOCUS, SI_SPEED, SI_ANGLE, SI_VWIN, SI_GRID, SI_AXES, SI_LABEL,
    SI_SHOWEQ, SI_PLOTCOL, SI_DRAWTYPE, SI_COMPLEX, SI_BACKGROUND, SI_X10, SI_OPTNUM, SI_FMTKEY, SI_LINES };
static uint8_t const l_sheet[] = { SI_AUTOCALC, SI_EDITBOX, SI_CURSOR, SI_ANGLE, SI_VIEWWIN, SI_Q1Q3, SI_COORD,
    SI_GRID, SI_AXES, SI_LABEL, SI_SHOWEQ, SI_PLOTCOL, SI_SKETCH, G_TAIL, SI_LINES };
static uint8_t const l_fin[] = { SI_PAYMENT, SI_DAYS, SI_INTEREST, SI_LABEL, SI_DISPLAY, SI_BACKGROUND,
    SI_X10, SI_OPTNUM, SI_FMTKEY };
static uint8_t const l_geom[] = { SI_GEO_ANGLE, SI_ANGLEUNIT, SI_LENUNIT, SI_GEO_GRID, SI_GRIDSPACE,
    SI_GEO_AXES, SI_X10, SI_OPTNUM, SI_LINES };
static uint8_t const l_probsim[] = { SI_MAXSCALE, SI_ANIM, SI_OPTNUM, SI_FMTKEY };

static uint8_t const l_matrix[] = { SI_ANGLE, SI_COMPLEX, SI_DISPLAY, SI_FRAC, SI_X10, SI_OPTNUM, SI_FMTKEY };     /* V110KEYS (measured) */

static struct { uint8_t const *items; uint8_t n; } const lists[SA_APPS] = {
#define L(a) { a, sizeof a }
    { l_calc, CALC_CASIO }, L(l_eq), L(l_dist), L(l_stat), L(l_gt), L(l_numineq), L(l_recur), L(l_conic),
    L(l_3d), L(l_dyna), L(l_sheet), L(l_fin), L(l_geom), L(l_probsim), L(l_matrix),
#undef L
};

uint8_t const *settings_items(int app, int *n)
{
    *n = app == SA_CALC ? calc_n() : lists[app].n - (!os_extras && lists[app].items[lists[app].n - 1] == SI_LINES);     /* (V200SMOOTH: CG100+'s own row) */
    return lists[app].items;
}

/* Option k of an option string: its long name (popup) or short (value) */
static int option(char const *opts, int k, bool shrt, char *out, int size)
{
    int i = 0;
    char const *s = opts;
    while(i < k && *s) { if(*s++ == '\n') i++; }
    char const *e = s;
    while(*e && *e != '\n') e++;
    char const *eq = memchr(s, '=', e - s);
    if(eq) { if(shrt) s = eq + 1; else e = eq; }
    int len = (int)(e - s) < size - 1 ? (int)(e - s) : size - 1;
    memcpy(out, s, len);
    out[len] = 0;
    return len;
}

static int count_opts(int item)
{
    switch(defs[item].type) {
    case T_TOG:    return item == SI_BACKPIC ? 2 * BACK_STRENGTHS : 2;
    case T_DISP:   return SD_NORM2 + 1;
    case T_FRAC:   return 2;
    case T_X10:    return 3;
    case T_FMT:    return 2;
    case T_COL:    return POPUP_COLOURS;
    case T_SKETCH: return 5;
    case T_SUBJ:
    case T_VALUE:  return 256;
    case T_THEME:  return theme_count;
    }
    int n = 1;
    for(char const *s = defs[item].opts; *s; s++) n += *s == '\n';
    return n;
}

//--- Values and CG100P.CFG --------------------------------------------------------

/* ev_angle / ev_complex are the evaluator's: keep them and the array the same */
static void pull(void)
{
    set_v[SI_ANGLE] = ev_angle == ANGLE_DEG ? 0 : ev_angle == ANGLE_GRA ? 2 : 1;
    set_v[SI_COMPLEX] = ev_complex <= 2 ? ev_complex : 0;
}

static void push(void)
{
    static uint8_t const code[3] = { ANGLE_DEG, ANGLE_RAD, ANGLE_GRA };
    ev_angle = code[set_v[SI_ANGLE] % 3];
    ev_complex = set_v[SI_COMPLEX];
    m2_lower = set_v[SI_LOWER] == 1;    /* EZ3 */
}

/* Settings survive restarts. Version 1 (magic "CG13"): count says how many
   values the file has, so items added at the end of SI_* keep old files good.
   Version 0 ("CG12", 12 bytes) is still read. A damaged file is ignored. */
#define CFG_VALUES 80
#define CFG_MORE   28       /* V200STOP, V200CARET: the values past the 80th, in a block of their own after the rest */
#define CFG_SECOND (CFG_VALUES + CFG_MORE - 1)      /* the values in the first two parts */
#define CFG_THIRD  11       /* BACKPIC: and the ones after these, in a third part, the same way */
_Static_assert(SI_COUNT <= CFG_SECOND + CFG_THIRD, "CG100P.CFG is full");
typedef struct { uint32_t magic; uint8_t angle, bigint, format_menu, complex, full, reasons, backlight, exactlog; } cfg0_t;
typedef struct {
    uint32_t magic;
    uint8_t version, count, full, backlight;
    int32_t gridspace;
    uint8_t v[CFG_VALUES];
    uint32_t sum;
} cfg_t;
/* The first part is the whole file of an older CG100+, which reads that much and no more: its count is never over 80, so all
   of its settings stay when somebody goes back a version (a larger count was taken for a damaged file). n: how many values the
   second part has. A file with only the first part, or a damaged second one: these start as they come */
typedef struct { cfg_t c; uint8_t v[CFG_MORE - 1], n; uint32_t sum; } cfg2_t;
/* BACKPIC: the third part, past what an older CG100+ reads or writes. Only there once one of its values is not the one it comes
   with; then it stays, as save.c never makes a file shorter */
typedef struct { cfg2_t f; uint8_t v[CFG_THIRD], n; uint32_t sum; } cfg3_t;
static bool cfg_third;
#define CFG0_MAGIC 0x43473132u      /* "CG12" */
#define CFG_MAGIC  0x43473133u      /* "CG13" */
#define CFG_VERSION 1

static uint32_t checksum(cfg_t const *c)
{
    uint32_t s = 0x5a;
    uint8_t const *b = (uint8_t const *)c;
    for(unsigned i = 0; i < offsetof(cfg_t, sum); i++) s = s * 31 + b[i];
    return s;
}

static uint32_t checksum2(cfg2_t const *f)
{
    uint32_t s = 0x5a;
    for(int i = 0; i < CFG_MORE; i++) s = s * 31 + (i < CFG_MORE - 1 ? f->v[i] : f->n);
    return s;
}

static uint32_t checksum3(cfg3_t const *g)
{
    uint32_t s = 0x5a;
    for(int i = 0; i <= CFG_THIRD; i++) s = s * 31 + (i < CFG_THIRD ? g->v[i] : g->n);
    return s;
}

/* V101FIX (Sayer, 18 Dec: "there is some lag to clicking some setting toggles"): a change is
   marked here and written by settings_flush() later (keywait.c's pause save, the power-off,
   CG100+'s exit; the simulator at the end of its keys), so a toggle's row is drawn again at once.
   Each write of CG100P.CFG took about 0.2 s before the row came back (cgemu, OS 02.20), Start in
   CG100+ 1 s (its two files too: settings_files_later). */
static bool cfg_dirty, files_dirty, hook_due;
/* V200SNAP: a piece at a time, a second copy first (save.c) */
static savefile_t cfg_file = { .name = "CG100P.CFG", .copy = "CG100P.CF2", .exact = true };
void calc_save_settings(void)
{
    cfg_dirty = true;
}

/* V101FIX: and the loader's start flag and the OS hook's file (settings_start_sync, oshook_sync) */
void settings_files_later(void)
{
    cfg_dirty = files_dirty = true;
}

/* V200SNAP: only the files, only if they differ: at the start */
void settings_files_check(void) { files_dirty = true; }

/* V200COUNTRY: the OS writes its language and country (all of its Main Memory) to flash only while its off message
   shows (02.20 0x803080A4, called by PowerOff(1)'s 0x8030753E alone). CG100+'s offs are PowerOff(0): a language or
   country chosen here was lost with the RAM (a battery change). So the first off after a change is Casio's own */
void os_save_due(void)
{
    set_v[SI_OSSAVE] |= 1;
    settings_files_later();
}

bool settings_unsaved(void)
{
    return cfg_dirty || files_dirty || hook_due || subject_took || save_busy(&cfg_file) || oshook_busy();
}

bool set_full_waits;

static void cfg_write(void)
{
    pull();
    cfg3_t g;
    cfg2_t f;
    cfg_t c;
    memset(&g, 0, sizeof g);
    memset(&f, 0, sizeof f);
    memset(&c, 0, sizeof c);
    c.magic = CFG_MAGIC;
    c.version = CFG_VERSION;
    c.count = SI_COUNT < CFG_VALUES ? SI_COUNT : CFG_VALUES;
    c.full = full_wanted();
    c.backlight = (uint8_t)os_backlight;
    c.gridspace = set_gridspace;
    memcpy(c.v, set_v, c.count);
    for(int i = CFG_VALUES; i < SI_COUNT && i < CFG_SECOND; i++) f.v[f.n++] = set_v[i];
    for(int i = CFG_SECOND; i < SI_COUNT; i++) {
        g.v[g.n++] = set_v[i];
        if(set_v[i] != (i == SI_TOPBAR ? settings_default_topbar : factory[i])) cfg_third = true;
    }
    c.sum = checksum(&c);
    f.c = c;
    f.sum = checksum2(&f);
    g.f = f;
    g.sum = checksum3(&g);
    int size = cfg_third ? sizeof g : sizeof f;
    uint8_t *p = malloc(SAVE_CAP(sizeof g));
    if(!p) return;
    memcpy(p, &g, size);
    save_begin(&cfg_file, p, size);
}

/* One piece: one storage call at most. True while there is more */
bool settings_flush_step(void)
{
    if(save_busy(&cfg_file)) save_step(&cfg_file);
    else if(cfg_dirty) { cfg_dirty = false; cfg_write(); }
    else if(subject_took) subject_take_done();      /* V200SUBJ: the installer's answers are in the settings now */
    else if(files_dirty) { files_dirty = false; hook_due = true; settings_start_sync(); }
    else if(hook_due) { hook_due = false; oshook_begin(); }
    else return oshook_step();
    return true;
}

/* all of it now (CG100+ is left) */
void settings_flush(void)
{
    if(!settings_unsaved()) return;
    cg_remote_hold();           /* the OS calls need the USB link closed (lib/linkplan.h): once for all */
    while(settings_flush_step()) {}
    cg_remote_release();
}

/* BOOT1: "Start in CG100+" (System > Power Properties). The loader (cu-loader)
   cannot read CG100P.CFG's format, so the setting is also a small file of its
   own in the storage root: present = On. 32 bytes: "CUSTART1", then the
   add-in's file name (NUL-padded), which the loader starts at power-on. Any doubt there (no file, a bad magic, a
   name it cannot find) is a normal start: Casio's HOME. */
#define START_FILE "CUSTART.BIN"
/* LOCK: a password is only asked if CG100+ starts, so with one it is On, the extras off too */
bool settings_start_on(void) { return lock_exists() || (set_v[SI_BOOTSTART] == 1 && os_extras); }
void settings_start_sync(void)
{
    static char const flag[32] = "CUSTART1" "CGOS.g3a";
    bool on = settings_start_on();
    char got[33];
    int n = file_read(START_FILE, got, sizeof got);
    if(on == (n == 32 && !memcmp(got, flag, 32))) return;
    cg_remote_hold();
    if(on) file_write(START_FILE, flag, sizeof flag);
    else file_delete(START_FILE);
    cg_remote_release();
}

/* CLK1: Power Mode (System > Battery Settings) sets lib's clock (clock.h). With
   CG100+'s extras off it is the plain OS: Normal, the clock never touched. */
void settings_power_apply(void)
{
    cg_clock_mode(os_extras ? set_v[SI_POWERMODE] : CG_CLOCK_NORMAL);
}

/* GT5 (CG100+): SHIFT SETTINGS in Calculate and Graph&Table swaps Degree and
   Radian (Gradian goes to Degree) and keeps it, as the Settings menu does */
void settings_angle_toggle(void)
{
    ev_angle = ev_angle == ANGLE_DEG ? ANGLE_RAD : ANGLE_DEG;
    calc_save_settings();
}

extern uint8_t settings_default_angle, settings_default_lower;
bool set_x10_sci(void) { return set_x10() == 1; }
void settings_reset_setup(void)
{
    for(int a = 0; a < SA_APPS; a++)
        for(int i = 0; i < lists[a].n; i++) {
            int it = lists[a].items[i];
            set_v[it] = factory[it];
        }
    set_v[SI_ANGLE] = settings_default_angle;
    set_v[SI_LOWER] = settings_default_lower;
    /* SET2: these were Calculate's rows, so Reset > Settings resets them as before */
    set_v[SI_BIGINT] = factory[SI_BIGINT];
    set_v[SI_REASONS] = factory[SI_REASONS];
    set_v[SI_EXACTLOG] = factory[SI_EXACTLOG];
    set_v[SI_ANSFORM] = factory[SI_ANSFORM];      /* V101INDEX: answers' form, as Fraction Result is reset */
    set_v[SI_FMTKEY] = factory[SI_FMTKEY];
    set_v[SI_ENG] = factory[SI_ENG];
    set_v[SI_CSVSEP] = set_v[SI_CSVDEC] = set_v[SI_CSVSUB] = 0;
    set_gridspace = 100;
    push();
    calc_save_settings();
}

uint8_t settings_default_angle = 0;    /* GT5: Degree for a fresh CG100+ (the simulator's SIM_RAD: Radian) */
uint8_t settings_default_full = 1;     /* V110FIXES: Full Screen On for a new setup, no CG100P.CFG (the simulator: only SIM_FULLDEF=1) */
uint8_t settings_default_topbar = TOPBAR_AUTO;   /* (the simulator: Casio's unless SIM_TOPBAR says, so that the suites' screens keep their bar) */
uint8_t settings_default_anim = 1;     /* V200ANIM: Slide for a new CG100+ and one from before the setting */
uint8_t settings_default_start = 1;    /* V200ONB (Sayer, 26 Dec): Start in CG100+ On for a new CG100+, no settings file yet, where it can work (the simulator: only SIM_STARTDEF=1).
                                          A damaged file, or one from before: Off, or as it is there */
uint8_t settings_default_lower = 1;    /* EZ3: Lowercase Letters On for a fresh CG100+ (the simulator's SIM_LOWER=0: Off) */

/* V101INDEX: Answer Form Index, only with CG100+'s extras on (cas_show.c asks at each answer) */
static bool index_form_on(void) { return os_extras && set_v[SI_ANSFORM] == 1; }

bool settings_fresh;
/* V200SNAP: whole, by its sum */
/* V200STOP: the file; its second part, if that is whole, else none of it; gives the first part's length (else what was read) */
static int cfg_read(char const *name, cfg3_t *g)
{
    cfg2_t *f = &g->f;
    int got = file_read(name, g, sizeof *g);
    if(got > (int)sizeof *f) cfg_third = true;
    if(got != (int)sizeof *g || g->sum != checksum3(g) || g->n > CFG_THIRD) g->n = 0;
    if(got < (int)sizeof *f || f->sum != checksum2(f) || f->n > CFG_MORE - 1) f->n = 0;
    else if(f->c.count > CFG_VALUES) f->n = f->c.count - CFG_VALUES;        /* (as V200STOP wrote it: one count for both parts) */
    return got >= (int)sizeof f->c ? (int)sizeof f->c : got;
}
static bool cfg_whole(cfg_t const *c, int got)
{
    return got == (int)sizeof(cfg_t) && c->magic == CFG_MAGIC && c->version == CFG_VERSION && c->sum == checksum(c);
}
static bool board_edx(void) { return board()->edx; }      /* EDXALG */

void calc_load_settings(void)
{
    cas_index_on = index_form_on;
    cas_edx = board_edx;
    cas_gcse = board_gcse;
    memcpy(set_v, factory, SI_COUNT);
    set_v[SI_ANGLE] = settings_default_angle;
    set_v[SI_LOWER] = settings_default_lower;
    set_v[SI_TOPBAR] = settings_default_topbar;
    if(!settings_default_anim) set_v[SI_MENUANIM] = set_v[SI_SELANIM] = set_v[SI_CARET] = set_v[SI_CARETBLINK] = 0;
    set_gridspace = 100;
    push();
    union { cfg0_t old; cfg_t c; cfg2_t f; cfg3_t g; } u;
    int got = cfg_read("CG100P.CFG", &u.g);
    if(!cfg_whole(&u.c, got) && !(got >= 4 && u.old.magic == CFG0_MAGIC)) {
        /* V200SNAP: the power went while it was written: its second copy is whole */
        cfg3_t c2;
        if(cfg_whole(&c2.f.c, cfg_read(cfg_file.copy, &c2))) {
            u.g = c2;
            got = sizeof c2.f.c;
            cfg_file.torn = cfg_dirty = true;
        }
    }
    settings_fresh = got < 0;
    if(got < 0) os_full_screen = settings_default_full;
    if(got < 0 && settings_default_start && !oshook_start_no()) set_v[SI_BOOTSTART] = 1;
    if(got == (int)sizeof(cfg0_t) && u.old.magic == CFG0_MAGIC) {
        cfg0_t c = u.old;
        ev_angle = c.angle <= ANGLE_GRA ? c.angle : ANGLE_RAD;
        set_bigint = c.bigint == 1;
        set_reasons = c.reasons == 1;
        set_format_menu = c.format_menu == 1;
        ev_complex = c.complex <= 2 ? c.complex : 0;
        os_full_screen = c.full == 1;
        os_backlight = c.backlight <= 34 ? c.backlight : 0;
        set_exactlog = c.exactlog == 1;
        pull();
        theme_set(0);
        return;
    }
    cfg_t *c = &u.c;
    theme_set(0);                   /* THEME1: Light until a file says otherwise */
    if(got == (int)sizeof(cfg_t) && (c->magic != CFG_MAGIC || (c->version == CFG_VERSION && c->sum != checksum(c)))) {
        ELOG(elog_error, "CG100P.CFG damaged: factory settings");   /* V101CRASH */
        cfg_dirty = true;               /* (written again at the next pause: one record, not one a start) */
    }
    if(got != (int)sizeof(cfg_t) || c->magic != CFG_MAGIC || c->version != CFG_VERSION
       || c->count >= CFG_VALUES + CFG_MORE || c->sum != checksum(c) || c->full > 1 || c->backlight > 34
       || c->gridspace < 1 || c->gridspace > 100000)
        return;                     /* corrupt or foreign: factory settings */
    int n = c->count < CFG_VALUES ? c->count : CFG_VALUES;
    for(int i = 0; i < n; i++)
        if(c->v[i] >= count_opts(i) && !(i == SI_THEME && c->v[i] >= TH_CUSTOM && c->v[i] < TH_EDIT)) return;     /* (V110MYTHEME: a custom theme) */
    memcpy(set_v, c->v, n);
    for(int i = CFG_VALUES; i < SI_COUNT && i < CFG_SECOND && i - CFG_VALUES < u.f.n; i++)
        if(u.f.v[i - CFG_VALUES] < count_opts(i)) set_v[i] = u.f.v[i - CFG_VALUES];
    for(int i = CFG_SECOND; i < SI_COUNT && i - CFG_SECOND < u.g.n; i++)
        if(u.g.v[i - CFG_SECOND] < count_opts(i)) set_v[i] = u.g.v[i - CFG_SECOND];
    if(c->count < CFG_VALUES || CFG_VALUES + u.f.n <= SI_SELANIM) set_v[SI_SELANIM] = set_v[SI_MENUANIM] != 0;     /* V200HOMETILE: from before the two were apart */
    /* V200SUBJ: from before the list. A board of a later version: AQA, the other settings stay */
    if(c->count < CFG_VALUES || CFG_VALUES + u.f.n <= SI_SUBJ || !set_v[SI_SUBJ]) subject_carry(c->count > SI_BOARD ? set_v[SI_BOARD] : -1);
    set_gridspace = c->gridspace;
    os_full_screen = c->full;
    os_backlight = c->backlight;
    push();
    theme_set(set_v[SI_THEME]);     /* THEME1: a file from before themes has no value: Light */
    back_load();                    /* BACKPIC */
    if(set_v[SI_OFFTIME] > PT_OFFS) set_v[SI_OFFTIME] = 0;
    if(set_v[SI_DIMTIME] > PT_DIMS) set_v[SI_DIMTIME] = 0;
    pt_start();                     /* V200BOOT */
}

//--- Drawing ----------------------------------------------------------------------

/* popup coordinates (the OS's, centred on the panel) */
static void ppx(int x, int y, uint16_t c)
{
    if((unsigned)(OS_X + x) < DWIDTH && (unsigned)(OS_Y + y) < DHEIGHT)
        gint_vram[DWIDTH * (OS_Y + y) + OS_X + x] = c;
}
static void pbits(int x, int y, uint32_t const *rows, int h, int w, uint16_t c)
{
    for(int r = 0; r < h; r++)
        for(int i = 0; i < w; i++)
            if((rows[r] >> (31 - i)) & 1) ppx(x + i, y + r, c);
}
static void ptext(int x, int y, uint16_t c, char const *s)
{
    os_text(OS_X + x, OS_Y + y, OSF_MENU, c, s);
}

/* Fraction Result pictures: d/c and a b/c */
/* Sketch Line: the stroke inside its box, at (4, 3) of the 28 x 17 box */

static void stroke_box(int x, int y, int k, bool sel)
{
    uint16_t fg = sel ? OS_WHITE : OS_BLACK;
    popup_swatch(x + FR_DR / 2, y + FR_DB / 2, sel ? OS_BLACK : OS_WHITE, fg);
    for(int j = 0; j < 11; j++)
        for(int i = 0; i < 20; i++)
            if((stroke_art[k][j] >> (19 - i)) & 1) ppx(x + 4 + i, y + 3 + j, fg);
}

/* What popup_art draws: the pictures a label cannot hold */
static uint8_t const *art_items;     /* main list: the item on each row */
static int art_sub = -1;             /* a sub list: its item */

static void art(int i, int y, bool sel)
{
    uint16_t fg = sel ? OS_WHITE : OS_BLACK;
    int num = popup_num_dx();       /* V110KEYS (measured): no badges: the pictures move left with the text */
    if(art_items) {
        int it = art_items[i];
        if(it == SI_PLOTCOL) popup_swatch(296 + FR_DR / 2, y + FR_DB / 2, popup_colours[set_v[it] % POPUP_COLOURS], fg);
        if(it == SI_SKETCH) stroke_box(296, y, set_v[it] % 5, sel);
        if(it == SI_FRAC && set_v[it]) pbits(294, y + 1, mixed_art, 16, 27, fg);
        return;
    }
    switch(art_sub) {
    case SI_FRAC:
        pbits(86 + num, y + 1, i ? mixed_art : frac_icon_bits, 16, i ? 27 : 17, fg);
        break;
    case SI_FMTKEY:
        if(i) break;
        pbits(86 + num, y + 1, frac_icon_bits, 16, 17, fg);
        ptext(104 + num, y, fg, "\xe6\x4f");     /* pi, root, <-> */
        ptext(115 + num, y, fg, "\x86");
        ptext(130 + num, y, fg, "\xe6\x94");
        ptext(150 + num, y, fg, lang_decimal());
        break;
    case SI_SKETCH: {
        static char const *const names[5] = { "Normal", "Thick", "Broken", "Dot", "Thin" };
        stroke_box(85 + num, y, i, sel);
        ptext(119 + num, y, fg, names[i]);
        break;
    }
    }
}

/* popup_list with our art; the title drawn by art() on the cut panel. top
   (EZ1): the list's scroll, kept from one showing to the next (NULL: from the top) */
static int list(char const *title, popitem_t const *items, int n, int sel, int *top, void (*behind)(void))
{
    void (*saved)(int, int, bool) = popup_art;
    popup_art = art;
    int t0 = 0;
    popup_settings_key = true;      /* v110g3d (measured, Graph and 3D Graph): SETTINGS closes them all */
    int r = popup_list_top(title, items, n, sel, top ? top : &t0, behind);
    popup_settings_key = false;
    if(r >= 0) popup_exit_key = 0;
    popup_art = saved;
    return r;
}

static char const *const colour_labels[POPUP_COLOURS] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red",
    "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };
static char const *const x10_opts[3] = { "\xa9" "10\xe6\xe8 (Power)", "\xe6\xfb\xb5 (Sci Notation)",
    "\xe6\xf4\xe6\xf5\xe6\xe8 (Sci Notation)" };
static char const *const x10_vals[3] = { "\xa9" "10\xe6\xe8", "\xe6\xfb\xb5", "\xe6\xf4\xe6\xf5\xe6\xe8" };

static void display_name(char *out);

/* A row of Settings as words, for Memory's SETUP page: false for a row with no value to tell */
bool settings_text(int it, char const **label, char *out, int size)
{
    int v = set_v[it];
    *label = defs[it].label;
    if(defs[it].type == T_TOG) snprintf(out, size, "%s", v ? "On" : "Off");
    else if(defs[it].type == T_LIST) option(defs[it].opts, v, true, out, size);
    else if(defs[it].type == T_DISP) {
        char t[24];
        display_name(t);
        snprintf(out, size, "%s", t);
    }
    else if(defs[it].type == T_FRAC) snprintf(out, size, "%s", v ? "a b/c" : "d/c");
    else if(defs[it].type == T_X10) snprintf(out, size, "%s", x10_vals[v % 3]);
    else if(defs[it].type == T_FMT) snprintf(out, size, "%s", v ? "Menu" : "Toggle");
    else return false;
    return true;
}

/* A choice list for item it: a check on the value; opens on the first row.
   Returns the option picked or -1 */
static int choose(int it, void (*behind)(void))
{
    char title[48], names[10][24];
    popitem_t o[10];
    int n = count_opts(it), cur = set_v[it];
    if(n > 10) n = 10;
    for(int k = 0; k < n; k++) {
        o[k].value = NULL;
        o[k].flags = POP_CHECK_ANY | (k == cur ? POP_CHECK : 0);
        switch(defs[it].type) {
        case T_LIST: option(defs[it].opts, k, false, names[k], 24); o[k].label = names[k]; break;
        case T_X10:  o[k].label = x10_opts[k]; break;
        case T_FMT:  o[k].label = k ? "Format Menu" : ""; break;
        case T_COL:  o[k].label = colour_labels[k]; break;
        default:     o[k].label = ""; break;
        }
    }
    strcpy(title, "Settings > ");
    strcat(title, defs[it].label);
    art_items = NULL;
    art_sub = it;
    int r = list(title, o, n, 0, NULL, behind);
    art_sub = -1;
    return r;
}

/* "Norm1", "Fix3", "Norm1/E" with Engineer Symbol */
static void display_name(char *out)
{
    nf_mode_name(set_display, out);
    if(set_v[SI_ENG]) strcat(out, "/E");
}

/* Settings > Display: Fix, Sci, Norm (each a list of its own) and Engineer Symbol */
static bool no_sci;                     /* V110FIN: Financial's list has Fix and Norm only (measured) */
static void display_menu(void (*behind)(void))
{
#define E1 "\xa9" "10\xe5\xca"
    static char const *const fix[10] = { "Fix0: 0.", "Fix1: 0.1", "Fix2: 0.12", "Fix3: 0.123",
        "Fix4: 0.1234", "Fix5: 0.12345", "Fix6: 0.123456", "Fix7: 0.1234567",
        "Fix8: 0.12345678", "Fix9: 0.123456789" };
    static char const *const sci[10] = { "Sci1: 1" E1, "Sci2: 1.2" E1, "Sci3: 1.23" E1,
        "Sci4: 1.234" E1, "Sci5: 1.2345" E1, "Sci6: 1.23456" E1, "Sci7: 1.234567" E1,
        "Sci8: 1.2345678" E1, "Sci9: 1.23456789" E1, "Sci10: 1.234567890" E1 };
#undef E1
    static char const *const norm[2] = { "Norm1: 1.23\xa9" "10\xe5\xcc\xe5\xc3", "Norm2: 0.00123" };
    static char const *const titles[3] = { "Settings > Display > Fix", "Settings > Display > Sci",
        "Settings > Display > Norm" };
    int sel = 0;
    while(1) {
        int d = set_v[SI_DISPLAY], kind = d < SD_SCI ? 0 : d < SD_NORM1 ? 1 : 2;
        char name[12];
        display_name(name);
        popitem_t o[4] = {
            { "Fix", NULL, POP_CHEVRON | POP_CHECK_ANY },
            { "Sci", NULL, POP_CHEVRON | POP_CHECK_ANY },
            { "Norm", NULL, POP_CHEVRON | POP_CHECK_ANY },
            { "Engineer Symbol", NULL, set_v[SI_ENG] ? POP_TOGGLE_ON : POP_TOGGLE_OFF },
        };
        o[kind].flags |= POP_CHECK;
        o[kind].value = name;
        art_items = NULL;
        if(no_sci) o[1] = o[2];
        sel = list("Settings > Display", o, no_sci ? 2 : 4, no_sci && sel ? 1 : sel, NULL, behind);
        if(sel < 0) return;
        if(no_sci && sel) sel = 2;
        if(sel == 3) { set_v[SI_ENG] = !set_v[SI_ENG]; continue; }
        int n = sel == 2 ? 2 : 10, base = sel == 0 ? SD_FIX : sel == 1 ? SD_SCI : SD_NORM1;
        char const *const *labels = sel == 0 ? fix : sel == 1 ? sci : norm;
        popitem_t f[10];
        for(int i = 0; i < n; i++) {
            f[i].label = labels[i];
            f[i].value = NULL;
            f[i].flags = POP_CHECK_ANY | (d == base + i ? POP_CHECK : 0);
        }
        int c = list(titles[sel], f, n, 0, NULL, behind);
        if(c < 0 && popup_exit_key == K_SETTINGS) return;
        if(c >= 0) set_v[SI_DISPLAY] = (uint8_t)(base + c);
    }
}

void settings_apply(void) { push(); }

void settings_run(uint8_t const *items, int n, void (*behind)(void))
{
    settings_run_at(items, n, 0, behind);
}

void settings_run_at(uint8_t const *items, int n, int sel0, void (*behind)(void))
{
    pull();
    uint8_t before[SI_COUNT];
    memcpy(before, set_v, SI_COUNT);
    int32_t gs = set_gridspace;
    char vals[24][12];
    popitem_t row[24];
    uint8_t shown[24];
    if(n > 24) n = 24;
    memcpy(shown, items, n);
    items = shown;
    no_sci = items[0] == SI_PAYMENT;
    bool whole = popup_whole_frame;
    popup_whole_frame = true;     /* measured: every Settings popup has the whole frame */
    int sel = sel0 >= 0 && sel0 < n ? sel0 : 0, top = 0;   /* EZ1: the rows stay where they are while values change */
    while(1) {
        /* V110FIXES: marked at each change, not when the list closes: a power-off or a pause with it open keeps it */
        if(memcmp(before, set_v, SI_COUNT) || gs != set_gridspace) {
            memcpy(before, set_v, SI_COUNT);
            gs = set_gridspace;
            calc_save_settings();
        }
        for(int i = 0; i < n; i++) {
            int it = items[i], v = set_v[it];
            row[i].label = defs[it].label;
            row[i].value = NULL;
            row[i].flags = POP_CHEVRON;
            switch(defs[it].type) {
            case T_TOG:  row[i].flags = v ? POP_TOGGLE_ON : POP_TOGGLE_OFF; break;
            case T_LIST: option(defs[it].opts, v, true, vals[i], 12); row[i].value = vals[i]; break;
            case T_DISP: display_name(vals[i]); row[i].value = vals[i]; break;
            case T_FRAC: row[i].value = v ? NULL : "\x01"; break;
            case T_X10:  row[i].value = x10_vals[v % 3]; break;
            case T_FMT:  row[i].value = v ? "Menu" : "Toggle"; break;
            case T_SUBJ: row[i].value = maths_board()->name; break;
            case T_VALUE: {
                /* Grid Space, in hundredths: "1", "0.5", "12.25" */
                char *p = vals[i];
                int32_t g = set_gridspace, w = g / 100, f = g % 100;
                char tmp[12]; int k = 0;
                do { tmp[k++] = (char)('0' + w % 10); w /= 10; } while(w);
                while(k) *p++ = tmp[--k];
                if(f) { *p++ = '.'; *p++ = (char)('0' + f / 10); if(f % 10) *p++ = (char)('0' + f % 10); }
                *p = 0;
                row[i].value = vals[i];
                row[i].flags = POP_VALUE;
                break;
            }
            default: break;
            }
        }
        art_items = items;
        art_sub = -1;
        sel = list("Settings", row, n, sel, &top, behind);
        art_items = NULL;
        if(sel < 0) break;
        int it = items[sel], t = defs[it].type;
        if(t == T_TOG) { set_v[it] = !set_v[it]; push(); continue; }    /* EZ3: push: the screen behind shows it at once */
        if(t == T_VALUE) continue;           /* Grid Space: typing it is not done yet */
        if(t == T_DISP) { display_menu(behind); if(popup_exit_key == K_SETTINGS) break; continue; }
        if(t == T_SUBJ) { subject_page(); continue; }      /* V200SUBJ (HOME there: the next key is HOME again, keywait.c) */
        int c = choose(it, behind);
        if(c < 0 && popup_exit_key == K_SETTINGS) break;
        if(c >= 0) set_v[it] = (uint8_t)c;
        push();
    }
    push();
    popup_whole_frame = whole;
    if(memcmp(before, set_v, SI_COUNT) || gs != set_gridspace) calc_save_settings();
}

void settings_app(int app, void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(app, &n);
    settings_run(items, n, behind);
}

void settings_menu(void (*draw_behind)(void))
{
#ifdef M2_HOST
    /* tests/settingstest.py: any app's list (SA_*) from Calculate */
    char const *a = getenv("SIM_SETTINGS");
    if(a) {
        int n, app = atoi(a);
        uint8_t const *items = settings_items(app >= 0 && app < SA_APPS ? app : 0, &n);
        settings_run(items, n, draw_behind);
        return;
    }
#endif
    settings_run(l_calc, calc_n(), draw_behind);
}
/* V210CASUI: the CAS app's: Calculate's without Angle, its first (radians, always) */
void settings_menu_cas(void (*draw_behind)(void)) { settings_run(l_calc + 1, calc_n() - 1, draw_behind); }

//--- SET2: every setting by name, for the search ------------------------------------

os_next_t sys_open(int page, int row);       /* sysapp.c */

/* the app whose list a setting is opened in: Calculate first (the values are shared), then
   the graph apps, then the rest; and what search says it is in. Only the apps CG100+ has built:
   a setting of Spreadsheet, Financial, Geometry ... would change nothing, so search leaves it out */
static uint8_t const app_order[] = { SA_CALC, SA_GT, SA_STAT, SA_RECUR, SA_DIST, SA_EQUATION, SA_NUMINEQ };
static char const *const app_where[SA_APPS] = { "Calculate Settings", "Equation Settings", "Distribution Settings",
    "Statistics Settings", "Graph&Table Settings", "Num Ineq Settings", "Recursion Settings", "Conic Graphs Settings",
    "3D Graph Settings", "Dyna Graph Settings", "Spreadsheet Settings", "Financial Settings", "Geometry Settings",
    "Prob Sim Settings", "Calculate Settings" };
/* the words a student may type for a setting besides its name */
static struct { uint8_t item; char const *keys; } const app_keys[] = {
    { SI_ANGLE, "degree degrees radian radians gradian gradians deg rad unit units" },
    /* V110GEOM: Geometry's own rows are found by these words alone, and only with GEOMETRY typed (settings_search_geo) */
    { SI_GEO_ANGLE, "geometry angle angles degree degrees radian radians deg rad" },
    { SI_ANGLEUNIT, "geometry angle unit units degree symbol" },
    { SI_LENUNIT, "geometry length unit units cm mm metre metres inch inches" },
    { SI_GEO_GRID, "geometry grid gridlines dots squared" },
    { SI_GRIDSPACE, "geometry grid spacing gap" },
    { SI_GEO_AXES, "geometry axes axis scale" },
    { SI_COMPLEX, "complex imaginary polar" },
    { SI_DISPLAY, "fix sci norm decimal places significant figures sf dp digits rounding round" },
    { SI_FRAC, "mixed improper fraction fractions" },
    { SI_SIMPLIFY, "cancel fraction fractions" },
    { SI_PIRT, "pi root roots surd surds" },
    { SI_X10, "ten times exponent standard form" },
    { SI_OPTNUM, "option numbers badges" },
    { SI_FMTKEY, "format" },
    { SI_COORD, "coordinates" },
    { SI_DERIV, "gradient dydx" },
    { SI_SHOWEQ, "equation" },
    { SI_PLOTCOL, "colour color colours colors" },
    { SI_SKETCH, "line thickness thick thin" },
    { SI_VWIN, "view window" },
    { SI_DRAWTYPE, "connect plot dots" },
    { SI_SIGMA, "sigma sum" },
    { SI_LENUNIT, "units length" },
};

/* System's rows (Casio's) and CG100+'s */
enum { W_APP, W_SYS, W_CG };
typedef struct { char const *label, *where, *keys; uint8_t kind, a, b; } srow_t;
static srow_t const sys_rows[] = {
    { "Backlight Level", "Display Settings", "brightness bright brighter dim dimmer screen", W_SYS, SP_BACKLIGHT, 0 },
    { "Auto Power Off", "Power Properties", "sleep turn switch off minutes timeout", W_SYS, SP_POWER, 0 },
    { "Backlight", "Power Properties", "dims dim dimming timeout seconds", W_SYS, SP_POWER, 1 },
    { "Battery Settings", "System", "battery batteries alkaline nimh rechargeable type", W_SYS, SP_BATTERY, 0 },
    { "Separator", "CSV Format", "csv comma semicolon", W_SYS, SP_CSV, 0 },
    { "Decimal Separator", "CSV Format", "csv comma period point", W_SYS, SP_CSV, 1 },
    { "Import Sub Name", "CSV Format", "csv", W_SYS, SP_CSV, 2 },
    { "Capture Format", "System", "screenshot screen capture bitmap bmp", W_SYS, SP_CAPTURE, 0 },
    { "Language", "System", "english", W_SYS, SP_LANGUAGE, 0 },
    { "Country", "System", "uk us usa portugal region", W_SYS, SP_COUNTRY, 0 },
    { "Password & Username", "System", "password passcode lock pin security name user name username owner organization", W_SYS, SP_USER, 0 },
    { "Reset", "System", "factory default defaults clear restore", W_SYS, SP_RESET, 0 },
    /* CG100+'s own, on Casio's pages (sysapp.c) and in Calculate's Settings (l_calc) */
    { "Theme", "Display Settings", "themes colour colours color colors dark light look appearance oled black night amoled custom personalise", W_CG, SP_DISPLAY, SI_THEME },
    { "Background", "Display Settings", "wallpaper picture photo image png bmp behind strength", W_CG, SP_DISPLAY, SI_BACKPIC },     /* BACKPIC */
    { "Full Screen", "Display Settings", "fullscreen border bigger frame", W_CG, SP_DISPLAY, CG_FULL },
    { "Top Bar", "Display Settings", "status bar translucent transparent see through retract hide solid", W_CG, SP_DISPLAY, SI_TOPBAR },
    { "Power-off", "Display Settings", "power off poweroff animation animations effect effects screen shutdown boot", W_CG, SP_DISPLAY, SI_OFFANIM },
    { "Power Mode", "Power Properties", "speed fast faster slow slower battery saver clock performance", W_CG, SP_POWER, 2 },
    { "Start in CG100+", "Power Properties", "startup autostart launch boot", W_CG, SP_POWER, 3 },
    { "Battery Warning", "Battery Settings", "low battery batteries flat replace alert power", W_CG, SP_BATTERY, 2 },   /* V1HOOKS */
    { "Lowercase Letters", "Calculate Settings", "small capital capitals uppercase case alpha", W_CG, SP_CALC, SI_LOWER },
    { "Exact ln and e", "Calculate Settings", "log logs logarithm logarithms", W_CG, SP_CALC, SI_EXACTLOG },
    { "Unlimited Integers", "Calculate Settings", "big large integer digits long whole numbers", W_CG, SP_CALC, SI_BIGINT },
    { "Error Reasons", "Calculate Settings", "error errors reason why math", W_CG, SP_CALC, SI_REASONS },
    /* V101INDEX: found by the words a student has for it (no fraction towers, negative indices) */
    { "Answer Form", "Calculate Settings", "index indices negative fraction fractions tower towers",
      W_CG, SP_CALC, SI_ANSFORM },
    { "Question on HOME", "System > CG100+", "home icon cell", W_CG, SP_CG, SI_HOMEQ },   /* V102, V200UX */
    /* V110FILES: found by what a student has: their eyes, the colours, the size */
    { "Large Text", "Display Settings", "big bigger larger font size text letters read reading see eyesight vision "
      "zoom magnify accessibility", W_CG, SP_DISPLAY, SI_LARGETEXT },
    { "Text Size", "Display Settings", "font fonts typeface letters small normal large notes reading read bigger smaller", W_CG, SP_DISPLAY, SI_TEXTSIZE },   /* V200FONT */
    { "Colour-blind Safe", "Display Settings", "colour color colours colors blind colourblind colorblind blindness "
      "graph graphs red green daltonism deuteranopia protanopia tritanopia lines accessibility", W_CG, SP_DISPLAY, SI_GRAPHCOL },
    { "Opening Animations", "Display Settings", "menu animation animate slide transition transitions motion effect effects", W_CG, SP_DISPLAY, SI_MENUANIM },   /* V110MYTHEME */
    { "Selector Animation", "Display Settings", "menu animations glide gliding highlight", W_CG, SP_DISPLAY, SI_SELANIM },   /* V200HOMETILE */
    { "Animation Speed", "Display Settings", "animations transition", W_CG, SP_DISPLAY, SI_ANIMSPEED },    /* V200ANIM */
    { "Start-up", "Display Settings", "startup animation animations transition effect effects boot last screen none off resume", W_CG, SP_DISPLAY, SI_STARTANIM },
    { "Graph Lines", "Display Settings", "smooth smoother thin thinner line jagged edges antialias", W_CG, SP_DISPLAY, SI_LINES },    /* V200SMOOTH */
    /* V200CARET */
    { "Smooth Cursor", "Cursor Settings", "caret smooth typing glide animation animations", W_CG, SP_DISPLAY, SI_CARET },
    { "Blink", "Cursor Settings", "cursor caret blinking fade pulse solid typing", W_CG, SP_DISPLAY, SI_CARETBLINK },
    { "Shape", "Cursor Settings", "cursor caret block outline underline thin bar typing", W_CG, SP_DISPLAY, SI_CARETSHAPE },
    { "Behind Menus", "Display Settings", "dim dimmed darken dark darker shadow background grid dots menu popup", W_CG, SP_DISPLAY, SI_BEHIND },    /* V200DIM */
    { "Exam Board", "System > CG100+", "exam board aqa edexcel pearson specification gcse 8300 1ma1", W_CG, SP_CG, SI_SUBJ },   /* V110EDEXCEL; V200UX: My Subjects at once, where each subject has its own */
    { "Old Calculations", "Calculate Settings", "copy history redo repeat rerun again work out", W_CG, SP_CALC, SI_OLDEXE },   /* V200STOP */
    { "My Subjects", "System > CG100+", "subject study studying take ocr mei", W_CG, SP_CG, SI_SUBJ },   /* V200SUBJ */
    { "Key Repeat", "System > CG100+", "repeat keys hold held holding keep typing type keyboard", W_CG, SP_CG, SI_KEYREP },   /* V200CATBACK */
    { "Menu Numbers", "System > CG100+", "number numbers numbered menus badge badges label labels letters digits row rows shortcut shortcuts", W_CG, SP_CG, SI_MENUNUM },   /* V200MENUNUM */
    { "CG100+ Help", "System > CG100+", "manual command", W_CG, SP_CG, SI_HELP },   /* V200ONB */
    { "CAS (Experimental)", "System > CG100+", "cas experimental icon", W_CG, SP_CG, SI_CASHOME },   /* V210CAS */
    { "Notes on HOME", "System > CG100+", "home icon cell", W_CG, SP_CG, SI_NOTESHOME },   /* V210NOTES (without notes: none) */
    { "CG100+", "System", "cg plus", W_CG, SP_CG, SI_COUNT },
#define PAGE0 "Display Settings"        /* (settings_search_page) */
#define NPAGE 13
    /* System's pages, and the rows on them that had no row of their own here: each is found by its name
       (tests/crithomefixtest.py types them all: a new one goes here too) */
    { PAGE0, "System", "", W_SYS, SP_DISPLAY, -1 },
    { "Power Properties", "System", "", W_SYS, SP_POWER, 0 },
    { "CSV Format", "System", "", W_SYS, SP_CSV, 0 },
    { "Version", "System", "", W_SYS, SP_VERSION, 0 },
    { "Battery Log", "Battery Settings", "", W_CG, SP_BATTERY, 1 },
    { "New Theme", "Theme", "", W_CG, SP_THEME, 0 },
    { "Cursor", "Display Settings", "", W_CG, SP_CURSOR, 0 },
    { "Style", "Power-off Settings", "", W_CG, SP_OFF, SI_OFFANIM },
    { "Effect", "Power-off Settings", "", W_CG, SP_OFF, SI_OFFFX },
    { "Licence", "Version", "license", W_CG, SP_VERSION, 1 },
    { "Contributors", "Version", "credits supporters", W_CG, SP_VERSION, 2 },
    { "Exact Maths", "Version", "giac", W_CG, SP_VERSION, 3 },
    { "Self-test", "Version", "selftest faulty broken diagnostic diagnostics", W_CG, SP_TEST, 0 },   /* V200SELFTEST: here, or TEST lists it over the maths */
    /* Level stays after it: left out of search while the Advanced tube adds nothing (adv_count) */
    { "Level", "System > CG100+", "student advanced university research tube", W_CG, SP_CG, SI_LEVEL },
    /* GIAC2: giac Digits last: listed only in the Advanced tube of a giac build (adv_digits_shown) */
    { "giac Digits", "Calculate Settings", "giac digits decimal places precision accuracy", W_CG, SP_CALC, SI_GIACDIGITS },
};
#define NSYS (int)(sizeof sys_rows / sizeof *sys_rows)
#define NSYS_SHOWN (NSYS - (adv_count() ? 0 : 1) - (adv_digits_shown() ? 0 : 1))
#define NAPP_MAX 72
static struct { uint8_t item, app, row; } app_rows[NAPP_MAX];
static int napp = -1;
/* V110CONIC: Conic Graphs' graph settings, after Geometry's: the same settings Graph&Table's rows name, so
   they too are found only with their app's name typed (CONIC GRID) */
static struct { uint8_t item; char const *keys; } const conic_rows[] = {
    { SI_VWIN, "conic graphs show v-win view window settings" }, { SI_COORD, "conic graphs coord coordinates" },
    { SI_GRID, "conic graphs grid" }, { SI_AXES, "conic graphs axes axis" }, { SI_LABEL, "conic graphs label labels" },
    { SI_SHOWEQ, "conic graphs show equation" }, { SI_PLOTCOL, "conic graphs plot line color colour" },
    { SI_SKETCH, "conic graphs sketch line" }, { SI_DRAWTYPE, "conic graphs draw type" },
#define DYNA0 9        /* V110DYNA: then Dyna Graph's (DYNA LOCUS) */
    { SI_LOOP, "dyna graph looping loop repeat" }, { SI_LOCUS, "dyna graph locus trail" }, { SI_SPEED, "dyna graph processing speed" },
    { SI_VWIN, "dyna graph show v-win view window settings" }, { SI_GRID, "dyna graph grid" }, { SI_AXES, "dyna graph axes axis" },
    { SI_LABEL, "dyna graph label labels" }, { SI_SHOWEQ, "dyna graph show equation" }, { SI_PLOTCOL, "dyna graph plot line color colour" },
    { SI_DRAWTYPE, "dyna graph draw type" },
#define FIN0 19        /* V110FIN: then the three only Financial has: found by their own words too (catalog.c) */
    { SI_PAYMENT, "financial payment point beginning begin end compound interest amortization" },
    { SI_DAYS, "financial number of days year 365 360" }, { SI_INTEREST, "financial interest paid annual annually semi bond" },
#define G3D0 22        /* V110G3D: then 3D Graph's (3D BOX) */
    { SI_VWIN, "3d dimensional graph show v-win view window settings" }, { SI_3DAXES, "3d dimensional graph axes axis" }, { SI_BOX, "3d dimensional graph box cube frame" },
    { SI_3DLABEL, "3d dimensional graph label labels" }, { SI_PLOTCOL, "3d dimensional graph plot line color colour" } };
_Static_assert(sizeof conic_rows / sizeof *conic_rows == G3D0 + 5, "G3D0");
#define NCONIC (int)(sizeof conic_rows / sizeof *conic_rows)
/* V110GEOM: Geometry's rows no other app lists: after System's (no row before them moves) */
#define NGEO_MAX 12
static struct { uint8_t item, row; } geo_rows[NGEO_MAX];
static int ngeo;

static void search_rows(void)
{
    if(napp >= 0) return;
    napp = 0;
    bool seen[SI_COUNT] = { [SI_LINES] = true };        /* (one row for them all: Display Settings) */
    for(unsigned o = 0; o < sizeof app_order; o++) {
        int a = app_order[o];
        for(int i = 0; i < lists[a].n && napp < NAPP_MAX; i++) {
            int it = lists[a].items[i];
            if(seen[it]) continue;
            seen[it] = true;
            app_rows[napp].item = (uint8_t)it;
            app_rows[napp].app = (uint8_t)a;
            app_rows[napp].row = (uint8_t)i;
            napp++;
        }
    }
    for(int i = 0; i < lists[SA_GEOM].n && ngeo < NGEO_MAX; i++) {
        int it = lists[SA_GEOM].items[i];
        if(seen[it]) continue;
        seen[it] = true;
        geo_rows[ngeo].item = (uint8_t)it;
        geo_rows[ngeo++].row = (uint8_t)i;
    }
}
/* the first Geometry row (napp + NSYS_SHOWN, worked out by settings_search_count: adv_count is slow for
   each row's name), and the Geometry row index i is (-1: an app's or System's) */
static int geo0 = 0x7fff;
static int geo_at(int i) { return i >= geo0 && i < geo0 + ngeo ? i - geo0 : -1; }
/* V200SELFTEST: a row whose part isn't installed has no name and no words: nothing finds it */
static srow_t const *sys_row(int i)
{
    static srow_t const none = { "", "", "", W_CG, 0, 0 };
    srow_t const *r = &sys_rows[i - napp];
    return (r->a == SP_TEST && !PART_THERE(test)) || (r->a == SP_CG && r->b == SI_NOTESHOME && !notes_home_can()) ? &none : r;
}
static int con_at(int i) { return i >= geo0 + ngeo && i < geo0 + ngeo + NCONIC ? i - geo0 - ngeo : -1; }
static int con_app(int c) { return c < DYNA0 ? SA_CONIC : c < FIN0 ? SA_DYNA : c < G3D0 ? SA_FIN : SA_3D; }
static int con_row(int c)
{
    int a = con_app(c);
    for(int i = 0; i < lists[a].n; i++) if(lists[a].items[i] == conic_rows[c].item) return i;
    return 0;
}
/* V200PRIDE: after all of them the Theme picker's section LGBTQ+ and each theme in it: found by catalog.c's pride_rows alone (their names
   are no question's words, but BI and TRANS start some, and a slip for "price" is no Pride) */
static uint8_t prides[24], nprides;     /* (the themes, from 1 up; counted once: search asks for each row at each letter) */
static int nth_pride(int j) { return prides[j]; }
static int npride(void)
{
    if(!nprides) {
        nprides = 1;
        for(int t = 0; t < theme_count && nprides < (int)sizeof prides; t++) if(theme_pride(t)) prides[nprides++] = (uint8_t)t;
    }
    return nprides;
}
int settings_search_pride0(void) { return geo0 + ngeo + NCONIC; }
static int pride_at(int i) { return i >= settings_search_pride0() ? i - settings_search_pride0() : -1; }
bool settings_search_geo(int i) { return geo_at(i) >= 0 || con_at(i) >= 0; }
int settings_search_geo0(void) { return geo0; }

int settings_search_count(void)
{
    search_rows();
    geo0 = napp + NSYS_SHOWN;
#ifdef M2_HOST
    {   /* tests/set2test.py: SIM_SETLIST=1: every setting search can list, once (its index, name, where) */
        static bool listed;
        if(getenv("SIM_SETLIST") && !listed) {
            listed = true;
            for(int i = 0; i < napp + NSYS_SHOWN + ngeo + NCONIC + npride(); i++)
                fprintf(stderr, "SETROW %d|%s|%s|%d\n", i, settings_search_label(i), settings_search_where(i),
                    i < napp ? app_rows[i].row : geo_at(i) >= 0 ? geo_rows[geo_at(i)].row : con_at(i) >= 0 ? con_row(con_at(i)) : -1);
        }
    }
#endif
    return os_extras ? napp + NSYS_SHOWN + ngeo + NCONIC + npride() : 0;     /* (the plain OS has no search) */
}
char const *settings_search_label(int i)
{
    search_rows();
    if(i < geo0) return i < napp ? defs[app_rows[i].item].label : sys_row(i)->label;     /* (most rows, at every letter) */
    int g = geo_at(i), c = con_at(i), pr = pride_at(i);
    if(pr >= 0) return pr ? theme_pal(nth_pride(pr))->name : "LGBTQ+";
    return defs[c >= 0 ? conic_rows[c].item : geo_rows[g].item].label;
}
char const *settings_search_where(int i)
{
    search_rows();
    if(pride_at(i) >= 0) return pride_at(i) ? "Theme > LGBTQ+" : "Theme";
    if(con_at(i) >= 0) return app_where[con_app(con_at(i))];
    return geo_at(i) >= 0 ? app_where[SA_GEOM] : i < napp ? app_where[app_rows[i].app] : sys_row(i)->where;
}
char const *settings_search_keys(int i)
{
    search_rows();
    int g = geo_at(i), c = con_at(i);
    if(c >= 0) return conic_rows[c].keys;
    if(g < 0 && pride_at(i) >= 0) return "";
    if(g < 0 && i >= napp) return sys_row(i)->keys;
    int it = g >= 0 ? geo_rows[g].item : app_rows[i].item;
    for(unsigned k = 0; k < sizeof app_keys / sizeof *app_keys; k++)
        if(app_keys[k].item == it) return app_keys[k].keys;
    return "";
}
bool settings_search_page(int i)
{
    static int8_t first;
    search_rows();
    if(!first) while(strcmp(sys_rows[first].label, PAGE0)) first++;
    return i >= napp + first && i < napp + first + NPAGE;
}
/* System's rows only: an app's own (Angle, Grid) are a question's words too, and so is the cursor's Shape */
bool settings_search_named(int i, bool (*is)(char const *name))
{
    static struct { char const *label, *too; } const also[] = {
        { "Theme", "dark mode" }, { "Theme", "light mode" }, { "Theme", "night mode" }, { "Reset", "initialize all" },
        { "Shape", "cursor shape" } };
    search_rows();
    if(i < napp || i >= geo0) return false;
    char const *l = sys_rows[i - napp].label;
    if(strcmp(l, "Shape") && strcmp(l, "Level") && is(l)) return true;
    for(unsigned k = 0; k < sizeof also / sizeof *also; k++) if(!strcmp(also[k].label, l) && is(also[k].too)) return true;
    return false;
}
bool settings_search_open(int i, void (*behind)(void))
{
    search_rows();
    int g = geo_at(i), c = con_at(i), pr = pride_at(i);
    if(pr >= 0) return sys_open(SP_THEME, pr ? nth_pride(pr) + 1 : -1) == GO_HOME;
    if(c >= 0) { int a = con_app(c); settings_run_at(lists[a].items, lists[a].n, con_row(c), behind); return false; }
    if(g >= 0) {
        settings_run_at(lists[SA_GEOM].items, lists[SA_GEOM].n, geo_rows[g].row, behind);
        return false;
    }
    if(i < napp) {
        int a = app_rows[i].app;
        settings_run_at(lists[a].items, lists[a].n, app_rows[i].row, behind);
        return false;
    }
    srow_t const *r = &sys_rows[i - napp];
    if(r->a == SP_CALC) {
        settings_run_at(l_calc, calc_n(), (int)((uint8_t const *)memchr(l_calc, r->b, sizeof l_calc) - l_calc), behind);
        return false;
    }
    return sys_open(r->a, r->b) == GO_HOME;
}

//--- The status bar ---------------------------------------------------------------

/* Calculate's status bar pictures say "Rad Norm1", the d/c icon and "Real"
   (angle: three pictures). The other modes are written over them; os_status
   calls this after each status bar it draws. (Equation uses the same
   pictures and gets the same words.) */
extern bopti_image_t img_calc_status, img_calc_status_deg, img_calc_status_gra;

/* Fraction Result a b/c: the icon's rows 4-16, from x 166 (measured) */
static uint32_t const status_mixed[13] = { 0x0007ff00, 0x00040100, 0x00040100, 0x00040100, 0xff87ff00,
    0xff800000, 0xffbfffe0, 0xff800000, 0xff87ff00, 0x00040100, 0x00040100, 0x00040100, 0x0007ff00 };

static void status_clear(int x0, int x1)
{
    drect(FR_X + x0, FR_Y + 2, FR_X + x1, FR_Y + 20, OS_BLACK);
}

/* The status bar's lettering (12 rows from y 5), cut from OS 02.20 screens:
   I is the italic i, < the angle sign, T t the two parts of theta */
static char const sf_chars[] = "0123456789NormFixSc/Ea+bI<Tt";
static uint8_t const sf_width[] = { 7, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 5, 8, 7, 4, 6, 7, 6, 5, 7, 6, 6, 6, 6, 7, 8, 1 };
static uint8_t const sf_rows[][12] = {
    { 0x38, 0x7c, 0xee, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xee, 0x7c, 0x38 },
    { 0x30, 0xf0, 0xf0, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0xfc, 0xfc },
    { 0x38, 0x7c, 0xee, 0xc6, 0xc6, 0x0e, 0x0c, 0x1c, 0x38, 0x70, 0xfe, 0xfe },
    { 0x38, 0x7c, 0xee, 0xc6, 0x0e, 0x3c, 0x3c, 0x0e, 0xc6, 0xee, 0x7c, 0x38 },
    { 0x0c, 0x1c, 0x1c, 0x3c, 0x3c, 0x6c, 0x6c, 0xcc, 0xfe, 0xfe, 0x0c, 0x0c },
    { 0xfe, 0xfe, 0xc0, 0xc0, 0xf8, 0xfc, 0xce, 0x06, 0xc6, 0xee, 0x7c, 0x38 },
    { 0x3c, 0x7e, 0xe6, 0xc0, 0xf8, 0xfc, 0xee, 0xc6, 0xc6, 0xee, 0x7c, 0x38 },
    { 0xfe, 0xfe, 0xc6, 0x0e, 0x0c, 0x0c, 0x1c, 0x18, 0x18, 0x38, 0x30, 0x30 },
    { 0x38, 0x7c, 0xee, 0xc6, 0xee, 0x7c, 0x7c, 0xee, 0xc6, 0xee, 0x7c, 0x38 },
    { 0x38, 0x7c, 0xee, 0xc6, 0xc6, 0xee, 0x7e, 0x3e, 0x06, 0xce, 0xfc, 0x78 },
    { 0xc6, 0xc6, 0xe6, 0xe6, 0xf6, 0xf6, 0xde, 0xde, 0xce, 0xce, 0xc6, 0xc6 },
    { 0x00, 0x00, 0x00, 0x00, 0x78, 0xfc, 0xcc, 0xcc, 0xcc, 0xcc, 0xfc, 0x78 },
    { 0x00, 0x00, 0x00, 0x00, 0xd8, 0xf8, 0xe0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0 },
    { 0x00, 0x00, 0x00, 0x00, 0xee, 0xff, 0xdb, 0xdb, 0xdb, 0xdb, 0xdb, 0xdb },
    { 0xfe, 0xfe, 0xc0, 0xc0, 0xc0, 0xfc, 0xfc, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0 },
    { 0x60, 0x60, 0x60, 0x00, 0xe0, 0xe0, 0x60, 0x60, 0x60, 0x60, 0xf0, 0xf0 },
    { 0x00, 0x00, 0x00, 0x00, 0xcc, 0xfc, 0x78, 0x30, 0x30, 0x78, 0xfc, 0xcc },
    { 0x38, 0x7c, 0xee, 0xc6, 0xe0, 0x78, 0x3c, 0x0e, 0xc6, 0xee, 0x7c, 0x38 },
    { 0x00, 0x00, 0x00, 0x00, 0x38, 0x7c, 0xec, 0xc0, 0xc0, 0xec, 0x7c, 0x38 },
    { 0x18, 0x18, 0x18, 0x30, 0x30, 0x30, 0x60, 0x60, 0x60, 0xc0, 0xc0, 0xc0 },
    { 0xfe, 0xfe, 0xc0, 0xc0, 0xc0, 0xfc, 0xfc, 0xc0, 0xc0, 0xc0, 0xfe, 0xfe },
    { 0x00, 0x00, 0x00, 0x00, 0x78, 0x7c, 0x0c, 0x7c, 0xfc, 0xcc, 0xfc, 0x7c },
    { 0x00, 0x00, 0x30, 0x30, 0x30, 0xfc, 0xfc, 0x30, 0x30, 0x30, 0x00, 0x00 },
    { 0xc0, 0xc0, 0xc0, 0xc0, 0xf0, 0xf8, 0xdc, 0xcc, 0xcc, 0xdc, 0xf8, 0xf0 },
    { 0x18, 0x18, 0x00, 0x78, 0x38, 0x30, 0x70, 0x70, 0xe0, 0xec, 0xfc, 0x70 },
    { 0x06, 0x06, 0x0c, 0x0c, 0x98, 0x98, 0x30, 0x30, 0x60, 0x60, 0xfe, 0xfe },
    { 0x0e, 0x1f, 0x3b, 0x71, 0x61, 0xff, 0xff, 0xc3, 0xc7, 0x6e, 0x7c, 0x38 },
    { 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00 },
};

static void status_text(int x, char const *s)
{
    for(; *s; s++) {
        char const *c = strchr(sf_chars, *s);
        if(!c) continue;
        int g = (int)(c - sf_chars), at = x + (*s == '1');    /* "1" sits 1 px right */
        for(int r = 0; r < 12; r++)
            for(int i = 0; i < sf_width[g]; i++)
                if((sf_rows[g][r] >> (7 - i)) & 1) dpixel(FR_X + at + i, FR_Y + 5 + r, OS_WHITE);
        x = at + sf_width[g] + !(s[1] == '<' || s[1] == 't');
    }
}

extern bopti_image_t const img_dist_status, img_stat_status, img_status_list;
void settings_status_art(bopti_image_t const *img)
{
    /* V110KEYS (measured): every app's bar that has them; no √π box off Calculate, Distribution has no complex word */
    bool calc = img == &img_calc_status || img == &img_calc_status_deg || img == &img_calc_status_gra;
    bool dist = img == &img_dist_status;
    if(!calc && !dist && img != &img_stat_status && img != &img_status_list) return;
    if(calc && !set_pirt()) status_clear(37, 75);               /* the √π box goes */
    if(set_display != SD_NORM1 || set_v[SI_ENG]) {
        char name[12];
        display_name(name);
        status_clear(105, 160);
        status_text(108, name);
    }
    if(set_fracmixed()) {
        status_clear(163, 194);
        for(int r = 0; r < 13; r++)
            for(int i = 0; i < 27; i++)
                if((status_mixed[r] >> (31 - i)) & 1) dpixel(FR_X + 166 + i, FR_Y + 4 + r, OS_WHITE);
    }
    if(ev_complex && !dist) {
        status_clear(196, 232);
        status_text(ev_complex == 1 ? 198 : 201, ev_complex == 1 ? "a+bI" : "r<Tt");
    }
}
