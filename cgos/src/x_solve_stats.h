/* Solve a Question's statistics that only Edexcel's list has (included by x_solve.c, after its helpers): Venn
   diagrams with letters, two-way tables, a joint probability that stays the same, expected profit, two normals at
   once, histograms and a curve fitted to one. 9MA0/31 Jun22 Q2, Q5, Jun23 Q1, Q5, Q6, Jun24 Q5, Q6 are the models. */

#define CAP "\xe6\xc4"
#define CUP "\xe6\xc3"
#define TIMES "\xa9"
#define VMAX 8              /* letters */

/* a number field: a letter as value_of() takes it (letters.h) */
static bool snum(A, int f, double *v)
{
    if(!a[f][0]) return fail("Missing Value", "Fill in the lit row", f);
    return value_of(a[f], v, f, "A number");
}
static bool sprob(A, int f, double *v)
{
    if(!snum(a, f, v)) return false;
    return *v >= 0 && *v <= 1 ? true : fail("Range ERROR", "A probability: 0 to 1", f);
}

/* "pre", a fraction n/d, "post" as a drawn row */
static expr_t *frac_row(char const *pre, char const *n, char const *d, char const *post)
{
    expr_t *e = text_row(pre);
    if(!e) return NULL;
    cursor_t c = { e, e->n };
    m2_insert_template(&c, IT_FRAC);
    m2_insert_string(&c, n); m2_right(&c);
    m2_insert_string(&c, d); m2_right(&c);
    m2_insert_string(&c, post);
    return e;
}
static void frac_line(char const *pre, char const *n, char const *d, char const *post)
{
    expr_t *e = frac_row(pre, n, d, post);
    if(e) xsi_row(e, false);
}
static void frac_answer(char const *pre, char const *n, char const *d, char const *post)
{
    expr_t *e = frac_row(pre, n, d, post);
    if(e) S->shown(NULL, e);
}
/* v = p/q with q up to 100000 */
static bool as_frac(double v, int64_t *p, int64_t *q)
{
    double x = fabs(v), h0 = 0, h1 = 1, k0 = 1, k1 = 0;
    for(int i = 0; i < 20; i++) {
        double t = floor(x + 1e-9), h = t * h1 + h0, k = t * k1 + k0;
        if(k > 1e5 || h > 1e12) return false;
        h0 = h1; h1 = h; k0 = k1; k1 = k;
        if(fabs(fabs(v) - h / k) < 1e-12 * (1 + fabs(v))) { *p = (int64_t)(v < 0 ? -h : h); *q = (int64_t)k; return true; }
        if(x - t < 1e-9) return false;
        x = 1 / (x - t);
    }
    return false;
}
/* an answer "name v": the decimal when it ends within 6 places, else the fraction and its decimal */
static void val_answer(char const *name, double v)
{
    char n[40], pre[80], ns[24], ds[24], post[40];
    int64_t p, q;
    nb(v, 10, n);
    snprintf(pre, sizeof pre, "%s", plab(name));
    if(fabs(v * 1e6 - round(v * 1e6)) < 1e-6 || !as_frac(v, &p, &q)) {
        char t[120];
        snprintf(t, sizeof t, "%s%s", pre, n);
        answer_text(t);
        return;
    }
    nb((double)p, 12, ns); nb((double)q, 12, ds); 
    snprintf(post, sizeof post, "=%s", gn(v, 4));
    frac_answer(pre, ns, ds, post);
}
/* v as text: a decimal that ends, or p/q */
static void prob_txt(double v, char *out, int size)
{
    int64_t p, q;
    if(fabs(v * 1e6 - round(v * 1e6)) < 1e-6 || !as_frac(v, &p, &q)) { num(v, 10, out, size); return; }
    snprintf(out, size, "%s/%s", gn((double)p, 12), gn((double)q, 12));
}

//--- Venn diagrams: each region a number or a letter ------------------------------------------------

/* c[0..vnu-1] the letters' coefficients, c[VMAX] the rest; the equations "sum c*letter = E[][VMAX]" reduced */
typedef struct { double c[VMAX + 1]; } lin_t;
static int vnu, vne, vsym[VMAX];
static lin_t E[VMAX + 1], reg[8];           /* reg[i]: bit 0 in A, bit 1 in B, bit 2 in C */
static double vT;                           /* all the regions' sum: 1, or how many there are */
#define VEPS 1e-9

static char const *sym_name(int s)
{
    static char b[2];
    b[0] = s < 26 ? (char)('a' + s) : s == S_X ? 'x' : s == S_R ? 'r' : s == S_C ? 'c' : s == S_N ? 'n' : '?';
    return b;
}
static lin_t l_zero(void) { lin_t z; memset(&z, 0, sizeof z); return z; }
static lin_t l_add(lin_t x, lin_t const *y, double k) { for(int i = 0; i <= VMAX; i++) x.c[i] += k * y->c[i]; return x; }
static bool l_const(lin_t const *x) { for(int i = 0; i < vnu; i++) if(fabs(x->c[i]) > VEPS) return false; return true; }

/* the rows R (n of them) reduced: false when they contradict each other; *n: how many are left */
static bool reduce_rows(lin_t *R, int *n)
{
    int r = 0;
    for(int j = 0; j < vnu && r < *n; j++) {
        int p = r;
        for(int i = r; i < *n; i++) if(fabs(R[i].c[j]) > fabs(R[p].c[j])) p = i;
        if(fabs(R[p].c[j]) < VEPS) continue;
        lin_t t = R[p]; R[p] = R[r]; R[r] = t;
        double k = R[r].c[j];
        for(int i = 0; i <= VMAX; i++) R[r].c[i] /= k;
        for(int i = 0; i < *n; i++) if(i != r && fabs(R[i].c[j]) > 0) R[i] = l_add(R[i], &R[r], -R[i].c[j]);
        r++;
    }
    for(int i = r; i < *n; i++) if(fabs(R[i].c[VMAX]) > 1e-7 * (1 + vT)) return false;
    *n = r;
    return true;
}
/* x = v joins the equations */
static bool add_eq(lin_t x, double v)
{
    x.c[VMAX] = v - x.c[VMAX];
    E[vne++] = x;
    return reduce_rows(E, &vne);
}
/* letter i's value, when the equations give it */
static bool letter_is(int i, double *v)
{
    for(int r = 0; r < vne; r++) {
        if(fabs(E[r].c[i]) < VEPS) continue;
        bool alone = true;
        for(int j = 0; j < vnu; j++) if(j != i && fabs(E[r].c[j]) > VEPS) alone = false;
        if(alone) { *v = E[r].c[VMAX] / E[r].c[i]; return true; }
    }
    return false;
}
/* x with the letters found put in; all: with every equation used, so only free letters are left */
static lin_t put_in(lin_t x, bool all)
{
    for(int i = 0; i < vnu && !all; i++) {
        double v;
        if(fabs(x.c[i]) > VEPS && letter_is(i, &v)) { x.c[VMAX] += x.c[i] * v; x.c[i] = 0; }
    }
    for(int r = 0; r < vne && all; r++) {
        int j = 0;
        while(j < vnu && fabs(E[r].c[j]) < VEPS) j++;
        double k = j < vnu ? x.c[j] : 0;
        if(fabs(k) < VEPS) continue;
        for(int i = 0; i < vnu; i++) x.c[i] -= k * E[r].c[i];
        x.c[VMAX] += k * E[r].c[VMAX];
    }
    for(int i = 0; i <= VMAX; i++) if(fabs(x.c[i]) < 1e-12) x.c[i] = 0;
    return x;
}
static void l_txt(lin_t const *x, char *out, int size)
{
    int n = 0;
    out[0] = 0;
    for(int i = 0; i <= vnu && n < size - 1; i++) {
        double k = i < vnu ? x->c[i] : x->c[VMAX];
        char t[40] = "";
        if(fabs(k) < VEPS) continue;
        if(i == vnu || fabs(fabs(k) - 1) > VEPS) prob_txt(fabs(k), t, sizeof t);
        n += snprintf(out + n, size - n, "%s%s%s", k < 0 ? "-" : n ? "+" : "", t, i < vnu ? sym_name(vsym[i]) : "");
    }
    if(!out[0]) snprintf(out, size, "0");
}

