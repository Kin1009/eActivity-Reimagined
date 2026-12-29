/* CG100+: GCSE Maths, geometry, trigonometry, mensuration, vectors (inside sci_gcse.c; sci.h says how to add a form): GCSE words and GCSE methods only.
   Its fields, equations and calcs, then its groups of forms, listed in GCSE_GEO. Its cases: tests/sci_gcse_geo_cases.py

   Most forms here are a list of RULES (ge_rules): each says how one letter follows from others, already the way round a
   student writes it, so that pi stays pi, a square root is worked out in two lines and an answer that is a multiple of pi
   is given so too. A rule: "V=p*R^2*H/3|words for a line above it". Letters: the form's fields. p: pi. Functions: q( square
   root, c( cube root, s( k( t( sin cos tan, S( K( T( their inverses, in degrees. In front: "C1:" only while choice C is on
   option 1, "G!:" only when G was typed, "G?:" only when it was not. The first rule that can go on does; those of a value typed must agree with it. */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define G_PI "\xe6\x4f"
#define G_DEG "\x9c"
#define S_D "\xb9"
#define G_RAD (M_PI / 180)
static SMALL bool G_NEAR(double a, double b, double r) { return fabs(a - b) <= r * fmax(1, fmax(fabs(a), fabs(b))); }

static sci_unit_t const G_ANG[] = { { G_DEG, 1, 0 }, { 0 } };
static sci_unit_t const G_TIME[] = { { "s", 1, 0 }, { "min", 60, 0 }, { "h", 3600, 0 }, { 0 } };
static sci_unit_t const G_RATE[] = { { "per s", 1, 0 }, { "per min", 1. / 60, 0 }, { "per h", 1. / 3600, 0 }, { "litres per s (cm)", 1000, 0 }, { "litres per min (cm)", 1000. / 60, 0 }, { "litres per h (cm)", 1000. / 3600, 0 },
    { "litres per s (m)", .001, 0 }, { "litres per min (m)", .001 / 60, 0 }, { "litres per h (m)", .001 / 3600, 0 }, { 0 } };      /* (the lengths' unit) */
static sci_unit_t const G_LIT[] = { { "(lengths in cm)", 1000, 0 }, { "(lengths in m)", .001, 0 }, { 0 } };

//--- Numbers ----------------------------------------------------------------------------------------

/* figures that write v exactly (at most 7), 0: it goes on */
static int ge_exact(double v)
{
    char a[32];
    for(int n = 1; n <= 7; n++) {
        char f[8];                              /* (gint's printf has no * for the figures) */
        snprintf(f, sizeof f, "%%.%de", n - 1);
        snprintf(a, sizeof a, f, v);
        if(fabs(strtod(a, NULL) - v) <= 1e-10 * fabs(v)) return n;
    }
    return 0;
}
/* a number in a line: exact, or to 6 figures (whole from 100000) */
static char const *gn(double v)
{
    static char t[16][24];
    static int k;
    char *o = t[k = (k + 1) & 15];
    if(fabs(v) < 1e-10) v = 0;
    if(fabs(v) >= 1e9 || (v != 0 && fabs(v) < 1e-4)) return sci_n(v, 0);
    double h = v * (1 + 1e-13);             /* (halves go up) */
    if(ge_exact(v) || fabs(v) < 1e5) snprintf(o, 24, ge_exact(v) ? "%.9g" : "%.6g", h);
    else snprintf(o, 24, "%.1f", h);
    return o;
}
/* v = p/q, q to 999 */
static bool ge_ratio(double v, long *p, long *q)
{
    for(long d = 1; d < 1000; d++) {
        double n = v * d, r = floor(n + .5);
        if(fabs(n - r) < 1e-7 * d && fabs(r) < 1e7) { *p = (long)r; *q = d; return true; }
    }
    return false;
}
/* "3", "7/2" (frac: drawn as a fraction) */
static char const *gf(double v, bool frac)
{
    static char t[8][32];
    static int k;
    long p, q;
    char *o = t[k = (k + 1) & 7];
    if(!ge_ratio(v, &p, &q)) return gn(v);
    if(q == 1) snprintf(o, 32, "%ld", p);
    else snprintf(o, 32, frac ? "%s\1%ld\2%ld\2" : "%s%ld/%ld", p < 0 ? "-" : "", labs(p), q);
    return o;
}
/* an answer: all its figures when it ends, else 3 (a large one: to the nearest whole number) */
static void g_ans(char const *name, double v, char const *unit)
{
    if(fabs(v) < 1e-10) v = 0;
    int n = v ? ge_exact(v) : 1, e = v ? (int)floor(log10(fabs(v)) + 1e-9) + 1 : 1;
    if(n && n < e && e <= 9) n = e;
    if(!n) n = e > 5 && e <= 9 ? e : 3;
    sci_ans(name, v, unit, n);
}
/* n/m of pi: "288pi"; NULL when it is not a tidy one */
static char const *ge_pi(double v, bool frac)
{
    static char t[4][40];
    static int k;
    char *o = t[k = (k + 1) & 3];
    double x = v / M_PI;
    if(!isfinite(x) || x == 0) return NULL;
    if(ge_exact(x) && fabs(x) < 1e7) { if(x == 1) return G_PI; snprintf(o, 40, "%s" G_PI, gn(x)); return o; }
    long p, q;
    if(!ge_ratio(x, &p, &q) || q > 60) return NULL;
    char m[16];
    snprintf(m, sizeof m, labs(p) == 1 ? "" : "%ld", labs(p));
    snprintf(o, 40, frac ? "\1%s" G_PI "\2%ld\2" : "%s" G_PI "/%ld", m, q);
    return o;
}
/* a square root in its simplest form, "2 root 41"; NULL: it comes out, or it is not of a whole number */
static char const *ge_surd(double sq)
{
    static char t[40];
    if(sq < 2 || sq > 1e6 || fabs(sq - floor(sq + .5)) > 1e-8 * sq) return NULL;
    long n = (long)floor(sq + .5), a = 1;
    for(long d = 2; d * d <= n; d++) while(n % (d * d) == 0) { n /= d * d; a *= d; }
    if(n == 1) return NULL;
    if(a == 1) snprintf(t, sizeof t, "\3%ld\2", n); else snprintf(t, sizeof t, "%ld\3%ld\2", a, n);
    return t;
}

//--- Rules --------------------------------------------------------------------------------------------

typedef struct {
    sci_field_t const *f;
    int nf;
    char const *const *r;           /* the rules, 0 at the end */
    char const *need, *bad;         /* what to fill in; what is wrong when a value can't be */
    bool words;                     /* short names are words: a times sign between them */
    bool (*post)(void);             /* after the rules, before the answers */
} ge_set_t;
static ge_set_t const *G;
static char ge_let;                 /* every length is a number of these: 3a (0: plain numbers) */
static double gv[128];              /* the values by letter, NAN unknown */
static bool gt[128];                /* typed */
static bool gpi[128];               /* a multiple of pi, by how it was found: not by chance */
static double ge_p = M_PI;
static char gb[240];
static int gl, gm;                  /* what is written, and how: 0 nothing, 1 letters, 2 numbers */
static char const *gp;
static bool ge_word;                /* the last name written is a word */
static char ge_eq;                  /* lengths in x, and this area or volume typed as a number: x follows */
static double ge_is;

static sci_field_t const *ge_field(char c) { for(int i = 0; i < G->nf; i++) if(G->f[i].sym == c) return &G->f[i]; return NULL; }
static char const *ge_sh(char c) { sci_field_t const *f = ge_field(c); return !f ? "?" : f->sh ? f->sh : f->name; }
static void gw(char const *s) { if(gm) { while(*s && gl < (int)sizeof gb - 2) gb[gl++] = *s++; gb[gl] = 0; } }
static double ge_sum(void);
static int ge_dim(sci_field_t const *f) { return (f->sh && f->sh[0] == 'V') || strstr(f->name, "olume") ? 3 : strstr(f->name, "rea") ? 2 : 1; }
/* the letter with the power that c's value has: lengths a, areas a2, volumes a3; "" without a letter. up: raised digits, for an answer */
static char const *ge_pow_of(char c, int times, bool up)
{
    static char t[4][10];
    static int k;
    sci_field_t const *f = ge_field(c);
    char *o = t[k = (k + 1) & 3];
    if(!ge_let || !f || f->units == G_ANG || (f->flags & SF_EXACT)) return "";
    int d = times * ge_dim(f);
    snprintf(o, 10, d == 1 ? "%c" : up ? d == 2 ? "%c" S2 : "%c" S3 : "%c\4%d\2", ge_let, d);
    return o;
}
static char const *ge_val(char c, bool up)      /* 27a3, 36 pi a3, a */
{
    static char t[4][48];
    static int k;
    char *o = t[k = (k + 1) & 3];
    double v = gv[(int)c];
    char const *pi = gpi[(int)c] ? ge_pi(v, !up) : NULL, *n = pi ? pi : up && !ge_exact(v) ? sci_n(v, 3) : gn(v), *l = ge_pow_of(c, 1, up);
    if(up && *l && strchr(n, '/')) snprintf(o, 48, "(%s)%s", n, l);
    else snprintf(o, 48, "%s%s", *l && !strcmp(n, "1") ? "" : n, l);
    return o;
}
static char const *ge_text(char c)  /* a value as it goes into a line: as typed when it is a plain number */
{
    if(ge_let) return ge_val(c, false);
    char const *t = gt[(int)c] ? sci_typed(c) : "";
    sci_field_t const *f = ge_field(c);
    if(t[0] && strspn(t, "0123456789.") == strlen(t) && (!f->units || !strcmp(sci_unit(c), f->units[0].name))) return t;
    char const *pi = gt[(int)c] && gpi[(int)c] ? ge_pi(gv[(int)c], true) : NULL;
    return pi ? pi : gn(gv[(int)c]);
}
static double ge_atom(void)
{
    char c = *gp;
    if(c == '(') { gp++; gw("("); double v = ge_sum(); gp++; gw(")"); return v; }
    ge_word = false;
    if(isdigit((unsigned char)c) || c == '.') {
        char *e, t[16];
        double v = strtod(gp, &e);
        snprintf(t, sizeof t, "%s", gp);
        if(e - gp < 16) t[e - gp] = 0;
        gw(t);
        gp = e;
        return v;
    }
    if(gp[1] == '(' && strchr("aqcsktSKT", c)) {
        gp += 2;
        gw(c == 'q' ? "\3" : c == 'c' ? "cube root of (" : c == 's' ? "sin(" : c == 'k' ? "cos(" : c == 't' ? "tan("
           : c == 'S' ? "sin" S_1 "(" : c == 'K' ? "cos" S_1 "(" : "tan" S_1 "(");
        double v = ge_sum();
        gp++;
        gw(c == 'q' ? "\2" : gm == 2 && strchr("skt", c) ? G_DEG ")" : ")");
        switch(c) {
        case 'a': return fabs(v);
        case 'q': return sqrt(v);
        case 'c': return cbrt(v);
        case 's': return sin(v * G_RAD);
        case 'k': return cos(v * G_RAD);
        case 't': return tan(v * G_RAD);
        case 'S': return asin(v) / G_RAD;
        case 'K': return acos(v) / G_RAD;
        default: return atan(v) / G_RAD;
        }
    }
    gp++;
    if(c == 'p') { gw(G_PI); return ge_p; }
    if(!gm) return gv[(int)c];
    bool br = gm == 2 && ge_let && strlen(ge_text(c)) > 1 && (*gp == '^' || (gl && gb[gl - 1] == '2' && gp[-2] == '-'));      /* (3a) squared */
    if(br) gw("(");
    gw(gm == 1 ? ge_sh(c) : ge_text(c));
    if(br) gw(")");
    ge_word = strlen(ge_sh(c)) > 2 && ge_sh(c)[0] != 'V';
    return gv[(int)c];
}
static double ge_pow(void)
{
    double v = ge_atom();
    if(*gp == '^') { int n = gp[1] - '0'; gp += 2; char t[6]; snprintf(t, sizeof t, "\4%d\2", n); gw(t); v = n == 2 ? v * v : v * v * v; }
    return v;
}
static void ge_strip(int at)        /* "(a+b)" on a line of its own in a fraction: no brackets */
{
    if(gb[at] != '(' || gb[gl - 1] != ')') return;
    int d = 0;
    for(int i = at; i < gl; i++) { d += gb[i] == '('; d -= gb[i] == ')'; if(!d && i < gl - 1) return; }
    memmove(gb + at, gb + at + 1, gl - at - 2);
    gl -= 2;
    gb[gl] = 0;
}
static double ge_mul(void)
{
    int at = gl;
    double v = ge_pow();
    while(*gp == '*' || *gp == '/') {
        if(*gp++ == '*') {
            char const *nx = gm && isalpha((unsigned char)*gp) && *gp != 'p' && gp[1] != '(' ? ge_sh(*gp) : "";
            bool plain = gm == 1 && !G->words && !isdigit((unsigned char)*gp) && !ge_word && (strlen(nx) < 3 || nx[0] == 'V');    /* 2pr, but rate x time */
            if(!plain) gw(S_X);
            v *= ge_pow();
            continue;
        }
        if(gm && gl < (int)sizeof gb - 6) {     /* what stands before it is the top */
            ge_strip(at);
            memmove(gb + at + 1, gb + at, gl - at + 1);
            gb[at] = 1;
            gl++;
        }
        gw("\2");
        int b = gl;
        v /= ge_pow();
        if(gm) ge_strip(b);
        gw("\2");
    }
    return v;
}
static double ge_sum(void)
{
    double v = ge_mul();
    while(*gp == '+' || *gp == '-') {
        bool m = *gp++ == '-';
        gw(m ? "-" : "+");
        double w = ge_mul();
        v = m ? v - w : v + w;
    }
    return v;
}
static double ge_run(char const *body, int mode)    /* body's value; its text in gb */
{
    gp = body;
    gm = mode;
    gl = 0;
    gb[0] = 0;
    double v = ge_sum();
    gm = 0;
    return v;
}
//--- Lines with their arithmetic in them ----------------------------------------------------------------

/* The calcs below keep their values in gv too, by letter. In a text %{E} is E worked out (what a rule has on its right side), as gn
   writes it. A letter before the brace: %f a fraction, %r one on the line (7/2), %b in brackets when it is negative, %k in front of a
   letter (nothing for 1, - for -1), %F and %R so too as a fraction, %p{X}{Y} a point. %+ (first): with its sign. %s %c %d and %v
   (two letters of a string): the arguments. A call with the numbers worked out in C was three times as long */
static double g_e(char const *e) { return ge_run(e, 0); }
static void g_let(char const *s)            /* "c=a+b;d=2*c" */
{
    while(*s) {
        double v = g_e(s + 2);
        gv[(int)*s] = v;
        s = gp + (*gp == ';');
    }
}
static void g_clear(void)                   /* (all bits set: NAN) */
{
    memset(gv, 0xff, sizeof gv);
    memset(gt, 0, sizeof gt);
    memset(gpi, 0, sizeof gpi);
    ge_let = 0;
}
static void g_get(char const *l) { g_clear(); for(; *l; l++) gv[(int)*l] = sci_v(*l); }
static int g_un(char const *l) { int n = 0; for(; *l; l++) n += isnan(gv[(int)*l]); return n; }     /* how many are unknown */
static char const *g_c(double v) { return ge_exact(v) || fabs(v) < 1e-10 ? gn(v) : gf(v, false); }
static char const *g_fmt(char const *f, va_list a)
{
    static char t[8][240];
    static int k;
    char *o = t[k = (k + 1) & 7], one[64];
    int n = 0;
    for(; *f; f++) {
        char const *s = one;
        one[0] = *f;
        one[1] = 0;
        if(*f == '%') {
            bool sg = *++f == '+';
            f += sg;
            char c = *f;
            if(c == 's') s = va_arg(a, char const *);
            else if(c == 'c') one[0] = (char)va_arg(a, int);
            else if(c == 'v') { char const *l = va_arg(a, char const *); one[0] = l[0]; one[1] = l[1]; one[2] = 0; }
            else if(c == 'd') snprintf(one, sizeof one, "%d", va_arg(a, int));
            else {
                f += c != '{';
                double x = g_e(f + 1);
                f = gp;
                if(sg && !(x < 0)) o[n++] = '+';
                bool k1 = c == 'k' || c == 'F' || c == 'R';
                if(k1 && fabs(x) == 1) s = x < 0 ? "-" : "";
                else if(c == 'f' || c == 'F') s = gf(x, true);
                else if(c == 'r' || c == 'R') s = gf(x, false);
                else if(c == 'p') { double y = g_e(f + 2); f = gp; snprintf(one, sizeof one, "(%s, %s)", g_c(x), g_c(y)); }
                else if(c == 'b' && x < 0) snprintf(one, sizeof one, "(%s)", gn(x));
                else s = gn(x);
            }
        }
        while(*s && n < (int)sizeof t[0] - 2) o[n++] = *s++;
        if(*s) sci_over = true;
    }
    o[n] = 0;
    return o;
}
static char const *gsay(char const *f, ...) { va_list a; va_start(a, f); char const *t = g_fmt(f, a); va_end(a); return t; }
/* 341.333-83.3333=258 is wrong as it stands, and a scheme wants 341.333-83.333=258: where a sum of rounded numbers does not come
   out as printed, all of them get the same decimal places, as many as make it right */
static void g_sums(char *t)
{
    for(char *s = t; *s; s++) {
        char *end = s + strspn(s, "0123456789.+-"), o[280], f[] = "%.0f";
        if((s > t && s[-1] != '=' && s[-1] != ' ') || *s < '0' || *end != '=' || s + strcspn(s, "+-") > end) continue;
        end += strcspn(end, " ,)" G_DEG);
        for(int d = 9; d; d--) {
            char *w = o, *e = s;
            f[2] = (char)('0' + d);
            while(e < end) {
                char *b = e;
                double v = isdigit((unsigned char)*b) ? strtod(b, &e) : (e++, 0);
                if(b + strcspn(b, ".") < e - d - 1) w += snprintf(w, 24, f, v); else while(b < e) *w++ = *b++;
            }
            *w = 0;
            double x = g_e(o) - strtod(strrchr(o, '=') + 1, &e);        /* what it is said to be: after the last = */
            if(*e || fabs(x) > .03) break;
            if(fabs(x) > 1e-7) continue;
            if(d < 9) { strcpy(w, end); strcpy(s, o); }
            break;
        }
    }
}
static void gln(char const *f, ...)
{
    va_list a;
    va_start(a, f);
    char *t = (char *)g_fmt(f, a);
    va_end(a);
    g_sums(t);
    sci_line("%s", t);
}
static void g_a(char const *name, char const *e) { g_ans(name, g_e(e), ""); }
static void g_ad(char const *name, char const *e) { g_ans(name, g_e(e), G_DEG); }
static bool g_need(char const *what) { return sci_fail("Not enough values", what); }
static bool near9(double a, double b) { return G_NEAR(a, b, 1e-9); }
static bool near0(double a) { return G_NEAR(a, 0, 1e-12); }
static double g_turn(char const *e) { return fmod(g_e(e), 360); }
#define NOTHING "Nothing to find", "Clear the one you want ([DEL])"
#define G_360 "Check the bearing", "It is from 000" G_DEG " to 360" G_DEG
#define T_TRI "Angles in a triangle add up to 180" G_DEG
#define T_LINE "Angles on a straight line add up to 180" G_DEG
#define SR_NEED "A side with the angle facing it, and one more"
#define CV_NEED "How many of a, how many of b (1: just a)"

/* a rule's conditions; NULL: it does not hold now */
static char const *ge_on(char const *r)
{
    while(r[2] == ':') {
        if(r[1] == '!') { if(!gt[(int)r[0]]) return NULL; }
        else if(r[1] == '?') { if(gt[(int)r[0]]) return NULL; }
        else if(r[1] >= 'a' ? sci_opt(r[0]) == r[1] - 'a' : sci_opt(r[0]) != r[1] - '0') return NULL;     /* (Qe: not on option 4) */
        r += 3;
    }
    return r;
}
static bool ge_known(char const *e)
{
    for(; *e && *e != '|'; e++) if(isalpha((unsigned char)*e) && *e != 'p' && e[1] != '(' && isnan(gv[(int)*e])) return false;
    return true;
}
static void ge_use(char const *e) { for(; *e && *e != '|'; e++) if(isalpha((unsigned char)*e) && *e != 'p' && e[1] != '(' && gt[(int)*e]) sci_v(*e); }

