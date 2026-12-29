/* CG100+ (V210NOTES): the drawings, moving drawings and tables of a note (nfig.h; docs/NOTES.md has the language) */
#include "nfig.h"
#include "os.h"
#include "osfont.h"
#include "readtext.h"
#include "cudb.h"
#include "eval.h"
#include "theme.h"
#include "lines.h"
#include "math2d.h"
#include "parts.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define NSL 4                               /* numbers to change */
#define NTOK 144                            /* (a curve of 64 points, with its colours) */
#define NPTS 420
#define NNODE 26
#define NCOL 6
typedef struct { char const *p; uint8_t s0, s1; } fline_t;
struct nfig {
    uint8_t kind, steps, step, nsl, cur, ncol, nlab, capn;
    bool on, cover, tall;
    int16_t shown, h, w, n, nrow;
    char *s;
    fline_t *ln;
    struct { uint8_t var; float v, lo, hi, st; char const *name; } sl[NSL];
    uint8_t clock;                          /* the letter that is the time, 255: none */
    float len;                              /* seconds till it starts again */
    int32_t ms, total;
    int16_t colw[NCOL], *rowh;
    uint8_t size;                           /* a table's letters: RT_* */
#ifdef M2_HOST
    int16_t over;                           /* a table: how much its longest words are wider than the page */
#endif
};
static int bad;                             /* nfig_check */
static char const *bad_at;
char *nfig_why;                             /* EACT4 */
static void wrong(char const *what, char const *w)
{
    if(nfig_why && !*nfig_why && w && (!strncmp(what, "not k", 5) || !strncmp(what, "can't", 5))) {      /* (its line, for the person who typed it) */
        int n = 0;
        while(n < NFIG_WHY - 1 && w[n] && w[n] != '\n') n++;
        memcpy(nfig_why, w, (size_t)n);
        nfig_why[n] = 0;
    }
#ifdef M2_HOST
    if(bad_at) { fprintf(stderr, "NFIG %s: %s: %s\n", bad_at, what, w ? w : ""); bad++; }
#endif
}
static void blank_sign(char const *s, int n)       /* V210NSEARCH: a sign of the formula just drawn left no picture (math2d.c) */
{
    (void)s; (void)n;
#ifdef M2_HOST
    char w[60];
    if(m2_blank) { snprintf(w, sizeof w, "%.59s", s); if(n < 59) w[n] = 0; wrong("maths with a sign that is not drawn", w); }
    m2_blank = 0;
#endif
}

//--- Words and numbers of a line --------------------------------------------------------------------------------------------

static char *tok[NTOK];
static bool quoted[NTOK];
static int ntok;
static char scratch[1100];
static void split(char const *p)
{
    int k = 0;
    ntok = 0;
    while(*p && *p != '\n' && ntok < NTOK) {
        while(*p == ' ') p++;
        if(!*p || *p == '\n') break;
        bool const q = *p == '"';
        p += q;
        quoted[ntok] = q;
        tok[ntok++] = scratch + k;
        while(*p && *p != '\n' && (q ? *p != '"' : *p != ' ') && k < (int)sizeof scratch - 2) scratch[k++] = *p++;
        if(q && *p == '"') p++;
        scratch[k++] = 0;
        if(k > (int)sizeof scratch - 3) break;
    }
    while(*p == ' ') p++;
    if(*p && *p != '\n' && **tok != '#') wrong("the line is too long: its end is not drawn. Two lines, or fewer points", p);
}
/* "120", "-3.5" by hand (most of them), the rest by Calculate's evaluator: letters A to Z, x, pi, sqrt( ... */
static double number(char const *t)
{
    char const *p = t;
    bool const neg = *p == '-';
    int v = 0, d = 0;
    p += neg;
    while(*p >= '0' && *p <= '9' && v < 100000000) v = v * 10 + *p++ - '0';
    if(*p == '.') for(p++; *p >= '0' && *p <= '9' && d < 6 && v < 100000000; d++) v = v * 10 + *p++ - '0';
    if(!*p && p > t + neg) {
        static float const tens[] = { 1, 10, 100, 1e3f, 1e4f, 1e5f, 1e6f };
        double const r = v / (double)tens[d];
        return neg ? -r : r;
    }
    char e[120];
    int k = 0;
    for(p = t; *p && k < 116; ) {
        bool const in = p == t || !((p[-1] | 32) >= 'a' && (p[-1] | 32) <= 'z');
        e[k++] = in && !strncmp(p, "int(", 4) ? 'I' : *p;      /* (Casio's own is Int) */
        p++;
    }
    e[k] = 0;
    double r;
    if(!ev_value(e, &r)) { wrong("can't work out", t); return 0; }
    return r;
}

//--- Colours -----------------------------------------------------------------------------------------------------------------

/* Casio's own colours: a theme has its own for each. In Light the bright ones can't be read on white: a darker one of the same name */
static struct { char const *name; uint16_t c, light; } const cols[] = {
    { "black", 0x0000, 0x0000 }, { "blue", 0x001f, 0x001f }, { "red", 0xf800, 0xd000 }, { "green", 0x07e0, 0x0480 }, { "purple", 0xf81f, 0x9813 },
    { "teal", 0x07ff, 0x0410 }, { "yellow", 0xffe0, 0xcd00 }, { "grey", 0x8410, 0x7bef }, { "white", 0xffff, 0xffff } };
#define NCOLS (int)(sizeof cols / sizeof *cols)
static int colour_of(char const *w, int n)
{
    for(int i = 0; i < NCOLS; i++) if((int)strlen(cols[i].name) == n && !strncmp(cols[i].name, w, n)) return i;
    return -1;
}
static uint16_t ink(int i) { return theme_cur ? cols[i].c : cols[i].light; }
static uint16_t tint(int i, int k) { return theme_blend(cols[i].c, OS_WHITE, k); }

