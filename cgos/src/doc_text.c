/* V210DOC: a formula (math2d.h) as one line of plain text and back (docs/documents.md). What the keys can type comes back item for
   item: the text is read again when it is written, and what would come back otherwise is written more carefully. */
#include "os.h"
#include "math2d.h"
#include "catalog.h"
#include "doc.h"
#include "doc_cas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//--- names ------------------------------------------------------------------------------------

/* functions typed as one item, closed by a bracket. The first of a code is the one written */
static struct { char const *name; uint16_t code; } const toks[] = {
    { "sin(", TOK_SIN }, { "cos(", TOK_COS }, { "tan(", TOK_TAN }, { "asin(", TOK_ASIN }, { "acos(", TOK_ACOS }, { "atan(", TOK_ATAN },
    { "log(", TOK_LOG }, { "ln(", TOK_LN },
};
/* templates: name(a,b,...) in the order of their slots */
static struct { char const *name; uint8_t kind, n; } const tpls[] = {
    { "frac(", IT_FRAC, 2 }, { "sqrt(", IT_SQRT, 1 }, { "mixed(", IT_MIXED, 3 }, { "root(", IT_NROOT, 2 }, { "log(", IT_LOGB, 2 },
    { "pow(", IT_POWB, 2 }, { "abs(", IT_ABS, 1 }, { "int(", IT_INTEG, 3 }, { "diff(", IT_DERIV, 2 }, { "diff2(", IT_DERIV, 2 }, { "sum(", IT_SUM, 4 },
    { "diffat(", IT_DERIV, 2 },          /* (at a letter: diff(f,x) is the command, which gives the derivative) */
    /* V210CASUI: a CAS page's, with a letter of their own */
    { "lim(", IT_LIM, 3 }, { "prod(", M2_PROD, 4 }, { "intof(", M2_INT, 2 }, { "intfrom(", M2_INTLIM, 4 }, { "deriv(", M2_DIFF, 2 }, { "derivat(", M2_DIFFAT, 3 },
};
/* the name such an item is written with; deriv3(: three times */
static char const *own_tpl(item_t const *it)
{
    if(it->kind == IT_LIM) return "lim(";
    if(it->kind == IT_SUM) return it->code == 1 ? "prod(" : NULL;
    if(it->kind == IT_INTEG && it->d) return it->b ? "intfrom(" : "intof(";
    if(it->kind == IT_DERIV && it->d) return it->b ? "derivat(" : "deriv(";
    return NULL;
}
static bool one_letter(expr_t const *e) { int len; return e && e->n == 1 && dc_name_at(e, 0, &len) >= 0; }
static struct { char const *s; uint16_t code; } const words[] = {
    { "Ans", TOK_ANS }, { "theta", 0xE647 }, { "pi", 0xE64F }, { "nCr", 0x1C }, { "nPr", 0xE5B1 },
    { "\xce\xb8", 0xE647 }, { "\xcf\x80", 0xE64F }, { "\xc2\xb0", 0x8C },               /* theta, pi, degree sign */
};
/* between two operands */
static struct { char const *s; uint16_t code; } const ops[] = {
    { "<=", 0x10 }, { ">=", 0x12 }, { "<>", 0x11 }, { "*", 0xA9 }, { "\xc3\xb7", 0xB9 }, { "+", '+' }, { "-", '-' }, { "=", '=' }, { "<", '<' }, { ">", '>' },
    { "\xc3\x97", 0xA9 }, { "\xe2\x89\xa4", 0x10 }, { "\xe2\x89\xa5", 0x12 }, { "\xe2\x89\xa0", 0x11 }, { "\xe2\x88\x92", '-' }, { ",", ',' },
};
/* a person's short names for the Catalog's */
static struct { char const *name, *cat; } const also[] = {
    { "binompd(", "BinomialPD(" }, { "binomcd(", "BinomialCD(" }, { "normcd(", "NormCD(" }, { "normpd(", "NormPD(" }, { "invnorm(", "InvNormCD(" },
    { "poissonpd(", "PoissonPD(" }, { "poissoncd(", "PoissonCD(" },
};
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

