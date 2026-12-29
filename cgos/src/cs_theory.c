/* CG100+: Computer Science > Theory of Computation (AQA 7517, 4.4 and 4.12; cs.h): state machines, Turing machines, regular
   expressions, BNF, and functional programming's map, filter and fold. */
#include "cs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)
typedef char item_t[20];

static bool line_err(int k, char const *what)
{
    static char t[40];
    snprintf(t, sizeof t, "Line %d:", k + 1);
    return cs_err(t, what);
}
static bool in_list(char const *s, item_t *v, int n) { for(int i = 0; i < n; i++) if(!strcmp(v[i], s)) return true; return false; }

//--- Finite state machines ----------------------------------------------------------------------------

static cs_field_t const f_fsm[] = { { "Input:", CF_WORD, NULL, "" }, { "Start State=", CF_WORD, NULL, "S0" }, { "Accepting:", CF_WORD, NULL, "" }, { "", CF_PROG, NULL, "" } };
static bool run_fsm(void)
{
    int n = cs_nlines(), nr = 0, na;
    item_t (*r)[4] = cs_mem((n + 1) * (int)sizeof *r), acc[12], one[5];
    if(!r) return false;
    if(!n) return cs_err("Type the transitions:", "S0,1,S1 is from S0, input 1, to S1");
    bool mealy = false;
    int at_line[CS_LINES];
    for(int k = 0; k < n; k++) {
        if(!cs_line(k)[0]) continue;
        int m = cs_list(cs_line(k), one, 5);
        if(m < 3 || m > 4) return line_err(k, "state,input,next state");
        for(int j = 0; j < m; j++) strcpy(r[nr][j], one[j]);
        if(m == 4) mealy = true;
        for(int j = 0; j < nr; j++) if(!strcmp(r[j][0], r[nr][0]) && !strcmp(r[j][1], r[nr][1])) return line_err(k, "That state and input are there already");
        at_line[nr++] = k;
    }
    (void)at_line;
    if((na = cs_list(cs_txt(2), acc, 12)) < 0) return cs_err("Accepting: at most 12", "states, commas between");
    if(mealy && na) return cs_err("A machine with outputs", "has no accepting states");
    for(int i = 0; i < na; i++) { bool ok = !strcmp(acc[i], cs_txt(1)); for(int j = 0; j < nr; j++) ok |= !strcmp(acc[i], r[j][0]) || !strcmp(acc[i], r[j][2]); if(!ok) return cs_err("Accepting: no transition has", acc[i]); }
    bool known = false;
    for(int j = 0; j < nr; j++) known |= !strcmp(r[j][0], cs_txt(1));
    if(!known) return cs_err("Start State: no transition", "starts there");
    /* the input's symbols: one character each, or with commas between */
    item_t *in = cs_mem(CS_VLEN * (int)sizeof *in);
    if(!in) return false;
    int ni = 0;
    if(strchr(cs_txt(0), ',')) { ni = cs_list(cs_txt(0), in, CS_VLEN); if(ni < 0) return cs_err("Input: too long", NULL); }
    else for(char const *p = cs_txt(0); *p; p++) if(*p != ' ') { in[ni][0] = *p; ni++; }
    char const *s = cs_txt(1);
    char out[200] = "";
    int ok = 0, stuck = -1;
    cs_tab(mealy ? 4 : 3);
    cs_cell("State"); cs_cell("Input"); cs_cell("Next State"); if(mealy) cs_cell("Output");
    for(int i = 0; i < ni && stuck < 0; i++) {
        int t = -1;
        for(int j = 0; j < nr; j++) if(!strcmp(r[j][0], s) && !strcmp(r[j][1], in[i])) t = j;
        cs_cell("%s", s); cs_cell("%s", in[i]);
        if(t < 0) { cs_cell("none"); if(mealy) cs_cell(" "); stuck = i; break; }
        s = r[t][2];
        cs_cell("%s", s);
        if(mealy) { cs_cell("%s", r[t][3]); CS_APP(out, ok, "%s", r[t][3]); }
    }
    if(mealy) { if(stuck < 0) cs_answer("Output: %s", out); }
    else if(na && stuck < 0) cs_answer(in_list(s, acc, na) ? "Accepted: it ends in %s" : "Rejected: it ends in %s", s);
    if(stuck >= 0) cs_answer("Rejected: no way on from %s with %s", s, in[stuck]);
    else if(!mealy && !na) cs_answer("It ends in %s", s);
    if(ni) cs_tab_end();
    else cs_tab(0);
    /* the state transition table: a row for each state, a column for each symbol */
    item_t st[CS_LINES], sy[12];
    int ns = 0, nsy = 0;
    for(int j = 0; j < nr; j++) for(int e = 0; e < 3; e += 2) if(ns < CS_LINES && !in_list(r[j][e], st, ns)) strcpy(st[ns++], r[j][e]);
    for(int j = 0; j < nr; j++) if(nsy < 12 && !in_list(r[j][1], sy, nsy)) strcpy(sy[nsy++], r[j][1]);
    cs_note("State transition table:");
    cs_tab(nsy + 1);
    cs_cell("State");
    for(int j = 0; j < nsy; j++) cs_cell("%s", sy[j]);
    for(int i = 0; i < ns; i++) {
        cs_cell("%s%s", st[i], in_list(st[i], acc, na) ? " (accept)" : "");
        for(int j = 0; j < nsy; j++) {
            int t = -1;
            for(int k = 0; k < nr; k++) if(!strcmp(r[k][0], st[i]) && !strcmp(r[k][1], sy[j])) t = k;
            if(t < 0) cs_cell("-"); else if(mealy) cs_cell("%s/%s", r[t][2], r[t][3]); else cs_cell("%s", r[t][2]);
        }
    }
    cs_tab_end();
    if(!mealy) cs_note("A string is accepted if the machine is in an accepting state (two circles) when the input ends");
    return true;
}

