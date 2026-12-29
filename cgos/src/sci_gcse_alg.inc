/* CG100+: GCSE Maths, algebra, sequences, graphs (inside sci_gcse.c; sci.h says how to add a form): GCSE words and GCSE methods only.
   Its fields, equations and calcs, then its groups of forms, listed in GCSE_ALG. Its cases: tests/sci_gcse_alg_cases.py.
   The algebra is the symbolic core's (cas.h); here are the lines a mark scheme pays for. Every root, factor and rearrangement is
   put back into what was typed before it is shown. */

//--- Writing: a tree as a line's text ------------------------------------------------------------------

#define AL_PM S_K1                          /* stands for +- (a square root's two signs) */
#define AL_SQ "\3"
#define SMALL __attribute__((noinline))      /* called: shorter than what they call, put in 100 places */
SMALL static cx ci(int n);
SMALL static bool is0(cx a), is1(cx a), al_neg(cx a), al_pos(cx a);
SMALL static cx x_sub(cx a, cx b), x_add(cx a, cx b), x_mul(cx a, cx b);
static char *wo;
static int wn;
static bool al_dec, al_join;                /* decimals were typed; (y-5)/2 as one fraction */
static char *al_new(void) { static char b[14][220]; static int k; k = (k + 1) % 14; b[k][0] = 0; return b[k]; }
static void w(char const *s) { while(*s && wn < 212) wo[wn++] = *s++; wo[wn] = 0; if(*s) sci_over = true; }
static char al_ch(int s) { return s == AL_X ? 'x' : s < 26 ? (char)m2_shown_letter('A' + s) : s == S_E ? 'e' : s == S_R ? 'r' : s == S_N ? 'n' : '?'; }
static int al_sym(char c) { return c == 'x' || (uint8_t)c == 0x90 ? AL_X : toupper((unsigned char)c) - 'A'; }
static void w_num(int64_t p, int64_t q)
{
    char t[24];
    int64_t r = q;
    while(r % 2 == 0) r /= 2;
    while(r % 5 == 0) r /= 5;
    if(q > 1 && r == 1 && al_dec) { w(sci_n((double)p / q, -8)); return; }
    if(q > 1) w("\1");
    snprintf(t, sizeof t, "%lld", (long long)p);
    w(t);
    if(q > 1) { snprintf(t, sizeof t, "\2%lld\2", (long long)q); w(t); }
}
static void w_e(cx a);
static void al_nd(cx t, cx *n, cx *d);
static bool al_has_sym(cx a, int s) { return !c_free_of(a, s); }
/* a factor to a whole power */
static void w_fac(cx f, int e, bool alone)
{
    char t[12];
    int k = c_type(f);
    int64_t ip, iq;
    if(k == C_POW && !c_rational(c_arg(f, 1), &ip, &iq)) { w_fac(c_arg(f, 0), 1, false); w("\4"); w_e(c_arg(f, 1)); w("\2"); return; }
    bool br = k == C_ADD || k == C_MUL || k == C_POW || (k == C_NUM && e > 1 && c_float(f) != floor(c_float(f)));
    if(br && !(alone && e == 1)) w("(");
    if(k == C_SYM) { char c[2] = { al_ch(c_kind(f)), 0 }; w(c_kind(f) == S_PI ? "\xe6\x4f" : c_kind(f) == S_THETA ? "\xe6\x47" : c); }
    else if(k == C_FN) { w("f("); w_e(c_arg(f, 0)); w(")"); }
    else w_e(f);
    if(br && !(alone && e == 1)) w(")");
    if(e > 1) { snprintf(t, sizeof t, "\4%d\2", e); w(t); }
}
typedef struct { cx f; int e; } fac_t;
static int fac_rank(fac_t const *f) { return c_type(f->f) == C_NUM ? 0 : c_type(f->f) == C_SYM ? (c_kind(f->f) == S_PI ? 1 : c_kind(f->f) == AL_X ? 25 : 2 + c_kind(f->f)) : 60; }
/* a product's side of the fraction bar: number, letters, roots, brackets */
static void w_side(int64_t p, fac_t *f, int n, char const *root)
{
    char t[24];
    int at = wn;
    for(int i = 1; i < n; i++) for(int j = i; j && fac_rank(&f[j]) < fac_rank(&f[j - 1]); j--) { fac_t x = f[j]; f[j] = f[j - 1]; f[j - 1] = x; }
    if(p != 1 || (!n && !*root)) { snprintf(t, sizeof t, "%lld", (long long)p); w(t); }
    int i = 0;
    for(; i < n && fac_rank(&f[i]) < 60; i++) w_fac(f[i].f, f[i].e, false);
    if(wn > at && isdigit((unsigned char)*root)) w(S_X);
    w(root);
    bool alone = n == 1 && p == 1 && !*root;
    for(; i < n; i++) {
        if(wn > at && c_type(f[i].f) == C_POW && c_type(c_arg(f[i].f, 0)) == C_NUM) w(S_X);       /* 8x2^x, not 82^x */
        w_fac(f[i].f, f[i].e, alone);
    }
}
/* a term; plus: with its + in front */
static void w_term(cx t, bool plus)
{
    fac_t top[12], bot[12], rt[2][8];       /* rt: under a root, top and bottom */
    int nt = 0, nb = 0, nr[2] = { 0, 0 }, idx = 0, n = c_type(t) == C_MUL ? c_n(t) : 1;
    int64_t p = 1, q = 1, rn[2] = { 1, 1 };
    bool pm = false, wide = false;
    char const *odd = "";
    for(int i = 0; i < n; i++) {
        cx f = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t a = 1, b = 1, np, nq;
        if(c_type(f) == C_SYM && c_kind(f) == AL_PM) { pm = true; continue; }
        if(c_rational(f, &np, &nq)) { p *= np; q *= nq; continue; }
        if(c_type(f) == C_FLT) { odd = sci_n(c_float(f), -8); wide = true; continue; }
        if(c_type(f) == C_POW && c_rational(c_arg(f, 1), &a, &b)) f = c_arg(f, 0);
        int64_t base;                       /* 2^(2/3) goes under the cube root as a 4 */
        if(a > 1 && a < b && b < 7 && (!idx || idx == b) && c_integer(f, &base) && base > 0 && pow((double)base, (double)a) < 1e6) {
            idx = (int)b;
            while(a--) rn[0] *= base;
        }
        else if(b == 1) { if(a > 0 && nt < 12) top[nt++] = (fac_t){ f, (int)a }; if(a < 0 && nb < 12) bot[nb++] = (fac_t){ f, (int)-a }; }
        else if((a == 1 || a == -1) && (!idx || idx == b) && nr[a < 0] < 8) {
            idx = (int)b;
            int64_t v;
            if(c_integer(f, &v)) rn[a < 0] *= v;
            else for(int j = 0; j < (c_type(f) == C_MUL ? c_n(f) : 1); j++) {       /* the root of 3V/(pi h): one bar */
                cx g = c_type(f) == C_MUL ? c_arg(f, j) : f;
                int64_t u, x;
                int side = a < 0;
                if(c_rational(g, &u, &x)) { rn[side] *= u; rn[!side] *= x; continue; }
                u = 1;
                if(c_type(g) == C_POW && c_integer(c_arg(g, 1), &u)) g = c_arg(g, 0); else u = 1;
                if(u < 0) { u = -u; side = !side; }
                if(nr[side] < 8) rt[side][nr[side]++] = (fac_t){ g, (int)u };
            }
        }
        else {                              /* any other power as it is */
            char *keep = wo, *o = al_new(), u[32];
            int kn = wn;
            wo = o; wn = 0;
            w_fac(f, 1, false);
            snprintf(u, sizeof u, "\4\1%lld\2%lld\2\2", (long long)a, (long long)b);
            w(u);
            wo = keep; wn = kn;
            odd = o;
        }
    }
    bool minus = p < 0;
    if(minus) p = -p;
    if(pm) w("\xe5\xbe"); else if(minus) w("-"); else if(plus) w("+");
    char *root = "";
    if(idx) {
        char *keep = wo;
        root = al_new();
        int kn = wn;
        wo = root; wn = 0;
        if(idx > 2) { char u[3] = { '\xe5', (char)(0xc0 + idx), 0 }; w(u); }
        w("\3");
        bool fr = nr[1] || rn[1] != 1;
        if(fr) w("\1");
        w_side(rn[0], rt[0], nr[0], "");
        if(fr) { w("\2"); w_side(rn[1], rt[1], nr[1], ""); w("\2"); }
        w("\2");
        wo = keep; wn = kn;
    }
    if(*odd) { if(!wide && *root) w(root); root = (char *)odd; }
    if(!nb && !nt && !*root) { w_num(p, q); return; }
    if(q > 1 && al_dec && !nb) {
        int64_t r = q;
        while(r % 2 == 0) r /= 2;
        while(r % 5 == 0) r /= 5;
        if(r == 1) { w_num(p, q); w_side(1, top, nt, root); return; }
    }
    if(nb || q > 1) { w("\1"); w_side(p, top, nt, root); w("\2"); w_side(q, bot, nb, ""); w("\2"); }
    else { bool two = (minus || pm || plus) && nt == 1 && p == 1 && !*root && c_type(top[0].f) == C_ADD && top[0].e == 1; if(two) w("("); w_side(p, top, nt, root); if(two) w(")"); }
}
static int al_main;                         /* the letter whose powers go down (-1: the first there is) */
static int t_deg(cx t, int s)
{
    int n = c_type(t) == C_MUL ? c_n(t) : 1, d = 0;
    for(int i = 0; i < n; i++) {
        cx f = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t a = 1, b = 1;
        if(c_type(f) == C_POW && c_rational(c_arg(f, 1), &a, &b)) f = c_arg(f, 0);
        if(c_type(f) == C_SYM && (s < 0 ? c_kind(f) < S_PI : c_kind(f) == s)) d += (int)(2 * a / b);
    }
    return d;
}
static int t_cmp(cx a, cx b, int m)
{
    int x = t_deg(a, m), y = t_deg(b, m);
    if(x != y) return y - x;
    bool la = cas_has_letter(a), lb = cas_has_letter(b);
    if(la != lb) return la ? -1 : 1;
    x = t_deg(a, -1); y = t_deg(b, -1);
    if(x != y) return y - x;
    for(int s = 0; s < 26; s++) if((x = t_deg(a, s)) != (y = t_deg(b, s))) return y - x;
    return (c_type(a) != C_NUM) - (c_type(b) != C_NUM);
}
/* a sum's terms in the order they are written; the count */
#define AL_NT 28
static int al_tl(cx a, cx *v)
{
    if(c_type(a) != C_ADD) { v[0] = a; return 1; }
    if(c_n(a) > AL_NT) sci_over = true;
    int n = c_n(a) < AL_NT ? c_n(a) : AL_NT, m = al_main >= 0 && !c_free_of(a, al_main) ? al_main : cas_main_symbol(a);
    if(al_main < 0 && c_free_of(a, AL_X)) for(m = 0; m < S_PI && c_free_of(a, m); m++) ;
    for(int i = 0; i < n; i++) { cx t = c_arg(a, i); int j = i; for(; j && t_cmp(t, v[j - 1], m) < 0; j--) v[j] = v[j - 1]; v[j] = t; }
    return n;
}
static bool t_neg(cx t) { cx f = c_type(t) == C_MUL ? c_arg(t, 0) : t; return (c_type(f) == C_NUM || c_type(f) == C_FLT) && c_float(f) < 0 && c_free_of(t, AL_PM); }
static bool al_down;                        /* -2x+5, not 5-2x (y=mx+c) */
static void w_e(cx a)
{
    if(c_type(a) == C_REL) { w_e(c_arg(a, 0)); w(c_kind(a) == R_EQ ? "=" : c_kind(a) == R_LT ? "<" : c_kind(a) == R_GT ? ">" : c_kind(a) == R_LE ? "\x10" : "\x12"); w_e(c_arg(a, 1)); return; }
    if(c_type(a) != C_ADD) { w_term(a, false); return; }
    cx v[AL_NT];
    int n = al_tl(a, v);
    bool root = al_join, i0 = false;
    int64_t l = 1;
    for(int i = 0; i < n; i++) {
        cx f = c_type(v[i]) == C_MUL ? c_arg(v[i], 0) : v[i];
        int64_t p, q, x, y;
        cx bn, bd;
        if(al_join) { al_nd(v[i], &bn, &bd); if(cas_has_letter(bd)) root = false, i0 = true; }
        for(int k = 0; c_type(v[i]) == C_MUL && k < c_n(v[i]); k++) root |= c_type(c_arg(v[i], k)) == C_POW && c_type(c_arg(c_arg(v[i], k), 0)) == C_NUM;
        if(!c_rational(f, &p, &q)) continue;
        for(x = l, y = q; y; ) { int64_t r = x % y; x = y; y = r; }
        l = l / x * q;
    }
    if(root && !i0 && l > 1 && !al_dec) { w("\1"); w_e(x_mul(a, c_int(l))); char t[24]; snprintf(t, sizeof t, "\2%lld\2", (long long)l); w(t); return; }
    int first = 0;
    for(int i = 0; i < n - 1; i++) if(!c_free_of(v[i], AL_PM)) { cx t = v[i]; for(int j = i; j < n - 1; j++) v[j] = v[j + 1]; v[n - 1] = t; break; }      /* -3+-root */
    if(!al_down && c_free_of(v[n - 1], AL_PM) && t_neg(v[0]) && cas_has_letter(a)) for(int i = 1; i < n && !first; i++) if(!t_neg(v[i]) && (n == 2 || c_type(v[i]) != C_NUM)) first = i;
    if(first && n > 2 && t_deg(v[0], -1) > t_deg(v[first], -1)) first = 0;
    w_term(v[first], false);
    for(int i = 0; i < n; i++) if(i != first) w_term(v[i], true);
}
static char const *tx(cx a)                 /* a tree's text (14 at a time) */
{
    char *keep = wo, *o = al_new();
    int kn = wn;
    wo = o; wn = 0;
    w_e(a);
    wo = keep; wn = kn;
    return o;
}
//--- Short names (each saves its bytes 50 times and more) ------------------------------------------------------------

static cx ci(int n) { return c_int(n); }
static bool is0(cx a) { return c_is(a, 0); }
static bool is1(cx a) { return c_is(a, 1); }
static cx x_sub(cx a, cx b) { return cas_expand(c_sub(a, b)); }
static cx x_add(cx a, cx b) { return cas_expand(c_add(a, b)); }
static cx x_mul(cx a, cx b) { return cas_expand(c_mul(a, b)); }
static double al_val(cx a);
static bool al_neg(cx a) { return al_val(a) < 0; }
static bool al_pos(cx a) { return al_val(a) > 0; }
static char const *al_put(char const *cd, char let, char const *with);
static char const *al_br(char const *t);
static char const *al_pw(char const *t);
static char const *txd(cx a);
static char const *txj(cx a);
/* %t a tree's text, %b in brackets where it needs them, %D with the powers going down, %j as one fraction, %h coded text as it is
   shown, %s %c %i */
static char const *al_fmt(char const *f, va_list v)
{
    char *o = al_new();
    int n = 0;
    for(; *f && n < 216; f++) {
        if(*f != '%') { o[n++] = *f; continue; }
        char const *t = "";
        char one[2] = { 0, 0 };
        switch(*++f) {
        case 't': t = tx((cx)va_arg(v, int)); break;
        case 'b': t = tx((cx)va_arg(v, int)); t = f[1] == 4 ? al_pw(t) : al_br(t); break;
        case 'D': t = txd((cx)va_arg(v, int)); break;
        case 'j': t = txj((cx)va_arg(v, int)); break;
        case 'h': t = al_put(va_arg(v, char const *), 0, ""); break;
        case 's': t = va_arg(v, char const *); break;
        case 'c': one[0] = (char)va_arg(v, int); t = one; break;
        case 'i': t = tx(ci(va_arg(v, int))); break;
        default: one[0] = *f; t = one;
        }
        while(*t && n < 216) o[n++] = *t++;
        if(*t) sci_over = true;
    }
    if(*f) sci_over = true;
    o[n] = 0;
    return o;
}
static char const *al_say(char const *f, ...) { va_list v; va_start(v, f); char const *t = al_fmt(f, v); va_end(v); return t; }
static void al_ln(char const *f, ...) { va_list v; va_start(v, f); sci_line("%s", al_fmt(f, v)); va_end(v); }
static char const *txd(cx a) { al_down = true; char const *t = tx(a); al_down = false; return t; }
static char const *txj(cx a) { al_join = true; char const *t = tx(a); al_join = false; return t; }
/* in brackets unless it is one letter or a positive number */
static char const *al_br(char const *t)
{
    if(strspn(t, "0123456789.") == strlen(t) || (strlen(t) == 1 && isalpha((unsigned char)*t))) return t;
    if(*t == 1) { int d = 0; char const *p = t; do { d += *p == 1 ? 2 : *p == 3 || *p == 4 ? 1 : *p == 2 ? -1 : 0; p++; } while(d && *p); if(!*p) return t; }
    char *o = al_new();
    if(snprintf(o, 218, "(%s)", t) >= 218) sci_over = true;
    return o;
}

/* the same before a power: a fraction too, (5/4)^2 */
static char const *al_pw(char const *t)
{
    if(*t != 1) return al_br(t);
    char *o = al_new();
    if(snprintf(o, 218, "(%s)", t) >= 218) sci_over = true;
    return o;
}

//--- Reading ---------------------------------------------------------------------------------------------

static char const *cd_next(char const *p) { uint8_t c = (uint8_t)*p; return p + ((c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0x7f) && p[1] ? 2 : 1); }
static bool cd_let(char const *p) { return isalpha((unsigned char)*p) || (uint8_t)*p == 0x90; }
/* a coded text with a letter (0: none) replaced, and the other letters as they are shown */
static char const *al_put(char const *cd, char let, char const *with)
{
    char *o = al_new();
    int n = 0, sd = 0;
    char const *was = NULL;
    char st[24];                            /* 1: in a fraction's top */
    for(char const *p = cd; *p && n < 214; ) {
        char const *e = cd_next(p);
        if((*p == 1 || *p == 3 || *p == 4) && sd < 24) st[sd++] = *p;
        if(*p == 2 && sd) { if(st[sd - 1] == 1) { st[sd - 1] = 0; o[n++] = 2; was = NULL; p = e; continue; } sd--; }
        if(cd_let(p)) {
            char c = al_ch(al_sym(*p));
            if(let && al_sym(*p) == al_sym(let)) {
                bool num = isdigit((unsigned char)*with) || (*with == 1 && isdigit((unsigned char)with[1]));
                if(num && was && (isalnum((unsigned char)*was) || *was == ')' || *was == 2 || (uint8_t)*was == 0x90)) o[n++] = '\xa9';
                bool pw = *with == 1 && (*e == 4 || ((uint8_t)*e == 0xe5 && (uint8_t)e[1] >= 0xc2 && (uint8_t)e[1] <= 0xc9));     /* x=5/4 in x^2 */
                int d = 0, l = 0;           /* already inside brackets: (2x+3), not ((2x+3)) */
                if(*with == '(' && n && o[n - 1] == '(' && *e == ')') do { d += with[l] == '(' ? 1 : with[l] == ')' ? -1 : 0; l++; } while(d && with[l]);
                if(l && !with[l] && !d) n--, e = cd_next(e);
                n += snprintf(o + n, 216 - n, pw ? "(%s)" : "%s", with);
                if(n > 215) { n = 215; sci_over = true; }
                was = num ? "0" : p;
            }
            else o[n++] = c, was = p;
        }
        else {
            if(was && *was == '0' && was[1] == 0 && (isdigit((unsigned char)*p) || *p == '(')) o[n++] = '\xa9';
            o[n++] = *p;
            if(e == p + 2) o[n++] = p[1];
            was = p;
        }
        p = e;
        if(n >= 214 && *p) sci_over = true;
    }
    o[n] = 0;
    return o;
}
#define al_sh(cd) al_put(cd, 0, "")
static cx al_parse(char const *cd)
{
    char u[224], a[300];
    int n = 0;
    if(cas_error) return 0;
    for(char const *p = cd; *p && n < 220; ) {
        char const *e = cd_next(p);
        if(e == p + 2) { u[n++] = p[0]; u[n++] = p[1]; }
        else u[n++] = *p == 'x' ? '\x90' : (char)toupper((unsigned char)*p);
        p = e;
    }
    u[n] = 0;
    cx r = sci_ascii(u, a, sizeof a) ? cas_parse(a) : 0;
    return cas_error ? 0 : r;
}
static bool al_bad;
static int fn_used;                        /* Functions: which of f, g, h its question used; other forms: 0 */
static bool al_start(void) { fn_used = 0; al_bad = al_dec = al_join = al_down = false; al_main = -1; if(!cas_init(0, 0, 0)) return sci_fail("Not enough memory", NULL); cas_reset(); return true; }
static bool al_cant(char const *what) { al_bad = true; return sci_fail(what, "Check how it is typed: brackets, signs"); }
/* a field; 0: empty, or not readable (al_bad) */
static cx al_in(char sym, char const *name)
{
    char const *cd = sci_alg(sym);
    if(!*cd) return 0;
    if(strchr(cd, '.')) al_dec = true;
    cx r = al_parse(cd);
    if(!r) al_cant(name);
    return r;
}
/* one side of an equation typed without = counts as "= 0" is never assumed: it is asked for */
static bool al_eqn(cx e, char const *name) { return (c_type(e) == C_REL && c_kind(e) == R_EQ) || (!al_bad && sci_fail(name, "needs an = sign (SHIFT, then the ( key)")); }
/* the parts between commas */
static int al_list(char sym, char const *name, cx *v, char const **tt, int max)
{
    static char store[2][9][100];
    static int sk;
    char const *p = sci_alg(sym);
    int n = 0;
    sk ^= 1;
    if(strchr(p, '.')) al_dec = true;
    while(*p && n < max && n < 9) {
        char *t = store[sk][n];
        int k = 0, d = 0;
        while(*p && (d || *p != ',')) {
            char const *e = cd_next(p);
            d += *p == '(' || *p == 3 || *p == 4 ? 1 : *p == 1 ? 2 : *p == ')' || *p == 2 ? -1 : 0;
            while(p < e) t[k++] = *p++;
        }
        t[k] = 0;
        if(*p == ',') p++;
        if(!(v[n] = al_parse(t))) { al_cant(name); return 0; }
        if(tt) tt[n] = t;
        n++;
    }
    return n;
}
static int al_lets(cx a, int *l) { int n = 0; if(!c_free_of(a, AL_X)) l[n++] = AL_X; for(int s = 0; s < S_PI && n < 6; s++) if(s != AL_X && !c_free_of(a, s)) l[n++] = s; return n; }
static double al_at(cx a, int s, double v)  /* its value with one letter set */
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    if(s >= 0) sv[s] = v;
    return cas_eval(a, sv);
}
static double al_val(cx a) { return al_at(a, -1, 0); }
static bool al_zero(cx a) { return is0(a) || is0(cas_expand(a)) || is0(cas_simplify(a)); }

//--- Answers -----------------------------------------------------------------------------------------------

static void al_text(char const *name, char const *cd)
{
    char const *f = sci_flat(cd);
    if(strlen(f) < 58 && os_text_width(OSF_MENU, f) < 350) sci_ans_text(name, f);        /* (the answer's row is one line) */
    else { sci_ans_text(name, "the last line below"); sci_line("%s=%s", name, cd); }
}
/* a value: whole, a short decimal, or rounded with the exact one under it */
static void al_ans(char const *name, cx v)
{
    int64_t p, q;
    char t[44];
    double d = al_val(v);
    if(isnan(d)) { al_text(name, txj(v)); return; }
    if(c_rational(v, &p, &q) && q == 1) { sci_ans_text(name, tx(v)); return; }
    double k = d * 1e4;
    if(fabs(k - round(k)) < 1e-7 && fabs(d) < 1e5) sci_ans(name, d, "", SCI_PLAIN);
    else sci_ans(name, d, "", 0);
    if(c_type(v) == C_FLT) return;
    snprintf(t, sizeof t, "%s exactly", name);
    bool dec = al_dec;
    al_dec = false;
    if(!dec || q == 1) al_text(t, txj(v));
    al_dec = dec;
}

static char const *al_fr(cx a, cx b) { char const *t = tx(a), *u = tx(b); char *o = al_new(); if(snprintf(o, 218, "\1%s\2%s\2", t, u) >= 218) sci_over = true; return o; }

//--- Solving with its lines ------------------------------------------------------------------------------------

/* 2x-6 is 2 and x-3: the number a sum's terms share goes into *g */
static cx al_prim(cx a, int64_t *g)
{
    int64_t p, q, h = 0;
    *g = 1;
    if(c_type(a) != C_ADD) return a;
    for(int i = 0; i < c_n(a); i++) {
        cx t = c_arg(a, i), f = c_type(t) == C_MUL ? c_arg(t, 0) : t;
        if(!c_rational(f, &p, &q)) p = q = 1;
        if(q != 1) return a;
        for(p = llabs(p); p; ) { int64_t r = h % p; h = p; p = r; }
    }
    if(h < 2) return a;
    *g = h;
    return cas_expand(c_div(a, c_int(h)));
}
/* a common denominator as it is written: 2(x-3), not 2x-6 */
static char const *al_dt(cx D)
{
    int64_t g;
    cx p = al_prim(D, &g);
    return g > 1 ? al_say("%i%b", (int)g, p) : tx(D);
}
/* the whole-number and letter denominators of a sum's terms, together: a number times its different brackets */
static cx al_lcd(cx a, cx D)
{
    cx fb[10], out;
    int64_t fe[10], num = 1, p, q, e, g;
    int nf = 0;
    if(c_type(a) == C_REL) return al_lcd(c_arg(a, 1), al_lcd(c_arg(a, 0), D));
    for(int i = 0, k = c_type(D) == C_MUL ? c_n(D) : 1; i < k; i++) {
        cx f = c_type(D) == C_MUL ? c_arg(D, i) : D;
        if(c_rational(f, &p, &q)) { num *= llabs(p); continue; }
        e = 1;
        if(c_type(f) == C_POW && c_integer(c_arg(f, 1), &q)) { e = q; f = c_arg(f, 0); }
        f = al_prim(f, &g);
        for(q = e; q > 0; q--) num *= g;
        if(nf < 10) { fb[nf] = f; fe[nf++] = e; }
    }
    int n = c_type(a) == C_ADD ? c_n(a) : 1;
    for(int i = 0; i < n; i++) {
        cx t = n > 1 ? c_arg(a, i) : a;
        int64_t tq = 1, x, y;
        for(int j = 0, m = c_type(t) == C_MUL ? c_n(t) : 1; j < m; j++) {
            cx f = c_type(t) == C_MUL ? c_arg(t, j) : t;
            if(c_rational(f, &p, &q)) { tq *= q; continue; }
            if(c_type(f) != C_POW || !c_integer(c_arg(f, 1), &e) || e >= 0) continue;
            cx b = al_prim(c_arg(f, 0), &g);
            for(q = e; q < 0; q++) tq *= g;
            int z = 0;
            while(z < nf && c_cmp(fb[z], b) && !(c_type(b) == C_ADD && c_type(fb[z]) == C_ADD && al_zero(c_add(fb[z], b)))) z++;    /* (3-x is x-3 but for its sign) */
            if(z == nf && nf < 10) { fb[nf] = b; fe[nf++] = -e; }
            else if(z < nf && -e > fe[z]) fe[z] = -e;
        }
        for(x = num, y = tq; y; ) { int64_t r = x % y; x = y; y = r; }
        num *= tq / x;
    }
    out = ci(1);                            /* (the brackets first: 3 times (x-1) alone becomes 3x-3) */
    for(int i = 0; i < nf; i++) out = c_mul(out, c_powi(fb[i], (int)fe[i]));
    return c_mul(out, c_int(num));
}
/* t times D with the denominator cancelled: its top *n, and what the top is multiplied by, *m; false: it does not cancel */
static bool al_cancel(cx t, cx D, cx *n, cx *m)
{
    cx d;
    int e0 = cas_error;
    al_nd(t, n, &d);
    *m = cas_exact_div(cas_expand(D), cas_expand(d));
    if(cas_error) { cas_error = e0; *m = 0; }
    return *m != 0;
}
static cx al_times(cx a, cx D)              /* term by term, so that the denominators go */
{
    cx r = ci(0), n, m;
    for(int i = 0, k = c_type(a) == C_ADD ? c_n(a) : 1; i < k; i++) {
        cx t = c_type(a) == C_ADD ? c_arg(a, i) : a;
        r = c_add(r, al_cancel(t, D, &n, &m) ? x_mul(n, m) : x_mul(t, D));
    }
    return cas_expand(r);
}
/* one side, a single fraction, times D: 2(2x+1), x(x-3) */
static char const *al_mult(cx a, cx D)
{
    cx n, m;
    if(c_type(a) == C_ADD || !al_cancel(a, D, &n, &m)) return "";
    if(is1(m)) return tx(n);
    char const *t = al_dt(m);
    if(is1(n)) return t;
    bool num = !cas_has_letter(m);
    if(c_type(m) == C_ADD && *t == '(') t = tx(m);
    char const *u = c_type(n) == C_ADD ? al_br(tx(n)) : tx(n), *v = c_type(m) == C_ADD && !isdigit((unsigned char)*t) ? al_br(t) : t;
    if(num) return al_say("%s%s%s", v, isdigit((unsigned char)*u) ? S_X : "", u);
    return isdigit((unsigned char)*v) ? al_say(isdigit((unsigned char)*u) ? "%s" S_X "%s" : "%s%s", v, u) : al_say("%s%s", u, v);
}
static cx al_r[8];                          /* the roots of the last al_solve */
static int al_nr;
enum { HOW_AUTO, HOW_FACTOR, HOW_FORMULA, HOW_SQUARE };
static void al_root(cx r) { for(int i = 0; i < al_nr; i++) if(!c_cmp(al_r[i], r)) return; if(al_nr < 8) al_r[al_nr++] = r; }
/* a square root's lines: "x=.. or x=.." with decimals */
static void al_two(char const *x, cx a, cx b)
{
    int64_t p, q;
    if(c_rational(a, &p, &q)) al_ln("%s=%t or %s=%t", x, a, x, b);
    else sci_line("%s=%s or %s=%s", x, sci_n(al_val(a), -6), x, sci_n(al_val(b), -6));
}
/* p x^2 + ... = 0 with numbers: its roots; false: none real */
static bool al_quad(cx const *c, int s, int how)
{
    char x[2] = { al_ch(s), 0 };
    cx a = c[2], b = c[1], k = c[0], D = x_sub(c_mul(b, b), c_mul(ci(4), c_mul(a, k)));
    double d = al_val(D);
    int64_t dp, dq;
    cx rt = d >= 0 ? c_sqrt(D) : 0;
    bool whole = rt && c_rational(rt, &dp, &dq);
    cx P = c_add(c_add(c_mul(a, c_powi(c_sym(s), 2)), c_mul(b, c_sym(s))), k);
    if(how != HOW_SQUARE && !(how == HOW_FORMULA) && is0(b)) {
        cx v = c_div(c_neg(k), a);
        al_ln("%s\4""2\2=%t", x, v);
        if(al_neg(v)) { sci_line("A square is never negative: no solutions"); return false; }
        cx r = c_sqrt(v);
        al_ln("%s=\xe5\xbe\3%t\2", x, v);
        al_root(r); if(!is0(r)) al_root(c_neg(r));
        return true;
    }
    if(how == HOW_FACTOR && !whole) { al_ln("It does not factorise: b\4""2\2-4ac=%t is not a square number", D); how = HOW_FORMULA; }
    if(how == HOW_AUTO && !(c_rational(a, &dp, &dq) && c_rational(b, &dp, &dq) && c_rational(k, &dp, &dq))) how = HOW_FORMULA;      /* the factoriser wants fractions */
    if((how == HOW_AUTO && whole) || how == HOW_FACTOR) {
        cx co, f[4], r1 = c_div(c_sub(rt, b), c_mul(ci(2), a)), r2 = c_div(c_sub(c_neg(rt), b), c_mul(ci(2), a));
        int m[4], n = cas_factor_list(P, s, &co, f, m, 4);
        (void)n;
        al_ln("%t=0", cas_factor(P));
        if(n > 1) al_ln("%t=0 or %t=0", f[0], f[1]);
        else al_ln("%t=0", f[0]);
        if(c_cmp(r1, r2)) al_ln("%s=%t or %s=%t", x, r1, x, r2); else al_ln("%s=%t", x, r1);
        al_root(r1); al_root(r2);
        return true;
    }
    if(how == HOW_SQUARE) {
        cx h = c_div(b, c_mul(ci(2), a)), v = cas_expand(c_div(D, c_mul(ci(4), c_mul(a, a))));
        cx sq = c_add(c_sym(s), h), cn = c_div(k, a);
        if(!is1(a)) al_ln("Divide by %t: %t=0", a, cas_expand(c_div(P, a)));
        al_ln("(%D)\4""2\2-%b\4""2\2%s%t=0", sq, al_neg(h) ? c_neg(h) : h, al_neg(cn) ? "" : "+", cn);
        al_ln("(%D)\4""2\2=%t", sq, v);
        if(d < 0) { sci_line("A square is never negative: no solutions"); return false; }
        cx r = c_sqrt(v);
        al_ln("%s=%s\xe5\xbe\3%t\2", x, is0(h) ? "" : tx(c_neg(h)), v);
        al_root(c_sub(r, h)); al_root(c_sub(c_neg(r), h));
        return true;
    }
    al_ln("Formula: %s=\1-b\xe5\xbe\3""b\4""2\2-4ac\2\2""2a\2 with a=%t, b=%t, c=%t", x, a, b, k);
    bool nb = al_neg(b);
    al_ln("%s=\1-%s\xe5\xbe\3%b\4""2\2-4" S_X "%b" S_X "%b\2\2""2" S_X "%b\2", x, nb ? al_br(tx(b)) : tx(b), b, a, k, a);
    if(d < 0) { al_ln("b\4""2\2-4ac=%t is negative: no solutions", D); return false; }
    al_ln("%s=\1%t\xe5\xbe\3%t\2\2%t\2", x, c_neg(b), D, c_mul(ci(2), a));
    al_root(c_div(c_add(c_neg(b), rt), c_mul(ci(2), a)));
    al_root(c_div(c_sub(c_neg(b), rt), c_mul(ci(2), a)));
    if(al_nr == 2) al_two(x, al_r[0], al_r[1]);
    return true;
}
/* L = R for the letter s, numbers beside it: its lines (the equation itself is the caller's), the roots in al_r.
   1: solved; 0: no solutions; 2: every value; -1: can't (sci_fail said why) */
