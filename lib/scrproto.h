/* cg: Screen Receiver, what is said over the cable (V200CASIOLINK; docs/ARCHITECTURE.md, "Screen Receiver").

   To the computer the calculator is a USB drive without a medium in it (bulk only, SCSI). Three commands of Casio's own carry a
   stream of bytes each way: how many wait, read, write. In the stream the calculator first asks who is there, then sends the
   picture, 384 x 216, whole and in 65536 colours; from then on only rectangles of it, where it has changed. Casio's program needs
   about 6 ms for each 4096 bytes and 12 ms for each packet, so a big change that goes on (a list that moves, a game) is sent in
   Casio's 8 colours, a quarter of the bytes, and the whole picture in all its colours once it is still.

   No hardware here: scrusb.c has the USB module, cgos/tests/scrhost runs this against a model of a computer. */
#ifndef CG_SCRPROTO_H
#define CG_SCRPROTO_H

#include <stdbool.h>
#include <stdint.h>

#define SCR_W 384
#define SCR_H 216
#define SCR_HEAD 26                                     /* what goes before the pixels */
#define SCR_PIXELS (SCR_W * SCR_H * 2)
#define SCR_PACKET (SCR_HEAD + SCR_PIXELS + 2)          /* ... and the check sum after them */
#define SCR_PIECE (SCR_W * SCR_H / 2)                   /* the most bytes of pixels in a rectangle: all of it in 8 colours, a quarter in full */
#define SCR_PHEAD 30                                    /* what goes before a rectangle's */
#define SCR_SLOT ((SCR_PHEAD + SCR_PIECE + 2 + 2 + 3) / 4 * 4)
#define SCR_ROOM (SCR_PACKET + 4 + 2 * SCR_SLOT)        /* what scr_init needs */
#define SCR_TW 16                                       /* what has changed is known by tiles */
#define SCR_TH 8
#define SCR_TROWS (SCR_H / SCR_TH)
#define SCR_WAITING 4096                                /* never more on offer at once: Casio's buffer */
#define SCR_ASK_MS 5500                                 /* nobody answers "who is there": asked again */
#define SCR_KNOWN_MS 1000                               /* ... but one that has answered before gets its pictures all the same */
#define SCR_QUIET_MS 3000                               /* the computer has stopped asking: it starts from the beginning */
#define SCR_SOON 16384                                  /* no more than this is left of a packet: the next one is made (24 ms of it) */
#define SCR_BIG 162                                     /* tiles in one change: as many bytes as all of it in 8 colours */
#define SCR_BIG8 80                                     /* ... for staying there */
#define SCR_MOVING_MS 500                               /* a big change so soon after another: it moves */
#define SCR_STILL_MS 300                                /* and no more: back to all the colours */

typedef enum {
    SCR_OFF,            /* no computer has set the calculator up */
    SCR_CHECK,          /* "who is there" waits to be read, or for its answer */
    SCR_READY,          /* pictures go out */
} scr_state_t;

typedef struct {
    volatile uint8_t state;
    volatile bool pic;                  /* a packet with pixels is on its way */
    volatile bool frozen;               /* ... the whole picture, out of packet: scr_row must wait */
    volatile bool whole;                /* the computer has no picture yet: all of it goes out, changed or not */
    volatile bool missed;               /* it was silent for SCR_QUIET_MS: at its next question, from the beginning */
    uint8_t const *volatile out;        /* what waits for the computer */
    volatile uint32_t out_n;
    uint8_t const *volatile next;       /* ... and after it: the interrupt goes on with it at once */
    volatile uint32_t next_n;
    volatile bool known;                /* there has been an answer since it was set up */
    volatile uint8_t era;               /* one more each time it starts from the beginning */
    volatile uint32_t asked, heard;     /* ms: the check packet was read; the computer's last command */
    uint8_t in[8], in_n;
    uint8_t sense;                      /* the last command's failure (SCR_SENSE_) */
    volatile uint32_t pics;             /* packets with pixels the computer has read to the end */

    /* The key wait's own */
    uint8_t *packet;                    /* SCR_PACKET bytes, the pixels on 4: the screen as scr_row saw it last */
    uint8_t *slot[2];                   /* two rectangles: one goes out while the other is made */
    uint8_t turn;                       /* the slot for the next one */
    uint32_t seen[SCR_TROWS];           /* tiles that are new in this look at the screen, bit 0 the left one */
    uint32_t dirty[SCR_TROWS];          /* tiles the computer doesn't have */
    uint8_t from;                       /* the row of tiles where the next rectangle is looked for */
    bool side;                          /* two things beside each other: the right one now */
    bool eight;                         /* the computer has 8 colours */
    bool moving;
    uint32_t big;                       /* ms: the last big change */
    uint8_t const *made;                /* scr_make's, for scr_go */
    uint32_t made_n;
    uint8_t made_era;
} scr_t;

/* What a command wants next: n bytes to the computer (from data; NULL: zeros) or from it, of the len it has room for or brings, and then
   the 13 bytes of its status. */
typedef struct {
    uint32_t tag, len, n;
    uint8_t const *data;
    bool in;                            /* to the computer */
    bool vendor;                        /* a piece of the stream: tell scr_taken / scr_given */
    uint8_t status;
    uint8_t small[36];
} scr_cmd_t;

void scr_init(scr_t *s, uint8_t *room);                 /* SCR_ROOM bytes, on 4 */
/* A computer has set the calculator up (again), or is gone */
void scr_configured(scr_t *s, uint32_t now);
void scr_gone(scr_t *s);
/* 31 bytes from the computer; false: not a command */
bool scr_command(scr_t *s, uint8_t const *cbw, int n, uint32_t now, scr_cmd_t *c);
void scr_taken(scr_t *s, uint32_t n, uint32_t now);                     /* the stream's next n bytes have gone out */
void scr_given(scr_t *s, uint8_t const *p, uint32_t n, uint32_t now);   /* bytes of the computer's */
void scr_status(scr_cmd_t const *c, uint32_t done, uint8_t out[13]);

/* From the key wait, not from the interrupt. tick: the times above.
   A look at the screen: when scr_room, all rows, then scr_seen. A packet: when scr_room and scr_due, scr_make, then scr_go with the
   interrupt held (tick and go change what it reads; the others are long and don't). */
void scr_tick(scr_t *s, uint32_t now);
bool scr_room(scr_t const *s);
void scr_row(scr_t *s, int y, uint16_t const *px);                      /* SCR_W pixels, RGB565, on 4 */
void scr_seen(scr_t *s, uint32_t now);
bool scr_due(scr_t const *s, uint32_t now);
bool scr_wants(scr_t const *s);                                         /* there is, or will be, something to send: no long sleep */
bool scr_make(scr_t *s, uint32_t now);                                  /* false: nothing to send */
void scr_go(scr_t *s);

/* The descriptors: type and number as in GET_DESCRIPTOR, fast: a high-speed bus. Its length, 0: there is none */
int scr_descriptor(int type, int num, bool fast, uint8_t out[64]);

#endif
