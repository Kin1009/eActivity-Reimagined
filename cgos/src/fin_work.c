/* CG100+ (V110FIN): Financial's TOOLS > Show Working (extras only): the method a student writes for simple and
   compound interest, rates, cost and margin and straight-line depreciation, in the Working viewer. Amounts
   are written without the OS's sign for money paid out, as the questions print them. */
#include "fin.h"
#include "math2d.h"
#include "eval.h"
#include "os.h"
#include "board.h"
#include "osfont.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */
extern char working_title[];

#define V(x) fin_v[FV_ ## x]
#define ROWS_MAX 8
static expr_t *rows[ROWS_MAX], *top;
static int nrows;

/* s into e: [a|b] is a fraction, ^(x) a power; both may hold others */
static char const *build(expr_t *e, char const *s, char end)
{
    cursor_t c = { e, e->n };
    while(*s && *s != end) {
        if(*s == '[' || (*s == '^' && s[1] == '(')) {
            bool f = *s == '[';
            expr_t *a = m2_new(NULL, 0, false), *b = f ? m2_new(NULL, 0, false) : NULL;
            if(a && f && b) {
                s = build(a, s + 1, '|');
                if(*s) s = build(b, s + 1, ']');
                m2_insert_frac(&c);
                item_t *t = &e->it[c.e->parent_item];
                cursor_t k = { t->a, 0 };
                m2_insert_expr(&k, a);
                k = (cursor_t){ t->b, 0 };
                m2_insert_expr(&k, b);
            }
            else if(a && !f) {
                s = build(a, s + 2, ')');
                m2_insert_pow(&c, NULL);
                cursor_t k = c;
                m2_insert_expr(&k, a);
            }
            if(a) m2_free(a);
            if(b) m2_free(b);
            c = (cursor_t){ e, e->n };
            if(*s) s++;
            continue;
        }
        char t[2] = { *s, 0 };
        if((unsigned char)*s >= 0xe5 && (unsigned char)*s <= 0xe7 && s[1]) {        /* (a character of two bytes) */
            char w[3] = { s[0], s[1], 0 };
            m2_insert_string(&c, w);
            s += 2;
            continue;
        }
        m2_insert_string(&c, t);
        s++;
    }
    return s;
}
static void row(char const *fmt, char const *a, char const *b, char const *c, char const *d)
{
    char s[200];
    if(nrows >= ROWS_MAX) return;
    snprintf(s, sizeof s, fmt, a, b, c, d);
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    build(e, s, 0);
    rows[nrows++] = e;
}
typedef char num_t[32];
static char const *num(double v, num_t t) { ev_num_text(v, 10, (char)0x87, t, sizeof(num_t)); return t; }
/* the answer, and to the penny when that is shorter */
static void answer(char const *name, double v, bool money)
{
    num_t t;
    row("%s=%s", name, num(v, t), "", "");
    if(!money || fabs(v) >= 1e9 || fabs(v * 100 - floor(v * 100 + 0.5)) < 1e-6) return;
    char u[40];
    snprintf(u, sizeof u, "%.2f", fin_round(fabs(v), 2));
    row("%s=%s%s (2 d.p.)", name, v < 0 ? "\x87" : "", u, "");
}

static bool compound(int item)
{
    num_t a, b, c, d, r, k;
    double pv = V(PV), pmt = V(PMT), fv = V(FV), per = V(CY), times = V(n) * V(CY) / V(PY);
    num(fabs(pv), a); num(fabs(fv), b); num(times, c);
    if(per == 1) num(V(I), r); else snprintf(r, sizeof r, "%s", num(V(I), d));
    num(100 * per, k);
    if(!pmt) {
        if(!(pv * fv < 0)) return false;
        if(per != 1) row("k=%s times a year", num(per, d), "", "", "");
        if(board_gcse() && per == 12 && V(PY) == 12) row("Interest once a year? Set P/Y and C/Y to 1.", "", "", "", "");     /* 12 is Casio's start value, off the screen */
        if(V(CY) != V(PY)) {
            num_t e, f, g;
            row("n=%s" CH_MUL "[%s|%s]=%s", num(V(n), e), num(V(CY), f), num(V(PY), g), c);
        }
        char const *base = per == 1 ? "1+[r|100]" : "1+[r|100k]";
        if(item == 4 || item == 2) {
            row(item == 4 ? "A=P(%s)^(n)" : "P=[A|(%s)^(n)]", base, "", "", "");
            row(item == 4 ? "A=%s" CH_MUL "(1+[%s|%s])^(%s)" : "P=[%s|(1+[%s|%s])^(%s)]", item == 4 ? a : b, r, k, c);
            answer(item == 4 ? "A" : "P", fabs(item == 4 ? fv : pv), true);
        }
        else if(item == 1) {
            num_t q;
            row("(%s)^(n)=[A|P]", base, "", "", "");
            row("(%s)^(%s)=[%s|%s]", base, c, b, a);
            row("%s=%s^([1|%s])", base, num(fabs(fv / pv), q), c, "");
            answer("r", V(I), false);
        }
        else {
            num_t q;
            row("(%s)^(n)=[A|P]", base, "", "", "");
            num(1 + V(I) / 100 / per, q);
            row("%s^(n)=[%s|%s]", q, b, a, "");
            row("n=[ln([%s|%s])|ln(%s)]", b, a, q, "");
            answer("n", times, false);
            if(V(CY) != V(PY)) { num_t f, g, h; row("%s" CH_MUL "[%s|%s] payments=%s", c, num(V(PY), f), num(V(CY), g), num(V(n), h)); }
        }
        return true;
    }
    if(item == 1) return false;                 /* (no method by hand) */
    double i = V(PY) == V(CY) ? V(I) / 100 / V(CY) : expm1(V(CY) / V(PY) * log1p(V(I) / 100 / V(CY)));
    if(!i) return false;
    num_t e, f, g;
    if(V(PY) == V(CY)) row("i=[%s|%s]=%s", num(V(I), d), k, num(i, e), "");
    else {
        row("i=(1+[%s|%s])^([%s|%s])-1", num(V(I), d), k, num(V(CY), f), num(V(PY), g));
        row("i=%s", num(i, e), "", "", "");
    }
    row("PV+PMT%s" CH_MUL "[1-(1+i)^(-n)|i]+[FV|(1+i)^(n)]=0", fin_begin ? "(1+i)" : "", "", "", "");
    static char const *const name[5] = { "n", "I%", "PV", "PMT", "FV" };
    static uint8_t const at[5] = { FV_n, FV_I, FV_PV, FV_PMT, FV_FV };
    answer(name[item], fin_v[at[item]], item > 1);
    row("Money paid out is negative.", "", "", "", "");
    return true;
}

