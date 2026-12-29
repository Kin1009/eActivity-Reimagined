/* THEME1: the palette layer (theme.h). THEME2: icon colours per theme, the
   active tab, preview areas (the Theme picker), and the frame to the panel in
   one transfer as Light's (theme_present). */
#include "os.h"
#include "theme.h"
#include "batt.h"
#include "math2d.h"
#include "osfont.h"
#include "settings.h"
#include "menuanim.h"
#include "memroom.h"
#include "offstyle.h"
#include "parts.h"
#include "selftest.h"
#include <stdlib.h>
#include <string.h>

/* 0xRRGGBB -> the display's RGB565 */
#define C8(h) (uint16_t)(((((h) >> 19) & 0x1f) << 11) | ((((h) >> 10) & 0x3f) << 5) | (((h) >> 3) & 0x1f))

/* The palettes. Every one passes tests/themetest.py: each text colour on its
   background has a WCAG contrast of at least 4.5 (High Contrast: 7), the
   graph colours at least 3 on the page and are told apart from each other.
   The graph colours keep their names (Plot/Line Color lists them: Red,
   Magenta, Green, Cyan, Yellow, and Casio's blue is the Blue one), so the
   accent stays a blue in every theme.
   THEME2: ic1, ic2, ic3 are the theme's icon colours. Casio's icons are drawn
   in blues (navy lines, blue, light-blue fills), oranges/reds and a few
   yellows/greens; on the way to the display each picture colour keeps how
   much white and black it has (its HWB whiteness and blackness: a fill stays
   a light tint, a line a dark shade) and takes the theme's colour for its
   hue family: blues and purples -> ic1, reds and oranges -> ic2, yellows and
   greens -> ic3 (theme.c recolour). Each is >= 3:1 on the page (WCAG for
   shapes) and they are told apart (dE >= 20): tests/theme2test.py.
   ADD A THEME AT THE END ONLY (the saved setting is the index). The Theme
   picker lists a palette with extras (Femboy) last, so it stays at the
   bottom whatever is added after it. */
#define PAL(n, bg, ink, bar, bink, sel, sink, acc, mut, hi, dim, bez, r, g, m, c, y, i1, i2, i3, ex) \
    { n, C8(bg), C8(ink), C8(bar), C8(bink), C8(sel), C8(sink), C8(acc), C8(mut), C8(hi), C8(dim), \
      C8(bez), C8(r), C8(g), C8(m), C8(c), C8(y), C8(i1), C8(i2), C8(i3), ex }
#define PALX PAL
palette_t const palettes[] = {
    /*    name                bg        ink       bar       bar_ink   sel       sel_ink   accent    muted     hi        dim       bezel     red       green     magenta   cyan      yellow    ic1       ic2       ic3     extras */
    /* Light: Casio's own colours (never mapped: here for the tests, the list and the picker's card) */
    PAL("Light",           0xFFFFFF, 0x000000, 0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x0000FF, 0x838183, 0x94CEFF, 0x000000, 0x000000, 0xFF0000, 0x00FF00, 0xFF00FF, 0x00FFFF, 0xFFFF00, 0x006CE8, 0xF05400, 0xF8A418, 0),
    PAL("Dark",            0x121418, 0xE8EAED, 0x262A33, 0xE8EAED, 0x1F5FD6, 0xFFFFFF, 0x7CB0FF, 0x9AA0A6, 0x1E3A5F, 0x000000, 0x000000, 0xFF6B6B, 0x4ADE80, 0xF07BE0, 0x3FD7F0, 0xFFD84D, 0x6FA8FF, 0xFF8A5C, 0xFFD166, 0),
    PAL("Casio Unlocked",  0x000000, 0xFFFFFF, 0x1A1A1A, 0xFFFFFF, 0xFF1A08, 0x000000, 0x6FA8FF, 0xA0A0A0, 0x4A0E08, 0x000000, 0x000000, 0xFF1A08, 0x3DDC5A, 0xFF4FD8, 0x2EE6F0, 0xFFE03A, 0x94B4E8, 0xFF2A18, 0xFF8A70, 0),
    PAL("High Contrast",   0xFFFFFF, 0x000000, 0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x0000C8, 0x404040, 0xBFE3FF, 0x000000, 0x000000, 0xC00000, 0x006B00, 0xA0009A, 0x00707A, 0x8A6A00, 0x0000C8, 0xC00000, 0x8A5A00, 0),
    PAL("Midnight",        0x0B1330, 0xE4EAF8, 0x162350, 0xE4EAF8, 0x3557C8, 0xFFFFFF, 0x8DB8FF, 0x9AA6C4, 0x223A78, 0x000000, 0x000000, 0xFF7A7A, 0x5EE08A, 0xF08AE8, 0x52D8F2, 0xFFD95A, 0x7AA0F8, 0xFFC857, 0xC9D4F2, 0),
    PAL("Ocean",           0x0A2A33, 0xE0F4F6, 0x0F3D4A, 0xE0F4F6, 0x0E7C86, 0xFFFFFF, 0x7FC4FF, 0x93B8BF, 0x134E5C, 0x000000, 0x000000, 0xFF7F7F, 0x6EE39A, 0xF28CE6, 0x5BE7F0, 0xFFDD66, 0x4FD8E6, 0xFF9E80, 0xA8F0D0, 0),
    PAL("Forest",          0x10231A, 0xE4F0E6, 0x1B3A2B, 0xE4F0E6, 0x2E7D4F, 0xFFFFFF, 0x86BCFF, 0x9DB8A5, 0x24503A, 0x000000, 0x000000, 0xFF8070, 0x7EE89A, 0xF08CE0, 0x5ED8E8, 0xF2D65C, 0x7EE89A, 0xF2B544, 0xD8F0A0, 0),
    PAL("Sunset",          0xFFF4E8, 0x3A1F14, 0x8A3A1E, 0xFFF4E8, 0xC2410C, 0xFFFFFF, 0x1D4ED8, 0x7A5A4A, 0xFFD9B8, 0x3A1F14, 0x3A1F14, 0xD0201A, 0x1F7A33, 0xB0207A, 0x0F7C8A, 0x9A7400, 0xC2410C, 0xC8326E, 0xA87400, 0),
    PAL("Solarized Light", 0xFDF6E3, 0x073642, 0x073642, 0xFDF6E3, 0x2073B5, 0xFFFFFF, 0x1E6FB0, 0x586E75, 0xEEE8D5, 0x073642, 0x002B36, 0xDC322F, 0x6F8000, 0xD33682, 0x1D8F86, 0xA07800, 0x268BD2, 0xCB4B16, 0xA88000, 0),
    PAL("Solarized Dark",  0x002B36, 0xEEE8D5, 0x073642, 0xEEE8D5, 0x0E5A8A, 0xFDF6E3, 0x5FB0F0, 0x93A1A1, 0x0B4B5A, 0x000000, 0x000000, 0xF0605A, 0xA8C020, 0xF06AA8, 0x3ECFC0, 0xE0B020, 0x4CA3E0, 0xE8743C, 0xD8B030, 0),
    PAL("Mono",            0xF2F2EE, 0x1A1A1A, 0x1A1A1A, 0xF2F2EE, 0x3A3A3A, 0xF2F2EE, 0x2E4F7A, 0x5E5E5E, 0xC8CCD4, 0x1A1A1A, 0x000000, 0xA8473F, 0x4E7A45, 0x8E4F86, 0x3E7A82, 0x8A7430, 0x2E4F7A, 0x8A6A58, 0x4F7A48, 0),
    PAL("Mint",            0xEFFAF5, 0x10362A, 0x0F5A45, 0xEFFAF5, 0x15805F, 0xFFFFFF, 0x1F5FC4, 0x4F6E64, 0xC6EEDD, 0x10362A, 0x000000, 0xD0302A, 0x1E8A3C, 0xB02A90, 0x0E8090, 0x9A7A00, 0x12886A, 0xE0604E, 0x2A84B8, 0),
    /* FEMBOY (Sayer 7 Dec 17:47: public, at the very bottom of the list). Soft pink page, deep plum
       text, hot-pink lit rows, a rose-to-lavender gradient on the bars (bar = its middle; theme.c
       FB_G0/FB_G1), baby-blue fill. The graph colours keep their names: Red is a hot pink-red, Magenta
       a lavender-purple, Cyan a baby blue, Blue (the accent) a periwinkle blue. Icons: lavender lines,
       hot-pink accents, periwinkle. extras = 1 (theme.h) */
    PALX("Femboy",          0xFFF6FA, 0x3A1940, 0xA2489E, 0xFFFFFF, 0xC8317A, 0xFFFFFF, 0x3D5CD6, 0x7A5E78, 0xD4E8FF, 0x3A1940, 0x3A1940, 0xD81B67, 0x2A8550, 0x9A3CC8, 0x1A80B0, 0x9C7400, 0x8A4FD0, 0xE0408A, 0x5B8FE8, 1),
    /* THEME2 (Sayer 8 Dec 16:53: "need more themes"): nine more, each with its own icon colours */
    PAL("Arctic",          0x2E3440, 0xECEFF4, 0x3B4252, 0xECEFF4, 0x4C6A96, 0xFFFFFF, 0x8FB4F0, 0xAAB2C0, 0x3E4C66, 0x000000, 0x000000, 0xF08088, 0xA3D08C, 0xD0A0C8, 0x88D0E0, 0xEBCB8B, 0x88C8DC, 0xE0956E, 0xEBCB8B, 0),
    PAL("Grape",           0x1E1530, 0xF0E8FF, 0x2D2148, 0xF0E8FF, 0x7A3FC8, 0xFFFFFF, 0x8AA6FF, 0xAFA0CC, 0x3C2A64, 0x000000, 0x000000, 0xFF7A90, 0x6EE0A0, 0xF08CF0, 0x6ED8F0, 0xFFD870, 0xB48CFF, 0xFF7AC0, 0xFFD870, 0),
    PAL("Coffee",          0x2A1F1A, 0xF3E8DC, 0x3A2A22, 0xF3E8DC, 0x8A5A3A, 0xFFFFFF, 0x8CB4FF, 0xBCA890, 0x4A3628, 0x000000, 0x000000, 0xFF8070, 0x8CD890, 0xE89AD0, 0x70D0D8, 0xF0C860, 0xE0A868, 0xF07858, 0xF3D9A8, 0),
    PAL("Paper",           0xF7F1E3, 0x2B2620, 0x4A4036, 0xF7F1E3, 0x5A4E42, 0xFFFFFF, 0x2A4FA0, 0x6A6054, 0xE6DCC4, 0x2B2620, 0x2B2620, 0xB0342A, 0x3E7A3A, 0x96407E, 0x2A7480, 0x8A6A10, 0x3A5A8A, 0xA8502A, 0x7A6A30, 0),
    PAL("Neon",            0x07060D, 0xF2F2FF, 0x14121F, 0xF2F2FF, 0xD0109E, 0xFFFFFF, 0x6E9BFF, 0xA8A6C0, 0x2A1240, 0x000000, 0x000000, 0xFF4A6A, 0x3CFF8A, 0xFF5AF0, 0x30F0FF, 0xF4FF50, 0x30E8FF, 0xFF3AC8, 0xB8FF40, 0),
    PAL("Lavender",        0xF6F3FF, 0x241E40, 0x4A3A8C, 0xF6F3FF, 0x6A4FC8, 0xFFFFFF, 0x2850C8, 0x655C80, 0xE0D8FA, 0x241E40, 0x241E40, 0xC8304A, 0x2A7A48, 0xA03AA8, 0x1A7890, 0x8A7000, 0x6A48C8, 0xD2507E, 0x288C8C, 0),
    PAL("Amber",           0x140E04, 0xFFC266, 0x241A08, 0xFFC266, 0xA86A10, 0x000000, 0x8AAEFF, 0xC09A60, 0x3A2A08, 0x000000, 0x000000, 0xFF6A5A, 0x9CE070, 0xF08CD8, 0x6CD8E8, 0xFFF080, 0xFFB040, 0xFF7A3A, 0xFFE8A0, 0),
    PAL("Sky",             0xF2F8FF, 0x0E2A47, 0x1E5FA8, 0xF2F8FF, 0x1E6FD0, 0xFFFFFF, 0x1A4FC0, 0x4E6580, 0xC0DCFF, 0x0E2A47, 0x0E2A47, 0xD0283A, 0x1E7E3E, 0xA82A96, 0x0E7A96, 0x8E7200, 0x2A7AD8, 0xC86E00, 0x3A9A6A, 0),
    PAL("Slate",           0xEEF1F4, 0x1C2430, 0x2F3B4A, 0xEEF1F4, 0x3F5A7A, 0xFFFFFF, 0x2552B8, 0x56606E, 0xC6D4E4, 0x1C2430, 0x1C2430, 0xC0303A, 0x2A7A44, 0x9A3A92, 0x1A7484, 0x8A6E00, 0x3E6E9C, 0xC86A3A, 0x3A9488, 0),
    /* V103THEME (Sayer 20 Dec 18:01: "we need an oled mode"): pure black page, bars, popups and
       bezel (an OLED panel's pixels off); soft white text (not 100%: calmer at night); one calm
       teal-blue for the lit row (not Casio Unlocked's red, nor Neon's pink, nor Dark's bright blue),
       Casio's blue a sky blue; the bars are told from the page by a thin rule (theme.c, bar == bg),
       popups by their own outline. The dim dots are black, the light-blue fill a deep blue. */
    PAL("OLED",            0x000000, 0xE6E6E6, 0x000000, 0xE6E6E6, 0x0E4E66, 0xF2F2F2, 0x6EAAF0, 0x9A9A9A, 0x0C2A3C, 0x000000, 0x000000, 0xFF6B6B, 0x4ADE80, 0xF07BE0, 0x3FD7F0, 0xFFD84D, 0x6EAAF0, 0xF0A060, 0x7FD6B0, 0),
    /* V103THEME2 (Sayer 20 Dec 20:18: "dark femboy theme, more themes as well"). Femboy Dark: Femboy's
       extras (extras = 2: its own gradient, hearts and cursor, theme.c fbx) on a near-black plum page,
       soft pink-white text, hot-pink lit rows, deep rose-to-lavender bars, lilac / pink / baby-blue icons */
    PALX("Femboy Dark",     0x1A1020, 0xF5E6F0, 0xA2489E, 0xFFFFFF, 0xC8317A, 0xFFFFFF, 0x9DB4FF, 0xB8A2BC, 0x3E2250, 0x000000, 0x000000, 0xFF6FA8, 0x6EE0A0, 0xD08CFF, 0x7CD4FF, 0xFFD86A, 0xB48CFF, 0xFF7AB8, 0x8FB8FF, 2),
    /* ... and five more, each unlike the 23 before: Ember (graphite page, a burning-orange lit row),
       Blueprint (a blue page, white lines, a pale lit row with dark text), Lemon (a pale yellow page,
       gold bars), Retro (a handheld's olive-green screen) and High Contrast Dark (black page, white
       bars with black text, a yellow lit row: 7:1 everywhere, for low vision in the dark) */
    PAL("Ember",           0x141519, 0xF2E9E1, 0x3C1C12, 0xFFE6D2, 0xB8471A, 0xFFFFFF, 0xFFB067, 0xB0A49A, 0x3A2A22, 0x000000, 0x000000, 0xFF7A66, 0x8ED08A, 0xE99ADB, 0x6FD3E0, 0xFFD25E, 0x8FB8F0, 0xFF8A4C, 0xF2C14E, 0),
    PAL("Blueprint",       0x10386B, 0xEAF4FF, 0x0A2850, 0xEAF4FF, 0xCFE6FF, 0x0A2850, 0x9CCBFF, 0xA9BCD6, 0x1E4C85, 0x041428, 0x041428, 0xFF8C8C, 0x7CE6A0, 0xF0A0F0, 0x7FF0FF, 0xFFE66B, 0xA8D0FF, 0xFF9E7A, 0xFFE07A, 0),
    PAL("Lemon",           0xFFF7C2, 0x2E2A10, 0x5C4A00, 0xFFF7C2, 0x8A6400, 0xFFFFFF, 0x2348B8, 0x6E6440, 0xF0DE86, 0x2E2A10, 0x2E2A10, 0xC0282A, 0x2A7A2A, 0xA8288C, 0x0A7890, 0x8A6A00, 0x3A62C8, 0xD8641E, 0x6A8A10, 0),
    PAL("Retro",           0xC5D3A0, 0x1E3320, 0x34502E, 0xDDE6C0, 0x3E5F2E, 0xE8F0D0, 0x203C9A, 0x44543A, 0xA9BE80, 0x1E3320, 0x1E3320, 0x9A1E1E, 0x1E6A1E, 0x7A1E7A, 0x0E5E6E, 0x6A5A00, 0x2C4E9A, 0x9A3E1E, 0x3E6A1E, 0),
    PAL("High Contrast Dark", 0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0xFFE600, 0x000000, 0x8CC8FF, 0xC8C8C8, 0x1A3A66, 0x000000, 0x000000, 0xFF6060, 0x40FF40, 0xFF70FF, 0x40FFFF, 0xFFFF40, 0x8CC8FF, 0xFF9040, 0xFFE600, 0),
    /* GAYTHEME (Kin, 24 Dec): Femboy's extras in the gay men's flag's colours (green, teal, white, blue, indigo):
       a mint page with deep green text, or a near-black navy one with mint-white text; indigo lit rows, teal-to-indigo
       bars (bar = their middle), mint hearts. extras = 3 and 4 (fbx) */
    PALX("Femboy (Gay)",     0xDAF8E6, 0x063C32, 0x2B6296, 0xFFFFFF, 0x5049CC, 0xFFFFFF, 0x0A5CA8, 0x3E645E, 0xA8EBCB, 0x063C32, 0x063C32, 0xC8303C, 0x0A7A4C, 0x9A3CB8, 0x0E7C9C, 0x846A00, 0x5049CC, 0x0A8C68, 0x3478BC, 3),
    PALX("Femboy (Gay) Dark", 0x0B1424, 0xE2F8F0, 0x2B6296, 0xFFFFFF, 0x5650D8, 0xFFFFFF, 0x8CBCF4, 0x93B0B8, 0x14403F, 0x000000, 0x000000, 0xFF7C86, 0x5CE8A8, 0xD894FF, 0x5CD4F0, 0xFFD86A, 0x8F8AFF, 0x78E8B8, 0x7BB4F0, 4),
    /* SYRUP (Sayer, 24 Dec: thanks to OverheatedSyrup, who boosted the Casio Unlocked server and tested the storage unlock):
       a warm maple-brown page with cream text, bars from dark maple to amber (bar = their middle), a golden lit row with dark
       text, and a drip in the status bar's corner. extras = 5 (fbx): the gradient, none of Femboy's hearts */
    PALX("Syrup",           0x381D0C, 0xFFF0D8, 0x5E3410, 0xFFF4E0, 0xE8A62C, 0x2A1404, 0x9CC2FF, 0xCDB08C, 0x5E3614, 0x120802, 0x1C0D04, 0xFF8672, 0x86DC92, 0xF29CDC, 0x6CDCE8, 0xFFD028, 0xF2C860, 0xF09040, 0xFFE2A0, 5),
    /* V200PRIDE (Sayer, 25 Dec: "add a lgtbq themes section ... and then make a few more themes for that"): five flags, light and
       dark (extras = 6 to 15, fbx). Kin, 26 Dec ("the gradient colors ... look at the pic"): no blends. Each bar is one colour of
       the flag, or a dark one, with the flag itself in clean stripes along its edge (EDGE rows) and its mark in the corner; a
       quiet page; the lit row is another of the flag's colours. Trans: the flag's blue, a rose lit row. Lesbian: its deep rose,
       a burnt orange; dark: its pink. Bi: its blue, its magenta. Nonbinary (Kin, 27 Dec: "flag stack"): the screen is
       the flag from top to bottom: a yellow bar, a white page, a purple lit row, a black tab bar (fbx's bar2), and no stripes
       on the edge; dark: the page is its black. Pride: ink bars, a violet
       lit row; dark: its orange: the rainbow is the stripes' alone */
    PALX("Trans",           0xF1FAFF, 0x12284A, 0x5BCEFA, 0x0C2040, 0xB83C6A, 0xFFFFFF, 0x1F55B8, 0x4A6078, 0xFAD3DD, 0x12284A, 0x12284A, 0xC8283C, 0x1E7A44, 0xA8309A, 0x0C7898, 0x8A6E00, 0x1F86B8, 0xC8507C, 0x7A62C0, 6),
    PALX("Trans Dark",      0x0B1624, 0xE8F6FF, 0x1B3A56, 0xFFFFFF, 0xF5A9B8, 0x2A0F1C, 0x7FB8FF, 0x9DB2C6, 0x1C4460, 0x000000, 0x000000, 0xFF7A78, 0x6CE09A, 0xE48CF4, 0x5BDCF0, 0xFFDA6A, 0x5BCEFA, 0xF5A9B8, 0xC4B4FF, 7),
    PALX("Lesbian",         0xFFF5EE, 0x3E0A28, 0xA30262, 0xFFFFFF, 0xC03C08, 0xFFFFFF, 0x2C50B8, 0x7A5260, 0xFFD6BC, 0x4A0C30, 0x4A0C30, 0xC81E1E, 0x2A7038, 0xA8309A, 0x107484, 0x866400, 0xB0407E, 0xCC4A10, 0xA06A00, 8),
    PALX("Lesbian Dark",    0x200A16, 0xFFE6E0, 0x561038, 0xFFFFFF, 0xD362A4, 0x2E0812, 0xBCB0FF, 0xD6A8B4, 0x5A1C40, 0x080104, 0x080104, 0xFF7466, 0x84DC94, 0xF08CE0, 0x6CDCEC, 0xFFD85E, 0xE884BC, 0xFF9A56, 0xFFD0A0, 9),
    PALX("Bi",              0xF6F3FD, 0x180F4C, 0x0038A8, 0xFFFFFF, 0xC80268, 0xFFFFFF, 0x1440C0, 0x5A5480, 0xE8D0EE, 0x180F4C, 0x180F4C, 0xC42832, 0x207444, 0xB01A80, 0x0C7090, 0x806600, 0x7A3E9C, 0xD0207A, 0x2C62C4, 10),
    PALX("Bi Dark",         0x0C1030, 0xE6ECFF, 0x1C2C78, 0xFFFFFF, 0xD60270, 0xFFFFFF, 0x8CB4FF, 0xA4B0D8, 0x2A3A80, 0x00061C, 0x000414, 0xFF7070, 0x68E0A0, 0xF48CEC, 0x64DCF4, 0xFFDC70, 0xB890FF, 0xFF6CB0, 0x74A8FF, 11),
    PALX("Nonbinary",       0xFFFFFF, 0x242424, 0xFCF434, 0x1C1C1C, 0x8A48C4, 0xFFFFFF, 0x3450C0, 0x605C64, 0xE9DAF8, 0x242424, 0x242424, 0xC62A2A, 0x287838, 0xA8309E, 0x0E7488, 0x867000, 0x8644C0, 0xB48600, 0x5C6470, 12),
    PALX("Nonbinary Dark",  0x1A1A1A, 0xFFFFFF, 0xFCF434, 0x1A1A1A, 0x8E4CC6, 0xFFFFFF, 0x9CBCFF, 0xBAB6A4, 0x43345A, 0x080808, 0x080808, 0xFF8078, 0x86E096, 0xF094EC, 0x70DCEA, 0xFFE040, 0xC792F5, 0xFCF434, 0xFFFFFF, 13),
    PALX("Pride",           0xFFFFFF, 0x20203A, 0x24263E, 0xFFFFFF, 0x732982, 0xFFFFFF, 0x24408E, 0x5C5C70, 0xD6E6FF, 0x20203A, 0x20203A, 0xD00A0A, 0x008026, 0xB02098, 0x0A7C96, 0x8C7000, 0x2A5CC8, 0xE03A10, 0x008A3A, 14),
    PALX("Pride Dark",      0x0E0E12, 0xF4F4F6, 0x2A2A36, 0xFFFFFF, 0xFF8C00, 0x140A00, 0x7CA8FF, 0xA6A6B0, 0x30244A, 0x000000, 0x000000, 0xFF6A5C, 0x50E07C, 0xE888F8, 0x50D4F0, 0xFFE03C, 0x6CA0FF, 0xFF8C3C, 0xFFE03C, 15),
};
int const theme_count = sizeof palettes / sizeof palettes[0];
int theme_cur;

