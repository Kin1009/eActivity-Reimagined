/* CG100+'s own menu pictures: each is unpacked when it is drawn (6 KB at most, for a moment), so
   they take no RAM the rest of the time. */
#include "os.h"
#include "logos.h"
#include "inflate.h"
#include <stdlib.h>
#include "logos_data.h"

_Static_assert(sizeof logos / sizeof *logos == LOGO_COUNT, "logos.h and tools/mklogos.py differ");

bool logo_put(logo_t const *g, int x, int y, bool lit)
{
    int w = g->w, h = g->h, n = g->npal, size = 4 * n + w * h;
    if(x < 0 || y < 0 || x + w > DWIDTH) return false;
    uint8_t *d = malloc(size);
    if(!d) return false;
    bool ok = zinflate_packed(d, size, g->z, g->size) == size;
    if(ok) {
        /* the normal palette's high bytes, its low bytes, the selected one's, then the pixels */
        uint8_t const *pal = d + (lit ? 2 * n : 0), *px = d + 4 * n;
        for(int r = 0; r < h && y + r < DHEIGHT; r++) {
            uint16_t *v = gint_vram + DWIDTH * (y + r) + x;
            for(int c = 0; c < w; c++, px++) v[c] = (uint16_t)(pal[*px] << 8 | pal[n + *px]);
        }
    }
    free(d);
    return ok;
}

void logo_draw(int k, int x, int y, bool lit)
{
    if(k >= 0 && k < LOGO_COUNT) logo_put(&logos[k], x, y, lit);
}
