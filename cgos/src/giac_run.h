/* V200GIAC: giac itself, the part that runs in place from flash (docs/ARCHITECTURE.md, "giac"). giac_fb.c asks it and checks its answers;
   everything else only wants to know whether there is one. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../giac/giac_part.h"

/* giac's file is there and nothing was found wrong with it: one look at storage, kept as the other parts' is (parts.h) */
bool giac_on(void);
int giac_state(void);                       /* PART_OK, or why it can't be used (parts.h), asked now: the Version page */
/* in: giac's syntax. out: its answer as text, or its message. GIAC_OK ... GIAC_LONG; GIAC_ABSENT: there is no giac. ms: the most it may take (0: no
   limit; AC always stops it), digits: of decimals from now on (0: as they are). Reads storage: not at every key */
int giac_run(char const *in, char *out, int size, unsigned ms, int digits);

/* V200STOP: AC was pressed. From an interrupt, and only while work_in_giac (os.h): eval stops as soon as it can */
void giac_halt(void);

bool giac_used(void);                       /* it was asked since CG100+ started (the error log) */
uint32_t giac_starts(void);                 /* V210CAS: how often it was started: another number, and what it was told is forgotten */


/* for parts.c */
uint32_t giac_held(void);                   /* the bytes of the heap it has now */
bool giac_idle(uint32_t *used);             /* it has memory and nothing of it runs: when it was used last (parts_turn) */
void giac_close(void);                      /* all its memory back to the heap; the next sum starts it again */
void giac_look_again(void);                 /* one that could not be used is tried again */
/* files came over the cable: its own is read through again before the next use, even if it looks the same */
void giac_new_files(void);
