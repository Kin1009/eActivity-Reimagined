/* CG100+: Question (HOME's M cell, Solve a Question). Its topics (Differentiation, Forces, Further: Matrices...), and
   a topic's types of question, each as a full screen in the Equation app's Type style: the title blue in the maths
   font at (0, 24), three 48-row items from row 48
   (name in the menu font at x 18, row + 15; a picture at the right from x 295), the lit item a bar to
   list_end, a scroll bar by rows, the Type | Setup tabs. EXE, OK, RIGHT or NEXT TAB opens the topic,
   and in it the type's Setup (x_eqx.c, its Setup | Result tabs); BACK there comes back to the topic, BACK in the
   topic to the topics. A topic with one type is that type. A letter's key opens the search by the
   question's words, over every topic. The pictures are CG100+'s own (logos.h, in the order of XS_; qpics.h, the
   search's small ones, for the types that have no large one). */
#include "os.h"
#include "coldstr.h"
#include "theme.h"
#include "eqapp.h"
#include "catalog.h"
#include "x_eqx.h"
#include "x_solve.h"
#include "logos.h"
#include "qpics_draw.h"
#include "parts.h"
#include <stdio.h>
#include <string.h>

/* the large picture of each type + 1 (logos.h: the 56 drawn); 0: it has a small one only (qpics.h) */
static uint8_t const pic[XS_N] = {
    [XS_STAT] = 1, [XS_TANGENT] = 2, [XS_AREA] = 3, [XS_TRIG] = 4, [XS_PFRAC] = 5, [XS_BINOM] = 6, [XS_PARTS] = 7,
    [XS_SUBST] = 8, [XS_ROOT] = 9, [XS_VECT] = 10, [XS_IMPLICIT] = 11, [XS_PARAM] = 12, [XS_RFORM] = 13,
    [XS_TRIANGLE] = 14, [XS_SECTOR] = 15, [XS_DE] = 16, [XS_RATES] = 17, [XS_MODEL] = 18, [XS_OPT] = 19,
    [XS_CIRCLE] = 20, [XS_CHORD] = 21, [XS_PERR] = 22, [XS_SEQ] = 23, [XS_BTEST] = 24, [XS_NTEST] = 25,
    [XS_COND] = 26, [XS_NORMAL] = 27, [XS_BDIST] = 28, [XS_CORR] = 29, [XS_SUVAT] = 30, [XS_SLOPE] = 31,
    [XS_MOMENTS] = 32, [XS_PROJ] = 33, [XS_VARACC] = 34, [XS_FMA] = 35, [XS_CONNECT] = 36, [XS_NAPPROX] = 37,
    [XS_LADDER] = 38, [XS_STAGES] = 39, [XS_VLINE] = 40, [XS_VENN] = 41, [XS_TABLE] = 42, [XS_BOTH] = 43,
    [XS_PROFIT] = 44, [XS_JOINT] = 45, [XS_HIST] = 46, [XS_HCURVE] = 47, [XS_IMAGE] = 48, [XS_EFUNC] = 49,
    [XS_FIT] = 50, [XS_CROSS] = 51, [XS_TERMS] = 52, [XS_RECUR] = 53, [XS_ELOGS] = 54, [XS_EPROOF] = 55,
    [XS_WAVE] = 56,
};

