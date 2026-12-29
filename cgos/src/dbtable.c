/* CG100+ (V1DB): Database > Periodic Table, as OS 02.20.

   Measured on the fx-CG100 emulator with Casio's own OS 02.20 (tests/v1db_ref):
   - The table: status "[OK]:Detail" ("[OK]:Jump to La" / "Jump to Ac" on the L* and A*
     cells); cells 20 x 15 from (22, 39), the lanthanoids' row at y 147, the
     actinoids' at 162, both from column 4; the cursor a white 2 px ring. The
     cursor's symbol (the maths font, centred on x 90), "No." and the number, and
     the weight (centred on 117) in the gap of rows 1-3; "Lant." / "No.57~71" and
     "Acti." / "No.89~103" on the L* and A* cells.
   - RIGHT / LEFT: the next / previous cell row after row (L* and A* included), Og
     to H and back; in the lanthanoids' row the next one, Lu to Hf and La back to Ba
     (Lr to Rf, Ac to Ra). UP / DOWN: the column, round (Rf DOWN is La; Ac DOWN Ti).
     OK: the element's details, or on L* / A* the cursor to La / Ac.
   - + (or <) zooms: 7 columns x 6 rows of 48 x 24 cells; RIGHT / LEFT go on row
     after row but stop at H and Og, UP / DOWN stop at the ends. The window moves
     a column when the cursor steps out of it, and after a jump puts the cursor's
     column second (B from Be: 12-18). OK on L* / A*: the Lanthanoids / Actinoids
     screen (5 x 3 cells; the cursor stops at the edges). -, > or BACK: the table.
     TOOLS does nothing while zoomed.
   - TOOLS: Series > (six; the series' cells outlined, its name bottom left),
     Clear, Store ("Store in Spreadsheet", a name of 8), Initialize Weight ("Init
     All Atomic / Weight Data?"), Search > Name / Symbol (A-Z lists, the first
     of each letter badged, a letter key jumps), Atomic No., Weight (the lightest
     element at least that heavy); "Not Found" else.
   - Details: number and symbol, name (an asterisk when the weight is bracketed),
     the kind ("Non-Metal", "Metal", "Metal/Trans Ele") and series, the electron
     configuration, the OS's caption, and "Weight :" in a black bar with the
     badge. TOOLS: Edit (the cursor before the weight: digits and the point are
     inserted, 12 at most), Store (Store Alpha Mem.), Initialize, 1<->[1] (the
     brackets shown or not).
   The element data and captions are the OS's own, read from it at run time, as
   its fonts are: nothing of Casio's is copied into CG100+. So are the details
   screen's photos (V101PHOTO): the OS keeps a table of 118 pointers (element n at
   entry n - 1; 0x8072d87c on 02.20), each to a 16-byte record: width 192, height
   96, 16 (bits a pixel), 9, 0, the stream's size and address; the stream is zlib
   (RGB565, big-endian, row by row). The OS inflates it (0x800dd0be) and puts it
   at 192, 24; CG100+ inflates it the same (inflate.c) into the heap while the
   details are open and draws it there (at_right: it keeps to the right edge in
   Full Screen). Not as the OS (CG100+ cannot): Store writes \<name>.csv in the
   storage memory (CG100+ has no Spreadsheet app): columns A-D as the OS's: number,
   symbol, configuration, weight. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "menuanim.h"
#include "vars.h"
#include "db_assets.h"
#include "database.h"
#include "inflate.h"
#include "homesearch.h"   /* V110SEARCH */
#include "lang.h"
#include "vnsch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_sys_status, img_mod_alock;

//--- The OS's data ---------------------------------------------------------------------

#ifdef M2_HOST
extern uint8_t const *m2_os;
static uint8_t const *os_at(uint32_t a) { return m2_os + (a - 0x80000000u); }
#else
static uint8_t const *os_at(uint32_t a) { return (uint8_t const *)a; }
#endif
#define REC_AT    0x8069f58cu       /* 118 records of 52 bytes: symbol, configuration, flags, weight */
#define NAMES_AT  0x801a8be2u       /* 118 names, then two caption lines each */
#define PHOTO_AT  0x8072d87cu       /* 118 pointers to the photos' records */
#define OS_SIZE   11927552u
#define NSTR      (118 * 3)
#define PHOTO_W   192
#define PHOTO_H   96
#define PHOTO_B   (PHOTO_W * PHOTO_H * 2)

static uint8_t const *recs;
static char const **strs;
static uint8_t const *photos;
static bool tried;

