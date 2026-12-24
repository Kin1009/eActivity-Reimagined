/* CG100+: the Catalog of OS 02.20: its category tree, History with pins, All
   (A to Z with the letter jump, and Symbol) and what each item inserts.

   The lists are tables (catalog_data.h, made by tools/mkcatalog.py) that
   point at the OS's own strings in flash. An item inserts its text; a name of
   more than one character is one token, as the OS types and deletes it,
   whether or not the evaluator can compute it yet.

   Measured on the real OS: a list shows 5 rows, UP/DOWN wrap, PGUP/PGDOWN go
   to the window's edge and then 5 at a time; BACK or LEFT goes up a level
   with its row still lit; AC or CATALOG closes everything. Rows are picked by
   their badge (1-9, 0, then A-Z: M to Z need ALPHA), and in All's letter list
   any letter key goes straight to that letter, with or without ALPHA. */
#include "os.h"
#include "osfont.h"
#include "catalog.h"
#include "coldstr.h"
#include "advanced.h"
#include "giac_fb.h"
#include "settings.h"
#include "board.h"
#include "fn_dist.h"
#include "fn_stat.h"     /* ST3 */
#include "eval.h"        /* UX6: ev_angle for the trig hints */
#include <stdio.h>
#include "catalog_data.h"
#include "inflate.h"
#include "x_formula.h"       /* PFIX4: search by topic opens forms */
#include "x_eqx.h"
#include "x_solve.h"
#include "database.h"     /* V1CONST: Catalog > Sci Constants */
#include "apps.h"          /* NOV0FIX2: recur_run */
#include "popup_panel.h"
#include "onboard.h"         /* V1ONB: the welcome tour */
#include "database.h"        /* V110LEARN: Formulae */
#include "homesearch.h"      /* V110SEARCH: HOME's own rows */
#include "country.h"         /* V200COUNTRY: the lists' order */
#include "sci.h"             /* HOME's Science */
#include <string.h>

void (*catalog_behind)(void);

//--- Items -------------------------------------------------------------------

#ifdef M2_HOST
extern uint8_t const *m2_os;      /* simulator: the OS image */
static char const *os_str(uint32_t a) { return (char const *)m2_os + (os_rom(a) - 0x80000000u); }
#else
static char const *os_str(uint32_t a) { return (char const *)os_rom(a); }   /* 02.00: osfont.h */
#endif

enum { A_TEXT, A_ABS, A_DERIV, A_DERIV2, A_INTEG, A_SUM, A_LOGB, A_EPOW, A_POW10, A_CBRT, A_SQRT,
       A_NROOT, A_INV, A_SQR, A_POWB, A_AFTER, A_BOTH, A_BRACES, A_PLAIN, A_EXP10, A_FRAC, A_TOKEN };

static char const *item_label(int i)
{
    int w = cat_info[i] & 3;
    return w < 3 ? os_str(cat_windows[w] + cat_off[i]) : cat_own + cat_off[i];
}

static char const *row_name(uint16_t n)
{
    return n & 0x8000 ? cat_own + (n & 0x7fff) : os_str(cat_windows[0] + n);
}

/* Bytes of the Casio character at s */
static int char_len(char const *s)
{
    uint8_t c = (uint8_t)s[0];
    return (c == 0x7f || (c >= 0xe5 && c <= 0xe7)) && s[1] ? 2 : 1;
}

static uint16_t char_code(char const *s)
{
    return char_len(s) == 2 ? (uint16_t)(((uint8_t)s[0] << 8) | (uint8_t)s[1]) : (uint8_t)s[0];
}

/* The bytes of item i's label that are typed: without the note after " ("
   ("n (Statistics)"). *open: the bytes up to and including a function's "(",
   or 0 if it is not a function. */
static int typed_len(int i, int *open)
{
    char const *s = item_label(i);
    int n = (int)strlen(s);
    char const *note = strstr(s, " (");
    if(note) n = (int)(note - s);
    *open = 0;
    if(n > 1 && s[n - 1] == ')' && s[0] != '[')
        for(int k = 0; k < n; k += char_len(s + k))
            if(s[k] == '(') { *open = k + 1; break; }
    return n;
}

/* Two token blocks: values (variables, units) sit below TOK_BASE, so that a
   power typed after one raises it; functions and operators sit above, where
   a power gets its own empty base, as after "(" */
#define CAT_TOK_VALUE 0xD000
#define CAT_TOK_FN    0xF100

static int tok_item(uint16_t code)
{
    return code >= CAT_TOK_FN ? code - CAT_TOK_FN : code - CAT_TOK_VALUE;
}

static int const_of_item(int i)
{
    return i >= CAT_SCICONST_FIRST && i < CAT_SCICONST_FIRST + CAT_SCICONST_N ? i - CAT_SCICONST_FIRST : -1;
}

/* EACT1: a token by name, for files that outlive the order of the list (g4e.c): its label and whether
   it is a value (NULL: not one of ours); and the token with that label (0: none) */
char const *cat_token_name(uint16_t code, bool *value)
{
    LATE(catalog);
    *value = code < CAT_TOK_FN;
    int i = tok_item(code);
    return i >= 0 && i < CAT_ITEMS ? item_label(i) : NULL;
}
uint16_t cat_token_find(char const *name, bool value)
{
    LATE(catalog);
    for(int i = 0; i < CAT_ITEMS; i++) if(!strcmp(item_label(i), name)) return (uint16_t)((value ? CAT_TOK_VALUE : CAT_TOK_FN) + i);
    return 0;
}

int cat_token_const(uint16_t code)
{
    LATE(catalog);
    return code >= CAT_TOK_VALUE && code < CAT_TOK_VALUE + CAT_ITEMS ? const_of_item(code - CAT_TOK_VALUE) : -1;
}

void cat_token_text(uint16_t code, char *out, int size)
{
    LATE(catalog);
    int i = tok_item(code), open, n = 0;
    out[0] = 0;
    if(i < 0 || i >= CAT_ITEMS) return;
    int len = typed_len(i, &open), act = cat_info[i] >> 2;
    if(open) len = open;
    if(len > size - 3) len = size - 3;
    if(act == A_BOTH) out[n++] = ' ';
    memcpy(out + n, item_label(i), len);
    n += len;
    if(act == A_BOTH || act == A_AFTER) out[n++] = ' ';
    out[n] = 0;
}

void cat_token_ascii(uint16_t code, char *out, int size)
{
    LATE(catalog);
    if(cat_token_const(code) >= 0) { db_const_ascii(cat_token_const(code), out, size); return; }   /* SCSYM: its value */
    char name[32];
    cat_token_text(code, name, sizeof name);
    char const *own = dist_token_ascii(name);   /* P( Q( R( p xInv ...: fn_dist.c */
    if(!own) { int it = tok_item(code); if(it >= 0 && it < CAT_ITEMS) own = stat_token_ascii(item_label(it)); }   /* ST3: x-bar, minX, a (Regression) ...: fn_stat.c */
    if(own) { snprintf(out, size, "%s", own); return; }
    static struct { uint16_t code; char const *ascii; } const map[] = {
        { 0xA9, "*" }, { 0xB9, "/" }, { 0x87, "~" }, { 0x86, "sqrt" }, { 0x90, "x" },
        { 0xE64F, "pi" }, { 0xE5C2, "^2" }, { 0xE691, ">" }, { 0xE647, "theta" },
        { 0xE5B1, "nPr" }, { 0x1C, "nCr" },
    };
    /* names the evaluator would read as a product of variables (eV, MSe,
       ReP(2)): they get a "?" in front, a Syntax ERROR until some package
       registers the name */
    char t[32];
    cat_token_text(code, t, sizeof t);
    int n = 0;
    bool inverse = false;
    for(char const *s = t; *s && n < size - 8; s += char_len(s)) {
        uint16_t c = char_code(s);
        char const *a = NULL;
        if(c == ' ') continue;
        if(c == 0xE5CA) { inverse = true; continue; }       /* sinh\u207b\u00b9( -> asinh( */
        for(unsigned k = 0; k < sizeof map / sizeof *map; k++)
            if(map[k].code == c) a = map[k].ascii;
        if(a) while(*a) out[n++] = *a++;
        else out[n++] = (c < 0x7f && c >= 0x20) ? (char)c : '?';
    }
    out[n] = 0;
    bool letters = n > 0;
    for(int k = 0; k < n; k++)
        if(!((out[k] >= 'A' && out[k] <= 'Z') || out[k] == 'e' || out[k] == 'i')) letters = false;
    letters = (letters && code < CAT_TOK_FN)
        || !strcmp(out, "P(") || !strcmp(out, "Q(") || !strcmp(out, "R(") || !strcmp(out, "ReP(");
    if((inverse || letters) && n < size - 1) {
        memmove(out + 1, out, n + 1);
        out[0] = inverse ? 'a' : '?';
    }
}

//--- Command help: one table (tools/mkcatalog.py HELP), read here -------------------

static int help_of(int item)
{
    int lo = 0, hi = CAT_HELP_N - 1;
    while(lo <= hi) {
        int m = (lo + hi) / 2;
        if(cat_help_item[m] == item) return m;
        if(cat_help_item[m] < item) lo = m + 1;
        else hi = m - 1;
    }
    return -1;
}
/* V110FIXES: the help text (9 KB) is kept as zlib, 5 KB less of the 2 MiB, and unpacked once, at its first use */
static char const *help_spec(int h)
{
    static char *text;
    if(!text) {
        char *t = malloc(CAT_HELP_LEN);
        if(!t || zinflate_packed((uint8_t *)t, CAT_HELP_LEN, cat_help_z, sizeof cat_help_z) != CAT_HELP_LEN) {
            free(t);
            return "\0";                /* (no memory: no help, no words) */
        }
        text = t;
    }
    return text + cat_help_off[h];
}
static char const *help_keys(int h) { char const *s = help_spec(h); return s + strlen(s) + 1; }

int cat_help_by_name(char const *name)
{
    LATE(catalog);
    size_t n = strlen(name);
    for(int h = 0; h < CAT_HELP_N; h++)
        if(cat_help_item[h] >= CAT_ALG_FIRST && !strncmp(item_label(cat_help_item[h]), name, n)) return h;
    return -1;
}

int cat_help_args(int h, cat_arg_t *a, int max, bool *more)
{
    LATE(catalog);
    char const *s = help_spec(h);
    int n = 0;
    if(more) *more = false;
    while(*s) {
        char const *end = strchr(s, ',');
        int len = end ? (int)(end - s) : (int)strlen(s);
        if(len == 1 && *s == '*') { if(more) *more = true; }
        else if(n < max) {
            cat_arg_t *x = &a[n++];
            char const *p = s, *stop = s + len;
            int k = 0;
            x->opt = *p == '?';
            if(x->opt) p++;
            while(p < stop && *p != ':' && k < (int)sizeof x->name - 1) x->name[k++] = *p++;
            x->name[k] = 0;
            x->type = p + 1 < stop ? p[1] : 'x';
            p += 2;
            k = 0;
            if(p < stop && *p == ':')
                for(p++; p < stop && k < (int)sizeof x->note - 1; ) x->note[k++] = *p++;
            x->note[k] = 0;
        }
        s += len;
        if(*s == ',') s++;
    }
    return n;
}

char const *cat_type_text(char type)
{
    LATE(catalog);
    switch(type) {
    case 'p': return "a point, typed (x,y)";
    case 'c': return "a vector, typed (a,b,c)";
    case 'l': return "a list, typed (a,b,c,...)";
    case 'm': return "a matrix, typed ((a,b),(c,d))";
    case 'e': return "an expression";
    case 'q': return "an equation";
    case 's': return "a letter";
    case 'n': return "a whole number";
    case 'v': return "a number";
    case 'x': return "a value or an expression";       /* UX6: was empty */
    }
    return "";
}

/* UX6: words: the hint bar's first row, "trigsolve(equation, then, if you like: variable,
   from, to)"; else (error messages, the Help page) "trigsolve(equation,variable,from,to)".
   No [ ]. *a0 .. *a1: the bytes of argument arg's name (both 0 if there is none) */
static void signature(int h, char *out, int size, int arg, int *a0, int *a1, int words)
{
    cat_arg_t a[CAT_ARGS_MAX];
    bool more, opt = false;
    int na = cat_help_args(h, a, CAT_ARGS_MAX, &more), n = 0, o0 = 0, o1 = 0;
    char const *s = item_label(cat_help_item[h]);
    while(*s && n < size - 8) { out[n++] = *s; if(*s++ == '(') break; }
    for(int i = 0; i < na && n < size - 8; i++) {
        char const *sep = !i ? "" : words ? ", " : ",";
        if(words && a[i].opt && !opt) { sep = !i ? "if you like: " : words > 1 ? ", then, if you like: " : ", if you like: "; opt = true; }
        while(*sep && n < size - 8) out[n++] = *sep++;
        if(i == arg) o0 = n;
        for(char const *p = a[i].name; *p && n < size - 8; ) out[n++] = *p++;
        if(i == arg) o1 = n;
    }
    if(more && n < size - 8) { char const *m = words ? ", ..." : ",..."; while(*m) out[n++] = *m++; }
    out[n++] = ')';
    out[n] = 0;
    if(a0) *a0 = o0;
    if(a1) *a1 = o1;
}

void cat_help_signature(int h, char *out, int size, int arg, int *a0, int *a1)
{
    LATE(catalog);
    signature(h, out, size, arg, a0, a1, 0);
}

/* UX6: a note "@F" / "@T" is the angle unit's whole turn: "0 (in degrees now)", "360 (in
   degrees now)", "2\xd0 (in radians now)"; any other note as it is */
static void note_text(char const *n, char *out, int size)
{
    static char const *const unit[3] = { "radians", "degrees", "gradians" };
    static char const *const turn[3] = { "2\xd0", "360", "400" };
    int u = ev_angle >= 0 && ev_angle <= 2 ? ev_angle : 1;
    if(!strcmp(n, "@F")) snprintf(out, size, "0 (in %s now)", unit[u]);
    else if(!strcmp(n, "@T")) snprintf(out, size, "%s (in %s now)", turn[u], unit[u]);
    else snprintf(out, size, "%s", n);
}

/* UX6: the font a hint row fits in: the menu font, else the condensed one (plain
   ASCII only: it has no theta, sigma or superscripts), else -1 */
static int hint_font(char const *s, int room)
{
    if(os_text_width(OSF_MENU, s) <= room) return OSF_MENU;
    for(char const *p = s; *p; p++) if((unsigned char)*p >= 0x80 || (unsigned char)*p < 0x20) return -1;
    if(os_text_width(OSF_NARROW, s) <= room) return OSF_NARROW;
    return -1;
}

/* The name a category row gives the item ("Circle Through 3 Points"), or NULL */
static char const *item_name(int item)
{
    /* OPT1: the row of every item looked up once (the search asked for each item and word, every key) */
    static int16_t row[CAT_ITEMS];
    static bool made;
    if(!made) {
        for(int i = 0; i < CAT_ITEMS; i++) row[i] = -1;
        for(int r = CAT_NAMED_UK - 1; r >= 0; r--)
            if(cat_names[r] && cat_refs[r] < CAT_ITEMS) row[cat_refs[r]] = (int16_t)r;
        made = true;
    }
    if(item >= 0 && item < CAT_ITEMS) return row[item] >= 0 ? row_name(cat_names[row[item]]) : NULL;
    for(int r = 0; r < CAT_NAMED_UK; r++)
        if(cat_refs[r] == item && cat_names[r]) return row_name(cat_names[r]);
    return NULL;
}

/* Does this character open a function's bracket? Its help row, or -1. */
static bool opens(uint16_t code, int *help)
{
    *help = -1;
    if(code >= TOK_BASE && code < CAT_TOK_FN) return code != TOK_ANS;
    if(code < CAT_TOK_FN) return false;
    char t[32];
    cat_token_text(code, t, sizeof t);
    int n = (int)strlen(t);
    if(!n || t[n - 1] != '(') return false;
    *help = help_of(code - CAT_TOK_FN);
    if(*help >= 0 && !*help_spec(*help)) *help = -1;
    return true;
}

bool cat_hint_typed;                    /* NOV4FIX2: the bracket the hint is for has something typed in it */
int cat_hint_find(expr_t const *line, cursor_t const *cur, int *arg)
{
    LATE(catalog);
    expr_t const *e = cur->e;
    int pos = cur->pos, d = 0;
    while(e->parent) { pos = e->parent_item; e = e->parent; }
    if(e != line) return -1;
    struct { int16_t help; uint8_t arg; bool comma; int16_t at; } st[16];      /* WK1: 136 help rows now (int8_t wrapped past 127) */
    bool tuple = false;                 /* the item before was the ")" of a group with a comma */
    cat_hint_typed = false;
    for(int i = 0; i < pos && i < line->n; i++) {
        item_t const *it = &line->it[i];
        bool was = tuple;
        int h;
        tuple = false;
        if(it->kind != IT_CHAR) continue;
        uint16_t k = it->code;
        bool fn = opens(k, &h);
        if(fn || k == '(' || k == '{' || k == '[') {
            if(!fn && was && d && st[d - 1].arg < 255) st[d - 1].arg++;       /* (6,2)(-1,1): the next value */
            if(d == 16) return -1;
            st[d].help = (int16_t)h; st[d].arg = 0; st[d].comma = false; st[d].at = (int16_t)i;
            d++;
        }
        else if(k == ')' || k == '}' || k == ']') {
            if(d) { d--; tuple = st[d].comma || k != ')'; }
        }
        else if(k == ',' && d) { if(st[d - 1].arg < 255) st[d - 1].arg++; st[d - 1].comma = true; }
    }
    while(d-- > 0)
        if(st[d].help >= 0) { *arg = st[d].arg; cat_hint_typed = pos > st[d].at + 1; return st[d].help; }
    return -1;
}

static void label(int x, int y, uint16_t color, char const *s, int limit);

void cat_hint_draw(int h, int arg, int x0, int y0, int w)
{
    LATE(catalog);
    cat_arg_t a[CAT_ARGS_MAX];
    bool more;
    int na = cat_help_args(h, a, CAT_ARGS_MAX, &more), a0, a1;
    char sig[160], t[120], note[64];
    drect(x0, y0, x0 + w - 1, y0 + CAT_HINT_H - 1, OS_WHITE);
    for(int x = 0; x < w; x += 2) gint_vram[DWIDTH * y0 + x0 + x] = OS_BLACK;
    /* ", then, if you like:", else ", if you like:", else (too long even condensed) the short form */
    int x = x0 + 3, y = y0 + 3, f = -1;
    for(int words = 2; words >= 0 && f < 0; words--) {
        signature(h, sig, sizeof sig, arg, &a0, &a1, words);
        f = hint_font(sig, w - 6);
    }
    if(f < 0) label(x - OS_X, y - OS_Y, OS_BLACK, sig, x0 + w - 3 - OS_X);
    else {
        char c = sig[a0];
        sig[a0] = 0;
        x = os_text(x, y, f, OS_BLACK, sig);
        sig[a0] = c; c = sig[a1]; sig[a1] = 0;
        x = os_text(x, y, f, 0x001f, sig + a0);
        sig[a1] = c;
        os_text(x, y, f, OS_BLACK, sig + a1);
    }
    char const *name = item_name(cat_help_item[h]);
    if(arg < na) {
        cat_arg_t const *g = &a[arg];
        char const *type = cat_type_text(g->type);
        bool list = g->type == 'p' || g->type == 'c' || g->type == 'l' || g->type == 'm';
        note_text(g->note, note, sizeof note);
        if(list && note[0]) snprintf(t, sizeof t, "%s: %s%s", g->name, note, strchr(type, ','));
        else {
            snprintf(t, sizeof t, "%s: %s%s", g->name, note[0] ? note : type, g->opt ? " (can leave out)" : "");
            if(g->opt && hint_font(t, w - 6) < 0)        /* no room for the words: the first row says it */
                snprintf(t, sizeof t, "%s: %s", g->name, note[0] ? note : type);
        }
    }
    else if(more) snprintf(t, sizeof t, "%s", name ? name : "");
    else if(board()->edx && arg == na && strstr(name = item_label(cat_help_item[h]), "CD(") && strncmp(name, "Inv", 3)
            && (strstr(name, "Binomial") || strstr(name, "Poisson") || strstr(name, "Geo") || strstr(name, "geo")))
        snprintf(t, sizeof t, "One more is right: lower, upper, then the rest");     /* (BinomialCD(3,8,20,0.4): P(3 to 8)) */
    else snprintf(t, sizeof t, "Too many values: it takes %d", na);
    /* NOV4FIX2: solve()'s equation once something is typed: where Casio keeps > < \x12 \x10 and |x| (AQA Jun20 Q4b, Q8b) */
    if(arg == 0 && cat_hint_typed && !strcmp(item_label(cat_help_item[h]), "solve()"))
        snprintf(t, sizeof t, "> <: CATALOG All>Symbol  |x|: Numeric Calc");
    int f2 = hint_font(t, w - 6);
    if(f2 < 0) label(x0 + 3 - OS_X, y0 + 22 - OS_Y, OS_BLACK, t, x0 + w - 3 - OS_X);
    else os_text(x0 + 3, y0 + 22, f2, OS_BLACK, t);
}

//--- Inserting ---------------------------------------------------------------

/* Is there a value just before the cursor for a power to raise? */
static bool has_base(cursor_t const *c)
{
    if(c->pos == 0) return false;
    item_t const *it = &c->e->it[c->pos - 1];
    if(it->kind != IT_CHAR) return true;
    uint16_t k = it->code;
    if(k >= TOK_BASE) return k == TOK_ANS;
    return !(k == '+' || k == '-' || k == 0xA9 || k == 0xB9 || k == '(' || k == ',' || k == '='
          || k == ':' || k == 0x87 || k == 0xE691 || k == '{' || k == '[');
}

/* ^, x^2 and the inverse: on the value before the cursor, or with a box to
   type it in */
static void put_power(cursor_t *c, char const *exp)
{
    if(has_base(c)) { m2_insert_pow(c, exp); return; }
    m2_insert_template(c, IT_POWB);
    if(exp) {
        expr_t *base = c->e;
        cursor_t x = { base->parent->it[base->parent_item].b, 0 };
        m2_insert_string(&x, exp);
    }
}

/* The characters s[0 .. n-1] one by one */
static void put_chars(cursor_t *c, char const *s, int n)
{
    for(int k = 0; k < n; k += char_len(s + k))
        m2_insert_char(c, char_code(s + k));
}

static void insert_item(cursor_t *c, int i)
{
    if(const_of_item(i) >= 0) {             /* SCSYM: its symbol, one token; the evaluator reads its value */
        m2_insert_char(c, (uint16_t)(CAT_TOK_VALUE + i));
        return;
    }
    static uint8_t const templ[] = {        /* A_ABS .. A_NROOT */
        IT_ABS, IT_DERIV, IT_DERIV, IT_INTEG, IT_SUM, IT_LOGB, IT_POW, IT_POW, IT_NROOT, IT_SQRT, IT_NROOT };
    char const *s = item_label(i);
    int open, len = typed_len(i, &open), act = cat_info[i] >> 2;
    if(act >= A_TOKEN) {                    /* sin( ... ln( and Ans: the keys' own tokens */
        int t = TOK_BASE + act - A_TOKEN;
        m2_insert_char(c, (uint16_t)t);
        /* NOV1FIX3: in a CG+ field, log( alone, as the LOG key (fields read printed notation: log 4 + log(x+8)) */
        if(t != TOK_ANS && !catalog_fields) { m2_insert_char(c, ')'); m2_left(c); }
        return;
    }
    switch(act) {
    case A_EPOW:  m2_insert_char(c, 'e'); break;
    case A_POW10: m2_insert_char(c, 0xB5); break;
    case A_EXP10: m2_insert_char(c, 0xE6F4); m2_insert_char(c, 0xE6F5); m2_insert_template(c, IT_POW); return;
    case A_INV:   put_power(c, "\x87" "1"); return;
    case A_SQR:   put_power(c, "2"); return;
    case A_POWB:  put_power(c, NULL); return;
    case A_FRAC:  m2_insert_frac(c); return;
    case A_BRACES: m2_insert_char(c, '{'); m2_insert_char(c, '}'); m2_left(c); return;
    case A_PLAIN: break;                    /* CG100+'s own commands: one token like the OS's functions, below */
    }
    if(act >= A_ABS && act <= A_NROOT) {
        m2_insert_template(c, templ[act - A_ABS]);
        if(act == A_DERIV2) c->e->parent->it[c->e->parent_item].code = 2;
        if(act == A_CBRT) { m2_insert_char(c, '3'); m2_right(c); }
        return;
    }
    int head = open ? open : len;
    bool spaced = act == A_AFTER || act == A_BOTH;
    if(head == char_len(s) && !spaced && !dist_token_ascii(s) && !stat_token_ascii(s)) m2_insert_char(c, char_code(s));
    else m2_insert_char(c, (uint16_t)(((open || spaced) ? CAT_TOK_FN : CAT_TOK_VALUE) + i));
    if(open) {                              /* ",,)": the cursor stays after "(" */
        int at = c->pos;
        put_chars(c, s + open, len - open);
        c->pos = at;
    }
}
void catalog_insert_name(cursor_t *c, char const *label)
{
    LATE(catalog);
    for(int i = 0; i < CAT_ITEMS; i++) if(!strncmp(item_label(i), label, strlen(label))) { insert_item(c, i); return; }
}

//--- History -----------------------------------------------------------------

/* The last 10 items picked. A pin moves its item to the front; an unpin
   leaves it where it is; using an item moves it in front of the other
   unpinned ones (a pinned one stays). The list is shown pinned first, in an
   order that only changes when the Catalog is opened again (measured). */
#define HIST_MAX 10
#define PIN 0x8000
static uint16_t hist[HIST_MAX];             /* item | PIN */
static int nhist;
static bool hist_loaded;
#define HIST_FILE "CG100P.CAT"
#define HIST_MAGIC (0xCA700000u | CAT_ITEMS)

typedef struct { uint32_t magic; uint16_t n, h[HIST_MAX]; } histfile_t;

static void hist_load(void)
{
    histfile_t f;
    if(hist_loaded) return;
    hist_loaded = true;
    if(file_read(HIST_FILE, &f, sizeof f) != (int)sizeof f || f.magic != HIST_MAGIC || f.n > HIST_MAX) return;
    for(int i = 0; i < f.n; i++)
        if((f.h[i] & ~PIN) < CAT_ITEMS) hist[nhist++] = f.h[i];
}

/* Written when a pin changes, not on every pick: flash writes are slow */
static void hist_save(void)
{
    histfile_t f = { HIST_MAGIC, (uint16_t)nhist, { 0 } };
    memcpy(f.h, hist, sizeof hist);
    cg_remote_hold();
    file_write(HIST_FILE, &f, sizeof f);
    cg_remote_release();
}

static int hist_find(int item)
{
    for(int i = 0; i < nhist; i++)
        if((hist[i] & ~PIN) == item) return i;
    return -1;
}

static void hist_cut(int i)
{
    memmove(hist + i, hist + i + 1, (--nhist - i) * sizeof *hist);
}

static void hist_put(int i, uint16_t v)
{
    memmove(hist + i + 1, hist + i, (nhist++ - i) * sizeof *hist);
    hist[i] = v;
}

static void hist_use(int item)
{
    int i = hist_find(item), first = 0;
    if(i >= 0) {
        if(hist[i] & PIN) return;
        hist_cut(i);
    }
    else if(nhist == HIST_MAX) {            /* drop the last unpinned one */
        for(i = nhist - 1; i >= 0 && (hist[i] & PIN); i--) {}
        if(i < 0) return;
        hist_cut(i);
    }
    while(first < nhist && (hist[first] & PIN)) first++;
    hist_put(first, (uint16_t)item);
}

static void hist_toggle(int item)
{
    int i = hist_find(item);
    if(i < 0) return;
    if(hist[i] & PIN) hist[i] &= ~PIN;
    else {
        hist_cut(i);
        hist_put(0, (uint16_t)(item | PIN));
    }
    hist_save();
}

//--- The lists ---------------------------------------------------------------

/* A list on the screen: a menu of the tables, History, All's letters, or one
   letter's items */
enum { L_MENU, L_HIST, L_ALL, L_LETTER, L_SYMBOL };   /* L_SYMBOL: International's root row Symbol (All's last list) */   /* (a letter list: more letters open the Search, SRCH2) */
typedef struct { uint8_t kind; uint16_t id; uint8_t sel, top; } level_t;
#define DEPTH 6
#define ROWS_MAX 64
#define ALL_ROWS 27                 /* A .. Z, Symbol */
#define OS_SYMBOL 0x801a30ceu       /* "Symbol" */

typedef struct {
    int n;
    uint16_t ref[ROWS_MAX];         /* an item, or CAT_SUB | menu, CAT_HISTORY, CAT_ALL */
    uint16_t name[ROWS_MAX];        /* a menu row's name, 0: the item's label */
} list_t;

static int root_menu, extra_menu;   /* of the app */
static uint16_t view[HIST_MAX];     /* History as shown: set when the Catalog opens */
static int nview;
static char az_q[40];               /* typed letters in Catalog > All */
static void search_line(char const *q, bool cursor);   /* SRCH2 */

/* GIAC1: giac() is the Advanced tube's (advanced.c), and only in a CG100+ built with giac: else it is in no
   list, search or History */
