/* V210CAS: a CAS page's lines worked out (casapp.h): one finished formula in, the answers as 2D maths out. And HOME's icon */
#include "casapp.h"
#include "cw.h"
#include "os.h"
#include "cas.h"
#include "parts.h"
#include "explorer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(CWD_LETTERS == WS_LETTERS, "casapp.h");

static void told(uint8_t const *as)
{
    if(memcmp(cw_assumed, as, sizeof cw_assumed)) { memcpy(cw_assumed, as, sizeof cw_assumed); cw_told = false; }
}
/* e as a tree, with the question that is asked about it */
static wx line_of(expr_t const *e, int letter, char *why)
{
    cw_reset();
    w_ans = NULL;
    wx a = w_line(e, NULL);
    if(!a) {
        if(cw_full) snprintf(why, 72, "Too long with everything put in");
        else if(w_unknown[0]) snprintf(why, 72, "There is no command %s", w_unknown);
        else snprintf(why, 72, "Can't read this formula");
        return 0;
    }
    if(w_is(a, "assume") || w_is(a, "forget")) { snprintf(why, 72, "Assume needs a line of its own: CATALOG, Assume"); return 0; }
    if(wn[a].op == W_STO) { snprintf(why, 72, "To give a letter a value: A=5"); return 0; }
    if(letter >= 0) { a = w_call("solve", a); w_add(a, w_sym(letter)); }
    return a;
}
static void why_not(cw_out_t const *r, char *why)
{
    static char const *const t[] = { [CW_SYNTAX] = "Can't read this formula", [CW_ABSENT] = "Needs giac: CGGIAC.CGP isn't here", [CW_MEMORY] = "Not enough memory for this one",
        [CW_STOP] = "Stopped: not worked out", [CW_LONG] = "The answer has too many parts", [CW_SLOW] = "Stopped after a minute: too hard" };
    snprintf(why, 72, "%s", r->err != CW_MATH && t[r->err] ? t[r->err] : r->why[0] ? r->why : "No answer found");
}
static void one(dcas_out_t *o, wx a)
{
    if(o->n == DOC_ROOTS) { o->more = true; return; }
    expr_t *e = m2_new(NULL, 0, false);
    if(e) { w_show(a, e); o->show[o->n++] = e; }
}

