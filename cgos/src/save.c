/* V200SNAP: a file saved a piece at a time, so that a key never waits for a whole save, and never left broken.

   Storage is flash, written by the OS 4 KB at a time, and nothing else runs meanwhile. The old way (remove, create,
   write) wrote ten of those for the smallest change to CG100P.VAR, in one call: a key pressed then waited for all of
   it. Here:
   - the bytes are compared with what storage already has, 4 KB by 4 KB, and only the ones that differ are written,
     where they are: usually one or two;
   - each is a call of its own (save_step), and the key waits (keywait.c) look at the keys between two of them;
   - the second copy is written first, then the file. The header, with the sum of everything after it, is in the first
     4 KB, which goes last: until then a half-written one does not add up and the other is loaded. So with the power
     gone at any moment one of the two is whole, the old state or the new one. A save that is dropped half way
     through the file (a newer one takes its place) leaves only the copy whole: the next one starts with the file
     (torn). The file keeps its name and layout: an older CG100+ reads it as before;
   - a file is made once, empty, and grows 4 KB at a time: the OS fills a file made with its size with zeros in steps
     of 512 bytes, each of them another 4 KB written.
   Without the room for a second copy it is written straight into the file, as before. */
#include "os.h"
#include "save.h"
#include <stdlib.h>
#include <string.h>

int file_size(char const *name);
int file_read_part(char const *name, int offset, void *buf, int size);
int file_create(char const *name);
int file_write_at(char const *name, int offset, void const *data, int size);

static uint32_t sum_of(uint8_t const *p, int n)
{
    uint32_t h = 0x811C9DC5u;
    for(int i = 0; i < n; i++) h = (h ^ p[i]) * 0x01000193u;
    return h ? h : 1;       /* (0: not known) */
}

void save_forget(savefile_t *f)
{
    for(int w = 0; w < 2; w++) {
        free(f->sum[w]);
        f->sum[w] = NULL;
        f->sums[w] = f->size[w] = 0;
    }
}

static void drop(savefile_t *f)
{
    free(f->buf);
    f->buf = NULL;
}

void save_begin(savefile_t *f, uint8_t *buf, int n)
{
    drop(f);
    f->buf = buf;
    f->n = n;
    f->cap = f->exact ? (n + 1) & ~1 : SAVE_CAP(n);     /* (whole 4 KBs: the bytes past n cost nothing) */
    memset(buf + n, 0, f->cap - n);
    f->which = f->copy && !f->torn;
    f->left = f->copy ? 2 : 1;
}

/* the sums' list, for k 4 KBs */
static bool sums(savefile_t *f, int w, int k)
{
    if(k <= f->sums[w]) return true;
    uint32_t *p = realloc(f->sum[w], k * sizeof *p);
    if(!p) return false;
    memset(p + f->sums[w], 0, (k - f->sums[w]) * sizeof *p);
    f->sum[w] = p;
    f->sums[w] = k;
    return true;
}

/* this one is written: the other, or the end */
static int done(savefile_t *f)
{
    if(!f->which) f->torn = false;
    if(--f->left <= 0) { drop(f); return 0; }
    f->which = !f->which;
    return 1;
}

static int fail(savefile_t *f, int rc)
{
    if(f->which == 1) {         /* the copy: go on without one */
        f->size[1] = 0;
        return done(f);
    }
    save_forget(f);
    drop(f);
    return rc < 0 ? rc : -1;
}

int save_step(savefile_t *f)
{
    if(!f->buf) return 0;
    int w = f->which;
    char const *name = w ? f->copy : f->name;
    if(!f->size[w]) {
        int s = file_size(name);
        if(s < 0) {
            int rc = file_create(name);
            if(rc < 0) return fail(f, rc);
            s = 0;
        }
        f->size[w] = s + 1;
        return 1;
    }
    int have = f->size[w] - 1;
    int use = (f->cap + SAVE_SECTOR - 1) / SAVE_SECTOR;
    if(!sums(f, w, use)) return fail(f, -1);
    if(have < f->cap) {         /* it grows, 4 KB at a time; a new one's first 4 KB empty until the end */
        int s = have / SAVE_SECTOR, at = s * SAVE_SECTOR, k = f->cap - at < SAVE_SECTOR ? f->cap - at : SAVE_SECTOR;
        uint8_t *blank = !s && use > 1 ? calloc(1, k) : NULL;
        if(!s && use > 1 && !blank) return fail(f, -1);
        if(!w) f->torn = true;
        f->sum[w][s] = 0;
        int rc = file_write_at(name, at, blank ? blank : f->buf + at, k);
        free(blank);
        if(rc < 0) return fail(f, rc);
        f->size[w] = at + k + 1;
        f->sum[w][s] = blank ? 1 : sum_of(f->buf + at, k);
        return 1;
    }
    /* the ones that differ, the first 4 KB last */
    for(int i = 1; i <= use; i++) {
        int s = i % use, at = s * SAVE_SECTOR, k = f->cap - at < SAVE_SECTOR ? f->cap - at : SAVE_SECTOR;
        uint32_t want = sum_of(f->buf + at, k);
        if(f->sum[w][s] == want) continue;
        if(!f->sum[w][s]) {     /* not known: looked at (a read is quick) */
            uint8_t *t = malloc(k);
            int got = t ? file_read_part(name, at, t, k) : -1;
            f->sum[w][s] = got == k ? sum_of(t, k) : want ^ 0x80000001u;
            if(!f->sum[w][s]) f->sum[w][s] = 1;
            free(t);
            return 1;
        }
        f->sum[w][s] = 0;       /* (until it is done, nobody knows) */
        if(!w) f->torn = true;
        int rc = file_write_at(name, at, f->buf + at, k);
        if(rc < 0) return fail(f, rc);
        f->sum[w][s] = want;
        return 1;
    }
    return done(f);
}

int save_all(savefile_t *f)
{
    int r;
    while((r = save_step(f)) > 0) {}
    return r;
}
