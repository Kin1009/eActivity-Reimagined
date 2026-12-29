/* CG100+ (V1DB): Database > My files: people's own notes, formula sheets,
   tables, pictures and PDFs from \\fls0\CUDB\ (docs/cudb.md, cudb.h).

   - The list: "My files" in blue, one row of 24 px per entry (an icon by its type,
     the title), the lit row a black bar, a scrollbar past 7 rows. OK/EXE/RIGHT
     opens it, BACK goes back to Database's menu. A letter key (as the OS's own
     alphabetical lists: X is A ...) or TOOLS > Search asks for a word: only the
     files holding it are listed ("My files: WORD"): those with it in the title, then (V200NOTEFIND) those with it in the
     text, the line it stands in under the title; several words: all of them, in any order. The files are read when a
     word is asked for, one after the other through one small buffer (cudb_scan): no index is kept, so nothing can be out
     of date and nothing is read that nobody looks for. AC stops it. BACK shows them all again.
     TOOLS > Delete asks "Delete?" and takes the file and its line out of INDEX.TXT.
   - The viewers: the status bar holds the title; UP/DOWN scroll, LEFT/RIGHT or
     PGUP/PGDOWN a page, BACK returns to the list. V200NOTEFIND: TOOLS > Find marks a word in a note, sheet or table
     ("2 of 7" in the bar): OK, EXE or NEXTTAB the next, PREVTAB the one before. A file found by a word in it opens so.
     note/sheet: Markdown lines (cudb_md_kind), bold, sheets' maths drawn in 2D.
     table: the headings stay at the top, a cell is lit; TOOLS > Send to List.
     image: fitted to the screen; + zooms in (1:1, 2x, 3x, 4x), - out; arrows move.
     pdf: fitted to the width; the pages follow each other; NEXTTAB/PREVTAB a page.
   Nothing here trusts a file: the readers check every length (cudb_parse.c) and
   whatever cannot be shown says what is wrong in a message. */
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "vars.h"
#include "theme.h"
#include "cudb.h"
#include "latex.h"
#include "readtext.h"
#include "cudb_img.h"
#include "elog.h"
#include "usblink.h"
#include "explorer.h"
#include "parts.h"
#include "doc.h"
#include <stdio.h>
#include "nfig.h"
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_sys_status;
void db_status(char const *text);           /* database.c: the status bar with text */

#define BLUE    0x001f
#define GREY    0x8410
#define LIGHT   0xce79
#define TOP     23                          /* the first row under the status bar (frame) */
#define VIEW_H  (FR_H - TOP)                /* rows a viewer has */
#define VIEW_W  FR_W

static int pxx(int x) { return FR_X + x; }
static int pxy(int y) { return FR_Y + y; }
static void fill(int x0, int y0, int x1, int y1, uint16_t c) { drect(pxx(x0), pxy(y0), pxx(x1), pxy(y1), c); }

/* a message in the OS's error panel over what is on the screen; any key closes it */
static void say(char const *l1, char const *l2) { popup_message(l1, l2, NULL); }

//--- Files ---------------------------------------------------------------------------

/* V101FILES: a file's path: "CUDB\\TRIG.MD", "My files\\Photo 3.jpg" */
#define LONG_PATH 100                       /* (three folders deep, lib/files.c's longest) */
static char const *own_path;                /* cudb_open_path: the file shown is this one */
static void path_of(int where, char const *name, char *out, int size)
{
    if(own_path) { snprintf(out, size, "%s", own_path); return; }
    snprintf(out, size, "%s\\%s", where ? MYF_DIR : CUDB_DIR, name);
}

static char *load(char const *path, int max, int *n, int *whole)
{
    int size = file_size(path);
    if(whole) *whole = size;
    if(size < 0) return NULL;
    int want = size < max ? size : max;
    char *b = malloc(want + 1);
    if(!b) return NULL;
    int got = want ? file_read_part(path, 0, b, want) : 0;
    if(got < 0) got = 0;
    b[got] = 0;
    *n = got;
    return b;
}

//--- The list ------------------------------------------------------------------------

static cudb_entry_t *ent;
#define DOTS "\xe5\x94"
static bool more_files;                     /* CRITSUBJECTSFIX: a folder has more files than are listed: said under the last one */
static int nent, version_state;            /* version_state: \CUDB\'s index: count, or CUDB_NOT_INDEX / CUDB_NEWER */
static int *shown, nshown;
static char word[CUDB_WHAT];                /* the search, Casio text ("" none) */
/* V200NOTEFIND: where the word stands in each file found by its text (at: -1 for one found by its title); NULL: no search */
typedef struct { int32_t at; char line[CUDB_LINE]; } found_t;
static found_t *inside;
static bool from_home;                      /* the search is HOME's: BACK goes back there */
static int sel, top;
static bool go_home;

/* a folder's INDEX.TXT: its entries go on the list; the count, or CUDB_NOT_INDEX / CUDB_NEWER / 0 */
static int add_index(int where)
{
    char path[48];
    path_of(where, "INDEX.TXT", path, sizeof path);
    int n = 0;
    char *b = load(path, CUDB_INDEX_MAX, &n, NULL);
    if(!b) return 0;
    int room = CUDB_LIST - nent < CUDB_MAX ? CUDB_LIST - nent : CUDB_MAX;
    int r = cudb_index_parse(b, n, ent + nent, room);
    free(b);
    if(r == CUDB_NOT_INDEX) ELOG(elog_error, "Database index damaged");
    for(int i = 0; i < r; i++) { ent[nent + i].where = (uint8_t)where; ent[nent + i].raw = RAW_NONE; }
    if(r > 0) nent += r;
    return r;
}

static int by_title(void const *a, void const *b)
{
    cudb_entry_t const *x = a, *y = b;
    /* a name in letters the calculator lacks goes last */
    bool qx = x->raw == RAW_WIDE, qy = y->raw == RAW_WIDE;
    if(qx != qy) return qx ? 1 : -1;
    char a1[3 * CUDB_TITLE], b1[3 * CUDB_TITLE];       /* V200CHARS: by their plain letters: after d comes e with its accent */
    cudb_plain(x->title, a1, sizeof a1);
    cudb_plain(y->title, b1, sizeof b1);
    int c = cudb_natcmp(a1, b1);
    if(!c) c = cudb_natcmp(x->title, y->title);
    return c ? c : cudb_natcmp(x->file, y->file);
}

/* V210DOC: the power went while a document was written (explorer.c, fx_save): NAME there: NAME.cgt may be cut short, it goes; NAME
   gone: NAME.cgt is the new one, whole. True: the names have changed */
static bool put_back(int where, file_find_t const *f, int n)
{
    bool any = false;
    for(int i = 0; i < n; i++) {
        int l = (int)strlen(f[i].name);
        char tmp[64], path[64];
        if(f[i].folder || f[i].cut || l < 5 || strcmp(f[i].name + l - 4, ".cgt")) continue;
        path_of(where, f[i].name, tmp, sizeof tmp);
        strcpy(path, tmp);
        path[strlen(path) - 4] = 0;
        any = (file_size(path) >= 0 ? file_delete(tmp) : file_rename(tmp, path)) >= 0 || any;
    }
    return any;
}
/* V101FILES: every file of a folder that no index names, A to Z after the indexed ones */
static void add_files(int where, bool indexed)
{
    char pat[24];
    path_of(where, "*", pat, sizeof pat);
    file_find_t *f = malloc((CUDB_FIND + 1) * sizeof *f);
    if(!f) return;
    int n = file_find_all(pat, f, CUDB_FIND + 1), first = nent;
    if(put_back(where, f, n)) n = file_find_all(pat, f, CUDB_FIND + 1);
    if(n > CUDB_FIND) { n = CUDB_FIND; more_files = true; }
    for(int i = 0; i < n; i++) {
        if(f[i].folder) continue;
        int raw, type = cudb_kind_of(f[i].name, where == 1, &raw);
        if(type < 0) continue;
        if(indexed && cudb_natcmp(f[i].name, "INDEX.TXT") == 0) continue;
        bool named = false;
        for(int k = 0; k < first && !named; k++)
            if(ent[k].where == where && ent[k].line >= 0 && !cudb_natcmp(ent[k].file, f[i].name)) named = true;
        if(named) continue;
        if(nent >= CUDB_LIST) { more_files = true; break; }
        cudb_entry_t *e = &ent[nent++];
        memset(e, 0, sizeof *e);
        e->type = (uint8_t)type;
        e->where = (uint8_t)where;
        e->raw = (uint8_t)(f[i].cut == 1 ? RAW_LONG : f[i].cut ? RAW_WIDE : raw);
        e->line = -1;
        snprintf(e->file, sizeof e->file, "%s", f[i].name);
        cudb_title_of(f[i].name, e->title, sizeof e->title);
        if(!e->title[0]) snprintf(e->title, sizeof e->title, "%s", f[i].name);
        int nt = (int)strlen(e->title);     /* (CRITSUBJECTSFIX: a name the OS gave cut) */
        if(f[i].cut == 1 && nt > 2 && nt + 2 < (int)sizeof e->title && memcmp(e->title + nt - 2, DOTS, 2)) strcpy(e->title + nt, DOTS);
    }
    free(f);
}

/* stop: for HOME's search only: a BACK, HOME or AC ends it (V200CATBACK: no key is seen while the OS reads, so between two reads); false: it did */
static bool read_index(bool stop)
{
    nent = 0;
    more_files = false;
    version_state = add_index(0);
    if(stop && os_leaving()) return false;
    int mine = add_index(1);
    int first = nent;
    if(stop && os_leaving()) return false;
    add_files(0, version_state != 0);
    if(stop && os_leaving()) return false;
    add_files(1, mine > 0 || mine == CUDB_NEWER);
    qsort(ent + first, nent - first, sizeof *ent, by_title);
    return true;
}

/* a file whose text is looked through: one the viewers open as text */
static bool has_text(cudb_entry_t const *e) { return e->raw == RAW_NONE && (e->type == CT_NOTE || e->type == CT_SHEET || e->type == CT_TABLE); }

static int scan_read(void *path, int at, char *buf, int n) { return file_read_part(path, at, buf, n); }
static bool scan_stop(void) { return work_stop(); }

static void draw_list(void);
static void (*own_behind)(void);             /* My files opened from another list: what is under its messages */
static void redraw_list(void) { if(own_behind) own_behind(); else draw_list(); }
#define LIST_H 168
static int total_h;                         /* all the list's rows, in pixels */
static int row_high(int r) { return inside && inside[shown[r]].at >= 0 ? 44 : 24; }
/* the rows from top on that are there whole */
static int rows_seen(void)
{
    int n = 0, h = 0;
    while(top + n < nshown && (h += row_high(top + n)) <= LIST_H) n++;
    return n ? n : 1;
}

/* V200NOTEFIND: the files with the words in their text, added to shown[] after the titles; false: stopped with AC */
#define SAY_MS 400
static bool looking;                        /* not all of them looked through: nothing is said about what they have */
static bool look_inside(cudb_query_t const *q)
{
    cudb_scan_t *s = malloc(sizeof *s);
    inside = malloc(nent * sizeof *inside);
    if(!s || !inside) {
        free(s); free(inside);
        inside = NULL;
        popup_message("Not enough memory", "to look inside the files.", redraw_list);
        return true;                        /* (the titles found stay) */
    }
    for(int i = 0; i < nent; i++) inside[i].at = -1;
    char path[64];
    s->read = scan_read;
    s->stop = scan_stop;
    s->ctx = path;
    uint32_t next = cg_ms() + SAY_MS;
    uint32_t const all = cudb_all(q);
    int titles = nshown, r = CS_NONE;
    work_begin();
    for(int i = 0; i < nent && r != CS_STOPPED; i++) {
        uint32_t have = cudb_has(ent[i].title, q);
        if(have == all || !has_text(&ent[i])) continue;
        path_of(ent[i].where, ent[i].file, path, sizeof path);
        r = cudb_scan(s, ent[i].type, q, have, &inside[i].at, inside[i].line);
        if(r == CS_FOUND) shown[nshown++] = i;
        else inside[i].at = -1;
        if((int32_t)(cg_ms() - next) >= 0) {        /* it takes a while: what there is so far, and how to stop it */
            next = cg_ms() + SAY_MS;
            draw_list();
            char t[48];
            snprintf(t, sizeof t, "%d of %d files  [AC]: stop", i + 1, nent);
            fill(0, FR_H - 24, FR_W - 1, FR_H - 1, OS_WHITE);
            fill(0, FR_H - 24, FR_W - 1, FR_H - 24, GREY);
            os_text(pxx(12), pxy(FR_H - 21), OSF_MENU, OS_BLACK, t);
            work_icon_keep();
            dupdate();
        }
    }
    free(s);
    int how = work_end();
    if(how) {
        nshown = titles;
        work_break(how, redraw_list);
        return false;
    }
    return true;
}

static void filter(void)
{
    cudb_query_t q;
    free(inside);
    inside = NULL;
    if(word[0] && !cudb_query(word, &q)) word[0] = 0;
    nshown = 0;
    for(int i = 0; i < nent; i++) if(!word[0] || cudb_has(ent[i].title, &q) == cudb_all(&q)) shown[nshown++] = i;
    int was = sel;
    if(sel >= nshown) sel = nshown ? nshown - 1 : 0;    /* (the list is drawn while it looks) */
    looking = true;
    if(word[0] && !look_inside(&q)) {       /* stopped: the list as it was before the search */
        word[0] = 0;
        filter();
        return;
    }
    sel = was;
    looking = false;
    if(sel >= nshown) sel = nshown - 1;
    if(sel < 0) sel = 0;
}

/* the type icons: 16 x 16, drawn (no OS art for them), a row a word: its high half black, its low half blue
   (Casio's icons' blue: V110POLISH), both orange */
static uint32_t const icon_art[6][16] = {
    /* a note */
    { 0x3ff00000, 0x20280000, 0x20240000, 0x203c0000, 0x20040000, 0x20040fc0, 0x20040000, 0x20040ff0,
      0x20040000, 0x20040fe0, 0x20040000, 0x20040ff0, 0x20040000, 0x20040000, 0x3ffc0000, 0x00000000 },
    /* a sheet (maths) */
    { 0x3ff00000, 0x20280000, 0x20240000, 0x203c0000, 0x20040000, 0x20040060, 0x20040910, 0x20040920,
      0x20040670, 0x20040600, 0x20040900, 0x20040900, 0x20040000, 0x20040000, 0x3ffc0000, 0x00000000 },
    /* a table */
    { 0xffff0000, 0x80017ffe, 0x80017ffe, 0xffff0000, 0x84210000, 0x84210000, 0xffff0000, 0x84210000,
      0x84210000, 0xffff0000, 0x84210000, 0x84210000, 0xffff0000, 0x00000000, 0x00000000, 0x00000000 },
    /* a picture */
    { 0xffff0000, 0x80010000, 0x98011800, 0x98011810, 0x80010038, 0x8001007c, 0x800108fc, 0x80011dfc,
      0x80013ffc, 0x80017ffe, 0xffff0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 },
    /* a PDF */
    { 0x3ff00000, 0x20280000, 0x20240000, 0x203c0000, 0x20040000, 0x20040ff0, 0x20040000, 0x20040fc0,
      0x20040000, 0x3ff41ff0, 0x3ff41ff0, 0x3ff41ff0, 0x20040000, 0x20040000, 0x3ffc0000, 0x00000000 },
    /* V101FILES: a file of another kind: a plain page */
    { 0x3ff00000, 0x20280000, 0x20240000, 0x203c0000, 0x20040000, 0x20040000, 0x20040000, 0x20040000,
      0x20040000, 0x20040000, 0x20040000, 0x20040000, 0x20040000, 0x20040000, 0x3ffc0000, 0x00000000 },
};

static void icon(int type, int x, int y, bool lit)
{
    if(type == CT_FILE) type = 5;
    else if(type > CT_PDF) type = CT_NOTE;
    for(int r = 0; r < 16; r++) for(int c = 0; c < 16; c++) {
        uint32_t v = icon_art[type][r] >> (15 - c);
        int k = (v >> 16 & 1) | (v & 1) << 1;
        if(k) dpixel(pxx(x + c), pxy(y + r), k == 3 ? 0xfb20 : k == 2 ? ICON_BLUE(lit) : lit ? OS_WHITE : OS_BLACK);
    }
}

/* EACT1: the list icons for eActivity's own list: a type's, or 5: a folder */
void cudb_icon(int type, int x, int y, bool lit)
{
    if(type < 5) { icon(type, x, y, lit); return; }
    uint16_t c = lit ? OS_WHITE : OS_BLACK;
    fill(x + 1, y + 3, x + 6, y + 4, c);
    fill(x + 1, y + 5, x + 15, y + 14, c);
    fill(x + 2, y + 7, x + 14, y + 13, lit ? 0x7d7f : 0xffe0);
}

static void scrollbar(int n, int first, int vis, int y0, int h)
{
    if(n <= vis) return;
    int t = y0 + h * first / n, b = y0 + h * (first + vis) / n - 1, x = LIST_SB_X;
    /* (at least 8 rows long: a 999-row table's thumb is still seen) */
    if(b - t < 7) { t = y0 + (h - 8) * first / (n - vis); b = t + 7; }
    fill(x, t, x, b, OS_BLACK);
    fill(x - 1, t + 1, x - 1, b - 1, OS_BLACK);
    fill(x + 1, t + 1, x + 1, b - 1, OS_BLACK);
}

static void add_files_screen(void);

/* V200NOTEFIND: a word as the keys print it: capitals */
static char const *in_capitals(char const *s)
{
    static char t[CUDB_WHAT];
    int n = 0;
    while(s[n] && n < CUDB_WHAT - 2) {
        int k = cudb_char_len(s + n);
        t[n] = k == 1 && s[n] >= 'a' && s[n] <= 'z' ? (char)(s[n] - 32) : s[n];
        if(k == 2) t[n + 1] = s[n + 1];
        n += k;
    }
    t[n] = 0;
    return t;
}
/* s cut to w pixels of the menu font, with the OS's dots where it is cut */
static void cut_to(char *s, int w)
{
    if(os_text_raw_width(OSF_MENU, s) <= w) return;
    w -= os_text_raw_width(OSF_MENU, DOTS);
    int n = 0, at = 0;
    while(s[n]) {
        int k = cudb_char_len(s + n);
        char one[3] = { s[n], k == 2 ? s[n + 1] : 0, 0 };
        at += os_text_raw_width(OSF_MENU, one);
        if(at > w) break;
        n += k;
    }
    while(n && s[n - 1] == ' ' && !(n > 1 && (uint8_t)s[n - 2] >= 0xe5)) n--;       /* (the second byte of Casio's y with two dots is a space's) */
    strcpy(s + n, DOTS);
}

enum { F_TEXT, F_BOLD, F_MATH };
/* bold: the menu font drawn twice, a pixel apart (OSF_BOLD has no space or brackets) */
static int text_w(char const *casio, int font)
{
    return os_text_raw_width(OSF_MENU, casio) + (font == F_BOLD);
}
static void text_bold(int x, int y, uint16_t col, char const *s)
{
    os_text_raw(x, y, OSF_MENU, col, s);
    os_text_raw(x + 1, y, OSF_MENU, col, s);
}

/* the line a word stands in, under the file's title: the words of the search in blue */
static void draw_line(char const *line, int y, bool lit)
{
    char t[CUDB_LINE + 4], part[CUDB_LINE + 4];
    cudb_query_t q;
    snprintf(t, sizeof t, "%s", line);
    cut_to(t, (total_h > LIST_H ? LIST_SB_X - 6 : FR_W - 6) - 28);
    cudb_query(word, &q);
    int x = 28, i = 0, end = 0, n = (int)strlen(t);
    while(i < n) {
        int m = cudb_mark(t, i, &q, &end), to = m < 0 ? n : m > i ? m : end;
        bool hit = m == i;
        if(to <= i) break;
        memcpy(part, t + i, to - i);
        part[to - i] = 0;
        /* (on the lit row in bold: it reads in every theme) */
        if(hit && lit) text_bold(pxx(x), pxy(y), OS_WHITE, part);
        else os_text_raw(pxx(x), pxy(y), OSF_MENU, hit ? BLUE : lit ? OS_WHITE : GREY, part);
        x += text_w(part, hit && lit ? F_BOLD : F_TEXT);
        i = to;
    }
}

