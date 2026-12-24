/* V110COLOUR: 18-bit colour (cg.h, "18-bit colour"). In lib/opt: these files are linked only into an add-in that
   calls them (cg100.cmake puts them in an archive), every other add-in is the same as without them.

   The panel (REPORT-v110colour.md): the fx-CG100's answers 50 or 82 at 0xDA and takes MIPI DCS commands. Command 0x3A
   says how the pixels written after it are read: 5 = 16 bits (what the OS's own start-up sends, 0x8007416C), 6 = 18
   bits, 2 pixels in 3 bus writes: R1 G1, B1 R2, G2 B2, each part in the top 6 bits of its byte. So a buffer of R, G, B
   bytes goes out by DMA as it is. The command changes nothing on the screen by itself.

   Safety: the format is 18-bit only inside band(), with every interrupt masked, for a few rows at a time, and it is
   the OS's again before the interrupts are back. Nothing else can run in between: no OS call, popup, timer, kill
   chord, power key or remote screenshot, so none has to know about it. RESTART runs the OS's own panel start-up. */
#include "../cg.h"

#include <gint/cpu.h>
#include <gint/defs/util.h>
#include <gint/dma.h>
#include <gint/drivers/r61524.h>
#include <gint/kmalloc.h>
#include <string.h>

#define PORT ((volatile uint16_t *)0xb4000000)
#define RS   (*(volatile uint8_t *)0xa405013c)        /* bit 4: 0 a command, 1 data */
#define CHCR0 (*(volatile uint32_t *)0xfe00802c)      /* DMA channel 0, bit 0: running */
#define FORMAT_OS 0x05
#define FORMAT_18 0x06
#define ROW (DWIDTH * 3)
#define BAND 32     /* rows sent with the interrupts masked: a seventh of a frame */

uint8_t *cg_colour18_vram;
static void *block;                 /* as kmalloc gave it */
static cg_colour18_info_t info;
static volatile bool in_band;

static void command(uint16_t c)
{
    RS &= (uint8_t)~0x10;
    synco();
    *PORT = c;
    synco();
    RS |= 0x10;
    synco();
}
static void format(uint16_t f)
{
    command(0x3a);
    *PORT = f;
    synco();
}
static uint16_t read_back(uint16_t c)
{
    command(c);
    (void)*PORT;                    /* (a dummy read first, as the OS and gint read 0xDA) */
    return *PORT & 0xff;
}

/* The panel to ourselves: interrupts masked and no transfer running (a dupdate() still sending) */
static void take(void)
{
    while(1) {
        dma_transfer_wait(0);
        cpu_atomic_start();
        if(!(CHCR0 & 1))
            return;
        cpu_atomic_end();
    }
}

cg_colour18_info_t cg_colour18_info(void)
{
    return info;
}

static void probe(void)
{
    take();
    info.panel = read_back(0xda);
    if(info.panel == 50 || info.panel == 82) {
        info.before = read_back(0x0c);
        in_band = true;
        format(FORMAT_18);
        info.set18 = read_back(0x0c);
        format(FORMAT_OS);
        in_band = false;
        info.set16 = read_back(0x0c);
        /* The panel says it did not take one of the two: not on this one. (One that does not answer at 0x0C
           reads the same both times.) */
        info.ok = info.set18 == info.set16
            || ((info.set18 & 7) == FORMAT_18 && (info.set16 & 7) == FORMAT_OS);
    }
    cpu_atomic_end();
}

