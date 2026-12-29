/* V210DOC: a document's lines: what each is, what it needs, what comes out (doc.h; docs/documents.md).

   - A name is a letter, or a letter and a number (V1). Capitals and small letters are the same name, as on the keys.
   - A line takes a name from the nearest line above that gives it a value, else from the first below. So lines may stand in any
     order, and "n = n+1" under "n = 3" is 4. What needs itself is said to be circular; a name without a value is said too: the
     calculator's own A to Z are never used, a document says the same on every calculator.
   - Each line keeps a mark of what it was worked out from (in). dc_update goes through all lines in the order they need each
     other and works out only those whose mark is another one now.
   - The evaluator's letters are lent for one line at a time and put back (dc_begin, dc_end). */
#include "os.h"
#include "math2d.h"
#include "eval.h"
#include "cas.h"
#include "parts.h"
#include "doc.h"
#include <math.h>
#include "doc_cas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NUMS   1002                     /* a letter alone, and with 0 to 999 */
#define N_X    (26 * NUMS)
#define N_ANS  (29 * NUMS)               /* Ans: the answer of the line above that has one */

//--- names ------------------------------------------------------------------------------------

static bool is_char(expr_t const *e, int i, int code) { return i >= 0 && i < e->n && e->it[i].kind == IT_CHAR && e->it[i].code == code; }
/* the evaluator's number of a letter (ev_vars), or -1 */
static int letter_of(int c)
{
    if(c == 0x90 || c == 'X') return 26;
    if(c == 0xE647) return 27;
    if(c >= 'A' && c <= 'Z') return c - 'A';
    if(c >= 'a' && c <= 'z' && c != 'e' && c != 'i' && c != 'x') return c - 'a';
    return -1;
}
static uint16_t code_of(int letter) { return letter == 26 ? 0x90 : letter == 27 ? 0xE647 : (uint16_t)('A' + letter); }
static int digit_at(expr_t const *e, int i)
{
    if(i >= e->n || e->it[i].kind != IT_CHAR) return -1;
    int c = e->it[i].code;
    return c >= '0' && c <= '9' ? c - '0' : -1;
}
int dc_name_at(expr_t const *e, int i, int *len)
{
    if(i < 0 || i >= e->n || e->it[i].kind != IT_CHAR) return -1;
    int l = letter_of(e->it[i].code), k = i + 1, v = 0;
    if(l < 0) return -1;
    while(digit_at(e, k) >= 0) v = (10 * v + digit_at(e, k++)) % 1000;
    *len = k - i;
    return l * NUMS + (k > i + 1 ? v + 1 : 0);
}
void dc_name_text(int name, char *out)
{
    int l = name / NUMS, d = name % NUMS, n = 0;
    if(name == N_ANS) { strcpy(out, "Ans"); return; }
    if(l == 27) { out[n++] = (char)0xE6; out[n++] = 0x47; }
    else out[n++] = l == 26 ? 'x' : (char)m2_shown_letter('A' + l);
    if(d) n += snprintf(out + n, 5, "%d", d - 1);
    out[n] = 0;
}

//--- reading a line ---------------------------------------------------------------------------

void dc_free_line(dline_t *d)
{
    live_t *l = d->l;
    free(d->s);
    d->s = NULL;
    d->l = NULL;
    if(!l) return;
    if(l->e) m2_free(l->e);
    for(int i = 0; i < 3; i++) if(l->r[i]) m2_free(l->r[i]);
    for(int i = 0; i < DOC_ROOTS; i++) if(l->res[i]) m2_free(l->res[i]);
    if(l->val) m2_free(l->val);
    free(l->t[0]); free(l->t[1]); free(l->dep); free(l->from); free(l->tab);
    free(l);
}

/* word in s[0..n), or -1; last: the last one (no formula has these words between spaces, inside brackets or not) */
static int find(char const *s, int n, char const *word, bool last)
{
    int k = (int)strlen(word), at = -1;
    for(int i = 0; i + k <= n && (last || at < 0); i++) if(!memcmp(s + i, word, k)) at = i;
    return at;
}
static void trim(char const **s, int *n)
{
    while(*n > 0 && (**s == ' ' || **s == '\t')) { (*s)++; (*n)--; }
    while(*n > 0 && ((*s)[*n - 1] == ' ' || (*s)[*n - 1] == '\t')) (*n)--;
}
static char *piece(char const *s, int n)
{
    trim(&s, &n);
    char *t = malloc(n + 1);
    if(t) { memcpy(t, s, n); t[n] = 0; }
    return t;
}
static expr_t *formula(char const *s, int n) { trim(&s, &n); return n > 0 ? dt_parse(s, n) : NULL; }
static bool starts(char const **s, int *n, char const *w)
{
    int k = (int)strlen(w);
    if(*n < k || memcmp(*s, w, k)) return false;
    *s += k; *n -= k;
    return true;
}

static bool need(live_t *l, int name)
{
    for(int i = 0; i < l->ndep; i++) if(l->dep[i] == name) return true;
    if(l->ndep % 8 == 0) {
        int16_t *d = realloc(l->dep, (l->ndep + 8) * sizeof *d);
        if(!d) return false;
        l->dep = d;
        int32_t *f = realloc(l->from, (l->ndep + 8) * sizeof *f);
        if(!f) return false;
        l->from = f;
    }
    l->from[l->ndep] = -1;
    l->dep[l->ndep++] = (int16_t)name;
    return true;
}
/* the names in items from.. of e; own: letters that are the formula's own there (a bit each: the x of an integral ...) */
static bool names(live_t *l, expr_t const *e, int from, uint32_t own)
{
    if(!e) return true;
    for(int i = from; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR) {
            int len, nm = dc_name_at(e, i, &len);
            if(it->code == '.') l->dec = true;
            if(it->code == TOK_ANS && !need(l, N_ANS)) return false;
            if(nm < 0) continue;
            if(!(nm % NUMS == 0 && (own >> nm / NUMS & 1)) && !need(l, nm)) return false;
            i += len - 1;
            continue;
        }
        uint32_t in = own;
        int len;
        expr_t const *box = m2_own_letter(it), *part[4] = { it->a, it->b, it->c, it->d };
        if((it->kind == IT_INTEG || it->kind == IT_DERIV) && !box) in |= 1u << 26;
        if(box && dc_name_at(box, 0, &len) >= 0) in |= 1u << dc_name_at(box, 0, &len) / NUMS;
        for(int k = 0; k < 4; k++) if(!names(l, part[k], 0, !k || part[k] == box ? in : own)) return false;
    }
    return true;
}

static uint32_t stamp;                  /* every line read and every new answer has its own number */

static void bad(live_t *l, char const *why) { l->kind = DL_BAD; snprintf(l->why, sizeof l->why, "%s", why); }