/* the region fields and their letters. false: *f and why are set */
static bool reg_read(A, int field, int r)
{
    reg[r] = l_zero();
    if(!a[field][0]) return true;
    bool ok = true;
    cas_reset();
    cx e = parse(a[field], field, &ok);
    if(!ok) return false;
    double sv[S_COUNT];
    int at[VMAX], n = 0;
    for(int s = 0; s < S_F0; s++) {
        if(s == S_PI || s == S_E || c_free_of(e, s)) continue;
        if(*sym_name(s) == '?') return fail("Can't Solve", "Use letters such as p, q, r", field);
        int i = 0;
        while(i < vnu && vsym[i] != s) i++;
        if(i == vnu) { if(vnu == VMAX) return fail("Can't Solve", "Too many letters", field); vsym[vnu++] = s; }
        if(n < VMAX) at[n++] = i;
    }
    for(int s = 0; s < S_COUNT; s++) sv[s] = 0;
    double k0 = cas_eval(e, sv), chk = k0;
    for(int j = 0; j < n; j++) {
        sv[vsym[at[j]]] = 1;
        reg[r].c[at[j]] = cas_eval(e, sv) - k0;
        sv[vsym[at[j]]] = 0;
    }
    reg[r].c[VMAX] = k0;
    for(int j = 0; j < n; j++) { sv[vsym[at[j]]] = 0.3 + 0.17 * j; chk += (0.3 + 0.17 * j) * reg[r].c[at[j]]; }
    if(!isfinite(k0) || !isfinite(chk) || fabs(cas_eval(e, sv) - chk) > 1e-9 * (1 + fabs(chk)))
        return fail("Can't Solve", "A number, a letter, or a sum such as p+0.1", field);
    if(!n && k0 < 0) return fail("Range ERROR", "A region can't be negative", field);
    return true;
}

/* events as sets of regions (a bit each) */
enum { EV_A = 0xaa, EV_B = 0xcc, EV_C = 0xf0 };
static lin_t ev_sum(int set) { lin_t x = l_zero(); for(int i = 0; i < 8; i++) if(set >> i & 1) x = l_add(x, &reg[i], 1); return x; }
/* x_eqx_stats.h's VQ list, in order: the event X, given Y (0xff: everything) */
typedef struct { uint8_t x, y; char const *t, *joint, *given; } vq_t;
static vq_t const vq0[18] = {
    { 0, 0, "", "", "" }, { EV_A, 0xff, "P(A)", "", "" }, { EV_B, 0xff, "P(B)", "", "" }, { EV_C, 0xff, "P(C)", "", "" },
    { EV_A | EV_B, 0xff, "P(A" CUP "B)", "", "" }, { EV_A | EV_B | EV_C, 0xff, "P(A" CUP "B" CUP "C)", "", "" },
#define VC(X, Y, x, y) { X, Y, "P(" x "|" y ")", "P(" x CAP y ")", "P(" y ")" }, { Y, X, "P(" y "|" x ")", "P(" y CAP x ")", "P(" x ")" }, \
        { X, 0xff & ~Y, "P(" x "|" y "')", "P(" x CAP y "')", "P(" y "')" }, { Y, 0xff & ~X, "P(" y "|" x "')", "P(" y CAP x "')", "P(" x "')" }
    VC(EV_A, EV_B, "A", "B"), VC(EV_A, EV_C, "A", "C"), VC(EV_B, EV_C, "B", "C"),
};
#define VQN 35
/* after them the same with "not" before the event: not B, given C (9MA0/31 Oct20 Q1d) */
static __attribute__((noinline)) vq_t const *vq_of(int k)
{
    static vq_t r;
    static char t[2][24];
    if(k < 18) return &vq0[k];
    r = vq0[k - 17];
    for(int i = 0; i < 2; i++) {
        char const *s = i ? r.joint : r.t;
        if(k == 21 || k == 22) snprintf(t[i], sizeof t[i], "P((%s')", s + 2);        /* P((AuB)') */
        else snprintf(t[i], sizeof t[i], "%.3s'%s", s, *s ? s + 3 : "");
    }
    r.x = ~r.x;
    r.t = t[0]; r.joint = t[1];
    return &r;
}
#define vq(k) (*vq_of(k))
static bool vq_c(int k) { if(k > 17) k -= 17; return k == 3 || k == 5 || k > 9; }       /* it needs C */

/* every corner of what the letters can be (each region 0 or more): f is called with the letters' values */
static int corners(void (*f)(double const *u, void *), void *ctx)
{
    int found = 0, d = vnu - vne;
    for(int m = 0; m < 256; m++) {
        int bits = 0;
        for(int i = 0; i < 8; i++) bits += m >> i & 1;
        if(bits != d) continue;
        lin_t R[2 * VMAX + 1];
        int n = vne;
        memcpy(R, E, vne * sizeof *R);
        for(int i = 0; i < 8; i++) if(m >> i & 1) { R[n] = reg[i]; R[n].c[VMAX] = -reg[i].c[VMAX]; n++; }
        if(!reduce_rows(R, &n) || n != vnu) continue;
        double u[VMAX];
        for(int i = 0; i < vnu; i++) u[i] = fabs(R[i].c[VMAX]) < 1e-12 ? 0 : R[i].c[VMAX];
        bool in = true;
        for(int i = 0; i < 8; i++) {
            double v = reg[i].c[VMAX];
            for(int j = 0; j < vnu; j++) v += reg[i].c[j] * u[j];
            if(v < -1e-9 * (1 + vT)) in = false;
        }
        if(!in) continue;
        found++;
        if(f) f(u, ctx);
    }
    return found;
}
typedef struct { lin_t n, d; double lo, hi, ulo[VMAX], uhi[VMAX]; int k; bool zero; } ext_t;
static void ext_at(double const *u, void *ctx)
{
    ext_t *x = ctx;
    double n = x->n.c[VMAX], d = x->d.c[VMAX];
    for(int i = 0; i < vnu; i++) { n += x->n.c[i] * u[i]; d += x->d.c[i] * u[i]; }
    if(d < 1e-12) { x->zero = true; return; }
    double v = n / d;
    if(!x->k || v < x->lo - 1e-12) { x->lo = v; memcpy(x->ulo, u, sizeof x->ulo); }
    if(!x->k || v > x->hi + 1e-12) { x->hi = v; memcpy(x->uhi, u, sizeof x->uhi); }
    x->k++;
}
/* "q=0.22, r=0": the letters not found */
static void at_txt(double const *u, char *out, int size)
{
    int n = 0;
    out[0] = 0;
    for(int i = 0; i < vnu && n < size - 1; i++) {
        double v;
        char t[40];
        if(letter_is(i, &v)) continue;
        prob_txt(u[i], t, sizeof t);
        n += snprintf(out + n, size - n, "%s%s=%s", n ? ", " : "", sym_name(vsym[i]), t);
    }
}
/* rows for the letters an equation has just given; was: those already known */
static void say_found(bool *was)
{
    for(int i = 0; i < vnu; i++) {
        double v;
        char n[40];
        if(was[i] || !letter_is(i, &v)) continue;
        was[i] = true;
        prob_txt(v, n, sizeof n);
        sy("so %s=%s", sym_name(vsym[i]), n);
    }
}
static bool venn_clash(int f)
{
    return fail("Math ERROR", "These values don't fit together", f);
}

