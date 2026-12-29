/* CG100+ (V1APPS2): the Memory app (HOME's I), as OS 02.20 draws it.

   Two tabs (PREVTAB / NEXTTAB), measured on the fx-CG100 emulator with Casio's
   own OS 02.20 (tests/v1apps2_ref):
   - Main Memory: the status bar says "N Bytes Free" (61440 on a reset
     calculator, less every group but ALPHA MEM and SETUP); "Main Memory" in
     blue at y 24; a row of 24 px for each group, by name: an icon at x 0, the
     name at x 36, ':' at x 252, the size to x 360, a chevron at x 356 on a
     group that holds items (LISTFILE, MAT_VCT; OK opens it, BACK leaves it);
     the lit row is a black bar with the "..." badge at x 356. Six rows show;
     the list scrolls a row at a time. Sizes as the OS gives them: ALPHA MEM
     696 and SETUP 200 always, LIST n 36 + 12 per element (LISTFILE k: its
     lists), MAT X 36 + 12 per element, and the apps' own groups once the app
     has been used (Calculate: SYSTEM 44 + its history, Distribution: DIST
     744, Graph&Table: TABLE 56 and Y=DATA 40, Num Ineq: NUMINEQ 72 when a
     degree is chosen, Recursion: RECURSION 236, a Statistics calculation:
     STAT 1164 and Y=DATA 152).
     Tools: Backup > (Save Backup Data, Load Backup Data), Save As, Delete.
     Delete asks "Delete?" (OK / Cancel) and the item goes for good: ALPHA
     MEM's letters are 0 again, SETUP is the reset setup, a list or matrix is
     emptied, SYSTEM empties Calculate's history.
   - Storage Memory: "N KBytes Free"; "SMEM" (in a folder, its path after it);
     folders first, then the files by name whatever the case; a file's icon by
     its kind, its size after ':'; "No Data" when there is nothing. Tools: Load,
     Folder > (Make Folder, Rename Folder), Detail, Delete (only Folder > Make
     Folder when empty). Delete asks "Delete?"; a folder goes with what is in
     it. Detail shows the file's name, its kind and "<Size(Byte):N"; UP and
     DOWN go through the folder's files (arrows say there are more); BACK
     returns to the list on that file. Load takes only .g4m files ("Invalid
     Type" for any other).
   Storage is counted in clusters of 4 KB (a file rounds up, a folder takes
   one, measured), from the 13800 KBytes the reset calculator showed.
   V200KINFIX: with the + on, Storage Memory is explorer.c's (files opened, edited, copied, moved);
   what is here is Casio's, for the + off. */
#include "parts.h"
#include "os.h"
#include "osfont.h"
#include "apps.h"
#include "vars.h"
#include "settings.h"
#include "theme.h"
#include "memory.h"
#include "memview.h"
#include "explorer.h"
#include "lock.h"
#include "csvio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_mem_status, img_mem_tabs_main, img_mem_tabs_smem, img_mem_icons;
int calc_mem_size(void);
void calc_mem_delete(void);

#define VIS        6
#define MAIN_BYTES 61440                /* a reset calculator's "61440 Bytes Free" */
#define SMEM_BYTES (13800u * 1024u)     /* and its "13800 KBytes Free" */
#define CLUSTER    4096u
#define SMAX       200                  /* entries listed in a folder */
#define DEPTH      3                    /* folders in folders (lib/files.c's limit) */

//--- Art: the OS's own pictures (assets/mem_icons.png, 36 x 24 cells) ---------------

enum { IC_GENERIC, IC_PIC, IC_ECON, IC_CSV, IC_G4M, IC_FOLDER };
enum { CELL_BADGE = 12, CELL_CHEVRON, CELL_LEFT, CELL_UP, CELL_DOWN };

static void cell(int k, int x, int y, int w)
{
    dsubimage(FR_X + x, FR_Y + y, &img_mem_icons, 0, 24 * k, w, 24, DIMAGE_NONE);
}
static void icon(int kind, int y, bool lit) { cell(2 * kind + lit, 0, y, 36); }

/* "61440 Bytes Free" from x 47; measured: "7598080 Bytes Free" from x 39 (4 px further
   left for each digit past five) */
static void status(char const *text)
{
    int digits = 0;
    while(text[digits] >= '0' && text[digits] <= '9') digits++;
    os_status(&img_mem_status);
    os_text(FR_X + 47 - 4 * (digits - 5), FR_Y + 3, OSF_MENU, OS_WHITE, text);
}

