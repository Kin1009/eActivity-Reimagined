/* V110SEARCH: HOME's search, the rows only HOME lists (homesearch.h) and how each opens. The scores
   and the order are catalog.c's (search_fill); this file is the data and the doors. */
#include "os.h"
#include "homesearch.h"
#include "board.h"
#include "usblink.h"
#include "casapp.h"
#include "apps.h"
#include "distmath.h"
#include "stattests.h"
#include "statmath.h"
#include "x_eqx.h"
#include "x_solve.h"
#include "x_formula.h"
#include "x_freebody.h"
#include "help.h"
#include "catalog.h"
#include "cudb.h"
#include "parts.h"
#include "usblink.h"
#include "settings.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* Statistics' own numbers (stat.c): ST_CALC, ST_TEST; C_1VAR, C_REG0 */
#define ST_CALC 0
#define ST_TEST 2
#define ST_INTERVAL 3
#define C_1VAR 0
#define C_REG0 2

/* Each row: "Name  Where" (the part after two spaces says where it is; a row too wide shows its name
   alone), the words that find it besides its name (whole words, their stems, or the start of a word of
   5 letters or more: catalog.c find_in), and its door. The apps that are not built yet are found by
   their name only: their page says they are coming, and no topic word should lead there. Words are
   AQA's (7357 A-level, 8300 GCSE) as the questions print them. */
hs_row_t const hs_rows[] = {
    /* every HOME app (Exam Mode is not CG100+'s to open) */
    { "Calculate", "calculator arithmetic compute fraction percentage index indices surd standard form", HS_APP, 0, 0, 0 },
    { "Equation", "simultaneous polynomial quadratic cubic quartic roots unknowns", HS_APP, 0, 1, 0 },
    { "Distribution", "probability binomial normal", HS_APP, 0, 2, 0 },
    { "Statistics", "stats data list regression scatter correlation mean median mode average quartile "
      "frequency histogram boxplot cumulative sample", HS_APP, 0, 3, 0 },
    { "Graph&Table", "plot plotting sketch draw function curve trace asymptote", HS_APP, 0, 4, 0 },
    { "Num Ineq", "inequality inequalities", HS_APP, 0, 5, 0 },
    { "Recursion", "recurrence sequence nth term", HS_APP, 0, 6, 0 },
    { "Conic Graphs", "conic conics parabola hyperbola ellipse focus foci directrix eccentricity", HS_APP, 0, 7, 0 },
    { "3D Graph", "3d three dimensional dimensions surface", HS_APP, 0, 8, 0 },
    { "Dyna Graph", "dynamic vary varying family coefficient", HS_APP, 0, 9, 0 },
    { "Spreadsheet", "cell sheet excel", HS_APP, 0, 10, 0 },
    { "Periodic Table", "periodic element elements chemistry atomic atom database", HS_APP, 0, 11, 0 },
    { "Python", "program programs programming code coding script turtle", HS_APP, 0, 12, 0 },
    { "Base-N", "base binary hexadecimal hex octal denary bits twos complement", HS_APP, 0, 13, 0 },
    { "Financial", "finance", HS_APP, 0, 14, 0 },
    { "Geometry", "construct construction constructions compass ruler bisector perpendicular midpoint locus polygon "
      "transformation transformations reflection rotation enlargement translation", HS_APP, 0, 15, 0 },
    { "Prob Sim", "probability simulation dice die coin spinner card marble", HS_APP, 0, 16, 0 },
    { "Memory", "storage backup rename delete free space", HS_APP, 0, 17, 0 },
    { "System", "settings setup version", HS_APP, 0, 18, 0 },
    { "E-CON5", "econ", HS_APP, 0, 20, 0 },

    /* HOME's cells that are not Casio's apps, and the constants' place in Catalog */
    { "Physical Constants  CATALOG", "constant physics", HS_DB, 0, 1, 0 },
    { "My files  eActivity", "note document picture photo pdf own revision", HS_DB, 0, 2, 0 },
    { "eActivity", "notes page pages", HS_DB, 0, 2, 0 },

    /* Equation's types: Casio's three, then CG100+'s that no topic row below opens */
    { "Simultaneous  Equation", "linear unknowns", HS_EQN, 0, 0, 0 },
    { "Polynomial  Equation", "quadratic cubic quartic roots", HS_EQN, 0, 1, 0 },
    { "Solver  Equation", "rearrange subject", HS_EQN, 0, 2, 0 },
    { "Simultaneous (Curves)  Equation", "intersection curve meet any system equations", HS_XEQ, 0, 1, 0 },
    { "Differential Equation  Equation", "separable separate variables", HS_XEQ, 0, 6, 0 },

    /* Statistics: the tests AQA asks for, and the regression line y = a + bx */
    { "Binomial Test  Statistics", "hypothesis significance critical region", HS_STAT, 0, ST_TEST, SK_BINOM },
    { "1-Sample Z Test  Statistics", "normal mean hypothesis significance", HS_STAT, 0, ST_TEST, SK_Z1 },
    { "Regression  Statistics", "line best fit least squares linear", HS_STAT, 0, ST_CALC, C_REG0 + REG_ABX },

    /* the Formula Solver (Equation > TOOLS): its menu, and the forms no Solve a Question type does (rule 2: the
       SUVAT, projectile, friction, moments, triangle and sector forms are Solve a Question's types, which
       give the working too, so search lists those) */
    { "Formula Solver  Equation TOOLS", "formulas", HS_FMENU, 0, 0, 0 },
    { "Free Body  Formula Solver", "diagram force resolve resolving resultant", HS_FREEBODY, 0, 0, 0 },
    { "Normal: Find x, P, \xe6\x4b or \xe6\x51  Formula Solver", "unknown inverse mean standard deviation",
      HS_FORM, 0, XF_NORMAL1, 0 },
    { "Normal: Find \xe6\x4b and \xe6\x51  Formula Solver", "unknown mean standard deviation", HS_FORM, 0, XF_NORMAL2, 0 },

    /* Calculate > TOOLS forms the topic rows do not open */
    { "R Form  Calculate TOOLS", "rsin rcos harmonic express", HS_CALCF, 0, 2, -1 },
    { "Identity Check  Show That", "identities", HS_CALCF, 0, 2, 1 },
    { "Open Help  System > CG100+", "manual", HS_HELP, 0, 0, 0 },        /* (V200ONB: only while CG100+ Help is on: hs_gone) */

    /* V110FIN: Financial's calculations (GCSE's compound interest and depreciation too), after every other row */
    { "Compound Interest  Financial", "savings investment invest invested loan mortgage repayment annuity growth decay", HS_FIN, 0, 1, 0 },
    { "Simple Interest  Financial", "savings investment invest invested loan", HS_FIN, 0, 0, 0 },
    /* (CRITDATAFIX: named as their cards are; Casio's names find them too) */
    { "Loan Payments  Financial", "amortization amortisation loan mortgage repayment balance", HS_FIN, 0, 3, 0 },
    { "Convert Rates  Financial", "convert conversion apr aer effective interest", HS_FIN, HSF_KEYS, 4, 0 },
    { "Cost and Profit  Financial", "cost price sell selling profit margin", HS_FIN, 0, 5, 0 },
    { "Depreciation  Financial", "depreciate depreciates", HS_FIN, 0, 7, 0 },
    { "Days and Dates  Financial", "days between dates date calendar calculation", HS_FIN, 0, 6, 0 },
    { "Cash Flow  Financial", "npv irr net present value payback investment", HS_FIN, 0, 2, 0 },
    { "Bonds  Financial", "bond yield coupon calculation", HS_FIN, 0, 8, 0 },

    /* catalog.c's topic rows that open their screen from HOME (they say where it is from Calculate) */
    { "Normal  Distribution", "", HS_DIST, HSF_OVERRIDE, D_NORMAL, 0 },
    { "Binomial  Distribution", "", HS_DIST, HSF_OVERRIDE, D_BINOMIAL, 0 },
    { "Discrete  Distribution", "", HS_XDIST, HSF_OVERRIDE, 0, 0 },
    { "Hypothesis Test", "", HS_STAT, HSF_OVERRIDE, ST_TEST, -1 },
    { "Mean, SD, quartiles  1-Variable", "", HS_STAT, HSF_OVERRIDE, ST_CALC, C_1VAR },
    { "1-Variable: frequencies in List 2", "", HS_STAT, HSF_OVERRIDE, ST_CALC, C_1VAR },

    /* V110G3D: 3D Graph's templates (last: a topic's own rows come before them) */
    { "3D Line  3D Graph", "vector", HS_G3D, 0, 0, 0 },
    { "3D Plane  3D Graph", "vector", HS_G3D, 0, 1, 0 },
    { "3D Sphere  3D Graph", "", HS_G3D, 0, 2, 0 },
    { "3D Cylinder  3D Graph", "", HS_G3D, 0, 3, 0 },
    { "3D Cone  3D Graph", "", HS_G3D, 0, 4, 0 },

    /* V200KINFIX: the cable (last, as every new row: a novice's words find the maths first) */
    { "Link", "usb cable connect connection transfer computer", HS_LINK, 0, -1, 0 },
    { "USB Flash  Link", "usb cable connect drive transfer computer files", HS_LINK, 0, 0, 0 },
    { "Screen Receiver  Link", "usb cable connect computer projector mirror receive", HS_LINK, 0, 2, 0 },
    /* Link's other rows, lit there: what is under them isn't started by a search */
    { "OS Update  Link", "", HS_LINK, 0, LINK_LIT + 1, 0 },
    { "When plugged in  Link", "remote", HS_LINK, 0, LINK_LIT + 3, 0 },
    /* V200UX: HOME's TOOLS has it; who looks for the way out types it */
    { "Exit CG100+  HOME TOOLS", "exit quit leave close stop", HS_EXIT, 0, 0, 0 },

    /* CRITDATAFIX: Statistics' other tests and intervals. Only for a word of their own (HSF_KEYS): not under TEST, LINE or SUITABLE INTERVAL */
#define T_(name, keys, k) { name "  Statistics", keys, HS_STAT, HSF_KEYS, ST_TEST, k }
#define I_(name, keys, k) { name "  Statistics", keys, HS_STAT, HSF_KEYS, ST_INTERVAL, k }
    T_("\xe6\x56\xe5\xc2 Goodness of Fit Test", "chi goodness", SK_GOF),
    T_("\xe6\x56\xe5\xc2 Two-Way Test", "chi association contingency", SK_TW),
    T_("ANOVA", "anova analysis", SK_ANOVA),
    T_("1-Sample t Test", "student sample", SK_T1),
    T_("2-Sample t Test", "student sample", SK_T2),
    T_("LinearReg t Test", "student", SK_LR),
    T_("2-Sample F Test", "sample", SK_F),
    T_("2-Sample Z Test", "sample", SK_Z2),
    T_("1-Prop Z Test", "prop", SK_P1),
    T_("2-Prop Z Test", "prop", SK_P2),
    I_("1-Sample Z Interval", "confidence", SK_IZ1),
    I_("1-Sample t Interval", "confidence student", SK_IT1),
    I_("2-Sample Z Interval", "confidence", SK_IZ2),
    I_("2-Sample t Interval", "confidence student", SK_IT2),
    I_("1-Prop Z Interval", "confidence", SK_IP1),
    I_("2-Prop Z Interval", "confidence", SK_IP2),
#undef T_
#undef I_
    { "CAS  App", "cas algebra symbolic giac laplace fourier", HS_CAS, HSF_KEYS, 0, 0 },      /* V210CAS: by one of these alone (catalog.c: not before "cas" is whole) */
};
int const hs_nrows = (int)(sizeof hs_rows / sizeof *hs_rows);