//--- Turing machines ----------------------------------------------------------------------------------

#define TAPE 220
static cs_field_t const f_tm[] = { { "Tape:", CF_WORD, NULL, "" }, { "Start State=", CF_WORD, NULL, "S0" }, { "Head At=", CF_NUM, NULL, "1" }, { "Halts In:", CF_WORD, NULL, "SH" }, { "", CF_PROG, NULL, "" } };
static bool run_tm(void)
{
    int n = cs_nlines(), nr = 0;
    item_t (*r)[5] = cs_mem((n + 1) * (int)sizeof *r), one[6], halt[8];
    char *tape = r ? cs_mem(TAPE) : NULL;
    if(!tape) return false;
    if(!n) return cs_err("Type the rules:", "S0,1,S1,0,R: state,read,next,write,move");
    for(int k = 0; k < n; k++) {
        if(!cs_line(k)[0]) continue;
        if(cs_list(cs_line(k), one, 6) != 5) return line_err(k, "state,read,next state,write,L or R");
        if(strlen(one[1]) != 1 || strlen(one[3]) != 1) return line_err(k, "Read and write one symbol each");
        if(strcmp(one[4], "L") && strcmp(one[4], "R") && strcmp(one[4], "N") && strcmp(one[4], "S")) return line_err(k, "Move is L or R (N: stay)");
        for(int j = 0; j < 5; j++) strcpy(r[nr][j], one[j]);
        for(int j = 0; j < nr; j++) if(!strcmp(r[j][0], r[nr][0]) && !strcmp(r[j][1], r[nr][1])) return line_err(k, "That state and symbol are there already");
        nr++;
    }
    int nh = cs_list(cs_txt(3), halt, 8);
    long hp;
    if(nh < 0) return cs_err("Halts In: at most 8 states", NULL);
    if(!cs_int(cs_txt(2), &hp) || hp < 1 || hp > CS_VLEN) return cs_err("Head At: 1 is the first", "symbol of Tape");
    memset(tape, '_', TAPE);
    int base = TAPE / 2, m = 0, lo, hi, h = base + (int)hp - 1, steps = 0;
    for(char const *p = cs_txt(0); *p; p++) if(*p != ' ') tape[base + m++] = *p;
    lo = base < h ? base : h;
    hi = m && base + m - 1 > h ? base + m - 1 : h;
    char const *s = cs_txt(1), *why = "halt";
    cs_tab(3);
    cs_cell("State"); cs_cell("Tape, head [ ]"); cs_cell("Rule");
    bool stopped = false;
    while(1) {
        char t[TAPE * 2 + 8];
        int k = 0, t0 = -1;
        for(int i = lo; i <= hi; i++) {
            if(i == h) t[k++] = '[';
            t[k++] = tape[i] == '_' ? CS_SPC[0] : tape[i];
            if(i == h) t[k++] = ']';
        }
        t[k] = 0;
        cs_cell("%s", s);
        cs_cell("%.190s", t);
        if(in_list(s, halt, nh)) { cs_cell("halt"); break; }
        for(int j = 0; j < nr; j++) if(!strcmp(r[j][0], s) && r[j][1][0] == tape[h]) t0 = j;
        if(t0 < 0) { cs_cell("none"); why = "none"; break; }
        if(steps == 200 || h <= 1 || h >= TAPE - 2 || hi - lo > 60) { cs_cell("..."); stopped = true; break; }
        steps++;
        cs_cell("write %s, %s", r[t0][3][0] == '_' ? CS_SPC : r[t0][3], r[t0][4][0] == 'L' ? "left" : r[t0][4][0] == 'R' ? "right" : "stay");
        tape[h] = r[t0][3][0];
        if(r[t0][4][0] == 'L') h--; else if(r[t0][4][0] == 'R') h++;
        s = r[t0][2];
        if(h < lo) lo = h;
        if(h > hi) hi = h;
    }
    while(lo < hi && tape[lo] == '_') lo++;
    while(hi > lo && tape[hi] == '_') hi--;
    char f[TAPE];
    int k = 0;
    for(int i = lo; i <= hi; i++) f[k++] = tape[i] == '_' ? CS_SPC[0] : tape[i];
    f[k] = 0;
    if(stopped) cs_answer("Still running after %d steps", steps);
    else { cs_answer("Tape: %s", f); cs_answer("Stops in %s after %d steps", s, steps); }
    cs_tab_end();
    if(!stopped && why[0] == 'n') cs_note("No rule for %s reading %s: the machine stops there", s, tape[h] == '_' ? CS_SPC : (char[2]){ tape[h], 0 });
    cs_note("As a function: \xe6\x43(S0, 1) = (S1, 0, " CS_ARROW ") is the rule S0,1,S1,0,R");
    cs_note("A universal Turing machine reads another machine's rules and its input from the tape: it can compute anything that is computable");
    return true;
}

