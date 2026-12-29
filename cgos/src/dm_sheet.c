/* CG100+: the tables of Discrete (dm.h): arcs, distances, activities, a pay-off matrix. Typed once, on the heap while CG100+ runs.

   The editor: the lit cell black, EXE to the next one, OK too; letters without ALPHA where a name goes; BACK (or EXE after the last)
   back to the form. TOOLS: insert or delete a row, another size, clear. */
#include "dm.h"
#include "basen.h"
#include "osfont.h"
#include "eqapp.h"
#include "catalog.h"
#include "database.h"
#include "theme.h"
#include "undo.h"

extern bopti_image_t img_sys_status;
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);
void keypad_mod_clear(void);
enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };    /* calc.c's */

#define CELL 12
#define NAME 6
#define WIDE(s) ((s)->id == SH_ARCS ? 3 : (s)->cols)     /* cells kept for a row: a graph's arcs are a network's without the lengths */
typedef struct { uint8_t nr, nc; char *cell, *rn, *cn; } data_t;
static data_t *all[SH_N];

static data_t *data(cs_sheet_t const *s)
{
    data_t *d = all[s->id];
    if(d) { if(s->kind == SK_ROWS) d->nc = s->cols; return d; }
    d = calloc(1, sizeof *d + (size_t)s->rows * WIDE(s) * CELL + (s->rows + s->cols) * NAME);
    if(!d) return NULL;
    d->cell = (char *)(d + 1);
    d->rn = d->cell + (size_t)s->rows * WIDE(s) * CELL;
    d->cn = d->rn + s->rows * NAME;
    d->nc = s->kind == SK_ROWS ? s->cols : 0;
    return all[s->id] = d;
}
static char *cell(cs_sheet_t const *s, data_t *d, int r, int c) { return d->cell + (r * WIDE(s) + c) * CELL; }
char const *cs_cellat(cs_sheet_t const *s, int r, int c)
{
    data_t *d = data(s);
    return d && r >= 0 && c >= 0 && r < s->rows && c < s->cols ? cell(s, d, r, c) : "";
}
static bool row_used(cs_sheet_t const *s, data_t *d, int r)
{
    for(int c = 0; c < s->cols; c++) if(cell(s, d, r, c)[0]) return true;
    return false;
}
void cs_size(cs_sheet_t const *s, int *r, int *c)
{
    data_t *d = data(s);
    int nr = d ? d->nr : 0;
    if(d && s->kind == SK_ROWS) while(nr && !row_used(s, d, nr - 1)) nr--;
    *r = nr;
    *c = d ? d->nc : 0;
}
/* the i-th name after the first one: A, B, C; X, Y, Z; R1, R2 */
static char const *nth(char const *first, int n, int i)
{
    static char t[4][NAME + 4];
    static int k;
    char *o = t[k++ & 3];
    int at = n - 1;
    char c = first[at];
    memcpy(o, first, at);
    if(c >= '0' && c <= '9') snprintf(o + at, 6, "%d", c - '0' + i);
    else { int z = c - 'A' + i; o[at] = (char)('A' + z % 26); o[at + 1] = 0; }
    return o;
}
char const *cs_rname(cs_sheet_t const *s, int r)
{
    data_t *d = data(s);
    if(!d || r < 0 || r >= s->rows) return "";
    if(s->kind == SK_ROWS) return "";
    if(d->rn[r * NAME]) return d->rn + r * NAME;
    char const *h = s->heads ? s->heads : "A";
    return nth(h, (int)strcspn(h, "|"), r);
}
char const *cs_cname(cs_sheet_t const *s, int c)
{
    if(s->kind == SK_SYM) return cs_rname(s, c);
    data_t *d = data(s);
    if(!d || c < 0 || c >= s->cols) return "";
    if(s->kind == SK_GRID) {
        if(d->cn[c * NAME]) return d->cn + c * NAME;
        if(s->id == SH_TAB) return dm_tab_name(c, d->nc);
        char const *h = s->heads + strcspn(s->heads, "|") + 1;
        if(s->id == SH_PAY && d->nc > 3) return nth("W", 1, c - (d->nc - 4));      /* four are W, X, Y, Z */
        return nth(h, (int)strlen(h), c);
    }
    static char t[14];
    char const *p = s->heads;
    for(int i = 0; i < c; i++) p += strcspn(p, "|") + 1;
    int n = (int)strcspn(++p, "|");
    if(n > 13) n = 13;
    memcpy(t, p, n);
    t[n] = 0;
    return t;
}
static char type_of(cs_sheet_t const *s, int c)
{
    if(s->kind != SK_ROWS) return 'N';
    char const *p = s->heads;
    for(int i = 0; i < c; i++) p += strcspn(p, "|") + 1;
    return *p;
}
static size_t body(cs_sheet_t const *s) { return (size_t)s->rows * WIDE(s) * CELL + (s->rows + s->cols) * NAME; }
/* CRITSUBJECTSFIX: all of a table as bytes, for Undo: its size, the cells and names (undo.h) */
int cs_sheet_bytes(cs_sheet_t const *s) { return 2 + (int)body(s); }
void cs_sheet_save(cs_sheet_t const *s, uint8_t *to)
{
    data_t *d = data(s);
    if(!d) { memset(to, 0, cs_sheet_bytes(s)); return; }
    to[0] = d->nr; to[1] = d->nc;
    memcpy(to + 2, d->cell, body(s));
}
void cs_sheet_load(cs_sheet_t const *s, uint8_t const *from)
{
    data_t *d = data(s);
    if(!d) return;
    d->nr = from[0]; d->nc = from[1];
    memcpy(d->cell, from + 2, body(s));
}
static void clear(cs_sheet_t const *s, data_t *d)
{
    memset(d->cell, 0, body(s));
    d->nr = 0;
    if(s->kind != SK_ROWS) d->nc = 0;
}
static char const *part(char const *p, char const *end, char const *stop, char *out, int size)
{
    int n = 0;
    while(p < end && !strchr(stop, *p)) { if(n < size - 1) out[n++] = *p; p++; }
    out[n] = 0;
    return p;
}
void cs_sheet_fill(cs_sheet_t const *s, char const *v, int n)
{
    data_t *d = data(s);
    if(!d) return;
    clear(s, d);
    if(n <= 0) return;
    char const *p = v, *end = v + n;
    if(*p == '=') {
        for(int i = 0, col = 0; p < end && *p != '/'; i++) {
            char t[NAME];
            p = part(p + 1, end, ":|/", t, NAME);
            char *to = col ? d->cn : d->rn;
            if(i < (col ? s->cols : s->rows)) strcpy(to + i * NAME, t);
            if(p < end && *p == '|') { col = 1; i = -1; }
        }
        if(p < end) p++;
    }
    for(int r = 0; p < end && r < s->rows; r++) {
        for(int c = 0; p < end; c++) {
            char t[CELL];
            p = part(p, end, ":/", t, CELL);
            if(c < s->cols) {
                strcpy(cell(s, d, r, c), t);
                if(s->kind != SK_ROWS && c >= d->nc) d->nc = (uint8_t)(c + 1);
            }
            if(p >= end || *p == '/') break;
            p++;
        }
        d->nr = (uint8_t)(r + 1);
        if(p < end) p++;
    }
    if(s->kind == SK_SYM) {                     /* half a table is enough */
        if(d->nc > d->nr) d->nr = d->nc; else d->nc = d->nr;
        for(int r = 0; r < d->nr; r++) for(int c = 0; c < r; c++) {
            char *a = cell(s, d, r, c), *b = cell(s, d, c, r);
            if(!a[0]) strcpy(a, b); else if(!b[0]) strcpy(b, a);
        }
    }
}
void cs_sheet_text(cs_sheet_t const *s, char *out, int size)
{
    int r, c;
    cs_size(s, &r, &c);
    if(!r) snprintf(out, size, "(EXE: type them)");
    else if(s->kind == SK_ROWS) snprintf(out, size, "%d %s", r, r == 1 ? s->one : s->many);
    else if(s->kind == SK_SYM) snprintf(out, size, "%d %s", r, s->many);
    else snprintf(out, size, "%d row%s, %d column%s", r, r == 1 ? "" : "s", c, c == 1 ? "" : "s");
}

