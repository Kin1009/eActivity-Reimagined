/* V210DOC: the page of a live document (doc.h; docs/documents.md): My files' notes, with lines that are worked out.

   One line is the current one (a bar at its left). UP and DOWN go from line to line, a long one a bit at a time; LEFT and RIGHT
   move a slider, elsewhere they and PGUP, PGDOWN go a page. EXE changes the line: maths in its place, words in the text editor
   (textedit.c). A key that types starts a new line of maths under it. OK does the same, but opens a graph and follows a link.
   Every change is replace(): so there is one Undo, and only what depends on the change is worked out again.
   The file is written on a pause in the keys, when the page is left and at power-off, by fx_save: the old one is there until the
   new one is whole. What is being typed is in it too. */
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "catalog.h"
#include "theme.h"
#include "vars.h"
#include "gt.h"
#include "lines.h"
#include "cudb.h"
#include "explorer.h"
#include "doc.h"
#include "doc_cas.h"
#include "casapp.h"
#include "cas.h"
#include "parts.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void db_status(char const *text);           /* database.c */
bool eq_types_something(int k);             /* equation.c */

#define BLUE    0x001f
#define GREY    0x8410
#define LIGHT   0xce79
#define RED     0xf800
#define TOP     23
static int hint_h;                          /* V210CAS: the help under a command that is typed (cw_menu.c) */
#define VIEW_H  (FR_H - TOP - hint_h)
#define X0      10                          /* where a line starts */
#define X1      (FR_W - 9)                  /* and the last column it may use */
#define PLOT_W  (3 * (DOC_PTS - 1) + 1)
#define PLOT_H  112
#define PIC_H   120
#define ROW     18                          /* a table's */
#define FOLDER  "My files"

void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */
static doc_t D;
static int32_t *ys;                         /* where each line begins; ys[D.n]: the end */
static int cur, scroll;
static char path[FX_PATH + 1], title[2 * FILE_NAME_MAX + 2];
static bool crlf, bom, dirty, not_saved, home;
static char word[24];

static expr_t *ed;                          /* the current line's formula while it is typed */
static cursor_t ec;
static bool ed_new;                         /* ... and the line is a new one */

static void draw(void);
static bool layout(void);

//--- text -------------------------------------------------------------------------------------

static int casio(char const *s, int n, char *out, int size) { return cudb_text(s, n, out, size); }
static int px(int x) { return FR_X + x; }
static int py(int y) { return FR_Y + y; }
static void fill(int x0, int y0, int x1, int y1, uint16_t c)
{
    if(y0 < TOP) y0 = TOP;
    if(y1 > FR_H - 1) y1 = FR_H - 1;
    if(x0 <= x1 && y0 <= y1) drect(px(x0), py(y0), px(x1), py(y1), c);
}
static int menu_w(char const *s) { return os_text_raw_width(OSF_MENU, s); }

/* [words](target) at s: its length, or 0 */
static int link_at(char const *s, int n, int *words, int *target, int *tlen)
{
    if(n < 5 || s[0] != '[') return 0;
    int i = 1;
    while(i < n && s[i] != ']' && s[i] != '[') i++;
    if(i + 2 >= n || i == 1 || s[i] != ']' || s[i + 1] != '(') return 0;
    int t = i + 2, e = t;
    while(e < n && s[e] != ')') e++;
    if(e >= n || e == t) return 0;
    *words = i - 1; *target = t; *tlen = e - t;
    return e + 1;
}
/* ![title](Photo.png), alone in its line: where the name is */
static bool picture_of(char const *s, char *name, int size)
{
    int w, t, n = (int)strlen(s), l;
    if(s[0] != '!') return false;
    int k = link_at(s + 1, n - 1, &w, &t, &l);
    if(!k) { if(!strncmp(s, "![](", 4) && s[n - 1] == ')') { t = 3; l = n - 5; k = n - 1; } else return false; }
    if(k != n - 1 || l >= size) return false;
    memcpy(name, s + 1 + t, l);
    name[l] = 0;
    return true;
}

/* n bytes of text in rows between x0 and the page's edge, from (x, y) on; draw: drawn too, else only measured. The height */
typedef struct { int x, y, x0, h, up; bool draw; uint16_t col; } flow_t;
enum { FL_BOLD = 1, FL_LINK = 2 };
static void flow_piece(flow_t *f, char const *s, int n, int how)
{
    while(n > 0) {
        int k = 0;
        while(k < n && s[k] != ' ' && k < 60) k++;
        while(k < 60 && k < n && ((uint8_t)s[k] & 0xc0) == 0x80) k++;       /* (not in the middle of a letter) */
        while(k < n && s[k] == ' ' && k < 78) k++;
        char t[160];
        casio(s, k, t, sizeof t);
        int w = menu_w(t) + (how & FL_BOLD), ink = w;
        for(int i = k; i > 0 && s[i - 1] == ' '; i--) ink -= 5;
        if(f->x + ink > X1 && f->x > f->x0) { f->x = f->x0; f->y += f->h; f->h = 20; f->up = 0; }
        if(f->draw) {
            uint16_t c = how & FL_LINK ? BLUE : f->col;
            int y = f->y + 1 + f->up;
            os_text_raw(px(f->x), py(y), OSF_MENU, c, t);
            if(how & FL_BOLD) os_text_raw(px(f->x + 1), py(y), OSF_MENU, c, t);
            if(how & FL_LINK) fill(f->x, y + 16, f->x + w - 1, y + 16, BLUE);
        }
        f->x += w;
        s += k;
        n -= k;
    }
}
static int up_of_maths(char const *s, cudb_run_t const *r, int nr)
{
    int m = 0;
    for(int i = 0; i < nr; i++) if(r[i].kind == RUN_MATH) {
        expr_t *e = r[i].len <= CUDB_MATH_MAX ? cudb_math(s + r[i].at, r[i].len) : NULL;
        if(!e) continue;
        int w, u, d;
        m2_measure(e, &w, &u, &d);
        if(u > m) m = u;
        m2_free(e);
    }
    return m;
}
static int text_line(char const *s, int y, bool drawn)
{
    int n = (int)strlen(s), body, kind;
    if(n && s[n - 1] == '\r') n--;
    kind = cudb_md_kind(s, n, true, &body);
    if(kind == ML_GAP) return 10;
    if(kind == ML_RULE) { if(drawn) fill(X0, y + 5, X1, y + 5, GREY); return 10; }
    if(kind == ML_MATH) { body = 0; kind = ML_TEXT; }
    bool head = kind == ML_H1 || kind == ML_H2;
    int const in = kind == ML_BULLET ? 16 : kind == ML_QUOTE ? 10 : 0, first = kind == ML_H1 ? 24 : kind == ML_H2 ? 22 : 20;
    flow_t f = { X0 + in, y, X0 + in, first, 0, drawn, kind == ML_H1 ? BLUE : OS_BLACK };
    if(kind == ML_BULLET && drawn) fill(X0 + 4, y + 8, X0 + 7, y + 11, OS_BLACK);
    s += body;
    n -= body;
    cudb_run_t *runs = malloc(64 * sizeof *runs);
    if(!runs) return first;
    int nr = cudb_runs(s, n, true, runs, 64);
    f.up = up_of_maths(s, runs, nr);
    if(f.up) f.up += 3;
    if(f.up + 20 > f.h) f.h = f.up + 20;
    for(int r = 0; r < nr; r++) {
        char const *p = s + runs[r].at;
        int l = runs[r].len;
        if(runs[r].kind == RUN_MATH) {
            expr_t *e = l <= CUDB_MATH_MAX ? cudb_math(p, l) : NULL;
            if(e) {
                int w, u, d;
                m2_measure(e, &w, &u, &d);
                if(f.x + w + 4 > X1 && f.x > f.x0) { f.x = f.x0; f.y += f.h; f.h = 20; f.up = u + 3; }
                if(f.up + d + 2 > f.h) f.h = f.up + d + 2;
                if(drawn) m2_draw(e, f.x + 2, f.y + f.up - 2, NULL);
                f.x += w + 4;
                m2_free(e);
                continue;
            }
            p--, l += 2;
        }
        int how = runs[r].kind == RUN_BOLD || head ? FL_BOLD : 0;
        for(int i = 0, from = 0; i <= l; ) {
            int w = 0, t, tl, k = i < l ? link_at(p + i, l - i, &w, &t, &tl) : 0;
            if(!k && i < l) { i++; continue; }
            if(i > from) flow_piece(&f, p + from, i - from, how);
            if(!k) break;
            flow_piece(&f, p + i + 1, w, how | FL_LINK);
            from = i += k;
        }
    }
    free(runs);
    if(kind == ML_QUOTE && drawn) fill(X0, y, X0 + 1, f.y + f.h - 1, LIGHT);
    return f.y + f.h - y;
}

//--- pictures ------------------------------------------------------------------------------------

static struct { char name[FILE_NAME_MAX + 1]; cimg_t img; char why[48]; unsigned used; } pics[4];
static unsigned pic_turn;
static void pics_free(void)
{
    for(int i = 0; i < 4; i++) free(pics[i].img.px);
    memset(pics, 0, sizeof pics);
}
static int pic_find(char const *name)
{
    for(int i = 0; i < 4; i++) if(pics[i].name[0] && !strcmp(pics[i].name, name)) return i;
    return -1;
}
static bool beside(char const *name, char *out)
{
    char const *b = strrchr(path, '\\');
    int n = b ? (int)(b - path) + 1 : 0;
    if(!name[0] || strchr(name, '\\') || strchr(name, '/') || strchr(name, ':') || n + strlen(name) > FX_PATH) return false;
    memcpy(out, path, n);
    int k = n;
    for(; *name; name++) {
        if(!strncmp(name, "%20", 3)) { out[k++] = ' '; name += 2; }
        else out[k++] = *name;
    }
    out[k] = 0;
    return true;
}
static void pic_load(char const *name)
{
    int k = 0;
    for(int i = 1; i < 4; i++) if(pics[i].used < pics[k].used) k = i;
    free(pics[k].img.px);
    memset(&pics[k], 0, sizeof pics[k]);
    snprintf(pics[k].name, sizeof pics[k].name, "%s", name);
    pics[k].used = ++pic_turn;
    char p[FX_PATH + 1];
    int rc = beside(name, p) ? df_picture(p, X1 - X0, PIC_H, &pics[k].img) : -1;
    if(rc != CI_OK) {
        pics[k].img.px = NULL;
        strcpy(pics[k].why, rc < 0 ? "No such picture in My files" : rc == CI_MEMORY ? "Not enough memory" : rc == CI_STOPPED ? "Stopped" : rc == CI_DAMAGED ? "This picture is damaged" : "Can't open this picture");
    }
}
/* the pictures on the page, read before it is drawn: a file call gives the OS the screen */
static void pics_ready(void)
{
    char name[FILE_NAME_MAX + 1];
    for(int i = 0; i < D.n; i++) {
        if(ys[i + 1] <= scroll || ys[i] >= scroll + VIEW_H || D.ln[i].l || !picture_of(D.ln[i].s, name, sizeof name)) continue;
        int k = pic_find(name);
        if(k >= 0) pics[k].used = ++pic_turn;
        else pic_load(name);
    }
}

