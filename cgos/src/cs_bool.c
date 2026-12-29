/* CG100+: Computer Science > Boolean Algebra (AQA 7517, 4.6.4 and 4.6.5; cs.h).

   An expression is bytes, operators first: ! x, & n x.., | n x.., ^ x y, 0, 1, and a, b, c... for the names in the order they
   came. Simplify looks for the way to the shortest one through the laws a student may name, one law a line, best first. Every
   line it writes has the same truth table as the question (checked before it is kept): a law applied wrongly cannot come out. */
#include "cs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)
#define EMAX 120                /* bytes of an expression */
#define VARS 6

static char names[VARS][4];
static int nvars;

//--- Reading and writing ------------------------------------------------------------------------------

static char const *ps, *why;
static uint8_t *pe;
static int pn;
static bool put1(int b) { if(pn >= EMAX - 2) { why = "The expression is too long"; return false; } pe[pn++] = (uint8_t)b; return true; }
static bool p_or(void);
static void skip_sp(void) { while(*ps == ' ') ps++; }
static bool p_atom(void)
{
    skip_sp();
    char c = *ps;
    if(c == '-') { ps++; return put1('!') && p_atom(); }
    if(c == '(') {
        ps++;
        if(!p_or()) return false;
        skip_sp();
        if(*ps == ')') ps++;
        else if(*ps) { why = "A bracket is not closed"; return false; }      /* (missing at the end is fine) */
        return true;
    }
    if(c == '0' || c == '1') { ps++; return put1(c); }
    if(c >= 'A' && c <= 'Z') {
        char n[4] = { c, 0, 0, 0 };
        ps++;
        if(*ps >= '0' && *ps <= '9') n[1] = *ps++;                          /* X0, X1 */
        int i = 0;
        while(i < nvars && strcmp(names[i], n)) i++;
        if(i == nvars) {
            if(nvars == VARS) { why = "At most 6 different letters"; return false; }
            strcpy(names[nvars++], n);
        }
        return put1('a' + i);
    }
    why = !c ? "Something is missing at the end" : c == ')' ? "A bracket has nothing in it" : "Two signs next to each other";
    return false;
}
/* a level: its parts joined; the operator and count go in front when there are two or more */
static bool p_level(int op)
{
    int at = pn, n = 1;
    if(!(op == '|' ? p_level('^') : op == '^' ? p_level('&') : p_atom())) return false;
    while(1) {
        skip_sp();
        char c = *ps;
        if(op == '|') { if(c != '+') break; ps++; }
        else if(op == '^') { if(c != '/') break; ps++; }
        else { if(c == '*' || c == '.') ps++; else if(!(c == '(' || c == '-' || c == '0' || c == '1' || (c >= 'A' && c <= 'Z'))) break; }
        if(pn >= EMAX - 4) { why = "The expression is too long"; return false; }
        if(op == '^') { memmove(pe + at + 1, pe + at, pn - at); pe[at] = '^'; pn++; }
        else if(n == 1) { memmove(pe + at + 2, pe + at, pn - at); pe[at] = (uint8_t)op; pn += 2; }
        n++;
        if(op != '^') pe[at + 1] = (uint8_t)n;
        if(!(op == '|' ? p_level('^') : op == '^' ? p_level('&') : p_atom())) return false;
    }
    return true;
}
static bool p_or(void) { return p_level('|'); }

static int len(uint8_t const *e)
{
    switch(*e) {
    case '!': return 1 + len(e + 1);
    case '^': { int a = 1 + len(e + 1); return a + len(e + a); }
    case '&': case '|': { int k = 2; for(int i = 0; i < e[1]; i++) k += len(e + k); return k; }
    }
    return 1;
}
/* brackets inside brackets of the same operator opened, an operator with one part left dropped; out may not be in */
static int flat(uint8_t const *e, uint8_t *o)
{
    if(*e == '!') { o[0] = '!'; return 1 + flat(e + 1, o + 1); }
    if(*e == '^') { o[0] = '^'; int k = 1 + flat(e + 1, o + 1); return k + flat(e + 1 + len(e + 1), o + k); }
    if(*e != '&' && *e != '|') { o[0] = *e; return 1; }
    int k = 2, n = 0;
    uint8_t const *c = e + 2;
    for(int i = 0; i < e[1]; i++, c += len(c)) {
        int m = flat(c, o + k);
        if(o[k] == *e) { n += o[k + 1]; memmove(o + k, o + k + 2, m - 2); k += m - 2; }
        else { n++; k += m; }
    }
    if(n == 1) { memmove(o, o + 2, k - 2); return k - 2; }
    if(!n) { o[0] = *e == '&' ? '1' : '0'; return 1; }
    o[0] = *e; o[1] = (uint8_t)n;
    return k;
}