static ge_set_t const fr_set;
static bool ge_bad(void) { return G == &fr_set && gt['x'] ? sci_fail("The hemisphere is too big for it", "Frustum cut from it? Subtract the volumes") : sci_fail("These values can't be right", G->bad ? G->bad : "Check them"); }
/* the lines of L=body, whose value is v */
static void ge_lines(char L, char const *body, double v)
{
    char const *w = strchr(body, '|');
    char let[240], num[240], b[120];
    snprintf(b, sizeof b, "%s", body);
    if(w) b[w - body] = 0;
    if(w) gln("%s", w + 1);
    if(strchr("SKT", b[0]) && b[1] == '(') {        /* sin x = opp/hyp first: the scheme's first mark */
        char in[120];
        snprintf(in, sizeof in, "%s", b + 2);
        in[strlen(in) - 1] = 0;
        char const *fn = b[0] == 'S' ? "sin" : b[0] == 'K' ? "cos" : "tan";
        double r = ge_run(in, 1);
        strcpy(let, gb);
        ge_run(in, 2);
        gln("%s %s=%s=%s=%s", fn, ge_sh(L), let, gb, gn(r));
        gln("%s=%s" S_1 "(%s)=%s" G_DEG, ge_sh(L), fn, gb, gn(v));
        return;
    }
    ge_run(b, 1);
    strcpy(let, gb);
    ge_run(b, 2);
    strcpy(num, gb);
    char mid[80] = "";
    sci_field_t const *f = ge_field(L);
    char const *u = f && f->units == G_ANG ? G_DEG : "";
    if((b[0] == 'q' || b[0] == 'c') && b[1] == '(' && b[strlen(b) - 1] == ')') {
        double x = b[0] == 'q' ? v * v : v * v * v;
        snprintf(mid, sizeof mid, b[0] == 'q' ? "\3%s%s\2=" : "cube root of %s%s=", gn(x), ge_pow_of(L, b[0] == 'q' ? 2 : 3, false));
        char const *s = b[0] == 'q' ? ge_surd(x) : NULL;
        if(s && s[0] != 3) snprintf(mid + strlen(mid), sizeof mid - strlen(mid), "%s%s=", s, ge_pow_of(L, 1, false));
    }
    else if(gpi[(int)L] && ge_pi(v, true) && strchr(b, 'p') && !strchr(num, '=') && strcmp(ge_pi(v, true), num)) snprintf(mid, sizeof mid, "%s%s=", ge_pi(v, true), ge_pow_of(L, 1, false));
    char const *tail = ge_pow_of(L, 1, false);
    if(*tail) u = tail;
    if(!strcmp(num, gn(v))) gln("%s=%s=%s%s", ge_sh(L), let, num, u);
    else {
        char const *nm = f ? f->name : "", *sh = ge_sh(L);
        if(strcmp(nm, sh) && !G->words) gln("%s: %s=%s", nm, sh, let); else gln("%s=%s", sh, let);
        gln("  =%s=%s%s%s", num, mid, gn(v), u);
    }
}
static bool ge_limit(char c, double v)
{
    sci_field_t const *f = ge_field(c);
    if(!isfinite(v) || !f) return isfinite(v);
    if((f->flags & SF_POS) && v <= 1e-9) return false;
    return !((f->flags & SF_GE0) && v < -1e-9);
}
static void ge_load(void)
{
    g_clear();
    for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        if(f->opts || !sci_has(f->sym) || (f->flags & SF_HIDE)) continue;
        gv[(int)f->sym] = sci_peek(f->sym);
        gt[(int)f->sym] = true;
        char const *t = sci_typed(f->sym);
        gpi[(int)f->sym] = t[strspn(t, "0123456789.")] && ge_pi(gv[(int)f->sym], false);
    }
    bool plain = false;
    ge_eq = 0;
    for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        char const *t = gt[(int)f->sym] && f->units != G_ANG && !(f->flags & SF_EXACT) ? sci_typed(f->sym) : "";
        char c = *t ? t[strlen(t) - 1] : 0;
        if(!c) continue;
        if(!isalpha((unsigned char)c) || (strlen(t) > 1 && (uint8_t)t[strlen(t) - 2] == 0xe6)) {
            if(ge_eq || ge_dim(f) < 2) plain = true; else ge_eq = f->sym;
        }
        else if(ge_let && ge_let != c) plain = true; else ge_let = c;
        if(ge_let && f->units) plain = true;
    }
    if(ge_let && (plain || gt['N'])) sci_fail("One letter, in every length", "Type them all as 3a, 2a, or all as numbers");
    if(!ge_let) ge_eq = 0;
    if(ge_eq) { ge_is = sci_v(ge_eq); gv[(int)ge_eq] = NAN; gt[(int)ge_eq] = gpi[(int)ge_eq] = false; }
}
/* 35.2x2=650: x, and the whole numbers beside it for "less than 650" */
static bool ge_solve(void)
{
    if(isnan(gv[(int)ge_eq])) return sci_fail("Not enough values", "Every length with its letter");
    char const *w = ge_pow_of(ge_eq, 1, false), x[2] = { ge_let, 0 };
    bool sq = strchr(w, '2');
    gv['@'] = gv[(int)ge_eq]; gv['$'] = ge_is;
    g_let("_=$/@");
    gln("%s=%s=%{$}", ge_field(ge_eq)->name, ge_val(ge_eq, false));
    gln("%s=%{$}\xb9%{@}=%{_}", w);
    gln(sq ? "%s=\3%{_}\2=%{q(_)}" : "%s=cube root of %{_}=%{c(_)}", x);
    g_let(sq ? "_=q(_)" : "_=c(_)");
    g_a(x, "_");
    double n = floor(gv['_'] - 1e-9);
    if(n < 1 || near9(n + 1, gv['_'])) return true;
    gv['#'] = n;
    gln(sq ? "%s=%{#} gives %{@*#^2}, %{#+1} gives %{@*(#+1)^2}" : "%s=%{#} gives %{@*#^3}, %{#+1} gives %{@*(#+1)^3}", x);
    g_a(gsay("Largest whole %s for less", x), "#");
    return true;
}
static double ge_k(sci_field_t const *f)            /* the unit picked on its row */
{
    char const *u = sci_unit(f->sym);
    for(sci_unit_t const *p = f->units; p && p->name; p++) if(!strcmp(p->name, u)) return p->k;
    return 1;
}
static void ge_conv(char const *e)                  /* 30 min = 1800 s */
{
    static uint32_t done;
    if(!e) { done = 0; return; }
    for(; *e && *e != '|'; e++) for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        if(f->sym != *e || e[1] == '(' || !gt[(int)*e] || !f->units || (done >> i & 1) || !strcmp(sci_unit(*e), f->units[0].name)) continue;
        done |= 1u << i;
        sci_line("%s=%s %s=%s %s", f->sh ? f->sh : f->name, gn(gv[(int)*e] / ge_k(f)), sci_unit(*e), gn(gv[(int)*e]), f->units[0].name);
    }
}
/* everything that follows, with its lines */
static bool ge_go(void)
{
    for(bool did = true; did; ) {
        did = false;
        for(char const *const *r = G->r; *r; r++) {
            char const *e = ge_on(*r);
            if(!e || !isnan(gv[(int)e[0]]) || !ge_known(e + 2)) continue;
            double v = ge_run(e + 2, 0);
            if(!ge_limit(e[0], v)) return ge_bad();
            /* with a larger pi, and all its multiples larger too: is this one of them? */
            for(int i = 0; i < 128; i++) if(gpi[i]) gv[i] *= 2;
            ge_p *= 2;
            double w = ge_run(e + 2, 0);
            ge_p = M_PI;
            for(int i = 0; i < 128; i++) if(gpi[i]) gv[i] /= 2;
            gpi[(int)e[0]] = near9(w, 2 * v);
            gv[(int)e[0]] = v;
            ge_use(e + 2);
            ge_conv(e + 2);
            ge_lines(e[0], e + 2, v);
            did = true;
            break;
        }
    }
    for(char const *const *r = G->r; *r; r++) {     /* a value typed that also follows from the others */
        char const *e = ge_on(*r);
        if(!e || !gt[(int)e[0]] || !ge_known(e + 2)) continue;
        double v = ge_run(e + 2, 0), w = gv[(int)e[0]];
        if(!(fabs(v - w) <= .012 * fabs(w))) {
            char t[80];
            snprintf(t, sizeof t, "%s: %s or %s?", ge_field(e[0])->name, gn(w), isfinite(v) ? gn(v) : "none");
            return sci_fail("The values don't agree", t);
        }
        sci_v(e[0]);
        ge_use(e + 2);
    }
    return true;
}
static ge_set_t const pr_set;
static bool ge_answers(void)
{
    bool any = false;
    for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        char c = f->sym;
        if(f->opts || gt[(int)c] || isnan(gv[(int)c]) || (f->flags & SF_HIDE)) continue;
        any = true;
        if(ge_let && f->units != G_ANG) { sci_ans_text(f->name, ge_val(c, true)); continue; }
        g_ans(f->name, gv[(int)c] / ge_k(f), f->units ? sci_unit(c) : "");
    }
    if(!any) {
        bool full = true;
        for(int i = 0; i < G->nf; i++) full &= G->f[i].opts || (G->f[i].flags & (SF_HIDE | SF_SOFT)) || gt[(int)G->f[i].sym];
        int two = 0;
        for(int i = 0; i < G->nf; i++) two += !G->f[i].opts && gt[(int)G->f[i].sym];
        if(!full && two > 1 && !strncmp(G->need, "Two of", 6)) return sci_fail("These two don't give the rest", "Type the radius too");
        return full ? sci_fail("Nothing to find", "Clear the one you want ([DEL])") : sci_fail("Not enough values", G->need);
    }
    for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        double v = gv[(int)f->sym];
        char const *t = ge_let || !gpi[(int)f->sym] || f->opts || f->units || gt[(int)f->sym] || isnan(v) || (f->flags & SF_HIDE) ? NULL : ge_pi(v, false);
        char nm[60];
        if(!t) continue;
        snprintf(nm, sizeof nm, "%s in terms of " G_PI, f->name);
        sci_ans_text(nm, t);
    }
    /* one value of a solid gives only its diameter: say that the rest is still open, not nothing */
    for(int i = 0; i < G->nf; i++) {
        sci_field_t const *f = &G->f[i];
        if(f->opts || !isnan(gv[(int)f->sym]) || (f->flags & (SF_HIDE | SF_SOFT | SF_IN)) || (f->sym == 'T' && G == &pr_set && sci_opt('Q') % 4) || (f->when && !(f->on >> sci_opt(f->when) & 1))) continue;
        sci_ans_text("For the rest", "type one more value");
        break;
    }
    return true;
}
static ge_set_t const *const ge_sets[13];
static bool ge_calc(void)
{
    G = ge_sets[sci_arg];
    ge_load();
    ge_conv(NULL);
    return !sci_failed() && ge_go() && (!G->post || G->post()) && (!ge_eq || ge_solve()) && ge_answers();
}

//--- Triangles ------------------------------------------------------------------------------------------

#define G_THREE "Fill in two of: hypotenuse, opposite, adjacent, angle"
#define PYT "Pythagoras: a\4""2\2+b\4""2\2=c\4""2\2, c is the hypotenuse"
static char const *const ra_r[] = {
    "O=H*s(T)|SOH: sin x=\1opp\2hyp\2", "A=H*k(T)|CAH: cos x=\1""adj\2hyp\2", "A=O/t(T)|TOA: tan x=\1opp\2""adj\2", "H=O/s(T)|SOH: sin x=\1opp\2hyp\2",
    "O=A*t(T)|TOA: tan x=\1opp\2""adj\2", "H=A/k(T)|CAH: cos x=\1""adj\2hyp\2", "H=q(O^2+A^2)|" PYT, "O=q(H^2-A^2)|" PYT, "A=q(H^2-O^2)|" PYT, 0 };
#define RT_F(n, H, O, A, T, w) { H, n "Hypotenuse", "hyp", 0, SF_POS, .ph = "longest side", .when = w, .on = 6 }, \
    { O, n "Opposite", "opp", 0, SF_POS, .ph = "facing the angle", .when = w, .on = 5 }, \
    { A, n "Adjacent", "adj", 0, SF_POS, .ph = "next to the angle", .when = w, .on = 3 }, { T, n "Angle", "x", G_ANG, SF_POS }
static sci_field_t const ra_f[] = {
    { 'H', "Hypotenuse", "hyp", 0, SF_POS, .ph = "longest side" }, { 'O', "Opposite", "opp", 0, SF_POS, .ph = "side facing the angle" },
    { 'A', "Adjacent", "adj", 0, SF_POS, .ph = "side next to the angle" }, { 'T', "Angle", "x", G_ANG, SF_POS },
    { 'N', "Sides to the nearest", NULL, 0, SF_POS | SF_SOFT | SF_EXACT, .ph = "(empty: exact)" },
};
/* the rest of gv["HOAT"] from two of them, by the form's own rules: 1; 0: not enough, -1: sci_fail was called */
static ge_set_t const ra_set;
static char const ra_L[] = "HOAT";
static int ra_find(void)
{
    int n = 0;
    for(char const *l = ra_L; *l; l++) n += !isnan(gv[(int)*l]);
    if(n < 2) return 0;
    if(gv['T'] >= 90) { sci_fail("The angle must be less than 90" G_DEG, "It is not the right angle"); return -1; }
    if(gv['H'] <= gv['O'] || gv['H'] <= gv['A']) { sci_fail("Check the hypotenuse", "It is the longest side, facing the right angle"); return -1; }
    char const *b = g_un("H") ? "T(O/A)" : g_un("O") ? "K(A/H)" : "S(O/H)";
    if(!ge_go()) return -1;
    if(g_un("T")) {
        gv['T'] = g_e(b);
        ge_lines('T', b, gv['T']);
    }
    return 1;
}
static bool ra_calc(void)
{
    G = &ra_set;
    ge_load();
    ge_conv(NULL);
    int given = 0;
    for(char const *l = ra_L; *l; l++) if(gt[(int)*l]) { given++; sci_v(*l); }
    if(gt['H'] && gt['O'] && gt['A']) {             /* is it right-angled? */
        bool yes = near9(g_e("O^2+A^2"), g_e("H^2"));
        gln("%s\4""2\2+%s\4""2\2=%{O^2+A^2}", ge_text('O'), ge_text('A'));
        gln("%s\4""2\2=%{H^2}", ge_text('H'));
        gln(yes ? "They are equal, so by Pythagoras there is a right angle" : "They are not equal, so by Pythagoras there is no right angle");
        sci_ans_text("Right-angled", yes ? "yes" : "no");
        if(yes) { g_let("T=S(O/H)"); ge_lines('T', "S(O/H)", gv['T']); g_ad("Angle", "T"); }
        return true;
    }
    int got = ra_find();
    if(got <= 0) return got ? false : g_need(G_THREE);
    for(char const *l = ra_L; *l; l++) if(!gt[(int)*l]) g_ans(ge_field(*l)->name, gv[(int)*l], *l == 'T' ? G_DEG : "");
    bool n = !isnan(gv['N']);
    if(given == 2 && !gt['T'] && n) {               /* the sides are rounded: the least and the greatest */
        sci_v('N');
        bool c = gt['H'] && !gt['O'], tn = !gt['H'];
        g_let(tn ? "e=N/2;a=O;b=A" : c ? "e=N/2;a=A;b=H" : "e=N/2;a=O;b=H");
        gln("Bounds: %{a-e} to %{a+e} and %{b-e} to %{b+e}");
        for(int k = 0; k < 2; k++) {
            g_let(k ^ c ? "u=a+e;v=b-e;x=u/v" : "u=a-e;v=b+e;x=u/v");
            if(!tn && gv['x'] > 1) return sci_fail("Not that rounded", "The hypotenuse may be the shorter side");
            g_let(tn ? "y=T(x)" : c ? "y=K(x)" : "y=S(x)");
            gln("%s bound: %s x=\1%{u}\2%{v}\2, x=%{y}" G_DEG, k ? "Upper" : "Lower", tn ? "tan" : c ? "cos" : "sin");
            g_ad(k ? "Upper bound of angle" : "Lower bound of angle", "y");
        }
        return true;
    }
    if(n) sci_check("The rounding was not used: it needs two sides");
    g_ad("Other angle", "90-T");
    gln("Area=\1""1\2""2\2" S_X "%{O}" S_X "%{A}=%{O*A/2}");
    g_a("Area", "O*A/2");
    return true;
}
static ge_set_t const ra_set = { ra_f, 5, ra_r, G_THREE, "The hypotenuse is the longest side", true, NULL };

/* two right-angled triangles with a side in common */
#define G_SH "Hypotenuse|Opposite|Adjacent"
static sci_field_t const rt_f[] = {
    { 'P', "Shared side in 1st", .opts = G_SH, .def = 2 },
    RT_F("1st: ", 'H', 'O', 'A', 'T', 'P'),
    { 'Q', "Shared side in 2nd", .opts = G_SH, .def = 1 },
    RT_F("2nd: ", 'h', 'o', 'a', 'x', 'Q'),
};
static bool rt_calc(void)
{
    static char const L[] = "HOAThoax";
    static char const *const nm[] = { "Hypotenuse", "Opposite", "Adjacent", "Angle" };
    double v[8];
    int sh[2] = { sci_opt('P'), sci_opt('Q') }, n[2] = { 0, 0 };
    G = &ra_set;
    for(int i = 0; i < 8; i++) {
        v[i] = (i & 3) != sh[i / 4] && sci_has(L[i]) ? sci_v(L[i]) : NAN;
        n[i / 4] += !isnan(v[i]);
    }
    int f = n[0] < 2;
    if(n[f] != 2 || n[1 - f] != 1) return g_need("Two in one triangle and one in the other");
    double share = NAN;
    for(int k = 0; k < 2; k++) {
        int t = k ^ f;
        double *w = v + 4 * t;
        if(k) w[sh[t]] = share;
        g_clear();
        for(int i = 0; i < 4; i++) gv[(int)L[i]] = w[i];
        gln(t ? "2nd triangle:" : "1st triangle:");
        int got = ra_find();
        if(got <= 0) return got ? false : g_need(G_THREE);
        for(int i = 0; i < 4; i++) w[i] = gv[(int)L[i]];
        gln("Its other angle: 90-%{T}=%{90-T}" G_DEG);
        share = w[sh[t]];
        gv['w'] = share;
        if(!k) gln("The shared side is %{w}: it is in the other triangle too");
    }
    g_ans("Shared side", share, "");
    for(int i = 0; i < 8; i++) if((i & 3) != sh[i / 4] && !sci_has(L[i])) g_ans(gsay("%s: %s", i > 3 ? "2nd" : "1st", nm[i & 3]), v[i], (i & 3) == 3 ? G_DEG : "");
    return true;
}

/* (to 2 decimal places first: 180-27.04=152.96, not 153.0) */
static void ge_obtuse(char const *when, double v)
{
    gv['v'] = floor(v * 100 + .5) / 100;
    sci_check(gsay("%s: 180-%{v}=%{180-v}" G_DEG, when));
}

static sci_field_t const sr_f[] = {
    { 'a', "Side a", "a", 0, SF_POS }, { 'A', "Angle A, facing a", "A", G_ANG, SF_POS }, { 'b', "Side b", "b", 0, SF_POS },
    { 'B', "Angle B, facing b", "B", G_ANG, SF_POS }, { 'C', "Third angle C", "C", G_ANG, SF_POS },
    { 'Q', "Angle to find is", .opts = "Acute (under 90" G_DEG ")|Obtuse (over 90" G_DEG ")" },
};
static bool sr_calc(void)
{
    static char const L[] = "ABC";
    g_get("aAbBC");
    int na = 0, m = 0;
    double sum = 0;
    bool big = false;
    for(int i = 0; i < 3; i++) {
        double v = gv[(int)L[i]];
        if(isnan(v)) { m = i; continue; }
        na++; sum += v; big |= v >= 180;
    }
    if(big || (na > 1 && sum >= 180 + (na == 3 ? 1e-6 : 0))) return sci_fail("Check the angles", "They add up to 180" G_DEG " in a triangle");
    if(na == 2) {
        gln(T_TRI);
        gv['d'] = gv[(int)L[!m]];
        gv['e'] = gv[(int)L[2 - (m == 2)]];
        gln("%c=180-%{d}-%{e}=%{180-d-e}" G_DEG, L[m]);
        g_let("m=180-d-e");
        gv[(int)L[m]] = gv['m'];
    }
    if(!g_un("ab") && g_un("AB") == 2) return g_un("C") ? g_need(SR_NEED) : sci_fail("The angle is between the sides", "Cosine rule: Solve a Question > Triangle");
    /* (x, X) is the pair that is known, (y, Y) the other: here a A and b B */
    int sw = g_un("aA") > 0;
    if(sw) g_let("t=a;a=b;b=t;t=A;A=B;B=t");
    if(g_un("aA") || g_un("bB") == 2) return g_need(SR_NEED);
    if(!g_un("bB")) return sci_fail(NOTHING);
    int x = 'a' + sw, X = 'A' + sw, y = 'b' - sw, Y = 'B' - sw;
    if(g_un("b")) {
        g_let("b=a*s(B)/s(A)");
        gln("Sine rule: \1%c\2sin %c\2=\1%c\2sin %c\2", y, Y, x, X);
        gln("\1%c\2sin %{B}" G_DEG "\2=\1%{a}\2sin %{A}" G_DEG "\2", y);
        gln("%c=\1%{a}" S_X "sin %{B}" G_DEG "\2sin %{A}" G_DEG "\2=%{b}", y);
        g_a(sw ? "Side a" : "Side b", "b");
        if(na == 2) g_ad(gsay("Angle %c", L[m]), "m");
        g_let("r=B");
        sci_check("Trapezium? The next triangle has one of these angles too: alternate angles are equal");
        goto all;
    }
    g_let("n=b*s(A)/a");
    gln("Sine rule: \1sin %c\2%c\2=\1sin %c\2%c\2", Y, y, X, x);
    gln("\1sin %c\2%{b}\2=\1sin %{A}" G_DEG "\2%{a}\2", Y);
    gln("sin %c=\1%{b}" S_X "sin %{A}" G_DEG "\2%{a}\2=%{n}", Y);
    if(gv['n'] > 1 + 1e-9) return sci_fail("No triangle has these values", "The sine of the angle would be more than 1");
    if(gv['n'] > 1) gv['n'] = 1;
    g_let("c=S(n);r=c;o=180-c");
    gln("%c=sin" S_1 "(%{n})=%{c}" G_DEG, Y);
    if(!(g_e("180-c-A") > 1e-9)) return sci_fail("No triangle has these values", "The two angles would add up to 180" G_DEG " or more");
    bool two = g_e("180-o-A") > 1e-9 && g_e("o-c") > 1e-5;
    if(sci_opt('Q')) {
        if(!two) return sci_fail("It can't be obtuse here", "The angles would add up to more than 180" G_DEG);
        gln("Obtuse: 180-%{c}=%{o}" G_DEG);
        gv['r'] = gv['o'];
    }
    else if(two) ge_obtuse("If the question says it is obtuse", gv['c']);
    g_ad(gsay("Angle %c", Y), "r");
    gln("C=180-%{A}-%{r}=%{180-A-r}" G_DEG);
    g_ad("Angle C", "180-A-r");
all:
    gln("All its angles: %c=%{A}" G_DEG ", %c=%{r}" G_DEG ", C=%{180-A-r}" G_DEG, X, Y);
    return true;
}

static sci_field_t const at_f[] = {
    { 'a', "Side a", "a", 0, SF_POS }, { 'b', "Side b", "b", 0, SF_POS }, { 'C', "Angle between them", "C", G_ANG, SF_POS }, { 'R', "Area", "Area", 0, SF_POS },
    { 'Q', "Sides a and b are", .opts = "Not said|Equal (isosceles)" }, { 'c', "Third side, facing C", "c", 0, SF_POS | SF_IN },
};
static char const *const at_r[] = {
    "Q1:a=b|Equal sides", "Q1:b=a|Equal sides", "Q1:a=q(2*R/s(C))|Equal sides: Area=\1""1\2""2\2a\4""2\2sin C, turned round",
    "Q1:R!:c!:a=q((c/2)^2+(2*R/c)^2)|Half of side c, and the height 2" S_X "area" S_D "c: Pythagoras", "c!:C=K((a^2+b^2-c^2)/(2*a*b))|Cosine rule",
    "R=1/2*a*b*s(C)|Area=\1""1\2""2\2ab sin C, C is between a and b", "a=2*R/(b*s(C))|Area=\1""1\2""2\2ab sin C, turned round", "b=2*R/(a*s(C))|Area=\1""1\2""2\2ab sin C, turned round",
    "C?:C=S(2*R/(a*b))|Area=\1""1\2""2\2ab sin C, turned round",
    "C!:c=q(a^2+b^2-2*a*b*k(C))|Cosine rule", 0 };      /* (a typed C can be obtuse: this one would not agree) */