//--- live lines ----------------------------------------------------------------------------------

static bool plain_number(expr_t const *e, int from)
{
    int n = 0;
    for(int i = from; i < e->n; i++) {
        int c = e->it[i].code;
        if(e->it[i].kind != IT_CHAR || !((c >= '0' && c <= '9') || c == '.' || ((c == 0x87 || c == '-') && i == from))) return false;
        if(c >= '0' && c <= '9') n++;
    }
    return n > 0;
}
static int keyword(int x, int y, bool drawn, char const *t)
{
    if(drawn) os_text(px(x), py(y), OSF_MENU, GREY, t);
    return x + os_text_width(OSF_MENU, t) + 8;
}
static void cell(double v, char *out, int size) { if(isnan(v)) snprintf(out, size, "ERROR"); else gt_cell_text(v, out, size); }
static uint16_t colour(int k) { return popup_colours[(uint8_t)GT_CYCLE[k]]; }

static void draw_plot(live_t const *l, int y)
{
    int const x0 = X0 + 2, y1 = y + PLOT_H - 1, x1 = x0 + PLOT_W - 1;
    double sy = (PLOT_H - 3) / (l->y1 - l->y0), sx = (PLOT_W - 1) / (l->hi - l->lo);
    fill(x0 - 1, y, x1 + 1, y, LIGHT); fill(x0 - 1, y1, x1 + 1, y1, LIGHT);
    fill(x0 - 1, y, x0 - 1, y1, LIGHT); fill(x1 + 1, y, x1 + 1, y1, LIGHT);
    int ax = l->lo <= 0 && l->hi >= 0 ? x0 + (int)lround(-l->lo * sx) : -1, ay = l->y0 <= 0 && l->y1 >= 0 ? y1 - 1 - (int)lround(-l->y0 * sy) : -1;
    if(ax >= 0) fill(ax, y + 1, ax, y1 - 1, GREY);
    if(ay >= 0) fill(x0, ay, x1, ay, GREY);
    int const box[4] = { x0, y + 1 < TOP ? TOP : y + 1, x1, y1 - 1 > FR_H - 1 ? FR_H - 1 : y1 - 1 };
    for(int k = 0; k < l->nfn; k++) {
        double const *t = l->tab + k * DOC_PTS;
        bool smooth = ln_begin(box[0], box[1], box[2], box[3], colour(k), GT_NORMAL), on = false;
        for(int p = 0; p < DOC_PTS; p++) {
            double v = y1 - 1 - (t[p] - l->y0) * sy, w = p ? y1 - 1 - (t[p - 1] - l->y0) * sy : v;
            /* no line where there is no value, nor over a jump past both edges (1/x) */
            bool gap = isnan(t[p]) || (p && !isnan(t[p - 1]) && ((v < y && w > y1) || (w < y && v > y1)));
            if(v < y - 2000) v = y - 2000;
            if(v > y1 + 2000) v = y1 + 2000;
            if(w < y - 2000) w = y - 2000;
            if(w > y1 + 2000) w = y1 + 2000;
            if(smooth) {
                if(gap) { ln_lift(); on = false; }
                if(isnan(t[p])) continue;
                if(on) ln_to(x0 + 3 * p, v); else ln_move(x0 + 3 * p, v);
                on = true;
            }
            else if(!gap && p && !isnan(t[p - 1])) for(int c = 0; c < 3; c++) {
                int a = (int)lround(w + (v - w) * c / 3), b = (int)lround(w + (v - w) * (c + 1) / 3), x = x0 + 3 * p - 3 + c;
                if(a > b) { int q = a; a = b; b = q; }
                if(a <= y1 - 1 && b >= y + 1) fill(x, a < y + 1 ? y + 1 : a, x, b > y1 - 1 ? y1 - 1 : b, colour(k));
            }
        }
        if(smooth) ln_end();
    }
    /* the numbers at its four ends */
    char s[24];
    int ty = ay > 0 && ay + 12 < y1 ? ay + 2 : y1 - 12;
    cell(l->lo, s, sizeof s);
    os_text_raw(px(x0 + 2), py(ty), OSF_SMALL, GREY, s);
    cell(l->hi, s, sizeof s);
    os_text_raw(px(x1 - 1 - os_text_raw_width(OSF_SMALL, s)), py(ty), OSF_SMALL, GREY, s);
    int tx = ax > 0 && ax < x1 - 50 ? ax + 3 : x0 + 2;
    cell(l->y1, s, sizeof s);
    os_text_raw(px(tx), py(y + 2), OSF_SMALL, GREY, s);
    cell(l->y0, s, sizeof s);
    if(ty != y1 - 12) os_text_raw(px(tx), py(y1 - 12), OSF_SMALL, GREY, s);
}

/* function k's text for a table's heading: as it is typed */
static void heading(live_t const *l, int k, char *out, int size)
{
    int d = 0, a = 0, b = l->e->n;
    for(int i = 0; i < l->e->n; i++) {
        int c = l->e->it[i].kind == IT_CHAR ? l->e->it[i].code : 0;
        if(m2_opens(c)) d++;
        else if(c == ')' && d) d--;
        else if(c == ',' && !d) { if(k-- == 0) { b = i; break; } a = i + 1; }
    }
    expr_t *e = m2_copy_range(l->e, a, b);
    out[0] = 0;
    if(e) { m2_to_shown(e, out, size); m2_free(e); }
}
static void draw_table(live_t const *l, int y)
{
    int const cols = l->nfn + 1, w = (X1 - X0) / cols > 110 ? 110 : (X1 - X0) / cols, x1 = X0 + w * cols;
    for(int r = -1; r < l->rows; r++) {
        int ry = y + ROW * (r + 1);
        if(ry + ROW < TOP || ry >= FR_H) continue;
        if(r < 0) fill(X0, ry, x1, ry + ROW - 1, LIGHT);
        fill(X0, ry + ROW - 1, x1, ry + ROW - 1, r < 0 ? GREY : LIGHT);
        for(int c = 0; c < cols; c++) {
            char s[80];
            if(r >= 0) cell(l->tab[r * cols + c], s, sizeof s);
            else if(c) heading(l, c - 1, s, sizeof s);
            else dc_name_text(l->param < 0 ? 26 * 1002 : l->param, s);
            for(int n = (int)strlen(s); n > 1 && os_text_raw_width(OSF_MENU, s) > w - 6; n--) s[n - 1] = 0;
            os_text_raw(px(X0 + w * (c + 1) - 4 - os_text_raw_width(OSF_MENU, s)), py(ry), OSF_MENU, r < 0 ? BLUE : OS_BLACK, s);
        }
    }
    for(int c = 0; c <= cols; c++) fill(X0 + w * c, y, X0 + w * c, y + ROW * (l->rows + 1) - 1, LIGHT);
}

/* an answer (and what stands before it: "x="), its rows above and below */
static void answer_size(live_t const *l, int k, int *w, int *up, int *down)
{
    m2_measure(l->res[k], w, up, down);
    if(l->kind == DL_SOLVE) { char t[10]; dc_name_text(l->name, t); *w += os_text_raw_width(OSF_MATH, t) + 18; }
}
static void answer_draw(live_t const *l, int k, int x, int L)
{
    if(l->kind == DL_SOLVE) {
        char t[10];
        dc_name_text(l->name, t);
        strcat(t, "=");
        os_text_raw(px(x), py(L), OSF_MATH, OS_BLACK, t);
        x += os_text_raw_width(OSF_MATH, t);
    }
    m2_draw(l->res[k], x, L, NULL);
}

