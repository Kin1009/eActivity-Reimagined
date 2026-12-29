/* CG100+: Physics on HOME: AQA A-level Physics 7408's calculations, its five options too (sci.h says how the forms work;
   the specification's sections and the form for each are in docs/reports/REPORT-sci-phys.md). Constants are those of AQA's
   Data and Formulae Booklet: c 3.00e8, h 6.63e-34, e 1.60e-19, G 6.67e-11, g 9.81, k 1.38e-23, R 8.31, NA 6.02e23 ...
   Angles are worked in degrees here whatever the calculator is set to; the row's unit can be rad. */
#include "sci.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)
#define CONST SF_HIDE | SF_DEF | SF_EXACT | SF_3       /* a constant: off the form, in the working */
#define EXACT SF_HIDE | SF_DEF | SF_EXACT       /* one of more than 3 figures */
#define GIVEN SF_DEF | SF_EXACT | SF_POS        /* one that is on the form, to change */
#define COUNT SF_SOFT | SF_EXACT | SF_POS | SF_WHOLE     /* how many: empty is .def, and it can be what is asked */
#define DG "\x9c"
#define al_ "\xe6\x40"
#define ga_ "\xe6\x42"
#define ep_ "\xe6\x44"
#define et_ "\xe6\x46"
#define th_ "\xe6\x47"
#define la_ "\xe6\x4a"
#define mu_ "\xe6\x4b"
#define pi_ "\xe6\x4f"
#define rh_ "\xe6\x50"
#define si_ "\xe6\x51"
#define ta_ "\xe6\x53"
#define ph_ "\xe6\x55"
#define om_ "\xe6\x58"
#define OM_ "\xe5\x58"
#define D_ S_DELTA
#define s0_ "\xe5\xd0"
#define s1_ "\xe5\xd1"
#define s2_ "\xe5\xd2"

#define C_C { 'c', "Speed of light", "c", U_V, CONST, .def = 3e8 }
#define C_H { 'h', "Planck constant", "h", U_JS, CONST, .def = 6.63e-34 }
#define C_E { 'e', "Electron charge", "e", U_Q, CONST, .def = 1.6e-19 }
#define C_G { 'G', "Gravitational constant", "G", NULL, CONST, .def = 6.67e-11 }
#define C_Z { 'z', "Permittivity", ep_ s0_, NULL, CONST, .def = 8.85e-12 }
#define SAY_g .say = "g used: %s N kg" S_1 " (Earth: 9.81)"
#define C_g { 'g', "g", "g", U_g, GIVEN | SF_3, .def = 9.81, SAY_g }