static bool at_post(void)
{
    if(gt['C'] && gv['C'] >= 180) return sci_fail("Check the angle", "It is less than 180" G_DEG " in a triangle");
    if(!gt['C'] && !gt['c'] && !isnan(gv['C']) && gv['C'] < 90 - 1e-6) ge_obtuse("If the angle is obtuse", gv['C']);
    if((gt['C'] || gt['c']) && !g_un("abC")) {
        g_let("u=q(a^2+b^2-2*a*b*k(C));v=K((b^2+u^2-a^2)/(2*b*u))");
        gln("The other angles: %{v}" G_DEG " facing a, %{180-C-v}" G_DEG " facing b");
    }
    if(gt['C'] && gv['C'] > 90) sci_check("If you want bounds: over 90" G_DEG ", a larger angle makes the area smaller");
    return true;
}
static ge_set_t const at_set = { at_f, 6, at_r, "Two sides and the angle, or the third side", "No triangle has them", true, at_post };

/* a box, or a pyramid with its top above the middle: the diagonal, and its angle with the base */
static sci_field_t const bx_f[] = {
    { 'Q', "Solid", .opts = "Cuboid or wedge|Pyramid|Prism (tent shape)" },
    { 'L', "Length of base", "l", 0, SF_POS }, { 'W', "Width of base", "w", 0, SF_POS }, { 'H', "Height", "h", 0, SF_POS },
    { 'D', "Diagonal of base", "d", 0, SF_POS, .when = 'Q', .on = 3 }, { 'E', "Corner to corner", "s", 0, SF_POS, .when = 'Q', .on = 1 }, { 'e', "Sloping edge", "s", 0, SF_POS, .when = 'Q', .on = 2 },
    { 'M', "AP : PB, 1st number", "a", 0, SF_POS | SF_SOFT | SF_EXACT, .when = 'Q', .on = 4, .ph = "(empty: a corner)" }, { 'N', "AP : PB, 2nd", "b", 0, SF_POS | SF_SOFT | SF_EXACT, .when = 'Q', .on = 4 },
    { 'c', "Along the base", "c", 0, SF_POS, .when = 'Q', .on = 4 }, { 'y', "Length of the line", "s", 0, SF_POS, .when = 'Q', .on = 4 }, { 'j', "Along to P", "p", 0, SF_POS | SF_HIDE }, { 'h', "Half the width", "m", 0, SF_POS | SF_HIDE },
    { 'm', "Half the diagonal", "m", 0, SF_POS | SF_HIDE },
    { 'T', "Angle with the base", "x", G_ANG, SF_POS }, { 'u', "Angle with upright edge", "y", G_ANG, SF_POS | SF_IN, .when = 'Q', .on = 1 },
    { 'f', "Diagonal of side l, h", "f", 0, SF_POS | SF_SOFT, .when = 'Q', .on = 1, .ph = "above the length" }, { 'a', "Angle in the base", "z", G_ANG, SF_POS | SF_SOFT, .when = 'Q', .on = 1, .ph = "from l to the diagonal" },
};
#define PY "Pythagoras in the base"
#define PZ "Pythagoras in the upright triangle"
static char const *const bx_r[] = {
    "Q0:H=q(f^2-L^2)|Pythagoras in the side face", "Q0:D=L/k(a)|cos z=\1l\2""d\2 in the base",
    "Q2:M?:N?:j=L|From the far corner of the base", "Q2:j=M/(M+N)*L|P is this far along", "Q2:h=W/2|The top is above the middle: half the width", "Q2:c=q(j^2+h^2)|" PY, "Q2:H=c*t(T)", "Q2:H=q(y^2-c^2)|" PZ,
    "Q2:y=q(c^2+H^2)|" PZ, "Q2:T=T(H/c)|The angle between the line and the base", "Qc:D=q(L^2+W^2)|" PY, "Q1:m=D/2|Half the diagonal: the top is above the middle", "Q0:D=q(E^2-H^2)|" PZ, "Q1:m=q(e^2-H^2)|" PZ, "Q1:D=2*m",
    "Q0:H=q(E^2-D^2)|" PZ, "Q1:H=q(e^2-m^2)|" PZ, "Q0:H=D*t(T)|The angle is between the diagonal of the base and the line", "Q1:H=m*t(T)|The angle is between the base and the edge",
    "Q0:D=H/t(T)", "Q1:m=H/t(T)", "Q0:H=E*s(T)", "Q1:H=e*s(T)",
    "Q0:E=q(D^2+H^2)|" PZ, "Q1:e=q(m^2+H^2)|" PZ, "Qc:L=q(D^2-W^2)|" PY, "Qc:W=q(D^2-L^2)|" PY, "Q0:T=T(H/D)|The angle between the line and the base", "Q1:T=T(H/m)|The angle between the edge and the base", "Q0:u=90-T|The upright edge is at right angles to the base", 0 };
static bool bx_post(void)
{
    static char const *const to[] = { "a bottom corner to the top corner diagonally opposite", "a corner of the base to the top", "P (or the corner) to the top T, with A at the end where T is" };
    if(!g_un("T")) sci_check("!Angle with the base: of the line from %s", to[sci_opt('Q')]);
    return true;
}
static ge_set_t const bx_set = { bx_f, 18, bx_r, "Length, width and one more, as height (a ratio: both)", "The longest is the line through the solid", false, bx_post };

static char const *const cong_p[] = {
    "#Congruent triangles: the reasons", "SSS\t3 sides equal", "SAS\t2 sides and the angle between them", "ASA (AAS)\t2 angles and a matching side", "RHS\tright angle, hypotenuse, a side",
    "#Not a reason", "Angle not between the sides\t2 can fit", "3 angles\tonly similar",
    "#Similar triangles", "Say why each pair of angles is equal", "3 pairs of equal angles\tsimilar", 0 };

/* the facts, side by side and angle by angle, and the condition they make */
#define CP_S "(not known)|Given|Common to both|Both radii|Equal lengths added|Equal tangents|Parallelogram's sides|Midpoint|Regular shape"
#define CP_A "(not known)|Given|Right angle|Common to both|Vertically opposite|Alternate|Corresponding|Isosceles triangle|Same segment|Opposite, parallelogram|Tangent and radius"
static sci_field_t const cp_f[] = {
    { 'T', "Triangles", NULL, NULL, SF_ALG | SF_EXACT | SF_CAPS, .ph = "(ABC, DEF: in order)" },
    { 'a', "Side: letters 1, 2", .opts = CP_S }, { 'b', "Side: letters 2, 3", .opts = CP_S }, { 'c', "Side: letters 1, 3", .opts = CP_S },
    { 'A', "Angle at letter 1", .opts = CP_A }, { 'B', "Angle at letter 2", .opts = CP_A }, { 'C', "Angle at letter 3", .opts = CP_A },
};
/* a diagram's letters, as typed; their number */
static int ge_names(char sym, char *o, int max)
{
    int n = 0;
    for(char const *p = sci_alg(sym); *p; p = cd_next(p)) if(!cd_let(p)) n += *p == ',' ? 0 : 99; else if(n++ < max) *o++ = al_ch(al_sym(*p)) & ~32;
    *o = 0;
    return n;
}
#define CP_ORD "Letters in matching order: which corner is which?"
#define T_TAN "The angle between a tangent and a radius is 90" G_DEG
static bool cp_calc(void)
{
    static char const *const sr[] = { "given", "common to both triangles", "both are radii", "equal lengths added to, or taken from, equal lengths", "tangents from a point to a circle are equal",
        "opposite sides of a parallelogram are equal", "the midpoint cuts the line in half", "sides of a regular shape are equal" };
    static char const *const ar[] = { "given", "both are 90" G_DEG, "common to both triangles", "vertically opposite angles are equal", "alternate angles are equal", "corresponding angles are equal",
        "base angles of an isosceles triangle are equal", "angles in the same segment are equal", "opposite angles of a parallelogram are equal", T_TAN };
    char L[7], t[60];
    int s[3], a[3], ns = 0, na = 0, n = 1;
    if(ge_names('T', L, 6) != 6) return sci_fail("Triangles", "Their letters in matching order: ABC, DEF");
    int same = 0, right = 0;
    for(int i = 0; i < 6; i++) for(int j = 0; j < i; j++) if(L[i] == L[j]) { if(i / 3 == j / 3) return sci_fail("Triangles", "A letter is there twice"); same++; }
    if(same == 3) return sci_fail("Triangles", "This is one triangle, not two");
    for(int i = 0; i < 3; i++) {
        int j = i == 2 ? 0 : i, k = i == 2 ? 2 : i + 1;
        if((s[i] = sci_opt("abc"[i]))) {
            int two = (L[j] == L[j + 3] || L[j] == L[k + 3]) + (L[k] == L[j + 3] || L[k] == L[k + 3]);
            if(s[i] == 2 ? two < 2 : s[i] == 5 && !two) { snprintf(t, sizeof t, s[i] == 2 ? "%c%c and %c%c are not one side" : "%c%c and %c%c: from one point?", L[j], L[k], L[j + 3], L[k + 3]); return sci_fail(t, CP_ORD); }
            ns++; sci_line("%d  %c%c=%c%c: %s", n++, L[j], L[k], L[j + 3], L[k + 3], sr[s[i] - 1]); }
    }
    for(int i = 0; i < 3; i++) {
        int j = (i + 2) % 3, k = (i + 1) % 3;
        if((a[i] = sci_opt("ABC"[i]))) {
            if((a[i] == 3 || a[i] == 4) && (L[i] != L[i + 3] || (a[i] == 4 && same > 1))) { snprintf(t, sizeof t, a[i] == 3 ? "%c and %c are not one angle" : "%c and %c: not opposite", L[i], L[i + 3]); return sci_fail(t, CP_ORD); }
            if((a[i] == 2 || a[i] == 10) && right++) return sci_fail("Two right angles", "A triangle can have only one");
            na++; sci_line("%d  Angle %c%c%c=angle %c%c%c: %s", n++, L[j], L[i], L[k], L[j + 3], L[i + 3], L[k + 3], ar[a[i] - 1]); }
    }
    char const *c = ns == 3 ? "SSS" : NULL;
    for(int i = 0; i < 3 && !c; i++) if(a[i] && s[i] && s[(i + 2) % 3]) c = "SAS";
    for(int i = 0; i < 3 && !c; i++) if((a[i] == 2 || a[i] == 10) && s[(i + 1) % 3] && ns == 2) c = "RHS";
    for(int i = 0; i < 3 && !c; i++) if(na > 1 && s[i]) c = a[i] && a[(i + 1) % 3] ? "ASA" : "AAS";
    snprintf(t, sizeof t, "Triangles %.3s, %.3s", L, L + 3);
    if(!c && na < 2) return ns == 2 && na ? sci_fail("Not a proof yet", "The angle must be between the two sides") : sci_fail("Not enough facts", "3 sides, 2 and their angle, or 2 angles and 1");
    if(!c) { sci_line("Two pairs of equal angles, so the third pair is equal: similar"); sci_ans_text(t, "similar (no side: not congruent)"); return true; }
    sci_line("So triangles %.3s and %.3s are congruent (%s)", L, L + 3, c);
    sci_line("Their other sides and angles are then equal too");
    sci_ans_text(t, "congruent");
    sci_ans_text("Condition", c);
    return true;
}

//--- Angles -----------------------------------------------------------------------------------------------

static sci_field_t const pg_f[] = {
    { 'N', "Number of sides", "n", 0, SF_POS }, { 'E', "Exterior angle", "e", G_ANG, SF_POS }, { 'I', "Interior angle", "i", G_ANG, SF_POS },
    { 'S', "Sum of interior angles", "S", G_ANG, SF_POS },
};
static char const *const pg_r[] = {
    "E=360/N|Exterior angles add up to 360" G_DEG, "E=180-I|Interior and exterior: angles on a straight line", "N=360/E|Exterior angles add up to 360" G_DEG, "N=S/180+2|Sum of interior angles=180(n-2)",
    "I=180-E|Interior and exterior: angles on a straight line", "S=180*(N-2)|n-2 triangles", 0 };
static bool pg_post(void)
{
    double n = gv['N'];
    if(isnan(n)) return true;
    if(n < 2.9999 || fabs(n - floor(n + .5)) > 1e-6) return sci_fail("No regular polygon has this", "The number of sides must be whole, 3 or more");
    if(!gt['N']) gv['N'] = floor(n + .5);
    sci_line("More sides: the exterior angle is smaller, the interior angle greater");
    return true;
}
static ge_set_t const pg_set = { pg_f, 4, pg_r, "Fill in one of them", "An angle here is less than 180" G_DEG, false, pg_post };

static sci_grid_t const an_g = { 8, 2, { "Number of x", "Number" }, "nn", NULL, NULL };
static sci_field_t const an_f[] = {
    { 'Q', "They are", .opts = "In a triangle|On a straight line|In a quadrilateral|Around a point|In a pentagon|In a hexagon|Co-interior|Equal" },
};
static bool an_calc(void)
{
    static short const sum[] = { 180, 180, 360, 360, 540, 720, 180, 0 };
    static uint8_t const cnt[] = { 3, 0, 4, 0, 5, 6, 2, 2 };
    static char const *const why[] = { T_TRI, T_LINE, "Angles in a quadrilateral add up to 360" G_DEG,
        "Angles around a point add up to 360" G_DEG, "Angles in a pentagon add up to 3" S_X "180=540" G_DEG, "Angles in a hexagon add up to 4" S_X "180=720" G_DEG,
        "Co-interior angles add up to 180" G_DEG, "The angles are equal" };
    int q = sci_opt('Q'), n = 0;
    double k[8], c[8], v[8];
    char t[320] = "";
    g_clear();
    g_let("K=0;C=0");
    gv['S'] = sum[q];
    for(int r = 0; r < 8; r++) {
        double p = sci_num(r, 0), w = sci_num(r, 1);
        if(isnan(p) && isnan(w)) continue;
        k[n] = gv['k'] = isnan(p) ? 0 : p;
        c[n] = gv['c'] = isnan(w) ? 0 : w;
        g_let("K=K+k;C=C+c");
        n++;
    }
    if(!n) return g_need("A row for each angle: 2x+15 is 2 and 15");
    if(cnt[q] && n != cnt[q]) return sci_fail(n < cnt[q] ? "Not enough values" : "Too many angles", gsay("Fill in %d rows, one for each angle", cnt[q]));
    for(int i = 0; i < n; i++) {
        gv['k'] = k[i]; gv['c'] = c[i];
        char const *a = gsay(!k[i] ? "%{c}" : c[i] ? "%k{k}x%+{c}" : "%k{k}x");
        if(i) strcat(t, q == 7 ? "=" : k[i] < 0 || (k[i] == 0 && c[i] < 0) ? "" : "+");
        strcat(t, a);
    }
    gln(why[q]);
    if(q == 7) {
        gv['K'] = k[0] - k[1]; gv['C'] = c[1] - c[0];
        gln("%s", t);
        if(gv['K'] == 0) return sci_fail(near9(gv['C'], 0) ? "Nothing to find" : "They are not equal", "Give an angle with x in it");
        if(gv['K'] != 1) gln("%{K}x=%{C}");
    }
    else {
        gln("%s=%{S}", t);
        if(gv['K'] == 0) {
            if(!near9(gv['C'], sum[q])) return sci_fail("Not possible", gsay("They add up to %{C}, not %d", sum[q]));
        }
        else {
            gln(gv['K'] == 1 ? "x%+{C}=%{S}" : "%{K}x%+{C}=%{S}");
            g_let("C=S-C");
            if(gv['K'] != 1) gln("%{K}x=%{C}");
        }
    }
    bool x = gv['K'] != 0;
    if(x) { g_let("x=C/K"); gln("x=%{x}"); g_a("x", "x"); }
    for(int i = 0; i < n; i++) {
        v[i] = k[i] * (x ? gv['x'] : 0) + c[i];
        gv['v'] = v[i];
        if(v[i] <= 0) return sci_fail("Check the angles", gsay("Angle %d would be %{v}" G_DEG, i + 1));
        if(k[i] != 0) g_ad(gsay("Angle %d", i + 1), "v");
    }
    #define G_EQ(p, r) near9(v[p], v[r])
    #define G_90(p) near9(v[p], 90)
    if(q == 0) {
        bool e1 = G_EQ(0, 1), e2 = G_EQ(1, 2);
        if(!(e1 && e2) && (e1 || e2 || G_EQ(0, 2))) { gln("Two angles are equal, so the triangle is isosceles"); gln("(base angles of an isosceles triangle are equal)"); e1 = true; e2 = false; }
        sci_ans_text("Triangle", e1 && e2 ? "equilateral: all angles are 60" G_DEG : e1 ? "isosceles" : G_90(0) || G_90(1) || G_90(2) ? "right-angled" : "scalene: no equal angles");
    }
    if(q == 2) {                                    /* in order round the shape */
        bool p[2];
        for(int i = 0; i < 2; i++) {
            gv['a'] = v[i]; gv['b'] = v[i + 1];
            p[i] = near9(v[i] + v[i + 1], 180);
            if(p[i]) gln(i ? "Angle 2+angle 3=%{a}+%{b}=180: co-interior angles add up to 180" G_DEG ", so two sides are parallel" : "Angle 1+angle 2=%{a}+%{b}=180: co-interior angles add up to 180" G_DEG ", so two sides are parallel");
        }
        bool op = near9(v[0] + v[2], 180);
        if(!p[0] && !p[1] && op) sci_ans_text("Opposite angles", "add up to 180" G_DEG ": cyclic");
        else sci_ans_text("Shape", p[0] && p[1] ? G_EQ(0, 1) ? "rectangle or square" : "parallelogram or rhombus" : p[0] || p[1] ? "trapezium" : G_EQ(0, 2) || G_EQ(1, 3) ? "may be a kite" : "no parallel sides");
        sci_check("Angles in order round the shape");
    }
    return true;
}

static char const *const ar_p[] = {
    "#Reasons (write them in these words)", "Angles on a straight line add up to 180" G_DEG, "Angles around a point add up to 360" G_DEG, "Vertically opposite angles are equal",
    "Angles in a triangle add up to 180" G_DEG, "Angles in a quadrilateral add up to 360" G_DEG, "Base angles of an isosceles triangle", "    are equal", "Exterior angle of a triangle=sum of the", "    two opposite interior angles",
    "#Parallel lines", "Z\talternate angles are equal", "F\tcorresponding angles are equal", "C\tco-interior angles add up to 180" G_DEG,
    "#To show a triangle is isosceles", "1 Move each angle into the triangle", "    (Z, F, C or a straight line)", "2 Two of its angles are equal", "3 So it is isosceles",
    "#Polygon", "Exterior angles\tadd up to 360" G_DEG, "Interior angles\tadd up to 180(n-2)" G_DEG,
    "#Shapes by their angles", "Kite\t1 pair of opposite angles equal", "Parallelogram\topposite angles equal", "Trapezium\t2 pairs side by side: 180" G_DEG, 0 };

