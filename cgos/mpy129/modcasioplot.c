/* V110PYTHON: Casio's own module casioplot, as the manual (Python App, "casioplot Module") and OS 02.20 have it:
   the 384 x 192 drawing screen. */
#include "py/runtime.h"
#include "../mpy/mpy.h"

static mp_obj_t cp_show(void) { mpy_draw_show(); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(cp_show_obj, cp_show);
static mp_obj_t cp_clear(void) { mpy_draw_clear(); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(cp_clear_obj, cp_clear);
static mp_obj_t cp_getkey(void) { int k = mpy_draw_key(); return k ? MP_OBJ_NEW_SMALL_INT(k) : mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(cp_getkey_obj, cp_getkey);

/* (cgemu: 0-255 each, what is outside cut to that; a tuple of another length is a TypeError with no words) */
static int part(mp_obj_t o) { int v = mp_obj_get_int(o); return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint16_t colour_of(mp_obj_t o)
{
    mp_obj_t *v;
    size_t n;
    mp_obj_get_array(o, &n, &v);
    if(n != 3) mp_raise_TypeError(MP_ERROR_TEXT("a colour is (red, green, blue)"));
    int r = part(v[0]), g = part(v[1]), b = part(v[2]);
    return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | ((b & 0xf8) >> 3);
}
static mp_obj_t cp_set_pixel(size_t n, mp_obj_t const *a)
{
    int x = mp_obj_get_int(a[0]), y = mp_obj_get_int(a[1]);
    mpy_draw_pixel(x, y, n > 2 ? colour_of(a[2]) : 0);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(cp_set_pixel_obj, 2, 3, cp_set_pixel);
static mp_obj_t cp_get_pixel(mp_obj_t xo, mp_obj_t yo)
{
    int c = mpy_draw_get(mp_obj_get_int(xo), mp_obj_get_int(yo));
    if(c < 0) return mp_const_none;
    if(c == 0xffff) {           /* (cgemu: white reads as 255s, any other colour as its 5, 6 and 5 bits) */
        mp_obj_t w[3] = { MP_OBJ_NEW_SMALL_INT(255), MP_OBJ_NEW_SMALL_INT(255), MP_OBJ_NEW_SMALL_INT(255) };
        return mp_obj_new_tuple(3, w);
    }
    mp_obj_t t[3] = { MP_OBJ_NEW_SMALL_INT((c >> 8) & 0xf8), MP_OBJ_NEW_SMALL_INT((c >> 3) & 0xfc), MP_OBJ_NEW_SMALL_INT((c << 3) & 0xf8) };
    return mp_obj_new_tuple(3, t);
}
static MP_DEFINE_CONST_FUN_OBJ_2(cp_get_pixel_obj, cp_get_pixel);
static mp_obj_t cp_draw_string(size_t n, mp_obj_t const *a)
{
    int x = mp_obj_get_int(a[0]), y = mp_obj_get_int(a[1]);
    char const *s = mp_obj_str_get_str(a[2]);
    uint16_t c = n > 3 ? colour_of(a[3]) : 0;
    int size = 1;
    if(n > 4) {
        qstr q = mp_obj_str_get_qstr(a[4]);
        if(q == MP_QSTR_small) size = 0;
        else if(q == MP_QSTR_large) size = 2;
        else if(q != MP_QSTR_medium) mp_raise_ValueError(MP_ERROR_TEXT("size: small, medium or large"));
    }
    mpy_draw_text(x, y, s, c, size);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(cp_draw_string_obj, 3, 5, cp_draw_string);

static mp_rom_map_elem_t const cp_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_casioplot) },
    { MP_ROM_QSTR(MP_QSTR_draw_string), MP_ROM_PTR(&cp_draw_string_obj) },
    { MP_ROM_QSTR(MP_QSTR_set_pixel), MP_ROM_PTR(&cp_set_pixel_obj) },
    { MP_ROM_QSTR(MP_QSTR_get_pixel), MP_ROM_PTR(&cp_get_pixel_obj) },
    { MP_ROM_QSTR(MP_QSTR_show_screen), MP_ROM_PTR(&cp_show_obj) },
    { MP_ROM_QSTR(MP_QSTR_getkey), MP_ROM_PTR(&cp_getkey_obj) },
    { MP_ROM_QSTR(MP_QSTR_clear_screen), MP_ROM_PTR(&cp_clear_obj) },
};
static MP_DEFINE_CONST_DICT(cp_globals, cp_table);
mp_obj_module_t const mpy_module_casioplot = { .base = { &mp_type_module }, .globals = (mp_obj_dict_t *)&cp_globals };
MP_REGISTER_MODULE(MP_QSTR_casioplot, mpy_module_casioplot);
