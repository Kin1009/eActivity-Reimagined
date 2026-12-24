/* CGOS: Casio's fonts, read from the OS image in flash (OS 02.20).

   Proportional fonts: a glyph block and an index of 256 entries
   (offset16, width16), big-endian; (0, 0) = no glyph. A glyph is `rows`
   rows of 1 byte (width <= 8) or 2 bytes (wider), leftmost pixel in the
   MSB. The width is also the advance.

   OSF_MATH: fixed cells of 24 rows x 3 bytes (72 bytes) at 0x8049b184 + 72 n,
   drawn with column 0 at the pen and row 0 at the top of the 24 px line;
   advance 18 px. The cell for a Casio code comes from the OS's own lookup
   (0x80076558): one-byte codes 0x00-0xD8 are cells 0-216; two-byte codes
   are first cell + second byte, with E7 -> 218, E6 -> 394, E5 -> 649,
   7F -> 903 (found and checked by the glyph survey, osdata/glyphs/REPORT.md).

   Offsets found in the OS image and checked pixel for pixel against the
   emulator: see ~/dev/cg100/CG100-KNOWLEDGE.md (laptop). */
#include "osfont.h"
#include "lang.h"
#include "cost.h"
#include <gint/display.h>
#include <stddef.h>
#include <string.h>

/* V200LANG: here, with nothing in the other language, for the test programs that link the fonts and not lang.c */
uint8_t lang_cur = LANG_EN, lang_page = LANG_APP;
bool lang_last;
__attribute__((weak)) char const *lang_find(char const *s) { return s; }
__attribute__((weak)) void lang_picture(int x, int y, bopti_image_t const *img, int left, int top, int w, int h)
{
    (void)x; (void)y; (void)img; (void)left; (void)top; (void)w; (void)h;
}

typedef struct { uint32_t data, index; uint8_t rows; } propfont_t;

static propfont_t const fonts[] = {
    [OSF_MENU]   = { 0x804b4e1c, 0x804b6040, 18 },
    [OSF_BOLD]   = { 0x804baac8, 0x804bb2f0, 18 },
    [OSF_SMALL]  = { 0x804bb718, 0x804bbbb2, 11 },
    [OSF_SERIF]  = { 0x804bccc6, 0x804bd2c0, 11 },
    [OSF_NARROW] = { 0x804bd75c, 0x804bde7c, 16 },
};

/* Two-byte codes in the menu font: lead byte -> the page's own font */
static propfont_t const pages[] = {
    { 0x804b6956, 0x804b8606, 18 },   /* E5 */
    { 0x804b8a06, 0x804ba6c8, 18 },   /* E6 */
    { 0x804baac8, 0x804bb2f0, 18 },   /* E7 */
    { 0x804b6440, 0x804b6506, 18 },   /* 7F */
};

/* V200LANG: the condensed font's accented letters: capitals, small letters (the OS's own choice, 0x801e69a2) */
static propfont_t const narrow_pages[] = {
    { 0x804be27c, 0x804be56c, 16 },   /* E5 */
    { 0x804be96c, 0x804bebec, 16 },   /* E6 */
};

static propfont_t const *page_of(unsigned char lead)
{
    switch(lead) {
    case 0xE5: return &pages[0];
    case 0xE6: return &pages[1];
    case 0xE7: return &pages[2];
    case 0x7F: return &pages[3];
    default:   return NULL;
    }
}

#define MATH_BASE  0x8049b184u
#define MATH_ADV   18

#ifdef M2_HOST
extern uint8_t const *m2_os;      /* simulator: the OS image, file offset = address - 0x80000000 */
#define OS_AT(a) (m2_os + ((a) - 0x80000000u))
#else
#define OS_AT(a) ((uint8_t const *)(a))
#endif

/* OS 02.00 (model 875; Critor's Graph Math+, 6 Dec: big text was garbage).
   Checked byte for byte against os-2.00-cu-875.bin: the font block
   0x8049b184-0x804be27c (math cells, math2d's small cells, the proportional
   fonts; the narrow one's index ends there, its a-z past 0x804be000)
   is 472056 bytes lower, the string block 0x801a1e00-0x801a6000 (catalog.c,
   dist.c) 366584 lower. Any other version: as 02.20. */
static int rom_ver = -1;          /* 0: 02.20 addresses, 1: 02.00 */
uint32_t os_rom(uint32_t a)
{
    if(rom_ver < 0) rom_ver = !memcmp(OS_AT(0x80020020u), "02.00.0000", 10);
    if(!rom_ver) return a;
    if(a >= 0x8049b184u && a < 0x804bf000u) return a - 472056u;
    if(a >= 0x801a1e00u && a < 0x801a6000u) return a - 366584u;
    return a;
}

