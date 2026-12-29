/* V200KINFIX: Memory's file explorer (explorer.c) and its text editor (textedit.c), Kin1009's: with the + on in the place
   of Casio's Storage Memory. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The longest path, without \\fls0\: lib/files.c's job holds 100 characters and does not check */
#define FX_PATH 92

/* explorer.c */
int explorer_tab(void);                 /* K_PREVTAB, K_NEXTTAB or GO_HOME, as memory.c's tabs */
/* CG100+'s own files and those that start it: never changed from here */
bool fx_protected(char const *path);
/* n bytes in the place of path's (a new file, or one replaced only once the new one is whole and read back).
   0, or below 0: the old file is as it was, or whole beside it as NAME.cgt (fx_recover puts it back) */
int fx_save(char const *path, void const *b, int n);
/* the letters of a name (Latin-1, as the storage gives them) in Casio's characters */
void fx_shown(char const *name, char *out, int size);

/* textedit.c */
#define TED_MAX 65536                   /* the longest text it takes */
/* A text file edited until it is left; false: go back to the list, true: HOME */
bool ted_open(char const *path, void (*behind)(void));
/* V210DOC: *text (malloc'd, n bytes; the changed one comes back in its place) edited from byte at on, until it is left; true: HOME.
   On a pause and at power-off keep is given the text as it is then */
/* EACT4: what ted_part's text is, when it is more than words: set before it, NULL after it (eact.c). Each gives text to type, and how many bytes
   from its end the cursor goes. pick: CATALOG, over what behind draws; key: a key in 123 (or after SHIFT), NULL: what it always types;
   show: FORMAT, a look at how it comes out; at: the text and the cursor's place in it. small: lines don't start with a capital */
typedef struct {
    char const *(*pick)(void (*behind)(void), char const *b, int n, int at, int *back);
    char const *(*key)(int k, bool shift, char const *b, int n, int at, int *back);
    void (*show)(char const *b, int n);
    bool small;
} ted_more_t;
extern ted_more_t const *ted_more;
bool ted_part(char const *name, char **text, int *n, int at, void (*keep)(char const *b, int n));
/* text not saved when the calculator went off or was restarted: asked about once, when Memory opens */
bool ted_restore(void (*behind)(void));
/* the letter on a key (ALPHA), 0: none */
char ted_letter(int k);
/* false: bytes no text has (a NUL and the like) */
bool ted_is_text(char const *b, int n);