static bool plain_name(char const *t)
{
    int n = (int)strlen(t);
    if(n < 3 || t[n - 1] != '(') return false;
    for(int i = 0; i < n - 1; i++) if(!((t[i] >= 'A' && t[i] <= 'Z') || (t[i] >= 'a' && t[i] <= 'z') || (i && ((t[i] >= '0' && t[i] <= '9') || t[i] == '_')))) return false;
    return true;
}
/* The Catalog's item of that name ("BinomialCD("), as one item; 0: none */
uint16_t dt_cat_code(char const *name)
{
    static char last[32];
    static uint16_t code;
    for(int i = 0; i < COUNT(also); i++) if(!strcmp(also[i].name, name)) name = also[i].cat;
    if(!strcmp(last, name)) return code;
    if(strlen(name) >= sizeof last) return 0;
    strcpy(last, name);
    code = cas_token(name, (int)strlen(name) - 1);
    return code;
}

//--- text to formula --------------------------------------------------------------------------

typedef struct { char const *s, *e; int depth; bool bad; } rd_t;

static expr_t *seq(rd_t *p);
static void skip(rd_t *p) { while(p->s < p->e && *p->s == ' ') p->s++; }
static bool at(rd_t *p, char const *w)
{
    int n = (int)strlen(w);
    return p->e - p->s >= n && !memcmp(p->s, w, n);
}
static bool take(rd_t *p, char const *w) { if(!at(p, w)) return false; p->s += strlen(w); return true; }
static void put(expr_t *e, uint16_t code) { cursor_t c = { e, e->n }; m2_insert_char(&c, code); }
static void put_expr(expr_t *e, expr_t const *src) { cursor_t c = { e, e->n }; if(src && src->n) m2_insert_expr(&c, src); }
static bool letter(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool digit(int c) { return c >= '0' && c <= '9'; }
static bool is_char(expr_t const *e, int i, int code) { return i >= 0 && i < e->n && e->it[i].kind == IT_CHAR && e->it[i].code == code; }

/* 0x87: the (-) key's. As text it is a - with nothing before it, and a - there comes back as that key's */
static bool op_code(int c) { return c == 0x87 || c == '+' || c == '-' || c == '=' || c == '<' || c == '>' || c == 0xA9 || c == 0xB9 || c == 0x10 || c == 0x11 || c == 0x12 || c == ','; }
/* no operand touches item i's side: a fraction there can be written with a / */
static bool free_before(expr_t const *e, int i) { return i == 0 || (e->it[i - 1].kind == IT_CHAR && (op_code(e->it[i - 1].code) || m2_opens(e->it[i - 1].code))); }

/* the ) that closes item i's bracket, or -1 */
static int closing(expr_t const *e, int i)
{
    int d = 0;
    for(int k = i; k < e->n; k++) {
        if(e->it[k].kind != IT_CHAR) continue;
        if(m2_opens(e->it[k].code)) d++;
        else if(e->it[k].code == ')' && --d == 0) return k;
    }
    return -1;
}
/* one pair of brackets round all of x: gone */
static expr_t *strip(expr_t *x)
{
    if(!x || x->n < 2 || !is_char(x, 0, '(') || closing(x, 0) != x->n - 1) return x;
    expr_t *in = m2_copy_range(x, 1, x->n - 1);
    if(!in && x->n == 2) in = m2_new(NULL, 0, false);       /* () */
    if(in) m2_free(x);
    return in ? in : x;
}

/* a bracket left open at the line's end, as the calculator allows it: sin(30 */
static bool close_(rd_t *p, bool *end)
{
    skip(p);
    *end = p->s >= p->e;
    return *end || take(p, ")");
}

static void put_tpl(expr_t *e, int kind, expr_t **v, int n)
{
    cursor_t c = { e, e->n };
    int pos = e->n;
    m2_insert_template(&c, kind);
    if(pos >= e->n || (kind < M2_INT && e->it[pos].kind != kind)) return;
    expr_t *slot[4] = { e->it[pos].a, e->it[pos].b, e->it[pos].c, e->it[pos].d };
    for(int i = 0, k = 0; i < n && k < 4; k++) if(slot[k]) put_expr(slot[k], v[i++]);
}

/* name( taken: its arguments, up to the ) ; their number */
static int args(rd_t *p, expr_t **v, int max, bool *open)
{
    *open = false;
    int n = 0;
    while(n < max && !p->bad) {
        v[n++] = seq(p);                    /* (stops at a comma: stop_comma) */
        skip(p);
        if(!take(p, ",")) break;
    }
    if(n == 1 && p->s >= p->e) *open = true;
    else if(!take(p, ")")) p->bad = true;
    return n;
}

static bool stop_comma;                 /* seq ends at a comma (a template's slot), not at one in f(1,2) */
static expr_t *group(rd_t *p, bool comma)
{
    bool was = stop_comma;
    stop_comma = comma;
    expr_t *x = seq(p);
    stop_comma = was;
    return x;
}

/* a matrix: [[1,2][3,4]], the first [ taken */
static void matrix(rd_t *p, expr_t *e)
{
    expr_t *v[64];
    int n = 0, rows = 0, cols = 0;
    while(!p->bad && (skip(p), take(p, "["))) {
        int c = 0;
        do {
            if(n == 64) { p->bad = true; break; }
            v[n++] = group(p, true);
            c++;
            skip(p);
        } while(!p->bad && take(p, ","));
        if(!take(p, "]") || (rows && c != cols)) p->bad = true;
        cols = c;
        rows++;
        skip(p);
        take(p, ",");
    }
    skip(p);
    if(!take(p, "]") || !rows) p->bad = true;
    if(!p->bad) {
        cursor_t c = { e, e->n };
        int pos = e->n;
        m2_insert_grid(&c, rows, cols);
        for(int i = 0; i < n && pos < e->n; i++) if(m2_grid_cell(&e->it[pos], i)) put_expr(m2_grid_cell(&e->it[pos], i), v[i]);
    }
    for(int i = 0; i < n; i++) if(v[i]) m2_free(v[i]);
}

/* one operand put at e's end; false: there is none here */
static bool operand(rd_t *p, expr_t *e)
{
    skip(p);
    if(p->s >= p->e || p->bad) return false;
    uint8_t c = (uint8_t)*p->s;
    if(digit(c) || c == '.') { while(p->s < p->e && (digit(*p->s) || *p->s == '.')) put(e, (uint8_t)*p->s++); return true; }
    if(c == '(') {
        p->s++;
        expr_t *in = group(p, false);
        bool end;
        if(!close_(p, &end)) p->bad = true;
        if(!p->bad) { put(e, '('); put_expr(e, in); if(!end) put(e, ')'); }
        if(in) m2_free(in);
        return !p->bad;
    }
    if(c == '[') {
        p->s++;
        skip(p);
        if(p->s < p->e && *p->s == '[') { matrix(p, e); return !p->bad; }
        expr_t *in = group(p, false);       /* V210CAS: a list: [x,y] */
        if(!take(p, "]")) p->bad = true;
        if(!p->bad) { put(e, '['); put_expr(e, in); put(e, ']'); }
        if(in) m2_free(in);
        return !p->bad;
    }
    if(c == '{') {                          /* a character by its number */
        int v = 0, n = 0;
        for(p->s++; p->s < p->e && *p->s != '}' && n < 5; p->s++, n++) {
            int d = digit(*p->s) ? *p->s - '0' : *p->s >= 'A' && *p->s <= 'F' ? *p->s - 'A' + 10 : -1;
            if(d < 0) { p->bad = true; return false; }
            v = 16 * v + d;
        }
        if(!n || n > 4 || !v || !take(p, "}")) { p->bad = true; return false; }
        put(e, (uint16_t)v);
        return true;
    }
    if(c == '!' || c == '%' || c == '\'') { put(e, c); p->s++; return true; }
    if(letter(c)) {
        char w[32];
        int n = 0, times = 0;
        while(n < 30 && p->s + n < p->e && (letter(p->s[n]) || (n && (digit(p->s[n]) || p->s[n] == '_')))) { w[n] = p->s[n]; n++; }
        if(n > 1 && p->s + n < p->e && p->s[n] == '(') {
            /* V210CASUI: deriv2( .. deriv9(, derivat3( */
            if(!strncmp(w, "deriv", 5) && ((n == 6 && w[5] >= '2') || (n == 8 && !strncmp(w + 5, "at", 2) && w[7] >= '2')) && digit(w[n - 1])) { times = w[n - 1] - '0'; n--; p->s++; }
            w[n++] = '(';
            w[n] = 0;
            uint16_t code = 0;
            for(int i = 0; i < COUNT(toks); i++) if(!strcmp(toks[i].name, w)) code = toks[i].code;
            expr_t *v[4] = { 0 };
            bool tpl = false;
            for(int i = 0; i < COUNT(tpls); i++) if(!strcmp(tpls[i].name, w)) tpl = true;
            if(tpl) {
                p->s += n;
                bool was = stop_comma, open;
                stop_comma = true;
                int k = args(p, v, 4, &open), pos = e->n;
                stop_comma = was;
                bool done = false;
                if(!p->bad && !strcmp(w, "diff(") && (k == 3 || (k == 2 && one_letter(v[1])))) {
                    put(e, dt_cat_code(w));
                    for(int i = 0; i < k; i++) { if(i) put(e, ','); put_expr(e, v[i]); }
                    if(!open) put(e, ')');
                    done = true;
                }
                for(int i = 0; i < COUNT(tpls) && !done && !p->bad && !open; i++) if(!strcmp(tpls[i].name, w) && tpls[i].n == k) {
                    put_tpl(e, tpls[i].kind, v, k);
                    if(!strcmp(w, "diff2(") && pos < e->n) e->it[pos].code = 2;
                    if(times && pos < e->n) e->it[pos].code = (uint16_t)times;
                    done = true;
                }
                if(!done && !p->bad && code && k == 1) { put(e, code); put_expr(e, v[0]); if(!open) put(e, ')'); done = true; }
                for(int i = 0; i < 4; i++) if(v[i]) m2_free(v[i]);
                if(!done) p->bad = true;
                return done;
            }
            if(!code && n > 3) code = dt_cat_code(w);
            if(code) {
                p->s += n;
                expr_t *in = group(p, false);
                bool end;
                if(!close_(p, &end)) p->bad = true;
                if(!p->bad) { put(e, code); put_expr(e, in); if(!end) put(e, ')'); }
                if(in) m2_free(in);
                return !p->bad;
            }
            if(n > 3 && dcas_name(w, n - 1)) {      /* V210CAS: desolve( is one name, not d, e and solve( */
                for(int i = 0; i < n - 1; i++) { int l = w[i]; put(e, l == 'x' ? 0x90 : l == 'i' ? 0x7F50 : l); }
                p->s += n - 1;
                return true;
            }
        }
        for(int i = 0; i < COUNT(words); i++) if(take(p, words[i].s)) { put(e, words[i].code); return true; }
        p->s++;
        put(e, c == 'x' ? 0x90 : c == 'i' ? 0x7F50 : c);
        return true;
    }
    for(int i = 0; i < COUNT(words); i++) if(take(p, words[i].s)) { put(e, words[i].code); return true; }
    return false;
}

static void power(rd_t *p, expr_t *t)
{
    skip(p);
    expr_t *x = m2_new(NULL, 0, false);
    bool minus = take(p, "-");
    bool group_ = !minus && take(p, "(");
    if(group_) {
        if(x) m2_free(x);
        x = group(p, false);
        if(!take(p, ")")) p->bad = true;
    }
    else if(!x || !operand(p, x)) p->bad = true;
    if(!x) p->bad = true;
    if(!p->bad) {
        if(minus) { expr_t *y = m2_new(NULL, 0, false); if(y) { put(y, 0x87); put_expr(y, x); m2_free(x); x = y; } }
        cursor_t c = { t, t->n };
        int pos = t->n;
        m2_insert_pow(&c, NULL);
        if(pos < t->n && t->it[pos].a && t->it[pos].kind == IT_POW) put_expr(t->it[pos].a, x);
        else p->bad = true;
    }
    if(x) m2_free(x);
}

/* operands with nothing between them, each with its powers */
static expr_t *term(rd_t *p)
{
    expr_t *t = m2_new(NULL, 0, false);
    if(!t) { p->bad = true; return NULL; }
    while(!p->bad && t->n < 600) {
        skip(p);
        if(take(p, "^")) power(p, t);
        else if(!operand(p, t)) break;
    }
    if(t->n >= 600) p->bad = true;
    return t;
}

static expr_t *seq(rd_t *p)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e || p->depth >= 24) { p->bad = true; return e; }
    p->depth++;
    while(!p->bad) {
        skip(p);
        /* x10^3: the ×10 key's own three items */
        if(at(p, "\xc3\x97" "10^")) {
            p->s += 4;
            put(e, 0xE6F4);
            put(e, 0xE6F5);
            p->s++;
            power(p, e);
            continue;
        }
        expr_t *t = term(p);
        while(t && !p->bad && (skip(p), take(p, "/"))) {
            expr_t *d = term(p), *f = m2_new(NULL, 0, false);
            if(!d || !d->n || !f || !t->n) p->bad = true;
            else {
                t = strip(t);
                d = strip(d);
                put_tpl(f, IT_FRAC, (expr_t *[]){ t, d }, 2);
            }
            if(d) m2_free(d);
            if(p->bad) { if(f) m2_free(f); break; }
            m2_free(t);
            t = f;
        }
        if(t) { put_expr(e, t); m2_free(t); }
        if(p->bad || p->s >= p->e) break;
        if(at(p, "\xc3\x97" "10^")) continue;
        if(*p->s == ',' && stop_comma) break;
        bool found = false;
        for(int i = 0; i < COUNT(ops) && !found; i++) if(take(p, ops[i].s)) { put(e, ops[i].code == '-' && free_before(e, e->n) ? 0x87 : ops[i].code); found = true; }
        if(!found) break;                   /* (a bracket's end, or what the caller doesn't take) */
    }
    p->depth--;
    return e;
}