static inline uint8_t rd8(uint32_t a) { return *OS_AT(os_rom(a)); }

static void plot(int x, int y, uint16_t color)
{
    if((unsigned)x < DWIDTH && (unsigned)y < DHEIGHT)
        gint_vram[DWIDTH * y + x] = color;
}

static int prop_char(int x, int y, propfont_t const *f, unsigned c, uint16_t color, int draw)
{
    COST(draw ? COST_GLYPH : COST_MEASURE);
    uint32_t e = f->index + 4 * (c & 0xff);
    int off = (rd8(e) << 8) | rd8(e + 1);
    int w = (rd8(e + 2) << 8) | rd8(e + 3);
    if(!w)
        return 0;
    if(draw) {
        /* OPT1: the glyph's bytes found once (one block of the font: os_rom), each row walked only up
           to its last set bit (bits past the width are never drawn, as before) */
        int bpr = (w <= 8) ? 1 : w <= 16 ? 2 : 3;      /* V110G3D: the ring with a chevron is 17 wide */
        uint8_t const *g = OS_AT(os_rom(f->data + off));
        unsigned top = 1u << (8 * bpr - 1), keep = (1u << (8 * bpr)) - 1;
        unsigned mask = w >= 8 * bpr ? keep : keep & ~((1u << (8 * bpr - w)) - 1);
        for(int r = 0; r < f->rows; r++, g += bpr) {
            unsigned bits = bpr == 2 ? (g[0] << 8) | g[1] : bpr == 3 ? (g[0] << 16) | (g[1] << 8) | g[2] : g[0];
            bits &= mask;
            for(int i = 0; bits; i++, bits = (bits << 1) & keep)
                if(bits & top)
                    plot(x + i, y + r, color);
        }
    }
    return w;
}

/* Cell of a Casio character at s; *len gets its byte length. -1 if none. */
int math_cell(unsigned char const *s, int *len)
{
    static struct { uint8_t lead; uint8_t last; int16_t first; } const pages[] = {
        { 0xE7, 0xAF, 218 }, { 0xE6, 0xFE, 394 }, { 0xE5, 0xFD, 649 }, { 0x7F, 0xC7, 903 },
    };
    for(unsigned i = 0; i < sizeof pages / sizeof *pages; i++)
        if(s[0] == pages[i].lead) {
            *len = 2;
            return (s[1] <= pages[i].last) ? pages[i].first + s[1] : -1;
        }
    *len = 1;
    return (s[0] <= 0xD8) ? s[0] : -1;
}

static void math_char(int x, int y, int cell, uint16_t color)
{
    COST(COST_GLYPH);
    if(cell < 0)
        return;
    uint8_t const *g = OS_AT(os_rom(MATH_BASE + 72 * cell));      /* OPT1: as prop_char */
    for(int r = 0; r < 24; r++, g += 3) {
        uint32_t bits = (g[0] << 16) | (g[1] << 8) | g[2];
        for(int i = 0; bits; i++, bits = (bits << 1) & 0xffffff)
            if(bits & 0x800000)
                plot(x + i, y + r, color);
    }
}

/* V110FILES: OSF_LARGE: a maths cell's inked columns (lo, the first; the width, 0 for an empty cell) */
static int cell_ink(int cell, int *lo)
{
    if(cell < 0) { *lo = 0; return 0; }
    uint8_t const *g = OS_AT(os_rom(MATH_BASE + 72 * cell));
    uint32_t all = 0;
    for(int r = 0; r < 24; r++, g += 3) all |= (g[0] << 16) | (g[1] << 8) | g[2];
    if(!all) { *lo = 0; return 0; }
    int a = 0, b = 23;
    while(!(all & (0x800000u >> a))) a++;
    while(!(all & (0x800000u >> b))) b--;
    *lo = a;
    return b - a + 1;
}

/* V200LANG: the small, bold and serif fonts have no accented letters (the OS writes its languages in none of them):
   the plain letter, with its accent over it where the letter leaves room, else in the row above */