/* what stands at a line's end, or anywhere in it: a colour, a line's kind, a fill, where a text stands to its place */
static struct { uint16_t c; int fill; bool full, bold, set, mono; char side; int wide, dash; } st;
static bool style_word(char const *w)
{
    int const n = (int)strlen(w);
    int i = colour_of(w, n);
    if(i >= 0) { st.c = ink(i); st.set = true; return true; }
    if(!strncmp(w, "fill:", 5) && (i = colour_of(w + 5, n - 5)) >= 0) { st.fill = i; return true; }
    if(!strncmp(w, "full:", 5) && (i = colour_of(w + 5, n - 5)) >= 0) { st.fill = i; st.full = true; return true; }
    static char const *const words[] = { "thick", "thin", "dash", "dot", "bold", "l", "c", "r", "mono" };
    for(i = 0; i < 9 && strcmp(w, words[i]); i++) { }
    if(i == 9) return false;
    if(i == 8) { st.mono = true; return true; }
    if(i == 0) st.wide = 760; else if(i == 1) st.wide = 282; else if(i < 4) st.dash = i - 1; else if(i == 4) st.bold = true; else st.side = *w;
    return true;
}
/* the words of a line without its style, from word 1 on */
static void styles(void)
{
    int k = 1;
    memset(&st, 0, sizeof st);
    st.c = ink(0);
    st.fill = -1;
    st.wide = 448;
    for(int i = 1; i < ntok; i++) if(quoted[i] || !style_word(tok[i])) { quoted[k] = quoted[i]; tok[k++] = tok[i]; }
    ntok = k;
}
static uint16_t fill_colour(void) { return st.full ? ink(st.fill) : tint(st.fill, 8); }

//--- Where things are ---------------------------------------------------------------------------------------------------------

static int ox, oy, fw, fh;                  /* the drawing on the panel */
static struct { bool on; double x0, y0, kx, ky; float l, t, r, b, ux0, ux1, uy0, uy1; } vw;     /* the graph's own numbers, while there is a view */
static double px(double x) { return ox + (vw.on ? vw.l + (x - vw.ux0) * vw.kx : x); }
static double py(double y) { return oy + (vw.on ? vw.b - (y - vw.uy0) * vw.ky : y); }
static double nx(int i) { return px(i < ntok ? number(tok[i]) : 0); }
static double ny(int i) { return py(i < ntok ? number(tok[i]) : 0); }

static float ptx[NPTS], pty[NPTS];
static int npt;
static void pt(double x, double y) { if(npt < NPTS) { ptx[npt] = (float)x; pty[npt++] = (float)y; } }
static void to_ink(void)                    /* the points as a line */
{
    /* (lines.h counts from the frame, the rest here from the panel: not the same without Full Screen) */
    int const fx = FR_X, fy = FR_Y;
    if(npt < 2 || !ln_begin_own(-fx, -fy, DWIDTH - 1 - fx, DHEIGHT - 1 - fy, st.c, st.wide, st.dash)) return;
    ln_move(ptx[0] - fx, pty[0] - fy);
    for(int i = 1; i < npt; i++) ln_to(ptx[i] - fx, pty[i] - fy);
    ln_end();
}
/* ... as a face: even and odd, a row at a time */
static void to_fill(uint16_t c)
{
    float lo = 1e9f, hi = -1e9f;
    for(int i = 0; i < npt; i++) { if(pty[i] < lo) lo = pty[i]; if(pty[i] > hi) hi = pty[i]; }
    int y0 = (int)ceilf(lo), y1 = (int)floorf(hi);
    if(y0 < 0) y0 = 0;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    for(int y = y0; y <= y1; y++) {
        float at[24];
        int n = 0;
        for(int i = 0, j = npt - 1; i < npt; j = i++) if((pty[i] <= y) != (pty[j] <= y) && n < 24) {
            float const x = ptx[i] + (y - pty[i]) * (ptx[j] - ptx[i]) / (pty[j] - pty[i]);
            int k = n++;
            while(k && at[k - 1] > x) { at[k] = at[k - 1]; k--; }
            at[k] = x;
        }
        for(int i = 0; i + 1 < n; i += 2) {
            int a = (int)ceilf(at[i]), b = (int)floorf(at[i + 1]);
            if(a < 0) a = 0;
            if(b > DWIDTH - 1) b = DWIDTH - 1;
            if(a <= b) drect(a, y, b, y, c);
        }
    }
}
static void head(double x, double y, double dx, double dy)      /* an arrow's head, its tip at (x, y) */
{
    double const l = sqrt(dx * dx + dy * dy), a = st.wide > 600 ? 10 : 7.5, b = st.wide > 600 ? 5 : 3.8;
    if(l < .01) return;
    dx /= l; dy /= l;
    int const dash = st.dash, wide = st.wide;
    npt = 0;
    pt(x, y); pt(x - a * dx - b * dy, y - a * dy + b * dx); pt(x - a * dx + b * dy, y - a * dy - b * dx); pt(x, y);
    to_fill(st.c);
    st.dash = 0; st.wide = 200;
    to_ink();
    st.dash = dash; st.wide = wide;
}
static void line_px(double x0, double y0, double x1, double y1) { npt = 0; pt(x0, y0); pt(x1, y1); to_ink(); }
static void arrow_px(double x0, double y0, double x1, double y1)
{
    double const dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy);
    if(l < 1) return;
    line_px(x0, y0, x1 - 5 * dx / l, y1 - 5 * dy / l);
    head(x1, y1, dx, dy);
}
static void round_px(double cx, double cy, double rx, double ry, double a0, double a1, double turn)     /* degrees, anticlockwise */
{
    int const n = 12 + (int)((rx > ry ? rx : ry) * fabs(a1 - a0) / 360 * .7);
    double const cs = cos(turn * M_PI / 180), sn = sin(turn * M_PI / 180);
    for(int i = 0; i <= n; i++) {
        double const a = (a0 + (a1 - a0) * i / n) * M_PI / 180, x = rx * cos(a), y = -ry * sin(a);
        pt(cx + x * cs + y * sn, cy - x * sn + y * cs);
    }
}
/* a smooth line through n places */
static void smooth(float const *x, float const *y, int n, bool closed)
{
    int const m = closed ? n : n - 1, q = m > 40 ? 4 : 8;
    #define AT(v, i) (closed ? v[((i) + n) % n] : v[(i) < 0 ? 0 : (i) >= n ? n - 1 : (i)])
    if(n < 2) return;
    pt(x[0], y[0]);
    for(int i = 0; i < m; i++) for(int j = 1; j <= q; j++) {
        float const t = (float)j / q, a = ((-t + 2) * t - 1) * t / 2, b = ((3 * t - 5) * t * t + 2) / 2, c = ((-3 * t + 4) * t + 1) * t / 2, d = (t - 1) * t * t / 2;
        pt(a * AT(x, i - 1) + b * AT(x, i) + c * AT(x, i + 1) + d * AT(x, i + 2), a * AT(y, i - 1) + b * AT(y, i) + c * AT(y, i + 1) + d * AT(y, i + 2));
    }
}
static int places(int from, float *x, float *y, int max)
{
    int n = 0;
    for(int i = from; i + 1 < ntok && n < max; i += 2) { x[n] = (float)nx(i); y[n++] = (float)ny(i + 1); }
    if(n == max && from + 2 * n + 1 < ntok) wrong("only 64 points a line", tok[0]);
    return n;
}

