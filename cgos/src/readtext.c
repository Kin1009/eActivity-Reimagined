/* V200FONT, CASIOFONT: the letters of what is read (readtext.h): CASIO's own, in three sizes */
#include "readtext.h"
#include "osfont.h"
#include "settings.h"
#include "lang.h"
#include "apps.h"
#include <string.h>

static bool sized;
static uint8_t sign;                    /* 1: the size is to be said, 2: it is on the screen */
static bool held;
static int held_at;
/* a line, its base line from its top, the letters' first row */
static struct { uint8_t font, high, base, down; } const look[RT_SIZES] = { { OSF_NARROW, 18, 15, 1 }, { OSF_MENU, 20, 15, 1 }, { OSF_LARGE, 26, 21, 1 } };
#define MENU_BASE 14                    /* the base line of the menu font, and of the narrow one, from its top row */

static uint8_t most = RT_LARGE;
int rt_size(void) { int const s = sized && set_v[SI_TEXTSIZE] < RT_SIZES ? set_v[SI_TEXTSIZE] : RT_NORMAL; return sized && s > most ? most : s; }
void rt_page(void) { sized = os_extras; }
void rt_at_most(int s) { most = (uint8_t)s; rt_page(); }
bool rt_sized(void) { return sized; }
int rt_high(void) { return look[rt_size()].high; }
int rt_base(void) { return look[rt_size()].base; }

/* the character at s is in the font (the narrow one has few signs, the large one none of ours); *n: its bytes */
static bool has(osfont_t f, char const *s, int *n)
{
    uint8_t const c = (uint8_t)*s;
    *n = (c == 0x7f || (c >= 0xe5 && c <= 0xe9)) && s[1] ? 2 : 1;
    if((c >= ' ' && c < 0x7f) || c == 0xe9) return true;
    if(f == OSF_LARGE) { int k; return c != 0xe8 && math_cell((uint8_t const *)s, &k) >= 0; }
    char const one[3] = { *s, *n > 1 ? s[1] : 0, 0 };
    return *n > 1 ? (c == 0xe5 || c == 0xe6) && (uint8_t)s[1] <= 0x25 && os_text_raw_width(f, one) : os_text_raw_width(f, one) != 0;
}
/* s in the font, y its top row; a character it hasn't: the menu font's, on the same base line. Bold: twice, a pixel apart (OSF_BOLD has no space
   or brackets), and the narrow letters, which would close up, each a pixel further */
#ifdef M2_HOST
__attribute__((weak)) void sim_raw_log(int x, int y, int font, char const *str);
#endif
static int run(osfont_t f, int x, int y, uint16_t color, char const *s, bool bold, bool draw)
{
#ifdef M2_HOST
    if(draw && sim_raw_log) sim_raw_log(x, y, f, s);
#endif
    int const x0 = x;
    bool const apart = bold && f == OSF_NARROW;
    while(*s) {
        char t[64];
        int k = 0, n;
        bool const own = f == OSF_MENU || has(f, s, &n);
        while(*s && k < (int)sizeof t - 2) {
            if(has(f, s, &n) != own && f != OSF_MENU) break;
            memcpy(t + k, s, (size_t)n);
            k += n; s += n;
            if(apart) break;
        }
        t[k] = 0;
        osfont_t const g = own ? f : OSF_MENU;
        int const yy = own || f != OSF_LARGE ? y : y + look[RT_LARGE].base - look[RT_LARGE].down - MENU_BASE;
        if(draw) {
            os_text_part(x, yy, g, color, t);
            if(bold) os_text_part(x + 1, yy, g, color, t);
        }
        x += os_text_raw_width(g, t) + (g == OSF_LARGE ? 2 : 0) + apart;     /* (that font leaves out the space after its last letter) */
    }
    return x - x0 + (bold && !apart);
}
int rt_text(int x, int y, uint16_t color, char const *s, bool bold)
{
    int const z = rt_size();
    return run((osfont_t)look[z].font, x, y + look[z].down, color, s, bold, true);
}
int rt_width(char const *s, bool bold) { return run((osfont_t)look[rt_size()].font, 0, 0, 0, s, bold, false); }

int rt_label(int x, int y, uint16_t color, char const *s, bool bold) { return run(OSF_NARROW, x, y, color, s, bold, true); }
int rt_label_width(char const *s, bool bold) { return run(OSF_NARROW, 0, 0, 0, s, bold, false); }

static bool set_size(int s)
{
    if(s < 0 || s >= RT_SIZES || s == rt_size()) return false;
    set_v[SI_TEXTSIZE] = (uint8_t)s;
    calc_save_settings();
    rt_page();
    return true;
}
bool rt_key(int k)
{
    if(!sized || (k != K_PLUS && k != K_MINUS)) return false;
    sign = 1;
    return set_size(rt_size() + (k == K_PLUS ? 1 : -1));
}
int rt_hold(int at)
{
    if(!held) { held = true; held_at = at; }
    return held_at;
}
/* Three letters A in the status bar, small to large, the one in use lit: until the next key */
void rt_sign(void)
{
    if(sign != 1 || !sized) { sign = 0; held = false; return; }
    sign = 2;
    static osfont_t const f[RT_SIZES] = { OSF_SMALL, OSF_MENU, OSF_MATH };
    static int8_t const top[RT_SIZES] = { 7, 2, -1 };     /* (on one base line) */
    int const w = 22, x0 = FR_X + FR_W - 3 * w - 3;
    drect(x0 - 6, FR_Y, FR_X + FR_W - 1, FR_Y + 21, OS_BLACK);
    for(int i = 0; i < RT_SIZES; i++) {
        bool const on = i == rt_size();
        if(on) drect(x0 + i * w, FR_Y + 2, x0 + i * w + w - 1, FR_Y + 20, OS_WHITE);
        os_text_raw(x0 + i * w + (w - os_text_raw_width(f[i], "A") + 1) / 2, FR_Y + top[i], f[i], on ? OS_BLACK : OS_WHITE, "A");
    }
}

static char const *const names[RT_SIZES] = { "Small", LANG_ID(474, "Normal"), "Large" };
popitem_t rt_item(void) { return (popitem_t){ "Text Size", names[rt_size()], 0 }; }
bool rt_choose(void (*behind)(void))
{
    popitem_t it[RT_SIZES];
    for(int i = 0; i < RT_SIZES; i++) it[i] = (popitem_t){ names[i], NULL, POP_CHECK_ANY | (i == rt_size() ? POP_CHECK : 0) };
    bool const whole = popup_whole_frame;
    popup_whole_frame = true;
    int const r = popup_list("Text Size:", it, RT_SIZES, rt_size(), behind);
    popup_whole_frame = whole;
    return r >= 0 && set_size(r);
}
bool rt_tools(int k, void (*behind)(void))
{
    if(k != K_TOOLS) return rt_key(k);
    if(!sized) return false;
    popitem_t const it = rt_item();
    bool const whole = popup_whole_frame;
    popup_whole_frame = true;
    int const r = popup_list("Tools", &it, 1, 0, behind);
    popup_whole_frame = whole;
    return r == 0 && rt_choose(behind);
}