/* ... and what stands under a line's answers */
static int live_body(int i, int y, bool drawn);
static int live_line(int i, int y, bool drawn)
{
    live_t const *l = D.ln[i].l;
    int h = live_body(i, y, drawn);
    if((ed && i == cur) || (!l->note[0] && !l->more) || !l->nres) return h;
    char t[120];
    snprintf(t, sizeof t, "%s%s%s", l->note, l->note[0] && l->more ? ", " : "", l->more ? "and more" : "");
    int w = os_text_width(OSF_MENU, t);
    if(w > X1 - X0) return h + text_line(t, y + h, drawn);
    if(drawn) os_text(px(X1 - w), py(y + h), OSF_MENU, GREY, t);
    return h + 20;
}
static int live_body(int i, int y, bool drawn)
{
    live_t const *l = D.ln[i].l;
    bool typing = ed && i == cur;
    if(l->kind == DL_ANGLE) { if(drawn) os_text(px(X0), py(y + 2), OSF_MENU, GREY, l->yes ? "Angles in radians" : "Angles in degrees"); return 22; }
    if(l->kind == DL_CAS) {
        if(drawn) os_text(px(X0), py(y + 2), OSF_MENU, GREY, "Letters stay letters");
        return 22;
    }
    if(l->kind == DL_BAD && !typing) {
        int h = text_line(D.ln[i].s + 2, y, drawn);
        if(h < 20) h = 20;
        if(drawn) os_text(px(X0), py(y + h), OSF_MENU, RED, l->why);
        return h + 20;
    }
    expr_t const *e = typing ? ed : l->e;
    int w, up, down, x = X0;
    m2_measure(e, &w, &up, &down);
    char const *kw = l->kind == DL_SOLVE ? "Solve" : l->kind == DL_GRAPH ? "Graph" : l->kind == DL_TABLE ? "Table" : l->kind == DL_IF ? "If" : l->kind == DL_ASSUME ? "Assume" : NULL;
    int rw = 0, ru = 0, rd = 0;
    char tag[16] = "";
    bool answers = !typing && l->nres && !(l->kind == DL_DEF && l->as == AS_AUTO && plain_number(l->e, l->rhs)) && l->kind != DL_IF && !l->relation;
    if(answers) for(int k = 0; k < l->nres; k++) {
        int aw, au, ad;
        answer_size(l, k, &aw, &au, &ad);
        rw += aw + (k ? 24 : 0);
        if(au > ru) ru = au;
        if(ad > rd) rd = ad;
    }
    if(answers && (l->as == AS_SF || l->as == AS_DP)) {
        snprintf(tag, sizeof tag, "(%d %s)", l->asn, l->as == AS_SF ? "sf" : "dp");
        rw += os_text_raw_width(OSF_SMALL, tag) + 4;
    }
    int kx = kw ? keyword(X0, 0, false, kw) : X0;
    bool beside_ = answers && kx + w + 18 + rw <= X1;
    if(beside_) { if(ru > up) up = ru; if(rd > down) down = rd; }
    int L = y + 2 + up, h = up + down + 5;
    if(kw) x = keyword(X0, L + 4, drawn, kw);
    if(drawn) {
        if(typing) field_line(e, &ec, x, X1, L, TOP, FR_H - 1);
        else if(x + w > X1) { cursor_t c = { (expr_t *)e, 0 }; bool off = m2_cursor_off; m2_cursor_off = true; field_line(e, &c, x, X1, L, TOP, FR_H - 1); m2_cursor_off = off; }
        else m2_draw(e, x, L, NULL);
    }
    if(typing) return h;
    if(!l->ok && l->why[0]) { if(drawn) os_text(px(X0), py(y + h), OSF_MENU, RED, l->why); return h + 20; }
    if(l->relation && l->ok && l->kind != DL_IF) {
        char const *t = l->yes ? "True" : "False";
        int tw = os_text_width(OSF_MENU, t);
        bool fits = x + w + 10 + tw <= X1;
        if(drawn) os_text(px(X1 - tw), py(fits ? L + 4 : y + h), OSF_MENU, BLUE, t);
        return fits ? h : h + 20;
    }
    /* a slider: its track at the right, the place it is at */
    if(l->kind == DL_DEF && l->r[0] && l->ok && X1 - 122 > x + w + 8) {
        int const a = X1 - 116, b = X1 - 8, p = a + (int)lround((l->v.d - l->lo) / (l->hi - l->lo) * (b - a)), k = p < a ? a : p > b ? b : p;
        if(drawn) {
            fill(a, L + 11, b, L + 12, GREY);
            fill(k - 4, L + 5, k + 4, L + 18, i == cur ? BLUE : OS_BLACK);
        }
        return h;
    }
    if(answers && l->kind == DL_SOLVE && !beside_) {        /* as many in a row as go */
        int ax = X0 + 20;
        for(int k = 0; k < l->nres; ) {
            int n = 0, wide = 0, u = 0, dn = 0;
            for(int q = k; q < l->nres; q++, n++) {
                int aw, au, ad;
                answer_size(l, q, &aw, &au, &ad);
                if(n && wide + 24 + aw > X1 - ax) break;
                wide += aw + (n ? 24 : 0);
                if(au > u) u = au;
                if(ad > dn) dn = ad;
            }
            for(int q = 0, rx = X1 - wide < X0 ? X0 : X1 - wide; q < n; q++) {
                int aw, au, ad;
                answer_size(l, k + q, &aw, &au, &ad);
                if(drawn) answer_draw(l, k + q, rx, y + h + u);
                rx += aw + 24;
            }
            h += u + dn + 3;
            k += n;
        }
        return h;
    }
    if(answers) {
        int AL = L, rx = X1 - rw;
        if(!beside_) { AL = y + h + ru; h += ru + rd + 3; }
        if(rx < X0) rx = X0;
        if(drawn) {
            for(int k = 0; k < l->nres; k++) {
                int aw, au, ad;
                answer_size(l, k, &aw, &au, &ad);
                answer_draw(l, k, rx, AL);
                rx += aw + 24;
            }
            if(tag[0]) os_text_raw(px(X1 - os_text_raw_width(OSF_SMALL, tag)), py(AL + 10), OSF_SMALL, GREY, tag);
        }
    }
    if(l->kind == DL_GRAPH && l->ok) { if(drawn) draw_plot(l, y + h); return h + PLOT_H + 4; }
    if(l->kind == DL_TABLE && l->ok) { if(drawn) draw_table(l, y + h); return h + ROW * (l->rows + 1) + 4; }
    if(l->kind == DL_IF && l->ok) {
        char const *t = l->yes ? "True" : "False";
        int tw = os_text_width(OSF_MENU, t);
        if(drawn && x + w + 10 + tw <= X1) os_text(px(X1 - tw), py(L + 4), OSF_MENU, BLUE, t);
        char const *say = l->t[l->yes ? 0 : 1];
        if(say && say[0]) h += text_line(say, y + h, drawn);
    }
    return h;
}
static int line(int i, int y, bool drawn)
{
    char name[FILE_NAME_MAX + 1];
    if(D.ln[i].l) return live_line(i, y, drawn);
    if(!picture_of(D.ln[i].s, name, sizeof name)) return text_line(D.ln[i].s, y, drawn);
    int k = drawn ? pic_find(name) : -1;
    if(drawn && k >= 0 && pics[k].img.px) {
        cimg_t const *g = &pics[k].img;
        int x = px((FR_W - g->w) / 2), y0 = py(y + 2 + (PIC_H - g->h) / 2);
        for(int r = 0; r < g->h; r++) if(y0 + r >= py(TOP) && y0 + r < py(FR_H)) memcpy(gint_vram + DWIDTH * (y0 + r) + x, g->px + r * g->w, 2 * g->w);
        theme_raw_rect(x, y0 < py(TOP) ? py(TOP) : y0, x + g->w - 1, y0 + g->h > py(FR_H) ? py(FR_H) - 1 : y0 + g->h - 1);
    }
    else if(drawn) {
        char t[2 * FILE_NAME_MAX + 2];
        fx_shown(name, t, sizeof t);
        os_text_raw(px(X0), py(y + 40), OSF_MENU, OS_BLACK, t);
        if(k >= 0) os_text(px(X0), py(y + 60), OSF_MENU, RED, pics[k].why);
    }
    return PIC_H + 4;
}

//--- the page -----------------------------------------------------------------------------------

static bool layout(void)
{
    int32_t *p = realloc(ys, (D.n + 2) * sizeof *ys);
    if(!p) return false;
    ys = p;
    ys[0] = 0;
    for(int i = 0; i < D.n; i++) {
        if(!D.ln[i].h || (ed && i == cur)) D.ln[i].h = line(i, 0, false);
        ys[i + 1] = ys[i] + D.ln[i].h;
    }
    return true;
}
static int last_scroll(void) { return ys[D.n] > VIEW_H ? ys[D.n] - VIEW_H : 0; }
/* the current line on the page: all of it, or as much as goes, from its top */
static void show_cur(void)
{
    if(cur >= D.n) cur = D.n ? D.n - 1 : 0;
    if(!D.n) { scroll = 0; return; }
    if(ys[cur + 1] > scroll + VIEW_H) scroll = ys[cur + 1] - VIEW_H;
    if(ys[cur] < scroll) scroll = ys[cur];
    if(scroll > last_scroll()) scroll = last_scroll();
}
static int line_at(int y)
{
    int a = 0, b = D.n - 1;
    while(a < b) { int m = (a + b + 1) / 2; if(ys[m] <= y) a = m; else b = m - 1; }
    return a;
}
static void draw(void)
{
    char t[sizeof title + 40];
    os_clear();
    snprintf(t, sizeof t, "%s%s%s%s", lang_cur ? LANG_RAW("") : "", title, D.rad ? "  Rad" : "", not_saved ? "  Not saved" : "");
    db_status(t);
    if(ed) keypad_mod_icon(FR_X + 16, FR_Y);
    if(!D.n) { os_text(px(X0), py(TOP + 4), OSF_MENU, GREY, "Empty. Type a sum, or press TOOLS"); return; }
    m2_clip(py(TOP), py(FR_H - 1));
    for(int i = line_at(scroll); i < D.n && ys[i] < scroll + VIEW_H; i++, page_row_end()) {
        int y = TOP + ys[i] - scroll;
        if(!page_row(y, D.ln[i].h, TOP, TO_PAGE)) continue;
        if(i == cur) fill(1, y + 1, 3, y + D.ln[i].h - 2, BLUE);
        line(i, y, true);
    }
    m2_clip(0, DHEIGHT - 1);
    int total = ys[D.n];
    if(total > VIEW_H) {
        int h = VIEW_H - 4, a = TOP + 2 + (int)((long)h * scroll / total), b = TOP + 2 + (int)((long)h * (scroll + VIEW_H) / total) - 1;
        if(b - a < 7) { a = TOP + 2 + (int)((long)(h - 8) * scroll / (total - VIEW_H)); b = a + 7; }
        fill(LIST_SB_X, a, LIST_SB_X, b, OS_BLACK);
        fill(LIST_SB_X - 1, a + 1, LIST_SB_X - 1, b - 1, OS_BLACK);
        fill(LIST_SB_X + 1, a + 1, LIST_SB_X + 1, b - 1, OS_BLACK);
    }
}

//--- a line as text -------------------------------------------------------------------------------