bool cg_colour18_begin(void)
{
    static char const *const arenas[] = { "_ld1", "_ld2", "_ld3", NULL };
    if(cg_colour18_vram)
        return true;
    for(int i = 0; i < 4 && !block; i++) {
        if(arenas[i] && !kmalloc_get_arena(arenas[i]))
            continue;
        block = kmalloc(ROW * DHEIGHT + 32, arenas[i]);
        /* the DMA needs an address it can turn into a physical one (P1, through the cache; gint's DMA
           writes the cache back first) */
        if(block && ((uintptr_t)block < 0x80000000u || (uintptr_t)block >= 0xa0000000u)) {
            kfree(block);
            block = NULL;
        }
    }
    if(!block)
        return false;
    cg_colour18_vram = (uint8_t *)(((uintptr_t)block + 31) & ~(uintptr_t)31);
    memset(cg_colour18_vram, 0, ROW * DHEIGHT);
    memset(&info, 0, sizeof info);
    probe();
    return true;
}

void cg_colour18_end(void)
{
    if(!cg_colour18_vram)
        return;
    cg_colour18_vram = NULL;
    kfree(block);
    block = NULL;
}

static void band(int y, int rows)
{
    take();
    in_band = true;
    r61524_start_frame(0, DWIDTH - 1, y, y + rows - 1);
    format(FORMAT_18);
    command(0x2c);
    dma_transfer_atomic(0, DMA_32B, ROW * rows / 32, cg_colour18_vram + ROW * y, DMA_INC, (void *)PORT, DMA_FIXED);
    synco();
    format(FORMAT_OS);
    in_band = false;
    cpu_atomic_end();
}

/* A panel without the 18-bit format: the same picture at 16 bits, by the CPU */
static void rows16(int y0, int y1)
{
    dma_transfer_wait(0);
    r61524_start_frame(0, DWIDTH - 1, y0, y1);
    uint8_t const *p = cg_colour18_vram + ROW * y0, *end = cg_colour18_vram + ROW * (y1 + 1);
    for(; p < end; p += 3)
        *PORT = (uint16_t)((p[0] >> 3) << 11 | (p[1] >> 2) << 5 | p[2] >> 3);
}

void cg_colour18_update_rows(int y0, int y1)
{
    if(y0 < 0) y0 = 0;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    if(!cg_colour18_vram || y1 < y0)
        return;
    /* 8 rows are 297 blocks of 32 bytes; one row is not a whole number of them */
    y0 &= ~7;
    y1 |= 7;
    if(!info.ok) {
        rows16(y0, y1);
        return;
    }
    for(int y = y0; y <= y1; y += BAND)
        band(y, y1 + 1 - y < BAND ? y1 + 1 - y : BAND);
}

void cg_colour18_update(void)
{
    cg_colour18_update_rows(0, DHEIGHT - 1);
}

void cg_colour18_rect(int x0, int y0, int x1, int y1, uint32_t rgb)
{
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    if(!cg_colour18_vram)
        return;
    for(int y = y0; y <= y1; y++)
        for(int x = x0; x <= x1; x++)
            cg_colour18_pixel(x, y, rgb);
}

void cg_colour18_from_vram(int x0, int y0, int x1, int y1, int skip)
{
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
    if(y1 > DHEIGHT - 1) y1 = DHEIGHT - 1;
    if(!cg_colour18_vram)
        return;
    for(int y = y0; y <= y1; y++) {
        uint16_t const *s = gint_vram + DWIDTH * y + x0;
        uint8_t *d = cg_colour18_vram + ROW * y + 3 * x0;
        for(int x = x0; x <= x1; x++, d += 3) {
            int c = *s++;
            if(c == skip)
                continue;
            int r = c >> 11, g = c >> 5 & 63, b = c & 31;
            d[0] = (uint8_t)(r << 3 | r >> 2);
            d[1] = (uint8_t)(g << 2 | g >> 4);
            d[2] = (uint8_t)(b << 3 | b >> 2);
        }
    }
}

/* Only a crash inside band() itself could leave the 18-bit format on: the way out puts the OS's back (abort() runs
   destructors before the OS has the calculator again) */
__attribute__((destructor))
static void leave(void)
{
    if(!in_band)
        return;
    in_band = false;
    while((CHCR0 & 3) == 1) {}      /* (enabled and not ended) */
    format(FORMAT_OS);
}