static bool read(char const *s, uint8_t *e, int *n)
{
    static uint8_t raw[EMAX + 8];
    ps = s; pe = raw; pn = 0; why = NULL;
    skip_sp();
    if(!*ps) return cs_err("Type the expression", "+ is OR, \xa9 is AND, - is NOT, \xb9 is XOR");
    if(!p_or() || (skip_sp(), *ps)) return cs_err(why ? why : "There is a bracket too many", "+ is OR, \xa9 is AND, - is NOT, \xb9 is XOR");
    *n = flat(raw, e);
    return true;
}

static char *so;
static int sn, smax;
static void ss(char const *s) { while(*s && sn < smax - 1) so[sn++] = *s++; so[sn] = 0; }
static int show(uint8_t const *e, int outer)            /* outer: 0 none, 1 in an AND, 2 in a XOR */
{
    int k = 1;
    switch(*e) {
    case '!': ss(CS_BAR); k += show(e + 1, 0); ss(CS_END); return k;
    case '^':
        if(outer) ss("(");
        k += show(e + 1, 2); ss(CS_XOR); k += show(e + k, 2);
        if(outer) ss(")");
        return k;
    case '&': case '|': {
        int n = e[1];
        bool par = outer && *e == '|';
        k = 2;
        if(par) ss("(");
        for(int i = 0; i < n; i++) { if(i) ss(*e == '&' ? CS_DOT : "+"); k += show(e + k, *e == '&'); }
        if(par) ss(")");
        return k; }
    case '0': ss("0"); return 1;
    case '1': ss("1"); return 1;
    }
    ss(names[*e - 'a']);
    return 1;
}
static char *text_of(uint8_t const *e, char *out, int size) { so = out; sn = 0; smax = size; out[0] = 0; show(e, 0); return out; }

/* the row of the form: what is typed, NOT as a bar over what follows it. The bar of a bracket stays open until it is closed */
static char const *bshow(char const *s, char *out, int *n, int size, bool one)
{
    while(*s) {
        char const *was = s;
        if(*n > size - 6) return s + strlen(s);
        if(*s == '-') {
            ss(CS_BAR);
            s++;
            while(*s == ' ') s++;
            if(*s == '(') {
                s = bshow(s + 1, out, n, size, false);
                if(*s == ')') s++;
            }
            else if(*s) s = bshow(s, out, n, size, true);
            else ss(" ");
            ss(CS_END);
        }
        else if(*s == '(') {
            ss("(");
            s = bshow(s + 1, out, n, size, false);
            if(*s == ')') { ss(")"); s++; }
        }
        else if(*s == ')') return s;
        else {
            char t[2] = { *s, 0 };
            ss(*s == '*' || *s == '.' ? CS_DOT : *s == '/' ? CS_XOR : t);
            s++;
            if(was[0] >= 'A' && was[0] <= 'Z' && *s >= '0' && *s <= '9') { t[0] = *s++; ss(t); }
        }
        if(one) return s;
    }
    return s;
}
void cs_bool_show(char const *typed, char *out, int size)
{
    so = out; sn = 0; smax = size; out[0] = 0;
    while(*typed) {
        typed = bshow(typed, out, &sn, size, false);
        if(*typed == ')') { ss(")"); typed++; }
    }
}

//--- What an expression is worth ----------------------------------------------------------------------

/* its output for every row of the truth table: bit r for the row r, the first name the highest bit of r */
static uint64_t vmask(int v)
{
    int rows = 1 << nvars, b = nvars - 1 - v;
    uint64_t m = 0;
    for(int r = 0; r < rows; r++) if(r >> b & 1) m |= 1ull << r;
    return m;
}
static uint64_t full(void) { return nvars == 6 ? ~0ull : (1ull << (1 << nvars)) - 1; }
static uint64_t vm[VARS];
static uint8_t const *vp;
static uint64_t val1(void)
{
    uint8_t c = *vp++;
    if(c == '!') return ~val1();
    if(c == '^') { uint64_t a = val1(); return a ^ val1(); }
    if(c == '&' || c == '|') {
        int n = *vp++;
        uint64_t v = c == '&' ? ~0ull : 0;
        while(n--) { uint64_t a = val1(); v = c == '&' ? v & a : v | a; }
        return v;
    }
    return c == '0' ? 0 : c == '1' ? ~0ull : vm[c - 'a'];
}
static uint64_t values(uint8_t const *e)
{
    for(int i = 0; i < nvars; i++) vm[i] = vmask(i);
    vp = e;
    return val1() & full();
}
/* the same for A + B and B + A */
static uint32_t mix(uint32_t h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ h >> 15; }
static uint32_t hash(uint8_t const *e)
{
    if(*e == '!') return mix(hash(e + 1) + 0x51ed27u);
    if(*e == '^') return mix(mix(hash(e + 1)) + mix(hash(e + 1 + len(e + 1))) + 0x7f4a7c15u);
    if(*e == '&' || *e == '|') {
        uint32_t h = *e == '&' ? 0x9e3779b9u : 0x85ebca6bu;
        uint8_t const *c = e + 2;
        for(int i = 0; i < e[1]; i++, c += len(c)) h += mix(hash(c));
        return mix(h);
    }
    return mix(*e * 0x01000193u);
}
static bool same(uint8_t const *a, uint8_t const *b) { return hash(a) == hash(b); }
static bool opposite(uint8_t const *a, uint8_t const *b) { return (*a == '!' && same(a + 1, b)) || (*b == '!' && same(b + 1, a)); }
static int literals(uint8_t const *e)
{
    int n = 0, k = len(e);
    for(int i = 0; i < k; i++) { if(e[i] == '&' || e[i] == '|') i++; else if(e[i] >= 'a' && e[i] < 'a' + VARS) n++; }
    return n;
}
static int cost(uint8_t const *e)
{
    int n = 0, k = len(e);
    for(int i = 0; i < k; i++) {
        if(e[i] == '&' || e[i] == '|') { i++; n += 1; }
        else if(e[i] == '!') n += 2;
        else if(e[i] == '^') n += 3;
        else if(e[i] == '0' || e[i] == '1') n += 3;
        else n += 6;
    }
    return n;
}

