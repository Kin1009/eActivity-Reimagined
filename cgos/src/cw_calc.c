/* V210CASUI: a line of the CAS app worked out (casapp.h cwd_line). The app is Calculate's own screen (calc.c, cas_on); what is different is
   here: letters stay letters until they are given a value, f(x)= makes a function, Ans is the last answer whatever it is.
   What the letters stand for is kept by calc.c (cas_defs): this part may be closed between two lines. */
#include "casapp.h"
#include "cw.h"
#include "os.h"
#include "cas.h"
#include "parts.h"
#include "giac_run.h"
#include "eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char const *trouble;                 /* why nothing can be put in for the letters */
static bool changed;                        /* something was: the line isn't as it was typed */
static cas_def_t const *def_of(int s) { return s >= 0 && s < WS_LETTERS && cas_defs && cas_defs[s].e ? &cas_defs[s] : NULL; }
static uint32_t letters_in(wx a)
{
    uint32_t m = 0;
    if(!a) return 0;
    if((wn[a].op == W_SYM || wn[a].op == W_DASH) && wn[a].sub < WS_LETTERS) m |= 1u << wn[a].sub;
    W_KIDS(k, a) m |= letters_in(k);
    return m;
}
static int fn_letter(wx a) { char const *n = wn[a].op == W_CALL ? w_name(a) : ""; return n[0] >= 'A' && n[0] <= 'Z' && !n[1] ? n[0] - 'A' : -1; }
/* the letters a command has for its own: diff(..,x), solve(..,[x,y]), limit(..,x,0), subst(..,x=3), desolve(..,x,y) */
static uint32_t own_letters(wx a)
{
    static char const second[] = " integrate limit sum product solve csolve nsolve linsolve series subst collect compsq coeff degree resultant discriminant symb2poly poly2symb "
        "eliminate sturmab grad hessian divergence curl laplacian curvature fMin fMax fseries seq charpoly ", rest[] = " diff desolve rsolve laplace ilaplace fourier ifourier ztrans invztrans lagrange ";
    if(wn[a].op != W_CALL) return 0;
    char w[28];
    snprintf(w, sizeof w, " %.24s ", w_name(a));
    bool all = strstr(rest, w) != NULL;
    if(!all && !strstr(second, w)) return 0;
    uint32_t m = 0;
    int i = 0;
    W_KIDS(k, a) {
        if(i && (all || i == 1)) {
            if(wn[k].op == W_REL) m |= letters_in(wn[k].kid);
            else m |= letters_in(k);
            if(fn_letter(k) >= 0) m |= 1u << fn_letter(k);
        }
        i++;
    }
    return m;
}
static wx with_args(wx a, int n, uint8_t const *arg, wx const *v, uint32_t in, int deep)      /* a function's rule, its letters replaced, all at once */
{
    if(!a || cw_full || deep > 60) return 0;
    if(wn[a].op == W_SYM) for(int i = 0; i < n; i++) if(wn[a].sub == arg[i]) return w_copy(v[i]);
    if(own_letters(a) & in) trouble = "Too involved: work out the inside first";
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) { wx t = with_args(k, n, arg, v, in, deep + 1); if(!t) return 0; w_add(r, t); }
    return r;
}
/* a with what its letters stand for; own: those that stay letters here */
static wx put_in(wx a, uint32_t own, int deep)
{
    static char why[48];
    if(!a || cw_full || trouble) return 0;
    if(deep > 60) { trouble = "These letters go round in circles"; return 0; }
    cas_def_t const *d;
    if(wn[a].op == W_SYM && (d = def_of(wn[a].sub)) && !(own >> wn[a].sub & 1)) {
        changed = true;
        if(d->nargs) { snprintf(why, sizeof why, "%c is a function: %c(x)", m2_shown_letter('A' + wn[a].sub), m2_shown_letter('A' + wn[a].sub)); trouble = why; return 0; }
        return put_in(w_line(d->e, NULL), own, deep + 12);
    }
    int f = fn_letter(a), dash = 0;
    if(wn[a].op == W_DASH && wn[a].kid) { f = wn[a].sub; dash = wn[a].val; }
    if(f >= 0 && !(own >> f & 1)) {
        d = def_of(f);
        if(!d || !d->nargs) {
            if(dash && (f < 5 || f > 7)) return w_copy(a);
            snprintf(why, sizeof why, "%c( has no rule yet: %c(x)=", m2_shown_letter('A' + f), m2_shown_letter('A' + f));
            trouble = why;
            return 0;
        }
        changed = true;
        wx v[4] = { 0 };
        int n = 0;
        uint32_t in = 0;
        W_KIDS(k, a) { if(n == 4) break; v[n] = put_in(k, own, deep + 1); if(!v[n]) return 0; in |= letters_in(v[n]); n++; }
        if(n != d->nargs || (dash && n != 1)) { trouble = "Not that many values in its bracket"; return 0; }
        uint32_t mine = 0;
        for(int i = 0; i < n; i++) mine |= 1u << d->arg[i];
        wx body = put_in(w_line(d->e, NULL), own | mine, deep + 12);
        if(dash && body) {                          /* f'(2): the slope of its rule, there */
            wx s = w_call("diff", body);
            w_add(s, w_sym(d->arg[0]));
            w_add(s, w_int(dash));
            if(wn[v[0]].op == W_SYM && wn[v[0]].sub == d->arg[0]) return s;
            wx r = w_call("subst", s);
            w_add(r, w_new(W_REL, WR_EQ, w_sym(d->arg[0]), v[0]));
            return r;
        }
        return with_args(body, n, d->arg, v, in, 0);
    }
    uint32_t mine = own_letters(a);
    bool ode = w_is(a, "desolve") || w_is(a, "rsolve");
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    int i = 0;
    W_KIDS(k, a) {
        /* the letter it is for is there in what it is of, and where it is named; a limit or a start has its value */
        bool named = i == 1 && wn[k].op != W_REL;
        wx t = !mine || (i > 1 && !ode && !w_is(a, "diff")) ? put_in(k, own, deep + 1) : named ? w_copy(k) : put_in(k, own | mine, deep + 1);
        if(!t) return 0;
        w_add(r, t);
        i++;
    }
    return r;
}