static bool adv_hidden(int i)
{
    return i >= CAT_ALG_FIRST && i < CAT_ITEMS && (!cg_advanced() || !giac_on()) && !strcmp(item_label(i), "giac()");
}

static void add(list_t *l, uint16_t name, uint16_t ref)
{
    if(l->n >= ROWS_MAX || adv_hidden(ref)) return;
    l->name[l->n] = name;
    l->ref[l->n++] = ref;
}

static void add_menu_rows(list_t *l, int m)
{
    cat_menu_t const *mn = &cat_menus[m];
    int n = mn->n - ((m == CM_NUMERIC || m == CM_NUMERIC_INT) && !os_extras ? CAT_NUM_OWN : 0);      /* CG100+'s Max(a,b) and Min(a,b) */
    for(int i = 0; i < n; i++)
        add(l, mn->first + i < CAT_NAMED ? cat_names[mn->first + i] : 0, cat_refs[mn->first + i]);
}

/* CNTRY1: Country = International (System > Country): the OS's root in its own order, with Symbol
   (All's last list) as a row of its own (measured, Capt 2: 1 History ... 0 Statistics, A Angle/Coord/Sexa,
   B Distribution, C Hyperbolic Calc, D Engineer Symbol, E Symbol, F All) */
#define CAT_SYMBOL 0xfffd
#define CAT_FORMULAE 0xfffc         /* the sheets of dblearn.c, after Sci Constants */
static char const *row_name(uint16_t n);
/* The International Catalog of OS 02.00 (screenshots of an fx-CG100): 02.20 has its categories in another order
   (CM_ROOT_INT), and no Symbol row */
static void international_root(list_t *l)
{
    static char const *const order[] = { "Function Analysis", "Probability", "Numeric Calc", "Unit Conversions",
        "Variable Data", "Vector", "Matrix", "Complex Number", "Statistics", "Angle/Coord/Sexa", "Distribution",
        "Hyperbolic Calc", "Engineer Symbol" };
    list_t t = *l;
    int n = 0;
    bool used[ROWS_MAX] = { false };
    for(int k = -1; k < (int)(sizeof order / sizeof *order); k++)     /* (k = -1: History) */
        for(int i = 0; i < t.n; i++)
            if(!used[i] && (k < 0 ? t.ref[i] == CAT_HISTORY : t.name[i] && t.ref[i] != CAT_ALL && !strcmp(row_name(t.name[i]), order[k]))) {
                used[i] = true; l->name[n] = t.name[i]; l->ref[n++] = t.ref[i];
            }
    int front = 0;                          /* an app's own row (Recursion, Spreadsheet) stays first, as on the UK's */
    for(int i = 0; i < t.n; i++)
        if(!used[i] && t.ref[i] != CAT_ALL) {
            memmove(l->name + front + 1, l->name + front, (n - front) * sizeof *l->name);
            memmove(l->ref + front + 1, l->ref + front, (n - front) * sizeof *l->ref);
            l->name[front] = t.name[i]; l->ref[front++] = t.ref[i]; n++;
        }
    l->name[n] = 0; l->ref[n++] = CAT_SYMBOL;
    for(int i = 0; i < t.n; i++) if(t.ref[i] == CAT_ALL) { l->name[n] = t.name[i]; l->ref[n++] = t.ref[i]; }
    l->n = n;
}

static void build(list_t *l, level_t const *v)
{
    l->n = 0;
    if(v->kind == L_HIST)
        for(int i = 0; i < nview; i++) add(l, 0, view[i]);
    else if(v->kind == L_ALL)
        for(int i = 0; i < ALL_ROWS; i++) add(l, 0, (uint16_t)i);
    else if(v->kind == L_LETTER || v->kind == L_SYMBOL) {
        for(int i = cat_letter[v->id]; i <= cat_letter[v->id + 1]; i++) {
            if(os_extras)                   /* CG100+'s items, in their places */
                for(unsigned k = 0; k < sizeof cat_alg_at / sizeof *cat_alg_at; k++)
                    if(cat_alg_at[k][0] == v->id && cat_alg_at[k][1] == i)
                        add(l, 0, (uint16_t)(CAT_ALG_FIRST + k));
            if(i < cat_letter[v->id + 1]) add(l, 0, (uint16_t)i);
        }
    }
    else {
        if(v->id == root_menu && extra_menu >= 0)
            add(l, cat_menus[extra_menu].title, (uint16_t)(CAT_SUB | extra_menu));
        add_menu_rows(l, v->id);
        bool intl = root_menu == CM_ROOT_INT;       /* (International's, Portugal's) */
        if(v->id == root_menu && intl && country_os200()) international_root(l);
        if(v->id == root_menu && root_menu != CM_BASEN && os_extras) {         /* CG100+'s own categories */
            /* Algebra and Calculus just before All; Sci Constants on row A, on row 6 for
               International, the rows after it one on */
            static uint16_t const own[4] = { CM_ALGEBRA, CM_CALCULUS, CM_SCICONST, CAT_FORMULAE };
            for(int k = 0; k < 4; k++) {
                int at = k >= 2 && l->n > 10 ? (intl ? 5 : 10) + k - 2 : l->n - 1;
                add(l, l->name[l->n - 1], l->ref[l->n - 1]);
                for(int j = l->n - 2; j > at; j--) { l->name[j] = l->name[j - 1]; l->ref[j] = l->ref[j - 1]; }
                l->name[at] = k < 3 ? cat_menus[own[k]].title : 0;
                l->ref[at] = CAT_SUB | own[k];
            }
        }
    }
}

//--- Drawing -----------------------------------------------------------------

#define POP_ROWS 5
#define ITEM0 72
#define PITCH 25
#define TEXT_X (67 + popup_num_dx())
#define TITLE_MAX 275               /* wider: "\u00b7\u00b7\u00b7 > ..." */
#define DOTS "\xe5\x94"             /* the OS's "\u00b7\u00b7\u00b7" */

static void px(int x, int y, uint16_t color)
{
    if((unsigned)(OS_X + x) < DWIDTH && (unsigned)(OS_Y + y) < DHEIGHT)
        gint_vram[DWIDTH * (OS_Y + y) + OS_X + x] = color;
}

static void bits16(int x, int y, uint16_t const *rows, int h, uint16_t color)
{
    for(int r = 0; r < h; r++)
        for(int i = 0; i < 16; i++)
            if((rows[r] >> (15 - i)) & 1) px(x + i, y + r, color);
}

static uint16_t const chevron[10] = { 0xc000, 0xe000, 0x7000, 0x3800, 0x1c00,
    0x1c00, 0x3800, 0x7000, 0xe000, 0xc000 };

/* The letters of badges F to Z, cut from the OS (popup.c has 1-9, 0 and
   A-E): rows 5-16, columns 7-16, one bit each, row after row */
static uint8_t const badge_letters[21][15] = {
    { 0x7f,0x9f,0xe6,0x01,0x80,0x60,0x1f,0xc7,0xf1,0x80,0x60,0x18,0x06,0x01,0x80 }, /* F */
    { 0x1f,0x0f,0xe7,0x19,0x80,0x60,0x19,0xe6,0x79,0x86,0x61,0x9c,0x63,0xf8,0x7c }, /* G */
    { 0x61,0x98,0x66,0x19,0x86,0x61,0x9f,0xe7,0xf9,0x86,0x61,0x98,0x66,0x19,0x86 }, /* H */
    { 0x3f,0x0f,0xc0,0xc0,0x30,0x0c,0x03,0x00,0xc0,0x30,0x0c,0x03,0x03,0xf0,0xfc }, /* I */
    { 0x03,0x00,0xc0,0x30,0x0c,0x03,0x00,0xc0,0x30,0x0c,0x03,0x19,0xc7,0xe0,0xf0 }, /* J */
    { 0x61,0x98,0xe6,0x31,0x9c,0x6e,0x1f,0x07,0xe1,0xdc,0x63,0x18,0xe6,0x19,0x86 }, /* K */
    { 0x60,0x18,0x06,0x01,0x80,0x60,0x18,0x06,0x01,0x80,0x60,0x18,0x07,0xf9,0xfe }, /* L */
    { 0xc0,0xf0,0x3e,0x1f,0x87,0xf3,0xff,0xfd,0xef,0x7b,0xcc,0xf3,0x3c,0xcf,0x03 }, /* M */
    { 0x61,0x9c,0x67,0x19,0xe6,0x79,0x9b,0x66,0xd9,0x9e,0x67,0x98,0xe6,0x39,0x86 }, /* N */
    { 0x3f,0x1f,0xee,0x1f,0x03,0xc0,0xf0,0x3c,0x0f,0x03,0xc0,0xf8,0x77,0xf8,0xfc }, /* O */
    { 0x7f,0x1f,0xe6,0x1d,0x83,0x60,0xd8,0x77,0xf9,0xfc,0x60,0x18,0x06,0x01,0x80 }, /* P */
    { 0x3f,0x1f,0xee,0x1f,0x03,0xc0,0xf0,0x3c,0x6f,0x1b,0xe3,0xdf,0xe3,0xdc,0x03 }, /* Q */
    { 0x7f,0x1f,0xe6,0x1d,0x83,0x60,0xd8,0x77,0xf9,0xfc,0x61,0x98,0x66,0x0d,0x83 }, /* R */
    { 0x1f,0x0f,0xe7,0x19,0x80,0x70,0x0f,0x81,0xf0,0x0e,0x01,0x98,0xe7,0xf0,0xf8 }, /* S */
    { 0x7f,0x9f,0xe0,0xc0,0x30,0x0c,0x03,0x00,0xc0,0x30,0x0c,0x03,0x00,0xc0,0x30 }, /* T */
    { 0x61,0x98,0x66,0x19,0x86,0x61,0x98,0x66,0x19,0x86,0x61,0x98,0x67,0xf8,0xfc }, /* U */
    { 0x61,0x98,0x66,0x18,0xcc,0x33,0x0c,0xc1,0xe0,0x78,0x1e,0x03,0x00,0xc0,0x30 }, /* V */
    { 0xc0,0xf3,0x3c,0xcf,0x7b,0xde,0xf7,0xbf,0x3f,0xcf,0x73,0x98,0x66,0x19,0x86 }, /* W */
    { 0x61,0x98,0x63,0x30,0xcc,0x1e,0x07,0x81,0xe0,0x78,0x33,0x0c,0xc6,0x19,0x86 }, /* X */
    { 0x61,0x98,0x66,0x18,0xcc,0x33,0x07,0x81,0xe0,0x30,0x0c,0x03,0x00,0xc0,0x30 }, /* Y */
    { 0x7f,0x9f,0xe0,0x38,0x1c,0x06,0x03,0x81,0xc0,0x60,0x38,0x1c,0x07,0xf9,0xfe }, /* Z */
};

static void badge(int y, int k, bool sel)
{
    /* the disc: its left edge on each row */
    static uint8_t const edge[22] = { 12, 12, 10, 8, 6, 5, 5, 4, 4, 3, 3, 3, 3, 4, 4, 5, 5, 6, 8, 10, 12, 12 };
    if(k < 15) { popup_badge(40, y, k, sel); return; }
    if(popup_num_dx()) return;
    for(int r = 0; r < 22; r++)
        for(int i = 0; i < 24; i++) {
            bool on = i >= edge[r] && i <= 23 - edge[r];
            if(on && r >= 5 && r <= 16 && i >= 7 && i < 17) {
                int b = 10 * (r - 5) + i - 7;
                if((badge_letters[k - 15][b >> 3] >> (7 - (b & 7))) & 1) on = false;
            }
            if(sel) on = !on;
            if(on) px(40 + i, y + r, OS_BLACK);
            else if(sel) px(40 + i, y + r, OS_WHITE);
        }
}
void catalog_badge(int y, int k, bool sel) { LATE(catalog); badge(y, k, sel); }   /* V110PYTHON: Python's Catalog > All */

static int put_text(int x, int y, uint16_t color, char const *s)
{
    return os_text(OS_X + x, OS_Y + y, OSF_MENU, color, s) - OS_X;
}

/* SCSYM: a constant's row: the OS's symbol picture (Database's own, csym.png) and "= value" */
static void const_label(int x, int y, uint16_t color, int k)
{
    uint64_t const *m;
    int w = db_const_mask(k, &m);
    for(int r = 0; r < 24 && w; r++)
        for(int c = 0; c < 64; c++)
            if((m[r] >> (63 - c)) & 1) px(x - 2 + c, y - 5 + r, color);
    char t[48] = "= ";
    db_value_text(db_const_value(k), t + 2, sizeof t - 2);
    put_text(x + (w ? w : 18) + 2, y, color, t);
}

/* A label, cut with "\u00b7\u00b7\u00b7" if it would pass x = limit */
static void label(int x, int y, uint16_t color, char const *s, int limit)
{
    if(x + os_text_width(OSF_MENU, s) <= limit) { put_text(x, y, color, s); return; }
    char t[64];
    int n = (int)strlen(s), room = limit - x - os_text_width(OSF_MENU, DOTS);
    if(n > 60) n = 60;
    while(n > 0) {
        memcpy(t, s, n);
        t[n] = 0;
        if(os_text_width(OSF_MENU, t) <= room) break;
        n--;
        if(n > 0 && char_len(s + n - 1) == 2) n--;
    }
    strcpy(t + n, DOTS);
    put_text(x, y, color, t);
}

/* "Catalog > A > B", centred, the front replaced by dots if it is too wide */
static void title(char const **part, int n)
{
    int from = 0, w;
    while(1) {
        w = from ? os_text_width(OSF_MENU, DOTS) + 20 : 0;
        for(int i = from; i < n; i++) w += os_text_width(OSF_MENU, part[i]) + (i > from ? 20 : 0);
        if(w <= TITLE_MAX || from >= n - 1) break;
        from++;
    }
    int x = 191 - w / 2;
    for(int i = from ? from - 1 : 0; i < n; i++) {
        x = put_text(x, 45, OS_BLACK, i < from ? DOTS : part[i]);
        if(i < n - 1) bits16(x + 7, 49, chevron, 10, OS_BLACK);
        x += 20;
    }
}

static void row_text(list_t const *l, level_t const *v, int i, char *out, char const **s)
{
    if(v->kind == L_ALL) {
        if(i == 26) *s = os_str(OS_SYMBOL);
        else { out[0] = (char)('A' + i); out[1] = 0; *s = out; }
    }
    else if(l->ref[i] == CAT_SYMBOL) *s = os_str(OS_SYMBOL);
    else if(l->ref[i] == CAT_FORMULAE) *s = "Formulae";
    else *s = l->name[i] ? row_name(l->name[i]) : item_label(l->ref[i]);
}

/* The constants' own lists: four rows, 6 px taller, as their symbols are taller than a row of 25 */
#define CONST_ROWS 4
#define CONST_MORE 6
static int list_rows(list_t const *l, level_t const *v)
{
    return v->kind == L_MENU && l->n && !(l->ref[0] & CAT_SUB) && const_of_item(l->ref[0]) >= 0 ? CONST_ROWS : POP_ROWS;
}

static bool cat_under = true;
bool catalog_solid_edge;
static void draw_list(list_t const *l, level_t const *v, char const **part, int nparts)
{
    static uint32_t const dots_icon[17] = {         /* TOOLS, on History's lit row: 17 x 17 */
        0x007c0, 0x01ff0, 0x07ffc, 0x07ffc, 0x0fffe, 0x0fffe, 0x1ffff, 0x18c63, 0x18c63,
        0x18c63, 0x1ffff, 0x0fffe, 0x0fffe, 0x07ffc, 0x07ffc, 0x01ff0, 0x007c0 };
    /* (speed: the screen behind is drawn when the Catalog opens, not on each key) */
    if(cat_under || OS_SLOW) {
    if(catalog_behind) catalog_behind();
    else os_clear();
    popup_dim();
    }
    cat_under = false;
    popup_surface(POP_X, POP_Y, POP_W, POP_H);
    for(int r = 0; r < POP_H; r++)
        for(int c = 0; c < POP_W; c++) {
            int i = r * POP_W + c;
            PANEL_WHITE4(pop_panel, i, c, POP_W, POP_X + c, POP_Y + r)
            int p = (pop_panel[i >> 2] >> (6 - 2 * (i & 3))) & 3;
            if(p) px(POP_X + c, POP_Y + r, p == 1 ? OS_WHITE : OS_BLACK);
        }
    if(catalog_solid_edge) {
        /* BASEN1 (measured over Base-N's white screen): the panel's bottom right edge is solid
           black there (the panel image was cut over Calculate's black tab bar, where it shows none) */
        static int16_t const edge[13][3] = { {190, 354, 358}, {191, 354, 357}, {192, 354, 358}, {193, 354, 357},
            {194, 353, 358}, {195, 353, 357}, {196, 352, 356}, {197, 351, 357}, {198, 349, 356},
            {199, 270, 355}, {200, 270, 354}, {201, 270, 353}, {202, 270, 350} };
        for(int r = 0; r < 13; r++)
            for(int x = edge[r][1]; x <= edge[r][2]; x++)
                gint_vram[DWIDTH * (OS_Y + edge[r][0]) + OS_X + x] = OS_BLACK;
    }
    lang_page = nparts > 1 && !strcmp(part[1], "Variable Data") ? LANG_CATALOG_DATA : LANG_CATALOG;      /* V200LANG */
    if(os_extras && (v->kind == L_ALL || v->kind == L_LETTER)) search_line(v->kind == L_LETTER ? az_q : "", false);   /* SRCH2: Search is in All */
    else title(part, nparts);
    int rows = list_rows(l, v), more = rows == CONST_ROWS ? CONST_MORE : 0;
    popup_scrolls = l->n > rows;        /* V101FIX: the bar stops by the scrollbar */
    for(int k = 0; k < rows && v->top + k < l->n; k++) {
        int i = v->top + k, y = ITEM0 + (PITCH + more) * k;
        popup_row_more = more;
        bool lit = i == v->sel;
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) popup_row(y, true, false, false);
        else if(i + 1 != v->sel && k < rows - 1) popup_row(y, false, true, false);
        popup_row_more = 0;
        if(k == 0 && !lit)                          /* and one above the first row */
            popup_row(y - PITCH, false, true, false);
        y += more / 2;                              /* the text in the middle of a taller row */
        /* badges: 1-9, 0, A-Z; All's rows carry their own letters */
        int b = v->kind == L_ALL ? (i < 26 ? 10 + i : -1) : (i < 36 ? i : -1);
        if(b >= 0) badge(y - 2, b, lit);
        char one[2];
        char const *s;
        row_text(l, v, i, one, &s);
        if(v->kind == L_HIST) {
            int h = hist_find(l->ref[i]);
            if(h >= 0 && (hist[h] & PIN)) put_text(TEXT_X, y + 1, fg, "\xe6\xea");
            if(const_of_item(l->ref[i]) >= 0) const_label(TEXT_X + 18, y, fg, const_of_item(l->ref[i]));
            else label(TEXT_X + 18, y, fg, s, 320);
            if(lit)
                for(int r = 0; r < 17; r++)
                    for(int j = 0; j < 17; j++)
                        if((dots_icon[r] >> (16 - j)) & 1) px(324 + j, y + r, OS_WHITE);
            continue;
        }
        bool chev = v->kind == L_ALL || (l->ref[i] & CAT_SUB);
        if(l->ref[i] == CAT_HISTORY && v->kind == L_MENU && !nview) {
            put_text(322 - os_text_width(OSF_MENU, os_str(0x801a2077u)), y, fg, os_str(0x801a2077u));     /* "No Data" */
            chev = false;
        }
        if(!(l->ref[i] & CAT_SUB) && const_of_item(l->ref[i]) >= 0) const_label(TEXT_X, y, fg, const_of_item(l->ref[i]));
        else label(TEXT_X, y, fg, s, chev ? 328 : 336);
        if(chev) bits16(333, y + 4, chevron, 10, fg);
    }
    lang_page = LANG_APP;
    popup_scrolls = false;
    if(l->n > rows) {
        /* both ends cut from 126 rows (fits 6 to 47 rows) */
        int y0 = 68 + 126 * v->top / l->n, y1 = 68 + 126 * (v->top + rows) / l->n - 1;
        for(int y = y0; y <= y1; y++) px(350, y, OS_BLACK);
        for(int y = y0 + 1; y < y1; y++) { px(349, y, OS_BLACK); px(351, y, OS_BLACK); }
    }
    dupdate();
}

//--- Keys --------------------------------------------------------------------

/* The key that types badge k (0-8: "1"-"9", 9: "0", 10-35: A-Z) */
static uint8_t const letter_keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN,
    K_COS, K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3,
    K_PLUS, K_MINUS, K_0 };

static int letter_of(int key)
{
    for(int i = 0; i < 26; i++)
        if(letter_keys[i] == key) return i;
    return -1;
}

static int badge_of(int key, bool alpha)
{
    /* the number keys are the letters M to Z with ALPHA */
    static char const digit_letter[] = "UVWPQRMNOZ";       /* 1-9, 0 */
    int l = letter_of(key);
    if(l >= 0 && !alpha)
        for(int i = 0; i < 10; i++)
            if(digit_letter[i] == 'A' + l) return i;
    return l < 0 ? -1 : 10 + l;
}

//--- Search (SHIFT CATALOG) --------------------------------------------------------

static void panel(void)
{
    popup_surface(POP_X, POP_Y, POP_W, POP_H);
    for(int r = 0; r < POP_H; r++)
        for(int c = 0; c < POP_W; c++) {
            int i = r * POP_W + c;
            PANEL_WHITE4(pop_panel, i, c, POP_W, POP_X + c, POP_Y + r)
            int p = (pop_panel[i >> 2] >> (6 - 2 * (i & 3))) & 3;
            if(p) px(POP_X + c, POP_Y + r, p == 1 ? OS_WHITE : OS_BLACK);
        }
}