//--- Simplify: the search -----------------------------------------------------------------------------

typedef struct { uint32_t at, h; int16_t from; uint8_t n, depth, rule, done; uint16_t cost; } node_t;
#define NODES 2600
#define BYTES 110000
static node_t *nd;
static uint8_t *bytes;
static int nn, nb, cur;
static uint64_t want;

enum { R_NOTNOT, R_NOT0, R_NOT1, R_DEM_AND, R_DEM_OR, R_AND0, R_AND1, R_ANDSAME, R_ANDNOT, R_ABS_AND, R_EXPAND,
       R_OR1, R_OR0, R_ORSAME, R_ORNOT, R_ABS_OR, R_FACTOR, R_DISTR, R_XOR, R_NXOR };
static char const *const rule_name[] = {
    "Double NOT: the two bars cancel", CS_BAR "0" CS_END " = 1", CS_BAR "1" CS_END " = 0",
    "De Morgan: break the bar, AND becomes OR", "De Morgan: break the bar, OR becomes AND",
    "X" CS_DOT "0 = 0", "X" CS_DOT "1 = X", "X" CS_DOT "X = X", "X" CS_DOT CS_BAR "X" CS_END " = 0", "Absorption: X" CS_DOT "(X+Y) = X", "Expand the brackets",
    "X+1 = 1", "X+0 = X", "X+X = X", "X+" CS_BAR "X" CS_END " = 1", "Absorption: X+X" CS_DOT "Y = X", "Take out what both have (distributive law)",
    "Distributive law: X+Y" CS_DOT "Z = (X+Y)" CS_DOT "(X+Z)",
    "XOR: X" CS_XOR "Y = X" CS_DOT CS_BAR "Y" CS_END "+" CS_BAR "X" CS_END CS_DOT "Y", "NOT XOR: both the same, X" CS_DOT "Y+" CS_BAR "X" CS_END CS_DOT CS_BAR "Y" CS_END };

static void keep(uint8_t const *e, int n, int rule)
{
    uint32_t h = hash(e);
    if(nn >= NODES || nb + n > BYTES || values(e) != want) return;
    for(int i = 0; i < nn; i++) if(nd[i].h == h) {
        /* a shorter way to one that has not been looked at yet */
        if(!nd[i].done && cur >= 0 && nd[cur].depth + 1 < nd[i].depth) { nd[i].from = (int16_t)cur; nd[i].depth = nd[cur].depth + 1; nd[i].rule = (uint8_t)rule; memcpy(bytes + nd[i].at, e, nd[i].n == n ? n : 0); }
        return;
    }
    memcpy(bytes + nb, e, n);
    nd[nn++] = (node_t){ (uint32_t)nb, h, (int16_t)cur, (uint8_t)n, cur < 0 ? 0 : nd[cur].depth + 1, (uint8_t)rule, 0, (uint16_t)cost(e) };
    nb += n;
}

