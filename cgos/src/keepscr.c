/* V200SNAP: the last screen, kept in RAM over a long off.

   After more than an hour the OS starts again at ON, and CG100+ with it: black until the app had drawn, 0.2 s of the
   0.9. The frame is packed here just before an off, in the part of the loader's 64 KiB that nothing uses: 0x8C7F4000
   (its code, data and bss end before that) up to the error log's RAM (elog.c says how that place was found, and that
   the OS's start leaves it alone). No heap has it. Used through P2 (no cache); magic, length and a checksum say
   whether it is ours and whole, so where the RAM does not last there is black, as before. */
#include "os.h"
#include "keepscr.h"
#include "elog.h"
#include "offstyle.h"
#include <string.h>

#define KEEP_ADDR 0x8C7F4000u
#define KEEP_SIZE (0x8C7FE000u - KEEP_ADDR)
#define MAGIC 0x43555343u               /* "CUSC" */

/* Words: 2 bits what (0 as they are, 1 one colour, 2 as the row above) and 14 bits how many pixels, then the pixels
   or the colour. The checksum is over the words. */
#define COUNT_MAX 0x3fff

static int same_up(uint16_t const *px, int i, int n, int w)
{
    if(i < w) return 0;
    int k = 0;
    while(i + k < n && k < COUNT_MAX && px[i + k] == px[i + k - w]) k++;
    return k;
}
static int same_run(uint16_t const *px, int i, int n)
{
    int k = 1;
    while(i + k < n && k < COUNT_MAX && px[i + k] == px[i]) k++;
    return k;
}

int keep_pack(uint16_t const *px, int w, int h, uint16_t *out, int max, uint32_t *sum)
{
    int n = w * h, o = 0, lit = -1;     /* lit: where the open row of plain pixels began in out */
    uint32_t s = 0;
    for(int i = 0; i < n; ) {
        int up = same_up(px, i, n, w), run = up >= 3 ? 0 : same_run(px, i, n);
        if(o + 3 > max) return 0;
        if(up >= 3 || run >= 3) {
            lit = -1;
            if(up >= 3) { out[o++] = (uint16_t)(2 << 14 | up); i += up; }
            else { out[o++] = (uint16_t)(1 << 14 | run); out[o++] = px[i]; i += run; }
            continue;
        }
        if(lit < 0 || out[lit] == COUNT_MAX) { lit = o; out[o++] = 0; }
        out[lit]++;
        out[o++] = px[i++];
    }
    for(int i = 0; i < o; i++) s = (s << 1 | s >> 31) ^ out[i];
    *sum = s;
    return o;
}

bool keep_unpack(uint16_t const *in, int n, uint16_t *px, int w, int h)
{
    int all = w * h, i = 0;
    for(int o = 0; o < n; ) {
        int what = in[o] >> 14, k = in[o] & COUNT_MAX;
        o++;
        if(!k || k > all - i) return false;
        if(what == 0) {
            if(k > n - o) return false;
            while(k--) px[i++] = in[o++];
        }
        else if(what == 1) {
            if(o >= n) return false;
            uint16_t c = in[o++];
            while(k--) px[i++] = c;
        }
        else if(what == 2) {
            if(i < w) return false;
            for(; k; k--, i++) px[i] = px[i - w];
        }
        else return false;
    }
    return i == all;
}

#ifdef M2_HOST
void keep_screen(uint16_t const *frame, int place) { (void)frame; (void)place; }
void keep_forget(void) {}
bool keep_show(int *place) { (void)place; return false; }
#else
#include <gint/display.h>
extern uint32_t *gint_load_info;        /* gint: the loader's tag/value list */
void __real_dupdate(void);

typedef struct {
    uint32_t magic, words, sum, place;
    uint16_t d[(KEEP_SIZE - 16) / 2];
} keep_t;

void *keep_spare(int size) { return elog_ram() && size <= (int)KEEP_SIZE ? (void *)(KEEP_ADDR | 0x20000000u) : NULL; }
static keep_t *room(void) { return elog_ram() ? (keep_t *)(KEEP_ADDR | 0x20000000u) : NULL; }

void keep_forget(void)
{
    keep_t *k = room();
    if(k) k->magic = 0;
}

void keep_screen(uint16_t const *frame, int place)
{
    keep_t *k = room();
    if(!k) return;
    uint32_t sum;
    k->magic = 0;
    int n = keep_pack(frame, DWIDTH, DHEIGHT, k->d, (int)(sizeof k->d / 2), &sum);
    if(!n) return;
    k->words = n;
    k->sum = sum + (uint32_t)place;
    k->place = (uint32_t)place;
    k->magic = MAGIC;
}

bool keep_show(int *place)
{
    keep_t *k = room();
    if(!k || k->magic != MAGIC) return false;
    k->magic = 0;                       /* once */
    uint32_t n = k->words, s = 0;
    if(!n || n > sizeof k->d / 2) return false;
    for(uint32_t i = 0; i < n; i++) s = (s << 1 | s >> 31) ^ k->d[i];
    if(s + k->place != k->sum || !keep_unpack(k->d, (int)n, gint_vram, DWIDTH, DHEIGHT)) return false;
    *place = (int)k->place;
    if(start_anim_on()) start_play(gint_vram);     /* V200ANIM: out of the black */
    __real_dupdate();                   /* (in the theme's colours already) */
    return true;
}
#endif
