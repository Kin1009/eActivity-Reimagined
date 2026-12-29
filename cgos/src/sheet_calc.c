/* CG100+ (V101SHEET): the Spreadsheet's cells and formulas.

   Measured on OS 02.20 (emulator, 19 Dec 2026; tests/v101sheet_ref):
   - A constant (no "=" in front) is worked out when it is typed and only its value is kept: the edit
     box then shows the value (1 FRAC 3 shows 1⌟3, 2π shows 6.283185307). It may use cells (A1×2),
     read once. An error (Syntax, Math) is shown and the cell is not changed: BACK goes on typing.
   - A formula (=...) is kept as typed and worked out again after every change (Auto Recalculation).
     An error is shown and the formula is kept: the cell shows ERROR. A cell that uses itself, or a
     chain that comes back to it, is "Circular ERROR" (checked before the syntax).
   - Text ("...) is kept as typed after the quote; a formula that uses it is a Syntax ERROR.
   - An empty cell is 0 in a formula.
   - The grid shows a number in at most 6 characters, cut (not rounded): 2/3 is 0.6666, 123456.7 is
     123456, 1234567890123 is 1.2ᴇ12 (vars_element_text, the List and Matrix editors' rule).

   References: a capital letter and a row number (A1 .. Z999), each part fixed by a $ in front
   ($A$1). A range is two of them with ":" (A1:C3), only inside CellSum( and the other Cell
   functions. For the evaluator a reference becomes Cel_(k) and a range two numbers 1000000 + k,
   k = column x 1000 + row (both registered here, so the evaluator itself is unchanged). */
#include "sheet.h"
#include "vars.h"
#include "settings.h"
#include "matrix.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sh_cell_t *sh_cell;
int sh_count;
static int sh_cap;
bool sh_auto = true;

//--- The cells ------------------------------------------------------------------------------

static int place(int at)            /* the first cell at or after at */
{
    int lo = 0, hi = sh_count;
    while(lo < hi) {
        int m = (lo + hi) / 2;
        if(sh_cell[m].at < at) lo = m + 1;
        else hi = m;
    }
    return lo;
}

sh_cell_t *sh_find(int c, int r)
{
    if(c < 0 || c >= SH_COLS || r < 0 || r >= SH_ROWS) return NULL;
    int at = SH_AT(c, r), i = place(at);
    return i < sh_count && sh_cell[i].at == at ? &sh_cell[i] : NULL;
}

/* The cell at (c, r), made empty (kind 0) if there was none; NULL: no room */
static sh_cell_t *make(int c, int r)
{
    sh_cell_t *x = sh_find(c, r);
    if(x) {
        free(x->src);
        x->src = NULL;
        x->n = 0;
        return x;
    }
    if(sh_count >= SH_MAX) return NULL;
    if(sh_count == sh_cap) {
        int cap = sh_cap ? sh_cap * 2 : 64;
        sh_cell_t *p = realloc(sh_cell, cap * sizeof *p);
        if(!p) return NULL;
        sh_cell = p;
        sh_cap = cap;
    }
    int at = SH_AT(c, r), i = place(at);
    memmove(&sh_cell[i + 1], &sh_cell[i], (sh_count - i) * sizeof *sh_cell);
    sh_count++;
    memset(&sh_cell[i], 0, sizeof *sh_cell);
    sh_cell[i].at = at;
    return &sh_cell[i];
}

void sh_erase(int c, int r)
{
    sh_cell_t *x = sh_find(c, r);
    if(!x) return;
    free(x->src);
    int i = x - sh_cell;
    memmove(&sh_cell[i], &sh_cell[i + 1], (sh_count - i - 1) * sizeof *sh_cell);
    sh_count--;
}

void sh_erase_all(void)
{
    for(int i = 0; i < sh_count; i++) free(sh_cell[i].src);
    sh_count = 0;
}

static void set_value(sh_cell_t *x, value_t const *v)
{
    x->v = v->d;
    x->p = 0;
    x->q = 0;
    if(v->exact && v->n == 1 && v->t[0].s == 1 && !v->t[0].pi) { x->p = v->t[0].p; x->q = v->t[0].q; }
    else if(v->exact && v->n == 0) { x->p = 0; x->q = 1; }
}

static value_t get_value(sh_cell_t const *x)
{
    value_t v;
    memset(&v, 0, sizeof v);
    v.d = x->v;
    if(x->q > 0) {
        v.exact = true;
        if(x->p) { v.n = 1; v.t[0].p = x->p; v.t[0].q = x->q; v.t[0].s = 1; }
    }
    return v;
}

bool sh_number(int c, int r, double *v)
{
    sh_cell_t const *x = sh_find(c, r);
    if(!x || x->kind == CK_TEXT || (x->kind == CK_FORM && x->err)) return false;
    *v = x->v;
    return true;
}

//--- References in a formula's text ----------------------------------------------------------

static bool upper(int ch) { return ch >= 'A' && ch <= 'Z'; }
static bool digit(int ch) { return ch >= '0' && ch <= '9'; }

