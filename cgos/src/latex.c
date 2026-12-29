/* CG100+ (EACT4): LaTeX maths -> a 2D expression, and back. eActivity's note lines have their formulas in it (cudb.c calls latex_expr
   where the Notes app has its own line form). What school and A-level maths needs is here; a command that isn't is an error with its name,
   so the page can say which. docs/g4e.md lists them all. */
#include "latex.h"
#include "cudb.h"
#include "g4e.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* \name, and the sign in UTF-8. The first name of a sign is the one that is written */
static struct { char const *name, *utf; uint8_t g; } const signs[] = {
    { "alpha", "α", LX_GREEK }, { "beta", "β", LX_GREEK }, { "gamma", "γ", LX_GREEK }, { "delta", "δ", LX_GREEK }, { "epsilon", "ε", LX_GREEK },
    { "zeta", "ζ", LX_GREEK }, { "eta", "η", LX_GREEK }, { "theta", "θ", LX_GREEK }, { "iota", "ι", LX_GREEK }, { "kappa", "κ", LX_GREEK },
    { "lambda", "λ", LX_GREEK }, { "mu", "μ", LX_GREEK }, { "nu", "ν", LX_GREEK }, { "xi", "ξ", LX_GREEK }, { "pi", "π", LX_GREEK },
    { "rho", "ρ", LX_GREEK }, { "sigma", "σ", LX_GREEK }, { "tau", "τ", LX_GREEK }, { "upsilon", "υ", LX_GREEK }, { "phi", "φ", LX_GREEK },
    { "chi", "χ", LX_GREEK }, { "psi", "ψ", LX_GREEK }, { "omega", "ω", LX_GREEK },
    { "Gamma", "Γ", LX_GREEK }, { "Delta", "Δ", LX_GREEK }, { "Theta", "Θ", LX_GREEK }, { "Lambda", "Λ", LX_GREEK }, { "Xi", "Ξ", LX_GREEK },
    { "Pi", "Π", LX_GREEK }, { "Sigma", "Σ", LX_GREEK }, { "Upsilon", "Υ", LX_GREEK }, { "Phi", "Φ", LX_GREEK }, { "Psi", "Ψ", LX_GREEK }, { "Omega", "Ω", LX_GREEK },
    { "varepsilon", "ε", LX_GROUPS }, { "vartheta", "θ", LX_GROUPS }, { "varphi", "φ", LX_GROUPS },
    { "times", "×", LX_OPS }, { "div", "÷", LX_OPS }, { "cdot", "·", LX_OPS }, { "pm", "±", LX_OPS }, { "mp", "∓", LX_OPS },
    { "leq", "≤", LX_OPS }, { "geq", "≥", LX_OPS }, { "neq", "≠", LX_OPS }, { "le", "≤", LX_GROUPS }, { "ge", "≥", LX_GROUPS }, { "ne", "≠", LX_GROUPS },
    { "approx", "≈", LX_OPS }, { "equiv", "≡", LX_OPS }, { "sim", "∼", LX_OPS }, { "simeq", "≃", LX_OPS }, { "cong", "≅", LX_OPS },
    { "ll", "≪", LX_OPS }, { "gg", "≫", LX_OPS }, { "propto", "∝", LX_OPS }, { "infty", "∞", LX_OPS }, { "partial", "∂", LX_OPS }, { "nabla", "∇", LX_OPS },
    { "smallint", "∫", LX_OPS }, { "iint", "∬", LX_OPS }, { "oint", "∮", LX_OPS }, { "circ", "°", LX_OPS }, { "degree", "°", LX_GROUPS },
    { "in", "∈", LX_SETS }, { "notin", "∉", LX_SETS }, { "ni", "∋", LX_SETS }, { "subset", "⊂", LX_SETS }, { "supset", "⊃", LX_SETS },
    { "subseteq", "⊆", LX_SETS }, { "supseteq", "⊇", LX_SETS }, { "cup", "∪", LX_SETS }, { "cap", "∩", LX_SETS }, { "emptyset", "∅", LX_SETS },
    { "varnothing", "∅", LX_GROUPS }, { "setminus", "∖", LX_SETS },
    { "forall", "∀", LX_SETS }, { "exists", "∃", LX_SETS }, { "neg", "¬", LX_SETS }, { "lnot", "¬", LX_GROUPS }, { "wedge", "∧", LX_SETS }, { "land", "∧", LX_GROUPS },
    { "vee", "∨", LX_SETS }, { "lor", "∨", LX_GROUPS }, { "oplus", "⊕", LX_SETS }, { "otimes", "⊗", LX_SETS },
    { "to", "→", LX_ARROWS }, { "rightarrow", "→", LX_GROUPS }, { "leftarrow", "←", LX_ARROWS }, { "gets", "←", LX_GROUPS }, { "leftrightarrow", "↔", LX_ARROWS },
    { "Rightarrow", "⇒", LX_ARROWS }, { "implies", "⇒", LX_GROUPS }, { "Leftarrow", "⇐", LX_ARROWS }, { "impliedby", "⇐", LX_GROUPS },
    { "Leftrightarrow", "⇔", LX_ARROWS }, { "iff", "⇔", LX_GROUPS }, { "rightleftharpoons", "⇌", LX_ARROWS }, { "uparrow", "↑", LX_ARROWS },
    { "downarrow", "↓", LX_ARROWS }, { "mapsto", "↦", LX_ARROWS },
    { "angle", "∠", LX_MORE }, { "perp", "⊥", LX_MORE }, { "parallel", "∥", LX_MORE }, { "therefore", "∴", LX_MORE }, { "because", "∵", LX_MORE },
    { "prime", "′", LX_MORE }, { "cdots", "⋯", LX_MORE }, { "ldots", "…", LX_MORE }, { "dots", "…", LX_GROUPS },
    { "hbar", "ℏ", LX_MORE }, { "ell", "ℓ", LX_MORE }, { "langle", "⟨", LX_MORE }, { "rangle", "⟩", LX_MORE }, { "lfloor", "⌊", LX_MORE }, { "rfloor", "⌋", LX_MORE },
    { "lceil", "⌈", LX_MORE }, { "rceil", "⌉", LX_MORE }, { "triangle", "△", LX_MORE }, { "square", "□", LX_MORE }, { "Diamond", "◇", LX_MORE },
    { "bigcirc", "○", LX_MORE }, { "bullet", "●", LX_MORE }, { "star", "★", LX_MORE }, { "dagger", "†", LX_MORE },
    { "mathbb{R}", "ℝ", LX_SETS }, { "mathbb{N}", "ℕ", LX_SETS }, { "mathbb{Z}", "ℤ", LX_SETS }, { "mathbb{Q}", "ℚ", LX_SETS }, { "mathbb{C}", "ℂ", LX_SETS },
    { "sum", "Σ", LX_GROUPS }, { "prod", "∏", LX_GROUPS }, { "mid", "|", LX_GROUPS }, { "vert", "|", LX_GROUPS }, { "colon", ":", LX_GROUPS },
    /* (no names: typed as they are) */
    #define N(u) { NULL, u, LX_RAISED }
    N("⁰"), N("¹"), N("²"), N("³"), N("⁴"), N("⁵"), N("⁶"), N("⁷"), N("⁸"), N("⁹"), N("⁺"), N("⁻"),
    N("ⁿ"), N("₀"), N("₁"), N("₂"), N("₃"), N("₄"), N("₅"), N("₆"), N("₇"), N("₈"), N("₉"), N("₊"),
    N("₋"), N("ₙ"), N("½"), N("¼"), N("¾"), N("⅓"), N("−"), N("–"), N("£"), N("€"),
    #undef N
};
#define SIGNS (int)(sizeof signs / sizeof *signs)
static struct { char const *name; uint16_t tok; } const fns[] = { { "sin", TOK_SIN }, { "cos", TOK_COS }, { "tan", TOK_TAN }, { "arcsin", TOK_ASIN },
    { "arccos", TOK_ACOS }, { "arctan", TOK_ATAN }, { "log", TOK_LOG }, { "ln", TOK_LN },
    { "sec", 0 }, { "csc", 0 }, { "cosec", 0 }, { "cot", 0 }, { "sinh", 0 }, { "cosh", 0 }, { "tanh", 0 }, { "exp", 0 }, { "max", 0 }, { "min", 0 }, { "det", 0 }, { "arg", 0 },
    { "gcd", 0 }, { "Re", 0 }, { "Im", 0 } };
