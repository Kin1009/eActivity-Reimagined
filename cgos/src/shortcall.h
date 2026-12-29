/* Shorter calls, for x_solve.c, x_alg.c and x_mech.c (LATE: their code is stored as it is). Include it after every other
   header. The calls are written as always: one with a constant where nearly every call has the same few (a buffer's size,
   a small whole number, false) goes to a twin that takes fewer arguments, 2 to 8 bytes less a call. A call that does not fit
   goes to the function itself. Not worth it in a smaller file: each name costs 4 bytes in every function that calls it. */
#ifndef SHORTCALL_H
#define SHORTCALL_H
#include <stdio.h>
#include "x_solve_in.h"

#define SC_SN(n) int sn##n(char *d, char const *f, ...) __attribute__((format(printf, 2, 3)))
SC_SN(24); SC_SN(40); SC_SN(64); SC_SN(80); SC_SN(96); SC_SN(120); SC_SN(160); SC_SN(200);
cx c_i(int n), c_0(void), c_1(void);
bool c_isi(cx a, int n), c_is0(cx a);
double cas_val(cx a);
void xsi_line0(char const *t);
cx c_times(int n, cx a), simp_div(cx a, cx b), simp_sub(cx a, int s, cx v), c_ratn(int p, int q), zeros_of(cx e, int s);      /* n a; a/b, a at s = v, simplified; e = 0 for s */
bool fail_m(char const *why, int field), fail_v(char const *why, int field), fail_r(char const *why, int field), fail_s(char const *why, int field);
void work_t(char const *t, cx const *ref, int n);
cx mul_sub(cx a, cx b, cx c), mul_add(cx a, cx b, cx c), mul_div(cx a, cx b, cx c), mul_mul(cx a, cx b, cx c);     /* ab-c, ab+c, ab/c, abc */
void linef(char const *f, ...) __attribute__((format(printf, 1, 2)));     /* line() and head() of a printed text */
void headf(char const *f, ...) __attribute__((format(printf, 1, 2)));
__attribute__((const)) bool is_fin(double x);          /* isfinite, which is longer written out than called */

#pragma GCC diagnostic ignored "-Waddress"              /* (cas_eval(a, sv): sv is an array) */
#define SC_IS(n, k) (__builtin_constant_p(n) && (n) == (k))
#define SC_SMALL(n) (__builtin_constant_p(n) && (n) + 128ull < 256)       /* -128 to 127 */
#define snprintf(d, n, ...) \
    (SC_IS(n, 200) ? sn200(d, __VA_ARGS__) : SC_IS(n, 80) ? sn80(d, __VA_ARGS__) : SC_IS(n, 120) ? sn120(d, __VA_ARGS__) \
     : SC_IS(n, 160) ? sn160(d, __VA_ARGS__) : SC_IS(n, 40) ? sn40(d, __VA_ARGS__) : SC_IS(n, 24) ? sn24(d, __VA_ARGS__) \
     : SC_IS(n, 64) ? sn64(d, __VA_ARGS__) : SC_IS(n, 96) ? sn96(d, __VA_ARGS__) : (snprintf)(d, n, __VA_ARGS__))
#define c_int(n) (SC_IS(n, 0) ? c_0() : SC_IS(n, 1) ? c_1() : sizeof(n) <= sizeof(int) ? c_i((int)(n)) : (c_int)(n))
#define c_is(a, n) (SC_IS(n, 0) ? c_is0(a) : SC_SMALL(n) ? c_isi(a, (int)(n)) : (c_is)(a, n))
#define cas_eval(a, v) (__builtin_constant_p(!(v)) && !(v) ? cas_val(a) : (cas_eval)(a, v))
#define c_rat(p, q) (SC_SMALL(p) && SC_SMALL(q) ? c_ratn((int)(p), (int)(q)) : (c_rat)(p, q))
#undef num
#undef line
#define num(v, s, o, n) (__builtin_constant_p(n) && (n) >= 24 ? nb(v, s, o) : xsi_num(v, s, o, n))     /* (no number is longer than nb's 24) */
#define line(t, b) (SC_IS(b, 0) ? xsi_line0(t) : xsi_line(t, b))
#define SC_STR(a, b) (__builtin_constant_p(__builtin_strcmp(a, b)) && !__builtin_strcmp(a, b))
#undef fail
#define fail(t, w, f) ({ SC_STR(t, "Math ERROR") ? fail_m(w, f) : SC_STR(t, "Missing Value") ? fail_v(w, f) : SC_STR(t, "Range ERROR") ? fail_r(w, f) \
                         : SC_STR(t, "Syntax ERROR") ? fail_s(w, f) : xsi_fail(t, w, f); })
#define cas_work_text(l, t, ...) (SC_STR(l, "") ? work_t(t, __VA_ARGS__) : (cas_work_text)(l, t, __VA_ARGS__))
#undef fabs
#define fabs(x) __builtin_fabs(x)                       /* (its sign bit: shorter than the call) */
#undef isfinite
#define isfinite(x) is_fin(x)
#endif
