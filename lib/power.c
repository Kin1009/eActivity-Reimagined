/* cg: power off (PWR1).

   SHIFT+AC on the OS: GetKey (02.20 0x8022D2CE) calls the OS's PowerOff with
   r4 = 1; Auto Power Off (the key loop, 0x8029C5EE) and HOME (0x803A4A12) call
   the same function the same way. gint's table has 0 for PowerOff on the
   fx-CG100 (gint_poweroff() jumps to 0 and crashes); these are the addresses,
   found and checked as in cgos/tests/pwr1test.py and REPORT-pwr1.md.

   PowerOff(1): the OS saves its VRAM, shows its off message for about a second
   over it, turns the panel and the backlight off, then sleeps (SDRAM in
   self-refresh) between RTC ticks until ON; then the panel, the backlight at
   the OS's level, and a return to the caller. It is called here exactly as the
   file calls are (files.c): one gint_world_switch(), the remote link closed
   around it (the code pages stay mapped meanwhile: codemap.h). */
#include "backlight.h"
#include "power.h"
#include <string.h>

typedef struct {
    char version[11];
    int api;            /* gint_cg100_get_CASIOWIN_API() on that OS */
    uint32_t addr;      /* PowerOff */
    uint32_t len;       /* its bytes: up to the next function, literal pools included */
    uint32_t fnv;       /* FNV-1a 32 of those bytes in the stock image */
    uint32_t event;     /* TBO1: the OS's "take a wake event" (below) */
    uint32_t events;    /* TBO1: the byte it reads */
} os_power_t;

static os_power_t const known[] = {
    { "02.20.0000", 3, 0x80306F50u, 0x4D0, 0x4DA0310Du, 0x803074B4u, 0x8C0AFCF8u },
    { "02.00.0000", 2, 0x802A2428u, 0x4AC, 0xE49F7510u, 0x802A2968u, 0x8C0AE818u },
};

static uint32_t fnv1a(uint8_t const *p, uint32_t n)
{
    uint32_t h = 0x811C9DC5u;
    while(n--) h = (h ^ *p++) * 0x01000193u;
    return h;
}

static os_power_t const *find(char const *version, int api, uint8_t const *rom)
{
    if(!version || !rom) return 0;
    for(unsigned i = 0; i < sizeof known / sizeof *known; i++) {
        os_power_t const *k = &known[i];
        if(memcmp(version, k->version, 10) || api != k->api) continue;
        if(fnv1a(rom + (k->addr - 0x80000000u), k->len) != k->fnv) return 0;
        return k;
    }
    return 0;
}

/* V110FIXES (Sayer, 21 Dec: "there's still a mini flashbang when I power my calc on"). The end of the
   OS's PowerOff, at ON: 0x80307420 sets the panel up, paints the OS's area white (0x80073FB0(1)), lights
   the backlight at the user's level (0x80074A7E), and only some 30 ms later does PowerOff return and
   the add-in's screen go up. Nothing the add-in can set beforehand keeps it dark (the panel's own start
   sets duty 0xD2, the level is clamped to 1..5), so two functions run from RAM as they are in the OS,
   byte for byte but for these: PowerOff's call of 0x80307420 goes to the same steps without the
   backlight's, and the panel's start (0x80073FB0) has duty 0 and fills with black. cg_power_off_with()
   lights the backlight itself, with that same OS function, once the add-in's screen is on the panel.
   A branch to a subroutine reaches 4 KiB, so each one that leaves a copy goes through a jump after it
   (r1: free at a call). Every other function called stays the OS's own, in its flash. */
#define PO      0x80306F50u
#define PO_LEN  0x4D0u
#define WAKE    0x80307420u     /* the steps above: 0x4A bytes, and their addresses at 0x8030765C */
#define SET_LEVEL 0x80074A7Eu
#define PANEL   0x80073FB0u     /* the panel's start: code to 0x80074670, addresses to 0x80074880 */
#define PANEL_CODE 0x6C0
#define PANEL_LEN 0x8D0u