static int al_solve(cx L, cx R, int s, int how)
{
    char x[2] = { al_ch(s), 0 };
    cx D = al_lcd(R, al_lcd(L, ci(1))), c[13];
    char was[220], to[100];
    al_nr = 0;
    al_main = s;
    cx L0 = L, R0 = R;
    snprintf(was, sizeof was, "%s=%s", tx(L), tx(R));
    cx l1, r1;
    if(!is1(D)) { l1 = al_times(L, D); r1 = al_times(R, D); al_ln("Multiply both sides by %s:", al_dt(D));
        char const *p = al_mult(L, D), *q = *p ? al_mult(R, D) : "";
        if(*q && (strchr(p, '(') || strchr(q, '('))) sci_line("%s=%s", p, q);
    }
    else { l1 = cas_expand(L); r1 = cas_expand(R); }
    char const *now = tx(c_rel(R_EQ, l1, r1));
    if(strcmp(now, was)) sci_line("%s", now);
    cx P = x_sub(l1, r1);
    if(is0(P)) {
        sci_line("Both sides are the same: true for every %s", x);
        if(!c_free_of(D, s)) sci_line("But not where you would divide by 0");
        return 2;
    }
    int n = cas_poly(P, s, c, 12);
    if(n < 0) {                             /* a root, or the letter as a power: by its values */
        static double const at[] = { 0.37, 1.71, 2.9, 5.3, 11.7, -0.61, -3.3 };
        int same = 0, seen = 0;
        for(int i = 0; i < 7; i++) {
            double a = al_at(L0, s, at[i]), b = al_at(R0, s, at[i]);
            if(!isfinite(a) || !isfinite(b)) continue;
            seen++;
            same += fabs(a - b) <= 1e-9 * (1 + fabs(a));
        }
        if(seen > 2 && same == seen) {
            sci_line("Simplified, both sides are the same: true for every %s where they have a value", x);
            return 2;
        }
        cx r = cas_solve_numeric(c_rel(R_EQ, L0, R0), s);
        if(!r || cas_error) { cas_error = CAS_OK; g_fail("Can't solve this one\0" "Change the Subject may rearrange it"); return -1; }
        for(int i = 0; i < c_n(r); i++) al_root(c_type(c_arg(r, i)) == C_REL ? c_arg(c_arg(r, i), 1) : c_arg(r, i));
        sci_line("Tried values close in on %s:", x);
        for(int i = 0; i < al_nr; i++) sci_line("%s=%s", x, sci_n(al_val(al_r[i]), -8));
        return al_nr > 0;
    }
    if(n == 0) { al_ln("%t is left: no value of %s works", c_rel(R_EQ, P, ci(0)), x); return 0; }
    for(int i = 0; i <= n; i++) if(isnan(al_val(c[i]))) { g_fail("More than one letter\0" "Two letters need two equations. Or: Change the Subject"); return -1; }
    bool ok = true;
    if(n == 1) {
        cx a = c[1], b = c_neg(c[0]);
        if(al_neg(a)) { a = c_neg(a); b = c_neg(b); }
        now = tx(c_rel(R_EQ, c_mul(a, c_sym(s)), b));
        if(strcmp(now, tx(c_rel(R_EQ, l1, r1)))) sci_line("%s", now);
        cx r = c_div(b, a);
        if(!is1(a)) { char const *f = al_fr(b, a), *g = tx(r); if(strcmp(f, g)) sci_line("%s=%s=%s", x, f, g); else sci_line("%s=%s", x, g); }
        al_root(r);
    }
    else {
        if(al_neg(c[n])) for(int i = 0; i <= n; i++) c[i] = c_neg(c[i]);
        cx g = ci(0);                    /* a common number out */
        int64_t gp = 0, p, q;
        bool ints = true;
        for(int i = 0; i <= n; i++) { ints &= c_rational(c[i], &p, &q) && q == 1; if(ints) for(int64_t v = llabs(p); v; ) { int64_t r = gp % v; gp = v; v = r; } }
        P = ci(0);
        for(int i = 0; i <= n; i++) P = c_add(P, c_mul(c[i], c_powi(c_sym(s), i)));
        now = tx(c_rel(R_EQ, P, ci(0)));
        bool mid = false;
        for(int i = 1; i < n; i++) mid |= !is0(c[i]);
        bool pure = !mid && (n > 2 || how == HOW_AUTO);       /* k^4=81 needs no =0 */
        if(strcmp(now, was) && !pure) sci_line("%s", now);
        if(ints && gp > 1) {
            g = c_int(gp);
            for(int i = 0; i <= n; i++) c[i] = c_div(c[i], g);
            P = cas_expand(c_div(P, g));
            if(!pure) al_ln("Divide by %t: %t=0", g, P);
        }
        if(n == 2) ok = al_quad(c, s, how);
        else if(!mid) {                     /* x^n = k */
            cx v = c_div(c_neg(c[0]), c[n]);
            double d = al_val(v);
            snprintf(to, sizeof to, "%s\4%d\2=%s", x, n, tx(v));
            if(strcmp(to, was)) sci_line("%s", to);
            if(d < 0 && n % 2 == 0) { sci_line("An even power is never negative: no solutions"); ok = false; }
            else {
                cx r = d < 0 ? c_neg(c_pow(c_neg(v), c_rat(1, n))) : c_pow(v, c_rat(1, n));
                al_root(r);
                if(n % 2 == 0) al_root(c_neg(r));
                al_ln("%s=%s%t", x, n % 2 ? "" : "\xe5\xbe", r);
            }
        }
        else {
            cx co, f[12], e0[13];
            int64_t p0, q0;
            int m[12], k, dt = cas_poly(P, s, e0, 12), lo = 0;
            bool surd = false;
            for(int i = 0; i <= dt; i++) surd |= !c_rational(e0[i], &p0, &q0);
            while(surd && lo < dt && is0(e0[lo])) lo++;
            if(surd && (!lo || dt - lo > 2)) { g_fail("Can't solve this one\0" "A root in front of x, and too high a power"); return -1; }
            if(surd) {                      /* x^3-#2x: the factoriser wants fractions, so only x comes out */
                f[0] = c_sym(s); f[1] = ci(0); k = 2;
                for(int i = lo; i <= dt; i++) f[1] = c_add(f[1], c_mul(e0[i], c_powi(c_sym(s), i - lo)));
                al_ln("%b%b=0", c_powi(c_sym(s), lo), f[1]);
            }
            else k = cas_factor_list(P, s, &co, f, m, 12);
            if(k > 1 && !surd) al_ln("%t=0", cas_factor(P));
            for(int i = 0; i < k; i++) {
                cx e[13];
                int dg = cas_poly(f[i], s, e, 12);
                if(dg == 1) { cx r = c_div(c_neg(e[0]), e[1]); al_ln("%t=0: %s=%t", f[i], x, r); al_root(r); }
                else if(dg == 2) { al_ln("%t=0:", f[i]); al_quad(e, s, HOW_AUTO); }
                else {
                    cx r = cas_solve_numeric(c_rel(R_EQ, f[i], ci(0)), s);
                    if(!r || cas_error) { cas_error = CAS_OK; sci_fail("Can't solve this one", NULL); return -1; }
                    for(int j = 0; j < c_n(r); j++) { cx v = c_type(c_arg(r, j)) == C_REL ? c_arg(c_arg(r, j), 1) : c_arg(r, j); sci_line("By trying values: %s=%s", x, sci_n(al_val(v), -8)); al_root(v); }
                }
            }
            ok = al_nr > 0;
        }
    }
    if(!ok) return 0;
    for(int i = 0; i < al_nr; ) {           /* each back in the equation as typed */
        double v = al_val(al_r[i]), a = al_at(L0, s, v), b = al_at(R0, s, v);
        if(!isfinite(a) || !isfinite(b)) { al_ln("%s=%t makes a denominator 0: not a solution", x, al_r[i]); al_r[i] = al_r[--al_nr]; continue; }
        if(fabs(a - b) > 1e-6 * (1 + fabs(a))) { g_fail("Can't solve this one\0" "The answer did not check"); return -1; }
        i++;
    }
    return al_nr > 0;
}
/* an equation in one letter, as typed (cd) */
static int al_solve_eq(cx e, char const *cd, int s, int how)
{
    if(cd) al_ln("%h", cd);
    return al_solve(c_arg(e, 0), c_arg(e, 1), s, how);
}
/* "Then work out": the expression in field sym at the root; true: it was given */
static bool al_then(char sym, int s, cx v, char const *name)
{
    cx w1 = al_in(sym, "Then work out");
    if(!w1) return false;
    char const *cd = sci_alg(sym);
    cx r = cas_subst(w1, s, v);
    cx z = cas_simplify(r);
    al_ln("%h=%s=%t", cd, al_put(cd, al_ch(s), al_br(tx(v))), z);
    al_ans(name, z);
    return true;
}

//--- Expand, factorise, fractions ----------------------------------------------------------------------------------

/* a sum's terms as they are typed: t[i] without its sign */
static int al_split(char const *p, char const **t, int *sg, int max)
{
    static char store[10][220];
    int n = 0, sign = 1;
    while(*p && n < max) {
        char *o = store[n];
        int k = 0, d = 0;
        while(*p == '-' || (uint8_t)*p == 0x87 || *p == '+' || *p == ' ') { if(*p == '-' || (uint8_t)*p == 0x87) sign = -sign; p++; }
        while(*p && (d || (*p != '+' && *p != '-' && (uint8_t)*p != 0x87) || (k && (uint8_t)o[k - 1] == 0xa9))) {
            char const *e = cd_next(p);
            d += *p == '(' || *p == 3 || *p == 4 ? 1 : *p == 1 ? 2 : *p == ')' || *p == 2 ? -1 : 0;
            while(p < e && k < 216) o[k++] = *p++;
        }
        o[k] = 0;
        if(!k) return n;
        t[n] = o; sg[n++] = sign; sign = 1;
    }
    return n;
}
/* a term's brackets (b, a power counts) and the rest of it (m); -1: a division by a bracket: not for here */
static int al_brackets(char const *t, cx *b, cx *m, int max)
{
    char *o = al_new();
    int k = 0, n = 0;
    bool apart = false;                     /* 2x3x, 2(x+1)3: what comes next is multiplied, not written on (23x) */
    for(char const *p = t; *p; ) {
        if((uint8_t)*p == 0xb9) return -1;
        if((uint8_t)*p == 0xa9) { apart = true; p++; continue; }
        if(*p == '(') {
            char *in = al_new();
            int d = 0, j = 0, e = 1;
            do { d += *p == '(' ? 1 : *p == ')' ? -1 : 0; in[j++] = *p++; } while(*p && d);
            in[j] = 0;
            char const *q = p;
            if(*p == 4 && isdigit((unsigned char)p[1]) && p[2] == 2) { e = p[1] - '0'; p += 3; }
            else if(*p == 4) return -1;
            else if((uint8_t)*p == 0xe5 && (uint8_t)p[1] >= 0xc2 && (uint8_t)p[1] <= 0xc9) { e = (uint8_t)p[1] - 0xc0; p += 2; }
            cx v = al_parse(in);
            if(!v) return -1;
            v = cas_expand(v);
            if(c_type(v) != C_ADD) { while(in < in + j && q > p) q--; for(int i = 0; i < e; i++) { if(k + (int)strlen(in) > 200) return -1; k += snprintf(o + k, 216 - k, "%s", in); } continue; }
            if(n + e > max) return -1;
            while(e--) b[n++] = v;
            apart = true;
            continue;
        }
        if(apart && k) o[k++] = '\xa9';
        apart = false;
        char const *e = cd_next(p);
        int d = 0;
        do { d += *p == 1 ? 2 : *p == 3 || *p == 4 || *p == '(' ? 1 : *p == 2 || *p == ')' ? -1 : 0; e = cd_next(p); while(p < e) o[k++] = *p++; } while(d > 0 && *p);
    }
    o[k] = 0;
    *m = k ? al_parse(o) : ci(1);
    return *m ? n : -1;
}
/* every product of two sums, with its sign, one after the other */
static char const *al_prod(cx a, cx b)
{
    cx u[AL_NT], v[AL_NT];
    static char store[2][220];
    static int k;
    int n = al_tl(a, u), m = al_tl(b, v), kn = wn;
    char *keep = wo, *o = store[k ^= 1];
    *o = 0;
    wo = o; wn = 0;
    for(int i = 0; i < n; i++) for(int j = 0; j < m; j++) w_term(c_mul(u[i], v[j]), i || j);
    wo = keep; wn = kn;
    return o;
}
/* a sum of products, as typed, multiplied out with a line for each; 0: can't */
static cx al_expand(char const *cd)
{
    char const *t[10];
    char all[220] = "";
    int sg[10], n = al_split(cd, t, sg, 10), busy = 0;
    cx sum = ci(0);
    for(int i = 0; i < n; i++) {
        cx b[8], m, v;
        int k = al_brackets(t[i], b, &m, 8);
        if(k < 0) {
            if(!(v = al_parse(t[i]))) return 0;
            v = cas_expand(v);
            if(sg[i] < 0) v = cas_expand(c_neg(v));
        }
        else if(!k) {
            v = sg[i] < 0 ? c_neg(m) : m;
            if(strchr(t[i], '(')) { v = cas_expand(v); al_ln("%s%h=%j", sg[i] < 0 ? "-" : "", t[i], v); busy++; }
        }
        else {
            v = b[0];
            for(int j = 1; j < k; j++) {
                cx r = x_mul(v, b[j]);
                char const *l = al_prod(v, b[j]), *z = tx(r);
                al_ln("(%t)(%t)=%s", v, b[j], l);
                if(strcmp(l, z)) sci_line("=%s", z);
                v = r;
            }
            if(sg[i] < 0) m = c_neg(m);
            if(!is1(m)) {
                cx r = x_mul(m, v);
                al_ln("%s(%t)=%s", c_is(m, -1) ? "-" : tx(m), v, al_prod(m, v));
                v = r;
            }
            busy++;
        }
        sum = c_add(sum, v);
        char const *z = txj(v);
        int o = (int)strlen(all);
        if(snprintf(all + o, sizeof all - o, "%s%s", o && *z != '-' ? "+" : "", z) >= (int)sizeof all - o) sci_over = true;
    }
    sum = cas_expand(sum);
    if(cas_error) return 0;
    if(n > 1 && !busy) { if(strcmp(all, tx(sum))) al_ln("=%t", sum); }
    else if(n > 1) { sci_line("Together: %s", all); if(strcmp(all, tx(sum))) al_ln("=%t", sum); }
    return sum;
}
/* the answer beside the one the question prints (field Q) */
static bool al_shown(cx r, char sym)
{
    cx q = al_in(sym, "Printed answer");
    if(al_bad) return false;
    if(!q) return true;
    bool same = al_zero(c_sub(r, q));
    sci_ans_text("As printed", same ? "yes" : "no");
    if(same) al_ln("=%h, as required", sci_alg(sym));
    return true;
}
#define F_ALG(s, n, p) { s, n, NULL, NULL, SF_ALG | SF_EXACT, .ph = p }
#define AL_SHOW F_ALG('Q', "Show that it is", "(if printed)")
static bool al_need(char sym, char const *what) { return *sci_alg(sym) || sci_fail("Not enough values", what); }

static sci_field_t const exp_f[] = { F_ALG('E', "Expression", NULL), AL_SHOW };
/* (16x^8y^4)^(1/2): each part to the power (letters are positive here) */
static void al_frac(cx t, cx *n, cx *d);
static cx al_each(cx a)
{
    int64_t p, q, u, v;
    if(c_type(a) == C_POW && c_rational(c_arg(a, 1), &p, &q) && q > 1 && (c_type(c_arg(a, 0)) == C_MUL || c_type(c_arg(a, 0)) == C_POW) && cas_has_letter(a)) {
        cx b = c_arg(a, 0), r = ci(1);
        for(int i = 0; i < (c_type(b) == C_MUL ? c_n(b) : 1); i++) {
            cx f = c_type(b) == C_MUL ? c_arg(b, i) : b;
            if(c_rational(f, &u, &v) && u < 0) return a;
            r = c_mul(r, c_type(f) == C_POW && c_rational(c_arg(f, 1), &u, &v) ? c_pow(c_arg(f, 0), c_rat(u * p, v * q)) : c_pow(f, c_arg(a, 1)));
        }
        return r;
    }
    if(c_type(a) != C_MUL && c_type(a) != C_ADD) return a;
    cx r = al_each(c_arg(a, 0));
    for(int i = 1; i < c_n(a); i++) r = c_type(a) == C_MUL ? c_mul(r, al_each(c_arg(a, i))) : c_add(r, al_each(c_arg(a, i)));
    return r;
}
/* a root in a bottom of numbers: times the same with its sign turned */
static cx al_rational(cx e)
{
    cx a, b;
    if(cas_has_letter(e)) return 0;
    al_frac(e, &a, &b);
    b = cas_expand(b);
    int64_t p, q;
    if(c_type(b) != C_ADD || c_n(b) != 2) return 0;
    cx o = c_arg(b, 0), s = c_arg(b, 1);
    if(c_rational(s, &p, &q)) { cx t = o; o = s; s = t; }
    if(!c_rational(o, &p, &q) && al_val(o) * al_val(o) < al_val(s) * al_val(s)) { cx t = o; o = s; s = t; }        /* a bottom over 0 */
    cx z = c_sub(o, s), up = x_mul(a, z), dn = x_mul(b, z);
    if(!c_rational(dn, &p, &q)) return 0;
    al_ln("Multiply top and bottom by %t:", z);
    al_ln("=\1%b(%t)\2(%t)(%t)\2", a, z, b, z);
    al_ln("=\1%t\2%t\2", up, dn);
    return cas_expand(c_div(up, dn));
}
static bool expand_calc(void)
{
    if(!al_start() || !al_need('E', "Type the expression")) return false;
    cx e = al_in('E', "Expression");
    if(!e) return false;
    if(c_type(e) == C_REL) return g_fail("That is an equation\0" "Type one side, or use Solve an Equation");
    al_ln("%h", sci_alg('E'));
    cx r = al_expand(sci_alg('E'));
    if(!r) return g_fail("Can't expand this\0" "Try Algebraic Fractions");
    cx z = al_rational(e);
    if(!z && c_cmp(z = al_each(r), r)) al_ln("Each part to the power: %t", z);
    r = z;
    al_text("Expanded", tx(r));
    return al_shown(r, 'Q');
}

static sci_field_t const fac_f[] = { F_ALG('E', "Expression", NULL) };
/* 2^40-1 with no letter: a difference of two squares */
static bool fac_power(char const *cd)
{
    int a, p, b, n = 0;
    if((sscanf(cd, "%d\4%d\2-%d%n", &a, &p, &b, &n) != 3 && sscanf(cd, "%d\4%d\2\x87%d%n", &a, &p, &b, &n) != 3) || cd[n] || p % 2) return false;
    int r = (int)lround(sqrt(b));
    if(r * r != b) return false;
    sci_line("a\4""2\2-b\4""2\2=(a-b)(a+b)");
    al_ln("%h=(%i\4%i\2)\4""2\2-%i\4""2\2=(%i\4%i\2-%i)(%i\4%i\2+%i)", cd, a, p / 2, r, a, p / 2, r, a, p / 2, r);
    char t[60];
    snprintf(t, sizeof t, "(%d\4%d\2-%d)(%d\4%d\2+%d)", a, p / 2, r, a, p / 2, r);
    al_text("Factorised", t);
    double v = pow(a, p / 2);
    if(v < 1e15) { char u[60]; snprintf(u, sizeof u, "%.0f" S_X "%.0f", v - r, v + r); sci_line("=%s", u); }
    if(a % 2 == 0 && r == 1) sci_line("A power of %d is even, so these are odd; they are 2 apart: consecutive odd numbers", a);
    return true;
}
static bool is_square(cx a) { return al_val(c_type(a) == C_MUL ? c_arg(a, 0) : a) >= 0 || (c_type(a) != C_NUM && !(c_type(a) == C_MUL && c_type(c_arg(a, 0)) == C_NUM)); }
static cx al_root_of(cx t)                  /* the root of a term that is a square, else 0 */
{
    int n = c_type(t) == C_MUL ? c_n(t) : 1;
    cx r = ci(1);
    for(int i = 0; i < n; i++) {
        cx f = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t p, q, e;
        if(c_rational(f, &p, &q)) { cx s = p > 0 ? c_sqrt(f) : 0; if(!s || !c_rational(s, &p, &q)) return 0; r = c_mul(r, s); }
        else if(c_type(f) == C_POW && c_integer(c_arg(f, 1), &e) && e > 0 && e % 2 == 0) r = c_mul(r, c_powi(c_arg(f, 0), (int)e / 2));
        else return 0;
    }
    return r;
}
/* a^2-b^2 (or b^2-a^2) in two terms: a and b; false: it is not one */
static bool two_squares(cx p, cx *a, cx *b)
{
    cx v[AL_NT];
    if(al_tl(p, v) != 2) return false;
    int k = t_neg(v[0]);                    /* 49-4x^2 has -4x^2 first */
    *a = al_root_of(v[k]); *b = al_root_of(c_neg(v[!k]));
    return *a && *b && is_square(v[k]);
}
/* how a sum with no common factor splits, said as it is taught */
static void fac_how(cx p, cx out)
{
    char const *pre = is1(out) ? "" : c_is(out, -1) ? "-" : tx(out);      /* 3x^2-12=3(x^2-2^2): the 3 stays on every line */
    cx v[AL_NT], c[3];
    int n = al_tl(p, v), l[6], nl = al_lets(p, l);
    if(n == 2) {
        cx a, b;
        if(two_squares(p, &a, &b)) { al_ln(*pre ? "Difference of two squares: %s(%b\4""2\2-%b\4""2\2)" : "Difference of two squares: %s%b\4""2\2-%b\4""2\2", pre, a, b); return; }
    }
    int64_t a, b, k, q;
    if(n == 3 && nl == 1 && cas_poly(p, l[0], c, 2) == 2 && c_rational(c[2], &a, &q) && q == 1 && c_rational(c[1], &b, &q) && q == 1 && c_rational(c[0], &k, &q) && q == 1) {
        double d = sqrt((double)(b * b - 4 * a * k));
        int64_t s = (int64_t)llround((b + d) / 2), r = b - s;
        if(s * r != a * k) return;
        if(a != 1) sci_line("%lld" S_X "%s=%lld", (long long)a, al_br(tx(c[0])), (long long)(a * k));
        sci_line("Two numbers that multiply to %lld and add to %lld: %lld and %lld", (long long)(a * k), (long long)b, (long long)s, (long long)r);
        if(a != 1) {
            cx x = c_sym(l[0]), t1 = c_add(c_mul(c[2], c_powi(x, 2)), c_mul(c_int(s), x)), t2 = c_add(c_mul(c_int(r), x), c[0]);
            al_down = true;
            char const *z = tx(t2);         /* (on its own line: the calculator and the simulator take a call's arguments in other orders) */
            al_ln(*pre ? "%s(%t%s%s)" : "%s%t%s%s", pre, t1, *z == '-' ? "" : "+", z);
            al_down = false;
        }
        return;
    }
    if(n >= 4) sci_line("Group the terms that share a bracket");
}
/* pi as one more letter for the factoriser: 2 pi r(r+h) */
static cx al_fl(cx p)
{
    int s = 25;
    if(!al_has_sym(p, S_PI)) return cas_factor_letters(p);
    while(s >= 0 && al_has_sym(p, s)) s--;
    if(s < 0) return 0;
    cx r = cas_factor_letters(cas_expand(cas_subst(p, S_PI, c_sym(s))));
    return r ? cas_subst(r, s, c_sym(S_PI)) : 0;
}
static cx al_factor(cx e)                   /* factorised, its lines; 0: can't */
{
    cx p = cas_expand(e), r = al_fl(p), a, b;
    if(!r || cas_error) return 0;
    cx out = ci(1), rest = ci(1);
    int n = c_type(r) == C_MUL ? c_n(r) : 1, br = 0;
    for(int i = 0; i < n; i++) {
        cx f = c_type(r) == C_MUL ? c_arg(r, i) : r, g = c_type(f) == C_POW ? c_arg(f, 0) : f;
        if(c_type(g) == C_ADD) { rest = c_mul(rest, f); br += c_type(f) == C_POW ? 2 : 1; } else out = c_mul(out, f);
    }
    rest = cas_expand(rest);
    if(br && br <= 2 && al_neg(out) && !cas_has_letter(out) && two_squares(cas_expand(c_neg(rest)), &a, &b)) {      /* 49-4x^2=7^2-(2x)^2 */
        out = c_neg(out); rest = cas_expand(c_neg(rest));
        r = c_mul(out, c_mul(c_sub(a, b), c_add(a, b))); br = 2;
    }
    else if(br == 1 && two_squares(rest, &a, &b)) { r = c_mul(out, c_mul(c_sub(a, b), c_add(a, b))); br = 2; }     /* x^6-9 */
    if(!is1(out) && br) al_ln("Common factor %t: %s%b", out, c_is(out, -1) ? "-" : tx(out), rest);
    if(br > 1) { fac_how(rest, out); al_ln("=%t", r); }
    return r;
}
static bool factor_calc(void)
{
    if(!al_start() || !al_need('E', "Type the expression")) return false;
    char const *cd = sci_alg('E');
    if(fac_power(cd)) return true;
    cx e = al_in('E', "Expression");
    if(!e) return false;
    if(c_type(e) == C_REL) return g_fail("That is an equation\0" "Solve an Equation factorises it");
    if(is0(e) && strpbrk(cd, "Rr")) return g_fail("It comes to 0\0" "R and r are the same letter here");    /* pi R^2-pi r^2 */
    if(!cas_has_letter(e)) return g_fail("No letters here\0" "A number's factors: HCF and LCM, Primes");
    al_ln("%h", cd);
    cx r = al_factor(e);
    if(!r) return g_fail("Can't factorise this\0" "Only powers with whole numbers");
    if(c_type(r) == C_ADD) { sci_ans_text("It does not factorise", tx(r)); sci_line("No common factor, no difference of two squares, no two numbers that fit"); }
    else al_text("Factorised", tx(r));
    return true;
}

/* top and bottom of a product */
static void al_nd(cx t, cx *n, cx *d)
{
    *n = *d = ci(1);
    int k = c_type(t) == C_MUL ? c_n(t) : 1;
    for(int i = 0; i < k; i++) {
        cx f = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t p, q, e;
        if(c_rational(f, &p, &q)) { *n = c_mul(*n, c_int(p)); *d = c_mul(*d, c_int(q)); }
        else if(c_type(f) == C_POW && c_rational(c_arg(f, 1), &e, &q) && e < 0) *d = c_mul(*d, c_pow(c_arg(f, 0), c_rat(-e, q)));
        else *n = c_mul(*n, f);
    }
}
/* the same of any expression, whole-number fractions in a sum too */
static void al_frac(cx t, cx *n, cx *d)
{
    t = cas_together(t);
    al_nd(t, n, d);
    if(c_type(*n) != C_ADD) return;
    cx D = al_lcd(*n, ci(1));
    if(!is1(D)) { *n = al_times(*n, D); *d = c_mul(*d, D); }
}
static cx al_fac0(cx p) { p = cas_expand(p); cx r = cas_has_letter(p) ? al_fl(p) : p; return r ? r : p; }
static sci_field_t const frac_f[] = { F_ALG('E', "Expression", NULL), AL_SHOW };
static bool frac_calc(void)
{
    char const *t[6];
    int sg[6];
    if(!al_start() || !al_need('E', "Type the expression")) return false;
    char const *cd = sci_alg('E');
    cx e = al_in('E', "Expression");
    if(!e) return false;
    if(c_type(e) == C_REL) return g_fail("That is an equation\0" "Use Solve an Equation");
    al_ln("%h", cd);
    cx sd = al_rational(e);
    if(sd) { al_text("One fraction", txj(sd)); return al_shown(sd, 'Q'); }
    char was[220] = "";
    cx one = cas_together(e), n, d;
    al_frac(one, &n, &d);
    int k = al_split(cd, t, sg, 6);
    if(k == 1) {                            /* cancel, multiply, divide */
        cx a, b;
        cx v = al_parse(t[0]);
        al_nd(v, &a, &b);
        if(!cas_has_letter(b)) al_frac(v, &a, &b);          /* (x+1)/3: not a third in the top */
        cx fa = al_fac0(a), fb = al_fac0(b), g = cas_exact_div(cas_expand(b), cas_expand(d));
        if(strchr(t[0], '\xb9')) sci_line("Dividing by a fraction: turn it upside down and multiply");
        bool cut = g && !is1(g) && !c_is(g, -1);
        if(cut || c_type(fa) == C_MUL || c_type(fb) == C_MUL) {
            sci_line("Factorise the top and the bottom:");
            sci_line("=%s", al_fr(fa, fb));
        }
        if(cut) al_ln("Cancel %t:", al_fac0(g));
    }
    else {
        cx D = ci(1), top = ci(0), nn[6], dd[6];
        for(int i = 0; i < k; i++) {
            cx v = al_parse(t[i]);
            if(!v) return al_cant("Expression");
            al_frac(v, &nn[i], &dd[i]);
            if(sg[i] < 0) nn[i] = c_neg(nn[i]);
            /* a denominator that is not factorised hides what is shared: x^2-4 and x+2 */
            cx f = al_fac0(dd[i]);
            cx inv = ci(1);
            for(int j = 0; j < (c_type(f) == C_MUL ? c_n(f) : 1); j++) inv = c_mul(inv, c_pow(c_type(f) == C_MUL ? c_arg(f, j) : f, ci(-1)));
            D = al_lcd(inv, D);
        }
        al_ln("Common denominator: %s", al_dt(D));
        cx Dx = cas_expand(D);
        char up[220] = "";
        for(int i = 0; i < k; i++) {
            cx m = cas_exact_div(Dx, cas_expand(dd[i]));
            if(!m) return sci_fail("Can't do these fractions", NULL);
            cx mf = al_fac0(m), nx;
            if(t_neg(mf)) { mf = c_neg(mf); m = c_neg(m); nn[i] = c_neg(nn[i]); sg[i] = -sg[i]; }       /* 2/(3-x) over x-3 */
            nx = cas_expand(nn[i]);
            int o = (int)strlen(up);
            bool neg = c_type(nx) != C_ADD && t_neg(nx);
            if(neg) nx = c_neg(nx);
            bool minus = neg || (sg[i] < 0 && c_type(nx) == C_ADD);
            if(minus && !neg) nx = cas_expand(c_neg(nx));
            char const *a1 = is1(nx) && !is1(mf) ? "" : c_type(nx) == C_ADD ? al_br(tx(nx)) : tx(nx), *a2 = is1(mf) ? "" : c_type(mf) == C_ADD ? al_br(tx(mf)) : tx(mf);
            bool first = !cas_has_letter(mf) || (c_type(mf) != C_ADD && c_type(mf) != C_MUL && c_type(nx) == C_ADD);     /* 4(x-1), x(x-1) */
            if(snprintf(up + o, sizeof up - o, "%s%s%s%s", minus ? "-" : o ? "+" : "", first ? a2 : a1, isdigit((unsigned char)*(first ? a1 : a2)) && *a1 && *a2 ? S_X : "", first ? a1 : a2) >= (int)sizeof up - o) sci_over = true;
            top = c_add(top, c_mul(nn[i], m));
        }
        al_ln("=\1%s\2%s\2", up, al_dt(D));
        sci_line("The top:");
        cx r = al_expand(up);
        if(!r || !al_zero(c_sub(r, top))) return sci_fail("Can't do these fractions", NULL);
        cx f = al_fac0(r);
        snprintf(was, sizeof was, "%s", al_say("\1%t\2%s\2", r, al_dt(D)));
        sci_line("=%s", was);
        if(c_cmp(f, r) && !al_zero(c_sub(Dx, cas_expand(d)))) al_ln("=\1%t\2%s\2", f, al_dt(D));
    }
    n = cas_expand(n); d = cas_expand(d);
    char const *s = is1(d) ? tx(n) : al_fr(n, d);
    if(strcmp(s, was)) sci_line("=%s", s);
    al_text("One fraction", s);
    if(!is1(d)) { cx nf = al_fac0(n), df = al_fac0(d); if((c_cmp(nf, n) || c_cmp(df, d)) && (c_type(df) == C_MUL || c_type(nf) == C_MUL || c_type(df) == C_POW || c_type(nf) == C_POW)) al_text("Factorised", al_fr(nf, df)); }
    return al_shown(one, 'Q');
}

//--- Change the subject -------------------------------------------------------------------------------------------------

