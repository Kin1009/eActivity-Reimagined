/* V110PYTHON: MicroPython 1.9.4 set up as Casio's Python app has it (OS 02.20): the same built-ins, modules and
   messages, switch for switch, found by running the same lines in both (tests/v101pythontest.py, "language").
   What is off here is missing on the OS too (enumerate, sys, str.center ...). */
#ifndef MPY_CONFIG_H
#define MPY_CONFIG_H
#include <stdint.h>
#include <alloca.h>
#include "rename.h"

#define MICROPY_ENABLE_COMPILER     (1)
#define MICROPY_QSTR_BYTES_IN_HASH  (2)
#define MICROPY_ALLOC_PATH_MAX      (256)
#define MICROPY_ALLOC_PARSE_CHUNK_INIT (16)
#define MICROPY_COMP_MODULE_CONST   (0)
#define MICROPY_COMP_CONST          (0)
#define MICROPY_COMP_DOUBLE_TUPLE_ASSIGN (1)
#define MICROPY_COMP_TRIPLE_TUPLE_ASSIGN (0)
#define MICROPY_OPT_COMPUTED_GOTO   (1)
#define MICROPY_MEM_STATS           (0)
#define MICROPY_DEBUG_PRINTERS      (0)
#define MICROPY_ENABLE_GC           (1)
#define MICROPY_GC_ALLOC_THRESHOLD  (0)
#define MICROPY_STACK_CHECK         (1)
#define MICROPY_ENABLE_PYSTACK      (1)
#define MICROPY_KBD_EXCEPTION       (1)
#define MICROPY_ENABLE_SOURCE_LINE  (1)
#define MICROPY_ENABLE_DOC_STRING   (0)
#define MICROPY_ERROR_REPORTING     (MICROPY_ERROR_REPORTING_DETAILED)
#define MICROPY_BUILTIN_METHOD_CHECK_SELF_ARG (1)
#define MICROPY_CPYTHON_COMPAT      (0)
#define MICROPY_USE_INTERNAL_ERRNO  (1)
#define MICROPY_USE_INTERNAL_PRINTF (0)
#define MICROPY_LONGINT_IMPL        (MICROPY_LONGINT_IMPL_MPZ)
#define MICROPY_FLOAT_IMPL          (MICROPY_FLOAT_IMPL_DOUBLE)
#define MICROPY_PY_DELATTR_SETATTR  (0)
#define MICROPY_PY_ASYNC_AWAIT      (0)
#define MICROPY_PY_BUILTINS_BYTEARRAY (0)
#define MICROPY_PY_BUILTINS_MEMORYVIEW (0)
#define MICROPY_PY_BUILTINS_ENUMERATE (0)
#define MICROPY_PY_BUILTINS_FILTER  (0)
#define MICROPY_PY_BUILTINS_FROZENSET (0)
#define MICROPY_PY_BUILTINS_REVERSED (0)
#define MICROPY_PY_BUILTINS_SET     (1)
#define MICROPY_PY_BUILTINS_SLICE   (1)
#define MICROPY_PY_BUILTINS_PROPERTY (0)
#define MICROPY_PY_BUILTINS_MIN_MAX (1)
#define MICROPY_PY_BUILTINS_INPUT   (1)
#define MICROPY_PY___FILE__         (1)
#define MICROPY_PY_GC               (0)
#define MICROPY_PY_ARRAY            (0)
#define MICROPY_PY_ATTRTUPLE        (0)
#define MICROPY_PY_COLLECTIONS      (0)
#define MICROPY_PY_MATH             (1)
#define MICROPY_PY_CMATH            (0)
#define MICROPY_PY_IO               (0)
#define MICROPY_PY_STRUCT           (0)
#define MICROPY_PY_SYS              (0)
#define MICROPY_NLR_SETJMP          (1)
#define MICROPY_PY_URANDOM          (1)
#define MICROPY_PY_URANDOM_EXTRA_FUNCS (1)

#define MICROPY_MAKE_POINTER_CALLABLE(p) (p)
#if __SIZEOF_POINTER__ == 8
typedef long mp_int_t;
typedef unsigned long mp_uint_t;
#define UINT_FMT "%lu"
#define INT_FMT "%ld"
#else
typedef int mp_int_t;
typedef unsigned mp_uint_t;
#define UINT_FMT "%u"
#define INT_FMT "%d"
#endif
typedef long mp_off_t;

void mpy_out(char const *s, unsigned n);        /* port.c: a print */
#define MP_PLAT_PRINT_STRN(str, len) mpy_out(str, len)

extern const struct _mp_obj_fun_builtin_var_t mpy_open_obj;
extern const struct _mp_obj_module_t mp_module_urandom, mpy_module_casioplot;
#define MICROPY_PORT_BUILTINS { MP_ROM_QSTR(MP_QSTR_open), MP_ROM_PTR(&mpy_open_obj) },
#define MICROPY_PORT_BUILTIN_MODULES \
    { MP_ROM_QSTR(MP_QSTR_random), MP_ROM_PTR(&mp_module_urandom) }, \
    { MP_ROM_QSTR(MP_QSTR_casioplot), MP_ROM_PTR(&mpy_module_casioplot) },

/* a running script looks at the keys now and then: AC stops it */
extern int mpy_ticks;
void mpy_poll(void);
#define MICROPY_VM_HOOK_COUNT 512
#define MICROPY_VM_HOOK_LOOP if(--mpy_ticks <= 0) mpy_poll();

#define MP_STATE_PORT MP_STATE_VM
#define MICROPY_PORT_ROOT_POINTERS
#endif
