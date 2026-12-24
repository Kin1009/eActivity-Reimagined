/* V101FILES: USB Flash from inside an add-in.

   Sayer, 18 Dec: "or you can go to the My files app inside the calc and it
   prompts you to plug in". The OS shows "Select Connection Mode" (USB Flash,
   ...) when the cable goes in while one of its own apps waits in GetKey: its
   cable check (02.20 0x802943DA, run from its key loop) posts event 0x756A,
   and GetKey's event dispatcher (0x8022DD40) calls 0x800E9310 for it. That
   function takes no arguments, saves and restores the keyboard state and the
   screen under its popup itself, and on USB Flash runs the whole mass-storage
   session (0x800E9404..: "Preparing USB", the connected screen, "Updating
   Main Memory") before it returns. An add-in on gint never waits in the OS's
   GetKey, so the OS never shows it there: here it is called the way
   lib/power.c calls PowerOff, inside one gint_world_switch(), only on the OS
   whose bytes are known (FNV-1a 32 of the function and the literal pool its
   last part shares with the two functions after it, 0x800E9310..0x800E98A0).

   The cable: 0x8029434C, the OS's own "is the cable in" (USB Flash refuses to
   start without it), is (*(u8 *)0xA4050162 & 2) != 0: a port bit, read here
   directly so it can be polled every few frames. */
#include "usbflash.h"
#include "cg.h"
#include "clock.h"
#include <gint/gint.h>
#include <gint/display.h>
#include <gint/usb.h>
#include <string.h>

int gint_cg100_get_CASIOWIN_API(void);

#define DIALOG      0x800E9310u
#define DIALOG_LEN  0x590u
#define DIALOG_FNV  0x58dded22u
#define CABLE       0x8029434Cu
#define CABLE_LEN   0x0Cu
#define CABLE_FNV   0x6a39e93cu
#define CABLE_POOL  ((uint32_t const *)0x80294528u)    /* the port, in its literal pool */
#define CABLE_PORT  ((volatile uint8_t *)0xA4050162u)
/* the keyboard driver's "a key was pressed" word: set when it records a key
   (0x8029ADCE, its address in the pool at 0x8029AFB0), tested by the OS's key
   wait before it takes the key from 0x8C0788C0 (0x8029C07A, pool 0x8029C12C) */
#define KEY_PENDING 0x8C0788C4u
/* V101GEOM3: the driver's own "the key is up": no arguments, no stack, RAM only. It forgets the key and sets the state
   (0x8C0788C8: 2 = held) to let go; the pending word alone left it at 2, and the next key pressed was lost */
#define KEY_UP      0x8029B1A2u
#define KEY_UP_LEN  0x40u
#define KEY_UP_FNV  0xbbbc7bb6u
#define KEY_POOL_SET  ((uint32_t const *)0x8029AFB0u)
#define KEY_POOL_TEST ((uint32_t const *)0x8029C12Cu)

/* the OS's own screen buffer, 384 x 216 (lib/power.c) */
#define OS_VRAM ((uint16_t *)0xAC000000)

static uint32_t fnv1a(uint32_t addr, uint32_t n)
{
    uint8_t const *p = (uint8_t const *)addr;
    uint32_t h = 0x811C9DC5u;
    while(n--) h = (h ^ *p++) * 0x01000193u;
    return h;
}

/* (V110FIXES: the answer kept, two bits: remote.c asks for the cable once a second) */
static bool check(void)
{
    char const *v = cg_os_version();
    return v && !memcmp(v, "02.20.0000", 10) && gint_cg100_get_CASIOWIN_API() == 3
        && *CABLE_POOL == 0xA4050162u
        && *KEY_POOL_SET == KEY_PENDING && *KEY_POOL_TEST == KEY_PENDING
        && fnv1a(CABLE, CABLE_LEN) == CABLE_FNV
        && fnv1a(KEY_UP, KEY_UP_LEN) == KEY_UP_FNV
        && fnv1a(DIALOG, DIALOG_LEN) == DIALOG_FNV;
}

static bool known(void)
{
    static int8_t k;
    if(!k) k = check() ? 1 : -1;
    return k > 0;
}

/* V101GEOM3: a key that went down during a file call (its world switch lets the OS's keyboard driver run) stays "pressed"
   for the OS: the loader's list took it as its first key after "Exit CG100+?" and started CG100+ again */
void cg_os_keys_drop(void)
{
    if(known()) ((void (*)(void))KEY_UP)();
}

int cg_usb_cable(void)
{
    if(!known()) return -1;
    return (*CABLE_PORT & 2) != 0;
}

bool cg_usb_flash(void)
{
    if(cg_files_sandbox || !known()) return false;
    /* the popup goes over the OS's screen: make it this add-in's (the middle
       384 x 216 of the panel), as lib/power.c does for the off message */
    uint16_t const *src = gint_vram + DWIDTH * ((DHEIGHT - 216) / 2) + (DWIDTH - 384) / 2;
    for(int y = 0; y < 216; y++)
        memcpy(OS_VRAM + 384 * y, src + DWIDTH * y, 384 * 2);
    /* no key held into the popup: the OS takes a key still down as pressed
       (02.20 0x8C0788C0), so the EXE that asked for this would pick USB Flash
       at once (cgemu) */
    key_wait_release();
    /* and a key held during an earlier file call (OK, opening My files: the
       OS's driver runs in every world switch and keeps it as pressed,
       REPORT-v1osapp.md) would close the popup the same way: drop it */
    cg_os_keys_drop();
    cg_clock_os();          /* CLK1: the OS's own clock for its code (as lib/files.c) */
    cg_remote_hold();
    gint_world_switch(GINT_CALL((void *)DIALOG));
    cg_remote_release();
    return true;
}
