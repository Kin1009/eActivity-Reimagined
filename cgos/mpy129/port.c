/* PY129: MicroPython 1.29's port half for CG100+ (mpy129.h). As cgos/mpy/port.c, on the same stack of its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "py/builtin.h"
#include "py/compile.h"
#include "py/runtime.h"
#include "py/gc.h"
#include "py/cstack.h"
#include "py/mperrno.h"
#include "py/lexer.h"
#include "py/mphal.h"
#include "py/stream.h"
#include "mpy129.h"
#include "pylib.h"
#include "../src/inflate.h"
#include "../src/coldstr.h"

#define HEAP_MAX (1024 * 1024 * (sizeof(void *) / 4))
#define HEAP_MIN (64 * 1024)
#define HEAP_REST (128 * 1024)
#define PYSTACK (mpy_pystack * (int)(sizeof(void *) / 4))
#define STACK_MAX ((MPY_STACK - 4096) * (sizeof(void *) / 4))

/* (py_run.c has them: it can give them back while this part is closed) */
extern char *mpy129_heap;
extern int mpy129_heap_n;
extern uint8_t *mpy129_pystack;
#ifndef __sh__          /* (the PC's test programs have the interpreter without py_run.c) */
__attribute__((weak)) char *mpy129_heap;
__attribute__((weak)) int mpy129_heap_n;
__attribute__((weak)) uint8_t *mpy129_pystack;
#endif
#define heap mpy129_heap
#define heap_n mpy129_heap_n
#define pystack mpy129_pystack
static char *stack_top;
static bool err_out;
void mpy129_files_settle(char const *path);
void mpy129_files_end(void);            /* modfiles.c: what was written goes to the storage */

bool mpy129_running(void) { return heap != NULL; }

bool mpy129_start(void)
{
    if(heap) return true;
    *mpy129_cwd = 0;
    LATE(pyplus);       /* the interpreter's own constants (coldstr.h) */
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
    mp_cstack_init_with_top(&here, STACK_MAX);
    mp_pystack_init(pystack, pystack + PYSTACK);
    gc_init(heap, heap + heap_n);
    mp_init();
    MP_STATE_VM(mpy129_files) = NULL;   /* (what the last run left open was written; its memory is gone) */
    return true;
}

void mpy129_stop(void)
{
    if(!heap) return;
    mp_deinit();
    free(heap);
    free(pystack);
    heap = NULL;
    pystack = NULL;
}

bool mpy129_syntax_ok(char const *s, int n)
{
    char here, *was = stack_top;
    stack_top = &here;
    mp_cstack_init_with_top(&here, STACK_MAX);
    nlr_buf_t nlr;
    bool ok = false;
    if(nlr_push(&nlr) == 0) {
        mp_lexer_t *lex = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, s, n, 0);
        qstr source = lex->source_name;
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_FILE_INPUT);
        mp_compile(&tree, source, false);
        nlr_pop();
        ok = true;
    }
    stack_top = was;
    if(was) mp_cstack_init_with_top(was, STACK_MAX);
    return ok;
}

/* an error's words, as the Shell shows them; true: it was only sys.exit() */
static bool tell(mp_obj_t e)
{
    if(mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(mp_obj_get_type(e)), MP_OBJ_FROM_PTR(&mp_type_SystemExit))) return true;
    mpy_stopped = mp_obj_get_type(e) == &mp_type_KeyboardInterrupt;
    nlr_buf_t nlr;
    err_out = true;
    if(nlr_push(&nlr) == 0) {
        mp_obj_print_exception(&mp_plat_print, e);
        nlr_pop();
    }
    err_out = false;
    return false;
}