/* what stands after "= " */
static bool read_live(live_t *l, char const *s, int n)
{
    trim(&s, &n);
    l->name = l->param = l->want = -1;
    l->out = l->in = 0;
    if(!n) { bad(l, "Nothing to work out"); return true; }
    if(n == 7 && (!memcmp(s, "degrees", 7) || !memcmp(s, "radians", 7))) { l->kind = DL_ANGLE; l->yes = s[0] == 'r'; return true; }
    if(n == 7 && !memcmp(s, "letters", 7)) { l->kind = DL_CAS; return true; }
    l->kind = DL_SUM;
    if(starts(&s, &n, "assume ")) l->kind = DL_ASSUME;
    else if(starts(&s, &n, "solve ")) l->kind = DL_SOLVE;
    else if(starts(&s, &n, "graph ")) l->kind = DL_GRAPH;
    else if(starts(&s, &n, "table ")) l->kind = DL_TABLE;
    else if(starts(&s, &n, "if ")) {
        int c = find(s, n, ":", false), b = find(s, n, "|", false);
        l->kind = DL_IF;
        l->t[0] = c < 0 ? NULL : piece(s + c + 1, (b > c ? b : n) - c - 1);
        l->t[1] = b > c && c >= 0 ? piece(s + b + 1, n - b - 1) : piece("", 0);
        if(c < 0) { bad(l, "After if: a comparison, a colon, what to say"); return true; }
        n = c;
    }
    /* how the answer is written */
    int k = find(s, n, " to ", true);
    if(l->kind != DL_IF && k >= 0 && n - k >= 8 && (!memcmp(s + n - 3, " sf", 3) || !memcmp(s + n - 3, " dp", 3))) {
        int v = 0, i = k + 4;
        while(i < n - 3 && s[i] >= '0' && s[i] <= '9' && v < 100) v = 10 * v + s[i++] - '0';
        if(i == n - 3 && v <= 12 && (v || s[n - 2] == 'd')) { l->as = s[n - 2] == 's' ? AS_SF : AS_DP; l->asn = (uint8_t)v; n = k; }
    }
    else if(n > 11 && !memcmp(s + n - 11, " as decimal", 11)) { l->as = AS_DEC; n -= 11; }
    /* from .. to .. step .. */
    int f = find(s, n, " from ", false);
    if(f >= 0) {
        char const *r = s + f + 6;
        int m = n - f - 6, t = find(r, m, " to ", false), p = find(r, m, " step ", false);
        if(t < 0) { bad(l, "After from: a number, to, a number"); return true; }
        l->r[0] = formula(r, t);
        l->r[1] = formula(r + t + 4, (p > t ? p : m) - t - 4);
        if(p > t) l->r[2] = formula(r + p + 6, m - p - 6);
        if(!l->r[0] || !l->r[1] || (p > t && !l->r[2])) { bad(l, "Can't read the numbers after from"); return true; }
        n = f;
    }
    if(l->kind == DL_SOLVE && (k = find(s, n, " for ", true)) >= 0) {
        expr_t *w = formula(s + k + 5, n - k - 5);
        int len = 0, nm = w ? dc_name_at(w, 0, &len) : -1;
        if(nm >= 0 && len == w->n) l->want = (int16_t)nm;
        if(w) m2_free(w);
        if(l->want < 0) { bad(l, "After for: one letter"); return true; }
        n = k;
    }
    l->e = formula(s, n);
    if(!l->e || !l->e->n) { bad(l, "Can't read this formula"); return true; }
    /* u = 5, f(x) = x^2 */
    int len, nm = dc_name_at(l->e, 0, &len), eq = 0;
    uint32_t own = 0;
    for(int i = 0; i < l->e->n; i++) if(is_char(l->e, i, '=')) eq++;
    if(l->kind == DL_SUM && nm >= 0 && eq == 1) {
        int plen, pn = is_char(l->e, len, '(') ? dc_name_at(l->e, len + 1, &plen) : -1;
        if(is_char(l->e, len, '=')) { l->kind = DL_DEF; l->name = (int16_t)nm; l->rhs = len + 1; }
        else if(pn >= 0 && pn % NUMS == 0 && is_char(l->e, len + 1 + plen, ')') && is_char(l->e, len + 2 + plen, '=')) {
            l->kind = DL_FN; l->name = (int16_t)nm; l->param = (int16_t)pn; l->rhs = len + 3 + plen;
            own = 1u << pn / NUMS;
        }
        if(l->kind != DL_SUM && l->rhs >= l->e->n) { bad(l, "Nothing after ="); return true; }
    }
    if(l->kind == DL_SOLVE && eq != 1) { bad(l, "An equation needs one ="); return true; }
    if(l->kind == DL_SUM || l->kind == DL_DEF || l->kind == DL_IF)
        for(int i = l->rhs; i < l->e->n; i++) if(l->e->it[i].kind == IT_CHAR) {
            int c = l->e->it[i].code;
            if(c == '=' || c == '<' || c == '>' || (c >= 0x10 && c <= 0x12)) l->relation = l->rel = true;
        }
    if(l->kind == DL_IF && !l->relation) { bad(l, "After if: a comparison such as p<0.05"); return true; }
    if(l->kind == DL_GRAPH || l->kind == DL_TABLE) {
        l->nfn = 1;
        int d = 0;
        for(int i = 0; i < l->e->n; i++) {
            if(l->e->it[i].kind != IT_CHAR) continue;
            if(m2_opens(l->e->it[i].code)) d++;
            else if(l->e->it[i].code == ')' && d) d--;
            else if(l->e->it[i].code == ',' && !d) l->nfn++;
        }
        if(l->nfn > DOC_FNS) { bad(l, "Four functions at most"); return true; }
    }
    if(!names(l, l->e, l->rhs, own)) return false;
    bool dot = l->dec;                      /* (a decimal in from .. to is none in the answer) */
    for(int i = 0; i < 3; i++) if(!names(l, l->r[i], 0, 0)) return false;
    l->dec = dot;
    return true;
}

bool dc_read(dline_t *d, char *s)
{
    d->s = s;
    d->l = NULL;
    d->h = 0;
    if(s[0] != '=' || s[1] != ' ') return true;
    live_t *l = d->l = calloc(1, sizeof *l);
    if(!l) return false;
    bool r = strlen(s) <= DOC_LINE ? read_live(l, s + 2, (int)strlen(s) - 2) : (bad(l, "This line is too long"), true);
    l->out = ++stamp;
    return r;
}

//--- the names a line needs, put in ------------------------------------------------------------

static doc_t *dd;
static char *why;                       /* where a reason goes (72 bytes) */
static bool failed;
static int slot[29];                    /* the line whose value each of the evaluator's letters has now; -1 free, -2 the formula's own */
static uint32_t inner;                  /* letters some sum or function has for its own: never lent to another name */
static bool as_text;                    /* the symbolic maths reads values, not letters */

static void fail_(char const *t) { if(!failed) snprintf(why, 72, "%s", t); failed = true; }
static void fail_name(char const *fmt, int name)
{
    char t[72], nm[8];
    dc_name_text(name, nm);
    snprintf(t, sizeof t, fmt, nm);
    fail_(t);
}
static void put(expr_t *e, uint16_t code) { cursor_t c = { e, e->n }; m2_insert_char(&c, code); }
static void put_expr(expr_t *e, expr_t const *src) { cursor_t c = { e, e->n }; if(src && src->n) m2_insert_expr(&c, src); }

