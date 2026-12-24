/* CG100+: chemical formulae for the science forms (sci.h): reading them, Mr with AQA's relative atomic masses
   (the periodic table of the 7405 Data Booklet, 1 decimal place). */
#include "sci.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* symbol, Ar x 10 */
static struct { char s[3]; uint16_t a; } const el[] = {
    { "", 0 }, { "H", 10 }, { "He", 40 }, { "Li", 69 }, { "Be", 90 }, { "B", 108 }, { "C", 120 }, { "N", 140 }, { "O", 160 }, { "F", 190 },
    { "Ne", 202 }, { "Na", 230 }, { "Mg", 243 }, { "Al", 270 }, { "Si", 281 }, { "P", 310 }, { "S", 321 }, { "Cl", 355 }, { "Ar", 399 },
    { "K", 391 }, { "Ca", 401 }, { "Sc", 450 }, { "Ti", 479 }, { "V", 509 }, { "Cr", 520 }, { "Mn", 549 }, { "Fe", 558 }, { "Co", 589 },
    { "Ni", 587 }, { "Cu", 635 }, { "Zn", 654 }, { "Ga", 697 }, { "Ge", 726 }, { "As", 749 }, { "Se", 790 }, { "Br", 799 }, { "Kr", 838 },
    { "Rb", 855 }, { "Sr", 876 }, { "Y", 889 }, { "Zr", 912 }, { "Nb", 929 }, { "Mo", 960 }, { "Tc", 970 }, { "Ru", 1011 }, { "Rh", 1029 },
    { "Pd", 1064 }, { "Ag", 1079 }, { "Cd", 1124 }, { "In", 1148 }, { "Sn", 1187 }, { "Sb", 1218 }, { "Te", 1276 }, { "I", 1269 },
    { "Xe", 1313 }, { "Cs", 1329 }, { "Ba", 1373 }, { "La", 1389 }, { "Ce", 1401 }, { "Pr", 1409 }, { "Nd", 1442 }, { "Pm", 1450 },
    { "Sm", 1504 }, { "Eu", 1520 }, { "Gd", 1573 }, { "Tb", 1589 }, { "Dy", 1625 }, { "Ho", 1649 }, { "Er", 1673 }, { "Tm", 1689 },
    { "Yb", 1730 }, { "Lu", 1750 }, { "Hf", 1785 }, { "Ta", 1809 }, { "W", 1838 }, { "Re", 1862 }, { "Os", 1902 }, { "Ir", 1922 },
    { "Pt", 1951 }, { "Au", 1970 }, { "Hg", 2006 }, { "Tl", 2044 }, { "Pb", 2072 }, { "Bi", 2090 }, { "Po", 2090 }, { "At", 2100 },
    { "Rn", 2220 }, { "Fr", 2230 }, { "Ra", 2260 }, { "Ac", 2270 }, { "Th", 2320 }, { "Pa", 2310 }, { "U", 2380 }, { "Np", 2370 },
    { "Pu", 2440 }, { "Am", 2430 },
};
#define NEL (int)(sizeof el / sizeof *el)
double sci_ar(int z) { return z > 0 && z < NEL ? el[z].a / 10.0 : NAN; }
char const *sci_el(int z) { return z > 0 && z < NEL ? el[z].s : ""; }

static int find_el(char const *s, int n)
{
    for(int z = 1; z < NEL; z++) if((int)strlen(el[z].s) == n && !memcmp(el[z].s, s, n)) return z;
    return 0;
}
static bool up(char c) { return c >= 'A' && c <= 'Z'; }
static bool low(char c) { return c >= 'a' && c <= 'z'; }
static bool dig(char c) { return c >= '0' && c <= '9'; }

