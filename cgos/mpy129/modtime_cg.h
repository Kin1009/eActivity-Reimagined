/* PY129: time.time() and time.localtime(): the calculator's own clock (System > Date and Time) */
#include "shared/timeutils/timeutils.h"
#include <string.h>
#include "py/objtuple.h"
uint32_t mpy_app_clock(void);           /* seconds since 1 Jan 2000 */
uint32_t mpy_app_ms(void);
#define SINCE_1970 946684800            /* ... and from 1970 to there */
static void mp_time_localtime_get(timeutils_struct_time_t *tm)
{
    timeutils_seconds_since_epoch_to_struct_time((mp_timestamp_t)mpy_app_clock() + SINCE_1970, tm);
}
/* (with its milliseconds, so that two times a script takes can be told apart) */
uint64_t mpy129_time_ms(void);
static mp_obj_t mp_time_time_get(void) { return mp_obj_new_float((mp_float_t)mpy129_time_ms() / 1000); }

//--- CG100+: what CPython's time has more (the calculator has one clock and no time zone: gmtime is localtime) ---

/* localtime()'s answer, its parts by name too (modtime.c) */
static mp_obj_t mpy129_struct_time(mp_obj_t *items)
{
    static qstr const fields[] = { MP_QSTR_tm_year, MP_QSTR_tm_mon, MP_QSTR_tm_mday, MP_QSTR_tm_hour,
                                   MP_QSTR_tm_min, MP_QSTR_tm_sec, MP_QSTR_tm_wday, MP_QSTR_tm_yday };
    return mp_obj_new_attrtuple(fields, 8, items);
}
/* t: a tuple as localtime()'s, or NULL for now */
static void time_parts(mp_obj_t t, int v[8])
{
    if(t == MP_OBJ_NULL) {
        timeutils_struct_time_t tm;
        mp_time_localtime_get(&tm);
        int now[8] = { tm.tm_year, tm.tm_mon, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_wday, tm.tm_yday };
        memcpy(v, now, sizeof now);
        return;
    }
    static int const low[8] = { 0, 1, 1, 0, 0, 0, 0, 1 }, high[8] = { 9999, 12, 31, 23, 59, 61, 6, 366 };
    size_t n;
    mp_obj_t *e;
    mp_obj_get_array(t, &n, &e);
    if(n < 8 || n > 9) mp_raise_TypeError(MP_ERROR_TEXT("a tuple of length 8 or 9"));
    for(int i = 0; i < 8; i++) {
        mp_int_t x = mp_obj_get_int(e[i]);
        if(x < low[i] || x > high[i]) mp_raise_ValueError(MP_ERROR_TEXT("time tuple out of range"));
        v[i] = x;
    }
}
/* as CPython's in the C locale; a code it does not know is left as it is */
static void time_format(vstr_t *out, char const *f, int const v[8])
{
    static char const *const days[] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
    static char const *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August",
                                          "September", "October", "November", "December" };
    for(; *f; f++) {
        if(*f != '%' || !f[1]) { vstr_add_char(out, *f); continue; }
        char const *day = days[v[6]], *month = months[v[1] - 1], *also = NULL;
        switch(*++f) {
        case 'a': vstr_add_strn(out, day, 3); break;
        case 'A': vstr_add_str(out, day); break;
        case 'h':
        case 'b': vstr_add_strn(out, month, 3); break;
        case 'B': vstr_add_str(out, month); break;
        case 'Y': vstr_printf(out, "%d", v[0]); break;
        case 'y': vstr_printf(out, "%02d", v[0] % 100); break;
        case 'm': vstr_printf(out, "%02d", v[1]); break;
        case 'd': vstr_printf(out, "%02d", v[2]); break;
        case 'e': vstr_printf(out, "%2d", v[2]); break;
        case 'H': vstr_printf(out, "%02d", v[3]); break;
        case 'I': vstr_printf(out, "%02d", (v[3] + 11) % 12 + 1); break;
        case 'M': vstr_printf(out, "%02d", v[4]); break;
        case 'S': vstr_printf(out, "%02d", v[5]); break;
        case 'p': vstr_add_str(out, v[3] < 12 ? "AM" : "PM"); break;
        case 'j': vstr_printf(out, "%03d", v[7]); break;
        case 'c': also = "%a %b %e %H:%M:%S %Y"; break;
        case 'D':
        case 'x': also = "%m/%d/%y"; break;
        case 'T':
        case 'X': also = "%H:%M:%S"; break;
        case 'R': also = "%H:%M"; break;
        case 'F': also = "%Y-%m-%d"; break;
        case '%': vstr_add_char(out, '%'); break;
        default: vstr_add_char(out, '%'); vstr_add_char(out, *f); break;
        }
        if(also) time_format(out, also, v);
    }
}
static mp_obj_t time_formatted(char const *f, mp_obj_t t)
{
    int v[8];
    time_parts(t, v);
    vstr_t out;
    vstr_init(&out, 32);
    time_format(&out, f, v);
    return mp_obj_new_str_from_vstr(&out);
}
static mp_obj_t time_strftime(size_t n, mp_obj_t const *a) { return time_formatted(mp_obj_str_get_str(a[0]), n > 1 ? a[1] : MP_OBJ_NULL); }
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(time_strftime_obj, 1, 2, time_strftime);
static mp_obj_t time_asctime(size_t n, mp_obj_t const *a) { return time_formatted("%c", n ? a[0] : MP_OBJ_NULL); }
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(time_asctime_obj, 0, 1, time_asctime);
static mp_obj_t time_ctime(size_t n, mp_obj_t const *a)
{
    if(!n || a[0] == mp_const_none) return time_formatted("%c", MP_OBJ_NULL);
    timeutils_struct_time_t tm;
    timeutils_seconds_since_epoch_to_struct_time(timeutils_obj_get_timestamp(a[0]), &tm);
    int v[8] = { tm.tm_year, tm.tm_mon, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_wday, tm.tm_yday };
    vstr_t out;
    vstr_init(&out, 32);
    time_format(&out, "%c", v);
    return mp_obj_new_str_from_vstr(&out);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(time_ctime_obj, 0, 1, time_ctime);
/* seconds that only go up: setting the clock does not move them */
static mp_obj_t time_monotonic(void) { return mp_obj_new_float((mp_float_t)mpy_app_ms() / 1000); }
static MP_DEFINE_CONST_FUN_OBJ_0(time_monotonic_obj, time_monotonic);
static mp_obj_t time_monotonic_ns(void) { return mp_obj_new_int_from_ull((uint64_t)mpy_app_ms() * 1000000); }
static MP_DEFINE_CONST_FUN_OBJ_0(time_monotonic_ns_obj, time_monotonic_ns);
#define MICROPY_PY_TIME_EXTRA_GLOBALS \
    { MP_ROM_QSTR(MP_QSTR_strftime), MP_ROM_PTR(&time_strftime_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_asctime), MP_ROM_PTR(&time_asctime_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_ctime), MP_ROM_PTR(&time_ctime_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_monotonic), MP_ROM_PTR(&time_monotonic_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_monotonic_ns), MP_ROM_PTR(&time_monotonic_ns_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_perf_counter), MP_ROM_PTR(&time_monotonic_obj) }, \
    { MP_ROM_QSTR(MP_QSTR_perf_counter_ns), MP_ROM_PTR(&time_monotonic_ns_obj) },