/* a size as the lists show it (measured: 9999 is "9999", 10000 "9K", 1048575 "1023K",
   1048576 "1M": whole units, cut) */
static void size_text(uint32_t n, char *out)
{
    if(n < 10000) snprintf(out, 16, "%u", (unsigned)n);
    else if(n < 1048576) snprintf(out, 16, "%uK", (unsigned)(n >> 10));
    else snprintf(out, 16, "%uM", (unsigned)(n >> 20));
}

/* a list row: name at x 36; ':' and the size when size >= 0; the badge when lit,
   else a chevron for a folder */
static bool row_sb;         /* V101FIX: the list has its scrollbar (the bar stops short of it) */
static void row(int y, int kind, char const *name, int size, bool folder, bool lit)
{
    uint16_t fg = lit ? OS_WHITE : OS_BLACK;
    if(lit) {
        drect(FR_X, FR_Y + y, FR_X + list_end(row_sb), FR_Y + y + 23, OS_BLACK);
        theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(row_sb), FR_Y + y + 23);
    }
    icon(kind, y, lit);
    if(lit) cell(CELL_BADGE, at_right(356), y, 24);       /* (the size's last column over it: measured) */
    else if(folder) cell(CELL_CHEVRON, at_right(356), y, 24);
    os_text_raw(FR_X + 36, FR_Y + y, OSF_MATH, fg, name);
    if(size >= 0) {
        char s[16];
        size_text((uint32_t)size, s);
        os_text(FR_X + 252, FR_Y + y, OSF_MATH, fg, ":");
        os_text(FR_X + at_right(360) - os_text_width(OSF_MATH, s), FR_Y + y, OSF_MATH, fg, s);
    }
}

/* as System Manager's scrollbar (sysapp.c mgr_scrollbar), over six rows */
void mem_scrollbar(int n, int first)
{
    if(n <= VIS) return;
    int track = 143 + FR_DB;        /* measured: 12 files, the thumb 48-118 at the top, 119-190 at the end */
    int t = 48 + track * first / n, b = 48 + track * (first + VIS) / n - 1, x = FR_X + LIST_SB_X;
    drect(x, FR_Y + t, x, FR_Y + b, OS_BLACK);
    drect(x - 1, FR_Y + t + 1, x - 1, FR_Y + b - 1, OS_BLACK);
    drect(x + 1, FR_Y + t + 1, x + 1, FR_Y + b - 1, OS_BLACK);
}

static int sel, top;       /* the lit row and the first shown, of the list on screen */
static void keep_in_view(int n)
{
    if(sel >= n) sel = n - 1;
    if(sel < 0) sel = 0;
    if(sel < top) top = sel;
    if(sel >= top + VIS) top = sel - VIS + 1;
    if(top > (n > VIS ? n - VIS : 0)) top = n > VIS ? n - VIS : 0;
}

static char const *const ask_ok[2] = { "OK", "Cancel" };
static bool go_home;               /* HOME on a page over a list (Detail) */

//--- Which apps' groups show ---------------------------------------------------------

/* An app's group shows once the app has been used: this session (main.c marks the
   app when it opens; RAM only, so opening an app that changes nothing writes nothing,
   as vartest checks), or since, when it has left its state in CG100P.VAR. Delete hides
   the group until the app is used again. */
static unsigned used_ram, hidden;
static bool has_record(int app) { uint32_t n; return vars_app(app, &n) != NULL; }
static bool numineq_degree(void)        /* (numineq.c's record: screen, then the degree) */
{
    vread_t r;
    if(!vr_begin(&r, VA_APP_NUMINEQ, 1)) return false;
    vr_u8(&r);
    return vr_u8(&r) != 0;
}
static unsigned used_bits(void)
{
    unsigned u = used_ram;
    uint32_t n;
    if(vars_hist(&n) && n) u |= MEM_SYSTEM;
    if(has_record(VA_APP_DIST)) u |= MEM_DIST;
    if(has_record(VA_APP_RECUR)) u |= MEM_RECUR;
    if(has_record(VA_APP_STAT)) u |= MEM_STAT | MEM_YSTAT;
    if(numineq_degree()) u |= MEM_NUMINEQ;
    return u & ~hidden;
}
void memory_mark(unsigned bits)
{
    used_ram |= bits;
    hidden &= ~bits;
}
void memory_app_opened(int app)
{
    if(app == 0) memory_mark(MEM_SYSTEM);
    if(app == 2) memory_mark(MEM_DIST);
    /* Statistics: the OS's STAT and Y=DATA come with its type, which CG100+'s always has
       (measured: on a new calculator they come when Select Type is answered) */
    if(app == 3) memory_mark(MEM_STAT | MEM_YSTAT);
    if(app == 4) memory_mark(MEM_TABLE | MEM_YDATA);
    if(app == 6) memory_mark(MEM_RECUR);
}

