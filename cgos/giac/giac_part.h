/* V200GIAC: what CG100+ and the giac part (CGGIAC.CGP) know of each other, and all of it (docs/ARCHITECTURE.md, "giac").

   giac is a program of its own, linked to addresses of its own, with its own C library. CG100+ gives it a table of functions, and it
   gives CG100+ one. So neither has to be made again when the other changes: the file fits every CG100+ with the same mark, and
   CG100+ is the same with it and without it. A change to anything in this file is a new mark.
   Included by both sides (cgos/src/giac_run.c, cgos/giac/part.c): C, no gint. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define GIAC_PART_MARK "GIACRUN1"           /* at 0x10 of the file, where the other parts have the build they belong to */
#define GIAC_PART_FILE ".CGGIAC.CGP"
#define GIAC_PART_BASE 0x01000000u          /* where it is linked to (giac.ld): behind every address the other parts can have (lib/cg100.cmake) */
#define GIAC_PART_HEAD 4096                 /* the file: its header alone on the first page, then the image, from flash as it is */
#define GIAC_PART_MAX  0x00600000           /* image and variables: 6 MiB at most */

/* The file's header is that of every part (docs/ARCHITECTURE.md, lib/coldlink.py write_parts), its one row packed as 2 (in place); at 0x48 and
   0x4C the two sums of the image: a += word, b += a over its 32-bit words */
enum { GIAC_PART_SUMS = 0x48, GIAC_PART_IN_PLACE = 2 };

/* What eval answers: giac_cg.h's codes. ABSENT is CG100+'s own: there is no giac to ask */
enum { GIAC_OK, GIAC_SYNTAX, GIAC_MATH, GIAC_MEMORY, GIAC_BREAK, GIAC_LONG, GIAC_ABSENT };

/* What giac asks of CG100+. All of it only while giac_part_t.eval or start runs */
typedef struct {
    uint32_t size;                          /* of this table */
    void *(*alloc)(size_t size);            /* these two never fail: without memory they don't return (giac is thrown out whole) */
    void *(*resize)(void *p, size_t size);
    void (*release)(void *p);
    uint32_t (*ms)(void);
    void (*sleep)(int ms);
    int (*tick)(void (*fn)(void), int ms);  /* fn every ms from a timer's interrupt; NULL: no more. 0, or -1: no timer */
    void (*fail)(void) __attribute__((noreturn));       /* giac can't go on (abort) */
} giac_host_t;

/* What the image begins with */
typedef struct {
    uint32_t size;                          /* of this table */
    uint8_t *image_end;                     /* the first address behind the image, whole pages */
    uint8_t *vars, *vars_end;               /* its variables, whole pages behind that: the first vars_init of them begin as the image has them, */
    uint8_t const *init;                    /* ... from here */
    uint32_t vars_init;
    int (*start)(giac_host_t const *host);  /* once, when the variables are fresh. 1: good */
    int (*eval)(char const *in, char *out, int size, unsigned flags, unsigned limit_ms, int digits);       /* giac_cg.h's, all in one; digits 0: as they are */
    void (*halt)(void);                     /* AC was pressed: eval stops as soon as it can. From an interrupt, only while eval runs */
} giac_part_t;