static uint32_t be16(uint8_t const *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(uint8_t const *p) { return be16(p) << 16 | be16(p + 2); }
static bool in_os(uint32_t a, uint32_t n) { return a >= 0x80000000u && a - 0x80000000u + n <= OS_SIZE && n <= OS_SIZE; }

/* a photo's record (192 x 96, 16 bits, kind 9, a zlib stream in the OS), or NULL */
static uint8_t const *photo_rec(uint32_t a)
{
    if(!in_os(a, 16) || (a & 3)) return NULL;
    uint8_t const *r = os_at(a);
    if(be16(r) != PHOTO_W || be16(r + 2) != PHOTO_H || be16(r + 4) != 16 || r[6] != 9) return NULL;
    uint32_t n = be32(r + 8), p = be32(r + 12);
    if(n < 8 || n > PHOTO_B + 1024 || !in_os(p, n) || os_at(p)[0] != 0x78) return NULL;
    return r;
}

static bool photos_ok(uint8_t const *t)
{
    for(int i = 0; i < 118; i++) if(!photo_rec(be32(t + 4 * i))) return false;
    return true;
}

static bool recs_ok(uint8_t const *p)
{
    return !memcmp(p, "H\0\0\0", 4) && !memcmp(p + 52, "He\0\0", 4) && !memcmp(p + 104, "Li\0\0", 4)
        && !memcmp(p + 117 * 52, "Og\0\0", 4);
}

static bool strs_at(char const *p)
{
    if(memcmp(p, "Hydrogen\0Helium\0Lithium\0", 24)) return false;
    if(!strs) strs = malloc(NSTR * sizeof *strs);
    if(!strs) return false;
    for(int i = 0; i < NSTR; i++) {
        int n = 0;
        while(n < 64 && p[n]) n++;
        if(n == 64) { free(strs); strs = NULL; return false; }
        strs[i] = p;
        p += n + 1;
    }
    return true;
}

static void find_data(void)
{
    if(tried) return;
    tried = true;
    if(recs_ok(os_at(REC_AT))) recs = os_at(REC_AT);
    bool s = strs_at((char const *)os_at(NAMES_AT));
    if(photos_ok(os_at(PHOTO_AT))) photos = os_at(PHOTO_AT);
#ifndef M2_HOST
    /* another OS (02.00): the same bytes elsewhere */
    for(uint32_t a = 0x80000000u; (!recs || !s || !photos) && a + 8192 < 0x80000000u + OS_SIZE; a += 2) {
        uint8_t const *p = os_at(a);
        if(!recs && !(a & 3) && p[0] == 'H' && recs_ok(p)) recs = p;
        if(!s && p[0] == 'H' && p[1] == 'y') s = strs_at((char const *)p);
        if(!photos && !(a & 3) && p[0] == 0x80 && photos_ok(p)) photos = p;
    }
#endif
}

static uint8_t const no_rec[52];         /* (an OS with no table of elements: a record is read by its bytes, not as text) */
static char const *sym(int n) { return recs ? (char const *)recs + 52 * (n - 1) : (char const *)no_rec; }
static uint8_t const *config(int n) { return recs ? recs + 52 * (n - 1) + 4 : no_rec; }
static int flags(int n) { return recs ? recs[52 * (n - 1) + 34] << 8 | recs[52 * (n - 1) + 35] : 0; }
static char const *def_weight(int n) { return recs ? (char const *)recs + 52 * (n - 1) + 36 : ""; }
static char const *ename(int n) { return strs ? strs[n - 1] : ""; }
static char const *caption(int n, int line) { return strs ? strs[118 + 2 * (n - 1) + line] : ""; }

//--- Weights: edited, brackets shown or not (saved with the constants: dbconst.c) -------

typedef struct { uint8_t bits; char w[13]; } wed_t;     /* bits: 1 brackets toggled, 2 weight edited */
static wed_t *wed, *stage;

static wed_t *weds(void)
{
    if(!wed) wed = calloc(118, sizeof *wed);
    return wed;
}

void db_table_pack(vpack_t *w)
{
    int n = 0;
    if(wed) for(int i = 0; i < 118; i++) if(wed[i].bits) n++;
    vp_u8(w, n);
    if(wed) for(int i = 0; i < 118; i++) if(wed[i].bits) {
        vp_u8(w, i + 1);
        vp_u8(w, wed[i].bits);
        if(wed[i].bits & 2) vp_text(w, wed[i].w);
    }
}

void db_table_read(vread_t *r)
{
    free(stage);
    stage = calloc(118, sizeof *stage);
    int n = vr_u8(r);
    for(int k = 0; k < n && k < 118; k++) {
        int e = vr_u8(r), b = vr_u8(r);
        char t[13] = "";
        if(b & 2) vr_text(r, t, sizeof t);
        if(e < 1 || e > 118 || (b & ~3)) { r->bad = true; break; }
        if(stage) { stage[e - 1].bits = (uint8_t)b; memcpy(stage[e - 1].w, t, sizeof t); }
    }
}

void db_table_commit(bool ok)
{
    if(ok && stage) { free(wed); wed = stage; }
    else free(stage);
    stage = NULL;
}

static bool bracketed(int n)
{
    bool b = flags(n) >> 8 & 0x02;
    return wed && (wed[n - 1].bits & 1) ? !b : b;
}

/* Vietnamese: the school book's atomic mass, a whole number but for chlorine's 35.5 (a mass typed in stays as typed) */
static char const *school_weight(int n)
{
    static char w[8];
    if(n == 17) return "35.5";
    snprintf(w, sizeof w, "%d", (int)(strtod(def_weight(n), NULL) + 0.5));
    return w;
}
static char const *weight_plain(int n)
{
    if(wed && (wed[n - 1].bits & 2)) return wed[n - 1].w;
    return vn_mode() ? school_weight(n) : def_weight(n);
}
/* ... and its valencies (hoá trị), as school teaches them for an element's usual compounds; "" not taught */
static char const *valency(int n)
{
    static char const *const v[104] = {
        "I", "0", "I", "II", "III", "II, IV", "I, II, III, IV, V", "II", "I", "0",                          /* H-Ne */
        "I", "II", "III", "IV", "III, V", "II, IV, VI", "I, III, V, VII", "0", "I", "II",                   /* Na-Ca */
        "III", "II, III, IV", "II, III, IV, V", "II, III, VI", "II, IV, VII", "II, III", "II, III", "II", "I, II", "II",     /* Sc-Zn */
        "III", "II, IV", "III, V", "II, IV, VI", "I, III, V, VII", "0", "I", "II", "III", "IV",             /* Ga-Zr */
        "III, V", "II, III, VI", "IV, VII", "II, III, IV, VI, VIII", "III", "II, IV", "I", "II", "III", "II, IV",   /* Nb-Sn */
        "III, V", "II, IV, VI", "I, III, V, VII", "0", "I", "II", "III", "III, IV", "III, IV", "III",       /* Sb-Nd */
        "III", "II, III", "II, III", "III", "III, IV", "III", "III", "III", "III", "II, III",               /* Pm-Yb */
        "III", "IV", "V", "II, IV, VI", "IV, VII", "IV, VIII", "III, IV", "II, IV", "I, III", "I, II",      /* Lu-Hg */
        "I, III", "II, IV", "III, V", "II, IV", "I", "0", "I", "II", "III", "IV",                          /* Tl-Th */
        "IV, V", "IV, VI", "IV, V", "III, IV", "III", "III", "III, IV", "III", "III", "III",               /* Pa-Fm */
        "III", "II", "III" };                                                                             /* Md-Lr */
    return n >= 1 && n <= 103 ? v[n - 1] : "";
}

static void weight_text(int n, char *out, int size)
{
    snprintf(out, size, bracketed(n) ? "[%s]" : "%s", weight_plain(n));
}

/* V101PHOTO: the details' "Weight :" shows the weight as a number (the table's header
   shows it as typed), measured on the OS: at most 10 characters with the digits cut,
   not rounded (18.998403163: 18.9984031), trailing zeros dropped (72.630: 72.63,
   007.10: 7.1); from 10^10 and under 0.01 a mantissa of 6 characters at most and
   x10 with a two-digit exponent (12345678901: 1.2345x10^10, 0.000012: 1.2x10^-05). */
static void weight_shown(int n, char *out, int size)
{
    double x = strtod(weight_plain(n), NULL);
    char s[48];
    int ex = 0, cut = 10;
    bool sci = x != 0 && (x >= 1e10 || x < 0.01);
    if(x == 0) strcpy(s, "0");
    else if(sci) {
        snprintf(s, sizeof s, "%.14e", x);
        char *e = strchr(s, 'e');
        ex = e ? atoi(e + 1) : 0;
        if(e) *e = 0;
        cut = 6;
    }
    else snprintf(s, sizeof s, "%.12f", x);
    int k = (int)strlen(s);
    if(k > cut) s[k = cut] = 0;
    if(strchr(s, '.')) {
        while(k > 0 && s[k - 1] == '0') s[--k] = 0;
        if(k > 0 && s[k - 1] == '.') s[--k] = 0;
    }
    int o = 0;
    bool br = bracketed(n);
    if(br && o < size - 1) out[o++] = '[';
    for(int i = 0; s[i] && o < size - 1; i++) out[o++] = s[i];
    if(sci && o < size - 10) {
        out[o++] = (char)0xE6; out[o++] = (char)0xFC;           /* x10, then 10 or 10 and a minus (as eval.c) */
        out[o++] = (char)0xE6; out[o++] = (char)(ex < 0 ? 0xFE : 0xFD);
        if(ex < 0) ex = -ex;
        out[o++] = (char)0xE5; out[o++] = (char)(0xC0 + ex / 10 % 10);
        out[o++] = (char)0xE5; out[o++] = (char)(0xC0 + ex % 10);
    }
    if(br && o < size - 1) out[o++] = ']';
    out[o] = 0;
}

//--- The table's layout ------------------------------------------------------------------

#define LSTAR 119
#define ASTAR 120

/* row r (1-7, 8: lanthanoids, 9: actinoids), column c (1-18): the cell's element,
   LSTAR, ASTAR or 0 */
static int code_at(int r, int c)
{
    if(c < 1 || c > 18) return 0;
    if(r == 1) return c == 1 ? 1 : c == 18 ? 2 : 0;
    if(r == 2 || r == 3) { int b = r == 2 ? 2 : 10; return c <= 2 ? b + c : c >= 13 ? b + c - 10 : 0; }
    if(r == 4 || r == 5) return (r == 4 ? 18 : 36) + c;
    if(r == 6 || r == 7) {
        int b = r == 6 ? 54 : 86;
        if(c <= 2) return b + c;
        if(c == 3) return r == 6 ? LSTAR : ASTAR;
        return b + 14 + c;
    }
    if(r == 8 || r == 9) return c >= 4 ? (r == 8 ? 57 : 89) + c - 4 : 0;
    return 0;
}

static void pos_of(int code, int *r, int *c)
{
    for(int i = 1; i <= 9; i++) for(int j = 1; j <= 18; j++)
        if(code_at(i, j) == code) { *r = i; *c = j; return; }
    *r = *c = 1;
}

static int cell_x(int c) { return 22 + 20 * (c - 1); }
static int cell_y(int r) { return r <= 7 ? 39 + 15 * (r - 1) : r == 8 ? 147 : 162; }

/* the cells of rows 1-7 in order (90) */
static int order_ix(int code)
{
    int k = 0;
    for(int i = 1; i <= 7; i++) for(int j = 1; j <= 18; j++) {
        int x = code_at(i, j);
        if(x == code) return k;
        if(x) k++;
    }
    return -1;
}

static int order_at(int ix)
{
    int k = 0;
    for(int i = 1; i <= 7; i++) for(int j = 1; j <= 18; j++) {
        int x = code_at(i, j);
        if(x && k++ == ix) return x;
    }
    return 1;
}

//--- State ---------------------------------------------------------------------------------

static int cur = 1;             /* the cursor's cell */
static int series = -1;         /* the series shown, or -1 */
static int zleft = 1, ztop = 1; /* the zoomed window */
static bool editing, nocursor;
static char editbuf[16];
static int editlen, editpos;

static void ring(int x, int y, int w, int h)
{
    anim_ring(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + h - 1, 2);      /* V200ANIM: it glides */
    drect(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + 1, OS_WHITE);
    drect(FR_X + x, FR_Y + y + h - 2, FR_X + x + w - 1, FR_Y + y + h - 1, OS_WHITE);
    drect(FR_X + x, FR_Y + y, FR_X + x + 1, FR_Y + y + h - 1, OS_WHITE);
    drect(FR_X + x + w - 2, FR_Y + y, FR_X + x + w - 1, FR_Y + y + h - 1, OS_WHITE);
}

static void status(void)
{
    char t[32];
    if(cur == LSTAR || cur == ASTAR) snprintf(t, sizeof t, "[OK]:Jump to %s", cur == LSTAR ? "La" : "Ac");
    else snprintf(t, sizeof t, "[OK]:Detail");
    db_status(t);
}

/* V103THEME: the table's page is black (Casio's): in a theme it is the theme's dark page, nothing
   on it a lit row (theme.h theme_black_page). The bottom strip (+, search, -) stays a bar. */
static void black_page(void)
{
    /* Full Screen: the pictures are the OS's 384 x 216; the frame's extra columns at the right and
       rows at the bottom are the same black page, the bottom strip at the bottom and its right end
       (the ... badge) at the right, as every other screen's bars */
    int dy = FR_H - OS_H, dx = FR_DR;
    if(dy > 0 || dx > 0) {
        for(int r = 215; r >= 192; r--) {
            uint16_t *s = gint_vram + DWIDTH * (FR_Y + r) + FR_X, *d = gint_vram + DWIDTH * (FR_Y + r + dy) + FR_X;
            memmove(d + 300 + dx, s + 300, (OS_W - 300) * sizeof *d);
            memmove(d, s, 300 * sizeof *d);
            for(int x = 300; x < 300 + dx; x++) d[x] = OS_BLACK;
        }
        if(dy > 0) drect(FR_X, FR_Y + 192, FR_X + FR_W - 1, FR_Y + 192 + dy - 1, OS_BLACK);
        if(dx > 0) {
            drect(FR_X + OS_W, FR_Y + 23, FR_X + FR_W - 1, FR_Y + 23, gint_vram[DWIDTH * (FR_Y + 23) + FR_X + OS_W - 1]);
            drect(FR_X + OS_W, FR_Y + 24, FR_X + FR_W - 1, FR_Y + 191 + dy, OS_BLACK);
        }
    }
    theme_black_page(FR_X, FR_Y + 23, FR_X + FR_W - 1, FR_Y + 191 + dy);
}

//--- The table -------------------------------------------------------------------------------

static int const ser_x[6] = { 4, 4, 4, 4, 4, 4 }, ser_y[6] = { 84, 54, 54, 54, 39, 84 };

static void header(void)
{
    char t[24];
    if(cur == LSTAR || cur == ASTAR) {
        char const *s = cur == LSTAR ? "Lant." : "Acti.";
        os_text(FR_X + 75, FR_Y + 43, OSF_MATH, OS_WHITE, s);       /* (not centred: measured) */
        os_text(FR_X + 75, FR_Y + 69, OSF_SMALL, OS_WHITE, cur == LSTAR ? "No.57~71" : "No.89~103");
        return;
    }
    char const *s = sym(cur);
    char sy[5];
    memcpy(sy, s, 4);
    sy[4] = 0;
    os_text(FR_X + 90 - os_text_width(OSF_MATH, sy) / 2, FR_Y + 43, OSF_MATH, OS_WHITE, sy);
    os_text(FR_X + 117, FR_Y + 54, OSF_SMALL, OS_WHITE, LANG_RAW("No."));
    snprintf(t, sizeof t, "%d", cur);
    os_text(FR_X + 134, FR_Y + 49, OSF_MENU, OS_WHITE, t);
    weight_text(cur, t, sizeof t);
    os_text(FR_X + 117 - os_text_width(OSF_SMALL, t) / 2, FR_Y + 69, OSF_SMALL, OS_WHITE, t);
}

static void draw_table(void)
{
    status();
    db_blit(DBI_PTBASE, 0, 23, 0, -1);
    if(series >= 0) db_blit(DBI_SER0 + series, ser_x[series], ser_y[series], 0, -1);
    header();
    int r, c;
    pos_of(cur, &r, &c);
    ring(cell_x(c), cell_y(r), 20, 15);
    black_page();
}

//--- Zoomed ------------------------------------------------------------------------------------

static void draw_zoom(void)
{
    status();
    drect(FR_X, FR_Y + 23, FR_X + at_right(383), FR_Y + 23, OS_WHITE);
    drect(FR_X, FR_Y + 24, FR_X + at_right(383), FR_Y + at_bottom(191), OS_BLACK);
    db_blit_rect(DBI_ZOOM, 0, 24, 0, 0, 48, 24);
    for(int c = 0; c < 7; c++) db_blit_rect(DBI_ZOOM, 48 + 48 * c, 24, 48 + 48 * (zleft - 1 + c), 0, 48, 24);
    for(int r = 0; r < 6; r++) {
        db_blit_rect(DBI_ZOOM, 0, 48 + 24 * r, 0, 24 + 24 * (ztop - 1 + r), 48, 24);
        for(int c = 0; c < 7; c++)
            db_blit_rect(DBI_ZOOM, 48 + 48 * c, 48 + 24 * r, 48 + 48 * (zleft - 1 + c), 24 + 24 * (ztop - 1 + r), 48, 24);
    }
    db_blit(DBI_ZBAR, 0, 192, 0, -1);
    int r, c;
    pos_of(cur, &r, &c);
    ring(48 + 48 * (c - zleft), 48 + 24 * (r - ztop), 48, 24);
    black_page();
}

static void zoom_follow(int c0)
{
    int r, c;
    pos_of(cur, &r, &c);
    if(c < zleft || c > zleft + 6) {
        if(c == c0 + 1 || c == c0 - 1) zleft = c < zleft ? c : c - 6;
        else zleft = c - 1;
    }
    if(zleft < 1) zleft = 1;
    if(zleft > 12) zleft = 12;
    if(r < ztop) ztop = r;
    if(r > ztop + 5) ztop = r - 5;
}

static int lanscr;                  /* 1: Lanthanoids, 2: Actinoids */

static void draw_lan(void)
{
    status();
    db_blit(lanscr == 2 ? DBI_ACT : DBI_LAN, 0, 23, 0, -1);
    db_blit(DBI_ZBAR, 0, 192, 0, -1);
    int i = cur - (lanscr == 2 ? 89 : 57);
    ring(72 + 48 * (i % 5), 85 + 24 * (i / 5), 48, 24);
    black_page();
}

static void (*view)(void) = draw_table;

//--- Details -------------------------------------------------------------------------------

/* Casio text (configuration: E5 C0-C9 are superscript digits) */
static void ctext(int x, int y, uint8_t const *s, int max)
{
    char t[40];
    int n = 0;
    while(n < max && s[n] && n < (int)sizeof t - 1) { t[n] = (char)s[n]; n++; }
    t[n] = 0;
    os_text(FR_X + x, FR_Y + y, OSF_MENU, OS_BLACK, t);
}

/* The element's photo, from the OS (see the top of this file): inflated once into the
   heap while the details are open (detail() frees it); white if it cannot be. */
static uint8_t *photo;
static int16_t photo_n;                 /* the element in photo; -n: n could not be read */

static void draw_photo(int n)
{
    if(photo_n != n && photo_n != -n) {
        photo_n = (int16_t)-n;
        uint8_t const *r = photos ? photo_rec(be32(photos + 4 * (n - 1))) : NULL;
        if(!r) return;
        if(!photo) photo = malloc(PHOTO_B);
        if(!photo) { photo_n = 0; return; }
        if(zinflate(photo, PHOTO_B, os_at(be32(r + 12)), (int)be32(r + 8)) != PHOTO_B) return;
        photo_n = (int16_t)n;
    }
    if(photo_n != n) return;
    int x0 = FR_X + at_right(192), y0 = FR_Y + 24;
    for(int y = 0; y < PHOTO_H; y++) {
        uint16_t *d = gint_vram + DWIDTH * (y0 + y) + x0;
        uint8_t const *s = photo + 2 * PHOTO_W * y;
        for(int x = 0; x < PHOTO_W; x++, s += 2) d[x] = (uint16_t)(s[0] << 8 | s[1]);
    }
    /* a theme leaves the photo in its own colours (mapped, its dark parts were taken for lit
       rows), dimmed behind a popup */
    theme_raw_rect(x0, y0, x0 + PHOTO_W - 1, y0 + PHOTO_H - 1);
}

static void draw_detail(void)
{
    os_clear();
    db_status(NULL);
    draw_photo(cur);
    char t[48];
    int f = flags(cur), y = 26;
    char sy[5];
    memcpy(sy, sym(cur), 4);
    sy[4] = 0;
    snprintf(t, sizeof t, "%d %s", cur, sy);
    os_text_raw(FR_X + 0, FR_Y + y, OSF_MENU, OS_BLACK, t);         /* ("102 No" is nobelium) */
    snprintf(t, sizeof t, bracketed(cur) ? "%s*" : "%s", TR(ename(cur)));
    os_text_raw(FR_X + 0, FR_Y + y + 19, OSF_MENU, OS_BLACK, t);
    char const *kind = (f >> 8) & 0x01 ? "Non-Metal" : (f & 0x02) ? "Metal/Trans Ele" : "Metal";
    os_text(FR_X + 12, FR_Y + y + 38, OSF_MENU, OS_BLACK, kind);
    static uint8_t const sbit[5] = { 0x10, 0x20, 0x04, 0x40, 0x80 };
    static char const *const sname[5] = { "Alkali Metal", "Alkaline Earth", "Halogen", "Noble Gas", LANG_ID(3092, "Rare Earth") };
    for(int i = 0; i < 5; i++) if(f & sbit[i]) { os_text(FR_X + 12, FR_Y + y + 57, OSF_MENU, OS_BLACK, sname[i]); break; }
    if(vn_mode() && *valency(cur)) {        /* (on the series' line: after its name, where there is one) */
        char hv[48];
        snprintf(hv, sizeof hv, "%s %s", VN_VALENCY, valency(cur));
        int x = 12;
        for(int i = 0; i < 5; i++) if(f & sbit[i]) { x += os_text_width(OSF_MENU, sname[i]) + 12; break; }
        os_text_raw(FR_X + x, FR_Y + y + 57, OSF_MENU, OS_BLACK, hv);
    }
    ctext(0, y + 76, config(cur), 30);
    /* V200LANG: the OS has two lines to an element, in their order */
    char const *line[2];
    for(int i = 0; i < 2; i++) line[i] = lang_cur && lang_cur < LANG_OS_COUNT ? lang_after(caption(1, 0), 2 * (cur - 1) + i) : NULL;
    if(lang_cur >= LANG_OS_COUNT) {          /* a language the OS doesn't have (Vietnamese): its own table's "(element 1)", two lines at most */
        static char own[96];
        char key[20], *cut;
        snprintf(key, sizeof key, "(element %d)", cur);
        char const *w = lang_own(key, lang_cur);
        if(w) {
            snprintf(own, sizeof own, "%s", w);
            if((cut = strchr(own, '\n'))) *cut++ = 0;
            line[0] = own;
            line[1] = cut ? cut : "";
        }
    }
    if(line[0]) os_text_raw(FR_X + 0, FR_Y + y + 96, OSF_MENU, OS_BLACK, line[0]);
    else os_text(FR_X + 0, FR_Y + y + 96, OSF_MENU, OS_BLACK, caption(cur, 0));      /* (a pixel lower: measured) */
    if(line[1]) os_text_raw(FR_X + 0, FR_Y + y + 115, OSF_MENU, OS_BLACK, line[1]);
    else os_text(FR_X + 0, FR_Y + y + 115, OSF_MENU, OS_BLACK, caption(cur, 1));
    /* the weight's bar */
    int by = 168;
    char lab[24];                       /* V200LANG: the colon in its column, as in English */
    int n = snprintf(lab, sizeof lab, "%s", lang_cur ? TR(LANG_ID(3101, "Weight")) : "Weight ");
    if(n > 16) n = 16;
    while(n && lab[n - 1] == ' ') n--;
    do lab[n++] = ' '; while(n < 7);
    lab[lang_cur && n > 7 && lab[6] != ' ' ? 7 : n] = 0;
    if(editing) {
        snprintf(t, sizeof t, "%s:", lab);
        os_text_raw(FR_X + 0, FR_Y + by, OSF_MATH, OS_BLACK, t);
        int x = FR_X + os_text_raw_width(OSF_MATH, t);
        memcpy(t, editbuf, editlen);
        t[editlen] = 0;
        os_text(x, FR_Y + by, OSF_MATH, OS_BLACK, t);
        t[editpos] = 0;
        int cx = x + os_text_width(OSF_MATH, t);
        if(!nocursor) drect(cx, FR_Y + by, cx + 2, FR_Y + by + 21, OS_BLACK);
        return;
    }
    drect(FR_X, FR_Y + by, FR_X + at_right(377), FR_Y + by + 23, OS_BLACK);
    char w[24];
    weight_shown(cur, w, sizeof w);
    snprintf(t, sizeof t, "%s:%s", lab, w);
    os_text_raw(FR_X + 0, FR_Y + by, OSF_MATH, OS_WHITE, t);
    db_badge_at(at_right(360), by + 3);
}

static int digit_of(int k)
{
    static int const dk[11] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_DOT };
    for(int i = 0; i < 11; i++) if(k == dk[i]) return i < 10 ? '0' + i : '.';
    return 0;
}