/* A reference at s ($A$1, A1 ...): its length, the column and row (0-based), or 0 */
static int ref_at(char const *s, char const *start, int *c, int *r)
{
    char const *p = s;
    if(p > start && (upper(p[-1]) || (p[-1] >= 'a' && p[-1] <= 'z') || p[-1] == '\x60' || p[-1] == '_'))
        return 0;
    if(*p == '$') p++;
    if(!upper(*p)) return 0;
    *c = *p++ - 'A';
    if(*p == '$') p++;
    if(!digit(*p) || *p == '0') return 0;
    int row = 0, k = 0;
    while(digit(*p) && k < 4) row = row * 10 + (*p++ - '0'), k++;
    if(digit(*p) || row < 1 || row > SH_ROWS || upper(*p) || *p == '$') return 0;
    *r = row - 1;
    return p - s;
}

/* What a formula uses: called for each rectangle (a single cell: c0 = c1, r0 = r1) */
typedef void (*dep_fn)(int c0, int r0, int c1, int r1);

/* ASCII of a formula or constant -> the evaluator's: references and ranges written for it */
static bool rewrite(char const *in, char *out, int size, dep_fn dep)
{
    int n = 0;
    for(char const *s = in; *s; ) {
        int c, r, k = ref_at(s, in, &c, &r), c2, r2, k2;
        char t[40];
        if(k && s[k] == ':' && (k2 = ref_at(s + k + 1, in, &c2, &r2))) {
            if(c2 < c) { int x = c; c = c2; c2 = x; }
            if(r2 < r) { int x = r; r = r2; r2 = x; }
            snprintf(t, sizeof t, "%d,%d", 1000000 + SH_AT(c, r), 1000000 + SH_AT(c2, r2));
            if(dep) dep(c, r, c2, r2);
            s += k + 1 + k2;
        }
        else if(k) {
            snprintf(t, sizeof t, "Cel_(%d)", SH_AT(c, r));
            if(dep) dep(c, r, c, r);
            s += k;
        }
        else if(*s == '$') { s++; continue; }       /* a $ on its own: nothing */
        else { t[0] = *s++; t[1] = 0; }
        int l = strlen(t);
        if(n + l >= size) return false;
        memcpy(out + n, t, l);
        n += l;
    }
    out[n] = 0;
    return true;
}

//--- Working a formula out -------------------------------------------------------------------

static bool bad_ref;            /* a formula used text or an ERROR cell */
enum { ST_NONE, ST_BUSY, ST_DONE };

/* the rectangles a formula uses, gathered by rewrite() */
#define DEPS 32
static int (*deps)[4], ndeps;
static bool deps_full;
static void gather(int c0, int r0, int c1, int r1)
{
    if(ndeps == DEPS) { deps_full = true; return; }
    deps[ndeps][0] = c0; deps[ndeps][1] = r0; deps[ndeps][2] = c1; deps[ndeps][3] = r1;
    ndeps++;
}

/* V110AUDITMATHS: a cell's line, typed linear as on the OS: a fraction mark takes the value on each side of it before
   ÷ and × do (6÷1⌟2 is 12), a power on its left first (2^1⌟2 is 1), and 1⌟2⌟3 is 1 2/3 (all measured) */
static int value_before(char const *t, int i)
{
    int start = i;
    while(1) {
        int j = i;
        if(j > 0 && t[j - 1] == ')') {
            int depth = 0;
            while(j > 0) { j--; if(t[j] == ')') depth++; if(t[j] == '(' && !--depth) break; }
        }
        while(j > 0 && (isalnum((unsigned char)t[j - 1]) || t[j - 1] == '.')) j--;
        if(j == i) return start;
        start = i = j;
        if(j < 2 || t[j - 1] != '^') return start;
        i = j - 1;
    }
}
/* (V110KEYS, measured: one value, 1⌟2π is (1⌟2)π and 1⌟2(3) is 1.5) */
static int value_after(char const *t, int i)
{
    while(t[i] == '~' || t[i] == '-' || t[i] == '+' || t[i] == '$') i++;
    if((t[i] >= '0' && t[i] <= '9') || t[i] == '.') {
        while((t[i] >= '0' && t[i] <= '9') || t[i] == '.') i++;
        return i;
    }
    if(!strncmp(t + i, "pi", 2)) return i + 2;
    if((t[i] == 'e' || (t[i] >= 'A' && t[i] <= 'Z')) && !(t[i + 1] >= 'a' && t[i + 1] <= 'z')) {
        for(i++; t[i] == '$' || (t[i] >= '0' && t[i] <= '9'); ) i++;    /* (a cell: B12, $B$12) */
        return i;
    }
    while(isalnum((unsigned char)t[i]) || t[i] == '.' || t[i] == '_') i++;
    if(t[i] == '(') {
        int depth = 0;
        for(; t[i]; i++) { if(t[i] == '(') depth++; if(t[i] == ')' && !--depth) return i + 1; }
    }
    return i;
}
static void roots_ascii(char *out, int size);
static int powers_after(char const *t, int i);
/* V110KEYS (measured in Spreadsheet and Distribution): powers on one line go left to right, 2^3^2 is 64 (the evaluator's
   own a^(b)^(c), of nested templates, is a^(b^c)): each but the last gets brackets */