/* x_eqx.c's EVENTS list: event k as a set of regions, and its name with the circles' own letters. 0: none named */
static int ev_of(int k, char const *a, char const *b, char const *c, char *name, int size)
{
    static uint8_t const set[3] = { EV_A, EV_B, EV_C }, pr[9][2] = { { 0, 1 }, { 0, 2 }, { 1, 2 }, { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 2 }, { 2, 0 }, { 2, 1 } };
    char const *n[3] = { a, b, c };
    if(k < 1 || k > 21) return 0;
    if(k <= 6) { k--; snprintf(name, size, "%s%s", n[k % 3], k > 2 ? "'" : ""); return k > 2 ? 0xff & ~set[k - 3] : set[k]; }
    int g = k < 10 ? 0 : k < 16 ? 1 : k < 19 ? 2 : 3;       /* and, and not, or, neither */
    uint8_t const *p = pr[g < 2 ? k - 7 : g == 2 ? k - 16 : k - 19];
    int x = set[p[0]], y = set[p[1]];
    snprintf(name, size, g == 3 ? "%s'" CAP "%s'" : g == 2 ? "%s" CUP "%s" : g ? "%s" CAP "%s'" : "%s" CAP "%s", n[p[0]], n[p[1]]);
    return g == 0 ? x & y : g == 1 ? x & ~y : g == 2 ? x | y : 0xff & ~(x | y);
}
static bool ev_has_c(int k) { return k == 3 || k == 6 || k == 8 || k == 9 || k == 11 || (k > 12 && k < 16) || k == 17 || k == 18 || k > 19; }
/* are the two named events independent? r: the eight regions as probabilities. The names are in every line: which two were tested */
static void ev_test(double const *r, int sx, char const *nx, int yr, char const *ny)
{
    double px = 0, py = 0, pb = 0;
    char t[200], b1[40], b2[40], b3[40], b[48];
    bool bx = strstr(nx, CAP) || strstr(nx, CUP), by = strstr(ny, CAP) || strstr(ny, CUP);
    for(int i = 0; i < 8; i++) { if(sx >> i & 1) px += r[i]; if(yr >> i & 1) py += r[i]; if((sx & yr) >> i & 1) pb += r[i]; }
    snprintf(t, sizeof t, "Independent? %s, %s", nx, ny); head(t);
    for(int k = 0; k < 2; k++) {                    /* each from its regions: P(B and not A)=0.12+0.36=0.48 */
        int s = k ? yr : sx, n = snprintf(t, sizeof t, "P(%s)=", k ? ny : nx), m = 0;
        double p = k ? py : px;
        for(int i = 0; i < 8; i++) if((s >> i & 1) && r[i] > 1e-12) { prob_txt(r[i], b1, sizeof b1); n += snprintf(t + n, sizeof t - n, "%s%s", m++ ? "+" : "", b1); if(n > 150) break; }
        prob_txt(p, b1, sizeof b1);
        if(m > 1) snprintf(t + n, sizeof t - n, "=%s", b1); else if(!m) snprintf(t + n, sizeof t - n, "0");
        line(t, false);
        an("P(%s)=%s", k ? ny : nx, b1);
    }
    prob_txt(px, b1, sizeof b1); prob_txt(py, b2, sizeof b2); prob_txt(px * py, b3, sizeof b3);
    sy("P(%s)" TIMES "P(%s)=%s" TIMES "%s=%s", nx, ny, b1, b2, b3);
    snprintf(b, sizeof b, "P(%s%s%s" CAP "%s%s%s)", bx ? "(" : "", nx, bx ? ")" : "", by ? "(" : "", ny, by ? ")" : "");
    prob_txt(pb, b1, sizeof b1);
    bool is = fabs(px * py - pb) < 1e-9;
    sy("%s=%s: %s", b, b1, is ? "equal, so independent" : "not equal, so not independent");
    snprintf(t, sizeof t, "%s=%s", b, b1); answer_text(t);
    if(pb < 1e-12) line("No overlap: they are mutually exclusive", false);
    snprintf(t, sizeof t, "%s and %s:", nx, ny); answer_text(t);          /* (two rows: the verdict stays on the screen) */
    answer_text(is ? "independent" : "not independent");
}
#define EV_PART "For a part of a circle: name it in Test event 1, 2"