static int al_occ(cx a, int s)
{
    if(c_type(a) == C_SYM) return c_kind(a) == s;
    int k = 0;
    if(c_type(a) == C_NUM || c_type(a) == C_FLT) return 0;
    for(int i = 0; i < c_n(a); i++) k += al_occ(c_arg(a, i), s);
    return k;
}
static bool al_eqline(cx L, cx R) { al_ln("%j=%j", L, R); return true; }
/* L=R rearranged to s=...: its lines, the other side in *out (AL_PM in it: both signs) */
static bool al_subject(cx L, cx R, int s, cx *out)
{
    cx L0 = L, R0 = R;
    al_main = s;
    for(int step = 0; step < 16 && !cas_error; step++) {
        if(!al_occ(L, s)) { cx t = L; L = R; R = t; if(!step && al_occ(L, s)) al_eqline(L, R); }
        int in = al_occ(L, s), out_ = al_occ(R, s);
        if(!in) return g_fail("That letter is not there\0" "Choose a letter of the formula");
        if(c_type(L) == C_SYM && !out_) break;
        cx D = al_lcd(R, al_lcd(L, ci(1)));
        if(in == 1 && !out_ && !al_has_sym(D, s)) {     /* undo what was done to it last */
            if(c_type(L) == C_ADD) {
                cx rest = ci(0), t = 0;
                for(int i = 0; i < c_n(L); i++) if(al_occ(c_arg(L, i), s)) t = c_arg(L, i); else rest = c_add(rest, c_arg(L, i));
                sci_line(c_type(rest) != C_ADD && t_neg(rest) ? "Add %s to both sides:" : "Subtract %s from both sides:", tx(c_type(rest) != C_ADD && t_neg(rest) ? c_neg(rest) : rest));
                L = t; R = c_sub(R, rest);
            }
            else if(c_type(L) == C_MUL) {
                cx k = ci(1), f = 0, a, b;
                for(int i = 0; i < c_n(L); i++) if(al_occ(c_arg(L, i), s)) f = c_arg(L, i); else k = c_mul(k, c_arg(L, i));
                int64_t p, q;
                if(c_type(f) == C_POW && c_rational(c_arg(f, 1), &p, &q) && p < 0) {        /* it is in the denominator */
                    cx g = c_pow(c_arg(f, 0), c_rat(-p, q));
                    al_ln("Multiply both sides by %t:", g);
                    L = c_mul(R, g); R = k;
                    if(c_type(R) == C_MUL || c_type(k) == C_NUM) { al_nd(k, &a, &b); if(!is1(b)) { L = c_mul(L, b); R = a; } }
                    if(c_type(L) == C_ADD) L = cas_factor_letters(L);
                }
                else {
                    al_nd(k, &a, &b);
                    if(!is1(b)) { al_ln("Multiply both sides by %t:", b); L = c_mul(a, f); R = c_type(R) == C_ADD ? x_mul(R, b) : c_mul(R, b); }
                    else { al_ln("Divide both sides by %t:", k); L = f; R = c_div(R, k); }
                }
            }
            else if(c_type(L) == C_POW) {
                int64_t p, q;
                cx b = c_arg(L, 0);
                if(!al_occ(b, s) || !c_rational(c_arg(L, 1), &p, &q)) return g_fail("Can't rearrange this\0" "The letter is in a power");
                if(p < 0) { sci_line("Turn both sides upside down:"); R = c_div(ci(1), R); L = c_pow(b, c_rat(-p, q)); }
                else if(q > 1) { sci_line(q == 2 ? "Square both sides:" : q == 3 ? "Cube both sides:" : "Raise both sides to the power %d:", (int)q); L = c_powi(b, (int)p); R = c_powi(R, (int)q); }
                else {
                    sci_line(p == 2 ? "Square root of both sides:" : p == 3 ? "Cube root of both sides:" : "Take the root, power %d, of both sides:", (int)p);
                    L = b;
                    R = c_pow(c_type(R) == C_ADD ? cas_together(R) : R, c_rat(1, p));
                    if(p % 2 == 0) R = c_mul(c_sym(AL_PM), R);
                }
            }
            else return sci_fail("Can't rearrange this", NULL);
            al_eqline(L, R);
            continue;
        }
        /* the letter is there twice, or on both sides: no fractions, no brackets, all of it on one side */
        if(!is1(D)) { al_ln("Multiply both sides by %t:", D); L = al_times(L, D); R = al_times(R, D); al_eqline(L, R); continue; }
        cx l1 = cas_expand(L), r1 = cas_expand(R), c[4];
        int n = cas_poly(x_sub(l1, r1), s, c, 3);
        if(n < 0) {                         /* a root with the letter in it: square, when it is alone */
            cx a = c_type(L) == C_POW ? L : 0, b = c_type(R) == C_POW ? R : 0;
            int64_t p, q;
            if((a && c_rational(c_arg(a, 1), &p, &q) && q == 2) || (b && c_rational(c_arg(b, 1), &p, &q) && q == 2)) {
                sci_line("Square both sides:");
                L = c_powi(L, 2); R = c_powi(R, 2);
                al_eqline(L, R);
                continue;
            }
            return g_fail("Can't rearrange this\0" "The letter is under a root and outside it");
        }
        if(c_cmp(l1, L) || c_cmp(r1, R)) { char const *was = tx(c_rel(R_EQ, L, R)); if(strcmp(was, tx(c_rel(R_EQ, l1, r1)))) { sci_line("Multiply out the brackets:"); al_eqline(l1, r1); } }
        if(n == 0) return g_fail("That letter cancels\0" "Choose another letter");
        if(n > 2 || (n == 2 && !is0(c[1]))) return g_fail("Can't rearrange this\0" "The letter is there squared and not squared");
        cx a = c[n], b = c_neg(c[0]), pw = c_powi(c_sym(s), n);
        cx v[2][AL_NT];
        int na = al_tl(a, v[0]), nb = al_tl(b, v[1]), neg = 0;
        for(int i = 0; i < na; i++) neg += t_neg(v[0][i]) ? 1 : -1;
        for(int i = 0; i < nb && !is0(b); i++) neg += t_neg(v[1][i]) ? 1 : -1;
        if(na == 1 ? t_neg(a) : neg > 0) { a = c_neg(a); b = c_neg(b); }
        a = cas_expand(a); b = cas_expand(b);
        al_ln("%t on one side, the rest on the other:", pw);
        al_eqline(x_mul(a, pw), b);
        if(c_type(a) == C_ADD) { al_ln("Take %t out as a factor:", pw); al_ln("%t(%t)=%t", pw, a, b); }
        if(!is1(a)) { al_ln("Divide both sides by %t:", a); }
        L = pw;
        R = is1(a) ? b : c_div(b, a);
        if(!is1(a)) { char t[220]; snprintf(t, sizeof t, "\1%s\2%s\2", tx(b), tx(a)); al_ln("%t=%s", pw, t); }
        if(!is1(a) && c_type(a) != C_NUM && cas_exact_div(b, a)) { R = cas_together(R); al_eqline(L, R); }
    }
    if(cas_error || c_type(L) != C_SYM) return sci_fail("Can't rearrange this", NULL);
    int l[6];
    long u, w;
    if(al_has_sym(R, AL_PM) && al_lets(R, l) == 1) {        /* 3 root(y^2)/5: 3y/5, and the ratio */
        double sv[S_COUNT], z[3];
        for(int i = 0; i < 3; i++) { memset(sv, 0, sizeof sv); sv[AL_PM] = 1; sv[l[0]] = i + 1; z[i] = cas_eval(R, sv); }
        if(z[0] > 0 && fabs(z[1] - 2 * z[0]) < 1e-9 * z[1] && fabs(z[2] - 3 * z[0]) < 1e-9 * z[2] && n_frac(z[0], &u, &w)) {
            R = c_mul(c_sym(AL_PM), c_mul(c_rat(u, w), c_sym(l[0])));
            al_eqline(L, R);
            sci_line("So %c : %c=%ld : %ld when both are more than 0", al_ch(s), al_ch(l[0]), u, w);
        }
    }
    /* checked with numbers for the other letters */
    static double const pick[4][6] = { { 1.37, 2.71, 5.3, 3.19, 7.1, 4.3 }, { 9.7, 3.1, 1.9, 2.3, 1.1, 1.7 }, { 0.31, 8.3, 0.7, 5.9, 2.9, 0.9 }, { 23.0, 1.3, 11.9, 0.37, 0.19, 6.1 } };
    int good = 0;
    for(int k = 0; k < 4; k++) for(int g = 1; g >= -1; g -= 2) {
        double sv[S_COUNT];
        for(int i = 0; i < S_COUNT; i++) sv[i] = pick[k][(i * 5 + i / 6) % 6] + 0.01 * i;
        sv[S_PI] = 3.14159265358979; sv[AL_PM] = g;
        double v = cas_eval(R, sv);
        if(!isfinite(v)) continue;
        sv[s] = v;
        double x = cas_eval(L0, sv), y = cas_eval(R0, sv);
        if(isfinite(x) && isfinite(y)) { if(fabs(x - y) < 1e-7 * (1 + fabs(x))) good++; else if(al_has_sym(R, AL_PM) || g > 0) good -= al_has_sym(L0, s) && (al_occ(L0, s) + al_occ(R0, s)) ? 100 : 0; }
    }
    if(good < 1 && good > -100 * 8 && good != 0) good = 0;
    if(good <= 0 && good != 0) return g_fail("Can't rearrange this\0" "The answer did not check");
    if(!good) sci_check("Not checked with numbers");
    *out = R;
    return true;
}
static sci_field_t const subj_f[] = { F_ALG('E', "Formula", "(with its = sign)"), F_ALG('L', "Make the subject", "(a letter)") };
static bool subject_calc(void)
{
    if(!al_start() || !al_need('E', "Type the formula") || !al_need('L', "Which letter is to be the subject?")) return false;
    cx e = al_in('E', "Formula"), l = al_in('L', "Make the subject"), r;
    if(!e || !l) return false;
    if(!al_eqn(e, "The formula")) return false;
    if(c_type(l) != C_SYM) return g_fail("Make the subject\0" "needs one letter");
    al_ln("%h", sci_alg('E'));
    int s = c_kind(l);
    if(!al_subject(c_arg(e, 0), c_arg(e, 1), s, &r)) return false;
    char x[2] = { al_ch(s), 0 };
    al_text(x, txj(r));
    if(al_has_sym(r, AL_PM)) sci_check("A length, a time or a speed: only the + sign");
    return true;
}

//--- Equations ------------------------------------------------------------------------------------------------------------

/* the one letter of an equation (-1: none or more, said why) */
static int al_one(cx e)
{
    int l[6], n = al_lets(e, l);
    if(n == 1) return l[0];
    if(!n) g_fail("No letter to find\0" "Type the equation with its letter");
    else g_fail("More than one letter\0" "One equation finds one. Or: Change the Subject");
    return -1;
}
static void al_name(char *t, int size, int s, int i, int n) { if(n > 1) snprintf(t, size, "%c, %s", al_ch(s), i == 0 ? "1st" : i == 1 ? "2nd" : i == 2 ? "3rd" : "next"); else snprintf(t, size, "%c", al_ch(s)); }
/* the roots found, as answers; pos: only the ones above 0 */
static bool al_roots(int s, bool pos)
{
    char t[16];
    int n = 0, k = 0;
    for(int i = 0; i < al_nr; i++) n += !pos || al_pos(al_r[i]);
    if(!n) return g_fail("No positive solution\0" "Look at the working, or choose any number");
    for(int i = 0; i < al_nr; i++) {
        if(pos && al_val(al_r[i]) <= 0) { sci_line("%c=%s can't be: it must be more than 0", al_ch(s), al_dec ? sci_n(al_val(al_r[i]), -6) : tx(al_r[i])); continue; }
        al_name(t, sizeof t, s, k++, n);
        al_ans(t, al_r[i]);
    }
    return true;
}
static bool al_none(int k, int s)           /* what al_solve said when there is no list of roots */
{
    char t[24];
    if(k < 0) return false;
    snprintf(t, sizeof t, "True for every %c", al_ch(s));
    sci_ans_text("Solutions", k == 2 ? t : "none");
    if(!fn_used && *sci_alg('W')) sci_check("Not used: Then work out");
    return true;
}
static sci_field_t const eq_f[] = {
    F_ALG('E', "Equation", NULL),
    { 'M', "Method", .opts = "Choose for me|Factorise|Quadratic formula|Completing the square" },
    { 'P', "The answer is", .opts = "Any number|Positive (a length)" },
    F_ALG('W', "Then work out", "(empty: nothing)"),
};
static bool eq_calc(void)
{
    if(!al_start() || !al_need('E', "Type the equation")) return false;
    cx e = al_in('E', "Equation");
    if(!e || !al_eqn(e, "The equation")) return false;
    int s = al_one(e);
    if(s < 0) return false;
    int k = al_solve_eq(e, sci_alg('E'), s, sci_opt('M'));
    if(k != 1) return al_none(k, s);
    if(!al_roots(s, sci_opt('P'))) return false;
    for(int i = 0; i < al_nr; i++) if(!sci_opt('P') || al_pos(al_r[i])) { al_then('W', s, al_r[i], "Then"); if(al_bad) return false; }
    /* (d +- root e)/f, as some questions ask */
    int64_t p, q, d, z, h;
    cx mid = al_nr == 2 ? cas_expand(c_div(c_add(al_r[0], al_r[1]), ci(2))) : 0;
    if(!mid || c_rational(al_r[0], &p, &q) || !c_rational(mid, &d, &z)) return true;
    cx v = cas_expand(c_powi(c_sub(al_r[0], mid), 2));
    if(!c_rational(v, &p, &q)) return true;
    for(int64_t f = z; f < 1000; f += z) if(p * f * f % q == 0) {
        h = p * f * f / q;
        sci_line("As \1d\xe5\xbe\3""e\2\2""f\2: d=%lld, e=%lld, f=%lld", (long long)(d * f / z), (long long)h, (long long)f);
        break;
    }
    return true;
}

/* two linear equations a x + b y = c: elimination */
static bool lin2(cx const *e, int x, int y, cx *vx, cx *vy, char const *n1, char const *n2, char const *const *typed)
{
    cx a[2], b[2], c[2];
    char const *nm[2] = { n1, n2 };
    int m = al_main;
    for(int i = 0; i < 2; i++) {
        cx D = al_lcd(e[i], ci(1)), P = al_times(c_sub(c_arg(e[i], 0), c_arg(e[i], 1)), al_lcd(c_sub(c_arg(e[i], 0), c_arg(e[i], 1)), ci(1))), k[2], z[2];
        (void)D;
        if(cas_poly(P, x, k, 1) < 0 || cas_poly(k[0], y, z, 1) < 0) return false;
        a[i] = cas_poly(P, x, k, 1) == 1 ? k[1] : ci(0);
        cx r = k[0];
        b[i] = cas_poly(r, y, z, 1) == 1 ? z[1] : ci(0);
        c[i] = c_neg(z[0]);
        if(isnan(al_val(a[i])) || isnan(al_val(b[i])) || isnan(al_val(c[i]))) return false;
        cx L = c_add(c_mul(a[i], c_sym(x)), c_mul(b[i], c_sym(y)));
        char o[120];
        snprintf(o, sizeof o, "%s=%s", tx(L), tx(c[i]));
        if(!typed || strcmp(o, typed[i])) sci_line("%s: %s", nm[i], o);
    }
    cx det = c_sub(c_mul(a[0], b[1]), c_mul(a[1], b[0]));
    if(is0(det)) return g_fail("No single solution\0" "The two lines are parallel, or the same");
    *vx = c_div(c_sub(c_mul(c[0], b[1]), c_mul(c[1], b[0])), det);
    *vy = c_div(c_sub(c_mul(a[0], c[1]), c_mul(a[1], c[0])), det);
    /* the letter that needs the smaller multipliers goes */
    if(!is0(a[0]) && !is0(a[1]) && !is0(b[0]) && !is0(b[1])) {
        double A = fabs(al_val(c_mul(a[0], a[1]))), B = fabs(al_val(c_mul(b[0], b[1])));
        if(fabs(al_val(a[0])) == fabs(al_val(a[1]))) A = 0;
        if(fabs(al_val(b[0])) == fabs(al_val(b[1]))) B = 0;
        bool gx = A < B;
        cx *g = gx ? a : b;
        int64_t p = llabs((int64_t)al_val(g[0])), q = llabs((int64_t)al_val(g[1])), u = p, v = q;
        while(v) { int64_t r = u % v; u = v; v = r; }
        if(!u) u = 1;
        cx f[2] = { c_int(q / u), c_int(p / u) }, L[2], R[2];
        for(int i = 0; i < 2; i++) {
            L[i] = x_mul(f[i], c_add(c_mul(a[i], c_sym(x)), c_mul(b[i], c_sym(y))));
            R[i] = x_mul(f[i], c[i]);
            if(!is1(f[i])) al_ln("%s" S_X "%t: %t=%t", nm[i], f[i], L[i], R[i]);
        }
        bool add = (al_neg(g[0])) != (al_neg(g[1]));
        al_ln("%s: %t=%t", add ? "Add them" : "Subtract them", cas_expand(add ? c_add(L[0], L[1]) : c_sub(L[0], L[1])), cas_expand(add ? c_add(R[0], R[1]) : c_sub(R[0], R[1])));
        int s1 = gx ? y : x, s2 = gx ? x : y;
        cx v1 = gx ? *vy : *vx, v2 = gx ? *vx : *vy, k1 = gx ? a[0] : b[0], o1 = gx ? b[0] : a[0];
        al_ln("%c=%t", al_ch(s1), v1);
        cx t = c_mul(k1, c_sym(s2));
        char const *pt = tx(c_mul(o1, v1));
        al_ln("Put it into %s: %t%s%s=%t", n1, t, *pt == '-' ? "" : "+", pt, c[0]);
        al_ln("%c=%t", al_ch(s2), v2);
    }
    else { al_ln("%c=%t", al_ch(x), *vx); al_ln("%c=%t", al_ch(y), *vy); }
    al_main = m;
    return true;
}
static int al_deg2(cx e, int x, int y)      /* the greatest total degree of a polynomial in two letters, -1: none */
{
    cx P = x_sub(c_arg(e, 0), c_arg(e, 1)), a[5], b[5];
    int d = 0, n = cas_poly(P, x, a, 4);
    if(n < 0) return -1;
    for(int i = 0; i <= n; i++) {
        if(is0(a[i])) continue;
        int m = cas_poly(a[i], y, b, 4);
        if(m < 0) return -1;
        if(m + i > d) d = m + i;
    }
    return d;
}
static sci_field_t const sim_f[] = {
    F_ALG('E', "Equation 1", NULL), F_ALG('F', "Equation 2", NULL), F_ALG('X', "Both true at x", "(if the question says)"),
};
static bool sim_calc(void)
{
    if(!al_start() || !al_need('E', "Type both equations") || !al_need('F', "Type both equations")) return false;
    cx e[2] = { al_in('E', "Equation 1"), 0 }, at;
    if(!e[0] || !al_eqn(e[0], "Equation 1") || !(e[1] = al_in('F', "Equation 2")) || !al_eqn(e[1], "Equation 2")) return false;
    char const *cd[2] = { sci_alg('E'), sci_alg('F') };
    al_ln("(1) %h", cd[0]);
    al_ln("(2) %h", cd[1]);
    if((at = al_in('X', "Both true at x"))) {
        cx y[2];
        for(int i = 0; i < 2; i++) {
            if(c_type(c_arg(e[i], 0)) != C_SYM || c_kind(c_arg(e[i], 0)) != 'Y' - 'A') return g_fail("Can't do these at one x\0" "Type both as y=...");
            y[i] = cas_expand(cas_subst(c_arg(e[i], 1), AL_X, at));
            al_ln("(%i) at x=%t: %s=%t", i + 1, at, al_put(cd[i], 'x', al_br(tx(at))), y[i]);
        }
        al_ln("The y is the same: %t=%t", y[0], y[1]);
        cx P = x_sub(y[1], y[0]), v[AL_NT], l = ci(0), k = ci(0);
        int n = al_tl(P, v), lt[6], nl = al_lets(P, lt);
        for(int i = 0; i < n; i++) if(cas_has_letter(v[i])) l = c_add(l, v[i]); else k = c_sub(k, v[i]);
        if(!nl) return g_fail("Nothing to find\0" "Solve them without an x");
        cx ls = c_type(l) == C_ADD ? c_arg(l, 0) : l;
        if(t_neg(ls) && (c_type(l) != C_ADD || t_neg(c_arg(l, 1)))) { l = c_neg(l); k = c_neg(k); }
        if(al_val(y[1]) != al_val(y[1]) || c_cmp(l, y[0])) al_ln("%t=%t", l, k);
        if(nl > 1) { al_ans(sci_flat(tx(l)), k); return true; }
        int g = al_solve(l, k, lt[0], HOW_AUTO);
        if(g != 1) return al_none(g, lt[0]);
        for(int i = 0; i < al_nr; i++) { char t[24]; al_name(t, sizeof t, lt[0], i, al_nr); al_ans(t, al_r[i]); }
        return true;
    }
    int l[6], n = 0;
    for(int s = 0; s < S_PI; s++) if((al_has_sym(e[0], s) || al_has_sym(e[1], s)) && n < 6) l[n++] = s;
    if(n > 1 && l[1] == AL_X) { int t = l[0]; l[0] = l[1]; l[1] = t; }
    if(n != 2) return sci_fail(n < 2 ? "Only one letter" : "Too many letters", n < 2 ? "Use Solve an Equation" : "Two equations find two letters");
    int d0 = al_deg2(e[0], l[0], l[1]), d1 = al_deg2(e[1], l[0], l[1]);
    cx dn[2] = { 0, 0 };                    /* y=6/x is xy=6 */
    for(int i = 0; i < 2; i++) {
        if((i ? d1 : d0) >= 0) continue;
        cx x = al_lcd(e[i], ci(1)), t = c_rel(R_EQ, al_times(c_arg(e[i], 0), x), al_times(c_arg(e[i], 1), x));
        int d = cas_has_letter(x) ? al_deg2(t, l[0], l[1]) : -1;
        if(d < 0) return g_fail("Can't solve these\0" "Only lines and curves with squares");
        al_ln("(%i) times %s: %t", i + 1, al_dt(x), t);
        e[i] = t; dn[i] = x;
        if(i) d1 = d; else d0 = d;
    }
    if(d0 == 1 && d1 == 1 && !dn[0] && !dn[1]) {
        cx x, y;
        char ty[2][120];
        for(int i = 0; i < 2; i++) snprintf(ty[i], sizeof ty[0], "%s", al_sh(cd[i]));
        if(!lin2(e, l[0], l[1], &x, &y, "(1)", "(2)", (char const *[]){ ty[0], ty[1] })) return sci_failed() ? false : sci_fail("Can't solve these", NULL);
        char t[2] = { al_ch(l[0]), 0 };
        al_ans(t, x);
        t[0] = al_ch(l[1]);
        al_ans(t, y);
        return true;
    }
    /* a letter alone in one (the line first), put into the other */
    int from = -1, v = 0;
    cx ex = 0;
    for(int pass = 0; pass < 3 && !ex; pass++) for(int i = 0; i < 2 && !ex; i++) for(int j = 1; j >= 0 && !ex; j--) {
        if((i ? d1 : d0) != 1 && pass < 2) continue;
        cx c[2], P = x_sub(c_arg(e[i], 0), c_arg(e[i], 1));
        if(cas_poly(P, l[j], c, 1) != 1 || cas_has_letter(c[1])) continue;
        if(!pass && !is1(c[1]) && !c_is(c[1], -1)) continue;
        ex = cas_expand(c_neg(c_div(c[0], c[1]))); from = i; v = l[j];
    }
    if(!ex) return g_fail("Can't solve these\0" "One of them must be a line");
    int u = v == l[0] ? l[1] : l[0], o = 1 - from;
    al_main = u;
    al_ln("From (%i): %c=%j", from + 1, al_ch(v), ex);
    cx L = cas_subst(c_arg(e[o], 0), v, ex), R = cas_subst(c_arg(e[o], 1), v, ex);
    sci_line("Put it into (%d): %s", o + 1, al_put(cd[o], al_ch(v), al_br(txj(ex))));
    int k = al_solve(cas_expand(L), cas_expand(R), u, HOW_AUTO);
    if(k < 0) return false;
    if(k != 1) { if(k == 0) sci_line("The line and the curve do not meet"); return al_none(k, u); }
    for(int i = 0; i < al_nr; i++) {
        cx w1 = cas_simplify(cas_subst(ex, u, al_r[i]));
        for(int j = 0; j < 2; j++) if(dn[j] && al_zero(cas_subst(cas_subst(dn[j], u, al_r[i]), v, w1))) return g_fail("Can't solve these\0" "A denominator would be 0");
        char t[24], a[80];
        int64_t p, q;
        bool rat = c_rational(al_r[i], &p, &q);
        sci_line("%c=%s: %c=%s=%s", al_ch(u), rat ? tx(al_r[i]) : sci_n(al_val(al_r[i]), -6), al_ch(v), rat ? al_put(txj(ex), al_ch(u), al_br(tx(al_r[i]))) : txj(ex), rat ? tx(w1) : sci_n(al_val(w1), -6));
        snprintf(t, sizeof t, al_nr > 1 ? "%s solution" : "Solution", i ? "2nd" : "1st");
        if(rat) { snprintf(a, sizeof a, "%c=%s, %c=%s", al_ch(u), tx(al_r[i]), al_ch(v), tx(w1)); al_text(t, a); }
        else { snprintf(t, sizeof t, "%s: %c", i ? "2nd" : "1st", al_ch(u)); sci_ans(t, al_val(al_r[i]), "", 0); snprintf(t, sizeof t, "%s: %c", i ? "2nd" : "1st", al_ch(v)); sci_ans(t, al_val(w1), "", 0); }
    }
    return true;
}

//--- Inequalities -----------------------------------------------------------------------------------------------------------

typedef struct { cx lo, hi; bool lo_in, hi_in; } iv_t;      /* lo, hi 0: no end */
static double iv_lo(iv_t const *i) { return i->lo ? al_val(i->lo) : -INFINITY; }
static double iv_hi(iv_t const *i) { return i->hi ? al_val(i->hi) : INFINITY; }
static iv_t gr[8];                          /* for the number line */
static int ngr;
static char const *iv_text(iv_t const *i, char x)
{
    char *o = al_new();
    if(i->lo && i->hi && !c_cmp(i->lo, i->hi)) snprintf(o, 218, "%c=%s", x, tx(i->lo));
    else if(i->lo && i->hi) snprintf(o, 218, "%s%s%c%s%s", tx(i->lo), i->lo_in ? "\x10" : "<", x, i->hi_in ? "\x10" : "<", tx(i->hi));
    else if(i->lo) snprintf(o, 218, "%c%s%s", x, i->lo_in ? "\x12" : ">", tx(i->lo));
    else if(i->hi) snprintf(o, 218, "%c%s%s", x, i->hi_in ? "\x10" : "<", tx(i->hi));
    else snprintf(o, 218, "every %c", x);
    return o;
}
static char const *iv_all(iv_t const *v, int n, char x)
{
    char *o = al_new();
    for(int i = 0; i < n; i++) { int k = (int)strlen(o); snprintf(o + k, 218 - k, "%s%s", i ? " or " : "", iv_text(&v[i], x)); }
    return o;
}
/* a typed inequality as its two-sided parts: "-2<3x+1<=7" is two */
static int in_rels(char const *cd, char const **part, int *rel, int max)
{
    static char store[8][100];
    static int k;
    int n = 0, d = 0, j = 0;
    char *o = store[k = (k + 1) & 7];
    for(char const *p = cd; ; ) {
        int r = *p == '<' ? R_LT : *p == '>' ? R_GT : *p == 0x10 ? R_LE : *p == 0x12 ? R_GE : *p == '=' ? R_EQ : -1;
        if(!*p || (r >= 0 && !d)) {
            o[j] = 0;
            part[n] = o;
            if(!*p) return n;
            if(n == max) return -1;
            rel[n++] = r;
            o = store[k = (k + 1) & 7]; j = 0; p++;
            continue;
        }
        char const *e = cd_next(p);
        d += *p == '(' || *p == 3 || *p == 4 ? 1 : *p == 1 ? 2 : *p == ')' || *p == 2 ? -1 : 0;
        while(p < e && j < 98) o[j++] = *p++;
    }
}
static int flip(int r) { return r == R_LT ? R_GT : r == R_GT ? R_LT : r == R_LE ? R_GE : r == R_GE ? R_LE : r; }
static char const *rl(int r) { return r == R_LT ? "<" : r == R_GT ? ">" : r == R_LE ? "\x10" : r == R_GE ? "\x12" : "="; }
/* L rel R in s: where it is true; the count, -1: can't */
static int in_solve(cx L, int rel, cx R, int s, iv_t *out)
{
    char x = al_ch(s);
    al_main = s;
    cx D = al_lcd(R, al_lcd(L, ci(1))), c[4];
    if(cas_has_letter(D)) { g_fail("Can't solve this one\0" "The letter is in a denominator"); return -1; }
    char const *was = tx(c_rel(rel, L, R)), *now;
    if(!is1(D)) al_ln("Multiply both sides by %t:", D);
    L = al_times(L, D); R = al_times(R, D);
    now = tx(c_rel(rel, L, R));
    if(strcmp(now, was)) sci_line("%s", now);
    cx P = x_sub(L, R);
    int n = cas_poly(P, s, c, 3);
    for(int i = 0; i <= n; i++) if(isnan(al_val(c[i]))) n = -1;
    if(n < 0 || n > 2) { g_fail("Can't solve this one\0" "One letter, and at most its square"); return -1; }
    if(n == 0) {
        double d = al_val(P);
        bool yes = rel == R_LT ? d < 0 : rel == R_GT ? d > 0 : rel == R_LE ? d <= 0 : d >= 0;
        if(yes) out[0] = (iv_t){ 0 };
        return yes;
    }
    if(n == 1) {
        cx a = c[1], b = c_neg(c[0]);
        bool neg = al_neg(a), both = al_has_sym(R, s) && !al_has_sym(L, s);
        if(neg && both) { a = c_neg(a); b = c_neg(b); rel = flip(rel); neg = false; }       /* 7<2x: read from the right */
        now = tx(c_rel(rel, c_mul(a, c_sym(s)), b));
        if(strcmp(now, was)) sci_line("%s", now);
        if(!is1(a)) { if(neg) { rel = flip(rel); al_ln("Divide by %t: a minus turns the sign round", a); } b = c_div(b, a); al_ln("%c%s%t", x, rl(rel), b); }
        bool in = rel == R_LE || rel == R_GE;
        out[0] = rel == R_LT || rel == R_LE ? (iv_t){ 0, b, false, in } : (iv_t){ b, 0, in, false };
        return 1;
    }
    if(al_neg(c[2])) { P = c_neg(P); rel = flip(rel); for(int i = 0; i < 3; i++) c[i] = c_neg(c[i]); }
    P = cas_expand(P);
    now = tx(c_rel(rel, P, ci(0)));
    if(strcmp(now, was)) sci_line("%s", now);
    sci_line("First where it is 0:");
    al_nr = 0;
    bool real = al_quad(c, s, HOW_AUTO), out_side = rel == R_GT || rel == R_GE, in = rel == R_GE || rel == R_LE;
    if(!real) { sci_line("The curve never meets 0: it is always above"); if(out_side) out[0] = (iv_t){ 0 }; return out_side; }
    if(al_nr == 1) {
        if(rel == R_GE) { out[0] = (iv_t){ 0 }; return 1; }
        if(rel == R_LT) return 0;
        if(rel == R_LE) { out[0] = (iv_t){ al_r[0], al_r[0], true, true }; return 1; }
        out[0] = (iv_t){ 0, al_r[0], false, false }; out[1] = (iv_t){ al_r[0], 0, false, false };
        return 2;
    }
    cx a = al_r[0], b = al_r[1];
    if(al_val(a) > al_val(b)) { cx t = a; a = b; b = t; }
    sci_line(out_side ? "The curve is a U: above 0 outside the two values" : "The curve is a U: below 0 between the two values");
    if(!out_side) { out[0] = (iv_t){ a, b, in, in }; return 1; }
    out[0] = (iv_t){ 0, a, false, in }; out[1] = (iv_t){ b, 0, in, false };
    return 2;
}
static int iv_and(iv_t const *a, int na, iv_t const *b, int nb, iv_t *out)
{
    int n = 0;
    for(int i = 0; i < na; i++) for(int j = 0; j < nb && n < 6; j++) {
        double l1 = iv_lo(&a[i]), l2 = iv_lo(&b[j]), h1 = iv_hi(&a[i]), h2 = iv_hi(&b[j]);
        iv_t r;
        r.lo = l1 >= l2 ? a[i].lo : b[j].lo; r.lo_in = l1 > l2 ? a[i].lo_in : l1 < l2 ? b[j].lo_in : a[i].lo_in && b[j].lo_in;
        r.hi = h1 <= h2 ? a[i].hi : b[j].hi; r.hi_in = h1 < h2 ? a[i].hi_in : h1 > h2 ? b[j].hi_in : a[i].hi_in && b[j].hi_in;
        double l = iv_lo(&r), h = iv_hi(&r);
        if(l < h || (l == h && r.lo_in && r.hi_in)) out[n++] = r;
    }
    return n;
}
static sci_field_t const in_f[] = {
    F_ALG('E', "Inequality", "(TOOLS has < \x10 > \x12)"), F_ALG('F', "And a 2nd one", "(empty: only one)"),
    { 'W', "The letter is", .opts = "Any number|A whole number" },
};
static bool in_calc(void)
{
    if(!al_start() || !al_need('E', "Type the inequality")) return false;
    iv_t v[8] = { { 0 } };
    int nv = 1, s = -1;
    ngr = 0;
    for(int k = 0; k < 2; k++) {
        char const *cd = sci_alg(k ? 'F' : 'E'), *pt[4];
        int rel[3], n;
        if(!*cd) continue;
        cx a[4];
        n = in_rels(cd, pt, rel, 3);
        if(n < 1 || rel[0] == R_EQ) return sci_fail(k ? "And a 2nd one" : "Inequality", "needs a sign < or >: TOOLS has them");
        if(strchr(cd, '.')) al_dec = true;
        al_ln("%h", cd);
        for(int i = 0; i <= n; i++) {
            if(!(a[i] = al_parse(pt[i]))) return al_cant(k ? "And a 2nd one" : "Inequality");
            int l[6], c = al_lets(a[i], l);
            for(int j = 0; j < c; j++) { if(s >= 0 && l[j] != s) return g_fail("Two letters\0" "For x and y together: Region of Inequalities"); s = l[j]; }
        }
        if(s < 0) return sci_fail("No letter to find", NULL);
        for(int i = 0; i < n; i++) {
            iv_t o[4], z[8];
            if(n > 1 && !(c_type(a[i]) == C_SYM || c_type(a[i + 1]) == C_SYM)) al_ln("%t%s%t:", a[i], rl(rel[i]), a[i + 1]);
            int m = in_solve(a[i], rel[i], a[i + 1], s, o);
            if(m < 0) return false;
            nv = iv_and(v, nv, o, m, z);
            memcpy(v, z, sizeof v);
        }
    }
    char x = al_ch(s);
    if(!nv) { sci_ans_text("Solutions", "none"); return true; }
    char const *all = iv_all(v, nv, x);
    sci_line("So %s", all);
    al_text("Solution", all);
    memcpy(gr, v, sizeof gr);
    ngr = nv;
    if(sci_opt('W')) {
        char t[60] = "";
        double lo = iv_lo(&v[0]), hi = iv_hi(&v[nv - 1]);
        if(nv > 1 || (isinf(lo) && isinf(hi))) sci_ans_text("Whole numbers", "no first or last");
        else {
            double a = ceil(lo - 1e-9), b = floor(hi + 1e-9);
            if(!v[0].lo_in && fabs(a - lo) < 1e-9) a++;
            if(!v[0].hi_in && fabs(b - hi) < 1e-9) b--;
            if(a == 0) a = 0;               /* ceil(-0.5) is -0 */
            if(b == 0) b = 0;
            if(a > b) sci_ans_text("Whole numbers", "none");
            else {
                if(isinf(a)) snprintf(t, sizeof t, "%.0f, %.0f, %.0f, ... (down)", b, b - 1, b - 2);
                else if(isinf(b)) snprintf(t, sizeof t, "%.0f, %.0f, %.0f, ... (up)", a, a + 1, a + 2);
                else for(double q = a; q <= b; q++) {
                    int o = (int)strlen(t);
                    if(o > 44) { snprintf(t, sizeof t, "%.0f, %.0f, ..., %.0f", a, a + 1, b); break; }
                    snprintf(t + o, sizeof t - o, "%s%.0f", o ? ", " : "", q);
                }
                sci_ans_text("Whole numbers", t);
                if(!isinf(a)) sci_ans("Smallest", a, "", SCI_PLAIN);
                if(!isinf(b)) sci_ans("Greatest", b, "", SCI_PLAIN);
            }
        }
    }
    for(int i = 0; i < nv; i++) {
        iv_t const *g = &v[i];
        char const *a = g->lo_in ? "filled" : "open", *b = g->hi_in ? "filled" : "open";
        if(g->lo && g->hi) al_ln("Number line: %s circle at %t, %s circle at %t, a line between", a, g->lo, b, g->hi);
        else if(g->lo || g->hi) al_ln("Number line: %s circle at %t, an arrow to the %s", g->lo ? a : b, g->lo ? g->lo : g->hi, g->lo ? "right" : "left");
    }
    return true;
}
static void in_graph(void)                  /* the number line */
{
    double a = INFINITY, b = -INFINITY;
    for(int i = 0; i < ngr; i++) for(int e = 0; e < 2; e++) { double z = e ? iv_hi(&gr[i]) : iv_lo(&gr[i]); if(isfinite(z)) { a = fmin(a, z); b = fmax(b, z); } }
    if(!isfinite(a)) a = b = 0;
    double m = fmax(3, (b - a) * 0.4);
    a = floor(a - m); b = ceil(b + m);
    double st = b - a > 60 ? 20 : b - a > 24 ? 5 : b - a > 14 ? 2 : 1;
    sci_axes(a, b, 0, 1, NULL, NULL);
    sci_plot(a, 0.4, b, 0.4, 0);
    for(double x = ceil(a / st) * st; x <= b; x += st) { sci_plot(x, 0.37, x, 0.43, 0); sci_note_at(x - (b - a) * 0.03, 0.27, sci_n(x, -8)); }
    for(int i = 0; i < ngr; i++) {
        double l = iv_lo(&gr[i]), h = iv_hi(&gr[i]);
        double x0 = isfinite(l) ? l : a, x1 = isfinite(h) ? h : b;
        for(int k = -1; k < 2; k++) sci_plot(x0, 0.6 + k * 0.006, x1, 0.6 + k * 0.006, 0x001f);
        if(!isfinite(l)) { sci_plot(a, 0.6, a + (b - a) * 0.03, 0.65, 0x001f); sci_plot(a, 0.6, a + (b - a) * 0.03, 0.55, 0x001f); }
        if(!isfinite(h)) { sci_plot(b, 0.6, b - (b - a) * 0.03, 0.65, 0x001f); sci_plot(b, 0.6, b - (b - a) * 0.03, 0.55, 0x001f); }
        if(isfinite(l)) sci_ring(l, 0.6, gr[i].lo_in);
        if(isfinite(h)) sci_ring(h, 0.6, gr[i].hi_in);
    }
}