/* a value as the symbolic maths reads it */
static void put_value(expr_t *o, value_t const *v)
{
    expr_t *t = m2_new(NULL, 0, false);
    if(!t) { fail_("Not enough memory"); return; }
    if(v->exact) ev_show(*v, 1, t);
    else {
        char s[48];
        ev_num_text(v->d, 14, '-', s, sizeof s);
        for(char *c = s; *c; c++) {
            if(*c != 'E') { put(t, (uint8_t)*c); continue; }
            cursor_t cu = { t, t->n };
            m2_insert_string(&cu, "\xa9" "10");
            m2_insert_pow(&cu, c + 1);
            break;
        }
    }
    put(o, '(');
    put_expr(o, t);
    put(o, ')');
    m2_free(t);
}

typedef struct bind { int name; expr_t const *with; uint32_t has; struct bind const *up; } bind_t;    /* a function's letter, and what stands for it; NULL: itself */

static uint32_t letters_in(expr_t const *e)
{
    uint32_t m = 0;
    for(int i = 0; e && i < e->n; i++) {
        item_t const *it = &e->it[i];
        int l = it->kind == IT_CHAR ? letter_of(it->code) : -1;
        if(l >= 0) m |= 1u << l;
        if(it->kind != IT_CHAR) m |= letters_in(it->a) | letters_in(it->b) | letters_in(it->c) | letters_in(it->d);
    }
    return m;
}

/* the letters in e that are nobody's: not a sum's own, not an integral's x */
static uint32_t free_letters(expr_t const *e, uint32_t own)
{
    uint32_t m = 0;
    for(int i = 0; e && i < e->n; i++) {
        item_t const *it = &e->it[i];
        int l = it->kind == IT_CHAR ? letter_of(it->code) : -1;
        if(l >= 0) m |= 1u << l;
        if(it->kind == IT_CHAR) continue;
        expr_t const *box = m2_own_letter(it), *part[4] = { it->a, it->b, it->c, it->d };
        uint32_t in = box ? letters_in(box) : it->kind == IT_INTEG || it->kind == IT_DERIV ? 1u << 26 : 0;
        for(int k = 0; k < 4; k++) m |= free_letters(part[k], !k || part[k] == box ? in : 0);
    }
    return m & ~own;
}

static int from_line(int line, int name)
{
    live_t const *l = dd->ln[line].l;
    for(int i = 0; i < l->ndep; i++) if(l->dep[i] == name) return l->from[i];
    return -1;
}
static int size_now;
static bool ans_line(live_t const *l) { return l && (l->kind == DL_SUM || l->kind == DL_DEF || l->kind == DL_SOLVE) && !l->relation; }
/* items a..b-1 of e, as line has them, with every name's value: a letter lent for it, or the value itself */
static expr_t *inst(expr_t const *e, int a, int b, int line, bind_t const *bi, int depth)
{
    expr_t *o = m2_new(NULL, 0, false);
    if(!o || depth > 30) { fail_(o ? "Too many functions inside each other" : "Not enough memory"); return o; }
    for(int i = a; i < b && !failed; i++) {
        item_t const *it = &e->it[i];
        if(++size_now > 3000) { fail_("Too long with everything put in"); break; }
        if(it->kind == IT_GRID && !dd->cas) { fail_("A matrix can't be used here"); break; }
        if(it->kind == IT_GRID) {            /* (whether it can is the engine's to say) */
            expr_t *one = m2_copy_range(e, i, i + 1);
            for(int k = 0, n = (it->code >> 8) * (it->code & 255); one && one->n && k < n && !failed; k++) {
                expr_t *cell = m2_grid_cell(&one->it[0], k), *x = cell ? inst(cell, 0, cell->n, line, bi, depth + 1) : NULL;
                if(x) { m2_clear(cell); put_expr(cell, x); m2_free(x); }
            }
            if(one) { put_expr(o, one); m2_free(one); }
            continue;
        }
        if(it->kind != IT_CHAR) {
            expr_t *one = m2_copy_range(e, i, i + 1);
            if(!one || !one->n) { fail_("Not enough memory"); if(one) m2_free(one); break; }
            expr_t *s[4] = { one->it[0].a, one->it[0].b, one->it[0].c, one->it[0].d };
            bind_t own = { -1, NULL, 0, bi };
            int len;
            expr_t const *box = m2_own_letter(&one->it[0]);
            if((it->kind == IT_INTEG || it->kind == IT_DERIV) && !box) own.name = N_X;
            if(box) { own.name = dc_name_at(box, 0, &len); if(own.name >= 0) own.name -= own.name % NUMS; }
            for(int k = 0; k < 4 && !failed; k++) if(s[k]) {
                bool in = own.name >= 0 && (k == 0 || s[k] == box);
                expr_t *x = inst(s[k], 0, s[k]->n, line, in ? &own : bi, depth + 1);
                m2_clear(s[k]);
                if(x) { put_expr(s[k], x); m2_free(x); }
            }
            put_expr(o, one);
            m2_free(one);
            continue;
        }
        int letters = 0, call = dd->cas ? dcas_call(e, i, &letters) : 0;
        if(call && letters) {                /* diff(f,x): that x is a letter, whatever x is on the page */
            enum { OWN = 6 };
            bind_t own[OWN];
            int j = i + call, d = 1, k = 0, commas = 0, from = j;
            for(; j <= b; j++) {
                bool end = j == b, grid = !end && e->it[j].kind != IT_CHAR;
                int c = end || grid ? 0 : e->it[j].code;
                if(!end && (m2_opens(c) || c == '[')) d++;
                if(c == ']' && d > 1) d--;
                if(end || (c == ')' && d == 1) || (c == ',' && d == 1)) {
                    /* one letter, or a list of them: [x,y] */
                    int const list = from < j && is_char(e, from, '[') && is_char(e, j - 1, ']');
                    for(int q = from + list, nl, nn; (letters >> commas & 1) && q < j - list && k < OWN; q += nl + 1) {
                        nn = dc_name_at(e, q, &nl);
                        if(nn < 0 || nn % NUMS || (q + nl != j - list && !(list && is_char(e, q + nl, ',')))) break;
                        own[k] = (bind_t){ nn, NULL, 0, k ? &own[k - 1] : bi };
                        k++;
                    }
                    if(commas < 7) commas++;
                    from = j + 1;
                }
                if(end || (c == ')' && --d == 0)) break;
            }
            expr_t *one = m2_copy_range(e, i, i + call), *in = k ? inst(e, i + call, j, line, &own[k - 1], depth + 1) : NULL;
            if(one) { put_expr(o, one); m2_free(one); }
            if(in) { put_expr(o, in); m2_free(in); i = j - 1; }
            else i += call - 1;
            continue;
        }
        if(call) { expr_t *one = m2_copy_range(e, i, i + call); if(one) { put_expr(o, one); m2_free(one); } i += call - 1; continue; }
        int len = 1, nm = it->code == TOK_ANS ? N_ANS : dc_name_at(e, i, &len);
        if(nm < 0) {
            int c = it->code;
            if(c == TOK_LIST || c == 0xE6F1 || (c >= 0xD000 && c < 0xE000)) fail_("Lists and app values can't be used here");
            else if(c == 0xE691) fail_("To give a letter a value: A=5");
            else put(o, (uint16_t)c);
            continue;
        }
        bind_t const *w = bi;
        while(w && w->name != nm) w = w->up;
        if(w) {
            if(!w->with) put(o, code_of(nm / NUMS));
            else {
                for(bind_t const *q = bi; q != w; q = q->up) if(!q->with && q->name >= 0 && (w->has >> q->name / NUMS & 1)) fail_("Too involved: work out the inside first");
                put(o, '('); put_expr(o, w->with); put(o, ')');
            }
            i += len - 1;
            continue;
        }
        int at = from_line(line, nm);
        if(at == -2) {                      /* an equation's unknown, a graph's letter: x there, whatever it is called */
            bool solve = dd->ln[line].l->kind == DL_SOLVE;
            for(bind_t const *q = bi; q && !solve; q = q->up) if(!q->with && q->name == N_X) fail_("Too involved: use x along the graph");
            put(o, solve ? code_of(nm / NUMS) : 0x90);
            i += len - 1;
            continue;
        }
        if(at < 0 && dd->cas && nm % NUMS == 0 && nm != N_ANS) {
            if(nm / NUMS >= 5 && nm / NUMS <= 7 && is_char(e, i + 1, '(')) { fail_name("%s( isn't defined above", nm); break; }     /* (f, g, h: not a product) */
            put(o, code_of(nm / NUMS));
            continue;
        }
        if(at < 0) { if(nm == N_ANS) fail_("No answer above for Ans"); else fail_name("%s has no value here", nm); break; }
        live_t const *l = dd->ln[at].l;
        if(l->kind == DL_FN) {
            int j = i + len, d = 0;
            if(!is_char(e, j, '(')) { fail_name("%s is a function: it needs a bracket", nm); break; }
            for(; j < b; j++) if(e->it[j].kind == IT_CHAR) {
                if(m2_opens(e->it[j].code)) d++;
                else if(e->it[j].code == ')' && --d == 0) break;
            }
            expr_t *arg = inst(e, i + len + 1, j < b ? j : b, line, bi, depth + 1);
            if(arg && !failed && !arg->n) fail_name("%s needs a number in its bracket", nm);
            bind_t in = { l->param, arg, arg ? letters_in(arg) : 0, NULL };
            expr_t *body = failed ? NULL : inst(l->e, l->rhs, l->e->n, at, &in, depth + 1);
            if(body) { put(o, '('); put_expr(o, body); put(o, ')'); m2_free(body); }
            if(arg) m2_free(arg);
            i = j;
            continue;
        }
        if(!l->ok) { fail_name(l->nres > 1 ? "%s has more than one value" : "%s has no answer yet", nm); break; }
        if(dd->cas) { put(o, '('); put_expr(o, l->val); put(o, ')'); }
        else if(as_text) put_value(o, &l->v);
        else {
            int s = -1;
            for(int k = 0; k < 29; k++) if(slot[k] == at) s = k;
            if(s < 0 && nm % NUMS == 0 && nm != N_ANS && slot[nm / NUMS] == -1 && !(inner >> nm / NUMS & 1)) s = nm / NUMS;
            for(int k = 25; k >= 0 && s < 0; k--) if(slot[k] == -1 && !(inner >> k & 1)) s = k;
            if(s < 0) { fail_("Too many letters in one line"); break; }
            slot[s] = at;
            put(o, code_of(s));
        }
        i += len - 1;
    }
    return o;
}