expr_t *dt_parse(char const *s, int n)
{
    rd_t p = { s, s + n, 0, false };
    stop_comma = false;
    expr_t *e = seq(&p);
    skip(&p);
    if(p.bad || p.s != p.e) { if(e) m2_free(e); return NULL; }
    return e;
}

//--- formula to text --------------------------------------------------------------------------

typedef struct { char *b; int n, size, careful; bool full; } wr_t;

static void ws(wr_t *w, char const *s)
{
    int k = (int)strlen(s);
    if(w->n + k >= w->size) { w->full = true; return; }
    memcpy(w->b + w->n, s, k + 1);
    w->n += k;
}
static void hex(wr_t *w, int code) { char t[10]; snprintf(t, sizeof t, "{%X}", code); ws(w, t); }

static bool free_after(expr_t const *e, int i) { return i == e->n - 1 || (e->it[i + 1].kind == IT_CHAR && (op_code(e->it[i + 1].code) || e->it[i + 1].code == ')')); }
static bool simple(expr_t const *e)
{
    if(!e || !e->n) return false;
    bool num = true;
    for(int i = 0; i < e->n; i++) if(e->it[i].kind != IT_CHAR || !(digit(e->it[i].code) || e->it[i].code == '.')) num = false;
    if(num) return true;
    int len;
    return e->it[0].kind == IT_CHAR && e->n == 1 && dc_name_at(e, 0, &len) >= 0;
}