/* first: the key that began it, typed in place of the weight; -1: the weight as it is, from its start */
static void detail_edit(int first)
{
    char const *w = weight_plain(cur);
    editlen = (int)strlen(w);
    if(editlen > 12) editlen = 12;
    memcpy(editbuf, w, editlen);
    editpos = 0;
    editing = true;
    if(first >= 0) editlen = 0;
    key_wait_release();
    while(1) {
        int k = first;
        if(k < 0) {
            draw_detail();
            dupdate();
            k = key_wait();
        }
        first = -1;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_OK || k == K_EXE) {
            char t[16];
            memcpy(t, editbuf, editlen);
            t[editlen] = 0;
            char *e;
            strtod(t, &e);
            if(!editlen || *e || (t[0] == '.' && !t[1])) {
                nocursor = true;
                popup_message("Syntax ERROR", NULL, draw_detail);
                nocursor = false;
                if(editlen) editpos = (int)(e - t);       /* V110AUDITMATHS (measured): the cursor where the reading stopped */
                continue;
            }
            wed_t *d = weds();
            if(d) { memcpy(d[cur - 1].w, t, editlen + 1); d[cur - 1].bits |= 2; db_changed(); }
            break;
        }
        if(k == K_LEFT && editpos > 0) editpos--;
        else if(k == K_RIGHT && editpos < editlen) editpos++;
        else if(k == K_DEL && editpos > 0) { memmove(editbuf + editpos - 1, editbuf + editpos, editlen - editpos); editlen--; editpos--; }
        else if(k == K_AC) editlen = editpos = 0;
        else {
            int d = digit_of(k);
            if(d && editlen < 12) {
                memmove(editbuf + editpos + 1, editbuf + editpos, editlen - editpos);
                editbuf[editpos++] = (char)d;
                editlen++;
            }
        }
    }
    editing = false;
    key_wait_release();
}

