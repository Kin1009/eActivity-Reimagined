/* CGOS: System > Language (V200LANG).

   Every text CG100+ draws or measures goes through os_text / os_text_width (osfont.c). The English text is the
   key: in another language it is looked up in the OS's own table of that language, in flash, and drawn in its
   words; with no entry there, in CG100+'s own table (lang_own, V200LANGTEXT); with none there, in English. In
   English nothing is looked up. So a screen is written in English, once, and needs nothing else, but:

   - what the USER typed or named (files, lists, notes, Python) is drawn with os_text_raw / measured with
     os_text_raw_width, never translated (a file called "Table" stays "Table"); in a popup's list: POP_RAW;
   - of two equal English texts the one of the app on show (os_cur_app) is meant: the OS numbers its texts app by
     app. Where that is not it, the text says which: LANG_ID(1704, "Line"), the OS 02.20 text's number;
   - numbers in a sentence: lang_own's table has whole sentences with %d and %s in them ("Row %d of %d"), matched
     against the text drawn. Never build a sentence from translated words. */
#ifndef LANG_H
#define LANG_H

#include <stdint.h>
#include <stdbool.h>
#include <gint/display.h>
#include "osfont.h"

/* the OS's own numbers; after them, those the OS has not (V200VI: Vietnamese, all its words in CG100+'s own file) */
enum { LANG_EN, LANG_FR, LANG_ES, LANG_PT, LANG_IT, LANG_NL, LANG_VI, LANG_COUNT, LANG_OS_COUNT = LANG_VI };

extern uint8_t lang_cur;                /* the language on show */
/* Vietnamese mode: school science and maths are Vietnam's (vnsch.c), the Periodic Table its school book's (dbtable.c). (os.h) */
#define vn_mode() (os_extras && lang_cur == LANG_VI)

/* The text in the current language (s itself: English, or no translation). The result is in flash or static: it
   lasts until 8 more calls */
char const *lang_find(char const *s);
/* For what goes into a formula's line: s in the language if it is words, as it is if it is maths ("sin(", "x=") */
char const *lang_words(char const *s);
static inline char const *TR(char const *s) { return lang_cur || *s == '\x1d' ? lang_find(s) : s; }

/* Which of equal English texts is meant, for what is drawn now (popup.c): the pages every app has, which have numbers
   of their own (LANG_SETTINGS, LANG_CATALOG); lang_last: the last of them, not the first: a value on a row, where the OS
   has a short word and the list it opens the long one ("Handm." / "Handmatig") */
enum { LANG_APP, LANG_SETTINGS, LANG_CATALOG, LANG_CATALOG_DATA };      /* (.._DATA: its Variable Data) */
extern uint8_t lang_page;
extern bool lang_last;
/* V200LANGTEXT: CG100+'s own screens (a science, Computer Science, the formula forms) are open: a few of the OS's words mean
   something else there ("Weight" is an atomic mass in its table, "Period" a full stop), so these come from "Weight (ours)" and the
   like in CG100+'s file. LANG_OURS: from here to the end of the function */
extern bool lang_ours;
static inline void lang_ours_back(bool *was) { lang_ours = *was; }
#define LANG_OURS __attribute__((cleanup(lang_ours_back), unused)) bool ours_was_ = lang_ours; lang_ours = true

/* A text that names the OS string it means. In English it is the text (lang_find skips the mark) */
#define LANG_MARK '\x1d'
#define LANG_ID(n, s) "\x1d" #n "\x1d" s
/* A text that is the same in every language ("English" in the list of languages) */
#define LANG_RAW(s) "\x1d\x1d" s

/* The language chosen in System > Language: kept in the OS too when that is known to be safe */
bool lang_known(void);                  /* this OS's tables are known (if not: English only) */
void lang_choose(int l);
void lang_start(bool fresh);            /* after the settings are read (fresh: a new CG100+) */
int lang_os(void);                      /* the OS's own language, -1 unknown */

/* V200LANGTEXT: CG100+'s own words, from the language's file (lang_own.c). NULL: none (yet) */
char const *lang_own(char const *en, int lang);
char const *lang_sense(char const *en);      /* V200VI: what a word is in the app or subject open: "Density (@biology)" in lang/vi.tsv; NULL: nothing else */
char const *lang_short(char const *en); /* a name's short form for a row of a list, its entry "name (list)"; NULL: none */
bool lang_own_load(int l);              /* false: no file, or not a whole one */
bool lang_own_there(void);
/* The English words the search looks for where w (small letters, no accents) was typed: into to, at most most; how many */
int lang_search(char const *w, char (*to)[32], int most);
void lang_own_forget(void);
bool lang_joins(char const *s);         /* maths with "or", "so", "at" and the like in it, and no other word */
char const *lang_os_word(char const *s);        /* the OS's word for s, NULL: it has none */

/* A translated text of several lines: the OS's line before (-1) or after (1) en's own that English leaves empty, or NULL;
   and where a text's first line ends ('\n'), or NULL: strchr would stop inside an e acute */
char const *lang_beside(char const *en, int step);
char const *lang_after(char const *en, int step);      /* the text step after en's in the OS's table, in the language */
char const *lang_english(void);                         /* the English of the text lang_after gave */
char const *lang_break(char const *s);
/* A list of texts with '|' between them (a form's notes), each in the language: from malloc, for the caller to free. NULL:
   English, or no memory: s as it is */
char *lang_list(char const *s);
/* The nth of a text's words (0: the first): days and months, translated as one text because "Dec" is also Decimal */
void lang_nth(char *out, int size, char const *words, int n);
/* A translation has no line feeds where the English one has them: how many bytes of s go on a line w pixels wide (cut at
   a space), *next: where the next line begins. English texts: up to their line feed, as they were cut */
int lang_line(char const *s, osfont_t font, int w, char const **next);
/* s, or CG100+'s own shorter word for it where the OS's word is wider than w pixels (a form's title, a row's name) */
char const *lang_fit(char const *s, osfont_t font, int w);
char const *lang_decimal(void);         /* "Decimal" on FORMAT's row */

/* Pictures with words in them (tab bars, the status bar, buttons, HOME): the words again, in the language */
void lang_picture(int x, int y, bopti_image_t const *img, int left, int top, int w, int h);
void lang_button(int x, int y, int w, int h, char const *en);
/* the word en, black on white or white on black, at (x, y) in a picture just drawn, on its left edge or centred on cx */
void lang_word(int x, int y, int cx, osfont_t f, char const *en, uint16_t bg, uint16_t fg);
void lang_strip(int y, bopti_image_t const *img, int top, int h);

/* Letters typed without accents find words with them: s in plain small letters, into out */
void lang_fold(char *out, int size, char const *s);

#endif
