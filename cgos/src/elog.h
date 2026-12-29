/* V101CRASH: CG100P.LOG, the calculator's error log (elog.c). A crash, a storage call that failed, memory
   that ran out, a file a viewer calls damaged: one short record each, about 32 KB kept, which Casio Unlocked
   sends with its own log the next time the calculator is connected in USB Flash mode.
   A record says when, which CG100+ and OS, the app and where in the code its screen is drawn, the error and the
   last cu_log lines. Never what was typed, an answer, a file's name (CG100+'s own CG100P.* aside) or its contents. */
#ifndef ELOG_H
#define ELOG_H
#include <stdbool.h>
#include <stdint.h>

#define ELOG_FILE "CG100P.LOG"
#define ELOG_HEAD "CG100P.LOG 1\n"      /* the file's first line */
#define ELOG_CAP  32768                 /* the file is never larger */

typedef struct { uint32_t code, pc, pr, tea, sr, sp; } elog_crash_t;

#if defined(M2_HOST) || !defined(__sh__)        /* (some test harnesses link a few files of src/ only) */
#define ELOG_FN __attribute__((weak))
#define ELOG(fn, ...) do { if(fn) fn(__VA_ARGS__); } while(0)
#else
#define ELOG_FN
#define ELOG(fn, ...) fn(__VA_ARGS__)
#endif

/* first thing in main(): a record the last run left in RAM (a crash, RESTART) goes in the file */
void elog_start(void) ELOG_FN;
/* CG100+ runs where the end of the loader's 64 KiB is free (keepscr.c) */
bool elog_ram(void) ELOG_FN;
/* where the student is, for the records: the app (NULL: HOME), the screen (os_clear), a popup's title */
void elog_app(char const *name) ELOG_FN;
void elog_screen(void const *from) ELOG_FN;
void elog_popup(char const *title) ELOG_FN;
/* a key was taken: what comes next is another event */
void elog_key(int code) ELOG_FN;
/* V200REAL: the piece of work a record names if it goes wrong in it (fixed text, or NULL) and how far it is */
void elog_doing(char const *what, int at) ELOG_FN;
/* nobody has looked at the keys for 20 s (stall.c, from its timer's interrupt): a record; sp: its stack */
void elog_stall(void const *sp) ELOG_FN;
/* one record for an error CG100+ caught; what is fixed text, never anything of the student's */
void elog_error(char const *what) ELOG_FN;
/* a part that would not open: its file, the block of it, why (parts.c) */
void elog_part(char const *file, char const *block, int why, int got, int of, uint32_t sum, uint32_t want) ELOG_FN;
/* popup_message's lines: "File damaged" and the memory messages make a record, the others none */
void elog_message(char const *l1, char const *l2) ELOG_FN;
/* lib/files.c's cg_file_error */
void elog_file(int op, int rc, int size, char const *name) ELOG_FN;
/* a date from the days since 1 Jan 2000 */
void elog_date(uint32_t days, int *year, int *month, int *day) ELOG_FN;
/* the records waiting in RAM into the file: a pause, an off, leaving CG100+, before USB Flash */
void elog_flush(void) ELOG_FN;
/* the crash screen: the record in RAM (false: no RAM for it), then the picture in gint_vram */
bool elog_crash(elog_crash_t const *c, char const *name, uint32_t const *stack, int words) ELOG_FN;
void elog_crash_screen(elog_crash_t const *c, char const *name, bool saved) ELOG_FN;
#endif