static bool line_run(char const *line)
{
    nlr_buf_t nlr;
    if(nlr_push(&nlr) == 0) {
        mp_lexer_t *lex = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, line, strlen(line), 0);
        qstr source = lex->source_name;
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_SINGLE_INPUT);
        mp_obj_t f = mp_compile(&tree, source, true);
        mp_call_function_0(f);
        nlr_pop();
        return true;
    }
    MP_STATE_THREAD(mp_pending_exception) = MP_OBJ_NULL;
    return tell(MP_OBJ_FROM_PTR(nlr.ret_val));
}

bool mpy129_line(char const *line)
{
    char here;
    stack_top = &here;
    mp_cstack_init_with_top(&here, STACK_MAX);
    mpy_stopped = false;
    mpy129_ticks = 0;
    MP_STATE_THREAD(mp_pending_exception) = MP_OBJ_NULL;
    err_out = false;
    bool ok = line_run(line), stopped = mpy_stopped;
    /* what the script wrote and did not close: safe before the line is done, also after an error or AC */
    for(bool more = true; more; ) {     /* (one that cannot be written does not keep the others from it) */
        nlr_buf_t nlr;
        if(nlr_push(&nlr) == 0) {
            mpy129_files_end();
            nlr_pop();
            more = false;
        }
        else ok = tell(MP_OBJ_FROM_PTR(nlr.ret_val)) && ok;
    }
    MP_STATE_THREAD(mp_pending_exception) = MP_OBJ_NULL;
    mpy_stopped = stopped;
    return mpy_ok = ok;
}

void mpy129_poll(void);
void mpy129_out(char const *s, unsigned n)
{
    mpy_app_out(s, n, err_out);
    mpy129_work(1 + n / 8);
}

void mpy129_poll(void)
{
    mpy129_ticks = MICROPY_VM_HOOK_COUNT;
    if(mpy_app_ac()) mp_sched_keyboard_interrupt();
}
void mpy129_work(int n)
{
    if((mpy129_ticks -= n) > 0 || err_out) return;      /* (an error's words are told to the end) */
    mpy129_poll();
    mp_handle_pending(true);
}

int mpy129_readline(vstr_t *line, char const *prompt)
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

//--- the clock -----------------------------------------------------------------------------------

mp_uint_t mp_hal_ticks_ms(void) { return mpy_app_ms(); }
mp_uint_t mp_hal_ticks_us(void) { return mpy_app_ms() * 1000u; }     /* (the clock has milliseconds) */
/* the calculator's clock has whole seconds: the milliseconds between them are counted from the first look */
uint64_t mpy129_time_ms(void)
{
    static int64_t off;
    int64_t rtc = ((int64_t)mpy_app_clock() + 946684800) * 1000, ms = mpy_app_ms(), d = rtc - (ms + off);
    if(d > 1000 || d < -1000) off = rtc - ms;
    return (uint64_t)(ms + off);
}
uint64_t mp_hal_time_ns(void) { return mpy129_time_ms() * 1000000; }
unsigned long mpy129_seed(void) { return mpy_app_clock() ^ mpy_app_ms() * 2654435761u; }
void mp_hal_delay_ms(mp_uint_t ms)
{
    uint32_t from = mpy_app_ms();
    while(1) {
        mpy129_poll();                  /* AC ends a pause at once */
        mp_handle_pending(true);
        uint32_t gone = mpy_app_ms() - from;
        if(gone >= ms) return;
        mpy_app_sleep(ms - gone > 50 ? 50 : (int)(ms - gone));
    }
}
void mp_hal_delay_us(mp_uint_t us) { mp_hal_delay_ms((us + 999) / 1000); }

//--- sys.stdin, stdout, stderr: the Shell --------------------------------------------------------

