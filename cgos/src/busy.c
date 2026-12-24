/* V110POLISH: the status bar's busy icon (Casio's turning ring of dots), in one place.
   Shown by CG100+ itself: a picture being opened (cudb.c), Prob Sim's runs (probsim.c), and storage being written.
   That last one was the OS's: every BFile write draws the OS's own hourglass (02.20: 0x8005B01C) straight to the
   panel, white dots on a black 30 x 22 box at the panel's top right, past VRAM and past the theme: a black square on a
   coloured bar, in the wrong place in Full Screen, left there until the next frame. Now, in a theme or in Full Screen,
   the OS is told not to (its "hourglass on" word, lib/files.c) and this icon is shown for the call, drawn like
   everything else: Casio's black and white in VRAM, the theme's bar and bar text on the panel. In Casio's own frame and
   colours it stays the OS's, to the pixel. A save in a pause or at the off (busy_quiet) shows nothing: nobody asked
   for it, and nothing waits for it. */
#include "os.h"
#include "theme.h"
#include <string.h>
#include "cg.h"

extern uint32_t const psa_busy[4][22];      /* probsim_anim_data.c: its four turns, 30 x 22 */
bool busy_quiet;

static int busy_x(void) { return FR_X + (FR_W > 384 ? FR_W - 30 : 354); }

void busy_draw(int phase)
{
    int x = busy_x();
    drect(x, FR_Y + 1, x + 29, FR_Y + 22, OS_BLACK);
    for(int j = 0; j < 22; j++) {
        uint32_t r = psa_busy[phase & 3][j];
        uint16_t *q = gint_vram + DWIDTH * (FR_Y + 1 + j) + x;
        for(int i = 0; r; i++, r <<= 1) if(r >> 31) q[i] = OS_WHITE;
    }
}

/* lib/files.c, about each OS storage call (what: 1 writes, 0 only reads, -1 it is over): true: the OS's hourglass off */
bool busy_file(int what)
{
    static bool shown;
    static int phase;
    static uint32_t turned;
    int x = busy_x(), y = FR_Y + 1;
    if(what < 0) {
        if(shown) { shown = theme_busy = false; cg_update_rect(x, y, x + 29, y + 21); }
        return false;
    }
    if(!os_extras || !(busy_quiet || theme_cur || FR_W > 384)) return false;
    if(what && !busy_quiet && theme_status_bar()) {
        uint16_t keep[22][30];          /* VRAM stays the screen's: only the panel shows the icon */
        for(int j = 0; j < 22; j++) memcpy(keep[j], gint_vram + DWIDTH * (y + j) + x, sizeof keep[j]);
        if((uint32_t)(cg_ms() - turned) >= 200) { phase++; turned = cg_ms(); }
        busy_draw(phase);
        shown = theme_busy = true;
        cg_update_rect(x, y, x + 29, y + 21);
        for(int j = 0; j < 22; j++) memcpy(gint_vram + DWIDTH * (y + j) + x, keep[j], sizeof keep[j]);
    }
    return true;
}

void busy_start(void) { cg_file_busy = busy_file; }
