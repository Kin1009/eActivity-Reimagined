/* V110MATHS2: mechanics as AQA Paper 2 asks it, for Solve a Question; part of x_solve.c, after x_fstats.h (its sy, an, and
   x_further.h's fw, sm, lin1). Letters stay letters (4g, ki+5kj, 3u), an empty field is what to find, and the lines are
   the mark scheme's: the equation, the values put in, the answer with its unit. */
#define GS 6                                /* the letter g */
#define MTM "\xa9"
#define MMN "\x87"

static bool has_g(cx e) { return e && !c_free_of(e, GS); }
/* v as a small fraction or a root of one (cos 60, sin 45, sin(tan^-1(3/4))), else its decimal */
static cx nicen(double v)
{
    for(int q = 1; q <= 50; q++) if(fabs(v * q - round(v * q)) < 1e-10 * q) return c_rat((int64_t)llround(v * q), q);
    double w = v * v * 4;
    if(fabs(w - round(w)) < 1e-10) { cx r = c_sqrt(c_rat((int64_t)llround(w), 4)); return v < 0 ? c_neg(r) : r; }
    return c_flt(v);
}
/* field i as the CAS has it: numbers exact where they are typed so, a cos 40 as its decimal; 0: empty */
static cx mfld(A, int i, bool *ok)
{
    if(!*ok || !a[i][0]) return 0;
    cx e = parse(a[i], i, ok);
    int64_t p, q;
    if(!*ok || cas_has_letter(e) || c_rational(e, &p, &q)) return e;
    double v;
    if(!value_of(a[i], &v, i, "A number")) { *ok = false; return 0; }
    return nicen(v);
}
/* sin or cos of an angle in degrees (a letter stays) */
static cx trd(int f, cx th)
{
    if(!th) return c_int(f == F_COS);
    double d = cas_eval(th, NULL);
    if(!isfinite(d)) return c_fn(f, th);
    d *= 3.14159265358979323846 / 180;
    return nicen(f == F_COS ? cos(d) : sin(d));
}
/* the CAS's fractions on a text row: (8)÷(5) as 1.6, (4u²)÷(g) as 4u²÷g */
static void tidy_div(char *s, bool dec)
{
    for(char *d = s; (d = strchr(d, '\xb9')) != NULL; d++) {
        if(d == s || d[-1] != ')' || d[1] != '(') continue;
        char *l = d - 1, *r = d + 1;
        int k = 0;
        do { k += (*l == ')') - (*l == '('); if(!k) break; l--; } while(l >= s);
        if(l < s) continue;
        k = 0;
        do { k += (*r == '(') - (*r == ')'); if(!k) break; r++; } while(*r);
        if(!*r) continue;
        bool nl = true, nr = true, sl = false, sr = false;      /* digits only; a sum or product in it */
        for(char *p = l + 1; p < d - 1; p++) { if(!isdigit((unsigned char)*p)) nl = false; if(*p == '+' || *p == '-' || *p == '\x87' || *p == '\xb9') sl = true; }
        for(char *p = d + 2; p < r; p++) { if(!isdigit((unsigned char)*p)) nr = false; if(*p == '+' || *p == '-' || *p == '\x87' || *p == '\xb9' || p > d + 2) sr = true; }
        char t[90], b[24];
        if(nl && nr) {
            double v = atof(l + 1) / atof(d + 2);
            if(dec && fabs(v * 1e4 - round(v * 1e4)) < 1e-9) nb(v, 10, b);
            else {
                int n1 = (int)(d - 1 - l - 1), n2 = (int)(r - d - 2);
                if(n1 + n2 > 20) continue;
                memcpy(b, l + 1, n1); b[n1] = '\xb9'; memcpy(b + n1 + 1, d + 2, n2); b[n1 + 1 + n2] = 0;
            }
            if(strlen(r + 1) + 1 > sizeof t) continue;
            strcpy(t, r + 1);
            strcpy(l, b); strcat(l, t);     /* (never longer than it was) */
            d = l;
            continue;
        }
        if(!nr && !sr) { memmove(r, r + 1, strlen(r)); memmove(d + 1, d + 2, strlen(d + 1)); }
        else if(nr) { memmove(r, r + 1, strlen(r)); memmove(d + 1, d + 2, strlen(d + 1)); }
        if(!sl) { memmove(d - 1, d, strlen(d) + 1); memmove(l, l + 1, strlen(l)); d -= 2; }
    }
}
/* a value on a text row: 0.65, 9.6g, 2k+1 */
static char const *mt(cx v)
{
    static char b[12][72];
    static int k;
    k = (k + 1) % 12;
    char *o = b[k];
    double d = v ? cas_eval(v, NULL) : 0;
    if(isfinite(d)) {
        char t[40];
        nb(d, 10, t);
        if(strlen(t) > 8) nb(d, 5, t);
        snprintf(o, sizeof b[0], "%s", t);
        return o;
    }
    if(has_g(v)) {
        cx c = cas_diff(v, GS);
        d = c && !cas_error ? cas_eval(c, NULL) : NAN;
        if(isfinite(d) && c_is(cas_subst(v, GS, c_int(0)), 0)) { char const *s = mt(c); snprintf(o, sizeof b[0], "%sg", !strcmp(s, "1") ? "" : s); return o; }
        cas_error = 0;
    }
    expr_t *e = m2_new(NULL, 0, false);
    o[0] = 0;
    if(e) {
        bool low = cas_show_lower;
        cas_show_lower = true;
        cas_show(v, e);
        cas_show_lower = low;
        m2_to_linear(e, o, sizeof b[0]);
        m2_free(e);
        tidy_div(o, true);
    }
    return o;
}
/* the same in brackets when it is a sum or negative (before a power, a multiplication, after a minus) */
static char const *mb(cx v)
{
    static char b[6][80];
    static int k;
    char const *s = mt(v);
    bool br = s[0] == '\x87' || s[0] == '-' || c_type(v) == C_ADD;
    if(!br) return s;
    k = (k + 1) % 6;
    snprintf(b[k], sizeof b[k], "(%s)", s);
    return b[k];
}
/* an answer "T=2.8 N", "R1=4.8g N", "a=(8-5k)/4" */
static void mans(char const *name, cx v, char const *unit)
{
    double d = cas_eval(v, NULL);
    if(isfinite(d)) { acc_line(name, d, unit); ans_num(name, d, unit); return; }
    char const *s = has_g(v) ? mt(v) : "";
    int n = (int)strlen(s);
    if(n && s[n - 1] == 'g' && !strpbrk(s, "(+")) { an("%s%s %s", name, s, unit); return; }
    val_p(name, v);
}
/* the root of e=0 for s: linear, else the solver's (the positive one of two); 0: none */
static cx mroot(cx e, int s)
{
    if(!e || cas_error || c_free_of(e, s)) { cas_error = 0; return 0; }
    cx r = lin1(sm(e), s);
    if(r) return r;
    cas_error = 0;
    r = zeros_of(e, s);
    cas_work_reset();
    if(!r || cas_error) { cas_error = 0; return 0; }
    if(c_type(r) != C_LIST) return c_type(r) == C_REL ? c_arg(r, 1) : r;
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = 1.37 + 0.11 * i;     /* letters: sizes, so more than 0 */
    cx best = 0;
    for(int i = 0; i < c_n(r); i++) {
        cx v = c_arg(r, i);
        if(c_type(v) == C_REL) v = c_arg(v, 1);
        double d = cas_eval(v, sv);
        if(isfinite(d) && (d > 1e-12 || !best)) best = v;
    }
    return best;
}
/* two equations (each =0) for x[0], x[1]; out: their values. false: they can't be found */
static bool mpair(cx e1, cx e2, int const *x, cx *out)
{
    for(int k = 0; k < 4; k++) {
        cx p = k & 1 ? e2 : e1, q = k & 1 ? e1 : e2;
        int i = k >> 1, j = 1 - i;
        cx u = lin1(sm(p), x[i]);
        if(!u) { cas_error = 0; continue; }
        cx v = mroot(cas_subst(q, x[i], u), x[j]);
        if(!v) continue;
        out[j] = sm(v);
        out[i] = sm_at(u, x[j], v);
        if(out[0] && out[1] && !cas_error) return true;
        cas_error = 0;
    }
    return false;
}
/* the first letter (not g) in e that is not in the list; -1: none */
static int mletter(cx e, int const *un, int n)
{
    for(int s = 0; e && s < 26; s++) {
        if(s == GS || c_free_of(e, s)) continue;
        int k = 0;
        while(k < n && un[k] != s) k++;
        if(k == n) return s;
    }
    if(e && !c_free_of(e, S_X)) { int k = 0; while(k < n && un[k] != S_X) k++; if(k == n) return S_X; }
    return -1;
}
/* typed text as it reads: * as a multiplication sign, one bracket pair less */
static char const *mtyp(char const *s)
{
    static char b[8][64];
    static int k;
    k = (k + 1) & 7;
    int n = 0;
    for(char const *p = s; *p && n < 60; p++) b[k][n++] = *p == '/' ? '\xb9' : *p == '*' ? '\xa9' : *p == '-' ? '\x87' : *p == 'G' && (p[1] < 'a' || p[1] > 'z') ? 'g' : *p;
    b[k][n] = 0;
    tidy_div(b[k], false);
    if(b[k][0] == '(' && b[k][n = (int)strlen(b[k]) - 1] == ')' && !strpbrk(b[k] + 1, "(+\x87")) { b[k][n] = 0; memmove(b[k], b[k] + 1, n); }   /* (543÷625) alone */
    return b[k];
}

//--- Connected particles ---------------------------------------------------------------------

/* 7356/1 Jun25 Q21 (buckets over a pulley), Jun19 Q15 (tractor and trailer, a letter for the mass); 7357/2 Jun18 Q17 (the
   skater's resistance, then the rope let go), Jun23 Q19 (pulled at 40 degrees; the string breaks), Nov20 Q18 and Jun24
   Q21 (one on a rough slope, in terms of g). Too few things empty: the resistance or mu is what to find */