static int menu(char const *t, char const *const *items, int n, unsigned chev, void (*behind)(void))
{
    popitem_t it[6];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ items[i], NULL, (chev >> i) & 1 ? POP_CHEVRON : 0 };
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list(t, it, n, 0, behind);
    popup_whole_frame = whole;
    return r;
}

/* the details screen: false back to the table, true HOME */
static bool detail_keys(void);
static bool in_detail;                  /* V110AUDITMATHS: HOME left it here (db_resume) */
static bool detail(void)
{
    bool home = in_detail = detail_keys();
    free(photo);
    photo = NULL;
    photo_n = 0;
    return home;
}

static bool detail_keys(void)
{
    key_wait_release();
    while(1) {
        draw_detail();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        /* V110AUDITMATHS (measured): OK and EXE go back too; a digit is typed straight onto the weight, RIGHT edits it */
        if(k == K_BACK || k == K_OK || k == K_EXE) return false;
        if(digit_of(k)) detail_edit(k);
        else if(k == K_RIGHT) detail_edit(-1);
        if(k == K_TOOLS) {
            static char const *const t[4] = { "Edit", "Store", "Initialize", "1\xe6\x94[1]" };
            int r = menu("Tools", t, 4, 0, draw_detail);
            wed_t *d = weds();
            if(r == 0) detail_edit(-1);
            if(r == 1) {
                char c = db_ask_letter(draw_detail);
                char w[16];
                snprintf(w, sizeof w, "%s", weight_plain(cur));
                if(c) vars_set_alpha_d(c - 'A', strtod(w, NULL));
            }
            if(r == 2 && d) { d[cur - 1].bits = 0; db_changed(); }
            if(r == 3 && d) { d[cur - 1].bits ^= 1; db_changed(); }
            key_wait_release();
        }
    }
}