static uint8_t const *whole;
static int whole_n;
static uint8_t rp[2 * EMAX];            /* what goes in the place of the part looked at */
static int rn;
static void r0(void) { rn = 0; }
static void r1(int b) { if(rn < (int)sizeof rp) rp[rn++] = (uint8_t)b; }
static void rs(uint8_t const *e) { int n = len(e); if(rn + n <= (int)sizeof rp) { memcpy(rp + rn, e, n); rn += n; } }
static void done(int at, int rule)
{
    static uint8_t t[4 * EMAX], f[4 * EMAX];
    int old = len(whole + at), n = whole_n - old + rn;
    if(n > EMAX - 4 || rn >= (int)sizeof rp) return;
    memcpy(t, whole, at);
    memcpy(t + at, rp, rn);
    memcpy(t + at + rn, whole + at + old, whole_n - at - old);
    n = flat(t, f);
    if(n <= EMAX - 4) keep(f, n, rule);
}
/* op with the parts c[0..n) but i and j, and room for more after them */
static void rest(int op, uint8_t const **c, int n, int i, int j, int more)
{
    r0(); r1(op); r1(n - (i >= 0) - (j >= 0) + more);
    for(int k = 0; k < n; k++) if(k != i && k != j) rs(c[k]);
}

static void moves(int at)
{
    uint8_t const *e = whole + at;
    int op = *e;
    if(op == '!') {
        uint8_t const *x = e + 1;
        if(*x == '!') { r0(); rs(x + 1); done(at, R_NOTNOT); }
        if(*x == '0') { r0(); r1('1'); done(at, R_NOT0); }
        if(*x == '1') { r0(); r1('0'); done(at, R_NOT1); }
        if(*x == '&' || *x == '|') {
            r0(); r1(*x == '&' ? '|' : '&'); r1(x[1]);
            uint8_t const *c = x + 2;
            for(int i = 0; i < x[1]; i++, c += len(c)) { r1('!'); rs(c); }
            done(at, *x == '&' ? R_DEM_AND : R_DEM_OR);
        }
        if(*x == '^') {
            uint8_t const *a = x + 1, *b = a + len(a);
            r0(); r1('|'); r1(2); r1('&'); r1(2); rs(a); rs(b); r1('&'); r1(2); r1('!'); rs(a); r1('!'); rs(b);
            done(at, R_NXOR);
        }
        moves(at + 1);
        return;
    }
    if(op == '^') {
        uint8_t const *a = e + 1, *b = a + len(a);
        r0(); r1('|'); r1(2); r1('&'); r1(2); rs(a); r1('!'); rs(b); r1('&'); r1(2); r1('!'); rs(a); rs(b);
        done(at, R_XOR);
        moves(at + 1);
        moves(at + 1 + len(a));
        return;
    }
    if(op != '&' && op != '|') return;
    uint8_t const *c[24];
    int n = e[1], k = 2;
    if(n > 24) return;
    for(int i = 0; i < n; i++) { c[i] = e + k; k += len(e + k); }
    bool and = op == '&';
    int in = and ? '|' : '&';                           /* the operator inside */
    for(int i = 0; i < n; i++) {
        if(*c[i] == (and ? '0' : '1')) { r0(); r1(*c[i]); done(at, and ? R_AND0 : R_OR1); }
        if(*c[i] == (and ? '1' : '0')) { rest(op, c, n, i, -1, 0); done(at, and ? R_AND1 : R_OR0); }
        for(int j = 0; j < n; j++) {
            if(j == i) continue;
            if(i < j && same(c[i], c[j])) { rest(op, c, n, j, -1, 0); done(at, and ? R_ANDSAME : R_ORSAME); }
            if(i < j && opposite(c[i], c[j])) {                                     /* X and NOT X, where they stood */
                r0(); r1(op); r1(n - 1);
                for(int q = 0; q < n; q++) if(q != j) { if(q == i) r1(and ? '0' : '1'); else rs(c[q]); }
                done(at, and ? R_ANDNOT : R_ORNOT);
            }
            if(*c[j] != in) continue;
            /* c[j] is a bracket of the other operator: is c[i] one of its parts, or all of c[i]'s parts among them? */
            uint8_t const *d = c[j] + 2;
            bool has = false, anti = false;
            for(int q = 0; q < c[j][1]; q++, d += len(d)) { has |= same(d, c[i]); anti |= opposite(d, c[i]); }
            if(!has && *c[i] == in && c[i][1] < c[j][1]) {
                has = true;
                uint8_t const *p = c[i] + 2;
                for(int a = 0; a < c[i][1]; a++, p += len(p)) {
                    bool f = false;
                    d = c[j] + 2;
                    for(int q = 0; q < c[j][1]; q++, d += len(d)) f |= same(d, p);
                    has &= f;
                }
            }
            if(has) { rest(op, c, n, j, -1, 0); done(at, and ? R_ABS_AND : R_ABS_OR); }
            if(!and && anti) {                          /* X + (NOT X).Y = (X + NOT X).(X + Y) */
                r0(); r1('|'); r1(n - 1);
                for(int q = 0; q < n; q++) {
                    if(q == i) continue;
                    if(q != j) { rs(c[q]); continue; }
                    r1('&'); r1(2);
                    d = c[j] + 2;
                    for(int a = 0; a < c[j][1]; a++, d += len(d)) if(opposite(d, c[i])) { r1('|'); r1(2); rs(c[i]); rs(d); break; }
                    r1('|'); r1(2); rs(c[i]); r1('&'); r1(c[j][1] - 1);
                    bool cut = false;
                    d = c[j] + 2;
                    for(int a = 0; a < c[j][1]; a++, d += len(d)) { if(!cut && opposite(d, c[i])) { cut = true; continue; } rs(d); }
                }
                done(at, R_DISTR);
            }
            if(and && (i < j || *c[i] != '|')) {        /* c[i] times the bracket */
                r0(); r1('&'); r1(n - 1);
                for(int q = 0; q < n; q++) {
                    if(q == (i < j ? j : i)) continue;
                    if(q != (i < j ? i : j)) { rs(c[q]); continue; }
                    uint8_t const *u = *c[i] == '|' ? c[i] + 2 : c[i];
                    int un = *c[i] == '|' ? c[i][1] : 1;
                    r1('|'); r1(un * c[j][1]);
                    for(int a = 0; a < un; a++, u += len(u)) {
                        d = c[j] + 2;
                        for(int b = 0; b < c[j][1]; b++, d += len(d)) { r1('&'); r1(2); rs(u); rs(d); }
                    }
                }
                done(at, R_EXPAND);
            }
            if(!and && i < j && *c[i] == '&') {         /* what both terms have, taken out */
                uint32_t fi = 0, fj = 0;
                uint8_t const *p = c[i] + 2;
                for(int a = 0; a < c[i][1]; a++, p += len(p)) {
                    d = c[j] + 2;
                    for(int q = 0; q < c[j][1]; q++, d += len(d)) if(!(fj >> q & 1) && same(d, p)) { fi |= 1u << a; fj |= 1u << q; break; }
                }
                int f = __builtin_popcount(fi);
                if(f && f < c[i][1] && f < c[j][1]) {
                    r0(); r1('|'); r1(n - 1);
                    for(int q = 0; q < n; q++) {
                        if(q == j) continue;
                        if(q != i) { rs(c[q]); continue; }
                        r1('&'); r1(f + 1);
                        p = c[i] + 2;
                        for(int a = 0; a < c[i][1]; a++, p += len(p)) if(fi >> a & 1) rs(p);
                        r1('|'); r1(2);
                        r1('&'); r1(c[i][1] - f);
                        p = c[i] + 2;
                        for(int a = 0; a < c[i][1]; a++, p += len(p)) if(!(fi >> a & 1)) rs(p);
                        r1('&'); r1(c[j][1] - f);
                        d = c[j] + 2;
                        for(int a = 0; a < c[j][1]; a++, d += len(d)) if(!(fj >> a & 1)) rs(d);
                    }
                    done(at, R_FACTOR);
                }
            }
        }
    }
    for(int i = 0; i < n; i++) moves((int)(c[i] - whole));
}

