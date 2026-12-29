/* V200KINFIX: Memory's file explorer (Kin1009's, pull request 149): Storage Memory with the + on; memory.c has Casio's own,
   for the + off.

   - The list is Casio's (folders first, the icon, the name, the size), with whole names. OK opens: a folder; a text in
     the editor (textedit.c); a drawing of Geometry's is loaded. A letter key goes to the next name that starts with it.
   - TOOLS: Open, New File, New Folder, Copy, Move (then Paste Here in another folder), Rename, Delete, Detail, Sort,
     Hide Hidden Files (on: names that start with "." are not listed; kept). DEL deletes too. Every delete asks.
   - Care: CG100+'s own files and those that start it are only shown (fx_protected). A file is replaced only when the new
     one is written whole and read back (fx_save); a move deletes the original only after the copy was read back; a
     folder is copied or deleted only if everything in it can be. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "memory.h"
#include "explorer.h"
#include "cudb.h"
#include "lock.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef M2_HOST
#define cg_files_sandbox false          /* (lib/files.c: nothing is written; not in the simulator) */
#endif

#define VIS     6
#define LISTED  400                     /* entries read of a folder */
#define DEPTH   3                       /* folders in folders (lib/files.c's limit) */
#define NAME_IN 20                      /* letters typed for a name */
#define CHUNK   32768
#define NAME_W  216                     /* Casio's room for a name: 12 of its letters, "Formulae.txt" */
#define BLUE    0x001f
#define TMP     ".cgt"                  /* NAME.cgt: the new NAME until it is whole */

static file_find_t *ent;
static int n_ent;
static bool more;                       /* the folder has more than LISTED */
static int sel, top;
static char dir[FX_PATH + 1];           /* "" (the root), "DATA", "DATA\\OLD" */
static int depth;
static bool home;
static int sorted;                      /* 0 name, 1 size, 2 kind */
static char held[FX_PATH + 1];          /* Copy, Move: the file or folder to paste ("" none) */
static bool held_move, held_folder;

static char const *const ok_cancel[2] = { "OK", "Cancel" };

/* Names that start with "." are left out unless Tools > Hide Hidden Files is off */
static bool hiding(void) { return !(set_v[SI_OSSAVE] & OSSAVE_DOTFILES); }

//--- names -----------------------------------------------------------------------------

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int ci_cmp(char const *a, char const *b)
{
    while(*a && up((uint8_t)*a) == up((uint8_t)*b)) a++, b++;
    return up((uint8_t)*a) - up((uint8_t)*b);
}
static char const *base_of(char const *path)
{
    char const *s = strrchr(path, '\\');
    return s ? s + 1 : path;
}
static char const *ext_of(char const *name)
{
    char const *d = strrchr(name, '.');
    return d && d != name ? d : name + strlen(name);
}
static bool ext_is(char const *name, char const *e) { return !ci_cmp(ext_of(name), e); }

/* folder\name; false: longer than a path can be */
static bool join(char *out, char const *folder, char const *name)
{
    if(strlen(folder) + strlen(name) + 1 > FX_PATH) { out[0] = 0; return false; }
    snprintf(out, FX_PATH + 1, "%s%s%s", folder, folder[0] ? "\\" : "", name);
    return true;
}
static bool child(char *out, char const *name) { return join(out, dir, name); }

void fx_shown(char const *name, char *out, int size)
{
    char u[3 * FX_PATH + 2];
    int k = 0;
    for(; *name && k < (int)sizeof u - 4; name++) {
        uint8_t c = (uint8_t)*name;
        if(c == '?') { memcpy(u + k, "\xef\xbf\xbd", 3); k += 3; }      /* (a letter past Latin-1, which lib/files.c hands over so) */
        else if(c < 0x80) u[k++] = (char)c;
        else { u[k++] = (char)(0xc0 | c >> 6); u[k++] = (char)(0x80 | (c & 0x3f)); }
    }
    cudb_text(u, k, out, size);
}

bool fx_protected(char const *path)
{
    /* the add-in, what starts it, the loader's program, an update by cable under way (all in the root) */
    static char const *const own[] = { "CGOS.g3a", "CUSTART.BIN", "CUHOOKS.BIN", "mpm.bin", "PUTPART.BIN", "PUTROOM.BIN",
        EACT_FILE };
    if(strchr(path, '\\')) return false;
    for(unsigned i = 0; i < sizeof own / sizeof *own; i++) if(!ci_cmp(path, own[i])) return true;
    if(ext_is(path, ".CGP")) return true;   /* V200CORE: its parts */
    static char const mine[] = "CG100P.";           /* the settings, variables, themes, log ... */
    for(int i = 0; mine[i]; i++) if(up((uint8_t)path[i]) != mine[i]) return false;
    return true;
}