static bool t_venn(A, uint8_t const *ch)
{
    static uint8_t const at[8] = { 1, 2, 4, 3, 5, 6, 7, 0 };        /* the fields' regions */
    static struct { uint8_t x, y; char const *t, *x1, *y1, *b; } const ind[4] = { { 0, 0, "", "", "", "" },
        { EV_A, EV_B, "A,B", "P(A)", "P(B)", "P(A" CAP "B)" }, { EV_A, EV_C, "A,C", "P(A)", "P(C)", "P(A" CAP "C)" },
        { EV_B, EV_C, "B,C", "P(B)", "P(C)", "P(B" CAP "C)" } };
    char t[200], x1[90], x2[90], x3[90], Ts[24];
    bool was[VMAX] = { 0 }, C = false;
    vnu = vne = 0;
    vT = 1;
    if(a[8][0]) { if(!snum(a, 8, &vT)) return false; if(!(vT > 0)) return fail("Range ERROR", "Total: more than 0", 8); }
    for(int i = 0; i < 8; i++) if(!reg_read(a, i, at[i])) return false;
    for(int i = 0; i < 8; i++) if((at[i] & 4) && a[i][0]) C = true;
    int in = ch[9] & 3, g[2] = { ch[10], ch[12] }, q = ch[14];
    double gv[2] = { 0, 0 };
    for(int k = 0; k < 2; k++) {
        if(g[k] >= VQN) g[k] = 0;
        if(!g[k]) { if(a[11 + 2 * k][0]) return fail("Missing Value", "Given: pick what this is", 10 + 2 * k); continue; }
        if(!sprob(a, 11 + 2 * k, &gv[k])) return false;
    }
    if(!C && (in > 1 || vq_c(q) || vq_c(g[0]) || vq_c(g[1])))
        return fail("Missing Value", "C has no regions: fill them in", 2);
    char n1_[24], n2_[24];
    int e1 = ev_of(ch[15], "A", "B", "C", n1_, sizeof n1_), e2 = ev_of(ch[16], "A", "B", "C", n2_, sizeof n2_);
    if(!e1 != !e2) return fail("Missing Value", "Name both events to test", e1 ? 16 : 15);
    if(e1 && !C && (ev_has_c(ch[15]) || ev_has_c(ch[16]))) return fail("Missing Value", "C has no regions: fill them in", 2);
    prob_txt(vT, Ts, sizeof Ts);
    lin_t all = ev_sum(0xff);
    if(!vnu && fabs(all.c[VMAX] - vT) > 1e-7 * vT) {
        static char why[80];
        prob_txt(all.c[VMAX], x1, sizeof x1);
        snprintf(why, sizeof why, "The regions add to %s, not %s: put a letter (p) in the one not known", x1, Ts);
        return fail("Math ERROR", why, 0);
    }
    /* the circles, as they stand */
    head("Add the regions in each circle");
    for(int k = 1; k <= (C ? 3 : 2); k++) {
        lin_t s = ev_sum(vq(k).x);
        l_txt(&s, x1, sizeof x1);
        char pre[24];
        snprintf(pre, sizeof pre, "%s=", vq(k).t);
        if(vT != 1) { frac_line(pre, x1, Ts, ""); char pl[30]; snprintf(pl, sizeof pl, "%s", plab(pre)); frac_answer(pl, x1, Ts, ""); }
        else { sa("%s%s", pre, x1); }
    }
    for(int k = 1; k <= (C ? 3 : 1); k++) {
        bool apart = true;
        for(int i = 0; i < 8; i++) if((ind[k].x & ind[k].y) >> i & 1) { lin_t z = reg[i]; if(!l_const(&z) || fabs(z.c[VMAX]) > VEPS) apart = false; }
        if(apart) { sy("%s: no overlap, mutually exclusive", ind[k].t); }
    }
    next_part();
    /* the equations: independence as soon as it is linear, the total, the two givens, then again */
    if(vnu) head("Find the letters");
    bool ind_done = !in || !vnu, quad = false;
    double root[2];
    int nroot = 0;
    for(int step = 0; step < 6 && vnu; step++) {
        if(step == 1) {
            lin_t s = put_in(all, false);
            if(!l_const(&s)) { l_txt(&s, x1, sizeof x1); sy("All add to %s: %s=%s", Ts, x1, Ts); }
            if(!add_eq(all, vT)) return venn_clash(-1);
            lin_t left = s;
            double kv = vT - left.c[VMAX];
            left.c[VMAX] = 0;
            if(!l_const(&s)) { l_txt(&left, x1, sizeof x1); prob_txt(kv, x2, sizeof x2); if(strlen(x1) > 1) { sy("%s=%s", x1, x2); } }
            say_found(was);
            continue;
        }
        if(step == 2 || step == 3) {
            int k = step - 2;
            if(!g[k]) continue;
            lin_t n = ev_sum(vq(g[k]).x & vq(g[k]).y), d = ev_sum(vq(g[k]).y), n1 = put_in(n, false), d1 = put_in(d, false), e;
            if(vq(g[k]).y == 0xff) { d = d1 = l_zero(); d.c[VMAX] = d1.c[VMAX] = vT; }
            l_txt(&n1, x1, sizeof x1); l_txt(&d1, x2, sizeof x2); prob_txt(gv[k], x3, sizeof x3);
            char pre[24], post[60];
            snprintf(pre, sizeof pre, "%s=", vq(g[k]).t); snprintf(post, sizeof post, "=%s", x3);
            if(vq(g[k]).y != 0xff) frac_line(pre, vq(g[k]).joint, vq(g[k]).given, "");
            if(vq(g[k]).y == 0xff && vT == 1) { sy("%s%s%s", pre, x1, post); }
            else frac_line(pre, x1, x2, post);
            e = l_add(n, &d, -gv[k]);
            if(!add_eq(e, 0)) return venn_clash(11 + 2 * k);
            say_found(was);
            continue;
        }
        if(ind_done) continue;
        lin_t X = ev_sum(ind[in].x), Y = ev_sum(ind[in].y), J = ev_sum(ind[in].x & ind[in].y);
        lin_t Xa = put_in(X, step > 0), Ya = put_in(Y, step > 0), Ja = put_in(J, step > 0);
        lin_t *cn = l_const(&Xa) ? &Xa : l_const(&Ya) ? &Ya : NULL;
        if(!cn && step < 5) continue;
        lin_t Xs = put_in(X, false), Ys = put_in(Y, false), Js = put_in(J, false);
        if(!cn && vnu - vne != 1) return fail("Can't Solve", "Not enough given to use Independent", 9);
        sy("%s independent: %s" TIMES "%s=%s", ind[in].t, ind[in].x1, ind[in].y1, ind[in].b);
        l_txt(&Xs, x1, sizeof x1); l_txt(&Ys, x2, sizeof x2); l_txt(&Js, x3, sizeof x3);
        if(vT == 1) sy("(%s)" TIMES "(%s)=%s", x1, x2, x3);
        else sy("(%s)/%s" TIMES "(%s)/%s=(%s)/%s", x1, Ts, x2, Ts, x3, Ts);
        ind_done = true;
        if(cn) {
            lin_t *o = cn == &Xa ? &Y : &X, e = l_zero();
            e = l_add(e, o, cn->c[VMAX] / vT);
            e = l_add(e, &J, -1);
            if(!add_eq(e, 0)) return venn_clash(9);
            say_found(was);
            continue;
        }
        /* one letter left, squared: x0+x1u times y0+y1u = T(j0+j1u) */
        int u = 0;
        double dummy;
        while(u < vnu - 1 && (letter_is(u, &dummy) || (fabs(Xa.c[u]) < VEPS && fabs(Ya.c[u]) < VEPS))) u++;
        double qa = Xa.c[u] * Ya.c[u], qb = Xa.c[u] * Ya.c[VMAX] + Xa.c[VMAX] * Ya.c[u] - vT * Ja.c[u], qc = Xa.c[VMAX] * Ya.c[VMAX] - vT * Ja.c[VMAX];
        double D = qb * qb - 4 * qa * qc;
        if(fabs(qa) < VEPS || D < -1e-12) return venn_clash(9);
        D = D > 0 ? sqrt(D) : 0;
        lin_t save[VMAX + 1];
        char both[2][60];
        int ns = vne;
        memcpy(save, E, sizeof save);
        for(int k = 0; k < (D > 1e-9 ? 2 : 1); k++) {
            double v = (-qb + (k ? D : -D)) / (2 * qa);
            lin_t one = l_zero();
            one.c[u] = 1;
            memcpy(E, save, sizeof save);
            vne = ns;
            bool fits = add_eq(one, v) && corners(NULL, NULL);
            int len = 0;
            for(int i = 0; i < vnu; i++) {          /* every letter this root gives */
                double w;
                if(was[i] || !letter_is(i, &w)) continue;
                prob_txt(w, x1, sizeof x1);
                if(len < 40) len += snprintf(x2 + len, sizeof x2 - len, "%s%s=%s", len ? ", " : "", sym_name(vsym[i]), x1);
            }
            if(fits) { snprintf(both[nroot], sizeof both[0], "%s", x2); root[nroot++] = v; }
            sy("%s%s", x2, fits ? "" : ": not possible");
        }
        if(!nroot) return venn_clash(9);
        lin_t one = l_zero();
        one.c[u] = 1;
        memcpy(E, save, sizeof save);
        vne = ns;
        if(nroot == 2) {
            answer_p(both[0]);
            snprintf(t, sizeof t, "or %s", both[1]); answer_text(t);
            quad = true;
        }
        else { add_eq(one, root[0]); say_found(was); }
    }
    if(quad) {                      /* (two answers: the question's other facts choose) */
        if(e1) { line("Two answers: put the right one in the regions, then test", false); answer_text("Then test the events"); }
        return true;
    }
    if(!corners(NULL, NULL)) return venn_clash(-1);
    if(vnu) {
        lin_t s = put_in(all, false);
        for(int i = 0; i < vnu; i++) {
            double v;
            char nm[8];
            snprintf(nm, sizeof nm, "%s=", sym_name(vsym[i]));
            if(letter_is(i, &v)) val_answer(nm, v);
        }
        if(!l_const(&s)) {
            prob_txt(vT - s.c[VMAX], x2, sizeof x2);
            s.c[VMAX] = 0;
            l_txt(&s, x1, sizeof x1);
            snprintf(t, sizeof t, "%s=%s", x1, x2);
            answer_p(t);
        }
        next_part();
    }
    if(q) {
        ext_t x = { 0 };
        x.n = ev_sum(vq(q).x & vq(q).y);
        x.d = ev_sum(vq(q).y);
        bool cond = vq(q).y != 0xff;
        lin_t n1 = put_in(x.n, false), d1 = put_in(x.d, false), d2 = put_in(x.d, true);
        if(!cond) { d1 = d2 = l_zero(); d1.c[VMAX] = d2.c[VMAX] = vT; }
        head(vq(q).t);
        char pre[30], post[60] = "";
        snprintf(pre, sizeof pre, "%s=", vq(q).t);
        if(cond) frac_line(pre, vq(q).joint, vq(q).given, "");
        l_txt(&n1, x1, sizeof x1); l_txt(&d1, x2, sizeof x2);
        if(!corners(ext_at, &x) || !x.k || x.zero) return fail("Math ERROR", "The part after 'given' can be 0", 14);
        if(!l_const(&d1) && l_const(&d2)) {
            prob_txt(d2.c[VMAX], x3, sizeof x3);
            frac_line(pre, x1, x2, "");
            sy("%s=%s", x2, x3);
            snprintf(x2, sizeof x2, "%s", x3);
        }
        if(x.hi - x.lo < 1e-10) {
            prob_txt(x.hi, x3, sizeof x3);
            snprintf(post, sizeof post, "=%s", x3);
            if(cond || vT != 1) frac_line(pre, x1, x2, post);
            else { sy("%s%s", pre, x1); }
            val_answer(pre, x.hi);
        }
        else {
            if(cond || vT != 1) frac_line(pre, x1, x2, "");
            for(int k = 0; k < 2; k++) {
                at_txt(k ? x.ulo : x.uhi, x1, sizeof x1);
                prob_txt(k ? x.lo : x.hi, x2, sizeof x2);
                sy("%s when %s: %s", k ? "Least" : "Greatest", x1, x2);
                snprintf(t, sizeof t, "%s %s", k ? "Min" : "Max", pre);      /* (short: the answer fits the screen) */
                val_answer(t, k ? x.lo : x.hi);
            }
        }
        next_part();
    }
    if(e1) {                        /* the two events the question names (9MA0/31 Oct21 Q4d: S and not E, with G) */
        double r[8];
        if(vne != vnu) return fail("Can't Solve", "Test events: a letter is still not\nknown. Give one more fact", 15);
        for(int i = 0; i < 8; i++) { lin_t z = put_in(reg[i], true); r[i] = z.c[VMAX] / vT; }
        ev_test(r, e1, n1_, e2, n2_);
        return true;
    }
    /* nothing said about independence: tested, where the regions are known */
    if(!in && vne == vnu) {
        head("Independent?");
        for(int k = 1; k <= (C ? 3 : 1); k++) {
            lin_t X = ev_sum(ind[k].x), Y = ev_sum(ind[k].y), J = ev_sum(ind[k].x & ind[k].y);
            X = put_in(X, true); Y = put_in(Y, true); J = put_in(J, true);
            double p = X.c[VMAX] / vT * Y.c[VMAX] / vT, j = J.c[VMAX] / vT;
            bool is = fabs(p - j) < 1e-9;
            prob_txt(X.c[VMAX] / vT, x1, sizeof x1); prob_txt(Y.c[VMAX] / vT, x2, sizeof x2); prob_txt(p, x3, sizeof x3);
            sy("%s" TIMES "%s=%s" TIMES "%s=%s", ind[k].x1, ind[k].y1, x1, x2, x3);
            prob_txt(j, x1, sizeof x1);
            sy("%s=%s: %s", ind[k].b, x1, is ? "equal, independent" : "not equal, not independent");
            an("%s %sindependent", ind[k].t, is ? "" : "not ");
        }
        line(EV_PART, false);
        answer_text("A part? Test event 1");
    }
    return true;
}

/* Two events, what the rules above do not reach (Edexcel): the four regions from every given by the same equations.
   u: only A, both, only B, neither. True when P(A), P(B), P(A and B) all follow */