static void wexpr(wr_t *w, expr_t const *e, int depth);
static void wgroup(wr_t *w, expr_t const *e, int depth)
{
    if(!w->careful && simple(e)) { wexpr(w, e, depth + 1); return; }
    ws(w, "(");
    if(e) wexpr(w, e, depth + 1);
    ws(w, ")");
}

static void wchar(wr_t *w, expr_t const *e, int i, int depth)
{
    int c = e->it[i].code;
    char one[2] = { (char)c, 0 };
    if(w->careful) ws(w, " ");
    if(w->careful == 2 && (m2_opens(c) || c == ')' || c == ',')) { hex(w, c); return; }
    if(m2_opens(c)) {
        if(closing(e, i) < 0 && depth) { hex(w, c); return; }
        if(c == '(') { ws(w, "("); return; }
        for(int k = 0; k < COUNT(toks); k++) if(toks[k].code == c) { ws(w, toks[k].name); return; }
        if(c >= 0xF100) {
            char t[32];
            snprintf(t, sizeof t, "%s", m2_token_text((uint16_t)c));
            if(plain_name(t) && dt_cat_code(t) == c) { ws(w, t); return; }
        }
        hex(w, c);
        return;
    }
    if(c == ')') {                          /* one that closes nothing */
        int d = 0;
        for(int k = 0; k < i; k++) if(e->it[k].kind == IT_CHAR) { if(m2_opens(e->it[k].code) && closing(e, k) >= 0) d++; else if(e->it[k].code == ')' && d) d--; }
        if(d) ws(w, ")"); else hex(w, c);
        return;
    }
    if(c == 0x87 && !free_before(e, i)) { hex(w, c); return; }
    if(c == 0x87) c = '-';
    if(op_code(c)) {
        bool gap = !depth && !w->careful && i && !free_before(e, i) && c != 0xA9 && c != 0xB9 && c != ',';
        if(gap) ws(w, " ");
        for(int k = 0; k < COUNT(ops); k++) if(ops[k].code == c) { ws(w, ops[k].s); break; }
        if(gap || c == ',') ws(w, " ");
        return;
    }
    if(c == 0x90) { ws(w, "x"); return; }
    if(c == 0x7F50) { ws(w, "i"); return; }
    if(c == 'x' || c == 'i') { hex(w, c); return; }
    if(digit(c) || c == '.' || letter(c) || c == '!' || c == '%' || c == '\'' || ((c == '[' || c == ']') && !w->careful)) { ws(w, one); return; }
    for(int k = 0; k < COUNT(words); k++) if(words[k].code == c) { ws(w, words[k].s); return; }
    hex(w, c);
}

