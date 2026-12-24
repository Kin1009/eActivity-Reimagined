/* V200SNAP: a file saved a piece at a time (save.c). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char const *name;       /* the file */
    char const *copy;       /* its second copy, written first (NULL: none) */
    bool exact;             /* as long as its bytes (else whole 4 KBs) */
    /* save.c's own */
    int size[2];            /* 0: the file's length + 1 (0: not looked at yet) */
    uint32_t *sum[2];       /* each 4 KB as it is in storage (0: not known) */
    int sums[2];
    uint8_t *buf;           /* being written (NULL: nothing), n bytes, room for cap */
    int n, cap;
    int which, left;        /* the one being written (1 the copy, 0 the file), and how many still are */
    bool torn;              /* the file is not whole: only the copy is, so the file is written first (vars.c, too, when
                               it had to load the copy) */
} savefile_t;

/* buf (malloc'd, taken over; at least SAVE_CAP(n) bytes) is what the file is to hold. One already under way is
   dropped: one of its two is whole, and the new one is written over the other first. */
#define SAVE_SECTOR 4096
#define SAVE_CAP(n) (((n) + SAVE_SECTOR - 1) & ~(SAVE_SECTOR - 1))
void save_begin(savefile_t *f, uint8_t *buf, int n);
/* The next piece: one storage call. 1: more to come, 0: all written, below 0: storage's error (dropped) */
int save_step(savefile_t *f);
static inline bool save_busy(savefile_t const *f) { return f->buf != NULL; }
/* All of it now */
int save_all(savefile_t *f);
/* The file is not what save.c last knew (deleted, written by someone else) */
void save_forget(savefile_t *f);