/* the whole part of a⌟b⌟c: one value with its powers (2π⌟1⌟6 is 2(π+1⌟6)) */
static int whole_before(char const *t, int i)
{
    int j = i;
    if(j > 0 && t[j - 1] == ')') {
        int depth = 0;
        while(j > 0) { j--; if(t[j] == ')') depth++; if(t[j] == '(' && !--depth) break; }
        while(j > 0 && (isalpha((unsigned char)t[j - 1]) || t[j - 1] == '_')) j--;
    }
    else {
        while(j > 0 && ((t[j - 1] >= '0' && t[j - 1] <= '9') || t[j - 1] == '.' || t[j - 1] == '$')) j--;
        if(j == i || (j > 0 && t[j - 1] >= 'A' && t[j - 1] <= 'Z')) {
            if(j > 0 && t[j - 1] >= 'A' && t[j - 1] <= 'Z') j--;
            else while(j > 0 && isalpha((unsigned char)t[j - 1])) j--;
            while(j > 0 && t[j - 1] == '$') j--;
        }
    }
    return j > 1 && j < i && t[j - 1] == '^' ? whole_before(t, j - 1) : j;
}
/* a value and its powers: 4⌟3² is 4⌟9 */
static int powers_after(char const *t, int i)
{
    int b = value_after(t, i);
    for(int j; b > i && t[b] == '^' && (j = value_after(t, b + 1)) > b + 1; ) b = j;
    return b;
}
/* e^( is a function on one line: e^(1)² is e² (math2d.c writes it as `e() */
static void exp_ascii(char *out, int size)
{
    for(char *m; (m = strstr(out, "`e(")); ) {
        int at = m - out, b = value_after(out, at + 2), len = strlen(out);
        if(len + 3 > size) { m[0] = ' '; return; }
        memmove(out + b + 2, out + b, len - b + 1);
        out[b + 1] = ')';
        memmove(out + at + 4, out + at + 3, b - at - 3);
        memcpy(out + at, "(e^(", 4);
    }
}
static void powers_ascii(char *out, int size)
{
    for(int i = 0; out[i]; i++) {
        if(out[i] != '^') continue;
        int j = i + 1;
        if(out[j] == '~' || out[j] == '-' || out[j] == '+') continue;       /* (a sign takes the powers after it: 4^-1^9 is 4^-(1^9)) */
        int a = value_before(out, i), b = value_after(out, j), len = strlen(out);
        while(!strncmp(out + b, "^(+", 3)) b = value_after(out, b + 1);      /* (² and ⁻¹ go first: 2^3² is 512) */
        if(a == i || b == j || out[b] != '^' || len + 3 > size) continue;
        memmove(out + b + 2, out + b, len - b + 1);
        memmove(out + a + 1, out + a, b - a);
        out[a] = '(';
        out[b + 1] = ')';
        i = b + 1;                              /* (the next ^ is at b + 2) */
    }
    for(char *m; (m = strstr(out, "^(+")); ) memmove(m + 2, m + 3, strlen(m + 2));
}

/* V110AUDITMATHS (measured in Spreadsheet, Statistics, Equation and Financial): after an error the cursor is where the
   reading stopped, as in Calculate; a line that is a value, only not the kind asked for, has it at its end */
void sh_err_cursor(cursor_t *c, expr_t *e)
{
    char a[400];
    m2_to_ascii(e, a, sizeof a);
    *c = (cursor_t){ e, 0 };
    if(strstr(a, "`>")) return;             /* (a store is not done twice) */
    expr_t *res = m2_new(NULL, 0, false);
    value_t keep = ev_ans, v;
    int rc = ev_line(a, res);
    m2_free(res);
    ev_ans = keep;
    if(mat_take_result(&v)) mat_drop(&v);
    bool inner = false;
    int off = rc ? ev_error_at(a, &inner) : -1;
    if(!rc) c->pos = e->n;
    else if(off >= 0 && !m2_ascii_cursor(e, a, off, inner && rc != EV_SYNTAX, c)) *c = (cursor_t){ e, 0 };
}

/* V110KEYS (measured): what the OS writes as a fraction in a cell: a line with the fraction mark, no decimal point,
   and no ÷ of two plain numbers (1⌟3 and 1⌟3÷2, not 1÷3, 6÷4 or 1⌟3+1÷7) */
bool sh_decimal(expr_t const *e)
{
    bool mark = false;
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_FRAC || it->kind == IT_MIXED || (it->kind == IT_CHAR && it->code == 0xBB)) { mark = true; continue; }
        if(it->kind != IT_CHAR) continue;
        if(it->code == '.') return true;
        if(it->code != 0xB9) continue;
        int a = i - 1, b = i + 1;
        while(a >= 0 && e->it[a].kind == IT_CHAR && e->it[a].code >= '0' && e->it[a].code <= '9') a--;
        while(b < e->n && e->it[b].kind == IT_CHAR && e->it[b].code >= '0' && e->it[b].code <= '9') b++;
        bool l = a >= 0 && a < i && (e->it[a].kind == IT_FRAC || (e->it[a].kind == IT_CHAR && (e->it[a].code == 0xBB || e->it[a].code == ')')));
        bool r = b < e->n && (e->it[b].kind == IT_FRAC || (e->it[b].kind == IT_CHAR && (e->it[b].code == 0xBB || e->it[b].code == '(')));
        if(!l && !r) return true;
    }
    return !mark;
}