/* V110SEARCH: inlined everywhere (with HOME's callers too the compiler stopped: Calculate's search got 10% slower) */
static inline __attribute__((always_inline)) bool word_char(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

static inline __attribute__((always_inline)) int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool same(char const *a, char const *b, int n)
{
    for(int i = 0; i < n; i++) if(lower(a[i]) != lower(b[i])) return false;
    return true;
}

/* NOV0FIX2: a word's stem, so the question's word finds the screen's (iterative: Iteration,
   differentiate: differentiation, sign: Signs); at least 3 letters are kept */
static int stem_len(char const *w, int n)
{
    static char const *const suf[] = { "ations", "ation", "ative", "ions", "ives", "ion", "ing", "ive", "ate",
                                       "ed", "es", "al", "s", "e", "y" };
    for(unsigned i = 0; i < sizeof suf / sizeof *suf; i++) {
        int l = (int)strlen(suf[i]);
        if(n - l >= 3 && same(w + n - l, suf[i], l)) return n - l;
    }
    return n;
}

/* q (one word, lower case) in s[0 .. n-1], capitals and small letters alike. 0: not there;
   1: inside a word; 2: at a word's start (or the same stem); 3: the first word.
   NOV0FIX2: in keywords (kw) only a whole word, the same stem, or the start of a word when q has
   5 letters or more (sign is not significance, sec not second or intersect) */
/* OPT1: the query's words, split and checked against the filler list once per query (words_score was
   asked for every item and screen, and split the query twice each time). V110FMMECH: and each one's length and stem */
static struct { char q[80]; int n; char w[40][32]; int8_t len[40], stem[40]; } wq;      /* (zero: the query "", which has no words) */
static int find_in(char const *s, int n, char const *q, bool kw)
{
    uintptr_t at = ((uintptr_t)q - (uintptr_t)wq.w) / 32;
    bool own = at < (uintptr_t)wq.n;      /* one of those words (never the inside of one) */
    int ql = own ? wq.len[at] : (int)strlen(q), qs = own ? wq.stem[at] : stem_len(q, ql), best = 0;
    int q0 = ql && qs ? q[0] | 32 : -1;     /* V110FMMECH: most words fail at their first letter: nothing more of them is looked at */
    for(int i = 0; i < n && best < 3; ) {
        if(!word_char(s[i])) { i++; continue; }
        int j = i;
        while(j < n && word_char(s[j])) j++;
        int wl = j - i;
        bool may = q0 < 0 || (s[i] | 32) == q0;
        bool hit = may && wl >= ql && same(s + i, q, ql) && (!kw || wl == ql || ql >= 5);
        /* OPT1: the cheap test first (the stem is never longer than the word): the same answer */
        if(may && !hit) hit = wl >= qs && same(s + i, q, qs) && stem_len(s + i, wl) == qs;
        if(hit) { int v = i == 0 ? 3 : 2; if(v > best) best = v; }
        else if(!kw && best < 1 && ql < 4)      /* NOV3FIX3: a word of 4 letters or more never inside another (term: deTERMinant) */
            for(int k = i + 1; k + ql <= j; k++) if((q0 < 0 || (s[k] | 32) == q0) && same(s + k, q, ql)) { best = 1; break; }
        i = j;
    }
    return best;
}

/* NOV0FIX2: words a search may hold besides the ones that name something.
   NOV2FIX3: and the question's filler words ("exact area", "first three terms", "lies in the interval") */
static bool stop_word(char const *w)
{
    static char const *const stop[] = { "a", "an", "the", "of", "to", "and", "for", "in", "on", "by", "with", "find",
        "is", "that", "which", "value", "values", "exact", "exactly", "show", "fully", "justify", "smallest", "positive",
        "only", "first", "three", "given", "your", "answer", "hence" };
    for(unsigned i = 0; i < sizeof stop / sizeof *stop; i++) if(!strcmp(w, stop[i])) return true;
    if(lang_cur) {                  /* V200LANG: the little words of the language's own names */
        static char const *const little[] = { "le", "la", "les", "de", "du", "des", "un", "une", "et", "ou", "el", "los", "las", "del",
            "al", "os", "as", "do", "da", "dos", "das", "em", "il", "lo", "gli", "di", "della", "het", "een", "van", "en" };
        for(unsigned i = 0; i < sizeof little / sizeof *little; i++) if(!strcmp(w, little[i])) return true;
    }
    return w[0] && !w[1];           /* NOV3FIX3: a single letter beside other words ("gradient of C") names nothing */
}

/* NOV0FIX2: a query of several words (the space is the DOT key, as ALPHA DOT types one): the score is
   the worst of the words that name something. NOV2FIX3: a word that misses no longer fails the query
   ("equation of the tangent"): each one missing puts the item a step (MISS) lower */
#define MISS 8
#define MISSES 6
static void words_split(char const *q)
{
    if(!strcmp(wq.q, q)) return;
    int named = 0, k = 0;
    static char w[40][32];
    static bool stop[40];
    for(char const *p = q; *p && k < 40; ) {
        while(*p == ' ') p++;
        int n = 0;
        while(p[n] && p[n] != ' ') n++;
        if(!n) break;
        int m = n > 31 ? 31 : n;        /* (a longer word goes on as the next one, as before) */
        memcpy(w[k], p, m); w[k][m] = 0;
        p += m;
        stop[k] = stop_word(w[k]);
        named += !stop[k++];
    }
    wq.n = 0;
    for(int j = 0; j < k; j++)
        if(!named || !stop[j]) {
            memcpy(wq.w[wq.n], w[j], 32);
            wq.len[wq.n] = (int8_t)strlen(w[j]);
            wq.stem[wq.n] = (int8_t)stem_len(w[j], wq.len[wq.n]);
            wq.n++;
        }
    snprintf(wq.q, sizeof wq.q, "%s", q);
}
static __attribute__((noinline)) int lang_score(int (*one)(int, char const *), int i, char const *q);
static uint32_t words_hit;                  /* the words of the search (a bit each) that some row has, since search_fill began */
static int words_score(int (*one)(int, char const *), int i, char const *q)
{
    int worst = -1, all = 0, hit = 0;
    words_split(q);
    for(int j = 0; j < wq.n; j++) {
        all++;
        int s = one(i, wq.w[j]);
        if(lang_cur && s) { int v = lang_score(one, i, wq.w[j]); if(v < s) s = v; }      /* V200LANG */
        if(s == 255) continue;
        hit++;
        words_hit |= 1u << (j & 31);
        if(s > worst) worst = s;
    }
    if(!hit || all - hit >= MISSES) return 255;
    return (all - hit) * MISS + worst;
}

/* PFIX4: setup screens and hints found by topic words (not Catalog items): EXE opens the form (Formula
   Solver, Calculate's TOOLS forms), types a hint's keys (cot x = 1/tan x: no key), or says where the screen is.
   G3a: SC_TOPIC says where (or gives the fact) like SC_SAY, but is listed with the screens that open, ahead of
   typed commands found only by a keyword (PLAN rule 2: SIGNIFICAN finds Hypothesis Test before binomtest()) */
enum { SC_FORM, SC_CALC, SC_TYPE, SC_SAY, SC_EQN, SC_APP, SC_LINES, SC_TRIG, SC_AREA, SC_TOPIC, SC_SOLVE, SC_TOUR, SC_LEARN };   /* V110LEARN: SC_LEARN CATALOG > Formulae (a: its row) */   /* V1ONB: SC_TOUR the welcome tour */     /* V1SOLVE: SC_SOLVE Solve a Question */     /* NOV3FIX3: SC_AREA Area */     /* NOV3FIX1: SC_TRIG Trig Solve */     /* NOV0FIX2: SC_EQN Numerical Methods' screen a, SC_APP Recursion; NOV2FIX3: SC_LINES Lines and Points */
typedef struct { char const *label, *keys; int kind, a, b; char const *l2, *l3; } cat_screen_t;
static cat_screen_t const screens[] = {
    /* NOV2FIX3: coordinate geometry (Equation > Lines and Points), first for the question's words */
    { "Lines and Points  Equation", "midpoint mid point points coordinates closest nearest y x axis axes intercept intercepts "
      "intersect intersects intersection meet meets perpendicular bisector distance line lines parallel gradient straight",
      SC_LINES, 0, 0, 0, 0 },
    /* NOV3FIX3: the region between a curve and a line or the x-axis (AQA 7357/1 Jun21 Q10b "area of the shaded region") */
    { "Area  Equation", "area areas shaded region enclosed bounded under", SC_AREA, 0, 0, 0, 0 },
    /* NOV3FIX3: a term by its number ("ninth term"): both series have an nth term */
    { "Arithmetic Series  Formula Solver", "arith arithmetic series sequence progression ap nth term terms sum common difference "
      "second third fourth fifth sixth seventh eighth ninth tenth", SC_FORM, XF_PURE, 0, 0, 0 },
    { "Geometric Series  Formula Solver", "geom geometric series sequence progression gp ratio sum to infinity nth term terms "
      "second third fourth fifth sixth seventh eighth ninth tenth", SC_FORM, XF_PURE + 1, 0, 0, 0 },
    { "Binomial  Expansions", "binomial expansion expand coefficient term binterm ascending powers independent", SC_CALC, 1, 0, 0, 0 },     /* NOV1FIX2: binterm's job; crif1: "term independent of x" (PR #28 kept binterm() under it) */
    { "Small Angles  Expansions", "small angle angles approx approximation approximate smallangle", SC_CALC, 1, 3, 0, 0 },
    /* NOV3FIX1: the Trig Solve screen, not trigsolve() (AQA 7357/1 Jun21 Q8b: "solve ... in the interval") */
    { "Trig Solve  Equation", "solve trig trigonometric trigonometry interval sin cos tan theta trigsolve",
      SC_TRIG, 0, 0, 0, 0 },
    { "Sign Change  Equation", "sign change root interval lies between locate signchange", SC_EQN, 0, 0, 0, 0 },
    { "Fixed-Point Iteration  Equation", "fixed point iteration iterative cobweb staircase converge root fixedpt", SC_EQN, 2, 0, 0, 0 },
    { "Newton-Raphson  Equation", "newton raphson iteration iterative root", SC_EQN, 1, 0, 0, 0 },
    { "Trapezium Rule  Equation", "trapezium trapezoidal rule estimate ordinates strips trap", SC_EQN, 3, 0, 0, 0 },
    { "By Parts  Integration", "parts integration by integrate", SC_CALC, 0, 1, 0, 0 },
    { "By Substitution  Integration", "substitution integration integrate", SC_CALC, 0, 0, 0, 0 },
    { "Show That  (Start, Target)", "show that prove hence showthat", SC_CALC, 2, 0, 0, 0 },
    /* NOV2FIX3: named for what they take (two entries were both "Tangent, Normal") */
    { "Tangent to y=f(x)", "tangent normal gradient line equation curve", SC_SAY, 0, 0,
      "Graph&Table, Graph tab: TOOLS >", "Sketch > Tangent Line" },
    { "Tangent: parametric curve", "tangent normal parametric gradient", SC_SAY, 0, 0,
      "Graph&Table, a Param row: TOOLS >", "dy/dx, At T=: Tangent, Normal" },
    { "Composite gf(x)  Function tab", "composite composition gf fg function of", SC_SAY, 0, 0,
      "Graph&Table, Function tab: TOOLS >", "Composite (here: compose()" },
    { "Range  Graph Solve", "range set of values", SC_SAY, 0, 0,
      "Graph&Table, Graph tab: TOOLS >", "Graph Solve > Range" },
    /* v110trace: the labelled sketch (Trace's stops need no finding) */
    { "Key Points  Graph Solve", "key points sketch label turning asymptote asymptotes", SC_SAY, 0, 0,
      "Graph&Table, Graph tab: TOOLS >", "Graph Solve > Key Points" },
    /* V110DAILY: the everyday keys, found by name (no screen shows them) */
    { "Undo, Redo", "undo redo", SC_SAY, 0, 0, "In any editor: SHIFT BACK Undo,", "SHIFT OK Redo" },
    { "Recent Apps", "recent last", SC_SAY, 0, 0, "On HOME: HOME again,", "the apps used last" },
    { "Copy an Answer", "copy clipboard paste", SC_SAY, 0, 0, "On an answer or line: SHIFT 0,", "Copy, then SHIFT . pastes it" },
    { "Sequence Behaviour  Recursion", "convergent divergent periodic increasing decreasing oscillating behaviour sequence recurrence consecutive term terms", SC_APP, 0, 0, 0, 0 },
    /* NOV0FIX1: they type the function (fields and Calculate read cosec, sec, cot), no longer 1÷sin( */
    { "cot()  1\xb9tan x", "cot cotangent", SC_TYPE, 0, 0, "cot(", 0 },
    { "sec()  1\xb9" "cos x", "sec secant", SC_TYPE, 0, 0, "sec(", 0 },
    { "cosec()  1\xb9sin x", "cosec csc cosecant", SC_TYPE, 0, 0, "cosec(", 0 },
    /* G3a: AQA Paper 3's words (no moment, product, coefficient, independent: Paper 1/2 and mechanics use them).
       Jun19 Q16(c) "with reference to the 10% significance level": what the level means (x_statnotes' T_LEVEL) is on
       this form's TOOLS > Which Test? pages, with no data (a question with no numbers), as well as on a result's
       Assumptions. "level: TOOLS > Which Test?" is too wide. No error, chance, type keys */
    { "Hypothesis Test", "significance level evidence investigate", SC_TOPIC, 0, 0,
      "Statistics, Setup tab: top row >", "Hypothesis Test; level: Which Test?" },
    /* Jun25 Q17(b) "find the variance" of a data list: its Comment line gives sigma^2 and s^2. "variances" finds
       VARIANCE too, above dtable() and cpdf() (help keys); VAR..VARIA already list the row by its label.
       Jun25 Q18(a): quartiles a, b of a Normal model and no data, so the Comment is out of reach: the line says
       what the IQR is (b - a = 1.62). "Results" moves up a line to make room */
    { "Mean, SD, quartiles  1-Variable", "standard deviation variances median interquartile iqr outliers", SC_TOPIC, 0, 0,
      "Statistics: data in List 1, Results:", "TOOLS > Comment;  IQR = Q3 - Q1" },
    /* Jun22 Q11: N(14, 0.35) gives the variance second, so the SD is root 0.35, not 0.35. No room left for
       "Distribution > Normal": the label names the app. Above the sums row: STANDARD, DEVIATION (the question's
       only words) list both, and equal scores keep this order, so DOWN EXE opens this row, not the sums */
    { "Normal  Distribution", "normally distributed distribution standard deviation", SC_TOPIC, 0, 0,
      "N(\xe6\x4b, \xe6\x51\xe5\xc2): \xe6\x4b = mean, \xe6\x51\xe5\xc2 = variance,", "\xe6\x51 = standard deviation = \x86(2nd)" },
    /* Nov21 Q18(a)(i) "equal to 372", Jun23 Q14(a) "not equal to", Jun19 Q17(b)(i) "P(X not= 35)": 0 and 1 were only
       on Normal's TOOLS > Conditions, and Jun19 Q17(a), Nov21 Q18(b) need its Find items: all found by browsing. The
       row above has no room, so a second row, which NORMAL lists second. The label has no letter first (N keeps
       integrate() on page 1), no single letter (X: cexample()), mu, sigma (E6 4B, E6 51 read as K, Q) or "and", so
       the facts go on the lines. NOTEQUAL (No Match before) finds it alone; EQUAL only inside the key word, so it
       lists the row last and keeps dsolve() on page 1.
       Nov20 Q17(a)(i) "is normally distributed ... P(X not= 8)": NORMALLY, the stem's word, listed only the row above.
       Glued to "notequal", so it is found inside the key word and listed last (second under NORMALLY); as a word of its
       own, NORM, NORMA, NORMAL (its first letters) would move this row up above Casio's Norm() rows */
    { "=, \x11: Normal TOOLS", "notequalnormally", SC_TOPIC, 0, 0,
      "Conditions: P(X=a) = 0, P(X\x11" "a) = 1", "Find \xe6\x4b and \xe6\x51; Find x, P, \xe6\x4b or \xe6\x51" },
    /* Jun22 Q18(c): sums given, no data for 1-Variable. Two lines only (popup_message3), so both Sxx forms share one.
       Jun24 Q14(b): sigma, divide by n, as both mark schemes do (400 only; Jun22's 0.265 is root(2.81/40), /39 allowed).
       No "unbiased" key: that is Sxx/(n-1), and no room is left to say so */
    { "Mean, SD from sums", "estimates summarised summary sums sxx standard deviation", SC_TOPIC, 0, 0,
      "\xc2 = \xe5\x51x \xb9 n,  \xe6\x51 = \x86(Sxx \xb9 n)", "Sxx = \xe5\x51(x-\xc2)\xe5\xc2 or \xe5\x51x\xe5\xc2 - (\xe5\x51x)\xe5\xc2 \xb9 n" },
    /* Jun19 Q17(c): "no more than 3 in a batch of 13" never names the binomial. Its count words find the row, and
       line 1 says when it applies (x and n as the form and Conditions name them). The words are only inside a key
       word, glued to "binomial" (its prefixes already find the label): as words of their own they would push Paper
       1/2 commands off N, NO, AT, BA. No atleast (#46's row), independent, number, probability, sample. No room for
       "no more than a: X<=a" or a "How many of n" line beside the location and the Conditions route.
       Nov21 Q11, Jun24 Q15(a)(b), Jun19 Q13(a): "X ~ B(n, p)" and its mean and variance, no other word. MEAN lists the
       row after 1-Variable and the sums row (equal scores keep this order; rmsval() leaves MEAN's page), B fourth.
       No "variance": a key word is found by its first 4 letters, so VARI, VARIA listed this row too, and on the real
       OS (Casio's Variance(), Population Variance) VARIA's frequencies row left the page. Conditions has both, and
       the way back to p. "Mean, variance, assumptions: TOOLS > Conditions" is too wide for one line, so the label
       names the app, as the Normal row's does.
       Nov20 Q18(a): "boxes of 30", "exactly 5", "fewer than 15", "at least 20", the binomial not named: glued to "binomial"
       too, so EXACTLY, FEWERTHAN, BOXES (No Match before) list it, and last: ATLEAST keeps #46's row first, FEWER solve(),
       BOX the Box plot row */
    { "Binomial  Distribution", "assumption binomialnomorethanatmost binomialbatches binomialexactlyfewerthanatleast binomialboxes "
      "distribution mean", SC_TOPIC, 0, 0,
      "x out of n. Its TOOLS > Conditions:", "mean, variance, assumptions" },
    /* Nov21 Q16 "The discrete random variable X has the probability function", Jun23 Q15(b) "the probability
       distribution": the screen for both is Distribution's 9th row, found only by browsing; DISCRETE listed only the
       typed dtable(). DISCRETE now lists this row first, DISTRIBUTI third (after Normal, Binomial). No "Table" in the
       label: TABLE would list it second, and on the real OS (Casio's Table Results) push the "1 = P(A) + P(A')" row off
       TABLE's page, so line 1 names the row. "random", "variable" only inside the key word (RANDOMVARI, No Match before,
       finds it; RANDOM, VARIABLE only add it last). No probability, function: PROBABILIT keeps its page (Casio's
       Probability rows on the real OS), FUNCTION its Paper 1 rows. Two letters: #100's equations, then Simultaneous */
    { "Discrete  Distribution", "discreterandomvariable", SC_TOPIC, 0, 0,
      "Its 9th row, Discrete (Table):", "x and P(X=x) (letters: k, or c and k)" },
    { "Sampling methods", "sample quota stratified systematic opportunity cluster", SC_TOPIC, 0, 0,
      "Statistics, List Editor: TOOLS >", "Sampling (the last row)" },
    /* facts with no screen that shows them without data (Jun23 Q10, Q11). Jun25 Q13: which scatter diagram has
       r = 0.47 needs the sign (rising) and the size (not near 1: scattered), so both ends of the spread are named.
       "scatter" only inside a word: SCATTER finds the row, SC and SCA keep vangle() first. No diagram, product,
       moment, coefficient, positive, negative: they lead to Paper 1/2 routes. Jun19 Q10 picks moderate or strong for
       crosses in a line: "strong" beside the picture it names (the 2-Variable Comment's word for |r| >= 0.7). "Near"
       stays: without it only r = 1 or -1 would read as strong. No room for moderate's 0.4 */
    { "Correlation r (pmcc)", "pmccscatter", SC_TOPIC, 0, 0,
      "r is -1 to 1 only; r>0: rise, r<0: fall", "Near 1, -1: strong (line); 0: scattered" },
    /* Jun19 Q14(b): 14 with back trouble and 38 with stress among 50 teachers can't be exclusive. That turns on what
       0 means: nobody in both (the counts row's "number in both"), so 14 + 38 = 52 people, more than the 50 */
    { "Mutually exclusive", "", SC_TOPIC, 0, 0,
      "P(A and B) = 0: none in both", "P(A or B) = P(A) + P(B)" },
    /* Jun19 Q14(a)(iii): the Low column adds to 65 (a teacher can have several issues or none), the stem says 50
       teachers: "everyone", as the counts row's total (120, not 114). Jun23 Q13(b): both bronze given at least one;
       every both-bronze pick is also an at-least-one pick, so the top is P(both), not BOTH's product (0.04, not
       0.04 x 0.36). Line 2 is line 1 again in those words */
    { "Conditional: P(A given B)", "", SC_TOPIC, 0, 0,
      "P(A given B) = P(A and B)\xb9P(B)", "= A that are also B \xb9 everyone in B" },
    /* Jun22 Q16(c), Q18(b)(iii). "Independent" in the label, not the keys: INDEPENDE lists this row first and
       binterm() (Paper 1's "term independent of x") next. No "Both:" on the rule: BOTH also finds this row for
       "A or B or both", where multiplying is wrong.
       Jun19 Q13(c)(i): "at least 5 times on each of the 5 days" is the day's 0.745 multiplied five times (0.229), so
       the rule goes on past two events and EACH finds it. "each" only inside a key word, after "both" (B..BOTH find
       the row as before): as a word of its own, EA would list the row first and push linmodel() off page 1. No
       "every" (Jun22 Q15's every 100th: sampling), "consecutive" (Paper 1/2's integers, terms) or "day" */
    { "Independent events", "botheach", SC_TOPIC, 0, 0,
      "P(A and B) = P(A) \xa9 P(B), and so on", "If not equal: not independent" },
    /* Jun22 Q18(d): x_statnotes' Compare words (C_AVG, C_VAR) without the two data lists they need. "Bigger"
       says which group goes where; no "range" on the line: the mark scheme refuses a comparison that has it.
       Nov20 Q12(a): a box plot has no mean or SD, and that mark scheme takes the median and IQR (or range) only: Med is
       the Box plot row's word, and Q3-Q1 gives the IQR from the plot. "spread" is that question's word (Jun22, Jun24
       and Jun25 take it too); "or median" is too wide. "central tendency" only inside a key word: TENDENCY (No Match
       before) finds the row, CENTRAL lists it after circle() and circle3() */
    { "Compare two groups", "comparison comparecentraltendency varied variation spread consistent average", SC_TOPIC, 0, 0,
      "Bigger mean/Med: higher on average", "Bigger SD/IQR (Q3-Q1): more spread" },
    /* Jun22 Q12: a box plot's shape, x_statnotes' skew rule (C_SKP, C_SKN, C_SKS) without the data. The label
       names all five lines: told only Q1, Med, Q3, a novice can take them as the first three numbers */
    { "Box plot: min, Q1, Med, Q3, max", "skewed skewness symmetrical whisker shape boxplot", SC_TOPIC, 0, 0,
      "Q3-Med > Med-Q1: positive skew", "<: negative skew, =: symmetrical" },
    /* Jun22 Q15(a): "identify the population". It names the list the sample is taken from, so the answer has the
       question's list in it: the mark scheme needs "adults on the electoral register", not "adults in the town" */
    { "Population (census: all of it)", "frame", SC_TOPIC, 0, 0,
      "Whole group the sample is from:", "all ___ on the list (sampling frame)" },
    /* Jun22 Q16(b)(i), (c): a table of counts gives no P(C) until it is divided by the total; with the Independent
       events row this makes 153/240 x 45/240 against 21/240. "both" names the table's "C and T" column.
       Jun25 Q19(b): on a Venn diagram P(X) is every number inside circle X (0.27 + 0.11 = 0.38): "all of A". Not
       "whole circle": Jun22's "cat only" is one region (101, not 153); not "added up": on Jun22's table C is 153.
       Jun19 Q14: a teacher can have several issues or none, so the table adds to 114, not the 120 teachers (Jun22's to
       386, not 240): the total counts everyone once. "number in" goes to make room (line 2 has none); "total" stays,
       so a table or Venn of probabilities still takes 1 from the "1 = P(A) + P(A')" row */
    { "Probability from counts (table)", "chosen random total", SC_TOPIC, 0, 0,
      "P(A) = all of A \xb9 total (everyone)", "P(A and B) = number in both \xb9 total" },
    /* Jun23 Q13: two coins, put back. "At least one" is 1 - none, "same type" is the two "both" cases added, and the
       coin put back is why both A is P(A) x P(A) (the mark scheme's 0.2 x 0.2): 0.04 + 0.64 = 0.68, 1 - 0.64 = 0.36.
       Three facts, two lines: the at-least rule goes in the label, which still starts "At least 1" (A, AT, LEAST keep
       it where it was); "Put back" stays on the product, which is wrong for picks not put back. Keys: the phrases
       typed without spaces (search takes letters only). "1", and no "one", "no" or "both" as words: ONE stays the
       "one-to-one" route to inverse() (Paper 1/2), NO and BOTH keep their pages. REPLACE was the critique's word;
       BACK (the question's) finds it only inside "putback", so PLACES keeps Casio's decimal places row */
    { "At least 1 = 1 - P(none); same type", "atleast sametype replace replacement putback", SC_TOPIC, 0, 0,
      "Same type: P(both A) + P(both B)", "Put back: P(both A) = P(A) \xa9 P(A)" },
    /* Nov20 Q13(c): "three different teachers", 109 of 200 secondary: picks kept out, so 109/200 x 108/199 x 107/198
       (the mark scheme refuses (109/200)^3, the put-back line's). After the row above, so equal scores keep it and the
       counts row first (CHOSEN: counts, then this). The label starts with a digit and has no "not", "back", "different"
       or "ones": they would push integrate() (N), implicit() (DIFFEREN) and paramdiff() (DIFFERENT) off page 1, and
       list it above fnrange() (NOT), the put-back row (BACK) and leastn() (ONE). "different" goes on line 1, with what
       a and n are; three factors, so the third pick is not left to the dots. No "notputback" key: PUT BACK would lose
       the put-back row */
    { "2+ picks without replacement", "chosen withoutreplacement", SC_TOPIC, 0, 0,
      "Different ones, a of n are A: P(all A)", "= a\xb9n \xa9 (a-1)\xb9(n-1) \xa9 (a-2)\xb9(n-2)..." },
    /* Jun24 Q13, Q18(a): (A u C) n B, P[(G n H)'], P(H | G') give no word to search. Casio's own cap and cup (E6 C4,
       E6 C3), as the paper prints them; in words they lead to the counts and Conditional rows (0.79, 7/61). No
       intersection, not, set, notation (vmeet(), fnrange(): Paper 1/2) or region (binomtest()) in the keys, and no
       shaded, diagram (Paper 1/2's area questions). "events" only inside a word: EVENT finds it after Independent
       events, and EVEN (Paper 1's odd/even proofs) keeps nproof() above it */
    { "\xe6\xc4 \xe6\xc3 ' |  Venn symbols", "union complement probabilityevents", SC_TOPIC, 0, 0,
      "A\xe6\xc4" "B: A and B (both);  A\xe6\xc3" "B: A or B", "A': not A;  P(A|B): P(A given B)" },
    /* Nov21 Q14: P(A n B) = 0.1, P(A' n B') = 0.2, P(B) = 2P(A), find P(A). Mutually exclusive's "P(A or B) = P(A) + P(B)"
       is only the P(A and B) = 0 case; nothing said "neither". Line 2 is written to put the given in: 1 - 0.2 = 0.8 =
       P(A) + 2P(A) - 0.1. The cup first: a letter first (P, A, N, E) would list it above Paper 1 commands. "events" only
       inside a key word, as the Venn row: EVENTS lists it third, EVEN keeps nproof() second. No "and" or "not" in the
       label (AND, NOT: Paper 1/2 pages); its "or" lists it first for OR, whose rows only have "or" inside their names */
    { "\xe6\xc3: P(A or B), neither", "neither union addition twoevents", SC_TOPIC, 0, 0,
      "P(A or B) = P(A) + P(B) - P(A and B)", "P(A or B) = 1 - P(A' and B'): neither" },
    /* Jun24 Q12: a frequency table typed as data gives IQR 4 (a printed wrong choice), not 3. Casio's Setup row and
       choice by name; the 1-Variable row above it says "data in List 1". The label starts with a digit: "Frequency"
       first would top F (factor(), fnrange(): Paper 1). "interquartile" only inside a word: INTERQUART, QUARTILE list
       it after 1-Variable, and IN..INTER (integrate(), binterm(), fnrange() on the way) keep their page */
    { "1-Variable: frequencies in List 2", "frequency iqrinterquartile iqr", SC_TOPIC, 0, 0,
      "Setup tab: 1Var Freq > List > 2,", "then Results tab: TOOLS > Comment" },
    /* Jun24 Q18: a table of probabilities read with the counts row needs its total, 1, and (a)(ii)'s 1 - 0.21 needs
       P(A') = 1 - P(A). No room on the counts or Venn rows. The label starts with a digit and "table" is only inside
       a word: PROBABILIT, TABLE list it third, and P, PR, PRO, TA (partfrac(), Show That, statpts(): Paper 1) keep
       their page. Jun25 Q19: a Venn diagram of probabilities adds to 1 too (a Venn of counts adds to the total, so
       "Probabilities" leads the line) */
    { "1 = P(A) + P(A')", "probabilitytable", SC_TOPIC, 0, 0,
      "Probabilities (table, Venn) add to 1,", "so P(A') = P(not A) = 1 - P(A)" },
    /* Jun25 Q16: a histogram with no scale (340 people; how many from 3 to 5 km, 340 x 19 / 34 = 190; why only an
       estimate; the skew; why density). SC_SAY, not SC_TOPIC: listed after the commands, so H (showthat(), factorthm()),
       DEN, FR, G, N, TO, W keep their page; nothing else matches HISTOGRAM, WIDTH, GROUPED, so the rows still come first.
       No area, estimate, interval, range (Paper 1/2 routes, the sums row), and no "class": CLA would list it above
       Maclaurin Expansions. With no scale, "area" gives the novice nothing to measure: the grid squares inside the bars
       are the mark scheme's own unit (34 in all, 19 from 3 to 5 km); "squares" alone could mean the whole grid column */
    { "Histogram: frequency density", "widths skewed skewness", SC_SAY, 0, 0,
      "Used as the class widths differ", "Long tail on the left: negative skew" },
    { "Histogram: number from a to b", "grouped", SC_SAY, 0, 0,
      "= total \xa9 bar squares a to b \xb9 all", "An estimate: exact values unknown" },
    /* V1SOLVE: Solve a Question, by the words a question has about itself (its type's words are its own search's:
       catalog_solve_pick); last, so no row before it moves */
    { "Solve a Question", "question questions exam", SC_SOLVE, 0, 0, 0, 0 },
    /* V1ONB: the welcome tour again (onboard.c), by its own words only (as Solve a Question: no other
       row's words find it); last, so no row before it moves. Not "help" or "new" (opt1test's corpus types
       them, "new" on the way to NEWTON: every list there stays main's), nor "started" (its stem is
       STARTING's: "starting value"); "getting started" finds it by GETTING */
    { "Welcome Tour", "welcome tour getting introduction intro onboarding tutorial guide", SC_TOUR, 0, 0, 0, 0 },
    /* V110SLIDER: Casio's Modify, with a slider for each letter and the transformation in words; last, so no row
       before it moves. Not "transformation", "translation" or "stretch": those find Transformation (Function tab),
       the tool for a question's two graphs */
    { "Sliders  Modify", "slider sliders modify animate", SC_SAY, 0, 0,
      "Graph&Table, Graph tab: TOOLS >", "Modify (a, b, c in y=)" },
    /* V110IMPLICIT: a circle, any relation in x and y, an inequality's region: typed whole in a Function tab row;
       last, so no row before it moves. Not "region" or "shaded" (Area's: "area of the shaded region") */
    { "Circle, Inequality  Function tab", "circle circles ellipse implicit relation inequality inequalities", SC_SAY, 0, 0,
      "Graph&Table, Function tab: type", "x\xe5\xc2+y\xe5\xc2=9, = SHIFT (, < CATALOG" },
    /* V110MATHS3: "shade the region that satisfies" (7357/3 Jun24 Q7a): the overlap alone is a setting of the OS */
    { "Inequalities Drawn  Graph", "satisfies satisfied inequalities inequality", SC_SAY, 0, 0,
      "Graph&Table: type y<2x+1", "(< CATALOG), SETTINGS 4 Intersection" },
    /* V110LEARN: CATALOG > Formulae: AQA's formulae, what must be known, the unit circle, the exact values;
       last, so no row before it moves. Keys only, every word of the query one of them and one a lead word (before
       the |): "values", "circle", "iterative formula" keep the rows they had first (opt1test's novice keys) */
    { "Formulae  CATALOG", "formula formulae formulas booklet|sheet", SC_LEARN, 0, 0, 0, 0 },
    { "Must Know  Formulae", "must learn memorise memorize remember|know heart formula formulae formulas", SC_LEARN, 2, 0, 0, 0 },
    { "GCSE Formulae  CATALOG", "gcse|formula formulae formulas sheet", SC_LEARN, 3, 0, 0, 0 },
    { "Unit Circle  CATALOG", "unit cast|circle diagram quadrant quadrants", SC_LEARN, 4, 0, 0, 0 },
    { "Exact Values  CATALOG", "values value|exact table special angle angles", SC_LEARN, 5, 0, 0, 0 },
    /* V110FILES: tables both ways: saved as CSV into My files (the computer's installer copies them over), opened again.
       Last: every entry before keeps its id (opt1test's lists are main's with these two taken out) */
    { "Save as CSV  My files", "csv save export file files computer laptop pc excel copy transfer usb", SC_SAY, 0, 0,
      "Lists, matrices, sheets, tables:", "TOOLS > CSV > Save As > My files" },
    { "Open a CSV  My files", "csv open load import file files computer", SC_SAY, 0, 0,
      "eActivity > My files opens it;", "TOOLS > CSV > Load reads it in" },
    /* V110EDEXCEL: the booklet's tables: last, only with a board that prints them (NSCREENS) */
    { "Statistical Tables  Formulae", "tables table percentage cumulative|statistical statistics points normal binomial pmcc correlation critical values value random numbers distribution",
      SC_LEARN, 6, 0, 0, 0 },
    /* its large data set, and the sentences its statistics marks want */
    { "Large Data Set  Formulae", "large rainfall sunshine windspeed gust humidity cloud oktas knots beaufort visibility pressure weather trace tr hemisphere "
      "leuchars leeming heathrow hurn camborne beijing jacksonville perth|data set station cover speed daily mean total maximum relative wind direction", SC_LEARN, 8, 0, 0, 0 },
    { "Statistics in Words  Formulae", "interpret interpretation extrapolation extrapolate improved|words sentence sentences context gradient linear statistics", SC_LEARN, 9, 0, 0, 0 },
};
#define SCREENS_ALL (int)(sizeof screens / sizeof *screens)
#define NSCREENS (SCREENS_ALL - (screens_tables ? 0 : 3))
static bool screens_tables;                 /* (board()->tables, set where a search starts: read for every row) */
#define SCREEN0 0xF000                      /* found[] holds SCREEN0 + s for a screen */
#define SETROW0 0xE000                      /* SET2: ... and SETROW0 + i for a setting (settings_search_*) */
#define NSETROWS 128
/* V110SEARCH: HOME's own rows (homesearch.h), listed only by HOME's search (catalog_home) */
#define SOLVE0 0xD000                       /* V1SOLVE: found[] holds SOLVE0 + t for Solve a Question's type t */
#define SCI0 0xB000                         /* + a science's form (sci.h), or + SCISUB + a science */
#define SCISUB 0x800
#define NSCI 24                             /* the most listed */
#define SCINONE (SCI0 + 0xfff)              /* the row that says there was no memory for their names; it opens Database */
#define HROW0 0xC000                        /* + a row of hs_rows */
#define ELEM0 0xC100                        /* + an element's number, 1..118 */
#define CONST0 0xC180                       /* + a physical constant, 0..38 */
#define FILE0 0xC200                        /* + a title of My files (< CUDB_LIST 400) */
#define ADDIN0 0xC400                       /* + an add-in on HOME */
#define NHOMEFILES 400
#define HOME_FOUND (256 + 119 + HS_NCONST + NHOMEFILES + 16 + XS_N)
bool catalog_home;                          /* set by calc_search: the search is HOME's */
int (*catalog_home_calc)(void);             /* V110SEARCH (calc.c): opens Calculate with what was typed in its line */
int catalog_home_exit = -1;                 /* what home_run is to return after the search (-1: HOME) */
bool catalog_fields;                        /* UX8: a search from a setup field: commands only, no screens */
bool catalog_go_home;                       /* PFIX4: a screen opened from search was left with HOME */
bool catalog_area_pick;                     /* NOV1FIX3: the last pick came from an "area" search */
/* crif1: the topic rows (SC_TOPIC, Criftal's AQA Paper 3 rows, G3a) were written for the public tree's plain
   matcher: a label's words as typed (no stems: GROUPED is not "groups"), keys of words run together
   ("probabilityevents", "probabilitytable") found inside them */
static int plain_in(char const *s, char const *q)
{
    int ql = (int)strlen(q), best = 0;
    for(int i = 0; s[i] && best < 3; i++) {
        int k = 0;
        while(k < ql && s[i + k] && (s[i + k] | (s[i + k] >= 'A' && s[i + k] <= 'Z' ? 32 : 0)) == q[k]) k++;
        if(k < ql) continue;
        int v = i == 0 ? 3 : !word_char(s[i - 1]) ? 2 : 1;
        if(v > best) best = v;
    }
    return best;
}
static int topic_score(int s, char const *q)
{
    char const *l = screens[s].label, *keys = screens[s].keys;
    int ql = (int)strlen(q), w = plain_in(l, q), v = find_in(keys, (int)strlen(keys), q, true);
    if(ql <= 2 && w < 3 && !find_in(l, (int)strlen(l), q, true)) w = 0;     /* two letters (TA, PR): the label's start or a whole word (SD) */
    if(w == 1 && ql < 4) w = 0;
    if(v >= 2 || w == 3) return 0;     /* a key word: ahead of a typed command named by it (MEDIAN: 1-Variable, then Median()) */
    bool in = false;                   /* run together: 4 letters at its start are a key word (PROB; PRO keeps its page), inside it low (EVENT) */
    for(char const *k = keys; *k && ql >= 3; ) {
        while(*k == ' ') k++;
        int n = (int)strcspn(k, " ");
        if(ql >= 4 && n >= ql && !strncmp(k, q, ql)) return 0;
        for(int j = 1; j + ql <= n; j++) if(!strncmp(k + j, q, ql)) in = true;
        k += n;
    }
    return w >= 2 ? 1 : w || in ? 5 : 255;
}
static int screen_score1(int s, char const *q)
{
    if(screens[s].kind == SC_TOPIC) return topic_score(s, q);
    if(screens[s].kind == SC_LEARN) return find_in(screens[s].keys, (int)strlen(screens[s].keys), q, true) >= 2 ? 0 : 255;   /* V110LEARN */
    if(screens[s].kind == SC_SOLVE || screens[s].kind == SC_TOUR) { int v = find_in(screens[s].keys, (int)strlen(screens[s].keys), q, true); return v >= 2 ? 0 : 255; }   /* V1SOLVE: its keys only (SOLVE is solve()'s) */
    /* NOV3FIX3: the name only, never the category after it ("Formula Solver", "Equation") */
    char const *l = screens[s].label, *cat = strstr(l, "  ");
    int v = find_in(screens[s].keys, (int)strlen(screens[s].keys), q, true), w = find_in(l, cat ? (int)(cat - l) : (int)strlen(l), q, false);
    return w == 3 ? 0 : v >= 2 || w >= 2 ? 1 : v || w ? 5 : 255;   /* 0: the label starts with q, as a command's name would */
}

/* How well item i answers q. 0: its text starts with q; 1, 2: a later word
   of it does, or q is inside it; 3: a word of its category name starts with
   q; 4: a keyword does; 5, 6: inside the name, inside a keyword; 255: no */
#define SCORES 7
static int search_score1(int i, char const *q)
{
    int open, v = find_in(item_label(i), typed_len(i, &open), q, false), h = help_of(i);
    if(v) return 3 - v;
    char const *name = item_name(i);
    int w = name ? find_in(name, (int)strlen(name), q, false) : 0;
    int k = h >= 0 ? find_in(help_keys(h), (int)strlen(help_keys(h)), q, true) : 0;
    return w >= 2 ? 3 : k >= 2 ? 4 : w ? 5 : k ? 6 : 255;
}
static bool query_has(char const *q, char const *words);
static int screen_score(int s, char const *q)
{
    int r = words_score(screen_score1, s, q);
    /* V110LEARN: CATALOG > Formulae's rows: every word one of its keys, and one a lead word (before the |) */
    if(screens[s].kind == SC_LEARN && r != 255) {
        char const *k = screens[s].keys;
        int lead = (int)strcspn(k, "|");
        bool led = false;
        for(int j = 0; j < wq.n; j++) led |= find_in(k, lead, wq.w[j], true) >= 2;
        return r < MISS && led ? r : 255;
    }
    /* NOV3FIX1: Trig Solve for "solve" without a trig word: after the general solvers (x²-5x+6=0 is not its job) */
    if(screens[s].kind == SC_TRIG && r != 255 && *q
       && !query_has(q, "trig trigonometric trigonometry interval sin cos tan theta sec cosec cot trigsolve"))
        r += MISS;
    /* NOV4FIX1: "consecutive" is Sequence Behaviour's word only beside "terms" (not "consecutive days": AQA Jun20 Q8b) */
    if(screens[s].kind == SC_APP && r != 255 && query_has(q, "consecutive") && !query_has(q, "term terms")) r += MISS;
    /* (a command's letters typed, TRIGE for trigexact(): the command first, not "Trig" by its stem) */
    if(screens[s].kind == SC_TRIG && r != 255)
        for(char const *p = q; *p; ) {
            while(*p == ' ') p++;
            int n = 0;
            while(p[n] && p[n] != ' ') n++;
            if(n > 4 && !strncmp(p, "trig", 4) && strncmp(p, "trigsolve", n) && strncmp(p, "trigonometr", n < 11 ? n : 11)) { r += MISS; break; }
            p += n;
        }
    return r;
}
static int search_score(int i, char const *q) { return words_score(search_score1, i, q); }

/* SET2: how well setting i answers a word of q: 0 its name starts with it, 1 a later word of the
   name does, 2 one of its words (settings.c) is it, 3 the word is "setting" or "option", 4 inside
   its name (3 letters or fewer); 255 no */
static int set_geo0 = 0x7fff;               /* V110GEOM: the first of Geometry's settings rows (search_fill) */
static int set_score1(int i, char const *q)
{
    /* (whether the word is "setting" or "option" is the same for every row: worked out once a word) */
    static char const any[] = "setting settings option options";
    static char last[32];
    static bool any_hit;
    if(strncmp(last, q, sizeof last)) {
        snprintf(last, sizeof last, "%s", q);
        any_hit = find_in(any, (int)sizeof any - 1, q, true) >= 2;
    }
    char const *l = settings_search_label(i), *k = settings_search_keys(i);
    if(i >= set_geo0) return find_in(k, (int)strlen(k), q, true) >= 2 ? 2 : 255;     /* V110GEOM: Geometry's: by its words */
    /* V110EDEXCEL: Exam Board by a whole word of its own or most of one: not under every B, EX or AR */
    if(strlen(q) < 4 && strcmp(q, "aqa") && !strcmp(l, "Exam Board")) return 255;
    int w = find_in(l, (int)strlen(l), q, false);
    if(w >= 2) return 3 - w;
    if(*k && find_in(k, (int)strlen(k), q, true) >= 2) return 2;
    if(any_hit) return 3;
    return w ? 4 : 255;
}

/* NOV0FIX2: the tool a question's words mean, listed first for them (dy/dx, chain rule: diff) */
static struct { char const *label, *words; } const leads[] = {
    { "diff()", "dy dx chain product quotient rule derivative differentiate differentiation" },
    /* NOV4FIX2: a question's inequality words (AQA 7357/1 Jun20 Q8b "exceeds 14", Q4b "the inequality") */
    { "solve()", "exceeds exceed exceeding exceeded inequality inequalities more greater less fewer below above than" },
};
static int lead_one(int l, char const *q)
{
    return strlen(q) >= 2 && find_in(leads[l].words, (int)strlen(leads[l].words), q, false) >= 2 ? 0 : 255;
}
static bool searchable(int i)
{
    if(cat_nosearch[i >> 3] >> (i & 7) & 1) return false;
    if(adv_hidden(i)) return false;         /* GIAC1 */
    /* NOV3FIX3: Further Maths (AQA A-level Maths only): typable, never listed by search */
    static char const *const fm[] = { "cis(", "cisbin(", "induct(", "rootpat(", "mdet(" };
    char const *l = item_label(i);
    for(unsigned k = 0; k < sizeof fm / sizeof *fm; k++) if(!strncmp(l, fm[k], strlen(fm[k]))) return false;
    return true;
}

/* EX1: a question's word whose tool would otherwise come below a command that only has the word inside its
   name ("area under the curve": parea() matched "area" first): the item to list first */
static struct { char const *word, *item; } const topic_first[] = { { "integral", "integrate()" },    /* NOV3FIX3: "area": the Area screen */
    { "prime", "factor()" } };      /* V110AUDITMATHS: factor(360)=2^3×3^2×5; it listed cexample() alone */
/* NOV3FIX2: every word given: "gradient of the curve" (an equation in x and y, AQA 7357/1 Jun21 Q12a) lists implicit()
   first; "gradient of C" (a parametric C) does not */
static struct { char const *words, *item; } const topic_all[] = { { "gradient curve", "implicit()" } };

/* NOV2FIX3: items kept out of searches whose words mean another tool: the 3D vector tools out of the 2D
   words (Lines and Points answers them; a vector word keeps them), linmodel() out of "intercept", the
   integral template out of "area" (integrate() answers it), the list and spreadsheet sums out of "sum" */
static struct { char const *words, *items, *keep; } const hide[] = {
    { "closest nearest perpendicular bisector distance line lines intersect intersects intersection meet meets "
      "parallel point points midpoint mid axis intercept coordinates", "vdist( vmeet( vpar( vpgram(",
      "vector vectors plane planes 3d skew direction position" },
    { "intercept intercepts", "linmodel(", "log model linear" },
    /* NOV3FIX3: the Area screen answers these; a word for integrating keeps them */
    { "area areas shaded region enclosed bounded", "integrate( parea( \xe6\xbb(", "integrate integral integration integrating parametric" },
    /* NOV3FIX3: the stats lane out of the pure words (binomtest's critical region) */
    { "shaded enclosed bounded area areas axis axes curve", "binomtest(", "critical hypothesis test binomial significance" },
    { "sum sums", "Sum( CellSum(", "list lists cell cells spreadsheet" },
    /* NOV4FIX2: zsolve() is Further Maths (z and z*): typable, not under "solve"; Min()/Max() (of a list) under FMin/FMax */
    { "solve solves solving solution solutions", "zsolve(", "complex conjugate" },
    { "minimum maximum min max", "Min( Max(", "list lists" },
    /* NOV4FIX3: the Arithmetic Series form takes a Σ ("the sum of this series", AQA 7357/1 Jun20 Q10b): not
       sumseries() (the sum alone) or seriesx() under "series"; an expansion word keeps seriesx() */
    { "tide tides tidal", "simplify( Lower tLow Normal", "" },     /* (by their first letters: a tide is an equation to solve) */
    { "series", "sumseries( seriesx(", "expansion expansions expand binomial maclaurin" },
};
/* a word of q (filler words aside) is one of words */
static bool query_has(char const *q, char const *words)
{
    char w[32];
    for(char const *p = q; *p; ) {
        while(*p == ' ') p++;
        int n = 0;
        while(p[n] && p[n] != ' ') n++;
        if(!n) break;
        if(n > 31) n = 31;
        memcpy(w, p, n); w[n] = 0;
        p += n;
        if(!stop_word(w) && find_in(words, (int)strlen(words), w, true) >= 2) return true;
    }
    return false;
}
#define NHIDE (int)(sizeof hide / sizeof *hide)
static bool hide_on[NHIDE];                 /* the rules this query sets off (search_fill) */
static bool hidden(int i)
{
    for(int h = 0; h < NHIDE; h++) {
        if(!hide_on[h]) continue;
        char const *l = item_label(i);
        for(char const *p = hide[h].items; *p; ) {
            char const *e = strchr(p, ' ');
            size_t n = e ? (size_t)(e - p) : strlen(p);
            if(!strncmp(l, p, n)) return true;
            p += n;
            while(*p == ' ') p++;
        }
    }
    return false;
}

/* NOV2FIX3: a word of q (3 letters or more, filler aside) starts topic word t ("are", "area": area) */
static bool topic_word(char const *q, char const *t)
{
    for(char const *p = q; *p; ) {
        while(*p == ' ') p++;
        int n = 0;
        while(p[n] && p[n] != ' ') n++;
        if(!n) break;
        char w[32];
        int k = n > 31 ? 31 : n;
        memcpy(w, p, k); w[k] = 0;
        p += n;
        if(k >= 3 && !stop_word(w) && !strncmp(t, w, k) && (size_t)k <= strlen(t)) return true;
    }
    return false;
}

/* V110SEARCH: HOME's own rows, scored as the screens are (screen_score1): 0 the name starts with the word,
   1 a later word of the name is it, 4 only a key word is it (listed after Calculate's rows: KEY4), 5 inside
   the name (3 letters or fewer); 255 no */
#define KEY4 4
/* a name (its first ln bytes) and its key words k: 0 the name starts with q, 1 a later word of it is q, KEY4 only
   a key word is q, 5 inside them (inside: that counts); 255 no */
static int name_score(char const *l, int ln, char const *k, char const *q, bool inside)
{
    int v = k ? find_in(k, (int)strlen(k), q, true) : 0, w = find_in(l, ln, q, false);
    return w == 3 ? 0 : w >= 2 ? 1 : v >= 2 ? KEY4 : inside && (v || w) ? 5 : 255;
}
/* V110FMMECH: a bit for each letter a word of s starts with. A row none of whose words starts as q does needs no
   find_in (but 3 letters or fewer may be inside a word of its name) */
static uint32_t firsts(char const *s)
{
    uint32_t m = 0;
    for(bool in = false; s && *s; s++) {
        bool w = word_char(*s);
        if(w && !in) m |= 1u << (*s & 31);
        in = w;
    }
    return m;
}
static int hrow_score1(int r, char const *q)
{
    static uint32_t first[256];             /* (worked out once; a row past them is looked at in full) */
    if(hs_rows[r].flags & HSF_OVERRIDE) return 255;
    if(r < 256 && q[0] && q[1] && q[2] && q[3]) {
        if(!first[r]) first[r] = firsts(hs_rows[r].label) | firsts(hs_rows[r].keys);
        if(!(first[r] & 1u << (*q & 31))) return 255;
    }
    char const *l = hs_rows[r].label, *cat = strstr(l, "  ");
    return name_score(l, cat ? (int)(cat - l) : (int)strlen(l), hs_rows[r].keys, q, true);
}
static bool q_alone;                        /* the query is one word (a symbol or a number names an element) */
static bool all_digits(char const *q) { if(!*q) return false; for(; *q; q++) if(*q < '0' || *q > '9') return false; return true; }
/* an element: by its name (3 letters or more of its start, or a later word), its symbol alone, its number */
static int elem_score1(int n, char const *q)
{
    int ql = (int)strlen(q);
    if(all_digits(q)) return atoi(q) == n ? 0 : 255;
    char const *name = hs_elem_name(n), *sym = hs_elem_sym(n);
    if(q_alone && ql <= 3 && (int)strlen(sym) == ql && same(sym, q, ql)) return 0;
    return ql >= 3 ? name_score(name, (int)strlen(name), NULL, q, false) : 255;
}
static int const_score1(int i, char const *q)
{
    char const *l = hs_const_name(i);
    return name_score(l, q[1] ? (int)strlen(l) : 0, hs_const_keys(i), q, false);     /* (one letter: a symbol, by its keys) */
}
static int file_score1(int i, char const *q)
{
    char const *t = hs_file_title(i);
    return name_score(t, (int)strlen(t), NULL, q, true);
}
int home_addins(void) __attribute__((weak));
char const *home_addin_name(int i) __attribute__((weak));
static int addin_score1(int i, char const *q)
{
    char const *t = home_addin_name(i);
    return name_score(t, (int)strlen(t), NULL, q, true);
}
static int solve_score1(int t, char const *q);
static char const *const solve_keys[XS_N];
static char const *edx_keys(int t);

/* V200LANG: a name s ("Name  Where": the name) in the language on show, its letters plain and small, so it is found
   typed without its accents, beside the English name and words. "": it has no other */
static char const *lang_name(char const *s, int page)
{
    static char f[96];
    char t[96];
    char const *cut = s ? strstr(s, "  ") : NULL, *r;
    size_t n = !s ? 0 : cut ? (size_t)(cut - s) : strlen(s);
    if(!lang_cur || !n || n >= sizeof t) return "";
    memcpy(t, s, n); t[n] = 0;
    lang_page = (uint8_t)page;
    r = lang_find(t);
    lang_page = LANG_APP;
    if(r == t) return "";
    lang_fold(f, sizeof f, r);
    return f;
}
/* how well row i's name in the language answers q (one, a scorer, says what kind of row it is): the scorer's own steps */
static int solve_exact1(int t, char const *q);
static int lang_score(int (*one)(int, char const *), int i, char const *q)
{
    char const *l;
    int page = LANG_APP, later = 1, inside = 5;
    if(one == search_score1) { l = item_name(i); page = LANG_CATALOG; later = 3; }
    else if(one == set_score1) { if(i >= set_geo0) return 255; l = settings_search_label(i); page = LANG_SETTINGS; inside = 4; }
    else if(one == screen_score1) l = screens[i].kind == SC_LEARN ? NULL : screens[i].label;
    else if(one == hrow_score1) l = hs_rows[i].flags & HSF_OVERRIDE ? NULL : hs_rows[i].label;
    else if(one == elem_score1) { if(strlen(q) < 3) return 255; l = hs_elem_name(i); }
    else if(one == const_score1) { if(!q[1]) return 255; l = hs_const_name(i); }
    else if(one == solve_score1 || one == solve_exact1) l = xq_solve_name(i);
    else return 255;                        /* (files and add-ins have the names they were given) */
    l = lang_name(l, page);
    int v = *l ? find_in(l, (int)strlen(l), q, false) : 0;
    return v == 3 ? (later == 3 ? 3 : 0) : v == 2 ? later : v ? inside : 255;
}
/* V110SEARCH: typo tolerance (HOME only). A word of 4 letters or more that starts no word anywhere in the
   index (and is not a stem of one) is read as the nearest word that does, one letter off (two from 7
   letters), its first letter kept: CHIAN is CHAIN, STASTICS STATISTICS, HYPOTHISIS HYPOTHESIS, IORN IRON.
   The index's words are read where they are (no copy in RAM). */
typedef struct { char w[32]; int n, stem; bool hit; int best; char to[32]; } typo_t;
static typo_t *typo_w;
static int typo_n;
/* a[0..n) (lower case) and b[0..m) at most cap edits apart: a letter missing, one too many, two swapped, or (sub) one wrong */
static bool near(char const *a, int n, char const *b, int m, int cap, bool sub)
{
    while(n && m && *a == lower(*b)) { a++; b++; n--; m--; }
    if(!n || !m) return n + m <= cap;
    if(!cap) return false;
    return near(a + 1, n - 1, b, m, cap - 1, sub) || near(a, n, b + 1, m - 1, cap - 1, sub)
        || (sub && near(a + 1, n - 1, b + 1, m - 1, cap - 1, sub))
        || (n > 1 && m > 1 && a[0] == lower(b[1]) && a[1] == lower(b[0]) && near(a + 2, n - 2, b + 2, m - 2, cap - 1, sub));
}
/* how far apart (the start of a longer b against a typed so far too): 1, 2, or 3 (more than cap) */
static int typo_dist(char const *a, int n, char const *b, int m, int cap)
{
    bool sub = n >= 7;                      /* a wrong letter only in a long word (STRONG is no STRING) */
    for(int d = 1; d <= cap; d++)
        if(near(a, n, b, m, d, sub) || (m > n && near(a, n, b, n, d, sub))) return d;
    return 3;
}
static bool typo_whole;                     /* the words read now are Edexcel's questions' (EDX): only one letter out of a whole one counts, so
                                               no word of a question is taken for one of them (explain, explanatory) */
static void typo_text(char const *s)
{
    int open = 0;                           /* V110FMMECH: every word found in the index: nothing more to look for */
    for(int k = 0; k < typo_n; k++) open += !typo_w[k].hit;
    if(!s || !open) return;
    for(char const *p = s; *p; ) {
        if(!word_char(*p)) { p++; continue; }
        char const *e = p;
        while(*e && word_char(*e)) e++;
        int dl = (int)(e - p);
        for(int k = 0; k < typo_n; k++) {
            typo_t *t = &typo_w[k];
            if(t->hit || lower(*p) != lower(t->w[0])) continue;
            int qs = t->stem;
            if((dl >= t->n && same(p, t->w, t->n)) || (dl >= qs && same(p, t->w, qs) && stem_len(p, dl) == qs)) { t->hit = true; continue; }
            int cap = t->n >= 7 && !typo_whole ? 2 : 1;
            int d = typo_whole && dl > t->n + 1 ? 3 : typo_dist(t->w, t->n, p, dl, cap);     /* (a word typed so far: against the start of a longer one too) */
            if(d <= cap && d < t->best && dl < 32) { t->best = d; memcpy(t->to, p, dl); t->to[dl] = 0; for(char *c = t->to; *c; c++) *c = (char)lower(*c); }
        }
        p = e;
    }
}
/* V200PAPERS: a sentence typed as the question prints it, when no row has every word of it: the rows were then the ones
   with any one of the words ("car velocity": Carbon). Each tool's clues instead: 2 for a word before the |, 1 for one
   after it; the two tools with the most come first, if they have 2 or more. A word is here when questions of three AQA papers
   or more have it for this tool, or it is the syllabus's own word for the topic; never one from a single question's story.
   In the order a tie goes */
static struct { int8_t type; char const *label, *words; } const clues[] = {
    { XS_CONNECT, 0, "trailer tow towing towed pulley peg tension|string rope taut inextensible driving resistance released light" },
    { XS_MOMENTS, 0, "rod plank pivot moments uniform|equilibrium reaction horizontal support" },
    { XS_SLOPE, 0, "friction rough slope inclined crate|coefficient surface horizontal rope pull plane remains" },
    { XS_PROJ, 0, "projectile projected|angle horizontal ball height above ground maximum lands" },
    { XS_FMA, 0, "resultant newtons weight|force forces magnitude acting mass equilibrium resistance particle" },
    { XS_SUVAT, 0, "speed|velocity acceleration constant displacement distance time travel ball rest seconds straight particle graph" },
    { XS_VARACC, 0, "displacement|velocity acceleration expression time terms particle moves moving distance speed position seconds" },
    { XS_MODEL, 0, "model modelled population predict january|year years temperature estimate growth log against plot straight fit constants value minutes likely long context days" },
    { XS_P3MODEL, 0, "initially temperature|model modelled equation maximum predicted value minutes hours constant find formula" },     /* V110MATHS3 */
    { XS_P3VENN, 0, "venn|diagram region regions probability event" },
    { XS_P3TABLE, 0, "|table probability probabilities events selected random event independent" },
    { XS_P3PICK, 0, "coins counters replacement|random probability both type same bag box colour places" },
    { XS_P3DATA, 0, "outlier outliers summarised|mean standard deviation data calculate sample compare" },
    { XS_DE, 0, "differential dt|rate proportional solve equation time terms model" },
    { XS_RATES, 0, "rate dv dh dr|increasing decreasing change volume radius depth height" },
    { XS_SECTOR, 0, "sector arc segment|radians minor subtended perimeter angle area centre" },
    { XS_CIRCLE, 0, "circle centre radius diameter|tangent equation passes through intersect chord" },
    { XS_TRIANGLE, 0, "triangle|angle obtuse acute length side sides area abc ab ac bc cosine sine" },
    { XS_VECT, 0, "vector vectors parallelogram quadrilateral collinear rhombus|position vertices points magnitude parallel speed" },
    { XS_OPT, 0, "calculus|maximum minimum area volume surface height radius rectangle" },
    { XS_AREA, 0, "shaded region bounded enclosed|area curve axis between" },
    { -1, "Trapezium Rule", "ordinates strips trapezium underestimate overestimate|rule estimate approxim area rectangles" },
    { XS_PARAM, 0, "parametric|dt curve terms length" },
    { XS_CHORD, 0, "principles|differentiation differentiate gradient limit chord" },
    { XS_STAT, 0, "stationary turning inflection convex concave maximum minimum|nature curve point points coordinates increasing decreasing" },
    { XS_TANGENT, 0, "tangent normal|curve equation point parallel gradient axis" },
    { -1, "Lines and Points", "perpendicular bisector midpoint|line parallel equation points coordinates gradient straight" },
    { XS_BINOM, 0, "expansion ascending|binomial powers coefficient terms valid approxim" },
    { XS_ROOT, 0, "raphson iterative cobweb staircase|root formula xn newton considering solution fails converge" },
    { XS_SEQ, 0, "sequence recurrence|un periodic limit defined" },
    { -1, "transf()", "transformation transformations transformed stretch translation translated maps mapped onto|graph curve scale factor sequence parallel" },
    { XS_CORR, 0, "correlation|hypothesis test significance level evidence" },
    { XS_NTEST, 0, "hypothesis|mean normally test level significance claim evidence investigate sample carry" },
    { XS_BTEST, 0, "hypothesis|proportion test level significance claim evidence investigate carry" },
    { XS_NORMAL, 0, "normally distributed|mean standard deviation random variable probability" },
    { -1, "Correlation r", "scatter correlation|diagram outlier relationship" },
    { -1, "Discrete", "discrete|distribution random variable table value" },
    { XS_BDIST, 0, "fewer binomial independence|probability least more exactly particular random assumption necessary distribution times" },
    { -1, "Sampling", "sampling advantage disadvantage|sample method random simple name collect survey" },
    { -1, "Show That", "prove proof contradiction identity multiple|odd even integer integers prime rational irrational" },
    { XS_TRIG, 0, "|sin cos tan theta solve solutions interval equation" },
    { -1, "Small Angles", "|small approxim sin cos tan" },
    { -1, "Show That", "rearrang|equation form satisfies" },
    { -1, "solve()", "inequality logarithms|solve equation solution log ln exact values set" },
};
#define NCLUES (int)(sizeof clues / sizeof *clues)
static void typo_scan(void)
{
    screens_tables = board()->tables;
    for(int s = 0; s < NSCREENS; s++) { typo_text(screens[s].label); typo_text(screens[s].keys); }
    for(int r = 0; r < hs_nrows; r++) { typo_text(hs_rows[r].label); typo_text(hs_rows[r].keys); }
    for(int t = 0; t < xs_shown(); t++) { typo_text(solve_keys[t]); typo_text(edx_keys(t)); typo_text(xq_solve_name(t)); }
    for(int c = 0; c < NCLUES; c++) typo_text(clues[c].words);      /* V200PAPERS: "calculus" is no slip for calculate */
    int ns = settings_search_count();
    if(ns > settings_search_geo0()) ns = settings_search_geo0();     /* V110GEOM: (not Geometry's: found by GEOMETRY only) */
    for(int i = 0; i < ns; i++) { typo_text(settings_search_label(i)); typo_text(settings_search_keys(i)); }
    for(int i = CAT_ALG_FIRST; i < CAT_ITEMS; i++) if(searchable(i)) typo_text(item_label(i));
    for(int i = 0; i < CAT_ITEMS; i++) if(searchable(i)) typo_text(item_name(i));
    for(int h = 0; h < CAT_HELP_N; h++) typo_text(help_keys(h));
    for(unsigned l = 0; l < sizeof leads / sizeof *leads; l++) typo_text(leads[l].words);
    typo_whole = true;
    if(board()->edx) typo_text(hs_edx_words);
    typo_whole = false;
    for(int n = 1, ne = hs_elements(); n <= ne; n++) typo_text(hs_elem_name(n));
    for(int i = 0; i < HS_NCONST; i++) typo_text(hs_const_name(i));
    if(lang_cur) {                          /* V200LANG: the names in the language: a word of theirs is no slip */
        for(int s = 0; s < NSCREENS; s++) typo_text(lang_name(screens[s].label, LANG_APP));
        for(int r = 0; r < hs_nrows; r++) typo_text(lang_name(hs_rows[r].label, LANG_APP));
        for(int t = 0; t < xs_shown(); t++) typo_text(lang_name(xq_solve_name(t), LANG_APP));
        for(int i = 0; i < ns; i++) typo_text(lang_name(settings_search_label(i), LANG_SETTINGS));
        for(int i = 0; i < CAT_ITEMS; i++) if(searchable(i)) typo_text(lang_name(item_name(i), LANG_CATALOG));
        for(int n = 1, ne = hs_elements(); n <= ne; n++) typo_text(lang_name(hs_elem_name(n), LANG_APP));
        for(int i = 0; i < HS_NCONST; i++) typo_text(lang_name(hs_const_name(i), LANG_APP));
    }
}

/* the next word of *p (spaces skipped), its first 70 bytes in w; its length, 0 at the end */
static int next_word(char const **p, char *w)
{
    while(**p == ' ') ++*p;
    int k = 0;
    while((*p)[k] && (*p)[k] != ' ') k++;
    int m = k > 70 ? 70 : k;
    memcpy(w, *p, m); w[m] = 0;
    *p += k;
    return k;
}
/* s added to out's words */
static void add_word(char *out, int size, char const *s)
{
    int o = (int)strlen(out);
    snprintf(out + o, size - o, &" %s"[!o], s);
}
/* V110SEARCH: what HOME's search looks for, from what was typed: a maths token (ALPHA's keys) as the
   words of what it is, a short form as AQA's words, a misspelt word as the word it nearly is */
static void home_query(char const *q, char *out, int size)
{
    char t[200] = "", w[72];
    for(char const *p = q; next_word(&p, w); ) {
        int f = 0;                          /* 1 x, 2 y, 4 a square, 8 a cube, 16 not all letters, 32 not all digits */
        for(unsigned char const *c = (unsigned char const *)w; *c; c++) {
            f |= (*c < 'a' || *c > 'z') << 4 | (*c < '0' || *c > '9') << 5 | (*c == 0x90) | (*c == 'y') << 1;
            if(*c == 0xe5 || *c == '^') f |= (c[1] == 0xc2 || c[1] == '2') << 2 | (c[1] == 0xc3 || c[1] == '3') << 3;
        }
        char const *say = w;                                    /* (digits: an element's number) */
        if((f & 48) == 48) say = (f & 7) == 7 ? "circle" : (f & 9) == 9 ? "cubic" : (f & 5) == 5 ? "quadratic"
                               : f & 3 ? "graph" : "calculate";
        else if(!(f & 16) && hs_synonym(w)) say = hs_synonym(w);
        add_word(t, sizeof t, say);
    }
    /* the misspelt words */
    typo_t tw[8];
    typo_w = tw;
    typo_n = 0;
    for(char const *p = t; typo_n < 8; ) {
        int k = next_word(&p, w);
        if(!k) break;
        typo_t *e = &tw[typo_n];
        bool alpha = k >= 4 && k < 32;
        for(int i = 0; i < k && alpha; i++) if(w[i] < 'a' || w[i] > 'z') alpha = false;
        if(alpha && !stop_word(w)) { strcpy(e->w, w); e->n = k; e->stem = stem_len(w, k); e->hit = false; e->best = 99; e->to[0] = 0; typo_n++; }
    }
    if(typo_n) typo_scan();
    out[0] = 0;
    static char const filler[] = "possible satisfies satisfy determine deduce obtain suitable stay stays remain remains";     /* V110MATHS1: a question's, beside what it is about */
    bool fit = board()->edx && strstr(t, "suitable") && strstr(t, "model");     /* (Edexcel asks whether a model is suitable) */
    int named = 0;
    for(char const *p = t; next_word(&p, w); ) named += !stop_word(w) && find_in(filler, sizeof filler - 1, w, true) < 3 - 1;
    for(char const *p = t; next_word(&p, w); ) {
        char const *say = w;
        if(named && strlen(w) > 3 && !(fit && !strcmp(w, "suitable")) && find_in(filler, sizeof filler - 1, w, true) >= 2) continue;
        for(int i = 0; i < typo_n; i++) if(!tw[i].hit && tw[i].best <= 2 && !strcmp(tw[i].w, w)) say = tw[i].to;
        add_word(out, size, say);
    }
    typo_w = NULL;
}

/* V110SEARCH: HOME's own scores (search_fill; out of it, so Calculate's search runs as before): HOME's rows,
   Solve a Question's types, add-ins, elements, constants, My files, in that order (hid: each one's id) */
#define HOME_N (256 + XS_N + 16 + 119 + HS_NCONST + NHOMEFILES)
static uint8_t hsc[HOME_N];
static int hn, nk;
static struct { int16_t at; uint16_t id; } hk[6];  /* where each kind starts in hsc[], and the id of its first (no table of ids: static RAM) */
static void home_add(int (*one)(int, char const *), int id0, int i0, int n, int cap, char const *q)
{
    if(n > cap) n = cap;
    hk[nk].at = (int16_t)hn;
    hk[nk++].id = (uint16_t)(id0 + i0);
    uint32_t before = words_hit;
    for(int i = i0; i < n; i++) {
        int s = words_score(one, i, q);
        /* V200PAPERS: a constant or an element for a sentence only when every word is its ("speed of light"; not "mass of the rod") */
        if(s >= MISS && wq.n > 2 - (id0 == CONST0) && (id0 == CONST0 || id0 == ELEM0)) s = 255;
        hsc[hn++] = (uint8_t)s;
    }
    if(id0 == ELEM0 || id0 == CONST0 || id0 == FILE0) words_hit = before;       /* (home_sci: not the maths' words) */
}
static int hid(int j)
{
    int k = 0;
    while(k + 1 < nk && j >= hk[k + 1].at) k++;
    return hk[k].id + (j - hk[k].at);
}
static __attribute__((noinline)) void home_scores(char const *q)
{
    words_split(q);
    q_alone = wq.n == 1;
    hn = nk = 0;
    home_add(hrow_score1, HROW0, 0, hs_nrows, 256, q);
    home_add(solve_score1, SOLVE0, 0, xs_shown(), XS_N, q);
    home_add(addin_score1, ADDIN0, 0, home_addins ? home_addins() : 0, 16, q);
    home_add(elem_score1, ELEM0, 1, hs_elements() + 1, 119, q);
    home_add(const_score1, CONST0, 0, HS_NCONST, HS_NCONST, q);
    home_add(file_score1, FILE0, 0, hs_files(), NHOMEFILES, q);
}
static int fill_whole, fill_part;           /* search_fill: rows with every word of the search, the first row that misses one (-1 none) */
static __attribute__((noinline)) int home_tail(char const *home_q, uint16_t *found, int n, bool whole)
{
    /* V110SEARCH: what HOME finds by a key word and Solve a Question's types: after every row
       Calculate lists for the same words, settings too (HISTOGRAM: its two notes, then Statistics; SCATTER: Correlation) */
    for(int m = 0; m < MISSES * MISS && !(whole && m); m += MISS) {
        if(fill_part < 0 && m == MISS) fill_whole = n;
        for(int s = m; s < m + 5; s++)
            for(int j = 0; j < hn; j++) if(hsc[j] == s && (hid(j) >= SOLVE0 || s - m >= KEY4)) found[n++] = (uint16_t)hid(j);
        if(fill_part < 0 && m && n > fill_whole) fill_part = found[fill_whole];
    }
    /* V110AUDITMATHS: a question's whole name typed (MOMENTS), only constants above it (magnetic moments): it first */
    int ql = (int)strlen(home_q);
    for(int j = 0; n && found[0] >= CONST0 && found[0] < FILE0 && j < n; j++) {
        uint16_t it = found[j];
        char const *l = it >= SOLVE0 && it < SOLVE0 + XS_N ? xq_solve_name(it - SOLVE0) : "";
        if((int)strlen(l) < ql || !same(l, home_q, ql) || (l[ql] && strcmp(l + ql, "s"))) continue;
        memmove(found + 1, found, (size_t)j * sizeof *found);
        found[0] = it;
        break;
    }
    /* then inside a word */
    for(int j = 0; j < hn; j++) if(hsc[j] != 255 && hsc[j] % MISS == 5 && (!whole || hsc[j] < MISS)) found[n++] = (uint16_t)hid(j);
    return n;
}

/* V110MATHS1: HOME's search and Solve a Question's: what a question's own words mean, where another row has the same
   words (every word of words in the search, none of not): that row first. at: a type of Solve a Question, or
   a row by its label (a screen here, HOME's, a setting) */
#define AT_HOME 0x100                       /* only HOME's search and Solve a Question's, not Calculate's */
static struct { char const *words, *not, *label; int16_t type; } const means[] = {
    /* Edexcel's own, before the rows both boards have */
    { "consecutive term", "", 0, XS_TERMS },
    { "image point", "", 0, XS_IMAGE },
    { "log terms", "", 0, XS_ELOGS },
    { "speed time graph", "velocity", 0, XS_STAGES },
    { "decelerates", "", 0, XS_STAGES },
    /* V110MATHS3: AQA 7357/3's own words */
    { "large data", "", 0, XS_P3LDS },
    { "normal distribution", "test hypothesis evidence sum total", 0, XS_NORMAL },
    { "region inequalities", "argand complex locus loci", "Inequalities Drawn", 0 },
    { "shade label", "argand complex locus loci area", "Inequalities Drawn", 0 },
    { "two way", "", 0, XS_P3TABLE },
    { "table probabilities", "discrete distribution variable binomial", 0, XS_P3TABLE },
    { "probability table", "discrete distribution variable binomial", 0, XS_P3TABLE },
    { "venn", "", 0, XS_P3VENN },
    { "venn", "", 0, XS_VENN },                 /* (Edexcel's) */
    { "venn", "", "\xe6\xc4 \xe6\xc3 ' |", 0 },
    { "same type", "", 0, XS_P3PICK },
    { "same colour", "", 0, XS_P3PICK },
    { "without replacement", "", 0, XS_P3PICK },
    { "put back", "", 0, XS_P3PICK },
    { "put back", "", "At least 1 =", 0 },
    { "diagram", "tree box scatter histogram force forces argand cumulative", 0, XS_P3VENN },
    { "diagram", "tree box scatter histogram force forces argand cumulative", 0, XS_VENN },
    { "outlier", "scatter correlation regression", 0, XS_P3DATA },
    { "summarised data", "", 0, XS_P3DATA },
    { "compare mean", "", 0, XS_P3DATA },
    { "sum x", "series term geometric arithmetic", 0, XS_P3DATA },
    { "convergent", "sequence", "Geometric Series", 0 },
    { "subsequent", "", "Geometric Series", 0 },
    { "previous", "correlation test hypothesis mean", "Geometric Series", 0 },
    { "suitable normal", "test", 0, XS_P3DATA },
    { "normal distribution model", "test hypothesis", 0, XS_NORMAL },
    { "probability weight", "", 0, XS_NORMAL },
    { "probability height", "", 0, XS_NORMAL },
    { "probability mass", "function", 0, XS_NORMAL },
    { "probability length", "", 0, XS_NORMAL },
    { "probability diameter", "", 0, XS_NORMAL },
    { "probability time", "first times", 0, XS_NORMAL },
    { "lifetime", "", 0, XS_NORMAL },
    { "proportion", "hypothesis test evidence sample directly inversely rate", 0, XS_NORMAL },
    { "standard deviation number", "", 0, XS_BDIST },
    { "random variable mean variance", "discrete table density continuous", 0, XS_BDIST },
    { "product moment", "regression residual hypothesis test", "Correlation r", 0 },
    { "removed", "", 0, XS_P3DATA },
    { "equation curve", "tangent normal parametric circle area stationary line sketch translated stretch cartesian", 0, XS_DE },
    { "radioactive", "", 0, XS_MODEL },
    { "temperature", "correlation normal standard hypothesis", 0, XS_P3MODEL },
    { "modelled equation", "distribution differential", 0, XS_P3MODEL },
    { "sine model", "", 0, XS_WAVE },           /* (Edexcel's) */
    { "cosine model", "", 0, XS_WAVE },
    { "model", "modelled formula equation temperature normal binomial distribution probability modelling assumption explain comment accurate realistic", 0, XS_MODEL },
    { "rectangle circle", "equation centre", 0, XS_OPT },
    { "circle", "unit sector arc segment theorem quadrant horizontal vertical", 0, XS_CIRCLE },
    { "chord", "sector arc gradient", 0, XS_CIRCLE },
    { "cuts axis", "area", 0, XS_CIRCLE },
    /* V110MATHS2: AQA 7357/2's own words */
    { "stationary point", "implicit parametric tangent normal", 0, XS_STAT },
    { "set values k", "", 0, XS_DISC },
    { "set values p", "probability", 0, XS_DISC },
    { "set values x", "", "solve()", 0 },
    { "differentiate", "equation rate implicit parametric principles integrate velocity vector acceleration induction", 0, XS_STAT },
    { "raphson", "", 0, XS_ROOT },
    { "cartesian equation", "polar complex vector plane line circle locus", 0, XS_PARAM },
    { "consecutive term", "", 0, XS_SEQ },
    { "consecutive odd", "sum series", 0, XS_PROOF },
    { "consecutive even", "sum series", 0, XS_PROOF },
    { "stretch direction", "", 0, XS_TRANS },
    { "factor theorem", "", 0, XS_FACTOR },
    { "largest angle", "", 0, XS_TRIANGLE },
    { "smallest angle", "", 0, XS_TRIANGLE },
    { "two strings", "", 0, XS_STRINGS },
    { "strings ceiling", "", 0, XS_STRINGS },
    { "hanging strings", "", 0, XS_STRINGS },
    { "strings lengths", "", 0, XS_STRINGS },
    { "log equation", "", 0, XS_LOGS },
    { "log rational", "", 0, XS_LOGS },
    { "log solve", "", 0, XS_LOGS },
    { "log show", "line graph gradient plot", 0, XS_LOGS },
    { "log given", "line graph gradient plot", 0, XS_LOGS },
    { "parallel path", "", 0, XS_SHAPE },
    { "collinear", "", 0, XS_SHAPE },
    { "quadrilateral", "", 0, XS_SHAPE },
    { "parallelogram", "", 0, XS_SHAPE },
    { "rhombus", "", 0, XS_SHAPE },
    { "last digit", "", 0, XS_PROOF },
    { "final digit", "", 0, XS_PROOF },
    { "realistic", "", 0, XS_ASSUME },
    { "percent each", "", 0, XS_MODEL },
    { "percent every", "", 0, XS_MODEL },
    { "percent year", "", 0, XS_MODEL },
    { "velocity vector", "integrate differentiate", 0, XS_VMOVE },
    { "acceleration vector", "integrate differentiate", 0, XS_VMOVE },
    { "speed vector", "integrate differentiate", 0, XS_VMOVE },
    { "position vector time", "integrate differentiate", 0, XS_VMOVE },
    { "position vector move", "", 0, XS_VMOVE },
    { "position vector particle", "", 0, XS_VMOVE },
    { "travels directly", "", 0, XS_VMOVE },
    { "factor show", "factorise", 0, XS_FACTOR },
    { "factor prove", "factorise", 0, XS_FACTOR },
    { "factor polynomial", "factorise", 0, XS_FACTOR },
    { "factor p x", "factorise", 0, XS_FACTOR },
    { "tangent parallel", "circle vector", 0, XS_TANGENT },
    { "tangent gradient", "circle curve parametric implicit", 0, XS_TANGENT },
    { "length tangent", "sector", 0, XS_CIRCLE },
    { "triangular prism", "", 0, XS_TRIANGLE },
    { "turning point", "", 0, XS_STAT },
    { "identity", "matrix matrices check", "Show That", 0 },
    { "contradiction", "", 0, XS_PROOF },
    { "prove odd", "", 0, XS_PROOF },
    { "prove even", "", 0, XS_PROOF },
    { "prove multiple", "", 0, XS_PROOF },
    { "integer", "largest random", 0, XS_PROOF },
    { "given integral", "", 0, XS_INTGIVEN },
    { "trailer", "", 0, XS_CONNECT },
    { "towing", "", 0, XS_CONNECT },
    { "towed", "", 0, XS_CONNECT },
    { "caravan", "", 0, XS_CONNECT },
    { "tension", "slope beam rod plank", 0, XS_CONNECT },
    { "pulley", "", 0, XS_CONNECT },
    { "velocity time t", "graph", 0, XS_VARACC },
    { "speed time t", "graph", 0, XS_VARACC },
    { "terms t", "sequence", 0, XS_VARACC },
    { "maximum speed", "ball projectile", 0, XS_VARACC },
    { "greatest speed", "ball projectile", 0, XS_VARACC },
    { "maximum velocity", "ball projectile", 0, XS_VARACC },
    { "maximum v", "volume", 0, XS_VARACC },
    { "acceleration displacement", "constant", 0, XS_VARACC },
    { "distance run", "", 0, XS_VARACC },
    { "two forces", "", 0, XS_FMA },
    { "three forces", "", 0, XS_FMA },
    { "forces act", "slope rough friction", 0, XS_FMA },
    { "driving force", "string trailer tow towing car", 0, XS_SLOPE },
    { "rough horizontal", "string pulley", 0, XS_SLOPE },
    { "modelling", "normal binomial", 0, XS_ASSUME },
    { "assumption", "normal binomial sample test distribution", 0, XS_ASSUME },
    { "criticise", "", 0, XS_ASSUME },
    { "refine", "", 0, XS_ASSUME },
    { "unreliable", "", 0, XS_ASSUME },
    { "mistake", "", 0, XS_ASSUME },
    { "explain", "sample test bias correlation random effect impulse collision collide sphere", 0, XS_ASSUME },
    { "comment", "sample test bias correlation random effect impulse collision collide sphere", 0, XS_ASSUME },
    { "rod string", "two hangs", 0, XS_MOMENTS },
    { "percentage increase", "", 0, XS_MODEL },
    { "percentage decrease", "", 0, XS_MODEL },
    { "increases each", "percent percentage", "Arithmetic Series", 0 },
    { "minimum number days", "", "Arithmetic Series", 0 },
    { "total distance", "particle velocity speed time metres train car journey graph", "Arithmetic Series", 0 },
    { "prove sequence", "", 0, XS_SEQ },
    { "sequence defined", "", 0, XS_SEQ },
    { "recurrence", "sequence defined", "Sequence Behaviour", 0 },
    { "limit sequence", "", 0, XS_SEQ },
    { "limiting value", "", 0, XS_SEQ },
    { "rectangles", "", "Trapezium Rule", 0 },
    { "r sin", "sine rule", 0, XS_RFORM },            /* (not "sine rule") */
    { "r cos", "cosine rule", 0, XS_RFORM },
    { "area normal axes", "", 0, XS_TANGENT },
    { "area tangent axes", "", 0, XS_TANGENT },
    { "enclosed normal", "", 0, XS_TANGENT },
    { "domain", "greatest least", 0, XS_FUNC },
    { "centre radius", "sector arc", 0, XS_CIRCLE },
    { "first principle", "", 0, XS_CHORD },
    { "gradient line", "tangent normal", "Lines and Points", 0 },
    { "iterative", "", 0, XS_ROOT },
    { "sum first", "", "Arithmetic Series", 0 },
    { "decimal place", "", "Display", 0 },
    { "real solution", "", 0, XS_DISC },
    { "real root", "", "Polynomial", 0 },
    { "equal root", "", 0, XS_DISC },
    { "repeated root", "", 0, XS_DISC },
    { "discriminant", "", 0, XS_DISC },
    { "limitation", "", 0, XS_MODEL },
    { "half life", "", 0, XS_MODEL },
    { "ascending power", "", 0, XS_BINOM },
    { "inflection", "", 0, XS_STAT },
    { "convex", "", 0, XS_STAT },
    { "concave", "", 0, XS_STAT },
    { "increasing", "sequence term rate", 0, XS_STAT },
    { "decreasing", "sequence term rate", 0, XS_STAT },
    { "area under", "", 0, XS_AREA },
    { "modulus equation", "vector vectors complex", "solve()", 0 },
    { "solve equation", "trig trigonometric interval simultaneous differential quadratic cubic sin cos tan theta degrees radians", "solve()", 0 },
    { "be equal", "", "solve()", 0 },
    { "largest", "integer", 0, XS_OPT },
    { "large", "", 0, XS_OPT },
    { "zero", "gradient derivative dy stationary", "solve()", 0 },
    { "tide", "", "solve()", 0 },
    { "tidal", "", "solve()", 0 },
    /* V200PAPERS: how AQA's questions say it, each in three papers or more (Calculate's search as it was) */
    { "dx", "dy terms", "integrate()", AT_HOME },
    { "xy", "", 0, XS_IMPLICIT | AT_HOME },
    { "sketch", "region gradient normal shade", "Graph&Table", AT_HOME },
    { "exact value sin", "", "trigexact()", AT_HOME },
    { "exact value cos", "", "trigexact()", AT_HOME },
    { "exact value tan", "", "trigexact()", AT_HOME },
    { "probability given that", "distribution distributed", 0, XS_COND | AT_HOME },
    { "coordinates curve gradient", "stationary turning normal line midpoint", "gradpt()", AT_HOME },
    { "point with gradient", "", "gradpt()", AT_HOME },
    { "tangent parallel", "vector axis", "gradpt()", AT_HOME },
    /* V110FMPURE: Further Maths, by words no A-level question has */
    { "polar", "form complex argument modulus", 0, XS_FPOLAR },
    { "argand", "form modulus", 0, XS_FLOCI },
    { "complex", "equation solve root roots argand locus loci moivre conjugate series", 0, XS_FZ },
    { "form bi", "", 0, XS_FZ },
    { "argument form", "", 0, XS_FZ },
    { "form complex", "", 0, XS_FZ },
    { "moivre", "series infinite", 0, XS_FDM },
    { "alpha beta", "", 0, XS_FROOTS },
    { "harmonic motion", "", 0, XS_FDE },
    { "three planes", "", 0, XS_FPLANES },
    { "commut", "", 0, XS_FMAT },
    { "unit square", "", 0, XS_FMAT },
    { "hyperbolic", "integral integrate integrating volume mean", 0, XS_FHYP },
    { "mean value", "distribution normal binomial sample", 0, XS_FINT },
    { "root mean square", "", 0, XS_FINT },
    { "coupled", "", 0, XS_FSYS },
    { "species", "", 0, XS_FSYS },
    { "equidistant", "argand complex", 0, XS_FVEC },
    { "vector product", "", 0, XS_FCROSS },
    { "cross product", "", 0, XS_FCROSS },
    /* V110FMMECH: Further mechanics */
    { "dimension", "3 three", 0, XS_MDIM },
    { "collision", "line centres oblique", 0, XS_MCOL },
    { "collide", "line centres oblique", 0, XS_MCOL },
    { "restitution", "line centres oblique wall floor plane rebound bounce", 0, XS_MCOL },
    { "line centres", "", 0, XS_MOBL },
    { "oblique", "", 0, XS_MOBL },
    { "rebound", "", 0, XS_MWALL },
    { "bounce", "slope plane inclined", 0, XS_MWALL },
    { "impulse", "sphere spheres collision wall floor", 0, XS_MIMP },
    { "driving force", "tow trailer", 0, XS_MPOW },
    { "engine", "tow trailer", 0, XS_MPOW },
    { "work energy", "pulley", 0, XS_MWE },
    { "work done", "string rope pulley", 0, XS_MWE },
    { "energy method", "pulley", 0, XS_MWE },
    { "ring threaded", "wire", 0, XS_MHC },
    { "platform", "", 0, XS_MSHM },
    { "kinetic energy", "collision sphere spheres vector", 0, XS_MWE },
    { "energy pulley", "", 0, XS_MBLK },
    { "work ramp", "", 0, XS_MBLK },
    { "work rope", "", 0, XS_MBLK },
    { "position vector parallel", "", 0, XS_MVEC },
    { "velocity parallel vector", "", 0, XS_MVEC },
    { "vector motion", "", 0, XS_MVEC },
    { "vector kinetic", "", 0, XS_MVEC },
    { "vector impulse", "", 0, XS_MIMP },
    { "variable force", "", 0, XS_MVF },
    { "resistance proportional", "", 0, XS_MVF },
    { "energy blocks", "", 0, XS_MBLK },
    { "conical", "", 0, XS_MHC },
    { "angular speed", "", 0, XS_MHC },
    { "horizontal circle", "", 0, XS_MHC },
    { "circular motion", "vertical", 0, XS_MHC },
    { "bowl", "vertical height leaves", 0, XS_MHC },
    { "vertical circle", "", 0, XS_MVC },
    { "complete circle", "", 0, XS_MVC },
    { "complete revolution", "", 0, XS_MVC },
    { "contact surface", "", 0, XS_MVC },
    { "slack", "elastic extension", 0, XS_MVC },
    { "solid revolution", "centre mass uniform", 0, XS_FINT },
    { "centre mass", "curve revolution region bounded", 0, XS_MCOMP },
    { "centre mass", "", 0, XS_MCOMC },     /* (second: the entry above goes over it) */
    { "centre mass curve", "", 0, XS_MCOMC },
    { "centre mass region", "", 0, XS_MCOMC },
    { "centre mass bounded", "", 0, XS_MCOMC },
    { "centre mass revolution", "", 0, XS_MCOMC },
    { "topple", "", 0, XS_MTOP },
    { "toppling", "", 0, XS_MTOP },
    { "triangle force", "", 0, XS_MPT },
    { "forces point", "moment moments", 0, XS_MPT },
    { "couple", "", 0, XS_MCPL },
    { "prism", "volume planes", 0, XS_MROD },
    { "trajectory", "inclined plane slope", 0, XS_MTRJ },
    { "bounds region", "", 0, XS_MTRJ },
    { "projected inclined", "", 0, XS_MIPL },
    { "projected plane", "", 0, XS_MIPL },
    { "projectile plane", "", 0, XS_MIPL },
    { "projectile slope", "", 0, XS_MIPL },
    { "elastic", "perfectly", 0, XS_MSPR },
    { "spring", "", 0, XS_MSPR },
    { "modulus elasticity", "", 0, XS_MSPR },
    { "hooke", "", 0, XS_MSPR },
    { "amplitude", "sin cos", 0, XS_MSHM },
    { "simple harmonic", "", 0, XS_MSHM },
    { "peg", "", 0, XS_MPEG },
    { "hinge", "", 0, XS_MPEG },
    { "smoothly hinged", "", 0, XS_MPEG },
    { "released same instant", "", 0, XS_MAIR },
    { "vertically above collide", "", 0, XS_MAIR },
    { "conical shell", "", 0, XS_MHC },
    { "stiffness", "dimension", 0, XS_MSPR },
    { "string breaks", "", 0, XS_MVC },
    { "tangential acceleration", "", 0, XS_MVC },
    { "tow rope tightens", "", 0, XS_MCOL },
    { "explain model", "", 0, XS_MSAY },
    { "explain impulse", "", 0, XS_MSAY },
    { "explain collision", "", 0, XS_MSAY },
    { "explain smooth", "", 0, XS_MSAY },
    { "explain sphere", "", 0, XS_MSAY },
    { "explain string", "", 0, XS_MSAY },
    { "improve", "", 0, XS_MSAY },
    { "assumption", "normal binomial sample", 0, XS_MSAY },
    { "inextensible", "pulley", 0, XS_MSAY },
    /* V110FMSTATS: Further statistics; and "successful", which found nothing: the binomial */
    { "successful", "first fifth fourth third second until", 0, XS_BDIST },
    { "first time", "people", 0, XS_FGEO },
    { "geometric distribution", "", 0, XS_FGEO },
    { "poisson", "goodness fit", 0, XS_FPOIS },
    { "confidence", "", 0, XS_FCI },
    { "wilcoxon", "", 0, XS_FMEAN },
    { "kolmogorov", "", 0, XS_FMEAN },
    { "normality", "", 0, XS_FMEAN },
    { "which test", "", 0, XS_FMEAN },
    { "normal probability plot", "", 0, XS_FMEAN },
    { "association", "rank spearman", 0, XS_FCHI },
    { "contingency", "", 0, XS_FCHI },
    { "goodness", "", 0, XS_FGOF },
    { "spearman", "", 0, XS_FSPEAR },
    { "rank", "wilcoxon", 0, XS_FSPEAR },
    { "summary statistic", "", 0, XS_FREG },
    { "residual", "", 0, XS_FREG },
    { "reliab", "", 0, XS_FEST },
    { "probability density", "frequency histogram", 0, XS_FPDF },
    { "density function", "frequency histogram", 0, XS_FPDF },
    { "cumulative distribution function", "", 0, XS_FPDF },
    { "uniform distribution", "", 0, XS_FUNIF },
    { "continuous uniform", "", 0, XS_FUNIF },
    { "central limit", "", 0, XS_FLIN },
    { "explain", "", 0, XS_FSAY },
    { "comment", "", 0, XS_FSAY },
    { "bias", "", 0, XS_FSAY },
    { "velocity", "graph vector vectors", 0, XS_SUVAT },     /* V110MATHS2: (not the graph's own form, unless the question says graph) */
};
/* V110FMPURE: the words that make a search a Further Maths one (each word of words in it, none of not) */
static struct { char const *words, *not; } const further_words[] = {
    { "complex", "" }, { "argand", "" }, { "conjugat", "" }, { "imaginary", "" }, { "modulus argument", "" }, { "locus", "" }, { "loci", "" },
    { "unity", "" }, { "hexagon", "" }, { "pentagon", "" }, { "octagon", "" }, { "polygon", "" }, { "rhombus", "" }, { "unit square", "" }, { "matri", "" }, { "determinant", "" }, { "singular", "" }, { "invariant", "" }, { "commut", "" },
    { "plane", "slope rough smooth inclined particle friction horizontal" }, { "planes", "" }, { "skew", "" }, { "shortest", "" },
    { "polar", "" }, { "pole", "" }, { "initial line", "" }, { "loop", "" }, { "induct", "" }, { "divisib", "" }, { "difference method", "" },
    { "telescop", "" }, { "maclaurin", "" }, { "beta", "" }, { "integrating", "" }, { "auxiliar", "" }, { "second order", "" }, { "damp", "" },
    { "harmonic motion", "" }, { "oscillat", "" }, { "coupled", "" }, { "species", "" }, { "equidistant", "" }, { "hyperbolic", "" }, { "cosh", "" }, { "sinh", "" }, { "tanh", "" },
    { "arsinh", "" }, { "arcosh", "" }, { "artanh", "" }, { "arcsin integ", "" }, { "arctan integ", "" }, { "improper", "" }, { "revolution", "" }, { "rms", "" },
    { "root mean", "" }, { "moivre", "" }, { "multiple angle", "" },
    /* V110FMMECH */
    { "dimension", "3 three" }, { "collision", "" }, { "collide", "" }, { "restitution", "" }, { "oblique", "" }, { "rebound", "" }, { "bounce", "" }, { "impulse", "" },
    { "power", "series expansion ascending index indices" }, { "engine", "tow trailer" }, { "work", "" }, { "energy", "" }, { "conical", "" }, { "angular", "" }, { "horizontal circle", "" }, { "vertical circle", "" }, { "circular", "" }, { "bowl", "" }, { "loses contact", "" },
    { "centre mass", "" }, { "centre gravity", "" }, { "topple", "" }, { "toppling", "" }, { "couple", "" }, { "lamina", "" }, { "prism", "volume" }, { "projected plane", "" },
    { "elastic", "" }, { "elasticity", "" }, { "spring", "" }, { "hooke", "" }, { "triangle forces", "" }, { "amplitude", "sin cos" }, { "simple harmonic", "" }, { "improve", "" }, { "assumption", "normal binomial sample" },
    { "poisson", "" }, { "confidence", "" }, { "wilcoxon", "" }, { "spearman", "" }, { "rank", "" }, { "association", "" }, { "contingency", "" }, { "goodness", "" },
    { "chi", "" }, { "uniform", "rod beam plank ladder lamina" }, { "density function", "" }, { "probability density", "" }, { "central limit", "" }, { "unbiased", "" },
    { "geometric distribution", "" }, { "first time", "" }, { "fifth time", "" }, { "kolmogorov", "" }, { "normality", "" }, { "probability plot", "" }, { "residual", "" }, { "summary statistic", "" },
    { "bias", "" }, { "explain", "" }, { "comment", "" }, { "reliab", "" }, { "simulat", "" }, { "which test", "" },
};
/* a word of q starts with w (solutions: solution; not by stems: "limit" is not "limitation") */
static bool q_word(char const *q, char const *w)
{
    size_t k = strlen(w);
    for(char const *p = q; *p; p++) if((p == q || p[-1] == ' ') && !strncmp(p, w, k)) return true;
    return false;
}
static int row_by_label(char const *l)
{
    int k = (int)strlen(l), h = l[k - 1] == ')' ? cat_help_by_name(l) : -1;
    if(h >= 0) return cat_help_item[h];
    for(int i = 0; i < NSCREENS; i++) if(!strncmp(screens[i].label, l, k)) return SCREEN0 + i;
    for(int i = 0; i < hs_nrows; i++) if(!strncmp(hs_rows[i].label, l, k) && !(hs_rows[i].flags & HSF_OVERRIDE)) return HROW0 + i;
    for(int i = 0; i < settings_search_count() && i < NSETROWS; i++) if(!strcmp(settings_search_label(i), l)) return SETROW0 + i;
    return -1;
}
static bool has_words(char const *q, char const *words, char const *not)
{
    char w[72];
    for(char const *p = words; next_word(&p, w); ) if(!q_word(q, w)) return false;
    for(char const *p = not; next_word(&p, w); ) if(q_word(q, w)) return false;
    return true;
}
#define FURTHER(it) ((it) >= SOLVE0 + XS_FZ && (it) <= SOLVE0 + XS_MSAY)
/* V110FMPURE: without such a word the Further types come after the first three A-level rows */
static void further_after(char const *q, uint16_t *found, int n)
{
    for(int k = 0; k < (int)(sizeof further_words / sizeof *further_words); k++) if(has_words(q, further_words[k].words, further_words[k].not)) {
        for(int j = 1; j < n && strchr(q, ' '); j++) if(FURTHER(found[j]) && words_score(solve_score1, found[j] - SOLVE0, q) < MISS) {
            uint16_t it = found[j];         /* a type with every word: before HOME's rows that have one ("invariant lines") */
            if(FURTHER(found[0])) break;
            memmove(found + 1, found, (size_t)j * sizeof *found);
            found[0] = it;
            break;
        }
        return;
    }
    for(int at = 0; at < 3 && at < n; at++) {
        int j = at;
        while(j < n && FURTHER(found[j])) j++;
        if(j == n) return;
        uint16_t it = found[j];
        memmove(found + at + 1, found + at, (size_t)(j - at) * sizeof *found);
        found[at] = it;
    }
}
static bool q_whole;                        /* the last search has a row with every word (search_fill) */
/* a word of q is w[0 .. k-1], or starts with it (4 letters or more: speed, speeds; not car, carry) */
static bool q_clue(char const *q, char const *w, int k)
{
    for(char const *p = q; *p; ) {
        while(*p == ' ') p++;
        int n = (int)strcspn(p, " ");
        if(n >= k && !strncmp(p, w, k) && (n == k || k >= 4)) return true;
        p += n;
    }
    return false;
}
/* the searches may put type t first: with Edexcel's board not the types that board has one of its own for (own_first) */
static bool may_lead(int t)
{
    return board()->edx ? t != XS_P3VENN && t != XS_P3TABLE && t != XS_P3LDS && t != XS_MPEG : t < XS_NAPPROX;
}
static int put_first(int it, uint16_t *found, int n)        /* row it moved, or added, to the top */
{
    int j = 0;
    while(j < n && found[j] != it) j++;
    if(j == n) n++;
    memmove(found + 1, found, (size_t)j * sizeof *found);
    found[0] = (uint16_t)it;
    return n;
}
static __attribute__((noinline)) int clues_first(char const *q, uint16_t *found, int n)
{
    int best[2] = { 0, 0 }, at[2] = { -1, -1 };
    if(n && found[0] >= CONST0 && found[0] < FILE0) return n;          /* a constant's whole name: "speed of light" */
    for(int c = 0; c < NCLUES; c++) {
        int v = 0, worth = 2;
        for(char const *p = clues[c].words; *p; ) {
            if(*p == ' ' || *p == '|') { if(*p++ == '|') worth = 1; continue; }
            int k = (int)strcspn(p, " |");
            if(q_clue(q, p, k)) v += worth;
            p += k;
        }
        if(v < 2) continue;
        if(v > best[0]) { best[1] = best[0]; at[1] = at[0]; best[0] = v; at[0] = c; }
        else if(v > best[1]) { best[1] = v; at[1] = c; }
    }
    for(int b = 1; b >= 0; b--) {
        if(at[b] < 0 || (!clues[at[b]].label && !may_lead(clues[at[b]].type))) continue;
        int it = clues[at[b]].label ? row_by_label(clues[at[b]].label) : SOLVE0 + xs_kept(clues[at[b]].type);
        if(it < 0) continue;
        n = put_first(it, found, n);
    }
    return n;
}
static int edx_rows;                        /* how many rows that table put first */
/* Edexcel's own words (homesearch.c EDX), over all the others */
static __attribute__((noinline)) int edx_first(char const *q, uint16_t *found, int n)
{
    uint8_t const *row = hs_edx_rows[0];
    words_split(q);                         /* wq: q's words, the fillers out */
    for(char const *p = hs_edx_words; *p; p += strcspn(p, "\n") + 1, row += 3) {
        bool ok = false;
        for(char const *e = p; !ok && *e != '\n'; e += strcspn(e, ";\n"), e += *e == ';') {
            bool alone = *e == '=', not = false;
            int words = 0, k;
            ok = true;
            for(char const *s = e + alone; ok && *s != '\n' && *s != ';'; s += k) {
                char w[32] = { 0 };
                k = (int)strcspn(s, " |;\n");
                memcpy(w, s, k);
                ok = (k > 1 ? q_word(q, w) : q_clue(q, w, k)) != not;
                words += !not;
                if(s[k] == ' ' || s[k] == '|') not |= s[k++] == '|';
            }
            ok = ok && (!alone || words == wq.n);
        }
        for(int r = 2; ok && r >= 0; r--) {
            int it = row[r] == HS_EDX_NONE ? -1 : row[r] < HS_EDX_LABEL ? SOLVE0 + xs_kept(row[r]) : row_by_label(hs_edx_label[row[r] - HS_EDX_LABEL]);
            if(it < 0) continue;
            bool had = false;                   /* (two of its lines may name one row) */
            for(int j = 0; j < edx_rows; j++) had |= found[j] == it;
            n = put_first(it, found, n);
            edx_rows += !had;
        }
    }
    return n;
}
/* The sciences (HOME's Science), sci.h: their forms by name and key words, from the words as typed (raw: AQA's science words are
   not the maths ones a misspelling is matched to), listed under everything else HOME finds. But a form with every word,
   side by side (WORK FUNCTION) or one of them in no maths row (BOYLE LAW), goes above the maths rows that miss one (fill_part: the first of those; 46 rows were above DE BROGLIE),
   never above what Edexcel's table puts first. The maths rows keep their own order.
   At least half of the words that name something must; a word of 5 letters or more nowhere there may be one letter out */
static char const *sci_name(int i, char const **keys)
{
    static char t[48];
    sci_subject_t const *sb = NULL;
    sci_row_t const *f = i < sci_count() ? sci_form(i, &sb) : NULL;
    if(!f) sb = sci_subject(i - sci_count());
    if(keys) { *keys = f ? f->keys : ""; return f ? f->name : sb->name; }
    snprintf(t, sizeof t, "%s  %s", f ? f->name : sb->name, f ? sb->name : "Science");
    return t;
}
static int sci_score1(int i, char const *q)
{
    char const *k, *l = sci_name(i, &k);
    return strlen(q) < 2 ? 255 : name_score(l, (int)strlen(l), k, q, false);
}
static bool one_out(char const *a, int n, char const *q)        /* one letter changed, missing, extra, or two swapped */
{
    int m = (int)strlen(q), i = 0;
    if(n < 5 || n - m > 1 || m - n > 1) return false;
    while(i < n && i < m && (a[i] | 32) == q[i]) i++;
    if(n == m) return i == n || same(a + i + 1, q + i + 1, n - i - 1) || (i + 1 < n && (a[i] | 32) == q[i + 1] && (a[i + 1] | 32) == q[i] && same(a + i + 2, q + i + 2, n - i - 2));
    return n > m ? same(a + i + 1, q + i, m - i) : same(a + i, q + i + 1, n - i);
}
static bool sci_near(char *w)                               /* w as the science word it nearly is */
{
    int n = sci_count();
    for(int i = 0; i < n; i++) {
        char const *k;
        sci_name(i, &k);
        while(*k) {
            int l = 0;
            while(k[l] && k[l] != ' ') l++;
            if(l < 31 && one_out(k, l, w)) { memcpy(w, k, l); w[l] = 0; return true; }
            k += l + (k[l] == ' ');
        }
    }
    return false;
}
/* among forms with the words equally well: the words side by side (ANGULAR MOMENTUM) before apart, then the form with
   them earlier in its key words (each form's main ones are first) */
#define APART 1024
static int sci_order(int i)
{
    char const *k, *l = sci_name(i, &k);
    int far = 0, side = APART;
    for(int pass = 0; pass < 2; pass++) {
        char const *s = pass ? k : l;
        for(int at = 0; s[at]; ) {
            int j = 0, p = at;
            for(; j < wq.n && s[p]; j++) {
                int e = p;
                while(s[e] && s[e] != ' ') e++;
                if(find_in(s + p, e - p, wq.w[j], true) < 2) break;
                p = e + (s[e] == ' ');
            }
            if(j == wq.n) { int v = pass ? 2 + at : at ? 20 : 0; if(v < side) side = v; break; }    /* (its first key words before a later word of a name) */
            while(s[at] && s[at] != ' ') at++;
            at += s[at] == ' ';
        }
    }
    if(side < APART) return side;
    for(int j = 0; j < wq.n; j++) {
        int at = 0;
        if(find_in(l, (int)strlen(l), wq.w[j], false) >= 2) continue;
        while(k[at]) {
            int e = at;
            while(k[e] && k[e] != ' ') e++;
            if(find_in(k + at, e - at, wq.w[j], true) >= 2) break;
            at = e + (k[e] == ' ');
        }
        if(at > far) far = at;
    }
    return APART + far;
}
static __attribute__((noinline)) int home_sci_found(char const *raw, uint16_t *found, int n)
{
    uint8_t sc[SCI_MAX + 4];
    uint16_t of[SCI_MAX + 4], pick[NSCI];
    char q[80] = "", w[72];
    int all = sci_count() + sci_subjects(), at = 0, low = 255;
    uint32_t maths = words_hit;
    if(!os_extras || !sci_subjects()) return n;
    if(all > SCI_MAX + 4) all = SCI_MAX + 4;
    for(char const *p = raw; next_word(&p, w); ) {
        bool known = strlen(w) < 5 || stop_word(w);
        for(int i = 0; i < all && !known; i++) known = sci_score1(i, w) != 255;
        if(!known) sci_near(w);
        add_word(q, sizeof q, w);
    }
    for(int i = 0; i < all; i++) {
        int s = words_score(sci_score1, i, q);
        sc[i] = (uint8_t)(s > 255 ? 255 : s);
        if(sc[i] < low) low = sc[i];
    }
    if(low == 255 || low / MISS * 2 > wq.n) return n;
    for(int i = 0; i < all; i++) of[i] = sc[i] / MISS == low / MISS ? (uint16_t)sci_order(i) : 0xffff;
    bool ours = maths != (1u << wq.n) - 1;                  /* a word that no maths row has, or the words together in a form */
    for(; at < NSCI; at++) {
        int b = 0;
        for(int i = 1; i < all; i++) if(of[i] < of[b]) b = i;
        if(of[b] == 0xffff) break;
        ours |= of[b] < APART;
        of[b] = 0xffff;
        pick[at] = (uint16_t)(SCI0 + (b < sci_count() ? b : SCISUB + b - sci_count()));
    }
    int to = n;
    if(low < MISS && ours && fill_part >= 0) {
        for(to = 0; to < n && found[to] != fill_part; ) to++;
        if(to < fill_whole) to = fill_whole + 1;            /* (that row was put first for what it means) */
        if(to < edx_rows) to = edx_rows;
        if(to > n) to = n;
    }
    if(to > 1 && !strcasecmp(q, "ph")) to = 1;              /* pH: not under the names that only have a "ph" in them */
    memmove(found + to + at, found + to, (size_t)(n - to) * sizeof *found);
    memcpy(found + to, pick, (size_t)at * sizeof *found);
    n += at;
#ifdef M2_HOST
    extern char *getenv(char const *);
    if(getenv("SIM_SEARCHLOG")) {
        fprintf(stderr, "SCIWHOLE %d %d\n", fill_part < 0 ? n - at : fill_whole, edx_rows);       /* the maths rows with every word, Edexcel's table's */
        fprintf(stderr, "SCIENCE@%d", to);
        for(int i = to; i < to + at; i++) { int f = found[i] - SCI0; fprintf(stderr, "|%s", sci_name(f >= SCISUB ? f - SCISUB + sci_count() : f, NULL)); }
        fputc('\n', stderr);
    }
#endif
    return n;
}
static int home_sci(char const *raw, uint16_t *found, int n)
{
    n = home_sci_found(raw, found, n);
    if(os_extras && !sci_named()) found[n++] = SCINONE;
    return n;
}

/* Edexcel's own Venn diagram and two-way table before the ones both boards have, when they have every word */
static void own_first(char const *q, uint16_t *found, int n)
{
    static uint8_t const own[][2] = { { XS_VENN, XS_P3VENN }, { XS_TABLE, XS_P3TABLE } };
    for(int k = 0; k < 2 && board()->edx; k++) {
        int a = 0, b = 0;
        while(a < n && found[a] != SOLVE0 + own[k][0]) a++;
        while(b < n && found[b] != SOLVE0 + own[k][1]) b++;
        if(b >= a || a == n || words_score(solve_score1, own[k][0], q) >= MISS) continue;
        memmove(found + b + 1, found + b, (size_t)(a - b) * sizeof *found);
        found[b] = (uint16_t)(SOLVE0 + own[k][0]);
    }
}
static int means_first(char const *q, uint16_t *found, int n, bool home)
{
    own_first(q, found, n);
    further_after(q, found, n);
    if(home && !q_whole && strchr(q, ' ')) n = clues_first(q, found, n);
    for(int m = (int)(sizeof means / sizeof *means) - 1; m >= 0; m--) {
        if(!means[m].label && !may_lead(means[m].type & ~AT_HOME)) continue;
        bool dx = !strcmp(means[m].words, "dx") && !strchr(q, ' ');      /* (dx alone: dy/dx first, the integral second) */
        int it = ((means[m].type & AT_HOME) && !home) || !has_words(q, means[m].words, means[m].not) ? -1 : means[m].label ? row_by_label(means[m].label) : SOLVE0 + xs_kept(means[m].type & ~AT_HOME);
        if(it < 0 || (!home && it >= HROW0 && it < SETROW0)) continue;       /* (Calculate's search has no rows of HOME's) */
        dx = dx && n > 1 && found[0] != it && found[1] != it;
        n = put_first(it, found + dx, n - dx) + dx;
    }
    if(!home || !strchr(q, ' ')) return n;
    /* V200PAPERS: a note that says where a screen is opens nothing: after the first row that does ("trig equation") */
    int at = 0;
#define NOTE(it) ((it) >= SCREEN0 && (it) < SCREEN0 + NSCREENS && screens[(it) - SCREEN0].kind == SC_SAY)
    while(at < n && (NOTE(found[at]) || (at && FURTHER(found[at])))) at++;
    /* and a type of Solve a Question whose whole name was typed comes before a command to type ("stationary points": not statpts()) */
    for(int t = 0; n && found[0] < CAT_ITEMS && t < xs_shown(); t++) {
        char const *l = xq_solve_name(t);
        if(strlen(l) != strlen(q) || !same(l, q, (int)strlen(q))) continue;
        for(at = 0; at < n && found[at] != SOLVE0 + t; ) at++;
    }
    return at < n ? put_first(found[at], found, n) : n;
}

/* The items that answer q, best first; equally good: CG100+'s commands, then All's lists in their order */
static int search_fill(char const *q, uint16_t *found)
{
    static uint8_t score[CAT_ITEMS];
    static int ss[SCREENS_ALL];                /* OPT1: each screen's score, worked out once (it was asked up to 90 times a screen) */
    int n = 0;
    words_hit = 0;
    screens_tables = board()->tables;       /* V110EDEXCEL */
    for(int k = 0; *q && k < NSCREENS; k++) ss[k] = screen_score(k, q);
    /* V110SEARCH: HOME's own rows, Solve a Question's types, add-ins, elements, constants, My files */
    bool home = catalog_home && *q && !catalog_fields;
    hn = 0;
    if(home) home_scores(q);
    for(int h = 0; h < NHIDE; h++) hide_on[h] = *q && query_has(q, hide[h].words) && !query_has(q, hide[h].keep);
    for(int i = 0; i < CAT_ITEMS; i++)
        score[i] = (i >= cat_letter[27] && i < CAT_ALG_FIRST) || !searchable(i) || hidden(i) ? 255 : *q ? search_score(i, q) : 0;
    for(unsigned t = 0; t < sizeof topic_first / sizeof *topic_first; t++)
        if(topic_word(q, topic_first[t].word))
            for(int i = CAT_ALG_FIRST; i < CAT_ITEMS; i++)
                if(searchable(i) && !strcmp(item_label(i), topic_first[t].item)) score[i] = 0;   /* NOV1FIX1: even when its keys need the whole word (NOV0FIX2) */
    for(unsigned t = 0; t < sizeof topic_all / sizeof *topic_all; t++) {
        bool all = true;
        for(char const *p = topic_all[t].words; *p && all; ) {
            char w[16];
            int k = 0;
            while(*p == ' ') p++;
            while(*p && *p != ' ' && k < 15) w[k++] = *p++;
            w[k] = 0;
            if(k && !topic_word(q, w)) all = false;
        }
        if(all)
            for(int i = CAT_ALG_FIRST; i < CAT_ITEMS; i++)
                if(searchable(i) && !strcmp(item_label(i), topic_all[t].item)) score[i] = 0;
    }
    /* V110SEARCH: HOME, the whole name of an app or of HOME's own row typed (SYSTEM, DISTRIBUTION, R FORM): it first */
    for(int r = 0; home && r < hs_nrows && r < 256; r++) {
        char const *l = hs_rows[r].label, *cut = strstr(l, "  ");
        size_t k = cut ? (size_t)(cut - l) : strlen(l);
        if(!(hs_rows[r].flags & HSF_OVERRIDE) && k == strlen(q) && same(l, q, (int)k)) { found[n++] = (uint16_t)(HROW0 + r); hsc[r] = 255; }
    }
    /* NOV3FIX3: "gradient of C" (AQA 7357/1 Jun21 Q14a, a parametric C): the letter names the curve, and nothing
       else (single letters match nothing): paramdiff() first, as NOV3FIX2 had it */
    for(int l = 0; *q && l < (int)(sizeof leads / sizeof *leads); l++)
        if(words_score(lead_one, l, q) == 0) {
            int h = cat_help_by_name(leads[l].label);
            if(h >= 0) { found[n++] = cat_help_item[h]; score[cat_help_item[h]] = 255; }
        }
    /* NOV4FIX2: "at least" / "at most" alone (not "at least one": leastn()) is an inequality: solve() first */
    if(*q && !catalog_fields && query_has(q, "at") && query_has(q, "least most")) {
        bool other = false;
        for(char const *p = q; *p; ) {
            while(*p == ' ') p++;
            int k = 0;
            char w[32];
            while(p[k] && p[k] != ' ') k++;
            if(!k) break;
            int m = k > 31 ? 31 : k;
            memcpy(w, p, m); w[m] = 0;
            p += k;
            if(!stop_word(w) && strcmp(w, "at") && strcmp(w, "least") && strcmp(w, "most")) other = true;
        }
        int h = other ? -1 : cat_help_by_name("solve()");
        if(h >= 0 && score[cat_help_item[h]] != 255 - 1) { found[n++] = cat_help_item[h]; score[cat_help_item[h]] = 255; }
    }
    /* NOV3FIX3: a screen or a lead that has every word of the query ("quotient rule": diff, "ninth term": the
       series, "area of the shaded region": Area) is what the words mean: the ones that miss a word are not listed */
    bool whole = n > 0;
    for(int k = 0; *q && !whole && k < NSCREENS; k++)
        if((!catalog_fields || screens[k].kind == SC_TYPE) && screens[k].kind != SC_SAY && screens[k].kind != SC_LEARN && ss[k] < MISS) whole = true;   /* (a "where it is" note is no tool) */
    for(int j = 0; !whole && j < hn; j++) if(hsc[j] < MISS && (hid(j) < ELEM0 || hid(j) >= SOLVE0)) whole = true;   /* V110SEARCH: HOME's rows, Solve's types */
    /* NOV3FIX3: "gradient of C" (AQA 7357/1 Jun21 Q14a, a parametric C): the letter names the curve, and nothing
       else (single letters match nothing): paramdiff() and the parametric tangent's note first, as NOV3FIX2 had them */
    int first_say = -1;
    if(*q && !catalog_fields && topic_word(q, "gradient")) {
        bool letter = false;
        for(char const *p = q; *p; p++)
            if(*p != ' ' && (p == q || p[-1] == ' ') && (!p[1] || p[1] == ' ') && *p != 'x' && *p != 'y' && *p != 'a') letter = true;
        for(int i = CAT_ALG_FIRST; letter && i < CAT_ITEMS; i++)
            if(searchable(i) && score[i] != 255 && !strcmp(item_label(i), "paramdiff()")) { found[n++] = (uint16_t)i; score[i] = 255; }
        for(int k = 0; letter && k < NSCREENS; k++)
            if(!strcmp(screens[k].label, "Tangent: parametric curve")) { found[n++] = (uint16_t)(SCREEN0 + k); first_say = k; }
    }
    /* NOV2FIX3: by how many of the query's words match (MISS steps), then as before within each */
    fill_part = -1;
    edx_rows = 0;
    for(int m = 0; m < MISSES * MISS; m += MISS) {
        if(m == MISS) fill_whole = n;
        else if(m > MISS && fill_part < 0 && n > fill_whole) fill_part = found[fill_whole];
        for(int s = m; s < m + SCORES && !(whole && m); s++) {
            /* PFIX4: screens that open here first; those that say where a screen is, after all of them */
            for(int k = 0; *q && k < NSCREENS; k++) if((!catalog_fields || screens[k].kind == SC_TYPE) && screens[k].kind != SC_SAY && screens[k].kind != SC_LEARN && s - m < 5 && ss[k] == s) found[n++] = (uint16_t)(SCREEN0 + k);
            for(int pass = 0; pass < 2; pass++)
                for(int i = pass ? 0 : CAT_ALG_FIRST; i < (pass ? CAT_ALG_FIRST : CAT_ITEMS); i++)
                    if(score[i] == s) found[n++] = (uint16_t)i;
            /* V110SEARCH: what HOME names (an app, an element, a constant) by its name: after Calculate's rows
               as good, so every row Calculate lists keeps its place (E: expand() first) */
            if(s - m < KEY4) for(int j = 0; j < hn; j++) if(hsc[j] == s && hid(j) < SOLVE0) found[n++] = (uint16_t)hid(j);
        }
        for(int s = m; s < m + SCORES; s++)         /* the ones that only say where: after every command (a word missed too) */
            for(int k = 0; *q && !catalog_fields && k < NSCREENS; k++) if(screens[k].kind == SC_SAY && k != first_say && ss[k] == s) found[n++] = (uint16_t)(SCREEN0 + k);
        /* V110LEARN: CATALOG > Formulae's rows after every command and "where it is" row of the level (they open, but
           no row found before them moves), never the cut to whole matches above. (EXACT alone is a question's word, an
           exact answer: it does not list Exact Values, so solve(), trigexact(), Binomial Distribution stay 1-2-3) */
        for(int s = m; s < m + SCORES; s++)
            for(int k = 0; *q && !catalog_fields && k < NSCREENS; k++) if(screens[k].kind == SC_LEARN && ss[k] == s) found[n++] = (uint16_t)(SCREEN0 + k);
    }
    for(int k = 0; *q && k < NSCREENS; k++)  /* q only inside a word (TANGENT in cotangent): last */
        if((!catalog_fields || screens[k].kind == SC_TYPE) && screens[k].kind != SC_SAY && ss[k] % MISS == 5 && (!whole || ss[k] < MISS)) found[n++] = (uint16_t)(SCREEN0 + k);
    /* SET2: every setting by its name, after everything above (so no tool moves for it), and only
       one that has every word of the query ("dark theme": Theme; "decimal places": Display) */
    int ns = *q && !catalog_fields ? settings_search_count() : 0;
    if(ns > NSETROWS) ns = NSETROWS;
    /* V110GEOM: then Geometry's own settings: every word one of a row's words, GEOMETRY one of them
       (one words_score call: a second one un-inlines it, OPT1's cost) */
    int g0 = set_geo0 = ns ? settings_search_geo0() : 0x7fff, n0 = ns < g0 ? ns : g0;
    int geo = ns > g0 && (query_has(q, "geometry") || query_has(q, "conic") || query_has(q, "dyna")
        || (query_has(q, "3d dimensional") && strchr(q, ' ') && !strstr(q, "three")) || query_has(q, "financial") || query_has(q, "payment") || query_has(q, "paid"));     /* (V110CONIC: and Conic Graphs', CONIC typed; Dyna Graph's; V110FIN: Financial's; V110G3D: 3D Graph's) */
    for(int p = 0; p <= geo; p++)
        for(int s = 0; s < MISS && ns; s++)
            for(int i = p ? g0 : 0; i < (p ? ns : n0); i++) if(words_score(set_score1, i, q) == s) found[n++] = (uint16_t)(SETROW0 + i);
    /* V110FIXES: a setting's own name typed, or its start to the second word ("power mode", "error rea"): it
       was under every tool with one of the words. First now */
    if(ns && q[0] && strchr(q, ' ') && strlen(q) >= 7)
        for(int j = n - 1; j > 0 && found[j] >= SETROW0 && found[j] < SCREEN0; j--) {
            char const *l = settings_search_label(found[j] - SETROW0);
            int k = (int)strlen(q);
            if((int)strlen(l) < k || !same(l, q, k)) continue;
            uint16_t it = found[j];
            memmove(found + 1, found, (size_t)j * sizeof *found);
            found[0] = it;
            break;
        }
    if(home) n = home_tail(q, found, n, whole);
    q_whole = whole;
    /* a formula page with every word ("unit circle") is no tool, but it is what was asked for */
    for(int k = 0; *q && !q_whole && k < NSCREENS; k++) if(screens[k].kind == SC_LEARN && ss[k] < MISS) q_whole = true;
    if(*q && !catalog_fields) n = means_first(q, found, n, home);
    if(home && board()->edx) n = edx_first(q, found, n);
    /* V110FMPURE: in a form's field |z| is Abs(, not a vector's magnitude */
    for(int j = 0; catalog_fields && !strncmp(q, "modu", 4) && j < n; j++) if(found[j] < CAT_ITEMS && item_label(found[j]) && !strncmp(item_label(found[j]), "Abs", 3)) {
        uint16_t ab = found[j]; memmove(found + 1, found, (size_t)j * sizeof *found); found[0] = ab; break;
    }
    return n;
}

/* SRCH2: "Search:" and a line to type on; the letters sit just above it, not touching it
   (capitals and digits end 13 rows down, Q 14: the line is at 16) */
#define SLINE_X1 338
static void search_line(char const *q, bool cursor)
{
    char t[128], pre[40];
    int k = snprintf(pre, sizeof pre - 1, "%s", TR("Search: "));        /* V200LANG: (the OS pads some of its own with spaces) */
    if(k > (int)sizeof pre - 2) k = sizeof pre - 2;
    while(k && pre[k - 1] == ' ') k--;
    pre[k] = 0;
    int x0 = 44 + os_text_raw_width(OSF_MENU, pre) + 4;
    strcpy(pre + k++, " ");
    snprintf(t, sizeof t, "%s%s", pre, q);          /* one text: the query starts on the line */
    /* NOV0FIX2: a long query scrolls: its end stays in view, the front replaced by dots */
    for(char const *s = q; *s && os_text_raw_width(OSF_MENU, t) > SLINE_X1 - 44 - 6; ) snprintf(t, sizeof t, "%s" DOTS "%s", pre, ++s);
    bool maths = false;                     /* V110SEARCH: ALPHA's keys typed maths (x²+y²): its letters as typed */
    for(char const *p = q; *p; p++) if((unsigned char)*p >= 0x80 || (*p >= '0' && *p <= '9') || strchr("+-^().,", *p)) maths = true;
    for(char *p = t + k; *p && !maths; p++) if(*p >= 'a' && *p <= 'z') *p -= 32;     /* as the keys print the letters */
    int x = os_text_raw(OS_X + 44, OS_Y + 45, OSF_MENU, OS_BLACK, t) - OS_X;
    for(int i = x0; i <= SLINE_X1; i++) px(i, 45 + 16, OS_BLACK);
    if(cursor) for(int r = 0; r < 14; r++) { px(x + 1, 45 + r, OS_BLACK); px(x + 2, 45 + r, OS_BLACK); }
}
static bool solve_pick;                     /* V1SOLVE: catalog_solve_pick's list is drawn */
/* V200LANG: a row of a search ("Name  Where") in the language on show: each a whole text; what the user named, and a
   command's own name, as they are */
static char const *lang_row(int item, char const *t)
{
    static char o[160];
    if(!lang_cur) return t;
    char a[96];
    char const *gap = strstr(t, "  "), *r;
    while(gap && gap[2] == ' ') gap++;      /* ("Mat " and its name) */
    size_t n = gap ? (size_t)(gap - t) : strlen(t), k = n;
    bool cmd = item < HROW0, own = item >= FILE0 && item < ADDIN0 + 16;
    if(n >= sizeof a) return t;
    if(item >= ELEM0 && item < ELEM0 + 119) { char const *b = strstr(t, " ("); if(b && b < t + n) k = (size_t)(b - t); }
    memcpy(a, t, k); a[k] = 0;
    lang_page = cmd ? LANG_CATALOG : item >= SETROW0 && item < SCREEN0 ? LANG_SETTINGS : LANG_APP;
    r = own || (cmd && gap) ? a : lang_find(a);
    int at = snprintf(o, sizeof o, LANG_RAW("%s"), r);
    if(at + (n - k) > 150) { lang_page = LANG_APP; return t; }
    memcpy(o + at, t + k, n - k);
    o[at += (int)(n - k)] = 0;
    if(!cmd) lang_page = LANG_APP;
    if(gap) snprintf(o + at, sizeof o - at, "  %s", lang_find(gap + 2));
    lang_page = LANG_APP;
    return o;
}
static int row_width(int item, char const *t) { return os_text_width(OSF_MENU, lang_row(item, t)); }
/* V110SEARCH: a row of HOME's own: "Name  Where", its name alone when that is too wide for room */
static void home_label(int item, char *t, int size, int room)
{
    char const *s = "", *where = "Constants";
    int e = item - ELEM0;
    if(item == SCINONE) snprintf(t, size, "Science: not enough memory");
    else if(item >= SCI0 && item < HROW0) snprintf(t, size, "%s", sci_name(item >= SCI0 + SCISUB ? item - SCI0 - SCISUB + sci_count() : item - SCI0, NULL));
    else if(e >= 0 && e < 119) snprintf(t, size, "%s (%s, %d)  Periodic Table", hs_elem_name(e), hs_elem_sym(e), e);
    else {
        if(item >= CONST0 && item < CONST0 + HS_NCONST) s = hs_const_name(item - CONST0);
        else if(item >= FILE0 && item < FILE0 + NHOMEFILES) { s = hs_file_title(item - FILE0); where = "My files"; }
        else if(item >= ADDIN0 && item < ADDIN0 + 16) { s = home_addin_name ? home_addin_name(item - ADDIN0) : ""; where = "Add-in"; }
        else { s = hs_rows[item - HROW0].label; where = NULL; }        /* (already "Name  Where") */
        snprintf(t, size, where ? "%s  %s" : "%s", s, where);
    }
    char *cut = strstr(t, "  ");
    if(cut && 44 + row_width(item, t) > room) *cut = 0;
}
static int home_mod;                        /* V110SEARCH: the indicator in HOME's status bar: 0 none, 1 SHIFT, 2 ALPHA */
static bool draw_home;                      /* V110SEARCH: the list drawn is HOME's */
static int symbol_list;
static char const *symbol_text[];
static void draw_search(char const *q, uint16_t const *found, int n, int sel, int top)
{
    if(cat_under || OS_SLOW) {
        if(catalog_behind) catalog_behind();
        else os_clear();
        popup_dim();
    }
    cat_under = false;
    if(home_mod) {                          /* V110SEARCH: SHIFT or ALPHA pressed in HOME's search (the OS's pictures) */
        extern bopti_image_t img_mod_shift, img_mod_alpha;
        dsubimage(FR_X + 16, FR_Y, home_mod == 1 ? &img_mod_shift : &img_mod_alpha, 0, 0, 23, 23, DIMAGE_NONE);
    }
    panel();
    char t[96];
    if(!solve_pick) search_line(q, true);
    else {
    char const *pre = "Question: ";    /* V1SOLVE */
    char lp[40];
    if(lang_cur) {                          /* V200LANG: (the OS pads some of its own with spaces) */
        int k = snprintf(lp, sizeof lp - 1, "%s", TR(pre));
        if(k > (int)sizeof lp - 2) k = sizeof lp - 2;
        while(k && lp[k - 1] == ' ') k--;
        strcpy(lp + k, " ");
        pre = lp;
    }
    snprintf(t, sizeof t, "%s%s", pre, *q ? q : TR("type its words"));
    /* NOV0FIX2: a long query scrolls: its end stays in view, the front replaced by dots */
    for(char const *s = q; *s && os_text_raw_width(OSF_MENU, t) > 290; ) snprintf(t, sizeof t, "%s" DOTS "%s", pre, ++s);
    bool maths = false;                     /* V110SEARCH: ALPHA's keys typed maths: its letters as typed */
    for(char const *p = q; *p; p++) if((unsigned char)*p >= 0x80 || (*p >= '0' && *p <= '9') || strchr("+-^().,", *p)) maths = true;
    if(*q && !maths) for(char *p = t + strlen(pre); *p; p++) if(*p >= 'a' && *p <= 'z') *p -= 32;      /* as the keys print the letters */
    int x = os_text_raw(OS_X + 191 - os_text_raw_width(OSF_MENU, t) / 2, OS_Y + 45, OSF_MENU, OS_BLACK, t) - OS_X;
    if(*q) for(int r = 0; r < 18; r++) { px(x + 1, 45 + r, OS_BLACK); px(x + 2, 45 + r, OS_BLACK); }
    }
    if(!n) put_text(TEXT_X, ITEM0, OS_BLACK, "No Match");
    popup_scrolls = n > POP_ROWS;       /* V101FIX */
    for(int k = 0; k < POP_ROWS && top + k < n; k++) {
        int i = top + k, y = ITEM0 + PITCH * k, item = found[i], open;
        bool lit = i == sel;
        if(lit) popup_row(y, true, false, false);
        else if(i + 1 != sel && k < POP_ROWS - 1) popup_row(y, false, true, false);
        if(k == 0 && !lit) popup_row(y - PITCH, false, true, false);
        if(i < symbol_list && !solve_pick) snprintf(t, sizeof t, "%s", symbol_text[i]);
        else if(item >= SCREEN0) snprintf(t, sizeof t, "%s", screens[item - SCREEN0].label);     /* PFIX4 */
        else if(solve_pick && item >= SOLVE0 && item < SOLVE0 + XS_N) snprintf(t, sizeof t, "%s", xq_solve_name(item - SOLVE0));    /* V1SOLVE */
        else if(item >= SOLVE0 && item < SOLVE0 + XS_N) {
            /* V1SOLVE2: a type of Solve a Question, where nothing else matched */
            snprintf(t, sizeof t, "%s  Solve a Question", xq_solve_name(item - SOLVE0));
            /* V110SEARCH: too wide, in HOME's list: "Question", as its HOME cell is named, so it never reads as another row */
            if(draw_home && 44 + row_width(item, t) > (n > POP_ROWS ? 340 : 344)) snprintf(t, sizeof t, "%s  Question", xq_solve_name(item - SOLVE0));
            if(44 + row_width(item, t) > (n > POP_ROWS ? 340 : 344)) snprintf(t, sizeof t, "%s", xq_solve_name(item - SOLVE0));
        }
        else if(item >= SCI0 && item < SOLVE0) home_label(item, t, sizeof t, n > POP_ROWS ? 340 : 344);    /* V110SEARCH */
        else if(item >= SETROW0) {
            /* SET2: a setting and where it is ("Theme  System > CG100+"); its name alone when that is too wide */
            snprintf(t, sizeof t, "%s  %s", settings_search_label(item - SETROW0), settings_search_where(item - SETROW0));
            if(44 + row_width(item, t) > (n > POP_ROWS ? 340 : 344)) snprintf(t, sizeof t, "%s", settings_search_label(item - SETROW0));
        }
        else {
        int len = typed_len(item, &open);
        char const *name = item_name(item);
        if(len > 40) len = 40;
        memcpy(t, item_label(item), len);
        snprintf(t + len, sizeof t - len, "%s%s", name ? "  " : "", name ? name : "");
        /* NOV0FIX2: a row too wide to show in full shows its name alone (Casio's own row name) */
        if(name && 44 + row_width(item, t) > (n > POP_ROWS ? 340 : 344)) snprintf(t, sizeof t, "%s", name);
        }
        label(44, y, lit ? OS_WHITE : OS_BLACK, lang_row(item, t), n > POP_ROWS ? 340 : 344);
    }
    popup_scrolls = false;
    if(n > POP_ROWS) {
        int y0 = 68 + 126 * top / n, y1 = 68 + 126 * (top + POP_ROWS) / n - 1;
        if(y1 < y0 + 2) y1 = y0 + 2;
        for(int y = y0; y <= y1; y++) px(350, y, OS_BLACK);
        for(int y = y0 + 1; y < y1; y++) { px(349, y, OS_BLACK); px(351, y, OS_BLACK); }
    }
    dupdate();
}

static int solve_exact1(int t, char const *q);
/* V110SEARCH: HOME's search, ALPHA's keys (the OS's text fields): the letters first (A-LOCK); ALPHA, then
   the keys type what is printed on them (digits, x, the operators: an element's number, x²+y²); ALPHA there
   types one letter; SHIFT ALPHA the letters again */
static char const *home_key_text(int k)
{
    static uint8_t const key[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_DOT, K_PLUS, K_MINUS, K_MUL,
                                   K_DIV, K_POW, K_SQUARE, K_XTT, K_LPAR, K_RPAR, K_COMMA };
    static char const text[][3] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "+", "-", "\xa9",
                                    "\xb9", "^", "\xe5\xc2", "\x90", "(", ")", "," };
    for(unsigned i = 0; i < sizeof key; i++) if(k == key[i]) return text[i];
    return NULL;
}
static bool lead_byte(unsigned char c) { return c == 0x7f || c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0xf7 || c == 0xf9; }