#define FNS (int)(sizeof fns / sizeof *fns)

char latex_why[24];

static uint16_t code_of(char const *utf)
{
    char o[4];
    int k;
    if((uint8_t)*utf < 0x80) return (uint8_t)*utf;
    cudb_next(utf, (int)strlen(utf), o, &k);
    return k == 2 ? (uint16_t)((uint8_t)o[0] << 8 | (uint8_t)o[1]) : k == 1 ? (uint8_t)o[0] : 0;
}
char const *latex_utf8(uint16_t code)
{
    for(int i = 0; i < SIGNS; i++) if(code_of(signs[i].utf) == code) return signs[i].utf;
    return NULL;
}
char const *latex_sign(int g, int i, char casio[4], char const **name)
{
    for(int k = 0; k < SIGNS; k++) if(signs[k].g == g && !i--) {
        uint16_t const c = code_of(signs[k].utf);
        int n = 0;
        if(c > 0xff) casio[n++] = (char)(c >> 8);
        casio[n++] = (char)c;
        casio[n] = 0;
        *name = signs[k].name;
        return signs[k].utf;
    }
    return NULL;
}

//--- reading --------------------------------------------------------------------------

typedef struct { char const *s, *e; int depth; bool bad; } lx_t;
enum { UP_END, UP_BRACE, UP_SQUARE, UP_DX, UP_CELL, UP_BAR, UP_ROUND, UP_TERM };      /* what a run ends at */