void sh_ascii(expr_t const *e, char *out, int size)
{
    /* V110KEYS (measured): a digit straight after a bracket or a ² is a Syntax ERROR, before a fraction or ×10 too */
    for(int i = 1; i < e->n; i++) {
        int p = e->it[i - 1].kind == IT_CHAR ? e->it[i - 1].code : 0, d = e->it[i].kind == IT_CHAR ? e->it[i].code : 0;
        if(((d >= '0' && d <= '9') || d == '.') && (p == ')' || p == 0xE5C2 || p == 0xE5CA)) { snprintf(out, size, ")"); return; }
    }
    /* V110KEYS (measured): ×10 with no number before it is a Syntax ERROR */
    for(int i = 0; i < e->n && !os_extras && !set_x10_sci(); i++) {      /* (×10 Key on Sci Notation: ×10 3 alone is 1000) */
        if(e->it[i].kind != IT_CHAR || e->it[i].code != 0x0F) continue;
        int p = i ? e->it[i - 1].code : 0;
        int j = i - 1;                          /* (2×10 2×10 2 is one too) */
        while(j >= 0 && e->it[j].kind == IT_CHAR && e->it[j].code >= '0' && e->it[j].code <= '9') j--;
        if(!i || e->it[i - 1].kind != IT_CHAR || !((p >= '0' && p <= '9') || p == '.')
            || (j >= 0 && e->it[j].kind == IT_CHAR && e->it[j].code == 0x0F)) { snprintf(out, size, ")"); return; }
    }
    m2_frac_mark = true;
    m2_to_ascii(e, out, size);
    m2_frac_mark = false;
    char *m;
    while((m = strstr(out, "^-"))) m[1] = '~';      /* 2^-3 */
    while((m = strstr(out, "`/-"))) m[2] = '~';     /* (V110KEYS, measured: 5⌟-2) */
    exp_ascii(out, size);
    roots_ascii(out, size);
    while((m = strstr(out, "`/"))) {
        while(m[2] == '~') {                    /* (V110KEYS, measured: a sign takes the fraction after it: 2⌟-2⌟4 is 2⌟-(2⌟4)) */
            int b = powers_after(out, m - out + 2);
            if(strncmp(out + b, "`/", 2)) break;
            m = out + b;
        }
        int at = m - out, a = value_before(out, at), b = powers_after(out, at + 2), c = b;
        if(a == at || b == at + 2) { m[0] = ' '; continue; }       /* a side missing: Syntax ERROR */
        bool mixed = out[b] == '`' && out[b + 1] == '/' && (c = powers_after(out, b + 2)) > b + 2;
        if(mixed && out[c] == '`') { m[0] = ' '; continue; }        /* (1⌟2⌟3⌟4) */
        if(mixed) a = whole_before(out, at);
        bool named = mixed && !(out[a] >= '0' && out[a] <= '9') && out[a] != '.';   /* a whole part under 0 counts down: mixed( */
        char t[400];
        snprintf(t, sizeof t, "%s", out + at + 2);
        int n1 = b - at - 2, len = strlen(out);
        if(len + 10 >= size || len >= (int)sizeof t) { m[0] = ' '; continue; }
        if(named) {
            memmove(out + a + 6, out + a, at - a);
            memcpy(out + a, "mixed(", 6);
            int n = at + 6;
            out[n++] = ',';
            memcpy(out + n, t, n1); n += n1;
            out[n++] = ',';
            memcpy(out + n, t + (b - at), c - b - 2); n += c - b - 2;
            out[n++] = ')';
            strcpy(out + n, t + (c - at - 2));
            continue;
        }
        /* (( a )/( b )), or (( a )+( b )/( c )) */
        memmove(out + a + 2, out + a, at - a);
        out[a] = out[a + 1] = '(';
        int n = at + 2;
        out[n++] = ')'; out[n++] = mixed ? '+' : '/'; out[n++] = '(';
        memcpy(out + n, t, n1); n += n1;
        if(mixed) {
            out[n++] = ')'; out[n++] = '/'; out[n++] = '(';
            memcpy(out + n, t + (b - at), c - b - 2); n += c - b - 2;
        }
        out[n++] = ')'; out[n++] = ')';
        strcpy(out + n, t + (c - at - 2));
    }
    powers_ascii(out, size);
}

/* V110AUDITMATHS: 3 x-th root 8: the value on its left as for a fraction, one value on its right (2^3 root 8 is 8^(1/8), 3 root 2^3 is
   (3 root 2)^3, measured) */
static void roots_ascii(char *out, int size)
{
    char *m;
    while((m = strstr(out, "`v"))) {
        int at = m - out, a = value_before(out, at), b = powers_after(out, at + 2), len = strlen(out);     /* (3ˣ√-5^0 is -1) */
        char t[400];
        if(a == at || b == at + 2 || len + 8 >= size || len >= (int)sizeof t) { m[0] = ' '; continue; }
        memcpy(t, out, len + 1);
        snprintf(out + a, size - a, "(root(");
        int n = a + 6;
        memcpy(out + n, t + a, at - a); n += at - a;
        out[n++] = ',';
        memcpy(out + n, t + at + 2, b - at - 2); n += b - at - 2;
        out[n++] = ')'; out[n++] = ')';
        strcpy(out + n, t + b);
    }
}

