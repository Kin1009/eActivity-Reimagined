/* V210CAS: the CAS app's expression tree (cw.h): read from a typed line and from giac's text, written as giac's text, as Calculate's and in
   2D, worked out in numbers. */
#include "cw.h"
#include "os.h"
#include "parts.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { NODES = 7000, TEXT = 24000 };
wn_t *wn;
static char *wt;                            /* names and numbers */
static int nn, nt;
bool cw_full;

bool cw_open(void)
{
    if(wn) return true;
    wn = part_malloc(NODES * sizeof *wn + TEXT);
    if(!wn) return false;
    wt = (char *)(wn + NODES);
    cw_reset();
    return true;
}
void cw_close(void) { free(wn); wn = NULL; }
void cw_reset(void) { memset(wn, 0, sizeof *wn); nn = nt = 1; wt[0] = 0; cw_full = false; }

static uint16_t keep(char const *t, int n)
{
    if(nt + n + 1 > TEXT) { cw_full = true; return 0; }
    uint16_t at = (uint16_t)nt;
    memcpy(wt + nt, t, (size_t)n);
    wt[nt + n] = 0;
    nt += n + 1;
    return at;
}
wx w_new(int op, int sub, wx a, wx b)
{
    if(nn >= NODES) { cw_full = true; return 0; }
    wn_t *p = &wn[nn];
    p->op = (uint8_t)op; p->sub = (uint8_t)sub; p->kid = a; p->next = 0; p->val = 0;
    if(a && b) wn[a].next = b;
    return (wx)nn++;
}
wx w_num(char const *t, int n) { wx a = w_new(W_NUM, 0, 0, 0); if(a) wn[a].val = keep(t, n); return a; }
wx w_int(long v)
{
    char t[24];
    int n = snprintf(t, sizeof t, "%ld", v < 0 ? -v : v);
    return v < 0 ? w_new(W_NEG, 0, w_num(t, n), 0) : w_num(t, n);
}
wx w_sym(int s) { return w_new(W_SYM, s, 0, 0); }
wx w_call(char const *name, wx args) { wx a = w_new(W_CALL, 0, args, 0); if(a) wn[a].val = keep(name, (int)strlen(name)); return a; }
wx w_word(char const *t) { wx a = w_new(W_WORD, 0, 0, 0); if(a) wn[a].val = keep(t, (int)strlen(t)); return a; }
void w_add(wx p, wx kid)
{
    if(!p || !kid) return;
    wx k = wn[p].kid;
    if(!k) { wn[p].kid = kid; return; }
    while(wn[k].next) k = wn[k].next;
    wn[k].next = kid;
}
static wx copy_with(wx a, int sym, wx with)
{
    if(!a) return 0;
    if(with && wn[a].op == W_SYM && wn[a].sub == sym) return w_copy(with);
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    wx last = 0;
    W_KIDS(k, a) {
        wx c = copy_with(k, sym, with);
        if(!c) return 0;
        if(last) wn[last].next = c;
        else wn[r].kid = c;
        last = c;
    }
    return r;
}
wx w_copy(wx a) { return copy_with(a, 0, 0); }
wx w_put(wx a, int sym, wx with) { return copy_with(a, sym, with); }
int w_count(wx a) { int n = 0; W_KIDS(k, a) n++; return n; }
wx w_arg(wx a, int i) { W_KIDS(k, a) if(!i--) return k; return 0; }
char const *w_name(wx a) { return wt + wn[a].val; }
bool w_is(wx a, char const *call) { return a && wn[a].op == W_CALL && !strcmp(w_name(a), call); }
bool w_same(wx a, wx b)
{
    if(!a || !b) return a == b;
    if(wn[a].op != wn[b].op || wn[a].sub != wn[b].sub || strcmp(w_name(a), w_name(b))) return false;
    wx k = wn[a].kid, m = wn[b].kid;
    for(; k && m; k = wn[k].next, m = wn[m].next) if(!w_same(k, m)) return false;
    return !k && !m;
}
int w_size(wx a)
{
    int n = wn[a].op == W_NUM ? 1 + (int)strlen(w_name(a)) / 4 : wn[a].op == W_NEG ? 0 : 1;
    W_KIDS(k, a) n += w_size(k);
    return n;
}
bool w_has(wx a, int s)
{
    if((wn[a].op == W_SYM || wn[a].op == W_DASH) && wn[a].sub == s) return true;
    W_KIDS(k, a) if(w_has(k, s)) return true;
    return false;
}
static bool is_letter(int s) { return s < WS_LETTERS || s >= WS_C0; }
bool w_letters(wx a)
{
    if((wn[a].op == W_SYM || wn[a].op == W_DASH) && is_letter(wn[a].sub)) return true;
    W_KIDS(k, a) if(w_letters(k)) return true;
    return false;
}
bool w_has_call(wx a, char const *name)
{
    if(w_is(a, name)) return true;
    W_KIDS(k, a) if(w_has_call(k, name)) return true;
    return false;
}

/*--- written as text ------------------------------------------------------------------------------------------------------------------------*/
static char *to;
static int tn, tsize;
static bool for_cas;                        /* Calculate's syntax, not giac's */
static void ch(char c) { if(tn + 1 < tsize) { to[tn++] = c; to[tn] = 0; } else tn = tsize; }
static void put(char const *s) { while(*s) ch(*s++); }

/* Letters have names of their own in giac ("vva"): its own D, E, I ... are other things, and what Calculate asks it uses others again.
   (No _ in them: laplace() can't have it.) */
static void sym_out(int s)
{
    if(for_cas) {
        if(s < 26) { ch((char)('A' + s)); return; }
        put(s == WS_X ? "x" : s == WS_THETA ? "theta" : s == WS_R ? "r" : s == WS_PI ? "pi" : s == WS_E ? "e" : s == WS_I ? "i" : s == WS_INF ? "inf" : "?");
        return;
    }
    if(s < 26) { put("vv"); ch((char)('a' + s)); return; }
    static char const *const names[WS_C0 - 26] = { "vvxx", "vvtt", "vvrr", "pi", "exp(1)", "i", "inf", "undef", "undef", "true", "false" };
    if(s < WS_C0) { put(names[s - 26]); return; }
    put(s < WS_N0 ? "vvq" : "vvm");                 /* (not c_0: giac would take it for the next of its own) */
    ch((char)('0' + (s < WS_N0 ? s - WS_C0 : s - WS_N0)));
}
static char const *const rel_text[6] = { "=", "<", ">", "<=", ">=", "!=" };
static void out(wx a);
static void row(wx a, char const *sep) { bool first = true; W_KIDS(k, a) { if(!first) put(sep); first = false; out(k); } }
static void number(char const *t)
{
    char const *dot = strchr(t, '.'), *e = strchr(t, 'e');
    if(for_cas || (!dot && !e)) { put(t); return; }
    /* a decimal is the fraction it is: exact in, exact out */
    int places = 0, ex = e ? atoi(e + 1) : 0;
    ch('(');
    bool any = false;
    for(char const *p = t; *p && p != e; p++) if(*p == '.') { places = 0; while(p[places + 1] && p + places + 1 != e) places++; } else { if(*p != '0' || any) { ch(*p); any = true; } }
    if(!any) ch('0');
    ex -= places;
    if(ex) { char b[24]; snprintf(b, sizeof b, "%s10^%d", ex > 0 ? "*" : "/", ex > 0 ? ex : -ex); put(b); }
    ch(')');
}
static void out(wx a)
{
    wx k = wn[a].kid;
    switch(wn[a].op) {
    case W_NUM: number(w_name(a)); break;
    case W_SYM: sym_out(wn[a].sub); break;
    case W_WORD: put(w_name(a)); break;
    case W_ADD: ch('('); W_KIDS(m, a) { if(m != k && wn[m].op == W_NEG && for_cas) { ch('-'); out(wn[m].kid); continue; } if(m != k && wn[m].op != W_NEG) ch('+'); out(m); } ch(')'); break;       /* (Calculate reads x(-5) as a product) */
    case W_MUL: ch('('); row(a, "*"); ch(')'); break;
    case W_DIV: put("(("); out(k); put(")/("); out(wn[k].next); put("))"); break;
    case W_NEG: {                                   /* (-(-a): giac reads -- as a word of its own) */
        bool two = !for_cas && (wn[k].op == W_NEG || (wn[k].op == W_NUM && w_name(k)[0] == '-'));
        if(for_cas || two) ch('(');
        ch('-');
        if(two) ch('(');
        out(k);
        if(two) ch(')');
        if(for_cas || two) ch(')');
        break; }
    case W_POW:
        if(!for_cas && wn[k].op == W_SYM && wn[k].sub == WS_E) { put("exp("); out(wn[k].next); ch(')'); break; }
        ch('('); out(k); put(")^("); out(wn[k].next); ch(')');
        break;
    case W_FACT: put("("); out(k); put(")!"); break;
    case W_DASH: sym_out(wn[a].sub); for(int i = 0; i < wn[a].val; i++) ch('\''); if(k) { ch('('); row(a, ","); ch(')'); } break;
    case W_LIST: ch('['); row(a, ","); ch(']'); break;
    case W_SEQ: row(a, ","); break;
    case W_REL: out(k); put(rel_text[wn[a].sub]); out(wn[k].next); break;
    case W_AND: ch('('); row(a, " and "); ch(')'); break;
    case W_OR: ch('('); row(a, " or "); ch(')'); break;
    case W_STO: out(k); put(":="); out(wn[k].next); break;
    case W_CALL: {
        char const *n = w_name(a);
        wx b = k ? wn[k].next : 0;
        if(!for_cas && !strcmp(n, "root") && b) {      /* root(n, u): a real root, as Casio's */
            char const *d = wn[k].op == W_NUM ? w_name(k) : "";
            bool odd = *d && strchr("13579", d[strlen(d) - 1]) && !strchr(d, '.');
            if(odd) { put("surd("); out(b); ch(','); out(k); ch(')'); }
            else { ch('('); out(b); put(")^(1/"); out(k); ch(')'); }
        }
        else if(!for_cas && !strcmp(n, "logb") && b) { put("(ln("); out(b); put(")/ln("); out(k); put("))"); }
        else if(for_cas && !strcmp(n, "log10")) { put("log("); out(k); ch(')'); }
        else { if(!for_cas && !n[1]) { put("vv"); ch((char)(n[0] | 32)); } else put(n); ch('('); row(a, ","); ch(')'); }
        break; }
    }
}
static int write_(wx a, char *o, int size, bool cas)
{
    to = o; tn = 0; tsize = size; for_cas = cas;
    o[0] = 0;
    out(a);
    return tn >= tsize ? -1 : tn;
}
int w_giac(wx a, char *o, int size) { return write_(a, o, size, false); }
int w_cas(wx a, char *o, int size) { return write_(a, o, size, true); }

