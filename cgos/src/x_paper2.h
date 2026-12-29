/* V110MATHS2: question types AQA Papers 1 and 2 ask that no form had, for Solve a Question; part of x_solve.c, after x_mech.h.
   Domain, range, inverse and composite; the discriminant with a letter in it; proofs (odd, even, multiples, inequalities,
   counter examples, the standard contradictions); an integral from two given ones; a velocity-time graph from its corners;
   the sentences for "state an assumption" and "why may the model be wrong". */

//--- A velocity-time graph ------------------------------------------------------------------------------

#define VTN 12
static int cx_list(char const *s, int f, cx *o, int max)        /* values between commas, letters allowed */
{
    char b[80];
    int n = 0, k = 0, dep = 0;
    for(char const *p = s; ; p++) {
        if(*p == '(') dep++;
        if(*p == ')') dep--;
        if((*p == ',' && dep <= 0) || !*p) {
            b[k] = 0; k = 0;
            if(b[0]) {
                bool ok = true;
                if(n >= max) return fail("Range ERROR", "At most 12 corners", f), -1;
                o[n] = parse(b, f, &ok);
                if(!ok) return -1;
                n++;
            }
            if(!*p) return n;
        }
        else if(k < 78) b[k++] = *p;
    }
}
static bool t_vtgraph(A)
{
    enum { TT, VV, DIST, DISP, AT };
    cx t[VTN], v[VTN];
    bool gcse = board_gcse();               /* speeds: the area is the distance, no force, no way back */
    if(board()->edx && !a[TT][0] && !a[VV][0]) {        /* "sketch a velocity-time graph" with no numbers (9MA0/32 Oct21 Q2c) */
        head("To sketch it: the acceleration is the gradient");
        sy("Constant acceleration (constant forces): a straight line, because the acceleration is constant");
        an("A straight line");
        sy("From rest it starts at the origin (0,0); else at the starting speed");
        an("Starts at (0,0)");
        sy("Constant speed: level. Slowing steadily: a straight line down");
        sy("Air resistance growing with speed: a curve, less and less steep, towards the terminal speed");
        sy("Label t across, v up, and each speed and time given");
        sy("With the numbers of each corner, fill in Times and Velocity");
        return true;
    }
    int n = cx_list(a[TT], TT, t, VTN), m = n < 0 ? -1 : cx_list(a[VV], VV, v, VTN);
    if(n < 0 || m < 0) return false;
    if(n < 2 || m != n) return fail("Missing Value", gcse ? "One speed for each time" : "One velocity for each time, at each corner of the graph", VV);
    int u = -1;
    for(int i = 0; i < n && u < 0; i++) { u = mletter(t[i], NULL, 0); if(u < 0) u = mletter(v[i], NULL, 0); }
    bool ok = true;
    if(u >= 0) {                            /* a letter: from the distance (every piece above the axis) or the displacement */
        cx D = a[DIST][0] ? parse(a[DIST], DIST, &ok) : !gcse && a[DISP][0] ? parse(a[DISP], DISP, &ok) : 0, s = c_int(0);
        if(!ok) return false;
        if(!D) return fail("Missing Value", gcse ? "The distance, to find the letter" : "Total distance or displacement: to find the letter", DIST);
        head("Area under the graph = distance");
        for(int i = 0; i + 1 < n; i++) {
            cx w = c_sub(t[i + 1], t[i]), ar = mul_mul(c_rat(1, 2), c_add(v[i], v[i + 1]), w);
            sy("%s to %s: (%s+%s)" DIV "2" MTM "%s", mt(t[i]), mt(t[i + 1]), mt(v[i]), mt(v[i + 1]), mb(sm(w)));
            s = c_add(s, ar);
        }
        s = sm(cas_expand(s));
        fw(R0 " = " R1, s, D);
        cx r = mroot(c_sub(s, D), u);
        if(!r || cas_error) return fail("Math ERROR", "No value of the letter fits", DIST);
        char nm[8];
        snprintf(nm, sizeof nm, "%c=", u == S_X ? 'x' : 'a' + u);
        sy("%s%s", nm, mt(sm(r)));
        mans(nm, sm(r), "");
        for(int i = 0; i < n; i++) { t[i] = sm_at(t[i], u, r); v[i] = sm_at(v[i], u, r); }
        next_part();
    }
    double T[VTN], V[VTN], s = 0, dist = 0, big = 0, back[2 * VTN], S0[VTN];
    int nb = 0;
    for(int i = 0; i < n; i++) {
        T[i] = cas_eval(t[i], NULL); V[i] = cas_eval(v[i], NULL);
        if(!isfinite(T[i]) || !isfinite(V[i])) return fail("Missing Value", "Numbers (one letter at most)", TT);
        if(i && !(T[i] > T[i - 1])) return fail("Range ERROR", "The times go up", TT);
        if(gcse && V[i] < 0) return fail("Range ERROR", "A speed is not negative", VV);
    }
    head("Acceleration = gradient");
    for(int i = 0; i + 1 < n; i++) {
        double w = T[i + 1] - T[i], g = (V[i + 1] - V[i]) / w;
        sy("%J to %J s: (%J-%B)" DIV "%J=%E m/s" SQ "%s", T[i], T[i + 1], V[i + 1], V[i], w, g, fabs(g) < 1e-12 ? " (constant speed)" : "");
        if(n <= 5) { char nm[60]; snprintf(nm, sizeof nm, "%s-%ss: a=", gg(T[i]), gg(T[i + 1])); ans_num(nm, g, "m/s" SQ); }
        if(fabs(g) > fabs(big)) big = g;
    }
    ans_num("Greatest=", fabs(big), "m/s" SQ);
    if(!gcse) sy("Resultant force then: F=ma, so mass" MTM "%E N", fabs(big));
    next_part();
    if(board()->edx) {
        char c[200];
        int k = 0;
        for(int i = 0; i < n && k < 160; i++) k += snprintf(c + k, sizeof c - k, "%s(%s, %s)", i ? " to " : "", gg(T[i]), gg(V[i]));
        sy("Sketch: straight lines from %s", c);
    }
    head(gcse ? "Distance = area under the graph" : "Displacement = area (below the axis: minus)");
    for(int i = 0; i + 1 < n; i++) {
        double w = T[i + 1] - T[i], p = V[i], q = V[i + 1], z = p * q < 0 ? T[i] + w * p / (p - q) : NAN;
        S0[i] = s;
        if(p * q < 0) {
            double a1 = p * (z - T[i]) / 2, a2 = q * (T[i + 1] - z) / 2;
            sy("%J to %E: triangle %E" MTM "%B" DIV "2=%E", T[i], z, z - T[i], p, a1);
            sy("%E to %J: triangle %E" MTM "%B" DIV "2=%E", z, T[i + 1], T[i + 1] - z, q, a2);
            dist += fabs(a1) + fabs(a2);
        }
        else {
            sy(p == q ? "%s to %s: %s" MTM "%s=%s" : p == 0 || q == 0 ? "%s to %s: triangle %s" MTM "%s" DIV "2=%s" : "%s to %s: trapezium %s" MTM "%s" DIV "2=%s",
               gg(T[i]), gg(T[i + 1]), gg(w), p == q || p == 0 ? gb(q) : q == 0 ? gb(p) : gb(p + q), g5((p + q) / 2 * w));
            dist += fabs(p + q) / 2 * w;
        }
        /* back at the start: s + p x + (q-p)x^2/(2w) = 0 in the piece */
        double A2 = (q - p) / (2 * w), rt[2]; int k = 0;
        if(fabs(A2) < 1e-12) { if(p) rt[k++] = -s / p; }
        else { double d = p * p - 4 * A2 * s; if(d >= -1e-9) { d = sqrt(d > 0 ? d : 0); rt[k++] = (-p - d) / (2 * A2); rt[k++] = (-p + d) / (2 * A2); } }
        if(k == 2 && rt[0] > rt[1]) { double x = rt[0]; rt[0] = rt[1]; rt[1] = x; }
        for(int j = 0; j < k; j++) {
            double x = T[i] + rt[j];
            if(rt[j] > -1e-9 && rt[j] <= w + 1e-9 && x > T[0] + 1e-9 && (!nb || x > back[nb - 1] + 1e-7) && nb < 2 * VTN) back[nb++] = x;
        }
        s += (p + q) / 2 * w;
    }
    if(!gcse) {
        ans_num("Displacement=", s, "m");
        line("Distance: every area as a plus", false);
    }
    ans_num("Distance=", dist, "m");
    for(int i = DIST; i <= (gcse ? DIST : DISP); i++) if(a[i][0]) {         /* given too: it must be this graph's */
        double z = i == DIST ? dist : s;
        cx e = parse(a[i], i, &ok);
        double w = cas_eval(e, NULL);
        if(!ok) return false;
        if(gcse && !(fabs(w - z) <= 1e-6 * z)) return fail("Range ERROR", "The graph does not give that distance: check it all", DIST);
        if(!gcse && !agree(a, i, i == DIST ? "Distance" : "Displacement", w, z)) return false;
    }
    sy("Average speed=%E" DIV "%J=%E m/s", dist, T[n - 1] - T[0], dist / (T[n - 1] - T[0]));
    if(nb && !gcse) {
        part_head("Back where it started: areas cancel");
        for(int j = 0; j < nb && j < 4; j++) { sy("At t=%E s the area so far is 0", back[j]); ans_num("At the start: t=", back[j], "s"); }
    }
    if(!gcse && a[AT][0]) {
        double q;
        if(!value_of(a[AT], &q, AT, "A time")) return false;
        if(q < T[0] || q > T[n - 1]) return fail("Range ERROR", "A time on the graph", AT);
        int i = 0;
        while(i + 2 < n && q > T[i + 1]) i++;
        double w = q - T[i], g = (V[i + 1] - V[i]) / (T[i + 1] - T[i]), vq = V[i] + g * w;
        next_part();
        char h[40]; snprintf(h, sizeof h, "At t=%s", gg(q)); head(h);
        ans_num("v=", vq, "m/s");
        ans_num("s=", S0[i] + (V[i] + vq) / 2 * w, "m");
    }
    return true;
}

//--- Functions: domain, range, composite, inverse ----------------------------------------------------------

typedef struct { cx e; char k; } con_t;     /* k: '+' e>=0, 'p' e>0, 'n' e not 0 */
static int fn_cons(cx e, con_t *o, int n, int max)
{
    int ty = c_type(e);
    if(ty == C_NUM || ty == C_FLT || ty == C_SYM) return n;
    if(ty == C_POW) {
        cx b = c_arg(e, 0), x = c_arg(e, 1);
        n = fn_cons(b, o, n, max);
        n = fn_cons(x, o, n, max);
        int64_t p, q;
        if(!c_free_of(b, S_X) && n < max && c_rational(x, &p, &q)) {
            if(q % 2 == 0) { o[n].e = b; o[n++].k = p < 0 ? 'p' : '+'; }
            else if(p < 0) { o[n].e = b; o[n++].k = 'n'; }
        }
        return n;
    }
    for(int i = 0; i < c_n(e); i++) n = fn_cons(c_arg(e, i), o, n, max);
    if(ty == C_FN && c_kind(e) == F_LN && n < max && !c_free_of(e, S_X)) { o[n].e = c_arg(e, 0); o[n++].k = 'p'; }
    return n;
}
static bool endt_deg;           /* degrees (a trig function): the CAS's sin takes radians; no multiples of pi */
static double fx_at(cx e, double x) { if(endt_deg) x *= 3.14159265358979323846 / 180; return ev_at(e, S_X, x, S_THETA, x); }
/* the ends of a union of intervals: lo, hi (infinite: no end), closed bits 1 low, 2 high */
typedef struct { double lo, hi; int c; } itv_t;
static bool con_ok(con_t const *C, int n, double x)
{
    for(int i = 0; i < n; i++) {
        double v = fx_at(C[i].e, x);
        if(!isfinite(v)) return false;
        if(C[i].k == '+' ? v < -1e-9 : C[i].k == 'p' ? v <= 1e-9 : fabs(v) <= 1e-9) return false;
    }
    return true;
}
static int dcmp(void const *a, void const *b) { double d = *(double const *)a - *(double const *)b; return d < 0 ? -1 : d > 0; }
/* where every condition holds, from L to H (closed lc) */
static int fn_domain(con_t const *C, int nc, double L, double H, int lc, itv_t *o, int max)
{
    double p[24], lo = isfinite(L) ? L : -60, hi = isfinite(H) ? H : 60;
    int np = 0, n = 0;
    for(int i = 0; i < nc; i++) {           /* the zeros of each: sign changes and touches, refined */
        double a0 = lo, f0 = fx_at(C[i].e, a0);
        int N = 960;
        for(int k = 1; k <= N && np < 23; k++) {
            double b = lo + (hi - lo) * k / N, f1 = fx_at(C[i].e, b);
            if(isfinite(f0) && isfinite(f1)) {
                if(fabs(f1) < 1e-9) p[np++] = b;
                else if(f0 * f1 < 0 && fabs(f0) > 1e-9) {
                    double l = a0, r = b, fl = f0;
                    for(int j = 0; j < 60; j++) { double m = (l + r) / 2, fm = fx_at(C[i].e, m); if(!isfinite(fm)) break; if(fl * fm <= 0) r = m; else { l = m; fl = fm; } }
                    if(fabs(fx_at(C[i].e, (l + r) / 2)) < 1e-6 * (1 + fabs(f0) + fabs(f1))) p[np++] = (l + r) / 2;
                }
            }
            a0 = b; f0 = f1;
        }
        if(fabs(fx_at(C[i].e, lo)) < 1e-9 && np < 23) p[np++] = lo;
    }
    qsort(p, np, sizeof *p, dcmp);
    double at = L;
    int c = isfinite(L) && (lc & 1) && con_ok(C, nc, L);
    for(int i = 0; i <= np && n < max; i++) {
        double e = i < np ? p[i] : H;
        if(i < np && (e <= at + 1e-9 || e >= H - 1e-9)) { continue; }
        double mid = isfinite(at) && isfinite(e) ? (at + e) / 2 : isfinite(at) ? at + 1 : isfinite(e) ? e - 1 : 0.123;
        bool in = con_ok(C, nc, mid), ec = isfinite(e) && (i < np || (lc & 2)) && con_ok(C, nc, e);
        if(in) {
            if(n && o[n - 1].hi == at && (o[n - 1].c & 2) && c) { o[n - 1].hi = e; o[n - 1].c = (o[n - 1].c & 1) | (ec ? 2 : 0); }
            else { o[n].lo = at; o[n].hi = e; o[n++].c = (c ? 1 : 0) | (ec ? 2 : 0); }
        }
        at = e; c = ec;
    }
    return n;
}
/* an end as the question writes it: 5, 7/2, root 3 */
static char const *endt(double v)
{
    for(int q = 1; q <= 12; q++) if(fabs(v * q - round(v * q)) < 1e-6 * q) return mt(nicen(round(v * q) / q));
    double w = v * v;
    static char b[4][24]; static int k;
    if(fabs(w - round(w)) < 1e-6 && w < 1000) { k = (k + 1) & 3; snprintf(b[k], sizeof b[k], "%s" ROOT "%d", v < 0 ? MMN : "", (int)round(w)); return b[k]; }
    double e = v / 2.71828182845904523536;
    if(fabs(e - round(e)) < 1e-7 && round(e) != 0) { k = (k + 1) & 3; if(fabs(round(e)) == 1) snprintf(b[k], sizeof b[k], "%se", e < 0 ? MMN : ""); else snprintf(b[k], sizeof b[k], "%de", (int)round(e)); return b[k]; }
    e = v / 3.14159265358979323846;
    for(int q = 1; q <= 6 && !endt_deg; q++) if(fabs(e * q - round(e * q)) < 1e-7 && round(e * q) != 0) {
        int p = (int)round(e * q);
        k = (k + 1) & 3;
        char m[8] = ""; if(abs(p) != 1) snprintf(m, sizeof m, "%d", abs(p));
        if(q == 1) snprintf(b[k], sizeof b[k], "%s%s\xe6\x4f", p < 0 ? MMN : "", m); else snprintf(b[k], sizeof b[k], "%s%s\xe6\x4f" DIV "%d", p < 0 ? MMN : "", m, q);
        return b[k];
    }
    return g5(v);
}
static void itv_text(itv_t const *o, int n, char const *x, char *t, int size)
{
    t[0] = 0;
    /* everything but single points: "x not 0" */
    bool pts = n > 1 && !isfinite(o[0].lo) && !isfinite(o[n - 1].hi);
    for(int i = 0; i + 1 < n; i++) if(o[i].hi != o[i + 1].lo) pts = false;
    if(n == 1 && !isfinite(o[0].lo) && !isfinite(o[0].hi)) { snprintf(t, size, "all real %s", strcmp(x, "f(x)") ? x : "values"); return; }
    if(pts) { for(int i = 0; i + 1 < n; i++) { int l = (int)strlen(t); snprintf(t + l, size - l, "%s%s" NE "%s", i ? ", " : "", x, endt(o[i].hi)); } return; }
    for(int i = 0; i < n; i++) {
        int l = (int)strlen(t);
        char const *lc = o[i].c & 1 ? LE : "<", *hc = o[i].c & 2 ? LE : "<";
        if(isfinite(o[i].lo) && isfinite(o[i].hi)) snprintf(t + l, size - l, "%s%s%s%s%s%s", i ? " or " : "", endt(o[i].lo), lc, x, hc, endt(o[i].hi));
        else if(isfinite(o[i].lo)) snprintf(t + l, size - l, "%s%s%s%s", i ? " or " : "", x, o[i].c & 1 ? GE : ">", endt(o[i].lo));
        else snprintf(t + l, size - l, "%s%s%s%s", i ? " or " : "", x, hc, endt(o[i].hi));
    }
}
/* the value f goes to at an end of an interval: finite, or +-infinity */
static double fn_end(cx f, double e, int side, bool closed)
{
    double v[3];
    if(closed) {
        v[0] = fx_at(f, e);
        if(isnan(v[0]) && isfinite(e)) {                /* EDXFIX9: root(x^2-3) at root 3, a hair below 0: from just inside */
            double h = side * -1e-10;
            v[0] = 2 * fx_at(f, e + h) - fx_at(f, e + 4 * h);
        }
        return v[0];
    }
    for(int k = 0; k < 3; k++) v[k] = isfinite(e) ? fx_at(f, e - side * (k == 0 ? 1e-3 : k == 1 ? 1e-5 : 1e-7)) : fx_at(f, side * (k == 0 ? 1e2 : k == 1 ? 1e4 : 1e6));
    if(!isfinite(v[2])) { if(!isfinite(v[1])) return isfinite(v[0]) && fabs(v[0]) > 1e6 ? (v[0] > 0 ? INFINITY : -INFINITY) : NAN; v[2] = v[1] + (v[1] - v[0]); if(fabs(v[1]) > 1e6) return v[1] > 0 ? INFINITY : -INFINITY; }
    if(isfinite(e) ? fabs(v[2]) > 100 * (1 + fabs(v[0])) || (fabs(v[2]) > fabs(v[1]) + 1 && fabs(v[1]) > fabs(v[0]) + 1) : fabs(v[2] - v[1]) > 0.3 * fabs(v[1] - v[0]) + 1e-9 && fabs(v[2]) > fabs(v[1])) return v[2] > 0 ? INFINITY : -INFINITY;
    /* it settles: the value it nears */
    double a1 = v[2], r = a1;
    for(int q = 1; q <= 12; q++) if(fabs(a1 * q - round(a1 * q)) < 2e-2 * q && fabs(a1 - v[1]) <= fabs(v[1] - v[0]) + 1e-9) { r = round(a1 * q) / q; break; }
    return r;
}
/* the range over the domain; *mono: f never turns (one-one on each piece); *vx, *vy: a turning point */
static int fn_range(cx f, itv_t const *D, int nd, itv_t *o, bool *mono, double *vx, double *vy)
{
    itv_t R[8];
    int n = 0;
    *mono = true;
    for(int i = 0; i < nd && n < 8; i++) {
        double lo = isfinite(D[i].lo) ? D[i].lo : isfinite(D[i].hi) ? D[i].hi - 60 : -60, hi = isfinite(D[i].hi) ? D[i].hi : lo + 60 + (isfinite(D[i].lo) ? 0 : 60);
        double e0 = fn_end(f, D[i].lo, -1, D[i].c & 1), e1 = fn_end(f, D[i].hi, 1, D[i].c & 2);
        if(isnan(e0) || isnan(e1)) return 0;
        double mn = e0 < e1 ? e0 : e1, mx = e0 < e1 ? e1 : e0;
        int c = e0 == e1 ? ((D[i].c & 1) || (D[i].c & 2) ? 3 : 0) : e0 < e1 ? ((D[i].c & 1) ? 1 : 0) | ((D[i].c & 2) ? 2 : 0) : ((D[i].c & 2) ? 1 : 0) | ((D[i].c & 1) ? 2 : 0);
        int N = 960;
        double p = NAN, q = NAN;
        for(int k = 0; k <= N; k++) {
            double x = lo + (hi - lo) * (k + 0.5) / (N + 1), y = fx_at(f, x);
            if(!isfinite(y)) continue;
            if(isfinite(p) && isfinite(q) && (q - p) * (y - q) < 0 && fabs(q - p) > 1e-12) {    /* it turns: the exact place */
                double h = (hi - lo) / (N + 1), l = x - 2 * h, r = x, s = q > p ? 1 : -1;
                for(int j = 0; j < 80; j++) { double m1 = l + (r - l) * 0.381966, m2 = r - (r - l) * 0.381966; if(s * fx_at(f, m1) > s * fx_at(f, m2)) r = m2; else l = m1; }
                double xx = (l + r) / 2, yy = fx_at(f, xx);
                if(!isfinite(yy) || fabs(yy) > 1e6 * (1 + fabs(q)) || !isfinite(fx_at(f, xx + 1e-6)) || !isfinite(fx_at(f, xx - 1e-6))) { p = q; q = y; *mono = false; if(s > 0) mx = INFINITY; else mn = -INFINITY; continue; }     /* an asymptote */
                *mono = false; *vx = xx; *vy = yy;
                if(yy < mn || (yy <= mn + 1e-9 && !(c & 1))) { mn = yy; c |= 1; }
                if(yy > mx || (yy >= mx - 1e-9 && !(c & 2))) { mx = yy; c |= 2; }
            }
            p = q; q = y;
        }
        R[n].lo = mn; R[n].hi = mx; R[n++].c = c;
    }
    /* joined */
    for(int i = 0; i < n; i++) for(int j = i + 1; j < n; j++) if(R[j].lo < R[i].lo) { itv_t t = R[i]; R[i] = R[j]; R[j] = t; }
    int m = 0;
    for(int i = 0; i < n; i++) {
        if(m && (R[i].lo < o[m - 1].hi - 1e-9 || (fabs(R[i].lo - o[m - 1].hi) < 1e-7 && ((R[i].c & 1) || (o[m - 1].c & 2))) || (R[i].lo == o[m - 1].hi && !isfinite(R[i].lo)))) {
            if(fabs(R[i].lo - o[m - 1].lo) < 1e-7) o[m - 1].c |= R[i].c & 1;
            if(R[i].hi > o[m - 1].hi + 1e-9) { o[m - 1].hi = R[i].hi; o[m - 1].c = (o[m - 1].c & 1) | (R[i].c & 2); }
            else if(fabs(R[i].hi - o[m - 1].hi) < 1e-7) o[m - 1].c |= R[i].c & 2;
        }
        else o[m++] = R[i];
    }
    return m;
}
static int count_x(cx e)
{
    if(c_type(e) == C_SYM) return c_kind(e) == S_X;
    int n = 0;
    if(c_type(e) != C_NUM && c_type(e) != C_FLT) for(int i = 0; i < c_n(e); i++) n += count_x(c_arg(e, i));
    return n;
}
/* f=y undone step by step, the outside first (x in f once): each step a line. 0: not this way */
static cx undo_steps(cx f, cx y, double xin)
{
    cx L = y;
    for(int g = 0; g < 14; g++) {
        int ty = c_type(f);
        if(ty == C_SYM) return L;
        cx in = 0;
        if(ty == C_ADD) {
            cx o = c_int(0);
            for(int i = 0; i < c_n(f); i++) { cx t = c_arg(f, i); if(c_free_of(t, S_X)) o = c_add(o, t); else in = in ? c_add(in, t) : t; }
            L = c_sub(L, o);
        }
        else if(ty == C_MUL) {
            cx o = c_int(1);
            for(int i = 0; i < c_n(f); i++) { cx t = c_arg(f, i); if(c_free_of(t, S_X)) o = c_mul(o, t); else in = in ? c_mul(in, t) : t; }
            if(c_is(o, 1)) return 0;
            L = c_type(L) == C_ADD ? cas_expand(c_div(L, o)) : c_div(L, o);
        }
        else if(ty == C_POW && c_free_of(c_arg(f, 1), S_X)) {
            int64_t p, q;
            cx k = c_arg(f, 1);
            if(!c_rational(k, &p, &q)) return 0;
            in = c_arg(f, 0);
            L = c_pow(L, c_rat(q, p));
            if(q == 1 && p % 2 == 0) {      /* an even power: the root's sign from the domain */
                double iv = fx_at(in, xin);
                if(iv < 0) L = c_neg(L);
                sy("x is where %s is %s, so the %s root", mt(in), iv < 0 ? "negative" : "positive", iv < 0 ? "negative" : "positive");
            }
            else if(q == 2) line("Square both sides", false);
        }
        else if(ty == C_POW) { in = c_arg(f, 1); L = c_div(c_fn(F_LN, L), c_fn(F_LN, c_arg(f, 0))); line("Take ln of both sides", false); }
        else if(ty == C_FN && c_kind(f) == F_LN) { in = c_arg(f, 0); L = c_pow(c_sym(S_E), L); line("e to the power of both sides", false); }
        else return 0;
        if(!in || !L || cas_error) { cas_error = 0; return 0; }
        fw(R0 " = " R1, in, L);
        f = in;
    }
    return 0;
}
static bool t_func(A, uint8_t const *ch)
{
    enum { FF, LO, HI, GF, WHICH, SHOWI };
    bool ok = true;
    cx f = parse(a[FF], FF, &ok), g = a[GF][0] ? parse(a[GF], GF, &ok) : 0;
    double L = -INFINITY, H = INFINITY;
    if(!ok) return false;
    f = cas_subst(f, S_THETA, c_sym(S_X)); f = cas_subst(f, 23, c_sym(S_X));
    if(g) { g = cas_subst(g, S_THETA, c_sym(S_X)); g = cas_subst(g, 23, c_sym(S_X)); }
    if(c_free_of(f, S_X)) return fail("Math ERROR", "f(x): with x in it", FF);
    if(a[LO][0] && !value_of(a[LO], &L, LO, "A number")) return false;
    if(a[HI][0] && !value_of(a[HI], &H, HI, "A number")) return false;
    if(!(L < H)) return fail("Range ERROR", "From is less than To", LO);
    con_t C[12];
    int nc = 0;
    cx h = f;
    char const *nm = "f";
    if(g) {
        cx gf = sm_at(g, S_X, f), fg = sm_at(f, S_X, g);
        if(cas_error) return fail("Math ERROR", NULL, GF);
        head("Composite functions");
        fw("gf(x) = g(f(x)): f first, then g: " R0, gf);
        val_p("gf(x)=", gf);
        fw("fg(x) = f(g(x)): g first, then f: " R0, fg);
        val_p("fg(x)=", fg);
        next_part();
        if(ch[WHICH] == 1) {
            h = gf; nm = "gf";
            nc = fn_cons(f, C, nc, 12);
            int n0 = nc;
            nc = fn_cons(g, C, nc, 12);
            for(int i = n0; i < nc; i++) C[i].e = cas_subst(C[i].e, S_X, f);
        }
        else if(ch[WHICH] == 2) {
            h = fg; nm = "fg";
            nc = fn_cons(g, C, nc, 12);
            int n0 = nc;
            nc = fn_cons(f, C, nc, 12);
            for(int i = n0; i < nc; i++) C[i].e = cas_subst(C[i].e, S_X, g);
            if(isfinite(L) && nc < 12) { C[nc].e = c_sub(g, nicen(L)); C[nc++].k = '+'; L = -INFINITY; }
            if(isfinite(H) && nc < 12) { C[nc].e = c_sub(nicen(H), g); C[nc++].k = '+'; H = INFINITY; }
        }
        else nc = fn_cons(f, C, nc, 12);
    }
    else nc = fn_cons(f, C, nc, 12);
    int let = -1;
    for(int s = 0; s < 26 && let < 0; s++) if(!c_free_of(h, s)) let = s;
    if(cas_error) return fail("Math ERROR", NULL, FF);
    bool trig = cas_has_trig(h, S_X), deg = ev_angle == ANGLE_DEG;
    endt_deg = trig && deg;
    itv_t D[10], R[10];
    char t[200], u[230];
    int nd = 0;
    if(trig) { double turn = deg ? 360 : 2 * 3.14159265358979323846; if(!isfinite(L)) L = 0; if(!isfinite(H)) H = L + turn; }
    if(let < 0) {
        head("Domain: the x it can take");
        for(int i = 0; i < nc; i++) {
            char const *k = C[i].k == '+' ? " " GE " 0 (under a root)" : C[i].k == 'p' ? " > 0" : " " NE " 0 (on the bottom)";
            char f1[64]; snprintf(f1, sizeof f1, R0 "%s", k);
            fw(f1, C[i].e);
        }
        if(a[LO][0] || a[HI][0]) line("and the x the question gives", false);
        nd = fn_domain(C, nc, L, H, 3, D, 10);
        if(!nd) return fail("Math ERROR", "No x works", FF);
        if(trig && !a[LO][0] && !a[HI][0]) line(nc ? "It repeats every turn: not where a bottom is 0" : "x: all real values", false);
        else {
            itv_text(D, nd, "x", t, sizeof t);
            line(t, false);
            snprintf(u, sizeof u, "Domain: %s", t);
            answer_p(u);
        }
        next_part();
        bool mono = true;
        double vx = NAN, vy = NAN;
        int nr = fn_range(h, D, nd, R, &mono, &vx, &vy);
        if(nr) {
            head("Range: the values it takes");
            if(!mono) {
                cx q = trig ? 0 : cas_compsq(h, S_X);
                if(q && !cas_error) fw("Complete the square: " R0, q); else cas_error = 0;
                sy("It turns at (%s, %s)", endt(vx), endt(vy));
            }
            for(int i = 0; i < nd && i < 2 && !trig; i++) {
                double e = fn_end(h, D[i].lo, -1, D[i].c & 1);
                if(isfinite(D[i].lo)) sy(D[i].c & 1 ? "At x=%s: %s" : isfinite(e) ? "Near x=%s: near %s" : "Near x=%s: it goes to %s", endt(D[i].lo), isfinite(e) ? endt(e) : e > 0 ? "\xe6\x9e" : MMN "\xe6\x9e");
                e = fn_end(h, D[i].hi, 1, D[i].c & 2);
                if(isfinite(D[i].hi)) sy(D[i].c & 2 ? "At x=%s: %s" : isfinite(e) ? "Near x=%s: near %s" : "Near x=%s: it goes to %s", endt(D[i].hi), isfinite(e) ? endt(e) : e > 0 ? "\xe6\x9e" : MMN "\xe6\x9e");
            }
            if(trig) line("sin and cos are between " MMN "1 and 1, so sin" SQ ", cos" SQ " are between 0 and 1", false);
            snprintf(u, sizeof u, "%s(x)", nm);
            itv_text(R, nr, u, t, sizeof t);
            line(t, false);
            snprintf(u, sizeof u, "Range: %s", t);
            answer_p(u);
            itv_text(R, nr, "A", t, sizeof t);
            if(strncmp(t, "all", 3)) sy("%s(x)=A has real solutions only for %s", nm, t);
            if(trig) { snprintf(u, sizeof u, "Solutions if %s", t); answer_text(u); }
            next_part();
        }
        if(trig) return true;
        /* 1/x: each piece of the domain has its own values; x/(x-1) of a square: the same ones twice */
        bool two = !mono && isfinite(vx);
        for(int i = 0; nr && i < nd && !two; i++) for(int j = 0; j < i && !two; j++) {
            itv_t r1[10], r2[10];
            bool m0;
            double x0, y0;
            two = fn_range(h, D + i, 1, r1, &m0, &x0, &y0) == 1 && fn_range(h, D + j, 1, r2, &m0, &x0, &y0) == 1
                  && fmin(r1[0].hi, r2[0].hi) - fmax(r1[0].lo, r2[0].lo) > 1e-6;
        }
        if(nd > 1 && two) {
            head("Inverse");
            sy("Two x can give the same value of %s: it is not one-to-one", nm);
            line("so it has no inverse", false);
            answer_p("No inverse");
            return true;
        }
        if(!mono && nd == 1) {
            head("Inverse");
            sy("%s turns at x=%s, so two x give the same value: it has no inverse", nm, endt(vx));
            sy("With only the x from %s it would have one", endt(vx));
            snprintf(u, sizeof u, "No inverse"); answer_p(u);
            return true;
        }
    }
    head("Inverse: make x the subject");
    cx y = c_sym(SY), inv = 0;
    fw("y = " R0, h);
    double xin = nd ? (isfinite(D[0].lo) && isfinite(D[0].hi) ? (D[0].lo + D[0].hi) / 2 : isfinite(D[0].lo) ? D[0].lo + 1 : isfinite(D[0].hi) ? D[0].hi - 1 : 1) : 1;
    cx one = h;
    if(count_x(h) != 1) { one = cas_compsq(h, S_X); if(one && !cas_error && count_x(one) == 1) fw("Complete the square: y = " R0, one); else { cas_error = 0; one = 0; } }
    if(one) inv = undo_steps(one, y, xin);
    if(!inv) {                              /* x top and bottom: multiply out and collect */
        cx q = sm(h), bt = c_int(1), tp = q;
        q = cas_together(h);
        if(q && !cas_error) {
            /* bottom: the factors with a minus power */
            if(c_type(q) == C_MUL || c_type(q) == C_POW) {
                int n = c_type(q) == C_MUL ? c_n(q) : 1;
                tp = c_int(1);
                for(int i = 0; i < n; i++) { cx w = c_type(q) == C_MUL ? c_arg(q, i) : q; int64_t p1, q1; if(c_type(w) == C_POW && c_rational(c_arg(w, 1), &p1, &q1) && p1 < 0) bt = c_mul(bt, c_pow(c_arg(w, 0), c_rat(-p1, q1))); else tp = c_mul(tp, w); }
            }
            cx e = cas_expand(mul_sub(y, bt, tp)), k = cas_diff(e, S_X);
            if(!cas_error && k && c_free_of(k, S_X) && !c_is(sm(k), 0)) {
                fw("y(" R0 ") = " R1, cas_expand(bt), cas_expand(tp));
                fw("x(" R0 ") = " R1, sm(k), sm_neg(cas_subst(e, S_X, c_int(0))));
                inv = sm(c_div(c_neg(cas_subst(e, S_X, c_int(0))), k));
                fw("x = " R0, inv);
            }
        }
        cas_error = 0;
    }
    if(!inv) { cas_work_reset(); inv = cas_inverse(h, S_X); if(inv && !cas_error) { take(); inv = cas_subst(inv, S_X, y); } else { cas_error = 0; cas_work_reset(); } }
    if(!inv) { line("No inverse found in this form", false); return true; }
    inv = cas_subst(inv, SY, c_sym(S_X));
    line("Swap the letters: y is now x", false);
    snprintf(u, sizeof u, "%s" "\xe5\xca" "(x) = " R0, nm);
    fw(u, inv);
    snprintf(u, sizeof u, "%s" "\xe5\xca" "(x)=", nm);
    val_p(u, inv);
    if(a[SHOWI][0]) {
        cx w = parse(a[SHOWI], SHOWI, &ok);
        if(!ok) return false;
        cx d = sm_less(w, inv);
        if(d && c_is(d, 0)) { line("As required", false); answer_text("As required"); }
        else line("Not the one typed: check it", false);
        cas_error = 0;
    }
    if(nd) { bool m1; double x1, y1; int nr = fn_range(h, D, nd, R, &m1, &x1, &y1); if(nr) { itv_text(R, nr, "x", t, sizeof t); sy("Its domain is the range of %s: %s", nm, t); } }
    return solved();
}