static bool source_ascii(sh_cell_t const *x, char *out, int size)
{
    expr_t *e = vars_unpack_expr(x->src, x->n);
    if(!e) return false;
    sh_ascii(e, out, size);
    m2_free(e);
    return true;
}

/* The evaluator on t: EV_OK and *v, or the error */
static int evaluate(char const *t, value_t *v)
{
    expr_t *out = m2_new(NULL, 0, false);
    bad_ref = false;
    ev_reason = NULL;
    int rc = ev_line(t, out);
    m2_free(out);
    if(rc == EV_OK && bad_ref) rc = EV_SYNTAX;
    if(rc == EV_OK) {
        *v = ev_ans;
        if(v->kind) rc = EV_SYNTAX;
        else if(v->im != 0) rc = EV_NONREAL;
        else if(!(fabs(v->d) < 1e100)) rc = EV_MATH;
    }
    return rc;
}

static void compute(sh_cell_t *x)
{
    char a[400], t[800];
    int d[DEPS][4];
    x->state = ST_BUSY;
    x->err = EV_SYNTAX;
    if(!source_ascii(x, a, sizeof a)) { x->state = ST_DONE; return; }
    char const *f = a[0] == '=' ? a + 1 : a;
    int (*keep)[4] = deps, nkeep = ndeps;
    deps = d; ndeps = 0; deps_full = false;
    bool ok = rewrite(f, t, sizeof t, gather) && !deps_full;
    int nd = ndeps;
    deps = keep; ndeps = nkeep;
    if(!ok) { x->state = ST_DONE; return; }
    int err = 0;
    for(int k = 0; k < nd; k++)
        for(int i = 0; i < sh_count; i++) {
            sh_cell_t *y = &sh_cell[i];
            int c = SH_COL(y->at), r = SH_ROW(y->at);
            if(c < d[k][0] || c > d[k][2] || r < d[k][1] || r > d[k][3] || y->kind != CK_FORM) continue;
            if(y->state == ST_BUSY) { err = SH_CIRC; continue; }
            if(y->state == ST_NONE) compute(y);
            if(y->err == SH_CIRC) err = SH_CIRC;
        }
    if(err) { x->err = err; x->state = ST_DONE; return; }
    value_t v;
    x->err = evaluate(t, &v);
    if(!x->err) set_value(x, &v);
    x->state = ST_DONE;
}

void sh_recalc(void)
{
    value_t keep = ev_ans;
    for(int i = 0; i < sh_count; i++) sh_cell[i].state = sh_cell[i].kind == CK_FORM ? ST_NONE : ST_DONE;
    work_begin();
    for(int i = 0; i < sh_count; i++)
        if(sh_cell[i].state == ST_NONE) { if(work_stop()) break; compute(&sh_cell[i]); }
    int how = work_end();
    ev_ans = keep;
    if(!how) return;
    /* V200STOP: AC: the cells not worked out say so (their old numbers would be wrong ones); Tools > Recalculate goes on */
    for(int i = 0; i < sh_count; i++)
        if(sh_cell[i].kind == CK_FORM && (sh_cell[i].state != ST_DONE || sh_cell[i].err == EV_STOP)) { sh_cell[i].state = ST_DONE; sh_cell[i].err = EV_STOP; }
    work_break(how, NULL);
}

/* The evaluator's names for references and ranges, and the Catalog's Cell functions */
static value_t cel(value_t const *a, int n)
{
    (void)n;
    int at = (int)a[0].d;
    sh_cell_t const *x = sh_find(SH_COL(at), SH_ROW(at));
    if(!x) return ev_frac(0, 1);
    if(x->kind == CK_TEXT || (x->kind == CK_FORM && x->err)) { bad_ref = true; return ev_frac(0, 1); }
    return get_value(x);
}

/* the cells of the range in a[0], a[1] holding numbers, in vals (at most max); -1: not a range */
static int range_values(value_t const *a, int n, value_t *vals, int max)
{
    if(n != 2 || a[0].d < 1000000 || a[1].d < 1000000) return -1;
    int p = (int)a[0].d - 1000000, q = (int)a[1].d - 1000000, k = 0;
    for(int i = 0; i < sh_count; i++) {
        sh_cell_t const *x = &sh_cell[i];
        int c = SH_COL(x->at), r = SH_ROW(x->at);
        if(c < SH_COL(p) || c > SH_COL(q) || r < SH_ROW(p) || r > SH_ROW(q)) continue;
        if(x->kind == CK_TEXT) continue;
        if(x->kind == CK_FORM && x->err) { bad_ref = true; continue; }
        if(k < max) vals[k] = get_value(x);
        k++;
    }
    return k < max ? k : max;
}

#define RV 1000
static value_t *rv;
static int range(value_t const *a, int n)
{
    if(!rv) rv = malloc(RV * sizeof *rv);
    if(!rv) { ev_fail(EV_MEMORY, NULL); return -1; }
    int k = range_values(a, n, rv, RV);
    if(k < 0) ev_fail(EV_SYNTAX, "A Cell function takes a range of cells, such as A1:A5");
    return k;
}