/* up to four inequalities in x and y */
static sci_field_t const reg_f[] = { F_ALG('A', "1st inequality", "(TOOLS has < \x10 > \x12)"), F_ALG('B', "2nd", NULL), F_ALG('C', "3rd", "(empty: none)"), F_ALG('D', "4th", "(empty: none)") };
static struct { double a, b, c; bool dash; } rg[6];         /* a x + b y <= c */
static int nrg;
static bool rg_in(double x, double y, int but) { for(int i = 0; i < nrg; i++) if(i != but && rg[i].a * x + rg[i].b * y > rg[i].c + 1e-9) return false; return true; }
/* no point fits them all. A dashed line's own points are out: it is moved in by a little. Lines that are not all parallel have a
   corner when anything is left */
static bool rg_none(void)
{
    double keep[6];
    bool cross = false, any = false;
    for(int i = 0; i < nrg; i++) { keep[i] = rg[i].c; if(rg[i].dash) rg[i].c -= 1e-6 * hypot(rg[i].a, rg[i].b); }
    for(int i = 0; i < nrg; i++) for(int j = 0; j < nrg; j++) {
        double d = rg[i].a * rg[j].b - rg[j].a * rg[i].b;
        if(fabs(d) >= 1e-12) { cross = true; any |= rg_in((rg[i].c * rg[j].b - rg[j].c * rg[i].b) / d, (rg[i].a * rg[j].c - rg[j].a * rg[i].c) / d, -1); }
    }
    if(!cross) for(int i = 0; i < nrg; i++) { double h = rg[i].a * rg[i].a + rg[i].b * rg[i].b; any |= rg_in(rg[i].a * rg[i].c / h, rg[i].b * rg[i].c / h, -1); }
    for(int i = 0; i < nrg; i++) rg[i].c = keep[i];
    return !any;
}
static bool reg_calc(void)
{
    if(!al_start() || !al_need('A', "Type the inequalities")) return false;
    nrg = 0;
    for(int k = 0; k < 4; k++) {
        char const *cd = sci_alg("ABCD"[k]), *pt[4];
        int rel[3], n;
        if(!*cd) continue;
        n = in_rels(cd, pt, rel, 3);
        if(n < 1 || rel[0] == R_EQ) return sci_fail(reg_f[k].name, "needs a sign < or >: TOOLS has them");
        for(int i = 0; i < n && nrg < 6; i++) {
            cx L = al_parse(pt[i]), R = al_parse(pt[i + 1]), P, a[2], b[2], c;
            if(!L || !R) return al_cant(reg_f[k].name);
            P = x_sub(L, R);
            if(cas_poly(P, AL_X, a, 1) < 0 || cas_poly(a[0], 'Y' - 'A', b, 1) < 0) return sci_fail(reg_f[k].name, "must be a line in x and y");
            cx ax = cas_poly(P, AL_X, a, 1) == 1 ? a[1] : ci(0), by = cas_poly(a[0], 'Y' - 'A', b, 1) == 1 ? b[1] : ci(0);
            c = c_neg(b[0]);
            double x = al_val(ax), y = al_val(by), z = al_val(c);
            if(isnan(x + y + z) || (!x && !y)) return sci_fail(reg_f[k].name, "must be a line in x and y");
            int r = rel[i];
            bool dash = r == R_LT || r == R_GT;
            al_ln("%h%s%h: %s line %D", pt[i], rl(r), pt[i + 1], dash ? "dashed" : "solid", c_rel(R_EQ, L, R));
            if(x && y) {
                double y0 = z / y, x0 = z / x;
                if(z) sci_line("through (0, %s) and (%s, 0)", sci_n(y0, -5), sci_n(x0, -5)); else sci_line("through (0, 0) and (%s, %s)", sci_n(fabs(y), -5), sci_n(y > 0 ? -x : x, -5));
            }
            else sci_line(x ? "upright, through (%s, 0)" : "level, through (0, %s)", sci_n(z / (x ? x : y), -5));
            bool le = r == R_LT || r == R_LE;
            if(y) sci_line((y > 0) == le ? "Keep the side below it" : "Keep the side above it"); else sci_line((x > 0) == le ? "Keep the side to the left of it" : "Keep the side to the right of it");
            rg[nrg].a = le ? x : -x; rg[nrg].b = le ? y : -y; rg[nrg].c = le ? z : -z; rg[nrg++].dash = dash;
        }
    }
    int n = 0;
    char t[24];
    if(rg_none()) {
        sci_ans_text("Region R", "none: no point fits them all");
        sci_line("The sides to keep have nothing in common");
        return true;
    }
    for(int i = 0; i < nrg; i++) for(int j = i + 1; j < nrg && n < 8; j++) {
        double d = rg[i].a * rg[j].b - rg[j].a * rg[i].b;
        if(fabs(d) < 1e-12) continue;
        double x = (rg[i].c * rg[j].b - rg[j].c * rg[i].b) / d, y = (rg[i].a * rg[j].c - rg[j].a * rg[i].c) / d;
        if(!rg_in(x, y, -1)) continue;
        char p[44];
        snprintf(p, sizeof p, "(%s, %s)", sci_n(x + 0.0, -5), sci_n(y + 0.0, -5));
        snprintf(t, sizeof t, "Corner %d of R", ++n);
        sci_ans_text(t, p);
    }
    if(!n) sci_ans_text("Region R", "no corners");
    sci_line("R is where every one is true. TOOLS > Graph draws it");
    return true;
}
static void reg_graph(void)
{
    double m = 5;
    for(int i = 0; i < nrg; i++) for(int j = i + 1; j < nrg; j++) {
        double d = rg[i].a * rg[j].b - rg[j].a * rg[i].b;
        if(fabs(d) > 1e-12) { double x = fabs((rg[i].c * rg[j].b - rg[j].c * rg[i].b) / d), y = fabs((rg[i].a * rg[j].c - rg[j].a * rg[i].c) / d); if(x < 100 && y < 100 && rg_in(x, y, -1)) m = fmax(m, fmax(x, y) + 2); }
    }
    for(int i = 0; i < nrg; i++) if(!rg[i].a || !rg[i].b) { double z = fabs(rg[i].c / (rg[i].a ? rg[i].a : rg[i].b)) + 1; if(z < 100) m = fmax(m, z); }
    m = ceil(m);
    sci_axes(-m, m, -m, m, "x", "y");
    sci_plot(0, -m, 0, m, 0x7bef); sci_plot(-m, 0, m, 0, 0x7bef);
    for(int i = -36; i <= 36; i++) for(int j = -22; j <= 22; j++) if(rg_in(i * m / 36.5, j * m / 22.5, -1)) sci_plot(i * m / 36.5, j * m / 22.5, i * m / 36.5 + m / 90, j * m / 22.5, 0x001f);
    for(int i = 0; i < nrg; i++) for(int k = 0; k < 40; k++) {
        if(rg[i].dash && k % 2) continue;
        double u = -m + k * m / 20, v = u + m / 20, a = rg[i].a, b = rg[i].b, c = rg[i].c;
        double p[4] = { u, (c - a * u) / b, v, (c - a * v) / b };
        if(!b || fabs(a) > fabs(b)) { p[1] = u; p[0] = (c - b * u) / a; p[3] = v; p[2] = (c - b * v) / a; }
        if(fabs(p[0]) <= m && fabs(p[1]) <= m && fabs(p[2]) <= m && fabs(p[3]) <= m) sci_plot(p[0], p[1], p[2], p[3], 0);
    }
    for(int i = 0; i < nrg; i++) for(int j = i + 1; j < nrg; j++) {
        double d = rg[i].a * rg[j].b - rg[j].a * rg[i].b, x, y;
        if(fabs(d) < 1e-12) continue;
        x = (rg[i].c * rg[j].b - rg[j].c * rg[i].b) / d; y = (rg[i].a * rg[j].c - rg[j].a * rg[i].c) / d;
        if(rg_in(x, y, -1) && fabs(x) <= m && fabs(y) <= m) sci_dot(x, y, 0);
    }
}

//--- Identity ----------------------------------------------------------------------------------------------------------------

/* two letters whose lines are not both straight, a+b=7 and ab=12, or a=4b and b^2=9: every pair. -1: not that */
static int id_pair(cx const *cp, cx const *cq, int top, int const *l)
{
    cx z[9], c[3], ex = 0;
    int u[6], n = 0, line2 = 0, from = -1, one = -1, v = 0, w1 = 0;
    char const *nm[9];
    for(int i = top; i >= 0; i--) {
        cx d = x_sub(cp[i], cq[i]);
        if(is0(d)) continue;
        int k = al_lets(d, u);
        if(!k || (k == 1 && cas_poly(d, u[0], c, 2) < 2)) return -1;
        if(k == 2 && al_deg2(c_rel(R_EQ, d, ci(0)), l[0], l[1]) == 1) line2++;
        if(k == 1) one = n;
        nm[n] = i > 1 ? al_say("x\4%i\2", i) : i ? "x" : "the numbers";
        z[n++] = d;
    }
    if(n < 2 || line2 > 1) return -1;
    al_nr = 0;
    if(one >= 0) {                          /* b^2=9 first */
        al_lets(z[one], u);
        v = u[0]; w1 = l[0] == v ? l[1] : l[0];
        cas_poly(z[one], v, c, 2);
        if(isnan(al_val(c[2])) || isnan(al_val(c[1])) || isnan(al_val(c[0]))) return -1;
        if(al_neg(c[2])) for(int i = 0; i < 3; i++) c[i] = c_neg(c[i]);
        if(!al_quad(c, v, HOW_AUTO)) return al_none(0, v);
    }
    else {
        for(int i = 0; i < n && !ex; i++) for(int j = 0; j < 2 && !ex; j++)
            if(cas_poly(z[i], l[j], c, 1) == 1 && !cas_has_letter(c[1])) { ex = cas_expand(c_neg(c_div(c[0], c[1]))); from = i; w1 = l[j]; v = l[!j]; }
        if(!ex) return -1;
        int o = !from;
        cx t = cas_expand(cas_subst(z[o], w1, ex));
        if(cas_poly(t, v, c, 2) < 1) return -1;
        al_ln("From %s: %c=%t", nm[from], al_ch(w1), ex);
        sci_line("Put it into %s:", nm[o]);
        al_ln("%t=0", t);
        int g = al_solve(t, ci(0), v, HOW_AUTO);
        if(g != 1) return g < 0 ? 0 : al_none(g, v);
    }
    cx ans[8][2];
    int na = 0;
    for(int r = 0; r < al_nr; r++) {
        cx val = 0;
        bool ok = true;
        for(int i = 0; i < n && !val; i++) { cx t = cas_expand(cas_subst(z[i], v, al_r[r])); if(cas_poly(t, w1, c, 1) == 1 && !cas_has_letter(c[1])) val = cas_expand(c_neg(c_div(c[0], c[1]))); }
        for(int i = 0; i < n && val; i++) ok &= al_zero(cas_subst(cas_subst(z[i], v, al_r[r]), w1, val));
        if(!val || !ok) continue;
        al_ln("%c=%t: %c=%t", al_ch(v), al_r[r], al_ch(w1), val);
        ans[na][0] = v == l[0] ? al_r[r] : val; ans[na++][1] = v == l[0] ? val : al_r[r];
    }
    if(!na) return g_fail("No values make them equal\0" "Check the two sides");
    for(int r = 0; r < na; r++) for(int j = 0; j < 2; j++) { char t[24]; al_name(t, sizeof t, l[j], r, na); al_ans(t, ans[r][j]); }
    if(na > 1) sci_check("Each pair fits: choose the one the question allows");
    return true;
}
static sci_field_t const id_f[] = { F_ALG('E', "Left side", NULL), F_ALG('F', "Right side", NULL) };
static bool id_calc(void)
{
    if(!al_start() || !al_need('E', "Type both sides") || !al_need('F', "Type both sides")) return false;
    cx a = al_in('E', "Left side"), b = al_in('F', "Right side");
    if(!a || !b) return false;
    if(c_type(a) == C_REL || c_type(b) == C_REL) return g_fail("One side in each row\0" "Leave the = sign out");
    al_main = AL_X;
    al_ln("%h = %h", sci_alg('E'), sci_alg('F'));
    cx D = al_lcd(b, al_lcd(a, ci(1)));
    cx p = al_times(a, D), q = al_times(b, D), cp[9], cq[9], v[6];
    int n = cas_poly(p, AL_X, cp, 8), m = cas_poly(q, AL_X, cq, 8), l[6], nl = 0;
    if(n < 0 || m < 0) return g_fail("Can't compare these\0" "Only powers of x");
    for(int s = 0; s < 26 && nl < 6; s++) if(al_has_sym(a, s) || al_has_sym(b, s)) l[nl++] = s;
    al_ln("Multiplied out: %t = %t", p, q);
    int top = n > m ? n : m, found = 0;
    for(int i = n + 1; i <= top; i++) cp[i] = ci(0);
    for(int i = m + 1; i <= top; i++) cq[i] = ci(0);
    if(!nl) {
        bool same = al_zero(c_sub(p, q));
        sci_ans_text("Always equal", same ? "yes, an identity" : "no");
        if(!same) for(int k = 1; k < 9; k++) { double x = al_at(a, AL_X, k), y = al_at(b, AL_X, k); if(fabs(x - y) > 1e-9) { sci_line("x=%d: %s on the left, %s on the right", k, sci_n(x, -8), sci_n(y, -8)); break; } }
        return true;
    }
    for(int i = top; i >= 0; i--) {
        if(is0(cp[i]) && is0(cq[i])) continue;
        char t[20];
        snprintf(t, sizeof t, i > 1 ? "x\4%d\2" : i ? "x" : "Numbers", i);
        al_ln("%s: %t=%t", t, cp[i], cq[i]);
    }
    if(nl == 2) { int r = id_pair(cp, cq, top, l); if(r >= 0) return r; if(cas_error) cas_error = CAS_OK; }
    for(int i = 0; i < nl; i++) v[i] = 0;
    for(int pass = 0; pass < nl + 1; pass++) for(int i = top; i >= 0; i--) {
        cx z = x_sub(cp[i], cq[i]);
        for(int j = 0; j < nl; j++) if(v[j]) z = cas_expand(cas_subst(z, l[j], v[j]));
        int u[6], k = al_lets(z, u);
        if(k != 1 || is0(z)) { if(!k && !is0(z)) { sci_ans_text("Always equal", "never, whatever the letters are"); return true; } continue; }
        cx c[3];
        int dg = cas_poly(z, u[0], c, 2);
        for(int j = 0; j < nl; j++) if(l[j] == u[0]) {
            if(dg == 1) v[j] = c_neg(c_div(c[0], c[1]));
            else if(dg == 2) {              /* a^2=9: the other lines say which, or both */
                bool rest = false;
                for(int o = top; o >= 0 && !rest; o--) { cx c1[2]; rest = o != i && cas_poly(x_sub(cp[o], cq[o]), u[0], c1, 1) == 1; }
                if(rest) continue;
                al_nr = 0;
                if(!al_quad(c, u[0], HOW_AUTO)) return al_none(0, 0);
                if(al_nr > 1) { char t[2] = { al_ch(u[0]), 0 }; al_ans(t, al_r[0]); al_ans(t, al_r[1]); sci_check("Two values fit: choose the one the question allows"); }
                v[j] = al_r[0];
            }
            else continue;
            found++;
            char t[2] = { al_ch(l[j]), 0 };
            al_ln("%s=%t", t, v[j]);
            if(dg == 1 || al_nr == 1) al_ans(t, v[j]);
        }
    }
    cx z = c_sub(p, q);
    for(int j = 0; j < nl; j++) if(v[j]) z = cas_subst(z, l[j], v[j]);
    /* a+2b=1, b-3a=-10: two lines with the same two letters, together */
    for(int i = top; i > 0 && found < nl; i--) for(int o = i - 1; o >= 0 && found < nl; o--) {
        cx e[2], v1, v2;
        char ty[2][120];
        int u[2][6], k[2];
        for(int y = 0; y < 2; y++) {
            cx L = cp[y ? o : i], R = cq[y ? o : i];
            for(int j = 0; j < nl; j++) if(v[j]) { L = cas_expand(cas_subst(L, l[j], v[j])); R = cas_expand(cas_subst(R, l[j], v[j])); }
            e[y] = c_rel(R_EQ, L, R);
            k[y] = al_lets(e[y], u[y]);
            snprintf(ty[y], sizeof ty[0], "%s=%s", tx(L), tx(R));
        }
        if(k[0] != 2 || k[1] != 2 || u[0][0] != u[1][0] || u[0][1] != u[1][1]) continue;
        if(al_deg2(e[0], u[0][0], u[0][1]) != 1 || al_deg2(e[1], u[0][0], u[0][1]) != 1) continue;
        sci_line("(1) %s", ty[0]);
        sci_line("(2) %s", ty[1]);
        if(!lin2(e, u[0][0], u[0][1], &v1, &v2, "(1)", "(2)", (char const *[]){ ty[0], ty[1] })) { if(sci_failed()) return false; continue; }
        for(int j = 0; j < nl; j++) if(l[j] == u[0][0] || l[j] == u[0][1]) {
            char t[2] = { al_ch(l[j]), 0 };
            v[j] = l[j] == u[0][0] ? v1 : v2;
            found++;
            al_ans(t, v[j]);
        }
        /* any other letter from the lines that are left */
        for(int w = top; w >= 0; w--) {
            cx r = x_sub(cp[w], cq[w]), c[2];
            int s[6];
            for(int j = 0; j < nl; j++) if(v[j]) r = cas_expand(cas_subst(r, l[j], v[j]));
            if(al_lets(r, s) != 1 || cas_poly(r, s[0], c, 1) != 1) continue;
            for(int j = 0; j < nl; j++) if(l[j] == s[0] && !v[j]) { char t[2] = { al_ch(l[j]), 0 }; v[j] = c_neg(c_div(c[0], c[1])); al_ln("%s=%t", t, v[j]); al_ans(t, v[j]); found++; }
        }
    }
    z = c_sub(p, q);
    for(int j = 0; j < nl; j++) if(v[j]) z = cas_subst(z, l[j], v[j]);
    if(found < nl) return g_fail("Can't find every letter\0" "The lines give too few equations");
    if(!al_zero(z)) return g_fail("No values make them equal\0" "Check the two sides");
    return true;
}

//--- Functions -----------------------------------------------------------------------------------------------------------------

static char const *fn_cd[4], *fn_inv[4];    /* f, g, h as typed, and what (fg) in (fg)-1 is; their inverses once found */
static char fn_nm[4][4] = { "f", "g", "h" };
static bool fn_nested;
static bool cd_inv(char const **p)          /* the -1 of an inverse */
{
    char const *q = *p;
    if(*q == 4 && (q[1] == '-' || (uint8_t)q[1] == 0x87) && q[2] == '1' && q[3] == 2) { *p = q + 4; return true; }
    if((uint8_t)*q == 0xe5 && (uint8_t)q[1] == 0xcc && (uint8_t)q[2] == 0xe5 && (uint8_t)q[3] == 0xc1) { *p = q + 4; return true; }
    return false;
}
/* a cube root as it can be read again: (...)^(1/3); in: 140 */
static void fn_read(char *in, char const *t)
{
    int n = 0, cube[8], d = 0;
    for(char const *p = t; *p && n < 125; p++) {
        if((uint8_t)*p == 0xe5 && (uint8_t)p[1] > 0xc2 && (uint8_t)p[1] < 0xca && p[2] == 3) { if(d < 8) cube[d++] = (uint8_t)p[1] - 0xc0; in[n++] = '('; p += 2; continue; }
        if(*p == 3 || *p == 4) { if(d < 8) cube[d++] = 0; }
        else if(*p == 1) { if(d < 7) { cube[d++] = 0; cube[d++] = 0; } }
        else if(*p == 2 && d && cube[--d]) { n += snprintf(in + n, 14, ")\4\1""1\2%d\2\2", cube[d]); continue; }
        in[n++] = *p;
    }
    in[n] = 0;
}
static bool fn_invert(int i)                /* its lines, and fn_inv */
{
    static char keep[4][120], in[4][140];
    if(fn_inv[i]) return true;
    cx f = al_parse(fn_cd[i]), y = c_sym('Y' - 'A'), r;
    if(!f) return al_cant("The function");
    if(al_has_sym(f, 'Y' - 'A')) return g_fail("Use another letter\0" "y is needed for the inverse");
    al_ln("Inverse of %s: put y=%h and make x the subject", fn_nm[i], fn_cd[i]);
    if(!al_subject(y, f, AL_X, &r)) return false;
    if(al_has_sym(r, AL_PM)) { sci_check("The inverse takes the + root"); r = cas_subst(r, AL_PM, ci(1)); }
    if(cas_has_letter(r)) r = cas_subst(r, 'Y' - 'A', c_sym(AL_X));
    snprintf(keep[i], sizeof keep[0], "%s", txj(r));
    fn_read(in[i], keep[i]);
    fn_inv[i] = in[i];
    al_main = AL_X;
    sci_line(strlen(fn_nm[i]) > 1 ? "x for y: (%s)" S_1 "(x)=%s" : "x for y: %s" S_1 "(x)=%s", fn_nm[i], keep[i]);
    return true;
}
static bool fn_open(char const *p, char *out, int size, int deep);
static bool fn_is(char const *p) { int c = toupper((unsigned char)*p) - 'F'; return (uint8_t)*p != 0x90 && c >= 0 && c < 3; }
/* true: a letter is left that has a formula of its own: fg would be f times g */
static bool fn_left(char const *p) { for(; *p; p = cd_next(p)) if(fn_is(p) && *fn_cd[toupper((unsigned char)*p) - 'F']) return true; return false; }
/* h(x)=fg(x), or fg alone: f, g and h of one another are put in, never multiplied */
static bool fn_ready(void)
{
    static char t[3][160];
    for(int k = 0; k < 2; k++) for(int i = 2; i >= 0; i--) {
        if(!fn_left(fn_cd[i])) continue;
        char const *p = fn_cd[i];
        char in[110], out[160];
        while(fn_is(p)) { p++; cd_inv(&p); }
        snprintf(in, sizeof in, *p ? "%s" : "%s(x)", fn_cd[i]);
        if(!fn_open(in, out, sizeof out, 0)) return false;
        snprintf(t[i], sizeof t[0], "%s", out);
        fn_cd[i] = t[i];
        al_ln("%s(x)=%h", fn_nm[i], t[i]);
    }
    for(int i = 0; i < 3; i++) if(fn_left(fn_cd[i])) return g_fail("f, g and h are functions\0" "Type them as fg(x) or f(x)g(x)");
    return true;
}
/* the functions in a typed text put in: fg(6), 3f(x)-12f-1(x); false: sci_fail said why */
static bool fn_open(char const *p, char *out, int size, int deep)
{
    int n = 0;
    if(deep > 4) return sci_fail("Too many functions", NULL);
    while(*p) {
        int ch[4], nc = 0;
        bool inv[4];
        char const *q = p;
        while(nc < 4 && *q && cd_let(q)) {
            int c = toupper((unsigned char)*q) - 'F';
            if((uint8_t)*q == 0x90 || c < 0 || c > 2) break;
            q++;
            ch[nc] = c; inv[nc++] = cd_inv(&q);
        }
        if(!nc && *p == '(' && fn_is(p + 1) && fn_is(p + 2)) {      /* (fg)-1(x): of the two together */
            char const *r = p + 1;
            char two[8], both[160];
            int m = 0;
            while(m < 3 && fn_is(r)) two[m++] = (char)tolower((unsigned char)*r++);
            two[m] = 0;
            if(*r++ == ')' && cd_inv(&r) && *r == '(') {
                strcpy(fn_nm[3], two);
                strcat(two, "(x)");
                if(!fn_open(two, both, sizeof both, deep + 1)) return false;
                static char cd3[160];
                strcpy(cd3, both);
                fn_cd[3] = cd3; fn_inv[3] = NULL;
                al_ln("%s=%h", two, cd3);
                ch[0] = 3; inv[0] = true; nc = 1;
                q = r;
            }
        }
        if(!nc || *q != '(') {
            char const *e = cd_next(p);
            if(n + 3 > size) return sci_fail("Too long", NULL);
            while(p < e) out[n++] = *p++;
            out[n] = 0;
            continue;
        }
        char in[120], arg[160];
        int d = 0, k = 0;
        do { d += *q == '(' ? 1 : *q == ')' ? -1 : 0; if(k < 118) in[k++] = *q; q++; } while(*q && d);
        in[k] = 0;
        if(in[k - 1] == ')') in[k - 1] = 0;
        if(!fn_open(in + 1, arg, sizeof arg, deep + 1)) return false;
        cx a = al_parse(arg);
        if(!a) return al_cant("Work out");
        bool num = !cas_has_letter(a);
        if(num) snprintf(arg, sizeof arg, "%s", tx(a));
        for(int i = nc - 1; i >= 0; i--) {
            int c = ch[i];
            if(!*fn_cd[c]) { char t[24]; snprintf(t, sizeof t, "%c(x) is empty", "fgh"[c]); return sci_fail(t, "Type its formula first"); }
            fn_used |= 1 << c;
            if(inv[i] && !fn_invert(c)) return false;
            char const *f = inv[i] ? fn_inv[c] : fn_cd[c], *z = al_put(f, 'x', al_br(al_sh(arg)));
            char nm[24];
            snprintf(nm, sizeof nm, c > 2 ? "(%s)%s(%s)" : "%s%s(%s)", fn_nm[c], inv[i] ? S_1 : "", strlen(arg) < 12 ? al_sh(arg) : "...");
            if(num) {
                cx v = al_parse(z);
                if(!v) return g_fail("No value there\0" "It would divide by 0, or root a negative");
                v = cas_simplify(v);
                if(!cas_has_letter(v) && !isfinite(al_val(v))) return g_fail("No value there\0" "It would divide by 0, or root a negative");
                if(inv[i] && !cas_has_letter(v)) {      /* f(x) may never be that: a root is not negative */
                    double w2 = al_val(a), w1 = al_at(al_parse(fn_cd[c]), AL_X, al_val(v));
                    if(!(fabs(w1 - w2) <= 1e-6 * (1 + fabs(w2)))) {
                        char vt[60];
                        cas_error = CAS_OK;
                        snprintf(vt, sizeof vt, "%s(x) is never %s", fn_nm[c], sci_n(w2, -6));
                        return sci_fail("No value there", vt);
                    }
                }
                al_ln("%s=%s=%t", nm, z, v);
                fn_read(arg, tx(v));
                a = v;
            }
            else {
                if(nc > 1 && i < nc - 1) sci_line("%s first, then put it into %c: %s", inv[i + 1] ? "The inverse" : ch[i + 1] == 0 ? "f(x)" : ch[i + 1] == 1 ? "g(x)" : "h(x)", "fgh"[c], z);
                snprintf(arg, sizeof arg, "%s", z);
                fn_nested = fn_nested || nc > 1;
            }
        }
        bool all = (!n || out[n - 1] == '=' || out[n - 1] == '(') && (!*q || *q == '=' || *q == ')');      /* no brackets needed */
        k = snprintf(out + n, size - n, all ? "%s" : "(%s)", arg);
        if(k >= size - n) return sci_fail("Too long", NULL);
        n += k;
        p = q;
    }
    return true;
}
static sci_field_t const fn_f[] = {
    F_ALG('f', "f(x)=", NULL), F_ALG('g', "g(x)=", "(if there is one)"), F_ALG('h', "h(x)=", "(if there is one)"),
    F_ALG('W', "Work out", "(as printed: fg(6), f(x)=g(x))"), AL_SHOW,
};
static bool al_same_eq(cx L, cx R, char const *name);
static bool fn_calc(void)
{
    char out[220];
    if(!al_start() || !al_need('W', "Work out: as printed, eg fg(x)")) return false;
    char const *cd = sci_alg('W');
    for(int i = 0; i < 3; i++) { fn_cd[i] = sci_alg("fgh"[i]); fn_inv[i] = NULL; if(strchr(fn_cd[i], '=')) return g_fail("Only what comes after the = sign\0" "For f(x)=x+3 type x+3"); }
    fn_nested = false;
    al_main = AL_X;
    char const *lone = cd;                  /* fg or f-1 with no bracket: of x */
    int c = 0;
    while(isalpha((unsigned char)*lone) && strchr("FGHfgh", *lone)) { lone++; c++; cd_inv(&lone); }
    char whole[110];
    if(c && !*lone) { snprintf(whole, sizeof whole, "%s(x)", cd); cd = whole; }
    if(!fn_ready() || !fn_open(cd, out, sizeof out, 0)) return false;
    for(int i = 0; i < 3; i++) if(*fn_cd[i] && !(fn_used >> i & 1)) sci_check("Not used: %c(x)", "fgh"[i]);
    if(fn_left(out)) return g_fail("f, g and h are functions\0" "Type them as fg(x) or f(x)g(x)");
    static char nm[120];
    snprintf(nm, sizeof nm, "%s", al_sh(cd));
    for(char *p; (p = strstr(nm, "\4-1\2")); ) memcpy(p, S_1, 4);
    cx r = al_parse(out);
    if(!r) return al_cant("Work out");
    char name[40];
    snprintf(name, sizeof name, "%s", strlen(sci_flat(nm)) < 30 ? sci_flat(nm) : "Answer");
    if(c_type(r) == C_REL) {
        if(c_kind(r) != R_EQ) return g_fail("Can't do this here\0" "Use Inequality");
        al_ln("%s: %h", nm, out);
        int s = al_one(r);
        if(s < 0) return false;
        if(!al_same_eq(cas_expand(c_arg(r, 0)), cas_expand(c_arg(r, 1)), "Show that it is")) return false;
        int k = al_solve(c_arg(r, 0), c_arg(r, 1), s, HOW_AUTO);
        return k == 1 ? al_roots(s, false) : al_none(k, s);
    }
    bool lets = false;
    for(char const *p = out; *p; p = cd_next(p)) lets |= cd_let(p);
    if(!lets) { char const *z = tx(cas_simplify(r)); if(strcmp(z, out)) al_ln("%s=%h=%s", nm, out, z); al_ans(name, cas_simplify(r)); return al_shown(r, 'Q'); }
    cx d = al_lcd(r, ci(1));
    if(strcmp(out, tx(r)) || fn_nested) al_ln("%s=%h", nm, out);
    cx z;
    if(cas_has_letter(d)) { z = cas_together(r); cx a, b; al_frac(z, &a, &b); z = c_div(cas_expand(a), cas_expand(b)); }
    else { z = strchr(out, '(') ? al_expand(out) : cas_expand(r); if(!z) z = cas_expand(r); }
    char const *t = txj(z);
    if(strcmp(t, al_sh(out))) sci_line("%s=%s", nm, t);
    al_text(name, t);
    return al_shown(z, 'Q');
}