static uint32_t rd32(uint8_t const *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void wr16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void wr32(uint8_t *p, uint32_t v) { wr16(p, v >> 16); wr16(p + 2, v); }

/* mov.l @(8,pc),r1; jmp @r1; nop; nop; .long to */
static void jump(uint8_t *p, uint32_t to)
{
    wr32(p, 0xD101412Bu);
    wr32(p + 4, 0x00090009u);
    wr32(p + 8, to);
}

int cg_power_dark_build(uint8_t *dst, uint32_t at, uint8_t const *rom)
{
    /* the calls that leave the function (the rest of its 0xBxxx words are addresses in its pools) */
    static uint16_t const calls[] = { 0x032, 0x042, 0x064, 0x126, 0x136, 0x13E, 0x25A, 0x2CA, 0x2FE, 0x41A };
    enum { CALLS = sizeof calls / sizeof *calls };
    uint8_t const *src = rom + (PO - 0x80000000u), *pool = rom + 0x30765Cu;
    if(fnv1a(src, PO_LEN) != 0x4DA0310Du || fnv1a(rom + (WAKE - 0x80000000u), 0x4A) != 0xE92B6B39u
       || fnv1a(pool, 0x30) != 0xDC9B23F7u) return 0;
    int const tramp = PO_LEN, wake = tramp + 12 * CALLS, lits = wake + 72;
    int const panel = lits + 12 * 4, ptramp = panel + (int)PANEL_LEN;
    static uint32_t const to_os[] = { 0x80075090u, 0x800747F6u, 0x80074E22u, 0x80073ED4u, 0x80075254u };
    enum { TO_OS = sizeof to_os / sizeof *to_os };
    /* V200BOOT: or the Casio Unlocked 2.0.0 image's, whose own fill is black already (one byte: E4FF, E400) */
    uint32_t pf = fnv1a(rom + (PANEL - 0x80000000u), PANEL_LEN);
    if(pf != 0xA44B7FC6u && pf != 0x54588A8Bu) return 0;
    if(!dst) return ptramp + 12 * TO_OS;
    if(at & 3) return 0;
    memcpy(dst, src, PO_LEN);
    for(int i = 0; i < CALLS; i++) {
        int c = calls[i], t = tramp + 12 * i;
        uint32_t w = (uint32_t)src[c] << 8 | src[c + 1];
        int d = (int)(w & 0xFFF);
        if(w >> 12 != 0xB) return 0;
        if(d & 0x800) d -= 0x1000;
        uint32_t to = PO + (uint32_t)(c + 4 + 2 * d);
        if(to == WAKE) to = at + (uint32_t)wake;
        wr16(dst + c, 0xB000u | (uint32_t)((t - c - 4) / 2 & 0xFFF));
        jump(dst + t, to);
    }
    memcpy(dst + panel, rom + (PANEL - 0x80000000u), PANEL_LEN);
    for(int i = 0; i < TO_OS; i++) jump(dst + ptramp + 12 * i, to_os[i]);
    for(int c = 0; c < PANEL_CODE; c += 2) {
        uint8_t *q = dst + panel + c;
        uint32_t w = (uint32_t)q[0] << 8 | q[1];
        int d = (int)(w & 0xFFF);
        if(d & 0x800) d -= 0x1000;
        for(int i = 0; w >> 12 == 0xB && i < TO_OS; i++)
            if(PANEL + (uint32_t)(c + 4 + 2 * d) == to_os[i])
                wr16(q, 0xB000u | (uint32_t)((ptramp + 12 * i - panel - c - 4) / 2 & 0xFFF));
        if(w == 0xE4FF) wr16(q, 0xE400);        /* mov #-1,r4: the fill's white */
        if(w == 0xE2D2) wr16(q, 0xE200);        /* mov #-46,r2: the duty */
    }
    /* the wake: the pool's functions 0 (0x80306BBA), 0x80293A56 (what 0x8030747E jumps to), 1, 2, 1, 3, 4,
       5 with r4 = 1; not 7 (0x80074A7E, the backlight); then 9 and 11 with the bytes at 8 and 10 */
    uint32_t lit[12] = { rd32(pool), 0x80293A56u, rd32(pool + 4), rd32(pool + 8), rd32(pool + 16 - 4),
        rd32(pool + 16), rd32(pool + 20), rd32(pool + 32), rd32(pool + 36), rd32(pool + 40), rd32(pool + 44), 0 };
    lit[6] = at + (uint32_t)panel;
    static uint8_t const steps[] = { 0, 1, 2, 3, 2, 4, 5, 6 };
    for(int i = 0; i < 12; i++) wr32(dst + lits + 4 * i, lit[i]);
    int p = wake;
#define LIT(reg, n) (wr16(dst + p, 0xD000u | (reg) << 8 | (uint32_t)((lits + 4 * (n) - ((p + 4) & ~3)) / 4)), p += 2)
#define OP(w) (wr16(dst + p, (w)), p += 2)
    OP(0x4F22);                                 /* sts.l pr,@-r15 */
    for(unsigned i = 0; i < sizeof steps; i++) {
        LIT(1, steps[i]);
        OP(0x410B);                             /* jsr @r1 */
        OP(steps[i] == 6 ? 0xE401 : 0x0009);    /* mov #1,r4 / nop */
    }
    LIT(6, 7); LIT(7, 8); OP(0x470B); OP(0x6460);       /* jsr @r7; mov.b @r6,r4 */
    LIT(6, 9); LIT(2, 10); OP(0x6460); OP(0x422B); OP(0x4F26);  /* mov.b @r6,r4; jmp @r2; lds.l @r15+,pr */
#undef LIT
#undef OP
    return p <= lits ? ptramp + 12 * TO_OS : 0;
}

uint32_t cg_power_off_addr(char const *version, int api, uint8_t const *rom)
{
    os_power_t const *k = find(version, api, rom);
    return k ? k->addr : 0;
}

/* TBO1: PowerOff sleeps until ON, or until the OS's interrupts have noted one
   of two wake events in a byte: 2 = the cable changed (it counts only while a
   cable is in), 4 = a call on the 3-pin port. The OS's key loop takes these
   notes away all the time; an add-in never runs that loop, so a cable plugged
   in while it was open left its note there and the off came straight back to
   the same screen. The reader is proved by its code and its literal. */
#define WAKE_EVENTS (2 | 4)
uint32_t cg_power_events_addr(char const *version, int api, uint8_t const *rom)
{
    static uint8_t const code[] = {     /* the byte & r4, cleared if r5 = 1 */
        0xd7, 0x7a, 0x66, 0x4c, 0x61, 0x70, 0x21, 0x68, 0x00, 0x29, 0xca, 0x01, 0x62, 0x03,
        0x60, 0x53, 0x88, 0x01, 0x8b, 0x02, 0x66, 0x47, 0x21, 0x69, 0x27, 0x10, 0x00, 0x0b,
    };
    os_power_t const *k = find(version, api, rom);
    if(!k || memcmp(rom + (k->event - 0x80000000u), code, sizeof code)) return 0;
    uint8_t const *l = rom + (((k->event + 4) & ~3u) + 0x7a * 4 - 0x80000000u);
    uint32_t lit = (uint32_t)l[0] << 24 | l[1] << 16 | l[2] << 8 | l[3];
    return lit == k->events ? lit : 0;
}

#ifndef CG_POWER_HOST
#include "cg.h"
#include "cable.h"
#include <gint/kmalloc.h>
#include <gint/cu.h>
#include <gint/gint.h>

int gint_cg100_get_CASIOWIN_API(void);

/* the OS's own screen buffer, 384 x 216 (OS 02.00 and 02.20; remote.c) */
#define OS_VRAM ((uint16_t *)0xAC000000)

bool cg_power_off(void)
{
    return cg_power_off_with(1);
}

void (*cg_power_wake)(void);
bool cg_power_black;

#define CABLE_IN    ((uint8_t volatile *)0xA4050162)
#define CABLE_SENSE ((uint16_t volatile *)0xA414001C)    /* bits 13-12 */

/* TBO1: runs in the OS's world, where an interrupt that waited for it has just
   been taken: the old notes away, the off, and the notes back for the OS's
   key loop (it asks what to do about a cable once the add-in is left) */
static void off_in_os(void (*power_off)(int), int message, uint8_t volatile *events)
{
    uint8_t old = events ? *events & WAKE_EVENTS : 0;
    /* TBO2: the cable's interrupt is off while an add-in runs, so one plugged
       in then is noted only once PowerOff turns it on: the first off after it
       came straight back (reported in #149). It is a level, not an edge
       (3 = high, a cable in; 2 = low, it is out again), and the OS's handler
       turns it around as it notes the cable: done here instead, before it. */
    if(events && (*CABLE_IN & 2) && (*CABLE_SENSE & 0x3000) == 0x3000) {
        *CABLE_SENSE = (*CABLE_SENSE & 0xcfff) | 0x2000;
        old |= 2;
    }
    if(old) *events &= (uint8_t)~WAKE_EVENTS;
    power_off(message);
    if(old) *events |= old;
}

/* OS 02.20's backlight levels (lib/backlight.c): applied now, and the user's */
#define OS_LEVEL_APPLIED ((volatile uint8_t *)0x8C0B11B8)
#define OS_LEVEL_USER    ((volatile uint8_t *)0x8C0B11B9)

/* BAT2: r4 = 0 is the OS's own dead-battery off (its key loop, 0x8029CC1C):
   the same off without the off message */
bool cg_power_off_with(int message)
{
    if(cg_files_sandbox) return false;   /* the rig must still be able to press ON */
    uint32_t a = cg_power_off_addr(cg_os_version(), gint_cg100_get_CASIOWIN_API(),
        (uint8_t const *)0x80000000);
    if(!a) return false;
    uint32_t ev = cg_power_events_addr(cg_os_version(), gint_cg100_get_CASIOWIN_API(),
        (uint8_t const *)0x80000000);

    /* The OS's off message goes over the OS's screen, and ON shows that screen
       again until the add-in redraws: make it this add-in's (the middle
       384 x 216 of the panel), as the OS has it over one of its own apps. */
    uint16_t const *src = gint_vram + DWIDTH * ((DHEIGHT - 216) / 2) + (DWIDTH - 384) / 2;
    if(cg_power_black) memset(OS_VRAM, 0, 384 * 216 * 2);
    else
        for(int y = 0; y < 216; y++)
            memcpy(OS_VRAM + 384 * y, src + DWIDTH * y, 384 * 2);

    /* BOOT2: PowerOff(0) begins with "user level = applied level" (02.20
       0x80306FFC..0x80307006; the off message path does not). The applied
       byte is whatever was last set (0 or 1 after a dim, lib/backlight.c's
       own levels), so the Backlight Level setting could come back changed:
       make the two agree first, so the copy changes nothing.
       DIMWAKE: a user level that is 0 already (an off outside CG100+ while the
       light was dimmed) would be what ON sets: the OS's default instead. */
    if(!memcmp(cg_os_version(), "02.20.0000", 10)) {
        if(*OS_LEVEL_USER == 0) *OS_LEVEL_USER = OS_LEVEL_DEFAULT;
        uint8_t u = *OS_LEVEL_USER;
        if(!message && u <= 5) *OS_LEVEL_APPLIED = u;
    }

    cg_clock_os();          /* CLK1: the OS's exact clock before its power-off */
    cg_screen_stop("Screen Receiver ended: the calculator goes off");
    cg_remote_hold();
    /* V110FIXES: dark until the add-in's screen is up. Only with a screen to put up, and only from
       physical RAM (the loader's) with the caches written back: anything else is the OS's own way */
    uint8_t *ram = NULL;
    if(cg_power_wake && a == PO && kmalloc_get_arena("_ld1")
       && (ram = kmalloc(CG_POWER_DARK, "_ld1"))) {
        uint32_t r = (uint32_t)ram;
        if(r < 0x80000000u || r >= 0xA0000000u || !cg_power_dark_build(ram, r, (uint8_t const *)0x80000000)
           || !cu_cache_flush()) {
            kfree(ram);
            ram = NULL;
        }
    }
    cg_os_run(GINT_CALL(off_in_os, ram ? (void *)ram : (void *)a, message ? 1 : 0, (void *)ev));
    if(cg_power_wake) cg_power_wake();  /* BOOT2: before anything else */
    if(ram) {
        cg_os_run(GINT_CALL((void *)SET_LEVEL, (int)*OS_LEVEL_USER));
        kfree(ram);
    }
    cg_remote_release();
    return true;
}
#endif