static value_t cell_sum(value_t const *a, int n)
{
    int k = range(a, n);
    value_t s = ev_frac(0, 1);
    for(int i = 0; i < k; i++) s = ev_add(s, rv[i]);
    return s;
}
static value_t cell_prod(value_t const *a, int n)
{
    int k = range(a, n);
    value_t s = ev_frac(1, 1);
    for(int i = 0; i < k; i++) s = ev_mul(s, rv[i]);
    return s;
}
static value_t cell_mean(value_t const *a, int n)
{
    int k = range(a, n);
    if(k == 0) return ev_fail(EV_MATH, "The range holds no numbers");
    return k < 0 ? ev_real(0) : ev_div(cell_sum(a, n), ev_frac(k, 1));
}
static value_t extreme(value_t const *a, int n, int sign)
{
    int k = range(a, n);
    if(k == 0) return ev_fail(EV_MATH, "The range holds no numbers");
    int best = 0;
    for(int i = 1; i < k; i++) if(sign * (rv[i].d - rv[best].d) > 0) best = i;
    return k < 0 ? ev_real(0) : rv[best];
}
static value_t cell_min(value_t const *a, int n) { return extreme(a, n, -1); }
static value_t cell_max(value_t const *a, int n) { return extreme(a, n, 1); }
static int by_d(void const *x, void const *y)
{
    double a = ((value_t const *)x)->d, b = ((value_t const *)y)->d;
    return a < b ? -1 : a > b;
}
static value_t cell_median(value_t const *a, int n)
{
    int k = range(a, n);
    if(k == 0) return ev_fail(EV_MATH, "The range holds no numbers");
    if(k < 0) return ev_real(0);
    qsort(rv, k, sizeof *rv, by_d);
    if(k % 2) return rv[k / 2];
    return ev_div(ev_add(rv[k / 2 - 1], rv[k / 2]), ev_frac(2, 1));
}
static value_t cell_if(value_t const *a, int n)
{
    (void)n;
    return a[0].d != 0 ? a[1] : a[2];
}

static void registered(void)
{
    static bool done;
    if(done) return;
    done = true;
    ev_register("Cel_(", 1, 1, cel);
    ev_register("CellSum(", 1, 8, cell_sum);
    ev_register("CellProd(", 1, 8, cell_prod);
    ev_register("CellMean(", 1, 8, cell_mean);
    ev_register("CellMin(", 1, 8, cell_min);
    ev_register("CellMax(", 1, 8, cell_max);
    ev_register("CellMedian(", 1, 8, cell_median);
    ev_register("CellIf(", 3, 3, cell_if);
}

//--- Typing into a cell ----------------------------------------------------------------------

static bool first_is(expr_t const *e, int code) { return e->n && e->it[0].kind == IT_CHAR && e->it[0].code == code; }

/* measured: 1 FRAC 3 keeps 1/3 for the edit box, 1 DIV 3 shows 0.3333333333 */
static bool has_frac(expr_t const *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_FRAC || it->kind == IT_MIXED || (it->kind == IT_CHAR && it->code == 0xBB)) return true;
        expr_t const *s[4] = { it->a, it->b, it->c, it->d };
        for(int k = 0; k < 4; k++) if(s[k] && has_frac(s[k])) return true;
    }
    return false;
}

int sh_enter(int c, int r, expr_t const *e)
{
    registered();
    if(m2_empty(e)) return EV_OK;
    if(first_is(e, '"')) {
        char t[200];
        m2_to_linear(e, t, sizeof t);
        int n = strlen(t + 1);
        uint8_t *s = malloc(n + 1);
        sh_cell_t *x = s ? make(c, r) : NULL;
        if(!x) { free(s); return EV_MEMORY; }
        memcpy(s, t + 1, n + 1);
        x->kind = CK_TEXT;
        x->src = s;
        x->n = n;
        x->err = 0;
        if(sh_auto) sh_recalc();
        return EV_OK;
    }
    if(first_is(e, '=')) {
        uint8_t buf[1024];
        int n = vars_pack_expr(e, buf, sizeof buf);
        uint8_t *s = n > 0 ? malloc(n) : NULL;
        sh_cell_t *x = s ? make(c, r) : NULL;
        if(!x) { free(s); return EV_MEMORY; }
        memcpy(s, buf, n);
        x->kind = CK_FORM;
        x->src = s;
        x->n = n;
        if(sh_auto) sh_recalc();
        else {
            value_t keep = ev_ans;
            for(int i = 0; i < sh_count; i++) sh_cell[i].state = ST_DONE;
            x = sh_find(c, r);
            x->state = ST_NONE;
            compute(x);
            ev_ans = keep;
        }
        x = sh_find(c, r);
        return x->err == EV_STOP ? EV_OK : x->err;     /* (stopped: sh_recalc said so) */
    }
    char a[400], t[800];
    sh_ascii(e, a, sizeof a);
    if(!rewrite(a, t, sizeof t, NULL)) return EV_MEMORY;
    value_t keep = ev_ans, v;
    int rc = evaluate(t, &v);
    ev_ans = keep;
    if(rc) return rc;
    sh_cell_t *x = make(c, r);
    if(!x) return EV_MEMORY;
    x->kind = CK_NUM;
    x->err = 0;
    x->frac = has_frac(e);
    set_value(x, &v);
    if(sh_auto) sh_recalc();
    return EV_OK;
}

