/* CG100+ (V210NOTES): the subjects' notes: a topic of the specification each, read on My files' page (cudb.c), with drawings (nfig.c).
   docs/NOTES.md: how a note is written, kept and found. The texts are files beside CGOS.g3a, one a subject (CGNBIO.CGP ...), made from
   cgos/notes/ by tools/notes.py; notes.c and nfig.c are the part CGNOTES.CGP */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "notefind.h"

/* (core, subject.c) The subject (subject.h) has a file of notes on this calculator, and the part that reads them is there. What only shows asks
   this first: with no such file nothing of the notes is anywhere */
bool notes_there(int subject);
uint32_t notes_files(void);                 /* (parts.c) a bit for each subject whose file is there */
bool notes_home_can(void);                  /* (subject.c) ... one of the subjects taken has: HOME's icon can be there (home.c, SI_NOTESHOME) */
#define NOTES_PLACE (NSJ_MAX + 1)           /* the number that icon has where the subjects have theirs (os_cur_subject), behind CAS_PLACE */
/* The way back from a form or a type of question (its name): the note that leads to it (.src, .id, .line, as a search finds it). false: none does */
bool notes_lead(bool solve, char const *name, note_hit_t *to);
/* The rest is in the part: only behind notes_there */
bool notes_run(int subject);                /* its topics in the board's order; true: HOME */
bool notes_home(void);                      /* the subjects taken that have notes, one alone: its topics at once; true: HOME */
bool notes_open(int subject, int topic, int section);   /* one of them, from a section on; true: HOME */
bool notes_for(bool solve, char const *name, note_hit_t *to);
/* The search: q as typed, its words w (small letters, stems) without the little ones. The best section of each topic, best first; loose: also
   topics that have not every word. h.id the topic, h.line the section, h.s its heading (UTF-8) until notes_close */
extern int notes_had;                       /* the most of the words that one of them had: raised by a search, set to 0 by who asks */
int notes_search(int subject, char const *q, char const (*w)[32], int8_t const *stem, int n, bool loose, note_hit_t *out, int max);
bool notes_asks(char const *w);             /* a question's little word: why, explain */
char const *notes_title(int subject, int topic, bool ref);          /* in Casio's characters; ref: its number before it */
bool notes_load(int subject);               /* its index is read (once, until notes_close); false: it can't be */
bool notes_loaded(int subject);
void notes_close(void);