//--- The discriminant --------------------------------------------------------------------------------------

/* two different positive roots: b2-4ac > 0, and their sum -b/a and product c/a both more than 0. d: b2-4ac, u the letter */
static bool disc_pos(cx const *c, cx d, int u)
{
    static char const *const say[3] = { "b" SQ "-4ac = ", "They add to -b" DIV "a = ", "They multiply to c" DIV "a = " };
    cx g[4] = { d, sm(c_div(c_neg(c[1]), c[2])), sm(c_div(c[0], c[2])), c[2] }, zv[13], v[6], o[13];
    double z[14], x[6];
    int nz = 0, n = 0;
    char t[80];
    line("Both positive: their sum and product are more than 0 too", false);
    for(int i = 0; i < 4; i++) {
        bool all = false, in = !c_free_of(g[i], u);
        cx e = 0;
        if(i < 3) {
            cx r = in ? cas_solve_ineq(c_rel(R_GT, g[i], c_int(0)), u, &all) : 0;
            cas_work_reset();
            bool none = r ? !all && c_type(r) == C_LIST && !c_n(r) : !in && !(cas_eval(g[i], NULL) > 0);
            snprintf(t, sizeof t, "%s" R0 "%s", say[i], none ? ", never more than 0" : r && !all ? " > 0: " R1 : " > 0");
            fw(t, g[i], r);
        }
        /* the letter's values where any of them can change, in order */
        if(in) e = cas_solve(c_rel(R_EQ, g[i], c_int(0)), u);
        cas_work_reset();
        cas_error = 0;
        for(int j = 0, m = real_roots(e, x, v, 6); j < m && nz < 12; j++) {
            int q = nz++;
            for(; q && z[q - 1] > x[j]; q--) { z[q] = z[q - 1]; zv[q] = zv[q - 1]; }
            z[q] = x[j]; zv[q] = v[j];
        }
    }
    z[nz] = (nz ? z[nz - 1] : 0) + 40;
    for(int i = 0; i <= nz; i++) {                  /* the gaps between them that fit */
        double l = i ? z[i - 1] : z[0] - 80, w = (z[i] - l) / 24;
        int yes = 0;
        if(w < 1e-9) continue;
        for(int j = 0; j < 24; j++) {
            int q = 0;
            while(q < 3 && ev_at(g[q], u, l + w * (j + 0.37), -1, 0) > 0) q++;
            yes += q > 2;
        }
        if(yes % 24) return fail("Math ERROR", "No range found for the letter", 0);
        if(!yes) continue;
        cx k = c_sym(u);
        if(i && i < nz) k = c_rel(R_LT, zv[i - 1], k);
        o[n++] = !nz ? 0 : i < nz ? c_rel(R_LT, k, zv[i]) : c_rel(R_GT, k, zv[i - 1]);
    }
    if(!n || !nz) { answer_p(n ? "Always" : "Never"); line(n ? "True for every value" : "No value makes all three so", false); return true; }
    cx r = n == 1 ? o[0] : c_list(o, n);
    fw(R0, r);
    val_p("", r);
    return !cas_error || fail("Math ERROR", NULL, -1);
}
static bool t_disc(A, uint8_t const *ch)
{
    bool ok = true;
    cx e = parse(a[0], 0, &ok), c[4];
    if(!ok) return false;
    if(c_type(e) == C_REL) e = c_sub(c_arg(e, 0), c_arg(e, 1));
    e = cas_subst(e, 23, c_sym(S_X));
    /* f(x)=A, not a quadratic: A is in the range of f (7357/2 Jun23 Q8b) */
    char const *eq = strchr(a[0], '=');
    if(eq) {
        char l[200];
        int k = (int)(eq - a[0]), al = -1;
        memcpy(l, a[0], k); l[k] = 0;
        cx L = cas_parse(l), R = cas_parse(eq + 1);
        if(L && R && !cas_error) {
            al = c_free_of(R, S_X) && c_free_of(R, S_THETA) ? 0 : c_free_of(L, S_X) && c_free_of(L, S_THETA) ? 1 : -1;
            cx f = al == 1 ? R : L;
            f = cas_subst(f, S_THETA, c_sym(S_X));
            cx w = al < 0 ? 0 : cas_expand(f);
            if(cas_error || (w && cas_poly(w, S_X, c, 3) == 2) || (al >= 0 && c_type(al ? L : R) != C_SYM)) al = -1;
        }
        cas_error = 0;
        if(al >= 0) {
            char (*b)[200] = calloc(6, 200);
            if(!b) return fail("Memory ERROR", NULL, -1);
            strcpy(b[0], al ? eq + 1 : l);
            bool r = t_func((char const (*)[200])b, (uint8_t const[6]){ 0 });
            free(b);
            return r;
        }
    }
    e = cas_expand(e);
    int n = cas_poly(e, S_X, c, 3);
    if(n != 2 || cas_error) return fail("Math ERROR", "A quadratic in x, e.g. x" SQ "-6x+k=0", 0);
    for(int i = 0; i < 3; i++) c[i] = sm(c[i]);
    head("Discriminant b" SQ "-4ac");
    fw(R0 " = 0", e);
    fw("a = " R0 ", b = " R1 ", c = " R2, c[2], c[1], c[0]);
    bool sb = mt(c[1])[0] == '\x87' || c_type(c[1]) == C_ADD || c_type(c[1]) == C_MUL, sc = mt(c[0])[0] == '\x87' || c_type(c[0]) == C_ADD, sa = mt(c[2])[0] == '\x87' || c_type(c[2]) == C_ADD;
    char fm[60];
    snprintf(fm, sizeof fm, "b" SQ " - 4ac = %s" SQ " - 4" MTM "%s" MTM "%s", sb ? "(" R0 ")" : R0, sa ? "(" R1 ")" : R1, sc ? "(" R2 ")" : R2);
    fw(fm, c[1], c[2], c[0]);
    cx d = sm(cas_expand(c_sub(c_powi(c[1], 2), c_mul(c_int(4), c_mul(c[2], c[0])))));
    if(!d || cas_error) return fail("Math ERROR", NULL, 0);
    fw("= " R0, d);
    val_p("b" SQ "-4ac=", d);
    next_part();
    int k = ch[1] < 5 ? ch[1] : 0, u = mletter(d, NULL, 0);
    if(has_g(d) && u < 0) u = GS;
    static char const *const say[5] = { "Two different real roots: b" SQ "-4ac > 0", "Equal roots (one repeated, it touches): b" SQ "-4ac = 0",
                                        "No real roots (it never meets): b" SQ "-4ac < 0", "Real roots: b" SQ "-4ac " GE " 0", "Two different positive roots: b" SQ "-4ac > 0" };
    if(u < 0) {
        double v = cas_eval(d, NULL);
        head("How many roots");
        sy("b" SQ "-4ac=%s %s 0: %s", mt(d), v > 1e-12 ? ">" : v < -1e-12 ? "<" : "=", v > 1e-12 ? "two different real roots" : v < -1e-12 ? "no real roots" : "equal roots (one, repeated)");
        an("%s", v > 1e-12 ? "Two real roots" : v < -1e-12 ? "No real roots" : "Equal roots");
        return true;
    }
    head(say[k]);
    static int const rk[5] = { R_GT, R_EQ, R_LT, R_GE, R_GT };
    static char const *const rs[5] = { ">", "=", "<", GE, ">" };
    char t[40];
    snprintf(t, sizeof t, R0 " %s 0", rs[k]);
    fw(t, d);
    if(k == 1) {
        cx r = zeros_of(d, u);
        if(!r || cas_error) return fail("Math ERROR", "No value found", 0);
        take();
        cx rl[6];                                   /* (the real ones: no k is (-1+i)/2) */
        double rx[6];
        char nm[8];
        snprintf(nm, sizeof nm, "%c=", 'a' + u);
        int nr = real_roots(r, rx, rl, 6);
        if(!nr) { answer_p("Never"); line("No real value makes it 0", false); return true; }
        for(int i = 0; i < nr; i++) {
            cx v = rl[i];
            if(c_is(sm_at(c[2], u, v), 0)) {         /* (not a quadratic there: 5=0, or 0=0) */
                snprintf(t, sizeof t, "%c " NE " " R0 ": then there is no x" SQ " term", 'a' + u); fw(t, v);
                if(nr < 2) answer_p("Never");
                continue;
            }
            char l2[24]; snprintf(l2, sizeof l2, "%c = " R0, 'a' + u); fw(l2, v);
            val_p(nm, v);
        }
        return true;
    }
    cx fa_ = cas_factor(d);
    if(fa_ && !cas_error && c_cmp(fa_, d)) { snprintf(t, sizeof t, R0 " %s 0", rs[k]); fw(t, fa_); } else cas_error = 0;
    if(k == 4) return disc_pos(c, d, u);
    bool all = false;
    cas_work_reset();
    cx r = cas_solve_ineq(c_rel(rk[k], d, c_int(0)), u, &all);
    cas_work_reset();
    if(cas_error || (!r && !all)) { cas_error = 0; return fail("Math ERROR", "No range found for the letter", 0); }
    /* the letter makes a zero: then it is no quadratic */
    cx ne[2];
    int nn = 0;
    if(all) r = c_list(0, 0);
    cx r1 = r;
    nn = xa_calls.lead(c, S_X, u, k, &r1, ne);
    take();
    if(nn < 0 || cas_error) return fail("Math ERROR", "No range found for the letter", 0);
    if(!all) r = r1;
    if(k == 2 && c_type(r) == C_LIST && c_n(r) == 1 && !c_free_of(r, S_INF)) all = true;
    if(all) { answer_p("Always"); line(nn ? "True for every other value" : "True for every value", false); }
    else if(c_type(r) == C_LIST && !c_n(r)) { answer_p("Never"); line("No value makes it so", false); }
    else {
        val_p("", r);
        fw(R0, r);
    }
    for(int i = 0; i < nn; i++) S->value("but ", c_rel(R_NE, c_sym(u), ne[i]));
    return solved();
}

//--- Proofs -------------------------------------------------------------------------------------------------