#define MORE_FILES "There are more files than this list shows."
static void draw_list(void)
{
    os_clear();
    os_status(&img_sys_status);
    char t[48];
    char const *w = in_capitals(word);     /* (a row of eActivity's list, eact.c) */
    if(word[0] && strlen(word) <= 11) snprintf(t, sizeof t, "My Files: %s", w);
    else snprintf(t, sizeof t, word[0] ? "My Files:" : "My Files");
    os_text_raw(pxx(0), pxy(24), OSF_MATH, BLUE, t);        /* (the word is the user's; the name is the same in every language) */
    if(strlen(word) > 11) {                 /* V200NOTEFIND: more than the maths font has room for */
        char l[CUDB_WHAT + 4];
        snprintf(l, sizeof l, "%s", w);
        cut_to(l, FR_W - 180);
        os_text_raw(pxx(172), pxy(27), OSF_MENU, BLUE, l);
    }
    if(!word[0] && nent) {                  /* V200NOTEFIND: a letter key searches: said, as HOME's search says what to type */
        char const *hint = "Type a word to search";
        os_text(pxx(at_right(376) - os_text_width(OSF_MENU, hint)), pxy(27), OSF_MENU, GREY, hint);
    }
    if(!nent && version_state == CUDB_NEWER) {
        os_text(pxx(12), pxy(72), OSF_MENU, OS_BLACK, "These files need a newer CG100+.");
        return;
    }
    if(!nent) {
        /* V101FILES: the folder, and how files get there */
        os_text(pxx(12), pxy(56), OSF_MENU, OS_BLACK, version_state == CUDB_NOT_INDEX
                ? "CUDB\\INDEX.TXT is damaged." : "No files yet.");
        os_text(pxx(12), pxy(84), OSF_MENU, OS_BLACK, "Put notes, tables and pictures in");
        os_text(pxx(12), pxy(102), OSF_MENU, OS_BLACK, "the \"My files\" folder: open Link, plug in");
        os_text(pxx(12), pxy(120), OSF_MENU, OS_BLACK, "a cable, choose USB Flash, drag them in.");
        os_text(pxx(12), pxy(138), OSF_MENU, OS_BLACK, "Tables saved in an app come here too.");   /* V110FILES */
        os_text(pxx(12), pxy(168), OSF_MENU, OS_BLACK, "[OK]: Add files");     /* (V110FILES: was 156) */
        return;
    }
    /* V200NOTEFIND: a row found by its text has its line under it */
    int above = 0, to_sel = 0, y = 48;
    total_h = 0;
    for(int r = 0; r < nshown; r++) total_h += row_high(r);
    int foot = more_files && !word[0] ? 24 : 0;         /* (the line under the last row) */
    total_h += foot;
    if(sel < top) top = sel;
    for(int r = top; r <= sel && r < nshown; r++) to_sel += row_high(r);
    if(sel == nshown - 1) to_sel += foot;
    while(top < sel && to_sel > LIST_H) to_sel -= row_high(top++);
    for(int r = 0; r < top; r++) above += row_high(r);
    bool sb = total_h > LIST_H;
    for(int r = top; r < nshown && page_row(y, row_high(r), 48, TO_PAGE); y += row_high(r), r++, page_row_end()) {
        int i = shown[r], h = row_high(r);
        bool lit = r == sel;
        if(lit) {
            fill(0, y, list_end(sb), y + h - 1, OS_BLACK);         /* V101FIX */
            theme_sel_rect(pxx(0), pxy(y), pxx(list_end(sb)), pxy(y + h - 1));
        }
        icon(ent[i].type, 4, y + 4, lit);
        char name[2 * CUDB_TITLE + 4];      /* (CRITSUBJECTSFIX: a wide one ends in dots, not at the edge) */
        snprintf(name, sizeof name, "%s", ent[i].title);
        cut_to(name, (sb ? LIST_SB_X - 6 : FR_W - 4) - 28);
        os_text_raw(pxx(28), pxy(y + 3), OSF_MENU, lit ? OS_WHITE : OS_BLACK, name);
        if(foot && r == nshown - 1) os_text(pxx(12), pxy(y + h + 4), OSF_MENU, GREY, MORE_FILES);
        if(h > 24) draw_line(inside[i].line, y + 23, lit);
    }
    scrollbar(total_h, above, LIST_H, 48, 168 + FR_DB);
    /* what was not looked through: said under the last row, where a missing file is looked for */
    if(!word[0] || looking || 48 + total_h + 26 > FR_H) return;
    bool pics = false;
    for(int i = 0; i < nent; i++) if(ent[i].type == CT_IMAGE || ent[i].type == CT_PDF) pics = true;
    if(!nshown) { os_text(pxx(12), pxy(72), OSF_MENU, OS_BLACK, "No file has this."); total_h = 48; }
    if(pics) os_text(pxx(12), pxy(48 + total_h + 5), OSF_MENU, GREY, "PDFs and pictures: only by their title.");
    if(more_files && 48 + total_h + 46 <= FR_H) os_text(pxx(12), pxy(48 + total_h + (pics ? 25 : 5)), OSF_MENU, GREY, MORE_FILES);
}

static char key_letter(int k)
{
    static int const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
    return 0;
}

/* V200NOTEFIND: a word asked for: letters, digits, [.] a space (said under the line) */
static bool popup_words(char const *label, char w[24], void (*behind)(void))
{
    popup_filename_foot = "[.]: a space between two words";
    popup_filename_space = true;
    bool ok = popup_filename(label, w, 22, behind);
    popup_filename_space = false;
    popup_filename_foot = NULL;
    cudb_query_t q;
    return ok && cudb_query(w, &q);
}

static void search(char first)
{
    char w[24] = { 0 };
    if(first) w[0] = first;
    /* (popup_filename starts empty: a first letter is typed for it) */
    if(!popup_words("Search:", w, redraw_list)) return;
    snprintf(word, sizeof word, "%s", w);
    sel = top = 0;
    filter();
}

static bool delete_entry(cudb_entry_t const *e)
{
    char path[LONG_PATH];
    if(e->line >= 0) {
        /* named by its folder's INDEX.TXT: the line goes too */
        path_of(e->where, "INDEX.TXT", path, sizeof path);
        int n = 0;
        char *b = load(path, CUDB_INDEX_MAX, &n, NULL);
        if(!b) return false;
        char *out = malloc(n + 1);
        if(!out) { free(b); return false; }
        int m = cudb_index_drop(b, n, e->line, out);
        file_write_exact(path, out, m);
        free(out);
        free(b);
    }
    path_of(e->where, e->file, path, sizeof path);
    /* the file goes unless another entry names it too */
    int uses = 0;
    for(int i = 0; i < nent; i++) if(ent[i].where == e->where && !cudb_natcmp(ent[i].file, e->file)) uses++;
    if(uses <= 1) file_delete(path);
    return true;
}

/* the lit file, asked first. CRITSUBJECTSFIX: which file, as the OS names one before "Overwrite OK?"; DEL asks too */
static void delete_lit(void)
{
    static char const *const ok[2] = { "OK", "Cancel" };
    char name[2 * CUDB_TITLE + 4], ask[2 * CUDB_TITLE + 16];
    snprintf(name, sizeof name, "%s", ent[shown[sel]].title);
    cut_to(name, 270);
    snprintf(ask, sizeof ask, "[%s]\nDelete?", name);
    if(popup_ask(ask, ok, 2, redraw_list) != 0) return;
    delete_entry(&ent[shown[sel]]);
    read_index(false);
    filter();
}

static void tools(void)
{
    static char const *const t[3] = { "Search", "Delete", "Add files" };
    popitem_t it[4] = { { t[0], NULL, 0 }, { t[1], NULL, 0 }, { t[2], NULL, 0 }, { "New Document", NULL, 0 } };     /* V210DOC */
    /* V103THEME: the whole frame, as the Periodic Table's and Physical Constants' Tools (the list
       popup's picture was measured over a tab bar, and a piece of the tab showed at its foot here) */
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list("Tools", it, DOCS_ON ? 4 : 3, 0, redraw_list);
    popup_whole_frame = whole;
    if(r == 0 && nent) search(0);
    if(r == 1 && nshown) delete_lit();
    if(r == 2) add_files_screen();
    if(r == 3 && PART_READY(docs, redraw_list)) {
        int made = doc_new(redraw_list);
        if(made == 2) go_home = true;
        if(made) { read_index(false); filter(); }
    }
}

static void view(cudb_entry_t const *e);
static void view_row(int r);
static void pic_cache_free(void);

/* V101INST: what this CG100+ reads, for the Casio Unlocked installer (src/myfiles.rs reads_folder):
   "CU-MYFILES 1" means the "My files" folder, files as they are. A CG100+ without it (1.0.0 to 1.0.2)
   reads only \CUDB\, so the installer converts files for that one instead. Keep it in every build. */
static char const cudb_caps[] = "CU-MYFILES 1";

/* true: HOME was pressed (go to HOME) */
/* V110SEARCH: the file of that title opened in its viewer, as from My files' list (BACK leaves); true: HOME */
static char const *open_title;
static char open_word[CUDB_WHAT];

bool cudb_run(void)
{
    /* the marker stays in the binary (LTO and --gc-sections would drop an unused one) */
    __asm__ volatile("" : : "r"(cudb_caps));
    char const *t = open_title;
    open_title = NULL;
    key_wait_release();
    go_home = false;
    ent = malloc(CUDB_LIST * sizeof *ent);
    shown = malloc(CUDB_LIST * sizeof *shown);
    if(!ent || !shown) { free(ent); free(shown); ent = NULL; shown = NULL; return false; }
    sel = top = 0;
    from_home = open_word[0] != 0;
    strcpy(word, open_word);
    open_word[0] = 0;
    read_index(false);
    /* V101FILES: the folder is there to be found on a computer. (V103PERF: with a file in it, it is: asking the OS takes 50 ms) */
    bool there = false;
    for(int i = 0; i < nent; i++) there |= ent[i].where == 1;
    if(!there) file_mkdir(MYF_DIR);
    if(from_home) draw_list();              /* (what a long search is said over) */
    filter();
    if(from_home && !word[0]) t = "";       /* stopped: HOME's search again */
    for(int i = 0; t && i < nent; i++) if(!strcmp(ent[i].title, t)) { view(&ent[i]); break; }    /* V110SEARCH */
    while(!t) {
        draw_list();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; break; }
        if(k == K_BACK) {
            if(word[0] && !from_home) { word[0] = 0; filter(); continue; }
            break;
        }
        if(k == K_UP && nshown) sel = list_step(k, sel, nshown);
        if(k == K_DOWN && nshown) sel = list_step(k, sel, nshown);
        sel = list_page(k, sel, top, rows_seen(), nshown);
        if((k == K_OK || k == K_EXE || k == K_RIGHT) && nshown) {
            view_row(sel);
            if(go_home) break;
        }
        else if((k == K_OK || k == K_EXE) && !nent) add_files_screen();
        if(go_home) break;
        if(k == K_TOOLS) tools();
        if(k == K_DEL && nshown) delete_lit();
        if(go_home) break;
        char c = key_letter(k);
        if(c && nent) search(c);
    }
    pic_cache_free();
    free(ent);
    free(shown);
    free(inside);
    ent = NULL;
    shown = NULL;
    inside = NULL;
    from_home = false;
    return go_home;
}
/* V200NOTEFIND: HOME's search, its last row: the list searched for w; BACK leaves */
bool cudb_search(char const *w)
{
    snprintf(open_word, sizeof open_word, "%s", w);
    return cudb_run();
}
bool cudb_open_title(char const *title) { open_title = title; return cudb_run(); }

/* Memory's file explorer: a file of any folder in its viewer (name: as file_find_all gives it). true: HOME */
bool cudb_open_path(char const *path, char const *name, void (*behind)(void))
{
    cudb_entry_t e;
    int raw, type = cudb_kind_of(name, true, &raw);
    if(type < 0) return false;
    memset(&e, 0, sizeof e);
    e.type = (uint8_t)type;
    e.raw = (uint8_t)raw;
    e.line = -1;
    snprintf(e.file, sizeof e.file, "%s", name);
    cudb_title_of(name, e.title, sizeof e.title);
    own_path = path;
    own_behind = behind;
    go_home = false;
    view(&e);
    pic_cache_free();
    own_path = NULL;
    own_behind = NULL;
    return go_home;
}

/* V110SEARCH: HOME's search: every title on My files' list (Casio text), in one malloc'd block (the pointers,
   then the titles); the count */
int cudb_texts;                             /* V200NOTEFIND: ... and how many of them have a text to look in */
int cudb_search_titles(char ***out)
{
    cudb_texts = 0;
    *out = NULL;
    if(ent) return 0;                       /* (My files is open: not from HOME) */
    ent = malloc(CUDB_LIST * sizeof *ent);
    if(!ent) return 0;
    if(!read_index(true)) { free(ent); ent = NULL; nent = 0; return -1; }
    size_t size = nent * sizeof(char *);
    for(int i = 0; i < nent; i++) { size += strlen(ent[i].title) + 1; cudb_texts += has_text(&ent[i]); }
    char **t = malloc(size + 1);
    int n = t ? nent : 0;
    for(int i = 0; i < n; i++) { t[i] = i ? t[i - 1] + strlen(t[i - 1]) + 1 : (char *)(t + n); strcpy(t[i], ent[i].title); }
    free(ent);
    ent = NULL;
    nent = 0;
    *out = t;
    return n;
}

//--- Viewers: shared -----------------------------------------------------------------

static char const *vtitle;
static void status_title(char const *more)
{
    char t[96];
    int n = lang_cur ? snprintf(t, sizeof t, LANG_RAW("")) : 0;     /* V200LANG: (a file's own title) */
    if(more && more[0]) snprintf(t + n, sizeof t - n, "%s  %s", vtitle, more);
    else snprintf(t + n, sizeof t - n, "%s", vtitle);
    db_status(t);
}

static int view_key(void)
{
    int k = key_wait();
    if(k == K_HOME) go_home = true;
    return k;
}

/* V200NOTEFIND: Find in what is open. what: as typed; hits: its places in order; now: the one shown (-1: none) */
static char open_at_word[CUDB_WHAT];        /* the viewer opens at this word ("": as always), from byte open_at on */
static int32_t open_at;
static struct { char what[CUDB_WHAT]; cudb_hit_t *hits; int n, now; } fnd;
#define MARK 0x9e9f                         /* a place found: Casio's icons' light blue; the one shown: black */

static void find_forget(void)
{
    free(fnd.hits);
    memset(&fnd, 0, sizeof fnd);
    fnd.now = -1;
}
/* the bar while a word is marked: "CHAIN RULE  2 of 7  [OK]:Next" */
static void find_status(void)
{
    char t[CUDB_WHAT + 60], of[24], tail[60];
    snprintf(of, sizeof of, "%d of %d", fnd.now + 1, fnd.n);
    int k = snprintf(tail, sizeof tail, "  %s", TR(of));
    if(fnd.n > 1) snprintf(tail + k, sizeof tail - k, "  %s", TR("[OK]:Next"));
    char w[CUDB_WHAT + 4];
    snprintf(w, sizeof w, "%s", in_capitals(fnd.what));
    cut_to(w, at_right(376) - 40 - os_text_raw_width(OSF_MENU, tail));
    snprintf(t, sizeof t, LANG_RAW("%s%s"), w, tail);
    db_status(t);
}
/* TOOLS, and the keys that go from place to place: 1 the next, -1 the one before, 2 a new word is in w, 0 neither; text (V200FONT: its letters
   are readtext.h's): TEXT_SIZE: another size, by [+], [-] or TOOLS    last: more stands last */
#define TEXT_SIZE 3
static int find_key(int k, char w[24], void (*behind)(void), popitem_t const *more, bool last, bool text, int *picked)
{
    *picked = 0;
    if(text && rt_key(k)) return TEXT_SIZE;
    if(fnd.n && (k == K_OK || k == K_EXE || k == K_NEXTTAB)) return 1;
    if(fnd.n && k == K_PREVTAB) return -1;
    if(k != K_TOOLS) return 0;
    popitem_t it[5];
    int n = 0;
    if(more && !last) it[n++] = *more;               /* (first, where it was before there was a Find) */
    int const f = n;
    it[n++] = (popitem_t){ "Find", NULL, 0 };
    if(fnd.n > 1) { it[n++] = (popitem_t){ "Find Next", NULL, 0 }; it[n++] = (popitem_t){ "Find Previous", NULL, 0 }; }
    int const size = text && rt_sized() ? n : -2;
    if(size > 0) it[n++] = rt_item();
    if(more && last) it[n++] = *more;
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list("Tools", it, n, 0, behind);
    popup_whole_frame = whole;
    if(r == size) return rt_choose(behind) ? TEXT_SIZE : 0;
    if(more && last && r == n - 1) { *picked = 1; return 0; }
    if(r >= 0 && r < f) *picked = 1;
    if(r < f) return 0;
    if(r > f) return r == f + 1 ? 1 : -1;
    memset(w, 0, 24);
    return popup_words("Find:", w, behind) ? 2 : 0;
}
static void find_step(int d) { fnd.now = (fnd.now + d + fnd.n) % fnd.n; }
/* a search's answer: its places (n of them) are the ones marked, or it says there are none; true: marked */
static bool find_take(char const *w, cudb_hit_t *hits, int n, void (*behind)(void))
{
    if(n <= 0) {
        if(n < 0) popup_message("Not enough memory", NULL, behind);
        else popup_message("Not found", in_capitals(w), behind);
        return false;
    }
    find_forget();
    snprintf(fnd.what, sizeof fnd.what, "%s", w);
    fnd.hits = hits;
    fnd.n = n;
    fnd.now = 0;
    return true;
}

//--- note / sheet --------------------------------------------------------------------

typedef struct { int32_t at; int16_t len; uint8_t kind; uint8_t font; int16_t w; int16_t math; } atom_t;
typedef struct { int32_t a0; int16_t na; uint8_t kind; uint8_t first; int16_t h, base; int32_t y, at; int16_t blk; } vrow_t;      /* base: the letters' base line from its top; at: its line's first byte */

static char *nb;                    /* the text */
static int nn;
static atom_t *atoms;
static int natoms, cap_atoms;
static vrow_t *vrows;
static int nvrows, cap_vrows;
static expr_t **maths;
static int nmaths, cap_maths;

/* V210NOTES: drawings and tables, one row each (vrow_t.blk; -1: none; a formula's: BK_GIVEN, BK_LEARN), and a subject's note's own things:
   on: this page is one; lit: the row the keys are for; cover: the words to know are covered, up to those shown (group: an atom's, from 1 on) */
enum { BK_GIVEN = -3, BK_LEARN = -2 };
static nfig_t **blocks;
static int nblocks, cap_blocks;
static struct nt { bool on, cover; int lit, group, shown; } nt;

static bool grow(void **p, int *cap, int n, int size)
{
    if(n < *cap) return true;
    int c = *cap ? *cap * 2 : 256;
    void *q = realloc(*p, (size_t)c * size);
    if(!q) return false;
    *p = q;
    *cap = c;
    return true;
}

/* the Casio text of bytes [at, at+len) of the note */
static void casio_of(int at, int len, char *out, int size)
{
    cudb_text(nb + at, len, out, size);
}

static int indent_of(int kind) { return kind == ML_BULLET || kind == ML_TICK || kind == ML_CROSS ? 20 : kind == ML_QUOTE || kind == ML_LINK ? 14 : kind == ML_NUMBER ? 4 : 4; }
static int row_h(int kind) { int const h = rt_high(); return kind == ML_H1 ? h + 4 : kind == ML_H2 ? h + 2 + 4 * nt.on : kind == ML_LINK ? h + 6 : kind == ML_GAP ? h * 2 / 5 : kind == ML_RULE ? 10 : h; }
#define MATH_BASE 20                        /* the base line of the maths font, from its line's top */
static int math_base(int i) { return maths[i]->small ? 15 : MATH_BASE; }         /* (V210NOTES: a subject's note has its maths in lines of words small) */

static int row_at, row_base;                /* for the rows added now */
static bool add_row(int a0, int na, int kind, bool first, int h)
{
    if(!grow((void **)&vrows, &cap_vrows, nvrows, sizeof *vrows)) return false;
    vrow_t *r = &vrows[nvrows];
    r->a0 = a0; r->na = (int16_t)na; r->kind = (uint8_t)kind; r->first = first; r->h = (int16_t)h;
    r->base = (int16_t)row_base; r->at = row_at; r->blk = -1;
    r->y = nvrows ? vrows[nvrows - 1].y + vrows[nvrows - 1].h : 0;
    nvrows++;
    return true;
}

static bool add_atom(int at, int len, int font, int w, int math)
{
    if(!grow((void **)&atoms, &cap_atoms, natoms, sizeof *atoms)) return false;
    atoms[natoms++] = (atom_t){ at, (int16_t)len, (uint8_t)nt.group, (uint8_t)font, (int16_t)w, (int16_t)math };
    return true;
}

/* CRITSUBJECTSFIX: a word from s to e, a web address say, wider than the page: where its part that fits ends */
static int word_part(int s, int e, int font, int width)
{
    char t[160];
    /* (a character is 18 pixels at most, and most words are short) */
    if(e - s < 16) return e;
    int k = s, got = cudb_text(nb + s, e - s, t, sizeof t);
    if(s + got >= e && rt_width(t, font == F_BOLD) <= width) return e;
    int const more = rt_width("", font == F_BOLD);        /* (what bold adds once a word) */
    int w = more, n;
    while(k < e) {
        char c[5];
        int len = cudb_next(nb + k, e - k, c, &n);
        c[n] = 0;
        w += rt_width(c, font == F_BOLD) - more;
        if(w > width || (k > s && k + len - s > 100)) break;
        k += len;
    }
    return k > s ? k : e;
}