/* the sign of e with every letter above 0: 0 when it depends on their values */
static int msign(cx e)
{
    int r = 9;
    for(int k = 0; k < 4; k++) {
        double v[S_COUNT];
        for(int i = 0; i < S_COUNT; i++) v[i] = i < 26 || i == S_X ? k == 0 ? 1.3 + 0.17 * i : k == 1 ? 9 - 0.29 * i : k == 2 ? 0.2 + (i * 7 % 26) : 1 + (i * 11 % 5) : NAN;
        v[GS] = 9.8;
        double d = cas_eval(e, v);
        int s = !isfinite(d) ? 0 : fabs(d) < 1e-9 ? 0 : d > 0 ? 1 : -1;
        if(r != 9 && r != s) return 0;
        r = s;
    }
    return r;
}
/* the form's g (9.8, 9.81, the letter, 10), and as it is written */
static cx g_box(int k, char const **s)
{
    static char const gt[4][5] = { "9.8", "9.81", "g", "10" };
    *s = gt[k];
    return k == 2 ? c_sym(GS) : k == 1 ? c_rat(981, 100) : k == 3 ? c_int(10) : c_rat(49, 5);
}
static double g_num(int k) { return k == 1 ? 9.81 : k == 3 ? 10 : 9.8; }
/* e as a number of units (mg, g: more than 0; a g left is 9.8), NAN when letters are left in it: a sign that is certain */
static double in_unit(cx e, cx unit)
{
    cx q = sm(cas_expand(cas_subst(c_div(e, unit), GS, c_rat(49, 5))));
    double d = q && !cas_error ? cas_eval(q, NULL) : NAN;
    cas_error = 0;
    return d;
}
static bool t_connect(A, uint8_t const *ch)
{
    enum { M1 = 1, M2, AC, TN, MF, DR, F1, F2, GG, PA, SA, BV };
    int set = ch[0] < 4 ? ch[0] : 0;        /* 0 both hang, 1 one on a table, 2 in a line (on a hill: its slope angle), 3 one on a slope */
    bool ok = true, slides = set == 1 || set == 3;
    cx f[13] = { 0 };
    for(int i = 1; i < 13; i++) if(i != GG && a[i][0]) f[i] = mfld(a, i, &ok);
    if(!ok) return false;
    static uint8_t const pos[] = { M1, M2, MF, F1, F2 };
    for(int i = 0; i < 5; i++) if(f[pos[i]] && msign(f[pos[i]]) < 0) return fail("Range ERROR", "0 or more", pos[i]);
    char const *gs;
    /* what this set-up has no place for: named above the answers */
    bool lone = set == 0 && f[M1] && f[M2] && c_is(f[M2], 0);
    int un_ = lone ? 0xef : set == 0 ? 0x63 : set == 1 ? 0x62 : set == 3 ? 0x22 : f[DR] || f[AC] || f[TN] ? 0 : 0x20;
    for(int i = MF; i <= BV; i++) if(un_ >> (i - MF) & 1) { NOT_USED(i); f[i] = 0; }
    if(lone) {       /* one object on a string or in a lift: T-mg=ma (7357/2 Jun23 Q11) */
        bool g1 = ch[GG] == 2 || has_g(f[AC]) || has_g(f[TN]);
        cx G1 = g_box(g1 ? 2 : ch[GG], &gs), w = c_mul(f[M1], G1);
        head("One hanging object: F=ma, up as a plus");
        if(f[TN] && f[AC]) return fail("Too Many Values", "Leave T or a empty", TN);
        if(f[TN]) {
            sy("%s" MMN "%s" MTM "%s=%sa", mt(f[TN]), mt(f[M1]), mt(G1), mt(f[M1]));
            cx v = sm_div(c_sub(f[TN], w), f[M1]);
            sy("a=%s m/s" SQ, mt(v));
            mans("a=", v, "m/s" SQ);
        }
        else {
            cx v = sm_mul(f[M1], c_add(G1, f[AC] ? f[AC] : c_int(0)));
            if(f[AC]) sy("T" MMN "%s" MTM "%s=%s" MTM "%s", mt(f[M1]), mt(G1), mt(f[M1]), mb(f[AC])); else sy("At rest, a=0: T=mg=%s" MTM "%s", mt(f[M1]), mt(G1));
            sy("T=%s N", mt(v));
            mans("T=", v, "N");
            if(!g1 && !f[AC]) an("T=%sg N", mt(f[M1]));
        }
        return solved();
    }
    int as = board()->edx && set >= 2 ? ch[15] : 0;                    /* the slope as sin, cos or tan of theta */
    cx snA = trd(F_SIN, f[SA]), csA = trd(F_COS, f[SA]);
    if(f[SA]) {
        double v = cas_eval(f[SA], NULL);
        if(!as && !(v >= 0 && v <= 90) && !isnan(v)) return fail("Range ERROR", "Slope angle: 0 to 90" DEG, SA);
        if(as) {
            cx q = f[SA], q2 = c_mul(q, q), one = c_int(1), hf = c_rat(1, 2);
            if(!(v > 0 && (as == 3 || v < 1))) return fail("Range ERROR", as == 3 ? "tan " THETA ": more than 0" : "sin " THETA ", cos " THETA ": between 0 and 1", SA);
            #define RT_(e) sm(c_pow(sm(e), hf))
            snA = as == 1 ? q : as == 2 ? RT_(c_sub(one, q2)) : sm_div(q, RT_(c_add(one, q2)));
            csA = as == 2 ? q : as == 1 ? RT_(c_sub(one, q2)) : sm_div(one, RT_(c_add(one, q2)));
            #undef RT_
        }
        else if(v > 0 && v < 1) return fail("Range ERROR", board()->edx ? "Under 1" DEG "? For tan " THETA "=3/4\nset Slope given as (last row)" : "Under 1" DEG "? In degrees: when\ntan " THETA "=3/4 it is tan\xe5\xca" "(3/4)=36.87", SA);
    }
    bool find2 = f[M1] && !f[M2] && (set == 0 ? !f[AC] != !f[TN] : set == 2 && f[AC] && (f[DR] || f[TN] || f[F1]));     /* m2 from a or T */
    if(set == 0 && f[M1] && !f[M2] && !find2) return fail("Missing Value", "m" S2 ", or a or T to find it\n(0: only m" S1 " hangs)", M2);
    if(find2) f[M2] = c_sym(S_F0);
    if(!f[M1] || !f[M2]) return fail("Missing Value", "Fill in both masses (a letter if not given)", f[M1] ? 2 : 1);
    if(set == 3 && !f[SA]) return fail("Missing Value", "Slope angle: from the diagram", SA);
    bool ing = ch[GG] == 2;
    for(int i = 1; i < 13; i++) if(has_g(f[i])) ing = true;
    cx G = g_box(ing ? 2 : ch[GG], &gs);
    char const *mul = ing ? "" : MTM;
    int un[8], nu = 0, uf[8];               /* the unknowns: symbols, and the fields they fill */
    #define UN(s, i) (un[nu] = (s), uf[nu++] = (i))
    if(!f[AC]) UN(S_K1, AC);
    if(!f[TN]) UN(S_K2, TN);
    if(find2) UN(S_F0, M2);
    bool nodrive = false;
    if(set == 2 && !f[DR]) { if(nu == 2) nodrive = true; else UN(S_K3, DR); }
    /* 3m and m with a given: m cancels, so mu is what is asked (it said m=0 kg, T=0 N) */
    if(nu < 2 && slides && !f[MF] && f[AC] && mletter(f[M1], un, nu) >= 0 && mletter(f[M1], un, nu) == mletter(f[M2], un, nu)) { f[MF] = c_sym(S_F0); UN(S_F0, MF); }
    for(int i = 1; i < 9 && nu < 2; ) { int s = i == GG ? -1 : mletter(f[i], un, nu); if(s < 0) i++; else UN(s, i); }
    if(nu < 2 && set == 2 && !f[F1] && !f[F2] && nu == 1) return fail("Missing Value", "Fill in one resistance (0: none)", F1);
    if(nu < 2 && set == 2 && !f[F2]) { f[F2] = c_sym(S_F0); UN(S_F0, F2); }
    if(nu < 2 && set == 2 && !f[F1]) { f[F1] = c_sym(S_F0 + 1); UN(S_F0 + 1, F1); }
    if(nu < 2 && set && !f[MF]) { f[MF] = c_sym(S_F0); UN(S_F0, MF); }
    #undef UN
    if(nu != 2) return fail("Math ERROR", "Leave two things to find empty", 3);
    /* both hang and m1 is the lighter: m2 falls */
    bool sw = set == 0 && !f[AC] && msign(c_sub(f[M1], f[M2])) < 0;
    if(sw) { cx q = f[M1]; f[M1] = f[M2]; f[M2] = q; }
    cx acc = f[AC] ? f[AC] : c_sym(S_K1), T = f[TN] ? f[TN] : c_sym(S_K2), D = nodrive ? c_int(0) : f[DR] ? f[DR] : c_sym(S_K3);
    cx m1 = f[M1], m2 = f[M2], mu = f[MF] ? f[MF] : c_int(0), z = c_int(0);
    cx N0 = mul_mul(m1, G, csA), N1 = N0, Wp = mul_mul(m1, G, snA);
    if(set == 2 && f[PA]) N1 = c_sub(N0, c_mul(D, trd(F_SIN, f[PA])));     /* (a pull that lifts takes from R) */
    cx N2 = set == 2 ? mul_mul(m2, G, csA) : z, F2_ = c_mul(mu, N2), Wq = set == 2 ? mul_mul(m2, G, snA) : z;
    bool down = false;                      /* the one on the slope goes down it */
    int q1_ = sw ? F2 : F1, q2_ = sw ? F1 : F2;
    cx Dc = c_mul(D, trd(F_COS, f[PA])), r1 = f[q1_] ? f[q1_] : z, r2 = f[q2_] ? f[q2_] : z, fr1 = mul_add(mu, N1, r1);     /* what is against it */
    bool other = false;
    if(set == 3) {
        cx pull = c_sub(Wp, c_mul(m2, G));              /* what moves it, before friction */
        int s = msign(pull);
        bool free_ = f[AC] && msign(f[AC]) > 0;         /* a>0 given: it moves the way it is pulled */
        bool edx = board()->edx;                        /* (its row says which way) */
        cx hold = c_add(fr1, r2), w1 = c_mul(m1, G);
        int sure = f[AC] ? 0 : in_unit(c_sub(pull, hold), w1) > 0 ? 2 : in_unit(c_add(pull, hold), w1) < 0 ? 1 : 0;     /* from rest it can only go that way */
        if(edx && ch[14]) { down = (sure ? sure : ch[14]) == 2; other = sure && sure != ch[14]; }
        else if(s > 0) down = !f[MF] || free_ || !isfinite(cas_eval(mu, NULL)) || msign(c_sub(pull, fr1)) > 0;
        else if(edx && !s && !c_is(sm(pull), 0)) return fail("Missing Value", "m" S1 " moves: up or down the slope?\nThe masses don't settle it", 14);
        if(down && f[BV]) return fail("Can't Solve", "Breaks at v: only with m" S1 " going up", BV);
    }
    cx L1, L2;
    if(down || set == 0) { L1 = c_sub(c_sub(down ? Wp : c_mul(m1, G), fr1), T); L2 = c_sub(c_sub(T, c_mul(m2, G)), r2); }
    else if(set == 2) { L1 = c_sub(c_sub(c_sub(Dc, fr1), Wp), T); L2 = c_sub(c_sub(c_sub(T, r2), F2_), Wq); }
    else { L1 = c_sub(c_sub(T, fr1), Wp); L2 = c_sub(mul_sub(m2, G, r2), T); }
    if(cas_error) return fail("Syntax ERROR", "Check each field", -1);

    head("Equations of motion: F=ma");
    static char const *const who[5][2] = { { "Falling, m" S1 ":", "Rising, m" S2 ":" }, { "On the table, m" S1 ":", "Hanging, m" S2 ":" },
                                           { "Front, m" S1 ":", "Behind, m" S2 ":" }, { "On the slope, m" S1 ":", "Hanging, m" S2 ":" }, { "Falling, m" S2 ":", "Rising, m" S1 ":" } };
    char e1[200], e2[200], ma[2][90], ts[70], as_[70], ds[100], sa[40];
    char const *ms[2] = { mtyp(a[sw ? M2 : M1]), find2 ? "m" S2 : mtyp(a[sw ? M1 : M2]) };
    snprintf(as_, sizeof as_, "%s", f[AC] ? mtyp(a[AC]) : "a");
    snprintf(ts, sizeof ts, "%s", f[TN] ? mtyp(a[TN]) : "T");
    snprintf(sa, sizeof sa, "%s", f[SA] ? mt(f[SA]) : "");
    snprintf(ds, sizeof ds, "%s", nodrive ? "0" : f[DR] ? mtyp(a[DR]) : "D");
    if(f[PA] && !nodrive) { int n = (int)strlen(ds); snprintf(ds + n, sizeof ds - n, " cos %s" DEG, mt(f[PA])); }
    for(int k = 0; k < 2; k++) {            /* m x a as the mark scheme writes it: 3.5a, 0.8m, 4m x 0.8 */
        bool letters = true;
        for(char const *p = ms[k]; *p; p++) if(!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) letters = false;
        if(!f[AC]) snprintf(ma[k], 90, "%s%s", ms[k], as_);
        else if(letters) snprintf(ma[k], 90, "%s%s", as_, ms[k]);
        else snprintf(ma[k], 90, "%s" MTM "%s", ms[k], as_);
    }
    if(as) snprintf(sa, sizeof sa, THETA);
    char const *dg_ = as ? "" : DEG;
    char const *mus = !a[MF][0] ? MU : mtyp(a[MF]);
    char rs[2][70], fr[2][80], wp[2][80], n1s[80];       /* each one's resistance, friction, weight down the slope: as terms */
    snprintf(n1s, sizeof n1s, "%s", mt(c_free_of(N1, S_K3) ? N1 : cas_subst(N1, S_K3, c_sym(3))));
    for(int k = 0; k < 2; k++) {
        int i = k ? q2_ : q1_;
        rs[k][0] = fr[k][0] = wp[k][0] = 0;
        if(f[i]) snprintf(rs[k], sizeof rs[k], "-%s", a[i][0] ? mtyp(a[i]) : k ? "R" S2 : "R" S1);
        if(k && set != 2) break;
        if(f[MF] && set == 1) snprintf(fr[k], sizeof fr[k], "-%s" MTM "%s%s%s", mus, ms[0], mul, gs);
        else if(f[MF]) snprintf(fr[k], sizeof fr[k], "-%s" MTM "%s", mus, k ? mb(N2) : strpbrk(n1s, "+-\x87") ? mb(N1) : n1s);
        if(f[SA]) snprintf(wp[k], sizeof wp[k], "%s%s%s%s sin %s%s", down ? "" : "-", ms[k], mul, gs, sa, dg_);
    }
    if(nodrive) line("No driving force: the string broke, or the engine is off", false);
    if(f[PA] && !nodrive && f[DR]) sy("The pull along the ground: %s = %s N", ds, mt(Dc));
    if(as) sy("%s " THETA "=%s: sin " THETA "=%s, cos " THETA "=%s", as == 1 ? "sin" : as == 2 ? "cos" : "tan", mt(f[SA]), mt(snA), mt(csA));
    if(set == 3) sy("R = %s%s%s cos %s%s = %s N", ms[0], mul, gs, sa, dg_, mt(N1));
    if(set == 2 && f[SA]) line("Up the hill: each weight pulls back mg sin " THETA, false);
    if(set == 2 && f[MF]) sy("Friction F=" MU "R: R=%s N on m" S1 ", %s N on m" S2, n1s, mt(N2));
    if(down) line("m" S1 " goes down: friction acts up the slope", false);
    if(slides && f[MF]) {
        if(set == 1) line("Friction F=" MU "R=" MU "m" S1 "g", false);
        else sy("Friction F=" MU "R=%s" MTM "%s", mus, mt(N1));
    }
    if(set == 2) {
        snprintf(e1, sizeof e1, "%s%s%s%s-%s=%s", ds, rs[0], fr[0], wp[0], ts, ma[0]);
        snprintf(e2, sizeof e2, "%s%s%s%s=%s", ts, rs[1], fr[1], wp[1], ma[1]);
    }
    else if(down || set == 0) {
        if(down) snprintf(e1, sizeof e1, "%s%s%s-%s=%s", wp[0], fr[0], rs[0], ts, ma[0]); else snprintf(e1, sizeof e1, "%s%s%s%s-%s=%s", ms[0], mul, gs, rs[0], ts, ma[0]);
        snprintf(e2, sizeof e2, "%s-%s%s%s%s=%s", ts, ms[1], mul, gs, rs[1], ma[1]);
    }
    else {
        snprintf(e1, sizeof e1, "%s%s%s%s=%s", ts, fr[0], wp[0], rs[0], ma[0]);
        snprintf(e2, sizeof e2, "%s%s%s%s-%s=%s", ms[1], mul, gs, rs[1], ts, ma[1]);
    }
    sy("%s %s", who[sw ? 4 : set][0], e1);
    sy("%s %s", down ? "Rising, m" S2 ":" : who[sw ? 4 : set][1], e2);
    if(set == 2 && !f[TN] && !find2) {
        cx mm = sm_add(m1, m2);
        sy("Both together: %s%s%s%s%s%s%s=%s%s%s", ds, rs[0], rs[1], fr[0], fr[1], wp[0], wp[1], mb(mm), f[AC] ? MTM : "", as_);
    }
    part_head("Solve them together");
    if(!f[AC] && !f[TN]) {                  /* add them: T cancels */
        cx l = cas_simplify(c_add(L1, L2)), r = cas_simplify(c_add(m1, m2));
        if(!cas_error) cas_work_text("Add (T cancels):", "\x06" "0 = \x06" "1a", (cx[]){ l, r }, 2);
        take();
    }
    cx val[2];
    if(!mpair(c_sub(L1, c_mul(m1, acc)), c_sub(L2, c_mul(m2, acc)), un, val)) return fail("Math ERROR", "Can't solve these two together", -1);
    for(int i = 0; i < 2; i++) if((uf[i] == M1 || uf[i] == M2) && c_is(val[i], 0)) return fail("Math ERROR", "The masses' letter cancels: it can't\nbe found from these", M1);
    bool back = un[0] == S_K1 && msign(val[0]) < 0;         /* (at rest, below: T is not this) */
    for(int i = 0; i < 2 && set != 2 && !back; i++) if((uf[i] == TN || uf[i] == M2) && msign(val[i]) < 0) return fail("Math ERROR", uf[i] == TN ? "T comes out below 0: check a" : "m" S2 " comes out below 0: check a,T", f[AC] ? AC : TN);
    for(int i = 0; i < 2; i++) if((uf[i] == F1 || uf[i] == F2 || (uf[i] == M2 && set == 2)) && cas_eval(val[i], NULL) < 0) return fail("Math ERROR", "A resistance or mass comes out\nbelow 0: check a and T", AC);
    for(int i = 0; i < 2; i++) if(uf[i] == MF && msign(val[i]) < 0)
        return fail("Math ERROR", set != 3 ? MU " comes out below 0: check a" : board()->edx ? MU " comes out below 0: check a,\nand which way m" S1 " moves" : MU " comes out below 0: this set-up\nis for m" S1 " going up the slope", AC);
    if(un[0] == S_K2 && un[1] != S_K2) {    /* a (or what else was asked) first, then T */
        cx v = val[0]; int u = un[0], w = uf[0];
        val[0] = val[1]; un[0] = un[1]; uf[0] = uf[1]; val[1] = v; un[1] = u; uf[1] = w;
    }
    char nm[2][24];
    char const *ut[2];
    for(int i = 0; i < 2; i++) {
        int s = un[i], w = uf[i];
        if(s < 26) snprintf(nm[i], sizeof nm[i], "%c=", 'a' + s);
        else snprintf(nm[i], sizeof nm[i], "%s", s == S_X ? "x=" : w == AC ? "a=" : w == TN ? "T=" : w == DR ? "D=" : w == F1 ? "R" S1 "=" : w == F2 ? "R" S2 "=" : w == M2 ? "m" S2 "=" : MU "=");
        ut[i] = w == AC ? "m/s" SQ : w == MF ? "" : w == M1 || w == M2 ? "kg" : "N";
        char lt[32];
        snprintf(lt, sizeof lt, "%s", nm[i]);
        lt[strlen(lt) - 1] = 0;
        strcat(lt, " = " R0);
        cas_work_text("", lt, (cx[]){ val[i] }, 1);
    }
    take();
    /* V110AUDITMATHS: pulled by too light a weight: a<0 is not "the other way", friction (which never drives it) holds it */
    double ad = cas_eval(un[0] == S_K1 ? val[0] : acc, NULL);
    cx w1 = c_mul(m1, G);
    if(set != 2 && (f[MF] || f[F1] || f[F2]) && un[0] == S_K1 && un[1] == S_K2 && in_unit(c_mul(m1, val[0]), w1) < 0) {
        double w = in_unit(Wp, w1), h = in_unit(c_mul(m2, G), w1), fr = in_unit(c_add(fr1, r2), w1);
        if(set != 3 || (isfinite(w) && fabs(w - h) <= fr)) {
            line(f[MF] ? "a<0: friction can hold it, so it stays at rest" : "a<0: the resistance can hold it, so it stays at rest", false);
            if(f[MF]) line("Then a=0 and friction is less than its most, so not the lines above: the hanging one is at rest", false);
            answer_text("At rest: a=0");
            carry_num("a=", 0);
            if(!set || f[F2]) return true;      /* (the resistance holds some of it: T is not settled) */
            sy("T = %s" MTM "g = %s N", mt(m2), mt(sm_mul(m2, G)));
            mans("T=", sm_mul(m2, G), "N");
            return true;
        }
        line("a<0: it slides down instead: friction then acts up the slope. Put the hanging one as falling only if a>0", false);
        return fail("Math ERROR", "It slides down the slope: this set-up is for m" S1 " going up", M1);
    }
    if(other) answer_text(down ? "But m" S1 " goes down" : "But m" S1 " goes up");
    for(int i = 0; i < 2; i++) mans(nm[i], val[i], ut[i]);
    if(sw) answer_text("m" S2 " falls, m" S1 " rises");
    if(isfinite(ad)) carry_num("a=", ad);
    if(isfinite(ad) && ad < 0) line(nodrive ? "a<0: it slows down (decelerates)" : "a<0: it slows down, or moves the other way", false);
    if(board()->edx && set != 2 && !cas_error) line("Velocity-time graph from rest: a straight line from the origin, because a is constant (until one stops)", false);
    if(!f[BV]) return solved();

    /* the string breaks (or is let go) at that speed: T=0 */
    double v = cas_eval(f[BV], NULL), gv = g_num(ch[GG]);
    if(v > 0 && set == 2) {                 /* the pull ends (its string breaks, the rope is let go), the two still joined (Jun23 Q19b) */
        double sv[S_COUNT];
        for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
        sv[GS] = gv;
        for(int i = 0; i < 2; i++) sv[un[i]] = cas_eval(val[i], sv);
        double A1 = cas_eval(m1, sv), A2 = cas_eval(m2, sv), q1 = cas_eval(c_add(c_add(r1, c_mul(mu, N0)), Wp), sv), q2 = cas_eval(c_add(c_add(r2, F2_), Wq), sv), dc = (q1 + q2) / (A1 + A2);
        if(isfinite(dc) && dc > 0) {
            part_head("The pull ends (its string breaks): D=0");
            sy("Front, m" S1 ": " MMN "%E" MMN "T=%Ea", q1, A1);
            sy("Behind, m" S2 ": T" MMN "%E=%Ea", q2, A2);
            sy("Add: " MMN "%E=%Ea, a=" MMN "%E m/s" SQ, q1 + q2, A1 + A2, dc);
            ans_num("Pull ends: a=", -dc, "m/s" SQ);
            sy("T=%E" MTM "(" MMN "%E)+%E=%E N", A2, dc, q2, q2 - A2 * dc);
            ans_num("T=", q2 - A2 * dc, "N");
            sy("v" SQ "=u" SQ "+2as: 0=%s" SQ "+2(" MMN "%E)s", mt(f[BV]), dc);
            sy("s=%E m", v * v / (2 * dc));
            ans_num("Stops after s=", v * v / (2 * dc), "m");
        }
        if(nodrive) return true;
    }
    part_head(set == 2 ? "The bar between them breaks: T=0" : "The string breaks: T=0");
    if(!(v > 0)) return fail("Range ERROR", "Breaks at v: its speed then, more than 0", BV);
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    sv[GS] = gv;
    for(int i = 0; i < 2; i++) sv[un[i]] = cas_eval(val[i], sv);
    int k = set == 2 || set == 0 ? 2 : 1;   /* the one that slows down: behind, rising, on the table or slope */
    double M = cas_eval(k == 2 ? m2 : m1, sv), F = cas_eval(set == 2 ? c_add(c_add(r2, F2_), Wq) : set == 0 ? mul_add(m2, G, r2) : c_add(fr1, Wp), sv);
    double dec = F / M;
    if(!isfinite(dec) || !(dec > 0)) return fail("Math ERROR", "Nothing slows it down: give its resistance or " MU, k == 2 && set == 2 ? F2 : MF);
    char st[40];
    nb(dec, 5, st);
    if(set == 2) sy("Behind, m" S2 ": " MMN "%s=%sa", mt(nicen(F)), mt(nicen(M)));
    else if(set ? !c_is(r1, 0) : !c_is(r2, 0)) sy("%s " MMN "%E=%Ea", who[sw ? 4 : set][set == 0], F, M);
    else if(set == 0) sy("%s only its weight: a=" MMN "g", who[sw ? 4 : 0][1]);
    else if(set == 1) sy("On the table: " MMN MU "m" S1 "g=m" S1 "a");
    else sy("On the slope: " MMN MU "R" MMN "m" S1 "g sin %s" DEG "=m" S1 "a", sa);
    sy("a=" MMN "%s m/s" SQ, st);
    ans_num(set == 2 ? "Bar breaks: a=" : "String breaks: a=", -dec, "m/s" SQ);
    sy("v" SQ "=u" SQ "+2as: 0=%s" SQ "+2(" MMN "%s)s", mt(f[BV]), st);
    ans_num("Stops after s=", v * v / (2 * dec), "m");
    sy("s=%E m", v * v / (2 * dec));
    sy("Assume: it does not reach the pulley or the other one, no air resistance");
    if(set == 2 && f[DR]) {                 /* and the one in front speeds up */
        double m = cas_eval(m1, sv), a1 = cas_eval(c_sub(c_sub(Dc, fr1), Wp), sv) / m;
        if(isfinite(a1)) {
            sy("Front, m" S1 ": no T pulls it back, so its acceleration goes up to %E m/s" SQ, a1);
            ans_num("Front a=", a1, "m/s" SQ);
        }
    }
    return true;
}