int hs_override(char const *label)
{
    for(int i = 0; i < hs_nrows; i++)
        if((hs_rows[i].flags & HSF_OVERRIDE) && !strcmp(hs_rows[i].label, label)) return i;
    return -1;
}

//--- The physical constants (dbconst.c, OS 02.20's order: CODATA 2022) -------------

/* each: its name, then the words that find it besides its name (one string: no table of pointers) */
static char const cdata[] =
    "Speed of light\0c light velocity vacuum\0"
    "Magnetic constant\0mu0 permeability vacuum\0"
    "Electric constant\0epsilon0 permittivity vacuum\0"
    "Impedance of vacuum\0z0\0"
    "Gravitational constant\0g newton\0"
    "Planck constant\0h\0"
    "Reduced Planck constant\0hbar\0"
    "Planck mass\0\0"
    "Planck length\0\0"
    "Planck time\0\0"
    "Elementary charge\0e charge electron proton\0"
    "Magnetic flux quantum\0flux\0"
    "Conductance quantum\0\0"
    "Josephson constant\0\0"
    "Von Klitzing constant\0\0"
    "Bohr magneton\0\0"
    "Nuclear magneton\0\0"
    "Fine-structure constant\0alpha\0"
    "Rydberg constant\0\0"
    "Bohr radius\0\0"
    "Electron mass\0\0"
    "Electron magnetic moment\0\0"
    "Muon mass\0\0"
    "Muon magnetic moment\0\0"
    "Tau mass\0\0"
    "Proton mass\0\0"
    "Proton magnetic moment\0\0"
    "Neutron mass\0\0"
    "Neutron magnetic moment\0\0"
    "Avogadro constant\0na mole\0"
    "Atomic mass constant\0u amu unified\0"
    "Faraday constant\0\0"
    "Molar gas constant\0r gas ideal\0"
    "Boltzmann constant\0k\0"
    "Molar volume of ideal gas\0volume molar\0"
    "Stefan-Boltzmann constant\0sigma radiation\0"
    "Josephson constant (1990)\0\0"
    "Von Klitzing constant (1990)\0\0"
    "Standard gravity\0g gravity acceleration free fall\0";
static char const *cstr(int k)
{
    static int at;                          /* V103PERF: (they are asked for in a row: on from the one before, not from the first each time) */
    static char const *s = cdata;
    if(k < at) { at = 0; s = cdata; }
    for(; at < k; at++) s += strlen(s) + 1;
    return s;
}
char const *hs_const_name(int i) { return i >= 0 && i < HS_NCONST ? cstr(2 * i) : ""; }
char const *hs_const_keys(int i) { return i >= 0 && i < HS_NCONST ? cstr(2 * i + 1) : ""; }

//--- My files: the titles, read once while the search is open --------------------------------------------

static char **ftitle;
static int nfile = -1;
int hs_files(void)
{
    if(nfile < 0) nfile = cudb_search_titles(&ftitle);
    return nfile < 0 ? 0 : nfile;            /* (-1: a key came first; read at the next letter) */
}
char const *hs_file_title(int i) { return i >= 0 && i < nfile && ftitle ? ftitle[i] : ""; }
void hs_files_forget(void)
{
    free(ftitle);                           /* (one block: cudb_search_titles) */
    ftitle = NULL;
    nfile = -1;
}