static mp_uint_t std_write(mp_obj_t self, void const *b, mp_uint_t n, int *err)
{
    (void)self; (void)err;
    mpy129_out(b, n);
    return n;
}
static mp_uint_t std_read(mp_obj_t self, void *b, mp_uint_t n, int *err)
{
    (void)self; (void)b; (void)n;
    *err = MP_EPERM;                    /* (input() is the way to ask) */
    return MP_STREAM_ERROR;
}
static mp_uint_t std_ioctl(mp_obj_t self, mp_uint_t what, uintptr_t arg, int *err)
{
    (void)self; (void)arg;
    if(what == MP_STREAM_FLUSH) return 0;
    *err = MP_EINVAL;
    return MP_STREAM_ERROR;
}
static mp_rom_map_elem_t const std_table[] = {
    { MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&mp_stream_write_obj) },
    { MP_ROM_QSTR(MP_QSTR_flush), MP_ROM_PTR(&mp_stream_flush_obj) },
};
static MP_DEFINE_CONST_DICT(std_dict, std_table);
static mp_stream_p_t const std_p = { .read = std_read, .write = std_write, .ioctl = std_ioctl, .is_text = true };
static MP_DEFINE_CONST_OBJ_TYPE(std_type, MP_QSTR_TextIOWrapper, MP_TYPE_FLAG_NONE, protocol, &std_p, locals_dict, &std_dict);
typedef struct { mp_obj_base_t base; } std_obj_t;
std_obj_t const mp_sys_stdin_obj = { { &std_type } }, mp_sys_stdout_obj = { { &std_type } }, mp_sys_stderr_obj = { { &std_type } };

//--- import ----------------------------------------------------------------------------------------

/* a module of pylib/, "statistics.py"; a file of the user's with the name goes before it */
static pylib_t const *own_module(char const *path)
{
    if(!strcmp(path, "ujson.py")) path++;
    int k = (int)strlen(path) - 3;
    if(k > 0 && !strcmp(path + k, ".py")) for(int i = 0; i < mpy129_pylib_n; i++)
        if((int)strlen(mpy129_pylib[i].name) == k && !memcmp(mpy129_pylib[i].name, path, k)) return mpy129_pylib + i;
    return NULL;
}
mp_import_stat_t mp_import_stat(char const *path)
{
    int size;
    mpy129_files_settle(path);
    int r = mpy_fs_stat(path, &size);
    if(r != PYFS_FILE && r != PYFS_FOLDER && own_module(path)) {
        /* (the user's NAME.mpy goes before it too; NAME.py is looked for first) */
        char t[24];
        snprintf(t, sizeof t, "%s", path);
        strcpy(strrchr(t, '.'), ".mpy");
        if(mpy_fs_stat(t, &size) != PYFS_FILE) return MP_IMPORT_STAT_FILE;
    }
    return r == PYFS_FILE ? MP_IMPORT_STAT_FILE : r == PYFS_FOLDER ? MP_IMPORT_STAT_DIR : MP_IMPORT_STAT_NO_EXIST;
}

mp_lexer_t *mp_lexer_new_from_file(qstr name)
{
    int n;
    pylib_t const *own = own_module(qstr_str(name));
    if(own) {
        int r = mpy_fs_stat(qstr_str(name), &n);
        if(r != PYFS_FILE) {
            char *m = m_new(char, own->len + 1), as[24] = "@";      /* (@: an error's lines in it are not told: py/obj.c) */
            strcat(as, own->name);
            if(zinflate_packed((uint8_t *)m, own->len, own->z, own->zlen) != own->len) m_malloc_fail(own->len);
            return mp_lexer_new_from_str_len(qstr_from_str(as), m, own->len, own->len + 1);
        }
    }
    char *t = mpy_app_file(qstr_str(name), &n);
    if(!t) mp_raise_OSError(MP_ENOENT);
    char *m = m_new_maybe(char, n + 1);     /* into the scripts' heap: an error on the way leaves nothing behind */
    if(!m) { free(t); m_malloc_fail(n + 1); }
    memcpy(m, t, n);
    free(t);
    return mp_lexer_new_from_str_len(name, m, n, n + 1);
}

void nlr_jump_fail(void *val) { (void)val; abort(); }
mp_uint_t mp_hal_ticks_cpu(void) { return mp_hal_ticks_us(); }