/* the shortest sum of products, from the truth table: the fewest terms that cover every 1 */
static int nprime;
static struct { uint8_t care, bits; uint64_t rows; } prime[80];
static uint64_t best_cover;
static int best_lits, best_terms;
static void cover(uint64_t left, uint64_t used, int from, int terms, int lits)
{
    if(!left) { if(terms < best_terms || (terms == best_terms && lits < best_lits)) { best_terms = terms; best_lits = lits; best_cover = used; } return; }
    if(terms + 1 > best_terms) return;
    (void)from;
    int r = __builtin_ctzll(left);
    for(int i = 0; i < nprime; i++) if(prime[i].rows >> r & 1) cover(left & ~prime[i].rows, used | 1ull << i, 0, terms + 1, lits + __builtin_popcount(prime[i].care));
}
static int shortest(uint64_t v, uint8_t *e)             /* its literals; e: written there. -1: too many letters */
{
    if(!v) { e[0] = '0'; e[1] = 0; return 0; }
    if(v == full()) { e[0] = '1'; e[1] = 0; return 0; }
    if(nvars > 4) return -1;
    int all = (1 << nvars) - 1;
    nprime = 0;
    for(int size = 0; size <= nvars; size++)            /* few letters first: a longer one inside a shorter is no prime */
        for(int care = 0; care <= all; care++) {
            if(__builtin_popcount(care) != size) continue;
            for(int b = care; ; b = (b - 1) & care) {
                uint64_t rows = 0;
                for(int r = 0; r <= all; r++) if((r & care) == b) rows |= 1ull << r;
                bool in = !(rows & ~v);
                for(int i = 0; i < nprime && in; i++) if(!(rows & ~prime[i].rows)) in = false;
                if(in && nprime < 64) { prime[nprime].care = (uint8_t)care; prime[nprime].bits = (uint8_t)b; prime[nprime++].rows = rows; }
                if(!b) break;
            }
        }
    best_terms = 99; best_lits = 999; best_cover = 0;
    cover(v, 0, 0, 0, 0);
    static uint8_t raw[EMAX];
    int k = 2;
    raw[0] = '|'; raw[1] = (uint8_t)best_terms;
    for(int i = 0; i < nprime; i++) {
        if(!(best_cover >> i & 1)) continue;
        raw[k++] = '&'; raw[k++] = (uint8_t)__builtin_popcount(prime[i].care);
        for(int x = 0; x < nvars; x++) if(prime[i].care >> (nvars - 1 - x) & 1) { if(!(prime[i].bits >> (nvars - 1 - x) & 1)) raw[k++] = '!'; raw[k++] = (uint8_t)('a' + x); }
    }
    flat(raw, e);
    return best_lits;
}