static bool two_solve(double const *P, double const *X, bool *clash)
{
    static struct { uint8_t n, d; } const giv[11] = { { 3, 15 }, { 6, 15 }, { 2, 15 }, { 7, 15 }, { 2, 6 }, { 2, 3 }, { 1, 9 }, { 4, 12 }, { 1, 15 }, { 4, 15 }, { 8, 15 } };
    vnu = 4;
    vne = 0;
    vT = 1;
    for(int i = 0; i < 8; i++) { reg[i] = l_zero(); if(i < 4) reg[i].c[i] = 1; }
    lin_t s = l_zero();
    for(int i = 0; i < 4; i++) s.c[i] = 1;
    *clash = !add_eq(s, 1);
    for(int k = 0; k < 11 && !*clash; k++) {
        double v = k < 6 ? P[k] : X[k - 6];
        if(isnan(v)) continue;
        lin_t e = l_zero();
        for(int i = 0; i < 4; i++) e.c[i] = (giv[k].n >> i & 1) - v * (giv[k].d >> i & 1);
        if(!add_eq(e, 0)) *clash = true;
    }
    if(!*clash && !corners(NULL, NULL)) *clash = true;
    return !*clash && vne == vnu;
}

/* two_solve's P(A), P(B), P(A and B): the least and greatest each can be */
static void range3(double const *u, void *ctx)
{
    double (*r)[3] = ctx, v[3] = { u[0] + u[1], u[1] + u[2], u[1] };
    for(int i = 0; i < 3; i++) { r[0][i] = fmin(r[0][i], v[i]); r[1][i] = fmax(r[1][i], v[i]); }
}
static int corner_range(double *lo, double *hi)
{
    double r[2][3] = { { 9, 9, 9 }, { -9, -9, -9 } };
    int k = corners(range3, r);
    memcpy(lo, r[0], sizeof r[0]);
    memcpy(hi, r[1], sizeof r[1]);
    return k;
}
static cx val_cx(double v)
{
    int64_t p, q;
    return as_frac(v, &p, &q) ? c_rat(p, q) : c_flt(v);
}
/* how two_solve got there: each given as an equation in the regions, then the values that fit them all */
static void two_lines(double const *P, double const *X, double const *v)
{
    static char const *const eq[11] = { "a+b=", "b+c=", "b=", "a+b+c=", "b=%s(b+c)", "b=%s(a+b)", "a=%s(a+d)", "c=%s(c+d)", "a=", "c=", "d=" };
    char n[40], m[3][40];
    cas_work_reset();
    line("Only A: a, both: b, only B: c, neither: d", false);
    for(int k = 0; k < 11; k++) {
        double g = k < 6 ? P[k] : X[k - 6];
        if(isnan(g)) continue;
        prob_txt(g, n, sizeof n);
        if(strchr(eq[k], '%')) sy(eq[k], n);
        else sy("%s%s", eq[k], n);
    }
    line("a+b+c+d=1", false);
    for(int i = 0; i < 3; i++) prob_txt(v[i], m[i], sizeof m[i]);
    sy("Solved: P(A)=%s, P(B)=%s, P(A" CAP "B)=%s", m[0], m[1], m[2]);
}

//--- A two-way table, and a percentage of each row as a third circle ---------------------------------

static bool t_table(A, uint8_t const *ch)
{
    double n[4][2], pc[4], tot = 0, colA = 0, reg8[8] = { 0 };      /* reg8: bit 0 the row, bit 1 column A, bit 2 the percentage */
    int rows = 0, f = ch[12] & 3;
    bool three = false;
    for(int r = 0; r < 4; r++) {
        int k = 3 * r;
        if(!a[k][0] && !a[k + 1][0] && !a[k + 2][0]) { n[r][0] = n[r][1] = pc[r] = 0; continue; }
        if(!snum(a, k, &n[r][0]) || !snum(a, k + 1, &n[r][1])) return false;
        if(n[r][0] < 0 || n[r][1] < 0) return fail("Range ERROR", "How many: 0 or more", k);
        pc[r] = -1;
        if(a[k + 2][0]) {
            if(!snum(a, k + 2, &pc[r])) return false;
            if(!(pc[r] == 0 || (pc[r] >= 1 && pc[r] <= 100))) return fail("Range ERROR", "In %: 30 and not 0.3", k + 2);
            three = true;
        }
        rows |= 1 << r;
        tot += n[r][0] + n[r][1];
        colA += n[r][0];
    }
    if(!(rows >> f & 1)) return fail("Missing Value", "The circle's row is empty", 12);
    if(!(tot > 0)) return fail("Range ERROR", "The table is empty", 0);
    for(int r = 0; r < 4; r++) if(three && (rows >> r & 1) && pc[r] < 0) return fail("Missing Value", "Fill in every row's %, or none", 3 * r + 2);
    char t[240], u[60], v[60], w[60], Ts[30], R[8];
    snprintf(R, sizeof R, "Row %d", f + 1);
    nb(tot, 10, Ts);
    head("Totals");
    snprintf(t, sizeof t, "Everyone: %s", Ts); line(t, false);
    double nf = n[f][0] + n[f][1];
    char pre[40], post[30];
#define PROB(name, cnt, of) do { char c_[30], o_[30]; nb(cnt, 10, c_); nb(of, 10, o_); \
        nb((cnt) / (of), 4, u); snprintf(post, sizeof post, "=%s", u); \
        snprintf(pre, sizeof pre, "%s=", name); frac_line(pre, c_, o_, post); \
        char l_[60]; snprintf(l_, sizeof l_, "%s", plab(pre)); frac_answer(l_, c_, o_, post); } while(0)
    snprintf(w, sizeof w, "P(%s)", R); PROB(w, nf, tot);
    PROB("P(A)", colA, tot);
    next_part();
    /* each region: its sum from the rows, as it is worked out */
    head("The regions");
    if(three) line("H: the ones in the percentage", false);
    for(int k = 7; k >= 0; k--) {
        bool inF = k & 1, inA = k & 2, inH = k & 4;
        if(inH && !three) continue;
        int len = 0;
        t[0] = 0;
        double s = 0;
        for(int r = 0; r < 4; r++) {
            if(!(rows >> r & 1) || (r == f) != inF) continue;
            double c = n[r][inA ? 0 : 1], p = three ? (inH ? pc[r] : 100 - pc[r]) : 100;
            s += c * p / 100;
            nb(c, 10, u); nb(p / 100, 10, v);
            if(len < (int)sizeof t - 40) len += three ? snprintf(t + len, sizeof t - len, "%s%s" TIMES "%s", len ? "+" : "", u, v) : snprintf(t + len, sizeof t - len, "%s%s", len ? "+" : "", u);
        }
        reg8[k] = s;
        nb(s, 10, v);
        char nm[60];
        if(k == 7) snprintf(nm, sizeof nm, "H, %s and A", R);
        else if(!k) snprintf(nm, sizeof nm, "Outside");
        else {
            int in = inF + inA + inH;
            snprintf(nm, sizeof nm, "%s%s%s%s%s%s", in == 1 ? "Only " : "", inH ? "H" : "", inH && (inF || inA) ? " and " : "", inF ? R : "", inF && inA ? " and " : "", inA ? "A" : "");
            if(in == 2 && three) strncat(nm, " only", sizeof nm - strlen(nm) - 1);
        }
        char full[320];
        sy("%s: %s=%s", nm, t[0] ? t : "0", v);
        if(k == 7) snprintf(nm, sizeof nm, "All three");
        else if(inH + inF + inA == 2 && three) snprintf(nm, sizeof nm, "%s%s%s only", inH ? "H, " : "", inF ? R : "A", inF && inA ? ", A" : "");
        snprintf(full, sizeof full, "%s: %s", nm, v);
        answer_p(full);
    }
    for(int k = 0; k < 8; k++) if(fabs(reg8[k] - round(reg8[k])) > 1e-6) { line("(Not whole numbers: check the table)", false); break; }
    part_head("Probabilities from the regions");
    snprintf(w, sizeof w, "P(%s" CAP "A')", R); PROB(w, n[f][1], tot);
    snprintf(w, sizeof w, "P(A" CAP "%s')", R); PROB(w, colA - n[f][0], tot);
    snprintf(w, sizeof w, "P(A'" CAP "%s')", R); PROB(w, tot - colA - nf + n[f][0], tot);
    if(colA > 0) { snprintf(w, sizeof w, "P(%s|A)", R); PROB(w, n[f][0], colA); }
    if(nf > 0) { snprintf(w, sizeof w, "P(A|%s)", R); PROB(w, n[f][0], nf); }
    if(three) {
        double nh = reg8[4] + reg8[5] + reg8[6] + reg8[7];
        PROB("P(H)", nh, tot);
        PROB("P((H" CUP "A)')", reg8[0] + reg8[1], tot);
        snprintf(w, sizeof w, "P((H" CUP "%s)')", R); PROB(w, reg8[0] + reg8[2], tot);
        if(nh > 0) {
            snprintf(w, sizeof w, "P(%s|H)", R); PROB(w, reg8[5] + reg8[7], nh);
            PROB("P(A|H)", reg8[6] + reg8[7], nh);
        }
    }
