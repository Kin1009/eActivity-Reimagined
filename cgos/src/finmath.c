/* CG100+ (V110FIN): Financial's formulas: the fx-CG100 manual's ("Input/Output Terms and Calculation Formulas"),
   with OS 02.20's checks. Money paid out is negative. */
#include "fin.h"
#include <math.h>
#include <string.h>

double fin_v[FV_COUNT] = { [FV_PY] = 12, [FV_CY] = 12, [FV_D] = 1, [FV_J] = 1, [FV_Y1] = 12 };
fdate_t fin_d[FD_COUNT] = { {2024, 1, 1}, {2024, 1, 1}, {0, 0, 0}, {0, 0, 0}, {2024, 1, 1}, {2024, 1, 1} };
bool fin_begin, fin_360, fin_semi, fin_strict;
double const *fin_cf;
int fin_ncf;

#define V(x) fin_v[FV_ ## x]
static bool whole(double v) { return v == floor(v); }

//--- compound interest -------------------------------------------------------------------------

/* the rate of one payment period, from I%, P/Y and C/Y */
static double rate(void)
{
    /* (kept: Amortization's graph asks for it for every payment) */
    static double r, i, py, cy;
    if(V(I) != i || V(PY) != py || V(CY) != cy) {
        i = V(I); py = V(PY); cy = V(CY);
        r = i / 100;
        if(py != 1 || cy != 1) r = expm1(cy / py * log1p(r / cy));
    }
    return r;
}
/* PV + a PMT + b FV = 0 */
static void ab(double i, double n, double *a, double *b)
{
    *b = exp(-n * log1p(i));
    *a = i ? (1 + (fin_begin ? i : 0)) * -expm1(-n * log1p(i)) / i : n;
}
static double worth(double i)
{
    double a, b;
    ab(i, V(n), &a, &b);
    return V(PV) + a * V(PMT) + b * V(FV);
}

/* the zero of f nearest 0 on (lo, hi): a scan out from 0 for a change of sign, then halving and secants */
static bool zero(double (*f)(double), double lo, double hi, double *out)
{
    double best = NAN;
    for(int side = 0; side < 2; side++) {
        double x0 = 0, f0 = f(0);
        if(f0 == 0) { *out = 0; return true; }
        double step = 1e-4;
        while(1) {
            double x1 = side ? x0 - step : x0 + step;
            step *= 1.25;
            bool end = side ? x1 <= lo : x1 >= hi;
            if(end) x1 = side ? lo : hi;
            double f1 = f(x1);
            if(isfinite(f1) && (f1 == 0 || (f1 > 0) != (f0 > 0))) {
                double a = x0, b = x1, fa = f0, fb = f1;
                for(int k = 0; k < 200 && fabs(b - a) > 1e-17 + 4e-16 * fabs(a); k++) {
                    double m = k % 3 == 2 ? (a + b) / 2 : b - fb * (b - a) / (fb - fa);
                    if(!((m > a && m < b) || (m < a && m > b))) m = (a + b) / 2;
                    if(m == a || m == b) break;
                    double fm = f(m);
                    if(fm == 0) { a = b = m; break; }
                    if((fm > 0) == (fa > 0)) { a = m; fa = fm; } else { b = m; fb = fm; }
                }
                double r = fabs(fa) < fabs(fb) ? a : b;
                if(isnan(best) || fabs(r) < fabs(best)) best = r;
                break;
            }
            if(end || !isfinite(f1)) break;
            x0 = x1; f0 = f1;
        }
    }
    if(isnan(best)) return false;
    *out = best;
    return true;
}

static int compound(int item)
{
    double n = V(n), pv = V(PV), pmt = V(PMT), fv = V(FV), a, b;
    if(V(PY) <= 0 || V(CY) <= 0) return FE_SETTING;
    if(item == 1) {
        double i;
        if(n <= 0 || !(pv * fv < 0 || pv * pmt < 0 || pmt * fv < 0)) return FE_SETTING;
        if(!zero(worth, -0.999999, 1e6, &i)) return FE_SETTING;
        V(I) = V(PY) == 1 && V(CY) == 1 ? i * 100 : expm1(V(PY) / V(CY) * log1p(i)) * V(CY) * 100;
        return FE_OK;
    }
    double i = rate();
    if(!(1 + V(I) / 100 / V(CY) > 0) || !(i > -1)) return FE_SETTING;
    if(item == 0) {
        double s = 1 + (fin_begin ? i : 0);
        double r = i == 0 ? -(pv + fv) / pmt : log((s * pmt - fv * i) / (s * pmt + pv * i)) / log1p(i);
        if(!isfinite(r)) return FE_SETTING;
        V(n) = r;
        return FE_OK;
    }
    ab(i, n, &a, &b);
    double r = item == 2 ? -(a * pmt + b * fv) : item == 3 ? -(pv + b * fv) / a : -(pv + a * pmt) / b;
    if(!isfinite(r)) return item == 3 ? FE_SETTING : FE_MATHS;
    if(item == 2) V(PV) = r;
    if(item == 3) V(PMT) = r;
    if(item == 4) V(FV) = r;
    return FE_OK;
}

