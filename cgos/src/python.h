/* CG100+ (V110PYTHON): the Python app (HOME badge D). python.c: the Editor, the Shell's screen, the menus and the
   files; py_text.c: the coloured text, Casio's Catalog table and what the Variable list takes from a file; py_run.c:
   the interpreter on a stack of its own, and the drawing screen: MicroPython 1.9.4, Casio's (cgos/mpy), or with the
   + on 1.29 (cgos/mpy129), which also has files and time; py_fs.c: the files of its scripts. */
#ifndef PYTHON_H
#define PYTHON_H
#include "os.h"

#define PY_COL    10                    /* a character's width */
#define PY_ROW    18
#define PY_TOP    24                    /* the first row */
#define PY_ROWS   9                     /* whole rows in view */
#define PY_LINE   255                   /* a line's most characters (measured) */
#define PY_LINES  300                   /* a file's most lines (measured) */

//--- py_text.c ------------------------------------------------------------------------------
/* The colours of one line, s[0..n), into col (a palette_t's index); state: 0, or the string an earlier line left
   open. Returns the state after it */
enum { PC_TEXT, PC_WORD, PC_CLASS, PC_NUMBER, PC_OP, PC_COMMENT, PC_STRING, PC_TRIPLE };
extern uint16_t const py_ink[];
int py_colour(char const *s, int n, int state, uint8_t *col);
void py_char(int x, int y, uint16_t c, unsigned ch);     /* frame coordinates */
/* V200CHARS: with the + on a text is UTF-8: a character may be several bytes and is one column (off, as Casio's: a byte each) */
int py_step(char const *s, int n);          /* the bytes of the character at s, n left */
int py_back(char const *s, int at);         /* ... of the one before s[at] */
int py_columns(char const *s, int n);       /* the columns s[0..n) takes */
int py_place(char const *s, int n, int col);    /* the byte at column col (n: past the end) */
int py_put(int x, int y, uint16_t c, char const *s, int n);     /* the character at s drawn; its columns */
/* Casio's table (Catalog and the suggestions), read from the OS in flash; 0: another OS, no table */
typedef struct { char const *pre, *post, *label, *all; uint32_t mask; } py_word_t;
enum { PW_BUILTIN = 1, PW_MATH = 2, PW_SYMBOL = 4, PW_RANDOM = 8, PW_CASIOPLOT = 0x10, PW_PYPLOT = 0x20, PW_TURTLE = 0x40,
       PW_ALL = 0x100, PW_HIDDEN = 0x200,
       /* PY129 (+ on): the libraries */
       PW_OS = 0x400, PW_TIME = 0x800, PW_ARRAY = 0x1000, PW_BINASCII = 0x2000, PW_CMATH = 0x4000, PW_COLLECTIONS = 0x8000,
       PW_DATETIME = 0x10000, PW_ERRNO = 0x20000, PW_FRACTIONS = 0x40000, PW_FUNCTOOLS = 0x80000, PW_GC = 0x100000,
       PW_HEAPQ = 0x200000, PW_IO = 0x400000, PW_ITERTOOLS = 0x800000, PW_JSON = 0x1000000, PW_RE = 0x2000000,
       PW_STATISTICS = 0x4000000, PW_STRING = 0x8000000, PW_STRUCT = 0x10000000, PW_SYS = 0x20000000, PW_OWN = 0x3ffffc00 };
int py_words(void);
bool py_word(int i, py_word_t *w);
void py_words_free(void);               /* (what the + adds is on the heap from the first look on) */
/* turtle.py, matplotlib\pyplot.py: Casio's own text of them, in the OS (NULL: not there) */
char const *py_rom_file(char const *name, int *n);
/* the names a file's text sets, for VARIABLE: the i-th into out ("f(,)"); false: no more */
int py_names(char const *s, int n, char (*out)[40], int max);

//--- py_run.c -------------------------------------------------------------------------------
bool py_part(void (*behind)(void));      /* V200CORE: the interpreter is open; false: a message said why not (parts.h) */
enum { PY_DONE, PY_INPUT };
bool py_start(void);                    /* a fresh interpreter; false: no memory */
void py_stop(void);
bool py_live(void);
bool py_give(void);                     /* parts.c, shut_one: memory is short and another app or form needs it: the scripts' megabyte given back */
unsigned py_held(void);                 /* ... its bytes, 0: it is in use */
/* a line of the Shell; PY_INPUT: input() waits for py_answer (NULL: AC) */
int py_run_line(char const *line);
int py_answer(char const *s);
bool py_syntax_ok(char const *s, int n);
extern bool py_waiting;                 /* between PY_INPUT and py_answer */
extern bool py_drawn;                   /* the drawing screen is what is shown */
void py_draw_screen(void);              /* the drawing screen, no dupdate */
void py_busy(void);

/* PY129: f run on CG100+'s own stack, for a script (every call to the OS) */
int py_app_call(int (*f)(void));

//--- py_fs.c --------------------------------------------------------------------------------
extern bool py_files_changed;
#define FX_PATH 92                      /* the longest path of a script's file: folders three deep */
bool py_ac(void);                       /* AC stops the script: asked for inside a long call of its (py_run.c) */
bool py_fs_path(char const *path, char *out);       /* out: FX_PATH + 1 */

//--- python.c, for py_run.c -----------------------------------------------------------------
void py_shell_out(char const *s, int n, bool error);
char *py_file_text(char const *name, int *n);
void py_status(bool names);
void py_shell_behind(void);
#endif