#undef PROB
    return true;
}

//--- P(S|X=x) a rule in x, P(S and X=x) the same for every x ------------------------------------------

/* g times the letter K: "k/50" when g is one over a whole number */
static void rule_txt(double g, char const *K, char *out, int size)
{
    double d = round(1 / g);
    char n[40];
    if(d >= 1 && fabs(g * d - 1) < 1e-12) { nb(d, 10, n); snprintf(out, size, d > 1 ? "%s/%s" : "%s", K, n); }
    else { prob_txt(g, n, sizeof n); snprintf(out, size, "%s" TIMES "%s", K, n); }
}

static bool t_joint(A)
{
    double x[6], g[6], sum = 0, tx, tp;
    int n = 0;
    while(n < 6 && a[n][0]) { if(!snum(a, n, &x[n])) return false; n++; }
    for(int i = n; i < 6; i++) if(a[i][0]) return fail("Missing Value", "Fill in the x values in order", n);
    if(n < 2) return fail("Missing Value", "Fill in two or more x values", n);
    /* (every number before the rule is read: reading one empties the CAS's store) */
    if(!a[7][0] != !a[8][0]) return fail("Missing Value", "Fill in both, or neither", a[7][0] ? 8 : 7);
    if(a[7][0] && (!snum(a, 7, &tx) || !sprob(a, 8, &tp))) return false;
    bool ok = true;
    cas_reset();
    cx r = parse(a[6], 6, &ok);
    if(!ok) return false;
    int ks = -1;
    for(int s = 0; s < S_F0; s++) {
        if(s == S_X || s == S_PI || s == S_E || c_free_of(r, s)) continue;
        if(ks >= 0) return fail("Can't Solve", "One letter besides x, e.g. k/x", 6);
        ks = s;
    }
    if(ks < 0 || *sym_name(ks) == '?') return fail("Can't Solve", "Write it with its letter, e.g. k/x", 6);
    for(int i = 0; i < n; i++) {
        g[i] = ev_at(r, S_X, x[i], ks, 1);
        if(!(g[i] > 0) || !isfinite(g[i]) || fabs(ev_at(r, S_X, x[i], ks, 2) - 2 * g[i]) > 1e-9 * g[i] || fabs(ev_at(r, S_X, x[i], ks, 0)) > 1e-12)
            return fail("Can't Solve", "It must be the letter times (or over) something in x", 6);
        sum += 1 / g[i];
    }
    char t[200], u[50], v[50], K[4], post[80], pr[40];
    snprintf(K, sizeof K, "%s", sym_name(ks));
    static char const *const nm = "abcdef";
    head("The same product for every x");
    line("P(S" CAP "X=x)=P(S|X=x)" TIMES "P(X=x)", false);
    sy("a, b, c%s: P(X=x) in the table's order", n > 3 ? ", ..." : "");
    for(int i = 1; i < n; i++) {                        /* b k/50 = c k/80, so c = 8/5 b */
        char p1[40], p2[40];
        rule_txt(g[i - 1], K, u, sizeof u); rule_txt(g[i], K, v, sizeof v);
        snprintf(p1, sizeof p1, "%c" TIMES "%s", nm[i - 1], u); snprintf(p2, sizeof p2, "%c" TIMES "%s", nm[i], v);
        sy("%s=%s", p1, p2);
        int64_t p, q;
        double k = g[i - 1] / g[i];
        char pre[8], ns[24], ds[24], pos[8];
        snprintf(pre, sizeof pre, "%c=", nm[i]); snprintf(pos, sizeof pos, "%c", nm[i - 1]);
        if(as_frac(k, &p, &q) && q > 1) {
            nb((double)p, 12, ns); nb((double)q, 12, ds);
            frac_line(pre, ns, ds, pos);
            char pl[20]; snprintf(pl, sizeof pl, "%s", plab(pre));
            frac_answer(pl, ns, ds, pos);
        }
        else { nb(k, 10, u); sa("%s%s%s", pre, k == 1 ? "" : u, pos); }
    }
    part_head("The probabilities add to 1");
    int len = 0;
    for(int i = 0; i < n; i++) { prob_txt(g[0] / g[i], u, sizeof u); len = txt_add(t, sizeof t, len, "%s%sa", i ? "+" : "", i ? u : ""); }
    strncat(t, "=1", sizeof t - strlen(t) - 1);
    line(t, false);
    prob_txt(g[0] * sum, u, sizeof u);
    sy("%s" TIMES "a=1", u);
    for(int i = 0; i < n; i++) {
        double p = 1 / g[i] / sum;
        nb(x[i], 10, v); prob_txt(p, u, sizeof u);
        snprintf(pr, sizeof pr, "%c=P(X=%s)=", nm[i], v);
        sy("%s%s", pr, u);
        val_answer(pr, p);
    }
    next_part();
    /* a probability is at most 1: which k the model allows */
    head("Does the model work for every x?");
    int m = 0;
    for(int i = 1; i < n; i++) if(g[i] > g[m]) m = i;
    nb(x[m], 10, v); prob_txt(1 / g[m], u, sizeof u);
    sy("P(S|X=%s) is at most 1, so %s" LE "%s", v, K, u);
    if(!a[7][0]) { an("%s" LE "%s", K, u); return true; }
    double gt = ev_at(r, S_X, tx, ks, 1);
    if(!(gt > 0) || !isfinite(gt)) return fail("Math ERROR", NULL, 7);
    double k = tp / gt, worst = k * g[m];
    sa("P(S|X=%J)=%J gives %s=%J", tx, tp, K, k);
    snprintf(post, sizeof post, "P(S|X=%s)=%s%s", v, gn(worst, 6), worst > 1 + 1e-12 ? ">1, not possible" : ", not over 1");
    line(post, false); answer_text(post);
    snprintf(t, sizeof t, "The model is %s for all x", worst > 1 + 1e-12 ? "not suitable" : "possible");
    line(t, false); answer_text(t);
    return true;
}

//--- Expected profit from a normal distribution's (or given) probabilities ------------------------------

static bool t_profit(A)
{
    double mu, sg, lo = 0, hi = 0, p[3] = { 0 }, s[3], x[3] = { 0 }, cost = 0, many = 1;
    bool L = false, H = false, given = a[4][0] || a[5][0];
    char t[260], n1[40], n2[40], n3[40], ls[30] = "", hs[30] = "";
    if(given) {
        if(a[0][0] || a[1][0]) return fail("Too many values", "The mean and SD, or the two probabilities", 4);
        if(a[4][0]) { if(!sprob(a, 4, &p[0])) return false; L = true; }
        if(a[5][0]) { if(!sprob(a, 5, &p[2])) return false; H = true; }
        if(a[2][0] && !L) return fail("Missing Value", "Fill in P(below)", 4);
        if(a[3][0] && !H) return fail("Missing Value", "Fill in P(above)", 5);
    }
    else {
        if(!snum(a, 0, &mu) || !snum(a, 1, &sg)) return false;
        if(!(sg > 0)) return fail("Range ERROR", "SD: more than 0", 1);
        if(a[2][0]) { if(!snum(a, 2, &lo)) return false; L = true; nb(lo, 10, ls); }
        if(a[3][0]) { if(!snum(a, 3, &hi)) return false; H = true; nb(hi, 10, hs); }
        if(!L && !H) return fail("Missing Value", "Fill in Below x or Above x", 2);
        if(L && H && lo > hi) return fail("Range ERROR", "Below x must be under Above x", 2);
        double q;
        if(L) dm_norm_pq((lo - mu) / sg, &p[0], &q);
        if(H) dm_norm_pq((hi - mu) / sg, &q, &p[2]);
    }
    p[1] = 1 - p[0] - p[2];
    if(p[1] < -1e-12) return fail("Range ERROR", "The probabilities add to more than 1", 4);
    if(p[1] < 0) p[1] = 0;
    bool use[3] = { L, true, H };
    static char const *const nm[3] = { "Below", "Between", "Above" };
    for(int i = 0; i < 3; i++) {
        if(!use[i]) { if(a[6 + i][0] || a[9 + i][0]) return fail("Missing Value", i ? "Above x is empty" : "Below x is empty", i ? 3 : 2); continue; }
        if(!snum(a, 6 + i, &s[i])) return false;
        if(a[9 + i][0] && !snum(a, 9 + i, &x[i])) return false;
    }
    if(a[12][0] && !snum(a, 12, &cost)) return false;
    if(a[13][0] && !snum(a, 13, &many)) return false;
    if(!(many > 0)) return fail("Range ERROR", "How many: more than 0", 13);
    head("Probabilities");
    for(int i = 0; i < 3; i++) if(use[i]) {
        nb(p[i], 4, n1);
        if(given) sa("P(%s)=%s", i == 1 && !(L && H) ? "the rest" : i == 0 ? "below" : i == 2 ? "above" : "between", n1);
        else if(i == 0) sa("P(X<%s)=%s", ls, n1);
        else if(i == 2) sa("P(X>%s)=%s", hs, n1);
        else if(L && H) sa("P(%s<X<%s)=%s", ls, hs, n1);
        else sa(L ? "P(X>%s)=%s" : "P(X<%s)=%s", L ? ls : hs, n1);
    }
    part_head("Profit on each: sold for - costs");
    double pr[3] = { 0 }, ex = 0;
    int len = 0;
    char sum[200] = "";
    for(int i = 0; i < 3; i++) if(use[i]) {
        pr[i] = s[i] - cost - x[i];
        ex += pr[i] * p[i];
        nb(s[i], 10, n1); nb(cost, 10, n2); nb(x[i], 10, n3);
        len = snprintf(t, sizeof t, "%s: %s", nm[i], n1);
        if(cost != 0) len += snprintf(t + len, sizeof t - len, "-%s", n2);
        if(x[i] != 0) len += snprintf(t + len, sizeof t - len, "-%s", n3);
        nb(pr[i], 10, n1);
        snprintf(t + len, sizeof t - len, "=%s", n1); line(t, false);
        nb(p[i], 4, n2);
        int k = (int)strlen(sum);
        snprintf(sum + k, sizeof sum - k, "%s%s" TIMES "%s", k ? "+" : "", n1, n2);
    }
    sy("Expected profit on one=%s", sum);
    nb(ex, 5, n1);
    sy("=%s", n1);
    ans_num("Each=", ex, "");
    if(many != 1) {
        next_part();
        nb(many, 10, n2); nb(ex * many, 6, n3);
        snprintf(t, sizeof t, "Expected profit on %s", n2); head(t);
        sy("%s" TIMES "%s=%s", n2, n1, n3);
        snprintf(t, sizeof t, "For %s=", n2);
        ans_num(t, ex * many, "");
    }
    return true;
}