static bool add(char *b, int *n, char const *s)
{
    int k = (int)strlen(s);
    if(*n + k >= DOC_LINE) return false;
    memcpy(b + *n, s, k + 1);
    *n += k;
    return true;
}
static bool add_expr(char *b, int *n, expr_t const *e)
{
    int k = dt_text(e, b + *n, DOC_LINE - *n);
    if(k < 0) return false;
    *n += k;
    return true;
}
/* live line l with formula e, malloc'd; NULL: too long */
static char *compose(live_t const *l, expr_t const *e)
{
    char *b = malloc(DOC_LINE + 1);
    int n = 0;
    if(!b) return NULL;
    bool ok = add(b, &n, "= ") && (l->kind != DL_SOLVE || add(b, &n, "solve ")) && (l->kind != DL_ASSUME || add(b, &n, "assume ")) && (l->kind != DL_GRAPH || add(b, &n, "graph "))
        && (l->kind != DL_TABLE || add(b, &n, "table ")) && (l->kind != DL_IF || add(b, &n, "if ")) && add_expr(b, &n, e);
    if(ok && l->want >= 0) {
        expr_t *w = m2_new(NULL, 0, false);
        char t[8];
        dc_name_text(l->want, t);
        cursor_t c = { w, 0 };
        if(w) { m2_insert_string(&c, t); if(w->n && w->it[0].code == 'x') w->it[0].code = 0x90; }
        ok = w && add(b, &n, " for ") && add_expr(b, &n, w);
        if(w) m2_free(w);
    }
    if(ok && l->r[0]) ok = add(b, &n, " from ") && add_expr(b, &n, l->r[0]) && add(b, &n, " to ") && add_expr(b, &n, l->r[1]);
    if(ok && l->r[2]) ok = add(b, &n, " step ") && add_expr(b, &n, l->r[2]);
    if(ok && l->kind == DL_IF) {
        ok = add(b, &n, ": ") && add(b, &n, l->t[0] ? l->t[0] : "");
        if(ok && l->t[1] && l->t[1][0]) ok = add(b, &n, " | ") && add(b, &n, l->t[1]);
    }
    char t[20] = "";
    if(l->as == AS_DEC) strcpy(t, " as decimal");
    if(l->as == AS_SF || l->as == AS_DP) snprintf(t, sizeof t, " to %d %s", l->asn, l->as == AS_SF ? "sf" : "dp");
    if(ok) ok = add(b, &n, t);
    if(!ok) { free(b); return NULL; }
    return b;
}

//--- the file ----------------------------------------------------------------------------------------

/* the whole document; from, to, part: those lines have this text now (it is in the text editor) */
static char *assemble(int *len, int from, int to, char const *part, int pn)
{
    char *now = ed && !m2_empty(ed) ? compose(D.ln[cur].l, ed) : NULL;
    int size = 4, eol = crlf ? 2 : 1;
    for(int i = 0; i < D.n; i++) size += (int)strlen(ed && i == cur && now ? now : D.ln[i].s) + 2;
    char *b = malloc(size + 2 * pn + 4);
    int n = 0;
    bool first = true;
    if(b && bom) { memcpy(b, "\xef\xbb\xbf", 3); n = 3; }
    for(int i = 0; b && i <= D.n; i++) {
        if(part && i == from) {
            if(!first) { if(crlf) b[n++] = '\r'; b[n++] = '\n'; }
            for(int k = 0; k < pn; k++) { if(crlf && part[k] == '\n') b[n++] = '\r'; b[n++] = part[k]; }
            first = false;
        }
        if(i == D.n) break;
        if(part && i >= from && i < to) continue;
        if(ed && i == cur && ed_new && !now) continue;
        char const *s = ed && i == cur && now ? now : D.ln[i].s;
        if(!first) { if(eol == 2) b[n++] = '\r'; b[n++] = '\n'; }
        int k = (int)strlen(s);
        memcpy(b + n, s, k);
        n += k;
        first = false;
    }
    free(now);
    *len = n;
    return b;
}
static int part_a, part_b;
static bool save_as(char const *part, int pn)
{
    int n;
    char *b = assemble(&n, part_a, part_b, part, pn);
    not_saved = !b || df_save(path, b, n) < 0;
    free(b);
    if(!not_saved) dirty = false;
    return !not_saved;
}
static void keep(void) { if(dirty) save_as(NULL, 0); }                      /* (vars.c: a pause, power-off) */
static void keep_part(char const *b, int n) { save_as(b, n); }

static void doc_free(void)
{
    for(int i = 0; i < D.n; i++) dc_free_line(&D.ln[i]);
    free(D.ln);
    free(ys);
    memset(&D, 0, sizeof D);
    ys = NULL;
}

/* n lines of text in the place of del ones at a, nothing noted. False: no memory (nothing has changed) */
static bool splice(int a, int del, char const *text, int len, int n)
{
    dline_t *new_ = calloc(n + 1, sizeof *new_);
    bool ok = new_ != NULL;
    char const *p = text;
    for(int i = 0; i < n && ok; i++) {
        char const *e = i < n - 1 ? memchr(p, '\n', text + len - p) : text + len;
        char *s = malloc(e - p + 1);
        ok = s != NULL;
        if(ok) { memcpy(s, p, e - p); s[e - p] = 0; ok = dc_read(&new_[i], s); }
        p = e + 1;
    }
    if(ok && D.n + n - del > D.cap) {
        dline_t *q = realloc(D.ln, (D.n + n - del + 32) * sizeof *q);
        if(q) { D.ln = q; D.cap = D.n + n - del + 32; } else ok = false;
    }
    if(!ok) { for(int i = 0; new_ && i < n; i++) dc_free_line(&new_[i]); free(new_); return false; }
    for(int i = a; i < a + del; i++) dc_free_line(&D.ln[i]);
    memmove(D.ln + a + n, D.ln + a + del, (D.n - a - del) * sizeof *D.ln);
    memcpy(D.ln + a, new_, n * sizeof *new_);
    D.n += n - del;
    free(new_);
    return true;
}
static int count_lines(char const *b, int n) { int k = 1; for(int i = 0; i < n; i++) k += b[i] == '\n'; return k; }

static void say(char const *a, char const *b) { popup_message(a, b, draw); }

//--- changes, Undo and Redo ---------------------------------------------------------------------------

#define UNDOS 24
typedef struct { int at, nout, nin; char *out, *in; } change_t;
static change_t undos[UNDOS];
static int undo_n, undo_at;
static int slid = -1;                       /* the line a slider was moved in last: one change, however far */

static void undo_free(int from)
{
    for(int i = from; i < undo_n; i++) { free(undos[i].out); free(undos[i].in); }
    undo_n = from;
    if(undo_at > from) undo_at = from;
}
static char *joined(int a, int n)
{
    int size = 1;
    for(int i = a; i < a + n; i++) size += (int)strlen(D.ln[i].s) + 1;
    char *b = malloc(size);
    if(!b) return NULL;
    int k = 0;
    for(int i = a; i < a + n; i++) { if(i > a) b[k++] = '\n'; strcpy(b + k, D.ln[i].s); k += (int)strlen(b + k); }
    b[k] = 0;
    return b;
}
static void changed(void)
{
    dirty = true;
    dc_update(&D);
    layout();
    show_cur();
}
/* the one way anything changes: n lines (text, between them \n) in the place of del ones at a */
static bool replace(int a, int del, char const *text, int n)
{
    int total = (int)strlen(text);
    for(int i = 0; i < D.n; i++) if(i < a || i >= a + del) total += (int)strlen(D.ln[i].s) + 1 + crlf;
    if(total > DOC_MAX - 8) { say("The document is full", "(64 KB at most)."); return false; }
    char *out = joined(a, del), *in = malloc(strlen(text) + 1);
    if(in) strcpy(in, text);
    if(!out || !in || !splice(a, del, text, (int)strlen(text), n)) { free(out); free(in); say("Not enough memory", NULL); return false; }
    undo_free(undo_at);
    if(undo_n == UNDOS) {
        free(undos[0].out); free(undos[0].in);
        memmove(undos, undos + 1, (UNDOS - 1) * sizeof *undos);
        undo_n--;
    }
    undos[undo_n++] = (change_t){ a, del, n, out, in };
    undo_at = undo_n;
    slid = -1;
    changed();
    return true;
}
static void undo(bool redo)
{
    if(redo ? undo_at >= undo_n : undo_at <= 0) return;
    change_t *c = &undos[redo ? undo_at : undo_at - 1];
    char const *t = redo ? c->in : c->out;
    if(!splice(c->at, redo ? c->nout : c->nin, t, (int)strlen(t), redo ? c->nin : c->nout)) { say("Not enough memory", NULL); return; }
    undo_at += redo ? 1 : -1;
    cur = c->at;
    slid = -1;
    changed();
}

//--- reading a file -----------------------------------------------------------------------------------

static bool load(char const *p)
{
    int n = df_size(p);
    if(n < 0) { popup_message("File missing", NULL, NULL); return false; }
    if(n > DOC_MAX) { popup_message("Too long to edit", "(64 KB at most).", NULL); return false; }
    char *b = malloc(n + 1);
    if(!b || (n && df_read(p, b, n) != n) || !ted_is_text(b, n)) {
        popup_message(!b ? "Not enough memory" : "Can't read this file", NULL, NULL);
        free(b);
        return false;
    }
    char *s = b;
    bom = n >= 3 && !memcmp(b, "\xef\xbb\xbf", 3);
    if(bom) { s += 3; n -= 3; }
    int lf = 0, both = 0, k = 0;
    for(int i = 0; i < n; i++) if(s[i] == '\n') { lf++; both += i && s[i - 1] == '\r'; }
    crlf = lf && lf == both;
    if(crlf) { for(int i = 0; i < n; i++) if(!(s[i] == '\r' && i + 1 < n && s[i + 1] == '\n')) s[k++] = s[i]; n = k; }
    snprintf(path, sizeof path, "%s", p);
    char const *base = strrchr(p, '\\');
    fx_shown(base ? base + 1 : p, title, sizeof title);
    char *dot = strrchr(title, '.');
    if(dot && dot != title) *dot = 0;
    bool ok = !n || splice(0, 0, s, n, count_lines(s, n));
    free(b);
    if(!ok) { doc_free(); popup_message("Not enough memory", NULL, NULL); return false; }
    cur = scroll = 0;
    undo_free(0);
    slid = -1;
    dirty = not_saved = ed_new = false;
    dc_update(&D);
    layout();
    return true;
}

//--- typing a formula -----------------------------------------------------------------------------------

static void ed_end(void) { if(ed) m2_free(ed); ed = NULL; ed_new = false; keypad_mod_clear(); }