/*--- giac's text read --------------------------------------------------------------------------------------------------------------------------*/
static char const *P;
static bool bad;
static int deep;
static wx r_seq(void);
static wx r_or(void);
static void sp(void) { while(*P == ' ' || *P == '\n') P++; }
static bool eat(char const *t) { sp(); size_t n = strlen(t); if(strncmp(P, t, n)) return false; P += n; return true; }
static bool az(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool dig(char c) { return c >= '0' && c <= '9'; }
static bool eat_word(char const *t) { sp(); size_t n = strlen(t); if(strncmp(P, t, n) || az(P[n]) || dig(P[n]) || P[n] == '_') return false; P += n; return true; }

static int seen[2][10], nseen[2];
static int name_sym(char const *t)
{
    static struct { char const *t; int s; } const names[] = { { "x", WS_X }, { "vvxx", WS_X }, { "theta", WS_THETA }, { "vvtt", WS_THETA }, { "vvrr", WS_R }, { "r", WS_R },
        { "pi", WS_PI }, { "e", WS_E }, { "i", WS_I }, { "inf", WS_INF }, { "infinity", WS_OO }, { "oo", WS_OO }, { "undef", WS_UNDEF }, { "true", WS_TRUE }, { "false", WS_FALSE } };
    for(unsigned i = 0; i < sizeof names / sizeof *names; i++) if(!strcmp(t, names[i].t)) return names[i].s;
    if(t[0] == 'v' && t[1] == 'v' && (t[2] == 'q' || t[2] == 'm') && dig(t[3]) && !t[4]) return (t[2] == 'q' ? WS_C0 : WS_N0) + t[3] - '0';
    if(t[0] == 'v' && t[1] == 'v' && t[2] >= 'a' && t[2] <= 'z' && !t[3]) return t[2] - 'a';
    if(az(t[0]) && !t[1]) return (t[0] | 32) - 'a';
    if((t[0] == 'c' || t[0] == 'n') && t[1] == '_' && dig(t[2])) {     /* c_0, n_17: giac counts on from sum to sum, here each answer has its own from 0 */
        int k = atoi(t + 2), c = t[0] == 'n', i = 0;
        while(i < nseen[c] && seen[c][i] != k) i++;
        if(i == 10) return -1;
        if(i == nseen[c]) seen[c][nseen[c]++] = k;
        return (c ? WS_N0 : WS_C0) + i;
    }
    return -1;
}
static wx r_args(char const *close)
{
    wx first = 0, last = 0;
    if(eat(close)) return 0;
    do {
        wx a = r_or();
        if(bad || !a) { bad = true; return 0; }
        if(last) wn[last].next = a;
        else first = a;
        last = a;
    } while(eat(","));
    if(!eat(close)) bad = true;
    return first;
}
static wx r_atom(void)
{
    sp();
    if(bad) return 0;
    if(eat("[")) return w_new(W_LIST, 0, r_args("]"), 0);
    if(eat("(")) {
        wx a = r_seq();
        if(!eat(")")) bad = true;
        return a;
    }
    if(*P == '"') {                                 /* a word of giac's */
        char const *s = ++P;
        while(*P && *P != '"') P++;
        char t[64];
        int n = (int)(P - s) < 63 ? (int)(P - s) : 63;
        memcpy(t, s, (size_t)n); t[n] = 0;
        if(*P) P++;
        return w_word(t);
    }
    if(dig(*P) || *P == '.') {
        char const *s = P;
        while(dig(*P) || *P == '.') P++;
        if(*P == 'e' && (dig(P[1]) || ((P[1] == '-' || P[1] == '+') && dig(P[2])))) { P += 2; while(dig(*P)) P++; }
        char t[40];
        if(*s == '.' && P - s < 38) {               /* (the calculator's giac leaves the 0 out) */
            t[0] = '0'; memcpy(t + 1, s, (size_t)(P - s));
            return w_num(t, (int)(P - s) + 1);
        }
        int n = (int)(P - s);
        if(memchr(s, '.', (size_t)n) && !memchr(s, 'e', (size_t)n)) while(s[n - 1] == '0' || s[n - 1] == '.') if(s[--n] == '.') break;     /* 2.50, 2.0 */
        return w_num(s, n);
    }
    if(az(*P)) {
        char t[32];
        int n = 0;
        while(az(*P) || dig(*P) || *P == '_') { if(n > 30) { bad = true; return 0; } t[n++] = *P++; }
        t[n] = 0;
        int s = name_sym(t), dash = 0;
        if(s >= 0) while(*P == '\'') { dash++; P++; }
        if(dash) { wx a = w_new(W_DASH, s, eat("(") ? r_args(")") : 0, 0); if(a) wn[a].val = (uint16_t)dash; return a; }
        if(*P == '[' && (!strcmp(t, "list") || !strcmp(t, "matrix") || !strcmp(t, "seq") || !strcmp(t, "set") || !strcmp(t, "vector") || !strcmp(t, "poly1"))) return r_atom();
        if(eat("(")) {
            wx a = r_args(")");
            if(s >= 0) { char u[2] = { (char)('A' + s), 0 }; if(s >= 26) { bad = true; return 0; } return w_call(u, a); }
            if(!strcmp(t, "exp") && a && !wn[a].next) return wn[a].op == W_NUM && w_same(a, w_int(1)) ? w_sym(WS_E) : w_new(W_POW, 0, w_sym(WS_E), a);
            return w_call(t, a);
        }
        if(s >= 0) return w_sym(s);
        bad = true;                                 /* a name CG100+ doesn't know */
        return 0;
    }
    bad = true;
    return 0;
}
static wx r_unary(void);
static wx r_pow(void)
{
    wx a = r_atom();
    while(*P == '!' && P[1] != '=') { P++; a = w_new(W_FACT, 0, a, 0); }
    if(eat("^")) return w_new(W_POW, 0, a, r_unary());
    return a;
}
static wx r_unary(void)
{
    if(++deep > 60) bad = true;
    wx a;
    if(bad) a = 0;
    else if(eat("-")) a = w_new(W_NEG, 0, r_unary(), 0);
    else if(eat("+")) { a = r_unary(); if(a && wn[a].op == W_SYM && wn[a].sub == WS_OO) wn[a].sub = WS_INF; }
    else a = r_pow();
    if(a && wn[a].op == W_NEG && wn[wn[a].kid].op == W_SYM && wn[wn[a].kid].sub == WS_OO) wn[wn[a].kid].sub = WS_INF;
    deep--;
    return a;
}
static wx r_term(void)
{
    wx a = r_unary(), m = 0;
    for(;;) {
        if(bad) return 0;
        sp();
        if(*P == '*') {
            P++;
            wx b = r_unary();
            if(m) w_add(m, b);
            else a = m = w_new(W_MUL, 0, a, b);
        }
        else if(*P == '/') { P++; a = w_new(W_DIV, 0, a, r_unary()); m = 0; }
        else if(*P == '%') { P++; r_unary(); m = 0; }        /* (2 % 5: 2, modulo 5) */
        else return a;
    }
}
static wx r_sum(void)
{
    wx a = r_term(), m = 0;
    for(;;) {
        if(bad) return 0;
        sp();
        if((*P != '+' && *P != '-') || P[1] == '>') return a;
        bool neg = *P++ == '-';
        wx b = r_term();
        if(neg) b = w_new(W_NEG, 0, b, 0);
        if(m) w_add(m, b);
        else a = m = w_new(W_ADD, 0, a, b);
    }
}
static wx r_rel(void)
{
    wx a = r_sum();
    static struct { char const *t; int r; } const ops[] = { { "<=", WR_LE }, { ">=", WR_GE }, { "!=", WR_NE }, { "==", WR_EQ }, { "<", WR_LT }, { ">", WR_GT }, { "=", WR_EQ } };
    for(unsigned i = 0; !bad && i < sizeof ops / sizeof *ops; i++) if(eat(ops[i].t)) return w_new(W_REL, ops[i].r, a, r_sum());
    return a;
}
static wx r_and(void) { wx a = r_rel(), m = 0; while(!bad && (eat_word("and") || eat("&&"))) { wx b = r_rel(); if(m) w_add(m, b); else a = m = w_new(W_AND, 0, a, b); } return a; }
static wx r_or(void) { wx a = r_and(), m = 0; while(!bad && (eat_word("or") || eat("||"))) { wx b = r_and(); if(m) w_add(m, b); else a = m = w_new(W_OR, 0, a, b); } return a; }
static wx r_seq(void)
{
    wx a = r_or(), m = 0;
    while(!bad && eat(",")) { wx b = r_or(); if(m) w_add(m, b); else a = m = w_new(W_SEQ, 0, a, b); }
    return a;
}
wx w_read(char const *t)
{
    P = t; bad = false; deep = 0; nseen[0] = nseen[1] = 0;
    wx a = r_seq();
    sp();
    return bad || *P || cw_full ? 0 : a;
}

/*--- a typed line read -------------------------------------------------------------------------------------------------------------------------*/
wx (*w_ans)(void);
typedef struct { expr_t const *e; int i; } in_t;
static cursor_t bad_at;
char w_unknown[24];
uint32_t w_funcs;               /* V210CASUI: the letters that are functions (f, g, h always) */
static bool bad_in(in_t *p) { if(!bad) { bad = true; bad_at.e = (expr_t *)p->e; bad_at.pos = p->i < p->e->n ? p->i : p->e->n; } return false; }
static wx l_or(in_t *p);
static wx l_imp(in_t *p);
static wx l_unary(in_t *p);
static bool l_word(in_t *p, char const *t);
static int code(in_t *p, int k) { return p->i + k < p->e->n && p->e->it[p->i + k].kind == IT_CHAR ? p->e->it[p->i + k].code : 0; }
static wx l_all(expr_t const *e)                    /* a box of a template */
{
    in_t p = { e, 0 };
    if(!e || !e->n) { bad_in(&p); return 0; }
    wx a = l_or(&p);
    if(!bad && p.i < e->n) bad_in(&p);
    return a;
}
static wx l_args(in_t *p, int close)                /* up to the closing bracket, which may be left out at the end, as in Calculate */
{
    wx first = 0, last = 0;
    if(code(p, 0) == close) { p->i++; return 0; }
    while(!bad) {
        wx a = l_or(p);
        if(bad || !a) { bad_in(p); return 0; }
        if(last) wn[last].next = a;
        else first = a;
        last = a;
        int c = code(p, 0);
        if(c == ',') { p->i++; continue; }
        if(c == close) { p->i++; break; }
        if(p->i >= p->e->n) break;
        if(close == ']' && c == '[') continue;      /* [[1,2][3,4]], Casio's way */
        bad_in(p);
    }
    return first;
}
static bool wordy(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
/* the letters from here to a bracket end in a name that is known: where it begins (0: right here); -1: they don't */
/* a letter of a name: from a text file x and i are the keys' own */
static int name_code(in_t *p, int k) { int c = code(p, k); return c == 0x90 ? 'x' : c == 0x7F50 ? 'i' : c; }
/* one of the Catalog's items, factor( : its name here, or NULL; its own in w_unknown */
static char const *l_item(int c)
{
    char const *t = c >= 0xF100 ? m2_token_text((uint16_t)c) : NULL;
    int n = t ? (int)strlen(t) : 0;
    if(n < 3 || t[n - 1] != '(') return NULL;
    char const *k = cw_known(t, n - 1, false);
    if(!k) { if(n > 23) n = 23; memcpy(w_unknown, t, (size_t)n - 1); w_unknown[n - 1] = 0; }
    return k;
}
static int l_name(in_t *p, char const **name, int *len)
{
    char t[40];
    int n = 0;
    while(n < 39 && wordy(name_code(p, n))) { t[n] = (char)name_code(p, n); n++; }
    t[n] = 0;
    if(n < 2 || code(p, n) != '(') return -1;
    for(int k = 0; n - k >= 2; k++) {
        if(dig(t[k])) continue;
        bool small = true;                          /* (typed with ALPHA they are capitals: two of those are two letters multiplied) */
        for(int j = k; j < n; j++) if(t[j] >= 'A' && t[j] <= 'Z') small = false;
        if(!small && n - k < 3 && !cw_known(t + k, n - k, true)) continue;
        if((*name = cw_known(t + k, n - k, false))) { *len = n - k; return k; }
    }
    return -1;
}
static bool l_starts(in_t *p)                       /* a value begins here: it is multiplied by the one before */
{
    if(p->i >= p->e->n) return false;
    item_t const *t = &p->e->it[p->i];
    if(t->kind != IT_CHAR) return t->kind != IT_POW;
    int c = t->code;
    if(c == 0x90 || c == '(' || c == '[' || c == '.' || (c >= '0' && c <= '9') || c == 0xE647 || c == 0xE64F || c == 0x7F50) return true;
    if((c >= TOK_SIN && c <= TOK_ANS) || c >= 0xF100) return true;
    if(c == ' ') {                                  /* x sin(x): passed over, but not before "and" */
        int k = 1;
        while(code(p, k) == ' ') k++;
        if(p->i + k >= p->e->n || (code(p, k) == 'a' && code(p, k + 1) == 'n' && code(p, k + 2) == 'd') || (code(p, k) == 'o' && code(p, k + 1) == 'r')) return false;
        p->i += k;
        if(l_starts(p)) return true;
        return false;
    }
    if((c == 'a' && code(p, 1) == 'n' && code(p, 2) == 'd') || (c == 'o' && code(p, 1) == 'r')) return false;
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == 0x7F53;
}
static int in_ode;                                  /* in desolve(: y(0) is its value at 0, not y times 0, but y(1-y) is a product. 2, rsolve(: u(n+1) is a value */
static wx func1(char const *n, wx a) { return w_call(n, a); }
static wx l_atom(in_t *p)
{
    if(bad || p->i >= p->e->n) { bad_in(p); return 0; }
    if(++deep > 40) { bad_in(p); return 0; }
    item_t const *t = &p->e->it[p->i];
    wx a = 0, b;
    if(t->kind != IT_CHAR) {
        p->i++;
        switch(t->kind) {
        case IT_FRAC: a = l_all(t->a); b = l_all(t->b); a = w_new(W_DIV, 0, a, b); break;
        case IT_MIXED: { a = l_all(t->a); wx n = l_all(t->b); b = l_all(t->c); a = w_new(W_ADD, 0, a, w_new(W_DIV, 0, n, b)); break; }
        case IT_SQRT: a = func1("sqrt", l_all(t->a)); break;
        case IT_NROOT: a = l_all(t->a); b = l_all(t->b); if(a) wn[a].next = b; a = func1("root", a); break;
        case IT_LOGB: a = l_all(t->a); b = l_all(t->b); if(a) wn[a].next = b; a = func1("logb", a); break;
        case IT_POWB: a = l_all(t->a); b = l_all(t->b); a = w_new(W_POW, 0, a, b); break;
        case IT_ABS: a = func1("abs", l_all(t->a)); break;
        case IT_INTEG: {
            a = l_all(t->a);
            wx v = t->d ? l_all(t->d) : w_sym(WS_X);
            if(a) wn[a].next = v;
            if(v && t->b && (t->b->n || t->c->n)) { wx lo = l_all(t->b), hi = l_all(t->c); wn[v].next = lo; if(lo) wn[lo].next = hi; }     /* (no limits: the integral itself) */
            a = func1("integrate", a);
            break; }
        case IT_DERIV: {
            a = l_all(t->a);
            wx v = t->d ? l_all(t->d) : w_sym(WS_X);
            int s = v && wn[v].op == W_SYM ? wn[v].sub : WS_X;
            if(a) wn[a].next = v;
            if(v && t->code >= 2) wn[v].next = w_int(t->code);
            a = func1("diff", a);
            if(a && t->b && t->b->n) {
                b = l_all(t->b);
                if(b && !(wn[b].op == W_SYM && wn[b].sub == s)) { wn[a].next = w_new(W_REL, WR_EQ, w_sym(s), b); a = func1("subst", a); }
            }
            break; }
        case IT_LIM: {                              /* 0+: from above only */
            a = l_all(t->a);
            wx v = l_all(t->b), to;
            expr_t part = *t->c;
            int last = part.n > 1 && part.it[part.n - 1].kind == IT_CHAR ? part.it[part.n - 1].code : 0, side = last == '+' ? 1 : last == '-' || last == 0x87 || last == 0x99 ? -1 : 0;
            if(side) part.n--;
            to = l_all(&part);
            if(bad && bad_at.e == &part) bad_at.e = t->c;
            if(a) wn[a].next = v;
            if(v) wn[v].next = to;
            if(to && side) wn[to].next = side > 0 ? w_int(1) : w_new(W_NEG, 0, w_int(1), 0);
            a = func1("limit", a);
            break; }
        case IT_SUM: { a = l_all(t->a); wx v = l_all(t->b), lo = l_all(t->c), hi = l_all(t->d);
            if(a) wn[a].next = v;
            if(v) wn[v].next = lo;
            if(lo) wn[lo].next = hi;
            a = func1(t->code == 1 ? "product" : "sum", a); break; }
        case IT_GRID: {
            int cols = t->code & 255, rows = t->code >> 8;
            a = w_new(W_LIST, 0, 0, 0);
            for(int r = 0; r < rows; r++) {
                wx line = w_new(W_LIST, 0, 0, 0);
                for(int c = 0; c < cols && !bad; c++) w_add(line, l_all(m2_grid_cell(t, r * cols + c)));
                w_add(a, line);
            }
            break; }
        default: p->i--; bad_in(p);
        }
        deep--;
        return a;
    }
    int c = t->code, len;
    char const *name;
    char num[80];
    if((c >= '0' && c <= '9') || c == '.') {
        int n = 0, dots = 0, digits = 0;
        while((code(p, 0) >= '0' && code(p, 0) <= '9') || code(p, 0) == '.') {
            if(code(p, 0) == '.') dots++;
            else digits++;
            if(n > 70 || dots > 1) { bad_in(p); return 0; }
            if(!n && code(p, 0) == '.') num[n++] = '0';
            num[n++] = (char)code(p, 0);
            p->i++;
        }
        if(!digits) { p->i--; bad_in(p); return 0; }
        if(num[n - 1] == '.') n--;
        a = w_num(num, n);
        deep--;
        return a;
    }
    p->i++;
    if(c == 0xE6F4 && code(p, 0) == 0xE6F5) {       /* x10 and its exponent's box, a value by itself: 1.5 x10 3 */
        p->i++;
        a = w_num("10", 2);
        if(p->i < p->e->n && p->e->it[p->i].kind == IT_POW) { b = l_all(p->e->it[p->i].a); p->i++; a = w_new(W_POW, 0, a, b); }
    }
    else if(c == '(') {
        a = l_or(p);
        if(code(p, 0) == ',') {                     /* (a row of values) */
            a = w_new(W_SEQ, 0, a, 0);
            while(!bad && code(p, 0) == ',') { p->i++; w_add(a, l_or(p)); }
        }
        if(code(p, 0) == ')') p->i++;
        else if(p->i < p->e->n) bad_in(p);
    }
    else if(c == '[' || c == '{') a = w_new(W_LIST, 0, l_args(p, c == '[' ? ']' : '}'), 0);      /* ({1,2}: Calculate's lists) */
    else if(c == 0x90) a = w_sym(WS_X);
    else if(c == 0xE647) a = w_sym(WS_THETA);
    else if(c == 0xE64F) a = w_sym(WS_PI);
    else if(c == 0x7F50 && l_word(p, "nteger")) a = w_word("integer");
    else if(c == 0x7F50 && l_word(p, "nf")) a = w_sym(WS_INF);
    else if(c == 0x7F50 && (p->i--, l_name(p, &name, &len) != 0) && (p->i++, true)) a = w_sym(WS_I);
    else if(c == 0x7F53) a = w_sym(WS_INF);
    else if(c >= TOK_SIN && c <= TOK_LN) {
        static char const *const names[] = { "sin", "cos", "tan", "asin", "acos", "atan", "log10", "ln" };
        a = l_args(p, ')');
        if(!a || wn[a].next) bad_in(p);
        a = func1(names[c - TOK_SIN], a);
    }
    else if(c == TOK_ANS) { a = w_ans ? w_ans() : 0; if(!a) { p->i--; bad_in(p); } }
    else if(c == 'i' && l_word(p, "nteger")) a = w_word("integer");      /* assume(n,integer) */
    else if(c >= 0xF100) {
        name = l_item(c);
        if(!name) { bad_in(p); deep--; return 0; }
        int was = in_ode;
        if(!strcmp(name, "desolve")) in_ode = 1;
        if(!strcmp(name, "rsolve")) in_ode = 2;
        a = l_args(p, ')');
        in_ode = was;
        a = !strcmp(name, "exp") && a && !wn[a].next ? w_new(W_POW, 0, w_sym(WS_E), a) : func1(name, a);
    }
    else if(wordy(c) || c == 0x7F50) {
        if(c != 0x7F50) p->i--;                     /* (0x7F50: gone back already, and it is a name) */
        int at = l_name(p, &name, &len);
        if(at < 0) {                                /* facter(x): a word that is no command, not f times a times c ... */
            int n = 0;
            while(wordy(code(p, n)) && !dig((char)code(p, n))) n++;
            if(n > 3 && code(p, n) == '(') { for(int i = 0; i < n && i < 23; i++) { w_unknown[i] = (char)code(p, i); w_unknown[i + 1] = 0; } bad_in(p); deep--; return 0; }
        }
        if(!at) {
            int was = in_ode;
            if(!strcmp(name, "desolve")) in_ode = 1;
            if(!strcmp(name, "rsolve")) in_ode = 2;
            p->i += len + 1;
            a = l_args(p, ')');
            in_ode = was;
            a = !strcmp(name, "exp") && a && !wn[a].next ? w_new(W_POW, 0, w_sym(WS_E), a) : func1(name, a);
        }
        else {
            p->i++;
            int s = c == 'e' ? WS_E : c == 'r' ? WS_R : c >= 'a' && c <= 'z' ? c - 'a' : c >= 'A' && c <= 'Z' ? c - 'A' : -1;
            int sub = code(p, 0) >= 0xE730 && code(p, 0) <= 0xE739 ? code(p, 0) - 0xE730 : code(p, 0) == 0xE5D1 ? 1 : -1;
            if(sub >= 0 && (c == 'c' || c == 'n')) { s = (c == 'c' ? WS_C0 : WS_N0) + sub; p->i++; }
            int dash = 0;
            while(code(p, 0) == '\'') { dash++; p->i++; }
            if(s < 0) { p->i--; bad_in(p); }
            else if(dash) {
                a = w_new(W_DASH, s, 0, 0);
                if(a) wn[a].val = (uint16_t)dash;
                if(code(p, 0) == '(') { p->i++; b = l_args(p, ')'); if(a) wn[a].kid = b; }
            }
            /* f(x): a function, for f, g, h and what was defined as one; in a differential or recurrence equation any letter's value */
            else if(s < 26 && code(p, 0) == '(' && (s == 5 || s == 6 || s == 7 || s >= 20 || (w_funcs >> s & 1))) {
                char u[2] = { (char)('A' + s), 0 };
                bool sure = s < 20 || in_ode == 2 || (w_funcs >> s & 1);
                p->i++;
                b = l_args(p, ')');
                /* y(x), y(0) in an equation: its value there; y(1-y): y times that */
                if(sure || (b && !wn[b].next && s != 25 && ((wn[b].op == W_SYM && wn[b].sub < WS_LETTERS && wn[b].sub != s) || (in_ode && !w_letters(b))))) a = w_call(u, b);
                else if(b && !wn[b].next) a = w_new(W_MUL, 0, w_sym(s), b);
                else bad_in(p);
            }
            else a = w_sym(s);
        }
    }
    else { p->i--; bad_in(p); }
    deep--;
    return a;
}
static wx l_post(in_t *p)                           /* with the powers, ! and degrees after it */
{
    wx a = l_atom(p);
    while(!bad && p->i < p->e->n) {
        item_t const *t = &p->e->it[p->i];
        int c = code(p, 0);
        if(t->kind == IT_POW) { wx b = l_all(t->a); a = w_new(W_POW, 0, a, b); }
        else if(c == 0xE5C2) a = w_new(W_POW, 0, a, w_int(2));
        else if(c == 0xE5CA) a = w_new(W_POW, 0, a, w_int(-1));
        else if(c == '!') a = w_new(W_FACT, 0, a, 0);
        else if(c == 0x8C) a = w_new(W_DIV, 0, w_new(W_MUL, 0, a, w_sym(WS_PI)), w_int(180));
        else if(c == '^') { p->i++; wx b = l_unary(p); a = w_new(W_POW, 0, a, b); continue; }
        else break;
        p->i++;
    }
    return a;
}
static wx l_imp(in_t *p)                            /* 2x, 3sin(x), (x+1)(x-1): closer than a written x or ÷, as on Casio's */
{
    wx a = l_post(p), m = 0;
    while(!bad && l_starts(p)) {
        int c = code(p, 0), was = p->i ? p->e->it[p->i - 1].kind == IT_CHAR ? p->e->it[p->i - 1].code : 1 : 0;
        if(((c >= '0' && c <= '9') || c == '.') && was != ')' && was != 1) { bad_in(p); break; }        /* x2: not a product anyone means */
        wx b = l_post(p);
        if(m) w_add(m, b);
        else a = m = w_new(W_MUL, 0, a, b);
    }
    return a;
}
static void gap(in_t *p) { while(code(p, 0) == ' ') p->i++; }       /* (spaces round + and =; those before "and" are its own) */
static wx l_unary(in_t *p)
{
    gap(p);
    int c = code(p, 0);
    if(c == '-' || c == 0x87 || c == 0x99) { p->i++; return w_new(W_NEG, 0, l_unary(p), 0); }
    if(c == '+' || c == 0x89) { p->i++; return l_unary(p); }
    wx a = l_imp(p);
    while(!bad && (code(p, 0) == 0x1C || code(p, 0) == 0xE5B1)) {          /* V210CASUI: 5 nCr 2 */
        bool const c_ = code(p, 0) == 0x1C;
        p->i++;
        wx b = l_imp(p);
        if(a) wn[a].next = b;
        a = func1(c_ ? "comb" : "perm", a);
    }
    return a;
}
/* ... after a value: only when a sign follows ("x or" is read by l_or) */
static void spaces(in_t *p)
{
    int k = 0;
    while(code(p, k) == ' ') k++;
    int const c = k ? code(p, k) : 0;
    if(c == 0xA9 || c == '*' || c == 0xB9 || c == '/' || c == 0xBB || c == '+' || c == 0x89 || c == '-' || c == 0x99 || c == 0x87 || c == '=' || c == '<' || c == '>' || (c >= 0x10 && c <= 0x12) || c == ',' || c == ')' || c == 0xE691) p->i += k;
}
static wx l_mul(in_t *p)
{
    wx a = l_unary(p), m = 0;
    while(!bad) {
        spaces(p);
        int c = code(p, 0);
        if(c == 0xA9 || c == '*') { p->i++; wx b = l_unary(p); if(m) w_add(m, b); else a = m = w_new(W_MUL, 0, a, b); }
        else if(c == 0xB9 || c == '/' || c == 0xBB) { p->i++; a = w_new(W_DIV, 0, a, l_unary(p)); m = 0; }
        else break;
    }
    return a;
}
static wx l_sum(in_t *p)
{
    wx a = l_mul(p), m = 0;
    while(!bad) {
        int c = code(p, 0);
        bool neg = c == '-' || c == 0x99 || c == 0x87;
        if(!neg && c != '+' && c != 0x89) break;
        p->i++;
        wx b = l_mul(p);
        if(neg) b = w_new(W_NEG, 0, b, 0);
        if(m) w_add(m, b);
        else a = m = w_new(W_ADD, 0, a, b);
    }
    return a;
}
static int l_relop(in_t *p)
{
    spaces(p);
    int c = code(p, 0);
    return c == '=' ? WR_EQ : c == '<' ? WR_LT : c == '>' ? WR_GT : c == 0x10 ? WR_LE : c == 0x12 ? WR_GE : c == 0x11 ? WR_NE : -1;
}
static wx l_rel(in_t *p)
{
    wx a = l_sum(p), all = 0;
    for(int op; !bad && (op = l_relop(p)) >= 0;) {
        p->i++;
        wx b = l_sum(p), r = w_new(W_REL, op, a, b);
        if(!all) all = r;                           /* 1 < x < 3: both */
        else if(wn[all].op == W_AND) w_add(all, r);
        else all = w_new(W_AND, 0, all, r);
        a = w_copy(b);
    }
    return all ? all : a;
}
static bool l_word(in_t *p, char const *t)
{
    int k = 0, n = (int)strlen(t);
    while(code(p, k) == ' ') k++;
    for(int i = 0; i < n; i++) if(code(p, k + i) != t[i]) return false;
    p->i += k + n;
    while(code(p, 0) == ' ') p->i++;
    return true;
}
static wx l_and(in_t *p) { wx a = l_rel(p), m = 0; while(!bad && l_word(p, "and")) { wx b = l_rel(p); if(m) w_add(m, b); else a = m = w_new(W_AND, 0, a, b); } return a; }
static wx l_or(in_t *p)
{
    while(code(p, 0) == ' ') p->i++;
    wx a = l_and(p), m = 0;
    while(!bad && l_word(p, "or")) { wx b = l_and(p); if(m) w_add(m, b); else a = m = w_new(W_OR, 0, a, b); }
    while(code(p, 0) == ' ') p->i++;
    return a;
}
wx w_line(expr_t const *e, cursor_t *at)
{
    in_t p = { e, 0 };
    bad = false; deep = 0; in_ode = 0; w_unknown[0] = 0;
    wx a = 0;
    /* f(x):=... with f not a function yet: the letters before := are read by themselves */
    int k = 0;
    while(k < e->n && !(e->it[k].kind == IT_CHAR && e->it[k].code == ':')) k++;
    if(k < e->n && k + 1 < e->n && e->it[k + 1].kind == IT_CHAR && e->it[k + 1].code == '=') {
        int c = code(&p, 0), s = c >= 'A' && c <= 'Z' ? c - 'A' : c == 0x90 ? WS_X : c == 0xE647 ? WS_THETA : c == 'r' ? WS_R : -1;
        wx left = s < 0 ? 0 : w_sym(s);
        p.i = 1;
        if(s >= 0 && s < 26 && code(&p, 0) == '(') {
            char u[2] = { (char)('A' + s), 0 };
            p.i++;
            left = w_call(u, l_args(&p, ')'));
            int n = 0;
            W_KIDS(m, left) { n++; if(wn[m].op != W_SYM || wn[m].sub >= WS_LETTERS) bad = true; }
            if(!n || n > 4) bad = true;
            bad_at.e = (expr_t *)e; bad_at.pos = 2;
        }
        if(!left || p.i != k) { p.i = left ? p.i : 0; bad_in(&p); }
        p.i = k + 2;
        if(!bad) a = w_new(W_STO, 0, left, l_or(&p));
    }
    else a = l_or(&p);
    if(!bad && code(&p, 0) == ',') {
        a = w_new(W_SEQ, 0, a, 0);
        while(!bad && code(&p, 0) == ',') { p.i++; w_add(a, l_or(&p)); }
    }
    if(!bad && code(&p, 0) == 0xE691 && wn[a].op != W_STO) {   /* 5 -> a, Calculate's way */
        p.i++;
        wx v = l_atom(&p);
        if(v && (wn[v].op != W_SYM || wn[v].sub >= WS_LETTERS)) { p.i--; bad_in(&p); }
        a = w_new(W_STO, 0, v, a);
    }
    if(!bad && p.i < e->n) bad_in(&p);
    if(bad && at) *at = bad_at;
    return bad || cw_full ? 0 : a;
}

/*--- the same value, written shorter ------------------------------------------------------------------------------------------------------------*/
typedef long long ll;
static bool small_int(wx a, ll *v)
{
    if(wn[a].op != W_NUM) return false;
    char const *t = w_name(a);
    if(strlen(t) > 9 || strchr(t, '.') || strchr(t, 'e')) return false;
    *v = atoll(t);
    return true;
}
typedef struct { wx v[24]; int n; ll k; } side_t;   /* a product: factors, and its whole number */
/* a's factors into top and bot (flip: the other way round). false: too many */
static bool split(wx a, side_t *top, side_t *bot, bool *neg)
{
    ll v;
    switch(wn[a].op) {
    case W_MUL: W_KIDS(k, a) if(!split(k, top, bot, neg)) return false; return true;
    case W_DIV: return split(wn[a].kid, top, bot, neg) && split(wn[wn[a].kid].next, bot, top, neg);
    case W_NEG: *neg = !*neg; return split(wn[a].kid, top, bot, neg);
    case W_ADD: {                                   /* (-a-b): -(a+b) */
        bool all = true;
        W_KIDS(k, a) if(wn[k].op != W_NEG) all = false;
        if(!all) break;
        wx r = w_new(W_ADD, 0, 0, 0);
        W_KIDS(k, a) w_add(r, w_copy(wn[k].kid));
        *neg = !*neg;
        a = r;
        break; }
    case W_NUM: if(small_int(a, &v) && v > 0 && top->k < (1ll << 31)) { top->k *= v; return true; } break;
    case W_POW: {
        wx b = wn[a].kid, e = wn[b].next;
        ll n;
        bool neg_e = wn[e].op == W_NEG && small_int(wn[e].kid, &n);
        if(neg_e && !(wn[b].op == W_SYM && wn[b].sub == WS_E)) {
            wx inv = n == 1 ? b : w_new(W_POW, 0, w_copy(b), w_int((long)n));
            return split(inv, bot, top, neg);
        }
        break; }
    }
    if(top->n >= 24) return false;
    top->v[top->n++] = a;
    return true;
}
static wx join(side_t *s)
{
    for(int i = 0; i < s->n; i++) {                 /* x x is x^2 */
        int m = 1;
        for(int j = i + 1; j < s->n; j++) if(w_same(s->v[i], s->v[j])) { memmove(s->v + j, s->v + j + 1, (size_t)(s->n - j - 1) * sizeof *s->v); s->n--; j--; m++; }
        if(m > 1) s->v[i] = w_new(W_POW, 0, w_copy(s->v[i]), w_int(m));
    }
    wx m = 0, first = 0;
    int n = 0;
    if(s->k != 1 || !s->n) { char t[24]; first = w_num(t, snprintf(t, sizeof t, "%lld", s->k)); n = 1; }
    for(int i = 0; i < s->n; i++) {
        wx f = w_tidy(s->v[i]);
        if(!n++) first = f;
        else if(!m) m = w_new(W_MUL, 0, first, f);
        else w_add(m, f);
    }
    return m ? m : first;
}
/* a term that is only letters and whole powers: which, and how high */
static bool monomial(wx a, int8_t *e)
{
    if(wn[a].op == W_NEG) return monomial(wn[a].kid, e);
    if(wn[a].op == W_NUM) return true;
    if(wn[a].op == W_SYM) { int s = wn[a].sub; if(s < WS_LETTERS || s >= WS_C0) e[s == WS_X ? 0 : s + 1]++; return s < WS_LETTERS || s == WS_PI || s >= WS_C0; }
    if(wn[a].op == W_CALL) return w_is(a, "sqrt") && !w_letters(a);
    if(wn[a].op == W_DIV) return !w_letters(wn[wn[a].kid].next) && monomial(wn[a].kid, e);
    if(wn[a].op == W_POW) {
        ll n;
        wx b = wn[a].kid;
        if(!small_int(wn[b].next, &n) || n > 99) return false;
        if(wn[b].op != W_SYM) return !w_letters(b);
        if(wn[b].sub >= WS_PI && wn[b].sub < WS_C0) return true;
        e[wn[b].sub == WS_X ? 0 : wn[b].sub + 1] += (int8_t)n;
        return true;
    }
    if(wn[a].op == W_MUL) { W_KIDS(k, a) if(!monomial(k, e)) return false; return true; }
    return false;
}
/* a polynomial's terms, the highest power first */
static void in_order(wx r)
{
    enum { T = 24, L = WS_COUNT + 1 };
    int8_t e[T][L];
    wx t[T];
    int n = 0;
    memset(e, 0, sizeof e);
    W_KIDS(k, r) { if(n == T || !monomial(k, e[n])) return; t[n++] = k; }
    if(n < 2) return;
    for(int i = 1; i < n; i++) for(int j = i; j > 0; j--) {
        int d = 0;
        for(int s = 0; s < L; s++) d += e[j][s] - e[j - 1][s];
        for(int s = 0; s < L && !d; s++) d = e[j][s] - e[j - 1][s];
        if(d <= 0) break;
        for(int s = 0; s < L; s++) { int8_t q = e[j][s]; e[j][s] = e[j - 1][s]; e[j - 1][s] = q; }
        wx q = t[j]; t[j] = t[j - 1]; t[j - 1] = q;
    }
    wn[r].kid = t[0];
    for(int i = 0; i < n; i++) wn[t[i]].next = i + 1 < n ? t[i + 1] : 0;
}
static ll hcf(ll a, ll b) { while(b) { ll t = a % b; a = b; b = t; } return a; }
wx w_tidy(wx a)
{
    if(!a) return 0;
    int op = wn[a].op;
    if(op == W_ADD) {                               /* a+a, and terms alike: 2a */
        bool twice = false;
        W_KIDS(k, a) for(wx m = wn[k].next; m && !twice; m = wn[m].next) twice = w_same(k, m);
        if(twice) {
            wx r = w_new(W_ADD, 0, 0, 0);
            W_KIDS(k, a) {
                bool had = false;
                for(wx m = wn[a].kid; m != k; m = wn[m].next) had |= w_same(m, k);
                if(had) continue;
                int n = 1;
                for(wx m = wn[k].next; m; m = wn[m].next) n += w_same(m, k);
                w_add(r, n == 1 ? w_copy(k) : w_new(W_MUL, 0, w_int(n), w_copy(k)));
            }
            a = wn[wn[r].kid].next ? r : wn[r].kid;
            op = wn[a].op;
        }
    }
    if(op == W_MUL || op == W_DIV || op == W_NEG) {
        side_t top = { .k = 1 }, bot = { .k = 1 };
        bool neg = false;
        if(!split(a, &top, &bot, &neg)) return w_copy(a);
        ll g = hcf(top.k, bot.k);
        top.k /= g; bot.k /= g;
        for(int i = 0; i < top.n; i++) for(int j = 0; j < bot.n; j++) {     /* the same factor above and below */
            if(!w_same(top.v[i], bot.v[j])) continue;
            memmove(top.v + i, top.v + i + 1, (size_t)(top.n - i - 1) * sizeof *top.v); top.n--;
            memmove(bot.v + j, bot.v + j + 1, (size_t)(bot.n - j - 1) * sizeof *bot.v); bot.n--;
            i--;
            break;
        }
        for(int j = 0; j < bot.n; j++) {
            wx b = bot.v[j];
            bool e = wn[b].op == W_POW && wn[wn[b].kid].op == W_SYM && wn[wn[b].kid].sub == WS_E;
            if(wn[b].op == W_SYM && wn[b].sub == WS_I && top.n < 24) { top.v[top.n++] = b; neg = !neg; }      /* 1/i is -i */
            else if(e && !top.n && top.k == 1 && bot.n == 1 && bot.k == 1) {                                   /* 1/e^x is e^-x */
                wx u = wn[wn[b].kid].next;
                top.v[top.n++] = w_new(W_POW, 0, w_sym(WS_E), wn[u].op == W_NEG ? w_copy(wn[u].kid) : w_new(W_NEG, 0, w_copy(u), 0));
            }
            else continue;
            memmove(bot.v + j, bot.v + j + 1, (size_t)(bot.n - j - 1) * sizeof *bot.v); bot.n--; j--;
        }
        for(int s = 1; s >= 0 && neg; s--) {        /* -(a-z) is z-a */
            side_t *q = s ? &bot : &top;
            for(int i = 0; i < q->n && neg; i++) {
                wx x = wn[q->v[i]].kid, y = wn[q->v[i]].op == W_ADD ? wn[x].next : 0;
                if(!y || wn[y].next || wn[y].op != W_NEG || wn[x].op == W_NEG) continue;
                q->v[i] = w_new(W_ADD, 0, w_copy(wn[y].kid), w_new(W_NEG, 0, w_copy(x), 0));
                neg = false;
            }
        }
        wx t = join(&top);
        if(bot.n || bot.k != 1) t = w_new(W_DIV, 0, t, join(&bot));
        return neg ? w_new(W_NEG, 0, t, 0) : t;
    }
    if(op == W_ADD) {
        wx r = w_new(W_ADD, 0, 0, 0);
        ll num = 0, den = 1;                        /* the plain numbers in it, added: at the end */
        int plain = 0;
        for(int pass = 0; pass < 2; pass++) W_KIDS(k, a) {
            wx t = w_tidy(k), u = wn[t].op == W_NEG ? wn[t].kid : t;
            ll p, q = 1;
            bool is = small_int(u, &p) || (wn[u].op == W_DIV && small_int(wn[u].kid, &p) && small_int(wn[wn[u].kid].next, &q) && q > 0);
            if(!pass) { if(is) { plain++; if(den < 1000000 && q < 1000000) { num = num * q + (u != t ? -p : p) * den; den *= q; ll g = hcf(num < 0 ? -num : num, den); num /= g; den /= g; } else plain = -99; } }
            else if(!is || plain < 2) w_add(r, t);
        }
        if(plain >= 2 && num) {
            wx t = w_int((long)(num < 0 ? -num : num));
            if(den != 1) t = w_new(W_DIV, 0, t, w_int((long)den));
            w_add(r, num < 0 ? w_new(W_NEG, 0, t, 0) : t);
        }
        if(!wn[r].kid) return w_int(0);
        in_order(r);
        if(wn[wn[r].kid].op == W_NEG) {             /* b^2-4ac, not -4ac+b^2 */
            wx was = wn[r].kid, k = wn[was].next;
            while(k && wn[k].op == W_NEG) { was = k; k = wn[k].next; }
            if(k) { wn[was].next = wn[k].next; wn[k].next = wn[r].kid; wn[r].kid = k; }
        }
        return wn[wn[r].kid].next ? r : wn[r].kid;
    }
    wx r = w_new(op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) w_add(r, w_tidy(k));
    return r;
}

/*--- written in 2D -----------------------------------------------------------------------------------------------------------------------------*/
static cursor_t C;
static void chr(int c) { m2_insert_char(&C, (uint16_t)c); }
static void str(char const *t) { m2_insert_string(&C, t); }
enum { LV_SEQ, LV_REL, LV_SUM, LV_MUL, LV_POW };
static void show(wx a, int lv);
static void sym_show(int s)
{
    if(s < 26) chr('A' + s);
    else if(s >= WS_C0) { chr(s < WS_N0 ? 'c' : 'n'); int d = (s - WS_C0) % 10; chr(d == 1 ? 0xE5D1 : 0xE730 + d); }
    else if(s == WS_TRUE || s == WS_FALSE || s == WS_UNDEF) str(s == WS_TRUE ? "true" : s == WS_FALSE ? "false" : "undefined");
    else { static uint16_t const codes[] = { 0x90, 0xE647, 'r', 0xE64F, 'e', 0x7F50, 0x7F53, 0x7F53 }; chr(codes[s - WS_X]); }
}
static void num_show(char const *t)
{
    char const *e = strchr(t, 'e');
    char b[32];
    if(strchr(t, '.') && strlen(t) > 11) { snprintf(b, sizeof b, "%.10g", strtod(t, NULL)); t = b; e = strchr(t, 'e'); }
    for(; *t && t != e; t++) chr(*t);
    if(e) { str("\xE6\xF4\xE6\xF5"); m2_insert_template(&C, IT_POW); if(e[1] == '-') chr('-'); for(e += e[1] == '-' || e[1] == '+' ? 2 : 1; *e == '0' && e[1]; e++) { } str(e); m2_right(&C); }
}
static void boxed(wx a, int lv, bool brackets) { if(brackets) chr('('); show(a, brackets ? LV_SEQ : lv); if(brackets) chr(')'); }
static bool pow_like(wx a) { return wn[a].op == W_POW || wn[a].op == W_DIV || wn[a].op == W_FACT; }
static void args_show(wx a) { bool first = true; W_KIDS(k, a) { if(!first) chr(','); first = false; show(k, LV_REL); } }
/* a factor after the one before it: does it need a x between */
static int letter_of(wx a) { wx f = wn[a].op == W_POW ? wn[a].kid : a; return wn[f].op == W_SYM ? wn[f].sub : -1; }
static void product(wx a)
{
    wx was = 0, all[24];
    int n = w_count(a);
    bool const few = n <= 24;
    n = 0;
    if(few) {                                       /* ax, not xa */
        W_KIDS(k, a) all[n++] = k;
        for(int i = 1; i < n; i++) for(int j = i; j > 0 && letter_of(all[j - 1]) == WS_X && letter_of(all[j]) >= 0 && letter_of(all[j]) < 26; j--) { wx t = all[j]; all[j] = all[j - 1]; all[j - 1] = t; }
    }
    int i = 0;
    for(wx k = few ? all[0] : wn[a].kid; k; k = !few ? wn[k].next : ++i < n ? all[i] : 0) {
        if(was) {
            wx f = k;
            while(wn[f].op == W_POW || wn[f].op == W_FACT) f = wn[f].kid;
            bool digit = wn[f].op == W_NUM, open = wn[f].op == W_ADD || wn[f].op == W_NEG || wn[f].op == W_REL || wn[f].op == W_CALL;
            /* 2x3; and a letter before a bracket or a name would be read as a function's name, or part of it */
            int const s = wn[was].op == W_SYM ? wn[was].sub : WS_X;
            if(digit || (open && s < WS_COUNT && s != WS_X && s != WS_PI && s != WS_I && (wn[f].op == W_CALL || (s >= 5 && s <= 7) || (s >= 20 && s < 26) || (s < 26 && (w_funcs >> s & 1))) && !(wn[f].op == W_CALL && (w_is(f, "sin") || w_is(f, "cos") || w_is(f, "tan") || w_is(f, "ln") || w_is(f, "sqrt") || w_is(f, "abs"))))
                || (wn[k].op == W_DIV && wn[was].op == W_NUM)) chr(0xA9);
        }
        show(k, LV_MUL);
        was = k;
    }
}
/* V210CASUI: an integral, a derivative, a limit, a sum or a product that is left: its sign, not its name */
static bool signs(wx a, char const *n)
{
    static char const *const names[] = { "integrate", "diff", "limit", "sum", "product" };
    wx k[5] = { 0 };
    int c = 0, what = -1;
    for(int i = 0; i < 5; i++) if(!strcmp(n, names[i])) what = i;
    if(what < 0) return false;
    W_KIDS(m, a) { if(c == 5) return false; k[c++] = m; }
    if(c < 2 || wn[k[1]].op != W_SYM || wn[k[1]].sub >= WS_LETTERS) return false;
    if(what == 0 && (c == 2 || c == 4)) {
        m2_insert_template(&C, c == 2 ? M2_INT : M2_INTLIM);
        show(k[0], LV_SEQ); m2_right(&C);
        for(int i = 2; i < c; i++) { show(k[i], LV_SEQ); m2_right(&C); }
        show(k[1], LV_SEQ); m2_right(&C);
        return true;
    }
    if(what == 1) {
        int times = 1;
        for(int i = 2; i < c; i++) { if(w_same(k[i], k[1])) times++; else if(i == 2 && c == 3 && wn[k[i]].op == W_NUM) times = atoi(w_name(k[i])); else return false; }
        if(times < 1 || times > 9) return false;
        cursor_t was = C;
        m2_insert_template(&C, M2_DIFF);
        was.e->it[was.pos].code = (uint16_t)(times > 1 ? times : 0);
        show(k[0], LV_SEQ); m2_right(&C); show(k[1], LV_SEQ); m2_right(&C);
        return true;
    }
    if(what == 2 && (c == 3 || c == 4)) {
        double s = 0;
        if(c == 4 && (!w_real(k[3], &s) || !s)) return false;
        m2_insert_template(&C, IT_LIM);
        show(k[0], LV_SEQ); m2_right(&C); show(k[1], LV_SEQ); m2_right(&C); show(k[2], LV_SEQ);
        if(s) chr(s > 0 ? '+' : '-');
        m2_right(&C);
        return true;
    }
    if(what > 2 && c == 4) {
        m2_insert_template(&C, what == 3 ? IT_SUM : M2_PROD);
        for(int i = 0; i < 4; i++) { show(k[i], LV_SEQ); m2_right(&C); }
        return true;
    }
    return false;
}
static void show(wx a, int lv)
{
    if(!a) return;
    wx k = wn[a].kid, b = k ? wn[k].next : 0;
    switch(wn[a].op) {
    case W_NUM: num_show(w_name(a)); break;
    case W_SYM: sym_show(wn[a].sub); break;
    case W_WORD: str(w_name(a)); break;
    case W_ADD: {
        bool in = lv > LV_SUM;
        if(in) chr('(');
        W_KIDS(m, a) {
            bool neg = wn[m].op == W_NEG;
            if(neg) chr('-');
            else if(m != k) chr('+');
            show(neg ? wn[m].kid : m, neg ? LV_MUL : LV_SUM);
        }
        if(in) chr(')');
        break; }
    case W_NEG: if(lv >= LV_MUL) chr('('); chr('-'); show(k, LV_MUL); if(lv >= LV_MUL) chr(')'); break;
    case W_MUL: if(lv >= LV_POW) chr('('); product(a); if(lv >= LV_POW) chr(')'); break;
    case W_DIV:
        if(lv >= LV_POW) chr('(');
        m2_insert_template(&C, IT_FRAC);
        show(k, LV_SEQ); m2_right(&C); show(b, LV_SEQ); m2_right(&C);
        if(lv >= LV_POW) chr(')');
        break;
    case W_POW: {
        wx top = b;
        if(wn[b].op == W_DIV && wn[wn[b].kid].op == W_NUM && !strcmp(w_name(wn[b].kid), "1") && wn[wn[wn[b].kid].next].op == W_NUM && !strcmp(w_name(wn[wn[b].kid].next), "2")) {
            m2_insert_template(&C, IT_SQRT); show(k, LV_SEQ); m2_right(&C); break;
        }
        if(wn[b].op == W_DIV && wn[wn[b].kid].op == W_NUM && !strcmp(w_name(wn[b].kid), "1") && wn[wn[wn[b].kid].next].op == W_NUM && strlen(w_name(wn[wn[b].kid].next)) < 3 && !strchr(w_name(wn[wn[b].kid].next), '.')) {
            m2_insert_template(&C, IT_NROOT); show(wn[wn[b].kid].next, LV_SEQ); m2_right(&C); show(k, LV_SEQ); m2_right(&C); break;     /* (as Calculate has it) */
        }
        boxed(k, LV_POW, pow_like(k));
        m2_insert_template(&C, IT_POW);
        show(top, LV_SEQ);
        m2_right(&C);
        break; }
    case W_FACT: boxed(k, LV_POW, pow_like(k)); chr('!'); break;
    case W_DASH: sym_show(wn[a].sub); for(int i = 0; i < wn[a].val; i++) chr('\''); if(k) { chr('('); args_show(a); chr(')'); } break;
    case W_LIST: {
        int rows = 0, cols = -1;
        W_KIDS(m, a) { int n = wn[m].op == W_LIST ? w_count(m) : -2; if(cols == -1) cols = n; if(n != cols) cols = -2; rows++; }
        if(cols > 0 && cols <= 12 && rows <= 12) {
            m2_insert_grid(&C, rows, cols);
            W_KIDS(m, a) W_KIDS(q, m) { show(q, LV_SEQ); m2_right(&C); }
        }
        else { chr('['); args_show(a); chr(']'); }
        break; }
    case W_SEQ: { bool first = true; W_KIDS(m, a) { if(!first) str(", "); first = false; show(m, LV_REL); } break; }
    case W_REL: { static uint16_t const codes[6] = { '=', '<', '>', 0x10, 0x12, 0x11 };
        int op = wn[a].sub;
        if(op != WR_EQ && op != WR_NE && b && !w_letters(k) && w_letters(b)) {      /* 0>x is x<0 */
            wx t = k; k = b; b = t;
            op = op == WR_GT ? WR_LT : op == WR_LT ? WR_GT : op == WR_GE ? WR_LE : WR_GE;
        }
        if(lv > LV_REL) chr('(');
        show(k, LV_SUM); chr(codes[op]); show(b, LV_SUM);
        if(lv > LV_REL) chr(')');
        break; }
    case W_AND: {
        /* 0<x is x>0 here */
        static uint8_t const back[6] = { WR_EQ, WR_GT, WR_LT, WR_GE, WR_LE, WR_NE };
        for(int i = 0; i < 2 && b && !wn[b].next; i++) {
            wx r = i ? b : k, l = wn[r].kid, h = wn[l].next;
            if(wn[r].op != W_REL || wn[l].op == W_SYM || wn[h].op != W_SYM || w_letters(l)) continue;
            r = w_new(W_REL, back[wn[r].sub], w_copy(h), w_copy(l));
            if(!r) break;
            if(i) b = r;
            else k = r;
        }
        /* x>-2 and x<2 is -2<x<2 */
        if(b && !wn[b].next && wn[k].op == W_REL && wn[b].op == W_REL && w_same(wn[k].kid, wn[b].kid) && wn[wn[k].kid].op == W_SYM) {
            bool kl = wn[k].sub == WR_GT || wn[k].sub == WR_GE, bl = wn[b].sub == WR_GT || wn[b].sub == WR_GE;
            if(kl != bl && wn[k].sub && wn[b].sub && wn[k].sub != WR_NE && wn[b].sub != WR_NE) {
                wx lo = kl ? k : b, hi = kl ? b : k;
                show(wn[wn[lo].kid].next, LV_SUM); chr(wn[lo].sub == WR_GT ? '<' : 0x10); show(wn[lo].kid, LV_SUM); chr(wn[hi].sub == WR_LT ? '<' : 0x10); show(wn[wn[hi].kid].next, LV_SUM);
                break;
            }
        }
        W_KIDS(m, a) { if(m != wn[a].kid) str(" and "); show(m, LV_REL); }
        break; }
    case W_OR: W_KIDS(m, a) { if(m != k) str(" or "); show(m, LV_REL); } break;
    case W_STO: show(k, LV_SUM); str(":="); show(b, LV_SEQ); break;
    case W_CALL: {
        static struct { char const *n; uint16_t t; } const toks[] = { { "sin", TOK_SIN }, { "cos", TOK_COS }, { "tan", TOK_TAN }, { "asin", TOK_ASIN }, { "acos", TOK_ACOS },
            { "atan", TOK_ATAN }, { "log10", TOK_LOG }, { "ln", TOK_LN } };
        char const *n = w_name(a);
        if(!strcmp(n, "sqrt")) { m2_insert_template(&C, IT_SQRT); show(k, LV_SEQ); m2_right(&C); break; }
        if(!strcmp(n, "for") && b) { show(k, LV_SEQ); str(": "); show(b, LV_SEQ); break; }       /* an eigenvalue and its vector */
        if(!strcmp(n, "abs")) { m2_insert_template(&C, IT_ABS); show(k, LV_SEQ); m2_right(&C); break; }
        if((!strcmp(n, "root") || !strcmp(n, "surd")) && b) { bool sw = n[0] == 's'; m2_insert_template(&C, IT_NROOT); show(sw ? b : k, LV_SEQ); m2_right(&C); show(sw ? k : b, LV_SEQ); m2_right(&C); break; }
        if(!strcmp(n, "logb") && b) { m2_insert_template(&C, IT_LOGB); show(k, LV_SEQ); m2_right(&C); show(b, LV_SEQ); m2_right(&C); break; }
        if(signs(a, n)) break;
        bool tok = false;
        for(unsigned i = 0; i < sizeof toks / sizeof *toks; i++) if(!strcmp(n, toks[i].n)) { chr(toks[i].t); tok = true; }
        int own = tok ? 0 : cas_token(n, (int)strlen(n));   /* (one item, as it is typed) */
        if(own) chr(own);
        else if(!tok) { str(n); chr('('); }
        args_show(a);
        chr(')');
        break; }
    }
}
void w_show(wx a, expr_t *e) { C.e = e; C.pos = e->n; show(a, LV_SEQ); }

/*--- worked out in numbers ----------------------------------------------------------------------------------------------------------------------*/
cz cw_env[WS_COUNT];
static cz Z(double re, double im) { cz r = { re, im }; return r; }
static cz zmul(cz a, cz b) { return Z(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re); }
static cz zdiv(cz a, cz b)
{
    if(!b.im) return Z(a.re / b.re, a.im / b.re);
    double m = fmax(fabs(b.re), fabs(b.im)), x = b.re / m, y = b.im / m, d = (x * x + y * y) * m;
    return Z((a.re * x + a.im * y) / d, (a.im * x - a.re * y) / d);
}
static cz zexp(cz a) { double m = exp(a.re); return a.im ? Z(m * cos(a.im), m * sin(a.im)) : Z(m, 0); }
static cz zln(cz a) { return Z(log(hypot(a.re, a.im)), a.im || a.re < 0 ? atan2(a.im ? a.im : 0, a.re) : 0); }       /* (-1 has the imaginary part -0: ln(-1) is i pi, not -i pi) */
static cz zpow(cz a, cz b)
{
    if(!b.im && b.re == floor(b.re) && fabs(b.re) <= 64) {
        cz r = Z(1, 0);
        for(int n = (int)fabs(b.re); n; n >>= 1, a = zmul(a, a)) if(n & 1) r = zmul(r, a);
        return b.re < 0 ? zdiv(Z(1, 0), r) : r;
    }
    if(!a.re && !a.im) return b.re > 0 ? Z(0, 0) : Z(NAN, 0);
    if(!a.im && !b.im && (a.re > 0 || b.re == floor(b.re))) return Z(pow(a.re, b.re), 0);
    return zexp(zmul(b, zln(a)));
}
static cz zsqrt(cz a) { return a.im || a.re < 0 ? (a.im ? zexp(zmul(Z(.5, 0), zln(a))) : Z(0, sqrt(-a.re))) : Z(sqrt(a.re), 0); }
static cz zsub(cz a, cz b) { return Z(a.re - b.re, a.im - b.im); }
static cz zadd(cz a, cz b) { return Z(a.re + b.re, a.im + b.im); }
static cz const zi = { 0, 1 };
static cz zasin(cz a)                               /* -i ln(iz + sqrt(1-z^2)) */
{
    if(!a.im && fabs(a.re) <= 1) return Z(asin(a.re), 0);
    cz r = zln(zadd(zmul(zi, a), zsqrt(zsub(Z(1, 0), zmul(a, a)))));
    return Z(r.im, -r.re);
}
static cz zatan(cz a)
{
    if(!a.im) return Z(atan(a.re), 0);
    cz r = zsub(zln(zsub(Z(1, 0), zmul(zi, a))), zln(zadd(Z(1, 0), zmul(zi, a))));
    return zmul(Z(0, .5), r);
}
static double lambert(double x, int k)
{
    if(x < -exp(-1)) return x > -exp(-1) - 1e-14 ? -1 : NAN;
    double w = k ? (x < 0 ? log(-x) - log(-log(-x)) : NAN) : x < 1 ? x * (1 - x * .5) : log(x);
    if(k && x > -.3678 && x < -.25) w = -1.5;
    if(!k && x < -.3) w = -.6;
    for(int i = 0; i < 60; i++) { double e = exp(w), f = w * e - x; w -= f / (e * (w + 1) - (w + 2) * f / (2 * w + 2)); }
    return w;
}
static double ei(double x)                          /* its series: good to about 1e-9 for |x| < 25 */
{
    if(!x || fabs(x) > 25) return NAN;
    double s = 0.57721566490153286 + log(fabs(x)), t = 1;
    for(int k = 1; k < 120; k++) { t *= x / k; s += t / k; }
    return s;
}
static double sici(double x, bool si)
{
    if(fabs(x) > 25 || (!si && x <= 0)) return NAN;
    double s = si ? 0 : 0.57721566490153286 + log(x), t = 1;
    for(int k = 1; k < 120; k++) { t *= x / k; if((k & 1) == si) s += (k & 2 ? -1 : 1) * t / k; }
    return s;
}
static bool ok(cz a) { return isfinite(a.re) && isfinite(a.im); }
double w_most;                                      /* the largest term of the last one worked out */
static bool val(wx a, cz *r);
/* -1: it can't be said */
int w_truth(wx a)
{
    double x, y;
    wx k = wn[a].kid;
    switch(wn[a].op) {
    case W_REL: {
        double most = w_most;
        bool ok = w_real(k, &x) && w_real(wn[k].next, &y);
        w_most = fmax(most, w_most);
        if(!ok) return -1;
        switch(wn[a].sub) { case WR_EQ: return fabs(x - y) < 1e-9 * (1 + fabs(x)); case WR_LT: return x < y; case WR_GT: return x > y; case WR_LE: return x <= y; case WR_GE: return x >= y; default: return x != y; } }
    case W_AND: W_KIDS(m, a) { int t = w_truth(m); if(t <= 0) return t; } return 1;
    case W_OR: case W_LIST: case W_SEQ: { int r = 0; W_KIDS(m, a) { int t = w_truth(m); if(t > 0) return 1; if(t < 0) r = t; } return r; }
    case W_SYM: return wn[a].sub == WS_FALSE ? 0 : 1;
    }
    return -1;
}
static bool call_val(wx a, cz *r)
{
    char const *n = w_name(a);
    if(!strcmp(n, "piecewise") || !strcmp(n, "when")) {
        for(wx k = wn[a].kid; k; k = wn[wn[k].next].next) {
            if(!wn[k].next) return val(k, r);
            int t = w_truth(k);
            if(t < 0) return false;
            if(t) return val(wn[k].next, r);
        }
        return false;
    }
    cz u[3] = { { 0, 0 } };
    int c = 0;
    W_KIDS(k, a) { if(c == 3 || !val(k, &u[c])) return false; c++; }
    cz x = u[0], y = u[1];
    bool re = !x.im;
#define F(name) (!strcmp(n, name))
    if(c == 1) {
        if(F("sin")) *r = re ? Z(sin(x.re), 0) : Z(sin(x.re) * cosh(x.im), cos(x.re) * sinh(x.im));
        else if(F("cos")) *r = re ? Z(cos(x.re), 0) : Z(cos(x.re) * cosh(x.im), -sin(x.re) * sinh(x.im));
        else if(F("tan")) { cz s = Z(sin(x.re) * cosh(x.im), cos(x.re) * sinh(x.im)), d = Z(cos(x.re) * cosh(x.im), -sin(x.re) * sinh(x.im)); *r = zdiv(s, d); }
        else if(F("sec")) *r = Z(re ? 1 / cos(x.re) : NAN, 0);
        else if(F("csc")) *r = Z(re ? 1 / sin(x.re) : NAN, 0);
        else if(F("cot")) *r = Z(re ? cos(x.re) / sin(x.re) : NAN, 0);
        else if(F("ln") || F("log")) *r = zln(x);
        else if(F("log10")) { cz l = zln(x); *r = Z(l.re / log(10), l.im / log(10)); }
        else if(F("sqrt")) *r = zsqrt(x);
        else if(F("exp")) *r = zexp(x);
        else if(F("abs")) *r = Z(hypot(x.re, x.im), 0);
        else if(F("asin")) *r = zasin(x);
        else if(F("acos")) *r = zsub(Z(M_PI / 2, 0), zasin(x));
        else if(F("atan")) *r = zatan(x);
        else if(F("sinh")) { cz p = zexp(x), q = zdiv(Z(1, 0), p); *r = zmul(Z(.5, 0), zsub(p, q)); }
        else if(F("cosh")) { cz p = zexp(x), q = zdiv(Z(1, 0), p); *r = zmul(Z(.5, 0), zadd(p, q)); }
        else if(F("tanh")) { cz p = zexp(zmul(Z(2, 0), x)); *r = zdiv(zsub(p, Z(1, 0)), zadd(p, Z(1, 0))); }
        else if(F("asinh")) *r = Z(re ? asinh(x.re) : NAN, 0);
        else if(F("acosh")) *r = Z(re && x.re >= 1 ? acosh(x.re) : NAN, 0);
        else if(F("atanh")) *r = Z(re && fabs(x.re) < 1 ? atanh(x.re) : NAN, 0);
        else if(F("sign")) *r = Z(re ? (x.re > 0) - (x.re < 0) : NAN, 0);
        else if(F("floor")) *r = Z(re ? floor(x.re) : NAN, 0);
        else if(F("ceil") || F("ceiling")) *r = Z(re ? ceil(x.re) : NAN, 0);
        else if(F("re")) *r = Z(x.re, 0);
        else if(F("im")) *r = Z(x.im, 0);
        else if(F("conj")) *r = Z(x.re, -x.im);
        else if(F("arg")) *r = Z(atan2(x.im ? x.im : 0, x.re), 0);
        else if(F("erf")) *r = Z(re ? erf(x.re) : NAN, 0);
        else if(F("Gamma")) *r = Z(re ? tgamma(x.re) : NAN, 0);
        else if(F("Heaviside")) *r = Z(re ? x.re >= 0 : NAN, 0);
        else if(F("Zeta")) {
            if(!re || x.re <= 1) return false;
            double s = x.re, n = 20, t = pow(n, 1 - s) / (s - 1) + .5 * pow(n, -s) + s * pow(n, -s - 1) / 12 - s * (s + 1) * (s + 2) * pow(n, -s - 3) / 720;
            for(int k = 1; k < 20; k++) t += pow(k, -s);
            *r = Z(t, 0);
        }
        else if(F("Ei")) *r = Z(re ? ei(x.re) : NAN, 0);
        else if(F("Si")) *r = Z(re ? sici(x.re, true) : NAN, 0);
        else if(F("Ci")) *r = Z(re ? sici(x.re, false) : NAN, 0);
        else if(F("LambertW")) *r = Z(re ? lambert(x.re, 0) : NAN, 0);
        else if(F("factorial")) *r = Z(re && x.re >= 0 ? tgamma(x.re + 1) : NAN, 0);
        else if(F("round")) *r = Z(re ? floor(x.re + .5) : NAN, 0);
        else return false;
    }
    else if(c == 2) {
        if(F("root") || F("surd")) {
            cz b = F("root") ? y : x, d = F("root") ? x : y;
            bool odd = !d.im && d.re == floor(d.re) && fmod(fabs(d.re), 2) == 1;
            *r = !b.im && b.re < 0 && odd ? Z(-pow(-b.re, 1 / d.re), 0) : zpow(b, zdiv(Z(1, 0), d));
        }
        else if(F("logb")) *r = zdiv(zln(y), zln(x));
        else if(F("LambertW")) *r = Z(re && (y.re == 0 || y.re == -1) ? lambert(x.re, (int)y.re) : NAN, 0);
        else if(F("comb") || F("perm")) {
            if(!re || y.im || x.re < y.re || y.re < 0 || x.re > 300 || x.re != floor(x.re) || y.re != floor(y.re)) return false;
            *r = Z(1, 0);
            for(int i = 0; i < (int)y.re; i++) r->re = r->re * (x.re - i) / (F("comb") ? i + 1 : 1);
        }
        else if(F("round")) { double p = pow(10, y.re); *r = Z(floor(x.re * p + .5) / p, 0); }
        else if(F("max")) *r = Z(fmax(x.re, y.re), 0);
        else if(F("min")) *r = Z(fmin(x.re, y.re), 0);
        else return false;
    }
    else return false;
#undef F
    return ok(*r);
}
static bool val(wx a, cz *r)
{
    wx k = wn[a].kid;
    cz x, y;
    switch(wn[a].op) {
    case W_NUM: *r = Z(strtod(w_name(a), NULL), 0); return ok(*r);
    case W_SYM: {
        int s = wn[a].sub;
        if(s == WS_PI) *r = Z(M_PI, 0);
        else if(s == WS_E) *r = Z(M_E, 0);
        else if(s == WS_I) *r = zi;
        else if(s >= WS_INF && s <= WS_FALSE) return false;
        else *r = cw_env[s];
        return ok(*r); }
    case W_ADD: *r = Z(0, 0); W_KIDS(m, a) { if(!val(m, &x)) return false; *r = zadd(*r, x); w_most = fmax(w_most, fmax(fabs(x.re), fabs(x.im))); } return ok(*r);
    case W_MUL: *r = Z(1, 0); W_KIDS(m, a) { if(!val(m, &x)) return false; *r = zmul(*r, x); } return ok(*r);
    case W_DIV: if(!val(k, &x) || !val(wn[k].next, &y) || (!y.re && !y.im)) return false; *r = zdiv(x, y); return ok(*r);
    case W_NEG: if(!val(k, r)) return false; *r = Z(-r->re, -r->im); return true;
    case W_POW: if(!val(k, &x) || !val(wn[k].next, &y)) return false; *r = zpow(x, y); return ok(*r);
    case W_FACT: if(!val(k, &x) || x.im || x.re < 0) return false; *r = Z(tgamma(x.re + 1), 0); return ok(*r);
    case W_CALL: return call_val(a, r);
    }
    return false;
}
bool w_eval(wx a, cz *r) { w_most = 0; return a && val(a, r); }
bool w_real(wx a, double *r)
{
    cz z;
    if(!w_eval(a, &z) || fabs(z.im) > 1e-9 * (1 + fabs(z.re))) return false;
    *r = z.re;
    return true;
}
double w_term(wx a, double *size)
{
    double r;
    if(!w_real(a, &r)) return NAN;
    *size = fmax(w_most, fabs(r));
    return r;
}
