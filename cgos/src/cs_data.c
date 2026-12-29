/* CG100+: Computer Science > Data Structures (AQA 7517, 4.2; cs.h): hash tables, vectors, sets. */
#include "cs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)
typedef char item_t[20];

//--- Hash tables --------------------------------------------------------------------------------------

static cs_field_t const f_hash[] = { { "Keys:", CF_WORD, NULL, "" }, { "Table Size=", CF_NUM, NULL, "10" }, { "Hash", CF_CHOICE, "Key MOD Size|ASCII Codes Added, MOD Size", "0" },
    { "Collision", CF_CHOICE, "Next Free Place|A List at Each Place", "0" }, { "Find=", CF_WORD, NULL, "" } };
static bool hash_of(char const *k, int how, int size, int *h, char *how_text, int ts)
{
    int n = 0;
    long x;
    if(!how) {
        if(!cs_int(k, &x) || x < 0) return cs_err("Keys: whole numbers", "or choose ASCII Codes for words");
        *h = (int)(x % size);
        snprintf(how_text, ts, "%ld MOD %d = %d", x, size, *h);
        return true;
    }
    char t[160] = "";
    x = 0;
    for(char const *p = k; *p; p++) { x += (unsigned char)*p; CS_APP(t, n, "%s%d", n ? "+" : "", (unsigned char)*p); }
    *h = (int)(x % size);
    snprintf(how_text, ts, "%s=%ld, MOD %d = %d", t, x, size, *h);
    return true;
}
static bool run_hash(void)
{
    item_t *k = cs_mem(25 * (int)sizeof *k);
    if(!k) return false;
    int n = cs_list(cs_txt(0), k, 24), h, coll = 0;
    long size;
    if(n < 1) return cs_err(n ? "Keys: at most 24" : "Type the keys", "with commas: 27,18,29");
    if(!cs_int(cs_txt(1), &size) || size < 1 || size > 50) return cs_err("Table Size: 1 to 50", NULL);
    bool chain = cs_opt(3);
    if(!chain && n > size) return cs_err("More keys than places", "in the table");
    int at[50], where[24];
    memset(at, -1, sizeof at);
    char w[200], t[220];
    cs_working();
    for(int i = 0; i < n; i++) {
        if(!k[i][0]) return cs_err("A key is empty:", "two commas together");
        if(!hash_of(k[i], cs_opt(2), (int)size, &h, w, sizeof w)) return false;
        cs_say("%s: %s", k[i], w);
        if(chain) {
            bool full = false;
            for(int j = 0; j < i; j++) full |= where[j] == h;
            where[i] = h;
            if(full) { coll++; cs_note("collision: added to the list at %d", h); }
            continue;
        }
        int p = h, tries = 0;
        while(at[p] >= 0) { p = (p + 1) % (int)size; tries++; }
        at[p] = i;
        where[i] = p;
        if(tries) { coll++; cs_note("collision: %d is full, the next free place is %d", h, p); }
    }
    cs_tab(2);
    cs_cell("Place"); cs_cell(chain ? "Keys" : "Key");
    for(int p = 0; p < size; p++) {
        int m = 0;
        t[0] = 0;
        for(int i = 0; i < n; i++) if(where[i] == p) CS_APP(t, m, "%s%s", m ? " " CS_ARROW " " : "", k[i]);
        cs_cell("%d", p); cs_cell("%s", t[0] ? t : " ");
    }
    cs_tab_end();
    char load[16];
    snprintf(load, sizeof load, "%.3g", (double)n / size);
    cs_answer("%d collision%s, load factor %s", coll, coll == 1 ? "" : "s", load);
    cs_say("Load factor = keys \xb9 places = %d \xb9 %ld = %s", n, size, load);
    if(cs_txt(4)[0]) {
        item_t f[2];
        if(cs_list(cs_txt(4), f, 2) != 1) return cs_err("Find: one key", NULL);
        if(!hash_of(f[0], cs_opt(2), (int)size, &h, w, sizeof w)) return false;
        cs_note("Find %s:", f[0]);
        cs_say("%s", w);
        bool got = false;
        if(chain) { for(int i = 0; i < n; i++) if(where[i] == h && !got) { got = !strcmp(k[i], f[0]); cs_say("look at %s%s", k[i], got ? ": found" : ""); } }
        else for(int p = h, c = 0; c < size && at[p] >= 0 && !got; p = (p + 1) % (int)size, c++) { got = !strcmp(k[at[p]], f[0]); cs_say("place %d holds %s%s", p, k[at[p]], got ? ": found" : ""); }
        if(!got) cs_say(chain ? "The list ends: it is not there" : "An empty place, or all looked at: it is not there");
    }
    cs_note("When the table gets full: rehash. Make a larger table, a new hash function, and put every key in again");
    return true;
}