/* PFIX4: a screen or a hint picked: true for HOME; *typed: what it gave is in Calculate's line
   (V110SEARCH: shared by HOME's search, where Calculate then opens) */
static bool calc_form(int a, int b, cursor_t *c, bool *typed)
{
    expr_t *p = NULL;
    bool home = xq_calc_form(a, b, &p);
    if(p) { m2_insert_expr(c, p); m2_free(p); *typed = true; }
    return home;
}
static bool screen_open(cat_screen_t const *sc, cursor_t *c, bool *typed)
{
    *typed = false;
    switch(sc->kind) {
    case SC_TYPE: m2_insert_string(c, sc->l2); *typed = true; return false;      /* NOV0FIX1: cosec( */
    case SC_FORM: return x_formula_form(sc->a);
    case SC_CALC: return calc_form(sc->a, sc->b, c, typed);
    case SC_EQN: return xq_num_form(sc->a);                     /* NOV0FIX2 */
    case SC_APP: recur_run(); return true;
    case SC_LINES: return xq_lines_form();                      /* NOV2FIX3 */
    case SC_TRIG: return xq_trig_form();                        /* NOV3FIX1 */
    case SC_AREA: return xq_area_form();                        /* NOV3FIX3 */
    case SC_SOLVE: return xq_solve(catalog_behind);             /* V1SOLVE */
    case SC_TOUR: return onb_run();                             /* V1ONB */
    case SC_LEARN: return sc->a ? learn_open(sc->a - 1) : learn_run();     /* V110LEARN */
    }
    popup_message3(sc->label, sc->l2, sc->l3, catalog_behind);
    return false;
}

