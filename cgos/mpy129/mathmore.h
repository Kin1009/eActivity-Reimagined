/* V200PY129: what Python's math has and MicroPython's does not: gcd, lcm, comb, perm, prod, fsum, hypot, dist, cbrt.
   Included by py/modmath.c; the rows of its table at the end. */

#define TIMES(a, b) mp_binary_op(MP_BINARY_OP_MULTIPLY, a, b)
#define OVER(a, b) mp_binary_op(MP_BINARY_OP_FLOOR_DIVIDE, a, b)
static mp_obj_t whole(mp_obj_t o)
{
    if(!mp_obj_is_int(o) && !mp_obj_is_bool(o))
        mp_raise_msg_varg(&mp_type_TypeError, MP_ERROR_TEXT("'%s' object cannot be interpreted as an integer"), mp_obj_get_type_str(o));
    return mp_unary_op(MP_UNARY_OP_POSITIVE, o);
}
static mp_obj_t gcd2(mp_obj_t a, mp_obj_t b)
{
    while(mp_obj_is_true(b)) {
        mp_obj_t r = mp_binary_op(MP_BINARY_OP_MODULO, a, b);
        a = b;
        b = r;
    }
    return mp_unary_op(MP_UNARY_OP_ABS, a);
}
static mp_obj_t mm_gcd(size_t n, mp_obj_t const *a)
{
    mp_obj_t g = MP_OBJ_NEW_SMALL_INT(0);
    for(size_t i = 0; i < n; i++) g = gcd2(g, whole(a[i]));
    return g;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(mm_gcd_obj, 0, mm_gcd);
static mp_obj_t mm_lcm(size_t n, mp_obj_t const *a)
{
    mp_obj_t l = MP_OBJ_NEW_SMALL_INT(1);
    for(size_t i = 0; i < n; i++) {
        mp_obj_t x = whole(a[i]);
        l = mp_obj_is_true(x) ? mp_unary_op(MP_UNARY_OP_ABS, TIMES(OVER(l, gcd2(l, x)), x)) : MP_OBJ_NEW_SMALL_INT(0);
        if(!mp_obj_is_true(l)) return l;
    }
    return l;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(mm_lcm_obj, 0, mm_lcm);

static mp_obj_t choose(mp_obj_t no, mp_obj_t ko, bool comb)
{
    mp_int_t n = mp_obj_get_int(whole(no)), k = mp_obj_get_int(whole(ko));
    if(n < 0 || k < 0) mp_raise_ValueError(n < 0 ? MP_ERROR_TEXT("n must be a non-negative integer") : MP_ERROR_TEXT("k must be a non-negative integer"));
    if(k > n) return MP_OBJ_NEW_SMALL_INT(0);
    if(comb && k > n - k) k = n - k;
    mp_obj_t r = MP_OBJ_NEW_SMALL_INT(1);
    for(mp_int_t i = 0; i < k; i++) {
        r = TIMES(r, mp_obj_new_int(n - i));
        if(comb) r = OVER(r, mp_obj_new_int(i + 1));
    }
    return r;
}
static mp_obj_t mm_comb(mp_obj_t n, mp_obj_t k) { return choose(n, k, true); }
static MP_DEFINE_CONST_FUN_OBJ_2(mm_comb_obj, mm_comb);
static mp_obj_t mm_perm(size_t n, mp_obj_t const *a) { return choose(a[0], n > 1 && a[1] != mp_const_none ? a[1] : a[0], false); }
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(mm_perm_obj, 1, 2, mm_perm);

static mp_obj_t mm_prod(size_t n, mp_obj_t const *a, mp_map_t *kw)
{
    mp_map_elem_t *s = mp_map_lookup(kw, MP_OBJ_NEW_QSTR(MP_QSTR_start), MP_MAP_LOOKUP);
    mp_obj_t r = s ? s->value : MP_OBJ_NEW_SMALL_INT(1), it = mp_getiter(a[0], NULL), x;
    while((x = mp_iternext(it)) != MP_OBJ_STOP_ITERATION) r = TIMES(r, x);
    return r;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(mm_prod_obj, 1, mm_prod);

/* Shewchuk's partial sums, as Python's: only the last step rounds */
static mp_obj_t mm_fsum(mp_obj_t o)
{
    double p[64];
    int n = 0;
    mp_obj_t it = mp_getiter(o, NULL), e;
    double odd = 0;                             /* (an inf or a nan) */
    while((e = mp_iternext(it)) != MP_OBJ_STOP_ITERATION) {
        volatile double x = mp_obj_get_float(e), h, l;
        if(!isfinite(x)) { odd += x; continue; }
        int i = 0;
        for(int j = 0; j < n; j++) {
            double y = p[j];
            if(fabs(x) < fabs(y)) { double t = x; x = y; y = t; }
            h = x + y;
            l = h - x;
            l = y - l;
            if(l != 0) p[i++] = l;
            x = h;
        }
        n = i;
        if(n < 64) p[n++] = x;
    }
    if(odd != 0) return mp_obj_new_float(odd);
    volatile double h = 0, l = 0, x, y;
    if(n) {
        h = p[--n];
        while(n) {
            x = h;
            y = p[--n];
            h = x + y;
            l = h - x;
            l = y - l;
            if(l != 0) break;
        }
        if(n && ((l < 0 && p[n - 1] < 0) || (l > 0 && p[n - 1] > 0))) {
            y = l * 2;
            x = h + y;
            if(y == x - h) h = x;
        }
    }
    return mp_obj_new_float(h);
}
static MP_DEFINE_CONST_FUN_OBJ_1(mm_fsum_obj, mm_fsum);

static double length(size_t n, mp_obj_t const *a, mp_obj_t const *b)
{
    double m = 0, s = 0;
    for(int turn = 0; turn < 2; turn++) for(size_t i = 0; i < n; i++) {
        double x = fabs(mp_obj_get_float(a[i]) - (b ? mp_obj_get_float(b[i]) : 0));
        if(!turn) { if(!(x <= m)) m = x; }
        else if(m > 0 && isfinite(m)) s += x / m * (x / m);
    }
    if(n == 2 && !b) return hypot(mp_obj_get_float(a[0]), mp_obj_get_float(a[1]));
    return m > 0 && isfinite(m) ? m * sqrt(s) : m;
}
static mp_obj_t mm_hypot(size_t n, mp_obj_t const *a) { return mp_obj_new_float(length(n, a, NULL)); }
static MP_DEFINE_CONST_FUN_OBJ_VAR(mm_hypot_obj, 0, mm_hypot);
static mp_obj_t mm_dist(mp_obj_t p, mp_obj_t q)
{
    size_t n, m;
    mp_obj_t *a, *b;
    mp_obj_get_array(p, &n, &a);
    mp_obj_get_array(q, &m, &b);
    if(n != m) mp_raise_ValueError(MP_ERROR_TEXT("both points must have the same number of dimensions"));
    if(n == 2) return mp_obj_new_float(hypot(mp_obj_get_float(a[0]) - mp_obj_get_float(b[0]), mp_obj_get_float(a[1]) - mp_obj_get_float(b[1])));
    return mp_obj_new_float(length(n, a, b));
}
static MP_DEFINE_CONST_FUN_OBJ_2(mm_dist_obj, mm_dist);
static mp_obj_t mm_cbrt(mp_obj_t x) { return mp_obj_new_float(cbrt(mp_obj_get_float(x))); }
static MP_DEFINE_CONST_FUN_OBJ_1(mm_cbrt_obj, mm_cbrt);

#define MATHMORE_ROWS \
    { MP_ROM_QSTR(MP_QSTR_gcd), MP_ROM_PTR(&mm_gcd_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_lcm), MP_ROM_PTR(&mm_lcm_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_comb), MP_ROM_PTR(&mm_comb_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_perm), MP_ROM_PTR(&mm_perm_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_prod), MP_ROM_PTR(&mm_prod_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_fsum), MP_ROM_PTR(&mm_fsum_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_hypot), MP_ROM_PTR(&mm_hypot_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_dist), MP_ROM_PTR(&mm_dist_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_cbrt), MP_ROM_PTR(&mm_cbrt_obj) },