static void draw(void);
static void say(char const *l1, char const *l2) { popup_message(l1, l2, draw); }
static bool guarded(char const *path)
{
    if(!strchr(path, '\\') && lock_exists() && lock_is_file(path)) {     /* LOCK */
        say("Delete the password in", "System first.");
        return true;
    }
    if(!fx_protected(path)) return false;
    say("Protected file", "CG100+ needs it.");
    return true;
}

//--- reading and writing -----------------------------------------------------------------

/* a file's bytes are those of b (or, b NULL, of the file other) */
static bool same(char const *path, uint8_t const *b, char const *other, int n)
{
    if(file_size(path) != n) return false;
    uint8_t *t = malloc(2 * CHUNK);
    bool ok = t != NULL;
    for(int at = 0; ok && at < n; at += CHUNK) {
        int k = n - at > CHUNK ? CHUNK : n - at;
        ok = file_read_part(path, at, t, k) == k
          && (b || file_read_part(other, at, t + CHUNK, k) == k) && !memcmp(t, b ? b + at : t + CHUNK, k);
    }
    free(t);
    return ok;
}

/* path is not there: the bytes b, or the file from, written to it and read back */
static int write_new(char const *path, uint8_t const *b, char const *from, int n)
{
    int r = 0;
    if(!n) r = file_write_exact(path, "", 0);
    uint8_t *t = b || !n ? NULL : malloc(CHUNK);
    if(!b && n && !t) return -1;
    for(int at = 0; at < n && r >= 0; at += CHUNK) {
        int k = n - at > CHUNK ? CHUNK : n - at;
        if(n > 2 * CHUNK) {
            char s[2 * FILE_NAME_MAX + 2];
            fx_shown(base_of(path), s, sizeof s);
            draw();
            popup_progress(s, (int)(1000LL * at / n));
            dupdate();
        }
        if(!b && file_read_part(from, at, t, k) != k) r = -1;
        else r = file_write_part_exact(path, at, b ? b + at : t, k, n);
    }
    free(t);
    if(r >= 0 && !cg_files_sandbox && !same(path, b, from, n)) r = -1;
    if(r < 0) file_delete(path);
    return r < 0 ? r : 0;
}

/* path, there already or not, becomes b (or a copy of from) */
static int put_file(char const *path, uint8_t const *b, char const *from, int n)
{
    if(file_size(path) < 0) return write_new(path, b, from, n);
    char tmp[FX_PATH + 1];
    if(strlen(base_of(path)) + strlen(TMP) > FILE_NAME_MAX || strlen(path) + strlen(TMP) > FX_PATH) return -1;
    snprintf(tmp, sizeof tmp, "%s" TMP, path);
    file_delete(tmp);
    int r = write_new(tmp, b, from, n);
    if(r < 0) return r;
    if(file_delete(path) < 0) { file_delete(tmp); return -1; }
    return file_rename(tmp, path) < 0 && !cg_files_sandbox ? -1 : 0;       /* (NAME.cgt is whole: recover) */
}
int fx_save(char const *path, void const *b, int n) { return put_file(path, b, NULL, n); }
/* The power went during put_file: NAME there, NAME.cgt may be cut short; NAME gone, NAME.cgt is the new one, whole */
static bool recover(void)
{
    bool any = false;
    for(int i = 0; i < n_ent; i++) {
        if(ent[i].folder || ent[i].cut || !ext_is(ent[i].name, TMP)) continue;
        char tmp[FX_PATH + 1], path[FX_PATH + 1];
        if(!child(tmp, ent[i].name)) continue;
        snprintf(path, sizeof path, "%s", tmp);
        path[strlen(path) - strlen(TMP)] = 0;
        any = (file_size(path) >= 0 ? file_delete(tmp) : file_rename(tmp, path)) >= 0 || any;
    }
    return any;
}

//--- the list ------------------------------------------------------------------------------