//--- Words ----------------------------------------------------------------------------------------------

/* AQA's and students' short forms, where the index has the long one (a word is replaced, then searched) */
static struct { char const *w, *to; } const syn[] = {
    { "sd", "standard deviation" }, { "stdev", "standard deviation" }, { "stddev", "standard deviation" },
    { "hcf", "gcd" }, { "gcf", "gcd" }, { "tp", "turning point" }, { "sohcahtoa", "trigonometry" },
    { "pmf", "discrete" }, { "pdf", "pdf" }, { "nth", "nth" },
};
char const *hs_synonym(char const *w)
{
    for(unsigned i = 0; i < sizeof syn / sizeof *syn; i++) if(!strcmp(w, syn[i].w)) return syn[i].to;
    return NULL;
}

//--- Edexcel's questions (9MA0) ---------------------------------------------------------------------------

/* With the board on Edexcel: words its questions use, and the rows that answer them, put first in this order
   (catalog.c board_first: after means[] and clues[], so only what those two leave out is here). "words|not", and more after
   a ';': each of words starts a word of the search (one letter: that letter alone), none of not does; a leading '=': and
   the search has no other word but fillers. An entry below another wins. Rows: a type of Solve a Question, or a row by its label (L_).
   The misspelling check knows all words here (typo_scan): write them whole. Statistics, pure and mechanics use the same
   words for different things (normal, range, parallel): the rows then hold one of each */
#define NONE HS_NONE
enum { L_SOLVE = HS_LABEL, L_DIFF, L_INT, L_SIMULT, L_FACTOR, L_SHOW, L_FNRANGE, L_INVERSE, L_COMPSQ, L_CIRCLE, L_LIMIT,
    L_DEPROP, L_PCART, L_PDIFF, L_IMPL, L_NPROOF, L_LINES, L_ARITH, L_GEOM, L_TRAP, L_POLY, L_CURVES, L_SMALL, L_GRAPH,
    L_KEYPTS, L_LDS, L_WORDS, L_PMCC, L_REGR, L_DISCRETE, L_VENN, L_SUMS, L_POPN, L_COMPOUND, L_AMORT, L_VRATIO,
    L_PROBSIM, L_COSEC, L_SIMPLIFY, L_QUADTP, L_ANGLE, L_NEWTON, L_EXPAN, L_STDATA, L_SAMPLING, EDX_END };