//--- Forces as i, j vectors, or by size and direction -----------------------------------------

/* e in i and j on a text row: (1.6+k)i+(5k-5)j */
static void mij(cx i, cx j, char *o, int size)
{
    double x = cas_eval(i, NULL), y = cas_eval(j, NULL);
    if(isfinite(x) && isfinite(y)) { ij_txt(x, y, false, o, size); return; }
    snprintf(o, size, "(%s)i+(%s)j", mt(i), mt(j));
}
/* The resultant, its size and direction, the balancing force, a=F/m, v=u+at (V1SOLVE2); a letter in a force, or m or a
   part of a force to find, when the acceleration is given (7357/2 Jun23 Q16: k; Jun24 Q15: a and b; Jun19 Q12: p, at a
   constant speed); forces by size and bearing (Jun25 Q15) */
static bool t_fma(A, uint8_t const *ch)
{
    enum { HOW, FX, M = 7, AI, AJ, UI, UJ, TT };
    int how = ch[0] < 3 ? ch[0] : 0;        /* 0 i and j, 1 size and bearing, 2 size and angle from i */
    bool ok = true, let = false;
    cx f[13] = { 0 }, F[3][2], R[2] = { c_int(0), c_int(0) }, z = c_int(0);
    for(int i = 1; i < 13; i++) if(a[i][0]) {
        f[i] = mfld(a, i, &ok);
        double w;
        /* (m is found from a; without a, a letter there finds nothing) */
        if(ok && i == M && cas_has_letter(f[M]) && !a[AI][0] && !a[AJ][0] && (ok = value_of(a[M], &w, M, "A number"))) f[M] = nicen(w);
        if(ok && i < AI && cas_has_letter(f[i])) let = true;
    }
    if(!ok) return false;
    int nF = 0;
    char t[220], x[60], y[60], s[60];
    for(int k = 0; k < 3; k++) {
        cx p = f[FX + 2 * k], q = f[FX + 2 * k + 1];
        F[k][0] = F[k][1] = 0;
        if(!p && !q) continue;
        if(how && !p) return fail("Missing Value", "Its size in newtons", FX + 2 * k);
        F[k][0] = !how ? (p ? p : z) : c_mul(p, trd(how == 1 ? F_SIN : F_COS, q ? q : z));
        F[k][1] = !how ? (q ? q : z) : c_mul(p, trd(how == 1 ? F_COS : F_SIN, q ? q : z));
        for(int c = 0; c < 2; c++) R[c] = c_add(R[c], F[k][c]);
        nF++;
    }
    if(!nF) return fail("Missing Value", "Fill in F" S1, 1);
    if(how) {
        head("Across (East) and up (North) parts");
        for(int k = 0; k < 3; k++) if(F[k][0]) {
            char const *P = mt(f[FX + 2 * k]), *Q = mt(f[FX + 2 * k + 1]);
            sy("F%s: %s %s %s" DEG "=%s, %s %s %s" DEG "=%s", k == 0 ? S1 : k == 1 ? S2 : "\xe5\xd3", P, how == 1 ? "sin" : "cos", Q, mt(F[k][0]), P, how == 1 ? "cos" : "sin", Q, mt(F[k][1]));
        }
    }
    head(nF > 1 ? "Resultant: add the forces" : "The force");
    for(int c = 0; c < 2; c++) R[c] = sm(R[c]);
    if(cas_error) return fail("Syntax ERROR", "Check each field", -1);
    if(nF > 1) {
        snprintf(t, sizeof t, "R=");
        for(int k = 0, n = 0; k < 3; k++) if(F[k][0]) {
            mij(F[k][0], F[k][1], x, sizeof x);
            int l = (int)strlen(t);
            snprintf(t + l, sizeof t - l, "%s(%s)", n++ ? "+" : "", x);
        }
        line(t, false);
    }
    char rt[130];
    mij(R[0], R[1], rt, sizeof rt);
    sy("R=%s N", rt);
    bool ag = f[AI] || f[AJ];
    if(let || (ag && !f[M])) {              /* letters: F=ma, the i parts and the j parts */
        for(int i = UI; i <= TT; i++) NOT_USED(i);
        if(!ag) NOT_USED(M);
        if(!ag) { answer_p("R="); answer_text(rt); line("Fill in a (0 and 0: constant speed, at rest) to find the letters", false); return true; }
        cx ai = f[AI] ? f[AI] : z, aj = f[AJ] ? f[AJ] : z, m = f[M] ? f[M] : c_sym(12);
        bool still = c_is(ai, 0) && c_is(aj, 0);
        an("R=%s", rt);
        part_head(still ? "Constant speed or at rest: R=0" : "F=ma: the i parts, the j parts");
        char const *mw = f[M] ? mt(m) : "m";
        for(int c = 0; c < 2; c++) {
            cx w = c ? aj : ai;
            if(still) sy("%s: %s=0", c ? "j" : "i", mt(R[c]));
            else { char aw[80]; snprintf(aw, sizeof aw, "%s", mb(w)); if(f[M]) sy("%s: %s=%s" MTM "%s", c ? "j" : "i", mt(R[c]), mw, aw); else sy("%s: %s=%sm", c ? "j" : "i", mt(R[c]), aw); }
        }
        cx E[2] = { sm_less(R[0], c_mul(m, ai)), sm_less(R[1], c_mul(m, aj)) };
        int un[4], nu = 0;
        for(int c = 0; c < 2; c++) for(int l; nu < 3 && (l = mletter(E[c], un, nu)) >= 0; ) un[nu++] = l;
        cx val[2] = { 0, 0 };
        if(nu == 1) {
            val[0] = mroot(E[c_free_of(E[0], un[0])], un[0]);
            cx o = val[0] ? sm_at(E[!c_free_of(E[0], un[0])], un[0], val[0]) : 0;
            if(!val[0]) return fail("Math ERROR", "No value makes both parts agree", -1);
            double d = o ? cas_eval(o, NULL) : 0;
            if(isfinite(d) && fabs(d) > 1e-6) return fail("Math ERROR", "The i parts and the j parts\ngive different values", -1);
        }
        else if(nu != 2 || !mpair(E[0], E[1], un, val))
            return fail("Math ERROR", nu > 2 ? "Too many letters: two equations find two" : nu ? "Can't solve these two together" : "No letter to find: a is not needed", -1);
        if(nu == 2 && un[1] != 12 && un[0] == 12) { cx v = val[0]; val[0] = val[1]; val[1] = v; un[0] = un[1]; un[1] = 12; }
        for(int i = 0; i < nu; i++) {
            char n1[8];
            snprintf(n1, sizeof n1, "%c=", un[i] == S_X ? 'x' : 'a' + un[i]);
            bool mass = un[i] == 12 && !f[M];
            if(mass && cas_eval(val[i], NULL) <= 0) return fail("Math ERROR", "The mass comes out as 0 or less:\ncheck a and the forces", AI);
            sy("%s%s%s", n1, mt(val[i]), mass ? " kg" : "");
            mans(n1, val[i], mass ? "kg" : "");
        }
        return true;
    }
    if(ag) {                                /* m and a too: what is missing from ma is one more force */
        cx o[2];
        for(int c = 0; c < 2; c++) o[c] = sm_less(c_mul(f[M], f[AI + c] ? f[AI + c] : z), R[c]);
        if(!c_is(o[0], 0) || !c_is(o[1], 0)) {
            next_part();
            head("F=ma: ma-R is one more force");
            for(int i = UI; i <= TT; i++) NOT_USED(i);
            mij(o[0], o[1], x, sizeof x);
            sa("Another force=%s N", x);
            return solved();
        }
    }
    if(!f[M] || !f[TT]) { NOT_USED(UI); NOT_USED(UJ); if(!f[M]) NOT_USED(TT); }
    double r0 = cas_eval(R[0], NULL), r1 = cas_eval(R[1], NULL);
    answer_p(strlen(rt) > 40 ? "R:" : (snprintf(t, sizeof t, "R=%s N", rt), t));
    double mag = hypot(r0, r1);
    { char b[40]; nb(r0, 10, b); if(strlen(b) > 8) nb(r0, 5, b); snprintf(x, sizeof x, r0 < 0 ? "(%s)" SQ : "%s" SQ, b);
      nb(r1, 10, b); if(strlen(b) > 8) nb(r1, 5, b); snprintf(y, sizeof y, r1 < 0 ? "(%s)" SQ : "%s" SQ, b); }
    sy("|R|=" ROOT "(%s+%s)", x, y);
    if(how) sy("|R|=%s N", mt(c_flt(mag)));
    ans_num("|R|=", mag, "N");
    double brg = atan2(r0, r1) * 180 / DM_PI;
    if(brg < 0) brg += 360;
    if(mag > 1e-9) {
        bool ax_ = r0 == 0 || r1 == 0;          /* along i or j: no angle to give */
        double ang = atan2(r1, fabs(r0)) * 180 / DM_PI;     /* from i or -i, the way it points */
        fmt_acc(fabs(ang), s, sizeof s);
        char ax[40], ay[40];
        nb(fabs(r0), how ? 5 : 10, ax); nb(fabs(r1), how ? 5 : 10, ay);
        if(ax_) sa("Along %s%c", r0 + r1 < 0 ? MMN : "", r1 == 0 ? 'i' : 'j');
        else {
            char const *side = ang >= 0 ? "above" : "below", *of = r0 < 0 ? MMN : "";
            sy("tan" THETA "=%s" DIV "%s, " THETA "=%s" DEG " %s %si", ay, ax, s, side, of);
            an("%s" DEG " %s %si", s, side, of);
            if(r0 < 0) {                    /* it points left: the angle with i is the rest of 180 */
                char al[40];
                fmt_acc(180 - fabs(ang), al, sizeof al);
                sy("With i: 180-%s=%s" DEG, s, al);
                an("%s" DEG " from i", al);
            }
        }
        if(how == 1) { fmt_acc(brg, s, sizeof s); sy("Bearing of R (clockwise from North): %s%s" DEG, brg0(s), s); an("Bearing=%s%s" DEG, brg0(s), s); }
    }
    carry_num("Ri", r0); carry_num("Rj", r1);
    part_head("Equilibrium: the force that balances");
    ij_txt(-r0 + 0.0, -r1 + 0.0, false, x, sizeof x);
    sa("F=" MMN "R=%s N", x);
    if(how == 1 && mag > 1e-9) {
        fmt_acc(fmod(brg + 180, 360), s, sizeof s);
        sy("The same size, the opposite way: bearing %s%s" DEG, brg0(s), s);
        an("Its bearing=%s%s" DEG, brg0(s), s);
    }
    next_part();
    if(!f[M]) return true;
    double m = cas_eval(f[M], NULL);
    if(!(m > 0)) return fail("Range ERROR", "m: more than 0", M);
    double ai = r0 / m, aj = r1 / m;
    head("F=ma: a=R" DIV "m");
    char aij[60], uij[60], vij[60];
    ij_txt(ai, aj, true, aij, sizeof aij);
    sy("a=(%s)" DIV "%s", rt, mt(f[M]));
    sa("a=%s m/s" SQ, aij);
    ans_num("|a|=", hypot(ai, aj), "m/s" SQ);
    carry_num("a=", hypot(ai, aj));
    next_part();
    if(!f[TT]) return true;
    double ui = f[UI] ? cas_eval(f[UI], NULL) : 0, uj = f[UJ] ? cas_eval(f[UJ], NULL) : 0, tt = cas_eval(f[TT], NULL);
    if(!isfinite(ui) || !isfinite(uj) || !isfinite(tt)) return fail("Missing Value", "t, u: numbers", TT);
    double vi = ui + ai * tt, vj = uj + aj * tt;
    head("v=u+at");
    ij_txt(ui, uj, false, uij, sizeof uij);
    ij_txt(vi, vj, true, vij, sizeof vij);
    sy("v=(%s)+%s(%s)", uij, mt(f[TT]), aij);
    sa("v=%s m/s", vij);
    ans_num("Speed=", hypot(vi, vj), "m/s");
    return true;
}