static int by_order(void const *a, void const *b)
{
    file_find_t const *x = a, *y = b;
    if(x->folder != y->folder) return x->folder ? -1 : 1;
    if(sorted == 1 && x->size != y->size) return x->size > y->size ? -1 : 1;
    int c = sorted == 2 ? ci_cmp(ext_of(x->name), ext_of(y->name)) : 0;
    if(!c) c = cudb_natcmp(x->name, y->name);
    return c ? c : strcmp(x->name, y->name);
}

static bool dots(char const *n) { return !strcmp(n, ".") || !strcmp(n, ".."); }
static void read_names(void)
{
    char pat[FX_PATH + 3];
    snprintf(pat, sizeof pat, "%s%s*", dir, dir[0] ? "\\" : "");
    int n = file_find_all(pat, ent, LISTED), k = 0;
    more = n == LISTED;
    for(int i = 0; i < n; i++)
        if(ent[i].name[0] != '@' && !dots(ent[i].name) && !(ent[i].name[0] == '.' && hiding()))     /* (the OS's own, and hidden ones) */
            ent[k++] = ent[i];
    n_ent = k;
}
static void read_dir(void)
{
    read_names();
    if(recover()) read_names();
    qsort(ent, n_ent, sizeof *ent, by_order);
    mem_count_free();
}
static void light(char const *name)
{
    for(int i = 0; i < n_ent; i++) if(!strcmp(ent[i].name, name)) sel = i;
}
static int find(char const *name)
{
    for(int i = 0; i < n_ent; i++) if(!ci_cmp(ent[i].name, name)) return i;
    return -1;
}
static void again(char const *name)
{
    read_dir();
    if(name) light(name);
}

/* s in width px, its end left out for "..." */
static void cut_to(char t[2 * FX_PATH + 4], osfont_t f, char const *s, int width)
{
    snprintf(t, 2 * FX_PATH + 1, "%s", s);
    if(os_text_raw_width(f, t) > width) {
        int fit = 0;
        for(int n = 0; s[n]; ) {
            n += cudb_char_len(s + n);
            memcpy(t, s, n);
            strcpy(t + n, "...");
            if(os_text_raw_width(f, t) > width) break;
            fit = n;
        }
        memcpy(t, s, fit);
        strcpy(t + fit, "...");
    }
}
static void put_cut(int x, int y, osfont_t f, uint16_t c, char const *s, int width)
{
    char t[2 * FX_PATH + 4];
    cut_to(t, f, s, width);
    os_text_raw(FR_X + x, FR_Y + y, f, c, t);
}

/* The lit name where it is too long for its room (Kin1009's idea): it moves along until a key, to its end, waits there and starts
   again. Only its own rows are drawn: as they are without a name (kept by name_room), the name, and what is beside its room */
#define MOVE_MS   40
#define MOVE_PX   2
#define MOVE_REST 1000                  /* at both ends */
static struct { uint16_t *was; int x, y, room; uint16_t c; char s[2 * FX_PATH + 4]; } mv;
static void name_room(int x, int y, int room, char const *s, uint16_t c)    /* before the name is drawn */
{
    if(!mv.was) mv.was = malloc(24 * DWIDTH * 2);
    if(!mv.was) return;
    mv.x = FR_X + x, mv.y = FR_Y + y, mv.c = c;
    mv.room = room;
    strcpy(mv.s, s);
    memcpy(mv.was, gint_vram + DWIDTH * mv.y, 24 * DWIDTH * 2);
}
static void name_at(int off)
{
    memcpy(gint_vram + DWIDTH * mv.y, mv.was, 24 * DWIDTH * 2);
    os_text_raw(mv.x - off, mv.y + 3, OSF_MENU, mv.c, mv.s);
    for(int r = 0; r < 24; r++) {
        uint16_t *v = gint_vram + DWIDTH * (mv.y + r), *w = mv.was + DWIDTH * r;
        int e = mv.x + mv.room;
        memcpy(v, w, mv.x * 2);
        memcpy(v + e, w + e, (DWIDTH - e) * 2);
    }
}
static int name_wait(void)
{
    int k = -1, end = mv.room ? os_text_raw_width(OSF_MENU, mv.s) - mv.room : 0;
    if(end <= 0) k = key_wait();
    else for(int off = 0; k < 0; ) {
        k = key_wait_timeout(off == 0 || off == end ? MOVE_REST : MOVE_MS);
        if(k >= 0) break;
        off = off == end ? 0 : off + MOVE_PX > end ? end : off + MOVE_PX;
        name_at(off);
        dupdate();
    }
    mv.room = 0;
    return k;
}

