/* V200PY129: what Python's random has and MicroPython's does not: shuffle, sample, choices, gauss, normalvariate.
   Included by extmod/modrandom.c; the rows of its table at the end. */

static mp_obj_t listed(mp_obj_t o) { return mp_call_function_1(MP_OBJ_FROM_PTR(&mp_type_list), o); }
static void mix(mp_obj_t *v, size_t len, size_t n)      /* the first n of a shuffle */
{
    for(size_t i = 0; i < n && i + 1 < len; i++) {
        size_t j = i + yasmarang_randbelow((uint32_t)(len - i));
        mp_obj_t t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
}
static mp_obj_t rm_shuffle(mp_obj_t l)
{
    size_t n;
    mp_obj_t *v;
    if(!mp_obj_is_type(l, &mp_type_list)) mp_raise_TypeError(MP_ERROR_TEXT("shuffle() needs a list"));
    mp_obj_get_array(l, &n, &v);
    mix(v, n, n);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(rm_shuffle_obj, rm_shuffle);
static mp_obj_t rm_sample(mp_obj_t from, mp_obj_t ko)
{
    size_t n;
    mp_obj_t *v, l = listed(from);
    mp_int_t k = mp_obj_get_int(ko);
    mp_obj_get_array(l, &n, &v);
    if(k < 0 || (size_t)k > n) mp_raise_ValueError(MP_ERROR_TEXT("Sample larger than population or is negative"));
    mix(v, n, k);
    return mp_obj_new_list(k, v);
}
static MP_DEFINE_CONST_FUN_OBJ_2(rm_sample_obj, rm_sample);
static mp_obj_t rm_choices(size_t na, mp_obj_t const *a, mp_map_t *kw)
{
    enum { WEIGHTS, K };
    static mp_arg_t const args[] = {
        { MP_QSTR_weights, MP_ARG_OBJ, { .u_rom_obj = MP_ROM_NONE } },
        { MP_QSTR_k, MP_ARG_INT | MP_ARG_KW_ONLY, { .u_int = 1 } },
    };
    mp_arg_val_t v[2];
    mp_arg_parse_all(na - 1, a + 1, kw, 2, args, v);
    size_t n, m;
    mp_obj_t *x, *w = NULL, l = listed(a[0]), out = mp_obj_new_list(0, NULL);
    mp_obj_get_array(l, &n, &x);
    if(!n) mp_raise_type(&mp_type_IndexError);
    double all = 0;
    if(v[WEIGHTS].u_obj != mp_const_none) {
        mp_obj_get_array(v[WEIGHTS].u_obj, &m, &w);
        if(m != n) mp_raise_ValueError(MP_ERROR_TEXT("The number of weights does not match the population"));
        for(size_t i = 0; i < n; i++) all += mp_obj_get_float(w[i]);
        if(!(all > 0)) mp_raise_ValueError(MP_ERROR_TEXT("Total of weights must be greater than zero"));
    }
    for(mp_int_t k = 0; k < v[K].u_int; k++) {
        size_t i = 0;
        if(!w) i = yasmarang_randbelow((uint32_t)n);
        else for(double at = yasmarang_float() * all; i + 1 < n; i++) {
            at -= mp_obj_get_float(w[i]);
            if(at < 0) break;
        }
        mp_obj_list_append(out, x[i]);
    }
    return out;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(rm_choices_obj, 1, rm_choices);
static mp_obj_t rm_gauss(size_t n, mp_obj_t const *a)
{
    double mu = n > 0 ? mp_obj_get_float(a[0]) : 0, sigma = n > 1 ? mp_obj_get_float(a[1]) : 1, u, v, s;
    do {                                        /* (Marsaglia's polar method) */
        u = 2 * yasmarang_float() - 1;
        v = 2 * yasmarang_float() - 1;
        s = u * u + v * v;
    } while(s >= 1 || s == 0);
    return mp_obj_new_float(mu + sigma * u * sqrt(-2 * log(s) / s));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(rm_gauss_obj, 0, 2, rm_gauss);

#define RANDMORE_ROWS \
    { MP_ROM_QSTR(MP_QSTR_shuffle), MP_ROM_PTR(&rm_shuffle_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_sample), MP_ROM_PTR(&rm_sample_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_choices), MP_ROM_PTR(&rm_choices_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_gauss), MP_ROM_PTR(&rm_gauss_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_normalvariate), MP_ROM_PTR(&rm_gauss_obj) },
