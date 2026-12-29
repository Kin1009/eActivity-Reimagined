/* CG100+ (V1DB): the Database app's parts (database.c) */
#ifndef DATABASE_H
#define DATABASE_H
#include <stdbool.h>
#include <stdint.h>
#include "vars.h"

void db_blit(int id, int x, int y, int sy, int h);
void db_panel(int id, int x, int y);    /* V103THEME: a dialog's picture, a popup's panel in a theme */
void db_over(int id, int x, int y);     /* V200DIM: a picture over it, inside the panel's round corners */
void db_blit_rect(int id, int x, int y, int sx, int sy, int w, int h);
void db_status(char const *text);
/* V110LEARN (dbconst.c): the title in blue under the status bar, a 24 px row's lit bar, the row's chevron */
void db_title(char const *t);
void db_lit_bar(int y);
void db_chevron(int y, uint16_t fg);
/* V110LEARN (dblearn.c): Formulae (true if HOME was pressed); learn_open(i) one of its rows: 0 the A-level
   booklet, 1 what must be known, 2 the GCSE sheet, 3 the unit circle, 4 the exact values */
bool learn_run(void);
extern bool db_resume;          /* V110AUDITMATHS: the part left by HOME opens where it was (measured) */
bool learn_open(int i);
/* V200SUBJSEARCH: for the searches: row i's name (7, 8: the pages under Statistics Help), NULL if this board has it not; its page from a row
   of its text on; the text of all the sheets (free it) */
char const *learn_name(int i);
bool learn_open_at(int i, int row);
char *sheets_text(int *len);
/* the Periodic Table and Physical Constants: true if HOME was pressed */
bool db_table_run(void);
bool db_const_run(void);
double db_const_value(int i);   /* V1CONST: Catalog > Sci Constants inserts this value */
char const *db_const_symbol(int i); /* printable Sci Constants label */
void db_value_text(double x, char *out, int size);
/* SCSYM: constant i's symbol as the OS draws it: 24 rows of bits (bit 63 leftmost); its advance, 0 if none */
int db_const_mask(int i, uint64_t const **rows);
void db_const_ascii(int i, char *out, int size);    /* its value for the evaluator, bracketed */

/* dbconst.c, shared with dbtable.c: the saved data (one record for both), the
   "..." badge of a lit row (17 x 17 at frame (x, y)), the letter keys and the
   "Store Alpha Mem." dialog over behind (the letter, or 0) */
void db_load(void);
void db_changed(void);
void db_badge_at(int x, int y);
char db_letter_of(int k);
char db_ask_letter(void (*behind)(void));
/* dbtable.c's part of the record */
void db_table_pack(vpack_t *w);
void db_table_read(vread_t *r);
void db_table_commit(bool ok);

#endif