//--- Moments ---------------------------------------------------------------------------------

/* A beam on one or two supports, with up to two loads, in kg or in newtons: 7357/2 Jun23 Q17 (4g N at X: show m=9.6),
   Nov20 Q13 (one pivot, W in terms of g), Jun19 Q14 (over a shelf's edge), Jun25 Q18 (a chain that pulls down).
   Each equation with one unknown left is used in turn: moments first, then up = down */
typedef struct { char const *nm; cx f, d; int fs, ds; char tx[60]; bool up; } mfor_t;       /* a force: size, place, their symbols */
static bool mom_side(cx x0, mfor_t const *F, int n, char *lt, char *rt, int size)
{
    bool any = false;
    lt[0] = rt[0] = 0;
    for(int k = 0; k < n; k++) {
        cx arm = sm_less(F[k].d, x0);
        if(!arm || cas_error) return false;
        if(c_is(arm, 0) || c_is(F[k].f, 0)) continue;
        double v = cas_eval(arm, NULL);
        bool neg = isfinite(v) && v < 0, right = neg == F[k].up;    /* a load to the right turns it as a reaction to the left */
        char *o = right ? rt : lt;
        int l = (int)strlen(o);
        snprintf(o + l, size - l, "%s%s" MTM "%s", l ? "+" : "", F[k].tx, mb(neg ? sm_neg(arm) : arm));
        any = true;
    }
    if(!lt[0]) strcpy(lt, "0");
    if(!rt[0]) strcpy(rt, "0");
    return any;
}
static bool t_moments(A, uint8_t const *ch)
{
    enum { HOW, LEN, BM, P1, Q2, W1, D1, W2, D2, RA, RB, GG };
    static double was_l, was_w, was_r;      /* the last beam and its support 2, for "does it change?" */
    bool ok = true, kg = ch[HOW] == 0;
    cx f[12] = { 0 };
    for(int i = 1; i < 11; i++) f[i] = mfld(a, i, &ok);
    if(!ok) return false;
    bool ing = ch[GG] == 2;
    for(int i = 1; i < 11; i++) if(has_g(f[i])) ing = true;
    char const *g1;
    cx G = g_box(ing ? 2 : ch[GG], &g1), z = c_int(0);
    char gs[8];
    snprintf(gs, sizeof gs, "%s%s", ing ? "" : MTM, g1);
    for(int i = LEN; i <= D2; i++) if(f[i] && msign(f[i]) < 0) return fail("Range ERROR", "0 or more", i);
    if(!f[P1] && !f[Q2] && !f[RA] && !f[RB]) return fail("Missing Value", "Where is a support?", P1);
    /* a load typed as a letter, M, with nothing else unknown but the reactions: M is what is asked (the 7357/2 specimen
       Q11: a rod that balances on one support), not a letter to answer in */
    for(int w = W1; w <= W2; w += W2 - W1) {
        int let = f[w] && c_type(f[w]) == C_SYM ? c_kind(f[w]) : -1, un = 1, eq = (f[P1] || f[RA]) + (f[Q2] || f[RB]) + ((f[RA] || !f[P1]) && (f[RB] || !f[Q2]));
        if(let < 0 || let >= 27 || let == GS) continue;
        for(int i = 1; i < 11; i++) if(i != w && f[i] && !c_free_of(f[i], let)) let = -1;
        un += !f[BM] + (f[P1] && !f[RA]) + (f[RA] && !f[P1]) + (f[Q2] && !f[RB]) + (f[RB] && !f[Q2]);
        int o = w == W1 ? W2 : W1;
        un += !f[w + 1] + ((f[o] || f[o + 1]) ? !f[o] + !f[o + 1] : 0);
        if(let >= 0 && un <= 2 && eq >= 1 && f[w + 1]) f[w] = 0;
    }
    if(!f[LEN]) return fail("Missing Value", "Length: of the beam or rod", LEN);
    for(int i = P1; i <= D2; i++) if((i < W1 || i == D1 || i == D2) && f[i] && cas_eval(sm(c_div(f[i], f[LEN])), NULL) > 1 + 1e-9) return fail("Range ERROR", "It is off the beam: 0 to its\nlength", i);
    mfor_t *F = calloc(5, sizeof *F);
    if(!F) return fail("Memory ERROR", NULL, -1);
    int n = 0, at[5];
    cx c = c_div(f[LEN], c_int(2));
    #define ADD(NM, SZ, PL, S, UPW, I) do { F[n].nm = NM; F[n].fs = (SZ) ? -1 : (S); F[n].f = (SZ) ? (SZ) : c_sym(S); \
        F[n].ds = (PL) ? -1 : (S) + 5; F[n].d = (PL) ? (PL) : c_sym((S) + 5); F[n].up = UPW; at[n++] = I; } while(0)
    ADD("W", f[BM], c, S_F0, false, BM);
    if(f[W1] || f[D1]) ADD("W" S1, f[W1], f[D1], S_F0 + 1, false, W1);
    if(f[W2] || f[D2]) ADD("W" S2, f[W2], f[D2], S_F0 + 2, false, W2);
    if(f[P1] || f[RA]) ADD("R" S1, f[RA], f[P1], S_F0 + 3, true, RA);
    if(f[Q2] || f[RB]) ADD("R" S2, f[RB], f[Q2] ? sm_less(f[LEN], f[Q2]) : 0, S_F0 + 4, true, RB);
    #undef ADD
    for(int k = 0; k < n; k++) {
        if(F[k].fs >= 0) { snprintf(F[k].tx, sizeof F[k].tx, "%s", F[k].nm); continue; }
        if(kg && !F[k].up && !has_g(F[k].f)) { snprintf(F[k].tx, sizeof F[k].tx, "%s%s", mb(F[k].f), gs); F[k].f = c_mul(F[k].f, G); }
        else snprintf(F[k].tx, sizeof F[k].tx, "%s", mb(F[k].f));
    }
    bool one = !((f[P1] || f[RA]) && (f[Q2] || f[RB]));
    head(one ? "Moments about the support" : "Moments, then up = down");
    if(f[RA] && c_is(f[RA], 0)) line("About to tilt: no reaction at support 1", false);
    if(f[RB] && c_is(f[RB], 0)) line("About to tilt: no reaction at support 2", false);
    int found = 0, lx = -1, nx = 0;
    bool used[8] = { false };
    /* a letter in a place or a weight, and values enough to find it: it is one more unknown (R1=150 and support 1 at X) */
    for(int k = 0; k < n; k++) nx += (F[k].fs >= 0) + (F[k].ds >= 0);
    for(int i = 1; i < 11 && lx < 0; i++) lx = mletter(f[i], NULL, 0);
    for(int i = 1; i < 11; i++) if(mletter(f[i], &lx, 1) >= 0) nx = 9;
    if(nx > 1) lx = -1;
    while(1) {
        int pick = -1, un = -1;
        cx e = 0, x0 = 0;
        for(int q = 0; q < n + 1 && pick < 0; q++) {    /* about each support, then each other force (its own is not in it), then vertically */
            int o = q < n ? n - 1 - q : n;
            if(one && q) o = q == 1 ? n : n - q;        /* (one support: up = down second) */
            if(used[o] || (o < n && !(F[o].up || q >= 2 || (one && q)))) continue;
            if(o < n && F[o].ds >= 0) continue;
            cx s = z;
            for(int k = 0; k < n; k++) {
                cx t1 = o < n ? c_mul(F[k].f, c_sub(F[k].d, F[o].d)) : F[k].f;
                s = F[k].up ? c_sub(s, t1) : c_add(s, t1);
            }
            s = sm_ex(s);
            if(!s || cas_error) { cas_error = 0; continue; }
            int cnt = 0, u = -1;
            for(int k = S_F0; k < S_F0 + 15; k++) if(!c_free_of(s, k)) { cnt++; u = k; }
            if(lx >= 0 && !c_free_of(s, lx)) { cnt++; u = lx; }
            if(cnt == 1 && !(o == n && n < 2)) { pick = o; un = u; e = s; x0 = o < n ? F[o].d : 0; }
        }
        if(pick < 0) break;
        used[pick] = true;
        cx v = mroot(e, un);
        if(!v || cas_error) { cas_error = 0; continue; }
        v = sm(v);
        char l[220], r[220];
        if(pick < n) {
            if(!one || !F[pick].up) sy("Moments about %s:", !pick ? "the middle" : F[pick].up ? pick == n - 1 && (f[Q2] || f[RB]) ? "support 2" : "support 1" : "that point");
            mom_side(x0, F, n, l, r, sizeof l);
        }
        else {
            line("Up = down (it is at rest):", false);
            l[0] = r[0] = 0;
            for(int k = 0; k < n; k++) { char *o = F[k].up ? l : r; int m = (int)strlen(o); if(!c_is(F[k].f, 0)) snprintf(o + m, sizeof l - m, "%s%s", m ? "+" : "", F[k].tx); }
        }
        sy("%s=%s", l, r);
        if(un == lx) {
            char nm[4] = { lx == S_X ? 'x' : 'a' + lx, '=', 0 };
            bool far_ = !(f[BM] && !c_free_of(f[BM], lx)) && !(f[W1] && !c_free_of(f[W1], lx)) && !(f[W2] && !c_free_of(f[W2], lx));
            sy("%s%s", nm, mt(v));
            mans(nm, v, far_ ? "m" : "");
            f[LEN] = sm_at(f[LEN], lx, v);
            lx = -2;
        }
        for(int k = 0; k < n; k++) {
            if(F[k].fs == un) {
                F[k].f = v;
                snprintf(F[k].tx, sizeof F[k].tx, "%s", mb(v));
                cx q = sm_div(v, G);
                bool body = !F[k].up;
                if(body) sy("%s=%s N, mass=%s" DIV "%s=%s kg", F[k].nm, mt(v), mt(v), ing ? "g" : gs + 1, mt(q));
                else sy("%s=%s N", F[k].nm, mt(v));
                cas_error = 0;
                if(k == 0) {
                    if(kg) { mans("Mass=", q, "kg"); mans("W=", v, "N"); } else { mans("W=", v, "N"); mans("Mass=", q, "kg"); }
                }
                else {
                    char nm[24];
                    snprintf(nm, sizeof nm, "%s=", F[k].nm);
                    mans(nm, v, "N");
                    if(body) mans(k == 1 && at[1] == W1 ? "Load 1 mass=" : "Load 2 mass=", q, "kg");
                }
            }
            if(F[k].ds == un) {
                bool rb = at[k] == RB;
                cx w = rb ? sm_less(f[LEN], v) : v;
                char nm[40];
                snprintf(nm, sizeof nm, at[k] == W1 ? "Load 1 at=" : at[k] == W2 ? "Load 2 at=" : rb ? "Support 2 from right=" : "Support 1 from left=");
                sy("%s%s m", nm, mt(w));
                mans(nm, w, "m");
                F[k].d = v;
            }
            if(F[k].fs != un) F[k].f = sm_at(F[k].f, un, v);
            if(F[k].ds != un) F[k].d = sm_at(F[k].d, un, v);
        }
        found++;
    }
    if(!found) {
        for(int s = 0; s < 27; s++) if(s != GS) for(int i = 1; i < 11; i++) if(f[i] && !c_free_of(f[i], s)) { free(F); return fail("Missing Value", "Not enough given to find it:\none more value", -1); }
        free(F);
        return fail("Missing Value", "Not enough given to find it", -1);
    }
    double L = cas_eval(f[LEN], NULL), g0 = g_num(ch[GG]), sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    double r1 = NAN, r2 = NAN;
    /* (letters: any sizes will do, the two must agree in the letters too) */
    for(int i = 0; i < 27; i++) sv[i < 26 ? i : S_X] = 1.3 + 0.17 * i;
    sv[GS] = g0;
    double w = cas_eval(F[0].f, sv), Lx = cas_eval(f[LEN], sv);
    for(int q = 0; q < 2; q++) {                        /* what is shown must hold it at rest: up = down, and no turning */
        cx e = z;
        for(int k = 0; k < n; k++) { cx t1 = q ? c_mul(F[k].f, F[k].d) : F[k].f; e = F[k].up ? c_sub(e, t1) : c_add(e, t1); }
        e = sm_ex(e);
        cas_error = 0;
        double d = e ? cas_eval(e, sv) : NAN;
        if(!e || isnan(d) || fabs(d) <= 0.005 * w * (q ? Lx : 1)) continue;      /* (a reaction may be typed rounded) */
        free(F);
        for(int i = 1; i < 11 && lx > -2; i++) if(mletter(f[i], NULL, 0) >= 0) return fail("Missing Value", "Not enough given to find it:\none more value", i);
        return fail("Math ERROR", one ? "It can't rest on one support:\nfill in the other one" : "These don't balance: check the\nreactions and places", !one ? RA : f[P1] || f[RA] ? Q2 : P1);
    }
    for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
    sv[GS] = g0;
    w = cas_eval(F[0].f, sv);
    for(int k = 0; k < n; k++) {                        /* what came out must be possible */
        double d = in_unit(F[k].d, f[LEN]), m_ = cas_eval(F[k].f, sv);
        bool neg = !F[k].up && (isfinite(m_) ? m_ : in_unit(F[k].f, F[0].f)) < 0;
        if(cas_eval(f[LEN], NULL) <= 0) d = -1;
        if(!neg && !(d < -0.005 || d > 1.005)) continue;       /* (a reaction may be typed rounded) */
        free(F);
        return fail("Math ERROR", neg ? "A mass comes out below 0: check\nthe supports and reactions" : "It comes out off the beam: check\nthe values", -1);
    }
    for(int k = 1; k < n; k++) if(F[k].up) *(at[k] == RA ? &r1 : &r2) = cas_eval(F[k].f, sv);
    if(!one && isfinite(r1) && isfinite(r2) && f[P1] && f[Q2] && n == 3 && !c_cmp(f[P1], f[Q2]))
        line("The supports are the same distance from the middle, so by symmetry R" S1 "=R" S2, false);
    if((isfinite(r1) && r1 < -1e-9) || (isfinite(r2) && r2 < -1e-9)) {
        /* (a reaction can't pull: on a support that only holds up, it is no longer at rest) */
        sy("R%s is negative: a support can only push up, so the beam tips about support %s", r1 < -1e-9 ? S1 : S2, r1 < -1e-9 ? "2" : "1");
        line("(right only if that end is held down, by a chain or a hinge)", false);
        an("It tips about support %s", r1 < -1e-9 ? "2" : "1");
    }
    if(isfinite(L) && isfinite(w) && isfinite(r2)) {
        if(fabs(L - was_l) < 1e-9 && fabs(w - was_w) < 1e-6 * w && fabs(r2 - was_r) > 1e-6) {
            char x[40], y[40];
            snprintf(x, sizeof x, "%s%s", mt(nicen(ing ? was_r / g0 : was_r)), ing ? "g" : "");
            snprintf(y, sizeof y, "%s%s", mt(nicen(ing ? r2 / g0 : r2)), ing ? "g" : "");
            sy("Before, R" S2 " was %s N. Now it is %s N: it has changed, it is %s", x, y, r2 < was_r ? "smaller" : "larger");
            an("R" S2 " was %s: changed", x);
        }
        was_l = L; was_w = w; was_r = r2;
    }
    line("Uniform: the weight acts at the middle", false);
    free(F);
    return solved();
}