//--- The editor ---------------------------------------------------------------------------------------

#define TOP 48
#define RH 22
#define VR 7
static cs_sheet_t const *E;
static data_t *D;
static int er, ec, r0, c0;              /* the lit cell (-1: the names), the first ones on show */
static bool fresh;
static int lab_w(void) { return E->kind == SK_ROWS ? E->labels ? 62 : 28 : 60; }
static int col_w(int c)
{
    if(E->kind != SK_ROWS) return E->id == SH_TAB ? 48 : 62;
    int w = 10 * (int)strlen(cs_cname(E, c)) + 12, t = type_of(E, c), m = t == 'S' ? 32 : t == 'W' ? 92 : t == 'N' ? (E->id == SH_LP ? 48 : 60) : 56;
    return w > m ? w : m;
}
static int rows_shown(void) { return E->kind != SK_ROWS ? D->nr : D->nr < E->rows ? D->nr + 1 : E->rows; }
static char *lit_text(int *size)
{
    *size = NAME;
    if(er < 0) return (E->kind == SK_SYM ? D->rn : D->cn) + ec * NAME;
    if(ec < 0) return D->rn + er * NAME;
    *size = CELL;
    return cell(E, D, er, ec);
}
static void small(int x, int y, char const *s, uint16_t c, int x1)
{
    for(; *s && x + 9 < x1; s++, x += 10) {
        char one[3] = { *s, 0, 0 };
        if((unsigned char)*s == 0xe6 && s[1]) one[1] = *++s;
        bn_small_text(x, y, one, c);
    }
}
static char const *sign_of(char const *s) { return s[0] == '2' ? CS_GE : s[0] == '3' ? "=" : CS_LE; }
static char const *label_text(int r)
{
    static char t[16];
    if(E->kind != SK_ROWS) return cs_rname(E, r);
    if(!E->labels) { snprintf(t, sizeof t, "%d", r + 1); return t; }
    char const *p = E->labels;
    for(int i = 0; i < r && *p; i++) { char const *q = p + strcspn(p, "|"); if(!q[0] || !q[1]) break; p = q + 1; }
    int n = (int)strcspn(p, "|");
    memcpy(t, p, n < 15 ? n : 15);
    t[n < 15 ? n : 15] = 0;
    if(r && t[0] == '#') snprintf(t, sizeof t, "%d", r);
    return t;
}
static void draw(void)
{
    os_clear();
    os_status(&img_sys_status);
    keypad_mod_icon(FR_X + 16, FR_Y);
    eq_title(E->name);
    int n = rows_shown(), lw = lab_w(), xe = at_right(376);
    if(er >= 0 && er < r0) r0 = er;
    if(er >= r0 + VR) r0 = er - VR + 1;
    if(r0 > n - VR) r0 = n > VR ? n - VR : 0;
    if(ec >= 0 && ec < c0) c0 = ec;
    while(ec > c0) {                            /* the lit column whole on the screen */
        int x = lw;
        for(int c = c0; c <= ec; c++) x += col_w(c);
        if(x <= xe) break;
        c0++;
    }
    for(int r = -1; r < n && r < r0 + VR; r++) {
        if(r >= 0 && r < r0) continue;
        int y = r < 0 ? TOP : TOP + RH * (r - r0 + 1);
        for(int c = -1, x = 0; c < D->nc && x < xe - 20; x += c < 0 ? lw : col_w(c), c++) {
            if(c >= 0 && c < c0) { x -= col_w(c); continue; }
            int w = c < 0 ? lw : col_w(c);
            bool lit = r == er && c == ec, head = r < 0 || c < 0;
            if(r < 0 && c < 0) continue;
            int x1 = x + w - 2 < xe ? x + w - 2 : xe;
            if(lit) eq_bar(x + 1, y, x1, y + RH - 2, OS_BLACK);
            else if(E->kind == SK_SYM && r == c && r >= 0) eq_bar(x + 1, y, x1, y + RH - 2, 0xdefb);
            char const *t = r < 0 ? cs_cname(E, c) : c < 0 ? label_text(r) : cell(E, D, r, c);
            if(!head && type_of(E, c) == 'S' && (t[0] || row_used(E, D, r))) t = r || E->id != SH_LP ? sign_of(t) : "";
            uint16_t col = lit ? OS_WHITE : head ? 0x001f : OS_BLACK;
            int len = (int)strlen(t), room = (x1 - x - 4) / 10;
            if((unsigned char)t[0] == 0xe6) len = 1;
            else if(len > room && !head) { t += len - room; len = room; }
            small(x + 5, y + 2, t, col, x1 + 4);
            if(lit && !fresh) eq_bar(x + 5 + 10 * len, y + 2, x + 6 + 10 * len, y + RH - 4, OS_WHITE);
        }
        eq_bar(0, y + RH - 1, xe, y + RH - 1, r < 0 ? OS_BLACK : 0xdefb);
    }
    if(n > VR) {
        int track = at_bottom(214) - TOP, y0 = TOP + track * r0 / n, y1 = TOP + track * (r0 + VR) / n - 1;
        eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
        eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    }
#ifdef M2_HOST
    extern char *getenv(char const *);
    if(getenv("SIM_TEXTLOG")) fprintf(stderr, "SHEET %s %d,%d of %d,%d\n", E->name, er, ec, n, D->nc);
#endif
}
/* a number from a list; -1: BACK. It starts at 1 always: the digit pressed is the number taken */
static int how_many(char const *title, int least, int to, int now)
{
    int const from = 1;
    popitem_t it[24];
    static char t[24][4];
    int n = 0;
    for(int i = from; i <= to && n < 24; i++, n++) { snprintf(t[n], sizeof t[n], "%d", i); it[n] = (popitem_t){ t[n], i < least ? "2 or more" : NULL, 0 }; }
    int p = now >= least && now <= to ? now - from : to > 2 ? 2 : 0;
    do p = popup_list(title, it, n, p, draw); while(p >= 0 && from + p < least);
    return p < 0 ? -1 : from + p;
}
static bool ask_size(void)
{
    if(E->kind == SK_SYM) {
        int n = how_many("How many places?", 2, E->rows, D->nr);
        if(n < 0) return false;
        D->nr = D->nc = (uint8_t)n;
        return true;
    }
    int r = how_many("How many rows?", 1, E->rows, D->nr);
    if(r < 0) return false;
    int c = how_many("How many columns?", 1, E->cols, D->nc);
    if(c < 0) return false;
    D->nr = (uint8_t)r; D->nc = (uint8_t)c;
    return true;
}
/* letters come without ALPHA in a cell for names */
void cs_lock(bool on)
{
    cursor_t none = { NULL, 0 };
    int m = keypad_mod();
    if(on && m != MOD_ALOCK) {
        if(m == MOD_ALPHA || m == MOD_ALOCK_SHIFT) keypad_type(&none, K_ALPHA);
        if(keypad_mod() == MOD_NONE) keypad_type(&none, K_SHIFT);
        keypad_type(&none, K_ALPHA);
    }
    if(!on && m != MOD_NONE) { if(m == MOD_SHIFT) keypad_type(&none, K_SHIFT); else keypad_type(&none, K_ALPHA); }
}
static bool names_here(void) { char t = er < 0 || ec < 0 ? 'L' : type_of(E, ec); return t == 'L' || t == 'W'; }
static void go(int r, int c)
{
    er = r; ec = c;
    fresh = true;
    cs_lock(names_here());
}
/* EXE: the next cell; false: that was the last */
static bool next(void)
{
    if(er < 0) { if(ec + 1 < D->nc) go(er, ec + 1); else go(0, E->kind == SK_SYM && D->nc > 1 ? 1 : 0); return true; }
    if(ec < 0) { if(er + 1 < D->nr) go(er + 1, ec); else go(0, E->kind == SK_SYM && D->nc > 1 ? 1 : 0); return true; }
    if(E->kind == SK_ROWS) {
        if(!row_used(E, D, er) && er >= D->nr) return false;
        if(E->id == SH_LP && ec > 0 && ec < 4) {             /* the letters after the objective's last one: passed over */
            int last = 0;
            for(int c = 0; c < 4; c++) if(cell(E, D, 0, c)[0]) last = c;
            if(!er && !cell(E, D, 0, ec)[0]) { go(1, 0); return true; }
            if(er && ec >= last) { go(er, 4); return true; }
        }
        if(ec + 1 < D->nc && !(E->id == SH_LP && !er && type_of(E, ec + 1) == 'S')) { go(er, ec + 1); return true; }     /* (the objective has no sign and value) */
        if(er + 1 >= E->rows) return false;
        go(er + 1, 0);
        return true;
    }
    if(ec + 1 < D->nc) { go(er, ec + 1); return true; }
    if(er + 1 >= D->nr || (E->kind == SK_SYM && er + 2 >= D->nr)) return false;
    go(er + 1, E->kind == SK_SYM ? er + 2 : 0);
    return true;
}
/* SHIFT BACK, SHIFT OK: a value typed over or deleted, a row, all of it */
static void *u_snap(int *size)
{
    uint8_t *p = malloc(*size = 2 + cs_sheet_bytes(E));
    if(p) { p[0] = (uint8_t)(er + 1); p[1] = (uint8_t)(ec + 1); cs_sheet_save(E, p + 2); }
    return p;
}
static void u_put(void const *d, int size)
{
    uint8_t const *p = d;
    (void)size;
    cs_sheet_load(E, p + 2);
    go(p[0] - 1, p[1] - 1);
}
static undo_grid_t const s_undo = { u_snap, u_put, 2 };
static void changed(void)
{
    if(er < 0 || ec < 0) return;
    if(E->kind == SK_ROWS) {
        if(er >= D->nr) D->nr = (uint8_t)(er + 1);
        while(D->nr && !row_used(E, D, D->nr - 1)) D->nr--;
    }
    if(E->kind == SK_SYM) strcpy(cell(E, D, ec, er), cell(E, D, er, ec));
}
static void move_rows(int r, bool in)           /* a row put in before r, or r taken out */
{
    int w = WIDE(E) * CELL;
    char *at = cell(E, D, r, 0);
    if(in) {
        if(D->nr >= E->rows) return;
        memmove(at + w, at, (size_t)(D->nr - r) * w);
        memset(at, 0, w);
        D->nr++;
    }
    else {
        memmove(at, at + w, (size_t)(D->nr - 1 - r) * w);
        memset(cell(E, D, D->nr - 1, 0), 0, w);
        D->nr--;
    }
}
static bool tools(void)
{
    popitem_t it[4];
    int act[4], n = 0;
    if(E->kind == SK_ROWS && er < D->nr) {
        it[n] = (popitem_t){ "Insert Row", NULL, 0 }; act[n++] = 0;
        it[n] = (popitem_t){ "Delete Row", NULL, 0 }; act[n++] = 1;
    }
    if(E->kind != SK_ROWS) { it[n] = (popitem_t){ "Size", NULL, 0 }; act[n++] = 2; it[n] = (popitem_t){ "Names", NULL, 0 }; act[n++] = 3; }
    it[n] = (popitem_t){ "Clear All", NULL, 0 }; act[n++] = 4;
    int p = popup_list("TOOLS", it, n, 0, draw);
    if(p < 0) return true;
    if(act[p] == 4 && !popup_clear_all(draw)) return true;
    if(act[p] != 3) undo_grid_save(&s_undo);
    if(act[p] < 2) { move_rows(er, act[p] == 0); go(er, 0); }
    if(act[p] == 2) { ask_size(); go(0, E->kind == SK_SYM ? 1 : 0); }
    if(act[p] == 3) go(E->kind == SK_SYM ? -1 : 0, E->kind == SK_SYM ? 0 : -1);
    if(act[p] == 4) {
        clear(E, D);
        if(E->kind != SK_ROWS && !ask_size()) return false;
        go(0, E->kind == SK_SYM ? 1 : 0);
    }
    return true;
}
bool cs_sheet_edit(cs_sheet_t const *s)
{
    E = s;
    D = data(s);
    if(!D) { cs_err("Not enough memory", NULL); return false; }
    r0 = c0 = er = 0; ec = 0;
    undo_grid_drop();
    bool home = false;
    key_wait_release();
    if(s->kind != SK_ROWS && !D->nr && !ask_size()) return false;
    go(0, s->kind == SK_SYM && D->nc > 1 ? 1 : 0);
    while(1) {
        draw();
        dupdate();
        int k = key_wait(), mod = keypad_mod();
        if(k == K_HOME) { home = true; break; }
        if(k == K_BACK) break;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(mod == MOD_SHIFT || mod == MOD_ALPHA) keypad_mod_clear();
        if(k == K_TOOLS) { if(!tools()) break; continue; }
        if(k == K_UNDO || k == K_REDO) { if(!undo_grid(&s_undo, k)) go(er, ec); continue; }        /* (SHIFT let go of the letters' lock) */
        int n = rows_shown(), least = s->kind == SK_ROWS ? 0 : -1;
        if(k == K_UP) { if(er > least && !(er == 0 && ec < 0)) go(er - 1, ec); continue; }
        if(k == K_DOWN) { if(er + 1 < n) go(er + 1, ec); continue; }
        if(k == K_LEFT) { if(ec > least && !(ec == 0 && er < 0)) go(er, ec - 1); continue; }
        if(k == K_RIGHT) { if(ec + 1 < D->nc) go(er, ec + 1); continue; }
        char t = er < 0 || ec < 0 ? 'L' : type_of(s, ec);
        int size;
        char *v = lit_text(&size);
        if(t == 'S' && k == K_OK) { undo_grid_save(&s_undo); v[0] = v[0] == '2' ? '3' : v[0] == '3' ? '1' : '2'; v[1] = 0; changed(); continue; }
        if(k == K_EXE || k == K_OK) { if(!next()) break; continue; }
        if(fresh && (k == K_AC || k == K_DEL)) undo_grid_save(&s_undo);
        if(k == K_AC) { v[0] = 0; fresh = false; changed(); continue; }
        if(k == K_DEL) {
            if(fresh) v[0] = 0; else if(v[0]) v[strlen(v) - 1] = 0;
            fresh = false;
            changed();
            continue;
        }
        char c = cs_typed_char(k, mod, CF_WORD);
        /* CRITSUBJECTSFIX: a list of names (A,B): the comma key after a name is its comma, though letters are locked; where a name begins it is
           G, as its label says, and ALPHA G always is */
        if(t == 'W' && k == K_COMMA && mod == MOD_ALOCK && !fresh && v[0] && v[strlen(v) - 1] != ',') c = ',';
        if(t == 'S') { if(c >= '1' && c <= '3') { undo_grid_save(&s_undo); v[0] = c; v[1] = 0; changed(); } continue; }
        if(!c || c == ':' || c == ';' || (t == 'N' && !((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '/'))) continue;
        if(s->kind == SK_SYM && er == ec && s->id != SH_ADJ) continue;       /* (a place to itself) */
        int len = fresh ? 0 : (int)strlen(v);
        if(fresh) undo_grid_save(&s_undo);
        if(len < size - 1) { v[len++] = c; v[len] = 0; }
        fresh = false;
        changed();
    }
    cs_lock(false);
    undo_grid_drop();
    key_wait_release();
    return home;
}

//--- Numbers ------------------------------------------------------------------------------------------

bool rat_lost;
static long long gcd(long long a, long long b) { if(a < 0) a = -a; if(b < 0) b = -b; while(b) { long long t = a % b; a = b; b = t; } return a; }
rat_t rat(long long n, long long d)
{
    if(d < 0) { n = -n; d = -d; }
    long long g = gcd(n, d);
    if(g > 1) { n /= g; d /= g; }
    if(!d) { rat_lost = true; return (rat_t){ 0, 1 }; }
    return (rat_t){ n, d };
}
static long long mul(long long a, long long b) { long long r; if(__builtin_mul_overflow(a, b, &r)) { rat_lost = true; return 0; } return r; }
static long long add(long long a, long long b) { long long r; if(__builtin_add_overflow(a, b, &r)) { rat_lost = true; return 0; } return r; }
rat_t rat_add(rat_t a, rat_t b)
{
    long long g = gcd(a.d, b.d), q = b.d / g;
    return rat(add(mul(a.n, q), mul(b.n, a.d / g)), mul(a.d, q));
}
rat_t rat_sub(rat_t a, rat_t b) { b.n = -b.n; return rat_add(a, b); }
rat_t rat_mul(rat_t a, rat_t b)
{
    long long g = gcd(a.n, b.d), h = gcd(b.n, a.d);
    if(!g) g = 1;
    if(!h) h = 1;
    return rat(mul(a.n / g, b.n / h), mul(a.d / h, b.d / g));
}
rat_t rat_div(rat_t a, rat_t b) { return rat_mul(a, b.n < 0 ? (rat_t){ -b.d, -b.n } : (rat_t){ b.d, b.n }); }
int rat_cmp(rat_t a, rat_t b) { rat_t c = rat_sub(a, b); return rat_sign(c); }
static bool whole(char const **s, long long *v, long long *ten)         /* digits, perhaps with a point */
{
    int n = 0;
    *v = 0; *ten = 1;
    bool dot = false;
    for(; (**s >= '0' && **s <= '9') || (**s == '.' && !dot); (*s)++) {
        if(**s == '.') { dot = true; continue; }
        if(++n > 11) return false;
        *v = *v * 10 + (**s - '0');
        if(dot) *ten *= 10;
    }
    return n > 0;
}
bool rat_read(char const *s, rat_t *v)
{
    while(*s == ' ') s++;
    *v = (rat_t){ 0, 1 };
    if(!*s) return true;
    bool neg = *s == '-';
    if(*s == '-' || *s == '+') s++;
    long long n, t, m = 1, u = 1;
    if(!whole(&s, &n, &t)) return false;
    if(*s == '/') { s++; if(!whole(&s, &m, &u) || !m) return false; }
    while(*s == ' ') s++;
    if(*s) return false;
    *v = rat_div(rat(neg ? -n : n, t), rat(m, u));
    return true;
}
char *rat_str(rat_t v)
{
    static char t[16][44];
    static int k;
    char *o = t[k++ & 15];
    if(v.d == 1) snprintf(o, 44, "%lld", v.n); else snprintf(o, 44, "%lld/%lld", v.n, v.d);
    return o;
}
bool dm_num(char const *s, num_t *v)
{
    rat_t r;
    if(!s[0] || !rat_read(s, &r)) return false;
    long long n = r.n * 1000;
    if(r.n > 1000000000LL || r.n < -1000000000LL) return false;
    *v = r.d == 1 ? n : (n * 2 / r.d + (n >= 0 ? 1 : -1)) / 2;
    return true;
}
char *dm_str(num_t v)
{
    static char t[8][28];
    static int k;
    char *o = t[k++ & 7];
    num_t a = v < 0 ? -v : v;
    int n = snprintf(o, 28, "%s%lld", v < 0 ? "-" : "", a / 1000), f = (int)(a % 1000);
    if(f) {
        snprintf(o + n, 28 - n, ".%03d", f);
        n = (int)strlen(o);
        while(o[n - 1] == '0') o[--n] = 0;
    }
    return o;
}