//--- Words in it ----------------------------------------------------------------------------------------------------------------

static void casio(char const *s, char *t, int size) { cudb_text(s, (int)strlen(s), t, size); }
#define MONO_W 9                            /* letters all as wide as each other: the small maths font (on the panel) */
#define MONO_H 17
static int mono_len(char const *t) { int n = 0; for(; *t; t += cudb_char_len(t)) n++; return n; }
static void mono(int x, int y, char const *t, uint16_t c)
{
    for(; *t; t += cudb_char_len(t), x += MONO_W) {
        uint16_t const code = cudb_char_len(t) == 2 ? (uint16_t)((uint8_t)t[0] << 8 | (uint8_t)t[1]) : (uint8_t)*t;
        if(code != ' ') m2_small_char(x - FR_X, y - FR_Y, code, c);
    }
}
static int text_px(double x, double y, char const *utf, char side, uint16_t c, bool bold)      /* y: its middle */
{
    char t[160];
    casio(utf, t, sizeof t);
    if(!(fabs(x) < 4000 && fabs(y) < 4000)) x = y = -4000;       /* (nowhere near: no overflow) */
    int const w = st.mono ? mono_len(t) * MONO_W : rt_label_width(t, bold), at = (int)floor(x + .5) - (side == 'c' ? w / 2 : side == 'r' ? w : 0);
    if(at < ox - 2 || at + w > ox + fw + 2) wrong("a text outside the drawing", utf);
    if(st.mono) mono(at, (int)floor(y + .5) - MONO_H / 2, t, c);
    else rt_label(at, (int)floor(y + .5) - RT_LABEL_H / 2, c, t, bold);
    return w;
}

//--- A drawing ------------------------------------------------------------------------------------------------------------------

static struct { char name[4]; float x, y; int fill; bool full; } node[NNODE];
static int nnode;
static float node_r;
static struct { char name[4]; int fill; bool full; uint16_t c; } state[NNODE + 20];
static int nstate;
static int node_at(char const *w) { for(int i = 0; i < nnode; i++) if(!strcmp(node[i].name, w)) return i; wrong("no such node", w); return -1; }
static struct { int x, y, h, n; int16_t w[10]; } grid;
static int lab_no;