//--- the evaluator, lent -----------------------------------------------------------------------

static value_t kept[29], kept_ans;
static int kept_angle, kept_complex, lent;
static void lend(void)
{
    if(lent++) return;
    memcpy(kept, ev_vars, sizeof kept);
    kept_ans = ev_ans;
    kept_angle = ev_angle;
    kept_complex = ev_complex;
    ev_angle = dd->rad ? ANGLE_RAD : ANGLE_DEG;
    ev_complex = 0;
}
static void give_back(void)
{
    if(--lent) return;
    memcpy(ev_vars, kept, sizeof kept);
    ev_ans = kept_ans;
    ev_angle = kept_angle;
    ev_complex = kept_complex;
}

/* the letters that sums, integrals and functions of the document have for their own */
static void inner_letters(expr_t const *e)
{
    for(int i = 0; e && i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR) continue;
        if(m2_own_letter(it)) inner |= letters_in(m2_own_letter(it));
        inner_letters(it->a); inner_letters(it->b); inner_letters(it->c); inner_letters(it->d);
    }
}

#define ASCII 1600
static char ascii[DOC_FNS][ASCII];
static uint32_t may = ~0u;              /* a CAS page: the letters that may be left in ready()'s formula */
static expr_t **keep_expr;              /* ready() leaves the formula here */
/* items a..b-1 of e in line i, for the evaluator, in ascii[k] */
static bool ready(expr_t const *e, int a, int b, int i, int k)
{
    size_now = 0;
    expr_t *x = inst(e, a, b, i, NULL, 0);
    if(x && !failed && dd->cas) {
        uint32_t m = free_letters(x, may);
        for(int k = 0; k < 28 && !failed; k++) if(m >> k & 1) fail_name("%s has no value here", k * NUMS);
    }
    if(x && !failed) {
        if(!x->n) fail_("Nothing to work out");
        m2_to_ascii(x, ascii[k], ASCII);
        if(m2_ascii_cut) fail_("Too long with everything put in");
    }
    if(x && keep_expr) *keep_expr = x;
    else if(x) m2_free(x);
    for(int s = 0; s < 29; s++) if(slot[s] >= 0) ev_vars[s] = dd->ln[slot[s]].l->v;
    return !failed;
}
static void slots_clear(live_t const *l)
{
    for(int k = 0; k < 29; k++) slot[k] = -1;
    if(l->param >= 0 && l->kind != DL_FN) slot[l->kind == DL_SOLVE ? l->param / NUMS : 26] = -2;
}

static bool number(expr_t const *e, int i, double *v)
{
    slots_clear(dd->ln[i].l);
    may = 0;
    bool ok = ready(e, 0, e->n, i, 0);
    may = ~0u;
    if(!ok) return false;
    if(!ev_value(ascii[0], v) || isnan(*v) || isinf(*v)) { fail_("from .. to: no number"); return false; }
    return true;
}

//--- working out -------------------------------------------------------------------------------