//--- Regular expressions ------------------------------------------------------------------------------
/* Sets of places in the text, not one try after another: no pattern takes long */

typedef struct { uint8_t op; int8_t a, b; char lo, hi; } rx_t;       /* c a character lo-hi, . any, & then, | or, * + ? */
static rx_t rx[80];
static int nrx;
static char const *rp, *rwhy;
static int rnew(uint8_t op, int a, int b) { if(nrx == N_(rx)) { rwhy = "The pattern is too long"; return 0; } rx[nrx] = (rx_t){ .op = op, .a = (int8_t)a, .b = (int8_t)b }; return nrx++; }
static int r_or(int deep);
static int r_one(int deep)
{
    char c = *rp;
    int e;
    if(c == '(') { rp++; e = r_or(deep + 1); if(*rp != ')') { rwhy = "A bracket is not closed"; return e; } rp++; }
    else if(c == '[') {
        rp++;
        e = -1;
        while(*rp && *rp != ']') {
            int k = rnew('c', 0, 0);
            rx[k].lo = rx[k].hi = *rp++;
            if(*rp == '-' && rp[1] && rp[1] != ']') { rx[k].hi = rp[1]; rp += 2; }
            e = e < 0 ? k : rnew('|', e, k);
        }
        if(*rp != ']' || e < 0) { rwhy = "A ] is missing"; return 0; }
        rp++;
    }
    else if(!c || c == ')' || c == '|') return rnew('e', 0, 0);
    else if(strchr("*+?", c)) { rwhy = "* + ? follow what they repeat"; return 0; }
    else if(c == '.') { rp++; e = rnew('.', 0, 0); }
    else { rp++; e = rnew('c', 0, 0); rx[e].lo = rx[e].hi = c; }
    while(*rp == '*' || *rp == '+' || *rp == '?') e = rnew((uint8_t)*rp++, e, 0);
    return e;
}
static int r_seq(int deep)
{
    int e = r_one(deep);
    while(!rwhy && *rp && *rp != '|' && *rp != ')') e = rnew('&', e, r_one(deep));
    return e;
}
static int r_or(int deep)
{
    if(deep > 12) { rwhy = "Too many brackets"; return 0; }
    int e = r_seq(deep);
    while(!rwhy && *rp == '|') { rp++; e = rnew('|', e, r_seq(deep)); }
    return e;
}
static uint64_t rgo(int e, uint64_t from, char const *t, int n)
{
    rx_t const *x = &rx[e];
    uint64_t r = 0, was;
    switch(x->op) {
    case 'e': return from;
    case 'c': case '.': for(int i = 0; i < n; i++) if(from >> i & 1 && (x->op == '.' || (t[i] >= x->lo && t[i] <= x->hi))) r |= 2ull << i; return r;
    case '&': return rgo(x->b, rgo(x->a, from, t, n), t, n);
    case '|': return rgo(x->a, from, t, n) | rgo(x->b, from, t, n);
    case '?': return from | rgo(x->a, from, t, n);
    case '+': from = rgo(x->a, from, t, n); /* fall through */
    default: do { was = from; from |= rgo(x->a, from, t, n); } while(from != was); return from;
    }
}
static cs_field_t const f_rx[] = { { "Pattern:", CF_WORD, NULL, "" }, { "Strings:", CF_WORD, NULL, "" } };
static bool run_rx(void)
{
    item_t s[16];
    char p[CS_VLEN];
    int k = 0;
    for(char const *c = cs_txt(0); *c; c++) if(*c != ' ') p[k++] = *c;
    p[k] = 0;
    if(!k) return cs_err("Type the pattern", "* 0 or more, + 1 or more, ? 0 or 1, | or");
    nrx = 0; rp = p; rwhy = NULL;
    int e = r_or(0), n;
    if(!rwhy && *rp) rwhy = "There is a ) too many";
    if(rwhy) return cs_err("Pattern:", rwhy);
    if((n = cs_list(cs_txt(1), s, 16)) < 0) return cs_err("Strings: at most 16,", "19 letters each, commas between");
    if(n) {
        cs_tab(2);
        cs_cell("String"); cs_cell("Matches %s", p);
        for(int i = 0; i < n; i++) { int m = (int)strlen(s[i]); cs_cell("%s", s[i]); cs_cell("%s", rgo(e, 1, s[i], m) >> m & 1 ? "Yes" : "No"); }
        cs_tab_end();
    }
    /* the shortest ones: every string of its own characters, by length */
    char a[12];
    int na = 0;
    for(int i = 0; i < nrx; i++) if(rx[i].op == 'c' || rx[i].op == '.') for(int j = 0; j < 2 && na < 6; j++) { char c = rx[i].op == '.' ? 'A' : j ? rx[i].hi : rx[i].lo; if(!memchr(a, c, na)) a[na++] = c; }
    char out[160] = "", t[12];
    int o = 0, found = 0, tries = 0;
    for(int l = 0; l <= 7 && found < 8 && na && tries < 6000; l++) {
        int d[8] = { 0 };
        while(found < 8 && tries++ < 6000) {
            for(int i = 0; i < l; i++) t[i] = a[d[i]];
            t[l] = 0;
            if(rgo(e, 1, t, l) >> l & 1) { found++; CS_APP(out, o, "%s%s", o ? ", " : "", l ? t : "(empty)"); }
            int i = l - 1;
            while(i >= 0 && ++d[i] == na) d[i--] = 0;
            if(i < 0) break;
        }
    }
    cs_say("Shortest that match: %s", out);
    cs_note("* 0 or more of what is before it, + 1 or more, ? 0 or 1, | one side or the other, ( ) a group");
    cs_note("A language is regular if a regular expression, or a finite state machine, describes it");
    return true;
}