/* one line of the drawing. false: a word it doesn't know */
static bool draw_line(nfig_t *f, char const *p)
{
    static float gx[64], gy[64];
    split(p);
    if(!ntok || **tok == '#') return true;
    styles();
    char const *const w = tok[0];
    #define IS(s) (!strcmp(w, s))
    if(IS("line") || IS("arrow") || IS("both")) {
        int const n = places(1, gx, gy, 64);
        if(IS("line")) { npt = 0; for(int i = 0; i < n; i++) pt(gx[i], gy[i]); to_ink(); return true; }
        for(int i = 0; i + 2 < n; i++) line_px(gx[i], gy[i], gx[i + 1], gy[i + 1]);
        if(n > 1) arrow_px(gx[n - 2], gy[n - 2], gx[n - 1], gy[n - 1]);
        if(n > 1 && IS("both")) arrow_px(gx[1], gy[1], gx[0], gy[0]);
        return true;
    }
    if(IS("poly") || IS("curve") || IS("shape")) {      /* straight and closed; smooth and open; smooth and closed */
        int const n = places(1, gx, gy, 64);
        npt = 0;
        if(IS("poly")) { for(int i = 0; n && i <= n; i++) pt(gx[i % n], gy[i % n]); }
        else smooth(gx, gy, n, IS("shape"));
        if(st.fill >= 0) to_fill(fill_colour());
        to_ink();
        return true;
    }
    if(IS("circle") || IS("ell") || IS("arc") || IS("dot")) {
        double const x = nx(1), y = ny(2), r = ntok > 3 ? number(tok[3]) : 3;
        npt = 0;
        if(IS("arc")) round_px(x, y, r, r, number(tok[4]), number(tok[5]), 0);
        else round_px(x, y, r, IS("ell") ? number(tok[4]) : r, 0, 360, IS("ell") && ntok > 5 ? number(tok[5]) : 0);
        if(IS("dot")) { to_fill(st.c); st.wide = 200; }
        else if(st.fill >= 0) to_fill(fill_colour());
        to_ink();
        return true;
    }
    if(IS("curly")) {                       /* from (1, 2) to (3, 4), bent by so many pixels to its left */
        double const x0 = nx(1), y0 = ny(2), x1 = nx(3), y1 = ny(4), b = number(tok[5]), dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy) + .01;
        double const cx = (x0 + x1) / 2 + 2 * b * dy / l, cy = (y0 + y1) / 2 - 2 * b * dx / l, hx = x1 - cx, hy = y1 - cy, hl = sqrt(hx * hx + hy * hy) + .01;
        double const ex = x1 - 5 * hx / hl, ey = y1 - 5 * hy / hl;
        npt = 0;
        for(int i = 0; i <= 16; i++) { double const t = i / 16., u = 1 - t; pt(u * u * x0 + 2 * u * t * cx + t * t * ex, u * u * y0 + 2 * u * t * cy + t * t * ey); }
        to_ink();
        head(x1, y1, hx, hy);
        return true;
    }
    if(IS("box")) {                         /* x y wide high "words" */
        double const x = nx(1), y = ny(2), bw = number(tok[3]), bh = number(tok[4]);
        npt = 0;
        pt(x, y); pt(x + bw, y); pt(x + bw, y + bh); pt(x, y + bh); pt(x, y);
        if(st.fill >= 0) to_fill(fill_colour());
        to_ink();
        for(int i = 5; i < ntok; i++) text_px(x + bw / 2, y + bh / 2 + (i - 5 - (ntok - 6) / 2.) * 15, tok[i], 'c', st.fill >= 0 && st.full ? OS_WHITE : ink(0), st.bold);
        return true;
    }
    if(IS("text")) { text_px(nx(1), ny(2), ntok > 3 ? tok[3] : "", st.side ? st.side : 'l', st.c, st.bold); return true; }
    if(IS("label")) {                       /* where the words are, what they name; covered: a box with a question mark */
        double const x = nx(1), y = ny(2), tx = nx(3), ty = ny(4);
        char const *s = ntok > 5 ? tok[5] : "";
        int const no = lab_no++;
        bool const hid = f->cover && no >= f->shown, next = f->cover && no == f->shown;
        char const side = st.side ? st.side : tx >= x ? 'r' : 'l';
        uint16_t const c = st.c, lead = next ? ink(1) : ink(7);
        st.c = lead; st.wide = next ? 448 : 282;
        double const ex = side == 'c' ? x : side == 'r' ? x + 3 : x - 3, ey = side == 'c' ? (ty > y ? y + 9 : y - 9) : y;
        line_px(ex, ey, tx, ty);
        npt = 0; round_px(tx, ty, 2, 2, 0, 360, 0); to_fill(lead); st.wide = 200; to_ink();
        if(!hid) { text_px(x, y, s, side, c, st.bold); return true; }
        char t[160];
        casio(s, t, sizeof t);
        int const lw = rt_label_width(t, st.bold), at = (int)(x + .5) - (side == 'c' ? lw / 2 : side == 'r' ? lw : 0), top = (int)(y + .5) - RT_LABEL_H / 2;
        drect(at - 1, top, at + lw, top + RT_LABEL_H - 1, tint(next ? 1 : 7, next ? 12 : 8));
        rt_label(at + lw / 2 - 4, top, next ? ink(1) : ink(7), "?", true);
        return true;
    }
    if(IS("view")) {                        /* left top right bottom, then x from, to, y from, to; alone: pixels again */
        vw.on = false;
        if(ntok < 9) return true;
        vw.l = (float)number(tok[1]); vw.t = (float)number(tok[2]); vw.r = (float)number(tok[3]); vw.b = (float)number(tok[4]);
        vw.ux0 = (float)number(tok[5]); vw.ux1 = (float)number(tok[6]); vw.uy0 = (float)number(tok[7]); vw.uy1 = (float)number(tok[8]);
        vw.kx = (vw.r - vw.l) / (vw.ux1 - vw.ux0);
        vw.ky = (vw.b - vw.t) / (vw.uy1 - vw.uy0);
        vw.on = true;
        return true;
    }
    if(IS("axes")) {                        /* "across" "up": where they cross 0, or at the edge */
        bool const g = st.set;
        double const x0 = vw.ux0 > 0 ? vw.ux0 : 0, y0 = vw.uy0 > 0 ? vw.uy0 : 0, X = ox + vw.r + 7, Y = oy + vw.t - 7;
        if(!g) st.c = ink(0);
        st.wide = 282;
        arrow_px(ox + vw.l, py(y0), X, py(y0));
        arrow_px(px(x0), oy + vw.b, px(x0), Y);
        if(ntok > 1) text_px(X, py(y0) + 9, tok[1], 'r', st.c, false);
        if(ntok > 2) text_px(px(x0) + 6, Y + 3, tok[2], 'l', st.c, false);
        return true;
    }
    if(IS("tick")) {                        /* tick x 2 "2" */
        double const v = number(tok[2]), x0 = vw.ux0 > 0 ? vw.ux0 : 0, y0 = vw.uy0 > 0 ? vw.uy0 : 0;
        bool const up = *tok[1] == 'y';
        st.wide = 282;
        if(up) line_px(px(x0) - 3, py(v), px(x0) + 3, py(v)); else line_px(px(v), py(y0) - 3, px(v), py(y0) + 3);
        if(ntok > 3) { if(up) text_px(px(x0) - 5, py(v), tok[3], 'r', st.c, false); else text_px(px(v), py(y0) + 11, tok[3], 'c', st.c, false); }
        return true;
    }
    if(IS("plot")) {                        /* y of x; from, to */
        double const a = ntok > 2 ? number(tok[2]) : vw.ux0, b = ntok > 3 ? number(tok[3]) : vw.ux1;
        int n = (int)((b - a) * vw.kx / 2.5);
        n = n < 24 ? 24 : n > 160 ? 160 : n;
        value_t const was = ev_vars[26];
        npt = 0;
        for(int i = 0; i <= n; i++) {
            double const x = a + (b - a) * i / n;
            ev_vars[26] = ev_real(x);
            double y = number(tok[1]);
            double const Y = py(y);
            if(Y < oy + vw.t - 20 || Y > oy + vw.b + 20) { to_ink(); npt = 0; continue; }
            pt(px(x), Y);
        }
        ev_vars[26] = was;
        if(st.fill >= 0 && npt > 1) {       /* the area down to the axis */
            int const m = npt;
            float const y0 = (float)py(vw.uy0 > 0 ? vw.uy0 : 0);
            pt(ptx[m - 1], y0); pt(ptx[0], y0);
            to_fill(fill_colour());
            npt = m;
        }
        to_ink();
        return true;
    }
    if(IS("spring")) {                      /* from, to, turns, half its width */
        double const x0 = nx(1), y0 = ny(2), x1 = nx(3), y1 = ny(4), n = number(tok[5]), a = number(tok[6]), dx = x1 - x0, dy = y1 - y0, l = sqrt(dx * dx + dy * dy) + .01;
        npt = 0;
        pt(x0, y0);
        int const m = (int)(n * 12);
        for(int i = 0; i <= m; i++) {
            double const t = .06 + .88 * i / m, s = a * sin(2 * M_PI * n * i / m), u = a * .35 * (cos(2 * M_PI * n * i / m) - 1);
            pt(x0 + dx * t + dy / l * s + dx / l * u, y0 + dy * t - dx / l * s + dy / l * u);
        }
        pt(x1, y1);
        to_ink();
        return true;
    }
    if(IS("num")) {                         /* x y "T = " number figures "s" */
        char t[80], v[24];
        double const d = number(tok[4]);
        ev_num_text(d, ntok > 5 ? atoi(tok[5]) : 3, '-', v, sizeof v);
        snprintf(t, sizeof t, "%s%s%s%s", tok[3], v, ntok > 6 ? " " : "", ntok > 6 ? tok[6] : "");
        text_px(nx(1), ny(2), t, st.side ? st.side : 'l', st.c, st.bold);
        return true;
    }
    if(IS("math")) {
        expr_t *e = ntok > 3 ? cudb_math(tok[3], (int)strlen(tok[3])) : NULL;
        if(!e) return false;
        int mw, up, down;
        m2_measure(e, &mw, &up, &down);
        int const x = (int)nx(1) - (st.side == 'c' ? mw / 2 : st.side == 'r' ? mw : 0);
        if(x < ox - 2 || x + mw > ox + fw + 2) wrong("maths outside the drawing", tok[3]);
        m2_draw_color(e, x - FR_X, (int)ny(2) - FR_Y, st.c);
        blank_sign(tok[3], (int)strlen(tok[3]));
        m2_free(e);
        return true;
    }
    if(IS("size")) { node_r = (float)number(tok[1]); return true; }
    if(IS("mark")) {                        /* mark A B C fill:green: how these nodes (and edges AB) look, for the lines below */
        for(int i = 1; i < ntok && nstate < (int)(sizeof state / sizeof *state); i++) {
            snprintf(state[nstate].name, sizeof state[0].name, "%s", tok[i]);
            state[nstate].fill = st.fill; state[nstate].full = st.full; state[nstate++].c = st.set ? st.c : 0;
        }
        return true;
    }
    if(IS("node")) {                        /* name x y "words": where it is; drawn with the rest at the end */
        if(nnode == NNODE) return false;
        snprintf(node[nnode].name, sizeof node[0].name, "%s", tok[1]);
        node[nnode].x = (float)nx(2); node[nnode].y = (float)ny(3);
        node[nnode].fill = st.fill; node[nnode++].full = st.full;
        return true;
    }
    if(IS("edge") || IS("to")) {            /* A B "4": a line, an arrow; its weight beside its middle */
        int const a = node_at(tok[1]), b = ntok > 2 ? node_at(tok[2]) : -1;
        if(a < 0 || b < 0) return true;
        char ab[8], ba[8];
        snprintf(ab, sizeof ab, "%s%s", tok[1], tok[2]); snprintf(ba, sizeof ba, "%s%s", tok[2], tok[1]);
        for(int i = 0; i < nstate; i++) if(!strcmp(state[i].name, ab) || !strcmp(state[i].name, ba)) { st.c = state[i].c; st.wide = 900; }
        double const dx = node[b].x - node[a].x, dy = node[b].y - node[a].y, l = sqrt(dx * dx + dy * dy) + .01, r = node_r + (IS("to") ? 1 : 0);
        double const x0 = node[a].x + dx * r / l, y0 = node[a].y + dy * r / l, x1 = node[b].x - dx * r / l, y1 = node[b].y - dy * r / l;
        if(IS("to")) arrow_px(x0, y0, x1, y1); else line_px(x0, y0, x1, y1);
        if(ntok > 3) {
            double mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
            char t[24];
            casio(tok[3], t, sizeof t);
            int const lw = rt_label_width(t, true);
            drect((int)mx - lw / 2 - 2, (int)my - 7, (int)mx + lw / 2 + 2, (int)my + 7, OS_WHITE);
            text_px(mx, my, tok[3], 'c', st.c, true);
        }
        return true;
    }
    if(IS("nodes")) {                       /* the nodes on top of their edges */
        for(int i = 0; i < nnode; i++) {
            int fill = node[i].fill;
            bool full = node[i].full;
            for(int k = 0; k < nstate; k++) if(!strcmp(state[k].name, node[i].name)) { fill = state[k].fill; full = state[k].full; }
            st.c = ink(0); st.wide = 400; st.dash = 0;
            npt = 0;
            round_px(node[i].x, node[i].y, node_r, node_r, 0, 360, 0);
            st.fill = fill; st.full = full;
            to_fill(fill >= 0 ? fill_colour() : OS_WHITE);
            to_ink();
            text_px(node[i].x, node[i].y, node[i].name, 'c', fill >= 0 && full ? OS_WHITE : ink(0), true);
        }
        return true;
    }
    if(IS("grid")) {                        /* x y, a row's height, the columns' widths */
        grid.x = (int)nx(1); grid.y = (int)ny(2); grid.h = (int)number(tok[3]); grid.n = 0;
        for(int i = 4; i < ntok && grid.n < 10; i++) grid.w[grid.n++] = (int16_t)number(tok[i]);
        return true;
    }
    if(IS("row")) {                         /* a cell for each column; "": empty */
        int x = grid.x;
        uint16_t const line = ink(7), fc = st.fill >= 0 ? fill_colour() : OS_WHITE;
        for(int i = 0; i < grid.n; i++) {
            drect(x, grid.y, x + grid.w[i], grid.y + grid.h, line);
            drect(x + 1, grid.y + 1, x + grid.w[i] - 1, grid.y + grid.h - 1, fc);
            if(i + 1 < ntok) text_px(x + grid.w[i] / 2, grid.y + grid.h / 2 + 1, tok[i + 1], 'c', st.c, st.bold);
            x += grid.w[i];
        }
        grid.y += grid.h;
        return true;
    }
    if(IS("let") || IS("clock") || IS("slider") || IS("cap") || IS("step")) return true;       /* (read before) */
    return false;
}