void dc_rounded(double v, int as, int n, char *out, int size)
{
    double a = fabs(v);
    int dp = n;
    if(as == AS_SF) {
        if(a == 0) { snprintf(out, size, "0"); return; }
        int e = (int)floor(log10(a) + 1e-14);
        for(int pass = 0; pass < 2; pass++) {       /* (9.996 to 3 figures is 10.0) */
            dp = n - 1 - e;
            double r = floor(a * pow(10, dp) * HALF_UP + 0.5) / pow(10, dp);
            if((int)floor(log10(r) + 1e-12) <= e) break;
            e++;
        }
        if(e >= 10 || e < -4) { ev_num_text(v, n, '-', out, size); return; }
    }
    double p = pow(10, dp), m = floor(a * p * HALF_UP + 0.5);
    if(!(m < 9e15)) { ev_num_text(v, 10, '-', out, size); return; }
    if(dp < 0) { m = floor(m / p + 0.5); dp = 0; }
    int64_t w = (int64_t)m;
    char t[32];
    int k = 0;
    for(int i = 0; w || i <= dp; i++) { if(i == dp && dp) t[k++] = '.'; t[k++] = (char)('0' + w % 10); w /= 10; if(k > 28) break; }
    int o = 0;
    if(v < 0 && m > 0) out[o++] = '-';
    while(k && o < size - 1) out[o++] = t[--k];
    out[o] = 0;
}
static void number_expr(char const *s, expr_t *e)
{
    m2_clear(e);
    for(; *s; s++) {
        if(*s != 'E') { put(e, (uint8_t)*s); continue; }
        put(e, 0xE6F4);
        put(e, 0xE6F5);
        cursor_t c = { e, e->n };
        m2_insert_pow(&c, NULL);
        for(s++; *s; s++) m2_insert_char(&c, (uint8_t)*s);
        break;
    }
}
/* v as the line wants it shown; typed: the evaluator's own form of it */
static void shown(live_t const *l, value_t v, bool dec, expr_t *e)
{
    if(l->as == AS_SF || l->as == AS_DP) {
        char t[40];
        dc_rounded(v.d, l->as, l->asn, t, sizeof t);
        number_expr(t, e);
    }
    else if(l->as == AS_DEC || dec) ev_show(v, 2, e);
}
static bool any_dec(live_t const *l)
{
    if(l->dec) return true;
    for(int k = 0; k < l->ndep; k++) if(l->from[k] >= 0 && dd->ln[l->from[k]].l->dec) return true;
    return false;
}

static void why_error(int err)
{
    if(ev_reason && err != EV_SYNTAX) fail_(ev_reason);
    else if(err == EV_SYNTAX) fail_("Can't read this formula");
    else fail_(ev_message(err));
}

static void do_sum(live_t *l, int i)
{
    expr_t *r = m2_new(NULL, 0, false);
    if(!r) { fail_("Not enough memory"); return; }
    slots_clear(l);
    may = 0;
    bool can = ready(l->e, l->rhs, l->e->n, i, 0);
    may = ~0u;
    if(can) {
        int err = ev_line(ascii[0], r);
        value_t v = ev_ans;
        if(err) why_error(err);
        else if(v.kind || v.im) fail_("The answer isn't one number");
        else {
            l->v = v;
            l->yes = v.d != 0;
            shown(l, v, l->dec, r);
        }
    }
    if(failed) { m2_free(r); return; }
    l->res[0] = r;
    l->nres = 1;
}

/* from, to (and step), if the line has them */
static bool limits(live_t *l, int i, double lo, double hi)
{
    l->lo = lo; l->hi = hi; l->step = 1;
    if(l->r[0] && !number(l->r[0], i, &l->lo)) return false;
    if(l->r[1] && !number(l->r[1], i, &l->hi)) return false;
    if(l->r[2] && !number(l->r[2], i, &l->step)) return false;
    if(l->r[0] && !(l->lo < l->hi)) { fail_("from has to be smaller than to"); return false; }
    if(!(l->step > 0)) { fail_("step has to be more than 0"); return false; }
    return true;
}

/* the letter is inside a sin, cos, tan ... somewhere: there are roots in every turn */
static bool turning(expr_t const *e, int letter)
{
    for(int i = 0; e && i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind != IT_CHAR) { if(turning(it->a, letter) || turning(it->b, letter) || turning(it->c, letter) || turning(it->d, letter)) return true; continue; }
        char const *t = it->code >= TOK_BASE ? m2_token_text(it->code) : NULL;
        if(it->code != TOK_SIN && it->code != TOK_COS && it->code != TOK_TAN && !(t && (!strcmp(t, "sec(") || !strcmp(t, "cosec(") || !strcmp(t, "csc(") || !strcmp(t, "cot(")))) continue;
        for(int j = i + 1, d = 1; j < e->n && d; j++) {
            item_t const *q = &e->it[j];
            if(q->kind != IT_CHAR) { if((letters_in(q->a) | letters_in(q->b) | letters_in(q->c) | letters_in(q->d)) >> letter & 1) return true; continue; }
            if(letter_of(q->code) == letter) return true;
            if(m2_opens(q->code)) d++;
            else if(q->code == ')') d--;
        }
    }
    return false;
}
/* roots given for one turn only: said */
static void turn_note(live_t *l, bool all_in)
{
    if(!l->nres || l->note[0]) return;
    snprintf(l->note, sizeof l->note, "%s", !all_in ? "There may be more" : dd->rad ? "From 0 to 2\xe6\x4f" : "From 0 to 360");
}
static bool in_turn(double v) { return v > -1e-9 && v < (dd->rad ? 6.283185307179586 : 360) + 1e-9; }