//--- Dialogs ---------------------------------------------------------------------------------

/* V200LANG: the dialogs' pictures have English words: the language's over them */
static void dialog_words(int kind)
{
    static char const *const title[3] = { LANG_ID(3076, "Search"), LANG_ID(3076, "Search"), LANG_ID(3073, "Store in Spreadsheet") };
    static char const *const row[3] = { LANG_ID(3079, "Atomic No."), LANG_ID(3080, "Weight"), LANG_ID(2396, "Spreadsheet Name") };
    if(!lang_cur) return;
    lang_word(FR_X + 48, FR_Y + 67, -1, OSF_MENU, title[kind], OS_WHITE, OS_BLACK);
    char t[48];
    snprintf(t, sizeof t, "%s:", TR(row[kind]));
    drect(FR_X + 48, FR_Y + 115, FR_X + 215, FR_Y + 133, OS_WHITE);
    os_text_raw(FR_X + 48, FR_Y + 115, OSF_MENU, OS_BLACK, t);
}

/* Search's Atomic No. (0) and Weight (1), Store's name (2): the OS's dialog (its
   picture), the text in the maths font with the cursor after it */
static bool dlg_input(int kind, char *buf, int max)
{
    static int const img[3] = { DBI_DSNO, DBI_DSW, DBI_DSST };
    int n = 0;
    buf[0] = 0;
    bool ok = false, alpha = kind == 2;
    key_wait_release();
    if(alpha) os_mod_own = true;
    while(1) {
        view();
        popup_dim();
        if(alpha) dsubimage(FR_X + 16, FR_Y, &img_mod_alock, 0, 0, 23, 23, DIMAGE_NONE);
        db_panel(img[kind], 26, 52);
        dialog_words(kind);
        int w = os_text_width(OSF_MATH, buf);
        int x = kind == 0 ? 270 : kind == 1 ? 108 : 180;
        os_text(OS_X + x, OS_Y + 144, OSF_MATH, OS_BLACK, buf);
        drect(OS_X + x + w, OS_Y + 144, OS_X + x + w + 2, OS_Y + 165, OS_BLACK);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_HOME) break;
        if((k == K_OK || k == K_EXE) && n) { ok = true; break; }
        if(k == K_DEL && n) buf[--n] = 0;
        else if(k == K_AC) buf[n = 0] = 0;
        else if(n < max) {
            char c = 0;
            static int const dk[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
            if(alpha) c = db_letter_of(k);
            else {
                for(int i = 0; i < 10; i++) if(k == dk[i]) c = (char)('0' + i);
                if(kind == 1 && k == K_DOT) c = '.';
            }
            if(c) { buf[n++] = c; buf[n] = 0; os_typed(); }
        }
    }
    os_mod_own = false;
    key_wait_release();
    return ok;
}