static int letter_of(char const *w) { return w[0] >= 'A' && w[0] <= 'Z' && (!w[1] || w[1] == '=') ? w[0] - 'A' : -1; }

//--- Words that wrap (captions, a table's cells) ----------------------------------------------------------------------------------

/* utf (n bytes) in lines at most w wide, ** for bold; drawn from (x, y) down, or (y < 0) only counted. The count */
static void cell_text(char const *s, int n, char *t, int size);
static int wrap_all, wrap_word;              /* its last line's width (all of it, when it wasn't wrapped), and its longest word's */
static int wrap(char const *s, int n, int x, int y, int w, uint16_t c, bool bold0, bool draw)
{
    int lines = 1, at = 0, i = 0;
    bool bold = bold0;
    wrap_word = 0;
    while(i < n) {
        while(i + 1 < n && s[i] == '*' && s[i + 1] == '*') { bold = !bold; i += 2; }
        int j = i;
        while(j < n && s[j] != ' ' && !(s[j] == '*' && j + 1 < n && s[j + 1] == '*')) j++;
        int e = j;
        while(e < n && s[e] == ' ') e++;
        if(j > i) {
            char t[100];
            cell_text(s + i, j - i, t, sizeof t);
            int ww = rt_width(t, bold);
            if(ww > w) {                    /* a word longer than the line: as much of it as fits, the rest is the next one */
                int k = j;
                while(k > i + 1 && ww > w) {
                    do k--; while(k > i + 1 && ((uint8_t)s[k] & 0xC0) == 0x80);
                    cell_text(s + i, k - i, t, sizeof t);
                    ww = rt_width(t, bold);
                }
                if(k > i) e = j = k;
            }
            if(ww > wrap_word) wrap_word = ww;
            if(at && at + ww > w) { lines++; at = 0; }
            if(draw) rt_text(x + at, y + (lines - 1) * rt_high(), c, t, bold);
            at += ww;
        }
        if(e > j) at += rt_width(" ", bold);
        i = e > i ? e : i + 1;
    }
    wrap_all = at;
    return lines;
}

//--- Reading a block ----------------------------------------------------------------------------------------------------------------

