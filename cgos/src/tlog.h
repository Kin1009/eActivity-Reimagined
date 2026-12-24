/* V200SNAP: how long switching off, on and saving took on this calculator (tlog.c): the last 50 of each, in RAM,
   saved in CG100P.VAR with the battery log (vars.c: never a write of its own). cg100-remote LOG prints it. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { TL_OFF, TL_SAVE, TL_ON, TL_KINDS };
#define TLOG_N 50
#define TLOG_ENTRY 16
#define TLOG_MAX (8 + TL_KINDS * (2 + TLOG_N * TLOG_ENTRY))

/* What the program was doing when a key came */
enum { TR_WAIT, TR_APP, TR_SAVE, TR_BATT, TR_OFF, TR_ON, TR_COUNT };

typedef struct {
    uint32_t t;         /* the clock (batlog.h's os_rtc_s) */
    uint16_t v[5];      /* ms:
        TL_OFF   from AC down to the first changed frame, to dark, to the OS's PowerOff; how long SHIFT and AC waited
        TL_SAVE  all its pieces, the longest, how many, how often it gave way to a key
        TL_ON    from the OS's return to the screen, to the first key down, that key's answer, to nothing left to do;
                 minutes off; a 1: the OS started again (from the start of CG100+), b 1: with the last screen kept.
                 0xFFFF: did not come */
    uint8_t a, b;       /* TL_OFF: what ran when SHIFT and AC came (TR_*); TL_SAVE: a 1 before an off */
} tlog_t;

void tlog_add(int kind, tlog_t const *e);       /* (e->t is filled in here) */
int tlog_count(int kind);
tlog_t const *tlog_at(int kind, int i);         /* 0 the oldest */
tlog_t *tlog_last(int kind);                    /* NULL: none this run */
int tlog_pack(uint8_t *out, int max);           /* bytes, 0: nothing to save, -1: no room */
void tlog_unpack(uint8_t const *d, uint32_t n); /* what the file has goes before this run's */
int tlog_text(char *out, int size);             /* in plain numbers, a line each */
static inline uint16_t tlog_ms(int32_t ms) { return ms < 0 ? 0 : ms > 65534 ? 65534 : (uint16_t)ms; }