static sci_unit_t const U_T[] = { { "s", 1, 0 }, { "ms", 1e-3, 0 }, { mu_ "s", 1e-6, 0 }, { "ns", 1e-9, 0 }, { "min", 60, 0 }, { "h", 3600, 0 }, { "days", 86400, 0 }, { "years", 31557600, 0 }, { 0 } };
static sci_unit_t const U_V[] = { { "m s" S_1, 1, 0 }, { "km h" S_1, 1 / 3.6, 0 }, { "km s" S_1, 1e3, 0 }, { "mm s" S_1, 1e-3, 0 }, { "c", 3e8, 0 }, { "cm s" S_1, 1e-2, 0 }, { 0 } };
static sci_unit_t const U_a[] = { { "m s" S_2, 1, 0 }, { 0 } };
static sci_unit_t const U_g[] = { { "N kg" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_JS[] = { { "J s", 1, 0 }, { 0 } };
static sci_unit_t const U_F[] = { { "N", 1, 0 }, { "kN", 1e3, 0 }, { "MN", 1e6, 0 }, { "mN", 1e-3, 0 }, { 0 } };
static sci_unit_t const U_J[] = { { "J", 1, 0 }, { "mJ", 1e-3, 0 }, { "kJ", 1e3, 0 }, { "MJ", 1e6, 0 }, { "GJ", 1e9, 0 }, { "kW h", 3.6e6, 0 }, { "eV", 1.6e-19, 0 }, { "keV", 1.6e-16, 0 }, { "MeV", 1.6e-13, 0 }, { "GeV", 1.6e-10, 0 }, { 0 } };
static sci_unit_t const U_EV[] = { { "J", 1, 0 }, { "eV", 1.6e-19, 0 }, { "keV", 1.6e-16, 0 }, { "MeV", 1.6e-13, 0 }, { "GeV", 1.6e-10, 0 }, { "kJ", 1e3, 0 }, { "MJ", 1e6, 0 }, { "kW h", 3.6e6, 0 }, { 0 } };
/* a percentage: 0.04 is asked about (it may be 4 % as a proportion) */
static sci_unit_t const U_PC[] = { { "%", 1, 0 }, { "(0 to 1)", 100, 0 }, { 0 } };
static sci_unit_t const SU_TEMPK[] = { { "K", 1, 0 }, { 0 } };
static sci_unit_t const U_TM[] = { { "T m" S_1, 1, 0 }, { "mT m" S_1, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_ASEC[] = { { "arcsec", 1, 0 }, { DG, 3600, 0 }, { "rad", 206264.806, 0 }, { 0 } };
/* fuel by mass or by volume */
static sci_unit_t const U_CV[] = { { "J kg" S_1, 1, 0 }, { "kJ kg" S_1, 1e3, 0 }, { "MJ kg" S_1, 1e6, 0 }, { "J m" S_3, 1, 0 }, { "MJ m" S_3, 1e6, 0 }, { 0 } };
static sci_unit_t const U_FL[] = { { "kg s" S_1, 1, 0 }, { "g s" S_1, 1e-3, 0 }, { "g min" S_1, 1e-3 / 60, 0 }, { "kg min" S_1, 1 / 60.0, 0 }, { "kg h" S_1, 1 / 3600.0, 0 }, { "m" S3 " s" S_1, 1, 0 }, { "dm" S3 " s" S_1, 1e-3, 0 }, { "m" S3 " h" S_1, 1 / 3600.0, 0 }, { 0 } };
static sci_unit_t const U_RS[] = { { "rev s" S_1, 1, 0 }, { "rev min" S_1, 1 / 60.0, 0 }, { 0 } };
static sci_unit_t const U_PH[] = { { DG, 1, 0 }, { "rad", 180 / 3.14159265358979324, 0 }, { pi_ " rad", 180, 0 }, { 0 } };
static sci_unit_t const U_W_[] = { { "N", 1, 0 }, { "kN", 1e3, 0 }, { "kg", 9.81, 0 }, { 0 } };         /* a weight, or the mass that has it */
static sci_unit_t const U_CR[] = { { "s" S_1, 1, 0 }, { "min" S_1, 1 / 60.0, 0 }, { "h" S_1, 1 / 3600.0, 0 }, { 0 } };
static sci_unit_t const U_W[] = { { "W", 1, 0 }, { "mW", 1e-3, 0 }, { "kW", 1e3, 0 }, { "MW", 1e6, 0 }, { "GW", 1e9, 0 }, { mu_ "W", 1e-6, 0 }, { 0 } };
static sci_unit_t const U_DEG[] = { { DG, 1, 0 }, { "rad", 180 / 3.14159265358979324, 0 }, { 0 } };
static sci_unit_t const U_RAD[] = { { "rad", 1, 0 }, { DG, 3.14159265358979324 / 180, 0 }, { "rev", 6.28318530717958648, 0 }, { 0 } };
static sci_unit_t const U_OM[] = { { "rad s" S_1, 1, 0 }, { "rev s" S_1, 6.28318530717958648, 0 }, { "rev min" S_1, 6.28318530717958648 / 60, 0 }, { 0 } };
static sci_unit_t const U_AL[] = { { "rad s" S_2, 1, 0 }, { 0 } };
static sci_unit_t const U_F_[] = { { "Hz", 1, 0 }, { "kHz", 1e3, 0 }, { "MHz", 1e6, 0 }, { "GHz", 1e9, 0 }, { "rev min" S_1, 1 / 60.0, 0 }, { "min" S_1, 1 / 60.0, 0 }, { 0 } };
static sci_unit_t const U_VT[] = { { "V", 1, 0 }, { "mV", 1e-3, 0 }, { "kV", 1e3, 0 }, { "MV", 1e6, 0 }, { mu_ "V", 1e-6, 0 }, { 0 } };
static sci_unit_t const U_A[] = { { "A", 1, 0 }, { "mA", 1e-3, 0 }, { mu_ "A", 1e-6, 0 }, { "nA", 1e-9, 0 }, { "kA", 1e3, 0 }, { 0 } };
static sci_unit_t const U_O[] = { { OM_, 1, 0 }, { "k" OM_, 1e3, 0 }, { "M" OM_, 1e6, 0 }, { "m" OM_, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_Q[] = { { "C", 1, 0 }, { "mC", 1e-3, 0 }, { mu_ "C", 1e-6, 0 }, { "nC", 1e-9, 0 }, { "pC", 1e-12, 0 }, { "e", 1.6e-19, 0 }, { "A h", 3600, 0 }, { "mA h", 3.6, 0 }, { 0 } };
static sci_unit_t const U_C[] = { { "F", 1, 0 }, { "mF", 1e-3, 0 }, { mu_ "F", 1e-6, 0 }, { "nF", 1e-9, 0 }, { "pF", 1e-12, 0 }, { 0 } };
static sci_unit_t const U_B[] = { { "T", 1, 0 }, { "mT", 1e-3, 0 }, { mu_ "T", 1e-6, 0 }, { 0 } };
static sci_unit_t const U_WB[] = { { "Wb", 1, 0 }, { "mWb", 1e-3, 0 }, { mu_ "Wb", 1e-6, 0 }, { 0 } };
static sci_unit_t const U_NWB[] = { { "Wb turns", 1, 0 }, { "mWb turns", 1e-3, 0 }, { 0 } };
static sci_unit_t const U_AR[] = { { "m" S2, 1, 0 }, { "cm" S2, 1e-4, 0 }, { "mm" S2, 1e-6, 0 }, { 0 } };
static sci_unit_t const U_VO[] = { { "m" S3, 1, 0 }, { "dm" S3, 1e-3, 0 }, { "cm" S3, 1e-6, 0 }, { "mm" S3, 1e-9, 0 }, { 0 } };
static sci_unit_t const U_GP[] = { { "Pa", 1, 0 }, { "kPa", 1e3, 0 }, { "MPa", 1e6, 0 }, { "GPa", 1e9, 0 }, { 0 } };
static sci_unit_t const U_D[] = { { "kg m" S_3, 1, 0 }, { "g cm" S_3, 1e3, 0 }, { 0 } };
static sci_unit_t const U_KM[] = { { "N m" S_1, 1, 0 }, { "N cm" S_1, 1e2, 0 }, { "N mm" S_1, 1e3, 0 }, { "kN m" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_NM[] = { { "N m", 1, 0 }, { "kN m", 1e3, 0 }, { 0 } };
static sci_unit_t const U_NS[] = { { "N s", 1, 0 }, { 0 } };
static sci_unit_t const U_P[] = { { "kg m s" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_MU[] = { { "kg m" S_1, 1, 0 }, { "g m" S_1, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_MK[] = { { "kg", 1, 0 }, { "u", 1.661e-27, 0 }, { "g", 1e-3, 0 }, { "mg", 1e-6, 0 }, { "tonnes", 1e3, 0 }, { 0 } };
static sci_unit_t const U_u[] = { { "u", 1, 0 }, { "kg", 1 / 1.661e-27, 0 }, { 0 } };
static sci_unit_t const U_MEV[] = { { "MeV", 1, 0 }, { "J", 1 / 1.6e-13, 0 }, { "keV", 1e-3, 0 }, { "GeV", 1e3, 0 }, { 0 } };
static sci_unit_t const U_RO[] = { { OM_ " m", 1, 0 }, { 0 } };
static sci_unit_t const U_SC[] = { { "C kg" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_SH[] = { { "J kg" S_1 " K" S_1, 1, 0 }, { "kJ kg" S_1 " K" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_LH[] = { { "J kg" S_1, 1, 0 }, { "kJ kg" S_1, 1e3, 0 }, { "MJ kg" S_1, 1e6, 0 }, { 0 } };
static sci_unit_t const U_TC[] = { { DG "C", 1, 0 }, { "K", 1, -273 }, { 0 } };
static sci_unit_t const U_DT[] = { { "K", 1, 0 }, { DG "C", 1, 0 }, { 0 } };
static sci_unit_t const U_MR[] = { { "kg s" S_1, 1, 0 }, { "g s" S_1, 1e-3, 0 }, { "g min" S_1, 1e-3 / 60, 0 }, { "kg min" S_1, 1 / 60.0, 0 }, { "kg h" S_1, 1 / 3600.0, 0 }, { 0 } };
static sci_unit_t const U_MM[] = { { "kg mol" S_1, 1, 0 }, { "g mol" S_1, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_VG[] = { { "J kg" S_1, 1, 0 }, { "MJ kg" S_1, 1e6, 0 }, { 0 } };
static sci_unit_t const U_EF[] = { { "V m" S_1, 1, 0 }, { "N C" S_1, 1, 0 }, { "kV m" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_PS[] = { { "s" S_1, 1, 0 }, { "min" S_1, 1 / 60.0, 0 }, { "h" S_1, 1 / 3600.0, 0 }, { "day" S_1, 1 / 86400.0, 0 }, { "year" S_1, 1 / 31557600.0, 0 }, { 0 } };
static sci_unit_t const U_BQ[] = { { "Bq", 1, 0 }, { "kBq", 1e3, 0 }, { "MBq", 1e6, 0 }, { "GBq", 1e9, 0 }, { 0 } };
static sci_unit_t const U_FM[] = { { "m", 1, 0 }, { "fm", 1e-15, 0 }, { 0 } };
static sci_unit_t const U_AS[] = { { "m", 1, 0 }, { "km", 1e3, 0 }, { "AU", 1.5e11, 0 }, { "ly", 9.46e15, 0 }, { "pc", 3.08e16, 0 }, { "Mpc", 3.08e22, 0 }, { 0 } };
static sci_unit_t const U_NU[] = { { "m", 1, 0 }, { "km", 1e3, 0 }, { "mm", 1e-3, 0 }, { "cm", 1e-2, 0 }, { 0 } };        /* between charges, or planets */
static sci_unit_t const U_PSC[] = { { "pc", 1, 0 }, { "ly", 9.46 / 30.8, 0 }, { "kpc", 1e3, 0 }, { "Mpc", 1e6, 0 }, { "m", 1 / 3.08e16, 0 }, { 0 } };
static sci_unit_t const U_MS[] = { { "kg", 1, 0 }, { "Suns", 1.99e30, 0 }, { "Earths", 5.97e24, 0 }, { 0 } };
static sci_unit_t const U_HU[] = { { "km s" S_1 " Mpc" S_1, 1e3 / 3.08e22, 0 }, { "s" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_IN[] = { { "W m" S_2, 1, 0 }, { "mW m" S_2, 1e-3, 0 }, { 0 } };
static sci_unit_t const U_DI[] = { { "D", 1, 0 }, { 0 } };
static sci_unit_t const U_DB[] = { { "dB", 1, 0 }, { 0 } };
static sci_unit_t const U_ZA[] = { { "kg m" S_2 " s" S_1, 1, 0 }, { 0 } };
static sci_unit_t const U_IM[] = { { "m" S_1, 1, 0 }, { "cm" S_1, 1e2, 0 }, { "mm" S_1, 1e3, 0 }, { 0 } };
static sci_unit_t const U_MA[] = { { "m" S2 " kg" S_1, 1, 0 }, { "cm" S2 " g" S_1, 0.1, 0 }, { 0 } };
static sci_unit_t const U_I[] = { { "kg m" S2, 1, 0 }, { 0 } };
static sci_unit_t const U_L[] = { { "kg m" S2 " s" S_1, 1, 0 }, { "N m s", 1, 0 }, { 0 } };
static sci_unit_t const U_VI[] = { { "N s m" S_2, 1, 0 }, { 0 } };
static sci_unit_t const U_HE[] = { { "H", 1, 0 }, { "mH", 1e-3, 0 }, { mu_ "H", 1e-6, 0 }, { 0 } };
static sci_unit_t const U_BS[] = { { "bit s" S_1, 1, 0 }, { "kbit s" S_1, 1e3, 0 }, { "Mbit s" S_1, 1e6, 0 }, { "byte s" S_1, 8, 0 }, { "kB s" S_1, 8e3, 0 }, { "MB s" S_1, 8e6, 0 }, { 0 } };
static sci_unit_t const U_BY[] = { { "bits", 1, 0 }, { "bytes", 8, 0 }, { "kB", 8e3, 0 }, { "MB", 8e6, 0 }, { "GB", 8e9, 0 }, { 0 } };
static sci_unit_t const U_LI[] = { { "m" S_1, 1, 0 }, { "per mm", 1e3, 0 }, { "per cm", 1e2, 0 }, { 0 } };
/* energies or powers of an engine: the efficiencies are the same with either */
static sci_unit_t const U_JW[] = { { "J or W", 1, 0 }, { "kJ or kW", 1e3, 0 }, { "MJ or MW", 1e6, 0 }, { 0 } };

/* a charge typed with its -: these equations take its size */
static bool charge_size(char f)
{
    double q = sci_v(f);
    if(!sci_has(f) || q > 0) return true;
    if(q == 0) return sci_fail("Charge", "is 0: no force acts on it");
    sci_conv((char const []){ f, 0 });
    sci_check("Its size is used: a - charge goes the other way");
    sci_set(f, -q);
    return true;
}
/* the particle's charge and mass, unless it is "Another" (then its rows are on the form) */
static void particle(void)
{
    static struct { char const *n; double q, m; } const p[] = { { "Electron", 1.6e-19, 9.11e-31 }, { "Proton", 1.6e-19, 1.673e-27 }, { "Alpha", 3.2e-19, 6.64e-27 }, { "Neutron", 0, 1.675e-27 } };
    int i = sci_opt('X');
    if(i >= (sci_arg == 1 ? 4 : 3)) return;
    sci_set('m', p[i].m);
    if(i < 3) sci_set('q', p[i].q);
    if(i < 3) sci_check("%s: m=%s kg, charge %s C", p[i].n, sci_n(p[i].m, 0), sci_n(p[i].q, 3));
    else sci_check("%s: m=%s kg", p[i].n, sci_n(p[i].m, 0));
}
#define PARTICLE "Electron|Proton|Alpha particle|Another"
#define PARTICLE_N "Electron|Proton|Alpha particle|Neutron|Another"
#define P_M { 'm', "Mass", "m", U_MK, SF_POS, .when = 'X', .on = 8 }
#define P_Q { 'q', "Charge", "Q", U_Q, 0, 5, .lo = -1e-6f, .hi = 1e-6f, .when = 'X', .on = 8 }
#define LIGHT 3e8
static bool too_fast(char v)                /* sci_fail when a speed worked out without relativity is impossible */
{
    double x = sci_v(v);
    if(!sci_has(v) || x < LIGHT) return false;
    sci_fail("Faster than light", "Check the units (J or eV?). Near the speed of light use Relativity");
    return true;
}
/* a wave's speed: that of light is the most (measured values may come out a little over it) */
static bool wave_ok(void) { return !sci_has('v') || sci_v('v') < 1.04 * LIGHT || sci_fail("Faster than light", "Check the values: no wave goes faster than 3.00" S_X "10\xe5\xc8 m s" S_1); }
static bool slow_eqs(void)                  /* a particle's equations, not relativity's */
{
    particle();
    if(!charge_size('q') || !sci_solve_eqs()) return false;
    if(too_fast('v')) return false;
    if(sci_has('v') && sci_v('v') > 0.1 * LIGHT) sci_line("(The speed is over 0.1c: relativity would change it a little)");
    return true;
}

//--- Measurements (3.1) ------------------------------------------------------------------------------

static sci_field_t const unc_f[] = {
    { 'x', "Value measured", "value", NULL, 0 },
    { 'u', "Uncertainty (\xe5\xbe)", "uncertainty", NULL, SF_POS },
    { 'P', "Percentage uncertainty", "%", U_PC, SF_POS },
    { 'A', "Accepted value", "accepted", NULL, 0 },
    { 'D', "Percentage difference", "% difference", U_PC, SF_GE0 },
};
static char const *const unc_e[] = { "P=100*u/abs(x)", "D=100*abs(x-A)/abs(A)", 0 };
static bool uncertainty(void)
{
    if(!sci_solve_eqs()) return false;
    if(sci_has('P') && sci_has('D')) sci_line(sci_v('D') <= sci_v('P') * (1 + 1e-9) ? "The difference is within the uncertainty: they agree" : "The difference is more than the uncertainty: they don't agree");
    return true;
}

static sci_field_t const no_f[] = { { 0 } };
static sci_grid_t const mean_g = { 9, 1, { "Reading" }, "n" };
static sci_field_t const mean_f[] = {
    { 'X', "Use", NULL, NULL, 0, .opts = "Every reading|All but the odd one out|Root mean square (rms)" },
    { 'r', "Resolution", "resolution", NULL, SF_POS, .ph = "(of the instrument)" }, { 'M', "Mean, to find one more", "mean", .ph = "(or empty)" },
};
/* the last decimal place that a reading is written to: 12.30 has 2 */
static int places(char const *s) { char const *d = strchr(s, '.'); return d && strspn(d + 1, "0123456789") == strlen(d + 1) ? (int)strlen(d + 1) : 0; }
static int figs(double v, int dp) { int n = v == 0 ? 1 : (int)floor(log10(fabs(v)) + 1e-9) + 1 + dp; return n < 2 ? 2 : n > 6 ? 6 : n; }
static bool mean(void)
{
    double x[9], lo = 1e300, hi = -1e300, sum = 0;
    char t[150] = "";
    int n = 0, dp = 0;
    for(int r = 0; r < 9; r++) if(!isnan(sci_num(r, 0))) { x[n++] = sci_num(r, 0); dp = (int)fmax(dp, places(sci_cell(r, 0))); }
    if(n < (sci_has('M') ? 1 : 2)) return sci_fail("Not enough values", "Fill in two readings or more");
    if(sci_has('M') || sci_opt('X') == 2) {
        for(int i = 0; i < n; i++) { sum += sci_opt('X') == 2 ? x[i] * x[i] : x[i]; snprintf(t + strlen(t), sizeof t - strlen(t), sci_opt('X') == 2 ? "%s%s\4" "2\2" : "%s%s", i ? "+" : "", sci_n(x[i], -7)); }
        if(sci_has('M')) {
            if(sci_opt('X') == 2) return sci_fail("Mean, to find one more", "goes with Use: Every reading");
            double one = sci_v('M') * (n + 1) - sum;
            sci_line("The other one=%d" S_X "%s-(%s)=%s", n + 1, sci_n(sci_v('M'), 0), t, sci_n(one, -7));
            sci_ans("The other reading", one, "", 0);
            return true;
        }
        sci_line("Mean of the squares=" SFRAC("%s", "%d") "=%s", t, n, sci_n(sum / n, 0));
        sci_line("rms=\3%s\2=%s", sci_n(sum / n, 0), sci_n(sqrt(sum / n), 0));
        sci_ans("Root mean square", sqrt(sum / n), "", 0);
        return true;
    }
    /* the one furthest from the others' mean; odd when it is far outside their spread */
    int far = 0;
    double most = -1, spread = 0;
    for(int i = 0; i < n; i++) {
        double s = 0, a = 1e300, b = -1e300;
        for(int j = 0; j < n; j++) if(j != i) { s += x[j]; a = fmin(a, x[j]); b = fmax(b, x[j]); }
        double d = fabs(x[i] - s / (n - 1));
        if(d > most) { most = d; far = i; spread = b - a; }
    }
    bool odd = n > 3 && most > 1.5 * spread && most > 0;
    if(sci_opt('X')) {
        if(n < 3) return sci_fail("Not enough values", "Fill in three readings or more");
        sci_line("%s is left out: it is furthest from the others", sci_n(x[far], -7));
        for(int j = far; j < n - 1; j++) x[j] = x[j + 1];
        n--;
    }
    for(int i = 0; i < n; i++) {
        sum += x[i]; lo = fmin(lo, x[i]); hi = fmax(hi, x[i]);
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", i ? "+" : "", sci_n(x[i], -7));
    }
    double m = sum / n, u = (hi - lo) / 2;
    sci_line("Mean=" SFRAC("%s", "%d") "=%s", t, n, sci_n(m, -7));
    sci_line("Uncertainty=half the range=" SFRAC("%s-%s", "2") "=%s", sci_n(hi, -7), sci_n(lo, -7), sci_n(u, -7));
    if(sci_has('r') && u < sci_v('r')) { u = sci_v('r'); sci_line("That is less than the resolution: use %s", sci_n(u, -7)); }
    if(u == 0) sci_line("The readings are the same: use the instrument's resolution");
    sci_ans("Mean", m, "", figs(m, dp));
    if(u > 0) sci_ans("Uncertainty (\xe5\xbe)", u, "", 2);
    if(u > 0 && m != 0) {
        sci_line("%%=100" S_X SFRAC("%s", "%s") "=%s %%", sci_n(u, -7), sci_n(fabs(m), -7), sci_n(100 * u / fabs(m), 3));
        sci_ans("Percentage uncertainty", 100 * u / fabs(m), "%", 2);
    }
    if(odd && !sci_opt('X')) { snprintf(t, sizeof t, "%s looks anomalous", sci_n(x[far], -7)); sci_ans_text("Check", t); }
    return true;
}

static sci_grid_t const comb_g = { 7, 4, { "Value", "\xe5\xbe", "or %", "Power" }, "nxxx" };
static sci_field_t const comb_f[] = {
    { 'X', "The values are", NULL, NULL, 0, .opts = "multiplied, divided|added, subtracted" },
    { 'k', "Number in front", NULL, NULL, SF_DEF | SF_EXACT, .def = 1, .when = 'X', .on = 1 },
};
static bool combine(void)
{
    int n = 0, add = sci_opt('X');
    double tot = 0, res = add ? 0 : sci_v('k');
    char t[200] = "";
    bool all = true;
    if(!add && !sci_has('k')) res = 1;
    for(int r = 0; r < 7; r++) {
        double x = sci_num(r, 0), u = sci_num(r, 1), p = sci_num(r, 2), w = sci_num(r, 3);
        if(isnan(x) && isnan(u) && isnan(p)) { if(!isnan(w)) return sci_fail("Not enough values", "A row has only a power"); continue; }
        if((!isnan(u) && u < 0) || (!isnan(p) && p < 0)) return sci_fail("Check the values:", "An uncertainty can't be negative");
        if(isnan(w)) w = 1;
        if(!isnan(u) && !isnan(p)) return sci_fail("Check the table:", "Give \xe5\xbe or %, not both, in a row");
        n++;
        if(add) {
            if(isnan(x)) return sci_fail("Not enough values", "A row has no value");
            if(w != 1 && w != -1) return sci_fail("Check the table:", "Power: 1 to add it, -1 to subtract it");
            if(isnan(u)) u = isnan(p) ? 0 : fabs(x) * p / 100;
            res += w * x;
            tot += u;
            snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", n > 1 ? "+" : "", sci_n(u, 0));
            continue;
        }
        if(isnan(p)) {
            if(isnan(u)) u = 0;
            if(isnan(x)) return sci_fail("Not enough values", "A row has \xe5\xbe but no value");
            if(x == 0) return sci_fail("Check the table:", "A value can't be 0 here");
            p = 100 * u / fabs(x);
            if(u > 0) sci_line("%%=100" S_X SFRAC("%s", "%s") "=%s %%", sci_n(u, 0), sci_n(fabs(x), 0), sci_n(p, 3));
        }
        if(isnan(x)) all = false; else res *= pow(x, w);
        tot += fabs(w) * p;
        if(fabs(w) == 1) snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", n > 1 ? "+" : "", sci_n(p, 3));
        else snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s" S_X "%s", n > 1 ? "+" : "", sci_n(fabs(w), 0), sci_n(p, 3));
    }
    if(!n) return sci_fail("Not enough values", "Fill in a row for each quantity");
    if(!isfinite(res)) return sci_fail("Check the table:", "The result can't be worked out");
    if(add) {
        sci_line("Adding or subtracting: the uncertainties add");
        sci_line("\xe5\xbe=%s=%s", t, sci_n(tot, 0));
        sci_ans("Result", res, "", 0);
        if(tot > 0) sci_ans("Uncertainty (\xe5\xbe)", tot, "", 2);
        if(res != 0 && tot > 0) sci_ans("Percentage uncertainty", 100 * tot / fabs(res), "%", 2);
        return true;
    }
    sci_line("Multiplying or dividing: the percentages add, each times its power");
    sci_line("%%=%s=%s %%", t, sci_n(tot, 3));
    if(all && tot > 0) sci_line("\xe5\xbe=" SFRAC("%s", "100") S_X "%s=%s", sci_n(tot, 3), sci_n(fabs(res), 0), sci_n(tot / 100 * fabs(res), 0));
    if(all) sci_ans("Result", res, "", 0);
    sci_ans("Percentage uncertainty", tot, "%", 3);
    if(all && tot > 0) sci_ans("Uncertainty (\xe5\xbe)", tot / 100 * fabs(res), "", 2);
    return true;
}

static sci_field_t const grad_f[] = {
    { 'x', "x of point 1", "x" s1_ }, { 'y', "y of point 1", "y" s1_ }, { 'u', "x of point 2", "x" s2_ }, { 'v', "y of point 2", "y" s2_ },
    { 'm', "Gradient", "gradient" }, { 'c', "Intercept on y", "c" }, { 'X', "Meets the x axis at", "x" s0_ }, { 'q', "Speed there (v, s graph)", "v", NULL, SF_IN, .ph = "(or empty)" }, { 'a', "Acceleration there", "a" },
    { 'w', "Worst line's gradient", "worst", .ph = "(steepest or least steep)" },
    { 'U', "Gradient's uncertainty", "uncertainty", NULL, SF_GE0 }, { 'P', "Percentage uncertainty", "%", U_PC, SF_GE0 },
};
static char const *const grad_e[] = { "m=(v-y)/(u-x)", "c=y-m*x", "U=abs(w-m)", "P=100*U/abs(m)", "X=-(c/m)", "a=q*m", 0 };

static sci_field_t const chan_f[] = {
    { 'a', "First, or true value", "first" }, { 'b', "Second value", "second" }, { 'D', "Change, difference", "change" }, { 'P', "Percentage change", "% change", U_PC }, { 'R', "Second / first (times)", "ratio" },
};
static char const *const chan_e[] = { "D=b-a", "P=100*D/a", "R=b/a", "P=100*(R-1)", "D=a*(R-1)", 0 };

/* y goes as a power of x: how many times bigger, without the constant */
static sci_field_t const prop_f[] = {
    { 'n', "y goes as x to power", "n", NULL, SF_EXACT | SF_ASK, .ph = "(1/x: -1; root: 0.5)" }, { 'a', "x at first", "x" s1_, NULL, SF_POS }, { 'b', "x then", "x" s2_, NULL, SF_POS }, { 'r', "x then / x first", "x" s2_ "/x" s1_, NULL, SF_POS },
    { 'y', "y at first", "y" s1_, NULL, SF_POS }, { 'z', "y then", "y" s2_, NULL, SF_POS }, { 'R', "y then / y first", "y" s2_ "/y" s1_, NULL, SF_POS }, { 'P', "Percentage change of y", "% change", U_PC },
};
static char const *const prop_e[] = { "r=b/a", "R=z/y", "R=r^n", "n=ln(R)/ln(r)", "P=100*(R-1)", 0 };

static sci_field_t const expo_f[] = {
    { 'X', "The law is", NULL, NULL, 0, .opts = "y=Ae^(kx): ln y, x|y=Ax^k: log y, log x" },
    { 'c', "Intercept (ln A, log A)", "intercept" }, { 'A', "A", "A", NULL, SF_POS }, { 'k', "k: the gradient", "k", NULL, 0, .ph = "(getting less: -)" }, { 'x', "x", "x" }, { 'y', "y", "y", NULL, SF_POS },
};
static char const *const expo_e[] = { "X0:c=ln(A)", "X1:c=log(A)", "X0:y=A*exp(k*x)", "X1:y=A*x^k", 0 };

/* do the readings fit? the constant of the law from each of them */
static sci_grid_t const test_g = { 8, 2, { "x", "y" }, "nn" };
static sci_field_t const test_f[] = { { 'X', "Is it", NULL, NULL, 0, .opts = "y=kx|y=k/x|y=k/x\xe5\xc2|y=kx\xe5\xc2|exponential, y=Ae^(kx)|y^2=kx (y goes as root x)" } };
static bool test_law(void)
{
    static char const *const w[] = { SFRAC("y", "x"), "xy", "x\4" "2\2y", SFRAC("y", "x\4" "2\2"), SFRAC("ln(y" s2_ "/y" s1_ ")", "x" s2_ "-x" s1_), SFRAC("y\4" "2\2", "x") };
    int o = sci_opt('X'), n = 0;
    double lo = INFINITY, hi = -INFINITY, px = NAN, py = NAN;
    sci_line("The constant: k=%s", w[o]);
    for(int r = 0; r < 8; r++) {
        double x = sci_num(r, 0), y = sci_num(r, 1), k;
        if(isnan(x) && isnan(y)) continue;
        if(isnan(x) || isnan(y)) return sci_fail("Not enough values", "Each row needs x and y");
        if(x == 0 && o != 4) return sci_fail("Check the table:", "x can't be 0 for this law");
        if(o == 4) {
            if(y <= 0) return sci_fail("Check the table:", "y must be more than 0 for this law");
            bool first = isnan(px);
            if(!first && x == px) return sci_fail("Check the table:", "Two rows have the same x");
            k = first ? 0 : log(y / py) / (x - px);
            if(!first) sci_line("From %s to %s: k=%s", sci_n(px, 0), sci_n(x, 0), sci_n(k, 3));
            px = x; py = y;
            if(first) continue;
        }
        else {
            k = o == 0 ? y / x : o == 1 ? x * y : o == 2 ? x * x * y : o == 3 ? y / x / x : y * y / x;
            sci_line("%s, %s: k=%s", sci_n(x, 0), sci_n(y, 0), sci_n(k, 3));
        }
        lo = fmin(lo, k); hi = fmax(hi, k); n++;
    }
    if(n < 2) return sci_fail("Not enough values", o == 4 ? "Fill in three readings or more" : "Fill in two readings or more");
    double d = 100 * (hi - lo) / fmax(fabs(hi), fabs(lo));
    sci_ans_text("The readings", d <= 10 ? "fit" : "don't fit");
    sci_ans("Least k", lo, "", 3);
    sci_ans("Greatest k", hi, "", 3);
    sci_ans("They differ by", d, "%", 2);
    sci_check("Fit here means: the constants are within 10 %% of each other");
    return true;
}

static sci_grid_t const area_g = { 12, 2, { "x", "y" }, "nn" };
static sci_field_t const area_f[] = {
    { 'X', "Area from", NULL, NULL, 0, .opts = "points on the line|counted squares" }, { 'A', "Area, to find one y", "area", .when = 'X', .on = 1, .ph = "(leave that y empty)" },
    { 'n', "Squares counted", "n", NULL, SF_POS | SF_EXACT, .when = 'X', .on = 2 }, { 'a', "Width of a square", "width", NULL, SF_POS, .when = 'X', .on = 2, .ph = "(on the x scale)" }, { 'b', "Height of a square", "height", NULL, SF_POS, .when = 'X', .on = 2, .ph = "(on the y scale)" },
};
static bool area(void)
{
    double x[12], y[12], s = 0, m = 0;
    int n = 0, miss = -1;
    bool back = false;
    if(sci_opt('X')) {
        if(!sci_has('n') || !sci_has('a') || !sci_has('b')) return sci_fail("Not enough values", "Fill in the squares counted, and the width and height of one");
        double q = sci_v('a') * sci_v('b');
        sci_line("One square=%s" S_X "%s=%s", sci_n(sci_v('a'), 0), sci_n(sci_v('b'), 0), sci_n(q, 0));
        sci_line("Area=%s" S_X "%s=%s", sci_n(sci_v('n'), 0), sci_n(q, 0), sci_n(sci_v('n') * q, 0));
        sci_ans("Area", sci_v('n') * q, "", 0);
        return true;
    }
    for(int r = 0; r < 12; r++) {
        double u = sci_num(r, 0), v = sci_num(r, 1);
        if(isnan(u) && isnan(v)) continue;
        if(isnan(u)) return sci_fail("Not enough values", "A row has no x");
        if(isnan(v)) { if(miss >= 0) return sci_fail("Not enough values", "Only one y can be found"); miss = n; v = 0; }
        if(n && u < x[n - 1]) back = true;
        x[n] = u; y[n++] = v;
    }
    if(n < 2) return sci_fail("Not enough values", "Fill in two points or more");
    if(miss >= 0 && !sci_has('A')) return sci_fail("Not enough values", "A row has no y: fill it in, or fill in the area");
    if(miss < 0 && sci_has('A')) return sci_fail("Nothing to find", "Leave one y empty, or clear the area");
    sci_check("Straight lines between the points");
    for(int i = 1; i < n; i++) {
        double w = x[i] - x[i - 1], t = w * (y[i] + y[i - 1]) / 2;
        s += t;
        if(miss == i || miss == i - 1) { m += w / 2; sci_line("%s to %s: " SFRAC("%s+y", "2") S_X "%s", sci_n(x[i - 1], 0), sci_n(x[i], 0), sci_n(y[i] + y[i - 1], 0), sci_n(w, -7)); }
        else sci_line("%s to %s: " SFRAC("%s+%s", "2") S_X "%s=%s", sci_n(x[i - 1], 0), sci_n(x[i], 0), sci_n(y[i - 1], 0), sci_n(y[i], 0), sci_n(w, -7), sci_n(t, 0));
    }
    if(miss >= 0) {
        if(back || m == 0) return sci_fail("Check the table:", "x must go up from row to row");
        double v = (sci_v('A') - s) / m;
        sci_line("%s+%sy=%s, y=%s", sci_n(s, 0), sci_n(m, 0), sci_n(sci_v('A'), 0), sci_n(v, 0));
        sci_ans("y", v, "", 0);
        return true;
    }
    if(back) {
        if(x[0] != x[n - 1] || y[0] != y[n - 1]) return sci_fail("Check the table:", "x goes back: a loop must end at the point where it starts");
        sci_line("A loop: the way back is taken off");
        s = fabs(s);
    }
    sci_line("Area=%s", sci_n(s, 0));
    sci_ans(back ? "Area inside the loop" : "Area under the line", s, "", 0);
    if(!back && x[n - 1] != x[0]) sci_ans("Mean y", s / (x[n - 1] - x[0]), "", 0);
    return true;
}

//--- Particles and quantum (3.2) ---------------------------------------------------------------------

static sci_field_t const spec_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "a nucleus|an ion|another particle" },
    { 'Z', "Protons Z", "Z", NULL, SF_POS | SF_WHOLE | SF_EXACT, .when = 'X', .on = 1 },
    { 'N', "Neutrons N", "N", NULL, SF_GE0 | SF_WHOLE | SF_EXACT | SF_IN, .when = 'X', .on = 1 },
    { 'n', "Charge of ion, in e", "n", NULL, SF_WHOLE | SF_EXACT, .when = 'X', .on = 2, .ph = "(such as 2 or -3)" },
    { 'A', "Nucleons A", "A", NULL, SF_POS | SF_WHOLE | SF_EXACT, .when = 'X', .on = 3 },
    { 'Q', "Charge", "Q", U_Q, 0, .lo = -1e-6f, .hi = 1e-6f },
    { 'm', "Mass", "m", U_MK, SF_POS, .lo = 1e-31f, .hi = 1e-20f },
    { 'S', "Specific charge", "specific charge", U_SC },
    { 'F', "Field that holds it up", "E", U_EF, SF_POS, .when = 'X', .on = 6 }, { 'g', "g", "g", U_g, CONST, .def = 9.81 },
    C_E, { 'u', "Mass of a nucleon", "m(nucleon)", U_MK, CONST, .def = 1.67e-27 },
};
static char const *const spec_e[] = { "X0:Q=Z*e", "X1:Q=n*e", "X0:m=A*u", "X1:m=A*u", "S=Q/m", "F=g/abs(S)", 0 };
static bool specific(void)                  /* counts alone are values too here */
{
    int x = sci_opt('X');
    bool nn = !x && sci_has('N');
    if(nn && sci_has('Z') && sci_has('A') && sci_v('A') != sci_v('Z') + sci_v('N')) return sci_fail("Check the values:", "A must be Z+N");
    if(nn && sci_has('Z') && !sci_has('A')) { sci_set('A', sci_v('Z') + sci_v('N')); sci_line("A=Z+N=%.0f", sci_v('A')); }
    if(nn && sci_has('A') && !sci_has('Z')) {
        if(sci_v('N') >= sci_v('A')) return sci_fail("Check the values:", "N must be less than A");
        sci_set('Z', sci_v('A') - sci_v('N'));
        sci_line("Z=A-N=%.0f", sci_v('Z'));
    }
    if(x < 2 && sci_has('Z') && sci_has('A') && x == 0 && sci_v('Z') > sci_v('A')) return sci_fail("Check the values:", "Z can't be more than A");
    for(char const *p = "nQS"; *p; p++) if(sci_has(*p) && (sci_v(*p) == 0 || (!x && sci_v(*p) < 0))) return sci_fail("Check the charge:", "It can't be 0 here; a nucleus is +");
    if(x == 1 && sci_has('n') && sci_v('n') > 0) sci_check("!Taken as a positive ion. For a negative one type -%s", sci_n(sci_v('n'), 0));
    if(x < 2 && !sci_has('Q') && !sci_has('m') && !sci_has('S')) {
        char k = x ? 'n' : 'Z';
        if(!sci_has(k) || !sci_has('A')) return sci_fail("Not enough values", x ? "Fill in the charge and A" : "Fill in Z and A");
        double q = sci_v(k) * 1.6e-19, m = sci_v('A') * 1.67e-27;
        sci_line("Q=%s" S_X "1.60" S_X "10\xe5\xcc\xe5\xc1\xe5\xc9=%s C", sci_n(sci_v(k), 0), sci_n(q, 0));
        sci_line("m=%s" S_X "1.67" S_X "10\xe5\xcc\xe5\xc2\xe5\xc7=%s kg", sci_n(sci_v('A'), 0), sci_n(m, 0));
        sci_line("Specific charge=" SFRAC("Q", "m") "=" SFRAC("%s", "%s") "=%s C kg" S_1, sci_n(q, 0), sci_n(m, 0), sci_n(q / m, 0));
        if(x) sci_line("(The electrons' mass is left out: it is very small)");
        sci_ans("Specific charge", q / m, "C kg" S_1, 3);
        sci_ans("Charge", q, "C", 3);
        sci_ans("Mass", m, "kg", 3);
        if(!x && !nn) sci_ans_text("Neutrons N", sci_n(sci_v('A') - sci_v('Z'), 0));
        return true;
    }
    if(!sci_solve_eqs()) return false;
    if(x && sci_has('S')) sci_check(sci_v('S') < 0 ? "Negative charge: a field that holds it up points down" : "Positive charge: a field that holds it up points up (negative: down)");
    if(!x && !nn && sci_has('Z') && sci_has('A')) {
        double Z = round(sci_v('Z')), A = round(sci_v('A'));
        sci_line("Whole numbers: Z=%.0f, A=%.0f; neutrons=A-Z=%.0f", Z, A, A - Z);
        if(A >= Z) sci_ans_text("Neutrons N", sci_n(A - Z, 0));
    }
    return true;
}

static sci_field_t const decay_f[] = {
    { 'A', "Nucleons A at start", "A", NULL, SF_POS | SF_WHOLE | SF_EXACT },
    { 'Z', "Protons Z at start", "Z", NULL, SF_POS | SF_WHOLE | SF_EXACT },
    { 'a', "Alphas emitted", NULL, NULL, SF_GE0 | SF_WHOLE | SF_EXACT },
    { 'b', "Beta minus emitted", NULL, NULL, SF_GE0 | SF_WHOLE | SF_EXACT },
    { 'p', "Beta plus or capture", NULL, NULL, SF_DEF | SF_GE0 | SF_WHOLE | SF_EXACT, .def = 0 },
    { 'n', "Neutrons emitted", NULL, NULL, SF_DEF | SF_GE0 | SF_WHOLE | SF_EXACT, .def = 0 },
    { 'B', "Nucleons A at end", NULL, NULL, SF_GE0 | SF_WHOLE | SF_EXACT, .ph = "(to find how many)" },
    { 'Y', "Protons Z at end", NULL, NULL, SF_GE0 | SF_WHOLE | SF_EXACT },
};
static bool decays(void)
{
    double A = sci_v('A'), Z = sci_v('Z'), p = sci_has('p') ? sci_v('p') : 0, n = sci_has('n') ? sci_v('n') : 0, a, b;
    if(!sci_has('A') || !sci_has('Z')) return sci_fail("Not enough values", "Fill in A and Z at the start");
    if(Z > A) return sci_fail("Check the values:", "Z can't be more than A");
    if(sci_has('B') && sci_has('Y')) {
        if(sci_has('a') || sci_has('b')) return sci_fail("Nothing to find", "Clear the alphas and betas, or A and Z at the end");
        a = (A - sci_v('B') - n) / 4;
        if(a < 0 || a != floor(a)) return sci_fail("Check the values:", "A must go down by 4 for each alpha");
        b = sci_v('Y') - Z + 2 * a + p;
        if(b < 0) return sci_fail("Check the values:", "It needs beta plus decays: fill in how many");
        sci_line("Alphas=" SFRAC("%.0f-%.0f", "4") "=%.0f", A - n, sci_v('B'), a);
        sci_line("The alphas take 2" S_X "%.0f=%.0f from Z: %.0f; each beta minus adds 1", a, 2 * a, Z - 2 * a);
        sci_line("Beta minus=%.0f-%.0f=%.0f", sci_v('Y') + p, Z - 2 * a, b);
        sci_ans_text("Alphas emitted", sci_n(a, 0));
        sci_ans_text("Beta minus emitted", sci_n(b, 0));
        return true;
    }
    if(sci_has('B') || sci_has('Y')) return sci_fail("Not enough values", "Fill in both A and Z at the end, or neither");
    a = sci_has('a') ? sci_v('a') : 0;
    b = sci_has('b') ? sci_v('b') : 0;
    double B = A - 4 * a - n, Y = Z - 2 * a + b - p;
    if(B < Y || Y < 0 || B <= 0) return sci_fail("Check the values:", "No nucleus has that many protons and neutrons");
    sci_line("Alpha: A-4, Z-2; beta minus: Z+1; beta plus or electron capture: Z-1");
    sci_line("A=%.0f-4" S_X "%.0f-%.0f=%.0f", A, a, n, B);
    sci_line("Z=%.0f-2" S_X "%.0f+%.0f-%.0f=%.0f", Z, a, b, p, Y);
    sci_line("Neutrons=A-Z=%.0f-%.0f=%.0f", B, Y, B - Y);
    sci_ans_text("Nucleons A", sci_n(B, 0));
    sci_ans_text("Protons Z", sci_n(Y, 0));
    sci_ans_text("Neutrons N", sci_n(B - Y, 0));
    return true;
}

static sci_field_t const phot_f[] = {
    { 'L', "Wavelength", la_, SU_LEN, SF_POS, 4 }, { 'f', "Frequency", "f", U_F_, SF_POS },
    { 'E', "Photon energy", "E", U_EV, SF_POS, .hi = 1e-8f }, { 'V', "Voltage of an LED", "V", U_VT, SF_POS | SF_STEP, .ph = "(that just lights it)" }, { 'p', "Photon momentum", "p", U_P, SF_POS, .hi = 1e-15f },
    { 'P', "Power of the light", "P", U_W, SF_POS }, { 'n', "Photons per second", "n", U_PS, SF_POS },
    { 'h', "Planck constant h", "h", U_JS, GIVEN | SF_3, .def = 6.63e-34, .lo = 5e-34f, .hi = 8e-34f }, C_C, C_E,
};
static char const *const phot_e[] = { "f=c/L", "E=e*V", "E=h*f", "p=h/L", "n=P/E", 0 };

static sci_field_t const pe_f[] = {
    { 'L', "Wavelength of light", la_, SU_LEN, SF_POS, 4, .lo = 1e-9f, .hi = 1e-5f }, { 'f', "Frequency of light", "f", U_F_, SF_POS }, { 'E', "Photon energy", "hf", U_EV, SF_POS, .hi = 1e-15f },
    { 'W', "Work function " ph_, ph_, U_EV, SF_POS, 1, .lo = 1e-19f, .hi = 2e-18f }, { 'F', "Threshold frequency", "f" s0_, U_F_, SF_POS },
    { 'K', "Maximum KE", "Ek(max)", U_EV, SF_GE0, .hi = 1e-15f }, { 'V', "Stopping potential", "Vs", U_VT, SF_GE0 }, { 'v', "Maximum speed", "v", U_V, SF_GE0 },
    { 'I', "Photocurrent", "I", U_A, SF_POS, 2 }, { 'n', "Electrons per second", "n", U_PS, SF_POS },
    C_H, C_C, C_E, { 'm', "Electron mass", "m", U_MK, CONST, .def = 9.11e-31 },
};
static char const *const pe_e[] = { "f=c/L", "E=h*f", "W=h*F", "E=W+K", "K=e*V", "K=m*v^2/2", "I=n*e", 0 };
static bool photoelectric(void)
{
    double h = 6.63e-34, E = sci_has('E') ? sci_v('E') : sci_has('f') ? h * sci_v('f') : sci_has('L') ? h * LIGHT / sci_v('L') : NAN,
        W = sci_has('W') ? sci_v('W') : sci_has('F') ? h * sci_v('F') : NAN;
    if(E < W * (1 - 1e-9) && !sci_has('K') && !sci_has('V') && !sci_has('v')) {
        sci_conv("LfEWF");
        sci_line("Photon energy hf=%s J, work function " ph_ "=%s J", sci_n(E, 0), sci_n(W, 0));
        sci_line("hf is less than " ph_ ": no photoelectrons, however bright the light is");
        sci_ans_text("Photoelectrons", "none");
        sci_ans("Photon energy", E, "J", 0);
        return true;
    }
    return sci_solve_eqs() && !too_fast('v');
}

static sci_field_t const level_f[] = {
    { 'A', "Higher level", "E" s1_, U_EV, 0, 1, .lo = -1e-11f, .hi = 1e-11f }, { 'B', "Lower level", "E" s2_, U_EV, 0, 1, .lo = -1e-11f, .hi = 1e-11f }, { 'E', "Energy of the photon", "E", U_EV, SF_POS, 1 },
    { 'f', "Frequency", "f", U_F_, SF_POS }, { 'L', "Wavelength", la_, SU_LEN, SF_POS, 4 },
    { 'n', "Levels, how many", "n", NULL, SF_POS | SF_WHOLE | SF_EXACT | SF_IN, .ph = "(to count the lines)" }, { 'N', "Different photons", "N", NULL, SF_GE0 | SF_EXACT }, C_H, C_C,
};
static char const *const level_e[] = { "N=n*(n-1)/2", "E=A-B", "E=h*f", "f=c/L", 0 };

static sci_field_t const dbr_f[] = {
    { 'X', "Particle", NULL, NULL, 0, .opts = PARTICLE_N },
    { 'm', "Mass", "m", U_MK, SF_POS, .when = 'X', .on = 16 }, { 'q', "Charge", "Q", U_Q, 0, 5, .lo = -1e-6f, .hi = 1e-6f, .when = 'X', .on = 16 },
    { 'V', "Accelerated through", "V", U_VT, SF_POS, .lo = 0.001f, .hi = 1e7f, .when = 'X', .on = 23 }, { 'K', "Kinetic energy", "Ek", U_EV, SF_POS }, { 'v', "Speed", "v", U_V, SF_POS },
    { 'p', "Momentum", "p", U_P, SF_POS }, { 'L', "de Broglie wavelength", la_, SU_LEN, SF_POS }, { 'h', "Planck constant", "h", U_JS, GIVEN | SF_3, .def = 6.63e-34 },
};
static char const *const dbr_e[] = { "K=q*V", "K=m*v^2/2", "p=m*v", "L=h/p", 0 };
static sci_field_t const pair_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "Annihilation|Pair production" },
    { 'r', "Rest energy of each", "E" s0_, U_MEV, SF_DEF | SF_POS, .def = 0.510999 },
    { 'K', "KE of each particle", "Ek", U_MEV, SF_SOFT | SF_GE0, .def = 0, .ph = "(empty: 0)", .say = "The particles taken at rest" },
    { 'E', "Energy of a photon", "E", U_MEV, SF_POS }, { 'f', "Its frequency", "f", U_F_, SF_POS }, { 'L', "Its wavelength", la_, SU_LEN, SF_POS },
    { 'h', "Planck constant", "h", NULL, CONST, .def = 6.63e-34 / 1.6e-13 }, C_C,
};
static char const *const pair_e[] = { "X0:E=r+K", "X1:E=2*(r+K)", "E=h*f", "f=c/L", 0 };

//--- Waves and optics (3.3) ---------------------------------------------------------------------------

static sci_field_t const wave_f[] = {
    { 'v', "Wave speed", "v", U_V, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'L', "Wavelength", la_, SU_LEN, SF_POS }, { 'T', "Period", "T", U_T, SF_POS },
    { 'x', "Points this far apart", "x", SU_LEN, SF_POS }, { 's', "or this much later", D_ "t", U_T, SF_POS | SF_IN }, { 'P', "Phase difference", "phase difference", U_PH, SF_POS },
    { 'd', "Distance travelled", "d", SU_LEN, SF_POS }, { 't', "Time it takes", "t", U_T, SF_POS }, { 'N', "Waves in that distance", "waves", NULL, SF_POS },
    { 'u', "You move with it at", "u", U_V, SF_IN, .ph = "(towards it: -)" }, { 'F', "Frequency you meet", "f(met)", U_F_, SF_POS },
};
static char const *const wave_e[] = { "f=1/T", "v=f*L", "v=d/t", "P=360*x/L", "P=360*s/T", "N=d/L", "F=(v-u)/L", 0 };

static bool wave(void)
{
    if(!sci_solve_eqs()) return false;
    if(!wave_ok()) return false;
    double P = sci_v('P'), q = fmod(P, 360);
    if(P > 360 + 1e-6) {
        sci_line("Take off whole turns of 360" DG ": %s" DG, sci_n(q, 0));
        sci_ans_in('P', "less whole turns", q < 1e-6 || q > 360 - 1e-6 ? 0 : q);
    }
    return true;
}

static sci_field_t const stat_f[] = {
    { 'n', "Harmonic", "n", NULL, COUNT, .def = 1, .ph = "(empty: 1, the first)", .say = "Harmonic taken: the first (n=1)" }, { 'l', "Length between ends", "l", SU_LEN, SF_POS }, { 'L', "Wavelength", la_, SU_LEN, SF_POS }, { 'a', "Node to next node", "node to node", SU_LEN, SF_POS },
    { 'f', "Frequency", "f", U_F_, SF_POS }, { 'v', "Wave speed", "v", U_V, SF_POS }, { 'h', "Mass hung on it", "m", SU_KG, SF_POS }, { 'T', "Tension", "T", U_F, SF_POS },
    { 'M', "Mass of the string", "M", SU_KG, SF_POS, 1, .hi = 5 }, { 'Y', "Its whole length", "L", SU_LEN, SF_POS }, { 'u', "Mass per unit length", mu_, U_MU, SF_POS, .hi = 10 }, C_g,
};
static char const *const stat_e[] = { "T=h*g", "u=M/Y", "L=2*l/n", "v=f*L", "v=sqrt(T/u)", "a=L/2", 0 };

static bool string(void)
{
    if(!sci_solve_eqs()) return false;
    return wave_ok();
}

static sci_field_t const slit_f[] = {
    { 'L', "Wavelength", la_, SU_LEN, SF_POS, 4, .lo = 1e-11f, .hi = 0.2f }, { 's', "Slit separation", "s", SU_LEN, SF_POS, 2, .lo = 1e-6f, .hi = 0.5f }, { 'D', "Slits to screen", "D", SU_LEN, SF_POS },
    { 'w', "Fringe spacing", "w", SU_LEN, SF_POS, 2 }, { 'W', "Width of some fringes", "width", SU_LEN, SF_POS | SF_IN, 2 },
    { 'n', "How many spaces", "n", NULL, SF_POS | SF_EXACT | SF_IN, .ph = "(in that width)" },
};
static char const *const slit_e[] = { "w=W/n", "w=L*D/s", 0 };

static sci_field_t const path_f[] = {
    { 's', "Between the sources", "s", SU_LEN, SF_POS }, { 'D', "Straight out, to line", "D", SU_LEN, SF_POS }, { 'x', "Along, from the middle", "x", SU_LEN, SF_GE0 },
    { 'P', "Path difference", "path difference", SU_LEN, SF_GE0 }, { 'n', "Wavelengths in it", "n", NULL, SF_POS | SF_EXACT, .ph = "(1st loud place: 1)" },
    { 'L', "Wavelength", la_, SU_LEN, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'v', "Wave speed", "v", U_V, SF_POS },
};
static char const *const path_e[] = { "P=sqrt(D^2+(x+s/2)^2)-sqrt(D^2+(x-s/2)^2)", "P=n*L", "v=f*L", 0 };

static sci_field_t const grat_f[] = {
    { 'X', "Find", NULL, NULL, 0, .opts = "angle, " la_ " or d|how many orders" },
    { 'N', "Lines", "N", U_LI, SF_POS, 1, .lo = 5e3f, .hi = 1e7f }, { 'd', "Slit spacing d", "d", SU_LEN, SF_POS }, { 'L', "Wavelength", la_, SU_LEN, SF_POS, 4, .lo = 1e-11f, .hi = 1e-4f },
    { 'n', "Order n", "n", NULL, SF_SOFT | SF_EXACT | SF_POS, .def = 1, .ph = "(empty: 1)", .say = "Order taken: 1", .when = 'X', .on = 1 }, { 'A', "Angle from the middle", th_, U_DEG, SF_POS, .when = 'X', .on = 1 },
    { 'B', "Between the two at n", "2" th_, U_DEG, SF_POS, .when = 'X', .on = 1 },
    { 'D', "Grating to screen", "D", SU_LEN, SF_POS | SF_IN, .when = 'X', .on = 1 }, { 'x', "Middle to the spot", "x", SU_LEN, SF_POS, .when = 'X', .on = 1 },
    { 'm', "Same angle: its order", "m", NULL, SF_EXACT | SF_POS | SF_WHOLE | SF_IN, .when = 'X', .on = 1, .ph = "(another colour)" }, { 'M', "and its wavelength", la_ s2_, SU_LEN, SF_POS, 4, .when = 'X', .on = 1 },
};
static char const *const grat_e[] = { "d=1/N", "X0:B=2*A", "X0:x=D*tan(A)", "X0:n*L=d*sin(A)", "X0:M=n*L/m", 0 };
static bool grating(void)
{
    double d = sci_has('d') ? sci_v('d') : sci_has('N') ? 1 / sci_v('N') : NAN, L = sci_v('L');
    if((sci_has('A') && sci_v('A') >= 90) || (sci_has('B') && sci_v('B') >= 180)) return sci_fail("Check the angle:", "It must be less than 90" DG " from the middle");
    if(sci_opt('X')) {
        if(isnan(d) || isnan(L)) return sci_fail("Not enough values", "Fill in the lines or d, and the wavelength");
        int n = (int)floor(d / L + 1e-9);
        sci_conv("NdL");
        if(!sci_has('d')) sci_line("d=" SFRAC("1", "N") "=" SFRAC("1", "%s") "=%s m", sci_n(sci_v('N'), 0), sci_n(d, 0));
        sci_line("sin " th_ " is at most 1: n=" SFRAC("d", la_) "=" SFRAC("%s", "%s") "=%s", sci_n(d, 0), sci_n(L, 0), sci_n(d / L, 3));
        sci_line("The highest order is %d; both sides and the middle: 2" S_X "%d+1=%d", n, n, 2 * n + 1);
        sci_ans_text("Highest order", sci_n(n, 0));
        sci_ans_text("Maxima in all", sci_n(2 * n + 1, 0));
        return true;
    }
    double o = sci_has('n') ? sci_v('n') : 1;
    if(!isnan(d) && !isnan(L) && o * L / d > 1 + 1e-9) {
        char t[70];
        snprintf(t, sizeof t, "sin " th_ " would be %s. The highest order is %d", sci_n(o * L / d, 3), (int)floor(d / L + 1e-9));
        return sci_fail("There is no such order", t);
    }
    if(!sci_solve_eqs()) return false;
    double n = sci_v('n');
    if(sci_has('n') && fabs(n - round(n)) > 0.05) return sci_fail("Check the values:", "The order is not a whole number");
    return true;
}

static sci_field_t const refr_f[] = {
    { 'X', "Find", NULL, NULL, 0, .opts = "Refraction|Critical angle|Way into a fibre" },
    { 'n', "n of where it starts", "n" s1_, NULL, SF_POS, .hi = 5 }, { 'm', "n of the other side", "n" s2_, NULL, SF_POS | SF_SOFT, .def = 1, .ph = "(empty: 1, air)", .say = "The other side taken: air (n=1)", .hi = 5 },
    { 'A', "Angle of incidence", th_ s1_, U_DEG, SF_GE0, .when = 'X', .on = 1 }, { 'B', "Angle of refraction", th_ s2_, U_DEG, SF_GE0, .when = 'X', .on = 1 },
    { 'C', "Critical angle", th_ "c", U_DEG, SF_POS, .when = 'X', .on = 6 },
    { 'P', "Between the two faces", "A", U_DEG, SF_DEF | SF_EXACT | SF_POS, .def = 90, .when = 'X', .on = 4, .say = "Faces at %s" DG " (a fibre: 90" DG ")" }, { 'r', "Refracted going in", "r", U_DEG, SF_GE0, .when = 'X', .on = 4 }, { 'i', "Angle going in, air", "i", U_DEG, SF_GE0, .when = 'X', .on = 4 },
};
static char const *const refr_e[] = { "X0:n*sin(A)=m*sin(B)", "X1:m=n*sin(C)", "X2:m=n*sin(C)", "X2:r=P-C", "X2:n*sin(r)=sin(i)", 0 };
#define RAD (3.14159265358979324 / 180)
static bool refraction(void)
{
    static char const *const low = "A refractive index can't be less than 1";
    double n = sci_v('n'), m = sci_has('m') ? sci_v('m') : 1;
    for(char const *p = "ABCri"; *p; p++) if(sci_has(*p) && sci_v(*p) >= 90 + 1e-9) return sci_fail("Check the angle:", "Angles are from the normal: at most 90" DG);
    if((sci_has('n') && n < 0.9999) || m < 0.9999) return sci_fail("Check the values:", low);
    if(sci_opt('X') && sci_has('n') && (sci_opt('X') == 2 || !sci_has('C')) && n <= m) return sci_fail("No critical angle", "Light must start in the larger refractive index");
    if(sci_opt('X') == 2 && sci_has('n') && sci_has('P') && !sci_has('i')) {
        double c = sci_has('C') ? sci_v('C') : asin(fmin(1, m / n)) / RAD, r = sci_v('P') - c;
        if(r < -1e-9) return sci_fail("Check the angle:", "The critical angle is more than the angle between the faces");
        if(n * sin(r * RAD) > 1 + 1e-9) return sci_fail("Every angle works", "Whatever the angle going in, it is totally reflected");
    }
    if(!sci_opt('X') && sci_has('n') && sci_has('A') && !sci_has('B')) {
        double s = n * sin(sci_v('A') * RAD) / m;
        if(s > 1 + 1e-9) {
            double c = asin(m / n) / RAD;
            sci_conv("A");
            sci_line("sin " th_ s2_ "=" SFRAC("n" s1_ "sin " th_ s1_, "n" s2_) "=%s: more than 1", sci_n(s, 3));
            sci_line("sin " th_ "c=" SFRAC("%s", "%s") ", " th_ "c=%s" DG, sci_n(m, 0), sci_n(n, 0), sci_n(c, 3));
            sci_line("%s" DG " is more than the critical angle: total internal reflection", sci_n(sci_v('A'), 0));
            sci_ans_text("The ray", "is totally reflected");
            sci_ans("Critical angle", c, DG, 0);
            sci_ans("Angle of reflection", sci_v('A'), DG, 0);
            return true;
        }
    }
    if(!sci_solve_eqs()) return false;
    if((sci_has('n') && sci_v('n') < 0.9999) || (sci_has('m') && sci_v('m') < 0.99)) return sci_fail("Check the values:", low);
    if(!sci_opt('X') && sci_has('n') && sci_has('m') && sci_v('n') > sci_v('m') * 1.00001)
        sci_line("Less than the critical angle, sin" S_1 "(" SFRAC("n" s2_, "n" s1_) ")=%s" DG ": it is refracted", sci_n(asin(sci_v('m') / sci_v('n')) / RAD, 3));
    return true;
}

static sci_field_t const med_f[] = {
    { 'n', "Refractive index", "n", NULL, SF_POS, .hi = 5 }, { 'v', "Speed in it", "v", U_V, SF_POS }, { 'L', "Wavelength in air", la_, SU_LEN, SF_POS, 4 },
    { 'M', "Wavelength in it", la_ "(in it)", SU_LEN, SF_POS, 4 }, { 'f', "Frequency", "f", U_F_, SF_POS },
    { 'd', "Length of it", "d", SU_LEN, SF_POS }, { 't', "Time through it", "t", U_T, SF_POS }, C_C,
};
static char const *const med_e[] = { "v=d/t", "n=c/v", "n=L/M", "f=c/L", 0 };
static bool medium(void)
{
    if(!sci_solve_eqs()) return false;
    return sci_v('n') < 0.9999 ? sci_fail("Check the values:", "A refractive index can't be less than 1") : true;
}

//--- Mechanics (3.4.1) -----------------------------------------------------------------------------------

static sci_field_t const comp_f[] = {
    { 'X', "Find", NULL, NULL, 0, .opts = "The two components|The resultant" },
    { 'F', "Size (force, velocity)", "F", NULL, SF_POS }, { 'A', "Angle to direction 1", th_, U_DEG, SF_GE0 },
    { 'x', "Along direction 1", "F" s1_, NULL, SF_GE0 }, { 'y', "At 90" DG " to it", "F" s2_, NULL, SF_GE0 },
};
static char const *const comp_e[] = { "X0:x=F*cos(A)", "X0:y=F*sin(A)", "X1:F=sqrt(x^2+y^2)", "X1:y=x*tan(A)", 0 };
static bool components(void)
{
    if(sci_has('A') && sci_v('A') > 90) return sci_fail("Check the angle:", "Use the angle under 90" DG);
    if(sci_opt('X') && sci_has('x') && sci_v('x') == 0) return sci_fail("Along direction 1", "is 0: the resultant is the other one");
    return sci_solve_eqs();
}

static sci_grid_t const res_g = { 9, 2, { "Force (or velocity)", "Direction / " DG }, "nn" };
static bool resultant(void)
{
    double X = 0, Y = 0, U[2];
    int n = 0, nu = 0;
    sci_line("Direction: from the right, anticlockwise (up is 90" DG ")");
    for(int r = 0; r < 9; r++) {
        double f = sci_num(r, 0), a = sci_num(r, 1);
        if(isnan(f) && isnan(a)) continue;
        if(isnan(f) && nu < 2) { U[nu++] = a; continue; }       /* its size is to be found */
        if(isnan(f) || isnan(a)) return sci_fail("Not enough values", isnan(a) ? "Each row needs a direction" : "Two sizes at most can be found");
        double x = f * cos(a * RAD), y = f * sin(a * RAD);
        X += x; Y += y; n++;
        sci_line("%s at %s" DG ": right %s, up %s", sci_n(f, 0), sci_n(a, 0), sci_n(fabs(x) < 1e-12 * fabs(f) ? 0 : x, 0), sci_n(fabs(y) < 1e-12 * fabs(f) ? 0 : y, 0));
    }
    if(nu == 1) return sci_fail("Not enough values", "Fill in every size, or leave out two that keep it at rest");
    if(nu) {
        double d = sin((U[1] - U[0]) * RAD);
        if(!n) return sci_fail("Not enough values", "Fill in the known force too (a weight: 270" DG ")");
        if(fabs(d) < 1e-9) return sci_fail("Check the directions:", "The two are along one line");
        double p = (Y * cos(U[1] * RAD) - X * sin(U[1] * RAD)) / d, q = (X * sin(U[0] * RAD) - Y * cos(U[0] * RAD)) / d;
        if(p <= 0 || q <= 0) return sci_fail("Check the directions:", "These two can't hold it still: which way does each one pull?");
        sci_check("At rest: the forces add up to 0");
        sci_line("F" s1_ "cos(%s" DG ")+F" s2_ "cos(%s" DG ")=%s", sci_n(U[0], 0), sci_n(U[1], 0), sci_n(fabs(X) < 1e-9 * fabs(Y) ? 0 : -X, 0));
        sci_line("F" s1_ "sin(%s" DG ")+F" s2_ "sin(%s" DG ")=%s", sci_n(U[0], 0), sci_n(U[1], 0), sci_n(-Y, 0));
        char t[40];
        for(int i = 0; i < 2; i++) { snprintf(t, sizeof t, "Force at %s" DG, sci_n(U[i], 0)); sci_ans(t, i ? q : p, "", 0); }
        return true;
    }
    if(n < 2) return sci_fail("Not enough values", "Fill in two forces or more");
    double R = hypot(X, Y), t = 0;
    for(int r = 0; r < 9; r++) if(!isnan(sci_num(r, 0))) t += fabs(sci_num(r, 0));
    if(R < 1e-9 * t) { X = Y = R = 0; }
    if(fabs(X) < 1e-9 * t) X = 0;
    if(fabs(Y) < 1e-9 * t) Y = 0;
    sci_line("Total: right %s, up %s", sci_n(X, 0), sci_n(Y, 0));
    sci_line("Resultant=\3%s\4" "2\2+%s\4" "2\2\2=%s", X < 0 ? sci_n(-X, 0) : sci_n(X, 0), Y < 0 ? sci_n(-Y, 0) : sci_n(Y, 0), sci_n(R, 0));
    if(R == 0) { sci_ans_text("Resultant", "0: they balance"); sci_check("!In equilibrium if they act at one point: else the moments must balance too"); return true; }
    double a = atan2(Y, X) / RAD;
    if(a < 0) a += 360;
    sci_ans("Resultant", R, "", 0);
    sci_ans("Its direction", a, DG, 3);
    sci_ans("Total to the right", X, "", 0);
    sci_ans("Total up", Y, "", 0);
    sci_line("A force to balance it: %s at %s" DG, sci_n(R, 3), sci_n(fmod(a + 180, 360), 3));
    return true;
}

static sci_grid_t const mom_g = { 8, 4, { "Turns", "Force/N", "Distance", "Angle/" DG }, "snnn", .sides = "Clockwise|Anticlock" };
static sci_field_t const mom_f[] = { { 'X', "Distances are in", NULL, NULL, 0, .opts = "m|cm|mm" }, { 'U', "All forces up, N", NULL, NULL, SF_GE0, .ph = "(such as 4+6)" }, { 'D', "All forces down, N", NULL, NULL, SF_GE0, .ph = "(or empty)" } };
static bool moments(void)
{
    static char const *const u[] = { "m", "cm", "mm" };
    static double const uk[] = { 1, 1e-2, 1e-3 };
    double k = uk[sci_opt('X')], tot[2] = { 0, 0 }, Fm = NAN, dm = NAN, am = 90;
    int n = 0, miss = -1, side = 0, what = 0;
    for(int r = 0; r < 8; r++) {
        if(sci_cell(r, 0)[0]) side = sci_cell(r, 0)[0] == '1';
        double f = sci_num(r, 1), d = sci_num(r, 2), a = sci_num(r, 3);
        if(isnan(f) && isnan(d)) { if(!isnan(a)) return sci_fail("Not enough values", "A row has only an angle"); continue; }
        if(isnan(a)) a = 90;
        if(a <= 0 || a >= 180) return sci_fail("Check the angle:", "It is between the force and the line to the pivot: 0" DG " to 180" DG);
        if((!isnan(f) && f < 0) || (!isnan(d) && d < 0)) return sci_fail("Check the table:", "Not negative: choose which way it turns");
        n++;
        if(isnan(f) || isnan(d)) {
            if(miss >= 0) return sci_fail("Not enough values", "Only one value can be found");
            miss = side; what = isnan(f); Fm = f; dm = d; am = a;
            continue;
        }
        double m = f * d * k * sin(a * RAD);
        tot[side] += m;
        if(a == 90) sci_line("%s: %s" S_X "%s=%s N m", side ? "Anticlockwise" : "Clockwise", sci_n(f, 0), sci_n(d * k, 0), sci_n(m, 0));
        else sci_line("%s: %s" S_X "%s" S_X "sin(%s" DG ")=%s N m", side ? "Anticlockwise" : "Clockwise", sci_n(f, 0), sci_n(d * k, 0), sci_n(a, 0), sci_n(m, 0));
    }
    if(!n) return sci_fail("Not enough values", "Fill in a row for each force");
    if(miss < 0) {
        double m = tot[0] - tot[1];
        if(n == 1) { sci_ans("Moment", fabs(m), "N m", 0); return true; }
        sci_line("Clockwise: %s N m, anticlockwise: %s N m", sci_n(tot[0], 0), sci_n(tot[1], 0));
        if(sci_has('U') != sci_has('D')) return sci_fail("Not enough values", "Fill in the forces up and down, or neither");
        double up = sci_v('U') - sci_v('D');
        bool turn = fabs(m) >= 1e-9 * (tot[0] + tot[1]), push = sci_has('U') && sci_z(up, sci_v('U')) != 0;
        if(sci_has('U')) sci_line("Forces: %s up, %s down", sci_n(sci_v('U'), 0), sci_n(sci_v('D'), 0));
        if(push) { sci_ans(up > 0 ? "Resultant force, up" : "Resultant force, down", fabs(up), "N", 0); sci_check("!Not in equilibrium: the forces don't balance"); }
        if(!turn) {
            sci_ans_text("Resultant moment", "0: they balance");
            if(!sci_has('U')) sci_check("!Only the moments balance. In equilibrium the forces must too");
            else if(!push) sci_check("!In equilibrium, if the forces left and right balance too");
            return true;
        }
        sci_ans("Resultant moment", fabs(m), "N m", 0);
        sci_ans_text("It turns", m > 0 ? "clockwise" : "anticlockwise");
        return true;
    }
    if(n < 2) return sci_fail("Not enough values", "Fill in the other forces too");
    double need = tot[!miss] - tot[miss];
    sci_line("In equilibrium: clockwise moments=anticlockwise moments");
    if(need <= 0) return sci_fail("Check which way it turns", "The others would need it to turn the other way");
    double arm = sin(am * RAD);
    sci_line("Its moment=%s-%s=%s N m", sci_n(tot[!miss], 0), sci_n(tot[miss], 0), sci_n(need, 0));
    if(what) {
        if(dm == 0) return sci_fail("Check the table:", "A force at the pivot has no moment");
        double f = need / (dm * k * arm);
        if(am == 90) sci_line("Force=" SFRAC("%s", "%s") "=%s N", sci_n(need, 0), sci_n(dm * k, 0), sci_n(f, 0));
        else sci_line("Force=" SFRAC("%s", "%s" S_X "sin(%s" DG ")") "=%s N", sci_n(need, 0), sci_n(dm * k, 0), sci_n(am, 0), sci_n(f, 0));
        sci_ans("Force", f, "N", 0);
    }
    else {
        if(Fm == 0) return sci_fail("Check the table:", "A force of 0 has no moment");
        double d = need / (Fm * arm);
        sci_line("Distance=" SFRAC("%s", "%s") "=%s m", sci_n(need, 0), sci_n(Fm * arm, 0), sci_n(d, 0));
        sci_ans("Distance", d / k, u[sci_opt('X')], 0);
    }
    return true;
}

static sci_field_t const beam_f[] = {
    { 'L', "Length of the beam", "L", SU_LEN, SF_POS | SF_IN }, { 'c', "Its centre of mass at", "c", SU_LEN, SF_GE0 | SF_IN, .ph = "(uniform: the middle)" }, { 'W', "Weight of the beam", "W", U_W_, SF_GE0 }, { 'A', "Support 1 at", "a", SU_LEN, SF_GE0, .ph = "(from the left end)" }, { 'B', "Support 2 at", "b", SU_LEN, SF_POS, .ph = "(from the left end)" },
    { 'F', "Load on it", "F", U_W_, SF_GE0 | SF_SOFT, .def = 0, .ph = "(empty: none)", .say = "No load but the beam itself" }, { 'x', "Load at", "x", SU_LEN, SF_GE0, .ph = "(empty: where it tips)" }, { 'P', "Force of support 1", "R" s1_, U_F }, { 'Q', "Force of support 2", "R" s2_, U_F },
};
static char const *const beam_e[] = { "Q*(B-A)=W*(c-A)+F*(x-A)", "P=W+F-Q", 0 };
static bool beam(void)
{
    if(sci_has('L') && !sci_has('c')) { sci_conv("L"); sci_set('c', sci_v('L') / 2); sci_check("Uniform beam: its weight is at the middle, %s m", sci_n(sci_v('c'), 0)); }
    if(sci_has('A') && sci_has('B') && sci_v('B') <= sci_v('A')) return sci_fail("Check the supports:", "Support 2 is the one on the right");
    bool load = sci_has('F') && sci_v('F') > 0;
    double c = sci_v('c'), A = sci_v('A'), B = sci_v('B'), W = sci_v('W'), F = sci_v('F'), L = sci_v('L');
    if(load && !sci_has('x') && !sci_has('P') && !sci_has('Q') && !isnan(c + A + B + W)) {
        if(c < A || c > B) return sci_fail("Check the supports:", "It tips by itself: its weight isn't between them");
        sci_conv("WFAB");
        double r = W * (B - c) / F, l = W * (c - A) / F;
        sci_check("It is about to tip: the other support has no force on it");
        sci_line("Moments about support 2: %s" S_X "(%s-%s)=%s" S_X "y, y=%s m", sci_n(W, 0), sci_n(B, 0), sci_n(c, 0), sci_n(F, 0), sci_n(r, 0));
        sci_line("Moments about support 1: %s" S_X "(%s-%s)=%s" S_X "y, y=%s m", sci_n(W, 0), sci_n(c, 0), sci_n(A, 0), sci_n(F, 0), sci_n(l, 0));
        bool any = false;
        if(isnan(L) || B + r <= L) { sci_ans_in('x', "Past support 2 by", r); sci_ans_in('x', "that is, from support 1", B + r - A); any = true; }
        if(A - l >= 0) { sci_ans_in('x', "or past support 1 by", l); any = true; }
        if(!any) sci_ans_text("It never tips", "at either end");
        return true;
    }
    if(!load && !sci_has('x')) sci_set('x', 0);
    if(!sci_solve_eqs()) return false;
    if((sci_has('P') && sci_v('P') < 0) || (sci_has('Q') && sci_v('Q') < 0)) sci_check("-: that support must pull down, or the beam tips");
    return true;
}

/* constant acceleration, in a line (arg 0) or turning (arg 1). Two unknowns with a square in them have two answers: both are
   worked out here, the rest is the engine's */
static sci_field_t const suvat_f[] = {
    { 's', "Displacement s", "s", SU_LEN }, { 'u', "Initial velocity u", "u", U_V, .ph = "(other way: -)" }, { 'v', "Final velocity v", "v", U_V, .ph = "(other way: -)" },
    { 'a', "Acceleration a", "a", U_a, .ph = "(slowing down: -)" }, { 't', "Time t", "t", U_T, SF_GE0 }, { 'm', "Mass", "m", SU_KG, SF_POS }, { 'F', "Resultant force", "F", U_F },
    { 'D', "or: driving force", "driving", U_F, SF_GE0 | SF_IN }, { 'k', "and braking force, drag", "braking", U_F, SF_GE0 | SF_IN }, { 'b', "Average speed", "average", U_V, SF_STEP },
};
static sci_field_t const spin_f[] = {
    { 's', "Angle turned", th_, U_RAD }, { 'u', "Angular speed at start", om_ s1_, U_OM }, { 'v', "Angular speed at end", om_ s2_, U_OM, .ph = "(other way: -)" },
    { 'a', "Angular acceleration", al_, U_AL, .ph = "(slowing down: -)" }, { 't', "Time", "t", U_T, SF_GE0 }, { 'm', "Moment of inertia", "I", U_I, SF_POS }, { 'F', "Resultant torque", "T", U_NM },
    { 'D', "or: driving torque", "driving", U_NM, SF_GE0 | SF_IN }, { 'k', "and friction torque", "friction", U_NM, SF_GE0 | SF_IN }, { 'b', "Average angular speed", "average", U_OM, SF_STEP },
};
static char const *const suvat_e[] = { "F=m*a", "v=u+a*t", "s=(u+v)*t/2", "s=u*t+a*t^2/2", "v^2=u^2+2*a*s", "b=s/t", 0 };
static bool suvat1(void)
{
    char const *S = sci_arg ? th_ : "s", *U = sci_arg ? om_ s1_ : "u", *V = sci_arg ? om_ s2_ : "v", *A = sci_arg ? al_ : "a", *w = sci_arg ? "rad s" S_1 : "m s" S_1;
    bool hu = sci_has('u'), hv = sci_has('v'), ha = sci_has('a') || (sci_has('F') && sci_has('m'));
    if(!(sci_has('s') && ha && hu != hv) || sci_has('t')) {
        if(sci_has('u') && sci_has('v') && sci_has('s') && !sci_has('t') && !ha && sci_v('u') == -sci_v('v')) return sci_fail("Not enough values", "It comes back at the same speed: the time is needed");
        return sci_solve_eqs();
    }
    double s = sci_v('s'), a = sci_v('a'), k = hu ? sci_v('u') : sci_v('v');
    sci_conv(hu ? "suamF" : "svamF");
    if(!sci_has('a')) {
        a = sci_v('F') / sci_v('m');
        sci_line("%s=" SFRAC("%s", "%s") "=" SFRAC("%s", "%s") "=%s", A, sci_arg ? "T" : "F", sci_arg ? "I" : "m", sci_n(sci_v('F'), 0), sci_n(sci_v('m'), 0), sci_n(a, 0));
        sci_ans_in('a', NULL, a);
    }
    else if(sci_has('m') && !sci_has('F')) { sci_line("%s", sci_arg ? "T=I" al_ : "F=ma"); sci_ans_in('F', NULL, sci_v('m') * a); }
    char f = hu ? 'v' : 'u';
    char const *X = hu ? V : U, *K = hu ? U : V;
    if(a == 0) {
        if(k == 0 || s / k < 0) return sci_fail("Check the values:", "With no acceleration it never gets there");
        sci_line("%s=0: %s=%s, t=" SFRAC("%s", "%s") "=%s s", A, V, U, S, U, sci_n(s / k, 0));
        sci_ans_in(f, NULL, k);
        sci_ans_in('t', NULL, s / k);
        return true;
    }
    double q = k * k + (hu ? 2 : -2) * a * s;
    if(fabs(q) < 1e-12 * k * k) q = 0;
    sci_line("%s\4" "2\2=%s\4" "2\2%s2%s%s=%s", X, K, hu ? "+" : "-", A, S, sci_n(q, 0));
    if(q < 0) return sci_fail("It never gets there", "The square of the speed would be negative");
    double r[2] = { -sqrt(q), sqrt(q) }, T[2], X_[2];
    int n = 0;
    for(int i = 0; i < 2; i++) {
        double t = (hu ? r[i] - k : k - r[i]) / a;
        if(t < -1e-12 || (i && r[1] == r[0]) || (t < 1e-12 && s == 0)) continue;
        int j = n++;
        if(j && T[0] > t) { T[1] = T[0]; X_[1] = X_[0]; j = 0; }
        T[j] = t < 0 ? 0 : t; X_[j] = r[i];
    }
    if(!n) return sci_fail("It never gets there", "The time would be negative: check the signs");
    sci_line("%s=\xe5\xbe" "\3%s\2=\xe5\xbe%s %s", X, sci_n(q, 0), sci_n(sqrt(q), 0), w);
    for(int i = 0; i < n; i++) sci_line("%s=%s: t=" SFRAC("%s-%s", "%s") "=%s s", X, sci_n(X_[i], 0), V, U, A, sci_n(T[i], 0));
    if(n == 1) { sci_ans_in(f, NULL, X_[0]); sci_ans_in('t', NULL, T[0]); return true; }
    sci_line(hu ? "It is there twice: on the way out and on the way back" : "Two starts fit: choose the one the question means");
    sci_ans_in('t', hu ? "1st time" : "Time, 1st answer", T[0]);
    sci_ans_in(f, hu ? "1st time: v" : "with u", X_[0]);
    sci_ans_in('t', hu ? "2nd time" : "Time, 2nd answer", T[1]);
    sci_ans_in(f, hu ? "2nd time: v" : "with u ", X_[1]);
    return true;
}

static bool suvat(void)
{
    if(sci_has('D') || sci_has('k')) {      /* what slows it is typed as printed, without a sign */
        if(sci_has('F')) return sci_fail("Check the forces:", sci_arg ? "Fill in the resultant torque, or the driving one and friction" : "Fill in the resultant force, or the driving and braking ones");
        double d = sci_has('D') ? sci_v('D') : 0, k = sci_has('k') ? sci_v('k') : 0;
        sci_conv("Dk");
        sci_line("%s: %s=%s-%s=%s %s", sci_arg ? "Resultant torque" : "Resultant force", sci_arg ? "T" : "F", sci_n(d, 0), sci_n(k, 0), sci_n(d - k, 0), sci_arg ? "N m" : "N");
        sci_set('F', d - k);
    }
    else if(sci_has('F') && sci_v('F') > 0 && sci_has('u') && sci_v('u') > 0 && !sci_has('v')) sci_check("It speeds up. What slows it is -, or goes in the %s row", sci_arg ? "friction" : "braking");
    double u = sci_v('u'), v = sci_v('v'), t = sci_v('t');
    if(sci_has('u') && sci_has('v') && sci_has('t') && !sci_has('a') && !sci_has('F') && !sci_has('s') && t > 0) {
        /* two speeds and a time say nothing of the way between them: what they give is an average */
        char const *U = sci_arg ? om_ s1_ : "u", *V = sci_arg ? om_ s2_ : "v", *A = sci_arg ? al_ : "a", *S = sci_arg ? th_ : "s";
        double a = (v - u) / t;
        sci_conv("uvtm");
        sci_line("%s=" SFRAC("%s-%s", "t") "=" SFRAC("%s-%s", "%s") "=%s", A, V, U, sci_n(v, 0), sci_n(u, 0), sci_n(t, 0), sci_n(a, 0));
        sci_ans_in('a', "Average acceleration", a);
        if(sci_has('m')) {
            sci_line("%s=%s" S_X "%s=%s", sci_arg ? "T=I" al_ : "F=ma", sci_n(sci_v('m'), 0), sci_n(a, 0), sci_n(sci_v('m') * a, 0));
            sci_ans_in('F', sci_arg ? "Average torque" : "Average force", sci_v('m') * a);
        }
        sci_line("%s=" SFRAC("(%s+%s)t", "2") "=%s", S, U, V, sci_n((u + v) * t / 2, 0));
        sci_ans_in('s', NULL, (u + v) * t / 2);
        sci_check("Right at every moment only if the speed changes steadily");
        sci_check("A curved graph, at one time: draw a tangent, use Gradient of a Graph");
        return true;
    }
    if(!suvat1()) return false;
    if(!sci_has('b') || sci_has('a')) sci_check("Only if the acceleration is constant: a straight speed-time line, not a curve");
    return true;
}

static sci_field_t const proj_f[] = {
    { 'X', "Launched", NULL, NULL, SF_ASK, .opts = "(choose)|horizontally|at an angle (up)" },
    { 'U', "Launch speed", "u", U_V, SF_POS }, { 'A', "Angle above horizontal", th_, U_DEG, SF_POS, .when = 'X', .on = 4 },
    { 'h', "Height it falls", "h", SU_LEN, SF_POS, .when = 'X', .on = 2 }, { 'k', "Launch above landing", "h", SU_LEN, SF_SOFT, .def = 0, .ph = "(empty: 0, level)", .when = 'X', .on = 4, .say = "Lands level with the launch" },
    { 't', "Time till it lands", "t", U_T, SF_POS }, { 'R', "Range (horizontal)", "R", SU_LEN, SF_POS },
    { 'T', "Time to the top", "t(top)", U_T, SF_POS, .when = 'X', .on = 4 }, { 'H', "Greatest height", "H", SU_LEN, SF_POS, .ph = "(above the launch)", .when = 'X', .on = 4 },
    { 'D', "Along, to the top", "x(top)", SU_LEN, SF_POS, .when = 'X', .on = 4 }, { 'S', "Launch to top, straight", "s(top)", SU_LEN, SF_POS, .when = 'X', .on = 4 },
    { 'e', "Time to some point", "t(point)", U_T, SF_POS, .when = 'X', .on = 4 }, { 'Y', "Its height", "y(point)", SU_LEN, 0, .ph = "(above the launch)", .when = 'X', .on = 4 }, { 'Z', "Its distance along", "x(point)", SU_LEN, SF_POS, .when = 'X', .on = 4 },
    { 'v', "Speed when it lands", "v", U_V, SF_POS }, { 'B', "Angle below horizontal", al_, U_DEG, SF_POS },
    { 'x', "Horizontal velocity", "ux", U_V, SF_POS | SF_STEP, .when = 'X', .on = 4 }, { 'y', "Vertical at launch", "uy", U_V, SF_POS | SF_STEP, .when = 'X', .on = 4 },
    { 'w', "Vertical when it lands", "vy", U_V, SF_POS | SF_STEP }, { 'g', "g (or acceleration)", "g", U_a, GIVEN | SF_3, .def = 9.81, .say = "Acceleration used: %s m s" S_2 },
};
static char const *const proj_e[] = {
    "X1:h=g*t^2/2", "X1:R=U*t", "X1:w=g*t", "X1:v=sqrt(U^2+w^2)", "X1:w=U*tan(B)",
    "X2:x=U*cos(A)", "X2:y=U*sin(A)", "X2:y=g*T", "X2:H=y^2/(2*g)", "X2:D=x*T", "X2:S=sqrt(D^2+H^2)", "X2:Z=x*e", "X2:Y=y*e-g*e^2/2", "X2:R=x*t", "X2:U=sqrt(x^2+y^2)", "X2:y=x*tan(A)", "X2:y*t=g*t^2/2-k", "X2:t=(y+sqrt(y^2+2*g*k))/g",
    "X2:t=sqrt(2*(k+R*tan(A))/g)", "X2:w=sqrt(y^2+2*g*k)", "X2:v=sqrt(x^2+w^2)", "X2:w=x*tan(B)", 0 };
static bool projectile(void)
{
    if(sci_has('A') && sci_v('A') >= 90) return sci_fail("Check the angle:", "It must be less than 90" DG ". Straight up: use Constant Acceleration");
    if(sci_opt('X') == 2 && sci_has('U') && sci_has('R') && !sci_has('A') && !sci_has('t') && !sci_has('H') && !sci_has('T') && !sci_has('x') && !sci_has('y')) {     /* the angle for a range: two of them */
        double U = sci_v('U'), R = sci_v('R'), h = sci_has('k') ? sci_v('k') : 0, g = sci_v('g');
        if(!sci_has('g')) return sci_fail("Not enough values", "Fill in g");
        double q = g * R * R / (2 * U * U), d = sci_z(R * R - 4 * q * (q - h), R * R);
        sci_conv("URk");
        sci_line("R tan " th_ "-" SFRAC("gR\4" "2\2", "2u\4" "2\2") "(1+tan\4" "2\2" th_ ")+h=0");
        if(d < 0) return sci_fail("It can't reach that far", "At any angle it lands sooner at this speed");
        double a = atan((R - sqrt(d)) / (2 * q)) / RAD, b = atan((R + sqrt(d)) / (2 * q)) / RAD;
        sci_line("tan " th_ "=%s or %s", sci_n(tan(a * RAD), 0), sci_n(tan(b * RAD), 0));
        if(b - a < 1e-6 || a <= 0) { sci_ans_in('A', NULL, b); return true; }
        sci_line("Two angles have the same range: the lower one gets there sooner");
        sci_ans_in('A', "Angle (low)", a);
        sci_ans_in('A', "or angle (high)", b);
        return true;
    }
    bool at = sci_opt('X') == 2 && sci_has('Y') && !sci_has('e') && !sci_has('Z');
    if(!sci_solve_eqs()) return false;
    if(sci_opt('X') == 2 && sci_has('x')) sci_line("Slowest at the top: no vertical velocity, only %s m s" S_1 " along", sci_n(sci_v('x'), 3));
    if(at) {                                /* at that height on the way up and on the way down */
        double Y = sci_v('Y'), y = sci_v('y'), g = sci_v('g'), d = sci_z(y * y - 2 * g * Y, y * y);
        if(isnan(d)) return sci_fail("Not enough values", "Fill in the launch speed and the angle");
        if(d < 0) return sci_fail("It never gets there", "That is above the greatest height");
        double r = sqrt(d), T[2] = { (y - r) / g, (y + r) / g };
        sci_line("At that height: %s=%st-%st\4" "2\2, t=" SFRAC("%s\xe5\xbe%s", "%s"), sci_n(Y, 0), sci_n(y, 3), sci_n(g / 2, 3), sci_n(y, 3), sci_n(r, 3), sci_n(g, 0));
        for(int i = T[0] > 0 ? 0 : 1; i < 2; i++) {
            sci_ans_in('e', i ? "There, coming down" : "There, going up", T[i]);
            if(sci_has('x')) sci_ans_in('Z', i ? "Along, coming down" : "Along, going up", sci_v('x') * T[i]);
        }
    }
    return true;
}

static sci_field_t const newt_f[] = {
    { 'X', "It moves", NULL, NULL, SF_ASK, .opts = "(choose)|on the level|up (a up)|down (a down)|up a slope|down a slope" },
    { 'D', "The pull acts", NULL, NULL, 0, .opts = "(choose)|the way it moves|against it, holding back", .when = 'X', .on = 40 }, { 'T', "Pull, thrust or lift", "T", U_F, 0 }, { 'R', "Friction and drag", "R", U_F, SF_SOFT | SF_GE0, .def = 0, .ph = "(empty: 0)", .say = "No friction or drag taken" },
    { 'm', "Mass", "m", SU_KG, SF_POS }, { 'a', "Acceleration", "a", U_a, 0, .ph = "(steady speed: 0)" }, { 'A', "Slope's angle", th_, U_DEG, SF_GE0, .when = 'X', .on = 48 }, C_g,
};
static char const *const newt_e[] = { "X1:T-R=m*a", "X2:T-R=m*(g+a)", "X3:D1:T-R=m*(a-g)", "X3:D2:T+R=m*(g-a)", "X3:D0:R=m*(g-a)", "X4:T-R=m*(a+g*sin(A))", "X5:D1:T-R=m*(a-g*sin(A))", "X5:D2:T+R=m*(g*sin(A)-a)", "X5:D0:R=m*(g*sin(A)-a)", 0 };
static bool newton(void)
{
    int x = sci_opt('X');
    bool down = x == 3 || x == 5;
    if(down && !sci_opt('D') && sci_v('T') != 0) return sci_fail("Fill in:", "The pull acts");
    if(!down) sci_check("The pull acts the way it moves");
    return sci_solve_eqs();
}


static sci_field_t const coll_f[] = {
    { 'X', "After it they", NULL, NULL, 0, .opts = "separate|move together" },
    { 'm', "Mass 1", "m" s1_, SU_KG, SF_POS }, { 'u', "Velocity 1 before", "u" s1_, U_V, 0, .ph = "(at rest: 0)" }, { 'M', "Mass 2", "m" s2_, SU_KG, SF_POS }, { 'U', "Velocity 2 before", "u" s2_, U_V, 0, .ph = "(opposite way: -)" },
    { 'v', "Velocity 1 after", "v" s1_, U_V, 0, .when = 'X', .on = 1 }, { 'V', "Velocity 2 after", "v" s2_, U_V, 0, .when = 'X', .on = 1 },
    { 'w', "Velocity after", "v", U_V, 0, .when = 'X', .on = 2 },
    { 'K', "Kinetic energy before", "Ek before", U_J, SF_GE0 }, { 'L', "Kinetic energy after", "Ek after", U_J, SF_GE0 }, { 'D', "Kinetic energy lost", "lost", U_J, 0 }, { 'q', "Percentage lost", "% lost", U_PC },
};
static char const *const coll_e[] = { "X0:m*u+M*U=m*v+M*V", "X0:m*(u-v)=M*(V-U)", "X1:m*u+M*U=(m+M)*w", "X1:m*(u-w)=M*(w-U)",
    "K=m*u^2/2+M*U^2/2", "X0:L=m*v^2/2+M*V^2/2", "X1:L=(m+M)*w^2/2", "D=K-L", "q=100*D/K", 0 };
static bool collision(void)
{
    if(!sci_opt('X') && sci_has('m') && sci_has('M') && sci_has('u') && sci_has('U') && !sci_has('v') && !sci_has('V') && sci_v('u') == 0 && sci_v('U') == 0) {
        double m = sci_v('m'), M = sci_v('M');          /* from rest: the share of the energy needs no speeds */
        sci_conv("mM");
        sci_line("From rest: equal and opposite momentum p");
        sci_line("Ek=" SFRAC("p\4" "2\2", "2m") ": the lighter one has more");
        sci_line("Share of 1=" SFRAC("m" s2_, "m" s1_ "+m" s2_) "=" SFRAC("%s", "%s") "=%s %%", sci_n(M, 0), sci_n(m + M, 0), sci_n(100 * M / (m + M), 3));
        sci_ans("Energy that 1 has", 100 * M / (m + M), "%", 0);
        sci_ans("Energy that 2 has", 100 * m / (m + M), "%", 0);
        return true;
    }
    if(sci_has('K') || sci_has('L') || sci_has('D') || sci_has('q')) return sci_fail("Kinetic energies", "are answers only: clear them ([DEL])");
    if(!sci_solve_eqs()) return false;
    if(sci_has('D')) {
        double d = sci_v('D'), k = sci_v('K');
        sci_line(fabs(d) < 1e-6 * k ? "No kinetic energy is lost: elastic" : d > 0 ? "Kinetic energy is lost: inelastic" : "Kinetic energy is gained: an explosion (or check the values)");
    }
    return true;
}

static sci_field_t const imp_f[] = {
    { 'X', "Speeds", NULL, NULL, 0, .opts = "as given|from the heights" },
    { 'm', "Mass", "m", SU_KG, SF_POS }, { 'H', "Dropped from", "h" s1_, SU_LEN, SF_GE0, .when = 'X', .on = 2 }, { 'I', "Bounces to", "h" s2_, SU_LEN, SF_GE0, .when = 'X', .on = 2 },
    { 'u', "Velocity before", "u", U_V }, { 'v', "Velocity after", "v", U_V, 0, .ph = "(bounces back: -)" },
    { 'p', "Change of momentum", D_ "p", U_NS }, { 't', "Time of contact", D_ "t", U_T, SF_POS }, { 'F', "Average force", "F", U_F }, C_g,
};
static char const *const imp_e[] = { "X1:u=-sqrt(2*g*H)", "X1:v=sqrt(2*g*I)", "p=m*(v-u)", "p=F*t", 0 };

static bool impulse(void)
{
    if(!sci_solve_eqs()) return false;
    if(!sci_opt('X') && sci_v('u') * sci_v('v') > 0) sci_check("It goes on the same way. If it bounces back, v is -");
    if(sci_has('F')) sci_check("The average force: the greatest one is more");
    return true;
}

static sci_field_t const ke_f[] = {
    { 'm', "Mass", "m", U_MK, SF_POS }, { 'v', "Speed", "v", U_V, SF_GE0 }, { 'K', "Kinetic energy", "Ek", U_J, SF_GE0 }, { 'p', "Momentum", "p", U_P, SF_GE0 },
    { 'A', "Angle to a line", th_, U_DEG, SF_GE0, .ph = "(for a component)" }, { 'q', "Momentum along it", "p(along)", U_P },
};
static char const *const ke_e[] = { "K=m*v^2/2", "p=m*v", "p=sqrt(2*m*K)", "q=p*cos(A)", 0 };

static bool moving(void) { return sci_solve_eqs() && !too_fast('v'); }

static sci_field_t const cons_f[] = {
    { 'm', "Mass", "m", SU_KG, SF_POS, .ph = "(or empty, no work)" }, { 'h', "Height it goes down", "h", SU_LEN, 0, .ph = "(goes up: -)" }, { 'u', "Speed at start", "u", U_V, SF_GE0 }, { 'v', "Speed at end", "v", U_V, SF_GE0 },
    { 'W', "Work against friction", "W", U_J, SF_SOFT | SF_GE0, .def = 0, .ph = "(empty: 0)", .say = "No friction taken" }, { 'E', "Potential energy lost", D_ "Ep", U_J }, C_g,
};
/* with no friction the mass cancels: the second line needs none */
static char const *const cons_e[] = { "E=m*g*h", "v^2=u^2+2*g*h-2*W/m", 0 };
static bool conserve(void)
{
    if(sci_has('m') || sci_has('W') || sci_has('E')) return sci_solve_eqs();
    int n = sci_has('h') + sci_has('u') + sci_has('v');
    if(n < 2) return sci_fail("Not enough values", "Fill in two of the height and the speeds");
    if(n == 3) return sci_fail("Not enough values", "Fill in the mass to find the work");
    double g = sci_v('g'), h = sci_v('h'), u = sci_v('u'), v = sci_v('v');
    if(!sci_has('g')) return sci_fail("Not enough values", "Fill in g");
    sci_conv("huv");
    sci_check("No friction taken");
    sci_line( SFRAC("1", "2") "mv\4" "2\2=" SFRAC("1", "2") "mu\4" "2\2+mgh; the mass cancels");
    if(!sci_has('h')) { sci_line("h=" SFRAC("v\4" "2\2-u\4" "2\2", "2g") "=%s m", sci_n((v * v - u * u) / 2 / g, 0)); sci_ans_in('h', NULL, (v * v - u * u) / 2 / g); return true; }
    char f = sci_has('u') ? 'v' : 'u';
    double q = f == 'v' ? u * u + 2 * g * h : v * v - 2 * g * h;
    sci_line(f == 'v' ? "v\4" "2\2=u\4" "2\2+2gh=%s" : "u\4" "2\2=v\4" "2\2-2gh=%s", sci_n(q, 0));
    q = sci_z(q, v * v);
    if(q < 0) return sci_fail("It doesn't get there", "It has too little energy for that height");
    sci_line("%c=%s m s" S_1, f, sci_n(sqrt(q), 0));
    sci_ans_in(f, NULL, sqrt(q));
    return true;
}

static sci_field_t const work_f[] = {
    { 'M', "Mass lifted", "m", SU_KG, SF_POS | SF_IN }, { 'F', "Force", "F", U_F, SF_POS }, { 'A', "Angle to the motion", th_, U_DEG, SF_DEF | SF_EXACT | SF_GE0, .def = 0, .hi = 90, .say = "The force at %s" DG " to the motion" }, { 's', "Distance moved", "s", SU_LEN, SF_POS },
    { 'W', "Work, useful energy", "W", U_J, SF_POS }, { 't', "Time", "t", U_T, SF_POS }, { 'v', "Speed", "v", U_V, SF_POS }, { 'P', "Useful power", "P", U_W, SF_POS },
    { 'e', "Efficiency", "efficiency", U_PC, SF_PCT }, { 'Q', "Power put in", "P(in)", U_W, SF_POS }, { 'E', "Energy put in", "E(in)", U_J, SF_POS },
    { 'V', "Motor's voltage", "V", U_VT, SF_POS | SF_IN }, { 'I', "Motor's current", "I", U_A, SF_POS }, C_g,
};
static char const *const work_e[] = { "F=M*g", "Q=V*I", "W=F*s*cos(A)", "P=W/t", "v=s/t", "P=F*v*cos(A)", "e=100*P/Q", "e=100*W/E", "Q=E/t", 0 };

//--- Materials (3.4.2) -----------------------------------------------------------------------------------

static sci_field_t const dens_f[] = {
    { 'X', "Shape", NULL, NULL, 0, .opts = "any: volume given|cylinder, wire|sphere|cuboid|tube (hollow)" },
    { 'd', "Diameter", "d", SU_LEN, SF_POS, .when = 'X', .on = 22 }, { 'i', "Diameter inside", "di", SU_LEN, SF_POS, .when = 'X', .on = 16 }, { 'l', "Length", "l", SU_LEN, SF_POS, .when = 'X', .on = 26 },
    { 'w', "Width", "w", SU_LEN, SF_POS, .when = 'X', .on = 8 }, { 'b', "Thickness", "t", SU_LEN, SF_POS, .when = 'X', .on = 8 },
    { 'V', "Volume", "V", U_VO, SF_POS }, { 'm', "Mass", "m", SU_KG, SF_POS }, { 'W', "Weight", "W", U_F, SF_POS | SF_IN }, { 'D', "Density", rh_, U_D, SF_POS, .lo = 0.01f, .hi = 3e4f },
    { 'u', "Mass per unit length", mu_, U_MU, SF_POS, .when = 'X', .on = 2 }, C_g,
};
static char const *const dens_e[] = { "W=m*g", "X1:V=pi*d^2*l/4", "X2:V=pi*d^3/6", "X3:V=l*w*b", "D=m/V", "X1:u=m/l", "X1:u=D*pi*d^2/4", "X4:V=pi*(d^2-i^2)*l/4", 0 };

static sci_field_t const pres_f[] = {
    { 'X', "Pressure of", NULL, NULL, 0, .opts = "a force on an area|a depth of liquid" }, { 'p', "Pressure", "p", U_GP, SF_POS },
    { 'F', "Force", "F", U_F, SF_POS }, { 'A', "Area", "A", U_AR, SF_POS }, { 'D', "Density of liquid", rh_, U_D, SF_POS, .when = 'X', .on = 2, .lo = 100, .hi = 3e4f }, { 'h', "Depth", "h", SU_LEN, SF_POS, .when = 'X', .on = 2 },
    { 'g', "g", "g", U_g, GIVEN | SF_3, .def = 9.81, .when = 'X', .on = 2, SAY_g },
};
static char const *const pres_e[] = { "p=F/A", "X1:p=h*D*g", 0 };

static sci_field_t const hook_f[] = {
    { 'X', "Springs", NULL, NULL, 0, .opts = "one|equal, in series|equal, in parallel" }, { 'n', "How many springs", "n", NULL, COUNT, .def = 2, .ph = "(empty: 2)", .say = "Springs taken: 2", .when = 'X', .on = 6 }, { 'j', "Stiffness of each", "k(each)", U_KM, SF_POS, .when = 'X', .on = 6 },
    { 'M', "Mass hung on it", "m", SU_KG, SF_POS | SF_IN }, { 'F', "Force (load)", "F", U_F, SF_POS }, { 'a', "Length at first", "L" s1_, SU_LEN, SF_POS | SF_IN }, { 'b', "Length stretched", "L" s2_, SU_LEN, SF_POS | SF_IN },
    { 'x', "Extension", D_ "L", SU_LEN, SF_POS, .hi = 50 }, { 'k', "Stiffness k", "k", U_KM, SF_POS, .lo = 0.01f, .hi = 1e9f }, { 'E', "Energy stored", "E", U_J, SF_POS }, C_g,
};
static char const *const hook_e[] = { "X1:k=j/n", "X2:k=n*j", "F=M*g", "x=b-a", "F=k*x", "E=F*x/2", "E=k*x^2/2", 0 };

static bool springs(void)
{
    if(!sci_solve_eqs()) return false;
    if(!sci_opt('X') && (sci_has('F') || sci_has('M'))) sci_check("One spring takes the whole load");
    return true;
}

static sci_field_t const young_f[] = {
    { 'd', "Diameter of wire", "d", SU_LEN, SF_POS, 2, .lo = 1e-6f, .hi = 0.5f }, { 'A', "Cross-section area", "A", U_AR, SF_POS, .lo = 1e-13f, .hi = 1 }, { 'M', "Mass hung on it", "m", SU_KG, SF_POS | SF_IN }, { 'F', "Force (load)", "load", U_F, SF_POS },
    { 'n', "Wires that share it", "n", NULL, COUNT | SF_CNT, .def = 1, .ph = "(empty: 1)", .say = "One wire takes the whole load" }, { 'T', "Force in each", "F", U_F, SF_POS | SF_STEP },
    { 'L', "Length at first", "L", SU_LEN, SF_POS }, { 'x', "Extension", D_ "L", SU_LEN, SF_POS, 2, .hi = 5 }, { 'k', "Gradient, F against " D_ "L", "F/" D_ "L", U_KM, SF_POS | SF_IN },
    { 'p', "Peg it winds on: diameter", "D", SU_LEN, SF_POS | SF_IN, 2 }, { 'q', "Peg turned by", th_, U_RAD, SF_POS | SF_IN, 1, .say = "The peg's turn gives the extra extension: add any there was before" },
    { 's', "Stress", "stress", U_GP, SF_POS, .lo = 1, .hi = 2e11f }, { 'B', "Breaking stress", "breaking", U_GP, SF_POS | SF_IN, 2 }, { 'f', "Safety factor", "safety factor", NULL, SF_POS | SF_EXACT | SF_IN | SF_ASK, .ph = "(2: half of it)" },
    { 'e', "Strain", "strain", NULL, SF_POS, .hi = 10 }, { 'E', "Young modulus", "E", U_GP, SF_POS, .lo = 1e4f, .hi = 2e12f }, { 'W', "Energy stored", "energy", U_J, SF_POS, .ph = "(in each)" },
    { 'u', "Energy per m" S3, "energy per m" S3, NULL, SF_POS }, C_g,
};
static char const *const young_e[] = { "x=q*p/2", "A=pi*d^2/4", "F=M*g", "T=F/n", "s=B/f", "s=T/A", "e=x/L", "E=s/e", "E=k*L/A", "k=T/x", "W=T*x/2", "u=s*e/2", 0 };

/* two wires of different metal hold a level bar: the same extension, so the stiffer one has more of the load */
static sci_field_t const bar_f[] = {
    { 'E', "Young modulus, wire 1", "E" s1_, U_GP, SF_POS, .lo = 1e4f, .hi = 2e12f }, { 'd', "Diameter, wire 1", "d" s1_, SU_LEN, SF_POS, 2, .lo = 1e-6f, .hi = 0.1f }, { 'G', "Young modulus, wire 2", "E" s2_, U_GP, SF_POS, .lo = 1e4f, .hi = 2e12f }, { 'D', "Diameter, wire 2", "d" s2_, SU_LEN, SF_POS, 2, .lo = 1e-6f, .hi = 0.1f },
    { 'R', "Force 1 / force 2", "F" s1_ "/F" s2_, NULL, SF_POS }, { 'W', "Load on the bar", "W", U_W_, SF_POS, 2 }, { 'B', "The bar itself", "bar", U_W_, SF_SOFT | SF_GE0, 2, .def = 0, .ph = "(empty: 0)", .say = "The bar's own weight is left out" },
    { 'P', "Force in wire 1", "F" s1_, U_F, SF_POS }, { 'Q', "Force in wire 2", "F" s2_, U_F, SF_POS }, { 's', "Between the wires", "s", SU_LEN, SF_POS }, { 'x', "Load from wire 1", "x", SU_LEN, SF_GE0 },
};
static char const *const bar_e[] = { "R=E*d^2/(G*D^2)", "Q=(W+B)/(1+R)", "P=W+B-Q", "Q*s=W*x+B*s/2", 0 };
static bool bar(void)
{
    if(!sci_solve_eqs()) return false;
    sci_check("The bar is level: both wires, equally long, stretch the same");
    return true;
}

//--- Electricity (3.5) -----------------------------------------------------------------------------------

static sci_field_t const cur_f[] = {
    { 'V', "Voltage (pd)", "V", U_VT, SF_POS }, { 'I', "Current", "I", U_A, SF_POS }, { 'R', "Resistance", "R", U_O, SF_POS }, { 'P', "Power", "P", U_W, SF_POS },
    { 't', "Time", "t", U_T, SF_POS }, { 'Q', "Charge", "Q", U_Q, SF_POS }, { 'n', "Electrons (or ions)", "n", NULL, SF_POS },
    { 'z', "Charge of each, in e", "z", NULL, COUNT, .def = 1, .ph = "(electrons: 1)", .say = "Each carries 1 e, as electrons do. Doubly charged ions: 2" }, { 'W', "Energy", "E", U_J, SF_POS }, C_E,
};
static char const *const cur_e[] = { "Q=I*t", "Q=n*z*e", "V=I*R", "P=V*I", "P=I^2*R", "P=V^2/R", "W=P*t", "W=V*Q", 0 };

static sci_field_t const rho_f[] = {
    { 'd', "Diameter of wire itself", "d", SU_LEN, SF_POS, 2, .lo = 1e-6f, .hi = 0.1f }, { 'A', "Cross-section area", "A", U_AR, SF_POS }, { 'L', "Length", "L", SU_LEN, SF_POS },
    { 'N', "Coiled: how many turns", "N", NULL, SF_POS | SF_EXACT, .ph = "(or empty)" }, { 'D', "Coiled: coil's diameter", "D", SU_LEN, SF_POS, 2, .ph = "(or empty)" },
    { 'V', "Voltage across it", "V", U_VT, SF_POS | SF_IN }, { 'I', "Current in it", "I", U_A, SF_POS | SF_IN }, { 'R', "Resistance", "R", U_O, SF_POS },
    { 'm', "Gradient, R against L", "R/L", NULL, SF_POS | SF_IN }, { 'r', "Resistivity", rh_, U_RO, SF_POS, .lo = 1e-9f, .hi = 1e17f },
};
static char const *const rho_e[] = { "A=pi*d^2/4", "L=N*pi*D", "R=V/I", "m=r/A", "r=R*A/L", 0 };
static bool wire_r(void)
{
    if(sci_sf('d') && sci_v('d') > 4e-3 && !sci_has('D')) sci_check("%s mm: is that the wire itself? A coil's or a tube's goes in Coiled", sci_n(sci_v('d') * 1e3, 0));
    return sci_solve_eqs();
}

static sci_grid_t const resi_g = { 8, 1, { "Resistance / " OM_ }, "n" };
static sci_field_t const resi_f[] = {
    { 'X', "They are in", NULL, NULL, 0, .opts = "series|parallel" }, { 'T', "Total resistance", "R", U_O, SF_POS, .ph = "(to find another one)" }, { 'V', "Voltage across all", "V", U_VT, SF_POS, .ph = "(for the currents)" },
};
static bool resistors(void)
{
    double x[8], sum = 0, inv = 0, T;
    char t[200] = "";
    int n = 0, par = sci_opt('X');
    for(int r = 0; r < 8; r++) {
        if(isnan(sci_num(r, 0))) continue;
        x[n] = sci_num(r, 0);
        if(x[n] <= 0) return sci_fail("Resistance", "must be more than 0");
        sum += x[n]; inv += 1 / x[n];
        snprintf(t + strlen(t), sizeof t - strlen(t), par ? "%s" SFRAC("1", "%s") : "%s%s", n ? "+" : "", sci_n(x[n], 0));
        n++;
    }
    if(!n) return sci_fail("Not enough values", "Fill in the resistors");
    if(sci_has('T')) {                      /* one more resistor makes this total */
        T = sci_v('T');
        sci_conv("T");
        double r = par ? 1 / (1 / T - inv) : T - sum;
        if((par && 1 / T - inv <= 0) || r <= 0) return sci_fail("Check the total:", par ? "In parallel it is less than each resistor" : "In series it is more than their sum");
        if(par) sci_line(SFRAC("1", "R") "=" SFRAC("1", "%s") "-(%s), R=%s " OM_, sci_n(T, 0), t, sci_n(r, 0));
        else sci_line("R=%s-(%s)=%s " OM_, sci_n(T, 0), t, sci_n(r, 0));
        sci_ans("The other resistor", r, OM_, 0);
        if(n == 8) return sci_fail("Too many resistors", "Leave a row empty");
        x[n++] = r;
    }
    else {
        if(n < 2) return sci_fail("Not enough values", "Fill in two resistors or more, or the total");
        T = par ? 1 / inv : sum;
        if(par) sci_line(SFRAC("1", "R") "=%s=%s, R=%s " OM_, t, sci_n(inv, 0), sci_n(T, 0));
        else sci_line("R=%s=%s " OM_, t, sci_n(T, 0));
        sci_table_sf = 2 - par;             /* (not the voltage's) */
        sci_ans_in('T', NULL, T);
        sci_table_sf = 0;
    }
    if(sci_has('V')) {
        double V = sci_v('V');
        sci_conv("V");
        sci_line("I=" SFRAC("V", "R") "=" SFRAC("%s", "%s") "=%s A", sci_n(V, 0), sci_n(T, 0), sci_n(V / T, 0));
        sci_ans("Total current", V / T, "A", 0);
        for(int i = 0; i < n; i++) {
            if(par) sci_line("%s " OM_ ": I=" SFRAC("%s", "%s") "=%s A", sci_n(x[i], 0), sci_n(V, 0), sci_n(x[i], 0), sci_n(V / x[i], 0));
            else sci_line("%s " OM_ ": V=IR=%s V", sci_n(x[i], 0), sci_n(V / T * x[i], 0));
        }
    }
    return true;
}

static sci_field_t const div_f[] = {
    { 'V', "Supply voltage", "V", U_VT, SF_POS }, { 'Q', "Other resistor R" s1_, "R" s1_, U_O, SF_POS }, { 'R', "Output across R" s2_, "R" s2_, U_O, SF_POS },
    { 'r', "Internal resistance", "r", U_O, SF_SOFT | SF_GE0, .def = 0, .ph = "(empty: 0)", .say = "The supply taken without internal resistance" },
    { 'O', "Output voltage", "Vout", U_VT, SF_POS }, { 'I', "Current", "I", U_A, SF_POS },
    { 'S', "R" s2_ " changes to", "R" s2_ "'", U_O, SF_POS | SF_IN, .ph = "(or empty)" }, { 'P', "Output then", "Vout'", U_VT, SF_POS }, { 'D', "Change of output", D_ "Vout", U_VT }, { 'p', "that, % of the supply", "% of the supply", SU_PC },
};
static char const *const div_e[] = { "I=V/(Q+R+r)", "O=I*R", "R=(Q+r)*O/(V-O)", "P=V*S/(Q+S+r)", "D=P-O", "p=100*D/V", 0 };
static bool divider(void)
{
    if(sci_has('O') && sci_has('V') && sci_v('O') >= sci_v('V')) return sci_fail("Check the values:", "The output is less than the supply");
    return sci_solve_eqs();
}

static sci_field_t const emf_f[] = {
    { 'X', "Cells", NULL, NULL, 0, .opts = "one, or the battery|equal, in series|equal, in parallel" }, { 'n', "How many cells", "n", NULL, COUNT, .def = 2, .ph = "(empty: 2)", .say = "Cells taken: 2", .when = 'X', .on = 6 },
    { 'c', "Emf of each", ep_ "(each)", U_VT, SF_POS, .when = 'X', .on = 6 }, { 's', "Resistance in each", "r(each)", U_O, SF_POS, .when = 'X', .on = 6 },
    { 'E', "Emf", ep_, U_VT, SF_POS }, { 'r', "Internal resistance", "r", U_O, SF_GE0 }, { 'I', "Current", "I", U_A, SF_POS }, { 'V', "Terminal pd", "V", U_VT, SF_POS },
    { 'u', "Lost volts", "v", U_VT, SF_GE0 }, { 'R', "External resistance", "R", U_O, SF_POS }, { 'P', "Power in R", "P", U_W, SF_POS },
};
static char const *const emf_e[] = { "X1:E=n*c", "X2:E=c", "X1:r=n*s", "X2:r=s/n", "I=P/V", "V=I*R", "E=V+u", "u=I*r", "I=E/(R+r)", 0 };
static bool emf(void)
{
    if(sci_has('E') && sci_has('V') && sci_v('V') > sci_v('E')) return sci_fail("Check the values:", "The terminal pd can't be more than the emf");
    if(!sci_solve_eqs()) return false;
    if(!sci_opt('X')) sci_check("One battery (more: change Cells)");
    return true;
}

static sci_field_t const emf2_f[] = {
    { 'V', "Terminal pd, 1st", "V" s1_, U_VT, SF_GE0 }, { 'I', "Current, 1st", "I" s1_, U_A, SF_GE0 }, { 'R', "External R, 1st", "R" s1_, U_O, SF_POS | SF_IN },
    { 'W', "Terminal pd, 2nd", "V" s2_, U_VT, SF_GE0 }, { 'J', "Current, 2nd", "I" s2_, U_A, SF_GE0 }, { 'S', "External R, 2nd", "R" s2_, U_O, SF_POS | SF_IN },
    { 'r', "Internal resistance", "r", U_O, SF_GE0 }, { 'E', "Emf", ep_, U_VT, SF_POS },
};
static char const *const emf2_e[] = { "V=I*R", "W=J*S", "r=(V-W)/(J-I)", "r=(I*R-J*S)/(J-I)", "E=V+I*r", 0 };

static sci_field_t const serr_f[] = {
    { 'S', "Supply voltage", "Vs", U_VT, SF_POS }, { 'V', "LED or Zener voltage", "V", U_VT, SF_POS }, { 'I', "Current", "I", U_A, SF_POS, 1, .hi = 5 }, { 'U', "Voltage across R", "V(R)", U_VT, SF_POS | SF_STEP },
    { 'R', "Series resistor R", "R", U_O, SF_POS }, { 'P', "Power in R", "P", U_W, SF_POS },
    { 'r', "Resistance there already", "r", U_O, SF_GE0, .ph = "(inside the cell...)" },
};
static char const *const serr_e[] = { "U=S-V-I*r", "I=(S-V)/(R+r)", "?r:U=S-V", "R=U/I", "P=U*I", "P=U^2/R", 0 };

static bool led(void)
{
    if(!sci_has('r')) sci_check("!No other resistance taken: none inside the cell");
    return sci_solve_eqs();
}

static sci_field_t const therm_f[] = {
    { 'V', "Voltage across it", "V", U_VT, SF_POS | SF_IN }, { 'I', "Current in it", "I", U_A, SF_POS | SF_IN },
    { 'R', "Resistance at T", "R", U_O, SF_POS }, { 'T', "Temperature T", "T", SU_TEMP, SF_POS, .lo = 100, .hi = 1500 }, { 'S', "Resistance at T" s0_, "R" s0_, U_O, SF_POS }, { 'U', "Temperature T" s0_, "T" s0_, SU_TEMP, SF_POS, .lo = 100, .hi = 1500 },
    { 'B', "Constant B", "B", SU_TEMPK, SF_POS },
};
static char const *const therm_e[] = { "R=V/I", "R=S*exp(B*(1/T-1/U))", 0 };

//--- Circular motion and SHM (3.6.1) -------------------------------------------------------------------

static sci_field_t const circ_f[] = {
    { 'r', "Radius", "r", SU_LEN, SF_POS }, { 'v', "Speed round the circle", "v", U_V, SF_POS }, { 'w', "Angular speed", om_, U_OM, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'T', "Time for one circle", "T", U_T, SF_POS },
    { 'a', "Acceleration", "a", U_a, SF_POS }, { 'm', "Mass", "m", SU_KG, SF_POS }, { 'F', "Centripetal force", "F", U_F, SF_POS }, { 'q', "Angle turned", th_, U_RAD, SF_POS }, { 't', "in time", "t", U_T, SF_POS },
};
static char const *const circ_e[] = { "f=1/T", "w=2*pi*f", "w=q/t", "v=w*r", "F=m*a", "a=v^2/r", "a=w^2*r", 0 };

static sci_field_t const bank_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "a banked road|a mass swung on a string|top of a vertical circle|bottom of one, or a dip|over a hill" },
    { 'v', "Speed", "v", U_V, SF_GE0 }, { 'r', "Radius of the circle", "r", SU_LEN, SF_POS }, { 'A', "Angle of the road", th_, U_DEG, SF_POS, .when = 'X', .on = 1 }, { 'B', "Angle to the vertical", th_, U_DEG, SF_POS, .when = 'X', .on = 2 },
    { 'm', "Mass", "m", SU_KG, SF_POS }, { 'N', "Tension or reaction", "N", U_F, SF_GE0 }, C_g,
};
static char const *const bank_e[] = { "X0:v^2/r=g*tan(A)", "X1:v^2/r=g*tan(B)", "X0:N=m*g/cos(A)", "X1:N=m*g/cos(B)", "X2:N=m*(v^2/r-g)", "X3:N=m*(v^2/r+g)", "X4:N=m*(g-v^2/r)", 0 };
static bool banked(void)
{
    int x = sci_opt('X');
    if((sci_has('A') && sci_v('A') >= 90) || (sci_has('B') && sci_v('B') >= 90)) return sci_fail("Check the angle:", "It must be less than 90" DG);
    if(x >= 2 && sci_has('v') && sci_has('r') && sci_has('g')) {
        double a = sci_v('v') * sci_v('v') / sci_v('r'), g = sci_v('g');
        if(x == 2 && a < g * (1 - 1e-9)) return sci_fail("It is too slow", "It falls off the circle before the top");
        if(x == 4 && a > g * (1 + 1e-9)) return sci_fail("It is too fast", "It leaves the ground at the top");
    }
    if((x == 2 || x == 4) && sci_has('N') && sci_v('N') == 0 && !sci_has('m') && sci_has('g') && sci_has('r') != sci_has('v')) {
        sci_conv("vr");
        double g = sci_v('g');
        sci_line("N=0: mg=" SFRAC("mv\4" "2\2", "r") ", the mass cancels");
        if(sci_has('r')) { double v = sqrt(g * sci_v('r')); sci_line("v=\3gr\2=%s m s" S_1, sci_n(v, 0)); sci_ans_in('v', NULL, v); }
        else { double r = sci_v('v') * sci_v('v') / g; sci_line("r=" SFRAC("v\4" "2\2", "g") "=%s m", sci_n(r, 0)); sci_ans_in('r', NULL, r); }
        return true;
    }
    if(!x) sci_check("No friction from the road taken");
    if(x == 2 || x == 4) sci_line("The slowest over the top, or fastest over a hill, has N=0");
    return sci_solve_eqs();
}

static sci_field_t const shm_f[] = {
    { 'A', "Amplitude", "A", SU_LEN, SF_POS }, { 'T', "Period", "T", U_T, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'w', "Angular frequency", om_, U_OM, SF_POS },
    { 'V', "Maximum speed", "v(max)", U_V, SF_POS }, { 'B', "Maximum acceleration", "a(max)", U_a, SF_POS },
    { 't', "Time from the end", "t", U_T, SF_GE0, .ph = "(where x=A)" }, { 'x', "Displacement", "x", SU_LEN }, { 'v', "Speed there", "v", U_V, SF_GE0 }, { 'a', "Acceleration there", "a", U_a },
    { 'm', "Mass", "m", SU_KG, SF_POS }, { 'E', "Total energy", "E", U_J, SF_POS }, { 'K', "Kinetic energy there", "Ek", U_J, SF_GE0 }, { 'P', "Potential energy", "Ep", U_J, SF_GE0 },
};
static char const *const shm_e[] = { "f=1/T", "w=2*pi*f", "V=w*A", "B=w^2*A", "B=w*V", "x=A*cosr(w*t)", "a=-(w^2*x)", "v=w*sqrt(A^2-x^2)", "E=m*V^2/2", "K=m*v^2/2", "P=E-K", 0 };
static bool shm(void)
{
    bool ft = sci_has('t'), fx = sci_has('x') || sci_has('a');
    if(sci_has('A') && sci_has('x') && fabs(sci_v('x')) > sci_v('A') * (1 + 1e-9)) return sci_fail("Displacement", "can't be more than the amplitude");
    if(!sci_solve_eqs()) return false;
    if(!ft && sci_has('t')) sci_line("t is the first time it is there; it is there again each swing");
    if(!ft && !fx && sci_has('x') && sci_v('x') != 0) sci_line("x can be + or -: it has that speed on both sides");
    if(sci_has('t') && sci_has('w')) sci_check("Timed from an end: x=A at t=0");
    return true;
}

static sci_field_t const pend_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "a simple pendulum|a mass on a spring" },
    { 'l', "Length of pendulum", "l", SU_LEN, SF_POS, .when = 'X', .on = 1 }, { 'm', "Mass", "m", SU_KG, SF_POS, .when = 'X', .on = 2 }, { 'k', "Stiffness k", "k", U_KM, SF_POS, .when = 'X', .on = 2 },
    { 'x', "Its extension at rest", D_ "L", SU_LEN, SF_POS, .when = 'X', .on = 2, .hi = 10 }, { 'T', "Period", "T", U_T, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'A', "Amplitude", "A", SU_LEN, SF_POS | SF_IN }, { 'w', "Angular frequency", om_, U_OM, SF_POS | SF_STEP }, { 'v', "Maximum speed", "v(max)", U_V, SF_POS }, { 'a', "Maximum acceleration", "a(max)", U_a, SF_POS },
    { 'n', "Oscillations timed", "n", NULL, SF_POS | SF_EXACT | SF_IN }, { 't', "in time", "t", U_T, SF_POS | SF_IN }, { 'g', "g", "g", U_g, SF_SOFT | SF_POS | SF_EXACT | SF_3, .def = 9.81, .ph = "(Earth: 9.81)", .say = "g taken: 9.81 N kg" S_1 " (Earth)" },
};
static char const *const pend_e[] = { "T=t/n", "f=1/T", "X0:T=2*pi*sqrt(l/g)", "X1:k*x=m*g", "X1:T=2*pi*sqrt(m/k)", "X1:T=2*pi*sqrt(x/g)", "w=2*pi/T", "v=w*A", "a=w^2*A", 0 };

//--- Thermal physics (3.6.2) ----------------------------------------------------------------------------

static sci_field_t const heat_f[] = {
    { 'X', "It", NULL, NULL, 0, .opts = "changes temperature|changes state|does both" },
    { 'm', "Mass", "m", SU_KG, SF_POS }, { 'c', "Specific heat capacity", "c", U_SH, SF_POS, .lo = 50, .hi = 2e4f, .when = 'X', .on = 5 },
    { 'a', "Temperature at start", th_ s1_, U_TC, .when = 'X', .on = 5 }, { 'b', "Temperature at end", th_ s2_, U_TC, .when = 'X', .on = 5 }, { 'D', "or change of it", D_ th_, U_DT, SF_POS | SF_STEP, .when = 'X', .on = 5 },
    { 'L', "Specific latent heat", "l", U_LH, SF_POS, .lo = 1e3f, .hi = 1e8f, .when = 'X', .on = 6 }, { 'Q', "Energy", "Q", U_J, SF_POS },
    { 'V', "Heater's voltage", "V", U_VT, SF_POS | SF_IN }, { 'I', "Heater's current", "I", U_A, SF_POS | SF_IN }, { 'P', "Power", "P", U_W, SF_POS }, { 't', "Time", "t", U_T, SF_POS }, { 'r', "Mass each second", "m/t", U_MR, SF_POS | SF_STEP },
};
static char const *const heat_e[] = { "P=V*I", "Q=P*t", "r=m/t", "D=abs(b-a)", "X0:Q=m*c*D", "X1:Q=m*L", "X2:Q=m*(c*D+L)", "X0:P=r*c*D", "X1:P=r*L", "X2:P=r*(c*D+L)", "?b:b=a+D", "?a:a=b-D", 0 };
static bool heating(void)
{
    bool one = sci_opt('X') != 1 && sci_has('a') != sci_has('b');
    if(!sci_solve_eqs()) return false;
    if(sci_has('P')) sci_check("No heat is lost to the surroundings");
    if(one && sci_has('a') && sci_has('b')) sci_check("It is heated, so " th_ s2_ " is the higher. If it cools: swap");
    return true;
}

static sci_field_t const mixh_f[] = {
    { 'm', "Mass, hotter one", "m" s1_, SU_KG, SF_POS }, { 'c', "Heat capacity, hotter", "c" s1_, U_SH, SF_POS, .lo = 50, .hi = 2e4f }, { 'a', "Temperature, hotter", th_ s1_, U_TC },
    { 'M', "Mass, colder one", "m" s2_, SU_KG, SF_POS }, { 'C', "Heat capacity, colder", "c" s2_, U_SH, SF_POS, .lo = 50, .hi = 2e4f }, { 'b', "Temperature, colder", th_ s2_, U_TC }, { 'T', "Final temperature", th_, U_TC },
};
static char const *const mixh_e[] = { "T=(m*c*a+M*C*b)/(m*c+M*C)", "m*c*(a-T)=M*C*(T-b)", 0 };
static bool mix_heat(void)
{
    if(!sci_solve_eqs()) return false;
    double a = sci_v('a'), b = sci_v('b'), T = sci_v('T');
    if(a < b || T > a + 1e-9 || T < b - 1e-9) return sci_fail("Check the temperatures:", "The final one is between the hotter and the colder one");
    sci_line("Energy lost by the hotter one=energy gained by the colder one");
    return true;
}

static sci_field_t const gas_f[] = {
    { 'p', "Pressure", "p", SU_PRES, SF_POS, .lo = 200, .hi = 1e10f }, { 'V', "Volume", "V", U_VO, SF_POS, .hi = 200 }, { 'T', "Temperature", "T", SU_TEMP, SF_POS }, { 'n', "Moles", "n", SU_MOL, SF_POS },
    { 'N', "Number of molecules", "N", NULL, SF_POS }, { 'm', "Mass of gas", "m", SU_KG, SF_POS }, { 'M', "Molar mass", "M", U_MM, SF_POS, .lo = 9e-4f, .hi = 1 }, { 'D', "Density", rh_, U_D, SF_POS }, { 'P', "Then p changes to", "p" s2_, SU_PRES, SF_POS | SF_IN }, { 'l', "Moles let in or out", D_ "n", SU_MOL, SF_POS }, { 'k', "Mass let in or out", D_ "m", SU_KG, SF_POS },
    { 'R', "Gas constant", "R", NULL, CONST, .def = 8.31 }, { 'A', "Avogadro constant", "NA", NULL, CONST, .def = 6.02e23 },
};
static char const *const gas_e[] = { "n=N/A", "n=m/M", "D=m/V", "p*V=n*R*T", "p*M=D*R*T", "l=abs(P-p)*V/(R*T)", "M=k/l", 0 };

static sci_field_t const gas2_f[] = {
    { 'X', "The same", NULL, NULL, 0, .opts = "mass of gas only|temperature|pressure|volume" },
    { 'p', "Pressure before", "p" s1_, SU_PRES, SF_POS, .when = 'X', .on = 11 }, { 'V', "Volume before", "V" s1_, U_VO, SF_POS, .when = 'X', .on = 7 }, { 'T', "Temperature before", "T" s1_, SU_TEMP, SF_POS, .when = 'X', .on = 13 },
    { 'P', "Pressure after", "p" s2_, SU_PRES, SF_POS, .when = 'X', .on = 11 }, { 'W', "Volume after", "V" s2_, U_VO, SF_POS, .when = 'X', .on = 7 }, { 'U', "Temperature after", "T" s2_, SU_TEMP, SF_POS, .when = 'X', .on = 13 },
    { 'D', "Change of temperature", D_ "T", U_DT, .when = 'X', .on = 13 },
};
static char const *const gas2_e[] = { "X0:p*V/T=P*W/U", "X1:p*V=P*W", "X2:V/T=W/U", "X3:p/T=P/U", "X0:D=U-T", "X2:D=U-T", "X3:D=U-T", 0 };

static sci_field_t const kin_f[] = {
    { 'T', "Temperature", "T", SU_TEMP, SF_POS }, { 'E', "Mean KE of a molecule", "Ek", U_EV, SF_POS }, { 'M', "Molar mass", "M", U_MM, SF_POS, .lo = 9e-4f, .hi = 1 }, { 'm', "Mass of a molecule", "m", U_MK, SF_POS },
    { 'c', "rms speed", "c(rms)", U_V, SF_POS, .lo = 1, .hi = 1e7f }, { 'p', "Pressure", "p", SU_PRES, SF_POS }, { 'D', "Density", rh_, U_D, SF_POS }, { 'V', "Volume", "V", U_VO, SF_POS },
    { 'N', "Number of molecules", "N", NULL, SF_POS }, { 'n', "Moles", "n", SU_MOL, SF_POS }, { 'U', "Internal energy", "U", U_J, SF_POS },
    { 'k', "Boltzmann constant", "k", NULL, CONST, .def = 1.38e-23 }, { 'A', "Avogadro constant", "NA", NULL, CONST, .def = 6.02e23 },
};
static char const *const kin_e[] = { "m=M/A", "n=N/A", "E=3*k*T/2", "E=m*c^2/2", "p=D*c^2/3", "p*V=2*N*E/3", "U=N*E", 0 };

//--- Gravitational and electric fields (3.7.1 to 3.7.3) ---------------------------------------------------

/* the Earth's or the Sun's mass and radius, from the booklet */
static void body(void)
{
    int i = sci_opt('X');
    if(!i) return;
    sci_set('M', i == 1 ? 5.97e24 : 1.99e30);
    sci_line(i == 1 ? "Earth: M=5.97" S_X "10\xe5\xc2\xe5\xc4 kg, radius 6.37" S_X "10\xe5\xc6 m" : "Sun: M=1.99" S_X "10\xe5\xc3\xe5\xc0 kg, radius 6.96" S_X "10\xe5\xc8 m");
    sci_set('R', i == 1 ? 6.37e6 : 6.96e8);
}
static bool with_body(void)
{
    body();
    if(sci_opt('X') && !sci_has('r') && !sci_has('h') && sci_arg == 1) {         /* nothing says how far up: at the surface */
        bool other = false;
        for(char const *p = "gFVEvTw"; *p; p++) other |= sci_has(*p);
        if(!other) {
            double M = sci_v('M'), r = sci_v('R'), g = 6.67e-11 * M / r / r, V = -6.67e-11 * M / r;
            sci_line("At the surface r is its radius; G=6.67" S_X "10\xe5\xcc\xe5\xc1\xe5\xc1");
            sci_line("g=" SFRAC("GM", "r\4" "2\2") "=%s N kg" S_1, sci_n(g, 3));
            sci_line("V=-" SFRAC("GM", "r") "=%s J kg" S_1, sci_n(V, 3));
            sci_line("v=\3" SFRAC("2GM", "r") "\2=%s m s" S_1, sci_n(sqrt(-2 * V), 3));
            sci_ans_in('g', NULL, g);
            sci_ans_in('V', NULL, V);
            sci_ans_in('v', NULL, sqrt(-2 * V));
            if(sci_has('m')) { sci_line("F=mg, Ep=mV"); sci_ans_in('F', NULL, sci_v('m') * g); sci_ans_in('E', NULL, sci_v('m') * V); }
            return true;
        }
    }
    if(sci_arg && sci_has('g') && sci_has('R') && (sci_has('M') || sci_opt('X')) && !sci_has('r') && !sci_has('h')) {
        /* g as well as the mass and radius: the g at the surface, or a height is to be found from it */
        double s = 6.67e-11 * sci_v('M') / pow(sci_v('R'), 2), q = sci_v('g') / s;
        char t[80];
        snprintf(t, sizeof t, "M and R give g=%s at the surface", sci_n(s, 3));
        if(q > 1.02) return sci_fail("The values don't agree", t);
        if(q >= 0.98) { sci_line("%s: it agrees", t); sci_set('r', sci_v('R')); }
        else sci_check("!%s: this is higher up", t);
    }
    if(!sci_solve_eqs()) return false;
    if(!sci_arg && sci_v('h') > 0) sci_doubt('h', 5e4, 1e13);
    if(sci_has('h') && sci_has('r') && sci_v('r') < sci_v('R') * 0.999) return sci_fail("Check the values:", "That is inside the planet: below its surface");
    return true;
}
#define BODY { 'X', "Planet or star", NULL, NULL, 0, .opts = "another|the Earth|the Sun" }, { 'M', "Its mass", "M", U_MS, SF_POS, .when = 'X', .on = 1 }, { 'R', "Its radius", "R", U_AS, SF_POS, .when = 'X', .on = 1, .lo = 5e4f, .hi = 1e13f }, \
    { 'h', "Height above surface", "h", U_AS, SF_GE0, .ph = "(or empty)" }
static sci_field_t const grav_f[] = {
    BODY, { 'r', "Distance from centre", "r", U_AS, SF_POS, .lo = 5e4f, .hi = 1e28f }, { 'g', "Field strength g", "g", U_g, SF_POS }, { 'V', "Potential V", "V", U_VG },
    { 'm', "Mass there", "m", U_MS, SF_POS }, { 'F', "Force on it", "F", U_F, SF_POS }, { 'E', "Its potential energy", "Ep", U_J }, { 'v', "Escape velocity", "v", U_V, SF_POS }, C_G,
};
static char const *const grav_e[] = { "r=R+h", "g=G*M/r^2", "V=-(G*M/r)", "F=m*g", "F=G*M*m/r^2", "E=m*V", "v=sqrt(-(2*V))", 0 };

static sci_field_t const move_f[] = {
    { 'X', "The field is", NULL, NULL, 0, .opts = "gravity, a mass|gravity, V known|electric, a charge|electric, V known|uniform, gravity|uniform, electric" },
    { 'M', "Mass in the middle", "M", U_MS, SF_POS, .when = 'X', .on = 1 }, { 'Q', "Charge in the middle", "Q", U_Q, .when = 'X', .on = 4 },
    { 'r', "Distance at start", "r" s1_, U_AS, SF_POS, .when = 'X', .on = 5 }, { 's', "Distance at end", "r" s2_, U_AS, SF_POS, .when = 'X', .on = 5 },
    { 'b', "Speed at start", "v" s1_, U_V, SF_GE0, .when = 'X', .on = 1, .ph = "(coasting, no engine)" }, { 'e', "Speed at end", "v" s2_, U_V, SF_GE0, .when = 'X', .on = 1 },
    { 'V', "Potential at start", "V" s1_, U_VG, .when = 'X', .on = 3 }, { 'U', "Potential at end", "V" s2_, U_VG, .when = 'X', .on = 3 },
    { 'v', "Potential at start", "V" s1_, U_VT, .when = 'X', .on = 12 }, { 'u', "Potential at end", "V" s2_, U_VT, .when = 'X', .on = 12 },
    { 'a', "Potential, line to line", D_ "V(lines)", U_VG, SF_POS, .when = 'X', .on = 16 }, { 'A', "Potential, line to line", D_ "V(lines)", U_VT, SF_POS, .when = 'X', .on = 32 },
    { 'y', "Those lines apart", "d", SU_LEN, SF_POS, .when = 'X', .on = 48 }, { 'x', "Moved along the field", "x", SU_LEN, 0, .when = 'X', .on = 48, .ph = "(against it: -)" },
    { 'D', "Change of potential", D_ "V", U_VG, .when = 'X', .on = 19 }, { 'd', "Change of potential", D_ "V", U_VT, .when = 'X', .on = 44 },
    { 'm', "Mass moved", "m", U_MS, SF_POS, .when = 'X', .on = 19 }, { 'q', "Charge moved", "q", U_Q, .when = 'X', .on = 44 }, { 'W', "Work done on it", "W", U_J }, C_G, C_Z,
};
static char const *const move_e[] = { "X0:V=-(G*M/r)", "X0:U=-(G*M/s)", "X2:v=Q/(4*pi*z*r)", "X2:u=Q/(4*pi*z*s)", "X0:D=U-V", "X1:D=U-V", "X2:d=u-v", "X3:d=u-v", "X4:D=-(a*x/y)", "X5:d=-(A*x/y)", "X0:W=m*D", "X1:W=m*D", "X4:W=m*D", "X2:W=q*d", "X3:W=q*d", "X5:W=q*d",
    "X0:e^2-b^2=2*G*M*(1/s-1/r)", 0 };

static bool move(void)
{
    int x = sci_opt('X');
    if(!sci_solve_eqs()) return false;
    if(!x) { sci_doubt('r', 5e4, 1e28); sci_doubt('s', 5e4, 1e28); }
    if(x == 1 || x == 3) sci_check("Only its two ends count. If the energy is higher between them, use that point as the end");
    if(x > 3) sci_check("!Along the field the potential falls. Moved against it (up): type -");
    return true;
}

static sci_field_t const orb_f[] = {
    BODY, { 'r', "Radius of the orbit", "r", U_AS, SF_POS, .lo = 1e5f, .hi = 1e28f }, { 'T', "Period", "T", U_T, SF_POS, 5 }, { 'v', "Speed", "v", U_V, SF_POS }, { 'w', "Angular speed", om_, U_OM, SF_POS },
    { 'm', "Mass in orbit", "m", U_MS, SF_POS }, { 'K', "Its kinetic energy", "Ek", U_J, SF_POS }, { 'P', "Its potential energy", "Ep", U_J }, { 'E', "Its total energy", "E", U_J }, C_G,
};
static char const *const orb_e[] = { "r=R+h", "w=2*pi/T", "T^2=4*pi^2*r^3/(G*M)", "v=w*r", "v^2=G*M/r", "K=m*v^2/2", "P=-(G*M*m/r)", "E=P+K", 0 };

static sci_field_t const kep_f[] = {
    { 'T', "Period of 1", "T" s1_, U_T, SF_POS, 6 }, { 'r', "Orbit radius of 1", "r" s1_, U_AS, SF_POS, .lo = 1e5f, .hi = 1e28f }, { 'U', "Period of 2", "T" s2_, U_T, SF_POS, 6 }, { 's', "Orbit radius of 2", "r" s2_, U_AS, SF_POS, .lo = 1e5f, .hi = 1e28f },
    { 'M', "Mass they orbit", "M", U_MS, SF_POS }, C_G,
};
static char const *const kep_e[] = { "T^2/r^3=U^2/s^3", "T^2=4*pi^2*r^3/(G*M)", "U^2=4*pi^2*s^3/(G*M)", 0 };

static sci_field_t const null_f[] = {
    { 'X', "Find where", NULL, NULL, 0, .opts = "the field is 0|the potential is 0" }, { 'a', "Mass or charge 1", "Q" s1_ }, { 'b', "Mass or charge 2", "Q" s2_ }, { 'd', "Distance between them", "d", U_NU, SF_POS },
    { 'x', "It is 0 this far from 1", "x", U_NU, SF_POS | SF_IN, .ph = "(to find a charge)" }, { 'y', "or this far from 2", "d-x", U_NU, SF_POS | SF_IN },
};
static bool null_point(void)
{
    double a = sci_v('a'), b = sci_v('b'), d = sci_v('d'), x;
    if(sci_has('x') || sci_has('y')) {      /* the place is known: the other charge */
        bool one = sci_has('a');
        if(sci_has('a') == sci_has('b') || !sci_has('d') || (sci_has('x') && sci_has('y'))) return sci_fail("Check the values:", "Fill in one charge or mass, the distance, and where it is 0 once");
        x = sci_has('x') ? sci_v('x') : d - sci_v('y');
        if(x <= 0 || x >= d) return sci_fail("Check the distances:", "The place must be between the two");
        sci_conv("dxy");
        double k = one ? (d - x) / x : x / (d - x), q = one ? a : b;
        if(q == 0) return sci_fail("Check the values:", "Neither can be 0");
        if(sci_opt('X')) sci_line(SFRAC("Q" s1_, "%s") "+" SFRAC("Q" s2_, "%s") "=0", sci_n(x, 0), sci_n(d - x, 0));
        else sci_line(SFRAC("Q" s1_, "%s\4" "2\2") "=" SFRAC("Q" s2_, "%s\4" "2\2"), sci_n(x, 0), sci_n(d - x, 0));
        k = sci_opt('X') ? -k : k * k;
        sci_line("Q%s=%s" S_X "%s=%s", one ? s2_ : s1_, sci_n(q, 0), sci_n(k, 0), sci_n(q * k, 0));
        sci_ans(one ? "Mass or charge 2" : "Mass or charge 1", q * k, "", 0);
        sci_check("In the unit you typed the other in (\xe6\x4b" "C, kg)");
        return true;
    }
    if(!sci_has('a') || !sci_has('b') || !sci_has('d')) return sci_fail("Not enough values", "Fill in both, and the distance");
    if(a == 0 || b == 0) return sci_fail("Check the values:", "Neither can be 0");
    sci_conv("d");
    if(sci_opt('X')) {
        if(a * b > 0) return sci_fail("There is nowhere", "Two masses, or charges of one sign, have no point of 0 potential");
        x = d * fabs(a) / (fabs(a) + fabs(b));
        sci_line(SFRAC("Q" s1_, "x") "+" SFRAC("Q" s2_, "d-x") "=0, so x=d" S_X SFRAC("%s", "%s+%s") "=%s m", sci_n(fabs(a), 0), sci_n(fabs(a), 0), sci_n(fabs(b), 0), sci_n(x, 0));
    }
    else {
        if(a * b < 0) return sci_fail("Not between them", "Charges of opposite sign: their fields add between them");
        double q = sqrt(b / a);
        x = d / (1 + q);
        sci_line(SFRAC("Q" s1_, "x\4" "2\2") "=" SFRAC("Q" s2_, "(d-x)\4" "2\2") ", so " SFRAC("d-x", "x") "=\3" SFRAC("%s", "%s") "\2=%s", sci_n(b, 0), sci_n(a, 0), sci_n(q, 0));
        sci_line("x=" SFRAC("%s", "1+%s") "=%s m", sci_n(d, 0), sci_n(q, 0), sci_n(x, 0));
    }
    sci_ans_in('d', "Distance from 1", x);
    sci_ans_in('d', "Distance from 2", d - x);
    return true;
}

static sci_field_t const coul_f[] = {
    { 'Q', "Charge 1", "Q" s1_, U_Q, 0, 3, .lo = -1, .hi = 1 }, { 'q', "Charge 2", "Q" s2_, U_Q, 0, 3, .ph = "(or empty)", .lo = -1, .hi = 1 }, { 'r', "Distance between", "r", SU_LEN, SF_POS },
    { 'F', "Force", "F", U_F }, { 'E', "Field of charge 1", "E", U_EF }, { 'V', "Potential of charge 1", "V", U_VT }, { 'W', "Potential energy", "Ep", U_EV }, { 'C', "Capacitance, sphere", "C", U_C, SF_POS, .ph = "(r: its radius)" },
    { 'm', "Mass of 1", "m" s1_, U_MK, SF_POS | SF_IN, 1, .ph = "(for gravity too)" }, { 'M', "Mass of 2", "m" s2_, U_MK, SF_POS | SF_IN, 1 }, { 'f', "Gravity between them", "F(grav)", U_F, SF_POS }, { 'R', "Electric / gravity", "ratio", NULL, SF_POS }, C_G, C_Z,
};
static char const *const coul_e[] = { "F=Q*q/(4*pi*z*r^2)", "E=Q/(4*pi*z*r^2)", "V=Q/(4*pi*z*r)", "F=q*E", "W=q*V", "C=Q/V", "C=4*pi*z*r", "f=G*m*M/r^2", "R=abs(Q*q)/(4*pi*z*G*m*M)", 0 };
static bool coulomb(void)
{
    if((sci_has('Q') && sci_v('Q') == 0) || (sci_has('q') && sci_v('q') == 0)) return sci_fail("Check the charges:", "A charge of 0 has no field and no force");
    if(!sci_solve_eqs()) return false;
    if(sci_has('F') && sci_has('q')) sci_line(sci_v('Q') * sci_v('q') > 0 ? "+: like charges repel" : "-: opposite charges attract");
    return true;
}

static sci_field_t const near_f[] = {
    { 'Z', "Protons in nucleus", "Z", NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'Y', "Protons in it (alpha: 2)", "z", NULL, GIVEN | SF_WHOLE, .def = 2, .say = "Protons in the particle: %s (an alpha has 2)" }, { 'K', "Its kinetic energy", "Ek", U_EV, SF_POS, 3, .hi = 1e-10f },
    { 'm', "Its mass (alpha: 4 u)", "m", U_MK, SF_DEF | SF_EXACT | SF_POS, 1, .def = 4, .say = "Mass of the particle taken: %s (an alpha is 4 u)" }, { 'v', "Its speed, far away", "v", U_V, SF_POS }, { 'r', "Closest approach", "r", U_FM, SF_POS, .lo = 1e-16f, .hi = 1e-11f }, C_E, C_Z,
};
static char const *const near_e[] = { "K=m*v^2/2", "K=Z*Y*e^2/(4*pi*z*r)", 0 };
static bool closest(void) { return sci_solve_eqs() && !too_fast('v'); }

static sci_field_t const unif_f[] = {
    { 'X', "Particle", NULL, NULL, 0, .opts = PARTICLE }, P_M, P_Q,
    { 'V', "Voltage across", "V", U_VT, SF_POS }, { 'd', "Plates apart", "d", SU_LEN, SF_POS, .ph = "(or steepest part)" }, { 'E', "Field strength", "E", U_EF, SF_POS }, { 'F', "Force on it", "F", U_F, SF_POS }, { 'a', "Its acceleration", "a", U_a, SF_POS },
    { 'K', "Energy gained", "Ek", U_EV, SF_POS }, { 'v', "Speed from rest", "v", U_V, SF_POS },
};
static char const *const unif_e[] = { "E=V/d", "F=q*E", "F=m*a", "K=q*V", "K=m*v^2/2", 0 };

static bool uniform(void)
{
    if(!slow_eqs()) return false;
    if(sci_has('V') && sci_has('d')) sci_check("The same field all the way from one to the other. On a curved graph use only its steepest straight part");
    return true;
}

static sci_field_t const defl_f[] = {
    { 'X', "Particle", NULL, NULL, 0, .opts = PARTICLE }, P_M, P_Q,
    { 'v', "Speed going in", "u", U_V, SF_POS }, { 'L', "Length of plates", "L", SU_LEN, SF_POS, 1 }, { 'V', "Voltage across", "V", U_VT, SF_POS }, { 'd', "Plates apart", "d", SU_LEN, SF_POS, 1 }, { 'E', "Field strength", "E", U_EF, SF_POS },
    { 'a', "Acceleration", "a", U_a, SF_POS | SF_STEP }, { 't', "Time between them", "t", U_T, SF_POS | SF_STEP }, { 'y', "Sideways distance", "y", SU_LEN, SF_POS }, { 'w', "Sideways velocity", "vy", U_V, SF_POS | SF_STEP }, { 'A', "Angle it turns", th_, U_DEG, SF_POS },
};
static char const *const defl_e[] = { "E=V/d", "a=q*E/m", "t=L/v", "y=a*t^2/2", "w=a*t", "w=v*tan(A)", 0 };
static bool deflect(void)
{
    if(!slow_eqs()) return false;
    if(sci_has('y') && sci_has('d')) sci_line(sci_v('y') > sci_v('d') / 2 ? "More than half the gap: from the middle, it hits a plate" : "Less than half the gap: from the middle, it gets through");
    return true;
}

//--- Capacitors (3.7.4) ----------------------------------------------------------------------------------

static sci_field_t const cap_f[] = {
    { 'C', "Capacitance", "C", U_C, SF_POS, 2, .lo = 1e-14f, .hi = 1e3f }, { 'V', "Voltage", "V", U_VT, SF_POS }, { 'Q', "Charge", "Q", U_Q, SF_POS }, { 'E', "Energy stored", "E", U_J, SF_POS },
    { 'I', "Constant current", "I", U_A, SF_POS }, { 't', "charges it in time", "t", U_T, SF_POS },
    { 'X', "Dielectric put in", NULL, NULL, 0, .opts = "no|battery off, Q stays|battery on, V stays" }, { 'k', "Relative permittivity", ep_ "r", NULL, SF_POS, .when = 'X', .on = 6 }, { 'G', "Capacitance then", "C'", U_C, SF_POS, 2, .when = 'X', .on = 6 },
    { 'F', "Energy then", "E'", U_J, SF_POS, .when = 'X', .on = 6 }, { 'D', "Change of energy", D_ "E", U_J, .when = 'X', .on = 6 },
};
static char const *const cap_e[] = { "Q=I*t", "Q=C*V", "E=Q*V/2", "E=C*V^2/2", "E=Q^2/(2*C)", "X1:G=C*k", "X2:G=C*k", "X1:F=E/k", "X2:F=E*k", "X1:D=F-E", "X2:D=F-E", 0 };

static sci_field_t const plate_f[] = {
    { 'X', "Plates", NULL, NULL, 0, .opts = "area given|square|circular" }, { 's', "Side", "l", SU_LEN, SF_POS, .when = 'X', .on = 2 }, { 'D', "Diameter", "D", SU_LEN, SF_POS, .when = 'X', .on = 4 },
    { 'A', "Area of a plate", "A", U_AR, SF_POS }, { 'd', "Plates apart", "d", SU_LEN, SF_POS, 2, .lo = 1e-10f, .hi = 0.2f }, { 'e', "Relative permittivity", ep_ "r", NULL, SF_POS | SF_SOFT, .def = 1, .ph = "(empty: 1, air)", .say = "Air between the plates taken (" ep_ "r=1)" }, { 'C', "Capacitance", "C", U_C, SF_POS },
    { 'V', "Voltage across", "V", U_VT, SF_POS | SF_IN }, { 'Q', "Charge", "Q", U_Q, SF_POS }, { 'E', "Energy stored", "E", U_J, SF_POS }, C_Z,
};
static char const *const plate_e[] = { "X1:A=s^2", "X2:A=pi*D^2/4", "C=A*z*e/d", "Q=C*V", "E=C*V^2/2", 0 };

static sci_field_t const rc_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "discharging|charging" }, { 'R', "Resistance", "R", U_O, SF_POS }, { 'C', "Capacitance", "C", U_C, SF_POS, 2, .lo = 1e-14f, .hi = 1e3f }, { 'T', "Time constant", "RC", U_T, SF_POS },
    { 'U', "Voltage at start", "V" s0_, U_VT, SF_POS, .when = 'X', .on = 1 }, { 'S', "Supply voltage", "V" s0_, U_VT, SF_POS, .when = 'X', .on = 2 }, { 'A', "Voltage at start", "V(start)", U_VT, SF_GE0 | SF_SOFT, .def = 0, .ph = "(empty: 0)", .when = 'X', .on = 2, .say = "Not charged at the start" },
    { 't', "Time", "t", U_T, SF_POS }, { 'n', "Time / time constant", "t/RC", NULL, SF_POS }, { 'V', "Voltage then", "V", U_VT, SF_POS },
    { 'P', "Percentage left", "% left", U_PC, SF_PCT | SF_POS, .when = 'X', .on = 1 }, { 'q', "Charge at start", "Q" s0_, U_Q, SF_POS, .when = 'X', .on = 1 }, { 'Q', "Charge then", "Q", U_Q, SF_POS }, { 'j', "Current at start", "I" s0_, U_A, SF_POS }, { 'I', "Current then", "I", U_A, SF_POS },
    { 'H', "Time to halve", "T\xe5\xc1/\xe5\xd2", U_T, SF_POS, .when = 'X', .on = 1 }, { 'e', "% of energy left", "% of energy", U_PC, SF_PCT, .when = 'X', .on = 1 }, { 'm', "Gradient, ln V to t", "gradient", NULL, SF_IN, .ph = "(ln V, ln I or ln Q)", .when = 'X', .on = 1 },
};
static char const *const rc_e[] = { "X0:T=1/abs(m)", "T=R*C", "X0:q=C*U", "X0:H=ln(2)*T", "X0:P=100*V/U", "X0:P=100*exp(-t/T)", "X0:V=U*exp(-t/T)", "X0:P=100*exp(-n)", "X1:V=S-(S-A)*exp(-n)", "n=t/T", "Q=C*V", "X0:Q=q*exp(-t/T)", "X0:j=U/R", "X1:j=(S-A)/R", "I=j*exp(-t/T)", "X0:e=P^2/100", 0 };
static bool rc_curve(void)
{
    if(sci_has('V') && ((sci_has('U') && sci_v('V') > sci_v('U')) || (sci_has('S') && sci_v('V') >= sci_v('S')))) return sci_fail("Voltage then", "must be less than the greatest one");
    if(sci_opt('X') && sci_has('A') && sci_has('V') && sci_v('A') >= sci_v('V')) return sci_fail("Voltage at start", "must be less than the voltage then");
    return sci_solve_eqs();
}

//--- Magnetic fields (3.7.5) --------------------------------------------------------------------------------

static sci_field_t const bil_f[] = {
    { 'B', "Flux density", "B", U_B, SF_POS, .hi = 50 }, { 'I', "Current", "I", U_A, SF_POS }, { 'L', "Length in the field", "l", SU_LEN, SF_POS }, { 'A', "Angle wire to field", th_, U_DEG, SF_SOFT | SF_POS, .def = 90, .ph = "(empty: 90" DG ")", .say = "The wire taken at 90" DG " to the field" }, { 'n', "Turns of wire", "N", NULL, COUNT | SF_CNT, .def = 1, .ph = "(empty: 1)", .say = "One wire taken" },
    { 'F', "Force", "F", U_F, SF_POS }, { 'M', "Mass it holds up", "m", SU_KG, SF_POS | SF_IN }, C_g,
};
static char const *const bil_e[] = { "F=M*g", "F=n*B*I*L*sin(A)", 0 };
static bool wire_force(void)
{
    if(sci_has('A') && sci_v('A') > 90) return sci_fail("Check the angle:", "Use the angle up to 90" DG);
    return sci_solve_eqs();
}

static sci_field_t const bqv_f[] = {
    { 'X', "Particle", NULL, NULL, 0, .opts = PARTICLE }, P_M, P_Q,
    { 'V', "Accelerated through", "V", U_VT, SF_POS | SF_IN }, { 'v', "Speed", "v", U_V, SF_POS }, { 'B', "Flux density", "B", U_B, SF_POS, .hi = 50 }, { 'F', "Force on it", "F", U_F, SF_POS }, { 'r', "Radius of its circle", "r", SU_LEN, SF_POS }, { 'd', "Diameter of it", "d", SU_LEN, SF_POS },
    { 'T', "Time for one circle", "T", U_T, SF_POS }, { 'f', "Cyclotron frequency", "f", U_F_, SF_POS }, { 'K', "Kinetic energy", "Ek", U_EV, SF_POS }, { 'G', "Voltage across a gap", "V(gap)", U_VT, SF_POS | SF_IN, .ph = "(cyclotron)" }, { 'N', "Times across the gap", "times", NULL, SF_POS },
};
static char const *const bqv_e[] = { "d=2*r", "K=q*V", "K=m*v^2/2", "F=B*q*v", "r=m*v/(B*q)", "f=1/T", "f=B*q/(2*pi*m)", "N=K/(q*G)", 0 };

static sci_field_t const sel_f[] = {
    { 'E', "Electric field", "E", U_EF, SF_POS }, { 'V', "Voltage across plates", "V", U_VT, SF_POS }, { 'd', "Plates apart", "d", SU_LEN, SF_POS }, { 'B', "Magnetic flux density", "B", U_B, SF_POS, .hi = 50 }, { 'v', "Speed that goes straight", "v", U_V, SF_POS },
};
static char const *const sel_e[] = { "E=V/d", "v=E/B", 0 };
static bool selector(void) { return sci_solve_eqs() && !too_fast('v'); }

static sci_field_t const flux_f[] = {
    { 'B', "Flux density", "B", U_B, SF_POS, .hi = 50 }, { 'a', "Side of coil", "a", SU_LEN, SF_POS | SF_IN }, { 'b', "Other side", "b", SU_LEN, SF_POS | SF_IN }, { 'A', "Area of coil", "A", U_AR, SF_POS }, { 'N', "Number of turns", "N", NULL, COUNT | SF_CNT, .def = 1, .ph = "(empty: 1)", .say = "One turn taken" },
    { 'C', "Angle normal to field", th_, U_DEG, SF_DEF | SF_EXACT | SF_GE0, .def = 0, .say = "Field at %s" DG " to the normal of the coil" }, { 'f', "Flux", ph_, U_WB, SF_GE0 }, { 'L', "Flux linkage", "N" ph_, U_NWB, SF_GE0 },
};
static char const *const flux_e[] = { "A=a*b", "f=B*A*cos(C)", "L=N*f", 0 };
static bool flux(void)
{
    if(sci_has('C') && sci_v('C') > 90) return sci_fail("Check the angle:", "Use 0" DG " to 90" DG ", from the normal to the coil");
    return sci_solve_eqs();
}

static sci_field_t const far_f[] = {
    { 'X', "The emf is from", NULL, NULL, 0, .opts = "flux that changes|a wire that moves|a rod that falls|a coil going along" },
    { 'N', "Number of turns", "N", NULL, COUNT | SF_CNT, .def = 1, .ph = "(empty: 1)", .when = 'X', .on = 9, .say = "One turn taken" }, { 'D', "Diameter of coil", "d", SU_LEN, SF_POS | SF_IN, .when = 'X', .on = 9 }, { 'A', "Area", "A", U_AR, SF_POS, .when = 'X', .on = 9 }, { 'B', "Flux density at start", "B" s1_, U_B, .when = 'X', .on = 1 }, { 'C', "Flux density at end", "B" s2_, U_B, .when = 'X', .on = 1 },
    { 'f', "Change of flux", D_ ph_, U_WB, SF_POS, .when = 'X', .on = 1 },
    { 'G', "Gradient of B, distance", D_ "B/" D_ "x", U_TM, SF_POS, .when = 'X', .on = 8 },
    { 'b', "Flux density", "B", U_B, SF_POS, .when = 'X', .on = 6, .hi = 50 }, { 'a', "Field to the motion", th_, U_DEG, SF_SOFT | SF_POS, .def = 90, .ph = "(empty: 90" DG ")", .when = 'X', .on = 6, .say = "The field taken at 90" DG " to the motion" }, { 'l', "Length of wire", "l", SU_LEN, SF_POS, .when = 'X', .on = 6 }, { 'v', "Its speed", "v", U_V, SF_POS, .when = 'X', .on = 10 },
    { 'h', "Height it falls", "h", SU_LEN, SF_POS, .when = 'X', .on = 4 }, { 't', "Time it takes", D_ "t", U_T, SF_POS, .when = 'X', .on = 5 },
    { 'E', "Induced emf", ep_, U_VT, SF_POS }, { 'R', "Resistance", "R", U_O, SF_POS, .ph = "(of the circuit)" }, { 'I', "Induced current", "I", U_A, SF_POS }, { 'g', "g", "g", U_g, GIVEN | SF_3, .def = 9.81, .when = 'X', .on = 4, SAY_g },
};
static char const *const far_e[] = { "X0:A=pi*D^2/4", "X3:A=pi*D^2/4", "X0:f=A*abs(C-B)", "X0:E=N*f/t", "X1:E=b*l*v*sin(a)", "X2:t=sqrt(2*h/g)", "X2:E=b*l*h*sin(a)/t", "X3:E=N*A*G*v", "E=I*R", "X0:?B:B=C+f/A", "X0:?C:C=B-f/A", 0 };
static bool induced(void)
{
    /* from a change alone: only when it goes to 0 or comes from 0 is the direction known */
    if(!sci_opt('X') && (sci_has('A') || sci_has('D')) && sci_has('B') != sci_has('C') && sci_v(sci_has('B') ? 'B' : 'C') != 0)
        return sci_fail("Not enough values", "Fill in the flux density at the start and at the end: it may rise or fall");
    bool c0 = !sci_opt('X') && sci_has('B') && !sci_has('C');
    if(!sci_solve_eqs()) return false;
    if(c0 && sci_has('C')) sci_line("(Its size: the direction isn't known)");
    if(!sci_opt('X')) sci_check("The average emf over that time");
    if(sci_opt('X') == 2) sci_check("The average emf while it falls from rest");
    return true;
}

static sci_field_t const coil_f[] = {
    { 'B', "Flux density", "B", U_B, SF_POS, .hi = 50 }, { 'A', "Area of coil", "A", U_AR, SF_POS }, { 'N', "Number of turns", "N", NULL, SF_POS | SF_EXACT | SF_WHOLE | SF_CNT }, { 'L', "Most flux linkage", "BAN", U_NWB, SF_POS },
    { 'T', "Time for one turn", "T", U_T, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'w', "Angular speed", om_, U_OM, SF_POS }, { 'E', "Peak emf", ep_ s0_, U_VT, SF_POS }, { 'R', "rms emf", ep_ "(rms)", U_VT, SF_POS },
    { 't', "Time from most flux", "t", U_T, SF_GE0 }, { 'e', "Emf then", ep_, U_VT }, { 'l', "Flux linkage then", "N" ph_, U_NWB },
};
static char const *const coil_e[] = { "f=1/T", "w=2*pi*f", "L=B*A*N", "E=L*w", "R=E/sqrt(2)", "e=E*sinr(w*t)", "l=L*cosr(w*t)", 0 };
static bool coil(void)
{
    if(!sci_has('t') && (sci_has('e') || sci_has('l'))) return sci_fail("Time from most flux", "is needed with an emf or a linkage at a moment");
    return sci_solve_eqs();
}

static sci_field_t const ac_f[] = {
    { 'y', "Peak, in divisions", "divisions", NULL, SF_POS | SF_IN }, { 'g', "Volts per division", "V/div", U_VT, SF_POS }, { 'A', "Peak to peak voltage", "Vpp", U_VT, SF_POS }, { 'V', "Peak voltage", "V" s0_, U_VT, SF_POS }, { 'v', "rms voltage", "V(rms)", U_VT, SF_POS, .ph = "(of a sine wave)" },
    { 'J', "Peak current", "I" s0_, U_A, SF_POS }, { 'I', "rms current", "I(rms)", U_A, SF_POS }, { 'R', "Resistance", "R", U_O, SF_POS }, { 'P', "Mean power", "P", U_W, SF_POS }, { 'Q', "Peak power", "P" s0_, U_W, SF_POS },
    { 'x', "One cycle, divisions", "divisions", NULL, SF_POS | SF_IN }, { 's', "Shift, in divisions", "shift", NULL, SF_POS | SF_IN, .ph = "(of two traces)" }, { 'q', "Phase difference", "phase", U_PH, SF_POS, 1 }, { 'b', "Time base, per div", "time/div", U_T, SF_POS, 1 }, { 'T', "Period", "T", U_T, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS },
};
static char const *const ac_e[] = { "V=y*g", "A=2*V", "v=V/sqrt(2)", "I=J/sqrt(2)", "R=v/I", "P=v*I", "P=I^2*R", "P=v^2/R", "Q=2*P", "T=x*b", "f=1/T", "q=360*s/x", 0 };
static bool ac(void)
{
    if(!sci_solve_eqs()) return false;
    if((sci_has('V') && sci_has('v')) || (sci_has('J') && sci_has('I')) || sci_has('Q')) sci_check("A sine wave taken: rms=0.707" S_X "peak. Not for another shape");
    return true;
}

static sci_field_t const tran_f[] = {
    { 'N', "Primary turns", "Np", NULL, SF_POS | SF_EXACT | SF_WHOLE | SF_CNT }, { 'n', "Secondary turns", "Ns", NULL, SF_POS | SF_EXACT | SF_WHOLE | SF_CNT }, { 'V', "Primary voltage", "Vp", U_VT, SF_POS }, { 'v', "Secondary voltage", "Vs", U_VT, SF_POS },
    { 'I', "Primary current", "Ip", U_A, SF_POS }, { 'i', "Secondary current", "Is", U_A, SF_POS }, { 'P', "Power put in", "P(in)", U_W, SF_POS }, { 'p', "Power given out", "P(out)", U_W, SF_POS },
    { 'e', "Efficiency", "efficiency", U_PC, SF_PCT | SF_SOFT | SF_POS, .def = 100, .ph = "(find, or 100)", .say = "No losses taken (100 %%)" },
};
static char const *const tran_e[] = { "n/N=v/V", "P=V*I", "p=v*i", "e=100*p/P", 0 };

static sci_field_t const line_f[] = {
    { 'O', "Power delivered", "P(out)", U_W, SF_POS }, { 'a', "Efficiency 1", "e" s1_, U_PC, SF_DEF | SF_EXACT | SF_PCT | SF_POS, .def = 100 }, { 'b', "Efficiency 2", "e" s2_, U_PC, SF_DEF | SF_EXACT | SF_PCT | SF_POS, .def = 100 }, { 'c', "Efficiency 3", "e\xe5\xd3", U_PC, SF_DEF | SF_EXACT | SF_PCT | SF_POS, .def = 100 },
    { 'P', "Power sent into line", "P", U_W, SF_POS }, { 'V', "Voltage sent at", "V", U_VT, SF_POS, 2 }, { 'I', "Current in the line", "I", U_A, SF_POS }, { 'R', "Resistance of line", "R", U_O, SF_POS },
    { 'L', "Power lost in line", "P(lost)", U_W, SF_POS }, { 'q', "Percentage lost", "% lost", U_PC, SF_PCT }, { 'd', "Voltage lost in line", "IR", U_VT, SF_POS },
    { 'k', "Loss", "loss", NULL, SF_HIDE },
};
static char const *const line_e[] = { "P=V*I", "L=I^2*R", "q=100*L/P", "d=I*R", "O=(P-L)*(a/100)*(b/100)*(c/100)", "?L:O=(P-k)*(a/100)*(b/100)*(c/100)", 0 };
static bool power_line(void)
{
    double e = 1, O = sci_v('O'), V = sci_v('V'), R = sci_v('R');
    bool q = sci_has('q'), none = !sci_has('L') && !sci_has('d');
    for(char const *p = "abc"; *p; p++) if(sci_has(*p)) e *= sci_v(*p) / 100;
    O /= e;
    if(sci_has('O') && !sci_has('P') && !sci_has('I') && none && (q || !isnan(V * R))) {
        double P = q ? O / (1 - sci_v('q') / 100) : O;
        for(int i = 0; i < 9999 && !q; i++) P = O + P * P * R / V / V;      /* what arrives and what the line then takes (slow near the most it can carry) */
        if(!q && P > 2.01 * O) return sci_fail("Check the values:", "Too much for this line");
        sci_conv(q ? "O" : "OVR");
        sci_line(q ? "P=%s+%% lost" S_X "P=%s W" : "P=%s+(" SFRAC("P", "V") ")\4" "2\2R, P=%s W", sci_n(O, 0), sci_n(P, 0));
        sci_ans_in('P', NULL, P);
        sci_set('P', P);
    }
    else if(e != 1 && none && !q && !sci_has('R') && !(sci_has('P') && sci_has('O'))) {
        sci_set('k', 0);
        sci_check("No other loss in the line taken");
    }
    return sci_solve_eqs();
}

//--- Nuclear physics (3.8) ----------------------------------------------------------------------------------

static sci_field_t const half_f[] = {
    { 'S', "Amount at start", "N" s0_, NULL, SF_POS, .ph = "(nuclei, Bq, mass...)" }, { 'N', "Amount left", "N", NULL, SF_POS }, { 'P', "Percentage left", "% left", U_PC, SF_PCT | SF_POS },
    { 't', "Time gone", "t", U_T, SF_POS }, { 'T', "Half-life", "T\xe5\xc1/\xe5\xd2", U_T, SF_POS }, { 'l', "Decay constant", la_, U_PS, SF_POS }, { 'm', "or gradient of ln N, t", "gradient", U_PS, SF_IN }, { 'n', "Number of half-lives", "n", NULL, SF_POS }, { 'D', "Amount decayed", "decayed", NULL, SF_GE0 },
};
static char const *const half_e[] = { "l=abs(m)", "T=ln(2)/l", "P=100*N/S", "D=S-N", "P=100*exp(-(l*t))", "N=S*exp(-(l*t))", "n=t/T", 0 };
static bool half_life(void)
{
    if(sci_has('S') && sci_has('N') && sci_v('N') > sci_v('S')) return sci_fail("Amount left", "can't be more than the amount at the start");
    return sci_solve_eqs();
}

static sci_field_t const act_f[] = {
    { 'A', "Activity", "A", U_BQ, SF_POS }, { 'N', "Number of nuclei", "N", NULL, SF_POS }, { 'l', "Decay constant", la_, U_PS, SF_POS }, { 'T', "Half-life", "T\xe5\xc1/\xe5\xd2", U_T, SF_POS },
    { 'm', "Mass of the isotope", "m", SU_KG, SF_POS, 1 }, { 'M', "Its molar mass", "M", U_MM, SF_POS, 1, .lo = 9e-4f, .hi = 0.4f }, { 'E', "Energy of a decay", "E", U_EV, SF_POS, 3, .hi = 1e-10f }, { 'P', "Power of the source", "P", U_W, SF_POS }, { 'L', "Avogadro constant", "NA", NULL, CONST, .def = 6.02e23 },
};
static char const *const act_e[] = { "T=ln(2)/l", "N=m*L/M", "A=l*N", "P=A*E", 0 };

static sci_field_t const inv_f[] = {
    { 'X', "Find from", NULL, NULL, 0, .opts = "two distances|power of the source" }, { 'P', "Power (or number sent)", "P", U_W, SF_POS, .when = 'X', .on = 2 },
    { 'I', "Intensity (or count) 1", "I" s1_, NULL, SF_POS, .when = 'X', .on = 1 }, { 'x', "Distance 1", "x" s1_, SU_LEN, SF_POS, .when = 'X', .on = 1 }, { 'J', "Intensity (or count) 2", "I" s2_, NULL, SF_POS, .when = 'X', .on = 1 }, { 'y', "Distance 2", "x" s2_, SU_LEN, SF_POS, .when = 'X', .on = 1 },
    { 'b', "Background in counts", "b", NULL, SF_GE0 | SF_DEF | SF_EXACT, .def = 0, .when = 'X', .on = 1, .say = "Background taken off: %s" },
    { 'K', "Intensity", "I", U_IN, SF_POS, .when = 'X', .on = 2 }, { 'r', "Distance", "r", SU_LEN, SF_POS, .when = 'X', .on = 2 }, { 'a', "Area it falls on", "A", U_AR, SF_POS, .when = 'X', .on = 2 }, { 'q', "Power on that area", "P(area)", U_W, SF_POS, .when = 'X', .on = 2 },
};
static char const *const inv_e[] = { "X0:(I-b)*x^2=(J-b)*y^2", "X1:K=P/(4*pi*r^2)", "X1:q=K*a", 0 };
static bool inverse_sq(void)
{
    for(char const *p = "IJ"; *p; p++) if(!sci_opt('X') && sci_has(*p) && sci_has('b') && sci_v(*p) <= sci_v('b')) return sci_fail("Check the counts:", "Each must be more than the background");
    return sci_solve_eqs();
}

static sci_field_t const nrad_f[] = {
    { 'A', "Nucleons A", "A", NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'R', "Its radius", "R", U_FM, SF_POS, 1, .lo = 3e-16f, .hi = 3e-14f }, { 'r', "R" s0_, "R" s0_, U_FM, SF_POS, 1, .ph = "(in the question)" },
    { 'B', "Nucleons, another one", "A" s2_, NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'S', "Radius of that one", "R" s2_, U_FM, SF_POS, 1 }, { 'D', "Density of nucleus", rh_, U_D, SF_POS },
    { 'u', "Mass of a nucleon", "m", U_MK, CONST, .def = 1.67e-27 },
};
static char const *const nrad_e[] = { "R=r*A^(1/3)", "S=r*B^(1/3)", "D=3*u/(4*pi*r^3)", 0 };

static sci_field_t const bind_f[] = {
    { 'Z', "Protons Z", "Z", NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'A', "Nucleons A", "A", NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'X', "The mass is of", NULL, NULL, SF_ASK, .opts = "(choose)|the nucleus|the whole atom" }, { 'M', "Mass", "M", U_u, SF_POS, .lo = 0.9f, .hi = 400 },
    { 'D', "Mass defect", D_ "m", U_u, SF_POS }, { 'E', "Binding energy", "BE", U_MEV, SF_POS }, { 'B', "BE per nucleon", "BE/A", U_MEV, SF_POS },
    { 'p', "Proton mass", "mp", U_u, EXACT, .def = 1.00728 }, { 'n', "Neutron mass", "mn", U_u, EXACT, .def = 1.00867 }, { 'e', "Electron mass", "me", U_u, EXACT, .def = 5.5e-4 }, { 'u', "Energy of 1 u", "931.5", NULL, EXACT, .def = 931.5 },
};
static char const *const bind_e[] = { "X1:D=Z*p+(A-Z)*n-M", "X2:D=Z*(p+e)+(A-Z)*n-M", "E=D*u", "B=E/A", 0 };
static bool binding(void)
{
    if(sci_has('A') && sci_has('Z') && sci_v('Z') > sci_v('A')) return sci_fail("Check the values:", "Z can't be more than A");
    if(!sci_solve_eqs()) return false;
    if(sci_has('B') && sci_v('B') > 9.5) return sci_fail("Check the values:", "No nucleus has over 9 MeV a nucleon");
    return true;
}

static sci_grid_t const reac_g = { 8, 3, { "Side", "How many", "Mass / BE" }, "sxn", .sides = "Before|After" };
static sci_field_t const reac_f[] = {
    { 'X', "The table has", NULL, NULL, 0, .opts = "masses in u|masses in kg|binding energies, MeV" }, { 'E', "Energy released", "E", U_MEV, 0, .ph = "(to find a mass)" },
};
static bool reaction(void)
{
    static char const *const un[] = { "u", "kg", "MeV" };
    double sum[2] = { 0, 0 }, nm = 1;
    char t[2][150] = { "", "" };
    int x = sci_opt('X'), side = 0, miss = -1, n = 0, seen[2] = { 0, 0 };
    for(int r = 0; r < 8; r++) {
        if(sci_cell(r, 0)[0]) side = sci_cell(r, 0)[0] == '1';
        double k = sci_num(r, 1), m = sci_num(r, 2);
        if(isnan(k) && isnan(m)) continue;
        if(isnan(k)) k = 1;
        if(k <= 0 || k != floor(k)) return sci_fail("How many", "must be a whole number, 1 or more");
        n++; seen[side]++;
        if(isnan(m)) {
            if(miss >= 0) return sci_fail("Not enough values", "Only one mass can be found");
            miss = side; nm = k;
            continue;
        }
        if(m < 0 || (m == 0 && x < 2)) return sci_fail("Mass", "must be more than 0");
        sum[side] += k * m;
        if(k == 1) snprintf(t[side] + strlen(t[side]), sizeof t[0] - strlen(t[side]), "%s%s", t[side][0] ? "+" : "", sci_n(m, -8));
        else snprintf(t[side] + strlen(t[side]), sizeof t[0] - strlen(t[side]), "%s%.0f" S_X "%s", t[side][0] ? "+" : "", k, sci_n(m, -8));
    }
    if(!n || !seen[0] || !seen[1]) return sci_fail("Not enough values", "Fill in what is before and after (OK on Side)");
    if(miss < 0 && sci_has('E')) return sci_fail("Nothing to find", "Clear Energy released, or a mass");
    if(miss >= 0 && !sci_has('E')) return sci_fail("Not enough values", "Fill in the energy released, or every mass");
    for(int s = 0; s < 2; s++) if(t[s][0]) sci_line("%s: %s=%s %s", s ? "After" : "Before", t[s], sci_n(sum[s], -8), un[x]);
    double conv = x == 0 ? 931.5 : x == 1 ? 9e16 / 1.6e-13 : 1;     /* MeV for one of them */
    if(miss >= 0) {
        double d = sci_v('E') / conv, m = ((miss ? sum[0] - sum[1] : sum[1] - sum[0]) + (x == 2 ? (miss ? 1 : -1) * d : (miss ? -1 : 1) * d)) / nm;
        sci_conv("E");
        if(x < 2) sci_line(D_ "m=%s %s", sci_n(d, 0), un[x]);
        if(m <= 0) return sci_fail("Check the values:", "The missing one would be 0 or less");
        sci_line("The missing one=%s %s", sci_n(m, -7), un[x]);
        sci_ans(x == 2 ? "Binding energy" : "Mass", m, un[x], 6);
        return true;
    }
    double d = x == 2 ? sum[1] - sum[0] : sum[0] - sum[1], E = d * conv;
    if(fabs(d) < 1e-9 * (sum[0] + sum[1])) return sci_fail("No energy is released", "Both sides add up to the same");
    if(x == 2) sci_line("Energy=binding energy after-before=%s MeV", sci_n(E, 0));
    else if(x == 1) sci_line(D_ "m=%s kg; E=" D_ "mc\4" "2\2=%s J", sci_n(d, 0), sci_n(d * 9e16, 0));
    else sci_line(D_ "m=%s u; E=%s" S_X "931.5=%s MeV", sci_n(d, 0), sci_n(d, 0), sci_n(E, 0));
    if(E < 0) sci_line("Negative: it needs this energy, it doesn't release it");
    if(x == 1) sci_line("=" SFRAC("%s", "1.60" S_X "10\xe5\xcc\xe5\xc1\xe5\xc3") "=%s MeV", sci_n(d * 9e16, 0), sci_n(E, 0));
    sci_ans(E < 0 ? "Energy needed" : "Energy released", fabs(E), "MeV", 3);
    sci_ans("In joules", fabs(E) * 1.6e-13, "J", 3);
    return true;
}

static sci_field_t const emc_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "the whole change|one event of many" }, { 'm', "Mass that disappears", D_ "m", U_MK, SF_POS }, { 'E', "Energy released", "E", U_EV, SF_POS }, { 't', "in time", "t", U_T, SF_POS, .when = 'X', .on = 1 }, { 'r', "Mass lost each second", D_ "m/t", U_MR, SF_POS | SF_STEP, .when = 'X', .on = 1 }, { 'P', "Power", "P", U_W, SF_POS, .when = 'X', .on = 1 },
    { 'W', "Useful power, all of them", "P", U_W, SF_POS, 3, .when = 'X', .on = 2 }, { 'e', "Efficiency", "efficiency", U_PC, SF_PCT | SF_POS | SF_SOFT, .def = 100, .ph = "(empty: 100)", .say = "All the energy used (100 %%)", .when = 'X', .on = 2 }, { 'n', "Events each second", "n", NULL, SF_POS, .when = 'X', .on = 2 }, C_C,
};
static char const *const emc_e[] = { "E=m*c^2", "X0:P=E/t", "X0:P=r*c^2", "X0:r=m/t", "X1:n=W/(E*(e/100))", 0 };

/* counts, the background's too, and the detector's dead time */
static sci_field_t const count_f[] = {
    { 'n', "Counts (add the runs)", "N", NULL, SF_POS | SF_IN }, { 't', "in time (all runs)", "t", U_T, SF_POS | SF_IN }, { 'R', "Count rate", "R", U_CR, SF_POS },
    { 'b', "Background counts", "N(back)", NULL, SF_GE0 | SF_IN }, { 'B', "in time", "t(back)", U_T, SF_POS | SF_IN }, { 'r', "Background rate", "background", U_CR, SF_GE0 }, { 'C', "Rate less background", "corrected", U_CR, SF_POS },
    { 'D', "Rate really arriving", "R(true)", U_CR, SF_POS }, { 'd', "Dead time", "td", U_T, SF_POS },
};
static char const *const count_e[] = { "R=n/t", "r=b/B", "C=R-r", "d=(D-R)/(R*D)", "D=R/(1-R*d)", 0 };
static bool counts(void)
{
    if(sci_has('b') && !sci_has('B')) return sci_fail("Background counts", "need the time they were counted in, the row below");
    return sci_solve_eqs();
}

//--- Option: astrophysics (3.9) -------------------------------------------------------------------------------

static sci_field_t const tele_f[] = {
    { 'F', "Objective focal length", "fo", SU_LEN, SF_POS }, { 'f', "Eyepiece focal length", "fe", SU_LEN, SF_POS }, { 'M', "Magnification", "M", NULL, SF_POS }, { 'L', "Between the lenses", "L", SU_LEN, SF_POS },
    { 'a', "Angle without it", al_, U_DEG, SF_POS }, { 'b', "Angle through it", th_, U_DEG, SF_POS }, { 's', "Diameter of the object", "s", U_AS, SF_POS }, { 'd', "Distance to it", "d", U_AS, SF_POS },
};
static char const *const tele_e[] = { "M=b/a", "M=F/f", "L=F+f", "f=L/(M+1)", "a=s/d*(180/pi)", 0 };

static sci_field_t const reso_f[] = {
    { 'L', "Wavelength", la_, SU_LEN, SF_POS, 4 }, { 'D', "Telescope's diameter", "D", SU_LEN, SF_POS }, { 'A', "Smallest angle", th_, U_RAD, SF_POS }, { 'd', "Distance of object", "d", U_AS, SF_POS }, { 's', "Smallest size seen", "s", U_AS, SF_POS },
    { 'E', "Another's diameter", "D" s2_, SU_LEN, SF_POS }, { 'R', "Collects, to that one", "ratio", NULL, SF_POS },
};
static char const *const reso_e[] = { "A=L/D", "s=d*A", "R=(D/E)^2", 0 };

static sci_field_t const magn_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "any star, galaxy|a type 1a supernova" }, { 'm', "Apparent magnitude m", "m" }, { 'M', "Absolute magnitude M", "M", .when = 'X', .on = 1 }, { 'd', "Distance", "d", U_PSC, SF_POS },
};
/* a magnitude is a logarithm: its figures don't say how many the distance has (3 are given) */
static bool magnitude(void)
{
    if(sci_opt('X')) { sci_set('M', -19.3); sci_check("Every type 1a supernova: M=-19.3 at its brightest"); }
    bool a = sci_has('m'), b = sci_has('M'), c = sci_has('d');
    if(a + b + c < 2) return sci_fail("Not enough values", "Fill in two of the three");
    if(a + b + c == 3) return sci_fail("Nothing to find", "Clear the one you want ([DEL])");
    sci_conv("d");
    sci_line("m-M=5 log(" SFRAC("d", "10") ")");
    if(!c) {
        double x = (sci_v('m') - sci_v('M')) / 5, d = 10 * pow(10, x);
        sci_line("d=10" S_X "10\4(%s-%s)/5\2=10" S_X "10\4%s\2=%s pc", sci_n(sci_v('m'), 0), sci_n(sci_v('M'), 0), sci_n(x, 0), sci_n(d, 0));
        if(!isfinite(d) || d <= 0) return sci_fail("Check the values:", "The distance can't be worked out");
        sci_ans("Distance", d, "pc", 3);
        sci_ans("in light years", d * 3.26, "ly", 3);
        return true;
    }
    double l = 5 * log10(sci_v('d') / 10);
    sci_line("5 log(" SFRAC("%s", "10") ")=%s", sci_n(sci_v('d'), 0), sci_n(l, 0));
    double v = a ? sci_v('m') - l : sci_v('M') + l;
    if(a) sci_line("M=m-%s=%s", sci_n(l, 0), sci_n(v, 0)); else sci_line("m=M+%s=%s", sci_n(l, 0), sci_n(v, 0));
    if(!a) sci_check(v <= 6 ? "Magnitude 6 or less: the naked eye can see it" : "Magnitude over 6: too dim for the naked eye");
    sci_ans(a ? "Absolute magnitude M" : "Apparent magnitude m", v, "", fabs(v) >= 10 ? 4 : 3);
    return true;
}
static sci_field_t const brig_f[] = { { 'a', "Dimmer star's magnitude", "m" s1_ }, { 'b', "Brighter one's", "m" s2_ }, { 'R', "Times brighter", "ratio", NULL, SF_POS } };
static char const *const brig_e[] = { "R=2.51^(a-b)", 0 };

static sci_field_t const star_f[] = {
    { 'L', "Peak wavelength", la_ "(max)", SU_LEN, SF_POS, 4, .lo = 1e-12f, .hi = 1 }, { 'T', "Surface temperature", "T", SU_TEMP, SF_POS, .lo = 100, .hi = 1e9f }, { 'r', "Radius", "r", U_AS, SF_POS, .lo = 5e3f, .hi = 1e13f }, { 'A', "Surface area", "A", U_AR, SF_POS | SF_STEP }, { 'P', "Power output", "P", U_W, SF_POS },
    { 'd', "Distance from Earth", "d", U_AS, SF_POS, .lo = 1e7f, .hi = 1e28f }, { 'I', "Intensity at Earth", "I", U_IN, SF_POS }, { 's', "Stefan constant", si_, NULL, CONST, .def = 5.67e-8 }, { 'w', "Wien constant", "0.0029", NULL, CONST, .def = 2.9e-3 },
};
static char const *const star_e[] = { "L*T=w", "A=4*pi*r^2", "P=s*A*T^4", "I=P/(4*pi*d^2)", 0 };
static sci_field_t const star2_f[] = {
    { 'r', "Radius of star 1", "r" s1_, U_AS, SF_POS, .lo = 5e3f, .hi = 1e13f }, { 'T', "Temperature of star 1", "T" s1_, SU_TEMP, SF_POS }, { 's', "Radius of star 2", "r" s2_, U_AS, SF_POS, .lo = 5e3f, .hi = 1e13f }, { 'U', "Temperature of star 2", "T" s2_, SU_TEMP, SF_POS },
    { 'R', "Radius 1 / radius 2", "r" s1_ "/r" s2_, NULL, SF_POS }, { 'P', "Power 1 / power 2", "P" s1_ "/P" s2_, NULL, SF_POS },
    { 'd', "Distance from star 2", "d" s2_, U_AS, SF_POS, 2, .ph = "(Earth: 1 AU)" }, { 'D', "As bright from 1 at", "d" s1_, U_AS, SF_POS },
};
static char const *const star2_e[] = { "R=r/s", "P=R^2*(T/U)^4", "D=d*sqrt(P)", 0 };

static sci_field_t const dopp_f[] = {
    { 'X', "Measured", NULL, NULL, 0, .opts = "wavelength|frequency" }, { 'L', "Wavelength in the lab", la_, SU_LEN, SF_POS, 4, .when = 'X', .on = 1, .hi = 100 }, { 'O', "Wavelength seen", la_ "(seen)", SU_LEN, SF_POS, 4, .when = 'X', .on = 1, .hi = 100 }, { 'D', "Change of wavelength", D_ la_, SU_LEN, 0, 4, .when = 'X', .on = 1 },
    { 'f', "Frequency sent out", "f", U_F_, SF_POS, .when = 'X', .on = 2 }, { 'F', "Frequency seen", "f(seen)", U_F_, SF_POS, .when = 'X', .on = 2 }, { 'z', "Red shift z", "z" }, { 'v', "Speed away", "v", U_V }, C_C,
};
static char const *const dopp_e[] = { "X0:D=O-L", "X0:z=D/L", "X1:z=(f-F)/f", "v=z*c", 0 };
static bool doppler(void)
{
    if(!sci_solve_eqs()) return false;
    double z = sci_v('z');
    if(fabs(z) >= 1) return sci_fail("Too fast for this", "z=v/c works only when v is much less than c");
    if(sci_has('v')) sci_line(sci_v('v') < 0 ? "Negative: a blue shift, it comes towards us" : "Positive: a red shift, it moves away");
    if(fabs(z) > 0.1) sci_line("(z=v/c is only rough when v is over 0.1c)");
    return true;
}
static sci_field_t const hubb_f[] = {
    { 'z', "Red shift z", "z", NULL, SF_POS | SF_IN }, { 'v', "Speed away", "v", U_V, SF_POS, 2, .lo = 1e3f, .hi = 1e9f }, { 'd', "Distance", "d", U_AS, SF_POS, 5, .lo = 1e16f, .hi = 1e28f }, { 'H', "Hubble constant H", "H", U_HU, SF_DEF | SF_POS, .def = 65, .say = "Hubble constant used: %s" }, { 't', "Age of the Universe", "1/H", U_T, SF_POS, 7 }, C_C,
};
static char const *const hubb_e[] = { "v=z*c", "v=H*d", "t=1/H", 0 };
static bool hubble(void)
{
    if((sci_has('z') && sci_v('z') >= 1) || (sci_has('v') && sci_v('v') >= LIGHT)) return sci_fail("Too fast for this", "v=zc and v=Hd work only when v is less than c");
    if(!sci_solve_eqs()) return false;
    return !too_fast('v');
}

static sci_field_t const bina_f[] = {
    { 'L', "Wavelength in the lab", la_, SU_LEN, SF_POS, 4, .ph = "(empty: the mean)", .hi = 100 }, { 'M', "Longest seen", la_ "(max)", SU_LEN, SF_POS, 4 }, { 'm', "Shortest seen", la_ "(min)", SU_LEN, SF_POS, 4 }, { 'D', "Greatest shift", D_ la_, SU_LEN, SF_POS, 4 },
    { 'v', "Speed in the orbit", "v", U_V, SF_POS, 2 }, { 'T', "Period of the orbit", "T", U_T, SF_POS, 6 }, { 'r', "Radius of the orbit", "r", U_AS, SF_POS }, C_C,
};
static char const *const bina_e[] = { "D=(M-m)/2", "D/L=v/c", "v=2*pi*r/T", "?L:v=c*D/((M+m)/2)", 0 };

static sci_field_t const para_f[] = {
    { 'd', "Distance of the star", "d", U_PSC, SF_POS }, { 'p', "Parallax angle", "p", U_ASEC, SF_POS }, { 'A', "Angle in 6 months", "2p", U_ASEC, SF_POS },
};
static char const *const para_e[] = { "p=1/d", "A=2*p", 0 };

static sci_field_t const hole_f[] = {
    { 'M', "Mass", "M", U_MS, SF_POS, 1 }, { 'R', "Event horizon radius", "Rs", U_AS, SF_POS }, { 'D', "Average density in it", rh_, U_D, SF_POS }, C_G, C_C,
};
static char const *const hole_e[] = { "R=2*G*M/c^2", "D=3*M/(4*pi*R^3)", 0 };

//--- Option: medical physics (3.10) ------------------------------------------------------------------------------

static sci_field_t const lens_f[] = {
    { 'P', "Power (diverging: -)", "P", U_DI, .lo = -500, .hi = 500 }, { 'f', "Focal length", "f", SU_LEN, .lo = -10, .hi = 10 }, { 'u', "Lens to object", "u", SU_LEN, SF_POS }, { 'v', "Lens to image", "v", SU_LEN, 0, .ph = "(virtual image: -)" }, { 'm', "Magnification", "m" },
    { 'h', "Height of object", "h" s1_, SU_LEN, SF_POS }, { 'H', "Height of image", "h" s2_, SU_LEN },
};
static char const *const lens_e[] = { "P=1/f", "m=v/u", "m=H/h", "1/f=1/u+1/v", 0 };
static bool lens(void)
{
    if(sci_has('u') && !sci_has('v') && (sci_has('f') || sci_has('P'))) {
        double p = sci_has('P') ? sci_v('P') : 1 / sci_v('f');
        if(fabs(p * sci_v('u') - 1) < 1e-6) return sci_fail("The image is at infinity", "The object is at the principal focus");
    }
    if((sci_has('f') && sci_v('f') == 0) || (sci_has('v') && sci_v('v') == 0)) return sci_fail("Check the values:", "A distance can't be 0");
    if(!sci_solve_eqs()) return false;
    if(sci_has('m') && sci_v('m') < 0) sci_line("The magnification is the size of m: %s", sci_n(-sci_v('m'), 0));
    if(sci_has('v')) sci_line(sci_v('v') < 0 ? "v is negative: the image is virtual, on the object's side" : "v is positive: the image is real, on the other side");
    return true;
}
static sci_field_t const eye_f[] = {
    { 'X', "The eye has", NULL, NULL, 0, .opts = "myopia (short)|hypermetropia (long)" }, { 'F', "Its far point", "far point", SU_LEN, SF_POS, .when = 'X', .on = 1 }, { 'o', "Object to see", "u", SU_LEN, SF_POS, .ph = "(empty: far away)", .when = 'X', .on = 1 },
    { 'N', "Its near point", "near point", SU_LEN, SF_POS, .when = 'X', .on = 2 }, { 'n', "Wanted near point", "u", SU_LEN, SF_DEF | SF_EXACT | SF_POS, .def = 0.25, .when = 'X', .on = 2, .say = "Wanted near point: %s" }, { 'P', "Power of the lens", "P", U_DI }, { 'f', "Its focal length", "f", SU_LEN },
};
static char const *const eye_e[] = { "P=1/f", "X0:P=1/o-1/F", "X0:?o:P=-(1/F)", "X1:P=1/n-1/N", 0 };
static bool eye(void)
{
    if(!sci_solve_eqs()) return false;
    if(!sci_opt('X') ? sci_v('P') >= 0 : sci_v('P') <= 0) return sci_fail("Check the values:", sci_opt('X') ? "The eye needs no lens: it sees nearer than that" : "The eye needs no lens: it sees further than that");
    sci_line(sci_opt('X') ? "A converging lens (+): the image is at the eye's near point" : "A diverging lens (-): the image is at the eye's far point");
    return true;
}

static sci_field_t const db_f[] = {
    { 'I', "Intensity", "I", U_IN, SF_POS }, { 'L', "Intensity level", "level", U_DB, SF_LOG, .lo = -20, .hi = 200 }, { 'J', "Another intensity", "I" s2_, U_IN, SF_POS }, { 'M', "Its level", "level" s2_, U_DB, SF_LOG, .lo = -20, .hi = 200 }, { 'D', "Difference of levels", "difference", U_DB }, { 'R', "Intensity / other one", "I/I" s2_, NULL, SF_POS },
    { 'z', "Threshold I" s0_, "I" s0_, U_IN, GIVEN, .def = 1e-12 },
};
static char const *const db_e[] = { "L=10*log(I/z)", "M=10*log(J/z)", "D=L-M", "R=I/J", "D=10*log(R)", 0 };

static sci_field_t const refl_f[] = {
    { 'a', "Density 1", rh_ s1_, U_D, SF_POS, .lo = 0.05f, .hi = 3e4f }, { 'b', "Speed of sound in 1", "c" s1_, U_V, SF_POS, .lo = 50, .hi = 2e4f }, { 'Y', "Impedance Z" s1_, "Z" s1_, U_ZA, SF_POS, .lo = 50, .hi = 1e9f }, { 'c', "Density 2", rh_ s2_, U_D, SF_POS, .lo = 0.05f, .hi = 3e4f }, { 'd', "Speed of sound in 2", "c" s2_, U_V, SF_POS, .lo = 50, .hi = 2e4f }, { 'Z', "Impedance Z" s2_, "Z" s2_, U_ZA, SF_POS, .lo = 50, .hi = 1e9f },
    { 'R', "Percentage reflected", "% reflected", U_PC, SF_PCT }, { 'T', "Percentage transmitted", "% transmitted", U_PC, SF_PCT },
};
static char const *const refl_e[] = { "Y=a*b", "Z=c*d", "R=100*((Z-Y)/(Z+Y))^2", "T=100-R", 0 };
static bool reflect(void)
{
    bool z1 = sci_has('Y') || (sci_has('a') && sci_has('b')), z2 = sci_has('Z') || (sci_has('c') && sci_has('d'));
    if((!sci_has('R') && !sci_has('T')) || z1 == z2) return sci_solve_eqs();
    if(sci_has('R') && sci_has('T') && fabs(sci_v('R') + sci_v('T') - 100) > 0.5) return sci_fail("The values don't agree", "Reflected and transmitted add up to 100 %");
    /* two impedances have the same reflection: Z(1+r)/(1-r) and Z(1-r)/(1+r) */
    char const *k = z1 ? "abY1" : "cdZ2";
    char o = z1 ? '2' : '1', t[24];
    sci_conv(k);
    double z = sci_has(k[2]) ? sci_v(k[2]) : sci_v(k[0]) * sci_v(k[1]), p = sci_has('R') ? sci_v('R') : 100 - sci_v('T'), q = sqrt(p / 100);
    if(p <= 0 || p >= 100) return sci_fail("Percentage reflected", "must be more than 0 and less than 100 here");
    sci_line("Z%c=%s, %s %% reflected", k[3], sci_n(z, 0), sci_n(p, -7));
    sci_line("r=\3" SFRAC("%s", "100") "\2=%s", sci_n(p, -7), sci_n(q, 0));
    sci_line("Z%c=Z%c" S_X SFRAC("1+r", "1-r") " or Z%c" S_X SFRAC("1-r", "1+r"), o, k[3], k[3]);
    sci_check("!Two impedances reflect this much: choose the one the question means");
    for(int i = 0; i < 2; i++, q = -q) {
        snprintf(t, sizeof t, i ? "or Z%c, the smaller" : "Z%c, the larger", o);
        sci_ans_in(z1 ? 'Z' : 'Y', t, z * (1 + q) / (1 - q));
    }
    return true;
}
static sci_field_t const scan_f[] = {
    { 'v', "Speed of sound", "c", U_V, SF_POS, .lo = 100, .hi = 1e4f }, { 't', "Time there and back", "t", U_T, SF_POS, 2 }, { 'd', "Depth or thickness", "d", SU_LEN, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS, 2, .lo = 1e4f, .hi = 5e8f }, { 'L', "Wavelength", la_, SU_LEN, SF_POS, 2 },
};
static char const *const scan_e[] = { "d=v*t/2", "v=f*L", 0 };

static sci_field_t const xatt_f[] = {
    { 'S', "Intensity going in", "I" s0_, NULL, SF_POS }, { 'I', "Intensity coming out", "I", NULL, SF_POS }, { 'P', "Percentage through", "% through", U_PC, SF_PCT | SF_POS }, { 'A', "Percentage absorbed", "% absorbed", U_PC, SF_PCT }, { 'x', "Thickness", "x", SU_LEN, SF_POS },
    { 'u', "Attenuation coeff. " mu_, mu_, U_IM, SF_POS }, { 'H', "Half-value thickness", "x\xe5\xc1/\xe5\xd2", SU_LEN, SF_POS }, { 'D', "Density", rh_, U_D, SF_POS, .lo = 0.05f, .hi = 3e4f }, { 'M', "Mass attenuation coeff.", mu_ "m", U_MA, SF_POS },
};
static char const *const xatt_e[] = { "H=ln(2)/u", "M=u/D", "P=100*I/S", "P=100*exp(-(u*x))", "I=S*exp(-(u*x))", "A=100-P", 0 };
static bool attenuate(void)
{
    if(sci_has('S') && sci_has('I') && sci_v('I') > sci_v('S')) return sci_fail("Intensity coming out", "can't be more than what goes in");
    return sci_solve_eqs();
}
static sci_field_t const tube_f[] = {
    { 'V', "Tube voltage", "V", U_VT, SF_POS, 2, .lo = 1e3f, .hi = 1e7f }, { 'E', "Greatest photon energy", "E", U_EV, SF_POS, .hi = 1e-8f }, { 'f', "Greatest frequency", "f", U_F_, SF_POS }, { 'L', "Shortest wavelength", la_, SU_LEN, SF_POS }, { 'I', "Tube current", "I", U_A, SF_POS | SF_IN, 1 }, { 'P', "Power put in", "P", U_W, SF_POS }, C_E, C_H, C_C,
};
static char const *const tube_e[] = { "E=e*V", "E=h*f", "f=c/L", "P=V*I", 0 };
static sci_field_t const teff_f[] = { { 'P', "Physical half-life", "Tp", U_T, SF_POS, 6 }, { 'B', "Biological half-life", "Tb", U_T, SF_POS, 6 }, { 'E', "Effective half-life", "Te", U_T, SF_POS, 6 } };
static char const *const teff_e[] = { "1/E=1/B+1/P", 0 };
static bool effective(void)
{
    if(sci_has('E')) for(char const *p = "BP"; *p; p++) if(sci_has(*p) && sci_v(*p) <= sci_v('E')) return sci_fail("Check the values:", "The effective half-life is the shortest");
    return sci_solve_eqs();
}

//--- Option: engineering physics (3.11) -----------------------------------------------------------------------------

static sci_field_t const spine_f[] = {
    { 'I', "Moment of inertia", "I", U_I, SF_POS }, { 'w', "Angular speed", om_, U_OM, SF_POS }, { 'E', "Kinetic energy", "Ek", U_J, SF_POS }, { 'L', "Angular momentum", "L", U_L, SF_POS },
    { 'F', "Force at the rim", "F", U_F, SF_POS | SF_IN }, { 'r', "Its radius", "r", SU_LEN, SF_POS | SF_IN }, { 'T', "Torque", "T", U_NM, SF_POS }, { 'q', "Angle turned", th_, U_RAD, SF_POS }, { 'W', "Work done", "W", U_J, SF_POS }, { 'P', "Power", "P", U_W, SF_POS },
    { 'J', "Its I changes to", "I" s2_, U_I, SF_POS, .ph = "(arms pulled in)" }, { 'v', "Angular speed then", om_ s2_, U_OM, SF_POS }, { 'K', "Kinetic energy then", "Ek" s2_, U_J, SF_POS },
};
static char const *const spine_e[] = { "E=I*w^2/2", "L=I*w", "T=F*r", "W=T*q", "P=T*w", "L=J*v", "K=J*v^2/2", 0 };
static bool spins(void)
{
    bool two = sci_has('J') || sci_has('v');
    if(!sci_solve_eqs()) return false;
    if(two) sci_check("No torque from outside: I" om_ " stays the same, the energy doesn't");
    return true;
}
/* a yo-yo, a cylinder that rolls, a mass on a string round a wheel */
static sci_field_t const roll_f[] = {
    { 'm', "Mass that goes down", "m", SU_KG, SF_POS }, { 'I', "Moment of inertia", "I", U_I, SF_POS }, { 'r', "Radius (axle, wheel)", "r", SU_LEN, SF_POS }, { 'h', "Height it goes down", "h", SU_LEN, SF_POS },
    { 'E', "Potential energy lost", "Ep", U_J, SF_POS }, { 'v', "Speed, from rest", "v", U_V, SF_POS }, { 'w', "Angular speed", om_, U_OM, SF_POS }, { 'K', "Energy of moving", "Ek", U_J, SF_POS }, { 'S', "Energy of turning", "E(turn)", U_J, SF_POS }, C_g,
};
static char const *const roll_e[] = { "v=w*r", "E=m*g*h", "v=sqrt(2*m*g*h/(m+I/r^2))", "K=m*v^2/2", "S=I*w^2/2", 0 };
static bool rolls(void)
{
    sci_line("mgh=" SFRAC("1", "2") "mv\4" "2\2+" SFRAC("1", "2") "I" om_ "\4" "2\2, with " om_ "=" SFRAC("v", "r"));
    if(!sci_solve_eqs()) return false;
    sci_check("No friction or slipping taken");
    return true;
}

static sci_field_t const aimp_f[] = {
    { 'I', "Moment of inertia", "I", U_I, SF_POS }, { 'w', "Angular speed at start", om_ s1_, U_OM }, { 'v', "Angular speed at end", om_ s2_, U_OM, 0, .ph = "(other way: -)" }, { 'J', "Angular impulse", D_ "L", U_L }, { 'T', "Torque", "T", U_NM }, { 't', "Time", D_ "t", U_T, SF_POS },
};
static char const *const aimp_e[] = { "J=I*(v-w)", "J=T*t", 0 };
static sci_field_t const iner_f[] = { { 'B', "The rest: its own I", "I", U_I, SF_GE0 | SF_SOFT, .def = 0, .ph = "(body, hub; or empty)" } };
static sci_grid_t const iner_g = { 8, 3, { "How many", "Mass / kg", "Radius / m" }, "xnn" };
static bool inertia(void)
{
    double s = 0;
    int n = 0;
    for(int r = 0; r < 8; r++) {
        double k = sci_num(r, 0), m = sci_num(r, 1), d = sci_num(r, 2);
        if(isnan(k) && isnan(m) && isnan(d)) continue;
        if(isnan(m) || isnan(d)) return sci_fail("Not enough values", "Each row needs a mass and its distance from the axis");
        if(isnan(k)) k = 1;
        if(k <= 0 || m <= 0 || d < 0) return sci_fail("Check the table:", "A mass must be more than 0");
        s += k * m * d * d; n++;
        sci_line("%s" S_X "mr\4" "2\2=%s" S_X "%s" S_X "%s\4" "2\2=%s kg m" S2, sci_n(k, 0), sci_n(k, 0), sci_n(m, 0), sci_n(d, 0), sci_n(k * m * d * d, 0));
    }
    if(!n) return sci_fail("Not enough values", "Fill in a row for each mass");
    if(n > 1) sci_line("I=\xe5\x51mr\4" "2\2=%s kg m" S2, sci_n(s, 0));
    if(sci_has('B')) {
        sci_conv("B");
        sci_line("With the rest: I=%s+%s=%s kg m" S2, sci_n(s, 0), sci_n(sci_v('B'), 0), sci_n(s + sci_v('B'), 0));
        s += sci_v('B');
    }
    else sci_check("Only the masses in the table");
    sci_line("(Each mass at one distance from the axis, or a thin ring)");
    sci_ans("Moment of inertia", s, "kg m" S2, 0);
    return true;
}
static sci_field_t const clut_f[] = {
    { 'I', "Moment of inertia 1", "I" s1_, U_I, SF_POS }, { 'a', "Angular speed 1", om_ s1_, U_OM }, { 'J', "Moment of inertia 2", "I" s2_, U_I, SF_POS }, { 'b', "Angular speed 2", om_ s2_, U_OM, 0, .ph = "(other way: -)" }, { 'w', "Speed when joined", om_, U_OM },
    { 'E', "Kinetic energy lost", "lost", U_J, SF_GE0 }, { 'L', "Angular impulse on 1", D_ "L", U_L, SF_GE0 }, { 'T', "Torque between them", "T", U_NM, SF_POS }, { 't', "Time slipping", "t", U_T, SF_POS },
};
static char const *const clut_e[] = { "I*a+J*b=(I+J)*w", "I*(a-w)=J*(w-b)", "E=I*a^2/2+J*b^2/2-(I+J)*w^2/2", "L=I*abs(w-a)", "L=T*t", 0 };

static sci_field_t const first_f[] = {
    { 'p', "Constant pressure", "p", SU_PRES, SF_POS }, { 'a', "Volume at start", "V" s1_, U_VO, SF_POS }, { 'b', "Volume at end", "V" s2_, U_VO, SF_POS }, { 'V', "or change of volume", D_ "V", U_VO, SF_STEP }, { 'W', "Work done by the gas", "W", U_J, 0, .ph = "(on the gas: -)" },
    { 'Q', "Energy in by heating", "Q", U_J, 0, .ph = "(out: -; adiabatic: 0)" }, { 'U', "Rise of internal energy", D_ "U", U_J, 0, .ph = "(isothermal: 0)" },
};
static char const *const first_e[] = { "V=b-a", "W=p*V", "Q=U+W", 0 };

static sci_field_t const adia_f[] = {
    { 'X', "The change is", NULL, NULL, 0, .opts = "adiabatic|isothermal" }, { 'g', ga_ " of the gas (air 1.4)", ga_, NULL, SF_DEF | SF_EXACT | SF_POS, .def = 1.4, .lo = 1, .hi = 1.7f, .say = ga_ " used: %s (air: 1.4)", .when = 'X', .on = 1 }, { 'p', "Pressure before", "p" s1_, SU_PRES, SF_POS }, { 'V', "Volume before", "V" s1_, U_VO, SF_POS }, { 'T', "Temperature before", "T" s1_, SU_TEMP, SF_POS },
    { 'P', "Pressure after", "p" s2_, SU_PRES, SF_POS }, { 'W', "Volume after", "V" s2_, U_VO, SF_POS }, { 'U', "Temperature after", "T" s2_, SU_TEMP, SF_POS }, { 'r', "Compression V" s1_ "/V" s2_, "V" s1_ "/V" s2_, NULL, SF_POS },
};
static char const *const adia_e[] = { "r=V/W", "X0:P/p=r^g", "X1:P/p=r", "X0:U/T=r^(g-1)", "X1:U=T", 0 };

static sci_field_t const engi_f[] = {
    { 'c', "Calorific value", "calorific value", U_CV, SF_POS, 2, .lo = 1e5f, .hi = 2e11f }, { 'f', "Fuel flow rate", "flow rate", U_FL, SF_POS }, { 'I', "Input power", "P(in)", U_W, SF_POS },
    { 'A', "Area of p-V loop", "area", U_J, SF_POS, .ph = "(one cylinder)" }, { 'n', "Cycles, each cylinder", "cycles s" S_1, U_CR, SF_POS }, { 'u', "or turns of the crank", "turns", U_RS, SF_POS | SF_IN, 1 }, { 'q', "Turns in one cycle", "turns in a cycle", NULL, SF_EXACT | SF_POS | SF_ASK | SF_IN, .ph = "(four-stroke: 2)" },
    { 'N', "Cylinders", "cylinders", NULL, SF_EXACT | SF_POS | SF_WHOLE | SF_ASK, .ph = "(how many?)" },
    { 'P', "Indicated power", "P(ind)", U_W, SF_POS }, { 'T', "Output torque", "T", U_NM, SF_POS }, { 'w', "Its angular speed", om_, U_OM, SF_POS, 2 }, { 'B', "Brake (output) power", "P(brake)", U_W, SF_POS }, { 'F', "Friction power", "P(fric)", U_W, SF_GE0 },
    { 't', "Thermal efficiency", "thermal", U_PC, SF_PCT }, { 'm', "Mechanical efficiency", "mechanical", U_PC, SF_PCT }, { 'o', "Overall efficiency", "overall", U_PC, SF_PCT },
};
static char const *const engi_e[] = { "I=c*f", "P=A*n*N", "B=T*w", "F=P-B", "t=100*P/I", "m=100*B/P", "o=100*B/I", "n=u/q", 0 };

static bool engine(void)
{
    if(sci_has('c') && sci_has('f') && !strstr(sci_unit('c'), "kg") != !strstr(sci_unit('f'), "g ")) return sci_fail("Check the units:", "Calorific value and flow: both by mass (kg) or both by volume (m\xe5\xc3)");
    return sci_solve_eqs();
}

static sci_field_t const eff_f[] = {
    { 'X', "It is", NULL, NULL, 0, .opts = "a heat engine|a refrigerator|a heat pump" }, { 'H', "QH, hot side", "QH", U_JW, SF_POS }, { 'C', "QC, cold side", "QC", U_JW, SF_POS }, { 'W', "Work W", "W", U_JW, SF_POS },
    { 'e', "Efficiency", "efficiency", U_PC, SF_PCT, .when = 'X', .on = 1 }, { 'K', "COP", "COP", NULL, SF_POS, .when = 'X', .on = 6 }, { 'E', "or efficiency as engine", "efficiency", U_PC, SF_PCT | SF_POS | SF_IN, .when = 'X', .on = 6, .ph = "(run the other way)" }, { 'h', "Hot temperature TH", "TH", SU_TEMP, SF_POS }, { 'c', "Cold temperature TC", "TC", SU_TEMP, SF_POS },
    { 'M', "Greatest efficiency", "max efficiency", U_PC, SF_PCT, .when = 'X', .on = 1 }, { 'L', "Greatest COP", "max COP", NULL, SF_POS, .when = 'X', .on = 6 },
};
static char const *const eff_e[] = { "H=C+W", "X0:e=100*W/H", "X1:K=C/W", "X2:K=H/W", "X0:M=100*(h-c)/h", "X1:L=c/(h-c)", "X2:L=h/(h-c)", "X1:H=W*(K+1)", "X2:C=W*(K-1)", "X0:C=H*(1-e/100)", "X1:K=100/E-1", "X2:K=100/E", 0 };
static bool efficiency(void)
{
    if(sci_has('h') && sci_has('c') && sci_v('h') <= sci_v('c')) return sci_fail("Check the temperatures:", "TH must be more than TC");
    if(!sci_solve_eqs()) return false;
    char a = sci_opt('X') ? 'K' : 'e', m = sci_opt('X') ? 'L' : 'M';
    if(sci_has(a) && sci_has(m)) sci_line(sci_v(a) > sci_v(m) * 1.0001 ? "More than the greatest possible: the claim can't be true" : "Not more than the greatest possible: it is allowed");
    return true;
}

//--- Option: turning points in physics (3.12) -------------------------------------------------------------------------

static sci_field_t const em_f[] = {
    { 'X', "Method", NULL, NULL, 0, .opts = "gun V, circle|gun V, crossed fields|speed, circle" }, { 'V', "Gun voltage", "V", U_VT, SF_POS, .when = 'X', .on = 3 }, { 'B', "Flux density", "B", U_B, SF_POS, 1, .hi = 50 }, { 'r', "Radius of the path", "r", SU_LEN, SF_POS, .when = 'X', .on = 5 },
    { 'U', "Voltage across plates", "Vp", U_VT, SF_POS, .when = 'X', .on = 2 }, { 'd', "Plates apart", "d", SU_LEN, SF_POS, .when = 'X', .on = 2 }, { 'E', "Field for straight path", "E", U_EF, SF_POS, .when = 'X', .on = 2 }, { 'v', "Speed", "v", U_V, SF_POS }, { 's', "Specific charge e/m", "e/m", U_SC, SF_POS },
};
static char const *const em_e[] = { "X1:E=U/d", "X1:v=E/B", "X0:s=2*V/(B^2*r^2)", "X0:v=s*B*r", "X2:v=s*B*r", "X1:s=v^2/(2*V)", 0 };
static bool e_over_m(void) { return sci_solve_eqs() && !too_fast('v'); }

static sci_field_t const mill_f[] = {
    { 'v', "Speed falling, no field", "v" s1_, U_V, SF_POS }, { 'n', "Viscosity of air", et_, U_VI, SF_POS }, { 'D', "Density of oil", rh_, U_D, SF_POS, .lo = 100, .hi = 3e4f }, { 'r', "Radius of the drop", "r", SU_LEN, SF_POS, .lo = 1e-9f, .hi = 1e-3f }, { 'm', "Mass of the drop", "m", SU_KG, SF_POS },
    { 'V', "Voltage across plates", "V", U_VT, SF_POS }, { 'd', "Plates apart", "d", SU_LEN, SF_POS, 2 }, { 'w', "Speed rising", "v" s2_, U_V, SF_GE0 | SF_SOFT, .def = 0, .ph = "(empty: held still)", .say = "Held still by the voltage" }, { 'Q', "Charge on it", "Q", U_Q, 0, .ph = "(its size)", .hi = 1e-14f }, { 'N', "Charge in e", "Q/e", NULL, SF_POS }, C_g, C_E,
};
static char const *const mill_e[] = { "r^2=9*n*v/(2*D*g)", "m=4*pi*r^3*D/3", "Q*V/d=m*g+6*pi*n*r*w", "N=Q/e", 0 };
static bool millikan(void)
{
    if(!charge_size('Q')) return false;
    if(sci_has('w') && sci_v('w') > 0 && !sci_has('n')) return sci_fail("Not enough values", "A drop that rises needs the viscosity too");
    if((!sci_has('w') || sci_v('w') == 0) && sci_has('g')) {             /* held still: no drag, no viscosity */
        double g = sci_v('g'), m = sci_v('m'), d = sci_v('d'), V = sci_v('V'), Q = sci_v('Q');
        if(!sci_has('m') && sci_has('r') && sci_has('D')) m = 4 * 3.14159265358979324 / 3 * pow(sci_v('r'), 3) * sci_v('D');
        int miss = isnan(m) + isnan(d) + isnan(V) + isnan(Q);
        if(!sci_has('v') && !sci_has('n') && miss == 1) {
            sci_conv("rmdVQ");
            if(!sci_has('m') && !isnan(m)) sci_line("m=" SFRAC("4", "3") pi_ "r\4" "3\2" rh_ "=%s kg", sci_n(m, 0));
            sci_check("Held still by the voltage");
            sci_line("Held still: " SFRAC("QV", "d") "=mg");
            char f = isnan(m) ? 'm' : isnan(d) ? 'd' : isnan(V) ? 'V' : 'Q';
            double x = f == 'm' ? Q * V / d / g : f == 'd' ? Q * V / m / g : f == 'V' ? m * g * d / Q : m * g * d / V;
            sci_line(f == 'm' ? "m=" SFRAC("QV", "gd") "=%s kg" : f == 'd' ? "d=" SFRAC("QV", "mg") "=%s m" : f == 'V' ? "V=" SFRAC("mgd", "Q") "=%s V" : "Q=" SFRAC("mgd", "V") "=%s C", sci_n(x, 0));
            sci_ans_in(f, NULL, x);
            if(f == 'Q') { sci_ans("Charge in e", x / 1.6e-19, "", 0); sci_check("The nearest whole number of e: %s", sci_n(round(x / 1.6e-19), 0)); }
            return true;
        }
    }
    return sci_solve_eqs();
}

static sci_field_t const rela_f[] = {
    { 'v', "Speed", "v", U_V, SF_GE0, 4 }, { 'g', "Factor " ga_, ga_, NULL, SF_POS }, { 's', "Proper time (moving)", "t" s0_, U_T, SF_POS }, { 't', "Time seen (dilated)", "t", U_T, SF_POS }, { 'L', "Proper length", "l" s0_, U_AS, SF_POS }, { 'l', "Length (contracted)", "l", U_AS, SF_POS }, { 'a', "Time to cross l" s0_, "t", U_T, SF_POS }, { 'b', "that, on its own clock", "t" s0_, U_T, SF_POS },
    { 'X', "Particle", NULL, NULL, 0, .opts = "none|electron|proton|another" }, { 'm', "Rest mass", "m" s0_, U_MK, SF_POS, .when = 'X', .on = 8 }, { 'R', "Rest energy", "E" s0_, U_EV, SF_POS, 3, .when = 'X', .on = 14 }, { 'E', "Total energy", "E", U_EV, SF_POS, 3, .when = 'X', .on = 14 }, { 'K', "Kinetic energy", "Ek", U_EV, SF_GE0, 3, .when = 'X', .on = 14 }, C_C,
};
static char const *const rela_e[] = { "g=1/sqrt(1-v^2/c^2)", "t=g*s", "l=L/g", "R=m*c^2", "E=R+K", "E=g*R", "K=(g-1)*R", "a=L/v", "b=l/v", 0 };
static bool relativity(void)
{
    if(sci_has('v') && sci_v('v') >= LIGHT) return sci_fail("Speed", "must be less than the speed of light, 3.00" S_X "10\xe5\xc8 m s" S_1);
    if(sci_has('g') && sci_v('g') < 1) return sci_fail("Factor " ga_, "can't be less than 1");
    if(sci_has('t') && sci_has('s') && sci_v('t') < sci_v('s')) return sci_fail("Check the times:", "The time seen can't be less than the proper time");
    if(sci_has('L') && sci_has('l') && sci_v('l') > sci_v('L')) return sci_fail("Check the lengths:", "The contracted length can't be more than the proper length");
    if(sci_opt('X') == 1 || sci_opt('X') == 2) {
        double m = sci_opt('X') == 1 ? 9.11e-31 : 1.673e-27;
        sci_set('m', m);
        sci_line("Rest mass m" s0_ "=%s kg", sci_n(m, 0));
    }
    bool fv = sci_has('v');
    if(sci_opt('X') && fv && sci_v('v') > 0 && sci_v('v') < 1e4 && !sci_has('K')) return sci_fail("Too slow for relativity", "Use Kinetic Energy");
    if(!sci_solve_eqs()) return false;
    double b = sci_v('v') / LIGHT;
    b = b * b / (1 + sqrt(1 - b * b));      /* 1-1/g, for slow ones too */
    if(sci_has('t') && sci_has('s')) { sci_line("Difference=t-t" s0_); sci_ans_in('t', "The clocks differ by", sci_v('t') * b); }
    if(sci_has('L') && sci_has('l')) { sci_line("Shorter by l" s0_ "-l"); sci_ans_in('l', "It is shorter by", sci_v('L') * b); }
    if(sci_opt('X') == 1 || sci_opt('X') == 2) { sci_doubt('K', 0, 1e-5); sci_doubt('E', 0, 1e-5); }
    if(!fv && sci_has('v') && sci_v('v') > .995 * LIGHT) sci_line("v=%sc: it is always less than c", sci_n(fmin(sci_v('v') / LIGHT, .999999), -7));
    return true;
}
static sci_field_t const fize_f[] = {
    { 'X', "From", NULL, NULL, 0, .opts = "Fizeau's wheel|Maxwell: " mu_ s0_ " and " ep_ s0_ },
    { 'd', "Wheel to mirror", "d", SU_LEN, SF_POS, .when = 'X', .on = 1 }, { 'n', "Teeth on the wheel", "n", NULL, SF_POS | SF_EXACT | SF_WHOLE, .when = 'X', .on = 1 }, { 'f', "Turns a second, dark", "f" s0_, U_F_, SF_POS, .when = 'X', .on = 1 }, { 'c', "Speed of light", "c", U_V, SF_POS, .ph = "(3.00" S_X "10\xe5\xc8)", .when = 'X', .on = 1 },
};
static char const *const fize_e[] = { "c=4*d*n*f", 0 };
static bool light(void)
{
    if(!sci_opt('X')) {
        if(!sci_solve_eqs()) return false;
        sci_line("Bright at 2f" s0_ ", dark again at 3f" s0_);
        sci_ans_in('f', "Dark again at", 3 * sci_v('f'));
        return true;
    }
    double c = 1 / sqrt(4e-7 * M_PI * 8.85e-12);
    sci_line("c=" SFRAC("1", "\3" mu_ s0_ ep_ s0_ "\2"));
    sci_line("=" SFRAC("1", "\3" "4" pi_ S_X "10\xe5\xcc\xe5\xc7" S_X "8.85" S_X "10\xe5\xcc\xe5\xc1\xe5\xc2" "\2") "=%s m s" S_1, sci_n(c, 5));
    sci_line("The booklet's c is 3.00" S_X "10\xe5\xc8 m s" S_1 ": they agree to 3 figures, so light is an electromagnetic wave");
    sci_ans("Speed of light", c, "m s" S_1, 5);
    return true;
}

//--- Option: electronics (3.13) ----------------------------------------------------------------------------------------

static sci_field_t const amp_f[] = {
    { 'X', "Amplifier", NULL, NULL, 0, .opts = "inverting|non-inverting|summing|difference|open loop, comparator|a current (photodiode)" }, { 'R', "Feedback Rf", "Rf", U_O, SF_POS, 1, .when = 'X', .on = 47 }, { 'i', "Current going in", "I", U_A, 0, 2, .when = 'X', .on = 32 }, { 'r', "Input Rin (or R" s1_ ")", "R" s1_, U_O, SF_POS, 1, .when = 'X', .on = 15 },
    { 'V', "Input voltage", "Vin", U_VT, 0, .when = 'X', .on = 3 }, { 'a', "Input V" s1_, "V" s1_, U_VT, 0, .when = 'X', .on = 4 }, { 's', "Resistor R" s2_, "R" s2_, U_O, SF_POS, 1, .when = 'X', .on = 4 }, { 'b', "Input V" s2_, "V" s2_, U_VT, 0, .when = 'X', .on = 4 }, { 'q', "Resistor R\xe5\xd3", "R\xe5\xd3", U_O, SF_POS, 1, .ph = "(or none)", .when = 'X', .on = 4 }, { 'd', "Input V\xe5\xd3", "V\xe5\xd3", U_VT, 0, .ph = "(or none)", .when = 'X', .on = 4 },
    { 'P', "V+ input", "V\xe5\xcb", U_VT, 0, .when = 'X', .on = 24 }, { 'N', "V- input", "V\xe5\xcc", U_VT, 0, .when = 'X', .on = 24 }, { 'G', "Gain", "gain", NULL, 0, .when = 'X', .on = 11 }, { 'A', "Open-loop gain", "A", NULL, SF_POS, .when = 'X', .on = 16 }, { 'O', "Output voltage", "Vout", U_VT }, { 'Y', "Gain " S_X " bandwidth", "GB", U_F_, SF_POS, 2, .when = 'X', .on = 11 }, { 'Z', "Bandwidth", "bandwidth", U_F_, SF_POS, 1, .when = 'X', .on = 11 }, { 'S', "Supply voltage", "Vs", U_VT, SF_POS | SF_IN, .ph = "(or empty)" }, { 'K', "The supply is", NULL, NULL, 0, .opts = "(choose)|+V and -V|+V and 0 V" },
};
static char const *const amp_e[] = { "X0:G=-(R/r)", "X1:G=1+R/r", "X3:G=R/r", "X0:O=G*V", "X1:O=G*V", "X2:O=-(R*(a/r+b/s+d/q))", "X2:?d:O=-(R*(a/r+b/s))", "X3:O=G*(P-N)", "X4:O=A*(P-N)", "X5:O=-(i*R)", "X0:Y=-(G*Z)", "X1:Y=G*Z", "X3:Y=G*Z", 0 };
static bool op_amp(void)
{
    double S = sci_v('S'), O, least = sci_opt('K') == 2 ? 0 : -S;
    if(sci_has('S') && !sci_opt('K')) return sci_fail("Choose first:", "The supply is +V and -V, or +V and 0 V");
    bool given = sci_has('O');
    if(given && (sci_v('O') > S * 1.0001 || sci_v('O') < least * 1.0001)) return sci_fail("Output voltage", "can't be past the supply");
    if(sci_opt('X') == 4 && !sci_has('A') && sci_has('S') && sci_has('P') && sci_has('N') && !given) {       /* a comparator */
        double d = sci_z(sci_v('P') - sci_v('N'), sci_v('P'));
        sci_conv("PNS");
        if(d == 0) return sci_fail("V+ is equal to V-", "The output is at neither supply");
        sci_line(d > 0 ? "V\xe5\xcb is more than V\xe5\xcc: the output is at the higher supply" : "V\xe5\xcb is less than V\xe5\xcc: the output is at the lower supply");
        sci_ans_in('O', NULL, d > 0 ? S : least);
        return true;
    }
    if(sci_opt('X') == 2 && sci_has('q') && !sci_has('d')) return sci_fail("Not enough values", "Fill in V\xe5\xd3 too, or clear R\xe5\xd3");
    if(!sci_solve_eqs()) return false;
    O = sci_v('O');
    if(sci_opt('X') == 5) sci_check("-: for a current that flows in, towards V\xe5\xcc. If it flows out, +");
    if(!given && sci_has('O') && !sci_has('S')) sci_check("No supply given: a real output can't pass it");
    if(!given && (O > S || O < least)) {
        sci_line("That is past the supply: the output saturates at %s V", sci_n(O > 0 ? S : least, 0));
        sci_ans_in('O', "It saturates at", O > 0 ? S : least);
    }
    return true;
}
static sci_field_t const lc_f[] = {
    { 'L', "Inductance L", "L", U_HE, SF_POS, 1, .lo = 1e-10f, .hi = 1e3f }, { 'C', "Capacitance C", "C", U_C, SF_POS, 4, .lo = 1e-14f, .hi = 1 }, { 'f', "Resonant frequency", "f" s0_, U_F_, SF_POS, 1 },
    { 'p', "Peak V of the curve", "peak", U_VT, SF_POS | SF_IN, 1, .ph = "(to read the width)" }, { 'h', "Read its width at", "0.71" S_X "peak", U_VT, SF_POS, 1 }, { 'B', "Bandwidth, that width", "fB", U_F_, SF_POS, 1 }, { 'Q', "Q factor", "Q", NULL, SF_POS },
};
static char const *const lc_e[] = { "f=1/(2*pi*sqrt(L*C))", "h=p/sqrt(2)", "Q=f/B", 0 };
static bool tuned(void)
{
    bool b = sci_has('B');
    if(!sci_solve_eqs()) return false;
    if(b) sci_check("Bandwidth: the width at 0.71 of the peak voltage (half of the power), not at half its height");
    return true;
}
/* pulses: a heartbeat, a clock, a square wave */
static sci_field_t const puls_f[] = {
    { 'n', "Pulses or beats timed", "n", NULL, SF_POS | SF_EXACT | SF_IN }, { 't', "in time", "t", U_T, SF_POS | SF_IN }, { 'a', "On for", "t(on)", U_T, SF_POS }, { 'b', "Off for", "t(off)", U_T, SF_POS },
    { 'T', "One period", "T", U_T, SF_POS }, { 'f', "Frequency", "f", U_F_, SF_POS }, { 'm', "Pulses in a minute", "per minute", NULL, SF_POS }, { 'D', "Duty cycle", "duty cycle", U_PC, SF_PCT | SF_POS },
};
static char const *const puls_e[] = { "T=t/n", "T=a+b", "f=1/T", "m=60*f", "D=100*a/T", 0 };
static sci_field_t const pcm_f[] = {
    { 'M', "Highest signal freq.", "f(max)", U_F_, SF_POS | SF_IN, 1 }, { 'f', "Sampling rate", "rate", U_F_, SF_POS, 1 }, { 'n', "Bits per sample", "bits", NULL, SF_POS | SF_WHOLE | SF_EXACT }, { 'L', "Levels", "levels", NULL, SF_POS | SF_EXACT }, { 'c', "Channels", "channels", NULL, COUNT, .def = 1, .ph = "(empty: 1; stereo: 2)", .say = "One channel taken (stereo has 2)" },
    { 'B', "Bit rate", "bit rate", U_BS, SF_POS }, { 't', "Time recorded", "t", U_T, SF_POS }, { 'S', "Size of the data", "size", U_BY, SF_POS, 3 },
};
static char const *const pcm_e[] = { "?f:f=2*M", "B=f*n*c", "S=B*t", 0 };
static bool pcm(void)
{
    double n = sci_v('n');
    bool alone = !sci_has('f') && !sci_has('M') && !sci_has('B') && !sci_has('S') && !sci_has('t');
    if(!sci_has('n') && sci_has('L')) {
        n = ceil(log2(sci_v('L')) - 1e-9);
        sci_line("2\4%.0f\2=%.0f: %.0f bits have enough levels", n, pow(2, n), n);
        sci_ans_text("Bits per sample", sci_n(n, 0));
        sci_set('n', n);
    }
    else if(sci_has('n')) {
        if(n > 32) return sci_fail("Bits per sample", "must be 32 or less");
        char t[24];
        snprintf(t, sizeof t, "%.0f", pow(2, n));
        sci_line("Levels=2\4%.0f\2=%s", n, t);
        sci_ans_text("Levels", t);
    }
    if(alone) return sci_has('n') ? true : sci_fail("Not enough values", "Fill in the sampling rate and the bits per sample");
    if(sci_has('M') && !sci_has('f')) sci_line("The rate must be at least twice the highest frequency");
    return sci_solve_eqs();
}
static sci_field_t const mod_f[] = {
    { 'X', "Modulation", NULL, NULL, 0, .opts = "AM|FM" }, { 'M', "Highest audio freq.", "fM", U_F_, SF_POS, 1 }, { 'D', "Frequency deviation", D_ "f", U_F_, SF_POS, 1, .when = 'X', .on = 2 }, { 'B', "Bandwidth", "bandwidth", U_F_, SF_POS, 1 },
    { 'W', "Whole band available", "band", U_F_, SF_POS, 2, .ph = "(or empty)" }, { 'n', "Stations that fit", "n", NULL, SF_POS | SF_EXACT | SF_WHOLE | SF_IN, .ph = "(whole ones)" },
};
static char const *const mod_e[] = { "X0:B=2*M", "X1:B=2*(D+M)", "W=n*B", 0 };
static bool bandwidth(void)
{
    bool fit = sci_has('W') && !sci_has('n'), b = sci_has('B');
    if(!(fit && b) && !sci_solve_eqs()) return false;
    if(!fit) return true;
    double n = sci_v('W') / sci_v('B');
    char t[24];
    if(isnan(n)) return true;
    sci_conv(b ? "WB" : "W");
    snprintf(t, sizeof t, "%.0f", floor(n + 1e-9));
    sci_line("n=" SFRAC("band", "bandwidth") "=" SFRAC("%s", "%s") "=%s: %s whole stations", sci_n(sci_v('W'), 0), sci_n(sci_v('B'), 0), sci_n(n, 0), t);
    sci_ans_text("Stations that fit", t);
    return true;
}

//--- The lists --------------------------------------------------------------------------------------------------------------

static sci_form_t const measure[] = {
    SCI_FORM("% Uncertainty", "resolution instrument percentage difference protractor resolution ruler percentage uncertainty absolute error measurement difference accepted accurate fractional uncertainty random error", unc_f, unc_e, .calc = uncertainty, .note = "One reading: the uncertainty is half the smallest division, or the resolution of a digital one.|A length has two readings, one at each end."),
    SCI_FORM("Mean of Readings", "anomalous result rms root square speeds runs mean uncertainty readings repeat repeated half range anomalous percentage average mean readings repeat readings", mean_f, NULL, .calc = mean, .grid = &mean_g, .note = "Uncertainty: half the range of the readings.|Leave out an anomalous one."),
    SCI_FORM("Combine Uncertainties", "combine combining combined uncertainties uncertainty percentage absolute volume area power result", comb_f, NULL, .calc = combine, .grid = &comb_g, .note = "One quantity in a row, with \xe5\xbe or %.|Power: 2 for d\xe5\xc2, -1 when it is divided by; empty is 1.|Number in front: " pi_ "/4 for a wire's area.", .list = "Two Uncertainties"),
    SCI_FORM("Gradient of a Graph", "intercept tangent curve rate increase tangent axis extrapolate gradient graph line best fit worst intercept uncertainty slope points", grad_f, grad_e, .note = "Two points far apart on the line, not data points.", .list = "Graph Gradient"),
    SCI_FORM("Area Under a Graph", "area under graph curve squares counting trapezium loop force time impulse distance work done displacement extension three part average area under curve counting squares", area_f, NULL, .calc = area, .grid = &area_g, .note = "Force, time: impulse. Speed, time: distance. Force, extension or p, V: energy. Current, time: charge.|Angular speed, time: angle.|A force-time area is the momentum: Kinetic Energy goes on from it.|A loop: end at the first point again."),
    SCI_FORM("Change, %, Ratio", "percentage change difference subtract increase decrease ratio times bigger compare comparison how many fraction gained lost", chan_f, chan_e, .note = "Percentage difference from a true value: the true one is first."),
    SCI_FORM("Proportional, Powers", "proportional proportion ratio scale factor power doubled halved times bigger square cost root inverse", prop_f, prop_e, .note = "Kinetic energy goes as speed\xe5\xc2: 2. Resistance of a wire goes as diameter to -2.|Speed for one energy goes as mass to -0.5.", .list = "Proportional"),
    SCI_FORM("Test a Relationship", "test relationship law prediction supports readings data constant inverse square exponential proportional student suggestion", test_f, NULL, .calc = test_law, .grid = &test_g, .note = "The law fits if its constant is the same for every reading.", .list = "Test a Relation"),
    SCI_FORM("Exponential, Log-Log", "log graph logarithmic graph exponential log ln logarithm intercept power law line collisions lux number log log graph", expo_f, expo_e, .note = "ln y=ln A+kx, or log y=log A+k log x: k is the gradient.", .list = "Log Graphs"),
};
static sci_form_t const quantum[] = {
    SCI_FORM("Specific Charge", "specific charge nucleus ion mass ratio particle", spec_f, spec_e, .calc = specific, .note = "An ion held still: QE=mg, so E=g/(specific charge). + charge: the field is up; - charge: down.|Specific charge=charge/mass."),
    SCI_FORM("Nuclide After Decays", "electron capture decay alpha beta emission emitted nuclide nucleus equation proton nucleon number neutrons capture isotope alpha decay beta decay", decay_f, NULL, .calc = decays, .list = "Alpha, Beta Decay"),
    SCI_FORM("Photons", "photon energy planck constant light emitting diode planck led mev light photon photons energy frequency wavelength planck momentum power number laser light emitted second photon momentum photons per second", phot_f, phot_e, .note = "To find h: clear it ([DEL]). An LED: eV=hc/" la_ ".|E=hf=hc/" la_ ", p=h/" la_ "."),
    SCI_FORM("Photoelectric Effect", "photoelectric effect work function threshold frequency stopping potential photoelectrons kinetic energy maximum metal surface maximum kinetic energy", pe_f, pe_e, .calc = photoelectric, .note = "hf=" ph_ "+Ek(max).", .list = "Photoelectric"),
    SCI_FORM("Energy Levels", "gamma excited states mev energy level levels transition excitation ionisation photon spectrum spectral line emitted electron atom ground state fluorescent tube discrete energy levels", level_f, level_e, .note = "Levels are negative: -3.4 eV. Ionisation: the higher one is 0."),
    SCI_FORM("de Broglie Wavelength", "de broglie wavelength electron diffraction momentum particle matter wave accelerated microscope wave particle duality", dbr_f, dbr_e, .calc = slow_eqs, .arg = 1, .note = "Diffraction needs a wavelength near the size of the gap. An atom is about 0.1 nm wide, 1" S_X "10\xe5\xcc\xe5\xc1\xe5\xc0 m.|To find h: clear it ([DEL]).", .list = "de Broglie"),
    SCI_FORM("Annihilation, Pairs", "mev annihilation pair production positron electron photon gamma rest energy antiparticle", pair_f, pair_e, .note = "Rest energies: electron 0.510999, proton 938.257, muon 105.659 MeV.", .list = "Annihilation"),
};
static sci_form_t const waves[] = {
    SCI_FORM("Wave Speed and Phase", "period frequency wavelength transverse longitudinal progressive waves ship moving pulse complete waves ultrasound wave speed frequency wavelength period phase difference sound water travels", wave_f, wave_e, .calc = wave, .note = "One wavelength is 360" DG " or 2" pi_ " rad.", .list = "Wave Speed, Phase"),
    SCI_FORM("Stationary Waves", "waves antinode reflector stationary standing wave harmonic string wire tension mass per unit length first frequency nodes violin guitar superposition first harmonic", stat_f, stat_e, .calc = string, .note = "The first harmonic is half a wavelength long.|Node to node is half a wavelength."),
    SCI_FORM("Double Slit", "young double slit slits fringe spacing separation interference screen laser wavelength slit separation", slit_f, slit_e, .note = "w=" la_ "D/s.|10 fringes measured from the first to the eleventh are 10 spaces."),
    SCI_FORM("Two Sources: Path", "path difference two sources loudspeakers speakers interference coherent sound maximum minimum coherence", path_f, path_e, .note = "A maximum: a whole number of wavelengths; a minimum: 0.5, 1.5 ..."),
    SCI_FORM("Diffraction Grating", "order grating spacing per metre mm same colours diffraction grating lines millimetre order maximum maxima angle wavelength spectrum lines per mm", grat_f, grat_e, .calc = grating, .note = "d sin " th_ "=n" la_ ", d=1/(lines per metre).", .list = "Diffraction"),
    SCI_FORM("Refraction, Critical", "critical angle snell law core cladding fiber prism entry angle acceptance refraction refractive index critical angle total internal reflection snell optical fibre glass water incidence", refr_f, refr_e, .calc = refraction, .note = "A fibre: n where it starts is the core, the other side is the cladding.|Angles are from the normal.|For an answer where the light goes in, start with that side.", .list = "Refraction"),
    SCI_FORM("Speed in a Material", "core cladding refractive index speed light glass medium material wavelength time fibre modal dispersion", med_f, med_e, .calc = medium, .list = "Speed in Material"),
};
static sci_form_t const mechan[] = {
    SCI_FORM("Components", "ramp inclined plane scalar component components resolve resolving force velocity vector horizontal vertical perpendicular angle resultant", comp_f, comp_e, .calc = components),
    SCI_FORM("Resultant of Forces", "equilibrium tension tension tensions cable ropes two unknown triangle resultant forces vectors equilibrium add angle direction coplanar suspended", no_f, NULL, .calc = resultant, .grid = &res_g, .note = "Leave out two sizes (two ropes that hold a weight) and it finds them.|Direction: right 0" DG ", up 90" DG ", left 180" DG ", down 270" DG ".", .list = "Resultant Force"),
    SCI_FORM("Moments", "moment moments pivot equilibrium clockwise anticlockwise couple torque beam lever centre mass uniform principle moments", mom_f, NULL, .calc = moments, .grid = &mom_g, .note = "One force in a row; leave out what you want to find.|A uniform beam's weight is at its middle.|Angle: between the force and the beam; empty is 90" DG ".|A couple: one force, and the distance between the two."),
    SCI_FORM("Beam on Two Supports", "beam plank bridge supports pillars reaction tips tip uniform weight moment moments person walks trestles", beam_f, beam_e, .calc = beam, .note = "Distances are from the left end.|About to tip: leave out where the load is.", .list = "Beam, Two Supports"),
    SCI_FORM("Constant Acceleration", "velocity acceleration displacement equations motion free fall due to gravity deceleration decelerates braking average speed runs car suvat constant acceleration velocity displacement time falls dropped thrown stopping distance braking force uniform motion instantaneous uniform acceleration", suvat_f, suvat_e, .calc = suvat, .arg = 0, .note = "Any three of the five. Choose one direction as +.|Falling: a is 9.81, with down as +.", .list = "suvat Equations"),
    SCI_FORM("Projectile Motion", "projectile projectiles launched thrown horizontally range height angle trajectory lands horizontal horizontal velocity", proj_f, proj_e, .calc = projectile, .note = "Time to the top is half the flight only when it lands level.|At a height: fill in Its height; it is there twice.|Horizontal and vertical are separate: only the vertical one has g.|No air resistance."),
    SCI_FORM("Newton's Second Law", "newton second law force mass acceleration resultant tension lift thrust friction drag rope towing slope weight truck lorry rocket terminal speed", newt_f, newt_e, .calc = newton, .note = "No pull: 0. Friction is against the motion.|A tow rope: use the towed car by itself.", .list = "Newton's 2nd Law"),
    SCI_FORM("Momentum, Collisions", "linear momentum share glider neutron fraction percentage momentum collision collide conservation explosion elastic inelastic recoil trolleys before after conservation momentum", coll_f, coll_e, .calc = collision, .note = "The other way is negative.", .list = "Momentum"),
    SCI_FORM("Impulse and Force", "area golf impulse force change momentum time contact ball bounce rebound bounces impact contact time rate change momentum", imp_f, imp_e, .calc = impulse, .note = "Force=change of momentum/time: the area under a force-time graph is the impulse."),
    SCI_FORM("Kinetic Energy", "mev ev nucleus proton alpha electron emitted kinetic energy momentum speed mass vehicle", ke_f, ke_e, .calc = moving),
    SCI_FORM("Energy Conservation", "gymnast swing conservation energy potential kinetic height falls slides roller speed bottom gravitational friction acrobat", cons_f, cons_e, .calc = conserve, .list = "Energy Conserved"),
    SCI_FORM("Work and Efficiency", "power efficient crane car engine work done power efficiency force distance motor lifts useful energy", work_f, work_e, .note = "W=Fs cos " th_ ", P=Fv.", .list = "Work, Efficiency"),
};
static sci_form_t const mater[] = {
    SCI_FORM("Density", "volume density mass volume cylinder wire sphere cuboid weight length", dens_f, dens_e),
    SCI_FORM("Pressure", "pressure force area depth liquid column", pres_f, pres_e),
    SCI_FORM("Springs: Hooke's Law", "elastic limit proportionality hooke law spring stiffness constant extension elastic strain energy stored force series parallel spring constant", hook_f, hook_e, .calc = springs, .note = "Up to the limit of proportionality.", .list = "Hooke's Law"),
    SCI_FORM("Young Modulus", "young modulus stress strain tensile extension wire breaking elastic energy cross section sectional area brittle tuning peg stress strain graph", young_f, young_e, .note = "E=stress/strain; the gradient of stress against strain."),
    SCI_FORM("Two Wires, One Bar", "two wires different metal steel aluminium brass bar beam level horizontal young modulus same extension share", bar_f, bar_e, .calc = bar, .note = "The two wires are equally long at first.|A load in kg is its mass."),
};
static sci_form_t const elect[] = {
    SCI_FORM("Current, V, R, Power", "charge resistance voltage current ohm law electrical power kw h kilowatt hour dissipates dissipated mosfet battery amp ampere current charge voltage pd potential difference resistance power energy ohm electrons per second kwh lamp heater number electrons electrical energy ion carriers", cur_f, cur_e, .list = "I, V, R and Power"),
    SCI_FORM("Resistivity", "metre per resistivity resistance wire length diameter cross section area gradient superconductor critical temperature coil wire turns wound diameter wire length wire turns wire", rho_f, rho_e, .calc = wire_r, .note = "A graph of R against L has gradient " rh_ "/A."),
    SCI_FORM("Resistors Together", "resistors series parallel total combined resistance circuit combination total resistance", resi_f, NULL, .calc = resistors, .grid = &resi_g, .note = "Do a parallel part first, then use its total in the series part."),
    SCI_FORM("Potential Divider", "internal change light potential divider output voltage thermistor ldr sensor variable resistor potentiometer light dependent resistor", div_f, div_e, .calc = divider, .note = "Something across R" s2_ ": first combine it with R" s2_ " (Resistors Together)."),
    SCI_FORM("Thermistor: B, R, T", "thermistor constant resistance temperature exponential ntc initial", therm_f, therm_e, .note = "R=R" s0_ "e^(B(1/T-1/T" s0_ ")), T in kelvin.", .list = "Thermistor"),
    SCI_FORM("EMF, Internal R", "emf internal resistance terminal pd lost volts battery cell cells electromotive force cells parallel", emf_f, emf_e, .calc = emf, .note = "V against I: the gradient is -r, the intercept is the emf."),
    SCI_FORM("EMF: Two Readings", "emf internal resistance two readings voltmeter ammeter switch", emf2_f, emf2_e),
    SCI_FORM("Resistor for an LED", "led zener diode series protective resistor limit current light emitting internal resistance", serr_f, serr_e, .calc = led, .list = "LED Resistor"),
};
static sci_form_t const circular[] = {
    SCI_FORM("Circular Motion", "drum wheel rotates rotating satellite circular motion centripetal force acceleration angular speed revolution turntable radius radian", circ_f, circ_e, .note = "a=v\xe5\xc2/r=" om_ "\xe5\xc2r, towards the centre."),
    SCI_FORM("Banked, Vertical", "gymnast swing banked road bend vertical circle loop conical pendulum bridge hill reaction tension top bottom", bank_f, bank_e, .calc = banked, .note = "A banked road: the speed that needs no friction."),
    SCI_FORM("SHM", "angular frequency amplitude shm simple harmonic motion oscillation amplitude maximum speed acceleration displacement period energy", shm_f, shm_e, .calc = shm, .note = "x=A cos " om_ "t, a=-" om_ "\xe5\xc2x.|Speed is greatest in the middle, acceleration at the ends."),
    SCI_FORM("Pendulum and Spring", "floating bobs maximum acceleration simple pendulum mass spring period time oscillations frequency length stiffness natural frequency resonance mass spring system", pend_f, pend_e, .note = "Small swings only.", .list = "Pendulum, Spring"),
};
static sci_form_t const thermal[] = {
    SCI_FORM("Heating, Melting", "temperature rise internal energy oven dehumidifier condenses specific heat capacity latent heat fusion vaporisation temperature energy melting boiling heater power steam ice water", heat_f, heat_e, .calc = heating, .note = "Mass each second: for a continuous flow."),
    SCI_FORM("Mixing Hot and Cold", "mixing mixture final temperature specific heat capacity block water hot cold thermal equilibrium", mixh_f, mixh_e, .calc = mix_heat, .list = "Mix Hot and Cold"),
    SCI_FORM("Ideal Gas", "boltzmann constant avogadro molar mass molecular mass number molecules ideal gas law pressure volume temperature moles molecules density pv nrt nkt boltzmann molar", gas_f, gas_e, .note = "Gas let in or out, same volume and temperature: fill in both pressures; the change of mass gives the molar mass."),
    SCI_FORM("Gas Before and After", "absolute zero gas law boyle charles pressure volume temperature before after compressed expands heated charles law pressure law", gas2_f, gas2_e, .note = "The same gas, none lost.", .list = "Gas: Before, After"),
    SCI_FORM("Speed of Molecules", "oven hot kinetic theory rms root mean square speed molecules atoms mean kinetic energy internal temperature gas crms brownian motion average molecular", kin_f, kin_e, .note = "Ek=3kT/2: the same for every gas at one temperature."),
};
static sci_form_t const fields[] = {
    SCI_FORM("Gravity: Force, g, V", "gravitational constant sun earth moon gravitational field strength force newton law potential escape velocity planet mass radius surface gravitational force newton law gravitation", grav_f, grav_e, .calc = with_body, .arg = 1, .note = "g=GM/r\xe5\xc2, V=-GM/r. r is from the centre.", .list = "Gravity: F, g, V"),
    SCI_FORM("Moving in a Field", "equipotential surface spacecraft probe space speed isolated uniform equipotentials work done moving potential difference change energy equipotential gravitational electric charge mass gravitational potential difference work done moving mass", move_f, move_e, .calc = move, .note = "V in J kg" S_1 " or in volts.|W=m" D_ "V or q" D_ "V."),
    SCI_FORM("Orbits, Satellites", "low orbit orbits satellite period geostationary radius speed planet moon kepler energy height geosynchronous total energy satellite", orb_f, orb_e, .calc = with_body, .arg = 0, .note = "Geostationary: 24 h, above the equator."),
    SCI_FORM("Two Orbits Compared", "kepler orbit orbits period radius moons planets compare law kepler third law", kep_f, kep_e, .note = "T\xe5\xc2/r\xe5\xc3 is the same round one mass.", .list = "Compare Orbits"),
    SCI_FORM("Zero Field Point", "resultant electric field strength zero neutral null point between masses charges field potential neutral point", null_f, NULL, .calc = null_point),
    SCI_FORM("Point Charges", "radial field permittivity free space electrostatic protons gravitational ratio coulomb law force charges electric field strength potential point sphere energy repulsion", coul_f, coul_e, .calc = coulomb, .note = "A charged sphere: from outside, all its charge is at its centre."),
    SCI_FORM("Closest Approach", "closest approach alpha particle nucleus rutherford scattering distance alpha scattering distance closest approach", near_f, near_e, .calc = closest),
    SCI_FORM("Uniform Field", "gradient potential uniform electric field parallel plates voltage force electron accelerated speed electronvolt field between plates", unif_f, unif_e, .calc = uniform, .note = "E=V/d, W=QV."),
    SCI_FORM("Deflected by Plates", "deflection deflected electron beam parallel plates path parabola electric field sideways", defl_f, defl_e, .calc = deflect, .list = "Deflect by Plates"),
};
static sci_form_t const capac[] = {
    SCI_FORM("Capacitor: Q, V, E", "mica dielectric inserted isolated disconnected difference capacitor capacitance charge voltage energy stored constant current", cap_f, cap_e),
    SCI_FORM("Plate Capacitor", "dielectric constant mica plates variable semicircular parallel plate capacitor dielectric relative permittivity area separation", plate_f, plate_e),
    SCI_FORM("Capacitor Discharge", "capacitor discharge charging time constant resistor exponential rc decay half halve", rc_f, rc_e, .calc = rc_curve, .note = "After one time constant 37 % is left, or it is 63 % charged.", .list = "RC Discharge"),
};
static sci_form_t const magnet[] = {
    SCI_FORM("Force on a Wire", "tesla force wire current magnetic field flux density bil length conductor supports left hand rule top pan balance force current carrying wire", bil_f, bil_e, .calc = wire_force),
    SCI_FORM("Charge in a Field", "proton speed cyclotron dees gap times crosses charge moving magnetic field circular path radius cyclotron mass spectrometer ion bqv particle force moving charge", bqv_f, bqv_e, .calc = slow_eqs),
    SCI_FORM("Velocity Selector", "velocity selector crossed electric magnetic fields undeflected straight ions", sel_f, sel_e, .calc = selector),
    SCI_FORM("Flux and Linkage", "search coil magnetic flux linkage coil turns area angle weber", flux_f, flux_e, .calc = flux, .note = "The angle is from the normal to the coil. Given to its plane: 90" DG "-it."),
    SCI_FORM("Induced EMF", "rod falls earth search coil gradient induced emf induction faraday lenz law rate change flux coil moving wire conductor wing electromagnetic induction", far_f, far_e, .calc = induced, .note = "Turned over: the flux changes from B to -B."),
    SCI_FORM("Rotating Coil", "rotating coil generator alternator emf peak frequency flux linkage dynamo", coil_f, coil_e, .calc = coil, .note = ep_ "=BAN" om_ " sin " om_ "t. The emf is 0 when the linkage is greatest."),
    SCI_FORM("AC: rms, Oscilloscope", "mains phase difference two signals ac alternating rms root mean square peak voltage current oscilloscope time base gain division trace power", ac_f, ac_e, .calc = ac, .list = "AC, Oscilloscope"),
    SCI_FORM("Transformer", "turns ratio eddy mains transformer turns primary secondary voltage current efficiency step step up transformer transformer efficiency", tran_f, tran_e),
    SCI_FORM("Power Lines", "transmission power line grid cable loss efficiency transformers current power loss transmission electrical power", line_f, line_e, .calc = power_line, .note = "Delivered=(sent-lost)" S_X "each efficiency."),
};
static sci_form_t const nuclear[] = {
    SCI_FORM("Half-Life and Decay", "carbon dating tritium count particles gradient percent radioactive decay half life constant exponential nuclei remaining activity mass time dating radioactive dating", half_f, half_e, .calc = half_life, .note = "Take the background off a count rate first.", .list = "Half-Life, Decay"),
    SCI_FORM("Activity", "tritium pellet particles activity becquerel nuclei decay constant half life mass source power sample", act_f, act_e, .note = "A=" la_ "N, N=m" S_X "NA/M."),
    SCI_FORM("Count Rate, Dead Time", "background radiation count rate counts counter background corrected geiger detector dead time radioactive source minutes background count corrected count rate", count_f, count_e, .calc = counts, .note = "Several runs: add the counts (90+117+102) and the times.|Dead time: after each count the detector misses what comes.", .list = "Count Rate"),
    SCI_FORM("Inverse Square Law", "intensity gamma radiation light lamp photons area lux inverse square law gamma intensity distance source count rate sound background", inv_f, inv_e, .calc = inverse_sq),
    SCI_FORM("Nuclear Radius", "gold nuclear radius nucleus density nucleon number", nrad_f, nrad_e, .note = "R=R" s0_ "A^(1/3)."),
    SCI_FORM("Binding Energy", "atomic mass unit mev binding energy mass defect difference nucleon nucleus per", bind_f, bind_e, .calc = binding, .note = "1 u is 931.5 MeV."),
    SCI_FORM("Energy of a Reaction", "mev tritium deuterium helium energy released fission fusion reaction mass difference defect decay nuclear", reac_f, NULL, .calc = reaction, .grid = &reac_g, .note = "OK on Side changes it. One kind of particle in a row.|Don't mix masses of nuclei and of atoms.|Binding energies: of the whole nucleus; a free neutron or proton is 0.", .list = "Reaction Energy"),
    SCI_FORM("E=mc\xe5\xc2", "kw h kwh kilowatt wood pellets pellet burnt burning lost mev mass energy equivalence einstein power reactor fuel sun converted fission events second mass lost", emc_f, emc_e),
};
static sci_form_t const astro[] = {
    SCI_FORM("Telescope", "planet image unaided telescope refracting astronomical magnification angular focal length objective eyepiece normal adjustment lens", tele_f, tele_e),
    SCI_FORM("Telescope Resolution", "rayleigh criterion resolution resolve angular minimum collecting power aperture diameter telescope cassegrain minimum angular resolution resolving power", reso_f, reso_e, .note = "Collecting power goes as diameter\xe5\xc2.", .list = "Resolution"),
    SCI_FORM("Magnitude, Distance", "supernova type 1a naked eye galaxy brightest apparent absolute magnitude distance parsec star light year standard candle hipparcos scale", magn_f, NULL, .calc = magnitude, .note = "Brighter stars have lower magnitudes.", .list = "Magnitude"),
    SCI_FORM("Parallax", "parallax parsec angle distance star months orbit arc second astronomical unit", para_f, para_e, .note = "The Earth's distance from the Sun is the base: 1 pc has 1 second of arc.|In 6 months the star's direction changes by twice the parallax."),
    SCI_FORM("Brightness of Stars", "brightness magnitude ratio brighter dimmer star intensity", brig_f, brig_e, .list = "Star Brightness"),
    SCI_FORM("Star: Wien and Stefan", "wien stefan law star black body temperature power output luminosity radius peak wavelength power output star wien displacement law", star_f, star_e, .list = "Wien and Stefan"),
    SCI_FORM("Two Stars Compared", "planet orbit intensity same stefan compare stars ratio power radius temperature sun", star2_f, star2_e),
    SCI_FORM("Doppler, Red Shift", "doppler effect red blue shift wavelength spectral line speed galaxy recession", dopp_f, dopp_e, .calc = doppler),
    SCI_FORM("Hubble's Law", "supernova hubble law constant galaxy distance recession speed age universe quasar red shift big bang expansion universe", hubb_f, hubb_e, .calc = hubble),
    SCI_FORM("Binary Star's Orbit", "binary stars orbital speed doppler eclipsing exoplanet radial velocity", bina_f, bina_e, .list = "Binary Star"),
    SCI_FORM("Black Hole", "light escape black hole schwarzschild event horizon radius density mass", hole_f, hole_e),
};
static sci_form_t const medic[] = {
    SCI_FORM("Lens Equation", "magnification real image lens equation focal length power dioptre object image distance magnification converging diverging", lens_f, lens_e, .calc = lens),
    SCI_FORM("Glasses for an Eye", "spectacles diopters myopia hypermetropia far near point correcting lens defect eye sight power spectacles", eye_f, eye_e, .calc = eye),
    SCI_FORM("Sound Level in dB", "dba scale intensity level decibel decibels sound threshold hearing loudness db", db_f, db_e, .note = "10 times the intensity is 10 dB more."),
    SCI_FORM("Ultrasound Reflection", "ultrasound acoustic impedance reflected transmitted intensity boundary tissue gel intensity reflection coefficient", refl_f, refl_e, .calc = reflect, .list = "Acoustic Impedance"),
    SCI_FORM("Ultrasound Scan", "ultrasound scan pulse echo depth time resolution wavelength", scan_f, scan_e),
    SCI_FORM("X-ray Absorption", "xray ray absorption attenuation coefficient linear mass half value thickness", xatt_f, xatt_e, .calc = attenuate),
    SCI_FORM("X-ray Tube", "xray ray tube maximum photon energy minimum wavelength anode voltage", tube_f, tube_e),
    SCI_FORM("Effective Half-Life", "effective biological physical half life tracer", teff_f, teff_e, .calc = effective, .list = "Half-Life in Body"),
};
static sci_form_t const engin[] = {
    SCI_FORM("Angular Acceleration", "angular velocity displacement deceleration speed friction yo-yo stops angular acceleration rotational motion flywheel revolutions torque moment inertia uniform angular displacement", spin_f, suvat_e, .calc = suvat, .arg = 1, .list = "Angular Motion"),
    SCI_FORM("Rotational Energy", "angular momentum speed gymnast rotational kinetic energy flywheel moment inertia angular momentum torque work power changes skater retracted arms energy stored flywheel rotational dynamics", spine_f, spine_e, .calc = spins),
    SCI_FORM("Falling and Spinning", "yo-yo yoyo falling rolling rolls slope spinning rotational linear kinetic energy cylinder string unwinds axle moment inertia", roll_f, roll_e, .calc = rolls, .list = "Falling, Spinning"),
    SCI_FORM("Angular Impulse", "speed angular impulse momentum change torque time", aimp_f, aimp_e),
    SCI_FORM("Moment of Inertia", "moment inertia point masses sum axis", iner_f, NULL, .calc = inertia, .grid = &iner_g),
    SCI_FORM("Joined Flywheels", "speed gymnast conservation angular momentum clutch shafts flywheels skater common speed", clut_f, clut_e, .note = "One that turns the other way is negative."),
    SCI_FORM("First Law, W=p" D_ "V", "law pv thermodynamics internal energy work done gas heating constant pressure expansion isobaric", first_f, first_e),
    SCI_FORM("Adiabatic, Isothermal", "adiabatic change adiabatic isothermal compression ratio expansion gamma gas pressure volume", adia_f, adia_e, .note = ga_ ": 1.4 for air, 1.67 for helium and argon.|T is in kelvin in the working.", .list = "Isotherm, Adiabat"),
    SCI_FORM("Engine Power", "biogas crankshaft indicator diagram stirling engine indicated brake friction input power calorific value fuel flow thermal mechanical overall efficiency cylinder four stroke brake power friction power", engi_f, engi_e, .calc = engine, .note = "A four-stroke engine has one cycle in two turns; a two-stroke or a Stirling engine one in each.|Area of the loop: Area Under a Graph."),
    SCI_FORM("Heat Engine, COP", "reverse ideal heat engine efficiency maximum theoretical cop coefficient performance refrigerator pump second law second law thermodynamics", eff_f, eff_e, .calc = efficiency),
};
static sci_form_t const turning[] = {
    SCI_FORM("Electron's e/m", "specific charge electron thomson cathode rays fine beam thermionic emission", em_f, em_e, .calc = e_over_m),
    SCI_FORM("Millikan's Oil Drop", "millikan oil drop droplet charge stokes law viscosity terminal speed radius viscous drag quantisation", mill_f, mill_e, .calc = millikan, .list = "Millikan Oil Drop"),
    SCI_FORM("Relativity", "muon decay bertozzi detectors beam halflife special relativity time dilation length contraction muon proper rest energy kinetic relativistic mass", rela_f, rela_e, .calc = relativity, .note = "Proper time: on the moving clock. Proper length: at rest with the object."),
    SCI_FORM("Speed of Light", "fizeau maxwell permeability permittivity electromagnetic waves theory speed light toothed wheel mirror free space", fize_f, fize_e, .calc = light),
};
static sci_form_t const electro[] = {
    SCI_FORM("Op-Amp", "gain bandwidth voltage gain feedback resistor photodiode operational amplifier op amp opamp inverting non summing difference gain feedback comparator output open loop product", amp_f, amp_e, .calc = op_amp),
    SCI_FORM("Pulses: Rate, Duty", "pulse pulses duty cycle mark space heart rate beats minute ecg astable clock square wave frequency period on off clock frequency mark space ratio", puls_f, puls_e, .note = "Duty cycle: the time on, in % of the period.|Read the times from the trace: divisions" S_X "time base."),
    SCI_FORM("LC Filter, Q Factor", "inductance resonant resonance frequency lc filter tuned circuit inductor capacitor bandwidth q factor radio", lc_f, lc_e, .calc = tuned, .note = "fB is the width at half the greatest energy: 0.71 of the greatest voltage.", .list = "LC Filter, Q"),
    SCI_FORM("Digital Sampling", "kilobytes bytes text message characters transmit sampling rate bits quantisation levels pcm bit rate digital audio file size channels pulse code modulation bits per sample digital signal", pcm_f, pcm_e, .calc = pcm),
    SCI_FORM("AM and FM Bandwidth", "carrier wave bandwidth am fm amplitude frequency modulation carrier stations deviation", mod_f, mod_e, .calc = bandwidth, .list = "AM, FM Bandwidth"),
};
static sci_group_t const groups[] = {
    SCI_GROUP("Measurements", measure), SCI_GROUP("Particles and Quantum", quantum, .list = "Particles, Quantum"), SCI_GROUP("Waves and Optics", waves), SCI_GROUP("Mechanics", mechan), SCI_GROUP("Materials", mater), SCI_GROUP("Electricity", elect),
    SCI_GROUP("Circular Motion, SHM", circular, .list = "Circular and SHM"), SCI_GROUP("Thermal Physics", thermal), SCI_GROUP("Gravity, Electric Fields", fields, .list = "Gravity, E Fields"), SCI_GROUP("Capacitors", capac), SCI_GROUP("Magnetic Fields, AC", magnet, .list = "Magnetism, AC"), SCI_GROUP("Nuclear Physics", nuclear),
    SCI_GROUP("Astrophysics", astro), SCI_GROUP("Medical Physics", medic), SCI_GROUP("Engineering", engin), SCI_GROUP("Turning Points", turning), SCI_GROUP("Electronics", electro),
};
sci_subject_t const sci_phys = { "Physics", groups, N_(groups) };
SCI_KEEP(sci_phys);
