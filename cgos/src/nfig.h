/* CG100+ (V210NOTES): the blocks of a note that are more than words: drawings, drawings that go step by step or move, tables. docs/NOTES.md is
   their language; the note's page (cudb.c) lays them out as rows and gives them the keys while they are lit. All of it is a part
   (CGNOTES.CGP): without it a note shows its words. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct nfig nfig_t;
enum { NF_FIG, NF_TABLE, NF_CODE };         /* (code: lines as they are, all letters as wide as each other) */
/* the block's text (n bytes, without its fences) in a page w wide; arg: what follows the fence's word. NULL: no memory */
nfig_t *nfig_open(int kind, char const *arg, int narg, char const *s, int n, int w);
void nfig_close(nfig_t *f);
int nfig_high(nfig_t const *f);
/* drawn with its top left corner at (x, y) of the panel; lit: the keys are its */
void nfig_draw(nfig_t *f, int x, int y, bool lit);
bool nfig_lights(nfig_t const *f);          /* it has something to do with keys */
bool nfig_key(nfig_t *f, int k);            /* true: taken, draw it again */
int nfig_ms(nfig_t const *f);               /* it moves: the time to its next picture; 0: it stands */
void nfig_tick(nfig_t *f, int ms);
/* "Cover the Answers": the words that name a drawing's parts are covered; nfig_show: the next one comes out (false: they all are) */
void nfig_cover(nfig_t *f, bool on);
bool nfig_show(nfig_t *f);
/* what was chosen in it (its step, its numbers), to put back when the note is laid out again */
typedef struct { int16_t step, shown; float v[4]; bool on, cover; } nfig_state_t;
void nfig_keep(nfig_t const *f, nfig_state_t *to);
void nfig_put(nfig_t *f, nfig_state_t const *from);
/* tests: what is wrong in it (a word it doesn't know, a text outside it), one line each on stderr; the count */
/* EACT4: while it isn't NULL: the first line of a drawing that can't be read goes there, when nfig_check draws it (NFIG_WHY bytes) */
#define NFIG_WHY 40
extern char *nfig_why;
int nfig_check(nfig_t *f, char const *where);