static expr_t *run(lx_t *p, int upto);
static expr_t *arg(lx_t *p);

static void put(expr_t *e, uint16_t code) { cursor_t c = { e, e->n }; m2_insert_char(&c, code); }
static void put_all(expr_t *to, expr_t *x) { cursor_t c = { to, to->n }; if(x) m2_insert_expr(&c, x); }
static void letters(expr_t *e, char const *s) { while(*s) put(e, (uint8_t)*s++); }
static void bad(lx_t *p, char const *w, int n)
{
    if(!p->bad) { if(n > (int)sizeof latex_why - 1) n = sizeof latex_why - 1; memcpy(latex_why, w, (size_t)n); latex_why[n] = 0; }
    p->bad = true;
}
static void blanks(lx_t *p) { while(p->s < p->e && (*p->s == ' ' || *p->s == '\t')) p->s++; }
static bool is(lx_t *p, char const *w) { int const n = (int)strlen(w); return p->e - p->s >= n && !memcmp(p->s, w, (size_t)n); }
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
/* w stands here, and if it ends with a letter no other follows */
static bool word(lx_t *p, char const *w)
{
    int const n = (int)strlen(w);
    if(!is(p, w) || (letter(w[n - 1]) && p->s + n < p->e && letter(p->s[n]))) return false;
    p->s += n;
    return true;
}
static void tpl(expr_t *e, int kind, expr_t *a, expr_t *b, expr_t *c, expr_t *d)
{
    cursor_t cu = { e, e->n };
    int const at = e->n;
    m2_insert_template(&cu, kind);
    if(at < e->n) {
        item_t const it = e->it[at];
        if(it.a) put_all(it.a, a);
        if(it.b) put_all(it.b, b);
        if(it.c) put_all(it.c, c);
        if(it.d) put_all(it.d, d);
    }
    m2_free(a); m2_free(b); m2_free(c); m2_free(d);
}
static void note(expr_t *e, int nd, expr_t *a)
{
    cursor_t c = { e, e->n };
    m2_insert_note(&c, nd, a);
    m2_free(a);
}
static void raise(expr_t *e, expr_t *x)
{
    int const at = e->n;
    cursor_t c = { e, at };
    if(at) m2_insert_pow(&c, NULL);
    else { tpl(e, IT_POWB, NULL, x, NULL, NULL); return; }
    if(at < e->n && e->it[at].a) put_all(e->it[at].a, x);
    m2_free(x);
}
static expr_t *part(lx_t *p, int upto)              /* a run and what ends it */
{
    expr_t *x = run(p, upto);
    if(p->bad) return x;
    char const c = upto == UP_BRACE ? '}' : upto == UP_SQUARE ? ']' : ')';
    if(p->s < p->e && *p->s == c) p->s++;
    else bad(p, "", 0);
    return x;
}
static expr_t *arg(lx_t *p)                         /* {...}, or the one thing that follows */
{
    blanks(p);
    if(p->s < p->e && *p->s == '{') { p->s++; return part(p, UP_BRACE); }
    if(p->s >= p->e || strchr("}]&^_", *p->s)) { bad(p, "", 0); return NULL; }
    return run(p, UP_TERM);
}
/* the _ and ^ after a big sign, in any order */
static void limits(lx_t *p, expr_t **lo, expr_t **hi)
{
    *lo = *hi = NULL;
    blanks(p);
    if(word(p, "\\limits")) blanks(p);
    while(!p->bad && p->s < p->e && ((*p->s == '_' && !*lo) || (*p->s == '^' && !*hi))) {
        expr_t **const to = *p->s++ == '_' ? lo : hi;
        *to = arg(p);
        blanks(p);
    }
}
/* the d of an integral at p: "dx", "\,dx", "\mathrm{d}x", "d\theta"; its length, *n of it before the letter */
static int dx_at(char const *s, char const *e, int *n)
{
    static char const *const d[] = { "\\mathrm{d}", "\\text{d}", "d" };
    char const *const a = s;
    for(int i = 0; i < 3; i++) {
        int const k = (int)strlen(d[i]);
        if(e - s <= k || memcmp(s, d[i], (size_t)k)) continue;
        s += k;
        while(s < e && *s == ' ') s++;
        *n = (int)(s - a);
        if(s < e && letter(*s)) return *n + 1;
        if(s < e && *s == '\\') for(int g = 0; g < SIGNS; g++) if(signs[g].g == LX_GREEK) {
            int const m = (int)strlen(signs[g].name);
            if(e - s > m && !memcmp(s + 1, signs[g].name, (size_t)m) && (s + 1 + m == e || !letter(s[1 + m]))) return *n + 1 + m;
        }
        return 0;
    }
    return 0;
}
/* a d for the integral that starts at s, before the group it stands in ends */
static bool has_dx(char const *s, char const *e)
{
    int depth = 0, n;
    for(; s < e; s++) {
        if(!depth && dx_at(s, e, &n)) return true;
        if(*s == '\\') { while(s + 1 < e && letter(s[1])) s++; if(s + 1 < e && !letter(*s)) s++; continue; }
        if(*s == '{') depth++;
        if(*s == '}' && --depth < 0) return false;
        if(*s == '&') return false;
    }
    return false;
}
static void grid(lx_t *p, expr_t *e, char const *name, int n)
{
    expr_t *v[36] = { 0 };
    int cells = 0, cols = 0, col = 0, rows = 1;
    bool const det = *name == 'v';
    while(!p->bad) {
        blanks(p);
        if(is(p, "\\end{") && !col && rows > 1) rows--;     /* a \\ after the last row */
        else {
            if(cells == 36) { bad(p, "matrix", 6); break; }
            v[cells++] = run(p, UP_CELL);
            col++;
            if(p->bad) break;
        }
        if(p->s < p->e && *p->s == '&') { p->s++; continue; }
        if(cols && col && col != cols) { bad(p, "matrix", 6); break; }
        if(!cols) cols = col;
        col = 0;
        if(is(p, "\\\\")) { p->s += 2; rows++; continue; }
        if(is(p, "\\end{") && p->e - p->s > n + 5 && !memcmp(p->s + 5, name, (size_t)n) && p->s[5 + n] == '}') { p->s += n + 6; break; }
        bad(p, "", 0);
    }
    if(!p->bad) {
        expr_t *g = m2_new(NULL, 0, false);
        if(!g) { bad(p, "", 0); }
        else {
            cursor_t c = { g, 0 };
            m2_insert_grid(&c, rows, cols);
            for(int i = 0; i < cells && g->n; i++) { expr_t *to = m2_grid_cell(&g->it[0], i); if(to) put_all(to, v[i]); }
            if(det) note(e, ND_DET, g);
            else { put_all(e, g); m2_free(g); }
        }
    }
    for(int i = 0; i < cells; i++) m2_free(v[i]);
}
/* words between braces as they are */
static void words(lx_t *p, expr_t *e)
{
    blanks(p);
    if(p->s >= p->e || *p->s++ != '{') { bad(p, "", 0); return; }
    while(p->s < p->e && *p->s != '}') {
        char o[4];
        int k, n = cudb_next(p->s, (int)(p->e - p->s), o, &k);
        for(int i = 0; i < k; i += cudb_char_len(o + i)) put(e, cudb_char_len(o + i) == 2 ? (uint16_t)((uint8_t)o[i] << 8 | (uint8_t)o[i + 1]) : (uint8_t)o[i]);
        p->s += n;
    }
    if(p->s < p->e) p->s++;
    else bad(p, "", 0);
}
static bool command(lx_t *p, expr_t *e)             /* what starts with a \ (behind it); false: it ends the run */
{
    char const *const a = p->s;
    char const c = p->s < p->e ? *p->s : 0;
    if(!letter(c)) {
        if(!c) { bad(p, "\\", 1); return true; }
        p->s++;
        if(strchr("{}%$_#&", c)) put(e, (uint8_t)c);
        else if(c == ' ' || c == ';' || c == ':') put(e, ' ');
        else if(c == '|') put(e, code_of("∥"));
        else if(c != ',' && c != '!') bad(p, a - 1, 2);
        return true;
    }
    #define DO(w) word(p, w)
    if(DO("frac") || DO("dfrac") || DO("tfrac")) { expr_t *x = arg(p), *y = p->bad ? NULL : arg(p); tpl(e, IT_FRAC, x, y, NULL, NULL); return true; }
    if(DO("sqrt")) {
        blanks(p);
        expr_t *n = NULL;
        if(p->s < p->e && *p->s == '[') { p->s++; n = part(p, UP_SQUARE); }
        expr_t *x = p->bad ? NULL : arg(p);
        if(n) tpl(e, IT_NROOT, n, x, NULL, NULL);
        else tpl(e, IT_SQRT, x, NULL, NULL, NULL);
        return true;
    }
    if(DO("int")) {
        expr_t *lo, *hi;
        limits(p, &lo, &hi);
        if(p->bad || !has_dx(p->s, p->e)) {         /* its sign, and what stands at it */
            put(e, code_of("∫"));
            if(lo) note(e, ND_SUB, lo);
            if(hi) raise(e, hi);
            return true;
        }
        expr_t *x = run(p, UP_DX), *d = m2_new(NULL, 0, false);
        int n = 0, all = dx_at(p->s, p->e, &n);
        if(!all || !d) bad(p, "", 0);
        else {
            lx_t q = { p->s + n, p->s + all, p->depth, false };
            expr_t *y = run(&q, UP_END);
            put_all(d, y);
            m2_free(y);
            p->s += all;
        }
        if(d && d->n == 1 && d->it[0].code == 0x90) { m2_free(d); d = NULL; }
        if(lo && hi) tpl(e, d ? M2_INTLIM : IT_INTEG, x, lo, hi, d);
        else {                                      /* (one limit: a region under it, say) */
            if(!d && (d = m2_new(NULL, 0, false))) put(d, 0x90);
            if(lo || hi) { put(e, code_of("∫")); if(lo) note(e, ND_SUB, lo); if(hi) raise(e, hi); put_all(e, x); put(e, 'd'); put_all(e, d); m2_free(x); m2_free(d); }
            else tpl(e, M2_INT, x, NULL, NULL, d);
        }
        return true;
    }
    if(DO("sum") || DO("prod")) {
        bool const prod = *a == 'p';
        expr_t *lo, *hi, *x = NULL, *var = NULL, *from = NULL;
        limits(p, &lo, &hi);
        int eq = 0;
        while(lo && eq < lo->n && !(lo->it[eq].kind == IT_CHAR && lo->it[eq].code == '=')) eq++;
        if(p->bad || !lo || !hi || eq >= lo->n) {
            put(e, code_of(prod ? "Π" : "Σ"));
            if(lo) note(e, ND_SUB, lo);
            if(hi) raise(e, hi);
            return true;
        }
        var = m2_copy_range(lo, 0, eq);
        from = m2_copy_range(lo, eq + 1, lo->n);
        m2_free(lo);
        blanks(p);
        if(p->s < p->e && *p->s == '{') x = arg(p);
        else {                                      /* all that is multiplied: up to a + or - or = */
            x = m2_new(NULL, 0, false);
            while(x && !p->bad) {
                blanks(p);
                if(p->s >= p->e || strchr("+-=<>,;)}]&", *p->s) || is(p, "\\\\") || is(p, "\\end") || is(p, "\\right") || is(p, "\\rvert") || is(p, "\\leq") || is(p, "\\geq") || is(p, "\\approx")) break;
                bool const round = *p->s == '(';
                if(round) p->s++;
                expr_t *y = round ? part(p, UP_ROUND) : run(p, UP_TERM);
                if(round) put(x, '(');
                put_all(x, y);
                if(round) put(x, ')');
                m2_free(y);
                while(!p->bad && p->s < p->e && (*p->s == '^' || *p->s == '_')) { bool const up = *p->s++ == '^'; y = arg(p); if(y) { if(up) raise(x, y); else note(x, ND_SUB, y); } }
            }
        }
        tpl(e, prod ? M2_PROD : IT_SUM, x, var, from, hi);
        return true;
    }
    if(DO("lim")) {
        expr_t *lo, *hi;
        limits(p, &lo, &hi);
        note(e, ND_LIM, lo ? lo : m2_new(NULL, 0, false));
        m2_free(hi);
        return true;
    }
    if(DO("log")) {
        expr_t *lo, *hi;
        limits(p, &lo, &hi);
        if(p->s < p->e && *p->s == '(' && lo && !hi) { p->s++; expr_t *x = part(p, UP_ROUND); tpl(e, IT_LOGB, lo, x, NULL, NULL); return true; }
        if(lo || hi) {
            letters(e, "log");
            if(lo) note(e, ND_SUB, lo);
            if(hi) raise(e, hi);
            return true;
        }
        p->s = a;
    }
    for(int i = 0; i < FNS; i++) if(DO(fns[i].name)) {
        uint16_t tok = fns[i].tok;
        expr_t *up = NULL;
        blanks(p);
        if(i < 3 && (is(p, "^{-1}(") || is(p, "^{-1} ("))) { tok = (uint16_t)(TOK_ASIN + i); p->s += 5; blanks(p); }
        else if(p->s < p->e && *p->s == '^') { p->s++; up = arg(p); tok = 0; blanks(p); }
        if(tok) {
            if(is(p, "\\left")) { p->s += 5; blanks(p); }
            if(p->s < p->e && *p->s == '(') { p->s++; put(e, tok); return true; }
        }
        if(tok >= TOK_ASIN && tok <= TOK_ATAN) { letters(e, tok == TOK_ASIN ? "sin" : tok == TOK_ACOS ? "cos" : "tan"); up = m2_new(NULL, 0, false); if(up) letters(up, "-1"); }
        else letters(e, fns[i].name);
        if(up) raise(e, up);
        if(p->s < p->e && *p->s != '(' && *p->s != '_' && *p->s != '}') put(e, ' ');
        return true;
    }
    static struct { char const *name; uint8_t nd; } const over[] = { { "bar", ND_BAR }, { "overline", ND_BAR }, { "dot", ND_DOT }, { "ddot", ND_DOTS }, { "underline", ND_LINE }, { "vec", ND_LINE } };
    for(unsigned i = 0; i < sizeof over / sizeof *over; i++) if(DO(over[i].name)) { expr_t *x = arg(p); if(x) note(e, over[i].nd, x); return true; }
    if(DO("lvert")) {
        expr_t *x = run(p, UP_BAR);
        if(!is(p, "\\rvert")) bad(p, "\\lvert", 6);
        else p->s += 6;
        tpl(e, IT_ABS, x, NULL, NULL, NULL);
        return true;
    }
    if(DO("left")) {
        blanks(p);
        if(p->s < p->e && *p->s == '|') {
            p->s++;
            expr_t *x = run(p, UP_BAR);
            if(is(p, "\\right|")) p->s += 7;
            else bad(p, "\\left|", 6);
            tpl(e, IT_ABS, x, NULL, NULL, NULL);
        }
        else if(p->s < p->e && *p->s == '.') p->s++;
        return true;
    }
    if(DO("right")) { blanks(p); if(p->s < p->e && *p->s == '.') p->s++; return true; }
    if(is(p, "begin{")) {
        static char const *const kinds[] = { "bmatrix", "pmatrix", "vmatrix", "matrix" };
        p->s += 6;
        for(int i = 0; i < 4; i++) {
            int const n = (int)strlen(kinds[i]);
            if(is(p, kinds[i]) && p->s + n < p->e && p->s[n] == '}') { p->s += n + 1; grid(p, e, kinds[i], n); return true; }
        }
        int k = 6;
        while(a + k < p->e && a[k - 1] != '}') k++;
        bad(p, a - 1, k + 1);
        return true;
    }
    if(DO("text") || DO("mathrm") || DO("textrm") || DO("operatorname")) { words(p, e); return true; }
    if(DO("mathbf") || DO("boldsymbol") || DO("mathit")) { expr_t *x = arg(p); if(x) put_all(e, x); m2_free(x); return true; }
    if(DO("quad")) { put(e, ' '); return true; }
    if(DO("qquad")) { put(e, ' '); put(e, ' '); return true; }
    if(DO("displaystyle") || DO("limits") || DO("big") || DO("Big")) return true;
    for(int i = 0; i < SIGNS; i++) if(signs[i].name && DO(signs[i].name)) {
        put(e, code_of(signs[i].utf));
        return true;
    }
    while(p->s < p->e && letter(*p->s)) p->s++;
    bad(p, a - 1, (int)(p->s - a) + 1);
    return true;
}
static expr_t *run(lx_t *p, int upto)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e || ++p->depth > 14) { bad(p, "", 0); return e; }
    int sub = -1;                                   /* a ^ was put here: a _ after it goes in front of it */
    while(!p->bad) {
        int n;
        blanks(p);
        if(p->s >= p->e) break;
        char const c = *p->s;
        if(c == '}' || c == '&') { if(upto == UP_END) bad(p, p->s, 1); break; }
        if(c == ']' && upto == UP_SQUARE) break;
        if(c == ')' && upto == UP_ROUND) break;
        if(upto == UP_DX && dx_at(p->s, p->e, &n)) break;
        if(is(p, "\\\\") || is(p, "\\end{")) { if(upto != UP_CELL && upto != UP_DX && upto != UP_TERM) bad(p, "\\\\", 2); break; }
        if(is(p, "\\rvert") || is(p, "\\right|")) { if(upto != UP_BAR && upto != UP_TERM && upto != UP_DX) bad(p, p->s, 6); break; }
        if(e->n > 500) { bad(p, "", 0); break; }
        if(c == '^' || c == '_') {
            p->s++;
            expr_t *x = arg(p);
            if(!x) break;
            if(c == '^') { sub = e->n; raise(e, x); }
            else if(sub >= 0 && sub == e->n - 1 && sub > 0) {       /* x^2_1 is x_1^2 */
                expr_t *up = m2_copy_range(e, sub, e->n);
                m2_delete_range(e, sub, e->n);
                note(e, ND_SUB, x);
                put_all(e, up);
                m2_free(up);
            }
            else note(e, ND_SUB, x);
            continue;
        }
        if(c == '{') { p->s++; expr_t *x = part(p, UP_BRACE); put_all(e, x); m2_free(x); }
        else if(c == '\\') { p->s++; command(p, e); }
        else if(c == '(' && upto == UP_ROUND) { p->s++; put(e, '('); expr_t *x = part(p, UP_ROUND); put_all(e, x); m2_free(x); put(e, ')'); }
        else if((uint8_t)c < 0x80) { p->s++; put(e, c == 'x' ? 0x90 : c == '~' ? ' ' : (uint8_t)c); }
        else {
            char o[4];
            int k;
            p->s += cudb_next(p->s, (int)(p->e - p->s), o, &k);
            for(int i = 0; i < k; i += cudb_char_len(o + i)) put(e, cudb_char_len(o + i) == 2 ? (uint16_t)((uint8_t)o[i] << 8 | (uint8_t)o[i + 1]) : (uint8_t)o[i]);
        }
        if(upto == UP_TERM) break;
    }
    p->depth--;
    return e;
}
expr_t *latex_expr(char const *s, int n)
{
    latex_why[0] = 0;
    if(n <= 0 || n > LATEX_MAX) return NULL;
    lx_t p = { s, s + n, 0, false };
    expr_t *e = run(&p, UP_END);
    if(e && (p.bad || p.s != p.e || !e->n)) { m2_free(e); e = NULL; }
    return e;
}