/* what is typed becomes the line; false: it can't (said), it goes on */
static bool commit(void)
{
    bool was_new = ed_new;
    if(m2_empty(ed)) {
        ed_end();
        if(was_new) { splice(cur, 1, "", 0, 0); if(cur) cur--; layout(); show_cur(); }
        else replace(cur, 1, "", 0);
        return true;
    }
    char *s = compose(D.ln[cur].l, ed);
    if(!s) { say("This line is too long", NULL); return false; }
    int const at = cur;
    ed_end();
    bool ok;
    if(was_new) { splice(at, 1, "", 0, 0); ok = replace(at, 0, s, 1); }
    else ok = !strcmp(s, D.ln[at].s) || replace(at, 1, s, 1);
    cur = at;
    D.ln[at].h = 0;
    layout();
    show_cur();
    free(s);
    return ok;
}
/* a new line of maths under the current one, being typed: how is what stands in it already ("= graph ") */
static bool new_line(char const *how)
{
    int at = D.n ? cur + 1 : 0;
    /* (in the place of an empty last line: a new document's) */
    if(!splice(at, 0, how, (int)strlen(how), 1)) { say("Not enough memory", NULL); return false; }
    cur = at;
    ed = m2_new(NULL, 0, false);
    if(!ed) { splice(at, 1, "", 0, 0); return false; }
    ec = (cursor_t){ ed, 0 };
    ed_new = true;
    return true;
}
/* V210CAS: CATALOG on a CAS page: the sums by task; SHIFT CATALOG: every command. false: not that key */
static bool cas_key(int k)
{
    if(k != K_CATALOG || !D.cas || !os_extras || !PART_THERE(casapp)) return false;
    int const m = keypad_mod();
    if(m == 2 || m == 3) return false;                                  /* (ALPHA) */
    bool const first = m2_empty(ed);
    keypad_mod_clear();
    cursor_t c = ec;
    int r = PART_READY(casapp, draw) ? cas_menu(&c, m != 0, draw) : CASM_NONE;
    if(r) { ec = c; dirty = true; }
    if(r == CASM_ASSUME && D.ln[cur].l) {
        if(first) D.ln[cur].l->kind = DL_ASSUME;
        else say("Assume needs a line of its own", NULL);
    }
    return true;
}
static void as_decimal(void);
static bool can_decimal(void) { return D.cas && D.n && D.ln[cur].l && D.ln[cur].l->nres; }
/* until EXE, BACK or HOME. more: EXE goes on with a new line under it */
static void type_line(int first, bool more)
{
    if(first >= 0) field_type(&ec, first, draw);
    key_wait_release();
    while(ed) {
        hint_h = D.cas && os_extras && PART_IS_OPEN(casapp) && cas_hint(&ec, -1) ? CAS_HINT_H : 0;
        layout();
        show_cur();
        draw();
        if(hint_h) cas_hint(&ec, FR_H - CAS_HINT_H);
        dupdate();
        int k = key_wait();
        hint_h = 0;
        if(k == K_HOME) { home = true; commit(); if(ed) ed_end(); return; }
        if(k == K_EXE || k == K_OK) {
            bool empty = m2_empty(ed);
            if(!commit()) { if(!ed) return; continue; }
            if(empty || !more || k == K_OK || !D.ln[cur].l || D.ln[cur].l->kind == DL_BAD) return;
            if(!new_line("= ")) return;
            continue;
        }
        if(k == K_BACK) { if(commit() || !ed) return; continue; }
        /* V210CAS: straight after an answer, as in Calculate: Up goes to it, FORMAT is about it */
        if(D.cas && m2_empty(ed) && ec.e == ed && (k == K_UP || k == K_FORMAT)) {
            if(commit() || !ed) { if(k == K_FORMAT && can_decimal()) as_decimal(); return; }
            continue;
        }
        if(cas_key(k)) continue;
        if(k == K_AC) { m2_clear(ed); ec = (cursor_t){ ed, 0 }; dirty = true; continue; }
        if(field_type(&ec, k, draw)) dirty = true;
    }
}
static void edit_formula(int first)
{
    live_t *l = D.ln[cur].l;
    ed = m2_copy(l->e, NULL, 0);
    if(!ed) { say("Not enough memory", NULL); return; }
    ec = (cursor_t){ ed, ed->n };
    if(first >= 0) { m2_delete_range(ed, l->rhs, ed->n); ec.pos = ed->n; }
    type_line(first, false);
}

//--- words ------------------------------------------------------------------------------------------------

/* lines a to b-1 in the text editor, the cursor at byte at of them */
static void edit_text(int a, int b, int at)
{
    char *t = b > a ? joined(a, b - a) : calloc(1, 1);
    if(!t) { say("Not enough memory", NULL); return; }
    char *was = strdup(t);
    int n = (int)strlen(t);
    part_a = a; part_b = b;
    home = ted_part(title, &t, &n, at, keep_part) || home;
    vars_app_hook(keep);
    if(!was || strcmp(was, t)) {
        dirty = true;
        if(!replace(a, b - a, t, n || b > a ? count_lines(t, n) : 0)) { /* (it is in the file already, or said) */ }
        else if(!n) replace(a, 1, "", 0);
    }
    free(was);
    free(t);
}
/* the words round the current line */
static void edit_words(void)
{
    int a = cur, b = cur + 1, at = 0;
    while(a > 0 && !D.ln[a - 1].l) a--;
    while(b < D.n && !D.ln[b].l) b++;
    for(int i = a; i < cur; i++) at += (int)strlen(D.ln[i].s) + 1;
    edit_text(a, b, at + (int)strlen(D.ln[cur].s));
}

//--- links, headings, finding ---------------------------------------------------------------------------------

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool same_words(char const *a, int na, char const *b, int nb)
{
    while(na && a[na - 1] == ' ') na--;
    if(na != nb) return false;
    for(int i = 0; i < na; i++) if(low((uint8_t)a[i]) != low((uint8_t)b[i]) && !(b[i] == '-' && a[i] == ' ')) return false;
    return true;
}
static int heading_of(int i, int *body)
{
    if(D.ln[i].l) return 0;
    int k = cudb_md_kind(D.ln[i].s, (int)strlen(D.ln[i].s), true, body);
    return k == ML_H1 ? 1 : k == ML_H2 ? 2 : 0;
}
static void go_to(int i)
{
    cur = i;
    scroll = ys[i];
    if(scroll > last_scroll()) scroll = last_scroll();
}
static void headings(void)
{
    enum { MAX = 100 };
    char (*t)[52] = malloc(MAX * sizeof *t);
    popitem_t *it = calloc(MAX, sizeof *it);
    int *at = malloc(MAX * sizeof *at), n = 0, body, sel = 0;
    for(int i = 0; t && it && at && i < D.n && n < MAX; i++) {
        int k = heading_of(i, &body);
        if(!k) continue;
        int len = (int)strlen(D.ln[i].s + body);
        while(len && (D.ln[i].s[body + len - 1] == '\r' || D.ln[i].s[body + len - 1] == '#' || D.ln[i].s[body + len - 1] == ' ')) len--;
        strcpy(t[n], k == 2 ? "  " : "");
        casio(D.ln[i].s + body, len, t[n] + 2 * (k == 2), 48);
        while(menu_w(t[n]) > 250) t[n][strlen(t[n]) - 1] = 0;
        it[n] = (popitem_t){ t[n], NULL, POP_RAW };
        if(i <= cur) sel = n;
        at[n++] = i;
    }
    if(!n) say("No headings here:", "a line that starts with #.");
    else {
        int r = popup_list("Headings", it, n, sel, draw);
        if(r >= 0) go_to(at[r]);
    }
    free(t); free(it); free(at);
}
static void find(void)
{
    char w[24] = "";
    popup_filename_space = true;
    bool ok = popup_filename("Find:", w, 20, draw);
    popup_filename_space = false;
    popup_filename_done();
    if(!ok || !w[0]) return;
    strcpy(word, w);
    int n = (int)strlen(w);
    for(int k = 1; k <= D.n; k++) {
        int i = (cur + k) % D.n;
        for(char const *s = D.ln[i].s; *s; s++) {
            int q = 0;
            while(q < n && s[q] && low((uint8_t)s[q]) == low((uint8_t)w[q])) q++;
            if(q == n) { cur = i; show_cur(); return; }
        }
    }
    say("Not found", w);
}

static struct { char path[FX_PATH + 1]; int line; } came[8];        /* documents left by a link */
static int ncame;
static bool leave(void);
static bool open_other(char const *p, int at)
{
    if(!leave()) return false;
    doc_free();
    if(load(p)) { cur = at < D.n ? at : D.n ? D.n - 1 : 0; show_cur(); return true; }
    return false;
}
static bool closed;                         /* the document is gone (a link's, and it could not be opened again) */
/* the current line's link followed (one of several: asked); false: it has none */
static bool follow(void)
{
    char const *s = D.ln[cur].s, *to[8];
    int tn[8], n = 0;
    char lab[8][44];
    popitem_t it[8];
    if(D.ln[cur].l) return false;
    for(int i = 0, len = (int)strlen(s); i < len && n < 8; ) {
        int w, t, tl, k = link_at(s + i, len - i, &w, &t, &tl);
        if(!k || (i && s[i - 1] == '!')) { i++; continue; }
        casio(s + i + 1, w, lab[n], 40);
        it[n] = (popitem_t){ lab[n], NULL, POP_RAW };
        to[n] = s + i + t;
        tn[n++] = tl;
        i += k;
    }
    if(!n) return false;
    int r = n > 1 ? popup_list("Links", it, n, 0, draw) : 0;
    if(r < 0) return true;
    char name[FX_PATH + 1], p[FX_PATH + 1];
    int body;
    if(to[r][0] == '#') {
        for(int i = 0; i < D.n; i++) if(heading_of(i, &body) && same_words(D.ln[i].s + body, (int)strlen(D.ln[i].s + body), to[r] + 1, tn[r] - 1)) { go_to(i); return true; }
        say("No such heading", NULL);
        return true;
    }
    snprintf(name, sizeof name, "%s", to[r]);
    if(tn[r] < (int)sizeof name) name[tn[r]] = 0;
    char *hash = strchr(name, '#');
    if(hash) *hash = 0;
    int len = (int)strlen(name);
    if(!strncmp(name, "http", 4) || !beside(name, p)) { say("Only documents in My files", "can be opened from here."); return true; }
    if(len < 4 || low(name[len - 1]) != 'd' || low(name[len - 2]) != 'm' || name[len - 3] != '.') { say("Only documents (.md) can be", "opened from here."); return true; }
    if(df_size(p) < 0) { char t[2 * FILE_NAME_MAX + 2]; fx_shown(name, t, sizeof t); say("No such document:", t); return true; }
    if(ncame == 8) { memmove(came, came + 1, 7 * sizeof *came); ncame--; }
    strcpy(came[ncame].path, path);
    came[ncame++].line = cur;
    if(!open_other(p, 0)) { ncame--; if(!D.ln) closed = !load(came[ncame].path); }
    return true;
}

