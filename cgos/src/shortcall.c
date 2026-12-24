/* The twins of shortcall.h (not a LATE file; xsi_line0 is in x_solve.c, whose pack it reads) */
#include <stdarg.h>
#include "shortcall.h"
#undef c_int
#undef c_is
#undef cas_eval
#undef c_rat

#define SN(n) int sn##n(char *d, char const *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, n, f, a); va_end(a); return r; }
SN(24) SN(40) SN(64) SN(80) SN(96) SN(120) SN(160) SN(200)
cx c_i(int n) { return c_int(n); }
bool c_isi(cx a, int n) { return c_is(a, n); }
double cas_val(cx a) { return cas_eval(a, NULL); }
cx c_ratn(int p, int q) { return c_rat(p, q); }
cx c_times(int n, cx a) { return c_mul(c_int(n), a); }
cx simp_div(cx a, cx b) { return cas_simplify(c_div(a, b)); }
cx simp_sub(cx a, int s, cx v) { return cas_simplify(cas_subst(a, s, v)); }