static sci_field_t const ct_f[] = {
    { 'Q', "You are given", .opts = "Angle at centre|Angle at the edge|Angle in semicircle|Cyclic quadrilateral|Tangent, radius|Two tangents|Tangent, chord|Cyclic, sides meet" },
    { 'A', "Angle", "x", G_ANG, SF_POS },
    { 'M', "Ratio: 1st angle", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 0x88, .ph = "if given" }, { 'N', "to 2nd angle", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 0x88 },
    { 'B', "Angle where they meet", NULL, G_ANG, SF_POS, .when = 'Q', .on = 0x80, .ph = "if given" },
    { 'D', "The angle is", .opts = "Outside the circle|To the diameter AC", .when = 'Q', .on = 0x80 },
    { 'L', "Letters", NULL, NULL, SF_ALG | SF_EXACT | SF_CAPS, .ph = "(if you like: see Notes)" },
};
static char ct_l[6];
/* an answer under its own angle's name: at = "ACB" as places in the letters typed */
static char const *ct_name(char const *at)
{
    char l[4] = "";
    for(int i = 0; i < 3; i++) l[i] = at[i] == 'o' ? 'O' : ct_l[at[i] - '0'];
    return gsay(gv['v'] > 180 ? "Angle reflex %s" : "Angle %s", l);
}
static void ct_ans(char const *name, char const *at, double v)
{
    char const *n = name;
    gv['v'] = v;
    if(v > 180) name = "Reflex, at the centre";         /* an obtuse angle at the edge */
    if(*ct_l) {
        name = ct_name(at);
        gln("%s=%{v}" G_DEG, name);
    }
    else if(sci_opt('Q') == 7) gln("%s: %{v}" G_DEG, name);
    g_ans(name, v, G_DEG);
    if(v > 180) {
        gln("360-%{v}=%{360-v}" G_DEG);
        ct_ans(n, at, 360 - v);
    }
}
static bool ct_calc(void)
{
    #define T_CEN "The angle at the centre of a circle is twice the angle at the circumference"
    #define T_CYC "Opposite angles of a cyclic quadrilateral add up to 180" G_DEG
    #define T_SEG "Angles in the same segment are equal"
    /* a line of working; an answer: its name, its corners (NULL: no letters of its own), its size; or, no name: the next so many only when that is over 0 */
    static struct { char const *t, *at, *e; } const st[] = {
        { T_CEN }, { "%{a}" S_D "2=%{a/2}" G_DEG }, { "At the circumference", "012", "a/2" }, { T_CYC }, { "180-%{a/2}=%{180-a/2}" G_DEG }, { "Opposite that, on the circle", 0, "180-a/2" }, { 0, "3", "180-a" },
        { "O%c and O%c are radii, so the triangle is isosceles: base angles are equal" }, { "(180-%{a})" S_D "2=%{(180-a)/2}" G_DEG }, { "Between radius and chord", "o02", "(180-a)/2" }, { 0 },
        { T_CEN }, { "2" S_X "%{a}=%{2*a}" G_DEG }, { "At the centre", "0o2", "2*a" }, { T_SEG }, { "In the same segment", 0, "a" }, { T_CYC }, { "180-%{a}=%{180-a}" G_DEG }, { "Opposite, on the circle", 0, "180-a" }, { 0 },
        { "The angle in a semicircle is 90" G_DEG }, { "Angle facing the diameter", 0, "90" }, { T_TRI }, { "180-90-%{a}=%{90-a}" G_DEG }, { "Third angle", 0, "90-a" }, { 0 },
        { T_CYC }, { "180-%{a}=%{180-a}" G_DEG }, { "Opposite angle", "123", "180-a" }, { T_LINE }, { "Outside the opposite corner: 180-%{180-a}=%{a}" G_DEG }, { "Outside the opposite corner", 0, "a" }, { 0 },
        { T_TAN }, { "Tangent and radius", 0, "90" }, { T_TRI }, { "180-90-%{a}=%{90-a}" G_DEG }, { "Third angle of the triangle", 0, "90-a" }, { 0 },
        { T_TAN }, { "Angles in a quadrilateral add up to 360" G_DEG }, { "360-90-90-%{a}=%{180-a}" G_DEG }, { "Between the radii, at the centre", "0o2", "180-a" },
        { "Tangents from a point to a circle are equal, so that triangle is isosceles" }, { "(180-%{a})" S_D "2=%{(180-a)/2}" G_DEG }, { "Between tangent and chord", "102", "(180-a)/2" }, { 0 },
        { "Alternate segment theorem: the angle between a tangent and a chord is equal to the angle in the alternate segment" }, { "In the alternate segment", 0, "a" }, { 0, "3", "90-a" },
        { T_TAN }, { "90-%{a}=%{90-a}" G_DEG }, { "Between radius and chord", 0, "90-a" }, { 0 },
        /* ABDE with AB and ED made longer to C */
        { T_LINE }, { "Inside, next to it", "012", "180-a" }, { T_CYC }, { "Opposite that, far corner", "032", "a" }, { "Angles in a triangle add up to 180" G_DEG " (the large one)" }, { "The other two: 180-%{a}=%{180-a}" G_DEG },
        { 0, "1", "r" }, { "%{m}+%{n}=%{m+n} parts, 1 part=%{(180-a)/(m+n)}" G_DEG }, { "Other far corner", "301", "180-a-c" }, { 0, "1", "r" }, { "Where the sides meet", "142", "c" }, { T_CYC }, { "Opposite the other far corner", "123", "a+c" }, { 0 },
        /* ABCD with the diameter AC; AD and BC made longer to E */
        { "The angle in a semicircle is 90" G_DEG }, { 0, "032", "90" }, { T_SEG }, { 0, "213", "a" }, { "Angles in a triangle add up to 180" G_DEG " (A, C and E)" }, { "180-%{a}-%{c}=%{180-a-c}" G_DEG }, { 0, "024", "180-a-c" },
        { T_LINE }, { 0, "021", "a+c" }, { T_SEG }, { 0, "031", "a+c" }, { "90-%{a+c}=%{90-a-c}" G_DEG }, { 0, "132", "90-a-c" }, { 0 },
    };
    static uint8_t const need[] = { 3, 3, 3, 4, 0, 3, 0, 5, 5 };
    static char const *const own[] = { "0o2", "012", "012", "301", 0, "012", 0, "214", "203" };      /* the angle typed */
    int q = sci_opt('Q');
    q += q == 7 && sci_opt('D');
    g_get("AMNB");
    g_let("a=A;m=M;n=N;c=B");
    int nl = ge_names('L', ct_l, 5);
    if(nl && nl != need[q]) return sci_fail("Letters", gsay(need[q] ? "%d letters here: see Notes" : "Leave them empty here", need[q]));
    for(int i = 0; i < nl; i++) if(ct_l[i] == 'O' || strchr(ct_l + i + 1, ct_l[i])) return sci_fail("Letters", ct_l[i] == 'O' ? "Leave out the centre O: see Notes" : "A letter is there twice");
    int un = g_un("mn");
    bool rat = !un;
    gv['r'] = rat;
    if(un == 1) return g_need("Both numbers of the ratio");
    if(q == 3 && rat) {
        if(!g_un("a")) return sci_fail("Too much typed", "The angle or the ratio");
        gln(T_CYC);
        g_let("a=180*m/(m+n)");
        gln("%{m}+%{n}=%{m+n} parts, 1 part=180" S_D "%{m+n}=%{180/(m+n)}" G_DEG);
        gln("%{m}" S_X "%{180/(m+n)}=%{a}" G_DEG);
        ct_ans("1st angle", "301", gv['a']);
    }
    if(g_un("a")) return g_need("Fill in the angle you know");
    double a = gv['a'];
    if(a >= (q == 0 ? 360 : q == 2 || q == 4 ? 90 : 180))
        return sci_fail("Check the angle", q == 2 || q == 4 ? "It must be less than 90" G_DEG : q == 0 ? "It must be less than 360" G_DEG : "It must be less than 180" G_DEG);
    if(q > 6) {
        if(q == 8 && (rat || g_un("c"))) return g_need("The angle at A, and where the sides meet");
        if(q == 8 && gv['a'] + gv['c'] >= 90) return sci_fail("Check the angles", "Together less than 90" G_DEG " with a diameter");
        if(rat == !g_un("c")) return sci_fail(rat ? "Too much typed" : "Not enough values", "The ratio, or the angle where they meet");
        if(!rat && gv['c'] >= 180 - a) return sci_fail("Check the angles", "They add up to 180" G_DEG " in a triangle");
        if(rat) g_let("c=(180-a)*n/(m+n)");
    }
    if(q == 8 && !nl) strcpy(ct_l, "ABCDE");
    if(q > 6) sci_check(q == 8 ? "!As ABCDE: diameter AC; AD and BC meet at E" : "!Your angle: outside the circle, between a side and the next one made longer");
    if(*ct_l && !(q == 3 && rat)) sci_check(gsay("!You typed: %s=%{a}" G_DEG, ct_name(own[q])));
    if(q == 6) sci_check("It is the angle that faces the chord");
    int i = 0;
    for(int k = q; k; i++) k -= !st[i].t && !st[i].e;
    for(; st[i].t || st[i].e; i++) {
        double e = st[i].e ? g_e(st[i].e) : 0;
        if(!st[i].t && st[i].at[1]) ct_ans("", st[i].at, e);
        else if(!st[i].t) i += e > 0 ? 0 : st[i].at[0] - '0';
        else if(!st[i].e) gln(st[i].t, *ct_l ? ct_l[0] : 'A', *ct_l ? ct_l[2] : 'B');
        else if(st[i].at) ct_ans(st[i].t, st[i].at, e);
        else g_ans(st[i].t, e, G_DEG);
    }
    return true;
}
static char const *const th_p[] = {
    "#Theorems (write them in these words)", "The angle at the centre is twice", "    the angle at the circumference", "The angle in a semicircle is 90" G_DEG, "Angles in the same segment are equal",
    "Opposite angles of a cyclic quadrilateral", "    add up to 180" G_DEG, "The angle between a tangent and", "    a radius is 90" G_DEG, "Tangents from a point to a circle are equal", "Alternate segment theorem: the angle",
    "    between a tangent and a chord is equal", "    to the angle in the alternate segment", "The perpendicular from the centre", "    to a chord bisects the chord",
    "#Parts of a circle", "Radius\tcentre to edge", "Diameter\tedge to edge through the centre", "Chord\tline from edge to edge", "Arc\tpart of the edge", "Tangent\ttouches the circle once",
    "Sector\tslice between two radii", "Segment\tcut off by a chord", 0 };

static sci_field_t const bg_f[] = {
    { 'Q', "Given", .opts = "Bearing of A to B|How far N, S, E, W|B from both A and C" },
    { 'B', "Bearing", NULL, G_ANG, SF_GE0, .when = 'Q', .on = 1 },
    { 'U', "North or south", .opts = "North|South", .when = 'Q', .on = 2 }, { 'V', "Distance", NULL, 0, SF_POS, .when = 'Q', .on = 2 },
    { 'W', "East or west", .opts = "East|West", .when = 'Q', .on = 2 }, { 'X', "Its distance", NULL, 0, SF_POS, .when = 'Q', .on = 2 },
    { 'u', "B from A is", .opts = "North|South", .when = 'Q', .on = 4 }, { 'v', "Distance A to B", NULL, 0, SF_POS, .when = 'Q', .on = 4 },
    { 'w', "B from C is", .opts = "East|West", .when = 'Q', .on = 4 }, { 'x', "Distance C to B", NULL, 0, SF_POS, .when = 'Q', .on = 4 },
};
static void g_bearing(char const *name, double b)
{
    char t[24];
    b = fmod(b + 720, 360);
    if(fabs(b - 360) < 5e-8) b = 0;
    if(ge_exact(b) || b < 1e-9) { if(fabs(b - floor(b + .5)) < 1e-9) snprintf(t, sizeof t, "%03d" G_DEG, (int)floor(b + .5)); else snprintf(t, sizeof t, "%s%s" G_DEG, b < 10 ? "00" : b < 100 ? "0" : "", gn(b)); }
    else snprintf(t, sizeof t, "%05.1f" G_DEG, b);
    sci_ans_text(name, t);
}
static bool bg_calc(void)
{
    int q = sci_opt('Q');
    if(!q) {
        g_get("B");
        if(g_un("B")) return g_need("Fill in the bearing");
        if(gv['B'] > 360) return sci_fail(G_360);
        bool up = gv['B'] < 180;
        gln("The other way is a half turn: %s180" G_DEG, up ? "add " : "take away ");
        gln(up ? "%{B}+180=%{B+180}" G_DEG : "%{B}-180=%{B-180}" G_DEG);
        g_bearing("Bearing of A from B (back)", g_e("B+180"));
        gln("The angle of the triangle at B is between this and the way on from B");
        return true;
    }
    bool two = q == 2;
    g_get(two ? "vx" : "VX");
    g_let(two ? "n=v;e=x" : "n=V;e=X");
    if(g_un("ne")) return g_need("Fill in the two distances");
    int s = sci_opt(two ? 'u' : 'U'), w = sci_opt(two ? 'w' : 'W');
    static char const *const ns[] = { "north", "south" };
    if(two) { gln("B is %s of A, so A is %s of B and of C's line", ns[s], ns[!s]); s = !s; }      /* A from C */
    g_let("x=T(e/n)");
    g_let(s ? w ? "b=180+x" : "b=180-x" : w ? "b=360-x" : "b=x");
    gln("From %s: %{n} %s and %{e} %s", two ? "C to A" : "the start", ns[s], w ? "west" : "east");
    gln("Angle with the %s line: tan x=\1%{e}\2%{n}\2", ns[s]);
    gln("x=tan" S_1 "(\1%{e}\2%{n}\2)=%{x}" G_DEG);
    gln(!s && !w ? "Clockwise from north: %{x}" G_DEG : "Clockwise from north: %s=%{b}" G_DEG, s ? (w ? "180+x" : "180-x") : "360-x");
    g_bearing(two ? "Bearing of A from C" : "Bearing", gv['b']);
    g_bearing(two ? "Bearing of C from A" : "Bearing back", g_e("b+180"));
    g_let("d=q(n^2+e^2)");
    gln("Distance=\3%{n}\4""2\2+%{e}\4""2\2\2=%{d}");
    g_a(two ? "Distance A to C" : "Distance", "d");
    return true;
}

static sci_field_t const jy_f[] = {
    { 'Q', "The 2nd line starts", NULL, 0, SF_ASK, .opts = "(choose)|at B: A to B to C|at A too: A to C" },
    { 'a', "A to B: distance", NULL, 0, SF_POS }, { 'P', "A to B: bearing", NULL, G_ANG, SF_GE0 }, { 'b', "Then to C: distance", NULL, 0, SF_POS }, { 'R', "Then to C: bearing", NULL, G_ANG, SF_GE0 },
};
static bool jy_calc(void)
{
    g_get("aPbR");
    if(g_un("aPbR")) return g_need("Both distances and bearings (north is 0)");
    if(gv['P'] > 360 || gv['R'] > 360) return sci_fail(G_360);
    bool two = sci_opt('Q') == 2;           /* two lines from A, or A to B to C */
    gv['t'] = two ? gv['P'] : g_turn("P+180");
    g_let(gv['t'] > gv['R'] ? "u=t;v=R;B=u-v" : "u=R;v=t;B=u-v");
    char const *an = two ? "Angle BAC" : "Angle ABC", *sd = two ? "BC" : "CA";
    if(!two) gln("Bearing of A from B: %{P}%c180=%{t}" G_DEG, gv['P'] < 180 ? '+' : '-');
    bool over = gv['B'] > 180;
    gln(over ? "%s=360-(%{u}-%{v})=%{360-B}" G_DEG : "%s=%{u}-%{v}=%{B}" G_DEG, an);
    if(over) g_let("B=360-B");
    if(gv['B'] < 1e-9 || gv['B'] > 180 - 1e-9) return sci_fail("A, B and C are in a line", "Add or take away the distances");
    g_let("d=a^2+b^2-2*a*b*k(B);c=q(d)");
    gln("Cosine rule: %s\4""2\2=%{a}\4""2\2+%{b}\4""2\2-2" S_X "%{a}" S_X "%{b}" S_X "cos %{B}" G_DEG "=%{d}", sd);
    gln("%s=\3%{d}\2=%{c}", sd);
    g_ad(an, "B");
    g_a(two ? "Distance B to C" : "Distance C to A", "c");
    if(two) g_let("a=0-a");                 /* from B back to A, then on to C */
    gv['z'] = atan2(g_e("a*s(P)+b*s(R)"), g_e("a*k(P)+b*k(R)")) / G_RAD;
    if(two) {
        g_bearing("Bearing of C from B", gv['z']);
        g_bearing("Bearing of B from C", g_e("z+180"));
        return true;
    }
    g_let("C=K((b^2+d-a^2)/(2*b*c))");
    gv['h'] = g_turn("R+180");
    gln("Angle BCA: cos C=\1%{b}\4""2\2+%{d}-%{a}\4""2\2\2""2" S_X "%{b}" S_X "%{c}\2, C=%{C}" G_DEG);
    gln("Bearing of B from C: %{R}%c180=%{h}" G_DEG, gv['R'] < 180 ? '+' : '-');
    double off = fabs(g_turn("h+C") - g_turn("z+540"));
    bool plus = off < 1e-4 || off > 360 - 1e-4;
    g_let(plus ? "j=h+C" : "j=h-C");
    gln("Bearing of A from C: %{h}%c%{C}=%{j}" G_DEG, plus ? '+' : '-');
    if(plus ? gv['j'] >= 360 : gv['j'] < 0) gln(plus ? "Past 360" G_DEG ": %{j}-360=%{j-360}" G_DEG : "Below 0" G_DEG ": %{j}+360=%{j+360}" G_DEG);
    gln("Angle CAB=180-%{B}-%{C}=%{180-B-C}" G_DEG);
    g_ad("Angle BCA", "C");
    g_bearing("Bearing of A from C", g_e("z+180"));
    g_bearing("Bearing of C from A", gv['z']);
    return true;
}

//--- Circles and solids ----------------------------------------------------------------------------------------

static sci_field_t const ci_f[] = {
    { 'R', "Radius", "r", 0, SF_POS }, { 'D', "Diameter", "d", 0, SF_POS }, { 'C', "Circumference", "C", 0, SF_POS }, { 'A', "Area", "A", 0, SF_POS },
};
static char const *const ci_r[] = { "D=2*R", "R=D/2", "D=C/p", "R=q(A/p)", "C=p*D", "A=p*R^2", 0 };
#define G_ONE "Fill in one: radius, diameter or another"
static ge_set_t const ci_set = { ci_f, 4, ci_r, "Fill in one of them", NULL, false, NULL };

static sci_field_t const se_f[] = {
    { 'R', "Radius", "r", 0, SF_POS }, { 'T', "Angle at the centre", "x", G_ANG, SF_POS }, { 'L', "Arc length", "l", 0, SF_POS }, { 'A', "Area of sector", "A", 0, SF_POS },
    { 'P', "Perimeter of sector", "P", 0, SF_POS }, { 'S', "Area of segment", "S", 0, SF_POS | SF_IN },
};
static char const *const se_r[] = {
    "L=T/360*2*p*R", "A=T/360*p*R^2", "T=L*360/(2*p*R)", "T=A*360/(p*R^2)", "R=L*360/(2*p*T)", "R=q(A*360/(p*T))", "L=P-2*R", "R=(P-L)/2", "R=P/(2+T/360*2*p)", "R=2*A/L|A=\1""1\2""2\2rl",
    "P=2*R+L|Two radii and the arc", "S=A-1/2*R^2*s(T)|Segment: the sector without its triangle", 0 };
static bool se_post(void) { return gv['T'] > 360 + 1e-9 ? sci_fail("Check the values", "The angle would be more than 360" G_DEG) : true; }
static ge_set_t const se_set = { se_f, 6, se_r, "Fill in two: radius, angle, arc, area", NULL, false, se_post };

/* below each solid: what the volume is for */
#define SO_Q
#define SO_N { 'w', "Volume of them all", "total", 0, SF_POS | SF_SOFT, .when = 'Z', .on = 16, .ph = "the volume needed" }
#define SO_F { 'Z', "Then", .opts = "Nothing more|Time to fill it|Mass, density|Litres" SO_Q }, \
    { 'F', "Rate", "rate", G_RATE, SF_POS, .when = 'Z', .on = 2 }, { 'G', "Time", "time", G_TIME, SF_POS, .when = 'Z', .on = 2 }, \
    { 'K', "Density", "density", 0, SF_POS, .when = 'Z', .on = 4 }, { 'M', "Mass", "mass", 0, SF_POS, .when = 'Z', .on = 4 }, \
    { 'J', "Litres", "litres", G_LIT, SF_POS, .when = 'Z', .on = 8 }, \
    { 'Y', "Volume poured in", "poured", 0, SF_POS | SF_IN, .when = 'Z', .on = 1 << 7 }, { 'X', "Percentage full", "%", 0, SF_POS | SF_IN, .when = 'Z', .on = 1 << 7 }, \
    { 'n', "How many of them", "n", 0, SF_POS | SF_SOFT, .ph = "(1)" }
#define SO_R "Z1:G!:F!:Y=F*G", "Z1:G!:F!:X=100*Y/V", "Z1:G?:G=V/F|Time=volume" "\xb9" "rate", "Z1:F?:F=V/G|Rate=volume" "\xb9" "time", "Z1:V=F*G|Volume=rate" S_X "time", \
    "Z2:M=K*V|Mass=density" S_X "volume", "Z2:K=M/V|Density=mass" "\xb9" "volume", "Z2:V=M/K|Volume=mass" "\xb9" "density", "Z3:V=J"
static bool so_post(void)
{
    if(gt['F'] && gt['G'] && gv['V'] == gv['F'] * gv['G']) gv['X'] = gv['Y'] = NAN;       /* the volume came from them */
    bool v = !g_un("V");
    if(gt['w'] && v) {
        g_let("k=w/V");
        gv['u'] = ceil(gv['k'] - 1e-9);
        gln("How many=volume needed" S_D "volume=%s" S_D "%s=%{k}", ge_text('w'), ge_text('V'));
        gln("To hold it all: round up to %{u}");
        g_a("Needed to hold it all", "u");
        g_ans("Filled right up", floor(gv['k'] + 1e-9), "");
    }
    gv['j'] = ge_k(ge_field('J'));
    if(sci_opt('Z') == 3 && v && !ge_let) {
        g_let("J=V");
        gln("litres=%{V}" S_D "%{j}=%{V/j}");
    }
    if(!isnan(gv['F'])) sci_check(*sci_unit('F') == 'l' ? "!Lengths as in %s. 1 litre=1000 cm" S3 "=0.001 m" S3 : "!The rate counts the volume's units. In litres? Choose litres per min", sci_unit('F'));
    if(gv['X'] > 100) sci_check("!Over 100%%: it is full before that, the rest runs over");
    if(!gt['G'] && gv['G'] >= 60) gln("  =%{G/60} minutes");
    if(gt['n'] && v) {                      /* 4 tanks */
        gv['n'] = sci_v('n');
        gln("%{n} of them: %{n}" S_X "%s=%{n*V}%s", ge_text('V'), ge_pow_of('V', 1, false));
        bool j = g_un("J");
        if(!ge_let) g_a(j ? "Volume of all" : "Litres in all", j ? "n*V" : "n*V/j");
        if(sci_opt('Z') == 1) sci_check("!Time and rate: for one of them");
        gv['n'] = 1;
    }
    return true;
}

#undef SO_Q
#define SO_Q "|How many needed"
static sci_field_t const cy_f[] = {
    { 'R', "Radius", "r", 0, SF_POS }, { 'D', "Diameter", "d", 0, SF_POS }, { 'H', "Height or length", "h", 0, SF_POS }, { 'V', "Volume", "V", 0, SF_POS },
    { 'C', "Curved surface area", "C", 0, SF_POS }, { 'T', "Total surface area", "S", 0, SF_POS }, SO_F, SO_N };
static char const *const cy_r[] = { "D=2*R", "R=D/2", "V=p*R^2*H", "H=V/(p*R^2)", "R=q(V/(p*H))", "H=C/(2*p*R)", "R=C/(2*p*H)", "R=2*V/C", "C=2*p*R*H", "C=T-2*p*R^2", "R=q((T-C)/(2*p))", "R=(q(p*p*H^2+2*p*T)-p*H)/(2*p)|Quadratic: 2" G_PI "r\4""2\2+2" G_PI "hr=S",
    "T=C+2*p*R^2|Curved surface and two circles", SO_R, 0 };
static ge_set_t const cy_set = { cy_f, 16, cy_r, "Radius and height, or one and the volume", NULL, false, so_post };
#undef SO_Q
#define SO_Q

static sci_field_t const co_f[] = {
    { 'R', "Radius", "r", 0, SF_POS }, { 'D', "Diameter", "d", 0, SF_POS }, { 'H', "Vertical height", "h", 0, SF_POS }, { 'L', "Slant height", "l", 0, SF_POS }, { 'V', "Volume", "V", 0, SF_POS },
    { 'C', "Curved surface area", "C", 0, SF_POS }, { 'T', "Total surface area", "S", 0, SF_POS }, SO_F };
static char const *const co_r[] = { "D=2*R", "R=D/2", "L=q(R^2+H^2)|Pythagoras", "H=q(L^2-R^2)|Pythagoras", "R=q(L^2-H^2)|Pythagoras", "V=1/3*p*R^2*H", "H=3*V/(p*R^2)", "R=q(3*V/(p*H))", "L=C/(p*R)", "R=C/(p*L)", "C=p*R*L",
    "C=T-p*R^2", "R=q((T-C)/p)", "T=C+p*R^2|Curved surface and one circle", SO_R, 0 };
static ge_set_t const co_set = { co_f, 16, co_r, "Two of: radius, height, slant height, volume", "The slant height is the longest", false, so_post };

static sci_field_t const sp_f[] = {
    { 'Q', "Solid", .opts = "Sphere|Hemisphere" }, { 'R', "Radius", "r", 0, SF_POS }, { 'D', "Diameter", "d", 0, SF_POS }, { 'V', "Volume", "V", 0, SF_POS },
    { 'C', "Curved surface area", "C", 0, SF_POS, .when = 'Q', .on = 2 }, { 'T', "Total surface area", "S", 0, SF_POS }, SO_F };
static char const *const sp_r[] = { "D=2*R", "R=D/2", "Q0:R=c(3*V/(4*p))", "Q1:R=c(3*V/(2*p))", "Q0:R=q(T/(4*p))", "Q1:R=q(C/(2*p))", "Q1:R=q(T/(3*p))", "Q0:V=4/3*p*R^3", "Q1:V=2/3*p*R^3|Half of a sphere", "Q0:T=4*p*R^2", "Q1:C=2*p*R^2|Half of 4" G_PI "r\4""2\2",
    "Q1:T=C+p*R^2|Curved surface and the flat circle", SO_R, 0 };
static ge_set_t const sp_set = { sp_f, 15, sp_r, "Fill in one: radius, volume or area", NULL, false, so_post };