static int groups;                          /* V210NOTES: how many places can be covered */
/* one source line's atoms: words (a word with the spaces after it) and maths */
static void line_atoms(int at, int n, bool sheet, int kind)
{
    cudb_run_t runs[64];
    int nr = cudb_runs(nb + at, n, sheet, runs, 64);
    bool heading = kind == ML_H1 || kind == ML_H2;
    int const in = nt.group, all = nt.on ? groups : 0;
    for(int r = 0; r < nr; r++) {
        int s = at + runs[r].at, e = s + runs[r].len;
        if(!in) nt.group = nt.on && runs[r].kind == RUN_BOLD && !heading && kind != ML_LINK && all < 250 ? ++groups : 0;
        if(runs[r].kind == RUN_MATH) {
            expr_t *x = cudb_math(nb + s, runs[r].len);
            if(x && grow((void **)&maths, &cap_maths, nmaths, sizeof *maths)) {
                int w, up, down;
                if(nt.on) m2_set_small(x);
                m2_measure(x, &w, &up, &down);
                maths[nmaths] = x;
                add_atom(s, runs[r].len, F_MATH, (int16_t)(w + 4), nmaths++);
                continue;
            }
            if(x) m2_free(x);
            s--, e++;                       /* not maths: the text, dollars and all */
        }
        int font = runs[r].kind == RUN_BOLD || heading ? F_BOLD : F_TEXT;
        while(s < e) {
            int w0 = s;
            while(s < e && nb[s] != ' ') s++;
            int w1 = word_part(w0, s, font, VIEW_W - 10 - indent_of(kind));
            if(w1 < s) s = w1;              /* (the rest of it is the next atom) */
            while(s < e && nb[s] == ' ') s++;
            char t[160];
            casio_of(w0, s - w0, t, sizeof t);
            add_atom(w0, s - w0, font, rt_width(t, font == F_BOLD), -1);
        }
    }
    nt.group = 0;
}

static void layout_free(void)
{
    for(int i = 0; i < nmaths; i++) m2_free(maths[i]);
    for(int i = 0; i < nblocks; i++) nfig_close(blocks[i]);
    free(blocks); blocks = NULL;
    nblocks = cap_blocks = groups = 0;
    free(maths); free(atoms); free(vrows);
    maths = NULL; atoms = NULL; vrows = NULL;
    nmaths = natoms = nvrows = cap_maths = cap_atoms = cap_vrows = 0;
}
static void note_free(void)
{
    layout_free();
    free(nb);
    nb = NULL;
}

/* CRITSUBJECTSFIX: nothing to see in it: no words, no maths, no rule */
static bool note_empty(void)
{
    for(int i = 0; i < natoms; i++) if(atoms[i].font == F_MATH || atoms[i].w > 1) return false;
    for(int i = 0; i < nvrows; i++) if(vrows[i].kind == ML_BLOCK) return false;       /* (a table alone) */
    for(int r = 0; r < nvrows; r++) if(vrows[r].kind == ML_RULE) return false;
    return true;
}

/* V210NOTES: a drawing (between ```fig and ```) or, in a subject's note, a table (lines with a |) that starts at byte at: a row of its own.
   The byte after it, or 0: neither. Without the part that draws them a note goes on behind it */
#define FENCE "```"
/* | a | b |: it begins and ends with one, and has another between them (|x| = 2 and |z − a| = r are words) */
static bool table_row(int at)
{
    int e = at, bars = 0;
    for(; e < nn && nb[e] != '\n' && nb[e] != '\r'; e++) bars += nb[e] == '|' && (e == at || nb[e - 1] != '\\');
    while(e > at && nb[e - 1] == ' ') e--;
    return e > at && nb[at] == '|' && nb[e - 1] == '|' && bars > 2;
}
static int block_at(int at)
{
    int kind = NF_FIG, s, e, a = at + 3;
    #define EOL(i) while(i < nn && nb[i] != '\n') i++
    bool const code = nt.on && nn - at > 7 && !memcmp(nb + at, FENCE "code", 7);
    if(code || (nn - at > 6 && !memcmp(nb + at, FENCE "fig", 6))) {
        kind = code ? NF_CODE : NF_FIG;
        a = s = at + 6 + code;
        EOL(s);
        for(e = s; e < nn && !(nb[e] == '\n' && nn - e > 3 && !memcmp(nb + e + 1, FENCE, 3)); ) e++;
        if(e >= nn) return 0;
        s += code && s < e;
        at = e + 4;
        EOL(at);
    }
    else if(nt.on && table_row(at)) {
        kind = NF_TABLE;
        s = at;
        for(e = at; e < nn && table_row(e); e += e < nn) EOL(e);
        at = e == nn && nb[e - 1] != '\n' ? nn : e - 1;     /* (the text can end in it, eActivity's lines do) */
    }
    else return 0;
    if(!PART_QUIET(nview)) return at;
    int l = a;
    while(l < s && nb[l] != '\r') l++;
    nfig_t *f = nfig_open(kind, nb + a, l - a, nb + s, e - s, VIEW_W - 22);
    if(!f) return at;
    if(!grow((void **)&blocks, &cap_blocks, nblocks, sizeof *blocks)) { nfig_close(f); return at; }
    blocks[nblocks] = f;
    if(!add_row(natoms, 0, ML_BLOCK, true, nfig_high(f))) { nfig_close(f); return at; }
    vrows[nvrows - 1].blk = (int16_t)nblocks++;
    return at;
}
/* the kinds of line that only a subject's note has */
static int own_kind(char const *s, int n, int kind, int *body)
{
    if(n > 2 && (*s == '+' || *s == '!') && s[1] == ' ') { *body = 2; return *s == '+' ? ML_TICK : ML_CROSS; }
    if(n > 4 && *s == '[' && s[n - 1] == ')') for(int i = 1; i < n - 2; i++) if(s[i] == ']' && s[i + 1] == '(') { *body = 1; return ML_LINK; }
    if(n > 9 && *s == '$' && s[1] == '$' && s[n - 1] == 'n' && (!memcmp(s + n - 8, "$$ given", 8) || !memcmp(s + n - 8, "$$ learn", 8))) { *body = 2; return ML_MATH; }
    if(kind == ML_TEXT) for(int i = 1; i + 4 < n; i++) if(!memcmp(s + i, " :: ", 4)) return ML_TERM;
    return kind;
}

#define GIVEN_W 60                          /* what the mark "Given" takes at the right */
#define NUMBER_IN 16                        /* a note's numbered line goes on under its words */
/* "s⁻¹": stays with the word before it */
static bool unit_at(int i)
{
    if(atoms[i].font == F_MATH || atoms[i].len > 12) return false;
    for(int k = 0; k + 2 < atoms[i].len; k++) if(!memcmp(nb + atoms[i].at + k, "\xe2\x81\xbb", 3)) return true;
    return false;
}

/* lay out the whole text: atoms, then rows of at most the width */
static bool note_layout(bool sheet, bool cut)
{
    int at = 0;
    int width = VIEW_W - 10;
    rt_page();
    while(at <= nn) {
        row_at = at;
        row_base = rt_base();
        int e = at;
        while(e < nn && nb[e] != '\n' && nb[e] != '\r') e++;
        int body, kind, past = block_at(at);
        if(past) { if(past >= nn) break; at = past + 1; continue; }
        kind = cudb_md_kind(nb + at, e - at, sheet, &body);
        if(nt.on) kind = own_kind(nb + at, e - at, kind, &body);
        if(kind == ML_GAP || kind == ML_RULE) { if(!add_row(natoms, 0, kind, true, row_h(kind))) return false; }
        else if(kind == ML_MATH) {
            int a0 = natoms, end = e;
            while(end > at && nb[end - 1] != '$') end--;
            int s = at + body, len = end - 2 - s;
            expr_t *x = cudb_math(nb + s, len);
            if(x && grow((void **)&maths, &cap_maths, nmaths, sizeof *maths)) {
                int w, up, down;
                m2_measure(x, &w, &up, &down);
                bool const mark = nt.on && end < e;
                if(nt.on && w > VIEW_W - 12) { m2_set_small(x); m2_measure(x, &w, &up, &down); }
                maths[nmaths] = x;
                add_atom(s, len, F_MATH, w, nmaths++);
                if(!add_row(a0, 1, ML_MATH, true, up + down + 6 + (mark && w > VIEW_W - 12 - GIVEN_W) * 18)) return false;
                if(nt.on && end < e) vrows[nvrows - 1].blk = nb[e - 1] == 'n' ? BK_LEARN + (nb[e - 2] != 'r') * (BK_GIVEN - BK_LEARN) : -1;
            }
            else {
                if(x) m2_free(x);
                kind = ML_TEXT;
                body = 0;
                goto text;
            }
        }
        else {
text:;
            int a0 = natoms;
            if(kind == ML_LINK) { int l = at + body; while(nb[l] != ']') l++; line_atoms(at + body, l - at - body, sheet, kind); }
            else if(kind == ML_TERM) {      /* the word, then what it means, which is covered as a whole */
                int l = at + body;
                while(memcmp(nb + l, " :: ", 4)) l++;
                line_atoms(at + body, l - at - body, sheet, ML_H2);
                line_atoms(l + 2, 2, sheet, ML_H2);
                nt.group = groups < 250 ? ++groups : 0;
                line_atoms(l + 4, e - l - 4, sheet, kind);
            }
            else line_atoms(at + body, e - at - body, sheet, kind);
            int indent = indent_of(kind), x = indent, start = a0, h = row_h(kind), below = h - row_base;
            bool first = true;
            if(natoms == a0) { if(!add_row(a0, 0, kind, true, h)) return false; }
            for(int i = a0; i < natoms; i++) {
                int w = atoms[i].w;
                if(x + w > width && i > start) {
                    if(nt.on && i > start + 1 && unit_at(i)) w = atoms[--i].w;
                    if(!add_row(start, i - start, kind, first, row_base + below)) return false;
                    first = false;
                    start = i;
                    x = indent + (nt.on && kind == ML_NUMBER) * NUMBER_IN;
                    row_base = rt_base();
                    below = h - row_base;
                }
                if(atoms[i].font == F_MATH) {       /* (V200FONT: on the words' base line; a formula too wide for the row made this one higher, not its own) */
                    int ww, up, down;
                    m2_measure(maths[atoms[i].math], &ww, &up, &down);
                    int const mb = math_base(atoms[i].math);
                    if(up + mb + 1 > row_base) row_base = up + mb + 1;
                    if(down - mb + 1 > below) below = down - mb + 1;
                }
                x += w;
            }
            if(natoms > start) { if(!add_row(start, natoms - start, kind, first, row_base + below)) return false; }
        }
        if(e >= nn) break;
        at = e + (e + 1 < nn && nb[e] == '\r' && nb[e + 1] == '\n' ? 2 : 1);
        if(nvrows > 20000) break;
    }
    if(cut) {
        static char const note[] = "(cut: over 64 KB)";
        (void)note;
        add_row(natoms, 0, ML_GAP, true, 20);
    }
    return true;
}

/* the places found in atom a (its text t, drawn at x): each on light blue, the one shown in white on black */
static void draw_marks(atom_t const *a, char const *t, int x, int y, int h, uint16_t col)
{
    int lo = 0, hi = fnd.n;
    while(lo < hi) { int m = (lo + hi) / 2; if(fnd.hits[m].at + fnd.hits[m].len <= a->at) lo = m + 1; else hi = m; }
    int y0 = y < TOP ? TOP : y;
    if(a->font == F_MATH) {                 /* (a formula: all of it, the one shown in a frame) */
        bool any = lo < fnd.n && fnd.hits[lo].at < a->at + a->len, now = false;
        for(int i = lo; i < fnd.n && fnd.hits[i].at < a->at + a->len; i++) now |= i == fnd.now;
        if(!any) return;
        if(now) fill(x - 1, y0, x + a->w, y + h, OS_BLACK);
        fill(x + now, y0 + now, x + a->w - 1 - now, y + h - now, MARK);
        return;
    }
    for(int i = lo; i < fnd.n && fnd.hits[i].at < a->at + a->len; i++) {
        int s = fnd.hits[i].at - a->at, e = s + fnd.hits[i].len;
        if(s < 0) s = 0;
        if(e > a->len) e = a->len;
        char p[160];
        casio_of(a->at, s, p, sizeof p);
        int x0 = x + rt_width(p, a->font == F_BOLD) - rt_width("", a->font == F_BOLD);
        casio_of(a->at + s, e - s, p, sizeof p);
        int x1 = x0 + rt_width(p, a->font == F_BOLD) - 1;
        bool now = i == fnd.now;
        fill(x0, y0, x1, y + h, now ? OS_BLACK : MARK);
        if(now) theme_sel_rect(pxx(x0), pxy(y0), pxx(x1), pxy(y + h));
        rt_text(pxx(x0), pxy(y), now ? OS_WHITE : col, p, a->font == F_BOLD);
    }
    (void)t;
}

/* V210NOTES: a link's row, a tick or a cross before a line, "in the booklet" or "learn it" beside a formula */
static void link_row(int y, int h, bool lit)
{
    int const x1 = VIEW_W - 12, y0 = y + 1, y1 = y + h - 2;
    fill(6, y0, x1, y1, lit ? OS_BLACK : GREY);
    if(lit) theme_sel_rect(pxx(6), pxy(y0), pxx(x1), pxy(y1));
    else fill(7, y0 + 1, x1 - 1, y1 - 1, OS_WHITE);
    for(int i = 0; i < 5; i++) fill(x1 - 12 + i, y + h / 2 - 5 + i, x1 - 12 + i, y + h / 2 + 4 - i, lit ? OS_WHITE : BLUE);
}
static void tick_mark(int x, int y, bool ok)
{
    uint16_t const c = ok ? theme_cur ? 0x07e0 : 0x0480 : theme_cur ? 0xf800 : 0xd000;
    for(int i = 0; i < (ok ? 11 : 9); i++) {
        if(ok) { int const h = i < 4 ? 5 + i : 11 - i + 0; fill(x + i, y + h, x + i, y + h + 2, c); }
        else { fill(x + i, y + 1 + i, x + i + 1, y + 1 + i, c); fill(x + i, y + 9 - i, x + i + 1, y + 9 - i, c); }
    }
}
static void given_mark(int y, bool given)
{
    char const *s = given ? "Given" : "Learn";
    int const w = rt_label_width(s, false), x = VIEW_W - 16 - w;
    fill(x - 5, y - 8, x + w + 4, y + 8, given ? GREY : BLUE);
    fill(x - 4, y - 7, x + w + 3, y + 7, OS_WHITE);
    rt_label(pxx(x), pxy(y - 7), given ? GREY : BLUE, s, false);
}

/* the rows, the first of them at y0, between the status bar and row last (TO_PAGE: the page's end) */
static void draw_rows(int y0, int last)
{
    int const width = VIEW_W - 10, end = last < 0 ? FR_H : last + 1;
    /* the first row on screen */
    int lo = 0, hi = nvrows - 1;
    while(lo < hi) { int m = (lo + hi + 1) / 2; if(vrows[m].y <= TOP - y0) lo = m; else hi = m - 1; }
    m2_clip(pxy(TOP), pxy(end - 1));
    for(int r = lo; r < nvrows; r++, page_row_end()) {
        vrow_t const *v = &vrows[r];
        int y = y0 + v->y;
        if(y >= end) break;
        if(!page_row(y, v->h, TOP, last)) continue;
        int x = indent_of(v->kind) + (nt.on && v->kind == ML_NUMBER && !v->first) * NUMBER_IN;
        if(v->kind == ML_RULE) { if(y + 5 >= TOP) fill(4, y + 5, width, y + 5, GREY); continue; }
        if(v->kind == ML_BLOCK) { nfig_draw(blocks[v->blk], pxx(12), pxy(y + 2), nt.on && r == nt.lit); continue; }
        if(v->kind == ML_LINK) link_row(y, v->h, r == nt.lit);
        if((v->kind == ML_TICK || v->kind == ML_CROSS) && v->first) tick_mark(4, y + v->base - 11, v->kind == ML_TICK);
        if(v->blk == BK_GIVEN || v->blk == BK_LEARN) given_mark(atoms[v->a0].w > VIEW_W - 12 - GIVEN_W ? y + v->h - 10 : y + v->h / 2, v->blk == BK_GIVEN);
        if(v->kind == ML_QUOTE) fill(4, y < TOP ? TOP : y, 5, y + v->h - 1, LIGHT);
        if(v->kind == ML_BULLET && v->first && y + v->base - 7 >= TOP) fill(8, y + v->base - 7, 11, y + v->base - 4, OS_BLACK);
        if(v->kind == ML_MATH && v->na == 1) {
            atom_t const *a = &atoms[v->a0];
            int w, up, down;
            m2_measure(maths[a->math], &w, &up, &down);
            int mx = (VIEW_W - w) / 2;
            if((v->blk == BK_GIVEN || v->blk == BK_LEARN) && w <= VIEW_W - 12 - GIVEN_W && mx + w > VIEW_W - 8 - GIVEN_W) mx = VIEW_W - 8 - GIVEN_W - w;      /* (beside its mark) */
            if(fnd.n) draw_marks(a, NULL, mx - 2, y, v->h - 1, 0);
            m2_draw(maths[a->math], mx, y + 3 + up, NULL);
            continue;
        }
        for(int i = 0; i < v->na; i++) {
            atom_t const *a = &atoms[v->a0 + i];
            if(a->font == F_MATH) {
                if(nt.cover && a->kind > nt.shown) { fill(x, y + v->base - 14, x + a->w - 3, y + v->base + 2, a->kind == nt.shown + 1 ? 0x7bef : LIGHT); x += a->w; continue; }
                if(fnd.n) draw_marks(a, NULL, x, y, v->h - 1, 0);
                m2_draw(maths[a->math], x + 2, y + v->base - math_base(a->math), NULL);
                x += a->w;
                continue;
            }
            char t[160];
            casio_of(a->at, a->len, t, sizeof t);
            uint16_t col = v->kind == ML_H1 || (nt.on && v->kind == ML_H2) ? BLUE : v->kind == ML_LINK && r == nt.lit ? OS_WHITE : OS_BLACK;
            /* a word wider than the screen: cut where it must */
            int yy = y + v->base - rt_base() + (v->kind == ML_LINK ? 3 : nt.on && v->kind == ML_H2 ? 3 : 0);
            if(nt.cover && a->kind > nt.shown) {        /* covered: as long as what is under it, the next to come out darker */
                fill(x, yy + 1, x + a->w - 3, yy + rt_high() - 2, a->kind == nt.shown + 1 ? 0x7bef : LIGHT);
                x += a->w;
                continue;
            }
            rt_text(pxx(x), pxy(yy), col, t, a->font == F_BOLD);
            if(fnd.n) draw_marks(a, t, x, yy, rt_sized() ? rt_high() - 1 : 18, col);
            x += a->w;
        }
    }
    m2_clip(0, DHEIGHT - 1);
}
static void draw_note(int scroll, bool cut)
{
    rt_page();
    os_clear();
    if(fnd.n) find_status();
    else status_title(NULL);
    draw_rows(TOP - scroll, TO_PAGE);
    if(cut && nvrows) {
        int y = TOP + vrows[nvrows - 1].y - scroll;
        if(y >= TOP && y < FR_H) os_text(pxx(4), pxy(y + 1), OSF_MENU, GREY, "(cut: over 64 KB)");
    }
    if(note_empty()) os_text(pxx(12), pxy(TOP + 8), OSF_MENU, GREY, "This note is empty.");
    int total = nvrows ? vrows[nvrows - 1].y + vrows[nvrows - 1].h : 0;
    if(total > VIEW_H) scrollbar(total, scroll, VIEW_H, TOP + 2, VIEW_H - 4);
    rt_sign();
}
/* the byte of the note that is at the top of the screen, and the row's top that has a byte */
static int row_byte(int r) { return vrows[r].na ? atoms[vrows[r].a0].at : vrows[r].at; }
static int note_byte(int scroll)
{
    int r = 0;
    while(r < nvrows - 1 && vrows[r].y + vrows[r].h <= scroll) r++;
    return scroll && nvrows ? row_byte(r) : 0;
}
static int note_y(int at)
{
    int r = nvrows - 1;
    while(r > 0 && row_byte(r) > at) r--;
    return at && nvrows ? vrows[r].y : 0;
}
/* V200FONT: other letters: laid out again, and what was at the top of the screen is there again. false: no memory for it */
static bool note_again(bool sheet, bool cut, int *scroll)
{
    int const at = rt_hold(note_byte(*scroll));
    layout_free();
    if(!note_layout(sheet, cut)) return false;
    *scroll = note_y(at);
    return true;
}

/* V200NOTEFIND: the open note: what its popups are drawn over, and Find in it */
static int note_scroll;
static bool note_cut;
static void draw_note_again(void) { draw_note(note_scroll, note_cut); }

