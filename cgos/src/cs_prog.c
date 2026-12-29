/* CG100+: Computer Science > Trace Tables (cs.h): a program in AQA's assembly language, an algorithm in AQA's pseudocode,
   run line by line, and the trace table a student fills in.

   A new value goes in its column on the same row; the next row starts when a value belongs in a column that is not to the
   right of the last one written. So from left to right, then down, is the order things happened in. */
#include "cs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)

//--- The table ----------------------------------------------------------------------------------------

#define COLS 16
#define ROWS 260
#define CELL 14
static char (*grid)[COLS][CELL];
static char head[COLS][12];
static int ncol, nrow, lastc;
static bool full;
static bool tr_start(void) { ncol = 0; nrow = 1; lastc = -1; full = false; return (grid = cs_mem(ROWS * COLS * CELL)) != NULL; }
static int col(char const *name)
{
    for(int i = 0; i < ncol; i++) if(!strcmp(head[i], name)) return i;
    if(ncol == COLS) return -1;
    snprintf(head[ncol], sizeof head[0], "%s", name);
    return ncol++;
}
static void tr_set(int c, char const *v)
{
    if(c < 0) return;
    if(c <= lastc) { if(nrow == ROWS) { full = true; return; } nrow++; }
    lastc = c;
    snprintf(grid[nrow - 1][c], CELL, "%s", v[0] ? v : "\"\"");
}
static void tr_end(void)
{
    if(!ncol) return;
    cs_tab(ncol);
    for(int c = 0; c < ncol; c++) cs_cell("%s", head[c]);
    for(int r = 0; r < nrow; r++) for(int c = 0; c < ncol; c++) cs_cell("%s", grid[r][c]);
    cs_tab_end();
}