static int accented(int x, int y, propfont_t const *f, bool capital, int code, uint16_t color, int draw)
{
    static char const base[] = " AAAAAAACEEEEIIIIINOOOOOOUUUU";       /* 01 to 1C; the accent by its place in the five */
    /*                          grave acute circumflex tilde dieresis ring cedilla */
    static uint8_t const mark[] = " 0123456" "6" "0124" "0124" "\0" "3" "012345" "0124";
    static uint8_t const bits[7][2] = { { 4, 2 }, { 1, 2 }, { 2, 5 }, { 5, 10 }, { 0, 5 }, { 2, 2 }, { 2, 4 } };
    int c = code == 0x1F ? 's' : code == 0x20 ? 'Y' : code == 0x25 ? 'O' : code <= 0x1C ? base[code] : ' ';
    if(!capital && c >= 'A' && c <= 'Z') c += 32;
    int w = prop_char(x, y, f, (unsigned)c, color, draw), m = code <= 0x1C ? mark[code] - '0' : -1;
    if(!draw || m < 0 || m > 6 || w < 3) return w;
    int top = f->rows == 11 ? (capital ? -2 : 1) : (capital ? 1 : 3), at = x + (w - 4) / 2;
    if(m == 6) top = f->rows - (f->rows == 11 ? 1 : 3);
    for(int r = 0; r < 2; r++) for(int i = 0; i < 4; i++)
        if(bits[m][r] >> (m == 3 ? 3 - i : 2 - i < 0 ? 31 : 2 - i) & 1) plot(at + i, y + top + r, color);
    return w;
}

static int run(int x, int y, osfont_t font, uint16_t color, char const *s, int draw)
{
    if(font == OSF_LARGE) {
        while(*s) {
            int len, lo, cell = math_cell((unsigned char const *)s, &len);
            int w = cell_ink(cell, &lo);
            if(draw && w) math_char(x - lo, y, cell, color);
            x += w ? w + 2 : 7;         /* (a space: as wide as the menu font's, scaled) */
            s += len;
        }
        return x - 2;
    }
    if(font == OSF_MATH) {
        while(*s) {
            int len, cell = math_cell((unsigned char const *)s, &len);
            if(draw)
                math_char(x, y, cell, color);
            x += MATH_ADV;
            s += len;
        }
        return x;
    }
    propfont_t const *f = &fonts[font];
    for(; *s; s++) {
        propfont_t const *pg = (font == OSF_MENU) ? page_of((unsigned char)*s) : NULL;
        if(font != OSF_MENU && ((unsigned char)*s == 0xE5 || (unsigned char)*s == 0xE6) && s[1] >= 1 && s[1] <= 0x25) {
            if(font == OSF_NARROW) pg = &narrow_pages[(unsigned char)*s - 0xE5];
            else { bool upper = (unsigned char)*s++ == 0xE5; x += accented(x, y, f, upper, *s, color, draw); continue; }
        }
        if(pg == &pages[3] && (unsigned char)s[1] == 0x53) {
            /* PFIX2: infinity (7F 53): the menu font's 7F page stops before it; drawn here */
            static uint16_t const inf[6] = { 0x306, 0x489, 0x451, 0x451, 0x489, 0x306 };
            for(int r = 0; draw && r < 6; r++) for(int i = 0; i < 11; i++)
                if((inf[r] >> (10 - i)) & 1) plot(x + i, y + 7 + r, color);
            x += 13;
            s++;
            continue;
        }
        if(pg && s[1]) { s++; x += prop_char(x, y, pg, (unsigned char)*s, color, draw); }
        else x += prop_char(x, y, f, (unsigned char)*s, color, draw);
    }
    return x;
}

#ifdef M2_HOST
__attribute__((weak)) void sim_lang_log(int x, int y, int font, char const *en, char const *t);     /* sim.c: SIM_LANGLOG */
__attribute__((weak)) void sim_raw_log(int x, int y, int font, char const *str);        /* sim.c: SIM_TEXTLOG */
#endif
int os_text(int x, int y, osfont_t font, uint16_t color, char const *str)
{
    char const *t = TR(str);
#ifdef M2_HOST
    if(sim_lang_log) sim_lang_log(x, y, font, str, t);
#endif
    return run(x, y, font, color, t, 1);
}

int os_text_width(osfont_t font, char const *str)
{
    return run(0, 0, font, 0, TR(str), 0);
}

int os_text_raw(int x, int y, osfont_t font, uint16_t color, char const *str)
{
#ifdef M2_HOST
    if(sim_raw_log) sim_raw_log(x, y, font, str);
#endif
    return run(x, y, font, color, str, 1);
}

int os_text_raw_width(osfont_t font, char const *str)
{
    return run(0, 0, font, 0, str, 0);
}

int os_text_height(osfont_t font)
{
    return (font == OSF_MATH || font == OSF_LARGE) ? 24 : fonts[font].rows;
}