//--- Vectors ------------------------------------------------------------------------------------------

#define DIM 8
static bool num(char const *s, double *v)
{
    char *e;
    bool digit = false;
    for(char const *p = s; *p; p++) { if(*p >= '0' && *p <= '9') digit = true; else if(!strchr("-./", *p)) return false; }
    if(!digit) return false;
    *v = strtod(s, &e);
    if(*e == '/') { char *f; double d = strtod(e + 1, &f); if(*f || d == 0) return false; *v /= d; return true; }
    return !*e;
}
static char const *nt(double v)
{
    static char t[6][24];
    static int k;
    k = (k + 1) % 6;
    if(fabs(v) < 5e-13) v = 0;
    cs_num(t[k], sizeof t[0], v);
    return t[k];
}
static cs_field_t const f_vec[] = { { "u=", CF_WORD, NULL, "" }, { "v=", CF_WORD, NULL, "" }, { "Scalar=", CF_WORD, NULL, "" }, { "Combine: a=", CF_WORD, NULL, "" }, { "b=", CF_WORD, NULL, "" } };
static bool vec(int i, double *v, int *n)
{
    item_t it[DIM];
    *n = cs_list(cs_txt(i), it, DIM);
    if(*n < 1) return cs_err(i ? "v: its parts with commas" : "u: its parts with commas", "e.g. 3,-1,2 (at most 8)");
    for(int k = 0; k < *n; k++) if(!num(it[k], &v[k])) return cs_err(i ? "v: numbers with commas" : "u: numbers with commas", NULL);
    return true;
}
static void vsay(char const *lab, double const *v, int n)
{
    char t[200];
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < n; i++) CS_APP(t, k, "%s%s", i ? ", " : "", nt(v[i]));
    cs_say("%s = [%s]", lab, t);
}
static bool run_vec(void)
{
    double u[DIM], v[DIM], r[DIM] = { 0 }, s = 0, uu = 0, vv = 0, a, b;
    int n, m;
    if(!vec(0, u, &n) || !vec(1, v, &m)) return false;
    if(n != m) return cs_err("u and v need", "the same number of parts");
    char t[300] = "", q[60];
    int k = 0;
    for(int i = 0; i < n; i++) { s += u[i] * v[i]; uu += u[i] * u[i]; vv += v[i] * v[i]; CS_APP(t, k, "%s%s\xa9%s", i ? " + " : "", nt(u[i]), nt(v[i])); }
    cs_answer("u" CS_DOT "v = %s", nt(s));
    cs_working();
    cs_say("u" CS_DOT "v = %s = %s", t, nt(s));
    for(int i = 0; i < n; i++) r[i] = u[i] + v[i];
    vsay("u + v", r, n);
    for(int i = 0; i < n; i++) r[i] = u[i] - v[i];
    vsay("u - v", r, n);
    if(cs_txt(2)[0]) {
        if(!num(cs_txt(2), &a)) return cs_err("Scalar: one number", NULL);
        for(int i = 0; i < n; i++) r[i] = a * u[i];
        snprintf(q, sizeof q, "%s u", nt(a));
        vsay(q, r, n);
    }
    if(cs_txt(3)[0] || cs_txt(4)[0]) {
        bool ha = num(cs_txt(3), &a), hb = num(cs_txt(4), &b);
        if((!ha && cs_txt(3)[0]) || (!hb && cs_txt(4)[0])) return cs_err("a and b: numbers", "(a + b = 1)");
        if(!ha) a = 1 - b;
        if(!hb) b = 1 - a;
        for(int i = 0; i < n; i++) r[i] = a * u[i] + b * v[i];
        snprintf(q, sizeof q, "%s u + %s v", nt(a), nt(b));
        vsay(q, r, n);
        bool cx = a >= 0 && b >= 0 && fabs(a + b - 1) < 1e-9;
        cs_say("a + b = %s, %s: %s", nt(a + b), a >= 0 && b >= 0 ? "both 0 or more" : "one is negative", cx ? "a convex combination" : "not a convex combination");
        if(cx) cs_note("It is a point on the line between u and v");
    }
    if(uu > 0 && vv > 0) {
        double c = s / sqrt(uu) / sqrt(vv);
        if(c > 1) c = 1;
        if(c < -1) c = -1;
        cs_say("|u| = %s, |v| = %s", nt(sqrt(uu)), nt(sqrt(vv)));
        cs_say("cos \xce = %s, \xce = %s\x9c", nt(c), nt(acos(c) * 180 / 3.14159265358979324));
        if(fabs(s) < 1e-12) cs_note("u" CS_DOT "v = 0: at right angles");
    }
    cs_note("Adding moves (translates), multiplying by a scalar stretches (scales), the dot product gives the angle and, for bits, parity");
    return true;
}