#define EDX(E) \
    E("show equation", L_SHOW, XS_TRIG, XS_TERMS) \
    E("constant found", L_SHOW, XS_PFRAC, L_DIFF) \
    E("=cosec", L_COSEC, XS_TRIG, L_SHOW) \
    E("=sin cos", XS_TRIG, XS_RFORM, L_SHOW) \
    E("show tan;=sin tan", XS_TRIG, L_SHOW, NONE) \
    E("=radius", XS_CIRCLE, XS_SECTOR, XS_RATES) \
    E("=degree", XS_TRIG, L_ANGLE, NONE) \
    E("angle radians", XS_SECTOR, XS_TRIG, NONE) \
    E("=radians", XS_SECTOR, XS_TRIG, L_ANGLE) \
    E("size angle", XS_TRIANGLE, XS_SECTOR, XS_VECT) \
    E("angle abc;cos abc", XS_TRIANGLE, XS_VECT, L_ANGLE) \
    E("ab bc", XS_VECT, XS_TRIANGLE, NONE) \
    E("obtuse", XS_TRIG, XS_TRIANGLE, NONE) \
    E("small angle", L_SMALL, XS_STAT, NONE) \
    E("overestimate;underestimate", XS_BINOM, L_TRAP, NONE) \
    E("estimate value", XS_BINOM, XS_MODEL, L_TRAP) \
    E("estimate integral;estimate integration", XS_BINOM, L_TRAP, NONE) \
    E("area under", XS_AREA, L_TRAP, XS_HCURVE) \
    E("cut axis|circle", L_LINES, XS_CIRCLE, XS_PARAM) \
    E("all point", XS_PARAM, L_PCART, NONE) \
    E("parametric", XS_PARAM, L_PDIFF, L_PCART) \
    E("=tangent", XS_TANGENT, XS_PARAM, XS_IMPLICIT) \
    E("=normal", XS_NORMAL, XS_TANGENT, XS_IMPLICIT) \
    E("normal equation;normal curve", XS_TANGENT, XS_IMPLICIT, XS_PARAM) \
    E("not meet", XS_IMPLICIT, XS_CROSS, NONE) \
    E("normal meet", XS_IMPLICIT, XS_TANGENT, NONE) \
    E("meet again", XS_IMPLICIT, L_CURVES, XS_CROSS) \
    E("maximum|area volume height sum surface perimeter;minimum|area volume height sum surface perimeter", XS_STAT, XS_RFORM, XS_OPT) \
    E("local", XS_STAT, NONE, NONE) \
    E("further differentiation", XS_STAT, L_DIFF, NONE) \
    E("algebraic differentiation", L_DIFF, XS_STAT, NONE) \
    E("=calculus", XS_STAT, L_DIFF, L_INT) \
    E("turning point", XS_STAT, XS_FIT, NONE) \
    E("trig identity", L_SHOW, XS_TRIG, NONE) \
    E("ambiguous", XS_TRIANGLE, NONE, NONE) \
    E("cuboid", XS_OPT, XS_RATES, NONE) \
    E("fence", XS_OPT, XS_STAT, NONE) \
    E("oscillate", XS_WAVE, NONE, NONE) \
    E("=period|periodic", XS_WAVE, XS_RECUR, NONE) \
    E("second derivative", XS_STAT, L_DIFF, NONE) \
    E("spreading", XS_RATES, NONE, NONE) \
    E("start value", XS_ROOT, L_NEWTON, XS_MODEL) \
    E("cartesian equation|line plane vector", L_PCART, XS_PARAM, NONE) \
    E("dimension|formula constant quantity;least cost;open box", XS_OPT, NONE, NONE) \
    E("revolution|solid volume axis area;amplitude|harmonic spring", XS_WAVE, NONE, NONE) \
    E("verify|identity", XS_EPROOF, L_CURVES, NONE) \
    E("prove algebra", XS_PROOF, L_NPROOF, L_SHOW) \
    E("prove k", XS_TERMS, XS_PROOF, L_SHOW) \
    E("integer|random;complete proof", XS_EPROOF, XS_PROOF, L_SHOW) \
    E("month", L_LDS, L_ARITH, NONE) \
    E("repay", L_ARITH, L_AMORT, NONE) \
    E("loan", L_ARITH, L_COMPOUND, L_AMORT) \
    E("weekly", L_ARITH, NONE, NONE) \
    E("save money", L_ARITH, L_COMPOUND, NONE) \
    E("sequence constant", XS_RECUR, XS_TERMS, NONE) \
    E("recurrence relation", XS_RECUR, XS_SEQ, NONE) \
    E("=sequence", L_ARITH, L_GEOM, XS_RECUR) \
    E("maximum sum", XS_TERMS, L_ARITH, NONE) \
    E("prove sum", XS_EPROOF, L_ARITH, L_GEOM) \
    E("show sum", L_ARITH, XS_EPROOF, L_GEOM) \
    E("common difference;=arithmetic series", L_ARITH, XS_TERMS, XS_EPROOF) \
    E("sum term|infinity prove show", L_ARITH, XS_TERMS, L_GEOM) \
    E("three term", XS_TERMS, XS_BINOM, L_ARITH) \
    E("four term", XS_BINOM, XS_TERMS, L_ARITH) \
    E("transformed", XS_IMAGE, XS_TRANS, NONE) \
    E("exhaustion", L_NPROOF, XS_PROOF, NONE) \
    E("prime number", XS_PROOF, L_NPROOF, NONE) \
    E("=even;contradiction;prove odd;given odd", XS_PROOF, XS_EPROOF, L_NPROOF) \
    E("prize;salary", L_ARITH, L_GEOM, NONE) \
    E("saving", L_ARITH, L_COMPOUND, NONE) \
    E("divisible", L_NPROOF, XS_PROOF, NONE) \
    E("value k", XS_CROSS, XS_TERMS, L_FACTOR) \
    E("simplest form", L_INT, L_DIFF, L_SIMPLIFY) \
    E("estimate log", XS_ELOGS, NONE, NONE) \
    E("=log", XS_ELOGS, XS_LOGS, L_SOLVE) \
    E("term x y", XS_IMPLICIT, L_IMPL, NONE) \
    E("term of a|sequence series first three;express term", XS_ELOGS, XS_IMPLICIT, NONE) \
    E("=solve|solver", L_SOLVE, XS_TRIG, XS_DE) \
    E("not solution", L_SOLVE, L_POLY, NONE) \
    E("=solution;solution equation", L_SOLVE, L_POLY, XS_TRIG) \
    E("=positive", L_COMPSQ, L_FNRANGE, NONE) \
    E("all real", L_COMPSQ, L_FNRANGE, XS_EFUNC) \
    E("coordinate axes", L_GRAPH, L_KEYPTS, NONE) \
    E("modulus|vector complex young", L_SOLVE, XS_CROSS, NONE) \
    E("vertex|parabola hyperbola ellipse conic", L_COMPSQ, L_FNRANGE, L_QUADTP) \
    E("curve pass", XS_FIT, XS_STAT, NONE) \
    E("pass through", XS_FIT, XS_STAT, XS_VARACC) \
    E("quadratic function", XS_FIT, L_COMPSQ, NONE) \
    E("function defined", XS_EFUNC, L_INVERSE, L_FNRANGE) \
    E("=function", XS_EFUNC, L_INVERSE, XS_CROSS) \
    E("=range", XS_EFUNC, L_FNRANGE, XS_CROSS) \
    E("range value", XS_CROSS, L_SOLVE, XS_STAT) \
    E("range fg", XS_EFUNC, NONE, NONE) \
    E("real solution", XS_CROSS, L_POLY, NONE) \
    E("one point", XS_CROSS, XS_FIT, L_LINES) \
    E("distinct", XS_CROSS, NONE, NONE) \
    E("set notation", XS_CROSS, L_SOLVE, L_VENN) \
    E("take log", XS_ELOGS, XS_MODEL, L_SOLVE) \
    E("log graph", XS_MODEL, XS_ELOGS, NONE) \
    E("touch", XS_CROSS, XS_CIRCLE, XS_TANGENT) \
    E("circle pass", XS_CIRCLE, NONE, NONE) \
    E("twice|terms angle;not cross", XS_CROSS, NONE, NONE) \
    E("twice distance;twice length", L_VRATIO, XS_VLINE, NONE) \
    E("oblique asymptote", L_GRAPH, L_KEYPTS, NONE) \
    E("=histogram", XS_HIST, XS_HCURVE, NONE) \
    E("greatest value", L_FNRANGE, XS_RFORM, XS_VENN) \
    E("=independent", XS_VENN, XS_COND, L_EXPAN) \
    E("=event", XS_VENN, XS_COND, XS_TABLE) \
    E("associated;given not", XS_VENN, XS_COND, NONE) \
    E("use normal approximation", XS_NAPPROX, NONE, NONE) \
    E("=approximation", XS_BINOM, XS_NAPPROX, XS_ROOT) \
    E("approximation estimate", XS_BINOM, XS_NAPPROX, NONE) \
    E("second approximation", XS_ROOT, L_NEWTON, NONE) \
    E("proportion|proportional proportionality", XS_NORMAL, XS_BTEST, XS_BOTH) \
    E("mean height", XS_NTEST, XS_NORMAL, NONE) \
    E("p value", XS_NTEST, XS_BTEST, NONE) \
    E("belief;believes;tailed;=test", XS_BTEST, XS_NTEST, XS_CORR) \
    E("=condition|conditional", XS_BDIST, XS_COND, XS_VENN) \
    E("condition needed;state condition|conditional", XS_BDIST, L_WORDS, NONE) \
    E("accepted", XS_BDIST, XS_BTEST, NONE) \
    E("aim", XS_BDIST, XS_NORMAL, NONE) \
    E("=die;=dice", XS_BDIST, L_PROBSIM, L_DISCRETE) \
    E("roll", XS_BDIST, L_PROBSIM, NONE) \
    E("throw", XS_BDIST, XS_PROJ, NONE) \
    E("expected number;number day;least day", XS_BDIST, NONE, NONE) \
    E("probability distribution", L_DISCRETE, XS_JOINT, XS_BDIST) \
    E("random variable|discrete", XS_BDIST, L_DISCRETE, XS_NORMAL) \
    E("percentile", XS_NORMAL, L_STDATA, NONE) \
    E("tree", XS_COND, XS_TABLE, NONE) \
    E("coin", XS_BDIST, L_PROBSIM, NONE) \
    E("faulty;defective;germinate", XS_BDIST, XS_BTEST, NONE) \
    E("mean change;mean increase;mean decrease", XS_NTEST, NONE, NONE) \
    E("reject", XS_BTEST, XS_NTEST, XS_CORR) \
    E("random sample", L_SAMPLING, XS_BTEST, XS_NTEST) \
    E("advantage", L_SAMPLING, NONE, NONE) \
    E("overlap", XS_VENN, XS_COND, NONE) \
    E("reduced", XS_BTEST, XS_NTEST, NONE) \
    E("suspect", XS_BTEST, XS_NTEST, XS_CORR) \
    E("improvement", XS_BTEST, XS_NTEST, NONE) \
    E("mean mass", XS_NTEST, XS_NORMAL, NONE) \
    E("survey;bias", L_SAMPLING, NONE, NONE) \
    E("wind direction", L_LDS, NONE, NONE) \
    E("independent event", XS_COND, XS_VENN, NONE) \
    E("actual significance", XS_BTEST, XS_NTEST, NONE) \
    E("venn", XS_VENN, XS_TABLE, NONE) \
    E("chosen random|both two", XS_TABLE, XS_P3PICK, NONE) \
    E("vertical height;height ground", XS_FIT, XS_WAVE, XS_PROJ) \
    E("maximum height;=height", XS_PROJ, XS_FIT, XS_WAVE) \
    E("greatest height", XS_PROJ, XS_FIT, XS_PARAM) \
    E("curve circle;show circle", XS_CIRCLE, L_PCART, L_CIRCLE) \
    E("first year;after year", XS_MODEL, L_GEOM, NONE) \
    E("projected", XS_PROJ, NONE, NONE) \
    E("gravity|specific standard", XS_PROJ, XS_SUVAT, NONE) \
    E("path", XS_PROJ, XS_FIT, NONE) \
    E("trajectory", XS_PROJ, NONE, NONE) \
    E("moment|momentum magnetic", XS_MOMENTS, XS_LADDER, NONE) \
    E("centre mass", XS_LADDER, XS_MOMENTS, NONE) \
    E("uniform|distribution", XS_MOMENTS, XS_LADDER, NONE) \
    E("rod|metal", XS_LADDER, XS_MOMENTS, NONE) \
    E("resultant", XS_FMA, XS_LADDER, NONE) \
    E("direction friction", XS_LADDER, XS_SLOPE, NONE) \
    E("velocity graph", XS_VTGRAPH, XS_STAGES, NONE) \
    E("vertical force", XS_LADDER, XS_FMA, XS_SLOPE) \
    E("two force", XS_FMA, XS_SLOPE, NONE) \
    E("smooth horizontal", XS_FMA, XS_CONNECT, XS_SLOPE) \
    E("=equilibrium", XS_SLOPE, XS_LADDER, XS_FMA) \
    E("normal reaction;limiting equilibrium", XS_SLOPE, XS_LADDER, NONE) \
    E("at rest", XS_SLOPE, XS_FMA, XS_LADDER) \
    E("release rest", XS_SLOPE, XS_SUVAT, XS_CONNECT) \
    E("slide|slider sliders", XS_SLOPE, NONE, NONE) \
    E("acceleration plane", XS_SLOPE, XS_FMA, NONE) \
    E("acceleration down", XS_SLOPE, NONE, NONE) \
    E("=athlete", XS_STAGES, NONE, NONE) \
    E("car rest", XS_SUVAT, XS_STAGES, NONE) \
    E("distance point", L_LINES, XS_VECT, NONE) \
    E("=speed", XS_SUVAT, XS_VARACC, XS_STAGES) \
    E("=direction", XS_FMA, XS_VARACC, XS_VMOVE) \
    E("east;direction acceleration;direction accelerating", XS_VARACC, XS_FMA, XS_VMOVE) \
    E("north", XS_VARACC, XS_FMA, L_LDS) \
    E("bearing", XS_VARACC, XS_FMA, XS_TRIANGLE) \
    E("=perpendicular", L_LINES, XS_VARACC, NONE) \
    E("=parallel", L_LINES, XS_VECT, XS_VARACC) \
    E("moving parallel;perpendicular acceleration;perpendicular velocity", XS_VARACC, NONE, NONE) \
    E("land", XS_PROJ, XS_SUVAT, XS_FIT) \
    E("time flight", XS_PROJ, NONE, NONE) \
    E("cliff", XS_PROJ, XS_SUVAT, NONE) \
    E("newton second", XS_FMA, XS_SLOPE, XS_CONNECT) \
    E("hinge", XS_LADDER, XS_MOMENTS, NONE) \
    E("tilt;seesaw", XS_MOMENTS, NONE, NONE) \
    E("slip", XS_SLOPE, XS_LADDER, NONE) \
    E("block", XS_SLOPE, XS_CONNECT, NONE) \
    E("thrust", XS_CONNECT, XS_SLOPE, NONE) \
    E("lift", XS_CONNECT, XS_FMA, NONE) \
    E("two particle", XS_CONNECT, XS_SUVAT, NONE) \
    E("train", XS_STAGES, XS_SUVAT, NONE) \
    E("stopping;brake;braking;overtake", XS_SUVAT, XS_STAGES, NONE) \
    E("drop;vertical motion;throw vertical", XS_SUVAT, XS_PROJ, NONE) \
    E("initially rest;=accelerating", XS_SUVAT, XS_STAGES, XS_VARACC) \
    E("velocity function", XS_VARACC, NONE, NONE) \
    E("caravan", XS_CONNECT, NONE, NONE) \
    E("hit ground", XS_PROJ, XS_SUVAT, XS_FIT) \
    E("arrow;kicked;javelin", XS_PROJ, NONE, NONE) \
    E("two support;scaffold", XS_MOMENTS, NONE, NONE) \
    E("up plane", XS_SLOPE, NONE, NONE) \
    E("pulled", XS_SLOPE, XS_FMA, NONE) \
    E("crate;sledge", XS_SLOPE, NONE, NONE) \
    E("particle plane|rough smooth inclined", XS_VARACC, XS_SLOPE, NONE) \
    E("speed time|graph taken", XS_VARACC, XS_SUVAT, XS_STAGES) \
    E("total distance", XS_STAGES, XS_SUVAT, L_ARITH) \
    E("cyclist;motorway", XS_SUVAT, XS_STAGES, NONE) \
    E("free fall", XS_SUVAT, XS_PROJ, NONE) \
    E("inextensible", XS_CONNECT, XS_SUVAT, NONE) \
    E("down plane;rough horizontal|rod", XS_SLOPE, NONE, NONE) \
    E("=particle position", XS_VARACC, NONE, NONE) \
    E("straight line|gradient equation", L_LINES, XS_VECT, XS_MODEL) \
    E("point line|distinct", L_LINES, XS_VLINE, XS_VECT) \
    E("furthest;nearest origin", L_CIRCLE, NONE, NONE) \
    E("origin|furthest nearest closest circle", XS_VECT, XS_VARACC, NONE) \
    E("=vector", XS_VECT, XS_VARACC, XS_FMA) \
    E("parallel vector", XS_VECT, XS_VLINE, XS_VARACC) \
    E("unit vector", XS_FMA, XS_VARACC, XS_VECT) \
    E("position vector", XS_VECT, XS_VARACC, XS_VLINE) \
    E("position time;velocity vector", XS_VARACC, XS_VMOVE, XS_VECT) \
    E("average speed", XS_STAGES, XS_VECT, XS_SUVAT) \
    E("lap", XS_VECT, XS_STAGES, NONE) \
    E("collinear", XS_VECT, L_LINES, NONE) \
    E("rhombus;parallelogram;quadrilateral", XS_VECT, NONE, NONE) \
    E("start|rest value", XS_MODEL, XS_DE, XS_WAVE) \
    E("initial|rest rate", XS_MODEL, XS_DE, NONE) \
    E("initial speed;initial velocity", XS_PROJ, XS_SUVAT, NONE) \
    E("proportional", L_DEPROP, XS_DE, XS_RATES) \
    E("rate per;rate increase;balloon", XS_RATES, XS_DE, NONE) \
    E("=decrease", XS_STAT, XS_RATES, XS_DE) \
    E("hour minute", XS_DE, NONE, NONE) \
    E("time taken", XS_DE, XS_SUVAT, XS_MODEL) \
    E("limit sum|sequence infinity", XS_SEQ, L_INT, NONE) \
    E("=limit", L_LIMIT, XS_SEQ, XS_DE) \
    E("long term;upper limit|confidence integral integrate;limit volume", XS_DE, L_LIMIT, NONE) \
    E("leak", XS_DE, XS_RATES, NONE) \
    E("tank;flow;flows", XS_DE, XS_RATES, XS_OPT) \
    E("delay", XS_DE, NONE, NONE) \
    E("sphere;cone", XS_RATES, XS_OPT, NONE) \
    E("melt;inflate", XS_RATES, XS_DE, NONE) \
    E("bacteria;infected", XS_MODEL, XS_DE, NONE) \
    E("value car", XS_MODEL, L_GEOM, NONE) \
    E("growth", XS_MODEL, L_COMPOUND, NONE) \
    E("dating", XS_MODEL, NONE, NONE) \
    E("general solution;particular solution;boundary condition", XS_DE, NONE, NONE) \
    E("initially origin;at rest instantaneous", XS_VARACC, XS_SUVAT, NONE) \
    E("equation linking", XS_DE, XS_MODEL, NONE) \
    E("gradient log", XS_MODEL, NONE, NONE) \
    E("straight line angle", XS_SECTOR, NONE, NONE) \
    E("complete equation", XS_FIT, XS_WAVE, XS_MODEL) \
    E("model|linear exponential regression normal binomial discrete slider sine cosine", XS_FIT, XS_MODEL, XS_WAVE) \
    E("according model", XS_MODEL, XS_FIT, XS_DE) \
    E("model curve", XS_FIT, XS_HCURVE, XS_MODEL) \
    E("model predict", XS_MODEL, XS_DE, XS_FIT) \
    E("model equal;equal number", L_SIMULT, L_SOLVE, XS_MODEL) \
    E("reasonable model", L_WORDS, XS_BDIST, NONE) \
    E("suitable model", L_WORDS, XS_FIT, XS_HCURVE) \
    E("appropriate", L_WORDS, XS_WAVE, NONE) \
    E("cooling", XS_MODEL, XS_DE, XS_P3MODEL) \
    E("temperature", XS_MODEL, L_LDS, XS_P3MODEL) \
    E("population", XS_MODEL, L_POPN, NONE) \
    E("number same;two population;population equal;population same;value t", XS_MODEL, L_SIMULT, L_SOLVE) \
    E("reliable;reliability", XS_MODEL, XS_FIT, L_WORDS) \
    E("new model", XS_PROJ, XS_LADDER, XS_FIT) \
    E("air resistance;=resistance", XS_PROJ, XS_FMA, XS_ASSUME) \
    E("below water;under water;below level;water level", XS_RFORM, XS_WAVE, XS_RATES) \
    E("constant model;value constant;meaning constant", XS_MODEL, XS_ASSUME, L_WORDS) \
    E("refinement;refined;realistic", XS_PROJ, XS_ASSUME, NONE) \
    E("refine model|refined refinement;improve|improved improvement", XS_ASSUME, XS_PROJ, L_WORDS) \
    E("assumption", XS_BOTH, XS_ASSUME, XS_BDIST) \
    E("=assume", XS_PROOF, XS_ASSUME, XS_BOTH) \
    E("limitation", XS_PROJ, XS_ASSUME, XS_HCURVE) \
    E("explain|impulse collision smooth sphere interval", L_WORDS, NONE, NONE) \
    E("code data", L_SUMS, XS_MODEL, NONE) \
    E("gradient line|tangent normal", L_LINES, L_WORDS, NONE) \
    E("best fit", L_REGR, L_WORDS, XS_MODEL) \
    E("explanatory;response", L_WORDS, L_REGR, NONE) \
    E("interpolation", L_WORDS, NONE, NONE) \
    E("regression", L_REGR, L_WORDS, XS_CORR) \
    E("product moment", XS_CORR, L_PMCC, NONE) \
    E("scatter", L_PMCC, L_WORDS, XS_CORR) \
    E("strong|acid base alkali;weak|acid base alkali", L_PMCC, XS_CORR, L_WORDS) \
    E("relationship", L_WORDS, XS_CORR, XS_MODEL) \
    E("improved;choose value", L_WORDS, NONE, NONE) \
    E("comment|belief", L_WORDS, XS_MODEL, NONE) \
    E("interpret", L_WORDS, XS_MODEL, XS_WAVE) \
    E("=meaning", L_WORDS, NONE, NONE) \
    E("recorded;incorrect variable;annual mean", L_LDS, NONE, NONE) \
    E("rain", L_LDS, L_WORDS, NONE) \
    E("clean data;=cleaned", L_LDS, NONE, NONE) \
    E("data set", L_LDS, L_STDATA, NONE) \
    E("explain interval", XS_ROOT, NONE, NONE)