/* the last atom that starts at byte at or before */
static int atom_at(int at)
{
    int lo = 0, hi = natoms - 1;
    while(lo < hi) { int m = (lo + hi + 1) / 2; if(atoms[m].at <= at) lo = m; else hi = m - 1; }
    return lo;
}
/* the place shown is on the screen: a third down when it was not */
static void note_to_hit(int maxs)
{
    int a = atom_at(fnd.hits[fnd.now].at), lo = 0, hi = nvrows - 1;
    while(lo < hi) { int m = (lo + hi + 1) / 2; if(vrows[m].a0 <= a) lo = m; else hi = m - 1; }
    while(lo > 0 && (!vrows[lo].na || a < vrows[lo].a0)) lo--;
    vrow_t const *v = &vrows[lo];
    if(v->y < note_scroll || v->y + v->h > note_scroll + VIEW_H) note_scroll = v->y - VIEW_H / 3;
    if(note_scroll > maxs) note_scroll = maxs;
    if(note_scroll < 0) note_scroll = 0;
}
/* w looked for; the place shown: the first from byte from on. all: every word must be there (else what there is) */
static bool note_find(char const *w, int type, bool all, int from, void (*behind)(void))
{
    cudb_query_t q;
    cudb_hit_t *h;
    if(!cudb_query(w, &q)) return false;
    int n = cudb_hits(nb, nn, type, &q, all, &h), k = 0;
    /* (a place in no word on the page is not one: what a line has past its 64th change of style) */
    for(int i = 0; i < n; i++) {
        int a = natoms ? atom_at(h[i].at) : 0;
        if(natoms && ((h[i].at >= atoms[a].at && h[i].at < atoms[a].at + atoms[a].len) || (a + 1 < natoms && atoms[a + 1].at < h[i].at + h[i].len))) h[k++] = h[i];
    }
    if(n > 0 && !k) { free(h); n = 0; }
    else if(n > 0) n = k;
    if(!n && !behind) return false;
    if(!find_take(w, h, n, behind)) return false;
    for(int i = 0; i < fnd.n; i++) if(fnd.hits[i].at + fnd.hits[i].len > from) { fnd.now = i; break; }
    return true;
}

static int note_max(void)
{
    int const total = nvrows ? vrows[nvrows - 1].y + vrows[nvrows - 1].h : 0;
    return total > VIEW_H ? total - VIEW_H : 0;
}
/* V210DOC: a line that is worked out ("= ") makes a note a live document: doc.c shows it, and changes any .md */
static bool is_live(void)
{
    bool eq = false, was = false;           /* an = in this line, in the one before: "y = (x+1)^2", "= x^2+2x+1" is a note's own working */
    for(int i = 0; i + 1 < nn; i++) {
        if(nb[i] == '\n') { was = eq; eq = false; }
        if(!was && nb[i] == '=' && nb[i + 1] == ' ' && (!i || nb[i - 1] == '\n' || (i == 3 && (uint8_t)nb[0] == 0xef))) return true;
        if(nb[i] == '=') eq = true;
        if(nb[i] == ']' && nb[i + 1] == '(') return true;       /* (and so does a link or a picture) */
    }
    return false;
}
//--- V210NOTES: a subject's note (docs/NOTES.md) on the same page ----------------------------------------------------------------------

static bool row_seen(int r, int scroll)     /* all of it (of a very high one its top) is on the screen */
{
    int const y = vrows[r].y - scroll;
    return y >= 0 && (y + vrows[r].h <= VIEW_H + 4 || (y < 24 && vrows[r].h > VIEW_H - 24));
}
static bool row_lights(int r) { return vrows[r].kind == ML_LINK || (vrows[r].kind == ML_BLOCK && nfig_lights(blocks[vrows[r].blk])); }
/* the next one from r on (d: 1, -1) that keys do something with and is on the screen; -1: none */
static int lit_from(int r, int d, int scroll)
{
    for(r += d; r >= 0 && r < nvrows; r += d) if(row_lights(r) && row_seen(r, scroll)) return r;
    return -1;
}
static void lit_again(int scroll, int d) { if(nt.lit < 0 || nt.lit >= nvrows || !row_seen(nt.lit, scroll)) nt.lit = d < 0 ? lit_from(nvrows, -1, scroll) : lit_from(-1, 1, scroll); }
/* covered words: the next one's row, or -1 when all are out */
static int covered_row(void)
{
    if(!nt.cover || nt.shown >= groups) return -1;
    for(int r = 0; r < nvrows; r++) for(int i = 0; i < vrows[r].na; i++) if(atoms[vrows[r].a0 + i].kind == nt.shown + 1) return r;
    return -1;
}
static void cover_all(bool on)
{
    nt.cover = on;
    nt.shown = 0;
    for(int i = 0; i < nblocks; i++) nfig_cover(blocks[i], on);
}
static int heading_pick(int scroll)         /* "Contents": the row gone to, -1 none */
{
    static char t[16][44];
    popitem_t it[16];
    int row[16], n = 0, now = 0;
    for(int r = 0; r < nvrows && n < 16; r++) if(vrows[r].kind == ML_H2 && vrows[r].first && vrows[r].na) {
        int const a = atoms[vrows[r].a0].at;
        int e = a;
        EOL(e);
        cudb_text(nb + a, e - a, t[n], sizeof *t);
        if(vrows[r].y <= scroll + VIEW_H / 2) now = n;
        row[n] = r;
        it[n] = (popitem_t){ t[n], NULL, 0 };
        n++;
    }
    if(!n) return -1;
    bool const whole = popup_whole_frame;
    popup_whole_frame = true;
    int const p = popup_list("Contents", it, n, now, draw_note_again);
    popup_whole_frame = whole;
    return p < 0 ? -1 : row[p];
}
static bool own_again(int *scroll)          /* laid out again; what was chosen in its drawings stays */
{
    int const n = nblocks, lit = nt.lit >= 0 ? vrows[nt.lit].at : -1;
    nfig_state_t *s = malloc((size_t)(n + 1) * sizeof *s);
    for(int i = 0; s && i < n; i++) nfig_keep(blocks[i], s + i);
    bool const ok = note_again(true, false, scroll);
    for(int i = 0; s && i < n && i < nblocks; i++) nfig_put(blocks[i], s + i);
    free(s);
    nt.lit = -1;
    for(int r = 0; r < nvrows && lit >= 0; r++) if(vrows[r].at == lit && row_lights(r)) { nt.lit = r; break; }
    return ok;
}
/* the lit drawing moves: only it is drawn, until a key comes */
static int lit_key(int scroll)
{
    if(nt.lit < 0 || vrows[nt.lit].kind != ML_BLOCK) return view_key();
    vrow_t const *v = &vrows[nt.lit];
    nfig_t *f = blocks[v->blk];
    int const y = TOP + v->y - scroll;
    uint32_t last = cg_ms();
    while(nfig_ms(f)) {
        int const due = (int)(last + (uint32_t)nfig_ms(f) - cg_ms());
        int const k = key_wait_timeout(due > 1 ? due : 1);
        if(k >= 0) { if(k == K_HOME) go_home = true; return k; }
        uint32_t const now = cg_ms();
        nfig_tick(f, (int)(now - last));
        last = now;
        m2_clip(pxy(TOP), pxy(FR_H - 1));
        if(page_row(y, v->h, TOP, TO_PAGE)) {
            fill(4, y, VIEW_W - 8, y + v->h - 1, OS_WHITE);
            nfig_draw(f, pxx(12), pxy(y + 2), true);
            page_row_end();
        }
        m2_clip(0, DHEIGHT - 1);
        os_update_rows(pxy(y < TOP ? TOP : y), pxy(y + v->h > FR_H ? FR_H - 1 : y + v->h - 1), pxx(4), pxx(VIEW_W - 8));
    }
    return view_key();
}

static void own_dump(void);
char const *cudb_view_text(char *text, int n, char const *title, int at, cudb_place_t *p)
{
    static char to[160];
    char const *ret = NULL;
    memset(&nt, 0, sizeof nt);
    nt.on = true;
    nt.lit = -1;
    bool const lower = m2_lower, mid = m2_small_mid, line = m2_small_line;
    m2_lower = false;                       /* T is not t here, whatever Lowercase Letters says */
    m2_small_mid = m2_small_line = true;    /* a small fraction's bar is level with the words */
    nb = text;
    nn = n;
    vtitle = title;
    note_cut = false;
    find_forget();
    if(!note_layout(true, false)) { nt.on = false; m2_lower = lower; m2_small_mid = mid; m2_small_line = line; note_free(); say("Not enough memory", NULL); return NULL; }
    int maxs = note_max(), scroll = at >= 0 ? note_y(at) : p->y;
    if(scroll > maxs) scroll = maxs;
    if(p->cover) cover_all(true);
    if(at < 0 && p->lit >= 0 && p->lit < nvrows && row_lights(p->lit)) nt.lit = p->lit;
    own_dump();
    while(1) {
        lit_again(scroll, 1);
        note_scroll = scroll;
        draw_note(scroll, false);
        dupdate();
        int k = lit_key(scroll);
        int const line = rt_high();
        if(k == K_HOME) { ret = "HOME"; go_home = false; break; }
        if(k == K_BACK || k == K_AC) break;
        if(k == K_CATALOG) { ret = "find"; break; }
        if(rt_key(k)) { if(!own_again(&scroll)) break; maxs = note_max(); if(scroll > maxs) scroll = maxs; continue; }
        if(fnd.n > 1 && (k == K_NEXTTAB || k == K_PREVTAB)) { find_step(k == K_NEXTTAB ? 1 : -1); note_to_hit(maxs); scroll = note_scroll; continue; }
        if(k == K_TOOLS) {
            popitem_t it[5] = { { "Contents", NULL, 0 }, { nt.cover ? "Show the Answers" : "Cover the Answers", NULL, 0 }, { "Find", NULL, 0 }, { "Search All Notes", NULL, 0 } };
            int m = 4;
            if(rt_sized()) it[m++] = rt_item();
            bool const whole = popup_whole_frame;
            popup_whole_frame = true;
            int const r = popup_list("Tools", it, m, 0, draw_note_again);
            popup_whole_frame = whole;
            if(r == 0) { int const h = heading_pick(scroll); if(h >= 0) { scroll = vrows[h].y; nt.lit = -1; } }
            if(r == 1) cover_all(!nt.cover);
            if(r == 2) {
                char w[24] = "";
                if(popup_words("Find:", w, draw_note_again) && note_find(w, CT_SHEET, true, note_byte(scroll), draw_note_again)) { note_to_hit(maxs); scroll = note_scroll; }
            }
            if(r == 3) { ret = "find"; break; }
            if(r == 4 && rt_choose(draw_note_again) && !own_again(&scroll)) break;
            maxs = note_max();
            if(scroll > maxs) scroll = maxs;
            continue;
        }
        nfig_t *const f = nt.lit >= 0 && vrows[nt.lit].kind == ML_BLOCK ? blocks[vrows[nt.lit].blk] : NULL;
        if(k == K_OK || k == K_EXE) {
            int const r = covered_row();
            if(f && nt.cover && nfig_show(f)) continue;
            if(r >= 0 && (row_seen(r, scroll) || nt.lit < 0)) {
                nt.shown++;
                if(!row_seen(r, scroll)) scroll = vrows[r].y > maxs ? maxs : vrows[r].y;
                continue;
            }
            if(f) { nfig_key(f, K_OK); continue; }
            if(nt.lit >= 0) {
                int a = vrows[nt.lit].at, e = a;
                EOL(e);
                while(a < e && !(nb[a] == ']' && nb[a + 1] == '(')) a++;
                while(e > a && nb[e - 1] != ')') e--;
                int const l = e - a - 3 < (int)sizeof to - 1 ? e - a - 3 : (int)sizeof to - 1;
                if(l > 0) { memcpy(to, nb + a + 2, (size_t)l); to[l] = 0; ret = to; break; }
            }
            continue;
        }
        if((k == K_LEFT || k == K_RIGHT) && f && nfig_key(f, k)) continue;
        int d = k == K_DOWN ? 1 : k == K_UP ? -1 : 0;
        if(d) {
            int const next = lit_from(nt.lit < 0 ? d > 0 ? -1 : nvrows : nt.lit, d, scroll);
            if(next >= 0 && nt.lit >= 0) { nt.lit = next; continue; }
            scroll += d * line;
        }
        if(k == K_RIGHT || k == K_PGDOWN) scroll += VIEW_H - line, d = 1;
        if(k == K_LEFT || k == K_PGUP) scroll -= VIEW_H - line, d = -1;
        if(scroll > maxs) scroll = maxs;
        if(scroll < 0) scroll = 0;
        lit_again(scroll, d);
        page_on(k, scroll, maxs + 1);
    }
    p->y = scroll;
    p->lit = (int16_t)nt.lit;
    p->cover = nt.cover;
    find_forget();
    note_free();
    memset(&nt, 0, sizeof nt);
    m2_lower = lower; m2_small_mid = mid; m2_small_line = line;
    return ret;
}
//--- EACT4: a line of a note, a table, a drawing on its own: a line of an eActivity page ------------------------------------------------
/* It is laid out and drawn by what lays out and draws a whole note: its rows are put in the note's place for as long as it takes */
struct cudb_piece {
    char *nb;
    atom_t *atoms;
    vrow_t *vrows;
    expr_t **maths;
    nfig_t **blocks;
    int nn, natoms, nvrows, nmaths, nblocks, groups, letters;      /* letters: their height when it was laid out */
    struct nt nt;
};
static struct { bool lower, mid, line; } piece_was;
static void piece_in(cudb_piece_t *p)
{
    piece_was.lower = m2_lower; piece_was.mid = m2_small_mid; piece_was.line = m2_small_line;
    m2_lower = false;
    m2_small_mid = m2_small_line = true;
    cudb_math_as = latex_expr;
    nb = p->nb; nn = p->nn;
    atoms = p->atoms; natoms = cap_atoms = p->natoms;
    vrows = p->vrows; nvrows = cap_vrows = p->nvrows;
    maths = p->maths; nmaths = cap_maths = p->nmaths;
    blocks = p->blocks; nblocks = cap_blocks = p->nblocks;
    groups = p->groups;
    nt = p->nt;
}
static void piece_out(cudb_piece_t *p)
{
    p->atoms = atoms; p->natoms = natoms;
    p->vrows = vrows; p->nvrows = nvrows;
    p->maths = maths; p->nmaths = nmaths;
    p->blocks = blocks; p->nblocks = nblocks;
    p->groups = groups;
    p->nt = nt;
    nb = NULL; atoms = NULL; vrows = NULL; maths = NULL; blocks = NULL;
    nn = natoms = nvrows = nmaths = nblocks = groups = cap_atoms = cap_vrows = cap_maths = cap_blocks = 0;
    memset(&nt, 0, sizeof nt);
    cudb_math_as = NULL;
    m2_lower = piece_was.lower; m2_small_mid = piece_was.mid; m2_small_line = piece_was.line;
}
/* a page has hundreds: no more memory than each needs */
static void fit(void **p, int n, int size)
{
    if(!n) { free(*p); *p = NULL; return; }
    void *q = realloc(*p, (size_t)n * size);
    if(q) *p = q;
}
static bool piece_layout(cudb_piece_t *p)
{
    bool const ok = note_layout(true, false);
    p->letters = rt_high();
    fit((void **)&atoms, natoms, sizeof *atoms);
    fit((void **)&vrows, nvrows, sizeof *vrows);
    fit((void **)&maths, nmaths, sizeof *maths);
    fit((void **)&blocks, nblocks, sizeof *blocks);
    return ok;
}
cudb_piece_t *cudb_piece_open(char const *s, int n)
{
    cudb_piece_t *p = calloc(1, sizeof *p);
    if(!p || !(p->nb = malloc((size_t)n + 1))) { free(p); return NULL; }
    if(n) memcpy(p->nb, s, (size_t)n);
    p->nb[n] = 0;
    p->nn = n;
    p->nt.on = true;
    p->nt.lit = -1;
    piece_in(p);
    bool const ok = piece_layout(p);
    piece_out(p);
    if(!ok) { cudb_piece_close(p); return NULL; }
    return p;
}
void cudb_piece_close(cudb_piece_t *p)
{
    if(!p) return;
    piece_in(p);
    layout_free();
    piece_out(p);
    free(p->nb);
    free(p);
}
int cudb_piece_high(cudb_piece_t *p)
{
    rt_page();
    if(p->letters != rt_high()) {           /* (another Text Size since; what was chosen in its drawing stays) */
        nfig_state_t was = { 0 };
        bool const f = p->nblocks == 1;
        piece_in(p);
        if(f) nfig_keep(blocks[0], &was);
        layout_free();
        piece_layout(p);
        if(f && nblocks == 1) nfig_put(blocks[0], &was);
        piece_out(p);
    }
    return p->nvrows ? p->vrows[p->nvrows - 1].y + p->vrows[p->nvrows - 1].h : 0;
}
void cudb_piece_draw(cudb_piece_t *p, int y, int last, bool lit)
{
    rt_page();
    piece_in(p);
    nt.lit = -1;
    for(int r = 0; lit && r < nvrows; r++) if(row_lights(r)) { nt.lit = r; break; }
    draw_rows(y, last);
    piece_out(p);
}
int cudb_piece_key(cudb_piece_t *p, int k, char to[CUDB_LINK])
{
    int got = CP_NO;
    piece_in(p);
    for(int r = 0; r < nvrows; r++) if(row_lights(r)) {
        if(vrows[r].kind == ML_BLOCK) { if(nfig_key(blocks[vrows[r].blk], k)) got = CP_TAKEN; }
        else if(k == K_OK) {
            int a = 0, e = nn;
            while(a < e && !(nb[a] == ']' && nb[a + 1] == '(')) a++;
            while(e > a && nb[e - 1] != ')') e--;
            int const l = e - a - 3;
            if(l > 0 && l < CUDB_LINK) { memcpy(to, nb + a + 2, (size_t)l); to[l] = 0; got = CP_LINK; }
        }
        break;
    }
    piece_out(p);
    return got;
}
int cudb_piece_does(cudb_piece_t const *p)
{
    for(int r = 0; r < p->nvrows; r++) {
        if(p->vrows[r].kind == ML_LINK) return CP_LINK;
        if(p->vrows[r].kind == ML_BLOCK && nfig_lights(p->blocks[p->vrows[r].blk])) return CP_TAKEN;
    }
    return CP_NO;
}
void cudb_piece_cover(cudb_piece_t *p, bool on)
{
    piece_in(p);
    cover_all(on);
    piece_out(p);
}
bool cudb_piece_show(cudb_piece_t *p)
{
    bool any = false;
    piece_in(p);
    for(int i = 0; nt.cover && i < nblocks && !any; i++) any = nfig_show(blocks[i]);
    if(!any && nt.cover && nt.shown < groups) { nt.shown++; any = true; }
    piece_out(p);
    return any;
}
#ifdef M2_HOST
/* how much a formula of it is wider than the page (eactnotetest.py, allnotestest.py) */
int cudb_piece_wide(cudb_piece_t *p)
{
    int most = 0;
    piece_in(p);
    for(int r = 0; r < nvrows; r++) for(int i = 0; i < vrows[r].na; i++) {
        atom_t const *a = &atoms[vrows[r].a0 + i];
        int const over = a->w - (VIEW_W - 12 - indent_of(vrows[r].kind));
        if(a->font == F_MATH && over > most) most = over;
    }
    piece_out(p);
    return most;
}
#endif
bool cudb_piece_wrong(cudb_piece_t *p, char why[40])
{
    bool bad = false;
    why[0] = 0;
    piece_in(p);
    for(int k = 0; k < nn && !bad && memcmp(nb, FENCE, nn < 3 ? (size_t)nn + 1 : 3); k++) if(nb[k] == '$' && (!k || nb[k - 1] != '\\')) {
        int a = k + 1, e;
        while(a < nn && nb[a] == '$') a++;
        for(e = a; e < nn && nb[e] != '$' && nb[e] != '\n'; ) e++;
        if(e >= nn || nb[e] != '$') { k = e; continue; }        /* (a dollar on its own is one) */
        expr_t *x = latex_expr(nb + a, e - a);
        if(!x) snprintf(why, 40, "%s", latex_why[0] ? latex_why : "{ } ( ) [ ]");
        bad = !x;
        m2_free(x);
        k = e + (a - k - 1);
    }
    if(!bad && nblocks) {
        nfig_why = why;
        for(int i = 0; i < nblocks; i++) nfig_check(blocks[i], "");
        nfig_why = NULL;
        bad = why[0];
    }
    piece_out(p);
    return bad;
}
int cudb_piece_ms(cudb_piece_t *p) { return p->nblocks == 1 ? nfig_ms(p->blocks[0]) : 0; }
void cudb_piece_tick(cudb_piece_t *p, int ms, int y, int last)
{
    nfig_tick(p->blocks[0], ms);
    fill(4, y < TOP ? TOP : y, VIEW_W - 8, y + p->vrows[0].h - 1 > last ? last : y + p->vrows[0].h - 1, OS_WHITE);
    cudb_piece_draw(p, y, last, true);
}
#ifdef M2_HOST
/* what the checks say about one (tests/eacttest.py): a formula that can't be read, a drawing's mistakes */
int cudb_piece_check(cudb_piece_t *p)
{
    int bad = 0;
    piece_in(p);
    for(int i = 0; i < natoms; i++) if(atoms[i].font != F_MATH && memchr(nb + atoms[i].at, '$', (size_t)atoms[i].len)) { fprintf(stderr, "WRONG maths can't be read: %s\n", nb); bad++; break; }
    for(int i = 0; i < nblocks; i++) bad += nfig_check(blocks[i], "a drawing");
    piece_out(p);
    return bad;
}
#endif