static bool chr(expr_t const *e, int i, int c) { return i >= 0 && i < e->n && e->it[i].kind == IT_CHAR && e->it[i].code == c; }
static int letter(expr_t const *e, int i)
{
    int c = i >= 0 && i < e->n && e->it[i].kind == IT_CHAR ? e->it[i].code : 0;
    return c >= 'A' && c <= 'Z' ? c - 'A' : c == 0x90 ? WS_X : c == 0xE647 ? WS_THETA : c == 'r' ? WS_R : c >= 'a' && c <= 'z' && c != 'e' ? c - 'a' : -1;
}
/* f(x)= or f(x,y):= at the start: its rule begins at the item given back; 0: it is something else */
static int rule_at(expr_t const *e, int *f, cas_def_t *d)
{
    int i = 2;
    if((*f = letter(e, 0)) < 0 || *f >= 26 || !chr(e, 1, '(')) return 0;
    d->nargs = 0;
    while(d->nargs < 4 && letter(e, i) >= 0) {
        d->arg[d->nargs++] = (uint8_t)letter(e, i++);
        if(!chr(e, i, ',')) break;
        i++;
    }
    if(!d->nargs || !chr(e, i, ')')) return 0;
    i++;
    while(chr(e, i, ' ')) i++;
    i += chr(e, i, ':');
    return chr(e, i, '=') && i + 1 < e->n ? i + 1 : 0;
}
static expr_t *shown(wx a) { expr_t *e = m2_new(NULL, 0, false); if(e) w_show(a, e); return e; }
static wx last;                             /* Ans */
static bool each;                           /* ... is x=2 or x=3: the line is worked out for each of them */
static wx ans_now(void) { changed = true; return !last ? 0 : each ? w_word("Ans") : w_copy(last); }
static bool has_ans(wx a) { if(wn[a].op == W_WORD && !strcmp(w_name(a), "Ans")) return true; W_KIDS(k, a) if(has_ans(k)) return true; return false; }
static wx with_ans(wx a, wx v)
{
    if(!a || cw_full) return 0;
    if(wn[a].op == W_WORD && !strcmp(w_name(a), "Ans")) return w_copy(v);
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) w_add(r, with_ans(k, v));
    return r;
}
static wx roots_of(wx a)                    /* x=2 or x=3: [2,3]; 0: not that */
{
    if(!a || wn[a].op != W_OR) return 0;
    wx r = w_new(W_LIST, 0, 0, 0), x = wn[wn[a].kid].kid;
    W_KIDS(k, a) {
        if(wn[k].op != W_REL || wn[k].sub != WR_EQ || wn[wn[k].kid].op != W_SYM || !w_same(wn[k].kid, x)) return 0;
        w_add(r, w_copy(wn[wn[k].kid].next));
    }
    return r;
}

