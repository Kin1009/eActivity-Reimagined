/* The twins of shortcall.h (not a LATE file; xsi_line0, linef and headf are in x_solve.c, whose pack they read) */
#include <stdarg.h>
#include "shortcall.h"
#undef c_int
#undef c_is
#undef cas_eval
#undef c_rat
#undef isfinite

#define SN(n) int sn##n(char *d, char const *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, n, f, a); va_end(a); return r; }
SN(24) SN(40) SN(64) SN(80) SN(96) SN(120) SN(160) SN(200)
cx c_i(int n) { return (c_int)(n); }
bool c_isi(cx a, int n) { return c_is(a, n); }
bool c_is0(cx a) { return c_is(a, 0); }
double cas_val(cx a) { return cas_eval(a, NULL); }
cx c_ratn(int p, int q) { return c_rat(p, q); }
cx c_times(int n, cx a) { return c_mul(c_int(n), a); }
cx simp_div(cx a, cx b) { return cas_simplify(c_div(a, b)); }
cx simp_sub(cx a, int s, cx v) { return cas_simplify(cas_subst(a, s, v)); }
bool is_fin(double x) { return __builtin_isfinite(x); }
cx mul_sub(cx a, cx b, cx c) { return c_sub(c_mul(a, b), c); }
cx mul_add(cx a, cx b, cx c) { return c_add(c_mul(a, b), c); }
cx mul_div(cx a, cx b, cx c) { return c_div(c_mul(a, b), c); }
cx mul_mul(cx a, cx b, cx c) { return c_mul(c_mul(a, b), c); }
cx c_0(void) { return (c_int)(0); }
cx c_1(void) { return (c_int)(1); }
cx zeros_of(cx e, int s) { return cas_solve(c_rel(R_EQ, e, (c_int)(0)), s); }
