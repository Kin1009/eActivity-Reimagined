/* V110DAILY: Undo and Redo for a grid of cells: the Statistics lists, Calculate's matrices and vectors,
   Equation's coefficients, the Spreadsheet, Graph&Table's and Recursion's rows. SHIFT BACK undoes the last
   change, SHIFT OK does it again (os.h K_UNDO, K_REDO). The screen saves a copy of its data just before it
   changes it (undo_grid_save); a key swaps the copies. The steps belong to one grid: a save from another
   grid starts afresh. At most GRID_N steps each way, and GRID_BYTES of copies in all (the oldest go first;
   a copy bigger than that is not kept). With CG100+'s extras off there are no steps (the keys are the OS's). */
#include "undo.h"
#include "os.h"
#include <stdlib.h>
#include <string.h>

#define GRID_N 8
#define GRID_BYTES 65536
static undo_grid_t const *owner;
static void *was[2][GRID_N];
static int len[2][GRID_N];
static int n[2], bytes;

static void drop_one(int s, int i)
{
    bytes -= len[s][i];
    free(was[s][i]);
    n[s]--;
    memmove(was[s] + i, was[s] + i + 1, sizeof *was[s] * (n[s] - i));
    memmove(len[s] + i, len[s] + i + 1, sizeof *len[s] * (n[s] - i));
}
static void drop(int s) { while(n[s]) drop_one(s, n[s] - 1); }

void undo_grid_reset(void) { drop(0); drop(1); owner = NULL; }

static void push(int s, undo_grid_t const *g)
{
    int size = 0;
    void *d = g->snap(&size);
    if(!d) return;
    if(size > GRID_BYTES) { free(d); return; }
    while(n[s] && (n[s] == GRID_N || bytes + size > GRID_BYTES)) drop_one(s, 0);
    while(n[!s] && bytes + size > GRID_BYTES) drop_one(!s, 0);
    was[s][n[s]] = d;
    len[s][n[s]++] = size;
    bytes += size;
}

void undo_grid_save(undo_grid_t const *g)
{
    if(!os_extras) return;
    if(g != owner) { drop(0); drop(1); owner = g; }
    drop(1);
    push(0, g);
}

void undo_grid_drop(void) { drop(0); drop(1); owner = NULL; }

void undo_grid_done(undo_grid_t const *g)
{
    if(g != owner || !n[0]) return;
    int size = 0, i = n[0] - 1, h = g->head;
    void *d = g->snap(&size);
    if(!d) return;
    if(size == len[0][i] && !memcmp((char *)d + h, (char *)was[0][i] + h, size - h)) drop_one(0, i);
    free(d);
}

bool undo_grid(undo_grid_t const *g, int k)
{
    int s = k == K_REDO;
    if(g != owner || !n[s]) return false;
    push(!s, g);
    if(!n[s]) return false;
    int i = n[s] - 1;
    g->put(was[s][i], len[s][i]);
    drop_one(s, i);
    return true;
}