//--- Main Memory -------------------------------------------------------------------

enum { MK_ALPHA, MK_SETUP, MK_LISTS, MK_LIST, MK_LFILE, MK_MATS, MK_MAT, MK_VCT, MK_SYSTEM, MK_APP, MK_GEOM, MK_GFILE };
typedef struct { char name[12]; uint8_t kind, a, b; int size; } mitem_t;
#define MITEMS (1 + VARS_FILES * (VARS_LISTS + 1) + 2 * 26 + 12 + 22)
static mitem_t *mi;                 /* (heap while the app is open: the giac build's static RAM) */
static int mn;
static int in_group = -1;           /* the group open (its kind), else -1 */
static int group_row;               /* its row in the top list */

static void madd(char const *name, int kind, int a, int b, int size)
{
    if(!mi || mn >= MITEMS) return;
    mitem_t *m = &mi[mn++];
    snprintf(m->name, sizeof m->name, "%s", name);
    m->kind = kind;
    m->a = a;
    m->b = b;
    m->size = size;
}

static int list_bytes(int f, int l) { int n = vars_list_len_in(f, l); return n ? 36 + 12 * n : 0; }
static int file_bytes(int f) { int s = 0; for(int l = 0; l < VARS_LISTS; l++) s += list_bytes(f, l); return s; }
static int mat_bytes(vars_mat_t const *m) { return m ? 36 + 12 * m->rows * m->cols : 0; }

static void build_main(void)
{
    mn = 0;
    unsigned u = used_bits();
    if(in_group == MK_LISTS) {
        for(int f = 0; f < VARS_FILES; f++) {
            if(!file_bytes(f)) continue;
            for(int l = 0; l < VARS_LISTS; l++) {
                char s[12];
                snprintf(s, sizeof s, "LIST %d", l + 1);
                if(list_bytes(f, l)) madd(s, MK_LIST, f, l, list_bytes(f, l));
            }
            char s[12];
            snprintf(s, sizeof s, "LISTFILE %d", f + 1);
            madd(s, MK_LFILE, f, 0, file_bytes(f));
        }
        return;
    }
    if(in_group == MK_MATS) {
        char s[12];
        for(int m = 0; m < 26; m++)
            if(vars_mat(m)) { snprintf(s, sizeof s, "MAT %c", 'A' + m); madd(s, MK_MAT, m, 0, mat_bytes(vars_mat(m))); }
        for(int m = 0; m < 26; m++)
            if(vars_vct(m)) { snprintf(s, sizeof s, "VCT %c", 'A' + m); madd(s, MK_VCT, m, 0, mat_bytes(vars_vct(m))); }
        return;
    }
    int ng = PART_QUIET(apps) ? geom_files() : 0, gs = 0;           /* V101GEOM3: Geometry's files, and the drawing (if the app is installed) */
    for(int i = 0; i < ng; i++) {
        gs += geom_file_size(i);
        if(in_group == MK_GEOM) madd(geom_file_name(i), MK_GFILE, i, 0, geom_file_size(i));
    }
    if(in_group == MK_GEOM) return;
    int ls = 0, ms = 0;
    for(int f = 0; f < VARS_FILES; f++) ls += file_bytes(f);
    for(int m = 0; m < 26; m++) ms += mat_bytes(vars_mat(m)) + mat_bytes(vars_vct(m));
    madd("ALPHA MEM", MK_ALPHA, 0, 0, 696);
    if(u & MEM_DIST) madd("DIST", MK_APP, MEM_DIST, 0, 744);
    if(ls) madd("LISTFILE", MK_LISTS, 0, 0, ls);
    if(ms) madd("MAT_VCT", MK_MATS, 0, 0, ms);
    if(u & MEM_NUMINEQ) madd("NUMINEQ", MK_APP, MEM_NUMINEQ, 0, 72);
    if(u & MEM_RECUR) madd("RECURSION", MK_APP, MEM_RECUR, 0, 236);
    madd("SETUP", MK_SETUP, 0, 0, 200);
    if(u & MEM_STAT) madd("STAT", MK_APP, MEM_STAT, 0, 1164);
    if(u & MEM_SYSTEM) madd("SYSTEM", MK_SYSTEM, 0, 0, calc_mem_size());
    if(u & MEM_TABLE) madd("TABLE", MK_APP, MEM_TABLE, 0, 56);
    if(u & (MEM_YDATA | MEM_YSTAT)) madd("Y=DATA", MK_APP, MEM_YDATA | MEM_YSTAT, 0, (u & MEM_YSTAT) ? 152 : 40);
    if(ng) madd("GEOM", MK_GEOM, 0, 0, gs);
}