//--- menus ----------------------------------------------------------------------------------------------------

/* a value typed for label, from e; NULL: BACK */
static bool ask_expr(char const *label, expr_t *e) { popup_input_pos = e->n; return popup_value(label, e, draw, -3); }

/* from, to and step; a slider's: put or taken away */
static void range(void)
{
    live_t *l = D.ln[cur].l;
    static char const *const names[3] = { "From", "To", "Step" };
    int const want = l->kind == DL_SOLVE ? 2 : 3;
    expr_t *r[3], *was[3] = { l->r[0], l->r[1], l->r[2] };
    static char const *const start[3] = { "0", "10", "1" };
    bool ok = true;
    for(int i = 0; i < 3; i++) {
        r[i] = l->r[i] ? m2_copy(l->r[i], NULL, 0) : m2_new(NULL, 0, false);
        if(!r[i]) { ok = false; continue; }
        if(!l->r[i] && i < want && l->kind != DL_SOLVE && (l->kind != DL_GRAPH || i < 2)) { cursor_t c = { r[i], 0 }; m2_insert_string(&c, l->kind == DL_GRAPH && !i ? "\x87" "5" : l->kind == DL_GRAPH ? "5" : start[i]); }
    }
    for(int i = 0; i < want && ok && !(l->kind == DL_GRAPH && i == 2); i++) ok = ask_expr(names[i], r[i]);
    if(ok) {
        bool none = m2_empty(r[0]) || m2_empty(r[1]);
        l->r[0] = none ? NULL : r[0];
        l->r[1] = none ? NULL : r[1];
        l->r[2] = none || m2_empty(r[2]) ? NULL : r[2];
        char *s = compose(l, l->e);
        for(int i = 0; i < 3; i++) l->r[i] = was[i];
        if(s) replace(cur, 1, s, 1);
        else say("This line is too long", NULL);
        free(s);
    }
    for(int i = 0; i < 3; i++) if(r[i]) m2_free(r[i]);
}
static void answer_as(void)
{
    static struct { char const *t; uint8_t as, n; } const how[] = { { "Automatic", AS_AUTO, 0 }, { "Decimal", AS_DEC, 0 }, { "2 sf", AS_SF, 2 }, { "3 sf", AS_SF, 3 },
        { "4 sf", AS_SF, 4 }, { "1 dp", AS_DP, 1 }, { "2 dp", AS_DP, 2 }, { "3 dp", AS_DP, 3 }, { "4 dp", AS_DP, 4 } };
    enum { N = sizeof how / sizeof *how };
    popitem_t it[N];
    live_t *l = D.ln[cur].l;
    int sel = 0;
    for(int i = 0; i < N; i++) { it[i] = (popitem_t){ how[i].t, NULL, 0 }; if(how[i].as == l->as && how[i].n == l->asn) sel = i; }
    int r = popup_list("Answer", it, N, sel, draw);
    if(r < 0) return;
    uint8_t as = l->as, asn = l->asn;
    l->as = how[r].as; l->asn = how[r].n;
    char *s = compose(l, l->e);
    l->as = as; l->asn = asn;
    if(s) replace(cur, 1, s, 1);
    free(s);
}
/* V210CAS: FORMAT on a CAS page: the line's answer in decimals, and exact again */
static void as_decimal(void)
{
    live_t *l = D.ln[cur].l;
    if((l->kind != DL_SUM && l->kind != DL_DEF && l->kind != DL_SOLVE) || l->relation) return;
    uint8_t as = l->as;
    l->as = as == AS_AUTO ? AS_DEC : AS_AUTO;
    char *s = compose(l, l->e);
    l->as = as;
    if(s) replace(cur, 1, s, 1);
    free(s);
}
static void move_line(void)
{
    static bool told;
    if(!told) { told = true; say("Up and Down move the line,", "EXE leaves it there."); }
    while(1) {
        draw();
        db_status("Move: Up, Down, EXE");
        dupdate();
        int k = key_wait(), to = k == K_UP ? cur - 1 : k == K_DOWN ? cur + 1 : -1;
        if(k == K_HOME) { home = true; return; }
        if(k == K_EXE || k == K_OK || k == K_BACK || k == K_AC) return;
        if(to < 0 || to >= D.n) continue;
        int a = to < cur ? to : cur;
        char *t = malloc(strlen(D.ln[a].s) + strlen(D.ln[a + 1].s) + 2);
        if(!t) return;
        sprintf(t, "%s\n%s", D.ln[a + 1].s, D.ln[a].s);
        if(replace(a, 2, t, 2)) { cur = to; show_cur(); }
        free(t);
    }
}
static void insert_picture(void)
{
    enum { MAX = 60 };
    char pat[FX_PATH + 3];
    file_find_t *f = beside("*", pat) ? malloc(200 * sizeof *f) : NULL;
    popitem_t *it = calloc(MAX, sizeof *it);
    char (*t)[2 * FILE_NAME_MAX + 2] = malloc(MAX * sizeof *t);
    int n = f && it && t ? df_find(pat, f, 200) : 0, k = 0;
    for(int i = 0; i < n && k < MAX; i++) {
        int raw;
        if(f[i].folder || f[i].cut || cudb_kind_of(f[i].name, true, &raw) < 0 || raw != RAW_PIC) continue;
        fx_shown(f[i].name, t[k], sizeof *t);
        while(menu_w(t[k]) > 250) t[k][strlen(t[k]) - 1] = 0;
        it[k] = (popitem_t){ t[k], NULL, POP_RAW };
        f[k++] = f[i];
    }
    if(!k) say("No pictures in My files", "(.png, .jpg or .bmp).");
    else {
        int r = popup_list("Picture", it, k, 0, draw);
        char s[FILE_NAME_MAX + 8];
        if(r >= 0) {
            snprintf(s, sizeof s, "![](%s)", f[r].name);
            if(replace(D.n ? cur + 1 : 0, 0, s, 1)) { if(D.n > 1) cur++; show_cur(); }
        }
    }
    free(f); free(it); free(t);
}
static void insert_kind(int r);
static void insert(void)
{
    if(D.cas && os_extras && PART_THERE(casapp)) {        /* V210CAS: a CAS page's: the sums by task first */
        static popitem_t const c[] = { { "Maths by Task", NULL, 0 }, { "Text", NULL, 0 }, { "Equation", NULL, 0 }, { "Graph", NULL, 0 }, { "Table", NULL, 0 }, { "Picture", NULL, 0 } };
        int r = popup_list("Insert", c, 6, 0, draw);
        if(r == 0) { if(new_line("= ")) { cas_key(K_CATALOG); type_line(-1, true); } return; }
        if(r > 0) insert_kind(r == 5 ? 6 : r);
        return;
    }
    static popitem_t const it[] = { { "Maths", NULL, 0 }, { "Text", NULL, 0 }, { "Equation", NULL, 0 }, { "Graph", NULL, 0 }, { "Table", NULL, 0 }, { "If", NULL, 0 }, { "Picture", NULL, 0 } };
    insert_kind(popup_list("Insert", it, 7, 0, draw));
}
static void insert_kind(int r)
{
    if(r == 0 && new_line("= ")) type_line(-1, true);
    if(r == 1) { int a = D.n ? cur + 1 : 0; if(a < D.n || a) cur = a - (a > 0); edit_text(a, a, 0); if(cur + 1 < D.n) cur++; layout(); show_cur(); }
    if(r == 2 && new_line("= solve x=0")) type_line(-1, false);
    if(r == 3 && new_line("= graph x from -5 to 5")) type_line(-1, false);
    if(r == 4 && new_line("= table x from 0 to 5 step 1")) type_line(-1, false);
    if(r == 5 && new_line("= if 1=1: Yes | No")) {
        type_line(-1, false);
        if(!home && cur < D.n && D.ln[cur].l && D.ln[cur].l->kind == DL_IF) edit_text(cur, cur + 1, (int)strlen(D.ln[cur].s));
    }
    if(r == 6) insert_picture();
}
/* V210CAS: CG100+'s own lines for the same sum, if it has them */
static void show_work(void)
{
    work_begin();
    bool ok = dc_working(&D, cur);
    int how = work_end(), angle_ = ev_angle;
    ev_angle = D.rad ? ANGLE_RAD : ANGLE_DEG;           /* (the bar over the Working says the page's) */
    if(how) work_break(how, draw);
    else if(!ok) popup_message("No Working for this one", NULL, draw);
    else working_view(D.ln[cur].l->e, cas_work_rows, cas_work_nrows);
    ev_angle = angle_;
    for(int i = 0; cas_work_rows && i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
}
static void copy_answer(void)
{
    clip_put(D.ln[cur].l->res[0]);
    popup_complete("Copied", draw);
}
static void angle(void)
{
    static char const *const it[2] = { "Degrees", "Radians" };
    int r = popup_choose("Angle", it, 2, D.rad, draw);
    if(r < 0 || r == D.rad) return;
    char const *s = r ? "= radians" : "= degrees";
    int at = -1;
    for(int i = 0; i < D.n; i++) if(D.ln[i].l && D.ln[i].l->kind == DL_ANGLE) at = i;
    if(at < 0) {                            /* under the title */
        int body;
        at = D.n && heading_of(0, &body) ? 1 : 0;
        if(replace(at, 0, s, 1)) { cur = at; show_cur(); }
    }
    else replace(at, 1, s, 1);
}
/* the page's switch: a CAS page, or numbers */
static void letters(void)
{
    static char const *const it[2] = { "Stand for numbers", "Stay letters (CAS)" };
    int r = popup_choose("Letters", it, 2, D.cas, draw);
    if(r < 0 || r == D.cas) return;
    int at = -1, body;
    for(int i = 0; i < D.n; i++) if(D.ln[i].l && D.ln[i].l->kind == DL_CAS) at = i;
    if(r) { at = D.n && heading_of(0, &body) ? 1 : 0; if(!replace(at, 0, "= letters", 1)) return; cur = at; show_cur(); }
    else replace(at, 1, "", 0);
}
static void delete_line(void)
{
    static char const *const ok[2] = { "OK", "Cancel" };
    if(D.n && popup_ask("Delete this line?", ok, 2, draw) == 0) replace(cur, 1, "", 0);
}
static void tools(void)
{
    enum { T_INSERT, T_WORK, T_COPY, T_ANSWER, T_RANGE, T_TEXT, T_MOVE, T_DELETE, T_HEAD, T_FIND, T_ANGLE, T_LETTERS, T_UNDO, T_N };
    static char const *const names[T_N] = { "Insert", "Show Working", "Copy Answer", "Answer", "From, To, Step", "Edit as Text", "Move Line", "Delete Line", "Headings", "Find", "Angle", "Letters", "Undo" };
    live_t const *l = D.n ? D.ln[cur].l : NULL;
    int k = l ? l->kind : -1, id[T_N], n = 0;
    popitem_t it[T_N];
    for(int i = 0; i < T_N; i++) {
        if((i == T_WORK || i == T_COPY) && !(D.cas && (k == DL_SUM || k == DL_DEF || k == DL_SOLVE) && l->nres && !l->relation && (i == T_WORK || l->nres == 1))) continue;
        if(i == T_ANSWER && !((k == DL_SUM || k == DL_DEF || k == DL_SOLVE) && !l->relation)) continue;
        if(i == T_RANGE && k != DL_GRAPH && k != DL_TABLE && k != DL_SOLVE && !(k == DL_DEF && plain_number(l->e, l->rhs))) continue;
        if((i == T_TEXT && !l) || (!D.n && i && i != T_ANGLE && i != T_LETTERS && i != T_UNDO) || (i == T_UNDO && !undo_at)) continue;
        id[n] = i;
        it[n++] = (popitem_t){ i == T_RANGE && k == DL_DEF ? "Slider" : names[i], NULL, 0 };
    }
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list("Tools", it, n, 0, draw);
    popup_whole_frame = whole;
    switch(r < 0 ? -1 : id[r]) {
    case T_INSERT: insert(); break;
    case T_WORK: show_work(); break;
    case T_COPY: copy_answer(); break;
    case T_ANSWER: answer_as(); break;
    case T_RANGE: range(); break;
    case T_TEXT: edit_text(cur, cur + 1, (int)strlen(D.ln[cur].s)); break;
    case T_MOVE: move_line(); break;
    case T_DELETE: delete_line(); break;
    case T_HEAD: headings(); break;
    case T_FIND: find(); break;
    case T_ANGLE: angle(); break;
    case T_LETTERS: letters(); break;
    case T_UNDO: undo(false); break;
    }
}

//--- a graph over the whole screen --------------------------------------------------------------------------------

/* CG100+'s own graph window with this line's functions in it: Trace, Zoom, Graph Solve. The user's functions, window and
   settings are put back */
static void whole_graph(void)
{
    live_t *l = D.ln[cur].l;
    if(!l->ok || !dc_begin(&D, cur)) return;
    func_t *kept = malloc(sizeof gt_fn);
    if(!kept) { dc_end(); say("Not enough memory", NULL); return; }
    memcpy(kept, gt_fn, sizeof gt_fn);
    double win[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
    int nfn = gt_nfn, nmark = gt_nmark;
    bool no_tabs = gt_no_tabs, whole = popup_whole_frame, full = gt_graph_full;
    gt_setup_load();
    memset(gt_fn, 0, sizeof gt_fn);
    gt_nfn = l->nfn;
    gt_nmark = 0;
    gt_sketch_clear();
    for(int k = 0; k < l->nfn; k++) gt_fn[k] = (func_t){ .e = dc_fn(k), .on = true, .colour = (uint8_t)GT_CYCLE[k], .type = GT_Y };
    for(int k = 0; k < l->nfn; k++) if(!gt_fn[k].e) { gt_fn[k].e = m2_new(NULL, 0, false); gt_fn[k].on = false; }
    gt_xmin = l->lo; gt_xmax = l->hi; gt_ymin = l->y0; gt_ymax = l->y1;
    double sx = pow(10, floor(log10((l->hi - l->lo) / 5))), sy = pow(10, floor(log10((l->y1 - l->y0) / 4)));
    gt_xscl = sx * ((l->hi - l->lo) / sx > 20 ? 5 : (l->hi - l->lo) / sx > 10 ? 2 : 1);
    gt_yscl = sy * ((l->y1 - l->y0) / sy > 16 ? 5 : (l->y1 - l->y0) / sy > 8 ? 2 : 1);
    popup_whole_frame = true;
    gt_no_tabs = true;
    key_wait_release();
    while(1) {
        gt_graph_screen();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_BACK || k == K_OK || k == K_AC) break;
        if(k != K_SHIFT && k != K_ALPHA && k != K_NEXTTAB && k != K_PREVTAB && k != K_TOOLS) gt_graph_key(k);
    }
    gt_graph_keep(false);
    for(int k = 0; k < NFUNC; k++) { if(gt_fn[k].e) m2_free(gt_fn[k].e); if(gt_fn[k].e2) m2_free(gt_fn[k].e2); }
    memcpy(gt_fn, kept, sizeof gt_fn);
    free(kept);
    gt_nfn = nfn; gt_nmark = nmark;
    gt_xmin = win[0]; gt_xmax = win[1]; gt_xscl = win[2]; gt_ymin = win[3]; gt_ymax = win[4]; gt_yscl = win[5];
    gt_no_tabs = no_tabs; popup_whole_frame = whole; gt_graph_full = full;
    dc_end();
    key_wait_release();
}

//--- the keys -------------------------------------------------------------------------------------------------------

/* LEFT, RIGHT on a slider: its number a step on */
static void slide(int d)
{
    live_t *l = D.ln[cur].l;
    double n = floor((l->v.d - l->lo) / l->step + 0.5) + d, v = l->lo + n * l->step;
    if(v > l->hi) v = l->hi;
    if(v < l->lo) v = l->lo;
    if(v == l->v.d) return;
    char t[48];
    ev_num_text(v, 10, '-', t, sizeof t);
    if(strchr(t, 'E')) return;
    expr_t *e = m2_copy_range(l->e, 0, l->rhs), *num = dt_parse(t, (int)strlen(t));
    if(e && num) { cursor_t c = { e, e->n }; m2_insert_expr(&c, num); }
    char *s = e && num ? compose(l, e) : NULL;
    if(e) m2_free(e);
    if(num) m2_free(num);
    if(!s) return;
    if(slid == cur && undo_at == undo_n && undo_n) {
        char *in = strdup(s);
        if(in && splice(cur, 1, s, (int)strlen(s), 1)) { free(undos[undo_n - 1].in); undos[undo_n - 1].in = in; changed(); }
        else free(in);
    }
    else if(replace(cur, 1, s, 1)) slid = cur;
    free(s);
}
static bool slider(void) { live_t const *l = D.n ? D.ln[cur].l : NULL; return l && l->kind == DL_DEF && l->r[0] && l->ok && plain_number(l->e, l->rhs); }

static void step(int d)
{
    if(!D.n) return;
    /* a line taller than the page goes past first */
    if(d > 0 && ys[cur + 1] > scroll + VIEW_H) { scroll += 20; if(scroll > ys[cur + 1] - VIEW_H) scroll = ys[cur + 1] - VIEW_H; return; }
    if(d < 0 && ys[cur] < scroll) { scroll -= 20; if(scroll < ys[cur]) scroll = ys[cur]; return; }
    int i = cur + d;
    while(i > 0 && i < D.n - 1 && !D.ln[i].l && !D.ln[i].s[strspn(D.ln[i].s, " \r\t")]) i += d;       /* (empty ones are passed) */
    if(i < 0 || i >= D.n) return;
    cur = i;
    if(D.ln[i].h > VIEW_H) {                /* its near end first, 20 rows of it */
        if(d > 0 && ys[i] + 20 > scroll + VIEW_H) scroll = ys[i] + 20 - VIEW_H;
        if(d < 0 && ys[i + 1] - 20 < scroll) scroll = ys[i + 1] - 20;
    }
    else show_cur();
}
static void page(int d)
{
    if(!D.n) return;
    int was = scroll;
    scroll += d * (VIEW_H - 20);
    if(scroll > last_scroll()) scroll = last_scroll();
    if(scroll < 0) scroll = 0;
    if(scroll == was) cur = d > 0 ? D.n - 1 : 0;
    else {
        int i = line_at(scroll);
        if(ys[i] < scroll && i + 1 < D.n && D.ln[i].h <= VIEW_H) i++;
        cur = i;
    }
}
static void change(void)
{
    live_t const *l = D.ln[cur].l;
    char name[FILE_NAME_MAX + 1];
    if(!l) { if(picture_of(D.ln[cur].s, name, sizeof name)) edit_text(cur, cur + 1, (int)strlen(D.ln[cur].s)); else edit_words(); }
    else if(l->kind == DL_ANGLE) angle();
    else if(l->kind == DL_CAS) letters();
    else if(!l->e || l->kind == DL_BAD) edit_text(cur, cur + 1, (int)strlen(D.ln[cur].s));
    else edit_formula(-1);
}

static bool leave(void)
{
    if(dirty) save_as(NULL, 0);
    if(!not_saved) return true;
    static char const *const it[2] = { "Go back", "Leave" };
    os_home_clear();
    return popup_ask("Not saved: storage full.\nLeave without saving?", it, 2, draw) == 1;
}

bool doc_open(char const *p, int at)
{
    home = closed = false;
    ncame = 0;
    if(!load(p)) return false;
    /* the line byte at is in */
    for(int i = 0, b = bom ? 3 : 0; i < D.n && at > 0; i++) {
        b += (int)strlen(D.ln[i].s) + 1 + crlf;
        if(b > at) { go_to(i); break; }
    }
    vars_app_hook(keep);
    key_wait_release();
    while(!closed) {
        pics_ready();
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_SHIFT && D.cas && os_extras) { keypad_mod_put(keypad_mod() ? 0 : 1); continue; }        /* V210CAS: SHIFT CATALOG */
        if(k != K_CATALOG && !field_starts(k)) keypad_mod_clear();
        if(k == K_HOME) home = true;
        else if(k == K_BACK) {
            if(!ncame) { if(leave()) break; continue; }
            ncame--;
            if(!open_other(came[ncame].path, came[ncame].line)) { if(D.ln) ncame++; else break; }
            continue;
        }
        else if(k == K_UP || k == K_DOWN) step(k == K_UP ? -1 : 1);
        else if((k == K_LEFT || k == K_RIGHT) && slider()) slide(k == K_LEFT ? -1 : 1);
        else if(k == K_PGUP || k == K_LEFT) { page(-1); page_on(k, scroll, last_scroll() + 1); }
        else if(k == K_PGDOWN || k == K_RIGHT) { page(1); page_on(k, scroll, last_scroll() + 1); }
        else if(k == K_TOOLS) tools();
        else if(k == K_CATALOG && D.cas && os_extras && PART_THERE(casapp)) { if(new_line("= ")) { cas_key(k); type_line(-1, true); } }
        else if(k == K_FORMAT && can_decimal()) as_decimal();
        else if(k == K_UNDO || k == K_REDO) undo(k == K_REDO);
        else if(k == K_DEL) delete_line();
        else if(k == K_OK && D.n && D.ln[cur].l && D.ln[cur].l->kind == DL_GRAPH && D.ln[cur].l->ok) whole_graph();
        else if(k == K_OK && D.n && follow()) { }
        else if(k == K_OK || k == K_EXE) { if(D.n) change(); else if(new_line("= ")) type_line(-1, true); }
        else if(eq_types_something(k) || field_starts(k)) {
            live_t const *l = D.n ? D.ln[cur].l : NULL;
            if(l && l->kind == DL_DEF && plain_number(l->e, l->rhs)) edit_formula(k);
            else if(new_line("= ")) type_line(k, true);
        }
        if(home) { if(leave()) break; home = false; }
    }
    vars_app_hook(NULL);
    if(ed) ed_end();
    doc_free();
    undo_free(0);
    pics_free();
    key_wait_release();
    return home;
}