/* the lines for mode's item, worked out just now; false: none */
static bool lines(int mode, int item)
{
    num_t a, b, c, d;
    char s[80];
    switch(mode) {
    case FM_SI: {
        double p = fabs(V(PV)), si = V(n) / (fin_360 ? 360 : 365) * p * V(I) / 100;
        row("Interest=P" CH_MUL "[r|100]" CH_MUL "[days|%s]", fin_360 ? "360" : "365", "", "", "");
        row("=%s" CH_MUL "[%s|100]" CH_MUL "[%s|%s]", num(p, a), num(V(I), b), num(V(n), c), fin_360 ? "360" : "365");
        answer(item ? "Interest" : "", si, true);
        if(item) { row("Total=%s+%s", num(p, a), num(si, b), "", ""); answer("Total", p + si, true); }
        return true;
    }
    case FM_CMPD: return compound(item);
    case FM_CNVT:
        num(V(n), c);
        if(!item) {
            row("EFF=((1+[APR|100n])^(n)-1)" CH_MUL "100", "", "", "", "");
            row("=((1+[%s|%s])^(%s)-1)" CH_MUL "100", num(V(APR), a), num(100 * V(n), b), c, "");
            answer("EFF", V(EFF), false);
        }
        else {
            row("APR=((1+[EFF|100])^([1|n])-1)" CH_MUL "100n", "", "", "", "");
            row("=((1+[%s|100])^([1|%s])-1)" CH_MUL "%s", num(V(EFF), a), c, num(100 * V(n), b), "");
            answer("APR", V(APR), false);
        }
        return true;
    case FM_COST:
        num(V(CST), a); num(V(SEL), b); num(V(MRG), c);
        if(item == 0) { row("Cost=Sell" CH_MUL "(1-[Margin|100])", "", "", "", ""); row("=%s" CH_MUL "(1-[%s|100])", b, c, "", ""); answer("Cost", V(CST), true); }
        if(item == 1) { row("Sell=[Cost|1-[Margin|100]]", "", "", "", ""); row("=[%s|1-[%s|100]]", a, c, "", ""); answer("Sell", V(SEL), true); }
        if(item == 2) { row("Margin=[Sell-Cost|Sell]" CH_MUL "100", "", "", "", ""); row("=[%s-%s|%s]" CH_MUL "100", b, a, b, ""); answer("Margin", V(MRG), false); }
        return true;
    case FM_DEPR:
        if(item != 0) return false;
        snprintf(s, sizeof s, "[%s-%s|%s]", num(V(PV), a), num(V(FV), b), num(V(n), c));
        row("Each year=[PV-FV|n]=%s", s, "", "", "");
        answer("Each year", (V(PV) - V(FV)) / V(n), true);
        if(V(Y1) != 12) { row("Year 1=%s" CH_MUL "[%s|12]", num((V(PV) - V(FV)) / V(n), d), num(V(Y1), a), "", ""); answer("Year 1", V(SL1), true); }
        return true;
    }
    return false;
}

static void clear(void)
{
    while(nrows) m2_free(rows[--nrows]);
}
bool fin_can_work(int mode, int item)
{
    bool ok = lines(mode, item);
    clear();
    return ok;
}
void fin_work(char const *title, char const *what, int mode, int item)
{
    if(!lines(mode, item) || !(top = m2_new(NULL, 0, false))) { clear(); return; }
    build(top, what, 0);
    snprintf(working_title, 64, "Working: %s", title);
    bool lower = m2_lower;                  /* PV, FV and A as written, not Lowercase Letters' */
    m2_lower = false;
    working_view(top, rows, nrows);
    m2_lower = lower;
    working_title[0] = 0;
    m2_free(top);
    clear();
}