static char const *line_end(char const *p) { char const *e = strchr(p, '\n'); return e ? e : p + strlen(p); }
#define BAR '\x01'                          /* (\| in a cell, once it is read) */
static void cell_text(char const *s, int n, char *t, int size)
{
    char b[160];
    if(n > 159) n = 159;
    for(int i = 0; i < n; i++) b[i] = s[i] == BAR ? '|' : s[i];
    cudb_text(b, n, t, size);
}
/* a cell that is one formula: $...$. Free it */
static expr_t *cell_math(char const *s, int n, int *w, int *up, int *down)
{
    char b[400];
    if(n < 3 || n > (int)sizeof b - 1 || *s != '$' || s[n - 1] != '$' || memchr(s + 1, '$', (size_t)n - 2)) return NULL;
    for(int i = 0; i < n; i++) b[i] = s[i] == BAR ? '|' : s[i];
    expr_t *x = cudb_math(b + 1, n - 2);
    if(!x) return NULL;
    m2_set_small(x);
    m2_measure(x, w, up, down);
    return x;
}
static char const *cell(char const *p, char const *e, int *n)       /* the cell at p (behind its |), trimmed; *n: its bytes, -1: none */
{
    char const *q = p;
    while(q < e && *q != '|') q++;
    if(q == e) { *n = -1; return p; }
    while(p < q && *p == ' ') p++;
    char const *z = q;
    while(z > p && z[-1] == ' ') z--;
    *n = (int)(z - p);
    return p;
}
/* its headings, and its first column if it has more than two */
static bool bold_cell(nfig_t const *f, int r, int c) { return !r || (!c && f->ncol > 2); }
/* how wide each column would be with nothing wrapped, and with a line for each word (hard: a formula, which stays whole); the sum of these */
static int table_wants(nfig_t *f, int most[NCOL], int least[NCOL], int hard[NCOL])
{
    int low = 0;
    memset(most, 0, NCOL * sizeof *most); memset(least, 0, NCOL * sizeof *least); memset(hard, 0, NCOL * sizeof *hard);
    for(int r = 0; r < f->n; r++) {
        char const *e = line_end(f->ln[r].p), *p = strchr(f->ln[r].p, '|') + 1;
        for(int c = 0, n; c < NCOL; c++) {
            char const *s = cell(p, e, &n);
            if(n < 0) break;
            if(c >= f->ncol) f->ncol = (uint8_t)(c + 1);
            int all, word, mu, md;
            expr_t *x = cell_math(s, n, &all, &mu, &md);
            if(x) { word = all; m2_free(x); if(all + 12 > hard[c]) hard[c] = all + 12; }
            else { wrap(s, n, 0, 0, 30000, 0, bold_cell(f, r, c), false); all = wrap_all; word = wrap_word; }
            if(all + 12 > most[c]) most[c] = all + 12;
            if(word + 12 > least[c]) least[c] = word + 12;
            p = s + n;
            while(*p != '|') p++;
            p++;
        }
    }
    for(int c = 0; c < f->ncol; c++) low += least[c];
    return low;
}
static void table_size(nfig_t *f)
{
    int most[NCOL], least[NCOL], hard[NCOL], all = 0, stiff = 0, low;
    /* longer words than the page has room for: smaller letters, and if those don't do, words that go on in the next line. No column is ever cut */
    f->size = (uint8_t)rt_size();
    while((low = table_wants(f, most, least, hard)) > f->w && f->size > RT_SMALL && rt_sized()) rt_at_most(--f->size);
    for(int c = 0; c < f->ncol; c++) { all += most[c]; stiff += hard[c]; }
#ifdef M2_HOST
    f->over = (int16_t)(low > f->w ? low - f->w : 0);
#endif
    for(int c = 0, left = f->w; c < f->ncol; c++) {
        int w = all <= f->w ? most[c] + (f->w - all) / f->ncol / 2 : low <= f->w ? least[c] + (int)((long)(most[c] - least[c]) * (f->w - low) / (all - low))
            : stiff < f->w ? hard[c] + (int)((long)(least[c] - hard[c]) * (f->w - stiff) / (low - stiff)) : least[c] * f->w / low;
        if(w > left) w = left;
        f->colw[c] = (int16_t)w;
        left -= w;
    }
    f->h = 1;
    for(int r = 0; r < f->n; r++) {
        char const *e = line_end(f->ln[r].p), *p = strchr(f->ln[r].p, '|') + 1;
        int high = rt_high();
        for(int c = 0, n; c < f->ncol; c++) {
            char const *s = cell(p, e, &n);
            if(n < 0) break;
            int mw, mu, md;
            expr_t *x = cell_math(s, n, &mw, &mu, &md);
            int const l = x ? mu + md + 2 : wrap(s, n, 0, 0, f->colw[c] - 10, 0, bold_cell(f, r, c), false) * rt_high();
            if(x) m2_free(x);
            if(l > high) high = l;
            p = s + n;
            while(*p != '|') p++;
            p++;
        }
        f->rowh[r] = (int16_t)(high + 4);
        f->h += f->rowh[r];
    }
    f->h += 6;
    rt_at_most(RT_LARGE);
}