enum { IS_EVEN, IS_ODD, IS_MULT, IS_MORE, IS_LEAST, IS_LESS, IS_MOST, IS_DIGIT, IS_DIFSQ, IS_ENDS };
static bool isprime(int n) { if(n < 2) return false; for(int d = 2; d * d <= n; d++) if(n % d == 0) return false; return true; }
/* the letters of e, at most max */
static int letters_of(cx e, int *o, int max)
{
    int n = 0;
    for(int s = 0; s < 26 && n < max; s++) if(!c_free_of(e, s)) o[n++] = s;
    if(n < max && !c_free_of(e, S_X)) o[n++] = S_X;
    return n;
}
static char const *lname(int s) { static char b[4][3]; static int k; k = (k + 1) & 3; b[k][0] = s == S_X ? 'x' : (char)('a' + s); b[k][1] = 0; return b[k]; }
static bool rel_true(double v, int is, double q)
{
    switch(is) {
    case IS_EVEN: return fabs(v / 2 - round(v / 2)) < 1e-9;
    case IS_ODD: return fabs((v - 1) / 2 - round((v - 1) / 2)) < 1e-9;
    case IS_MULT: return fabs(v / q - round(v / q)) < 1e-9;
    case IS_MORE: return v > q + 1e-12;
    case IS_LEAST: return v >= q - 1e-12;
    case IS_LESS: return v < q - 1e-12;
    default: return v <= q + 1e-12;
    }
}
static char const *const is_txt[10] = { "even", "odd", "a multiple of", "more than", "at least", "less than", "at most", "", "", "" };

/* e as D(...)+r with whole numbers inside; -1: not */
static int split_by(cx e, int D, int const *L, int nl, cx *in)
{
    cx e0 = e;
    for(int i = 0; i < nl; i++) e0 = cas_subst(e0, L[i], c_int(0));
    int64_t c;
    e0 = sm(e0);
    if(!e0 || cas_error || !c_integer(e0, &c)) { cas_error = 0; return -1; }
    int r = (int)(((c % D) + D) % D);
    cx q = cas_expand(c_div(c_sub(e, c_int(r)), c_int(D)));
    if(!q || cas_error) { cas_error = 0; return -1; }
    int nt = c_type(q) == C_ADD ? c_n(q) : 1;
    for(int i = 0; i < nt; i++) {
        cx t = nt > 1 ? c_arg(q, i) : q;
        int64_t p, d;
        cx k = c_type(t) == C_MUL ? c_arg(t, 0) : t;
        if(c_rational(k, &p, &d) && d != 1) return -1;
    }
    *in = q;
    return r;
}
static bool proof_std(int k, A)
{
    static char const *const P[][10] = {
        { NULL },
        { "Assume " ROOT "2 is rational: " ROOT "2=a" DIV "b, a and b whole numbers with no common factor.", "Square: 2=a" SQ DIV "b" SQ ", so a" SQ "=2b" SQ ".",
          "So a" SQ " is even, so a is even: a=2c.", "Then 4c" SQ "=2b" SQ ", so b" SQ "=2c" SQ ": b is even too.", "So 2 is a factor of both a and b: a contradiction.", "Hence " ROOT "2 is irrational.", NULL },
        { "Assume " ROOT "3 is rational: " ROOT "3=a" DIV "b, a and b whole numbers with no common factor.", "Square: 3=a" SQ DIV "b" SQ ", so a" SQ "=3b" SQ ".",
          "So a" SQ " is a multiple of 3, so a is: a=3c.", "Then 9c" SQ "=3b" SQ ", so b" SQ "=3c" SQ ": b is a multiple of 3 too.", "So 3 is a factor of both a and b: a contradiction.", "Hence " ROOT "3 is irrational.", NULL },
        { "Assume there are only n primes: p" S1 ", p" S2 ", ..., p\xe5\xde.", "Let N=p" S1 MTM "p" S2 MTM "..." MTM "p\xe5\xde+1.", "N divided by any of them leaves 1, so none of them is a factor of N.",
          "So N is a prime, or has a prime factor not in the list.", "This is a contradiction: the list had every prime.", "Hence there are infinitely many primes.", NULL },
        { "Let r be rational and x irrational: r=a" DIV "b (a, b integers, b" NE "0).", "Assume r+x (or r-x) is rational: r+x=c" DIV "d (c, d integers, d" NE "0).", "Then x=c" DIV "d-a" DIV "b=(bc-ad)" DIV "(bd).",
          "bc-ad and bd are integers and bd" NE "0, so x is rational.", "This is a contradiction: x is irrational.", "Hence the sum (or difference) is irrational.", NULL },
        { "Let r be rational, not 0, and x irrational: r=a" DIV "b (a, b integers, not 0).", "Assume rx is rational: rx=c" DIV "d (c, d integers, d" NE "0).", "Then x=c" DIV "d" DIV "r=(bc)" DIV "(ad).",
          "bc and ad are integers and ad" NE "0, so x is rational.", "This is a contradiction: x is irrational.", "Hence the product is irrational.", NULL },
    };
    if(k <= 5) {
        head("Proof by contradiction");
        an("Copy the lines below");
        for(int i = 0; i < 10 && P[k][i]; i++) line(P[k][i], false);
        return true;
    }
    double p, q = NAN;
    if(!a[0][0] || !value_of(a[0], &p, 0, k == 8 ? "The number: a whole number" : "The interval's end: a number")) return e_why ? false : fail("Missing Value", k == 8 ? "Expression: the number" : "Expression, Number: the interval's ends", 0);
    if(k == 8) {                            /* a prime: no prime up to its root divides it */
        if(p < 2 || p != floor(p) || p > 100000) return fail("Range ERROR", "A whole number from 2 to 100000", 0);
        head("Is it prime? Divide by each prime up to its root");
        sy(ROOT "%J=%E, so only the primes up to %d are needed", p, sqrt(p), (int)floor(sqrt(p)));
        for(int d = 2; d * d <= p; d++) if(isprime(d)) {
            sy("%J" DIV "%d=%E%s", p, d, p / d, fmod(p, d) == 0 ? "" : ": not whole");
            if(fmod(p, d) == 0) { sy("%d is a factor: %J is not prime", d, p); an("Not prime: %d" MTM "%J", d, p / d); return true; }
        }
        sy("No prime up to its root is a factor, so %J is prime", p);
        an("%J is prime", p);
        return true;
    }
    if(!a[2][0]) return fail("Missing Value", "Expression, Number: the interval's two ends", 2);
    if(!value_of(a[2], &q, 2, "The interval's other end")) return false;
    double lo = p < q ? p : q, hi = p < q ? q : p;
    bool big = k == 6;
    head("Proof by contradiction");
    sy("Assume there is a %s number in %J<x<%J: call it x.", big ? "largest" : "smallest", lo, hi);
    sy("Let y=(x+%J)" DIV "2, halfway from x to %J.", big ? hi : lo, big ? hi : lo);
    if(big) sy("Then x<y<%J, so y is in the interval and is larger than x.", hi); else sy("Then %J<y<x, so y is in the interval and is smaller than x.", lo);
    sy("This is a contradiction: x was the %s.", big ? "largest" : "smallest");
    sy("Hence there is no %s number in %J<x<%J.", big ? "largest" : "smallest", lo, hi);
    an("Copy the lines below");
    return true;
}
/* x is of the kind of number the Letters row says */
static char proof_t[120];
static bool is_a(int are, double x) { return are == 6 ? x > 0 : are == 5 ? isprime((int)x) : are == 1 || are == 2 ? fmod(fabs(x), 2) == (are == 1) : true; }
/* EDXFIX2: v is (IS_EVEN, IS_ODD, IS_MULT of D) */
static bool r_is(int is, int D, int r) { return is == IS_ODD ? r % 2 == 1 : r % (is == IS_EVEN ? 2 : D) == 0; }
static char const *is_named(int is, int D, char *b, int size)
{
    if(is == IS_MULT) snprintf(b, size, "a multiple of %d", D); else snprintf(b, size, "%s", is_txt[is]);
    return b;
}
/* EDXFIX2: "given e is (odd), show the letter is (even)", by contradiction: assume it is not, every such letter, and e is
   never what was given (9MA0/01 Oct21 Q15ii: m^3+5 odd, m even). A case that is what was given: the statement is false */
static bool proof_given(cx e, int s, int is, cx q, int want)
{
    int64_t Q = 0;
    if(is > IS_MULT) return fail("Math ERROR", "Is: even, odd or a multiple of, for what is given", 1);
    if((is == IS_MULT || want == IS_MULT) && (!q || !c_integer(q, &Q) || Q < 2 || Q > 12)) return fail(q ? "Range ERROR" : "Missing Value", "Number: a multiple of 2 to 12", 2);
    int D = is == IS_MULT ? (int)Q : 2, M = want == IS_MULT ? (int)Q : 2, mod = D;
    while(mod % M) mod += D;
    if(mod > 12) return fail("Range ERROR", "Too many cases to write", 2);
    char g[32], w[32], t[120];
    char const *n = lname(s);
    is_named(is, D, g, sizeof g); is_named(want, M, w, sizeof w);
    bool any = false;                       /* what is given does happen for some letter */
    for(int r = 0; r < 2 * mod && !any; r++) { double v = ev_at(e, s, r, -1, 0); any = isfinite(v) && rel_true(v, is, D); }
    if(!any) { snprintf(t, sizeof t, "It is never %s:\ncheck the expression", g); static char ws[120]; strcpy(ws, t); return fail("Math ERROR", ws, 0); }
    int P = 'P' - 'A' == s ? 'Q' - 'A' : 'P' - 'A', cases = 0, k = 0;
    for(int r = 0; r < mod; r++) cases += !r_is(want, M, r);
    head("Proof by contradiction");
    snprintf(t, sizeof t, "Given: " R0 " is %s. To show: %s is %s", g, n, w); fw(t, e);
    char const *opp = want == IS_EVEN ? "odd" : want == IS_ODD ? "even" : NULL;
    if(opp) sy("Assume the opposite: %s is %s", n, opp); else sy("Assume the opposite: %s is not %s", n, w);
    for(int r = 0; r < mod; r++) {
        if(r_is(want, M, r)) continue;
        char h[60];
        if(r) snprintf(h, sizeof h, "%s=%d%s+%d", n, mod, lname(P), r); else snprintf(h, sizeof h, "%s=%d%s", n, mod, lname(P));
        if(cases > 1) sy("Case %d: %s", ++k, h); else sy("So %s, %s a whole number", h, lname(P));
        cx in, ge = cas_expand(cas_subst(e, s, mul_add(c_int(mod), c_sym(P), c_int(r))));
        if(!ge || cas_error) return fail("Math ERROR", NULL, 0);
        fw(R0 " = " R1, e, ge);
        int rr = split_by(ge, D, &P, 1, &in);
        if(rr < 0) return fail("Math ERROR", "Whole numbers times powers of the letter only", 0);
        if(rr) snprintf(t, sizeof t, "= %d(" R0 ") + %d", D, rr); else snprintf(t, sizeof t, "= %d(" R0 ")", D);
        fw(t, in);
        if(r_is(is, D, rr)) {
            sy("This is %s, and %s=%d is not %s: what the question says is not always true", g, n, r, w);
            an("False: try %s=%d", n, r);
            return true;
        }
        if(is == IS_MULT) sy("So it is not %s", g); else sy("The bracket is whole, so it is %s, not %s", is_txt[!is], g);
    }
    snprintf(t, sizeof t, "%s: " R0 " is %s", cases > 1 ? "Every case contradicts what is given" : "This contradicts what is given", g); fw(t, e);
    sy("So the assumption is wrong: %s is %s", n, w);
    an("True: %s is %s", n, w);
    return true;
}
/* EDXFIX2: a letter with an end ("n up to 4"): every case (9MA0/01 Oct21 Q15i) */
static bool proof_cases(cx e, cx q, int const *L, int nl, int is, int are, A)
{
    double lo = 1, hi;
    if(nl != 1) return fail("Math ERROR", "Letter from, to: one letter only", 0);
    if(is > IS_MOST) return fail("Math ERROR", "Letter from, to: not for this Is:", 1);
    if(!a[7][0]) return fail("Missing Value", "Letter to: the last number", 7);
    if((a[6][0] && !value_of(a[6], &lo, 6, "A whole number")) || !value_of(a[7], &hi, 7, "A whole number")) return false;
    if(lo != floor(lo) || hi != floor(hi) || hi < lo || hi - lo > 24 || fabs(lo) > 1e4) return fail("Range ERROR", "Whole numbers, at most 25 cases", 7);
    static char const *const rel[] = { "", "", "", ">", GE, "<", LE };
    char const *n = lname(L[0]);
    double bad = NAN;
    int k = 0;
    head("Proof by exhaustion: every case");
    for(double x = lo; x <= hi; x++) {
        if(are && are != 6 && are != 7 && !is_a(are, x)) continue;
        if(are == 6 && !(x > 0)) continue;
        double v = ev_at(e, L[0], x, -1, 0), w = q ? ev_at(q, L[0], x, -1, 0) : 0;
        if(!isfinite(v) || !isfinite(w)) return fail("Math ERROR", "No value in one of the cases", 0);
        if(is <= IS_MULT && v != floor(v)) return fail("Math ERROR", "Whole numbers only", 0);
        bool t = rel_true(v, is, w);
        k++;
        if(is >= IS_MORE) {
            snprintf(proof_t, sizeof proof_t, "%s=%s: " R0 "=%s, " R1 "=%s", n, gg(x), g5(v), g5(w)); fw(proof_t, e, q);
            sy("%E%s%E: %s", v, rel[is], w, t ? "true" : "false");
        }
        else sy("%s=%J: %J is %s%s%s", n, x, v, t ? "" : "not ", is_txt[is], is == IS_MULT ? mb(q) : "");
        if(!t && isnan(bad)) bad = x;
    }
    if(!k) return fail("Range ERROR", "No such number from there to there", 6);
    if(isfinite(bad)) { sy("It is false for %s=%J, so the statement is not true", n, bad); an("Not true: %s=%J", n, bad); return true; }
    sy("It is true in every case, so it is true for %s=%J to %J", n, lo, hi);
    an("Proved");
    return true;
}
static bool t_proof(A, uint8_t const *ch)
{
    enum { EX, IS, NUM, ARE, DO, STD, FROM, TO };
    if(ch[STD]) return proof_std(ch[STD], a);
    if(!a[EX][0]) return fail("Missing Value", "Expression: e.g. n" SQ "+n, or choose a standard proof", EX);
    bool ok = true;
    cx e = parse(a[EX], EX, &ok), q = a[NUM][0] ? parse(a[NUM], NUM, &ok) : 0;
    if(!ok) return false;
    int is = ch[IS] <= IS_ENDS ? ch[IS] : 0, are = ch[ARE], L[3];
    int nl = letters_of(e, L, 3);
    if(q) { int L2[3], n2 = letters_of(q, L2, 3); for(int i = 0; i < n2 && nl < 3; i++) { int j = 0; while(j < nl && L[j] != L2[i]) j++; if(j == nl) L[nl++] = L2[i]; } }
    if(!nl) return fail("Math ERROR", "Expression: with a letter in it (n, or a and b)", EX);
    if(board()->edx && ch[DO] >= 3) return nl == 1 ? proof_given(e, L[0], is, q, ch[DO] == 3 ? IS_EVEN : ch[DO] == 4 ? IS_ODD : IS_MULT) : fail("Math ERROR", "Given it: one letter only", EX);
    if(board()->edx && (a[FROM][0] || a[TO][0])) return proof_cases(e, q, L, nl, is, are, a);
    bool contra = ch[DO] == 2;              /* EDXFIX2: its words are a contradiction's in the whole-number proofs too */
    if(are == 8 || are == 9) {              /* consecutive odd (even) numbers: the second is the first + 2, 2n+1 (2n) */
        if(nl < 2) return fail("Math ERROR", "Consecutive: two letters, e.g. a+b", EX);
        cx n1 = mul_add(c_int(2), c_sym('N' - 'A'), c_int(are == 8)), n2 = c_add(n1, c_int(2));
        if(L[0] == 'N' - 'A' || L[1] == 'N' - 'A') return fail("Math ERROR", "Use the letters a and b", EX);
        head(are == 8 ? "Two consecutive odd numbers" : "Two consecutive even numbers");
        char t[60];
        snprintf(t, sizeof t, "Let %s = " R0 " and %s = " R1 ", n an integer", lname(L[0]), lname(L[1]));
        fw(t, n1, n2);
        e = cas_subst(cas_subst(e, L[0], n1), L[1], n2);
        if(q) q = sm_at(cas_subst(q, L[0], n1), L[1], n2);
        L[0] = 'N' - 'A'; nl = 1; are = 0;
        if(cas_error) return fail("Math ERROR", NULL, EX);
        next_part();
    }
    if(is == IS_DIFSQ) {                    /* 4k=(k+1)^2-(k-1)^2, 2k+1=(k+1)^2-k^2 (the specimen 7357/2 Q7b) */
        cx x = cas_expand(e), k = 0, p1, p2;
        int r = x && !cas_error ? split_by(x, 4, L, nl, &k) : -1;
        if(r) { cas_error = 0; r = x && split_by(x, 2, L, nl, &k) == 1 ? 1 : r; }
        if(r == 2) { head("Difference of two squares"); line("It is 2 more than a multiple of 4: a difference of two squares never is", false); an("Not true"); return true; }
        if(r != 0 && r != 1) return fail("Math ERROR", "No proof found this way", EX);
        p1 = sm(cas_expand(c_add(k, c_int(1)))); p2 = r ? k : sm(cas_expand(c_sub(k, c_int(1))));
        head("Write it as (  )" SQ "-(  )" SQ);
        fw("It is " R0, x);
        fw("Try (" R0 ")" SQ " - (" R1 ")" SQ ":", p1, p2);
        fw("= (" R0 ") - (" R1 ")", cas_expand(c_powi(p1, 2)), cas_expand(c_powi(p2, 2)));
        fw("= " R0 ": the same", x);
        fw("So it is always (" R0 ")" SQ " - (" R1 ")" SQ ", the difference of two squares", p1, p2);
        an("Proved");
        return !cas_error || fail("Math ERROR", NULL, EX);
    }
    if(is >= IS_MULT && !q) return fail("Missing Value", "Number: a multiple of, more than, ... what?", NUM);
    if(is == IS_DIGIT || is == IS_ENDS) {   /* the last digit, by exhaustion (7357/2 Jun22 Q6c; always: 7356/1 Jun18 Q7) */
        bool ends = is == IS_ENDS, prime = ends && are == 5;
        int64_t dg;
        if(nl != 1 || !c_integer(q, &dg) || dg < 0 || dg > 9) return fail("Math ERROR", "One letter; Number: a digit 0 to 9", NUM);
        head(are == 1 || are == 2 || prime ? "By exhaustion: every last digit it can have" : "By exhaustion: every last digit 0 to 9");
        if(prime) {
            line("A number ending in 0, 2, 4, 6 or 8 is a multiple of 2, one ending in 5 is a multiple of 5", false);
            line("So a prime greater than 5 ends in 1, 3, 7 or 9", false);
        }
        line("The last digit of the answer comes only from the last digit put in", false);
        int hit = -1;
        for(int i = 0; i < 10; i++) {
            if(prime ? i % 2 == 0 || i == 5 : are != 5 && are != 6 && !is_a(are, i)) continue;
            double v = ev_at(e, L[0], i, -1, 0);
            if(!isfinite(v) || v != floor(v)) return fail("Math ERROR", "Whole numbers only", EX);
            int r = (int)fmod(fabs(v), 10);
            sy("%s=%d: %J, last digit %d", lname(L[0]), i, v, r);
            if((r == (int)dg) != ends && hit < 0) hit = i;
        }
        if(ends) {
            if(hit < 0) { sy("The last digit is %d every time, so it always ends in %d", (int)dg, (int)dg); an("Proved"); }
            else { sy("It does not end in %d when %s ends in %d", (int)dg, lname(L[0]), hit); an("Not true: %s ends in %d", lname(L[0]), hit); }
        }
        else if(hit < 0) { sy("%d is never the last digit, so none ends in %d", (int)dg, (int)dg); an("Proved"); }
        else { sy("It can be %d: at %s=%d", (int)dg, lname(L[0]), hit); an("Not true: %s=%d", lname(L[0]), hit); }
        return true;
    }
    /* a counter example */
    if(ch[DO] == 1) {
        static double const in[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 40, 41, 0, -1, -2, -3 };
        static double const re[] = { 1, 0.5, 2, -1, -2, -0.5, 3, -3, 0.25, 4, 0, -4, 10 };
        bool real = are == 6 || are == 7;
        head("A counter example: one case that fails");
        int n = real ? (int)(sizeof re / sizeof *re) : (int)(sizeof in / sizeof *in);
        for(int w = 0; w < (nl > 1 ? n * n : n); w++) {
            double sv[S_COUNT], x0 = (real ? re : in)[w % n], x1 = (real ? re : in)[w / n];
            for(int i = 0; i < S_COUNT; i++) sv[i] = NAN;
            if(!is_a(are, x0) || (nl > 1 && !is_a(are, x1))) continue;
            sv[L[0]] = x0; if(nl > 1) sv[L[1]] = x1;
            double v = cas_eval(e, sv), qv = q ? cas_eval(q, sv) : 0;
            if(!isfinite(v) || !isfinite(qv) || rel_true(v, is, qv)) continue;
            if(nl > 1) sy("Try %s=%J, %s=%J", lname(L[0]), x0, lname(L[1]), x1); else sy("Try %s=%J", lname(L[0]), x0);
            fw(R0 " = " R1, e, nicen(v));
            sy("%s is not %s%s%s, so the statement is false", mt(nicen(v)), is_txt[is], is >= IS_MULT ? " " : "", is >= IS_MULT ? mt(nicen(qv)) : "");
            if(nl > 1) an("%s=%J, %s=%J", lname(L[0]), x0, lname(L[1]), x1); else an("%s=%J", lname(L[0]), x0);
            return true;
        }
        line("None found among small numbers: it may be true", false);
        answer_p("None found");
        return true;
    }
    if(is <= IS_MULT) {
        int64_t D64 = 2;
        if(is == IS_MULT && (!c_integer(q, &D64) || D64 < 2 || D64 > 12)) return fail("Range ERROR", "A multiple of 2 to 12", NUM);
        int D = (int)D64, want = is == IS_ODD ? 1 : 0;
        cx f = e;
        static char const new_[2] = { 'P', 'Q' };
        head(contra ? "Proof by contradiction" : is == IS_MULT ? "Write it as the number times an integer" : is == IS_ODD ? "Write it as 2" MTM "(integer)+1" : "Write it as 2" MTM "(integer)");
        if(contra) sy("Assume it is not always %s%s", is == IS_MULT ? "a multiple of " : is_txt[is], is == IS_MULT ? mt(q) : "");
        int N[3], cases = 1, mod = are == 1 || are == 2 || are == 3 ? 2 : D;
        if(nl > 2) return fail("Math ERROR", "At most two letters", EX);
        if(are == 4) {                      /* consecutive: the second letter is the first + 1 */
            if(nl > 1) { f = cas_subst(f, L[1], c_add(c_sym(L[0]), c_int(1))); sy("Consecutive: %s=%s+1", lname(L[1]), lname(L[0])); nl = 1; }
        }
        cx in;
        cx ex = cas_expand(f);
        if(!ex || cas_error) return fail("Math ERROR", NULL, EX);
        int r0 = are == 0 || are == 4 ? split_by(ex, D, L, nl, &in) : -1;     /* no cases needed */
        if(r0 == want) {
            fw("Multiply out: " R0, ex);
            char t[48];
            if(want) snprintf(t, sizeof t, "= %d(" R0 ") + 1", D); else snprintf(t, sizeof t, "= %d(" R0 ")", D);
            fw(t, in);
            sy("The bracket is an integer, so it is %s%s", is == IS_MULT ? "a multiple of " : is_txt[is], is == IS_MULT ? mt(q) : "");
            if(contra) line("This contradicts the assumption, so the statement is true", false);
            an("Proved");
            return true;
        }
        for(int i = 0; i < nl; i++) cases *= are == 1 || are == 2 || are == 3 ? 1 : mod;
        if(cases > 16) return fail("Range ERROR", "Too many cases to write", NUM);
        int rem = 0;
        char bad[100] = "";
        for(int w = 0; w < cases; w++) {
            cx g = f;
            char h[100] = "";
            for(int i = 0, z = w; i < nl; i++) {
                int r = are == 1 ? 1 : are == 2 ? 0 : are == 3 ? i == 0 : z % mod;
                z /= mod;
                N[i] = new_[i] - 'A';
                g = cas_subst(g, L[i], mul_add(c_int(mod), c_sym(N[i]), c_int(r)));
                int n = (int)strlen(h);
                snprintf(h + n, sizeof h - n, "%s%s=%d%c", i ? ", " : "", lname(L[i]), mod, new_[i] + 32);
                if(r) { n = (int)strlen(h); snprintf(h + n, sizeof h - n, "+%d", r); }
            }
            if(cases > 1) sy("Case %d: %s", w + 1, h); else sy("Let %s (whole numbers p%s)", h, nl > 1 ? ", q" : "");
            cx g1 = cas_expand(g);
            if(!g1 || cas_error) return fail("Math ERROR", NULL, EX);
            fw(R0 " = " R1, f, g1);
            int r = split_by(g1, D, N, nl, &in);
            if(r < 0) return fail("Math ERROR", "No proof found this way", EX);
            char t[48];
            if(r) snprintf(t, sizeof t, "= %d(" R0 ") + %d", D, r); else snprintf(t, sizeof t, "= %d(" R0 ")", D);
            fw(t, in);
            cx i2;
            if(is == IS_MULT && !r && cases == 1 && split_by(in, 2, N, nl, &i2) == 1) sy("The bracket is odd, so it is not a multiple of %d", 2 * D);
            cas_error = 0;
            rem |= 1 << r;
            if(r == want) continue;
            sy("This is not %s%s", is == IS_MULT ? "a multiple of " : is_txt[is], is == IS_MULT ? mt(q) : "");
            if(!bad[0]) snprintf(bad, sizeof bad, "%s", h);
            if(cases > 12) break;                   /* (two letters: not a hundred cases) */
        }
        if(bad[0]) {                                /* every case first: n^2 is 3k or 3k+1 (9MA0/02 Oct20 Q16) */
            int all = 0;
            char t[80] = "";
            for(int r = 0; r < D; r++) if(rem >> r & 1) {
                snprintf(t + strlen(t), sizeof t - strlen(t), r ? "%s%dk+%d" : "%s%dk", all ? " or " : "", D, r);
                all++;
            }
            bool some = cases <= 12 && all < D && D > 2 && strlen(t) < sizeof t - 1;      /* (full: nine or more by 11 or 12, never a list cut short) */
            if(some) sy("So it is always %s, k an integer", t);
            if(contra) {                            /* EDXFIX2: "the statement is false" was read as the question's */
                sy("So it is not always %s%s: it depends on %s", is == IS_MULT ? "a multiple of " : is_txt[is], is == IS_MULT ? mt(q) : "", lname(L[0]));
                line(board()->edx ? "If the question GIVES this as a fact and asks about the letter, choose Do: Given it" : "If the question GIVES this as a fact, this case can't happen: it is the contradiction", false);
                an("It depends on %s", lname(L[0]));
                return true;
            }
            sy("The statement is false when %s", bad);
            an("Not true: %s", bad);
            if(some) { snprintf(bad, sizeof bad, "Always %s", t); answer_text(bad); }
            return true;
        }
        sy("The brackets are integers, so it is always %s%s", is == IS_MULT ? "a multiple of " : is_txt[is], is == IS_MULT ? mt(q) : "");
        if(contra) line("This contradicts the assumption, so the statement is true", false);
        an("Proved");
        return true;
    }
    /* an inequality: everything on one side, a square that can't be negative */
    bool up = is == IS_MORE || is == IS_LEAST, strict = is == IS_MORE || is == IS_LESS;
    static char const *const no[7] = { "", "", "", LE, "<", GE, ">" }, *const ys[7] = { "", "", "", ">", GE, "<", LE };
    cx d = cas_together(up ? c_sub(e, q) : c_sub(q, e));
    if(!d || cas_error) return fail("Math ERROR", NULL, EX);
    cx tp = d, bt = c_int(1);
    if(c_type(d) == C_MUL || c_type(d) == C_POW) {
        int n = c_type(d) == C_MUL ? c_n(d) : 1;
        tp = c_int(1);
        for(int i = 0; i < n; i++) { cx w = c_type(d) == C_MUL ? c_arg(d, i) : d; int64_t p1, q1; if(c_type(w) == C_POW && c_rational(c_arg(w, 1), &p1, &q1) && p1 < 0) bt = c_mul(bt, c_pow(c_arg(w, 0), c_rat(-p1, q1))); else tp = c_mul(tp, w); }
    }
    bool con = ch[DO] == 2, frac = !c_is(bt, 1);
    cx tx = cas_expand(tp), sq = cas_factor(tx);
    if(!sq || cas_error) { cas_error = 0; sq = tx; }
    /* two letters, a^2-2ab+b^2: a square when its discriminant in the first is 0 */
    if(nl == 2 && c_type(sq) == C_ADD) {
        cx co[3], qx = cas_subst(tx, L[0], c_sym(S_X));
        if(cas_poly(qx, S_X, co, 2) == 2 && !cas_error) {
            cx ds = sm(cas_expand(c_sub(c_powi(co[1], 2), c_mul(c_int(4), c_mul(co[2], co[0])))));
            if(ds && !cas_error && c_is(ds, 0) && c_type(co[2]) == C_NUM) {
                cx in = cas_expand(c_add(c_sym(L[0]), c_div(co[1], c_mul(c_int(2), co[2]))));
                if(in && !cas_error) sq = c_mul(co[2], c_powi(in, 2));
            }
        }
        cas_error = 0;
    }
    /* a square times a positive number? */
    cx root = 0;
    int nf = c_type(sq) == C_MUL ? c_n(sq) : 1;
    bool good = true;
    for(int i = 0; i < nf; i++) {
        cx w = c_type(sq) == C_MUL ? c_arg(sq, i) : sq;
        int64_t p1;
        if(c_type(w) == C_NUM) { if(c_float(w) <= 0) good = false; }
        else if(c_type(w) == C_POW && c_integer(c_arg(w, 1), &p1) && p1 % 2 == 0 && p1 > 0) root = c_arg(w, 0);
        else good = false;
    }
    char t[80];
    if(good && root && (!frac || are == 6 || are == 1 || are == 2 || are == 5)) {
        head(con ? "Proof by contradiction" : "Start from a square");
        if(con) {
            if(nl > 1 && strict) sy("%s and %s are different", lname(L[0]), lname(L[1]));
            snprintf(t, sizeof t, "Assume " R0 " %s " R1, no[is]);
            fw(t, e, q);
            cx lh = cas_expand(c_mul(e, bt)), rh = cas_expand(c_mul(q, bt));
            lh = sm(lh); rh = sm(rh);
            if(frac) { snprintf(t, sizeof t, "Multiply by " R0 " (positive): " R1 " %s " R2, no[is]); fw(t, bt, lh, rh); }
            snprintf(t, sizeof t, R0 " %s 0", up ? no[is] : is == IS_LESS ? LE : "<");
            fw(t, tx);
            fw(t, sq);
            if(strict) {
                fw("But " R0 " is not 0, so " R1 " > 0", root, sq);
                line("This is a contradiction", false);
            }
            else fw("But a square is never negative: " R0 " " GE " 0. This is a contradiction", sq);
        }
        else {
            snprintf(t, sizeof t, strict ? R0 " > 0, as " R1 " is not 0" : R0 " " GE " 0: a square is never negative", 0);
            fw(t, sq, root);
            snprintf(t, sizeof t, R0 " %s 0", strict ? ">" : GE);
            fw(t, tx);
            if(frac) { snprintf(t, sizeof t, "Divide by " R0 " (positive): " R1 " %s 0", strict ? ">" : GE); fw(t, bt, up ? c_sub(e, q) : c_sub(q, e)); }
        }
        snprintf(t, sizeof t, "Hence " R0 " %s " R1, ys[is]);
        fw(t, e, q);
        an("Proved");
        return true;
    }
    if(nl == 1 && !frac) {                  /* a quadratic: complete the square */
        int s = L[0];
        cx x = c_sym(S_X), qf = cas_subst(tx, s, x), cs = cas_compsq(qf, S_X), co[3];
        if(cs && !cas_error && cas_poly(cas_expand(qf), S_X, co, 2) == 2) {
            double a2 = cas_eval(co[2], NULL), mn = cas_eval(sm_less(co[0], c_div(c_powi(co[1], 2), c_mul(c_int(4), co[2]))), NULL);
            if(a2 > 0 && (strict ? mn > 1e-12 : mn >= -1e-12)) {
                head("Complete the square");
                fw(up ? R0 " - (" R1 ") = " R2 : R1 " - (" R0 ") = " R2, e, q, cas_subst(tx, s, c_sym(s)));
                fw("= " R0, cas_subst(cs, S_X, c_sym(s)));
                sy("A square is never negative, so this is at least %s, which is %s 0", mt(nicen(mn)), strict ? "more than" : mn > 1e-12 ? "more than" : "at least");
                snprintf(t, sizeof t, "Hence " R0 " %s " R1 " for all " R2, ys[is]);
                fw(t, e, q, c_sym(s));
                an("Proved");
                return true;
            }
            fw("= " R0, cas_subst(cs, S_X, c_sym(s)));
        }
        cas_error = 0;
    }
    if(!frac && !con && c_type(tx) == C_ADD) {      /* 432y^2+162y^4: every term an even power, none below 0 (7357/2 Jun23 Q3) */
        bool all = true, cst = false;
        for(int i = 0; i < c_n(tx) && all; i++) {
            cx w = c_arg(tx, i);
            int nw = c_type(w) == C_MUL ? c_n(w) : 1;
            if(c_type(w) == C_NUM) cst = true;
            for(int j = 0; j < nw && all; j++) {
                cx g = c_type(w) == C_MUL ? c_arg(w, j) : w;
                int64_t p1;
                all = c_type(g) == C_NUM ? c_float(g) > 0 : c_type(g) == C_POW && c_integer(c_arg(g, 1), &p1) && p1 > 0 && p1 % 2 == 0;
            }
        }
        if(all && (cst || !strict)) {
            head("Multiply out: only even powers are left");
            cx ee = cas_expand(e);
            fw(R0 " = " R1, e, ee);
            fw(!up ? R1 " - (" R0 ") = " R2 : c_type(q) == C_NUM ? R0 " - " R1 " = " R2 : R0 " - (" R1 ") = " R2, up ? ee : e, q, tx);
            sy("An even power is never negative, so every term is %s 0", GE);
            snprintf(t, sizeof t, "Hence " R0 " %s " R1, ys[is]);
            fw(t, e, q);
            an("Proved");
            return true;
        }
    }
    return fail("Math ERROR", "No proof found. Is it true? Do: counter example", DO);
}