/* "Not Found" / (1) OK over the search's dialog, dimmed (the OS's picture) */
static void not_found(int kind)
{
    view();
    popup_dim();
    db_panel(kind ? DBI_DSW : DBI_DSNO, 26, 52);
    dialog_words(kind);
    popup_dim();
    db_panel(DBI_DNF, 26, 60);
    if(lang_cur) {
        lang_word(FR_X + 43, FR_Y + 75, -1, OSF_MENU, LANG_ID(3081, "Not Found"), OS_WHITE, OS_BLACK);
        lang_word(FR_X + 67, FR_Y + 137, -1, OSF_MENU, "OK", OS_BLACK, OS_WHITE);
    }
    dupdate();
    key_wait_release();
    while(1) {
        int k = key_wait();
        if(k == K_OK || k == K_EXE || k == K_1 || k == K_BACK || k == K_AC || k == K_HOME) break;
    }
    key_wait_release();
}

//--- Search lists -----------------------------------------------------------------------------

/* (V110MYTHEME: the ring all 26 share, and each letter in it, rows 6 to 17: 1.6 KB less than 26 whole badges) */
#define LB_Y 6
#define LB_H 12
#define LB_SH 6
static uint32_t const badge_ring[22] = { 0x000000, 0x000000, 0x003f00, 0x00c0c0, 0x010020, 0x020010, 0x040008, 0x080004, 0x080004, 0x100002, 0x100002, 0x100002, 0x100002, 0x100002, 0x100002, 0x080004, 0x080004, 0x040008, 0x020010, 0x010020, 0x00c0c0, 0x003f00 };
static uint16_t const badge_letter[26][LB_H] = {
    { 0x0030, 0x0030, 0x0078, 0x0078, 0x00cc, 0x00cc, 0x00cc, 0x01fe, 0x01fe, 0x0186, 0x0186, 0x0186 }, /* A */
    { 0x01fc, 0x01fe, 0x0186, 0x0186, 0x0186, 0x01fc, 0x01fc, 0x0186, 0x0186, 0x0186, 0x01fe, 0x01fc }, /* B */
    { 0x007c, 0x00fe, 0x01c6, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x01c6, 0x00fe, 0x007c }, /* C */
    { 0x01f8, 0x01fc, 0x018e, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x018e, 0x01fc, 0x01f8 }, /* D */
    { 0x01fe, 0x01fe, 0x0180, 0x0180, 0x0180, 0x01fc, 0x01fc, 0x0180, 0x0180, 0x0180, 0x01fe, 0x01fe }, /* E */
    { 0x01fe, 0x01fe, 0x0180, 0x0180, 0x0180, 0x01fc, 0x01fc, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180 }, /* F */
    { 0x007c, 0x00fe, 0x01c6, 0x0180, 0x0180, 0x019e, 0x019e, 0x0186, 0x0186, 0x01c6, 0x00fe, 0x007c }, /* G */
    { 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x01fe, 0x01fe, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186 }, /* H */
    { 0x00fc, 0x00fc, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x00fc, 0x00fc }, /* I */
    { 0x000c, 0x000c, 0x000c, 0x000c, 0x000c, 0x000c, 0x000c, 0x000c, 0x000c, 0x019c, 0x01f8, 0x00f0 }, /* J (V200LANG: "Jodium") */
    { 0x0186, 0x018e, 0x018c, 0x019c, 0x01b8, 0x01f0, 0x01f8, 0x01dc, 0x018c, 0x018e, 0x0186, 0x0186 }, /* K */
    { 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x01fe, 0x01fe }, /* L */
    { 0x0303, 0x0303, 0x0387, 0x0387, 0x03cf, 0x03ff, 0x037b, 0x037b, 0x0333, 0x0333, 0x0333, 0x0303 }, /* M */
    { 0x0186, 0x01c6, 0x01c6, 0x01e6, 0x01e6, 0x01b6, 0x01b6, 0x019e, 0x019e, 0x018e, 0x018e, 0x0186 }, /* N */
    { 0x00fc, 0x01fe, 0x0387, 0x0303, 0x0303, 0x0303, 0x0303, 0x0303, 0x0303, 0x0387, 0x01fe, 0x00fc }, /* O */
    { 0x01fc, 0x01fe, 0x0187, 0x0183, 0x0183, 0x0187, 0x01fe, 0x01fc, 0x0180, 0x0180, 0x0180, 0x0180 }, /* P */
    { 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 }, /* Q */
    { 0x01fc, 0x01fe, 0x0187, 0x0183, 0x0183, 0x0187, 0x01fe, 0x01fc, 0x0186, 0x0186, 0x0183, 0x0183 }, /* R */
    { 0x007c, 0x00fe, 0x01c6, 0x0180, 0x01c0, 0x01fc, 0x00fe, 0x000e, 0x0006, 0x018e, 0x01fc, 0x00f8 }, /* S */
    { 0x01fe, 0x01fe, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030 }, /* T */
    { 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x0186, 0x01fe, 0x00fc }, /* U */
    { 0x0186, 0x0186, 0x0186, 0x00cc, 0x00cc, 0x00cc, 0x0078, 0x0078, 0x0078, 0x0030, 0x0030, 0x0030 }, /* V */
    { 0x0303, 0x0333, 0x0333, 0x037b, 0x037b, 0x037b, 0x03cf, 0x03cf, 0x01ce, 0x0186, 0x0186, 0x0186 }, /* W */
    { 0x0186, 0x0186, 0x00cc, 0x00cc, 0x0078, 0x0078, 0x0078, 0x0078, 0x00cc, 0x00cc, 0x0186, 0x0186 }, /* X */
    { 0x0186, 0x0186, 0x0186, 0x00cc, 0x00cc, 0x0078, 0x0078, 0x0030, 0x0030, 0x0030, 0x0030, 0x0030 }, /* Y */
    { 0x01fe, 0x01fe, 0x000e, 0x001c, 0x0018, 0x0038, 0x0070, 0x0060, 0x00e0, 0x01c0, 0x01fe, 0x01fe }, /* Z */
};
static uint32_t badge_row(int l, int r)
{
    return (badge_letter[l][0] ? badge_ring[r] : 0) | (r >= LB_Y && r < LB_Y + LB_H ? (uint32_t)badge_letter[l][r - LB_Y] << LB_SH : 0);     /* (no name starts with one of the blank ones) */
}