//--- new ones ----------------------------------------------------------------------------------------------------------

static char const suvat[] =
    "# Motion: suvat\n"
    "A car speeds up steadily on a straight road.\n"
    "Press left and right on a slider to change it.\n"
    "= U = 5 from 0 to 30 step 1\n"
    "= A = 2 from -5 to 5 step 0.5\n"
    "= T = 4 from 0 to 20 step 1\n"
    "## Final speed\n"
    "= V = U + A*T\n"
    "## Distance\n"
    "= S = U*T + 1/2*A*T^2\n"
    "Check: $v^2 = u^2 + 2as$ gives the same speed.\n"
    "= V^2 = U^2 + 2*A*S\n"
    "## Speed against time\n"
    "The area under the line is the distance.\n"
    "= graph U + A*x from 0 to 20\n"
    "## When has it gone 100 m?\n"
    "= solve 100 = U*z + 1/2*A*z^2 for z from 0 to 1000\n";
static char const test[] =
    "# Hypothesis test: binomial\n"
    "A coin lands on heads 15 times in 20 throws. Is it biased towards heads? Test at the 5% level.\n"
    "## 1. What is known\n"
    "Throws, chance of heads, heads seen, level:\n"
    "= N = 20\n"
    "= P = 0.5\n"
    "= x = 15\n"
    "= S = 0.05\n"
    "## 2. Hypotheses\n"
    "Let p be the probability of heads.\n"
    "**H0:** p = 0.5\n"
    "**H1:** p > 0.5 (one tail)\n"
    "## 3. The probability\n"
    "If H0 is true, the number of heads X is B(n, p). At least x heads is 1 - P(X <= x-1):\n"
    "= Q = 1 - BinomialCD(x-1,N,P) to 3 sf\n"
    "## 4. Compare and conclude\n"
    "= if Q < S: Reject H0. There is enough evidence at this level that the coin is biased towards heads. | Do not reject H0. There is not enough evidence at this level that the coin is biased towards heads.\n";