#undef SO_Q
#define SO_Q "|How many needed"
static sci_field_t const pr_f[] = {
    { 'Q', "End (cross section)", .opts = "Rectangle: cuboid|Triangle|Trapezium|Area known|Square: cube|Regular polygon" },
    { 's', "Its number of sides", "n", 0, SF_POS | SF_WHOLE | SF_EXACT, .when = 'Q', .on = 32 }, { 'A', "Width, base or side", "a", 0, SF_POS, .when = 'Q', .on = 55 }, { 'B', "Its parallel side", "b", 0, SF_POS, .when = 'Q', .on = 4 }, { 'H', "Height of the end", "h", 0, SF_POS, .when = 'Q', .on = 7 },
    { 'E', "Area of the end", "E", 0, SF_POS }, { 'P', "Perimeter of the end", "P", 0, SF_POS | SF_SOFT, .when = 'Q', .on = 46, .ph = "for the surface" }, { 'L', "Length of the prism", "l", 0, SF_POS, .when = 'Q', .on = 47 }, { 'V', "Volume", "V", 0, SF_POS }, { 'T', "Total surface area", "S", 0, SF_POS }, SO_F, SO_N,
    { 'U', "All edges together", "edges", 0, SF_POS | SF_IN, .when = 'Q', .on = 17 } };
#define PR_Q "The other two edges: their sum and product are known, a quadratic"
static char const *const pr_r[] = { "Q0:E=A*H", "Q1:E=1/2*A*H", "Q2:E=1/2*(A+B)*H", "Q4:A=q(E)|Each face is a square", "Q4:A=c(V)", "Q4:A=q(T/6)|6 equal faces", "Q4:A=U/12|12 equal edges", "Q4:E=A^2", "Q4:V=A^3", "Q4:T=6*A^2|6 equal faces", "Q4:U=12*A|12 equal edges",
    "Q5:P=s*A|Equal sides", "Q5:E=s*A^2/(4*t(180/s))|Regular polygon: n triangles, each \1""1\2""2\2a" S_X "height", "T=2*E+P*L|Two ends, and perimeter of the end" S_X "length", "L=(T-2*E)/P|Two ends, and perimeter of the end" S_X "length",
    "Qe:V=E*L|Volume of a prism=area of the end" S_X "length", "Q1:P=(T-2*E)/L", "Q2:P=(T-2*E)/L", "Q3:P=(T-2*E)/L", "Q0:L=(T/2-E)/(A+H)", "Qe:L=V/E", "Qe:E=V/L", "Q0:A=E/H", "Q0:H=E/A", "Q1:A=2*E/H", "Q1:H=2*E/A", "Q2:H=2*E/(A+B)",
    "Q2:A=2*E/H-B", "Q2:B=2*E/H-A", "Q0:H=(T/2-A*L)/(A+L)", "Q0:A=(T/2-H*L)/(H+L)", "Q0:T=2*(A*H+A*L+H*L)|6 faces, 3 pairs",
    "Q0:L=U/4-A-H|4 edges of each length", "Q0:H=U/4-A-L|4 edges of each length", "Q0:A=U/4-H-L|4 edges of each length", "Q0:U=4*(A+H+L)|4 edges of each length", "Q0:A?:H?:A=(T/(2*L)-V/L^2+q((T/(2*L)-V/L^2)^2-4*V/L))/2|" PR_Q, "Q0:L?:H?:L=(T/(2*A)-V/A^2+q((T/(2*A)-V/A^2)^2-4*V/A))/2|" PR_Q, "Q0:L?:A?:L=(T/(2*H)-V/H^2+q((T/(2*H)-V/H^2)^2-4*V/H))/2|" PR_Q, SO_R, 0 };
static ge_set_t const pr_set = { pr_f, 21, pr_r, "The end's sides (or its area) and the length", NULL, false, so_post };
#undef SO_Q
#define SO_Q

static sci_field_t const py_f[] = {
    { 'Q', "Base", .opts = "Square|Rectangle|Area known" }, { 'A', "Side of base", "a", 0, SF_POS, .when = 'Q', .on = 3 }, { 'B', "Other side", "b", 0, SF_POS, .when = 'Q', .on = 2 },
    { 'E', "Area of base", "B", 0, SF_POS }, { 'H', "Vertical height", "h", 0, SF_POS }, { 'V', "Volume", "V", 0, SF_POS },
    { 'L', "Height of a side face", "l", 0, SF_POS, .when = 'Q', .on = 1 }, { 'T', "Total surface area", "S", 0, SF_POS, .when = 'Q', .on = 1 }, SO_F };
static char const *const py_r[] = { "Q0:E=A^2", "Q1:E=A*B", "V=1/3*E*H|Volume of a pyramid=\1""1\2""3\2" S_X "area of base" S_X "height", "H=3*V/E", "E=3*V/H", "Q0:A=q(E)", "Q1:A=E/B", "Q1:B=E/A",
    "Q0:H=q(L^2-(A/2)^2)|Pythagoras, half the base", "Q0:L=(T-E)/(2*A)", "Q0:L=q(H^2+(A/2)^2)|Pythagoras, half the base", "Q0:T=E+2*A*L|The base and 4 triangles, each \1""1\2""2\2al", SO_R, 0 };
static ge_set_t const py_set = { py_f, 17, py_r, "The base and the height, or the volume", NULL, false, so_post };

/* a cone or a pyramid with its top cut off: the small one is similar to the large one */
static sci_field_t const fr_f[] = {
    { 'Q', "Cut from a", .opts = "Cone|Pyramid, square base" }, { 'R', "Large radius (base)", "R", 0, SF_POS, .when = 'Q', .on = 1 }, { 'r', "Small radius (top)", "r", 0, SF_POS, .when = 'Q', .on = 1 },
    { 'A', "Large side (base)", "a", 0, SF_POS, .when = 'Q', .on = 2 }, { 'B', "Small side (top)", "b", 0, SF_POS, .when = 'Q', .on = 2 }, { 'H', "Height, large solid", "H", 0, SF_POS }, { 'h', "Height, small solid", "h", 0, SF_POS },
    { 'g', "Height of frustum", "g", 0, SF_POS }, { 'L', "Slant, large cone", "L", 0, SF_POS, .when = 'Q', .on = 1 }, { 'l', "Slant, small cone", "l", 0, SF_POS, .when = 'Q', .on = 1 },
    { 'V', "Volume of frustum", "V", 0, SF_POS | SF_IN }, { 'C', "Curved surface area", "C", 0, SF_POS | SF_IN, .when = 'Q', .on = 1 }, { 'T', "Total surface area", "S", 0, SF_POS | SF_IN, .when = 'Q', .on = 1 },
    { 'x', "Hemisphere cut out: r", "x", 0, SF_POS | SF_SOFT, .when = 'Q', .on = 1, .ph = "radius (empty: none)" }, { 'W', "Volume left", "left", 0, SF_POS | SF_IN, .when = 'Q', .on = 1 } };
#define SIM_C "Similar solids: the lengths are in the same ratio"
static char const *const fr_r[] = { "h=H-g", "H=h+g", "r=l/L*R|" SIM_C, "r=h/H*R|" SIM_C, "R=r*L/l|" SIM_C, "R=r*H/h|" SIM_C, "h=r*g/(R-r)|" SIM_C, "l=r/R*L|" SIM_C, "L=l*R/r|" SIM_C, "h=r/R*H|" SIM_C, "H=h*R/r|" SIM_C,
    "g=H-h", "L=q(R^2+H^2)|Pythagoras", "H=q(L^2-R^2)|Pythagoras", "h=B/A*H|" SIM_C, "H=h*A/B|" SIM_C, "h=B*g/(A-B)|" SIM_C, "A=B*H/h|" SIM_C, "B=h/H*A|" SIM_C, "V=1/3*p*R^2*H-1/3*p*r^2*h|Large cone-small cone", "V=1/3*A^2*H-1/3*B^2*h|Large pyramid-small pyramid", "C=p*R*L-p*r*l|Large cone-small cone", "x?:W?:T=C+p*R^2+p*r^2|Curved surface and two circles", "T=C+p*R^2+p*r^2+p*x^2|With the hollow: +2" G_PI "x\4""2\2-" G_PI "x\4""2\2", "W=V-2/3*p*x^3|Frustum-hemisphere", "x=c(3*(V-W)/(2*p))|Volume cut out=\1""2\2""3\2" G_PI "x\4""3\2", 0 };
static bool fr_post(void)
{
    double x = isnan(gv['x']) ? 0 : gv['x'], R = gv['R'], H = gv['H'];
    if(x > (H - gv['h']) * 1.005 || (x > gv['r'] * 1.005 && x > R * H / hypot(R, H) * 1.005)) return ge_bad();
    if(gv['r'] >= R || gv['B'] >= gv['A'] || gv['h'] >= H || gv['l'] >= gv['L']) return sci_fail("Check the values", "The small one must be smaller");
    if(ge_let) return true;
    for(int k = 0; k < 3; k++) {                /* (of the other solid: nothing known) */
        g_let(!k ? "u=1/3*A^2*H;v=1/3*B^2*h" : k > 1 ? "u=p*R*L;v=p*r*l" : "u=1/3*p*R^2*H;v=1/3*p*r^2*h");
        if(!g_un("uv")) gln(!k ? "Volumes: %f{u}-%f{v}=%{u-v}" : k > 1 ? "Curved surfaces: %{u}-%{v}=%{u-v}" : "Volumes: %{u}-%{v}=%{u-v}");
    }
    return true;
}
static ge_set_t const fr_set = { fr_f, 15, fr_r, "A base, and heights or slants of both cones", "The slant height is the longest", false, fr_post };

/* two solids on the same circle */
static sci_field_t const jo_f[] = {
    { 'Q', "Solids", .opts = "Cone, hemisphere|Cylinder, hemisphere|Cylinder, cone" }, { 'R', "Radius", "r", 0, SF_POS }, { 'D', "Diameter", "d", 0, SF_POS },
    { 'H', "Height of the cone", "h", 0, SF_POS, .when = 'Q', .on = 5 }, { 'K', "Height of the cylinder", "k", 0, SF_POS, .when = 'Q', .on = 6 }, { 'Y', "Total height", "y", 0, SF_POS },
    { 'V', "Total volume", "V", 0, SF_POS }, { 'T', "Total surface area", "S", 0, SF_POS | SF_IN }, { 'a', "Hemisphere", "V\xe5\xd1", 0, SF_POS | SF_HIDE }, { 'b', "Cone", "V\xe5\xd2", 0, SF_POS | SF_HIDE },
    { 'c', "Cylinder", "V\xe5\xd3", 0, SF_POS | SF_HIDE }, { 'L', "Slant height", "l", 0, SF_POS | SF_HIDE } };
static char const *const jo_r[] = { "D=2*R", "R=D/2",
    "Q0:H=Y-R|Total height=cone+radius", "Q1:K=Y-R|Total height=cylinder+radius", "Q2:H=Y-K", "Q2:K=Y-H",
    "Q0:a=2/3*p*R^3|Hemisphere: half of \1""4\2""3\2" G_PI "r\4""3\2", "Q1:a=2/3*p*R^3|Hemisphere: half of \1""4\2""3\2" G_PI "r\4""3\2",
    "Q0:b=1/3*p*R^2*H", "Q2:b=1/3*p*R^2*H", "Q1:c=p*R^2*K", "Q2:c=p*R^2*K",
    "Q0:V=a+b", "Q1:V=a+c", "Q2:V=b+c", "Q0:b=V-a|Cone=total-hemisphere", "Q1:c=V-a|Cylinder=total-hemisphere", "Q2:c=V-b|Cylinder=total-cone", "Q2:b=V-c|Cone=total-cylinder",
    "Q0:H=3*b/(p*R^2)", "Q2:H=3*b/(p*R^2)", "Q1:K=c/(p*R^2)", "Q2:K=c/(p*R^2)", "Q0:Y=H+R|Total height=cone+radius", "Q1:Y=K+R|Total height=cylinder+radius", "Q2:Y=H+K",
    "Q0:L=q(R^2+H^2)|Slant height: Pythagoras", "Q2:L=q(R^2+H^2)|Slant height: Pythagoras", "Q0:T=2*p*R^2+p*R*L|Curved surfaces only", "Q1:T=2*p*R^2+2*p*R*K+p*R^2|Curved surfaces and one circle", "Q2:T=p*R*L+2*p*R*K+p*R^2|Curved surfaces and one circle", 0 };
static ge_set_t const jo_set = { jo_f, 12, jo_r, "The radius, and heights or the total volume", "The parts would be too big", false, NULL };

/* the edges are 3 : 4 : 5 : 12 and the volume is known */
static sci_field_t const er_f[] = {
    { 'Q', "Solid", .opts = "Cuboid|Triangular prism|Small boxes in a box" }, { 'A', "Ratio: edge a", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 3 }, { 'B', "Edge b", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 3 },
    { 'C', "Edge c, longest side", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 2 }, { 'L', "Length", NULL, 0, SF_POS | SF_EXACT, .when = 'Q', .on = 3 },
    { 'V', "Volume", NULL, 0, SF_POS, .when = 'Q', .on = 3 }, { 'S', "Surface area", NULL, 0, SF_POS, .when = 'Q', .on = 3 }, { 'T', "All edges together", NULL, 0, SF_POS, .when = 'Q', .on = 3 },
    { 'X', "Large box: its edges", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(60, 40, 30)", .when = 'Q', .on = 4 }, { 'Y', "Small box: its edges", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(10, 8, 5)", .when = 'Q', .on = 4 } };
/* how many small boxes go in, each the same way round: by the edges, not the volumes */
static bool er_fit(void)
{
    double e[2][3], most = 0;
    int w = 0;
    #define ER_WAY(k, i) (((k) < 3 ? (k) + (i) : (k) - (i)) % 3)
    if(!al_start()) return false;
    for(int b = 0; b < 2; b++) {
        cx v[4];
        int n = al_list("XY"[b], "The edges", v, NULL, 4);
        if(al_bad) return false;
        if(n != 3 && n != 1) return g_need("Length, width and height, with commas");
        for(int i = 0; i < 3; i++) if(!((e[b][i] = al_val(v[n == 1 ? 0 : i])) > 0)) return sci_fail("Check the edges", "Numbers more than 0");
    }
    for(int k = 0; k < 6; k++) {
        double t = 1;
        for(int i = 0; i < 3; i++) t *= floor(e[0][i] / e[1][ER_WAY(k, i)] + 1e-9);
        if(t > most) { most = t; w = k; }
    }
    if(!most) return sci_fail("It does not go in", "An edge of the small box is too long");
    for(int i = 0; i < 3; i++) {
        gv['e'] = e[0][i]; gv['d'] = e[1][ER_WAY(w, i)];
        gv['f'] = floor(g_e("e/d") + 1e-9);
        gln("%{e}" S_D "%{d}=%{e/d}, so %{f} whole boxes");
    }
    gv['m'] = most;
    gln("Multiply the three: %{m}");
    sci_check("All turned the same way, so that the most fit");
    g_a("Boxes that fit", "m");
    return true;
}
static bool er_calc(void)
{
    int q = sci_opt('Q');
    bool tri = q == 1;
    if(q == 2) return er_fit();
    g_get("ABCL");
    if(!tri && g_un("ABL") == 3 && sci_has('T')) {      /* only the total: any three lengths with that sum */
        gv['T'] = sci_v('T');
        g_let("s=T/4");
        double s = gv['s'];
        int x = 0, y = 0, z = 0, m = 0, S = s < 1000 && s == floor(s) ? (int)s : 0;
        gln("4 edges of each length: a+b+length=%{T}" S_D "4=%{s}");
        g_a("a+b+length", "s");
        for(int i = 1; i < S / 3; i++) { int j = (S - i - 1) / 2, k = S - i - j; if(j > i && i * j * k > m) { m = i * j * k; x = i; y = j; z = k; } }
        if(m) {
            gln("Any three with that total will do. Different whole numbers, volume as great as can be: %d" S_X "%d" S_X "%d=%d", x, y, z, m);
            sci_ans_text("Edges could be", gsay("%d, %d, %d", x, y, z));
            g_ans("Their volume", m, "");
            if(sci_has('V')) { gv['V'] = sci_v('V'); sci_check(gsay(m > gv['V'] ? "Volume: more than %{V}" : "Volume: not more than %{V}")); }
        }
        return true;
    }
    if(g_un("ABL") || (tri && g_un("C"))) return g_need("Fill in every number of the ratio");
    if(tri && !G_NEAR(g_e("A^2+B^2"), g_e("C^2"), 1e-6)) return sci_fail("The end is not right-angled", "a\xe5\xc2+b\xe5\xc2 is not c\xe5\xc2: c is the longest");
    int got = 0;                                    /* the first of them that is given */
    for(char const *l = "VST"; *l && !got; l++) if(sci_has(*l)) { got = *l; gv[got] = sci_v(got); }
    if(!got) return g_need("The volume, surface area or total of the edges");
    g_let(tri ? "v=A*B*L/2;s=A*B+(A+B+C)*L;t=2*(A+B+C)+3*L" : "v=A*B*L;s=2*(A*B+A*L+B*L);t=4*(A+B+L)");
    gln("Edges %{A}k, %{B}k, %s%{L}k", tri ? gsay("%{C}k, ") : "");
    if(got == 'V') {
        g_let("k=c(V/v)");
        gln("Volume=%s%{A}k" S_X "%{B}k" S_X "%{L}k=%{v}k\4""3\2", tri ? "\1""1\2""2\2" S_X : "");
        gln("%{v}k\4""3\2=%{V}, k\4""3\2=%{V/v}, k=%{k}");
    }
    else if(got == 'S') { g_let("k=q(S/s)"); gln("Surface area=%{s}k\4""2\2=%{S}, k\4""2\2=%{S/s}, k=%{k}"); }
    else { g_let("k=T/t"); gln("All edges=%{t}k=%{T}, k=%{k}"); }
    g_a("k (one part)", "k");
    g_a("Edge a", "A*k");
    g_a("Edge b", "B*k");
    if(tri) g_a("Edge c", "C*k");
    g_a("Length", "L*k");
    gln(tri ? "All edges=2" S_X "(%{A*k}+%{B*k}+%{C*k})+3" S_X "%{L*k}=%{t*k}" : "All edges=4" S_X "(%{A*k}+%{B*k}+%{L*k})=%{t*k}");
    if(got != 'T') g_a("All edges together", "t*k");
    if(got != 'V') g_a("Volume", "v*k*k*k");
    if(got != 'S') g_a("Surface area", "s*k*k");
    return true;
}
static char const *const pe_p[] = {
    "Plan\twhat you see from above", "Front elevation\tfrom the front", "Side elevation\tfrom the side", "Every edge you can see is a line", "An edge hidden behind\tdashed line", "A slope seen from the side: a rectangle", "    as high as the solid, not as the slope",
    "#Solid\tplan; elevation", "Cuboid\trectangle; rectangle", "Cylinder\tcircle; rectangle", "Cone\tcircle with a dot; triangle", "Sphere\tcircle; circle", "Hemisphere\tcircle; half circle", "Pyramid\tsquare, diagonals; triangle", "Triangular prism\trectangle(s); triangle",
    "#Widths", "Front elevation\twidth " S_X " height", "Side elevation\tdepth " S_X " height", "Plan\twidth " S_X " depth", "Depth of a cuboid\tvolume \xb9 front area",
    "#Cubes from two elevations", "Most\tfill each place both views allow", "Fewest\tif cubes must share a face, an L:", "    front area + side area - shared tower", "    fewer if cubes may touch at an edge only", 0 };

static char const *const fl_p[] = {
    "#Water in at a steady rate", "Narrow part\theight goes up fast: steep", "Wide part\theight goes up slowly", "Straight up (cylinder)\tstraight line",
    "#Curve of height against time", "Gets steeper\tnarrower towards the top", "Gets less steep\twider towards the top", "Steepest halfway\tnarrow in the middle", "Least steep halfway\twide in the middle",
    "Two straight lines\tsteeper: narrower",
    "Why\teach second brings the same volume", 0 };
static char const *const lo_p[] = {
    "#A locus: all the points that fit", "A set distance from P\tcircle, centre P", "Less than 7 cm from P\tinside that circle", "Equidistant from P and Q (as far)", "    the perpendicular bisector of PQ", "Closer to Q than to P\tQ's side of it",
    "As far from two lines\tangle bisector", "Set distance from a line\tparallel lines", "    round its ends: half circles", "Two rules at once: shade where both fit", "Use the scale first: 14 km at 2 km", "    to 1 cm is 7 cm",
    "#Circle", "Point on P, as wide as the distance", "Why: they keep that distance from P",
    "#Perpendicular bisector of PQ", "1 Compasses wider than half of PQ", "2 Point on P: an arc above, an arc below", "3 Same width, point on Q: cross both arcs", "4 Ruler: a line through the two crossings", "Why: a crossing is as far from P", "    as it is from Q",
    "#Angle bisector", "1 Point on the corner: cut both lines", "2 Same width from each cut: two arcs", "3 A line from the corner to where they meet", "Why: it is as far from both lines",
    "#Perpendicular from a point", "1 Point on it: cut the line twice", "2 Bisect between the two cuts",
    "#Angle of 60" G_DEG, "From both ends: arcs as wide as the line",
    "Leave every arc on the paper: marks", 0 };

//--- Shapes, scales -----------------------------------------------------------------------------------------------

static sci_field_t const sa_f[] = {
    { 'Q', "Shape", .opts = "Rectangle|Triangle|Parallelogram|Trapezium" }, { 'A', "Base or length", "a", 0, SF_POS }, { 'B', "Its parallel side", "b", 0, SF_POS, .when = 'Q', .on = 8 },
    { 'H', "Height or width", "h", 0, SF_POS }, { 'R', "Area", "A", 0, SF_POS }, { 'P', "Perimeter", "P", 0, SF_POS, .when = 'Q', .on = 1 } };
static char const *const sa_r[] = { "Q0:R=A*H", "Q1:R=1/2*A*H", "Q2:R=A*H", "Q3:R=1/2*(A+B)*H", "Q0:A=R/H", "Q0:H=R/A", "Q2:A=R/H", "Q2:H=R/A", "Q1:A=2*R/H", "Q1:H=2*R/A", "Q3:H=2*R/(A+B)", "Q3:A=2*R/H-B", "Q3:B=2*R/H-A",
    "Q0:H=P/2-A", "Q0:A=P/2-H", "Q0:P=2*(A+H)", 0 };
static ge_set_t const sa_set = { sa_f, 6, sa_r, "All but one of the lengths and the area", "A side would be 0 or less", false, NULL };