static void do_solve(live_t *l, int i)
{
    if(!limits(l, i, 0, 0)) return;
    if(!cas_here()) { fail_("Needs A-level Maths (CGMATHS.CGP)"); return; }
    slots_clear(l);
    as_text = true;
    bool ok = ready(l->e, 0, l->e->n, i, 1), trig = turning(l->e, l->param / NUMS), all_in = true;
    if(ok && trig && l->r[0]) ok = ready(l->r[0], 0, l->r[0]->n, i, 2) && ready(l->r[1], 0, l->r[1]->n, i, 3);
    as_text = false;
    if(!ok) return;
    char v[8], *cmd = ascii[0];
    int s = l->param / NUMS, code = 0;
    if(s == 27) strcpy(v, "theta");
    else { v[0] = s == 26 ? 'x' : (char)('A' + s); v[1] = 0; }
    if(strlen(ascii[1]) + 20 > ASCII) { fail_("Too long with everything put in"); return; }
    if(trig && l->r[0]) {
        if(strlen(ascii[1]) + strlen(ascii[2]) + strlen(ascii[3]) + 30 > ASCII) { fail_("Too long with everything put in"); return; }
        snprintf(cmd, ASCII, "trigsolve(%s,%s,%s,%s)", ascii[1], v, ascii[2], ascii[3]);
    }
    else snprintf(cmd, ASCII, "solve(%s,%s)", ascii[1], v);
    expr_t *out = m2_new(NULL, 0, false), *one[24];
    if(!out) { fail_("Not enough memory"); return; }
    bool keep = cas_keep_ans;
    cas_keep_ans = true;
    bool sure = cas_line(cmd, out, &code) && !code;
    cas_keep_ans = keep;
    for(int k = 0; cas_work_rows && k < cas_work_nrows; k++) m2_free(cas_work_rows[k]);      /* (the Working is Calculate's) */
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    int n = 0, all = 0;
    if(!sure) fail_(ev_reason && code != EV_SYNTAX ? ev_reason : "Can't solve this one");
    else if(cas_last) {
        cx a = cas_last;
        int list = c_type(a) == C_LIST, m = list ? c_n(a) : 1;
        for(int k = 0; k < m && n < 24; k++) {
            cx r = list ? c_arg(a, k) : a;
            if(c_type(r) == C_REL && c_kind(r) == R_EQ) r = c_arg(r, 1);
            if(cas_has_letter(r)) { fail_("The answer has other letters in it"); break; }
            if((one[n] = m2_new(NULL, 0, false))) cas_show(r, one[n++]);
        }
    }
    m2_free(out);
    /* each one's value, those between from and to */
    for(int k = 0; k < n; k++) {
        bool in = false;
        value_t w = { 0 };
        if(!failed) {
            m2_to_ascii(one[k], ascii[1], ASCII);
            expr_t *t = m2_new(NULL, 0, false);
            if(t && ev_line(ascii[1], t) == EV_OK && !ev_ans.im && !ev_ans.kind) { w = ev_ans; in = true; }
            if(t) m2_free(t);
        }
        if(in) all++;
        if(in && l->r[0] && !(w.d >= l->lo - 1e-9 && w.d <= l->hi + 1e-9)) in = false;
        if(in && l->nres == DOC_ROOTS) l->more = true;
        if(!in || l->nres == DOC_ROOTS) { m2_free(one[k]); continue; }
        if(!in_turn(w.d)) all_in = false;
        shown(l, w, l->dec, one[k]);
        l->res[l->nres++] = one[k];
        l->v = w;
    }
    if(failed) return;
    if(trig && !l->r[0]) turn_note(l, all_in);
    if(!l->nres) fail_(all ? "No solution between these two" : "No solution");
}

//--- a CAS page ----------------------------------------------------------------------------------

static bool engine;                     /* dcas_begin() went well; else why not */
static char engine_why[72];
static uint32_t told;                   /* what is assumed so far */

/* e has no letters and is one number */
static bool number_of(expr_t const *e, value_t *v)
{
    if(free_letters(e, 0)) return false;
    m2_to_ascii(e, ascii[1], ASCII);
    if(m2_ascii_cut) return false;
    expr_t *t = m2_new(NULL, 0, false);
    bool ok = t && ev_line(ascii[1], t) == EV_OK && !ev_ans.im && !ev_ans.kind;
    if(ok) *v = ev_ans;
    if(t) m2_free(t);
    return ok;
}
/* the line by the engine; false: a comparison of numbers, which is true or false as on any page */
static bool do_cas(live_t *l, int i)
{
    if(!engine) { fail_(engine_why); return true; }
    bool solve = l->kind == DL_SOLVE;
    if(solve && (l->param < 0 || l->param % NUMS)) { fail_("Which letter? End with: for x"); return true; }
    if(l->r[0] && !limits(l, i, 0, 0)) return true;
    bool const lim_was = l->r[0] != NULL;
    expr_t *x = NULL;
    slots_clear(l);
    keep_expr = &x;
    bool ok = ready(l->e, solve ? 0 : l->rhs, l->e->n, i, 0), trig = solve && ok && turning(x, l->param / NUMS), all_in = true;
    expr_t *lim[2] = { NULL, NULL };
    for(int k = 0; k < 2 && ok && trig && l->r[0]; k++) { keep_expr = &lim[k]; ok = ready(l->r[k], 0, l->r[k]->n, i, 0); }
    keep_expr = NULL;
    if(ok && !solve && l->relation && !free_letters(x, 0)) { m2_free(x); return false; }
    static dcas_out_t o;
    if(ok) {
        ok = dcas_work(x, solve ? l->param / NUMS : -1, lim[0], lim[1], &o);
        if(!ok) { for(int k = 0; k < o.n; k++) m2_free(o.show[k]); fail_(work_stop() ? "Stopped: not worked out" : o.why[0] ? o.why : "Can't work this one out"); }
    }
    if(x) m2_free(x);
    for(int k = 0; k < 2; k++) if(lim[k]) m2_free(lim[k]);
    if(!ok) return true;
    l->relation = false;                /* (an inequality solved is an answer, not true or false) */
    l->more = o.more;
    memcpy(l->note, o.note, sizeof l->note);
    for(int k = 0; k < o.n; k++) {
        value_t v = { 0 };
        expr_t *s = o.show[k], *r;
        bool num = number_of(s, &v);
        if(num && solve && l->r[0] && !(v.d >= l->lo - 1e-9 && v.d <= l->hi + 1e-9)) { m2_free(s); continue; }
        if(num) l->v = v; else l->sym = true;
        if(!num || !in_turn(v.d)) all_in = false;
        if(o.n == 1) l->val = m2_copy(s, NULL, 0);
        if((l->as != AS_AUTO || l->dec) && (r = m2_new(NULL, 0, false))) {
            if(num) shown(l, v, l->dec, r);
            else if(!dcas_decimal(s, r)) { m2_free(r); r = NULL; }
            if(r) { m2_free(s); s = r; }
        }
        l->res[l->nres++] = s;
    }
    if(o.n == 1 && !l->val) fail_("Not enough memory");
    if(!l->nres) fail_("No solution between these two");
    if(trig && !lim_was) turn_note(l, all_in);
    return true;
}
/* CG100+'s own lines for line i, in cas_work_rows; false: it has none. Between work_begin() and work_end() */
bool dc_working(doc_t *d, int i)
{
    static char t[72];
    live_t *l = d->ln[i].l;
    dd = d;
    why = t;
    failed = false;
    if(!d->cas || !l->nres || !dcas_begin(t)) return false;
    lend();
    /* what is assumed above it */
    for(int k = 0; k < i && !failed; k++) if(d->ln[k].l && d->ln[k].l->kind == DL_ASSUME && d->ln[k].l->ok) {
        expr_t *x = NULL;
        slots_clear(d->ln[k].l);
        keep_expr = &x;
        if(ready(d->ln[k].l->e, 0, d->ln[k].l->e->n, k, 0)) dcas_assume(x, t);
        keep_expr = NULL;
        if(x) m2_free(x);
    }
    bool solve = l->kind == DL_SOLVE;
    expr_t *x[3] = { NULL, NULL, NULL };
    slots_clear(l);
    keep_expr = &x[0];
    bool ok = !failed && ready(l->e, solve ? 0 : l->rhs, l->e->n, i, 0), trig = solve && ok && turning(x[0], l->param / NUMS);
    for(int k = 0; k < 2 && ok && trig && l->r[0]; k++) { keep_expr = &x[k + 1]; ok = ready(l->r[k], 0, l->r[k]->n, i, 0); }
    keep_expr = NULL;
    ok = ok && dcas_working(x[0], solve ? l->param / NUMS : -1, x[1], x[2]);
    for(int k = 0; k < 3; k++) if(x[k]) m2_free(x[k]);
    give_back();
    return ok;
}
static void assume(live_t *l, int i)
{
    char t[72] = "";
    expr_t *x = NULL;
    if(!engine) { fail_(engine_why); return; }
    slots_clear(l);
    keep_expr = &x;
    bool ok = ready(l->e, 0, l->e->n, i, 0);
    keep_expr = NULL;
    if(ok && !dcas_assume(x, t)) fail_(t[0] ? t : "This can't be assumed");
    if(x) m2_free(x);
    for(char const *c = dd->ln[i].s; !failed && *c; c++) told = (told ^ (uint8_t)*c) * 16777619u;
    for(int k = 0; !failed && k < l->ndep; k++) if(l->from[k] >= 0) told = (told ^ dd->ln[l->from[k]].l->out) * 16777619u;
}