bool cwd_work(expr_t const *e, int letter, uint8_t const *as, dcas_out_t *o)
{
    LATE(casapp);
    static cw_out_t r;
    if(!cw_open()) { snprintf(o->why, sizeof o->why, "Not enough memory"); return false; }
    told(as);
    wx a = line_of(e, letter, o->why);
    if(a) {
        cw_work(a, e, &r);
        cw_leave();
        if(r.err) why_not(&r, o->why);
        else {
            snprintf(o->note, sizeof o->note, "%s", r.note);
            if(letter < 0) one(o, r.show);
            else if(wn[r.val].op == W_WORD) snprintf(o->why, sizeof o->why, "%s", w_name(r.val));
            else if(wn[r.val].op == W_LIST) { W_KIDS(k, r.val) one(o, k); }
            else one(o, r.val);
            if(cw_full || (o->n && !o->show[0]->n)) { snprintf(o->why, sizeof o->why, "The answer has too many parts"); while(o->n) m2_free(o->show[--o->n]); }
        }
    }
    cw_close();
    return o->n > 0;
}
bool cwd_assume(expr_t const *e, uint8_t *as, char *why)
{
    LATE(casapp);
    static cw_out_t r;
    if(!cw_open()) { snprintf(why, 72, "Not enough memory"); return false; }
    told(as);
    expr_t *x = m2_new(NULL, 0, false);
    bool ok = false;
    if(x) {
        cursor_t c = { x, 0 };
        for(char const *t = "assume("; *t; t++) m2_insert_char(&c, (uint8_t)*t);
        m2_insert_expr(&c, e);
        m2_insert_char(&c, ')');
        cw_reset();
        wx a = w_line(x, NULL);
        if(a && w_is(a, "assume")) { cw_work(a, x, &r); ok = !r.err; }
        m2_free(x);
    }
    if(ok) memcpy(as, cw_assumed, sizeof cw_assumed);
    else snprintf(why, 72, "Can be: a>0, a<0, a\x12""0 or n,integer");
    cw_close();
    return ok;
}
bool cwd_working(expr_t const *e, int letter, uint8_t const *as)
{
    LATE(casapp);
    static cw_out_t r;
    char why[72];
    if(!cw_open()) return false;
    told(as);
    wx a = line_of(e, letter, why);
    bool ok = false;
    if(a) { cw_work(a, e, &r); cw_leave(); ok = !r.err && (cw_working(a, r.val) || cw_steps(a, r.val)); }
    cw_close();
    return ok;
}
bool cwd_decimal(expr_t const *e, expr_t *out)
{
    LATE(casapp);
    if(!cw_open()) return false;
    cw_reset();
    w_ans = NULL;
    wx a = w_line(e, NULL), d = a ? cw_decimal(a) : 0;
    if(d) w_show(d, out);
    cw_close();
    return d != 0 && out->n;
}
bool cwd_name(char const *t, int n) { LATE(casapp); return cw_known(t, n, true) != NULL; }
/* a command at item i: one of the Catalog's items, or a name typed letter by letter, as far as its bracket */
static int letters_of(char const *k)
{
    static char const two[] = " desolve laplace ilaplace fourier ifourier ztrans invztrans ";
    char w[24];
    snprintf(w, sizeof w, " %.20s ", k);
    cw_cmd_t const *c = cw_cmd(k);
    return !strcmp(k, "diff") ? 254 : strstr(two, w) ? 6 : c && (c->flags & CM_VAR) ? 2 : 0;
}
int cwd_call(expr_t const *e, int i, int *letters)
{
    LATE(casapp);
    char t[34];
    int n = 0;
    *letters = 0;
    if(i < e->n && e->it[i].kind == IT_CHAR && e->it[i].code >= TOK_BASE) {
        char const *s = m2_token_text(e->it[i].code);
        n = s ? (int)strlen(s) : 0;
        if(!n || s[n - 1] != '(') return 0;
        char const *k = n > 2 ? cw_known(s, n - 1, false) : NULL;
        if(k) *letters = letters_of(k);
        return 1;
    }
    for(; i + n < e->n && n < 32 && e->it[i + n].kind == IT_CHAR; n++) {
        int c = e->it[i + n].code;
        if(c == '(') break;
        if(!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (n && c >= '0' && c <= '9') || c == '_' || c == 0x90 || c == 0x7F50)) break;
        t[n] = (char)(c == 0x90 ? 'x' : c == 0x7F50 ? 'i' : c);
    }
    if(n < 2 || n == 32) return 0;
    if(i + n >= e->n || e->it[i + n].kind != IT_CHAR || e->it[i + n].code != '(') return (n == 3 && !strncmp(t, "inf", 3)) || (n == 7 && !strncmp(t, "integer", 7)) ? n : 0;
    bool small = true;                              /* (two capitals are two letters: cw_tree.c) */
    for(int k = 0; k < n; k++) if(t[k] >= 'A' && t[k] <= 'Z') small = false;
    char const *k = cw_known(t, n, !small && n < 3);
    if(!k) return 0;
    *letters = letters_of(k);
    return n + 1;
}

/*--- the pages it had -----------------------------------------------------------------------------------------------------------------------------------*/
#define FOLDER "My files"
/* the number of a page this icon made: CAS.md 1, CAS 2.md 2; 0: another file */
static int page_no(char const *name)
{
    int n = 0, end = 0;
    if(!strcasecmp(name, "CAS.md")) return 1;
    return sscanf(name, "CAS %d.md%n", &n, &end) == 1 && end == (int)strlen(name) && n > 1 && n < 1000 ? n : 0;
}
/* V210CASUI: the CAS app was a document of My files at first: those pages, from TOOLS of the app it is now */
int cas_pages(bool open, void (*behind)(void), bool *home)
{
    LATE(casapp);
    enum { MOST = 40 };
    file_find_t *f = part_malloc(100 * sizeof *f);
    int no[MOST], n = 0, k = f ? df_find(FOLDER "\\CAS*.md", f, 100) : 0;
    for(int i = 0; i < k; i++) {
        int m = f[i].folder || f[i].cut ? 0 : page_no(f[i].name), j;
        if(!m || (n == MOST && m < no[n - 1])) continue;
        if(n < MOST) n++;
        for(j = n - 1; j > 0 && no[j - 1] < m; j--) no[j] = no[j - 1];         /* the newest first */
        no[j] = m;
    }
    free(f);
    if(!open || !n) return n;
    char t[MOST][12];
    popitem_t it[MOST];
    for(int i = 0; i < n; i++) { snprintf(t[i], sizeof t[i], no[i] > 1 ? "CAS %d" : "CAS", no[i]); it[i] = (popitem_t){ t[i], NULL, POP_RAW }; }
    int r = popup_list("CAS Pages", it, n, 0, behind);
    if(r < 0) { *home = popup_exit_key == K_HOME; return n; }
    char p[FX_PATH + 1];
    snprintf(p, sizeof p, FOLDER "\\%s.md", t[r]);
    *home = doc_open(p, 0);
    return n;
}