//--- BNF ----------------------------------------------------------------------------------------------
/* can[rule][i] has bit j: text i to j is that rule. Filled in again and again until nothing is added, so rules that use
   themselves on the left are fine; when[..] keeps the round, and a derivation only goes to earlier rounds */

#define NR 16
#define BT 24                           /* the longest text */
#define ALTS 28       /* a letter rule has 26 */
typedef struct { char name[16]; char const *def[ALTS]; int n; } rule_t;
static rule_t *ru;
static int nru, tn;
static char bt[BT + 1];
static uint8_t (*when)[BT + 1][BT + 1];
static bool bdone;
/* a part of an alternative: <name> (its number) or characters; the length taken in the definition; stops at | */
static int part(char const *d, int *r, char *lit)
{
    int k = 0;
    if(*d == '<') {
        int n = (int)strcspn(d, ">");
        *r = -1;
        for(int i = 0; i < nru; i++) if((int)strlen(ru[i].name) == n - 1 && !strncmp(ru[i].name, d + 1, n - 1)) *r = i;
        return d[n] ? n + 1 : n;
    }
    *r = -2;
    *lit = *d;
    (void)k;
    return 1;
}
static uint32_t follow(char const *d, uint32_t from, int round)      /* the places the alternative d can end at, from those places */
{
    while(*d && *d != '|' && from) {
        int r;
        char c;
        d += part(d, &r, &c);
        uint32_t to = 0;
        for(int i = 0; i <= tn; i++) {
            if(!(from >> i & 1)) continue;
            if(r == -2) { if(i < tn && bt[i] == c) to |= 2u << i; }
            else for(int j = i; j <= tn; j++) if(when[r][i][j] && when[r][i][j] < round) to |= 1u << j;
        }
        from = to;
    }
    return from;
}
static void derive(int r, int i, int j, int deep)
{
    char t[BT + 1];
    memcpy(t, bt + i, j - i); t[j - i] = 0;
    int w = when[r][i][j];
    for(int a = 0; a < ru[r].n; a++) {
        char const *d = ru[r].def[a];
        if(!(follow(d, 1u << i, w) >> j & 1)) continue;
        char alt[60];
        int n = (int)strcspn(d, "|");
        if(n > 59) n = 59;
        memcpy(alt, d, n); alt[n] = 0;
        char pad[24];
        int k = deep < 10 ? deep * 2 : 20;
        memset(pad, ' ', k); pad[k] = 0;
        cs_say("%s%s is <%s> " CS_ARROW " %s", pad, t[0] ? t : "(empty)", ru[r].name, alt);
        /* its parts, each to the first end from which the rest can finish */
        while(*d && *d != '|') {
            int q;
            char c;
            int len = part(d, &q, &c);
            d += len;
            if(q == -2) { i++; continue; }
            for(int e = i; e <= j; e++) if(when[q][i][e] && when[q][i][e] < w && follow(d, 1u << e, w) >> j & 1) { derive(q, i, e, deep + 1); i = e; break; }
        }
        return;
    }
}
/* the parts of a rule, | between them; A|...|Z is every letter from A to Z */
static bool alts(rule_t *x, char const *p, int line)
{
    static char range[128][2];                           /* "c|": what a def points to ends at its | */
    for(; p; p = strchr(p, '|') ? strchr(p, '|') + 1 : NULL) {
        char const *was = x->n ? x->def[x->n - 1] : NULL;
        if(was && !strncmp(p, "...|", 4) && p[4] && (!p[5] || p[5] == '|') && (was[1] == '|') && was[0] < p[4]) {
            for(int c = was[0] + 1; c < p[4]; c++) {
                if(x->n == ALTS) return line_err(line, "At most 28 | parts in a rule");
                range[c & 127][0] = (char)c;
                range[c & 127][1] = '|';
                x->def[x->n++] = range[c & 127];
            }
            continue;
        }
        if(x->n == ALTS) return line_err(line, "At most 28 | parts in a rule");
        x->def[x->n++] = p;
    }
    return true;
}
static cs_field_t const f_bnf[] = { { "Text:", CF_WORD, NULL, "" }, { "Is It a", CF_WORD, NULL, "" }, { "", CF_PROG, NULL, "" } };
static bool run_bnf(void)
{
    int n = cs_nlines();
    ru = cs_mem(NR * (int)sizeof *ru);
    when = ru ? cs_mem(NR * (int)sizeof *when) : NULL;
    if(!when) return false;
    if(!n) return cs_err("Type the rules, one on a line:", "<digit>::=0|1|2");
    nru = 0;
    char *copy = cs_mem(CS_LINES * CS_LLEN);
    if(!copy) return false;
    int at_line[NR];
    for(int k = 0; k < n; k++) {
        char *o = copy + k * CS_LLEN, *s = o;
        for(char const *p = cs_line(k); *p; p++) if(*p != ' ') *o++ = *p;
        *o = 0;
        if(!*s) continue;
        char *e = strchr(s, '>');
        if(*s == '|' && nru) {                          /* more choices for the rule above */
            if(!alts(&ru[nru - 1], s + 1, k)) return false;
            continue;
        }
        if(*s != '<' || !e) return line_err(k, "It starts with a <name>");
        if(e - s > 15) return line_err(k, "A shorter name, please");
        if(nru == NR) return line_err(k, "At most 16 rules");
        char const *d = e + 1;
        while(*d == ':' || *d == '=') d++;
        if(d == e + 1) return line_err(k, "::= is missing");
        *e = 0;
        rule_t *x = NULL;
        for(int i = 0; i < nru; i++) if(!strcmp(ru[i].name, s + 1)) x = &ru[i];
        if(!x) { at_line[nru] = k; x = &ru[nru++]; strcpy(x->name, s + 1); }
        if(!alts(x, d, k)) return false;
    }
    for(int i = 0; i < nru; i++) for(int a = 0; a < ru[i].n; a++) for(char const *d = ru[i].def[a]; *d && *d != '|'; ) {
        int r;
        char c;
        int l = part(d, &r, &c);
        if(r == -1) { static char m[50]; char t[24]; int z = l < 23 ? l : 23; memcpy(t, d, z); t[z] = 0; snprintf(m, sizeof m, "%s has no rule", t); return line_err(at_line[i], m); }
        d += l;
    }
    if(!nru) return cs_err("Type the rules, one on a line:", "<digit>::=0|1|2");
    int k = 0;
    for(char const *p = cs_txt(0); *p; p++) { if(k == BT) return cs_err("Text: at most 24 characters", NULL); if(*p != ' ') bt[k++] = *p; }
    bt[k] = 0;
    tn = k;
    int start = 0;
    char w[CS_VLEN];
    k = 0;
    for(char const *p = cs_txt(1); *p; p++) if(!strchr("<> ", *p)) w[k++] = *p;
    w[k] = 0;
    if(k) { start = -1; for(int i = 0; i < nru; i++) if(!strcmp(ru[i].name, w)) start = i; if(start < 0) return cs_err("Is It a: one of the names", "that have a rule"); }
    bdone = false;
    for(int round = 1; !bdone && round < 250; round++) {
        bdone = true;
        for(int r = 0; r < nru; r++) for(int i = 0; i <= tn; i++) for(int a = 0; a < ru[r].n; a++) {
            uint32_t to = follow(ru[r].def[a], 1u << i, round);
            for(int j = i; j <= tn; j++) if(to >> j & 1 && !when[r][i][j]) { when[r][i][j] = (uint8_t)round; bdone = false; }
        }
    }
    bool yes = when[start][0][tn] != 0;
    cs_answer(yes ? "Yes: %s is a <%s>" : "No: %s is not a <%s>", tn ? bt : "(empty)", ru[start].name);
    if(yes) { cs_working(); derive(start, 0, tn, 0); }
    else {
        cs_say("What parts of it are:");
        int said = 0;
        for(int r = 0; r < nru && said < 8; r++) for(int len = tn; len > 0; len--) {
            bool any = false;
            for(int i = 0; i + len <= tn && !any; i++) if(when[r][i][i + len]) { char t[BT + 1]; memcpy(t, bt + i, len); t[len] = 0; cs_say("%s is a <%s>", t, ru[r].name); any = true; said++; }
            if(any) break;
        }
        if(!said) cs_say("no part of it follows a rule");
    }
    bool self = false;
    for(int r = 0; r < nru; r++) for(int a = 0; a < ru[r].n; a++) for(char const *d = ru[r].def[a]; *d && *d != '|'; ) { int q; char c; d += part(d, &q, &c); self |= q == r; }
    if(self) cs_note("A rule that uses its own name is recursive: that is how BNF says any number of times. It can count matching brackets, which no regular expression can");
    return true;
}