static bool is_xor(uint8_t const *e)                    /* X.(NOT Y) + (NOT X).Y or its opposite, of letters */
{
    if(*e != '|' || e[1] != 2 || literals(e) != 4 || nvars < 2) return false;
    uint64_t v = values(e);
    for(int i = 0; i < nvars; i++) for(int j = i + 1; j < nvars; j++) {
        uint64_t x = (vmask(i) ^ vmask(j)) & full();
        if(v == x) { cs_note("This is %s" CS_XOR "%s", names[i], names[j]); return true; }
        if(v == (~x & full())) { cs_note("This is " CS_BAR "%s" CS_XOR "%s" CS_END ": 1 when they are the same", names[i], names[j]); return true; }
    }
    return false;
}

/* the steps from e to the shortest found, written out (head: before the answer) */
static bool simplify(uint8_t const *e, int n, bool answer_too)
{
    nd = cs_mem(NODES * (int)sizeof *nd);
    bytes = nd ? cs_mem(BYTES) : NULL;
    if(!bytes) return false;
    nn = nb = 0;
    cur = -1;
    want = values(e);
    keep(e, n, 0);
    int needs = 0;                                      /* letters it depends on: no expression has fewer */
    for(int i = 0; i < nvars; i++) {
        uint64_t m = vmask(i);
        int s = 1 << (nvars - 1 - i);
        if(((want & m) >> s) != (want & ~m & full())) needs++;
    }
    static uint8_t in[EMAX], sh[EMAX];
    int bestn = 0;
    for(int looked = 0; looked < 700; looked++) {
        int b = -1;
        long bf = 1 << 30;
        for(int i = 0; i < nn; i++) if(!nd[i].done) {
            long f = nd[i].cost * 2L + nd[i].depth * 5;
            if(f < bf) { bf = f; b = i; }
        }
        if(b < 0) break;
        nd[b].done = 1;
        if(nd[b].cost < nd[bestn].cost) bestn = b;
        cur = b;
        memcpy(in, bytes + nd[b].at, nd[b].n);
        whole = in; whole_n = nd[b].n;
        /* as short as can be: a letter each, and no bar that could go */
        bool plain = !memchr(in, '^', whole_n) && (whole_n == 1 || (!memchr(in, '0', whole_n) && !memchr(in, '1', whole_n)));
        for(int i = 1; i < whole_n; i++) if(in[i] == '!' && in[i - 1] == '!') plain = false;
        if(literals(in) == needs && plain) { bestn = b; break; }
        moves(0);
    }
    static int16_t path[64];
    int np = 0;
    for(int i = bestn; i >= 0 && np < 64; i = nd[i].from) path[np++] = (int16_t)i;
    static char t[600];
    uint8_t const *end = bytes + nd[bestn].at;
    int shl = shortest(want, sh);
    bool worse = shl >= 0 && shl < literals(end);
    if(worse) { end = sh; path[0] = path[np - 1]; np = 1; }      /* (the laws did not get there: the question, then the shortest) */
    if(answer_too) { cs_answer("%s%s", text_of(end, t, sizeof t), np == 1 && !worse ? "  (nothing to simplify)" : ""); cs_working(); }
    for(int i = np - 1; i >= 0; i--) {
        node_t *x = &nd[path[i]];
        if(i < np - 1) cs_note("%s", rule_name[x->rule]);
        cs_say("%s%s", i < np - 1 ? "= " : "  ", text_of(bytes + x->at, t, sizeof t));
    }
    if(worse) { cs_note("The shortest with the same truth table:"); cs_say("= %s", text_of(end, t, sizeof t)); }
    is_xor(end);
    return true;
}

//--- The tools ----------------------------------------------------------------------------------------

static cs_field_t const f_simp[] = { { "Q=", CF_BOOL, NULL, "" } };
static bool run_simp(void)
{
    static uint8_t e[EMAX];
    int n;
    nvars = 0;
    if(!read(cs_txt(0), e, &n)) return false;
    return simplify(e, n, true);
}