static void wexpr(wr_t *w, expr_t const *e, int depth)
{
    for(int i = 0; i < e->n && !w->full; i++) {
        item_t const *it = &e->it[i];
        /* the ×10 key's */
        if(is_char(e, i, 0xE6F4) && is_char(e, i + 1, 0xE6F5) && i + 2 < e->n && e->it[i + 2].kind == IT_POW) { ws(w, "\xc3\x97" "10"); i++; continue; }
        switch(it->kind) {
        case IT_CHAR: wchar(w, e, i, depth); break;
        case IT_POW: {
            ws(w, "^");
            bool touch = i + 1 < e->n && e->it[i + 1].kind == IT_CHAR && (digit(e->it[i + 1].code) || e->it[i + 1].code == '.' || letter(e->it[i + 1].code));
            if(!touch) { wgroup(w, it->a, depth); break; }
            ws(w, "(");
            wexpr(w, it->a, depth + 1);
            ws(w, ")");
            break; }
        case IT_GRID: {
            int cols = it->code & 255, n = (it->code >> 8) * cols;
            ws(w, "[");
            for(int k = 0; k < n; k++) {
                ws(w, k % cols ? "," : "[");
                if(m2_grid_cell(it, k)) wexpr(w, m2_grid_cell(it, k), depth + 1);
                if(k % cols == cols - 1) ws(w, "]");
            }
            ws(w, "]");
            break; }
        case IT_FRAC:
            if(!w->careful && free_before(e, i) && free_after(e, i) && it->a && it->b && it->a->n && it->b->n) {
                wgroup(w, it->a, depth);
                ws(w, "/");
                wgroup(w, it->b, depth);
                break;
            }
            /* fall through */
        default: {
            expr_t const *v[4] = { it->a, it->b, it->c, it->d };
            char const *own = own_tpl(it);
            if(own) {                       /* V210CASUI */
                char t[16];
                snprintf(t, sizeof t, "%s", own);
                if(it->kind == IT_DERIV && it->code >= 2) { int n = (int)strlen(t) - 1; t[n] = (char)('0' + it->code % 10); t[n + 1] = '('; t[n + 2] = 0; }
                ws(w, t);
                for(int a = 0; a < 4; a++) if(v[a]) { if(a) ws(w, ","); wexpr(w, v[a], depth + 1); }
                ws(w, ")");
                break;
            }
            for(int k = 0; k < COUNT(tpls); k++) if(tpls[k].kind == it->kind) {
                bool second = it->kind == IT_DERIV && it->code == 2;
                ws(w, second ? "diff2(" : it->kind == IT_DERIV && one_letter(it->b) ? "diffat(" : tpls[k].name);
                for(int a = 0; a < tpls[k].n; a++) { if(a) ws(w, ","); if(v[a]) wexpr(w, v[a], depth + 1); }
                ws(w, ")");
                break;
            }
            break; }
        }
    }
}