/* V110SEARCH: a row picked in HOME's search, opened: HS_BACK (the list again), HS_HOME, HS_QUIT, or 3: a
   command typed in Calculate's line (Calculate opens, as before) */
#define HOME_TYPED 3
static int home_pick(int picked, cursor_t *c)
{
    void (*behind)(void) = catalog_behind;
    bool home, typed = false;
    if(picked == SCINONE) return home_open_app(11);
    if(picked >= SCI0 && picked < HROW0) home = picked >= SCI0 + SCISUB ? sci_run(picked - SCI0 - SCISUB) : sci_open(picked - SCI0);
    else if(picked >= SOLVE0 && picked < SOLVE0 + XS_N) home = xq_solve_only(picked - SOLVE0);
    else if(picked >= SETROW0 && picked < SCREEN0) home = settings_search_open(picked - SETROW0, behind);
    else if(picked >= ELEM0 && picked < ELEM0 + 119) return hs_open_elem(picked - ELEM0);
    else if(picked >= CONST0 && picked < CONST0 + HS_NCONST) return hs_open_const(picked - CONST0);
    else if(picked >= FILE0 && picked < FILE0 + NHOMEFILES) return hs_open_file(picked - FILE0);
    else if(picked >= ADDIN0 && picked < ADDIN0 + 16) { catalog_home_exit = HOME_ADDIN_PICK + (picked - ADDIN0); return HS_HOME; }
    else if(picked >= HROW0 && picked < SOLVE0) {
        hs_row_t const *h = &hs_rows[picked - HROW0];
        if(h->kind != HS_CALCF) return hs_open(picked - HROW0, behind);
        home = calc_form(h->a, h->b, c, &typed);   /* Calculate's TOOLS form: an answer OK'd goes in Calculate's line */
    }
    else if(picked >= SCREEN0) {
        cat_screen_t const *sc = &screens[picked - SCREEN0];
        int ov = hs_override(sc->label);
        if(ov >= 0) { hs_card_set(sc->label, sc->l2, sc->l3); return hs_open(ov, behind); }
        if(sc->kind == SC_APP) return home_open_app(6);
        home = screen_open(sc, c, &typed);
    }
    else {
        hist_use(picked);
        insert_item(c, picked);
        return HOME_TYPED;
    }
    return home ? HS_HOME : typed ? HOME_TYPED : HS_BACK;
}