/* tools/notes.py: what is wrong in the note, how high it is, and one picture of it (SIM_NOTESHOT="scroll" or "scroll row step") */
#ifdef M2_HOST
static void blank_sign(int at)              /* V210NSEARCH: a sign of the formula at that byte left no picture (math2d.c) */
{
    char w[41];
    snprintf(w, sizeof w, "%s", nb + at);
    if(m2_blank) fprintf(stderr, "WRONG maths with a sign that is not drawn near byte %d: %s\n", at, w);
    m2_blank = 0;
}
static void own_dump(void)
{
    char const *s = getenv("SIM_NOTESHOT");
    if(!s) return;
    int scroll = 0, row = -1, step = 0;
    sscanf(s, "%d %d %d", &scroll, &row, &step);
    if(scroll < 0) {                        /* (the list of it) */
        int bad = 0;
        fprintf(stderr, "NOTE rows %d high %d view %d line %d\n", nvrows, note_max() + VIEW_H, VIEW_H, rt_high());
        for(int r = 0; r < nvrows; r++) {
            if(vrows[r].kind == ML_BLOCK) {
                char w[40];
                snprintf(w, sizeof w, "drawing at byte %d", vrows[r].at);
                bad += nfig_check(blocks[vrows[r].blk], w);
                int steps = 1;
                nfig_state_t a, b;
                nfig_keep(blocks[vrows[r].blk], &a);
                while(nfig_key(blocks[vrows[r].blk], K_RIGHT)) { nfig_keep(blocks[vrows[r].blk], &b); if(b.step < steps) break; steps = b.step + 1; }
                nfig_put(blocks[vrows[r].blk], &a);
                fprintf(stderr, "ROWAT %d %d\n", r, vrows[r].at);
                fprintf(stderr, "BLOCK %d y %d h %d steps %d\n", r, vrows[r].y, vrows[r].h, steps);
            }
            else if(vrows[r].kind == ML_H2 && vrows[r].first) fprintf(stderr, "HEAD %d y %d at %d\n", r, vrows[r].y, vrows[r].at);
        }
        for(int i = 0; i < natoms; i++) if(atoms[i].font != F_MATH && memchr(nb + atoms[i].at, '$', (size_t)atoms[i].len)) { char w[41]; snprintf(w, sizeof w, "%s", nb + atoms[i].at); fprintf(stderr, "WRONG maths can't be read near byte %d: %s\n", atoms[i].at, w); }
        for(int r = 0; r < nvrows; r++) for(int i = 0; i < vrows[r].na; i++) {
            atom_t const *a = &atoms[vrows[r].a0 + i];
            if(a->font == F_MATH && a->w > VIEW_W - 12 - indent_of(vrows[r].kind)) fprintf(stderr, "WRONG maths wider than the page (%d of %d) near byte %d\n", a->w, VIEW_W - 12 - indent_of(vrows[r].kind), a->at);
        }
        m2_look = true;
        m2_blank = 0;
        for(int i = 0; i < natoms; i++) if(atoms[i].font == F_MATH) { m2_draw(maths[atoms[i].math], 0, 60, NULL); blank_sign(atoms[i].at); }
        exit(0);
    }
    if(row >= 0 && row < nvrows) {
        nt.lit = row;
        for(int i = 0; i < step; i++) nfig_key(blocks[vrows[row].blk], K_RIGHT);
        scroll = vrows[row].y;
    }
    if(row < 0) nt.lit = -1;
    draw_note(scroll, false);
    dupdate();
    void sim_dump(void);
    sim_dump();
}
void sim_note(void)
{
    FILE *f = fopen(getenv("SIM_NOTE") ? getenv("SIM_NOTE") : "", "rb");
    if(!f) { fprintf(stderr, "SIM_NOTE: no file\n"); exit(2); }
    char *t = malloc(300000);
    int n = (int)fread(t, 1, 299999, f);
    fclose(f);
    cudb_place_t p = { 0, -1, getenv("SIM_NOTECOVER") != NULL };
    char const *u = getenv("SIM_NOTETITLE") ? getenv("SIM_NOTETITLE") : "Note";
    char title[96];
    cudb_text(u, (int)strlen(u), title, sizeof title);      /* (as notes_title gives it) */
    char const *go = cudb_view_text(t, n, title, -1, &p);
    fprintf(stderr, "LEFT %s\n", go ? go : "(back)");
    free(t);
}
#else
static void own_dump(void) { }
#endif

static bool ends_in(char const *name, char const *ext)
{
    int n = (int)strlen(name) - (int)strlen(ext);
    for(int i = 0; n > 0 && ext[i]; i++) if((name[n + i] | 32) != ext[i]) return false;
    return n > 0;
}
static bool view_note_once(cudb_entry_t const *e);
static void view_note(cudb_entry_t const *e) { while(view_note_once(e)) { } }
/* true: it was changed: shown again */
static bool view_note_once(cudb_entry_t const *e)
{
    int whole;
    char path[LONG_PATH];
    path_of(e->where, e->file, path, sizeof path);
    nb = load(path, CUDB_NOTE_MAX, &nn, &whole);
    if(!nb) { say("File missing", NULL); return false; }
    bool cut = whole > CUDB_NOTE_MAX, md = ends_in(e->file, ".md"), edit = !cut && ted_is_text(nb, nn) && (md ? DOCS_ON : ends_in(e->file, ".txt"));
    if(edit && md && is_live() && PART_QUIET(docs)) {
        note_free();
        if(doc_open(path, open_at_word[0] ? open_at : 0)) go_home = true;
        return false;
    }
    if(!note_layout(e->type == CT_SHEET, cut)) { note_free(); say("Not enough memory", NULL); return false; }
    int maxs = note_max(), scroll = e->place_high == rt_high() ? e->place : e->place ? note_y(e->place_at) : 0;     /* (another size since: the words that were at the top) */
    if(scroll > maxs) scroll = maxs;
    find_forget();
    note_scroll = scroll;
    note_cut = cut;
    if(open_at_word[0] && note_find(open_at_word, e->type, false, open_at, NULL)) { note_to_hit(maxs); scroll = note_scroll; }
    while(1) {
        draw_note(scroll, cut);
        dupdate();
        int k = view_key();
        if(k == K_HOME || k == K_BACK || k == K_AC) break;
        note_scroll = scroll;
        char w[24];
        static popitem_t const change = { "Edit", NULL, 0 };
        int more, f = find_key(k, w, draw_note_again, edit ? &change : NULL, true, true, &more);
        if(f == TEXT_SIZE) {
            if(!note_again(e->type == CT_SHEET, cut, &scroll)) { say("Not enough memory", NULL); break; }
            maxs = note_max();
            if(scroll > maxs) scroll = maxs;
            continue;
        }
        if(more && (!md || PART_READY(docs, draw_note_again))) {
            int at = 0;
            for(int r = 0; r < nvrows && vrows[r].y <= scroll; r++) if(vrows[r].na) at = atoms[vrows[r].a0].at;
            find_forget();
            note_free();
            open_at_word[0] = 0;
            if(md ? doc_open(path, at) : ted_open(path, redraw_list)) { go_home = true; return false; }
            return true;
        }
        if(f == 2) {                        /* the first from the top of the screen on */
            int top_at = 0;
            for(int r = 0; r < nvrows; r++) if(vrows[r].y >= scroll && vrows[r].na) { top_at = atoms[vrows[r].a0].at; break; }
            if(!note_find(w, e->type, true, top_at, draw_note_again)) continue;
        }
        else if(f) find_step(f);
        if(f) { note_to_hit(maxs); scroll = note_scroll; continue; }
        int const line = rt_high();
        if(k == K_DOWN) scroll += line;
        if(k == K_UP) scroll -= line;
        if(k == K_RIGHT || k == K_PGDOWN) scroll += VIEW_H - line;
        if(k == K_LEFT || k == K_PGUP) scroll -= VIEW_H - line;
        if(scroll > maxs) scroll = maxs;
        if(scroll < 0) scroll = 0;
        page_on(k, scroll, maxs + 1);           /* V200HOLD */
    }
    cudb_entry_t *was = &ent[e - ent];      /* CRITSUBJECTSFIX: opened again, it is where it was left */
    was->place = scroll;
    was->place_at = note_byte(scroll);
    was->place_high = rt_high();
    find_forget();
    note_free();
    return false;
}

//--- table ---------------------------------------------------------------------------

#define CELL_W  (CUDB_CELL * 8 + 10)        /* the widest a column gets */

static void cell_text(char const *b, int n, cudb_csv_t const *t, int r, int c, char *out, int size)
{
    char raw[CUDB_CELL * 4 + 160];          /* (accents apart, emoji of five parts) */
    cudb_csv_cell(b, n, t, r, c, raw, sizeof raw);
    char tmp[CUDB_CELL * 2 + 8];
    cudb_text(raw, (int)strlen(raw), tmp, sizeof tmp);
    /* at most CUDB_CELL characters */
    int k = 0, i = 0, l;
    while(tmp[i] && k < CUDB_CELL && i + (l = cudb_char_len(tmp + i)) < size) { i += l; k++; }
    memcpy(out, tmp, i);
    out[i] = 0;
}

/* V110FILES: a column's heading when the file has none: A, B ... Z, AA ... (as Spreadsheet) */
static void head_letters(int c, char *s)
{
    if(c >= 26) { *s++ = (char)('A' + c / 26 - 1); c %= 26; }
    *s++ = (char)('A' + c);
    *s = 0;
}

static bool send_column(char const *b, int n, cudb_csv_t const *t, int c)
{
    static char const *const lists[6] = { "List 1", "List 2", "List 3", "List 4", "List 5", "List 6" };
    popitem_t it[6];
    for(int i = 0; i < 6; i++) it[i] = (popitem_t){ lists[i], NULL, 0 };
    int l = popup_list("Send to List", it, 6, 0, NULL);
    if(l < 0) return false;
    int f = t->head ? 1 : 0;           /* V110FILES: headings or not */
    int rows = t->rows - f;
    double *v = malloc(sizeof *v * (rows > 0 ? rows : 1));
    if(!v) return false;
    int m = 0;
    for(int r = f; r < t->rows; r++) {
        char raw[64];
        cudb_csv_cell(b, n, t, r, c, raw, sizeof raw);
        double x;
        if(!raw[0] && r == t->rows - 1) break;
        if(!cudb_cell_number(t, raw, &x)) {
            char l2[32];
            snprintf(l2, sizeof l2, "in row %d", r + 1);
            say("Not a number", l2);
            free(v);
            return false;
        }
        v[m++] = x;
    }
    vars_list_store(l, v, m);
    vars_touch();
    free(v);
    char l1[32];
    snprintf(l1, sizeof l1, "%d numbers", m);
    popup_complete("Complete!", NULL);
    (void)l1;
    return true;
}

/* the open table, as its popups draw it again (V200NOTEFIND) */
static struct { char *b; int n; cudb_csv_t t; int w[CUDB_COLS]; int cr, cc, r0, c0, vis, high, head; } tv;      /* high, head: a row's height, the headings' */

/* the place in fnd.hits of cell (r, c), or -1; first: the first at or after it, round to the start */
static int hit_of(int r, int c, bool first)
{
    int at = 32 * r + c, lo = 0, hi = fnd.n;
    while(lo < hi) { int m = (lo + hi) / 2; if(fnd.hits[m].at < at) lo = m + 1; else hi = m; }
    if(first) return lo < fnd.n ? lo : 0;
    return lo < fnd.n && fnd.hits[lo].at == at ? lo : -1;
}
/* a cell's text; one with the word past what a column shows: from a little before the word */
static void cell_marked(int r, int c, char *out, int size)
{
    cell_text(tv.b, tv.n, &tv.t, r, c, out, size);
    if(!fnd.n || hit_of(r, c, false) < 0) return;
    char raw[256], s[256];
    cudb_query_t q;
    cudb_csv_cell(tv.b, tv.n, &tv.t, r, c, raw, sizeof raw);
    cudb_text(raw, (int)strlen(raw), s, sizeof s);
    cudb_query(fnd.what, &q);
    int end = 0, m = cudb_mark(s, 0, &q, &end), from = 0, room = tv.w[c] - 8;
    if(m < 0) return;
    char was = s[end];
    s[end] = 0;
    if(end <= (int)strlen(out) && rt_width(s, r < tv.t.head) <= room) return;
    while(from < m && rt_width(s + from, r < tv.t.head) > room - rt_width(DOTS, false)) from += cudb_char_len(s + from);
    s[end] = was;
    int o = snprintf(out, size, DOTS);
    for(int k = 1; s[from] && k < CUDB_CELL && o + 2 < size; k++) for(int l = cudb_char_len(s + from); l; l--) out[o++] = s[from++];
    out[o] = 0;
}

static void draw_table(void)
{
    cudb_csv_t const *t = &tv.t;
    int const *w = tv.w;
    int f = t->head ? 1 : 0, vis = tv.vis, high = tv.high, y0 = TOP + tv.head;
    rt_page();
    os_clear();
    char more[24];
    snprintf(more, sizeof more, t->cut ? "(cut)" : "");
    if(fnd.n) find_status();
    else status_title(more);
    int x = 0;
    for(int c = tv.c0; c < t->cols && x < VIEW_W; c++) {
        char s[CUDB_CELL * 2 + 8];
        /* the headings */
        bool head_hit = f && fnd.n && hit_of(0, c, false) >= 0;
        fill(x, TOP, x + w[c] - 1, y0 - 1, head_hit ? MARK : LIGHT);
        if(f) cell_marked(0, c, s, sizeof s);
        else head_letters(c, s);
        rt_text(pxx(x + 4), pxy(TOP + 1), OS_BLACK, s, true);
        if(head_hit && hit_of(0, c, false) == fnd.now) fill(x + 4, y0 - 3, x + w[c] - 6, y0 - 2, OS_BLACK);   /* (the one shown: a line under it) */
        for(int r = tv.r0, y = y0; r < t->rows && page_row(y, high, y0, TO_PAGE); r++, y += high, page_row_end()) {
            bool lit = r == tv.cr && c == tv.cc;
            if(lit) fill(x, y, x + w[c] - 1, y + high - 1, OS_BLACK);
            else if(fnd.n && hit_of(r, c, false) >= 0) fill(x, y, x + w[c] - 1, y + high - 1, MARK);
            cell_marked(r, c, s, sizeof s);
            while(s[0] && rt_width(s, false) > w[c] - 8) cudb_chop(s);      /* (never over the next column) */
            double v;
            int tx = x + 4;
            if(cudb_cell_number(t, s, &v)) tx = x + w[c] - 6 - rt_width(s, false);
            rt_text(pxx(tx), pxy(y + (high - rt_high()) / 2), lit ? OS_WHITE : OS_BLACK, s, false);
        }
        x += w[c];
        fill(x - 1, TOP, x - 1, FR_H - 1, LIGHT);
    }
    fill(0, y0 - 1, VIEW_W - 1, y0 - 1, GREY);
    if(t->rows - f > vis) scrollbar(t->rows - f, tv.r0 - f, vis, y0 + 2, VIEW_H - tv.head - 4);
    rt_sign();
}

/* column widths from the cells (at most CUDB_CELL characters), and how many rows there are on the page */
static void table_layout(void)
{
    cudb_csv_t const *t = &tv.t;
    int *w = tv.w;
    rt_page();
    tv.high = rt_sized() ? rt_high() + 2 : 20;
    tv.head = tv.high + 2;
    tv.vis = (VIEW_H - tv.head) / tv.high;
    int const widest = rt_size() == RT_LARGE ? CELL_W * 5 / 4 : CELL_W;
    for(int c = 0; c < t->cols; c++) {
        w[c] = 30;
        int longest = 0;
        for(int r = 0; r < t->rows; r++) {
            char s[CUDB_CELL * 2 + 8];
            cell_text(tv.b, tv.n, t, r, c, s, sizeof s);
            /* (every row: a long number far down must fit too; only the longest are measured) */
            int len = 0;
            for(int i = 0; s[i]; i += cudb_char_len(s + i)) len++;
            if(len + 2 < longest) continue;
            if(len > longest) longest = len;
            int k = rt_width(s, t->head && !r) + 10;
            if(k > w[c]) w[c] = k;
        }
        if(w[c] > widest) w[c] = widest;
    }
}

/* the place shown is the lit cell (one in the headings: the first row under it) */
static void table_to_hit(void)
{
    int f = tv.t.head ? 1 : 0;
    tv.cr = fnd.hits[fnd.now].at / 32;
    tv.cc = fnd.hits[fnd.now].at % 32;
    if(tv.cr < f && tv.t.rows > f) tv.cr = f;
}
/* w looked for; the place shown: the first from row r, column c on */
static bool table_find(char const *w, bool all, int r, int c, void (*behind)(void))
{
    cudb_query_t q;
    cudb_hit_t *h;
    if(!cudb_query(w, &q)) return false;
    int n = cudb_csv_hits(tv.b, tv.n, &tv.t, &q, all, &h);
    if((!n && !behind) || !find_take(w, h, n, behind)) return false;
    fnd.now = hit_of(r, c, true);
    return true;
}

static void view_table(cudb_entry_t const *e)
{
    int n, whole;
    char path[LONG_PATH];
    path_of(e->where, e->file, path, sizeof path);
    char *b = load(path, CUDB_CSV_MAX, &n, &whole);
    if(!b) { say("File missing", NULL); return; }
    if(!cudb_csv_scan(b, n, &tv.t)) { free(b); say("File damaged", "no rows"); return; }
    cudb_csv_t *t = &tv.t;
    if(whole > CUDB_CSV_MAX) t->cut = true;
    tv.b = b;
    tv.n = n;
    int f = t->head ? 1 : 0;            /* V110FILES: the first data row (0: no headings in the file) */
    int const *w = tv.w;
    table_layout();
    tv.cr = f < t->rows ? f : 0;
    tv.cc = tv.c0 = 0;
    tv.r0 = f;
    find_forget();
    if(open_at_word[0]) {                   /* V200NOTEFIND */
        int r = 0;
        while(r + 1 < t->rows && t->row[r + 1] <= open_at) r++;
        if(table_find(open_at_word, false, r, 0, NULL)) table_to_hit();
    }
    while(1) {
        int const vis = tv.vis;
        if(tv.cr < tv.r0) tv.r0 = tv.cr;
        if(tv.cr >= tv.r0 + vis) tv.r0 = tv.cr - vis + 1;
        if(tv.r0 < f) tv.r0 = f;
        if(tv.cc < tv.c0) tv.c0 = tv.cc;
        while(1) {             /* the lit column on the screen */
            int x = 0;
            for(int c = tv.c0; c <= tv.cc; c++) x += w[c];
            if(x <= VIEW_W - 6 || tv.c0 == tv.cc) break;
            tv.c0++;
        }
        draw_table();
        dupdate();
        int k = view_key();
        if(k == K_HOME || k == K_BACK || k == K_AC) break;
        char word_[24];
        popitem_t const send = { "Send to List", NULL, 0 };
        int more, g = find_key(k, word_, draw_table, t->rows > f ? &send : NULL, false, true, &more);
        if(g == TEXT_SIZE) { table_layout(); continue; }
        if(g == 2) {
            if(!table_find(word_, true, tv.cr, tv.cc, draw_table)) continue;
        }
        else if(g) find_step(g);
        if(g) { table_to_hit(); continue; }
        if(more) { send_column(b, n, t, tv.cc); continue; }
        if(k == K_DOWN && tv.cr < t->rows - 1) tv.cr++;
        if(k == K_UP && tv.cr > f) tv.cr--;
        if(k == K_RIGHT && tv.cc < t->cols - 1) tv.cc++;
        if(k == K_LEFT && tv.cc > 0) tv.cc--;
        if(k == K_PGDOWN) { tv.cr += vis; if(tv.cr > t->rows - 1) tv.cr = t->rows - 1; }
        if(k == K_PGUP) { tv.cr -= vis; if(tv.cr < f) tv.cr = f; }
        page_on(k, tv.cr - f, t->rows - f);     /* V200HOLD */
        if(tv.cr < f && t->rows > f) tv.cr = f;
    }
    find_forget();
    cudb_csv_free(t);
    free(b);
    tv.b = NULL;
}

//--- pictures ------------------------------------------------------------------------

typedef struct {
    char path[LONG_PATH];
    uint32_t size;
    int pages;
    uint32_t *off;
} pic_t;

static bool page_load(pic_t *p, int k, cudb_page_t *pg, char *err, int esize)
{
    uint8_t h[8];
    if(k < 0 || k >= p->pages) return false;
    uint32_t at = p->off[k];
    if(at > p->size || file_read_part(p->path, at, h, 8) != 8) { snprintf(err, esize, "page %d outside the file", k + 1); return false; }
    char e2[48];
    if(!cudb_page_head(h, p->size - at, pg, e2, sizeof e2)) { snprintf(err, esize, "page %d: %s", k + 1, e2); return false; }
    uint32_t bytes = 4u * pg->h + pg->len;
    pg->data = malloc(bytes ? bytes : 1);
    if(!pg->data) { snprintf(err, esize, "not enough memory"); return false; }
    /* (read in pieces: the storage takes at most so much at once) */
    uint32_t got = 0;
    while(got < bytes) {
        int piece = bytes - got > 32768 ? 32768 : (int)(bytes - got);
        if(file_read_part(p->path, at + 8 + got, pg->data + got, piece) != piece) break;
        got += piece;
    }
    if(got != bytes) { free(pg->data); pg->data = NULL; snprintf(err, esize, "page %d cut short", k + 1); return false; }
    if(!cudb_page_check(pg, e2, sizeof e2)) { free(pg->data); pg->data = NULL; snprintf(err, esize, "page %d: %s", k + 1, e2); return false; }
    return true;
}