//--- cash flow ---------------------------------------------------------------------------------

static double npv_to(double i, int n)
{
    double s = 0;
    for(int k = n; k >= 0; k--) s = s / (1 + i) + fin_cf[k];
    return s;
}
static double irr_f(double i) { return npv_to(i, fin_ncf - 1); }

static int cash(int item)
{
    int n = fin_ncf - 1;
    if(n < 0) return FE_NODATA;
    double i = V(I) / 100;
    if(item != 1 && i <= -1) return FE_SETTING;
    if(item == 0) V(NPV) = npv_to(i, n);
    if(item == 3) V(NFV) = npv_to(i, n) * pow(1 + i, n);
    if(item == 1) {
        bool up = false, down = false;
        for(int k = 0; k <= n; k++) { up |= fin_cf[k] > 0; down |= fin_cf[k] < 0; }
        if(!up || !down) return FE_SETTING;
        double r, s = 0, d = 0;
        /* (measured: the OS steps from 0 by Newton's method, and gives up when the first step is to -100% or less) */
        for(int k = 0; k <= n; k++) { s += fin_cf[k]; d += k * fin_cf[k]; }
        if(fin_strict && s / d <= -1) return FE_SETTING;
        if(!zero(irr_f, -0.99, 1e4, &r)) return FE_ITER;
        V(IRR) = r * 100;
    }
    if(item == 2) {
        if(fin_cf[0] >= 0) { V(PBP) = 0; return FE_OK; }
        double p = fin_cf[0], q = 1;
        for(int k = 1; k <= n; k++) {
            q /= 1 + i;
            double next = p + fin_cf[k] * q;
            if(p <= 0 && next >= 0) { V(PBP) = k - 1 - p / (next - p); return FE_OK; }
            p = next;
        }
        return FE_SETTING;
    }
    return FE_OK;
}

//--- amortization ------------------------------------------------------------------------------

/* Beginning: the first payment is all principal */
double fin_balance(int k)
{
    double i = rate(), pmt = V(PMT);
    if(k <= 0) return V(PV);
    if(fin_begin) k--;
    double b = fin_begin ? V(PV) + pmt : V(PV);
    if(i == 0) return b + k * pmt;
    static double li, l;                    /* log1p(i), kept */
    if(i != li) l = log1p(li = i);
    double g = expm1(k * l);
    return b + g * b + pmt * g / i;
}
void fin_payment(int k, double *in, double *pr)
{
    double pmt = V(PMT);
    double x = fin_begin && k == 1 ? 0 : fin_balance(k - 1) * rate();
    *in = fabs(x) * (pmt < 0 ? -1 : 1);
    *pr = pmt + x;
}

static int amort(int item)
{
    double p1 = V(PM1), p2 = V(PM2);
    if(!whole(p1) || !whole(p2)) return FE_INTEGER;
    if(p1 < 1 || p2 < 1 || p1 > 9999 || p2 > 9999) return FE_DOMAIN;
    if(V(PY) <= 0 || V(CY) <= 0) return FE_SETTING;
    if(item > 2 && p1 >= p2) return FE_ORDER;
    double in, pr;
    fin_payment((int)p1, &in, &pr);
    if(item == 0) V(BAL) = fin_balance((int)p2);
    if(item == 1) V(INT) = in;
    if(item == 2) V(PRN) = pr;
    if(item > 2) {
        double si = 0, sp = 0;
        for(int k = (int)p1; k <= (int)p2; k++) { fin_payment(k, &in, &pr); si += in; sp += pr; }
        if(item == 3) V(SINT) = si; else V(SPRN) = sp;
    }
    return FE_OK;
}

//--- conversion, cost and margin ---------------------------------------------------------------

static int conversion(int item)
{
    double n = V(n);
    if(n <= 0) return FE_SETTING;
    if(item == 0) {
        if(1 + V(APR) / 100 / n <= 0) return FE_SETTING;
        V(EFF) = expm1(n * log1p(V(APR) / 100 / n)) * 100;
    }
    else {
        if(V(EFF) <= -100) return FE_SETTING;
        V(APR) = expm1(log1p(V(EFF) / 100) / n) * n * 100;
    }
    return FE_OK;
}
static int cost(int item)
{
    if(item == 0) V(CST) = V(SEL) * (1 - V(MRG) / 100);
    if(item == 1) { if(V(MRG) == 100) return FE_SETTING; V(SEL) = V(CST) / (1 - V(MRG) / 100); }
    if(item == 2) { if(V(SEL) == 0) return FE_SETTING; V(MRG) = (1 - V(CST) / V(SEL)) * 100; }
    return FE_OK;
}