//--- Sequences -------------------------------------------------------------------------------------------------------------------

static char const *al_commas(cx const *v, int n)
{
    char *o = al_new();
    for(int i = 0; i < n; i++) { int k = (int)strlen(o); snprintf(o + k, 218 - k, "%s%s", i ? ", " : "", tx(v[i])); }
    return o;
}
static bool all_same(cx const *v, int n) { for(int i = 1; i < n; i++) if(c_cmp(v[i], v[0])) return false; return n > 0; }
#define AL_N ('N' - 'A')
static sci_field_t const nth_f[] = {
    F_ALG('T', "First terms", "(3, 20, 47, 84)"), F_ALG('R', "Or its nth term", "(if it is given)"),
    F_ALG('N', "Find term number", "(empty: no)"), F_ALG('V', "Is this a term?", "(empty: no)"),
    F_ALG('M', "Added from: nth term", "(empty: no)"),
};
static bool nth_calc(void)
{
    if(!al_start()) return false;
    cx t[9], rule = 0, n = c_sym(AL_N), d[3][9];
    int k = al_list('T', "First terms", t, NULL, 9);
    if(al_bad) return false;
    al_main = AL_N;
    cx given = al_in('R', "Or its nth term");
    if(al_bad) return false;
    char const *kind = NULL;
    cx a = 0, r = 0;                        /* geometric: a r^(n-1) */
    bool fib = false;
    if(given) {
        int l[6];
        if(al_lets(given, l) != 1) return g_fail("Or its nth term\0" "needs one letter, n");
        rule = cas_subst(given, l[0], n);
        for(int i = 0; i < k; i++) if(!al_zero(c_sub(t[i], cas_subst(rule, AL_N, c_int(i + 1))))) return g_fail("The terms and the nth term\0" "do not agree: clear one of them");
        al_ln("nth term=%h", sci_alg('R'));
        cx v[5];
        for(int i = 0; i < 5; i++) v[i] = cas_simplify(cas_subst(rule, AL_N, c_int(i + 1)));
        for(int i = 0; i < 3; i++) al_ln("n=%i: %s=%t", i + 1, al_put(sci_alg('R'), al_ch(l[0]), tx(c_int(i + 1))), v[i]);
        al_text("First five terms", al_commas(v, 5));
    }
    else {
        if(k < 3) return g_fail("Not enough terms\0" "Type at least 3, with commas");
        for(int i = 0; i < k; i++) if(cas_has_letter(t[i])) return g_fail("Letters in the terms\0" "Use Sequence with Letters");
        for(int j = 0; j < 3; j++) for(int i = 0; i < k - 1 - j; i++) d[j][i] = j ? c_sub(d[j - 1][i + 1], d[j - 1][i]) : c_sub(t[i + 1], t[i]);
        bool geo = true;
        for(int i = 0; i < k; i++) geo &= !is0(t[i]);
        for(int i = 2; i < k && geo; i++) geo = !c_cmp(c_div(t[i], t[i - 1]), c_div(t[1], t[0]));
        fib = k > 3;
        for(int i = 2; i < k && fib; i++) fib = !c_cmp(t[i], c_add(t[i - 1], t[i - 2]));
        sci_line("%s", al_commas(t, k));
        bool powers = true;
        for(int i = 0; i < k; i++) powers &= !c_cmp(t[i], c_int((i + 1) * (i + 1) * (i + 1)));
        if(all_same(d[0], k - 1)) {
            kind = "linear (arithmetic)";
            rule = c_add(c_mul(d[0][0], n), c_sub(t[0], d[0][0]));
            sci_line("Differences: %s", al_commas(d[0], k - 1));
            al_ln("So it starts %t; the term before the first is %t-%b=%t", c_mul(d[0][0], n), t[0], d[0][0], c_sub(t[0], d[0][0]));
        }
        else if(geo) {
            kind = "geometric";
            a = t[0]; r = c_div(t[1], t[0]);
            al_ln("Each term is the one before " S_X "%b: %t\xb9%b=%t", r, t[1], t[0], r);
        }
        else if(powers) { kind = "cube numbers"; rule = c_powi(n, 3); al_ln("1\4""3\2, 2\4""3\2, 3\4""3\2 ..."); }
        else if(k > 3 && all_same(d[1], k - 2)) {
            kind = "quadratic";
            cx h = c_div(d[1][0], ci(2)), z[9];
            sci_line("Differences: %s", al_commas(d[0], k - 1));
            sci_line("Second differences: %s", al_commas(d[1], k - 2));
            al_ln("Half of %t is %t: it starts %t", d[1][0], h, c_mul(h, c_powi(n, 2)));
            for(int i = 0; i < k; i++) z[i] = c_mul(h, c_int((i + 1) * (i + 1)));
            al_ln("%t: %s", c_mul(h, c_powi(n, 2)), al_commas(z, k));
            for(int i = 0; i < k; i++) z[i] = c_sub(t[i], z[i]);
            cx m = c_sub(z[1], z[0]), line = c_add(c_mul(m, n), c_sub(z[0], m));
            al_ln("Take them away: %s, which has nth term %D", al_commas(z, k), line);
            rule = c_add(c_mul(h, c_powi(n, 2)), line);
        }
        else if(fib) { kind = "Fibonacci type"; sci_line("Each term is the two before it added"); }
        else if(k > 4 && all_same(d[2], k - 3)) {
            kind = "cubic";
            al_ln("Third differences are all %t", d[2][0]);
            cx b = ci(1), z = t[0];
            cx df[3] = { d[0][0], d[1][0], d[2][0] };
            for(int i = 0; i < 3; i++) { b = c_div(c_mul(b, c_sub(n, c_int(i + 1))), c_int(i + 1)); z = c_add(z, c_mul(df[i], b)); }
            rule = cas_expand(z);
        }
        if(!kind) return sci_fail(k < 4 ? "Not enough terms" : "No rule found", k < 4 ? "Type at least 4 for a quadratic rule" : "Not linear, quadratic, geometric or Fibonacci");
        sci_ans_text("Sequence", kind);
        cx nx[2];
        if(r) { nx[0] = c_mul(t[k - 1], r); nx[1] = c_mul(nx[0], r); }
        else if(fib && !rule) { nx[0] = c_add(t[k - 1], t[k - 2]); nx[1] = c_add(nx[0], t[k - 1]); }
        else for(int i = 0; i < 2; i++) nx[i] = cas_expand(cas_subst(rule, AL_N, c_int(k + 1 + i)));
        if(rule) { al_text("nth term", txd(rule)); al_ln("nth term=%D", rule); }
        if(r) { char u[60]; snprintf(u, sizeof u, "%s" S_X "%s\4n-1\2", is1(a) ? "" : tx(a), al_pw(tx(r))); al_text("nth term", is1(a) ? u + 1 : u); }
        al_text("Next two terms", al_commas(nx, 2));
        if(rule && !al_zero(c_sub(rule, c_div(c_mul(n, c_add(n, ci(1))), ci(2)))) == false) sci_check("These are the triangular numbers: \1n(n+1)\2""2\2");
        if(rule && !c_cmp(rule, c_powi(n, 2))) sci_check("These are the square numbers");
        if(rule && !c_cmp(rule, c_powi(n, 3))) sci_check("These are the cube numbers");
    }
    cx one = al_in('M', "Added from: nth term");
    if(al_bad) return false;
    if(one) {                               /* two sequences added gave this one: the other */
        int l[6];
        if(!rule) return g_fail("Added from: nth term\0" "This one needs an nth term too");
        if(al_lets(one, l) > 1) return g_fail("Added from: nth term\0" "Only the letter n");
        cx o = cas_expand(c_sub(rule, al_lets(one, l) ? cas_subst(one, l[0], n) : one)), f5[5];
        al_ln("Other sequence: take away: %D-(%D)=%D", rule, one, o);
        for(int i = 0; i < 5; i++) f5[i] = cas_simplify(cas_subst(o, AL_N, c_int(i + 1)));
        al_text("Other sequence: nth term", txd(o));
        al_text("Its first terms", al_commas(f5, 5));
    }
    cx q = al_in('N', "Find term number"), v = al_in('V', "Is this a term?");
    int64_t i;
    if(al_bad) return false;
    if(q) {
        if(!c_integer(q, &i) || i < 1 || i > 100000) return g_fail("Find term number\0" "must be a whole number from 1");
        cx z = rule ? cas_simplify(cas_subst(rule, AL_N, q)) : 0;
        if(r) { z = c_mul(a, c_powi(r, (int)i - 1)); sci_line("n=%lld: %s" S_X "%s\4%lld\2=%s", (long long)i, tx(a), al_pw(tx(r)), (long long)i - 1, tx(z)); }
        if(!z) {
            if(i > 70) return g_fail("Too far\0" "Term numbers up to 70 here");
            cx x = t[0], y = t[1];
            for(int64_t j = 1; j < i; j++) { cx w1 = c_add(x, y); x = y; y = w1; }
            z = x;
        }
        else if(rule) sci_line("n=%lld: %s=%s", (long long)i, al_put(given ? al_sh(sci_alg('R')) : txd(rule), 'n', tx(q)), tx(z));
        char nm[24];
        snprintf(nm, sizeof nm, "Term %lld", (long long)i);
        al_ans(nm, z);
    }
    if(v) {
        double g = al_val(v), at = 0;
        if(rule && cas_poly(rule, AL_N, d[0], 4) >= 1) {
            al_ln("%D=%t", rule, v);
            int ok = al_solve(rule, v, AL_N, HOW_AUTO);
            if(ok < 0) return false;
            for(int j = 0; j < al_nr && ok == 1; j++) { double x = al_val(al_r[j]); if(x > 0.5 && fabs(x - round(x)) < 1e-9) at = round(x); }
            sci_line(at ? "n is a whole number: yes" : "n is not a whole number from 1: no");
        }
        else {
            double x = r ? al_val(a) : rule ? NAN : al_val(t[0]), y = r ? 0 : rule ? 0 : al_val(t[1]);
            for(int j = 1; j < 80 && !at; j++) {
                if(rule) x = al_at(rule, AL_N, j);
                if(fabs(x - g) <= 1e-9 * (1 + fabs(g))) at = j;
                if(r) x *= al_val(r); else if(!rule) { double w1 = x + y; x = y; y = w1; }
            }
        }
        char nm[40], w1[24];
        snprintf(nm, sizeof nm, "Is %s a term?", tx(v));
        snprintf(w1, sizeof w1, "yes, term %.0f", at);
        sci_ans_text(nm, at ? w1 : "no");
    }
    return true;
}

static sci_field_t const let_f[] = {
    { 'K', "Sequence", .opts = "(choose)|Geometric|Arithmetic (linear)|Fibonacci: add last two", .flags = SF_ASK },
    F_ALG('T', "Terms in order", "(x-4, x+2, 3x+1)"),
    F_ALG('N', "Term number", "(if one more is given)"), F_ALG('V', "Its value", NULL),
    F_ALG('M', "Another number", "(empty: none)"), F_ALG('U', "Its value ", NULL),
};
static cx let_term(int kind, cx const *t, int64_t i)
{
    if(kind == 2) return x_add(t[0], c_mul(c_int(i - 1), c_sub(t[1], t[0])));
    if(kind == 1) return c_mul(t[0], c_powi(c_div(t[1], t[0]), (int)i - 1));
    cx x = t[0], y = t[1];
    for(int64_t j = 1; j < i; j++) { cx z = x_add(x, y); x = y; y = z; }
    return x;
}
static bool let_calc(void)
{
    if(!al_start() || !al_need('T', "Type the terms with commas")) return false;
    cx t[6], eq[6];
    int kind = sci_opt('K'), k = al_list('T', "Terms in order", t, NULL, 6), ne = 0, l[6];
    if(al_bad) return false;
    if(k < 2) return g_fail("Not enough terms\0" "Type at least 2, with commas");
    if(kind == 3 && k > 1) {
        char o[200] = "";
        for(int i = 1; i <= 6; i++) { int z = (int)strlen(o); snprintf(o + z, sizeof o - z, "%s%s", i > 1 ? ", " : "", tx(let_term(3, t, i))); }
        sci_line("Each term is the two before it added: %s", o);
    }
    if(k > 2) {
        if(kind == 2) { eq[ne] = c_rel(R_EQ, c_sub(t[1], t[0]), c_sub(t[2], t[1])); al_ln("The same difference: %b-%b=%b-%b", t[1], t[0], t[2], t[1]); }
        else if(kind == 1) {
            eq[ne] = c_rel(R_EQ, c_mul(t[1], t[1]), c_mul(t[0], t[2]));
            sci_line("The same ratio: %s=%s", al_fr(t[1], t[0]), al_fr(t[2], t[1]));
            al_ln("%b\4""2\2=%b%s%b", t[1], t[0], *al_br(tx(t[2])) == '(' ? "" : S_X, t[2]);
        }
        else { eq[ne] = c_rel(R_EQ, c_add(t[0], t[1]), t[2]); al_ln("%t+%t=%t", t[0], t[1], t[2]); }
        if(!al_zero(c_sub(c_arg(eq[ne], 0), c_arg(eq[ne], 1)))) ne++;
        for(int i = 3; i < k; i++) {        /* every further term too: x, x+4, x+8, 20 */
            eq[ne] = kind == 2 ? c_rel(R_EQ, c_sub(t[i], t[i - 1]), c_sub(t[i - 1], t[i - 2])) : kind == 1 ? c_rel(R_EQ, c_mul(t[i - 1], t[i - 1]), c_mul(t[i - 2], t[i])) : c_rel(R_EQ, c_add(t[i - 2], t[i - 1]), t[i]);
            if(al_zero(c_sub(c_arg(eq[ne], 0), c_arg(eq[ne], 1)))) continue;
            al_ln(kind == 2 ? "Term %i, the same difference: %t=%t" : kind == 1 ? "Term %i, the same ratio: %t=%t" : "Term %i: %t=%t", i + 1, c_arg(eq[ne], 0), c_arg(eq[ne], 1));
            ne++;
        }
    }
    for(int i = 0; i < 2; i++) {
        cx n = al_in("NM"[i], i ? "Another number" : "Term number"), v = al_in("VU"[i], "Its value");
        int64_t q;
        if(al_bad) return false;
        if(!n && !v) continue;
        if(!n || !v) return g_fail("A term's number and its value\0" "Fill in both");
        if(!c_integer(n, &q) || q < 1 || q > 60) return sci_fail(i ? "Another number" : "Term number", "must be a whole number, 1 to 60");
        cx z = let_term(kind, t, q);
        al_ln("Term %i: %t=%t", (int)q, z, v);
        eq[ne++] = c_rel(R_EQ, z, v);
    }
    cx all = ci(0);
    for(int i = 0; i < k; i++) all = c_add(all, c_mul(t[i], c_powi(c_sym(AL_PM), i + 1)));
    for(int i = 0; i < ne; i++) all = c_add(all, c_mul(c_sub(c_arg(eq[i], 0), c_arg(eq[i], 1)), c_powi(c_sym(AL_PM), i + 9)));
    int nl = al_lets(all, l);
    if(!nl) return g_fail("No letters here\0" "Use nth Term of a Sequence");
    if(!ne || nl > 2 || (nl == 2 && ne < 2)) return sci_fail("Not enough given", nl > 1 ? "Two letters need two facts" : "Give a 3rd term, or a term's number and value");
    cx sol[8][2];
    int ns = 0;
    if(nl == 2) {
        cx x, y;
        if(!lin2(eq, l[0], l[1], &x, &y, "(1)", "(2)", NULL)) return sci_failed() ? false : g_fail("Can't solve these\0" "The two facts are not linear");
        sol[0][0] = x; sol[0][1] = y; ns = 1;
        for(int i = 2; i < ne && ns; i++) {
            cx z = cas_expand(cas_subst(cas_subst(c_sub(c_arg(eq[i], 0), c_arg(eq[i], 1)), l[0], x), l[1], y));
            if(!al_zero(z)) { al_ln("But then %t is not %t", c_arg(eq[i], 0), c_arg(eq[i], 1)); ns = 0; }
        }
        if(!ns) { sci_ans_text("Solutions", "none"); return true; }
    }
    else {
        int g = al_solve(c_arg(eq[0], 0), c_arg(eq[0], 1), l[0], HOW_AUTO);
        if(g != 1) return al_none(g, l[0]);
        for(int i = 0; i < al_nr; i++) {
            bool ok = true;
            for(int j = 1; j < ne && ok; j++) {
                double u = al_at(c_arg(eq[j], 0), l[0], al_val(al_r[i])), v = al_at(c_arg(eq[j], 1), l[0], al_val(al_r[i]));
                if(fabs(u - v) > 1e-7 * (1 + fabs(u))) { ok = false; al_ln("%c=%t does not fit %t=%t", al_ch(l[0]), al_r[i], c_arg(eq[j], 0), c_arg(eq[j], 1)); }
            }
            for(int j = 0; j < k && ok && kind == 1; j++) if(fabs(al_at(t[j], l[0], al_val(al_r[i]))) < 1e-9) { ok = false; al_ln("%c=%t makes a term 0: no ratio, so not geometric", al_ch(l[0]), al_r[i]); }
            if(ok) sol[ns++][0] = al_r[i];
        }
        if(!ns) { sci_ans_text("Solutions", "none"); return true; }
    }
    for(int i = 0; i < ns; i++) {
        cx z[7];
        char nm[24];
        int m = k > 5 ? k : 5;
        for(int j = 0; j < nl; j++) { if(nl > 1) snprintf(nm, sizeof nm, "%c", al_ch(l[j])); else al_name(nm, sizeof nm, l[0], i, ns); al_ans(nm, sol[i][j]); }
        bool zero = false;
        for(int j = 0; j < 2; j++) { z[j] = cas_subst(t[j], l[0], sol[i][0]); if(nl > 1) z[j] = cas_subst(z[j], l[1], sol[i][1]); z[j] = cas_simplify(z[j]); }
        zero = kind == 1 && (al_zero(z[0]) || al_zero(z[1]));
        if(zero) return g_fail("Not geometric\0" "A term would be 0");
        cx step = kind == 2 ? x_sub(z[1], z[0]) : kind == 1 ? cas_simplify(c_div(z[1], z[0])) : 0;
        for(int j = 2; j < m; j++) z[j] = cas_simplify(let_term(kind, z, j + 1));
        sci_line("Terms%s: %s, ...", ns > 1 ? i ? " (2nd)" : " (1st)" : "", al_commas(z, m > 6 ? 6 : m));
        if(step) al_ans(kind == 2 ? "Common difference" : "Common ratio", step);
    }
    return true;
}

static char al_prev;                        /* the letter that stands for the value before */
static sci_field_t const it_f[] = {
    F_ALG('S', "First value", NULL), F_ALG('R', "Next value=", "(x for the value before)"),
    { 'K', "The first is", .opts = "x\xe5\xd1 (or u\xe5\xd1)|x\xe5\xd0 (or P\xe5\xd0)" },
    F_ALG('A', "2nd value", "(to find a letter)"), F_ALG('B', "3rd value", "(to find two)"),
    { 'N', "Values after it", .flags = SF_POS | SF_WHOLE | SF_EXACT, .ph = "(until they settle)" },
    { 'D', "Until the same to", .opts = "3 d.p.|1 d.p.|2 d.p.|4 d.p.|5 d.p." },
};
static char const *sub_n(int n)             /* a small number under a letter */
{
    char *o = al_new(), d[8];
    int k = 0;
    snprintf(d, sizeof d, "%d", n);
    for(char *p = d; *p; p++) { o[k++] = '\xe5'; o[k++] = (char)(0xd0 + *p - '0'); }
    o[k] = 0;
    return o;
}
static bool it_calc(void)
{
    if(!al_start() || !al_need('S', "Type the first value") || !al_need('R', "Type the rule for the next value")) return false;
    cx s = al_in('S', "First value"), rule = al_in('R', "Next value="), g[2], eq[2];
    if(!s || !rule) return false;
    if(c_type(rule) == C_REL) return g_fail("Only what comes after the = sign\0" "x for the value before");
    char const *cd = sci_alg('R');
    int l[6], n = al_lets(rule, l), from = sci_opt('K') ? 0 : 1, u[6], nu = 0;
    if(!n) return g_fail("Next value=\0" "needs the value before: type x for it");
    int pv = l[0];                          /* (x first in the list) */
    if(pv != AL_X && n > 1) return g_fail("Which letter is the value before?\0" "Type x for it, the others as they are");
    al_prev = al_ch(pv);
    for(int i = 1; i < n; i++) u[nu++] = l[i];
    if(cas_has_letter(s)) return g_fail("First value\0" "must be a number");
    g[0] = al_in('A', "2nd value"); g[1] = al_in('B', "3rd value");
    if(al_bad) return false;
    al_ln("x\xe5\xde\xe5\xdb\xe5\xd1=%s", al_put(cd, al_prev, "x\xe5\xde"));
    char shown[120];
    snprintf(shown, sizeof shown, "%s", al_sh(cd));
    if(nu) {
        if(!g[0] || nu > 2 || (nu == 2 && !g[1])) return sci_fail(nu > 2 ? "Too many letters" : "A letter in the rule", nu == 2 ? "Fill in the 2nd and the 3rd value" : "Fill in the 2nd value to find it");
        cx pre = s;
        for(int i = 0; i < nu; i++) {
            eq[i] = c_rel(R_EQ, cas_expand(cas_subst(rule, pv, pre)), g[i]);
            al_ln("%s=%t", al_put(cd, al_prev, al_br(tx(pre))), g[i]);
            pre = g[i];
        }
        cx v[2];
        if(nu == 1) {
            int k = al_solve(c_arg(eq[0], 0), c_arg(eq[0], 1), u[0], HOW_AUTO);
            if(k != 1) return al_none(k, u[0]);
            if(al_nr > 1) return al_roots(u[0], false);
            v[0] = al_r[0];
        }
        else if(!lin2(eq, u[0], u[1], &v[0], &v[1], "(1)", "(2)", NULL)) return sci_failed() ? false : sci_fail("Can't solve these", NULL);
        for(int i = 0; i < nu; i++) { char t[2] = { al_ch(u[i]), 0 }; al_ans(t, v[i]); rule = cas_subst(rule, u[i], v[i]); snprintf(shown, sizeof shown, "%s", al_put(shown, t[0], al_br(tx(v[i])))); }
        sci_line("So x\xe5\xde\xe5\xdb\xe5\xd1=%s", al_put(shown, al_prev, "x\xe5\xde"));
    }
    static int8_t const dps[] = { 3, 1, 2, 4, 5 };
    int dp = dps[sci_opt('D')], want = sci_has('N') ? (int)sci_v('N') + 1 : 0, same = 0;      /* (the first value too) */
    if(want > 41) return g_fail("Values after it\0" "at most 40");
    static double xs[402];
    int m = 1, top = want ? want : 400;
    double e = pow(10, dp);
    bool stop = false;
    xs[0] = al_val(s);
    while(m < top) { xs[m] = al_at(rule, pv, xs[m - 1]); if(!isfinite(xs[m]) || fabs(xs[m]) > 1e12) { stop = true; break; } m++; }
    for(int i = nu; i < 2; i++) if(g[i] && i + 1 < m && fabs(xs[i + 1] - al_val(g[i])) > 0.01 * (1 + fabs(xs[i + 1]))) return sci_fail(i ? "3rd value" : "2nd value", "The rule does not give that one");
    if(want && stop) return g_fail("It has no next value\0" "A root of a negative, a division by 0, or too big");
    /* where they settle: from there on all of them round to the same (two alike in a row are not enough: 5.192, 5.192, 5.193) */
    bool set = !want && !stop && fabs(xs[m - 1] - xs[m - 2]) < 1e-9 * (1 + fabs(xs[m - 1]));
    if(set) { same = m - 1; while(same > 0 && round(xs[same - 1] * e) == round(xs[m - 1] * e)) same--; same++; }
    int show = want ? want : set ? same + 1 : m < 10 ? m : 10;
    if(show > 41) show = 41;
    al_ln("x%s=%t", sub_n(from), s);
    for(int i = 1; i < show; i++) {
        if(i == 1) sci_line("x%s=%s=%s", sub_n(from + 1), al_put(shown, al_prev, al_br(tx(s))), sci_n(xs[1], -8));
        else sci_line("x%s=%s", sub_n(from + i), sci_n(xs[i], -8));
    }
    char t[40];
    if(want) { snprintf(t, sizeof t, "x%s", sub_n(from + want - 1)); sci_ans(t, xs[want - 1], "", SCI_PLAIN); }
    else if(set) {
        char f[8], z[24];
        snprintf(f, sizeof f, "%%.%df", dp);
        snprintf(z, sizeof z, f, xs[m - 1] + 0.0);
        snprintf(t, sizeof t, "Answer to %d d.p.", dp);
        sci_ans_text(t, z);
        sci_line("x%s and x%s are both %s to %d d.p., and so are all after them", sub_n(from + same - 1), sub_n(from + same), z, dp);
    }
    else {
        sci_ans_text("They settle", "no");
        double z = stop ? al_at(rule, pv, xs[m - 1]) : 0;
        if(stop && !isfinite(z)) sci_line("x%s has no value: a division by 0, or a root of a negative", sub_n(from + m));
        else sci_line(stop ? "The values get bigger and bigger" : "The values do not come together");
    }
    return true;
}

/* an equation has a root between a and b; the equation turned into x=... */
static sci_field_t const rt_eq_f[] = {
    F_ALG('E', "Equation", "(as printed)"), F_ALG('A', "Between", "(empty: not asked)"), F_ALG('B', "and", NULL), F_ALG('X', "Rearranged to x is", "(empty: not asked)"),
};
static bool root_calc(void)
{
    if(!al_start() || !al_need('E', "Type the equation")) return false;
    cx e = al_in('E', "Equation"), a = al_in('A', "Between"), b = al_in('B', "and"), t = al_in('X', "Rearranged to x is");
    if(al_bad || !al_eqn(e, "The equation")) return false;
    int s = al_one(e);
    if(s < 0) return false;
    char x = al_ch(s);
    al_main = s;
    if((!a) != (!b)) return g_fail("Between\0" "needs both numbers");
    if(!a && !t) return g_fail("What is asked?\0" "Two numbers, or the rearranged form");
    if(a) {
        cx R = c_arg(e, 1);
        bool zero = is0(R);
        cx f = c_sub(c_arg(e, 0), R);
        double u = al_val(a), v = al_val(b);
        if(isnan(u) || isnan(v) || u == v) return g_fail("Between\0" "needs two different numbers");
        if(!zero) { f = cas_expand(f); al_ln("Everything on one side: %t=0", f); }
        char src[120];
        char const *cut = strchr(sci_alg('E'), '=');
        snprintf(src, sizeof src, "%s", sci_alg('E'));
        src[cut - sci_alg('E')] = 0;
        double y[2] = { al_at(f, s, u), al_at(f, s, v) };
        if(!isfinite(y[0]) || !isfinite(y[1])) return g_fail("No value there\0" "The equation has none at one end");
        for(int i = 0; i < 2; i++) al_ln("%c=%t: %s=%s", x, i ? b : a, al_put(zero ? src : tx(f), x, al_br(tx(i ? b : a))), sci_n(y[i], -7));
        cx D = al_lcd(f, ci(1));
        double w0 = al_at(D, s, u), w1 = al_at(D, s, v);
        for(int i = 1; i < 40; i++) { double z = al_at(D, s, u + (v - u) * i / 40); if(!isfinite(z) || z * w0 <= 0) w1 = -w0; }
        if(cas_has_letter(D) && w0 * w1 <= 0) return g_fail("The curve breaks in between\0" "It divides by 0 there: a change of sign proves nothing");
        if(y[0] * y[1] < 0) {
            sci_line("One is negative and one is positive: a change of sign");
            al_ln("The curve has no break, so it crosses 0 between %t and %t", a, b);
            sci_ans_text("A root in between", "yes");
        }
        else if(!y[0] || !y[1]) sci_ans_text("A root in between", y[0] ? "at the 2nd number" : "at the 1st number");
        else { sci_line("Both have the same sign: this shows nothing"); sci_ans_text("A root in between", "not shown: no change of sign"); }
    }
    if(t) {
        if(c_type(t) == C_REL) return g_fail("Rearranged to x is\0" "Only what comes after x=");
        cx L = c_sym(s), R = t, D = al_lcd(e, ci(1));
        char ln[8][160];
        int n = 0;
        #define RT_KEEP() snprintf(ln[n], sizeof ln[0], "%s=%s", tx(L), tx(R)), n++
        RT_KEEP();
        for(int g = 0; g < 6 && n < 7; g++) {      /* undone from the end, shown from the start */
            cx q = al_lcd(R, ci(1));
            int64_t p1, q1;
            /* a fraction under the root, or a number in front of it: every factor to that power */
            int up = 1;
            bool under = false;
            for(int i = 0; c_type(R) == C_MUL && i < c_n(R); i++) {
                cx f = c_arg(R, i);
                if(c_type(f) == C_POW && c_rational(c_arg(f, 1), &p1, &q1) && q1 > 1 && q1 < 7 && (up == 1 || up == q1)) { up = (int)q1; under |= p1 < 0; }
            }
            if(c_type(R) == C_POW && c_rational(c_arg(R, 1), &p1, &q1) && q1 > 1 && q1 < 7 && p1 < 0) { up = (int)q1; under = true; }
            if(up > 1 && (under || is1(q))) {
                cx z = ci(1);
                for(int i = 0; i < (c_type(R) == C_MUL ? c_n(R) : 1); i++) {
                    cx f = c_type(R) == C_MUL ? c_arg(R, i) : R;
                    z = c_mul(z, c_type(f) == C_POW ? c_pow(c_arg(f, 0), c_mul(c_arg(f, 1), ci(up))) : c_powi(f, up));
                }
                L = c_powi(L, up); R = z; RT_KEEP(); continue;
            }
            if(!is1(q)) { L = c_mul(L, q); R = al_times(R, q); RT_KEEP(); continue; }
            if(c_type(R) == C_POW && c_rational(c_arg(R, 1), &p1, &q1) && q1 > 1) { L = c_powi(L, (int)q1); R = c_powi(c_arg(R, 0), (int)p1); RT_KEEP(); continue; }
            break;
        }
        cx P = x_sub(L, R), Q = x_sub(al_times(c_arg(e, 0), D), al_times(c_arg(e, 1), D)), c[13];
        int dp = cas_poly(P, s, c, 12), dq;
        cx lead = dp >= 0 ? c[dp] : 0;
        dq = cas_poly(Q, s, c, 12);
        if(cas_error || !lead || dq != dp || !al_zero(c_sub(c_mul(P, c[dq]), c_mul(Q, lead)))) {
            cas_error = CAS_OK;             /* never called false when it holds at a root */
            cx rs = cas_solve_numeric(e, s);
            bool fits = false;
            for(int i = 0; rs && !cas_error && i < c_n(rs); i++) { cx o = c_type(c_arg(rs, i)) == C_REL ? c_arg(c_arg(rs, i), 1) : c_arg(rs, i); double g = al_val(o); fits |= fabs(al_at(t, s, g) - g) < 1e-6 * (1 + fabs(g)); }
            cas_error = CAS_OK;
            return fits ? g_fail("Can't show this one by lines\0" "It does hold at a root of the equation") : g_fail("Not a rearrangement of it\0" "Check the equation and the form");
        }
        al_ln("%h", sci_alg('E'));
        for(int i = n - 1; i >= 0; i--) sci_line("%s", ln[i]);
        sci_line("The next value uses the one before: x\xe5\xde\xe5\xdb\xe5\xd1=%s, in Iteration", al_put(sci_alg('X'), x, "x\xe5\xde"));
        sci_ans_text("Rearranged", "yes, line by line");
    }
    return true;
}

