/* V110MYTHEME: menu animations (System > Display Settings > Menu Animations; Off unless chosen, never in Battery Saver
   or with the extras off). A popup rises into its place, a tab or an app slides in, in about a tenth of a second.

   The frame is drawn first, as always; only its way to the panel changes: the part that is new is sent a few times,
   nearer its place each time, over what the panel still shows, then the whole frame as ever. So nothing is drawn
   twice, no second frame is kept, and what ends on the panel is the same frame, pixel for pixel.
   Never slower to use: how far it is comes from the clock, not from a count of steps; a key pressed meanwhile
   (key_fresh_down) ends it at once and is the next key; a held key's repeats are not animated at all. */
#include "os.h"
#include "settings.h"
#include "menuanim.h"

#define T_MS 90
enum { AN_NONE, AN_POPUP, AN_TAB, AN_APP };

static void const *tabs, *tabs_was;
static int16_t pan[4];                  /* the panel over the last popup_dim; pan[2] = 0: none */
static int8_t dims, dims_was, app_was = -2;

void anim_clear(void) { dims = 0; tabs = NULL; pan[2] = 0; }
void anim_popup(void) { if(dims < 9) dims++; pan[2] = 0; }
void anim_panel(int x0, int y0, int x1, int y1)
{
    pan[0] = (int16_t)(x0 < FR_X ? FR_X : x0);
    pan[1] = (int16_t)(y0 < FR_Y ? FR_Y : y0);
    pan[2] = (int16_t)(x1 > FR_X + FR_W - 1 ? FR_X + FR_W - 1 : x1);
    pan[3] = (int16_t)(y1 > FR_Y + FR_H - 1 ? FR_Y + FR_H - 1 : y1);
}
void anim_tabs(void const *img) { if(!dims) tabs = img; }

bool anim_on(void) { return os_extras && set_v[SI_MENUANIM] == 1 && set_v[SI_POWERMODE] != 0; }

/* what this frame opens; the frame is the last one from here on */
static int kind(void)
{
    int k = os_key_last, r = AN_NONE;
    if(app_was != os_cur_app) { if(app_was != -2) r = AN_APP; }
    else if(dims > dims_was) { if(pan[2] && k != K_UP && k != K_DOWN) r = AN_POPUP; }
    else if(!dims && !dims_was && tabs && tabs_was && tabs != tabs_was) r = AN_TAB;
    app_was = (int8_t)os_cur_app;
    dims_was = dims;
    tabs_was = tabs;
    return r;
}

void anim_frame(uint16_t const *f)
{
    int r = kind();
    if(!r || !anim_on() || key_held_ms() || key_fresh_down()) return;
    int x0 = FR_X, y0 = FR_Y, x1 = FR_X + FR_W - 1, y1 = FR_Y + FR_H - 1, dist = 48;
    /* a popup rises over the screen as it is (dimmed round it with the last frame); else the bars first: they stay */
    if(r == AN_POPUP) {
        x0 = pan[0]; y0 = pan[1]; x1 = pan[2]; y1 = pan[3];
        dist = 28;
    }
    else {
        anim_send(f, x0, y0, x1, y0 + 23, 0, 0);
        y0 += 24;
        if(tabs) { y1 = FR_Y + at_bottom(193) - 1; anim_send(f, x0, y1 + 1, x1, FR_Y + FR_H - 1, 0, 0); }
    }
    /* back (or to the tab on the left): from the left */
    int k = os_key_last;
    bool left = r == AN_APP ? os_cur_app < 0 : k == K_LEFT || k == K_BACK || k == K_PREVTAB;
    uint32_t t0 = cg_ms();
    while(1) {
        int t = T_MS - (int)(cg_ms() - t0);
        int d = t > 0 ? dist * t * t / (T_MS * T_MS) : 0;
        if(!d) return;
        if(r == AN_POPUP) anim_send(f, x0, y0 + d, x1, y1, 0, d);
        else if(left) anim_send(f, x0, y0, x1 - d, y1, -d, 0);
        else anim_send(f, x0 + d, y0, x1, y1, d, 0);
        anim_step(r == AN_POPUP ? 0 : left ? -d : d, r == AN_POPUP ? d : 0);
        if(key_fresh_down()) return;
    }
}
