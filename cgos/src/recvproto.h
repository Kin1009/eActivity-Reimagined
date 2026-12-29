/* Screen Receiver (Receive): the computer's screen on the calculator: the messages, apart from the USB and the panel, so that the PC
   can test them (tests/recvhost). tools/screenrecv_pc.py is the other end; docs/ARCHITECTURE.md has the messages.

   Everything in the application "cg" ("scrn", the first version's, too). A picture is 396 x 224 pixels, RGB565, big-endian, counted
   0 to 88703 along the rows, on through all of them. Numbers are big-endian but in "info".
     PC   "srecv" / "hello"     here it is: answered with "info"
          "frame"               a whole picture, 177,408 bytes, nothing else (the first version's: no answer)
          "area"                u16 number, u16 flags (RECV_WHOLE: it says every pixel; RECV_BLOCKS: below), then pieces: a word, its upper two bits what,
                                the lower 14 a count - 1: 0 that many pixels follow; 1 that many of the one pixel that follows;
                                2 that many stay as they are; 3 nothing at all (a message must not fill its last USB packet).
                                The word c001 and x, y, w, h, x, y of where from: that part of the picture is copied there (scrolling);
                                the count goes on from where it was. Pixels after the last piece stay too. Answered with "ready".
                                RECV_BLOCKS: the same, counted in blocks of 4 x 4 pixels, 0 to 5543 along the rows of 99: 0 is blocks of
                                8 bytes: two colours and which of c0, c1, a third of the way, two thirds, for each pixel, 2 bits, the
                                first on top; 1 is blocks of one colour, 2 bytes each. Quick to make and to read: for what moves
          "speed"               any bytes, read and dropped: answered with "speedr"
          "srecv_stop" "bye" "end"   it is over
     here "info"                u16 width, height, format (0), flags (RECV_INFO: "area", "ready", "speed" are known; blocks and moves): little-endian
          "ready"               u16 number, u16 state (RECV_FINE, RECV_AGAIN: a whole picture is needed), u32 us reading, u32 us of the rest
          "speedr"              u32 bytes, u32 us
          "srecv_stop"          a key ended it here */
#ifndef RECVPROTO_H
#define RECVPROTO_H

#include <stdbool.h>
#include <stdint.h>

#define RECV_W 396
#define RECV_H 224
#define RECV_PIXELS (RECV_W * RECV_H)
#define RECV_BANDS (RECV_H / 4)         /* the panel takes rows four at a time */
#define RECV_CHUNK 4096
#define RECV_BLOCKS_W (RECV_W / 4)
#define RECV_BLOCKS_N (RECV_BLOCKS_W * RECV_BANDS)
#define RECV_INFO 15
#define RECV_WHOLE 1
#define RECV_BLOCKS 4
enum { RECV_FINE, RECV_AGAIN };

/* Pieces, as they come */
typedef struct {
    uint16_t *pic;
    int at;                     /* the next pixel, or block */
    int left;                   /* of the piece under way */
    uint8_t what;
    uint8_t held, hold[12];     /* the start of a block or a move whose rest is in the next chunk */
    bool blocks, bad;
    bool band[RECV_BANDS];      /* touched since recv_bands() gave them */
} recv_t;
void recv_begin(recv_t *r, uint16_t *pic, bool blocks);
void recv_feed(recv_t *r, uint8_t const *p, int bytes);     /* bytes: even, p too */
bool recv_end(recv_t *r);                                   /* false: it made no sense */
bool recv_bands(recv_t *r, int *y, int *rows);              /* the next rows to show; false: no more */

/* What a message was */
enum { RECV_NOT_OURS, RECV_HELLO, RECV_PICTURE, RECV_SPEED, RECV_BYE, RECV_LOST };
/* pic: where pictures go. NULL: nobody looks yet: read, dropped, "area" answered RECV_AGAIN. buf: RECV_CHUNK bytes, 4-aligned */
int recv_message(char const *app, char const *type, uint32_t size, uint16_t *pic, uint8_t *buf);
void recv_hello(void);          /* sends "info": the next picture must be a whole one */
void recv_again(void);          /* what pic had is gone: the same */

/* The ends the caller has: screenrecv.c, or the test */
int recv_read(void *p, uint32_t bytes);                     /* all of them: 0 */
void recv_send(char const *type, void const *p, int bytes);
void recv_show(uint16_t const *pic, int y, int rows);       /* starts them on their way ... */
void recv_shown(void);                                      /* ... and waits: pic may be written again */
void recv_tick(void);                                       /* a chunk was read: the keys */
uint32_t recv_us(void);

#endif