//--- Sets ---------------------------------------------------------------------------------------------

static cs_field_t const f_set[] = { { "A:", CF_WORD, NULL, "" }, { "B:", CF_WORD, NULL, "" } };
static bool has(item_t *s, int n, char const *x) { for(int i = 0; i < n; i++) if(!strcmp(s[i], x)) return true; return false; }
static int once(item_t *s, int n) { int m = 0; for(int i = 0; i < n; i++) if(!has(s, m, s[i])) { if(m != i) strcpy(s[m], s[i]); m++; } return m; }
static void set_say(char const *lab, item_t *a, int na, item_t *b, int nb, int how)     /* 0 union, 1 intersection, 2 difference */
{
    char t[360];
    int k = 0, c = 0;
    t[0] = 0;
    for(int i = 0; i < na; i++) if(how == 0 || (how == 1) == has(b, nb, a[i])) { CS_APP(t, k, "%s%s", c++ ? ", " : "", a[i]); }
    if(!how) for(int i = 0; i < nb; i++) if(!has(a, na, b[i])) CS_APP(t, k, "%s%s", c++ ? ", " : "", b[i]);
    cs_say("%s = {%s}, %d item%s", lab, t, c, c == 1 ? "" : "s");
}
static bool run_set(void)
{
    item_t a[16], b[16];
    int na = cs_list(cs_txt(0), a, 16), nb = cs_list(cs_txt(1), b, 16);
    if(na < 0 || nb < 0) return cs_err("At most 16 items in a set", "commas between");
    int wa = na;
    na = once(a, na); nb = once(b, nb);
    if(wa != na) cs_note("(A set holds each item once: repeats dropped)");
    int in = 0;
    for(int i = 0; i < na; i++) in += has(b, nb, a[i]);
    set_say("A " CS_CUP " B (union)", a, na, b, nb, 0);
    set_say("A " CS_CAP " B (intersection)", a, na, b, nb, 1);
    set_say("A \\ B (difference)", a, na, b, nb, 2);
    set_say("B \\ A", b, nb, a, na, 2);
    char t[360];
    int k = 0, c = 0;
    t[0] = 0;
    for(int i = 0; i < na; i++) for(int j = 0; j < nb; j++, c++) if(c < 12) CS_APP(t, k, "%s(%s,%s)", c ? ", " : "", a[i], b[j]);
    cs_say("A \xa9 B (Cartesian product) = {%s%s}, %d \xa9 %d = %d pairs", t, c > 12 ? ", ..." : "", na, nb, c);
    if(na == nb && in == na) cs_say("A = B. Each is a subset of the other, not a proper subset");
    else if(in == na) cs_say("A is a proper subset of B: all of A is in B, and B has more");
    else if(in == nb) cs_say("B is a proper subset of A: all of B is in A, and A has more");
    else cs_say("Neither is a subset of the other");
    cs_note("Set comprehension: {x | x " CS_IN " N " CS_AND " x < 5} is {0, 1, 2, 3, 4}. AQA counts 0 as a natural number");
    cs_note("Finite: its items can be counted off 0, 1, 2... to an end. Countably infinite: they can be counted off with no end, as N. The real numbers cannot be counted");
    return true;
}

static cs_tool_t const tools[] = {
    { "Hash Table", "Hash Table", "hashing hash function collision rehash mod dictionary load factor", N_(f_hash), f_hash, run_hash, NULL, NULL, "27,18,29,37,48;10;0;0;37" },
    { "Vectors, Dot Product", "Vectors", "vector addition scalar dot product convex combination computer science", N_(f_vec), f_vec, run_vec, NULL, NULL, "4,2;0,6;2;0.25;0.75", ",|-|.", .list = "Vectors" },
    { "Sets", "Sets", "set union intersection difference subset proper cartesian product cardinality comprehension", N_(f_set), f_set, run_set, NULL, NULL, "1,2,3,4;3,4,5" },
};
cs_topic_t const cs_data = { "Data Structures", N_(tools), tools };
CS_KEEP(cs_data);
