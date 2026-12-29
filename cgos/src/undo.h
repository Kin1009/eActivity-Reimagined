/* V110DAILY: Undo and Redo for a grid of cells (undo.c). The line being typed has its own steps (calc.c). */
#pragma once
#include <stdbool.h>

typedef struct {
    void *(*snap)(int *size);               /* the grid's data now, in a malloc'd block (NULL: none) */
    void (*put)(void const *d, int size);   /* the grid as such a block has it (the cursor too) */
    int head;                               /* bytes at the block's start that are the cursor, not data */
} undo_grid_t;

/* Before the screen changes its data (a value stored, deleted, inserted, sorted, a list emptied) */
void undo_grid_save(undo_grid_t const *g);
/* K_UNDO / K_REDO on the screen (os.h); true when its data changed (draw it again) */
bool undo_grid(undo_grid_t const *g, int k);
/* After a step that may have changed nothing (a menu left, a question answered Cancel): the save before it is
   dropped when the data is as it was */
void undo_grid_done(undo_grid_t const *g);
/* CRITSUBJECTSFIX: the steps are over: another form with the same undo_grid_t opens, or a part's screen (docs/ARCHITECTURE.md) closes */
void undo_grid_drop(void);
/* EACT1: every step forgotten: an eActivity strip opens or closes, and the grids are other data */
void undo_grid_reset(void);