static bool add_el(sci_mol_t *m, int z, double n)
{
    for(int i = 0; i < m->nel; i++) if(m->z[i] == z) { m->n[i] += n; return true; }
    if(m->nel == SCI_MAXEL) return false;
    m->z[m->nel] = (uint8_t)z;
    m->n[m->nel++] = n;
    return true;
}
/* a count, 1 when none is written; 0 or 5 digits: not one */
static bool count_of(char const **s, int *n)
{
    int v = 0, d = 0;
    while(dig(**s) && d < 5) { v = 10 * v + *(*s)++ - '0'; d++; }
    *n = d ? v : 1;
    return *n > 0 && d < 5;
}
static bool group(char const **s, sci_mol_t *m, double k, int depth)
{
    bool any = false;
    while(1) {
        char c = **s;
        if(up(c)) {
            int l = low((*s)[1]) ? 2 : 1, z = find_el(*s, l), n;
            if(!z) return false;
            *s += l;
            if(!count_of(s, &n) || !add_el(m, z, n * k)) return false;
            any = true;
        }
        else if((c == '(' || c == '[') && depth < 4) {
            char close = c == '(' ? ')' : ']';
            char const *p = *s + 1;         /* the number after the bracket first */
            int d = 1, n;
            while(*p && d) { if(*p == c) d++; if(*p == close) d--; p++; }
            if(d || !count_of(&p, &n)) return false;
            (*s)++;
            if(!group(s, m, k * n, depth + 1) || **s != close) return false;
            *s = p;
            any = true;
        }
        else return any;
    }
}
bool sci_formula(char const *s, sci_mol_t *m)
{
    memset(m, 0, sizeof *m);
    if(!strcmp(s, "e") || !strcmp(s, "e^-")) { m->charge = -1; return true; }        /* an electron */
    int n = 1;
    if(!group(&s, m, 1, 0)) return false;
    while(*s == '.') {                      /* .5H2O */
        s++;
        if(!count_of(&s, &n) || !group(&s, m, n, 0)) return false;
    }
    if(*s == '^') {
        s++;
        if(!count_of(&s, &n) || (*s != '+' && *s != '-')) return false;
        m->charge = *s++ == '+' ? n : -n;
    }
    return !*s;
}
double sci_mr(sci_mol_t const *m)
{
    double t = 0;
    for(int i = 0; i < m->nel; i++) t += m->n[i] * el[m->z[i]].a;
    return t / 10;
}
void sci_mr_sum(sci_mol_t const *m, char *out, int size)
{
    int o = 0;
    out[0] = 0;
    for(int i = 0; i < m->nel && o < size - 20; i++) {
        if(m->n[i] == 1) o += snprintf(out + o, size - o, "%s%.1f", i ? "+" : "", el[m->z[i]].a / 10.0);
        else o += snprintf(out + o, size - o, "%s%.0f\xa9%.1f", i ? "+" : "", m->n[i], el[m->z[i]].a / 10.0);
    }
}

/* the small numbers below the line are \xe5\xd0.., above \xe5\xc0.. */
void sci_pretty(char const *s, char *out, int size)
{
    int o = 0;
    char last = 0;
    bool sup = false;
    for(; *s && o < size - 3; s++) {
        if(*s == '^') { sup = true; continue; }
        if(sup && (dig(*s) || *s == '+' || *s == '-')) {
            out[o++] = '\xe5';
            out[o++] = (char)(*s == '+' ? 0xcb : *s == '-' ? 0xcc : 0xc0 + *s - '0');
        }
        else if(dig(*s) && (up(last) || low(last) || last == ')' || last == ']' || (uint8_t)last == 0xd0)) {
            out[o++] = '\xe5';
            out[o++] = (char)(0xd0 + *s - '0');
            last = '\xd0';
            continue;
        }
        else out[o++] = *s;
        last = *s;
    }
    out[o] = 0;
}

/* The keys have capitals only: the letter c after s[0..n) is a small one when the two make an element and the
   second could not be one by itself (Na, Cl), or in the pairs a student nearly always means (Cu, Si, Ni, Pb,
   Sn...). CO, NO, SC(N) stay two elements: UP or DOWN changes the last letter (Co). A lone E is an electron. */
char sci_auto_case(char const *s, int n, char c)
{
    static char const usual[] = "Cu Si Ni Pb Sn Bi In Nb Sb Yb Ac Pu ";
    if(c < 'A' || c > 'Z') return c;
    char p = n > 0 ? s[n - 1] : 0, two[4] = { p, (char)(c + 32), ' ', 0 };
    if(up(p)) {
        if(find_el(two, 2) && (!find_el(&c, 1) || !find_el(&p, 1) || strstr(usual, two))) return (char)(c + 32);
        return c;
    }
    if(c == 'E' && (!n || p == '+')) return 'e';
    return c;
}
