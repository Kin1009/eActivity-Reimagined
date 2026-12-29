/* CG100+ (V1APPS): CSV files as OS 02.20 reads and writes them, for Calculate's
   Matrix tab and the Statistics lists (csvio.c). */
#ifndef CSVIO_H
#define CSVIO_H

#include <stdbool.h>
#include <stdint.h>

#define CSV_SUBS 26

/* A file's numbers: rows x cols, row by row (0 where a cell is empty or
   missing); len: per column, its last row with a number (1-based, 0: none) */
typedef struct {
    int rows, cols;
    double *v;
    uint16_t *len;
    bool header;                    /* a quoted first line (left out of the rows) */
    char sub[CSV_SUBS][9];          /* its names, 8 characters at most */
} csv_data_t;

void csv_free(csv_data_t *d);
/* System > CSV Format > Import Sub Name */
bool csv_import_subs(void);

/* The Load popup (folders, then the .csv files), the chosen file read and
   checked as the OS does. maxcols: past it, "Invalid Data Size" (999 for a
   matrix, 26 for lists); subs: the header's names are wanted (Statistics with
   System > CSV Format > Import Sub Name on: an unquoted one is "Invalid Type").
   false: nothing loaded (BACK, AC, or an error the OS shows, shown) */
bool csv_load(csv_data_t *d, int maxcols, bool subs, void (*behind)(void));

/* Save As: the folder popup, the File Name dialog (name: 8 characters,
   prefilled), "Already Exists / Overwrite OK?", the file, "Complete!".
   cell(r, c, &v): true if the cell holds a number (false: left empty). subs:
   a quoted header row first (NULL: none) */
bool raw_save(char const *name, char const *ext, void const *d, int n, void (*behind)(void));      /* V101GEOM3: the same dialogs, these bytes */
bool csv_save(char const *name, int rows, int cols, bool (*cell)(int r, int c, double *v),
              char const *const *subs, void (*behind)(void));

/* For the tests: a number as the OS writes it (10 significant digits cut, not
   rounded; E+NN past 1E10 and below 1E-9) and the parser on a buffer */
void csv_number(double x, bool comma, char *out);
enum { CSV_OK, CSV_CELL, CSV_SIZE, CSV_TYPE, CSV_MEMORY, CSV_STOP /* V200STOP: AC */ };
int csv_parse(char const *b, int n, int maxcols, bool subs, csv_data_t *d, int *erow, int *ecol);

#endif