//--- GCSE's questions (AQA 8300, Edexcel 1MA1) ------------------------------------------------------------------

/* The same table with the board on GCSE, read the same way, but a row is a form of GCSE Maths (G_: by its
   name, sci_gcse.c) where Edexcel's is a type of Solve a Question.
   That board lists the forms before all else by their own words (catalog.c home_sci), so only what those get wrong is here:
   mostly one word that many forms have. Edexcel's lines are not for GCSE: normal, range and parallel are other questions there */
enum { G_PCHANGE, G_PAMOUNT, G_REPEAT, G_SHARE, G_SIMPRATIO, G_COMBINE, G_FRACRATIO, G_DIRECT, G_BESTBUY, G_SPEED, G_DENSITY,
    G_ERRINT, G_ESTROUND, G_FRACDEC, G_ORDER, G_HCF, G_WAYS, G_EXPAND, G_FACTORISE, G_ALGFRAC, G_SUBJECT, G_INEQ, G_REGION, G_IDENT,
    G_SHAPESX, G_TOTALX, G_ALGPROOF, G_FUNC, G_NTH, G_SEQLET, G_ROOTBET, G_SPECIAL, G_LINE, G_CIRCTAN, G_QUADGR, G_MOVE, G_CURVE, G_GRSHAPE,
    G_GRMEAN, G_RIGHT, G_SINE, G_TRIAREA, G_CONGR, G_ANGLEX, G_REASONS, G_CTANGLE, G_CTHEOREMS, G_PRISM, G_CYL, G_CONE, G_EDGES, G_PLANS,
    G_AREA, G_CIRCLE, G_ARC, G_SIMILAR, G_ENLARGE, G_DESCRIBE, G_COLVEC, G_VECAB, G_RATIOLINE, G_PICK, G_TREE, G_PROBTAB, G_RELFREQ,
    G_AVERAGES, G_GROUPED, G_COMBMEAN, G_CUMFREQ, G_BOX, G_HIST, G_SAMPLES, G_PAIRS, G_JOINED, G_LINEBASE, G_STAGES, WORDS_END };
