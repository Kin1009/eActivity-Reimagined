/* V110PYTHON: MicroPython's port half for CG100+ (mpy.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "py/compile.h"
#include "py/runtime.h"
#include "py/gc.h"
#include "py/stackctrl.h"
#include "py/mperrno.h"
#include "py/lexer.h"
#include "py/builtin.h"
#include "mpy.h"
#include "../src/coldstr.h"

/* Casio's heap is 1 MB; on the calculator the largest piece there is, up to that */
#define HEAP_MAX (1024 * 1024 * (sizeof(void *) / 4))
#define HEAP_MIN (64 * 1024)
#define HEAP_REST (128 * 1024)
/* Casio's scripts can call 98 deep (cgemu: def g(n): g(n+1)) */
int mpy_pystack = 4096;
#define PYSTACK (mpy_pystack * (int)(sizeof(void *) / 4))
#define STACK_MAX ((MPY_STACK - 4096) * (sizeof(void *) / 4))

static char *heap;
static int heap_n;
static uint8_t *pystack;
static char *stack_top;
static bool err_out;
bool mpy_stopped, mpy_ok = true;
int mpy_ticks;

int mpy_heap_size(void) { return heap_n; }
bool mpy_running(void) { return heap != NULL; }

bool mpy_start(void)
{
    if(heap) return true;
    LATE(python);       /* the interpreter's own constants (coldstr.h) */
    pystack = malloc(PYSTACK);
    if(!pystack) return false;
    for(heap_n = HEAP_MAX; heap_n >= HEAP_MIN; heap_n -= 32 * 1024)
        if((heap = malloc(heap_n))) {
            /* the app needs some too: the list of the storage's files (31 KB), a file's text. With none left an import said
               "no module named" of a file that is there */
            void *rest = malloc(HEAP_REST);
            free(rest);
            if(rest) break;
            free(heap);
            heap = NULL;
        }
    if(!heap) { free(pystack); pystack = NULL; return false; }
    char here;
    stack_top = &here;
    mp_stack_ctrl_init();
    mp_stack_set_limit(STACK_MAX);
    mp_pystack_init(pystack, pystack + PYSTACK);
    gc_init(heap, heap + heap_n);
    mp_init();
    return true;
}

void mpy_stop(void)
{
    if(!heap) return;
    mp_deinit();
    free(heap);
    free(pystack);
    heap = NULL;
    pystack = NULL;
}

bool mpy_syntax_ok(char const *s, int n)
{
    char here, *was = stack_top;
    stack_top = &here;
    mp_stack_set_top(&here);
    nlr_buf_t nlr;
    bool ok = false;
    if(nlr_push(&nlr) == 0) {
        mp_lexer_t *lex = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, s, n, 0);
        qstr source = lex->source_name;
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_FILE_INPUT);
        mp_compile(&tree, source, MP_EMIT_OPT_NONE, false);
        nlr_pop();
        ok = true;
    }
    stack_top = was;
    return ok;
}

static bool line_run(char const *line);
bool mpy_line(char const *line) { return mpy_ok = line_run(line); }
static bool line_run(char const *line)
{
    char here;
    stack_top = &here;
    mp_stack_set_top(&here);
    mpy_stopped = false;
    mpy_ticks = 0;
    MP_STATE_VM(mp_pending_exception) = MP_OBJ_NULL;
    err_out = false;
    nlr_buf_t nlr;
    if(nlr_push(&nlr) == 0) {
        mp_lexer_t *lex = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, line, strlen(line), 0);
        qstr source = lex->source_name;
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_SINGLE_INPUT);
        mp_obj_t f = mp_compile(&tree, source, MP_EMIT_OPT_NONE, true);
        mp_call_function_0(f);
        nlr_pop();
        return true;
    }
    MP_STATE_VM(mp_pending_exception) = MP_OBJ_NULL;
    mp_obj_t e = MP_OBJ_FROM_PTR(nlr.ret_val);
    if(mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(mp_obj_get_type(e)), MP_OBJ_FROM_PTR(&mp_type_SystemExit))) return true;
    mpy_stopped = mp_obj_get_type(e) == &mp_type_KeyboardInterrupt;
    err_out = true;
    if(nlr_push(&nlr) == 0) {
        mp_obj_print_exception(&mp_plat_print, e);
        nlr_pop();
    }
    err_out = false;
    return false;
}

void mpy_out(char const *s, unsigned n) { mpy_app_out(s, n, err_out); }

void mpy_poll(void)
{
    mpy_ticks = MICROPY_VM_HOOK_COUNT;
    if(mpy_app_ac()) MP_STATE_VM(mp_pending_exception) = MP_OBJ_FROM_PTR(&MP_STATE_VM(mp_kbd_exception));
}

int mpy_readline(vstr_t *line, char const *prompt)
{
    (void)prompt;
    char b[256];
    int n = mpy_app_input(b, sizeof b);
    if(n < 0) return 3;
    vstr_add_strn(line, b, n);
    return 0;
}

/* the registers are roots too: setjmp puts them on the stack */
static void __attribute__((noinline)) gc_roots(void)
{
    jmp_buf regs;
    setjmp(regs);
    char *volatile low = (char *)&regs;
    gc_collect_root((void **)low, (stack_top - low) / sizeof(void *));
}

void gc_collect(void)
{
    gc_collect_start();
    gc_roots();
    gc_collect_end();
}

mp_import_stat_t mp_import_stat(char const *path)
{
    int l = strlen(path);
    if(l > 3 && !strcmp(path + l - 3, ".py")) {
        int n;
        char *t = mpy_app_file(path, &n);
        if(!t) return MP_IMPORT_STAT_NO_EXIST;
        free(t);
        return MP_IMPORT_STAT_FILE;
    }
    return mpy_app_dir(path) ? MP_IMPORT_STAT_DIR : MP_IMPORT_STAT_NO_EXIST;
}

mp_lexer_t *mp_lexer_new_from_file(char const *name)
{
    int n;
    char *t = mpy_app_file(name, &n);
    if(!t) mp_raise_OSError(MP_ENOENT);
    char *m = m_new_maybe(char, n + 1);     /* into the scripts' heap: an error on the way leaves nothing behind */
    if(!m) { free(t); m_malloc_fail(n + 1); }
    memcpy(m, t, n);
    free(t);
    return mp_lexer_new_from_str_len(qstr_from_str(name), m, n, n + 1);
}

/* open() is there and does nothing, as on the OS */
STATIC mp_obj_t mpy_open(size_t n, mp_obj_t const *args, mp_map_t *kw)
{
    (void)n; (void)args; (void)kw;
    return mp_const_none;
}
MP_DEFINE_CONST_FUN_OBJ_KW(mpy_open_obj, 1, mpy_open);

void nlr_jump_fail(void *val) { (void)val; abort(); }
#ifndef NDEBUG
void __assert_func(char const *f, int l, char const *fn, char const *e) { (void)f; (void)l; (void)fn; (void)e; abort(); }
#endif