/* the topics, in the lists' order (pure, statistics, mechanics; then Further Maths): every type is in one of them */
static struct { char const *name; uint8_t n; uint8_t const *t; } const topics[] = {
#define T_(name, ...) { name, sizeof (uint8_t const[]){ __VA_ARGS__ }, (uint8_t const[]){ __VA_ARGS__ } }
    T_("Algebra and Functions", XS_PFRAC, XS_FACTOR, XS_DISC, XS_CROSS, XS_LOGS, XS_ELOGS, XS_FUNC, XS_EFUNC,
        XS_IMAGE, XS_TRANS, XS_PROOF, XS_EPROOF),
    T_("Sequences and Series", XS_BINOM, XS_COEF, XS_SEQ, XS_TERMS, XS_RECUR),
    T_("Trigonometry", XS_TRIG, XS_RFORM, XS_TRIANGLE, XS_SECTOR, XS_WAVE),
    T_("Differentiation", XS_TANGENT, XS_STAT, XS_OPT, XS_CHORD, XS_IMPLICIT, XS_PARAM, XS_RATES),
    T_("Integration", XS_AREA, XS_PARTS, XS_SUBST, XS_INTGIVEN, XS_DE),
    T_("Circles and Vectors", XS_CIRCLE, XS_VECT, XS_VLINE, XS_SHAPE),
    T_("Models and Iteration", XS_MODEL, XS_FIT, XS_P3MODEL, XS_ROOT, XS_PERR),
    T_("Probability", XS_COND, XS_P3TABLE, XS_P3PICK, XS_VENN, XS_P3VENN, XS_TABLE, XS_PROFIT, XS_JOINT, XS_FDRV),
    T_("Distributions, Tests", XS_NORMAL, XS_BDIST, XS_NAPPROX, XS_BOTH, XS_BTEST, XS_NTEST, XS_CORR),
    T_("Data and Histograms", XS_P3DATA, XS_P3LDS, XS_HIST, XS_HCURVE),
    T_("Motion, Projectiles", XS_SUVAT, XS_VTGRAPH, XS_STAGES, XS_PROJ, XS_VARACC, XS_VMOVE),
    T_("Forces and Moments", XS_FMA, XS_SLOPE, XS_CONNECT, XS_MOMENTS, XS_LADDER, XS_STRINGS, XS_ASSUME),
    T_("Further: Complex Numbers", XS_FZ, XS_FZEQ, XS_FLOCI, XS_FPGON, XS_FDM, XS_FWPL),
    T_("Further: Matrices, Planes", XS_FMAT, XS_FPLANES, XS_FVEC, XS_FCROSS, XS_FDIR, XS_FEIG, XS_FDET, XS_FTRM,
        XS_FCH),
    T_("Further: Induction", XS_FINDSUM, XS_FINDDIV, XS_FINDMAT, XS_FINDSEQ, XS_FINDDER),
    T_("Further: Algebra and Series", XS_FROOTS, XS_FINEQ, XS_FSUM, XS_FCIS, XS_FMAC, XS_FTAY, XS_FLIM, XS_FHYP,
        XS_FHFN),
    T_("Further: Curves, Surfaces", XS_FPOLAR, XS_FRAT, XS_FCON, XS_FCNB, XS_FSURF),
    T_("Further: Integration", XS_FINT, XS_FARC, XS_FRED, XS_FTAN, XS_FLBN),
    T_("Further: Differential Eqns", XS_FDE, XS_FSYS, XS_FOSC, XS_FDSB, XS_FDSR),
    T_("Further: Number and Groups", XS_FREC, XS_FHCF, XS_FMOD, XS_FPOW, XS_FBASE, XS_FDIV, XS_FCNT, XS_FGRP, XS_FBIN),
    T_("Further: Numerical Methods", XS_FSIMP, XS_FEUL, XS_NITR, XS_NSEQ, XS_NQUA, XS_NDIF, XS_NPOL, XS_NERR),
    T_("Further: Distributions", XS_FPOIS, XS_FGEO, XS_FUNIF, XS_FPDF, XS_FEXPO, XS_FLIN, XS_SPGF, XS_FGROUP, XS_FSIM),
    T_("Further: Tests, Intervals", XS_FCI, XS_FMEAN, XS_FCHI, XS_FGOF, XS_FPTEST, XS_SVAR, XS_STWO, XS_SRANK,
        XS_SESTM, XS_FSAY),
    T_("Further: Correlation", XS_FREG, XS_FRSS, XS_FEST, XS_FSPEAR),
    T_("Further: Momentum", XS_MCOL, XS_MOBL, XS_MWALL, XS_MSUC, XS_MIMP),
    T_("Further: Energy, Springs", XS_MWE, XS_MPOW, XS_MBLK, XS_MSPR, XS_MSHM),
    T_("Further: Circles, Centres", XS_MHC, XS_MVC, XS_MCOMP, XS_MCOMC, XS_MTOP),
    T_("Further: Forces and Motion", XS_MPT, XS_MCPL, XS_MROD, XS_MPEG, XS_MIPL, XS_MTRJ, XS_MVEC, XS_MVF, XS_MAIR,
        XS_MDIM, XS_MSAY),
    T_("Further: Discrete", XS_DISCR),
#undef T_
};
#define TOPICS (int)(sizeof topics / sizeof *topics)

