/* cg: Screen Receiver for our own program on the computer (tools/screenview_pc.py): what is said over the cable, apart from the USB
   (scrusb.c), so that a PC can test it (cgos/tests/fasthost). Casio's program takes 4096 bytes at a time, says when, and shows a new
   screen five times a second; here the calculator sends when it has something, in messages of up to FAST_SLOT.

   A message is fxlink's: 44 bytes (four little-endian numbers: 0x100, size, 0, and two texts of 16: "cg", its name), then the data.
     PC   "cgview"      here it is: answered with "info", and the next picture is a whole one
          "got"         u16 number: that picture is on its screen
          "bye"
     here "info"        u16 width, height, format (0: RGB565, big-endian), flags (0): little-endian
          "area"        u16 number, u16 flags, then the pieces of cgos/src/recvproto.h: many pixels, one pixel many times, as they are,
                        part of the picture moved. Never a multiple of 512 bytes in all: a short USB packet ends each.
                        FAST_FIRST: a whole picture begins, nothing before it matters. FAST_LAST: now it can be shown
   Two pictures at most are on their way (sent, no "got" yet): what is drawn meanwhile is in the next, never in a queue. */
#ifndef CG_SCRFAST_H
#define CG_SCRFAST_H

#include <stdbool.h>
#include <stdint.h>

#define FAST_W 396
#define FAST_H 224
#define FAST_SLOT 16384
#define FAST_ROOM (2 * FAST_W * FAST_H * 2 + 2 * FAST_SLOT)     /* bytes, on 4 */
#define FAST_FIRST 1
#define FAST_LAST 2
#define FAST_LATE_MS 1000

typedef struct {
    /* with the interrupt */
    volatile bool watched;          /* the program is there */
    volatile bool again;            /* it has nothing yet */
    volatile bool info;             /* to be sent */
    volatile uint16_t got;          /* the last picture it showed */
    volatile uint32_t made, gone;   /* messages, ever: written, sent */
    uint32_t at;                    /* bytes of the one on its way */
    uint8_t say[52];
    uint32_t size[2];
    uint8_t *slot[2];
    /* the key wait's */
    uint16_t *now, *there;          /* the picture as it was looked at; what the computer has */
    uint32_t hash[FAST_H], was[FAST_H];     /* their rows */
    bool differs[FAST_H];
    uint16_t number;
    uint32_t sent_at;
    uint8_t row;                    /* looking or sending: the next */
    bool looking, sending, whole, first;
    uint8_t to, rows, from;         /* a move, rows: 0: none */
} fast_t;

void fast_init(fast_t *f, uint8_t *room);

/* The interrupt's */
void fast_reset(fast_t *f);                                     /* configured, or gone */
void fast_given(fast_t *f, uint8_t const *p, int n);            /* a packet of the computer's: a message */
int fast_next(fast_t *f, int max, uint8_t const **p);           /* the next bytes for it, 0: none. Less than max: the end of a message */
int fast_descriptor(int type, int num, bool fast, uint8_t out[64]);

/* The key wait's: a look at every row, then what was found, a message at a time */
bool fast_ready(fast_t const *f);                               /* a new picture may go out */
bool fast_late(fast_t const *f, uint32_t ms);                   /* the program doesn't answer */
void fast_look(fast_t *f);
uint16_t *fast_line(fast_t *f);                                 /* where the next row goes, FAST_W pixels ... */
void fast_seen(fast_t *f);                                      /* ... it is there */
bool fast_free(fast_t const *f);                                /* room for a message */
void fast_make(fast_t *f, uint32_t ms);                         /* while sending, and with room; then f->made++ with the interrupt away */

#endif