/* shapes joined: their areas added, or what of their edges is outside */
#define JS_S "Rectangle|Triangle|Trapezium|Circle: radius|Semicircle: radius|Quarter circle: radius|Sector: radius, angle|Straight sides"
#define JS_F(k, n, s, l, z) { k, n " shape", .opts = z JS_S }, F_ALG(l, "Its lengths" s, "(with commas)")
static sci_field_t const js_f[] = {
    { 'Q', "Find", .opts = "Area|Perimeter" }, JS_F('A', "1st", "", 'P', ""), JS_F('B', "2nd", " ", 'R', "(none)|"), JS_F('C', "3rd", "  ", 'S', "(none)|"), JS_F('D', "4th", "   ", 'T', "(none)|"),
    { 'K', "The last one is", .opts = "Added|Cut out", .when = 'Q', .on = 1 },
    { 'J', "Joined along", NULL, NULL, SF_ALG | SF_EXACT, .ph = "(the shared side)", .when = 'Q', .on = 2 },
    { 'I', "Parts of a circle", .opts = "All round them|Arc only", .when = 'Q', .on = 2 },
    F_ALG('V', "Total, if given", "(then x is found)"),
    { 'G', "One bag, tin covers", NULL, 0, SF_POS | SF_SOFT, .ph = "(empty: none)" }, { 'E', "Price of one", NULL, 0, SF_POS | SF_SOFT, .ph = "(empty: none)" },
};
static bool js_calc(void)
{
    static char const *const nm[] = { "rectangle", "triangle", "trapezium", "circle", "semicircle", "quarter circle", "sector", "straight sides" };
    static uint8_t const part[] = { 1, 2, 4 };
    if(!al_start()) return false;
    int per = sci_opt('Q'), nl = 0, flat = 0, str = 0, part_n = 0, full = 0, n = 0, s = -1, l1[6], ne = 0, own[16];
    bool only = per && sci_opt('I');
    cx ed[16], rad = 0;                     /* the straight edges, and whose they are */
    char const *w1 = per ? "Perimeter" : "Area";
    cx len[12], v[9], tot = ci(0), one = 0, val = al_in('V', "Total, if given");
    char const *t[9];
    char sum[210] = "", say[40];
    if(al_bad) return false;
    #define JS_PUT(...) snprintf(sum + strlen(sum), sizeof sum - strlen(sum), __VA_ARGS__)
    for(int i = 0; i < 4; i++) {
        int k = sci_opt("ABCD"[i]) - (i > 0);
        if(k < 0) continue;
        cx r = 0;
        bool arc = k > 2 && k < 7;
        if(!per && k == 7) return sci_fail("Not for this shape", "Straight sides are for a perimeter");
        int m = al_list("PRST"[i], "Its lengths", v, t, 9);
        if(al_bad) return false;
        flat += k < 3; str += k == 7; full += k == 3; part_n += k > 3 && k < 7;
        snprintf(say, sizeof say, "%s, %s", per && arc ? "Arc" : w1, nm[k]);
        if(k < 3) {
            if(per && k && m != k + 2) return sci_fail("Lengths missing", k == 1 ? "A perimeter: all 3 sides" : "A perimeter: all 4 sides");
            if(!(r = al_shape(per ? k ? 4 : 3 : k, "PRST"[i], len, &nl, say))) return false;
            if(per && k == 1 && !(al_lets(r, l1)) && !(al_val(r) > 2 * fmax(al_val(v[0]), fmax(al_val(v[1]), al_val(v[2]))))) return sci_fail("Check the sides", "No triangle has them");
            for(int e = 0; e < m && ne < 16; e++) { ed[ne] = v[e]; own[ne++] = n; }
        }
        else if(arc ? m != 1 + (k == 6) : !m) return sci_fail("Lengths missing", k == 6 ? "The radius, then the angle" : arc ? "Only the radius: half the diameter" : "Every outside side, with commas");
        else if(!arc) { r = cas_expand(c_sum(v, m)); al_ln("%s: %t", say, r); }
        else {
            cx a = k == 6 ? v[1] : ci(1), b = ci(k == 6 ? 360 : part[k - 3]), two = c_mul(ci(2), v[0]);
            if(k == 6 && !(al_val(a) > 0 && al_val(a) < 360)) return sci_fail("Check the angle", "The radius first, then an angle under 360" G_DEG);
            if(nl < 12) len[nl++] = v[0];
            if(k < 5) rad = v[0];
            r = c_mul(c_div(a, b), c_mul(c_sym(S_PI), per ? two : c_powi(v[0], 2)));
            al_ln(per ? "%s: %s2" S_X G_PI S_X "%b=%t" : "%s: %s" G_PI S_X "%b\4""2\2=%t", say, k == 3 ? "" : al_say("%s" S_X, al_fr(a, b)), v[0], r);
            if(per && !only && k > 3) {
                r = c_add(r, two);
                al_ln("All round: and 2 radii, 2" S_X "%b: %t", v[0], r);
                ed[ne] = k == 4 ? two : v[0]; own[ne++] = n;
            }
        }
        bool num = !al_lets(r, l1), less = sci_opt('K') && i && (i == 3 || !sci_opt("ABCD"[i + 1]));
        if(num && arc) sci_line("  =%s", gn(al_val(r)));
        char const *rt = num ? gn(al_val(r)) : tx(r);
        JS_PUT("%s%s", less ? "-" : n ? "+" : "", less || (n && *rt == '-') ? al_br(rt) : rt);
        if(!n++) one = r;
        tot = less ? c_sub(tot, r) : c_add(tot, r);
    }
    int nj = per ? al_list('J', "Joined along", v, t, 9) : 0;
    if(al_bad) return false;
    if(flat && (only || str)) return sci_fail("Only outside sides count", "For the other shapes too: Straight sides");
    if(str && part_n && !only) return sci_fail("Straight sides, and a curve", "Pick Arc only: its straight edges are not outside");
    int shared = per && !only && !str && n > 1 ? n - 1 : 0;
    if(full && shared) return sci_fail("Not for this shape", "A circle has no straight side to share");
    if(nj != shared) return sci_fail("Joined along", "One shared side for each shape after the 1st");
    if(rad && n > 1) for(int i = 0; i < ne; i++) if(al_zero(c_sub(ed[i], rad))) { sci_check("!%s is taken as the radius. If it is the diameter, type half of it", tx(rad)); break; }
    for(int i = 0; i < nj; i++) { JS_PUT("-2" S_X "%s", al_br(tx(v[i]))); tot = c_sub(tot, c_mul(ci(2), v[i])); }
    if(nj) sci_line("A shared side is inside: take it from both shapes");
    tot = cas_expand(tot);
    bool letter = al_lets(tot, l1);
    if(n > 1) sci_line("Total: %s=%s", sum, letter ? tx(tot) : gn(al_val(tot)));
    if(val) {
        if((s = al_one(c_rel(R_EQ, tot, val))) < 0) return false;
        al_ln("%t=%t", tot, val);
        if(!al_finish(tot, val, s, len, nl, false)) return false;
        if(al_nr != 1) return !nj;
        snprintf(say, sizeof say, "%s, 1st shape", w1);
        if(n > 1) al_ans(say, cas_simplify(cas_subst(one, s, al_r[0])));
    }
    else if(letter) al_text(w1, tx(tot));
    /* a shared side is no longer than the shapes that share it */
    double x = val ? al_val(al_r[0]) : 0;
    for(int i = 0; i < nj && (val || !letter); i++) {
        double j = al_at(v[i], s, x);
        bool a = false, b = false;
        for(int r = 0; r < ne; r++) if(al_at(ed[r], s, x) >= j * (1 - 1e-9)) { a |= own[r] <= i; b |= own[r] == i + 1; }
        if(!(j > 0) || !a || !b) return sci_fail("Joined along", "It is longer than a side of the shapes");
    }
    if(letter) return true;
    g_get("G");
    gv['T'] = al_val(tot);
    if(!(gv['T'] > 0)) return sci_fail("Check the lengths", "Nothing would be left");
    g_a(w1, "T");
    if(!c_free_of(tot, S_PI)) al_text(al_say("%s exactly", w1), txj(tot));
    if(g_un("G")) return true;
    gv['k'] = ceil(g_e("T/G") - 1e-9);
    gln("%{T}" S_D "%{G}=%{T/G}, round up: %{k}");
    g_a("How many to buy", "k");
    gv['E'] = sci_v('E');
    if(!g_un("E")) { gln("Cost=%{k}" S_X "%{E}=%{k*E}"); sci_ans("Total cost", g_e("k*E"), "", -2); }
    return true;
}

static char const *const si_n[] = { "A length", "Another length", "Area", "Volume", "Mass", "Price by volume", "Price by area" };
static sci_grid_t const si_g = { 7, 3, { "Shape A", "Shape B", "Shape C" }, "nnn", si_n, NULL };
/* 12 : 15 : 5, each to the power pw (a ratio of lengths gives those of areas and volumes) */
static void ge_ints(double const *v, int n, int pw, char *o, int size)
{
    long p, q, l = 1;
    bool ok = true;
    double w[3];
    for(int k = pw; k >= 1; k--) {                  /* from the lengths; else, for a root that goes on, from the powers */
        l = 1;
        ok = true;
        for(int i = 0; i < n; i++) {
            w[i] = k == pw ? v[i] / v[0] : pow(v[i] / v[0], pw);
            if(k < pw && k > 1) { ok = false; break; }
            if(!ge_ratio(w[i], &p, &q)) { ok = false; break; }
            long a = l, b = q;
            while(b) { long t = a % b; a = b; b = t; }
            l = l / a * q;
            if(l > 100000) { ok = false; break; }
        }
        if(ok) { for(int i = 0; i < n; i++) w[i] = floor(w[i] * l + .5); if(k == pw && pw > 1) for(int i = 0; i < n; i++) w[i] = pow(w[i], pw); break; }
    }
    o[0] = 0;
    for(int i = 0; i < n; i++) snprintf(o + strlen(o), size - strlen(o), "%s%s", i ? " : " : "", ok ? gn(w[i]) : sci_n(pow(v[i] / v[0], pw), 4));
}
static bool si_calc(void)
{
    static char const N[] = "ABC";
    static double const pw[] = { 1, 1, 2, 3, 3, 3, 2 };
    double k[3] = { NAN, NAN, NAN }, z[7][3];       /* k: lengths, as many times as the first shape's */
    int cols = 0, from = -1, used = 0;
    for(int c = 0; c < 3; c++) for(int r = 0; r < 7; r++) if(!isnan(z[r][c] = sci_num(r, c))) {
        if(z[r][c] <= 0) return sci_fail("Check the values", "Each must be more than 0");
        used += cols <= c;
        cols = c + 1;
    }
    for(int r = 0; r < 7; r++) for(int c = 0; c < 3; c++) if(from < 0 && !isnan(z[r][c])) from = c;
    if(from >= 0) k[from] = 1;
    bool same = true, said = false, two = false;
    for(int pass = 0; pass < 3; pass++) for(int r = 0; r < 7; r++) for(int a = 0; a < 3; a++) for(int b = 0; b < 3; b++) {
        if(a == b || isnan(z[r][a]) || isnan(z[r][b]) || isnan(k[a])) continue;
        gv['x'] = z[r][a]; gv['y'] = z[r][b];
        g_let("f=y/x");
        g_let(r < 2 ? "l=f" : pw[r] == 2 ? "l=q(f)" : "l=c(f)");
        bool had = !isnan(k[b]);
        if(had) {
            bool seen = pass || a > b || r > 1;
            if(!seen && (isnan(z[1 - r][a]) || isnan(z[1 - r][b]))) continue;      /* (A to C, by way of B) */
            same &= G_NEAR(k[b] / k[a], gv['l'], .004);
            if(seen) continue;
            two = true;
        }
        else k[b] = k[a] * gv['l'];
        said |= !had;
        if(r < 2) gln("%s: scale factor %c to %c=%{y}\xb9%{x}=%{f}", si_n[r], N[a], N[b]);
        else {
            char const *fr = gsay("\1%{y}\2%{x}\2"), *f = gsay("%f{f}");
            bool as = !strcmp(fr, f);
            gln("%s factor, %c to %c: %s%s%s", pw[r] == 2 ? "Area" : r > 3 ? "Volume (and mass, price)" : "Volume", N[a], N[b], fr, as ? "" : "=", as ? "" : f);
            gln(pw[r] == 2 ? "Length factor=\3%f{f}\2=%f{l}" : "Length factor=cube root of %f{f}=%f{l}");
        }
    }
    if(!said) return g_need("One row filled in for two shapes");
    if(!same && !two) return sci_fail("The values don't agree", "These shapes are not similar");
    if(!same) {
        for(int i = 0; i < 4; i++) gv[(int)"abcd"[i]] = z[i / 2][i % 2];
        bool ab = !g_un("abcd"), turn = ab && G_NEAR(g_e("a*b"), g_e("c*d"), 1e-6);
        sci_ans_text("Similar", !turn ? "no: the factors are not equal" : gsay("yes if %{a} goes with %{d}"));
        if(ab) gln("Paired: %{a} with %{b}, %{c} with %{d}");
        if(turn) gln("The other way: %{d}\xb9%{a}=%{d/a} and %{b}\xb9%{c}=%{b/c}, equal");
        gln("The letters pair the sides: ABC and AED: AB with AE, AC with AD");
        return true;
    }
    if(two) { gln("The sides are in the same ratio, so the shapes are similar"); sci_ans_text("Similar", "yes: the factors are equal"); }
    double L[3];
    char h[8], t[80];
    int n = 0, hn = 0;
    for(int c = 0; c < cols; c++) if(!isnan(k[c])) { L[n++] = k[c]; if(hn) h[hn++] = ':'; h[hn++] = N[c]; }
    h[hn] = 0;
    if(n < used) return g_need("A shape has no row in common with another");
    for(int i = 1; i < n; i++) sci_ans_text(gsay("Scale factor, %c to %c", h[0], h[2 * i]), gf(L[i] / L[0], false));
    static char const *const an[] = { "Lengths %s", "Areas %s", "Volumes %s" }, *const ln[] = { "Lengths %s=%s", "Areas (square them) %s=%s", "Volumes (cube them) %s=%s" };
    for(int i = 0; i < 3; i++) { ge_ints(L, n, i + 1, t, sizeof t); sci_ans_text(gsay(an[i], h), t); gln(ln[i], h, t); }
    if(n == 3 && L[1] > L[0] && L[2] > L[1]) {      /* one inside the next */
        double d[3];
        for(int i = 0; i < 3; i++) d[i] = L[i] * L[i] - (i ? L[i - 1] * L[i - 1] : 0);
        ge_ints(d, 3, 1, t, sizeof t);
        gln("If A is inside B and B inside C, the areas A : between A and B : between B and C are %s", t);
    }
    for(int r = 0; r < 7; r++) for(int c = 0; c < cols; c++) {
        if(!isnan(z[r][c]) || isnan(k[c])) continue;
        for(int a = 0; a < 3; a++) if(!isnan(z[r][a]) && !isnan(k[a])) {
            static char const *const up[] = { "", "", "\4""2\2", "\4""3\2" };
            gv['f'] = k[c] / k[a]; gv['x'] = z[r][a];
            gv['v'] = gv['x'] * pow(gv['f'], pw[r]);
            gln("%s, shape %c: %{x}" S_X "(%f{f})%s=%{v}", si_n[r], N[c], up[(int)pw[r]]);
            char const *nm = gsay("%s, shape %c", si_n[r], N[c]);
            if(r > 4) sci_ans(nm, gv['v'], "", -2); else g_a(nm, "v");      /* money: pence */
            break;
        }
    }
    return true;
}

static sci_field_t const sc_f[] = {
    { 'Q', "Scale", .opts = "1 cm is ...|1 : ..." }, { 'S', "1 cm represents", "scale", 0, SF_POS, .when = 'Q', .on = 1 }, { 'U', "in", .opts = "m|km|cm", .when = 'Q', .on = 1 },
    { 'N', "1 :", "n", 0, SF_POS, .when = 'Q', .on = 2 },
    { 'L', "Length on drawing (cm)", NULL, 0, SF_POS }, { 'R', "Real length", NULL, 0, SF_POS }, { 'A', "Area on drawing (cm" S2 ")", NULL, 0, SF_POS }, { 'B', "Real area", NULL, 0, SF_POS } };
static bool sc_calc(void)
{
    static char const *const un[] = { "m", "km", "cm" };
    int q = sci_opt('Q');
    g_get("NSLRAB");
    if(q) g_let("S=N");
    char const *u = un[q ? 0 : sci_opt('U')];
    char u2[8];
    strcat(strcpy(u2, u), S2);
    bool any = g_un("S");
    if(any) {
        if(!g_un("LR")) { g_let("s=R/L"); gln("1 cm represents %{R}\xb9%{L}=%{s} %s", u); }
        else if(!g_un("AB")) { g_let("s=q(B/A)"); gln("Area factor=%{B}\xb9%{A}=%{B/A}"); gln("1 cm represents \3%{B/A}\2=%{s} %s", u); }
        else return g_need("The scale, and a length or an area");
        g_ans("1 cm represents", gv['s'], u);
        if(q) g_a("Scale 1 :", "s*100");
    }
    else {
        g_let("s=S");
        if(q) { gln("1 cm represents %{S} cm=%{S/100} m"); g_let("s=S/100"); }
    }
    if(q && !g_un("R")) sci_check(gsay("Real length: %{R} is counted in metres"));      /* (its row shows no unit) */
    if(q && !g_un("B")) sci_check(gsay("Real area: %{B} is counted in m" S2));
    g_let("t=s*s");
    if(g_un("LR") == 1) {
        any = true;
        if(g_un("R")) { gln("Real length=%{L}" S_X "%{s}=%{L*s} %s", u); g_ans("Real length", g_e("L*s"), u); }
        else { gln("Length on drawing=%{R}\xb9%{s}=%{R/s} cm"); g_ans("Length on drawing", g_e("R/s"), "cm"); }
    }
    if(g_un("AB") == 1) {
        any = true;
        gln("1 cm" S2 " represents %{s}\4""2\2=%{t} %s", u2);
        if(g_un("B")) { gln("Real area=%{A}" S_X "%{t}=%{A*s*s} %s", u2); g_ans("Real area", g_e("A*s*s"), u2); }
        else { gln("Area on drawing=%{B}\xb9%{t}=%{B/s/s} cm" S2); g_ans("Area on drawing", g_e("B/s/s"), "cm" S2); }
    }
    return any ? true : g_need("A length or an area, on the drawing or real");
}

//--- Transformations and vectors -------------------------------------------------------------------------------------

static sci_grid_t const en_g = { 6, 2, { "Corner: x", "y" }, "nn", NULL, NULL };
static sci_field_t const en_f[] = {
    { 'K', "Scale factor", "k", 0, SF_EXACT }, { 'X', "Centre: x", NULL, 0, SF_EXACT }, { 'Y', "Centre: y", NULL, 0, SF_EXACT },
    { 'Q', "Turn", .opts = "90" G_DEG " anticlockwise|90" G_DEG " clockwise|180" G_DEG } };         /* (enlarge: all but the last; rotate: all but the first) */
static bool en_calc(void)
{
    int n = 0;
    bool ro = sci_arg;
    g_get(ro ? "XY" : "KXY");
    g_let("S=0");
    int q = ro ? sci_opt('Q') : 3;
    if(ro) g_let(q > 1 ? "K=0-1" : q ? "K=0;S=0-1" : "K=0;S=1");
    if(g_un("KXY")) return g_need(ro ? "The centre (O is 0, 0)" : "The scale factor and the centre (O is 0, 0)");
    double k = gv['K'];
    if(ro) gln("Turned, x across and y up become %s", q > 1 ? "-x and -y" : q ? "y and -x" : "-y and x");
    else if(k == 0) return sci_fail("Check the scale factor", "It can't be 0");
    else gln("From the centre to each corner, times %f{K}");
    for(int r = 0; r < 6; r++) {
        gv['x'] = sci_num(r, 0); gv['y'] = sci_num(r, 1);
        int un = g_un("xy");
        if(un == 2) continue;
        if(un) return g_need("Each corner needs its x and its y");
        g_let("a=X+K*(x-X)-S*(y-Y);b=Y+K*(y-Y)+S*(x-X)");
        gln("%p{x}{y}: from the centre %{x-X} in x, %{y-Y} in y; %s: %{a-X} and %{b-Y}; image %p{a}{b}", ro ? "turned" : gsay("times %f{K}"));
        sci_ans_text(gsay("%p{x}{y} goes to"), gsay("%p{a}{b}"));
        if(ro) sci_ans_text(gsay("Vector back to %p{x}{y}"), gsay("%{x-a} top, %{y-b} bottom"));
        n++;
    }
    if(ro) sci_check("Then translated by its vector back, a corner is invariant");
    else if(k < 1) sci_check(k < 0 ? "Negative: on the other side of the centre, upside down" : "Between 0 and 1: smaller, nearer the centre");
    return n ? true : g_need("Fill in the corners of the shape");
}

