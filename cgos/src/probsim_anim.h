/* V101PROBSIM2: Prob Sim's animation sprites (src/probsim_anim_data.c, made by tools/mkpsanim.py from the
   OS's own frames). A sprite is run-length coded: one byte a run, colour index (psa_pal; 0 = see-through) in
   the top 3 bits, the run's length - 1 in the low 5, row after row; colour 7: the next byte is the colour. */
#ifndef PROBSIM_ANIM_H
#define PROBSIM_ANIM_H
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t w, h; uint32_t off; } psa_spr_t;
typedef struct { int16_t spr, x, y, ms; } psa_put_t;     /* a sprite at (x, y), from ms after the key */
typedef struct { int16_t face_ms, end_ms, heads, tails, x, ys[3][3]; } psa_coin_t;

extern uint16_t const psa_pal[];
extern psa_spr_t const psa_spr[];
extern uint8_t const *psa_rle;     /* the sprites, unpacked by psa_open() (false: no memory) till psa_close() */
bool psa_open(void);
void psa_close(void);
extern psa_put_t const psa_coin_fly[];
extern psa_coin_t const psa_coin;
/* the dice (4, 6, 8, 12, 20 sides): their roll, then each die's face on the right (die 1 at the bottom):
   a six-sided die's face is one sprite a value; the others' a shape and its number's sprite at (dx, dy) */
typedef struct { int16_t face_ms, end_ms, x, ys[3][3]; psa_put_t const *roll[5]; int16_t const (*face[5])[3]; } psa_dice_t;
extern psa_dice_t const psa_dice;
/* the marble: it rises out of the bag (drawn behind it) to its last height; y -1: not yet */
typedef struct { int16_t bag, bag_x, bag_y, x, marble[5], end_ms, n, fr[8][2]; } psa_marb_t;
extern psa_marb_t const psa_marb;
/* the card: its frames, then the back above and the drawn card below: blank, rank (right edge and top,
   then bottom left's left and top), suit (top left, then bottom right) */
typedef struct { psa_put_t const *fr; int16_t n, face_ms, end_ms, back[3], blank[3], rank[13][5], suit[4][5]; } psa_card_t;
extern psa_card_t const psa_card;
/* the spinner (sections 2-8): the ring, then the count's lines and labels, the arrow (drawn), the hub on top;
   the box top right shows the section under the arrow (its digit's sprite at dig_x, dig_y); first: the
   first frame's ms for each count */
typedef struct { int16_t cx, cy, ring[3], hub[3], wheel[7][3], dig_x, dig_y, dig[8], first[7]; } psa_spin_t;
extern psa_spin_t const psa_spin;
/* Random Numbers (1-6 numbers): the panel with its boxes; the digits (18 x 19 cells); the frames' times:
   the first, the last (held), the end */
typedef struct { int16_t panel[6][3], digit[10], first[6], last[6], end[6]; } psa_rand_t;
extern psa_rand_t const psa_rand;
extern uint32_t const psa_busy[4][22];      /* the status bar's busy icon at (354, 1), 30 wide: its four turns */

#endif
