/* cg: the calculator's files over the remote link (V110FIXES; lib/remotefs.c) */
#ifndef CG_REMOTEFS_H
#define CG_REMOTEFS_H

#include <stdbool.h>
#include <stdint.h>

/* "fs" asks: parses and keeps the request, true when it is one (it is run later, by
   fs_run, with the link closed: the OS must not run while the USB module is on) */
bool fs_ask(char const *req);
void fs_run(void);
/* "fsr": the answer to the last request: its text ("ok <bytes here> <bytes in all>" or
   "error <n>"), and the bytes that follow it */
char const *fs_answer(uint8_t const **data, uint32_t *n);

#endif