static sci_grid_t const tr_g = { 5, 4, { "x", "y", "Image x", "Image y" }, "nnnn", NULL, NULL };
static sci_field_t const ge_no_f[] = { { 0 } };
static sci_field_t const tr_f[] = { F_ALG('A', "1st mirror line", "(x=2: only if two)"), F_ALG('B', "2nd mirror line", "(x=6)") };
/* the corners reflected in the line of field sym */
static bool tr_mirror(char sym, double (*p)[4], int n)
{
    char const *nm = sym == 'A' ? "1st mirror line" : "2nd mirror line";
    cx e = al_in(sym, nm);
    if(al_bad) return false;
    if(e && c_type(e) == C_REL && c_kind(e) == R_EQ) {
        e = c_sub(c_arg(e, 0), c_arg(e, 1));
        cx z[2] = { ci(0), ci(0) }, y1[2] = { ci(0), ci(0) };
        int d = cas_poly(e, AL_X, z, 1), h = d < 0 ? d : cas_poly(z[0], 'Y' - 'A', y1, 1);
        gv['c'] = h < 0 ? NAN : al_val(y1[0]); gv['a'] = d > 0 ? al_val(z[1]) : 0; gv['b'] = h > 0 ? al_val(y1[1]) : 0;
        g_let("d=a*a+b*b");
        if(!g_un("abc") && gv['d'] > 0) {
            for(int i = 0; i < n; i++) {
                gv['x'] = p[i][2]; gv['y'] = p[i][3];
                g_let("k=2*(a*x+b*y+c)/d;u=x-k*a;v=y-k*b");
                gln("In %s: %p{x}{y} goes to %p{u}{v}", al_sh(sci_alg(sym)));
                p[i][2] = gv['u']; p[i][3] = gv['v'];
            }
            return true;
        }
    }
    return sci_fail(nm, "Type it as x=2, y=-1 or y=x");
}
/* every corner goes to (X, Y), two rules */
static bool tr_all(double (*p)[4], int n, char const *X, char const *Y)
{
    for(int i = 0; i < n; i++) {
        gv['x'] = p[i][0]; gv['y'] = p[i][1];
        if(!G_NEAR(g_e(X), p[i][2], 1e-6) || !G_NEAR(g_e(Y), p[i][3], 1e-6)) return false;
    }
    return true;
}
static bool tr_is(char const *what) { sci_ans_text("Transformation", what); return true; }
static bool tr_calc(void)
{
    double p[5][4];
    int n = 0;
    g_clear();
    if(*sci_alg('A') || *sci_alg('B')) {            /* two reflections, as one move */
        for(n = 0; n < 3; n++) { p[n][0] = p[n][2] = n == 1; p[n][1] = p[n][3] = n == 2; }
        for(int r = 0; r < 20; r++) if(*sci_cell(r / 4, r % 4)) return sci_fail("Too much typed", "The corners, or the two mirror lines");
        gln("Follow three points through both mirrors:");
        if(!al_start() || !tr_mirror('A', p, n) || !tr_mirror('B', p, n)) return false;
    }
    else for(int r = 0; r < 5; r++) {
        int c = 0;
        for(int i = 0; i < 4; i++) c += !isnan(p[n][i] = sci_num(r, i));
        if(!c) continue;
        if(c < 4) return g_need("Each corner and where it went");
        n++;
    }
    if(!n) return g_need("A corner and where it went, 3 of them");
    /* e, f the first corner, g, h its image; u, v and w, z: a side of the shape and of the image */
    for(int i = 0; i < 4; i++) gv[(int)"efgh"[i]] = p[0][i];
    g_let("a=g-e;b=h-f");
    if(tr_all(p, n, "x+a", "y+b")) {
        if(near9(gv['a'], 0) && near9(gv['b'], 0) && n > 1) return sci_fail("Nothing has moved", "These corners are invariant");
        gln("%p{e}{f} to %p{g}{h}: %{a} in x, %{b} in y");
        gln("Translation by the vector with %{a} on top and %{b} below");
        tr_is("Translation");
        sci_ans_text("Vector, top (x)", gsay("%{a}"));
        sci_ans_text("Vector, bottom (y)", gsay("%{b}"));
        if(n < 3) sci_check("!From %d corner%s: right if the shape has not turned, flipped or changed size", n, n > 1 ? "s" : "");
        return true;
    }
    g_let("U=0;W=0");
    for(int i = 1; i < n && !(gv['U'] > 0); i++) {
        for(int c = 0; c < 4; c++) gv[(int)"uvwz"[c]] = p[i][c] - p[0][c];
        g_let("U=u^2+v^2;W=w^2+z^2");
    }
    if(!(gv['U'] > 0) || !(gv['W'] > 0)) return sci_fail("Check the corners", "Two different corners are needed");
    g_let("k=(u*w+v*z)/U;s=(u*z-v*w)/U");
    if(near9(gv['s'], 0) && !near9(gv['k'], 1)) {
        g_let("X=(g-k*e)/(1-k);Y=(h-k*f)/(1-k)");
        if(tr_all(p, n, "X+k*(x-X)", "Y+k*(y-Y)")) {
            if(near9(gv['k'], -1)) {
                gln("Each corner goes through the centre to the other side: a half turn");
                gln("Centre: half way, %p{X}{Y}");
                if(n < 3) goto more;
                tr_is("Rotation");
                sci_ans_text("Angle", "180" G_DEG);
            }
            else {
                gln("Side of the image\xb9side of the shape: %{q(W)}\xb9%{q(U)}=%{a(k)}");
                if(gv['k'] < 0) gln("The image is upside down: the scale factor is negative");
                gln("The lines through matching corners meet at %p{X}{Y}");
                tr_is("Enlargement");
                sci_ans_text("Scale factor", gsay("%r{k}"));
            }
            sci_ans_text("Centre", gsay("%p{X}{Y}"));
            return true;
        }
    }
    if(G_NEAR(gv['U'], gv['W'], 1e-7)) {            /* the same size: turned, or flipped */
        if(n < 3) goto more;
        g_let("d=2-2*k;a=g-(k*e-s*f);b=h-(s*e+k*f);X=((1-k)*a-s*b)/d;Y=(s*a+(1-k)*b)/d");
        if(gv['d'] > 1e-9 && tr_all(p, n, "X+k*(x-X)-s*(y-Y)", "Y+s*(x-X)+k*(y-Y)")) {
            gv['A'] = atan2(gv['s'], gv['k']) / G_RAD;
            char const *t = gsay("%{a(A)}" G_DEG " %s", gv['A'] > 0 ? "anticlockwise" : "clockwise");
            tr_is("Rotation");
            sci_ans_text("Angle", t);
            sci_ans_text("Centre", gsay("%p{X}{Y}"));
            gln("The same size and not flipped: a rotation of %s about %p{X}{Y}", t);
            return true;
        }
        double f = atan2(gv['v'], gv['u']) + atan2(gv['z'], gv['w']);       /* twice the mirror line's angle */
        gv['C'] = cos(f); gv['S'] = sin(f);
        g_let("M=(e+g)/2;N=(f+h)/2");
        if(tr_all(p, n, "M+C*(x-M)+S*(y-N)", "N+S*(x-M)-C*(y-N)")) {
            char const *t;
            gln("The same size and flipped: a reflection");
            if(fabs(gv['S']) < 1e-9) t = gsay(gv['C'] < 0 ? "x=%{M}" : "y=%{N}");
            else {
                g_let("m=(1-C)/S;b=N-m*M");
                double m = gv['m'];
                if(near9(fabs(m), 1)) gv['m'] = m > 0 ? 1 : -1;
                t = gsay(fabs(gv['b']) < 1e-9 ? "y=%R{m}x" : "y=%R{m}x%+r{b}");
            }
            gln("The mirror line goes half way between matching corners, as %p{M}{N}: %s", t);
            gln("Corners on the mirror line don't move: they are invariant");
            tr_is("Reflection");
            sci_ans_text("Mirror line", t);
            return true;
        }
    }
    return sci_fail("Not one transformation", "The corners don't match: check them, in order");
more:
    return sci_fail("Give a third corner", "Two can't tell a turn from a reflection");
}

static char const *const cv_n[] = { "Vector a", "Vector b", "Result" };
static sci_grid_t const cv_g = { 3, 3, { "How many", "Top", "Bottom" }, "nnn", cv_n, NULL };
static sci_field_t const cv_f[] = { { 'Q', "The result is", .opts = "Equal to it|Only parallel" } };
/* "3m-n=5": x of m, y of n, z */
static char const *cv_eq(void)
{
    double x = gv['x'], y = gv['y'];
    return gsay("%s%s=%{z}", x ? gsay("%k{x}m") : "", y ? gsay(x && y > 0 ? "+%k{y}n" : "%k{y}n") : "");
}
/* the row c, times f, in x, y, z */
static void cv_row(int c, double f) { gv['f'] = f; g_let(c ? "x=a*f;y=b*f;z=r*f" : "x=A*f;y=B*f;z=R*f"); }
/* ma+nb=result by elimination, each step a line; Aa, Bb, Rr: the vectors, their top and bottom */
static void cv_steps(void)
{
    static char const *const T[] = { "Top", "Bottom" };
    #define CV_N "%s: n=%{z}\xb9%b{y}=%f{n}"
    for(int c = 0; c < 2; c++) { cv_row(c, 1); gln("%s: %s", T[c], cv_eq()); }
    int c = !gv['B'] ? 0 : !gv['b'] ? 1 : -1;       /* a row with m alone */
    int e = !gv['A'] ? 0 : !gv['a'] ? 1 : -1;       /* a row with n alone */
    if(c < 0 && e >= 0) {
        cv_row(e, 1);
        gln(CV_N, T[e]);
        cv_row(1 - e, 1);
        gln(gv['x'] == 1 ? "Put it into the other: %k{x}m=%f{z-y*n}" : "Put it into the other: %k{x}m=%f{z-y*n}, m=%f{m}");
        return;
    }
    if(c >= 0) { cv_row(c, 1); gln("%s: m=%{z}\xb9%b{x}=%f{m}", T[c]); }
    else {
        double p = gv['b'], q = gv['B'];
        bool add = p == -q;
        if(fabs(p) == fabs(q)) p = q = 1;           /* already the same size: add or subtract */
        if(p != 1) { cv_row(0, p); gln("Top " S_X "%b{f}: %s", cv_eq()); }
        if(q != 1) { cv_row(1, q); gln("Bottom " S_X "%b{f}: %s", cv_eq()); }
        gv['P'] = p; gv['Q'] = add ? -1 : q;
        g_let("x=A*P-a*Q;y=0;z=R*P-r*Q");
        gln(gv['x'] == 1 ? "%s: %s" : "%s: %s, m=%f{m}", add ? "Add" : "Subtract", cv_eq());
        c = 1;
    }
    int o = 1 - c;                                  /* n from a row that has it */
    cv_row(o, 1);
    if(!gv['x']) { gln(CV_N, T[o]); return; }
    gln(gv['y'] == 1 ? "Put it into the %s one: %k{y}n=%f{z-x*m}" : "Put it into the %s one: %k{y}n=%f{z-x*m}, n=%f{n}", o ? "bottom" : "top");
}
static bool cv_calc(void)
{
    g_clear();
    for(int i = 0; i < 9; i++) gv[(int)"mAanBbuRr"[i]] = sci_num(i / 3, i % 3);
    if(!g_un("u") && gv['u'] != 1) return sci_fail("The result is counted once", "Leave its \"How many\" empty");
    bool par = sci_opt('Q'), only = g_un("BbnRr") == 5;
    if(par || g_un("mn") == 2) {                    /* ma+nb: how many of each */
        if(g_un("AaBbRr")) return g_need(CV_NEED);
        g_let("P=A*r-a*R;Q=B*r-b*R;d=A*b-a*B");
        if(par) {
            /* (mA+nB)/(ma+nb)=R/r */
            gln("\1%{A}a%+{B}b\2%{a}a%+{b}b\2=\1%{R}\2%{r}\2");
            gln("%{r}(%{A}a%+{B}b)=%{R}(%{a}a%+{b}b)");
            if(near0(gv['Q']) || near0(gv['P'])) return sci_fail("No rule between a and b", "One of the vectors is parallel to it already");
            gln("%{Q}b=%{0-P}a");
            g_let("f=(0-P)/Q");
            gln("b=%R{f}a");
            sci_ans_text("b in terms of a", gsay("%R{f}a"));
            sci_ans_text("a in terms of b", gsay("%R{1/f}b"));
            sci_check("a and b are how many of each vector");
            return true;
        }
        if(near0(gv['d'])) return sci_fail("a and b are parallel", "There is no single answer");
        g_let("m=(R*b-r*B)/d;n=(A*r-a*R)/d");
        cv_steps();
        sci_ans_text("How many of a", gsay("%r{m}"));
        sci_ans_text("How many of b", gsay("%r{n}"));
        return true;
    }
    if(only) g_let("n=0;B=0;b=0");
    if(g_un("mn")) return g_need(CV_NEED);
    bool any = false, whole = true;
    for(int c = 0; c < 2; c++) {
        cv_row(c, 1);
        int u = g_un("x") ? 0 : g_un("y") ? 1 : 2, k = g_un("xyz");
        char const *T = c ? "Bottom" : "Top";
        if(k > 1) return g_need("Leave one vector empty, the one you want");
        if(!k) {
            if(!G_NEAR(g_e("m*x+n*y"), gv['z'], 1e-7)) return sci_fail("The values don't agree", "Clear the vector you want ([DEL])");
            whole = false;
            continue;
        }
        any = true;
        if(u == 2) {
            g_let("z=m*x+n*y;e=z");
            gln(only ? "%s: %{m}" S_X "%b{x}=%{z}" : "%s: %{m}" S_X "%b{x}%+{n}" S_X "%b{y}=%{z}", T);
        }
        else {                                      /* i of the one wanted, j times w */
            char const *L = u ? "b" : "a";
            g_let(u ? "i=n;j=m;w=x" : "i=m;j=n;w=y");
            if(gv['i'] == 0) return sci_fail("Check the values", "How many of it can't be 0");
            g_let("e=(z-j*w)/i");
            gln("%s: %k{i}%s=%{z}-%b{j}" S_X "%b{w}=%{z-j*w}, %s=%f{e}", T, L, L);
        }
        gv[c ? 'Y' : 'X'] = gv['e'];
        g_a(gsay("%s, %s", cv_n[u], c ? "bottom" : "top"), "e");
    }
    if(!any) return sci_fail(NOTHING);
    if(whole) {
        gln("To draw it: %{a(X)} %s, %{a(Y)} %s, with an arrow", gv['X'] < 0 ? "left" : "right", gv['Y'] < 0 ? "down" : "up");
        g_let("l=q(X^2+Y^2)");
        gln("Its length: \3%{a(X)}\4""2\2+%{a(Y)}\4""2\2\2=%{l}");
        g_a("Its length", "l");
    }
    return true;
}

/* vectors in a and b along a path: each row two letters (a vector that is given, or empty: wanted) or three (M on OR: OMR and
   its ratio OM : MR; empty: are they in a line?) */
static sci_grid_t const vp_g = { 9, 4, { "Letters", "a / ratio", "b / ratio", "3rd" }, "vnnn", NULL, NULL };
static sci_field_t const vp_f[] = { { 'Q', "3rd column is", .opts = "c|kb|ka" } };
#define VSEG 24
static struct { char p, q; double v[3]; } vs[VSEG];
static int nvs;
static char const *vt(double const *v)              /* 1/2 a - 3b */
{
    static char t[6][100];
    static int k;
    static char const *const b3[] = { "c", "kb", "ka" };
    char *o = t[k = (k + 1) % 6];
    o[0] = 0;
    for(int i = 0; i < 3; i++) {
        if(fabs(v[i]) < 1e-9) continue;
        char const *b = i == 0 ? "a" : i == 1 ? "b" : b3[sci_opt('Q')];
        double m = fabs(v[i]);
        snprintf(o + strlen(o), 100 - strlen(o), "%s%s%s", v[i] < 0 ? "-" : o[0] ? "+" : "", near9(m, 1) ? "" : gf(m, true), b);
    }
    if(!o[0]) strcpy(o, "0");
    return o;
}
static char const *vplain(double const *v)          /* 1/18(-a+10b+8kb), for an answer's row */
{
    static char t[100];
    static char const *const b3[] = { "c", "kb", "ka" };
    long p, q, l = 1, g = 0;
    for(int i = 0; i < 3; i++) {
        if(!ge_ratio(v[i], &p, &q)) { l = 0; break; }
        long a = l, b = q;
        while(b) { long r = a % b; a = b; b = r; }
        l = l / a * q;
    }
    if(!l || l > 9999) l = 1;
    for(int i = 0; i < 3; i++) { long a = labs(lround(v[i] * l)), b = g; while(b) { long r = a % b; a = b; b = r; } g = a; }
    char in[80] = "";
    int n = 0;
    if(l == 1) g = 1;
    if(g < 1) g = 1;
    for(int i = 0; i < 3; i++) {
        double m = v[i] * l / g;
        if(fabs(m) < 1e-9) continue;
        n++;
        snprintf(in + strlen(in), sizeof in - strlen(in), "%s%s%s", m < 0 ? "-" : in[0] ? "+" : "", near9(fabs(m), 1) ? "" : gn(fabs(m)), i == 0 ? "a" : i == 1 ? "b" : b3[sci_opt('Q')]);
    }
    if(!n) return "0";
    if(l == 1) return strcpy(t, in);
    bool neg = n == 1 && in[0] == '-';
    snprintf(t, sizeof t, n > 1 ? "%s%ld/%ld(%s)" : "%s%ld/%ld%s", neg ? "-" : "", g, l, in + neg);
    return t;
}
static void v_add(char const *l, double const *v, double k)
{
    if(nvs == VSEG) return;
    vs[nvs].p = l[0]; vs[nvs].q = l[1];
    for(int i = 0; i < 3; i++) vs[nvs].v[i] = v[i] * k;
    nvs++;
}
/* the shortest way from l[0] to l[1]; its lines when say */
static bool v_path(char const *l, double *v, bool say)
{
    int8_t by[26], fr[26];
    uint8_t que[26];
    int h = 0, n = 0, p = l[0] - 'A', e = l[1] - 'A';
    memset(fr, -1, sizeof fr);
    que[n++] = (uint8_t)p;
    fr[p] = (int8_t)p;
    while(h < n) {
        int x = que[h++];
        for(int i = 0; i < nvs; i++) {
            int a = vs[i].p - 'A', b = vs[i].q - 'A', y = a == x ? b : b == x ? a : -1;
            if(y < 0 || fr[y] >= 0) continue;
            fr[y] = (int8_t)x; by[y] = (int8_t)i;
            que[n++] = (uint8_t)y;
        }
    }
    if(fr[e] < 0) return false;
    int w = 0;
    for(int x = e; ; x = fr[x]) { que[w++] = (uint8_t)x; if(x == p) break; }        /* (the way back) */
    v[0] = v[1] = v[2] = 0;
    char a[90] = "", b[230] = "";
    for(int i = w - 1; i > 0; i--) {
        int s = by[que[i - 1]], terms = 0;
        double u[3];
        for(int c = 0; c < 3; c++) {
            u[c] = vs[s].v[c];
            if(vs[s].p != que[i] + 'A') u[c] = -u[c];
            v[c] += u[c];
            terms += fabs(u[c]) > 1e-9;
        }
        if(!say) continue;
        char const *t = vt(u);
        snprintf(a + strlen(a), sizeof a - strlen(a), "%s%c%c", a[0] ? "+" : "", que[i] + 'A', que[i - 1] + 'A');
        if(strlen(b) + strlen(t) < sizeof b - 4) snprintf(b + strlen(b), sizeof b - strlen(b), terms > 1 && b[0] ? "%s(%s)" : "%s%s", b[0] && (terms > 1 || t[0] != '-') ? "+" : "", t);
    }
    if(!say) return true;
    char const *t = vt(v);
    if(w > 2) { gln("%v=%s", l, a); gln(strcmp(t, b) ? "  =%s=%s" : "  =%s", b, t); }
    else gln("%v=%s", l, t);
    return true;
}
#define VP_PAR "A parallelogram? Type its 4 letters as a row"
/* v is u times *f */
static bool v_times(double const *v, double const *u, double *f)
{
    int big = fabs(u[0]) > 1e-9 ? 0 : fabs(u[1]) > 1e-9 ? 1 : 2;
    *f = fabs(u[big]) > 1e-9 ? v[big] / u[big] : NAN;
    bool par = fabs(*f) > 1e-9;
    for(int i = 0; i < 3; i++) par = par && fabs(v[i] - *f * u[i]) < 1e-9;
    return par;
}
static bool v_same(double const *v, double const *u) { return near9(v[0], u[0]) && near9(v[1], u[1]) && near9(v[2], u[2]); }
static bool v_two(char const *l) { return sci_fail(gsay("%s: two different values", l), "The rows don't agree"); }
static bool vp_calc(void)
{
    char L[9][5];
    double c[9][3], v[3], u[3], f;                  /* c: what was typed; of a row that is wanted, what was found */
    int n = 0, want = 0, seek = 0, kind[9];         /* 0 given, 1 wanted, 2 a ratio, 3 in a line? 4 a parallelogram */
    nvs = 0;
    for(int r = 0; r < 9; r++) {
        char const *s = sci_cell(r, 0);
        char *o = L[n];
        double *w = c[n];
        int any = 0, l = (int)strlen(s);
        for(int i = 0; i < 3; i++) any += !isnan(w[i] = sci_num(r, i + 1));
        if(!l && !any) continue;
        bool ok = l == 2 || l == 3 || (l == 4 && !any);
        for(int i = 0; i < l && ok; i++) { o[i] = (char)toupper((unsigned char)s[i]); ok = isalpha((unsigned char)s[i]) && !memchr(o, o[i], i); }
        if(!ok) return sci_fail("Check the letters", gsay("Row %d: 2 letters, 3 in a line, 4 a parallelogram", r + 1));
        o[l] = 0;
        if(l == 3 && any && !(w[0] > 0 && w[1] > 0 && isnan(w[2]))) return sci_fail("Check the ratio", gsay("%s: its ratio is two numbers", o));
        int k = kind[n++] = l == 4 ? 4 : l == 2 ? !any : any ? 2 : 3;
        want += k & 1; seek += k == 1;
        for(int i = 0; i < 3; i++) if(isnan(w[i])) w[i] = 0;
        if(k) continue;
        if(v_path(o, v, false) && !v_same(v, w)) return v_two(o);
        v_add(o, w, 1);
    }
    int given = nvs, last = -1;                     /* nothing wanted but a parallelogram: the last one is to be shown */
    if(!given) return g_need("A row for each vector given: OA, 1 in a");
    if(!want) for(int r = 0; r < n; r++) if(kind[r] == 4) last = r;
    for(bool did = true; did; ) {
        did = false;
        for(int r = 0; r < n; r++) if(kind[r] == 4 && r != last) for(int k = 0; k < 4; k++) {      /* PQRS: PQ=SR, QR=PS */
            static char const o[4][4] = { { 0, 1, 3, 2 }, { 3, 2, 0, 1 }, { 1, 2, 0, 3 }, { 0, 3, 1, 2 } };
            char z[4];
            for(int i = 0; i < 4; i++) z[i] = L[r][(int)o[k][i]];
            if(!v_path(z, v, false)) continue;
            if(v_path(z + 2, u, false)) { if(!v_same(v, u)) return v_two(L[r]); continue; }
            v_add(z + 2, v, 1);
            gln("%v=%v=%s: opposite sides of a parallelogram", z + 2, z, vt(v));
            did = true;
        }
        for(int r = 0; r < n; r++) if(kind[r] == 2) {
            char const *l = L[r];
            char e[2] = { l[0], l[2] };
            gv['m'] = c[r][0]; gv['n'] = c[r][1];
            if(v_path(e, v, false)) {
                g_let("a=m/(m+n);b=n/(m+n)");
                if(v_path(l, u, false)) { for(int i = 0; i < 3; i++) v[i] *= gv['a']; if(!v_same(u, v)) return v_two(l); kind[r] = 5; continue; }
                v_path(e, v, true);
                v_add(l, v, gv['a']);
                v_add(l + 1, v, gv['b']);
                gln("%v=\1%{m}\2%{m+n}\2%v=%s", l, e, vt(vs[nvs - 2].v));
            }
            else {
                int b = v_path(l, v, false) ? 0 : v_path(l + 1, v, false) ? 1 : -1;        /* the part that is known */
                if(b < 0) continue;
                v_path(l + b, v, true);
                g_let(b ? "q=m/n" : "q=n/m");
                v_add(l + !b, v, gv['q']);
                gln("%v=%F{q}%v=%s", l + !b, l + b, vt(vs[nvs - 1].v));
            }
            kind[r] = 5;
            did = true;
        }
    }
    for(int r = 0; r < n; r++) if(kind[r] == 2) sci_check("Not used: %s", L[r]);
    if(!want) {
        char const *l = last < 0 ? "" : L[last];
        char w[3] = { l[0] ? l[3] : 0, l[0] ? l[2] : 0, 0 };
        if(last < 0 || !v_path(l, v, false) || !v_path(w, u, false)) return sci_fail("Nothing to find", "A row with the two letters you want, no numbers");
        v_path(l, v, true);
        v_path(w, u, true);
        bool par = v_same(v, u);
        gln(par ? "%v=%v: parallel and the same length, so it is a parallelogram" : "%v and %v are not the same vector", l, w);
        sci_ans_text(gsay("%s a parallelogram", l), par ? gsay("yes, %v=%v", l, w) : "no");
        return true;
    }
    for(int r = 0; r < n; r++) {
        char const *l = L[r];
        if(kind[r] == 1) {
            if(!v_path(l, v, true)) return sci_fail(gsay("No way from %c to %c with these vectors", l[0], l[1]), VP_PAR);
            sci_ans_text(l, vplain(v));
            memcpy(c[r], v, sizeof v);
            for(int k = 0; k < r; k++) if(kind[k] == 1) {       /* beside the others that are wanted */
                char const *m = L[k];
                if(!v_times(v, c[k], &f)) { gln("%s is not a multiple of %s: not parallel", l, m); continue; }
                gv['f'] = f;
                gln("%s=%F{f}(%s)=%F{f}%s, a multiple: %s and %s are parallel", l, vt(c[k]), m, m, l);
                gln(near9(fabs(f), 1) ? "They have the same length" : "%s is %f{a(f)} times as long as %s", l, m);
                sci_ans_text(gsay("%s and %s", m, l), gsay("parallel, %s=%R{f}%s", l, m));
            }
            for(int g = 0; g < given; g++) {        /* is it parallel to one that is given? */
                double *w = vs[g].v;
                if((vs[g].p == l[0] && vs[g].q == l[1]) || !v_times(w, w, &f)) continue;
                bool par = v_times(v, w, &f);
                gv['f'] = f;
                if(par) gln("%s=%F{f}(%s), a multiple of %v: parallel to it", l, vt(w), &vs[g].p);
                else if(seek < 2) gln("%s is not a multiple of %s: not parallel to %v", l, vt(w), &vs[g].p);
            }
        }
        if(kind[r] == 3) {
            char const *m = l + 1;
            if(!v_path(l, v, false) || !v_path(m, u, false)) return sci_fail(gsay("No way along %s with these vectors", l), VP_PAR);
            v_path(l, v, true);
            v_path(m, u, true);
            bool par = v_times(v, u, &f);
            gv['f'] = f;
            if(par) {
                gln("%v=%f{f}" S_X "%v, a multiple, so %v and %v are parallel", l, m, l, m);
                gln("Both go through %c, so %c, %c and %c are on a straight line", *m, *l, *m, m[1]);
            }
            else gln("%v is not a multiple of %v: not parallel", l, m);
            sci_ans_text("In a straight line", !par ? "no" : gsay(f == 1 ? "yes, %v=%v" : "yes, %v=%r{f}%v", l, m));
            double q[2] = { fabs(f), 1 };
            char s[40];
            if(par && f > 0) { ge_ints(q, 2, 1, s, sizeof s); sci_ans_text(gsay("%v : %v", l, m), s); }
        }
    }
    return true;
}