/* one screen's list: its rows, the one lit, the first one shown */
typedef struct { uint8_t row[TOPICS > 24 ? TOPICS : 24]; int n, sel, top; } qlist_t;
static qlist_t tops, types;
static int topic_was = -1;              /* the one that types' lit row is of */
static int topic = -1;                  /* the one that is open; -1: the topics are on the screen */

/* a name without its "Further: ", in the language on show ("Verder: " there): the row that opened the topic said it */
static char const *further_cut(char const *s)
{
    if(strncmp(s, "Further: ", 9)) return s;
    if(lang_cur == LANG_EN) return s + 9;
    static char cut[2][64];     /* (a row and the title) */
    static int which;
    char const *c = strchr(TR(s), ':');
    if(!c) return TR(s);
    while(*++c == ' ') {}
    char *t = cut[which ^= 1];
    snprintf(t, sizeof *cut, "%s", c);
    /* a capital letter now begins it: a-z, or Casio's e6 xx, whose capital is e5 xx */
    if(*t >= 'a' && *t <= 'z') *t -= 32;
    else if((uint8_t)*t == 0xe6 && (uint8_t)t[1] < 0x20) *t = (char)0xe5;
    return t;
}

/* a type's name in its topic. One that would run into its picture is cut at its colon ("Largest or Smallest: Area, Volume") */
static char const *name_of(int k)
{
    static char t[48];
    char const *s = xq_solve_name(k), *c;
    s = topic >= 0 && !strncmp(topics[topic].name, "Further: ", 9) ? further_cut(s) : TR(s);
    c = strchr(s, ':');
    if(!c || c - s >= (int)sizeof t || 18 + os_text_width(OSF_MENU, s) <= at_right(293)) return s;
    memcpy(t, s, c - s);
    t[c - s] = 0;
    return t;
}

/* the types of topic g that the exam board has (xs_hidden: another tool does that one's job): how many, and into row[] */
static int types_of(int g, uint8_t *row)
{
    int n = 0;
    for(int i = 0; i < topics[g].n; i++) {
        int t = topics[g].t[i];
        if(t < xs_shown() && !xs_hidden(t)) { if(row) row[n] = (uint8_t)t; n++; }
    }
    return n;
}
static void fill(void)
{
    uint8_t row[sizeof types.row];
    tops.n = 0;
    for(int g = 0; g < TOPICS; g++) if(types_of(g, row)) tops.row[tops.n++] = (uint8_t)g;
    if(tops.sel >= tops.n) tops.sel = tops.top = 0;             /* (the exam board was changed) */
    if(topic >= 0 && !(types.n = types_of(topic, types.row))) topic = -1;
    if(types.sel >= types.n) types.sel = types.top = 0;
}
static int first_of(int g) { uint8_t row[sizeof types.row]; types_of(g, row); return row[0]; }

/* type t lit in its topic, and the topic lit in the topics; inside: the topic is open */
static void go_to(int t, bool inside)
{
    t = xs_kept(t);
    for(int g = 0; g < TOPICS; g++) for(int i = 0; i < topics[g].n; i++) if(topics[g].t[i] == t) {
        topic = topic_was = g;
        fill();
        for(int r = 0; r < tops.n; r++) if(tops.row[r] == g) tops.sel = r;
        for(int r = 0; r < types.n; r++) if(types.row[r] == t) types.sel = r;
        if(!inside || types.n < 2) topic = -1;
        return;
    }
}