/* a word of letters and digits at *p, in capitals; false: none */
static bool word(char const **p, char *w, int size)
{
    char const *s = *p;
    while(*s == ' ') s++;
    int n = 0;
    while((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_') { if(n < size - 1) w[n++] = *s >= 'a' ? *s - 32 : *s; s++; }
    w[n] = 0;
    *p = s;
    return n > 0;
}
static bool sign(char const **p, char c)
{
    while(**p == ' ') ++*p;
    if(**p != c) return false;
    ++*p;
    return true;
}
static bool line_err(int k, char const *what)
{
    static char t[40];
    snprintf(t, sizeof t, "Line %d:", k + 1);
    return cs_err(t, what);
}

//--- Assembly language --------------------------------------------------------------------------------

enum { A_LDR, A_STR, A_ADD, A_SUB, A_MOV, A_CMP, A_B, A_AND, A_ORR, A_EOR, A_MVN, A_LSL, A_LSR, A_HALT, A_NONE };
static char const *const ops[] = { "LDR", "STR", "ADD", "SUB", "MOV", "CMP", "B", "AND", "ORR", "EOR", "MVN", "LSL", "LSR", "HALT" };
typedef struct { uint8_t op, d, n, mode, cond; long v; char lab[14]; } ins_t;      /* mode: 0 a number, 1 a register; cond: 0 always, EQ NE GT LT */

static bool reg(char const **p, uint8_t *r)             /* R3, or 3 where only a register can be */
{
    while(**p == ' ') ++*p;
    if(**p == 'R') ++*p;
    if(**p < '0' || **p > '9') return false;
    int n = *(*p)++ - '0';
    if(**p >= '0' && **p <= '9') n = 10 * n + *(*p)++ - '0';
    *r = (uint8_t)n;
    return n <= 12;
}
static bool number(char const **p, long *v)
{
    while(**p == ' ') ++*p;
    bool neg = **p == '-';
    if(neg) ++*p;
    if(**p < '0' || **p > '9') return false;
    long x = 0;
    int n = 0;
    while(**p >= '0' && **p <= '9') { if(++n > 9) return false; x = 10 * x + *(*p)++ - '0'; }
    *v = neg ? -x : x;
    return true;
}
static int32_t R[13];
static bool Rset[13];
static int bitsn;
static bool two;                                        /* shown as two's complement */
static uint32_t cutv(uint32_t v) { return bitsn == 32 ? v : v & ((1u << bitsn) - 1); }
static int32_t sval(uint32_t v) { v = cutv(v); return bitsn < 32 && v >> (bitsn - 1) & 1 ? (int32_t)(v | ~((1u << bitsn) - 1)) : (int32_t)v; }
static char const *vtext(uint32_t v, int how)
{
    static char t[40];
    v = cutv(v);
    if(how == 1) {                                      /* binary: every bit of the register, as a question's boxes have it */
        int n = bitsn - 1, k = 0;
        if(bitsn > 8) while(n > 7 && !(v >> n & 1)) n--;
        for(; n >= 0 && k < 33; n--) t[k++] = (char)('0' + (v >> n & 1));
        t[k] = 0;
    }
    else if(two) snprintf(t, sizeof t, "%ld", (long)sval(v));
    else snprintf(t, sizeof t, "%lu", (unsigned long)v);
    return t;
}
/* "120=23, 121=5" or "R1=34": what is there at the start */
typedef struct { long at; uint32_t v; bool set; } cell_t;
static cell_t *ram;
static int nram;
static cell_t *mem_at(long a)
{
    for(int i = 0; i < nram; i++) if(ram[i].at == a) return &ram[i];
    if(nram == 40) return NULL;
    ram[nram] = (cell_t){ a, 0, false };
    return &ram[nram++];
}
static bool starts(char const *s, bool regs)
{
    while(*s) {
        long a, v;
        uint8_t r = 0;
        if(regs ? !reg(&s, &r) : !number(&s, &a)) return false;
        while(*s == ' ') s++;
        if(*s != '=' && *s != '-' && *s != ':') return false;       /* (typed with - or : it is as clear) */
        s++;
        if(!number(&s, &v)) return false;
        if(regs) { R[r] = (int32_t)v; Rset[r] = true; }
        else { cell_t *c = mem_at(a); if(!c) return false; c->v = (uint32_t)v; c->set = true; }
        while(*s == ' ') s++;
        if(*s == ',') s++;
        else if(*s) return false;
        while(*s == ' ') s++;
    }
    return true;
}

static cs_field_t const f_asm[] = {
    { "Memory:", CF_WORD, NULL, "" },
    { "Registers:", CF_WORD, NULL, "" },
    { "Show", CF_CHOICE, "Denary|Binary", "0" },
    { "Numbers", CF_CHOICE, "Unsigned|Two's Complement", "0" },
    { "Register Size", CF_CHOICE, "8 bits|16 bits|32 bits", "1" },
    { "", CF_PROG, NULL, "" } };

static bool run_asm(void)
{
    int n = cs_nlines(), nl = 0, how = cs_opt(2);
    ins_t *pr = cs_mem((CS_LINES + 1) * (int)sizeof *pr);
    struct { char name[14]; int at; } *lab = pr ? cs_mem(CS_LINES * (int)sizeof *lab) : NULL;
    ram = lab ? cs_mem(40 * (int)sizeof *ram) : NULL;
    if(!ram || !tr_start()) return false;
    two = cs_opt(3);
    bitsn = 8 << cs_opt(4);
    nram = 0;
    memset(R, 0, sizeof R);
    memset(Rset, 0, sizeof Rset);
    if(!starts(cs_txt(0), false)) return cs_err("Memory: address=value", "e.g. 120=23,121=5");
    if(!starts(cs_txt(1), true)) return cs_err("Registers: R1=34,R2=6", "(what they hold at the start)");
    if(!n) return cs_err("Type the program,", "one instruction on each line");
    bool used[13] = { false };
    int np = 0;
    int from[CS_LINES + 1];
    for(int k = 0; k < n; k++) {
        char const *p = cs_line(k);
        char w[14];
        ins_t *I = &pr[np];
        if(!word(&p, w, sizeof w)) { while(*p == ' ') p++; if(!*p) continue; return line_err(k, "It starts with an instruction"); }
        if(sign(&p, ':')) {                             /* a label, maybe with its instruction behind it */
            if(nl == CS_LINES) return line_err(k, "Too many labels");
            strcpy(lab[nl].name, w);
            lab[nl++].at = np;
            if(!word(&p, w, sizeof w)) continue;
        }
        I->op = A_NONE;
        for(int i = 0; i < A_NONE; i++) if(!strcmp(w, ops[i])) I->op = (uint8_t)i;
        static char const *const cn[] = { "", "EQ", "NE", "GT", "LT" };
        if(w[0] == 'B') for(int i = 1; i < 5; i++) if(!strcmp(w + 1, cn[i])) { I->op = A_B; I->cond = (uint8_t)i; }
        if(I->op == A_NONE) return line_err(k, "Not an AQA instruction");
        bool ok = true;
        if(I->op == A_B) {
            char t[14];
            ok = word(&p, t, sizeof t);
            for(int i = 1; i < 5; i++) if(!I->cond && !strcmp(t, cn[i])) { char const *q = p; if(word(&q, w, sizeof w)) { I->cond = (uint8_t)i; strcpy(t, w); p = q; } }
            strcpy(I->lab, t);
            if(!ok) return line_err(k, "Branch to which label?");
        }
        else if(I->op != A_HALT) {
            if(!reg(&p, &I->d)) return line_err(k, "Which register? R0 to R12");
            used[I->d] = true;
            if(I->op != A_CMP && I->op != A_MOV && I->op != A_MVN && I->op != A_LDR && I->op != A_STR) {
                sign(&p, ',');
                if(!reg(&p, &I->n)) return line_err(k, "It needs a second register");
                used[I->n] = true;
            }
            sign(&p, ',');
            if(I->op == A_LDR || I->op == A_STR) {
                while(*p == ' ' || *p == '[') p++;
                uint8_t r;
                if(*p == 'R') { ok = reg(&p, &r); I->mode = 1; I->v = r; used[ok ? r : 0] = true; }
                else { ok = number(&p, &I->v); if(ok && !mem_at(I->v)) return line_err(k, "Too many memory locations"); }
                if(*p == ']') p++;
                if(!ok) return line_err(k, "Which memory location?");
            }
            else {
                while(*p == ' ') p++;
                uint8_t r;
                if(*p == '#') { p++; ok = number(&p, &I->v); }
                else if(*p == 'R') { ok = reg(&p, &r); I->mode = 1; I->v = r; if(ok) used[r] = true; }
                else return line_err(k, "Last part: #5 (a number) or R5");
                if(!ok) return line_err(k, "Last part: #5 (a number) or R5");
            }
        }
        while(*p == ' ') p++;
        if(*p) return line_err(k, "Something is left over at the end");
        from[np++] = k;
    }
    pr[np].op = A_HALT;
    from[np] = n - 1;
    for(int i = 0; i < np; i++) if(pr[i].op == A_B) {
        int to = -1;
        for(int j = 0; j < nl; j++) if(!strcmp(lab[j].name, pr[i].lab)) to = lab[j].at;
        if(to < 0) return line_err(from[i], "No line has that label");
        pr[i].v = to;
    }
    /* the columns: memory by address, then the registers the program uses */
    for(int i = 0; i < nram; i++) for(int j = i + 1; j < nram; j++) if(ram[j].at < ram[i].at) { cell_t t = ram[i]; ram[i] = ram[j]; ram[j] = t; }
    char t[16];
    int mc = nram;
    for(int i = 0; i < mc; i++) { snprintf(t, sizeof t, "%ld", ram[i].at); int c = col(t); if(ram[i].set) tr_set(c, vtext(ram[i].v, how)); }
    int rc[13];
    for(int i = 0; i < 13; i++) { rc[i] = -1; if(used[i] || Rset[i]) { snprintf(t, sizeof t, "R%d", i); rc[i] = col(t); if(Rset[i]) tr_set(rc[i], vtext((uint32_t)R[i], how)); } }
    if(lastc >= 0) lastc = COLS;                        /* the first change starts a row of its own */
    int pc = 0, steps = 0, cmp = 0;
    bool halted = false;
    while(steps < 5000 && !full) {
        ins_t *I = &pr[pc];
        steps++;
        if(I->op == A_HALT) { halted = pc < np; if(!halted) steps--; break; }
        uint32_t a = (uint32_t)R[I->n], b = I->mode ? (uint32_t)R[I->v] : (uint32_t)I->v, r = 0;
        int next = pc + 1;
        bool w = true;
        switch(I->op) {
        case A_LDR: case A_STR: {
            long ad = I->mode ? (long)cutv((uint32_t)R[I->v]) : I->v;
            cell_t *c = mem_at(ad);
            if(!c) return line_err(from[pc], "Too many memory locations");
            if(I->op == A_LDR) {
                if(!c->set) { snprintf(t, sizeof t, "%ld", ad); static char m[40]; snprintf(m, sizeof m, "Memory %s has no value yet", t); return line_err(from[pc], m); }
                r = c->v;
            }
            else { c->v = (uint32_t)R[I->d]; c->set = true; snprintf(t, sizeof t, "%ld", ad); tr_set(col(t), vtext(c->v, how)); w = false; }
            break; }
        case A_ADD: r = a + b; break;
        case A_SUB: r = a - b; break;
        case A_MOV: r = b; break;
        case A_AND: r = a & b; break;
        case A_ORR: r = a | b; break;
        case A_EOR: r = a ^ b; break;
        case A_MVN: r = ~b; break;
        case A_LSL: r = b > 31 ? 0 : cutv(a) << b; break;
        case A_LSR: r = b > 31 ? 0 : cutv(a) >> b; break;
        case A_CMP: {
            w = false;
            uint32_t x = (uint32_t)R[I->d];
            long long u = two ? (long long)sval(x) : (long long)cutv(x), v = !I->mode ? I->v : two ? (long long)sval(b) : (long long)cutv(b);
            cmp = u < v ? -1 : u > v;
            break; }
        case A_B:
            w = false;
            if(!I->cond || (I->cond == 1 && !cmp) || (I->cond == 2 && cmp) || (I->cond == 3 && cmp > 0) || (I->cond == 4 && cmp < 0)) next = (int)I->v;
            break;
        }
        if(w) { R[I->d] = (int32_t)cutv(r); tr_set(rc[I->d], vtext(r, how)); }
        pc = next;
    }
    tr_end();
    if(full || steps >= 5000) cs_note("Stopped after %d instructions: it does not reach HALT. Check the branches", steps);
    else {
        cs_note("%d instructions run%s", steps, halted ? "" : " (no HALT: it stopped at the end)");
        char e[200] = "";
        int k = 0;
        for(int i = 0; i < 13; i++) if(rc[i] >= 0) CS_APP(e, k, "%sR%d=%s", k ? ", " : "", i, vtext((uint32_t)R[i], how));
        cs_say("At the end: %s", e);
        for(int i = 0; i < nram; i++) if(ram[i].set) cs_say("Memory %ld: %s", ram[i].at, vtext(ram[i].v, how));
    }
    bool compares = false;
    for(int i = 0; i < np; i++) compares |= pr[i].op == A_CMP;
    if(compares) cs_note("CMP and the branches change no register: nothing is written for them");
    return true;
}

//--- Pseudocode ---------------------------------------------------------------------------------------

typedef struct { uint8_t t; double n; int16_t s, len; } val_t;       /* t: 0 nothing, 1 number, 2 text (s: its place in str), 3 true/false, 4 array (s: the first cell, len) */
#define NVAR 16
#define NCELLS 200
#define NSTR 3000
static struct { char name[12]; val_t v; } *var;
static val_t *cellv;
static char *str;
static int nvar, ncells, nstr;
static char const *msg;                                  /* what went wrong */
static char const *q;                                    /* the reading place in a line */
static char inputs[20][20];
static int nin, atin;

static val_t bad(char const *m) { if(!msg) msg = m; return (val_t){ 0 }; }
static val_t num(double x) { return (val_t){ .t = 1, .n = x }; }
static val_t truth(bool b) { return (val_t){ .t = 3, .n = b }; }
static val_t strv(char const *s, int n)
{
    if(nstr + n + 1 > NSTR) return bad("Too much text");
    int at = nstr;
    memcpy(str + nstr, s, n);
    str[nstr + n] = 0;
    nstr += n + 1;
    return (val_t){ .t = 2, .s = (int16_t)at, .len = (int16_t)n };
}
static char const *vshow(val_t v)
{
    static char t[60];
    if(v.t == 2) return str + v.s;
    if(v.t == 3) return v.n ? "True" : "False";
    if(v.t == 4) return "[..]";
    if(!v.t) return "";
    if(v.n == floor(v.n) && fabs(v.n) < 1e9) snprintf(t, sizeof t, "%ld", (long)v.n);
    else cs_num(t, sizeof t, v.n);
    return t;
}
static int find_var(char const *n, bool make)
{
    for(int i = 0; i < nvar; i++) if(!strcmp(var[i].name, n)) return i;
    if(!make) return -1;
    if(nvar == NVAR) { bad("Too many different names"); return -1; }
    snprintf(var[nvar].name, sizeof var[0].name, "%s", n);
    var[nvar].v = (val_t){ 0 };
    return nvar++;
}
static val_t ex(int level);
static bool kw(char const *k)                            /* the word k is next: taken */
{
    char w[14];
    char const *s = q;
    if(!word(&s, w, sizeof w) || strcmp(w, k)) return false;
    q = s;
    return true;
}
/* Recursive Function: F(...) in its own body calls it again */
#define RF 60
typedef struct { char arg[40], val[20]; } call_t;
static call_t *rf_calls;                                 /* NULL: another tool is running */
static bool rf_list;
static int rf_n, rf_at, rf_deep;
static double rf_stop;
static val_t recur(int at, double x)                     /* on the list from item at on, or on the number x */
{
    if(rf_n == RF || rf_deep == 30) return bad("It goes on calling itself: check where it stops");
    call_t *c = &rf_calls[rf_n++];
    bool base = rf_list ? at >= nin : x <= rf_stop;
    int k = 0;
    if(rf_list) {
        CS_APP(c->arg, k, "[");
        for(int i = at; i < nin; i++) CS_APP(c->arg, k, "%s%s", i > at ? ", " : "", inputs[i]);
        CS_APP(c->arg, k, "]");
    }
    else snprintf(c->arg, sizeof c->arg, "%s", vshow(num(x)));
    int v = find_var(rf_list ? "X" : "N", true);
    if(v < 0) return num(0);
    val_t old = var[v].v;
    char const *was = q;
    int from = rf_at;
    if(!rf_list) var[v].v = num(x);
    else if(!base) var[v].v = num(strtod(inputs[at], NULL));
    rf_at = at;
    q = cs_txt(base ? 3 : 4);
    rf_deep++;
    val_t r = ex(0);
    rf_deep--;
    while(*q == ' ') q++;
    if(!msg && *q) bad("Something is left over at the end");
    if(!msg) snprintf(c->val, sizeof c->val, "%s", vshow(r));
    q = was;
    rf_at = from;
    var[v].v = old;
    return r;
}
static val_t again(void)                                 /* behind the F: (XS) is the rest of the list, whatever it is called */
{
    if(rf_list) { if(sign(&q, '(')) { while(*q && *q != ')') q++; if(*q) q++; } return recur(rf_at + 1, 0); }
    if(!sign(&q, '(')) return bad("F(N-1): F needs a bracket");
    val_t v = ex(0);
    if(!sign(&q, ')')) return bad("A bracket is not closed");
    if(!msg && v.t != 1) return bad("F needs a number");
    return msg ? v : recur(0, v.n);
}
static val_t primary(void)
{
    while(*q == ' ') q++;
    if(*q == '(') { q++; val_t v = ex(0); if(!sign(&q, ')')) return bad("A bracket is not closed"); return v; }
    if(*q == '"' || *q == '\'') {
        char c = *q++;
        char const *e = strchr(q, c);
        if(!e) e = q + strlen(q);
        val_t v = strv(q, (int)(e - q));
        q = *e ? e + 1 : e;
        return v;
    }
    if(*q == '[') {
        q++;
        val_t e[24];
        int n = 0;
        if(!sign(&q, ']')) while(1) {
            if(n == 24) return bad("At most 24 items in a list");
            e[n++] = ex(0);
            if(msg) return e[0];
            if(sign(&q, ',')) continue;
            if(sign(&q, ']')) break;
            return bad("A ] is missing");
        }
        /* room behind it, so that a longer place can be given a value */
        int room = n < 24 ? n + 4 : n;
        if(ncells + room > NCELLS) return bad("Too many lists");
        val_t v = { .t = 4, .s = (int16_t)ncells, .len = (int16_t)n };
        memset(cellv + ncells, 0, room * sizeof *cellv);
        memcpy(cellv + ncells, e, n * sizeof *e);
        ncells += room;
        return v;
    }
    if(*q >= '0' && *q <= '9') { char *e; double x = strtod(q, &e); q = e; return num(x); }
    if(*q == '-') { q++; val_t v = primary(); if(v.t != 1) return bad("- needs a number"); v.n = -v.n; return v; }
    char w[14];
    char const *was = q;
    if(!word(&q, w, sizeof w)) return bad(*q ? "Something is missing here" : "Something is missing at the end");
    if(!strcmp(w, "TRUE")) return truth(true);
    if(!strcmp(w, "FALSE")) return truth(false);
    if(!strcmp(w, "NOT")) { val_t v = ex(2); if(v.t != 3) return bad("NOT needs True or False"); return truth(!v.n); }
    if(!strcmp(w, "USERINPUT")) {
        if(atin >= nin) return bad("No more Inputs for USERINPUT");
        char *e, *s = inputs[atin++];
        double x = strtod(s, &e);
        return *s && !*e ? num(x) : strv(s, (int)strlen(s));
    }
    if(!strcmp(w, "LEN") || !strcmp(w, "INT")) {
        if(!sign(&q, '(')) return bad("LEN needs a bracket");
        val_t v = ex(0);
        if(!sign(&q, ')')) return bad("A bracket is not closed");
        if(w[0] == 'I') return v.t == 1 ? num(floor(v.n)) : bad("INT needs a number");
        return v.t == 2 || v.t == 4 ? num(v.len) : bad("LEN needs text or a list");
    }
    if(rf_calls && !strcmp(w, "F")) return again();
    int i = find_var(w, false);
    if(i < 0) { q = was; static char no[40]; snprintf(no, sizeof no, "%s has no value yet", w); return bad(no); }
    val_t v = var[i].v;
    while(sign(&q, '[')) {
        val_t x = ex(0);
        if(msg) return x;
        if(!sign(&q, ']')) return bad("A ] is missing");
        int k = (int)x.n;
        if(x.t != 1 || x.n != k || k < 0 || k >= v.len) return bad("There is no item with that number");
        if(v.t == 2) { char c = str[v.s + k]; v = strv(&c, 1); }
        else if(v.t == 4) v = cellv[v.s + k];
        else return bad("It is not a list");
    }
    return v.t || msg ? v : bad("It has no value yet");
}
static int compare(val_t a, val_t b)
{
    if(a.t == 2 && b.t == 2) { int c = strcmp(str + a.s, str + b.s); return c < 0 ? -1 : c > 0; }
    if(a.t != b.t) { bad("A number compared with text"); return 0; }
    return a.n < b.n ? -1 : a.n > b.n;
}
/* 0 OR, 1 AND, 2 comparisons, 3 + -, 4 x / DIV MOD */
static val_t ex(int lv)
{
    static int deep;
    if(deep > 60) return bad("Too many brackets");
    if(lv == 5) { deep++; val_t v = primary(); deep--; return v; }
    val_t a = ex(lv + 1);
    while(!msg) {
        while(*q == ' ') q++;
        if(lv == 0) { if(!kw("OR")) break; val_t b = ex(1); if(a.t != 3 || b.t != 3) return bad("OR needs True or False"); a = truth(a.n || b.n); }
        else if(lv == 1) { if(!kw("AND")) break; val_t b = ex(2); if(a.t != 3 || b.t != 3) return bad("AND needs True or False"); a = truth(a.n && b.n); }
        else if(lv == 2) {
            char c = *q, d = c ? q[1] : 0;
            if((c != '=' && c != '<' && c != '>') || (c == '<' && d == '-')) break;
            q++;
            bool eq = *q == '=' && c != '=', ne = c == '<' && *q == '>';
            if(eq || ne || (c == '=' && *q == '=')) q++;
            val_t b = ex(3);
            if(msg) return b;
            int r = compare(a, b);
            a = truth(ne ? r != 0 : c == '=' ? r == 0 : c == '<' ? r < 0 || (eq && !r) : r > 0 || (eq && !r));
        }
        else if(lv == 3) {
            if(*q != '+' && *q != '-') break;
            char c = *q++;
            val_t b = ex(4);
            if(msg) return b;
            if(c == '+' && a.t == 2 && b.t == 2) {
                char t[120];
                snprintf(t, sizeof t, "%s%s", str + a.s, str + b.s);
                a = strv(t, (int)strlen(t));
                continue;
            }
            if(a.t != 1 || b.t != 1) return bad("+ and - need two numbers");
            a = num(c == '+' ? a.n + b.n : a.n - b.n);
        }
        else {
            char c = *q;
            if(c == '*' || c == '/') q++;
            else if(kw("DIV")) c = 'D';
            else if(kw("MOD")) c = 'M';
            else break;
            val_t b = ex(5);
            if(msg) return b;
            if(a.t != 1 || b.t != 1) return bad("It needs two numbers");
            if(c != '*' && b.n == 0) return bad("Divided by 0");
            double d = c == '*' ? 0 : a.n / b.n;
            a = num(c == '*' ? a.n * b.n : c == '/' ? d : c == 'D' ? (d < 0 ? ceil(d) : floor(d)) : a.n - b.n * (d < 0 ? ceil(d) : floor(d)));
        }
    }
    return a;
}

enum { K_NONE_, K_IF, K_ELSEIF, K_ELSE, K_ENDIF, K_WHILE_, K_ENDWHILE, K_REPEAT_, K_UNTIL, K_FOR_, K_ENDFOR, K_OUT, K_LET };
typedef struct { uint8_t k; int16_t to, end; char const *p; } stm_t;    /* p: behind the word; to: where the other end of the loop or the next branch is */

static cs_field_t const f_pse[] = { { "Inputs:", CF_WORD, NULL, "" }, { "", CF_PROG, NULL, "" } };

static bool arrow(void)                                  /* <- , or = in its place */
{
    while(*q == ' ') q++;
    if(q[0] == '<' && q[1] == '-') { q += 2; return true; }
    if(q[0] == '=') { q++; return true; }
    return false;
}
static void out_col(char const *name, val_t v)
{
    if(v.t == 4) {
        for(int i = 0; i < v.len; i++) { char t[20]; snprintf(t, sizeof t, "%s[%d]", name, i); tr_set(col(t), vshow(cellv[v.s + i])); }
        return;
    }
    tr_set(col(name), vshow(v));
}

static bool run_pse(void)
{
    int n = cs_nlines();
    if(!n) return cs_err("Type the algorithm,", "one step on each line");
    stm_t *st = cs_mem((n + 1) * (int)sizeof *st);
    var = st ? cs_mem(NVAR * (int)sizeof *var) : NULL;
    cellv = var ? cs_mem(NCELLS * (int)sizeof *cellv) : NULL;
    str = cellv ? cs_mem(NSTR) : NULL;
    if(!str || !tr_start()) return false;
    nin = cs_list(cs_txt(0), inputs, 20);
    if(nin < 0) return cs_err("Inputs: at most 20,", "with commas between");
    atin = nvar = ncells = nstr = 0;
    msg = NULL;
    static struct { char const *w; uint8_t k; } const words[] = { { "IF", K_IF }, { "ELSEIF", K_ELSEIF }, { "ELSE", K_ELSE }, { "ENDIF", K_ENDIF }, { "WHILE", K_WHILE_ },
        { "ENDWHILE", K_ENDWHILE }, { "REPEAT", K_REPEAT_ }, { "UNTIL", K_UNTIL }, { "FOR", K_FOR_ }, { "ENDFOR", K_ENDFOR }, { "NEXT", K_ENDFOR }, { "OUTPUT", K_OUT } };
    int stack[CS_LINES], sp = 0;
    bool outs = false;
    for(int i = 0; i < n; i++) {
        char w[14];
        q = cs_line(i);
        st[i].p = q;
        char const *was = q;
        if(!word(&q, w, sizeof w)) { while(*q == ' ') q++; if(*q) return line_err(i, "It starts with a word or a name"); continue; }
        st[i].k = K_LET;
        for(int j = 0; j < N_(words); j++) if(!strcmp(w, words[j].w)) { st[i].k = words[j].k; st[i].p = q; }
        if(st[i].k == K_ELSE && kw("IF")) { st[i].k = K_ELSEIF; st[i].p = q; }
        if(st[i].k == K_LET) {                          /* its column, where it first appears in the program */
            if(!strchr(was, '[') || strstr(was, "<-[") || strstr(was, "<- [") || strstr(was, "=[")) { if(!strstr(was, "[")) col(w); }
        }
        int k = st[i].k;
        if(k == K_FOR_) { char const *s = st[i].p; if(word(&s, w, sizeof w)) col(w); }
        outs |= k == K_OUT;
        if(k == K_IF || k == K_WHILE_ || k == K_REPEAT_ || k == K_FOR_) stack[sp++] = i;
        if(k == K_ELSE || k == K_ELSEIF || k == K_ENDIF) {
            if(!sp || (st[stack[sp - 1]].k != K_IF && st[stack[sp - 1]].k != K_ELSEIF && st[stack[sp - 1]].k != K_ELSE)) return line_err(i, "There is no IF for it");
            st[stack[sp - 1]].to = (int16_t)i;
            stack[sp - 1] = i;
            if(k == K_ENDIF) sp--;
        }
        int open = k == K_ENDWHILE ? K_WHILE_ : k == K_UNTIL ? K_REPEAT_ : k == K_ENDFOR ? K_FOR_ : 0;
        if(open) {
            if(!sp || st[stack[sp - 1]].k != open) return line_err(i, "The start of this loop is missing");
            st[i].to = (int16_t)stack[--sp];
            st[st[i].to].to = (int16_t)i;
        }
    }
    if(sp) { int k = st[stack[sp - 1]].k; return line_err(stack[sp - 1], k == K_WHILE_ ? "ENDWHILE is missing" : k == K_REPEAT_ ? "UNTIL is missing" : k == K_FOR_ ? "ENDFOR is missing" : "ENDIF is missing"); }
    /* where a branch that was taken ends: its ENDIF */
    for(int i = n - 1; i >= 0; i--) if(st[i].k == K_IF || st[i].k == K_ELSEIF || st[i].k == K_ELSE) st[i].end = st[st[i].to].k == K_ENDIF ? st[i].to : st[st[i].to].end;
    double lim[CS_LINES], by[CS_LINES];
    bool fresh_for[CS_LINES];
    memset(fresh_for, 1, sizeof fresh_for);
    int pc = 0, steps = 0;
    int outc = -1;
    while(pc < n && steps++ < 20000 && !full) {
        stm_t *s = &st[pc];
        q = s->p;
        int next = pc + 1;
        /* (a value is worked out into str and cellv: when they are nearly full, what is in use is moved together) */
        if(nstr > NSTR - 700) {
            char *t = malloc(NSTR);
            if(!t) return cs_err("Not enough memory", NULL);
            int m = 0;
            for(int i = 0; i < nvar + ncells; i++) {
                val_t *v = i < nvar ? &var[i].v : &cellv[i - nvar];
                if(v->t == 2 && m + v->len + 1 <= NSTR) { memcpy(t + m, str + v->s, v->len + 1); v->s = (int16_t)m; m += v->len + 1; }
            }
            memcpy(str, t, m);
            nstr = m;
            free(t);
            if(nstr > NSTR - 700) msg = "Too much text";
        }
        switch(s->k) {
        case K_IF: case K_ELSEIF: {
            val_t v = ex(0);
            kw("THEN");
            if(!msg && v.t != 3) bad("IF needs something true or false");
            if(!v.n) next = s->to;
            while(*q == ' ') q++;
            if(*q) bad("What follows THEN goes on the next line");
            break; }
        case K_WHILE_: {
            val_t v = ex(0);
            kw("DO");
            if(!msg && v.t != 3) bad("WHILE needs something true or false");
            if(!v.n) next = s->to + 1;
            break; }
        case K_ENDWHILE: next = s->to; break;
        case K_UNTIL: {
            val_t v = ex(0);
            if(!msg && v.t != 3) bad("UNTIL needs something true or false");
            if(!v.n) next = s->to;
            break; }
        case K_FOR_: {
            char w[14];
            if(!word(&q, w, sizeof w)) { bad("FOR which name?"); break; }
            int i = find_var(w, true);
            if(i < 0) break;
            if(fresh_for[pc]) {
                if(!arrow()) { bad("FOR I <- 1 TO 5"); break; }
                val_t a = ex(0);
                if(!msg && !kw("TO")) { bad("TO is missing"); break; }
                val_t b = msg ? a : ex(0);
                double d = 1;
                if(!msg && kw("STEP")) { val_t c = ex(0); d = c.n; if(!d) bad("STEP can't be 0"); }
                if(msg) break;
                if(a.t != 1 || b.t != 1) { bad("FOR counts with numbers"); break; }
                lim[pc] = b.n; by[pc] = d;
                if(d > 0 ? a.n > b.n : a.n < b.n) { next = s->to + 1; break; }
                var[i].v = a;
                fresh_for[pc] = false;
            }
            else {
                double x = var[i].v.n + by[pc];
                if(by[pc] > 0 ? x > lim[pc] : x < lim[pc]) { fresh_for[pc] = true; next = s->to + 1; break; }
                var[i].v = num(x);
            }
            tr_set(col(w), vshow(var[i].v));
            break; }
        case K_ENDFOR: next = s->to; break;
        case K_OUT: {
            val_t v = ex(0);
            if(msg) break;
            char t[80];
            snprintf(t, sizeof t, "%s", vshow(v));
            while(!msg && sign(&q, ',')) { val_t w2 = ex(0); int k = (int)strlen(t); CS_APP(t, k, " %s", vshow(w2)); }
            if(outc < 0) outc = COLS - 1;
            if(!msg) tr_set(outc, t);
            break; }
        case K_LET: {
            char w[14];
            word(&q, w, sizeof w);
            bool item = sign(&q, '[');
            if(item) {
                int i = find_var(w, false);
                val_t x = ex(0);
                if(!msg && !sign(&q, ']')) bad("A ] is missing");
                if(!msg && !arrow()) bad("<- is missing (it gives a value)");
                val_t v = msg ? x : ex(0);
                if(msg) break;
                if(i < 0 && (i = find_var(w, true)) >= 0) {     /* an array nobody made: 24 empty places */
                    if(ncells + 24 > NCELLS) { bad("Too many lists"); break; }
                    memset(cellv + ncells, 0, 24 * sizeof *cellv);
                    var[i].v = (val_t){ .t = 4, .s = (int16_t)ncells, .len = 24 };
                    ncells += 24;
                }
                if(i < 0) break;
                int k = (int)x.n;
                if(var[i].v.t != 4 || x.t != 1 || k < 0 || k >= var[i].v.len) { bad("There is no item with that number"); break; }
                cellv[var[i].v.s + k] = v;
                char t[24];
                snprintf(t, sizeof t, "%s[%d]", w, k);
                tr_set(col(t), vshow(v));
            }
            else {
                if(!arrow()) { bad("<- is missing (it gives a value)"); break; }
                val_t v = ex(0);
                int i = msg ? -1 : find_var(w, true);
                if(i < 0) break;
                if(v.t == 4 && ncells + v.len <= NCELLS) {      /* a list given to another name is a copy */
                    bool shared = false;
                    for(int j = 0; j < nvar; j++) shared |= var[j].v.t == 4 && var[j].v.s == v.s;
                    if(shared) { memcpy(cellv + ncells, cellv + v.s, v.len * sizeof *cellv); v.s = (int16_t)ncells; ncells += v.len; }
                }
                var[i].v = v;
                out_col(w, v);
            }
            break; }
        }
        if(!msg) { while(*q == ' ') q++; if(*q && (s->k == K_LET || s->k == K_OUT || s->k == K_WHILE_ || s->k == K_UNTIL)) bad("Something is left over at the end"); }
        if(msg) return line_err(pc, msg);
        /* the end of a branch that was taken: on to the ENDIF (a branch is only gone into from its IF being false) */
        if(next < n && next > pc && (st[next].k == K_ELSE || st[next].k == K_ELSEIF) && !((s->k == K_IF || s->k == K_ELSEIF) && next == s->to)) next = st[next].end;
        pc = next;
    }
    if(outs) {                                           /* Output: the last column */
        if(outc >= 0 && ncol < COLS) { snprintf(head[ncol], sizeof head[0], "Output"); for(int r = 0; r < nrow; r++) if(ncol != COLS - 1) { strcpy(grid[r][ncol], grid[r][COLS - 1]); } ncol++; }
    }
    if(full || steps >= 20000) cs_note("Stopped after %d steps: the loop does not end. Check its condition", steps);
    tr_end();
    char e[240] = "";
    int k = 0;
    for(int i = 0; i < nvar; i++) if(var[i].v.t && var[i].v.t != 4) CS_APP(e, k, "%s%s=%s", k ? ", " : "", var[i].name, vshow(var[i].v));
    if(k) cs_say("At the end: %s", e);
    return true;
}

static cs_field_t const f_rec[] = { { "Argument", CF_CHOICE, "A List (X:XS)|A Number N", "0" }, { "Called With:", CF_WORD, NULL, "" }, { "Stops at N=", CF_NUM, NULL, "0" }, { "", CF_WORD, NULL, "0" }, { "", CF_WORD, NULL, "" } };
static bool s_rec(int i) { return i != 2 || cs_opt(0); }
static char const *l_rec(int i) { return i == 3 ? cs_opt(0) ? "There F=" : "F([ ])=" : i == 4 ? cs_opt(0) ? "F(N)=" : "F(X:XS)=" : NULL; }
static bool run_rec(void)
{
    rf_list = !cs_opt(0);
    var = cs_mem(NVAR * (int)sizeof *var);
    cellv = var ? cs_mem(NCELLS * (int)sizeof *cellv) : NULL;
    str = cellv ? cs_mem(NSTR) : NULL;
    call_t *c = str ? cs_mem(RF * (int)sizeof *c) : NULL;
    if(!c) return false;
    nin = atin = nvar = ncells = nstr = rf_n = rf_at = rf_deep = 0;
    msg = NULL;
    long a = 0, z = 0;
    if(rf_list) {
        nin = cs_list(cs_txt(1), inputs, 12);
        if(nin < 0) return cs_err("Called With: a list", "at most 12 numbers: 4,1,3");
        for(int i = 0; i < nin; i++) { char *e; strtod(inputs[i], &e); if(!inputs[i][0] || *e) return cs_err("Called With: numbers", "with commas between"); }
    }
    else if(!cs_int(cs_txt(1), &a) || !cs_int(cs_txt(2), &z)) return cs_err("Called With, Stops at N:", "whole numbers");
    if(!cs_txt(3)[0] || !cs_txt(4)[0]) return cs_err("Type what F gives", rf_list ? "for [ ], and for (X:XS)" : "where it stops, and for N");
    rf_stop = (double)z;
    rf_calls = c;
    val_t v = recur(0, (double)a);
    rf_calls = NULL;                                     /* F is a name like any other in Pseudocode */
    if(msg) return cs_err(msg, NULL);
    cs_answer("F(%s) = %s", c[0].arg, vshow(v));
    cs_tab(3);
    cs_cell("Call"); cs_cell("Argument"); cs_cell("Value Returned");
    for(int i = 0; i < rf_n; i++) { cs_cell("%d", i + 1); cs_cell("%s", c[i].arg); cs_cell("%s", c[i].val); }
    cs_tab_end();
    cs_note("Down the table each call waits for the next one. The last call is the base case; then the values are worked out from the bottom row up");
    if(rf_list) cs_note("X is the head, the first item; XS is the tail, the list of the others");
    return true;
}

static cs_tool_t const tools[] = {
    { "Assembly Language", "Assembly Language", "trace table assembly language instruction set registers memory ldr str add sub mov cmp branch lsl lsr halt low level program", N_(f_asm), f_asm, run_asm, NULL, NULL,
      "100=6,101=7;;0;0;1;LDR R1,100\nLDR R2,101\nMOV R0,#0\nLOOP:\nADD R0,R0,R1\nSUB R2,R2,#1\nCMP R2,#0\nBNE LOOP\nSTR R0,102\nHALT",
      "LDR R\tLDR R|STR R|ADD R|SUB R|MOV R|CMP R|B (branch)\tB |BEQ (equal)\tBEQ |BNE (not equal)\tBNE |BGT (greater)\tBGT |BLT (less)\tBLT |AND R|ORR R|EOR R|MVN R|LSL R|LSR R|HALT|#|: (label)\t:|=",
      "R", "#", "x: R   \xbb: #" },
    { "Pseudocode", "Pseudocode", "trace table pseudocode algorithm while repeat for loop if variables output dry run", N_(f_pse), f_pse, run_pse, NULL, NULL,
      ";X <- 13\nR <- \"\"\nWHILE X > 0\nIF X MOD 2 = 1 THEN\nR <- \"1\" + R\nELSE\nR <- \"0\" + R\nENDIF\nX <- X DIV 2\nENDWHILE\nOUTPUT R",
      "<- (gets a value)\t<- |WHILE |ENDWHILE|REPEAT|UNTIL |FOR | TO |ENDFOR|IF | THEN|ELSE|ELSE IF |ENDIF|OUTPUT |USERINPUT|MOD\t MOD |DIV\t DIV |AND\t AND |OR\t OR |NOT |=|<>|<|>|<=|>=|[|]|\"|TRUE|FALSE|LEN(",
      "X", " <- ", "OK: words  \xbb: <-" },
    { "Recursive Function", "Recursive Function", "recursion recursive call functional programming head tail x:xs base case argument value returned factorial fibonacci", N_(f_rec), f_rec, run_rec, s_rec, l_rec,
      "0;3,1,6;0;0;X * X + F(XS)", "X|N|F(XS)|F(N-1)|F(N-2)|+|-|*|/|MOD\t MOD |DIV\t DIV |(|)", "X", "F(XS)", "OK: words  \xbb: F(XS)" },
};
cs_topic_t const cs_trace = { "Trace Tables", N_(tools), tools };
CS_KEEP(cs_trace);
