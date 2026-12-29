/* CG100+ (MPYLOAD): import of an .mpy file: a script that mpy-cross has turned into bytecode on a computer (docs/PYTHON.md).
   In place of MicroPython's py/persistentcode.c (MIT, LICENSE; the format is its own, version 6, bytecode only). That one believes
   the file: its interpreter has no checks of its own, so a damaged file would write anywhere and reset the calculator. Here
   nothing of a file runs before all of it was looked at:
   - load_...: every length against what is left of the file;
   - check_...: each function followed along all of its ways, with what is on the stack at each step (a kind for each place, below):
     no jump out of the code, no place of the stack or name that is not there, nothing taken for what it isn't. What passes can do
     only what a script can do. It asks for no more than what MicroPython's compiler writes (tests/mpytest.py). */
#include <stdlib.h>
#include <string.h>
#include "py/bc0.h"
#include "py/cstack.h"
#include "py/emitglue.h"
#include "py/mperrno.h"
#include "py/objtuple.h"
#include "py/parsenum.h"
#include "py/persistentcode.h"
#include "py/runtime.h"
#include "py/smallint.h"
#include "mpy129.h"
#include "py/objstr.h"

/* a function of the file, until it is checked */
typedef struct fun_t {
    uint8_t const *code;                /* its prelude and its bytecode */
    mp_raw_code_t *rc;
    struct fun_t *kid;                  /* the functions made in it */
    size_t len, n_kid, n_state, n_exc, flags, n_pos, n_kwonly, n_def, n_info, n_cell, ops;
    int closed;                         /* how many of its arguments are its outer function's variables; -1: never made */
} fun_t;

/* What a place of the stack holds. From OBJ on: any object, and some of them known better */
enum { NUL, MAYBE, CELL, FIN, IT0, IT1, IT2, IT3, OBJ, NONE, INT, STR, LIST, DICT, SET, EXC, MOD, TUP };
/* NUL: no object (MP_OBJ_NULL); MAYBE: none or one; CELL: a variable shared with an inner function; FIN: why a "finally" runs: None,
   an exception, or a number with one more place under it; IT0..3: a for's iterator; INT, STR: a constant; EXC: an exception
   caught; MOD: what an import gave; TUP + n: a tuple of n */

typedef struct exc_t { struct exc_t *up, *next; size_t at, handler; int depth, level; uint8_t op; bool up_active; } exc_t;   /* a try or with around */
typedef struct at_t { struct at_t *next, *todo; exc_t *exc; size_t pc; uint16_t n; bool queued; uint8_t k[]; } at_t;     /* the stack at a jump's end */

typedef struct {
    qstr name;
    uint8_t const *p, *end;             /* the file */
    mp_module_context_t *cx;
    size_t n_qstr, n_obj;
    /* the function being checked */
    fun_t *f;
    uint8_t const *ops;
    size_t len, pc;
    uint8_t *mark, *cell, *k;           /* START, TARGET for each byte; the variables that are cells; the stack */
    int n, fins, max;                   /* places in use; FINs among them; the most there may be */
    exc_t *exc, *excs;
    at_t **tab, *todo;
    size_t n_tab;
    /* the instruction */
    size_t arg, to, next;
    int extra;
} mpy_t;
enum { START = 1, TARGET = 2 };