/* the page scaled by s/16 (16 = 1:1), its pixel (sx, sy) at the frame's (0, TOP) */
static uint16_t *pic_row;         /* (heap: a row of the widest page) */
__attribute__((optimize("O2")))
static void draw_page(cudb_page_t const *pg, int s16, int sx, int sy, int y0, int h)
{
    if(!pic_row) pic_row = malloc(2 * CUDB_PAGE_W);
    if(!pic_row) return;
    uint16_t const *row = pic_row;
    int w = VIEW_W;
    uint16_t *vram = gint_vram;
    int last = -1;
    for(int y = 0; y < h; y++) {
        int py = (sy + y) * 16 / s16;
        uint16_t *d = vram + DWIDTH * (FR_Y + y0 + y) + FR_X;
        if(py < 0 || py >= pg->h) { for(int x = 0; x < w; x++) d[x] = 0xc618; continue; }
        if(py != last) {
            int x0 = sx * 16 / s16;
            if(x0 < 0) x0 = 0;
            int x1 = (sx + w) * 16 / s16 + 1;
            if(x1 > pg->w) x1 = pg->w;
            if(pg->raw) row = pg->raw + (uint32_t)py * pg->w;
            else if(x0 < x1) cudb_row(pg, py, 0, x1, pic_row);
            last = py;
        }
        else { memcpy(d, d - DWIDTH, 2 * w); continue; }
        /* V103PERF: (sx + x) * 16 / s16 without a division for every pixel (they were half the time of a step to the side) */
        int x = 0;
        for(; x < w && (sx + x) * 16 <= -s16; x++) d[x] = 0xc618;
        for(; x < w && sx + x < 0; x++) d[x] = pg->w > 0 ? row[0] : 0xc618;
        int px = (sx + x) * 16 / s16, r = (sx + x) * 16 % s16, dq = 16 / s16, dr = 16 % s16;
        for(; x < w && px < pg->w; x++) {
            d[x] = row[px];
            px += dq; r += dr;
            if(r >= s16) { r -= s16; px++; }
        }
        for(; x < w; x++) d[x] = 0xc618;
    }
}

static void pic_loop(pic_t *p, bool pdf, cimg_t const *raw);
static void view_pic(cudb_entry_t const *e)
{
    pic_t p;
    memset(&p, 0, sizeof p);
    path_of(e->where, e->file, p.path, sizeof p.path);
    int size = file_size(p.path);
    if(size < 0) { say("File missing", NULL); return; }
    p.size = (uint32_t)size;
    uint8_t h[8];
    char err[64] = "";
    if(file_read_part(p.path, 0, h, 8) != 8) { say("File damaged", "not a picture file"); return; }
    p.pages = cudb_cui_pages(h, 8, p.size, err, sizeof err);
    if(p.pages < 0) { say("File damaged", err); return; }
    uint8_t *tb = malloc(4 * p.pages);
    p.off = malloc(sizeof *p.off * p.pages);
    if(!tb || !p.off || file_read_part(p.path, 8, tb, 4 * p.pages) != 4 * p.pages) {
        free(tb); free(p.off); say("File damaged", "page table cut short"); return;
    }
    for(int i = 0; i < p.pages; i++) p.off[i] = (uint32_t)tb[4 * i] << 24 | tb[4 * i + 1] << 16 | tb[4 * i + 2] << 8 | tb[4 * i + 3];
    free(tb);
    /* (V101FILES: a .CUI found in a folder is a document when it has more than one page) */
    pic_loop(&p, e->type == CT_PDF || (e->line < 0 && p.pages > 1), NULL);
}

/* the picture viewer: a .CUI's pages, or (raw) one decoded picture file */
static void pic_loop(pic_t *pp, bool pdf, cimg_t const *raw)
{
    pic_t p = *pp;
    char err[64] = "";
    int k = 0, zoom = 0, sx = 0, sy = 0;   /* zoom 0: fitted; 1-4: 1:1 .. 4x */
    cudb_page_t pg = { 0 };
    bool loaded = false;
    if(raw) p.pages = 1;
    while(1) {
        if(!loaded) {
            free(pg.data);
            pg.data = NULL;
            if(raw) { pg.w = raw->w; pg.h = raw->h; pg.raw = raw->px; }
            else if(!page_load(&p, k, &pg, err, sizeof err)) { say("File damaged", err); break; }
            loaded = true;
        }
        /* the scale, in 16ths */
        int fit = pdf ? VIEW_W * 16 / pg.w : (VIEW_W * 16 / pg.w < VIEW_H * 16 / pg.h ? VIEW_W * 16 / pg.w : VIEW_H * 16 / pg.h);
        if(fit < 1) fit = 1;
        if(!pdf && fit > 16 * 4) fit = 64;
        int s16 = zoom ? 16 * zoom : fit;
        int pw = pg.w * s16 / 16, ph = pg.h * s16 / 16;
        int maxx = pw > VIEW_W ? pw - VIEW_W : 0, maxy = ph > VIEW_H ? ph - VIEW_H : 0;
        if(sx > maxx) sx = maxx;
        if(sy > maxy) sy = maxy;
        if(sx < 0) sx = 0;
        if(sy < 0) sy = 0;
        /* centred when smaller than the screen */
        int ox = pw < VIEW_W ? -(VIEW_W - pw) / 2 : sx, oy = ph < VIEW_H ? -(VIEW_H - ph) / 2 : sy;
        os_clear();
        char more[40];
        if(pdf) snprintf(more, sizeof more, "%d/%d", k + 1, p.pages);
        else if(zoom) snprintf(more, sizeof more, "x%d", zoom);
        else more[0] = 0;
        status_title(more);
        draw_page(&pg, s16, ox, oy, TOP, VIEW_H);
        /* V110POLISH: a picture keeps its own colours in a theme (a yellow sun came out green in OLED); a document's
           pages take the theme's, as text does */
        if(!pdf) theme_raw_rect(pxx(ox < 0 ? -ox : 0), pxy(TOP + (oy < 0 ? -oy : 0)), pxx(ox < 0 ? pw - ox - 1 : VIEW_W - 1),
                                pxy(TOP + (oy < 0 ? ph - oy : VIEW_H) - 1));
        if(ph > VIEW_H) scrollbar(ph, sy, VIEW_H, TOP + 2, VIEW_H - 4);
        dupdate();
        int key = view_key();
        if(key == K_HOME || key == K_BACK || key == K_AC) break;
        int step = VIEW_H / 4;
        if(key == K_PLUS && zoom < 4) {
            /* zoom round the middle of the screen */
            int cx = (ox + VIEW_W / 2) * 16 / s16, cy = (oy + VIEW_H / 2) * 16 / s16;
            zoom = zoom ? zoom + 1 : (fit >= 16 ? fit / 16 + 1 : 1);
            if(zoom > 4) zoom = 4;
            sx = cx * zoom - VIEW_W / 2;
            sy = cy * zoom - VIEW_H / 2;
            if(zoom < 4) key_hold_on();
        }
        else if(key == K_MINUS && zoom) {
            int cx = (ox + VIEW_W / 2) * 16 / s16, cy = (oy + VIEW_H / 2) * 16 / s16;
            zoom--;
            if(zoom && 16 * zoom <= fit) zoom = 0;
            int s = zoom ? 16 * zoom : fit;
            sx = cx * s / 16 - VIEW_W / 2;
            sy = cy * s / 16 - VIEW_H / 2;
            if(zoom) key_hold_on();
        }
        else if(key == K_DOWN) {
            if(sy < maxy) sy += step;
            else if(pdf && k + 1 < p.pages) { k++; loaded = false; sy = 0; }
        }
        else if(key == K_UP) {
            if(sy > 0) sy -= step;
            else if(pdf && k > 0) { k--; loaded = false; sy = 1 << 20; }
        }
        else if(key == K_RIGHT) { if(sx < maxx) sx += VIEW_W / 4; else if(pdf && k + 1 < p.pages) { k++; loaded = false; sy = 0; } }
        else if(key == K_LEFT) { if(sx > 0) sx -= VIEW_W / 4; else if(pdf && k > 0) { k--; loaded = false; sy = 0; } }
        else if((key == K_NEXTTAB || key == K_PGDOWN) && pdf && k + 1 < p.pages) { k++; loaded = false; sy = 0; page_on(key, k, p.pages); }     /* V200HOLD */
        else if((key == K_PREVTAB || key == K_PGUP) && pdf && k > 0) { k--; loaded = false; sy = 0; page_on(key, k, p.pages); }
        else if(key == K_PGDOWN) { sy += VIEW_H - 20; page_on(key, sy, maxy + 1); }
        else if(key == K_PGUP) { sy -= VIEW_H - 20; page_on(key, sy, maxy + 1); }
        /* V200NOTEFIND: where Find is in a note: said here that there is none */
        else if(key == K_TOOLS) popup_tip = true, popup_message3("Words in pictures and", "PDF pages can't be", "searched, only titles.", NULL);
    }
    free(pg.data);
    free(p.off);
    free(pic_row);
    pic_row = NULL;
}

//--- V101FILES: picture files (PNG, JPEG, BMP) -----------------------------------------

/* the last picture decoded, kept while My files is open: BACK and OK again is instant */
typedef struct { char path[LONG_PATH]; uint32_t size; cimg_t img; } pic_cache_t;
static pic_cache_t *pcache;
static void pic_cache_free(void)
{
    if(pcache) free(pcache->img.px);
    free(pcache);
    pcache = NULL;
}

typedef struct { char const *path; } pic_src_t;
static int pic_read(void *ctx, uint32_t at, uint8_t *buf, int n)
{
    return file_read_part(((pic_src_t *)ctx)->path, (int)at, buf, n);
}
static bool pic_tick(void *ctx) { (void)ctx; return work_stop(); }      /* V200STOP: AC stops a long one */

/* EACT1: the pictures of My Files for an eActivity page: their titles and files, at most max */
int cudb_pictures(char (*title)[2 * CUDB_TITLE + 1], char (*path)[CUDB_PATH], int max)
{
    int n = 0;
    ent = malloc(CUDB_LIST * sizeof *ent);
    if(!ent) return 0;
    read_index(false);
    for(int i = 0; i < nent && n < max; i++) if(ent[i].type == CT_IMAGE && (ent[i].raw == RAW_NONE || ent[i].raw == RAW_PIC)) {
        snprintf(title[n], sizeof *title, "%s", ent[i].title);
        path_of(ent[i].where, ent[i].file, path[n++], sizeof *path);
    }
    free(ent);
    ent = NULL;
    nent = 0;
    return n;
}

/* w x h pixels as a .CUI page: rows of runs (docs/cudb.md) */
static uint8_t *page_of(uint16_t const *px, int w, int h, uint32_t *len)
{
    uint32_t cap = 8 + 4 * h + 2, n = 8 + 4 * h;
    uint8_t *out = malloc(cap);
    for(int y = 0; y < h && out; y++, px += w) {
        if(n + w * 2 + w / 64 + 8 > cap) {
            cap = cap * 2 + 2 * w + 1024;
            uint8_t *q = realloc(out, cap);
            if(!q) { free(out); return NULL; }
            out = q;
        }
        uint32_t o = n - 8 - 4 * h;
        uint8_t *t = out + 8 + 4 * y;
        t[0] = o >> 24; t[1] = o >> 16; t[2] = o >> 8; t[3] = o;
        for(int x = 0; x < w; ) {
            int run = 1, k = 1;
            while(x + run < w && run < 128 && px[x + run] == px[x]) run++;
            if(run > 1) { out[n++] = (uint8_t)(0x80 + run - 1); out[n++] = px[x] >> 8; out[n++] = (uint8_t)px[x]; x += run; continue; }
            while(x + k < w && k < 128 && !(x + k + 1 < w && px[x + k] == px[x + k + 1])) k++;
            out[n++] = (uint8_t)(k - 1);
            for(; k > 0; k--, x++) { out[n++] = px[x] >> 8; out[n++] = (uint8_t)px[x]; }
        }
    }
    if(!out) return NULL;
    uint32_t L = n - 8 - 4 * h;
    uint8_t const head[8] = { w >> 8, w, h >> 8, h, L >> 24, L >> 16, L >> 8, L };
    memcpy(out, head, 8);
    *len = n;
    return out;
}

/* ... one as an eActivity page keeps it (8-byte head, row table, rows; malloc'd): a .CUI's first page as it is, a
   picture file (a screen capture too) decoded to at most the screen's size. NULL: not one, why says why (empty:
   stopped with AC) */
uint8_t *cudb_picture(char const *path, uint32_t *len, char *why, int wsize)
{
    uint8_t h[16];
    int size = file_size(path);
    snprintf(why, wsize, "File damaged");
    if(size < 16 || file_read_part(path, 0, h, 16) != 16) return NULL;
    if(cimg_sniff(h, 16) != CK_CUI) {
        pic_src_t s = { path };
        cimg_src_t src = { pic_read, pic_tick, &s, (uint32_t)size };
        cimg_t img;
        work_begin();
        int rc = cimg_decode(&src, DWIDTH, DHEIGHT, &img, why, wsize);
        if(work_end()) {
            if(rc == CI_OK) free(img.px);
            rc = CI_STOPPED;
        }
        if(rc == CI_STOPPED) why[0] = 0;
        if(rc == CI_MEMORY) snprintf(why, wsize, "Not enough memory");
        if(rc != CI_OK) return NULL;
        uint8_t *b = page_of(img.px, img.w, img.h, len);
        free(img.px);
        if(!b) snprintf(why, wsize, "Not enough memory");
        return b;
    }
    if(cudb_cui_pages(h, 8, (uint32_t)size, why, wsize) < 1) return NULL;
    uint32_t off = (uint32_t)h[8] << 24 | h[9] << 16 | h[10] << 8 | h[11];
    pic_t p = { .size = (uint32_t)size, .pages = 1, .off = &off };
    snprintf(p.path, sizeof p.path, "%s", path);
    cudb_page_t pg;
    if(!page_load(&p, 0, &pg, why, wsize)) return NULL;
    *len = 8 + 4 * (uint32_t)pg.h + pg.len;
    uint8_t *b = *len <= 400000 ? malloc(*len) : NULL;
    if(!b) snprintf(why, wsize, "Picture too big");
    else {
        file_read_part(path, (int)off, b, 8);
        memcpy(b + 8, pg.data, *len - 8);
    }
    free(pg.data);
    return b;
}

static void view_raw_pic(cudb_entry_t const *e)
{
    char path[LONG_PATH];
    path_of(e->where, e->file, path, sizeof path);
    int size = file_size(path);
    if(size < 0) { say("File missing", NULL); return; }
    if(!pcache || strcmp(pcache->path, path) || pcache->size != (uint32_t)size) {
        pic_cache_free();
        pic_src_t s = { path };
        cimg_src_t src = { pic_read, pic_tick, &s, (uint32_t)size };
        os_clear();
        status_title(NULL);
        dupdate();
        cimg_t img;
        char why[48];
        work_begin();
        work_icon_now();
        int rc = cimg_decode(&src, CUDB_PIC_W, CUDB_PIC_H, &img, why, sizeof why);
        if(rc == CI_MEMORY) rc = cimg_decode(&src, OS_W, OS_H - 23, &img, why, sizeof why);
        if(work_end()) { if(rc == CI_OK) free(img.px); return; }        /* (AC: the list again) */
        if(rc == CI_UNSUPPORTED) {
            char l3[56];
            snprintf(l3, sizeof l3, "(%s)", why);
            popup_message3("Can't open this picture:", "convert it with Casio Unlocked", l3, redraw_list);
            return;
        }
        /* over the list, not the busy screen */
        if(rc == CI_DAMAGED) { popup_message("File damaged", why, redraw_list); return; }
        if(rc == CI_MEMORY) { popup_message("Not enough memory", NULL, redraw_list); return; }
        if(rc != CI_OK) return;                 /* stopped with AC */
        pcache = malloc(sizeof *pcache);
        if(!pcache) { free(img.px); say("Not enough memory", NULL); return; }
        snprintf(pcache->path, sizeof pcache->path, "%s", path);
        pcache->size = (uint32_t)size;
        pcache->img = img;
    }
    pic_t p;
    memset(&p, 0, sizeof p);
    pic_loop(&p, false, &pcache->img);
}

/* V101FILES: Add files (TOOLS, and [OK] on the empty list). Sayer, 18 Dec: "or
   you can go to the My files app inside the calc and it prompts you to plug
   in". The cable going in starts Casio's USB Flash (lib/usbflash.c; V200CABLE: with
   no other question): the calculator is a USB drive until it is ejected or
   unplugged; then straight back to the list, read again. A cable that is in
   already: EXE, so that this can be read first. On an OS whose bytes are not known
   (cg_usb_cable() -1) the steps from HOME. */
static void add_files_draw(int cable)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(pxx(0), pxy(24), OSF_MATH, BLUE, "Add files");
    static char const *const now[] = {
        "1. Plug the USB cable into this",
        "    calculator and a computer.",
        "2. On the computer, drag files into",
        "    the \"My files\" folder.",
        "3. Eject. The files are listed here.",
    };
    static char const *const home[] = {
        "1. Exit CG100+ (TOOLS on HOME), then",
        "    plug the USB cable into a computer.",
        "2. Choose USB Flash.",
        "3. Drag files into the \"My files\"",
        "    folder, then eject. Open My files.",
    };
    char const *const *t = cable < 0 ? home : now;
    for(int i = 0; i < 5; i++)
        os_text(pxx(12), pxy(50 + 20 * i), OSF_MENU, OS_BLACK, t[i]);
    /* (CRITSUBJECTSFIX: said here, not only once a PDF is on it) */
    os_text(pxx(12), pxy(153), OSF_MENU, GREY, "Convert PDFs on a PC with Casio Unlocked.");
    if(cable == 0) os_text(pxx(12), pxy(176), OSF_MENU, BLUE, "Waiting for the cable...");
    if(cable == 1) os_text(pxx(12), pxy(176), OSF_MENU, BLUE, "Plugged in. Press EXE to start");
}

static void add_files_screen(void)
{
    if(link_flash(add_files_draw) == LINK_HOME) go_home = true;    /* (usblink.c: Link's USB Flash is this too) */
    /* the files that came in */
    read_index(false);
    filter();
    sel = top = 0;
}

/* V200NOTEFIND: row r of the list opened: one found by its text at the line shown under it, the words marked */
static void view_row(int r)
{
    int i = shown[r];
    if(inside && inside[i].at >= 0) {
        strcpy(open_at_word, word);
        open_at = inside[i].at;
    }
    view(&ent[i]);
    open_at_word[0] = 0;
}

static void view(cudb_entry_t const *e)
{
    vtitle = e->title;
    /* V101FILES: files from a folder that open another way */
    switch(e->raw) {
    case RAW_PIC: view_raw_pic(e); key_wait_release(); return;
    case RAW_PDF: popup_message3("PDFs need converting:", "add them with Casio Unlocked", "on a PC.", redraw_list); key_wait_release(); return;
    case RAW_OTHER: popup_message3("Can't open this kind of file.", "These open: .txt .md .csv", ".png .jpg .bmp", redraw_list); key_wait_release(); return;
    case RAW_LONG: popup_message3("Can't open: its name is too", "long. Rename it on a computer", "(40 characters at most).", redraw_list); key_wait_release(); return;
    case RAW_WIDE: popup_message3("Can't open: its name has", "letters the calculator lacks.", "Rename it on a computer.", redraw_list); key_wait_release(); return;
    }
    switch(e->type) {
    case CT_NOTE:
    case CT_SHEET: view_note(e); break;
    case CT_TABLE: view_table(e); break;
    case CT_IMAGE:
    case CT_PDF:   view_pic(e); break;
    default:       say("Needs a newer CG100+", NULL); break;
    }
    key_wait_release();
}

//--- Maths of a sheet ----------------------------------------------------------------

/* CG100+'s line form (docs/cudb.md) -> a 2D expression. Recursive descent over the
   text; templates are filled from expressions built apart (m2_insert_expr). */
typedef struct { char const *s, *e; int depth; bool bad; } mp_t;

static void skip(mp_t *p) { while(p->s < p->e && *p->s == ' ') p->s++; }
static bool at(mp_t *p, char const *w)
{
    int n = (int)strlen(w);
    return p->e - p->s >= n && !memcmp(p->s, w, n);
}

static expr_t *seq(mp_t *p, char stop);
static expr_t *strip(expr_t *x);

static void put(expr_t *e, uint16_t code) { cursor_t c = { e, e->n }; m2_insert_char(&c, code); }
static void put_expr(expr_t *dst, expr_t const *src) { cursor_t c = { dst, dst->n }; m2_insert_expr(&c, src); }

/* a template of kind at the end of e, its slots filled from a..d (NULL: empty) */
static void put_tpl(expr_t *e, int kind, expr_t *a, expr_t *b, expr_t *c, expr_t *d)
{
    cursor_t cu = { e, e->n };
    int pos = e->n;
    m2_insert_template(&cu, kind);
    if(pos >= e->n) return;
    item_t *it = &e->it[pos];
    if(a && it->a) put_expr(it->a, a);
    if(b && it->b) put_expr(it->b, b);
    if(c && it->c) put_expr(it->c, c);
    if(d && it->d) put_expr(it->d, d);
}