static char const titration[] =
    "# Titration\n"
    "25.0 cm^3 of sodium hydroxide is neutralised by sulfuric acid.\n"
    "H2SO4 + 2NaOH: 1 mole of acid needs 2 moles of alkali.\n"
    "## 1. Titres (cm^3)\n"
    "Write in your own concordant results.\n"
    "= A = 23.45\n"
    "= B = 23.55\n"
    "Mean titre:\n"
    "= T = (A+B)/2 to 2 dp\n"
    "## 2. Moles of acid\n"
    "Its concentration (mol/dm^3), then times the volume in dm^3:\n"
    "= C = 0.1\n"
    "= N = C*T/1000 to 3 sf\n"
    "## 3. Moles of alkali\n"
    "Twice as many:\n"
    "= M = 2*N to 3 sf\n"
    "## 4. Concentration of alkali\n"
    "Moles / volume in dm^3, in mol/dm^3:\n"
    "= V = 25\n"
    "= K = M/(V/1000) to 3 sf\n";

static int make(char const *start, char const *text, void (*behind)(void))
{
    char name[32], p[FX_PATH + 1];
    snprintf(name, sizeof name, "%s", start);
    while(1) {
        popup_filename_space = true;
        bool ok = popup_filename("Name:", name, 24, behind);
        popup_filename_space = false;
        popup_filename_done();
        if(!ok) return 0;
        while(name[0] && name[strlen(name) - 1] == ' ') name[strlen(name) - 1] = 0;
        if(!name[0]) continue;
        snprintf(p, sizeof p, "%s\\%s.md", FOLDER, name);
        if(df_size(p) < 0) break;
        popup_message("There is one of that name:", "choose another.", behind);
    }
    df_mkdir(FOLDER);
    if(df_save(p, text, (int)strlen(text)) < 0) { popup_message("Not saved: storage full", NULL, behind); return 0; }
    return doc_open(p, 0) ? 2 : 1;
}
int doc_new(void (*behind)(void))
{
    static popitem_t const it[] = { { "Blank", NULL, 0 }, { "Example: Motion", NULL, 0 }, { "Example: Hypothesis Test", NULL, 0 }, { "Example: Titration", NULL, 0 }, { "CAS Page", NULL, 0 } };
    static char const *const start[5] = { "", "MOTION", "HYPOTHESIS TEST", "TITRATION", "" };
    static char const *const text[5] = { "", suvat, test, titration, "= letters\n" };
    int r = popup_list("New Document", it, 5, 0, behind);
    return r < 0 ? 0 : make(start[r], text[r], behind);
}
int doc_new_cas(void (*behind)(void)) { return make("", "= letters\n", behind); }

void doc_add(expr_t const *e, void (*behind)(void))
{
    enum { MAX = 60 };
    static char const letters_on[] = "= letters\n";
    char line_[DOC_LINE + 4] = "= ", p[FX_PATH + 1];
    if(dt_text(e, line_ + 2, DOC_LINE) < 0) { popup_message("This line is too long", NULL, behind); return; }
    file_find_t *f = malloc(200 * sizeof *f);
    popitem_t *it = calloc(MAX + 1, sizeof *it);
    char (*t)[2 * FILE_NAME_MAX + 2] = malloc(MAX * sizeof *t);
    int k = 1, n = f && it && t ? df_find(FOLDER "\\*", f, 200) : 0;
    if(it) it[0] = (popitem_t){ "New Document", NULL, 0 };
    for(int i = 0; i < n && k <= MAX; i++) {
        int raw, l = (int)strlen(f[i].name);
        if(f[i].folder || f[i].cut || cudb_kind_of(f[i].name, true, &raw) != CT_SHEET) continue;
        fx_shown(f[i].name, t[k - 1], sizeof *t);
        if((l = (int)strlen(t[k - 1])) > 3) t[k - 1][l - 3] = 0;
        while(menu_w(t[k - 1]) > 250) t[k - 1][strlen(t[k - 1]) - 1] = 0;
        it[k] = (popitem_t){ t[k - 1], NULL, POP_RAW };
        f[k++ - 1] = f[i];
    }
    int r = f && it && t ? popup_list("Copy to Document", it, k, k > 1, behind) : -1;
    char *b = NULL;
    int size = 0;
    bool ok = r >= 0, said = false;
    if(ok && r == 0) {
        char name[32] = "";
        popup_filename_space = true;
        ok = popup_filename("Name:", name, 24, behind) && name[0];
        popup_filename_space = false;
        popup_filename_done();
        said = !ok;
        snprintf(p, sizeof p, "%s\\%s.md", FOLDER, name);
        if(ok && df_size(p) >= 0) { popup_message("There is one of that name:", "choose another.", behind); said = true; ok = false; }
        if(ok) df_mkdir(FOLDER);
    }
    else if(ok) {
        snprintf(p, sizeof p, "%s\\%s", FOLDER, f[r - 1].name);
        size = df_size(p);
        if(size < 0 || size + (int)strlen(line_) + 4 > DOC_MAX) { popup_message("The document is full", "(64 KB at most).", behind); said = true; ok = false; }
    }
    free(f); free(it); free(t);
    if(r < 0) return;
    if(ok) {
        b = malloc(size + sizeof line_ + sizeof letters_on + 4);
        ok = b && (!size || df_read(p, b, size) == size);
    }
    if(ok) {
        bool cr = size > 1 && memchr(b, '\n', size) && *((char *)memchr(b, '\n', size) - 1) == '\r';
        if(size && b[size - 1] != '\n') { if(cr) b[size++] = '\r'; b[size++] = '\n'; }
        if(!size && cas_on) { strcpy(b, letters_on); size = (int)strlen(b); }       /* V210CASUI: from the CAS app: a page where they stay letters */
        strcpy(b + size, line_);
        size += (int)strlen(line_);
        if(cr) b[size++] = '\r';
        b[size++] = '\n';
        ok = df_save(p, b, size) >= 0;
    }
    free(b);
    if(ok) popup_complete("Copied", behind);
    else if(!said) popup_message("Not saved: storage full", NULL, behind);
}