nfig_t *nfig_open(int kind, char const *arg, int narg, char const *s, int n, int w)
{
    LATE(nview);
    nfig_t *f = calloc(1, sizeof *f);
    if(!f) return NULL;
    rt_page();
    f->kind = (uint8_t)kind;
    f->w = (int16_t)w;
    f->h = 100;
    f->clock = 255;
    f->steps = 1;
    f->on = true;
    f->s = malloc((size_t)n + 1);
    int lines = 1;
    for(int i = 0; i < n; i++) lines += s[i] == '\n';
    f->ln = calloc((size_t)lines, sizeof *f->ln);
    f->rowh = kind == NF_TABLE ? calloc((size_t)lines, sizeof *f->rowh) : NULL;
    if(!f->s || !f->ln || (kind == NF_TABLE && !f->rowh)) { nfig_close(f); return NULL; }
    memcpy(f->s, s, (size_t)n);
    f->s[n] = 0;
    for(char *q = f->s, *o = q; ; q++) {
        if(kind == NF_TABLE && *q == '\\' && q[1] == '|') { *o++ = BAR; q++; continue; }
        *o++ = *q == '\r' ? ' ' : *q;
        if(!*q) break;
    }
    if(kind == NF_CODE) {
        for(char *p = f->s; *p; ) { char const *e = line_end(p); f->ln[f->n++].p = p; p = (char *)(*e ? e + 1 : e); }
        f->h = (int16_t)(f->n * MONO_H + 8);
        return f;
    }
    int s0 = 0, s1 = 255;
    for(char *p = f->s; *p; ) {
        char const *e = line_end(p);
        if(kind == NF_TABLE) {
            /* (|---|---| under the headings is Markdown's own) */
            if(e > p && strspn(p, "|-: ") < (size_t)(e - p) && memchr(p, '|', (size_t)(e - p))) f->ln[f->n++].p = p;
        }
        else {
            split(p);
            if(ntok && !strcmp(tok[0], "step")) {       /* step 3: only then; 3-: from then on; 2-4; alone: always */
                s0 = 0; s1 = 255;
                if(ntok > 1) {
                    char const *d = strchr(tok[1], '-');
                    s0 = atoi(tok[1]) - 1;
                    s1 = !d ? s0 : d[1] ? atoi(d + 1) - 1 : 255;
                    int const last = s1 == 255 ? s0 : s1;
                    if(last + 1 > f->steps) f->steps = (uint8_t)(last + 1);
                }
            }
            else if(ntok) {
                f->ln[f->n].p = p; f->ln[f->n].s0 = (uint8_t)s0; f->ln[f->n++].s1 = (uint8_t)s1;
                if(!strcmp(tok[0], "slider") && ntok > 6 && f->nsl < NSL && letter_of(tok[1]) >= 0) {       /* slider A 5 1 10 1 "Amplitude A / cm" */
                    int const i = f->nsl++;
                    f->sl[i].var = (uint8_t)letter_of(tok[1]);
                    f->sl[i].v = (float)number(tok[2]); f->sl[i].lo = (float)number(tok[3]); f->sl[i].hi = (float)number(tok[4]); f->sl[i].st = (float)number(tok[5]);
                    char const *q = strchr(p, '"');
                    f->sl[i].name = q && q < e ? q + 1 : "";
                }
                if(!strcmp(tok[0], "clock") && ntok > 2 && letter_of(tok[1]) >= 0) { f->clock = (uint8_t)letter_of(tok[1]); f->len = (float)number(tok[2]); }
                if(!strcmp(tok[0], "label")) f->nlab++;
                if(!strcmp(tok[0], "cap") && p + 4 < e) {
                    int const l = wrap(p + 4, (int)(e - p) - 4, 0, 0, w - 8, 0, false, false);
                    if(l > f->capn) f->capn = (uint8_t)l;
                }
            }
        }
        p = (char *)(*e ? e + 1 : e);
    }
    if(kind == NF_TABLE) { table_size(f); return f; }
    char a[12] = "";
    memcpy(a, arg, narg > 11 ? 11 : (size_t)(narg > 0 ? narg : 0));
    if(atoi(a) > 0) f->h = (int16_t)atoi(a);
    return f;
}
void nfig_close(nfig_t *f)
{
    if(!f) return;
    free(f->s); free(f->ln); free(f->rowh);
    free(f);
}
#define SLH 20                              /* a slider's row */
int nfig_high(nfig_t const *f) { return f->kind != NF_FIG ? f->h : f->h + f->nsl * SLH + f->capn * rt_high() + (f->steps > 1 && !f->capn ? 0 : 0) + 4; }
bool nfig_lights(nfig_t const *f) { return f->steps > 1 || f->nsl || f->clock < 26 || (f->cover && f->nlab); }

//--- Showing it -----------------------------------------------------------------------------------------------------------------------

