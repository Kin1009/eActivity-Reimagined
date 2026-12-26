/* PY129: the interpreter of the + (MicroPython 1.29, MIT: LICENSE) as the Python app uses it. The same calls as
   mpy.h's (Casio's 1.9.4), which also has what both ask of the app. Nothing here draws. */
#ifndef MPY129_H
#define MPY129_H
#include "../mpy/mpy.h"

/* The app calls it only through this table: the code is in a pack with it (src/coldstr.h, LATE_CODE), and is not there before
   LATE(pyplus) */
typedef struct {
    bool (*start)(void);
    void (*stop)(void);
    bool (*line)(char const *line);
    bool (*syntax_ok)(char const *s, int n);
} mpy129_api_t;
extern mpy129_api_t const mpy129_api;

//--- from the app, for this one only ------------------------------------------------------------
uint32_t mpy_app_clock(void);           /* the calculator's clock: seconds since 1 Jan 2000 */
uint32_t mpy_app_ms(void);              /* milliseconds that only go up */
void mpy_app_sleep(int ms);             /* a short pause, the processor asleep */

/* The storage (src/py_fs.c). Paths as Python has them ("notes.txt", "/Data/a.csv"); below 0: -MP_E... or PYFS_... */
enum { PYFS_FILE = 1, PYFS_FOLDER = 2 };
#define PYFS_PROTECTED (-1000)          /* CG100+'s own file, the password's or the OS's */
#define MPY_FS_KEY 96
bool mpy_fs_key(char const *path, char out[MPY_FS_KEY]);         /* the path in its one spelling ("data\\a.csv") */
int mpy_fs_stat(char const *path, int *size);                   /* PYFS_FILE, PYFS_FOLDER */
int mpy_fs_read(char const *path, char **data, int *n);         /* malloc'd */
int mpy_fs_write(char const *path, char const *data, int n);    /* the whole file: the old one goes when the new one is safe */
int mpy_fs_can_write(char const *path);                         /* 0: a file could be made or replaced there */
int mpy_fs_remove(char const *path);
int mpy_fs_mkdir(char const *path);
int mpy_fs_rmdir(char const *path);
int mpy_fs_rename(char const *from, char const *to);
/* the names in a folder, one after another, each ended by a 0; malloc'd. The number of them */
int mpy_fs_list(char const *path, char **names);
#endif