/* the arguments of name( ... ) after the '(' : up to 4, separated by ',' */
static int args(mp_t *p, expr_t **out, int max)
{
    int n = 0;
    while(n < max) {
        out[n++] = seq(p, ',');
        if(p->bad) return n;
        skip(p);
        if(p->s < p->e && *p->s == ',') { p->s++; continue; }
        break;
    }
    if(p->s < p->e && *p->s == ')') p->s++;
    else p->bad = true;
    return n;
}

static void free_all(expr_t **v, int n) { for(int i = 0; i < n; i++) if(v[i]) m2_free(v[i]); }

/* V200CHARS: a sign or a letter past ASCII at p, as Casio's character (0: none, or one that the maths font has not); *len its
   bytes. op: it stands between two operands */
static uint16_t sign_at(mp_t *p, int *len, bool *op)
{
    char o[4];
    int k;
    if(p->s >= p->e || (uint8_t)*p->s < 0x80) return 0;
    *len = cudb_next(p->s, (int)(p->e - p->s), o, &k);
    if(k != cudb_char_len(o) || k < 1) return 0;
    uint16_t c = k == 2 ? (uint16_t)((uint8_t)o[0] << 8 | (uint8_t)o[1]) : (uint8_t)o[0];
    if(c == 0xd8 || c >> 8 == 0xe8 || c >> 8 == 0xe9) return 0;
    *op = strchr("-*:<>/|~", c < 0x80 ? c : ' ') || (c >= 0x10 && c <= 0x13) || c == 0xa9 || c == 0xb9 || c == 0xe5be || c == 0xe5bf || c == 0xe6aa
        || (c >= 0xe690 && c <= 0xe699) || (c >= 0xe6b0 && c <= 0xe6b6) || (c >= 0xe6bd && c <= 0xe6ca) || c == 0xe6ce || c == 0xe6cf
        || (c >= 0xe6d1 && c <= 0xe6dc);
    return c;
}

/* the last thing in e gets a bar or dots over it */
static void on_last(expr_t *e, int nd)
{
    expr_t *a = m2_copy_range(e, e->n - 1, e->n);
    cursor_t c = { e, e->n };
    if(!a) return;
    m2_insert_note(&c, nd, a);
    c.pos--;
    m2_delete(&c);
    m2_free(a);
}
/* [[a,b],[c,d]]: a matrix, a row in each bracket; [[1],[2]] a column. [a] alone is a bracket */
static bool grid(mp_t *p, expr_t *e)
{
    expr_t *v[36] = { 0 };
    int rows = 0, cols = 0, n = 0;
    p->s++;
    skip(p);
    if(p->s >= p->e || *p->s != '[') {
        put(e, '[');
        expr_t *in = seq(p, ']');
        while(!p->bad && in && p->s < p->e && *p->s == ',') { put_expr(e, in); put(e, ','); put(e, ' '); m2_free(in); p->s++; in = seq(p, ']'); }
        if(p->bad || p->s >= p->e || *p->s != ']') p->bad = true;
        else { put_expr(e, in); put(e, ']'); p->s++; }
        if(in) m2_free(in);
        return !p->bad;
    }
    while(!p->bad && p->s < p->e && *p->s == '[') {
        int k = 0;
        do { p->s++; if(n == 36) { p->bad = true; break; } v[n++] = seq(p, ']'); k++; } while(!p->bad && p->s < p->e && *p->s == ',');
        if(p->s < p->e && *p->s == ']') p->s++; else p->bad = true;
        if(rows++ && k != cols) p->bad = true;
        cols = k;
        skip(p);
        if(p->s < p->e && *p->s == ',') { p->s++; skip(p); }
    }
    if(p->s < p->e && *p->s == ']') p->s++; else p->bad = true;
    if(!p->bad) {
        cursor_t c = { e, e->n };
        int const pos = e->n;
        m2_insert_grid(&c, rows, cols);
        for(int i = 0; i < n && pos < e->n; i++) { expr_t *to = m2_grid_cell(&e->it[pos], i); if(to) put_expr(to, v[i]); }
    }
    for(int i = 0; i < n; i++) if(v[i]) m2_free(v[i]);
    return !p->bad;
}

/* one operand into e: a number, a name, a function, a bracket; returns false at none */
static bool operand(mp_t *p, expr_t *e, bool *group)
{
    skip(p);
    *group = false;
    if(p->s >= p->e) return false;
    char c = *p->s;
    if(c >= '0' && c <= '9') {
        while(p->s < p->e && ((*p->s >= '0' && *p->s <= '9') || *p->s == '.')) put(e, (uint8_t)*p->s++);
        return true;
    }
    if(c == '(') {
        put(e, '(');
        do {                                    /* (a, b) is a place */
            if(*p->s == ',') { put(e, ','); put(e, ' '); }
            p->s++;
            expr_t *in = seq(p, ')');
            if(p->bad || p->s >= p->e || (*p->s != ')' && *p->s != ',')) { if(in) m2_free(in); p->bad = true; return false; }
            put_expr(e, in);
            m2_free(in);
        } while(*p->s == ',');
        p->s++;
        put(e, ')');
        *group = true;
        return true;
    }
    if(c == '[') return grid(p, e);
    if(c == '|' || c == '\'') { p->s++; put(e, (uint8_t)c); return true; }        /* P(A|B), f'(x) */
    static struct { char const *utf; char of; uint8_t nd; } const over[] = { { "\xe1\xba\x8b", 'x', ND_DOT }, { "\xe1\xba\x8d", 'x', ND_DOTS },
        { "\xe1\xba\x8f", 'y', ND_DOT }, { "\xc3\xbf", 'y', ND_DOTS }, { "\xc8\xb3", 'y', ND_BAR } };       /* x and y with a dot, two dots, a bar */
    for(unsigned i = 0; i < sizeof over / sizeof *over; i++) if(at(p, over[i].utf)) {
        p->s += strlen(over[i].utf);
        put(e, over[i].of == 'x' ? 0x90 : (uint8_t)over[i].of);
        on_last(e, over[i].nd);
        return true;
    }
    if((uint8_t)c >= 0x80) {
        int len, k;
        bool op;
        uint16_t code = sign_at(p, &len, &op);
        if(!code) {                             /* a half in one character: a fraction */
            char o[4], w[12];
            len = cudb_next(p->s, (int)(p->e - p->s), o, &k);
            o[k] = 0;
            cudb_plain(o, w, sizeof w);
            char *bar = strchr(w, '/');
            if((uint8_t)o[0] != 0xe8 || !bar || !bar[1]) return false;
            expr_t *a = m2_new(NULL, 0, false), *b = m2_new(NULL, 0, false);
            for(char *q = w; a && b && *q; q++) if(q != bar) put(q < bar ? a : b, (uint8_t)*q);
            if(a && b) put_tpl(e, IT_FRAC, a, b, NULL, NULL);
            else p->bad = true;
            if(a) m2_free(a);
            if(b) m2_free(b);
            p->s += len;
            return !p->bad;
        }
        if(op) return false;
        p->s += len;
        put(e, code);
        return true;
    }
    static struct { char const *name; int tok; } const fns[] = {
        { "asin(", TOK_ASIN }, { "acos(", TOK_ACOS }, { "atan(", TOK_ATAN }, { "sin(", TOK_SIN }, { "cos(", TOK_COS },
        { "tan(", TOK_TAN }, { "ln(", TOK_LN },
    };
    for(unsigned i = 0; i < sizeof fns / sizeof *fns; i++) if(at(p, fns[i].name)) {
        p->s += strlen(fns[i].name);
        expr_t *in = seq(p, ')');
        if(p->bad || p->s >= p->e || *p->s != ')') { if(in) m2_free(in); p->bad = true; return false; }
        p->s++;
        put(e, (uint16_t)fns[i].tok);
        put_expr(e, in);
        put(e, ')');
        m2_free(in);
        return true;
    }
    static struct { char const *name; uint8_t nd; } const notes[] = { { "bar(", ND_BAR }, { "vec(", ND_LINE }, { "dot(", ND_DOT }, { "ddot(", ND_DOTS }, { "det(", ND_DET }, { "lim(", ND_LIM } };
    for(unsigned i = 0; i < sizeof notes / sizeof *notes; i++) if(at(p, notes[i].name)) {
        expr_t *v[2] = { 0 };
        p->s += strlen(notes[i].name);
        int const n = args(p, v, 2);
        if(n > 1 && notes[i].nd != ND_LIM) p->bad = true;
        if(!p->bad) {
            cursor_t c2 = { e, e->n };
            if(notes[i].nd == ND_DET && !(v[0]->n == 1 && v[0]->it[0].kind == IT_GRID)) {     /* det(M-λI): the word; bars only round a matrix's own entries */
                for(char const *q = "det("; *q; q++) put(e, (uint8_t)*q);
                put_expr(e, v[0]);
                put(e, ')');
            }
            else m2_insert_note(&c2, notes[i].nd, v[0]);
            if(n > 1) put_expr(e, v[1]);        /* lim(x→0, sin(x)/x) */
        }
        free_all(v, n);
        return !p->bad;
    }
    static struct { char const *name; int kind, n; } const tpls[] = {
        { "sqrt(", IT_SQRT, 1 }, { "root(", IT_NROOT, 2 }, { "abs(", IT_ABS, 1 }, { "log(", IT_LOGB, 2 },
        { "int(", IT_INTEG, 3 }, { "sum(", IT_SUM, 4 },
    };
    for(unsigned i = 0; i < sizeof tpls / sizeof *tpls; i++) if(at(p, tpls[i].name)) {
        p->s += strlen(tpls[i].name);
        expr_t *v[4] = { 0 };
        int n = args(p, v, 4);
        if(p->bad) { free_all(v, n); return false; }
        int kind = tpls[i].kind;
        if(kind == IT_LOGB && n == 1) {            /* log(x): the token */
            put(e, TOK_LOG);
            put_expr(e, v[0]);
            put(e, ')');
        }
        else if(n != tpls[i].n) { free_all(v, n); p->bad = true; return false; }
        else put_tpl(e, kind, v[0], v[1], v[2], v[3]);
        free_all(v, n);
        return true;
    }
    if(at(p, "pi")) { p->s += 2; put(e, 0xE64F); return true; }
    if(at(p, "theta")) { p->s += 5; put(e, 0xE647); return true; }
    if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        p->s++;
        put(e, c == 'x' ? 0x90 : (uint8_t)c);
        return true;
    }
    return false;
}

/* d^2*y/dx^2, in what stands behind its first *: one fraction, not d^2 beside y/dx^2 */
static bool second(expr_t const *t, char const *s, char const *e)
{
    if(t->n < 2 || t->it[t->n - 1].kind != IT_POW || t->it[t->n - 2].kind != IT_CHAR || t->it[t->n - 2].code != 'd') return false;
    while(s < e && *s == ' ') s++;
    char const *const a = s;
    while(s < e && ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || *s == '_' || (*s >= '0' && *s <= '9') || (uint8_t)*s >= 0x80)) s++;
    if(s == a) return false;
    while(s < e && *s == ' ') s++;
    return e - s > 2 && *s == '/' && (s[1] == 'd' || (s[1] == '(' && s[2] == 'd'));
}
/* a run of operands with no operator between them (2x, 3sin(x)), each with its ^ */
static expr_t *term(mp_t *p)
{
    expr_t *t = m2_new(NULL, 0, false);
    if(!t) { p->bad = true; return NULL; }
    while(!p->bad) {
        char const *back = p->s;
        expr_t *f = m2_new(NULL, 0, false);
        bool group;
        if(!f || !operand(p, f, &group)) { if(f) m2_free(f); p->s = back; break; }
        if(p->s + 1 < p->e && (uint8_t)*p->s == 0xcc && f->n == 1) {        /* a sign that goes over the letter before it */
            uint8_t const m = (uint8_t)p->s[1];
            if(m == 0x84 || m == 0x85 || m == 0x87 || m == 0x88) { on_last(f, m == 0x87 ? ND_DOT : m == 0x88 ? ND_DOTS : ND_BAR); p->s += 2; }
        }
        skip(p);
        while(p->s < p->e && *p->s == '_') {        /* u_(n+1) */
            p->s++;
            expr_t *x = m2_new(NULL, 0, false);
            bool g2;
            if(!x || !operand(p, x, &g2)) { if(x) m2_free(x); p->bad = true; break; }
            if(g2) x = strip(x);
            cursor_t c = { f, f->n };
            m2_insert_note(&c, ND_SUB, x);
            m2_free(x);
            skip(p);
        }
        while(p->s < p->e && *p->s == '^') {
            p->s++;
            expr_t *x = m2_new(NULL, 0, false);
            bool g2;
            if(!x || !operand(p, x, &g2)) { if(x) m2_free(x); p->bad = true; break; }
            if(g2 && x->n >= 2) {                      /* (n+1) -> n+1 */
                expr_t *in = m2_copy_range(x, 1, x->n - 1);
                m2_free(x);
                x = in;
            }
            put_expr(t, f);
            m2_clear(f);
            cursor_t c = { t, t->n };
            int pos = t->n;
            m2_insert_pow(&c, NULL);
            if(pos < t->n && t->it[pos].a) put_expr(t->it[pos].a, x);
            m2_free(x);
            skip(p);
        }
        put_expr(t, f);
        m2_free(f);
        while(p->s < p->e && *p->s == '!') { p->s++; put(t, '!'); skip(p); }        /* (before a /: x^2/2! is x^2 over 2!) */
        if(p->s < p->e && *p->s == '*') {       /* z* with nothing to multiply behind it: the conjugate, its star raised */
            char const *q = p->s + 1;
            while(q < p->e && *q == ' ') q++;
            if(q >= p->e || strchr("=),]+/<>", *q)) {
                expr_t *x = m2_new(NULL, 0, false);
                cursor_t c = { t, t->n };
                if(x) { put(x, '*'); m2_insert_pow(&c, NULL); if(t->it[t->n - 1].a) put_expr(t->it[t->n - 1].a, x); m2_free(x); }
                p->s = q;
            }
        }
        if(t->n > 400) { p->bad = true; break; }
        if(p->s < p->e && *p->s == '*' && second(t, p->s + 1, p->e)) p->s++;
    }
    return t;
}
/* how many of t's items stay in front of a fraction it is the top of: ∑(O-E)^2/E is the sum of (O-E)^2/E, ∫1/x*dx the integral of 1/x. (∑x)/n is
   the sum over n, and so is a sum over a sum (∑fx/∑f) */
static uint16_t const big_signs[] = { 0xE551, 0xE6BB };
static int big_sign(expr_t const *t, int i)
{
    for(int k = 0; k < 2; k++) if(t->it[i].kind == IT_CHAR && t->it[i].code == big_signs[k]) return k + 1;
    return 0;
}
static int in_front(expr_t const *t, expr_t const *d)
{
    int depth = 0, n = 0, sign = 0;
    for(int i = 0; i < t->n; i++) {
        if(t->it[i].kind != IT_CHAR) continue;
        if(m2_opens(t->it[i].code)) depth++;
        else if(t->it[i].code == ')') depth--;
        else if(!depth && big_sign(t, i)) { n = i + 1; sign = big_sign(t, i); }
    }
    if(!n || (d->n && big_sign(d, 0) == sign)) return 0;
    while(n < t->n && (t->it[n].kind == IT_POW || (t->it[n].kind == IT_NOTE && t->it[n].code == ND_SUB))) n++;      /* (its limits) */
    return n < t->n ? n : 0;
}

static expr_t *strip(expr_t *x)
{
    if(x && x->n >= 2 && x->it[0].kind == IT_CHAR && x->it[0].code == '(' && x->it[x->n - 1].kind == IT_CHAR
       && x->it[x->n - 1].code == ')') {
        /* only when the brackets are one pair round it all */
        int depth = 0;
        for(int i = 0; i < x->n - 1; i++) {
            if(x->it[i].kind != IT_CHAR) continue;
            if(m2_opens(x->it[i].code)) depth++;            /* (cos( too) */
            if(x->it[i].code == ')' && --depth == 0) return x;
        }
        expr_t *in = m2_copy_range(x, 1, x->n - 1);
        m2_free(x);
        return in;
    }
    return x;
}

static expr_t *seq(mp_t *p, char stop)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e || ++p->depth > 16) { p->bad = true; if(e) m2_free(e); return NULL; }
    while(!p->bad) {
        skip(p);
        if(p->s >= p->e || *p->s == stop || *p->s == ')' || *p->s == ',' || *p->s == ']') break;
        expr_t *t = term(p);
        if(p->bad) { if(t) m2_free(t); break; }
        skip(p);
        while(t && p->s < p->e && *p->s == '/' && !p->bad) {
            p->s++;
            expr_t *d = term(p);
            if(p->bad || !d || !d->n) { if(d) m2_free(d); p->bad = true; break; }
            expr_t *f = m2_new(NULL, 0, false);
            int const front = in_front(t, d);
            if(front && f) {
                expr_t *a = m2_copy_range(t, 0, front), *b = m2_copy_range(t, front, t->n);
                if(a) { put_expr(f, a); m2_free(a); }
                if(b) { m2_free(t); t = b; }
            }
            t = strip(t);
            d = strip(d);
#ifdef M2_HOST
            for(int i = 0; i < d->n; i++) if(d->it[i].kind == IT_GRID) { fputs("WARNING a matrix under a fraction's line: 1/16*[[1,2],[3,4]] puts it behind\n", stderr); break; }
#endif
            put_tpl(f, IT_FRAC, t, d, NULL, NULL);
            m2_free(t);
            m2_free(d);
            t = f;
            skip(p);
        }
        if(t) { if(t->n) put_expr(e, t); m2_free(t); }
        if(p->bad) break;
        skip(p);
        if(p->s >= p->e || *p->s == stop || *p->s == ')' || *p->s == ',' || *p->s == ']') break;
        /* an operator */
        static struct { char const *w; uint16_t code; } const ops[] = {
            { "<=", 0x10 }, { ">=", 0x12 }, { "<>", 0x11 }, { "+", '+' }, { "-", '-' }, { "*", 0xA9 },
            { "=", '=' }, { "<", '<' }, { ">", '>' }, { "!", '!' }, { ".", '.' },
        };
        bool found = false, op;
        int len;
        uint16_t sign = sign_at(p, &len, &op);
        if(sign && op) { p->s += len; put(e, sign); continue; }
        for(unsigned i = 0; i < sizeof ops / sizeof *ops; i++) if(at(p, ops[i].w)) {
            uint16_t code = ops[i].code;
            p->s += strlen(ops[i].w);
            /* '*' is drawn x only between two numbers (2*3); 2*pi*r is 2πr, as written by hand */
            if(code == 0xA9) {
                skip(p);
                bool digit_before = e->n && e->it[e->n - 1].kind == IT_CHAR && e->it[e->n - 1].code >= '0'
                    && e->it[e->n - 1].code <= '9';
                bool digit_after = p->s < p->e && ((*p->s >= '0' && *p->s <= '9') || *p->s == '.');
                if(!(digit_before && digit_after)) { found = true; break; }
            }
            put(e, code);
            found = true;
            break;
        }
        if(!found) p->bad = true;
    }
    p->depth--;
    return e;
}

expr_t *(*cudb_math_as)(char const *s, int n);
expr_t *cudb_math(char const *s, int n)
{
    if(cudb_math_as) return cudb_math_as(s, n);
    if(n <= 0 || n > CUDB_MATH_MAX) return NULL;
    mp_t p = { s, s + n, 0, false };
    expr_t *e = seq(&p, 0);
    if(e && (p.bad || p.s != p.e || !e->n)) { m2_free(e); return NULL; }
    if(!e) return NULL;
    return e;
}

//--- Fuzz test (simulator only: sim --cudb-fuzz SEED N; tests/v1dbtest.py builds it with ASan) -----

#ifdef M2_HOST
/* V200CHARS: sim --cudb-chars: each line of stdin as the menu font shows it: "BYTES|WIDTH|its 18 rows in hex, 0 to 47 columns|its
   plain letters"; a line's bytes as they are, however broken (tests/v200charstest.py) */
int cudb_chars(void)
{
    char in[600], t[600], q[600];
    while(fgets(in, sizeof in, stdin)) {
        int n = (int)strcspn(in, "\n");
        cudb_text(in, n, t, sizeof t);
        cudb_plain(t, q, sizeof q);
        for(int i = 0; t[i]; i++) printf("%02x", (uint8_t)t[i]);
        printf("|%d|", os_text_raw_width(OSF_MENU, t));
        drect(0, 0, DWIDTH - 1, 20, 0xffff);
        os_text_raw(0, 0, OSF_MENU, 0, t);
        for(int y = 0; y < 18; y++) {
            unsigned long long v = 0;
            for(int x = 0; x < 48; x++) v = v << 1 | (gint_vram[DWIDTH * y + x] == 0);
            printf("%s%012llx", y ? " " : "", v);
        }
        printf("|%s\n", q);
    }
    return 0;
}
/* V210NSEARCH: sim --cudb-math: each line of stdin, a formula as between $ signs, as it is drawn: what stands over, in and under what
   in { }, a letter past ASCII as <its code>; "?" when it can't be read (tests/v210notestest.py) */