//--- Triangle: two sides and the area; a circle and a line; the factor theorem -------------------------------

/* Two sides and the area (7356/1 Jun18, 7357/3 Jun19): sin C=2Area/(ab), the acute and the obtuse angle, the third side */
static bool tri_area_given(A)
{
    int s = 0, an_ = 0;
    for(int i = 0; i < 3; i++) { s += a[i][0] != 0; an_ += a[3 + i][0] != 0; }
    return s == 2 && !an_ && a[6][0];
}
static bool t_triarea(A)
{
    double v[3] = { 0, 0, 0 }, ar;
    int u = 0;
    for(int i = 0; i < 3; i++) { if(!a[i][0]) { u = i; continue; } if(!value_of(a[i], &v[i], i, "A length")) return false; if(!(v[i] > 0)) return fail("Range ERROR", "A length: above 0", i); }
    if(!value_of(a[6], &ar, 6, "The area")) return false;
    int p = u == 0 ? 1 : 0, q = u == 2 ? 1 : 2;
    double sn = 2 * ar / (v[p] * v[q]);
    if(!(ar > 0) || sn > 1 + 1e-12) return fail("No Solution", "No triangle: the area is too big for these sides", 6);
    if(sn > 1) sn = 1;
    char U = 'A' + u;
    head("Area = ab sin C" DIV "2");
    sy("%J=%J" MTM "%J" MTM "sin %c" DIV "2", ar, v[p], v[q], U);
    sy("sin %c=2" MTM "%J" DIV "(%J" MTM "%J)=%J", U, ar, v[p], v[q], sn);
    double A1 = asin(sn) * 180 / DM_PI;
    int n = sn < 1 - 1e-12 ? 2 : 1;
    if(n == 2) sy("%c=%E" DEG " (acute) or 180" DEG "-%E" DEG "=%E" DEG " (obtuse)", U, A1, A1, 180 - A1); else sy("%c=90" DEG, U);
    char l[24];
    snprintf(l, sizeof l, "%c acute=", U); if(n == 1) l[1] = '=', l[2] = 0;
    ans_num(l, A1, DEG);
    if(n == 2) { snprintf(l, sizeof l, "%c obtuse=", U); ans_num(l, 180 - A1, DEG); }
    next_part();
    headf("Cosine rule: the side %c", 'a' + u);
    for(int i = 0; i < n; i++) {
        double g = i ? 180 - A1 : A1, c2 = v[p] * v[p] + v[q] * v[q] - 2 * v[p] * v[q] * cos(g * DM_PI / 180);
        if(n == 2) sy(i ? "If %c is obtuse:" : "If %c is acute:", U);
        sy("%c" SQ "=%J" SQ "+%J" SQ "-2" MTM "%J" MTM "%J" MTM "cos %E" DEG "=%J", 'a' + u, v[p], v[q], v[p], v[q], g, c2);
        snprintf(l, sizeof l, n == 1 ? "%c=" : i ? "%c (obtuse)=" : "%c (acute)=", 'a' + u);
        ans_num(l, sqrt(c2), "");
    }
    return true;
}

/* A line and the circle (centre C, radius squared r2): put in, the discriminant; a letter in the line: it touches */
static bool circle_line(char const *s, cx const *C, cx r2, int fld)
{
    bool ok = true;
    cx X = c_sym(S_X), Y = c_sym(24), e = parse(s, fld, &ok), c[4], q[3];
    if(!ok) return false;
    if(c_type(e) != C_REL) e = c_rel(R_EQ, Y, e);
    e = cas_expand(c_sub(c_arg(e, 0), c_arg(e, 1)));
    part_head("The line: put it in the circle's equation");
    bool up = c_free_of(e, 24);
    int s0 = up ? S_X : 24, s1 = up ? 24 : S_X;     /* the letter put in, and the one left */
    if(cas_poly(e, s0, c, 2) != 1 || cas_error) return fail("Math ERROR", "Line: like y=2x+1 or x+3y=10", fld);
    cx w = sm(cas_expand(c_neg(c_div(c[0], c[1]))));
    char t[80];
    snprintf(t, sizeof t, "%c = " R0, up ? 'x' : 'y');
    fw(t, w);
    cx in = c_sub(c_add(c_powi(c_sub(X, C[0]), 2), c_powi(c_sub(Y, C[1]), 2)), r2);
    fw(R0 " = " R1, c_add(c_powi(c_sub(up ? w : X, C[0]), 2), c_powi(c_sub(up ? Y : w, C[1]), 2)), r2);
    cx f = cas_expand(cas_subst(in, s0, w));
    if(cas_error || cas_poly(f, s1, q, 2) != 2) return fail("Math ERROR", "Line: like y=2x+1 or x+3y=10", fld);
    for(int i = 0; i < 3; i++) q[i] = sm(q[i]);
    /* whole numbers: times the bottom */
    fw(R0 " = 0", f);
    cx d = sm(cas_expand(c_sub(c_powi(q[1], 2), c_mul(c_int(4), c_mul(q[2], q[0])))));
    if(!d || cas_error) return fail("Math ERROR", NULL, fld);
    fw("b" SQ " - 4ac = " R0, d);
    int L[2], nl = letters_of(d, L, 2);
    if(nl == 1) {
        line("It touches the circle (a tangent) when b" SQ "-4ac = 0", false);
        cx r = zeros_of(d, L[0]);
        cas_work_reset();
        int m = !r || cas_error ? 0 : n_roots(r);
        cas_error = 0;
        if(!m) { line("No value makes it 0", false); an("Never a tangent"); return true; }
        for(int i = 0; i < m; i++) {
            cx v = root_at(r, i);
            char l[24];
            snprintf(l, sizeof l, "%s = " R0, lname(L[0])); fw(l, v);
            snprintf(l, sizeof l, "Touches: %s=", lname(L[0])); S->value(i ? strchr(l, ' ') + 1 : plab(l), v);
        }
        return true;
    }
    if(nl) return fail("Math ERROR", "One letter at most in the line", fld);
    double dv = cas_eval(d, NULL);
    if(dv < -1e-12) { line("Less than 0: no real solutions, so they never meet", false); an("Line misses circle"); return true; }
    line(dv > 1e-12 ? "More than 0: two solutions, so it cuts the circle twice" : "It is 0: one (repeated) solution, so the line touches: a tangent", false);
    if(dv > 1e-12) an("Cuts it twice"); else an("Touches: a tangent");
    cx r = zeros_of(f, s1);
    cas_work_reset();
    if(!r || cas_error) { cas_error = 0; return true; }
    for(int i = 0; i < n_roots(r); i++) {
        cx v = root_at(r, i);
        cx o = sm(cas_expand(cas_subst(w, s1, v)));
        cx pt[2] = { up ? o : v, up ? v : o };
        snprintf(t, sizeof t, "%c = " R0 ", %c = " R1, up ? 'y' : 'x', up ? 'x' : 'y');
        fw(t, v, o);
        S->value("Point ", c_list(pt, 2));
    }
    return !cas_error || fail("Math ERROR", NULL, fld);
}

/* Factor Theorem: x-3 is a factor of p(x): shown, or used to find a letter; then p(x) as factors, and its real roots
   (7357/2 Jun19 Q4, Jun22; 7357/1 Jun24; 7356/2 Jun19: "show that there is only one real root") */