/* V101SHEET: Tools > Sequence: an expression's value (references allowed), and a constant put in a cell */
int sh_eval(char const *ascii, value_t *v)
{
    registered();
    char t[800];
    if(!rewrite(ascii, t, sizeof t, NULL)) return EV_MEMORY;
    value_t keep = ev_ans;
    int rc = evaluate(t, v);
    ev_ans = keep;
    return rc;
}

int sh_put_value(int c, int r, value_t const *v)
{
    sh_cell_t *x = make(c, r);
    if(!x) return EV_MEMORY;
    x->kind = CK_NUM;
    x->err = 0;
    x->frac = 0;
    set_value(x, v);
    return EV_OK;
}

//--- What a cell shows -----------------------------------------------------------------------

expr_t *sh_edit_expr(sh_cell_t const *x, bool value)
{
    if(!x) return NULL;
    if(x->kind == CK_FORM && !value) return vars_unpack_expr(x->src, x->n);
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t cu = { e, 0 };
    if(x->kind == CK_TEXT) {
        char t[260];
        t[0] = '"';
        memcpy(t + 1, x->src, x->n);
        t[x->n + 1] = 0;
        m2_insert_string(&cu, t);
        return e;
    }
    if(x->kind == CK_FORM && x->err) { m2_insert_string(&cu, "ERROR"); return e; }
    if(x->q > 1 && (x->kind != CK_NUM || x->frac)) {
        char t[64];
        int64_t p = x->p < 0 ? -x->p : x->p;
        snprintf(t, sizeof t, "%s%lld\xbb%lld", x->p < 0 ? "\x87" : "", (long long)p, (long long)x->q);
        m2_insert_string(&cu, t);
        return e;
    }
    ev_show(get_value(x), 2, e);
    return e;
}

void sh_cell_text(sh_cell_t const *x, char *out, int size, bool *left)
{
    *left = false;
    out[0] = 0;
    if(!x) return;
    if(x->kind == CK_TEXT) {
        int n = x->n < size - 1 ? x->n : size - 1;
        memcpy(out, x->src, n);
        out[n] = 0;
        *left = true;
        return;
    }
    if(x->kind == CK_FORM && x->err) { snprintf(out, size, x->err == EV_STOP ? "Break" : "ERROR"); return; }
    vars_element_text(x->v, out, size);
}

//--- References moved: copy and paste, rows and columns inserted or deleted -------------------

typedef struct { int c, r; bool ac, ar, bad; } ref_t;
static bool (*ref_map)(ref_t *f);

static int code_at(expr_t const *e, int j) { return j < e->n && e->it[j].kind == IT_CHAR ? e->it[j].code : 0; }

static bool put_items(expr_t *e, int at, int del, char const *s)
{
    int k = strlen(s), n = e->n - del + k;
    if(n > e->cap) {
        item_t *p = realloc(e->it, n * sizeof *p);
        if(!p) return false;
        e->it = p;
        e->cap = n;
    }
    memmove(&e->it[at + k], &e->it[at + del], (e->n - at - del) * sizeof *e->it);
    for(int i = 0; i < k; i++) {
        memset(&e->it[at + i], 0, sizeof *e->it);
        e->it[at + i].kind = IT_CHAR;
        e->it[at + i].code = (uint8_t)s[i];
    }
    e->n = n;
    return true;
}

static void map_refs(expr_t *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->kind != IT_CHAR) {
            expr_t *s[4] = { it->a, it->b, it->c, it->d };
            for(int k = 0; k < 4; k++) if(s[k]) map_refs(s[k]);
            continue;
        }
        int pc = i ? code_at(e, i - 1) : 0;
        if((pc >= 'A' && pc <= 'Z') || (pc >= 'a' && pc <= 'z')) continue;
        ref_t f = { 0 };
        int j = i;
        if(code_at(e, j) == '$') { f.ac = true; j++; }
        if(!upper(code_at(e, j))) continue;
        f.c = code_at(e, j++) - 'A';
        if(code_at(e, j) == '$') { f.ar = true; j++; }
        int row = 0, k = 0;
        while(digit(code_at(e, j)) && k < 4) row = row * 10 + code_at(e, j++) - '0', k++;
        if(!k || row < 1 || row > SH_ROWS || digit(code_at(e, j)) || upper(code_at(e, j))) continue;
        f.r = row - 1;
        if(!ref_map(&f)) { i = j - 1; continue; }
        char t[16];
        bool cbad = f.c < 0 || f.c >= SH_COLS, rbad = f.r < 0 || f.r >= SH_ROWS;
        char col[4], rw[8];
        if(cbad) strcpy(col, "?"); else { col[0] = 'A' + f.c; col[1] = 0; }
        if(rbad) strcpy(rw, "?"); else snprintf(rw, sizeof rw, "%d", f.r + 1);
        snprintf(t, sizeof t, "%s%s%s%s", f.ac ? "$" : "", col, f.ar ? "$" : "", rw);
        if(!put_items(e, i, j - i, t)) return;
        i += strlen(t) - 1;
    }
}

static int move_dc, move_dr;
static bool move_relative(ref_t *f)
{
    if(!f->ac) f->c += move_dc;
    if(!f->ar) f->r += move_dr;
    return move_dc || move_dr;
}