/* the place of function k of a graph or table in l->e */
static void part_of(live_t const *l, int k, int *a, int *b)
{
    int d = 0;
    *a = 0;
    for(int i = 0; i < l->e->n; i++) {
        if(l->e->it[i].kind != IT_CHAR) continue;
        int c = l->e->it[i].code;
        if(m2_opens(c)) d++;
        else if(c == ')' && d) d--;
        else if(c == ',' && !d) { if(!k--) { *b = i; return; } *a = i + 1; }
    }
    *b = l->e->n;
}
static int begun;
static bool begin(int i)
{
    begun = i;
    live_t *l = dd->ln[i].l;
    slots_clear(l);
    for(int k = 0; k < l->nfn; k++) {
        int a, b;
        part_of(l, k, &a, &b);
        may = 1u << 26;
        bool ok = ready(l->e, a, b, i, k);
        may = ~0u;
        if(!ok) return false;
    }
    return true;
}
double dc_at(int k, double x)
{
    double v;
    ev_vars[26] = ev_real(x);
    return ev_value(ascii[k], &v) && fabs(v) < 1e30 ? v : NAN;
}
bool dc_begin(doc_t *d, int i)
{
    static char t[72];
    dd = d;
    why = t;
    failed = false;
    lend();
    bool ok = d->ln[i].l->ok && begin(i);
    if(!ok) give_back();
    return ok;
}
expr_t *dc_fn(int k)
{
    int a, b;
    expr_t *x = NULL;
    part_of(dd->ln[begun].l, k, &a, &b);
    keep_expr = &x;
    ready(dd->ln[begun].l->e, a, b, begun, k);      /* (the slots are as begin left them: the same letters) */
    keep_expr = NULL;
    return x;
}
void dc_end(void) { give_back(); }

static int up(void const *a, void const *b) { double x = *(double const *)a, y = *(double const *)b; return x < y ? -1 : x > y; }
static void do_graph(live_t *l, int i)
{
    if(!limits(l, i, -5, 5) || !begin(i)) return;
    int n = l->nfn * DOC_PTS, m = 0;
    l->tab = malloc(n * sizeof *l->tab);
    double *s = malloc(n * sizeof *s);
    if(!l->tab || !s) { free(s); fail_("Not enough memory"); return; }
    for(int k = 0; k < l->nfn; k++) for(int p = 0; p < DOC_PTS && !work_stop(); p++) {
        double v = l->tab[k * DOC_PTS + p] = dc_at(k, l->lo + (l->hi - l->lo) * p / (DOC_PTS - 1));
        if(!isnan(v)) s[m++] = v;
    }
    if(!m) fail_("Nothing to draw between these two");
    else {
        /* from the lowest to the highest; a curve that runs off (1/x): what the middle nine tenths have, and as much again */
        qsort(s, m, sizeof *s, up);
        double a = s[0], b = s[m - 1], p = s[m / 20], q = s[m - 1 - m / 20], w = q - p;
        if(a < p - 2 * w) a = p - w / 2;
        if(b > q + 2 * w) b = q + w / 2;
        if(a > 0 && a < (b - a)) a = 0;             /* (the axis, when it is near) */
        if(b < 0 && -b < (b - a)) b = 0;
        double pad = b > a ? (b - a) / 16 : fabs(a) > 0 ? fabs(a) / 2 : 1;
        /* ... at places with two figures: 24, not 23.9375 */
        double g = pow(10, floor(log10(b - a + 2 * pad)) - 1);
        l->y0 = floor((a - pad / 2) / g) * g;
        l->y1 = ceil((b + pad / 2) / g) * g;
    }
    free(s);
}
static void do_table(live_t *l, int i)
{
    if(!limits(l, i, 0, 10) || !begin(i)) return;
    double n = floor((l->hi - l->lo) / l->step + 1e-9) + 1;
    if(n > DOC_ROWS) { fail_("Over 100 rows: a larger step"); return; }
    l->rows = (int)n;
    int w = l->nfn + 1;
    l->tab = malloc(l->rows * w * sizeof *l->tab);
    if(!l->tab) { fail_("Not enough memory"); return; }
    for(int r = 0; r < l->rows && !work_stop(); r++) {
        double x = l->lo + r * l->step;
        l->tab[r * w] = x;
        for(int k = 0; k < l->nfn; k++) l->tab[r * w + k + 1] = dc_at(k, x);
    }
}

static void work_out(int i)
{
    live_t *l = dd->ln[i].l;
    value_t was = l->v;
    bool was_ok = l->ok;
    for(int k = 0; k < DOC_ROOTS; k++) { if(l->res[k]) m2_free(l->res[k]); l->res[k] = NULL; }
    free(l->tab);
    l->tab = NULL;
    if(l->val) m2_free(l->val);
    l->val = NULL;
    l->nres = l->rows = 0;
    l->more = l->sym = false;
    l->relation = l->rel;
    l->note[0] = 0;
    why = l->why;
    why[0] = 0;
    failed = false;
    memset(&l->v, 0, sizeof l->v);
    switch(l->kind) {
    case DL_SUM: case DL_DEF: case DL_IF: if(!dd->cas || l->kind == DL_IF || !do_cas(l, i)) do_sum(l, i); break;
    case DL_SOLVE: if(dd->cas) do_cas(l, i); else do_solve(l, i); break;
    case DL_ASSUME: if(!dd->cas) fail_("Only where letters stay letters"); else assume(l, i); break;
    case DL_GRAPH: do_graph(l, i); break;
    case DL_TABLE: do_table(l, i); break;
    }
    l->ok = !failed && (l->kind != DL_SOLVE || l->nres == 1);
    if(!failed && l->kind == DL_DEF && l->r[0]) { if(!limits(l, i, 0, 10)) l->ok = false; }
    if(!(was_ok && l->ok && !l->v.kind && was.d == l->v.d && was.n == l->v.n && was.exact == l->v.exact && !memcmp(was.t, l->v.t, was.n * sizeof *was.t))
       || l->kind == DL_FN || dd->cas) l->out = ++stamp;
    dd->ln[i].h = 0;
}

//--- who needs whom ----------------------------------------------------------------------------

