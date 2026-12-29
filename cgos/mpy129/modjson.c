/* CG100+ (PY129): what the json module (pylib/json.py) does in C: reading a text, and a string written with its
   escapes. In place of MicroPython's extmod/modjson.c, which took "[1 2]" and {1: 2} and said no more than
   "syntax error". The errors and their places are CPython's. */
#include <math.h>
#include <string.h>
#include "py/runtime.h"
#include "py/parsenum.h"
#include "py/cstack.h"

typedef struct { char const *s, *p, *end; mp_obj_t doc, err, hook, pairs; vstr_t v; } js_t;

static NORETURN void bad(js_t *j, char const *msg, char const *at)
{
    mp_obj_t a[3] = { mp_obj_new_str(msg, strlen(msg)), j->doc, MP_OBJ_NEW_SMALL_INT(at - j->s) };
    nlr_raise(mp_call_function_n_kw(j->err, 3, 0, a));
}
static void space(js_t *j) { while(j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')) j->p++; }
static bool is(js_t *j, char c) { return j->p < j->end && *j->p == c; }
static bool take(js_t *j, char const *w)
{
    int n = strlen(w);
    if(j->end - j->p < n || memcmp(j->p, w, n)) return false;
    j->p += n;
    return true;
}
/* the four figures after \u, at p; -1: not four */
static int hex4(js_t *j, char const *p)
{
    int n = 0;
    if(j->end - p < 4) return -1;
    for(int i = 0; i < 4; i++) {
        if(!unichar_isxdigit(p[i])) return -1;
        n = n * 16 + unichar_xdigit_value(p[i]);
    }
    return n;
}
static mp_obj_t string(js_t *j)
{
    char const *open = j->p++;
    vstr_reset(&j->v);
    while(1) {
        if(j->p >= j->end) bad(j, "Unterminated string starting at", open);
        byte c = *j->p++;
        if(c == '"') return mp_obj_new_str(j->v.buf, j->v.len);
        if(c < 32) bad(j, "Invalid control character at", j->p - 1);
        if(c != '\\') { vstr_add_byte(&j->v, c); continue; }
        if(j->p >= j->end) bad(j, "Unterminated string starting at", open);
        c = *j->p++;
        if(c == 'u') {
            int n = hex4(j, j->p);
            if(n < 0) bad(j, "Invalid \\uXXXX escape", j->p - 1);
            j->p += 4;
            if(n >= 0xD800 && n < 0xDC00 && j->end - j->p >= 6 && j->p[0] == '\\' && j->p[1] == 'u') {
                int low = hex4(j, j->p + 2);
                if(low >= 0xDC00 && low < 0xE000) { n = 0x10000 + ((n - 0xD800) << 10) + (low - 0xDC00); j->p += 6; }
            }
            /* a letter here is one byte; one that has no byte stays as its UTF-8, as a file of the text has it */
            if(n < 0x100) vstr_add_byte(&j->v, n);
            else {
                int more = n < 0x800 ? 1 : n < 0x10000 ? 2 : 3;
                vstr_add_byte(&j->v, ((0xF00 >> (more + 1)) & 0xFF) | (n >> (6 * more)));
                while(more--) vstr_add_byte(&j->v, 0x80 | ((n >> (6 * more)) & 0x3F));
            }
            continue;
        }
        char const *from = "\"\\/bfnrt", *to = "\"\\/\b\f\n\r\t", *f = c ? strchr(from, c) : NULL;
        if(!f) bad(j, "Invalid \\escape", j->p - 2);
        vstr_add_byte(&j->v, to[f - from]);
    }
}
static int figures(js_t *j, char const **q)
{
    char const *p = *q;
    while(*q < j->end && unichar_isdigit(**q)) (*q)++;
    return *q - p;
}
static mp_obj_t number(js_t *j)
{
    char const *from = j->p, *q = from + (*from == '-');
    bool decimal = false;
    if(q < j->end && *q == '0') q++;
    else if(!figures(j, &q)) bad(j, "Expecting value", from);
    j->p = q;                           /* (a "." or "e" with no figure is not part of it) */
    if(q < j->end && *q == '.') { q++; if(figures(j, &q)) { decimal = true; j->p = q; } }
    q = j->p;
    if(q < j->end && (*q | 32) == 'e') {
        q++;
        if(q < j->end && (*q == '+' || *q == '-')) q++;
        if(figures(j, &q)) { decimal = true; j->p = q; }
    }
    return decimal ? mp_parse_num_float(from, j->p - from, false, NULL) : mp_parse_num_integer(from, j->p - from, 10, NULL);
}
static mp_obj_t value(js_t *j)
{
    mp_cstack_check();                  /* (too many [[[[ : RecursionError) */
    if(j->p < j->end) switch(*j->p) {
    case '"': return string(j);
    case 'n': if(take(j, "null")) return mp_const_none; break;
    case 't': if(take(j, "true")) return mp_const_true; break;
    case 'f': if(take(j, "false")) return mp_const_false; break;
    case 'N': if(take(j, "NaN")) return mp_obj_new_float(NAN); break;
    case 'I': if(take(j, "Infinity")) return mp_obj_new_float(INFINITY); break;
    case '[': {
        mp_obj_t l = mp_obj_new_list(0, NULL);
        j->p++;
        space(j);
        if(take(j, "]")) return l;
        while(1) {
            mp_obj_list_append(l, value(j));
            space(j);
            if(take(j, "]")) return l;
            if(!take(j, ",")) bad(j, "Expecting ',' delimiter", j->p);
            space(j);
        }
    }
    case '{': {
        bool pairs = j->pairs != mp_const_none;
        mp_obj_t d = pairs ? mp_obj_new_list(0, NULL) : mp_obj_new_dict(0);
        j->p++;
        space(j);
        if(!take(j, "}")) while(1) {
            if(!is(j, '"')) bad(j, "Expecting property name enclosed in double quotes", j->p);
            mp_obj_t kv[2];
            kv[0] = string(j);
            space(j);
            if(!take(j, ":")) bad(j, "Expecting ':' delimiter", j->p);
            space(j);
            kv[1] = value(j);
            if(pairs) mp_obj_list_append(d, mp_obj_new_tuple(2, kv));
            else mp_obj_dict_store(d, kv[0], kv[1]);
            space(j);
            if(take(j, "}")) break;
            if(!take(j, ",")) bad(j, "Expecting ',' delimiter", j->p);
            space(j);
        }
        return pairs ? mp_call_function_1(j->pairs, d) : j->hook != mp_const_none ? mp_call_function_1(j->hook, d) : d;
    }
    default:
        if(take(j, "-Infinity")) return mp_obj_new_float(-INFINITY);
        if(*j->p == '-' || unichar_isdigit(*j->p)) return number(j);
    }
    bad(j, "Expecting value", j->p);
}
/* loads(doc, JSONDecodeError, object_hook, object_pairs_hook); doc: a str */
static mp_obj_t mod_loads(size_t n_args, const mp_obj_t *args)
{
    size_t n;
    char const *s = mp_obj_str_get_data(args[0], &n);
    js_t j = { s, s, s + n, args[0], args[1], args[2], args[3], { 0 } };
    vstr_init(&j.v, 16);
    space(&j);
    mp_obj_t r = value(&j);
    space(&j);
    if(j.p < j.end) bad(&j, "Extra data", j.p);
    return r;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(mod_loads_obj, 4, 4, mod_loads);

/* quote(str, ensure_ascii): as it stands in a JSON text */
static mp_obj_t mod_quote(mp_obj_t o, mp_obj_t ascii_in)
{
    size_t n;
    byte const *s = (byte const *)mp_obj_str_get_data(o, &n);
    bool ascii = mp_obj_is_true(ascii_in);
    vstr_t v;
    vstr_init(&v, n + 8);
    vstr_add_byte(&v, '"');
    for(size_t i = 0; i < n; i++) {
        byte c = s[i];
        char const *f = c ? strchr("\"\\\b\f\n\r\t", c) : NULL;
        if(f) { vstr_add_byte(&v, '\\'); vstr_add_byte(&v, "\"\\bfnrt"[f - "\"\\\b\f\n\r\t"]); }
        else if(c < 32 || (ascii && c >= 127)) {
            vstr_add_str(&v, "\\u00");
            vstr_add_byte(&v, "0123456789abcdef"[c >> 4]);
            vstr_add_byte(&v, "0123456789abcdef"[c & 15]);
        } else vstr_add_byte(&v, c);
    }
    vstr_add_byte(&v, '"');
    return mp_obj_new_str_from_vstr(&v);
}
static MP_DEFINE_CONST_FUN_OBJ_2(mod_quote_obj, mod_quote);

static const mp_rom_map_elem_t json_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR__json) },
    { MP_ROM_QSTR(MP_QSTR_loads), MP_ROM_PTR(&mod_loads_obj) },
    { MP_ROM_QSTR(MP_QSTR_quote), MP_ROM_PTR(&mod_quote_obj) },
};
static MP_DEFINE_CONST_DICT(json_globals, json_table);
const mp_obj_module_t mp_module__json = { .base = { &mp_type_module }, .globals = (mp_obj_dict_t *)&json_globals };
MP_REGISTER_MODULE(MP_QSTR__json, mp_module__json);