/* every part of e that is not a letter, the inner ones first; the whole last */
static uint8_t const *part[16];
static int nparts;
static void parts(uint8_t const *e)
{
    if(*e == '!') parts(e + 1);
    else if(*e == '^') { parts(e + 1); parts(e + 1 + len(e + 1)); }
    else if(*e == '&' || *e == '|') { uint8_t const *c = e + 2; for(int i = 0; i < e[1]; i++, c += len(c)) parts(c); }
    else return;
    for(int i = 0; i < nparts; i++) if(same(part[i], e)) return;
    if(nparts < 16) part[nparts++] = e;
}
static void sort_names(void)                            /* the table's columns in order of the alphabet: before the reading */
{
    for(int i = 0; i < nvars; i++) for(int j = i + 1; j < nvars; j++) if(strcmp(names[i], names[j]) > 0) {
        char t[4]; strcpy(t, names[i]); strcpy(names[i], names[j]); strcpy(names[j], t);
    }
}
static bool read_sorted(char const *a, char const *b, uint8_t *e, uint8_t *g)
{
    int n;
    nvars = 0;
    if(!read(a, e, &n) || (b && !read(b, g, &n))) return false;
    sort_names();
    if(!read(a, e, &n) || (b && !read(b, g, &n))) return false;
    if(nvars > 5) return cs_err("At most 5 different letters", "in a table");
    return true;
}
static void table(uint8_t const **col, int nc, char const *last)
{
    static char t[300];
    int rows = 1 << nvars;
    static uint64_t v[16];
    cs_tab(nvars + nc);
    for(int i = 0; i < nvars; i++) cs_cell("%s", names[i]);
    for(int c = 0; c < nc; c++) { v[c] = values(col[c]); if(last && c == nc - 1) cs_cell("%s", last); else cs_cell("%s", text_of(col[c], t, sizeof t)); }
    for(int r = 0; r < rows; r++) {
        for(int i = 0; i < nvars; i++) cs_cell("%d", r >> (nvars - 1 - i) & 1);
        for(int c = 0; c < nc; c++) cs_cell("%d", (int)(v[c] >> r & 1));
    }
    cs_tab_end();
}
static cs_field_t const f_table[] = { { "Q=", CF_BOOL, NULL, "" }, { "Columns", CF_CHOICE, "Each Part, then Q|Only Q", "0" } };
static bool run_table(void)
{
    static uint8_t e[EMAX];
    static char t[600];
    if(!read_sorted(cs_txt(0), NULL, e, NULL)) return false;
    nparts = 0;
    parts(e);
    if(!nparts) part[nparts++] = e;
    if(!cs_opt(1) && nparts > 1) table(part, nparts, NULL);
    else table(&part[nparts - 1], 1, "Q");
    cs_say("Q = %s", text_of(e, t, sizeof t));
    if(!cs_opt(1) && nparts > 1) {                       /* the same parts are the gates of the circuit */
        cs_note("As a circuit: a gate for each column, in this order, the last one goes to Q");
        for(int i = 0; i < nparts; i++) {
            uint8_t const *p = part[i], *c = p + (*p == '&' || *p == '|' ? 2 : 1);
            int n = *p == '!' ? 1 : *p == '^' ? 2 : p[1], k = 0;
            char l[200] = "", one[80];
            for(int j = 0; j < n; j++, c += len(c)) CS_APP(l, k, "%s%s", j ? ", " : "", text_of(c, one, sizeof one));
            cs_say("%d. %s: %s", i + 1, *p == '!' ? "NOT" : *p == '&' ? "AND" : *p == '|' ? "OR" : "XOR", l);
        }
        bool nand = false;
        for(int i = 0; i < nparts; i++) nand |= part[i][0] == '!' && (part[i][1] == '&' || part[i][1] == '|');
        if(nand) cs_note("AND or OR, then NOT on it: one NAND or NOR gate does both");
    }
    uint64_t v = values(e);
    if(v == full()) cs_note("Always 1");
    if(!v) cs_note("Always 0");
    return true;
}