static void draw(void)
{
    mv.room = 0;
    if(sel >= n_ent) sel = n_ent - 1;
    if(sel < 0) sel = 0;
    if(sel < top) top = sel;
    if(sel >= top + VIS) top = sel - VIS + 1;
    if(top > (n_ent > VIS ? n_ent - VIS : 0)) top = n_ent > VIS ? n_ent - VIS : 0;

    os_clear();
    mem_status();
    if(held[0]) {
        char const *t = held_move ? "Move" : "Copy";
        os_text(FR_X + at_right(376) - os_text_width(OSF_MENU, t), FR_Y + 3, OSF_MENU, OS_WHITE, t);
    }
    os_text(FR_X, FR_Y + 24, OSF_MATH, BLUE, "SMEM");
    char s[2 * FX_PATH + 4];
    /* (after Copy or Move: what is left to do, where the eye is) */
    char const *how = held[0] ? "[TOOLS]:Paste Here" : more ? "First 400" : "";
    int how_x = at_right(376) - os_text_width(OSF_MENU, how);
    if(*how) os_text(FR_X + how_x, FR_Y + 30, OSF_MENU, held[0] ? BLUE : 0x8410, how);
    if(dir[0]) {
        char p[FX_PATH + 2];
        snprintf(p, sizeof p, "\\%s", dir);
        fx_shown(p, s, sizeof s);
        put_cut(84, 30, OSF_MENU, OS_BLACK, s, how_x - 84 - (*how ? 8 : 0));
    }
    if(!n_ent)
        os_text(FR_X + (at_right(384) - os_text_width(OSF_MATH, "No Data")) / 2 - 3, FR_Y + at_mid_y(96), OSF_MATH, 0x8c51, "No Data");
    for(int i = top, y = 48; i < n_ent && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end()) {
        file_find_t const *e = &ent[i];
        bool lit = i == sel;
        mem_row(y, e->name, e->folder ? -1 : (int)e->size, e->folder, lit, n_ent > VIS);
        fx_shown(e->name, s, sizeof s);
        int room = e->folder ? at_right(350) - 36 : NAME_W;
        bool small = os_text_raw_width(OSF_MATH, s) > room;     /* (this one only: Casio's letters for the others) */
        if(lit && small) name_room(36, y, room, s, OS_WHITE);
        put_cut(36, y + (small ? 3 : 0), small ? OSF_MENU : OSF_MATH, lit ? OS_WHITE : OS_BLACK, s, room);
    }
    mem_scrollbar(n_ent, top);
    mem_tabs();
}

//--- folders, everything in them ---------------------------------------------------------------

typedef struct { int files, folders; uint32_t room; bool bad; } tree_t;     /* bad: something in it cannot be reached */
static int list_in(char const *path, file_find_t **f)
{
    char pat[FX_PATH + 3];
    snprintf(pat, sizeof pat, "%s\\*", path);
    *f = malloc(LISTED * sizeof **f);
    return *f ? file_find_all(pat, *f, LISTED) : -1;
}
/* level: the folder's own, 1 in the root. extra: how much longer the paths get, and how much deeper, where it goes */
static void measure(char const *path, int level, int extra, int deeper, tree_t *t)
{
    file_find_t *f;
    int n = list_in(path, &f);
    if(n < 0 || n == LISTED || level + deeper > DEPTH || level > DEPTH) t->bad = true;
    for(int i = 0; i < n && !t->bad; i++) {
        char sub[FX_PATH + 1];
        if(dots(f[i].name)) continue;
        if(f[i].cut || (f[i].name[0] == '.' && hiding()) || f[i].name[0] == ' ' || !join(sub, path, f[i].name) || (int)strlen(sub) + extra > FX_PATH) { t->bad = true; break; }
        t->room += (f[i].size + 4095) / 4096 * 4096;
        if(!f[i].folder) { t->files++; continue; }
        t->folders++;
        t->room += 4096;
        measure(sub, level + 1, extra, deeper, t);
    }
    free(f);
}
static int level_of(char const *path)
{
    int n = 1;
    while((path = strchr(path, '\\'))) { n++; path++; }
    return n;
}