//--- Constant acceleration, in letters ----------------------------------------------------------

/* 7357/2 Jun23 Q13 (u to 3u: t=2u/g, then s=4u^2/g), Jun19 Q13 (v=root(2gh)); a letter found when four are given */
static bool t_suvat(A)
{
    bool ok = true, let = false;
    cx f[5];
    int emp = 0;
    for(int i = 0; i < 5; i++) { f[i] = mfld(a, i, &ok); if(ok && f[i] && cas_has_letter(f[i])) let = true; if(!a[i][0]) emp++; }
    if(!ok) return false;
    for(int i = 0; i < 5; i++) if(f[i] && (!c_free_of(f[i], S_X) || (!c_free_of(f[i], 19) && (!f[4] || c_free_of(f[4], 19))))) return fail("Math ERROR", "It changes with t: use\nVariable Acceleration", i);
    if(!let) return t_mech(a, 0, map_suvat, 5);
    if(emp > 2) return fail("Missing Value", "Fill in three of them (at rest: 0; falling: a is g)", -1);
    static int const sy5[5] = { 18, 20, 21, 0, 19 };
    static char const nm[] = "suvat";
    static char const *const un[5] = { "m", "m/s", "m/s", "m/s" SQ, "s" };
    /* a letter to find: four given, or a fifth */
    int lt = -1;
    for(int i = 0; i < 5 && emp < 2 && lt < 0; i++) lt = mletter(f[i], NULL, 0);
    if(!emp && lt < 0) return fail("Missing Value", "Leave empty what to find", -1);
    int todo[5], nt = 0;
    if(!f[4]) todo[nt++] = 4;               /* t, then the rest */
    for(int i = 0; i < 4; i++) if(!f[i]) todo[nt++] = i;
    for(int k = lt >= 0 ? -1 : 0; k < nt; k++) {
        int x = k < 0 ? lt : sy5[todo[k]], miss = k < 0 ? (nt ? todo[0] : 4) : -1;
        for(int i = 0; k >= 0 && i < nt; i++) if(i != k && !f[todo[i]]) miss = todo[i];     /* the other unknown: the equation without it */
        if(k > 0) miss = todo[0];           /* (not from a value just found) */
        if(k >= 0 && miss < 0) miss = todo[k] == 4 ? 0 : 4;
        cx q[5];
        char tx[5][80];
        for(int i = 0; i < 5; i++) { q[i] = f[i] ? f[i] : c_sym(sy5[i]); if(f[i]) snprintf(tx[i], sizeof tx[i], "%s", mb(f[i])); else { tx[i][0] = nm[i]; tx[i][1] = 0; } }
        cx half = c_rat(1, 2), l, r;
        char const *fm, *mu4 = MTM, *mul = mu4;
        if(strlen(tx[4]) == 1 && !isdigit((unsigned char)tx[4][0])) { if(strlen(tx[3]) == 1) mul = ""; if(strlen(tx[1]) == 1) mu4 = ""; }     /* (3t, but X times 2) */
        char e1[260];
        #define T2 (tx[4])
        if(miss == 0) { fm = "v=u+at"; l = q[2]; r = c_add(q[1], c_mul(q[3], q[4])); snprintf(e1, sizeof e1, "%s=%s+%s%s%s", tx[2], tx[1], tx[3], mul, T2); }
        else if(miss == 1) { fm = "s=vt-" DIV; l = q[0]; r = mul_sub(q[2], q[4], c_mul(half, c_mul(q[3], c_powi(q[4], 2)))); fm = "s=vt-at" SQ DIV "2"; snprintf(e1, sizeof e1, "%s=%s" MTM "%s-%s" MTM "%s" SQ DIV "2", tx[0], tx[2], T2, tx[3], T2); }
        else if(miss == 2) { fm = "s=ut+at" SQ DIV "2"; l = q[0]; r = mul_add(q[1], q[4], c_mul(half, c_mul(q[3], c_powi(q[4], 2)))); snprintf(e1, sizeof e1, "%s=%s%s%s+%s%s%s" SQ DIV "2", tx[0], tx[1], mu4, T2, tx[3], mul, T2); }
        else if(miss == 3) { fm = "s=(u+v)t" DIV "2"; l = q[0]; r = c_mul(half, c_mul(c_add(q[1], q[2]), q[4])); snprintf(e1, sizeof e1, "%s=(%s+%s)" MTM "%s" DIV "2", tx[0], tx[1], tx[2], T2); }
        else { fm = "v" SQ "=u" SQ "+2as"; l = c_powi(q[2], 2); r = c_add(c_powi(q[1], 2), c_times(2, c_mul(q[3], q[0])));
               snprintf(e1, sizeof e1, "%s%s%s" SQ "=%s%s%s" SQ "+2" MTM "%s" MTM "%s", strlen(mt(q[2])) > 1 && tx[2][0] != '(' ? "(" : "", tx[2], strlen(mt(q[2])) > 1 && tx[2][0] != '(' ? ")" : "",
                        strlen(mt(q[1])) > 1 && tx[1][0] != '(' ? "(" : "", tx[1], strlen(mt(q[1])) > 1 && tx[1][0] != '(' ? ")" : "", tx[3], tx[0]); }
        #undef T2
        char h[64];
        char xs[4] = { k < 0 ? (x == S_X ? 'x' : (char)('a' + x)) : nm[todo[k]], 0 };
        headf("%s: %s", xs, fm);
        char gv[120] = "Given:";
        for(int i = 0; i < 5; i++) if(a[i][0]) { int n = (int)strlen(gv); snprintf(gv + n, sizeof gv - n, " %c=%s", nm[i], mt(f[i])); }
        if(k <= 0) line(gv, false);
        for(char *p = e1; *p; p++) if(*p == '-') *p = '\x87';
        line(e1, false);
        cx e = sm_ex(c_sub(r, l)), v = mroot(e, x);
        if(!v || cas_error) return fail("Math ERROR", "It can't be found from these", -1);
        cx co = cas_diff(e, x);             /* c x = d: the line between */
        if(co && !cas_error && c_free_of(co, x) && !c_is(co, 1)) {
            cx d = sm_neg(cas_subst(e, x, c_int(0))), sg = co;
            double sv[S_COUNT];
            for(int i = 0; i < S_COUNT; i++) sv[i] = 1;
            if(cas_eval(co, sv) < 0) { sg = sm_neg(co); d = sm_neg(d); }
            if(x < 26 && sg && d && !c_is(sg, 1)) { char m1[80]; snprintf(m1, sizeof m1, "%s", mb(sg)); sy("%s%s%s=%s", m1, strlen(m1) > 0 && m1[strlen(m1) - 1] >= '0' && m1[strlen(m1) - 1] <= '9' ? "" : MTM, xs, mt(d)); }
        }
        cas_error = 0;
        v = sm(v);
        cas_work_reset();
        char lh[16];
        snprintf(lh, sizeof lh, "%s = " R0, xs);
        fw(lh, v);
        snprintf(h, sizeof h, "%s=", xs);
        mans(h, v, k < 0 ? "" : un[todo[k]]);
        carry(h, v);
        if(k < 0) { for(int i = 0; i < 5; i++) if(f[i]) f[i] = sm_at(f[i], x, v); }
        else f[todo[k]] = v;
        next_part();
    }
    if(!a[0][0] && a[3][0] && f[3] && has_g(f[3])) line("Still above the ground there? Then its height at the start is more than s", false);
    return solved();
}