static char const *const pl_n[] = { "A, first", "B, middle", "C, last" };
static sci_grid_t const pl_g = { 3, 2, { "x", "y" }, "nn", pl_n, NULL };
static sci_field_t const pl_f[] = { { 'M', "AB : BC, 1st number", NULL, 0, SF_POS | SF_EXACT }, { 'N', "2nd number", NULL, 0, SF_POS | SF_EXACT } };
static bool pl_calc(void)
{
    static char const N[] = "ABC";
    int u = -1, k = 0;
    g_get("MN");
    for(int r = 0; r < 3; r++) {
        gv['a' + r] = sci_num(r, 0); gv['A' + r] = sci_num(r, 1);
        int un = isnan(gv['a' + r]) + isnan(gv['A' + r]);
        if(un == 1) return g_need("Each point needs its x and its y");
        if(un) { u = r; k++; }
    }
    if(k > 1) return g_need("Two points, and the ratio AB : BC");
    if(!k) {                                        /* the ratio, if they are in a line */
        g_let("x=b-a;y=B-A;v=c-b;w=C-B");
        if(!near9(g_e("x*w"), g_e("y*v"))) return sci_fail("Not in a straight line", "The steps A to B and B to C are not parallel");
        bool h = g_e("a(x)-a(y)") > 0;
        double q[2] = { gv[h ? 'x' : 'y'], gv[h ? 'v' : 'w'] };
        if(!(q[0] / q[1] > 0)) return sci_fail("B is not between A and C", "Type them in order along the line");
        char t[60];
        gln("A to B: %{x} in x, %{y} in y");
        gln("B to C: %{v} in x, %{w} in y");
        ge_ints(q, 2, 1, t, sizeof t);
        gln("AB : BC=%s", t);
        sci_ans_text("AB : BC", t);
        return true;
    }
    if(g_un("MN")) return g_need("The ratio AB : BC (middle point: 1 : 1)");
    int from = u ? 0 : 2, to = u == 1 ? 2 : 1;
    g_let(u == 1 ? "h=M+N;t=M" : u ? "h=M;t=M+N" : "h=N;t=M+N");       /* parts from..to, parts from..the point wanted */
    for(int c = 0; c < 2; c++) {
        int l = c ? 'A' : 'a';
        gv['f'] = gv[l + from]; gv['g'] = gv[l + to];
        g_let("d=g-f;s=d/h*t;r=f+s");
        gln("%c: %c to %c is %{g}-%b{f}=%{d}, %{h} part%s", 'x' + c, N[from], N[to], gv['h'] == 1 ? "" : "s");
        gln("  %c to %c is %{t} part%s: %{d}\xb9%{h}" S_X "%{t}=%f{s}", N[from], N[u], gv['t'] == 1 ? "" : "s");
        gln("  %{f}%+f{s}=%f{r}");
        gv['x' + c] = gv['r'];
    }
    sci_ans_text(u == 0 ? "A" : u == 1 ? "B (between)" : "C (beyond B)", gsay("%p{x}{y}"));
    return true;
}

static char const *const pp_n[] = { "1st line: at", "   and at", "New line: at", "   and at" };
static sci_grid_t const pp_g = { 4, 2, { "x", "y" }, "nn", pp_n, NULL };
static sci_field_t const pp_f[] = {
    { 'Q', "The new line is", .opts = "At right angles|Parallel" }, { 'M', "Gradient of 1st line", NULL, 0, SF_EXACT, .ph = "if given" } };
static bool pp_calc(void)
{
    g_clear();
    if(sci_has('M')) gv['m'] = sci_v('M');
    for(int i = 0; i < 8; i++) gv[(int)"abcdxyXY"[i]] = sci_num(i / 2, i % 2);
    bool up = false, q = sci_opt('Q');
    if(!g_un("abcd")) {
        g_let("u=c-a;v=d-b;w=v/u");
        if(!gv['u'] && !gv['v']) return sci_fail("Check the points", "They are the same point");
        up = !gv['u'];
        if(!g_un("m") && (up || !G_NEAR(gv['w'], gv['m'], 1e-6))) return sci_fail("The values don't agree", "The gradient is not that of the two points");
        gv['m'] = gv['w'];
        gln(up ? "The 1st line is vertical" : "Gradient of 1st line=\1%{d}-%b{b}\2%{c}-%b{a}\2=%f{m}");
    }
    else if(g_un("m")) return g_need("Two points of the 1st line, or its gradient");
    if(g_un("xy")) return g_need("The point that the new line goes through");
    bool vert = up;
    if(!q) {
        vert = !up && gv['m'] == 0;
        g_let(up ? "g=0" : "g=(0-1)/m");
        gln(vert ? "At right angles to a horizontal line: vertical" : up ? "At right angles to a vertical line: horizontal, gradient 0" : "Gradient at right angles=-1\xb9(%f{m})=%f{g}");
    }
    else { g_let("g=m"); if(!up) gln("Parallel: the same gradient, %f{g}"); }
    g_let("i=y-g*x");
    char const *t = "x=%{x}";
    bool flat = gv['g'] == 0;
    if(vert) gln(t);
    else {
        bool o = fabs(gv['i']) < 1e-9;              /* through the origin */
        g_a("Gradient of new line", "g");
        gln("y=mx+c through (%{x}, %{y}): %{y}=%f{g}" S_X "%b{x}+c");
        gln("c=%f{i}");
        gln(flat ? "y=%f{i}" : o ? "y=%F{g}x" : "y=%F{g}x%+f{i}");
        bool br = strchr(gsay("%R{g}"), '/');
        t = flat ? "y=%r{i}" : o ? br ? "y=(%R{g})x" : "y=%R{g}x" : br ? "y=(%R{g})x%+r{i}" : "y=%R{g}x%+r{i}";
    }
    sci_ans_text("New line", gsay(t));
    int un = g_un("XY");
    if(un == 1) {
        if(!g_un("X")) {
            if(vert) return sci_fail("The new line is vertical", "Every y is on it, or none");
            g_let("v=g*X+i");
            gln("At x=%{X}: y=%f{g}" S_X "%b{X}%+f{i}=%f{v}");
            g_a("Missing y", "v");
        }
        else {
            if(!vert && flat) return sci_fail("The new line is horizontal", "Every x is on it, or none");
            g_let(vert ? "v=x" : "v=(Y-i)/g");
            if(!vert) gln("At y=%{Y}: %{Y}=%f{g}x%+f{i}, x=%f{v}");
            g_a("Missing x", "v");
        }
    }
    else if(!un) {
        g_let("v=g*X+i");
        if(!vert) gln("At x=%{X}: y=%{v}");
        sci_ans_text("The other point is on it", (vert ? near9(gv['X'], gv['x']) : near9(gv['Y'], gv['v'])) ? "yes" : "no");
    }
    return true;
}

//--- The lists --------------------------------------------------------------------------------------------------------

static ge_set_t const *const ge_sets[13] = { &at_set, &bx_set, &pg_set, &ci_set, &se_set, &cy_set, &co_set, &sp_set, &pr_set, &py_set, &fr_set, &jo_set, &sa_set };
enum { GS_AT, GS_BX, GS_PG, GS_CI, GS_SE, GS_CY, GS_CO, GS_SP, GS_PR, GS_PY, GS_FR, GS_JO, GS_SA };
#define GE_FORM(n, k, fld, set, ...) SCI_FORM(n, k, fld, NULL, .lets = true, .calc = ge_calc, .arg = set, __VA_ARGS__)
#define GE_CALC(n, k, fld, fn, ...) SCI_FORM(n, k, fld, NULL, .calc = fn, __VA_ARGS__)
#define ONE_UNIT "All lengths in the same unit: change them first."
#define SOLID_N ONE_UNIT "|A volume may be typed as it is worked out: 6" S3 ", or 120" G_PI ".|Then: the time to fill it, its mass, or litres.|Letters: 3a goes in as it is, every length with the same letter. An area or volume typed as a number then gives a."

static sci_form_t const ge_tri[] = {
    GE_CALC("Right-Angled Triangle", "right angled triangle pythagoras theorem hypotenuse trigonometry sohcahtoa sin cos tan opposite adjacent side length angle ladder diagonal rectangle lower upper bound", ra_f, ra_calc,
        .note = "The hypotenuse faces the right angle (the little square) and is the longest side.|Opposite faces the angle you know or want; adjacent is next to it.|Only two short sides? Type them as opposite and adjacent.|The diagonal of a rectangle is the hypotenuse of a right-angled triangle.|Sides rounded to the nearest 0.1: type 0.1 for the bounds of the angle.", .list = "Right Triangle"),
    GE_CALC("Two Right Triangles", "two right angled triangles joined shared common side pythagoras trigonometry sin cos tan", rt_f, rt_calc,
        .note = "For two right-angled triangles with one side in common.|First say what that side is in each: the hypotenuse, facing the angle, or next to it.|Then the two values of one triangle and the one of the other.", .list = "2 Right Triangles"),
    GE_CALC("Sine Rule", "sine rule triangle side angle obtuse acute not right angled", sr_f, sr_calc,
        .note = "Side a faces angle A, side b faces angle B.|Two sides with the angle between them, or three sides: the cosine rule, in Solve a Question > Triangle.|Two sides and an angle that is not between them can fit two triangles: an acute and an obtuse angle."),
    GE_FORM("Area: 1/2 ab sin C", "area of triangle half ab sin c two sides angle between included equal regular", at_f, GS_AT, .note = "The angle is between the two sides.|Any one of the four can be found.|In a regular polygon two sides and a diagonal make an isosceles triangle."),
    GE_FORM("3-D: Line and Base", "3d three dimensional cuboid prism pyramid diagonal angle between line and plane base size of the angle pythagoras trigonometry", bx_f, GS_BX,
        .note = "The angle between a line and the base is in the upright triangle: height, line, and its shadow on the base.|Tent shape, its top T above the middle: type the whole width, it is halved for you. P on the edge AB of the base, A at T's end: AP : PB=5 : 2 is 5 and 2.|Any other line, or a wedge: length and width are how far it goes along and across, height how far up."),
    GE_CALC("Congruence Proof", "prove triangle congruent congruence proof sss sas asa aas rhs triangles equal common reasons", cp_f, cp_calc, .exact = true,
        .note = "Matching order: in ACE and DBE, A goes with D, C with B.|For each side or angle you know is equal, pick why."),
    { .name = "Congruent, Similar", .keys = "congruent congruence reason reasons sss sas asa aas rhs similar triangles prove proof tangents equal", .page = cong_p },
};
static sci_form_t const ge_ang[] = {
    GE_CALC("Angles with x", "angles angle x triangle straight line quadrilateral point isosceles equilateral trapezium parallelogram kite rhombus parallel lines co interior vertically opposite alternate corresponding missing ratio", an_f, an_calc, .grid = &an_g,
        .note = "A row for each angle: 2x+15 is 2 and 15; a plain 70 is only a Number; an angle you want is 1 in Number of x.|Equal: alternate, corresponding, vertically opposite, or the base angles of an isosceles triangle.|A quadrilateral's angles in order round the shape.|Angles in the ratio 2 : 1 are 2x and x: 2 and 1 in Number of x."),
    { .name = "Angle Reasons", .keys = "angles angle reasons reason parallel lines alternate corresponding co interior vertically opposite isosceles kite rhombus quadrilateral give a reason for each stage", .page = ar_p },
    GE_FORM("Regular Polygon", "regular polygon interior exterior angle angles sides pentagon hexagon heptagon octagon nonagon decagon dodecagon sum number of sides", pg_f, GS_PG),
    GE_CALC("Circle Theorem Angle", "circle theorem theorems angle centre circumference semicircle cyclic quadrilateral tangent radius chord alternate segment ratio straight lines", ct_f, ct_calc,
        .note = "Pick what the diagram shows, type the angle.|At the edge: its corner is on the circle.|Write the theorem's words as the working shows them: they are a mark.|Letters name the angles, the corner in the middle. Centre, edge: ACB, C at the edge. Semicircle: your angle. Two tangents from P: APB. Cyclic: ABCD in order round it, your angle is at A.|Cyclic, sides meet: AB and ED of ABDE meet at C: ABDEC. The angle is DBC, the ratio EAB : BCD.|Diameter AC: ABCDE, AD and BC meet at E, the angle is CAD.", .list = "Circle Angle"),
    { .name = "Circle Theorems", .keys = "circle theorems theorem reasons centre circumference cyclic tangent chord segment sector arc radius diameter parts names region", .page = th_p },
    GE_CALC("Bearings", "bearing bearings back north south east west due", bg_f, bg_calc, .note = "A bearing is measured clockwise from north, with three figures.|\"B is south of A and west of C\": pick B from both A and C."),
    GE_CALC("Journey, Two Bearings", "bearing bearings journey ship boat sails north distance cosine rule back to start", jy_f, jy_calc, .note = "Ship 1 and ship 2 leave the same port: both lines start at A.|A to B, then B to C, each with its distance and bearing; due north is 0.|It gives the angle of the triangle, the way back and its bearing.", .list = "Two Bearings"),
};
static sci_form_t const ge_sol[] = {
    GE_FORM("Prism, Cuboid", "prism cuboid cube box hexagon hexagonal regular polygon edges face side how many needed volume surface area cross section triangular trapezium length density mass litres fill tank rate", pr_f, GS_PR, .note = SOLID_N),
    GE_FORM("Cylinder", "cylinder how many tanks needed volume surface area curved radius height tank pool fill rate minutes litres mass density", cy_f, GS_CY, .note = SOLID_N),
    GE_FORM("Cone", "cone volume surface area curved slant height radius vertical", co_f, GS_CO, .note = SOLID_N),
    GE_FORM("Sphere, Hemisphere", "sphere hemisphere volume surface area radius ball bowl fill rate percentage full", sp_f, GS_SP, .note = SOLID_N "|Rate and time and radius: how full it is."),
    GE_FORM("Pyramid", "pyramid volume height base square surface area", py_f, GS_PY, .note = SOLID_N),
    GE_FORM("Frustum", "frustum cone pyramid stand cut off removed hemisphere bowl slant height surface area volume", fr_f, GS_FR, .note = ONE_UNIT "|A frustum is a large cone or pyramid with a small one taken off its top."),
    GE_FORM("Two Solids Joined", "joined cone hemisphere cylinder on top volume total height solid compound", jo_f, GS_JO, .note = ONE_UNIT "|Both have the same radius.|A volume in terms of " G_PI ": type 120" G_PI "."),
    GE_CALC("Edges in a Ratio", "edges ratio cuboid prism volume total length of the edges surface area boxes fit pack box how many different whole numbers", er_f, er_calc, .note = "For the edges a : b : c : d of a solid, with its volume, surface area or the total of its edges.|Triangular prism: a and b meet at the right angle, c is the longest side of the end."),
    { .name = "Filling a Container", .keys = "container filled filling water depth height time graph vase shape narrow wide steady constant rate", .page = fl_p, .list = "Fill a Container" },
    { .name = "Plans, Elevations", .keys = "plan plans elevation elevations front side solid cubes view maximum minimum", .page = pe_p },
};
static sci_form_t const ge_shp[] = {
    GE_FORM("Area of a Shape", "area shape rectangle triangle parallelogram trapezium perimeter height base", sa_f, GS_SA, .note = ONE_UNIT "|Two shapes joined: Joined Shapes adds them."),
    GE_CALC("Joined Shapes", "joined shapes two compound area perimeter l-shape pentagon semicircle quarter circle rectangle triangle trapezium cut out shaded floor garden track bag tin cost how many", js_f, js_calc,
        .note = "Rectangle: length, width. Triangle: base, height. Trapezium: both parallel sides, height. Circle, its parts: radius. Sector: radius, angle.|Perimeter: every side of a triangle or trapezium. A semicircle counts all round, or pick Arc only.|Joined along: a semicircle on a side of 8 shares 8. Or Arc only, and the outside edges as Straight sides."),
    GE_FORM("Circle", "circle circumference area radius diameter perimeter semicircle", ci_f, GS_CI, .note = "A rectangle in a circle: its diagonal is the diameter (Right-Angled Triangle).|Part of a circle: Arc and Sector."),
    GE_FORM("Arc, Sector (Degrees)", "arc sector segment area length perimeter degrees angle at the centre radius semicircle quarter circle", se_f, GS_SE, .note = "Semicircle: 180" G_DEG ". Quarter circle: 90" G_DEG ".|Any two of radius, angle, arc, area.", .list = "Arc and Sector"),
    GE_CALC("Similar Shapes", "similar shapes triangles solids scale factor length area volume mass price cost ratio rectangles enlarged", ge_no_f, si_calc, .grid = &si_g,
        .note = "Fill in one row for two shapes: the scale factor follows.|Then what you know of a shape gives the same of the other.|Two rows of lengths: it says if the shapes are similar.|A ratio of lengths 1 : 3 : 6 may be typed as lengths.|Same price per cm" S3 ": Price by volume. Paint, foil, cloth: Price by area."),
    GE_CALC("Scale Drawing, Map", "scale drawing diagram map represents real length distance area plan", sc_f, sc_calc, .note = "A region to shade: Loci, Constructions."),
    { .name = "Loci, Constructions", .keys = "locus loci construction constructions construct compasses ruler equidistant perpendicular bisector angle bisector arc arcs region closer nearer less than distance from scale diagram", .page = lo_p, .list = "Constructions" },
};
static sci_form_t const ge_vec[] = {
    { .name = "Enlargement", .keys = "enlargement enlarge scale factor centre negative fractional image shape transformation", .f = en_f, .nf = 3, .calc = en_calc, .grid = &en_g,
        .note = "The corners of the shape, the scale factor and the centre (the origin O is 0, 0).|To find the scale factor or the centre: Describe the Move." },
    { .name = "Rotate a Shape", .keys = "rotate rotation turn turned clockwise anticlockwise about the origin centre image point combined invariant vertex translation", .f = en_f + 1, .nf = 3, .calc = en_calc, .grid = &en_g, .arg = 1,
        .note = "The corners of the shape and the centre (the origin O is 0, 0)." },
    GE_CALC("Describe the Move", "describe fully the single transformation translation vector rotation reflection enlargement maps invariant mirror line centre two reflections reflected then one after the other shape a b c", tr_f, tr_calc, .grid = &tr_g,
        .note = "Three corners of the shape, each with the corner it went to.|A corner that does not move is invariant: in a reflection, one on the mirror line.|Reflected twice? Type only the two mirror lines, in order."),
    GE_CALC("Column Vectors", "column vector vectors add subtract multiply top bottom draw parallel", cv_f, cv_calc, .grid = &cv_g,
        .note = "3a-2b: 3 and -2 in How many; just a is 1.|Leave empty the vector you want.|Only parallel: gives b in terms of a."),
    GE_CALC("Vectors in a and b", "vector vectors path a b in terms of midpoint point ratio side straight line prove parallel triangle quadrilateral parallelogram hexagon express", vp_f, vp_calc, .grid = &vp_g,
        .note = "A row for each vector given: OA is 1 in a.|A point on a line: three letters and the ratio. OM : MR=2 : 3 is OMR, 2, 3; a midpoint is 1, 1.|A row with letters and no numbers is what you want: MT. Three letters: are they in a straight line?|A parallelogram: its four letters in order. Opposite sides are the same vector, PQ=SR. To show one: make it the last row, with nothing else to find.|Congruent shapes: give the matching side the same vector."),
    GE_CALC("Ratio on a Line", "point points line ratio beyond extend extended between divides coordinates midpoint equally spaced straight", pl_f, pl_calc, .grid = &pl_g,
        .note = "A, B and C in order along the line. Leave empty the point you want: C is beyond B.|Equal steps: each step is one part."),
    GE_CALC("Line at Right Angles", "line perpendicular right angles parallel equation gradient through point passes", pp_f, pp_calc, .grid = &pp_g,
        .note = "Two points of the first line (or its gradient), then the point the new line goes through.|In the last row type an x or a y of the new line: the other is found.", .list = "Perpendicular Line"),
};
#define GCSE_GEO SCI_GROUP("Triangles", ge_tri), SCI_GROUP("Angles, Circle Theorems", ge_ang, .list = "Angles, Circles"), SCI_GROUP("Solids: Volume, Area", ge_sol, .list = "Solids, Volume"), \
    SCI_GROUP("Shapes and Scale", ge_shp), SCI_GROUP("Moves and Vectors", ge_vec),