//--- writing --------------------------------------------------------------------------

typedef struct { char *o; int n, size; bool word, one; } out_t;  /* word: a \name was last, a letter needs a space; one: x_1, and so does a digit */
static void add(out_t *t, char const *s)
{
    if(!*s) return;
    if(((t->word && letter(*s)) || (t->one && (letter(*s) || (*s >= '0' && *s <= '9')))) && t->n < t->size) t->o[t->n++] = ' ';
    t->word = t->one = false;
    for(; *s && t->n < t->size; s++) t->o[t->n++] = *s;
}
static void name(out_t *t, char const *s) { add(t, "\\"); add(t, s); t->word = letter(s[strlen(s) - 1]); }
static void all(out_t *t, expr_t const *e);
static void braces(out_t *t, expr_t const *e) { add(t, "{"); all(t, e); add(t, "}"); t->word = false; }
static void raised(out_t *t, char const *c, expr_t const *e)
{
    add(t, c);
    if(e && e->n == 1 && e->it[0].kind == IT_CHAR && ((e->it[0].code >= '0' && e->it[0].code <= '9') || (e->it[0].code < 0x7f && letter((char)e->it[0].code) && e->it[0].code != 'x'))) { all(t, e); t->one = true; }
    else braces(t, e);
}
static void sign(out_t *t, uint16_t code)
{
    char w[8] = { 0 };
    for(int i = 0; i < FNS; i++) if(fns[i].tok && fns[i].tok == code) {
        if(code >= TOK_ASIN && code <= TOK_ATAN) { name(t, fns[i - 3].name); add(t, "^{-1}("); }
        else { name(t, fns[i].name); add(t, "("); }
        return;
    }
    if(code == 0x90) { add(t, "x"); return; }
    if(code == 'x') { add(t, "\\text{x}"); return; }
    if(code == ' ') { add(t, "\\ "); return; }
    if(code < 0x80 && strchr("{}%$_#&", code)) { w[0] = '\\'; w[1] = (char)code; add(t, w); return; }
    if(code == '|') { name(t, "mid"); return; }
    if(code == '^' || code == '\\' || code == '~') { add(t, "\\text{"); w[0] = (char)code; add(t, w); add(t, "}"); return; }
    if(code >= 0x80) for(int i = 0; i < SIGNS; i++) if(signs[i].name && code_of(signs[i].utf) == code) { name(t, signs[i].name); return; }
    w[g4_utf8(code, w)] = 0;
    add(t, w);
}
static void grid_out(out_t *t, item_t const *it, char const *kind)
{
    int const rows = it->code >> 8, cols = it->code & 255;
    add(t, "\\begin{"); add(t, kind); add(t, "}");
    for(int r = 0; r < rows; r++) for(int c = 0; c < cols; c++) {
        if(c) add(t, "&");
        else if(r) add(t, "\\\\");
        all(t, m2_grid_cell(it, r * cols + c));
    }
    add(t, "\\end{"); add(t, kind); add(t, "}");
}
/* "sin x" or "sin", a power, "x" from item i on: \sin, and how many items its letters are */
static int fn_at(expr_t const *e, int i, char const **w)
{
    if(i && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code < 0x7f && letter((char)e->it[i - 1].code)) return 0;
    for(int f = 0; f < FNS; f++) {
        int k = 0;
        while(fns[f].name[k] && i + k < e->n && e->it[i + k].kind == IT_CHAR && e->it[i + k].code == (uint8_t)fns[f].name[k]) k++;
        if(fns[f].name[k]) continue;
        int const j = i + k + (i + k < e->n && e->it[i + k].kind == IT_POW);
        if(j < e->n && e->it[j].kind == IT_CHAR && e->it[j].code == ' ') { *w = fns[f].name; return k; }
    }
    return 0;
}
static void all(out_t *t, expr_t const *e)
{
    int skip = -1;
    for(int i = 0; e && i < e->n && t->n < t->size; i++) {
        item_t const *it = &e->it[i];
        char const *w;
        int const k = it->kind == IT_CHAR && it->code < 0x7f && letter((char)it->code) ? fn_at(e, i, &w) : 0;
        if(k) { name(t, w); i += k - 1; skip = i + 1 + (e->it[i + 1].kind == IT_POW); continue; }
        if(i == skip) { if(t->n < t->size) t->o[t->n++] = ' '; t->word = t->one = false; continue; }
        switch(it->kind) {
        case IT_CHAR: sign(t, it->code); break;
        case IT_FRAC: name(t, "frac"); braces(t, it->a); braces(t, it->b); break;
        case IT_MIXED: braces(t, it->a); name(t, "frac"); braces(t, it->b); braces(t, it->c); break;
        case IT_SQRT: name(t, "sqrt"); braces(t, it->a); break;
        case IT_NROOT: name(t, "sqrt"); add(t, "["); all(t, it->a); add(t, "]"); braces(t, it->b); break;
        case IT_POW: raised(t, "^", it->a); break;
        case IT_POWB: braces(t, it->a); raised(t, "^", it->b); break;
        case IT_LOGB: name(t, "log"); raised(t, "_", it->a); add(t, "("); all(t, it->b); add(t, ")"); break;
        case IT_ABS: name(t, "lvert"); all(t, it->a); name(t, "rvert"); break;
        case IT_INTEG:
            name(t, "int");
            if(it->b && it->c) { raised(t, "_", it->b); raised(t, "^", it->c); }
            if(t->word) add(t, " ");
            all(t, it->a);
            add(t, "\\,d");
            if(it->d) all(t, it->d); else add(t, "x");
            break;
        case IT_DERIV:
            name(t, "frac");
            add(t, "{d}{d");
            if(it->d) all(t, it->d); else add(t, "x");
            add(t, "}(");
            all(t, it->a);
            add(t, ")");
            if(it->b) { name(t, "mid"); add(t, "_{x="); all(t, it->b); add(t, "}"); }
            break;
        case IT_SUM:
            name(t, it->code == 1 ? "prod" : "sum");
            add(t, "_{"); all(t, it->b); add(t, "="); all(t, it->c); add(t, "}");
            raised(t, "^", it->d);
            braces(t, it->a);
            break;
        case IT_LIM: name(t, "lim"); add(t, "_{"); all(t, it->b); name(t, "to"); all(t, it->c); add(t, "}("); all(t, it->a); add(t, ")"); break;
        case IT_GRID: grid_out(t, it, "bmatrix"); break;
        case IT_NOTE: {
            static char const *const nd[] = { [ND_BAR] = "overline", [ND_DOT] = "dot", [ND_DOTS] = "ddot", [ND_LINE] = "underline", [ND_LIM] = "lim" };
            if(it->code == ND_SUB) raised(t, "_", it->a);
            else if(it->code == ND_DET) { if(it->a && it->a->n) grid_out(t, &it->a->it[0], "vmatrix"); }
            else if(it->code == ND_LIM) { name(t, "lim"); add(t, "_"); braces(t, it->a); }
            else { name(t, nd[it->code]); braces(t, it->a); }
            break;
        }
        default: break;
        }
    }
}
bool latex_write(expr_t const *e, char *out, int size)
{
    out_t t = { out, 0, size - 1, false, false };
    all(&t, e);
    out[t.n] = 0;
    return t.n < size - 1;
}

