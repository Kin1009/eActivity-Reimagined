/* V210CAS: a menu's text or an example typed into a line of a CAS page (cw.h): x is the letter's key, sin( is one key, a power is raised.
   And, in the simulator, sums read from a file (tests/castest.py). */
#include "cw.h"
#include "casapp.h"
#include "doc.h"
#include "os.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool low(char c) { return c >= 'a' && c <= 'z'; }
static bool wordc(char c) { return low(c) || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9'); }
static bool type_to(cursor_t *c, char const *t, char const *end, cursor_t *mark);
/* V210CASUI: the names that have a sign in maths, their arguments (a: after the bracket) in its boxes. The item; NULL: too many of them, or
   too few: the name stays a name */
static char const *type_sign(cursor_t *c, char const *w, char const *a, char const *end, cursor_t *mark, bool *marked)
{
    static struct { char const *name; uint8_t kind, n; char order[5]; } const t[] = {        /* order: which argument goes in each box */
        { "sqrt", IT_SQRT, 1, "0" }, { "abs", IT_ABS, 1, "0" }, { "root", IT_NROOT, 2, "01" }, { "logb", IT_LOGB, 2, "01" }, { "integrate", M2_INT, 2, "01" },
        { "integrate", M2_INTLIM, 4, "0231" }, { "diff", M2_DIFF, 2, "01" }, { "diff", M2_DIFF, 3, "01" }, { "limit", IT_LIM, 3, "012" }, { "limit", IT_LIM, 4, "012" },
        { "sum", IT_SUM, 4, "0123" }, { "product", M2_PROD, 4, "0123" } };
    char const *from[5], *to[5], *b = a;
    int n = 0, d = 1;
    from[0] = a;
    for(; *b && b != end; b++) {
        if(*b == '(' || *b == '[') d++;
        if(*b == ']') d--;
        if(*b == ')' && !--d) break;
        if(*b == ',' && d == 1) { if(n == 4) return NULL; to[n++] = b; from[n] = b + 1; }
    }
    to[n++] = b;
    if((n == 1 && !strcmp(w, "factorial")) || (n == 2 && (!strcmp(w, "comb") || !strcmp(w, "perm")))) {        /* 5!, 5 nCr 2 */
        for(int k = 0; k < n; k++) {
            bool plain = true;
            for(char const *p = from[k]; p < to[k]; p++) if(!(*p >= '0' && *p <= '9') && *p != '|' && to[k] - from[k] > 1) plain = false;
            if(!plain) m2_insert_char(c, '(');
            *marked |= type_to(c, from[k], to[k], mark);
            if(!plain) m2_insert_char(c, ')');
            if(n == 1 || !k) m2_insert_char(c, n == 1 ? '!' : *w == 'c' ? 0x1C : 0xE5B1);
        }
        return *b ? b + 1 : b;
    }
    for(unsigned i = 0; i < sizeof t / sizeof *t; i++) {
        if(strcmp(w, t[i].name) || t[i].n != n) continue;
        int side = 0, times = 0;
        if(n > 1 && t[i].kind >= IT_LIM && t[i].kind != M2_PROD) {           /* (its letter is one letter) */
            char const *p = from[1];
            if(*p == '|') p++;
            if(to[1] - p > 1 && !((uint8_t)*p == 0xE6 && to[1] - p == 2)) return NULL;
        }
        if(t[i].kind == IT_LIM && n == 4) side = from[3][0] == '-' ? '-' : '+';
        if(t[i].kind == M2_DIFF && n == 3) { times = from[2][0] - '0'; if(to[2] - from[2] != 1 || times < 2 || times > 9) return NULL; }
        cursor_t was = *c;
        m2_insert_template(c, t[i].kind);
        if(times) was.e->it[was.pos].code = (uint16_t)times;
        for(int k = 0; t[i].order[k]; k++) {
            int q = t[i].order[k] - '0';
            cursor_t m;
            expr_t *box = c->e;
            if(type_to(c, from[q], to[q], &m)) { *mark = m; *marked = true; }
            c->e = box; c->pos = box->n;
            if(t[i].kind == IT_LIM && k == 2 && side) m2_insert_char(c, (uint16_t)side);
            m2_right(c);
        }
        return *b ? b + 1 : b;
    }
    return NULL;
}
static bool value_char(item_t const *t)
{
    int c = t->kind == IT_CHAR ? t->code : 1;
    return c == 1 || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == ')' || c == '.' || c == '!' || c == 0x90 || c == 0x7F50 || c == 0xE64F || c == 0xE647 || c == 'e' || c == 'r' || (c >= 0xE5C0 && c <= 0xE5C9);      /* (x² too) */
}
static bool bracketed(expr_t const *e)              /* (a+b): one bracket round all of it */
{
    int d = 0;
    if(e->n < 3 || e->it[0].kind != IT_CHAR || e->it[0].code != '(') return false;
    for(int i = 0; i < e->n; i++) {
        if(e->it[i].kind != IT_CHAR) continue;
        if(m2_opens(e->it[i].code)) d++;
        else if(e->it[i].code == ')' && !--d) return i == e->n - 1;
    }
    return false;
}
/* a/b: a fraction, of what stands before the cursor and what t begins with. What comes after it */
static char const *type_frac(cursor_t *c, char const *t, char const *end, cursor_t *mark, bool *marked)
{
    expr_t *e = c->e;
    int s = c->pos;
    while(s > 0 && value_char(&e->it[s - 1])) {
        int from = m2_operand_start(e, s);
        if(e->it[s - 1].kind == IT_CHAR && e->it[s - 1].code == '!') from = m2_operand_start(e, s - 1);
        if(from >= s) break;
        s = from;
    }
    if(s == c->pos) return NULL;
    char const *b = t;
    if(*b == '-') b++;
    while(*b && b != end) {                         /* (as far as 1/2x goes on a line: the 2x) */
        if(*b == '(' || *b == '[') { int d = 0; for(; *b && b != end; b++) { if(*b == '(' || *b == '[') d++; if((*b == ')' || *b == ']') && !--d) break; } if(*b && b != end) b++; }
        else if(wordc(*b) || *b == '.' || *b == '|' || *b == '!' || *b == '\'') b++;
        else if((uint8_t)*b >= 0x7F && b[1]) b += 2;
        else if(*b == '^') b += b[1] == '-' ? 2 : 1;
        else break;
    }
    if(b == t) return NULL;
    expr_t *top = m2_copy_range(e, s, c->pos);
    if(!top) return NULL;
    bool const strip = bracketed(top), inside = *marked && mark->e == e && mark->pos >= s;
    int const at = inside ? mark->pos - s - strip : 0;
    if(strip) { m2_delete_range(top, top->n - 1, top->n); m2_delete_range(top, 0, 1); }
    m2_delete_range(e, s, c->pos);
    c->pos = s;
    m2_insert_template(c, IT_FRAC);
    if(inside) *mark = (cursor_t){ c->e, at };
    m2_insert_expr(c, top);
    m2_free(top);
    m2_right(c);
    expr_t *under = c->e;
    bool const m = type_to(c, t, b, mark);
    *marked |= m;
    c->e = under;
    if(bracketed(under)) {
        m2_delete_range(under, under->n - 1, under->n);
        m2_delete_range(under, 0, 1);
        if(m && mark->e == under) mark->pos--;
    }
    c->pos = under->n;
    m2_right(c);
    return b;
}
/* [[1,2],[3,4]]: a matrix as it is drawn. NULL: its rows aren't as long as each other */
static char const *type_grid(cursor_t *c, char const *t, cursor_t *mark, bool *marked)
{
    enum { MOST = 36 };
    char const *from[MOST], *to[MOST], *p = t + 1;
    int rows = 0, cols = 0, n = 0;
    while(*p == '[') {
        int in = 0, d = 0;
        for(p++;; p++) {
            if(n == MOST || !*p) return NULL;
            char const *a = p;
            for(; *p && (d || (*p != ',' && *p != ']')); p++) d += *p == '(' || *p == '[' ? 1 : *p == ')' || *p == ']' ? -1 : 0;
            from[n] = a; to[n++] = p;
            in++;
            if(*p != ',') break;
        }
        if(*p++ != ']' || (rows && in != cols)) return NULL;
        cols = in;
        rows++;
        if(*p == ',') p++;
    }
    if(*p != ']') return NULL;
    m2_insert_grid(c, rows, cols);
    for(int i = 0; i < n; i++) {
        expr_t *box = c->e;
        *marked |= type_to(c, from[i], to[i], mark);
        c->e = box; c->pos = box->n;
        m2_right(c);
    }
    return p + 1;
}
/* t as far as end (NULL: all of it), the cursor left at '|' */
static bool type_to(cursor_t *c, char const *t, char const *end, cursor_t *mark)
{
    static struct { char const *n; uint16_t tok; } const toks[] = { { "sin(", TOK_SIN }, { "cos(", TOK_COS }, { "tan(", TOK_TAN }, { "asin(", TOK_ASIN }, { "acos(", TOK_ACOS },
        { "atan(", TOK_ATAN }, { "ln(", TOK_LN }, { "log10(", TOK_LOG } };
    bool marked = false;
    while(*t && t != end) {
        if(*t == '|') { *mark = *c; marked = true; t++; continue; }
        if(low(*t) || (*t >= 'A' && *t <= 'Z')) {
            int n = 0;
            while(wordc(t[n])) n++;
            if(t[n] == '(') {
                bool done = false;
                for(int k = 0; k < n && !done; k++) {
                    char const *w = n - k > 1 ? cw_known(t + k, n - k, true) : NULL;
                    if(!w) continue;
                    for(int i = 0; i < k; i++) m2_insert_char(c, t[i] == 'x' ? 0x90 : t[i] == 'i' ? 0x7F50 : low(t[i]) && t[i] != 'e' && t[i] != 'r' ? (uint16_t)(t[i] - 32) : (uint16_t)t[i]);
                    unsigned i = 0;
                    while(i < sizeof toks / sizeof *toks && strncmp(t + k, toks[i].n, strlen(toks[i].n))) i++;
                    char sign[32];
                    snprintf(sign, sizeof sign, "%s", w);
                    char const *past = type_sign(c, sign, t + n + 1, end, mark, &marked);
                    if(past) t = past;
                    else if(!strcmp(sign, "exp")) {         /* e^( */
                        char const *a = t + n + 1, *b = a;
                        for(int d = 1; *b && b != end; b++) { if(*b == '(') d++; if(*b == ')' && !--d) break; }
                        m2_insert_char(c, 'e');
                        m2_insert_template(c, IT_POW);
                        marked |= type_to(c, a, b, mark);
                        m2_right(c);
                        t = *b ? b + 1 : b;
                    }
                    else {
                        if(i < sizeof toks / sizeof *toks) m2_insert_char(c, toks[i].tok);
                        else {                          /* (one item where the Catalog has it; x and i as their keys type them: docs/documents.md) */
                            uint16_t code;
                            code = cas_token(sign, (int)strlen(sign));
                            if(code) m2_insert_char(c, code);
                            else { for(int j = k; j < n; j++) m2_insert_char(c, t[j] == 'x' ? 0x90 : t[j] == 'i' ? 0x7F50 : (uint8_t)t[j]); m2_insert_char(c, '('); }
                        }
                        t += n + 1;
                    }
                    done = true;
                }
                if(done) continue;
            }
            if(!strncmp(t, "Ans", 3)) { m2_insert_char(c, TOK_ANS); t += 3; continue; }
            if(!strncmp(t, "integer", 7) || !strncmp(t, "and ", 4) || !strncmp(t, "or ", 3)) { while(low(*t)) m2_insert_char(c, (uint8_t)*t++); continue; }
            char q = *t++;
            m2_insert_char(c, q == 'x' ? 0x90 : q == 'i' ? 0x7F50 : low(q) && q != 'e' && q != 'r' ? (uint16_t)(q - 32) : (uint16_t)q);
            continue;
        }
        if(*t == '^') {
            char const *a = ++t, *b;
            if(*a == '(') { int d = 1; b = ++a; for(; *b; b++) { if(*b == '(') d++; if(*b == ')' && !--d) break; } t = *b ? b + 1 : b; }
            else { b = a; if(*b == '-') b++; if(*b >= '0' && *b <= '9') while(*b >= '0' && *b <= '9') b++; else if(*b) b++; t = b; }
            m2_insert_template(c, IT_POW);
            marked |= type_to(c, a, b, mark);
            m2_right(c);
            continue;
        }
        if(*t == '*') { m2_insert_char(c, 0xA9); t++; continue; }
        if(*t == '/' || (uint8_t)*t == 0xB9 || (*t == '[' && t[1] == '[')) {
            char const *past = *t != '[' ? type_frac(c, t + 1, end, mark, &marked) : type_grid(c, t, mark, &marked);
            if(past) { t = past; continue; }
        }
        uint8_t l = (uint8_t)*t;
        if(l == 0x7F || l == 0xE5 || l == 0xE6) { m2_insert_char(c, (uint16_t)(l << 8 | (uint8_t)t[1])); t += 2; }
        else { m2_insert_char(c, l); t++; }
    }
    return marked;
}
void cw_type(cursor_t *c, char const *t)
{
    cursor_t mark;
    if(type_to(c, t, NULL, &mark)) *c = mark;
}

#ifdef M2_HOST
/* lines as the CAS app works them out (calc.c cas_evaluate, without its plain sums): the line, OK or the error, the answer as it is written, the note, Ans */
static void app_line(char const *l)
{
    static expr_t *ans;
    static char const *const errs[] = { "OK", "SYNTAX", "MATH", "MEMORY", "STOP", "NONREAL" };
    char s[4000] = "", v[4000] = "";
    if(!cas_defs) cas_defs = calloc(CWD_LETTERS, sizeof *cas_defs);
    if(!strcmp(l, "#new")) {
        for(int i = 0; i < CWD_LETTERS; i++) { m2_free(cas_defs[i].e); cas_defs[i] = (cas_def_t){ 0 }; cas_assumed[i] = 0; }
        m2_free(ans);
        ans = NULL;
        return;
    }
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    cw_type(&c, l);
    cas_line_t o;
    cas_on = true;
    work_begin();
    cwd_line(e, ans, &o);
    work_end();
    cas_on = false;
    if(o.show) m2_to_ascii(o.show, s, sizeof s);
    if(!o.err && !o.noans) { m2_free(ans); ans = m2_copy(o.ans ? o.ans : o.show, NULL, 0); }
    if(ans) m2_to_ascii(ans, v, sizeof v);
    printf("%s\t%s\t%s\t%s\t%s\n", l, errs[o.err], o.err ? o.why : s, o.note, v);
    fflush(stdout);
    m2_free(o.show); m2_free(o.ans); m2_free(o.filled); m2_free(e);
}
/* each line of a file as if typed, then what came out: the line, OK or the error, giac's text of the value, the note, the line shown; tabs
   between. A line "#new": everything defined is forgotten. SIM_CASTIDY: worked out again as decimals */
static wx ans_;
static char anst[8000];
static wx batch_ans(void) { return anst[0] ? w_read(anst) : 0; }
int cw_batch(char const *path)
{
    static char l[2000], t[8000], s[8000];
    FILE *f = fopen(path, "r");
    if(!f || !cw_open()) return 1;
    (void)ans_;
    bool app = false;
    os_extras = true;
    w_ans = batch_ans;
    while(fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0;
        if(!l[0]) continue;
        if(!strcmp(l, "#app")) { app = true; continue; }
        if(app) { app_line(l); continue; }
        if(!strcmp(l, "#new")) { cw_forget_all(); continue; }
        if(!strcmp(l, "#names")) {          /* every name: its item's number */
            char w[32];
            for(int i = 0; i < cw_ncmds; i++) printf("%s\t%X\n", cw_cmds[i].name, cas_token(cw_cmds[i].name, (int)strlen(cw_cmds[i].name)));
            for(int i = 0; i < cw_more(NULL, 0); i++) { cw_more(w, i); printf("%s\t%X\n", w, cas_token(w, (int)strlen(w))); }
            continue;
        }
        if(!strcmp(l, "#items")) {          /* how each is drawn: the signs in it, and the first word spelled as letters one by one (-: none) */
            static char const *const kinds[] = { "", "FRAC", "SQRT", "POW", "MIXED", "NROOT", "LOGB", "POWB", "ABS", "INTEG", "DERIV", "SUM", "GRID", "CELL", "LIM" };
            for(int i = 0; i < cw_nitems + cw_ncmds + cw_more(NULL, 0); i++) {
                char w[40], word[40] = "-";
                char const *put = i < cw_nitems ? cw_items[i].put : i < cw_nitems + cw_ncmds ? cw_cmds[i - cw_nitems].eg : w;
                if(put == w) { cw_more(w, i - cw_nitems - cw_ncmds); strcat(w, "(|)"); }
                if(*put == '#') continue;
                expr_t *e = m2_new(NULL, 0, false), *all[200];
                cursor_t c = { e, 0 };
                int n = 1;
                cw_type(&c, put);
                printf("%s\t%s\t", i < cw_nitems ? cw_items[i].label : put, put);
                all[0] = e;
                for(int q = 0; q < n; q++) for(int j = 0, run = 0; j < all[q]->n; j++) {
                    item_t const *t = &all[q]->it[j];
                    if(t->kind) printf("%s ", kinds[t->kind]);
                    expr_t *const part[4] = { t->a, t->b, t->c, t->d };
                    for(int k = 0; k < 4; k++) if(part[k] && n < 200) all[n++] = part[k];
                    bool const l_ = !t->kind && ((t->code >= 'A' && t->code <= 'Z') || t->code == 0x90 || t->code == 0x7F50);      /* (small letters stand upright: or, integer) */
                    run = l_ ? run + 1 : 0;
                    if(run >= 3) snprintf(word, sizeof word, "%d letters", run);
                }
                printf("\t%s\n", word);
                m2_free(e);
            }
            continue;
        }
        if(!strncmp(l, "#spelled ", 9)) {   /* these letters typed one by one: as they are drawn (the variable x: *) */
            expr_t *e = m2_new(NULL, 0, false);
            cursor_t c = { e, 0 };
            for(char const *p = l + 9; *p; p++) m2_insert_char(&c, *p == 'x' ? 0x90 : *p == 'i' ? 0x7F50 : low(*p) ? (uint16_t)(*p - 32) : (uint8_t)*p);
            m2_lower = m2_sum_letter = true;
            for(int j = 0; j < e->n; j++) { int k = m2_shown_code(e, j); putchar(k == 0x90 ? '*' : k == 0x7F50 ? '$' : k); }
            m2_sum_letter = false;
            printf("\n");
            m2_free(e);
            continue;
        }
        if(!strcmp(l, "#menus")) {          /* every row of the menus and every example: its place, how it is typed, as the page's file has it */
            for(int i = 0; i < cw_nitems + cw_ncmds; i++) {
                char const *put = i < cw_nitems ? cw_items[i].put : cw_cmds[i - cw_nitems].eg;
                expr_t *e = m2_new(NULL, 0, false);
                cursor_t c = { e, 0 };
                if(*put != '#') cw_type(&c, put);
                int n = dt_text(e, t, sizeof t);
                expr_t *b = n > 0 ? dt_parse(t, n) : NULL;
                printf("%s\t%s\t%s\t%s\t%d %d\n", i < cw_nitems ? cw_menus[cw_items[i].menu] : "Example", i < cw_nitems ? cw_items[i].label : cw_cmds[i - cw_nitems].name, put, n > 0 ? t : "",
                    b && dt_same(e, b), c.e != e || c.pos < c.e->n);
                m2_free(b);
                m2_free(e);
            }
            continue;
        }
        cw_reset();
        expr_t *e = m2_new(NULL, 0, false);
        cursor_t c = { e, 0 }, at = { 0 };
        cw_type(&c, l);
        m2_as_stored(e);
        static cw_out_t r;
        wx a = w_line(e, &at);
        static char const *const errs[] = { "OK", "SYNTAX", "ABSENT", "MEMORY", "STOP", "LONG", "MATH", "SLOW" };
        if(!a) { printf("%s\tSYNTAX\t\t\tat %d\n", l, at.pos); m2_free(e); continue; }
        work_begin();
        cw_work(a, e, &r);
        work_end();
        t[0] = s[0] = 0;
        if(!r.err) {
            w_giac(r.val, t, sizeof t);
            expr_t *o = m2_new(NULL, 0, false);
            w_show(r.show, o);
            m2_to_ascii(o, s, sizeof s);
            /* what is written must be read back as the same */
            wx back = w_line(o, NULL);
            if(!back && wn[r.show].op != W_WORD) strcat(s, " !UNREADABLE");
            m2_free(o);
            snprintf(anst, sizeof anst, "%s", t);
        }
        printf("%s\t%s\t%s\t%s\t%s\n", l, errs[r.err], r.err ? r.why : t, r.note, s);
        fflush(stdout);
        if(getenv("SIM_CASWORK") && !r.err) {
            bool ok = cw_working(a, r.val);
            printf("  working %d\n", ok);
            extern struct expr **cas_work_rows; extern int cas_work_nrows;
            for(int i = 0; i < cas_work_nrows; i++) { if(cas_work_rows[i]) m2_to_linear(cas_work_rows[i], t, sizeof t); else t[0] = 0; printf("   | %s\n", t); m2_free(cas_work_rows[i]); }
            free(cas_work_rows); cas_work_rows = NULL; cas_work_nrows = 0;
        }
        m2_free(e);
    }
    fclose(f);
    return 0;
}
#endif
