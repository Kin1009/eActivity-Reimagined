/* V200PY129: the modules written in Python (pylib/*.py), deflated by tools/mkpylib.py */
#pragma once
#include <stdint.h>
typedef struct { char const *name; uint8_t const *z; uint16_t zlen, len; } pylib_t;
extern pylib_t const mpy129_pylib[];
extern int const mpy129_pylib_n;