static MP_NORETURN void damaged(mpy_t *m) { mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q is damaged"), m->name); }
static MP_NORETURN void refused(mpy_t *m) { mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q is damaged or not supported"), m->name); }

//--- the file ------------------------------------------------------------------------------------------

static uint8_t const *take(mpy_t *m, size_t n)
{
    if(n > (size_t)(m->end - m->p)) damaged(m);
    m->p += n;
    return m->p - n;
}
static size_t num(mpy_t *m)
{
    size_t v = 0;
    for(int i = 0; i < 5; i++) {
        uint8_t b = *take(m, 1);
        v = v << 7 | (b & 0x7f);
        if(!(b & 0x80)) return v;
    }
    damaged(m);
}
/* how many of something follow: each takes a byte at least */
static size_t count(mpy_t *m)
{
    size_t n = num(m);
    if(n > (size_t)(m->end - m->p)) damaged(m);
    return n;
}

static qstr load_qstr(mpy_t *m)
{
    size_t n = num(m);
    if(n & 1) {                         /* one of those every MicroPython has at the same number, up to "zip" */
        if(n >> 1 == MP_QSTRnull || n >> 1 > MP_QSTR_zip) damaged(m);
        return n >> 1;
    }
    n >>= 1;
    uint8_t const *s = take(m, n);
    if(*take(m, 1)) damaged(m);
    qstr q = qstr_from_strn((char const *)s, n);
    if(q > 0xffff) mp_raise_type(&mp_type_MemoryError);         /* (qstr_short_t) */
    return q;
}

static mp_obj_t load_obj(mpy_t *m)
{
    int type = *take(m, 1);
    switch(type) {
    case MP_PERSISTENT_OBJ_NONE: return mp_const_none;
    case MP_PERSISTENT_OBJ_FALSE: return mp_const_false;
    case MP_PERSISTENT_OBJ_TRUE: return mp_const_true;
    case MP_PERSISTENT_OBJ_ELLIPSIS: return MP_OBJ_FROM_PTR(&mp_const_ellipsis_obj);
    case MP_PERSISTENT_OBJ_TUPLE: {
        mp_cstack_check();
        size_t n = count(m);
        mp_obj_tuple_t *t = MP_OBJ_TO_PTR(mp_obj_new_tuple(n, NULL));
        for(size_t i = 0; i < n; i++) t->items[i] = load_obj(m);
        return MP_OBJ_FROM_PTR(t);
    }
    }
    if(type < MP_PERSISTENT_OBJ_STR || type > MP_PERSISTENT_OBJ_COMPLEX) damaged(m);
    size_t n = num(m);
    char const *s = (char const *)take(m, n);
    if(type <= MP_PERSISTENT_OBJ_BYTES) {
        if(*take(m, 1)) damaged(m);
        return type == MP_PERSISTENT_OBJ_STR ? mp_obj_new_str(s, n) : mp_obj_new_bytes((byte const *)s, n);
    }
    if(type == MP_PERSISTENT_OBJ_INT) return mp_parse_num_integer(s, n, 10, NULL);
    return mp_parse_num_float(s, n, type == MP_PERSISTENT_OBJ_COMPLEX, NULL);
}

/* a number of the prelude's names: false, it goes on after the end */
static bool skip_num(uint8_t const **p, uint8_t const *end, size_t *v)
{
    *v = 0;
    for(int i = 0; i < 4 && *p < end; i++) {
        uint8_t b = *(*p)++;
        *v = *v << 7 | (b & 0x7f);
        if(!(b & 0x80)) return true;
    }
    return false;
}

static void load_prelude(mpy_t *m, fun_t *f)
{
    uint8_t const *p = f->code, *end = p + f->len;
    size_t n = 0;
    while(n < f->len && p[n] & 0x80) n++;
    if(n > 10 || n + 1 >= f->len) damaged(m);
    MP_BC_PRELUDE_SIG_DECODE_INTO(p, f->n_state, f->n_exc, f->flags, f->n_pos, f->n_kwonly, f->n_def);
    /* (MP_BC_PRELUDE_SIZE_DECODE_INTO, with an end: a bit of n_cell and 6 of n_info in each byte) */
    for(n = 0; ; n++) {
        if(p >= end || n > 8 || (n > 3 && *p & 0x7e)) damaged(m);
        f->n_cell |= (size_t)(*p & 1) << n;
        if(n <= 3) f->n_info |= (size_t)(*p >> 1 & 0x3f) << (6 * n);
        if(!(*p++ & 0x80)) break;
    }
    if(f->n_info + f->n_cell >= (size_t)(end - p)) damaged(m);
    /* (more places than the scripts' stack has: no call of it could run) */
    if(f->n_state > 4096 || f->n_exc > 255 || f->flags > MP_SCOPE_FLAG_ALL_SIG || f->n_pos > 255 || f->n_kwonly > 255 || f->n_def > f->n_pos) refused(m);
    end = p + f->n_info;
    f->ops = end + f->n_cell - f->code;
    for(size_t i = 0, q; i < 1 + f->n_pos + f->n_kwonly; i++) if(!skip_num(&p, end, &q) || q >= m->n_qstr) damaged(m);
}

static void load_fun(mpy_t *m, fun_t *f)
{
    mp_cstack_check();
    size_t n = num(m);
    if(n & 3) mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q has native code"), m->name);
    f->len = n >> 3;
    uint8_t const *s = take(m, f->len);
    uint8_t *code = m_new(uint8_t, f->len ? f->len : 1);
    memcpy(code, s, f->len);
    f->code = code;
    f->closed = -1;
    load_prelude(m, f);
    mp_raw_code_t **kids = NULL;
    if(n & 4) {
        f->n_kid = count(m);
        f->kid = m_new0(fun_t, f->n_kid);
        kids = m_new0(mp_raw_code_t *, f->n_kid);
        for(size_t i = 0; i < f->n_kid; i++) { load_fun(m, f->kid + i); kids[i] = f->kid[i].rc; }
    }
    f->rc = mp_emit_glue_new_raw_code();
    mp_emit_glue_assign_bytecode(f->rc, f->code, kids, f->flags);
}

//--- the bytecode ---------------------------------------------------------------------------------------

static bool good_op(int op)
{
    return (op >= MP_BC_LOAD_CONST_STRING && op <= MP_BC_IMPORT_FROM) || (op >= MP_BC_BASE_VINT_E && op <= MP_BC_CALL_METHOD_VAR_KW)
        || op == MP_BC_UNWIND_JUMP || (op >= MP_BC_JUMP && op <= MP_BC_FOR_ITER) || (op >= MP_BC_LOAD_CONST_FALSE && op <= MP_BC_GET_ITER_STACK)
        || (op >= MP_BC_STORE_MAP && op <= MP_BC_IMPORT_STAR) || (op >= MP_BC_LOAD_CONST_SMALL_INT_MULTI && op < MP_BC_UNARY_OP_MULTI + MP_BC_UNARY_OP_MULTI_NUM)
        || (op >= MP_BC_BINARY_OP_MULTI && op < MP_BC_BINARY_OP_MULTI + MP_BC_BINARY_OP_MULTI_NUM);
}
/* the instruction at pc, read as py/vm.c reads it: arg, to (a jump's end), extra (the byte after some), next. Its opcode */
static int decode(mpy_t *m, size_t pc)
{
    uint8_t const *o = m->ops;
    int op = o[pc++];
    if(!good_op(op)) refused(m);
    m->arg = m->to = 0;
    m->extra = 0;
    switch(MP_BC_FORMAT(op)) {
    case MP_BC_FORMAT_QSTR: case MP_BC_FORMAT_VAR_UINT:
        for(int i = 0; ; i++) {
            if(pc >= m->len || i >= (op == MP_BC_LOAD_CONST_SMALL_INT ? 10 : op == MP_BC_BUILD_SLICE ? 1 : 4)) refused(m);
            m->arg = m->arg << 7 | (o[pc] & 0x7f);
            if(!(o[pc++] & 0x80)) break;
        }
        if(op <= MP_BC_IMPORT_FROM && m->arg >= m->n_qstr) refused(m);
        break;
    case MP_BC_FORMAT_OFFSET: {
        bool sign = op <= MP_BC_POP_JUMP_IF_FALSE;
        if(pc + 1 >= m->len) refused(m);
        int d = o[pc] & 0x7f;
        if(o[pc++] & 0x80) d = (d | o[pc++] << 7) - (sign ? 0x4000 : 0);
        else if(sign) d -= 0x40;
        if((int)pc + d < 0 || pc + d >= m->len) refused(m);
        m->to = pc + d;
        break;
    }
    }
    if(op == MP_BC_UNWIND_JUMP || op == MP_BC_MAKE_CLOSURE || op == MP_BC_MAKE_CLOSURE_DEFARGS) {
        if(pc >= m->len) refused(m);
        m->extra = o[pc++];
    }
    m->next = pc;
    return op;
}
/* the variable an instruction names, or -1 */
static int local_of(mpy_t *m, int op)
{
    if(op >= MP_BC_LOAD_FAST_MULTI && op < MP_BC_STORE_FAST_MULTI + MP_BC_STORE_FAST_MULTI_NUM) return op & 15;
    return op >= MP_BC_LOAD_FAST_N && op <= MP_BC_DELETE_DEREF ? (int)m->arg : -1;
}

static bool active(exc_t const *e, size_t pc) { return pc >= e->handler; }      /* (its except or finally part runs) */

#define K(i) (m->k[m->n - 1 - (i)])             /* the place i under the top */
#define IS_OBJ(k) ((k) >= OBJ)
#define WANT(c) do { if(!(c)) refused(m); } while(0)

/* the top c places are there, and may be changed: what was there when a try began stays until it ends */
static void touch(mpy_t *m, int c)
{
    exc_t *e = m->exc;
    int floor = !e || (e->op != MP_BC_SETUP_EXCEPT && active(e, m->pc)) ? 0 : e->depth;
    WANT(m->n >= floor + c);
}
static void objs(mpy_t *m, int c)
{
    touch(m, c);
    for(int i = 0; i < c; i++) WANT(IS_OBJ(K(i)));
}
static void room(mpy_t *m, int c) { WANT(m->n + m->fins + c <= m->max); }
static void push(mpy_t *m, int k)
{
    if(k == FIN) m->fins++;             /* (it may take two) */
    room(m, 1);
    m->k[m->n++] = k;
}
static void drop(mpy_t *m, int c) { while(c--) m->fins -= m->k[--m->n] == FIN; }

/* what is known of a place that is reached in two ways */
static int both(mpy_t *m, int a, int b)
{
    if(a == b) return a;
    if(IS_OBJ(a) && IS_OBJ(b) ) return OBJ;
    if((a <= MAYBE || IS_OBJ(a)) && (b <= MAYBE || IS_OBJ(b))) return MAYBE;
    if((a == FIN && b == NONE) || (a == NONE && b == FIN)) return FIN;
    refused(m);
}
/* the code goes on at "to" with the stack as it is now */
static void go(mpy_t *m, size_t to)
{
    /* (out of an except or finally part back into what it belongs to: the compiler never does, it ends it first) */
    for(exc_t *e = m->exc; e; e = e->up) WANT(!active(e, m->pc) || active(e, to));
    at_t **h = &m->tab[to % m->n_tab], *a = *h;
    while(a && a->pc != to) a = a->next;
    bool changed = !a;
    if(!a) {
        a = m_malloc0(sizeof *a + m->n);
        a->pc = to;
        a->n = m->n;
        a->exc = m->exc;
        memcpy(a->k, m->k, m->n);
        a->next = *h;
        *h = a;
    }
    else {
        WANT(a->n == m->n && a->exc == m->exc);
        for(int i = 0; i < m->n; i++) {
            int k = both(m, a->k[i], m->k[i]);
            changed |= k != a->k[i];
            a->k[i] = k;
        }
    }
    if(!changed || a->queued) return;
    a->queued = true;
    a->todo = m->todo;
    m->todo = a;
}

static void try_starts(mpy_t *m, int op)
{
    exc_t *e = m->excs;
    while(e && e->at != m->pc) e = e->next;
    if(!e) {
        e = m_new0(exc_t, 1);
        *e = (exc_t){ m->exc, m->excs, m->pc, m->to, m->n, m->exc ? m->exc->level + 1 : 1, op, m->exc && active(m->exc, m->pc) };
        m->excs = e;
        WANT(e->level <= (int)m->f->n_exc);
    }
    WANT(e->up == m->exc && e->depth == m->n);
    m->exc = e;
    push(m, op == MP_BC_SETUP_EXCEPT ? EXC : FIN);
    go(m, m->to);
    drop(m, 1);
}

/* before each instruction: the tries around it are where the interpreter will take them to be, from the addresses alone */
static void check_tries(mpy_t *m)
{
    exc_t *e = m->exc;
    if(!e) return;
    if(e->op == MP_BC_SETUP_EXCEPT || !active(e, m->pc)) WANT(m->n >= e->depth);
    else {
        int d = e->depth;
        if(e->op == MP_BC_SETUP_WITH && m->k[d - 2] == FIN) d -= 2;     /* (WITH_CLEANUP was there) */
        WANT(m->n > d && m->k[d] == FIN);
    }
    for(; e->up; e = e->up) WANT(active(e->up, m->pc) == e->up_active);
}

/* a function made of the file's: its defaults are as its prelude says */
static void kid_made(mpy_t *m, int closed, bool defs)
{
    WANT(m->arg < m->f->n_kid);
    fun_t *f = m->f->kid + m->arg;
    WANT(closed + f->n_def <= f->n_pos && (f->closed < 0 || f->closed == closed));
    f->closed = closed;
    touch(m, closed);
    for(int i = 0; i < closed; i++) WANT(K(i) == CELL);
    drop(m, closed);
    bool dict = f->flags & MP_SCOPE_FLAG_DEFKWARGS;
    if(defs) {
        touch(m, 2);
        WANT(K(0) == (dict ? DICT : NUL));
        WANT((size_t)K(1) == TUP + f->n_def || (!f->n_def && K(1) == NUL));
        drop(m, 2);
    }
    else WANT(!f->n_def && !dict);
    push(m, OBJ);
}

static void call(mpy_t *m, bool method, bool var)
{
    int pos = m->arg & 0xff, kw = m->arg >> 8 & 0xff;
    touch(m, var + 2 * kw + pos + method + 1);
    if(var) { WANT(K(0) == INT); drop(m, 1); }
    for(int i = 0; i < kw; i++) {
        WANT(IS_OBJ(K(0)) && (K(1) == STR || (var && K(1) == NUL)));
        drop(m, 2);
    }
    objs(m, pos);
    drop(m, pos);
    if(method) { WANT(K(0) <= MAYBE || IS_OBJ(K(0))); drop(m, 1); }
    WANT(IS_OBJ(K(0)));
    K(0) = OBJ;
}

/* break, continue: out of m->extra tries; what the interpreter does at once, "finally" parts between, is done here in one go */
static void unwind(mpy_t *m)
{
    room(m, 2);
    for(int c = m->extra & 0x7f; c > 0; c--) {
        exc_t *e = m->exc;
        WANT(e);
        if(e->op != MP_BC_SETUP_EXCEPT) {
            if(active(e, m->pc)) { WANT(m->n && K(0) == FIN); drop(m, 1); }
            else {
                WANT(m->n == e->depth);
                if(e->op == MP_BC_SETUP_WITH) drop(m, 2);
            }
        }
        m->exc = e->up;
    }
    if(m->extra & 0x80) {
        touch(m, 4);
        for(int i = 0; i < 4; i++) WANT(K(i) != FIN);
        drop(m, 4);
    }
    go(m, m->to);
}

/* One instruction: what it wants on the stack and what it leaves there. false: the code does not go on after it */
static bool step(mpy_t *m, int op)
{
    int c = (int)m->arg, l = local_of(m, op);
    if(op >= MP_BC_BINARY_OP_MULTI) { objs(m, 2); drop(m, 1); K(0) = OBJ; return true; }
    if(op >= MP_BC_UNARY_OP_MULTI) { objs(m, 1); K(0) = OBJ; return true; }
    if(op >= MP_BC_STORE_FAST_MULTI) op = MP_BC_STORE_FAST_N;
    else if(op >= MP_BC_LOAD_FAST_MULTI) op = MP_BC_LOAD_FAST_N;
    else if(op >= MP_BC_LOAD_CONST_SMALL_INT_MULTI) op = MP_BC_LOAD_CONST_SMALL_INT;
    switch(op) {
    case MP_BC_LOAD_CONST_FALSE: case MP_BC_LOAD_CONST_TRUE: case MP_BC_LOAD_BUILD_CLASS: case MP_BC_LOAD_NAME: case MP_BC_LOAD_GLOBAL:
        push(m, OBJ);
        break;
    case MP_BC_LOAD_CONST_NONE: push(m, NONE); break;
    case MP_BC_LOAD_CONST_SMALL_INT: push(m, INT); break;
    case MP_BC_LOAD_CONST_STRING: push(m, STR); break;
    case MP_BC_LOAD_CONST_OBJ: WANT(m->arg < m->n_obj); push(m, OBJ); break;
    case MP_BC_LOAD_NULL: push(m, NUL); break;
    case MP_BC_LOAD_FAST_N: push(m, m->cell[l] ? CELL : OBJ); break;
    case MP_BC_LOAD_DEREF: WANT(m->cell[l]); push(m, OBJ); break;
    case MP_BC_STORE_FAST_N: WANT(!m->cell[l]); objs(m, 1); drop(m, 1); break;
    case MP_BC_STORE_DEREF: WANT(m->cell[l]); objs(m, 1); drop(m, 1); break;
    case MP_BC_DELETE_FAST: WANT(!m->cell[l]); break;
    case MP_BC_DELETE_DEREF: WANT(m->cell[l]); break;
    case MP_BC_DELETE_NAME: case MP_BC_DELETE_GLOBAL: break;
    case MP_BC_STORE_NAME: case MP_BC_STORE_GLOBAL: objs(m, 1); drop(m, 1); break;
    case MP_BC_LOAD_ATTR: case MP_BC_GET_ITER: objs(m, 1); K(0) = OBJ; break;
    case MP_BC_LOAD_METHOD: objs(m, 1); K(0) = OBJ; push(m, MAYBE); break;
    case MP_BC_LOAD_SUPER_METHOD: objs(m, 3); drop(m, 1); K(1) = OBJ; K(0) = MAYBE; break;
    case MP_BC_LOAD_SUBSCR: objs(m, 2); drop(m, 1); K(0) = OBJ; break;
    case MP_BC_STORE_ATTR: touch(m, 2); objs(m, 1); WANT(K(1) == NUL || IS_OBJ(K(1))); drop(m, 2); break;        /* (NUL: del) */
    case MP_BC_STORE_SUBSCR: touch(m, 3); objs(m, 2); WANT(K(2) == NUL || IS_OBJ(K(2))); drop(m, 3); break;
    case MP_BC_DUP_TOP: objs(m, 1); push(m, K(0)); break;
    case MP_BC_DUP_TOP_TWO: objs(m, 2); push(m, K(1)); push(m, K(1)); break;
    case MP_BC_POP_TOP: touch(m, 1); WANT(K(0) != FIN); drop(m, 1); break;
    case MP_BC_ROT_TWO: case MP_BC_ROT_THREE: {
        int n = op == MP_BC_ROT_TWO ? 2 : 3;
        touch(m, n);
        for(int i = 0; i < n; i++) WANT(K(i) == NUL || IS_OBJ(K(i)));
        int top = K(0);
        for(int i = 0; i < n - 1; i++) K(i) = K(i + 1);
        K(n - 1) = top;
        break;
    }
    case MP_BC_JUMP: go(m, m->to); return false;
    case MP_BC_POP_JUMP_IF_TRUE: case MP_BC_POP_JUMP_IF_FALSE: objs(m, 1); drop(m, 1); go(m, m->to); break;
    case MP_BC_JUMP_IF_TRUE_OR_POP: case MP_BC_JUMP_IF_FALSE_OR_POP: objs(m, 1); go(m, m->to); drop(m, 1); break;
    case MP_BC_SETUP_WITH: objs(m, 1); room(m, 3); K(0) = OBJ; push(m, MAYBE); try_starts(m, op); push(m, OBJ); break;       /* __exit__, its self, the value */
    case MP_BC_SETUP_EXCEPT: case MP_BC_SETUP_FINALLY: try_starts(m, op); break;
    case MP_BC_WITH_CLEANUP: {
        exc_t *e = m->exc;
        WANT(e && e->op == MP_BC_SETUP_WITH && active(e, m->pc) && m->n == e->depth + 1 && K(0) == FIN);
        room(m, 1);
        drop(m, 3);
        push(m, FIN);
        break;
    }
    case MP_BC_END_FINALLY: {
        exc_t *e = m->exc;
        WANT(e && active(e, m->pc) && m->n);
        if(e->op == MP_BC_SETUP_EXCEPT) { touch(m, 1); WANT(K(0) == EXC); return false; }     /* (no except took it) */
        WANT(K(0) == FIN && m->n - 1 == e->depth - (e->op == MP_BC_SETUP_WITH ? 2 : 0));
        drop(m, 1);
        m->exc = e->up;
        break;
    }
    case MP_BC_POP_EXCEPT_JUMP:
        WANT(m->exc && m->exc->op == MP_BC_SETUP_EXCEPT);
        m->exc = m->exc->up;
        go(m, m->to);
        return false;
    case MP_BC_UNWIND_JUMP: unwind(m); return false;
    case MP_BC_GET_ITER_STACK: objs(m, 1); drop(m, 1); for(int i = 0; i < 4; i++) push(m, IT0 + i); break;
    case MP_BC_FOR_ITER:
        touch(m, 4);
        WANT((K(3) == IT0 && K(2) == IT1 && K(1) == IT2 && K(0) == IT3) || (K(3) == NUL && IS_OBJ(K(2)) && K(1) == NUL && K(0) == NUL));
        m->n -= 4;
        go(m, m->to);
        m->n += 4;
        push(m, OBJ);
        break;
    case MP_BC_BUILD_TUPLE: case MP_BC_BUILD_LIST: case MP_BC_BUILD_SET:
        objs(m, c);
        drop(m, c);
        push(m, op == MP_BC_BUILD_LIST ? LIST : op == MP_BC_BUILD_SET ? SET : c <= 255 - TUP ? TUP + c : OBJ);
        break;
    case MP_BC_BUILD_MAP: WANT(m->arg <= m->len); push(m, DICT); break;     /* (how many it will have) */
    case MP_BC_STORE_MAP: touch(m, 3); objs(m, 2); WANT(K(2) == DICT); drop(m, 2); break;
    case MP_BC_BUILD_SLICE: WANT(c == 2 || c == 3); objs(m, c); drop(m, c); push(m, OBJ); break;
    case MP_BC_STORE_COMP: {
        int t = c & 3, at = c >> 2, n = t == 1 ? 2 : 1;
        WANT(t < 3 && at >= n && at < m->n);
        objs(m, n);
        for(int i = 0; i < at; i++) WANT(K(i) != FIN);
        WANT(K(at) == (t == 0 ? LIST : t == 1 ? DICT : SET));
        drop(m, n);
        break;
    }
    case MP_BC_UNPACK_SEQUENCE: case MP_BC_UNPACK_EX:
        objs(m, 1);
        drop(m, 1);
        if(op == MP_BC_UNPACK_EX) c = (c & 0xff) + (c >> 8 & 0xff) + 1;
        room(m, c);
        while(c--) push(m, OBJ);
        break;
    case MP_BC_MAKE_FUNCTION: case MP_BC_MAKE_CLOSURE: kid_made(m, m->extra, false); break;
    case MP_BC_MAKE_FUNCTION_DEFARGS: case MP_BC_MAKE_CLOSURE_DEFARGS: kid_made(m, m->extra, true); break;
    case MP_BC_CALL_FUNCTION: call(m, false, false); break;
    case MP_BC_CALL_FUNCTION_VAR_KW: call(m, false, true); break;
    case MP_BC_CALL_METHOD: call(m, true, false); break;
    case MP_BC_CALL_METHOD_VAR_KW: call(m, true, true); break;
    case MP_BC_RETURN_VALUE: touch(m, 1); WANT(IS_OBJ(K(0)) || K(0) == CELL); return false;       /* (a class's body gives its __class__) */
    case MP_BC_RAISE_LAST: return false;
    case MP_BC_RAISE_OBJ: objs(m, 1); return false;
    case MP_BC_RAISE_FROM: objs(m, 2); return false;
    case MP_BC_YIELD_FROM: objs(m, 2); drop(m, 1); /* fall through */
    case MP_BC_YIELD_VALUE: WANT(m->f->flags & MP_SCOPE_FLAG_GENERATOR); objs(m, 1); K(0) = OBJ; break;
    case MP_BC_IMPORT_NAME: objs(m, 2); WANT(K(1) == INT); drop(m, 1); K(0) = MOD; break;
    case MP_BC_IMPORT_FROM: objs(m, 1); push(m, OBJ); break;
    case MP_BC_IMPORT_STAR: touch(m, 1); WANT(K(0) == MOD); drop(m, 1); break;
    default: refused(m);
    }
    return true;
}

/* where the instructions start and the jumps end, and how many of the places are variables */
static void check_layout(mpy_t *m, fun_t *f)
{
    int vars = f->n_pos + f->n_kwonly + !!(f->flags & MP_SCOPE_FLAG_VARARGS) + !!(f->flags & MP_SCOPE_FLAG_VARKEYWORDS);
    for(size_t pc = 0; pc < m->len; pc = m->next) {
        int op = decode(m, pc), l = local_of(m, op);
        m->mark[pc] |= START;
        if(l >= vars) vars = l + 1;
        if(MP_BC_FORMAT(op) == MP_BC_FORMAT_OFFSET) m->mark[m->to] |= TARGET;
    }
    for(size_t i = 0; i < m->len; i++) WANT(m->mark[i] != TARGET);
    uint8_t const *cell = m->ops - f->n_cell;
    for(size_t i = 0; i < f->n_cell; i++) if(cell[i] >= vars) vars = cell[i] + 1;
    WANT(vars <= (int)f->n_state);
    m->max = f->n_state - vars;
    for(int i = 0; i < f->closed; i++) m->cell[i] = 1;
    for(size_t i = 0; i < f->n_cell; i++) { WANT(!m->cell[cell[i]]); m->cell[cell[i]] = 1; }
}

static void check_fun(mpy_t *m, fun_t *f)
{
    mp_cstack_check();
    m->f = f;
    m->ops = f->code + f->ops;
    m->len = f->len - f->ops;
    m->n_tab = m->len / 32 + 1;
    m->mark = m_new0(uint8_t, m->len);
    m->cell = m_new0(uint8_t, f->n_state + 1);
    m->k = m_new0(uint8_t, f->n_state + 1);
    m->tab = m_new0(at_t *, m->n_tab);
    m->exc = m->excs = NULL;
    m->todo = NULL;
    m->n = m->fins = 0;
    check_layout(m, f);
    m->pc = 0;
    go(m, 0);
    for(at_t *a; (a = m->todo); ) {
        m->todo = a->todo;
        a->queued = false;
        m->n = a->n;
        m->exc = a->exc;
        memcpy(m->k, a->k, a->n);
        m->fins = 0;
        for(int i = 0; i < m->n; i++) m->fins += m->k[i] == FIN;
        for(m->pc = a->pc; ; m->pc = m->next) {
            mpy129_work(1);             /* (AC) */
            check_tries(m);
            if(!step(m, decode(m, m->pc))) break;
            WANT(m->next < m->len);
            if(m->mark[m->next] & TARGET) { go(m, m->next); break; }
        }
    }
    for(size_t i = 0; i < m->n_tab; i++) for(at_t *a = m->tab[i], *b; a; a = b) { b = a->next; m_free(a); }
    for(exc_t *e = m->excs, *b; e; e = b) { b = e->next; m_del(exc_t, e, 1); }
    m_del(at_t *, m->tab, m->n_tab);
    m_del(uint8_t, m->mark, m->len);
    m_del(uint8_t, m->cell, f->n_state + 1);
    m_del(uint8_t, m->k, f->n_state + 1);
    for(size_t i = 0; i < f->n_kid; i++) if(f->kid[i].closed >= 0) check_fun(m, f->kid + i);
}

//--- import (py/builtinimport.c) ------------------------------------------------------------------------

typedef struct { nlr_jump_callback_node_t cb; char *t; } text_t;
static void text_free(void *t) { free(((text_t *)t)->t); }

void mp_raw_code_load_file(qstr name, mp_compiled_module_t *cm)
{
    int n;
    text_t t;
    int r = mpy_fs_read(qstr_str(name), &t.t, &n);
    if(r) mp_raise_OSError(r < 0 && r > PYFS_PROTECTED ? -r : MP_ENOENT);
    nlr_push_jump_callback(&t.cb, text_free);
    mpy_t m = { .name = name, .cx = cm->context };
    m.p = (uint8_t const *)t.t;
    m.end = m.p + n;
    if(n < 4 || m.p[0] != 'M') mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q is not an .mpy file"), name);
    if(m.p[1] != MPY_VERSION) mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q is .mpy version %d, not %d: use mpy-cross 1.29"), name, m.p[1], MPY_VERSION);
    if(MPY_FEATURE_DECODE_ARCH(m.p[2]) != MP_NATIVE_ARCH_NONE) mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%q has native code"), name);
    if(m.p[2] & ~3 || m.p[3] > MP_SMALL_INT_BITS) refused(&m);
    m.p += 4;
    m.n_qstr = count(&m);
    m.n_obj = count(&m);
    if(!m.n_qstr) damaged(&m);                          /* (the first is the script's name) */
    mp_module_context_alloc_tables(m.cx, m.n_qstr, m.n_obj);
    memset(m.cx->constants.obj_table, 0, m.n_obj * sizeof(mp_obj_t));
    for(size_t i = 0; i < m.n_qstr; i++) m.cx->constants.qstr_table[i] = load_qstr(&m);
    for(size_t i = 0; i < m.n_obj; i++) m.cx->constants.obj_table[i] = load_obj(&m);
    fun_t *f = m_new0(fun_t, 1);
    load_fun(&m, f);
    if(f->flags || f->n_pos || f->n_kwonly) refused(&m);
    f->closed = 0;
    nlr_pop_jump_callback(true);                        /* (the file's text is not needed any more) */
    check_fun(&m, f);
    cm->rc = f->rc;
}