static void draw(void)
{
    fill();
    qlist_t *l = topic >= 0 ? &types : &tops;
    eq_blank();
    char const *title = topic >= 0 ? further_cut(topics[topic].name) : "Question";       /* (21 characters fit) */
    eq_put(0, 24, OSF_MATH, EQ_BLUE, title);
    if(l->sel < l->top) l->top = l->sel;
    if(l->sel > l->top + 2) l->top = l->sel - 2;
    if(l->top > l->n - 3) l->top = l->n > 3 ? l->n - 3 : 0;
    /* Full Screen has room for the next row's first lines, over the tabs: its picture's, its name is lower */
    for(int r = 0; r < 3 + os_full_screen && l->top + r < l->n; r++) {
        int k = l->row[l->top + r], y = 48 + 48 * r, t = topic >= 0 ? k : first_of(k);
        bool s = l->top + r == l->sel;
        if(s) {
            eq_bar(0, y, list_end(l->n > 3), y + 47, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(l->n > 3), FR_Y + y + 47);
        }
        if(r < 3) eq_put(18, y + 15, OSF_MENU, s ? OS_WHITE : OS_BLACK, topic >= 0 ? name_of(k) : topics[k].name);
        if(!pic[t] || !logo_q_draw(pic[t] - 1, FR_X + at_right(295), FR_Y + y, s))
            qpic_draw_large(t, FR_X + at_right(303), FR_Y + y + 2, s);
    }
    if(l->n > 3) {
        int y0 = 48 + 144 * l->top / l->n, y1 = 48 + 144 * (l->top + 3) / l->n - 1;
        eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
        eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    }
    eq_tab_bar(TB_TYPE);
    eq_tab_name("Setup");       /* the second tab is the type's Setup, as the Solver's */
}

/* the letters' keys (A-Z with ALPHA): any of them starts the search by words */
static bool letter_key(int k)
{
    static int const keys[] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN,
        K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(unsigned i = 0; i < sizeof keys / sizeof *keys; i++) if(keys[i] == k) return true;
    return false;
}

int question_pick(int last, bool inside)
{
    LATE(solve);
    if(last >= 0 && last < xs_shown()) go_to(last, inside);
    else topic = -1;
    key_wait_release();
    PART_QUIET(qbig);                    /* the pictures (qpics_big.c) */
    while(1) {
        draw();
        dupdate();
        int k = key_wait(), got = -4;
        qlist_t *l = topic >= 0 ? &types : &tops;
        if(k == K_HOME) got = -2;
        else if(k == K_AC) got = -1;
        else if(k == K_BACK || k == K_PREVTAB) { if(topic >= 0) topic = -1; else got = -1; }
        else if(k == K_UP || k == K_DOWN) l->sel = list_step(k, l->sel, l->n);     /* V200HOLD: a held key stops at the end */
        else if(k == K_PGDOWN) { l->sel += 3; if(l->sel >= l->n) l->sel = l->n - 1; page_on(k, l->sel, l->n); }
        else if(k == K_PGUP) { l->sel -= 3; if(l->sel < 0) l->sel = 0; page_on(k, l->sel, l->n); }
        else if(k == K_OK || k == K_EXE || k == K_RIGHT || k == K_NEXTTAB) {
            if(topic >= 0) got = types.row[types.sel];
            else if(types_of(tops.row[tops.sel], NULL) == 1) got = first_of(tops.row[tops.sel]);
            else {
                if(topic_was != tops.row[tops.sel]) types.sel = types.top = 0;      /* (the topic left last keeps its row) */
                topic = topic_was = tops.row[tops.sel];
            }
        }
        else if(letter_key(k)) {
            /* the search by words, over this screen (with ALPHA before it or not: no letter's key does anything else here) */
            int t = catalog_solve_pick(draw, topic >= 0 ? types.row[types.sel] : first_of(tops.row[tops.sel]), k);
            if(t >= 0) { go_to(t, true); got = t; }
            else if(t == -2) got = -3;          /* a row of HOME's search (catalog.h) */
        }
        if(got != -4) {
            qpic_free();
            if(got >= 0) key_wait_release();
            return got;
        }
    }
}