//--- Projectiles -----------------------------------------------------------------------------------

/* a height above the ground on a row; g=9.8 has two figures */
static void two_fig(char const *n, double v, char const *u)
{
    int k = xs_acc;
    char s[40];
    xs_acc = 9;
    fmt_acc(v, s, sizeof s);
    xs_acc = k;
    sy("g has 2 figures, so to 2 s.f.: %s%s %s", n, s, u);
}
static bool proj_letters(A)
{
    bool ok = true;
    cx U = mfld(a, 0, &ok), th = mfld(a, 1, &ok), h = mfld(a, 4, &ok), d = mfld(a, 7, &ok), g = c_sym(GS);
    if(!ok) return false;
    if(!U) U = c_sym(20);
    if(!th) th = c_sym(S_THETA);
    if(h && !c_is(h, 0)) return fail("Math ERROR", "In letters: from ground to ground only (h empty)", 4);
    cx s = trd(F_SIN, th), c = trd(F_COS, th), s2 = trd(F_SIN, sm(c_times(2, th)));
    cx t = c_div(c_times(2, c_mul(U, s)), g);
    head("Time in the air: up and down, s=0");
    fw("0 = " R0 "t - " FRA("1", "2") "gt" SQ, c_mul(U, s));
    fw("t = 0 or t = " R0, t);
    val_p("t=", t);
    part_head("Range: across, no force: R=U cos " THETA MTM "t");
    fw("R = " R0 MTM R1, c_mul(U, c), t);
    line("2 sin " THETA " cos " THETA " = sin 2" THETA, false);
    cx R = mul_div(c_powi(U, 2), s2, g);
    fw("R = " R0, R);
    val_p("R=", R);
    if(d) {
        part_head("Lands at least that far: R" GE "d");
        fw(R0 " " GE " " R1, R, d);
        fw(R0 " " GE " " R1, c_powi(U, 2), mul_div(d, g, s2));
        line("Square root: both sides are positive", false);
        fw(R0 " " GE " " RT(R1), U, mul_div(d, g, s2));
        fa(plab(""), R0 " " GE " " RT(R1), U, mul_div(d, g, s2));
    }
    part_head("Greatest height: v=0 going up");
    fw("0 = " SUP("") "(" R0 ")" SQ " - 2gH", c_mul(U, s));
    cx H = mul_div(c_powi(U, 2), c_powi(s, 2), c_times(2, g));
    fw("H = " R0, H);
    val_p("H=", H);
    line("Assume: a particle, no air resistance", false);
    return solved();
}
/* 7357/2 Jun23 Q20: thrown from 1.8 m, caught at 0.3 m by a dog that set off 0.2 s later */
static bool t_projectile(A)
{
    enum { LAND = 10, ATT, CATCH, ATH };
    if(strpbrk(a[0], "ABCDFGHIJKLMNOPQRSTUVWXYZ") || strpbrk(a[1], "ABCDFGHIJKLMNOPQRSTUVWXYZ") || strstr(a[1], "theta")) return proj_letters(a);
    bool extra = a[LAND][0] || a[ATT][0] || a[CATCH][0] || a[ATH][0] || (a[6][0] && a[7][0] && !a[0][0] && !a[1][0] && !a[2][0] && !a[3][0]);
    if(!extra) return t_proj(a);
    double ux = 0, uy = 0, h = 0, g = 9.8, y = 0, U, th;
    if(a[4][0] && !value_of(a[4], &h, 4, "A number")) return false;
    if(a[5][0] && !value_of(a[5], &g, 5, "g: more than 0")) return false;
    if(a[LAND][0] && !value_of(a[LAND], &y, LAND, "A number")) return false;
    if(!(g > 0)) return fail("Range ERROR", "g: more than 0", 5);
    head("Across and up, apart");
    if(!a[0][0] && !a[1][0] && !a[2][0] && !a[3][0] && a[6][0] && a[7][0]) {     /* where and when it lands (the specimen 7357/2 Q17) */
        double q, r;
        if(!value_of(a[6], &q, 6, "A time in s") || !value_of(a[7], &r, 7, "A number")) return false;
        if(!(q > 0)) return fail("Range ERROR", "t: more than 0", 6);
        ux = r / q; uy = (y - h + g * q * q / 2) / q;
        sy("Across, no force: %J=%J" MTM "u, so u=%E m/s", r, q, ux);
        sy("Up, s=ut+at" SQ DIV "2: %J=%Ju" MMN "%J" MTM "%J" SQ, y - h, q, g / 2, q);
        sy("so u=%E m/s up at the start", uy);
        ans_num("Across=", ux, "m/s");
        ans_num("Up=", uy, "m/s");
        ans_num("Start speed U=", hypot(ux, uy), "m/s");
        ans_num(THETA "=", atan2(uy, ux) * 180 / DM_PI, DEG);
    }
    else if((a[2][0] || a[3][0]) && !(a[0][0] && a[1][0] && (!a[2][0] || !a[3][0]))) {     /* (one of them beside U and theta: named as not used) */
        if((a[0][0] || a[1][0]) && (!a[2][0] || !a[3][0])) return fail("Missing Value", "Across and Up: both, or U and " THETA, a[2][0] ? 3 : 2);
        if(a[2][0] && !value_of(a[2], &ux, 2, "A number")) return false;
        if(a[3][0] && !value_of(a[3], &uy, 3, "A number")) return false;
        sy("Across: %J m/s. Up: %J m/s", ux, uy);
    }
    else {
        if(!a[0][0]) return fail("Missing Value", "U: the speed at the start", 0);
        if(!a[1][0]) return fail("Missing Value", THETA ": the angle above the horizontal", 1);
        if(!value_of(a[0], &U, 0, "A number") || !value_of(a[1], &th, 1, "A number")) return false;
        ux = U * cos(th * 3.14159265358979323846 / 180); uy = U * sin(th * 3.14159265358979323846 / 180);
        sy("Across: %J cos %J" DEG " = %s m/s all the way", U, th, mt(nicen(ux)));
        sy("Up: %J sin %J" DEG " = %s m/s at the start", U, th, mt(nicen(uy)));
    }
    double t = NAN, R = NAN;
    part_head("Time: up, s=ut+at" SQ DIV "2");
    double D = uy * uy + 2 * g * (h - y);
    if(!(D >= 0)) return fail("Math ERROR", "It never gets to that height", LAND);
    t = (uy + sqrt(D)) / g;
    double t1 = (uy - sqrt(D)) / g;
    if(!(t > 0)) return fail("Math ERROR", "No time in the air: check the values", 3);
    sy("s=%J-%J=%J m (it %s)", y, h, y - h, y < h ? "comes down" : "goes up");
    sy("%J=%Et" MMN "%Jt" SQ, y - h, uy, g / 2);
    sy("%Jt" SQ MMN "%Et%s%J=0", g / 2, uy, y - h < 0 ? MMN : "+", fabs(y - h));
    if(t1 > 1e-9) sy("t=%E s going up, t=%E s coming down: above it for %E s", t1, t, t - t1);
    else sy("t=%E s (the root more than 0)", t);
    ans_num("t=", t, "s");
    next_part();
    R = ux * t;
    head("How far across: speed" MTM "t");
    sy("R=%E" MTM "%E=%E m", ux, t, R);
    ans_num("R=", R, "m");
    if(uy > 0) {
        part_head("Greatest height: v=0 going up");
        sy("0=%E" SQ "+2(" MMN "%J)s, s=%E m above the start", uy, g, uy * uy / (2 * g));
        sy("Its speed there is the speed across: %E m/s", ux);
        ans_num("H=", h + uy * uy / (2 * g), "m");
    }
    part_head("Speed there: v" SQ "=u" SQ "+2as up, the same across");
    double vy = -sqrt(D), V = hypot(ux, vy);
    sy("Up: v" SQ "=%E" SQ "+2(" MMN "%J)(%J)=%E", uy, g, y - h, D);
    sy("Speed=" ROOT "(%E" SQ "+%E)=%E m/s", ux, D, V);
    ans_num("V=", V, "m/s");
    carry_num("t=", t);
    if(a[ATT][0]) {
        double q;
        if(!value_of(a[ATT], &q, ATT, "A time in s")) return false;
        next_part();
        char h1[60];
        snprintf(h1, sizeof h1, "At t=%s", gg(q));
        head(h1);
        double x = ux * q, z = h + uy * q - g * q * q / 2, w = uy - g * q;
        sy("Across: %E" MTM "%J=%E m", ux, q, x);
        sy("Height: %J+%E" MTM "%J" MMN "%J" MTM "%J" SQ "=%E m", h, uy, q, g / 2, q, z);
        sy("Up speed: v=%E" MMN "%J" MTM "%J=%E m/s", uy, g, q, w);
        if(q > t + 1e-9) { char b[24]; nb(t, 3, b); an("Landed: t=%s s", b); }
        ans_num("Across=", x, "m");
        ans_num("Height=", z, "m");
        ans_num("Speed=", hypot(ux, w), "m/s");
        double an1 = atan2(w, ux) * 180 / DM_PI;
        sy("tan" THETA "=%E" DIV "%E: %E" DEG " %s the horizontal", fabs(w), ux, fabs(an1), an1 >= 0 ? "above" : "below");
    }
    if(a[ATH][0]) {
        double z;
        if(!value_of(a[ATH], &z, ATH, "A number")) return false;
        double D2 = uy * uy + 2 * g * (h - z);
        if(!(D2 >= 0)) return fail("Math ERROR", "It never gets to that height", ATH);
        next_part();
        headf("At height %s m: v" SQ "=u" SQ "+2as", gg(z));
        sy("Up: v" SQ "=%E" SQ "+2(" MMN "%J)(%J)=%E", uy, g, z - h, D2);
        sy("v=\xe5\xbe" "%E m/s up; still %E m/s across", sqrt(D2), ux);
        sy("Speed=" ROOT "(%E" SQ "+%E" SQ ")=%E m/s", ux, sqrt(D2), hypot(ux, sqrt(D2)));
        ans_num("Speed=", hypot(ux, sqrt(D2)), "m/s");
        double ta = (uy - sqrt(D2)) / g, tb = (uy + sqrt(D2)) / g;
        if(ta > 1e-9) sy("It is there at t=%E s (going up) and t=%E s (coming down)", ta, tb);
        else sy("It is there at t=%E s", tb);
    }
    if(a[CATCH][0]) {
        double w;
        if(!value_of(a[CATCH], &w, CATCH, "A time in s")) return false;
        if(!(w >= 0) || !(t - w > 0)) return fail("Range ERROR", "It sets off before the ball lands", CATCH);
        part_head("Who catches it: from rest, constant a");
        double q = t - w, acc = 2 * R / (q * q);
        sy("Same place, same time: s=%E m", R);
        sy("t=%E-%J=%E s, u=0", t, w, q);
        sy("s=ut+at" SQ DIV "2: %E=a" MTM "%E" SQ DIV "2", R, q);
        sy("a=2" MTM "%E" DIV "%E" SQ "=%E m/s" SQ, R, q, acc);
        two_fig("a=", acc, "m/s" SQ);
        ans_num("Catcher's a=", acc, "m/s" SQ);
        sy("If it runs at a constant speed: %E" DIV "%E=%E m/s", R, q, R / q);
    }
    return true;
}