//--- Equations from words ---------------------------------------------------------------------------------------------

/* the equation the question prints (field Q) beside L = R; false: not readable */
static bool al_same_eq(cx L, cx R, char const *name)
{
    cx q = al_in('Q', name);
    if(al_bad) return false;
    if(!q) return true;
    if(!al_eqn(q, name)) return false;
    cx P = al_times(c_sub(L, R), al_lcd(c_sub(L, R), ci(1))), Z = c_sub(c_arg(q, 0), c_arg(q, 1));
    cx Q = al_times(Z, al_lcd(Z, ci(1))), a[7], b[7];
    int l[6];
    if(al_lets(P, l) != 1) return true;
    int n = cas_poly(P, l[0], a, 6), m = cas_poly(Q, l[0], b, 6);
    bool same = n > 0 && n == m && al_zero(c_sub(c_mul(P, b[m]), c_mul(Q, a[n])));
    if(same) {
        double k = al_val(c_div(a[n], b[m]));
        if(fabs(k - 1) > 1e-9) al_ln("Divide by %t:", c_div(a[n], b[m]));
        al_ln("%h, as required", sci_alg('Q'));
    }
    sci_ans_text("The printed equation", same ? "yes" : "no, not the same");
    return true;
}
/* one = two in one letter: solved, only the roots where every length is more than 0 when len; false: sci_fail */
static bool al_finish(cx L, cx R, int s, cx const *len, int nlen, bool pos)
{
    int k = al_solve(L, R, s, HOW_AUTO);
    if(k != 1) return al_none(k, s);
    int n = al_nr;
    for(int i = 0; i < al_nr; ) {
        int j = 0;
        while(j < nlen && al_at(len[j], s, al_val(al_r[i])) > 1e-12) j++;
        bool neg = pos && al_val(al_r[i]) <= 0;
        if(j == nlen && !neg) { i++; continue; }
        char const *v = al_dec || c_type(al_r[i]) == C_ADD ? sci_n(al_val(al_r[i]), -6) : tx(al_r[i]);
        if(neg) sci_line("%c=%s can't be: it must be more than 0", al_ch(s), v);
        else al_ln("%c=%s can't be: %t would be %s", al_ch(s), v, len[j], sci_n(al_at(len[j], s, al_val(al_r[i])), -6));
        for(int z = i; z + 1 < al_nr; z++) al_r[z] = al_r[z + 1];
        al_nr--;
    }
    if(!al_nr) return sci_fail("No possible answer", n > 1 ? "Both make a length 0 or negative" : "It makes a length 0 or negative");
    return al_roots(s, false);
}

#define SHAPES "Area: rectangle|Area: triangle|Area: trapezium|Perimeter: rectangle|Perimeter: all sides|Volume: cuboid|Right angle: a, b, hyp"
static sci_field_t const shp_f[] = {
    { 'A', "1st shape", .opts = SHAPES }, F_ALG('P', "Its lengths", "(5x, x+3)"),
    { 'B', "2nd shape", .opts = "(none)|" SHAPES }, F_ALG('R', "Its lengths ", "(with commas)"),
    { 'K', "They", .opts = "Are equal|Add up to|1st is more by|1st is ... times 2nd", .when = 'B', .on = 0xfe },
    F_ALG('V', "Value", "(the number given)"), F_ALG('Q', "Show the equation", "(if printed)"), F_ALG('W', "Then work out", "(empty: nothing)"),
};
/* a shape's area, perimeter or volume with its line; 0: sci_fail was called */
static cx al_shape(int kind, char sym, cx *len, int *nl, char const *what)
{
    cx v[9], r;
    char const *t[9];
    int n = al_list(sym, "Its lengths", v, t, 9);
    if(al_bad) return 0;
    static int8_t const need[] = { 2, 2, 3, 2, 0, 3, 3 };
    static char const *const say[] = { "Length and width, with a comma", "Base and height, with a comma", "The 2 parallel sides, then the height", "Length and width, with a comma",
        "Every side, with commas", "Length, width and height", "The 2 short sides, then the hypotenuse" };
    if((kind == 0 || kind == 3) && n == 1) { v[1] = v[0]; t[1] = t[0]; n = 2; }
    if(need[kind] ? n != need[kind] : n < 3) { sci_fail("Lengths missing", say[kind]); return 0; }
    for(int i = 0; i < n && *nl < 12; i++) len[(*nl)++] = v[i];
    char s[4][64];
    for(int i = 0; i < 4 && i < n; i++) snprintf(s[i], sizeof s[0], "%s", al_br(al_sh(t[i])));
    char l[220] = "";
    switch(kind) {
    case 0: r = c_mul(v[0], v[1]); snprintf(l, sizeof l, "%s" S_X "%s", s[0], s[1]); break;
    case 1: r = c_div(c_mul(v[0], v[1]), ci(2)); snprintf(l, sizeof l, "\1""1\2""2\2" S_X "%s" S_X "%s", s[0], s[1]); break;
    case 2: r = c_div(c_mul(c_add(v[0], v[1]), v[2]), ci(2)); snprintf(l, sizeof l, "\1""1\2""2\2(%s+%s)" S_X "%s", al_sh(t[0]), al_sh(t[1]), s[2]); break;
    case 3: r = c_mul(ci(2), c_add(v[0], v[1])); snprintf(l, sizeof l, "2(%s+%s)", al_sh(t[0]), al_sh(t[1])); break;
    case 5: r = c_mul(v[0], c_mul(v[1], v[2])); snprintf(l, sizeof l, "%s" S_X "%s" S_X "%s", s[0], s[1], s[2]); break;
    default:
        r = ci(0);
        for(int i = 0; i < n; i++) { r = c_add(r, v[i]); int k = (int)strlen(l); snprintf(l + k, sizeof l - k, "%s%s", i ? "+" : "", i ? al_br(al_sh(t[i])) : al_sh(t[i])); }
    }
    r = cas_expand(r);
    al_ln("%s: %s=%t", what, l, r);
    return r;
}
static bool shape_calc(void)
{
    if(!al_start() || !al_need('P', "Type the 1st shape's lengths")) return false;
    int ka = sci_opt('A'), kb = sci_opt('B') - 1, how = kb >= 0 ? sci_opt('K') : 1, nl = 0;
    cx len[12], a = 0, b = 0, val = al_in('V', "Value"), L, R;
    if(kb < 0 && *sci_alg('R')) return g_fail("2nd shape\0" "Choose what it is");
    static char const *const nm[] = { "Area", "Area", "Area", "Perimeter", "Perimeter", "Volume", "" };
    if(al_bad) return false;
    if(val && c_type(val) == C_REL) return g_fail("Value\0" "Only the number, no = sign");
    if(ka == 6) {                           /* Pythagoras */
        cx v[4];
        char const *t[4];
        if(val) return g_fail("Not used: Value\0" "Type all three lengths");
        if(kb >= 0) return g_fail("Right angle\0" "One triangle at a time: 2nd shape (none)");
        int n = al_list('P', "Its lengths", v, t, 4);
        if(al_bad) return false;
        if(n != 3) return g_fail("Lengths missing\0" "The 2 short sides, then the hypotenuse");
        for(int i = 0; i < 3; i++) len[nl++] = v[i];
        L = c_add(c_powi(v[0], 2), c_powi(v[1], 2)); R = c_powi(v[2], 2);
        sci_line("Pythagoras: a\4""2\2+b\4""2\2=hyp\4""2\2");
        sci_line("%s\4""2\2+%s\4""2\2=%s\4""2\2", al_br(al_sh(t[0])), al_br(al_sh(t[1])), al_br(al_sh(t[2])));
    }
    else {
        if(kb == 6) return g_fail("Right angle\0" "Choose it as the 1st shape");
        char w1[30], w2[30];
        snprintf(w1, sizeof w1, kb >= 0 ? "%s, 1st" : "%s", nm[ka]);
        if(!(a = al_shape(ka, 'P', len, &nl, w1))) return false;
        if(kb >= 0) { snprintf(w2, sizeof w2, "%s, 2nd", nm[kb]); if(!al_need('R', "Type the 2nd shape's lengths") || !(b = al_shape(kb, 'R', len, &nl, w2))) return false; }
        if(!how && val) return g_fail("Not used: Value\0" "They are equal, or choose another row");
        if(how && !val) {
            if(how != 1) return g_fail("Value\0" "The number the question gives");
            cx r = b ? x_add(a, b) : a;
            if(b) al_ln("Total: %t", r);
            al_text(b ? "Total" : nm[ka], tx(r));
            cx q = al_in('Q', "Show the equation");
            if(q || (!al_bad && *sci_alg('W'))) return g_fail("Value\0" "The number the question gives");
            return !al_bad;
        }
        L = a; R = how ? val : b;
        if(how == 1 && b) L = c_add(a, b);
        if(how == 2) L = c_sub(a, b);
        if(how == 3) R = x_mul(val, b);
        if(how == 1 && b) al_ln("%t+%b=%t", a, b, val);
        else if(how == 2) al_ln("%t-%b=%t", a, b, val);
        else if(how == 3) al_ln("%t=%t" S_X "%b", a, val, b);
        else al_ln("%t=%t", a, R);
    }
    int s = al_one(c_rel(R_EQ, L, R));
    if(s < 0 || !al_same_eq(cas_expand(L), cas_expand(R), "Show the equation")) return false;
    if(!al_finish(cas_expand(L), cas_expand(R), s, len, nl, false)) return false;
    if(al_nr != 1) return true;
    if(!al_then('W', s, al_r[0], "Then") && !al_bad && ka != 6) {
        char t[30];
        snprintf(t, sizeof t, kb >= 0 ? "%s, 1st" : "%s", nm[ka]);
        al_ans(t, cas_simplify(cas_subst(a, s, al_r[0])));
        if(b) { snprintf(t, sizeof t, "%s, 2nd", nm[kb]); al_ans(t, cas_simplify(cas_subst(b, s, al_r[0]))); }
    }
    return !al_bad;
}

static sci_field_t const tot_f[] = {
    F_ALG('T', "Each one, with x", "(x, 2x, 2x-6)"),
    { 'K', "They", .opts = "Add up to|Have the mean|Are equal|1st is more than 2nd by|Multiply to|1st is ... times 2nd" },
    F_ALG('V', "Value", "(the number given)"), F_ALG('Q', "Show the equation", "(if printed)"),
    { 'P', "x is", .opts = "Any number|Positive" }, F_ALG('W', "Then work out", "(empty: nothing)"),
};
static bool total_calc(void)
{
    if(!al_start() || !al_need('T', "Type each one, with commas")) return false;
    cx v[9], L = ci(0), R, val;
    char const *t[9];
    int n = al_list('T', "Each one, with x", v, t, 9), how = sci_opt('K');
    if(al_bad) return false;
    val = al_in('V', "Value");
    if(al_bad) return false;
    if(val && c_type(val) == C_REL) return g_fail("Value\0" "Only the number, no = sign");
    if(n < 2) return g_fail("Only one part\0" "Type each one, with commas between");
    if((how == 2 || how == 3 || how == 5) && n != 2) return g_fail("Two parts only\0" "for this choice of They");
    char l[220] = "";
    for(int i = 0; i < n; i++) {
        L = how == 4 ? (i ? c_mul(L, v[i]) : v[i]) : c_add(L, v[i]);
        int k = (int)strlen(l);
        char const *u = al_sh(t[i]);
        snprintf(l + k, sizeof l - k, "%s%s", i && how != 4 ? "+" : "", how == 4 || (i && *u == '-') ? (strchr(u, '+') || strchr(u, '-') ? al_br(u) : u) : u);
        if(how == 4 && i + 1 < n && strlen(l) < 200 && isdigit((unsigned char)*al_sh(t[i + 1]))) strcat(l, S_X);
    }
    L = cas_expand(L);
    if(how == 2) {
        if(val) return g_fail("Not used: Value\0" "They are equal, or choose another row");
        L = v[0]; R = v[1];
        al_ln("%h=%h", t[0], t[1]);
    }
    else if(how == 3 || how == 5) {
        if(!val) return g_fail("Value\0" "The number the question gives");
        if(how == 3) { L = c_sub(v[0], v[1]); R = val; al_ln("%h-%s=%t", t[0], al_br(al_sh(t[1])), val); }
        else { L = v[0]; R = x_mul(val, v[1]); al_ln("%h=%t%s", t[0], val, c_type(v[1]) == C_NUM ? tx(c_mul(ci(1), v[1])) : c_type(v[1]) == C_SYM ? tx(v[1]) : al_br(al_sh(t[1]))); }
    }
    else {
        char const *z = tx(L);
        sci_line(how == 4 ? "Multiplied: %s=%s" : "Total: %s=%s", l, z);
        if(!val) {
            if(*sci_alg('W')) return g_fail("Value\0" "The number the question gives");
            if(how == 1) { cx m = cas_expand(c_div(L, c_int(n))); al_ln("Mean=\1%s\2%i\2=%t", z, n, m); al_text("Mean", tx(m)); return true; }
            al_text(how == 4 ? "Multiplied" : "Total", z);
            cx q = al_in('Q', "Show the equation");
            if(al_bad) return false;
            if(q) { if(c_type(q) == C_REL) return g_fail("Value\0" "The number the question gives"); bool same = al_zero(c_sub(L, q)); sci_ans_text("As printed", same ? "yes" : "no"); if(same) al_ln("=%h, as required", sci_alg('Q')); }
            return true;
        }
        R = val;
        if(how == 1) { al_ln("Mean: \1%s\2%i\2=%t", z, n, val); R = c_mul(val, c_int(n)); al_ln("%s=%t" S_X "%i=%t", z, val, n, R); }
        else al_ln("%s=%t", z, val);
    }
    int s = al_one(c_rel(R_EQ, L, R));
    if(s < 0 || !al_same_eq(L, R, "Show the equation") || !al_finish(L, R, s, NULL, 0, sci_opt('P'))) return false;
    for(int j = 0; j < al_nr; j++) {
        cx x = al_r[j], w1[9];
        int64_t p, q;
        bool rat = true, one = true;
        if(al_then('W', s, x, "Then")) continue;
        if(al_bad) return false;
        for(int i = 0; i < n; i++) { w1[i] = cas_simplify(cas_subst(v[i], s, x)); rat &= c_rational(w1[i], &p, &q); one &= rat && p > 0; }
        if(!rat) continue;
        al_text("Each one", al_commas(w1, n));
        if(one && al_nr == 1) {
            char u[120] = "1";
            for(int i = 1; i < n; i++) { cx z = c_div(w1[i], w1[0]); double d = al_val(z), k = d * 1e4; int o = (int)strlen(u); snprintf(u + o, sizeof u - o, " : %s", fabs(k - round(k)) < 1e-7 ? sci_n(d, -8) : sci_flat(tx(z))); }
            sci_ans_text("Ratio 1 : n", u);
        }
    }
    return true;
}

//--- Proof ------------------------------------------------------------------------------------------------------------------------

static sci_field_t const prf_f[] = {
    { 'K', "The numbers are", .opts = "(choose)|Consecutive|Consecutive even|Consecutive odd|A gap apart|Consecutive triangular|Any two even|Any two odd|One even, one odd|In n already", .flags = SF_ASK },
    { 'G', "Gap", .flags = SF_ASK | SF_EXACT | SF_WHOLE | SF_POS, .when = 'K', .on = 1 << 4 },
    F_ALG('E', "Expression", "(a is the 1st, b the 2nd)"),
    { 'C', "Prove it is", .opts = "A multiple of|Even|Odd|A square number|Always positive" },
    { 'M', "Multiple of", .flags = SF_ASK | SF_EXACT | SF_WHOLE | SF_POS, .when = 'C', .on = 1 },
};
#define PF_N AL_N
#define PF_M ('M' - 'A')
#define PF_K ('K' - 'A')
/* every coefficient of an expanded sum divides by m */
static bool pf_div(cx P, int64_t m)
{
    cx t[AL_NT];
    int n = al_tl(P, t);
    for(int i = 0; i < n; i++) {
        int64_t p = 1, q = 1;
        cx f = c_type(t[i]) == C_MUL ? c_arg(t[i], 0) : t[i];
        if(!c_rational(f, &p, &q)) p = q = 1;
        if(q != 1 || p % m) return false;
    }
    return true;
}
static double pf_at(cx P, int n, int m) { double v[S_COUNT]; for(int i = 0; i < S_COUNT; i++) v[i] = NAN; v[PF_N] = n; v[PF_M] = m; return cas_eval(P, v); }
static bool pf_ok(double v, int want, double m)     /* the statement for one number */
{
    if(want == 4) return v > 0;
    if(fabs(v) > 1e15 || fabs(v - round(v)) > 1e-6) return false;
    v = round(v);
    if(want == 3) { if(v < 0) return false; double r = round(sqrt(v)); return r * r == v; }
    return want == 2 ? fmod(fabs(v), 2) == 1 : fmod(fabs(v), m) == 0;
}
static bool prove_calc(void)
{
    if(!al_start() || !al_need('E', "Type the expression")) return false;
    int kind = sci_opt('K'), want = sci_opt('C');
    if(!kind) return g_fail("The numbers are\0" "Choose what the question says");
    double M = want == 0 ? sci_v('M') : 2, gap = kind == 4 ? sci_v('G') : 1;
    if(isnan(M)) return g_fail("Multiple of\0" "Type the number");
    if(isnan(gap)) return g_fail("Gap\0" "Type how far apart they are");
    if(M < 2 || M > 1000) return g_fail("Multiple of\0" "Whole numbers from 2 to 1000");
    char const *cd = al_sh(sci_alg('E'));
    cx e = al_in('E', "Expression");
    if(!e) return false;
    if(c_type(e) == C_REL) return g_fail("Only the expression\0" "No = sign: choose what to prove below");
    cx n = c_sym(PF_N);
    int l[6], nl = al_lets(e, l), most = kind >= 6 && kind <= 8 ? 2 : kind == 9 ? 1 : 6;
    bool two = kind >= 6 && kind <= 8;
    char line[220], all[160] = "";
    snprintf(line, sizeof line, "%s", cd);
    if(kind == 9) {
        if(nl != 1) return g_fail("One letter\0" "n is any whole number");
        if(l[0] != PF_N) { snprintf(line, sizeof line, "%s", al_put(cd, al_ch(l[0]), "n")); e = cas_subst(e, l[0], n); sci_line("Call it n: %s", line); }
        else sci_line("%s, n any whole number", line);
    }
    else {
        int last = 0;
        for(int i = 0; i < nl; i++) { if(l[i] > 5) return g_fail("Letters in the expression\0" "a is the 1st number, b the 2nd, c the 3rd"); if(l[i] > last) last = l[i]; }
        if(last + 1 > most) return g_fail("Two numbers only\0" "a and b");
        if(!nl) return g_fail("Letters in the expression\0" "a is the 1st number, b the 2nd, c the 3rd");
        if(last < 1) last = 1;
        /* from the last letter back: what replaces a letter has only n and m */
        cx v[6];
        for(int i = 0; i <= last; i++) {
            cx N = two && i ? c_sym(PF_M) : n;
            v[i] = kind == 1 ? c_add(n, c_int(i)) : kind == 2 ? c_add(c_mul(ci(2), n), c_int(2 * i)) : kind == 3 ? c_add(c_mul(ci(2), n), c_int(2 * i + 1)) :
                kind == 4 ? c_add(n, c_int((int64_t)gap * i)) : kind == 5 ? c_div(c_mul(c_add(n, c_int(i)), c_add(n, c_int(i + 1))), ci(2)) :
                kind == 6 || (kind == 8 && !i) ? c_mul(ci(2), N) : c_add(c_mul(ci(2), N), ci(1));
            char tr[40];
            if(kind == 5) { if(i) snprintf(tr, sizeof tr, "\1(n+%d)(n+%d)\2""2\2", i, i + 1); else snprintf(tr, sizeof tr, "\1n(n+1)\2""2\2"); }
            else snprintf(tr, sizeof tr, "%s", tx(v[i]));
            int k = (int)strlen(all);
            snprintf(all + k, sizeof all - k, "%s%s", i ? ", " : "", tr);
            char up[2] = { (char)('a' + i), 0 };
            snprintf(line, sizeof line, "%s", al_put(line, up[0], kind == 5 ? tr : al_br(tr)));
            e = cas_subst(e, i, v[i]);
        }
        sci_line("Let the numbers be %s", all);
        sci_line(two ? "(n and m are any whole numbers)" : "(n is a whole number)");
        sci_line("%s", line);
    }
    if(!strcmp(line, "")) return sci_fail("Type the expression", NULL);
    cx P = cas_expand(e), Q = 0;
    if(cas_error || !P) return g_fail("Can't expand this\0" "Only brackets, powers and + - " S_X);
    {   /* only whole powers of the letters */
        cx c[13], z[13];
        int d = cas_poly(P, PF_N, c, 12);
        for(int i = 0; i <= d; i++) if(two ? cas_poly(c[i], PF_M, z, 12) < 0 : cas_has_letter(c[i])) d = -1;
        if(d < 0) return g_fail("Can't prove this one\0" "Only brackets, powers and + - " S_X);
        if(d > 8) return g_fail("Can't prove this one\0" "The power is too high");
    }
    if(!al_expand(line)) return g_fail("Can't expand this\0" "Only brackets, powers and + - " S_X);
    static char const *const claim[] = { "a multiple of", "even", "odd", "a square number", "positive" };
    char say[40];
    snprintf(say, sizeof say, want ? "%s" : "%s %d", claim[want], (int)M);
    /* a number that breaks it, first */
    bool neg = kind == 9 || kind == 1 || kind == 4;
    for(int g = neg && want != 4 ? 1 : 0; g < 60; g++) for(int j = 0; j < (two ? 30 : 1); j++) {
        int i = want == 4 && !two && g > 29 ? 29 - g : g;       /* whole numbers may be negative */
        double x = pf_at(P, i, j);
        if(pf_ok(x, want, M)) continue;
        char w1[40];
        snprintf(w1, sizeof w1, two ? "n=%d, m=%d" : "n=%d", i, j);
        sci_line("%s gives %s, which is not %s", w1, sci_n(x, -9), say);
        sci_ans_text("Always true", "no");
        sci_ans_text("One that breaks it", w1);
        return true;
    }
    cx k[13];
    bool done = false;
    if(want <= 2) {
        int64_t m = (int64_t)M;
        cx S = want == 2 ? x_sub(P, ci(1)) : P;
        if(pf_div(S, m)) {
            Q = cas_expand(c_div(S, c_int(m)));
            if(want == 2) al_ln("=2(%t)+1", Q); else if(!cas_has_letter(Q)) sci_line("=%lld" S_X "%s", (long long)m, tx(Q)); else sci_line("=%lld(%s)", (long long)m, tx(Q));
            if(cas_has_letter(Q)) al_ln("%t is a whole number", Q);
            sci_line(want == 2 ? "2" S_X "a whole number, add 1, is odd" : want == 1 ? "2" S_X "a whole number is even" : "%lld" S_X "a whole number is a multiple of %lld", (long long)m, (long long)m);
            done = true;
        }
        else if(!two) for(int c = 2; c < 13 && !done; c++) {        /* n=2k, n=2k+1, ... */
            cx f[12];
            int r;
            for(r = 0; r < c; r++) { f[r] = cas_expand(cas_subst(S, PF_N, c_add(c_mul(c_int(c), c_sym(PF_K)), c_int(r)))); if(!pf_div(f[r], m)) break; }
            if(r < c) continue;
            if(c == 2) sci_line("n is even or odd:");
            else sci_line("n divided by %d leaves 0 to %d:", c, c - 1);
            for(r = 0; r < c; r++) {
                Q = cas_expand(c_div(f[r], c_int(m)));
                sci_line("n=%s: %s=%lld(%s)%s", tx(c_add(c_mul(c_int(c), c_sym(PF_K)), c_int(r))), tx(want == 2 ? c_add(f[r], ci(1)) : f[r]), (long long)m, tx(Q), want == 2 ? "+1" : "");
            }
            sci_line("Every time it is %s", say);
            done = true;
        }
    }
    else if(!two) {
        int d = cas_poly(P, PF_N, k, 12);
        if(want == 3 && (d == 2 || d == 4 || d == 0)) {
            /* its root, from the highest power down */
            cx r = ci(0), a = c_sqrt(k[d]), rest;
            int h = d / 2;
            r = c_mul(a, c_powi(n, h));
            for(int i = h - 1; i >= 0; i--) {
                cx z[13];
                rest = x_sub(P, c_powi(r, 2));
                int g = cas_poly(rest, PF_N, z, 12);
                if(g >= h + i && !is0(rest)) r = c_add(r, c_mul(c_div(z[h + i], c_mul(ci(2), a)), c_powi(n, i)));
            }
            if(al_zero(c_sub(P, c_powi(r, 2)))) {
                sci_line(cas_has_letter(r) ? "=(%s)\4""2\2" : "=%s\4""2\2", tx(r));
                al_ln("%t is a whole number, so it is a square number", r);
                done = true;
            }
        }
        if(want == 4 && d == 2) {
            cx h = c_div(k[1], c_mul(ci(2), k[2])), c0 = x_sub(k[0], c_mul(k[2], c_powi(h, 2)));
            if(al_pos(k[2]) && al_pos(c0)) {
                al_ln("=%s(%D)\4""2\2+%t", is1(k[2]) ? "" : tx(k[2]), c_add(n, h), c0);
                al_ln("A square is 0 or more, so this is at least %t: always positive", c0);
                done = true;
            }
        }
        if(want == 4 && d == 0) { al_ln("%t is more than 0", P); done = true; }
    }
    if(!done) return g_fail("Can't prove this one\0" "True for every number tried. No proof found");
    sci_ans_text("Proved", say);
    return true;
}

//--- Lines and curves ----------------------------------------------------------------------------------------------------------