//--- Functional programming ---------------------------------------------------------------------------

static cs_field_t const f_fun[] = { { "List:", CF_WORD, NULL, "" }, { "", CF_PROG, NULL, "" } };
static bool run_fun(void)
{
    item_t in[24], tk[6];
    long v[24];
    int n = cs_list(cs_txt(0), in, 24), nl = cs_nlines();
    if(n < 0) return cs_err("List: at most 24 numbers", NULL);
    for(int i = 0; i < n; i++) if(!cs_int(in[i], &v[i])) return cs_err("List: whole numbers", "with commas between");
    if(!nl) return cs_err("Type what is done to it:", "MAP *2, FILTER >5 or FOLD + 0");
    char t[300];
    int k;
#define LIST() do { k = 0; t[0] = 0; CS_APP(t, k, "["); for(int i_ = 0; i_ < n; i_++) CS_APP(t, k, "%s%ld", i_ ? ", " : "", v[i_]); CS_APP(t, k, "]"); } while(0)
    LIST();
    cs_working();
    cs_say("%s", t);
    bool value = false;
    for(int l = 0; l < nl; l++) {
        char const *p = cs_line(l);
        char w[10];
        int m = 0;
        while(*p == ' ') p++;
        if(!*p) continue;
        while(*p >= 'A' && *p <= 'Z' && m < 9) w[m++] = *p++;
        w[m] = 0;
        while(*p == ' ' || *p == '(') p++;
        if(value) return line_err(l, "FOLD gave one value: no list is left");
        char op = 0, eq = 0;
        long x = 0;
        bool map = !strcmp(w, "MAP"), fil = !strcmp(w, "FILTER"), fold = !strcmp(w, "FOLD") || !strcmp(w, "FOLDL") || !strcmp(w, "FOLDR") || !strcmp(w, "REDUCE");
        if(!map && !fil && !fold) return line_err(l, "MAP *2, FILTER >5 or FOLD + 0");
        if(!strncmp(p, "SQUARE", 6)) { op = 'S'; p += 6; }
        else if(!strncmp(p, "EVEN", 4)) { op = 'E'; p += 4; }
        else if(!strncmp(p, "ODD", 3)) { op = 'O'; p += 3; }
        else if(!strncmp(p, "MOD", 3)) { op = 'M'; p += 3; }
        else if(!strncmp(p, "DIV", 3)) { op = 'D'; p += 3; }
        else if(*p) { op = *p++; if((op == '<' || op == '>') && (*p == '=' || *p == '>')) eq = *p++; }
        while(*p == ' ' || *p == ')') p++;
        bool has = *p != 0;
        if(has) { int j = 0; char d[20]; while(*p && *p != ' ' && *p != ')' && j < 19) d[j++] = *p++; d[j] = 0; if(!cs_int(d, &x)) return line_err(l, "A whole number belongs here"); }
        (void)tk;
        if(fold) {
            if(!op || !strchr("+*-", op)) return line_err(l, "FOLD + 0, FOLD * 1 or FOLD - 0");
            if(!has) x = op == '*' ? 1 : 0;
            char const *sg = op == '*' ? "\xa9" : op == '+' ? "+" : "-";
            long a = x, r = x;
            k = 0; t[0] = 0;
            cs_note("fold (%s) %ld: start with %ld, take one item each time", sg, x, x);
            for(int i = 0; i < n; i++) { long b = op == '*' ? a * v[i] : op == '+' ? a + v[i] : a - v[i]; cs_say("%ld %s %ld = %ld", a, sg, v[i], b); a = b; }
            for(int i = n - 1; i >= 0; i--) r = op == '*' ? v[i] * r : op == '+' ? v[i] + r : v[i] - r;
            if(r != a) { cs_answer("From the left: %ld; from the right: %ld", a, r); cs_note("With - the two ways differ: from the right it is a - (b - (c - %ld))", x); }
            else cs_answer("Result: %ld", a);
            value = true;
        }
        else if(map) {
            if(!op || !strchr("+-*SMD", op) || (op != 'S' && !has)) return line_err(l, "MAP *2, MAP +3 or MAP SQUARE");
            if((op == 'M' || op == 'D') && !x) return line_err(l, "Divided by 0");
            for(int i = 0; i < n; i++) v[i] = op == '+' ? v[i] + x : op == '-' ? v[i] - x : op == '*' ? v[i] * x : op == 'S' ? v[i] * v[i] : op == 'M' ? v[i] % x : v[i] / x;
            if(op == 'S') cs_note("map square: every item squared");
            else cs_note("map (%s %ld): done to every item", op == '*' ? "\xa9" : op == 'M' ? "MOD" : op == 'D' ? "DIV" : (char[2]){ op, 0 }, x);
            LIST();
            cs_say("%s", t);
        }
        else {
            if(!op || !strchr("<>=EO", op) || (op != 'E' && op != 'O' && !has)) return line_err(l, "FILTER >5, FILTER <=3, FILTER EVEN");
            int j = 0;
            for(int i = 0; i < n; i++) {
                long a = v[i];
                bool y = op == 'E' ? a % 2 == 0 : op == 'O' ? a % 2 != 0 : op == '=' ? a == x : eq == '>' ? a != x : op == '<' ? a < x || (eq && a == x) : a > x || (eq && a == x);
                if(y) v[j++] = a;
            }
            n = j;
            if(op == 'E' || op == 'O') cs_note("filter %s: only those are kept", op == 'E' ? "even" : "odd");
            else cs_note("filter (%s%s %ld): only those are kept", op == '<' ? "<" : op == '>' ? ">" : "=", eq ? (eq == '=' ? "=" : ">") : "", x);
            LIST();
            cs_say("%s", t);
        }
    }
    if(!value) {
        cs_answer("%s", t);
        if(n) { long h = v[0]; memmove(v, v + 1, (n - 1) * sizeof *v); n--; LIST(); cs_say("Head: %ld   Tail: %s", h, t); }
    }
    cs_note("map, filter and fold are higher-order functions: they take a function as an argument (or give one back)");
    return true;
}

