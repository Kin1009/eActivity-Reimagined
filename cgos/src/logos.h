/* CG100+'s own menu pictures (assets/logos, packed by tools/mklogos.py) */
#ifndef LOGOS_H
#define LOGOS_H

#include <stdbool.h>
#include <stdint.h>

#define LOGO_Q_COUNT 56     /* Question's types (question.c's order), 84 x 48: a list of their own, in a pack of CGMATHS.CGP */

#define LOGO_E 0            /* + Equation's extra type (xq_type_name's order), 84 x 48 */
#define LOGO_D 7            /* + Distribution's extra type (xq_dist_name's order), 72 x 48 */
#define LOGO_EACT 9         /* HOME's eActivity, 24 x 32 */
#define LOGO_SCI 10         /* HOME's Science, 24 x 32 */
#define LOGO_COUNT 11

typedef struct { uint8_t w, h; uint16_t npal, size; uint8_t const *z; } logo_t;

/* picture k with its corner at panel pixel (x, y); lit: its selected colours */
void logo_draw(int k, int x, int y, bool lit);
/* the same of Question's picture k; false: it couldn't be drawn (its part isn't there) */
bool logo_q_draw(int k, int x, int y, bool lit);
bool logo_put(logo_t const *g, int x, int y, bool lit);

#endif