#define GCSE(E) \
    E("simplify|ratio;simplifies", G_ALGFRAC, G_EXPAND, G_SIMPRATIO) \
    E("integer|nearest inequality", G_INEQ, L_SHOW, G_ALGPROOF) \
    E("show that", L_SHOW, G_ALGFRAC, G_EXPAND) \
    E("show expression", L_SHOW, G_EXPAND, G_SHAPESX) \
    E("show equation", G_SHAPESX, G_ROOTBET, L_SHOW) \
    E("=ratio", G_SHARE, G_SIMPRATIO, G_FRACRATIO) \
    E("show ratio", G_FRACRATIO, G_SIMPRATIO, G_COMBINE) \
    E("ratio surface", G_EDGES, G_PRISM, NONE) \
    E("=percentage;=percent", G_PAMOUNT, G_PCHANGE, G_FRACDEC) \
    E("fraction percentage", G_FRACDEC, G_PAMOUNT, NONE) \
    E("=profit", G_PCHANGE, G_REPEAT, NONE) \
    E("bounce", G_REPEAT, NONE, NONE) \
    E("smallest number", G_ORDER, G_HCF, G_PAIRS) \
    E("=product", G_HCF, G_WAYS, G_FACTORISE) \
    E("choice", G_WAYS, NONE, NONE) \
    E("even number", G_ALGPROOF, G_PAIRS, G_SPECIAL) \
    E("=estimate", G_ESTROUND, G_RELFREQ, G_SAMPLES) \
    E("=constant", G_IDENT, G_DIRECT, G_GRMEAN) \
    E("=term;term sequence", G_NTH, G_SEQLET, G_SPECIAL) \
    E("term b", G_VECAB, G_SUBJECT, NONE) \
    E("find f", G_FUNC, NONE, NONE) \
    E("=root", G_QUADGR, G_ROOTBET, G_GRMEAN) \
    E("sketch", G_QUADGR, G_MOVE, G_GRSHAPE) \
    E("=gradient", G_LINE, G_CURVE, G_GRMEAN) \
    E("distance time|average speed", G_SPEED, G_GRMEAN, G_CURVE) \
    E("=straight line", G_LINE, G_VECAB, G_RATIOLINE) \
    E("=midpoint", G_LINE, G_GROUPED, G_VECAB) \
    E("=parallel", G_LINE, G_VECAB, G_REASONS) \
    E("=parallelogram", G_AREA, G_ANGLEX, G_VECAB) \
    E("=length", G_RIGHT, G_SIMILAR, G_ERRINT) \
    E("size angle", G_RIGHT, G_SINE, G_ANGLEX) \
    E("=triangle", G_RIGHT, G_SINE, G_TRIAREA) \
    E("=reason", G_REASONS, G_CTHEOREMS, G_CONGR) \
    E("=centre", G_CTANGLE, G_ENLARGE, G_CIRCTAN) \
    E("=tangent", G_CTANGLE, G_CIRCTAN, G_CURVE) \
    E("=circle", G_CIRCLE, G_CTHEOREMS, G_CIRCTAN) \
    E("=radius", G_CIRCLE, G_ARC, G_CIRCTAN) \
    E("=rectangle", G_AREA, G_SIMILAR, G_SHAPESX) \
    E("shaded|inequality", G_AREA, G_ARC, G_REGION) \
    E("=volume", G_PRISM, G_CYL, G_CONE) \
    E("=mass", G_DENSITY, G_SIMILAR, G_ERRINT) \
    E("=cube", G_PRISM, G_PLANS, G_SPECIAL) \
    E("vertices", G_DESCRIBE, G_ENLARGE, NONE) \
    E("=grid", G_DESCRIBE, G_COLVEC, G_REGION) \
    E("=counter", G_PICK, G_TOTALX, G_SHARE) \
    E("=probability", G_PROBTAB, G_RELFREQ, G_TREE) \
    E("=section", G_PROBTAB, G_RELFREQ, NONE) \
    E("=mean", G_AVERAGES, G_GROUPED, G_COMBMEAN) \
    E("quartile;interquartile", G_BOX, G_CUMFREQ, G_AVERAGES) \
    E("=median", G_AVERAGES, G_BOX, G_CUMFREQ) \
    E("=frequency", G_HIST, G_CUMFREQ, G_AVERAGES) \
    E("=compare", G_BOX, G_ORDER, G_BESTBUY) \
    E("missing value", G_AVERAGES, G_PROBTAB, G_ANGLEX) \
    E("shaded area;trapezium triangle;perimeter l shape;lshape", G_JOINED, G_AREA, G_ARC) \
    E("area each face", G_PRISM, G_EDGES, NONE) \
    E("tank", G_CYL, G_PRISM, NONE) \
    E("=litre", G_CYL, G_PRISM, G_BESTBUY) \
    E("diagonal face", G_LINEBASE, G_RIGHT, NONE) \
    E("shape a b;shape a c", G_DESCRIBE, G_ENLARGE, NONE) \
    E("area plan", G_PLANS, G_AREA, NONE) \
    E("=speed time;speed time graph|distance", G_STAGES, G_SPEED, G_GRMEAN)