static char search_seed[8];             /* SRCH2: the letters typed in Catalog > All before the search opened */
static uint16_t found[CAT_ITEMS + SCREENS_ALL + NSETROWS + HOME_FOUND + XS_N + NSCI + 1];     /* (HOME's search and Solve a Question's list share it) */
/* V110MATHS1: nothing typed: the symbols questions print, each as printed with its name (a sum sign, |x|, > say
   nothing a search could be typed for); picked, the row's item is put in as from the Catalog */
static struct { char const *item, *text; } const symbols[] = {
    { "\xe5\x51(,", "\xe5\x51  sum" }, { "Abs(", "|\x90|  modulus" }, { ">", ">  greater than" }, { "<", "<  less than" },
    { "\x12", "\x12  greater than or equal" }, { "\x10", "\x10  less than or equal" },
    { "inverse(", "f\xe5\xca(\x90)  inverse function" }, { "\xe6\xbb(", "\xe6\xbb  integral" }, { "diff(", "dy/dx  derivative" },
};
static int symbol_list;                     /* how many of them lead the list drawn (found[] in their order) */
static char const *symbol_text[sizeof symbols / sizeof *symbols];
static int symbols_fill(int all)              /* before the all rows that were there: every command, to look through */
{
    int n = 0;
    int const max = sizeof symbols / sizeof *symbols;
    memmove(found + max, found, (size_t)all * sizeof *found);
    for(unsigned s = 0; s < sizeof symbols / sizeof *symbols; s++) {
        size_t k = strlen(symbols[s].item);
        for(int i = 0; i < CAT_ITEMS; i++) {
            char const *l = item_label(i);
            if(!searchable(i) || strncmp(l, symbols[s].item, k) || (k == 1 && l[1])) continue;
            symbol_text[n] = symbols[s].text;
            found[n++] = (uint16_t)i;
            break;
        }
    }
    memmove(found + n, found + max, (size_t)all * sizeof *found);
    symbol_list = n;
    return n + all;
}
bool catalog_solve_home;                    /* V110MATHS1: Solve a Question is open over HOME: its search lists HOME's rows too */
static char pre_q[72];                      /* one of them picked there: HOME's search opens it, its words typed */
static int pre_item = -1;
bool catalog_search(cursor_t *c)
{
    LATE(catalog);
    char q[72] = "", qs[160];
    snprintf(q, sizeof q, "%s", search_seed);
    search_seed[0] = 0;
    int nq = (int)strlen(q), n = 0, sel = 0, top = 0, picked = -1;
    bool fresh = true, capped = false;      /* NOV4FIX1: 64 letters; a word cut by the cap is not searched */
    int amode = 0;                          /* V110SEARCH (HOME): 0 letters, 1 the keys' own, 2 one letter */
    int keep = -1, keep_top = 0;            /* V110SEARCH: the row lit when the list is filled again after BACK */
    bool shift = false, own = os_mod_own, home = catalog_home && !catalog_fields;
    catalog_home = false;                   /* (a search opened from a screen this one opened is Calculate's) */
    hist_load();
    cat_under = true;
    key_wait_release();
    if(home) { os_mod_own = true; home_mod = 0; catalog_home_exit = -1; }
    bool draw_was = draw_home;
again:
    draw_home = home;
    picked = -1;
    if(home && pre_item >= 0) {
        strcpy(q, pre_q);
        nq = (int)strlen(q);
        picked = pre_item;
        pre_item = -1;
    }
    while(picked < 0) {
        if(fresh) {
            snprintf(qs, sizeof qs, "%s", q);
            if(capped && strchr(qs, ' ')) *strrchr(qs, ' ') = 0;
            if(home && *qs) { char raw[72]; snprintf(raw, sizeof raw, "%s", qs); home_query(raw, qs, sizeof qs); }   /* V110SEARCH */
            catalog_home = home;
            symbol_list = 0;
            n = search_fill(qs, found);
            if(os_extras && !*qs) n = symbols_fill(n);
            sel = top = 0; fresh = false;
            catalog_home = false;
#ifdef M2_HOST
            {   /* OPT1: SIM_SEARCHLOG=1: the whole list found, on stderr (tests/opt1test.py compares it with main's) */
                extern char *getenv(char const *);
                if(getenv("SIM_SEARCHLOG")) {
                    fprintf(stderr, "SEARCH %s|%d:", qs, catalog_fields);
                    for(int i = 0; i < n; i++) fprintf(stderr, " %u", found[i]);
                    fprintf(stderr, "\n");
                }
            }
#endif
            /* V1SOLVE2: words that name nothing here but a type of Solve a Question (PULLEY, SECTOR, PROJECTILE:
               No Match before) list that type, every word of the search found in its words; a search that
               finds anything else is as before */
            if(!n && strlen(qs) >= 3)
                for(int s = 0; s < MISS; s++)
                    for(int t = 0; t < xs_shown(); t++) if(words_score(solve_exact1, t, qs) == s) found[n++] = (uint16_t)(SOLVE0 + t);
            if(home && *q) n = home_sci(q, found, n);
            if(keep >= 0) { sel = keep < n ? keep : n ? n - 1 : 0; top = keep_top; keep = -1; }    /* V110SEARCH: BACK to HOME's list */
        }
        if(sel < top) top = sel;
        if(sel >= top + POP_ROWS) top = sel - POP_ROWS + 1;
        int mod = home ? shift ? 1 : amode == 2 ? 2 : 0 : 0;
        if(mod != home_mod) { home_mod = mod; cat_under = true; }
        draw_search(q, found, n, sel, top);
        int k = key_wait(), l = letter_of(k);
        if(home) {                          /* V110SEARCH: SHIFT and ALPHA, as the OS's text fields have them */
            if(k == K_SHIFT) { shift = !shift; continue; }
            if(k == K_ALPHA) { amode = shift ? 0 : amode == 1 ? 2 : 1; shift = false; continue; }
            shift = false;
            char const *kt = amode == 1 ? home_key_text(k) : NULL;
            if(amode == 1) l = -1;
            if(kt) {
                int kl = (int)strlen(kt);
                if(nq + kl <= 64) { memcpy(q + nq, kt, kl + 1); nq += kl; fresh = true; }
                continue;
            }
            if(amode == 2 && (l >= 0 || k == K_DOT)) amode = 1;
        }
        if(k == K_AC || k == K_BACK || k == K_CATALOG || k == K_HOME) break;     /* V110MERGE: HOME too (V110DAILY: HOME from any screen) */
        if(k == K_DEL) { if(nq) { nq -= nq >= 2 && lead_byte((unsigned char)q[nq - 2]) ? 2 : 1; q[nq] = 0; fresh = true; capped = false; } }
        else if(k == K_UP) { if(n) sel = (sel + n - 1) % n; }
        else if(k == K_DOWN) { if(n) sel = (sel + 1) % n; }
        else if(k == K_PGDOWN) { sel += POP_ROWS; if(sel >= n) sel = n ? n - 1 : 0; }
        else if(k == K_PGUP) { sel -= POP_ROWS; if(sel < 0) sel = 0; }
        else if(k == K_OK || k == K_EXE) { if(n) picked = found[sel]; }
        else if(l >= 0 && nq < 64) { q[nq++] = (char)('a' + l); q[nq] = 0; fresh = true; }
        else if(l >= 0 && !capped) { capped = true; fresh = true; }
        else if(k == K_DOT && nq && nq < 64 && q[nq - 1] != ' ') { q[nq++] = ' '; q[nq] = 0; fresh = true; }   /* NOV0FIX2: a space */
    }
    key_wait_release();
    draw_home = draw_was;
    catalog_go_home = false;
    catalog_area_pick = picked >= 0 && nq >= 3 && !strncmp(q, "area", nq < 4 ? (size_t)nq : 4);
    if(home) {
        /* V110SEARCH: what was picked opens over HOME; BACK comes back to this list as it was, HOME goes HOME */
        os_mod_own = own;
        home_mod = 0;
        int r = picked < 0 ? HS_HOME : home_pick(picked, c);
        bool calc = r == HOME_TYPED;        /* a command typed in Calculate's line: Calculate opens here too */
        if(calc) r = catalog_home_calc ? catalog_home_calc() : HS_HOME;
        if(r == HS_BACK && picked >= 0) {
            cat_under = true;
            os_mod_own = true;
            key_wait_release();
            /* the list again (what opened may have changed My files), sel and top as they were */
            keep = sel;
            keep_top = top;
            fresh = true;
            goto again;
        }
        os_mod_own = own;
        home_mod = 0;
        if(r == HS_QUIT) catalog_home_exit = HOME_EXIT;
        catalog_go_home = picked >= 0;
        catalog_behind = NULL;
        return calc && r == HS_HOME;        /* (HOME lights Calculate, as after it) */
    }
    if(picked >= SOLVE0 && picked < SOLVE0 + XS_N) {    /* V1SOLVE2: a type's setup, BACK to the types */
        catalog_go_home = xq_solve_at(picked - SOLVE0, catalog_behind);
        catalog_behind = NULL;
        return true;
    }
    if(picked >= SETROW0 && picked < SCREEN0) {    /* SET2: a setting: its list or page, the row lit */
        catalog_go_home = settings_search_open(picked - SETROW0, catalog_behind);
        catalog_behind = NULL;
        return true;
    }
    if(picked >= SCREEN0) {                 /* PFIX4: a screen or a hint */
        bool typed;
        catalog_go_home = screen_open(&screens[picked - SCREEN0], c, &typed);
        catalog_behind = NULL;
        return true;
    }
    catalog_behind = NULL;
    if(picked < 0) return false;
    hist_use(picked);
    insert_item(c, picked);
    return true;
}