static int delete_all(char const *path, bool folder)
{
    int r = 0;
    if(folder) {
        file_find_t *f;
        int n = list_in(path, &f);
        if(n < 0) r = -1;
        for(int i = 0; i < n && r >= 0; i++) {
            char sub[FX_PATH + 1];
            if(dots(f[i].name)) continue;
            r = join(sub, path, f[i].name) ? delete_all(sub, f[i].folder) : -1;
        }
        free(f);
    }
    return r < 0 ? r : file_delete(path);
}

/* to is not there */
static int copy_all(char const *from, char const *to, bool folder, uint32_t size)
{
    if(!folder) return write_new(to, NULL, from, (int)size);
    if(file_mkdir(to) < 0) return -1;
    file_find_t *f;
    int n = list_in(from, &f), r = n < 0 ? -1 : 0;
    for(int i = 0; i < n && r >= 0; i++) {
        char a[FX_PATH + 1], b[FX_PATH + 1];
        if(dots(f[i].name)) continue;
        r = join(a, from, f[i].name) && join(b, to, f[i].name) ? copy_all(a, b, f[i].folder, f[i].size) : -1;
    }
    free(f);
    return r;
}

//--- what TOOLS does ---------------------------------------------------------------------------

/* a name in a box: what its panel has room for, a scroll bar beside it too */
static void in_box(char out[2 * FX_PATH + 4], char const *name)
{
    char s[2 * FILE_NAME_MAX + 2];
    fx_shown(name, s, sizeof s);
    cut_to(out, OSF_MENU, s, 290);
}
static bool ask(char const *q, char const *name)
{
    char t[2 * FX_PATH + 40], s[2 * FX_PATH + 4];
    in_box(s, name);
    snprintf(t, sizeof t, "%s\n%s", TR(q), s);
    return popup_ask(t, ok_cancel, 2, draw) == 0;
}
static bool reachable(file_find_t const *e)
{
    if(!e->cut) return true;
    popup_message3("Can't open: its name is too long", "or has letters the calculator", "lacks. Rename it on a computer.", draw);
    return false;
}

static void delete_one(void)
{
    file_find_t const *e = &ent[sel];
    char path[FX_PATH + 1];
    if(!reachable(e)) return;
    if(!child(path, e->name)) { say("The path is too long.", NULL); return; }
    if(guarded(path)) return;
    if(e->folder) {
        tree_t t = { 0 };
        measure(path, depth + 1, 0, 0, &t);
        if(t.bad) { say("Can't delete this folder:", "some files in it can't be reached."); return; }
        if(t.files + t.folders) {
            /* (Cancel is lit: everything in it goes) */
            static char const *const no_yes[2] = { "Cancel", "Delete all of it" };
            char s[2 * FX_PATH + 4], q[2 * FX_PATH + 60];
            in_box(s, e->name);
            snprintf(q, sizeof q, "%s\nFiles: %d  Folders: %d", s, t.files, t.folders);
            if(popup_ask(q, no_yes, 2, draw) != 1) return;
        }
        else if(!ask("Delete?", e->name)) return;
    }
    else if(!ask(ext_is(e->name, ".g3a") ? "Delete this add-in?" : "Delete?", e->name)) return;
    int r = delete_all(path, e->folder);
    if(!strcmp(path, held)) held[0] = 0;
    again(NULL);
    if(r < 0) say("Not everything was deleted.", NULL);
}

/* the name typed, with ext; false: BACK, or no good (said) */
static bool ask_name(char const *label, char *base, char const *ext, char *name, char *path)
{
    int had = (int)strlen(base);            /* (a name from a computer may be longer: none of it is lost) */
    if(!popup_filename(label, base, had > NAME_IN ? had : NAME_IN, draw)) return false;
    if(strlen(base) + strlen(ext) > FILE_NAME_MAX) { say("The name is too long.", NULL); return false; }
    snprintf(name, FILE_NAME_MAX + 1, "%s%s", base, ext);
    if(!child(path, name)) { say("The path is too long.", NULL); return false; }
    return !guarded(path);
}

static void make_folder(void)
{
    char base[NAME_IN + 4] = "", name[FILE_NAME_MAX + 1], path[FX_PATH + 1];
    if(depth >= DEPTH) { say("Folders go three deep", "at most."); return; }
    if(!ask_name("Folder Name:", base, "", name, path)) return;
    if(find(name) >= 0) { say("Already Exists", NULL); return; }
    int r = file_mkdir(path);
    again(name);
    if(r < 0) say("Not made", "Storage full?");
}