static bool ft_root(char const *s, int fld, cx *r, cx *fa1)
{
    bool ok = true;
    cx f = parse(s, fld, &ok), c[3];
    if(!ok) return false;
    if(c_type(f) == C_REL || cas_poly(cas_expand(f), S_X, c, 1) != 1 || cas_error) return fail("Math ERROR", "Factor: like x-3 or 2x+1", fld);
    *fa1 = f;
    *r = sm_neg(c_div(c[0], c[1]));
    return true;
}
/* p(3)=(3)^3-7(3)+k, as typed with the root in brackets */
static void ft_put(char const *s, cx p, cx r)
{
    char o[200], rt[40];
    int n = 0;
    char const *q = strchr(s, '=');
    if(q) s = q + 1;
    snprintf(rt, sizeof rt, "(%s)", mt(r));
    n = snprintf(o, sizeof o, "p%s=", rt);
    for(; *s && n < (int)sizeof o - 44; s++) {
        if(*s == 'x') n += snprintf(o + n, sizeof o - n, "%s", rt);
        else if(*s == '^' && s[1] >= '0' && s[1] <= '9') { o[n++] = '\xe5'; o[n++] = (char)(0xc0 + *++s - '0'); }
        else if(*s == '^' && s[1] == '(' && isdigit((unsigned char)s[2]) && s[3] == ')') { o[n++] = '\xe5'; o[n++] = (char)(0xc0 + s[2] - '0'); s += 3; }
        else if(*s == '*') n += snprintf(o + n, sizeof o - n, MTM);
        else if(isalpha((unsigned char)*s)) o[n++] = (char)tolower((unsigned char)*s);
        else if(isdigit((unsigned char)*s) || strchr("+-(). ", *s)) o[n++] = *s;
        else { fw("p(" R0 ") = " R1, r, cas_subst_raw(p, S_X, r)); return; }
    }
    o[n] = 0;
    line(o, false);
}
static bool t_factor(A)
{
    bool ok = true;
    cx p = parse(a[0], 0, &ok), r[2], fa1[2];
    if(!ok) return false;
    if(c_type(p) == C_REL) p = c_arg(p, c_free_of(c_arg(p, 0), S_X) ? 1 : 0);
    if(!a[1][0]) return fail("Missing Value", "Factor: like x-3 or 2x+1", 1);
    int n = a[2][0] ? 2 : 1;
    for(int i = 0; i < n; i++) if(!ft_root(a[1 + i], 1 + i, &r[i], &fa1[i])) return false;
    int L[4], nl = 0, L0[4], m = letters_of(p, L0, 4);
    for(int i = 0; i < m; i++) if(L0[i] != S_X) L[nl++] = L0[i];
    char t[80];
    cx eq[2];
    int zero = 0, free_ = 0;
    head(nl ? "Factor theorem: the factor's root makes p(x) = 0" : "Factor theorem: put its root in p(x)");
    for(int i = 0; i < n; i++) {
        fw(R0 " = 0 when x = " R1, fa1[i], r[i]);
        eq[i] = sm(cas_expand(cas_subst(p, S_X, r[i])));
        if(!eq[i] || cas_error) return fail("Math ERROR", NULL, 0);
        ft_put(a[0], p, r[i]);
        snprintf(t, sizeof t, nl ? "= " R0 " = 0, as " R1 " is a factor" : "= " R0);
        /* V200AQAMATHS: 0 with a letter still in p(x): every value of it (it said "No value makes it a factor") */
        if(nl && c_is(eq[i], 0)) { fw("= 0, whatever the letters are, so " R0 " is a factor", fa1[i]); zero++; }
        else fw(t, eq[i], fa1[i]);
        if(!nl) {
            bool z = c_is(eq[i], 0);
            if(z) { fw("p(" R0 ") = 0, so " R1 " is a factor", r[i], fa1[i]); an(i ? "Also a factor" : "It is a factor"); }
            else { fw("This is not 0, so " R0 " is not a factor. The remainder is " R1, fa1[i], eq[i]); an("Not a factor"); S->value("Remainder=", eq[i]); return true; }
        }
    }
    /* 0 = 0 is true whatever the letters are (x^3-A^2x and x-A): the other factor says what they are, if there is one */
    if(nl && n == 2 && zero == 1) { if(c_is(eq[0], 0)) eq[0] = eq[1]; n = 1; }
    else if(nl && zero == n) { answer_p("Every value works"); line("True whatever the letter is", false); free_ = nl; nl = 0; }
    if(nl > n) {
        cx d = eq[0];
        if(n == 2) return fail("Math ERROR", "Too many letters for two factors", 0);
        val_p("", c_rel(R_EQ, d, c_int(0)));
        return true;
    }
    if(nl) {
        cx v[2] = { 0, 0 };
        for(int i = 0; i < nl; i++) {
            /* the first letter out of the first equation, put in the second */
            int k = nl == 2 ? 1 - i : 0;            /* (which letter now) */
            cx e = i == 0 ? eq[nl - 1] : cas_subst(eq[0], L[1], v[1]);
            if(nl == 2 && i == 0) {
                if(c_free_of(eq[0], L[0])) { int z = L[0]; L[0] = L[1]; L[1] = z; }
                cx s0 = zeros_of(eq[0], L[0]);
                cas_work_reset();
                if(s0 && c_type(s0) == C_LIST) s0 = c_n(s0) == 1 ? c_arg(s0, 0) : 0;
                if(s0 && c_type(s0) == C_REL) s0 = c_arg(s0, 1);
                if(!s0 || cas_error) return fail("Math ERROR", "No values found for the letters", 0);
                snprintf(t, sizeof t, "From the first: %s = " R0, lname(L[0])); fw(t, s0);
                e = sm(cas_expand(cas_subst(eq[1], L[0], s0)));
                fw("In the second: " R0 " = 0", e);
            }
            cx s1 = zeros_of(sm(e), L[k]);
            cas_work_reset();
            if(!s1 || cas_error) return fail("Math ERROR", "No value found for the letter", 0);
            int ns = n_roots(s1);
            if(ns < 1) return fail("No Solution", "No value makes it a factor", 0);
            for(int j = 0; j < ns; j++) {
                cx w = root_at(s1, j);
                snprintf(t, sizeof t, "%s = " R0, lname(L[k])); fw(t, w);
                snprintf(t, sizeof t, "%s=", lname(L[k])); if(nl == 1) S->value(j ? t : plab(t), w);
                v[k] = w;
            }
            if(ns > 1) return true;
        }
        if(nl == 2) for(int i = 0; i < 2; i++) {
            int k = (L[0] < L[1]) == (i == 0) ? 0 : 1;
            snprintf(t, sizeof t, "%s=", lname(L[k])); S->value(i ? t : plab(t), v[k]);
        }
        for(int i = 0; i < nl; i++) p = cas_subst(p, L[i], v[i]);
        p = cas_expand(p);
    }
    /* divide by the factor(s): their coefficients one by one */
    cx c[8];
    int dg = cas_poly(cas_expand(p), S_X, c, 7);
    if(cas_error || dg < 2) { cas_error = 0; return true; }
    part_head("Divide by the factor");
    if(nl) fw("p(x) = " R0, p);
    cx X = c_sym(S_X), left = c_int(1);
    for(int i = 0; i < n && dg > 1; i++) {
        cx f1[2], b[8], q = c_int(0);
        cas_poly(cas_expand(fa1[i]), S_X, f1, 1);
        b[dg - 1] = c[dg];
        for(int j = dg - 1; j > 0; j--) b[j - 1] = sm_add(c[j], c_mul(r[i], b[j]));
        if(!c_is(sm_add(c[0], c_mul(r[i], b[0])), 0) || cas_error) { cas_error = 0; return true; }
        dg--;
        for(int j = 0; j <= dg; j++) { c[j] = sm(c_div(b[j], f1[1])); q = c_add(q, c_mul(c[j], c_powi(X, j))); }
        left = c_mul(left, fa1[i]);
        p = q;
        fw("p(x) = " R0 "(" R1 ")", c_raw(C_MUL, (cx[]){ left, c_int(1) }, 1), q);
    }
    cx full = cas_factor(p);
    if(!full || cas_error) { cas_error = 0; full = p; }
    if(dg == 2) {
        cx d = sm(cas_expand(c_sub(c_powi(c[1], 2), c_mul(c_int(4), c_mul(c[2], c[0])))));
        double dv = cas_eval(d, NULL);
        if(dv < 0) {
            fw(R0 ": b" SQ "-4ac = " R1 " < 0, so it has no real roots", p, d);
            if(n == 1) fw("So x = " R0 " is the only real root", r[0]);
        }
        else if(c_cmp(full, p)) fw(R0 " = " R1, p, full);
    }
    cx all = c_mul(left, full);
    val_p("p(x)=", all);
    if(free_) {
        next_part();
        /* the other factor keeps its letter: which values give one real root, which all of them */
        if(dg != 2 || free_ > 1) return !cas_error || fail("Math ERROR", NULL, -1);
        cx d = sm(cas_expand(c_sub(c_powi(c[1], 2), c_mul(c_int(4), c_mul(c[2], c[0])))));
        head("Other roots: b" SQ "-4ac of the quadratic");
        fw(R0 " = 0: b" SQ "-4ac = " R1, p, d);
        cas_error = 0;
        for(int i = 0; i < 2; i++) {
            bool every = false;
            cx q = cas_solve_ineq(c_rel(i ? R_GE : R_LT, d, c_int(0)), L[0], &every);
            cas_work_reset();
            if(cas_error || (!q && !every)) { cas_error = 0; continue; }
            line(i ? "All its roots real: b" SQ "-4ac " GE " 0" : "No more real roots: b" SQ "-4ac < 0", false);
            if(every) { an(i ? "All roots real: always" : "Only one real root: always"); continue; }
            if(c_type(q) == C_LIST && !c_n(q)) { an(i ? "All roots real: never" : "Only one real root: never"); continue; }
            fw(R0, q);
            S->value(plab(i ? "All roots real: " : "Only one real root: "), q);
        }
        return !cas_error || fail("Math ERROR", NULL, -1);
    }
    part_head("Roots: p(x) = 0");
    double xs[8];
    cx vs[8];
    int nr = 0;
    for(int i = 0; i < n; i++) { bool had = false; for(int j = 0; j < nr; j++) had |= fabs(xs[j] - cas_eval(r[i], NULL)) < 1e-9; if(!had) { vs[nr] = r[i]; xs[nr++] = cas_eval(r[i], NULL); } }
    if(!c_free_of(p, S_X)) {
        double x2[6]; cx v2[6];
        cx z = zeros_of(p, S_X);
        cas_work_reset();
        int k = cas_error ? 0 : real_roots(z, x2, v2, 6);
        cas_error = 0;
        for(int i = 0; i < k && nr < 8; i++) { bool had = false; for(int j = 0; j < nr; j++) had |= fabs(xs[j] - x2[i]) < 1e-9; if(!had) { vs[nr] = v2[i]; xs[nr++] = x2[i]; } }
    }
    for(int i = 1; i < nr; i++) for(int j = i; j > 0 && xs[j] < xs[j - 1]; j--) { double q = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = q; cx w = vs[j]; vs[j] = vs[j - 1]; vs[j - 1] = w; }
    for(int i = 0; i < nr; i++) fw("x = " R0, vs[i]);
    if(nr == 1) line("Only one real root", false);
    val_p(nr > 1 ? "Roots " : "Only real root=", nr > 1 ? c_list(vs, nr) : vs[0]);
    return solved();
}

//--- Constant velocity or acceleration as vectors, i and j ----------------------------------------------------

/* 3i+4j (or (3,4)) into its two parts */
static bool ij_of(char const *s, cx *o, int fld)
{
    if(s[0] == '(' && strchr(s, ',')) return pt_of(s, o, fld);
    bool ok = true;
    cx e = parse(s, fld, &ok);
    if(!ok) return false;
    e = cas_expand(e);
    if(!c_free_of(e, 'T' - 'A') || !c_free_of(e, S_X)) return fail("Math ERROR", "It changes with t: use Variable Acceleration", fld);
    o[0] = sm(cas_diff(e, 'I' - 'A')); o[1] = sm(cas_diff(e, 'J' - 'A'));
    cx c0 = sm_at(cas_subst(e, 'I' - 'A', c_int(0)), 'J' - 'A', c_int(0));
    if(cas_error || !c_is(c0, 0) || !isfinite(cas_eval(o[0], NULL)) || !isfinite(cas_eval(o[1], NULL))) return fail("Math ERROR", "A vector: like 3i+4j or (3,4)", fld);
    return true;
}
static char const *vij(cx const *v)
{
    static char b[3][90];
    static int k;
    k = (k + 1) % 3;
    char x[40], y[40];
    snprintf(x, sizeof x, "%s", mt(v[0]));
    snprintf(y, sizeof y, "%s", mt(v[1]));
    if(!strcmp(y + 1, "1") && (y[0] == '-' || y[0] == '\x87')) y[1] = 0;
    if(!strcmp(x + 1, "1") && (x[0] == '-' || x[0] == '\x87')) x[1] = 0;
    bool z0 = c_is(v[0], 0), z1 = c_is(v[1], 0), ng = y[0] == '-' || y[0] == '\x87';
    snprintf(b[k], sizeof b[k], z0 && z1 ? "0" : "%s%s%s%s%s", z0 ? "" : !strcmp(x, "1") ? "" : x, z0 ? "" : "i", z0 || z1 || ng ? "" : "+", z1 || !strcmp(y, "1") ? "" : y, z1 ? "" : "j");
    return b[k];
}
/* v=3i-2\x86(3)j with its surds kept: as a line, and as an answer (lb 0: a line only) */
static void ij_put(char const *nm, char const *lb, cx const *v)
{
    char t[60];
    bool z0 = c_is(v[0], 0), z1 = c_is(v[1], 0), ng = cas_eval(v[1], NULL) < 0, u0 = c_is(v[0], 1), u1 = c_is(v[1], 1) || c_is(v[1], -1);
    cx w[2] = { v[0], ng && !z0 ? sm_neg(v[1]) : v[1] };
    if(z0 && z1) snprintf(t, sizeof t, "%s=0", nm);
    else snprintf(t, sizeof t, "%s=%s%s%s%s", nm, z0 ? "" : u0 ? "i" : R0 "i", z0 || z1 ? "" : ng ? "-" : "+", z1 ? "" : u1 && !(ng && z0) ? "" : R1, z1 ? "" : "j");
    fw(t, w[0], w[1]);
    if(lb) fa(lb, t, w[0], w[1]);
}
static cx ij_len(cx const *v) { return sm(c_sqrt(sm_add(c_powi(v[0], 2), c_powi(v[1], 2)))); }
static void vspeed(char const *what, char const *lb, cx const *v)
{
    char t[60];
    cx l = ij_len(v);
    snprintf(t, sizeof t, "%s = \x05(" R0 ")\x04" "2\x03 + (" R1 ")\x04" "2\x03\x03 = " R2, what);
    fw(t, v[0], v[1], l);
    S->value(lb, l);
}
/* its direction: the angle with i, and the bearing (i east, j north) */
static void vdirect(cx const *v)
{
    double x = cas_eval(v[0], NULL), y = cas_eval(v[1], NULL);
    if(!(hypot(x, y) > 0)) return;
    double an1 = atan2(y, x) * 180 / DM_PI, b = fmod(450 - an1, 360);
    if(x != 0 && y != 0) sy("Angle with %si: tan\xe5\xca(%E" DIV "%E)=%E" DEG " %s", x < 0 ? "-" : "", fabs(y), fabs(x), atan2(fabs(y), fabs(x)) * 180 / DM_PI, y > 0 ? "above" : "below");
    sy("Bearing (i east, j north): %s%E" DEG, brg0(g5(b)), b);
}
static bool t_vmove(A)
{
    enum { R, U, AC, T, E, V };
    cx r0[2] = { c_int(0), c_int(0) }, u[2], ac[2] = { c_int(0), c_int(0) }, e[2], v[2], tm = 0;
    bool gu = a[U][0], ga = a[AC][0], gt = a[T][0], ge = a[E][0], gv = a[V][0], ok = true;
    if(a[R][0] && !ij_of(a[R], r0, R)) return false;
    if(gu && !ij_of(a[U], u, U)) return false;
    if(ga && !ij_of(a[AC], ac, AC)) return false;
    if(ge && !ij_of(a[E], e, E)) return false;
    if(gv && !ij_of(a[V], v, V)) return false;
    if(gt) { tm = parse(a[T], T, &ok); if(!ok) return false; if(!(cas_eval(tm, NULL) > 0)) return fail("Range ERROR", "Time: a number above 0", T); }
    if(!gu && !ge && !gv) return fail("Missing Value", "Fill in the velocity, or the end position and the time", U);
    if(gu) {
        head("Speed: the size of the velocity");
        vspeed("Speed", plab("Speed="), u);
        vdirect(u);
    }
    if(!gu) {
        if(!gt && ge) return fail("Missing Value", "Time: from the start to the end position", T);
        if(ge) {
            cx d[2] = { sm_less(e[0], r0[0]), sm_less(e[1], r0[1]) };
            head("Displacement: end - start");
            sy("(%s)-(%s)", vij(e), vij(r0));
            sy("=%s", vij(d));
            vspeed("Distance", plab("Distance="), d);
            next_part();
            if(!ga && gv) {                 /* the end, the time and the velocity then */
                for(int i = 0; i < 2; i++) u[i] = sm_less(mul_div(c_int(2), d[i], tm), v[i]);
                head("s=(u+v)t" DIV "2, so u=2s" DIV "t-v");
                ij_put("u", plab(""), u);
                goto start;
            }
            if(!ga) {
                for(int i = 0; i < 2; i++) u[i] = sm(c_div(d[i], tm));
                head("Constant velocity: displacement" DIV "time");
                sy("v=(%s)" DIV "%s", vij(d), mt(tm));
                ij_put("v", plab(""), u);
                vspeed("Speed", "Speed=", u);
                vdirect(u);
                return solved();
            }
            for(int i = 0; i < 2; i++) u[i] = sm_less(c_div(d[i], tm), mul_div(ac[i], tm, c_int(2)));
            head("s=ut+at" SQ DIV "2, so u=s" DIV "t-at" DIV "2");
            ij_put("u", plab(""), u);
        }
        else {
            if(!ga || !gt) return fail("Missing Value", "Fill in the velocity at the start", U);
            for(int i = 0; i < 2; i++) u[i] = sm_less(v[i], c_mul(ac[i], tm));
            head("v=u+at, so u=v-at");
            ij_put("u", plab(""), u);
        }
    start:
        vspeed("Speed", "Speed at the start=", u);
        gu = true;
    }
    if(!ga && gv && gt) {
        next_part();
        for(int i = 0; i < 2; i++) ac[i] = sm(c_div(c_sub(v[i], u[i]), tm));
        head("a=(v-u)" DIV "t");
        sy("a=(%s-(%s))" DIV "%s", vij(v), vij(u), mt(tm));
        ij_put("a", plab(""), ac);
        vspeed("Size", "Size of a=", ac);
        ga = true;
    }
    else if(!ga && ge && gt) {
        cx d[2] = { sm_less(e[0], r0[0]), sm_less(e[1], r0[1]) };
        next_part();
        for(int i = 0; i < 2; i++) ac[i] = sm(mul_div(c_int(2), c_sub(d[i], c_mul(u[i], tm)), c_powi(tm, 2)));
        head("s=ut+at" SQ DIV "2, so a=2(s-ut)" DIV "t" SQ);
        sy("s=(%s)-(%s)=%s", vij(e), vij(r0), vij(d));
        ij_put("a", plab(""), ac);
        vspeed("Size", "Size of a=", ac);
        ga = true;
    }
    if(gv && !gt && !ga) {                  /* two directions: 7357/2 Jun23 Q18b */
        part_head("Angle between the two velocities");
        cx dt = sm_add(c_mul(u[0], v[0]), c_mul(u[1], v[1])), l1 = ij_len(u), l2 = ij_len(v);
        double g = cas_eval(dt, NULL) / (cas_eval(l1, NULL) * cas_eval(l2, NULL)), th = acos(g > 1 ? 1 : g < -1 ? -1 : g) * 180 / DM_PI;
        if(!isfinite(th)) return fail("Math ERROR", "A velocity of 0 has no direction", V);
        fw("cos " THETA " = " "\x01" R0 " \xa9 " R1 " + " R2 " \xa9 " R3 "\x02" R4 " \xa9 " R5 "\x03", u[0], v[0], u[1], v[1], l1, l2);
        sy(THETA "=%E" DEG ": the direction turns by this", th);
        ans_num("Turns by=", th, DEG);
        sy("Angle between the two paths, where it turns: 180" DEG "-%E" DEG "=%E" DEG, th, 180 - th);
        ans_num("Angle of the paths=", 180 - th, DEG);
        vspeed("The other speed", "Other speed=", v);
        if(!a[R][0]) return solved();
    }
    /* at time t (empty: in terms of t) */
    if(!gt) { NOT_USED(E); if(ga) NOT_USED(V); }
    next_part();
    cx tt = gt ? tm : c_sym('T' - 'A'), w[2], p[2];
    char ts[32];
    snprintf(ts, sizeof ts, "%s", gt ? mt(tm) : "t");
    if(ga) {
        for(int i = 0; i < 2; i++) w[i] = sm(cas_expand(c_add(u[i], c_mul(ac[i], tt))));
        head("Velocity: v=u+at");
        if(gt) { sy("v=%s+%s(%s)", vij(u), ts, vij(ac)); ij_put("v", plab(""), w); vspeed("Speed", "Speed then=", w); vdirect(w); }
        else { fw("v = (" R0 ")i + (" R1 ")j", w[0], w[1]); fa(plab(""), "v=(" R0 ")i+(" R1 ")j", w[0], w[1]); }
        next_part();
    }
    for(int i = 0; i < 2; i++) p[i] = sm(cas_expand(c_add(c_add(r0[i], c_mul(u[i], tt)), mul_div(ac[i], c_powi(tt, 2), c_int(2)))));
    head(ga ? "Position: start+ut+at" SQ DIV "2" : "Position: start+velocity" MTM "time");
    if(gt) for(int i = 0; i < 4; i++) {     /* the end and the later velocity, when typed: the same? */
        cx t0 = i < 2 ? p[i] : w[i - 2], t1 = i < 2 ? e[i] : v[i - 2];
        if((i < 2 ? ge : gv && ga) && fabs(cas_eval(t0, NULL) - cas_eval(t1, NULL)) > 0.01 * (1 + fabs(cas_eval(t1, NULL)))) return fail("Math ERROR", "The others don't lead to this:\ncheck them", i < 2 ? E : V);
    }
    if(gt && gv && !ga) return fail("Math ERROR", "The others don't lead to this:\ncheck them", V);
    if(gt) {
        if(ga) sy("r=%s+%s(%s)+%s" SQ "(%s)" DIV "2", vij(r0), ts, vij(u), ts, vij(ac)); else sy("r=%s+%s(%s)", vij(r0), ts, vij(u));
        ij_put("r", plab(""), p);
        vspeed("Distance from O", "Distance from O=", p);
    }
    else { fw("r = (" R0 ")i + (" R1 ")j", p[0], p[1]); fa(plab(""), "r=(" R0 ")i+(" R1 ")j", p[0], p[1]); }
    return solved();
}

//--- More steps for older types -------------------------------------------------------------------------------

/* A sum of powers under By Parts' "integral": term by term (7357/2 Jun22 Q5c) */
static bool poly_sum(char const *s)
{
    cx f = cas_ready() ? cas_parse(s) : 0, c[13];
    bool r = f && !cas_error && c_type(f) != C_MUL && cas_poly(cas_expand(f), S_X, c, 12) >= 0 && !cas_error && isfinite(ev_at(f, S_X, 0.7, -1, 0));
    cas_error = 0;
    return r;
}
static bool t_polyint(A)
{
    bool ok = true;
    if(!a[3][0] != !a[4][0]) return fail("Missing Value", "Fill in both limits, or neither", a[3][0] ? 4 : 3);
    cx f = parse(a[0], 0, &ok), P = cas_expand(f);
    if(!ok) return false;
    head("Integrate each term: power+1, divide by it");
    if(c_cmp(P, f)) fw("Multiply out: " R0 " = " R1, f, P);
    cx I = cas_expand(cas_integrate(P, S_X));
    cas_work_reset();
    if(!I || cas_error) return fail("Math ERROR", NULL, 0);
    if(!a[3][0]) {
        fw("Integral = " R0 " + c", I);
        val_p("Integral=", c_add(I, c_sym(S_C)));
        return true;
    }
    cx lo = parse(a[3], 3, &ok), hi = parse(a[4], 4, &ok);
    if(!ok) return false;
    cx h = sm_at(I, S_X, hi), l = sm_at(I, S_X, lo), v = sm_less(h, l);
    fw("Integral = " R0, I);
    fw("At " R0 ": " R1 "; at " R2 ": " R3, hi, h, lo, l);
    fw(R0 " - (" R1 ") = " R2, h, l, v);
    if(!solved()) return false;
    val_p("Integral=", v);
    return true;
}
/* First principles for sin kx, cos kx (in the specification with x\xe5\xde; 7357/2 Jun22 Q2) */
static bool chord_trig(cx f, cx x0, bool at)
{
    bool sn = c_kind(f) == F_SIN;
    cx u = c_arg(f, 0), k = sm(c_div(u, c_sym(S_X)));
    if(cas_error || !c_free_of(k, S_X) || !isfinite(cas_eval(k, NULL))) { cas_error = 0; return fail("Math ERROR", "Here: sin or cos of x, 2x, 3x", 0); }
    char kh[40] = "h", kx[60] = "x", ks[40] = "";
    if(!c_is(k, 1)) { snprintf(ks, sizeof ks, "%s", mt(k)); snprintf(kh, sizeof kh, "%sh", ks); snprintf(kx, sizeof kx, "%sx", ks); }
    if(at) snprintf(kx, sizeof kx, "%sa", ks);
    head("Gradient of the line AB (radians)");
    if(at) fw("a = " R0 " at A, a+h at B", x0);
    sy(sn ? "sin(%s+%s)=sin %s cos %s+cos %s sin %s" : "cos(%s+%s)=cos %s cos %s-sin %s sin %s", kx, kh, kx, kh, kx, kh);
    sy(sn ? "Gradient=(sin %s cos %s+cos %s sin %s-sin %s)" DIV "h" : "Gradient=(cos %s cos %s-sin %s sin %s-cos %s)" DIV "h", kx, kh, kx, kh, kx);
    sy(sn ? "=sin %s" MTM "(cos %s-1)" DIV "h+cos %s" MTM "sin %s" DIV "h" : "=cos %s" MTM "(cos %s-1)" DIV "h-sin %s" MTM "sin %s" DIV "h", kx, kh, kx, kh);
    part_head("As h\xe6\x9e" "0");
    sy("(cos %s-1)" DIV "h\xe6\x9e" "0 and sin %s" DIV "h\xe6\x9e%s", kh, kh, ks[0] ? ks : "1");
    cx d = sm(cas_diff(f, S_X)), v = at ? sm_at(d, S_X, x0) : d;
    if(cas_error) return fail("Math ERROR", NULL, 0);
    fw(at ? "So the gradient (the limit) is " R0 " = " R1 : "So dy/dx = " R0, at ? cas_subst_raw(d, S_X, x0) : d, v);
    val_p(at ? "Limit (gradient)=" : "dy/dx=", v);
    return true;
}
/* the size of a velocity or acceleration in t (7357/2 Jun22 Q17: 2e^t) */
static void va_size(char const *nm, cx i, cx j)
{
    cx s = cas_simplify(cas_expand(c_add(c_powi(i, 2), c_powi(j, 2))));
    if(!s || cas_error) { cas_error = 0; return; }
    if(c_type(s) == C_ADD) { cx g = cas_factor(s); if(g && !cas_error && c_type(g) == C_MUL) { bool trig = false; for(int n = 0; n < c_n(g); n++) trig |= c_type(c_arg(g, n)) == C_ADD; if(!trig) s = g; } cas_error = 0; }
    cx r = 0, size = 0;
    if(c_type(s) != C_ADD) {
        r = c_int(1);
        for(int n = 0; n < (c_type(s) == C_MUL ? c_n(s) : 1); n++) {
            cx w = c_type(s) == C_MUL ? c_arg(s, n) : s;
            if(c_type(w) == C_POW && c_type(c_arg(w, 0)) == C_ADD && c_is(c_arg(w, 1), 2)) size = c_fn(F_ABS, c_arg(w, 0));
            else r = c_mul(r, c_type(w) == C_POW ? c_pow(c_arg(w, 0), sm_div(c_arg(w, 1), c_int(2))) : c_sqrt(w));
        }
        r = sm(r);
        if(!r || cas_error || !c_free_of(r, S_I)) { cas_error = 0; r = 0; }
        else if(size) r = c_mul(r, size);                /* |t-2|: it is not negative before 2 */
    }
    char t[80];
    snprintf(t, sizeof t, "|%s| = \x05(" R0 ")\x04" "2\x03 + (" R1 ")\x04" "2\x03\x03", nm); fw(t, i, j);
    if(strstr(mt(i), "sin") || strstr(mt(i), "cos")) line("sin" SQ "+cos" SQ "=1:", false);
    fw(r ? "= \x05" R0 "\x03 = " R1 : "= \x05" R0 "\x03", s, r);
    snprintf(t, sizeof t, "|%s|=", nm);
    if(r) S->value(t, r);
}