#ifdef M2_HOST
/* sim --latex: each line of stdin, a formula, as it is drawn (cudb.c math_tree): "?" and what is wrong when it can't be read.
   sim --latex-write: each line in the Notes app's own form -> LaTeX, a tab, whether it reads back as the same thing (tests/latextest.py) */
void math_tree_out(expr_t const *e, char *o, int size);
int latex_cli(void)
{
    static char in[LATEX_MAX + 2], a[8000], b[8000];
    while(fgets(in, sizeof in, stdin)) {
        expr_t *e = latex_expr(in, (int)strcspn(in, "\n"));
        if(!e) { printf("? %s\n", latex_why); continue; }
        math_tree_out(e, a, sizeof a);
        if(!latex_write(e, in, sizeof in)) { puts("? long"); m2_free(e); continue; }
        m2_free(e);
        e = latex_expr(in, (int)strlen(in));        /* (what is written reads as the same formula) */
        b[0] = 0;
        if(e) math_tree_out(e, b, sizeof b);
        printf("%s%s\t%s\n", strcmp(a, b) ? "NOT THE SAME " : "", a, in);
        if(e) m2_free(e);
    }
    return 0;
}
int latex_write_cli(void)
{
    static char in[LATEX_MAX + 2], a[8000], b[8000];
    while(fgets(in, sizeof in, stdin)) {
        expr_t *e = cudb_math(in, (int)strcspn(in, "\n"));
        if(!e) { puts("?"); continue; }
        math_tree_out(e, a, sizeof a);
        bool const fits = latex_write(e, in, sizeof in);
        m2_free(e);
        e = latex_expr(in, (int)strlen(in));
        b[0] = 0;
        if(e) { math_tree_out(e, b, sizeof b); m2_free(e); }
        printf("%s\t%s\n", in, !fits ? "too long" : !strcmp(a, b) ? "same" : b);
    }
    return 0;
}
#endif