static void make_file(void)
{
    static char const *const kinds[4] = { "Text (.txt)", "Note (.md)", "Table (.csv)", "Python (.py)" };
    static char const *const ext[4] = { ".txt", ".md", ".csv", ".py" };
    char base[NAME_IN + 4] = "", name[FILE_NAME_MAX + 1], path[FX_PATH + 1];
    int k = popup_menu("New File", kinds, 4, draw);
    if(k < 0 || !ask_name("File Name:", base, ext[k], name, path)) return;
    if(find(name) >= 0) { say("Already Exists", NULL); return; }
    int r = file_write_exact(path, "", 0);
    again(name);
    if(r < 0) { say("Not made", "Storage full?"); return; }
    home = ted_open(path, draw);
    again(name);
}

static void rename_one(void)
{
    file_find_t const *e = &ent[sel];
    char from[FX_PATH + 1], to[FX_PATH + 1], base[FILE_NAME_MAX + 1], name[FILE_NAME_MAX + 1], ext[FILE_NAME_MAX + 1];
    if(!reachable(e)) return;
    if(!child(from, e->name)) { say("The path is too long.", NULL); return; }
    if(guarded(from)) return;
    snprintf(ext, sizeof ext, "%s", e->folder ? "" : ext_of(e->name));      /* (the kind stays) */
    snprintf(base, sizeof base, "%s", e->name);
    base[strlen(base) - strlen(ext)] = 0;
    for(char const *c = base; *c; c++) if((uint8_t)*c >= 0x80) { base[0] = 0; break; }
    if(e->folder) {
        /* (what is in it must still be reached by its new, longer name) */
        tree_t t = { 0 };
        measure(from, depth + 1, 0, 0, &t);
        if(t.bad) { say("Can't rename this folder:", "some files in it can't be reached."); return; }
    }
    if(!ask_name("Rename:", base, ext, name, to) || !strcmp(from, to)) return;
    int at = find(name);
    if(at >= 0 && at != sel) { say("Already Exists", NULL); return; }
    if(e->folder) {
        tree_t t = { 0 };
        measure(from, depth + 1, (int)strlen(to) - (int)strlen(from), 0, &t);
        if(t.bad) { say("The path is too long.", NULL); return; }
    }
    int r = file_rename(from, to);
    held[0] = 0;
    again(r < 0 ? e->name : name);
    if(r < 0) say("Not renamed", NULL);
}

static void hold(bool move)
{
    file_find_t const *e = &ent[sel];
    char path[FX_PATH + 1];
    if(!reachable(e)) return;
    if(!child(path, e->name)) { say("The path is too long.", NULL); return; }
    if(guarded(path)) return;
    strcpy(held, path);
    held_move = move;
    held_folder = e->folder;
}

/* NAME-2.EXT, NAME-3.EXT ...: free in this folder */
static bool free_name(char const *name, char *out)
{
    char const *ext = held_folder ? name + strlen(name) : ext_of(name);
    int b = (int)(ext - name);
    for(int i = 2; i < 100; i++) {
        if(b + 3 + strlen(ext) > FILE_NAME_MAX) return false;
        memcpy(out, name, b);
        snprintf(out + b, FILE_NAME_MAX + 1 - b, "-%d%s", i, ext);
        if(find(out) < 0) return true;
    }
    return false;
}