//--- dates -------------------------------------------------------------------------------------

/* CRITDATAFIX: printf's %.2f sends an exact half to the even digit (1157.625 to 1157.62), and a half worked out may sit a
   few units of the last place under it: every amount on screen is rounded here first, so that all of them agree */
double fin_round(double v, int places)
{
    double k = pow(10, places), a = floor(fabs(v) * k * (1 + 1e-13) + 0.5) / k;
    return v < 0 ? -a : a;
}
int32_t fin_day(fdate_t d)
{
    int y = d.y - (d.m < 3), m = (d.m + 9) % 12;
    return 365L * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + d.d - 1;
}
fdate_t fin_date(int32_t n)
{
    int y = (int)((n * 10000LL + 14780) / 3652425);
    int32_t r = n - (365L * y + y / 4 - y / 100 + y / 400);
    if(r < 0) { y--; r = n - (365L * y + y / 4 - y / 100 + y / 400); }
    int m = (int)((100 * r + 52) / 3060);
    fdate_t d = { (int16_t)(y + (m + 2) / 12), (uint8_t)((m + 2) % 12 + 1), (uint8_t)(r - (m * 306 + 5) / 10 + 1) };
    return d;
}
static int month_days(int y, int m)
{
    static uint8_t const l[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && y % 4 == 0 && (y % 100 || y % 400 == 0) ? 29 : l[m - 1];
}
bool fin_date_ok(int y, int m, int d) { return y >= 1901 && y <= 2099 && m >= 1 && m <= 12 && d >= 1 && d <= month_days(y, m); }

/* 360-day years: every month has 30 days */
static int32_t between(fdate_t a, fdate_t b)
{
    if(!fin_360) return fin_day(b) - fin_day(a);
    int da = a.d, db = b.d;
    if(da == 31) da = 30;
    if(db == 31) db = 30;
    return 360L * (b.y - a.y) + 30 * (b.m - a.m) + db - da;
}

static int days(int item)
{
    if(item == 0) { V(DD) = between(fin_d[FD_D1], fin_d[FD_D2]); return FE_OK; }
    double n = V(D);
    if(!whole(n)) return FE_INTEGER;
    if(fin_360) return FE_SETTING;          /* (measured: with Number of Days/Year 360 only d2-d1) */
    if(fabs(n) > 100000) return FE_DOMAIN;
    fdate_t r = fin_date(fin_day(fin_d[FD_D1]) + (item == 1 ? 1 : -1) * (int32_t)n);
    if(r.y < 1901 || r.y > 2099) return FE_DOMAIN;
    fin_d[item == 1 ? FD_AFTER : FD_BEFORE] = r;
    return FE_OK;
}

//--- depreciation ------------------------------------------------------------------------------

int fin_dep_rows(void)
{
    double n = V(n), y = V(Y1);
    if(!whole(n) || n < 1 || n > 9999) return 0;
    return (int)n + (y != 12);
}
bool fin_dep(int kind, int j, double *charge, double *rdv)
{
    double n = V(n), pv = V(PV), fv = V(FV), y = V(Y1) / 12, r = V(I) / 100, base = pv - fv, c, left;
    int last = (int)n + 1, rows = fin_dep_rows();
    if(kind == 3) r /= n;
    double z = n * (n + 1) / 2, n1 = n - y, w = floor(n1), z1 = (w + 1) * (w + 2 * (n1 - w)) / 2, first = n / z * y * base;
    if(kind == 0) {
        c = base / n * (j == 1 ? y : j == last ? 1 - y : 1);
        left = j >= last ? 0 : base - base / n * (y + j - 1);
    }
    else if(kind == 2) {
        c = first; left = base - first;
        for(int k = 2; k <= j; k++) {
            c = k == rows ? left : (n1 - k + 2) / z1 * (base - first);
            left -= c;
        }
    }
    else {
        /* (measured: never more than what is left, and the last year takes all of it) */
        c = 0; left = base;
        for(int k = 1; k <= j; k++) {
            c = (left + fv) * r * (k == 1 ? y : 1);
            if(c > left || k == rows) c = left;
            left -= c;
        }
    }
    if(fabs(left) < 1e-11 * pv) left = 0;
    *charge = c; *rdv = left;
    return isfinite(c) && isfinite(left);
}

static int depreciation(int item)
{
    double c, r, j = V(J), n = V(n);
    if(!whole(n) || !whole(j) || !whole(V(Y1))) return FE_INTEGER;
    if(n < 1 || n > 255 || V(Y1) < 1 || V(Y1) > 12) return FE_DOMAIN;
    if(j < 1 || j > fin_dep_rows() || V(PV) < 0 || V(FV) < 0 || ((item == 1 || item == 3) && V(I) < 0)) return FE_DOMAIN;
    if(V(PV) < V(FV)) return FE_ORDER;
    if(item == 4) {
        if(!V(PV)) return FE_MATHS;
        V(I) = (1 - pow(V(FV) / V(PV), 1 / n)) * 100;
        return FE_OK;
    }
    if(item == 0) {
        fin_dep(0, 1, &V(SL1), &r);
        fin_dep(0, (int)j, &V(SLJ), &r);
        V(SLK) = V(Y1) == 12 ? 0 : (V(PV) - V(FV)) / n * (12 - V(Y1)) / 12;
        return FE_OK;
    }
    if(!fin_dep(item, (int)j, &c, &r)) return FE_MATHS;
    fin_v[item == 1 ? FV_FP : item == 2 ? FV_SYD : FV_DB] = c;
    return FE_OK;
}

//--- bonds -------------------------------------------------------------------------------------

fdate_t fin_coupon(int k)
{
    fdate_t d = fin_d[FD_B2];
    int m = d.y * 12 + d.m - 1 - k * (fin_semi ? 6 : 12), day = d.d;
    bool end = day == month_days(d.y, d.m);     /* paid on a month's last day: always the last day */
    d.y = (int16_t)(m / 12);
    d.m = (uint8_t)(m % 12 + 1);
    int l = month_days(d.y, d.m);
    d.d = (uint8_t)(day > l || (end && fin_semi) ? l : day);
    return d;
}
int fin_bond(fbond_t *o)
{
    if(fin_day(fin_d[FD_B2]) <= fin_day(fin_d[FD_B1])) return FE_ORDER;      /* V110AUDITMATHS (measured) */
    int k = 0;
    while(fin_day(fin_coupon(k)) > fin_day(fin_d[FD_B1])) k++;
    o->n = k;
    o->prd = between(fin_d[FD_B1], fin_d[FD_B2]);
    o->a = between(fin_coupon(k), fin_d[FD_B1]);
    o->d = fin_360 ? (fin_semi ? 180 : 360) : between(fin_coupon(k), fin_coupon(k - 1));
    o->b = o->d - o->a;
    return FE_OK;
}

static fbond_t bond;
static double bond_price(double yld)
{
    double m = fin_semi ? 2 : 1, c = V(CPN) / m, t = (double)bond.b / bond.d, i = yld / 100 / m, in = (double)bond.a / bond.d * c;
    if(bond.n <= 1) return -(V(RDV) + c) / (1 + t * i) + in;
    double s = 0, g = 1 / (1 + i);
    for(int k = 0; k < bond.n; k++) s = s * g + c;
    return -pow(g, t) * (V(RDV) * pow(g, bond.n - 1) + s) + in;
}
static double yield_f(double y) { return bond_price(y * 100) - V(PRC); }

static int bonds(int item)
{
    if(item == 1 && (!(V(RDV) >= 0) || !(V(CPN) >= 0) || !(V(PRC) < 0))) return FE_DOMAIN;
    int e = fin_bond(&bond);
    if(e) return e;
    double m = fin_semi ? 2 : 1, in = -(double)bond.a / bond.d * V(CPN) / m;
    if(item == 1) {
        double y;
        if(!zero(yield_f, -0.99 * m, 1e4, &y)) return FE_ITER;
        V(YLD) = y * 100;
        return FE_OK;
    }
    if(V(YLD) <= -100 * m) return FE_DOMAIN;
    double p = bond_price(V(YLD));
    if(!isfinite(p)) return FE_MATHS;
    V(BINT) = in;
    V(PRC) = p;
    V(BCST) = p + in;
    return FE_OK;
}

static int solve(int mode, int item)
{
    double n = V(n);
    switch(mode) {
    case FM_SI: {
        double si = -n / (fin_360 ? 360 : 365) * V(PV) * V(I) / 100;
        if(!isfinite(si)) return FE_MATHS;
        if(item == 0) V(SI) = si; else V(FV) = si - V(PV);
        return FE_OK;
    }
    case FM_CMPD: return compound(item);
    case FM_CASH: return cash(item);
    case FM_AMT:  return amort(item);
    case FM_CNVT: return conversion(item);
    case FM_COST: return cost(item);
    case FM_DAYS: return days(item);
    case FM_DEPR: return depreciation(item);
    case FM_BOND: return bonds(item);
    }
    return FE_OK;
}
int fin_solve(int mode, int item)
{
    double was[FV_COUNT];
    memcpy(was, fin_v, sizeof was);
    int e = solve(mode, item);
    for(int i = 0; !e && i < FV_COUNT; i++) if(!(fabs(fin_v[i]) < 1e100)) e = FE_MATHS;
    if(e) memcpy(fin_v, was, sizeof was);
    return e;
}
