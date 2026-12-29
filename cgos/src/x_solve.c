/* CG100+ (V1SOLVE): Solve a Question (x_solve.h). Each question type is a list of parts; a part is
   one of CG100+'s own tools run on the givens (and on an earlier part's answer), its Working rows under a
   blue heading "(a) ...", its answer as a row of the Result's headline. Nothing here is new maths: the
   commands are cas_line's (so giac stands behind them in a giac build), the mechanics are the Formula
   Solver's engine (xf_solve_sym, its taught lines), the statistics are distmath's and the binomial
   test's. A part that can't be done stops the solution with the tool's own reason: a wrong answer is
   worse than none. */
#include "txtadd.h"
#include "x_solve_in.h"
#include "lang.h"
#include <stdarg.h>
#include "x_alg.h"
#include "x_formula.h"
#include "coldstr.h"
#include "parts.h"
#include "board.h"
#include "eval.h"
#include "letters.h"
#include "distmath.h"
#include "binomtest.h"
#include "x_fbase.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

/* a sentence over several Working rows: one text, so that a translation breaks where it likes */
static void broken_lines(char const *s)
{
    char t[200];
    snprintf(t, sizeof t, "%s", TR(s));
    for(char *p = t, *nl; p; p = nl) {
        if((nl = (char *)lang_break(p))) *nl++ = 0;
        line(p, false);
    }
}


/* shorter calls (x_fbase.h) */
__attribute__((noinline)) cx eq2(cx a, cx b) { return (c_rel)(R_EQ, a, b); }
__attribute__((noinline)) cx sqr(cx a) { return (c_powi)(a, 2); }

static xs_sink_t const *sink;
void xsi_value(char const *lab, cx v) { sink->value(lab, v); }
void xsi_shown(char const *lab, expr_t *e) { sink->shown(lab, e); }
void xsi_row(expr_t *e, bool blue) { sink->xsi_line(e, blue); }
static char const *e_title, *e_why;
static int e_field;
char part;
/* V1SOLVE2 (below) */
static void pfrac_identity(char const *given, cx ans);
static bool pfrac_typed(char const *given, cx ans, char *out, int size);
static __attribute__((noinline)) bool ascii_of(cx v, char *out, int size);          /* (x_ecalc.inc) */
static void sq_txt(double v, char *out, int size);

/* what cas_solve gave: how many answers, and the i-th without its "x=" */
__attribute__((noinline)) int n_roots(cx r) { return c_type(r) == C_LIST ? c_n(r) : 1; }
__attribute__((noinline)) cx root_at(cx r, int i)
{
    if(c_type(r) == C_LIST) r = c_arg(r, i);
    return c_type(r) == C_REL ? c_arg(r, 1) : r;
}
bool xsi_fail(char const *title, char const *why, int field)
{
    e_title = title;
    e_why = why;
    e_field = field;
    return false;
}
bool solved(void) { return !cas_error || fail("Math ERROR", NULL, -1); }
/* (shortcall.h's: the four titles nearly every call has, and a line of Working with no label) */
bool fail_m(char const *why, int field) { return xsi_fail("Math ERROR", why, field); }
bool fail_v(char const *why, int field) { return xsi_fail("Missing Value", why, field); }
bool fail_r(char const *why, int field) { return xsi_fail("Range ERROR", why, field); }
bool fail_s(char const *why, int field) { return xsi_fail("Syntax ERROR", why, field); }
void work_t(char const *t, cx const *ref, int n) { (cas_work_text)("", t, ref, n); }

//--- Rows ----------------------------------------------------------------------------------

expr_t *text_row(char const *t)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return NULL;
    cursor_t c = { e, 0 };
    m2_insert_string(&c, t);
    return e;
}
void xsi_line(char const *t, bool blue)
{
    expr_t *e = text_row(t);
    if(e) xsi_row(e, blue);
}
/* a part's heading in the Working: "(b) Gradient at x=2"; the next part's letter after it */
void head(char const *t)
{
    char b[80];
    snprintf(b, sizeof b, "(%c) %s", part, t);
    line(b, true);
}
char const *lab(char const *t)               /* an answer's label: "(b) Area=" */
{
    static char b[64];
    snprintf(b, sizeof b, "(%c) %s", part, t);
    return b;
}
void answer_text(char const *t) { S->shown(t, NULL); }

/* numbers as text: gg as given (10 figures), g5 found (5 figures), gp a probability */
__attribute__((noinline, noclone)) char const *gn(double v, int sig) { static char b[16][32]; static int k; k = (k + 1) & 15; nb(v, sig, b[k]); return b[k]; }
char const *gg(double v) { return gn(v, 10); }
char const *g5(double v) { return gn(v, 5); }
/* the same in brackets when it is negative, after a minus or before a power */
char const *gb(double v) { static char b[8][36]; static int k; if(v >= 0) return gg(v); k = (k + 1) & 7; snprintf(b[k], sizeof b[k], "(%s)", gg(v)); return b[k]; }
/* a line of Working; an answer row with its part's letter; both */
void sy_put(char const *t) { line(t, false); }       /* (the Result tab cuts it at spaces to its width) */
/* f: %s, %d, %c, %%, and numbers as text without a call where they are written (soft float: that is what costs):
   the letter's place in the alphabet is how many figures: %D 4, %E 5, %J 10 as gg; %B as gb. The argument is a double */
static void sy_to(char const *f, va_list ap, int to)
{
    char t[420], one[12];
    int n = 0;
    for(; *f && n < (int)sizeof t - 1; f++) {
        char const *s = one;
        one[0] = *f; one[1] = 0;
        if(*f == '%') {
            char c = *++f;
            if(c == 's') s = va_arg(ap, char const *);
            else if(c == 'd') snprintf(one, sizeof one, "%d", va_arg(ap, int));
            else if(c == 'c') one[0] = va_arg(ap, int);
            else if(c != '%') { double v = va_arg(ap, double); s = c == 'B' ? gb(v) : gn(v, c - '@'); }
        }
        while(*s && n < (int)sizeof t - 1) t[n++] = *s++;
    }
    t[n] = 0;
    if(to & 1) sy_put(t);
    if(to & 2) { t[95] = 0; answer_p(t); }
}
#define LINER(name, to) void name(char const *f, ...) { va_list ap; va_start(ap, f); sy_to(f, ap, to); va_end(ap); }
LINER(sy, 1) LINER(an, 2) static LINER(sa, 3)

/* the CAS's logged lines (cas_work, cas_work_text) as Working rows */
static bool map_big;            /* V110MATHS1: cas_pcart's X as the question's x */
void take(void)
{
    bool low = cas_show_lower;
    cas_show_lower = true;                          /* y, not the letter Y (as the Formula Solver's) */
    cas_render_work();
    cas_show_lower = low;
    for(int i = 0; i < cas_work_nrows; i++) { if(map_big) cas_big_x(cas_work_rows[i]); xsi_row(cas_work_rows[i], false); }
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    cas_work_reset();
}

static void row_text(expr_t const *e, char *out, int size) { m2_to_linear(e, out, size); }

/* a number as the Working writes it: sig significant figures, Casio's minus */
void xsi_num(double v, int sig, char *out, int size)
{
    if(fabs(v) < 1e-12) v = 0;
    if(sig < 10) v *= HALF_UP;
    ev_num_text(v, sig, '\x87', out, size);
}
/* (shortcall.h) */
void xsi_line0(char const *t) { xsi_line(t, false); }
void linef(char const *f, ...) { char t[200]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); line(t, false); }
void headf(char const *f, ...) { char t[200]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); head(t); }
void nb(double v, int sig, char *out) { xsi_num(v, sig, out, 24); }         /* (no number is longer: "-" "1.234567891x10^-308") */

//--- Commands ------------------------------------------------------------------------------

static expr_t **cmd_rows;
int cmd_n;
expr_t *cmd_out;

void cmd_free(void)
{
    for(int i = 0; i < cmd_n; i++) m2_free(cmd_rows[i]);
    free(cmd_rows);
    cmd_rows = NULL;
    cmd_n = 0;
    m2_free(cmd_out);
    cmd_out = NULL;
}

/* a typed command (cas_line) as the setup forms run theirs: its Working in cmd_rows, its answer in cmd_out
   (and cas_last until the next reset). false: the error is set (on field f) */
bool cmd(char const *c, int f)
{
    cmd_free();
    cmd_out = m2_new(NULL, 0, false);
    if(!cmd_out) return fail("Memory ERROR", NULL, -1);
    int code = EV_SYNTAX;
    bool paren = cas_show_paren, low = cas_show_lower;
    cas_keep_ans = true;                            /* Ans stays as it was */
    cas_show_paren = true;                          /* (1, 2), not braces */
    cas_show_lower = true;
    bool ok = cas_line(c, cmd_out, &code);
    cas_show_paren = paren;
    cas_show_lower = low;
    cas_keep_ans = false;
    if(!ok || code != EV_OK) {
        char const *why = ok ? ev_reason : NULL;
        /* a reason that names the command's own arguments means nothing on a form */
        if(why && strncmp(why, "Can't solve: ", 13) && (strchr(why, '(') || strstr(why, "Check the brackets"))) why = "Check each field";
        m2_free(cmd_out);
        cmd_out = NULL;
        return fail(ev_message(ok ? code : EV_SYNTAX), why, f);
    }
    cmd_rows = cas_work_rows;
    cmd_n = cas_work_nrows;
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    cas_work_reset();                               /* (its lines are in cmd_rows: a part's own next lines start clean) */
    return true;
}
/* vmag's lines name the points A and B (AB = OB - OA): set to "AC" or "BC" they name those */
static char const *vmag_names;
static void rename_points(expr_t *e)
{
    char p = vmag_names[0], q = vmag_names[1];
    for(int i = 0; i + 1 < e->n; i++) {
        if(e->it[i].kind != IT_CHAR || e->it[i + 1].kind != IT_CHAR) continue;
        uint16_t c0 = e->it[i].code, c1 = e->it[i + 1].code;
        if(c0 == 'A' && c1 == 'B') { e->it[i].code = p; e->it[i + 1].code = q; i++; }
        else if(c0 == 'O' && (c1 == 'A' || c1 == 'B')) { e->it[i + 1].code = c1 == 'A' ? p : q; i++; }
    }
}
/* the command's Working rows from..to-1 into the solution (taken) */
void put_rows(int from, int to)
{
    for(int i = from; map_big && i < to && i < cmd_n; i++) cas_big_x(cmd_rows[i]);
    for(int i = from; i < to && i < cmd_n; i++) {
        if(!cmd_rows[i]) continue;
        if(vmag_names) rename_points(cmd_rows[i]);
        xsi_row(cmd_rows[i], false);
        cmd_rows[i] = NULL;
    }
}
/* its answer as shown, under label l (taken); ascii: the answer as the next part reads it */
static void put_answer(char const *l, char *ascii, int size)
{
    if(ascii && cmd_out) m2_to_ascii(cmd_out, ascii, size);
    if(cmd_out) { S->shown(l, cmd_out); cmd_out = NULL; }
}
/* its answer as rows, one per item where it has two spaces ("max (-1, 10)  min (3, -22)"), the first under
   label l, each kept as drawn maths (fractions, e^): a long answer is read without scrolling */
static void put_split(char const *l)
{
    if(!cmd_out) return;
    expr_t *e = cmd_out;
    cmd_out = NULL;
    int from = 0, k = 0;
    for(int i = 0; i <= e->n; i++) {
        bool gap = i + 1 < e->n && e->it[i].kind == IT_CHAR && e->it[i].code == ' ' && e->it[i + 1].kind == IT_CHAR && e->it[i + 1].code == ' ';
        if(i < e->n && !gap) continue;
        int to = i;
        while(to > from && e->it[to - 1].kind == IT_CHAR && e->it[to - 1].code == ' ') to--;
        if(to > from) {
            /* V200AQAMATHS: "max (2-\x86" "3, ...)": the word is the row's label and the point its value, so it has a decimal too */
            char w[40];
            int m = 0, at = from;
            while(at < to && m < 12 && e->it[at].kind == IT_CHAR && isalpha(e->it[at].code & 0xff) && e->it[at].code < 128) w[m++] = (char)e->it[at++].code;
            if(m && at + 1 < to && e->it[at].kind == IT_CHAR && e->it[at].code == ' ' && e->it[at + 1].kind == IT_CHAR && e->it[at + 1].code == '(') {
                expr_t *q = m2_copy_range(e, at + 1, to);
                char lb[60];
                w[m] = 0;
                snprintf(lb, sizeof lb, "%s%s ", k++ ? "" : l, w);
                if(q) S->shown(lb, q);
                goto next;
            }
            expr_t *r = text_row(k++ ? "" : l), *p = m2_copy_range(e, from, to);
            if(r && p) { cursor_t c = { r, r->n }; m2_insert_expr(&c, p); S->shown(NULL, r); r = NULL; }   /* (NULL: a text row, no decimal) */
            m2_free(r);
            m2_free(p);
        }
    next:
        while(i < e->n && e->it[i].kind == IT_CHAR && e->it[i].code == ' ') i++;
        from = i;
        if(i < e->n) i--;
    }
    m2_free(e);
}
/* the part's answer in the Working too, under its method lines ("dy/dx=3x²-6x-9"), as written on paper */
static void work_answer(char const *l)
{
    if(!cmd_out || !*l) return;
    expr_t *e = text_row(l);
    if(!e) return;
    cursor_t c = { e, e->n };
    m2_insert_expr(&c, cmd_out);
    xsi_row(e, false);
}
/* the first Working row whose text has s in it (cmd_n: none) */
int row_with(char const *s, int from)
{
    char t[200];
    for(int i = from; i < cmd_n; i++) { if(!cmd_rows[i]) continue; row_text(cmd_rows[i], t, sizeof t); if(strstr(t, s)) return i; }
    return cmd_n;
}
/* one part: heading h, then command c's Working and answer (label l) */
bool part_cmd(char const *h, char const *c, char const *l, char *ascii, int size, int f)
{
    if(!cmd(c, f)) return false;
    head(h);
    put_rows(0, cmd_n);
    work_answer(l);
    put_answer(lab(l), ascii, size);
    cmd_free();
    part++;
    return true;
}

/* the CAS ready for a part worked here */
bool cas_ready(void)
{
    if(!cas_init(0, 0, 0)) return fail("Memory ERROR", NULL, -1);
    cas_reset();
    cas_work_reset();
    cas_angle_unit = ev_angle == ANGLE_DEG ? 1 : ev_angle == ANGLE_GRA ? 2 : 0;
    return true;
}
uint32_t xs_read;
cx parse(char const *s, int f, bool *ok)
{
    if(!*ok) return 0;
    if(f >= 0 && f < 32) xs_read |= 1u << f;
    cx e = cas_parse(s);
    if(!e || cas_error) { *ok = fail("Syntax ERROR", "Check each field", f); return 0; }
    return e;
}
bool value_of(char const *s, double *v, int f, char const *what)
{
    if(f >= 0 && f < 32) xs_read |= 1u << f;
    int r = lt_value(s, v);             /* (a letter: refused, or its stored value, which the form shows: letters.h) */
    if(r == LT_LETTER) return fail(LT_TITLE, LT_WHY, f);
    if(r != LT_OK || !isfinite(*v)) return fail("Syntax ERROR", what, f);
    return true;
}

/* a field worked with as a number by a part that uses the CAS: exact as typed, or a letter as value_of() takes it */
cx parse_num(char const *s, int f, bool *ok)
{
    if(!*ok) return 0;
    cx e = parse(s, f, ok);
    double v;
    if(!*ok || !cas_has_letter(e)) return e;
    if(!value_of(s, &v, f, "A number")) { *ok = false; return 0; }
    char t[40];
    ev_num_text(v, 15, '-', t, sizeof t);           /* (as if it had been typed) */
    return parse(t, f, ok);
}

//--- Pure ----------------------------------------------------------------------------------


static bool put_expansion(char const *l, bool worked);
static void first_terms(char const *l);

static void none_why(char const *s);
static bool stat_collect(char const *s);
static void stat_cot(cx f);
/* Stationary points and their nature: dy/dx; dy/dx = 0; d2y/dx2 (statpts) */
static bool t_stat(A)
{
    char c[300], by[8] = "";
    if(cas_ready()) {               /* a curve in theta or t: by that letter, as statpts( does (by x dy/dx came out as 0) */
        bool k = true;
        cx f = parse(a[0], 0, &k);
        int s = k && f && !cas_error && c_type(f) != C_REL && c_free_of(f, S_X) ? cas_main_symbol(f) : -1;
        if(s == S_THETA) strcpy(by, ",theta");
        else if(s >= 0 && s < 26) snprintf(by, sizeof by, ",%c", 'A' + s);
        cas_error = 0;
        if(!k) return false;
    }
    snprintf(c, sizeof c, "diff(%s%s)", a[0], by);
    if(!part_cmd("Differentiate", c, "dy/dx=", NULL, 0, 0)) return false;
    stat_collect(a[0]);
    snprintf(c, sizeof c, "statpts(%s)", a[0]);
    if(!cmd(c, 0)) return false;
    /* (b) the points (dy/dx = 0 and their y), (c) their nature (d2y/dx2): its rows cut there; its own
       first "dy/dx =" row is (a)'s answer again */
    int d2 = row_with("d" SQ "y/dx" SQ, 0), from = 0;
    char t[200];
    if(cmd_n && cmd_rows[0]) { row_text(cmd_rows[0], t, sizeof t); if(!strncmp(t, "dy/dx =", 7) && !strstr(t, "= 0")) { m2_free(cmd_rows[0]); cmd_rows[0] = NULL; from = 1; } }
    head("Stationary points: dy/dx=0");
    if(d2 == cmd_n && row_with("no stationary points", from) < cmd_n) none_why(a[0]);      /* V110MATHS2 */
    put_rows(from, d2);
    part++;
    if(d2 < cmd_n) {
        head("Nature: d" SQ "y/dx" SQ);
        put_rows(d2, cmd_n);
        part--;
        put_split(lab(""));
        part++;
    }
    else { part--; put_answer(lab(""), NULL, 0); part++; }
    bool nature = d2 < cmd_n;            /* ((c) has the d2y/dx2 = row) */
    cmd_free();
    /* (d) convex, concave, the points of inflection, where d2y/dx2 = 0 is solved (v110maths1) */
    bool ok = true;
    if(!cas_ready()) return true;
    { cx f0 = parse(a[0], 0, &ok); if(ok && c_type(f0) != C_REL && cas_has_trig(f0, S_X)) stat_cot(f0); cas_error = 0; ok = true; }
    cx f = parse(a[0], 0, &ok), pts = ok && c_type(f) != C_REL ? cas_inflect(f, S_X, nature) : 0;
    if(!pts || cas_error) { cas_error = 0; e_title = NULL; cas_work_reset(); return true; }
    if(part < 2) part = 2;
    part++;
    head("Convex, concave: d" SQ "y/dx" SQ);
    take();
    for(int i = 0; i < c_n(pts); i++) S->value(i ? "" : lab("Inflection "), c_arg(pts, i));
    return true;
}

/* y = kx + c as ax + by = c, a, b, c whole numbers (a > 0); 0 if k or c is not a fraction */
static cx whole_form(cx l)
{
    bool zero = board()->edx;       /* V110EDEXCEL: "in the form ax+by+c=0", as Pearson's papers ask */
    if(!l || c_type(l) != C_REL || c_n(l) != 2) return 0;
    cx r = c_arg(l, 1), X = c_sym(S_X), Y = c_sym(24);
    cx k = cas_simplify(cas_diff(r, S_X)), c0 = simp_sub(r, S_X, c_int(0));
    int64_t kp, kq, cp, cq;
    if(cas_error || !c_rational(k, &kp, &kq) || !c_rational(c0, &cp, &cq)) return 0;
    int64_t g = kq, h = cq;                         /* lcm of the bottoms */
    while(h) { int64_t t = g % h; g = h; h = t; }
    int64_t L = kq / g * cq;
    int64_t A0 = kp * (L / kq), B0 = -L, C0 = -cp * (L / cq);
    if(A0 < 0 || (A0 == 0 && B0 < 0)) { A0 = -A0; B0 = -B0; C0 = -C0; }
    if(A0 == 0) return 0;
    cx lhs = c_raw(C_ADD, (cx[]){ c_mul(c_int(A0), X), c_mul(c_int(B0), Y), c_int(-C0) }, zero && C0 ? 3 : 2);
    return cas_error ? 0 : c_rel(R_EQ, lhs, c_int(zero ? 0 : C0));
}
/* V110EDEXCEL: a tangent or normal in y = mx + c also as ax + by + c = 0, for the boards that ask for it */
static void value0(char const *l, cx ln)
{
    S->value(l, ln);
    cx w = board()->edx ? whole_form(ln) : 0;
    if(w) S->value("", w);
}

/* Tangent and normal at x = a: dy/dx; its value and y there; y - y1 = m(x - x1); the normal's -1/m */
/* V110MATHS1: the triangle a tangent or a normal makes with the axes (AQA practice set 2 Paper 1 Q13b(ii): "the exact area
   enclosed by the normal and the coordinate axes"); false: none (through O, flat or upright) */
static bool axes_triangle(char const *name, cx m, cx x0, cx y0)
{
    int e0 = cas_error, nw = cas_work_n();
    cx yi = cas_simplify(c_sub(y0, c_mul(m, x0))), xi = c_is(m, 0) || !yi ? 0 : cas_simplify(c_neg(c_div(yi, m)));
    double yv = yi ? cas_eval(yi, NULL) : NAN, xv = xi ? cas_eval(xi, NULL) : NAN;
    if(!cas_error && isfinite(xv) && isfinite(yv) && xv != 0 && yv != 0) {
        cx ay = yv < 0 ? cas_simplify(c_neg(yi)) : yi, ax = xv < 0 ? cas_simplify(c_neg(xi)) : xi, ar = simp_div(c_mul(ax, ay), c_int(2));
        char t[80];
        snprintf(t, sizeof t, "%s: x=0, y=\x06" "0; y=0, x=\x06" "1", name);
        cas_work_text("", t, (cx[]){ yi, xi }, 2);
        cas_work_text("", "Area = \x01" "1\x02" "2\x03 \xa9 \x06" "0 \xa9 \x06" "1 = \x06" "2", (cx[]){ ax, ay, ar }, 3);
        if(!cas_error) return true;
    }
    cas_error = e0;
    cas_work_trim(nw);
    return false;
}

/* V110MATHS2: the tangent with a given gradient, or parallel to a given line: where, then its equation */
static bool tangent_at_gradient(A, cx F, cx D)
{
    bool ok = true;
    cx g = parse(a[2], 2, &ok), v[6];
    if(!ok) return false;
    double x[6];
    char t[80];
    if(c_type(g) == C_REL || !c_free_of(g, S_X)) {      /* a line: its gradient */
        cx e = c_type(g) == C_REL ? cas_expand(c_sub(c_arg(g, 0), c_arg(g, 1))) : c_sub(g, c_sym(24)), kx = cas_simplify(cas_diff(e, S_X)), ky = cas_simplify(cas_diff(e, 24));
        if(cas_error || c_is(ky, 0) || !isfinite(cas_eval(kx, NULL)) || !isfinite(cas_eval(ky, NULL))) return fail("Math ERROR", "A number, or a line such as y=3x+1", 2);
        g = cas_simplify(c_neg(c_div(kx, ky)));
        head("Parallel: the same gradient");
        cas_work_text("", "The line's gradient is \x06" "0", &g, 1);
    }
    else head("Where dy/dx is the gradient given");
    cx z = cas_solve(c_rel(R_EQ, D, g), S_X);
    cas_work_reset();
    cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ D, g }, 2);
    int n = cas_error ? 0 : real_roots(z, x, v, 6);
    cas_error = 0;
    if(!n && cas_always(D, g, S_X)) return fail("Math ERROR", "It has this gradient everywhere", 2);
    if(!n) return fail("No Solution", "The curve never has this gradient", 2);
    for(int i = 0; i < n; i++) {
        cx y = simp_sub(F, S_X, v[i]), ln[4];
        if(cas_error || !isfinite(cas_eval(y, NULL))) { cas_error = 0; continue; }
        cas_work_text("So", "x = \x06" "0, y = \x06" "1", (cx[]){ v[i], y }, 2);
        int k = cas_tangent_lines(g, v[i], y, ln);
        if(k < 1 || cas_error) return fail("Math ERROR", NULL, 2);
        cas_work("", ln[0]);
        cx l = c_is(g, 0) ? ln[0] : ln[1];
        if(!c_is(g, 0)) cas_work("", l);
        take();
        if(n > 1) { snprintf(t, sizeof t, "Point %d ", i + 1); S->value(i ? t : lab(t), c_list((cx[]){ v[i], y }, 2)); }
        else val_l("Point ", c_list((cx[]){ v[i], y }, 2));
        value0("Tangent: ", l);
    }
    return true;
}
/* the same number, but for rounding */
static __attribute__((noinline)) bool near(double a, double b) { return fabs(a - b) < 1e-9 * (1 + fabs(b)); }

/* sqrt(x) at 0: a point, and the gradient grows without end both ways it can be reached: the tangent is upright.
   Else why not: no point there, or a point and no tangent (|x| at 0) */
static bool no_gradient(cx F, cx D, int v, cx x0)
{
    cas_error = 0;
    cx y = cas_simplify(cas_subst(F, v, x0));
    double X = cas_eval(x0, NULL), way = 0;
    if(cas_error || !isfinite(cas_eval(y, NULL))) return fail("Math ERROR", "The curve has no point at this x", 1);
    for(int s = -1; s < 2; s += 2) {
        double q = ev_at(D, v, X + s * 1e-8, -1, 0);
        if(!isfinite(q)) continue;
        if(!(fabs(q) > 2 * fabs(ev_at(D, v, X + s * 1e-4, -1, 0))) || way * q < 0) { way = 0; break; }
        way = q;
    }
    if(!way) return fail("Math ERROR", "dy/dx is undefined at this x", 1);
    head("Gradient and point");
    cas_work_text("", "x = \x06" "0: y = \x06" "1", (cx[]){ x0, y }, 2);
    cas_work("dy/dx has no value: the curve is upright there", 0);
    take();
    static char const *const nm[3] = { "Point ", "Tangent: ", "Normal: " };
    for(int i = 0; i < 3; i++) {
        if(i) part++;
        val_l(nm[i], i ? c_rel(R_EQ, c_sym(i < 2 ? v : 24), i < 2 ? x0 : y) : c_list((cx[]){ x0, y }, 2));
    }
    return true;
}
static bool e_tangent(A, uint8_t const *ch);
static bool t_tangent(A)
{
    char c[300], d[300];
    if(a[1][0] && cas_ready()) {                    /* T^2+1: in its own letter */
        cx e = cas_parse(a[0]);
        if(e && !cas_error && c_free_of(e, S_X) && cas_main_symbol(e) >= 0) return e_tangent(a, (uint8_t const[9]){ 0 });
        cas_error = 0;
    }
    if(!a[1][0] && !a[2][0] && !a[3][0]) return fail("Missing Value", "Fill in At x=, or the gradient", 1);
    snprintf(c, sizeof c, "diff(%s)", a[0]);
    if(!cmd(c, 0)) return false;
    head("Differentiate");
    put_rows(0, cmd_n);
    work_answer("dy/dx=");
    put_answer(lab("dy/dx="), d, sizeof d);
    cmd_free();
    part++;
    if(!cas_ready()) return false;
    bool ok = true;
    cx F = parse(a[0], 0, &ok), D = parse(d, 0, &ok);
    if(!ok) return false;
    if(!a[1][0] && (a[2][0] || board()->edx)) return tangent_at_gradient(a, F, D);
    cx X0 = 0;
    if(!a[1][0]) {                          /* V200AQAMATHS: "the gradient at the point where y=10" (7357/3 Jun23 Q5) */
        cx Y0 = parse(a[3], 3, &ok), v[6];
        double x[6];
        if(!ok) return false;
        cx z = cas_solve(c_rel(R_EQ, F, Y0), S_X);
        cas_work_reset();
        int n = cas_error ? 0 : real_roots(z, x, v, 6);
        cas_error = 0;
        if(!n) return fail("No Solution", "The curve never has this y", 3);
        head("Where y is the value given");
        cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ F, Y0 }, 2);
        for(int i = 0; i < n; i++) cas_work_text(i ? "or" : "So", "x = \x06" "0", &v[i], 1);
        if(n > 1) {                         /* more than one point: each one's gradient and tangent */
            take();
            for(int i = 0; i < n; i++) {
                cx m = cas_simplify(cas_subst(D, S_X, v[i])), ln[4];
                if(cas_error || !isfinite(cas_eval(m, NULL))) { cas_error = 0; continue; }
                char t[40];
                cas_work_text("When x =", "\x06" "0: dy/dx = \x06" "1 = \x06" "2", (cx[]){ v[i], cas_subst_raw(D, S_X, v[i]), m }, 3);
                if(cas_tangent_lines(m, v[i], Y0, ln) < 1 || cas_error) { cas_error = 0; continue; }
                cas_work("", ln[0]);
                take();
                S->value(i ? "Point " : lab("Point "), c_list((cx[]){ v[i], Y0 }, 2));
                snprintf(t, sizeof t, "Gradient=");
                S->value(t, m);
                value0("Tangent: ", c_is(m, 0) ? ln[0] : ln[1]);
            }
            return true;
        }
        X0 = v[0];
        take();
        S->value(lab("x="), X0);
        part++;
    }
    else X0 = parse_num(a[1], 1, &ok);
    if(!ok) return false;
    cx m = simp_sub(D, S_X, X0), y = simp_sub(F, S_X, X0);
    double mv = cas_eval(m, NULL), yv = cas_eval(y, NULL);
    if(cas_error || !isfinite(mv) || !isfinite(yv)) return no_gradient(F, D, S_X, X0);
    head("Gradient and point");
    cas_work_text("When x =", "\x06" "0: dy/dx = \x06" "1 = \x06" "2", (cx[]){ X0, cas_subst_raw(D, S_X, X0), m }, 3);
    cas_work_text("", "y = \x06" "0 = \x06" "1", (cx[]){ cas_subst_raw(F, S_X, X0), y }, 2);
    take();
    val_l("Gradient=", m);
    S->value("Point ", c_list((cx[]){ X0, y }, 2));
    part++;
    cx ln[4];
    int n = cas_tangent_lines(m, X0, y, ln);
    if(n < 2 || cas_error) return fail("Math ERROR", NULL, -1);
    head("Tangent: y-y" "\xe5\xd1" "=m(x-x" "\xe5\xd1" ")");
    if(c_is(m, 0)) { cas_work("Gradient 0: the tangent is flat", 0); cas_work("", ln[0]); }
    else { cas_work("", ln[0]); cas_work("", ln[1]); }
    cx tw = c_is(m, 0) ? 0 : whole_form(ln[1]);
    if(tw) cas_work("", tw);
    take();
    value0(lab("Tangent: "), c_is(m, 0) ? ln[0] : ln[1]);
    { cx tl = c_is(m, 0) ? ln[0] : ln[1]; if(c_type(tl) == C_REL) carry("line", c_arg(tl, 1)); }    /* V1SOLVE2: Area Between's line */
    part++;
    head("Normal: gradient -1" DIV "m");
    if(c_is(m, 0)) {
        cas_work("Gradient 0: the normal is upright", 0);
        cas_work("", ln[1]);
        take();
        val_l("Normal: ", ln[1]);
        return true;
    }
    cx k = cas_simplify(c_neg(c_div(c_int(1), m)));
    cas_work_text("Gradient", "-\x01" "1\x02\x06" "0\x03 = \x06" "1", (cx[]){ m, k }, 2);
    cas_work("", ln[2]);
    cas_work("", ln[3]);
    cx nw = whole_form(ln[3]);
    if(nw) cas_work("", nw);
    take();
    val_l("Normal: ", ln[3]);
    if(nw) S->value("", nw);
    int w0 = cas_work_n();
    if(axes_triangle("Tangent", m, X0, y) | axes_triangle("Normal", k, X0, y)) {
        if(cas_work_n() > w0) { part++; head("Triangle with the axes"); take(); }
    }
    return true;
}

/* the real roots in a solve's answer list, in order (at most max); how many */
int real_roots(cx r, double *x, cx *v, int max)
{
    int n = 0;
    int m = r && c_type(r) == C_LIST ? c_n(r) : r ? 1 : 0;
    for(int i = 0; i < m && n < max; i++) {
        cx e = c_type(r) == C_LIST ? c_arg(r, i) : r;
        if(c_type(e) == C_REL) e = c_arg(e, 1);
        double d = cas_eval(e, NULL);
        if(!isfinite(d) || !c_free_of(e, S_I)) continue;
        int j = n;
        while(j > 0 && x[j - 1] > d) { x[j] = x[j - 1]; v[j] = v[j - 1]; j--; }
        x[j] = d; v[j] = e; n++;
    }
    return n;
}

/* Area between a curve and the x-axis or a line: where they meet (when no ends are given), then the
   area's integral (Equation > Area's engine, cas_area_region, and its Working) */
static bool t_area(A, uint8_t const *ch)
{
    bool line_y = ch[1] == 1;
    if(ev_angle != ANGLE_RAD && (strstr(a[0], "sin(") || strstr(a[0], "cos(") || strstr(a[0], "tan("))) {      /* V110MATHS2: an integral of sin x is in radians, so where it meets the axis is too (the caller sets it back) */
        ev_angle = ANGLE_RAD;
        cas_angle_unit = 0;
        line("x is in radians", false);
    }
    if(line_y && !a[2][0]) return fail("Missing Value", "Fill in Line y=", 2);
    if(!a[3][0] != !a[4][0]) return fail("Missing Value", "Fill in both From and To, or neither", a[3][0] ? 4 : 3);
    char lo[200], hi[200];
    snprintf(lo, sizeof lo, "%s", a[3]);
    snprintf(hi, sizeof hi, "%s", a[4]);
    if(!a[3][0]) {
        char c[500];
        snprintf(c, sizeof c, "solve(%s=%s)", a[0], line_y ? a[2] : "0");
        if(!cmd(c, 0)) return false;
        double x[8];
        cx v[8];
        int n = real_roots(cas_last, x, v, 8);
        if(n < 2) { cmd_free(); return fail("Math ERROR", n ? "They meet once: fill in From and To" : "They never meet: fill in From and To", 3); }
        head(line_y ? "Where they meet: curve = line" : "Where it meets the x-axis: y=0");
        put_rows(0, cmd_n);
        bool low = cas_show_lower;
        cas_show_lower = true;
        cas_show_paren = true;
        expr_t *e0 = m2_new(NULL, 0, false), *e1 = m2_new(NULL, 0, false);
        bool (*ix)(void) = cas_index_on;
        cas_index_on = NULL;                /* V101INDEX: text read back below (parse): always Standard */
        if(e0 && e1) { cas_show(v[0], e0); cas_show(v[n - 1], e1);     /* (more than twice: the region is from the first to the last, in pieces) */ m2_to_ascii(e0, lo, sizeof lo); m2_to_ascii(e1, hi, sizeof hi); }
        cas_index_on = ix;
        m2_free(e0); m2_free(e1);
        cas_show_paren = false;
        cas_show_lower = low;
        val_l("x=", c_list(v, n));
        cmd_free();
        part++;
    }
    if(!cas_ready()) return false;
    bool ok = true;
    cx f = parse(a[0], 0, &ok), g = line_y ? parse(a[2], 2, &ok) : 0, L = parse(lo, 3, &ok), H = parse(hi, 4, &ok);
    if(!ok) return false;
    cas_area_wanted = true;
    cx r = cas_area_region(f, S_X, L, H, line_y ? 1 : 0, g);
    cas_area_wanted = false;
    if(!r || cas_error) return fail("Math ERROR", cas_area_why ? cas_area_why : "No exact integral found", -1);
    head("Area: integrate");
    take();
    val_l("Area=", r);
    return true;
}

/* a list of roots as an answer row: x = 30, 150 (degrees as the unit says) */
static void roots_row(char const *l, char const *x, cx r)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    cursor_t c = { e, 0 };
    m2_insert_string(&c, l);                    /* (text rows: a list of roots has no decimal of its own) */
    m2_insert_string(&c, x);
    m2_insert_string(&c, "=");
    int m = c_type(r) == C_LIST ? c_n(r) : 1;
    bool low = cas_show_lower;
    cas_show_lower = true;
    for(int i = 0; i < m; i++) {
        expr_t *v = m2_new(NULL, 0, false);
        if(!v) break;
        cas_show(c_type(r) == C_LIST ? c_arg(r, i) : r, v);
        char t1[120], t2[60];
        m2_to_linear(e, t1, sizeof t1);
        m2_to_linear(v, t2, sizeof t2);
        if(i && strlen(t1) + strlen(t2) + 2 > 18) {   /* a new row when the next would not fit: every root in view */
            m2_insert_string(&c, ",");
            S->shown(NULL, e);
            e = m2_new(NULL, 0, false);
            if(!e) { m2_free(v); return; }
            c = (cursor_t){ e, 0 };
        }
        else if(i) m2_insert_string(&c, ", ");
        m2_insert_expr(&c, v);
        if(ev_angle == ANGLE_DEG && cas_angle_unit == 1) m2_insert_string(&c, "\x9c");
        m2_free(v);
    }
    cas_show_lower = low;
    if(!m) m2_insert_string(&c, " none in the range");
    S->shown(NULL, e);
}

/* 0 to 360 with Angle on Radian, or 0 to 2pi on Degree: the roots are right for the setting, not for the question.
   A model such as 5sin(pi x/180) or 3sin(30x) says its own unit */
static void range_unit(A)
{
    double m = 0;
    bool rad = ev_angle == ANGLE_RAD, two = false;          /* two: a number of two digits */
    for(int i = 0; i < 3; i++) if(strstr(a[i], "pi")) return;           /* (the form itself goes to radians for 2pi) */
    for(int i = 1; i < 3; i++) {
        cx e = cas_parse(a[i]);
        if(e && !cas_error) m = fmax(m, fabs(cas_eval(e, NULL)));
        cas_error = 0;
    }
    for(char const *p = a[0]; *p; p++) two |= isdigit((uint8_t)*p) && isdigit((uint8_t)p[1]);
    if(rad ? m < 45 : ev_angle != ANGLE_DEG || m > 6.3 || two) return;
    line(rad ? "Worked in radians, not degrees" : "Worked in degrees, not radians", true);
    line(rad ? "For a range in degrees: Settings > Angle > Degree" : "For a range in radians: Settings > Angle > Radian", false);
    answer_text(rad ? "Worked in radians" : "Worked in degrees");
}
/* A trig equation in a range: (a) "show that it can be written as" when asked, (b) every root */
static bool t_trig(A)
{
    char c[700];
    char const *x = strstr(a[0], "theta") ? "theta" : "x";
    if(a[3][0]) {
        snprintf(c, sizeof c, "showthat(%s,%s)", a[0], a[3]);
        if(!cmd(c, 3)) return false;
        head("Show that");
        put_rows(0, cmd_n);
        work_answer("");
        put_answer(lab(""), NULL, 0);
        cmd_free();
        part++;
    }
    snprintf(c, sizeof c, "trigsolve(%s,%s,%s,%s)", a[0], x, a[1], a[2]);
    if(!cmd(c, 0)) return false;
    head("Solve in the range");
    put_rows(0, cmd_n);
    if(cas_last) roots_row(lab(""), strcmp(x, "x") ? "\xe6\x47" : "x", cas_last);
    else put_answer(lab(""), NULL, 0);
    cmd_free();
    return true;
}

/* Partial fractions, then (b) integrate them or expand them */
/* V110MATHS3: "in the form p + ln q" (7357/3 Jun19 Q7b): 4ln(3/2)+7/6 as 7/6+ln(81/16); nothing when it is not whole
   numbers of ln(a number) and a fraction, or is one ln already */
static void one_ln(char const *ans)
{
    bool ok = true;
    cx e = cas_ready() ? parse(ans, -1, &ok) : 0, p = c_int(0);
    int64_t num = 1, den = 1;
    int nl = 0;
    bool pow = false;
    char const *s1 = strstr(ans, "ln(");            /* (one ln with no number in front, as the CAS wrote it: done) */
    if(!ok || !e || cas_error || !s1 || (!strstr(s1 + 1, "ln(") && (s1 == ans || s1[-1] == '+'))) { cas_error = 0; return; }
    e = cas_expand(e);
    for(int i = 0, n = c_type(e) == C_ADD ? c_n(e) : 1; i < n; i++) {
        cx t = c_type(e) == C_ADD ? c_arg(e, i) : e, k = c_int(1);
        if(c_type(t) == C_NUM) { p = c_add(p, t); continue; }
        if(c_type(t) == C_MUL && c_n(t) == 2) { k = c_arg(t, 0); t = c_arg(t, 1); }
        int64_t c, a, b;
        if(c_type(t) != C_FN || c_kind(t) != F_LN || !c_integer(k, &c) || c < -12 || c > 12) return;
        if(!c_integer(cas_top(c_arg(t, 0)), &a) || !c_integer(simp_div(cas_top(c_arg(t, 0)), c_arg(t, 0)), &b) || a < 1 || b < 1) return;
        pow |= c != 1;
        if(c < 0) { int64_t h = a; a = b; b = h; c = -c; }
        while(c-- > 0) { num *= a; den *= b; if(num > 1000000 || den > 1000000) return; }
        nl++;
    }
    if(!nl || cas_error || (nl == 1 && !pow)) { cas_error = 0; return; }
    if(c_type(p) != C_NUM) return;
    /* as text: the CAS would take the power out again */
    char w[120], pt[40] = "", lt[48], sn[24], sd[24];
    double pv = cas_eval(p, NULL);
    int64_t pn = 0, pd = 1;
    for(; pd < 10000 && fabs(pv * (double)pd - round(pv * (double)pd)) > 1e-9; pd++);
    if(pd == 10000) return;
    pn = (int64_t)llround(pv * (double)pd);
    snprintf(sn, sizeof sn, "%d", (int)num); snprintf(sd, sizeof sd, "%d", (int)den);
    if(den > 1) snprintf(lt, sizeof lt, "ln(\x01%s\x02%s\x03)", sn, sd); else snprintf(lt, sizeof lt, "ln(%s)", sn);
    cx pc = p;
    snprintf(w, sizeof w, "%s%s", pn ? "\x06" "0 + " : "", lt);
    cas_work_text("One ln (n ln a = ln a^n):", w, &pc, 1);
    take();
    if(pn && pd > 1) snprintf(pt, sizeof pt, "%s%d/%d+", pn < 0 ? "-" : "", (int)(pn < 0 ? -pn : pn), (int)pd);
    else if(pn) snprintf(pt, sizeof pt, "%d+", (int)pn);
    if(den > 1) snprintf(w, sizeof w, "=%sln(%s/%s)", pt, sn, sd); else snprintf(w, sizeof w, "=%sln(%s)", pt, sn);
    answer_text(w);
}
static bool t_pfrac(A, uint8_t const *ch)
{
    char c[700], p[400];
    snprintf(c, sizeof c, "partfrac(%s)", a[0]);
    if(!cmd(c, 0)) return false;
    head("Partial fractions");
    cas_work_reset();
    if(!pfrac_typed(a[0], cas_last, p, sizeof p)) {     /* EDXFIX2 */
        put_rows(0, cmd_n);
        cas_work_reset();
        pfrac_identity(a[0], cas_last);             /* V1SOLVE2 */
        work_answer("");
        put_answer(lab(""), p, sizeof p);
    }
    cmd_free();
    part++;
    if(ch[1] == 1) {
        if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both limits, or neither", a[2][0] ? 3 : 2);
        if(a[2][0]) snprintf(c, sizeof c, "integrate(%s,%s,%s)", p, a[2], a[3]);
        else snprintf(c, sizeof c, "integrate(%s)", p);
        if(!part_cmd("Integrate", c, a[2][0] ? "Integral=" : "", p, sizeof p, -1)) return false;
        if(a[2][0]) one_ln(p);
        return true;
    }
    if(ch[1] == 2) {
        double n = 3;
        if(a[4][0] && !value_of(a[4], &n, 4, "Terms: a whole number")) return false;
        if(!(n >= 1 && n <= 8 && n == floor(n))) return fail("Range ERROR", "Terms: a whole number 1 to 8", 4);
        snprintf(c, sizeof c, "binomial(%s,x,%d)", p, (int)n - 1);
        if(!cmd(c, -1)) return false;
        head("Binomial expansion");
        put_rows(0, cmd_n);
        if(!put_expansion(lab(""), false)) put_answer(lab(""), NULL, 0);
        cmd_free();
        return true;
    }
    return true;
}


/* V1SOLVE2: the identity the mark scheme gives marks for (AQA 7357/1 Nov20 Q9b): N ≡ A(x+2)² + B(x+1)(x+2) +
   C(x+1), then x = each root for the constant over the whole power, x = 0 for one more. From the answer's own
   terms; nothing when the answer is not numbers over powers of linear factors, or a constant found here differs */
static void pfrac_identity(char const *given, cx ans)
{
    if(!ans || cas_error) return;
    int nt = c_type(ans) == C_ADD ? c_n(ans) : 1;
    if(nt < 2 || nt > 6) return;
    cx cf[6], bs[6], db[6];
    int kp[6], mp[6], nb = 0, bi[6];
    for(int j = 0; j < nt; j++) {
        cx t = c_type(ans) == C_ADD ? c_arg(ans, j) : ans, c = c_int(1), q = t;
        if(c_type(t) == C_MUL && c_n(t) == 2 && (c_type(c_arg(t, 0)) == C_NUM)) { c = c_arg(t, 0); q = c_arg(t, 1); }
        else if(c_type(t) == C_MUL) return;
        int64_t k;
        if(c_type(q) != C_POW || !c_integer(c_arg(q, 1), &k) || k > -1 || k < -3) return;
        cx b = c_arg(q, 0);
        cx d = cas_diff(b, S_X);
        if(cas_error || !c_free_of(d, S_X) || c_is(d, 0) || c_type(b) != C_ADD) return;
        cf[j] = c; kp[j] = (int)-k;
        int i = 0;
        while(i < nb && !c_is(cas_simplify(c_sub(db[i], b)), 0)) i++;
        if(i == nb) { db[nb] = b; mp[nb] = 0; nb++; }
        bi[j] = i;
        if(kp[j] > mp[i]) mp[i] = kp[j];
        bs[j] = b;
    }
    bool ok = true;
    cx F = parse(given, 0, &ok);
    if(!ok) { e_title = NULL; return; }
    /* D: the bases to their powers; N = F D */
    cx D = c_int(1);
    for(int i = 0; i < nb; i++) D = c_mul(D, c_pow(db[i], c_int(mp[i])));
    cx N = cas_simplify(cas_expand(c_mul(F, D)));
    if(cas_error || !c_free_of(cas_simplify(cas_diff(cas_diff(cas_diff(cas_diff(N, S_X), S_X), S_X), S_X)), S_X)) { cas_error = 0; return; }
    /* each term's D/q, kept factorised as written: A(x+2)² */
    cx part[6], rhs = 0;
    for(int j = 0; j < nt; j++) {
        cx f[7];
        int nf = 0;
        f[nf++] = c_sym(j);                        /* A, B, C ... */
        for(int i = 0; i < nb; i++) {
            int p = mp[i] - (i == bi[j] ? kp[j] : 0);
            if(p == 1) f[nf++] = db[i];
            else if(p > 1) f[nf++] = c_raw(C_POW, (cx[]){ db[i], c_int(p) }, 2);
        }
        part[j] = nf == 1 ? f[0] : c_raw(C_MUL, f, nf);
        rhs = rhs ? c_add(rhs, part[j]) : part[j];
    }
    if(cas_error) { cas_error = 0; return; }
    int mark = cas_work_n();
    cas_work("Identity:", 0);
    cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ N, rhs }, 2);
    cx val[6] = { 0 };
    int left = -1, nleft = 0;
    for(int j = 0; j < nt; j++) {
        if(kp[j] != mp[bi[j]]) { left = j; nleft++; continue; }
        cx d = cas_diff(bs[j], S_X), r = cas_simplify(c_neg(c_div(cas_subst(bs[j], S_X, c_int(0)), d)));
        cx Nr = simp_sub(N, S_X, r);
        cx co = c_int(1);
        for(int i = 0; i < nb; i++) if(i != bi[j]) co = c_mul(co, c_pow(cas_subst(db[i], S_X, r), c_int(mp[i])));
        co = cas_simplify(co);
        if(cas_error || c_is(co, 0)) { cas_error = 0; cas_work_trim(mark); return; }
        val[j] = simp_div(Nr, co);
        cas_work_text("x =", "\x06" "0: \x06" "1 = \x06" "2, so \x06" "3 = \x06" "4", (cx[]){ r, Nr, c_mul(co, c_sym(j)), c_sym(j), val[j] }, 5);
    }
    if(nleft > 1) { cas_work_trim(mark); return; }
    if(nleft == 1) {
        int x0 = 0;
        for(; x0 < 4; x0++) { double dv = cas_eval(cas_subst(D, S_X, c_int(x0)), NULL); if(isfinite(dv) && fabs(dv) > 1e-12) break; }
        cx X0 = c_int(x0), sum = c_int(0), co = 0;
        for(int j = 0; j < nt; j++) {
            cx pj = simp_div(cas_subst(part[j], S_X, X0), c_sym(j));
            if(j == left) co = pj;
            else sum = c_add(sum, c_mul(pj, val[j]));
        }
        cx N0 = simp_sub(N, S_X, X0);
        sum = cas_simplify(sum);
        if(cas_error || !co || c_is(co, 0)) { cas_error = 0; cas_work_trim(mark); return; }
        val[left] = simp_div(c_sub(N0, sum), co);
        cas_work_text("x =", "\x06" "0: \x06" "1 = \x06" "2, so \x06" "3 = \x06" "4", (cx[]){ X0, N0, cas_subst(rhs, S_X, X0), c_sym(left), val[left] }, 5);
    }
    for(int j = 0; j < nt; j++) if(cas_error || !val[j] || !c_is(cas_simplify(c_sub(val[j], cf[j])), 0)) { cas_error = 0; cas_work_trim(mark); return; }
    /* shown with the letters in capitals (A, B, C), x as x */
    bool low = cas_show_lower;
    cas_show_lower = false;
    cas_render_work();
    cas_show_lower = low;
    for(int i = 0; i < cas_work_nrows; i++) xsi_row(cas_work_rows[i], false);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    cas_work_reset();
}

/* EDXFIX2: the same with the factors as they were typed. partfrac() turns 1-2x into 2x-1, so its constants are not the
   question's (9MA0/01 Oct21 Q9a: A/(5x+2)+B/(5x+2)^2+C/(1-2x), C=2 and not -2), and a constant that is 0 was never named
   ("show that A=0"). The form with its letters, the identity, x=each root, then the coefficients for what is left.
   Its lines and its answers; out: the answer for the next part. False (and nothing written): the factors are as the tool
   has them and no constant is 0, or it is not this shape */
static bool pfrac_typed(char const *given, cx ans, char *out, int size)
{
    enum { MB = 4, MT = 7 };
    static char const *const up[] = { "", "", SQ, "\xe5\xc3", "\xe5\xc4", "\xe5\xc5", "\xe5\xc6" };
    bool ok = true;
    if(!ans || cas_error) return false;
    cx F = parse(given, 0, &ok), b[MB], N = c_int(1);
    if(!ok) { e_title = NULL; return false; }
    int m[MB], at[MB], nb = 0, M = 0, nf = c_type(F) == C_MUL ? c_n(F) : 1;
    for(int i = 0; i < nf; i++) {
        cx w = c_type(F) == C_MUL ? c_arg(F, i) : F;
        int64_t k, p, q;
        if(c_type(w) != C_POW || !c_integer(c_arg(w, 1), &k) || k >= 0) { N = c_mul(N, w); continue; }
        cx d = cas_diff(c_arg(w, 0), S_X), d0 = cas_subst(c_arg(w, 0), S_X, c_int(0));
        if(cas_error || nb == MB || k < -3 || !c_rational(d, &p, &q) || !p || !c_rational(d0, &p, &q)) { cas_error = 0; return false; }
        b[nb] = c_arg(w, 0); m[nb++] = (int)-k; M += (int)-k;
    }
    cx cn[MT + 1];
    N = cas_expand(N);
    int dn = cas_poly(N, S_X, cn, MT), dq = dn - M, nq = dq >= 0 ? dq + 1 : 0, nt = nq + M;
    if(cas_error || nb < 1 || dn < 0 || dq > 1 || nt < 2 || nt > MT) { cas_error = 0; return false; }
    /* the factors in the order they were typed: where each one's brackets are */
    for(int i = 0; i < nb; i++) {
        char const *sl = strrchr(given, '/');
        at[i] = sl ? (int)(sl - given) : 0;             /* (a bare x: first) */
        for(char const *s = given; *s && c_type(b[i]) == C_ADD; s++) {
            if(*s != '(') continue;
            char t[120];
            int d = 0, l = 0;
            for(char const *r = s; *r && l < 119; r++) { t[l++] = *r; d += *r == '(' ? 1 : *r == ')' ? -1 : 0; if(!d) break; }
            t[l] = 0;
            if(d) continue;
            cx e = cas_parse(t);
            if(cas_error) { cas_error = 0; continue; }
            if(e && !c_cmp(e, b[i])) { at[i] = (int)(s - given); break; }
        }
    }
    for(int i = 1; i < nb; i++) for(int j = i; j && at[j] < at[j - 1]; j--) {
        cx t = b[j]; b[j] = b[j - 1]; b[j - 1] = t;
        int u = m[j]; m[j] = m[j - 1]; m[j - 1] = u;
        u = at[j]; at[j] = at[j - 1]; at[j - 1] = u;
    }
    /* the constants, from partfrac()'s answer (checked there): c/q^k with b = L q is c L^k/b^k; no term: 0 */
    cx val[MT];
    int bi[MT], pw[MT];
    for(int j = 0, i = 0, k = 1; j < nt; j++) {
        val[j] = c_int(0); bi[j] = -1; pw[j] = 0;
        if(j < nq) continue;
        bi[j] = i; pw[j] = k;
        if(++k > m[i]) { i++; k = 1; }
    }
    bool flip = false, zero = false;
    cx poly = c_int(0);
    int na = c_type(ans) == C_ADD ? c_n(ans) : 1;
    for(int j = 0; j < na; j++) {
        cx t = c_type(ans) == C_ADD ? c_arg(ans, j) : ans, c = c_int(1), q = t;
        int64_t k, u, v;
        if(cas_poly(t, S_X, cn, 1) >= 0) { poly = c_add(poly, t); continue; }
        if(c_type(t) == C_MUL) {
            q = 0;
            for(int i = 0; i < c_n(t); i++) { cx w = c_arg(t, i); if(c_type(w) == C_NUM) c = c_mul(c, w); else if(q) return false; else q = w; }
        }
        if(!q || c_type(q) != C_POW || !c_integer(c_arg(q, 1), &k) || k >= 0) return false;
        int i = 0;
        cx L = 0;
        for(; i < nb; i++) { L = simp_div(b[i], c_arg(q, 0)); if(!cas_error && c_rational(L, &u, &v)) break; }
        if(cas_error || i == nb || -k > m[i]) { cas_error = 0; return false; }
        if(!c_is(L, 1)) flip = true;
        for(int z = nq; z < nt; z++) if(bi[z] == i && pw[z] == -k) val[z] = cas_simplify(c_mul(c, c_powi(L, (int)-k)));
    }
    if(nq) {
        if(cas_poly(poly, S_X, cn, 1) > dq) return false;
        val[nq - 1] = cas_subst(poly, S_X, c_int(0));
        if(nq == 2) val[0] = cas_simplify(cas_diff(poly, S_X));
    }
    else if(!c_is(poly, 0)) return false;
    for(int j = 0; j < nt; j++) if(c_is(val[j], 0)) zero = true;
    if(cas_error || (!flip && !zero && !(nq && board()->edx))) { cas_error = 0; return false; }
    /* "A/(5x+2)+B/(5x+2)^2+C/(1-2x)", each one times the whole bottom, and the answer */
    cx part[MT], fr[MT], sum = c_int(0);
    char form_[100] = "", id[60] = "\x06" "0 = ";
    int nr = 0, l = 0, l2 = (int)strlen(id);
    for(int j = 0; j < nt; j++) {
        cx f[MB + 2];
        int n = 0;
        f[n++] = c_sym(j);
        if(nq == 2 && !j) f[n++] = c_sym(S_X);
        for(int i = 0; i < nb; i++) {
            int p = m[i] - (i == bi[j] ? pw[j] : 0);
            if(p == 1) f[n++] = b[i]; else if(p > 1) f[n++] = c_raw(C_POW, (cx[]){ b[i], c_int(p) }, 2);
        }
        part[j] = n == 1 ? f[0] : c_raw(C_MUL, f, n);
        if(j < nq) l += snprintf(form_ + l, sizeof form_ - l, "%s%c%s", j ? "+" : "", 'A' + j, nq == 2 && !j ? "x" : "");
        else {
            fr[nr] = pw[j] > 1 ? c_raw(C_POW, (cx[]){ b[bi[j]], c_int(pw[j]) }, 2) : b[bi[j]];
            l += snprintf(form_ + l, sizeof form_ - l, "%s\x01%c\x02\x06%d\x03", j ? "+" : "", 'A' + j, nr++);
        }
        l2 += snprintf(id + l2, sizeof id - l2, "%s\x06%d", j ? "+" : "", j + 1);
        sum = c_add(sum, c_mul(val[j], j < nq ? c_powi(c_sym(S_X), nq - 1 - j) : c_pow(b[bi[j]], c_int(-pw[j]))));
    }
    cx ref[MT + 1] = { N };
    for(int j = 0; j < nt; j++) ref[j + 1] = part[j];
    int e0 = cas_error;
    cas_work_reset();
    cas_work_text("Write it as", form_, fr, nr);
    cas_work_text("Multiply by the bottom:", id, ref, nt + 1);
    bool known[MT] = { false };
    for(int j = nq; j < nt; j++) {              /* x = the root: only the highest power's letter is left */
        if(pw[j] != m[bi[j]]) continue;
        cx B = b[bi[j]], r = cas_simplify(c_neg(c_div(cas_subst(B, S_X, c_int(0)), cas_diff(B, S_X)))), Nr = simp_sub(N, S_X, r), co = c_int(1);
        for(int i = 0; i < nb; i++) if(i != bi[j]) co = c_mul(co, c_pow(cas_subst(b[i], S_X, r), c_int(m[i])));
        co = cas_simplify(co);
        if(cas_error || c_is(co, 0) || c_cmp(simp_div(Nr, co), val[j])) { cas_error = e0; cas_work_reset(); return false; }
        cas_work_text("x =", "\x06" "0: \x06" "1 = \x06" "2, so \x06" "3 = \x06" "4", (cx[]){ r, Nr, c_mul(co, c_sym(j)), c_sym(j), val[j] }, 5);
        known[j] = true;
    }
    for(bool more = true; more; ) {             /* the rest from the coefficients of x^t, one new letter at a time */
        more = false;
        for(int t = dn > M - 1 ? dn : M - 1; t >= 0 && !more; t--) {
            cx c[MT + 1], rhs = c_int(0), co = 0;
            int un = -1, cnt = 0;
            for(int j = 0; j < nt; j++) {
                int d = cas_poly(cas_expand(c_div(part[j], c_sym(j))), S_X, c, MT);
                if(cas_error || d < 0) { cas_error = e0; cas_work_reset(); return false; }
                if(d < t || c_is(c[t], 0)) continue;
                if(known[j]) rhs = c_add(rhs, c_mul(c[t], val[j]));
                else { un = j; cnt++; co = c[t]; }
            }
            if(cnt != 1) continue;
            cx nt_ = cas_poly(N, S_X, c, MT) >= t ? c[t] : c_int(0);
            if(cas_error || c_cmp(simp_div(c_sub(nt_, rhs), co), val[un])) { cas_error = e0; cas_work_reset(); return false; }
            char h[40];
            if(t == 0) snprintf(h, sizeof h, "Numbers without x:"); else snprintf(h, sizeof h, "x%s terms:", up[t]);
            cas_work_text(h, "\x06" "0 = \x06" "1, so \x06" "2 = \x06" "3", (cx[]){ nt_, c_add(c_mul(co, c_sym(un)), rhs), c_sym(un), val[un] }, 4);
            known[un] = more = true;
        }
    }
    for(int j = 0; j < nt; j++) if(!known[j] || cas_error) { cas_error = e0; cas_work_reset(); return false; }
    if(!ascii_of(sum, out, size)) { cas_work_reset(); return false; }
    bool low = cas_show_lower, pos = cas_show_posfirst, rpos = cas_rows_posfirst;
    cas_show_lower = false;
    cas_show_posfirst = cas_rows_posfirst = true;       /* (1-2x, not -2x+1) */
    cas_render_work();
    for(int i = 0; i < cas_work_nrows; i++) xsi_row(cas_work_rows[i], false);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    /* the answers: the fraction split up, the form its letters come from, each letter */
    expr_t *e = m2_new(NULL, 0, false);
    if(e) { cas_show(sum, e); S->shown(lab(""), e); }
    bool named = zero || board()->edx;      /* (AQA: the letters only when one is 0) */
    e = named ? m2_new(NULL, 0, false) : NULL;
    if(e) { cas_work_text("", form_, fr, nr); cas_work_row_expr(cas_work_n() - 1, e); S->shown(NULL, e); }
    char abc[60] = "";
    for(int j = 0, k = 0; j < nt; j++) k += snprintf(abc + k, sizeof abc - k, "%s%c=\x06%d", j ? ", " : "", 'A' + j, j);
    e = named ? m2_new(NULL, 0, false) : NULL;
    if(e) { cas_work_text("", abc, val, nt); cas_work_row_expr(cas_work_n() - 1, e); S->shown(NULL, e); }
    cas_show_lower = low;
    cas_show_posfirst = pos;
    cas_rows_posfirst = rpos;
    cas_work_reset();
    for(int j = 0; j < nt; j++) {
        if(c_is(val[j], 0)) sy("%c=0: that fraction is not there", 'A' + j);
    }
    return true;
}

/* binomial()'s answer "(terms, validity)" as shown (ascending, as asked) in two rows: the terms (label l),
   "Valid for |x|<1/3"; the terms in the Working too. False: it is not that answer */
static bool put_expansion(char const *l, bool worked)
{
    expr_t *o = cmd_out;
    if(!o || o->n < 5 || o->it[0].kind != IT_CHAR || o->it[o->n - 1].kind != IT_CHAR) return false;
    int comma = -1, depth = 0;
    for(int i = 1; i < o->n - 1; i++) {
        if(o->it[i].kind != IT_CHAR) continue;
        int ch = o->it[i].code;
        if(ch == '(' || ch == '{' || ch == '[') depth++;
        else if(ch == ')' || ch == '}' || ch == ']') depth--;
        else if(ch == ',' && !depth) { if(comma >= 0) return false; comma = i; }
    }
    if(comma < 0) return false;
    int v0 = comma + 1;
    while(v0 < o->n - 1 && o->it[v0].kind == IT_CHAR && o->it[v0].code == ' ') v0++;
    expr_t *t = m2_copy_range(o, 1, comma), *v = m2_copy_range(o, v0, o->n - 1);
    if(!t || !v) { m2_free(t); m2_free(v); return false; }
    { cursor_t c = { t, t->n }; m2_insert_string(&c, "+..."); }
    expr_t *w = worked ? NULL : text_row("= ");         /* (worked: the Working has it) */
    if(w) { cursor_t c = { w, w->n }; m2_insert_expr(&c, t); xsi_row(w, false); }
    expr_t *r = worked ? NULL : text_row(l);
    if(worked) first_terms(l);
    if(r) { cursor_t c = { r, r->n }; m2_insert_expr(&c, t); S->shown(NULL, r); }
    r = text_row("Valid for ");
    if(r) { cursor_t c = { r, r->n }; m2_insert_expr(&c, v); S->shown(NULL, r); }
    m2_free(t);
    m2_free(v);
    m2_free(cmd_out);
    cmd_out = NULL;
    return true;
}
/* V200BINOM: the terms asked for (cas_binom_t) as answer rows, a new row between terms where one is too wide */
static void first_terms(char const *l)
{
    bool low = cas_show_lower, any = false;
    cas_show_lower = true;
    expr_t *r = text_row(l);
    int last = cas_binom_n - 1;
    while(last > 0 && c_is(cas_binom_t[last], 0)) last--;
    for(int i = 0; i <= last && r; i++) {
        cx t = cas_binom_t[i];
        if(c_is(t, 0) && last) continue;
        cx co = c_type(t) == C_MUL ? c_arg(t, 0) : t;
        bool ng = c_type(co) == C_NUM && c_float(co) < 0;
        expr_t *e = text_row(ng ? (any ? "-" : "\x87") : any ? "+" : ""), *n = r ? m2_copy(r, NULL, 0) : NULL;
        if(!e || !n) { m2_free(e); m2_free(n); break; }
        cursor_t c = { e, e->n };
        expr_t *v = m2_new(NULL, 0, false);
        if(v) { cas_show(ng ? c_neg(t) : t, v); m2_insert_expr(&c, v); }
        if(i == last && cas_binom_more) m2_insert_string(&c, "+...");
        m2_free(v);
        c = (cursor_t){ n, n->n };
        m2_insert_expr(&c, e);
        int w, u, d;
        m2_measure(n, &w, &u, &d);
        if(w > 352 && any) { S->shown(NULL, r); m2_free(n); r = e; }
        else { m2_free(r); m2_free(e); r = n; }
        any = true;
    }
    if(r) S->shown(NULL, r);
    cas_show_lower = low;
}

/* V110MATHS1: f as one bracket to a power, f0 (1+kx)^n (from its derivatives at 0): false when it is not */
static bool one_bracket(cx f, int s, cx *f0, cx *n, cx *k)
{
    cx X0 = c_int(0);
    int64_t p, q;
    *f0 = simp_sub(f, s, X0);
    cx d1 = cas_simplify(cas_diff(f, s)), d2 = cas_simplify(cas_diff(d1, s));
    if(cas_error || c_is(*f0, 0) || !isfinite(cas_eval(*f0, NULL))) { cas_error = 0; return false; }
    cx c1 = simp_div(cas_subst(d1, s, X0), *f0), c2 = simp_div(cas_subst(d2, s, X0), *f0);
    if(cas_error || c_is(c1, 0) || !c_rational(c1, &p, &q) || !c_rational(c2, &p, &q)) { cas_error = 0; return false; }
    cx t = cas_simplify(c_add(c_int(1), c_neg(c_div(c2, c_mul(c1, c1)))));
    if(cas_error || c_is(t, 0)) { cas_error = 0; return false; }
    *n = simp_div(c_int(1), t);
    *k = simp_div(c1, *n);
    if(cas_error || !c_rational(*n, &p, &q)) { cas_error = 0; return false; }
    for(int j = 1; j <= 3; j++) {               /* it is f0 (1+kx)^n (checked at three small x) */
        double x = 0.01 * j, fv = ev_at(f, s, x, -1, 0), gv = cas_eval(*f0, NULL) * pow(1 + cas_eval(*k, NULL) * x, cas_eval(*n, NULL));
        if(!isfinite(fv) || !isfinite(gv) || fabs(fv - gv) > 1e-9 * (1 + fabs(fv))) return false;
    }
    return true;
}
/* the power every x is in: 3 for (4-x\xe5\xc3)^(1/2), 1 for (1+x); 0: no x */
static int x_power(cx e)
{
    int64_t p;
    if(c_type(e) == C_SYM) return !c_free_of(e, S_X);
    if(c_type(e) == C_POW && c_type(c_arg(e, 0)) == C_SYM && c_integer(c_arg(e, 1), &p) && p > 0 && p < 13 && !c_free_of(c_arg(e, 0), S_X)) return (int)p;
    int g = 0;
    for(int i = 0; i < c_n(e); i++) {
        int h = x_power(c_arg(e, i));
        while(h) { int r = g % h; g = h; h = r; }
    }
    return g;
}
/* the sign of every term left out of the first terms of (1+k x^m)^n, for x from lo to hi: 0 when it changes */
static int rest_sign(double f0, double n, double k, int m, int terms, double lo, double hi)
{
    if(lo < 0 && hi > 0 && m % 2) return 0;
    double x = fabs(hi) > fabs(lo) ? hi : lo, c = f0;
    int s = 0;
    for(int j = 1; j < terms + 9; j++) {
        c *= (n - j + 1) / j * k * pow(x, m);
        if(j < terms) continue;
        if(c == 0) break;           /* (a whole power has ended) */
        if(s && s != (c > 0 ? 1 : -1)) return 0;
        s = c > 0 ? 1 : -1;
    }
    return s;
}
/* Binomial expansion: the terms and where it is valid, then an estimate at a small x, then its integral
   (AQA 7357/1 Jun18 Q6: 1/\x86(4+x), "hence" 1/\x86(4-x\xe5\xc3) and where it is valid, \xe6\xbb from 0 to 1, why not from -2) */
static char binom_ex[400];              /* EDXCALC: the expansion, for e_binom's integral of it */
static bool t_binom(A)
{
    double n = 4;
    /* V200AQAMATHS: "up to and including the term in x^2": x^2 typed as the question has it (2 typed for it gave two terms) */
    int upto = 0;
    if(a[1][0] == 'x' || a[1][0] == 'X') upto = !a[1][1] ? 1 : a[1][1] == '^' ? atoi(a[1] + 2 + (a[1][2] == '(')) : 0;
    if(upto) n = upto + 1;
    else if(a[1][0] && !value_of(a[1], &n, 1, "Terms: a number, or up to: x" SQ)) return false;
    if(!(n >= 1 && n <= 12 && n == floor(n))) return fail("Range ERROR", "Terms: a whole number 1 to 12", 1);
    if(!a[3][0] != !a[4][0]) return fail("Missing Value", "Fill in both limits, or neither", a[3][0] ? 4 : 3);
    char c[500], ex[400];
    double lim = NAN, F0 = NAN, N = NAN, K = NAN;       /* valid for |x|<lim; one bracket F0 (1+K x^m)^N */
    int m = 1;
    cx r = 0;
    ex[0] = 0;
    {   /* x only in one power: u in its place, as "hence" asks */
        bool ok = true;
        cx f = parse(a[0], 0, &ok), f0, nn, k;
        e_title = "Math ERROR"; e_why = NULL; e_field = -1;
        cas_error = 0;
        if(ok) m = x_power(f);
        if(m < 1) m = 1;
        cx U = c_sym(20), g = ok ? simp_sub(f, S_X, m > 1 ? c_pow(U, c_div(c_int(1), c_int(m))) : U) : 0;
        if(!ok || cas_error || (m > 1 && !one_bracket(g, 20, &f0, &nn, &k))) { cas_error = 0; m = 1; }
        else if(one_bracket(g, 20, &f0, &nn, &k)) { F0 = cas_eval(f0, NULL); N = cas_eval(nn, NULL); K = cas_eval(k, NULL); }
        if(m > 1 && upto) n = upto / m + 1;
        if(m > 1) {
            bool minus = K < 0;
            cx xm = c_powi(c_sym(S_X), m), ux = minus ? c_neg(xm) : xm;
            if(minus) g = simp_sub(g, 20, c_neg(U));
            expr_t *e = m2_new(NULL, 0, false);
            char gt[300] = "";
            bool (*ix)(void) = cas_index_on;
            cas_index_on = NULL;
            if(e) { cas_show(g, e); m2_to_ascii(e, gt, sizeof gt); m2_free(e); }
            cas_index_on = ix;
            head("Expand");
            cas_work_text("Let", "u = \x06" "0: \x06" "1", (cx[]){ ux, g }, 2);
            take();
            snprintf(c, sizeof c, "binomial(%s,U,%d)", gt, (int)n - 1);
            if(!cmd(c, 0)) return false;
            r = cas_last;
            if(!r || c_type(r) != C_LIST || c_n(r) != 2) { put_rows(0, cmd_n); return fail("Math ERROR", NULL, 0); }
            int vw = row_with("Valid", 0);
            put_rows(0, vw);
            cx Eu = c_arg(r, 0), vr = c_arg(r, 1);
            tree_row("= ", Eu, true, false);
            m2_free(cmd_out);
            cmd_out = NULL;
            /* back to x */
            cx Ex = cas_expand(cas_subst(Eu, 20, ux));
            cas_work_text("Put back", "u = \x06" "0:", (cx[]){ ux }, 1);
            take();
            tree_row("= ", Ex, true, false);
            tree_row(lab(""), Ex, true, true);
            if(c_type(vr) == C_REL) {
                cx h = c_arg(vr, 1), l = cas_simplify(c_pow(h, c_div(c_int(1), c_int(m))));
                lim = cas_eval(l, NULL);
                cx v = c_rel(c_kind(vr), c_fn(F_ABS, c_sym(S_X)), l);
                cas_work_text("Valid for", "\x06" "0, so \x06" "1", (cx[]){ c_rel(c_kind(vr), c_fn(F_ABS, ux), h), v }, 2);
                take();
                tree_row("Valid for ", v, false, true);
            }
            e = m2_new(NULL, 0, false);
            cas_index_on = NULL;
            bool low = cas_show_lower;
            cas_show_lower = true;
            if(e) { cas_show(Ex, e); m2_to_ascii(e, ex, sizeof ex); m2_free(e); }
            cas_show_lower = low;
            cas_index_on = ix;
            if(cas_error) return fail("Math ERROR", NULL, 0);
        }
    }
    if(m == 1) {
        for(int up = 0; up < 6; up++) {             /* EDXCALC: Terms counts the terms: 6x/(3+x)^2 has no constant */
            snprintf(c, sizeof c, "binomial(%s,x,%d)", a[0], (int)n + up - 1);
            if(!cmd(c, 0)) return false;
            cx e = cas_last && c_type(cas_last) == C_LIST && c_n(cas_last) ? c_arg(cas_last, 0) : cas_last;
            if(!board()->edx || !e || (c_type(e) == C_ADD ? c_n(e) : 1) >= (int)n) break;
        }
        head("Expand");
        int vw = row_with("Valid", 0);
        bool worked = row_with("with a =", 0) < cmd_n;
        put_rows(0, vw);
        r = cas_last;
        {
            bool ok = true;
            cx f = parse(a[0], 0, &ok);
            if(ok && c_type(f) == C_ADD) for(int i = 0; i < c_n(f); i++) {      /* (2+5x)^4-(2-5x)^4: each bracket (7357/2 Jun22 Q5b) */
                cx w = c_arg(f, i), W = cas_expand(w);
                if(!cas_error && c_cmp(w, W)) cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ w, W }, 2);
                cas_error = 0;
            }
            if(ok) take();
            e_title = NULL;
        }
        put_rows(vw, cmd_n);
        if(r && c_type(r) == C_LIST && c_n(r) == 2) {
            bool low = cas_show_lower;
            cas_show_lower = true;
            expr_t *e = m2_new(NULL, 0, false);
            bool (*ix)(void) = cas_index_on;
            cas_index_on = NULL;                /* V101INDEX: ex is read back below (parse): always Standard */
            if(e) { cas_show(c_arg(r, 0), e); m2_to_ascii(e, ex, sizeof ex); m2_free(e); }
            cas_index_on = ix;
            cas_show_lower = low;
            cx vr = c_arg(r, 1);
            if(c_type(vr) == C_REL) {           /* |x| at x = 1 over it: the limit */
                double l = ev_at(c_arg(vr, 0), S_X, 1, -1, 0), h = cas_eval(c_arg(vr, 1), NULL);
                if(isfinite(l) && isfinite(h) && l > 0) lim = h / l;
            }
            work_answer("");
            put_expansion(lab(""), worked);
        }
        else if(worked && cas_binom_n) { first_terms(lab("")); if(cmd_out) m2_to_ascii(cmd_out, ex, sizeof ex); }
        else put_answer(lab(""), ex, sizeof ex);
    }
    cmd_free();
    next_part();
    /* V110MATHS3: "hence" with the terms the question gives (7357/3 Jun25 Q6b: 27.47936 from four terms), not every one: the
       estimate, and the integral too */
    bool cut = false;
    if(a[2][0] || a[3][0] || a[5][0]) {
        if(!cas_ready()) return false;
        bool ok = true;
        cx E = parse(ex, 0, &ok);
        if(!ok) return false;
        cx pc[40];
        int deg = (int)n * m < 36 ? cas_poly(E, S_X, pc, 36) : -1, top = (int)n * m;
        if(board()->edx) {                          /* (there Terms counts the terms: 6x/(3+x)^2's first 3 go up to x^3) */
            int k = 0;
            for(top = 0; top <= deg && k < (int)n; top++) k += !c_is(pc[top], 0);
        }
        cut = (deg >= top || (cas_binom_first && !strncmp(c, "binomial(", 9))) && !cas_error;        /* (CRITCALCFIX: binomial( cut it already) */
        if(cut) {
            E = c_int(0);
            for(int i = 0; i < top; i++) if(!c_is(pc[i], 0)) E = c_add(E, c_mul(pc[i], c_powi(c_sym(S_X), i)));
            expr_t *e = m2_new(NULL, 0, false);
            bool (*ix)(void) = cas_index_on, low = cas_show_lower;
            cas_index_on = NULL;
            cas_show_lower = true;
            if(e) { cas_show(E, e); m2_to_ascii(e, ex, sizeof ex); m2_free(e); }
            cas_show_lower = low;
            cas_index_on = ix;
        }
        cas_error = 0;
    }
    snprintf(binom_ex, sizeof binom_ex, "%s", ex);
    if(a[2][0]) {
        if(!cas_ready()) return false;
        bool ok = true;
        cx E = parse(ex, 0, &ok), X0 = parse_num(a[2], 2, &ok), B = parse(a[0], 0, &ok);
        if(!ok) return false;
        double xv = cas_eval(X0, NULL);
        if(!isnan(lim) && !(fabs(xv) <= lim)) return fail("Math ERROR", "Not valid at this x: no estimate", 2);
        cx v = simp_sub(E, S_X, X0), w = simp_sub(B, S_X, X0);
        if(cas_error) return fail("Math ERROR", NULL, 2);
        char et[60];
        if(cut) snprintf(et, sizeof et, "Estimate: x in the first %d terms", (int)n); else snprintf(et, sizeof et, "Estimate: put x in");
        head(et);
        cas_work_text("x =", "\x06" "0: \x06" "1", (cx[]){ X0, cas_subst_raw(E, S_X, X0) }, 2);
        cas_work_text("", "= \x06" "0", (cx[]){ c_flt(cas_eval(v, NULL)) }, 1);
        cas_work_text("Exact:", "\x06" "0 = \x06" "1", (cx[]){ cas_subst_raw(B, S_X, X0), c_flt(cas_eval(w, NULL)) }, 2);
        /* EDXALG: too big or too small, with no decimals (9MA0/02 Jun22 Q7b): (a+bx)^p with p<1 and bx/a<0 has every
           term after the first of one sign, p's sign turned round */
        int64_t pn, pd;
        if(board()->edx && c_type(B) == C_POW && c_rational(c_arg(B, 1), &pn, &pd) && pn < pd && pn != 0) {
            cx L = c_arg(B, 0), c0 = simp_sub(L, S_X, c_int(0)), c1 = cas_simplify(cas_diff(L, S_X));
            double z = cas_eval(c1, NULL) * xv / cas_eval(c0, NULL);
            if(!cas_error && c_free_of(c1, S_X) && z < 0 && z > -1 && cas_eval(c0, NULL) > 0) {
                cas_work_text("", pn > 0 ? "Every term after the first is negative here, the ones left out too:" : "Every term is positive here, the ones left out too:", NULL, 0);
                cas_work_text("", pn > 0 ? "so the estimate is too big (an overestimate)" : "so the estimate is too small (an underestimate)", NULL, 0);
            }
            cas_error = 0;
        }
        /* EDXFIX5: \x865/2 is estimated, \x865 asked (9MA0/01 Oct20 Q1b) */
        cx root = 0;
        int64_t in = 0;
        if(board()->edx && c_type(w) == C_MUL && c_n(w) == 2 && c_type(c_arg(w, 0)) == C_NUM && c_type(c_arg(w, 1)) == C_POW && c_integer(c_arg(c_arg(w, 1), 0), &in)) {
            root = c_flt(cas_eval(v, NULL) / cas_eval(c_arg(w, 0), NULL));
            cas_work_text("So", "\x06" "0 = \x06" "1, so \x06" "2 is about \x06" "3", (cx[]){ cas_subst_raw(B, S_X, X0), w, c_arg(w, 1), root }, 4);
        }
        take();
        val_l("Estimate=", c_flt(cas_eval(v, NULL)));
        if(root) {
            snprintf(et, sizeof et, c_is(c_sub(c_arg(c_arg(w, 1), 1), c_rat(1, 2)), 0) ? "so \x86%d is about " : "so the root is about ", (int)in);
            S->value(et, root);
        }
        next_part();
    }
    if(!a[3][0]) return true;
    if(!cas_ready()) return false;
    bool ok = true;
    cx Lo = parse_num(a[3], 3, &ok), Hi = parse_num(a[4], 4, &ok);
    if(!ok) return false;
    double lo = cas_eval(Lo, NULL), hi = cas_eval(Hi, NULL);
    if(!isfinite(lo) || !isfinite(hi)) return fail("Syntax ERROR", "A number", isfinite(lo) ? 4 : 3);
    if(!isnan(lim) && !(fabs(lo) <= lim && fabs(hi) <= lim)) {
        char ls[40], xs[40];
        double x = fabs(lo) > lim ? lo : hi;
        nb(lim, 4, ls);
        nb(x, 6, xs);
        head("The integral's limits: is it valid?");
        sy("The expansion is valid for |x|<%s only", ls);
        sy("x=%s is outside that: |%s|>%s", xs, xs, ls);
        line("So the expansion can't be used for this integral", false);
        an("Not valid: |%s|>%s", xs, ls);
        return true;
    }
    snprintf(c, sizeof c, "integrate(%s,%s,%s)", ex, a[3], a[4]);
    if(!cmd(c, 3)) return false;
    char it[60];
    snprintf(it, sizeof it, "Integrate the first %d terms", (int)n);
    head(cut ? it : "Integrate the expansion, term by term");
    put_rows(0, cmd_n);
    double v = cas_last ? cas_eval(cas_last, NULL) : NAN;
    if(!isfinite(v)) return fail("Math ERROR", NULL, 3);
    cas_work_text("", "= \x06" "0 = \x06" "1", (cx[]){ cas_last, c_flt(v) }, 2);
    take();
    val_l("Integral" "\xe6\xb1", c_flt(v));
    int s = isnan(N) ? 0 : rest_sign(F0, N, K, m, (int)n, lo, hi);
    if(s && hi > lo) {
        line(s > 0 ? "Every term left out is positive," : "Every term left out is negative,", false);
        line(s > 0 ? "so this is an underestimate" : "so this is an overestimate", false);
        answer_text(s > 0 ? "An underestimate" : "An overestimate");
    }
    return true;
}

/* V200BINOM: one coefficient of (3+kx)(1-5x)\xe5\xc7, and the letter in it when the coefficient is given (binterm) */
static bool t_coef(A)
{
    char c[640], f[420];
    if(a[1][0]) snprintf(f, sizeof f, "(%s)*(%s)", a[1], a[0]); else snprintf(f, sizeof f, "%s", a[0]);
    snprintf(c, sizeof c, a[3][0] ? "binterm(%s,%s,%s)" : "binterm(%s,%s)", f, a[2], a[3]);
    if(!cmd(c, 0)) return false;
    head(a[3][0] ? "Coefficient given: find the letter" : "The coefficient");
    put_rows(0, cmd_n);
    cx r = cas_last;
    if(!r) return fail("Math ERROR", NULL, 0);
    if(a[3][0]) {
        int n = c_type(r) == C_LIST ? c_n(r) : 1;
        for(int i = 0; i < n; i++) S->value(i ? "or " : "", c_type(r) == C_LIST ? c_arg(r, i) : r);
        return true;
    }
    cx co = cas_simplify(cas_subst(r, S_X, c_int(1)));
    if(cas_error) return fail("Math ERROR", NULL, 0);
    S->value("Coefficient=", co);
    S->value("Term=", r);
    return true;
}

/* Integration by parts or by substitution (Calculate > TOOLS > Integration Methods' commands) */
static bool t_int(A, bool sub)
{
    if(!a[3][0] != !a[4][0]) return fail("Missing Value", "Fill in both limits, or neither", a[3][0] ? 4 : 3);
    if(sub && !a[1][0]) return fail("Missing Value", "Fill in u=", 1);
    char u[300] = "", c[800];
    if(a[1][0]) snprintf(u, sizeof u, strchr(a[1], '=') ? ",%s" : sub ? ",U=(%s)" : ",%s", a[1]);
    if(a[3][0]) snprintf(c, sizeof c, "%s(%s%s,%s,%s)", sub ? "intsub" : "intparts", a[0], u, a[3], a[4]);
    else snprintf(c, sizeof c, "%s(%s%s)", sub ? "intsub" : "intparts", a[0], u);
    char p[400];
    if(!part_cmd(sub ? "Integrate by substitution" : "Integrate by parts", c, "", p, sizeof p, 0)) return false;
    if(a[3][0]) one_ln(p);                      /* EDXFIX5: "in the form ln a": 2ln(7/6) and ln(49/36) */
    return true;
}

/* A root: (a) a sign change shows it is there, (b) Newton-Raphson or x = g(x) from the start given */
static bool t_root(A, uint8_t const *ch)
{
    char c[600];
    if(!a[0][0] && (a[1][0] || ch[3] != 1)) return fail("Missing Value", "Fill in f(x)", 0);     /* V110MATHS1: an iteration needs only g(x) */
    if(!a[1][0] != !a[2][0]) return fail("Missing Value", "Fill in both From and To, or neither", a[1][0] ? 2 : 1);
    if(!a[1][0] && !a[6][0]) return fail("Missing Value", "Fill in From and To, or Start", 1);
    if(a[1][0]) {
        snprintf(c, sizeof c, "signchange(%s,%s,%s)", a[0], a[1], a[2]);
        if(!part_cmd("Show a root lies between", c, "", NULL, 0, 0)) return false;
    }
    if(!a[6][0]) return true;
    bool iter = ch[3] == 1;
    if(iter && !a[4][0]) return fail("Missing Value", "Fill in g(x)", 4);
    double n = 4;
    if(a[7][0] && !value_of(a[7], &n, 7, "Steps: a whole number")) return false;
    if(!(n >= 1 && n <= 20 && n == floor(n))) return fail("Range ERROR", "Steps: a whole number 1 to 20", 7);
    snprintf(c, sizeof c, "%s(%s,%s,%d)", iter ? "fixedpt" : "newton", iter ? a[4] : a[0], a[6], (int)n);
    cas_iter_first = ch[5];
    bool ok = cmd(c, iter ? 4 : 0);
    cas_iter_first = 1;
    if(!ok) return false;
    head(iter ? "Iterate x=g(x)" : "Newton-Raphson");
    put_rows(0, cmd_n);
    cx r = cas_last;
    if(r && c_type(r) == C_LIST && c_n(r) > 1) {
        char l[24];
        int k = c_n(r) - 1 + (ch[5] ? 1 : 0);       /* the last value's number: x0 or x1 first */
        snprintf(l, sizeof l, "x\xe7%d=", k);
        if(k > 9) snprintf(l, sizeof l, "x\xe7%d\xe7%d=", k / 10, k % 10);
        double dv = cas_eval(c_arg(r, c_n(r) - 1), NULL);
        if(xs_acc && isfinite(dv)) { acc_line(l, dv, ""); ans_num(l, dv, ""); }     /* V1SOLVE2: "to 5 decimal places" */
        else val_l(l, c_arg(r, c_n(r) - 1));
    }
    else if(r && c_type(r) == C_LIST && c_n(r) == 1) answer_p(iter ? "It fails here" : "It fails here: f'(x)=0");      /* V110MATHS2: no next value (the line above says why) */
    else put_answer(lab(""), NULL, 0);
    cmd_free();
    return true;
}

/* Vectors from points A, B (and C): AB and |AB|; with C, AC, the angle at A and the triangle's area */
static bool vec_of(A, int h, char *out, int size, bool three)
{
    if(three) snprintf(out, size, "(%s,%s,%s)", a[h + 1], a[h + 2], a[h + 3][0] ? a[h + 3] : "0");
    else snprintf(out, size, "(%s,%s)", a[h + 1], a[h + 2]);
    return true;
}
static bool t_vect(A)
{
    for(int h = 0; h < 8; h += 4)
        for(int i = 1; i <= 2; i++) if(!a[h + i][0]) return fail("Missing Value", h ? "Fill in B's x and y" : "Fill in A's x and y", h + i);
    bool C = a[9][0] || a[10][0] || a[11][0];
    if(C && (!a[9][0] || !a[10][0])) return fail("Missing Value", "Fill in C's x and y, or none", a[9][0] ? 10 : 9);
    bool three = a[3][0] || a[7][0] || a[11][0];
    char P[3][200], c[700];
    for(int k = 0; k < 3; k++) vec_of(a, 4 * k, P[k], sizeof P[k], three);
    snprintf(c, sizeof c, "vmag(%s,%s)", P[0], P[1]);
    if(!part_cmd("AB and its length |AB|", c, "|AB|=", NULL, 0, 1)) return false;
    if(!C) return true;
    snprintf(c, sizeof c, "vmag(%s,%s)", P[0], P[2]);
    vmag_names = "AC";
    if(!part_cmd("AC and its length |AC|", c, "|AC|=", NULL, 0, 9)) { vmag_names = NULL; return false; }
    snprintf(c, sizeof c, "vmag(%s,%s)", P[1], P[2]);
    vmag_names = "BC";
    bool okb = part_cmd("BC and its length |BC|", c, "|BC|=", NULL, 0, 9);
    vmag_names = NULL;
    if(!okb) return false;
    for(int i = 1; i < 12; i++) if(ev_letters(a[i])) return true;     /* (letters.h: the lengths carry a letter, the triangle's kind can't) */
    double v[3][3] = { { 0 } };
    for(int k = 0; k < 3; k++)
        for(int i = 0; i < (three ? 3 : 2); i++)
            if(a[4 * k + 1 + i][0] && !value_of(a[4 * k + 1 + i], &v[k][i], 4 * k + 1 + i, "A number")) return false;
    /* the triangle by its sides (AQA 7357/2 Jun25 Q17b: "show that ABC is scalene"), from the squared lengths */
    {
        double s2[3] = { 0 };                       /* AB², AC², BC² */
        for(int i = 0; i < 3; i++) {
            s2[0] += (v[1][i] - v[0][i]) * (v[1][i] - v[0][i]);
            s2[1] += (v[2][i] - v[0][i]) * (v[2][i] - v[0][i]);
            s2[2] += (v[2][i] - v[1][i]) * (v[2][i] - v[1][i]);
        }
        if(s2[0] < 1e-12 || s2[1] < 1e-12 || s2[2] < 1e-12) return fail("Math ERROR", "Two of the points are the same", -1);
        double dot = (s2[0] + s2[1] - s2[2]) / 2;
        if(s2[0] * s2[1] - dot * dot < 1e-9 * s2[0] * s2[1]) {
            cx k = parse(gn(dot / s2[0], 10), -1, &(bool){ true });
            head("Is it a triangle?");
            cas_work_text("", "AC = \x06" "0 AB: parallel, and both from A", &k, 1);
            cas_work("so A, B and C are in a straight line", 0);
            take();
            answer_p("A, B, C are in a straight line");
            return true;
        }
        int same = 0;
        for(int i = 0; i < 3; i++) same += fabs(s2[i] - s2[(i + 1) % 3]) < 1e-9 * (s2[i] + s2[(i + 1) % 3]);
        char const *kind = same == 3 ? "equilateral" : same ? "isosceles" : "scalene";
        char t[80];
        head("The triangle by its sides");
        line(same == 3 ? "All three sides the same length" : same ? "Two sides the same length" : "All three sides different lengths", false);
        sy("So triangle ABC is %s", kind);
        snprintf(t, sizeof t, "(%c) ABC is %s", part, kind);
        answer_text(t);
        /* V110MATHS1: a right angle by Pythagoras, and the diameter it means (AQA 7357/1 Jun18 Q7) */
        for(int i = 0; i < 3; i++) {
            static char const *const nm[3] = { "AB", "AC", "BC" }, *const at[3] = { "ACB", "ABC", "BAC" };
            int p = i == 0 ? 1 : 0, q = i == 2 ? 1 : 2;
            if(fabs(s2[p] + s2[q] - s2[i]) > 1e-9 * s2[i]) continue;
            sy("%s" SQ "+%s" SQ "=%H+%H=%H=%s" SQ, nm[p], nm[q], s2[p], s2[q], s2[i], nm[i]);
            sy("So angle %s=90" DEG " (Pythagoras)", at[i]);
            snprintf(t, sizeof t, "Angle %s=90" DEG, at[i]); answer_text(t);
            if(!three) {
                sy("The angle in a semicircle is 90" DEG ": %s is a", nm[i]);
                line("diameter of the circle through A, B and C", false);
                snprintf(t, sizeof t, "%s is a diameter of circle ABC", nm[i]); answer_text(t);
            }
        }
        part++;
    }
    /* the angle at A between AB and AC */
    char u[3][32], w[3][32], ab[120], ac[120];
    for(int i = 0; i < 3; i++) { nb(v[1][i] - v[0][i], 10, u[i]); nb(v[2][i] - v[0][i], 10, w[i]); }
    for(int i = 0; i < 3; i++) { for(char *p = u[i]; *p; p++) if(*p == '\x87') *p = '-'; for(char *p = w[i]; *p; p++) if(*p == '\x87') *p = '-'; }
    if(three) { snprintf(ab, sizeof ab, "(%s,%s,%s)", u[0], u[1], u[2]); snprintf(ac, sizeof ac, "(%s,%s,%s)", w[0], w[1], w[2]); }
    else { snprintf(ab, sizeof ab, "(%s,%s)", u[0], u[1]); snprintf(ac, sizeof ac, "(%s,%s)", w[0], w[1]); }
    int ang = ev_angle;
    ev_angle = ANGLE_DEG;
    snprintf(c, sizeof c, "vangle(%s,%s)", ab, ac);
    cas_vangle_corner = true;
    bool ok = part_cmd("Angle BAC: cos" "\xe6\x47" "=AB.AC" DIV "(|AB||AC|)", c, "Angle BAC=", NULL, 0, -1);
    cas_vangle_corner = false;
    ev_angle = ang;
    if(!ok) return false;
    snprintf(c, sizeof c, "vtri(%s,%s,%s)", three ? P[0] : P[0], P[1], P[2]);
    if(!three) {                                    /* vtri works in 3D: z = 0 */
        char Q[3][200];
        for(int k = 0; k < 3; k++) vec_of(a, 4 * k, Q[k], sizeof Q[k], true);
        snprintf(c, sizeof c, "vtri(%s,%s,%s)", Q[0], Q[1], Q[2]);
    }
    return part_cmd("Area of triangle ABC", c, "Area=", NULL, 0, -1);
}

/* V1SOLVE2: a decimal answer: exact-and-decimal as before, or to the accuracy asked */
static void dec_answer(char const *labelled, char const *name, double v)
{
    if(!xs_acc) { S->value(labelled, c_flt(v)); return; }
    char t[120], n[40];
    fmt_acc(v, n, sizeof n);
    snprintf(t, sizeof t, "%s%s", labelled, n);
    answer_text(t);
    acc_line(name, v, "");
}

//--- Statistics ----------------------------------------------------------------------------

static double level_as;                 /* the level as a decimal, when it was typed as one */
bool level_of(char const *s, double *lv, int f)
{
    if(!value_of(s, lv, f, "Level: a percentage, e.g. 5")) return false;
    /* CRITDATAFIX: the row is in %: 0.5 is 0.5%, a level like any other. Under 0.1 it is the level as a decimal, 0.05 for 5%: the
       answer says so (level_said) */
    level_as = *lv < 0.1 ? *lv : 0;
    if(!level_as) *lv /= 100;
    if(!(*lv > 0 && *lv < 0.5)) return fail("Range ERROR", "Level: a percentage, e.g. 5", f);
    return true;
}
/* the first answer row when the level was typed as a decimal */
static void level_said(void)
{
    char t[40];
    if(!(level_as > 0)) return;
    snprintf(t, sizeof t, "Level %.6g is %.6g%%", level_as, level_as * 100);
    level_as = 0;
    answer_text(t);
}

/* a conclusion's ___: the mark scheme's E1/R1 needs the question's own words there (AQA: "the proportion
   of faulty chargers has reduced"), which only the reader has; the Working says so */
void ctx_hint(char const *eg)
{
    line("Write ___ in the question's", false);
    sy("words (e.g. %s):", eg);
    line("the mark needs them", false);
}

/* what the level means, where H0 is rejected ("why is it not necessarily true?", 7357/3 Jun19 Q16c) */
static void sig_line(double lv, bool reject)
{
    if(!reject) return;
    sy("(It may still be wrong: there is a %D%% chance of rejecting H0 when it is true)", lv * 100);
}

/* V110EDEXCEL: p typed as a fraction (1/7) stays one in the rows, as the question and the mark scheme write it
   (Pearson 9MA0/31 Jun22 Q4b), not 0.142857: H0's decimal, wherever a row has it */
static void keep_fraction(char const *p)
{
    char b[40], t[200];
    int n = 0, top, bot;
    for(; *p && n < 39; p++) if(*p != '(' && *p != ')') b[n++] = *p;
    b[n] = 0;
    if(sscanf(b, "%d/%d%n", &top, &bot, &n) != 2 || b[n]) return;
    int h = row_with("H0:", 0);
    if(h >= cmd_n) return;
    row_text(cmd_rows[h], t, sizeof t);
    char *v = strchr(t, '=');
    if(!v) return;
    n = (int)strlen(++v);
    for(int i = 0; i < cmd_n; i++) for(int j = 0; cmd_rows[i] && j + n <= cmd_rows[i]->n; j++) {
        expr_t *e = cmd_rows[i];
        int k = 0;
        while(k < n && e->it[j + k].kind == IT_CHAR && e->it[j + k].code == (uint8_t)v[k]) k++;
        if(k < n || (j + n < e->n && e->it[j + n].kind == IT_CHAR && e->it[j + n].code >= '0' && e->it[j + n].code <= '9')) continue;
        expr_t *r = m2_copy_range(e, 0, j), *z = m2_copy_range(e, j + n, e->n);
        if(r && z) {
            cursor_t c = { r, r->n };
            m2_insert_template(&c, IT_FRAC);
            snprintf(b, sizeof b, "%d", top); m2_insert_string(&c, b); m2_right(&c);
            snprintf(b, sizeof b, "%d", bot); m2_insert_string(&c, b); m2_right(&c);
            m2_insert_expr(&c, z);
            m2_free(e);
            cmd_rows[i] = r;
            r = NULL;
        }
        m2_free(r);
        m2_free(z);
        j++;                                        /* (past the fraction) */
    }
}

/* no x: the critical region alone, before a sample is seen (9MA0/31 Jun22 Q4, Jun24 Q4: hypotheses, each tail's
   probability, the actual significance level) */
static bool t_bregion(A, int h, double lv, bool near)
{
    double n, p, *work;
    int ol = 1, oh = -1;                            /* where the other one is */
    if(!value_of(a[0], &n, 0, "n: a whole number") || !value_of(a[1], &p, 1, "p: 0 to 1")) return false;
    if(!(n >= 1 && n == floor(n) && n <= BINOM_MAXN)) return fail("Range ERROR", "n: a whole number, up to 2000", 0);
    if(!(p > 0 && p < 1)) return fail("Range ERROR", "p: between 0 and 1", 1);
    static int const tail[3] = { -1, 1, 2 };
    binom_result_t r;
    work = malloc(((int)n + 1) * sizeof *work);
    if(!work) return fail("Memory ERROR", NULL, -1);
    int bad = binom_test(0, (int)n, p, lv, tail[h], &r, work);
    free(work);
    if(!bad) return fail("Math ERROR", NULL, -1);
    char t[160], ps[40], ns[24], v[40], ls[24], cr[60] = "";
    char const *big = "too big";
    if(near) {                                      /* "as close as possible to": the next one in when it is nearer; the other is shown */
        double L = h == 2 ? lv / 2 : lv, x;
        big = "not as close";
        if(r.lo_next - L < L - r.lo_sig) { x = r.lo_sig; r.lo_sig = r.lo_next; r.lo_next = x; r.lo_c++; ol = -1; }
        if(r.hi_next - L < L - r.hi_sig) { x = r.hi_sig; r.hi_sig = r.hi_next; r.hi_next = x; r.hi_c--; oh = 1; }
    }
    nb(n, 10, ns); nb(p, 10, ps);
    if(strchr(a[1], '/') && strlen(a[1]) < sizeof ps) {
        int j = 0;
        for(char const *s = a[1]; *s; s++) if(*s != '(' && *s != ')') ps[j++] = *s;
        ps[j] = 0;
    }
    nb(lv * (h == 2 ? 50 : 100), 6, ls);
    head("Hypotheses");
    sa("H0: p=%s", ps);
    sa("H1: p%s%s", h == 0 ? "<" : h == 1 ? ">" : NE, ps);
    part_head("Critical region");
    sy("X~B(%s, %s)", ns, ps);
    sy(near ? h == 2 ? "As close as possible to %s%% in each tail" : "As close as possible to %s%%" : h == 2 ? "At most %s%% in each tail" : "At most %s%%", ls);
    bool lo = h != 1 && r.lo_c >= 0, hi = h != 0 && r.hi_c <= (int)n;
    if(h != 1) {
        if(lo) { nb(r.lo_sig, 4, v); sa("P(X" LE "%d)=%s", r.lo_c, v); }
        if(r.lo_c + ol >= 0) { nb(r.lo_next, 4, v); sy("P(X" LE "%d)=%s, %s", r.lo_c + ol, v, big); }
    }
    if(h != 0) {
        if(hi) { nb(r.hi_sig, 4, v); sa("P(X" GE "%d)=%s", r.hi_c, v); }
        if(r.hi_c + oh <= n) { nb(r.hi_next, 4, v); sy("P(X" GE "%d)=%s, %s", r.hi_c + oh, v, big); }
    }
    if(!lo && !hi) snprintf(cr, sizeof cr, "none: no x is rare enough");
    else {
        if(lo) { if(r.lo_c) snprintf(cr, sizeof cr, "X" LE "%d", r.lo_c); else snprintf(cr, sizeof cr, "X=0"); }
        if(hi) snprintf(cr + strlen(cr), sizeof cr - strlen(cr), "%sX" GE "%d", lo ? " or " : "", r.hi_c);
    }
    sy("Critical region: %s", cr);
    an("CR: %s", cr);
    next_part();
    if(!lo && !hi) return true;
    head("Actual significance level");
    double act = (lo ? r.lo_sig : 0) + (hi ? r.hi_sig : 0);
    if(lo && hi) { nb(act, 4, v); snprintf(t, sizeof t, "%s+%s=%s", gn(r.lo_sig, 4), gn(r.hi_sig, 4), v); }
    else { nb(act, 4, v); snprintf(t, sizeof t, "The tail's probability: %s", v); }
    line(t, false);
    an("Level=%s", v);
    line("x in the critical region: reject H0,", false);
    line("evidence that ___ (the claim)", false);
    line("x not in it: do not reject H0", false);
    return true;
}

/* Binomial hypothesis test (binomtest: hypotheses, the probability or critical region, the conclusion) */
static bool t_btest(A, uint8_t const *ch)
{
    double lv;
    if(!level_of(a[3], &lv, 3)) return false;
    static int const h1[3] = { 2, 3, 1 };          /* H1 p<, p>, p not equal: binomtest's 2, 3, 1 */
    if(board()->edx) {
        double v;
        for(int i = 0; i < 5; i++) if(i != 2 && a[i][0] && !value_of(a[i], &v, i, "A number")) return false;
        if(!a[4][0]) return t_bregion(a, ch[2] < 3 ? ch[2] : 0, lv, ch[5] == 1);
        if(ch[5]) return fail("Too Many Values", "Closest: leave x empty, then see\nif x is in the region", 4);
    }
    char c[400], l[32];
    snprintf(l, sizeof l, "%.10g", lv);
    snprintf(c, sizeof c, "binomtest(%s,%s,%s,%s,%d)", a[4], a[0], a[1], l, h1[ch[2] < 3 ? ch[2] : 0]);
    if(!cmd(c, -1)) return false;
    if(board()->edx) keep_fraction(a[1]);
    /* its rows in three parts: the hypotheses, the test, the conclusion */
    char t[200];
    int h0 = row_with("H0", 0), concl = cmd_n;
    for(int i = 0; i < cmd_n; i++) {
        if(!cmd_rows[i]) continue;
        row_text(cmd_rows[i], t, sizeof t);
        if(strstr(t, "reject H0") || strstr(t, "Reject H0") || strstr(t, "critical region:") || strstr(t, "critical region.")) { concl = i; break; }
    }
    level_said();
    head("Hypotheses");
    int nh = 0;
    for(int i = 0; i < concl; i++) {
        if(!cmd_rows[i]) continue;
        row_text(cmd_rows[i], t, sizeof t);
        if(!strncmp(t, "H0:", 3) || !strncmp(t, "H1:", 3)) {      /* each also an answer row: "(a) H0: p=0.42", "H1: p>0.42" */
            expr_t *r = text_row(nh++ ? "    " : lab("")), *cp = m2_copy(cmd_rows[i], NULL, 0);
            if(r && cp) { cursor_t cu = { r, r->n }; m2_insert_expr(&cu, cp); S->shown(NULL, r); r = NULL; }
            m2_free(r);
            m2_free(cp);
            xsi_row(cmd_rows[i], false);
            cmd_rows[i] = NULL;
        }
    }
    (void)h0;
    part++;
    head("The test");
    /* (b)'s answer: the probability of x or further out, and the critical region, as the Working writes them */
    int pr = row_with("P(X", 0), cr = row_with("ritical region:", 0), al = row_with("ctual sig", 0);
    double act = lv;
    if(al < cmd_n && cmd_rows[al]) { row_text(cmd_rows[al], t, sizeof t); act = strtod(strrchr(t, ' '), NULL); }
    char pv[40] = "";
    if(pr < concl) {
        row_text(cmd_rows[pr], t, sizeof t);
        char const *e = strrchr(t, '=');
        if(e) snprintf(pv, sizeof pv, "%s", e + 1);
    }
    for(int k = 0; k < 2; k++) {
        int i = k ? cr : pr;
        if(i >= cmd_n || !cmd_rows[i]) continue;
        expr_t const *s = cmd_rows[i];
        int from = 0;                               /* "Critical region: X≥19" as "CR: X≥19" (in view) */
        for(int j = 0; k && j + 1 < s->n; j++) if(s->it[j].kind == IT_CHAR && s->it[j].code == ':') { from = j + 1; break; }
        while(from < s->n && s->it[from].kind == IT_CHAR && s->it[from].code == ' ') from++;
        expr_t *r = text_row(k ? "CR: " : lab("")), *cp = m2_copy_range(s, from, s->n);
        if(r && cp) { cursor_t cu = { r, r->n }; m2_insert_expr(&cu, cp); S->shown(NULL, r); r = NULL; }
        m2_free(r);
        m2_free(cp);
    }
    put_rows(0, concl);
    if(pr >= concl) put_answer(lab(""), NULL, 0);
    m2_free(cmd_out);
    cmd_out = NULL;
    part++;
    head("Conclusion");
    bool reject = false;
    for(int i = concl; i < cmd_n; i++) {
        if(!cmd_rows[i]) continue;
        row_text(cmd_rows[i], t, sizeof t);
        if(strstr(t, "Reject H0") || (strstr(t, "reject H0") && !strstr(t, "not reject"))) reject = true;
    }
    if(*pv) {                                       /* the comparison the mark scheme looks for: 0.169 > 0.10 */
        char cmp[100];
        double p = atof(pv);
        snprintf(cmp, sizeof cmp, "%s %s %s%s", pv, reject ? "<" : ">", gg(ch[2] == 2 ? lv / 2 : lv), ch[2] == 2 ? " (half the level: H1 is " NE ")" : "");
        if(isfinite(p) && (p < (ch[2] == 2 ? lv / 2 : lv)) == reject) line(cmp, false);
    }
    put_rows(concl, cmd_n);
    ctx_hint("faulty chargers");
    sig_line(act, reject);
    char ct[40];
    snprintf(ct, sizeof ct, "(%c) %s", part, reject ? "Reject H0" : "Do not reject H0");
    answer_text(ct);
    cmd_free();
    return true;
}

/* v, typed in field f, against c, which the other values give (its last figure may be rounded): false, and it says so */
bool agree(A, int f, char const *nm, double v, double c)
{
    static char w[90];
    char const *d = strchr(a[f], '.');
    if(isnan(v) || isnan(c) || fabs(v - c) <= fmin(strchr(a[f], '/') ? 0 : 0.5 * pow(10, d ? -(double)strlen(d + 1) : 0), 0.01 * fabs(c)) + 1e-7) return true;
    snprintf(w, sizeof w, "%s=%s typed, but the\nother values give %s", nm, gn(v, 6), gn(c, 4));
    cas_work_reset();
    return fail("Math ERROR", w, f);
}
/* Normal hypothesis test for a mean: X-bar ~ N(mu, sigma^2/n), the probability of the sample mean or
   one further out, compared with the level (half each side for "not equal"), as AQA's mark schemes */
static bool t_ntest(A, uint8_t const *ch)
{
    double mu, sg, lv, n, xb;
    if(!value_of(a[0], &mu, 0, "Mean: a number") || !value_of(a[1], &sg, 1, "SD: a number") || !level_of(a[3], &lv, 3)
       || !value_of(a[4], &n, 4, "n: a whole number")) return false;
    double tot = NAN;               /* V110MATHS3: "a total length of 2060 cm" (7357/3 Jun24 Q17f) */
    bool cr = board()->edx && !a[5][0] && !a[6][0];     /* no sample yet: the critical region is the answer (as the binomial's) */
    if(!cr && !a[5][0] && !a[6][0]) return fail("Missing Value", "The sample's mean, or its total", 5);
    if(cr) xb = NAN;
    else if(!a[5][0]) xb = NAN;
    else if(!value_of(a[5], &xb, 5, "Sample mean: a number")) return false;
    if(!(sg > 0)) return fail("Range ERROR", "SD: more than 0", 1);
    if(!(n >= 1 && n == floor(n))) return fail("Range ERROR", "n: a whole number", 4);
    if(!cr && a[6][0]) {
        if(!value_of(a[6], &tot, 6, "Total: a number") || !agree(a, 5, "Mean", xb, tot / n)) return false;
        if(!a[5][0]) xb = tot / n;
    }
    int h = ch[2] < 3 ? ch[2] : 0;                 /* 0 <, 1 >, 2 not equal */
    char m[32], s[32], ns[32], x[32], t[160], pv[32], cv[32], z[32], lvs[32];
    nb(mu, 10, m); nb(sg, 10, s); nb(n, 10, ns); nb(xb, 10, x);
    if(!cas_ready()) return false;
    level_said();
    head("Hypotheses");
    snprintf(t, sizeof t, "H0: " MU "=%s", m); line(t, false);
    char ta[180];
    snprintf(ta, sizeof ta, "(%c) %s", part, t); answer_text(ta);
    snprintf(t, sizeof t, "H1: " MU "%s%s", h == 0 ? "<" : h == 1 ? ">" : NE, m); line(t, false);
    snprintf(ta, sizeof ta, "    %s", t); answer_text(ta);        /* (under H0) */
    part++;
    head(cr ? "Critical region" : "The test");
    double se = sg / sqrt(n), zz = cr ? 0 : (xb - mu) / se, lo, hi;
    dm_norm_pq(zz, &lo, &hi);
    bool upper = h == 1 || (h == 2 && xb > mu);     /* the tail the sample mean is in */
    double p = upper ? hi : lo, cmp = h == 2 ? lv / 2 : lv;
    if(!cr && !a[5][0]) { sy("Sample mean " XBAR "=%J" DIV "%s=%s", tot, ns, x); }
    sy("Under H0: " XBAR "~N(%s, %s" SQ DIV "%s)", m, s, ns);
    nb(cmp, 10, cv);
    for(int d = 4; d == 4 || (d < 10 && !strcmp(pv, cv)); d++) nb(p, d, pv);     /* (0.025 < 0.025) */
    bool reject = p < cmp;
    if(cr) {
        sy(h == 2 ? "Two-tailed: %s in each tail" : "The tail has the level, %s", cv);
        goto region;
    }
    sy("P(" XBAR "%s%s)=%s", upper ? GE : LE, x, pv);
    nb(zz, 4, z);
    sy("(z=(%s-%s)" DIV "(%s" DIV ROOT "%s)=%s)", x, m, s, ns, z);
    bool far = fabs(zz) > 8;
    if(far) { sy("z=%s is very far out: check it is the sample's mean, not its total", z); }
    if(h == 2) sy("Two-tailed: compare with half the level, %s", cv);
    else sy("Compare with the level, %s", cv);
    sy("%s %s %s", pv, reject ? "<" : GE, cv);
    snprintf(t, sizeof t, "(%c) P(" XBAR "%s%s)=%s", part, upper ? GE : LE, x, pv);
    answer_text(t);
    if(far) { snprintf(t, sizeof t, "z=%s? Check mean", z); answer_text(t); }
region:
    if(board()->edx) {                              /* V110EDEXCEL: the p-value and the critical region, which Pearson asks for
                                                       (9MA0/31 Jun23 Q4c; the scheme's other method for Q4b) */
        double zc;
        dist_t Z = { D_NORMAL, 0, 1, 0 };
        if(h == 2 && !cr) {
            nb(2 * strtod(pv, NULL), 4, z); nb(lv, 10, lvs);
            sy("p-value=2" "\xa9" "%s=%s", pv, z);
            snprintf(t, sizeof t, "p-value=%s", z); answer_text(t);
        }
        if(dm_inverse(&Z, TAIL_LE, cmp, &zc)) {     /* (below 0) */
            char lo_[32], hi_[32];
            nb(mu + zc * se, 5, lo_); nb(mu - zc * se, 5, hi_);
            sy("Critical value%s: %s%s%E" "\xa9" "%s" DIV ROOT "%s", h == 2 ? "s" : "", m, h == 0 ? "-" : h == 1 ? "+" : "\xe5\xbe", -zc, s, ns);
            if(h == 2) snprintf(t, sizeof t, "CR: " XBAR LE "%s or " XBAR GE "%s", lo_, hi_);
            else snprintf(t, sizeof t, "CR: " XBAR "%s%s", h ? GE : LE, h ? hi_ : lo_);
            line(t, false);
            if(cr) {
                answer_p(t);
                line("A sample mean in it: reject H0", false);
                return true;
            }
            answer_text(t);
        }
        if(cr) return false;
    }
    part++;
    head("Conclusion");
    line(reject ? "Reject H0." : "Do not reject H0.", false);
    char cc[TC_MAX], L[5][TC_W];
    test_conclusion(cc, sizeof cc, reject, TC_MEAN, h == 0 ? '<' : h == 1 ? '>' : '=', lv);
    int nl = test_lines(TR(cc), 40, L, 5);
    for(int i = 0; i < nl; i++) line(L[i], false);
    ctx_hint("working hours");
    sig_line(lv, reject);
    (void)lvs;
    snprintf(t, sizeof t, "(%c) %s", part, reject ? "Reject H0" : "Do not reject H0");
    answer_text(t);
    return true;
}

/* Two events A, B: from the probabilities given, P(A and B), P(A or B), P(A|B), P(B|A), independence */
static bool two_solve(double const *P, double const *X, bool *clash);
static bool aim_line(A, int f, double p);
static int corner_range(double *lo, double *hi);
static void two_lines(double const *P, double const *X, double const *v);
static cx val_cx(double v);
static void prob_txt(double v, char *out, int size);
static void val_answer(char const *name, double v);
static bool t_cond(A, uint8_t const *ch)
{
    bool edx = board()->edx;
    cx X[5] = { 0 };                                /* Edexcel's rows: A given B', B given A', only A, only B (9-12), and neither (7, both boards') */
    bool given_ind = ch[6] == 1;                    /* "A" "\xe6\xc4" "B are independent" (AQA 7356/2 Jun25 Q14) */
    if(!cas_ready()) return false;
    cx P[6] = { 0 };                                /* A, B, A" "\xe6\xc4" "B, A" "\xe6\xc3" "B, A given B, B given A */
    bool ok = true;
    for(int i = 0; i < 6; i++) if(a[i][0]) {
        P[i] = edx ? parse_num(a[i], i, &ok) : parse(a[i], i, &ok);
        if(!ok) return false;
        double v = cas_eval(P[i], NULL);
        if(!(v >= 0 && v <= 1)) return fail("Range ERROR", "A probability: 0 to 1", i);
    }
    double gP[6], gX[5], kr = NAN;                            /* (as given: two_solve) */
    bool more = false;
    for(int i = 0; i < 6; i++) gP[i] = P[i] ? cas_eval(P[i], NULL) : NAN;
    for(int i = 0; i < 5; i++) {
        int f = i < 4 ? 9 + i : 7;
        gX[i] = NAN;
        if(!edx || !a[f][0]) continue;
        X[i] = parse_num(a[f], f, &ok);
        if(!ok) return false;
        gX[i] = cas_eval(X[i], NULL);
        if(!(gX[i] >= 0 && gX[i] <= 1)) return fail("Range ERROR", "A probability: 0 to 1", f);
        more = true;
    }
    /* what the givens give, in the order a student finds them */
    cx ONE = c_int(1);
    /* V110MATHS3: P(neither) and P(B)=2P(A) given (AQA 7357/3 Nov21 Q14a) */
    if(a[7][0]) {
        cx nn = edx ? parse_num(a[7], 7, &ok) : parse(a[7], 7, &ok);
        if(!ok) return false;
        double v = cas_eval(nn, NULL);
        if(!(v >= 0 && v <= 1)) return fail("Range ERROR", "A probability: 0 to 1", 7);
        gX[4] = v;
        if(!P[3]) { P[3] = cas_simplify(c_sub(ONE, nn));
            cas_work_text("P(A" "\xe6\xc3" "B)", "= 1 - P(A'" "\xe6\xc4" "B') = 1 - \x06" "0 = \x06" "1", (cx[]){ nn, P[3] }, 2); }
    }
    if(a[8][0]) {
        cx k = edx ? parse_num(a[8], 8, &ok) : parse(a[8], 8, &ok);
        if(!ok) return false;
        if(!((kr = cas_eval(k, NULL)) > 0)) return fail("Range ERROR", "P(B)" DIV "P(A): above 0", 8);
        cx k1 = cas_simplify(c_add(ONE, k));
        if(P[0] && !P[1]) P[1] = cas_simplify(c_mul(k, P[0]));
        else if(P[1] && !P[0]) P[0] = simp_div(P[1], k);
        else if(!P[0] && P[2] && given_ind) {           /* kx^2 = P(A and B) */
            P[0] = cas_simplify(c_pow(c_div(P[2], k), c_rat(1, 2)));
            P[1] = cas_simplify(c_mul(k, P[0]));
            cas_work_text("Independent:", "P(A" "\xe6\xc4" "B) = P(A)\xa9P(B) = \x06" "0P(A)" SQ ": P(A) = \x06" "1", (cx[]){ k, P[0] }, 2);
        }
        else if(!P[0] && P[3] && (P[2] || given_ind)) {
            if(P[2]) {
                P[0] = simp_div(c_add(P[3], P[2]), k1);
                cas_work_text("", "P(A" "\xe6\xc3" "B) = P(A) + P(B) - P(A" "\xe6\xc4" "B)", NULL, 0);
                cas_work_text("", "\x06" "0 = P(A) + \x06" "1P(A) - \x06" "2", (cx[]){ P[3], k, P[2] }, 3);
                cas_work_text("", "\x06" "0P(A) = \x06" "1", (cx[]){ k1, cas_simplify(c_add(P[3], P[2])) }, 2);
            }
            else {      /* x + kx - kx^2 = P(A or B) */
                cx x = c_sym(S_X), rs = cas_solve(c_rel(R_EQ, c_sub(c_mul(k1, x), c_mul(k, c_mul(x, x))), P[3]), S_X), best = 0;
                for(int i = 0; rs && !cas_error && i < c_n(rs); i++) { double v = cas_eval(c_arg(rs, i), NULL), w = v * cas_eval(k, NULL); if(v >= 0 && v <= 1 && w <= 1) best = c_arg(rs, i); }
                if(!best) return fail("No Solution", "These probabilities don't fit together", 8);
                P[0] = best;
                cas_work_text("", "With P(A)=x: \x06" "0 = \x06" "1", (cx[]){ P[3], c_sub(c_mul(k1, x), c_mul(k, c_mul(x, x))) }, 2);
            }
            P[1] = cas_simplify(c_mul(k, P[0]));
            cas_work_text("P(A)", "= \x06" "0, P(B) = \x06" "1", (cx[]){ P[0], P[1] }, 2);
        }
    }
    bool either = given_ind && !P[0] && !P[1] && P[2] && P[3];
    if(either) {                                    /* the sum and the product: a quadratic, its roots either way round */
        cx s = cas_simplify(c_add(P[3], P[2])), r = cas_simplify(c_pow(c_sub(c_mul(s, s), c_times(4, P[2])), c_rat(1, 2)));
        if(!isfinite(cas_eval(r, NULL))) { cas_work_reset(); return fail("No Solution", "Not independent with these values", 6); }
        P[0] = simp_div(c_sub(s, r), c_int(2)); P[1] = cas_simplify(c_sub(s, P[0]));
        cas_work_text("Independent:", "P(A)+P(B) = \x06" "0, P(A)\xa9P(B) = \x06" "1", (cx[]){ s, P[2] }, 2);
        cas_work_text("", "x" SQ "-\x06" "0x+\x06" "1 = 0: x = \x06" "2 or \x06" "3", (cx[]){ s, P[2], P[0], P[1] }, 4);
    }
    if(a[8][0] || either) for(int i = 0; i < 2; i++) if(P[i]) gP[i] = cas_eval(P[i], NULL);       /* (two_solve does not know the ratio) */
    for(int pass = 0; pass < 3; pass++) {
        if(!P[2] && given_ind && P[0] && P[1]) { P[2] = cas_simplify(c_mul(P[0], P[1]));
            cas_work_text("Independent:", "P(A" "\xe6\xc4" "B) = P(A)\xa9P(B) = \x06" "0\xa9\x06" "1 = \x06" "2", (cx[]){ P[0], P[1], P[2] }, 3); }
        if(!P[1] && given_ind && P[0] && P[2] && !c_is(P[0], 0)) { P[1] = simp_div(P[2], P[0]);
            cas_work_text("Independent:", "P(B) = P(A" "\xe6\xc4" "B)" DIV "P(A) = \x06" "0", (cx[]){ P[1] }, 1); }
        if(!P[0] && given_ind && P[1] && P[2] && !c_is(P[1], 0)) { P[0] = simp_div(P[2], P[1]);
            cas_work_text("Independent:", "P(A) = P(A" "\xe6\xc4" "B)" DIV "P(B) = \x06" "0", (cx[]){ P[0] }, 1); }
        if(!P[2] && P[0] && P[1] && P[3]) { P[2] = cas_simplify(c_sub(c_add(P[0], P[1]), P[3]));
            cas_work_text("P(A" "\xe6\xc4" "B)", "= P(A) + P(B) - P(A" "\xe6\xc3" "B) = \x06" "0 + \x06" "1 - \x06" "2 = \x06" "3", (cx[]){ P[0], P[1], P[3], P[2] }, 4); }
        if(!P[2] && P[4] && P[1]) { P[2] = cas_simplify(c_mul(P[4], P[1]));
            cas_work_text("P(A" "\xe6\xc4" "B)", "= P(A|B)\xa9P(B) = \x06" "0\xa9\x06" "1 = \x06" "2", (cx[]){ P[4], P[1], P[2] }, 3); }
        if(!P[2] && P[5] && P[0]) { P[2] = cas_simplify(c_mul(P[5], P[0]));
            cas_work_text("P(A" "\xe6\xc4" "B)", "= P(B|A)\xa9P(A) = \x06" "0\xa9\x06" "1 = \x06" "2", (cx[]){ P[5], P[0], P[2] }, 3); }
        if(!P[0] && P[2] && P[5] && !c_is(P[5], 0)) { P[0] = simp_div(P[2], P[5]);
            cas_work_text("P(A)", "= P(A" "\xe6\xc4" "B)" DIV "P(B|A) = \x06" "0", (cx[]){ P[0] }, 1); }
        if(!P[1] && P[2] && P[4] && !c_is(P[4], 0)) { P[1] = simp_div(P[2], P[4]);
            cas_work_text("P(B)", "= P(A" "\xe6\xc4" "B)" DIV "P(A|B) = \x06" "0", (cx[]){ P[1] }, 1); }
        if(!P[0] && P[1] && P[2] && P[3]) { P[0] = cas_simplify(c_add(c_sub(P[3], P[1]), P[2]));
            cas_work_text("P(A)", "= P(A" "\xe6\xc3" "B) - P(B) + P(A" "\xe6\xc4" "B) = \x06" "0", (cx[]){ P[0] }, 1); }
        if(!P[1] && P[0] && P[2] && P[3]) { P[1] = cas_simplify(c_add(c_sub(P[3], P[0]), P[2]));
            cas_work_text("P(B)", "= P(A" "\xe6\xc3" "B) - P(A) + P(A" "\xe6\xc4" "B) = \x06" "0", (cx[]){ P[1] }, 1); }
    }
    if(cas_error) return fail("Math ERROR", NULL, -1);
    if(P[0] && P[1] && P[2]) {                      /* every other value typed must be what these give */
        static struct { uint8_t f; char nm[12]; } const o[9] = { { 3, "P(A" "\xe6\xc3" "B)" }, { 4, "P(A|B)" }, { 5, "P(B|A)" }, { 9, "P(A|B')" }, { 10, "P(B|A')" },
                                                                 { 11, "Only A" }, { 12, "Only B" }, { 7, "Neither" }, { 8, "P(B)" DIV "P(A)" } };
        double A_ = cas_eval(P[0], NULL), B_ = cas_eval(P[1], NULL), C_ = cas_eval(P[2], NULL), u = A_ + B_ - C_;
        double const v[9] = { u, C_ / B_, C_ / A_, (A_ - C_) / (1 - B_), (B_ - C_) / (1 - A_), A_ - C_, B_ - C_, 1 - u, B_ / A_ };
        for(int i = 0; i < 9; i++) if(!agree(a, o[i].f, o[i].nm, i < 3 ? gP[3 + i] : i < 8 ? gX[i - 3] : kr, v[i])) return false;
    }
    if(edx && (more || !P[0] || !P[1] || !P[2])) {
        /* Edexcel: from the regions. Independent joins once P(A) or P(B) is known */
        bool clash = false, all = two_solve(gP, gX, &clash);
        double lo[4], hi[4];
        if(!clash && !all && given_ind) {
            corner_range(lo, hi);
            for(int i = 0; i < 2 && !all && !clash; i++) {          /* P(A) = k: P(A and B) = k P(B), so P(A|B) = k */
                if(hi[i] - lo[i] > 1e-9 || !(hi[i] > 1e-9)) continue;
                gP[4 + i] = i ? hi[1] : hi[0];
                all = two_solve(gP, gX, &clash);
            }
        }
        if(clash) { cas_work_reset(); return fail("Math ERROR", "These probabilities don't fit together", -1); }
        int k = corner_range(lo, hi);
        if(!all) {
            cas_work_reset();
            bool ab = k && hi[0] - lo[0] < 1e-9 && hi[1] - lo[1] < 1e-9;
            if(!ab || given_ind) return fail("Missing Value", given_ind ? "Independent: give one more probability" : "Give one more, or Independent: Yes", !P[0] ? 0 : !P[1] ? 1 : 2);
            char u[4][40];
            prob_txt(lo[0], u[0], 40); prob_txt(lo[1], u[1], 40); prob_txt(lo[2], u[2], 40); prob_txt(hi[2], u[3], 40);
            head("P(A" "\xe6\xc4" "B): greatest and least");
            line("The overlap is not fixed by what is given", false);
            sy("Greatest: the smaller of P(A)=%s, P(B)=%s", u[0], u[1]);
            line("Least: P(A)+P(B)-1, or 0", false);
            val_answer("Max P(A" "\xe6\xc4" "B)=", hi[2]);
            val_answer("Min P(A" "\xe6\xc4" "B)=", lo[2]);
            part_head("P(A" "\xe6\xc3" "B)=P(A)+P(B)-P(A" "\xe6\xc4" "B)");
            sy("Greatest: %s+%s-%s", u[0], u[1], u[2]);
            sy("Least: %s+%s-%s", u[0], u[1], u[3]);
            val_answer("Max P(A" "\xe6\xc3" "B)=", lo[0] + lo[1] - lo[2]);
            val_answer("Min P(A" "\xe6\xc3" "B)=", lo[0] + lo[1] - hi[2]);
            line("Give one more probability for the rest", false);
            return true;
        }
        if(!P[0] || !P[1] || !P[2]) {
            two_lines(gP, gX, lo);
            for(int i = 0; i < 3; i++) if(!P[i]) P[i] = val_cx(lo[i]);
        }
        else for(int i = 0; i < 3; i++) if(fabs(cas_eval(P[i], NULL) - lo[i]) > 1e-7) { cas_work_reset(); return fail("Math ERROR", "These probabilities don't fit together", -1); }
    }
    if(!P[0] || !P[1] || !P[2]) {
        cas_work_reset();
        return fail("Missing Value", board_gcse() && given_ind ? "Independent: give one more probability" : "Give P(A), P(B) and one more", !P[0] ? 0 : !P[1] ? 1 : 2);
    }
    double pa = cas_eval(P[0], NULL), pb = cas_eval(P[1], NULL), pab = cas_eval(P[2], NULL);
    double eps = 1e-9;
    if(!(pab >= -eps && pab <= pa + eps && pab <= pb + eps && pa + pb - pab <= 1 + eps)) {
        cas_work_reset();
        return fail("Math ERROR", "These probabilities don't fit together", -1);
    }
    head("P(A" "\xe6\xc4" "B)");
    if(!cas_work_n()) cas_work("P(A" "\xe6\xc4" "B) =", P[2]);
    cx nboth = cas_simplify(c_sub(ONE, P[2]));      /* V110MATHS3: 7357/3 Jun24 Q18a(ii) */
    cas_work_text("Not both:", "P((A" "\xe6\xc4" "B)') = 1 - \x06" "0 = \x06" "1", (cx[]){ P[2], nboth }, 2);
    take();
    if(!a[0][0]) { val_l("P(A)=", P[0]); if(!a[1][0]) S->value("P(B)=", P[1]); }
    else if(!a[1][0]) val_l("P(B)=", P[1]);
    if(either) answer_text("or A and B swapped");
    S->value(a[0][0] && a[1][0] ? lab("P(A" "\xe6\xc4" "B)=") : "P(A" "\xe6\xc4" "B)=", P[2]);
    part++;
    head("P(A" "\xe6\xc3" "B)");
    cx por = cas_simplify(c_sub(c_add(P[0], P[1]), P[2]));
    cas_work_text("P(A" "\xe6\xc3" "B)", "= P(A) + P(B) - P(A" "\xe6\xc4" "B) = \x06" "0 + \x06" "1 - \x06" "2 = \x06" "3", (cx[]){ P[0], P[1], P[2], por }, 4);
    cx nei = cas_simplify(c_sub(ONE, por));
    cas_work_text("Neither:", "1 - P(A" "\xe6\xc3" "B) = \x06" "0", (cx[]){ nei }, 1);
    take();
    val_l("P(A" "\xe6\xc3" "B)=", por);
    part++;
    head("Conditional: P(A|B)=P(A" "\xe6\xc4" "B)" DIV "P(B)");
    cx agb = !c_is(P[1], 0) ? simp_div(P[2], P[1]) : 0, bga = !c_is(P[0], 0) ? simp_div(P[2], P[0]) : 0;
    if(agb) cas_work_text("P(A|B)", "= \x01P(A" "\xe6\xc4" "B)\x02P(B)\x03 = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ P[2], P[1], agb }, 3);
    if(bga) cas_work_text("P(B|A)", "= \x01P(A" "\xe6\xc4" "B)\x02P(A)\x03 = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ P[2], P[0], bga }, 3);
    /* V110MATHS3: given not B, given not A (P(H|G'), 7357/3 Jun24 Q18a(iii)) */
    cx nb = cas_simplify(c_sub(ONE, P[1])), na = cas_simplify(c_sub(ONE, P[0])), agn = 0, bgn = 0;
    if(!c_is(nb, 0)) { cx top = cas_simplify(c_sub(P[0], P[2])); agn = simp_div(top, nb);
        cas_work_text("P(A|B')", "= \x01P(A)-P(A" "\xe6\xc4" "B)\x02" "1-P(B)\x03 = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ top, nb, agn }, 3); }
    if(!c_is(na, 0)) { cx top = cas_simplify(c_sub(P[1], P[2])); bgn = simp_div(top, na);
        cas_work_text("P(B|A')", "= \x01P(B)-P(A" "\xe6\xc4" "B)\x02" "1-P(A)\x03 = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ top, na, bgn }, 3); }
    take();
    if(agb) val_l("P(A|B)=", agb);
    if(bga) S->value("P(B|A)=", bga);
    if(agn) S->value("P(A|B')=", agn);
    if(bgn) S->value("P(B|A')=", bgn);
    if(edx) {                                       /* given not B, not A, and the regions (9MA0/31 Jun23 Q1c) */
        cx oa = cas_simplify(c_sub(P[0], P[2])), ob = cas_simplify(c_sub(P[1], P[2]));
        cas_work_text("Only A:", "P(A" "\xe6\xc4" "B') = P(A) - P(A" "\xe6\xc4" "B) = \x06" "0 - \x06" "1 = \x06" "2", (cx[]){ P[0], P[2], oa }, 3);
        cas_work_text("Only B:", "P(B" "\xe6\xc4" "A') = P(B) - P(A" "\xe6\xc4" "B) = \x06" "0 - \x06" "1 = \x06" "2", (cx[]){ P[1], P[2], ob }, 3);
        take();
        S->value("Only A=", oa);
        S->value("Only B=", ob);
        S->value("Neither=", nei);
    }
    part++;
    cx prod = cas_simplify(c_mul(P[0], P[1]));
    bool ind = fabs(cas_eval(prod, NULL) - pab) < 1e-9;
    if(given_ind && !ind) return fail("Math ERROR", "Not independent: P(A)\xa9P(B)\x11P(A" "\xe6\xc4" "B)", 6);
    if(given_ind) return true;                      /* (given: nothing to test) */
    head("Independent? P(A)" "\xa9" "P(B)=P(A" "\xe6\xc4" "B)?");
    cas_work_text("P(A)\xa9P(B)", "= \x06" "0\xa9\x06" "1 = \x06" "2", (cx[]){ P[0], P[1], prod }, 3);
    cas_work_text("", ind ? "= P(A" "\xe6\xc4" "B): independent" : "\x11 P(A" "\xe6\xc4" "B) = \x06" "0: not independent", (cx[]){ P[2] }, 1);
    if(pab < eps) cas_work("P(A" "\xe6\xc4" "B) = 0: mutually exclusive", 0);
    take();
    answer_text(ind ? "(d) Independent" : "(d) Not independent");
    return true;
}

/* an interval as a probability's inside: 150<X<175, X>160 (rel "<"), or X>=3, X=4 (a binomial's whole numbers, rel LE) */
static void in_txt(double lo, double hi, bool whole, char *out, int size)
{
    char l[32], h[32];
    nb(lo, 10, l); nb(hi, 10, h);
    if(whole && lo == hi) snprintf(out, size, "X=%s", l);
    else if(!isfinite(lo)) snprintf(out, size, "X%s%s", whole ? LE : "<", h);
    else if(!isfinite(hi)) snprintf(out, size, "X%s%s", whole ? GE : ">", l);
    else snprintf(out, size, whole ? "%s" LE "X" LE "%s" : "%s<X<%s", l, h);
}
/* P(lo<Z<hi), from the tail that keeps the figures */
static double z_between(double lo, double hi)
{
    double l1 = lo > 0, h1 = !l1, l2 = hi > 0, h2 = !l2;        /* (the ends when infinite) */
    if(isfinite(lo)) dm_norm_pq(lo, &l1, &h1);
    if(isfinite(hi)) dm_norm_pq(hi, &l2, &h2);
    return lo > 0 ? h1 - h2 : l2 - l1;
}
/* Edexcel's "Given X from, to" (rows f, f+1): false: refused. *on: given at all */
static bool given_rows(A, int f, bool whole, double *lo, double *hi, bool *on)
{
    *on = board()->edx && (a[f][0] || a[f + 1][0]);
    *lo = -INFINITY; *hi = INFINITY;
    if(!*on) return true;
    if((a[f][0] && !value_of(a[f], lo, f, "From: a number")) || (a[f + 1][0] && !value_of(a[f + 1], hi, f + 1, "To: a number"))) return false;
    if(whole && ((isfinite(*lo) && *lo != floor(*lo)) || (isfinite(*hi) && *hi != floor(*hi)))) return fail("Range ERROR", "Whole numbers", f);
    if(whole ? *lo > *hi : *lo >= *hi) return fail("Range ERROR", "Given: From is below To", f);
    return true;
}
/* P(A|B)=P(A and B)/P(B): the lines, then the answer. in: A, B, both as text */
static void given_out(char const *in, char const *gv, char const *both, double pb, double pg)
{
    char v1[32], v2[32], v3[32];
    nb(pb, 4, v1); nb(pg, 4, v2); nb(pb / pg, 4, v3);
    sy("A: %s, given B: %s", in, gv);
    line("P(A|B)=P(A and B)" DIV "P(B)", false);
    if(*both) sy("A and B: %s, P(%s)=%s", both, both, v1);
    else sy("A and B: impossible, 0");
    sy("=%s" DIV "%s=%s", v1, v2, v3);
    dec_answer(lab("P(A|B)="), "P(A|B)=", pb / pg);
    dec_answer("P(B)=", "P(B)=", pg);
    dec_answer("P(A and B)=", "P(A and B)=", pb);
}

/* Normal distribution N(mu, sigma^2): a missing mean or SD from a known x and its probability first,
   then P(From < X < To) and the x with a given probability, each standardised as a student writes */
static bool t_normal(A, uint8_t const *ch)
{
    double mu = NAN, sg = NAN;
    if(a[0][0] && !value_of(a[0], &mu, 0, "Mean: a number")) return false;
    if(a[1][0] && !value_of(a[1], &sg, 1, "SD: a number")) return false;
    if(a[1][0] && !(sg > 0)) return fail("Range ERROR", "SD: more than 0", 1);
    char t[160], A1[32], B1[32], C1[32], D1[32];
    if(isnan(mu) || isnan(sg)) {
        double kx, kp;
        if(isnan(mu) && isnan(sg)) {
            /* V110MATHS3: both unknown: a z from each known x, two equations subtracted (7357/3 Jun23 Q16b) */
            double x[2], p[2], z[2];
            char X[2][32], P_[2][32], Q[2][32], Zt[2][32];
            for(int i = 0; i < 2; i++) {
                int f = i ? 9 : 6;
                if(!a[f][0] || !a[f + 2][0]) return fail("Missing Value", "Mean and SD both empty: fill in\ntwo known x and their\nprobabilities", a[f][0] ? f + 2 : f);
                if(!value_of(a[f], &x[i], f, "x: a number") || !value_of(a[f + 2], &p[i], f + 2, "A probability: 0 to 1")) return false;
                if(!(p[i] > 0 && p[i] < 1)) return fail("Range ERROR", "A probability: between 0 and 1", f + 2);
                dist_t N = { D_NORMAL, 0, 1, 0 };
                if(!dm_inverse(&N, TAIL_LE, ch[f + 1] ? 1 - p[i] : p[i], &z[i])) return fail("Math ERROR", NULL, f + 2);
                nb(x[i], 10, X[i]); nb(p[i], 10, P_[i]); nb(ch[f + 1] ? 1 - p[i] : p[i], 10, Q[i]); nb(z[i], 5, Zt[i]);
            }
            if(fabs(z[0] - z[1]) < 1e-12 || x[0] == x[1]) return fail("Math ERROR", "Two different x, with different\nprobabilities", 9);
            sg = (x[1] - x[0]) / (z[1] - z[0]);
            if(!(sg > 0)) return fail("Math ERROR", "That gives an SD of 0 or less:\ncheck < and >", 9);
            mu = x[0] - z[0] * sg;
            head("Two equations for " MU " and " SIG);
            for(int i = 0; i < 2; i++) {
                if(ch[i ? 10 : 7]) sy("P(X>%s)=%s, so P(X<%s)=%s: z=%s", X[i], P_[i], X[i], Q[i], Zt[i]);
                else sy("P(X<%s)=%s: z=%s", X[i], P_[i], Zt[i]);
                sy("z=(x-" MU ")" DIV SIG ": %s-" MU "=%s" SIG, X[i], Zt[i]);
            }
            nb(x[1] - x[0], 10, A1); nb(z[1] - z[0], 5, B1); nb(sg, 5, C1); nb(mu, 5, D1);
            bool ng = B1[0] == '\x87';
            sy("Subtract: %s=%s%s" SIG, A1, ng ? "-" : "", B1 + ng);
            sy(SIG "=%s", C1);
            nb(fabs(z[0]) * sg, 5, B1);
            sy(MU "=%s%s%s" "\xa9" "%s=%s", X[0], z[0] < 0 ? "+" : "-", Zt[0][0] == '\x87' ? Zt[0] + 1 : Zt[0], C1, D1);
            dec_answer(lab(MU "="), MU "=", mu);
            dec_answer(SIG "=", SIG "=", sg);
            part++;
            goto known;
        }
        if(!a[6][0] || !a[8][0]) return fail("Missing Value", isnan(mu) ? "Mean empty: fill in a known x and its probability" : "SD empty: fill in a known x and its probability", a[6][0] ? 8 : 6);
        if(!value_of(a[6], &kx, 6, "x: a number") || !value_of(a[8], &kp, 8, "A probability: 0 to 1")) return false;
        if(!(kp > 0 && kp < 1)) return fail("Range ERROR", "A probability: between 0 and 1", 8);
        double pl = ch[7] ? 1 - kp : kp, z;
        dist_t N = { D_NORMAL, 0, 1, 0 };
        if(!dm_inverse(&N, TAIL_LE, pl, &z)) return fail("Math ERROR", NULL, 8);
        head(isnan(mu) ? "Find the mean" : "Find the SD");
        nb(kx, 10, A1); nb(kp, 10, B1); nb(pl, 10, C1); nb(z, 5, D1);
        if(ch[7]) { sy("P(X>%s)=%s, so P(X<%s)=%s", A1, B1, A1, C1); }
        sy("Inverse normal: P(Z<z)=%s, z=%s", C1, D1);
        if(isnan(mu)) {
            nb(sg, 10, B1);
            sy("z=(x-" MU ")" DIV SIG ": %s=(%s-" MU ")" DIV "%s", D1, A1, B1);
            mu = kx - z * sg;
            nb(mu, 5, C1);
            sy(MU "=%s-%s" "\xa9" "%s=%s", A1, D1, B1, C1);
            dec_answer(lab(MU "="), MU "=", mu);
        }
        else {
            nb(mu, 10, B1);
            if(fabs(z) < 1e-12) return fail("Math ERROR", "P=0.5 is the mean: no SD from it", 8);
            sy("z=(x-" MU ")" DIV SIG ": %s=(%s-%s)" DIV SIG, D1, A1, B1);
            sg = (kx - mu) / z;
            if(!(sg > 0)) return fail("Math ERROR", "That gives an SD of 0 or less", 8);
            nb(sg, 5, C1);
            sy(SIG "=(%s-%s)" DIV "%s=%s", A1, B1, D1, C1);
            dec_answer(lab(SIG "="), SIG "=", sg);
        }
        part++;
    }
known:;
    bool any = false;
    double glo, ghi, pg = 1;
    bool gv;
    char G[80] = "";
    if(board()->edx && a[15][0] && !a[2][0] && !a[3][0]) return fail("Missing Value", "Aim: fill in From or To", 2);
    if(!given_rows(a, 13, false, &glo, &ghi, &gv)) return false;
    if(gv && !a[2][0] && !a[3][0] && !a[5][0]) return fail("Missing Value", "Given: fill in what is asked too,\nFrom, To (or Probability)", 2);
    nb(mu, 10, A1); nb(sg, 10, B1);
    if(gv) {
        double z1 = (glo - mu) / sg, z2 = (ghi - mu) / sg;
        pg = z_between(z1, z2);
        if(!(pg > 1e-300)) return fail("Math ERROR", "Given: that never happens (P=0)", 13);
        in_txt(glo, ghi, false, G, sizeof G);
    }
    if(a[2][0] || a[3][0]) {
        double lo = -INFINITY, hi = INFINITY;
        if(a[2][0] && !value_of(a[2], &lo, 2, "From: a number")) return false;
        if(a[3][0] && !value_of(a[3], &hi, 3, "To: a number")) return false;
        if(lo > hi) return fail("Range ERROR", "From must be below To", 2);
        double z1 = (lo - mu) / sg, z2 = (hi - mu) / sg, l1, h1, l2, h2;
        if(gv) {                                /* of those given only: P(both)/P(given) (9MA0/31 Oct21 Q5c) */
            char in[80], both[80] = "";
            double L = fmax(lo, glo), H = fmin(hi, ghi), pb = L < H ? z_between((L - mu) / sg, (H - mu) / sg) : 0;
            in_txt(lo, hi, false, in, sizeof in);
            if(L < H) in_txt(L, H, false, both, sizeof both);
            head("Given that: conditional");
            sy("X~N(%s, %s" SQ ")", A1, B1);
            nb(pg, 4, C1);
            sy("P(%s)=%s", G, C1);
            given_out(in, G, both, pb, pg);
            if(a[15][0]) { np_used = true; if(!aim_line(a, 15, pb / pg)) return false; np_used = false; }
            part++;
            any = true;
            goto asked;
        }
        dm_norm_pq(z1, &l1, &h1);
        dm_norm_pq(z2, &l2, &h2);
        double p = a[2][0] && a[3][0] ? l2 - l1 : a[2][0] ? h1 : l2;
        head("Probability: standardise");
        sy("X~N(%s, %s" SQ ")", A1, B1);
        char P1[48], Z1[48], Z2[48], pv[32], fs[32], ts[32];
        nb(lo, 10, fs); nb(hi, 10, ts); nb(z1, 4, Z1); nb(z2, 4, Z2); nb(p, 4, pv);
        if(a[2][0] && a[3][0]) snprintf(P1, sizeof P1, "P(%s<X<%s)", fs, ts);
        else if(a[2][0]) snprintf(P1, sizeof P1, "P(X>%s)", fs);
        else snprintf(P1, sizeof P1, "P(X<%s)", ts);
        if(a[2][0]) { sy("z=(%s-%s)" DIV "%s=%s", fs, A1, B1, Z1); }
        if(a[3][0]) { sy("z=(%s-%s)" DIV "%s=%s", ts, A1, B1, Z2); }
        if(a[2][0] && a[3][0]) sy("%s=P(%s<Z<%s)=%s", P1, Z1, Z2, pv);
        else if(a[2][0]) sy("%s=P(Z>%s)=%s", P1, Z1, pv);
        else sy("%s=P(Z<%s)=%s", P1, Z2, pv);
        strncat(P1, "=", sizeof P1 - strlen(P1) - 1);
        dec_answer(lab(P1), P1, p);
        if(board()->edx && a[15][0]) { np_used = true; if(!aim_line(a, 15, p)) return false; np_used = false; }
        part++;
        any = true;
    }
asked:
    if(a[5][0]) {
        double p, z, x;
        if(!value_of(a[5], &p, 5, "A probability: 0 to 1")) return false;
        if(!(p > 0 && p < 1)) return fail("Range ERROR", "A probability: between 0 and 1", 5);
        double pl = ch[4] ? 1 - p : p;
        if(gv) {                                /* p is a part of those given: P(X<x)=P(X<their start)+p P(given) */
            double cut = ch[4] ? z_between((ghi - mu) / sg, INFINITY) : z_between(-INFINITY, (glo - mu) / sg), q = cut + p * pg;
            char c1[32], c2[32], c3[32], c4[32], e[32], r = ch[4] ? '>' : '<';
            nb(p, 10, c1); nb(pg, 5, c2); nb(cut, 5, c3); nb(q, 5, c4); nb(ch[4] ? ghi : glo, 10, e);
            head("Of those given only");
            sy("P(X%cx given %s)=%s", r, G, c1);
            sy("P(%s)=%s, and %s of that is %s" "\xa9" "%s", G, c2, c1, c1, c2);
            if(isfinite(ch[4] ? ghi : glo)) sy("P(X%cx)=P(X%c%s)+%s" "\xa9" "%s=%s+%s" "\xa9" "%s=%s", r, r, e, c1, c2, c3, c1, c2, c4);
            else sy("P(X%cx)=%s" "\xa9" "%s=%s", r, c1, c2, c4);
            pl = ch[4] ? 1 - q : q;
            p = q;
        }
        dist_t N = { D_NORMAL, 0, 1, 0 };
        if(!dm_inverse(&N, TAIL_LE, pl, &z)) return fail("Math ERROR", NULL, 5);
        x = mu + z * sg;
        char ps[32], pls[32], zs[32], xs[32];
        nb(p, gv ? 5 : 10, ps); nb(pl, gv ? 5 : 10, pls); nb(z, 5, zs); nb(x, 5, xs);
        head(ch[4] ? "x with P(X>x) given" : "x with P(X<x) given");
        if(ch[4]) { sy("P(X>x)=%s, so P(X<x)=%s", ps, pls); }
        sy("Inverse normal: P(Z<z)=%s, z=%s", pls, zs);
        sy("x=" MU "+z" SIG "=%s%s%s" "\xa9" "%s=%s", A1, *zs == '-' || *zs == '\x87' ? "" : "+", zs, B1, xs);
        dec_answer(lab("x="), "x=", x);
        any = true;
    }
    /* V110MATHS3: the curve: "Label the values 50 and 54 on the horizontal axis" (7357/3 Jun24 Q17a), and P(X=a), P(X is not a)
       (Jun23 Q14a) */
    if(a[5][0]) part++;
    head("The curve");
    nb(mu, 5, A1); nb(mu - sg, 5, C1); nb(mu + sg, 5, D1);
    sy("Highest at the mean: " MU "=%s", A1);
    sy("Changes its bend (inflection) at " MU "-" SIG "=%s and " MU "+" SIG "=%s", C1, D1);
    sy("P(X<%s)=0.5", A1);
    line("P(X=a)=0 for one value a, P(X" NE "a)=1: X is continuous,", false);
    line("so " LE " and < give the same", false);
    /* (7357/3 Jun25 Q14, Q18a) */
    sy("About 95%% is within 2" SIG ": %E to %E", mu - 2 * sg, mu + 2 * sg);
    nb(2 * 0.6744897502 * sg, 4, A1);
    sy("Quartiles (z=-0.6745, 0.6745): %D and %D", mu - 0.6744897502 * sg, mu + 0.6744897502 * sg);
    sy("Interquartile range=%F-%F=%s", mu + 0.6744897502 * sg, mu - 0.6744897502 * sg, A1);
    nb(mu, 5, A1); nb(mu - sg, 5, C1); nb(mu + sg, 5, D1);
    if(!any && part == 'a') { snprintf(t, sizeof t, "Middle: %s", A1); answer_text(lab(t)); snprintf(t, sizeof t, "Inflection: %s, %s", C1, D1); answer_text(t); }
    return true;
}

//--- Mechanics: the Formula Solver's engine ---------------------------------------------------

/* map[i]: the Formula Solver field that this form's field i is (-1: none) */
static int mech_none = -1;              /* V110AUDITMATHS: a field left empty that is taken as 0 (t_slope's P) */
static char const *mech_note;           /* ... and a line under the first heading */
bool t_mech(A, int form, signed char const *map, int nmap)
{
    LATE(formula);      /* (xf_forms is in that part: parts.h) */
    if(!PART_IS_OPEN(formula)) return fail("Memory ERROR", NULL, -1);
    xf_form_t const *F = &xf_forms[form];
    double kn[XF_MAXF];
    for(int i = 0; i < F->nf; i++) kn[i] = F->f[i].def == XF_ZERO ? 0 : F->f[i].def == XF_NINE8 ? 9.8 : NAN;
    if(mech_none >= 0) kn[mech_none] = 0;
    int given = 0;
    for(int i = 0; i < nmap; i++) {
        int j = map[i];
        if(j < 0 || !a[i][0]) continue;
        double v;
        if(!value_of(a[i], &v, i, "A number")) return false;
        kn[j] = v;
        if(F->f[j].def == XF_EMPTY) given++;
    }
    int unknown = 0;
    for(int i = 0; i < F->nf; i++) if(isnan(kn[i])) unknown++;
    if(!unknown) return fail("Missing Value", "Leave empty what to find", -1);
    if(!cas_ready()) return false;
    uint16_t (*out)[XF_MAXF] = malloc(XF_SOLS * sizeof *out);
    if(!out) return fail("Memory ERROR", NULL, -1);
    int n = 0, rc = xf_solve_sym(form, kn, NULL, out, &n);
    if(rc != XF_OK) {
        free(out);
        cas_work_reset();
        double (*sol)[XF_MAXF] = malloc(XF_SOLS * sizeof *sol);
        if(!sol) return fail("Memory ERROR", NULL, -1);
        rc = xf_solve_any(form, kn, sol, &n);
        if(rc != XF_OK) {
            free(sol);
            return fail(rc == XF_NOT_ENOUGH ? "Missing Value" : "Math ERROR",
                        rc == XF_NOT_ENOUGH ? "Not enough given to find it" : rc == XF_NO_SOLUTION ? "No solution: check the values" : "No exact working found", -1);
        }
        /* numbers the exact engine can't write steps for (a speed typed as √(40²+25²), AQA 7357/2 Jun25 Q14):
           the Formula Solver's own numeric answers, and the Working says there are no steps */
        head("Find the unknowns");
        if(mech_note) line(mech_note, false);
        line("No steps for these numbers: the", false);
        line("values are the Formula Solver's", false);
        for(int k = 0; k < n; k++) {
            if(n > 1) { char s[24]; snprintf(s, sizeof s, "Solution %d:", k + 1); answer_text(s); }
            bool firstrow = true;
            for(int i = 0; i < F->nf; i++) {
                if(!isnan(kn[i]) || !isfinite(sol[k][i])) continue;
                char l[100], v[40], pl[6];
                snprintf(pl, sizeof pl, "(%c) ", part);
                fmt_acc(sol[k][i], v, sizeof v);
                { char key[16]; snprintf(key, sizeof key, "%s=", F->f[i].name); if(k == 0) carry_num(key, sol[k][i]); }
                char const *u = form == 16 && i == 6 ? "(one sector)" : F->f[i].unit ? F->f[i].unit : "";      /* EDXFIX5: the perimeter of what */
                snprintf(l, sizeof l, "%s%s=%s%s%s", firstrow && k == 0 ? pl : "", F->f[i].name, v, *u ? " " : "", u);
                answer_text(l);
                line(l + (firstrow && k == 0 ? 4 : 0), false);
                firstrow = false;
            }
        }
        free(sol);
        return true;
    }
    char h[80] = "Find ";
    bool first = true;
    for(int i = 0; i < F->nf; i++) if(isnan(kn[i]) && strlen(h) + strlen(F->f[i].name) + 3 < sizeof h) {
        if(!first) strcat(h, ", ");
        strcat(h, F->f[i].name);
        first = false;
    }
    head(h);
    if(mech_note) line(mech_note, false);
    take();
    for(int k = 0; k < n; k++) {
        if(n > 1) { char s[24]; snprintf(s, sizeof s, "Solution %d:", k + 1); answer_text(s); }
        bool firstrow = true;
        for(int i = 0; i < F->nf; i++) {
            if(!isnan(kn[i]) || !out[k][i]) continue;
            /* as the mark scheme writes a mechanics answer: a decimal with its unit (s=14.85 m, not 297/20;
               R=177.6385823 N, not 196cos(5π/36)) */
            char l[100], v[40], pl[6];
            snprintf(pl, sizeof pl, "(%c) ", part);
            double d = cas_eval(out[k][i], NULL);
            if(isfinite(d)) { fmt_acc(d, v, sizeof v); char key[16]; snprintf(key, sizeof key, "%s=", F->f[i].name); if(k == 0) carry_num(key, d); }
            else { expr_t *e = m2_new(NULL, 0, false); v[0] = 0; if(e) { cas_show(out[k][i], e); m2_to_linear(e, v, sizeof v); m2_free(e); } }
            char const *u = form == 16 && i == 6 ? "(one sector)" : F->f[i].unit ? F->f[i].unit : "";
            snprintf(l, sizeof l, "%s%s=%s%s%s", firstrow && k == 0 ? pl : "", F->f[i].name, v, *u && strcmp(u, DEG) ? " " : "", u);
            answer_text(l);
            firstrow = false;
        }
    }
    free(out);
    (void)given;
    return true;
}

static signed char const map_suvat[] = { 0, 1, 2, 3, 4 };                 /* s u v a t */
static signed char const map_slope[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };     /* angle m g mu P a R F alpha (then Moving:) */
/* V110AUDITMATHS: Forces on a Slope. Moving: From rest (the default): which way it goes is worked out, as
   friction acts against it (it was taken as moving up, so a block sliding down a rough slope got a wrong a);
   when friction can hold it, it stays at rest. P left empty and not findable: no pull. */
static bool t_slope(A, uint8_t const *ch)
{
    enum { T, M, G, Q, P, AC, R, F, B };
    double kn[XF_MAXF];
    LATE(formula);
    if(!PART_IS_OPEN(formula)) return fail("Memory ERROR", NULL, -1);
    xf_form_t const *fm = &xf_forms[2];
    for(int i = 0; i < fm->nf; i++) kn[i] = fm->f[i].def == XF_ZERO ? 0 : fm->f[i].def == XF_NINE8 ? 9.8 : NAN;
    for(int i = 0; i < 9; i++) if(a[i][0] && !value_of(a[i], &kn[i], i, "A number")) return false;
    double (*sol)[XF_MAXF] = malloc(XF_SOLS * sizeof *sol);
    if(!sol) return fail("Memory ERROR", NULL, -1);
    int n = 0, rc[2], form = ch[9] == 2 ? 3 : 2;
    double v[2][XF_MAXF];
    bool none = false;
    for(int k = 0; k < 2; k++) {                /* k 0: it moves up the slope, 1: down it */
        rc[k] = xf_solve_any(2 + k, kn, sol, &n);
        if(rc[k] == XF_NOT_ENOUGH && isnan(kn[P])) { kn[P] = 0; none = true; k = -1; continue; }
        for(int i = 0; i < fm->nf; i++) v[k][i] = isnan(kn[i]) && rc[k] == XF_OK ? sol[0][i] : kn[i];
    }
    free(sol);
    if(kn[P] == 0) NOT_USED(B);
    bool up = rc[0] == XF_OK, down = rc[1] == XF_OK, rest = false;
    if(ch[9] == 0) {
        if(!isnan(kn[AC])) form = kn[AC] > 0 ? 2 : kn[AC] < 0 ? 3 : up ? 2 : 3;
        else if(up && v[0][AC] > 1e-9) form = 2;
        else if(down && v[1][AC] < -1e-9) form = 3;
        else if((up || down) && !isnan(kn[Q])) rest = true;
        if(!rest && !(form == 2 ? up : down) && (up || down)) form = up ? 2 : 3;
    }
    if(!rest) {
        mech_none = none ? P : -1;
        mech_note = !(form == 2 ? up : down) || kn[Q] == 0 ? NULL
                    : !isnan(kn[AC]) && kn[AC] == 0
                      ? (kn[T] == 0 ? "About to move: friction acts against it" : form == 2 ? "About to move up the slope: friction acts down it" : "About to move down the slope: friction acts up it")
                      : kn[T] == 0 ? "It moves: friction acts against it" : form == 2 ? "It moves up the slope: friction acts down it" : "It moves down the slope: friction acts up it";
        bool ok = t_mech(a, form, map_slope, 9);
        if(kn[P] == 0) NOT_USED(B);
        if(ok && isnan(kn[AC]) && fabs(v[form - 2][AC]) < 1e-9) answer_text("a=0: constant speed");
        mech_none = -1;
        mech_note = NULL;
        return ok;
    }
    double const *w = v[up ? 0 : 1];
    double rad = 3.14159265358979323846 / 180, net = w[P] * cos(w[B] * rad) - w[M] * w[G] * sin(w[T] * rad);
    if(fabs(net) < 1e-9) net = 0;
    char l[120], r[40], q[40], f[40];
    fmt_acc(w[R], r, sizeof r); fmt_acc(w[Q] * w[R], q, sizeof q); fmt_acc(fabs(net), f, sizeof f);
    bool pull = w[P] != 0, tilt = pull && w[B] != 0;
    head("Does it move?");
    sy("R = mg cos " THETA "%s = %s N", tilt ? " - P sin " AL : "", r);
    sy("Friction can be up to " MU "R = %s N", q);
    sy("At rest: F = %s = %s N", !pull ? "mg sin " THETA : net > 0 ? (tilt ? "P cos " AL " - mg sin " THETA : "P - mg sin " THETA)
             : tilt ? "mg sin " THETA " - P cos " AL : "mg sin " THETA " - P", f);
    line("Friction can hold it: it stays at rest", false);
    answer_text("(a) At rest: a=0");
    snprintf(l, sizeof l, "R=%s N", r); answer_text(l);
    snprintf(l, sizeof l, "F=%s N", f); answer_text(l);
    carry_num("a=", 0);
    return true;
}
static signed char const map_proj[] = { 0, 1, -1, -1, 2, 3, 4, 5, 6, 7 };   /* (Across, Up: t_proj) */

/* A projectile whose velocity is given as a column (AQA 7357/2 Jun25 Q14: (40, 25) m/s from 2.5 m up):
   across and up worked apart, as the mark scheme does (v\xe5\xc2=25\xe5\xc2+2(\x879.8)(\x872.5)=674, speed=\x86(40\xe5\xc2+674)=47.7) */
static bool t_proj(A)
{
    if(!a[2][0] && !a[3][0]) return t_mech(a, 1, map_proj, 10);
    if(a[0][0] || a[1][0]) return fail("Too Many Values", "U and " THETA ", or Across and Up:\nnot both", a[0][0] ? 0 : 1);
    for(int i = 6; i < 10; i++) if(a[i][0]) return fail("Too Many Values", "With Across and Up, leave t,\nR, H and V empty: all are found", i);
    double ux = 0, uy = 0, h = 0, g = 9.8;
    if(a[2][0] && !value_of(a[2], &ux, 2, "A number")) return false;
    if(a[3][0] && !value_of(a[3], &uy, 3, "A number")) return false;
    if(a[4][0] && !value_of(a[4], &h, 4, "A number")) return false;
    if(a[5][0] && !value_of(a[5], &g, 5, "g: more than 0")) return false;
    if(!(g > 0)) return fail("Range ERROR", "g: more than 0", 5);
    double D = uy * uy + 2 * g * h;
    if(!(D >= 0)) return fail("Math ERROR", "It never comes down that far", 4);
    double t = (uy + sqrt(D)) / g, R = ux * t, vy2 = D, V = sqrt(ux * ux + vy2);
    if(!(t > 0)) return fail("Math ERROR", "No time in the air: check the values", 3);
    char l[160], sx[40], sy[40], sg[40], sh[40], st[40], sv[40], s2[40];
    nb(ux, 10, sx); nb(uy, 10, sy); nb(g, 10, sg); nb(-h, 10, sh);
    line("Across and up, apart", true);
    snprintf(l, sizeof l, "Across: %s m/s all the way (no force)", sx); line(l, false);
    snprintf(l, sizeof l, "Up: u=%s, a=" "\x87" "%s, s=%s at landing", sy, sg, sh); line(l, false);
    head("Time in the air: s=ut+at" SQ DIV "2");
    nb(g / 2, 10, s2);
    snprintf(l, sizeof l, "%s=%st" "\x87" "%st" SQ, sh, sy, s2); line(l, false);
    nb(t, 10, st);
    snprintf(l, sizeof l, "t=%s s (the root more than 0)", st); line(l, false);
    ans_num("t=", t, "s");
    part_head("Range: across" "\xa9" "t");
    fmt_acc(R, sv, sizeof sv);
    snprintf(l, sizeof l, "R=%s" "\xa9" "%s=%s m", sx, st, sv); line(l, false);
    ans_num("R=", R, "m");
    next_part();
    if(uy > 0) {
        double H = h + uy * uy / (2 * g);
        head("Greatest height: v=0 going up");
        snprintf(l, sizeof l, "0=%s" SQ "+2(" "\x87" "%s)s", sy, sg); line(l, false);
        nb(uy * uy / (2 * g), 10, sv);
        snprintf(l, sizeof l, "s=%s m above the start", sv); line(l, false);
        fmt_acc(H, sv, sizeof sv);
        if(h != 0) { snprintf(l, sizeof l, "H=%s m above where it lands", sv); line(l, false); }
        ans_num("H=", H, "m");
        next_part();
    }
    head("Landing speed: v" SQ "=u" SQ "+2as");
    char sy2[40];
    sq_txt(uy, sy2, sizeof sy2);
    nb(vy2, 10, sv);
    snprintf(l, sizeof l, "Up: v" SQ "=%s+2(" "\x87" "%s)(%s)=%s", sy2, sg, sh, sv); line(l, false);
    sq_txt(ux, s2, sizeof s2);
    fmt_acc(V, st, sizeof st);
    snprintf(l, sizeof l, "Speed=" ROOT "(%s+%s)=%s m/s", s2, sv, st); line(l, false);
    acc_line("V=", V, "m/s");
    ans_num("V=", V, "m/s");
    carry_num("t=", t); carry_num("V=", V);
    return true;
}


//--- V1SOLVE2: accuracy, labels, carry ------------------------------------------------------

/* the answers to the accuracy asked (xs_acc: the form's Accuracy: row) */
int xs_acc;
static char const *const acc_name[] = { "", "3 s.f.", "4 s.f.", "5 s.f.", "1 d.p.", "2 d.p.", "3 d.p.", "4 d.p.", "5 d.p.", "2 s.f." };
/* V110EDEXCEL: 3 s.f. is that board's own setting ("Inexact answers should be given to three significant figures"):
   an answer that is exact as it is (a whole number, 2.5) is not rounded or given zeros */
static bool acc_exact(double v)
{
    if(!board()->edx || xs_acc != 1) return false;
    double k = v * (fabs(v) < 1 ? 1000 : fabs(v) < 10 ? 100 : fabs(v) < 100 ? 10 : 1);
    return fabs(k - round(k)) < 1e-9 * (1 + fabs(k));
}
/* a bearing's three figures: 45 is 045 */
char const *brg0(char const *s) { size_t k = strcspn(s, "."); return k < 3 ? "00" + k - 1 : ""; }
void fmt_acc(double v, char *out, int size)
{
    if(xs_acc <= 0 || xs_acc > 9 || !isfinite(v) || acc_exact(v)) { num(v, 10, out, size); return; }
    v *= HALF_UP;                           /* 11.25 to 3 s.f. is 11.3, 9.995 is 10.0 */
    int d;
    if(xs_acc <= 3 || xs_acc == 9) {        /* V110MATHS2: 9: 2 s.f. (g=9.8) */
        int sig = xs_acc == 9 ? 2 : xs_acc + 2;
        if(v == 0) d = sig - 1;
        else {
            int e = (int)floor(log10(fabs(v)));
            d = sig - 1 - e;
            double r = round(v * pow(10, d)) / pow(10, d);   /* 9.996 to 3 s.f. is 10.0 */
            if(r != 0 && (int)floor(log10(fabs(r)) + 1e-12) > e) d--;
        }
    }
    else d = xs_acc - 3;
    char f[12];
    if(d > 0) {
        if(d > 12) d = 12;
        snprintf(f, sizeof f, "%%.%df", d);
        snprintf(out, size, f, v);
    }
    else { double p = pow(10, -d); snprintf(out, size, "%.0f", round(v / p) * p); }
    if(strtod(out, NULL) == 0 && fabs(v) >= 1e-12) { num(v, 3, out, size); return; }    /* (never 0 for what isn't) */
    if(out[0] == '-' && strtod(out, NULL) == 0) memmove(out, out + 1, strlen(out));
    for(char *p = out; *p; p++) if(*p == '-') *p = '\x87';
}
/* "(c) " before a part's first answer only */
bool np_used;
char const *plab(char const *t)
{
    static char b[2][100];
    static int k;
    k ^= 1;
    if(np_used) snprintf(b[k], sizeof b[k], "%s", t);
    else snprintf(b[k], sizeof b[k], "(%c) %s", part, t);
    np_used = true;
    return b[k];
}
void next_part(void) { part++; np_used = false; }
/* an answer row; with "(b) " in front of its label: a part's first, or every one */
void val_p(char const *l, cx v) { S->value(plab(l), v); }
void val_l(char const *l, cx v) { S->value(lab(l), v); }
void part_head(char const *t) { next_part(); head(t); }
void answer_p(char const *t) { answer_text(plab(t)); }
/* an answer row "(b) a=1.2 m/s²" to the accuracy asked; and the Working's "= 1.91322 (5 d.p.)" */
void ans_num(char const *name, double v, char const *unit)
{
    char n[40];
    fmt_acc(v, n, sizeof n);
    an("%s%s%s%s", name, n, unit && *unit ? " " : "", unit ? unit : "");
}
void acc_line(char const *name, double v, char const *unit)
{
    if(xs_acc <= 0 || xs_acc > 9 || acc_exact(v)) return;
    char n[40];
    fmt_acc(v, n, sizeof n);
    sy("%s%s%s%s (%s)", name, n, unit && *unit ? " " : "", unit ? unit : "", acc_name[xs_acc]);
}

/* parts that are another type: what the next type may take */
#define NCARRY 24
static struct { char key[12]; expr_t *e; } cy[NCARRY];
static int ncy;
void xs_carry_clear(void) { for(int i = 0; i < ncy; i++) m2_free(cy[i].e); ncy = 0; }
/* V200AQAMATHS: HOME: only the curve goes on to the next part's type (parts (b) and (c) are found from HOME, and the curve is
   the longest thing to type). Not the numbers: an old one in an empty field would be read as given. false: there is none */
bool xs_carry_curve(void)
{
    int k = 0;
    for(int i = 0; i < ncy; i++) if(strcmp(cy[i].key, "curve")) m2_free(cy[i].e); else cy[k++] = cy[i];
    ncy = k;
    return k > 0;
}
static int carry_at(char const *key) { for(int i = 0; i < ncy; i++) if(!strcmp(cy[i].key, key)) return i; return -1; }
static void carry_e(char const *key, expr_t *e, bool given)      /* (takes e) */
{
    int i = carry_at(key);
    if(i >= 0) { if(given) { m2_free(e); return; } m2_free(cy[i].e); }
    else { if(ncy >= NCARRY) { m2_free(e); return; } i = ncy++; }
    snprintf(cy[i].key, sizeof cy[i].key, "%s", key);
    cy[i].e = e;
}
void carry(char const *key, cx v)
{
    expr_t *e = v ? m2_new(NULL, 0, false) : NULL;
    if(!e) return;
    bool low = cas_show_lower;
    cas_show_lower = true;
    cas_show(v, e);
    cas_show_lower = low;
    carry_e(key, e, false);
}
void carry_num(char const *key, double v)
{
    char t[40];
    nb(v, 10, t);
    expr_t *e = text_row(t);
    if(e) carry_e(key, e, false);
}
void xs_carry_given(char const *key, expr_t const *e)
{
    expr_t *c = key && e ? m2_copy(e, NULL, 0) : NULL;
    if(c) carry_e(key, c, true);
}
expr_t const *xs_carry_find(char const *key) { int i = key ? carry_at(key) : -1; return i >= 0 ? cy[i].e : NULL; }
/* the same thing in two types: the curve (Stationary Points, Tangent, Area), a tangent as Area's line, the
   motion's s, u, v, a, t, m, mu, g, a binomial's n and p, a normal's mean and SD. Nothing else is taken:
   a number with another meaning would give a wrong answer */
char const *xs_carry_key(int t, char const *name)
{
    static char const *const mech[] = { "s=", "u=", "v=", "a=", "t=", "m=", "\xe6\x4b=", "g=" };
    switch(t) {
    case XS_STAT: case XS_TANGENT: case XS_AREA:
        return !strcmp(name, "Curve y=") ? "curve" : !strcmp(name, "Line y=") ? "line" : NULL;
    case XS_CHORD: case XS_ROOT: case XS_PARTS: case XS_SUBST: case XS_FUNC: case XS_FACTOR:       /* V200AQAMATHS */
        return !strcmp(name, "Curve y=") || !strcmp(name, "f(x)=") || !strcmp(name, "p(x)=") ? "curve" : NULL;
    case XS_SUVAT: case XS_SLOPE: case XS_CONNECT: case XS_FMA:
        for(unsigned i = 0; i < sizeof mech / sizeof *mech; i++) if(!strcmp(name, mech[i])) return mech[i];
        return NULL;
    case XS_BDIST: case XS_BTEST:
        return !strcmp(name, "n=") ? "n=" : !strcmp(name, "p=") ? "p=" : NULL;
    case XS_NORMAL: case XS_NTEST:
        return strstr(name, MU "=") ? "mu" : strstr(name, SIG "=") ? "sigma" : NULL;
    }
    return NULL;
}

/* a differential equation's letters, from its Rate: choice (XS_DE_RATES' order) */
static char const *const de_dep[] = { "y", "y", "x", "h", "P", "V", "N", "A", "m", "r", "t", THETA };
static char const *const de_ind[] = { "x", "t", "t", "t", "t", "t", "t", "t", "t", "t", "x", "t" };
char const *de_letter(int k, bool ind) { return (ind ? de_ind : de_dep)[k]; }
int de_sym(char const *l)
{
    if(!strcmp(l, "x")) return S_X;
    if(!strcmp(l, THETA)) return S_THETA;
    char c = l[0];
    return c >= 'a' && c <= 'z' ? c - 'a' : c - 'A';
}
/* Exponential Model's From: 0 two points, 1 the line, 2 half-life, 3 doubling, 4 a % change; Edexcel's 5 points on the
   log graph, 6 a start and a rate */
static int model_from(uint8_t const *ch)
{
    static uint8_t const e[] = { 0, 1, 5, 6, 2, 3, 4 };
    return board()->edx ? e[ch[1] < 7 ? ch[1] : 0] : ch[1];
}
char const *xs_field_name(int t, int i, uint8_t const *ch)
{
    static char b[24];
    if(t == XS_DE && i == 1) {
        int k = ch[0] < 12 ? ch[0] : 0;
        snprintf(b, sizeof b, "Times d%s/d%s=", de_dep[k], de_ind[k]);
        return b;
    }
    if(t == XS_DE && i) i--;                /* (the rows after it, as they were) */
    if(t == XS_DE && i >= 5 - !board()->edx && i <= 8) {
        int k = ch[0] < 12 ? ch[0] : 0;
        if(!board()->edx) snprintf(b, sizeof b, "%s when %s=", i == 4 ? de_dep[k] : de_ind[k], i == 4 ? de_ind[k] : de_dep[k]);     /* V110MATHS2 */
        else if(i == 6) snprintf(b, sizeof b, "%s=", de_dep[k]);
        else snprintf(b, sizeof b, i == 5 ? "and when %s=" : i == 7 ? "Find %s when %s=" : "Find %s when %s=", i == 8 ? de_dep[k] : de_ind[k], i == 8 ? de_ind[k] : de_dep[k]);
        return b;
    }
    if(t == XS_DE && i >= 1 && i <= 3) {
        int k = ch[0] < 12 ? ch[0] : 0;
        if(i == 1) snprintf(b, sizeof b, "d%s/d%s=", de_dep[k], de_ind[k]);
        else if(i == 2) snprintf(b, sizeof b, "When %s=", de_ind[k]);
        else snprintf(b, sizeof b, "%s=", de_dep[k]);
        return b;
    }
    if(t == XS_FDE && i) {                  /* V110FMPURE */
        int k = ch[0] < 12 ? ch[0] : 0;
        char const *d = de_dep[k], *v = de_ind[k];
        if(i == 1) snprintf(b, sizeof b, "d" SQ "%s/d%s" SQ " \xa9", d, v);
        else if(i == 2) snprintf(b, sizeof b, "d%s/d%s \xa9", d, v);
        else if(i == 3) snprintf(b, sizeof b, "%s \xa9", d);
        else if(i == 5) snprintf(b, sizeof b, "When %s=", v);
        else if(i == 6) snprintf(b, sizeof b, "%s=", d);
        else if(i == 7) snprintf(b, sizeof b, "d%s/d%s=", d, v);
        else if(i == 8) snprintf(b, sizeof b, "For large %s:", v);
        else if(i == 9) snprintf(b, sizeof b, "Value at %s=", v);
        return i == 4 ? NULL : b;
    }
    if(t == XS_OPT && i == 1) {
        static char const *const nm[] = { "Radius=", "Radius=", "Perimeter=", "Surface area=", "Volume=",
            "Area of metal=", "Volume=", "Surface area=", "Volume=", "Area of card=", "Volume=", "Radius=", "Radius=", "Given=" };
        return nm[ch[0] < 14 ? ch[0] : 13];
    }
    if(t >= XS_IMAGE && t <= XS_EPROOF) return xa_calls.field_name(t - XS_IMAGE, i, ch);
    if(t == XS_MODEL && !board()->edx && ch[1] == 5 && i >= 3 && i <= 6) {   /* points read off the graph of the logs (AQA 7357/3 Jun22 Q7a) */
        snprintf(b, sizeof b, "%s%s%s=", i & 1 && ch[0] != 2 ? "" : ch[2] ? "log " : "ln ", i & 1 ? "x" : "y", i <= 4 ? S1 : S2);
        return b;
    }
    if((t == XS_STAT || t == XS_TANGENT) && !i && board()->edx) return ch[t == XS_STAT ? 1 : 3] == 1 ? "dy/dx=" : NULL;      /* EDXCALC */
    if(t == XS_SUBST && i == 2 && board()->edx) return ch[1] == 1 ? "x=" : "u=";
    if(t == XS_MODEL && model_from(ch) >= 2 && model_from(ch) <= 4 && (i == 4 || i == 5)) return i == 4 ? "Start y=" : model_from(ch) == 4 ? "% change=" : model_from(ch) == 2 ? "Half-life=" : "Doubles in=";      /* V110MATHS2 */
    if(t == XS_MOMENTS && ch[0] == 1) {     /* V110MATHS2: given as weights */
        static char const *const nm[] = { "Beam's weight=", "Load 1 weight=", "Load 2 weight=" };
        return i == 2 ? nm[0] : i == 5 ? nm[1] : i == 7 ? nm[2] : NULL;
    }
    if(t == XS_FMA && !board()->edx && ch[0] && i >= 1 && i <= 6) {
        snprintf(b, sizeof b, "F%s %s=", i <= 2 ? S1 : i <= 4 ? S2 : "\xe5\xd3", i & 1 ? "size" : ch[0] == 1 ? "bearing" : "angle");
        return b;
    }
    if(t == XS_SEQ && ch[0] >= 2 && i >= 3 && i <= 5) return i == 3 ? "1st term=" : i == 4 ? "2nd term=" : "3rd term=";
    if(t == XS_VECT && board()->edx && ch[0] && i && i % 4 == 1) return i == 1 ? "Vector AB" : i == 5 ? ch[0] == 1 ? "Vector BC" : "Vector AC" : "(not used)";     /* EDXFIX2 */
    if(t == XS_VARACC && i == 1) return ch[0] == 0 ? "s=" : ch[0] == 1 ? "v=" : "a=";
    return NULL;
}
/* V110MATHS2: what field i's empty box says where that depends on a choice; NULL: its own */
char const *xs_field_tag(int t, int i, uint8_t const *ch)
{
    if(t == XS_MODEL && !board()->edx && ch[1] == 5) return i >= 3 && i <= 6 ? "?" : i == 7 || i == 8 ? "(not used)" : NULL;
    if(t == XS_MODEL && model_from(ch) >= 2 && model_from(ch) <= 4 && i >= 3 && i <= 8) return i == 4 ? (model_from(ch) == 4 ? "?" : "(empty: 100%)") : i == 5 ? (model_from(ch) == 4 ? "(up 5, down -5)" : "(a time)") : "(not used)";
    if(t == XS_MODEL && ch[1] == 1 && i >= 3 && i <= 6) return "(not used)";
    if(t == XS_FMA && !board()->edx && ch[0] && i >= 1 && i <= 6) return i & 1 ? "(empty: none)" : "(degrees)";
    if(t == XS_SEQ && ch[0] >= 2) return i >= 3 && i <= 5 ? "?" : "(not used)";
    if(t == XS_VECT && board()->edx && ch[0] && i > 8) return "(not used)";      /* EDXFIX2 */
    if(t == XS_SEQ && ch[0] == 1 && i < 7) return "(not used)";
    /* V200FMOPTS: the rows each choice uses, a bit for a row */
    static struct { uint8_t t, c; uint16_t rows; } const use[] = {
        { XS_FSURF, 0, 0x03 }, { XS_FSURF, 1, 0x27 }, { XS_FSURF, 2, 0x13 }, { XS_FSURF, 3, 0x0b },
        { XS_FGRP, 0, 0x07 }, { XS_FGRP, 1, 0x07 }, { XS_FGRP, 2, 0x0f }, { XS_FGRP, 3, 0xff5 }, { XS_FGRP, 4, 0x03 }, { XS_FGRP, 5, 0x03 },
        { XS_FCNT, 0, 0x03 }, { XS_FCNT, 1, 0x0b }, { XS_FCNT, 2, 0x0b }, { XS_FCNT, 3, 0x03 }, { XS_FCNT, 4, 0x37 }, { XS_FCNT, 5, 0x07 }, { XS_FCNT, 6, 0x13 },
        { XS_FCNB, 0, 0x3f }, { XS_FCNB, 2, 0x33 }, { XS_NPOL, 1, 0x0f },
        { XS_NITR, 0, 0x5f }, { XS_NITR, 1, 0x5f }, { XS_NITR, 2, 0x5f }, { XS_NITR, 3, 0x57 }, { XS_NITR, 4, 0x57 }, { XS_NITR, 5, 0x77 },
        { XS_NERR, 0, 0x07 }, { XS_NERR, 1, 0x19 }, { XS_NERR, 2, 0xe1 },
        { XS_SPGF, 0, 0xf3 }, { XS_SPGF, 1, 0xfd }, { XS_SPGF, 2, 0xf9 }, { XS_SPGF, 3, 0xf9 }, { XS_SPGF, 4, 0xfd }, { XS_SPGF, 5, 0xf5 },
        { XS_SVAR, 0, 0x71f }, { XS_SVAR, 1, 0x7ef }, { XS_SRANK, 0, 0x1f7 }, { XS_SRANK, 1, 0x1df }, { XS_SESTM, 0, 0x21f }, { XS_SESTM, 1, 0x1e1 },
        { XS_FPTEST, 0, 0x7ff }, { XS_FPTEST, 1, 0x7ff }, { XS_FPTEST, 3, 0x7ff }, { XS_FPTEST, 4, 0x7ff },
        { XS_MSUC, 0, 0x8ff }, { XS_MSUC, 1, 0xf3f }, { XS_MWALL, 0, 0xfffd }, { XS_MWALL, 1, 0xfffd }, { XS_MWALL, 2, 0x8077 }, { XS_MCOMC, 3, 0xd0d },
        { XS_FEUL, 0, 0x3f }, { XS_FEUL, 1, 0x3f }, { XS_FEUL, 2, 0xff }, { XS_FEUL, 3, 0x3f }, { XS_FEUL, 4, 0x3f } };
    for(unsigned k = 0; k < sizeof use / sizeof *use; k++) if(use[k].t == t && use[k].c == ch[0] && !(use[k].rows >> i & 1)) return "(not used)";
    if(t == XS_FBASE && !ch[3] && i == 4) return "(not used)";
    if(t == XS_FGRP && i == 1) return ch[0] == 2 ? "(empty: no mod n)" : "?";
    return NULL;
}
/* the CAS's x and y in a row as the question's letters (all of the row: its words are written without them) */
void map_xy(expr_t *e, char const *dep, char const *ind)
{
    if(!e) return;
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->kind != IT_CHAR) { map_xy(it->a, dep, ind); map_xy(it->b, dep, ind); map_xy(it->c, dep, ind); map_xy(it->d, dep, ind); continue; }
        if(i && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code >= 'A' && e->it[i - 1].code <= 'Z') continue;      /* "By parts" */
        char const *to = it->code == 'x' || it->code == 0x90 ? ind : it->code == 'y' || it->code == 'Y' ? dep : NULL;
        if(!to) continue;
        it->code = (uint8_t)to[0] == 0xe6 ? 0xe600 | (uint8_t)to[1] : (uint8_t)to[0];
    }
}
char const *map_dep, *map_ind;
void take_mapped(void)
{
    bool low = cas_show_lower;
    cas_show_lower = true;
    cas_render_work();
    cas_show_lower = low;
    for(int i = 0; i < cas_work_nrows; i++) { if(map_dep) map_xy(cas_work_rows[i], map_dep, map_ind); xsi_row(cas_work_rows[i], false); }
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    cas_work_reset();
}
/* an answer row label + v (shown), its letters mapped */
void value_mapped(char const *l, cx v)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    bool low = cas_show_lower;
    cas_show_lower = true;
    cas_show(v, e);
    cas_show_lower = low;
    if(map_dep) map_xy(e, map_dep, map_ind);
    expr_t *r = text_row(l);
    if(r) { cursor_t c = { r, r->n }; m2_insert_expr(&c, e); S->shown(NULL, r); }
    m2_free(e);
}
double (ev_at)(cx f, int s1, double v1, int s2, double v2)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    if(s1 >= 0) sv[s1] = v1;
    if(s2 >= 0) sv[s2] = v2;
    return cas_eval(f, sv);
}

//--- V1SOLVE2: pure types ------------------------------------------------------------------

/* an antiderivative: the CAS's, else by parts (ln x / x², AQA 7357/2 Jun19 Q5); no + c */
cx integ(cx f, int s)
{
    cx I = cas_integrate(f, s);
    if(I && !cas_error) return I;
    cas_error = 0;
    if(s != S_X) return 0;
    bool ind = false;
    I = cas_k2(1, (cx[]){ f }, 1, &ind);
    if(!I || cas_error) { cas_error = 0; return 0; }
    I = simp_sub(I, S_C, c_int(0));
    /* checked: its derivative is f */
    for(int i = 1; i <= 3; i++) {
        double x = 0.37 * i + 0.5, h = 1e-5;
        double d = (ev_at(I, s, x + h, -1, 0) - ev_at(I, s, x - h, -1, 0)) / (2 * h), fv = ev_at(f, s, x, -1, 0);
        if(!isfinite(d) || !isfinite(fv) || fabs(d - fv) > 1e-5 * (1 + fabs(fv))) return 0;
    }
    return I;
}
/* e^(u + k ln c) as c^k e^u (h = e^(-3t/250+3ln5)+5 is 125e^(-3t/250)+5) */
static cx tidy_exp(cx e)
{
    if(!e || cas_error) return e;
    int ty = c_type(e);
    if(ty == C_ADD || ty == C_MUL) {
        cx r = ty == C_ADD ? c_int(0) : c_int(1);
        for(int i = 0; i < c_n(e); i++) r = ty == C_ADD ? c_add(r, tidy_exp(c_arg(e, i))) : c_mul(r, tidy_exp(c_arg(e, i)));
        return cas_error ? e : r;
    }
    if(ty != C_POW || c_type(c_arg(e, 0)) != C_SYM || c_kind(c_arg(e, 0)) != S_E || c_type(c_arg(e, 1)) != C_ADD) return e;
    cx x = c_arg(e, 1), rest = c_int(0), k = c_int(1);
    bool any = false;
    for(int i = 0; i < c_n(x); i++) {
        cx t = c_arg(x, i), coef = c_int(1), l = t;
        if(c_type(t) == C_MUL && c_n(t) == 2 && c_type(c_arg(t, 0)) == C_NUM) { coef = c_arg(t, 0); l = c_arg(t, 1); }
        int64_t p, q;
        if(c_type(l) == C_FN && c_kind(l) == F_LN && c_rational(c_arg(l, 0), &p, &q) && c_integer(coef, &p)) { k = c_mul(k, c_pow(c_arg(l, 0), coef)); any = true; }
        else rest = c_add(rest, t);
    }
    if(!any) return e;
    cx r = c_mul(k, c_pow(c_sym(S_E), rest));
    return cas_error ? e : r;
}

/* the stationary points could not be found: an error on their own, but the tangent at a point asked for too stays */
static bool stat_cant(bool point, char const *why)
{
    cas_work_reset();
    cas_error = 0;
    if(!point) return fail("Math ERROR", why, -1);
    answer_text(why);
    return true;
}

/* EDXFIX5: dy/dx in x alone where y is only in one tan y, sin y or cos y (9MA0/01 Oct20 Q15a: x\xe5\xc2tan y=9) */
static void in_x_alone(cx F)
{
    static uint8_t const fn[3] = { F_TAN, F_SIN, F_COS }, at0[3] = { 0, 0, 2 }, at1[3] = { 1, 2, 0 };     /* where it is 0, and 1, in pi/4 */
    int e0 = cas_error;
    cx pi4 = c_div(c_sym(S_PI), c_int(4)), one = c_int(1);
    for(int k = 0; k < 3; k++) {
        cx Fn = c_fn(fn[k], c_sym(24)), b = simp_sub(F, 24, c_mul(c_int(at0[k]), pi4));
        cx m = cas_simplify(c_sub(cas_subst(F, 24, c_mul(c_int(at1[k]), pi4)), b)), T = 0, d = 0;
        if(!cas_error && !c_is(m, 0) && c_is(cas_simplify(c_sub(F, c_add(c_mul(m, Fn), b))), 0)) T = simp_div(c_neg(b), m);
        if(!T || cas_error || c_free_of(T, S_X)) { cas_error = e0; continue; }
        cx sq = c_mul(T, T), o = k ? c_pow(c_sub(one, sq), c_rat(1, 2)) : c_add(one, sq);
        d = cas_together(simp_div(k == 2 ? c_neg(cas_diff(T, S_X)) : cas_diff(T, S_X), o));
        if(cas_error || !d) break;
        head("dy/dx in x alone");
        cas_work_text("From the curve:", "\x06" "0 = \x06" "1", (cx[]){ Fn, T }, 2);
        cas_work_text("", !k ? "sec" SQ "y = 1 + tan" SQ "y = \x06" "0" : k == 1 ? "cos y = \x86(1 - sin" SQ "y) = \x06" "0, for y from -90" DEG " to 90" DEG : "sin y = \x86(1 - cos" SQ "y) = \x06" "0, for y from 0" DEG " to 180" DEG, &o, 1);
        cas_work_text("", "dy/dx = \x06" "0", &d, 1);
        take();
        val_l("dy/dx=", d);
        next_part();
        break;
    }
    cas_error = e0;
}

/* Implicit curve: dy/dx by differentiating each term; the tangent and normal at a point; stationary points
   (dy/dx = 0: its top = 0, put into the curve) (AQA 7357/2 Jun18 Q6: (x+y-2)²=e^y-1, the point (2, 0)) */
static bool e_point(cx F, cx m, cx x0, cx y0, int again);       /* EDXCALC: x_ecalc.inc */
static bool e_given_line(A, cx F, cx D);
static bool t_implicit(A, uint8_t const *ch)
{
    char c[400], d[400];
    snprintf(c, sizeof c, "implicit(%s)", a[0]);
    if(!cmd(c, 0)) return false;
    head("dy/dx: differentiate each term");
    put_rows(0, cmd_n);
    work_answer("dy/dx=");
    put_answer(lab("dy/dx="), d, sizeof d);
    cmd_free();
    next_part();
    if(!cas_ready()) return false;
    bool ok = true;
    for(char *p = d; *p; p++) if(*p == 'y') *p = 'Y';     /* (the answer as shown: y for the CAS's Y) */
    cx E = parse(a[0], 0, &ok);
    if(!ok) return false;
    if(c_type(E) != C_REL) return fail("Syntax ERROR", "Curve: an equation, with =", 0);
    cx F = c_sub(c_arg(E, 0), c_arg(E, 1));       /* the curve: F(x, y) = 0 */
    /* (a letter in dy/dx too, x^2+y^2=Ax: the answer shows it small, which reads as another name) */
    cx Fx = cas_diff(F, S_X), Fy = cas_diff(F, 24), D;
    bool low = false;
    for(int s = 0; s < 26 && !low; s++) low = s != 24 && (!c_free_of(Fx, s) || !c_free_of(Fy, s));
    D = low ? cas_simplify(c_neg(c_div(Fx, Fy))) : parse(d, 0, &ok);
    if(!ok) return false;
    if(!D || cas_error) return fail("Math ERROR", NULL, 0);
    if(board()->edx) in_x_alone(F);
    if(board()->edx && (a[5][0] || a[6][0])) return e_given_line(a, F, D);
    /* V110MATHS2: a letter in the curve (7357/1 Jun24 Q19: "a stationary point on the y-axis. Determine the value of k") */
    int K = -1;
    for(int s = 0; s < 26 && K < 0; s++) if(s != 24 && !c_free_of(F, s)) K = s;
    if(K >= 0 && (a[1][0] || a[2][0])) {
        cx X0 = a[1][0] ? parse(a[1], 1, &ok) : 0, Y0 = a[2][0] ? parse(a[2], 2, &ok) : 0;
        if(!ok) return false;
        if(!X0 || !Y0) {
            int o = X0 ? 24 : S_X;
            cx tp = cas_top(D), g = tp && !cas_error ? simp_sub(tp, X0 ? S_X : 24, X0 ? X0 : Y0) : 0;
            if(!g || cas_error || ch[3] == 1) return fail("Missing Value", "Fill in both x and y", X0 ? 2 : 1);
            head(X0 ? "Stationary at that x: dy/dx=0" : "Stationary at that y: dy/dx=0");
            cas_work_text("dy/dx = 0 where the top is 0:", "\x06" "0 = 0", (cx[]){ g }, 1);
            cx r = c_free_of(g, o) ? 0 : zeros_of(g, o), v = 0;
            for(int i = 0; r && !cas_error && i < n_roots(r); i++) {
                cx e = root_at(r, i);
                if(isfinite(cas_eval(e, NULL)) && c_free_of(e, S_I)) { v = e; break; }
            }
            if(!v || cas_error) return fail("Math ERROR", "Can't find the point there", X0 ? 1 : 2);
            cas_work_text("So", X0 ? "y = \x06" "0" : "x = \x06" "0", (cx[]){ v }, 1);
            take();
            val_p(X0 ? "y=" : "x=", v);
            if(X0) Y0 = v; else X0 = v;
            next_part();
        }
        head("The point is on the curve");
        cx G = simp_sub(cas_subst(F, S_X, X0), 24, Y0), r = cas_error ? 0 : zeros_of(G, K);
        cas_work_reset();
        cas_work_text("", "At (\x06" "0, \x06" "1): \x06" "2 = 0", (cx[]){ X0, Y0, G }, 3);
        if(r && c_type(r) == C_LIST) r = c_n(r) ? c_arg(r, 0) : 0;
        if(r && c_type(r) == C_REL) r = c_arg(r, 1);
        if(!r || cas_error) { cas_error = 0; return fail("Math ERROR", "No value of the letter fits", 1); }
        char l[24];
        snprintf(l, sizeof l, "%c = \x06" "0", 'a' + K);
        cas_work_text("", l, (cx[]){ r }, 1);
        take();
        snprintf(l, sizeof l, "%c=", 'a' + K);
        val_p(l, r);
        return true;
    }
    /* V110MATHS3: only x or only y given (7357/3 Jun19 Q9b(iii), "when y = 1"): the curve gives the other */
    cx P[6][2];
    int npt = 0;
    if(a[1][0] && a[2][0]) { P[0][0] = parse(a[1], 1, &ok); P[0][1] = parse(a[2], 2, &ok); npt = 1; if(!ok) return false; }
    else if(a[1][0] || a[2][0]) {
        int g = a[1][0] ? 1 : 2, sv = g == 1 ? S_X : 24, so = g == 1 ? 24 : S_X;
        cx gv = parse(a[g], g, &ok);
        if(!ok) return false;
        cx L = simp_sub(F, sv, gv), r = cas_error ? 0 : zeros_of(L, so);
        if(!r || cas_error) return fail("Math ERROR", g == 1 ? "Can't find y: fill it in" : "Can't find x: fill it in", 3 - g);
        head(g == 1 ? "y at that x" : "x at that y");
        cas_work_text("", g == 1 ? "x = \x06" "0 in the curve: \x06" "1 = 0" : "y = \x06" "0 in the curve: \x06" "1 = 0", (cx[]){ gv, cas_expand(L) }, 2);
        for(int i = 0, n = n_roots(r); i < n && npt < 6; i++) {
            cx q = root_at(r, i);
            if(!isfinite(cas_eval(q, NULL)) || !c_free_of(q, S_I)) continue;
            cas_work_text("", g == 1 ? "y = \x06" "0" : "x = \x06" "0", &q, 1);
            P[npt][0] = g == 1 ? gv : q; P[npt++][1] = g == 1 ? q : gv;
        }
        if(!npt) return fail("No Solution", "The curve has no point there", g);
        take();
        for(int i = 0; i < npt; i++) S->value(i ? "" : lab("Point "), c_list(P[i], 2));
        next_part();
    }
    for(int k = 0; k < npt; k++) {
        cx X0 = P[k][0], Y0 = P[k][1];
        double fx = ev_at(F, S_X, cas_eval(X0, NULL), 24, cas_eval(Y0, NULL));
        if(!isfinite(fx) || fabs(fx) > 1e-9 * fmax(1, fabs(cas_eval(X0, NULL)))) return fail("Math ERROR", "That point is not on the curve", 1);
        cx m = simp_sub(cas_subst(D, S_X, X0), 24, Y0);
        if(cas_error || !isfinite(cas_eval(m, NULL))) { if(npt > 1) { cas_error = 0; continue; } return fail("Math ERROR", "dy/dx is undefined there", 1); }
        if(board()->edx) {
            if(!e_point(F, m, X0, Y0, ch[4])) return false;
        }
        else {
        head("Gradient, tangent and normal");
        cas_work_text("At", "(\x06" "0, \x06" "1): dy/dx = \x06" "2", (cx[]){ X0, Y0, m }, 3);
        cx ln[4];
        int n = cas_tangent_lines(m, X0, Y0, ln);
        if(n < 2 || cas_error) return fail("Math ERROR", NULL, -1);
        cas_work("Tangent:", c_is(m, 0) ? ln[0] : ln[1]);
        if(n > 3) cas_work("Normal:", ln[3]);
        else if(n > 2) cas_work("Normal:", ln[2]);
        take();
        val_l("Gradient=", m);
        value0("Tangent: ", c_is(m, 0) ? ln[0] : ln[1]);
        if(n > 2) value0("Normal: ", n > 3 ? ln[3] : ln[2]);
        next_part();
        }
    }
    /* V110MATHS3: "prove that the curve does not intersect the axes" (7357/3 Jun19 Q9a): x = 0 or y = 0 gives a false line */
    bool axes = false;
    for(int g = 0; g < 2; g++) {
        cx l = simp_sub(c_arg(E, 0), g ? 24 : S_X, c_int(0)), r = simp_sub(c_arg(E, 1), g ? 24 : S_X, c_int(0));
        double lv = cas_error ? NAN : cas_eval(l, NULL), rv = cas_error ? NAN : cas_eval(r, NULL);
        cas_error = 0;
        if(cas_has_letter(l) || cas_has_letter(r) || !isfinite(lv) || !isfinite(rv) || fabs(lv - rv) < 1e-9) continue;
        if(!axes) head("Where it meets the axes");
        axes = true;
        cas_work_text("", g ? "Put y = 0: \x06" "0 = \x06" "1, which is false" : "Put x = 0: \x06" "0 = \x06" "1, which is false", (cx[]){ l, r }, 2);
        take();
        line(g ? "so it does not meet the x-axis" : "so it does not meet the y-axis", false);
        answer_p(g ? "Misses the x-axis" : "Misses the y-axis");
    }
    if(axes) next_part();
    if(ch[3] == 1) return true;                    /* Stationary points: Not asked */
    /* dy/dx = 0 where its top is 0 (and its bottom is not) */
    cx top = cas_top(D);
    if(!top || cas_error) return stat_cant(a[1][0] || board()->edx, "Can't find the stationary points here");
    head("Stationary points: dy/dx=0");
    cas_work_text("dy/dx = 0 where the top is 0:", "\x06" "0 = 0", (cx[]){ top }, 1);
    if(K >= 0) {                                   /* (a letter's points are no numbers: never "No stationary points") */
        take();
        sy("The curve has the letter %c: type the x or y the question gives for the point", 'a' + K);
        return true;
    }
    int vs[2] = { 24, S_X };
    cx px[8], py[8];
    int np = 0;
    for(int pass = 0; pass < 2 && !np; pass++) {
        int v = vs[pass], o = vs[1 - pass];
        cx sol = zeros_of(top, v);
        if(!sol || cas_error) { cas_error = 0; continue; }
        int ns = n_roots(sol);
        for(int i = 0; i < ns && np < 8; i++) {
            cx s = root_at(sol, i);
            if(!c_free_of(s, v)) continue;
            cas_work_text("So", v == 24 ? "y = \x06" "0" : "x = \x06" "0", (cx[]){ s }, 1);
            cx G = simp_sub(F, v, s);
            if(cas_error) { cas_error = 0; continue; }
            cas_work_text("Into the curve:", "\x06" "0 = 0", (cx[]){ G }, 1);
            cx r = zeros_of(G, o);
            if(!r || cas_error) { cas_error = 0; continue; }
            int nr = n_roots(r);
            for(int j = 0; j < nr && np < 8; j++) {
                cx q = root_at(r, j);
                cx other = simp_sub(s, o, q);
                cx X1 = v == 24 ? q : other, Y1 = v == 24 ? other : q;
                double xv = cas_eval(X1, NULL), yv = cas_eval(Y1, NULL);
                if(!isfinite(xv) || !isfinite(yv) || !c_free_of(X1, S_I) || !c_free_of(Y1, S_I)) continue;
                /* a check: on the curve, and dy/dx's bottom is not 0 there */
                double fv = ev_at(F, S_X, xv, 24, yv), dv = ev_at(D, S_X, xv, 24, yv);
                if(!isfinite(fv) || fabs(fv) > 1e-7 || !isfinite(dv) || fabs(dv) > 1e-7) continue;
                cas_work_text("", v == 24 ? "x = \x06" "0, y = \x06" "1" : "y = \x06" "1, x = \x06" "0", (cx[]){ X1, Y1 }, 2);
                px[np] = X1; py[np] = Y1; np++;
            }
        }
    }
    if(cas_error) return fail("Math ERROR", NULL, -1);
    if(!np) {
        /* the CAS's own way says whether there are none (x^2-3xy+y^2=1), or it can't tell */
        cas_work_reset();
        cx none = cas_statpts_implicit(E, S_X, 24);
        if(cas_error || !none || c_type(none) != C_LIST || c_n(none)) return stat_cant(a[1][0] || board()->edx, "Can't find the stationary points here");
        take();
        answer_p("No stationary points");
        return true;
    }
    take();
    for(int i = 0; i < np; i++) S->value(i ? "" : lab("Point "), c_list((cx[]){ px[i], py[i] }, 2));
    for(int i = 0; i < np; i++) carry("point", c_list((cx[]){ px[i], py[i] }, 2));
    return true;
}

/* Parametric curve: dx/dt, dy/dt, dy/dx; at a t, the point, gradient, tangent and normal; stationary
   points where dy/dt = 0 */
static bool param_cart(cx X, cx Y, int v)
{
    /* V110MATHS1: "find the Cartesian equation" (AQA 7357/1 Jun18 Q5b): t taken out, where one equation holds for
       every t (checked at three); nothing said when none is found */
    next_part();
    cas_work_reset();
    cx r = cas_pcart(X, Y, v);
    bool ok = r && !cas_error && c_type(r) == C_REL && c_kind(r) == R_EQ && !cas_pcart_u;
    for(int i = 0; ok && i < 3; i++) {
        static double const at[3] = { 0.37, -0.81, 1.23 };
        double x = ev_at(X, v, at[i], -1, 0), y = ev_at(Y, v, at[i], -1, 0);
        if(!isfinite(x) || !isfinite(y)) continue;
        double l = ev_at(c_arg(r, 0), 23, x, 24, y), h = ev_at(c_arg(r, 1), 23, x, 24, y);
        ok = isfinite(l) && isfinite(h) && fabs(l - h) < 1e-8 * (1 + fabs(l));
    }
    if(!ok) { cas_error = 0; cas_work_reset(); return true; }
    head("Cartesian equation: t taken out");
    cas_work("", r);
    map_big = true;
    take();
    map_big = false;
    {
        expr_t *e = m2_new(NULL, 0, false), *l = text_row(plab(""));
        bool low = cas_show_lower;
        cas_show_lower = true;
        if(e && l) { cas_show(r, e); cas_big_x(e); cursor_t c = { l, l->n }; m2_insert_expr(&c, e); S->shown(NULL, l); l = NULL; }
        cas_show_lower = low;
        m2_free(e);
        m2_free(l);
    }
    return true;
}
static bool t_param(A, uint8_t const *ch)
{
    char c[500];
    snprintf(c, sizeof c, "paramdiff(%s,%s)", a[0], a[1]);
    if(!cmd(c, 0)) return false;
    head("dy/dx=(dy/dt)" DIV "(dx/dt)");
    put_rows(0, cmd_n);
    work_answer("dy/dx=");
    char d[400];
    put_answer(lab("dy/dx="), d, sizeof d);
    cmd_free();
    next_part();
    if(!cas_ready()) return false;
    bool ok = true;
    cx X = parse(a[0], 0, &ok), Y = parse(a[1], 1, &ok);
    if(!ok) return false;
    int v = cas_main_symbol(X) >= 0 && cas_main_symbol(X) != S_X ? cas_main_symbol(X) : cas_main_symbol(Y);
    if(v < 0 || v == S_X) v = 19;
    cx dX = cas_simplify(cas_diff(X, v)), dY = cas_simplify(cas_diff(Y, v));
    if(cas_error) return fail("Math ERROR", NULL, 0);
    if(a[2][0]) {
        cx T0 = parse(a[2], 2, &ok);
        if(!ok) return false;
        cx x0 = simp_sub(X, v, T0), y0 = simp_sub(Y, v, T0);
        cx dx0 = simp_sub(dX, v, T0), dy0 = simp_sub(dY, v, T0);
        if(cas_error || !isfinite(cas_eval(x0, NULL)) || !isfinite(cas_eval(y0, NULL))) return fail("Math ERROR", "No point at this t", 2);
        if(fabs(cas_eval(dx0, NULL)) < 1e-12) return fail("Math ERROR", "dx/dt=0 here: the tangent is upright", 2);
        cx m = simp_div(dy0, dx0);
        head("At the point: gradient, tangent, normal");
        cas_work_text("", "x = \x06" "0, y = \x06" "1", (cx[]){ x0, y0 }, 2);
        cas_work_text("", "dy/dx = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ dy0, dx0, m }, 3);
        cx ln[4];
        int n = cas_tangent_lines(m, x0, y0, ln);
        if(n < 2 || cas_error) return fail("Math ERROR", NULL, -1);
        cas_work("Tangent:", c_is(m, 0) ? ln[0] : ln[1]);
        if(n > 2) cas_work("Normal:", n > 3 ? ln[3] : ln[2]);
        take();
        val_l("Point ", c_list((cx[]){ x0, y0 }, 2));
        S->value("Gradient=", m);
        value0("Tangent: ", c_is(m, 0) ? ln[0] : ln[1]);
        if(n > 2) value0("Normal: ", n > 3 ? ln[3] : ln[2]);
        next_part();
    }
    if(ch[3] == 1) return param_cart(X, Y, v);
    head("Stationary points: dy/dt=0");
    cas_work_text("", "dy/dt = \x06" "0 = 0", (cx[]){ dY }, 1);
    cx r = zeros_of(dY, v);
    if(cas_error) { cas_error = 0; r = 0; }
    int nr = !r ? 0 : c_type(r) == C_LIST ? c_n(r) : 1, np = 0;
    cx pts[8];
    for(int j = 0; j < nr && np < 8; j++) {
        cx q = c_type(r) == C_LIST ? c_arg(r, j) : r;
        if(c_type(q) == C_REL) q = c_arg(q, 1);
        double tv = cas_eval(q, NULL);
        if(!isfinite(tv) || !c_free_of(q, S_I)) continue;
        cx x1 = simp_sub(X, v, q), y1 = simp_sub(Y, v, q);
        double dxv = ev_at(dX, v, tv, -1, 0);
        if(!isfinite(cas_eval(x1, NULL)) || !isfinite(cas_eval(y1, NULL))) continue;
        if(!isfinite(dxv) || fabs(dxv) < 1e-12) { cas_work_text("t =", "\x06" "0: dx/dt = 0 too, not stationary", (cx[]){ q }, 1); continue; }
        cas_work_text("t =", "\x06" "0: x = \x06" "1, y = \x06" "2", (cx[]){ q, x1, y1 }, 3);
        pts[np++] = c_list((cx[]){ x1, y1 }, 2);
    }
    if(cas_error) return fail("Math ERROR", NULL, -1);
    if(!np) {
        /* none: only said when dy/dt has no sign change and no zero over a wide range of t (else: can't) */
        double prev = NAN;
        for(int i = 0; i <= 400; i++) {
            double tv = -20 + 0.1 * i, d = ev_at(dY, v, tv, -1, 0);
            if(isfinite(d) && (fabs(d) < 1e-12 || (isfinite(prev) && (d > 0) != (prev > 0)))) { cas_work_reset(); line("No exact t found: the graph shows them", false); answer_p("dy/dt=0: no exact t"); return param_cart(X, Y, v); }
            if(isfinite(d)) prev = d;
        }
        cas_work("dy/dt is never 0: no stationary points", 0);
        take();
        answer_p("No stationary points");
        return param_cart(X, Y, v);
    }
    take();
    for(int i = 0; i < np; i++) S->value(i ? "" : lab("Point "), pts[i]);
    return param_cart(X, Y, v);
}

/* R sin(x+a) (or the other three forms), then the greatest and least values of the expression, or of one
   made from it (AQA 7357/3 Jun25 Q10: T = 14.2-(2sin d+5cos d)), and where they are in one turn */
static void no_theta(char const *s, char *o, int size)     /* the angle as x (the form's own letter) */
{
    int n = 0;
    for(; *s && n + 1 < size; ) if(!strncmp(s, "theta", 5)) { o[n++] = 'x'; s += 5; } else o[n++] = *s++;
    o[n] = 0;
}
/* the first x from 0 on, of those every per */
static double turn_first(double x, double per)
{
    x = fmod(x, per);
    if(x < -1e-9 * per) x += per;
    return x < 0 || per - x < 1e-9 * per ? 0 : x;
}
/* the angle as it was typed (2x, 0.5t+30; NULL: x) and the expression with it: x_ecalc.inc's angle_out has put x for it */
static char const *rf_w, *rf_e;
/* the angles in a turn with the greatest value [0] and the least [1]: a square has two or four */
static double rf_at[2][4], rf_ku;
static double rf_ev(cx f, double x) { return ev_at(f, S_X, x * rf_ku, -1, 0); }       /* (x in the setting's unit, times rf_ku: in the CAS's) */
static double rf_first(int i, double k, double p, double turn)      /* the first x of them, the angle kx+p */
{
    double best = INFINITY;
    for(int j = 0; j < 4; j++) best = fmin(best, turn_first((rf_at[i][j] - p) / k, turn / fabs(k)));
    return best;
}
static int e_var(cx f);
static char const *vname(int v);
static bool t_rform(char const (*a0)[200], uint8_t const *ch)
{
    char a[3][200];
    for(int i = 0; i < 3; i++) no_theta(a0[i], a[i], sizeof a[i]);
    char c[440], vt[12] = "x";
    int k = ch[1] < 4 ? ch[1] : 0, v = S_X;
    double wk = 1, wp = 0;                          /* the angle is wk v+wp */
    if(rf_w) {
        bool ok = cas_ready();
        cx W = parse(rf_w, 0, &ok);
        if(!ok) return false;
        v = e_var(W); wp = ev_at(W, v, 0, -1, 0); wk = ev_at(W, v, 1, -1, 0) - wp;
        if(!ascii_of(c_sym(v), vt, sizeof vt) || !isfinite(wp) || !isfinite(wk) || wk == 0) return fail("Math ERROR", "The angle: like 2x or 2x+30", 0);
    }
    snprintf(c, sizeof c, "rform(%s,%s,%d)", rf_e ? rf_e : a[0], rf_e ? vt : "x", k + 1);
    if(!cmd(c, 0)) return false;
    head("R form: compare coefficients");
    /* its own Max/Min rows are for the expression itself: they are (b)'s */
    int mx = row_with("Max", 0);
    put_rows(0, mx);
    work_answer("");
    put_answer(lab(""), NULL, 0);
    cmd_free();
    next_part();
    if(!cas_ready()) return false;
    bool ok = true;
    if(rf_w && !rf_e) S->value("where x=", parse(rf_w, 2, &ok));       /* (a) in x as it was typed, the model in 0.5t */
    cx E = parse(a[0], 0, &ok), F = a[2][0] ? parse(a[2], 2, &ok) : E;
    if(!ok) return false;
    bool deg = ev_angle == ANGLE_DEG;
    double turn = deg ? 360 : 2 * DM_PI, rad = deg ? DM_PI / 180 : 1;
    /* (the CAS's sin x may read x in radians whatever the setting: its unit, found) */
    cx sx = cas_parse("sin(x)");
    rf_ku = sx && fabs(ev_at(sx, S_X, 90, -1, 0) - 1) < 1e-9 ? 1 : rad;
    /* E = R cos(x - phi): from its values at 0 and a quarter turn */
    double b = rf_ev(E, 0), s = rf_ev(E, turn / 4);
    if(!isfinite(b) || !isfinite(s)) return fail("Math ERROR", NULL, 0);
    double R = hypot(s, b), phi = atan2(s, b) / rad;
    for(int i = 1; i <= 7; i++) {               /* it is a sin x + b cos x (checked) */
        double x = turn * i / 7.3;
        if(!near(rf_ev(E, x), R * cos((x - phi) * rad))) return fail("Math ERROR", "Give a sin x + b cos x", 0);
    }
    double xmax = fmod(phi + turn, turn), xmin = fmod(phi + turn * 1.5, turn);
    double fmx = rf_ev(F, xmax), fmn = rf_ev(F, xmin);
    if(!isfinite(fmx) || !isfinite(fmn)) return fail("Math ERROR", "Undefined at the greatest or least", 2);
    /* F must be a function of the R form only: checked over a turn. Not rising or falling with it, as 4+(3cos x+3sin x)^2
       (the specimen 7357/2 Q5b): its greatest and least are looked for between -R and R */
    bool bends = false;
    double xg = xmax, xl = xmin;
    {
        double prevE = 0, prevF = 0;
        int dir = 0;
        for(int i = 0; i <= 90; i++) {
            double x = xmax + turn / 2 * i / 90, Ev = rf_ev(E, x), Fv = rf_ev(F, x);
            double x2 = xmax - turn / 2 * i / 90, F2 = rf_ev(F, x2);
            if(!isfinite(Fv) || !isfinite(F2) || fabs(Fv - F2) > 1e-7 * (1 + fabs(Fv))) return fail("Math ERROR", "Max, min of: not made from the expression", 2);
            if(i) {
                int d = Fv > prevF + 1e-12 * (1 + fabs(Fv)) ? 1 : Fv < prevF - 1e-12 * (1 + fabs(Fv)) ? -1 : 0;
                if(d && Ev < prevE) { if(dir && d != dir) bends = true; dir = d; }
            }
            prevE = Ev; prevF = Fv;
        }
        for(int w = 0; w < 2 && bends; w++) {       /* w 0 the greatest, 1 the least: the best of the sample, then closer */
            double bx = xmax, st = turn / 180, sg = w ? -1 : 1;
            for(int i = 0; i <= 90; i++) { double x = xmax + turn / 2 * i / 90; if(sg * rf_ev(F, x) > sg * rf_ev(F, bx) + 1e-12) bx = x; }
            for(int i = 0; i < 60; i++) {
                double l = bx - st, r = bx + st;
                if(sg * rf_ev(F, l) > sg * rf_ev(F, bx)) bx = l; else if(sg * rf_ev(F, r) > sg * rf_ev(F, bx)) bx = r; else st /= 2;
            }
            double ev = rf_ev(E, bx);                 /* (at an end, or where the expression is 0: that exactly) */
            if(fabs(ev) < 1e-5 * R) bx = xmax + turn / 4; else if(fabs(ev - R) < 1e-6 * R) bx = xmax; else if(fabs(ev + R) < 1e-6 * R) bx = xmin;
            *(w ? &xl : &xg) = bx;
        }
        if(bends) { fmx = rf_ev(F, xg); fmn = rf_ev(F, xl); if(!isfinite(fmx) || !isfinite(fmn)) return fail("Math ERROR", "Undefined at the greatest or least", 2); }
        /* 1/(2+3sin x+4cos x), a bottom that gets to 0: the nearer to that x, the bigger, without end */
        for(int w = 0; w < 4; w++) {
            double x = w & 2 ? xl : xg, h = (w & 1 ? -1e-4 : 1e-4) * turn;
            if(fabs(rf_ev(F, x + h / 10)) > 2 * fabs(rf_ev(F, x + h)) + 1e-9) return fail("Math ERROR", "It has no greatest or least: it is undefined at some x", 2);
        }
    }
    bool up = fmx >= fmn;
    for(int i = 0; i < 8; i++) {                    /* its mirror image, and both half a turn on, when the value is the same */
        double x = (i < 4) == up ? xg : xl, c = i & 1 ? 2 * xmax - x : x, y = rf_ev(F, x);
        if(i & 2) c += turn / 2;
        rf_at[i / 4][i & 3] = near(rf_ev(F, c), y) ? c : x;
    }
    double eg = rf_ev(E, xg), el = rf_ev(E, xl);
    static char const *const fn[4] = { "sin(x+" AL ")", "sin(x-" AL ")", "cos(x+" AL ")", "cos(x-" AL ")" };
    char t[160], r1[40], x1[40], x2[40];
    char const *u = deg ? DEG : "", *vn = vname(v);
    nb(R, 10, r1);
    head("Greatest and least values");
    double const per = turn / fabs(wk), xf[2] = { turn_first((xmax - wp) / wk, per), turn_first((xmin - wp) / wk, per) };      /* the first x of each */
    /* (-5cos(2x+36.87): the cosine is least where the expression is greatest) */
    char const *w1 = cas_rform_neg ? "least (-1)" : "greatest (1)", *w2 = cas_rform_neg ? "greatest (1)" : "least (-1)";
    if(wk != 1 || wp != 0) {                        /* 2x=36.87, so x=18.43 */
        cx W = parse(rf_w, 0, &ok);                 /* (again: cmd() has emptied the CAS) */
        snprintf(t, sizeof t, "%.4s\x06" "0%s is %s when", fn[k], fn[k] + 5, w1);
        cas_work_text("", t, (cx[]){ W }, 1);
        for(int i = 0; i < 2; i++) {
            fmt_acc(i ? xmin : xmax, x1, sizeof x1); fmt_acc(xf[i], x2, sizeof x2);
            snprintf(t, sizeof t, "%s%s\x06" "0=%s%s, so %s=%s%s", i ? w2 : "", i ? " when " : "", x1, u, vn, x2, u);
            cas_work_text("", t, (cx[]){ W }, 1);
        }
        take();
        if(!board()->edx) sy("and again every %J%s", per, u);
    }
    else { snprintf(t, sizeof t, "%.4s%s%s is %s when", fn[k], vn, fn[k] + 5, w1); line(t, false); }      /* (sy has no %.4s) */
    fmt_acc(xf[0], x1, sizeof x1); fmt_acc(xf[1], x2, sizeof x2);
    if(wk == 1 && wp == 0) sy("%s=%s%s; %s when %s=%s%s", vn, x1, u, w2, vn, x2, u);
    snprintf(t, sizeof t, "Expression: from %s" "\x87" "%s to %s", "", r1, r1); line(t, false);
    char v1[40], v2[40];
    if(bends) {
        fmt_acc(fmx, v1, sizeof v1); fmt_acc(fmn, v2, sizeof v2);
        nb(eg, 10, x1); nb(el, 10, x2);
        bool sq2 = fabs(el) < 1e-9 * R || fabs(eg) < 1e-9 * R;
        if(sq2) {                                   /* made from its square */
            num(R * R, 10, t, 40);
            char r2[40]; snprintf(r2, sizeof r2, "%s", t);
            sy("A square is never negative: (expression)" SQ " goes from 0 (expression 0) to %s (expression %s or \x87%s)", r2, r1, r1);
        }
        fmt_acc(rf_first(0, wk, wp, turn), x1, sizeof x1); fmt_acc(rf_first(1, wk, wp, turn), x2, sizeof x2);
        sy("So the greatest is %s, the least %s", v1, v2);
        an("Max=%s at %s=%s%s", v1, vn, x1, u);
        an("Min=%s at %s=%s%s", v2, vn, x2, u);
        return true;
    }
    fmt_acc(up ? fmx : fmn, v1, sizeof v1);
    fmt_acc(up ? fmn : fmx, v2, sizeof v2);
    if(a[2][0]) {
        sy("Put %s for the expression:", up ? r1 : "\x87R");
        sy("Max %s, min %s", v1, v2);
    }
    an("Max=%s at %s=%s%s", v1, vn, up ? x1 : x2, u);
    an("Min=%s at %s=%s%s", v2, vn, up ? x2 : x1, u);
    return true;
}

/* a differential equation dy/dx = f(x) g(y) with a start value (AQA 7357/2 Jun19 Q5, 7357/1 Jun24 Q20b):
   separate, integrate both sides, + c, c from the start, the answer in the form the CAS can rearrange to */
/* V110MATHS2: 1/hy over the constant gx as partial fractions, each positive at the start (3/x+3/(900-x), not 3/(x-900)),
   and its integral with those logs (*Hp); 0: not of that kind */
static cx de_partial(cx inv, cx gx, double y0, cx *inv2, cx *Hp)
{
    cx w = cas_simplify(c_div(inv, gx)), p = cas_partfrac(w, 24), sh = c_int(0), H = c_int(0), d[2];
    cas_work_reset();
    if(!p || cas_error || c_type(p) != C_ADD || !isfinite(y0)) { cas_error = 0; return 0; }
    cx t[6];
    int n = c_n(p);
    if(n > 6) return 0;
    for(int i = 0; i < n; i++) {
        cx e = cas_simplify(c_div(c_int(1), c_arg(p, i)));      /* (y-r)/A */
        if(cas_error || cas_poly(cas_expand(e), 24, d, 1) != 1 || cas_error) { cas_error = 0; return 0; }
        cx A1 = cas_simplify(c_div(c_int(1), d[1])), r = cas_simplify(c_neg(c_div(d[0], d[1])));
        double rv = cas_eval(r, NULL);
        if(cas_error || !isfinite(rv) || rv == y0) { cas_error = 0; return 0; }
        cx b = y0 > rv ? c_sub(c_sym(24), r) : c_sub(r, c_sym(24));
        t[i] = c_div(y0 > rv ? A1 : c_neg(A1), b);
        sh = c_add(sh, t[i]);
        H = c_add(H, c_mul(A1, c_fn(F_LN, b)));
    }
    if(cas_error) { cas_error = 0; return 0; }
    *inv2 = w;
    *Hp = H;
    return sh;
}
/* y at a given x, and the x when y is a given number (H(y)=G(x)+c) */
/* q as (x part)(y part), into gx and hy: e^(x-y) is e^x e^-y, \x86(xy) is \x86x \x86y; false: it isn't one */
static bool de_split(cx q, cx *gx, cx *hy)
{
    if(c_free_of(q, 24)) { *gx = c_mul(*gx, q); return true; }
    if(c_type(q) != C_MUL && c_free_of(q, S_X)) { *hy = c_mul(*hy, q); return true; }      /* (-0.2\x86y: the number goes with x) */
    if(c_type(q) == C_ADD) { cx w = cas_factor(q); if(!w || cas_error || c_type(w) != C_MUL) { cas_error = 0; return false; } q = w; }
    if(c_type(q) == C_MUL) {
        for(int i = 0; i < c_n(q); i++) if(!de_split(c_arg(q, i), gx, hy)) return false;
        return true;
    }
    if(c_type(q) != C_POW) return false;
    cx b = c_arg(q, 0), e = c_arg(q, 1);
    if(c_type(e) == C_NUM) {
        cx g = c_int(1), h = c_int(1);
        if(!de_split(b, &g, &h)) return false;
        *gx = c_mul(*gx, c_pow(g, e)); *hy = c_mul(*hy, c_pow(h, e));
        return true;
    }
    if(!c_free_of(b, 24) || !c_free_of(b, S_X)) return false;
    e = cas_expand(e);
    if(c_type(e) != C_ADD) return false;
    for(int i = 0; i < c_n(e); i++) if(!de_split(c_pow(b, c_arg(e, i)), gx, hy)) return false;
    return !cas_error;
}
/* y=s, the solution of dy/dx=f from x0, on the way to x1: where it stops (y infinite, no real y, or the other root of a
   \x86: a tank is empty), its y there in ye (INFINITY, or NAN at a pole of gx). gx: f's x part. false: it gets to x1 */
static bool de_stops(cx s, cx f, cx gx, double x0, double x1, double *xe, double *ye)
{
    cx d = cas_diff(s, S_X), g = cas_subst(f, 24, s);
    double lo = x0, hi = NAN, p;
    if(cas_error || x0 == x1) { cas_error = 0; return false; }
    #define FOLLOWS(x, tol) (dv = ev_at(d, S_X, x, -1, 0), gv = ev_at(g, S_X, x, -1, 0), isfinite(ev_at(s, S_X, x, -1, 0)) && fabs(dv - gv) <= tol * (1 + fabs(dv) + fabs(gv)))
    double dv, gv;
    for(int i = 1; i <= 400 && isnan(hi); i++) {
        double x = x0 + (x1 - x0) * i / 400;
        if(FOLLOWS(x, 1e-6)) lo = x; else hi = x;
    }
    if(!isnan(hi)) {
        for(int i = 0; i < 50; i++) { double m = (lo + hi) / 2; if(FOLLOWS(m, 1e-11)) lo = m; else hi = m; }
        *xe = lo;
        *ye = ev_at(s, S_X, lo, -1, 0);
        if(fabs(*ye) < 1e-5) {                      /* (a \x86's end, not quite reached: where y is nearest 0) */
            double l = lo - fabs(x1 - x0) * 1e-4, h = lo + fabs(x1 - x0) * 1e-4;
            *ye = 0;
            if(isfinite(ev_at(s, S_X, l, -1, 0)) && isfinite(ev_at(s, S_X, h, -1, 0))) {
                for(int i = 0; i < 60; i++) { double p1 = l + (h - l) / 3, p2 = h - (h - l) / 3; if(fabs(ev_at(s, S_X, p1, -1, 0)) < fabs(ev_at(s, S_X, p2, -1, 0))) h = p2; else l = p1; }
                *xe = lo = (l + h) / 2;
            }
        }
        if(fabs(lo - x1) < 1e-9 * (1 + fabs(x1)) && fabs(*ye) < 1e8) hi = NAN;
    }
    for(int i = 0; i < 2; i++) if(cas_pole(i ? gx : s, S_X, x0, x1, &p) && fabs(p - x0) > 1e-9 && (isnan(hi) || fabs(p - x0) <= fabs(*xe - x0) + 1e-6)) {
        *xe = hi = p;
        *ye = i ? NAN : INFINITY;
        if(!i) break;
    }
    if(isnan(hi)) return false;
    double z = round(*xe * 1e6) / 1e6;
    if(fabs(z - *xe) < 2e-8 * (1 + fabs(z))) *xe = z;
    return true;
}
/* y asked at x1 when the solution stops before it: says so (or that y stays 0). False: it doesn't stop */
static bool de_past(cx s, cx f, cx gx, double x0, double x1, char const *dl, char const *il)
{
    double xe, ye;
    char t[120], n1[40], n2[40];
    if(!s || !de_stops(s, f, gx, x0, x1, &xe, &ye)) return false;
    nb(xe, 7, n1); nb(ye, 7, n2);
    bool stay = isfinite(ye);                       /* y=ye solves it too */
    for(int i = 0; i < 4 && stay; i++) stay = fabs(ev_at(cas_subst(f, 24, c_flt(ye)), S_X, xe + (x1 - xe) * (i + 1) / 4, -1, 0)) < 1e-9;
    if(stay) {
        sy("%s=%s at %s=%s, and d%s/d%s is 0 from then on: it stays %s", dl, n2, il, n1, dl, il, n2);
        snprintf(t, sizeof t, "%s=%s (from %s=%s)", dl, n2, il, n1);
    }
    else {
        sy(!isinf(ye) ? "The solution stops at %s=%s: the equation is undefined there" : "The solution stops at %s=%s: %s gets infinitely big there", il, n1, dl);
        snprintf(t, sizeof t, "No value: it stops at %s=%s", il, n1);
    }
    answer_p(t);
    return true;
}
/* H=r as y=, when H is a number times e^(my) */
static cx de_log(cx H, cx r)
{
    cx m = cas_simplify(c_div(cas_diff(H, 24), H));
    if(!cas_error && c_type(m) == C_NUM && !c_is(m, 0)) {
        cx s = c_div(c_fn(F_LN, cas_simplify(c_div(r, cas_subst(H, 24, c_int(0))))), m);
        if(!cas_error) return s;
    }
    cas_error = 0;
    return 0;
}
/* y^n=r as y=: the root of y0's sign */
static cx de_root(cx r, cx n, double y0)
{
    int64_t p = 1, q;
    c_rational(n, &p, &q);
    cx e = c_div(c_int(1), n);
    return y0 < 0 ? c_neg(c_pow(p % 2 ? c_neg(r) : r, e)) : c_pow(r, e);
}
/* s: the solution as y=, for where it stops (f its rate, gx that one's x part) */
static void de_at(A, int k, cx H, cx G, cx C, cx best, double y0, cx s, cx f, cx gx, double x0)
{
    char l[32];
    bool ok = true;
    if(a[4][0]) {
        cx X1 = parse(a[4], 4, &ok);
        if(!ok) return;
        next_part();
        snprintf(l, sizeof l, "Put in %s", de_ind[k]);
        head(l);
        if(de_past(s, f, gx, x0, cas_eval(X1, NULL), de_dep[k], de_ind[k])) goto when;
        cx v = best ? cas_simplify(cas_subst(best, S_X, X1)) : 0;
        double g = v ? cas_eval(v, NULL) : NAN;
        if(cas_error || !isfinite(g)) {             /* no y=...: the y nearest the start that fits */
            cas_error = 0;
            v = 0;
            double t = ev_at(G, S_X, cas_eval(X1, NULL), -1, 0) + cas_eval(C, NULL), st = 1e-3 * (1 + fabs(y0)), lo = y0, hi = y0;
            double f0 = ev_at(H, 24, y0, -1, 0) - t;
            for(int i = 0; i < 200 && isfinite(f0) && !isfinite(g); i++, st *= 1.1) for(int s = -1; s <= 1; s += 2) {
                double z = y0 + s * st * (i + 1), fz = ev_at(H, 24, z, -1, 0) - t;
                if(isfinite(fz) && fz * f0 <= 0) { lo = y0; hi = z; for(int j = 0; j < 80; j++) { double m = (lo + hi) / 2; if((ev_at(H, 24, m, -1, 0) - t) * f0 > 0) lo = m; else hi = m; } g = (lo + hi) / 2; break; }
            }
        }
        if(!isfinite(g)) { fail("Math ERROR", "No value found there", 4); return; }
        snprintf(l, sizeof l, "%s = \x06" "0: %s = \x06" "1", de_ind[k], de_dep[k]);
        cas_work_text("", l, (cx[]){ X1, c_flt(g) }, 2);
        take_mapped();
        snprintf(l, sizeof l, "%s=", de_dep[k]);
        if(v) val_p(l, v); else val_p(l, c_flt(g));
    }
when:
    if(a[5][0]) {
        cx Y1 = parse(a[5], 5, &ok);
        if(!ok) return;
        cx h = cas_simplify(cas_subst(H, 24, Y1)), z = cas_error ? 0 : cas_solve(c_rel(R_EQ, G, c_sub(h, C)), S_X);
        cas_work_reset();
        if(!z || cas_error || !isfinite(cas_eval(h, NULL))) { cas_error = 0; fail("No Solution", "It is never that value", 5); return; }
        next_part();
        snprintf(l, sizeof l, "Put in %s", de_dep[k]);
        head(l);
        bool any = false;
        for(int i = 0; i < (c_type(z) == C_LIST ? c_n(z) : 1); i++) {
            cx v = c_type(z) == C_LIST ? c_arg(z, i) : z;
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            double g = cas_eval(v, NULL);
            if(!isfinite(g)) continue;
            double xe, ye, y1 = cas_eval(Y1, NULL);
            if(s && (fabs(ev_at(s, S_X, g, -1, 0) - y1) > 1e-6 * (1 + fabs(y1)) || de_stops(s, f, gx, x0, g, &xe, &ye))) continue;     /* (the other root's, or past an end) */
            snprintf(l, sizeof l, "%s = \x06" "0: %s = \x06" "1 = \x06" "2", de_dep[k], de_ind[k]);
            cas_work_text("", l, (cx[]){ Y1, v, c_flt(g) }, 3);
            take_mapped();
            snprintf(l, sizeof l, "%s=", de_ind[k]);
            S->value(any ? l : plab(l), v);
            any = true;
        }
        if(!any) fail("No Solution", "It is never that value", 5);
    }
}
/* the right-hand side, over what is in front of the rate: 1200dh/dt = 24-5h (9MA0/02 Oct21 Q14b) */
static cx de_rate(A, char const *dl, char const *il, bool *ok)
{
    cx f = parse(a[1], 1, ok);
    if(!*ok || !a[0][0]) return f;
    cx m = parse(a[0], 0, ok);
    if(!*ok) return 0;
    if(c_is(cas_simplify(m), 0)) { *ok = fail("Math ERROR", "Times the rate: not 0", 0); return 0; }
    char t[80];
    head("The rate on its own");
    cx r = c_div(f, m);
    snprintf(t, sizeof t, "\x06" "0 d%s/d%s = \x06" "1", dl, il);
    cas_work_text("", t, (cx[]){ m, f }, 2);
    snprintf(t, sizeof t, "d%s/d%s = \x01\x06" "0\x02\x06" "1\x03", dl, il);
    cas_work_text("", t, (cx[]){ f, m }, 2);
    take();
    next_part();
    return r;
}
/* y never gets to y1: it goes from y0 towards lim, which y1 is at or past */
static bool de_never(double y0, double lim, double y1) { return isfinite(lim) && lim != y0 && (lim > y0 ? y1 >= lim - 1e-9 * (1 + fabs(lim)) : y1 <= lim + 1e-9 * (1 + fabs(lim))); }
/* where y goes for large x, as p/q (0: nowhere, or no such number) */
static cx de_limit(cx sol, double x0, double y0)
{
    for(double st = 400; sol && st < 1e8; st *= 10) {
        double a1 = ev_at(sol, S_X, x0 + st, -1, 0), a2 = ev_at(sol, S_X, x0 + st * 2.25, -1, 0);
        if(!isfinite(a1) || !isfinite(a2)) return 0;
        if(fabs(a1 - a2) >= 1e-9 * (1 + fabs(a1)) || fabs(a1 - y0) <= 1e-9) continue;
        int den = 1;
        while(den < 1000 && fabs(a1 * den - round(a1 * den)) > 1e-7) den++;
        return den < 1000 ? c_rat((int64_t)round(a1 * den), den) : 0;
    }
    return 0;
}
static bool t_de(A, uint8_t const *ch)
{
    int k = ch[0] < 12 ? ch[0] : 0;
    char const *dl = de_dep[k], *il = de_ind[k];
    if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both start values, or neither", a[2][0] ? 3 : 2);
    if(!cas_ready()) return false;
    bool ok = true;
    cx f = de_rate(a, dl, il, &ok);
    if(!ok) return false;
    int ds = de_sym(dl), is = de_sym(il);
    /* the CAS's letters: y (Y) for the one changing, x for the other */
    f = cas_subst(cas_subst(f, ds, c_sym(S_K1)), is, c_sym(S_K2));
    f = cas_subst(cas_subst(f, S_K1, c_sym(24)), S_K2, c_sym(S_X));
    if(cas_error) return fail("Syntax ERROR", "Check each field", 1);
    map_dep = dl; map_ind = il;
    /* f as (x part)(y part), from its factors (-0.012(h-5): a sum factorised first) */
    if(c_type(f) == C_ADD) { cx ff = cas_factor(f); if(ff && !cas_error) f = ff; cas_error = 0; }
    cx gx = c_int(1), hy = c_int(1);
    if(!de_split(f, &gx, &hy)) { map_dep = NULL; cas_error = 0; return fail("Math ERROR", "Not separable: see Further: Differential Equation", 1); }
    gx = cas_simplify(gx);
    cx gx0 = gx;
    cx inv = cas_simplify(c_div(c_int(1), hy));
    cx H = integ(inv, 24), G = integ(gx, S_X);
    cas_work_reset();                               /* (the integrators' own lines: the steps below say it) */
    if(!H || !G || cas_error) { map_dep = NULL; return fail("Math ERROR", "No exact integral found", 1); }
    cx Hs = H, Gs = G, inv2 = 0, pf = 0;            /* (what is solved for y at the end: one log) */
    if(a[2][0] && c_free_of(gx, S_X)) pf = de_partial(inv, gx, ev_at(parse(a[3], 3, &ok), S_X, 0, -1, 0), &inv2, &H);     /* 7357/2 Jun22 Q10b */
    if(pf) { inv = inv2; gx = c_int(1); G = c_sym(S_X); }
    if(!ok) { map_dep = NULL; return false; }
    head("Separate the variables");
    cas_work_text("", "\x06" "0 dy = \x06" "1 dx", (cx[]){ inv, gx }, 2);
    if(pf) {
        cas_work_text("Partial fractions:", "\x06" "0 = \x06" "1", (cx[]){ inv, pf }, 2);
        cas_work_text("So", "(\x06" "0) dy = dx", (cx[]){ pf }, 1);
    }
    take_mapped();
    part_head("Integrate both sides");
    cas_work_text("", "\x06" "0 = \x06" "1 + c", (cx[]){ H, G }, 2);
    take_mapped();
    next_part();
    cx Cc = c_sym(S_C);
    if(a[2][0]) {
        cx X0 = parse_num(a[2], 2, &ok), Y0 = parse_num(a[3], 3, &ok);
        if(!ok) { map_dep = NULL; return false; }
        cx h0 = cas_simplify(cas_subst(H, 24, Y0)), g0 = cas_simplify(cas_subst(G, S_X, X0));
        Cc = cas_simplify(c_sub(h0, g0));
        if(cas_error || !isfinite(cas_eval(Cc, NULL))) { map_dep = NULL; return fail("Math ERROR", "Undefined at the start values", 2); }
        head("Use the start values");
        cas_work_text("", "x = \x06" "0, y = \x06" "1: \x06" "2 = \x06" "3 + c", (cx[]){ X0, Y0, h0, g0 }, 4);
        cas_work_text("", "c = \x06" "0", (cx[]){ Cc }, 1);
        take_mapped();
        next_part();
        /* the answer: y = ... when one rearranging fits the start, else y^n = ..., else as integrated */
        cx rhs = cas_simplify(c_add(G, Cc));
        cx Hb = H, Gb = G, Cb = Cc;
        if(pf) {                                    /* the other way round first: t in terms of x */
            char hd[40];
            snprintf(hd, sizeof hd, "%s in terms of %s", il, dl);
            head(hd);
            cx r1 = c_rel(R_EQ, c_sym(S_X), c_sub(H, Cc));
            cas_work("", r1);
            take_mapped();
            value_mapped(plab(""), r1);
            next_part();
            H = Hs; G = Gs;
            Cc = cas_simplify(c_sub(cas_simplify(cas_subst(H, 24, Y0)), cas_simplify(cas_subst(G, S_X, X0))));
            rhs = cas_simplify(c_add(G, Cc));
            if(cas_error) { map_dep = NULL; return fail("Math ERROR", NULL, -1); }
        }
        double x0 = cas_eval(X0, NULL), y0 = cas_eval(Y0, NULL);
        head("Rearrange");
        cx sol = 0, best = 0, pw = 0, br = 0;
        for(int n = 2; n <= 3 && !pw; n++) {         /* H = k y^n: y^n = rhs / k (AQA 7357/2 Jun19 Q5: "t² = f(x)") */
            cx kk = cas_simplify(c_div(H, c_pow(c_sym(24), c_int(n))));
            if(cas_error) { cas_error = 0; break; }
            if(c_free_of(kk, 24) && !c_is(kk, 0)) { pw = c_rel(R_EQ, c_pow(c_sym(24), c_int(n)), cas_simplify(cas_expand(c_div(rhs, kk)))); br = de_root(c_arg(pw, 1), c_int(n), y0); }
        }
        if(!pw) sol = cas_solve(c_rel(R_EQ, H, rhs), 24);
        if(cas_error) { cas_error = 0; sol = 0; }
        int ns = sol ? (c_type(sol) == C_LIST ? c_n(sol) : 1) : 0;
        for(int i = 0; i < ns && !best; i++) {
            cx s = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
            if(c_type(s) == C_REL) s = c_arg(s, 1);
            if(!c_free_of(s, 24)) continue;
            bool good = true;
            for(int j = 0; j < 3 && good; j++) {      /* it fits the start, and the equation at 3 more x */
                double xv = x0 + 0.05 * j, yv = ev_at(s, S_X, xv, -1, 0);
                if(!j) good = isfinite(yv) && fabs(yv - y0) < 1e-7 * (1 + fabs(y0));
                else good = isfinite(yv) && fabs(ev_at(H, 24, yv, -1, 0) - ev_at(rhs, S_X, xv, -1, 0)) < 1e-7 * (1 + fabs(yv));
            }
            if(good && ns == 1) best = s;
            else if(good && ns > 1) best = s;
        }
        if(!pw && !best) best = de_log(H, rhs);
        cx ans = pw ? pw : best ? c_rel(R_EQ, c_sym(24), tidy_exp(best)) : c_rel(R_EQ, H, rhs);
        if(cas_error) { map_dep = NULL; return fail("Math ERROR", NULL, -1); }
        cas_work("", ans);
        take_mapped();
        value_mapped(plab(""), ans);
        carry("de", ans);
        de_at(a, k, Hb, Gb, Cb, best, y0, br ? br : best, f, gx0, x0);
        if(e_why) { map_dep = NULL; return false; }
    }
    else if(a[4][0] || a[5][0]) { map_dep = NULL; return fail("Missing Value", "The start values first: they give c", 2); }
    else value_mapped(plab(""), c_rel(R_EQ, H, c_add(G, c_sym(S_C))));
    map_dep = NULL;
    return true;
}

/* Connected rates of change: y = f(x), one rate given; the other by the chain rule
   dy/dt = dy/dx × dx/dt, at a value of x */
static bool t_rates(A, uint8_t const *ch)
{
    if(!cas_ready()) return false;
    bool ok = true;
    cx Y = parse(a[0], 0, &ok), R = parse(a[2], 2, &ok), X0 = a[3][0] ? parse(a[3], 3, &ok) : 0;
    if(!ok) return false;
    cx d = cas_simplify(cas_diff(Y, S_X));
    if(cas_error) return fail("Math ERROR", NULL, 0);
    head("dy/dx");
    cas_work_text("", "dy/dx = \x06" "0", (cx[]){ d }, 1);
    take();
    val_l("dy/dx=", d);
    next_part();
    bool given_y = ch[1] == 0;
    head(given_y ? "Chain rule: dx/dt=(dy/dt)" DIV "(dy/dx)" : "Chain rule: dy/dt=(dy/dx)" "\xa9" "(dx/dt)");
    cx r = given_y ? simp_div(R, d) : cas_simplify(c_mul(d, R));
    if(cas_error) return fail("Math ERROR", NULL, -1);
    if(given_y) cas_work_text("", "dx/dt = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ R, d, r }, 3);
    else cas_work_text("", "dy/dt = \x06" "0\xa9\x06" "1 = \x06" "2", (cx[]){ d, R, r }, 3);
    if(X0) {
        cx v = simp_sub(r, S_X, X0);
        double vv = cas_eval(v, NULL);
        if(cas_error || !isfinite(vv)) return fail("Math ERROR", "Undefined at this x", 3);
        cas_work_text("x =", "\x06" "0: \x06" "1", (cx[]){ X0, v }, 2);
        take();
        val_l(given_y ? "dx/dt=" : "dy/dt=", v);
        acc_line(given_y ? "dx/dt=" : "dy/dt=", vv, "");
    }
    else { take(); val_l(given_y ? "dx/dt=" : "dy/dt=", r); }
    return true;
}

/* Exponential models: y = Ae^(kx), y = ab^x or y = ax^n from two points or from the straight line of their
   logs (AQA 7356/1 Jun25 Q13c: ln P against t, gradient -0.08, intercept 5.30: k = -0.08, A = e^5.30) */
static void model_limits(int way)
{
    line("Limits of the model", true);
    if(way > 0) line("It grows for ever (exponentially). In reality there is a limit: only so many, or so much room", false);
    if(way < 0) line("It never reaches 0. In reality it does, or the conditions change", false);
    line("Its constants are averages: a real case", false);
    line("differs, and other causes are left out", false);
}
/* V110MATHS1: y = c + Ae^(-kx) (AQA practice set 2 Paper 1 Q9: the temperature 21+Ae^(-kt), 100 at first, 45 after 15
   minutes; how long it stays between 45 and 60; what 21 is) */
static bool t_modelc(A, uint8_t const *ch)
{
    double c, x1, y1, x2, y2;
    char t[160], cs[40], As[40], ks[40], n[6][40];
    if(!a[11][0]) return fail("Missing Value", "Fill in c=", 11);
    if(!value_of(a[11], &c, 11, "A number")) return false;
    if(ch[1] == 1 || ch[1] == 5) return fail("Missing Value", "From: Two points, for this model", 1);
    for(int i = 3; i <= 6; i++) if(!a[i][0]) return fail("Missing Value", "Fill in both points", i);
    if(!value_of(a[3], &x1, 3, "A number") || !value_of(a[4], &y1, 4, "A number") || !value_of(a[5], &x2, 5, "A number") || !value_of(a[6], &y2, 6, "A number")) return false;
    double q = (y2 - c) / (y1 - c);
    if(x1 == x2) return fail("Math ERROR", "The two points need different x", 5);
    if(y1 == c || !(q > 0)) return fail("Math ERROR", "y must stay on one side of c", 4);
    double k = -log(q) / (x2 - x1), Av = (y1 - c) * exp(k * x1);
    nb(c, 10, cs); fmt_acc(Av, As, sizeof As); fmt_acc(k, ks, sizeof ks);
    num(x1, 10, n[0], 40); num(y1, 10, n[1], 40); num(x2, 10, n[2], 40); num(y2, 10, n[3], 40); num(y2 - c, 10, n[4], 40); num(y1 - c, 10, n[5], 40);
    head("Put the points in y=c+Ae^(-kx)");
    if(x1 == 0) {
        sy("x=0: %s=%s+A, so A=%s", n[1], cs, As);
        sy("x=%s: %s=%s+%se^(-%sk)", n[2], n[3], cs, As, n[2]);
        sy("e^(-%sk)=%s" DIV "%s", n[2], n[4], n[5]);
        sy("k=-ln(%s" DIV "%s)" DIV "%s=%s", n[4], n[5], n[2], ks);
    }
    else {
        char d[40];
        nb(x2 - x1, 10, d);
        sy("%s=Ae^(-%sk), %s=Ae^(-%sk)", n[5], n[0], n[4], n[2]);
        sy("Divide: e^(-%sk)=%s" DIV "%s", d, n[4], n[5]);
        sy("k=-ln(%s" DIV "%s)" DIV "%s=%s", n[4], n[5], d, ks);
        sy("A=%s" "\xa9" "e^(%s" "\xa9" "%s)=%s", n[5], ks, n[0], As);
    }
    ans_num("A=", Av, ""); ans_num("k=", k, "");
    if(a[9][0]) {
        double xv;
        if(!value_of(a[9], &xv, 9, "A number")) return false;
        double yv = c + Av * exp(-k * xv);
        part_head("Use the model");
        num(xv, 10, n[0], 40); fmt_acc(yv, n[1], 40);
        sy("y=%s+%se^(-%s" "\xa9" "%s)=%s", cs, As, ks, n[0], n[1]);
        ans_num("y=", yv, "");
    }
    if(a[10][0]) {
        double yv;
        if(!value_of(a[10], &yv, 10, "A number")) return false;
        double w = (yv - c) / Av, xv = -log(w) / k;
        if(!(w > 0) || !isfinite(xv)) return fail("Math ERROR", "The model never reaches this y", 10);
        part_head("Solve the model for x");
        num(yv, 10, n[0], 40); fmt_acc(xv, n[1], 40); num(yv - c, 10, n[3], 40);
        sy("%s=%s+%se^(-%sx)", n[0], cs, As, ks);
        sy("x=-ln(%s" DIV "%s)" DIV "%s=%s", n[3], As, ks, n[1]);
        ans_num("x=", xv, "");
        if(xv != x2) {
            num(x2, 10, n[2], 40); fmt_acc(fabs(x2 - xv), n[4], 40); num(y2, 10, n[5], 40);
            sy("Between y=%s and y=%s: %s-%s=%s", n[0], n[5], x2 > xv ? n[2] : n[1], x2 > xv ? n[1] : n[2], n[4]);
            snprintf(t, sizeof t, "From y=%s to %s:", x2 > xv ? n[0] : n[5], x2 > xv ? n[5] : n[0]); answer_text(t);
            snprintf(t, sizeof t, "%s later", n[4]); answer_text(t);
        }
    }
    if(k > 0) {
        snprintf(t, sizeof t, "What %s means", cs); line(t, true);
        sy("y gets closer and closer to %s: its value", cs);
        broken_lines("after a long time (a hot drink: the room's\ntemperature)");
    }
    model_limits(0);
    return true;
}
/* EDXFIX2: a start and a % change each time counts whole years (or terms): the first whole x past the value, with the
   values either side, and which Year that is (9MA0/01 Oct21 Q5b: x=15.3 is Year 17, the start being Year 1) */
static void model_whole(double A0, double b, double y, double x)
{
    if(!(x > 0) || x > 1e6) return;
    char t[160], ys[40], v0[40], v1[40];
    bool on = fabs(x - round(x)) < 1e-9;
    int n = on ? (int)round(x) + 1 : (int)ceil(x);
    char const *way = b > 1 ? "above" : "below";
    nb(y, 10, ys);
    nb(A0 * pow(b, n - 1), 7, v0); nb(A0 * pow(b, n), 7, v1);
    line("x counts whole years (or terms): try the whole numbers each side", false);
    sy("x=%d: y=%s, x=%d: y=%s", n - 1, v0, n, v1);
    if(on) { sy("x=%d gives %s exactly", n - 1, ys); }
    sy("First %s %s: x=%d", way, ys, n);
    snprintf(t, sizeof t, "First whole x=%d", n); answer_text(t);
    sy("The start is x=0. If the start is Year 1, add 1: it is Year %d", n + 1);
    answer_text("If x=0 is Year 1,");
    snprintf(t, sizeof t, "it is Year %d", n + 1); answer_text(t);
}
static bool t_model(A, uint8_t const *ch)
{
    int from = model_from(ch);
    int m = ch[0] < 3 ? ch[0] : 0;
    bool plus = ch[0] == 3;         /* V110MATHS1: y=c+Ae^(-kx) */
    if(plus) return t_modelc(a, ch);
    bool line_given = from == 1, ten = ch[2] == 1;
    bool logy = from == 5;         /* EDXALG: the points are read off the graph of the logs (9MA0/01 Jun23 Q11) */
    double grad, icpt, x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    char const *L = ten ? "log" : "ln";
    double (*lg)(double) = ten ? log10 : log;
    char t[160], g1[40], i1[40], A1[40], B1[40];
    bool pct = from == 4;              /* V110MATHS2: a start and a percentage each time (7357/2 Jun22 Q10a) */
    if(pct && m == 2) return fail("Math ERROR", "A percentage: y=ab^x or Ae^(kx)", 0);
    head(pct ? "The start, times the same number each time" : m == 0 ? "y=Ae^(kx): ln y=ln A+kx" : m == 1 ? "y=ab^x: log y=log a+x log b" : "y=ax^n: log y=log a+n log x");
    if(pct) {}
    else if(m == 0) { sy("%s y against x: a straight line", L); }
    else if(m == 1) { sy("%s y against x: a straight line", L); }
    else { sy("%s y against %s x: a straight line", L, L); }
    if(m == 0 && ten) return fail("Math ERROR", "y=Ae^(kx): its line is ln y", 2);
    if(pct) {
        double p, y0;
        if(!a[4][0] || !a[5][0]) return fail("Missing Value", a[4][0] ? "Fill in the percentage" : "Fill in the start value", a[4][0] ? 5 : 4);
        if(!value_of(a[4], &y0, 4, "A number") || !value_of(a[5], &p, 5, "A number")) return false;
        if(!(y0 > 0) || !(p > -100) || p == 0) return fail("Range ERROR", y0 > 0 ? "Up: 32, down: -32" : "More than 0", y0 > 0 ? 5 : 4);
        nb(fabs(p), 10, g1); nb(1 + p / 100, 10, B1); nb(y0, 10, A1);
        sy("%s%% %s: multiply by 1%s%s" DIV "100=%s", g1, p > 0 ? "more" : "less", p > 0 ? "+" : "\x87", g1, B1);
        sy("y=%s" "\xa9" "%s^x", A1, B1);
        grad = lg(1 + p / 100); icpt = lg(y0);
    }
    else if(from >= 2 && !logy) {                    /* V110MATHS2: a half-life (or the time to double) (7357/3 Nov20 Q5a) */
        double h, y0 = 100;
        bool dbl = from == 3;
        if(m == 2) return fail("Math ERROR", "A half-life: y=Ae^(kx) or ab^x", 0);
        if(!a[5][0]) return fail("Missing Value", "Fill in the half-life", 5);
        if(!value_of(a[5], &h, 5, "A number") || (a[4][0] && !value_of(a[4], &y0, 4, "A number"))) return false;
        if(!(h > 0) || !(y0 > 0)) return fail("Range ERROR", "More than 0", h > 0 ? 4 : 5);
        double r = dbl ? 2 : 0.5;
        char hs[40];
        nb(h, 10, hs);
        grad = lg(r) / h; icpt = lg(y0);
        nb(grad, 6, g1);
        if(!a[4][0]) line("Start as 100 (%), so y is the % left", false);
        sy(m == 0 ? "After %s: %s=e^(%sk)" : "After %s: %s=b^%s", hs, dbl ? "2" : "0.5", hs);
        sy(m == 0 ? "k=ln %s" DIV "%s=%s" : "log b=log %s" DIV "%s=%s", dbl ? "2" : "0.5", hs, g1);
    }
    else if(line_given) {
        if(!a[7][0] || !a[8][0]) return fail("Missing Value", "Fill in the gradient and intercept", a[7][0] ? 8 : 7);
        if(!value_of(a[7], &grad, 7, "A number") || !value_of(a[8], &icpt, 8, "A number")) return false;
    }
    else {
        for(int i = 3; i <= 6; i++) if(!a[i][0]) return fail("Missing Value", "Fill in both points", i);
        if(!value_of(a[3], &x1, 3, "A number") || !value_of(a[4], &y1, 4, "A number") || !value_of(a[5], &x2, 5, "A number") || !value_of(a[6], &y2, 6, "A number")) return false;
        if(logy) {
            if(x1 == x2) return fail("Math ERROR", "The two points need different x", 5);
            grad = (y2 - y1) / (x2 - x1);
            icpt = y1 - grad * x1;
            char p[4][40];
            num(x1, 10, p[0], 40); num(y1, 10, p[1], 40); num(x2, 10, p[2], 40); num(y2, 10, p[3], 40); nb(grad, 10, g1); nb(icpt, 10, i1);
            sy("On the line: (%s, %s) and (%s, %s)", p[0], p[1], p[2], p[3]);
            sy("Gradient=(%s-%s%s%s)" DIV "(%s-%s%s%s)=%s", p[3], y1 < 0 ? "(" : "", p[1], y1 < 0 ? ")" : "", p[2], x1 < 0 ? "(" : "", p[0], x1 < 0 ? ")" : "", g1);
            sy("Intercept=%s", i1);
            if(!board()->edx) {     /* (AQA asks for the line itself: 7357/3 Jun22 Q7a) */
                snprintf(t, sizeof t, "%s y=%s%s%s%sx", L, i1, grad < 0 ? "" : "+", g1, m == 2 ? ten ? "log " : "ln " : ""); line(t, false);
                answer_text(plab(t));
            }
            goto have_line;
        }
        if(!(y1 > 0 && y2 > 0) || (m == 2 && !(x1 > 0 && x2 > 0))) return fail("Math ERROR", "Logs need values above 0", 4);
        double X1 = m == 2 ? lg(x1) : x1, X2 = m == 2 ? lg(x2) : x2;
        if(X1 == X2) return fail("Math ERROR", "The two points need different x", 5);
        grad = (lg(y2) - lg(y1)) / (X2 - X1);
        icpt = lg(y1) - grad * X1;
        nb(grad, 10, g1);
        sy("Gradient=(%s y" "\xe5\xd2" "-%s y" "\xe5\xd1" ")" DIV "(%sx" "\xe5\xd2" "-%sx" "\xe5\xd1" ")=%s", L, L, m == 2 ? L : "", m == 2 ? L : "", g1);
        sy("Intercept=%s y" "\xe5\xd1" "-gradient" "\xa9" "%sx" "\xe5\xd1" "=%J", L, m == 2 ? L : "", icpt);
    }
have_line:
    nb(grad, 10, g1);
    nb(icpt, 10, i1);
    double Av = ten ? pow(10, icpt) : exp(icpt), Bv = m == 1 ? (ten ? pow(10, grad) : exp(grad)) : grad;
    if(Av < 1e-12 || (m == 1 && Bv < 1e-12)) return fail("Math ERROR", "A constant is all but 0: check\nFrom and the points", board()->edx ? 1 : 3);
    fmt_acc(Av, A1, sizeof A1);
    fmt_acc(Bv, B1, sizeof B1);
    if(pct) {
        if(m == 0) { nb(exp(grad), 10, B1); sy("k=ln %s=%s", B1, g1); }
        ans_num(m ? "a=" : "A=", Av, ""); ans_num(m ? "b=" : "k=", Bv, "");
    }
    else if(m == 0) {
        sy("k=gradient=%s", g1);
        sy("ln A=%s, A=e^%s=%s", i1, i1, A1);
        ans_num("A=", Av, ""); ans_num("k=", grad, "");
    }
    else if(m == 1) {
        sy("%s a=%s, a=%s", L, i1, A1);
        sy("%s b=%s, b=%s", L, g1, B1);
        ans_num("a=", Av, ""); ans_num("b=", Bv, "");
    }
    else {
        sy("n=gradient=%s", g1);
        sy("%s a=%s, a=%s", L, i1, A1);
        ans_num("a=", Av, ""); ans_num("n=", grad, "");
    }
    if(m < 2 && !pct) {                     /* V110MATHS2: "state the yearly percentage increase" (7357/2 Jun23 Q6b) */
        double f = m == 1 ? Bv : exp(grad), pc = (f - 1) * 100;
        char fs[40], ps[40];
        nb(f, 6, fs); nb(fabs(pc), 4, ps);
        part_head("Percentage change for each 1 of x");
        if(m == 0) { sy("e^%s=%s", g1, fs); }
        sy("Each time x goes up by 1, y is multiplied by %s: %s%% %s", fs, ps, pc >= 0 ? "increase" : "decrease");
        an("%s=%s%%", pc >= 0 ? "Increase" : "Decrease", ps);
        if(m == 1 && ten) { sy("Also: y=%s" "\xa9" "10^(%sx)", A1, g1); }
        sy("At the start, x=0: y=%s", A1);
    }
    if(a[9][0]) {
        double xv, yv;
        if(!value_of(a[9], &xv, 9, "A number")) return false;
        yv = m == 0 ? Av * exp(grad * xv) : m == 1 ? Av * pow(Bv, xv) : Av * pow(xv, grad);
        if(!isfinite(yv)) return fail("Math ERROR", NULL, 9);
        part_head("Use the model");
        char xs[40], ys[40];
        nb(xv, 10, xs); fmt_acc(yv, ys, sizeof ys);
        if(m == 0) sy("y=%se^(%s" "\xa9" "%s)=%s", A1, g1, xs, ys);
        else if(m == 1) sy("y=%s" "\xa9" "%s^%s=%s", A1, B1, xs, ys);
        else sy("y=%s" "\xa9" "%s^%s=%s", A1, xs, g1, ys);
        ans_num("y=", yv, "");
    }
    if(a[10][0]) {
        double yv, xv;
        if(!value_of(a[10], &yv, 10, "A number")) return false;
        if(!(yv > 0)) return fail("Math ERROR", "y must be above 0", 10);
        xv = m == 0 ? log(yv / Av) / grad : m == 1 ? log(yv / Av) / log(Bv) : pow(yv / Av, 1 / grad);
        if(!isfinite(xv)) return fail("Math ERROR", NULL, 10);
        part_head("Solve the model for x");
        char xs[40], ys[40];
        nb(yv, 10, ys); fmt_acc(xv, xs, sizeof xs);
        if(m == 0) sy("%s=%se^(%sx): x=ln(%s" DIV "%s)" DIV "%s=%s", ys, A1, g1, ys, A1, g1, xs);
        else if(m == 1 && board()->edx) sy("%s=%s" "\xa9" "%s^x: x=log(%s" DIV "%s)" DIV "log %s=%s", ys, A1, B1, ys, A1, B1, xs);
        else if(m == 1) sy("%s=%s" "\xa9" "%s^x: x=%s", ys, A1, B1, xs);
        else sy("%s=%sx^%s: x=%s", ys, A1, g1, xs);
        ans_num("x=", xv, "");
        if(pct) model_whole(Av, m == 1 ? Bv : exp(grad), yv, xv);
        else if(xv > 0 && xv < 1000 && fabs(xv - round(xv)) > 0.004) {       /* V110MATHS1: "to the nearest minute" */
            long mn = lround(xv * 60);
            sy("(if x is in hours: %d h %d min)", (int)(mn / 60), (int)(mn % 60));
            if(m == 0) { snprintf(t, sizeof t, "If hours: %ld h %ld min", mn / 60, mn % 60); answer_text(t); }
        }
    }
    if(board()->edx && (a[13][0] || a[14][0])) {        /* EDXFIX2: when two models are equal (9MA0/01 Oct21 Q8c) */
        double A2, k2;
        if(m) return fail("Math ERROR", "Two models: y=Ae^(kx) for both", 0);
        if(!a[13][0] || !a[14][0]) return fail("Missing Value", "Two models: fill in both A and k", a[13][0] ? 14 : 13);
        if(!value_of(a[13], &A2, 13, "A number")) return false;
        bool ok = true;
        cx K2 = parse(a[14], 14, &ok);
        if(!ok) return false;
        for(int q = 0; q < S_PI; q++) if(q != 10 && !c_free_of(K2, q)) return fail("Math ERROR", "A number, or with K for the first\nmodel's k: 1.4K", 14);
        k2 = ev_at(K2, 10, grad, -1, 0);
        if(!(A2 > 0) || !isfinite(k2)) return fail("Range ERROR", "More than 0", 13);
        part_head("When the two models are equal");
        char A2s[40], ks[40], ds[40], rs[40], xs[40];
        nb(A2, 10, A2s); nb(k2, 10, ks); nb(k2 - grad, 10, ds); nb(Av / A2, 10, rs);
        if(!c_free_of(K2, 10)) { snprintf(t, sizeof t, "The second k=\x06" "0=%s", ks); cas_work_reset(); cas_work_text("", t, &K2, 1); take(); }
        sy("%se^(%sx)=%se^(%sx)", A1, g1, A2s, ks);
        if(fabs(k2 - grad) < 1e-12) { line("The same k: they are never equal, or always", false); answer_p(fabs(Av - A2) < 1e-9 * Av ? "Always equal" : "Never equal"); }
        else {
            double T = log(Av / A2) / (k2 - grad);
            fmt_acc(T, xs, sizeof xs);
            sy("Divide: %s" DIV "%s=e^(%sx-%s%s%s x)", A1, A2s, ks, grad < 0 ? "(" : "", g1, grad < 0 ? ")" : "");
            sy("%s=e^(%sx)", rs, ds);
            sy("Take ln: x=ln(%s)" DIV "%s%s%s=%s", rs, k2 < grad ? "(" : "", ds, k2 < grad ? ")" : "", xs);
            if(T < 0) line("It is before the start (x is negative)", false);
            ans_num("Equal at x=", T, "");
        }
    }
    if(board()->edx) {              /* 9MA0/02 Oct21 Q10c: "interpret the constant a" */
        line("What the constants mean", true);
        sy("%s is the value of y when x=%d: %s", m ? "a" : "A", m == 2, A1);
        if(m == 1) { sy("b: y is multiplied by %s each time x goes up by 1", B1); }
    }
    if(board()->edx && m < 2) {     /* EDXALG: how far to trust it (9MA0/02 Jun24 Q13d) */
        line("Is an estimate reliable?", true);
        line("Inside the x values of the data: yes.", false);
        line("Far outside them (extrapolation): no, the", false);
        line("trend may not go on", false);
    }
    model_limits(m == 2 || grad == 0 ? 0 : grad > 0 ? 1 : -1);
    return true;
}

/* ai+bj as the mark scheme writes it: 4i\x87j, 3i, \x872j, 0 (acc: to the accuracy asked) */
static void ij_txt(double i, double j, bool acc, char *out, int size)
{
    char s[2][40];
    double v[2] = { i, j };
    int n = 0;
    out[0] = 0;
    for(int c = 0; c < 2; c++) {
        if(v[c] == 0) continue;
        if(acc) fmt_acc(fabs(v[c]), s[c], sizeof s[c]); else nb(fabs(v[c]), 10, s[c]);
        if(!strcmp(s[c], "1")) s[c][0] = 0;
        int l = strlen(out);
        snprintf(out + l, size - l, "%s%s%s", v[c] < 0 ? "\x87" : n ? "+" : "", s[c], c ? "j" : "i");
        n++;
    }
    if(!n) snprintf(out, size, "0");
}
/* x\xe5\xc2 with a negative x in brackets */
static void sq_txt(double v, char *out, int size)
{
    snprintf(out, size, v < 0 ? "(%s)" SQ : "%s" SQ, gg(v));
}

/* a vector answer row: label (ci)i+(cj)j */
static void value_ij(char const *l, cx ci, cx cj)
{
    expr_t *r = text_row(l), *e1 = m2_new(NULL, 0, false), *e2 = m2_new(NULL, 0, false);
    if(r && e1 && e2) {
        bool low = cas_show_lower;
        cas_show_lower = true;
        cas_show(ci, e1);
        cas_show(cj, e2);
        cas_show_lower = low;
        /* 3ti+(7t+4)j: brackets only round a sum or a minus; 1i is i, 0i is left out */
        cursor_t c = { r, r->n };
        cx p[2] = { ci, cj };
        expr_t *pe[2] = { e1, e2 };
        int n = 0;
        for(int k = 0; k < 2; k++) {
            int64_t v;
            bool isint = c_integer(p[k], &v);
            if(isint && v == 0) continue;
            int ty = c_type(p[k]);
            bool neg = isint ? v < 0 : (ty == C_MUL && c_n(p[k]) && c_integer(c_arg(p[k], 0), &v) && v < 0);
            bool br = ty == C_ADD || (neg && !isint);
            if(n && !br && !neg) m2_insert_string(&c, "+");
            if(isint && v == 1) {}
            else if(isint && v == -1) m2_insert_string(&c, "\x87");
            else {
                if(br) m2_insert_string(&c, n ? "+(" : "(");
                m2_insert_expr(&c, pe[k]);
                if(br) m2_insert_string(&c, ")");
            }
            m2_insert_string(&c, k ? "j" : "i");
            n++;
        }
        if(!n) m2_insert_string(&c, "0");
        S->shown(NULL, r);
        r = NULL;
    }
    m2_free(r); m2_free(e1); m2_free(e2);
}


//--- V1SOLVE2: statistics -------------------------------------------------------------------

/* Binomial distribution X~B(n, p): mean and variance, then each probability asked, written as P(X≤k)
   from the cumulative tables as the mark scheme does (AQA 7357/3 Jun24 Q15: B(48, 0.175)) */
/* the same on each of a[13] days: P to that power (7357/3 Jun19 Q13c(i)) */
static bool bd_days(A, double r)
{
    double d;
    char t[120], ds[24];
    if(!a[13][0]) return true;
    if(!value_of(a[13], &d, 13, "A whole number")) return false;
    if(!(d >= 1 && d == floor(d) && d <= 1000)) return fail("Range ERROR", "A whole number, 1 or more", 13);
    nb(d, 10, ds); 
    sy("All of %s days: (%F)^%s=%J", ds, r, ds, pow(r, d));
    snprintf(t, sizeof t, "On all %s=", ds);
    ans_num(t, pow(r, d), "");
    return true;
}
/* P(lo..hi | glo..ghi), whole numbers: from the one distribution (Edexcel) */
static bool bd_given(A, dist_t const *B, double lo, double hi, char const *in, double glo, double ghi, char const *G, double pg)
{
    double n = B->a, L = fmax(fmax(lo, glo), 0), H = fmin(fmin(hi, ghi), n), pb = L <= H ? dm_prob(B, TAIL_RANGE, L, H) : 0;
    char both[80] = "";
    if(!isfinite(pb)) return fail("Math ERROR", NULL, 15);
    if(L <= H) in_txt(L == 0 && !isfinite(fmax(lo, glo)) ? -INFINITY : L, H == n && !isfinite(fmin(hi, ghi)) ? INFINITY : H, true, both, sizeof both);
    head("Given that: conditional");
    sy("P(%s)=%D", G, pg);
    given_out(in, G, both, pb, pg);
    if(a[17][0] && !aim_line(a, 17, pb / pg)) return false;
    next_part();
    return true;
}
static bool t_bdist(A)
{
    double n = NAN, p = NAN;
    char ns[32], ps[32], v1[40], v2[40];
    if((a[0][0] && !value_of(a[0], &n, 0, "n: a whole number")) || (a[1][0] && !value_of(a[1], &p, 1, "p: 0 to 1"))) return false;
    if(a[0][0] && !(n >= 1 && n == floor(n) && n <= 100000)) return fail("Range ERROR", "n: a whole number", 0);
    if(a[1][0] && !(p >= 0 && p <= 1)) return fail("Range ERROR", "p: 0 to 1", 1);
    if(!a[0][0] || !a[1][0]) {
        /* V110MATHS3: n or p from the mean and the variance (7357/3 Nov21 Q11, Jun22 Q14c) */
        double me = NAN, va = NAN;
        if(!a[11][0] && !a[12][0]) return fail("Missing Value", a[0][0] ? "p: 0 to 1" : "n: a whole number", a[0][0] ? 1 : 0);
        if((a[11][0] && !value_of(a[11], &me, 11, "Mean: a number")) || (a[12][0] && !value_of(a[12], &va, 12, "Variance: a number"))) return false;
        if((!isnan(me) && !(me > 0)) || (!isnan(va) && !(va > 0))) return fail("Range ERROR", "Above 0", isnan(me) || me > 0 ? 12 : 11);
        head("Find n or p: mean=np, variance=np(1-p)");
        nb(me, 10, v1); nb(va, 10, v2); nb(n, 10, ns); nb(p, 10, ps);
        double p2 = NAN;
        if(isnan(p) && !isnan(me) && (!isnan(va) || !isnan(n))) {
            if(!isnan(n)) { p = me / n; nb(p, 10, ps); sy("p=mean" DIV "n=%s" DIV "%s=%s", v1, ns, ps); }
            else {
                sy("1-p=variance" DIV "mean=%s" DIV "%s=%J", v2, v1, va / me);
                p = 1 - va / me;
                nb(p, 10, ps);
                sy("p=%s", ps);
            }
        }
        else if(isnan(p) && !isnan(n)) {        /* np(1-p)=variance: two values */
            double k = va / n, d = 1 - 4 * k;
            if(d < -1e-12) return fail("No Solution", "np(1-p) is at most n" DIV "4", 12);
            if(d < 0) d = 0;
            nb(k, 10, ps);
            sy("%sp(1-p)=%s, so p-p" SQ "=%s", ns, v2, ps);
            sy("p" SQ "-p+%s=0", ps);
            p = (1 - sqrt(d)) / 2; p2 = (1 + sqrt(d)) / 2;
            nb(p, 5, ps); nb(p2, 5, v1);
            sy("p=%s or p=%s", ps, v1);
            if(d > 0) { ans_num("p=", p, ""); ans_num("or p=", p2, ""); return true; }
        }
        if(!(p > 0 && p < 1)) return fail("Math ERROR", "Not enough given, or no p\nbetween 0 and 1 fits", 11);
        if(isnan(n)) {
            n = !isnan(me) ? me / p : va / (p * (1 - p));
            nb(n, 10, ns); nb(p, 10, ps);
            if(!isnan(me)) sy("n=mean" DIV "p=%s" DIV "%s=%s", v1, ps, ns);
            else sy("n=variance" DIV "(p(1-p))=%s", ns);
        }
        ans_num("p=", p, "");
        if(fabs(n - round(n)) > 1e-6) { ans_num("n=", n, ""); line("n is not a whole number: check the values", false); return true; }
        n = round(n);
        ans_num("n=", n, "");
        next_part();
    }
    dist_t B = { D_BINOMIAL, n, p, 0 };
    nb(n, 10, ns); nb(p, 10, ps);
    head("Mean and variance");
    sy("X~B(%s, %s)", ns, ps);
    nb(n * p, 10, v1); nb(n * p * (1 - p), 10, v2);
    char v1b[24], v2b[24];
    nb(n * p, 5, v1b); nb(n * p * (1 - p), 5, v2b);
    sy("Mean=np=%s" "\xa9" "%s=%s", ns, ps, v1);
    sy("Variance=np(1-p)=%s" "\xa9" "%s" "\xa9" "(1-%s)=%s", ns, ps, ps, v2);      /* V110MATHS3: with its numbers, the method mark */
    an("Mean=%s", v1);
    an("Variance=%s", v2);
    sy("SD=" ROOT "variance=%J", sqrt(n * p * (1 - p)));
    next_part();
    static char const *const rel[5] = { "=", LE, "<", GE, ">" };
    bool any = false, gv;
    double glo, ghi, pg = 1;
    char G[80] = "";
    if(!given_rows(a, 15, true, &glo, &ghi, &gv)) return false;
    if(gv) {
        if(a[13][0]) return fail("Too Many Values", "Same on each of: not with Given", 13);
        pg = dm_prob(&B, TAIL_RANGE, fmax(glo, 0), fmin(ghi, n));
        if(!(fmax(glo, 0) <= fmin(ghi, n)) || !(pg > 0)) return fail("Math ERROR", "Given: that never happens (P=0)", 15);
        in_txt(glo, ghi, true, G, sizeof G);
    }
    for(int i = 0; i < 5; i++) {
        if(!a[3 + i][0]) continue;
        double k;
        if(!value_of(a[3 + i], &k, 3 + i, "A whole number")) return false;
        if(k != floor(k)) return fail("Range ERROR", "A whole number", 3 + i);
        char ks[24], km[24], P[48];
        nb(k, 10, ks);
        snprintf(P, sizeof P, "P(X%s%s)", rel[i], ks);
        if(gv) {
            char in[40];
            snprintf(in, sizeof in, "X%s%s", rel[i], ks);
            if(!bd_given(a, &B, i == 0 || i == 3 ? k : i == 4 ? k + 1 : -INFINITY, i == 0 || i == 1 ? k : i == 2 ? k - 1 : INFINITY, in, glo, ghi, G, pg)) return false;
            any = true;
            continue;
        }
        head(P);
        double r, lo = NAN;
        if(i == 0) r = dm_pdf(&B, k);
        else if(i == 1) r = dm_prob(&B, TAIL_LE, k, 0);
        else if(i == 2) r = k >= 1 ? dm_prob(&B, TAIL_LE, k - 1, 0) : 0;
        else { lo = (i == 3 ? k - 1 : k) >= 0 ? dm_prob(&B, TAIL_LE, i == 3 ? k - 1 : k, 0) : 0; r = (i == 3 ? k : k + 1) <= 0 ? 1 : dm_prob(&B, TAIL_GE, i == 3 ? k : k + 1, 0); }
        if(!isfinite(r)) return fail("Math ERROR", NULL, 3 + i);
        nb(k - 1, 10, km);
        if(i == 0) { sy("=%sC%s(%s)^%s(1-%s)^%J", ns, ks, ps, ks, ps, n - k); }
        if(i == 2) { sy("=P(X" LE "%s)", km); }
        if(i >= 3) {
            sy("=1-P(X" LE "%s)", i == 3 ? km : ks);
            sy("=1-%J", lo);
        }
        sy("=%J", r);
        strncat(P, "=", sizeof P - strlen(P) - 1);
        acc_line(P, r, "");
        ans_num(P, r, "");
        if(board()->edx && a[17][0] && !aim_line(a, 17, r)) return false;
        if(!bd_days(a, r)) return false;
        next_part();
        any = true;
    }
    if(a[9][0] || a[10][0]) {
        double lo, hi;
        if(!a[9][0] || !a[10][0]) return fail("Missing Value", "Fill in both a and b", a[9][0] ? 10 : 9);
        if(!value_of(a[9], &lo, 9, "A whole number") || !value_of(a[10], &hi, 10, "A whole number")) return false;
        if(lo != floor(lo) || hi != floor(hi) || lo > hi) return fail("Range ERROR", "Whole numbers, a up to b", 9);
        char hs[24], lm[24], P[64], c1[40], c2[40];
        nb(hi, 10, hs); nb(lo - 1, 10, lm);
        snprintf(P, sizeof P, "P(%s" LE "X" LE "%s)", gg(lo), hs);
        if(gv) {
            char in[60];
            in_txt(lo, hi, true, in, sizeof in);
            return bd_given(a, &B, lo, hi, in, glo, ghi, G, pg);
        }
        head(P);
        double ph = dm_prob(&B, TAIL_LE, hi, 0), pl = lo >= 1 ? dm_prob(&B, TAIL_LE, lo - 1, 0) : 0, r = dm_prob(&B, TAIL_RANGE, lo, hi);
        nb(ph, 10, c1); nb(pl, 10, c2);
        sy("=P(X" LE "%s)-P(X" LE "%s)", hs, lm);
        sy("=%s-%s", c1, c2);
        sy("=%J", r);
        strncat(P, "=", sizeof P - strlen(P) - 1);
        acc_line(P, r, "");
        ans_num(P, r, "");
        if(board()->edx && a[17][0] && !aim_line(a, 17, r)) return false;
        if(!bd_days(a, r)) return false;
        next_part();
        any = true;
    }
    if(board()->edx && (a[17][0] || gv) && !any) return fail("Missing Value", gv ? "Given: fill in what is asked too" : "Aim: fill in the x to compare", 3);
    /* V110MATHS3: "comment on whether X is appropriate" (7357/3 Jun24 Q15f): the scheme's reasons, two are enough */
    head("Is X a suitable model? Give two");
    line("Yes, because:", false);
    sy("n=%s and p=%s match the question's numbers", ns, ps);
    line("each one is ___ or not: two outcomes", false);
    line("one doesn't affect the next", false);
    line("No, because:", false);
    sy("n: not always %s of them (not full)", ns);
    sy("p: not always %s, e.g. busy times", ps);
    line("groups together: not independent", false);
    sy("a sample's mean isn't near %s, or its variance isn't near %s", v1b, v2b);
    return true;
}

/* Correlation: a hypothesis test of the PMCC (AQA 7357/3 Jun24 Q16: r = -0.45, n = 50, 2.5%, critical value
   0.2787): H0, H1 in rho; the critical value (given, or from n); the comparison; the conclusion */
static bool t_corr(A, uint8_t const *ch)
{
    double r, lv, n = 0, cv;
    if(!value_of(a[0], &r, 0, "r: -1 to 1")) return false;
    if(!(r >= -1 && r <= 1)) return fail("Range ERROR", "r: -1 to 1", 0);
    if(!level_of(a[3], &lv, 3)) return false;
    int h = ch[2] < 3 ? ch[2] : 0;                 /* 0 negative, 1 positive, 2 any */
    char t[160], rs[32], cs[32];
    nb(r, 10, rs);
    level_said();
    head("Hypotheses");
    snprintf(t, sizeof t, "H0: " "\xe6\x50" "=0"); line(t, false);
    char ta[60];
    snprintf(ta, sizeof ta, "(%c) %s", part, t); answer_text(ta);
    snprintf(t, sizeof t, "H1: " "\xe6\x50" "%s0", h == 0 ? "<" : h == 1 ? ">" : NE); line(t, false);
    snprintf(ta, sizeof ta, "    %s", t); answer_text(ta);
    line("(" "\xe6\x50" ": the population's correlation)", false);
    part_head("Compare with the critical value");
    if(a[4][0]) {
        if(!value_of(a[4], &cv, 4, "A number")) return false;
        cv = fabs(cv);
        if(cv > 1) return fail("Range ERROR", "Critical value: 0 to 1", 4);
        nb(cv, 10, cs);
        sy("Critical value (given): %s", cs);
    }
    else {
        if(!a[1][0]) return fail("Missing Value", "Fill in n, or the critical value", 1);
        if(!value_of(a[1], &n, 1, "n: a whole number")) return false;
        if(!(n >= 4 && n == floor(n))) return fail("Range ERROR", "n: a whole number, 4 or more", 1);
        double tail = h == 2 ? lv / 2 : lv, tv;
        dist_t T = { D_STUDENT, n - 2, 0, 0 };
        if(!dm_inverse(&T, TAIL_LE, 1 - tail, &tv)) return fail("Math ERROR", NULL, 1);
        cv = tv / sqrt(n - 2 + tv * tv);
        nb(cv, 4, cs);
        sy("Critical value (n=%J, %J%%, %s): %s", n, lv * 100, h == 2 ? "2-tailed" : "1-tailed", cs);
    }
    double sr = h == 0 ? -r : h == 1 ? r : fabs(r);
    bool same = fabs(sr - cv) < 1e-9, reject = !same && sr > cv;     /* (0.9, n=4, 10%: the critical value is 0.9 exactly) */
    char c4[32];
    nb(fabs(r), 10, c4);
    if(same) line("r is the critical value, not beyond it: do not reject", false);
    else if(!strcmp(c4, cs)) {                      /* (equal only as rounded: more figures) */
        nb(cv, 7, cs);
        sy("They round to the same: more exactly it is %s. With the tables' 4 decimals it is a tie", cs);
    }
    if(h == 0) snprintf(t, sizeof t, "%s %s " "\x87" "%s", rs, reject ? "<" : GE, cs);
    else if(h == 1) snprintf(t, sizeof t, "%s %s %s", rs, reject ? ">" : LE, cs);
    else snprintf(t, sizeof t, "|%s| %s %s", rs, reject ? ">" : LE, cs);
    line(t, false);
    char tb[170];
    snprintf(tb, sizeof tb, "(%c) %s", part, t);
    answer_text(tb);
    part_head("Conclusion");
    line(reject ? "Reject H0." : "Do not reject H0.", false);
    snprintf(tb, sizeof tb, "%s evidence to suggest\n%s correlation between\n___ and ___", reject ? "Sufficient" : "Insufficient", h == 0 ? "a negative" : h == 1 ? "a positive" : "a");
    broken_lines(tb);
    ctx_hint("height and mass");
    sig_line(lv, reject);
    snprintf(t, sizeof t, "(%c) %s", part, reject ? "Reject H0" : "Do not reject H0");
    answer_text(t);
    if(board()->edx && r) {                         /* "describe the relationship" (9MA0/31 Jun22 Q6a) */
        line("In words, from the sign of r:", false);
        line(r < 0 ? "as ___ increases, ___ decreases" : "as ___ increases, ___ increases", false);
    }
    return true;
}

//--- V1SOLVE2: mechanics --------------------------------------------------------------------

/* Variable acceleration: s, v or a as a function of t (in a line, or with a j part); differentiate down
   (v = ds/dt, a = dv/dt), integrate up with c from a start value; values at a time */
/* V110MATHS2: a fact given (v=10 when t=3): the letter in it, or the time (f: that quantity; K: the letter, -1: none) */
static bool va_fact(A, cx f, char const *q, int T, cx (*all)[2], bool two)
{
    bool ok = true;
    cx val = parse(a[10], 10, &ok), at = a[11][0] ? parse(a[11], 11, &ok) : 0;
    if(!ok) return false;
    int K = -1;
    for(int s = 0; s < 26 && K < 0; s++) if(s != T && s != S_C && !c_free_of(f, s)) K = s;
    char h[60], l[24];
    if(!at) {                               /* when is it so? */
        if(K >= 0) return fail("Missing Value", "When t=: to find the letter", 11);
        snprintf(h, sizeof h, "When %s=%s", q, a[10]);
        head(h);
        cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ f, val }, 2);
        cx r = cas_solve(c_rel(R_EQ, f, val), T);
        cas_work_reset();
        cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ f, val }, 2);
        if(!r || cas_error) { cas_error = 0; return fail("Math ERROR", "No time found", 10); }
        int n = c_type(r) == C_LIST ? c_n(r) : 1, got = 0;
        cx keep[6];
        for(int i = 0; i < n && got < 6; i++) {
            cx v = c_type(r) == C_LIST ? c_arg(r, i) : r;
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            double d = cas_eval(v, NULL);
            if(isfinite(d) && d >= -1e-12) { keep[got++] = v; cas_work_text("", "t = \x06" "0", (cx[]){ v }, 1); }
        }
        if(!got) return fail("Math ERROR", "Never, for t" GE "0", 10);
        take();
        if(got < n) line("t" GE "0, so not the others", false);
        for(int i = 0; i < got; i++) val_p("t=", keep[i]);
        next_part();
        return true;
    }
    if(K < 0) {
        /* no letter: is it so? */
        head("Check the value given");
        cx v = simp_sub(f, T, at);
        snprintf(l, sizeof l, "%s = \x06" "0", q);
        cas_work_text("", l, (cx[]){ v }, 1);
        take();
        val_p("Value=", v);
        next_part();
        return true;
    }
    snprintf(h, sizeof h, "%s=%s when t=%s", q, a[10], a[11]);
    head(h);
    int nt = c_type(f) == C_ADD ? c_n(f) : 1;       /* put in, term by term: 10 = 27k-9k+3+1 */
    cx pt[8];
    char fm[40] = "";
    for(int i = 0; i < nt && i < 8; i++) {
        int n = (int)strlen(fm);
        pt[i] = simp_sub(nt > 1 ? c_arg(f, i) : f, T, at);
        if(nt <= 7) snprintf(fm + n, sizeof fm - n, "%s\x06%d", i ? " + " : "", i);
    }
    cx sum = simp_sub(f, T, at);
    if(cas_error) return fail("Math ERROR", NULL, 11);
    if(nt > 1 && nt <= 6) { int n = (int)strlen(fm); snprintf(fm + n, sizeof fm - n, " = \x06%d", nt); pt[nt] = val; cas_work_text("", fm, pt, nt + 1); }
    cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ sum, val }, 2);
    take();
    cx r = cas_solve(c_rel(R_EQ, sum, val), K);
    cas_work_reset();
    if(r && c_type(r) == C_LIST) r = c_n(r) ? c_arg(r, 0) : 0;
    if(r && c_type(r) == C_REL) r = c_arg(r, 1);
    if(!r || cas_error) { cas_error = 0; return fail("Math ERROR", "No value of the letter fits", 10); }
    snprintf(l, sizeof l, "%c = \x06" "0", 'a' + K);
    cas_work_text("", l, (cx[]){ r }, 1);
    take();
    snprintf(l, sizeof l, "%c=", 'a' + K);
    val_p(l, r);
    next_part();
    for(int k = 0; k < 3; k++) for(int c = 0; c < (two ? 2 : 1); c++) if(all[k][c]) all[k][c] = simp_sub(all[k][c], K, r);
    return !cas_error || fail("Math ERROR", NULL, -1);
}
/* the times (0 or more) when e is 0, in order */
static int va_zeros(cx e, int T, cx *o, int max)
{
    cx r = zeros_of(e, T);
    cas_work_reset();
    if(!r || cas_error) { cas_error = 0; return 0; }
    int n = c_type(r) == C_LIST ? c_n(r) : 1, m = 0;
    for(int i = 0; i < n && m < max; i++) {
        cx v = c_type(r) == C_LIST ? c_arg(r, i) : r;
        if(c_type(v) == C_REL) v = c_arg(v, 1);
        double d = cas_eval(v, NULL);
        if(!isfinite(d) || d < -1e-12) continue;
        int j = m++;
        while(j && cas_eval(o[j - 1], NULL) > d) { o[j] = o[j - 1]; j--; }
        o[j] = v;
    }
    return m;
}
/* an exact value a paper would not want (ln 1168): its decimal */
static bool va_ugly(cx v)
{
    int ty = c_type(v);
    if(ty == C_FN || ty == C_FLT) return true;
    if(ty == C_POW && (c_type(c_arg(v, 0)) == C_SYM)) return true;
    if(ty != C_NUM && ty != C_SYM) for(int i = 0; i < c_n(v); i++) if(va_ugly(c_arg(v, i))) return true;
    return false;
}
static void va_put(char const *l, cx v, char const *unit)
{
    if(!va_ugly(v)) { val_p(l, v); return; }
    double d = cas_eval(v, NULL);
    sy("%s%F %s", l, d, unit);
    ans_num(l, d, unit);
}
/* V110MATHS2: along a line: when it is at rest, its greatest velocity, the distance when it turns back */
/* EDXFIX7: every zero of e in o and p, in order: the exact ones, then those a scan of lo..hi adds (cas_solve finds one root of sin 2t = 0) */
enum { VA_MAX = 40 };
static int va_times(cx e, int T, double lo, double hi, cx *o, double *p)
{
    if(!e || c_free_of(e, T)) return 0;
    int n = va_zeros(e, T, o, 6), e0 = cas_error;
    for(int i = 0; i < n; i++) p[i] = cas_eval(o[i], NULL);
    cx r = cas_solve_between(e, T, lo, hi + (hi - lo) * 1e-3);
    cas_error = e0;
    for(int k = r ? c_n(r) - 1 : -1; k >= 0 && n < VA_MAX; k--) {
        cx w = c_arg(r, k);
        double v = cas_eval(w, NULL);
        int i = v > hi + 1e-9 ? -1 : n;
        for(int j = 0; j < n; j++) if(fabs(p[j] - v) < 1e-6) i = -1;
        if(i < 0) continue;
        for(; i && p[i - 1] > v; i--) { p[i] = p[i - 1]; o[i] = o[i - 1]; }
        p[i] = v; o[i] = w; n++;
    }
    return n;
}
static void va_motion(cx s, cx v, cx ac, int T, double t0, double t1)
{
    cx z[VA_MAX], y[VA_MAX];
    double p[VA_MAX], lo = isfinite(t0) ? t0 : 0, hi = t1 > lo ? t1 : lo + 30;
    int m = va_times(ac, T, lo, hi, y, p), n = va_times(v, T, lo, hi, z, p);
    if(m > 6) m = 6;
    if(n) {
        head("At rest: v=0");
        cas_work_text("", "\x06" "0 = 0", (cx[]){ v }, 1);
        for(int i = 0; i < n; i++) cas_work_text("", "t = \x06" "0", (cx[]){ z[i] }, 1);
        take();
        for(int i = 0; i < n && i < 6; i++) va_put("At rest: t=", z[i], "s");
        if(n > 6) answer_text("(more times: see Working)");
        next_part();
    }
    for(int i = 0; i < m; i++) {
        double d = cas_eval(y[i], NULL), e = 1e-4 * (1 + d), b = ev_at(ac, T, d - e, -1, 0), c = ev_at(ac, T, d + e, -1, 0);
        if(!(b * c < 0)) continue;
        cx vm = simp_sub(v, T, y[i]);
        if(!vm || cas_error) { cas_error = 0; continue; }
        head(b > 0 ? "Greatest v: a=0" : "Least v: a=0");
        cas_work_text("", "\x06" "0 = 0", (cx[]){ ac }, 1);
        cas_work_text("", "t = \x06" "0", (cx[]){ y[i] }, 1);
        take();
        line(b > 0 ? "a goes from + to \x87 there, so v is greatest" : "a goes from \x87 to + there, so v is least", false);
        cas_work_text("", "v = \x06" "0", (cx[]){ vm }, 1);
        take();
        va_put(b > 0 ? "Greatest v: t=" : "Least v: t=", y[i], "s");
        va_put("v=", vm, "m/s");
        next_part();
    }
    if(s && c_free_of(s, S_C) && !c_free_of(s, T)) {        /* back at O (7356/1 Nov20 Q15b) */
        cx pc[8];
        int k = cas_poly(cas_expand(s), T, pc, 7) >= 1 ? va_zeros(s, T, y, 6) : 0;     /* (a power series only: t with e^t has no exact time) */
        cas_error = 0;
        bool any = false;
        for(int i = 0; i < k; i++) if(cas_eval(y[i], NULL) > lo + 1e-9) any = true;
        if(any) {
            head("At O: s=0");
            cas_work_text("", "\x06" "0 = 0", (cx[]){ s }, 1);
            take();
            for(int i = 0; i < k; i++) {
                double d = cas_eval(y[i], NULL);
                if(!(d > lo + 1e-9)) continue;
                sy("t=%H s", d);
                acc_line("t=", d, "s");
                ans_num("At O: t=", d, "s");
            }
            /* V200AQAMATHS: "find when the displacement is positive": the times between, by s at one time in each */
            double from = lo;
            for(int i = 0; i <= k; i++) {
                double d = i < k ? cas_eval(y[i], NULL) : INFINITY;
                if(!(d > from + 1e-9)) continue;
                double sv = ev_at(s, T, isfinite(d) ? (from + d) / 2 : from + 1, -1, 0);
                char t[80], q[24], w[24];
                num(from, 8, q, sizeof q);
                if(isfinite(d)) { num(d, 8, w, sizeof w); snprintf(t, sizeof t, "s %s 0 for %s<t<%s", sv > 0 ? ">" : "<", q, w); }
                else snprintf(t, sizeof t, "s %s 0 for t>%s", sv > 0 ? ">" : "<", q);
                if(!isfinite(sv)) break;
                line(t, false);
                if(sv > 0) answer_text(t);
                from = d;
            }
            next_part();
        }
    }
    if(!s || !isfinite(t1) || !(t1 > lo)) return;
    s = cas_subst(s, S_C, c_int(0));
    double at = lo, s0 = ev_at(s, T, lo, -1, 0), tot = 0;
    head("Distance travelled");
    for(int i = 0; i <= n; i++) {
        double d = i < n ? p[i] : t1;
        if(d <= at + 1e-9 || d > t1 + 1e-9) continue;
        double s1 = ev_at(s, T, d, -1, 0);
        sy("From t=%F to %F: %F m%s", at, d, s1 - s0, s1 < s0 ? " (backwards: count it as a plus)" : "");
        tot += fabs(s1 - s0);
        s0 = s1; at = d;
    }
    double sum = 0, h = (t1 - lo) / 600;                /* the same, summed: a break in v, or a zero missed */
    for(int i = 0; i < 600; i++) sum += h * fabs(ev_at(v, T, lo + h * (i + 0.5), -1, 0));
    if(!(fabs(sum - tot) <= 0.03 * sum + 1e-9)) { line("Not so: v has a break, or too many zeros", false); answer_text("(no distance found)"); next_part(); return; }
    acc_line("Distance=", tot, "m");
    ans_num("Distance=", tot, "m");
    next_part();
}
static void va_size(char const *nm, cx i, cx j);       /* x_paper2.h */
static bool t_varacc(A, uint8_t const *ch)
{
    int g = ch[0] < 3 ? ch[0] : 0;                 /* 0 s, 1 v, 2 a */
    bool two = a[2][0] != 0;
    if(!cas_ready()) return false;
    bool ok = true;
    cx f[2] = { parse(a[1], 1, &ok), two ? parse(a[2], 2, &ok) : 0 };
    cx T0 = a[3][0] ? parse(a[3], 3, &ok) : c_int(0);
    if(!ok) return false;
    int T = 19;
    for(int c = 0; c < 2; c++) if(f[c] && !c_free_of(f[c], S_X) && c_free_of(f[c], T)) f[c] = cas_subst(f[c], S_X, c_sym(T));   /* (t typed as x) */
    cx q[3][2] = { { 0 } };                         /* s, v, a; i and j parts */
    for(int c = 0; c < 2; c++) q[g][c] = f[c];
    static char const *const nm[3] = { "s", "v", "a" };
    int fact = a[10][0] ? (ch[9] == 1 ? 0 : ch[9] == 2 ? 2 : 1) : -1;       /* V110MATHS2: v, s or a at a time */
    if(fact < 0 && a[11][0]) return fail("Missing Value", "Its value then", 10);
    int comp = a[10][0] && ch[9] >= 3 ? ch[9] - 3 : -1;     /* the i or j part of s is a number: when, then where (the specimen 7357/2 Q15b) */
    if(comp >= 0) { fact = -1; if(!two) return fail("Missing Value", "j part: for a vector", 2); }
    if(fact >= 0 && two) return fail("Math ERROR", "With i and j: the i or the j part of s", 10);
    if(fact == g) { if(!va_fact(a, q[g][0], nm[g], T, q, two)) return false; fact = -1; }
    char t[120];
    /* down: differentiate */
    for(int k = g; k < 2; k++) {
        head(k == 0 ? "v=ds/dt: differentiate" : "a=dv/dt: differentiate");
        for(int c = 0; c < (two ? 2 : 1); c++) {
            q[k + 1][c] = cas_diff(q[k][c], T);
            q[k + 1][c] = c_free_of(q[k][c], S_E) ? cas_simplify(q[k + 1][c]) : cas_expand(q[k + 1][c]);     /* (V110MATHS2: e's terms one by one) */
            if(cas_error) return fail("Math ERROR", NULL, 1);
        }
        if(two) cas_work_text("", k == 0 ? "v = (\x06" "0)i + (\x06" "1)j" : "a = (\x06" "0)i + (\x06" "1)j", (cx[]){ q[k + 1][0], q[k + 1][1] }, 2);
        else cas_work_text("", k == 0 ? "v = \x06" "0" : "a = \x06" "0", (cx[]){ q[k + 1][0] }, 1);
        take();
        snprintf(t, sizeof t, "%s=", nm[k + 1]);
        if(two) value_ij(lab(t), q[k + 1][0], q[k + 1][1]);
        else val_l(t, q[k + 1][0]);
        if(two && !a[8][0]) va_size(nm[k + 1], q[k + 1][0], q[k + 1][1]);
        next_part();
        if(fact == k + 1) { if(!va_fact(a, q[k + 1][0], nm[k + 1], T, q, two)) return false; fact = -1; }
    }
    /* up: integrate, c from the start */
    for(int k = g; k > 0; k--) {
        int si = k == 2 ? 4 : 6;                    /* the start v (4, 5) or s (6, 7) fields */
        head(k == 2 ? "v=" "\xe6\xbb" "a dt: integrate" : "s=" "\xe6\xbb" "v dt: integrate");
        bool have = a[si][0] && (!two || a[si + 1][0]);
        if(a[si][0] && two && !a[si + 1][0]) return fail("Missing Value", "Fill in its j part too", si + 1);
        for(int c = 0; c < (two ? 2 : 1); c++) {
            int wn = cas_work_n();
            cx I = cas_integrate(q[k][c], T);
            cas_work_trim(wn);                      /* not its "Take out 6: ∫t dx" lines */
            if(!I || cas_error) return fail("Math ERROR", "No exact integral found", 1);
            cx C0 = c_sym(S_C);
            if(have) {
                cx v0 = parse(a[si + c], si + c, &ok);
                if(!ok) return false;
                cx at0 = simp_sub(I, T, T0);
                C0 = cas_simplify(c_sub(v0, at0));
                cas_work_text(c ? "j:" : two ? "i:" : "", "\x06" "0 + c = \x06" "1 when t = \x06" "2: c = \x06" "3", (cx[]){ I, v0, T0, C0 }, 4);
            }
            else cas_work_text(c ? "j:" : two ? "i:" : "", "\x06" "0 + c", (cx[]){ I }, 1);
            q[k - 1][c] = have ? c_free_of(I, S_E) ? cas_simplify(c_add(I, C0)) : c_add(I, C0) : c_add(I, c_sym(S_C));
            if(cas_error) return fail("Math ERROR", NULL, si);
        }
        take();
        snprintf(t, sizeof t, "%s=", nm[k - 1]);
        if(two) value_ij(lab(t), q[k - 1][0], q[k - 1][1]);
        else val_l(t, q[k - 1][0]);
        next_part();
        if(fact == k - 1 && have) { if(!va_fact(a, q[k - 1][0], nm[k - 1], T, q, two)) return false; fact = -1; }
        if(!have && fact == k - 1) {                /* +c, and v (or s) at a time: c */
            if(!a[11][0]) return fail("Missing Value", k == 2 ? "Start v: to find c first" : "Start s: to find c first", si);
            head("c, from the value given");
            bool k1 = true;
            cx tv = parse(a[11], 11, &k1), vv = parse(a[10], 10, &k1);
            if(!k1) return false;
            cx I0 = simp_sub(cas_subst(q[k - 1][0], S_C, c_int(0)), T, tv), C1 = cas_simplify(c_sub(vv, I0));
            if(cas_error) return fail("Math ERROR", NULL, 10);
            q[k - 1][0] = simp_sub(q[k - 1][0], S_C, C1);
            cas_work_text("", "\x06" "0 + c = \x06" "1 when t = \x06" "2: c = \x06" "3", (cx[]){ I0, vv, tv, C1 }, 4);
            cas_work_text("", k == 2 ? "v = \x06" "0" : "s = \x06" "0", (cx[]){ q[k - 1][0] }, 1);
            take();
            val_p(t, q[k - 1][0]);
            next_part();
            fact = -1;
            continue;
        }
        if(!have) break;                            /* (no start s either: s needs v's c) */
    }
    cx Tc = 0;
    if(comp >= 0) {
        cx vv = parse_num(a[10], 10, &ok), z[6], sc = q[0][comp];
        if(!ok) return false;
        if(!sc || !c_free_of(sc, S_C)) return fail("Missing Value", "Start s: to find c first", 6);
        head(comp ? "When the j part is that" : "When the i part is that");
        cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ sc, vv }, 2);
        take();
        int n = va_zeros(c_sub(sc, vv), T, z, 6);
        for(int i = n - 1; i >= 0; i--) if(cas_eval(z[i], NULL) > 0 || !Tc) Tc = z[i];
        if(!Tc) return fail("No Solution", "It is never that value", 10);
        cas_work_text("", "t = \x06" "0", (cx[]){ Tc }, 1);
        take();
        val_p("t=", Tc);
        next_part();
    }
    if(a[8][0] || Tc) {
        cx T1 = a[8][0] ? parse_num(a[8], 8, &ok) : Tc;
        if(!ok) return false;
        double tv = cas_eval(T1, NULL);
        head("At the time given");
        static char const *const un[3] = { "m", "m/s", "m/s" SQ };
        for(int k = 0; k < 3; k++) {
            if(!q[k][0] || !c_free_of(q[k][0], S_C) || (two && (!q[k][1] || !c_free_of(q[k][1], S_C)))) continue;
            double vi = ev_at(q[k][0], T, tv, -1, 0), vj = two ? ev_at(q[k][1], T, tv, -1, 0) : 0;
            if(!isfinite(vi) || !isfinite(vj)) continue;
            char n1[40], n2[40], ts[32];
            nb(tv, 10, ts);
            if(two) {
                char ij[80];
                ij_txt(vi, vj, true, ij, sizeof ij);
                sa("%s=%s %s", nm[k], ij, un[k]);
                if(k) {
                    sq_txt(vi, n1, sizeof n1); sq_txt(vj, n2, sizeof n2);
                    sy("|%s|=" ROOT "(%s+%s)", nm[k], n1, n2);
                    snprintf(t, sizeof t, "%s=", k == 1 ? "Speed" : "|a|");
                    acc_line(t, hypot(vi, vj), un[k]);
                    ans_num(t, hypot(vi, vj), un[k]);
                }
            }
            else {
                snprintf(t, sizeof t, "%s=", nm[k]);
                acc_line(t, vi, un[k]);
                ans_num(t, vi, un[k]);
            }
        }
        if(np_used) next_part();
    }
    if(fact >= 0) return fail("Missing Value", "Start v, Start s: to find c first", 4);
    if(!two && q[1][0] && c_free_of(q[1][0], S_C) && !cas_has_letter(cas_subst(q[1][0], T, c_rat(97, 89)))) {
        double t1 = NAN;
        if(a[8][0]) t1 = cas_eval(parse(a[8], 8, &ok), NULL);
        cx sv = q[0][0];
        if(!sv && a[8][0]) { sv = cas_integrate(q[1][0], T); cas_work_reset(); if(cas_error) { cas_error = 0; sv = 0; } }
        va_motion(sv, q[1][0], q[2][0], T, cas_eval(T0, NULL), t1);
        cas_error = 0;
    }
    return true;
}

//--- V110MATHS1: AQA 7357/1 Jun18 (the pure paper) ----------------------------------------

/* one row: a label, then v as shown (rising powers for an expansion); head_row: in the headline, else the Working */
void tree_row(char const *l, cx v, bool asc, bool head_row)
{
    expr_t *e = text_row(l);
    if(!e) return;
    cursor_t c = { e, e->n };
    expr_t *m = m2_new(NULL, 0, false);
    if(m) {
        bool low = cas_show_lower, up = cas_show_ascending;
        cas_show_lower = true;
        cas_show_ascending = asc;
        cas_show(v, m);
        cas_show_lower = low;
        cas_show_ascending = up;
        m2_insert_expr(&c, m);
        m2_free(m);
    }
    if(head_row) S->shown(NULL, e);
    else xsi_row(e, false);
}
/* a point typed (x,y) (or x,y): its two parts */
static bool pt_of(char const *s, cx *o, int f)
{
    char t[200];
    int n = (int)strlen(s), d = 0;
    if(n >= (int)sizeof t) return fail("Syntax ERROR", "Type the point as (x,y)", f);
    if(f >= 0 && f < 32) xs_read |= 1u << f;
    strcpy(t, s);
    char *p = t;
    if(t[0] == '(' && t[n - 1] == ')') { t[n - 1] = 0; p++; }
    for(char *q = p; *q; q++) {
        d += (*q == '(') - (*q == ')');
        if(*q != ',' || d) continue;
        *q = 0;
        o[0] = cas_parse(p);
        o[1] = cas_parse(q + 1);
        if(!o[0] || !o[1] || cas_error || !isfinite(cas_eval(o[0], NULL)) || !isfinite(cas_eval(o[1], NULL))) break;
        return true;
    }
    cas_error = 0;
    return fail("Syntax ERROR", "Type the point as (x,y)", f);
}

/* Circle: from its equation, its centre and radius, three points on it or the ends of a diameter; then a point:
   inside, on (the tangent there) or outside (AQA 7357/1 Jun18 Q7b: "Determine whether the point D (-8, -2) lies
   inside the circle, on the circle or outside the circle") */
void x_to_X(char *s);                                       /* x_eqx.c */
static bool circle_line(char const *s, cx const *C, cx r2, int fld);        /* x_paper2.h */
static cx dist2(cx const *p, cx const *q) { return cas_simplify(c_add(c_powi(c_sub(p[0], q[0]), 2), c_powi(c_sub(p[1], q[1]), 2))); }
static cx root_of(cx a) { return cas_simplify(c_sqrt(a)); }
static bool t_circle(A, uint8_t const *ch)
{
    cx X = c_sym(S_X), Y = c_sym(24), C[2], P[3][2], r2 = 0;
    bool g[3];
    int np = 0;
    if(a[0][0]) {
        char c[260];
        snprintf(c, sizeof c, "circle(%s)", a[0]);
        x_to_X(c + 7);
        if(!cmd(c, 0)) return false;
        if(!cas_last || c_type(cas_last) != C_LIST || c_n(cas_last) != 2) return fail("Math ERROR", "Not a circle's equation", 0);
        head("Centre and radius from the equation");
        put_rows(0, cmd_n);
        cx ce = c_arg(cas_last, 0), r = c_arg(cas_last, 1);
        C[0] = c_arg(ce, 0); C[1] = c_arg(ce, 1);
        if(cas_has_letter(cas_last)) {          /* EDXALG: x\xe5\xc2+y\xe5\xc2+6kx-2ky+7=0 (9MA0/01 Jun23 Q10a): the centre and radius in k, no more */
            bool par = cas_show_paren;
            cas_show_paren = true;
            val_l("Centre= ", ce);
            S->value("Radius= ", r);
            cas_show_paren = par;
            cmd_free();
            return true;
        }
        r2 = cas_simplify(c_mul(r, r));
        X = c_sym(S_X); Y = c_sym(24);          /* V110MATHS3: (circle( emptied the CAS: the ones above were other trees, "(x^2-6)^2") */
    }
    else {
        for(int i = 0; i < 3; i++) { g[i] = a[3 + i][0] != 0; if(g[i] && !pt_of(a[3 + i], P[np++], 3 + i)) return false; }
        if(a[1][0]) {
            if(!pt_of(a[1], C, 1)) return false;
            if(a[2][0]) {
                bool ok = true;
                cx r = parse(a[2], 2, &ok);
                if(!ok) return false;
                if(!(cas_eval(r, NULL) > 0)) return fail("Range ERROR", "Radius: above 0", 2);
                r2 = cas_simplify(c_mul(r, r));
                head("The equation: (x-a)" SQ "+(y-b)" SQ "=r" SQ);
            }
            else if(np) {
                r2 = dist2(P[0], C);
                head("Radius: the centre to a point on it");
                cas_work_text("", "r = \x05(\x06" "0 - \x06" "1)\x04" "2\x03 + (\x06" "2 - \x06" "3)\x04" "2\x03\x03 = \x06" "4",
                              (cx[]){ P[0][0], C[0], P[0][1], C[1], root_of(r2) }, 5);
            }
            else return fail("Missing Value", "Fill in the radius or a point on it", 2);
        }
        else if(np == 2) {
            head("Centre: the middle of the diameter");
            for(int i = 0; i < 2; i++) C[i] = cas_simplify(c_div(c_add(P[0][i], P[1][i]), c_int(2)));
            cas_work_text("", "(\x01\x06" "0 + \x06" "1\x02" "2\x03, \x01\x06" "2 + \x06" "3\x02" "2\x03) = (\x06" "4, \x06" "5)",
                          (cx[]){ P[0][0], P[1][0], P[0][1], P[1][1], C[0], C[1] }, 6);
            r2 = dist2(P[0], C);
            cas_work_text("", "Diameter = \x05(\x06" "0 - \x06" "1)\x04" "2\x03 + (\x06" "2 - \x06" "3)\x04" "2\x03\x03 = \x06" "4",
                          (cx[]){ P[1][0], P[0][0], P[1][1], P[0][1], cas_simplify(c_mul(c_int(2), c_sqrt(r2))) }, 5);
            cas_work_text("", "Radius = \x06" "0", (cx[]){ root_of(r2) }, 1);
        }
        else if(np == 3) {
            /* a right angle: the side facing it is a diameter; else through the three points (circle3's lines) */
            cx s[3];                                    /* the squared side facing each point */
            for(int i = 0; i < 3; i++) {
                cx const *u = P[(i + 1) % 3], *w = P[(i + 2) % 3];
                s[i] = dist2(w, u);
            }
            int right = -1;
            for(int i = 0; i < 3; i++) if(c_is(cas_simplify(c_sub(s[i], c_add(s[(i + 1) % 3], s[(i + 2) % 3]))), 0)) right = i;
            if(right >= 0) {
                static char const *const side[3] = { "BC", "AC", "AB" };
                char t[80];
                int i = right, u = i == 0 ? 1 : 0, w = i == 2 ? 1 : 2;
                snprintf(t, sizeof t, "%s is a diameter", side[i]);
                head(t);
                snprintf(t, sizeof t, "%s" SQ "+%s" SQ " = \x06" "0 + \x06" "1 = \x06" "2 = %s" SQ, side[w], side[u], side[i]);
                cas_work_text("", t, (cx[]){ s[w], s[u], s[i] }, 3);
                snprintf(t, sizeof t, "So angle %s = 90" DEG ", and the angle in a", i == 0 ? "BAC" : i == 1 ? "ABC" : "ACB");
                cas_work(t, 0);
                snprintf(t, sizeof t, "semicircle is 90" DEG ": %s is a diameter", side[i]);
                cas_work(t, 0);
                for(int k = 0; k < 2; k++) C[k] = cas_simplify(c_div(c_add(P[u][k], P[w][k]), c_int(2)));
                cas_work_text("Centre:", "(\x01\x06" "0 + \x06" "1\x02" "2\x03, \x01\x06" "2 + \x06" "3\x02" "2\x03) = (\x06" "4, \x06" "5)",
                              (cx[]){ P[u][0], P[w][0], P[u][1], P[w][1], C[0], C[1] }, 6);
                r2 = cas_simplify(c_div(s[i], c_int(4)));
                cas_work_text("Radius:", "\x05\x06" "0\x03 \xb9 2 = \x06" "1", (cx[]){ s[i], root_of(r2) }, 2);
            }
            else {
                head("The circle through A, B and C");
                cx e = cas_circle3(c_list(P[0], 2), c_list(P[1], 2), c_list(P[2], 2));
                if(!e || cas_error) return fail("Math ERROR", "The points are on a line: no circle", 3);
                int nw = cas_work_n();
                cx q = cas_circle(e);
                cas_work_trim(nw);
                if(!q || cas_error) return fail("Math ERROR", NULL, 3);
                cx ce = c_arg(q, 0), r = c_arg(q, 1);
                C[0] = c_arg(ce, 0); C[1] = c_arg(ce, 1);
                r2 = cas_simplify(c_mul(r, r));
            }
        }
        else return fail("Missing Value", "Fill in the equation, or the centre and radius, or points on it", 0);
    }
    if(cas_error || !(cas_eval(r2, NULL) > 0)) return fail("Math ERROR", "Not a circle", -1);
    cx r = root_of(r2), eq = c_rel(R_EQ, c_add(c_powi(c_sub(X, C[0]), 2), c_powi(c_sub(Y, C[1]), 2)), r2);
    if(!a[0][0]) cas_work("Equation:", eq);
    take();
    val_l("Centre ", c_list(C, 2));
    S->value("Radius=", r);
    if(!a[0][0]) S->value("", eq);
    for(int i = 3; i < 6; i++) {                    /* a point typed that is not on it: said */
        if(!a[i][0]) continue;
        cx q[2];
        if(!pt_of(a[i], q, i)) return false;
        cx d2 = dist2(q, C);
        double dv = cas_eval(d2, NULL), rv = cas_eval(r2, NULL);
        if(cas_error || !(fabs(dv - rv) > 1e-9 * rv)) { cas_error = 0; continue; }
        char w[60];
        snprintf(w, sizeof w, "%c is off the circle:", 'A' + i - 3);
        cas_work_text(w, "distance\xe5\xc2 to the centre = \x06" "0, r\xe5\xc2 = \x06" "1", (cx[]){ d2, r2 }, 2);
        take();
        w[strlen(w) - 1] = 0;
        answer_text(w);
    }
    if(ch[7]) {
        /* V110MATHS1: "C cuts the x-axis at A and B: the length of the chord AB, the angle at the centre, the area of the
           segment" (AQA practice set 2 Paper 1 Q11b) */
        int o = ch[7] == 1 ? 1 : 0;             /* the coordinate that is 0 */
        next_part();
        cx k2 = cas_simplify(c_powi(C[o], 2)), h2 = cas_simplify(c_sub(r2, k2));
        head(o ? "Where it cuts the x-axis: y=0" : "Where it cuts the y-axis: x=0");
        if(cas_error || !(cas_eval(h2, NULL) > 0)) return fail("No Solution", o ? "It does not cut the x-axis" : "It does not cut the y-axis", 7);
        cx hc = root_of(h2), W = o ? X : Y, lo = cas_simplify(c_sub(C[1 - o], hc)), hi = cas_simplify(c_add(C[1 - o], hc)), len = cas_simplify(c_mul(c_int(2), hc));
        cas_work_text("", "(\x06" "0)\x04" "2\x03 + \x06" "1 = \x06" "2", (cx[]){ c_sub(W, C[1 - o]), k2, r2 }, 3);
        cas_work_text("", "(\x06" "0)\x04" "2\x03 = \x06" "1", (cx[]){ c_sub(W, C[1 - o]), h2 }, 2);
        cas_work_text("", o ? "x = \x06" "0 or x = \x06" "1" : "y = \x06" "0 or y = \x06" "1", (cx[]){ lo, hi }, 2);
        cas_work_text("", "Chord = \x06" "0", &len, 1);
        take();
        val_l(o ? "x=" : "y=", c_list((cx[]){ lo, hi }, 2));
        S->value("Chord=", len);
        next_part();
        double rv = cas_eval(r, NULL), hv = cas_eval(hc, NULL), th = 2 * asin(hv / rv);
        char tt[100], n0[32], n1[32], n2[32];
        head("Angle at the centre (radians)");
        cas_work_text("", "sin \x01" THETA "\x02" "2\x03 = \x01" "half~the~chord\x02" "radius\x03 = \x01\x06" "0\x02\x06" "1\x03", (cx[]){ hc, r }, 2);
        nb(th, 6, n0);
        snprintf(tt, sizeof tt, THETA "=2sin\xe5\xca(%.6g)=%s", hv / rv * HALF_UP, n0); cas_work(tt, 0);
        take();
        snprintf(tt, sizeof tt, "Angle=%s", n0); answer_p(tt);
        part_head("Segment = sector - triangle");
        double sec = rv * rv * th / 2, tri = rv * rv * sin(th) / 2;
        nb(sec, 6, n1); nb(tri, 6, n2);
        cas_work_text("", "Sector = \x01" "1\x02" "2\x03r" SQ THETA, NULL, 0);
        snprintf(tt, sizeof tt, "= %s", n1); cas_work(tt, 0);
        cas_work_text("", "Triangle = \x01" "1\x02" "2\x03r" SQ "sin " THETA, NULL, 0);
        snprintf(tt, sizeof tt, "= %s", n2); cas_work(tt, 0);
        take();
        snprintf(tt, sizeof tt, "Segment=%s", gn(sec - tri, 6)); answer_p(tt);
    }
    if(a[8][0] && !circle_line(a[8], C, r2, 8)) return false;
    if(!a[6][0]) return true;
    next_part();
    cx Q[2];
    if(!pt_of(a[6], Q, 6)) return false;
    cx d2 = dist2(Q, C);
    double dv = cas_eval(d2, NULL), rv = cas_eval(r2, NULL);
    if(cas_error || !isfinite(dv)) return fail("Math ERROR", NULL, 6);
    int side = c_is(cas_simplify(c_sub(d2, r2)), 0) ? 0 : dv < rv ? -1 : 1;
    head("The point: its distance from the centre");
    cas_work_text("", "d = \x05(\x06" "0 - \x06" "1)\x04" "2\x03 + (\x06" "2 - \x06" "3)\x04" "2\x03\x03 = \x06" "4",
                  (cx[]){ Q[0], C[0], Q[1], C[1], root_of(d2) }, 5);
    char t[80];
    snprintf(t, sizeof t, "d" SQ " = \x06" "0 %s r" SQ " = \x06" "1", side < 0 ? "<" : side ? ">" : "=");
    cas_work_text("", t, (cx[]){ d2, r2 }, 2);
    char const *says = side < 0 ? "The point is inside the circle" : side ? "The point is outside the circle" : "The point is on the circle";
    snprintf(t, sizeof t, "So %c%s", 't', says + 1);
    cas_work(t, 0);
    take();
    answer_p(side < 0 ? "Inside circle" : side ? "Outside circle" : "On the circle");
    if(side > 0) {
        /* V110MATHS3: "The lines PQ and PR are tangents to the circle: find angle QPR" (AQA 7357/3 Jun24 Q9d) */
        part_head("Tangents from the point touch at 90" DEG " to the radius");
        cx tl2 = cas_simplify(c_sub(d2, r2)), tl = root_of(tl2), sn = cas_simplify(c_div(root_of(r2), root_of(d2)));
        cas_work_text("", "Tangent" SQ " = d" SQ "-r" SQ " = \x06" "0-\x06" "1 = \x06" "2", (cx[]){ d2, r2, tl2 }, 3);
        cas_work_text("", "Length of each tangent = \x06" "0", (cx[]){ tl }, 1);
        val_p("Tangent=", tl);
        double hf = asin(cas_eval(sn, NULL)), dg = hf * 180 / 3.14159265358979323846;
        char v2[32];
        nb(2 * dg, 6, v2);
        snprintf(t, sizeof t, "sin(half the angle) = \x01r\x02" "d\x03 = \x06" "0, half = %s" DEG, gn(dg, 6));
        cas_work_text("", t, (cx[]){ sn }, 1);
        snprintf(t, sizeof t, "Angle between the tangents = %s" DEG, v2);
        cas_work(t, 0);
        snprintf(t, sizeof t, "(%s radians)", gn(2 * hf, 6));
        cas_work(t, 0);
        take();
        an("Angle=%s" DEG, v2);
        return true;
    }
    if(side) return true;
    part_head("Tangent there: at 90" DEG " to the radius");
    cx dx = cas_simplify(c_sub(Q[0], C[0])), dy = cas_simplify(c_sub(Q[1], C[1])), ln;
    if(c_is(dy, 0)) { cas_work("The radius is flat: the tangent is upright", 0); ln = c_rel(R_EQ, X, Q[0]); }
    else {
        cx m = cas_simplify(c_neg(c_div(dx, dy)));
        if(c_is(dx, 0)) cas_work("The radius is upright: the tangent is flat", 0);
        else {
            cas_work_text("Radius:", "gradient = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", (cx[]){ dy, dx, cas_simplify(c_div(dy, dx)) }, 3);
            cas_work_text("Tangent:", "gradient = \x06" "0", (cx[]){ m }, 1);
        }
        cx l4[4];
        int n = cas_tangent_lines(m, Q[0], Q[1], l4);
        if(n < 1 || cas_error) return fail("Math ERROR", NULL, -1);
        if(!c_is(m, 0)) cas_work("", l4[0]);
        ln = c_is(m, 0) ? l4[0] : l4[1];
    }
    cas_work("", ln);
    cx w = whole_form(ln);
    if(w) cas_work("", w);
    take();
    value0(lab("Tangent: "), ln);
    return true;
}

/* First principles (AQA 7357/1 Jun18 Q15: A has x coordinate -4, B -4+h: "Show that the gradient of the line AB is
   h^2-12h", then why A is a stationary point): the chord AB's gradient, then h to 0. At x empty: at any x, dy/dx */
static bool chord_trig(cx f, cx x0, bool at);          /* x_paper2.h */
static bool t_chord(A)
{
    enum { H = 7 };
    bool ok = true;
    cx f = parse(a[0], 0, &ok), x0 = a[1][0] ? parse(a[1], 1, &ok) : c_sym(S_X), h = c_sym(H);
    if(!ok) return false;
    if(c_type(f) == C_REL) return fail("Syntax ERROR", "Type the curve without y=", 0);
    if(!c_free_of(f, H)) return fail("Math ERROR", "h is the small step here: no h in the curve", 0);
    if(c_type(f) == C_FN && (c_kind(f) == F_SIN || c_kind(f) == F_COS)) return chord_trig(f, x0, a[1][0]);
    if(cas_has_trig(f, S_X)) {                      /* EDXCALC: sin x, cos x: the compound angle formula, then the two limits */
        cx r = cas_firstp(f, S_X);
        if(!r || cas_error) return fail("Math ERROR", "Here: powers of x, or one sin or cos", 0);
        head("From first principles");
        take();
        val_l("dy/dx=", r);
        if(a[1][0]) { next_part(); val_l("Gradient of curve at A=", simp_sub(r, S_X, x0)); }
        return true;
    }
    cx xb = c_add(x0, h), y0 = simp_sub(f, S_X, x0), yb = cas_expand(cas_subst(f, S_X, xb));
    cx d = cas_expand(c_sub(yb, y0)), q = cas_expand(cas_together(c_div(d, h)));
    cx m = simp_sub(q, H, c_int(0));
    if(cas_error || !isfinite(cas_eval(a[1][0] ? m : cas_subst(m, S_X, c_flt(0.7312)), NULL))) {
        cas_error = 0;
        return fail("Math ERROR", "Here: powers of x with number coefficients", 0);
    }
    head("Gradient of the line AB");
    cas_work_text("A:", "x = \x06" "0, y = \x06" "1", (cx[]){ x0, y0 }, 2);
    cas_work_text("B:", "x = \x06" "0, y = \x06" "1", (cx[]){ xb, cas_subst_raw(f, S_X, xb) }, 2);
    for(int k = 2; k <= 6; k++) {                   /* (h-4)\xe5\xc3 multiplied out, a mark of its own */
        cx z = cas_simplify(cas_diff(f, S_X));
        for(int j = 1; j < k; j++) z = cas_simplify(cas_diff(z, S_X));
        if(!cas_error && !c_is(simp_sub(z, S_X, c_int(0)), 0))
            cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ c_powi(xb, k), cas_expand(c_powi(xb, k)) }, 2);
        cas_error = 0;
    }
    cas_work_text("", "So y = \x06" "0", (cx[]){ yb }, 1);
    cas_work_text("", "Gradient = \x01\x06" "0 - (\x06" "1)\x02h\x03", (cx[]){ yb, y0 }, 2);
    cas_work_text("", "= \x01\x06" "0\x02h\x03 = \x06" "1", (cx[]){ d, q }, 2);
    take();
    val_l("Gradient of AB=", q);
    part_head("As h" "\xe6\x91" "0");
    line("B moves to A, and the line AB becomes the tangent at A", false);
    cas_work_text("", "\x06" "0 " "\xe6\x91" " \x06" "1", (cx[]){ q, m }, 2);
    /* V110MATHS3: the limit written as the scheme's last mark has it ("f'(x) = lim as h tends to 0 of ... = ...": 7357/3 Jun24 Q10) */
    cas_work_text("", a[1][0] ? "Gradient = lim (h" "\xe6\x91" "0) (\x06" "0) = \x06" "1" : "f'(x) = lim (h" "\xe6\x91" "0) (\x06" "0) = \x06" "1", (cx[]){ q, m }, 2);
    take();
    if(a[1][0]) {
        val_l("Gradient of curve at A=", m);
        if(c_is(m, 0)) {
            line("The curve's gradient at A is 0, so A is a stationary point", false);
            answer_text("A is stationary");
        }
    }
    else val_l("dy/dx=", m);
    return true;
}

/* Percentage error (AQA 7357/1 Jun18 Q8c; the trapezium rule and iteration questions end with it too) */
static bool t_perr(A)
{
    bool ok = true;
    cx p = parse(a[0], 0, &ok), t = parse(a[1], 1, &ok);
    if(!ok) return false;
    double pv = cas_eval(p, NULL), tv = cas_eval(t, NULL);
    if(!isfinite(pv) || !isfinite(tv)) return fail("Syntax ERROR", "A number", isfinite(pv) ? 1 : 0);
    if(tv == 0) return fail("Math ERROR", "The true value is 0: no percentage error", 1);
    char n[4][32], b[160];
    head("Error" DIV "true value" "\xa9" "100");
    nb(pv, 10, n[0]);
    nb(tv, 10, n[1]);
    nb(pv - tv, 6, n[2]);
    sy("Error=%s-%s%s%s=%s", n[0], tv < 0 ? "(" : "", n[1], tv < 0 ? ")" : "", n[2]);
    double e = fabs((pv - tv) / tv) * 100;
    fmt_acc(e, n[3], sizeof n[3]);
    nb(fabs(pv - tv), 6, n[2]);
    nb(fabs(tv), 10, n[1]);
    sy("%s" DIV "%s" "\xa9" "100=%s%%", n[2], n[1], n[3]);
    line(pv > tv ? "The approximation is too big" : pv < tv ? "The approximation is too small" : "They are the same", false);
    snprintf(b, sizeof b, "%s%%", n[3]);       /* its name is the title: with it, the number ran off the row */
    answer_p(b);
    return true;
}

/* Sequences (AQA practice set 2 Paper 1 Q4: "u(n+1) = p u(n) + q, u1 = 600, u2 = 500, u4 = 356. Find the two possible
   values of u3", then its limit; Q10: "The sum of the first n terms is n^2+2n. Prove that the sequence is arithmetic") */
#define SUBN "\xe5\xde"
static void u_name(char L, int k, char *o, int size) { snprintf(o, size, k == 1 ? "%c" S1 : "%c\xe7%d", L, k); }
/* a value on a text row: 0.8, -9/5 as -1.8, 2/3 as 2/3 */
static void val_txt(cx v, char *o, int size)
{
    int64_t p, q;
    if(c_rational(v, &p, &q) && q > 1) {
        int64_t r = q;
        while(r % 2 == 0) r /= 2;
        while(r % 5 == 0) r /= 5;
        if(r > 1) { snprintf(o, size, "%ld" DIV "%ld", (long)p, (long)q); return; }
    }
    num(cas_eval(v, NULL), 10, o, size);
}
static bool t_seqsum(A)
{
    if(!a[7][0]) return fail("Missing Value", "Fill in S" SUBN "=", 7);
    bool ok = true;
    cx F = parse(a[7], 7, &ok);
    if(!ok) return false;
    int n = !c_free_of(F, 13) ? 13 : !c_free_of(F, S_N) ? S_N : -1;
    if(n < 0) return fail("Syntax ERROR", "S" SUBN ": in terms of n (ALPHA 8)", 7);
    cx N = c_sym(n), one = c_int(1), prev = cas_subst_raw(F, n, c_sub(N, one));
    cx U = cas_simplify(cas_expand(c_sub(F, cas_subst(F, n, c_sub(N, one))))), u1 = cas_simplify(cas_subst(F, n, one));
    if(cas_error || !isfinite(cas_eval(u1, NULL))) return fail("Math ERROR", NULL, 7);
    head("nth term: the sum less the sum before");
    cas_work_text("", "u" SUBN " = S" SUBN " - S\xe5\xde\xe5\xdc" S1 " = \x06" "0 - (\x06" "1)", (cx[]){ F, prev }, 2);
    cas_work_text("", "u" SUBN " = \x06" "0", &U, 1);
    cas_work_text("", "u" S1 " = S" S1 " = \x06" "0", &u1, 1);
    bool from1 = c_is(cas_simplify(c_sub(cas_subst(U, n, one), u1)), 0);
    if(!from1) cas_work("(the formula is true from n=2)", 0);
    cas_work("A sum less the sum before is one term,", 0);
    cas_work("not the difference between two terms", 0);
    take();
    val_l("u" SUBN "=", U);
    S->value("u" S1 "=", u1);
    next_part();
    cx U1 = cas_subst(U, n, c_add(N, one)), D = cas_simplify(cas_expand(c_sub(U1, U))), R = cas_simplify(c_div(U1, U));
    if(cas_error || !from1) { cas_error = 0; head("Not arithmetic: the 1st term does not fit"); take(); return true; }
    head("Next term less this term");
    cas_work_text("", "\x06" "0 - (\x06" "1) = \x06" "2", (cx[]){ cas_subst_raw(U, n, c_add(N, one)), U, D }, 3);
    if(c_free_of(D, n)) {
        cas_work("The same for every n: arithmetic", 0);
        take();
        answer_p("Arithmetic");
        S->value("d=", D);
        return true;
    }
    cas_work("This changes with n: not arithmetic", 0);
    if(c_free_of(R, n) && !c_is(R, 0)) {
        cas_work_text("", "Next term \xb9 this term = \x06" "0", &R, 1);
        cas_work("The same for every n: geometric", 0);
        take();
        answer_p("Geometric");
        S->value("r=", R);
        return true;
    }
    take();
    answer_p("Not arithmetic");
    return true;
}
static bool t_terms(A, bool geo);          /* x_paper2.h */
static bool t_seq(A, uint8_t const *ch)
{
    if(ch[0] == 1) return t_seqsum(a);
    if(ch[0] >= 2) return t_terms(a, ch[0] == 3);
    enum { PS = 15, QS = 16 };
    bool ok = true;
    if(!cas_ready()) return false;
    cx pg = a[1][0] ? parse_num(a[1], 1, &ok) : 0, qg = a[2][0] ? parse_num(a[2], 2, &ok) : 0, u[5] = { 0 };
    int first = 0, last = 0, nk = 0;
    for(int k = 1; k <= 4; k++) if(a[2 + k][0]) { u[k] = parse_num(a[2 + k], 2 + k, &ok); if(!first) first = k; last = k; nk++; }
    if(!ok) return false;
    int nu = !pg + !qg;
    if(!first) return fail("Missing Value", "Fill in u" S1 "=", 3);
    if(nk <= nu) return fail("Not enough values", nu == 2 ? "Fill in three terms" : "Fill in two terms", first == 1 ? 4 : 3);
    cx P = pg ? pg : c_sym(PS), Q = qg ? qg : c_sym(QS), eq[4];
    char t[120], n0[12], n1[12];
    int ne = 0, adj = -1;
    head(nu ? "Put the terms in u" SUBN "\xe5\xdb" S1 "=pu" SUBN "+q" : "Each term from the one before");
    for(int k = first + 1, pr = first; k <= last; k++) {
        if(!u[k]) continue;
        cx e = u[pr];
        for(int j = pr; j < k; j++) e = c_add(c_mul(P, e), Q);
        if(nu) {
            u_name('u', k, n0, sizeof n0);
            u_name('u', k - 1, n1, sizeof n1);
            snprintf(t, sizeof t, "%s=p%s+q: \x06" "0 = \x06" "1", n0, n1);
            cas_work_text("", t, (cx[]){ e, u[k] }, 2);
        }
        if(k == pr + 1 && adj < 0) adj = ne;
        eq[ne++] = cas_expand(c_sub(e, u[k]));
        pr = k;
    }
    cx sol = 0, qe = 0;
    int s = pg ? QS : PS;
    if(nu == 2) {
        if(adj < 0) return fail("Not enough values", "Two of the terms next to\neach other are needed", 4);
        cx q0 = cas_expand(c_neg(c_sub(eq[adj], Q)));
        qe = q0;
        cas_work_text("", "q = \x06" "0", &qe, 1);
        int o = -1;
        cx Z = 0;
        for(int i = 0; i < ne && o < 0; i++) if(i != adj) { Z = cas_expand(cas_subst(eq[i], QS, qe)); if(!c_free_of(Z, PS)) o = i; }
        if(o < 0) return fail("Not enough values", "The terms give the same equation", -1);
        cx pc[13];
        int dg = cas_poly(Z, PS, pc, 12);
        if(dg > 0 && cas_eval(pc[dg], NULL) < 0) Z = cas_expand(c_neg(Z));
        cas_work_text("Put it in the other:", "\x06" "0 = 0", &Z, 1);
        sol = zeros_of(Z, PS);
    }
    else if(nu == 1) sol = zeros_of(eq[0], s);
    if(nu && (cas_error || !sol)) return fail("Math ERROR", "No p and q fit these terms", -1);
    int ns = nu ? c_type(sol) == C_LIST ? c_n(sol) : 1 : 1, shown = 0;
    cx pv[4], qv[4], uu[4][6];
    int const mid = !u[2] ? 2 : !u[3] ? 3 : last < 4 ? last + 1 : 0;      /* the term asked: the gap, else the next */
    for(int i = 0; i < ns && shown < 4; i++) {
        cx r = nu ? c_type(sol) == C_LIST ? c_arg(sol, i) : sol : 0;
        if(r && c_type(r) == C_REL) r = c_arg(r, 1);
        if(r && !isfinite(cas_eval(r, NULL))) continue;
        cx p1 = pg ? pg : r, q1 = qg ? qg : nu == 2 ? cas_simplify(cas_subst(qe, PS, r)) : r;
        bool fits = true;
        for(int j = 0; j < ne; j++) fits = fits && fabs(cas_eval(cas_subst(cas_subst(eq[j], PS, p1), QS, q1), NULL)) < 1e-6 * (1 + fabs(cas_eval(u[last], NULL)));
        if(cas_error || !fits) { cas_error = 0; continue; }
        pv[shown] = p1; qv[shown] = q1;
        for(int k = 1; k <= 5; k++) uu[shown][k] = 0;
        uu[shown][first] = u[first];
        for(int k = first + 1; k <= 5; k++) uu[shown][k] = cas_simplify(c_add(c_mul(p1, uu[shown][k - 1]), q1));
        shown++;
    }
    if(!shown || cas_error) return fail("No Solution", "No p and q fit these terms", -1);
    for(int i = 0; i < shown; i++) {
        char pt[32], qt[32], ut[32], un[32];
        val_txt(pv[i], pt, sizeof pt); val_txt(qv[i], qt, sizeof qt);
        if(nu) { snprintf(t, sizeof t, "p=%s: q=%s", pt, qt); cas_work(t, 0); }
        int m = mid > first ? mid : last < 5 ? last + 1 : 0;
        if(m) {
            val_txt(uu[i][m], ut, sizeof ut); val_txt(uu[i][m - 1], un, sizeof un);
            u_name('u', m, n0, sizeof n0);
            snprintf(t, sizeof t, "%s=%s" "\xa9" "%s+%s=%s", n0, pt, un, qt, ut); cas_work(t, 0);
        }
    }
    take();
    if(nu && shown > 1 && mid > first) {       /* "the two possible values of u3" first */
        cx v[4];
        for(int i = 0; i < shown; i++) v[i] = uu[i][mid];
        u_name('u', mid, n0, sizeof n0);
        snprintf(t, sizeof t, "%s=", n0);
        val_l(t, c_list(v, shown));
    }
    for(int i = 0; i < shown; i++) {
        char pt[32], qt[32], ut[32];
        val_txt(pv[i], pt, sizeof pt); val_txt(qv[i], qt, sizeof qt);
        int m = mid > first ? mid : last < 5 ? last + 1 : 0, len = 0;
        if(m) { val_txt(uu[i][m], ut, sizeof ut); u_name('u', m, n0, sizeof n0); }
        if(nu) len = snprintf(t, sizeof t, "p=%s, q=%s", pt, qt);
        bool said = nu && shown > 1 && mid > first;
        if(m && !said) snprintf(t + len, sizeof t - len, "%s%s=%s", len ? ", " : "", n0, ut);
        if(!nu && !m) continue;
        answer_text(i || said ? t : plab(t));
    }
    part_head("Limit L: u" SUBN "\xe5\xdb" S1 " and u" SUBN " are both L");
    for(int i = 0; i < shown; i++) {
        double p = cas_eval(pv[i], NULL);
        char pt[32], lt[32];
        val_txt(pv[i], pt, sizeof pt);
        cx o = first < 5 ? uu[i][first] : 0, w = o ? uu[i][first + 1] : 0;
        if(w && !(fabs(p) < 1)) {
            if(near(cas_eval(o, NULL), cas_eval(w, NULL))) {                               /* it starts on its limit: 4, 4, 4 */
                cas_work("Every term is the same:", o);
                take();
                val_l("Limit L=", o);
                continue;
            }
            if(fabs(p + 1) < 1e-12) {               /* 3, 5, 3, 5 */
                cas_work_text("p=-1:", "\x06" "0, \x06" "1, \x06" "0, \x06" "1, ... it repeats every 2 terms, no limit", (cx[]){ o, w }, 2);
                answer_p("Periodic order 2");
                continue;
            }
        }
        if(!(fabs(p) < 1)) { snprintf(t, sizeof t, "p=%s: no limit (not between -1 and 1)", pt); cas_work(t, 0); continue; }
        cx L = cas_simplify(c_div(qv[i], c_sub(c_int(1), pv[i])));
        cas_work_text("", "L = \x06" "0L + \x06" "1", (cx[]){ pv[i], qv[i] }, 2);
        cas_work_text("", "\x06" "0L = \x06" "1", (cx[]){ cas_simplify(c_sub(c_int(1), pv[i])), qv[i] }, 2);
        double lv = cas_eval(L, NULL), u0 = cas_eval(u[first], NULL);
        val_txt(L, lt, sizeof lt);
        snprintf(t, sizeof t, p > 0 && u0 > lv ? "L=%s: the terms decrease to it" : p > 0 && u0 < lv ? "L=%s: the terms increase to it" : "L=%s", lt);
        cas_work(t, 0);
        take();
        val_l("Limit L=", L);
    }
    take();
    return true;
}

/* The largest or smallest area or volume (AQA 7357/1 Jun18 Q13: the largest rectangle in a circle of radius 4,
   10 marks): the shape's two lengths, its quantity and its rule, one length out, the derivative 0, the second
   derivative's sign, the value. Shapes as papers print them, or the question's own two formulas in x and y */
typedef struct { char const *def, *q, *rule; char const *n0, *n1; signed char s0, s1; char const *qname, *unit; } shape_t;
#define SR 17       /* the letters r and h */
#define SH 7
static shape_t const shapes[] = {
    /* q: the quantity; rule: = the value given (K). s0: the letter kept, s1: the one taken out */
    { "Its centre at O: width 2x, height 2y", "4*x*Y", "x^2+Y^2-K^2", "x", "y", S_X, 24, "A", "area" },
    { "Width 2x, height y (its top corners on the arc)", "2*x*Y", "x^2+Y^2-K^2", "x", "y", S_X, 24, "A", "area" },
    { "Width x, height y", "x*Y", "2*x+2*Y-K", "x", "y", S_X, 24, "A", "area" },
    { "Radius r, height h", "pi*R^2*H", "2*pi*R^2+2*pi*R*H-K", "r", "h", SR, SH, "V", "volume" },
    { "Radius r, height h", "2*pi*R^2+2*pi*R*H", "pi*R^2*H-K", "r", "h", SR, SH, "S", "area" },
    { "Radius r, height h, no lid", "pi*R^2*H", "pi*R^2+2*pi*R*H-K", "r", "h", SR, SH, "V", "volume" },
    { "Radius r, height h, no lid", "pi*R^2+2*pi*R*H", "pi*R^2*H-K", "r", "h", SR, SH, "S", "area" },
    { "Base x by x, height h", "x^2*H", "2*x^2+4*x*H-K", "x", "h", S_X, SH, "V", "volume" },
    { "Base x by x, height h", "2*x^2+4*x*H", "x^2*H-K", "x", "h", S_X, SH, "S", "area" },
    { "Base x by x, height h, no lid", "x^2*H", "x^2+4*x*H-K", "x", "h", S_X, SH, "V", "volume" },
    { "Base x by x, height h, no lid", "x^2+4*x*H", "x^2*H-K", "x", "h", S_X, SH, "S", "area" },
    /* V110MATHS2: 7357/2 Nov20 Q9: "the maximum volume of the cylinder in terms of R" (h kept, r out: no root in V) */
    { "Cylinder: radius r, height h; hemisphere: radius R", "pi*R^2*H", "R^2+H^2-K^2", "h", "r", SH, SR, "V", "volume" },
    { "Cylinder: radius r, height h; sphere: radius R", "pi*R^2*H", "R^2+H^2/4-K^2", "h", "r", SH, SR, "V", "volume" },
};
#define SQUARED(k) ((k) < 2 || (k) >= NSHAPE - 2)       /* Pythagoras: the rule has the given length squared */
#define NSHAPE ((int)(sizeof shapes / sizeof *shapes))
/* a shape's formula as written on paper: 2*pi*R^2+2*pi*R*H-K as 2\xe6\x4fr\xe5\xc2+2\xe6\x4frh (the value given left out) */
static void shape_txt(char const *s, char *o, int size)
{
    int n = 0;
    for(; *s && n + 3 < size; s++) {
        if(*s == '-' && s[1] == 'K') break;
        if(*s == '*') continue;
        if(*s == 'p' && s[1] == 'i') { o[n++] = '\xe6'; o[n++] = '\x4f'; s++; continue; }
        if(*s == '^' && s[1] == '2') { o[n++] = SQ[0]; o[n++] = SQ[1]; s++; continue; }
        o[n++] = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
    }
    o[n] = 0;
}
/* the positive root of a*v^n+b over a power of v (4 pi r-240/r^2: the cube root of 60/pi), when solve gives a decimal
   only, and its power (*pw = v^*deg); 0 when f is not of that form */
static cx power_root(cx f, int v, cx *pw, int *deg)
{
    cx r = 0;
    for(int m = 0; m <= 3 && !r; m++) {
        cx p = cas_simplify(cas_expand(m ? c_mul(f, c_powi(c_sym(v), m)) : f)), b = cas_subst(p, v, c_int(0));
        double bv = cas_error ? NAN : cas_eval(b, NULL);
        cas_error = 0;
        if(!isfinite(bv) || fabs(bv) < 1e-12) continue;
        for(int n = 1; n <= 4 && !r; n++) {
            cx a = cas_simplify(cas_expand(c_mul(c_sub(p, b), c_powi(c_sym(v), -n))));
            if(cas_error) { cas_error = 0; continue; }
            if(!c_free_of(a, v)) continue;
            *pw = cas_simplify(c_neg(c_div(b, a)));
            *deg = n;
            r = c_pow(*pw, c_rat(1, n));
            if(cas_error || !(cas_eval(r, NULL) > 0)) { cas_error = 0; r = 0; }
        }
    }
    return r;
}
#define S_OPT (S_F0 + 8)        /* ... and that letter's own symbol: r and h are the shape's */
static double opt_letter;       /* V110MATHS2: the sample size a letter has where only a sign is asked */
static double opt_ev(cx f, int s, double v)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = i < 26 || i == S_OPT ? opt_letter : NAN;
    if(s >= 0) sv[s] = v;
    return cas_eval(f, sv);
}
static double opt_val(cx f) { return opt_ev(f, -1, 0); }
/* With a letter R given, every answer is a number times a power of R (R > 0, which the CAS can't be told): f at R=1,
   times R^(p/q). Without one (sym < 0) f itself */
static cx opt_size(cx f, int sym, int p, int q)
{
    if(sym < 0 || !f) return f;
    cx f1 = simp_sub(f, sym, c_int(1));
    return p ? cas_simplify(c_mul(f1, q == 1 ? c_powi(c_sym(sym), p) : c_pow(c_sym(sym), c_rat(p, q)))) : f1;
}
static bool t_opt(A, uint8_t const *ch)
{
    int k = ch[0];
    bool own = k >= NSHAPE, ok = true;
    shape_t own_s = { NULL, a[2], a[3], "x", "y", S_X, 24, "Q", "" };
    shape_t const *s = own ? &own_s : &shapes[k];
    enum { K = 10 };
    if(own && !a[2][0]) return fail("Missing Value", "Fill in Quantity= (in x and y)", 2);
    if(own && !a[3][0]) return fail("Missing Value", "Fill in Rule: what joins x and y", 3);
    if(!own && !a[1][0]) return fail("Missing Value", "Fill in what the question gives", 1);
    cx kv = own ? c_int(0) : parse(a[1], 1, &ok);
    cx Q = parse(s->q, 2, &ok), G = parse(s->rule, 3, &ok);
    if(!ok) return false;
    /* V110MATHS2: the size given as a letter (R, a): r and h are the shape's own, so that letter goes by another symbol */
    int kl = -1;
    if(!own) for(int i = 0; i < 26 && kl < 0; i++) if(!c_free_of(kv, i)) kl = i;
    int ks = -1, lp = 1, lq = 1, dim = !strcmp(s->unit, "volume") ? 3 : 2;
    opt_letter = 1;
    if(kl >= 0) {
        static char ln[2];
        ln[0] = 'A' + kl;
        cas_slot_name[S_OPT - S_F0] = ln;
        kv = cas_subst(kv, kl, c_sym(ks = S_OPT));
        double p = log2(opt_ev(kv, ks, 2) / opt_ev(kv, ks, 1));
        for(int i = 0; i < 26; i++) if(!c_free_of(kv, i)) p = NAN;
        if(!isfinite(p) || fabs(p - round(p)) > 1e-9 || p < 0.5 || fabs(opt_ev(kv, ks, 3) / opt_ev(kv, ks, 1) - pow(3, p)) > 1e-6)
            return fail("Math ERROR", "One letter only, such as R or 2a", 1);
        lp = (int)round(p);
        lq = SQUARED(k) || k == 2 ? 1 : s->qname[0] == 'V' ? 2 : 3;      /* a length, an area, a volume given */
    }
    if(!own && isfinite(cas_eval(kv, NULL)) && !(cas_eval(kv, NULL) > 0)) return fail("Range ERROR", "A length, area or volume: above 0", 1);
    cx rl, rr;
    if(own) {
        if(c_type(G) != C_REL || c_kind(G) != R_EQ) return fail("Syntax ERROR", "Rule: an equation in x and y", 3);
        rl = c_arg(G, 0); rr = c_arg(G, 1);
        if(c_free_of(G, 24) || c_free_of(G, S_X)) return fail("Math ERROR", "Rule: an equation in x and y", 3);
    }
    else {
        cx kk = SQUARED(k) ? c_mul(kv, kv) : kv;
        rl = cas_subst(c_add(G, SQUARED(k) ? c_powi(c_sym(K), 2) : c_sym(K)), K, c_int(0));
        rr = kk;
        rl = cas_simplify(rl);
    }
    int v = s->s0, w = s->s1;
    cx w2 = k < 2 || !SQUARED(k) || own ? 0 : cas_simplify(c_sub(rr, c_div(c_powi(c_sym(v), 2), c_int(k == NSHAPE - 1 ? 4 : 1))));
    cx sol = k < 2 ? c_sqrt(c_sub(rr, c_powi(c_sym(v), 2))) : w2 ? c_sqrt(w2) : cas_solve(c_rel(R_EQ, rl, rr), w);
    bool up = cas_show_ascending;
    if(!sol || cas_error) { cas_error = 0; return fail("Math ERROR", "Can't make y the subject of the rule", 3); }
    cas_work_reset();
    /* the length taken out, positive (of the +- roots) */
    cx wv = 0;
    int ns = c_type(sol) == C_LIST ? c_n(sol) : 1;
    for(int i = 0; i < ns && !wv; i++) {
        cx e = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
        if(c_type(e) == C_REL) e = c_arg(e, 1);
        for(double x = 1.0 / 1024; x < 5000; x *= 2) if(opt_ev(e, v, x) > 0) { wv = e; break; }
    }
    if(!wv) return fail("Math ERROR", "No positive lengths fit the rule", own ? 3 : 1);
    char t[120];
    head(own ? "One letter out" : !strcmp(s->unit, "area") && k < 3 ? "The model: area in one letter" : !strcmp(s->unit, "volume") ? "The model: volume in one letter" : "The model: surface area in one letter");
    if(s->def) cas_work(s->def, 0);
    char const *rn = own ? "The rule:" : SQUARED(k) ? "Pythagoras:" : k == 2 ? "Perimeter:" : s->qname[0] == 'V' ? "Surface area:" : "Volume:";
    if(own) {
        cas_work_text("", "Q = \x06" "0", &Q, 1);
        cas_work_text(rn, "\x06" "0 = \x06" "1", (cx[]){ rl, rr }, 2);
    }
    else {
        char f[60];
        shape_txt(s->q, f, sizeof f);
        snprintf(t, sizeof t, "%s = %s", s->qname, f);
        cas_work(t, 0);
        shape_txt(s->rule, f, sizeof f);
        snprintf(t, sizeof t, "%s = \x06" "0", f);
        cas_work_text(rn, t, &rr, 1);
    }
    cas_show_ascending = k < 2 || w2;               /* \x86(16-x\xe5\xc2), not \x86(-x\xe5\xc2+16) */
    snprintf(t, sizeof t, w2 ? "%s" SQ " = \x06" "0" : "%s = \x06" "0", s->n1);
    cas_work_text("So", t, w2 ? &w2 : &wv, 1);
    cx F = simp_sub(Q, w, wv);
    snprintf(t, sizeof t, "%s = \x06" "0", s->qname);
    cas_work_text("", t, &F, 1);
    take();
    cas_show_ascending = up;
    snprintf(t, sizeof t, "%s=", s->qname);
    tree_row(lab(t), F, k < 2, true);
    next_part();
    cx d1 = cas_simplify(cas_diff(F, v));
    if(cas_error || c_free_of(d1, v)) return fail("Math ERROR", "It has no largest or smallest value", own ? 2 : 1);
    cx d0 = opt_size(d1, ks, 0, 1), dp = cas_simplify(cas_expand(c_div(d0, c_sym(S_PI))));
    if(c_free_of(dp, S_PI)) d0 = dp;                /* 36pi-3pi h\xe5\xc2=0: over pi first, so no root has pi in it */
    cx z = zeros_of(d0, v);
    cas_work_reset();
    cx best = 0;
    double bv = 0;
    cx pw = 0;
    int deg = 0;
    bool root = false;                              /* a root with pi in it: the Working has it, the answers are decimals */
    for(int i = 0; z && !cas_error && i < (c_type(z) == C_LIST ? c_n(z) : 1); i++) {
        cx e = c_type(z) == C_LIST ? c_arg(z, i) : z;
        if(c_type(e) == C_REL) e = c_arg(e, 1);
        double x = opt_val(e);
        if(!isfinite(x) || !(x > 0) || !(opt_ev(wv, v, x) > 0)) continue;
        if(best && fabs(x - bv) > 1e-9) return fail("Math ERROR", "More than one turning point: use Stationary Points", 2);
        best = e; bv = x;
    }
    if(!best) { cas_error = 0; best = power_root(d0, v, &pw, &deg); bv = best ? opt_val(best) : 0; root = best != 0; }     /* 4pi r-240/r^2: the cube root of 60/pi  */
    if(!best) { cas_error = 0; return fail("Math ERROR", "No turning point with positive lengths", own ? 2 : 1); }
    head("Turning point: the derivative is 0");
    snprintf(t, sizeof t, "d%s/d%s = \x06" "0", s->qname, s->n0);
    cas_work_text("", t, &d1, 1);
    snprintf(t, sizeof t, "At a maximum or minimum d%s/d%s = 0", s->qname, s->n0);
    cas_work(t, 0);
    snprintf(t, sizeof t, "%s = \x06" "0", s->n0);
#define SIZED(f, n) opt_size(f, ks, (n) * lp, lq)        /* (n: 1 a length, 2 an area, 3 a volume) */
    cx vb = SIZED(root ? c_flt(bv) : best, 1);
    if(root) {
        char p3[40];
        snprintf(p3, sizeof p3, "%s\x04" "%d\x03 = \x06" "0", s->n0, deg);
        pw = SIZED(pw, deg);
        cas_work_text("So", p3, &pw, 1);
        cas_work_text("", t, &vb, 1);
    }
    else cas_work_text("So", t, &vb, 1);
    cx d2 = cas_simplify(cas_diff(d1, v));
    double dv = opt_ev(d2, v, bv);
    if(cas_error || !isfinite(dv) || fabs(dv) < 1e-12) return fail("Math ERROR", "Can't tell a maximum from a minimum here", -1);
    cx dz = root ? c_flt(dv) : simp_sub(opt_size(d2, ks, 0, 1), v, best);
    if(cas_error || !isfinite(opt_val(dz))) { cas_error = 0; dz = c_flt(dv); }
    dz = SIZED(dz, dim - 2);
    snprintf(t, sizeof t, "d" SQ "%s/d%s" SQ " = \x06" "0 %s 0", s->qname, s->n0, dv < 0 ? "<" : ">");
    cas_work_text("", t, &dz, 1);
    cas_work(dv < 0 ? "Negative, so this is a maximum" : "Positive, so this is a minimum", 0);
    cx wb = SIZED(root ? c_flt(opt_ev(wv, v, bv)) : simp_sub(opt_size(wv, ks, 0, 1), v, best), 1);
    snprintf(t, sizeof t, "%s = \x06" "0", s->n1);
    cas_work_text("", t, &wb, 1);
    take();
    snprintf(t, sizeof t, "%s=", s->n0);
    val_l(t, vb);
    snprintf(t, sizeof t, "%s=", s->n1);
    S->value(t, wb);
    next_part();
    cx M = SIZED(root ? c_flt(opt_ev(F, v, bv)) : simp_sub(opt_size(F, ks, 0, 1), v, best), dim);
#undef SIZED
    if(cas_error) return fail("Math ERROR", NULL, -1);
    head(dv < 0 ? "The largest value" : "The smallest value");
    snprintf(t, sizeof t, "%s = \x06" "0", s->qname);
    cas_work_text("", t, &M, 1);
    if(!own) cas_work(!strcmp(s->unit, "volume") ? "In the length's unit cubed (cm: cm\xe5\xc3)" : "In the length's unit squared (cm: cm" SQ ")", 0);
    take();
    snprintf(t, sizeof t, "%s%s%s=", dv < 0 ? "Max" : "Min", *s->unit ? " " : "", s->unit);
    val_l(t, M);
    return true;
}

/* the Formula Solver's forms as types (Triangle, Arc & Sector): t_mech, its answers then carried */
static signed char const map_tri[] = { 0, 1, 2, 3, 4, 5, 6 };       /* a b c A B C Area */
static signed char const map_arc[] = { 0, 1, 2, 3, 4, 5, 6 };       /* r theta arc sector segment chord perimeter */

/* Triangle with its area given (GCSE geometry: "Not enough given" was not true, and two sides with the area gave one of
   the two triangles only). The sets the engine can't do: first the missing side or angle from Area=1/2 ab sin C,
   then the engine goes on without the area. */
#define TRI_PI 3.14159265358979323846
static bool t_tri(A)
{
    double v[7];
    int ns = 0, na = 0, s[3] = { 0 }, g = 0;
    for(int i = 0; i < 7; i++) {
        v[i] = NAN;
        if(!a[i][0]) continue;
        if(!value_of(a[i], &v[i], i, "A number")) return false;
        if(i < 3) s[ns++] = i; else if(i < 6) { g = i - 3; na++; }
    }
    if(!a[6][0]) {
        if(!ns && na >= 2) return fail("Missing Value", "Angles give only the shape: fill in a side or the area", 0);
        return t_mech(a, 15, map_tri, 7);
    }
    bool two = ns == 2 && !na, side = ns == 1 && na == 1;
    if((!two && !side) || (side && g == 2 && s[0] != 2)) return t_mech(a, 15, map_tri, 7);     /* (C with a or b: the engine's own) */
    for(int i = 0; i < 7; i++) if(!isnan(v[i]) && !(v[i] > 0 && (i < 3 || i == 6 || v[i] < 180))) return fail("Range ERROR", i < 3 || i == 6 ? "It must be more than 0" : "An angle: between 0 and 180", i);
    static char const *const sd[] = { "a", "b", "c" }, *const an[] = { "A", "B", "C" };
    char (*b)[200] = malloc(8 * sizeof *b);
    if(!b) return fail("Memory ERROR", NULL, -1);
    for(int i = 0; i < 8; i++) if(i < 7) strcpy(b[i], a[i]); else b[i][0] = 0;
    b[6][0] = 0;
    char t[160], x[40], y[40], z[40], w[40];
    double ar2 = 2 * v[6];
    bool ok = false;
    num(v[6], 10, x, sizeof x);
    if(side && g != s[0]) {                         /* a side of the angle: the other one */
        int p = s[0], q = 3 - p - g;
        double d = ar2 / (v[p] * sin(v[3 + g] * TRI_PI / 180));
        num(v[p], 10, y, sizeof y); num(v[3 + g], 10, z, sizeof z); num(d, 10, w, sizeof w);
        snprintf(t, sizeof t, "Find %s from the area", sd[q]); head(t);
        snprintf(t, sizeof t, "Area=1" DIV "2" "\xa9" "%s%s sin %s", sd[p < q ? p : q], sd[p < q ? q : p], an[g]); line(t, false);
        snprintf(t, sizeof t, "%s=2" "\xa9" "%s" DIV "(%s sin %s" DEG ")=%s", sd[q], x, y, z, w); line(t, false);
        snprintf(t, sizeof t, "%s=", sd[q]);
        dec_answer(lab(t), t, d);
        next_part();
        snprintf(b[q], 200, "%.12g", d);
        ok = t_mech((char const (*)[200])b, 15, map_tri, 7);
    }
    else if(side) {                                 /* the side facing the angle: bc and b\xe5\xc2+c\xe5\xc2 */
        int p = (g + 1) % 3, q = (g + 2) % 3;
        if(p > q) { int o = p; p = q; q = o; }
        double A1 = v[3 + g] * TRI_PI / 180, pr = ar2 / sin(A1), sq = v[g] * v[g] + 2 * pr * cos(A1), df = sq - 2 * pr;
        if(df < -1e-9 * sq) { free(b); return fail("Math ERROR", "No triangle: the area is too large for that side and angle", 6); }
        if(df < 0) df = 0;
        double m = (sqrt(sq + 2 * pr) + sqrt(df)) / 2, n = (sqrt(sq + 2 * pr) - sqrt(df)) / 2;
        num(pr, 10, y, sizeof y); num(sq, 10, z, sizeof z);
        snprintf(t, sizeof t, "Find %s, %s from the area", sd[p], sd[q]); head(t);
        snprintf(t, sizeof t, "Area=1" DIV "2" "\xa9" "%s%s sin %s, so %s%s=%s", sd[p], sd[q], an[g], sd[p], sd[q], y); line(t, false);
        snprintf(t, sizeof t, "%s" SQ "+%s" SQ "=%s" SQ "+2%s%s cos %s=%s", sd[p], sd[q], sd[g], sd[p], sd[q], an[g], z); line(t, false);
        num(n, 10, y, sizeof y); num(m, 10, z, sizeof z);
        snprintf(t, sizeof t, "Simultaneous: %s and %s", y, z); line(t, false);
        snprintf(t, sizeof t, "%s=", sd[p]); dec_answer(lab(t), t, n);
        snprintf(t, sizeof t, "%s=", sd[q]); dec_answer(t, t, m);
        if(m - n > 1e-9 * m) { snprintf(t, sizeof t, "%s and %s may be swapped", sd[p], sd[q]); answer_text(t); line(t, false); }
        next_part();
        snprintf(b[p], 200, "%.12g", n); snprintf(b[q], 200, "%.12g", m);
        b[3 + g][0] = 0;
        ok = t_mech((char const (*)[200])b, 15, map_tri, 7);
    }
    else {                                          /* two sides: the angle between them, acute or obtuse */
        int p = s[0], q = s[1], r = 3 - p - q;
        double sn = ar2 / (v[p] * v[q]);
        if(sn > 1 + 1e-9) { free(b); return fail("Math ERROR", "No triangle: the area is too large for those sides", 6); }
        if(sn > 1) sn = 1;
        if(sn == 1) { free(b); return t_mech(a, 15, map_tri, 7); }
        double d = asin(sn) * 180 / TRI_PI;
        num(v[p], 10, y, sizeof y); num(v[q], 10, z, sizeof z); num(sn, 10, w, sizeof w);
        snprintf(t, sizeof t, "Find %s from the area", an[r]); head(t);
        snprintf(t, sizeof t, "Area=1" DIV "2" "\xa9" "%s%s sin %s", sd[p], sd[q], an[r]); line(t, false);
        snprintf(t, sizeof t, "sin %s=2" "\xa9" "%s" DIV "(%s" "\xa9" "%s)=%s", an[r], x, y, z, w); line(t, false);
        snprintf(t, sizeof t, "%s=", an[r]);
        num(d, 10, w, sizeof w);
        snprintf(t, sizeof t, "%s=%s" DEG, an[r], w); line(t, false);
        fmt_acc(d, w, sizeof w);
        snprintf(t, sizeof t, "%s=%s" DEG, an[r], w); answer_text(lab(t));
        {
            num(180 - d, 10, w, sizeof w);
            snprintf(t, sizeof t, "or %s=180" DEG "-%s=%s" DEG " (two triangles)", an[r], an[r], w); line(t, false);
            fmt_acc(180 - d, w, sizeof w);
            snprintf(t, sizeof t, "or %s=%s" DEG, an[r], w); answer_text(t);
        }
        ok = true;
        for(int k = 0; k < 2 && ok; k++) {
            next_part();
            snprintf(b[3 + r], 200, "%.12g", k ? 180 - d : d);
            { snprintf(t, sizeof t, "With %s %s:", an[r], k ? "obtuse" : "acute"); answer_text(t); }
            ok = t_mech((char const (*)[200])b, 15, map_tri, 7);
        }
    }
    free(b);
    return ok;
}


//--- The types -------------------------------------------------------------------------------

//--- V110EDEXCEL: types only Edexcel's specification has ---------------------------------------------

#include "x_ecalc.inc"

/* The Normal approximation to a binomial with a continuity correction (9MA0 specification, Statistics 4.2: "The
   application of a continuity correction is expected"; 9MA0/31 Jun22 Q1b, Jun24 Q1d) */
static bool t_napprox(A, uint8_t const *ch)
{
    double n, p, x;
    if(!value_of(a[0], &n, 0, "n: a whole number") || !value_of(a[1], &p, 1, "p: 0 to 1") || !value_of(a[3], &x, 3, "x: a whole number")) return false;
    if(!(n >= 1 && n == floor(n))) return fail("Range ERROR", "n: a whole number", 0);
    if(!(p > 0 && p < 1)) return fail("Range ERROR", "p: between 0 and 1", 1);
    if(x != floor(x)) return fail("Range ERROR", "x: a whole number", 3);
    static char const *const rel[4] = { LE, "<", GE, ">" };
    int k = ch[2] & 3;
    bool up = k >= 2;
    double mu = n * p, var = mu * (1 - p), cc = x + (k == 0 || k == 3 ? 0.5 : -0.5), z = (cc - mu) / sqrt(var), lo, hi;
    dm_norm_pq(z, &lo, &hi);
    char t[160], ns[32], ps[32], ms[32], vs[32], xs[32], cs[32], zs[32], r[32], P[48];
    nb(n, 10, ns); nb(p, 10, ps); nb(mu, 6, ms);
    if(strchr(a[1], '/') && strlen(a[1]) < sizeof ps) {     /* (1/6 as typed) */
        int j = 0;
        for(char const *s = a[1]; *s; s++) if(*s != '(' && *s != ')') ps[j++] = *s == '/' ? DIV[0] : *s;
        ps[j] = 0;
    } nb(var, 6, vs);
    nb(x, 10, xs); nb(cc, 10, cs); nb(z, 4, zs); nb(up ? hi : lo, 4, r);
    head("Normal approximation");
    sy("X~B(%s, %s)", ns, ps);
    sy("Mean=np=%s, variance=np(1-p)=%s", ms, vs);
    if(mu <= 5 || n - mu <= 5) line("(np or n(1-p) is not over 5: a poor fit)", false);
    else line(n < 30 ? "(np and n(1-p) are over 5)" : "(valid: n is large, np and n(1-p) over 5)", false);
    snprintf(t, sizeof t, "Y~N(%s, %s)", ms, vs); line(t, false);
    char q[180];
    snprintf(q, sizeof q, "(%c) %s", part, t); answer_text(q);
    part++;
    head("Continuity correction");
    snprintf(t, sizeof t, "P(X%s%s)" "\xe6\xb1" "P(Y%s%s)", rel[k], xs, up ? ">" : "<", cs); line(t, false);
    answer_text(lab(t));
    sy("z=(%s-%s)" DIV ROOT "%s=%s", cs, ms, vs, zs);
    snprintf(P, sizeof P, "P(Y%s%s)=", up ? ">" : "<", cs);
    sy("%s%s", P, r);
    part++;
    dec_answer(lab(P), P, up ? hi : lo);
    return true;
}

#include "x_solve_stats.h"

#include "x_mech.h"                 /* V110MATHS2 */
#include "x_paper2.h"
#include "x_paper3.h"               /* V110MATHS3 */

/* V200SUBJ: Further Maths is in a part of its own (x_furth.c): open while it works, and what it says went wrong is copied, for it may
   be closed before that is read */
static bool further(int t, A, uint8_t const *ch)
{
    static char title[40], why[160];
    if(!PART_QUIET(furth)) return fail("Can't Solve", PART_WHY(furth), -1);
    if(xs_further(t, a, ch)) { e_title = "Math ERROR"; e_why = NULL; return true; }       /* (a way it tried first may have said something) */
    snprintf(title, sizeof title, "%s", e_title);
    snprintf(why, sizeof why, "%s", e_why ? e_why : "");
    e_title = title;
    e_why = e_why ? why : NULL;
    return false;
}

/* EDXFIX5: a question in t, u or p for a type worked in x: x is put for the letter in its rows, and what is shown has the
   letter again ("dy/dx" too). 6/(u(3+2u)) was integrated as if u were a constant */
static int in_let;                      /* the letter, 0: none */
static xs_sink_t const *in_to;
static bool in_word(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == 0x90; }
/* an x between two characters, p2 p1 x n: a letter of its own (or dx, kx), not in "max", "axis" */
static bool in_own(int p2, int p1, int n) { return !in_word(p1) || (!in_word(p2) && (!in_word(n) || !strchr("aeio", p1 | 32))); }
static void in_expr(expr_t *e)
{
    for(int i = 0; e && i < e->n; i++) {
        item_t *it = &e->it[i];
        #define AT(j) ((j) >= 0 && (j) < e->n && e->it[j].kind == IT_CHAR ? e->it[j].code : 0)
        if(it->kind != IT_CHAR) { in_expr(it->a); in_expr(it->b); in_expr(it->c); in_expr(it->d); }
        else if(it->code == 0x90 || (it->code == 'x' && in_own(AT(i - 2), AT(i - 1), AT(i + 1)))) it->code = in_let == S_THETA ? 0xe647 : 'a' + in_let;
    }
}
static char const *in_lab(char const *l)
{
    static char b[100];
    int n = 0;
    if(!l) return l;
    for(int i = 0; l[i] && n < (int)sizeof b - 2; i++) {
        if((unsigned char)l[i] != 0x90 && (l[i] != 'x' || !in_own(i > 1 ? l[i - 2] : 0, i ? l[i - 1] : 0, l[i + 1]))) { b[n++] = l[i]; continue; }
        if(in_let == S_THETA) { b[n++] = '\xe6'; b[n++] = '\x47'; } else b[n++] = 'a' + in_let;
    }
    b[n] = 0;
    return b;
}
static void in_value(char const *l, cx v) { in_to->value(in_lab(l), cas_subst(v, S_X, c_sym(in_let))); }
static void in_shown(char const *l, expr_t *e) { in_expr(e); in_to->shown(in_lab(l), e); }
static void in_line(expr_t *e, bool blue) { in_expr(e); in_to->xsi_line(e, blue); }
static char (*in_x(int t, A))[200]
{
    static uint8_t const both[] = { XS_AREA, XS_PFRAC, XS_BINOM, XS_CHORD, XS_IMPLICIT, XS_TRANS, XS_FACTOR };
    bool ok = t == XS_TANGENT || (t == XS_STAT && !board()->edx);
    for(unsigned i = 0; i < sizeof both; i++) ok |= t == both[i];
    in_let = 0;
    enum { MAXROW = 20 };                   /* (x_eqx.c's MAXF: every row a form can have; XS_FPDF's Function is the second. There K is a constant, as in f=k, and T is not) */
    bool pdf = t == XS_FPDF && strchr(a[1], 'T');
    cx f = ok && a[0][0] ? cas_parse(a[0]) : 0;
    int v = pdf ? 19 : f && !cas_error ? e_var(f) : S_X;
    cas_error = 0;
    if(v == S_X || v == S_R || v == S_N || (v == 24 && t != XS_PFRAC && t != XS_BINOM)) return NULL;
    for(int i = 0; i < MAXROW; i++) if(strchr(a[i], 'x')) return NULL;          /* (an x as well: as it was) */
    char (*b)[200] = malloc(MAXROW * sizeof *b);
    if(!b) return NULL;
    for(int i = 0; i < MAXROW; i++) {
        char *o = b[i];
        for(char const *s = a[i]; *s; ) {
            if(v == S_THETA && !strncmp(s, "theta", 5)) { *o++ = 'x'; s += 5; }
            else if(v < 26 && *s == 'A' + v) { *o++ = 'x'; s++; }
            else *o++ = *s++;
        }
        *o = 0;
    }
    in_let = v;
    return b;
}

bool xs_solve(int t, char const (*a)[200], uint8_t const *ch, xs_sink_t const *s,
              char const **title, char const **why, int *field)
{
    LATE(solve);
    sink = s;
    xs_read = 0;
    part = 'a';
    np_used = false;
    xs_carry_clear();
    e_title = "Math ERROR";
    e_why = NULL;
    e_field = -1;
    bool ok = false;
    if(!cas_ready()) { *title = e_title; *why = e_why; *field = e_field; return false; }   /* (c_flt and the rest need the CAS's store) */
    static xs_sink_t const in_sink = { in_value, in_shown, in_line };
    char (*mine)[200] = in_x(t, a);
    if(mine) { a = (char const (*)[200])mine; in_to = s; sink = &in_sink; }
    e_deg_note = false;
    if(xs_radians(t) && xs_was_deg) for(int i = 0; i < 9; i++) if(strstr(a[i], "sin(") || strstr(a[i], "cos(") || strstr(a[i], "tan(")) e_deg_note = true;
    if(t == XS_TRIG) range_unit(a);
    if(!board()->edx || !e_solve(t, a, ch, &ok)) switch(t) {      /* EDXCALC: Edexcel's calculus types (x_ecalc.inc) */
    case XS_STAT: ok = t_statpts(a); break;
    case XS_TANGENT: ok = t_tangent(a); break;
    case XS_AREA: ok = t_area(a, ch); break;
    case XS_TRIG: ok = t_trig(a); break;
    case XS_PFRAC: ok = t_pfrac(a, ch); break;
    case XS_BINOM: ok = t_binom(a); break;
    case XS_COEF: ok = t_coef(a); break;
    case XS_PARTS: ok = !a[1][0] && poly_sum(a[0]) ? t_polyint(a) : t_int(a, false); break;
    case XS_SUBST: ok = t_int(a, true); break;
    case XS_ROOT: ok = t_root(a, ch); break;
    case XS_VECT: ok = board()->edx ? em_calls.vect(a, ch) : t_vect(a); break;
    case XS_BTEST: ok = t_btest(a, ch); break;
    case XS_NTEST: ok = t_ntest(a, ch); break;
    case XS_COND: ok = t_cond(a, ch); break;
    case XS_NORMAL: ok = t_normal(a, ch); break;
    case XS_SUVAT: ok = t_suvat(a); break;
    case XS_SLOPE: ok = board()->edx ? em_calls.slope(a, ch) : t_surface(a, ch); break;
    case XS_MOMENTS: ok = t_moments(a, ch); break;
    case XS_PROJ: ok = board()->edx ? em_calls.proj(a, ch) : t_projectile(a); break;
    /* V1SOLVE2 */
    case XS_IMPLICIT: ok = t_implicit(a, ch); break;
    case XS_PARAM: ok = t_param(a, ch); break;
    case XS_RFORM: ok = a_rform(a, ch); break;
    /* (two sides and the area: GCSE's goes on to every side and angle of both triangles) */
    case XS_TRIANGLE: ok = tri_area_given(a) && !board_gcse() ? t_triarea(a) : t_tri(a); break;
    case XS_SECTOR: ok = p3_sector(a) || t_mech(a, 16, map_arc, 7); break;
    case XS_DE: ok = t_de(a + 1, ch); break;           /* (a[0] there: what is in front of the rate) */
    case XS_RATES: ok = e_rates(a, ch); break;         /* EDXFIX9: V=4/3 pi R^3 on both boards (x_ecalc.inc) */
    case XS_MODEL: ok = t_model(a, ch); break;
    case XS_OPT: ok = t_opt(a, ch); break;              /* V110MATHS1 */
    case XS_CIRCLE: map_big = true; ok = t_circle(a, ch); map_big = false; break;
    case XS_CHORD: ok = t_chord(a); break;
    case XS_PERR: ok = t_perr(a); break;
    case XS_SEQ: ok = t_seq(a, ch); break;
    case XS_BDIST: ok = t_bdist(a); break;
    case XS_CORR: ok = t_corr(a, ch); break;
    case XS_VARACC: ok = board()->edx ? em_calls.varacc(a, ch) : t_varacc(a, ch); break;
    case XS_FMA: ok = board()->edx ? em_calls.fma(a, ch) : t_fma(a, ch); break;
    case XS_CONNECT: ok = t_connect(a, ch); break;
    case XS_VTGRAPH: ok = t_vtgraph(a); break;          /* V110MATHS2 */
    case XS_FUNC: ok = t_func(a, ch); break;
    case XS_DISC: ok = t_disc(a, ch); break;
    case XS_PROOF: ok = ch[5] == 9 ? log_irr(a) : t_proof(a, ch); break;
    case XS_INTGIVEN: ok = t_intgiven(a); break;
    case XS_ASSUME: ok = t_assume(ch); break;
    case XS_FACTOR: ok = t_factor(a); break;
    case XS_VMOVE: ok = t_vmove(a); break;
    case XS_STRINGS: ok = t_strings(a, ch); break;
    case XS_LOGS: ok = t_logs(a); break;
    case XS_SHAPE: ok = t_shape(a); break;
    case XS_TRANS: ok = t_trans(a); break;
    case XS_P3TABLE: case XS_P3PICK: case XS_P3VENN: case XS_P3DATA: case XS_P3MODEL: case XS_P3LDS: ok = t_paper3(t, a, ch); break;     /* V110MATHS3 */
    case XS_NAPPROX: ok = t_napprox(a, ch); break;      /* V110EDEXCEL */
    case XS_LADDER: ok = em_calls.ladder(a, ch); break;           /* x_mech.c */
    case XS_STAGES: ok = em_calls.stages(a); break;
    case XS_VLINE: ok = em_calls.vline(a); break;
    case XS_VENN: ok = t_venn(a, ch); break;
    case XS_TABLE: ok = t_table(a, ch); break;
    case XS_BOTH: ok = t_both(a); break;
    case XS_PROFIT: ok = t_profit(a); break;
    case XS_JOINT: ok = t_joint(a); break;
    case XS_HIST: ok = t_hist(a, ch); break;
    case XS_HCURVE: ok = t_hcurve(a); break;
    case XS_IMAGE: case XS_EFUNC: case XS_FIT: case XS_CROSS: case XS_TERMS: case XS_RECUR: case XS_ELOGS: case XS_EPROOF:     /* EDXALG */
        ok = xa_calls.solve(a, ch, t - XS_IMAGE); break;       /* x_alg.c */
    case XS_FDRV: ok = xs_fdrv(a, ch); break;           /* (Edexcel's A-level too) */
    default: ok = further(t, a, ch);        /* V110FMPURE, V110FMSTATS, V110FMMECH */
    }
    if(t == XS_VARACC && !(xs_read & 0xF0)) NOT_USED(3);     /* (a start time with no value at it) */
    free(mine);
    if(t == XS_DE && !ok && e_field >= 0) e_field++;    /* (its rows are counted from the second) */
    map_dep = map_ind = NULL;       /* (a letter's name may be Further Maths' part's own) */
    if(!ok) xs_carry_clear();
    cmd_free();
    cas_work_reset();
    *title = e_title;
    *why = e_why;
    *field = e_field;
    return ok;
}