static void draw_table(nfig_t *f, int x, int y)
{
    uint16_t const line = ink(7), headc = tint(1, 6);
    int tw = 0;
    rt_at_most(f->size);
    for(int c = 0; c < f->ncol; c++) tw += f->colw[c];
    for(int r = 0; r < f->n; r++) {
        int const h = f->rowh[r];
        if(!r) drect(x, y, x + tw, y + h, headc);
        drect(x, y, x + tw, y, line);
        char const *e = line_end(f->ln[r].p), *p = strchr(f->ln[r].p, '|') + 1;
        for(int c = 0, cx = x, n; c < f->ncol; c++) {
            char const *s = cell(p, e, &n);
            if(n < 0) break;
            if(c) drect(cx, y, cx, y + h, line);
            int mw, mu, md;
            expr_t *m = cell_math(s, n, &mw, &mu, &md);
            if(m) { m2_draw(m, cx + 6 - FR_X, y + 3 + mu + (h - 6 - mu - md) / 2 - FR_Y, NULL); m2_free(m); blank_sign(s, n); }
            else {
                if(memchr(s, '$', (size_t)n)) { char w[60]; int k = n > 59 ? 59 : n; memcpy(w, s, (size_t)k); w[k] = 0; wrong("maths in a table: a cell that is one formula, $...$", w); }
                if(wrap(s, n, cx + 6, y + 3, f->colw[c] - 10, OS_BLACK, bold_cell(f, r, c), true) * rt_high() > h) wrong("a table's row is too low", "");
            }
            cx += f->colw[c];
            p = s + n;
            while(*p != '|') p++;
            p++;
        }
#ifdef M2_HOST
        int more;
        cell(p, e, &more);
        if(more >= 0 && strchr(p, '|') < e) wrong("a table has up to 6 columns, the others are not shown", "");
        if(!r && f->over) { char w[60]; snprintf(w, sizeof w, "%d of %d: shorter words, or a column less", f->w + f->over, f->w); wrong("a table wider than the page", w); }
#endif
        y += h;
    }
    drect(x, y, x + tw, y, line);
    rt_at_most(RT_LARGE);
}
static void draw_code(nfig_t *f, int x, int y)
{
    drect(x, y, x + f->w - 1, y + f->h - 5, tint(7, 3));
    drect(x, y, x + 1, y + f->h - 5, ink(7));
    for(int r = 0; r < f->n; r++) {
        char const *s = f->ln[r].p;
        int n = (int)(line_end(s) - s);
        char t[200];
        cudb_text(s, n > 180 ? 180 : n, t, sizeof t);
        if(mono_len(t) * MONO_W + 8 > f->w) { char w[60]; int const k = n > 59 ? 59 : n; memcpy(w, s, (size_t)k); w[k] = 0; wrong("a line of code over 39 characters", w); }
        mono(x + 7, y + 2 + r * MONO_H, t, OS_BLACK);
    }
}
/* < 2 of 6 >, or a triangle and two bars: what the keys do to it now */
static void tri(int x, int y, int d, uint16_t c) { for(int i = 0; i < 5; i++) drect(x + d * i, y - 4 + i, x + d * i, y + 4 - i, c); }
static void draw_keys(nfig_t *f, int x, int y, bool lit)
{
    uint16_t const c = lit ? ink(1) : ink(7);
    if(f->steps > 1) {
        char t[12];
        snprintf(t, sizeof t, "%d/%d", f->step + 1, f->steps);
        int const w = rt_label_width(t, true), x1 = x + f->w - 10, x0 = x1 - w - 22;
        drect(x0 - 8, y + 1, x1 + 7, y + 16, OS_WHITE);
        tri(x0 + 3, y + 8, -1, f->step ? c : tint(7, 12));
        rt_label(x0 + 11, y, c, t, true);
        tri(x1 - 1, y + 8, 1, f->step < f->steps - 1 ? c : tint(7, 12));
    }
    else if(f->clock < 26 && lit) {
        int const x1 = x + f->w - 12;
        if(f->on) { drect(x1, y + 4, x1 + 2, y + 13, c); drect(x1 + 5, y + 4, x1 + 7, y + 13, c); }
        else tri(x1 + 1, y + 8, 1, c), tri(x1 + 2, y + 8, 1, c);
    }
}
void nfig_draw(nfig_t *f, int x, int y, bool lit)
{
    LATE(nview);
    rt_page();
    if(f->kind == NF_TABLE) { draw_table(f, x, y); return; }
    if(f->kind == NF_CODE) { draw_code(f, x, y); return; }
    value_t was[27];
    memcpy(was, ev_vars, sizeof was);
    int const angle = ev_angle;
    ev_angle = ANGLE_RAD;
    ox = x; oy = y; fw = f->w; fh = f->h;
    vw.on = false;
    nnode = nstate = lab_no = 0;
    node_r = 11;
    for(int i = 0; i < f->nsl; i++) ev_vars[f->sl[i].var] = ev_real(f->sl[i].v);
    if(f->clock < 26) ev_vars[f->clock] = ev_real(f->ms / 1000.);
    if(lit) {                               /* a thin bar at its left: the keys are its */
        drect(x - 6, y, x - 5, y + nfig_high(f) - 6, ink(1));
    }
    for(int i = 0; i < f->n; i++) {
        if(f->step < f->ln[i].s0 || f->step > f->ln[i].s1) continue;
        char const *p = f->ln[i].p;
        if(!strncmp(p, "let ", 4)) {        /* let W=2*pi/T */
            split(p);
            int const v = letter_of(tok[1]);
            if(v >= 0 && tok[1][1] == '=') ev_vars[v] = ev_real(number(tok[1] + 2)); else wrong("let", p);
        }
        else if(!strncmp(p, "cap ", 4)) wrap(p + 4, (int)(line_end(p) - p) - 4, x + 4, y + f->h + f->nsl * SLH, f->w - 8, OS_BLACK, false, true);
        else if(!draw_line(f, p)) wrong("not known", p);
    }
    for(int i = 0; i < f->nsl; i++) {       /* the numbers to change: a name, a track, the value */
        int const yy = y + f->h + i * SLH, x0 = x + f->w / 2 - 10, x1 = x + f->w - 60;
        bool const now = lit && i == f->cur;
        char nm[60], t[80], v[16];
        int k = 0;
        while(f->sl[i].name[k] && f->sl[i].name[k] != '"' && k < 59) { nm[k] = f->sl[i].name[k]; k++; }
        nm[k] = 0;
        casio(nm, t, sizeof t);
        uint16_t const c = now ? ink(1) : ink(0);
        rt_label(x + 4, yy + 2, c, t, now);
        drect(x0, yy + 9, x1, yy + 10, ink(7));
        float const at = (f->sl[i].v - f->sl[i].lo) / (f->sl[i].hi - f->sl[i].lo);
        int const X = x0 + (int)(at * (x1 - x0));
        npt = 0; round_px(X, yy + 9.5, 5, 5, 0, 360, 0); to_fill(c);
        if(now) { tri(x0 - 7, yy + 9, -1, c); tri(x1 + 7, yy + 9, 1, c); }
        ev_num_text(f->sl[i].v, 4, '-', v, sizeof v);
        rt_label(x + f->w - 6 - rt_label_width(v, true), yy + 2, c, v, true);
    }
    draw_keys(f, x, y, lit);
    memcpy(ev_vars, was, sizeof was);
    ev_angle = angle;
}

bool nfig_key(nfig_t *f, int k)
{
    int const d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
    if(f->steps > 1 && (d || (k == K_OK && !f->nsl))) {
        int const to = f->step + (d ? d : 1);
        if(to < 0) return true;
        f->step = (uint8_t)(to >= f->steps ? d ? f->steps - 1 : 0 : to);
        return true;
    }
    if(f->nsl && d) {
        float const v = f->sl[f->cur].v + d * f->sl[f->cur].st;
        if(v >= f->sl[f->cur].lo - 1e-4f && v <= f->sl[f->cur].hi + 1e-4f) f->sl[f->cur].v = v;
        return true;
    }
    if(f->nsl > 1 && k == K_OK) { f->cur = (uint8_t)((f->cur + 1) % f->nsl); return true; }
    if(f->clock < 26 && k == K_OK) { f->on = !f->on; f->total = 0; return true; }
    return false;
}
#define REST 20000                          /* it stops by itself after so long with no key: the batteries */
int nfig_ms(nfig_t const *f) { return f->clock < 26 && f->on && f->total < REST ? 50 : 0; }
void nfig_tick(nfig_t *f, int ms)
{
    f->total += ms;
    f->ms += ms;
    if(f->len > 0 && f->ms >= (int)(f->len * 1000)) f->ms -= (int)(f->len * 1000);
    if(f->total >= REST) f->on = false;
}
void nfig_cover(nfig_t *f, bool on) { f->cover = on; f->shown = 0; }
bool nfig_show(nfig_t *f) { if(!f->cover || f->shown >= f->nlab) return false; f->shown++; return true; }
void nfig_keep(nfig_t const *f, nfig_state_t *to)
{
    to->step = f->step; to->shown = f->shown; to->on = f->on; to->cover = f->cover;
    for(int i = 0; i < NSL; i++) to->v[i] = f->sl[i].v;
}
void nfig_put(nfig_t *f, nfig_state_t const *from)
{
    f->step = (uint8_t)(from->step < f->steps ? from->step : 0); f->shown = from->shown; f->on = from->on; f->cover = from->cover;
    for(int i = 0; i < f->nsl; i++) f->sl[i].v = from->v[i];
}
int nfig_check(nfig_t *f, char const *where)
{
    bad = 0;
#ifdef M2_HOST
    m2_look = true;
#endif
    bad_at = where;
    for(int i = 0; i < f->steps; i++) { f->step = (uint8_t)i; nfig_draw(f, FR_X + 6, FR_Y + 23, false); }
    f->step = 0;
    bad_at = NULL;
#ifdef M2_HOST
    m2_look = false;
#endif
    return bad;
}