static FILE *mt;
static void math_tree(expr_t const *e)
{
    static char const *const name[] = { [IT_FRAC] = "frac", [IT_SQRT] = "sqrt", [IT_NROOT] = "root", [IT_POW] = "^", [IT_LOGB] = "log", [IT_POWB] = "powb",
        [IT_ABS] = "abs", [IT_INTEG] = "int", [IT_DERIV] = "deriv", [IT_SUM] = "sum", [IT_LIM] = "limit", [IT_GRID] = "grid", [IT_CELL] = "" };
    static char const *const over[] = { [ND_BAR] = "bar", [ND_DOT] = "dot", [ND_DOTS] = "ddot", [ND_LINE] = "vec", [ND_SUB] = "_", [ND_LIM] = "lim", [ND_DET] = "det" };
    for(int i = 0; e && i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR) {
            if(m2_opens(it->code) && it->code != '(' && it->code != '[') fprintf(mt, "%s(", it->code == TOK_SIN ? "sin" : it->code == TOK_COS ? "cos" : it->code == TOK_TAN ? "tan" : it->code == TOK_LN ? "ln" : it->code == TOK_LOG ? "log" : "arc");
            else if(it->code >= ' ' && it->code < 0x7f) fputc(it->code, mt);
            else if(it->code == 0x90) fputc('x', mt);
            else fprintf(mt, "<%x>", it->code);
            continue;
        }
        expr_t const *const s[4] = { it->a, it->b, it->c, it->d };
        fputs(it->kind == IT_NOTE ? over[it->code] : it->kind == IT_SUM && it->code == 1 ? "prod" : name[it->kind], mt);
        for(int k = 0; k < 4; k++) if(s[k]) { fputc('{', mt); math_tree(s[k]); fputc('}', mt); }
    }
}
void math_tree_out(expr_t const *e, char *o, int size)      /* (latex.c) */
{
    mt = fmemopen(o, (size_t)size, "w");
    math_tree(e);
    fclose(mt);
}
int cudb_math_cli(void)
{
    char in[600];
    m2_look = true;
    while(fgets(in, sizeof in, stdin)) {
        expr_t *e = cudb_math(in, (int)strcspn(in, "\n"));
        if(!e) { puts("?"); continue; }
        mt = stdout;
        math_tree(e);
        for(int small = 0; small < 2; small++) {        /* (then the signs it has no picture for: on a line of its own, and small) */
            m2_blank = 0;
            if(small) m2_set_small(e);
            m2_draw(e, 40, 60, NULL);
            if(m2_blank) printf("\t%s <%x>", small ? "small" : "large", m2_blank);
        }
        putchar('\n');
        m2_free(e);
    }
    return 0;
}
static uint32_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

static int mutate(uint8_t *b, int n, int cap)
{
    int k = 1 + rnd() % 8;
    while(k--) {
        int op = rnd() % 7, i = n ? (int)(rnd() % n) : 0;
        static uint8_t const hot[] = { 0, 0xff, 0x7f, 0x80, '\n', '\r', '\t', '$', '*', '"', ',', ';', '(', ')', '/',
            '^', '#', '-', '>', 0xc3, 0xe2, 0xef, 0xf0, '1', 'x' };
        if(op == 0 && n) b[i] ^= (uint8_t)(1 << (rnd() % 8));
        else if(op == 1 && n) b[i] = hot[rnd() % sizeof hot];
        else if(op == 2 && n < cap) { memmove(b + i + 1, b + i, n - i); b[i] = (uint8_t)rnd(); n++; }
        else if(op == 3 && n) { memmove(b + i, b + i + 1, n - i - 1); n--; }
        else if(op == 4) n = n ? (int)(rnd() % n) : 0;                        /* cut short */
        else if(op == 5 && n >= 4) { int j = (int)(rnd() % (n - 3)); b[j] = 0xff; b[j + 1] = (uint8_t)rnd(); }
        else if(op == 6 && n && n < cap) {                                    /* repeat a piece */
            int len = 1 + rnd() % 64, at = (int)(rnd() % n);
            if(at + len > n) len = n - at;
            if(n + len <= cap) { memmove(b + i + len, b + i, n - i); memmove(b + i, b + (at >= i ? at + len : at), len); n += len; }
        }
    }
    return n;
}

static int fuzz_cui(uint8_t *b, int cap)
{
    /* two pages, 37 x 9 and 5 x 300, with both kinds of packet */
    int n = 0;
    memcpy(b, "CUIM\x01\x00\x00\x02", 8);
    n = 16;
    for(int p = 0; p < 2; p++) {
        int w = p ? 5 : 37, h = p ? 300 : 9;
        uint32_t at = (uint32_t)n;
        b[8 + 4 * p] = (uint8_t)(at >> 24); b[9 + 4 * p] = (uint8_t)(at >> 16); b[10 + 4 * p] = (uint8_t)(at >> 8); b[11 + 4 * p] = (uint8_t)at;
        int head = n;
        n += 8 + 4 * h;
        int data = n;
        for(int y = 0; y < h; y++) {
            uint32_t o = (uint32_t)(n - data);
            b[head + 8 + 4 * y] = (uint8_t)(o >> 24); b[head + 9 + 4 * y] = (uint8_t)(o >> 16);
            b[head + 10 + 4 * y] = (uint8_t)(o >> 8); b[head + 11 + 4 * y] = (uint8_t)o;
            b[n++] = 0x80 + 2; b[n++] = 0xf8; b[n++] = 0x00;                    /* 3 red */
            b[n++] = 1; b[n++] = 0x07; b[n++] = 0xe0; b[n++] = 0x00; b[n++] = 0x1f;
            if(w > 5) { b[n++] = 0x80 + (uint8_t)(w - 6); b[n++] = 0xff; b[n++] = 0xff; }
        }
        uint32_t L = (uint32_t)(n - data);
        b[head] = 0; b[head + 1] = (uint8_t)w; b[head + 2] = (uint8_t)(h >> 8); b[head + 3] = (uint8_t)h;
        b[head + 4] = (uint8_t)(L >> 24); b[head + 5] = (uint8_t)(L >> 16); b[head + 6] = (uint8_t)(L >> 8); b[head + 7] = (uint8_t)L;
    }
    (void)cap;
    return n;
}

/* V200NOTEFIND: one or two stretches of the text to look for */
static void fuzz_words(char const *s, int n, int it, char what[CUDB_WHAT])
{
    int o = 0;
    for(int w = 0; w < 1 + it / 4 % 2 && n; w++) {
        int at = (it * 7919 + w * 104729) % n, len = 2 + (it >> 3) % 9;
        char t[40];
        cudb_text(s + at, len < n - at ? len : n - at, t, sizeof t);
        if(w) what[o++] = ' ';
        o += snprintf(what + o, CUDB_WHAT - o, "%s", t);
    }
    what[o] = 0;
}
/* the list's search of that file against the viewer's places in the same bytes; 1: they differ */
static int fuzz_scan(char const *path, char const *s, int n, int type, char const *what)
{
    cudb_query_t q;
    if(!cudb_query(what, &q)) return 0;
    cudb_scan_t *sc = malloc(sizeof *sc);
    int32_t at;
    char line[CUDB_LINE] = "";
    sc->read = scan_read;
    sc->stop = NULL;
    sc->ctx = (void *)path;
    int r = cudb_scan(sc, type, &q, 0, &at, line);
    free(sc);
    if(r == CS_FOUND && (at < 0 || at >= n)) return 1;
    if(type == CT_TABLE) return 0;          /* (its places are cells: words of two rows are none) */
    cudb_hit_t *h;
    int k = cudb_hits(s, n, type, &q, true, &h);
    free(h);
    return (k > 0) != (r == CS_FOUND);
}

/* Every reader and every drawing path of the viewers on n broken files: crashes,
   reads or writes outside a buffer and undefined behaviour are what ASan and
   UBSan catch; the counts printed say that each path ran. */
int cudb_fuzz(uint32_t seed, int count)
{
    static char const *const seeds[4] = {
        "CUDB 1\n# a comment\nnote\tTRIG.MD\tTrig identit\xc3\xa9s \xcf\x80\nsheet\tC.MD\tCircles\ntable\tH.CSV\tHeights\n"
        "image\tP.CUI\tA picture\npdf\tB.CUI\tBook\nfoo\tX.BIN\tLater\n",
        "# Head\n## Sub\n- item **bold** text\n1. one\n> quote\n---\n\nplain \\$ text\n"
        "Area $A=pi*r^2$ and $$x=(-b+sqrt(b^2-4*a*c))/(2*a)$$\n$$int(x^2,0,1)+sum(k,k,1,n)-root(3,x)/abs(y)$$\n"
        "$sin(x)^2+cos(theta)<=log(2,x)*ln(e^(2x))$ $((((((x))))))$ $1/2/3/4$ $x^$ $/$\n",
        "Name,Height (cm),\"Mass, kg\"\r\nAmy,162,55.2\r\n\"Bo \"\"B\"\"\",175,\r\nCy\r\n,,,,,,\r\n1e5,-2.5e-3,x\r\n",
        NULL,
    };
    rs = seed ? seed : 1;
    enum { CAP = 20000 };
    uint8_t *b = malloc(CAP + 1);
    cudb_entry_t *e = malloc(CUDB_MAX * sizeof *e);
    char *out = malloc(CAP + 64);
    uint16_t *row = malloc(2 * CUDB_PAGE_W);
    int ran[8] = { 0 }, bad = 0;
    if(!b || !e || !out || !row) return 1;
    file_mkdir("CUDB");
    for(int it = 0; it < count; it++) {
        int kind = it % 4, n;
        if(kind < 3) { n = (int)strlen(seeds[kind]); memcpy(b, seeds[kind], n); }
        else n = fuzz_cui(b, CAP);
        if(it >= 4) n = mutate(b, n, CAP);
        b[n] = 0;
        char const *s = (char const *)b;
        if(kind == 0) {
            int k = cudb_index_parse(s, n, e, CUDB_MAX);
            for(int i = 0; i < k; i++) { cudb_index_drop(s, n, e[i].line, out); cudb_match(e[i].title, "IT"); }
            cudb_text(s, n, out, CAP);
            ran[0]++;
        }
        else if(kind == 1) {
            int32_t st[512];
            int lines;
            cudb_lines(s, n, st, 512, &lines);
            for(int i = 0; i < lines; i++) {
                int len = (i + 1 < lines ? st[i + 1] : n) - st[i], body;
                cudb_md_kind(s + st[i], len, true, &body);
                cudb_run_t runs[64];
                int nr = cudb_runs(s + st[i], len, true, runs, 64);
                for(int r = 0; r < nr; r++) if(runs[r].kind == RUN_MATH) {
                    expr_t *x = cudb_math(s + st[i] + runs[r].at, runs[r].len);
                    if(x) { int w, up, down; m2_measure(x, &w, &up, &down); m2_draw(x, 0, 100, NULL); m2_free(x); ran[2]++; }
                }
            }
            /* the viewer itself: layout and three screens */
            file_write_exact("CUDB\\F.MD", b, n);
            nb = load("CUDB\\F.MD", CUDB_NOTE_MAX, &nn, NULL);
            vtitle = "fuzz";
            if(nb && note_layout(true, false)) {
                int total = nvrows ? vrows[nvrows - 1].y + vrows[nvrows - 1].h : 0;
                draw_note(0, false);
                draw_note(total / 2, true);
                draw_note(total > VIEW_H ? total - VIEW_H : 0, false);
            }
            /* V200NOTEFIND: words of it looked for as the list and the viewer do: they agree, and every place is in the text */
            char what[CUDB_WHAT];
            fuzz_words(s, n, it, what);
            for(int m = 0; m < 2 && nb; m++) if(note_find(what, m ? CT_SHEET : CT_NOTE, true, n / 3, NULL)) {
                for(int i = 0; i < fnd.n; i++) if(fnd.hits[i].at < 0 || fnd.hits[i].len < 1 || fnd.hits[i].at + fnd.hits[i].len > nn) bad++;
                note_to_hit(1 << 20);
                draw_note(note_scroll, false);
                find_step(-1);
                draw_note(0, false);
                ran[6]++;
            }
            find_forget();
            bad += fuzz_scan("CUDB\\F.MD", s, n, it % 8 < 4 ? CT_SHEET : CT_NOTE, what);
            note_free();
            ran[1]++;
        }
        else if(kind == 2) {
            cudb_csv_t t;
            if(cudb_csv_scan(s, n, &t)) {
                for(int r = 0; r < t.rows && r < 40; r++) for(int c = 0; c < t.cols; c++) {
                    char cell[64];
                    double v;
                    cell_text(s, n, &t, r, c, cell, sizeof cell);
                    cudb_csv_cell(s, n, &t, r, c, cell, sizeof cell);
                    cudb_number(cell, &v);
                }
                char what[CUDB_WHAT];           /* V200NOTEFIND */
                cudb_query_t q;
                cudb_hit_t *h;
                fuzz_words(s, n, it, what);
                if(cudb_query(what, &q)) {
                    int k = cudb_csv_hits(s, n, &t, &q, false, &h);
                    for(int i = 0; i < k; i++) if(h[i].at < 0 || h[i].at / 32 >= t.rows || h[i].at % 32 >= t.cols) bad++;
                    if(k > 0) { free(h); ran[7]++; }
                }
                cudb_csv_free(&t);
                file_write_exact("CUDB\\F.CSV", b, n);
                bad += fuzz_scan("CUDB\\F.CSV", s, n, CT_TABLE, what);
            }
            ran[3]++;
        }
        else {
            char err[64];
            file_write_exact("CUDB\\F.CUI", b, n);
            pic_t p;
            memset(&p, 0, sizeof p);
            snprintf(p.path, sizeof p.path, "CUDB\\F.CUI");
            p.size = (uint32_t)n;
            p.pages = cudb_cui_pages(b, n, p.size, err, sizeof err);
            if(p.pages > 0 && 8 + 4 * p.pages <= n) {
                p.off = malloc(sizeof *p.off * p.pages);
                for(int i = 0; i < p.pages; i++) p.off[i] = (uint32_t)b[8 + 4 * i] << 24 | b[9 + 4 * i] << 16 | b[10 + 4 * i] << 8 | b[11 + 4 * i];
                for(int k = 0; k < p.pages && k < 3; k++) {
                    cudb_page_t pg;
                    if(!page_load(&p, k, &pg, err, sizeof err)) continue;
                    draw_page(&pg, 16, 0, 0, TOP, VIEW_H);
                    draw_page(&pg, 64, 10, 3, TOP, VIEW_H);
                    draw_page(&pg, 3, 0, 0, TOP, VIEW_H);
                    for(int y = -1; y <= pg.h; y += 7) cudb_row(&pg, y, 2, 40, row);
                    free(pg.data);
                    ran[5]++;
                }
                free(p.off);
            }
            ran[4]++;
        }
    }
    printf("cudb-fuzz %u %d: index %d, notes %d (maths drawn %d), tables %d, pictures %d (pages drawn %d)\n",
           seed, count, ran[0], ran[1], ran[2], ran[3], ran[4], ran[5]);
    printf("cudb-find: marked %d notes, %d tables; failures %d\n", ran[6], ran[7], bad);
    free(b); free(e); free(out); free(row);
    return bad != 0;
}

/* V101FILES: the picture decoders (cudb_img.c) and the folder's names on
   broken files: sim --cudb-fuzz SEED N FILE... with PNG, JPEG and BMP files to
   start from. Each try decodes at the viewer's two sizes and a small one; a
   file that does not open must say why (the message the viewer shows), and
   every one must end in one of the four answers. Returns the failures. */
typedef struct { uint8_t const *b; int n; } fuzz_src_t;
static int fuzz_read(void *ctx, uint32_t at, uint8_t *buf, int n)
{
    fuzz_src_t const *s = ctx;
    if(at >= (uint32_t)s->n) return 0;
    if(n > s->n - (int)at) n = s->n - (int)at;
    memcpy(buf, s->b + at, n);
    return n;
}
/* V101FILES: sim --cimg FILE W H: one picture file decoded as the viewer does
   (at most W x H), the result as a PPM on stdout, "cimg answer (why) WxH file
   WxH seconds" on stderr; the exit code is the answer (tests/v101filestest.py) */
#include <time.h>
int cudb_cimg_file(char const *path, int w, int h)
{
    FILE *f = fopen(path, "rb");
    if(!f) { fprintf(stderr, "cimg: no %s\n", path); return 9; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(size > 0 ? size : 1);
    if(!b || (long)fread(b, 1, size, f) != size) { fclose(f); return 9; }
    fclose(f);
    fuzz_src_t fs = { b, (int)size };
    cimg_src_t src = { fuzz_read, NULL, &fs, (uint32_t)size };
    cimg_t img;
    char why[48];
    clock_t t0 = clock();
    int rc = cimg_decode(&src, w, h, &img, why, sizeof why);
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    fprintf(stderr, "cimg %d (%s) %dx%d file %dx%d %.3fs\n", rc, why, img.w, img.h, img.fw, img.fh, secs);
    if(rc == CI_OK) {
        printf("P6\n%d %d\n255\n", img.w, img.h);
        for(int i = 0; i < img.w * img.h; i++) {
            uint16_t p = img.px[i];
            int r = p >> 11, g = (p >> 5) & 63, bl = p & 31;
            putchar(r << 3 | r >> 2);
            putchar(g << 2 | g >> 4);
            putchar(bl << 3 | bl >> 2);
        }
        free(img.px);
    }
    free(b);
    return rc;
}

int cudb_fuzz_img(uint32_t seed, int count, char **files, int nfiles)
{
    enum { ICAP = 1 << 20 };
    uint8_t *seedb[32], *b = malloc(ICAP);
    int seedn[32], ns = 0, bad = 0, rc_count[6] = { 0 };
    for(int i = 0; i < nfiles && ns < 32; i++) {
        FILE *f = fopen(files[i], "rb");
        if(!f) continue;
        seedb[ns] = malloc(ICAP);
        seedn[ns] = (int)fread(seedb[ns], 1, ICAP, f);
        fclose(f);
        ns++;
    }
    if(!b || !ns) { printf("cudb-fuzz-img: no files\n"); return 1; }
    rs = seed ? seed : 1;
    static int const sizes[3][2] = { { CUDB_PIC_W, CUDB_PIC_H }, { OS_W, OS_H - 23 }, { 37, 21 } };
    for(int it = 0; it < count; it++) {
        int k = it % ns, n = seedn[k];
        memcpy(b, seedb[k], n);
        if(it >= ns) {
            n = mutate(b, n, ICAP);
            /* the headers, where a decoder's sizes and tables come from */
            int m = (int)(rnd() % 6);
            while(m-- > 0 && n > 0) {
                int lim = n < 1024 ? n : 1024, i = (int)(rnd() % lim);
                b[i] = rnd() % 3 ? (uint8_t)rnd() : (uint8_t)(b[i] ^ (1 << (rnd() % 8)));
            }
        }
        fuzz_src_t fs = { b, n };
        cimg_src_t src = { fuzz_read, NULL, &fs, (uint32_t)n };
        int sz = (int)(rnd() % 3);
        cimg_t img;
        char why[48];
        int rc = cimg_decode(&src, sizes[sz][0], sizes[sz][1], &img, why, sizeof why);
        if(rc < 0 || rc > 4) { printf("try %d: answer %d\n", it, rc); bad++; continue; }
        rc_count[rc]++;
        if(rc == CI_OK) {
            if(!img.px || img.w < 1 || img.h < 1 || img.w > sizes[sz][0] || img.h > sizes[sz][1]) { printf("try %d: picture %dx%d\n", it, img.w, img.h); bad++; }
            /* every pixel read once, as the viewer's drawing does */
            uint32_t sum = 0;
            for(int i = 0; img.px && i < img.w * img.h; i++) sum += img.px[i];
            (void)sum;
            free(img.px);
        }
        else if(rc != CI_STOPPED && !why[0]) { printf("try %d: answer %d without a reason\n", it, rc); bad++; }
        else if(img.px) { printf("try %d: pixels left with answer %d\n", it, rc); bad++; }
    }
    /* the folder's names: kinds, titles and their order */
    for(int it = 0; it < count; it++) {
        char name[CUDB_NAME + 8], title[81];
        int n = (int)(rnd() % (CUDB_NAME + 4));
        for(int i = 0; i < n; i++) {
            uint8_t c = (uint8_t)rnd();
            name[i] = (char)(rnd() % 4 ? "abc.Z9 _-.txtmdcsvpngjpegbmppdf"[rnd() % 31] : (c ? c : 'x'));
        }
        name[n] = 0;
        int raw;
        cudb_kind_of(name, it & 1, &raw);
        cudb_title_of(name, title, sizeof title);
        cudb_natcmp(name, title);
    }
    printf("cudb-fuzz-img %u %d: opened %d, can't open %d, damaged %d, no memory %d; failures %d\n",
           seed, count, rc_count[CI_OK], rc_count[CI_UNSUPPORTED], rc_count[CI_DAMAGED], rc_count[CI_MEMORY], bad);
    for(int i = 0; i < ns; i++) free(seedb[i]);
    free(b);
    return bad;
}
#endif
