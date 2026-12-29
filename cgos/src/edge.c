/* V200EDGES: a list's row that is only partly on its page, drawn cut at the page's edge.

   Rows are drawn by many hands (os_text, m2_draw, pictures, pixel loops), and none of them knows where the page
   ends. So the few pixel rows past the page's edge that such a row will cover are kept before it is drawn, and put
   back after it: the title, a fixed line and the tab bar stay as they were. A whole row costs nothing. */
#include "os.h"
#include <stdlib.h>
#include <string.h>

static uint16_t *kept[2];
static int16_t kept_y[2], kept_n[2];

/* panel rows y0..y1 (as far as they are on the panel) */
static bool keep(int i, int y0, int y1)
{
    if(y0 < 0) y0 = 0;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    if(y0 > y1) return true;
    size_t n = (size_t)(y1 - y0 + 1) * DWIDTH * 2;
    if(!(kept[i] = malloc(n))) return false;
    kept_y[i] = (int16_t)y0;
    kept_n[i] = (int16_t)(y1 - y0 + 1);
    memcpy(kept[i], gint_vram + DWIDTH * y0, n);
    return true;
}

/* is the row (its top y, h high) to be drawn on a page of the frame's rows y0..y1 (or TO_PAGE, TO_TABS)? page_row_end() after it.
   Casio's own lists show whole rows only */
__attribute__((noinline)) bool page_row(int y, int h, int y0, int y1)
{
    if(y1 < 0) y1 = y1 == TO_PAGE ? PAGE_END : TABS_END;
    if(y >= y0 && y + h - 1 <= y1) return true;
    if(!os_extras || y > y1 || y + h <= y0) return false;
    /* (a letter's tail or a frame may stand a little outside its row) */
    if((y < y0 && !keep(0, FR_Y + y - 4, FR_Y + y0 - 1)) || (y + h - 1 > y1 && !keep(1, FR_Y + y1 + 1, FR_Y + y + h + 3))) {
        page_row_end();
        return false;
    }
    return true;
}

__attribute__((noinline)) void page_row_end(void)
{
    for(int i = 0; i < 2; i++) if(kept[i]) {
        memcpy(gint_vram + DWIDTH * kept_y[i], kept[i], (size_t)kept_n[i] * DWIDTH * 2);
        free(kept[i]);
        kept[i] = NULL;
    }
}
