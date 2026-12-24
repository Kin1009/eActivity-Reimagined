/* CG100+: Question (HOME's M cell, Solve a Question). The types of question as a full screen, in the
   Equation app's Type style: "Question" blue in the maths font at (0, 24), three 48-row items from row 48
   (name in the menu font at x 18, row + 15; a picture at the right from x 295), the lit item a bar to
   list_end, a scroll bar by rows, the Type | Setup tabs. EXE, OK, RIGHT or NEXT TAB opens the type's
   Setup (x_eqx.c, its Setup | Result tabs); BACK there comes back here. A letter's key opens the
   search by the question's words. The pictures are CG100+'s own
   (logos.h), in the order of XS_. */
#include "os.h"
#include "theme.h"
#include "eqapp.h"
#include "catalog.h"
#include "x_eqx.h"
#include "x_solve.h"
#include "logos.h"
#include <string.h>

/* the picture of each type (logos.h: the 56 drawn so far, in the order the types had then); a type that came later
   has the picture of the nearest one */
static uint8_t const pic[XS_N] = {
    [XS_STAT] = 0, [XS_TANGENT] = 1, [XS_AREA] = 2, [XS_TRIG] = 3, [XS_PFRAC] = 4, [XS_BINOM] = 5, [XS_PARTS] = 6,
    [XS_SUBST] = 7, [XS_ROOT] = 8, [XS_VECT] = 9, [XS_IMPLICIT] = 10, [XS_PARAM] = 11, [XS_RFORM] = 12,
    [XS_TRIANGLE] = 13, [XS_SECTOR] = 14, [XS_DE] = 15, [XS_RATES] = 16, [XS_MODEL] = 17, [XS_OPT] = 18,
    [XS_CIRCLE] = 19, [XS_CHORD] = 20, [XS_PERR] = 21, [XS_SEQ] = 22, [XS_BTEST] = 23, [XS_NTEST] = 24, [XS_COND] = 25,
    [XS_NORMAL] = 26, [XS_BDIST] = 27, [XS_CORR] = 28, [XS_SUVAT] = 29, [XS_SLOPE] = 30, [XS_MOMENTS] = 31,
    [XS_PROJ] = 32, [XS_VARACC] = 33, [XS_FMA] = 34, [XS_CONNECT] = 35, [XS_NAPPROX] = 36, [XS_LADDER] = 37,
    [XS_STAGES] = 38, [XS_VLINE] = 39, [XS_VENN] = 40, [XS_TABLE] = 41, [XS_BOTH] = 42, [XS_PROFIT] = 43,
    [XS_JOINT] = 44, [XS_HIST] = 45, [XS_HCURVE] = 46, [XS_IMAGE] = 47, [XS_EFUNC] = 48, [XS_FIT] = 49, [XS_CROSS] = 50,
    [XS_TERMS] = 51, [XS_RECUR] = 52, [XS_ELOGS] = 53, [XS_EPROOF] = 54, [XS_WAVE] = 55, [XS_VTGRAPH] = 29,
    [XS_FUNC] = 48, [XS_DISC] = 50, [XS_PROOF] = 54, [XS_INTGIVEN] = 2, [XS_ASSUME] = 35, [XS_FACTOR] = 4,
    [XS_VMOVE] = 9, [XS_STRINGS] = 37, [XS_LOGS] = 53, [XS_SHAPE] = 9, [XS_TRANS] = 47, [XS_P3TABLE] = 41,
    [XS_P3PICK] = 25, [XS_P3VENN] = 40, [XS_P3DATA] = 45, [XS_P3MODEL] = 49, [XS_P3LDS] = 45, [XS_FZ] = 19,
    [XS_FZEQ] = 50, [XS_FPGON] = 19, [XS_FLOCI] = 19, [XS_FMAT] = 41, [XS_FPLANES] = 9, [XS_FVEC] = 9, [XS_FCROSS] = 9,
    [XS_FPOLAR] = 11, [XS_FINDDIV] = 54, [XS_FINDSUM] = 54, [XS_FINDMAT] = 54, [XS_FINDSEQ] = 54, [XS_FINDDER] = 54,
    [XS_FSUM] = 22, [XS_FCIS] = 22, [XS_FMAC] = 5, [XS_FROOTS] = 50, [XS_FDE] = 15, [XS_FSYS] = 15, [XS_FINT] = 2,
    [XS_FDM] = 3, [XS_FHYP] = 50, [XS_FCI] = 26, [XS_FMEAN] = 24, [XS_FCHI] = 41, [XS_FGOF] = 45, [XS_FREG] = 28,
    [XS_FEST] = 28, [XS_FSPEAR] = 28, [XS_FLIN] = 42, [XS_FUNIF] = 45, [XS_FPDF] = 46, [XS_FDRV] = 43, [XS_FPOIS] = 27,
    [XS_FGEO] = 27, [XS_FGROUP] = 44, [XS_FSIM] = 44, [XS_FSAY] = 54, [XS_MDIM] = 54, [XS_MCOL] = 34, [XS_MOBL] = 34,
    [XS_MWALL] = 32, [XS_MIMP] = 34, [XS_MPOW] = 34, [XS_MWE] = 30, [XS_MBLK] = 35, [XS_MHC] = 19, [XS_MVC] = 19,
    [XS_MCOMP] = 31, [XS_MCOMC] = 31, [XS_MTOP] = 30, [XS_MPT] = 34, [XS_MCPL] = 31, [XS_MROD] = 37, [XS_MIPL] = 32,
    [XS_MTRJ] = 32, [XS_MSPR] = 35, [XS_MSHM] = 55, [XS_MVEC] = 9, [XS_MVF] = 33, [XS_MPEG] = 37, [XS_MAIR] = 32,
    [XS_MSAY] = 54,
};

