/* CG100+ (V200SUBJSEARCH): the words inside the subjects' own pages: the notes of a science's form, its tables, Computer Science's facts, the
   formula sheets. Nothing is opened for it: their text is in the core, packed (parts.h, PART_TEXTS), and unpacked while a search is on
   the screen. catalog.c lists what is found: the page's name, and under it the line. A subject with pages of another kind adds its text to
   text_of() and its lines to note_find() */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { NS_CHEM, NS_BIO, NS_PHYS, NS_GCSE, NS_CS, NS_SHEETS, NSRC, NS_TOPIC = 16 };       /* V210NOTES: NS_TOPIC + a subject: a topic of its notes (notes.h) */
typedef struct {
    int16_t id;                 /* the form (sci_form), the page of facts (0 the first), the page of Formulae (learn_open) */
    int16_t line;               /* which line of it */
    uint8_t src;
    bool page;                  /* it is a page to read; else the notes of a form */
    uint8_t score;
    uint16_t len;
    char const *s;              /* the line, until notes_free() */
} note_hit_t;

/* The words looked for: small letters, how many letters of each its stem has. From there on note_find and note_mark mean these */
void note_words(char const (*w)[32], int8_t const *stem, int n);
/* the best of them, best first; src: a bit for each NS_. loose: with no page that has every word, those with more than half of them */
int note_find(uint32_t src, note_hit_t *out, int max, bool loose);
/* the line as a row shows it, cut to room pixels around the first word found */
void note_line(note_hit_t const *h, char *out, int size, int room);
/* the next of the words in t from i on (-1: none) and where it ends */
int note_mark(char const *t, int i, int *end);
/* one text more unpacked (4 to 20 ms): false when these are all there. HOME's search does it after a frame, while no key waits */
bool note_ready(uint32_t src);
void notes_free(void);