typedef struct { int32_t line; int16_t name; } def_t;
static int seek(def_t const *def, int nd, int name, int line)
{
    int below = -1;
    if(name == N_ANS) { while(--line >= 0 && !ans_line(dd->ln[line].l)) { } return line; }
    for(int k = nd - 1; k >= 0; k--) {
        if(def[k].name != name || def[k].line == line) continue;
        if(def[k].line < line) return def[k].line;
        below = def[k].line;
    }
    return dd->cas ? -1 : below;            /* (a CAS page is read downwards: what stands below changes nothing above) */
}
static int by_line(void const *a, void const *b) { return ((def_t const *)a)->line - ((def_t const *)b)->line; }

/* names to lines; what an equation is solved for, what a graph runs along */
static int link(def_t *def)
{
    int nd = 0;
    for(int i = 0; i < dd->n; i++) {
        live_t *l = dd->ln[i].l;
        if(!l) continue;
        if(l->kind == DL_ANGLE) dd->rad = l->yes;
        if(l->kind == DL_ASSUME) l->name = -1;
        if(l->kind == DL_SOLVE) l->name = l->param = l->want;
        if(l->kind == DL_GRAPH || l->kind == DL_TABLE) l->param = -1;
        if(l->name >= 0 && l->kind != DL_BAD && !(dd->cas && l->kind == DL_SOLVE)) def[nd++] = (def_t){ i, l->name };
        inner_letters(l->e);
        if(l->kind == DL_FN) inner |= 1u << l->param / NUMS;
    }
    for(int i = 0; i < dd->n; i++) {
        live_t *l = dd->ln[i].l;
        if(!l || l->kind == DL_BAD) continue;
        int own = -1, open = 0;
        bool x = false;
        for(int k = 0; k < l->ndep; k++) {
            if((l->from[k] = seek(def, nd, l->dep[k], i)) < 0 && l->dep[k] != N_ANS) { own = l->dep[k]; open++; }
            if(l->dep[k] == N_X) x = true;
        }
        if((l->kind == DL_SOLVE && l->want < 0) || l->kind == DL_GRAPH || l->kind == DL_TABLE) {
            /* the one letter without a value; for a graph x before all, for an equation x if every letter has one */
            if(x && (l->kind != DL_SOLVE || open != 1 || dd->cas)) own = N_X;
            else if(open != 1) own = -1;
            l->param = (int16_t)own;
            if(l->kind == DL_SOLVE && own >= 0) {
                l->name = (int16_t)own;
                if(dd->cas) continue;
                def[nd++] = (def_t){ i, (int16_t)own };
                qsort(def, nd, sizeof *def, by_line);
            }
        }
    }
    /* again: an equation further down may give a value now */
    for(int i = 0; i < dd->n; i++) {
        live_t *l = dd->ln[i].l;
        if(l) for(int k = 0; k < l->ndep; k++) l->from[k] = l->param >= 0 && l->dep[k] == l->param && l->kind != DL_FN ? -2 : seek(def, nd, l->dep[k], i);
    }
    return nd;
}

/* a line's names say who it needs: that they need each other is said with the names */
static void circular(int const *st, int from, int top)
{
    char t[72], nm[8];
    int n = snprintf(t, sizeof t, "Circular:");
    for(int k = from; k <= top + 1 && n < 56; k++) {
        live_t const *l = dd->ln[st[k <= top ? k : from]].l;
        if(l->name < 0) continue;
        dc_name_text(l->name, nm);
        n += snprintf(t + n, sizeof t - n, "%s %s", n > 9 ? " needs" : "", nm);
    }
    for(int k = from; k <= top; k++) snprintf(dd->ln[st[k]].l->why, 72, "%s", t);
}

int dc_update(doc_t *d)
{
    int n = d->n, count = 0, defs = 0;
    dd = d;
    d->rad = d->cas = false;
    for(int i = 0; i < n; i++) if(d->ln[i].l && d->ln[i].l->kind == DL_CAS) d->rad = d->cas = true;       /* (calculus is in radians) */
    inner = 1u << 26;                       /* (x: an integral's, a graph's; never lent) */
    for(int i = 0; i < n; i++) if(d->ln[i].l) defs++;
    if(!defs) return 0;
    def_t *def = malloc((defs + 1) * sizeof *def);
    int *st = malloc((n + 1) * sizeof *st), *at = malloc((n + 1) * sizeof *at);
    uint8_t *state = calloc(n + 1, 1);
    if(!def || !st || !at || !state) { free(def); free(st); free(at); free(state); return -2; }
    link(def);
    enum { NEW, OPEN, DONE, ROUND };
    work_begin();
    lend();
    told = 0;
    if(d->cas) engine = dcas_begin(engine_why);
    for(int i = 0; i < n; i++) {
        if(!d->ln[i].l || state[i]) continue;
        int top = 0;
        st[0] = i; at[0] = 0; state[i] = OPEN;
        while(top >= 0) {
            int j = st[top];
            live_t *l = d->ln[j].l;
            if(l->kind != DL_BAD && at[top] < l->ndep) {
                int to = l->from[at[top]++];
                if(to < 0) continue;
                if(state[to] == NEW) { st[++top] = to; at[top] = 0; state[to] = OPEN; }
                else if(state[to] == OPEN || (state[to] == ROUND && d->ln[to].l->in == 1)) {
                    int k = top;
                    while(k >= 0 && st[k] != to) k--;
                    if(k < 0) continue;
                    circular(st, k, top);
                    for(; k <= top; k++) { state[st[k]] = ROUND; d->ln[st[k]].l->in = 1; }   /* (1: on the way still) */
                }
                continue;
            }
            top--;
            if(state[j] == ROUND) {
                l->ok = false;
                l->nres = 0;
                l->in = 0;
                l->out = ++stamp;
                d->ln[j].h = 0;
                continue;
            }
            state[j] = DONE;
            if(l->kind == DL_BAD || l->kind == DL_ANGLE || l->kind == DL_CAS) continue;
            /* what it is worked out from */
            uint32_t h = 2166136261u ^ (uint32_t)d->rad ^ (uint32_t)d->cas << 1 ^ told;
            bool dec = l->dec;
            if(!l->from) l->dec = dec;
            for(int k = 0; k < l->ndep; k++) h = (h ^ (l->from[k] >= 0 ? d->ln[l->from[k]].l->out : (uint32_t)l->from[k])) * 16777619u;
            h = (h ^ (uint32_t)(uint16_t)l->param) * 16777619u;
            if(h < 2) h += 2;
            if(l->in == h && l->kind != DL_ASSUME) continue;
            if(work_stop()) {
                l->ok = false;
                l->nres = 0;
                l->in = 0;
                snprintf(l->why, sizeof l->why, "Stopped: not worked out");
                d->ln[j].h = 0;
                continue;
            }
            l->dec = any_dec(l);
            work_out(j);
            l->in = h;
            count++;
            if(work_halted()) l->in = 0;
        }
    }
    give_back();
    int how = work_end();
    free(def); free(st); free(at); free(state);
    return how ? -1 : count;
}