//--- Two normal distributions at once -----------------------------------------------------------------

static bool t_both(A)
{
    double p[2];
    char t[160], ps[2][30];
    for(int k = 0; k < 2; k++) {
        int f = 4 * k;
        double mu, sg, lo, hi, l1, h1, l2, h2;
        if(!snum(a, f, &mu) || !snum(a, f + 1, &sg)) return false;
        if(!(sg > 0)) return fail("Range ERROR", "SD: more than 0", f + 1);
        bool L = a[f + 2][0], H = a[f + 3][0];
        if(!L && !H) return fail("Missing Value", "Fill in From or To", f + 2);
        if(L && !snum(a, f + 2, &lo)) return false;
        if(H && !snum(a, f + 3, &hi)) return false;
        if(L && H && lo > hi) return fail("Range ERROR", "From must be below To", f + 2);
        dm_norm_pq(L ? (lo - mu) / sg : 0, &l1, &h1);
        dm_norm_pq(H ? (hi - mu) / sg : 0, &l2, &h2);
        p[k] = L && H ? l2 - l1 : L ? h1 : l2;
        char const *V = k ? "Y" : "X";
        char ms[30], ss[30], a1[30], b1[30];
        nb(mu, 10, ms); nb(sg, 10, ss);
        if(L) nb(lo, 10, a1);
        if(H) nb(hi, 10, b1);
        nb(p[k], 4, ps[k]);
        head(k ? "The second" : "The first");
        sy("%s~N(%s, %s" SQ ")", V, ms, ss);
        if(L && H) snprintf(t, sizeof t, "P(%s<%s<%s)=%s", a1, V, b1, ps[k]);
        else if(L) snprintf(t, sizeof t, "P(%s>%s)=%s", V, a1, ps[k]);
        else snprintf(t, sizeof t, "P(%s<%s)=%s", V, b1, ps[k]);
        line(t, false); answer_p(t);
        next_part();
    }
    head("Both: multiply");
    line("Assume the two are independent", false);
    answer_p("X, Y independent");
    num(p[0] * p[1], 5, t, 40);
    sy("P(both)=%s" TIMES "%s=%s", ps[0], ps[1], t);
    ans_num("P(both)=", p[0] * p[1], "");
    return true;
}

//--- Histograms, and a curve that models one ------------------------------------------------------------

static bool t_hist(A, uint8_t const *ch)
{
    double e[7], h[6], area = 0, k = 1, tot = 0, lo, hi;
    int n = 0;
    char t[260], u[40], v[40], w[40], x[40];
    if(!snum(a, 0, &e[0])) return false;
    while(n < 6 && (a[1 + 2 * n][0] || a[2 + 2 * n][0])) {
        if(!snum(a, 1 + 2 * n, &h[n]) || !snum(a, 2 + 2 * n, &e[n + 1])) return false;
        if(!(e[n + 1] > e[n])) return fail("Range ERROR", "The edges go up from left to right", 2 + 2 * n);
        if(h[n] < 0) return fail("Range ERROR", "Height: 0 or more", 1 + 2 * n);
        if(ch[14] == 2) h[n] /= e[n + 1] - e[n];        /* a table's frequencies: the heights are the densities */
        area += h[n] * (e[n + 1] - e[n]);
        n++;
    }
    for(int i = 1 + 2 * n; i <= 12; i++) if(a[i][0]) return fail("Missing Value", "Fill in the bars in order", 1 + 2 * n);
    if(!n || !(area > 0)) return fail("Missing Value", "Fill in the bars", 1);
    if(a[13][0]) { if(!snum(a, 13, &tot)) return false; if(!(tot > 0)) return fail("Range ERROR", "Total: more than 0", 13); }
    bool sq = ch[14] == 1;
    if(sq && !tot) return fail("Missing Value", "Heights in squares: fill in the total", 13);
    if(!sq && tot && area > tot * (1 + 1e-6)) return fail("Math ERROR", "The bars hold more than the total: heights in squares?", 14);
    head("Frequency=area of the bar");
    if(sq) {
        k = tot / area;
        nb(area, 10, u); nb(tot, 10, v); nb(k, 6, w);
        sy("All the bars' areas: %s", u);
        sy("%s for %s, so 1 of area is %s" DIV "%s=%s", v, u, v, u, w);
    }
    for(int i = 0; i < n; i++) {
        double f = k * h[i] * (e[i + 1] - e[i]);
        nb(e[i + 1] - e[i], 10, u); nb(h[i], 10, v); nb(f, 8, w); nb(k, 6, x);
        char a1[30], b1[30];
        nb(e[i], 10, a1); nb(e[i + 1], 10, b1);
        if(sq) sy("%s to %s: %s" TIMES "%s" TIMES "%s=%s", a1, b1, u, v, x, w);
        else if(ch[14] == 2) sy("%s to %s: frequency density %s" DIV "%s=%s", a1, b1, w, u, v);
        else sy("%s to %s: %s" TIMES "%s=%s", a1, b1, u, v, w);
        an(ch[14] == 2 ? "%s to %s: fd=%s" : "%s to %s: %s", a1, b1, ch[14] == 2 ? v : w);
    }
    if(!sq && tot && area < tot * (1 - 1e-6)) {     /* (a histogram may be given in part: 9MA0/31 Jun23 Q6) */
        nb(area, 8, u); nb(tot, 10, v);
        snprintf(t, sizeof t, "Bars: %s, Total: %s", u, v); answer_text(t);
        sy("The bars hold %s and the Total is %s: right only if some bars are left out", u, v);
    }
    if(!tot) { tot = area; nb(tot, 10, u); snprintf(t, sizeof t, "Total: %s", u); line(t, false); answer_text(t); }
    next_part();
    if(a[17][0] || a[18][0]) {                  /* the bars on paper: widths as the classes', heights as the densities */
        double cw, chh;
        if(!snum(a, 17, &cw) || !snum(a, 18, &chh)) return false;
        if(!(cw > 0 && chh > 0)) return fail("Range ERROR", "Bar 1: more than 0 cm", 17);
        if(!(h[0] > 0)) return fail("Math ERROR", "Bar 1 is empty: it has no height", 1);
        if(n < 2) return fail("Missing Value", "Fill in the other bars too", 3);
        head("The bars in cm");
        cw /= e[1] - e[0]; chh /= h[0];
        nb(cw, 6, u); nb(chh, 6, v);
        sy("Bar 1: 1 of class width is %s cm, 1 of frequency density is %s cm", u, v);
        for(int i = 1; i < n; i++) {
            nb(cw * (e[i + 1] - e[i]), 4, w); nb(chh * h[i], 4, x);
            sy("Bar %d: width %J" TIMES "%s=%s cm, height %F" TIMES "%s=%s cm", i + 1, e[i + 1] - e[i], u, w, h[i], v, x);
            snprintf(t, sizeof t, "Bar %d width=%s cm", i + 1, w); answer_text(i == 1 ? plab(t) : t);
            snprintf(t, sizeof t, "Bar %d height=%s cm", i + 1, x); answer_text(t);
        }
        next_part();
    }
    if(!a[15][0] && !a[16][0]) return true;
    if(!snum(a, 15, &lo) || !snum(a, 16, &hi)) return false;
    if(!(lo < hi)) return fail("Range ERROR", "From must be below To", 15);
    if(lo < e[0] - 1e-9 || hi > e[n] + 1e-9) return fail("Range ERROR", "From, To: inside the bars filled in", lo < e[0] ? 15 : 16);
    double c = 0;
    char ls[30], hs[30];
    nb(lo, 10, ls); nb(hi, 10, hs);
    snprintf(t, sizeof t, "From %s to %s", ls, hs); head(t);
    int len = 0;
    for(int i = 0; i < n; i++) {
        double l = fmax(lo, e[i]), r = fmin(hi, e[i + 1]);
        if(r <= l) continue;
        c += k * h[i] * (r - l);
        nb(r - l, 10, u); nb(h[i] * k, 6, v);
        if(len < (int)sizeof t - 60) len += snprintf(t + len, sizeof t - len, "%s%s" TIMES "%s", len ? "+" : "", u, v);
    }
    nb(c, 8, u); nb(tot, 10, v); nb(c / tot, 4, w);
    snprintf(t + len, sizeof t - len, "=%s", u);
    line(t, false);
    an("How many: %s", u);
    char pre[60], post[40];
    snprintf(pre, sizeof pre, "P(%s<X<%s)=", ls, hs); snprintf(post, sizeof post, "=%s", w);
    frac_line(pre, u, v, post);
    frac_answer(pre, u, v, post);
    return true;
}