/* the line as a tree, Ans and the letters' values in it. *set: the letter it gives a value (-1: none) */
static wx ready(expr_t const *e, expr_t const *ans, cas_line_t *o, int *set)
{
    cw_reset();
    changed = false;
    w_ans = NULL;
    last = ans ? w_line(ans, NULL) : 0;
    wx const roots = roots_of(last);
    each = roots != 0;
    if(roots) last = roots;
    if(last && wn[last].op == W_REL && wn[last].sub == WR_EQ && wn[wn[last].kid].op == W_SYM) last = wn[wn[last].kid].next;
    w_ans = ans_now;
    *set = -1;
    o->at = (cursor_t){ NULL, 0 };
    wx a = w_line(e, &o->at);
    if(!a) {
        o->err = cw_full ? CL_MATH : CL_SYNTAX;
        if(cw_full) snprintf(o->why, sizeof o->why, "The line is too long");
        else if(w_unknown[0]) {
            for(char *t = w_unknown; *t; t++) if(*t >= 'A' && *t <= 'Z') *t = (char)(*t + 32);
            snprintf(o->why, sizeof o->why, "There is no command %s", w_unknown);
        }
        return 0;
    }
    changed |= wn[a].op == W_STO;
    if(wn[a].op == W_STO) { *set = wn[wn[a].kid].sub; a = wn[wn[a].kid].next; }     /* 5->A, A:=5 */
    else if(wn[a].op == W_REL && wn[a].sub == WR_EQ && wn[wn[a].kid].op == W_SYM && wn[wn[a].kid].sub < WS_LETTERS && !w_has(wn[wn[a].kid].next, wn[wn[a].kid].sub)) {
        *set = wn[wn[a].kid].sub;                                                   /* A=5 */
        a = wn[wn[a].kid].next;
        o->said = changed = true;
    }
    wn[a].next = 0;
    if(*set >= 0 && w_name(a)[0] && wn[a].op == W_WORD) { o->err = CL_SYNTAX; return 0; }
    trouble = NULL;
    /* x+y=3,x-y=1: together */
    if(wn[a].op == W_SEQ) {
        bool all = true;
        int n = 0;
        W_KIDS(k, a) { all = all && wn[k].op == W_REL && wn[k].sub == WR_EQ && letters_in(k); n++; }
        if(all && n > 1 && n < 9) {
            wx es = w_new(W_LIST, 0, 0, 0), vs = w_new(W_LIST, 0, 0, 0);
            uint32_t m = letters_in(a);
            int c = 0;
            W_KIDS(k, a) w_add(es, w_copy(k));
            for(int i = WS_LETTERS; i-- > 0;) if((m >> i & 1) && !def_of(i)) c++;
            for(int k = 0; k < WS_LETTERS; k++) {                       /* (x first; x, y and z when there are more letters) */
                int const i = !k ? WS_X : k <= WS_X ? k - 1 : k;
                if((m >> i & 1) && !def_of(i) && (c == n || i >= 23)) w_add(vs, w_sym(i));
            }
            changed = true;
            a = w_call("solve", es);
            w_add(a, vs);
        }
    }
    uint32_t own = 0;
    if((wn[a].op == W_REL || wn[a].op == W_AND || wn[a].op == W_OR) && w_has(a, WS_X)) own = 1u << WS_X;      /* (an equation is solved for x, whatever x is) */
    wx b = w_is(a, "assume") ? w_copy(a) : put_in(a, own, 0);
    if(b && roots && has_ans(b)) {
        wx all = w_new(W_LIST, 0, 0, 0);
        W_KIDS(k, roots) w_add(all, with_ans(b, k));
        b = cw_full ? 0 : all;
    }
    if(!b) {
        o->err = CL_MATH;
        snprintf(o->why, sizeof o->why, "%s", trouble ? trouble : "Too long with everything put in");
    }
    return b;
}
static void told(void) { if(memcmp(cw_assumed, cas_assumed, sizeof cw_assumed)) { memcpy(cw_assumed, cas_assumed, sizeof cw_assumed); cw_told = false; } }

static void functions(void) { w_funcs = 0; for(int i = 0; i < 26; i++) if(cas_defs[i].e && cas_defs[i].nargs) w_funcs |= 1u << i; }