static cs_field_t const f_same[] = { { "1:", CF_BOOL, NULL, "" }, { "2:", CF_BOOL, NULL, "" } };
static bool run_same(void)
{
    static uint8_t e[EMAX], g[EMAX];
    static char t[600];
    if(!cs_txt(1)[0]) return cs_err("Type both expressions", NULL);
    if(!read_sorted(cs_txt(0), cs_txt(1), e, g)) return false;
    uint64_t a = values(e), b = values(g);
    cs_answer(a == b ? "Yes: they are equal" : "No: they are not equal");
    if(a != b) {
        int r = __builtin_ctzll(a ^ b);
        char w[60] = "";
        int k = 0;
        for(int i = 0; i < nvars; i++) CS_APP(w, k, "%s%s=%d", i ? ", " : "", names[i], r >> (nvars - 1 - i) & 1);
        cs_say("With %s: 1 is %d, 2 is %d", w, (int)(a >> r & 1), (int)(b >> r & 1));
    }
    cs_say("1: %s", text_of(e, t, sizeof t));
    cs_say("2: %s", text_of(g, t, sizeof t));
    nparts = 0;
    part[0] = e; part[1] = g;
    static char const *const hd[2] = { "1", "2" };
    cs_tab(nvars + 2);
    for(int i = 0; i < nvars; i++) cs_cell("%s", names[i]);
    for(int i = 0; i < 2; i++) cs_cell("%s", hd[i]);
    for(int r = 0; r < 1 << nvars; r++) {
        for(int i = 0; i < nvars; i++) cs_cell("%d", r >> (nvars - 1 - i) & 1);
        cs_cell("%d", (int)(a >> r & 1));
        cs_cell("%d", (int)(b >> r & 1));
    }
    cs_tab_end();
    cs_note(a == b ? "The last two columns are the same in every row" : "The last two columns differ");
    return true;
}

static cs_field_t const f_from[] = { { "Inputs", CF_CHOICE, "A, B|A, B, C|A, B, C, D", "1" }, { "Q Column=", CF_TEXT, NULL, "" } };
static bool run_from(void)
{
    static uint8_t raw[EMAX * 3], e[EMAX * 3];
    static char t[900];
    nvars = cs_opt(0) + 2;
    for(int i = 0; i < nvars; i++) { names[i][0] = (char)('A' + i); names[i][1] = 0; }
    int rows = 1 << nvars, k = 0;
    uint64_t v = 0;
    for(char const *p = cs_txt(1); *p; p++) {
        if(*p != '0' && *p != '1') return cs_err("Q: 0s and 1s,", "the output of each row from the top");
        if(k < rows && *p == '1') v |= 1ull << k;
        k++;
    }
    char need[40];
    snprintf(need, sizeof need, "%d rows: %d digits, not %d", rows, rows, k);
    if(k != rows) return cs_err("Q: one digit for each row", need);
    if(!v || v == full()) { cs_answer(v ? "Q = 1" : "Q = 0"); cs_say("Every row gives %d", v ? 1 : 0); return true; }
    int ones = __builtin_popcountll(v), n = 2;
    raw[0] = '|'; raw[1] = (uint8_t)ones;
    static uint8_t sh[EMAX];
    shortest(v, sh);
    cs_answer("Q = %s", text_of(sh, t, sizeof t));
    cs_working();
    cs_note("Each row with Q = 1 gives a term: the letter if it is 1, with a bar if it is 0");
    cs_tab(nvars + 2);
    for(int i = 0; i < nvars; i++) cs_cell("%s", names[i]);
    cs_cell("Q"); cs_cell("Term");
    for(int r = 0; r < rows; r++) {
        int from = n;
        bool on = v >> r & 1;
        if(on) { raw[n++] = '&'; raw[n++] = (uint8_t)nvars; }
        for(int i = 0; i < nvars; i++) {
            int b = r >> (nvars - 1 - i) & 1;
            cs_cell("%d", b);
            if(on) { if(!b) raw[n++] = '!'; raw[n++] = (uint8_t)('a' + i); }
        }
        cs_cell("%d", on);
        cs_cell("%s", on ? text_of(raw + from, t, sizeof t) : "");
    }
    cs_tab_end();
    n = flat(raw, e);
    cs_say("Q = %s", text_of(e, t, sizeof t));
    if(n > EMAX - 8) { cs_say("= %s", text_of(sh, t, sizeof t)); return true; }
    cs_note("Simplified:");
    return simplify(e, n, false);
}

#define KEYS_HINT "\xa9 AND  + OR  - NOT  \xb9 XOR"
static cs_tool_t const tools[] = {
    { "Simplify", "Simplify", "boolean algebra expression simplify de morgan laws identities absorption logic", N_(f_simp), f_simp, run_simp, NULL, NULL, "-(-A*-B)+A*B", NULL, NULL, NULL, KEYS_HINT },
    { "Truth Table", "Truth Table", "boolean logic gate gates circuit truth table and or not xor nand nor", N_(f_table), f_table, run_table, NULL, NULL, "A*-B+C;0", NULL, NULL, NULL, KEYS_HINT },
    { "Are They Equal?", "Are They Equal?", "boolean equivalent equivalence logic circuits expressions same prove", N_(f_same), f_same, run_same, NULL, NULL, "-(A+B);-A*-B", NULL, NULL, NULL, KEYS_HINT },
    { "Expression from a Table", "From a Truth Table", "boolean expression from truth table sum of products karnaugh", N_(f_from), f_from, run_from, NULL, NULL, "1;00010111", .list = "From a Truth Table" },
};
cs_topic_t const cs_boolean = { "Boolean Algebra", N_(tools), tools };
CS_KEEP(cs_boolean);