#define AL_Y ('Y' - 'A')
/* points (3,27),(2,p), with or without the outer brackets for one; how many, -1: sci_fail was called */
static int al_points(char sym, char const *name, cx (*p)[2], int max)
{
    char const *cd = sci_alg(sym);
    int n = 0, k = 0, d = 0;
    char t[100];
    cx half = 0;
    if(!*cd) return 0;
    if(strchr(cd, '.')) al_dec = true;
    bool in = false;
    for(char const *c = cd; ; ) {
        if(*c == '(' && !d && !in && !k) { in = true; c++; continue; }
        if(*c == ')' && !d && in && half) { in = false; c++; if(*c && *c != ',') break; if(!*c) goto end; goto comma; }
        if((*c == ',' && !d) || !*c) {
            comma:
            t[k] = 0; k = 0;
            cx v = al_parse(t);
            if(!v || c_type(v) == C_REL) break;
            if(half) { if(n == max) { sci_fail(name, "Too many points"); return -1; } p[n][0] = half; p[n++][1] = v; half = 0; } else half = v;
            if(!*c) { if(half || in) break; return n; }
            c++;
            continue;
            end:
            t[k] = 0;
            v = al_parse(t);
            if(!v || !half) break;
            if(n == max) { sci_fail(name, "Too many points"); return -1; }
            p[n][0] = half; p[n++][1] = v;
            return n;
        }
        d += *c == '(' || *c == 3 || *c == 4 ? 1 : *c == 1 ? 2 : *c == ')' || *c == 2 ? -1 : 0;
        char const *e = cd_next(c);
        while(c < e && k < 98) t[k++] = *c++;
    }
    sci_fail(name, "Type it as (3,7)");
    return -1;
}
static bool al_num2(cx const *p) { return !cas_has_letter(p[0]) && !cas_has_letter(p[1]); }
static char const *al_pt(cx x, cx y) { char *o = al_new(); snprintf(o, 218, "(%s, %s)", tx(x), tx(y)); return o; }
typedef struct { cx m, c, up; } ln_t;       /* y=mx+c, or x=up */
static char const *ln_text(ln_t const *l)
{
    char *o = al_new();
    if(l->up) snprintf(o, 218, "x=%s", tx(l->up));
    else { al_main = AL_X; snprintf(o, 218, "y=%s", txd(c_add(c_mul(l->m, c_sym(AL_X)), l->c))); }
    return o;
}
/* a x + b y = c with whole numbers */
static char const *ln_whole(ln_t const *l)
{
    cx D = al_lcd(l->c, al_lcd(l->m, ci(1)));
    cx a = x_mul(l->m, D), c = x_mul(l->c, D);
    char *o = al_new();
    bool neg = al_pos(a);               /* a x - b y = -c */
    cx L = neg ? c_sub(c_mul(a, c_sym(AL_X)), c_mul(D, c_sym(AL_Y))) : c_add(c_mul(c_neg(a), c_sym(AL_X)), c_mul(D, c_sym(AL_Y)));
    snprintf(o, 218, "%s=%s", tx(L), tx(neg ? c_neg(c) : c));
    return o;
}
/* a line from its equation as typed, one more letter in it found from a point (f, 0: none) */
static bool ln_eq(char sym, char const *name, cx const *pt, ln_t *l)
{
    cx e = al_in(sym, name), c[2], z[2];
    if(!e) return false;
    if(c_type(e) != C_REL) { e = c_rel(R_EQ, c_sym(AL_Y), e); al_ln("y=%h", sci_alg(sym)); }
    else if(!al_eqn(e, name)) return false;
    else al_ln("%h", sci_alg(sym));
    int a = -1;
    for(int s = 0; s < S_PI; s++) if(s != AL_X && s != AL_Y && al_has_sym(e, s)) { if(a >= 0) return sci_fail(name, "Too many letters: x, y and one more"); a = s; }
    if(a >= 0) {
        if(!pt) { char t[60]; snprintf(t, sizeof t, "A point on it finds %c", al_ch(a)); return sci_fail(name, t); }
        cx L = cas_subst(cas_subst(c_arg(e, 0), AL_X, pt[0]), AL_Y, pt[1]), R = cas_subst(cas_subst(c_arg(e, 1), AL_X, pt[0]), AL_Y, pt[1]);
        sci_line("Through %s: %s", al_pt(pt[0], pt[1]), al_put(al_put(c_type(al_in(sym, name)) == C_REL ? sci_alg(sym) : tx(c_arg(e, 1)), 'x', al_br(tx(pt[0]))), 'y', al_br(tx(pt[1]))));
        int k = al_solve(L, R, a, HOW_AUTO);
        if(k < 0) return false;
        if(k != 1 || al_nr != 1) return sci_fail(name, "The point does not give its letter");
        cx v = al_r[0];
        char t[2] = { al_ch(a), 0 };
        al_ans(t, v);
        e = c_rel(R_EQ, cas_subst(c_arg(e, 0), a, v), cas_subst(c_arg(e, 1), a, v));
    }
    cx P = x_sub(c_arg(e, 0), c_arg(e, 1));
    int dx = cas_poly(P, AL_X, c, 1), dy = dx < 0 ? -1 : cas_poly(c[0], AL_Y, z, 1);
    if(dx < 0 || dy < 0 || (dx == 1 && cas_has_letter(c[1])) || cas_has_letter(z[0]) || (dy == 1 && cas_has_letter(z[1])) || dx + dy == 0) return sci_fail(name, "Not a straight line in x and y");
    cx m = dx == 1 ? c[1] : ci(0);
    l->up = l->m = l->c = 0;
    if(!dy) { l->up = cas_expand(c_neg(c_div(z[0], m))); }
    else {
        l->m = cas_expand(c_neg(c_div(m, z[1]))); l->c = cas_expand(c_neg(c_div(z[0], z[1])));
        bool as = c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == AL_Y;
        al_main = AL_X;
        if(!as) {
            cx s = c_int(al_neg(z[1]) ? -1 : 1), by = c_mul(c_mul(s, z[1]), c_sym(AL_Y)), rs = x_mul(s, c_neg(c_add(c_mul(m, c_sym(AL_X)), z[0])));
            if(!is1(c_mul(s, z[1]))) al_ln("%t=%D", by, rs);
            sci_line("%s", ln_text(l));
        }
    }
    if(pt && a < 0 && al_num2(pt)) {
        bool on = l->up ? !c_cmp(l->up, pt[0]) : al_zero(c_sub(c_add(c_mul(l->m, pt[0]), l->c), pt[1]));
        char t[60];
        if(l->up) al_ln("%s: x=%t", al_pt(pt[0], pt[1]), pt[0]);
        else al_ln("%s: y=%s=%t", al_pt(pt[0], pt[1]), al_put(ln_text(l) + 2, 'x', al_br(tx(pt[0]))), x_add(c_mul(l->m, pt[0]), l->c));
        snprintf(t, sizeof t, "Is %s on it", sci_flat(al_pt(pt[0], pt[1])));
        sci_ans_text(t, on ? "yes" : "no");
    }
    return true;
}
static bool ln_through(ln_t *l, cx m, cx const *p, char const *what)
{
    l->up = 0; l->m = m; l->c = x_sub(p[1], c_mul(m, p[0]));
    cx mx = x_mul(m, p[0]);
    if(what) sci_line("%s, through %s:", what, al_pt(p[0], p[1]));
    al_ln("y=mx+c: %t=%b" S_X "%b+c", p[1], m, p[0]);
    al_ln("c=%t-%b=%t", p[1], mx, l->c);
    sci_line("%s", ln_text(l));
    return true;
}
static sci_field_t const line_f[] = {
    F_ALG('E', "Its equation", "(or two points)"), F_ALG('A', "Points on it", "((1,3),(4,9))"), F_ALG('G', "Or its gradient", "(and one point)"),
    F_ALG('D', "Or x changes, y changes", "(4, -5)"),
    { 'K', "2nd line", .opts = "(none)|Parallel to it|At right angles to it|Another, compare them" },
    F_ALG('P', "It goes through", "((2,5))"), { 'F', "Its equation ", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(as printed)", .when = 'K', .on = 8 },
    F_ALG('W', "On the line, when", "(x=4, or y=0)"),
};
static bool line_calc(void)
{
    if(!al_start()) return false;
    cx p[2][2], q[1][2];
    ln_t l = { 0 }, o = { 0 };
    int n = al_points('A', "Points on it", p, 2), k = sci_opt('K');
    if(n < 0) return false;
    cx g = al_in('G', "Or its gradient");
    cx st[2];
    int ns = al_list('D', "Or x changes, y changes", st, NULL, 2);
    if(al_bad) return false;
    if(ns) {                                /* x 4 more, y 5 less */
        if(ns != 2 || cas_has_letter(st[0]) || cas_has_letter(st[1])) return g_fail("Or x changes, y changes\0" "Two numbers: 4 more, 5 less is 4, -5");
        if(g) return g_fail("Too much typed\0" "The gradient, or the changes");
        if(is0(st[0])) return g_fail("Or x changes, y changes\0" "x must change");
        g = c_div(st[1], st[0]);
        al_ln("Gradient=\1change in y\2change in x\2=\1%t\2%t\2=%t", st[1], st[0], g);
    }
    if(g && cas_has_letter(g)) return g_fail("Or its gradient\0" "must be a number");
    bool eq = *sci_alg('E'), through = false;       /* the point typed at "It goes through", with a gradient */
    if(eq && g) return g_fail("Too much typed\0" "The equation, or the gradient and a point");
    if(eq && n == 2) return g_fail("Too much typed\0" "The equation, or two points");
    if(eq) { if(!ln_eq('E', "Its equation", n ? p[0] : NULL, &l)) return false; }
    else if(g) {
        if(!n && !k && !ns) { n = al_points('P', "It goes through", p, 1); through = n > 0; if(n < 0) return false; }
        if(n != 1 || !al_num2(p[0])) { if(n || (!k && !ns) || k == 3) return g_fail("Points on it\0" "One point, with numbers"); l.m = g; }
        else ln_through(&l, g, p[0], NULL);
    }
    else {
        if(n < 2) return sci_fail("Not enough values", n ? "A 2nd point, the gradient or the equation" : "The equation, or two points on it");
        cx dx = x_sub(p[1][0], p[0][0]), dy = x_sub(p[1][1], p[0][1]);
        if(!al_num2(p[0]) || !al_num2(p[1])) return g_fail("Points on it\0" "Numbers only, without an equation");
        if(is0(dx) && is0(dy)) return g_fail("Points on it\0" "They are the same point");
        if(is0(dx)) { l.up = p[0][0]; al_ln("The x is the same: the line is upright, x=%t", l.up); }
        else {
            l.m = c_div(dy, dx);
            char const *u = al_fr(dy, dx);
            al_ln("Gradient=\1%t-%b\2%t-%b\2=%s", p[1][1], p[0][1], p[1][0], p[0][0], u);
            if(strcmp(u, tx(l.m))) al_ln("=%t", l.m);
            ln_through(&l, l.m, p[0], NULL);
        }
    }
    if(l.up || l.c) al_text("Equation", ln_text(&l));
    if(l.up) sci_ans_text("Gradient", "none, it is upright");
    else {
        al_ans("Gradient", l.m);
        if(l.c && !k) {
            al_ans("Crosses the y-axis at", l.c);
            if(!is0(l.m)) { cx x0 = c_neg(c_div(l.c, l.m)); sci_line("y=0: %s", al_put("x=z", 'z', tx(x0))); al_ans("Crosses the x-axis at", x0); }
        }
    }
    if(!eq && n == 2 && !k) {
        cx mx = c_div(c_add(p[0][0], p[1][0]), ci(2)), my = c_div(c_add(p[0][1], p[1][1]), ci(2));
        cx d2 = x_add(c_powi(c_sub(p[1][0], p[0][0]), 2), c_powi(c_sub(p[1][1], p[0][1]), 2));
        sci_line("Middle: add the points, halve each");
        al_text("Midpoint", al_pt(mx, my));
        al_ln("Length=\3%b\4""2\2+%b\4""2\2\2=\3%t\2", x_sub(p[1][0], p[0][0]), x_sub(p[1][1], p[0][1]), d2);
        al_ans("Length between them", c_sqrt(d2));
    }
    int nq = al_points('P', "It goes through", q, 1);
    if(nq < 0) return false;
    if(nq && !k && !through) return g_fail("2nd line\0" "Choose parallel or at right angles");
    if(k == 1 || k == 2) {
        if(!nq) return g_fail("It goes through\0" "A point on the 2nd line");
        if(!al_num2(q[0])) return g_fail("It goes through\0" "Numbers only");
        bool up = k == 1 ? l.up != 0 : !l.up && is0(l.m);
        if(up) { o.up = q[0][0]; al_ln("It is upright: x=%t", o.up); }
        else if(k == 1) { al_ln("Parallel: the same gradient, %t", l.m); ln_through(&o, l.m, q[0], "2nd line"); }
        else if(l.up) { sci_line("At right angles to an upright line: it is level"); ln_through(&o, ci(0), q[0], NULL); }
        else {
            cx m = c_neg(c_div(ci(1), l.m));
            al_ln("At right angles: gradient=-1\xb9%b=%t", l.m, m);
            ln_through(&o, m, q[0], "2nd line");
        }
        al_text("2nd line", ln_text(&o));
        if(!o.up && !is0(o.m)) al_text("2nd line, no fractions", ln_whole(&o));
        if(k == 1 && l.c && !o.up && al_zero(c_sub(l.c, o.c))) sci_check("That point is on the 1st line: they are the same line");
    }
    if(k == 3) {
        if(!*sci_alg('F')) return g_fail("Its equation\0" "The 2nd line's, as printed");
        if(!ln_eq('F', "Its equation ", nq ? q[0] : NULL, &o)) return false;
        if(!l.up && !l.c) return g_fail("Not enough values\0" "The 1st line needs its equation");
        if(o.up) sci_ans_text("Gradient, 2nd line", "none, it is upright"); else al_ans("Gradient, 2nd line", o.m);
        char const *say = "not parallel, not at 90\xe6\xc0";
        if(l.up || o.up) say = l.up && o.up ? (c_cmp(l.up, o.up) ? "parallel" : "the same line") : !al_val(l.up ? o.m : l.m) ? "at right angles" : "not parallel, not at 90\xe6\xc0";
        else if(al_zero(c_sub(l.m, o.m))) {
            bool same = al_zero(c_sub(l.c, o.c));
            sci_line("The gradients are equal: %s", same ? "it is the same line" : "the lines are parallel");
            say = same ? "the same line" : "parallel";
        }
        else {
            cx z = c_mul(l.m, o.m);
            al_ln("%t" S_X "%b=%t", l.m, o.m, z);
            if(c_is(z, -1)) { sci_line("The gradients multiply to -1: at right angles"); say = "at right angles"; }
            else sci_line("The gradients are not equal and do not multiply to -1");
            double a = al_val(l.m), b = al_val(o.m);
            al_ln(a > b ? "%t>%t: the 1st line has the greater gradient" : "%t<%t: the 2nd line has the greater gradient", l.m, o.m);
            sci_ans_text("Greater gradient", a > b ? "1st line" : "2nd line");
        }
        sci_ans_text("The two lines are", say);
    }
    cx w1 = al_in('W', "On the line, when");
    if(al_bad) return false;
    if(w1) {
        int s = c_type(w1) == C_REL && c_kind(w1) == R_EQ && c_type(c_arg(w1, 0)) == C_SYM ? c_kind(c_arg(w1, 0)) : -1;
        if((s != AL_X && s != AL_Y) || cas_has_letter(c_arg(w1, 1))) return g_fail("On the line, when\0" "Type it as x=4 or y=0");
        ln_t *u = o.up || o.c ? &o : &l;
        cx v = c_arg(w1, 1);
        if(u->up || (!u->c) || (s == AL_Y && is0(u->m))) return g_fail("On the line, when\0" "Not on this line");
        cx r = s == AL_X ? c_add(c_mul(u->m, v), u->c) : c_div(c_sub(v, u->c), u->m);
        r = cas_expand(r);
        sci_line(u == &o ? "On the 2nd line, %c=%s: %c=%s" : "%c=%s: %c=%s", al_ch(s), tx(v), s == AL_X ? 'y' : 'x', tx(r));
        char t[40];
        snprintf(t, sizeof t, "%c when %s", s == AL_X ? 'y' : 'x', sci_flat(al_sh(sci_alg('W'))));
        al_ans(t, r);
    }
    return true;
}

static sci_field_t const circ_f[] = {
    F_ALG('E', "Circle's equation", "(x\4""2\2+y\4""2\2=25)"), F_ALG('R', "Or its radius", "(centre (0, 0))"),
    F_ALG('P', "Point on the circle", "((3,4))"), F_ALG('X', "Tangent goes through", "(a point to check)"),
};
static bool circ_calc(void)
{
    if(!al_start()) return false;
    cx r2 = 0, e = al_in('E', "Circle's equation"), r = al_in('R', "Or its radius"), p[1][2], x[1][2];
    int np = al_points('P', "Point on the circle", p, 1), nx = np < 0 ? -1 : al_points('X', "Tangent goes through", x, 1);
    if(al_bad || nx < 0) return false;
    if(e && r) return g_fail("Too much typed\0" "The equation, or the radius");
    if(e) {
        cx c[3], z[3];
        if(!al_eqn(e, "Circle's equation")) return false;
        cx P = x_sub(c_arg(e, 0), c_arg(e, 1));
        bool ok = cas_poly(P, AL_X, c, 2) == 2 && is0(c[1]) && !cas_has_letter(c[2]) && cas_poly(c[0], AL_Y, z, 2) == 2 && is0(z[1]) && !cas_has_letter(z[0]) && !c_cmp(c[2], z[2]);
        if(!ok) return g_fail("Circle's equation\0" "x\xe5\xc2+y\xe5\xc2=r\xe5\xc2, its centre at (0, 0)");
        r2 = cas_expand(c_neg(c_div(z[0], c[2])));
        if(!(al_pos(r2))) return g_fail("Not a circle\0" "r\xe5\xc2 must be more than 0");
        al_ln("%h: centre (0, 0)", sci_alg('E'));
        al_ln("r\4""2\2=%t, r=%t", r2, c_sqrt(r2));
    }
    else if(r) {
        if(cas_has_letter(r) || !(al_pos(r))) return g_fail("Or its radius\0" "A number more than 0");
        r2 = cas_expand(c_powi(r, 2));
        al_ln("x\4""2\2+y\4""2\2=%b\4""2\2=%t", r, r2);
    }
    else if(np) {
        if(!al_num2(p[0])) return g_fail("Point on the circle\0" "Numbers, without the equation");
        r2 = x_add(c_powi(p[0][0], 2), c_powi(p[0][1], 2));
        al_ln("The centre is (0, 0): r\4""2\2=%b\4""2\2+%b\4""2\2=%t", p[0][0], p[0][1], r2);
        if(is0(r2)) return g_fail("Point on the circle\0" "That is the centre");
    }
    else return g_fail("Not enough values\0" "The equation, the radius or a point");
    char t[80];
    snprintf(t, sizeof t, "x\xe5\xc2+y\xe5\xc2=%s", sci_flat(tx(r2)));
    sci_ans_text("Equation", t);
    al_ans("Radius", c_sqrt(r2));
    if(!np) return nx ? g_fail("Point on the circle\0" "Where the tangent touches it") : true;
    int l[6];
    cx s2 = c_add(c_powi(p[0][0], 2), c_powi(p[0][1], 2));
    if(!al_num2(p[0])) {
        if(al_lets(s2, l) != 1) return g_fail("Point on the circle\0" "One letter only");
        al_ln("%b\4""2\2+%b\4""2\2=%t", p[0][0], p[0][1], r2);
        int k = al_solve(s2, r2, l[0], HOW_AUTO);
        if(k != 1) return al_none(k, l[0]);
        if(al_nr > 1) sci_check("Two points fit: choose the one the question shows");
        return al_roots(l[0], false);
    }
    cx d = x_sub(s2, r2);
    al_ln("%s: %b\4""2\2+%b\4""2\2=%t", al_pt(p[0][0], p[0][1]), p[0][0], p[0][1], cas_expand(s2));
    if(!al_zero(d)) {
        bool in = al_neg(d);
        al_ln(in ? "Less than %t: inside the circle" : "More than %t: outside the circle", r2);
        sci_ans_text("The point is", in ? "inside the circle" : "outside the circle");
        return nx ? g_fail("Point on the circle\0" "It is not on the circle: no tangent there") : true;
    }
    sci_ans_text("The point is", "on the circle");
    ln_t o = { 0 };
    if(is0(p[0][1])) { o.up = p[0][0]; al_ln("The radius is level, so the tangent is upright: x=%t", o.up); }
    else {
        cx m = c_neg(c_div(p[0][0], p[0][1]));
        if(is0(p[0][0])) sci_line("The radius is upright, so the tangent is level");
        else {
            cx g = c_div(p[0][1], p[0][0]);
            al_ln("Gradient of the radius: \1%t\2%t\2%s%s", p[0][1], p[0][0], strcmp(tx(g), al_fr(p[0][1], p[0][0])) ? "=" : "", strcmp(tx(g), al_fr(p[0][1], p[0][0])) ? tx(g) : "");
            al_ln("The tangent is at right angles to it: gradient=-1\xb9%b=%t", g, m);
        }
        ln_through(&o, m, p[0], "Tangent");
        al_ans("Gradient of tangent", m);
    }
    al_text("Tangent", ln_text(&o));
    if(!o.up && !is0(o.m)) {
        al_text("Tangent, no fractions", ln_whole(&o));
        cx x0 = c_neg(c_div(o.c, o.m));
        al_ln("y=0: x=%t", x0);
        al_text("It crosses the axes at", al_say("(%t, 0), (0, %t)", x0, o.c));
    }
    if(nx) {
        if(!al_num2(x[0])) return g_fail("Tangent goes through\0" "Numbers only");
        bool on = o.up ? al_zero(c_sub(o.up, x[0][0])) : al_zero(c_sub(c_add(c_mul(o.m, x[0][0]), o.c), x[0][1]));
        if(!o.up) al_ln("x=%t: y=%t, %s", x[0][0], x_add(c_mul(o.m, x[0][0]), o.c), on ? "so it does" : "so it does not");
        snprintf(t, sizeof t, "Through %s", sci_flat(al_pt(x[0][0], x[0][1])));
        sci_ans_text(t, on ? "yes" : "no");
    }
    return true;
}

/* what comes after y= (or f(x)=), typed or not; 0: sci_fail was called */
static cx al_side(cx y, char const *name)
{
    if(c_type(y) != C_REL) return y;
    if(c_kind(y) == R_EQ && c_type(c_arg(y, 0)) == C_SYM && c_kind(c_arg(y, 0)) == AL_Y) return c_arg(y, 1);
    sci_fail(name, "Type it as y=...");
    return 0;
}
static char const *al_rhs(char const *cd) { char const *p = strchr(cd, '='); return p ? p + 1 : cd; }
/* a quadratic from its equation, or from what its sketch shows */
static cx qg_y;                             /* for the graph */
static double qg_x[2];
static sci_field_t const quad_f[] = {
    F_ALG('E', "Its equation", "(y=x\4""2\2-6x+4)"), F_ALG('R', "It crosses the x-axis at", "(from a sketch: -2, 8)"),
    F_ALG('C', "It crosses the y-axis at", "(from a sketch)"), F_ALG('T', "Turning point", "(from a sketch: (3,-4))"),
    F_ALG('S', "Solve with the graph", "(an equation to solve)"),
};
static bool quad_calc(void)
{
    if(!al_start()) return false;
    cx y = al_in('E', "Its equation"), rt[9], tp[1][2], cy, c[5], x = c_sym(AL_X);
    int nr = al_bad ? 0 : al_list('R', "It crosses the x-axis at", rt, NULL, 9), nt = al_bad ? -1 : al_points('T', "Turning point", tp, 1);
    if(al_bad || nt < 0) return false;
    if((cy = al_in('C', "It crosses the y-axis at")) == 0 && al_bad) return false;
    al_main = AL_X;
    qg_y = 0;
    if(y) {
        if(!(y = al_side(y, "Its equation"))) return false;
        if(nr || nt || cy) return g_fail("Too much typed\0" "The equation, or what the sketch shows");
        y = cas_expand(y);
        al_ln("y=%h", al_rhs(sci_alg('E')));
    }
    else if(nr) {
        if(nr > 2) return g_fail("It crosses the x-axis at\0" "One or two numbers");
        cx r2 = nr > 1 ? rt[1] : rt[0], h = c_div(c_add(rt[0], r2), ci(2));
        if(cas_has_letter(h)) return g_fail("It crosses the x-axis at\0" "Numbers only");
        if(nt && cy) return g_fail("Too much typed\0" "The turning point and one other point");
        if(nt && nr > 1) {                  /* both roots and the turning point: they agree, and its height gives a */
            if(!al_num2(tp[0])) return g_fail("Turning point\0" "Numbers only");
            if(!al_zero(c_sub(h, tp[0][0]))) return g_fail("Check the values\0" "The turning point is halfway between the roots");
            cx k = x_mul(c_sub(h, rt[0]), c_sub(h, r2)), a = is0(k) ? k : c_div(tp[0][1], k);
            if(is0(a)) return g_fail("Check the values\0" "The turning point and the roots do not fit");
            al_ln("The turning point is halfway between: x=\1%t+%b\2""2\2=%t", rt[0], r2, h);
            al_ln("y=a%b%b, and x=%t gives a" S_X "%b=%t, so a=%t", c_sub(x, rt[0]), c_sub(x, r2), h, k, tp[0][1], a);
            y = x_mul(a, c_mul(c_sub(x, rt[0]), c_sub(x, r2)));
            al_text("Equation", al_say("y=%t", y));
            goto graph;
        }
        if(nt) {                            /* the turning point and a root */
            if(!al_num2(tp[0])) return g_fail("Turning point\0" "Numbers only");
            cx w1 = c_sub(rt[0], tp[0][0]);
            if(al_zero(w1)) return g_fail("It crosses the x-axis at\0" "That is the turning point itself");
            cx a = x_mul(c_neg(tp[0][1]), c_powi(w1, -2));
            if(is0(a)) return g_fail("Check the values\0" "The turning point is not the only one at that height");
            al_ln("y=a(%D)\4""2\2%s%t, and x=%t gives 0, so a=%t", c_sub(x, tp[0][0]), al_neg(tp[0][1]) ? "" : "+", tp[0][1], rt[0], a);
            y = x_add(c_mul(a, c_powi(c_sub(x, tp[0][0]), 2)), tp[0][1]);
            al_text("Equation", al_say("y=%t", y));
            goto graph;
        }
        if(nr > 1) sci_ans_text("Roots", sci_flat(al_say("x=%t and x=%t", rt[0], r2))); else al_ans("Root", rt[0]);
        sci_line("The roots are where the graph crosses the x-axis");
        al_ln("The turning point is halfway between: x=\1%t+%b\2""2\2=%t", rt[0], r2, h);
        if(!cy && *sci_alg('S')) return g_fail("Not enough values\0" "Type where it crosses the y-axis too");
        if(!cy) { al_ans("Turning point, x", h); return true; }
        cx k = c_mul(rt[0], r2);
        if(cas_has_letter(cy)) return g_fail("It crosses the y-axis at\0" "A number");
        if(is0(k)) return g_fail("It crosses the y-axis at\0" "It goes through (0, 0): this gives nothing more");
        cx a = c_div(cy, k), f = c_mul(c_sub(x, rt[0]), c_sub(x, r2));
        if(is0(a)) return g_fail("It crosses the y-axis at\0" "Not 0 with these roots");
        al_ln("y=a%b%b, and x=0 gives a" S_X "%b=%t, so a=%t", c_sub(x, rt[0]), c_sub(x, r2), k, cy, a);
        y = x_mul(a, f);
        al_text("Equation", al_say("y=%t", y));
    }
    else if(nt) {
        if(!al_num2(tp[0]) || (cy && cas_has_letter(cy))) return g_fail("Turning point\0" "Numbers only");
        cx s = c_powi(c_sub(x, tp[0][0]), 2), a = ci(1);
        if(cy) {
            if(is0(tp[0][0])) return g_fail("It crosses the y-axis at\0" "That is the turning point itself");
            a = c_div(c_sub(cy, tp[0][1]), c_powi(tp[0][0], 2));
            if(is0(a)) return g_fail("Check the values\0" "The turning point is not the only one at that height");
            al_ln("y=a(%D)\4""2\2%s%t, and x=0 gives %t, so a=%t", c_sub(x, tp[0][0]), al_neg(tp[0][1]) ? "" : "+", tp[0][1], cy, a);
        }
        else sci_check("For y=x\4""2\2+bx+c. If it starts with another number, type the y-axis crossing too");
        y = x_add(c_mul(a, s), tp[0][1]);
        al_text("Equation", al_say("y=%t", y));
    }
    else return g_fail("Not enough values\0" "The equation, or what the sketch shows");
    graph:;
    int d = cas_poly(y, AL_X, c, 4);
    for(int i = 0; i <= d; i++) if(cas_has_letter(c[i])) d = -1;
    if(d < 1 || cas_error) return g_fail("Its equation\0" "Powers of x and numbers only");
    cx eq = al_in('S', "Solve with the graph");
    if(al_bad) return false;
    qg_y = y; qg_x[0] = -6; qg_x[1] = 6;
    if(eq) {                                /* y=f is drawn, g=0 is wanted: the line y=f-k g */
        if(!al_eqn(eq, "Solve with the graph")) return false;
        cx g = x_sub(c_arg(eq, 0), c_arg(eq, 1)), z[5];
        int m = cas_poly(g, AL_X, z, 4);
        for(int i = 0; i <= m; i++) if(cas_has_letter(z[i])) m = -1;
        if(m != d || d < 2) return g_fail("Solve with the graph\0" "Its highest power must be the graph's");
        cx k = c_div(c[d], z[d]), r = x_sub(y, c_mul(k, g)), w1[2];
        if(cas_poly(r, AL_X, w1, 1) < 0) return g_fail("Solve with the graph\0" "No straight line does this");
        al_ln("%h", sci_alg('S'));
        al_ln("Make one side the graph's %t:", y);
        al_ln("%t=%D", y, r);
        char t[80];
        snprintf(t, sizeof t, "y=%s", sci_flat(txd(r)));
        sci_ans_text("Line to draw", t);
        sci_line("Read x where the line crosses the curve");
        if(d == 2) { cx q[3]; cas_poly(g, AL_X, q, 2); sci_line("To check:"); al_nr = 0; if(al_quad(q, AL_X, HOW_AUTO)) for(int i = 0; i < al_nr; i++) { al_name(t, sizeof t, AL_X, i, al_nr); al_ans(t, al_r[i]); } else sci_ans_text("Solutions", "none, they do not meet"); }
        return true;
    }
    if(d != 2) return sci_fail(d == 1 ? "That is a straight line" : "Not a quadratic", d == 1 ? "Use Straight Line" : "Only x\xe5\xc2, x and numbers");
    cx h = c_div(c[1], c_mul(ci(2), c[2])), k = x_sub(c[0], c_mul(c[2], c_powi(h, 2)));
    bool up = al_pos(c[2]);
    char const *tk = tx(k);
    if(!is0(h)) {
        cx hh = c_powi(h, 2);
        if(is1(c[2])) al_ln("Half of %t is %t: (%D)\4""2\2-%b\4""2\2%s%t", c[1], h, c_add(x, h), al_neg(h) ? c_neg(h) : h, al_neg(c[0]) ? "" : "+", c[0]);
        else {
            cx in = c_add(c_powi(x, 2), c_mul(c_div(c[1], c[2]), x));
            al_ln("=%s(%t)%s%t", c_is(c[2], -1) ? "-" : tx(c[2]), in, al_neg(c[0]) ? "" : "+", c[0]);
            al_ln("=%s((%D)\4""2\2-%t)%s%t", c_is(c[2], -1) ? "-" : tx(c[2]), c_add(x, h), hh, al_neg(c[0]) ? "" : "+", c[0]);
        }
    }
    char sq[120];
    snprintf(sq, sizeof sq, is0(h) ? "%s%s\4""2\2%s%s" : "%s(%s)\4""2\2%s%s", is1(c[2]) ? "" : c_is(c[2], -1) ? "-" : tx(c[2]), txd(c_add(x, h)), is0(k) || *tk == '-' ? "" : "+", is0(k) ? "" : tk);
    if(!is0(h)) sci_line("y=%s", sq);
    al_ln("The square is 0 when x=%t: the turning point", c_neg(h));
    al_text("Turning point", al_pt(c_neg(h), k));
    sci_ans_text("It is a", up ? "minimum" : "maximum");
    al_text("Completed square", sq);
    al_ans("Crosses the y-axis at", c[0]);
    if(!nr) {
        al_ln("Roots, y=0: %t=0", y);
        al_nr = 0;
        if(!al_quad(c, AL_X, HOW_AUTO)) sci_ans_text("Roots", "none: it misses the x-axis");
        else for(int i = 0; i < al_nr; i++) al_ans(al_nr == 1 ? "Root" : i ? "2nd root" : "1st root", al_r[i]);
    }
    sci_ans_text("Line of symmetry", sci_flat(al_say("x=%t", c_neg(h))));
    double x0 = -al_val(h), w1 = 3, D = al_val(c[1]) * al_val(c[1]) - 4 * al_val(c[2]) * al_val(c[0]);
    if(D > 0) w1 = fmax(1, sqrt(D) / fabs(al_val(c[2])) / 2 * 1.9);
    w1 = fmax(w1, fabs(x0) * 1.2);
    qg_x[0] = x0 - w1; qg_x[1] = x0 + w1;
    return true;
}
static void quad_graph(void)
{
    double a = qg_x[0], b = qg_x[1], lo = 0, hi = 0, py = 0;
    if(!qg_y) return;
    for(int i = 0; i <= 60; i++) { double y = al_at(qg_y, AL_X, a + (b - a) * i / 60); lo = fmin(lo, y); hi = fmax(hi, y); }
    double m = (hi - lo) * 0.14;
    sci_axes(a, b, lo - m, hi + m, NULL, NULL);
    if(a < 0 && b > 0) { sci_plot(0, lo - m, 0, hi + m, 0); }
    sci_plot(a, 0, b, 0, 0);
    for(int i = 0; i <= 90; i++) { double x = a + (b - a) * i / 90, y = al_at(qg_y, AL_X, x); if(i) for(int k = 0; k < 2; k++) sci_plot(x - (b - a) / 90, py, x, y, 0x001f); py = y; }
    cx c[3];
    if(cas_poly(qg_y, AL_X, c, 2) != 2) return;
    double A = al_val(c[2]), B = al_val(c[1]), C = al_val(c[0]), h = -B / 2 / A, D = B * B - 4 * A * C, up = (hi - lo) * 0.05;
    char t[40];
    snprintf(t, sizeof t, "(%s, %s)", sci_n(h, -5), sci_n(al_at(qg_y, AL_X, h), -5));
    sci_dot(h, al_at(qg_y, AL_X, h), 0); sci_note_at(h + (b - a) * 0.02, al_at(qg_y, AL_X, h) + (A > 0 ? -0.2 * up : 2 * up), t);
    if(D > 0) for(int s = -1; s < 2; s += 2) { double r = h + s * sqrt(D) / 2 / fabs(A); sci_dot(r, 0, 0); sci_note_at(r + (b - a) * 0.015, 2 * up, sci_n(r, -3)); }
    if(a < 0 && b > 0) sci_dot(0, C, 0);
}

//--- Moving a graph -------------------------------------------------------------------------------------------------------------

static void mv_say(cx a, cx b)              /* a to the right, b up, in words and as a vector */
{
    char t[100] = "";
    if(!is0(a)) snprintf(t, sizeof t, "%s %s", sci_flat(tx(al_neg(a) ? c_neg(a) : a)), al_neg(a) ? "left" : "right");
    if(!is0(b)) { int k = (int)strlen(t); snprintf(t + k, sizeof t - k, "%s%s %s", k ? ", " : "", sci_flat(tx(al_neg(b) ? c_neg(b) : b)), al_neg(b) ? "down" : "up"); }
    sci_ans_text("Translation", t);
    sci_ans_text("Vector, top (x)", sci_flat(tx(a)));
    sci_ans_text("Vector, bottom (y)", sci_flat(tx(b)));
}
static sci_field_t const mov_f[] = {
    F_ALG('F', "New graph", "(y=f(-x)+2)"), F_ALG('P', "Point on the old graph", "((2,5), empty: none)"), F_ALG('M', "It moves to", "(only if the question says)"),
    F_ALG('G', "Equation before", "(y=x\xe5\xc2)"), F_ALG('N', "Equation after", "(y=(x+3)\xe5\xc2)"),
};
/* new(x) = s f(t x + a) + b, done in order */
static void mv_do(int s, int t, cx a, cx b, bool both)
{
    bool tr = !is0(a) || !is0(b);
    if(!is0(a)) al_ln(al_neg(a) ? "x%t in place of x: %t to the right" : "x+%t in place of x: %t to the left", a, al_neg(a) ? c_neg(a) : a);
    if(t < 0) sci_line("-x in place of x: reflection in the y-axis");
    if(s < 0) sci_line("- in front of f: reflection in the x-axis");
    if(!is0(b)) al_ln(al_neg(b) ? "%t after it: %t down" : "+%t after it: %t up", b, al_neg(b) ? c_neg(b) : b);
    if(t < 0) sci_ans_text("Reflection in the", "y-axis");
    if(s < 0) sci_ans_text("Reflection in the", "x-axis");
    if(tr) {
        if((s < 0 || t < 0) && (!is0(a) && both)) sci_check("Move across first, then reflect, then move up or down");
        else if(s < 0 || t < 0) sci_check("Reflect first, then translate");
        mv_say(c_neg(a), b);
    }
    if(!tr && s > 0 && t > 0) sci_ans_text("Change", "none, the same graph");
}
static bool move_calc(void)
{
    if(!al_start()) return false;
    char const *cd = al_rhs(sci_alg('F'));
    cx p[4][2], m[1][2], g = al_in('G', "Equation before"), nw = al_in('N', "Equation after"), x = c_sym(AL_X);
    int np = al_points('P', "Point on the old graph", p, 4), nm = np < 0 ? -1 : al_points('M', "It moves to", m, 1);
    if(al_bad || nm < 0) return false;
    if((g && !(g = al_side(g, "Equation before"))) || (nw && !(nw = al_side(nw, "Equation after")))) return false;
    al_main = AL_X;
    if(nm) {                                /* a translation from one point: the new equation */
        if(np != 1 || !al_num2(p[0]) || !al_num2(m[0])) return g_fail("Point on the old graph\0" "One point, and where it moves to");
        if(*cd || nw) return g_fail("Too much typed\0" "Two points say how it moves");
        cx a = x_sub(m[0][0], p[0][0]), b = x_sub(m[0][1], p[0][1]), in = c_sub(x, a);
        if(is0(a) && is0(b)) return g_fail("It moves to\0" "The same point");
        bool sx = is0(a), sy = is0(b), ox = al_zero(c_add(p[0][0], m[0][0])), oy = al_zero(c_add(p[0][1], m[0][1]));
        static char const *const how[] = { "Reflection in the x-axis, y", "Reflection in the y-axis, y", "Half turn about O, y" }, *const eq[] = { "-f(x)", "f(-x)", "-f(-x)" };
        for(int k = 0; k < 3; k++) {            /* a point can't tell these from a translation: all are named */
            if(!(k == 0 ? sx && oy : k == 1 ? sy && ox : ox && oy)) continue;
            sci_ans_text(how[k], eq[k]);
            sci_line("%s to %s fits %s: y=%s", al_pt(p[0][0], p[0][1]), al_pt(m[0][0], m[0][1]), k == 0 ? "a reflection in the x-axis" : k == 1 ? "a reflection in the y-axis" : "a half turn about O", eq[k]);
            if(g) { cx r = cas_subst(g, AL_X, k ? c_neg(x) : x); al_text("Then y", tx(cas_expand(k == 1 ? r : c_neg(r)))); }
        }
        if((sx && oy) || (sy && ox) || (ox && oy)) sci_check("!One point fits more than one: turned over is a reflection, the same way up a translation");
        sci_line("From %s to %s: a translation", al_pt(p[0][0], p[0][1]), al_pt(m[0][0], m[0][1]));
        al_ln("x: %t-%b=%t, y: %t-%b=%t", m[0][0], p[0][0], a, m[0][1], p[0][1], b);
        mv_say(a, b);
        char t[80];
        snprintf(t, sizeof t, "f(%s)%s%s", sci_flat(txd(in)), is0(b) || al_neg(b) ? "" : "+", is0(b) ? "" : sci_flat(tx(b)));
        if(!is0(a)) al_ln("%t to the %s: %D in place of x", al_neg(a) ? c_neg(a) : a, al_neg(a) ? "left" : "right", in);
        sci_ans_text("New graph, y", t);
        if(g) { cx r = c_add(cas_subst(g, AL_X, in), b); sci_line("y=%s", al_put(al_rhs(sci_alg('G')), 'x', al_br(txd(in)))); al_text("New equation, y", tx(cas_expand(r))); }
        else sci_check("f is the graph before: for tan x write tan, for sin x sin");
        return true;
    }
    if(!*cd) {
        if(!g || !nw) return g_fail("Not enough values\0" "The new graph, or the equation before and after");
        cx c[7], z[7];
        cx G = cas_expand(g), N = cas_expand(nw);
        int d = cas_poly(G, AL_X, c, 6), e = cas_poly(N, AL_X, z, 6);
        for(int i = 0; i <= d; i++) if(cas_has_letter(c[i])) d = -1;
        for(int i = 0; i <= e; i++) if(cas_has_letter(z[i])) e = -1;
        if(d < 1 || e < 1) return g_fail("Can't compare these\0" "Only powers of x and numbers");
        al_ln("Before: y=%h", al_rhs(sci_alg('G')));
        al_ln("After: y=%h", al_rhs(sci_alg('N')));
        if(al_zero(c_sub(G, N))) { mv_do(1, 1, ci(0), ci(0), false); return true; }
        /* a reflection alone comes before a translation, that before both */
        for(int k = 0; k < 6; k++) {
            int s = k == 0 || k == 3 ? -1 : 1, t = k == 1 || k == 4 ? -1 : 1;
            cx f = x_mul(c_int(s), cas_subst(G, AL_X, c_mul(c_int(t), x))), a = ci(0), b = ci(0), q[7];
            if(k == 5) break;
            if(k >= 2) {
                if(cas_poly(f, AL_X, q, 6) != e || c_cmp(q[e], z[e])) continue;
                if(d > 1) a = c_div(c_sub(z[e - 1], q[e - 1]), c_mul(c_int(e), q[e]));      /* f(x+a) */
                f = cas_expand(cas_subst(f, AL_X, c_add(x, a)));
                b = x_sub(cas_subst(N, AL_X, ci(0)), cas_subst(f, AL_X, ci(0)));
                f = x_add(f, b);
            }
            if(!al_zero(c_sub(f, N))) continue;
            if(t < 0) a = c_neg(a);
            if(d == 1 && !is0(b)) sci_check("A line can move in many ways: this is one");
            mv_do(s, t, a, b, true);
            return true;
        }
        return g_fail("Not a move or a reflection\0" "GCSE graphs only slide or reflect");
    }
    /* s f(t x + a) + b, as typed */
    char const *t[10];
    int sg[10], n = al_split(cd, t, sg, 10), s = 0, dir = 1;
    cx b = ci(0), a = ci(0), c[2];
    for(int i = 0; i < n; i++) {
        char const *u = t[i];
        if(isalpha((unsigned char)*u) && u[1] == '(' && u[strlen(u) - 1] == ')') {
            char in[100];
            if(s) return g_fail("New graph\0" "f only once: f(-x)+2");
            snprintf(in, sizeof in, "%s", u + 2);
            in[strlen(in) - 1] = 0;
            cx v = al_parse(in);
            if(!v || cas_poly(cas_expand(v), AL_X, c, 1) != 1 || cas_has_letter(c[0])) return g_fail("New graph\0" "Type it as f(x+3) or f(-x)+2");
            if(!is1(c[1]) && !c_is(c[1], -1)) return g_fail("A stretch\0" "Not in GCSE: only moves and reflections");
            s = sg[i]; dir = is1(c[1]) ? 1 : -1; a = c[0];
        }
        else if(strchr(u, '(')) return g_fail("New graph\0" "f(x+3), -f(x), f(-x)+2: no number before f");
        else { cx v = al_parse(u); if(!v || cas_has_letter(v)) return g_fail("New graph\0" "Type it as f(x+3) or f(-x)+2"); b = sg[i] < 0 ? c_sub(b, v) : c_add(b, v); }
    }
    if(!s) return g_fail("New graph\0" "Type it as f(x+3) or f(-x)+2");
    if(nw) return g_fail("Too much typed\0" "The new graph with f, or both equations");
    b = cas_expand(b);
    al_ln("y=%h", cd);
    mv_do(s, dir, a, b, true);
    for(int i = 0; i < np; i++) {
        if(!al_num2(p[i])) return g_fail("Point on the old graph\0" "Numbers only");
        cx X = x_mul(c_int(dir), c_sub(p[i][0], a)), Y = x_add(c_mul(c_int(s), p[i][1]), b);
        char nm[60];
        sci_line("%s goes to %s", al_pt(p[i][0], p[i][1]), al_pt(X, Y));
        snprintf(nm, sizeof nm, "%s goes to", sci_flat(al_pt(p[i][0], p[i][1])));
        al_text(nm, al_pt(X, Y));
    }
    if(g) {
        cx in = c_add(c_mul(c_int(dir), x), a), r = c_add(c_mul(c_int(s), cas_subst(g, AL_X, in)), b);
        char const *u = al_put(al_rhs(sci_alg('G')), 'x', al_br(txd(in)));
        sci_line(s < 0 ? "y=-(%s)%s%s" : "y=%s%s%s", u, is0(b) || al_neg(b) ? "" : "+", is0(b) ? "" : tx(b));
        cx z = cas_expand(r);
        al_text("New equation, y", tx(cas_error || !z ? r : z));
    }
    return true;
}

//--- A drawn curve ----------------------------------------------------------------------------------------------------------------

static sci_field_t const cur_f[] = {
    { 'K', "The graph is", .opts = "Distance and time|Speed and time|Another graph" },
    { 'M', "Work out", .opts = "Gradient at a point|Average rate of change|Area under it" },
    { 'A', "1st point", NULL, NULL, SF_ALG | SF_EXACT, .ph = "((1,4))", .when = 'M', .on = 3 }, { 'B', "2nd point", NULL, NULL, SF_ALG | SF_EXACT, .ph = "((5,12))", .when = 'M', .on = 3 },
    { 'S', "Width of each strip", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(in x)", .when = 'M', .on = 4 }, { 'H', "Heights at the strips", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(0, 5, 8, 9)", .when = 'M', .on = 4 },
    { 'C', "The curve bends", .opts = "(not asked)|Over, like a hill|Up, like a cup", .when = 'M', .on = 4 },
};
static bool curve_calc(void)
{
    if(!al_start()) return false;
    int k = sci_opt('K'), how = sci_opt('M');
    if(how == 2) {
        cx h[9], w1 = al_in('S', "Width of each strip");
        int n = al_bad ? 0 : al_list('H', "Heights at the strips", h, NULL, 9);
        if(al_bad) return false;
        if(!w1 || !(al_pos(w1))) return g_fail("Width of each strip\0" "A number more than 0");
        if(n < 2) return g_fail("Heights at the strips\0" "Read y at each strip's edge, with commas");
        cx sum = ci(0);
        for(int i = 0; i < n; i++) if(cas_has_letter(h[i]) || al_neg(h[i])) return g_fail("Heights at the strips\0" "Numbers, 0 or more");
        for(int i = 1; i < n; i++) {
            cx a = cas_simplify(c_div(c_mul(c_add(h[i - 1], h[i]), w1), ci(2)));
            sum = c_add(sum, a);
            if(is0(h[i - 1]) || is0(h[i])) al_ln("Strip %i, triangle: \1""1\2""2\2" S_X "%t" S_X "%t=%s", i, w1, is0(h[i]) ? h[i - 1] : h[i], sci_n(al_val(a), -8));
            else al_ln("Strip %i, trapezium: \1""1\2""2\2(%t+%t)" S_X "%t=%s", i, h[i - 1], h[i], w1, sci_n(al_val(a), -8));
        }
        sci_line("Total=%s", sci_n(al_val(sum), -8));
        sci_ans("Area, estimate", al_val(sum), "", SCI_PLAIN);
        sci_ans_text("It represents", k == 0 ? "nothing on this graph" : k == 1 ? "distance travelled" : "unit of y \xa9 unit of x");
        if(k == 0) sci_check("Distance is the area under a speed and time graph");
        int c = sci_opt('C');
        if(c == 1) { sci_line("The strips' tops are under the curve"); sci_ans_text("It is an", "underestimate"); }
        if(c == 2) { sci_line("The strips' tops are above the curve"); sci_ans_text("It is an", "overestimate"); }
        return true;
    }
    cx a[1][2], b[1][2];
    int na = al_points('A', "1st point", a, 1), nb = na < 0 ? -1 : al_points('B', "2nd point", b, 1);
    if(nb < 0) return false;
    if(!na || !nb) return sci_fail("Not enough values", how ? "The curve's points at both ends" : "Draw the tangent, read two points on it");
    if(!al_num2(a[0]) || !al_num2(b[0])) return g_fail("Points\0" "Numbers only");
    cx dx = x_sub(b[0][0], a[0][0]), dy = x_sub(b[0][1], a[0][1]);
    if(is0(dx)) return g_fail("Points\0" "They need different x values");
    double m = al_val(dy) / al_val(dx);
    sci_line(how ? "Join the two points on the curve" : "Draw a tangent at the point: a ruler that just touches the curve");
    if(!how) sci_line("Two points on the tangent, far apart: %s, %s", al_pt(a[0][0], a[0][1]), al_pt(b[0][0], b[0][1]));
    al_ln("Gradient=\1%t-%b\2%t-%b\2=\1%t\2%t\2", b[0][1], a[0][1], b[0][0], a[0][0], dy, dx);
    sci_line("=%s", sci_n(m, -5));
    sci_ans(how ? "Average rate of change" : "Gradient, estimate", m, "", 0);
    sci_ans_text("It represents", k == 0 ? (how ? "average speed" : "speed at that time") : k == 1 ? (how ? "average acceleration" : "acceleration at that time") : "change in y for each 1 of x");
    if(k == 0 && m < 0) sci_check("Negative: moving back, at a speed of %s", sci_n(-m, -5));
    if(k == 1 && m < 0) sci_check("Negative: slowing down");
    if(!how) sci_check("Your tangent gives a value near this: mark schemes accept a range");
    return true;
}

/* equations with letters, found from points on their graphs, one after the other */
static sci_field_t const pts_f[] = {
    F_ALG('E', "Equation", "(y=k\4x\2)"), F_ALG('P', "Points on it", "((3,27),(2,p))"),
    F_ALG('F', "2nd equation", "(empty: none)"), F_ALG('Q', "Points on it ", "((2,p),(1,r))"), { 'S', "The letters are", .opts = "Any number|Positive" }, F_ALG('W', "Then work out", "(empty: nothing)"),
};
static bool points_calc(void)
{
    if(!al_start() || !al_need('E', "Type the equation") || !al_need('P', "Type a point on it")) return false;
    cx e[2] = { al_in('E', "Equation"), 0 }, p[8][2], known[6];
    int of[8], n, ks[6], nk = 0;
    if(!e[0] || !al_eqn(e[0], "The equation")) return false;
    e[1] = al_in('F', "2nd equation");
    if(al_bad || (e[1] && !al_eqn(e[1], "2nd equation"))) return false;
    if((n = al_points('P', "Points on it", p, 4)) < 0) return false;
    int xs[2] = { AL_X, AL_X }, ys[2] = { AL_Y, AL_Y };
    for(int i = 0; i < 2 && e[i]; i++) {
        int l[6], m = al_lets(e[i], l), u = -1, only = 0;
        cx L = c_arg(e[i], 0);
        if(al_has_sym(e[i], AL_X) || al_has_sym(e[i], AL_Y)) continue;
        for(int j = 0; j < m; j++) if(l[j] != 'K' - 'A' && (c_type(L) != C_SYM || l[j] != c_kind(L))) { u = l[j]; only++; }
        if(c_type(L) != C_SYM || only != 1) return g_fail("Equation\0" "Which letter goes across? Use x and y");
        ys[i] = c_kind(L); xs[i] = u;
        sci_check("Points are (%c, %c)", al_ch(u), al_ch(ys[i]));
    }
    int n2 = al_points('Q', "Points on it ", p + n, 4);
    if(n2 < 0) return false;
    if(n2 && !e[1]) return g_fail("2nd equation\0" "Its points need it");
    for(int i = 0; i < n + n2; i++) of[i] = i >= n;
    n += n2;
    bool used[8] = { false };
    int left = n;
    for(bool go = true; go && left; ) {
        go = false;
        for(int i = 0; i < n; i++) {
            if(used[i]) continue;
            cx z = e[of[i]], X = p[i][0], Y = p[i][1];
            char const *cd = sci_alg(of[i] ? 'F' : 'E');
            for(int j = 0; j < nk; j++) { X = cas_subst(X, ks[j], known[j]); Y = cas_subst(Y, ks[j], known[j]); }
            char const *w1 = al_sh(cd);
            for(int j = 0; j < nk; j++) if(!c_free_of(z, ks[j])) { w1 = al_put(w1, al_ch(ks[j]), al_br(tx(known[j]))); }
            /* y first: x may be put where a letter y stands */
            w1 = al_put(w1, al_ch(ys[of[i]]), al_br(tx(Y))); w1 = al_put(w1, al_ch(xs[of[i]]), al_br(tx(X)));
            cx L = c_arg(z, 0), R = c_arg(z, 1);
            for(int j = 0; j < nk; j++) { L = cas_subst(L, ks[j], known[j]); R = cas_subst(R, ks[j], known[j]); }
            L = cas_subst(cas_subst(L, ys[of[i]], Y), xs[of[i]], X); R = cas_subst(cas_subst(R, ys[of[i]], Y), xs[of[i]], X);
            int l[6], nl = al_lets(c_rel(R_EQ, L, R), l);
            if(nl > 1) continue;
            sci_line("%s: %s", al_pt(X, Y), w1);
            used[i] = go = true; left--;
            if(!nl) {
                double a = al_val(L), b = al_val(R);
                bool on = isfinite(a) && isfinite(b) && fabs(a - b) <= 1e-9 * (1 + fabs(a));
                sci_line("%s=%s: %s", sci_n(a, -7), sci_n(b, -7), on ? "true, the point fits" : "not true, the point does not fit");
                char t[60];
                snprintf(t, sizeof t, "Is %s on it", sci_flat(al_pt(p[i][0], p[i][1])));
                sci_ans_text(t, on ? "yes" : "no");
                continue;
            }
            int k = al_solve(cas_simplify(L), cas_simplify(R), l[0], HOW_AUTO);
            if(k < 0) return false;
            if(k == 2) continue;
            if(!k) return g_fail("No value fits\0" "Check the equation and the points");
            for(int j = 0; sci_opt('S') && j < al_nr; ) if(al_val(al_r[j]) <= 0) { for(int y = j; y + 1 < al_nr; y++) al_r[y] = al_r[y + 1]; al_nr--; } else j++;
            if(!al_nr) return g_fail("No positive value\0" "Check the points, or choose any number");
            if(al_nr > 1) {
                if(left) return g_fail("Two values fit\0" "Choose Positive if the question says so");
                al_roots(l[0], false);
                return true;
            }
            char t[2] = { al_ch(l[0]), 0 };
            if(c_type(L) == C_SYM && c_type(R) != C_NUM) al_ln("%s=%t", t, al_r[0]);
            al_ans(t, al_r[0]);
            if(nk < 6) { ks[nk] = l[0]; known[nk++] = al_r[0]; }
        }
        if(go || !left) continue;
        /* two of them with the same two letters, both lines: together */
        for(int i = 0; i < n && !go; i++) for(int j = i + 1; j < n && !go; j++) {
            if(used[i] || used[j]) continue;
            cx q[2], v1, v2;
            int l[2][6], m[2];
            char ty[2][120];
            for(int o = 0; o < 2; o++) {
                int at = o ? j : i;
                cx L = c_arg(e[of[at]], 0), R = c_arg(e[of[at]], 1), X = p[at][0], Y = p[at][1];
                for(int y = 0; y < nk; y++) { L = cas_subst(L, ks[y], known[y]); R = cas_subst(R, ks[y], known[y]); X = cas_subst(X, ks[y], known[y]); Y = cas_subst(Y, ks[y], known[y]); }
                L = cas_simplify(cas_subst(cas_subst(L, ys[of[at]], Y), xs[of[at]], X)); R = cas_simplify(cas_subst(cas_subst(R, ys[of[at]], Y), xs[of[at]], X));
                q[o] = c_rel(R_EQ, L, R);
                m[o] = al_lets(q[o], l[o]);
                snprintf(ty[o], sizeof ty[0], "%s=%s", tx(L), tx(R));
            }
            if(m[0] != 2 || m[1] != 2 || l[0][0] != l[1][0] || l[0][1] != l[1][1]) continue;
            if(al_deg2(q[0], l[0][0], l[0][1]) != 1 || al_deg2(q[1], l[0][0], l[0][1]) != 1) {
                int a = l[0][0], b = l[0][1];
                cx c[2], P = c_sub(c_arg(q[0], 1), c_arg(q[0], 0));
                if(cas_poly(P, a, c, 1) != 1 || is0(c[1])) { a = b; b = l[0][0]; }      /* (x-a)^2+b: b is the one alone */
                if(cas_poly(P, a, c, 1) != 1 || is0(c[1])) continue;
                cx ex = cas_simplify(c_neg(c_div(c[0], c[1])));
                sci_line("(1) %s: %s", al_pt(p[i][0], p[i][1]), ty[0]);
                sci_line("(2) %s: %s", al_pt(p[j][0], p[j][1]), ty[1]);
                al_ln("From (1): %c=%t", al_ch(a), ex);
                cx L = cas_simplify(cas_subst(c_arg(q[1], 0), a, ex)), R = cas_simplify(cas_subst(c_arg(q[1], 1), a, ex));
                al_ln("Put it into (2): %t=%t", L, R);
                int k = al_solve(L, R, b, HOW_AUTO);
                if(k < 0) return false;
                if(!k) return g_fail("No value fits\0" "Check the equation and the points");
                for(int y = 0; sci_opt('S') && y < al_nr; ) if(al_val(al_r[y]) <= 0) { for(int z = y; z + 1 < al_nr; z++) al_r[z] = al_r[z + 1]; al_nr--; } else y++;
                if(!al_nr) return g_fail("No positive value\0" "Check the points, or choose any number");
                if(k != 1 || al_nr > 1) return g_fail("Two values fit\0" "Choose Positive if the question says so");
                v2 = al_r[0]; v1 = cas_simplify(cas_subst(ex, b, v2));
                al_ln("%c=%t, so %c=%t", al_ch(b), v2, al_ch(a), v1);
                char t[2] = { al_ch(a), 0 };
                al_ans(t, v1);
                t[0] = al_ch(b);
                al_ans(t, v2);
                if(nk < 5) { ks[nk] = a; known[nk++] = v1; ks[nk] = b; known[nk++] = v2; }
                used[i] = used[j] = go = true; left -= 2;
                continue;
            }
            sci_line("(1) %s: %s", al_pt(p[i][0], p[i][1]), ty[0]);
            sci_line("(2) %s: %s", al_pt(p[j][0], p[j][1]), ty[1]);
            if(!lin2(q, l[0][0], l[0][1], &v1, &v2, "(1)", "(2)", (char const *[]){ ty[0], ty[1] })) return sci_failed() ? false : sci_fail("Can't solve these", NULL);
            char t[2] = { al_ch(l[0][0]), 0 };
            al_ans(t, v1);
            t[0] = al_ch(l[0][1]);
            al_ans(t, v2);
            if(nk < 5) { ks[nk] = l[0][0]; known[nk++] = v1; ks[nk] = l[0][1]; known[nk++] = v2; }
            used[i] = used[j] = go = true; left -= 2;
        }
        if(!go) return g_fail("Not enough points\0" "Two letters are still unknown");
    }
    cx w1 = al_in('W', "Then work out");
    if(al_bad) return false;
    if(w1) {
        char const *u = al_sh(sci_alg('W'));
        for(int j = 0; j < nk; j++) { if(!c_free_of(w1, ks[j])) u = al_put(u, al_ch(ks[j]), al_br(tx(known[j]))); w1 = cas_subst(w1, ks[j], known[j]); }
        if(cas_has_letter(w1)) return g_fail("Then work out\0" "It has a letter that was not found");
        cx z = cas_simplify(w1);
        al_ln("%h=%s=%t", sci_alg('W'), u, z);
        al_ans("Then", z);
    }
    return true;
}

//--- To read -------------------------------------------------------------------------------------------------------------------------

static char const *const say_p[] = {
    "#Words", "3 more than x\tx+3", "3 less than x\tx-3", "twice x, double x\t2x", "half of x\t\1x\2""2\2", "x shared between 5\t\1x\2""5\2",
    "3 less than twice x\t2x-3", "x% of 80\t\1x\2""100\2" S_X "80", "the product\tmultiply them", "the sum\tadd them", "the difference\ttake away",
    "#Ages and money", "x in 5 years\tx+5", "x, 5 years ago\tx-5", "x tickets, 7 each\t7x", "x pence in pounds\t\1x\2""100\2",
    "#Time", "x an hour, each minute\t\1x\2""60\2", "x a minute, each hour\t60x",
    "#Ratio a : b = 3 : 5", "a is x, so b is\t\1""5x\2""3\2", "all of it\t\1""8x\2""3\2", "or say a=3k, b=5k",
    "#Number kinds", "Whole number\tn", "Even\t2n", "Odd\t2n+1", "Next even\t2n+2", "Next odd\t2n+3", "Multiple of 5\t5n", "Consecutive\tn, n+1, n+2", "Square number\tn\4""2\2", 0 };
static char const *const gsh_p[] = {
    "#Shape of y=...", "y=3\tlevel line", "x=3\tupright line", "y=2x+1\tstraight, going up", "y=-2x+1\tstraight, going down",
    "y=x\4""2\2\tU, a parabola", "y=-x\4""2\2\tupside-down U", "y=x\4""3\2\tup, flat at 0, up again", "y=-x\4""3\2\tdown, flat at 0, down",
    "y=\1""1\2x\2\ttwo curves, never", "\ttouch the axes", "y=2\4x\2\tclimbs faster and faster,", "\tthrough (0, 1)", "y=0.5\4x\2\tfalls to 0, through (0, 1)",
    "x\4""2\2+y\4""2\2=25\tcircle, centre (0, 0),", "\tradius 5",
    "#sin, cos, tan (degrees)", "y=sin x\twave from 0, top at 90", "y=cos x\twave from 1, 0 at 90", "\tboth repeat every 360", "y=tan x\t0 at 0, 180, 360;", "\tnever at 90, 270",
    "#Proportion", "y=kx\tline through (0, 0)", "y=\1k\2x\2\tfalls, never touches 0", 0 };
static char const *const mea_p[] = {
    "#Gradient: y for each 1 of x", "Distance and time\tspeed", "Speed and time\tacceleration", "Cost and number\tcost of one more", "Cost and time\tcost of each hour,", "\tday or minute", "Volume and time\trate of flow",
    "Steeper\tfaster", "Level\tstopped, or steady", "Going down\tgetting less",
    "#Where it meets the y-axis", "Cost\tfixed charge: cost at 0", "Volume, distance\tamount at the start",
    "#Area under the graph", "Speed and time\tdistance",
    "#A letter in a formula", "D=\1k\2""b\2\tk=D" S_X "b, the total", "\tshared out", "y=kx\tk is y for each 1 of x", "In y=mx+c\tm gradient, c start",
    "#Reading a graph", "Roots of f(x)=0\tx where it crosses", "\tthe x-axis", "Turning point\tlowest or highest point", "Solve f(x)=3\tx where the height is 3", "Two graphs cross\tboth equations true", "Another curve\tother values between", 0 };
static char const *const nl_p[] = {
    "#On a number line", "Open circle\tnot included: < or >", "Filled circle\tincluded: \x10 or \x12", "Arrow to the left\tless than", "Arrow to the right\tmore than", "Between two circles\t-4\x10x<1",
    "#In words", "x>3\tmore than 3, not 3", "x\x12""3\t3 or more, at least 3", "x\x10""3\t3 or less, at most 3", "x<3\tless than 3, not 3",
    "#Whole numbers (integers)", "-2\x10n<5\t-2, -1, 0, 1, 2, 3, 4", "greatest n\t4, as 5 is not in",
    "#Regions", "< or >\tdashed line", "\x10 or \x12\tsolid line", "y>...\tabove the line", "y<...\tbelow the line", "x>3\tright of x=3", 0 };
static char const *const spec_p[] = {
    "#Know these", "Square\t1, 4, 9, 16, 25, 36", "Cube\t1, 8, 27, 64, 125", "Triangular\t1, 3, 6, 10, 15, 21, 28", "nth triangular\t\1n(n+1)\2""2\2", "Fibonacci\t1, 1, 2, 3, 5, 8, 13", "Prime\t2, 3, 5, 7, 11, 13, 17", "Powers of 2\t1, 2, 4, 8, 16, 32",
    "#Rules", "Arithmetic (linear)\tadd the same", "nth term\tdn+(1st-d)", "Geometric\tmultiply by the same", "nth term\ta" S_X "r\4n-1\2", "Quadratic\t2nd differences same", "Term-to-term\thow to get the next", "Position-to-term\tnth term, uses n",
    "#Patterns of shapes", "Count each picture, find", "the nth term, check picture 1", 0 };


static sci_form_t const alg_forms[] = {
    SCI_FORM("Expand Brackets", "expand and simplify multiply out brackets bracket double triple three product cubic show that", exp_f, NULL, .calc = expand_calc, .exact = true,
        .note = "Two brackets first, then the answer times the third.|Show that it is: type the printed answer, and the last line says so."),
    SCI_FORM("Factorise", "factorise factorize fully common factor brackets difference of two squares quadratic letters", fac_f, NULL, .calc = factor_calc, .exact = true,
        .note = "Fully: take out every common factor first.|a\xe5\xc2-b\xe5\xc2=(a-b)(a+b)."),
    SCI_FORM("Algebraic Fractions", "algebraic fraction fractions simplify simplest form single fraction write as add subtract divide show that common denominator", frac_f, NULL, .calc = frac_calc, .exact = true,
        .note = "Factorise the top and the bottom, then cancel.|To add: the same denominator first.", .list = "Algebra Fractions"),
    SCI_FORM("Change the Subject", "make the subject of the formula rearrange change formula in terms of", subj_f, NULL, .calc = subject_calc, .exact = true,
        .note = "When the letter comes twice: get both on one side, then take it out as a factor."),
    SCI_FORM("Solve an Equation", "solve equation quadratic factorising factorise formula completing the square decimal places x= unknown both sides fraction", eq_f, NULL, .calc = eq_calc,
        .note = "Accuracy sets decimal places: Give your answers to 2 decimal places.|Positive drops an answer that can't be a length."),
    SCI_FORM("Two Equations", "simultaneous equations two equations linear quadratic circle line intersect meet cross elimination substitution solve algebraically", sim_f, NULL, .calc = sim_calc,
        .note = "Letters other than x and y are fine.|Both true at x: when the question says two graphs meet at x=5."),
    SCI_FORM("Inequality", "inequality inequalities number line integer integers whole numbers satisfy satisfies greatest least set of values both solve show", in_f, NULL, .calc = in_calc, .exact = true, .graph = in_graph,
        .note = "TOOLS in a row has < \x10 > \x12.|TOOLS > Graph draws the number line.|\xa9 or \xb9 by a negative number turns the sign round."),
    SCI_FORM("Inequalities: Region", "region shade shaded inequalities inequality graph satisfy satisfies label r lines grid dashed solid", reg_f, NULL, .calc = reg_calc, .exact = true, .graph = reg_graph,
        .note = "R is where every inequality is true.|< and > dashed, \x10 and \x12 solid.", .list = "Inequality Region"),
    SCI_FORM("Identity: Find a and b", "identity equivalent find a and b values of constants integers written in the form always true equal", id_f, NULL, .calc = id_calc,
        .note = "Multiply both sides out. The numbers in front of x\xe5\xc2, x and on their own must match.", .list = "Identity: a and b"),
};
static sci_form_t const word_forms[] = {
    SCI_FORM("Shapes with x", "area perimeter rectangle triangle square trapezium cuboid volume l-shape sides lengths centimetres expression in terms of x show that form equation find x work out greater than pythagoras right-angled",
        shp_f, NULL, .calc = shape_calc, .note = "An L-shape is two rectangles that add up to the area.|A shape cut out: 1st is more by the area left.|A length can't be negative: that x is dropped."),
    SCI_FORM("Total with x", "counters sweets ages age years old money cost total altogether in total each twice as many more than less than mean form equation ratio 1:n 1:p work out value p number has",
        tot_f, NULL, .calc = total_calc, .note = "Call one of them x and write the others with x: see Words to Algebra.|No value: the total with x."),
    SCI_FORM("Algebraic Proof", "prove proof algebraically consecutive integers even odd multiple square number always difference sum product triangular numbers whole number counterexample show",
        prf_f, NULL, .calc = prove_calc, .exact = true, .note = "a is the 1st number, b the 2nd, c the 3rd. The sum of the squares of two numbers is a\xe5\xc2+b\xe5\xc2.|6 apart: A gap apart, 6."),
    { .name = "Words to Algebra", .keys = "words expression in terms of x write an expression more than less than twice half shared per hour minute ratio consecutive even odd algebra form", .page = say_p },
};
static sci_form_t const seq_forms[] = {
    SCI_FORM("Functions f, g, fg", "function functions f(x) g(x) fg gf fg(x) gf(x) composite inverse f-1 f\xe5\xcc\xe5\xc1 solve show that", fn_f, NULL, .calc = fn_calc,
        .note = "fg(x) is g first, then f.|Type what the question prints: fg(6), gf(x), f\xe5\xcc\xe5\xc1(4), or an equation."),
    SCI_FORM("nth Term of a Sequence", "nth term sequence two sequences added together quadratic linear arithmetic geometric fibonacci next term rule expression term of pattern triangular", nth_f, NULL, .calc = nth_calc,
        .note = "Quadratic: half of the second difference is the number in front of n\xe5\xc2.|Two sequences were added, term by term: type the total's terms, and the nth term of the one you know. It gives the other.", .list = "nth Term"),
    SCI_FORM("Sequence with Letters", "sequence terms consecutive arithmetic geometric fibonacci type letters x y a b progression common ratio difference find", let_f, NULL, .calc = let_calc,
        .note = "Geometric: next\xb9this is always the same. Arithmetic: next-this is always the same.", .list = "Letter Sequence"),
    SCI_FORM("Iteration, Next Term", "iteration iterative formula starting with x1 x0 x2 x3 u1 u2 next value term-to-term rule recurrence estimate solution decimal places bounce each year", it_f, NULL, .calc = it_calc,
        .note = "Type the rule with x for the value before.|The first value is x\xe5\xd1; if the paper starts from x\xe5\xd0, choose that.|Iterate twice: 2 after it.", .list = "Iteration"),
    SCI_FORM("Root and Rearrange", "show solution between root change of sign rearranged rearrange arranged give form iteration equation has a", rt_eq_f, NULL, .calc = root_calc,
        .note = "Two numbers with values of different signs: say change of sign."),
    { .name = "Special Sequences", .keys = "triangular square cube prime fibonacci numbers sequence special pattern term-to-term position-to-term list", .page = spec_p },
};
static sci_form_t const gra_forms[] = {
    SCI_FORM("Straight Line", "straight line equation gradient more less y=mx+c intercept parallel perpendicular right angles passes through points greater gradient midpoint length coordinates", line_f, NULL, .calc = line_calc, .exact = true,
        .note = "Two points: both in one row, (1,3),(4,9).|x 4 more and y 5 less: 4, -5 in x changes, y changes.|Parallel: equal gradients. At right angles: they multiply to -1."),
    SCI_FORM("Circle, Tangent", "circle tangent equation radius centre origin x\xe5\xc2+y\xe5\xc2 point on crosses axis gradient at", circ_f, NULL, .calc = circ_calc,
        .note = "The tangent is at right angles to the radius."),
    SCI_FORM("Quadratic Graph", "quadratic graph curve turning point completing the square minimum maximum roots crosses axis intercept line of symmetry sketch parabola estimate solutions draw suitable line", quad_f, NULL, .calc = quad_calc, .graph = quad_graph,
        .note = "From a sketch: where it crosses the axes is enough.|Solve with the graph: an equation, and the line to draw."),
    SCI_FORM("Move a Graph", "transformation transform graph reflect reflected reflection translate translated translation vector y=f(x) f(-x) -f(x) f(x)+a f(x+a) sketch describe new equation x-axis y-axis point moves", mov_f, NULL, .calc = move_calc, .exact = true,
        .note = "f(x+3) goes 3 to the LEFT.|Write the vector as a column, 3 over 4, with no fraction line."),
    SCI_FORM("Curve: Gradient, Area", "estimate gradient of the graph at time tangent curve area under strips trapezium trapeziums speed acceleration distance velocity average rate of change underestimate overestimate deceleration decelerates", cur_f, NULL, .calc = curve_calc,
        .note = "Speed is the gradient of distance and time. Acceleration is the gradient, and distance the area, of speed and time.", .list = "Gradient, Area"),
    SCI_FORM("Letters from Points", "passes through point points find value of k a b c p r w exponential graph sketch y=ab\4x\2 k\4x\2 x\xe5\xc2+c equation form constants lies on check substitute", pts_f, NULL, .calc = points_calc,
        .note = "A point can have a letter: (2,p).|Letters found are used for the points after.", .list = "Find the Letters"),
    { .name = "Graph Shapes", .keys = "graph shapes recognise which match sketch cubic reciprocal exponential quadratic linear parabola sin cos tan circle type of", .page = gsh_p },
    { .name = "What Graphs Mean", .keys = "represent represents meaning interpret what does mean gradient intercept distance-time velocity-time speed-time graph constant k roots straight line cost fixed charge read", .page = mea_p },
    { .name = "Inequality Signs", .keys = "inequality signs number line open closed filled circle diagram represented at least at most integer greatest less than more than dashed solid", .page = nl_p },
};
#define GCSE_ALG SCI_GROUP("Algebra", alg_forms), SCI_GROUP("Equations, Proof", word_forms), SCI_GROUP("Functions, Sequences", seq_forms, .list = "Sequences, f(x)"), SCI_GROUP("Graphs", gra_forms),