bool dt_same(expr_t const *a, expr_t const *b)
{
    if(!a || !b) return (!a || !a->n) && (!b || !b->n);
    if(a->n != b->n) return false;
    for(int i = 0; i < a->n; i++) {
        item_t const *p = &a->it[i], *q = &b->it[i];
        if(p->kind != q->kind) return false;
        int c = p->code, k = q->code;
        if(p->kind == IT_CHAR && c == '-' && free_before(a, i)) c = 0x87;
        if(q->kind == IT_CHAR && k == '-' && free_before(b, i)) k = 0x87;
        if((p->kind == IT_CHAR || p->kind == IT_GRID) && c != k) return false;
        if((p->kind == IT_DERIV || p->kind == IT_SUM) && (p->code > 1 || q->code > 1 || p->kind == IT_SUM) && c != k) return false;
        if(p->kind != IT_CHAR && !(dt_same(p->a, q->a) && dt_same(p->b, q->b) && dt_same(p->c, q->c) && dt_same(p->d, q->d))) return false;
    }
    return true;
}

int dt_text(expr_t const *e, char *out, int size)
{
    for(int careful = 0; careful < 3; careful++) {
        wr_t w = { out, 0, size, careful, false };
        out[0] = 0;
        wexpr(&w, e, 0);
        if(w.full) return -1;
        expr_t *back = dt_parse(out, w.n);
        bool same = back && dt_same(e, back);
        if(back) m2_free(back);
        if(same) return w.n;
    }
    return -1;
}