static int main_free(void)
{
    int g = in_group, s = sel, t = top;
    in_group = -1;
    build_main();
    int used = 0;
    for(int i = 0; i < mn; i++) if(mi[i].kind != MK_ALPHA && mi[i].kind != MK_SETUP) used += mi[i].size;
    in_group = g;
    build_main();
    sel = s;
    top = t;
    return MAIN_BYTES - used;
}

static bool is_group(int kind) { return kind == MK_LISTS || kind == MK_MATS || kind == MK_GEOM; }

/* OK on an entry that is no group (with the + only): what it holds (memview.c); false: HOME was pressed there */
static bool view_main(mitem_t const *m)
{
    static uint8_t const view[] = { [MK_ALPHA] = MV_ALPHA, [MK_SETUP] = MV_SETUP, [MK_LIST] = MV_LIST,
        [MK_LFILE] = MV_LFILE, [MK_MAT] = MV_MAT, [MK_VCT] = MV_VCT, [MK_SYSTEM] = MV_SYSTEM, [MK_GFILE] = MV_GFILE };
    int kind = m->kind == MK_APP ? MV_APP : view[m->kind], a = m->a, b = m->b;
    if(m->kind == MK_APP) {
        if(m->a & (MEM_YDATA | MEM_YSTAT)) kind = MV_FUNCS;
        else a = m->a == MEM_DIST ? VA_APP_DIST : m->a == MEM_RECUR ? VA_APP_RECUR
               : m->a == MEM_STAT ? VA_APP_STAT : m->a == MEM_NUMINEQ ? VA_APP_NUMINEQ
               : VA_APPS;           /* (TABLE: CG100+ keeps nothing of its own) */
    }
    char s[24];
    snprintf(s, sizeof s, "%d Bytes", m->size);
    return memview_run(m->name, s, kind, a, b);
}

static void draw_main(void)
{
    os_clear();
    char s[24];
    snprintf(s, sizeof s, "%d Bytes Free", main_free());
    status(s);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Main Memory");
    row_sb = mn > VIS;
    for(int i = top, y = 48; i < mn && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end())
        row(y, is_group(mi[i].kind) ? IC_FOLDER : IC_G4M, mi[i].name, mi[i].size,
            is_group(mi[i].kind), i == sel);
    mem_scrollbar(mn, top);
    assets_unpack_img(&img_mem_tabs_main);
    os_tabs(&img_mem_tabs_main);
}

static void delete_main(mitem_t const *m)
{
    int keep = vars_list_file;
    switch(m->kind) {
    case MK_ALPHA:
        for(int i = 0; i < VA_ANS; i++) vars_set_alpha_d(i, 0);
        break;
    case MK_SETUP:
        settings_reset_setup();
        break;
    case MK_LISTS: case MK_LFILE:
        for(int f = 0; f < VARS_FILES; f++) {
            if(m->kind == MK_LFILE && f != m->a) continue;
            vars_list_file = f;
            for(int l = 0; l < VARS_LISTS; l++) vars_list_resize(l, 0);
        }
        break;
    case MK_LIST:
        vars_list_file = m->a;
        vars_list_resize(m->b, 0);
        break;
    case MK_MATS:
        for(int i = 0; i < 26; i++) { vars_set_mat(i, 0, 0, NULL); vars_set_vct(i, 0, 0, NULL); }
        break;
    case MK_MAT: vars_set_mat(m->a, 0, 0, NULL); break;
    case MK_VCT: vars_set_vct(m->a, 0, 0, NULL); break;
    case MK_SYSTEM:
        calc_mem_delete();
        used_ram &= ~MEM_SYSTEM;
        hidden |= MEM_SYSTEM;
        break;
    case MK_GEOM: for(int i = geom_files() - 1; i >= 0; i--) geom_file_delete(i); break;
    case MK_GFILE: geom_file_delete(m->a); break;
    case MK_APP:
        used_ram &= ~(unsigned)m->a;
        hidden |= m->a;
        break;
    }
    vars_list_file = keep;
    vars_touch();
}

