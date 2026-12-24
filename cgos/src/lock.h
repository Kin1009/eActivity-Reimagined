/* LOCK: the power-on password. lock.c keeps it (CG100P.LCK and
   its copy CG100P.LC2), lockui.c shows it; exam.h: not asked in Exam Mode. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "os.h"

/* 1: a test build. TOOLS on the lock screen also offers Casio's HOME, until
   "cable in, RESTART" is proved to reach it on a real calculator. It is a way
   round the lock: 0 for a release. */
#ifndef LOCK_TEST_BUILD
#define LOCK_TEST_BUILD 0
#endif

#define LOCK_FILE  "CG100P.LCK"
#define LOCK_FILE2 "CG100P.LC2"
#define LOCK_NAME  19           /* a name's characters (Casio's User Name) */
#define LOCK_PW    16           /* the longest password */
#define LOCK_KEY   32

//--- lock.c: the file and the hashes -----------------------------------------

bool lock_exists(void);
int lock_kind(void);            /* 4, 6, 8 digits; 0 letters and digits */
char const *lock_name(int i);   /* 0 the username, 1 the organization */
bool lock_was_damaged(void);    /* both files there or one, none good: no lock (once) */
/* is it one of the lock's files, or of those that start CG100+ (any case)? CG100+'s Memory app leaves them alone */
bool lock_is_file(char const *name);

typedef enum { LOCK_BAD, LOCK_OK, LOCK_EDITED } lock_res_t;     /* EDITED: right, but the names were changed by someone else */
/* The password (or, code: the recovery code's 12 digits). Right: key gets the
   lock's key, the count of wrong tries goes back to 0. Wrong: it goes up, in
   the file too, before this returns. */
lock_res_t lock_try(char const *s, bool code, uint8_t key[LOCK_KEY]);
int lock_fails(void);
#define LOCK_TRIES 5
/* ms to wait before the next try: 0 under LOCK_TRIES, then 30 s, 1, 5, 15 min */
int lock_wait_ms(void);

/* These write both files; false: the first could not be written (nothing changed) */
bool lock_create(char const *pw, int kind, char const name[2][LOCK_NAME + 1], char code[13]);
bool lock_set_password(uint8_t const key[LOCK_KEY], char const *pw, int kind);
bool lock_new_code(uint8_t const key[LOCK_KEY], char code[13]);
bool lock_set_names(uint8_t const key[LOCK_KEY], char const name[2][LOCK_NAME + 1]);
bool lock_remove(void);
void lock_stir(uint32_t v);     /* something hard to guess (when keys come) into the random pool */
void lock_wipe(void *p, int n); /* zeros the compiler keeps */

/* for tests/locktest.py */
void lock_sha256(uint8_t const *d, uint32_t n, uint8_t out[32]);
void lock_pbkdf2(char const *pw, int len, uint8_t const *salt, int sl, uint32_t iter, uint8_t out[32]);

//--- lockui.c: the screens ----------------------------------------------------

/* main.c. LOCK_ASIDE: Exam Mode at power-on, LOCK_LEAVE: Casio's HOME picked (test
   builds): CG100+ ends at once. */
typedef enum { LOCK_IN, LOCK_ASIDE, LOCK_LEAVE } lock_start_t;
lock_start_t lock_start(void);
/* CG100+ and eActivity (EACT.g3a) are two add-ins: called right before one ends to have the other
   opened, so that the other's lock_start() does not ask again. Only for that: once, and gone after a restart. */
void lock_pass(void);
bool lock_passed(void);         /* (lock_start) was it called? It is used up */
bool lock_showing(void);        /* the lock screen is up: nothing else may open */
/* keywait.c: round the off. before: the USB link closed and the lock screen drawn
   into gint_vram (so nothing of the work is shown at ON); false: no lock. */
bool lock_draws(void);          /* ... will it? (the screen under it must not be kept or shown) */
bool lock_before_off(void);
void lock_draw_wake(void);      /* the moment ON is pressed */
void lock_after_on(void);       /* asks; returns once it is open */
/* the password prompt, whole screen, for changing something: false: BACK or HOME */
bool lock_ask(uint8_t key[LOCK_KEY]);
/* System > Password & Username */
os_next_t lock_page(void);
/* the USB link may be opened (main.c: not on a safe start); done once unlocked */
extern bool lock_link;