static uint8_t *sorted;         /* 118 elements in A-Z order of name (0) or symbol (1) */
static char (*keys)[20];        /* V200LANG: element n's name (n - 1) in the language, small letters without accents, or its symbol */

static void sort_list(int by)
{
    if(!sorted) sorted = malloc(118);
    if(!keys) keys = malloc(118 * sizeof *keys);
    if(!sorted || !keys) return;
    for(int i = 0; i < 118; i++) {
        sorted[i] = (uint8_t)(i + 1);
        char sy[5] = { 0 };             /* (V200CRASH: 4 characters with spaces after and no end of its own) */
        if(by) { memcpy(sy, sym(i + 1), 4); for(int k = 0; k < 4; k++) if(sy[k] == ' ') sy[k] = 0; }
        lang_fold(keys[i], sizeof *keys, by ? sy : TR(ename(i + 1)));
    }
    for(int i = 1; i < 118; i++)        /* insertion sort: 118 items */
        for(int j = i; j > 0 && strcmp(keys[sorted[j - 1] - 1], keys[sorted[j] - 1]) > 0; j--) {
            uint8_t t = sorted[j]; sorted[j] = sorted[j - 1]; sorted[j - 1] = t;
        }
}

static int search_list(int by)
{
    sort_list(by);
    if(!sorted || !keys || !recs || !strs) return 0;
    /* (on the heap: the giac build's static RAM is full) */
    char (*labels)[16] = malloc(118 * sizeof *labels);
    popitem_t *it = malloc(118 * sizeof *it);
    if(!it || !labels) { free(it); free(labels); return 0; }
    for(int i = 0; i < 118; i++) {
        if(by) {
            char sy[5] = { 0 };
            memcpy(sy, sym(sorted[i]), 4);
            snprintf(labels[i], sizeof *labels, LANG_RAW("") "%s", sy);
        }
        else snprintf(labels[i], sizeof *labels, "%s", ename(sorted[i]));
        it[i] = (popitem_t){ labels[i], NULL, 0 };
    }
    char const *title = by ? "Tools > Search > Symbol" : "Tools > Search > Name";
    int sel = 0, top = 0, picked = 0;
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    key_wait_release();
    while(1) {
        if(sel < top) top = sel;
        if(sel >= top + 5) top = sel - 4;
        popup_draw_top(title, it, 118, sel, top, view);
        /* the badges: the first of each letter's, circled (not 1-9, 0, A-E) */
        for(int k = 0; k < 5; k++) {
            int i = top + k, y = 72 + 25 * k;
            bool lit = i == sel;
            drect(OS_X + 40, OS_Y + y - 2, OS_X + 63, OS_Y + y + 19, lit ? OS_BLACK : OS_WHITE);
            char l = keys[sorted[i] - 1][0] - 32;
            if(l < 'A' || l > 'Z' || (i > 0 && keys[sorted[i - 1] - 1][0] - 32 == l)) continue;
            for(int r = 0; r < 22; r++) for(int b = 0; b < 24; b++)
                if(badge_row(l - 'A', r) >> (23 - b) & 1)
                    gint_vram[DWIDTH * (OS_Y + y - 2 + r) + OS_X + 40 + b] = lit ? OS_WHITE : OS_BLACK;
        }
        dupdate();
        int k = key_wait();
        if(k == K_UP) sel = list_step(k, sel, 118);
        else if(k == K_DOWN) sel = list_step(k, sel, 118);
        else if(k == K_PGUP || k == K_PGDOWN) sel = list_page(k, sel, top, 5, 118);
        else if(k == K_OK || k == K_EXE || k == K_RIGHT) { picked = sorted[sel]; break; }
        else if(k == K_BACK || k == K_LEFT || k == K_AC || k == K_TOOLS) break;
        else {
            char l = db_letter_of(k);
            for(int i = 0; l && i < 118; i++) if(keys[sorted[i] - 1][0] - 32 == l) {
                sel = i;
                top = i > 113 ? 113 : i;
                break;
            }
        }
    }
    popup_whole_frame = whole;
    free(it);
    free(labels);
    key_wait_release();
    return picked;
}

//--- Tools -----------------------------------------------------------------------------------------

static void store_csv(char const *name)
{
    /* \<name>.csv: number, symbol, configuration (superscripts as UTF-8), weight */
    char *b = malloc(118 * 64);
    if(!b) return;
    int o = 0;
    for(int n = 1; n <= 118; n++) {
        char sy[5];
        memcpy(sy, sym(n), 4);
        sy[4] = 0;
        o += snprintf(b + o, 64, "%d,%s,", n, sy);
        uint8_t const *c = config(n);
        for(int i = 0; i < 30 && c[i]; i++) {
            if(c[i] == 0xe5 && i + 1 < 30 && c[i + 1] >= 0xc0 && c[i + 1] <= 0xc9) {
                static char const *const sup[10] = { "⁰", "¹", "²", "³", "⁴", "⁵",
                                                     "⁶", "⁷", "⁸", "⁹" };
                char const *u = sup[c[++i] - 0xc0];
                while(*u) b[o++] = *u++;
            }
            else b[o++] = (char)c[i];
        }
        o += snprintf(b + o, 24, ",%s\r\n", weight_plain(n));
    }
    char path[24];
    snprintf(path, sizeof path, "%s.csv", name);
    if(file_write_exact(path, b, o)) popup_message("Memory ERROR", NULL, view);
    free(b);
}