/* the lists popups of this app: Tools and its submenus (chevron rows by mask) */
static int menu(char const *title, char const *const *items, int n, unsigned chev, void (*behind)(void))
{
    popitem_t it[6];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ items[i], NULL, (chev >> i) & 1 ? POP_CHEVRON : 0 };
    bool whole = popup_whole_frame;
    popup_whole_frame = true;           /* (the line under the title; "Tools > Folder" with a chevron) */
    int r = popup_list(title, it, n, 0, behind);
    popup_whole_frame = whole;
    return r;
}

/* "Delete?" (OK / Cancel): true for OK */
static bool ask_delete(void (*behind)(void))
{
    popup_ask_title_y = 49;             /* measured, as Matrix's */
    int r = popup_ask("Delete?", ask_ok, 2, behind);
    popup_ask_title_y = 45;
    return r == 0;
}

static void not_here(void (*behind)(void))
{
    popup_message("Use the OS's own", "Memory app for this", behind);
}

static void main_tools(void)
{
    static char const *const t[3] = { "Backup", "Save As", "Delete" };
    while(1) {
        /* (with the +: only what can be done here. A backup is the OS's own memory, and only a drawing can be a file) */
        int from = !os_extras ? 0 : mn && mi[sel].kind == MK_GFILE ? 1 : 2;
        int r = menu("Tools", t + from, 3 - from, from ? 0 : 1, draw_main);
        if(r >= 0) r += from;
        if(r == 0) {
            static char const *const b[2] = { "Save Backup Data", "Load Backup Data" };
            if(menu("Tools > Backup", b, 2, 0, draw_main) < 0) continue;
            not_here(draw_main);
        }
        if(r == 1 && mn && mi[sel].kind == MK_GFILE) {
            /* V101GEOM3: a drawing as one of Casio's own files (the OS's Memory app loads it, and Geometry there opens it) */
            uint32_t n = 0;
            uint8_t *f = geom_file_g4m(mi[sel].a, &n);
            char const *nm = mi[sel].name;
            if(f) raw_save(nm + (nm[0] == '@'), ".g4m", f, (int)n, draw_main);
            else popup_message("Memory ERROR", NULL, draw_main);
            free(f);
        }
        else if(r == 1) not_here(draw_main);
        if(r == 2 && mn && ask_delete(draw_main)) {
            delete_main(&mi[sel]);
            build_main();
            if(!mn && in_group >= 0) { in_group = -1; build_main(); sel = group_row; }
        }
        return;
    }
}

/* the Main Memory tab: K_PREVTAB / K_NEXTTAB to leave it (returned), or GO_HOME */
static int main_tab(void)
{
    in_group = -1;
    sel = top = 0;
    while(1) {
        build_main();
        keep_in_view(mn);
        draw_main();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK) {
            if(in_group < 0) return GO_HOME;
            in_group = -1;
            sel = group_row;
            top = 0;
            continue;
        }
        if(k == K_PREVTAB || k == K_NEXTTAB) return k;
        if(k == K_UP && mn) sel = list_step(k, sel, mn);
        if(k == K_DOWN && mn) sel = list_step(k, sel, mn);
        sel = list_page(k, sel, top, VIS, mn);
        if((k == K_OK || k == K_EXE) && in_group < 0 && mn && is_group(mi[sel].kind)) {
            group_row = sel;
            in_group = mi[sel].kind;
            sel = top = 0;
        }
        else if((k == K_OK || k == K_EXE) && mn && os_extras && !is_group(mi[sel].kind) && !view_main(&mi[sel]))
            return GO_HOME;
        if(k == K_TOOLS) main_tools();
    }
}

//--- Storage Memory ------------------------------------------------------------------

typedef struct { char name[FILE_NAME_MAX + 1]; char shown[24]; bool folder; uint32_t size; } sitem_t;
static file_find_t *found;
static sitem_t *si;
static int sn;
static char path[48];               /* "" (the root), "DATA", "DATA\\OLD" */
static int depth;