//--- Two strings, logarithms, points and shapes, transformations (AQA 7357/2 Jun22 Q18, Q9, Q16; Jun19 Q15) ------

/* An object hangs from two strings: T1 cos A=T2 cos B across, T1 sin A+T2 sin B=W up */
static bool t_strings(A, uint8_t const *ch)
{
    enum { GV, S1_, S2_, DEP, MS, WT, T1_, T2_ };
    int m = ch[GV];
    double s[2], d = 0, th[2], v[4];
    char t[60];
    for(int i = 0; i < 2; i++) {
        if(!a[S1_ + i][0]) return fail("Missing Value", m == 2 ? "Each string's length" : "Each string's angle", S1_ + i);
        if(!value_of(a[S1_ + i], &s[i], S1_ + i, "A number")) return false;
    }
    if(m == 2) {
        if(!a[DEP][0]) return fail("Missing Value", "How far below the ceiling it hangs", DEP);
        if(!value_of(a[DEP], &d, DEP, "A number")) return false;
        for(int i = 0; i < 2; i++) if(!(d > 0 && s[i] > d)) return fail("Range ERROR", "A string is longer than the depth", S1_ + i);
        head("The angles, from the lengths");
        for(int i = 0; i < 2; i++) {
            th[i] = asin(d / s[i]) * 180 / DM_PI;
            sy("String %d: sin " THETA "=%J" DIV "%J, " THETA "=%E" DEG " to the ceiling", i + 1, d, s[i], th[i]);
        }
    }
    else for(int i = 0; i < 2; i++) {
        if(!(s[i] > 0 && s[i] < 90)) return fail("Range ERROR", "An angle between 0 and 90" DEG, S1_ + i);
        th[i] = m ? 90 - s[i] : s[i];
    }
    if(m == 2) { ans_num("Angle 1=", th[0], DEG); ans_num("Angle 2=", th[1], DEG); next_part(); }
    double c1 = cos(th[0] * DM_PI / 180), c2 = cos(th[1] * DM_PI / 180), s1 = sin(th[0] * DM_PI / 180), s2 = sin(th[1] * DM_PI / 180), k = c2 / c1;
    head("Across: the two pulls balance");
    if(m == 1) line("(angles from the vertical taken from 90" DEG ")", false);
    sy("T" S1 "cos %E" DEG "=T" S2 "cos %E" DEG, th[0], th[1]);
    sy("T" S1 "=(cos %E" DEG DIV "cos %E" DEG ")T" S2 "=%ET" S2, th[1], th[0], k);
    if(fabs(k - 1) > 1e-9) sy("T" S1 " is %E%% %s than T" S2, fabs(k - 1) * 100, k > 1 ? "more" : "less"); else line("The tensions are equal", false);
    an("T" S1 "=%ET" S2, k);
    /* one of m, W, T1, T2: 2g with g 9.8 */
    int got = -1;
    for(int i = 0; i < 4; i++) if(a[MS + i][0]) {
        bool ok = true;
        cx e = parse(a[MS + i], MS + i, &ok);
        if(!ok) return false;
        e = cas_subst(e, GS, c_flt(9.8));
        v[i] = cas_eval(e, NULL);
        if(!isfinite(v[i]) || !(v[i] > 0)) return fail("Range ERROR", "A number above 0", MS + i);
        if(got < 0) got = i;
    }
    if(got < 0) return true;
    next_part();
    double T2 = got == 3 ? v[3] : got == 2 ? v[2] / k : (got == 1 ? v[1] : v[0] * 9.8) / (k * s1 + s2), T1 = k * T2, W = T1 * s1 + T2 * s2;
    static char const nm[4][8] = { "Mass", "Weight", "T" S1, "T" S2 };
    for(int i = got + 1; i < 4; i++) if(a[MS + i][0] && !agree(a, MS + i, nm[i], v[i], i == 1 ? W : i == 2 ? T1 : T2)) return false;
    head("Up: the pulls hold the weight");
    sy("T" S1 "sin %E" DEG "+T" S2 "sin %E" DEG "=mg", th[0], th[1]);
    if(got >= 2) {
        if(got == 3) sy("T" S1 "=%E" MTM "%J=%E N", k, T2, T1); else sy("T" S2 "=%J" DIV "%E=%E N", T1, k, T2);
        sy("mg=%E" MTM "%E+%E" MTM "%E=%E N", T1, s1, T2, s2, W);
        sy("m=%E" DIV "9.8=%E kg", W, W / 9.8);
        ans_num(got == 3 ? "T" S1 "=" : "T" S2 "=", got == 3 ? T1 : T2, "N");
        ans_num("W=", W, "N"); ans_num("m=", W / 9.8, "kg");
    }
    else {
        snprintf(t, sizeof t, "%s", got == 1 ? gg(W) : g5(W));
        sy("%E" MTM "T" S2 MTM "%E+T" S2 MTM "%E=%s", k, s1, s2, t);
        sy("T" S2 "=%s" DIV "%E=%E N", t, k * s1 + s2, T2);
        sy("T" S1 "=%E" MTM "%E=%E N", k, T2, T1);
        ans_num("T" S1 "=", T1, "N"); ans_num("T" S2 "=", T2, "N");
    }
    return true;
}

/* An equation of logs with one base: powers in, one log, the log undone, then the letter; a root that a log can't take
   is thrown away (7357/2 Jun22 Q9: log2 x^3-log2 y^2=9, so x=8y^(2/3)) */