//--- One object on a slope or flat ground: a weight, letters ------------------------------------------

/* every value a letter: T(cos+mu sin)=M(a+mu g) (7357/2 Jun19 Q17a). One of P, a, mu, m is found, and R, F */
static bool slope_letters(A, uint8_t const *ch)
{
    enum { T, M, G, Q, P, AC, R, F, B, W };
    bool ok = true;
    cx f[10];
    double rf;
    for(int i = 0; i < 10; i++) {
        if((i == R || i == F) && a[i][0]) {
            ok = ok && value_of(a[i], &rf, i, "A number");
            if(ok) return fail("Math ERROR", "With a letter in the question, R and F are found: leave them empty", i);
        }
        else f[i] = mfld(a, i, &ok);
    }
    if(!ok) return false;
    /* (g stays a letter with the others, as a "show that" has it: the form's own 9.8 is not what was typed) */
    cx g = f[G] && cas_eval(f[G], NULL) != 9.8 ? f[G] : c_sym(GS), z = c_int(0), m = f[M] ? f[M] : f[W] ? c_div(f[W], g) : c_sym(12);
    bool flat = !f[T] || c_is(f[T], 0);
    cx s = f[T] ? trd(F_SIN, f[T]) : z, c = f[T] ? trd(F_COS, f[T]) : c_int(1), sb = f[B] ? trd(F_SIN, f[B]) : z, cb = f[B] ? trd(F_COS, f[B]) : c_int(1);
    int x = -1;
    cx p = f[P], ac = f[AC], mu = f[Q];
    if(!f[M] && !f[W]) x = 12;
    bool free_ = !p && !ac && mu;                       /* (mu and no P, a: let go, so a is found, as with numbers) */
    if(!p) { if(x < 0 && !free_) { x = S_K1; p = c_sym(S_K1); } else p = z; }
    if(!ac) { if(x < 0) { x = S_K2; ac = c_sym(S_K2); } else ac = z; }
    if(!mu) { if(x < 0) { x = S_K3; mu = c_sym(S_K3); } else mu = z; }
    if(x < 0) return fail("Missing Value", "Leave empty what to find", -1);
    bool dn = ch[10] == 2, rest = false, open = false;
    cx mg = c_mul(m, g), Rn = sm_less(c_mul(mg, c), c_mul(p, sb)), al = mul_sub(p, cb, c_mul(mg, s)), mR = c_mul(mu, Rn);
    if(!ch[10]) {                                       /* from rest: friction acts against the way it goes */
        if(x == S_K2) {
            double q = in_unit(al, mg), fq = in_unit(mR, mg);
            dn = q < 0;
            if(isfinite(q) && isfinite(fq)) rest = fabs(q) <= fq + 1e-12; else open = true;
        }
        else dn = x == S_K3 ? in_unit(c_sub(al, c_mul(m, ac)), mg) < 0 : cas_eval(ac, NULL) < 0;
    }
    head(flat ? "Up = down, then F=ma forward" : "Across the slope, then F=ma along it");
    fw(f[B] ? "R + P sin " AL " = " R0 : "R = " R0, c_mul(mg, c));
    if(x != S_K1) fw("R = " R0, Rn);
    if(rest) {
        cx F_ = sm(dn ? c_neg(al) : al);
        fw("Friction can be up to " MU "R = " R0, sm(mR));
        fw("At rest: F = " R0, F_);
        line("Friction can hold it: it stays at rest", false);
        an("At rest: a=0");
        mans("R=", Rn, "N");
        mans("F=", F_, "N");
        carry_num("a=", 0);
        return solved();
    }
    if(free_) line("No P given: P=0", false);
    line("Friction F=" MU "R", false);
    if(dn && !flat) line("Friction acts up the slope", false);
    if(open) an(dn ? "(if it slides down)" : flat ? "(if it moves)" : "(if it goes up: else set Moving)");
    sy("%s", flat ? (dn ? "P+F = ma" : f[B] ? "P cos " AL MMN "F = ma" : "P" MMN "F = ma") : dn ? "P+F" MMN "mg sin " THETA " = ma" : f[B] ? "P cos " AL MMN "F" MMN "mg sin " THETA " = ma" : "P" MMN "F" MMN "mg sin " THETA " = ma");
    cx fr = mR, e = c_sub(al, c_mul(m, ac));
    e = sm_ex(dn ? c_add(e, fr) : c_sub(e, fr));
    cx v = mroot(e, x);
    if(!v || cas_error) return fail("Math ERROR", "It can't be found from these", -1);
    v = cas_factor(sm(v));
    if(!v || cas_error) return fail("Math ERROR", NULL, -1);
    char const *n = x == S_K1 ? "P" : x == S_K2 ? "a" : x == S_K3 ? MU : "m";
    char l[24];
    line("Put R into it and collect what to find:", false);
    snprintf(l, sizeof l, "%s = " R0, n);
    fw(l, v);
    snprintf(l, sizeof l, "%s=", n);
    mans(l, v, x == S_K1 ? "N" : x == S_K2 ? "m/s" SQ : x == S_K3 ? "" : "kg");
    cx R1v = sm_at(Rn, x, v);
    if(R1v && !cas_error) mans("R=", R1v, "N");
    cas_error = 0;
    return true;
}
static bool t_surface(A, uint8_t const *ch)
{
    enum { TH, M, G, Q, P, AC, RN, FN, B, W };
    for(int i = 0; i < 10; i++) {
        bool ok = true;
        cx e = a[i][0] ? parse(a[i], i, &ok) : 0;
        if(!ok) return false;
        if(e && i != RN && i != FN && cas_has_letter(e)) return slope_letters(a, ch);
    }
    char (*b)[200] = malloc(12 * 200);      /* (the fields with a weight as its mass, flat ground as 0) */
    if(!b) return fail("Memory ERROR", NULL, -1);
    memcpy(b, a, 12 * 200);
    double w, g = 9.8, m;
    bool ok = true;
    if(b[W][0]) {
        if(b[M][0]) { free(b); return fail("Too Many Values", "m or its weight: not both", W); }
        ok = value_of(b[W], &w, W, "A number") && (!b[G][0] || value_of(b[G], &g, G, "A number"));
        if(ok) {
            m = w / g;
            snprintf(b[M], 200, "(%s)/(%s)", b[W], b[G][0] ? b[G] : "9.8");
            head("Its mass from its weight");
            sy("m=W" DIV "g=%J" DIV "%J=%E kg", w, g, m);
        }
    }
    uint8_t c[12];
    memcpy(c, ch, sizeof c);
    c[9] = ch[10];                          /* (t_slope's Moving:) */
    /* the angle left empty: found when the rest is enough for it, else the ground is flat */
    if(ok && !b[TH][0]) {
        int n = 0;
        for(int i = 1; i < 8; i++) if(i != G && b[i][0]) n++;
        double q[XF_MAXF], (*sol)[XF_MAXF] = malloc(XF_SOLS * sizeof *sol);
        if(!sol) { free(b); return fail("Memory ERROR", NULL, -1); }
        LATE(formula);
        if(!PART_IS_OPEN(formula)) { free(sol); free(b); return fail("Memory ERROR", NULL, -1); }
        xf_form_t const *fm = &xf_forms[2];
        for(int i = 0; i < fm->nf; i++) q[i] = fm->f[i].def == XF_ZERO ? 0 : fm->f[i].def == XF_NINE8 ? 9.8 : NAN;
        for(int i = 0; i < 9 && ok; i++) if(b[i][0]) ok = value_of(b[i], &q[i], i, "A number");
        int k = 0;
        /* (enough given flat: it is flat) */
        double q0 = q[TH];
        q[TH] = 0;
        bool flat = ok && xf_solve_any(2, q, sol, &k) == XF_OK;
        if(!flat && isnan(q[P])) { q[P] = 0; flat = ok && xf_solve_any(2, q, sol, &k) == XF_OK; }
        q[TH] = q0;
        (void)n;
        free(sol);
        if(flat) { strcpy(b[TH], "0"); line("Flat ground: " THETA "=0", false); }
    }
    ok = ok && t_slope((char const (*)[200])b, c);
    free(b);
    return ok;
}