static void paste(void)
{
    char to[FX_PATH + 1], name[FILE_NAME_MAX + 1];
    snprintf(name, sizeof name, "%s", base_of(held));
    int size = held_folder ? 0 : file_size(held), at = find(name);
    if(!held_folder && size < 0) { held[0] = 0; say("File missing", NULL); return; }
    bool over = false;
    if(!child(to, name)) { say("The path is too long.", NULL); return; }
    if(!strcmp(to, held)) {
        if(held_move) { held[0] = 0; return; }          /* (it is here) */
        char was[FILE_NAME_MAX + 1];
        strcpy(was, name);
        if(!free_name(was, name) || !child(to, name)) { say("The name is too long.", NULL); return; }
    }
    else if(at >= 0) {
        if(held_folder || ent[at].folder) { say("Already Exists", NULL); return; }
        char q[2 * FX_PATH + 60], s[2 * FX_PATH + 4];
        in_box(s, name);
        snprintf(q, sizeof q, "[%s]\nAlready Exists\nOverwrite OK?", s);
        if(guarded(to) || popup_ask(q, ok_cancel, 2, draw) != 0) return;
        child(to, ent[at].name);                        /* (its own capitals) */
        over = true;
    }
    if(guarded(to)) return;
    tree_t t = { 0, 0, ((uint32_t)size + 4095) / 4096 * 4096, false };
    if(held_folder) {
        size_t n = strlen(held);
        if(!strncmp(to, held, n) && to[n] == '\\') { say("A folder can't go", "into itself."); return; }
        if(depth >= DEPTH) { say("Folders go three deep", "at most."); return; }
        measure(held, level_of(held), (int)strlen(to) - (int)n, level_of(to) - level_of(held), &t);
        t.room += 4096;
        if(t.bad) { say("Can't paste this folder: too deep,", "or some files can't be reached."); return; }
    }
    if(t.room > mem_free()) { say("Not enough storage", NULL); return; }
    draw();
    int r = over ? put_file(to, NULL, held, size) : copy_all(held, to, held_folder, (uint32_t)size);
    if(r < 0 && held_folder) delete_all(to, true);      /* (new here: no half of a folder is left) */
    int gone = 0;
    if(r >= 0 && held_move) gone = delete_all(held, held_folder);
    if(r >= 0 && held_move) held[0] = 0;
    again(base_of(to));
    if(r < 0) say("Not pasted", "Storage full?");
    else if(gone < 0) say("Copied, but the original", "couldn't be deleted.");
}

static void detail(void)
{
    while(1) {
        file_find_t const *e = &ent[sel];
        char path[FX_PATH + 1], s[2 * FX_PATH + 4], t[48];
        bool ok = child(path, e->name);
        tree_t in = { 0 };
        if(e->folder && ok && !e->cut) measure(path, depth + 1, 0, 0, &in);
        os_clear();
        mem_status();
        fx_shown(e->name, s, sizeof s);
        bool big = os_text_raw_width(OSF_MATH, s) <= at_right(376) - 18;
        mv.room = 0;
        if(!big) name_room(18, 24, at_right(376) - 18, s, OS_BLACK);
        put_cut(18, big ? 24 : 27, big ? OSF_MATH : OSF_MENU, OS_BLACK, s, at_right(376) - 18);
        char const *kind = e->folder ? "Folder" : ext_is(e->name, ".txt") || ext_is(e->name, ".md") ? "Text File"
            : ext_is(e->name, ".g3a") ? "Add-In File" : mem_type(e->name);
        if(!strcmp(kind, "Unavailable File")) kind = "Other File";
        os_text(FR_X + 18, FR_Y + 48, OSF_MATH, OS_BLACK, kind);
        if(e->folder) snprintf(t, sizeof t, "Files:%d  Folders:%d", in.files, in.folders);
        else snprintf(t, sizeof t, "Size(Byte):%u", (unsigned)e->size);
        os_text(FR_X + 18, FR_Y + 96, OSF_MATH, OS_BLACK, t);
        if(ok && fx_protected(path)) os_text(FR_X + 18, FR_Y + 126, OSF_MENU, BLUE, "Protected: CG100+ needs this file.");
        else os_text(FR_X + 18, FR_Y + at_bottom(192), OSF_MENU, 0x8410, "[OK]:Open");
        dupdate();
        int k = name_wait();
        if(k == K_HOME) { home = true; return; }
        if(k == K_UP || k == K_DOWN) sel = list_step(k, sel, n_ent);
        else if(k == K_OK || k == K_EXE) { key_wait_release(); popup_from = -1; return; }
        else if(k == K_BACK || k == K_LEFT || k == K_AC) return;
    }
}

/* its first bytes are a text's */
static bool looks_text(char const *path, int size)
{
    char b[512];
    int n = size > (int)sizeof b ? (int)sizeof b : size;
    return !n || (file_read_part(path, 0, b, n) == n && ted_is_text(b, n));
}

static void open_one(void)
{
    file_find_t const *e = &ent[sel];
    char path[FX_PATH + 1], name[FILE_NAME_MAX + 1];
    if(!reachable(e)) return;
    if(!child(path, e->name)) { say("The path is too long.", NULL); return; }
    strcpy(name, e->name);
    if(e->folder) {
        if(depth >= DEPTH) { say("Folders go three deep", "at most."); return; }
        strcpy(dir, path);
        depth++;
        sel = top = 0;
        read_dir();
        return;
    }
    if(guarded(path)) return;
    int size = (int)e->size;
    if(ext_is(name, ".g4m")) { mem_load_g4m(path, size, draw); return; }
    if(!looks_text(path, size)) { say("Not a text file:", "it can't be opened here."); return; }
    if(size > TED_MAX) { say("Too long to open here", "(64 KB at most)."); return; }
    home = ted_open(path, draw);
    again(name);
}