static void jump_to(int n)
{
    if(n >= 1 && n <= 118) cur = n;
}

static void tools(void)
{
    static char const *const t[5] = { "Series", "Clear", "Store", "Initialize Weight", "Search" };
    int r = menu("Tools", t, 5, 1 | 16, view);
    if(r == 0) {
        static char const *const s[6] = { "Transition", "Alkali Metals", "Alkaline Earth Metal", "Halogens",
                                          "Noble Gases", "Rare Earth" };
        int k = menu("Tools > Series", s, 6, 0, view);
        if(k >= 0) series = k;
    }
    if(r == 1) series = -1;
    if(r == 2) {
        char name[9];
        if(dlg_input(2, name, 8)) store_csv(name);
    }
    if(r == 3) {
        static char const *const ok[2] = { "OK", "Cancel" };
        popup_ask_framed = true;
        int a = popup_ask("Init All Atomic\n     Weight Data?", ok, 2, view);
        popup_ask_framed = false;
        if(a == 0 && wed) { memset(wed, 0, 118 * sizeof *wed); db_changed(); }
    }
    if(r == 4) {
        static char const *const s[4] = { "Name", "Symbol", "Atomic No.", "Weight" };
        int k = menu("Tools > Search", s, 4, 1 | 2, view);
        if(k == 0 || k == 1) jump_to(search_list(k));
        if(k == 2) {
            char b[4];
            if(dlg_input(0, b, 3)) { int n = atoi(b); if(n >= 1 && n <= 118) cur = n; else not_found(0); }
        }
        if(k == 3) {
            char b[13];
            if(dlg_input(1, b, 12)) {
                double x = strtod(b, NULL), best = 0;
                int bn = 0;
                for(int n = 1; n <= 118; n++) {
                    double v = strtod(weight_plain(n), NULL);
                    if(v >= x && (!bn || v < best)) { best = v; bn = n; }
                }
                if(bn) cur = bn; else not_found(1);
            }
        }
    }
    key_wait_release();
}

//--- The app's loop ------------------------------------------------------------------------------

static void move_main(int k)
{
    int r, c;
    pos_of(cur, &r, &c);
    if(k == K_PGUP || k == K_PGDOWN) cur = k == K_PGUP ? 1 : 118;       /* V110AUDITUI: the first, the last (as the OS) */
    if(k == K_RIGHT) {
        if(r <= 7) cur = order_at((order_ix(cur) + 1) % 90);
        else cur = c < 18 ? code_at(r, c + 1) : r == 8 ? 72 : 104;
    }
    if(k == K_LEFT) {
        if(r <= 7) cur = order_at((order_ix(cur) + 89) % 90);
        else cur = c > 4 ? code_at(r, c - 1) : r == 8 ? 56 : 88;
    }
    if(k == K_UP || k == K_DOWN) {
        int d = k == K_DOWN ? 1 : -1;
        for(int i = 1; i <= 9; i++) {
            int rr = (r - 1 + d * i + 90) % 9 + 1;
            if(code_at(rr, c)) { cur = code_at(rr, c); break; }
        }
    }
}

static void move_zoom(int k)
{
    int r, c;
    pos_of(cur, &r, &c);
    int ix = order_ix(cur);
    if(k == K_RIGHT && ix < 89) cur = order_at(ix + 1);
    if(k == K_LEFT && ix > 0) cur = order_at(ix - 1);
    if(k == K_PGUP || k == K_PGDOWN) cur = k == K_PGUP ? 1 : 118;
    if(k == K_UP || k == K_DOWN) {
        int d = k == K_DOWN ? 1 : -1;
        for(int rr = r + d; rr >= 1 && rr <= 7; rr += d)
            if(code_at(rr, c)) { cur = code_at(rr, c); break; }
    }
    zoom_follow(c);
}

static void zoom_in(void)
{
    int r, c;
    pos_of(cur, &r, &c);
    if(r >= 8) { lanscr = r - 7; view = draw_lan; return; }
    zleft = c - 3;
    if(zleft < 1) zleft = 1;
    if(zleft > 12) zleft = 12;
    ztop = r > 6 ? 2 : 1;
    view = draw_zoom;
}

/* V110SEARCH: the elements for HOME's search (the OS's own names and symbols), and one element's page */
int hs_elements(void) { find_data(); return strs && recs ? 118 : 0; }
char const *hs_elem_name(int n) { find_data(); return strs && n >= 1 && n <= 118 ? ename(n) : ""; }
char const *hs_elem_sym(int n) { find_data(); return recs && n >= 1 && n <= 118 ? sym(n) : ""; }
static int open_n;                          /* the element's page db_table_run opens (BACK leaves) */
bool db_elem_open(int n) { open_n = n; return db_table_run(); }

bool db_table_run(void)
{
    int n = open_n;
    open_n = 0;
    db_load();
    find_data();
    bool home = false, resume = db_resume && !n;
    db_resume = false;
    if(!resume) {
        view = draw_table;
        cur = 1;                /* V110AUDITMATHS (measured): it opens on H each time, but after HOME where it was */
    }
    key_wait_release();
    if(resume && in_detail) home = detail();
    if(n >= 1 && n <= 118 && strs && recs) { cur = n; home = detail(); }     /* V110SEARCH */
    while(!n && !home) {
        view();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(view == draw_table) {
            if(k == K_BACK) break;
            if(k == K_PLUS || k == K_PREVTAB) zoom_in();
            else if(k == K_TOOLS) tools();
            else if(k == K_OK || k == K_EXE) {
                if(cur == LSTAR) cur = 57;
                else if(cur == ASTAR) cur = 89;
                else if(detail()) { home = true; break; }
            }
            else move_main(k);
        }
        else if(view == draw_zoom) {
            if(k == K_MINUS || k == K_NEXTTAB || k == K_BACK) view = draw_table;
            else if(k == K_OK || k == K_EXE) {
                if(cur == LSTAR || cur == ASTAR) { lanscr = cur == LSTAR ? 1 : 2; cur = lanscr == 1 ? 57 : 89; view = draw_lan; }
                else if(detail()) { home = true; break; }
            }
            else move_zoom(k);
        }
        else {
            int b = lanscr == 2 ? 89 : 57, i = cur - b;
            if(k == K_MINUS || k == K_NEXTTAB) view = draw_table;
            else if(k == K_BACK) { cur = lanscr == 2 ? ASTAR : LSTAR; zoom_in(); }
            else if(k == K_OK || k == K_EXE) { if(detail()) { home = true; break; } }
            else if(k == K_RIGHT && i < 14) cur++;
            else if(k == K_LEFT && i > 0) cur--;
            else if(k == K_DOWN && i + 5 <= 14) cur += 5;
            else if(k == K_UP && i >= 5) cur -= 5;
            else if(k == K_PGUP || k == K_PGDOWN) cur = k == K_PGUP ? b : b + 14;
        }
    }
    free(sorted);
    free(keys);
    sorted = NULL;
    keys = NULL;
    return home;
}