static int qsel, qtop;

/* the type's name; one that would run into its picture is cut at its colon ("Largest or Smallest: Area, Volume") */
static char const *name_of(int k)
{
    static char t[48];
    char const *s = xq_solve_name(k), *c = strchr(s, ':');
    if(!c || c - s >= (int)sizeof t || 18 + os_text_width(OSF_MENU, s) <= at_right(293)) return s;
    if(!strncmp(s, "Further: ", 9)) return s + 9;
    memcpy(t, s, c - s);
    t[c - s] = 0;
    return t;
}

/* the order on the screen: pure, then statistics, then mechanics (sforms' own order) */
static uint8_t list[XS_N], nlist;      /* the types this exam board has (xs_hidden: another tool does that one's job) */
static int nq(void)
{
    nlist = 0;
    for(int t = 0; t < xs_shown(); t++) if(!xs_hidden(t)) list[nlist++] = (uint8_t)t;
    return nlist;
}
static void go_to(int t)               /* the row of type t */
{
    t = xs_kept(t);
    for(int i = nq(); i-- > 0;) if(list[i] == t) qsel = i;
}

static void draw(void)
{
    eq_blank();
    eq_put(0, 24, OSF_MATH, EQ_BLUE, "Question");
    int n = nq();
    if(qsel >= n) qsel = qtop = 0;          /* (the exam board was changed) */
    if(qsel < qtop) qtop = qsel;
    if(qsel > qtop + 2) qtop = qsel - 2;
    for(int r = 0; r < 3 && qtop + r < n; r++) {
        int k = list[qtop + r], y = 48 + 48 * r;
        bool s = qtop + r == qsel;
        if(s) {
            eq_bar(0, y, list_end(true), y + 47, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(true), FR_Y + y + 47);
        }
        eq_put(18, y + 15, OSF_MENU, s ? OS_WHITE : OS_BLACK, name_of(k));
        logo_draw(LOGO_Q + pic[k], FR_X + at_right(295), FR_Y + y, s);
    }
    int y0 = 48 + 144 * qtop / n, y1 = 48 + 144 * (qtop + 3) / n - 1;
    eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
    eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    eq_tab_bar(TB_TYPE);
    /* the second tab is the type's Setup (as the Solver's: "Setup" written over "Unknowns") */
    int w0 = os_text_width(OSF_MENU, "Unknowns"), w = os_text_width(OSF_MENU, "Setup");
    eq_bar(233, at_bottom(195), 233 + w0 - 1, at_bottom(212), OS_BLACK);
    eq_put(233 + (w0 - w) / 2, at_bottom(195), OSF_MENU, OS_WHITE, "Setup");
}

/* the letters' keys (A-Z with ALPHA): any of them starts the search by words */
static bool letter_key(int k)
{
    static int const keys[] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN,
        K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(unsigned i = 0; i < sizeof keys / sizeof *keys; i++) if(keys[i] == k) return true;
    return false;
}

int question_pick(int last)
{
    if(last >= 0 && last < xs_shown()) go_to(last);
    key_wait_release();
    while(1) {
        draw();
        dupdate();
        int k = key_wait(), n = nq();
        if(k == K_HOME) return -2;
        if(k == K_BACK || k == K_AC || k == K_PREVTAB) return -1;
        if(k == K_UP) qsel = (qsel + n - 1) % n;
        else if(k == K_DOWN) qsel = (qsel + 1) % n;
        else if(k == K_PGDOWN) { qsel += 3; if(qsel >= n) qsel = n - 1; }
        else if(k == K_PGUP) { qsel -= 3; if(qsel < 0) qsel = 0; }
        else if(k == K_OK || k == K_EXE || k == K_RIGHT || k == K_NEXTTAB) { key_wait_release(); return list[qsel]; }
        else if(letter_key(k)) {
            /* the search by words, over this screen (with ALPHA before it or not: no letter's key does anything else here) */
            int t = catalog_solve_pick(draw, list[qsel], k);
            if(t >= 0) { go_to(t); key_wait_release(); return t; }
            if(t == -2) return -3;          /* a row of HOME's search (catalog.h) */
        }
    }
}