static cs_tool_t const tools[] = {
    { "Finite State Machine", "State Machine", "fsm finite state machine automaton transition table diagram accepting state mealy", N_(f_fsm), f_fsm, run_fsm, NULL, NULL,
      "10110;S0;S0;S0,0,S0\nS0,1,S1\nS1,0,S1\nS1,1,S0", ",", "S", ",", "from,input,to", .list = "State Machine" },
    { "Turing Machine", "Turing Machine", "turing machine tape head transition function halt universal", N_(f_tm), f_tm, run_tm, NULL, NULL,
      "101;S0;1;SH;S0,0,S0,1,R\nS0,1,S0,0,R\nS0,_,SH,_,L", "_ (blank)\t_|,|L|R", "S", "_", "state,read,next,write,L/R" },
    { "Regular Expression", "Regular Expression", "regex regular expression match string pattern language", N_(f_rx), f_rx, run_rx, NULL, NULL, "A(B|C)*D+;AD,ABCD,ABC,ACBDD", "* (0 or more)\t*|+ (1 or more)\t+|? (0 or 1)\t?|\x1f (or)\t\x1f|(|)|[|]|." },
    { "BNF", "BNF", "bnf backus naur form syntax rule grammar syntax diagram context free", N_(f_bnf), f_bnf, run_bnf, NULL, NULL,
      "407;INT;<INT>::=<DIGIT>|<DIGIT><INT>\n<DIGIT>::=0|...|9", "<|>|::=|...|\x1f (or)\t\x1f", "X", "::=", "\xbb: ::=" },
    { "Map, Filter, Fold", "Map, Filter, Fold", "functional programming map filter fold reduce higher order function head tail list", N_(f_fun), f_fun, run_fun, NULL, NULL, "4,7,2,9;MAP *2\nFILTER >8\nFOLD + 0",
      "MAP |FILTER |FOLD |+|-|*|>|<|>=|<=|=|SQUARE|EVEN|ODD|MOD |DIV " },
};
cs_topic_t const cs_theory = { "Theory of Computation", N_(tools), tools, .list = "Computation Theory" };
CS_KEEP(cs_theory);