/* one string and one list of rows: each line starts with its board's number (BOARD_EDEXCEL, BOARD_GCSE) */
#define E(words, a, b, c) "1" words "\n"
#define F(words, a, b, c) "2" words "\n"
_Static_assert(BOARD_EDEXCEL == 1 && BOARD_GCSE == 2, "hs_board_words: the lines' boards");
char const *const hs_board_words = EDX(E) GCSE(F);
#undef E
#undef F
#define E(words, a, b, c) { a, b, c },
uint8_t const hs_board_rows[][3] = { EDX(E) GCSE(E) };
#undef E
char const *const hs_board_label[] = {
    [L_SOLVE - HS_LABEL] = "solve()", [L_DIFF - HS_LABEL] = "diff()", [L_INT - HS_LABEL] = "integrate()",
    [L_SIMULT - HS_LABEL] = "simult()", [L_FACTOR - HS_LABEL] = "factorthm()",
    [L_SHOW - HS_LABEL] = "Show That", [L_FNRANGE - HS_LABEL] = "fnrange()",
    [L_INVERSE - HS_LABEL] = "inverse()", [L_COMPSQ - HS_LABEL] = "compsq()",
    [L_CIRCLE - HS_LABEL] = "circle()", [L_LIMIT - HS_LABEL] = "limit()", [L_DEPROP - HS_LABEL] = "deprop()",
    [L_PCART - HS_LABEL] = "pcart()", [L_PDIFF - HS_LABEL] = "paramdiff()", [L_IMPL - HS_LABEL] = "implicit()",
    [L_NPROOF - HS_LABEL] = "nproof()", [L_LINES - HS_LABEL] = "Lines and Points",
    [L_ARITH - HS_LABEL] = "Arithmetic Series", [L_GEOM - HS_LABEL] = "Geometric Series",
    [L_TRAP - HS_LABEL] = "Trapezium Rule", [L_POLY - HS_LABEL] = "Polynomial",
    [L_CURVES - HS_LABEL] = "Simultaneous (Curves)", [L_SMALL - HS_LABEL] = "Small Angles",
    [L_GRAPH - HS_LABEL] = "Graph&Table", [L_KEYPTS - HS_LABEL] = "Key Points",
    [L_LDS - HS_LABEL] = "Large Data Set", [L_WORDS - HS_LABEL] = "Statistics in Words",
    [L_PMCC - HS_LABEL] = "Correlation r (pmcc)", [L_REGR - HS_LABEL] = "Regression",
    [L_DISCRETE - HS_LABEL] = "Discrete  Distribution", [L_VENN - HS_LABEL] = "\xe6\xc4 \xe6\xc3 ' |  Venn symbols",
    [L_SUMS - HS_LABEL] = "Mean, SD from sums", [L_POPN - HS_LABEL] = "Population (census",
    [L_COMPOUND - HS_LABEL] = "Compound Interest", [L_AMORT - HS_LABEL] = "Loan Payments",
    [L_VRATIO - HS_LABEL] = "vratio()", [L_PROBSIM - HS_LABEL] = "Prob Sim", [L_COSEC - HS_LABEL] = "cosec()",
    [L_SIMPLIFY - HS_LABEL] = "simplify()", [L_QUADTP - HS_LABEL] = "quadtp()", [L_ANGLE - HS_LABEL] = "Angle",
    [L_NEWTON - HS_LABEL] = "Newton-Raphson", [L_EXPAN - HS_LABEL] = "Binomial  Expansions",
    [L_STDATA - HS_LABEL] = "Mean, SD, quartiles", [L_SAMPLING - HS_LABEL] = "Sampling methods" };