/* Edexcel's words for a type, beside solve_keys' (AQA's search stays as it was) */
static char const *edx_keys(int t)
{
    if(!board()->edx) return "";
    return t == XS_P3DATA ? "coding coded code codes grouped class classes interpolation interpolate linear percentile midpoint midpoints" :
        t == XS_NORMAL || t == XS_BDIST ? "conditional given" :
        t == XS_FDRV ? "log logs letters integers integer distinct whole numbers equal twice" :
        t == XS_HIST ? "width height cm draw drawn table" : "";
}
/* V1SOLVE: Solve a Question's types, by the words of the question (stems, as the search's). Its own list:
   the main search has one row for it ("Solve a Question"), so no other row of the main search moves */
static char const *const solve_keys[XS_N] = {
    [XS_STAT] = "stationary turning point points maximum minimum nature curve dy dx derivative differentiate gradient zero increasing decreasing",
    [XS_TANGENT] = "tangent normal gradient line equation curve point meets",
    [XS_AREA] = "area areas shaded region enclosed bounded between curve curves line axis under integral",
    [XS_TRIG] = "trig trigonometric equation solve interval range sin cos tan sec cosec cot theta degrees radians identity",
    [XS_PFRAC] = "partial fractions fraction express form hence integrate",
    [XS_BINOM] = "binomial expansion expand ascending powers terms valid validity estimate approximation",
    [XS_PARTS] = "integrate integration parts integral exact",
    [XS_SUBST] = "integrate integration substitution substitute use integral exact",
    [XS_ROOT] = "root roots sign change interval newton raphson iteration iterative fixed point approximation locate lies",
    [XS_VECT] = "vector vectors points magnitude distance angle triangle area position right",
    [XS_BTEST] = "hypothesis test binomial significance level evidence claim proportion critical region",
    [XS_NTEST] = "hypothesis test normal mean significance level evidence claim sample",
    [XS_COND] = "conditional probability given independent events venn both either",
    [XS_NORMAL] = "normal normally distributed distribution mean standard deviation probability",
    [XS_SUVAT] = "constant acceleration suvat velocity speed displacement distance time particle falls freely falling dropped thrown vertically upwards gravity brakes decelerates rest height",
    [XS_SLOPE] = "slope inclined plane rough smooth friction coefficient forces incline horizontal flat ground surface crate sledge box block weight normal reaction limiting pushed pulled",
    [XS_MOMENTS] = "moments moment rod beam plank pivot support supports reaction equilibrium uniform tilt tilts tilting trestle trestles shelf cable cables hangs seesaw",
    [XS_PROJ] = "projectile projected ball launched angle horizontal range maximum height thrown kicked hit lands landing trajectory air caught",
    /* V1SOLVE2 */
    [XS_IMPLICIT] = "implicit implicitly curve dy dx gradient tangent normal stationary point xy",
    [XS_PARAM] = "parametric parametrically parameter curve dy dx gradient tangent normal stationary point",
    [XS_RFORM] = "form rsin rcos harmonic express sin cos maximum minimum greatest least value alpha",
    [XS_TRIANGLE] = "triangle sine cosine rule angle side length area obtuse acute",
    [XS_SECTOR] = "sector arc circle radians radius segment chord perimeter length area angle",
    [XS_DE] = "differential equation equations solve separable separating separation variables separate given initially",
    [XS_RATES] = "connected rate rates change increasing decreasing chain rule volume radius",
    [XS_MODEL] = "exponential model ln log plot straight line gradient intercept growth decay constants temperature cooling cools population years year radioactive decays investment depreciates",
    /* V110MATHS1 */
    [XS_OPT] = "largest smallest maximum minimum greatest least biggest optimise optimisation optimum area volume surface perimeter rectangle semicircle cylinder box tank can circle dimensions",
    [XS_CIRCLE] = "circle centre center radius diameter points inside outside lies tangent touches length equation circumference chord segment cuts axis",
    [XS_CHORD] = "first principles gradient chord line ab limit tends curve h derivative stationary",
    [XS_PERR] = "percentage percent error approximation estimate true value",
    [XS_SEQ] = "sequence sequences defined recurrence relation limit limiting constants",
    [XS_BDIST] = "binomial distribution probability find mean variance trials successful successes chance",
    [XS_CORR] = "correlation coefficient pmcc hypothesis test critical value significance evidence",
    [XS_VARACC] = "variable acceleration velocity displacement time differentiate integrate particle moves moving straight rest distance",
    [XS_FMA] = "force forces resultant vector vectors newtons equilibrium magnitude direction acceleration mass bearing act acting parallel constant",
    [XS_CONNECT] = "connected particles pulley string tow bar trailer tension car towing inextensible peg rope wire tractor caravan truck van lorry towed tows engine driving resistance breaks bucket buckets hung hanging",
    /* V110MATHS2 */
    [XS_VTGRAPH] = "velocity time graph speed displacement distance area trapezium gradient acceleration returns starting",
    [XS_FUNC] = "function functions domain range inverse composite one many f g gf fg",
    [XS_DISC] = "discriminant quadratic roots real equal distinct repeated touches meets values range",
    [XS_PROOF] = "prove proof contradiction counter example counterexample disprove integer integers odd even multiple prime primes rational irrational statement true false exhaustion largest smallest infinitely",
    [XS_INTGIVEN] = "integral integrals given value find f x dx",
    [XS_STRINGS] = "strings string two hangs hanging hung ceiling tension tensions longer shorter equilibrium inextensible light mass resolve",
    [XS_LOGS] = "log logs logarithm logarithms laws base equation solve show integer rational number express terms",
    [XS_SHAPE] = "points shape parallel collinear path paths line quadrilateral parallelogram rhombus rectangle trapezium vertices position vectors square",
    [XS_TRANS] = "transformation transformations transform transformed stretch translation reflection scale factor graph maps curve point image f",
    [XS_VMOVE] = "motion move moves moving vector vectors i j velocity position speed constant acceleration displacement distance direction bearing time particle boat ship travels directly east north unit",
    [XS_FACTOR] = "factor theorem polynomial cubic factorise fully show factors root roots one real unknown constants remainder p x",
    [XS_ASSUME] = "assumption assumptions assume assumed modelling model limitation limitations explain comment unreliable reliable reason refine refinement improve criticise state why appropriate validity valid mistake extrapolation string rod particle light inextensible smooth uniform",
    /* V110MATHS3 */
    [XS_P3TABLE] = "two way table probability probabilities events event selected chosen random given not both either neither independent independence row column totals conditional",
    [XS_P3PICK] = "picked pick selected chosen taken random two three coins counters balls sweets bag box replacement replaced puts back without same type colour different tree diagram at least one given probability",
    [XS_P3VENN] = "venn diagram sets events regions only at least two none given not probability independent independence circles survey own",
    [XS_P3DATA] = "mean standard deviation variance outlier outliers sigma x summarised data compare comparison spread average interquartile range quartile quartiles median suitable normal frequency sample",
    [XS_P3MODEL] = "model modelled equation formula given initial initially time temperature maximum limit long run constant k value within rate exponential population predicted",
    [XS_P3LDS] = "large data set cars car make region emissions co2 knowledge claim error extract missing",
    /* V110FMPURE */
    [XS_FZ] = "complex number numbers modulus argument conjugate real imaginary part form polar exponential express argand",
    [XS_FZEQ] = "complex equation root roots solve conjugate sixth fifth fourth cube unity modulus argument exponential form quartic cubic argand",
    [XS_FLOCI] = "argand diagram loci locus region shade shaded inequality inequalities circle half line perpendicular bisector equidistant complex represented satisfied",
    [XS_FMAT] = "unit square rhombus parallelogram images vertices matrix matrices rule product transformation transformations determinant inverse singular invariant line lines points commute commutative rotation reflection stretch shear enlargement represent represented associated image scale factor",
    [XS_FPLANES] = "three planes plane intersect intersection meet point unique inverse matrix sheaf prism consistent simultaneous equations",
    [XS_FCROSS] = "vector cross product u v perpendicular angle acute sin area triangle parallelogram parallel find a and b 3d vectors",
    [XS_FVEC] = "equidistant plane planes line lines two parallel right angles acute angle between distance shortest perpendicular normal skew intersect point vector vectors scalar cross product 3d",
    [XS_FPOLAR] = "polar curve equation area enclosed loop inner pole initial line sketch cartesian cardioid furthest",
    [XS_FINDDIV] = "induction prove proof divisible multiple integers",
    [XS_FINDSUM] = "induction prove proof sum series sigma integers",
    [XS_FINDMAT] = "induction prove proof matrix power integers",
    [XS_FINDDER] = "induction prove proof mathematical nth derivative derivatives differentiate integers",
    [XS_FINDSEQ] = "induction prove proof sequence defined recurrence term integers",
    [XS_FSUM] = "sum series method differences partial fractions telescoping infinity standard summation formulae sigma express",
    [XS_FCIS] = "series infinite sum cos sin complex geometric de moivre",
    [XS_FMAC] = "maclaurin series expansion first terms derivatives estimate percentage error suitable value",
    [XS_FROOTS] = "roots polynomial cubic quartic quadratic equation sum product new alpha beta gamma coefficients related",
    [XS_FPGON] = "regular polygon vertices vertex corners equilateral triangle pentagon hexagon octagon argand unity",
    [XS_FDE] = "differential equation integrating factor general particular solution second order auxiliary damped damping oscillation harmonic motion linear",
    [XS_FSYS] = "simultaneous coupled linked differential equations rate rates population populations species predator prey",
    [XS_FINT] = "integral integrate exact value mean root square rms volume revolution rotated inverse arcsin arctan arsinh arcosh hyperbolic improper completing square",
    [XS_FDM] = "de moivre theorem powers multiple angles express sin cos tan",
    [XS_FHYP] = "hyperbolic cosh sinh tanh equation solve logarithms logarithmic exact exponential identity prove",
    /* V110FMMECH */
    [XS_MDIM] = "dimension dimensions dimensional analysis consistent dimensionally formula power powers constant units quantity",
    [XS_MCOL] = "collision collisions collide collides direct impact coefficient restitution momentum spheres particles balls pucks trucks coalesce impulse speed after kinetic energy loss lost perfectly elastic tow rope tightens taut jerk",
    [XS_MOBL] = "oblique collision collisions impact spheres line centres coefficient restitution collide velocities deflected angle perpendicular impulse kinetic energy loss lost smooth uniform snooker pool table balls",
    [XS_MWALL] = "bounce bounces rebound rebounds wall floor cushion oblique impact coefficient restitution ball strikes hits dropped height impulse plane barrier angle bouncing stopped",
    [XS_MIMP] = "impulse momentum change variable force newton seconds kick struck velocity average constant acts time",
    [XS_MPOW] = "power engine driving force resistance car tractor train lorry cyclist greatest maximum speed rate working work kw watts hill acceleration develops ascends ascend top bottom steady work done against",
    [XS_MWE] = "work energy principle kinetic potential done against friction resistance gravitational block slope ramp rope pull rough conservation lost speed distance coefficient",
    [XS_MBLK] = "blocks block string rope pulley ramp hanging energy work done friction coefficient connected rough speed travelled potential total",
    [XS_MHC] = "horizontal circle circular motion conical pendulum angular speed bowl cone banked track road string tension radius angle vertical car bend conical shell outside table hole hangs greatest depth ring threaded passing",
    [XS_MVC] = "vertical circle circular motion complete circles revolutions leaves loses contact surface sphere hemisphere bowl string rod wire bead ring slack tension reaction ball speed subsequent highest point lowest tangential acceleration breaks angular projected horizontal string taut",
    [XS_MCOMP] = "centre mass lamina composite uniform solid cone cylinder hemisphere rod rods particles framework suspended hung hangs semicircle triangle rectangle hole density densities gravity joined disc circular cut removed remainder",
    [XS_MCOMC] = "centre mass lamina region bounded curve solid revolution coordinates uniform area calculus integration rotated suspended hangs triangular",
    [XS_MTOP] = "topple topples toppling slide slides sliding tilt tilted inclined plane slope cube cuboid cylinder cone solid friction edge equilibrium",
    [XS_MPT] = "triangle forces three equilibrium point direction resultant particle lami strings tensions magnitude horizontal pan object rest",
    [XS_MCPL] = "couple lamina forces rhombus square rectangle equilibrium moment magnitude sense force coplanar act sides vertices",
    [XS_MROD] = "rod ladder prism wall floor rough rests equilibrium cross section triangular limiting friction coefficient slipping vertical horizontal leaning moments angle uniform force weight",
    [XS_MIPL] = "projectile projected inclined plane slope range greatest maximum particle angle up down strikes point bounce coefficient restitution line greatest",
    [XS_MTRJ] = "trajectory equation projectile projected cartesian bounding region reach reached points two distinct real roots tan angle range maximum speed fired hit target machine launch launched ball balls bounds pass freely gravity",
    [XS_MSPR] = "spring springs elastic string strings modulus elasticity extension natural length hooke law elastic energy hangs hanging equilibrium oscillate oscillates stretched ceiling damped stiffness oscillations harmonic pulled released slack shortest",
    [XS_MSHM] = "simple harmonic motion amplitude period angular frequency oscillates oscillation greatest maximum speed centre platform box contact",
    [XS_MVEC] = "vector vectors motion position velocity acceleration force time parallel direction particle kinetic energy cartesian path speed magnitude function acts mass kg given displacement perpendicular equation",
    [XS_MVF] = "variable force resistance proportional speed velocity differential equation terminal motion particle v dv dx falls falling vertically upwards work done against air",
    [XS_MPEG] = "rod peg hinge hinged smoothly rests equilibrium rough ground string tension uniform beam bar moments friction coefficient contact force normal horizontal inclined attached load resultant range possible",
    [XS_MAIR] = "two particles vertically upwards projected released rest instant collide collision time ground subsequently coefficient restitution above drop throw meet",
    [XS_MSAY] = "explain why state assumption assumptions improvement improve model modelling smooth light inextensible particle realistic suggest how reason refine refinement limitation",
    /* V110FMSTATS */
    [XS_FCI] = "confidence interval sample mean estimate population t distribution width software support unbiased variance",
    [XS_FMEAN] = "hypothesis test t z wilcoxon signed rank which mean median average exceeds paired pairs differences normality normal probability plot kolmogorov smirnov p value significance level sample",
    [XS_FCHI] = "chi squared association independence independent contingency table hypothesis test expected frequency frequencies contribution contributions degrees freedom",
    [XS_FGOF] = "chi squared goodness fit hypothesis test model suitable expected frequency frequencies poisson binomial geometric uniform proportions",
    [XS_FREG] = "product moment correlation coefficient pmcc regression line equation summary statistics sums residual hypothesis test least squares scatter diagram estimate",
    [XS_FEST] = "regression line estimate estimates predict prediction reliability reliable interpolation extrapolation scatter diagram",
    [XS_FSPEAR] = "spearman rank ranks correlation coefficient association hypothesis test",
    [XS_FLIN] = "total sum difference combined normal normally distributed variables linear combination independent random sample mean central limit theorem thickness thicknesses mass masses length lengths weight weights time times",
    [XS_FUNIF] = "uniform distribution continuous discrete independent values sum mean variance central limit theorem spreadsheet simulation set integers inclusive dice die sided fair score rolled spinner numbered",
    [XS_FPDF] = "probability density function pdf cumulative distribution cdf continuous random variable median mode mean variance quartile constant value verify show satisfies",
    [XS_FDRV] = "discrete random variable table probability distribution expected value mean variance find independent values sum prove takes",
    [XS_FPOIS] = "poisson distribution mean rate per randomly independently model suitable probability events occur constant average random independent arrivals arrive standard deviation",
    [XS_FGEO] = "geometric distribution first fifth second third fourth time success successful until attempts tries on probability p",
    [XS_FGROUP] = "people succeed attempts attempt tries at least once more than exactly days boxes sample probability independent each",
    [XS_FSIM] = "simulation simulated spreadsheet estimate probability rows output",
    [XS_FSAY] = "explain comment comments why discuss reason bias random sample model suitable valid assumption assumptions necessary effect size cause type variable horizontal axis dependent assumptions outlier point labelled scatter diagram relative evidence",
    /* V110EDEXCEL */
    [XS_NAPPROX] = "normal approximation approximate binomial continuity correction",
    [XS_LADDER] = "ladder rod wall peg rough ground smooth string moments friction equilibrium limiting resultant leaning",
    /* (the words these types are known by; a new type has to have a row) */
    [XS_VENN] = "venn diagram circles region regions letters events independent conditional probability greatest least",
    [XS_TABLE] = "two way table venn diagram complete percentage percent events classification",
    [XS_BOTH] = "two normals both normal independent assumption proportion multiply",
    [XS_PROFIT] = "expected profit income cost sold price",
    [XS_JOINT] = "discrete distribution spinner same constant model show",
    [XS_HIST] = "histogram frequency density bar bars area estimate",
    [XS_HCURVE] = "histogram curve model area limitation frequency polygon constant",
    [XS_STAGES] = "speed time graph stages accelerates decelerates constant speed deceleration distance race journey",
    [XS_VLINE] = "vector vectors point line parallel extended produced segment lies",
    /* EDXALG */
    [XS_IMAGE] = "image point coordinates lies curve maps mapped sketch",
    [XS_EFUNC] = "function functions composite inverse domain range fg gf",
    [XS_FIT] = "model constants equation quadratic cubic turning point points maximum minimum passes through reliable suitable",
    [XS_CROSS] = "range values k discriminant intersect intersects intersection meets crosses crossings twice real roots distinct tangent circles set notation",
    [XS_TERMS] = "geometric arithmetic sequence series terms k common ratio difference sum infinity converges",
    [XS_RECUR] = "recurrence relation sequence next term periodic k u defined",
    [XS_ELOGS] = "logs log logarithm logarithms laws terms base simplify",
    [XS_EPROOF] = "prove proof sum arithmetic geometric formula whole number solutions inequality curves meet even",
    [XS_WAVE] = "sine cosine model wave period periodic amplitude revolution wheel tide height oscillate maximum minimum repeats daylight",
};
static int solve_score1(int t, char const *q)
{
    static uint32_t first[XS_N][2];         /* (worked out once: the names and the key words stay as they are) */
    char const *l = xq_solve_name(t), *k = solve_keys[t];
    if(xs_hidden(t)) return 255;
    if(!first[t][1]) { first[t][0] = firsts(k); first[t][1] = firsts(l); }
    uint32_t b = 1u << (*q & 31);
    int v = first[t][0] & b ? find_in(k, (int)strlen(k), q, true) : 0;
    if(v < 2) { char const *x = edx_keys(t); int u = find_in(x, (int)strlen(x), q, true); if(u > v) v = u; }
    int w = (first[t][1] & b) || !q[1] || !q[2] || !q[3] ? find_in(l, (int)strlen(l), q, false) : 0;
    return w == 3 ? 0 : v >= 2 || w >= 2 ? 1 : v || w ? 5 : 255;
}
/* V1SOLVE2: HOME's search, where nothing else matched: a type only by its whole words (PULLEY, SECTOR), not
   by a stem or a word's front (INTEGER is not INTEGRATE) */
