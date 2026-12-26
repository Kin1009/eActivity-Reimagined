/* V110PYTHON: the interpreter (MicroPython 1.9.4, MIT: LICENSE) as the Python app uses it. Nothing here draws. */
#ifndef MPY_H
#define MPY_H
#include <stdbool.h>
#include <stdint.h>

/* The heap for scripts, malloc'd; false: no memory. mpy_stop frees it (Casio's "SHELL Initialized") */
bool mpy_start(void);
extern int mpy_pystack;                 /* bytes for the calls under way: 4096, Casio's 98 deep */
void mpy_stop(void);
bool mpy_running(void);                 /* started */
/* One line of the Shell run; what it prints goes through mpy_app_out. false: it ended in an error */
bool mpy_line(char const *line);
/* the last mpy_line ended with the script stopped by AC */
extern bool mpy_stopped;
/* ... and whether it ended without an error */
extern bool mpy_ok;
/* a file's text has no syntax error (compiled, not run) */
bool mpy_syntax_ok(char const *s, int n);
/* the stack a script needs (py_run.c gives it one of its own) */
#define MPY_STACK (48 * 1024)
/* bytes of the scripts' heap */
int mpy_heap_size(void);

/* from the app (py_shell.c; the tests' harness has its own) */
void mpy_app_out(char const *s, unsigned n, bool error);
int mpy_app_input(char *out, int max);  /* input(): the line's length, -1: AC */
bool mpy_app_ac(void);                  /* AC has been pressed */
char *mpy_app_file(char const *name, int *n);   /* a file's text, malloc'd; NULL: no such file */
bool mpy_app_dir(char const *name);

/* the drawing screen (casioplot; py_draw.c) */
void mpy_draw_pixel(int x, int y, uint16_t c);
int mpy_draw_get(int x, int y);
void mpy_draw_text(int x, int y, char const *s, uint16_t c, int size);
void mpy_draw_show(void);
void mpy_draw_clear(void);
int mpy_draw_key(void);
#endif