/* a command spelled out without its bracket (solve x=2): its name; its letters times each other would be no answer to anybody */
static char const *no_bracket(expr_t const *e, int *at)
{
    for(int i = 0; i < e->n; i++) {
        char t[31];
        int n = 0;
        for(int k; i + n < e->n && n < 30 && e->it[i + n].kind == IT_CHAR; n++) {
            k = e->it[i + n].code;
            k = k == 0x90 ? 'x' : k == 0x7F50 ? 'i' : k >= 'A' && k <= 'Z' ? k + 32 : k;
            if(k < 'a' || k > 'z') break;
            t[n] = (char)k;
        }
        if(chr(e, i + n, '(')) { i += n; continue; }
        for(int m = n; m >= 4; m--) { char const *k = cw_known(t, m, false); if(k && strlen(k) >= 4) { static char as_typed[31]; *at = i + m; t[m] = 0; return strcpy(as_typed, t); } }
    }
    return NULL;
}
bool cwd_line(expr_t const *e, expr_t const *ans, cas_line_t *o)
{
    LATE(casapp);
    static cw_out_t r;
    memset(o, 0, sizeof *o);
    int bare;
    char const *w = no_bracket(e, &bare);
    if(w) { o->err = CL_SYNTAX; o->at = (cursor_t){ (expr_t *)e, bare }; snprintf(o->why, sizeof o->why, "%s needs its bracket: %s(", w, w); return false; }
    if(!cw_open()) { o->err = CL_MEMORY; return false; }
    told();
    functions();
    cas_def_t d = { 0 };
    int f, from = rule_at(e, &f, &d), set;
    if(from) {                                      /* a function: its rule is read, not worked out */
        expr_t *body = m2_copy_range(e, from, e->n);
        cursor_t at = { 0 };
        cw_reset();
        w_ans = NULL;
        w_funcs |= 1u << f;                         /* (its own letter in its rule: that function, not a letter times a bracket) */
        wx b = body ? w_line(body, &at) : 0;
        if(!b || wn[b].op == W_STO) { o->err = CL_SYNTAX; o->at = (cursor_t){ (expr_t *)e, from + (at.e == body ? at.pos : 0) }; m2_free(body); }
        else if(w_has_call(b, (char[2]){ (char)('A' + f), 0 })) { o->err = CL_MATH; snprintf(o->why, sizeof o->why, "A function can't be made of itself"); m2_free(body); }
        else {
            m2_free(cas_defs[f].e);
            d.e = body;
            cas_defs[f] = d;
            o->show = shown(w_word("Done"));
            o->noans = true;
        }
        w_funcs = 0;
        cw_close();
        return !o->err;
    }
    wx a = ready(e, ans, o, &set);
    if(a) {
        cw_cplx = ev_complex != 0;
        if(each && changed && wn[a].op == W_LIST) {         /* (after x=2 or x=3: one after the other, each written as short as it goes) */
            wx all = w_new(W_LIST, 0, 0, 0);
            r.err = 0;
            for(wx k = wn[a].kid; k && !r.err;) { wx const next = wn[k].next; wx one = w_copy(k); cw_work(one, e, &r); if(!r.err) w_add(all, w_copy(r.val)); k = next; }
            r.val = r.show = all;
        }
        else cw_work(a, e, &r);
        cw_leave();
        cw_cplx = false;
        if(!r.err && !ev_complex && w_has(r.val, WS_I) && !w_has(a, WS_I) && cw_ordinary(a)) {      /* the root of -4: as Calculate says it */
            o->err = CL_NONREAL;
            snprintf(o->why, sizeof o->why, "It has i: set Complex Mode\nto a+bi in SETTINGS, then EXE");
        }
        else if(r.err) {
            static char const *const t[] = { [CW_ABSENT] = "Needs giac: CGGIAC.CGP isn't here", [CW_LONG] = "The answer has too many parts", [CW_SLOW] = "Stopped after a minute: too hard" };
            o->err = r.err == CW_SYNTAX ? CL_SYNTAX : r.err == CW_MEMORY ? CL_MEMORY : r.err == CW_STOP ? CL_STOP : CL_MATH;
            snprintf(o->why, sizeof o->why, "%s", r.err != CW_MATH && r.err < (int)(sizeof t / sizeof *t) && t[r.err] ? t[r.err] : r.why);
        }
        else if(set >= 0 && (wn[r.val].op == W_WORD || w_has(r.val, set))) {
            if(wn[r.val].op == W_SYM) { m2_free(cas_defs[set].e); cas_defs[set] = (cas_def_t){ 0 }; o->show = shown(r.val); }        /* a=a: a letter again */
            else { o->err = CL_MATH; snprintf(o->why, sizeof o->why, wn[r.val].op == W_WORD ? "That is no value for a letter" : "A letter can't be made of itself"); }
        }
        else {
            snprintf(o->note, sizeof o->note, "%s", r.note);
            if(w_is(a, "assume")) memcpy(cas_assumed, cw_assumed, sizeof cas_assumed);
            o->show = shown(r.show);
            if(o->show && (cw_full || !o->show->n)) { m2_free(o->show); o->show = NULL; }
            if(!o->show) { o->err = CL_MATH; snprintf(o->why, sizeof o->why, "The answer has too many parts"); }
            else if(wn[r.val].op == W_WORD || w_is(a, "assume")) o->noans = true;
            else {
                wx v = r.val;
                if(wn[v].op == W_LIST && wn[v].kid && !wn[wn[v].kid].next) v = wn[v].kid;       /* (one solution) */
                if(!w_same(r.show, v) && !roots_of(r.show)) o->ans = shown(v);
                if(changed) o->filled = shown(a);
            }
            if(o->show && set >= 0) {
                m2_free(cas_defs[set].e);
                cas_defs[set] = (cas_def_t){ .e = m2_copy(o->ans ? o->ans : o->show, NULL, 0) };
                if(o->said) {                       /* A=5: as it was written; Ans is the 5 */
                    if(!o->ans) o->ans = m2_copy(o->show, NULL, 0);
                    m2_free(o->show);
                    o->show = shown(w_new(W_REL, WR_EQ, w_sym(set), w_copy(r.val)));
                    if(set == WS_X) snprintf(o->note, sizeof o->note, "x stays that: VARIABLE clears it");
                }
            }
        }
    }
    last = 0;
    w_ans = NULL;
    w_funcs = 0;
    cw_close();
    return !o->err;
}
/* CG100+'s own Working of a line whose answer is known: val as cwd_line gave it (ans, or show) */
bool cwd_line_working(expr_t const *e, expr_t const *val)
{
    LATE(casapp);
    bool ok = false;
    if(!cw_open()) return false;
    told();
    functions();
    cw_reset();
    w_ans = NULL;
    wx a = w_line(e, NULL), v = a ? w_line(val, NULL) : 0;
    if(roots_of(v)) v = roots_of(v);
    if(v && wn[v].op != W_LIST && (wn[a].op == W_REL || w_is(a, "solve"))) v = w_new(W_LIST, 0, v, 0);
    if(v) ok = cw_working(a, v) || cw_steps(a, v);
    cw_leave();
    w_funcs = 0;
    cw_close();
    return ok;
}
/* what a command's name types: its sign with its boxes, or name( ) */
void cwd_put(char const *name, char *w, int size)
{
    static char const *const boxes[] = { "integrate(|,x)", "diff(|,x)", "limit(|,x,)", "sum(|,,,)", "product(|,,,)", "root(|,)", "logb(|,)", "factorial(|)", "comb(|,)", "perm(|,)", "assume(|a>0)" };
    snprintf(w, size, "%s(|)", name);
    for(unsigned i = 0; i < sizeof boxes / sizeof *boxes; i++) if(!strncmp(boxes[i], name, strlen(name)) && boxes[i][strlen(name)] == '(') snprintf(w, size, "%s", boxes[i]);
}
/* a word typed letter by letter, up to the cursor, and then its bracket: the command it is, as one item or as its sign, instead of the letters */
bool cwd_word(cursor_t *c)
{
    LATE(casapp);
    char t[32], w[36];
    int n = 0;
    expr_t *e = c->e;
    for(int i = c->pos - 1; i >= 0 && n < 30 && e->it[i].kind == IT_CHAR; i--) {
        int k = e->it[i].code;
        k = k == 0x90 ? 'x' : k == 0x7F50 ? 'i' : k;
        if(!((k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == '_')) break;
        n++;
    }
    for(int i = 0; i < n; i++) { int k = e->it[c->pos - n + i].code; t[i] = (char)(k == 0x90 ? 'x' : k == 0x7F50 ? 'i' : k); }
    for(int k = 0; n - k >= 2; k++) {
        if(t[k] >= '0' && t[k] <= '9') continue;
        if(n - k == 2 && ((k && !(t[k - 1] >= '0' && t[k - 1] <= '9')) || (t[k] | 32) != 'l' || (t[k + 1] | 32) != 'n')) break;      /* (ln is the one of two letters nobody means as a product) */
        char const *name = cw_known(t + k, n - k, false);
        if(!name) continue;
        cwd_put(name, w, sizeof w);
        char *end = c->pos < e->n ? strstr(w, "(|)") : NULL;
        if(end && !end[3]) end[1] = 0;              /* (something is there already, right of the cursor: it goes into the bracket) */
        m2_delete_range(e, c->pos - (n - k), c->pos);
        c->pos -= n - k;
        cw_type(c, w);
        return true;
    }
    return false;
}