static int solve_exact1(int t, char const *q)
{
    char const *k[3] = { solve_keys[t], xq_solve_name(t), edx_keys(t) };
    int ql = (int)strlen(q);
    for(int m = 0; m < 3 && !xs_hidden(t); m++)
        for(char const *s = k[m]; *s; ) {
            if(!word_char(*s)) { s++; continue; }
            char const *e = s;
            while(*e && word_char(*e)) e++;
            if(e - s == ql && same(s, q, ql)) return m == 1 ? 0 : 1;
            s = e;
        }
    return 255;
}
/* the types that have every word of q; over HOME, then what HOME's search lists for it (V110MATHS1: a question's words
   that name no type, "arithmetic sequence", "show that", said No Match here); then the types that miss a word */
static int solve_fill(char const *q)
{
    uint16_t t1[2 * XS_N];
    int n = 0, whole = 0, nt = 0;
    if(!*q) { for(int t = 0; t < xs_shown(); t++) if(!xs_hidden(t)) found[n++] = (uint16_t)(SOLVE0 + t); return n; }
    char hq[160];
    if(catalog_solve_home) { home_query(q, hq, sizeof hq); q = hq; }     /* (filler words out, misspelt ones read) */
    uint8_t sc[XS_N];                      /* (V110FMPURE: scored once, not once for each step: a key took 20 million instructions) */
    for(int t = 0; t < xs_shown(); t++) sc[t] = (uint8_t)words_score(solve_score1, t, q);
    for(int s = 0; s < MISSES * MISS; s++) {
        if(s == MISS) whole = nt;
        for(int t = 0; t < xs_shown(); t++) if(sc[t] == s) t1[nt++] = (uint16_t)(SOLVE0 + t);
    }
    if(!catalog_solve_home) { memcpy(found, t1, (size_t)nt * sizeof *t1); return means_first(q, found, nt, true); }
    catalog_home = true;
    int nh = search_fill(hq, found), k = 0;
    catalog_home = false;
    for(int j = 0; j < nh; j++) {           /* HOME's rows, less the types put before them and the way here */
        int it = found[j];
        bool dup = it >= SCREEN0 && screens[it - SCREEN0].kind == SC_SOLVE;
        for(int i = 0; i < whole; i++) dup |= t1[i] == it;
        if(!dup) found[k++] = (uint16_t)it;
    }
    nh = k;
    memmove(found + whole, found, (size_t)nh * sizeof *found);
    memcpy(found, t1, (size_t)whole * sizeof *t1);
    n = whole + nh;
    q_whole |= whole > 0;
    for(int i = whole; i < nt; i++) {
        bool dup = false;
        for(int j = whole; j < whole + nh; j++) dup |= found[j] == t1[i];
        if(!dup) found[n++] = t1[i];
    }
    return means_first(hq, found, n, true);
}
int catalog_solve_pick(void (*behind)(void), int last, int first)
{
    LATE(catalog);
    char q[72] = "";
    int nq = 0, n = 0, sel = 0, top = 0, picked = -1;
    bool fresh = true;
    solve_pick = true;
    catalog_behind = behind;
    cat_under = true;
    key_wait_release();
    while(picked < 0) {
        if(fresh) {
            sel = top = 0;
            n = solve_fill(q);
            for(int i = 0; !*q && i < n; i++) if(found[i] == SOLVE0 + last) sel = i;
            fresh = false;
        }
        if(sel < top) top = sel;
        if(sel >= top + POP_ROWS) top = sel - POP_ROWS + 1;
        draw_search(q, found, n, sel, top);
        int k = first >= 0 ? first : key_wait(), l = letter_of(k);
        first = -1;
        if(k == K_AC || k == K_BACK || k == K_CATALOG || k == K_HOME) break;     /* V110MERGE: HOME too (V110DAILY: HOME from any screen) */
        if(k == K_DEL) { if(nq) { q[--nq] = 0; fresh = true; } }
        else if(k == K_UP) { if(n) sel = (sel + n - 1) % n; }
        else if(k == K_DOWN) { if(n) sel = (sel + 1) % n; }
        else if(k == K_PGDOWN) { sel += POP_ROWS; if(sel >= n) sel = n ? n - 1 : 0; }
        else if(k == K_PGUP) { sel -= POP_ROWS; if(sel < 0) sel = 0; }
        else if(k == K_OK || k == K_EXE) { if(n) {
            int it = found[sel];
            if(it >= SOLVE0 && it < SOLVE0 + XS_N) picked = it - SOLVE0;
            else { strcpy(pre_q, q); pre_item = it; break; }
        } }
        else if(l >= 0 && nq < 64) { q[nq++] = (char)('a' + l); q[nq] = 0; fresh = true; }
        else if(k == K_DOT && nq && nq < 64 && q[nq - 1] != ' ') { q[nq++] = ' '; q[nq] = 0; fresh = true; }
    }
    key_wait_release();
    solve_pick = false;
    return pre_item >= 0 ? -2 : picked;            /* -2: a row of HOME's search (xq_solve opens it there) */
}

bool catalog_open_consts;
bool catalog_run(cursor_t *c, int app)
{
    bool consts = catalog_open_consts;
    catalog_open_consts = false;
    LATE(catalog);
    /* apps whose CATALOG key does nothing (Equation, Distribution, Num Ineq,
       Conic Graphs, 3D Graph, Database, Financial, Geometry, Prob Sim,
       Memory, System, Exam Mode, E-CON5), and Python, whose own is not here */
    static uint32_t const with = 1u << 0 | 1u << 3 | 1u << 4 | 1u << 6 | 1u << 9 | 1u << 10 | 1u << 13;
#ifdef M2_HOST
    /* tests: another app's Catalog from Calculate (only the popup is compared) */
    extern char *getenv(char const *);
    if(getenv("SIM_CATALOG_APP")) {
        char const *s = getenv("SIM_CATALOG_APP");
        app = s[0] - '0';
        if(s[1]) app = 10 * app + s[1] - '0';
    }
#endif
    if(!((with >> app) & 1)) return false;
    root_menu = app == 13 ? CM_BASEN : country_cur == CTRY_UK ? CM_ROOT : country_cur == CTRY_US ? CM_ROOT_US : CM_ROOT_INT;     /* V200COUNTRY */
    extra_menu = app == 6 ? CM_RECURSION : app == 10 ? CM_SHEET : -1;

    hist_load();
    nview = 0;
    for(int pass = 0; pass < 2; pass++)
        for(int i = 0; i < nhist; i++) {
            int item = hist[i] & ~PIN;
            if(((hist[i] & PIN) != 0) == (pass == 0) && (os_extras || item < CAT_ALG_FIRST) && !adv_hidden(item))
                view[nview++] = (uint16_t)item;
        }

    static level_t stack[DEPTH];
    static list_t l;
    int depth = 0;
    bool alpha = false;
    stack[0] = (level_t){ L_MENU, (uint16_t)root_menu, 0, 0 };
    if(consts) {                                /* as if its row had been picked */
        build(&l, &stack[0]);
        for(int i = 0; i < l.n; i++) if(l.ref[i] == (CAT_SUB | CM_SCICONST)) {
            stack[0].sel = (uint8_t)i;
            stack[0].top = (uint8_t)(i >= POP_ROWS ? i - POP_ROWS + 1 : 0);
            stack[1] = (level_t){ L_MENU, CM_SCICONST, 0, 0 };
            depth = 1;
        }
    }
    cat_under = true;
    key_wait_release();
    int picked = -1;
    while(picked < 0) {
        level_t *v = &stack[depth];
        char const *part[DEPTH + 1];
        char heads[DEPTH][2];
        part[0] = os_str(0x801a204au);             /* "Catalog" */
        for(int d = 1; d <= depth; d++) {          /* each level is named by its parent's row */
            level_t const *up = &stack[d - 1];
            build(&l, up);
            if(up->kind == L_ALL && up->sel < 26) { heads[d - 1][0] = (char)('A' + up->sel); heads[d - 1][1] = 0; part[d] = heads[d - 1]; }
            else row_text(&l, up, up->sel, heads[d - 1], &part[d]);
        }
        build(&l, v);
        if(v->sel >= l.n) v->sel = 0;
        if(v->sel < v->top) v->top = v->sel;
        int rows = list_rows(&l, v);
        if(v->sel >= v->top + rows) v->top = (uint8_t)(v->sel - rows + 1);
        draw_list(&l, v, part, depth + 1);

        int k = key_wait(), n = l.n, sel = v->sel;
        bool enter = false, az_next = false;
        if(k == K_ALPHA) { alpha = !alpha; continue; }
        if(k == K_AC || k == K_CATALOG || (k == K_HOME && os_extras)) break;     /* (the OS takes no notice of HOME here) */
        if(k == K_BACK || k == K_LEFT) {
            if(!depth || (consts && depth == 1)) break;
            depth--;
        }
        else if(k == K_UP) sel = (sel + n - 1) % n;
        else if(k == K_DOWN) sel = (sel + 1) % n;
        else if(k == K_PGDOWN) {
            if(sel != v->top + rows - 1) sel = v->top + rows - 1;
            else sel += rows;
            if(sel >= n) sel = n - 1;
        }
        else if(k == K_PGUP) {
            sel = sel != v->top ? v->top : sel - rows;
            if(sel < 0) sel = 0;
        }
        else if(k == K_TOOLS && v->kind == L_HIST) hist_toggle(l.ref[sel]);
        else if(k == K_OK || k == K_EXE) enter = true;
        else if(k == K_RIGHT) enter = v->kind == L_ALL || (l.ref[sel] & CAT_SUB);
        else if(v->kind == L_ALL) {                /* a letter goes to its list */
            int b = letter_of(k);
            if(b >= 0 && b < 26) { sel = b; enter = true; }
        }
        else if(v->kind == L_LETTER && os_extras) { /* another letter: CG50-style search (+ off: the OS's badges) */
            int b = letter_of(k);
            if(b >= 0 && strlen(az_q) < sizeof az_q - 1) {
                size_t nq = strlen(az_q);
                az_q[nq] = (char)('a' + b); az_q[nq + 1] = 0;
                az_next = enter = true;
            }
            else {
                int badge = badge_of(k, alpha);
                if(badge >= 0 && badge < n && badge < 36) { sel = badge; enter = true; }
            }
        }
        else {
            int b = badge_of(k, alpha);
            if(b >= 0 && b < n && b < 36) { sel = b; enter = true; }
        }
        alpha = false;
        if(k == K_BACK || k == K_LEFT) continue;
        v->sel = (uint8_t)sel;
        if(!enter) continue;
        if(v->sel < v->top) v->top = v->sel;
        if(v->sel >= v->top + rows) v->top = (uint8_t)(v->sel - rows + 1);

        uint16_t ref = l.ref[sel];
        level_t next = { L_MENU, 0, 0, 0 };
        if(az_next) {                       /* SRCH2: the Search itself, with the letters typed so far; BACK: this list */
            void (*behind)(void) = catalog_behind;
            snprintf(search_seed, sizeof search_seed, "%s", az_q);
            az_q[strlen(az_q) - 1] = 0;
            if(catalog_search(c)) return true;
            catalog_behind = behind;
            cat_under = true;
            if(catalog_go_home) return false;
            continue;
        }
        else if(v->kind == L_ALL) {
            next.kind = L_LETTER; next.id = (uint16_t)sel;
            if(sel < 26) { az_q[0] = (char)('a' + sel); az_q[1] = 0; }
            else az_q[0] = 0;
        }
        else if(v->kind == L_MENU && ref == CAT_HISTORY) {
            if(!nview) continue;
            next.kind = L_HIST;
        }
        else if(v->kind == L_MENU && ref == CAT_FORMULAE) {
            /* (its rows open Solve a Question and the forms, whose own Catalog uses these) */
            void (*behind)(void) = catalog_behind;
            int root = root_menu, extra = extra_menu;
            level_t kept[DEPTH];
            memcpy(kept, stack, sizeof kept);
            key_wait_release();
            bool home = learn_run();
            memcpy(stack, kept, sizeof kept);
            root_menu = root;
            extra_menu = extra;
            catalog_behind = behind;
            catalog_go_home = home;
            if(home) { catalog_behind = NULL; return false; }
            cat_under = true;
            key_wait_release();
            continue;
        }
        else if(v->kind == L_MENU && ref == CAT_ALL) next.kind = L_ALL;
        else if(v->kind == L_MENU && ref == CAT_SYMBOL) { next.kind = L_SYMBOL; next.id = 26; }
        else if(v->kind == L_MENU && (ref & CAT_SUB)) next.id = (uint16_t)(ref & ~CAT_SUB);
        else { picked = ref; continue; }
        if(depth < DEPTH - 1) stack[++depth] = next;
    }
    key_wait_release();
    catalog_behind = NULL;          /* set it anew for each call */
    if(picked < 0) return false;
    hist_use(picked);
    insert_item(c, picked);
    return true;
}

/* UX2, the Help page: CG100+'s own commands in turn (k from 0): the signature
   ("circle3(P,Q,R)") and the name its Catalog row has. False past the last. */
bool cat_help_command(int k, char *sig, int size, char const **name)
{
    LATE(catalog);
    for(int h = 0; h < CAT_HELP_N; h++) {
        if(cat_help_item[h] < CAT_ALG_FIRST || adv_hidden(cat_help_item[h])) continue;     /* GIAC1 */
        if(k-- == 0) {
            signature(h, sig, size, -1, NULL, NULL, 1);      /* UX6: "if you like:" before what can be left out */
            *name = item_name(cat_help_item[h]);
            return true;
        }
    }
    return false;
}