/* the formula of x with map_refs and ref_map applied, packed again into x */
static bool remap(sh_cell_t *x)
{
    expr_t *e = vars_unpack_expr(x->src, x->n);
    if(!e) return false;
    map_refs(e);
    uint8_t buf[1024];
    int n = vars_pack_expr(e, buf, sizeof buf);
    m2_free(e);
    uint8_t *s = n > 0 ? malloc(n) : NULL;
    if(!s) return false;
    memcpy(s, buf, n);
    free(x->src);
    x->src = s;
    x->n = n;
    return true;
}

bool sh_copy_cell(sh_cell_t const *from, int tc, int tr)
{
    sh_cell_t keep = *from;
    uint8_t *s = NULL;
    if(keep.n) {
        s = malloc(keep.n);
        if(!s) return false;
        memcpy(s, keep.src, keep.n);
    }
    sh_cell_t *x = make(tc, tr);
    if(!x) { free(s); return false; }
    uint16_t at = x->at;
    *x = keep;
    x->at = at;
    x->src = s;
    if(x->kind == CK_FORM) {
        move_dc = tc - SH_COL(keep.at);
        move_dr = tr - SH_ROW(keep.at);
        ref_map = move_relative;
        if(!remap(x)) return false;
    }
    return true;
}

/* Rows (or columns) at and after first moved by d: the cells, and every reference to them */
static int shift_first, shift_d;
static bool shift_rows_ref, shift_cols_ref;
static bool shift_ref(ref_t *f)
{
    int *v = shift_rows_ref ? &f->r : &f->c;
    if(*v < shift_first) return false;
    if(shift_d < 0 && *v < shift_first - shift_d) *v = -1;      /* into the rows deleted: ? */
    else *v += shift_d;
    return true;
}

static bool shift(bool rows, int first, int d)
{
    int lim = rows ? SH_ROWS : SH_COLS;
    for(int i = 0; i < sh_count; i++) {
        int v = rows ? SH_ROW(sh_cell[i].at) : SH_COL(sh_cell[i].at);
        if(d > 0 && v >= first && v + d >= lim) return false;            /* Range ERROR */
    }
    /* the cells deleted go first */
    if(d < 0)
        for(int i = sh_count - 1; i >= 0; i--) {
            int v = rows ? SH_ROW(sh_cell[i].at) : SH_COL(sh_cell[i].at);
            if(v >= first && v < first - d) sh_erase(SH_COL(sh_cell[i].at), SH_ROW(sh_cell[i].at));
        }
    for(int i = 0; i < sh_count; i++) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(rows && r >= first) r += d;
        if(!rows && c >= first) c += d;
        sh_cell[i].at = SH_AT(c, r);
    }
    /* sorted again (the order inside a column or row block is kept: insertion sort) */
    for(int i = 1; i < sh_count; i++) {
        sh_cell_t t = sh_cell[i];
        int j = i;
        while(j > 0 && sh_cell[j - 1].at > t.at) { sh_cell[j] = sh_cell[j - 1]; j--; }
        sh_cell[j] = t;
    }
    shift_first = first; shift_d = d; shift_rows_ref = rows; shift_cols_ref = !rows;
    ref_map = shift_ref;
    for(int i = 0; i < sh_count; i++) if(sh_cell[i].kind == CK_FORM) remap(&sh_cell[i]);
    if(sh_auto) sh_recalc();
    return true;
}
bool sh_shift_rows(int r, int d, int n) { (void)n; return shift(true, r, d); }
bool sh_shift_cols(int c, int d, int n) { (void)n; return shift(false, c, d); }

//--- Saved in CG100P.VAR ---------------------------------------------------------------------

void sh_pack_cells(vpack_t *w)
{
    vp_u16(w, sh_count);
    for(int i = 0; i < sh_count; i++) {
        sh_cell_t const *x = &sh_cell[i];
        vp_u16(w, x->at); vp_u8(w, x->kind); vp_u8(w, x->err | (x->frac ? 0x80 : 0)); vp_d(w, x->v);
        vp_d(w, (double)x->p); vp_d(w, (double)x->q);
        vp_u16(w, x->n);
        if(x->n) vp_bytes(w, x->src, x->n);
    }
}

bool sh_unpack_cells(vread_t *r)
{
    int n = vr_u16(r);
    if(n > SH_MAX) return false;
    sh_erase_all();
    for(int i = 0; i < n && !r->bad; i++) {
        int at = vr_u16(r), kind = vr_u8(r), err = vr_u8(r);
        double v = vr_d(r), p = vr_d(r), q = vr_d(r);
        int len = vr_u16(r);
        uint8_t *s = len ? malloc(len) : NULL;
        if(len && (!s || !vr_bytes(r, s, len))) { free(s); return false; }
        if(SH_COL(at) >= SH_COLS || SH_ROW(at) >= SH_ROWS || kind < CK_NUM || kind > CK_TEXT) { free(s); return false; }
        sh_cell_t *x = make(SH_COL(at), SH_ROW(at));
        if(!x) { free(s); return false; }
        x->kind = kind; x->err = err & 0x7F; x->frac = err >> 7; x->v = v; x->p = (int64_t)p; x->q = (int64_t)q;
        x->src = s; x->n = len;
    }
    return !r->bad;
}

void sh_ready(void) { registered(); }
sh_cell_t *sh_make(int c, int r) { return make(c, r); }