static void tools(void)
{
    enum { T_PASTE, T_OPEN, T_FILE, T_FOLDER, T_COPY, T_MOVE, T_RENAME, T_DELETE, T_DETAIL, T_SORT, T_HIDE, T_N };
    static char const *const name[T_N] = { "Paste Here", "Open", "New File", "New Folder", "Copy", "Move", "Rename",
        "Delete", "Detail", "Sort", "Hide Hidden Files" };
    popitem_t it[T_N];
    int id[T_N], n = 0;
    for(int i = 0; i < T_N; i++) {
        if(i == T_PASTE && !held[0]) continue;
        if(!n_ent && i != T_PASTE && i != T_FILE && i != T_FOLDER && i != T_HIDE) continue;
        id[n] = i;
        it[n++] = (popitem_t){ name[i], NULL, i == T_FILE || i == T_SORT ? POP_CHEVRON
            : i == T_HIDE ? hiding() ? POP_TOGGLE_ON : POP_TOGGLE_OFF : 0 };
    }
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list("Tools", it, n, 0, draw);
    popup_whole_frame = whole;
    if(r < 0) return;
    switch(id[r]) {
    case T_PASTE: paste(); break;
    case T_OPEN: open_one(); break;
    case T_FILE: make_file(); break;
    case T_FOLDER: make_folder(); break;
    case T_COPY: hold(false); break;
    case T_MOVE: hold(true); break;
    case T_RENAME: rename_one(); break;
    case T_DELETE: delete_one(); break;
    case T_DETAIL:
        popup_from = 0;
        detail();
        if(popup_from < 0) { popup_from = 0; open_one(); }
        break;
    case T_SORT: {
        static char const *const by[3] = { "Name", "Size", "Kind" };
        char keep[FILE_NAME_MAX + 1];
        strcpy(keep, ent[sel].name);
        int s = popup_choose("Sort", by, 3, sorted, draw);
        if(s >= 0) { sorted = s; qsort(ent, n_ent, sizeof *ent, by_order); light(keep); }
        break; }
    case T_HIDE: {
        char keep[FILE_NAME_MAX + 1] = "";
        if(n_ent) strcpy(keep, ent[sel].name);
        set_v[SI_OSSAVE] ^= OSSAVE_DOTFILES;
        calc_save_settings();
        sel = top = 0;
        again(keep);
        break; }
    }
}

int explorer_tab(void)
{
    int ret = GO_HOME;
    ent = malloc(LISTED * sizeof *ent);
    if(!ent) return GO_HOME;
    dir[0] = held[0] = 0;
    depth = sel = top = 0;
    home = false;
    read_dir();
    if(ted_restore(draw)) home = true;
    else read_dir();
    while(!home) {
        draw();
        dupdate();
        int k = name_wait();
        if(k == K_HOME) break;
        if(k == K_PREVTAB || k == K_NEXTTAB) { ret = k; break; }
        if(k == K_BACK || (k == K_LEFT && depth)) {
            if(!depth) { if(held[0]) { held[0] = 0; continue; } break; }
            char left[FX_PATH + 1];
            strcpy(left, base_of(dir));
            char *cut = strrchr(dir, '\\');
            if(cut) *cut = 0;
            else dir[0] = 0;
            depth--;
            sel = top = 0;
            again(left);
            continue;
        }
        if(k == K_TOOLS) { tools(); continue; }
        if(!n_ent) continue;
        if(k == K_UP || k == K_DOWN) sel = list_step(k, sel, n_ent);
        sel = list_page(k, sel, top, VIS, n_ent);
        if(k == K_OK || k == K_EXE || (k == K_RIGHT && ent[sel].folder)) { open_one(); key_wait_release(); continue; }
        if(k == K_DEL) { delete_one(); continue; }
        char c = ted_letter(k);
        for(int i = 1; c && i <= n_ent; i++) {
            int j = (sel + i) % n_ent;
            if(up((uint8_t)ent[j].name[0]) == c) { sel = j; break; }
        }
    }
    free(mv.was);
    mv.was = NULL;
    free(ent);
    ent = NULL;
    n_ent = 0;
    return ret;
}