/* the integral of f from l to r (Simpson, halved until it settles): NAN when it does not */
static double area_of(cx f, int s, double kv, double l, double r)
{
    double last = NAN;
    for(int n = 64; n <= 1024; n *= 2) {
        double h = (r - l) / n, sum = 0;
        for(int i = 0; i <= n; i++) sum += (i == 0 || i == n ? 1 : i & 1 ? 4 : 2) * ev_at(f, S_X, l + i * h, s, kv);
        sum *= h / 3;
        if(!isfinite(sum)) return NAN;
        if(fabs(sum - last) < 1e-9 * (1 + fabs(sum))) return sum;
        last = sum;
    }
    return NAN;
}

static bool t_hcurve(A)
{
    double lo, hi, tot, unit = 1, p, q, kv = 1;
    bool ok = true;
    char t[240], u[40], v[40], w[40], K[4] = "";
    if(!snum(a, 1, &lo) || !snum(a, 2, &hi) || !snum(a, 3, &tot)) return false;
    if(!(lo < hi)) return fail("Range ERROR", "From must be below To", 1);
    if(!(tot > 0)) return fail("Range ERROR", "Total: more than 0", 3);
    if(a[4][0] && !snum(a, 4, &unit)) return false;
    if(!(unit > 0)) return fail("Range ERROR", "One x is: more than 0", 4);
    bool pr = a[5][0] || a[6][0];
    if(pr && (!snum(a, 5, &p) || !snum(a, 6, &q))) return false;
    cas_reset();
    cx f = parse(a[0], 0, &ok);
    if(!ok) return false;
    int ks = -1;
    for(int s = 0; s < S_F0; s++) {
        if(s == S_X || s == S_PI || s == S_E || c_free_of(f, s)) continue;
        if(ks >= 0) return fail("Can't Solve", "One letter besides x", 0);
        ks = s;
    }
    if(ks >= 0 && *sym_name(ks) == '?') return fail("Can't Solve", "Use k for the letter", 0);
    char ls[30], hs[30], ts[30];
    nb(lo, 10, ls); nb(hi, 10, hs); nb(tot, 10, ts);
    double A1 = area_of(f, ks, 1, lo, hi);
    if(!isfinite(A1)) return fail("Can't Solve", "No area found for this curve", 0);
    if(ks >= 0) {
        double A2 = area_of(f, ks, 2, lo, hi), A0 = area_of(f, ks, 0, lo, hi);
        if(!isfinite(A2) || !isfinite(A0) || fabs(A2 - 2 * A1) > 1e-7 * (1 + fabs(A1)) || fabs(A0) > 1e-9 || !(A1 > 0))
            return fail("Can't Solve", "The letter must multiply the whole curve", 0);
        snprintf(K, sizeof K, "%s", sym_name(ks));
        kv = tot / A1;
        snprintf(t, sizeof t, "Find %s: area=total", K); head(t);
        line("Area under the curve=how many there are", false);
        sy("Integral of y from %s to %s=%s", ls, hs, ts);
        int st = 1;
        cx one = simp_sub(f, ks, c_int(1)), l0 = cas_parse(a[1]), h0 = cas_parse(a[2]);
        cx ex = cas_error ? 0 : cas_defint(one, S_X, l0, h0, &st);
        if(ex && !cas_error && !st && fabs(cas_eval(ex, NULL) - A1) < 1e-6 * (1 + A1)) {
            cas_work_reset();
            char e[60];
            snprintf(e, sizeof e, "%s\xa9(\x06" "0) = \x06" "1", K);
            cas_work_text("", e, (cx[]){ ex, c_flt(tot) }, 2);
            take();
        }
        cas_error = 0;
        nb(A1, 6, u); nb(kv, 6, v);
        sy("%s" TIMES "%s=%s", K, u, ts);
        sa("%s=%s", K, v);
        nb(round(kv), 10, w);
        if(kv > 2) { sy("%s=%s to the nearest whole number", K, w); }
        next_part();
    }
    if(pr) {
        double x1 = p / unit, x2 = q / unit;
        if(!(p < q)) return fail("Range ERROR", "From must be below To", 5);
        if(x1 < lo - 1e-9 || x2 > hi + 1e-9) return fail("Range ERROR", "Outside the curve's From and To", x1 < lo ? 5 : 6);
        double B = area_of(f, ks, kv, x1, x2);
        if(!isfinite(B)) return fail("Can't Solve", NULL, 5);
        char ps[30], qs[30], a1[30], b1[30];
        nb(p, 10, ps); nb(q, 10, qs); nb(x1, 10, a1); nb(x2, 10, b1);
        snprintf(t, sizeof t, "Between %s and %s", ps, qs); head(t);
        if(unit != 1) { nb(unit, 10, u); sy("x: %s" DIV "%s=%s and %s" DIV "%s=%s", ps, u, a1, qs, u, b1); }
        nb(B, 5, u); nb(B / tot, 4, v);
        sy("Integral of y from %s to %s=%s", a1, b1, u);
        sy("Divide by the total: %s" DIV "%s=%s", u, ts, v);
        an("How many=%s", u);
        snprintf(t, sizeof t, "P(%s<T<%s)=", ps, qs); ans_num(t, B / tot, "");
        next_part();
    }
    head("A limitation of the model");
    nb(hi * unit, 10, u);
    sy("Nothing over %s: ___ could be more", u);
    an("None over %s", u);
    if(lo * unit > 0) { sy("Nothing under %J: ___ could be less", lo * unit); }
    line("Write ___ in the question's words", false);
    return true;
}

/* the aim compared, in words: "0.9176<0.95: not likely to meet the aim" (9MA0/31 Jun22 Q2d A1) */
static bool aim_line(A, int f, double p)
{
    double g;
    char t[120], u[30], v[30];
    if(!snum(a, f, &g)) return false;
    if(!(g >= 1 && g < 100)) return fail("Range ERROR", "Aim: in %, 95 and not 0.95", f);
    g /= 100;
    nb(p, 4, u); nb(g, 6, v);
    bool ok = p >= g;
    snprintf(t, sizeof t, "%s%s%s: %s to meet the aim", u, p > g ? ">" : p < g ? "<" : "=", v, ok ? "likely" : "unlikely");
    line(t, false);
    *strchr(t, ':') = 0;
    answer_p(t);
    answer_text(ok ? "likely to meet it" : "unlikely to meet it");
    return true;
}