/* V110MYTHEME: the custom themes (theme.h), in one block on the heap (static RAM is all but full in the giac
   build), made at the first use; cur_pal and cur_ic: the theme in use's palette and icon colours */
static struct {
    int n;
    theme_def_t d[TH_CUSTOMS + 1];      /* (the last: the editor's own, TH_EDIT) */
    palette_t p[TH_CUSTOMS + 1];
    uint16_t bar2[TH_CUSTOMS + 1], bar2_ink[TH_CUSTOMS + 1];
    uint16_t ic[3][3];
} *cu;
static palette_t const *cur_pal = palettes;
static int cu_slot(int t) { return cu && t >= TH_CUSTOM && (t < TH_CUSTOM + cu->n || t == TH_EDIT) ? t - TH_CUSTOM : -1; }
palette_t const *theme_pal(int t)
{
    int k = cu_slot(t);
    return k >= 0 ? &cu->p[k] : &palettes[t > 0 && t < theme_count ? t : 0];
}

//--- One colour ------------------------------------------------------------------

static int lum8(int r, int g, int b) { return (r * 54 + g * 183 + b * 19) >> 8; }
static void rgb8(uint16_t c, int *v)
{
    v[0] = (c >> 11) << 3; v[1] = ((c >> 5) & 63) << 2; v[2] = (c & 31) << 3;
    v[0] |= v[0] >> 5; v[1] |= v[1] >> 6; v[2] |= v[2] >> 5;
}
static uint16_t pack8(int r, int g, int b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
/* x / 255, rounded, for 0 <= x <= 255 * 255 */
static inline int div255(int x) { x += 128; return (x + (x >> 8)) >> 8; }

/* A colour on a bar (the status bar's icons): Casio's black is at one end of
   the scale and its white at the other; a dark palette turns its lightness
   over first (hue kept), so the battery's green stays a green */
static uint16_t scale(uint16_t c, uint16_t black, uint16_t white)
{
    int v[3], a[3], b[3];
    rgb8(c, v); rgb8(black, a); rgb8(white, b);
    int *lo = a, *hi = b;               /* 0 -> black's colour, 255 -> white's */
    if(lum8(a[0], a[1], a[2]) > lum8(b[0], b[1], b[2])) {
        int mx = v[0] > v[1] ? (v[0] > v[2] ? v[0] : v[2]) : (v[1] > v[2] ? v[1] : v[2]);
        int mn = v[0] < v[1] ? (v[0] < v[2] ? v[0] : v[2]) : (v[1] < v[2] ? v[1] : v[2]);
        int s = 255 - mx - mn;
        for(int i = 0; i < 3; i++) v[i] += s;
        lo = b; hi = a;
    }
    for(int i = 0; i < 3; i++) {
        if(v[i] < 0) v[i] = 0;
        if(v[i] > 255) v[i] = 255;
        v[i] = lo[i] + (hi[i] - lo[i]) * v[i] / 255;
    }
    return pack8(v[0], v[1], v[2]);
}

/* k/8 of a, the rest b */
static uint16_t mix(uint16_t a, uint16_t b, int k)
{
    int r = ((a >> 11) * k + (b >> 11) * (8 - k)) / 8;
    int g = (((a >> 5) & 63) * k + ((b >> 5) & 63) * (8 - k)) / 8;
    int bl = ((a & 31) * k + (b & 31) * (8 - k)) / 8;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

/* HSV in integers: h 0..359, s and v 0..255 */
static void to_hsv(int const *v, int *h, int *s, int *val)
{
    int r = v[0], g = v[1], b = v[2];
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int d = mx - mn;
    *val = mx;
    *s = mx ? 255 * d / mx : 0;
    if(!d) { *h = 0; return; }
    int H = mx == r ? 60 * (g - b) / d : mx == g ? 120 + 60 * (b - r) / d : 240 + 60 * (r - g) / d;
    *h = H < 0 ? H + 360 : H;
}
static void from_hsv(int h, int s, int v, int *o)
{
    h = ((h % 360) + 360) % 360;
    int i = h / 60, f = h % 60;
    int p = v * (255 - s) / 255, q = v * (255 - s * f / 60) / 255, t = v * (255 - s * (60 - f) / 60) / 255;
    int r, g, b;
    switch(i) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    o[0] = r; o[1] = g; o[2] = b;
}

/* THEME2, V110POLISH: a picture's colour (an icon) in the theme. A grey lands between the surface (white) and its ink
   (black). A colour belongs to one of three hue families (Casio's blues and purples, its reds and oranges, its yellows
   and greens) and takes the theme's own icon colours for it (icon_cols.h, tools/iconpal.py): on the page Casio's
   bright blue is the family's fill, its navy the line, black the ink, by how black the colour is, and what white it
   has (a blended edge, a pale fill) the page's; on a lit row Casio's light blue, orange and amber are the family's lit
   colour, solid, and only what is whiter than them goes to the row's text, what is blacker to the row. (It was each
   colour's white, black and colour parts mapped alone: a dark theme's navy lines came out half light ink and
   the lit icons' light blue three fifths white, pale and washed out, and the picture's noise showed in both.) A hue
   well off its family's (Casio's navy and blue are near) keeps the rest of its offset */
#include "icon_cols.h"
static uint16_t const (*cur_ic)[3] = icon_cols[0];     /* (V110MYTHEME) */
static inline int iabs(int x) { return x < 0 ? -x : x; }
static uint16_t recolour(uint16_t c, uint16_t white, uint16_t black, bool lit)
{
    static int16_t const href[3] = { 215, 22, 40 };   /* Casio's blue, orange, yellow */
    int v[3], W[3], K[3], C[3], o[3];
    rgb8(c, v);
    int r = v[0], g = v[1], b = v[2];
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int p = mx - mn, w = mn, k = 255 - mx;
    rgb8(white, W); rgb8(black, K);
    if(p < 24 && !(lit && p > 8 && p * 6 > mx)) {   /* a grey: no hue to speak of (near a lit row's black a little is some) */
        w += p >> 1;
        for(int i = 0; i < 3; i++) o[i] = div255(W[i] * w + K[i] * (255 - w));
        return pack8(o[0], o[1], o[2]);
    }
    /* the family, from the hue: reds/oranges (hue < 32 or >= 300), yellows/greens (32..150), blues/purples (150..300) */
    int H, S, V;
    to_hsv(v, &H, &S, &V);
    int f = H >= 300 || H < 32 ? 1 : H < 150 ? 2 : 0, d = H - href[f];
    if(d > 180) d -= 360;
    if(d < -180) d += 360;
    d = d > 44 ? 30 : d < -44 ? -30 : d > 8 ? d - 8 : d < -8 ? d + 8 : 0;
    uint16_t const (*ic)[3] = cur_ic;
    if(lit) {
        rgb8(ic[2][f], C);
        /* (a light blue fill is all icon blue; the soft edge of white in Casio's warm tint is mostly white) */
        if(!f || mx >= 200) w = w > 155 ? (w - 155) * 255 / 100 : 0;
        k = k > 16 ? (k - 16) * 255 / 239 : 0;
        /* (Casio's strong blue there is what a light blue outline is filled with: a shade nearer to the row,
           or, on an orange or yellow row, to its text when the icon's colour lies on that side: blue mixed with
           such a row goes grey) */
        int rel = mn * 255 / mx;
        if(!f && rel < 150) {
            int near = (150 - rel) * 88 / 150;
            if(K[0] > K[2] + 60 && K[1] > 60 && (C[1] > K[1]) == (W[1] > K[1])) w += near * (255 - w - k > 0 ? 255 - w - k : 0) / 255;
            else k += near * (255 - k) / 255;
        }
        if(w + k > 255) k = 255 - w;
    }
    else {
        int A[3], N[3], t = 512 * k / (p + k);      /* (256: half black, Casio's navy) */
        rgb8(ic[0][f], A); rgb8(ic[1][f], N);
        for(int i = 0; i < 3; i++) C[i] = t <= 256 ? A[i] + (N[i] - A[i]) * t / 256 : N[i] + (K[i] - N[i]) * (t - 256) / 256;
        k = 0;
        w = w > 96 ? w : w > 8 ? (w - 8) * 96 / 88 : 0;   /* (a dark line's edge: not back to the fill's own shade) */
    }
    if(d) {
        int h2, s2, v2;
        to_hsv(C, &h2, &s2, &v2);
        from_hsv(h2 + d, s2, v2, C);
    }
    for(int i = 0; i < 3; i++) o[i] = div255(C[i] * (255 - w - k) + W[i] * w + K[i] * k);
    return pack8(o[0], o[1], o[2]);
}

/* FEMBOY: the colours of the extras (theme.h), per palette (palette_t.extras: 1 Femboy,
   V103THEME2: 2 Femboy Dark; 3 Femboy (Gay), 4 Femboy (Gay) Dark): the bars' gradient from g0 at the left to g1 at the right
   (white text >= 4.5 all along), the hearts, the cursor (4.5 on the page), a popup's sparkle
   (0: a popup gets no heart nor sparkle). SYRUP: 5, no hearts (0: no sparkles, heart cursor or splash line either) but a drip */
/* V200PRIDE: 6 to 15: no hearts either, but a flag (flags), its mark (marks) in up to two colours (m0, m1), and plain bars */
typedef struct { uint32_t g[2]; uint32_t heart, cursor, drip, spark, m0, m1, bar2; uint8_t flag; } fbx_t;     /* (bar2: a tab bar of its own colour, white on it) */
#define G2(a, b, ...) { .g = { a, b }, __VA_ARGS__ }
#define FX(heart_, cursor_, drip_) .heart = heart_, .cursor = cursor_, .drip = drip_
static fbx_t const fbx[] = {
    G2(0, 0, FX(0, 0, 0)),
    G2(0xC03A7C, 0x8456C0, FX(0xFFC8E6, 0xD81B67, 0)),     /* Femboy: rose to lavender, pastel pink, hot pink */
    G2(0xC03A7C, 0x8456C0, FX(0xFFC8E6, 0xFF6FA8, 0), .spark = 0xD08CFF),     /* Femboy Dark: the same bars on the dark page ("keep the gradient"), a lighter cursor */
    G2(0x067A61, 0x5049CC, FX(0xB4F5D8, 0x067A61, 0)),     /* Femboy (Gay): teal to indigo, mint, teal */
    G2(0x067A61, 0x5049CC, FX(0xB4F5D8, 0x3EE0BC, 0), .spark = 0x7BADE2),     /* Femboy (Gay) Dark: the same bars, a lighter cursor, the flag's blue */
    G2(0x2A1206, 0x8A5210, FX(0, 0, 0xE8A62C)),            /* Syrup: dark maple to amber */
    { .flag = 1, .m0 = 0x0C2040 },                         /* Trans */
    { .flag = 1, .m0 = 0xFFD0DA },
    { .flag = 2, .m0 = 0xFFC4E4, .m1 = 0xFF9A56 },         /* Lesbian */
    { .flag = 2, .m0 = 0xF09CCC, .m1 = 0xFF9A56 },
    { .flag = 3, .m0 = 0xFF8CC4, .m1 = 0x9CC0FF },         /* Bi */
    { .flag = 3, .m0 = 0xFF6CB0, .m1 = 0x7CA4FF },
    { .flag = 4, .m0 = 0x2C2C2C, .m1 = 0x9C59D1, .bar2 = 0x2C2C2C },      /* Nonbinary */
    { .flag = 4, .m0 = 0x2C2C2C, .m1 = 0x9C59D1, .bar2 = 0x3C3444 },
    { .flag = 5 },                                         /* Pride */
    { .flag = 5 },
};
/* V200PRIDE: the flags' real colours, in stripes: on the bars' edge, and the sun of the power-off style Theme */
static struct { uint8_t n; uint16_t c[6]; } const flags[] = {
    { 5, { C8(0x5BCEFA), C8(0xF5A9B8), C8(0xFFFFFF), C8(0xF5A9B8), C8(0x5BCEFA) } },
    { 5, { C8(0xD52D00), C8(0xFF9A56), C8(0xFFFFFF), C8(0xD362A4), C8(0xA30262) } },
    { 5, { C8(0xD60270), C8(0xD60270), C8(0x9B4F96), C8(0x0038A8), C8(0x0038A8) } },
    { 4, { C8(0xFCF434), C8(0xFFFFFF), C8(0x9C59D1), C8(0x2C2C2C) } },
    { 6, { C8(0xE40303), C8(0xFF8C00), C8(0xFFED00), C8(0x008026), C8(0x24408E), C8(0x732982) } },
};
bool theme_pride(int t) { return t < TH_CUSTOM && theme_pal(t)->extras && theme_pal(t)->extras != EX_SYRUP; }
/* flag f's (1 up) colour at k of d */
static uint16_t flag_at(int f, int k, int d) { return flags[f - 1].c[k * flags[f - 1].n / d]; }
int theme_flag(int t, int k, int d)
{
    int f = fbx[theme_pal(t)->extras].flag;
    return f ? flag_at(f, k < 0 ? 0 : k >= d ? d - 1 : k, d) : -1;
}
static uint16_t fb_heart_c, fb_cursor_c;

/* channel s (0 red) of the bars' colour at column k of d + 1, in quarters (0 .. 1020) */
static int grad_q(fbx_t const *e, int s, int k, int d)
{
    int a = (e->g[0] >> (16 - 8 * s)) & 255, b = (e->g[1] >> (16 - 8 * s)) & 255;
    return a * 4 + (b - a) * 4 * k / (d > 0 ? d : 1);
}

/* V103THEME2: the gradient at column k of d + 1, in 8-bit channels (x 4: a quarter step of
   RGB565's), then to RGB565 with a 2 x 2 ordered dither (phase: (x & 1) + 2 (y & 1)), so its
   steps (8 levels of red across the screen: bands 48 columns wide) melt into a smooth blend */
static uint16_t grad_at(fbx_t const *e, int k, int d, int phase)
{
    static uint8_t const bayer[4] = { 0, 2, 3, 1 };
    int t = bayer[phase & 3], o[3];
    for(int s = 0; s < 3; s++) {
        int v = grad_q(e, s, k, d);
        int bits = s == 1 ? 6 : 5, q = 4 << (8 - bits);        /* a step of the channel, in quarters */
        int n = (v + t * (q >> 2)) / q;
        if(n > (1 << bits) - 1) n = (1 << bits) - 1;
        o[s] = n;
    }
    return (uint16_t)((o[0] << 11) | (o[1] << 5) | o[2]);
}

/* V103THEME2: a colour v mapped onto a bar (from Casio's c) moved by the gradient's offset g - bar from
   the bar's middle colour, as much as c is dark (Casio's black: all of it; its white: none) */
static uint16_t grad_shift(uint16_t v, uint16_t c, uint16_t g, uint16_t bar)
{
    int k = 255 - ((((c >> 11) << 3) * 54 + (((c >> 5) & 63) << 2) * 183 + ((c & 31) << 3) * 19) >> 8);
    int r = (v >> 11) + ((g >> 11) - (bar >> 11)) * k / 255;
    int gg = ((v >> 5) & 63) + (((g >> 5) & 63) - ((bar >> 5) & 63)) * k / 255;
    int b = (v & 31) + ((g & 31) - (bar & 31)) * k / 255;
    r = r < 0 ? 0 : r > 31 ? 31 : r; gg = gg < 0 ? 0 : gg > 63 ? 63 : gg; b = b < 0 ? 0 : b > 31 ? 31 : b;
    return (uint16_t)((r << 11) | (gg << 5) | b);
}

/* THEME2: palette t's bar colour at column i of w (the Theme picker's chips), row y
   (the dither's phase): its bar, or Femboy's gradient */
uint16_t theme_card_bar(int t, int i, int w, int y)
{
    palette_t const *p = theme_pal(t);
    if(!p->extras || fbx[p->extras].flag || w < 2) return p->bar;
    return grad_at(&fbx[p->extras], i, w - 1, (i & 1) + 2 * (y & 1));
}

/* the extras' state (below, FEMBOY) */
static bool fb_on(void);
static void fb_frame(int nsel);
static int fb_n, fb_seln;
static uint16_t fb_grad[3][DWIDTH];   /* (V103THEME2: two rows of the dither; V200PRIDE: the flag, for the bars' edge) */
static int16_t fb_cx, fb_cy, fb_cw, fb_ch;
static int fb_grad_w;

#include <string.h>
#ifndef M2_HOST
#include <gint/kmalloc.h>
#endif
/* V103THEME2: the smooth dimming (dim_row, below) */
static uint16_t const *bgpic;           /* BACKPIC: below, theme_back */
static bool row_dim;
static uint16_t dim_c;                  /* the palette's dim colour (theme_set) */
static uint16_t shadow_c;               /* V200DIM: a popup's shadow: black in a dark theme, the ink in a light one, as Casio's */
static void dcache_clear(void);
/* V200DIM: a pixel of the screen behind a popup: what it shows is in behind[] (theme_popup_dim) */
static inline __attribute__((always_inline)) bool behind_px(uint16_t c) { return c == TH_T_DIM || c == TH_T_DIM2; }
/* THEME2: worked out once per theme (theme_set) */
static uint16_t tab_bg, tab_ink;        /* the active tab: the page's colours, or in a dark theme the lit row's */
static uint16_t blk_bg, blk_ink;        /* V103THEME: a black page (theme_black_page) and its text */
static uint16_t bar2, bar2_ink;         /* V110MYTHEME: the tab bar's colours: a custom theme's Secondary, Nonbinary's black, else the bar's */
static bool two_bars;                   /* it has its own */
static uint16_t bar2_rule;              /* ... its rule */
static uint16_t bar_rule;               /* V103THEME: the bars' edge rule when a bar is the page's colour (OLED), else 0 */
/* V103THEME: popups' panels over a dimmed screen (theme_popup_rect) */
static int16_t popr[POP_MAX][5];         /* (the fifth: 1 = with Casio's shadow, theme_popup_shadow) */
static int popn;
/* V103THEME: the black page's box (blkr, blk_on: theme_black_page; os_clear forgets it) */
static int16_t blkr[4];
static bool blk_on;
/* V103THEME: the rows with a lit box in them (set as it is tagged, forgotten with the tags by os_clear): only on
   those is a grey next to a lit pixel looked for (map_span: a lit box's blended edge), so the greys of text and
   icons elsewhere cost what they did. (V110POLISH: it was the row's first lit column, kept while HOME moves the
   lit tile without clearing the screen: right of an earlier tile the lit tile's corner greys were the page's,
   light pixels in a dark theme) */
static bool lit_on[DHEIGHT];

static bool contrast_at_least(uint16_t a, uint16_t b, int num10);
static int lin_tab(int v8);
/* V103THEME: lin_tab's inverse (0..10000 -> 0..255) */
static int unlin(int L)
{
    int lo = 0, hi = 255;
    while(lo < hi) { int m = (lo + hi) >> 1; if(lin_tab(m) < L) lo = m + 1; else hi = m; }
    return lo;
}
/* V103THEME: a colour put between dark and light in linear light, channel by channel: its contrast
   with Casio's white (now light) and black (now dark) shrinks no more than the theme's range does
   (a grey tile under white text keeps 4.5) */
static uint16_t scale_lin(uint16_t c, uint16_t dark, uint16_t light)
{
    int v[3], a[3], b[3];
    rgb8(c, v); rgb8(dark, a); rgb8(light, b);
    for(int i = 0; i < 3; i++) {
        int la = lin_tab(a[i]), lb = lin_tab(b[i]), lv = lin_tab(v[i]);
        v[i] = unlin(la + (lb - la) * lv / 10000);
    }
    return pack8(v[0], v[1], v[2]);
}
/* A Casio dim icon may need a little more separation from its themed surface: towards the ink a step at a
   time, so that it still looks dimmed (the ink itself is a button that works). 5.6: lin_tab's straight pieces
   read a dark bar up to 0.6 too high (Syrup's), and 4.5 is wanted */
static uint16_t readable_gray(uint16_t c, uint16_t bg, uint16_t ink)
{
    uint16_t v = scale(c, bg, ink), w = v;
    for(int k = 1; k <= 8 && !contrast_at_least(w, bg, 56); k++) w = mix(ink, v, k);
    return w;
}
/* V110FILES: System > CG100+ > Colour-blind Safe: the graph colours (Plot and Line
   Color's Red, Magenta, Green, Cyan and Yellow) are the theme's own colour-blind-safe set (cb_cols.h,
   tools/cbpalette.py: every pair still apart for red-blind, green-blind and blue-blind eyes, each
   still reading as its name, 3:1 on the page). In Light, which is sent as drawn, popup_colours are
   those colours; in a theme the page's Casio colours map to them (theme_map) */
#include "cb_cols.h"
static bool graph_cb;
static uint16_t cbc[5];                 /* red, green, magenta, cyan, yellow */
static uint16_t const casio_colours[POPUP_COLOURS] = { 0x0000, 0x001f, 0xf800, 0xf81f, 0x07e0, 0x07ff, 0xffe0 };
static uint16_t cb_of(uint16_t c)
{
    switch(c) {
    case 0xf800: return cbc[0];
    case 0x07e0: return cbc[1];
    case 0xf81f: return cbc[2];
    case 0x07ff: return cbc[3];
    case 0xffe0: return cbc[4];
    }
    return c;
}

/* V200SMOOTH: the notes of a smooth line's edges (theme.h). Two tables find one: by what VRAM holds, by what it is a mix of */
typedef struct { uint16_t code, c, back, out; uint8_t k; } blend_t;
enum { BLENDS = 1024, BLH = 2048 };
static struct { blend_t e[BLENDS]; int16_t code[BLH], pair[BLH]; } *bl;
static int bl_n;
#define BLC(c) (((c) * 40503u >> 5) & (BLH - 1))
static int blend_find(uint16_t code)
{
    for(int h = BLC(code); bl->code[h] >= 0; h = (h + 1) & (BLH - 1)) if(bl->e[bl->code[h]].code == code) return bl->code[h];
    return -1;
}
static bool blend_taken(uint16_t c)
{
    switch(c) {
    case 0xffff: case 0x0000: case 0x001f: case 0xf800: case 0x07e0: case 0xf81f: case 0x07ff: case 0xffe0: case 0x8410: case 0x7412:
    case TH_T_DIM: case TH_T_SEL: case TH_T_SEL_INK: case TH_T_INK: case TH_T_GRID: case TH_T_BLK: case TH_T_BLK_INK: case TH_T_DIM2: case TH_T_SHADOW: case TH_T_EDGE: return true;
    }
    return blend_find(c) >= 0;
}
static void cache_put(uint16_t c, uint16_t v);
#define TH_ON_PAGE 0
__attribute__((noinline)) static uint16_t blend_new(uint16_t c, uint16_t back, int k, int h)
{
    if(bl_n >= BLENDS) return k >= 16 ? c : back;
    uint16_t m = theme_mix32(c, back, k), code = m;
    /* (one step up or down in any of the three, then two) */
    for(int i = 1; blend_taken(code); i++) {
        if(i >= 125) return k >= 16 ? c : back;
        static int8_t const by[5] = { 0, 1, -1, 2, -2 };
        int r = (m >> 11) + by[i / 25], g = (m >> 5 & 63) + by[i % 5], b = (m & 31) + by[i / 5 % 5];
        if(r < 0 || r > 31 || g < 0 || g > 63 || b < 0 || b > 31) continue;
        code = r << 11 | g << 5 | b;
    }
    blend_t *e = &bl->e[bl_n];
    *e = (blend_t){ code, c, back, theme_mix32(theme_map(c, TH_ON_PAGE), theme_map(back, TH_ON_PAGE), k), k };
    bl->pair[h] = bl_n;
    for(h = BLC(code); bl->code[h] >= 0; ) h = (h + 1) & (BLH - 1);
    bl->code[h] = bl_n++;
    cache_put(code, e->out);
    return code;
}
uint16_t theme_blend(uint16_t c, uint16_t back, int k)
{
    if(!theme_cur) return theme_mix32(c, back, k);
    k = (k + 1) & ~1;
    if(!k || c == back) return back;
    if(k >= 32) return c;
    if(!bl) {
        if(!(bl = part_malloc(sizeof *bl))) return k >= 16 ? c : back;
        memset(bl->code, 0xff, sizeof bl->code);
        memset(bl->pair, 0xff, sizeof bl->pair);
        bl_n = 0;
    }
    int h = ((c * 31u ^ back * 40503u >> 3) + k * 67u) & (BLH - 1);
    for(; bl->pair[h] >= 0; h = (h + 1) & (BLH - 1)) {
        blend_t const *e = &bl->e[bl->pair[h]];
        if(e->c == c && e->back == back && e->k == k) return e->code;
    }
    return blend_new(c, back, k, h);
}
uint8_t theme_blend_age;
static void cache_clear(void);
void theme_blend_tidy(void)
{
    if(bl_n < BLENDS * 3 / 4) return;
    free(bl); bl = NULL; bl_n = 0;
    theme_blend_age++;
    cache_clear();
}
/* another theme or other graph colours: each mix again (what is behind one was noted before it) */
static void blend_again(void)
{
    for(int i = 0; i < bl_n; i++) {
        blend_t *e = &bl->e[i];
        e->out = theme_mix32(theme_map(e->c, TH_ON_PAGE), theme_map(e->back, TH_ON_PAGE), e->k);
    }
}

uint16_t theme_map(uint16_t c, int bar)
{
    palette_t const *p = cur_pal;
    switch(c) {
    case TH_T_DIM: case TH_T_DIM2: return p->dim;
    case TH_T_SHADOW:  return shadow_c;
    case TH_T_SEL:     return p->sel;
    case TH_T_SEL_INK: return p->sel_ink;
    case TH_T_INK: case TH_T_EDGE: return p->ink;
    case TH_T_GRID:    return mix(p->cyan, p->bg, 3);
    case TH_T_BLK:     return blk_bg;
    case TH_T_BLK_INK: return blk_ink;
    }
    /* V103THEME: on a black page every colour is put on the page's scale, dark to light
       (Casio's own were chosen for black: the tiles' kinds stay apart, their text readable) */
    if(bar == TH_ON_BLACK) return scale_lin(c, blk_bg, blk_ink);
    /* V103THEME: a grey of a lit box's blended edge (a HOME tile's rounded corner): between
       the lit colour (Casio's black) and the page (its white), as light as it is */
    if(bar == TH_ON_EDGE) {
        int v[3], s[3], b[3];
        rgb8(c, v); rgb8(p->sel, s); rgb8(p->bg, b);
        int t = lum8(v[0], v[1], v[2]);
        return pack8(div255(s[0] * (255 - t) + b[0] * t), div255(s[1] * (255 - t) + b[1] * t), div255(s[2] * (255 - t) + b[2] * t));
    }
    if(bar == TH_ON_SEL) {
        /* on a lit row: Casio's black is the row, its white the row's text. Casio's
           own blue, graph and grey colours (text, a swatch) keep theme1's mapping:
           onto the row's scale when the row is dark under light text, Casio's own
           on a light row (Casio Unlocked's red); an icon takes the icon colours */
        int s = lum8((p->sel >> 11) << 3, ((p->sel >> 5) & 63) << 2, (p->sel & 31) << 3);
        int k = lum8((p->sel_ink >> 11) << 3, ((p->sel_ink >> 5) & 63) << 2, (p->sel_ink & 31) << 3);
        switch(c) {
        case 0x001f: case 0xf800: case 0x07e0: case 0xf81f: case 0x07ff: case 0xffe0:
        case 0x8410: case 0x7412:           /* (its light-blue fill, 0x967f, is a lit icon's blue: V110POLISH) */
            if(graph_cb) c = cb_of(c);      /* V110FILES: a swatch on a lit row (Colour-blind Safe) */
            if(c == 0x8410 || c == 0x7412) return readable_gray(c, p->sel, p->sel_ink);
            return s > k ? c : scale(c, p->sel, p->sel_ink);
        }
        return recolour(c, p->sel_ink, p->sel, true);
    }
    if(bar == TH_ON_TAB) {
        if(c == 0xffff) return tab_bg;
        if(c == 0x0000) return tab_ink;
        return recolour(c, tab_bg, tab_ink, tab_bg == p->sel);
    }
    if(bar == TH_ON_TABDIM) {
        if(c == 0xffff) return p->bg;
        if(c == 0x0000) return p->ink;
        return recolour(c, p->bg, p->ink, false);
    }
    if(bar == TH_ON_BAR2) {
        if(c == 0x0000) return bar2;
        if(c == 0xffff) return bar2_ink;
        if(c == 0x8410 || c == 0x7412) return readable_gray(c, bar2, bar2_ink);
        return scale(c, bar2, bar2_ink);
    }
    if(bar) {
        if(c == 0x0000) return p->bar;
        if(c == 0xffff) return p->bar_ink;
        /* V103THEME: Casio's grey on a bar (a dimmed icon: the table's zoom-out at its least) is the
           theme's grey when that reads on the bar (4.5), as on the page */
        if(c == 0x8410 || c == 0x7412) {
            if(contrast_at_least(p->muted, p->bar, 45)) return p->muted;
            return readable_gray(c, p->bar, p->bar_ink);
        }
        return scale(c, p->bar, p->bar_ink);
    }
    switch(c) {
    case 0xffff: return p->bg;
    case 0x0000: return p->ink;
    case 0x001f: return p->accent;
    case 0xf800: return graph_cb ? cbc[0] : p->red;
    case 0x07e0: return graph_cb ? cbc[1] : p->green;
    case 0xf81f: return graph_cb ? cbc[2] : p->magenta;
    case 0x07ff: return graph_cb ? cbc[3] : p->cyan;
    case 0xffe0: return graph_cb ? cbc[4] : p->yellow;
    case 0x8410: case 0x7412: return p->muted;
    /* (V110POLISH: 0x967f is no longer p->hi: only Casio's pictures have it, dithered into their light blue
       0x969f, so Distribution's F was speckled and System's globe a dark hole) */
    }
    if(bl_n) { int i = blend_find(c); if(i >= 0) return bl->e[i].out; }
    return recolour(c, p->bg, p->ink, false);
}

uint16_t theme_untag(uint16_t c)
{
    if(behind_px(c) || c == TH_T_SHADOW || c == TH_T_SEL || c == TH_T_INK) return 0x0000;
    if(c == TH_T_SEL_INK || c == TH_T_BLK_INK || c == TH_T_EDGE) return 0xffff;
    if(c == TH_T_GRID) return 0x07ff;
    if(c == TH_T_BLK) return 0x0000;
    return c;
}

/* WCAG contrast a:b >= num/10, in integers (relative luminance from a table) */
static int lin_tab(int v8)
{
    /* (v/255)^2.2 * 10000, close enough to sRGB's curve for a 3:1 test */
    static uint16_t const t[17] = { 0, 23, 104, 254, 478, 781, 1166, 1636, 2195, 2845, 3587, 4423, 5356, 6388, 7519, 8751, 10000 };
    int i = v8 >> 4, f = v8 & 15;
    if(i >= 16) return 10000;
    return t[i] + (t[i + 1] - t[i]) * f / 16;
}
static int rlum(uint16_t c)
{
    int v[3];
    rgb8(c, v);
    return (2126 * lin_tab(v[0]) + 7152 * lin_tab(v[1]) + 722 * lin_tab(v[2])) / 10000;
}
static bool contrast_at_least(uint16_t a, uint16_t b, int num10)
{
    int x = rlum(a), y = rlum(b);
    if(x < y) { int t = x; x = y; y = t; }
    return (x + 500) * 10 >= (y + 500) * num10;
}

//--- Rows --------------------------------------------------------------------------

/* What each colour became: one cache for the page, the bars, the lit rows and
   the active tab (a miss works it out; a frame has a few dozen colours) */
#define CACHE 512
#define CACHES 8                        /* page, bar, lit row, active tab, black page, lit edge, dimmed tab, the tab bar's own */
/* V110MYTHEME: each surface as big a part as it needs (the edges' greys and the tabs have few colours) */
static uint16_t const cbase[CACHES] = { 0, 512, 1024, 1536, 1792, 2304, 2432, 2688 };
static uint16_t const cmask[CACHES] = { 511, 511, 511, 255, 511, 127, 255, 255 };
static uint32_t cache[2944];            /* (colour << 16) | mapped */
/* V103THEME2: an empty entry holds a colour whose hash is not its slot's (cache_clear), so it never
   matches (no "used" flags: 3.5 KB of static RAM for the giac build, whose RAM is all but full) */
#define CHASH(c) (((c) ^ ((c) >> 9) ^ ((c) >> 4)) & (CACHE - 1))
/* V103PERF: ... and two pixels next to each other on the page: a smooth letter has another pair at each of its edges, and the same ones all
   over the screen. Emptied with the cache, and when a colour is given another meaning (cache_put) */
#define PAIRS 256
#define PHASH(w) ((w) * 0x9e3779b1u >> 24)
static uint32_t pairs[PAIRS][2];
static uint8_t pairs_ok;                /* the surface they are on, and 1 */
static void cache_clear(void)
{
    pairs_ok = 0;
    memset(cache, 0, sizeof cache);
    for(int k = 0; k < CACHES; k++) cache[cbase[k]] = 1u << 16;     /* (CHASH(0) is 0) */
    blend_again();
}
static void cache_put(uint16_t c, uint16_t v) { pairs_ok = 0; cache[CHASH(c) & cmask[0]] = (uint32_t)c << 16 | v; }

/* THEME2: the frame as last sent (theme_present): each row's VRAM sum and what
   else its mapping depended on, so only the rows that changed are mapped again */
static uint32_t row_sum[DHEIGHT], row_ctx[DHEIGHT];
static bool row_ok[DHEIGHT];
static bool row_tag[DHEIGHT];           /* V103PERF: ... and there was some of the screen behind a popup in it */

void theme_dirty(int y0, int y1)
{
    if(y0 < 0) y0 = 0;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    for(int y = y0; y <= y1; y++) row_ok[y] = false;
}

/* V110MYTHEME: a custom theme's palette from its five colours (theme.h). What must be read is moved, no more than it
   takes, toward white or black until it can be: text 4.5:1 on what it is on (the engine's own test), shapes 3:1. So
   any five colours give screens that read; the editor says when a colour was moved (theme_moved) */
int theme_contrast(uint16_t a, uint16_t b)
{
    int x = rlum(a), y = rlum(b);
    if(x < y) { int t = x; x = y; y = t; }
    return (x + 500) * 10 / (y + 500);
}
#define FITS(c, on, need) (theme_contrast(c, on) >= (need))
static uint16_t fit(uint16_t c, uint16_t on, int need)
{
    if(FITS(c, on, need)) return c;
    int v[3];
    rgb8(c, v);
    for(int k = 1; k <= 32; k++)
        for(int d = 0; d < 2; d++) {
            int o[3];
            for(int i = 0; i < 3; i++) o[i] = v[i] + ((d ? 0 : 255) - v[i]) * k / 32;
            uint16_t n = pack8(o[0], o[1], o[2]);
            if(FITS(n, on, need)) return n;
        }
    return theme_contrast(0xffff, on) >= theme_contrast(0x0000, on) ? 0xffff : 0x0000;
}
/* V200EQFAST: the loading bar's colour on the status bar's: the theme's accent, lighter or darker until it is seen */
uint16_t theme_bar_accent(uint16_t on) { return fit(theme_cur ? cur_pal->accent : 0x001f, on, 45); }
/* text on a coloured bar: the theme's text, else its page's colour, else white or black */
static uint16_t text_on(uint16_t on, uint16_t ink, uint16_t bg)
{
    return FITS(ink, on, 46) ? ink : FITS(bg, on, 46) ? bg
        : theme_contrast(0xffff, on) >= theme_contrast(0x0000, on) ? 0xffff : 0x0000;
}
static uint16_t c888(uint32_t h) { return C8(h); }

uint32_t theme_hsv(int h, int s, int v)
{
    int o[3];
    from_hsv(h, s, v, o);
    return (uint32_t)(o[0] << 16 | o[1] << 8 | o[2]);
}
void theme_to_hsv(uint32_t c, int *h, int *s, int *v)
{
    int o[3] = { (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255) };
    to_hsv(o, h, s, v);
}

void theme_derive(int t)
{
    int k = t - TH_CUSTOM;
    theme_def_t const *d = &cu->d[k];
    palette_t *p = &cu->p[k];
    p->name = d->name;
    p->bg = c888(d->c[TC_BG]);
    p->ink = fit(c888(d->c[TC_TEXT]), p->bg, 46);
    p->bar = c888(d->c[TC_PRIMARY]);
    p->bar_ink = text_on(p->bar, p->ink, p->bg);
    cu->bar2[k] = c888(d->c[TC_SECOND]);
    cu->bar2_ink[k] = text_on(cu->bar2[k], p->ink, p->bg);
    p->sel = fit(c888(d->c[TC_ACCENT]), p->bg, 14);     /* (a lit row the page's colour would not be seen) */
    p->sel_ink = text_on(p->sel, p->ink, p->bg);
    bool dark = rlum(p->bg) < rlum(p->ink);
    /* Casio's blue and the graph colours keep their names: Dark's or Sky's own, as far as the page needs */
    palette_t const *g = &palettes[dark ? 1 : 21];
    p->accent = fit(g->accent, p->bg, 46);
    p->muted = fit(mix(p->ink, p->bg, 5), p->bg, 46);
    p->hi = cu->bar2[k];
    p->dim = dark ? 0x0000 : p->ink;
    p->bezel = 0x0000;
    p->red = fit(g->red, p->bg, 31); p->green = fit(g->green, p->bg, 31); p->magenta = fit(g->magenta, p->bg, 31);
    p->cyan = fit(g->cyan, p->bg, 31); p->yellow = fit(g->yellow, p->bg, 31);
    /* the icons: blues in the accent's hue (unless it is an orange or a grey: then blue), Casio's orange and amber */
    int v[3], h, s, x;
    rgb8(p->sel, v);
    to_hsv(v, &h, &s, &x);
    from_hsv(s < 70 || h < 75 || h > 340 ? 212 : h, 160, 245, v);
    p->ic1 = pack8(v[0], v[1], v[2]);
    p->ic2 = C8(0xF28A48); p->ic3 = C8(0xF0B840);
    p->extras = 0;
}

/* an icon's outline: its fill's colour toward the theme's text, else toward black or white: the first step that stands
   off the page and the fill and is still a colour */
static uint16_t icon_line(uint16_t fill, palette_t const *p)
{
    uint16_t const to[3] = { p->ink, 0x0000, 0xffff };
    for(int d = 0; d < 3; d++)
        for(int k = 6; k > 1; k--) {
            uint16_t c = mix(fill, to[d], k);
            int v[3], h, s, x;
            rgb8(c, v);
            to_hsv(v, &h, &s, &x);
            if(s * x >= 40 * 255 && FITS(c, p->bg, 28) && FITS(c, fill, 14)) return c;
        }
    return p->ink;
}
/* ... its icon colours: fill, line, on the lit row (icon_cols.h's order) */
static void icons_of(int k)
{
    palette_t const *p = &cu->p[k];
    uint16_t const ic[3] = { p->ic1, p->ic2, p->ic3 };
    for(int i = 0; i < 3; i++) {
        cu->ic[0][i] = fit(ic[i], p->bg, 33);
        cu->ic[1][i] = icon_line(cu->ic[0][i], p);
        cu->ic[2][i] = fit(ic[i], p->sel, 32);
    }
}

int theme_customs(void) { return cu ? cu->n : 0; }
theme_def_t *theme_def(int t)
{
    if(!cu) cu = calloc(1, sizeof *cu);
    return cu ? &cu->d[t - TH_CUSTOM] : NULL;
}
void theme_customs_set(int n)
{
    if(!cu) return;
    cu->n = n;
    for(int i = 0; i < n; i++) theme_derive(TH_CUSTOM + i);
}
static uint32_t to888(uint16_t c)
{
    int v[3];
    rgb8(c, v);
    return (uint32_t)(v[0] << 16 | v[1] << 8 | v[2]);
}
/* theme t's five colours in d (a start point) */
void theme_def_of(int t, theme_def_t *d)
{
    if(cu_slot(t) >= 0) { memmove(d->c, cu->d[t - TH_CUSTOM].c, sizeof d->c); return; }
    palette_t const *p = theme_pal(t);
    d->c[TC_BG] = to888(p->bg); d->c[TC_TEXT] = to888(p->ink); d->c[TC_PRIMARY] = d->c[TC_SECOND] = to888(p->bar);
    if(p->extras && fbx[p->extras].bar2) d->c[TC_SECOND] = fbx[p->extras].bar2;
    d->c[TC_ACCENT] = to888(p->sel);
}
/* the tab bar's colours of custom theme t (the editor's small screen) */
uint16_t theme_bar2(int t, bool ink) { return ink ? cu->bar2_ink[t - TH_CUSTOM] : cu->bar2[t - TH_CUSTOM]; }

void theme_set(int t)
{
    int was = theme_cur;
    if(t >= TH_CUSTOM && cu_slot(t) < 0 && mytheme_load) mytheme_load();     /* V110MYTHEME: the file, at the first need */
    int own = cu_slot(t);
    bgpic = NULL;           /* (fitted to the theme before: back_load() brings it back) */
    theme_cur = own >= 0 || (t >= 0 && t < theme_count) ? t : 0;
    cur_pal = theme_pal(theme_cur);
    cur_ic = icon_cols[own >= 0 ? 0 : theme_cur];
    if(own >= 0) { icons_of(own); cur_ic = (uint16_t const (*)[3])cu->ic; }
    /* V101FIX: back to Light (sent as VRAM is), no tag of the theme before is left in VRAM
       (a row a screen draws again only in part, as HOME's cells, would keep them).
       V103POWER: only when the theme before was not Light: tags are made only by
       theme_present, which Light never runs (__wrap_dupdate). At every start
       calc_load_settings set Light twice, and each pass over the 88,704 pixels was
       40 ms of the start (cgemu) */
    if(!theme_cur && was)
        for(int i = 0; i < DWIDTH * DHEIGHT; i++) gint_vram[i] = theme_untag(gint_vram[i]);
    cache_clear();
    dcache_clear();
    dim_c = cur_pal->dim;
    fb_n = fb_seln = 0;
    fb_cw = 0;
    blk_on = false;
    popn = 0;
    for(int y = 0; y < DHEIGHT; y++) lit_on[y] = false;
    fb_grad_w = 0;          /* FEMBOY: the gradient is worked out at the next frame (fb_frame) */
    { fbx_t const *e = &fbx[cur_pal->extras]; fb_heart_c = C8(e->heart); fb_cursor_c = C8(e->cursor); }
    theme_dirty(0, DHEIGHT - 1);
    palette_t const *p = cur_pal;
    /* the active tab is Casio's page-coloured one; in a dark theme the page is
       hardly apart from the bar, so the tab is lit (the lit row's colours) */
    bool dark = rlum(p->bg) < rlum(p->ink);
    tab_bg = dark ? p->sel : p->bg;
    tab_ink = dark ? p->sel_ink : p->ink;
    shadow_c = dark ? 0x0000 : p->ink;
    /* V103THEME: a black page is the darker of page and ink, its text the lighter */
    blk_bg = dark ? p->bg : p->ink;
    blk_ink = dark ? p->ink : p->bg;
    /* (its text stays white: Casio's tiles code the elements' kinds and their white text has 3.3 to
       4.8 on them in Casio's own colours, so any dimmer white loses it; the page is the theme's) */
    blk_ink = 0xffff;
    /* (half as light again: the table's darkest tiles keep Casio's 3:1 to the page) */
    { int v[3]; rgb8(blk_bg, v); blk_bg = pack8(v[0] >> 1, v[1] >> 1, v[2] >> 1); }
    /* (3/16 of the ink over black: seen, yet a dimmed grey icon on the bar still reads next to it) */
    if(p->bar == p->bg) { int v[3]; rgb8(p->ink, v); bar_rule = pack8(v[0] * 3 / 16, v[1] * 3 / 16, v[2] * 3 / 16); }
    else bar_rule = 0;
    bar2 = p->bar; bar2_ink = p->bar_ink; bar2_rule = bar_rule;
    two_bars = own >= 0 || fbx[p->extras].bar2;
    if(own < 0 && two_bars) { bar2 = C8(fbx[p->extras].bar2); bar2_ink = 0xffff; }
    if(own >= 0) {
        /* V110MYTHEME: any bar may be close to the page: the rule tells them apart; the active tab is the page's or
           the lit row's colour, whichever stands off the tab bar more */
        bar2 = cu->bar2[own]; bar2_ink = cu->bar2_ink[own];
        bar_rule = theme_contrast(p->bar, p->bg) < 13 ? mix(mix(p->bar_ink, p->bar, 3), p->bar, 4) : 0;
        bar2_rule = theme_contrast(bar2, p->bg) < 13 ? mix(mix(bar2_ink, bar2, 3), bar2, 4) : 0;
        bool lit = theme_contrast(p->sel, bar2) > theme_contrast(p->bg, bar2);
        tab_bg = lit ? p->sel : p->bg;
        tab_ink = lit ? p->sel_ink : p->ink;
    }
    theme_graph_colours();
}

bool theme_graph_cb(void) { return os_extras && set_v[SI_GRAPHCOL] == 1; }

void theme_graph_colours(void)
{
    bool cb = os_extras && set_v[SI_GRAPHCOL] == 1;
    int t = theme_cur < (int)(sizeof cb_cols / sizeof *cb_cols) ? theme_cur : 0;
    /* V110MYTHEME: a custom theme: the built-in set that stands off its page best */
    if(theme_cur >= TH_CUSTOM) {
        int best = -1;
        for(int k = 1; k < (int)(sizeof cb_cols / sizeof *cb_cols); k++) {
            int worst = 999;
            for(int i = 0; i < 5; i++) { int c = theme_contrast(cb_cols[k][i], cur_pal->bg); if(c < worst) worst = c; }
            if(worst > best) { best = worst; t = k; }
        }
    }
    bool was = graph_cb;
    uint16_t before = popup_colours[2];
    for(int i = 0; i < 5; i++) cbc[i] = cb_cols[t][i];
    for(int i = 0; i < POPUP_COLOURS; i++) popup_colours[i] = casio_colours[i];
    if(cb && !theme_cur) {
        popup_colours[2] = cbc[0]; popup_colours[3] = cbc[2]; popup_colours[4] = cbc[1];
        popup_colours[5] = cbc[3]; popup_colours[6] = cbc[4];
    }
    graph_cb = cb && theme_cur;
    if(graph_cb != was || popup_colours[2] != before) {
        cache_clear();
        dcache_clear();
        theme_dirty(0, DHEIGHT - 1);
    }
}

bool theme_dark(int t)
{
    palette_t const *p = theme_pal(t);
    return rlum(p->bg) < rlum(p->ink);
}

static inline __attribute__((always_inline)) uint16_t lookup(uint16_t c, int bar)
{
    int h = cbase[bar] + (CHASH(c) & cmask[bar]);
    uint32_t e = cache[h];
    if((e >> 16) == c) return (uint16_t)e;
    uint16_t v = theme_map(c, bar);
    cache[h] = ((uint32_t)c << 16) | v;
    return v;
}

/* the frame's rows (VRAM coordinates) drawn as bars this frame */
static int bar0_y1 = -1, bar1_y0 = 1 << 20, bar1_y1 = -1;
/* THEME2: the active tab of the tab bar (its white top row's columns), -1 none,
   and each tab bar row's part of it */
static int tab_x0 = -1, tab_x1 = -1;
static int16_t tab_l[TAB_ROWS], tab_r[TAB_ROWS];
static bool dimmed;                     /* V103THEME: a popup is up (the frame's bottom row has its dots) */

bool theme_tab_at(int x, int y)
{
    if(tab_x0 < 0 || y < bar1_y0 || y > bar1_y1 || y - bar1_y0 >= TAB_ROWS) return false;
    return x >= tab_l[y - bar1_y0] && x <= tab_r[y - bar1_y0];
}

static bool mostly_black(int y0, int y1)
{
    int black = 0, all = 0;
    for(int y = y0; y <= y1; y += 2) {
        uint16_t const *row = gint_vram + DWIDTH * y + FR_X;
        for(int x = 0; x < FR_W; x += 4, all++)
            black += row[x] == 0x0000 || behind_px(row[x]);
    }
    return 2 * black >= all;
}

#define GLASS_H 23
#define GLASS_SOLID 0x0001          /* in glass_under: nothing shows through here */
static uint16_t *glass_under;       /* what the bar is drawn over, its rows whole (heap, once) */
static bool glass_on;
static int glass_k;                 /* a theme's share of the page in the bar, in eighths */

/* V110POLISH: the screen has the status bar */
bool theme_status_bar(void) { return glass_on || mostly_black(FR_Y, FR_Y + 22); }

bool theme_glass_take(void)
{
    if(!glass_under) glass_under = malloc(DWIDTH * GLASS_H * sizeof *glass_under);
    if(glass_under) memcpy(glass_under, gint_vram + DWIDTH * FR_Y, DWIDTH * GLASS_H * sizeof *glass_under);
    return glass_under != NULL;
}

/* Light: 3/8 of the page comes through Casio's black (white text on it: 6:1) */
void theme_glass_lay(void)
{
    if(!glass_under) return;
    glass_on = true;
    if(theme_cur) return;
    for(int y = 0; y < GLASS_H; y++) {
        uint16_t *p = gint_vram + DWIDTH * (FR_Y + y) + FR_X;
        uint16_t const *u = glass_under + DWIDTH * y + FR_X;
        for(int x = 0; x < FR_W; x++) if(p[x] == 0x0000) p[x] = mix(u[x], 0x0000, 3);
    }
}

void theme_glass_opaque(int x, int y, int w, int h)
{
    if(!glass_on || !theme_cur) return;
    for(int r = y; r < y + h && r < GLASS_H; r++)
        for(int c = 0; c < w; c++) glass_under[DWIDTH * r + FR_X + x + c] = GLASS_SOLID;
}

void theme_glass_drop(void) { glass_on = false; }

static bool glass_row(int y) { return glass_on && y >= FR_Y && y < FR_Y + GLASS_H && y <= bar0_y1; }

static bool in_pop(int x, int y);
/* V110FIXES: the same while a popup is up: by the pixels drawn since the screen was dimmed, outside the panel (a bar
   drawn over the dimmed screen). V200DIM: what is behind is no longer looked at: it is kept as it was shown */
static bool dim_black(int y0, int y1)
{
    int black = 0, all = 0;
    for(int y = y0; y <= y1; y += 2)
        for(int x = FR_X; x < FR_X + FR_W; x += 4) {
            uint16_t c = gint_vram[DWIDTH * y + x];
            if(behind_px(c) || in_pop(x, y)) continue;
            all++;
            black += c == 0x0000;
        }
    return all && 3 * black >= all;
}

static int16_t selr[SEL_MAX][4];
static int seln;
/* THEME2: preview areas (the Theme picker's cards): drawn in their own colours, never mapped */
static int16_t rawr[RAW_MAX][4];
static int rawn;

void theme_sel_pill(int x0, int y0, int x1, int y1)
{
    if(!theme_cur || seln >= SEL_MAX) return;
    selr[seln][0] = x0 < 0 ? 0 : x0;
    selr[seln][1] = y0 < 0 ? 0 : y0;
    selr[seln][2] = x1 > DWIDTH - 1 ? DWIDTH - 1 : x1;
    selr[seln][3] = y1 > DHEIGHT - 1 ? DHEIGHT - 1 : y1;
    seln++;
}

void theme_sel_rect(int x0, int y0, int x1, int y1)
{
    anim_lit(x0, y0, x1, y1);
    theme_sel_pill(x0, y0, x1, y1);
}

void theme_raw_rect(int x0, int y0, int x1, int y1)
{
    if(rawn >= RAW_MAX) return;
    rawr[rawn][0] = x0 < 0 ? 0 : x0;
    rawr[rawn][1] = y0 < 0 ? 0 : y0;
    rawr[rawn][2] = x1 > DWIDTH - 1 ? DWIDTH - 1 : x1;
    rawr[rawn][3] = y1 > DHEIGHT - 1 ? DHEIGHT - 1 : y1;
    rawn++;
}


/* V200DIM: the popups' shadows. Casio's panel has a black outline 2 px thick with round corners, and a black shadow: the
   same shape 2 px further right and down. In its picture the two are one black, so a dark theme, whose ink is light, had
   a thick light frame on two sides. The outline is the shape the top left corner has, on all four; what is black outside
   it is the shadow, and gets a tag of its own when the frame is next looked at (frame_bars) */
#define SHR_MAX 4
static int16_t shr[SHR_MAX][4];
static int shn;
static void panel_row(int w, int h, int y, int *l, int *r, int *sl, int *sr);
void theme_shadow_rect(int x0, int y0, int x1, int y1)
{
    /* the round corners: in the pictures a black pixel where Casio has a dot is left to the dots (and a few are missing where a
       panel is cut to another height: white specks in the shadow), so here they are drawn. With the + off as the pictures are */
    for(int k = 0, w = x1 - x0 + 1, h = y1 - y0 + 1; os_extras && k < 18; k++) {
        int y = k < 9 ? k : h - 18 + k, l, r, sl, sr;
        if(y0 + y < 0 || y0 + y >= DHEIGHT || x0 < 0 || x1 >= DWIDTH) continue;
        uint16_t *row = gint_vram + DWIDTH * (y0 + y) + x0;
        panel_row(w, h, y, &l, &r, &sl, &sr);
        if(l < w) row[l] = row[r] = 0x0000;
        for(int x = sl; x < l && x < 9; x++) row[x] = 0x0000;
        for(int x = l < w ? r + 1 : w - 9; x <= sr; x++) row[x] = 0x0000;
    }
    if(!theme_cur || shn >= SHR_MAX) return;
    shr[shn][0] = x0; shr[shn][1] = y0; shr[shn][2] = x1; shr[shn][3] = y1;
    shn++;
}
/* row y of a panel w x h: the outline and what is in it is l to r (none: r < l), the shadow what is black past that, from sl to sr */
static void panel_row(int w, int h, int y, int *l, int *r, int *sl, int *sr)
{
    static uint8_t const in[7] = { 6, 4, 3, 2, 1, 1, 0 };
    static uint8_t const top[8] = { 0, 6, 5, 4, 3, 3, 2, 1 }, bot[7] = { 7, 5, 4, 3, 2, 1, 1 };
    int b = h - 1 - y, e = y < b - 2 ? y : b - 2, c = e >= 0 && e < 7 ? in[e] : 0;
    *l = e < 0 ? w : c;
    *r = e < 0 ? w - 1 : w - 3 - c;
    *sl = b < 3 ? 7 - b : w;
    *sr = y ? w - 1 - (b < 7 ? bot[b] : y < 8 ? top[y] : 0) : -1;
}
bool theme_panel_at(int x, int y, int w, int h)
{
    int l, r, sl, sr;
    if(x < 0 || y < 0 || x >= w || y >= h) return false;
    panel_row(w, h, y, &l, &r, &sl, &sr);
    return x >= l ? x <= r || x <= sr : x >= sl && x <= sr;
}
static void shadows(void)
{
    for(int i = 0; i < shn; i++) {
        int x0 = shr[i][0], y0 = shr[i][1], w = shr[i][2] - x0 + 1, h = shr[i][3] - y0 + 1;
        for(int y = y0 < 0 ? -y0 : 0; y < h && y0 + y < DHEIGHT; y++) {
            uint16_t *row = gint_vram + DWIDTH * (y0 + y) + x0;
            int l, r, sl, sr, end = w < DWIDTH - x0 ? w : DWIDTH - x0;
            panel_row(w, h, y, &l, &r, &sl, &sr);
            for(int x = sl; x < l; x++) if(x < end && row[x] == 0x0000) row[x] = TH_T_SHADOW;
            /* (Casio's Constants and Store boxes have one pixel less on the right: the outline is two there too) */
            if(l < w && r + 1 < end && (row[r] == 0x0000 || row[r + 1] == 0x0000))
                for(int x = r - 1; x <= r; x++) if(row[x] == 0xffff) row[x] = TH_T_EDGE;
            for(int x = l < w ? r + 1 : w; x < end; x++) if(row[x] == 0x0000) row[x] = TH_T_SHADOW;
        }
    }
    shn = 0;
}

void theme_popup_rect(int x0, int y0, int x1, int y1)
{
    anim_panel(x0, y0, x1, y1);         /* V110MYTHEME */
    theme_shadow_rect(x0, y0, x1, y1);
    if(!theme_cur) return;
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    for(int i = 0; i < popn; i++)
        if(popr[i][0] == x0 && popr[i][1] == y0 && popr[i][2] == x1 && popr[i][3] == y1) return;
    if(popn >= POP_MAX) return;
    popr[popn][0] = x0; popr[popn][1] = y0; popr[popn][2] = x1; popr[popn][3] = y1; popr[popn][4] = 0;
    popn++;
}

/* POLISH: the last panel's right 2 columns and bottom 2 rows are Casio's black shadow: the page's ink on a
   light page; on a dark one a shadow, not a second, thicker light border (theme_row) */
void theme_popup_shadow(void) { if(theme_cur && popn) popr[popn - 1][4] = 1; }

static bool in_pop(int x, int y)
{
    for(int i = 0; i < popn; i++)
        if(x >= popr[i][0] && x <= popr[i][2] && y >= popr[i][1] && y <= popr[i][3]) return true;
    return false;
}


static inline bool in_spans(int (*ps)[2], int np, int j)
{
    for(int k = 0; k < np; k++) if(j >= ps[k][0] && j <= ps[k][1]) return true;
    return false;
}

/* (V103THEME2: theme_blue_sel's bar, till the screen is cleared: under a popup it is Casio's blue again) */
static int16_t bluer[4] = { -1, -1, -1, -1 };

void theme_blue_untag(void)
{
    for(int y = bluer[1]; y >= 0 && y <= bluer[3]; y++) {
        uint16_t *r = gint_vram + DWIDTH * y;
        for(int x = bluer[0]; x <= bluer[2]; x++) {
            if(r[x] == TH_T_SEL) r[x] = 0x001f;
            else if(r[x] == TH_T_SEL_INK) r[x] = 0xffff;
        }
    }
}

/* V103THEME2: a lit row Casio draws in its blue (Statistics' and the Spreadsheet's selected title bar,
   white text on 0x001f): its blue and white become the theme's lit row and its text at once (in VRAM),
   as a black lit row's do; a dark theme's light accent made it a glaring bar with dark text */
void theme_blue_sel(int x0, int y0, int x1, int y1)
{
    if(!theme_cur) return;
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    for(int y = y0; y <= y1; y++) {
        uint16_t *r = gint_vram + DWIDTH * y;
        for(int x = x0; x <= x1; x++) {
            if(r[x] == 0x001f) r[x] = TH_T_SEL;
            else if(r[x] == 0xffff) r[x] = TH_T_SEL_INK;
        }
        lit_on[y] = true;
    }
    bluer[0] = (int16_t)x0; bluer[1] = (int16_t)y0; bluer[2] = (int16_t)x1; bluer[3] = (int16_t)y1;
}

void theme_black_drop(void)
{
    blk_on = false;
    bluer[1] = -1;                      /* (V103THEME2: called by os_clear alone: a new screen) */
}

bool theme_popup_at(int x, int y)
{
    return in_pop(x, y);
}

static uint16_t const *row_p1(int y);
static inline __attribute__((always_inline)) uint16_t blk_px(uint16_t c) { return c == 0x0000 ? TH_T_BLK : c == 0xffff ? TH_T_BLK_INK : c; }
__attribute__((optimize("O2"), noinline))
static void blk_row(uint16_t *r, uint16_t const *s, int x, int e)
{
    typedef uint32_t __attribute__((may_alias)) two_t;
    if(x & 1 && x < e) { r[x] = blk_px(s[x]); x++; }
    two_t const *q = (two_t const *)(s + x), *end = (two_t const *)(s + (e & ~1));
    two_t *d = (two_t *)(r + x);
    uint32_t last = 0x12341234, val = last;     /* V103PERF: a pair at a time, most like the one before */
    bool same = true;
    while(q < end) {
        uint32_t w = *q++;
        if(w != last) { last = w; val = (uint32_t)blk_px(w >> 16) << 16 | blk_px(w & 0xffff); same = val == w; }
        if(!same) *d = val;
        d++;
    }
    if(e & 1 && x < e) r[e - 1] = blk_px(s[e - 1]);
}
void theme_black_page(int x0, int y0, int x1, int y1)
{
    if(!theme_cur) return;
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    blkr[0] = x0; blkr[1] = y0; blkr[2] = x1; blkr[3] = y1;
    blk_on = true;
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;     /* (what is drawn is in memory before it is read through the cache) */
#endif
    for(int y = y0; y <= y1; y++) blk_row(gint_vram + DWIDTH * y, row_p1(y), x0, x1 + 1);
}

/* V110GEOM: this frame's last rows are no tab bar, however black (Geometry's measurement box: its tab
   runs from the drawing into them, and its black part is a black page); forgotten with the lit rows */
static bool no_tabs;
void theme_no_tabbar(void) { if(theme_cur) no_tabs = true; }
static bool canvas;             /* V101GEOM3 */
void theme_canvas(void) { if(theme_cur) canvas = true; }

bool theme_raw_at(int x, int y)
{
    for(int i = 0; i < rawn; i++)
        if(x >= rawr[i][0] && x <= rawr[i][2] && y >= rawr[i][1] && y <= rawr[i][3]) return true;
    return false;
}

void theme_sel_drop(void)
{
    seln = 0;
    rawn = 0;
    popn = 0;
    shn = 0;
    no_tabs = false;
    canvas = false;
    for(int y = 0; y < DHEIGHT; y++) lit_on[y] = false;
}

/* THEME2: a lit row or cell no screen told us about (theme_sel_rect): Casio draws
   every highlight as a black box (white text on it), so a black box on the page
   at least 48 columns wide and 12 rows tall is one; it is tagged as the lit rows
   are, and takes the selection colours (theme1 left these as ink bars: Num Ineq's
   degree, Solver's Eq:, Distribution's rows, list cells...). A row is looked at
   only if two of its pixels 24 columns apart are black (cheap: most rows have
   none), the box grows down while its two edge columns stay black and at least
   half of it is */
typedef uint32_t __attribute__((may_alias)) u32a;
#define SEL2 ((uint32_t)TH_T_SEL << 16 | TH_T_SEL)
static inline bool dark_px(uint16_t c) { return c == 0x0000 || c == TH_T_SEL; }
static inline bool sel_dark(uint16_t c) { return c == TH_T_SEL; }
/* row y's [x0, x1] is a lit box's: half of it dark and both its ends (half is set), or (V110POLISH) a quarter of it
   and three columns at each end: a button's row through a wide word, "Display Table", ended the box half way down */
__attribute__((optimize("O2")))
static bool box_row(int y, int x0, int x1, bool *half)
{
    uint16_t const *r = gint_vram + DWIDTH * y;
    if(!dark_px(r[x0]) || !dark_px(r[x1])) return false;
    int d = 0, x = x0;
    if((uintptr_t)(r + x) & 3) d += dark_px(r[x++]);
    for(; x < x1; x += 2) {
        uint32_t w = *(u32a const *)(r + x);
        d += w == 0 || w == SEL2 ? 2 : dark_px(r[x]) + dark_px(r[x + 1]);
    }
    if(x == x1) d += dark_px(r[x]);
    *half = 2 * d >= x1 - x0 + 1;
    if(*half) return true;
    for(int k = 1; k < 3; k++) if(!dark_px(r[x0 + k]) || !dark_px(r[x1 - k])) return false;
    return 4 * d >= x1 - x0 + 1;
}
/* black and white of row y's [x0, x1] tagged as a lit box's */
static inline __attribute__((always_inline)) bool tag_px(uint16_t *p)
{
    if(*p != 0x0000 && *p != 0xffff) return false;
    *p = *p ? TH_T_SEL_INK : TH_T_SEL;
    return true;
}
__attribute__((optimize("O2")))
static bool tag_run(int y, int x0, int x1)
{
    uint16_t *r = gint_vram + DWIDTH * y;
    bool any = false;
    int x = x0;
    if(x <= x1 && ((uintptr_t)(r + x) & 3)) any |= tag_px(r + x++);
    while(x < x1) {             /* (V200HOLD: two pixels at once: most of a lit row is black, or tagged already) */
        uint32_t w = *(u32a const *)(r + x);
        if(w == 0) { *(u32a *)(r + x) = SEL2; any = true; x += 2; }
        else if(w == SEL2) x += 2;
        else { any |= tag_px(r + x) | tag_px(r + x + 1); x += 2; }
    }
    if(x == x1) any |= tag_px(r + x);
    lit_on[y] = true;
    return any;
}
/* V110POLISH: a lit box's whole shape. The box a screen names (theme_sel_rect) or find_lit finds is a rectangle; what
   Casio draws has rounded ends, or is a column or two wider: that black stayed the ink, a light line or corner
   dots round the lit row in a dark theme (Exit CG100+'s OK, Draw Graph, Execute). Each of its rows is followed
   out sideways while it is black (up to GROW columns, and only where the black ends there), then the rows above and
   below that are its rounded top and bottom: black from end to end, inside the box's columns and those. */
#define GROW 12
static void lit_grow(int x0, int y0, int x1, int y1, uint8_t *tagged)
{
    int fx0 = FR_X, fx1 = FR_X + FR_W - 1;
    if(x1 - x0 < 8) return;
    for(int y = y0; y <= y1; y++) {
        uint16_t const *r = gint_vram + DWIDTH * y;
        int a = x0, b = x1;
        if(sel_dark(r[x0])) while(a > fx0 && x0 - a <= GROW && r[a - 1] == 0x0000) a--;
        if(sel_dark(r[x1])) while(b < fx1 && b - x1 <= GROW && r[b + 1] == 0x0000) b++;
        bool any = false;
        if(a < x0 && x0 - a <= GROW) any |= tag_run(y, a, x0 - 1);
        if(b > x1 && b - x1 <= GROW) any |= tag_run(y, x1 + 1, b);
        if(any && tagged) tagged[y] = 1;
    }
    for(int dir = -1; dir <= 1; dir += 2) {
        /* (a box named with an empty row at its end: what comes after is another button's outline, not its edge) */
        uint16_t const *e0 = gint_vram + DWIDTH * (dir < 0 ? y0 : y1);
        bool lit = false;
        for(int x = x0; x <= x1 && !lit; x++) lit = sel_dark(e0[x]);
        if(!lit) continue;
        for(int k = 1, y = (dir < 0 ? y0 : y1) + dir; k <= 5 && y >= FR_Y && y < FR_Y + FR_H; k++, y += dir) {
            if(theme_bar_row(y) && !in_pop(x0, y)) break;
            uint16_t const *r = gint_vram + DWIDTH * y;
            int l = x0 - GROW < fx0 ? fx0 : x0 - GROW, e = x1 + GROW > fx1 ? fx1 : x1 + GROW;
            int m = (x0 + x1) >> 1;
            if(r[m] != 0x0000) break;
            int a = m, b = m;
            while(a > l && r[a - 1] == 0x0000) a--;
            while(b < e && r[b + 1] == 0x0000) b++;
            /* (a longer line, a table's rule or a bar, is not its edge) */
            if((a > fx0 && r[a - 1] == 0x0000) || (b < fx1 && r[b + 1] == 0x0000) || 2 * (b - a + 1) < x1 - x0 + 1) break;
            if(tag_run(y, a, b) && tagged) tagged[y] = 1;
        }
    }
}
/* V200G3D: a row that is a picture in the theme's own colours from side to side has no lit box to look for: on a black page the
   whole of 3D Graph's plot was taken for one in every picture, tagged and untagged again (a quarter of a second) */
static bool raw_row(int y)
{
    if(dimmed || popn) return false;
    for(int i = 0; i < rawn; i++) if(y >= rawr[i][1] && y <= rawr[i][3] && rawr[i][0] <= FR_X && rawr[i][2] >= FR_X + FR_W - 1) return true;
    return false;
}
/* (only rows with dirty[y] set are looked at, NULL: all; a box found from one is
   followed up and down past them, so a box whose text alone changed is whole;
   tagged[y] is set for the rows tagged) */
static void find_lit(uint8_t const *dirty, uint8_t *tagged)
{
    int y0 = bar0_y1 >= 0 ? bar0_y1 + 1 : FR_Y, y1 = (bar1_y1 >= 0 ? bar1_y0 : FR_Y + FR_H) - 1;
    for(int y = y0; y <= y1; ) {
        if(dirty && !dirty[y]) { y++; continue; }
        if(raw_row(y)) { y++; continue; }
        uint16_t const *row = gint_vram + DWIDTH * y;
        bool cand = false;
        for(int x = FR_X + 4; x + 24 < FR_X + FR_W && !cand; x += 24)
            /* (V200KINBIG: and the pixels between them: a box is one run of 48 or more, so nothing is missed, and a row
               of words or of small pictures isn't read whole) */
            cand = dark_px(row[x]) && dark_px(row[x + 24]) && dark_px(row[x + 12]) && dark_px(row[x + 6]) && dark_px(row[x + 18]);
        if(!cand) { y++; continue; }
        int bx0 = -1, bx1 = -1;
        for(int x = FR_X; x < FR_X + FR_W; ) {
            if(!dark_px(row[x])) { x++; continue; }
            int e = x;
            while(e < FR_X + FR_W && dark_px(row[e])) e++;
            if(e - x > bx1 - bx0 + 1) { bx0 = x; bx1 = e - 1; }
            x = e;
        }
        if(bx1 - bx0 + 1 < 48 || (canvas && !(in_pop(bx0, y) && in_pop(bx1, y)))) { y++; continue; }
        int top = y, h = 1, halves = 1;
        bool half;
        while(dirty && top > y0 && y - top < 52 && box_row(top - 1, bx0, bx1, &half)) { top--; halves += half; }
        h += y - top;
        while(top + h <= y1 && h < 52 && box_row(top + h, bx0, bx1, &half)) { h++; halves += half; }
        if(h < 12 || 2 * halves < h) { y++; continue; }
        for(int yy = top; yy < top + h; yy++) if(tag_run(yy, bx0, bx1) && tagged) tagged[yy] = 1;
        lit_grow(bx0, top, bx1, top + h - 1, tagged);
        y = top + h;
    }
}

/* LOCK: what is known of the screen's rows (theme.h) */
static int *const mark_v[8] = { &bar0_y1, &bar1_y0, &bar1_y1, &tab_x0, &tab_x1, &seln, &rawn, &popn };
static bool *const mark_b[4] = { &dimmed, &blk_on, &no_tabs, &canvas };
void theme_marks(theme_marks_t *m, bool put)
{
    struct { void *here, *kept; unsigned n; } const part[] = {
        { selr, m->sel, sizeof selr }, { rawr, m->raw, sizeof rawr }, { popr, m->pop, sizeof popr },
        { tab_l, m->tab[0], sizeof tab_l }, { tab_r, m->tab[1], sizeof tab_r }, { blkr, m->blk, sizeof blkr },
        { lit_on, m->lit, sizeof lit_on } };
    for(unsigned i = 0; i < sizeof part / sizeof *part; i++) {
        if(put) memcpy(part[i].here, part[i].kept, part[i].n);
        else memcpy(part[i].kept, part[i].here, part[i].n);
    }
    for(int i = 0; i < 8; i++) { if(put) *mark_v[i] = m->v[i]; else m->v[i] = *mark_v[i]; }
    for(int i = 0; i < 4; i++) { if(put) *mark_b[i] = m->b[i]; else m->b[i] = *mark_b[i]; }
}

static void frame_bars(int *nsel);
void theme_frame(void)
{
    int nsel;
    frame_bars(&nsel);
    find_lit(NULL, NULL);
    if(fb_on()) fb_frame(nsel);
}

/* theme_frame without the lit boxes no screen told about, nor Femboy's extras */
static void frame_bars(int *nselp)
{
    if(shn) shadows();
    for(int i = 0; i < seln; i++)
        for(int y = selr[i][1]; y <= selr[i][3]; y++) {
            /* V110POLISH: from its first black pixel to its last: a named box a little wider than the drawn one
               takes none of the page (its white was the lit row's text colour: a light corner dot) */
            uint16_t const *row = gint_vram + DWIDTH * y;
            int a = selr[i][0], b = selr[i][2];
            while(a <= b && !dark_px(row[a])) a++;
            while(b > a && !dark_px(row[b])) b--;
            if(a <= b) tag_run(y, a, b);
        }
    int nsel = seln;
    seln = 0;
    /* every OS screen has the status bar (rows 0-22, black); a tab bar is the
       last 23 rows (os_tabs, at_bottom(193)). Either counts when at least half
       its pixels are black, so a screen without one keeps its page colours */
    bar0_y1 = mostly_black(FR_Y, FR_Y + 22) ? FR_Y + 22 : -1;
    /* the see-through bar: as much of the page as leaves the bar's text 4.5:1 on it, up to 3/8. A theme with no
       room for that (Femboy's white on rose) gets one eighth while the text keeps 3:1 */
    if(glass_on && cur_pal) {
        for(glass_k = 3; glass_k && !contrast_at_least(cur_pal->bar_ink, mix(cur_pal->bg, cur_pal->bar, glass_k), 45); glass_k--) {}
        if(!glass_k && contrast_at_least(cur_pal->bar_ink, mix(cur_pal->bg, cur_pal->bar, 1), 30)) glass_k = 1;
    }
    int t0 = FR_Y + at_bottom(193), t1 = FR_Y + FR_H - 1;
    /* V103THEME: a popup is up when the bottom row is dimmed (popup_dim's dots); else no
       popup's panel is left to keep (one closed under a redraw without os_clear) */
    {
        /* (every 8th pair of columns: the dots are every other pixel across the row) */
        uint16_t const *b = gint_vram + DWIDTH * t1;
        int d = 0;
        for(int x = FR_X; x + 1 < FR_X + FR_W; x += 8) d += behind_px(b[x]);
        dimmed = 16 * d >= FR_W / 2;
        /* (V110POLISH: a tall popup covers most of that row, Distribution's Tail: the dots down the frame's left edge,
           which no popup reaches. Its panel was forgotten and the bar beside it shown as the page's ink) */
        if(!dimmed && popn) {
            int k = 0;
            while(k < 12 && behind_px(gint_vram[DWIDTH * (t1 - k) + FR_X])) k++;
            dimmed = k == 12;
        }
        if(!dimmed) popn = 0;
    }
    if(!no_tabs && (dimmed ? dim_black(t0, t1) : mostly_black(t0, t1))) {
        bar1_y0 = t0; bar1_y1 = t1;
        /* THEME2: the active tab is the white one; its top rows are white all across.
           V103THEME: never a popup's panel over the bar */
        tab_x0 = tab_x1 = -1;
        int sy = t0 + 2, best = 0;
        /* (a popup over the tab bar's top: a row under the tab's name, whose letters would cut the tab up) */
        for(int k = 0; k < popn; k++)
            if(popr[k][1] <= sy && popr[k][3] >= sy && popr[k][3] < t1 - 2) sy = t1 - 2;
        uint16_t const *row = gint_vram + DWIDTH * sy;
#define TAB_WHITE(x) (row[x] == 0xffff && !(popn && in_pop(x, sy)))
        for(int x = FR_X; x < FR_X + FR_W; ) {
            int e = x;
            if(!dimmed) {       /* (as before: no popup, nothing else to look at) */
                if(row[x] != 0xffff) { x++; continue; }
                while(e < FR_X + FR_W && row[e] == 0xffff) e++;
            }
            else {
                if(!TAB_WHITE(x)) { x++; continue; }
                while(e < FR_X + FR_W && TAB_WHITE(e)) e++;
            }
            if(e - x > best) { best = e - x; tab_x0 = x; tab_x1 = e - 1; }
            x = e;
        }
#undef TAB_WHITE
        if(best < 40) tab_x0 = tab_x1 = -1;
        /* each row's part of it: between its first and last white columns about
           the tab's top (the slanted edge is a few columns wider) */
        for(int y = t0; y <= t1; y++) {
            int k = y - t0, l = tab_x0 - 6, r = tab_x1 + 14;
            tab_l[k] = tab_r[k] = -1;
            if(tab_x0 < 0) continue;
            if(l < FR_X) l = FR_X;
            if(r > FR_X + FR_W - 1) r = FR_X + FR_W - 1;
            uint16_t const *q = gint_vram + DWIDTH * y;
            /* V110G3D: past the tab only what is white without a break (the bar's last arrow stands next to a lit last tab) */
            if(!popn) { for(int x = l; x <= r; x++) if(q[x] == 0xffff) { if(tab_l[k] < 0) tab_l[k] = x; tab_r[k] = x; } else if(x > tab_x1) break; }
            else for(int x = l; x <= r; x++) if(q[x] == 0xffff && !in_pop(x, y)) { if(tab_l[k] < 0) tab_l[k] = x; tab_r[k] = x; } else if(!dimmed && x > tab_x1) break;
        }
        /* V110FIXES (Sayer, 21 Dec: "a white line under the Vector tab"): Casio's bar ends one row early, its
           last row the page's white from the active tab on. In a theme that row is the bar's too, outside the tab */
        int k = t1 - t0;
        if(theme_cur && tab_x0 >= 0 && tab_l[k - 1] >= 0) {
            uint16_t *q = gint_vram + DWIDTH * t1;
            for(int x = FR_X; x < FR_X + FR_W; x++)
                if((x < tab_l[k - 1] || x > tab_r[k - 1]) && q[x] == 0xffff && !(popn && in_pop(x, t1))) q[x] = 0x0000;
            if(tab_l[k] < tab_l[k - 1]) tab_l[k] = tab_l[k - 1];     /* (its rounded corner starts further in) */
            if(tab_r[k] > tab_r[k - 1]) tab_r[k] = tab_r[k - 1];    /* (V110AUDIT: and ends sooner) */
        }
    }
    else { bar1_y0 = 1 << 20; bar1_y1 = -1; tab_x0 = tab_x1 = -1; }
    for(int i = 0; i < nsel; i++) lit_grow(selr[i][0], selr[i][1], selr[i][2], selr[i][3], NULL);
    *nselp = nsel;
}

/* V200DIM: the screen behind a popup. Casio lays a checkerboard of black dots over it (popup_dim). In a theme the screen is
   kept as the panel showed it, darkened once, in a buffer of its own (behind: panel colours), and every pixel of it in VRAM is
   the tag TH_T_DIM: theme_row copies those, and maps the popup that is drawn over them. So nothing has to tell the panel's
   edge from what is behind it, and a menu opened over a screen that is on the panel already maps no row again.
   A popup over a popup: what is behind both is TH_T_DIM2, darkened once more on its way; the first popup is TH_T_DIM. Both are in
   VRAM alone: a screen kept and put back (the clipboard's, the battery's warning) is dimmed as it was.
   No room for it (177,408 B, from the loader's free RAM at the first popup in a theme): Casio's dots, in the theme's colour. */
static uint16_t *behind;
static uint16_t *last_fb;               /* theme_present's frame: the rows that are row_ok in it are what is shown */
static bool get_behind(void)
{
    static bool tried;
#ifndef M2_HOST
    /* V210PARTERR: it was given back, or there was no room: again over HOME, elsewhere only when that closes nothing */
    mem_area_t a;
    if(tried && !behind && !anim_at_home() && !(mem_big(&a) && a.largest >= DWIDTH * DHEIGHT * 2)) return false;
    if(behind) return true;
#endif
    if(tried && behind) return true;
    bool const again = tried;
    (void)again;
    tried = true;
#ifdef M2_HOST
    static uint16_t buf[DWIDTH * DHEIGHT];
    behind = buf;
#else
    if(kmalloc_get_arena("_ld1")) behind = kmalloc(DWIDTH * DHEIGHT * 2, "_ld1");
    if(!behind) behind = kmalloc(DWIDTH * DHEIGHT * 2, NULL);
#endif
    if(behind) memset(behind, 0, DWIDTH * DHEIGHT * 2);
#ifndef M2_HOST
    if(behind && again) theme_dirty(0, DHEIGHT - 1);        /* (what rows are shown as was said of the old one) */
#endif
    return behind;
}
/* V210PARTERR (parts.c, shut_one): memory is short: given back when no pixel in VRAM is one of it */
int theme_held(void)
{
#ifndef M2_HOST
    if(!behind || popn) return 0;
    for(int i = 0; i < DWIDTH * DHEIGHT; i++) if(behind_px(gint_vram[i])) return 0;
    return DWIDTH * DHEIGHT * 2;
#else
    return 0;
#endif
}
bool theme_give(void)
{
    if(!theme_held()) return false;
#ifndef M2_HOST             /* (never here on a PC, which has no kfree) */
    kfree(behind);
#endif
    behind = NULL;
    return true;
}
#ifdef M2_HOST
/* (the simulator's checks: the frame in Casio's colours, with its dots) */
static uint16_t casio_px[DWIDTH * DHEIGHT];
uint16_t theme_untag_at(int i)
{
    if(!popn && theme_raw_at(i % DWIDTH, i / DWIDTH)) return gint_vram[i];      /* (a photo: its colours are no tags) */
    return behind_px(gint_vram[i]) ? casio_px[i] : theme_untag(gint_vram[i]);
}
#endif

/* How the screen behind a popup is darkened (System > Display Settings > Behind Menus) */
int theme_behind_style(void)
{
    int s = os_extras ? set_v[SI_BEHIND] : BM_AUTO;
    return s != BM_AUTO && s < BM_STYLES ? s : theme_cur ? BM_DARKEN : BM_CASIO;
}
/* each pixel on its way to dim_c in linear light: half of it (what the checkerboard averages to), or three quarters. Channel by
   channel: a table for each, 32 + 64 + 32 levels */
static uint8_t dtab[128];
static int dtab_style;                  /* 0: to be filled */
static void dcache_clear(void) { dtab_style = 0; }
static void dtab_fill(void)
{
    int b[3], style = theme_behind_style();
    if(dtab_style == style) return;
    rgb8(theme_cur ? dim_c : 0x0000, b);
    for(int s = 0; s < 3; s++) {
        int bits = s == 1 ? 6 : 5, n = 1 << bits, o = s == 0 ? 0 : s == 1 ? 32 : 96;
        int lb = lin_tab(b[s]);
        for(int v = 0; v < n; v++) {
            int v8 = bits == 5 ? (v << 3) | (v >> 2) : (v << 2) | (v >> 4), lv = lin_tab(v8);
            int d = unlin(style == BM_MORE ? (lv + 3 * lb) >> 2 : (lv + lb) >> 1);
            if(style == BM_MORE && (d += 1 << (7 - bits)) > 255) d = 255;      /* (to the nearest: a dark page keeps its hue) */
            dtab[o + v] = (uint8_t)(d >> (8 - bits));
        }
    }
    dtab_style = style;
}
static inline __attribute__((always_inline)) uint16_t dim_of(uint16_t v)
{
    return (uint16_t)((dtab[v >> 11] << 11) | (dtab[32 + ((v >> 5) & 63)] << 5) | dtab[96 + (v & 31)]);
}

static inline __attribute__((always_inline)) bool dim_pair(uint32_t w) { return behind_px(w >> 16) || behind_px(w & 0xffff); }

static uint16_t const *ptr_p1(uint16_t const *row);
static uint16_t const *row_p1(int y);
static uint32_t sum_row(uint16_t const *row);
static uint32_t row_context(int y);
static int dspn;                        /* find_behind: the stretches behind a popup in the row theme_row did last */
/* V103PERF: a row of the screen darkened into behind's, four pixels a turn, and its tags into VRAM's; true: behind's changed. The pairs a
   letter or a grid has are kept: each is reckoned once, not at every stroke */
typedef uint32_t __attribute__((may_alias)) u32p;
typedef struct { uint32_t last, val, kept[32][2]; } dimmer_t;
__attribute__((optimize("O2"), noinline))
static uint32_t dim_other(dimmer_t *t, uint32_t w)
{
    uint32_t *q = t->kept[(w ^ w >> 6 ^ w >> 21) & 31];
    if(q[0] != w) { q[0] = w; q[1] = (uint32_t)dim_of(w >> 16) << 16 | dim_of(w & 0xffff); }
    return q[1];
}
__attribute__((optimize("O2"), noinline))
static bool dim_row(dimmer_t *t, u32p const *m, u32p *b, u32p *d, int n)
{
    uint32_t const tag = (uint32_t)TH_T_DIM << 16 | TH_T_DIM;
    uint32_t last = t->last, val = t->val, diff = 0, w;
    for(; n > 0; n--, m += 2, b += 2, d += 2) {
        if((w = m[0]) != last) { last = w; val = dim_other(t, w); }
        diff |= b[0] ^ val; b[0] = val; d[0] = tag;
        if((w = m[1]) != last) { last = w; val = dim_other(t, w); }
        diff |= b[1] ^ val; b[1] = val; d[1] = tag;
    }
    t->last = last; t->val = val;
    return diff != 0;
}
/* ... where the row was shown without a popup over it: it is mapped again whatever behind had */
__attribute__((optimize("O2"), noinline))
static void dim_new(dimmer_t *t, u32p const *m, u32p *b, u32p *d, int n)
{
    uint32_t const tag = (uint32_t)TH_T_DIM << 16 | TH_T_DIM;
    u32p const *end = m + n;
    uint32_t last = t->last, val = t->val;
    do {
        uint32_t w = *m++;
        if(w != last) { last = w; val = dim_other(t, w); }
        *b++ = val; *d++ = tag;
        while(end - m >= 4 && m[0] == last && m[1] == last && m[2] == last && m[3] == last) {
            b[0] = val; b[1] = val; b[2] = val; b[3] = val;
            d[0] = tag; d[1] = tag; d[2] = tag; d[3] = tag;
            m += 4; b += 4; d += 4;
        }
    } while(m < end);
    t->last = last; t->val = val;
}
#ifdef M2_HOST
static void casio_row(uint16_t const *s, int y)
{
    for(int x = FR_X, dot = (y - FR_Y) & 1; x < FR_X + FR_W; x++, dot ^= 1) {
        bool blue = y >= bluer[1] && y <= bluer[3] && x >= bluer[0] && x <= bluer[2] && s[x] == TH_T_SEL;
        if(!behind_px(s[x])) casio_px[DWIDTH * y + x] = !dot ? 0x0000 : blue ? 0x001f : theme_untag(s[x]);
    }
}
#endif
__attribute__((optimize("O2")))
void theme_popup_dim(void)
{
    int nsel;
    frame_bars(&nsel);          /* the lit rows drawn and not shown yet, and the bars they are told from */
    find_lit(NULL, NULL);
    if(!get_behind()) {
        for(int y = 24; y < FR_H; y++)
            for(int x = FR_X + (y & 1); x < FR_X + FR_W; x += 2) gint_vram[DWIDTH * (FR_Y + y) + x] = TH_T_DIM;
        seln = popn = 0;
        return;
    }
    if(fb_on()) fb_frame(nsel);
    /* a photo has its own colours: one that is a tag's is no pixel behind a popup (no popup is up yet: all of it is the photo) */
    for(int k = 0; !popn && k < rawn; k++) {
        uint16_t const *t = gint_vram + DWIDTH * rawr[k][1];
        if(behind_px(t[rawr[k][0]]) && behind_px(t[rawr[k][2]])) continue;      /* (darkened already) */
        for(int y = rawr[k][1]; y <= rawr[k][3]; y++)
            for(uint16_t *p = gint_vram + DWIDTH * y + rawr[k][0], *e = p + rawr[k][2] - rawr[k][0]; p <= e; p++) if(behind_px(*p)) *p ^= 0x0002;
    }
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;
#endif
    dtab_fill();
    bool dots = dtab_style == BM_CASIO;
    uint16_t line[DWIDTH] __attribute__((aligned(4)));
    uint16_t lv = 0, ld = dim_of(0);    /* (the last colour dimmed: most of a row is one) */
    dimmer_t dimmer;
    dimmer.last = 0;
    dimmer.val = (uint32_t)ld << 16 | ld;
    for(int i = 0; i < 32; i++) { dimmer.kept[i][0] = 0; dimmer.kept[i][1] = dimmer.val; }
    for(int y = FR_Y + 24; y < FR_Y + FR_H; y++) {
        uint16_t const *s = row_p1(y), *m = line;
        uint16_t *row = gint_vram + DWIDTH * y, *b = behind + DWIDTH * y;
        bool over = dots;
        if(last_fb && row_ok[y] && row_sum[y] == sum_row(s) && row_ctx[y] == row_context(y)) { m = ptr_p1(last_fb + DWIDTH * y); over |= row_tag[y]; }
        else { theme_row(line, s, 0, DWIDTH, y); over |= dspn > 0; }
        bool ch = false;
        if(!over && rawn) for(int x = FR_X; x < FR_X + FR_W && !over; x++) over = behind_px(s[x]);     /* (a photo's own pixels are not looked at by theme_row) */
#ifdef M2_HOST
        bool seen = dots;
        for(int x = FR_X; x < FR_X + FR_W; x++) seen |= behind_px(s[x]);
        if(seen != over) { extern void abort(void); abort(); }
#endif
#ifdef M2_HOST
        casio_row(s, y);
#endif
        if(!over) {                     /* no popup behind this one */
            u32p const *m2 = (u32p const *)(m + FR_X);
            u32p *b2 = (u32p *)(b + FR_X), *d2 = (u32p *)(row + FR_X);
            if(row_tag[y]) { if(dim_row(&dimmer, m2, b2, d2, FR_W >> 2)) row_ok[y] = false; }
            else { dim_new(&dimmer, m2, b2, d2, FR_W >> 1); row_ok[y] = false; }
            continue;
        }
        over = false;
        for(int x = FR_X, dot = (y - FR_Y) & 1; x < FR_X + FR_W; x++, dot ^= 1) {
            uint16_t v = m[x];
            if(behind_px(s[x])) { over = true; continue; }
            if(dots) { if(!dot) v = dim_c; }
            else { if(v != lv) { lv = v; ld = dim_of(v); } v = ld; }
            if(b[x] != v) { b[x] = v; ch = true; }
        }
        if(!over) os_fill(FR_X, y, FR_X + FR_W - 1, y, TH_T_DIM);
        else for(int x = FR_X; x < FR_X + FR_W; x++) {
            uint16_t c = row[x];
            if(c == TH_T_DIM2) continue;
            row[x] = c == TH_T_DIM ? TH_T_DIM2 : TH_T_DIM;
        }
        if(ch) row_ok[y] = false;       /* (its tags are the same, what they stand for is not) */
    }
    seln = popn = 0;                    /* (a photo behind keeps its place for when it is put back: rawn stays) */
    no_tabs = false;
}

/* ... and with no theme, "Darken" (popup_dim): VRAM is what the panel gets, so its own pixels are darkened, two at once where two are the same */
__attribute__((optimize("O2")))
void theme_dim_plain(void)
{
    typedef uint32_t __attribute__((may_alias)) two_t;
    dtab_fill();
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;
#endif
    uint32_t last = 0, val = 0;         /* (black stays black) */
    for(int y = FR_Y + 24; y < FR_Y + FR_H; y++) {
        two_t const *s = (two_t const *)(row_p1(y) + FR_X);
        two_t *d = (two_t *)(gint_vram + DWIDTH * y + FR_X);
        for(int n = FR_W >> 2; n > 0; n--) {
            uint32_t w = s[0], w1 = s[1];
            if(w != last) { last = w; val = (uint32_t)dim_of(w >> 16) << 16 | dim_of(w & 0xffff); }
            d[0] = val;
            if(w1 != last) { last = w1; val = (uint32_t)dim_of(w1 >> 16) << 16 | dim_of(w1 & 0xffff); }
            d[1] = val;
            s += 2; d += 2;
        }
    }
}

bool theme_bar_row(int y)
{
    return y <= bar0_y1 || (y >= bar1_y0 && y <= bar1_y1);
}

//--- FEMBOY: the extras (theme.h) ------------------------------------------------------

/* Bitmaps: rows of up to 16 pixels, the leftmost in bit 15 */
static uint16_t const fb_heart9[8] = {     /* the status bar's heart, 9 x 8 */
    0x6300, 0xF780, 0xFF80, 0xFF80, 0x7F00, 0x3E00, 0x1C00, 0x0800 };
static uint16_t const fb_heart7[6] = {     /* a lit row's heart, 7 x 6 */
    0x6C00, 0xFE00, 0xFE00, 0x7C00, 0x3800, 0x1000 };
static uint16_t const fb_spark7[7] = {     /* the HOME tile's sparkles, 7 x 7 and 5 x 5 */
    0x1000, 0x1000, 0x3800, 0xFE00, 0x3800, 0x1000, 0x1000 };
static uint16_t const fb_spark5[5] = {
    0x2000, 0x2000, 0xF800, 0x2000, 0x2000 };
static uint16_t const fb_drip[13] = {      /* SYRUP: syrup over the bar's top right corner, 16 x 13 */
    0xFFFF, 0x7FFF, 0x1FFF, 0x07BF, 0x031E, 0x031E, 0x030C, 0x030C, 0x000C, 0x000C, 0x001E, 0x001E, 0x000C };
static uint16_t const fb_gleam[2] = {      /* ... the light in its drop */
    0x8000, 0x8000 };
static uint16_t const fb_core3[3] = {      /* V103THEME2: a sparkle's white core (its middle row alone: 1 x 1) */
    0x4000, 0xE000, 0x4000 };

/* V200PRIDE: the marks in the status bar's corner, one to a flag, where Femboy has its heart: the transgender sign, a
   violet, two moons back to back, a small nonbinary flag, a rainbow. Each a few of these, one colour each */
static uint16_t const mk_trans[13] = { 0xE0E0, 0xD060, 0xB1A0, 0x1F00, 0x3180, 0x2080, 0x2080, 0x3180, 0x1F00, 0x0400, 0x1F00, 0x0400, 0x0400 };     /* 11 x 13 */
static uint16_t const mk_petals[9] = { 0x3600, 0x7F00, 0xFF80, 0xF780, 0x6300, 0xF780, 0xFF80, 0x7F00, 0x3600 };     /* 9 x 9 */
static uint16_t const mk_eye[3] = { 0x4000, 0xE000, 0x4000 };     /* 3 x 3 */
static uint16_t const mk_both[5] = { 0x6000, 0xF000, 0xF000, 0xF000, 0x6000 };     /* where the two hearts cross */
static uint16_t const mk_nb[10] = { 0xFFFE, 0x8002, 0x8002, 0x8002, 0x8002, 0x8002, 0x8002, 0xFFFE, 0xFFFE, 0xFFFE };     /* 15 x 10: a small flag, its yellow the bar's own */
static uint16_t const mk_band[2] = { 0xFFF8, 0xFFF8 };     /* 13 x 2 */
static uint16_t const mk_arc[6][8] = {     /* 15 x 8 */
    { 0x07C0, 0x1830, 0x2008, 0x4004, 0x4004, 0x8002, 0x8002, 0x8002 },
    { 0x0000, 0x07C0, 0x1830, 0x3018, 0x2008, 0x4004, 0x4004, 0x4004 },
    { 0x0000, 0x0000, 0x07C0, 0x0C60, 0x1010, 0x2008, 0x2008, 0x2008 },
    { 0x0000, 0x0000, 0x0000, 0x0380, 0x0C60, 0x1830, 0x1010, 0x1010 },
    { 0x0000, 0x0000, 0x0000, 0x0000, 0x0380, 0x0440, 0x0820, 0x0820 },
    { 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0380, 0x0440, 0x0440 },
};
typedef struct { uint8_t flag, x, y, w, h; uint16_t c; uint16_t const *rows; } mark_t;     /* c: 0, 1 the theme's m0, m1; else itself */
static uint8_t const mark_w[5] = { 11, 9, 14, 15, 15 }, mark_h[5] = { 13, 9, 8, 10, 8 };
static mark_t const marks[] = {
    { 1, 0, 0, 11, 13, 0, mk_trans },
    { 2, 0, 0, 9, 9, 0, mk_petals }, { 2, 3, 3, 3, 3, 1, mk_eye },
    { 3, 0, 0, 9, 8, 0, fb_heart9 }, { 3, 5, 0, 9, 8, 1, fb_heart9 }, { 3, 5, 0, 4, 5, C8(0xF0DCFF), mk_both },
    { 4, 0, 0, 15, 10, 0, mk_nb }, { 4, 1, 3, 13, 2, C8(0xFFFFFF), mk_band }, { 4, 1, 5, 13, 2, 1, mk_band },
    { 5, 0, 0, 15, 8, C8(0xFF6A60), mk_arc[0] }, { 5, 0, 0, 15, 8, C8(0xFFA848), mk_arc[1] }, { 5, 0, 0, 15, 8, C8(0xFFF050), mk_arc[2] },
    { 5, 0, 0, 15, 8, C8(0x68DC84), mk_arc[3] }, { 5, 0, 0, 15, 8, C8(0x7CB0FF), mk_arc[4] }, { 5, 0, 0, 15, 8, C8(0xD498FF), mk_arc[5] },
};

/* the splash line, as a mask (theme_splash): 1 bit a pixel, FB_SPW wide */
#define FB_SPW 192
#define FB_SPH 12
char const theme_splash_text[] = "you've got this, cutie <3";
static uint8_t fb_splash_mask[FB_SPH][FB_SPW / 8];
static int fb_splash_w;                 /* its width; 0: not shown (or the first key came) */

/* What goes over this frame: a bitmap in one colour at x, y (screen) */
typedef struct {
    int16_t x, y;
    uint8_t w, h;
    uint16_t c;
    uint16_t const *rows;               /* NULL: the splash mask */
} fb_spr_t;
#define FB_MAX 12
static fb_spr_t fb_spr[FB_MAX];         /* (fb_n of them) */
static int16_t fb_sel[SEL_MAX][4];      /* the lit boxes last shown (fb_seln: a frame shown again keeps them) */
/* fb_grad: the bars' colour at each x; fb_cx..fb_ch: the cursor's box (math2d.c's
   blink box while its bar is drawn), 0 wide = none */

static bool fb_on(void) { return cur_pal->extras; }
static bool fb_hearts(void) { return fbx[cur_pal->extras].heart; }     /* (SYRUP has none: its bars and the drip) */
bool theme_fb_plain;
bool theme_busy;                        /* (busy.c: its icon is on the bar, where the heart goes) */

static void fb_add(int x, int y, int w, int h, uint16_t c, uint16_t const *rows)
{
    if(fb_n >= FB_MAX) return;
    fb_spr[fb_n++] = (fb_spr_t){ x, y, w, h, c, rows };
}

/* every pixel of the box (screen, ends included) is the colour c in VRAM */
static bool fb_empty(int x0, int y0, int x1, int y1, uint16_t c)
{
    if(x0 < FR_X || y0 < FR_Y || x1 >= FR_X + FR_W || y1 >= FR_Y + FR_H || x0 > x1 || y0 > y1) return false;
    for(int y = y0; y <= y1; y++) {
        uint16_t const *row = gint_vram + DWIDTH * y;
        for(int x = x0; x <= x1; x++)
            if(row[x] != c) return false;
    }
    return true;
}

/* A lit list row: a heart in the bar's empty space nearest its right end, 3
   columns clear of anything on the bar. A lit HOME tile (a tall box): a sparkle
   in its empty top-left corner and a small one in the bottom-right. */
static void fb_lit(int x0, int y0, int x1, int y1)
{
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    /* V103THEME2: only on a HOME tile (a tall list row, Equation's or Prob Sim's types, got them as
       stray marks), and soft: pastel arms round a white core */
    if(h > 28 && w >= 40) {         /* (28: System's list rows, SYS2) */
        if(w > 120) return;
        /* (HOME's tile kept from before, on a page that has a lit row where the tile was: Periodic Table's elements) */
        if(!fb_empty(x0 + 1, y0 + 1, x0 + 1, y1 - 1, TH_T_SEL)) return;
        if(fb_empty(x0 + 2, y0 + 1, x0 + 11, y0 + 10, TH_T_SEL)) {
            fb_add(x0 + 4, y0 + 3, 7, 7, fb_heart_c, fb_spark7);
            fb_add(x0 + 6, y0 + 5, 3, 3, cur_pal->sel_ink, fb_core3);
        }
        if(fb_empty(x1 - 9, y1 - 8, x1 - 1, y1 - 1, TH_T_SEL)) {
            fb_add(x1 - 7, y1 - 6, 5, 5, fb_heart_c, fb_spark5);
            fb_add(x1 - 5, y1 - 4, 1, 1, cur_pal->sel_ink, fb_core3 + 1);
        }
        return;
    }
    if(h < 10 || h > 28 || w < 120) return;
    /* THEME2: only in the row's empty end: the last clear stretch of 44 columns
       (wider than a space between words in any font) after something on the bar,
       with at most a chevron (16 columns) after it, never between a name and its
       value ("Angle  Degree >" gets none); the heart 8 columns into it */
    int ty = y0 + (h - 6) / 2, run = 0, rs = -1, re = -1, last = -1;
    bool seen = false;
    /* a column is clear over the heart's rows and one more above and below (what
       the heart covers is always checked; a letter's tail beyond them is never covered) */
    if(ty - 1 < y0 || ty + 6 > y1) return;
    uint16_t const *top = gint_vram + DWIDTH * (ty - 1), *end = top + DWIDTH * 8;
    for(int x = x0 + 1; x < x1; x++) {
        bool clear = true;
        for(uint16_t const *q = top + x; q < end + x; q += DWIDTH)
            if(*q != TH_T_SEL) { clear = false; break; }
        if(!clear) {
            if(seen && run >= 44) { rs = x - run; re = x - 1; }
            seen = true; run = 0; last = x;
            continue;
        }
        run++;
    }
    if(seen && run >= 44) { rs = x1 - run; re = x1 - 1; }
    if(rs < 0 || last - re > 16) return;
    /* (pastel pink, not the row's text colour: it reads as a decoration, never as part of the row) */
    fb_add(rs + 8, ty, 7, 6, fb_heart_c, fb_heart7);
}

/* the cursor: math2d.c's blink box while its bar is on the screen (all black),
   a normal (3 px) or small (2 px) one; INS's arrow is left as it is */
static void fb_cursor(void)
{
    extern m2_blink_t m2_blink __attribute__((weak));
    fb_cw = 0;
    if(!&m2_blink) return;
    m2_blink_t const *b = &m2_blink;
    if(b->off || !b->w || b->w > 3 || b->h < 6) return;     /* (off: the heart blinks with the cursor) */
    if(!fb_empty(b->x0, b->y0, b->x0 + b->w - 1, b->y0 + b->h - 1, 0x0000)) return;
    fb_cx = b->x0; fb_cy = b->y0; fb_cw = b->w; fb_ch = b->h;
}

/* V200CARET (caret.h) */
int theme_cursor_side(void)
{
    if(!theme_cur || !fb_hearts()) return 0;
    fb_cursor();
    return 2;
}

/* the bars' gradient over the frame's width (again when Full Screen changes it) */
static void fb_gradient(void)
{
    if(fb_grad_w == FR_W) return;
    fb_grad_w = FR_W;
    fbx_t const *e = &fbx[cur_pal->extras];
    int d = FR_W - 1;
    /* (as grad_at, without a division a pixel: each channel in 16.16 quarters, stepped along) */
    int32_t v0[3], st[3];
    for(int s = 0; s < 3; s++) {
        int a = (e->g[0] >> (16 - 8 * s)) & 255, b = (e->g[1] >> (16 - 8 * s)) & 255;
        v0[s] = a * 4 * 65536;
        st[s] = (b - a) * 4 * 65536 / d;        /* (times, not a shift: b - a can be negative) */
    }
    static uint8_t const bayer[4] = { 0, 2, 3, 1 };
    for(int x = 0; x < DWIDTH; x++) {
        int k = x - FR_X;
        k = k < 0 ? 0 : k > d ? d : k;
        if(e->flag) {
            fb_grad[0][x] = fb_grad[1][x] = cur_pal->bar;
            fb_grad[2][x] = flag_at(e->flag, k, d + 1);
            continue;
        }
        for(int ph = 0; ph < 2; ph++) {
            int t = bayer[(x & 1) + 2 * ph], o[3];
            for(int s = 0; s < 3; s++) {
                int v = (v0[s] + st[s] * k) >> 16, sh = s == 1 ? 4 : 5;     /* (a step: 16 or 32 quarters) */
                int n = (v + (t << (sh - 2))) >> sh, mx = s == 1 ? 63 : 31;
                o[s] = n > mx ? mx : n < 0 ? 0 : n;
            }
            fb_grad[ph][x] = (uint16_t)((o[0] << 11) | (o[1] << 5) | o[2]);
        }
    }
}

/* once a frame (theme_frame), after the lit rows are tagged and the bars found */
static void fb_frame(int nsel)
{
    palette_t const *p = cur_pal;
    fb_gradient();
    if(nsel) {
        for(int i = 0; i < nsel; i++)
            for(int k = 0; k < 4; k++) fb_sel[i][k] = selr[i][k];
        fb_seln = nsel;
    }
    fb_n = 0;
    fbx_t const *e = &fbx[p->extras];
    if(e->flag) {
        /* V200PRIDE: the flag's mark, 8 columns in from the bar's right end, if nothing is there */
        int f = e->flag, w = mark_w[f - 1], h = mark_h[f - 1], x = FR_X + FR_W - 8 - w, y = FR_Y + (22 - h) / 2;
        if(bar0_y1 >= 0 && fb_empty(x - 3, y - 2, x + w + 2, y + h + 1, 0x0000))
            for(int i = 0; i < (int)(sizeof marks / sizeof *marks); i++) {
                mark_t const *m = &marks[i];
                if(m->flag == f) fb_add(x + m->x, y + m->y, m->w, m->h, m->c > 1 ? m->c : C8(m->c ? e->m1 : e->m0), m->rows);
            }
        return;
    }
    if(!fb_hearts()) {
        /* SYRUP: a drip in the bar's right end, where Femboy has its heart */
        int x = FR_X + FR_W - 16;
        if(bar0_y1 >= 0 && fb_empty(x - 3, FR_Y, x + 15, FR_Y + 14, 0x0000)) {
            fb_add(x, FR_Y, 16, 13, C8(fbx[p->extras].drip), fb_drip);
            fb_add(x + 12, FR_Y + 9, 1, 2, p->bar_ink, fb_gleam);
        }
        return;
    }
    if(bar0_y1 >= 0) {
        /* the heart: 8 columns in from the bar's right end, if nothing is there */
        int hx = FR_X + FR_W - 17, hy = FR_Y + 7;
        bool heart = fb_empty(hx - 3, hy - 2, hx + 11, hy + 9, 0x0000);
        if(heart) fb_add(hx, hy, 9, 8, fb_heart_c, fb_heart9);
        /* the splash line, ending 6 columns left of the heart (on HOME: right of its title; "<3" made it touch HOME at 8) */
        if(fb_splash_w) {
            int sx = hx - 6 - fb_splash_w, sy = FR_Y + 6;
            if(fb_empty(sx - 4, sy - 2, sx + fb_splash_w + 3, sy + FB_SPH + 1, 0x0000))
                fb_add(sx, sy, fb_splash_w, FB_SPH, p->bar_ink, NULL);
        }
    }
    /* POLISH (the dark ones): a popup's panel gets a heart in its top left corner and a sparkle in its top
       right one, each only where the panel is empty */
    uint32_t spark = fbx[p->extras].spark;
    if(spark)
        for(int i = 0; i < popn && fb_n + 2 <= FB_MAX; i++) {
            int16_t const *r = popr[i];
            if(r[2] - r[0] < 120 || r[3] - r[1] < 40) continue;
            if(fb_empty(r[0] + 6, r[1] + 5, r[0] + 18, r[1] + 15, 0xffff)) fb_add(r[0] + 9, r[1] + 7, 7, 6, fb_heart_c, fb_heart7);
            if(fb_empty(r[2] - 20, r[1] + 4, r[2] - 8, r[1] + 16, 0xffff)) fb_add(r[2] - 17, r[1] + 6, 7, 7, C8(spark), fb_spark7);
        }
    /* the lit boxes still lit (a frame shown again without drawing keeps its tags) */
    for(int i = 0; i < fb_seln; i++) fb_lit(fb_sel[i][0], fb_sel[i][1], fb_sel[i][2], fb_sel[i][3]);
    fb_cursor();
}

/* after theme_row mapped the row (and the gradient on the bars): what goes over */
__attribute__((optimize("O2")))
static void fb_row(uint16_t *dst, uint16_t const *src, int x0, int y, int a, int b)
{
    (void)src;
    if(theme_fb_plain) return;
    for(int s = 0; s < fb_n; s++) {
        fb_spr_t const *sp = &fb_spr[s];
        int r = y - sp->y;
        if(theme_busy && sp->rows && sp->y <= bar0_y1) continue;
        if(r < 0 || r >= sp->h) continue;
        for(int k = 0; k < sp->w; k++) {
            int i = sp->x + k - x0;
            if(i < a || i >= b) continue;
            bool on = sp->rows ? (sp->rows[r] >> (15 - k)) & 1 : (fb_splash_mask[r][k >> 3] >> (7 - (k & 7))) & 1;
            if(on) dst[i] = sp->c;
        }
    }
    /* the cursor: hot pink; the normal one has a heart on its top, 7 wide (two
       columns more on each side, drawn only where the page is), whose point
       runs into the bar:  .XX.XX. / XXXXXXX / XXXXXXX / .XXXXX. / ..XXX.. */
    int r = y - fb_cy;
    if(fb_cw && r >= 0 && r < fb_ch) {
        static uint8_t const top[4] = { 0x36, 0x7f, 0x7f, 0x3e };   /* bit 6 = column -2 */
        for(int k = -2; k <= fb_cw + 1; k++) {
            int i = fb_cx + k - x0;
            if(i < a || i >= b) continue;
            bool side = k < 0 || k >= fb_cw;
            bool on = fb_cw == 3 && r < 4 ? (top[r] >> (4 - k)) & 1 : !side;
            if(!on && !side && r == 0) { dst[i] = cur_pal->bg; continue; }   /* the notch */
            if(!on || (side && src[i] != 0xffff)) continue;
            dst[i] = fb_cursor_c;
        }
    }
}

/* At the start (main.c, before HOME): the splash line is drawn once in the OS
   font into VRAM (HOME then draws its whole screen over it) and kept as a mask */
void theme_splash(void)
{
    /* POLISH: HOME shows it again on each entry (home_run) from the kept mask: VRAM is not touched then */
    static int kept;
    fb_splash_w = 0;
    if(!fb_hearts()) return;
    if(kept) { fb_splash_w = kept; return; }
    int w = os_text_width(OSF_SMALL, theme_splash_text);
    if(w <= 0 || w > FB_SPW) return;
    drect(0, 0, FB_SPW + 1, FB_SPH + 1, OS_WHITE);
    os_text(0, 0, OSF_SMALL, OS_BLACK, theme_splash_text);
    for(int y = 0; y < FB_SPH; y++)
        for(int x = 0; x < FB_SPW; x++) {
            bool on = x < w && gint_vram[DWIDTH * y + x] != OS_WHITE;
            if(on) fb_splash_mask[y][x >> 3] |= 0x80 >> (x & 7);
            else fb_splash_mask[y][x >> 3] &= ~(0x80 >> (x & 7));
        }
    drect(0, 0, FB_SPW + 1, FB_SPH + 1, OS_WHITE);
    fb_splash_w = kept = w;
}

/* the first key: the splash line goes (keywait.c) */
void theme_key(void)
{
    fb_splash_w = 0;
}

/* THEME2: 32 bits at a time (two pixels), without breaking aliasing rules */

/* V103THEME: a lit row's pixel; black, white or a tag (a surface of its own); a grey */
#define TH_INL static inline __attribute__((always_inline))
TH_INL bool sel_px(uint16_t c) { return c == TH_T_SEL || c == TH_T_SEL_INK; }
TH_INL bool plain_px(uint16_t c)
{
    return c == 0x0000 || c == 0xffff || c == TH_T_SEL || c == TH_T_SEL_INK || c == TH_T_BLK || c == TH_T_BLK_INK;
}
TH_INL bool greyish(uint16_t c)
{
    int r = (c >> 11) << 1, g = (c >> 5) & 63, b = (c & 31) << 1;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return mx - mn <= 4;
}

/* V200DIM: the stretches of the row s that are behind a popup */
#define DSP_MAX 16
static int16_t dsp[DSP_MAX][2];
static bool dsp_twice[DSP_MAX];             /* V103PERF: one of them is behind two; false: the stretch is behind's own row, copied */
__attribute__((optimize("O2"), noinline))
static void find_behind(uint16_t const *s, int a, int b)
{
    uint32_t const tag = (uint32_t)TH_T_DIM << 16 | TH_T_DIM;
    bool const wide = !((uintptr_t)s & 3);
    dspn = 0;
    for(int i = a; i < b; ) {
        if(wide && !(i & 1)) {                  /* (the panel: a pair like the one before, or one with no tag in it) */
            u32a const *q = (u32a const *)(s + i), *end = (u32a const *)(s + (b & ~1));
            uint32_t w, lw = ~*q;
            while(q < end) {
                if((w = *q) != lw) { if(dim_pair(w)) break; lw = w; }
                else while(end - q > 4 && q[1] == lw && q[2] == lw && q[3] == lw && q[4] == lw) q += 4;
                q++;
            }
            i = (int)((uint16_t const *)q - s);
            if(i >= b) break;
        }
        if(!behind_px(s[i])) { i++; continue; }
        bool twice = false;
        int e = i;
        do {
            if(wide && !(e & 1)) {              /* (nearly all of a stretch: eight at a time) */
                u32a const *q = (u32a const *)(s + e), *q0 = q, *end = (u32a const *)(s + (b & ~1));
                while(end - q >= 4 && q[0] == tag && q[1] == tag && q[2] == tag && q[3] == tag) q += 4;
                while(q < end && *q == tag) q++;
                e += (int)(q - q0) * 2;
                if(e >= b || !behind_px(s[e])) break;
            }
            twice |= s[e] == TH_T_DIM2;
            e++;
        } while(e < b && behind_px(s[e]));
        if(dspn == DSP_MAX) { dsp[DSP_MAX - 1][1] = (int16_t)b; dsp_twice[DSP_MAX - 1] = true; return; }     /* (behind_row looks at each pixel) */
        dsp[dspn][0] = (int16_t)i; dsp[dspn][1] = (int16_t)e; dsp_twice[dspn] = twice; dspn++;
        i = e;
    }
}
__attribute__((optimize("O2"), noinline))
static void behind_row(uint16_t *dst, uint16_t const *src, int x0, int y)
{
    if(!behind) {
        for(int k = 0; k < dspn; k++) for(int i = dsp[k][0]; i < dsp[k][1]; i++) if(behind_px(src[i])) dst[i] = dim_c;
        return;
    }
    dtab_fill();
    uint16_t const *b = behind + DWIDTH * y + x0;
    uint16_t lv = 0, ld = dim_of(0);
    bool dots = dtab_style == BM_CASIO;         /* (dots on dots are the same dots) */
    for(int k = 0; k < dspn; k++) {
        if(!dsp_twice[k]) { memcpy(dst + dsp[k][0], b + dsp[k][0], (dsp[k][1] - dsp[k][0]) * 2); continue; }
        for(int i = dsp[k][0]; i < dsp[k][1]; i++) {
            uint16_t v = b[i], c = src[i];
            if(c == TH_T_DIM2 && !dots) { if(v != lv) { lv = v; ld = dim_of(v); } v = ld; }
            else if(!behind_px(c)) continue;
            dst[i] = v;
        }
    }
}

/* (none of the tags: those change what comes after them; on the black page its own do not) */
TH_INL bool tag_colour(uint16_t c, int on) { return behind_px(c) || sel_px(c) || (on != TH_ON_BLACK && (c == TH_T_BLK || c == TH_T_BLK_INK)); }
__attribute__((optimize("O2"), noinline))
static bool pair_new(uint32_t *q, uint32_t w, int on)
{
    uint16_t const a = w >> 16, b = w & 0xffff;
    if(tag_colour(a, on) || tag_colour(b, on)) return false;
    q[0] = w;
    q[1] = (uint32_t)lookup(a, on) << 16 | lookup(b, on);
    return true;
}

__attribute__((optimize("O2"), noinline))
static int map_pairs(uint16_t *dst, uint16_t const *src, int i, int e, int on)
{
    u32a const *s = (u32a const *)(src + i), *end = (u32a const *)(src + (e & ~1));
    u32a *d = (u32a *)(dst + i);
    if(pairs_ok != on + 1) {
        memset(pairs, 0, sizeof pairs);         /* (as in cache_clear: an empty one holds a pair that isn't its own) */
        pairs[0][0] = 1;
        pairs_ok = (uint8_t)(on + 1);
    }
    if(s >= end) return i;
    uint32_t last = ~*s, val = 0;
    do {
        uint32_t w = *s++;
        if(w != last) {
            uint32_t *q = pairs[PHASH(w)];
            if(q[0] != w && !pair_new(q, w, on)) { s--; break; }
            last = w; val = q[1];
        }
        *d++ = val;
        while(end - s >= 4 && s[0] == last && s[1] == last && s[2] == last && s[3] == last) {
            d[0] = val; d[1] = val; d[2] = val; d[3] = val;
            s += 4; d += 4;
        }
    } while(s < end);
    return (int)((uint16_t const *)s - src);
}

/* One stretch of a row on one surface (bar: 0 the page, 1 a bar, TH_ON_TAB the
   active tab): each colour through the cache; two equal pixels in a row
   (most of a frame) are one 32-bit read and one write */
__attribute__((optimize("O2"), noinline))         /* (V103PERF: by itself it has the registers its loop needs) */
static void map_span(uint16_t *dst, uint16_t const *src, int i, int e, int bar, bool wide, bool lit)
{
    uint16_t last = (uint16_t)~src[i], val = 0;
    uint32_t last2 = ((uint32_t)last << 16) | last, val2 = 0;     /* (no pair is two of a colour not its first's) */
    int on = bar;
    if(wide && !lit && (!bar || bar == TH_ON_BLACK)) {
        /* V103PERF: the plain page, most rows, and a black one: by pairs as far as there are no tags */
        if(i & 1 && !tag_colour(src[i], bar)) { dst[i] = lookup(src[i], bar); i++; }
        if(!(i & 1)) i = map_pairs(dst, src, i, e, bar);
        if(i >= e) return;
        last = (uint16_t)~src[i];
        last2 = ((uint32_t)last << 16) | last;
    }
    while(i < e) {
        if(wide && !(i & 1) && i + 1 < e && *(u32a const *)(src + i) == last2) {
            /* a run of pairs: one compare and one write each (V103PERF: four pairs a turn while there are) */
            u32a const *q = (u32a const *)(src + i), *q4 = (u32a const *)(src + e) - 4;
            u32a *d = (u32a *)(dst + i);
            while(q <= q4 && q[1] == last2 && q[2] == last2 && q[3] == last2 && q[0] == last2) {
                d[0] = val2; d[1] = val2; d[2] = val2; d[3] = val2;
                q += 4; d += 4;
            }
            i = (int)((uint16_t const *)q - src);
            int e2 = e - 1;
            while(i < e2 && *q == last2) { *d++ = val2; q++; i += 2; }
            continue;
        }
        uint16_t c = src[i];
        if(__builtin_expect(c != last, 0)) {     /* (V103THEME: the rare case, kept off the loop's straight path) */
            int m = on;
            /* (V103THEME: black, white and the tags are all within 0x00ff of black or 0x01ff of
               white: one test passes every other colour on, as cheap as before the black page) */
            bool other = (uint16_t)(c + 0x0200) >= 0x0300;
            if(!other) {
                if(behind_px(c)) { row_dim = true; i++; continue; }   /* V103THEME2: behind a popup: theme_row does the row again without it */
                if(c == 0x0000 || c == 0xffff) on = m = bar;
                else if(c == TH_T_SEL || c == TH_T_SEL_INK) on = m = TH_ON_SEL;
                else if(c == TH_T_BLK || c == TH_T_BLK_INK) on = m = TH_ON_BLACK;     /* V103THEME */
                else other = true;
            }
            last = c;
            if(!other) {}
            else if(on == TH_ON_SEL) {
                /* ... and to its right: a lit tile's rounded corner (grey, next to the page) stays the page's.
                   V103THEME: a grey of up to 3 columns there blends the lit colour into the page */
                int j = i + 1;
                while(j < e && !plain_px(src[j])) j++;
                if(j < e && !sel_px(src[j])) m = !bar && j - i <= 3 && greyish(c) ? TH_ON_EDGE : bar;
            }
            else if(lit && !bar && on == bar && greyish(c)) {
                /* V103THEME: a grey of up to 3 columns on the page just before a lit box: its blended edge */
                int j = i + 1;
                while(j < e && j - i <= 3 && !plain_px(src[j])) j++;
                if(j < e && j - i <= 3 && sel_px(src[j])) m = TH_ON_EDGE;
            }
            val = lookup(c, m);
            last2 = ((uint32_t)c << 16) | c;
            val2 = ((uint32_t)val << 16) | val;
        }
        dst[i++] = val;
    }
}

/* the stretches of a row: [x0, x1) with a surface; -1 = a preview area, copied as it is */
typedef struct { int16_t a, b; int8_t m; } seg_t;
#define SEG_MAX (2 * RAW_MAX + 2 * DSP_MAX + 6)
#define SEG_BEHIND -2          /* (behind_row) */
static int seg_paint(seg_t *s, int n, int a, int b, int m)
{
    if(a >= b) return n;
    seg_t out[SEG_MAX];
    int k = 0;
    bool in = false;
    for(int i = 0; i < n && k < SEG_MAX - 3; i++) {
        seg_t g = s[i];
        if(g.b <= a) { out[k++] = g; continue; }
        if(g.a >= b) {
            if(!in) { out[k++] = (seg_t){ (int16_t)a, (int16_t)b, (int8_t)m }; in = true; }
            out[k++] = g;
            continue;
        }
        if(g.a < a) out[k++] = (seg_t){ g.a, (int16_t)a, g.m };
        if(!in) { out[k++] = (seg_t){ (int16_t)a, (int16_t)b, (int8_t)m }; in = true; }
        if(g.b > b) out[k++] = (seg_t){ (int16_t)b, g.b, g.m };
    }
    if(!in && k < SEG_MAX) out[k++] = (seg_t){ (int16_t)a, (int16_t)b, (int8_t)m };
    for(int i = 0; i < k; i++) s[i] = out[i];
    return k;
}

#define EDGE 2      /* rows of the flag on a bar's edge (a third would touch the icons' last row) */
static bool edge_row(int y)
{
    /* (the status bar's only: along the bottom the open tab cuts the flag into bits) */
    return fbx[cur_pal->extras].flag && !two_bars && y <= bar0_y1 && y > bar0_y1 - EDGE;
}

/* the bar's own black, and not beside a line or a letter that runs up to the edge */
static inline bool bar_free(uint16_t const *src, int i, int a, int b)
{
    return src[i] == 0x0000 && (i == a || src[i - 1] == 0x0000) && (i + 1 >= b || src[i + 1] == 0x0000);
}

/* BACKPIC: the picture behind the page (Display Settings > Background, backpic.c), 396 x 224, already fitted to the theme in use.
   NULL: none. Shown where Casio's page is white, under none of the popups' panels; a grey on the page (a letter's smooth edge)
   moves with it as far as it is light */
__attribute__((optimize("O2"), noinline))
static void bg_span(uint16_t *dst, uint16_t const *src, int i, int e, int x0, int y, bool wide)
{
    uint16_t const *g = bgpic + DWIDTH * y + x0;
    uint16_t bg = cur_pal->bg;
    bool w2 = wide && !(x0 & 1);
    while(i < e) {
        int stop = e;
        for(int k = 0; k < popn; k++) {
            int c = popr[k][0] - x0, d = popr[k][2] + 1 - x0;
            if(y < popr[k][1] || y > popr[k][3] || d <= i) continue;
            if(c <= i) { i = d; k = -1; stop = e; if(i >= e) return; }
            else if(c < stop) stop = c;
        }
        for(; i < stop; i++) {
            if(w2 && !(i & 1)) {
                while(i + 1 < stop && *(u32a const *)(src + i) == 0xffffffffu) { *(u32a *)(dst + i) = *(u32a const *)(g + i); i += 2; }
                if(i >= stop) break;
            }
            uint16_t c = src[i];
            if(c == 0xffff) dst[i] = g[i];
            else if(c && c != 0x8410 && c != 0x7412 && greyish(c) && !behind_px(c) && !sel_px(c)) {
                int k = (c >> 5) & 63, v = dst[i], q = g[i];
                int r = (v >> 11) + ((q >> 11) - (bg >> 11)) * k / 63;
                int gg = ((v >> 5) & 63) + (((q >> 5) & 63) - ((bg >> 5) & 63)) * k / 63;
                int b = (v & 31) + ((q & 31) - (bg & 31)) * k / 63;
                r = r < 0 ? 0 : r > 31 ? 31 : r; gg = gg < 0 ? 0 : gg > 63 ? 63 : gg; b = b < 0 ? 0 : b > 31 ? 31 : b;
                dst[i] = (uint16_t)((r << 11) | (gg << 5) | b);
            }
        }
    }
}

/* Picture Level (Kin, 27 Dec: "let user choose"): the least contrast (tenths) words keep on the picture's brightest part (its darkest
   in a light theme): text, titles and grey text; red, a colour for words too ("y2=" on a function's line); and graphs' and icons' colours
   (or what they have on the plain page, less an eighth). High Contrast's text keeps its own 7:1 and its
   colours Soft's, at each. sim.c's theme_check has these too, a tenth lower: theme_contrast's table is that much off */
static uint8_t const back_keep[BACK_STRENGTHS][3] = { { 31, 26, 21 }, { 46, 42, 31 }, { 21, 17, 14 } };      /* Medium, Soft, Strong */

/* px (396 x 224, its own colours) fitted to the theme in use, in place, and shown from the next frame on: it stays the caller's.
   NULL: no picture. strength: BACK_*. The picture's darkest to brightest becomes a part of the page's end of the greys, as wide as leaves words and
   lines the contrast above on all of it. So its lights and darks keep their order, and no picture can hide a word */
void theme_back(uint16_t *px, int strength)
{
    bgpic = px;
    theme_dirty(0, DHEIGHT - 1);
    if(!px) return;
    palette_t const *p = cur_pal;
    bool const high = theme_cur == 3 || !strcmp(p->name, "High Contrast Dark");
    if(high) strength = BACK_SOFT;
    int need = high ? 70 : back_keep[strength][0];
    uint16_t line[POPUP_COLOURS + 9];
    int least[POPUP_COLOURS + 9], n = 0;
    int red = -1;
    for(int i = 1; i < POPUP_COLOURS; i++) {
        if(casio_colours[i] == 0xf800) red = n;
        line[n++] = theme_map(casio_colours[i], 0);
    }
    for(int i = 0; i < 6; i++) line[n++] = cur_ic[i / 3][i % 3];
    for(int i = 0; i < n; i++) { int c = theme_contrast(line[i], p->bg) * 7 / 8; least[i] = c < back_keep[strength][2] ? c : back_keep[strength][2]; }
    if(red >= 0 && theme_contrast(line[red], p->bg) >= 40) least[red] = back_keep[strength][1];
    bool dark = theme_dark(theme_cur);
    int lim = dark ? 0 : 255;
    for(;;) {
        int v = lim + (dark ? 1 : -1);
        if(v < 0 || v > 255) break;
        uint16_t g = pack8(v, v, v);
        bool ok = FITS(p->ink, g, need) && FITS(p->accent, g, need) && FITS(p->muted, g, need);
        for(int i = 0; i < n && ok; i++) ok = FITS(line[i], g, least[i]);
        if(!ok) break;
        lim = v;
    }
    /* a dark or a pale photo uses few of its greys: they are spread over all of them, but for the 2% at each end. A nearly plain one stays plain */
    uint32_t count[64] = { 0 };
    for(int i = 0; i < DWIDTH * DHEIGHT; i++) count[(px[i] >> 5) & 63]++;
    int lo = 0, hi = 63;
    for(uint32_t sum = count[0]; sum < DWIDTH * DHEIGHT / 50; sum += count[++lo]) {}
    for(uint32_t sum = count[63]; sum < DWIDTH * DHEIGHT / 50; sum += count[--hi]) {}
    if(hi - lo < 16) { lo = 0; hi = 63; }
    lo = lo * 255 / 63;
    hi = hi * 255 / 63;
    /* (a table for each of red, green and blue: 88,704 pixels, at every start) */
    uint16_t tr[32], tg[64], tb[32];
    for(int i = 0; i < 96; i++) {
        int v = i < 64 ? i * 255 / 63 : (i - 64) * 255 / 31;
        v = (v - lo) * 255 / (hi - lo);
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        v = dark ? v * lim / 255 : 255 - (255 - v) * (255 - lim) / 255;
        uint16_t c = pack8(v, v, v);
        if(i < 64) tg[i] = c & 0x07e0;
        else { tr[i - 64] = c & 0xf800; tb[i - 64] = c & 0x001f; }
    }
    for(int i = 0; i < DWIDTH * DHEIGHT; i++) px[i] = tr[px[i] >> 11] | tg[(px[i] >> 5) & 63] | tb[px[i] & 31];
}

__attribute__((optimize("O2")))
void theme_row(uint16_t *dst, uint16_t const *src, int x0, int n, int y)
{
    palette_t const *p = cur_pal;
    /* round the frame: the bezel */
    int a = FR_X - x0, b = FR_X + FR_W - x0;
    if(y < FR_Y || y >= FR_Y + FR_H) a = b = n;
    if(a < 0) a = 0;
    if(b > n) b = n;
    if(a > b) a = b;
    for(int i = 0; i < a; i++) dst[i] = p->bezel;
    for(int i = b; i < n; i++) dst[i] = p->bezel;
    if(a >= b) return;
    int bar = y <= bar0_y1 ? 1 : y >= bar1_y0 && y <= bar1_y1 ? two_bars ? TH_ON_BAR2 : 1 : 0;
    /* a row with some of the screen behind a popup in it: at its ends (else map_span finds it) */
    seg_t s[SEG_MAX];
    int ns;
    bool dim = false;
    /* (two pixels at an end: one alone can be a photo's own colour) */
    row_dim = b - a > 1 && ((behind_px(src[a]) && behind_px(src[a + 1])) || (behind_px(src[b - 1]) && behind_px(src[b - 2])));
again:
    ns = 1;
    dspn = 0;
    if(row_dim) { find_behind(src, a, b); dim = true; row_dim = false; }
    s[0] = (seg_t){ (int16_t)a, (int16_t)b, (int8_t)bar };
    /* THEME2: the active tab: between this row's first and last white columns
       about the tab's top (its slanted edge is a few columns wider) */
    if(tab_x0 >= 0 && y >= bar1_y0 && y <= bar1_y1 && y - bar1_y0 < TAB_ROWS && tab_l[y - bar1_y0] >= 0)
        ns = seg_paint(s, ns, tab_l[y - bar1_y0] - x0, tab_r[y - bar1_y0] + 1 - x0, dimmed ? TH_ON_TABDIM : TH_ON_TAB);
    /* V103THEME: a black page (its colours with no black or white in the row, too: a header
       cell's navy above its number); a popup's panel over it or over a bar's rows is on the page */
    bool blkrow = blk_on && y >= blkr[1] && y <= blkr[3];
    if(blkrow && !bar) ns = seg_paint(s, ns, blkr[0] - x0, blkr[2] + 1 - x0, TH_ON_BLACK);
    if(bar || blkrow)
        for(int k = 0; k < popn; k++)
            if(y >= popr[k][1] && y <= popr[k][3]) ns = seg_paint(s, ns, popr[k][0] - x0, popr[k][2] + 1 - x0, 0);
    for(int k = 0; k < rawn; k++)
        if(y >= rawr[k][1] && y <= rawr[k][3]) {
            int c = rawr[k][0] - x0, e = rawr[k][2] + 1 - x0;
            if(!dim) ns = seg_paint(s, ns, c, e, -1);   /* (V110POLISH: behind a popup it is kept as it was shown, and the panel is the page) */
        }
    for(int k = 0; k < dspn; k++) ns = seg_paint(s, ns, dsp[k][0], dsp[k][1], SEG_BEHIND);
    bool wide = !(((uintptr_t)src | (uintptr_t)dst) & 3);
    for(int k = 0; k < ns; k++) {
        int i = s[k].a < a ? a : s[k].a, e = s[k].b > b ? b : s[k].b;
        if(i >= e) continue;
        /* (a swatch in a lit row has its tags; a photo keeps every colour: one of them may be a tag's number) */
        if(s[k].m == SEG_BEHIND) continue;
        if(s[k].m < 0) {
            if(lit_on[y]) for(; i < e; i++) dst[i] = theme_untag(src[i]);
            else memcpy(dst + i, src + i, (e - i) * 2);
            continue;
        }
        map_span(dst, src, i, e, s[k].m, wide, lit_on[y]);
        if(row_dim && !dim) goto again;
        if(bgpic && s[k].m == 0) bg_span(dst, src, i, e, x0, y, wide);
        /* FEMBOY: the bars are a gradient (where they are black: their own colour). V103THEME2:
           dithered (fb_grad's two rows), and what else is on the bar (an icon's shades, a dimmed dot)
           moves with it as far as it is dark, so nothing on it is a patch of the bar's middle colour */
        if(s[k].m == 1 && p->extras) {
            uint16_t const *g = fb_grad[y & 1];
            bool w2 = wide && !(x0 & 1);
            for(; i < e; i++) {
                /* (two black pixels at once: most of a bar) */
                if(w2 && !(i & 1) && i + 1 < e && *(u32a const *)(src + i) == 0) {
                    *(u32a *)(dst + i) = *(u32a const *)(g + x0 + i);
                    i++;
                    continue;
                }
                uint16_t c = src[i];
                if(c == 0x0000) dst[i] = g[x0 + i];
                else if(c == 0x8410 || c == 0x7412) dst[i] = readable_gray(c, g[x0 + i], p->bar_ink);     /* (Femboy Dark's gradient is lighter than its bar) */
                else if(c != 0xffff) dst[i] = grad_shift(dst[i], c, g[x0 + i], p->bar);
            }
        }
        /* V200PRIDE: the flag, EDGE rows of it, on a bar's edge next to the page */
        if(s[k].m == 1 && edge_row(y))
            for(i = s[k].a < a ? a : s[k].a; i < e; i++) if(bar_free(src, i, a, b)) dst[i] = fb_grad[2][x0 + i];
        /* V103THEME: a bar the page's colour (OLED) gets a thin rule on its edge next to the page */
        if((s[k].m == 1 || s[k].m == TH_ON_BAR2) && (y == bar0_y1 || y == bar1_y0)) {
            uint16_t rule = s[k].m == 1 ? bar_rule : bar2_rule;
            if(rule) for(i = s[k].a < a ? a : s[k].a; i < e; i++) if(p->extras ? bar_free(src, i, a, b) : src[i] == 0x0000) dst[i] = rule;
        }
    }
    if(popn && theme_dark(theme_cur))
        for(int k = 0; k < popn; k++) {
            int16_t const *r = popr[k];
            if(!r[4] || y < r[1] + 2 || y > r[3]) continue;
            for(int i = (y >= r[3] - 1 ? r[0] + 2 : r[2] - 1) - x0; i <= r[2] - x0; i++)
                if(i >= a && i < b && src[i] == 0x0000) dst[i] = p->dim;
        }
    /* the see-through bar: what is behind, as the page shows it, mixed into the bar's own colour. Not on the
       flag's stripes or the bar's rule */
    if(glass_row(y) && glass_k && !edge_row(y) && !(bar_rule && y == bar0_y1)) {
        static uint16_t under[DWIDTH];
        uint16_t const *u = glass_under + DWIDTH * (y - FR_Y) + x0;
        map_span(under, u, a, b, 0, !(x0 & 1), false);
        if(bgpic) bg_span(under, u, a, b, x0, y, !(x0 & 1));
        for(int i = a; i < b; i++) if(src[i] == 0x0000 && u[i] != GLASS_SOLID) dst[i] = mix(under[i], dst[i], glass_k);
    }
    if(dim) behind_row(dst, src, x0, y);
    if(p->extras) fb_row(dst, src, x0, y, a, b);
}

/* THEME2: what else than its pixels a row's mapping depends on this frame */
static uint32_t row_context(int y)
{
    uint32_t h = 2166136261u;
#define MIXH(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIXH(FR_X); MIXH(FR_W); MIXH(theme_bar_row(y));
    if(glass_row(y)) MIXH(sum_row(glass_under + DWIDTH * (y - FR_Y)));
    /* V103THEME (each only when it is in play: a frame's cost is per row) */
    if(bar_rule || bar2_rule) MIXH(y == bar0_y1 || y == bar1_y0);
    bool blkrow = blk_on && y >= blkr[1] && y <= blkr[3];
    if(blkrow) { MIXH(blkr[0]); MIXH(blkr[2]); }
    if(popn && (bgpic || blkrow || theme_bar_row(y)))
        for(int k = 0; k < popn; k++)
            if(y >= popr[k][1] && y <= popr[k][3]) { MIXH(popr[k][0]); MIXH(popr[k][2]); }
    if(tab_x0 >= 0 && y >= bar1_y0 && y <= bar1_y1 && y - bar1_y0 < TAB_ROWS) { MIXH(tab_l[y - bar1_y0]); MIXH(tab_r[y - bar1_y0]); MIXH(dimmed); }
    for(int k = 0; k < rawn; k++)
        if(y >= rawr[k][1] && y <= rawr[k][3]) { MIXH(rawr[k][0]); MIXH(rawr[k][2]); }
    if(fb_on()) {
        MIXH(theme_fb_plain); MIXH(edge_row(y));
        for(int k = 0; k < fb_n; k++)
            if(y >= fb_spr[k].y && y < fb_spr[k].y + fb_spr[k].h) {
                MIXH(fb_spr[k].x); MIXH(y - fb_spr[k].y); MIXH(fb_spr[k].w); MIXH(fb_spr[k].c);
                MIXH((uintptr_t)fb_spr[k].rows);
            }
        if(fb_cw && y >= fb_cy && y < fb_cy + fb_ch) { MIXH(fb_cx); MIXH(y - fb_cy); MIXH(fb_cw); }
    }
#undef MIXH
    return h;
}

/* a row's pixels, hashed (FNV-1a over 32-bit words: where a pixel is matters,
   so a mark moving along the row changes it; a rotate-and-xor sum did not see
   a pixel move by 64 columns) */
__attribute__((optimize("O2")))
static uint32_t sum_row(uint16_t const *row)
{
    u32a const *q = (u32a const *)row;
    uint32_t h = 2166136261u;
    /* (V103THEME: six words a turn, the same sum: every row of every frame is summed, so the
       loop's own count pays for the black page's and the popups' checks) */
#if DWIDTH / 2 % 6 == 0
    for(int i = 0; i < DWIDTH / 2; i += 6) {
        h = (h ^ q[i]) * 16777619u;     h = (h ^ q[i + 1]) * 16777619u;
        h = (h ^ q[i + 2]) * 16777619u; h = (h ^ q[i + 3]) * 16777619u;
        h = (h ^ q[i + 4]) * 16777619u; h = (h ^ q[i + 5]) * 16777619u;
    }
#else
    for(int i = 0; i < DWIDTH / 2; i++) h = (h ^ q[i]) * 16777619u;
#endif
    return h;
}

/* The frame into fb, mapped (fb keeps the rows that did not change, mapped
   the last time): only the rows whose pixels or surroundings changed are
   mapped again. Returns how many. On the calculator, VRAM is read through
   the cache (it is drawn through the uncached alias): each line is dropped
   from the cache first (ocbi), so the read is always the memory's */
/* (on the calculator: a VRAM row read through the cache, P1, each line dropped
   from it first, so the read is the memory's; VRAM is drawn through P2) */
static uint16_t const *ptr_p1(uint16_t const *row)
{
#ifndef M2_HOST
    uint32_t ad = (uint32_t)row;
    if((ad >> 29) == 5) {
        ad -= 0x20000000;
        for(uint32_t l = ad & ~31u; l < ad + DWIDTH * 2; l += 32)
            __asm__ volatile("ocbi @%0" :: "r"(l) : "memory");
        row = (uint16_t const *)ad;
    }
#endif
    return row;
}

static uint16_t const *row_p1(int y) { return ptr_p1(gint_vram + DWIDTH * y); }

__attribute__((optimize("O2")))
int theme_present(uint16_t *fb)
{
    static uint8_t dirty[DHEIGHT], tagged[DHEIGHT];
    static uint32_t sm[DHEIGHT];
    int nsel, n = 0, any = 0;
    last_fb = fb;
    frame_bars(&nsel);
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;     /* (the writes before are in memory before the reads) */
#endif
    for(int y = 0; y < DHEIGHT; y++) {
        sm[y] = sum_row(row_p1(y));
        dirty[y] = !row_ok[y] || sm[y] != row_sum[y];
        tagged[y] = 0;
        any |= dirty[y];
    }
    /* the lit boxes no screen told about, in the rows that changed; the rows they
       tag are summed again (their tags are their pixels now) */
    if(any) {
        find_lit(dirty, tagged);
#ifndef M2_HOST
        (void)*(uint16_t volatile *)gint_vram;
#endif
        for(int y = 0; y < DHEIGHT; y++)
            if(tagged[y]) { sm[y] = sum_row(row_p1(y)); dirty[y] = !row_ok[y] || sm[y] != row_sum[y]; }
    }
    if(fb_on()) fb_frame(nsel);
    for(int y = 0; y < DHEIGHT; y++) {
        uint32_t cx = row_context(y);
        if(!dirty[y] && row_ctx[y] == cx) continue;
        theme_row(fb + DWIDTH * y, row_p1(y), 0, DWIDTH, y);
        row_sum[y] = sm[y]; row_ctx[y] = cx; row_ok[y] = true; row_tag[y] = dspn > 0;
        n++;
    }
    return n;
}

/* V200HOLD: the same when only y0-y1, x0-x1 can have changed, a part of a popup's panel (os_update_rows): the other rows are
   not summed, and in these the dimmed screen beside the panel, most of a row's work, is not mapped again */
void theme_present_in(uint16_t *fb, int y0, int y1, int x0, int x1)
{
    uint8_t dirty[DHEIGHT], tagged[DHEIGHT];
    uint32_t sm[DHEIGHT];
    int nsel;
    if(!dimmed || !popn || !in_pop(x0, y0) || !in_pop(x1, y1)) { theme_present(fb); return; }
    x0 &= ~1;
    frame_bars(&nsel);
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;
#endif
    for(int y = 0; y < DHEIGHT; y++) {
        sm[y] = y >= y0 && y <= y1 ? sum_row(row_p1(y)) : row_sum[y];
        dirty[y] = y >= y0 && y <= y1 && (!row_ok[y] || sm[y] != row_sum[y]);
        tagged[y] = 0;
    }
    find_lit(dirty, tagged);
#ifndef M2_HOST
    (void)*(uint16_t volatile *)gint_vram;
#endif
    if(fb_on()) fb_frame(nsel);
    for(int y = 0; y < DHEIGHT; y++) {
        uint32_t cx = row_context(y);
        bool whole = !row_ok[y] || row_ctx[y] != cx;
        if(!whole && !dirty[y] && !tagged[y]) continue;
        if(whole) { theme_row(fb + DWIDTH * y, row_p1(y), 0, DWIDTH, y); row_tag[y] = dspn > 0; }
        else theme_row(fb + DWIDTH * y + x0, row_p1(y) + x0, x0, x1 - x0 + 1, y);
        row_sum[y] = tagged[y] || !row_ok[y] ? sum_row(row_p1(y)) : sm[y];
        row_ctx[y] = cx; row_ok[y] = true;
    }
}

//--- Drawing ---------------------------------------------------------------------

uint16_t theme_dim_colour(void)
{
    return theme_cur ? TH_T_DIM : OS_BLACK;
}

uint16_t theme_ink_colour(void)
{
    return theme_cur ? TH_T_INK : OS_BLACK;
}

uint16_t theme_grid_colour(void)
{
    return theme_cur ? TH_T_GRID : 0x07ff;
}

//--- The display (calculator only: the simulator maps in its dump) ----------------

#ifndef M2_HOST
#include <gint/drivers/r61524.h>
#include <gint/dma.h>
#include <gint/kmalloc.h>
#include <string.h>

#include "offfx.h"
#include "caret.h"
#include "cable.h"
void __real_dupdate(void);
void __real_cg_update_rect(int x0, int y0, int x1, int y1);

/* The frame goes out 8 rows at a time: one strip is mapped while the DMA
   sends the other. The DMA reads physical RAM, so the strips come from the
   arena gint takes its VRAM from (_ostk) and are used through the uncached
   P2 alias, as gint uses its VRAM (a static buffer is in the add-in's
   TLB-mapped RAM, which the DMA cannot read). No room there: the pixels go
   to the display by the CPU, a row at a time. */
#define STRIP 8
static uint16_t *strip[2];
static int strips;                  /* 0 not tried, 1 there, -1 none */
static uint16_t rowbuf[DWIDTH] __attribute__((aligned(4)));     /* the CPU's row (cg_update_rect, no strips) */

static bool get_strips(void)
{
    if(strips) return strips > 0;
    strips = -1;
    char const *arena = kmalloc_get_arena("_ostk") ? "_ostk" : NULL;
    uint32_t r = (uint32_t)kmalloc(2 * DWIDTH * STRIP * 2 + 32, arena);
    if(!r) return false;
    if(r < 0x80000000u || r >= 0xc0000000u) { kfree((void *)r); return false; }
    r = (((r + 31) & ~31u) & 0x1fffffff) | 0xa0000000;
    strip[0] = (uint16_t *)r;
    strip[1] = strip[0] + DWIDTH * STRIP;
    strips = 1;
    return true;
}

/* THEME2: the whole frame, mapped, in one buffer, sent by one DMA as Light's
   dupdate sends VRAM: the panel gets the frame at Light's speed, all at once
   (theme1's 8-row strips, mapped while the DMA sent the strip before, made the
   panel change top to bottom slowly enough to see: Femboy's "sweep"). Only the
   rows that changed are mapped again (theme_present). From the loader's free
   RAM (_ld1) or the default arena, physical (the DMA reads it), uncached P2. */
static uint16_t *fbuf;
static void *fbuf_block;            /* (as kmalloc gave it) */
static int fbufs;                   /* 0 not tried, 1 there, -1 none */

static bool get_fbuf(void)
{
    if(fbufs) return fbufs > 0;
    fbufs = -1;
    char const *arena = kmalloc_get_arena("_ld1") ? "_ld1" : NULL;
    uint32_t r = (uint32_t)kmalloc(DWIDTH * DHEIGHT * 2 + 32, arena);
    if(!r && arena) r = (uint32_t)kmalloc(DWIDTH * DHEIGHT * 2 + 32, NULL);
    if(!r) return false;
    if(r < 0x80000000u || r >= 0xc0000000u) { kfree((void *)r); return false; }
    /* V101FIX (Sayer, 18 Dec: Dark's HOME showed stray lines on the calculator, not in the
       simulator nor cgemu, which has no cache): the arena's RAM was used before through the
       cache (lib/files.c's P1 bounce buffers, lib/tlb's tables), and a dirty line of that use
       still in the operand cache would be written back over the frame, which is drawn through
       P2 past the cache, whenever the cache next drops it: 16 pixels of an old frame, kept by
       every row that does not change. The block's lines are written back and dropped now,
       before the frame is drawn into it. */
    uint32_t p1 = (r & 0x1fffffffu) | 0x80000000u;
    for(uint32_t l = p1 & ~31u; l < p1 + DWIDTH * DHEIGHT * 2 + 32; l += 32)
        __asm__ volatile("ocbp @%0" :: "r"(l) : "memory");
    fbuf_block = (void *)r;
    r = (((r + 31) & ~31u) & 0x1fffffff) | 0xa0000000;
    fbuf = (uint16_t *)r;
    fbufs = 1;
    theme_dirty(0, DHEIGHT - 1);
    return true;
}

/* animstep.c's way to the panel. The step's picture: P1, the DMA driver writes the cache back */
static void *step_block;
uint16_t *pan_alloc(void)
{
    uint32_t r = (uint32_t)(step_block = kmalloc(DWIDTH * DHEIGHT * 2 + 32, kmalloc_get_arena("_ld1") ? "_ld1" : NULL));
    if(!r) return NULL;
    if(r < 0x80000000u || r >= 0xc0000000u) { kfree(step_block); step_block = NULL; return NULL; }
    return (uint16_t *)((((r + 31) & ~31u) & 0x1fffffff) | 0x80000000);
}
void pan_wait(void) { dma_transfer_wait(0); }
void pan_free(uint16_t *step)
{
    (void)step;
    dma_transfer_wait(0);
    kfree(step_block);
    step_block = NULL;
}
void pan_rows(uint16_t const *step, int y, int rows)
{
    if(!off_panel_take()) return;
    cg_panel_send(step, y, rows, false);
    off_panel_give();
}
/* A box by the CPU. Nothing of ours reaches the panel between pan_begin and pan_end but this; false from off_panel_take (the power-off has
   the panel): the pixels are dropped */
static bool anim_mine;
void pan_begin(int x0, int y0, int x1, int y1)
{
    anim_mine = off_panel_take();
    if(!anim_mine) return;
    dma_transfer_wait(0);
    int w = x1 - x0 + 1;
    cg_panel_wait(y0, y1, 60 * w, 400 * w + 8000);
    r61524_start_frame(x0, x1, y0, y1);
}
__attribute__((optimize("O2")))
void pan_put(uint16_t const *s, int n)
{
    volatile uint16_t *lcd = (void *)0xb4000000;
    if(!anim_mine) return;
    for(; n >= 4; n -= 4, s += 4) { *lcd = s[0]; *lcd = s[1]; *lcd = s[2]; *lcd = s[3]; }
    while(n-- > 0) *lcd = *s++;
}
void pan_end(void)
{
    if(anim_mine) off_panel_give();
    anim_mine = false;
}
/* (rows read through the cache, as theme_present's) */
uint16_t const *anim_row(uint16_t const *f, int y) { return ptr_p1(f + DWIDTH * y); }
/* Steps are done long before the next one shows: one a refresh, the keys looked at meanwhile (V200TEAR: it was one every 8 ms) */
void anim_step(char const *what, int dx, int dy)
{
    static uint32_t last;
    (void)what; (void)dx; (void)dy;
    int left;
    anim_show();
    while((left = ANIM_STEP_MS - (int)(cg_ms() - last)) > 0 && !key_fresh_down()) if(left > 1) cg_nap(left - 1, 2);     /* V200POWER: asleep, but for the last ms (cg_ms rounds down) */
    last = cg_ms();
}
__attribute__((noinline))
void anim_until(char const *what, int dx, int dy, uint32_t t)
{
    bool held = key_repeat_left() >= 0;
    (void)what; (void)dx; (void)dy;
    int left;
    anim_show();
    while(1) {
        if(key_fresh_down() || (held && key_repeat_left() < 0)) return;
        if((left = (int)(t - cg_ms())) <= 0) return;
        if(left > 1) cg_nap(left - 1, 2);
    }
}

/* ... and the frame kept for the next one's animation while it is on its way to the panel */
static void send_keep(uint16_t const *f)
{
    if(!anim_on() || !off_panel_take()) return;
    cg_panel_send(f, 0, DHEIGHT, false);
    anim_keep(f);
    dma_transfer_wait(0);
    off_panel_give();
}

static void send_frame(void)
{
    if(!off_panel_take()) return;
    if(theme_cur) cg_panel_send(fbuf, 0, DHEIGHT, false);
    else __real_dupdate();
    off_panel_give();
}

/* V200SNAP: before an off, the frame mapped (true: theme_show_ready() sends it with one transfer, at ON) */
bool theme_make_ready(void)
{
    batt_frame();
    if(!theme_cur) return true;
    if(!get_fbuf()) return false;
    dma_transfer_wait(0);
    theme_present(fbuf);
    return true;
}
void theme_show_ready(void) { send_frame(); }
void panel_done(void) { dma_transfer_wait(0); }     /* V200CARET */
uint16_t const *theme_ready_frame(void) { return theme_cur ? fbuf : gint_vram; }

/* the frame sent last, again; from an interrupt too (it waits for nothing but a transfer under way) */
void theme_show_last(void)
{
    r61524_display(theme_cur && fbufs > 0 ? fbuf : gint_vram, 0, DHEIGHT, R61524_DMA);
}

/* V200EQFAST: the loading bar straight to the panel: only its own rows (busy.c) */
uint16_t const *theme_panel_now(void) { return theme_cur ? fbuf : NULL; }
bool theme_panel_rows(int x0, int x1, int y0, int y1, uint16_t const *px)
{
    if(!off_panel_take()) return false;
    dma_transfer_wait(0);
    r61524_start_frame(x0, x1, y0, y1);
    volatile uint16_t *lcd = (void *)0xb4000000;
    for(int y = y0; y <= y1; y++, px += DWIDTH) {
        for(int x = x0; x <= x1; x++) *lcd = px[x];
        anim_keep_box(x0, y, x1, y, px + x0, 0);
    }
    off_panel_give();
    return true;
}

/* V200CASIOLINK: Screen Receiver (lib/cable.c) hears of every new picture, from the three ways to the panel below */
static void frame_out(void);
static uint16_t *bar_frame;     /* V200EQFAST: the loading bar is in this frame until it is sent (busy.c) */
void __wrap_dupdate(void)
{
    bar_frame = NULL;
    frame_out();
    cg_screen_drawn();
    if(bar_frame) { dma_transfer_wait(0); work_bar_out(bar_frame, true); bar_frame = NULL; }
}

__attribute__((optimize("O2")))
static void frame_out(void)
{
    if(work_leaving) return;    /* V200STOP: on the way back from stopped work */
    caret_restore();
    if(st_on) return;
    batt_frame();               /* BAT2: the battery icon of the level last read */
    if(!theme_cur || get_fbuf()) {
        uint16_t const *f = theme_cur ? fbuf : gint_vram;
        if(theme_cur) { dma_transfer_wait(0); theme_present(fbuf); }        /* (the frame before may still be read) */
        if(work_bar_in((uint16_t *)f)) { bar_frame = (uint16_t *)f; if(theme_cur) theme_dirty(FR_Y + 20, FR_Y + 22); }
        if(start_due) start_play(f);        /* V200ANIM: Start-up: the first screen out of the black */
        caret_frame((uint16_t *)f);         /* V200CARET: the cursor where it was: the key wait moves it (caret.c) */
        /* V110MYTHEME, V200ANIM: menuanim.c. A key cut the selector's glide short: the panel keeps it there */
        int r = anim_frame(f, 0, DHEIGHT - 1);
        if(r == ANIM_CUT) { caret_restore(); caret_frame(NULL); anim_keep(f); }
        else if(r == ANIM_DONE) return;
        else if(r == ANIM_LATER) send_frame();
        else if(anim_on()) send_keep(f);
        else { anim_keep(f); send_frame(); }
        return;
    }
    if(!off_panel_take()) return;
    caret_frame(NULL);
    theme_frame();
    if(get_strips()) {
        for(int y = 0, k = 0; y < DHEIGHT; y += STRIP, k ^= 1) {
            uint16_t *s = strip[k];
            for(int r = 0; r < STRIP; r++)
                theme_row(s + DWIDTH * r, gint_vram + DWIDTH * (y + r), 0, DWIDTH, y + r);
            /* r61524_display reads from vram + y rows (that is the strip); it waits
               for the strip before, so this one is mapped while that one is sent */
            r61524_display(s - DWIDTH * y, y, STRIP, R61524_DMA);
        }
        dma_transfer_wait(0);
        off_panel_give();
        return;
    }
    dma_transfer_wait(0);
    r61524_start_frame(0, DWIDTH - 1, 0, DHEIGHT - 1);
    volatile uint16_t *lcd = (void *)0xb4000000;
    for(int y = 0; y < DHEIGHT; y++) {
        theme_row(rowbuf, gint_vram + DWIDTH * y, 0, DWIDTH, y);
        for(int x = 0; x < DWIDTH; x++) *lcd = rowbuf[x];
    }
    off_panel_give();
}

/* V200HOLD: os.h: whole blocks of 8 rows (the DMA sends 32 bytes at a time: 4 rows are 99 of them) */
__attribute__((optimize("O2")))
static void rows_out(int y0, int y1, int x0, int x1)
{
    if(st_on) return;           /* V200SELFTEST: the panel has the self-test's own page (frame_out and rect_out too) */
    if((theme_cur && !get_fbuf()) || start_due || !anim_rows_ok() || caret_away()) { frame_out(); return; }
    uint16_t *f = theme_cur ? fbuf : gint_vram;
    if(theme_cur) { dma_transfer_wait(0); theme_present_in(fbuf, y0, y1, x0, x1); }
    caret_frame_part(f, y0, y1, x0, x1);        /* V200CARET: a search's line is typed in its rows */
    int r = anim_frame(f, y0 < 0 ? 0 : y0, y1 > DHEIGHT - 1 ? DHEIGHT - 1 : y1);     /* (V200GLIDE: a held key's glide) */
    if(r == ANIM_DONE) return;
    if(r == ANIM_CUT) { caret_restore(); caret_frame(NULL); anim_keep(f); return; }
    y0 = y0 < 0 ? 0 : y0 & ~7;
    y1 = y1 > DHEIGHT - 1 ? DHEIGHT - 1 : y1 | 7;
    if(y1 < y0) return;
    if(anim_on()) for(int y = y0; y <= y1; y++) anim_keep_box(0, y, DWIDTH - 1, y, anim_row(f, y), 0);
    if(!off_panel_take()) return;
    cg_panel_send(f, y0, y1 - y0 + 1, false);          /* (theme_present waits for it) */
    off_panel_give();
}

void os_update_rows(int y0, int y1, int x0, int x1)
{
    rows_out(y0, y1, x0, x1);
    cg_screen_drawn();
}

/* V110FIXES: a row of the panel as it is, for cg100-remote's screenshot (lib/remote.c): it sent VRAM, so
   a dark theme came out as Casio's light page */
void cg_remote_row(uint16_t *dst, int y)
{
    if(theme_cur) theme_row(dst, gint_vram + DWIDTH * y, 0, DWIDTH, y);
    else memcpy(dst, gint_vram + DWIDTH * y, DWIDTH * 2);
}

extern bool m2_blinking;
static void rect_out(int x0, int y0, int x1, int y1);
void __wrap_cg_update_rect(int x0, int y0, int x1, int y1)
{
    rect_out(x0, y0, x1, y1);
    if(!m2_blinking) cg_screen_drawn();
}

__attribute__((optimize("O2")))
static void rect_out(int x0, int y0, int x1, int y1)
{
    if(st_on) return;
    batt_frame();               /* BAT2: as dupdate (a status bar sent on its own) */
    if(!theme_cur) {
        if(!off_panel_take()) return;
        __real_cg_update_rect(x0, y0, x1, y1);
        off_panel_give();
        if(anim_on() || step_block) {
            if(x0 < 0) x0 = 0;
            if(y0 < 0) y0 = 0;
            if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
            if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
            if(x1 >= x0) for(int y = y0; y <= y1; y++) {
                anim_note(x0, y, x1 - x0 + 1, gint_vram + DWIDTH * y + x0);
                anim_keep_box(x0, y, x1, y, gint_vram + DWIDTH * y + x0, 0);
            }
        }
        return;
    }
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    /* FEMBOY: the cursor's heart is two columns wider on each side than its box */
    if(fb_hearts()) {
        fb_cursor();
        x0 -= 2;
        x1 += 2;
        if(x0 < 0) x0 = 0;
        if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    }
    if(x1 < x0 || y1 < y0) return;
    /* THEME2: these rows on the panel are no longer the mapped frame's: mapped again next frame */
    theme_dirty(y0, y1);
    /* (the bars found by the last dupdate stay) */
    if(!off_panel_take()) return;
    dma_transfer_wait(0);
    int w = x1 - x0 + 1;
    cg_panel_wait(y0, y1, 60 * w, 600 * w + 30000);         /* V200TEAR */
    r61524_start_frame(x0, x1, y0, y1);
    volatile uint16_t *lcd = (void *)0xb4000000;
    for(int y = y0; y <= y1; y++) {
        theme_row(rowbuf, gint_vram + DWIDTH * y + x0, x0, x1 - x0 + 1, y);
        anim_note(x0, y, w, rowbuf);
        for(int x = 0; x <= x1 - x0; x++) *lcd = rowbuf[x];
        anim_keep_box(x0, y, x1, y, rowbuf, 0);         /* V200ANIM */
    }
    off_panel_give();
}
#endif