static cx pow_each(cx r, int64_t n)
{
    cx o = c_int(1);
    int m = c_type(r) == C_MUL ? c_n(r) : 1;
    for(int i = 0; i < m; i++) {
        cx w = c_type(r) == C_MUL ? c_arg(r, i) : r;
        int64_t p, q;
        if(c_type(w) == C_POW && c_rational(c_arg(w, 1), &p, &q)) o = c_mul(o, c_pow(c_arg(w, 0), c_rat(p, q * n)));
        else o = c_mul(o, c_pow(w, c_rat(1, n)));
    }
    return sm(o);
}
static cx p3_exp(cx e, int sym);
static bool log_of(cx e, int s)
{
    if(c_type(e) == C_FN && c_kind(e) == F_LN && !c_free_of(e, s)) return true;
    for(int i = 0; i < c_n(e); i++) if(log_of(c_arg(e, i), s)) return true;
    return false;
}
static bool t_logs(A)
{
    bool ok = true;
    cx e = parse(a[0], 0, &ok), base = 0;
    if(!ok) return false;
    if(c_type(e) != C_REL || c_kind(e) != R_EQ) return fail("Syntax ERROR", "An equation: with = in it", 0);
    /* V200AQAMATHS: the letter in a power and no log of it (5^(x-2)=7^20, e^(2x)-5e^x+6=0): ln of both sides, solve()'s own way */
    {
        int M[3], n = letters_of(e, M, 3), s = -1;
        if(a[1][0]) { cx w = parse(a[1], 1, &ok); if(!ok) return false; if(c_type(w) == C_SYM) s = c_kind(w); }
        for(int i = 0; s < 0 && i < n; i++) if(M[i] == S_X || n == 1) s = M[i];
        if(s >= 0 && !log_of(e, s) && p3_exp(e, s)) {
            char c[260];
            snprintf(c, sizeof c, "solve(%s,%s)", a[0], s == S_X ? "x" : (char[2]){ (char)('A' + s), 0 });
            if(!cmd(c, 0)) return false;
            head("The letter is in the power: take ln");
            put_rows(0, cmd_n);
            cx r = cas_last;
            char nm[12], l[16];
            snprintf(nm, sizeof nm, "%s=", s == S_X ? "x" : lname(s));
            if(!r || (c_type(r) == C_LIST && !c_n(r))) { put_answer(plab(""), NULL, 0); return true; }
            for(int i = 0; i < (c_type(r) == C_LIST ? c_n(r) : 1); i++) {
                cx w = c_type(r) == C_LIST ? c_arg(r, i) : r;
                if(c_type(w) == C_REL && c_kind(w) == R_EQ) w = c_arg(w, 1);
                snprintf(l, sizeof l, "or %s", nm);
                S->value(i ? l : plab(nm), w);
            }
            return true;
        }
    }
    char const *lb = strstr(a[0], "logb(");
    char lg[12] = "ln";
    if(lb) {
        char const *p = lb + 5;
        base = cas_parse_arg(&p);
        int64_t b = 0;
        if(!base || cas_error) return fail("Syntax ERROR", "Check each field", 0);
        if(c_integer(base, &b) && b > 1 && b < 10) snprintf(lg, sizeof lg, "log\xe5%c", (char)(0xd0 + b)); else snprintf(lg, sizeof lg, "log");
    }
    else if(strstr(a[0], "log(")) { base = c_int(10); snprintf(lg, sizeof lg, "log"); }
    double lnb = 1;
    if(base) { lnb = log(cas_eval(base, NULL)); if(!isfinite(lnb) || lnb == 0) return fail("Math ERROR", "The logs' base: a number", 0); }
    /* every term: c log(E), or a number */
    cx side[2] = { c_arg(e, 0), c_arg(e, 1) }, up = c_int(1), dn = c_int(1), arg[8];
    double k = 0;
    int na = 0, pw = 0;
    for(int s = 0; s < 2; s++) {
        cx z = cas_expand(side[s]);
        int n = c_type(z) == C_ADD ? c_n(z) : 1;
        for(int i = 0; i < n; i++) {
            cx w = c_type(z) == C_ADD ? c_arg(z, i) : z, E = 0, co = c_int(1);
            int m = c_type(w) == C_MUL ? c_n(w) : 1;
            for(int j = 0; j < m; j++) {
                cx f = c_type(w) == C_MUL ? c_arg(w, j) : w;
                if(!E && c_type(f) == C_FN && c_kind(f) == F_LN && !isfinite(cas_eval(f, NULL))) E = c_arg(f, 0); else co = c_mul(co, f);
            }
            if(!E) for(int j = 0; j < m; j++) {     /* ln 3: a log of a number, kept as one */
                cx f = c_type(w) == C_MUL ? c_arg(w, j) : w;
                if(c_type(f) != C_FN || c_kind(f) != F_LN) continue;
                double r = cas_eval(w, NULL) / cas_eval(f, NULL) * lnb;
                if(fabs(r - round(r)) < 1e-9 && round(r) != 0) { E = c_arg(f, 0); co = c_flt(r / lnb); break; }
            }
            double cv = cas_eval(co, NULL) * (E ? lnb : 1) * (s ? -1 : 1);
            if(!isfinite(cv)) return fail("Math ERROR", "Logs of one base, and numbers", 0);
            if(!E) { k -= cv; continue; }
            int64_t c = (int64_t)llround(cv);
            if(fabs(cv - (double)c) > 1e-9 || !c || na >= 8) return fail("Math ERROR", "Logs of one base, and numbers", 0);
            arg[na++] = E;
            cx Ep = c < -1 || c > 1 ? c_powi(E, (int)(c < 0 ? -c : c)) : E;
            if(c < -1 || c > 1) { if(!pw) head("Power law: n log A = log(A^n)"); pw = 1; char t[60]; snprintf(t, sizeof t, "%d%s(" R0 ") = %s(" R1 ")", (int)(c < 0 ? -c : c), lg, lg); fw(t, E, Ep); }
            if(c > 0) up = c_mul(up, Ep); else dn = c_mul(dn, Ep);
        }
    }
    if(!na) return fail("Math ERROR", "No log of a letter in it", 0);
    if(cas_error) return fail("Math ERROR", NULL, 0);
    char t[90];
    bool frac = !c_is(dn, 1);
    head(frac ? "Subtract: log A - log B = log(A" DIV "B)" : na > 1 ? "Add: log A + log B = log(AB)" : "One log");
    cx K = nicen(k);
    snprintf(t, sizeof t, frac ? "%s(\x01" R0 "\x02" R1 "\x03) = " R2 : "%s(" R0 ") = " R2, lg);
    fw(t, up, dn, K);
    head("Undo the log: the base to each side");
    cx val = base ? c_pow(base, K) : c_pow(c_sym(S_E), K), vv = sm(val);
    if(frac) fw("\x01" R0 "\x02" R1 "\x03 = " R2, up, dn, c_is(K, 0) ? c_int(1) : vv); else fw(R0 " = " R1, up, vv);
    if(base && !c_is(K, 0) && !c_is(K, 1)) { snprintf(t, sizeof t, "(%s\x04" R0 "\x03 = " R1 ")", mt(base)); fw(t, K, vv); }
    /* the letter */
    cx all = c_mul(up, dn);
    int L[3], nl = letters_of(all, L, 3), s = -1;
    if(nl < 1) return fail("Math ERROR", "No letter in it", 0);
    if(a[1][0]) { cx w = parse(a[1], 1, &ok); if(!ok) return false; if(c_type(w) == C_SYM) s = c_kind(w); }
    if(s < 0) for(int i = 0; i < nl; i++) if(L[i] == S_X || s < 0) s = L[i];
    bool in = false;
    for(int i = 0; i < nl; i++) in |= L[i] == s;
    if(!in) return fail("Math ERROR", "This letter is not in it", 1);
    cx rhs = c_mul(vv, dn), P = cas_expand(c_sub(up, rhs)), c[9];
    if(frac) fw(R0 " = " R1, up, sm(rhs));
    int dg = cas_poly(P, s, c, 8), low = -1;
    if(cas_error || dg < 1) { cas_error = 0; return fail("Math ERROR", "Can't find the letter from this", 0); }
    for(int i = 0; i < dg && low < 0; i++) if(!c_is(sm(c[i]), 0)) low = i;
    bool two = true;
    for(int i = low + 1; i < dg; i++) two = two && c_is(sm(c[i]), 0);
    char nm[8], ln_[24];
    snprintf(nm, sizeof nm, "%s=", lname(s)); snprintf(ln_, sizeof ln_, "%s = " R0, lname(s));
    if(two && low >= 0 && dg > low && nl > 1) {         /* x^3=512y^2: the cube root of each part */
        cx R = sm_neg(c_div(c[low], c[dg]));
        int n = dg - low;
        if(n > 1 && c_cmp(up, c_powi(c_sym(s), n))) { snprintf(t, sizeof t, "%s\x04" "%d\x03 = " R0, lname(s), n); fw(t, R); }
        cx r = n > 1 ? pow_each(R, n) : R;
        if(cas_error) return fail("Math ERROR", NULL, 0);
        fw(ln_, r);
        val_p(nm, r);
        return true;
    }
    cx z = zeros_of(P, s);
    cas_work_reset();
    if(!z || cas_error) return fail("Math ERROR", "Can't find the letter from this", 0);
    if(dg > 1) fw(R0 " = 0", P);
    bool any = false, first = true;
    for(int i = 0; i < n_roots(z); i++) {
        cx v = root_at(z, i);
        int bad = -1;
        double x = cas_eval(v, NULL);
        for(int j = 0; j < na && nl == 1; j++) if(!(ev_at(arg[j], s, x, -1, 0) > 0)) bad = j;
        if(nl == 1 && !isfinite(x)) continue;
        if(bad >= 0) { snprintf(t, sizeof t, "%s = " R0 ": no, " R1 " would not be above 0, and it has no log", lname(s)); fw(t, v, arg[bad]); continue; }
        fw(ln_, v);
        S->value(first ? plab(nm) : nm, v);
        any = true; first = false;
    }
    if(!any) { an("No Solution"); line("No value works", false); }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

/* a vector or point: (1,2), (1,2,3), 3i+4j-k: three parts, how many it has */
static bool pt3_of(char const *s, cx *o, int fld, int *dim)
{
    int n = 0;
    o[2] = c_int(0);
    if(s[0] == '(' && strchr(s, ',')) {
        char const *p = s + 1;
        while(n < 3) { o[n] = cas_parse_arg(&p); if(!o[n] || cas_error) return fail("Syntax ERROR", "A point: like (1,2) or i+2j", fld); n++; if(*p != ',') break; p++; }
        if(n < 2 || *p != ')') return fail("Syntax ERROR", "A point: like (1,2) or i+2j", fld);
        *dim = n;
        return true;
    }
    bool ok = true;
    cx e = parse(s, fld, &ok);
    if(!ok) return false;
    e = cas_expand(e);
    for(int i = 0; i < 3; i++) { o[i] = sm(cas_diff(e, 'I' - 'A' + i)); e = cas_subst(e, 'I' - 'A' + i, c_int(0)); }
    if(cas_error || !c_is(sm(e), 0)) return fail("Math ERROR", "A point: like (1,2) or i+2j", fld);
    *dim = c_is(o[2], 0) ? 2 : 3;
    return true;
}
static char const *vtx(cx const *v, int d)
{
    static char b[4][100];
    static int k;
    k = (k + 1) & 3;
    char p[3][30];
    for(int i = 0; i < 3; i++) snprintf(p[i], sizeof p[i], "%s", mt(v[i]));
    if(d == 2) snprintf(b[k], sizeof b[k], "(%s, %s)", p[0], p[1]); else snprintf(b[k], sizeof b[k], "(%s, %s, %s)", p[0], p[1], p[2]);
    return b[k];
}
static void vsub3(cx const *p, cx const *q, cx *o) { for(int i = 0; i < 3; i++) o[i] = sm(cas_expand(c_sub(p[i], q[i]))); }
/* u=kv? (k, or 0); a letter in them is found first: u's part over v's part the same */
static cx par_k(cx const *u, cx const *v, int d)
{
    cx k = 0;
    for(int i = 0; i < d; i++) if(!c_is(v[i], 0)) { k = sm(c_div(u[i], v[i])); break; }
    if(!k || cas_error || c_is(k, 0)) { cas_error = 0; return 0; }
    for(int i = 0; i < d; i++) if(!c_is(sm(cas_expand(c_sub(u[i], c_mul(k, v[i])))), 0)) { cas_error = 0; return 0; }
    return k;
}
/* -1: no letter. -2: can't. -3: no value of it makes them parallel (every part must have the same k, and a part of v that is
   0 needs 0 in u) */
static int par_never(int L)
{
    sy("So no value of %s makes them parallel", lname(L));
    return -3;
}
static int par_letter(cx *u, cx *v, int d, char const *nu, char const *nv)
{
    int L = -1;
    for(int i = 0; i < d; i++) { int l[2]; if(letters_of(u[i], l, 1) || letters_of(v[i], l, 1)) L = l[0]; }
    if(L < 0) return -1;
    head("Parallel: one is a number times the other");
    sy("%s=k" MTM "%s: %s=k%s", nu, nv, vtx(u, d), vtx(v, d));
    int r = -1;
    for(int i = 0; i < d && r < 0; i++) if(c_free_of(u[i], L) && c_free_of(v[i], L) && !c_is(v[i], 0)) r = i;
    for(int i = 0; i < d; i++) if(c_free_of(u[i], L) && c_is(v[i], 0) && !c_is(u[i], 0)) { fw("k" MTM "0 is never " R0, u[i]); return par_never(L); }
    if(r < 0) return -2;
    cx k = sm(c_div(u[r], v[r]));
    for(int i = r + 1; i < d; i++) if(c_free_of(u[i], L) && c_free_of(v[i], L) && !c_is(sm_less(u[i], c_mul(k, v[i])), 0)) {
        fw("k = " R0 " \xb9 " R1 " = " R2, u[r], v[r], k);
        fw("but " R0 " " NE " " R1 " \xa9 " R2, u[i], k, v[i]);
        return par_never(L);
    }
    for(int i = 0; i < d; i++) if(!c_free_of(u[i], L) || !c_free_of(v[i], L)) {
        cx z = cas_solve(c_rel(R_EQ, u[i], c_mul(k, v[i])), L);
        cas_work_reset();
        if(z && c_type(z) == C_LIST) z = c_n(z) == 1 ? c_arg(z, 0) : 0;
        if(z && c_type(z) == C_REL) z = c_arg(z, 1);
        if(!z || cas_error) { cas_error = 0; return -2; }
        char t[60], nm[8];
        fw("k = " R0 " \xb9 " R1 " = " R2, u[r], v[r], k);
        fw(R0 " = " R1 " \xa9 " R2, u[i], k, v[i]);
        snprintf(t, sizeof t, "%s = " R0, lname(L)); fw(t, z);
        for(int j = 0; j < d; j++) {                /* (the letter in another part too: the same value there?) */
            cx uj = sm_at(u[j], L, z), vj = sm_at(v[j], L, z);
            if(!c_is(sm(cas_expand(c_sub(uj, c_mul(k, vj)))), 0)) { fw("but then " R0 " " NE " " R1 " \xa9 " R2, uj, k, vj); return par_never(L); }
        }
        snprintf(nm, sizeof nm, "%s=", lname(L));
        val_p(nm, z);
        for(int j = 0; j < d; j++) { u[j] = sm_at(u[j], L, z); v[j] = sm_at(v[j], L, z); }
        return L;
    }
    return -2;
}
static cx vlen3(cx const *v, int d) { cx s = c_int(0); for(int i = 0; i < d; i++) s = c_add(s, c_powi(v[i], 2)); return sm(c_sqrt(sm(s))); }
static bool t_shape(A)
{
    enum { PA, PB, PC, PD, DIR };
    cx p[4][3], dir[3], AB[3], BC[3];
    int d = 2, m;
    for(int i = 0; i < 4; i++) if(a[i][0]) { if(!pt3_of(a[i], p[i], i, &m)) return false; if(m > d) d = m; }
    if(a[DIR][0]) { if(!pt3_of(a[DIR], dir, DIR, &m)) return false; if(m > d) d = m; }
    if(!a[PA][0] || !a[PB][0]) return fail("Missing Value", "Fill in A and B", a[PA][0] ? PB : PA);
    if(!a[PC][0] && a[PD][0]) return fail("Missing Value", "Fill in C", PC);
    if(!a[PC][0] && !a[DIR][0]) return fail("Missing Value", "Fill in C, or what AB is parallel to", PC);
    vsub3(p[PB], p[PA], AB);
    head("AB = b - a");
    sy("AB=%s-%s=%s", vtx(p[PB], d), vtx(p[PA], d), vtx(AB, d));
    if(cas_error) return fail("Math ERROR", NULL, PA);
    if(a[DIR][0]) {
        int r = par_letter(AB, dir, d, "AB", "direction");
        if(r == -2) return fail("Math ERROR", "One letter, in one part", PB);
        cx k = r == -3 ? 0 : par_k(AB, dir, d);
        if(r == -1) head("Is it parallel?");
        if(r == -3) an("Never parallel");
        else if(k) { fw("AB = " R0 " times the direction, so it is parallel", k); if(r < 0) an("AB is parallel"); }
        else {
            for(int i = 0; i < d; i++) if(!c_is(dir[i], 0)) fw(R0 " \xb9 " R1 " = " R2, AB[i], dir[i], sm(c_div(AB[i], dir[i])));
            line("Not the same number, so AB is not parallel to it: A and B are not on one line in this direction", false);
            an("Not parallel");
        }
        if(!a[PC][0]) return solved();
        next_part();
    }
    vsub3(p[PC], p[PB], BC);
    if(!a[PD][0]) {
        head("Are A, B and C in one line?");
        sy("BC=%s", vtx(BC, d));
        int r = par_letter(AB, BC, d, "AB", "BC");
        if(r == -2) return fail("Math ERROR", "One letter, in one part", PC);
        cx k = r == -3 ? 0 : par_k(AB, BC, d);
        if(r == -3) { an("Never in one line"); return solved(); }
        if(k) { fw("AB = " R0 " BC: parallel, and B is on both,", k); line("so A, B and C are in one line (collinear)", false); if(r < 0) an("In one line"); }
        else { line("AB is not a number times BC: not in one line", false); an("Not in one line");
            if(r < 0) { cx D[3]; for(int i = 0; i < d; i++) D[i] = sm_less(p[PC][i], AB[i]); line("If ABCD is a parallelogram, DC=AB:", false); sy("D=c-AB=%s", vtx(D, d)); an("Corner D=%s", vtx(D, d)); } }
        cx l1 = vlen3(AB, d), l2 = vlen3(BC, d);
        fw("|AB| = " R0 ", |BC| = " R1, l1, l2);
        S->value("|AB|=", l1); S->value("|BC|=", l2);
        return solved();
    }
    cx DC[3], AD[3];
    vsub3(p[PC], p[PD], DC); vsub3(p[PD], p[PA], AD);
    sy("DC=%s", vtx(DC, d)); sy("BC=%s, AD=%s", vtx(BC, d), vtx(AD, d));
    bool any = false;
    for(int i = 0; i < d; i++) { int l[1]; any |= letters_of(AB[i], l, 1) || letters_of(BC[i], l, 1) || letters_of(DC[i], l, 1) || letters_of(AD[i], l, 1); }
    if(any) return fail("Math ERROR", "ABCD: numbers only", PD);
    cx k1 = par_k(AB, DC, d), k2 = par_k(BC, AD, d), l1 = vlen3(AB, d), l2 = vlen3(BC, d);
    cx dot = c_int(0);
    for(int i = 0; i < d; i++) dot = c_add(dot, c_mul(AB[i], BC[i]));
    bool sq = c_is(sm(dot), 0), eq = c_is(sm_less(c_powi(l1, 2), c_powi(l2, 2)), 0);
    if(!solved()) return false;
    S->value("|AB|=", l1); S->value("|BC|=", l2);
    head("Which shape is ABCD?");
    if(par_k(AB, BC, d) && par_k(DC, BC, d)) { line("AB, BC and DC are all parallel: A, B, C and D are in one line", false); an("No shape: one line"); return true; }
    if(k1 && c_is(k1, 1)) {
        line("AB=DC: those sides are equal and parallel, so ABCD is a parallelogram", false);
        fw("|AB| = " R0 ", |BC| = " R1, l1, l2);
        line(eq ? "Sides next to each other are equal, so it is a rhombus" : "Sides next to each other are not equal, so it is not a rhombus", false);
        fw(sq ? "AB.BC = " R0 ": a right angle" : "AB.BC = " R0 ", not 0: no right angle, so not a rectangle", sm(dot));
        an("%s", sq && eq ? "ABCD is a square" : sq ? "It is a rectangle" : eq ? "It is a rhombus" : "A parallelogram");
        return true;
    }
    if(k1 || k2) {
        cx k = k1 ? k1 : k2;
        fw(k1 ? "AB = " R0 " DC, so AB and DC are parallel" : "BC = " R0 " AD, so BC and AD are parallel", k);
        if(cas_eval(k, NULL) < 0) {
            line("but they go opposite ways: two sides cross, so A, B, C, D is not the order round the shape", false);
            an("ABCD crosses itself");
            an(k1 ? "ABDC: %s" : "ACBD: %s", c_is(k, -1) ? "a parallelogram" : "a trapezium");
            return true;
        }
        line("but they are not equal: ABCD is a trapezium, not a parallelogram", false);
        an("A trapezium");
        return true;
    }
    line("AB is not a number times DC, nor BC times AD: no parallel sides", false);
    an("No parallel sides");
    return true;
}

/* y=af(bx+c)+d from y=f(x): the moves in order, a point, and the new equation */
static bool t_trans(A)
{
    enum { F, TA, TB, TC, TD, PT };
    bool ok = true;
    cx v[4];
    static int const def[4] = { 1, 1, 0, 0 };
    for(int i = 0; i < 4; i++) { v[i] = a[TA + i][0] ? parse(a[TA + i], TA + i, &ok) : c_int(def[i]); if(!ok) return false; if(!isfinite(cas_eval(v[i], NULL))) { int l[1]; if(!letters_of(v[i], l, 1) || i < 2) return fail("Math ERROR", "A number", TA + i); } }
    if(c_is(v[0], 0) || c_is(v[1], 0)) return fail("Range ERROR", "Not 0", c_is(v[0], 0) ? TA : TB);
    if(c_is(v[0], 1) && c_is(v[1], 1) && c_is(v[2], 0) && c_is(v[3], 0)) return fail("Missing Value", "The numbers in y=af(bx+c)+d", TA);
    head("From y=f(x), in this order");
    int n = 0;
    if(!c_is(v[2], 0)) { { double cv = cas_eval(v[2], NULL); fw("Translation by (" R0 ", 0)", sm_neg(v[2])); if(isfinite(cv)) line(cv < 0 ? "(x minus a number: to the right)" : "(x plus a number: to the left)", false); } n++; }
    double b = cas_eval(v[1], NULL), k = cas_eval(v[0], NULL);
    if(fabs(b) != 1) { fw("Stretch, scale factor " R0 ", parallel to the x-axis (1" DIV "b)", sm(c_div(c_int(1), b < 0 ? c_neg(v[1]) : v[1]))); n++; }
    if(b < 0) { line("Reflection in the y-axis", false); n++; }
    if(fabs(k) != 1) { fw("Stretch, scale factor " R0 ", parallel to the y-axis", k < 0 ? sm_neg(v[0]) : v[0]); n++; }
    if(k < 0) { line("Reflection in the x-axis", false); n++; }
    if(!c_is(v[3], 0)) { fw("Translation by (0, " R0 ")", v[3]); n++; }
    an(n > 1 ? "%d moves: see below" : "One move: see below", n);
    if(a[PT][0]) {
        cx p[2];
        if(!pt_of(a[PT], p, PT)) return false;
        next_part();
        cx nx[2] = { sm(c_div(c_sub(p[0], v[2]), v[1])), sm_add(c_mul(v[0], p[1]), v[3]) };
        head("Where the point goes");
        fw("bx+c = " R0 ", so x = " R1, p[0], nx[0]);
        fw("y = " R0 " \xa9 " R1 " + " R2 " = " R3, v[0], p[1], v[3], nx[1]);
        val_p("Point ", c_list(nx, 2));
    }
    if(a[F][0]) {
        cx f = parse(a[F], F, &ok);
        if(!ok) return false;
        part_head("The new equation: bx+c for each x");
        cx g = mul_add(v[0], cas_subst_raw(f, S_X, mul_add(v[1], c_sym(S_X), v[2])), v[3]), h = sm(g);
        fw("y = " R0, g);
        if(cas_error) return fail("Math ERROR", NULL, F);
        val_p("y=", h);
        /* a power of x: a stretch in y is one in x too (7357/2 Jun22 Q8b: are both correct?) */
        double f1 = ev_at(f, S_X, 1, -1, 0), f2 = ev_at(f, S_X, 2, -1, 0), f3 = ev_at(f, S_X, 3, -1, 0), e = f2 / f1 > 0 ? log2(f2 / f1) : 0;
        if(n == 1 && k > 0 && k != 1 && isfinite(f1) && isfinite(f3) && fabs(e) > 0.1 && fabs(f3 - f1 * pow(3, e)) < 1e-9 * fabs(f3)) {
            part_head("In the x-direction instead");
            cx kx = sm(c_pow(v[0], c_neg(c_div(c_int(1), nicen(e)))));
            if(kx && !cas_error) {
                line("The curve is a power of x, so one stretch does it either way:", false);
                fw("scale factor " R0 " parallel to the y-axis, or " R1 " parallel to the x-axis", v[0], kx);
                fw("x" DIV R0 " for x: y = " R1, kx, h);
                line("Both are correct", false);
                fa(plab("Or in x: "), "scale factor " R0, kx);
            }
            cas_error = 0;
        }
    }
    return solved();
}

//--- An integral from given ones -----------------------------------------------------------------------------

static bool t_intgiven(A)
{
    enum { A1, B1, V1, A2, B2, V2, FA, FB, K, C0 };
    double v[10];
    bool two = a[V2][0] != 0;
    for(int i = 0; i < 10; i++) {
        v[i] = i == K ? 1 : 0;
        if(!two && i >= A2 && i <= V2) continue;
        if(!a[i][0]) { if(i >= K) continue; return fail("Missing Value", "The numbers on the integral signs, and their values", i); }
        if(!value_of(a[i], &v[i], i, "A number")) return false;
    }
    /* c1[a1,b1]+c2[a2,b2]=[fa,fb]: ends counted with their signs */
    int c1 = 0, c2 = 0;
    bool got = false;
    for(int i = 0; i < 9 && !got; i++) {
        c1 = i % 3 - 1; c2 = i / 3 - 1;
        if(!two && c2) continue;
        double p[6] = { v[A1], v[B1], v[A2], v[B2], v[FA], v[FB] };
        int w[6] = { -c1, c1, -c2, c2, 1, -1 };
        got = true;
        for(int j = 0; j < 6; j++) { int s = 0; for(int k = 0; k < 6; k++) if(p[k] == p[j]) s += w[k]; if(s) got = false; }
    }
    if(!got) return fail("Math ERROR", "These don't join up to give it", FA);
    double r = c1 * v[V1] + c2 * v[V2];
    head("Join or take away the integrals");
    if(c1 && c2) sy("From %J to %J: %s%B%s%B=%J", v[FA], v[FB], c1 < 0 ? MMN : "", v[V1], c2 < 0 ? MMN : "+", v[V2], r);
    else sy("From %J to %J: %J", v[FA], v[FB], r);
    if(c1 < 0 && !c2) line("The other way round: a minus", false);
    ans_num("Integral=", r, "");
    if(a[K][0] || a[C0][0]) {
        double s = v[K] * r + v[C0] * (v[FB] - v[FA]);
        part_head("Of kf(x)+c: k" MTM "integral + c" MTM "(width)");
        sy("%J" MTM "%B+%B" MTM "(%J-%B)=%J", v[K], r, v[C0], v[FB], v[FA], s);
        ans_num("Integral=", s, "");
    }
    return true;
}

//--- Assumptions and comments ---------------------------------------------------------------------------------

/* one mark each: AQA 7357/2 Jun23 Q6c(ii), Q9b, Q19c; Jun19 Q14c, Q17b; Nov20 Q13b, Q18b(ii); Jun24 Q7b(ii), Q19a(ii), Q21d; Jun25 Q13b, Q16c */
static bool t_assume(uint8_t const *ch)
{
    static char const *const T[][7] = {
        { "Refine, improve a model", "Find what the question says really changes. Its number in the model must not be constant: put a function of t in its place.", "y=a+b sin(kt): a is the middle level. The water level changes: a must vary.", "y=a+b sin(kt): the swings get smaller: b must get smaller with time.", "Growth for ever: use one with a limit, y=L-Ae^(-kt).", "Motion: put in air resistance that increases with the speed.", NULL },
        { "What a constant means", "y=a+bx: a is y when x=0; b is how much y changes when x goes up by 1.", "y=ax^b: a is y when x=1.", "y=ab^x: a is y when x=0; b is what y is multiplied by when x goes up by 1.", "y=Ae^(kx): A is y when x=0.", "Say it in the question's words, with its units.", NULL },
        { "String, rope, cable, wire", "It is inextensible (does not stretch), so both objects have the same acceleration.", "It is light: its own weight is ignored, so the tension is the same all along it.", "It stays taut and in line with the motion.", NULL },
        { "Rod, tow bar", "The rod is rigid: it does not bend or stretch, so both parts have the same acceleration.", "The rod is light: its own weight is ignored.", "The rod is horizontal, in line with the motion.", NULL },
        { "Beam, plank, uniform rod", "It is uniform: its weight acts at its middle (centre).", "It is rigid: it does not bend.", "The objects on it are particles: each weight acts at one point.", NULL },
        { "Ball, stone, thrown or falling", "It is a particle: its size does not matter and it does not spin.", "There is no air resistance: its weight is the only force.", "g is constant (9.8).", "It starts at the height given (ground level if none is given).", NULL },
        { "Pulley, peg, smooth surface", "The pulley is smooth: no friction, so the tension is the same on both sides.", "The pulley is light (no mass).", "The surface is smooth: no friction.", "The object does not reach the pulley.", NULL },
        { "Friction when it is at rest", "At rest, friction is only as big as it needs to be: F" LE MU "R.", "F=" MU "R is true only when it is moving, or about to move.", "So " MU " found from F=" MU "R may be wrong: it is the least value " MU " can have.", NULL },
        { "Constant acceleration or speed", "The acceleration would not stay constant: the speed cannot increase for ever.", "Resistance (drag) increases as the speed increases, so the acceleration gets smaller.", "The driving force changes: a person gets tired, a driver changes gear.", "The average velocity is known, but the velocity may have changed on the way.", NULL },
        { "A better mechanics model", "Include air resistance that increases with the speed.", "Let the driving force (or resistance) change with time or speed.", "Use its size and shape: it is not a particle.", "Include the mass and the stretch of the string.", NULL },
        { "Predicting outside the data", "The prediction is outside the years (values) of the data: extrapolation. The pattern may not continue.", "___ may suddenly rise or fall for another reason: a pandemic, a shortage, a new law, new technology, a change of price. Say which, with the question's own words for ___.", NULL },
        { "A growth model for a long time", "The model says ___ grows for ever. In reality there is a limit: space, food, people, money.", "The rate may change: weather, disease, season, competition.", "___ is a whole number, but the model gives decimals.", NULL },
        { "A decay or cooling model", "The model never reaches 0 (or goes below the room's temperature), but ___ does.", "The conditions change: the room's temperature, someone opens it, more is added.", "For large times the model's value is too small to measure.", NULL },
        { "A model that gives a negative", "Put the value in: the model gives a negative ___, which is impossible, so it can't be used there.", "Say for which values it is valid: where it is 0 or more.", NULL },
        { "Savings, interest, prices", "The interest rate may change.", "Money may be paid in or taken out.", "Prices may go up or down for another reason (inflation, demand).", NULL },
        { "Mistake with an expansion", "The expansion of (1+x)^n is valid only for |x|<1 (n not a positive integer).", "The value put in is not in this range (|x|" GE "1), so the expansion is not valid.", NULL },
        { "Mistake with small angles", "sin x" "\xe6\x91" "x and cos x" "\xe6\x91" "1-x" SQ DIV "2 are valid only for small x, in radians.", "The value used is not small (or is in degrees), so the approximation is not valid.", NULL },
        { "Trapezium rule: too big, small?", "Convex curve (like a cup, d" SQ "y/dx" SQ ">0): the tops of the trapezia are above it: an overestimate.", "Concave curve (like a cap, d" SQ "y/dx" SQ "<0): they are below it: an underestimate.", "More strips (ordinates) give a better estimate.", NULL },
        { "Crate, box, car", "It is a particle: its size does not matter, it does not turn or tip over.", "There is no air resistance.", "The surface is equally rough (or smooth) all the way.", "The slope is a straight line at the same angle all the way.", NULL },
        { "A proof from a few cases", "Checking some cases proves it for those cases only, not for every number.", "A pattern is not a proof: use a letter, e.g. 2n and 2n+1, so that it is every number.", NULL },
        { "Velocity graph: straight lines", "The graph has sharp corners: the acceleration can't change suddenly like that. A real graph is a smooth curve.", "The acceleration would not be exactly constant (a straight line): resistance changes with speed.", NULL },
    };
    int k = ch[0] + 2 * !board()->edx;                  /* (the first two: Edexcel's) */
    if(k >= (int)(sizeof T / sizeof *T)) k = 2;
    head(T[k][0]);
    an("Sentences below");
    for(int i = 1; i < 7 && T[k][i]; i++) line(T[k][i], false);
    line("One mark each: give the one the question asks about", false);
    return true;
}

//--- Stationary Points: letters and conditions ----------------------------------------------------------------

/* e=0, a line in its letters, as "5p-q=30": whole numbers, no common factor, the first letter + */
static void rule_line(cx e, char const *l, bool ans)
{
    int L[3], n = letters_of(e, L, 3);
    if(!n) return;
    cx k0 = e;
    for(int i = 0; i < n; i++) k0 = cas_subst(k0, L[i], c_int(0));
    k0 = sm(k0);
    int64_t g = 0, p, q;
    bool whole = k0 && c_integer(k0, &p);
    if(whole) g = llabs(p);
    for(int i = 0; i < n && whole; i++) {
        cx k = sm(cas_diff(e, L[i]));
        if(!k || !c_integer(k, &q)) { whole = false; break; }
        int64_t h = llabs(q);
        while(h) { int64_t t = g % h; g = h; h = t; }
    }
    cas_error = 0;
    cx lhs = c_sub(e, k0), rhs = c_neg(k0);
    if(whole && g) {
        if(cas_eval(cas_diff(e, L[0]), NULL) < 0) g = -g;
        lhs = cas_expand(c_div(lhs, c_int(g))); rhs = sm(c_div(rhs, c_int(g)));
    }
    char f[40];
    snprintf(f, sizeof f, "%s" R0 " = " R1, l);
    fw(f, lhs, rhs);
    if(ans) fa(plab(""), R0 " = " R1, lhs, rhs);
}
/* a root of a square: 36p^2 as 6p (both signs of it are used, so p's own sign does not matter); 0: not one */
static cx half_root(cx d)
{
    d = cas_factor(d);
    if(!d || cas_error) { cas_error = 0; return 0; }
    cx r = c_int(1);
    int n = c_type(d) == C_MUL ? c_n(d) : 1;
    for(int i = 0; i < n; i++) {
        cx w = c_type(d) == C_MUL ? c_arg(d, i) : d;
        int64_t p, q;
        if(c_type(w) == C_NUM) {
            if(!c_rational(w, &p, &q) || p < 0) return 0;
            double a = sqrt((double)p), b = sqrt((double)q);
            if(a != floor(a) || b != floor(b)) return 0;
            r = c_mul(r, c_rat((int64_t)a, (int64_t)b));
        }
        else if(c_type(w) == C_POW && c_integer(c_arg(w, 1), &p) && p % 2 == 0) r = c_mul(r, c_powi(c_arg(w, 0), (int)(p / 2)));
        else return 0;
    }
    return cas_error ? (cas_error = 0, (cx)0) : r;
}
/* why dy/dx is never 0 (7357/2 Jun23 Q4c, 7356/2 Jun24 Q8) */
static void none_why(char const *s)
{
    cx f = cas_parse(s), d = f && !cas_error ? cas_expand(cas_diff(f, S_X)) : 0;
    if(!d || cas_error) { cas_error = 0; return; }
    int n = c_type(d) == C_ADD ? c_n(d) : 1, up = 0, un = 0, sg = 0;
    bool only = !isfinite(ev_at(f, S_X, -1.3, -1, 0)) && !isfinite(ev_at(f, S_X, -4.7, -1, 0));    /* x>0 only: a root or a log of x */
    for(int i = 0; i < n; i++) {
        cx t = n > 1 ? c_arg(d, i) : d;
        double a1 = ev_at(t, S_X, 0.4, -1, 0), a2 = ev_at(t, S_X, 3.7, -1, 0), b1 = ev_at(t, S_X, -0.4, -1, 0), b2 = ev_at(t, S_X, -3.7, -1, 0);
        int k = a1 > 0 && a2 > 0 ? 1 : a1 < 0 && a2 < 0 ? -1 : 0;
        if(!i) sg = k;
        if(k && k == sg) up++;
        if((b1 > 0 && b2 > 0 && k == 1) || (b1 < 0 && b2 < 0 && k == -1)) un++;
    }
    cx c[3];
    char const *sn = sg > 0 ? ">" : "<";
    if(sg && up == n && only) sy("The curve has x>0 only, so %s of dy/dx is %s 0: dy/dx %s 0, never 0", n > 1 ? "each term" : "the value", sn, sn);
    else if(sg && up == n && un == n) sy("Even powers of x are never negative, so each term is %s 0: dy/dx %s 0, never 0", sg > 0 ? GE : LE, sn);
    else if(cas_poly(d, S_X, c, 2) == 2 && !cas_error) {
        cx D = sm_less(c_powi(c[1], 2), c_mul(c_int(4), c_mul(c[2], c[0])));
        if(D && isfinite(cas_eval(D, NULL)) && cas_eval(D, NULL) < 0) fw("b" SQ "-4ac = " R0 " < 0: dy/dx = 0 has no real roots", D);
    }
    cas_error = 0;
}
/* e, a sum, as its parts on sin u, cos u or e^u (u the same in all of them): its coefficients in k[0] (sin), k[1] (cos)
   and k[2] (e^), the functions in g; false: another kind of term */
static bool trig_parts(cx e, cx *k, cx *g)
{
    k[0] = k[1] = k[2] = c_int(0); g[0] = g[1] = g[2] = 0;
    e = cas_expand(e);
    if(!e || cas_error) { cas_error = 0; return false; }
    int n = c_type(e) == C_ADD ? c_n(e) : 1;
    for(int i = 0; i < n; i++) {
        cx t = n > 1 ? c_arg(e, i) : e, w = 0;
        int m = c_type(t) == C_MUL ? c_n(t) : 1, w_ = -1;
        cx r = c_int(1);
        for(int j = 0; j < m; j++) {
            cx f = m > 1 ? c_arg(t, j) : t;
            int c = c_type(f) == C_FN && (c_kind(f) == F_SIN || c_kind(f) == F_COS) ? c_kind(f) == F_COS
                : c_type(f) == C_POW && c_type(c_arg(f, 0)) == C_SYM && c_kind(c_arg(f, 0)) == S_E ? 2 : -1;
            if(c >= 0) { if(w) return false; w = f; w_ = c; } else r = c_mul(r, f);
        }
        if(!w || (g[w_] && c_cmp(g[w_], w))) return false;
        cx p[8];
        if(!c_free_of(r, S_X) && cas_poly(r, S_X, p, 7) < 0) { cas_error = 0; return false; }
        g[w_] = w; k[w_] = c_add(k[w_], r);
    }
    for(int i = 0; i < 3; i++) k[i] = sm(cas_expand(k[i]));
    if(cas_error) { cas_error = 0; return false; }
    return true;
}
/* dy/dx collected: 2cos 3x+3(3x^2-4)cos 3x as (9x^2-10)cos 3x (the specimen 7357/2 Q8a: "in the form (mx^2+n)cos 3x") */
static bool stat_collect(char const *s)
{
    cx f = cas_parse(s), k[3], g[3], d = f && !cas_error && c_type(f) != C_REL ? cas_simplify(cas_diff(f, S_X)) : 0;
    int e = -1, n = 0;
    if(!d || cas_error || c_type(d) != C_ADD || !trig_parts(d, k, g)) { cas_error = 0; return false; }
    for(int i = 0; i < 3; i++) if(g[i] && !c_is(k[i], 0)) { e = i; n++; }
    if(n != 1 || c_free_of(k[e], S_X)) return false;
    cx r = c_mul(k[e], g[e]);
    if(cas_error || !c_cmp(r, d)) { cas_error = 0; return false; }
    fw("Collect: dy/dx = " R0, r);
    S->value("=", r);
    return true;
}
/* d2y/dx2=0 with a sin and a cos in it: cot (and tan) of the angle in terms of x (Q8b: "show that the points of inflection
   satisfy cot 3x = (9x^2-10)/6x") */
static void stat_cot(cx f)
{
    cx k[3], g[3], d2 = cas_diff(cas_simplify(cas_diff(f, S_X)), S_X);
    if(cas_error || !trig_parts(d2, k, g) || !g[0] || !g[1] || g[2] || (c_free_of(k[0], S_X) && c_free_of(k[1], S_X)) || c_is(k[0], 0) || c_is(k[1], 0) || c_cmp(c_arg(g[0], 0), c_arg(g[1], 0))) { cas_error = 0; return; }
    cx u = c_arg(g[0], 0), q = 0;
    {                                       /* whole numbers, no common factor: (9x^2-10)/(6x) */
        cx t = cas_expand(c_neg(k[0])), b = cas_expand(k[1]), p[9], w[9];
        int n = cas_poly(t, S_X, p, 8), m = cas_poly(b, S_X, w, 8);
        int64_t G = 0, N, D;
        bool whole = n >= 0 && m >= 0 && !cas_error;
        for(int i = 0; whole && i <= n + m + 1; i++) {
            cx c = sm(i <= n ? p[i] : w[i - n - 1]);
            if(!c || !c_rational(c, &N, &D) || D != 1) { whole = false; break; }
            int64_t h = llabs(N);
            while(h) { int64_t z = G % h; G = h; h = z; }
        }
        cas_error = 0;
        if(whole && G && m >= 0 && cas_eval(w[m], NULL) < 0) G = -G;
        q = whole && G ? c_div(cas_expand(c_div(t, c_int(G))), cas_expand(c_div(b, c_int(G)))) : c_div(t, b);
    }
    if(!q || cas_error) { cas_error = 0; return; }
    part_head("Points of inflection: d" SQ "y/dx" SQ "=0");
    fw("d" SQ "y/dx" SQ " = " R0 " + " R1, c_mul(k[1], g[1]), c_mul(k[0], g[0]));
    fw("= 0, so " R0 " = " R1, c_mul(k[1], g[1]), sm_neg(c_mul(k[0], g[0])));
    fw("Divide by sin(" R0 ") and " R1 ":", u, k[1]);
    fw("cot(" R0 ") = " R1, u, q);
    fa(plab("Inflection: "), "cot(" R0 ")=" R1, u, q);
    cas_error = 0;
}
/* V200AQAMATHS: "sketch y = (x-k)^2(x+2k), k > 0": no graph can draw it, so where it meets the axes, from its factors */
static void letter_axes(cx f)
{
    cx g = c_type(f) == C_MUL || c_type(f) == C_POW ? f : cas_factor(cas_expand(f)), r[6];
    int n = 0, e[6], k = !g || cas_error ? 0 : c_type(g) == C_MUL ? c_n(g) : 1;
    for(int i = 0; i < k && n < 6; i++) {
        cx t = c_type(g) == C_MUL ? c_arg(g, i) : g, c[2];
        int64_t p = 1;
        if(c_type(t) == C_POW && c_integer(c_arg(t, 1), &p) && p > 0) t = c_arg(t, 0);
        else p = 1;
        if(c_free_of(t, S_X)) continue;
        if(cas_poly(cas_expand(t), S_X, c, 1) != 1 || cas_error) { n = 0; break; }     /* a factor with no exact root: not this part */
        e[n] = (int)p;
        r[n++] = sm(c_neg(c_div(c[0], c[1])));
    }
    cx y0 = sm(cas_expand(cas_subst(f, S_X, c_int(0))));
    if(!n || cas_error) { cas_error = 0; return; }
    next_part();
    head("To sketch it: where it meets the axes");
    fw("x = 0: y = " R0, y0);
    fw("y = 0: " R0 " = 0", g);
    if(!c_is(y0, 0)) S->value(plab("Crosses y-axis: "), c_list((cx[]){ c_int(0), y0 }, 2));
    for(int i = 0; i < n; i++) {
        fw(e[i] % 2 ? "x = " R0 ": it crosses the x-axis" : "x = " R0 ": from a squared factor, so it only touches the x-axis", r[i]);
        char const *l = e[i] % 2 ? "Crosses x-axis: " : "Touches x-axis: ";
        S->value(i || !c_is(y0, 0) ? l : plab(l), c_list((cx[]){ r[i], c_int(0) }, 2));
    }
    cas_error = 0;
}
/* a curve with letters, no conditions: x^3+3px^2+q (7357/2 Jun19 Q7) */
static bool stat_letters(cx f)
{
    cx d = cas_expand(cas_diff(f, S_X)), c[4], x[2];
    int n = d && !cas_error ? cas_poly(d, S_X, c, 3) : -1, m = 0;
    if(n < 1 || n > 2) { cas_error = 0; return false; }
    if(n == 1) x[m++] = sm_neg(c_div(c[0], c[1]));
    else if(c_is(sm(c[0]), 0)) { x[m++] = c_int(0); x[m++] = sm_neg(c_div(c[1], c[2])); }
    else {
        cx h = half_root(cas_expand(c_sub(c_powi(c[1], 2), c_mul(c_int(4), c_mul(c[2], c[0])))));
        if(!h) return false;
        for(int i = 0; i < 2; i++) x[m++] = sm(cas_expand(c_div(i ? c_add(c_neg(c[1]), h) : c_sub(c_neg(c[1]), h), c_mul(c_int(2), c[2]))));
    }
    if(cas_error) { cas_error = 0; return false; }
    head("Differentiate");
    fw("dy/dx = " R0, d);
    val_p("dy/dx=", d);
    part_head("Stationary points: dy/dx=0");
    cx w = cas_factor(d);
    if(!w || cas_error) { cas_error = 0; w = d; }
    fw(R0 " = 0", w);
    cx y[2], d2 = cas_expand(cas_diff(d, S_X));
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = 1.3 + 0.1 * i;     /* letters: more than 0 */
    for(int i = 0; i < m; i++) {
        y[i] = sm(cas_expand(cas_subst(f, S_X, x[i])));
        fw("x = " R0 ": y = " R1, x[i], y[i]);
        if(c_is(x[i], 0)) line("x=0 is the y-axis: the curve crosses it there", false);
        S->value(i ? "" : plab("Point "), c_list((cx[]){ x[i], y[i] }, 2));
    }
    part_head("Nature: d" SQ "y/dx" SQ);
    fw("d" SQ "y/dx" SQ " = " R0, d2);
    for(int i = 0; i < m; i++) {
        cx v = sm(cas_expand(cas_subst(d2, S_X, x[i])));
        double k = v ? cas_eval(v, sv) : NAN;
        bool num_ = v && isfinite(cas_eval(v, NULL));
        char t[90];
        snprintf(t, sizeof t, "x = " R0 ": " R1 " %s 0%s: %s", k > 0 ? ">" : "<", num_ ? "" : " (letters more than 0)", k > 0 ? "minimum" : "maximum");
        fw(t, x[i], v);
    }
    /* a cubic meets y=0 three times: one turning point above, one below: the letter on its own in both */
    cx p[4];
    if(m == 2 && cas_poly(f, S_X, p, 3) == 3 && !cas_error) {
        int L[4], nl = letters_of(f, L, 4), u = -1;
        for(int i = 0; i < nl; i++) if(L[i] != S_X && c_is(sm(cas_diff(y[0], L[i])), 1) && c_is(sm(cas_diff(y[1], L[i])), 1)) u = L[i];
        if(u >= 0 && !cas_error) {
            int hi = cas_eval(y[0], sv) > cas_eval(y[1], sv) ? 0 : 1;
            cx a = sm_neg(cas_subst(y[hi], u, c_int(0))), b = sm_neg(cas_subst(y[1 - hi], u, c_int(0)));
            part_head("Three different real roots");
            line("The maximum is above the x-axis, the minimum below it:", false);
            fw(R0 " > 0 and " R1 " < 0", y[hi], y[1 - hi]);
            char t[40];
            snprintf(t, sizeof t, R0 " < %s < " R1, lname(u));
            fw(t, a, b);
            fa(plab(""), t, a, b);
        }
    }
    cas_error = 0;
    letter_axes(f);
    return true;
}
/* V200AQAMATHS: a curve with no letter to find and the x of one point: is it stationary there, and what kind ("show that the
   curve has a point of inflection when x=2"). dy/dx, d2y/dx2, then the sign on each side when d2y/dx2 is 0 */
static bool stat_at(cx f, int v, char const *at, int fld)
{
    bool ok = true;
    cx x0 = parse(at, fld, &ok);
    if(!ok) return false;
    cx d = sm(cas_diff(f, v)), d2 = d ? sm(cas_diff(d, v)) : 0;
    cx y = sm(cas_subst(f, v, x0)), m = d ? sm(cas_subst(d, v, x0)) : 0, k = d2 ? sm(cas_subst(d2, v, x0)) : 0;
    if(cas_error || !m || !k) return fail("Math ERROR", NULL, fld);
    double xv = cas_eval(x0, NULL), mv = cas_eval(m, NULL), kv = cas_eval(k, NULL);
    if(!isfinite(cas_eval(y, NULL)) || !isfinite(mv)) return fail("Math ERROR", "The curve has no gradient at this x", fld);
    head("Is it stationary there?");
    fw("dy/dx = " R0, d);
    fw("When x = " R0 ": dy/dx = " R1 " = " R2, x0, cas_subst_raw(d, v, x0), m);
    S->value(plab("Point "), c_list((cx[]){ x0, y }, 2));
    S->value("dy/dx=", m);
    bool flat = fabs(mv) < 1e-9;
    line(flat ? "dy/dx = 0, so it is a stationary point" : "Not 0, so it is not a stationary point", false);
    if(!flat) answer_text("Not stationary");
    next_part();
    head("Nature: d" SQ "y/dx" SQ);
    fw("d" SQ "y/dx" SQ " = " R0, d2);
    fw("When x = " R0 ": d" SQ "y/dx" SQ " = " R1, x0, k);
    S->value(plab("d" SQ "y/dx" SQ "="), k);
    if(fabs(kv) > 1e-9) {
        if(flat) { fw(kv > 0 ? R0 " > 0, so it is a minimum" : R0 " < 0, so it is a maximum", k); answer_text(kv > 0 ? "Minimum" : "Maximum"); }
        else { line(kv > 0 ? "More than 0: the curve is convex here" : "Less than 0: the curve is concave here", false); answer_text(kv > 0 ? "Convex" : "Concave"); }
        return true;
    }
    /* each side: at x0-0.1 and x0+0.1, nearer if another root is there */
    double h = 0.1, s1 = 0, s2 = 0, t1 = 0, t2 = 0;
    for(int i = 0; i < 4; i++, h /= 10) {
        s1 = ev_at(d, v, xv - h, -1, 0); s2 = ev_at(d, v, xv + h, -1, 0); t1 = ev_at(d2, v, xv - h, -1, 0); t2 = ev_at(d2, v, xv + h, -1, 0);
        if((ev_at(d2, v, xv - h / 2, -1, 0) > 0) == (t1 > 0) && (ev_at(d2, v, xv + h / 2, -1, 0) > 0) == (t2 > 0)) break;
    }
    if(!isfinite(t1) || !isfinite(t2)) return true;
    line("0 decides nothing: look just before and just after", false);
    sy("x=%s: dy/dx=%s, d" SQ "y/dx" SQ "=%s", gg(xv - h), g5(s1), g5(t1));
    sy("x=%s: dy/dx=%s, d" SQ "y/dx" SQ "=%s", gg(xv + h), g5(s2), g5(t2));
    if((t1 > 0) != (t2 > 0)) {
        sy("d" SQ "y/dx" SQ " goes from %s to %s: it changes sign", t1 > 0 ? "+" : "-", t2 > 0 ? "+" : "-");
        line(flat ? "So it is a point of inflection (a stationary one)" : "So it is a point of inflection", false);
        answer_text("Point of inflection");
    }
    else if(flat && (s1 > 0) != (s2 > 0)) { line(s1 > 0 ? "dy/dx goes + to -: a maximum" : "dy/dx goes - to +: a minimum", false); answer_text(s1 > 0 ? "Maximum" : "Minimum"); }
    else { line("No change of sign: not a point of inflection", false); answer_text("Not an inflection"); }
    return true;
}
static bool t_statpts(A)
{
    enum { CV, PT, SX };
    char (*b)[200] = NULL;
    char const *q = a[CV];
    bool ok = true;
    if(!strncmp(q, "Y=", 2)) q += 2;
    if(strchr(q, '=') || strchr(q, 'Y')) {      /* x and y mixed: the implicit curve's own way */
        b = calloc(16, 200);
        if(!b) return fail("Memory ERROR", NULL, -1);
        strcpy(b[0], q);
        ok = t_implicit((char const (*)[200])b, (uint8_t const[16]){ 0 });
        free(b);
        return ok;
    }
    cx f = parse(q, CV, &ok);
    if(!ok) return false;
    /* V200AQAMATHS: a curve in one other letter (A = 4+t-2sin t, or in theta): that letter is its x. Read as one to find,
       x outside the sin was never seen, and the angle stayed in degrees: "No Stationary Points" for a curve that has them */
    int v = !c_free_of(f, S_X) ? S_X : !c_free_of(f, S_THETA) ? S_THETA : S_X;
    if(v == S_X && c_free_of(f, S_X)) { int M[4]; if(letters_of(f, M, 4) == 1) v = M[0]; }
    int L[4], nl = 0;
    { int M[4], n = letters_of(f, M, 4); for(int i = 0; i < n; i++) if(M[i] != v && M[i] != 23) L[nl++] = M[i]; }
    if(cas_has_trig(f, v) && ev_angle != ANGLE_RAD) {           /* x outside the sin and cos too: only radians make sense */
        double v0 = ev_at(f, v, 1.3, -1, 0), v1 = ev_at(f, v, 1.3 + 24 * DM_PI, -1, 0);
        if(!nl && isfinite(v0) && isfinite(v1) && fabs(v0 - v1) > 1e-6 * (1 + fabs(v0))) { ev_angle = ANGLE_RAD; cas_angle_unit = 0; line("x is in radians", false); }     /* (the caller sets it back) */
    }
    if(!a[PT][0] && !a[SX][0]) {
        if(nl && stat_letters(f)) return true;
        return t_stat(a);
    }
    /* the conditions: equations for the letters (7357/2 Jun25 Q7) */
    if(!nl && a[SX][0] && !a[PT][0]) return stat_at(f, v, a[SX], SX);
    if(!nl) return fail("Math ERROR", "No letter to find: leave these empty", a[PT][0] ? PT : SX);
    cx E[3], P[2], d = cas_expand(cas_diff(f, S_X));
    int ne = 0;
    if(a[PT][0]) {
        if(!pt_of(a[PT], P, PT)) return false;
        head("The point is on the curve");
        cx v = cas_expand(cas_subst(f, S_X, P[0]));
        fw(R0 " = " R1, P[1], v);
        E[ne] = cas_expand(c_sub(v, P[1]));
        rule_line(E[ne++], "", true);
        next_part();
    }
    if(a[SX][0]) {
        cx x0 = parse(a[SX], SX, &ok);
        if(!ok) return false;
        head("Stationary there: dy/dx=0");
        fw("dy/dx = " R0, d);
        cx v = cas_expand(cas_subst(d, S_X, x0));
        fw(R0 " = 0", v);
        E[ne] = v;
        rule_line(E[ne++], "", true);
        next_part();
    }
    if(!solved()) return false;
    cx val[2] = { 0, 0 };
    if(nl == 1) val[0] = mroot(c_free_of(E[0], L[0]) && ne > 1 ? E[1] : E[0], L[0]);
    else if(nl == 2 && ne == 2 && !mpair(E[0], E[1], L, val)) val[0] = 0;
    cas_error = 0;
    if(!val[0]) { if(nl > ne) return true; return fail("Math ERROR", "No values of the letters fit", -1); }
    head(nl == 2 ? "Solve them together" : "Solve");
    for(int i = 0; i < nl; i++) {
        char t[16];
        snprintf(t, sizeof t, "%s = " R0, lname(L[i]));
        fw(t, val[i]);
        snprintf(t, sizeof t, "%s=", lname(L[i]));
        val_p(t, val[i]);
        f = cas_subst(f, L[i], val[i]);
    }
    next_part();
    /* then the curve's own points, with the values in */
    b = calloc(4, 200);
    expr_t *e = b ? m2_new(NULL, 0, false) : NULL;
    if(!e) { free(b); return fail("Memory ERROR", NULL, -1); }
    cas_show(sm(f), e);
    m2_to_ascii(e, b[0], 200);
    m2_free(e);
    ok = t_stat((char const (*)[200])b);
    free(b);
    if(!ok) { cas_error = 0; e_title = NULL; ok = true; }       /* (the values are found: they stay) */
    return ok;
}

//--- Three consecutive terms ----------------------------------------------------------------------------------

/* three terms of an arithmetic or a geometric sequence, with a letter in them: its values, the difference or ratio
   (the specimen 7357/2 Q9: 3e^-p, 5, 3e^p; "prove that there is no possible value of q") */
static bool t_terms(A, bool geo)
{
    bool ok = true;
    cx t[3];
    for(int i = 0; i < 3; i++) {
        if(!a[i + 3][0]) return fail("Missing Value", "The three terms, in order", i + 3);
        t[i] = parse(a[i + 3], i + 3, &ok);
        if(!ok) return false;
    }
    int L[3], nl = letters_of(c_list(t, 3), L, 3);
    if(nl > 1) return fail("Math ERROR", "One letter at most", 3);
    cx l = geo ? c_powi(t[1], 2) : c_mul(c_int(2), t[1]), r = geo ? c_mul(t[0], t[2]) : c_add(t[0], t[2]);
    head(geo ? "The same ratio: 2nd" DIV "1st = 3rd" DIV "2nd" : "The same difference: 2nd-1st = 3rd-2nd");
    if(geo) fw(FRA(R0, R1) " = " FRA(R2, R0), t[1], t[0], t[2]);
    else fw("(" R0 ") - (" R1 ") = (" R2 ") - (" R0 ")", t[1], t[0], t[2]);
    fw("so " R0 " = " R1, l, r);
    cx z = cas_simplify(cas_expand(c_sub(r, l)));
    if(!z || cas_error) return fail("Math ERROR", NULL, -1);
    if(!nl || c_free_of(z, L[0])) {
        cx l1 = sm(cas_expand(l)), r1 = sm(cas_expand(r));
        fw(R0 " = " R1, l1, r1);
        bool eq = c_is(z, 0);
        if(eq) sy("True%s: they are three terms of %s sequence", nl ? " for every value" : "", geo ? "a geometric" : "an arithmetic");
        else {
            line("This is never true: a contradiction", false);
            sy("So %sthey can't be consecutive terms of %s sequence", nl ? "there is no such value: " : "", geo ? "a geometric" : "an arithmetic");
        }
        an(eq ? "Yes" : nl ? "No value of %s" : "No", nl ? lname(L[0]) : "");
        cx d = eq ? cas_simplify(geo ? c_div(t[1], t[0]) : c_sub(t[1], t[0])) : 0;
        if(d && !cas_error) {
            if(geo) fw("Common ratio r = " FRA(R0, R1) " = " R2, t[1], t[0], d); else fw("Common difference d = (" R0 ") - (" R1 ") = " R2, t[1], t[0], d);
            val_p(geo ? "r=" : "d=", d);
        }
        cas_error = 0;
        return true;
    }
    cx pc[7], X = c_pow(c_sym(S_E), c_sym(L[0])), ez = 0;
    if(cas_poly(z, L[0], pc, 6) > 0) {
        fw(R0 " = 0", z);
        cx fz = cas_factor(z);
        if(fz && !cas_error && c_cmp(fz, z)) fw(R0 " = 0", fz);
    }
    else if(!c_free_of(z, S_E)) {           /* e^p and e^-p: times e^p, a quadratic in e^p */
        cas_error = 0;
        ez = cas_expand(c_mul(z, X));
        if(ez && !cas_error) fw(MTM " " R0 ": " R1 " = 0, a quadratic in " R0, X, ez);
    }
    cas_error = 0;
    cx s = zeros_of(z, L[0]);
    if(!s || cas_error) return fail("Math ERROR", "No exact value found", -1);
    cas_work_reset();
    char nm[16];
    snprintf(nm, sizeof nm, "%s=", lname(L[0]));
    int n = n_roots(s), shown = 0;
    cx v[4];
    for(int i = 0; i < n && shown < 4; i++) {
        cx w = root_at(s, i);
        if(isfinite(cas_eval(w, NULL))) v[shown++] = w;
    }
    if(!shown) { line("No real value", false); an("No value of %s", lname(L[0])); return true; }
    for(int i = 0; i < shown; i++) {
        cx w = ez ? sm_at(X, L[0], v[i]) : 0;
        if(w && !cas_error && !c_free_of(w, S_E)) w = 0;
        char h[40];
        snprintf(h, sizeof h, w ? R1 " = " R2 ", so %s = " R0 : "%s = " R0, lname(L[0]));
        fw(h, v[i], X, w ? w : X);
        cas_error = 0;
    }
    for(int i = 0; i < shown; i++) S->value(i ? "" : plab(nm), v[i]);
    for(int i = 0; i < shown; i++) {
        cx u[3];
        for(int j = 0; j < 3; j++) u[j] = sm_at(t[j], L[0], v[i]);
        cx d = sm(geo ? c_div(u[1], u[0]) : c_sub(u[1], u[0]));
        double dv = d ? cas_eval(d, NULL) : NAN;
        if(cas_error || !isfinite(dv)) { cas_error = 0; continue; }
        next_part();
        char h[40];
        snprintf(h, sizeof h, "%s = " R0 ":", lname(L[0]));
        head("Put it in");
        fw(h, v[i]);
        fw("Terms: " R0 ", " R1 ", " R2, u[0], u[1], u[2]);
        fw(geo ? "Common ratio r = " R0 : "Common difference d = " R0, d);
        val_p(geo ? "r=" : "d=", d);
        if(geo && fabs(dv) < 1 && dv != 0) {
            cx S1_ = sm(c_div(u[0], c_sub(c_int(1), d)));
            if(S1_ && !cas_error) { fw("|r|<1. Sum to infinity = " FRA("a", "1-r") " = " R0, S1_); S->value("Sum to infinity=", S1_); }
            cas_error = 0;
        }
    }
    return solved();
}