static int ci_cmp(char const *a, char const *b)
{
    for(;; a++, b++) {
        int x = (*a >= 'a' && *a <= 'z') ? *a - 32 : (uint8_t)*a;
        int y = (*b >= 'a' && *b <= 'z') ? *b - 32 : (uint8_t)*b;
        if(x != y || !x) return x - y;
    }
}
static int by_name(void const *a, void const *b)
{
    sitem_t const *x = a, *y = b;
    if(x->folder != y->folder) return x->folder ? -1 : 1;
    return ci_cmp(x->name, y->name);
}
static char const *ext_of(char const *name)
{
    char const *d = strrchr(name, '.');
    return d ? d + 1 : "";
}
static bool ext_is(char const *name, char const *e) { return !ci_cmp(ext_of(name), e); }

static int kind_of(char const *name, bool folder)
{
    if(folder) return IC_FOLDER;
    if(ext_is(name, "csv")) return IC_CSV;
    if(ext_is(name, "g4m")) return IC_G4M;
    if(ext_is(name, "bmp") || ext_is(name, "g3p") || ext_is(name, "g4p")) return IC_PIC;
    if(ext_is(name, "s4n") || ext_is(name, "s4t")) return IC_ECON;
    return IC_GENERIC;
}
static char const *type_name(char const *name)
{
    if(ext_is(name, "csv")) return "CSV File";
    if(ext_is(name, "g4m")) return "Memory File";
    if(ext_is(name, "py") || (os_extras && ext_is(name, "mpy"))) return "Python File";
    if(ext_is(name, "bmp")) return "Bitmap File";
    if(ext_is(name, "g3p") || ext_is(name, "g4p")) return "Picture File";
    if(ext_is(name, "s4n") || ext_is(name, "s4t")) return "E-CON5 File";
    return "Unavailable File";
}

/* a long name as the OS lists it: its short form ("verylongname.csv": "verylo~1.csv") */
static void shown_name(char const *name, char *out)
{
    char const *dot = strrchr(name, '.');
    int base = dot ? (int)(dot - name) : (int)strlen(name);
    if(base <= 8) { snprintf(out, 24, "%s", name); return; }
    memcpy(out, name, 6);
    strcpy(out + 6, "~1");
    if(dot) { int n = (int)strlen(dot); if(n > 4) n = 4; memcpy(out + 8, dot, n); out[8 + n] = 0; }
}

static void child(char *out, int size, char const *name)
{
    snprintf(out, size, "%s%s%s", path, path[0] ? "\\" : "", name);
}

static bool read_folder(void)
{
    char pat[64];
    child(pat, sizeof pat, "*");
    int n = file_find(pat, found, SMAX);
    sn = 0;
    for(int i = 0; i < n; i++) {
        if(found[i].name[0] == '@' || found[i].name[0] == '.') continue;     /* the OS's own (@MainMem) */
        sitem_t *s = &si[sn++];
        strcpy(s->name, found[i].name);
        s->folder = found[i].folder;
        s->size = found[i].size;
        shown_name(s->name, s->shown);
    }
    qsort(si, sn, sizeof *si, by_name);
    return n >= 0;
}

/* storage in use: each file rounded up to 4 KB, each folder 4 KB (measured) */
static uint32_t used_in(char const *folder, int level)
{
    char pat[64];
    snprintf(pat, sizeof pat, "%s%s*", folder, folder[0] ? "\\" : "");
    file_find_t *f = malloc(SMAX * sizeof *f);
    if(!f) return 0;
    int n = file_find(pat, f, SMAX);
    uint32_t u = 0;
    for(int i = 0; i < n; i++) {
        if(f[i].name[0] == '.') continue;
        if(!f[i].folder) { u += (f[i].size + CLUSTER - 1) / CLUSTER * CLUSTER; continue; }
        u += CLUSTER;
        if(level < DEPTH) {
            char sub[64];
            snprintf(sub, sizeof sub, "%s%s%s", folder, folder[0] ? "\\" : "", f[i].name);
            u += used_in(sub, level + 1);
        }
    }
    free(f);
    return u;
}
static uint32_t smem_free;
static void count_free(void)
{
    uint32_t u = used_in("", 1);
    smem_free = u >= SMEM_BYTES ? 0 : SMEM_BYTES - u;
}
/* measured: "13800 KBytes Free", and "7598080 Bytes Free" under 10000000 */
static void smem_status(void)
{
    char s[24];
    if(smem_free >= 10000000u) snprintf(s, sizeof s, "%u KBytes Free", (unsigned)(smem_free >> 10));
    else snprintf(s, sizeof s, "%u Bytes Free", (unsigned)smem_free);
    status(s);
}