char const *const hs_board_form[] = {
    [G_PCHANGE] = "Percentage Change", [G_PAMOUNT] = "Percentage of Amount",
    [G_REPEAT] = "Repeated % Change", [G_SHARE] = "Share in a Ratio",
    [G_SIMPRATIO] = "Simplify a Ratio", [G_COMBINE] = "Combine Two Ratios",
    [G_FRACRATIO] = "Fractions, then Ratio", [G_DIRECT] = "Direct and Inverse",
    [G_BESTBUY] = "Best Buy", [G_SPEED] = "Speed, Distance, Time",
    [G_DENSITY] = "Density, Mass, Volume", [G_ERRINT] = "Error Interval",
    [G_ESTROUND] = "Estimate by Rounding", [G_FRACDEC] = "Fraction, Decimal, %",
    [G_ORDER] = "Put in Order", [G_HCF] = "HCF and LCM, Primes", [G_WAYS] = "Product Rule Counting",
    [G_EXPAND] = "Expand Brackets", [G_FACTORISE] = "Factorise", [G_ALGFRAC] = "Algebraic Fractions",
    [G_SUBJECT] = "Change the Subject", [G_INEQ] = "Inequality", [G_REGION] = "Inequalities: Region",
    [G_IDENT] = "Identity: Find a and b", [G_SHAPESX] = "Shapes with x", [G_TOTALX] = "Total with x",
    [G_ALGPROOF] = "Algebraic Proof", [G_FUNC] = "Functions f, g, fg",
    [G_NTH] = "nth Term of a Sequence", [G_SEQLET] = "Sequence with Letters",
    [G_ROOTBET] = "Root and Rearrange", [G_SPECIAL] = "Special Sequences",
    [G_LINE] = "Straight Line", [G_CIRCTAN] = "Circle, Tangent", [G_QUADGR] = "Quadratic Graph",
    [G_MOVE] = "Move a Graph", [G_CURVE] = "Curve: Gradient, Area", [G_GRSHAPE] = "Graph Shapes",
    [G_GRMEAN] = "What Graphs Mean", [G_RIGHT] = "Right-Angled Triangle", [G_SINE] = "Sine Rule",
    [G_TRIAREA] = "Area: 1/2 ab sin C", [G_CONGR] = "Congruent, Similar", [G_ANGLEX] = "Angles with x",
    [G_REASONS] = "Angle Reasons", [G_CTANGLE] = "Circle Theorem Angle",
    [G_CTHEOREMS] = "Circle Theorems", [G_PRISM] = "Prism, Cuboid", [G_CYL] = "Cylinder",
    [G_CONE] = "Cone", [G_EDGES] = "Edges in a Ratio", [G_PLANS] = "Plans, Elevations",
    [G_AREA] = "Area of a Shape", [G_CIRCLE] = "Circle", [G_ARC] = "Arc, Sector (Degrees)",
    [G_SIMILAR] = "Similar Shapes", [G_ENLARGE] = "Enlargement", [G_DESCRIBE] = "Describe the Move",
    [G_COLVEC] = "Column Vectors", [G_VECAB] = "Vectors in a and b", [G_RATIOLINE] = "Ratio on a Line",
    [G_PICK] = "Picking Counters", [G_TREE] = "Tree Diagram", [G_PROBTAB] = "Probability Table",
    [G_RELFREQ] = "Relative Frequency", [G_AVERAGES] = "Averages and Range",
    [G_GROUPED] = "Mean of Grouped Data", [G_COMBMEAN] = "Combined Mean",
    [G_CUMFREQ] = "Cumulative Frequency", [G_BOX] = "Box Plot", [G_HIST] = "Histogram",
    [G_SAMPLES] = "Samples and Estimates", [G_PAIRS] = "Pairs of Numbers",
    [G_JOINED] = "Joined Shapes", [G_LINEBASE] = "3-D: Line and Base", [G_STAGES] = NULL /* Solve a Question's Speed-Time Graph (catalog.c) */ };
_Static_assert((int)XS_N <= HS_LABEL && (int)EDX_END <= HS_NONE && (int)WORDS_END <= HS_LABEL, "hs_board_rows: codes");
#undef X

//--- Doors ----------------------------------------------------------------------------------------------

static int home_of(bool home) { return home ? HS_HOME : HS_BACK; }

/* A Topic row HOME opens as a screen: its facts, as Calculate's search shows them, over that screen as it
   opens (the app's loop asks hs_card_key before its first key) */
static char const *card[3];
void hs_card_set(char const *l1, char const *l2, char const *l3) { card[0] = l1; card[1] = l2; card[2] = l3; }
int hs_card_key(void)
{
    if(!card[0]) return -1;
    char const *l1 = card[0];
    card[0] = NULL;
    popup_tip = true;
    popup_message3(l1, card[1], card[2], NULL);
    return os_key_last;
}

int hs_key(void)
{
    int k = hs_card_key();
    return k < 0 ? key_wait() : k == K_EXE || k == K_OK ? -1 : k;      /* V200AQAMATHS: a number typed over the facts was lost: it goes to the screen */
}

static int hs_open1(int r, void (*behind)(void));
int hs_open(int r, void (*behind)(void))
{
    int v = hs_open1(r, behind);
    card[0] = NULL;
    return v;
}
static int hs_open1(int r, void (*behind)(void))
{
    if(r < 0 || r >= hs_nrows) return HS_BACK;
    hs_row_t const *h = &hs_rows[r];
    switch(h->kind) {
    case HS_APP: return home_open_app(h->a);
    case HS_EXIT: return HS_QUIT;
    case HS_DIST: dist_preset(h->a); return home_open_app(2);
    case HS_XDIST: return home_of(xq_dist(h->a, behind));
    case HS_STAT: stat_preset(h->a, h->b); return home_open_app(3);
    case HS_EQN: eq_preset(h->a); return home_open_app(1);
    case HS_XEQ: return home_of(xq_run(h->a, behind));
    case HS_FORM: return home_of(x_formula_form(h->a));
    case HS_FMENU: return home_of(x_formula_menu(behind));
    case HS_FREEBODY: {
        void xfb_load(void), xfb_save(void);
        if(!PART_READY(formula, behind)) return HS_BACK;
        xfb_load();
        bool home = x_freebody();
        xfb_save();
        return home_of(home);
    }
    case HS_DB: {
        if(h->a == 1) { catalog_open_consts = true; return home_open_app(0); }      /* their one menu: Catalog > Sci Constants */
        int e = home_eact ? home_eact() : -1;                /* (its add-in, or My files without it) */
        if(e < HOME_ADDIN) return HS_BACK;
        catalog_home_exit = e;              /* (HOME_ADDIN + n: home.c returns it as it is) */
        return HS_HOME;
    }
    case HS_G3D: g3_preset(h->a); return home_open_app(8);
    case HS_FIN:
        if(!PART_READY(apps, behind)) return HS_BACK;
        fin_preset(h->a); return home_open_app(14);
    case HS_LINK: return home_of(link_run(h->a));
    case HS_CAS: return home_of(cas_app_open());
    case HS_HELP: help_run(); return home_of(os_key_last == K_HOME);
    }
    return HS_BACK;
}

int hs_open_elem(int n) { db_preset(0, n); return home_open_app(11); }
int hs_open_const(int i) { db_preset(1, i); return home_open_app(11); }
bool hs_texts(void) { return hs_files() > 0 && cudb_texts > 0; }
int hs_find_files(char const *words)
{
    extern char const *db_preset_words;
    db_preset(2, 0);
    db_preset_words = words;
    return home_open_app(11);
}
int hs_open_file(int i)
{
    if(i < 0 || i >= nfile) return HS_BACK;
    /* (the viewer reads the list again: the title, not the place, names the file) */
    char *t = strdup(hs_file_title(i));
    if(!t) return HS_BACK;
    bool home = cudb_open_title(t);
    free(t);
    hs_files_forget();
    return home_of(home);
}
