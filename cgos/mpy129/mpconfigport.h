/* CG100+ (PY129): MicroPython 1.29 for the Python app with the + on. With the + off the app runs Casio's own 1.9.4
   (cgos/mpy), switch for switch; here the language has what a Python book uses, and files and time. */
#ifndef MPY129_CONFIG_H
#define MPY129_CONFIG_H
#include <stdint.h>
#include <limits.h>
#include <alloca.h>
#ifndef SSIZE_MAX
#define SSIZE_MAX __PTRDIFF_MAX__       /* (fxlibc has none) */
#endif
#ifndef MPY129_OWN_NAMES                /* (tools/mkmpy129.py) */
#include "rename.h"
#endif

#define MICROPY_CONFIG_ROM_LEVEL    (MICROPY_CONFIG_ROM_LEVEL_EXTRA_FEATURES)

#define MICROPY_ENABLE_COMPILER     (1)
#define MICROPY_ENABLE_GC           (1)
#define MICROPY_ENABLE_FINALISER    (0)
#define MICROPY_ENABLE_PYSTACK      (1)
#define MICROPY_STACK_CHECK         (1)
#define MICROPY_NLR_SETJMP          (1)
#define MICROPY_KBD_EXCEPTION       (1)
#define MICROPY_ENABLE_SCHEDULER    (0)
#define MICROPY_ENABLE_SOURCE_LINE  (1)
#define MICROPY_ENABLE_EXTERNAL_IMPORT (1)
#define MICROPY_PERSISTENT_CODE_LOAD (1)        /* (.mpy: mpyload.c, not py/persistentcode.c) */
#define MICROPY_HAS_FILE_READER     (1)
#define MICROPY_ALLOC_PATH_MAX      (256)
#define MICROPY_ALLOC_PARSE_CHUNK_INIT (16)
#define MICROPY_COMP_CONST          (0)         /* (const and any other name stay the script's own) */
#define MICROPY_COMP_MODULE_CONST   (0)
#define MICROPY_ERROR_REPORTING     (MICROPY_ERROR_REPORTING_DETAILED)
#define MICROPY_WARNINGS            (0)
#define MICROPY_LONGINT_IMPL        (MICROPY_LONGINT_IMPL_MPZ)
#define MICROPY_FLOAT_IMPL          (MICROPY_FLOAT_IMPL_DOUBLE)
#define MICROPY_FLOAT_FORMAT_IMPL   (MICROPY_FLOAT_FORMAT_IMPL_APPROX)     /* (the PC's long double is not here) */
#define MICROPY_USE_INTERNAL_ERRNO  (1)
#define MICROPY_USE_INTERNAL_PRINTF (0)
#define MICROPY_HELPER_REPL         (0)
#define MICROPY_REPL_EVENT_DRIVEN   (0)
#define MICROPY_READER_VFS          (0)
#define MICROPY_VFS                 (0)
#define MICROPY_EPOCH_IS_1970       (1)

/* the letters are one byte each here, as in the Editor and on the screen */
#define MICROPY_PY_BUILTINS_STR_UNICODE (0)
#define MICROPY_PY_BUILTINS_HELP    (0)
#define MICROPY_PY_BUILTINS_INPUT   (1)
#define MICROPY_PY_BUILTINS_COMPILE (1)
#define MICROPY_PY_ASYNC_AWAIT      (0)
#define MICROPY_PY_ASYNCIO          (0)
#define MICROPY_PY_THREAD           (0)
#define MICROPY_PY_MICROPYTHON      (0)
#define MICROPY_PY_MATH_SPECIAL_FUNCTIONS (1)
#define MICROPY_PY_MATH_FACTORIAL   (1)
#define MICROPY_PY_MATH_ISCLOSE     (1)
#define MICROPY_PY_CMATH            (1)
#define MICROPY_PY_SYS_PATH_ARGV_DEFAULTS (1)
#define MICROPY_PY_SYS_STDFILES     (1)         /* (print(..., file=f)) */
#define MICROPY_PY_SYS_STDIO_BUFFER (0)
#define MICROPY_PY_SYS_PLATFORM     "cg100"
#define MICROPY_PY_SYS_MAXSIZE      (1)
#define MICROPY_PY_SYS_PS1_PS2      (0)
#define MICROPY_PY_SYS_SETTRACE     (0)
#define MICROPY_PY_IO               (1)
#define MICROPY_PY_IO_IOBASE        (0)
#define MICROPY_PY_ERRNO            (1)
/* (those open() and os can say; no network) */
#define MICROPY_PY_ERRNO_LIST X(EPERM) X(ENOENT) X(EIO) X(EBADF) X(ENOMEM) X(EACCES) X(EEXIST) X(ENOTDIR) X(EISDIR) X(EINVAL) X(ENOSPC) X(EROFS)
#define MICROPY_PY_COLLECTIONS_DEQUE (1)
#define MICROPY_PY_UCTYPES          (0)
#define MICROPY_PY_DEFLATE          (0)
#define MICROPY_PY_HASHLIB          (0)
#define MICROPY_PY_CRYPTOLIB        (0)
#define MICROPY_PY_BINASCII         (1)
#define MICROPY_PY_BINASCII_CRC32   (0)
#define MICROPY_PY_JSON             (0)         /* (modjson.c and pylib/json.py) */
#define MICROPY_PY_RE               (1)
#define MICROPY_PY_RE_MATCH_GROUPS  (1)
#define MICROPY_PY_RE_MATCH_SPAN_START_END (1)
#define MICROPY_PY_HEAPQ            (1)
#define MICROPY_PY_RANDOM           (1)
#define MICROPY_PY_RANDOM_EXTRA_FUNCS (1)
#define MICROPY_PY_RANDOM_SEED_INIT_FUNC (mpy129_seed())
#define MICROPY_PY_OS               (0)         /* (modfiles.c is the os module) */
#define MICROPY_PY_SELECT           (0)
#define MICROPY_PY_MACHINE          (0)
#define MICROPY_PY_FRAMEBUF         (0)
#define MICROPY_PY_WEBSOCKET        (0)
#define MICROPY_PY_PLATFORM         (0)
#define MICROPY_PY_WEAKREF          (0)
#define MICROPY_PY_TSTRINGS         (0)
#define MICROPY_PY_TIME             (1)
#define MICROPY_PY_TIME_GMTIME_LOCALTIME_MKTIME (1)
#define MICROPY_PY_TIME_TIME_TIME_NS (1)
#define MICROPY_PY_TIME_INCLUDEFILE "modtime_cg.h"

#define MICROPY_HW_BOARD_NAME       "fx-CG100"
#define MICROPY_HW_MCU_NAME         "SH-4A"

typedef long mp_off_t;

unsigned long mpy129_seed(void);
void mpy129_out(char const *s, unsigned n);     /* port.c: a print */
#define MP_PLAT_PRINT_STRN(str, len) mpy129_out(str, len)

/* a running script looks at the keys now and then: AC stops it */
extern int volatile mpy129_ticks;   // (src/py_run.c: the clock's tick makes it 0)
void mpy129_poll(void);
/* ... and in what runs for long with no line of the script: whole numbers of many figures, sum(range(10**9)), a long print,
   a pattern that tries for ever; n: about a line of a script each */
void mpy129_work(int n);
#define MICROPY_VM_HOOK_COUNT 512
#define MICROPY_VM_HOOK_LOOP if(--mpy129_ticks <= 0) mpy129_poll();

#define MP_STATE_PORT MP_STATE_VM
#endif
