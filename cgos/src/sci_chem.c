/* CG100+: Database > Chemistry: AQA A-level Chemistry 7405's calculations (sci.h says how the forms work; the
   specification's sections and the form for each are in docs/reports/REPORT-sci-chem.md). Constants are AQA's:
   R 8.31, L 6.022e23, Kw 1.00e-14, water 4.18; Ar and the spectra tables from its Data Booklet. */
#include "sci.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)
#define RATIO SF_EXACT | SF_POS | SF_ASK      /* a number of the question's equation */
#define IONS SF_DEF | SF_EXACT | SF_POS       /* H+ in an acid: starts at 1, and the result says so */
#define H_ "[H\xe5\xcb]"
#define OH_ "[OH\xe5\xcc]"

static sci_unit_t const U_R[] = { { "J K" S_1 " mol" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_L[] = { { "mol" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_C[] = { { "J K" S_1 " g" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_CAL[] = { { "kJ K" S_1, 1, 0 }, { "J K" S_1, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_DEG[] = { { "\x9c" "C", 1, 0 }, { 0 } };
static sci_unit_t const U_DT[] = { { "K", 1, 0 }, { "\x9c" "C", 1, 0 }, { 0 } };
static sci_unit_t const U_SKJ[] = { { "J K" S_1 " mol" S_1, 1e-3, 0 }, { "kJ K" S_1 " mol" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_KW[] = { { "mol" S2 " dm\xe5\xcc\xe5\xc6", 1, 0 }, { 0 } };
static sci_unit_t const U_GAS24[] = { { "dm" S3 " mol" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_EA[] = { { "J mol" S_1, 1, 0 }, { "kJ mol" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_RATE[] = { { "mol dm" S_3 " s" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_K[] = { { "s" S_1, 1, 0 }, { "mol" S_1 " dm" S3 " s" S_1, 1, 0 }, { "mol" S_2 " dm\xe5\xc6 s" S_1, 1, 0 },
    { "mol dm" S_3 " s" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_PCT[] = { { "%", 1, 0 }, { "(0 to 1)", 100, 0 }, { 0 } };
static sci_unit_t const U_POWER[] = { { "W", 1, 0 }, { "kW", 1e3, 0 }, { "kJ s" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_PERS[] = { { "s" S_1, 1, 0 }, { "min" S_1, 1 / 60.0, 0 }, { 0 } };

//--- Amount of substance (3.1.2) ----------------------------------------------------------------

static sci_field_t const moles_f[] = {
    { 'm', "Mass", "m", SU_MASS, SF_POS },
    { 'M', "Mr (or a formula)", "Mr", NULL, SF_POS | SF_MR },
    { 'n', "Moles", "n", SU_MOL, SF_POS },
    { 'c', "Concentration", "c", SU_CONC, SF_POS },
    { 'V', "Volume of solution", "V", SU_VOL, SF_POS },
    { 'g', "Conc. in g dm" S_3, "conc.", SU_GDM, SF_POS },
    { 'P', "Number of particles", "N", NULL, SF_POS },
    { 'L', "Avogadro constant", "L", U_L, SF_DEF | SF_EXACT | SF_POS, .def = 6.022e23, .lo = 6e23, .hi = 6.1e23 },
    { 'i', "Such ions in 1 formula", "ions", NULL, SF_EXACT | SF_POS | SF_IN, .ph = "(if asked)" },
    { 'I', "Moles of the ion", "n(ion)", SU_MOL, SF_POS },
    { 'J', "Conc. of the ion", "c(ion)", SU_CONC, SF_POS },
};
static char const *const moles_e[] = { "n=m/M", "n=c*V", "n=P/L", "g=c*M", "g=m/V", "I=n*i", "J=c*i", 0 };
static bool moles(void)
{
    bool P = sci_has('P'), c = sci_has('c');
    if(!sci_solve_eqs()) return false;
    if(!sci_has('i') && !c && sci_has('c') && sci_has('m') && sci_has('M')) sci_check("!Of the whole formula, not of one ion");
    if(!P && sci_has('P')) sci_check("Particles: whole molecules or formula units, not the atoms in them");
    return true;
}

static sci_field_t const gas_f[] = {
    { 'p', "Pressure", "p", SU_PRES, SF_POS, 1, .lo = 1000, .hi = 1e9 },
    { 'V', "Volume of gas", "V", SU_M3, SF_POS, 1, .lo = 1e-7, .hi = 100 },
    { 'T', "Temperature", "T", SU_TEMP, SF_POS, 0, .lo = 150, .hi = 6000 },
    { 'n', "Moles of gas", "n", SU_MOL, SF_POS },
    { 'm', "Mass of gas", "m", SU_MASS, SF_POS },
    { 'M', "Mr of gas", "Mr", NULL, SF_POS | SF_MR },
    { 'R', "Gas constant R", "R", U_R, SF_DEF | SF_EXACT | SF_POS, .def = 8.31, .lo = 8, .hi = 9 },
    { 'X', "Another substance", NULL, NULL, 0, .opts = "No|Yes: by the equation" },
    { 'a', "Gas in equation", "gas", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 2 },
    { 'b', "Other in equation", "other", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 2 },
    { 'q', "Moles of other", "n(other)", SU_MOL, SF_POS, .when = 'X', .on = 2 },
    { 'r', "Mass of other", "m(other)", SU_MASS, SF_POS, .when = 'X', .on = 2 },
    { 'S', "Mr of other", "Mr(other)", NULL, SF_POS | SF_MR, .when = 'X', .on = 2 },
};
static char const *const gas_e[] = { "X1:q=r/S", "X1:n=q*a/b", "n=m/M", "n=p*V/(R*T)", 0 };

static sci_field_t const gas24_f[] = {
    { 'V', "Volume of gas", "V", SU_VOL, SF_POS, 1, .lo = 1e-4, .hi = 100 },
    { 'n', "Moles of gas", "n", SU_MOL, SF_POS },
    { 'Q', "Volume of 1 mol", "molar volume", U_GAS24, SF_DEF | SF_EXACT | SF_POS, .def = 24, .lo = 10, .hi = 100 },
    { 'm', "Mass of gas", "m", SU_MASS, SF_POS },
    { 'M', "Mr of gas", "Mr", NULL, SF_POS | SF_MR },
};
static char const *const gas24_e[] = { "n=V/Q", "n=m/M", 0 };

static sci_field_t const react_f[] = {
    { 'm', "Mass of reactant", "m", SU_MASS, SF_POS },
    { 'M', "Mr of reactant", "Mr", NULL, SF_POS | SF_MR },
    { 'V', "Volume of liquid", "V", SU_VOLCM, SF_POS },
    { 'D', "Density of liquid", "density", SU_DENS, SF_POS },
    { 'c', "Conc. of solution", "c", SU_CONC, SF_POS },
    { 'W', "Volume of solution", "V", SU_VOL, SF_POS },
    { 'n', "Moles of reactant", "n", SU_MOL, SF_POS },
    { 'a', "Reactant in equation", "reactant", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'b', "Product in equation", "product", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'q', "Moles of product", "n(product)", SU_MOL, SF_POS | SF_STEP },
    { 'S', "Mr of product", "Mr(product)", NULL, SF_POS | SF_MR },
    { 't', "Theoretical mass", "theoretical mass", SU_MASS, SF_POS | SF_STEP },
    { 'Y', "Percentage yield", "% yield", SU_PC, SF_PCT | SF_SOFT, .def = 100, .ph = "(find, or 100)", .say = "No yield was given: 100 %% is taken" },
    { 'r', "Mass of product", "actual mass", SU_MASS, SF_POS },
    { 'U', "Volume of product", "V(product)", SU_VOLCM, SF_POS },
    { 'E', "Density of product", "density(product)", SU_DENS, SF_POS },
};
static char const *const react_e[] = { "m=V*D", "n=m/M", "n=c*W", "r=U*E", "q=n*b/a", "t=q*S", "Y=100*r/t", 0 };

/* two reactants: the one that runs out first gives the product */
static sci_field_t const limit_f[] = {
    { 'm', "Mass of A", "m(A)", SU_MASS, SF_POS },
    { 'V', "or volume of A", "V(A)", SU_VOLCM, SF_POS },
    { 'D', "Density of A", "density(A)", SU_DENS, SF_POS },
    { 'M', "Mr of A", "Mr(A)", NULL, SF_POS | SF_MR },
    { 'n', "Moles of A", "n(A)", SU_MOL, SF_POS | SF_STEP },
    { 'a', "A in equation", "A", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'r', "Mass of B", "m(B)", SU_MASS, SF_POS },
    { 'W', "or volume of B", "V(B)", SU_VOLCM, SF_POS },
    { 'E', "Density of B", "density(B)", SU_DENS, SF_POS },
    { 'N', "Mr of B", "Mr(B)", NULL, SF_POS | SF_MR },
    { 'k', "Moles of B", "n(B)", SU_MOL, SF_POS | SF_STEP },
    { 'b', "B in equation", "B", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'c', "Product in equation", "product", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'S', "Mr of product", "Mr(product)", NULL, SF_POS | SF_MR },
    { 'Y', "Percentage yield", "% yield", SU_PC, SF_PCT, .ph = "(empty: 100)" },
};
static bool one_reactant(char m, char V, char D, char M, char n, char const *w, double *out)
{
    if(sci_has(n)) {
        *out = sci_v(n);
        if(sci_has(m) && sci_has(M) && fabs(sci_v(m) / sci_v(M) - *out) > 0.02 * *out) return sci_fail("The values don't agree", "The moles, and the mass and Mr");
        return true;
    }
    double g = sci_v(m);
    if(!sci_has(m)) {
        if(!sci_has(V) || !sci_has(D)) { char t[60]; snprintf(t, sizeof t, "Fill in the mass of %s", w); return sci_fail("Not enough values", t); }
        g = sci_v(V) * sci_v(D);
        sci_line("Mass of %s=density" S_X "volume=%s" S_X "%s=%s g", w, sci_n(sci_v(D), 0), sci_n(sci_v(V), 0), sci_n(g, 0));
    }
    if(!sci_has(M)) { char t[60]; snprintf(t, sizeof t, "Fill in the Mr of %s", w); return sci_fail("Not enough values", t); }
    *out = g / sci_v(M);
    sci_line("Moles of %s=" SFRAC("m", "Mr") "=" SFRAC("%s", "%s") "=%s mol", w, sci_n(g, 0), sci_n(sci_v(M), 0), sci_n(*out, 0));
    return true;
}
static bool limiting(void)
{
    if(!sci_has('a') || !sci_has('b')) return sci_fail("Not enough values", "Fill in A and B in equation");
    if(!sci_has('c') && (sci_has('S') || sci_has('Y'))) return sci_fail("Not enough values", "Fill in Product in equation");
    double A, B, a = sci_v('a'), b = sci_v('b'), c = sci_v('c');
    if(!one_reactant('m', 'V', 'D', 'M', 'n', "A", &A) || !one_reactant('r', 'W', 'E', 'N', 'k', "B", &B)) return false;
    double need = A * b / a;
    sci_line("A needs %s" S_X SFRAC("%s", "%s") "=%s mol of B", sci_n(A, 0), sci_n(b, 0), sci_n(a, 0), sci_n(need, 0));
    bool same = fabs(need - B) < 1e-6 * B, exA = B < need;
    sci_line(same ? "There is just enough of both" : exA ? "There is %s mol of B: B runs out, A is in excess"
                  : "There is %s mol of B: B is in excess, A runs out", sci_n(B, 0));
    sci_ans_text("In excess", same ? "neither" : exA ? "A" : "B");
    if(isnan(c)) return true;                   /* only which runs out was asked */
    double p = same || !exA ? A * c / a : B * c / b;
    sci_line("Moles of product=%s" S_X SFRAC("%s", "%s") "=%s mol", sci_n(same || !exA ? A : B, 0), sci_n(c, 0), sci_n(same || !exA ? a : b, 0), sci_n(p, 0));
    if(!sci_has('S')) { sci_ans("Moles of product", p, "mol", 0); return true; }
    double t = p * sci_v('S'), y = sci_has('Y') ? sci_v('Y') : 100;
    sci_line("Theoretical mass=%s" S_X "%s=%s g", sci_n(p, 0), sci_n(sci_v('S'), 0), sci_n(t, 0));
    if(y != 100) sci_line("Mass=" SFRAC("%s", "100") S_X "%s=%s g", sci_n(y, 0), sci_n(t, 0), sci_n(t * y / 100, 0));
    sci_ans("Mass of product", t * y / 100, "g", 0);
    return true;
}

static sci_field_t const atom_f[] = {
    { 'P', "Mr of the product", "Mr(product)", NULL, SF_POS | SF_MR },
    { 'p', "Product in equation", "p", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'A', "Mr of reactant 1", "Mr" "1", NULL, SF_POS | SF_MR },
    { 'a', "1 in equation", "a", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'B', "Mr of reactant 2", "Mr" "2", NULL, SF_GE0 | SF_MR | SF_SOFT, .ph = "(none)" },
    { 'b', "2 in equation", "b", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'C', "Mr of reactant 3", "Mr" "3", NULL, SF_GE0 | SF_MR | SF_SOFT, .ph = "(none)" },
    { 'c', "3 in equation", "c", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'E', "Atom economy", "% atom economy", SU_PC, SF_PCT },
};
static char const *mr_line(char f, char const *k)       /* "2x18.0" */
{
    static char t[2][40];
    static int i;
    i ^= 1;
    snprintf(t[i], sizeof t[0], strcmp(k, "1") ? "%s" S_X "%s" : "%.0s%s", k, sci_n(sci_v(f), 0));
    return t[i];
}
static bool atom_economy(void)
{
    if(!sci_has('P') || !sci_has('A')) return sci_fail("Not enough values", "Fill in Mr of the product and of reactant 1");
    if(!sci_has('p') || !sci_has('a') || (sci_has('B') && !sci_has('b')) || (sci_has('C') && !sci_has('c'))) return sci_fail("Not enough values", "Fill in the numbers in the equation");
    if(sci_has('E')) return sci_fail("Nothing to find", "Clear Atom economy ([DEL])");
    double top = sci_v('p') * sci_v('P'), bot = 0;
    char t[140] = "";
    static char const s[] = "AaBbCc";
    for(int i = 0; i < 6; i += 2) if(sci_has(s[i]) && sci_v(s[i]) > 0) {
        bot += sci_v(s[i]) * sci_v(s[i + 1]);
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", i ? "+" : "", mr_line(s[i], sci_n(sci_v(s[i + 1]), 0)));
    }
    sci_line("%% atom economy=" SFRAC("Mr of desired product", "sum of Mr of all reactants") S_X "100");
    sci_line("  =" SFRAC("%s", "%s") S_X "100=" SFRAC("%s", "%s") S_X "100=%s %%", mr_line('P', sci_n(sci_v('p'), 0)), t, sci_n(top, 0), sci_n(bot, 0), sci_n(100 * top / bot, -7));
    if(top > bot * 1.0001) return sci_fail("Check the values:", "The atom economy would be over 100 %");
    sci_ans("Atom economy", 100 * top / bot, "%", 0);
    return true;
}

/* titration: what is in the burette (known) and the sample */
static sci_field_t const titr_f[] = {
    { 'c', "Conc. in burette", "c", SU_CONC, SF_POS },
    { 'T', "Titre", "V", SU_VOL, SF_POS, .lo = 5e-4, .hi = 0.2 },
    { 'n', "Moles from burette", "n", SU_MOL, SF_POS | SF_STEP },
    { 'X', "Equations", NULL, NULL, 0, .opts = "One|Two (through I\xe5\xd2)|One, less another" },
    { 'a', "Burette in equation", "burette", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'b', "Sample in equation", "sample", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 5 },
    { 'z', "Moles of the other", "n(other)", SU_MOL, SF_GE0 | SF_ASK, .ph = "(2nd titration)", .when = 'X', .on = 4 },
    { 'd', "Link (I\xe5\xd2) in it", "link", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 2 },
    { 'e', "Link in the other", "link", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 2 },
    { 'f', "Sample in the other", "sample", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'X', .on = 2 },
    { 'j', "Moles of link", "n(link)", SU_MOL, SF_POS | SF_STEP, .when = 'X', .on = 2 },
    { 's', "Moles in the sample", "n(sample)", SU_MOL, SF_POS | SF_STEP },
    { 'V', "Volume of sample", "V(sample)", SU_VOL, SF_POS },
    { 'C', "Conc. of sample", "c(sample)", SU_CONC, SF_POS },
    { 'F', "Made up to (flask)", "V(flask)", SU_VOL, SF_POS, .ph = "(empty: not diluted)" },
    { 'N', "Moles in the flask", "n(flask)", SU_MOL, SF_POS | SF_STEP },
    { 'O', "Volume diluted", "V(original)", SU_VOL, SF_POS, .ph = "(before dilution)" },
    { 'Q', "Conc. before dilution", "c(original)", SU_CONC, SF_POS },
    { 'M', "Mr of the substance", "Mr", NULL, SF_POS | SF_MR },
    { 'm', "Mass of the substance", "m", SU_MASS, SF_POS },
    { 'D', "Density of original", "density", SU_DENS, SF_POS },
    { 'W', "Mass of whole sample", "m(whole)", SU_MASS, SF_POS },
    { 'P', "Percentage by mass", "%", SU_PC, SF_PCT },
};
static char const *const titr_e[] = {
    "n=c*T", "X0:s=n*b/a", "X2:s=n*b/a-z", "X1:j=n*d/a", "X1:s=j*f/e", "s=C*V", "N=s*F/V", "?F:N=s", "N=Q*O", "m=N*M", "W=D*O*1000", "P=100*m/W", 0 };

static bool titration(void)
{
    if(sci_has('O') && !sci_has('F')) return sci_fail("Not enough values", "Fill in Made up to: the volume after diluting");
    bool P = sci_has('P');
    if(!sci_solve_eqs()) return false;
    if(!P && sci_has('P') && sci_opt('X') != 2) sci_check("!Taken: nothing else in it reacts");
    return true;
}

static sci_field_t const dil_f[] = {
    { 'c', "Conc. before", "c\xe5\xd1", SU_CONC, SF_POS },
    { 'V', "Volume before", "V\xe5\xd1", SU_VOL, SF_POS },
    { 'C', "Conc. after", "c\xe5\xd2", SU_CONC, SF_POS },
    { 'W', "Total volume after", "V\xe5\xd2", SU_VOL, SF_POS },
    { 'A', "Water added", "water", SU_VOL, SF_GE0 },
};
static char const *const dil_e[] = { "W=V+A", "C=c*V/W", 0 };

/* back titration: too much of something is added to the sample and what is left of it is titrated. Two places a part may
   be taken from: the mixture (titrated) and the sample's own solution (added) */
static sci_field_t const back_f[] = {
    { 'm', "Mass added in excess", "m(added)", SU_MASS, SF_POS },
    { 'M', "Mr of what was added", "Mr(added)", NULL, SF_POS | SF_MR },
    { 'c', "or its concentration", "c(added)", SU_CONC, SF_POS },
    { 'V', "and its volume", "V(added)", SU_VOL, SF_POS },
    { 'n', "Moles added", "n(added)", SU_MOL, SF_POS | SF_STEP },
    { 'k', "Conc. in burette", "c", SU_CONC, SF_POS },
    { 'T', "Titre", "V", SU_VOL, SF_POS, .lo = 5e-4, .hi = 0.2 },
    { 'b', "Moles from burette", "n(burette)", SU_MOL, SF_POS | SF_STEP },
    { 'p', "Burette in equation", "burette", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'q', "Added one in it", "added", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 't', "Volume titrated", "V(titrated)", SU_VOL, SF_POS, .ph = "(empty: all of it)" },
    { 'F', "out of a flask of", "V(flask)", SU_VOL, SF_POS, .ph = "(if only a part)" },
    { 'L', "Moles left over", "n(left)", SU_MOL, SF_POS | SF_STEP },
    { 'u', "Moles that reacted", "n(reacted)", SU_MOL, SF_POS | SF_STEP },
    { 'r', "Added, with the sample", "added", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 's', "Sample in that equation", "sample", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'z', "Such ions in 1 formula", "ions", NULL, IONS, .def = 1, .say = "Reacting ions in 1 formula: %s (Al\xe5\xd2(SO\xe5\xd4)\xe5\xd3 has 2 Al\xe5\xc3\xe5\xcb)" },
    { 'x', "Moles of the sample", "n(sample)", SU_MOL, SF_POS | SF_STEP },
    { 'v', "Volume of sample used", "V(used)", SU_VOL, SF_POS, .ph = "(empty: all of it)" },
    { 'G', "from a flask of", "V(made up)", SU_VOL, SF_POS, .ph = "(if only a part)" },
    { 'N', "Moles in all of it", "n(all)", SU_MOL, SF_POS | SF_STEP },
    { 'R', "Mr of the substance", "Mr", NULL, SF_POS | SF_MR },
    { 'w', "Mass of it, if pure", "m(pure)", SU_MASS, SF_POS | SF_STEP },
    { 'W', "Mass of the sample", "m(sample)", SU_MASS, SF_POS },
    { 'P', "Percentage by mass", "%", SU_PC, SF_PCT | SF_SOFT, .def = 100, .ph = "(find, or 100)" },
    { 'H', "Mr without its water", "Mr(dry)", NULL, SF_POS | SF_MR, .ph = "(for x in .xH\xe5\xd2O)" },
};
static char const *const back_e[] = {
    "n=m/M", "n=c*V", "b=k*T", "L=b*q*F/(p*t)", "?F:L=b*q/p", "u=n-L", "x=u*s/(r*z)", "N=x*G/v", "?G:N=x", "w=N*R", "P=100*w/W", 0 };
static bool back_titration(void)
{
    if(sci_has('t') != sci_has('F')) return sci_fail("Not enough values", sci_has('t') ? "Fill in the flask it was taken out of" : "Fill in Volume titrated");
    if(sci_has('v') != sci_has('G')) return sci_fail("Not enough values", sci_has('v') ? "Fill in the flask the sample is from" : "Fill in Volume of sample used");
    if(!sci_has('p') || !sci_has('q')) return sci_fail("Not enough values", "Fill in: Burette in equation, Added one in it");
    if(!sci_has('r') || !sci_has('s')) return sci_fail("Not enough values", "Fill in: Added and Sample, in their equation");
    if((sci_has('F') && sci_v('t') > sci_v('F')) || (sci_has('G') && sci_v('v') > sci_v('G'))) return sci_fail("Check the volumes:", "A part can't be more than its flask");
    if(!sci_solve_eqs()) return false;
    if(sci_has('P') && !sci_sf('P') && sci_v('P') == 100 && sci_has('W')) sci_check("No percentage given: the sample is taken as pure");
    if(sci_has('H') && sci_has('R')) {
        double x = (sci_v('R') - sci_v('H')) / 18.0;
        sci_line("x=" SFRAC("%s-%s", "18.0") "=%s", sci_n(sci_v('R'), 0), sci_n(sci_v('H'), 0), sci_n(x, 3));
        if(x < 0.5) return sci_fail("Check the values:", "There is no room for any water");
        char t[12];
        snprintf(t, sizeof t, "%.0f", x);
        if(fabs(x - round(x)) > 0.1) sci_check("x is %s: the nearest whole number is given", sci_n(x, 3));
        sci_ans_text("x in .xH\xe5\xd2O", t);
    }
    return true;
}

/* titres: the concordant ones (within 0.10 cm3 of each other) and their mean */
static sci_grid_t const titre_g = { 6, 3, { "Final / cm" S3, "Initial / cm" S3, "or titre / cm" S3 }, "nnn" };
static bool mean_titre(void)
{
    double t[6];
    int n = 0;
    for(int r = 0; r < 6; r++) {
        double f = sci_num(r, 0), i = sci_num(r, 1), v = sci_num(r, 2);
        if(isnan(f) && isnan(v)) continue;
        if(isnan(v)) {
            v = f - (isnan(i) ? 0 : i);
            sci_line("Titre %d=%.2f-%.2f=%.2f cm" S3, n + 1, f, isnan(i) ? 0 : i, v);
        }
        if(v <= 0) return sci_fail("Check the readings:", "Final must be more than initial");
        t[n++] = v;
    }
    if(n < 2) return sci_fail("Not enough values", "Fill in two titres or more");
    double lo = 0, sum = 0;
    int best = 0;
    for(int i = 0; i < n; i++) {                /* the most within 0.10 from titre i up; as good: the closer ones */
        int k = 0;
        double s = 0, hi = t[i];
        for(int j = 0; j < n; j++) if(t[j] >= t[i] - 1e-9 && t[j] <= t[i] + 0.10 + 1e-6) { k++; s += t[j]; if(t[j] > hi) hi = t[j]; }
        if(k > best) { best = k; lo = t[i]; sum = s; }
    }
    if(best < 2) return sci_fail("No concordant titres", "None are within 0.10 cm" S3 " of each other");
    char u[100] = "";
    int o = 0;
    for(int j = 0; j < n; j++) if(t[j] >= lo - 1e-9 && t[j] <= lo + 0.10 + 1e-6) o += snprintf(u + o, sizeof u - o, "%s%.2f", o ? "+" : "", t[j]);
    sci_line("Concordant titres (within 0.10 cm" S3 "): %d of %d", best, n);
    sci_line("Mean=" SFRAC("%s", "%d") "=%s cm" S3, u, best, sci_n(sum / best, -7));
    sci_ans("Mean titre", sum / best, "cm" S3, -2);
    return true;
}


/* chemistry's: a second reading, and what the % is of a result worked out from them */
sci_field_t const sci_unc_f[] = {
    { 'u', "Uncertainty each time", "uncertainty", NULL, SF_POS, .ph = "(or the total)" },
    { 'n', "Number of readings", "readings", NULL, SF_DEF | SF_EXACT | SF_POS | SF_WHOLE, .def = 1, .say = "Readings counted: %s (a titre has 2)" },
    { 'x', "Value measured", "value", NULL, SF_POS },
    { 'P', "Percentage uncertainty", "%", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'v', "2nd one's uncertainty", "uncertainty", NULL, SF_POS, .ph = "(if there is one)" },
    { 'm', "2nd one's readings", "readings", NULL, SF_DEF | SF_EXACT | SF_POS | SF_WHOLE, .def = 1, .say = "Readings of the 2nd: %s" },
    { 'y', "2nd value measured", "value", NULL, SF_POS },
    { 'Q', "2nd % uncertainty", "%", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'T', "Total % uncertainty", "total %", SU_PC, SF_POS, .lo = 0, .hi = 100 },
    { 'r', "Result found from it", "result", NULL, SF_POS, .ph = "(optional)" },
    { 'R', "Uncertainty in result", "uncertainty", NULL, SF_POS },
};
char const *const sci_unc_e[] = { "P=100*n*u/x", "Q=100*m*v/y", "T=P+Q", "R=(P+Q)*r/100", "?Q:R=P*r/100", 0 };
bool sci_uncertain(void)
{
    if(sci_has('v') != sci_has('y') && !sci_has('Q')) return sci_fail("Not enough values", sci_has('v') ? "Fill in the 2nd value measured" : "Fill in the 2nd one's uncertainty");
    return sci_solve_eqs();
}

/* how far n percentages typed as in column c may be from 100 by rounding: half a last place each */
static double pc_slack(int c)
{
    double t = 1e-6;
    for(int r = 0; r < 9; r++) if(sci_cell(r, c)[0] && !isnan(sci_num(r, c))) {
        char const *p = strchr(sci_cell(r, c), '.');
        t += 0.5 * pow(10, p ? -(int)strspn(p + 1, "0123456789") : 0);
    }
    return t;
}
/* empirical formula; anything with a formula may be a row (H2O, a salt: water of crystallisation) */
static sci_grid_t const emp_g = { 7, 2, { "Element", "% or mass" }, "fn" };
static sci_field_t const emp_f[] = { { 'M', "Mr of the compound", "Mr", NULL, SF_POS, .ph = "(for molecular)" } };
static void put_formula(char *t, int size, char const *el, int n, bool brackets)
{
    int o = (int)strlen(t);
    snprintf(t + o, size - o, n == 1 ? "%s" : brackets ? "(%s)%d" : "%s%d", el, n);
}
/* what the n[k] over the smallest must be times to be whole, 2 % of it, as the data allow; 0: nothing up to 6 */
static int whole_ratio(double const *n, int k, double low)
{
    for(int t = 1; t <= 6; t++) {
        bool ok = true;
        for(int i = 0; i < k; i++) {
            double x = n[i] / low * t, tol = x > 12 ? 0.25 : fmin(0.15, fmax(0.05, 0.02 * x));
            if(fabs(x - round(x)) > tol) ok = false;
        }
        if(ok) return t;
    }
    return 0;
}
static bool empirical(void)
{
    double q[7], n[7], low = 1e99, sum = 0;
    char const *el[7];
    int k = 0, blank = -1, water = -1;
    sci_mol_t m;
    for(int r = 0; r < 7; r++) {
        if(!sci_cell(r, 0)[0]) { if(!isnan(sci_num(r, 1))) return sci_fail("Not enough values", "A row has no element"); continue; }
        if(!sci_formula(sci_cell(r, 0), &m) || !m.nel) return sci_fail("Not a formula", sci_cell(r, 0));
        double x = sci_num(r, 1);
        if(isnan(x)) { if(blank >= 0) return sci_fail("Not enough values", "Fill in % or mass (one may be empty)"); blank = k; }
        else if(x <= 0) return sci_fail(sci_cell(r, 0), "must be more than 0");
        else sum += x;
        if(!strcmp(sci_cell(r, 0), "H2O")) water = k;
        el[k] = sci_cell(r, 0);
        q[k++] = x;
    }
    if(k < 2) return sci_fail("Not enough values", "Fill in two elements or more");
    if(blank >= 0) {
        if(sum >= 100) return sci_fail("Not enough values", "The percentages are over 100 already");
        q[blank] = 100 - sum;
        sci_line("%s=100-%s=%s %%", el[blank], sci_n(sum, -7), sci_n(q[blank], -7));
    }
    else if(fabs(sum - 100) > pc_slack(1)) sci_check("Total %s: taken as masses, not %%", sci_n(sum, -7));
    char p[64];
    for(int i = 0; i < k; i++) {
        sci_formula(el[i], &m);
        n[i] = q[i] / sci_mr(&m);
        if(n[i] < low) low = n[i];
        sci_pretty(el[i], p, sizeof p);
        sci_line("%s: " SFRAC("%s", "%.1f") "=%s", p, sci_n(q[i], -7), sci_mr(&m), sci_n(n[i], 0));
    }
    char a[120] = "", b[120] = "";
    int mult = whole_ratio(n, k, low);
    for(int i = 0; i < k; i++) {
        snprintf(a + strlen(a), sizeof a - strlen(a), "%s%s", i ? " : " : "", sci_n(n[i] / low, 3));
        snprintf(b + strlen(b), sizeof b - strlen(b), "%s%.0f", i ? " : " : "", n[i] / low * (mult ? mult : 1));
    }
    sci_line("Divide by the smallest, %s: %s", sci_n(low, 0), a);
    if(!mult && water < 0) return sci_fail("No whole-number ratio", "Check the values and the elements");
    if(mult > 1) sci_line(S_X "%d: %s", mult, b); else if(mult) sci_line("Ratio %s", b);
    int c[7];
    bool plain = true;
    char f[64] = "";
    for(int i = 0; i < k; i++) { c[i] = (int)round(n[i] / low * mult); sci_formula(el[i], &m); plain &= m.nel == 1 && m.n[0] == 1; }
    if(water >= 0) {                            /* salt . x H2O */
        int s = -1;
        for(int i = 0; i < k; i++) if(i != water) s = i;
        if(k != 2) return sci_fail("Water of crystallisation:", "Use two rows, the salt and H2O");
        double x = n[water] / n[s];
        sci_line("x=" SFRAC("moles of H\xe5\xd2O", "moles of salt") "=%s", sci_n(x, 0));
        if(x < 0.4) return sci_fail("Check the values:", "There is almost no water");
        sci_ans("x in salt.xH\xe5\xd2O", x, "", 2);
        snprintf(f, sizeof f, "%s.%.0fH2O", el[s], round(x));
        sci_pretty(f, p, sizeof p);
        sci_ans_text("Formula", p);
        return true;
    }
    double fm = 0;
    for(int i = 0; i < k; i++) { put_formula(f, sizeof f, el[i], c[i], !plain && !(strlen(el[i]) <= 2 && !isdigit((unsigned char)el[i][strlen(el[i]) - 1]))); sci_formula(el[i], &m); fm += c[i] * sci_mr(&m); }
    sci_pretty(f, p, sizeof p);
    sci_ans_text("Empirical formula", p);
    if(sci_has('M')) {
        double t = sci_v('M') / fm;
        int w = (int)round(t);
        sci_line("Mr of %s=%s; " SFRAC("%s", "%s") "=%s", p, sci_n(fm, -7), sci_n(sci_v('M'), -7), sci_n(fm, -7), sci_n(t, 3));
        if(w < 1 || fabs(t - w) > 0.06 * w) return sci_fail("Mr doesn't fit", "It is not a whole number of empirical formulae");
        f[0] = 0;
        for(int i = 0; i < k; i++) put_formula(f, sizeof f, el[i], c[i] * w, !plain);
        sci_pretty(f, p, sizeof p);
        sci_ans_text("Molecular formula", p);
    }
    return true;
}

/* molecular formula from the empirical one and Mr, or a mass spectrum's peak */
static sci_field_t const molec_f[] = {
    { 'E', "Empirical formula", "Mr(empirical)", NULL, SF_POS | SF_MR },
    { 'M', "Mr, or m/z of the peak", "Mr", NULL, SF_POS },
    { 'I', "The value is", NULL, NULL, 0, .opts = "Mr, or m/z of M\xe5\xcb|m/z of MH\xe5\xcb (electrospray)" },
};
static bool molecular(void)
{
    if(!sci_has('E') || !sci_has('M')) return sci_fail("Not enough values", "Fill in the empirical formula and Mr");
    sci_mol_t m;
    char const *s = sci_typed('E');
    if(!sci_formula(s, &m)) return sci_fail("Not a formula", "Type the empirical formula, eg CH2O");
    double M = sci_v('M');
    char a[160], p[64], f[64] = "";
    if(sci_opt('I')) { sci_line("MH\xe5\xcb has one H more: Mr=%s-1=%s", sci_n(M, -7), sci_n(M - 1, -7)); M -= 1; }
    sci_mr_sum(&m, a, sizeof a);
    sci_pretty(s, p, sizeof p);
    sci_line("Mr of %s=%s=%.1f", p, a, sci_mr(&m));
    double t = M / sci_mr(&m);
    int w = (int)round(t);
    sci_line(SFRAC("%s", "%.1f") "=%s", sci_n(M, -7), sci_mr(&m), sci_n(t, 3));
    if(w < 1 || fabs(t - w) > 0.05 * w) return sci_fail("Mr doesn't fit", "It is not a whole number of empirical formulae");
    if(fabs(M - w * sci_mr(&m)) > 0.6) sci_check(sci_opt('I') ? "%s is taken as %d" : "%s is taken as %d. If the value is m/z of MH\xe5\xcb, choose it", sci_n(t, 3), w);
    for(int i = 0; i < m.nel; i++) put_formula(f, sizeof f, sci_el(m.z[i]), (int)m.n[i] * w, false);
    sci_pretty(f, p, sizeof p);
    sci_ans_text("Molecular formula", p);
    return true;
}

/* combustion analysis: C from the CO2, H from the H2O, O by difference */
static sci_field_t const comb_f[] = {
    { 'X', "It contains", NULL, NULL, SF_ASK, .opts = "(choose)|C, H and O|C and H only" },
    { 'm', "Mass burned", "m", SU_MASS, SF_POS },
    { 'n', "or moles burned", "n", SU_MOL, SF_POS },
    { 'c', "Mass of CO\xe5\xd2", "m(CO\xe5\xd2)", SU_MASS, SF_POS },
    { 'C', "or moles of CO\xe5\xd2", "n(CO\xe5\xd2)", SU_MOL, SF_POS },
    { 'w', "Mass of H\xe5\xd2O", "m(H\xe5\xd2O)", SU_MASS, SF_POS },
    { 'W', "or moles of H\xe5\xd2O", "n(H\xe5\xd2O)", SU_MOL, SF_POS },
    { 'M', "Mr of the compound", "Mr", NULL, SF_POS, .ph = "(for molecular)" },
};
static bool burnt(char m, char n, double mr, char const *f, double *out)
{
    if(!sci_has(m) && !sci_has(n)) { char t[60]; snprintf(t, sizeof t, "Fill in the mass or moles of %s", f); return sci_fail("Not enough values", t); }
    if(sci_has(m)) {
        *out = sci_v(m) / mr;
        sci_line("Moles of %s=" SFRAC("%s", "%.1f") "=%s mol", f, sci_n(sci_v(m), 0), mr, sci_n(*out, 0));
        if(sci_has(n) && fabs(sci_v(n) - *out) > 0.02 * *out) return sci_fail("The values don't agree", f);
    }
    else *out = sci_v(n);
    return true;
}
static bool combustion(void)
{
    bool ox = sci_opt('X') == 1;
    double q[3], h, M = sci_v('M'), m = sci_v('m'), n = sci_v('n');
    if(!burnt('c', 'C', 44, "CO\xe5\xd2", &q[0]) || !burnt('w', 'W', 18, "H\xe5\xd2O", &h)) return false;
    q[1] = 2 * h;
    if(sci_has('m') && sci_has('n')) {
        if(!sci_has('M')) { M = m / n; sci_line("Mr=" SFRAC("%s", "%s") "=%s", sci_n(m, 0), sci_n(n, 0), sci_n(M, 0)); }
        else if(fabs(m / n - M) > 0.02 * M) return sci_fail("The values don't agree", "Mass, moles and Mr");
    }
    if(ox && isnan(m) && isnan(n)) return sci_fail("Not enough values", "Oxygen is by difference: fill in the mass burned");
    if(ox && isnan(m) && isnan(M)) return sci_fail("Not enough values", "Oxygen is by difference: fill in Mr, or the mass");
    char f[48] = "", p[64];
    static char const el[3][2] = { "C", "H", "O" };
    if(!isnan(n) && (!ox || !isnan(M))) {                 /* the moles burned: atoms in 1 mol straight away */
        double c[3] = { q[0] / n, q[1] / n, 0 }, left = isnan(M) ? 0 : M - 12 * round(c[0]) - round(c[1]);
        sci_line("C atoms in 1 molecule=" SFRAC("%s", "%s") "=%s", sci_n(q[0], 0), sci_n(n, 0), sci_n(c[0], 3));
        sci_line("H atoms=" SFRAC("2" S_X "%s", "%s") "=%s", sci_n(h, 0), sci_n(n, 0), sci_n(c[1], 3));
        if(!isnan(M)) sci_line("Mr left for O=%s-12.0" S_X "%.0f-1.0" S_X "%.0f=%s", sci_n(M, -7), round(c[0]), round(c[1]), sci_n(left, -5));
        if(ox) { c[2] = left / 16; sci_line("O atoms=" SFRAC("%s", "16.0") "=%s", sci_n(left, -5), sci_n(c[2], 3)); }
        else if(fabs(left) > 1.5) return sci_fail("C and H don't make up the Mr", left > 0 ? "It has something else in it, eg oxygen" : "Check the values");
        for(int i = 0; i < 2 + ox; i++) {
            if(c[i] < 0.5 || fabs(c[i] - round(c[i])) > (i == 2 ? 0.1 : fmax(0.1, 0.02 * c[i]))) { char t[60]; snprintf(t, sizeof t, "%s atoms would be %s", el[i], sci_n(c[i], 3)); return sci_fail("Check the values:", t); }
            put_formula(f, sizeof f, el[i], (int)round(c[i]), false);
        }
        sci_pretty(f, p, sizeof p);
        sci_ans_text("Molecular formula", p);
        return true;
    }
    double g = 12 * q[0] + q[1];
    sci_line("Mass of C=%s" S_X "12.0=%s g", sci_n(q[0], 0), sci_n(12 * q[0], 0));
    sci_line("Moles of H=2" S_X "%s=%s mol, mass of H=%s g", sci_n(h, 0), sci_n(q[1], 0), sci_n(q[1], 0));
    if(ox) {
        double o = m - g;
        sci_line("Mass of O=%s-%s-%s=%s g", sci_n(m, 0), sci_n(12 * q[0], 0), sci_n(q[1], 0), sci_n(o, 0));
        if(o < -0.01 * m) return sci_fail("Check the values:", "C and H weigh more than the sample");
        if(o < 0.02 * m) return sci_fail("There is no oxygen in it", "C and H are all of the mass: choose C and H only");
        q[2] = o / 16;
        sci_line("Moles of O=" SFRAC("%s", "16.0") "=%s mol", sci_n(o, 0), sci_n(q[2], 0));
    }
    else if(!isnan(m) && fabs(m - g) > 0.02 * m) return sci_fail(m > g ? "C and H are not all of the mass" : "C and H weigh more than the sample", m > g ? "It has something else in it, eg oxygen" : "Check the values");
    int k = 2 + ox;
    double low = 1e99;
    for(int i = 0; i < k; i++) low = fmin(low, q[i]);
    char a[80] = "", b[60] = "";
    int mult = whole_ratio(q, k, low);
    for(int i = 0; i < k; i++) {
        snprintf(a + strlen(a), sizeof a - strlen(a), "%s%s", i ? " : " : "", sci_n(q[i] / low, 3));
        snprintf(b + strlen(b), sizeof b - strlen(b), "%s%.0f", i ? " : " : "", q[i] / low * mult);
    }
    sci_line("C : H%s, divide by the smallest, %s: %s", ox ? " : O" : "", sci_n(low, 0), a);
    if(!mult) return sci_fail("No whole-number ratio", "Check the values");
    sci_line(mult > 1 ? S_X "%d: %s" : "%.0dRatio %s", mult > 1 ? mult : 0, b);
    double fm = 0;
    for(int i = 0; i < k; i++) { int c = (int)round(q[i] / low * mult); put_formula(f, sizeof f, el[i], c, false); fm += c * (i ? i == 1 ? 1 : 16 : 12); }
    sci_pretty(f, p, sizeof p);
    sci_ans_text("Empirical formula", p);
    if(!isnan(M)) {
        double t = M / fm;
        int w = (int)round(t);
        sci_line("Mr of %s=%s; " SFRAC("%s", "%s") "=%s", p, sci_n(fm, -7), sci_n(M, -7), sci_n(fm, -7), sci_n(t, 3));
        if(w < 1 || fabs(t - w) > 0.06 * w) return sci_fail("Mr doesn't fit", "It is not a whole number of empirical formulae");
        f[0] = 0;
        for(int i = 0; i < k; i++) put_formula(f, sizeof f, el[i], (int)round(q[i] / low * mult) * w, false);
        sci_pretty(f, p, sizeof p);
        sci_ans_text("Molecular formula", p);
    }
    return true;
}

/* n in a formula, or its metal M, from the Mr */
static sci_field_t const nin_f[] = {
    { 'X', "The formula is", NULL, NULL, SF_ASK, .opts = "(choose)|a salt with .nH\xe5\xd2O|CnH2n+2 (alkane)|CnH2n (alkene)|CnH2n+1OH (alcohol)|CnH2n+1COOH (acid)|another, with (CH\xe5\xd2)n|with a metal M" },
    { 'M', "Mr of all of it", "Mr", NULL, SF_POS },
    { 'm', "or its mass", "m", SU_MASS, SF_POS },
    { 'n', "and its moles", "n", SU_MOL, SF_POS },
    { 'S', "The rest of it", "Mr(rest)", NULL, SF_POS | SF_MR, .ph = "eg Na\xe5\xd2" "CO\xe5\xd3, or Mr", .when = 'X', .on = 0xc2 },
    { 'k', "Number of (CH\xe5\xd2)n in it", "chains", NULL, SF_DEF | SF_EXACT | SF_POS | SF_WHOLE, .def = 1, .when = 'X', .on = 64, .say = "Chains with (CH\xe5\xd2)n counted: %s (a triester has 3)" },
    { 'a', "Atoms of M in it", "atoms", NULL, RATIO, .ph = "(1, 2...)", .when = 'X', .on = 128 },
};
static bool metal(int z)
{
    return z == 3 || z == 4 || (z >= 11 && z <= 13) || (z >= 19 && z <= 31) || (z >= 37 && z <= 50) || (z >= 55 && z <= 83) || (z >= 87 && z <= 95);
}
static bool number_in(void)
{
    static struct { double mr; char const *f; } const fix[] = { { 2, "H\xe5\xd2" }, { 0, "" }, { 18, "H\xe5\xd2O" }, { 46, "HCOOH" } };
    int o = sci_opt('X');
    double M = sci_v('M'), rest;
    char t[24], p[64];
    if(!sci_has('M')) {
        if(!sci_has('m') || !sci_has('n')) return sci_fail("Not enough values", "Fill in the Mr, or the mass and the moles");
        M = sci_v('m') / sci_v('n');
        sci_line("Mr=" SFRAC("m", "n") "=" SFRAC("%s", "%s") "=%s", sci_n(sci_v('m'), 0), sci_n(sci_v('n'), 0), sci_n(M, 0));
        sci_ans("Mr", M, "", 0);
    }
    else if(sci_has('m') && sci_has('n') && fabs(sci_v('m') / sci_v('n') - M) > 0.02 * M) return sci_fail("The values don't agree", "The Mr, and the mass and moles");
    if(o >= 2 && o <= 5) rest = fix[o - 2].mr;
    else {
        if(!sci_has('S')) return sci_fail("Not enough values", o == 1 ? "Fill in the salt without its water" : o == 7 ? "Fill in the rest: M is left out" : "Fill in the rest: (CH\xe5\xd2)n is left out");
        rest = sci_v('S');
        sci_mol_t m;
        if(sci_formula(sci_typed('S'), &m) && m.nel) { char q[160]; sci_mr_sum(&m, q, sizeof q); sci_pretty(sci_typed('S'), p, sizeof p); sci_line("Mr of %s=%s=%.1f", p, q, rest); }
    }
    double left = M - rest;
    if(rest > 0) sci_line("%s-%s=%s", sci_n(M, 0), sci_n(rest, -7), sci_n(left, -5));
    if(left <= 0) return sci_fail("Check the values:", "The rest is already more than the Mr");
    if(o == 7) {
        if(!sci_has('a')) return sci_fail("Not enough values", "Fill in: Atoms of M in it");
        double A = left / sci_v('a');
        sci_line("Ar of M=" SFRAC("%s", "%s") "=%s", sci_n(left, -5), sci_n(sci_v('a'), 0), sci_n(A, 0));
        int b1 = 0, b2 = 0;
        for(int z = 3; z <= 95; z++) if(metal(z)) {
            double d = fabs(sci_ar(z) - A);
            if(!b1 || d < fabs(sci_ar(b1) - A)) { b2 = b1; b1 = z; }
            else if(!b2 || d < fabs(sci_ar(b2) - A)) b2 = z;
        }
        if(fabs(sci_ar(b1) - A) > fmax(1.5, 0.03 * A)) return sci_fail("No metal has this Ar", "Check the values and the rest of the formula");
        sci_ans("Ar of M", A, "", 0);
        snprintf(t, sizeof t, "%s (%.1f)", sci_el(b1), sci_ar(b1));
        sci_ans_text("Nearest metal", t);
        if(fabs(sci_ar(b2) - A) < fmax(1.5, 0.03 * A)) sci_check("Also near: %s (%.1f). Its group or charge decides", sci_el(b2), sci_ar(b2));
        return true;
    }
    double u = o == 1 ? 18 : 14, k = o == 6 ? sci_v('k') : 1, x = left / (u * k);
    if(k != 1) sci_line("In each chain: " SFRAC("%s", "%s") "=%s", sci_n(left, -5), sci_n(k, 0), sci_n(left / k, -5));
    sci_line("n=" SFRAC("%s", "%.1f") "=%s", sci_n(left / k, -5), u, sci_n(x, 3));
    double off = fabs(x - round(x));
    if(x < 0.5 || (o != 1 && off > fmax(0.1, 0.01 * x))) { snprintf(p, sizeof p, "n would be %s, not a whole number", sci_n(x, 3)); return sci_fail("Check the values:", p); }
    if(off > 0.1) sci_check("n is %s: the nearest whole number is given", sci_n(x, 3));
    int N = (int)round(x);
    snprintf(t, sizeof t, "%d", N);
    sci_ans_text("n", t);
    if(o >= 2 && o <= 5) {
        char f[40] = "";
        put_formula(f, sizeof f, "C", N, false);
        put_formula(f, sizeof f, "H", 2 * N + (o == 2 ? 2 : o != 3), false);
        strcat(f, o == 4 ? "OH" : o == 5 ? "COOH" : "");
        sci_pretty(f, p, sizeof p);
        sci_ans_text("Formula", p);
    }
    return true;
}

/* gases at one temperature and pressure: volumes react in the ratio of the equation */
static char const *const gv_names[] = { "A (reactant)", "B (reactant)", "C (product)", "D (product)", "E (product)" };
static sci_grid_t const gv_g = { 5, 2, { "Number", "Volume" }, "xn", gv_names };
static sci_field_t const gv_f[] = {
    { 'U', "Volumes are in", NULL, NULL, 0, .opts = "cm" S3 "|dm" S3 "|m" S3 },
    { 'Q', "Not a gas (water?)", NULL, NULL, SF_ASK, .opts = "(choose)|none: all are gases|C is liquid or solid|D is liquid or solid|E is liquid or solid" },
    { 'a', "% of B in its gas", "%", U_PCT, SF_POS | SF_PCT, .ph = "(air: 21 % oxygen)" },
};
static bool gas_volumes(void)
{
    static char const *const un[] = { "cm" S3, "dm" S3, "m" S3 };
    static char const L[] = "ABCDE";
    char const *u = un[sci_opt('U')];
    int liq = sci_opt('Q');                     /* 2..4: C..E */
    double nu[5], v[5], pc = sci_has('a') ? sci_v('a') / 100 : 1, x = 1e300, other = 0;
    int kr = 0, kp = 0, from = -1, side = 0;
    char nm[40];
    for(int i = 0; i < 5; i++) {
        double c = sci_num(i, 0);
        v[i] = sci_num(i, 1);
        bool on = !isnan(c) || !isnan(v[i]);
        if(on && isnan(c)) { sci_check("An empty Number counts as 1"); c = 1; }
        if(on && c <= 0) return sci_fail("Check the table:", "The equation's numbers must be more than 0");
        if(v[i] < 0 || (v[i] == 0 && i >= 2)) return sci_fail("Check the table:", "A volume must be more than 0");
        if(v[i] == 0) return sci_fail("Check the table:", "Nothing reacts without A and B");
        nu[i] = on ? c : 0;
        if(on) side |= i < 2 ? 1 : 2;
        if(!isnan(v[i])) { if(i < 2) kr++; else { kp++; from = i; } }
    }
    if(side != 3) return sci_fail("Not enough values", "Fill in the numbers: a reactant and a product");
    if(liq >= 2 && !nu[liq]) return sci_fail("Check Not a gas:", "That row is empty");
    if(liq >= 2 && !isnan(v[liq])) return sci_fail("Check the table:", "Only a gas has a volume here");
    if(sci_has('a') && !nu[1]) return sci_fail("Check % of B:", "Row B is empty");
    if(kr && kp) return sci_fail("Fill in only", "the reactants' volumes, or one product's");
    if(kp > 1) return sci_fail("Fill in only", "one product's volume");
    if(!kr && !kp) return sci_fail("Not enough values", "Fill in a volume");
    double have[2] = { v[0], v[1] * pc };
    if(pc < 1 && !isnan(v[1])) {
        sci_line("B in its gas=" SFRAC("%s", "100") S_X "%s=%s %s", sci_n(100 * pc, 0), sci_n(v[1], -7), sci_n(have[1], -7), u);
        other = v[1] - have[1];
    }
    else if(!isnan(v[1])) sci_check("B is taken as pure (from air? fill in its %%)");
    if(kp) x = v[from] / nu[from];
    else for(int i = 0; i < 2; i++) if(!isnan(have[i]) && have[i] / nu[i] < x) { x = have[i] / nu[i]; from = i; }
    if(kr == 2) {
        double need = have[0] * nu[1] / nu[0];
        sci_line("%s %s of A needs %s" S_X SFRAC("%s", "%s") "=%s %s of B", sci_n(have[0], -7), u, sci_n(have[0], -7), sci_n(nu[1], 0), sci_n(nu[0], 0), sci_n(need, -7), u);
        sci_line(fabs(need - have[1]) < 1e-6 * need ? "There is just enough B" : need > have[1] ? "There is not enough B: some A is left" : "B is in excess");
    }
    double tot = 0;
    char sum[120] = "";
    for(int i = 0; i < 5; i++) if(nu[i]) {
        double c = x * nu[i];
        if(i < 2) {
            if(isnan(v[i])) {                   /* what it takes */
                sci_line("%c needed=%s" S_X SFRAC("%s", "%s") "=%s %s", L[i], sci_n(v[from] * (from == 1 ? pc : 1), -7), sci_n(nu[i], 0), sci_n(nu[from], 0), sci_n(c, -7), u);
                snprintf(nm, sizeof nm, "Volume of %c needed", L[i]);
                sci_ans(nm, c, u, 3);
                if(i == 1 && pc < 1) {
                    sci_line("Gas with that much B=" SFRAC("100", "%s") S_X "%s=%s %s", sci_n(100 * pc, 0), sci_n(c, -7), sci_n(c / pc, -7), u);
                    sci_ans("Gas needed for B", c / pc, u, 3);
                    other = c / pc - c;
                }
                sci_check("Taken: just enough of what has no volume");
                continue;
            }
            double l = have[i] - c;
            if(l < 1e-9 * have[i]) l = 0;
            if(kr == 2) {
                if(l) sci_line("%c left=%s-%s=%s %s", L[i], sci_n(have[i], -7), sci_n(c, -7), sci_n(l, -7), u);
                snprintf(nm, sizeof nm, "Volume of %c left", L[i]);
                sci_ans(nm, l, u, 3);
            }
            if(l) { tot += l; snprintf(sum + strlen(sum), sizeof sum - strlen(sum), "%s%s", sum[0] ? "+" : "", sci_n(l, -7)); }
        }
        else if(i == liq) sci_line("%c is not a gas: it is not counted", L[i]);
        else {
            if(isnan(v[i])) {
                sci_line("%c formed=%s" S_X SFRAC("%s", "%s") "=%s %s", L[i], sci_n(x * nu[from], -7), sci_n(nu[i], 0), sci_n(nu[from], 0), sci_n(c, -7), u);
                snprintf(nm, sizeof nm, "Volume of %c formed", L[i]);
                sci_ans(nm, c, u, 3);
            }
            tot += c;
            snprintf(sum + strlen(sum), sizeof sum - strlen(sum), "%s%s", sum[0] ? "+" : "", sci_n(c, -7));
        }
    }
    if(other > 0) {
        tot += other;
        snprintf(sum + strlen(sum), sizeof sum - strlen(sum), "%s%s", sum[0] ? "+" : "", sci_n(other, -7));
        sci_line("The rest of B's gas (nitrogen in air) stays: %s %s", sci_n(other, -7), u);
    }
    if(!sum[0]) { sci_line("No gas is left"); sci_ans_text("Total gas after", "0"); return true; }
    sci_line("Total gas after=%s=%s %s", sum, sci_n(tot, -7), u);
    sci_ans("Total gas after", tot, u, 3);
    return true;
}

/* CxHy + (x+y/4)O2 -> xCO2 + y/2 H2O, the water a liquid */
static sci_field_t const chv_f[] = {
    { 'h', "Volume of CxHy", "CxHy", SU_VOL, SF_POS },
    { 'o', "Oxygen at the start", "O\xe5\xd2 at start", SU_VOL, SF_POS },
    { 'K', "Fall in total volume", "fall", SU_VOL, SF_POS | SF_IN, .ph = "(once cooled)" },
    { 's', "Gas after, cooled", "gas after", SU_VOL, SF_POS | SF_STEP, .ph = "(CO\xe5\xd2 and O\xe5\xd2)" },
    { 'l', "Oxygen left (alkali)", "O\xe5\xd2 left", SU_VOL, SF_GE0 | SF_STEP },
    { 'u', "Oxygen used", "O\xe5\xd2 used", SU_VOL, SF_POS | SF_STEP },
    { 'c', "CO\xe5\xd2 formed", "CO\xe5\xd2", SU_VOL, SF_POS | SF_STEP },
    { 'x', "x (C atoms)", "x", NULL, SF_POS | SF_CNT | SF_EXACT },
    { 'y', "y (H atoms)", "y", NULL, SF_POS | SF_CNT | SF_EXACT },
};
static char const *const chv_e[] = { "s=h+o-K", "c=s-l", "u=o-l", "x=c/h", "y=4*(u/h-x)", 0 };
static bool cxhy(void)
{
    sci_line("CxHy+(x+" SFRAC("y", "4") ")O\xe5\xd2 \xe6\x91 xCO\xe5\xd2+" SFRAC("y", "2") "H\xe5\xd2O (liquid)");
    if(!sci_solve_eqs()) return false;
    if(!sci_has('x') || !sci_has('y')) return true;
    double x = sci_v('x'), y = sci_v('y');
    char f[40] = "", p[64];
    if(fabs(x - round(x)) > 0.1 || fabs(y - round(y)) > 0.2 || x < 0.9 || y < 0.8) { snprintf(p, sizeof p, "x would be %s and y %s", sci_n(x, 3), sci_n(y, 3)); return sci_fail("Check the volumes:", p); }
    if(round(y) > 2 * round(x) + 2) return sci_fail("Check the volumes:", "Too many H atoms for the C atoms");
    put_formula(f, sizeof f, "C", (int)round(x), false);
    put_formula(f, sizeof f, "H", (int)round(y), false);
    sci_pretty(f, p, sizeof p);
    sci_ans_text("Formula", p);
    return true;
}

/* mole fractions of any mixture, from moles or masses */
static char const *const mf_names[] = { "A", "B", "C", "D" };
static sci_grid_t const mf_g = { 4, 3, { "Moles", "or mass / g", "Mr or formula" }, "nnt", mf_names };
static sci_field_t const mf_f[] = { { 'P', "Total pressure", "P", SU_PRES, SF_POS, 1, .ph = "(for partial ones)" },
    { 'F', "Mole fraction of A", "fraction", NULL, SF_POS, .ph = "(if given)" } };
static bool mole_fraction(void)
{
    double n[4], tot = 0;
    char t[120] = "", nm[40];
    int k = 0;
    for(int r = 0; r < 4; r++) {
        double g = sci_num(r, 1), M = NAN;
        char const *c = sci_cell(r, 2);
        sci_mol_t m;
        n[r] = sci_num(r, 0);
        if(c[0]) {
            if(isdigit((unsigned char)c[0]) || c[0] == '.') { char *e; M = strtod(c, &e); if(*e || !(M > 0)) return sci_fail("Not an Mr or a formula:", c); }
            else { if(!sci_formula(c, &m) || !m.nel) return sci_fail("Not an Mr or a formula:", c); M = sci_mr(&m); }
        }
        if(isnan(n[r]) && isnan(g) && !c[0]) continue;
        if(n[r] <= 0 || g <= 0) return sci_fail("Check the table:", "The values must be more than 0");
        if(isnan(n[r])) {
            snprintf(nm, sizeof nm, "Fill in %s of %s", isnan(g) ? "the moles, or the mass," : "the Mr", mf_names[r]);
            if(isnan(g) || isnan(M)) return sci_fail("Not enough values", nm);
            n[r] = g / M;
            sci_line("Moles of %s=" SFRAC("m", "Mr") "=" SFRAC("%s", "%s") "=%s mol", mf_names[r], sci_n(g, 0), sci_n(M, 0), sci_n(n[r], 0));
        }
        else if(!isnan(g) && !isnan(M) && fabs(g / M - n[r]) > 0.02 * n[r]) return sci_fail("The values don't agree", "The moles, and the mass and Mr");
        tot += n[r];
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", t[0] ? "+" : "", sci_n(n[r], 0));
        k++;
    }
    double fa = sci_v('F');
    if(!isnan(fa)) {                            /* A's is known: the others share the rest in their ratio */
        if(fa >= 1) return sci_fail("Mole fraction of A", "is from 0 to 1");
        if(!isnan(n[0])) return sci_fail("Check the table:", "A has its mole fraction: leave its row empty");
        if(!k) return sci_fail("Not enough values", "Fill in the ratio of the others in Moles, from B");
        sci_line("The others: 1-%s=%s in all, in the ratio of %s parts", sci_n(fa, 0), sci_n(1 - fa, 0), sci_n(tot, 0));
        sci_check("B, C and D share what A leaves, in the ratio in the table");
        for(int r = 1; r < 4; r++) if(!isnan(n[r])) {
            sci_line("Mole fraction of %s=" SFRAC("%s", "%s") S_X "%s=%s", mf_names[r], sci_n(n[r], 0), sci_n(tot, 0), sci_n(1 - fa, 0), sci_n(n[r] / tot * (1 - fa), 0));
            n[r] *= (1 - fa) / tot;
        }
        n[0] = fa;
        tot = 1;
    }
    else if(k < 2) return sci_fail("Not enough values", "Fill in two substances or more");
    else sci_line("Total moles=%s=%s mol", t, sci_n(tot, 0));
    for(int r = 0; r < 4; r++) if(!isnan(n[r])) {
        if(isnan(fa)) sci_line("Mole fraction of %s=" SFRAC("%s", "%s") "=%s", mf_names[r], sci_n(n[r], 0), sci_n(tot, 0), sci_n(n[r] / tot, 0));
        snprintf(nm, sizeof nm, "Mole fraction of %s", mf_names[r]);
        sci_ans(nm, n[r] / tot, "", 3);
    }
    if(sci_has('P')) {
        double P = sci_v('P');
        for(sci_unit_t const *u = SU_PRES; u->name; u++) if(!strcmp(u->name, sci_unit('P'))) P /= u->k;
        for(int r = 0; r < 4; r++) if(!isnan(n[r])) {
            sci_line("p(%s)=%s" S_X "%s=%s %s", mf_names[r], sci_n(n[r] / tot, 0), sci_n(P, 0), sci_n(n[r] / tot * P, 0), sci_unit('P'));
            snprintf(nm, sizeof nm, "Partial pressure of %s", mf_names[r]);
            sci_ans(nm, n[r] / tot * P, sci_unit('P'), 3);
        }
    }
    return true;
}

static sci_field_t const steps_f[] = {
    { 'A', "Yield of step 1", "step 1", U_PCT, SF_POS | SF_PCT },
    { 'B', "Yield of step 2", "step 2", U_PCT, SF_POS | SF_PCT },
    { 'C', "Yield of step 3", "step 3", U_PCT, SF_POS | SF_PCT | SF_SOFT, .def = 100, .ph = "(if there is one)" },
    { 'D', "Yield of step 4", "step 4", U_PCT, SF_POS | SF_PCT | SF_SOFT, .def = 100, .ph = "(if there is one)" },
    { 'T', "Overall yield", "overall", U_PCT, SF_POS | SF_PCT },
};
static char const *const steps_e[] = { "T=100*(A/100)*(B/100)*(C/100)*(D/100)", 0 };

static sci_field_t const mr_f[] = { { 'M', "Formula", "Mr", NULL, SF_POS | SF_MR, .ph = "eg CuSO\xe5\xd4.5H\xe5\xd2O" } };
static bool mr_only(void)
{
    sci_mol_t m;
    if(!sci_has('M') || !sci_formula(sci_typed('M'), &m)) return sci_fail("Type a formula", "eg Ca(OH)2 or CuSO4.5H2O");
    char a[160], p[64];
    double t = sci_mr(&m);
    sci_mr_sum(&m, a, sizeof a);
    sci_pretty(sci_typed('M'), p, sizeof p);
    sci_line("Mr of %s=%s=%.1f", p, a, t);
    snprintf(a, sizeof a, "%.1f", t);
    sci_ans_text("Mr", a);
    if(m.nel > 1) for(int i = 0; i < m.nel; i++) {
        double x = m.n[i] * sci_ar(m.z[i]);
        sci_line("%% of %s=" SFRAC("%s", "%.1f") S_X "100=%s %%", sci_el(m.z[i]), sci_n(x, -7), t, sci_n(100 * x / t, 0));
        snprintf(p, sizeof p, "%% of %s by mass", sci_el(m.z[i]));
        if(i < 8) sci_ans(p, 100 * x / t, "%", 3);
    }
    return true;
}

/* balancing: the smallest whole numbers that keep every element and the charge */
static sci_grid_t const bal_g = { 9, 2, { "Side", "Formula (e: electron)" }, "sf", .sides = "Reactant|Product" };
static int igcd(int a, int b) { while(b) { int t = a % b; a = b; b = t; } return a < 0 ? -a : a; }
static bool balance(void)
{
    sci_mol_t m[9];
    char const *s[9];
    int side[9], n = 0, nz = 0, z[24];
    for(int r = 0; r < 9; r++) {
        if(!sci_cell(r, 1)[0]) continue;
        if(!sci_formula(sci_cell(r, 1), &m[n])) return sci_fail("Not a formula", sci_cell(r, 1));
        side[n] = sci_cell(r, 0)[0] == '1';
        s[n] = sci_cell(r, 1);
        for(int i = 0; i < m[n].nel; i++) { int k = 0; while(k < nz && z[k] != m[n].z[i]) k++; if(k == nz && nz < 24) z[nz++] = m[n].z[i]; }
        n++;
    }
    int np = 0;
    for(int i = 0; i < n; i++) np += side[i];
    if(n < 2 || !np || np == n) return sci_fail("Not enough formulae", "Fill in the reactants and the products");
    /* Gaussian elimination in fractions kept as whole numbers */
    static long long a[25][9];
    int rows = nz + 1, piv[9], rank = 0;
    for(int c = 0; c < n; c++) {
        int sg = side[c] ? -1 : 1;
        for(int r = 0; r < nz; r++) { a[r][c] = 0; for(int i = 0; i < m[c].nel; i++) if(m[c].z[i] == z[r]) a[r][c] = sg * (long long)m[c].n[i]; }
        a[nz][c] = sg * m[c].charge;
    }
    bool isp[9] = { false };
    for(int c = 0; c < n && rank < rows; c++) {
        int p = rank;
        while(p < rows && !a[p][c]) p++;
        if(p == rows) continue;
        for(int k = 0; k < n; k++) { long long t = a[p][k]; a[p][k] = a[rank][k]; a[rank][k] = t; }
        for(int r = 0; r < rows; r++) if(r != rank && a[r][c]) {
            long long f = a[r][c], g = a[rank][c], d = 0;
            for(int k = 0; k < n; k++) { a[r][k] = a[r][k] * g - a[rank][k] * f; long long x = a[r][k] < 0 ? -a[r][k] : a[r][k], y = d; while(x) { long long t = y % x; y = x; x = t; } d = y; }
            if(d > 1) for(int k = 0; k < n; k++) a[r][k] /= d;
        }
        isp[c] = true;
        piv[rank++] = c;
    }
    if(n - rank != 1) return sci_fail(n == rank ? "It can't be balanced" : "It has more than one answer",
                                      n == rank ? "Check the formulae, charges and sides" : "Split it into two equations");
    int fr = 0;
    while(isp[fr]) fr++;
    long long l = 1;
    for(int r = 0; r < rank; r++) if(a[r][fr]) { int d = (int)llabs(a[r][piv[r]]); l = l / igcd((int)(l % d ? l % d : d), d) * d; if(l > 100000) return sci_fail("It can't be balanced", NULL); }
    int x[9], g = 0;
    x[fr] = (int)l;
    for(int r = 0; r < rank; r++) x[piv[r]] = (int)(-a[r][fr] * l / a[r][piv[r]]);
    for(int i = 0; i < n; i++) g = igcd(g, x[i]);
    for(int i = 0; i < n; i++) { x[i] /= g; if(x[i] <= 0) return sci_fail("It can't be balanced", "Check which side each one is on"); }
    char t[230] = "";
    for(int sd = 0; sd < 2; sd++) {
        bool first = true;
        for(int i = 0; i < n; i++) if(side[i] == sd) {
            char p[64], q[70];
            sci_pretty(s[i][0] == 'e' && !s[i][1] ? "e^-" : s[i], p, sizeof p);
            snprintf(q, sizeof q, x[i] == 1 ? "%.0d%s" : "%d%s", x[i] == 1 ? 0 : x[i], p);
            if(strlen(t) + strlen(q) < 220) { if(!first) strcat(t, " + "); strcat(t, q); }
            first = false;
        }
        if(!sd) strcat(t, " \xe6\x91 ");
    }
    sci_line("%s", t);
    for(int k = 0; k < nz; k++) {
        double c = 0;
        for(int i = 0; i < n; i++) if(!side[i]) for(int j = 0; j < m[i].nel; j++) if(m[i].z[j] == z[k]) c += x[i] * m[i].n[j];
        sci_line("%s: %.0f on each side", sci_el(z[k]), c);
    }
    int q = 0;
    bool any = false;
    for(int i = 0; i < n; i++) { any |= m[i].charge != 0; if(!side[i]) q += x[i] * m[i].charge; }
    if(any) sci_line("Charge: %s%d on each side", q > 0 ? "+" : "", q);
    for(int i = 0; i < n; i++) { char p[64], c[12]; sci_pretty(s[i][0] == 'e' && !s[i][1] ? "e^-" : s[i], p, sizeof p); snprintf(c, sizeof c, "%d", x[i]); sci_ans_text(p, c); }
    return true;
}

//--- Atomic structure (3.1.1) ---------------------------------------------------------------------

static sci_grid_t const iso_g = { 6, 3, { "Mass (m/z)", "Abundance", "or ratio" }, "nnn", .more = 'P' };
static sci_field_t const iso_f[] = {
    { 'P', "Abundances are", NULL, NULL, 0, .opts = "Any (heights, ratio)|Percentages (of 100)" },
    { 'A', "Relative atomic mass", "Ar", NULL, SF_POS },
};
static bool isotopes(void)
{
    double m[6], a[6], q[6], sq = 0, sa = 0, sm = 0, A = sci_v('A');
    int nq = 0;
    int n = 0, bm = -1, ba[6], nb = 0;
    bool pc = sci_opt('P');
    for(int r = 0; r < 6; r++) {
        double x = sci_num(r, 0), y = sci_num(r, 1), z = pc ? sci_num(r, 2) : NAN;
        if(isnan(x) && isnan(y) && isnan(z)) continue;
        if(!isnan(z) && !isnan(y)) return sci_fail("Check the table:", "A row has a % or a ratio, not both");
        if(z <= 0) return sci_fail("Check the table:", "A ratio must be more than 0");
        q[n] = z;
        if(!isnan(z)) { nq++; sq += z; }
        if((!isnan(x) && x <= 0) || (!isnan(y) && y < 0)) return sci_fail("Check the table:", "The values must be more than 0");
        if(isnan(x)) { if(bm >= 0) return sci_fail("Not enough values", "Only one mass can be unknown"); bm = n; }
        if(isnan(y) && isnan(z)) ba[nb++] = n;
        m[n] = x; a[n++] = y;
    }
    if(n < 1 || (n < 2 && bm < 0)) return sci_fail("Not enough values", "Fill in the isotopes, one in each row");
    if(bm >= 0 && nb) return sci_fail("Not enough values", "Only a mass or abundances can be unknown");
    if(nq) {                                    /* the % that is left, shared in the ratio */
        double k = 0;
        if(nq < 2 || nb) return sci_fail("Not enough values", nb ? "Every row needs a % or a ratio" : "A ratio needs two rows or more");
        for(int i = 0; i < n; i++) if(isnan(q[i])) { k += a[i]; if(a[i] < 1) sci_check("Check: %s %% is under 1. A proportion? Type it in %%", sci_n(a[i], -7)); }
        if(k >= 100) return sci_fail("Check the table:", "The percentages leave nothing for the others");
        sci_line("Left for the others: 100-%s=%s %%", sci_n(k, -7), sci_n(100 - k, -7));
        for(int i = 0; i < n; i++) if(!isnan(q[i])) {
            char w[40];
            a[i] = (100 - k) * q[i] / sq;
            snprintf(w, sizeof w, isnan(m[i]) ? "Abundance of the unknown" : "Abundance of %s", sci_n(m[i], -7));
            sci_line("%s=" SFRAC("%s", "%s") S_X "%s=%s %%", w, sci_n(q[i], 0), sci_n(sq, 0), sci_n(100 - k, -7), sci_n(a[i], -7));
            sci_ans(w, a[i], "%", -1);
        }
    }
    for(int i = 0; i < n; i++) { if(!isnan(a[i])) sa += a[i]; if(!isnan(a[i]) && !isnan(m[i])) sm += a[i] * m[i]; }
    if(pc && sa > 100 + pc_slack(1)) return sci_fail("Check the table:", "The percentages are over 100");
    if(pc && !nb) {
        char w[60];
        snprintf(w, sizeof w, "The percentages add up to %s, not 100", sci_n(sa, -7));
        if(!nq && sa < 100 - pc_slack(1)) return sci_fail("Check the table:", w);
        if(fabs(sa - 100) > 1e-6) sci_check("%s", w);
    }
    if(bm < 0 && pc && nb == 1 ) { a[ba[0]] = 100 - sa; sci_line("Abundance of %s=100-%s=%s %%", sci_n(m[ba[0]], -7), sci_n(sa, -7), sci_n(a[ba[0]], -7)); sci_ans("Abundance", a[ba[0]], "%", -1); sm += a[ba[0]] * m[ba[0]]; sa = 100; nb = 0;
        if(!isnan(A)) return fabs(sm / 100 - A) < 0.06 ? true : sci_fail("The values don't agree", "The abundances give another Ar"); }
    char t[200] = "";
    for(int i = 0; i < n; i++) if(!isnan(a[i]) && !isnan(m[i])) snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s" S_X "%s", t[0] ? "+" : "", sci_n(m[i], -7), sci_n(a[i], -7));
    if(bm >= 0) {
        if(isnan(A)) return sci_fail("Not enough values", "Fill in the relative atomic mass");
        if(a[bm] <= 0) return sci_fail("Check the table:", "The abundances must be more than 0");
        double x = (A * sa - sm) / a[bm];
        sci_line("Ar=" SFRAC("sum of mass" S_X "abundance", "total abundance"));
        sci_line("%s=" SFRAC("%s%s%sm", "%s"), sci_n(A, -7), t, t[0] ? "+" : "", sci_n(a[bm], -7), sci_n(sa, -7));
        sci_line("m=" SFRAC("%s" S_X "%s-%s", "%s") "=%s", sci_n(A, -7), sci_n(sa, -7), sci_n(sm, -7), sci_n(a[bm], -7), sci_n(x, -7));
        if(x <= 0) return sci_fail("Check the values:", "The mass would be negative");
        char w[24];
        snprintf(w, sizeof w, "%.0f", x);
        sci_ans_text("Relative isotopic mass", w);
        return true;
    }
    if(!nb) {
        if(!isnan(A)) return sci_fail("Nothing to find", "Clear the relative atomic mass ([DEL])");
        if(sa <= 0) return sci_fail("Check the table:", "The abundances must be more than 0");
        sci_line("Ar=" SFRAC("sum of mass" S_X "abundance", "total abundance") "=" SFRAC("%s", "%s"), t, sci_n(sa, -7));
        sci_line("  =" SFRAC("%s", "%s") "=%s", sci_n(sm, -8), sci_n(sa, -7), sci_n(sm / sa, -7));
        sci_ans("Relative atomic mass", sm / sa, "", -1);
        return true;
    }
    if(!pc && nb == 1 && !isnan(A)) {           /* one share of a ratio, from Ar; then each as a % */
        double M = m[ba[0]], y = (A * sa - sm) / (M - A), all = sa + y;
        if(sa <= 0) return sci_fail("Not enough values", "Fill in the other abundances");
        if(!isfinite(y) || y <= 0) return sci_fail("Check the values:", "This Ar can't come from these isotopes");
        sci_line("Let the share of %s be y: the total is %s+y", sci_n(M, -7), sci_n(sa, -7));
        sci_line("%s=" SFRAC("%s+%sy", "%s+y"), sci_n(A, -7), t, sci_n(M, -7), sci_n(sa, -7));
        sci_line("y=" SFRAC("%s" S_X "%s-%s", "%s-%s") "=%s", sci_n(A, -7), sci_n(sa, -7), sci_n(sm, -8), sci_n(M, -7), sci_n(A, -7), sci_n(y, -5));
        a[ba[0]] = y;
        for(int i = 0; i < n; i++) {
            char w[40];
            snprintf(w, sizeof w, "Abundance of %s", sci_n(m[i], -7));
            sci_line("%s=" SFRAC("%s", "%s") S_X "100=%s %%", w, sci_n(a[i], -5), sci_n(all, -5), sci_n(100 * a[i] / all, -5));
            sci_ans(w, 100 * a[i] / all, "%", -1);
        }
        return true;
    }
    if(nb > 2 || isnan(A) || !pc) return sci_fail("Not enough values", pc ? "Two abundances can be unknown, with Ar given" : isnan(A) ? "Fill in the abundances, or Ar" : "Only one abundance of a ratio can be unknown");
    int p = ba[0], b = ba[1];
    double rest = 100 - sa, x = (100 * A - sm - rest * m[b]) / (m[p] - m[b]);
    if(m[p] == m[b]) return sci_fail("Check the table:", "Two rows have the same mass");
    sci_line("Let the abundance of %s be x %%: %s is 100-%s-x=%s-x", sci_n(m[p], -7), sci_n(m[b], -7), sci_n(sa, -7), sci_n(rest, -7));
    sci_line("%s=" SFRAC("%s%s%sx+%s(%s-x)", "100"), sci_n(A, -7), t, t[0] ? "+" : "", sci_n(m[p], -7), sci_n(m[b], -7), sci_n(rest, -7));
    sci_line("x=%s %%, %s-x=%s %%", sci_n(x, -7), sci_n(rest, -7), sci_n(rest - x, -7));
    if(x < -1e-9 || rest - x < -1e-9) return sci_fail("Check the values:", "An abundance would be negative");
    char w[40];
    snprintf(w, sizeof w, "Abundance of %s", sci_n(m[p], -7));
    sci_ans(w, x, "%", -1);
    snprintf(w, sizeof w, "Abundance of %s", sci_n(m[b], -7));
    sci_ans(w, rest - x, "%", -1);
    return true;
}

static sci_field_t const tof_f[] = {
    { 'M', "Mr (mass) of the ion", "Mr", NULL, SF_POS | SF_MR },
    { 'E', "Kinetic energy", "KE", SU_ENERGY, SF_POS, .lo = 1e-22, .hi = 1e-10 },
    { 'd', "Length of tube", "d", SU_LEN, SF_POS, .lo = 0.05, .hi = 10 },
    { 't', "Time of flight", "t", SU_TIME, SF_POS, .lo = 1e-8, .hi = 1e-2 },
    { 'v', "Speed", "v", SU_SPEED, SF_POS | SF_STEP },
    { 'm', "Mass of one ion", "m", SU_KG, SF_POS | SF_STEP },
    { 'L', "Avogadro constant", "L", U_L, SF_DEF | SF_EXACT | SF_POS, .def = 6.022e23, .lo = 6e23, .hi = 6.1e23 },
};
static char const *const tof_e[] = { "m=M/(1000*L)", "v=d/t", "E=m*v^2/2", 0 };

static sci_field_t const ions_f[] = {
    { 'Z', "Atomic (proton) number", "Z", NULL, SF_POS | SF_WHOLE | SF_EXACT },
    { 'A', "Mass number", "A", NULL, SF_POS | SF_WHOLE | SF_EXACT },
    { 'C', "Charge (2+ is 2)", "charge", NULL, SF_DEF | SF_WHOLE | SF_EXACT, .def = 0, .say = "Charge counted: %s" },
};
static bool particles(void)
{
    if(!sci_has('Z')) return sci_fail("Not enough values", "Fill in the atomic number");
    double Z = sci_v('Z'), C = sci_v('C'), e = Z - (sci_has('C') ? C : 0);
    char t[16];
    if(e < 0) return sci_fail("Check the values:", "The charge is more than the protons");
    sci_line("Protons=atomic number=%.0f", Z);
    snprintf(t, sizeof t, "%.0f", Z);
    sci_ans_text("Protons", t);
    if(sci_has('A')) {
        if(sci_v('A') < Z) return sci_fail("Check the values:", "The mass number is less than the protons");
        sci_line("Neutrons=mass number-protons=%.0f-%.0f=%.0f", sci_v('A'), Z, sci_v('A') - Z);
        snprintf(t, sizeof t, "%.0f", sci_v('A') - Z);
        sci_ans_text("Neutrons", t);
    }
    sci_line("Electrons=protons-charge=%.0f-(%.0f)=%.0f", Z, Z - e, e);
    snprintf(t, sizeof t, "%.0f", e);
    sci_ans_text("Electrons", t);
    return true;
}

//--- Energetics (3.1.4) and thermodynamics (3.1.8) ---------------------------------------------------

static sci_field_t const cal_f[] = {
    { 'X', "What is heated", NULL, NULL, 0, .opts = "Water or a solution|A calorimeter|The substance" },
    { 'm', "Mass heated", "m", SU_MASS, SF_POS, .when = 'X', .on = 1 },
    { 'V', "or its volume", "V", SU_VOLCM, SF_POS | SF_IN, .when = 'X', .on = 1 },
    { 'D', "Its density", "density", SU_DENS, SF_DEF | SF_EXACT | SF_POS, .def = 1, .when = 'X', .on = 1 },
    { 'c', "Specific heat capacity", "c", U_C, SF_DEF | SF_EXACT | SF_POS, .def = 4.18, .when = 'X', .on = 1, .lo = 0.1, .hi = 50 },
    { 'C', "Heat capacity", "C", U_CAL, SF_POS, .when = 'X', .on = 2 },
    { 'S', "Temperature at start", "start", U_DEG, SF_IN, .when = 'X', .on = 3, .lo = -100, .hi = 200 },
    { 'E', "Temperature at end", "end", U_DEG, SF_IN, .when = 'X', .on = 3, .lo = -100, .hi = 200 },
    { 'T', "Change (a fall is -)", S_DELTA "T", U_DT, 0, .when = 'X', .on = 3, .lo = -1500, .hi = 1500 },
    { 'p', "Power of a heater", "power", U_POWER, SF_POS, .ph = "(if there is one)", .lo = 0.1, .hi = 1e5 },
    { 't', "Time it is on", "t", SU_TIME, SF_POS },
    { 'q', "Heat gained", "q", SU_KJ, 0 },
    { 'g', "Mass that reacted", "m", SU_MASS, SF_POS },
    { 'M', "Mr of it", "Mr", NULL, SF_POS | SF_MR },
    { 'v', "or volume of solution", "V", SU_VOL, SF_POS },
    { 'k', "and its concentration", "c", SU_CONC, SF_POS },
    { 'n', "Moles that reacted", "n", SU_MOL, SF_POS | SF_STEP },
    { 'Y', S_DELTA "H is for 1 mol of", NULL, NULL, 0, .opts = "what reacted|water formed", .when = 'X', .on = 3 },
    { 'j', "Water from 1 of it", "water", NULL, RATIO, .ph = "(1, 2, 3...)", .when = 'Y', .on = 2 },
    { 'H', "Enthalpy change", S_DELTA "H", SU_KJMOL, 0 },
};
static char const *const cal_e[] = { "X0:m=V*D", "T=E-S", "q=p*t/1000", "n=g/M", "n=k*v", "X0:Y0:H=-q/n", "X1:Y0:H=-q/n", "X0:Y1:H=-q/(n*j)", "X1:Y1:H=-q/(n*j)", "X2:H=q/n", "X0:q=m*c*T/1000", "X1:q=C*T", 0 };
static bool calorimetry(void)
{
    int x = sci_opt('X');
    if(x < 2 && (sci_has('p') || sci_has('t')) && (sci_has('g') || sci_has('n') || sci_has('v') || sci_has('H')))
        return sci_fail("What does the heater heat?", "To boil or melt it, choose The substance");
    bool H = sci_has('H');
    if(x == 2 && sci_opt('Y')) return sci_fail("The substance is heated:", "choose for 1 mol of what reacted");
    if(!sci_solve_eqs()) return false;
    if(!x && sci_has('v') && sci_has('m') && sci_v('m') <= 1000 * sci_v('v') * 1.0001) sci_check("Only %s g is heated: two solutions mixed count together", sci_n(sci_v('m'), 0));
    if(!H && sci_has('H')) sci_check(sci_opt('Y') ? "For 1 mol of water formed" : x == 2 ? "For 1 mol of the substance" : "For 1 mol of what reacted, not of water formed");
    if(x == 2) sci_check("Heat is taken in: endothermic, " S_DELTA "H is +");
    else if(sci_has('H') && sci_v('H')) sci_check(sci_v('H') < 0 ? "The %s warms: exothermic, " S_DELTA "H is -" : "The %s cools: endothermic, " S_DELTA "H is +", x ? "calorimeter" : "water");
    return true;
}

/* a cycle's table: side, number, value. arg 0 formation, 1 combustion, 2 bonds, 3 entropies */
static sci_grid_t const hess_g = { 9, 3, { "Side", "Number", "Value" }, "sxn", .sides = "Reactant|Product" };
static sci_grid_t const bond_g = { 9, 3, { "Bonds", "Number", "Value" }, "sxn", .sides = "Broken|Made" };
static sci_field_t const hess_f[] = { { 'H', S_DELTA "H of the reaction", S_DELTA "H", SU_KJMOL, 0 } };
static sci_field_t const bond_f[] = { { 'H', S_DELTA "H of the reaction", S_DELTA "H", SU_KJMOL, 0 },
    { 'F', "Another step's " S_DELTA "H", "other step", SU_KJMOL, 0, .ph = "(optional, + or -)" } };
static sci_field_t const entr_f[] = { { 'H', S_DELTA "S of the reaction", S_DELTA "S", U_R, 0 } };
static bool table_sum(int c, double *sum, char (*txt)[200], int *blank, char const *what)
{
    int rows = 0;
    *blank = -1;
    sum[0] = sum[1] = 0;
    txt[0][0] = txt[1][0] = 0;
    for(int r = 0; r < 9; r++) {
        double n = sci_num(r, 1), v = sci_num(r, c);
        if(isnan(n) && isnan(v)) continue;
        int s = sci_cell(r, 0)[0] == '1';
        if(isnan(n)) { n = 1; sci_check("An empty Number counts as 1"); }
        if(n <= 0) return sci_fail("Check the table:", "A number must be more than 0");
        rows++;
        char *t = txt[s];
        char vt[36];
        if(isnan(v)) { if(*blank >= 0) return sci_fail("Not enough values", what); *blank = r; strcpy(vt, "x"); }
        else { sum[s] += n * v; snprintf(vt, sizeof vt, v < 0 ? "(%s)" : "%s", sci_n(v, -7)); }
        if(n == 1) snprintf(t + strlen(t), 200 - strlen(t), "%s%s", t[0] ? "+" : "", vt);
        else snprintf(t + strlen(t), 200 - strlen(t), isnan(v) ? "%s%s%s" : "%s%s" S_X "%s", t[0] ? "+" : "", sci_n(n, 0), vt);
    }
    for(int s = 0; s < 2; s++) if(!txt[s][0]) strcpy(txt[s], "0");
    return rows ? true : sci_fail("Not enough values", "Fill in the table");
}
/* the figures of a sum of column c: as many decimals as its values have at least, and never under 2 figures (3 from 100) */
static int sum_sf(double v, int c)
{
    int dp = 9, lead = v ? (int)floor(log10(fabs(v)) + 1e-9) + 1 : 1;
    for(int r = 0; r < 9; r++) if(sci_cell(r, c)[0] && sci_num(r, c) != 0) {
        char const *p = strchr(sci_cell(r, c), '.');
        int k = p ? (int)strlen(p + 1) : 0;
        if(k < dp) dp = k;
    }
    lead += dp == 9 ? 0 : dp;
    return lead < 2 ? 2 : lead > 7 ? 7 : lead;
}
static bool cycle(void)
{
    static char const *const rule[] = { S_DELTA "H=sum " S_DELTA "fH products-sum " S_DELTA "fH reactants",
        S_DELTA "H=sum " S_DELTA "cH reactants-sum " S_DELTA "cH products", S_DELTA "H=sum bonds broken-sum bonds made",
        S_DELTA "S=sum S products-sum S reactants" };
    double s[2], H = sci_v('H');
    char t[2][200];
    int b, k = sci_arg == 4 ? 1 : sci_arg, plus = k == 0 || k == 3;        /* the side that counts + : the products' */
    char const *u = k == 3 ? "J K" S_1 " mol" S_1 : "kJ mol" S_1, *D = k == 3 ? S_DELTA "S" : S_DELTA "H";
    if(!table_sum(2, s, t, &b, "Only one value can be unknown")) return false;
    if(k >= 2) for(int r = 0; r < 9; r++) if(sci_num(r, 2) < 0) return sci_fail("Check the table:", k == 2 ? "Bond enthalpies are positive" : "Entropies are positive");
    if(b < 0 && !isnan(H)) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
    if(b >= 0 && isnan(H)) return sci_fail("Not enough values", k == 3 ? "Fill in " S_DELTA "S, or every value" : "Fill in " S_DELTA "H, or every value");
    if(sci_arg == 1) for(int r = 0; r < 9; r++) if(sci_num(r, 2) > 0) sci_check("Check the sign: combustion enthalpies are -");
    if(!k) sci_check("Values taken: enthalpies of formation, from the elements");
    if(sci_arg == 1) sci_check("Values taken: enthalpies of combustion");
    if(sci_arg == 4) sci_check("Values taken: from each side to the same products");
    sci_line("%s", sci_arg == 4 ? S_DELTA "H=" S_DELTA "H of the reactants-" S_DELTA "H of the products" : rule[k]);
    static char const *const side[2][2] = { { "Reactants", "Products" }, { "Broken", "Made" } };
    for(int i = 0; i < 2; i++) {
        int q = plus ? 1 - i : i;
        char tail[60] = "";
        if(strpbrk(t[q], "+\xa9")) snprintf(tail, sizeof tail, "=%s", sci_n(s[q], -7));
        if(b >= 0 && (sci_cell(b, 0)[0] == '1') == q && tail[0]) {
            double n = sci_num(b, 1);
            snprintf(tail + strlen(tail), sizeof tail - strlen(tail), n == 1 || isnan(n) ? "+x" : "+%sx", sci_n(n, 0));
        }
        sci_line("%s: %s%s", side[k == 2][q], t[q], tail);
    }
    double d = s[plus] - s[!plus], F = k == 2 && sci_has('F') ? sci_v('F') : 0;
    char fx[40] = "";
    if(F) snprintf(fx, sizeof fx, "+(%s)", sci_n(F, -7));
    d += F;
    if(b < 0) {
        sci_line("%s=%s-(%s)%s=%s %s", D, sci_n(s[plus], -7), sci_n(s[!plus], -7), fx, sci_n(d, -7), u);
        /* additions: to the units place the data have (AQA gives whole numbers) */
        sci_ans(k == 3 ? S_DELTA "S of the reaction" : S_DELTA "H of the reaction", d, u, sum_sf(d, 2));
        return true;
    }
    double n = sci_num(b, 1);
    if(isnan(n)) n = 1;
    int sg = (sci_cell(b, 0)[0] == '1') == plus ? 1 : -1;
    double x = (H - d) * sg / n;
    sci_line("%s=%s-(%s)%s%s%sx", sci_n(H, -7), sci_n(s[plus], -7), sci_n(s[!plus], -7), fx, sg > 0 ? "+" : "-", n == 1 ? "" : sci_n(n, 0));
    sci_line("x=%s %s", sci_n(x, -7), u);
    if(k >= 2 && x <= 0) return sci_fail("Check the values:", "It would be negative");
    sci_ans(k == 2 ? "Bond enthalpy" : k == 3 ? "Entropy S" : sci_arg == 4 ? "Its enthalpy change" : k ? S_DELTA "cH" : S_DELTA "fH", x, u, sum_sf(x, 2));
    return true;
}

/* benzene: the hydrogenation of three separate double bonds against the real one (3.3.10.1) */
static sci_field_t const benz_f[] = {
    { 'a', S_DELTA "H of cyclohexene", S_DELTA "H(cyclohexene)", SU_KJMOL, 0, .ph = "(-)", .lo = -20000, .hi = 0 },
    { 'n', "Double bonds drawn", "bonds", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'e', "Expected " S_DELTA "H", "expected " S_DELTA "H", SU_KJMOL, 0, .lo = -20000, .hi = 0 },
    { 'r', S_DELTA "H of benzene", S_DELTA "H(benzene)", SU_KJMOL, 0, .ph = "(-)", .lo = -20000, .hi = 0 },
    { 'd', "More stable by", "difference", SU_KJMOL, 0 },
};
static char const *const benz_e[] = { "e=n*a", "d=r-e", 0 };
static bool benzene(void)
{
    if(sci_v('a') >= 0 || sci_v('e') >= 0 || sci_v('r') >= 0) return sci_fail("Check the sign:", "Hydrogenation enthalpies are negative (-)");
    if(!sci_solve_eqs()) return false;
    if(sci_has('d')) sci_check(sci_v('d') > 0 ? "Less heat is given out than expected: the real one is more stable" : "Not more stable than expected: check the values");
    return true;
}

static sci_field_t const bh_f[] = {
    { 'F', S_DELTA "H of formation", S_DELTA "fH", SU_KJMOL, 0 },
    { 'A', "Atomisation of metal", S_DELTA "atH(M)", SU_KJMOL, SF_POS },
    { 'I', "1st ionisation energy", "IE1", SU_KJMOL, SF_POS },
    { 'J', "2nd ionisation energy", "IE2", SU_KJMOL, SF_POS | SF_SOFT, .ph = "(none)" },
    { 'K', "3rd ionisation energy", "IE3", SU_KJMOL, SF_POS | SF_SOFT, .ph = "(none)" },
    { 'm', "Metal ions in formula", "metal ions", NULL, RATIO, .ph = "(from the formula)" },
    { 'B', "Atomisation non-metal", S_DELTA "atH(X)", SU_KJMOL, SF_POS, .ph = "(1 mol of atoms)" },
    { 'D', "or bond dissociation", "bond", SU_KJMOL, SF_POS | SF_IN, .ph = "(X\xe5\xd2, 2 atoms)" },
    { 'E', "1st electron affinity", "EA1", SU_KJMOL, 0 },
    { 'G', "2nd electron affinity", "EA2", SU_KJMOL, SF_SOFT, .ph = "(none)" },
    { 'x', "Non-metal ions in it", "X ions", NULL, RATIO, .ph = "(from the formula)" },
    { 'T', "Lattice enthalpy of", NULL, NULL, 0, .opts = "formation (-)|dissociation (+)" },
    { 'L', "Lattice enthalpy", S_DELTA "latH", SU_KJMOL, 0 },
};
static char const *const bh_e[] = { "B=D/2", "T0:F=m*(A+I+J+K)+x*(B+E+G)+L", "T1:F=m*(A+I+J+K)+x*(B+E+G)-L", 0 };

static sci_field_t const soln_f[] = {
    { 'S', S_DELTA "H of solution", S_DELTA "solH", SU_KJMOL, 0 },
    { 'T', "Lattice enthalpy of", NULL, NULL, 0, .opts = "formation (-)|dissociation (+)" },
    { 'L', "Lattice enthalpy", S_DELTA "latH", SU_KJMOL, 0 },
    { 'C', "Hydration, + ion", S_DELTA "hydH(+)", SU_KJMOL, 0 },
    { 'a', "+ ions in formula", "n(+)", NULL, RATIO, .ph = "(1, 2, 3...)" },
    { 'A', "Hydration, - ion", S_DELTA "hydH(-)", SU_KJMOL, 0 },
    { 'b', "- ions in formula", "n(-)", NULL, RATIO, .ph = "(1, 2, 3...)" },
};
static char const *const soln_e[] = { "T0:S=a*C+b*A-L", "T1:S=L+a*C+b*A", 0 };

/* a sign that can't be: dissociation takes heat in, formation and hydration give it out */
static bool ion_signs(bool all)
{
    bool d = sci_opt('T');
    if(sci_has('L') && (d ? sci_v('L') <= 0 : sci_v('L') >= 0))
        return sci_fail(all ? "Check the signs: it would be wrong" : "Check the sign:", d ? "Lattice dissociation is positive (+)" : "Lattice formation is negative (-)");
    if(sci_arg && ((sci_has('C') && sci_v('C') >= 0) || (sci_has('A') && sci_v('A') >= 0))) return sci_fail("Check the sign:", "Hydration enthalpies are negative (-)");
    return true;
}
static bool ionic(void)                         /* arg 0 Born-Haber, 1 solution */
{
    bool L = sci_has('L');
    if(sci_has('B')) sci_check("Atomisation %s: taken for 1 atom. If it is the bond of X\xe5\xd2, use its own row", sci_n(sci_v('B'), 0));
    if(!ion_signs(false) || !sci_solve_eqs() || !ion_signs(true)) return false;
    if(!L && sci_has('L')) sci_check(sci_opt('T') ? "Lattice enthalpy of dissociation" : "Lattice enthalpy of formation. Dissociation: the same, +");
    if(!sci_arg && sci_v('m') * (1 + (sci_v('J') > 0) + (sci_v('K') > 0)) != sci_v('x') * (sci_has('G') && sci_v('G') ? 2 : 1))
        sci_check("The charges don't balance: is an ionisation energy, an electron affinity or a number missing?");
    if(!sci_arg && sci_has('E') && sci_v('E') > 0) sci_check("Check the sign: a 1st electron affinity is -");
    if(!sci_arg && sci_has('G') && sci_v('G') < 0) sci_check("Check the sign: a 2nd electron affinity is +");
    return true;
}

static sci_field_t const gibbs_f[] = {
    { 'X', "Find", NULL, NULL, 0, .opts = "\xe5\x43G, or any other|T where it is just feasible" },
    { 'H', "Enthalpy change " S_DELTA "H", S_DELTA "H", SU_KJMOL, 0 },
    { 'S', "Entropy change " S_DELTA "S", S_DELTA "S", U_SKJ, 0, .lo = -3, .hi = 3 },
    { 'T', "Temperature", "T", SU_TEMP, SF_POS, .lo = 150, .hi = 6000 },
    { 'G', "Gibbs change " S_DELTA "G", S_DELTA "G", SU_KJMOL, 0, .when = 'X', .on = 1 },
};
static char const *const gibbs_e[] = { "X0:G=H-T*S", "X1:T=H/S", 0 };
static bool gibbs(void)
{
    if(sci_opt('X')) {
        if(!sci_has('H') || !sci_has('S')) return sci_fail("Not enough values", "Fill in " S_DELTA "H and " S_DELTA "S");
        double H = sci_v('H'), T = sci_v('S') ? H / sci_v('S') : NAN;
        if(!(T > 0)) return sci_fail("No such temperature", H > 0 ? S_DELTA "G is above 0 at every T: never feasible" : S_DELTA "G is below 0 at every T: always feasible");
        sci_line("Just feasible when " S_DELTA "G=" S_DELTA "H-T" S_DELTA "S=0");
        if(!sci_solve_eqs()) return false;
        sci_line(H > 0 ? "Feasible at this temperature and above" : "Feasible at this temperature and below");
        return true;
    }
    if(sci_has('S') && sci_v('S') && fabs(sci_v('S')) < 1e-3) sci_check("Check the unit: " S_DELTA "S is under 1 J K" S_1 " mol" S_1);
    if(!sci_solve_eqs()) return false;
    if(sci_has('G')) sci_line(sci_v('G') <= 0 ? S_DELTA "G is not more than 0: feasible at this T" : S_DELTA "G is more than 0: not feasible at this T");
    return true;
}

static sci_grid_t const gt_g = { 9, 4, { "Side", "Number", S_DELTA "fH kJ", "S  J K" S_1 }, "sxnn", .sides = "Reactant|Product" };
static sci_field_t const gt_f[] = { { 'H', "or " S_DELTA "H of reaction", S_DELTA "H", SU_KJMOL, 0, .ph = "(no \xe5\x43" "fH)" },
    { 'T', "Temperature", "T", SU_TEMP, SF_POS, .ph = "(empty: only \xe5\x43H, \xe5\x43S)" } };
static bool gibbs_table(void)
{
    double h[2], s[2];
    char t[2][200];
    int b;
    double H = sci_v('H');
    bool none = true;
    for(int r = 0; r < 9; r++) none &= isnan(sci_num(r, 2));
    if(!none || !sci_has('H')) {
    if(!none && sci_has('H')) return sci_fail("Fill in only one:", "the " S_DELTA "fH column, or " S_DELTA "H of reaction");
    if(!table_sum(2, h, t, &b, "Fill in every " S_DELTA "fH (0 for an element)")) return false;
    if(b >= 0) return sci_fail("Not enough values", "Fill in every " S_DELTA "fH (0 for an element)");
    H = h[1] - h[0];
    sci_line(S_DELTA "H=sum " S_DELTA "fH products-sum " S_DELTA "fH reactants");
    sci_line("  =(%s)-(%s)", t[1], t[0]);
    sci_line("  =%s-(%s)=%s kJ mol" S_1, sci_n(h[1], -7), sci_n(h[0], -7), sci_n(H, -7));
    }
    if(!table_sum(3, s, t, &b, "Fill in every S")) return false;
    if(b >= 0) return sci_fail("Not enough values", "Fill in every S");
    double D = s[1] - s[0];
    sci_line(S_DELTA "S=sum S products-sum S reactants");
    sci_line("  =(%s)-(%s)", t[1], t[0]);
    sci_line("  =%s-%s=%s J K" S_1 " mol" S_1, sci_n(s[1], -7), sci_n(s[0], -7), sci_n(D, -7));
    if(sci_has('T')) {
        double T = sci_v('T'), G = H - T * D / 1000;
        sci_line(S_DELTA "G=" S_DELTA "H-T" S_DELTA "S=%s-%s" S_X SFRAC("%s", "1000") "=%s kJ mol" S_1, sci_n(H, -7), sci_n(T, -7), sci_n(D, -7), sci_n(G, -7));
        sci_line(G <= 0 ? S_DELTA "G is not more than 0: feasible at this T" : S_DELTA "G is more than 0: not feasible at this T");
        sci_ans(S_DELTA "G", G, "kJ mol" S_1, sum_sf(G, 2));
    }
    if(!none) sci_ans(S_DELTA "H", H, "kJ mol" S_1, sum_sf(H, 2));
    sci_ans(S_DELTA "S", D, "J K" S_1 " mol" S_1, sum_sf(D, 3));
    return true;
}

static sci_field_t const gline_f[] = {
    { 'a', "T at point 1", "T\xe5\xd1", SU_TEMP, SF_GE0, .lo = 150, .hi = 6000 },
    { 'g', S_DELTA "G at point 1", S_DELTA "G\xe5\xd1", SU_KJMOL, 0 },
    { 'b', "T at point 2", "T\xe5\xd2", SU_TEMP, SF_GE0, .lo = 150, .hi = 6000 },
    { 'h', S_DELTA "G at point 2", S_DELTA "G\xe5\xd2", SU_KJMOL, 0 },
    { 'M', "Gradient of the line", "gradient", NULL, SF_STEP },
    { 'H', S_DELTA "H (the intercept)", S_DELTA "H", SU_KJMOL, 0 },
    { 'S', S_DELTA "S (minus gradient)", S_DELTA "S", U_SKJ, 0, .lo = -3, .hi = 3 },
};
static char const *const gline_e[] = { "M=(h-g)/(b-a)", "S=-M", "H=g+a*S", 0 };

//--- Kinetics (3.1.5, 3.1.9) ------------------------------------------------------------------------------

#define ORD "0|1|2"
static sci_field_t const rate_f[] = {
    { 'R', "Rate", "rate", U_RATE, SF_POS },
    { 'k', "Rate constant k", "k", NULL, SF_POS },
    { 'A', "Concentration of A", "[A]", SU_CONC, SF_POS },
    { 'a', "Order for A", NULL, NULL, 0, .opts = ORD, .def = 1 },
    { 'B', "Concentration of B", "[B]", SU_CONC, SF_POS },
    { 'b', "Order for B", NULL, NULL, 0, .opts = ORD, .def = 0 },
    { 'C', "Concentration of C", "[C]", SU_CONC, SF_POS },
    { 'c', "Order for C", NULL, NULL, 0, .opts = ORD, .def = 0 },
    { 'x', "New rate is x times", "times", NULL, SF_POS, .ph = "(only [A] changes)" },
};
/* k's unit for order n, as AQA writes it: mol-1 dm3 s-1 */
static char const *k_unit(int n)
{
    static char t[60];
    int p = 1 - n;
    if(p == 0) return "s" S_1;
    snprintf(t, sizeof t, "%s %s s" S_1, sci_unit_pow("mol", p), sci_unit_pow("dm", -3 * p));
    return t;
}
/* the figures of a rate or a k: the data's, but 1.35 from 250 x 0.30^2 x 0.06 is exact and stays 1.35 */
static int exact3(double v)
{
    double p = v ? pow(10, 2 - floor(log10(fabs(v)) + 1e-9)) : 1, x = v * p;
    return fabs(x - round(x)) < 1e-6 && fabs(x / 10 - round(x / 10)) > 1e-3 ? 3 : 0;
}
static bool rate_eq(void)
{
    if(sci_has('x')) {                          /* one concentration changes: from how the rate does */
        int n = sci_opt('a');
        double x = sci_v('x'), r = n == 2 ? sqrt(x) : x;
        if(!n) return sci_fail("Its order is 0:", "[A] doesn't change the rate");
        if(!sci_has('A')) return sci_fail("Not enough values", "Fill in Concentration of A before the change");
        sci_check("Only [A] changes, order %d. The rate is %s" S_X " the old one", n, sci_n(x, 0));
        sci_line(n == 2 ? "Rate is proportional to [A]" S2 ": [A] is \3%s\2=%s times the old" : "Rate is proportional to [A]: [A] is %s times the old", sci_n(x, 0), sci_n(r, 0));
        sci_line("New [A]=%s" S_X "%s=%s mol dm" S_3, sci_n(sci_v('A'), 0), sci_n(r, 0), sci_n(sci_v('A') * r, -7));
        sci_ans("New concentration of A", sci_v('A') * r, "mol dm" S_3, 0);
        return true;
    }
    static char const X[] = "ABC", x[] = "abc";
    int o[3], sum = 0, unk = -1, nu = 0;
    double p = 1;
    char f[100] = "k", g[160] = "";
    for(int i = 0; i < 3; i++) {
        o[i] = sci_opt(x[i]);
        sum += o[i];
        if(!o[i] && sci_has(X[i])) { sci_v(X[i]); sci_check("[%c] is not used: its order is 0", X[i]); }
        if(!o[i]) continue;
        snprintf(f + strlen(f), sizeof f - strlen(f), o[i] == 1 ? "[%c]" : "[%c]" S2, X[i]);
        if(!sci_has(X[i])) { unk = i; nu++; }
        else {
            p *= pow(sci_v(X[i]), o[i]);
            char const *v = sci_n(sci_v(X[i]), 0);
            snprintf(g + strlen(g), sizeof g - strlen(g), "%s%s%s%s%s", g[0] ? S_X : "", strstr(v, S_X) || o[i] == 2 ? "(" : "", v, strstr(v, S_X) || o[i] == 2 ? ")" : "", o[i] == 2 ? S2 : "");
        }
    }
    bool hR = sci_has('R'), hk = sci_has('k');
    nu += !hR + !hk;
    if(!g[0]) strcpy(g, "1");
    if(!nu) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
    if(nu > 1) return sci_fail("Not enough values", "Only one can be empty (order 0 needs none)");
    sci_check("Orders used: rate=%s", f);
    if(!hk) {
        double k = sci_v('R') / p;
        sci_line("k=" SFRAC("rate", "%s") "=" SFRAC("%s", "%s") "=%s", sum ? f + 1 : "1", sci_n(sci_v('R'), 0), g, sci_n(k, -7));
        sci_line("Units: " SFRAC("mol dm" S_3 " s" S_1, "%s") "=%s", sum ? sci_unit_pow("mol dm" S_3, sum) : "1", k_unit(sum));
        sci_ans("Rate constant k", k, k_unit(sum), exact3(k));
    }
    else if(!hR) {
        double r = sci_v('k') * p;
        sci_line("rate=%s" S_X "%s=%s mol dm" S_3 " s" S_1, sci_n(sci_v('k'), 0), g, sci_n(r, -7));
        sci_ans("Rate", r, "mol dm" S_3 " s" S_1, exact3(r));
    }
    else {
        double c = sci_v('R') / (sci_v('k') * p), r = o[unk] == 2 ? sqrt(c) : c;
        char const *sq = o[unk] == 2 ? S2 : "";
        sci_line("[%c]%s=" SFRAC("%s", "%s" S_X "%s") "=%s", X[unk], sq, sci_n(sci_v('R'), 0), sci_n(sci_v('k'), 0), g, sci_n(c, -7));
        if(o[unk] == 2) sci_line("[%c]=\3%s\2=%s mol dm" S_3, X[unk], sci_n(c, -7), sci_n(r, -7));
        char t[24];
        snprintf(t, sizeof t, "Concentration of %c", X[unk]);
        sci_ans(t, r, "mol dm" S_3, exact3(r));
    }
    return true;
}

/* orders from initial rates: the only whole orders 0-2 that fit every full row; then k and what is empty */
static sci_grid_t const ord_g = { 6, 4, { "[A]", "[B]", "[C]", "Rate" }, "nnnn" };
static bool orders(void)
{
    double v[6][4];
    int n = 0, full[6], nf = 0;
    bool use[3] = { false };
    for(int r = 0; r < 6; r++) {
        bool any = false;
        for(int c = 0; c < 4; c++) { v[n][c] = sci_num(r, c); any |= !isnan(v[n][c]); if(!isnan(v[n][c]) && v[n][c] <= 0) return sci_fail("Check the table:", "The values must be more than 0"); }
        if(any) n++;
    }
    int nc = 0;
    for(int c = 0; c < 3; c++) { for(int r = 0; r < n; r++) use[c] |= !isnan(v[r][c]); nc += use[c]; }
    for(int r = 0; r < n; r++) { bool ok = !isnan(v[r][3]); for(int c = 0; c < 3; c++) if(use[c] && isnan(v[r][c])) ok = false; if(ok) full[nf++] = r; }
    if(!nc || nf < 2) return sci_fail("Not enough values", "Two full rows or more are needed");
    int best[3] = { 0 }, hits = 0;
    double k = 0;
    for(int a = 0; a <= (use[0] ? 2 : 0); a++) for(int b = 0; b <= (use[1] ? 2 : 0); b++) for(int c = 0; c <= (use[2] ? 2 : 0); c++) {
        double lo = 1e300, hi = 0, s = 0;
        for(int i = 0; i < nf; i++) {
            double *w = v[full[i]], q = w[3] / (pow(use[0] ? w[0] : 1, a) * pow(use[1] ? w[1] : 1, b) * pow(use[2] ? w[2] : 1, c));
            if(q < lo) lo = q;
            if(q > hi) hi = q;
            s += q;
        }
        if(hi / lo < 1.12) { hits++; best[0] = a; best[1] = b; best[2] = c; k = s / nf; }
    }
    if(!hits) return sci_fail("No whole orders fit", "Check the table");
    if(hits > 1) return sci_fail("Not enough values", "The rows don't fix every order");
    /* why: two experiments where only that one changes, or the change left when the others are taken out */
    char f[60] = "k", t[24];
    int sum = 0;
    for(int c = 0; c < 3; c++) if(use[c]) {
        bool said = false;
        for(int pass = 0; pass < 2 && !said; pass++)
            for(int i = 0; i < nf && !said; i++) for(int j = 0; j < nf && !said; j++) {
                double *p = v[full[i]], *q = v[full[j]], rr = q[3] / p[3], left = rr;
                if(q[c] <= p[c] * 1.0001) continue;
                bool only = true;
                char w[100] = "";
                for(int d = 0; d < 3; d++) if(d != c && use[d] && fabs(q[d] / p[d] - 1) > 1e-6) {
                    only = false;
                    left /= pow(q[d] / p[d], best[d]);
                    snprintf(w + strlen(w), sizeof w - strlen(w), ", [%c] " S_X "%s (order %d)", 'A' + d, sci_n(q[d] / p[d], 3), best[d]);
                }
                if(!only && !pass) continue;
                sci_line("Experiments %d and %d: [%c] " S_X "%s%s, rate " S_X "%s", full[i] + 1, full[j] + 1, 'A' + c, sci_n(q[c] / p[c], 3), w, sci_n(rr, 3));
                if(!only) sci_line("  so from [%c] alone rate " S_X "%s", 'A' + c, sci_n(left, 3));
                sci_line("  %s=%s" SPOW("", "%d") ": order %d for %c", sci_n(left, 3), sci_n(q[c] / p[c], 3), best[c], best[c], 'A' + c);
                said = true;
            }
        snprintf(t, sizeof t, "Order for %c", 'A' + c);
        char o[4];
        snprintf(o, sizeof o, "%d", best[c]);
        sci_ans_text(t, o);
        sum += best[c];
        if(best[c]) snprintf(f + strlen(f), sizeof f - strlen(f), best[c] == 1 ? "[%c]" : "[%c]" S2, 'A' + c);
    }
    sci_line("rate=%s", f);
    double *w = v[full[0]];
    double p = w[3] / k;
    k = w[3];
    for(int c = 0; c < 3; c++) if(use[c]) k /= pow(w[c], best[c]);
    (void)p;
    sci_line("k=" SFRAC("rate", "%s") "=%s %s (experiment %d)", sum ? f + 1 : "1", sci_n(k, -7), k_unit(sum), full[0] + 1);
    sci_ans("Rate constant k", k, k_unit(sum), exact3(k));
    for(int r = 0; r < n; r++) {                /* one empty in a row */
        int e = -1, ne = 0;
        double q = k;
        for(int c = 0; c < 4; c++) if((c == 3 || use[c]) && isnan(v[r][c])) { e = c; ne++; }
        if(ne != 1) continue;
        for(int c = 0; c < 3; c++) if(use[c] && c != e) q *= pow(v[r][c], best[c]);
        char nm[40];
        if(e == 3) {
            sci_line("Experiment %d: rate=%s", r + 1, sci_n(q, -7));
            snprintf(nm, sizeof nm, "Rate in experiment %d", r + 1);
            sci_ans(nm, q, "mol dm" S_3 " s" S_1, exact3(q));
        }
        else if(best[e]) {
            double x = pow(v[r][3] / q, 1.0 / best[e]);
            sci_line("Experiment %d: [%c]%s=" SFRAC("%s", "%s") ", [%c]=%s", r + 1, 'A' + e, best[e] == 2 ? S2 : "", sci_n(v[r][3], 0), sci_n(q, 0), 'A' + e, sci_n(x, -7));
            snprintf(nm, sizeof nm, "[%c] in experiment %d", 'A' + e, r + 1);
            sci_ans(nm, x, "mol dm" S_3, exact3(x));
        }
    }
    return true;
}

static sci_field_t const arr_f[] = {
    { 'k', "Rate constant k", "k", U_K, SF_POS },
    { 'l', "or ln k", "ln k", NULL, SF_IN },
    { 'A', "Arrhenius constant A", "A", U_K, SF_POS, .lo = 1000, .hi = 1e30 },
    { 'L', "or ln A", "ln A", NULL, SF_IN },
    { 'E', "Activation energy Ea", "Ea", U_EA, SF_GE0, 1, .lo = 1000, .hi = 1e6 },
    { 'T', "Temperature", "T", SU_TEMP, SF_POS, .lo = 150, .hi = 6000 },
    { 'R', "Gas constant R", "R", U_R, SF_DEF | SF_EXACT | SF_POS, .def = 8.31, .lo = 8, .hi = 9 },
};
static char const *const arr_e[] = { "k=exp(l)", "A=exp(L)", "k=A*exp(-E/(R*T))", 0 };

static sci_field_t const arr2_f[] = {
    { 'k', "k at temperature 1", "k\xe5\xd1", NULL, SF_POS },
    { 'T', "Temperature 1", "T\xe5\xd1", SU_TEMP, SF_POS, .lo = 150, .hi = 6000 },
    { 'l', "k at temperature 2", "k\xe5\xd2", NULL, SF_POS },
    { 'U', "Temperature 2", "T\xe5\xd2", SU_TEMP, SF_POS, .lo = 150, .hi = 6000 },
    { 'E', "Activation energy Ea", "Ea", U_EA, SF_GE0, 1, .lo = 1000, .hi = 1e6 },
    { 'R', "Gas constant R", "R", U_R, SF_DEF | SF_EXACT | SF_POS, .def = 8.31, .lo = 8, .hi = 9 },
};
static char const *const arr2_e[] = { "ln(k/l)=E/R*(1/U-1/T)", 0 };
static bool arr_two(void)
{
    if(sci_has('T') && sci_has('U') && sci_v('T') == sci_v('U')) return sci_fail("Check the values:", "The two temperatures are the same");
    return sci_solve_eqs();
}

static sci_field_t const lnk_f[] = {
    { 'X', "The graph is", NULL, NULL, 0, .opts = "ln k against 1/T|Use two points of it" },
    { 'M', "Gradient (- sign)", "gradient", NULL, 0, .when = 'X', .on = 1 },
    { 'x', "1/T at point 1", "x\xe5\xd1", NULL, SF_POS, .when = 'X', .on = 2, .lo = 1e-4, .hi = 1e-2 },
    { 'y', "ln k at point 1", "y\xe5\xd1", NULL, 0, .when = 'X', .on = 2 },
    { 'u', "1/T at point 2", "x\xe5\xd2", NULL, SF_POS, .when = 'X', .on = 2, .lo = 1e-4, .hi = 1e-2 },
    { 'v', "ln k at point 2", "y\xe5\xd2", NULL, 0, .when = 'X', .on = 2 },
    { 'G', "Gradient", "gradient", NULL, SF_HIDE },
    { 'E', "Activation energy Ea", "Ea", U_EA, SF_GE0, 1, .lo = 1000, .hi = 1e6 },
    { 'C', "Intercept (ln A)", "ln A", NULL, 0 },
    { 'A', "Arrhenius constant A", "A", U_K, SF_POS },
    { 'R', "Gas constant R", "R", U_R, SF_DEF | SF_EXACT | SF_POS, .def = 8.31, .lo = 8, .hi = 9 },
};
static char const *const lnk_e[] = { "X0:M=-E/R", "X1:G=(v-y)/(u-x)", "X1:G=-E/R", "X1:C=y-G*x", "A=exp(C)", 0 };

static sci_grid_t const lnt_g = { 8, 2, { "T / K", "k" }, "nn" };
static sci_field_t const lnt_f[] = {
    { 'X', "Second column is", NULL, NULL, 0, .opts = "k|ln k" },
    { 'R', "Gas constant R", "R", U_R, SF_DEF | SF_EXACT | SF_POS, .def = 8.31, .lo = 8, .hi = 9 },
};
static double lx[8], ly[8], lm, lc;
static int lnn;
static bool ln_table(void)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    lnn = 0;
    for(int r = 0; r < 8; r++) {
        double T = sci_num(r, 0), k = sci_num(r, 1);
        if(isnan(T) || isnan(k)) continue;
        if(T <= 0 || (!sci_opt('X') && k <= 0)) return sci_fail("Check the table:", "T and k must be more than 0");
        if(T < 150 || T > 5000) sci_check("Check the unit: T=%s K", sci_n(T, -7));
        lx[lnn] = 1 / T;
        ly[lnn] = sci_opt('X') ? k : log(k);
        sci_line("T=%s: " SFRAC("1", "T") "=%s, ln k=%s", sci_n(T, -7), sci_n(lx[lnn], 4), sci_n(ly[lnn], 4));
        sx += lx[lnn]; sy += ly[lnn]; sxx += lx[lnn] * lx[lnn]; sxy += lx[lnn] * ly[lnn];
        lnn++;
    }
    double d = lnn * sxx - sx * sx;
    if(lnn < 2 || fabs(d) < 1e-18) return sci_fail("Not enough values", "Two temperatures or more are needed");
    lm = (lnn * sxy - sx * sy) / d;
    lc = (sy - lm * sx) / lnn;
    double E = -lm * sci_v('R') / 1000;
    sci_line("Best straight line: gradient=%s, intercept=%s", sci_n(lm, 4), sci_n(lc, 4));
    sci_line("Gradient=-" SFRAC("Ea", "R") ", Ea=%s" S_X "%s=%s J mol" S_1, sci_n(-lm, 4), sci_n(sci_v('R'), 0), sci_n(E * 1000, -6));
    sci_line("ln A=intercept, A=e" SPOW("", "%s") "=%s", sci_n(lc, 4), sci_n(exp(lc), 3));
    if(E <= 0) return sci_fail("Check the table:", "Ea would be negative: k must rise with T");
    sci_ans("Activation energy Ea", E, "kJ mol" S_1, 3);
    sci_ans("Gradient", lm, "K", 3);
    sci_ans("Arrhenius constant A", exp(lc), "(as k)", 2);
    return true;
}
static void ln_graph(void)
{
    double x0 = 1e9, x1 = 0, y0 = 1e9, y1 = -1e9;
    for(int i = 0; i < lnn; i++) { x0 = fmin(x0, lx[i]); x1 = fmax(x1, lx[i]); y0 = fmin(y0, ly[i]); y1 = fmax(y1, ly[i]); }
    double a = (x1 - x0) / 8, b = (y1 - y0) / 8;
    x0 -= a; x1 += a; y0 -= b; y1 += b;
    double r = pow(10, floor(log10(y1 - y0)) - 1), q = pow(10, floor(log10(x1 - x0)) - 1);
    y0 = floor(y0 / r) * r; y1 = ceil(y1 / r) * r; x0 = floor(x0 / q) * q; x1 = ceil(x1 / q) * q;
    sci_axes(x0, x1, y0, y1, "1/T", "ln k");
    sci_plot(lx[0] < lx[lnn - 1] ? x0 : x0, lm * x0 + lc, x1, lm * x1 + lc, 0x001f);
    for(int i = 0; i < lnn; i++) sci_dot(lx[i], ly[i], 0xf800);
}

static sci_field_t const grad_f[] = {
    { 'a', "Time at point 1", "t\xe5\xd1", SU_TIME, SF_GE0 },
    { 'y', "Value at point 1", "y\xe5\xd1", NULL, 0 },
    { 'b', "Time at point 2", "t\xe5\xd2", SU_TIME, SF_GE0 },
    { 'z', "Value at point 2", "y\xe5\xd2", NULL, 0 },
    { 'G', "Gradient of tangent", "gradient", NULL, 0 },
    { 'R', "Rate", "rate", U_PERS, SF_GE0 },
};
static char const *const grad_e[] = { "G=(z-y)/(b-a)", "R=abs(G)", 0 };
static bool gradient(void)
{
    if(sci_has('a') && sci_has('b') && sci_v('a') == sci_v('b')) return sci_fail("Check the values:", "The two times are the same");
    if(sci_has('R')) return sci_fail("Clear Rate ([DEL])", "It is worked out from the two points");
    if(!sci_solve_eqs()) return false;
    sci_line("Its units are the value's, per second (mol dm" S_3 " s" S_1 " for a concentration)");
    return true;
}

//--- Equilibria (3.1.6, 3.1.10) ---------------------------------------------------------------------------------

static char const *const eq_names[] = { "A (reactant)", "B (reactant)", "C (product)", "D (product)", "E (product)" };
static sci_grid_t const eq_g = { 5, 3, { "Number", "At start", "At equil." }, "xnn", eq_names };
static sci_field_t const kc_f[] = {
    { 'X', "The table is in", NULL, NULL, 0, .opts = "mol|mol dm" S_3 },
    { 'V', "Volume", "V", SU_VOL, SF_POS, 1, .when = 'X', .on = 1 },
    { 'K', "Kc", "Kc", NULL, SF_POS },
    { 'Z', "Table in terms of x", NULL, NULL, 0, .opts = "No|x is the change|x mol of A at equil.|x mol of B at equil.|x mol of C at equil.|x mol of D at equil.|x mol of E at equil." },
};
static sci_field_t const kp_f[] = {
    { 'X', "The table is in", NULL, NULL, 0, .opts = "mol|partial pressures" },
    { 'U', "Pressures are in", NULL, NULL, 0, .opts = "kPa|Pa|MPa|atm" },
    { 'P', "Total pressure", "P", NULL, SF_POS, .when = 'X', .on = 1 },
    { 'K', "Kp", "Kp", NULL, SF_POS },
    { 'Z', "Table in terms of x", NULL, NULL, 0, .opts = "No|x is the change|x mol of A at equil.|x mol of B at equil.|x mol of C at equil.|x mol of D at equil.|x mol of E at equil." },
};
static double eq_quot(double const *q, int const *nu, double scale, int dn)
{
    double k = 1;
    for(int i = 0; i < 5; i++) if(nu[i]) k *= pow(q[i], nu[i]);
    return k * pow(scale, dn);
}
/* k + (num/den) x: "1-x/2" */
static void in_x(char *t, int size, double k, int num, int den)
{
    int g = igcd(num, den), n = abs(num) / (g ? g : 1), d = abs(den) / (g ? g : 1);
    bool neg = (num < 0) != (den < 0);
    char c[24] = "";
    if(n) snprintf(c, sizeof c, n == 1 ? "%.0dx" : "%dx", n == 1 ? 0 : n);
    if(n && d > 1) snprintf(c + strlen(c), sizeof c - strlen(c), "/%d", d);
    if(n && k < -1e-9 && !neg) snprintf(t, size, "%s-%s", c, sci_n(-k, -7));
    else if(!n || fabs(k) > 1e-9) snprintf(t, size, "%s%s%s", sci_n(fabs(k) > 1e-9 ? k : 0, -7), n ? neg ? "-" : "+" : "", c);
    else snprintf(t, size, "%s%s", neg ? "-" : "", c);
}
/* the table with x in it: x the change, or what is there of one of them at equilibrium */
static bool table_in_x(double const *s, double const *e, int const *nu, int z, char const *u, char const *top, char const *bot, bool kp)
{
    static char const L[] = "ABCDE";
    int r = z - 2, num = 0;
    double k = 0;
    char t[48], nm[32];
    for(int i = 0; i < 5; i++) if(nu[i]) {
        if(!isnan(e[i])) return sci_fail("Clear At equil.", "x stands for it: only Number and At start");
        if(isnan(s[i])) return sci_fail("Not enough values", "Fill in every reactant at the start");
    }
    if(r >= 0 && !nu[r]) return sci_fail("Check x:", "That row is empty");
    char ch[40] = "x";                          /* the change of the one that x is of */
    if(r >= 0 && s[r]) snprintf(ch, sizeof ch, nu[r] < 0 ? "(%s-x)" : "(x-%s)", sci_n(s[r], -7));
    if(r < 0) sci_line("Each one changes by its number" S_X "x"); else sci_line("%c: from %s to x, a change of %s", L[r], sci_n(s[r], -7), ch);
    for(int i = 0; i < 5; i++) if(nu[i]) {
        double c = r < 0 ? s[i] : s[i] - s[r] * nu[i] / nu[r];
        in_x(t, sizeof t, c, nu[i], r < 0 ? 1 : nu[r]);
        num += nu[i];
        k += c;
        int g = abs(nu[i]), h = r < 0 ? 1 : abs(nu[r]);
        char const *sg = nu[i] < 0 ? "-" : "+";
        if(i != r && g == h) sci_line("%c: %s%s%s=%s", L[i], sci_n(s[i], -7), sg, ch, t);
        else if(i != r && h == 1) sci_line("%c: %s%s%d%s=%s", L[i], sci_n(s[i], -7), sg, g, ch, t);
        else if(i != r) sci_line("%c: %s%s" SFRAC("%d", "%d") "%s=%s", L[i], sci_n(s[i], -7), sg, g, h, ch, t);
        snprintf(nm, sizeof nm, "%c at equilibrium", L[i]);
        strcat(t, " ");
        strcat(t, u);
        sci_ans_text(nm, t);
    }
    in_x(t, sizeof t, k, num, r < 0 ? 1 : nu[r]);
    if(kp) sci_line("Total=%s, mole fraction=" SFRAC("amount", "total"), t);
    sci_line("%s=" SFRAC("%s", "%s"), kp ? "Kp" : "Kc", top, bot);
    return true;
}
static bool equilibrium(void)
{
    bool kp = sci_arg == 1, amounts = !sci_opt('X');
    static char const *const pu[] = { "kPa", "Pa", "MPa", "atm" };
    double s[5], e[5], x = NAN, K = sci_v('K');
    int nu[5], dn = 0, ne = 0, last = -1, any = 0;
    bool startgiven = false, was[5];
    for(int i = 0; i < 5; i++) {
        double c = sci_num(i, 0);
        s[i] = sci_num(i, 1);
        e[i] = sci_num(i, 2);
        bool on = !isnan(c) || !isnan(s[i]) || !isnan(e[i]);
        if(on && isnan(c)) sci_check("An empty Number counts as 1");
        if(isnan(c)) c = on ? 1 : 0;
        if(c < 0 || c != floor(c) || c > 9) return sci_fail("Check the table:", "The equation's numbers must be whole");
        if(s[i] < 0 || e[i] < 0) return sci_fail("Check the table:", "Amounts can't be negative");
        nu[i] = on ? (i < 2 ? -1 : 1) * (int)c : 0;
        dn += nu[i];
        any |= nu[i] ? (i < 2 ? 1 : 2) : 0;
        startgiven |= on && !isnan(s[i]);
        was[i] = !isnan(e[i]);
    }
    if(any != 3) return sci_fail("Not enough values", "Fill in a reactant and a product");
    static char const L[] = "ABCDE";
    char const *u = kp && !amounts ? pu[sci_opt('U')] : amounts ? "mol" : "mol dm" S_3;
    /* the change, from a substance with both */
    if(startgiven) for(int i = 0; i < 5; i++) if(nu[i] && isnan(s[i]) && i >= 2) s[i] = 0;      /* none at the start */
    int from = -1;
    char top[80] = "", bot[80] = "";
    for(int i = 0; i < 5; i++) if(nu[i]) {
        char *t = i < 2 ? bot : top;
        int g = abs(nu[i]);
        char pw[8] = "";
        if(g > 1) snprintf(pw, sizeof pw, "\xe5%c", 0xc0 + g);
        snprintf(t + strlen(t), 80 - strlen(t), kp ? "%s(p%c)%s" : "%s[%c]%s", kp && t[0] ? S_X : "", L[i], pw);
    }
    if(sci_opt('Z')) return table_in_x(s, e, nu, sci_opt('Z'), u, top, bot, kp);
    for(int i = 0; i < 5; i++) if(nu[i] && !isnan(s[i]) && !isnan(e[i]) && startgiven) {
        double y = (e[i] - s[i]) / nu[i];
        if(isnan(x)) { x = y; from = i; }
        else if(fabs(y - x) > 0.02 * fmax(fabs(x), 1e-12) + 1e-9) return sci_fail("The values don't agree", "Check the start and equilibrium amounts");
    }
    if(!isnan(x)) {
        bool filled = false;
        for(int i = 0; i < 5; i++) if(nu[i] && isnan(e[i]) && !isnan(s[i])) {
            e[i] = s[i] + nu[i] * x;
            if(!filled) sci_line("%c changes by %s-%s=%s %s", L[from], sci_n(e[from], -7), sci_n(s[from], -7), sci_n(e[from] - s[from], -7), u);
            filled = true;
            int g = abs(nu[i]), h = abs(nu[from]);
            double d = fabs(nu[i] * x);
            if(g == h) sci_line("%c at equilibrium=%s%s%s=%s %s", L[i], sci_n(s[i], -7), nu[i] * x < 0 ? "-" : "+", sci_n(d, -7), sci_n(e[i], -7), u);
            else sci_line("%c at equilibrium=%s%s" SFRAC("%d", "%d") S_X "%s=%s %s", L[i], sci_n(s[i], -7), nu[i] * x < 0 ? "-" : "+", g, h, sci_n(fabs(e[from] - s[from]), -7), sci_n(e[i], -7), u);
            if(e[i] < -1e-9) return sci_fail("Check the table:", "An amount at equilibrium would be negative");
            if(e[i] < 0) e[i] = 0;
        }
        for(int i = 0; i < 2; i++) if(nu[i] && isnan(s[i]) && !isnan(e[i])) {      /* what must have been there */
            int g = abs(nu[i]), h = abs(nu[from]);
            double d = fabs(nu[i] * x);
            s[i] = e[i] - nu[i] * x;
            if(!filled) sci_line("%c changes by %s-%s=%s %s", L[from], sci_n(e[from], -7), sci_n(s[from], -7), sci_n(e[from] - s[from], -7), u);
            filled = true;
            if(from >= 2 && isnan(sci_num(from, 1))) sci_check("%c is taken as 0 at the start", L[from]);
            if(g == h) sci_line("%c at the start=%s%s%s=%s %s", L[i], sci_n(e[i], -7), x < 0 ? "-" : "+", sci_n(d, -7), sci_n(s[i], -7), u);
            else sci_line("%c at the start=%s%s" SFRAC("%d", "%d") S_X "%s=%s %s", L[i], sci_n(e[i], -7), x < 0 ? "-" : "+", g, h, sci_n(fabs(e[from] - s[from]), -7), sci_n(s[i], -7), u);
            if(s[i] < -1e-9) return sci_fail("Check the table:", "An amount at the start would be negative");
            char nm[32];
            snprintf(nm, sizeof nm, "%c at the start", L[i]);
            sci_ans(nm, s[i], u, 3);
        }
    }
    for(int i = 0; i < 5; i++) if(nu[i] && isnan(e[i])) { ne++; last = i; }
    char const *Kn = kp ? "Kp" : "Kc";
    /* scale: what turns an amount into a concentration or a partial pressure */
    double scale = 1, tot = 0;
    bool hasscale = !amounts || dn == 0;
    char const *cu = kp ? pu[sci_opt('U')] : "mol dm" S_3;
    if(!kp && amounts && sci_has('V')) { scale = 1 / sci_v('V'); hasscale = true; }
    if(ne) {
        if(isnan(K)) return sci_fail("Not enough values", startgiven ? "Fill in one more amount, or K" : "Fill in the amounts, or K");
        if(!hasscale && !(kp && amounts)) return sci_fail("Not enough values", "Fill in the volume");
        if(kp && amounts) return sci_fail("Not enough values", "Kp needs an amount at equilibrium of each");
        if(!startgiven) {                       /* one missing at equilibrium: straight from K */
            if(ne > 1) return sci_fail("Not enough values", "Only one amount can be empty");
            double k = 1;
            char p1[160] = "";
            for(int i = 0; i < 5; i++) if(nu[i] && i != last) { k *= pow(e[i] * scale, nu[i]); if(e[i] <= 0) return sci_fail("Check the table:", "Amounts must be more than 0"); }
            double c = pow(K / k, 1.0 / nu[last]);
            for(int i = 0; i < 5; i++) if(nu[i] && i != last) snprintf(p1 + strlen(p1), sizeof p1 - strlen(p1), "%s%c=%s", p1[0] ? ", " : "", L[i], sci_n(e[i] * scale, 0));
            sci_line("%s=" SFRAC("%s", "%s"), Kn, top, bot);
            sci_line("%s (%s)", p1, cu);
            int g = abs(nu[last]);
            double cg = pow(c, g);
            char const *w = kp ? "p" : "";
            if(g > 1) {
                /* its power alone first, rearranged */
                char num[80] = "", den[80] = "";
                bool prod = last >= 2;
                for(int i = 0; i < 5; i++) if(nu[i] && i != last) {
                    char *t = (i < 2) == prod ? num : den;
                    int h = abs(nu[i]);
                    snprintf(t + strlen(t), 80 - strlen(t), "%s%s%s", t[0] ? S_X : "", sci_n(e[i] * scale, 0), h == 1 ? "" : h == 2 ? S2 : S3);
                }
                char *kt = prod ? num : den;
                snprintf(kt + strlen(kt), 80 - strlen(kt), "%s%s", kt[0] ? S_X : "", sci_n(K, 0));
                sci_line("(%s%c)\xe5%c=" SFRAC("%s", "%s") "=%s", w, L[last], 0xc0 + g, num, den[0] ? den : "1", sci_n(cg, -6));
            }
            sci_line("%s%c=%s %s", w, L[last], sci_n(c, -7), cu);
            char nm[48];
            if(kp || !amounts) { snprintf(nm, sizeof nm, kp ? "Partial pressure of %c" : "Concentration of %c", L[last]); sci_ans(nm, c, cu, 0); }
            else {
                sci_line("Moles of %c=%s" S_X "%s=%s mol", L[last], sci_n(c, 0), sci_n(1 / scale, 0), sci_n(c / scale, -7));
                snprintf(nm, sizeof nm, "Concentration of %c", L[last]);
                sci_ans(nm, c, cu, 0);
                snprintf(nm, sizeof nm, "Moles of %c", L[last]);
                sci_ans(nm, c / scale, "mol", 0);
            }
            return true;
        }
        /* everything at the start and K: the change x, the only one that keeps every amount above 0 */
        double lo = -1e30, hi = 1e30;
        for(int i = 0; i < 5; i++) if(nu[i]) {
            if(isnan(s[i])) return sci_fail("Not enough values", "Fill in every amount at the start");
            double b = -s[i] / nu[i];
            if(nu[i] < 0) hi = fmin(hi, b); else lo = fmax(lo, b);
        }
        double a = lo, b = hi;
        for(int it = 0; it < 200; it++) {
            double m = (a + b) / 2, q[5];
            for(int i = 0; i < 5; i++) q[i] = nu[i] ? s[i] + nu[i] * m : 1;
            if(eq_quot(q, nu, scale, dn) < K) a = m; else b = m;
        }
        x = (a + b) / 2;
        char t2[2][120] = { "", "" };
        for(int i = 0; i < 5; i++) if(nu[i]) {
            char *t = t2[i < 2];
            int g = abs(nu[i]);
            char gx[8] = "";
            if(g > 1) snprintf(gx, sizeof gx, "%d", g);
            char sx[40];
            if(s[i] == 0) snprintf(sx, sizeof sx, "%sx", gx); else snprintf(sx, sizeof sx, "%s%s%sx", sci_n(s[i] * scale, 0), nu[i] < 0 ? "-" : "+", gx);
            snprintf(t + strlen(t), 120 - strlen(t), g == 1 && !t[0] && s[i] == 0 ? "%s%s" : "(%s)%s", sx, g == 1 ? "" : g == 2 ? S2 : S3);
        }
        sci_line("Let x be the change in concentration (%s)", cu);
        sci_line("%s=" SFRAC("%s", "%s") "=" SFRAC("%s", "%s") "=%s", Kn, top, bot, t2[0], t2[1], sci_n(K, 0));
        sci_line("Solve: x=%s", sci_n(x * scale, -7));
        for(int i = 0; i < 5; i++) if(nu[i]) {
            char nm[48];
            double q = (s[i] + nu[i] * x);
            snprintf(nm, sizeof nm, kp ? "Partial pressure of %c" : "Concentration of %c", L[i]);
            sci_line("%c: %s%s%s=%s %s", L[i], sci_n(s[i] * scale, 0), nu[i] * x < 0 ? "-" : "+", sci_n(fabs(nu[i] * x * scale), 0), sci_n(q * scale, -7), cu);
            sci_ans(nm, q * scale, cu, 0);
        }
        return true;
    }
    /* every amount at equilibrium is known */
    char nm[48];
    if(startgiven) for(int i = 0; i < 5; i++) if(nu[i] && !was[i]) {
        snprintf(nm, sizeof nm, amounts ? "%c at equilibrium" : "%c at equil.", L[i]);
        sci_ans(nm, e[i], u, 3);
    }
    for(int i = 0; i < 5; i++) if(nu[i] && e[i] <= 0) return sci_fail("Check the table:", "Every amount at equilibrium must be more than 0");
    double mf[5] = { 0 }, Kq;
    if(kp && amounts) {
        char t[100] = "";
        for(int i = 0; i < 5; i++) if(nu[i]) { tot += e[i]; snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", t[0] ? "+" : "", sci_n(e[i], 0)); }
        sci_line("Total moles=%s=%s", t, sci_n(tot, 0));
        for(int i = 0; i < 5; i++) if(nu[i]) {
            mf[i] = e[i] / tot;
            sci_line("Mole fraction of %c=" SFRAC("%s", "%s") "=%s", L[i], sci_n(e[i], 0), sci_n(tot, 0), sci_n(mf[i], 0));
        }
        double P = sci_v('P');
        if(isnan(P) && isnan(K) && dn) {
            for(int i = 0; i < 5; i++) if(nu[i]) { snprintf(nm, sizeof nm, "Mole fraction of %c", L[i]); sci_ans(nm, mf[i], "", 0); }
            return true;
        }
        if(isnan(P) && dn) {                    /* P from Kp */
            double q = eq_quot(mf, nu, 1, 0);
            P = pow(K / q, 1.0 / dn);
            sci_line("Kp=" SFRAC("%s", "%s") ", with p=mole fraction" S_X "P", top, bot);
            char pw[8] = "", kt[60];
            if(dn != 1) snprintf(pw, sizeof pw, "\4%d\2", dn);
            snprintf(kt, sizeof kt, "%s", sci_n(q, 0));
            sci_line("Kp=%s" S_X "P%s, so P%s=" SFRAC("%s", "%s"), kt, pw, pw, sci_n(K, 0), kt);
            sci_line("P=%s %s", sci_n(P, -7), cu);
            for(int i = 0; i < 5; i++) if(nu[i]) { snprintf(nm, sizeof nm, "Mole fraction of %c", L[i]); sci_ans(nm, mf[i], "", 2 > 0 ? 3 : 0); }
            sci_ans("Total pressure", P, cu, 0);
            return true;
        }
        scale = isnan(P) ? 1 : P / tot;
        if(!isnan(P)) for(int i = 0; i < 5; i++) if(nu[i]) {
            sci_line("p%c=mole fraction" S_X "P=%s" S_X "%s=%s %s", L[i], sci_n(mf[i], 0), sci_n(P, 0), sci_n(e[i] * scale, -6), cu);
            snprintf(nm, sizeof nm, "Partial pressure of %c", L[i]);
            sci_ans(nm, e[i] * scale, cu, 0);
        }
    }
    else if(!kp && amounts && !hasscale) {
        if(startgiven) return true;             /* the amounts were the question */
        if(isnan(K)) return sci_fail("Not enough values", "Fill in the volume");
        double q = eq_quot(e, nu, 1, 0), V = pow(q / K, 1.0 / dn);
        sci_line("Kc=" SFRAC("%s", "%s") ", with [ ]=" SFRAC("moles", "V"), top, bot);
        sci_line("V=%s dm" S3, sci_n(V, -7));
        sci_ans("Volume", V, "dm" S3, 0);
        return true;
    }
    else if(!kp && amounts && sci_has('V')) for(int i = 0; i < 5; i++) if(nu[i])
        sci_line("[%c]=" SFRAC("%s", "%s") "=%s mol dm" S_3, L[i], sci_n(e[i], 0), sci_n(1 / scale, 0), sci_n(e[i] * scale, 0));
    if(!isnan(K)) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
    Kq = eq_quot(e, nu, scale, dn);
    char t2[2][140] = { "", "" };
    for(int i = 0; i < 5; i++) if(nu[i]) {
        char *t = t2[i < 2];
        int g = abs(nu[i]);
        char pw[8] = "";
        if(g > 1) snprintf(pw, sizeof pw, "\xe5%c", 0xc0 + g);
        snprintf(t + strlen(t), 140 - strlen(t), "%s%s%s%s%s", t[0] ? S_X : "", g > 1 || strstr(sci_n(e[i] * scale, 0), S_X) ? "(" : "", sci_n(e[i] * scale, 0), g > 1 || strstr(sci_n(e[i] * scale, 0), S_X) ? ")" : "", pw);
    }
    char const *ku = sci_unit_pow(cu, dn);
    sci_line("%s=" SFRAC("%s", "%s"), Kn, top, bot);
    sci_line("  =" SFRAC("%s", "%s") "=%s %s", t2[0], t2[1], sci_n(Kq, -7), ku);
    if(!kp && dn == 0 && amounts && !sci_has('V')) sci_line("(the volume cancels)");
    if(dn == 0) sci_line("The units cancel: no units");
    sci_ans(Kn, Kq, ku, 0);
    return true;
}

static sci_field_t const krel_f[] = {
    { 'K', "K given", "K", NULL, SF_POS },
    { 'U', "Its unit", NULL, NULL, 0, .opts = "none|Pa|kPa|mol dm" S_3 },
    { 'p', "to the power", "power", NULL, SF_DEF | SF_EXACT | SF_WHOLE, .def = 1, .when = 'U', .on = 14 },
    { 'D', "The new equation is", NULL, NULL, 0, .opts = "the same way round|reversed" },
    { 'n', "with its numbers " S_X, "n", NULL, SF_DEF | SF_EXACT | SF_POS, .def = 1 },
};
static bool k_related(void)
{
    if(!sci_has('K') || !sci_has('n')) return sci_fail("Not enough values", "Fill in K and the multiple (0.5: halved)");
    static char const *const un[] = { "", "Pa", "kPa", "mol dm" S_3 };
    double n = sci_v('n'), f = sci_opt('D') ? -n : n, K = pow(sci_v('K'), f), pw = (sci_has('p') ? sci_v('p') : 1) * f;
    char u[60] = "";
    int o = sci_opt('U');
    if(sci_opt('D')) sci_line("Reversed: K becomes " SFRAC("1", "K"));
    if(n != 1) sci_line(n == 0.5 ? "Every number halved: K becomes \3K\2" : "Every number " S_X "%s: K becomes K\4%s\2", sci_n(n, 0), sci_n(n, 0));
    sci_line("New K=(%s)" SPOW("", "%s") "=%s", sci_n(sci_v('K'), 0), sci_n(f, 0), sci_n(K, -7));
    if(o && pw == floor(pw)) snprintf(u, sizeof u, "%s", sci_unit_pow(un[o], (int)pw));
    else if(o && o < 3 && 2 * pw == floor(2 * pw)) { snprintf(u, sizeof u, "%s", un[o]); char t[12]; snprintf(t, sizeof t, "%.0f/2", 2 * pw); for(char *c = t; *c; c++) { if(*c == '/') { strcat(u, "/"); continue; } char q[3] = { '\xe5', (char)(*c == '-' ? 0xcc : 0xc0 + *c - '0'), 0 }; strcat(u, q); } }
    else if(o) snprintf(u, sizeof u, "(%s) to the %s", un[o], sci_n(pw, 0));
    sci_line("Units: %s", u[0] ? u : "none");
    sci_ans("New K", K, u, 0);
    return true;
}

//--- Redox and electrode potentials (3.1.7, 3.1.11) ------------------------------------------------------------------

static sci_field_t const emf_f[] = {
    { 'R', "E of right electrode", "E(right)", SU_VOLT, 0, .ph = "(reduced, + side)", .lo = -7, .hi = 7 },
    { 'L', "E of left electrode", "E(left)", SU_VOLT, 0, .ph = "(oxidised, - side)", .lo = -7, .hi = 7 },
    { 'E', "EMF of the cell", "EMF", SU_VOLT, 0, .lo = -7, .hi = 7 },
};
static char const *const emf_e[] = { "E=R-L", 0 };
static bool emf(void)
{
    if(!sci_solve_eqs()) return false;
    double E = sci_v('E');
    sci_line(E > 0 ? "EMF is positive: the reaction is feasible this way round" : "EMF is not positive: not feasible this way round");
    return true;
}

/* a cell from two half-cells: which way it goes, its representation and equations */
static char const *const hc_names[] = { "Half-cell 1", "Half-cell 2" };
static sci_grid_t const hc_g = { 2, 3, { "Oxidised", "Reduced", "E / V" }, "ffn", hc_names };
typedef struct { char const *ox, *rd; int a, b, w, h, e, oh; } half_t;  /* a ox+h H+ +e e- -> b rd+w H2O+oh OH- */
static double atoms(sci_mol_t const *m, int z) { for(int i = 0; i < m->nel; i++) if(m->z[i] == z) return m->n[i]; return 0; }
static bool half_eq(half_t *q)
{
    sci_mol_t o, r;
    sci_formula(q->ox, &o);
    sci_formula(q->rd, &r);
    bool oh = !strcmp(q->rd, "OH^-"), more = false;
    for(int i = 0; i < o.nel; i++) more |= o.z[i] != 1 && o.z[i] != 8;
    for(int i = 0; i < r.nel; i++) more |= r.z[i] != 1 && r.z[i] != 8;
    bool oxy = atoms(&o, 8) && atoms(&r, 8);
    for(int s = 2; s <= 12; s++) for(int a = 1; a < s; a++) {
        int b = s - a;
        bool ok = true;
        for(int i = 0; i < o.nel; i++) if((o.z[i] != 1 && o.z[i] != 8) || (!more && !oh && o.z[i] == (oxy ? 8 : 1))) ok &= a * o.n[i] == b * atoms(&r, o.z[i]);
        for(int i = 0; i < r.nel; i++) if((r.z[i] != 1 && r.z[i] != 8) || (!more && !oh && r.z[i] == (oxy ? 8 : 1))) ok &= b * r.n[i] == a * atoms(&o, r.z[i]);
        q->a = a; q->b = b;
        q->w = (int)(a * atoms(&o, 8) - b * atoms(&r, 8));
        q->h = (int)(b * atoms(&r, 1) + 2 * q->w - a * atoms(&o, 1));
        q->e = a * o.charge + q->h - b * r.charge;
        q->oh = 0;
        if(oh) ok &= q->h == 0;
        if(!ok) continue;
        /* a hydroxide, or water made into hydrogen: OH- on both sides takes the H+ away */
        if(q->h > 0 && ((!strcmp(q->ox, "H2O") && !strcmp(q->rd, "H2")) || ((strstr(q->ox, "OH") || strstr(q->rd, "OH")) && !atoms(&o, 6) && !atoms(&r, 6)))) { q->oh = q->h; q->w -= q->h; q->h = 0; }
        return true;
    }
    return false;
}
/* a sum of substances, the same ones together; what is below 0 is on the other side */
typedef struct { char const *s; int n; } term_t;
static void put_term(term_t *t, char const *s, int n)
{
    int i = 0;
    while(t[i].s && strcmp(t[i].s, s)) i++;
    t[i].s = s;
    t[i].n += n;
}
static void put_half(term_t *t, half_t const *q, int k, bool electrons)       /* k times, as a reduction */
{
    put_term(t, q->ox, k * q->a);
    put_term(t, "H^+", k * q->h);
    if(electrons) put_term(t, "e^-", k * q->e);
    put_term(t, q->rd, -k * q->b);
    put_term(t, "H2O", -k * q->w);
    if(q->oh) put_term(t, "OH^-", -k * q->oh);
}
static void equation_line(char const *w, term_t const *t)
{
    char o[200] = "", p[64];
    for(int sd = 1; sd >= -1; sd -= 2) {
        bool first = true;
        for(int i = 0; t[i].s; i++) if(t[i].n * sd > 0) {
            sci_pretty(t[i].s, p, sizeof p);
            int n = abs(t[i].n);
            snprintf(o + strlen(o), sizeof o - strlen(o), n == 1 ? "%s%.0d%s" : "%s%d%s", first ? "" : " + ", n == 1 ? 0 : n, p);
            first = false;
        }
        if(sd == 1) strcat(o, " \xe6\x91 ");
    }
    sci_line("%s: %s", w, o);
}
static char phase(char const *f)
{
    static char const gas[] = " H2 O2 N2 Cl2 F2 CO2 CO NO NO2 SO2 NH3 ", liquid[] = " Hg Br2 ";
    char w[32];
    sci_mol_t m;
    snprintf(w, sizeof w, " %s ", f);
    if(!sci_formula(f, &m) || m.charge) return 'a';
    if(strstr(gas, w)) return 'g';
    if(strstr(liquid, w)) return 'l';
    if(m.nel == 1) return 's';
    for(int i = 0; i < m.nel; i++) if(metal(m.z[i])) return 's';
    return !strcmp(f, "H2O") ? 'w' : 'a';
}
static void put_cell(char *t, int size, char const *const *sp, int n)       /* a comma in one phase, a line between two */
{
    for(int i = 0; i < n; i++) {
        char p[64], c = phase(sp[i]), b = i ? phase(sp[i - 1]) : 0;
        sci_pretty(sp[i], p, sizeof p);
        bool same = i && (c == 'w' ? 'a' : c) == (b == 'w' ? 'a' : b) && c != 's';
        snprintf(t + strlen(t), size - strlen(t), "%s%s(%s)", !i ? "" : same ? "," : "|", p, c == 'a' ? "aq" : c == 's' ? "s" : c == 'g' ? "g" : "l");
    }
}
static bool cell_from(void)
{
    half_t q[2];
    double E[2];
    bool eq = true;
    for(int r = 0; r < 2; r++) {
        q[r].ox = sci_cell(r, 0);
        q[r].rd = sci_cell(r, 1);
        E[r] = sci_num(r, 2);
        if(!q[r].ox[0] || !q[r].rd[0] || isnan(E[r])) return sci_fail("Not enough values", "Both forms and E of each half-cell");
        if(fabs(E[r]) > 7) return sci_fail("Check E:", "It is in volts, eg -0.76");
        sci_mol_t m;
        if(!sci_formula(q[r].ox, &m) || !m.nel || !sci_formula(q[r].rd, &m) || !m.nel) return sci_fail("Leave out the electrons", "Only the two forms, eg Fe^3+ and Fe^2+");
        bool ok = half_eq(&q[r]);
        if(ok && q[r].e <= 0) return sci_fail(hc_names[r], q[r].e ? "Oxidised and Reduced are the wrong way round" : "Nothing is reduced: check the charges");
        eq &= ok;
    }
    if(E[0] == E[1]) return sci_fail("Check E:", "The two are the same: no EMF");
    int R = E[1] > E[0];                        /* the right, + electrode */
    half_t const *l = &q[!R], *r = &q[R];
    double emf = E[R] - E[!R];
    char t[200] = "", p[64];
    char const *sp[5];
    int n = 0;
    sci_mol_t m;
#define PT(f) (phase(f) != 's' || !sci_formula(f, &m) || m.nel > 1 || !metal(m.z[0]))
    if(PT(l->rd) && PT(l->ox)) strcpy(t, "Pt(s)|");
    /* H+, OH- and water that react are in it, next to what is dissolved */
    bool hl = eq && l->h > 0 && strcmp(l->rd, "H^+") && strcmp(l->ox, "H^+"), hr = eq && r->h > 0 && strcmp(r->rd, "H^+") && strcmp(r->ox, "H^+");
    char const *add = hl ? "H^+" : eq && l->oh ? "OH^-" : NULL;
    int pr = strchr("aw", phase(l->rd)) ? 0 : strchr("aw", phase(l->ox)) ? 1 : 2;       /* where: with the reduced form, the oxidised, at the end */
    sp[n++] = l->rd;
    if(add && pr == 0) sp[n++] = add;
    if(add && pr == 1 && l->oh) { sp[n++] = add; add = NULL; }
    sp[n++] = l->ox;
    if(add && pr) sp[n++] = add;
    put_cell(t, sizeof t, sp, n);
    strcat(t, "||");
    n = 0;
    sp[n++] = r->ox;
    if(hr) sp[n++] = "H^+";
    if(eq && r->w < 0 && strcmp(r->ox, "H2O")) sp[n++] = "H2O";
    sp[n++] = r->rd;
    if(eq && r->oh) sp[n++] = "OH^-";
    put_cell(t, sizeof t, sp, n);
    if(PT(r->rd) && PT(r->ox)) strcat(t, "|Pt(s)");
#undef PT
    sci_check("Cell: %s", t);
    sci_ans("EMF of the cell", emf, "V", -2);
    sci_pretty(l->rd, p, sizeof p);
    sci_ans_text("Oxidised, at the -", p);
    sci_pretty(r->ox, p, sizeof p);
    sci_ans_text("Reduced, at the +", p);
    sci_line("The more positive E is reduced: it is on the right, the + electrode");
    sci_line("EMF=E(right)-E(left)=%s-(%s)=%s V", sci_n(E[R], -7), sci_n(E[!R], -7), sci_n(emf, -7));
    if(!eq) { sci_check("Something else takes part too: add it, the equations are not written"); return true; }
    term_t a[8] = { { 0 } }, b[8] = { { 0 } }, c[8] = { { 0 } };
    put_half(a, l, -1, true);
    equation_line("At the - electrode", a);
    put_half(b, r, 1, true);
    equation_line("At the + electrode", b);
    int g = igcd(l->e, r->e);
    put_half(c, r, l->e / g, false);
    put_half(c, l, -r->e / g, false);
    int hp = 0, oh = 0;
    for(int i = 0; c[i].s; i++) { if(!strcmp(c[i].s, "H^+")) hp = c[i].n; if(!strcmp(c[i].s, "OH^-")) oh = c[i].n; }
    if(!hp || !oh) equation_line("Overall", c);
    return true;
}

static sci_field_t const ox_f[] = { { 'F', "Formula", "Mr", NULL, SF_MR, .ph = "eg MnO\xe5\xd4^-" } };
/* oxidation states by the rules: F -1, group 1 +1, group 2 +2, Al +3, H +1 (-1 with metals only), O -2 (peroxides -1), Cl, Br, I -1
   unless with O or F; the one left over makes the total the charge */
static int ox_rule(int z)
{
    static uint8_t const g1[] = { 3, 11, 19, 37, 55, 87 }, g2[] = { 4, 12, 20, 38, 56, 88 };
    for(int i = 0; i < 6; i++) { if(z == g1[i]) return 1; if(z == g2[i]) return 2; }
    return z == 13 ? 3 : z == 9 ? -1 : 0;
}
static bool ox_metal(int z) { return ox_rule(z) > 0; }
/* a complex or a salt: ligands and ions of a known charge taken out, one metal is left */
static struct { double sum, nm; int z, bad; char const *s; } oxg;
static void ox_part(char const *s, char const *end, double k)
{
    static struct { char const *f; int8_t q; } const lig[] = { { "NH2CH2CH2NH2", 0 }, { "H2NCH2CH2NH2", 0 }, { "C2H4(NH2)2", 0 }, { "C2O4", -2 }, { "NH4", 1 }, { "NH3", 0 }, { "PF3", 0 }, { "PH3", 0 },
        { "H2O", 0 }, { "OH2", 0 }, { "SO4", -2 }, { "NO3", -1 }, { "CO3", -2 }, { "SCN", -1 }, { "NCS", -1 }, { "CN", -1 }, { "OH", -1 }, { "CO", 0 }, { "Cl", -1 }, { "Br", -1 }, { "F", -1 }, { "I", -1 } };
    while(s < end && !oxg.bad) {
        if(*s == '.') { s++; int c = 0; while(s < end && isdigit((unsigned char)*s)) c = 10 * c + *s++ - '0'; char const *e = s; while(e < end && *e != '.') e++; ox_part(s, e, k * (c ? c : 1)); s = e; continue; }
        bool br = *s == '(';
        char const *in = s + br, *close = NULL;
        if(br) { int d = 1; close = in; while(close < end && d) { d += (*close == '(') - (*close == ')'); close++; } close--; }
        int f = -1, l = 0;
        for(int i = 0; i < N_(lig) && f < 0; i++) {
            l = (int)strlen(lig[i].f);
            if(strncmp(in, lig[i].f, l) || in + l > end || islower((unsigned char)in[l])) continue;
            if(br ? in + l != close : (!strcmp(lig[i].f, "CO") || (isdigit((unsigned char)in[l]) && isdigit((unsigned char)lig[i].f[l - 1])))) continue;
            f = i;
        }
        char const *p = br ? close + 1 : f >= 0 ? in + l : s + 1 + !!islower((unsigned char)s[1]);
        int c = 0;
        char const *num = p;
        while(p < end && isdigit((unsigned char)*p)) c = 10 * c + *p++ - '0';
        if(num == p) c = 1;
        /* ClO3, OCl: not a chloride and oxygens */
        if(f >= 0 && lig[f].q == -1 && strchr("ClBrFI", lig[f].f[0]) && lig[f].f[1] != 'N' && ((!br && *p == 'O') || (s > oxg.s && s[-1] == 'O'))) { oxg.bad = 1; return; }
        if(f >= 0) {
            char t[40];
            sci_pretty(lig[f].f, t, sizeof t);
            if(lig[f].q) sci_line("%s is %+d: %s" S_X "(%+d)=%+.0f", t, lig[f].q, sci_n(k * c, 0), lig[f].q, k * c * lig[f].q); else sci_line("%s is neutral: 0", t);
            oxg.sum += k * c * lig[f].q;
        }
        else if(br) ox_part(in, close, k * c);
        else {
            sci_mol_t m;
            char t[4] = { s[0], num - s > 1 ? s[1] : 0, 0, 0 };
            if(!sci_formula(t, &m) || (!metal(m.z[0]) && m.z[0] != 8)) { oxg.bad = 1; return; }
            int r = m.z[0] == 8 ? -2 : ox_rule(m.z[0]);
            if(r) { sci_line("%s is %+d: %s" S_X "(%+d)=%+.0f", t, r, sci_n(k * c, 0), r, k * c * r); oxg.sum += k * c * r; }
            else if(oxg.z && oxg.z != m.z[0]) oxg.bad = 1;
            else { oxg.z = m.z[0]; oxg.nm += k * c; }
        }
        s = p;
    }
}
static bool ox_complex(char const *s, int charge)
{
    memset(&oxg, 0, sizeof oxg);
    char const *e = strchr(s, '^');
    oxg.s = s;
    ox_part(s, e ? e : s + strlen(s), 1);
    if(oxg.bad || !oxg.z) return sci_fail("More than one is unknown", "The rules don't fix this formula");
    double x = (charge - oxg.sum) / oxg.nm;
    sci_line("The total is the charge, %+d", charge);
    if(oxg.nm == 1) sci_line("%s=%+d-(%+.0f)=%+.0f", sci_el(oxg.z), charge, oxg.sum, x);
    else sci_line("%s=" SFRAC("%+d-(%+.0f)", "%s") "=%s", sci_el(oxg.z), charge, oxg.sum, sci_n(oxg.nm, 0), sci_n(x, 3));
    if(x < 0 || x > 8 || fabs(x - round(x)) > 1e-6) return sci_fail("Check the formula:", "The metal would not have a usual state");
    char p[40], t[12];
    snprintf(p, sizeof p, "Oxidation state of %s", sci_el(oxg.z));
    snprintf(t, sizeof t, x ? "%+.0f" : "%.0f", x);
    sci_ans_text(p, t);
    return true;
}
static bool oxidation(void)
{
    sci_mol_t m;
    char const *s = sci_typed('F');
    if(!sci_has('F') || !sci_formula(s, &m) || !m.nel) return sci_fail("Type a formula", "eg H2SO4 or Cr2O7^2-");
    if(strstr(s, "NH4") && m.nel > 2) for(int i = 0; i < m.nel; i++) if(m.z[i] == 7 && (m.n[i] > 2 || strstr(s, "NO"))) return sci_fail("N is in two different states", "Do NH4^+ and the other ion by themselves");
    int st[SCI_MAXEL], known[SCI_MAXEL], left = 0, u = -1;
    double sum = 0;
    bool metal = false, only_metal = true, hasO = false, hasF = false;
    char p[64], t[16];
    bool boron = false, hyd = false;
    for(int i = 0; i < m.nel; i++) { boron |= m.z[i] == 5; hyd |= m.z[i] == 1; hasO |= m.z[i] == 8; }
    if(boron && hyd && !hasO) return sci_fail("The rules don't fix this", "H is -1 with boron");
    for(int i = 0; i < m.nel; i++) { int z = m.z[i]; metal |= ox_metal(z); hasO |= z == 8; hasF |= z == 9; if(z != 1 && !ox_metal(z)) only_metal = false; }
    for(int i = 0; i < m.nel; i++) {
        int z = m.z[i];
        known[i] = 1;
        if(m.nel == 1) known[i] = 0;
        else if(ox_rule(z)) st[i] = ox_rule(z);
        else if(z == 1) st[i] = metal && only_metal ? -1 : 1;
        else if(z == 8) { if(hasF) known[i] = 0; else st[i] = -2; }
        else if((z == 17 || z == 35 || z == 53) && !hasO && !hasF && m.nel == 2) { int o = m.z[!i]; if(o == 17 || o == 35 || o == 53 || o == 6 || o == 7) known[i] = 0; else st[i] = -1; }
        else known[i] = 0;
        if(known[i]) sum += st[i] * m.n[i]; else { left++; u = i; }
    }
    if(!left) {                                 /* all by rule: O takes the change in a peroxide or superoxide */
        if(fabs(sum - m.charge) > 1e-9)
            for(int i = 0; i < m.nel; i++) if(m.z[i] == 8) { sum -= st[i] * m.n[i]; known[i] = 0; left = 1; u = i; }
    }
    if(left > 1) return ox_complex(s, m.charge);
    double x = 0;
    if(left) {
        x = (m.charge - sum) / m.n[u];
        for(int i = 0; i < m.nel; i++) if(known[i]) sci_line("%s is %+d: %s" S_X "(%+d)=%+.0f", sci_el(m.z[i]), st[i], sci_n(m.n[i], 0), st[i], st[i] * m.n[i]);
        sci_line("The total is the charge, %+d", m.charge);
        if(m.n[u] == 1) sci_line("%s=%+d-(%+.0f)=%+.0f", sci_el(m.z[u]), m.charge, sum, x);
        else sci_line("%s=" SFRAC("%+d-(%+.0f)", "%s") "=%s", sci_el(m.z[u]), m.charge, sum, sci_n(m.n[u], 0), sci_n(x, 3));
        if(fabs(x - round(x)) > 1e-6) sci_line("Not whole: the atoms of %s are not all in the same state", sci_el(m.z[u]));
        if(fabs(x) > 8) return sci_fail("Check the formula:", "No oxidation state is above 8");
    }
    else for(int i = 0; i < m.nel; i++) sci_line("%s is %+d", sci_el(m.z[i]), st[i]);
    for(int i = 0; i < m.nel; i++) {
        double v = known[i] ? st[i] : x;
        snprintf(p, sizeof p, "Oxidation state of %s", sci_el(m.z[i]));
        if(v == 0) strcpy(t, "0"); else if(fabs(v - round(v)) < 1e-6) snprintf(t, sizeof t, "%+.0f", v); else snprintf(t, sizeof t, "%+.2f", v);
        sci_ans_text(p, t);
    }
    return true;
}

//--- Acids and bases (3.1.12) --------------------------------------------------------------------------------------

#define PH_F(s) { s, "pH", "pH", NULL, SF_DP2, .lo = -1.5, .hi = 15.5 }
#define KW_F { 'W', "Kw", "Kw", U_KW, SF_DEF | SF_EXACT | SF_POS, .def = 1e-14, .lo = 1e-17, .hi = 1e-11 }

static sci_field_t const ph_f[] = {
    PH_F('P'),
    { 'H', H_, H_, SU_CONC, SF_POS },
    { 'O', OH_, OH_, SU_CONC, SF_POS },
    KW_F,
};
static char const *const ph_e[] = { "H=10^(-P)", "H=W/O", 0 };

static sci_field_t const water_f[] = {
    PH_F('P'),
    { 'H', H_ " (=" OH_ ")", H_, SU_CONC, SF_POS },
    { 'W', "Kw", "Kw", U_KW, SF_POS, .lo = 1e-17, .hi = 1e-11 },
};
static char const *const water_e[] = { "H=10^(-P)", "W=H^2", 0 };
static bool pure_water(void)
{
    sci_line("Kw=" H_ OH_ "; in pure water " H_ "=" OH_ ", so Kw=" H_ S2);
    if(!sci_solve_eqs()) return false;
    sci_line("It is neutral at any pH: " H_ "=" OH_);
    return true;
}

/* the row's own value, with nobody's mind on the temperature */
static void kw_check(void) { if(sci_has('W') && sci_v('W') == 1e-14 && !sci_sf('W')) sci_check("Kw taken: 1.00" S_X "10\xe5\xcc\xe5\xc1\xe5\xc4, right at 25 \x9c" "C"); }
/* under 10^-6 mol dm-3 the water's own ions count: these forms would say an acid of pH 8 */
static bool strong_ph(void)
{
    if(!sci_solve_eqs()) return false;
    if(sci_v(sci_arg ? 'O' : 'H') < 1e-6) return sci_fail("Too dilute for this", "The water's own H\xe5\xcb and OH\xe5\xcc count too");
    if(sci_arg) kw_check();
    return true;
}

static sci_field_t const strong_f[] = {
    { 'o', "Conc. before dilution", "c\xe5\xd1", SU_CONC, SF_POS, .ph = "(if diluted)" },
    { 'v', "Volume before", "V\xe5\xd1", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'w', "Total volume after", "V\xe5\xd2", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'c', "Concentration of acid", "c", SU_CONC, SF_POS },
    { 'b', "H\xe5\xcb per acid (H\xe5\xd2SO\xe5\xd4 2)", "H\xe5\xcb per acid", NULL, IONS, .def = 1, .say = "H\xe5\xcb from each acid: %s (H\xe5\xd2SO\xe5\xd4 has 2)" },
    { 'H', H_, H_, SU_CONC, SF_POS | SF_STEP },
    PH_F('P'),
};
static char const *const strong_e[] = { "c=o*v/w", "H=b*c", "H=10^(-P)", 0 };

static sci_field_t const base_f[] = {
    { 'o', "Conc. before dilution", "c\xe5\xd1", SU_CONC, SF_POS, .ph = "(if diluted)" },
    { 'v', "Volume before", "V\xe5\xd1", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'w', "Total volume after", "V\xe5\xd2", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'c', "Concentration of base", "c", SU_CONC, SF_POS },
    { 'b', "OH\xe5\xcc per base (M(OH)\xe5\xd2 2)", "OH\xe5\xcc per base", NULL, IONS, .def = 1, .say = "OH\xe5\xcc from each base: %s (Ba(OH)\xe5\xd2 has 2)" },
    { 'O', OH_, OH_, SU_CONC, SF_POS | SF_STEP },
    KW_F,
    { 'H', H_, H_, SU_CONC, SF_POS | SF_STEP },
    PH_F('P'),
};
static char const *const base_e[] = { "c=o*v/w", "O=b*c", "H=W/O", "H=10^(-P)", 0 };

static sci_field_t const weak_f[] = {
    { 'K', "Ka", "Ka", SU_CONC, SF_POS, .lo = 1e-16, .hi = 100 },
    { 'k', "pKa", "pKa", NULL, SF_DP2, .lo = -3, .hi = 16 },
    { 'o', "Conc. before dilution", "c\xe5\xd1", SU_CONC, SF_POS, .ph = "(if diluted)" },
    { 'v', "Volume before", "V\xe5\xd1", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'w', "Total volume after", "V\xe5\xd2", SU_VOL, SF_POS, .ph = "(if diluted)" },
    { 'm', "Mass of acid", "m", SU_MASS, SF_POS, .ph = "(if by mass)" },
    { 'M', "Mr of acid", "Mr", NULL, SF_POS | SF_MR, .ph = "(if by mass)" },
    { 'V', "Volume of solution", "V", SU_VOL, SF_POS, .ph = "(if by mass)" },
    { 'c', "Concentration [HA]", "[HA]", SU_CONC, SF_POS },
    { 'H', H_, H_, SU_CONC, SF_POS | SF_STEP },
    PH_F('P'),
};
static char const *const weak_e[] = { "K=10^(-k)", 0 };
static bool weak(void)
{
    double K = sci_v('K'), c = sci_v('c'), H = sci_v('H');
    if(!sci_has('K') && sci_has('k')) { K = pow(10, -sci_v('k')); sci_line("Ka=10\4-pKa\2=10\4-%s\2=%s mol dm" S_3, sci_n(sci_v('k'), -7), sci_n(K, 0)); }
    if(!sci_has('c')) {
        if(sci_has('o') && sci_has('v') && sci_has('w')) { c = sci_v('o') * sci_v('v') / sci_v('w'); sci_line("[HA]=" SFRAC("c\xe5\xd1V\xe5\xd1", "V\xe5\xd2") "=" SFRAC("%s" S_X "%s", "%s") "=%s mol dm" S_3, sci_n(sci_v('o'), 0), sci_n(sci_v('v'), 0), sci_n(sci_v('w'), 0), sci_n(c, 0)); }
        else if(sci_has('m') && sci_has('M') && sci_has('V')) {
            double n = sci_v('m') / sci_v('M');
            c = n / sci_v('V');
            sci_line("Moles of acid=" SFRAC("%s", "%s") "=%s mol", sci_n(sci_v('m'), 0), sci_n(sci_v('M'), 0), sci_n(n, 0));
            sci_line("[HA]=" SFRAC("%s", "%s") "=%s mol dm" S_3, sci_n(n, 0), sci_n(sci_v('V'), 0), sci_n(c, 0));
        }
    }
    if(!sci_has('H') && sci_has('P')) { H = pow(10, -sci_v('P')); sci_line(H_ "=10\4-pH\2=10\4-%s\2=%s mol dm" S_3, sci_n(sci_v('P'), -7), sci_n(H, 0)); }
    int n = !isnan(K) + !isnan(c) + !isnan(H);
    if(n == 1 && !isnan(K)) {                    /* Ka and pKa only */
        if(sci_has('K')) { sci_line("pKa=-log(Ka)=-log(%s)=%s", sci_n(K, 0), sci_n(-log10(K), 5)); sci_ans("pKa", -log10(K), "", -2); }
        else sci_ans("Ka", K, "mol dm" S_3, 0);
        return true;
    }
    if(n < 2) return sci_fail("Not enough values", "Two are needed: Ka, [HA], pH");
    if(n == 3) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
    sci_line("Ka=" SFRAC(H_ "[A\xe5\xcc]", "[HA]") "=" SFRAC(H_ S2, "[HA]"));
    if(isnan(H)) {
        H = sqrt(K * c);
        if(H < 1e-6) return sci_fail("Too weak or too dilute", "The water's own H\xe5\xcb counts too");
        sci_line(H_ "=\3Ka" S_X "[HA]\2=\3%s" S_X "%s\2=%s", sci_n(K, 0), sci_n(c, 0), sci_n(H, 0));
        if(H > 0.1 * c) {                       /* too much of it splits up for [HA] to stay the same */
            double x = (-K + sqrt(K * K + 4 * K * c)) / 2;
            sci_line("That is over 10%% of [HA]: use [HA]-" H_ ", " H_ S2 "+%s" H_ "-%s=0, " H_ "=%s", sci_n(K, 0), sci_n(K * c, 0), sci_n(x, 0));
            H = x;
        }
        sci_line("pH=-log" H_ "=%s", sci_n(-log10(H), 5));
        sci_ans("pH", -log10(H), "", -2);
        sci_ans(H_, H, "mol dm" S_3, 0);
        return true;
    }
    if(isnan(K)) {
        if(H >= c) return sci_fail("Check the values:", H_ " is more than the acid there is");
        if(H > 0.1 * c) {
            sci_line("At equilibrium [HA]=%s-%s=%s", sci_n(c, 0), sci_n(H, 0), sci_n(c - H, 0));
            K = H * H / (c - H);
            sci_line("Ka=" SFRAC("(%s)" S2, "%s") "=%s mol dm" S_3, sci_n(H, 0), sci_n(c - H, 0), sci_n(K, -6));
        }
        else { K = H * H / c; sci_line("Ka=" SFRAC("(%s)" S2, "%s") "=%s mol dm" S_3, sci_n(H, 0), sci_n(c, 0), sci_n(K, -6)); }
        sci_ans("Ka", K, "mol dm" S_3, 0);
        sci_ans("pKa", -log10(K), "", -2);
        return true;
    }
    c = H * H / K;
    if(H > 0.1 * c) return sci_fail("Check the values:", "Too much of the acid splits up for [HA] to stay the same");
    sci_line("[HA]=" SFRAC(H_ S2, "Ka") "=" SFRAC("(%s)" S2, "%s") "=%s mol dm" S_3, sci_n(H, 0), sci_n(K, 0), sci_n(c, -6));
    sci_ans("Concentration [HA]", c, "mol dm" S_3, 0);
    return true;
}

static sci_field_t const buf_f[] = {
    { 'K', "Ka", "Ka", SU_CONC, SF_POS | SF_STEP, .lo = 1e-16, .hi = 100 },
    { 'k', "pKa", "pKa", NULL, SF_DP2 | SF_STEP, .lo = -3, .hi = 16 },
    { 'a', "Conc. of weak acid", "c", SU_CONC, SF_POS },
    { 'v', "Volume of acid", "V", SU_VOL, SF_POS },
    { 'n', "Moles of weak acid", "n(HA)", SU_MOL, SF_POS | SF_STEP },
    { 'b', "Conc. of salt", "c(salt)", SU_CONC, SF_POS },
    { 'w', "Volume of salt", "V(salt)", SU_VOL, SF_POS },
    { 'm', "Mass of salt", "m(salt)", SU_MASS, SF_POS },
    { 'M', "Mr of salt", "Mr(salt)", NULL, SF_POS | SF_MR },
    { 's', "Moles of salt", "n(salt)", SU_MOL, SF_GE0 | SF_STEP | SF_SOFT, .ph = "(none)" },
    { 'c', "Conc. of alkali added", "c(OH\xe5\xcc)", SU_CONC, SF_POS },
    { 'u', "Its volume", "V(OH\xe5\xcc)", SU_VOL, SF_POS },
    { 'g', "Mass of alkali added", "m(alkali)", SU_MASS, SF_POS },
    { 'A', "Mr of alkali", "Mr(alkali)", NULL, SF_POS | SF_MR },
    { 'O', "Moles OH\xe5\xcc added", "n(OH\xe5\xcc)", SU_MOL, SF_GE0 | SF_STEP | SF_SOFT, .ph = "(none)" },
    { 'h', "Moles H\xe5\xcb added", "n(H\xe5\xcb)", SU_MOL, SF_GE0 | SF_SOFT, .ph = "(none)" },
    { 'x', "HA in the buffer", "HA", SU_MOL, SF_POS | SF_HIDE },
    { 'y', "A\xe5\xcc in the buffer", "A\xe5\xcc", SU_MOL, SF_POS | SF_HIDE },
    { 'H', H_, H_, SU_CONC, SF_POS | SF_STEP },
    PH_F('P'),
};
static char const *const buf_e[] = { "n=a*v", "s=b*w", "s=m/M", "O=c*u", "O=g/A", "K=10^(-k)", "x=n-O+h", "y=s+O-h", "H=10^(-P)", "H=K*x/y", 0 };
static bool buffer(void)
{
    bool vol = false;
    for(char const *s = "vnwmsMcugAOh"; *s; s++) vol |= sci_has(*s);
    if(!vol && (sci_has('a') || sci_has('b'))) {        /* no volumes at all: 1 dm3 of the buffer */
        sci_set('v', 1); sci_set('w', 1);
        sci_check("No volumes: both concentrations are those in the buffer itself");
    }
    if(sci_has('c') || sci_has('A')) sci_check("OH\xe5\xcc from each alkali: 1 (Ba(OH)\xe5\xd2 has 2: use Moles OH\xe5\xcc)");
    /* half-given pairs would silently count as none added */
    if((sci_has('c') != sci_has('u')) || (sci_has('g') != sci_has('A'))) return sci_fail("Not enough values", "The alkali added: fill in both of its values");
    if((sci_has('b') != sci_has('w')) && !sci_has('m') && !sci_has('s') && !sci_has('P')) return sci_fail("Not enough values", "The salt: fill in its concentration and volume");
    if((sci_has('m') && !sci_has('M')) || (sci_has('M') && !sci_has('m') && !sci_has('s') && !sci_has('P'))) return sci_fail("Not enough values", "The salt: fill in its mass and Mr");
    sci_line("Ka=" SFRAC(H_ "[A\xe5\xcc]", "[HA]") " (the volume cancels: moles will do)");
    return sci_solve_eqs();
}

static sci_field_t const mix_f[] = {
    { 'a', "Conc. of strong acid", "c(acid)", SU_CONC, SF_POS },
    { 'v', "Volume of acid", "V(acid)", SU_VOL, SF_POS },
    { 'p', "H\xe5\xcb per acid (H\xe5\xd2SO\xe5\xd4 2)", "H\xe5\xcb per acid", NULL, IONS, .def = 1, .say = "H\xe5\xcb from each acid: %s (H\xe5\xd2SO\xe5\xd4 has 2)" },
    { 'b', "Conc. of strong base", "c(base)", SU_CONC, SF_POS },
    { 'w', "Volume of base", "V(base)", SU_VOL, SF_POS },
    { 'q', "OH\xe5\xcc per base (M(OH)\xe5\xd2 2)", "OH\xe5\xcc per base", NULL, IONS, .def = 1, .say = "OH\xe5\xcc from each base: %s (Ba(OH)\xe5\xd2 has 2)" },
    KW_F,
};
static bool mixture(void)
{
    if(!sci_has('a') || !sci_has('v') || !sci_has('b') || !sci_has('w')) return sci_fail("Not enough values", "Fill in both concentrations and volumes");
    double p = sci_v('p'), q = sci_v('q'), h = sci_v('a') * sci_v('v') * p, o = sci_v('b') * sci_v('w') * q, V = sci_v('v') + sci_v('w'), W = sci_v('W'), H;
    char pt[20] = "", qt[20] = "";
    if(p != 1) snprintf(pt, sizeof pt, S_X "%s", sci_n(p, 0));
    if(q != 1) snprintf(qt, sizeof qt, S_X "%s", sci_n(q, 0));
    sci_line("Moles of H\xe5\xcb=%s" S_X "%s%s=%s mol", sci_n(sci_v('a'), 0), sci_n(sci_v('v'), 0), pt, sci_n(h, 0));
    sci_line("Moles of OH\xe5\xcc=%s" S_X "%s%s=%s mol", sci_n(sci_v('b'), 0), sci_n(sci_v('w'), 0), qt, sci_n(o, 0));
    if(fabs(h - o) < 1e-9 * h) {
        H = sqrt(W);
        sci_line("Neither is in excess: neutral, " H_ "=\3Kw\2=%s", sci_n(H, 0));
    }
    else {
        bool acid = h > o;
        double e = fabs(h - o), c = e / V;
        if(c < 1e-6) return sci_fail("Too near to neutral", "The water's own ions count too");
        sci_line("Excess %s=%s-%s=%s mol", acid ? "H\xe5\xcb" : "OH\xe5\xcc", sci_n(acid ? h : o, 0), sci_n(acid ? o : h, 0), sci_n(e, 0));
        sci_line("Total volume=%s+%s=%s dm" S3, sci_n(sci_v('v'), 0), sci_n(sci_v('w'), 0), sci_n(V, 0));
        sci_line("%s=" SFRAC("%s", "%s") "=%s mol dm" S_3, acid ? H_ : OH_, sci_n(e, 0), sci_n(V, 0), sci_n(c, 0));
        if(!acid) kw_check();
        H = acid ? c : W / c;
        if(!acid) sci_line(H_ "=" SFRAC("Kw", OH_) "=" SFRAC("%s", "%s") "=%s", sci_n(W, 0), sci_n(c, 0), sci_n(H, 0));
    }
    sci_line("pH=-log(%s)=%s", sci_n(H, 0), sci_n(-log10(H), 5));
    sci_ans("pH", -log10(H), "", -2);
    return true;
}

/* a titration's pH curve: base added to acid */
static sci_field_t const curve_f[] = {
    { 'S', "Acid in the flask", NULL, NULL, 0, .opts = "Strong|Weak" },
    { 'a', "Conc. of acid", "c(acid)", SU_CONC, SF_POS },
    { 'v', "Volume of acid", "V(acid)", SU_VOL, SF_POS },
    { 'p', "H\xe5\xcb per acid (H\xe5\xd2SO\xe5\xd4 2)", "H\xe5\xcb per acid", NULL, IONS, .def = 1, .when = 'S', .on = 1, .say = "H\xe5\xcb from each acid: %s (H\xe5\xd2SO\xe5\xd4 has 2)" },
    { 'K', "Ka", "Ka", SU_CONC, SF_POS, .when = 'S', .on = 2, .lo = 1e-16, .hi = 100 },
    { 'B', "Base in the burette", NULL, NULL, 0, .opts = "Strong|Weak (as ammonia)" },
    { 'b', "Conc. of base", "c(base)", SU_CONC, SF_POS },
    { 'q', "OH\xe5\xcc per base (M(OH)\xe5\xd2 2)", "OH\xe5\xcc per base", NULL, IONS, .def = 1, .when = 'B', .on = 1, .say = "OH\xe5\xcc from each base: %s (Ba(OH)\xe5\xd2 has 2)" },
    { 'w', "Volume added", "V(added)", SU_VOL, SF_GE0, .ph = "(empty: the main points)" },
    KW_F,
};
static struct { bool wa, wb; double a, v, K, b, W, Ve; } cu;
/* pH from the charge balance, any mixture */
static double curve_ph(double w)
{
    double V = cu.v + w, A = cu.a * cu.v / V, B = cu.b * w / V, lo = -2, hi = 16, Kb = 5.75e-10;     /* (NH4+'s Ka) */
    for(int i = 0; i < 60; i++) {
        double p = (lo + hi) / 2, H = pow(10, -p);
        double q = H + (cu.wb ? B * H / (H + Kb) : B) - cu.W / H - (cu.wa ? A * cu.K / (H + cu.K) : A);
        if(q > 0) lo = p; else hi = p;
    }
    return (lo + hi) / 2;
}
static bool curve(void)
{
    cu.wa = sci_opt('S'); cu.wb = sci_opt('B');
    cu.a = sci_v('a'); cu.v = sci_v('v'); cu.K = sci_v('K'); cu.b = sci_v('b'); cu.W = sci_v('W');
    if(!sci_has('a') || !sci_has('v') || !sci_has('b') || (cu.wa && !sci_has('K')) || !sci_has('W')) return sci_fail("Not enough values", cu.wa ? "Fill in the concentrations, volume and Ka" : "Fill in the concentrations and volume");
    double p = sci_v('p'), q = sci_v('q');
    if(cu.wa) sci_check("Taken: the weak acid gives 1 H\xe5\xcb");
    if(p != 1) sci_line(H_ "=%s" S_X "%s=%s", sci_n(p, 0), sci_n(cu.a, 0), sci_n(cu.a * p, 0));
    if(q != 1) sci_line(OH_ "=%s" S_X "%s=%s", sci_n(q, 0), sci_n(cu.b, 0), sci_n(cu.b * q, 0));
    cu.a *= p;
    cu.b *= q;
    cu.Ve = cu.a * cu.v / cu.b;
    double h = cu.a * cu.v, w = sci_v('w'), V, H;
    sci_line(p != 1 || q != 1 ? "Equivalence: moles of OH\xe5\xcc=moles of H\xe5\xcb=%s" S_X "%s=%s" : "Equivalence: moles of base=moles of acid=%s" S_X "%s=%s", sci_n(cu.a, 0), sci_n(cu.v, 0), sci_n(h, 0));
    sci_line("Volume of base=" SFRAC("%s", "%s") "=%s dm" S3 "=%s cm" S3, sci_n(h, 0), sci_n(cu.b, 0), sci_n(cu.Ve, 0), sci_n(cu.Ve * 1000, 0));
    if(isnan(w)) {
        double p0 = cu.wa ? -log10(sqrt(cu.K * cu.a)) : -log10(cu.a);
        sci_ans("Volume at equivalence", cu.Ve * 1000, "cm" S3, 0);
        sci_ans("pH at the start", p0, "", -2);
        sci_line(cu.wa ? "Start: " H_ "=\3Ka" S_X "[HA]\2, pH=%s" : "Start: " H_ "=[acid], pH=%s", sci_n(p0, 4));
        if(cu.wa) {
            sci_ans("pH at half-equivalence", -log10(cu.K), "", -2);
            sci_line("Half-equivalence (%s cm" S3 "): [HA]=[A\xe5\xcc], pH=pKa=%s", sci_n(cu.Ve * 500, 0), sci_n(-log10(cu.K), 4));
        }
        double pe = curve_ph(cu.Ve);
        sci_line("pH at equivalence is %s: %s", pe > 7.3 ? "above 7" : pe < 6.7 ? "below 7" : "7",
                 cu.wa && cu.wb ? "no steep part, no indicator suits" : cu.wa ? "phenolphthalein suits, not methyl orange" : cu.wb ? "methyl orange suits, not phenolphthalein" : "either indicator suits");
        sci_line("TOOLS: Graph draws the curve");
        return true;
    }
    if(cu.wb) return sci_fail("A weak base's pH needs its own Ka", "Clear Volume added, then TOOLS: Graph");
    double o = cu.b * w;
    V = cu.v + w;
    sci_line("Moles of OH\xe5\xcc added=%s" S_X "%s=%s", sci_n(cu.b, 0), sci_n(w, 0), sci_n(o, 0));
    if(fabs(o - h) < 1e-9 * h) {
        if(cu.wa) return sci_fail("This is the equivalence point", "Only the salt is left: not an A-level calculation");
        H = sqrt(cu.W);
        sci_line("Equivalence: neutral");
    }
    else if(o > h) {
        double c = (o - h) / V;
        sci_line("Excess OH\xe5\xcc=%s-%s=%s mol", sci_n(o, 0), sci_n(h, 0), sci_n(o - h, 0));
        sci_line(OH_ "=" SFRAC("%s", "%s") "=%s", sci_n(o - h, 0), sci_n(V, 0), sci_n(c, 0));
        kw_check();
        H = cu.W / c;
        sci_line(H_ "=" SFRAC("Kw", OH_) "=%s", sci_n(H, 0));
    }
    else if(cu.wa && o > 0) {
        H = cu.K * (h - o) / o;
        sci_line("HA left=%s-%s=%s mol, A\xe5\xcc=%s mol", sci_n(h, 0), sci_n(o, 0), sci_n(h - o, 0), sci_n(o, 0));
        sci_line(H_ "=Ka" S_X SFRAC("HA", "A\xe5\xcc") "=%s", sci_n(H, 0));
    }
    else if(cu.wa) { H = sqrt(cu.K * cu.a); sci_line(H_ "=\3Ka" S_X "[HA]\2=%s", sci_n(H, 0)); }
    else {
        H = (h - o) / V;
        sci_line("H\xe5\xcb left=%s-%s=%s mol", sci_n(h, 0), sci_n(o, 0), sci_n(h - o, 0));
        sci_line(H_ "=" SFRAC("%s", "%s") "=%s", sci_n(h - o, 0), sci_n(V, 0), sci_n(H, 0));
    }
    sci_line("pH=-log(%s)=%s", sci_n(H, 0), sci_n(-log10(H), 5));
    sci_ans("pH", -log10(H), "", -2);
    return true;
}
static void curve_graph(void)
{
    double x1 = cu.Ve * 2000, r = pow(10, floor(log10(x1)));
    x1 = ceil(x1 / r) * r;
    sci_axes(0, x1, 0, 14, "volume added / cm" S3, "pH");
    double px = 0, py = curve_ph(0);
    for(int i = 1; i <= 170; i++) {
        double x = x1 * i / 170, y = curve_ph(x / 1000);
        sci_plot(px, py, x, y, 0x001f);
        px = x; py = y;
    }
    double e = curve_ph(cu.Ve);
    sci_dot(cu.Ve * 1000, e, 0xf800);
    sci_note_at(cu.Ve * 1000, e, "equivalence");
    if(cu.wa) { sci_dot(cu.Ve * 500, curve_ph(cu.Ve / 2), 0xf800); sci_note_at(cu.Ve * 500 - x1 / 12, curve_ph(cu.Ve / 2) - 1.8, "pH=pKa"); }
}

//--- Transition metals (3.2.5) and analysis (3.3.6, 3.3.15, 3.3.16) --------------------------------------------------------

static sci_unit_t const U_H[] = { { "J s", 1, 0 }, { 0 } };
static sci_unit_t const U_NM[] = { { "m", 1, 0 }, { "nm", 1e-9, 0 }, { 0 } };
static sci_field_t const colour_f[] = {
    { 'E', "Energy change " S_DELTA "E", S_DELTA "E", SU_ENERGY, SF_POS, .lo = 1e-22, .hi = 1e-16 },
    { 'f', "Frequency", "f", SU_HZ, SF_POS, .lo = 1e12, .hi = 1e17 },
    { 'w', "Wavelength", "wavelength", U_NM, SF_POS, 1, .lo = 1e-8, .hi = 1e-4 },
    { 'M', "Energy for 1 mol", "E(1 mol)", SU_KJMOL, SF_POS, .ph = "(optional)", .lo = 1, .hi = 1e5 },
    { 'h', "Planck constant h", "h", U_H, SF_DEF | SF_EXACT | SF_POS, .def = 6.63e-34, .lo = 6e-34, .hi = 7e-34 },
    { 'c', "Speed of light c", "c", SU_SPEED, SF_DEF | SF_EXACT | SF_POS, .def = 3e8, .lo = 2.9e8, .hi = 3.1e8 },
    { 'L', "Avogadro constant", "L", U_L, SF_DEF | SF_EXACT | SF_POS, .def = 6.022e23, .lo = 6e23, .hi = 6.1e23 },
};
static char const *const colour_e[] = { "f=c/w", "E=h*f", "M=E*L/1000", 0 };

/* a colorimeter's calibration line: two points read from it, then the sample */
static sci_field_t const absb_f[] = {
    { 'a', "Conc. at point 1", "c\xe5\xd1", SU_CONC, SF_GE0 },
    { 'y', "Absorbance at point 1", "A\xe5\xd1", NULL, SF_GE0 },
    { 'b', "Conc. at point 2", "c\xe5\xd2", SU_CONC, SF_GE0 },
    { 'z', "Absorbance at point 2", "A\xe5\xd2", NULL, SF_GE0 },
    { 'G', "Gradient of the line", "gradient", NULL, SF_STEP },
    { 'A', "Absorbance, sample", "A", NULL, SF_GE0 },
    { 'c', "Conc. of the sample", "c", SU_CONC, SF_GE0 },
};
static char const *const absb_e[] = { "G=(z-y)/(b-a)", "c=a+(A-y)/G", 0 };
static bool absorbance(void)
{
    if(sci_has('a') && sci_has('b') && sci_v('a') == sci_v('b')) return sci_fail("Check the values:", "The two concentrations are the same");
    if(sci_has('y') && sci_has('z') && sci_v('y') == sci_v('z')) return sci_fail("Check the values:", "The two absorbances are the same");
    if(!sci_solve_eqs()) return false;
    double A = sci_v('A'), y = sci_v('y'), z = sci_v('z');
    if(A > fmax(y, z) || A < fmin(y, z)) sci_check("The sample is outside the two points: the line may bend there");
    return true;
}

sci_field_t const sci_rf_f[] = {
    { 's', "Distance of the spot", "spot", SU_LEN, SF_POS, 1 },
    { 'f', "Distance of solvent", "solvent", SU_LEN, SF_POS, 1 },
    { 'R', "Rf", "Rf", NULL, SF_POS },
};
char const *const sci_rf_e[] = { "R=s/f", 0 };
bool sci_rf(void)
{
    if(sci_has('s') && sci_has('f') && sci_v('s') > sci_v('f')) return sci_fail("Check the values:", "The spot can't pass the solvent front");
    if(sci_has('R') && sci_v('R') > 1) return sci_fail("Check the values:", "Rf is never above 1");
    return sci_solve_eqs();
}

/* high-resolution mass spectra: every CHNO formula with that precise Mr */
static sci_field_t const pre_f[] = {
    { 'M', "Precise Mr", "Mr", NULL, SF_POS },
    { 'H', "Precise Ar of H", "H", NULL, SF_DEF | SF_EXACT | SF_POS, .def = 1.00794 },
    { 'C', "Precise Ar of C", "C", NULL, SF_DEF | SF_EXACT | SF_POS, .def = 12 },
    { 'N', "Precise Ar of N", "N", NULL, SF_DEF | SF_EXACT | SF_GE0, .def = 14.0031 },
    { 'O', "Precise Ar of O", "O", NULL, SF_DEF | SF_EXACT | SF_GE0, .def = 15.9949 },
};
static bool precise(void)
{
    double M = sci_v('M'), h = sci_v('H'), c = sci_v('C'), nn = sci_v('N'), o = sci_v('O');
    if(!sci_has('M') || !sci_has('H') || !sci_has('C')) return sci_fail("Not enough values", "Fill in the precise Mr and the Ar of H and C");
    if(M > 400) return sci_fail("Mr is too big", "Only up to 400");
    char const *t = sci_typed('M'), *dot = strchr(t, '.');
    int dp = dot ? (int)strspn(dot + 1, "0123456789") : 0;
    if(dp < 3) return sci_fail("Mr must be precise", "At least 3 decimal places");
    double tol = 1.5 * pow(10, -(dp > 4 ? 4 : dp));
    int found = 0;
    for(int C = 1; C * c <= M + 1; C++) for(int N = 0; N * nn <= M && N <= (nn > 0 && sci_has('N') ? 6 : 0); N++) for(int O = 0; O <= (o > 0 && sci_has('O') ? 10 : 0); O++) {
        double left = M - C * c - N * nn - O * o;
        if(left < -tol) break;
        int H = (int)round(left / h);
        if(H > 2 * C + 2 + N || (H + N) % 2 || fabs(left - H * h) > tol) continue;
        char f[48] = "", p[64];
        put_formula(f, sizeof f, "C", C, false);
        if(H) put_formula(f, sizeof f, "H", H, false);
        if(N) put_formula(f, sizeof f, "N", N, false);
        if(O) put_formula(f, sizeof f, "O", O, false);
        sci_pretty(f, p, sizeof p);
        sci_line("%s: %d" S_X "%.6g+%d" S_X "%.6g+%d" S_X "%.6g+%d" S_X "%.6g=%.4f", p, C, c, H, h, N, nn, O, o, C * c + H * h + N * nn + O * o);
        if(found++ < 8) sci_ans_text("Molecular formula", p);
    }
    return found ? true : sci_fail("No formula fits", "Only C, H, N and O are tried; check the Ar used");
}

static char const *const ir_p[] = { "#Bond\tWavenumber / cm" S_1, "N-H (amines)\t3300-3500", "O-H (alcohols)\t3230-3550", "C-H\t2850-3300",
    "O-H (acids)\t2500-3000", "C\xe6\xb2N\t2220-2260", "C=O\t1680-1750", "C=C\t1620-1680", "C-O\t1000-1300", "C-C\t750-1100", 0 };
static char const *const h1_p[] = { "#Type of proton\t\xe6\x43 / ppm", "ROH\t0.5-5.0", "RCH\xe5\xd3\t0.7-1.2", "RNH\xe5\xd2\t1.0-4.5", "R\xe5\xd2" "CH\xe5\xd2\t1.2-1.4", "R\xe5\xd3" "CH\t1.4-1.6",
    "R-CO-CH (next to C=O)\t2.1-2.6", "R-O-CH (alcohol, ether)\t3.1-3.9", "RCH\xe5\xd2" "Cl or Br\t3.1-4.2", "R-COO-CH (ester)\t3.7-4.1", "RCH=CH (alkene)\t4.5-6.0",
    "RCHO (aldehyde)\t9.0-10.0", "RCOOH (acid)\t10.0-12.0", 0 };
static char const *const c13_p[] = { "#Type of carbon\t\xe6\x43 / ppm", "C-C\t5-40", "R-C-Cl or Br\t10-70", "R-CO-C (next to C=O)\t20-50", "R-C-N\t25-60", "C-O (alcohol, ether, ester)\t50-90",
    "C=C\t90-150", "R-C\xe6\xb2N\t110-125", "Benzene ring\t110-160", "R-CO- (ester or acid)\t160-185", "R-CO- (aldehyde, ketone)\t190-220", 0 };

static sci_field_t const no_f[1];

//--- The lists -----------------------------------------------------------------------------------------------------------------

static sci_form_t const amount[] = {
    SCI_FORM("Moles", "mole mol concentration molar mass amount avogadro constant mr dm solution volume particles atoms molecules number relative formula molecular g dm solubility dissolved ions number atoms", moles_f, moles_e, .calc = moles,
        .note = "Fill in what the question gives, leave the rest empty.|Change a unit with LEFT and RIGHT on its row.|Mr takes a formula: CuSO\xe5\xd4.5H\xe5\xd2O (ALPHA types letters)."),
    SCI_FORM("Reacting Mass, Yield", "reacting mass masses percentage yield theoretical product reactant density equation ratio stoichiometry calculate produced formed needed hydrolysed burned mass product", react_f, react_e,
        .note = "In equation: the numbers in front in the balanced equation.|A liquid: its volume and density.|Percentage yield empty: found from the product's mass, or 100."),
    SCI_FORM("Limiting Reactant", "limiting excess reagent reactant which runs out yield product limiting reagent", limit_f, NULL, .calc = limiting),
    SCI_FORM("Titration", "standard solution titration titre burette pipette flask concentration dilute diluted volumetric acid alkali thiosulfate iodine manganate redox percentage purity neutralisation neutralise mass copper iron sample alloy bleach iron tablets second titration", titr_f, titr_e, .calc = titration,
        .note = "Burette: the solution of known concentration. Sample: what is in the conical flask.|Made up to: when the sample was taken out of a bigger flask (25.0 from 250 cm" S3 ").|Volume diluted: a solution put in that flask, eg 10.0 cm" S3 " of bleach.|Two equations: iodine made by the sample, then titrated.|Two titrations: find the moles of one substance with the first. Then the second, with One, less another: both in the same volume."),
    SCI_FORM("Back Titration", "back titration excess acid alkali left over unreacted added titrated percentage purity mr solid hydrolysed ester oil tablet aspirin carbonate edta hydrated aliquot saponification", back_f, back_e, .calc = back_titration,
        .note = "1. Too much of one thing is added to the sample. 2. What is left of it is titrated.|Burette and Added one: the numbers in the titration's equation. Added, with the sample: in the other equation.|A part only: Volume titrated out of its flask, or Volume of sample used from its flask.|Percentage empty: found, or 100 to find the Mr."),
    SCI_FORM("Mean Titre", "mean titre concordant titration results average burette readings rough titration", no_f, NULL, .calc = mean_titre, .grid = &titre_g),
    SCI_FORM("Dilution", "dilution dilute diluted diluting water added concentration volume", dil_f, dil_e),
    SCI_FORM("Ideal Gas pV=nRT", "ideal gas equation constant molar mass syringe pv nrt pressure volume temperature vapour kpa kelvin moles mr volatile liquid", gas_f, gas_e,
        .note = "SI units are used: Pa, m" S3 ", K.|Another substance: moles of a gas made from, or needed by, something else in the equation."),
    SCI_FORM("Gas Volume (24 dm" S3 ")", "gas volume molar 24 room temperature rtp", gas24_f, gas24_e, .note = "1 mol of any gas is 24 dm" S3 " at 20 \x9c" "C and 1 atmosphere (GCSE)."),
    SCI_FORM("Reacting Gas Volumes", "gas gases volume volumes reacting same temperature pressure excess left remaining total mixture burned combustion oxygen air cooled avogadro", gv_f, NULL, .calc = gas_volumes, .grid = &gv_g,
        .note = "All at the same temperature and pressure: volumes are in the ratio of the equation.|Number: the one in front in the equation, 6.5 too. Leave out solids.|Water is a liquid when the mixture has cooled below 100 \x9c" "C.|Burned in air: the volume of air in row B, and 21 in % of B."),
    SCI_FORM("CxHy from Gas Volumes", "hydrocarbon formula cxhy gas volumes combustion oxygen used carbon dioxide alkali contraction eudiometry", chv_f, chv_e, .calc = cxhy,
        .note = "Only for a hydrocarbon burned completely.|Alkali takes out the CO\xe5\xd2: what is left is oxygen.|All volumes at the same temperature and pressure, the water a liquid."),
    SCI_FORM("Combustion Analysis", "combustion analysis burned completely compound carbon hydrogen oxygen carbon dioxide water mass moles empirical molecular formula deduce", comb_f, NULL, .calc = combustion,
        .note = "All the C goes into CO\xe5\xd2, all the H into H\xe5\xd2O (2 in each).|The oxygen in the compound is what is left of its mass.|Only C, H and O. Anything else: Empirical Formula with the masses."),
    SCI_FORM("Empirical Formula", "empirical formula molecular percentage composition mass water crystallisation hydrated anhydrous salt hydrate heated constant x simplest ratio percentage mass composition", emp_f, NULL, .calc = empirical, .grid = &emp_g,
        .note = "One element in a row, with its % or its mass.|One % may be empty: the rest up to 100.|Water of crystallisation: two rows, the salt and H\xe5\xd2O, with their masses."),
    SCI_FORM("Molecular Formula", "molecular formula empirical mr mass spectrum peak m z molecular ion electrospray", molec_f, NULL, .calc = molecular),
    SCI_FORM("n or M in a Formula", "value x number n in formula from mr hydrated anhydrous water crystallisation salt alkane alkene alcohol cnh2n homologous series identify metal unknown group deduce ester chain", nin_f, NULL, .calc = number_in,
        .note = "Rest of it: the formula without the unknown part: Na\xe5\xd2" "CO\xe5\xd3 for Na\xe5\xd2" "CO\xe5\xd3.nH\xe5\xd2O, (NO\xe5\xd3)\xe5\xd2 for M(NO\xe5\xd3)\xe5\xd2.|CH\xe5\xd3(CH\xe5\xd2)n in a triester: the rest has the three CH\xe5\xd3, and Number of (CH\xe5\xd2)n is 3."),
    SCI_FORM("Mr from a Formula", "mr relative molecular formula mass percentage by mass element percentage mass relative formula mass", mr_f, NULL, .calc = mr_only,
        .note = "ALPHA types letters; small letters come by themselves (NaOH).|UP or DOWN changes the letter before the cursor: Co or CO.|Water of crystallisation: CuSO\xe5\xd4.5H\xe5\xd2O with the point."),
    SCI_FORM("Overall Yield", "overall yield several steps stages two stage synthesis percentage multi step route", steps_f, steps_e, .note = "Each step's yield is a part of the one before: multiply them."),
    SCI_FORM("Mole Fraction", "mole fraction mixture gases partial pressure gas dissolved solvent minimum amount total moles", mf_f, NULL, .calc = mole_fraction, .grid = &mf_g,
        .note = "One substance in a row: its moles, or its mass and Mr (or formula).|A mixture in the ratio of an equation: its numbers as the moles.|One mole fraction is known: A, with its row empty. The others' ratio goes in B, C and D (N\xe5\xd2 1, H\xe5\xd2 3).|Mole fraction=moles" "/total moles."),
    SCI_FORM("Atom Economy", "atom economy percentage desired product waste sustainable", atom_f, NULL, .calc = atom_economy),
    SCI_FORM("Balance an Equation", "balance balanced balancing equation ionic half redox chemical symbol half equation redox equation", no_f, NULL, .calc = balance, .grid = &bal_g,
        .note = "One formula in a row. OK on Side changes it to Product.|A charge: ^ then 2- (SO\xe5\xd4\xe5\xc2\xe5\xcc is SO4^2-).|An electron: E by itself."),
    SCI_FORM("% Uncertainty", "percentage uncertainty error apparatus balance thermometer burette pipette reading total", sci_unc_f, sci_unc_e, .calc = sci_uncertain, .note = "Readings: 2 for a difference (a titre, a temperature change, a mass by difference), 1 for one reading or a total uncertainty.|An uncertainty and its value in the same unit.|Two pieces of apparatus: fill in the 2nd, the percentages are added.|Result: the uncertainty in what was worked out from it."),
};
static sci_form_t const atomic[] = {
    SCI_FORM("Relative Atomic Mass", "relative atomic mass isotope isotopes isotopic abundance ar mass spectrum percentage", iso_f, NULL, .calc = isotopes, .grid = &iso_g,
        .note = "A mass or an abundance can be the unknown when Ar is given.|Percentages: two abundances can be unknown with Ar.|One in %, the others in a ratio: Percentages, and the ratio in its own column."),
    SCI_FORM("Time of Flight", "time flight tof mass spectrometer kinetic energy ion tube detector speed velocity ke", tof_f, tof_e, .note = "KE=mv" S2 "/2 with m in kg, v=d/t.|Mass of one ion=Mr/1000/L."),
    SCI_FORM("Protons and Electrons", "protons neutrons electrons number particles ion atomic mass fundamental atomic number", ions_f, NULL, .calc = particles),
    SCI_FORM("Precise Mr", "precise mr high resolution mass spectrometry molecular formula", pre_f, NULL, .calc = precise, .note = "Finds every formula of C, H, N and O with this Mr.|Use the precise Ar the question gives."),
};
static sci_form_t const energ[] = {
    SCI_FORM("Calorimetry q=mc" S_DELTA "T", "calorimetry enthalpy change combustion neutralisation solution heat temperature rise q mc specific capacity calorimeter bomb energy released vaporisation boiling boil melting melt heater electrical power kw time supplied spirit burner molar heat change temperature change", cal_f, cal_e, .calc = calorimetry,
        .note = "Heat gained by the water or solution: + when it warms up.|" S_DELTA "H=-q/n: warming is exothermic, " S_DELTA "H negative.|Boiling or melting, by a heater: What is heated, The substance. " S_DELTA "H=+q/n, heat=power" S_X "time.|Moles that reacted: of the one not in excess.|Neutralisation is for 1 mol of water formed: H\xe5\xd2SO\xe5\xd4 makes 2."),
    SCI_FORM("Hess: Formation Data", "hess law enthalpy change formation cycle reaction standard heat enthalpies formation heat reaction", hess_f, NULL, .calc = cycle, .grid = &hess_g, .arg = 0, .note = "One substance in a row, OK on Side changes it.|An element's enthalpy of formation is 0.|Leave one value empty to find it, with " S_DELTA "H filled in."),
    SCI_FORM("Hess: Combustion Data", "hess law enthalpy change combustion cycle reaction", hess_f, NULL, .calc = cycle, .grid = &hess_g, .arg = 1, .note = "One substance in a row, OK on Side changes it.|CO\xe5\xd2, H\xe5\xd2O and O\xe5\xd2 are 0.|Leave one value empty to find it, with " S_DELTA "H filled in."),
    SCI_FORM("Hess: Same Products", "hess law enthalpy change solution dissolving dissolve cycle anhydrous hydrated salt hydration water indirectly acid carbonate", hess_f, NULL, .calc = cycle, .grid = &hess_g, .arg = 4,
        .note = "When both sides turn into the same thing: two salts that dissolve, two solids that react with acid.|MgCl2 to MgCl2.4H2O: Reactant 1 and its enthalpy of solution, Product 1 and its own.|Leave one value empty to find it, with " S_DELTA "H filled in."),
    SCI_FORM("Bond Enthalpies", "bond enthalpy enthalpies mean energy energies broken made breaking reaction atomisation vaporisation atoms cycle bond energy", bond_f, NULL, .calc = cycle, .grid = &bond_g, .arg = 2, .note = "One kind of bond in a row: how many, and its enthalpy.|Broken: in the reactants. Made: in the products.|Atomisation (6 C atoms: 6 and its value) or vaporisation of a reactant takes heat in: put it with Broken. A product that condenses: with Made.|Another step of the cycle: its " S_DELTA "H the way the arrow goes, + or -.|Leave one value empty to find it, with " S_DELTA "H filled in."),
    SCI_FORM("Stability of Benzene", "benzene hydrogenation stability cyclohexene delocalisation enthalpy kekule stable", benz_f, benz_e, .calc = benzene,
        .note = "Expected: as if it had separate double bonds, 3" S_X " cyclohexene.|The difference is what delocalisation makes it more stable by."),
    SCI_FORM("Born-Haber Cycle", "born haber lattice enthalpy bond dissociation electron affinity ionisation energy atomisation formation cycle second electron affinity", bh_f, bh_e, .calc = ionic, .arg = 0,
        .note = "MgCl\xe5\xd2: 1 metal ion, 2 non-metal ions.|Atomisation is for 1 mol of atoms made. The bond dissociation (bond enthalpy) of Cl2 or O2 makes 2: it has its own row.|1st electron affinities are negative."),
    SCI_FORM("Enthalpy of Solution", "enthalpy solution dissolving hydration lattice dissociation dissolves ions cycle", soln_f, soln_e, .calc = ionic, .arg = 1, .note = "The - ion's hydration is for one ion: CaBr\xe5\xd2 has 2."),
    SCI_FORM("Entropy Change", "entropy change absolute s standard entropy", entr_f, NULL, .calc = cycle, .grid = &hess_g, .arg = 3, .note = "One substance in a row, OK on Side changes it."),
    SCI_FORM("Gibbs Free Energy", "gibbs free energy change g feasible feasibility temperature entropy enthalpy spontaneous minimum temperature temperature at which feasible", gibbs_f, gibbs_e, .calc = gibbs, .note = S_DELTA "G=" S_DELTA "H-T" S_DELTA "S.|Feasible when " S_DELTA "G is 0 or less."),
    SCI_FORM("Gibbs from a Table", "gibbs free energy change enthalpy formation entropy data table feasible", gt_f, NULL, .calc = gibbs_table, .grid = &gt_g, .note = "One substance in a row with its " S_DELTA "fH and S.|OK on Side changes it."),
    SCI_FORM(S_DELTA "G Against T Graph", "gibbs free energy graph gradient intercept temperature entropy enthalpy", gline_f, gline_e, .note = S_DELTA "G=" S_DELTA "H-T" S_DELTA "S is y=c+mx: the gradient is -" S_DELTA "S, the intercept at T=0 is " S_DELTA "H."),
};
static sci_form_t const kinet[] = {
    SCI_FORM("Rate Equation", "rate constant equation new concentration k order units reaction initial units k", rate_f, NULL, .calc = rate_eq, .note = "rate=k[A]\xe5\xc1[B]\xe5\xc2: set each order first.|The rate changes and one concentration does: call it A, with the one before.|The unit of k comes with the answer."),
    SCI_FORM("Orders from Rates", "order orders reaction initial rate rates experiment table deduce constant k initial rate method order respect", no_f, NULL, .calc = orders, .grid = &ord_g, .note = "One experiment in a row. Leave a column empty if it is not there.|One value may be empty in a row: it is found."),
    SCI_FORM("Rate from a Graph", "initial rate reaction gradient tangent graph concentration time zero order curve rate from graph", grad_f, grad_e, .calc = gradient, .note = "Two points far apart on the tangent or the straight line."),
    SCI_FORM("Arrhenius Equation", "arrhenius equation activation energy ea constant k rate temperature pre exponential factor ln", arr_f, arr_e, .note = "A has the unit of k: change it with LEFT and RIGHT."),
    SCI_FORM("Arrhenius: Two k", "arrhenius activation energy ea two temperatures rate constants", arr2_f, arr2_e, .calc = arr_two),
    SCI_FORM("ln k Graph: Gradient", "arrhenius ln k gradient graph activation energy intercept", lnk_f, lnk_e, .note = "ln k=-Ea/R" S_X "1/T+ln A: gradient -Ea/R, intercept ln A.|1/T in K\xe5\xcc\xe5\xc1."),
    SCI_FORM("ln k Graph: Data", "arrhenius ln k table plot graph activation energy", lnt_f, NULL, .calc = ln_table, .grid = &lnt_g, .graph = ln_graph),
};
static sci_form_t const equil[] = {
    SCI_FORM("Kc", "kc equilibrium homogeneous constant concentration amount moles mixture units start initial terms x change", kc_f, NULL, .calc = equilibrium, .grid = &eq_g, .arg = 0,
        .note = "Number: the one in front in the equation; empty is 1.|Start and one equilibrium amount: the others are found.|A product with no start counts as 0.|A reactant's start empty: found from what was made of a product (its start 0).|Leave out water or a solid that is not in Kc."),
    SCI_FORM("Kp", "kp equilibrium constant partial pressure mole fraction total pressure gas units start initial terms x", kp_f, NULL, .calc = equilibrium, .grid = &eq_g, .arg = 1,
        .note = "Number: the one in front in the equation; empty is 1.|Start and one equilibrium amount: the others are found.|p=mole fraction" S_X "total pressure."),
    SCI_FORM("K of Another Equation", "kc kp equilibrium constant reverse reversed halved equation new reverse equation reversed reaction", krel_f, NULL, .calc = k_related, .note = "Halved equation: 0.5.|Its unit: kPa\xe5\xcc\xe5\xc2 is kPa to the power -2."),
};
static sci_form_t const acids[] = {
    SCI_FORM("pH and " H_, "ph hydrogen ion concentration convert oh hydroxide", ph_f, ph_e),
    SCI_FORM("pH of a Strong Acid", "ph strong acid hydrochloric sulfuric nitric diprotic concentration dilute", strong_f, strong_e, .calc = strong_ph, .arg = 0),
    SCI_FORM("pH of a Strong Base", "ph strong base alkali sodium hydroxide kw oh barium strontium", base_f, base_e, .calc = strong_ph, .arg = 1, .note = "Kw is 1.00" S_X "10\xe5\xcc\xe5\xc1\xe5\xc4 at 25 \x9c" "C: type the question's own if it gives one."),
    SCI_FORM("Kw of Pure Water", "kw ionic product water neutral ph temperature", water_f, water_e, .calc = pure_water, .note = "In pure water " H_ "=" OH_ "."),
    SCI_FORM("Weak Acid: Ka, pH", "weak acid ka pka ph dissociation constant ethanoic propanoic concentration dilute", weak_f, weak_e, .calc = weak, .note = "Half-equivalence of a titration: pH=pKa."),
    SCI_FORM("Buffer", "buffer solution ph weak acid salt sodium ethanoate added potassium hydroxide acidic", buf_f, buf_e, .calc = buffer,
        .note = "OH\xe5\xcc added turns HA into A\xe5\xcc; H\xe5\xcb added turns A\xe5\xcc into HA.|A buffer made from the acid and NaOH: leave the salt empty.|To find a mass of salt: fill in the pH and Mr of salt."),
    SCI_FORM("Strong Acid + Base", "ph mixture mixing strong acid base alkali excess neutralisation added", mix_f, NULL, .calc = mixture),
    SCI_FORM("Titration Curve", "titration ph curve end point equivalence indicator half graph weak strong", curve_f, NULL, .calc = curve, .graph = curve_graph),
};
static sci_form_t const redox[] = {
    SCI_FORM("Cell EMF", "emf cell electrode potential standard ecell electrochemical voltage half cell potential", emf_f, emf_e, .calc = emf, .note = "EMF=E(right)-E(left). The more positive electrode is reduced."),
    SCI_FORM("Cell from Half-Cells", "cell representation notation conventional half cells emf electrode potentials reacts reduced oxidised oxidising reducing agent feasible equation overall species fuel", no_f, NULL, .calc = cell_from, .grid = &hc_g,
        .note = "One half-equation in a row, without the electrons, H\xe5\xcb and H\xe5\xd2O (they are added, as in acid): Fe^3+ and Fe^2+, or Cr2O7^2- and Cr^3+.|The more positive E goes on the right and is reduced.|A phase boundary is |, the salt bridge ||. Pt where there is no metal."),
    SCI_FORM("Oxidation State", "oxidation state number states redox complex ions ligand ammonia cyanide transition metal", ox_f, NULL, .calc = oxidation, .note = "Complexes: Cr(NH3)6^3+. NH\xe5\xd3, H\xe5\xd2O and CO count 0, Cl and CN -1.|A charge: ^ then 2- (Cr\xe5\xd2O\xe5\xd7\xe5\xc2\xe5\xcc is Cr2O7^2-)."),
};
static sci_form_t const analys[] = {
    SCI_FORM("Colour: " S_DELTA "E=hf", "colour light absorbed wavelength frequency energy planck transition d electrons excited visible", colour_f, colour_e),
    SCI_FORM("Conc. from Absorbance", "colorimeter colorimetry absorbance calibration curve line graph concentration coloured colour", absb_f, absb_e, .calc = absorbance, .note = "Two points far apart on the calibration line, 0 and 0 if it goes through the origin."),
    SCI_FORM("Rf Value", "rf chromatography tlc retention solvent front spot thin layer", sci_rf_f, sci_rf_e, .calc = sci_rf),
    { .name = "Infrared Table", .keys = "infrared ir spectrum spectroscopy wavenumber absorption bond data", .page = ir_p },
    { .name = "Proton NMR Table", .keys = "nmr proton hydrogen chemical shift spectrum data ppm", .page = h1_p },
    { .name = "Carbon-13 NMR Table", .keys = "nmr carbon 13c chemical shift spectrum data ppm", .page = c13_p },
};
static sci_group_t const groups[] = {
    SCI_GROUP("Amount of Substance", amount), SCI_GROUP("Atomic Structure", atomic), SCI_GROUP("Energetics", energ), SCI_GROUP("Kinetics", kinet),
    SCI_GROUP("Equilibria", equil), SCI_GROUP("Acids and Bases", acids), SCI_GROUP("Redox and Cells", redox), SCI_GROUP("Analysis", analys),
};
/* a conical flask, half full */
sci_subject_t const sci_chem = { "Chemistry", groups, N_(groups),
    { 0x03fe00, 0x03fe00, 0x018c00, 0x018c00, 0x018c00, 0x018c00, 0x030600, 0x060300, 0x0c0180, 0x1800c0, 0x300060, 0x300060, 0x600030, 0x600030, 0x7ffff0, 0x3fffe0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x07ff00, 0x0fff80, 0x0fff80, 0x1fffc0, 0x1fffc0, 0, 0 } };