static void draw_smem(void)
{
    os_clear();
    smem_status();
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "SMEM");
    if(path[0]) {
        char p[52];
        snprintf(p, sizeof p, "\\%s", path);
        os_text_raw(FR_X + 84, FR_Y + 30, OSF_MENU, OS_BLACK, p);
    }
    if(!sn)
        os_text(FR_X + (at_right(384) - os_text_width(OSF_MATH, "No Data")) / 2 - 3, FR_Y + at_mid_y(96), OSF_MATH, 0x8c51, "No Data");
    row_sb = sn > VIS;
    for(int i = top, y = 48; i < sn && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end())
        row(y, kind_of(si[i].name, si[i].folder), si[i].shown, si[i].folder ? -1 : (int)si[i].size,
            si[i].folder, i == sel);
    mem_scrollbar(sn, top);
    assets_unpack_img(&img_mem_tabs_smem);
    os_tabs(&img_mem_tabs_smem);
}

/* a folder and everything in it */
static void delete_tree(char const *name, bool folder, int level)
{
    if(folder && level <= DEPTH) {
        char pat[64];
        snprintf(pat, sizeof pat, "%s\\*", name);
        file_find_t *f = malloc(SMAX * sizeof *f);
        if(f) {
            int n = file_find(pat, f, SMAX);
            for(int i = 0; i < n; i++) {
                if(f[i].name[0] == '.') continue;
                char sub[64];
                snprintf(sub, sizeof sub, "%s\\%s", name, f[i].name);
                delete_tree(sub, f[i].folder, level + 1);
            }
            free(f);
        }
    }
    file_delete(name);
}

static void select_name(char const *name)
{
    for(int i = 0; i < sn; i++) if(!strcmp(si[i].name, name)) sel = i;
}

static void detail(void)
{
    while(1) {
        sitem_t const *s = &si[sel];
        os_clear();
        char t[32];
        smem_status();
        os_text_raw(FR_X + 18, FR_Y + 24, OSF_MATH, OS_BLACK, s->shown);
        os_text(FR_X + 18, FR_Y + 48, OSF_MATH, OS_BLACK, type_name(s->name));
        cell(CELL_LEFT, 0, 96, 18);
        snprintf(t, sizeof t, "Size(Byte):%u", (unsigned)s->size);
        os_text(FR_X + 18, FR_Y + 96, OSF_MATH, OS_BLACK, t);
        int prev = -1, next = -1;
        for(int i = sel - 1; i >= 0 && prev < 0; i--) if(!si[i].folder) prev = i;
        for(int i = sel + 1; i < sn && next < 0; i++) if(!si[i].folder) next = i;
        if(prev >= 0) cell(CELL_UP, at_right(360), 48, 24);
        if(next >= 0) cell(CELL_DOWN, at_right(360), at_bottom(168), 24);
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; return; }
        if(k == K_BACK || k == K_LEFT || k == K_AC) return;
        if(k == K_UP && prev >= 0) sel = prev;
        if(k == K_DOWN && next >= 0) sel = next;
    }
}

/* V101GEOM3: Load: a drawing of Geometry's (ours or the OS's); Casio's other files stay the OS's own app's */
void mem_load_g4m(char const *p, int n, void (*behind)(void))
{
    int r = 0;
    uint8_t *f = n > 0x4c && n < 262144 ? malloc(n) : NULL;
    if(f && file_read(p, f, n) == n) {
        char q[48], nm[9] = "";
        memcpy(nm, f + 0x3c, 8);
        if(!PART_READY(apps, draw_smem)) { free(f); return; }
        r = geom_file_load(f, 0);
        if(r == 2) {
            snprintf(q, sizeof q, "%s\nAlready Exists\nOverwrite OK?", nm);
            if(popup_ask(q, ask_ok, 2, behind) != 0) { free(f); return; }
        }
        r = geom_file_load(f, n);
    }
    free(f);
    if(r > 0) popup_complete("Complete!", behind);
    else if(r < 0) popup_message("Memory ERROR", NULL, behind);
    else not_here(behind);
}

static void smem_tools(void)
{
    static char const *const t[4] = { "Load", "Folder", "Detail", "Delete" };
    static char const *const f2[2] = { "Make Folder", "Rename Folder" };
    while(1) {
        int r = sn ? menu("Tools", t, 4, 2, draw_smem) : menu("Tools", t + 1, 1, 1, draw_smem) < 0 ? -1 : 1;
        if(r < 0) return;
        if(r == 0) {
            if(si[sel].folder || !ext_is(si[sel].name, "g4m")) popup_message("Invalid Type", NULL, draw_smem);
            else {
                char p[64];
                child(p, sizeof p, si[sel].name);
                mem_load_g4m(p, si[sel].size, draw_smem);
            }
            return;
        }
        if(r == 1) {
            int q = menu("Tools > Folder", f2, sn ? 2 : 1, 0, draw_smem);
            if(q < 0) continue;
            char name[9] = "", full[64];
            if(q == 0) {
                if(depth >= DEPTH) { popup_message("Invalid Type", NULL, draw_smem); return; }
                if(!popup_filename("Folder Name:", name, 8, draw_smem)) return;
                child(full, sizeof full, name);
                file_mkdir(full);
            }
            else {
                if(!si[sel].folder) return;
                snprintf(name, sizeof name, "%s", si[sel].name);
                if(!popup_filename("Rename:", name, 8, draw_smem)) return;
                char from[64];
                child(from, sizeof from, si[sel].name);
                child(full, sizeof full, name);
                if(strcmp(from, full)) file_rename(from, full);
            }
            read_folder();
            count_free();
            select_name(name);
            return;
        }
        if(r == 2) {
            if(si[sel].folder) return;
            detail();
            return;
        }
        if(r == 3) {
            if(!depth && lock_exists() && lock_is_file(si[sel].name)) {      /* LOCK */
                popup_message("Delete the password in", "System first.", draw_smem);
                return;
            }
            if(!ask_delete(draw_smem)) return;
            char full[64];
            child(full, sizeof full, si[sel].name);
            delete_tree(full, si[sel].folder, depth + 1);
            read_folder();
            count_free();
            return;
        }
    }
}

//--- for explorer.c ------------------------------------------------------------------

void mem_count_free(void) { count_free(); }
uint32_t mem_free(void) { return smem_free; }
void mem_status(void) { smem_status(); }
void mem_status_line(char const *text) { status(text); }
void mem_tabs(void)
{
    assets_unpack_img(&img_mem_tabs_smem);
    os_tabs(&img_mem_tabs_smem);
}
char const *mem_type(char const *name) { return type_name(name); }
void mem_size_text(uint32_t n, char *out) { size_text(n, out); }
/* a row's bar, icon, badge or chevron, and size (-1: none); the name is the caller's */
void mem_row(int y, char const *name, int size, bool folder, bool lit, bool sb)
{
    row_sb = sb;
    row(y, kind_of(name, folder), "", size, folder, lit);
}

static int smem_tab(void)
{
    path[0] = 0;
    depth = 0;
    sel = top = 0;
    found = malloc(SMAX * sizeof *found);
    si = malloc(SMAX * sizeof *si);
    int ret = GO_HOME;
    if(!found || !si) goto out;
    read_folder();
    count_free();
    while(1) {
        keep_in_view(sn);
        draw_smem();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) break;
        if(k == K_BACK) {
            if(!depth) break;
            char *cut = strrchr(path, '\\');
            char left[FILE_NAME_MAX + 1];
            snprintf(left, sizeof left, "%s", cut ? cut + 1 : path);
            if(cut) *cut = 0;
            else path[0] = 0;
            depth--;
            read_folder();
            sel = top = 0;
            select_name(left);
            continue;
        }
        if(k == K_PREVTAB || k == K_NEXTTAB) { ret = k; break; }
        if(k == K_UP && sn) sel = list_step(k, sel, sn);
        if(k == K_DOWN && sn) sel = list_step(k, sel, sn);
        sel = list_page(k, sel, top, VIS, sn);
        if((k == K_OK || k == K_EXE) && sn && si[sel].folder && depth < DEPTH) {
            char p[48];
            child(p, sizeof p, si[sel].name);
            snprintf(path, sizeof path, "%s", p);
            depth++;
            read_folder();
            sel = top = 0;
        }
        if(k == K_TOOLS) {
            smem_tools();
            if(go_home) break;
        }
    }
out:
    free(found);
    free(si);
    found = NULL;
    si = NULL;
    return ret;
}

os_next_t memory_run(void)
{
    key_wait_release();
    go_home = false;
    mi = malloc(MITEMS * sizeof *mi);
    int tab = 0;
    while(1) {
        int r = tab ? os_extras ? explorer_tab() : smem_tab() : main_tab();
        if(r == GO_HOME) break;
        tab = !tab;
    }
    free(mi);
    mi = NULL;
    return GO_HOME;
}
