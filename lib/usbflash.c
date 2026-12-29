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
#include "cable.h"
#include "clock.h"
#include "codemap.h"
#include <gint/gint.h>
#include <gint/display.h>
#include <gint/usb.h>
#include <string.h>
#include <gint/kmalloc.h>

int gint_cg100_get_CASIOWIN_API(void);

/* The addresses, OS 02.20 and 02.00. The 02.00 ones are the same functions, found by their instructions (all but the
   PC-relative numbers equal, one match each); each is checked against its bytes before it is used. */
typedef struct {
    char version[11];
    int8_t api;
    uint32_t dialog, dialog_fnv;    /* Select Connection Mode, DIALOG_LEN bytes */
    uint16_t popup, chosen;         /* where in it the addresses of its pop-up and of "what was chosen" are (flash_only) */
    uint32_t update, update_fnv;    /* OS Update: f(4), as System > OS Update calls it; 0x140 bytes */
    uint32_t cable, cable_pool;     /* "is the cable in" (0x0C bytes, the same in both), the port in its literal pool */
    /* the keyboard driver's "a key was pressed" word: set when it records a key, tested by the OS's key wait before it
       takes the key; its address in the two pools (02.20: 0x8029ADCE sets it, 0x8029C07A tests it) */
    uint32_t key_pending, key_set, key_test;
    /* V101GEOM3: the driver's own "the key is up": no arguments, no stack, RAM only. It forgets the key and sets the state
       (02.20 0x8C0788C8: 2 = held) to let go; the pending word alone left it at 2, and the next key pressed was lost */
    uint32_t key_up;
    uint32_t warm_pool;             /* where the "started before" word's address is, 0xFD8017C4 in both: 1 = a restart */
    uint32_t open, close, block;    /* BFile_Open, _Close, and the block a file's bytes are in (usbguard.S) */
} usb_os_t;
static usb_os_t const usb_os[] = {
    { "02.20.0000", 3, 0x800E9310, 0x58dded22, 0x2A4, 0x2A8, 0x800E9674, 0x153051aa, 0x8029434C, 0x80294528,
      0x8C0788C4, 0x8029AFB0, 0x8029C12C, 0x8029B1A2, 0x80293FD8, 0x803985FC, 0x8039877A, 0x80398A1E },
    { "02.00.0000", 2, 0x800E7988, 0x305a3248, 0x2B0, 0x2BC, 0x800E7CA0, 0x031c5b9c, 0x80230690, 0x8023086C,
      0x8C0773E4, 0x802372F4, 0x80238470, 0x802374E6, 0x8023031C, 0x803338D0, 0x80333A4E, 0x80333CF2 },
};
/* the OS's own restart: notes that it is one, caches and MMU off, and in at its start (0x54 bytes, the same in both) */
#define RESTART     0x80020766u
#define RESTART_FNV 0xecd2da98u
#define DIALOG_LEN  0x590u
#define PORT        0xA4050162u
#define W32(a)      (*(uint32_t const *)(uintptr_t)(a))

/* the OS's own screen buffer, 384 x 216 (lib/power.c) */
#define OS_VRAM ((uint16_t *)0xAC000000)

static uint32_t fnv1a(uint32_t addr, uint32_t n)
{
    uint8_t const *p = (uint8_t const *)addr;
    uint32_t h = 0x811C9DC5u;
    while(n--) h = (h ^ *p++) * 0x01000193u;
    return h;
}

static bool check(usb_os_t const *o)
{
    char const *v = cg_os_version();
    return v && !memcmp(v, o->version, 10) && gint_cg100_get_CASIOWIN_API() == o->api
        && W32(o->cable_pool) == PORT && W32(o->key_set) == o->key_pending && W32(o->key_test) == o->key_pending
        && fnv1a(o->cable, 0x0C) == 0x6a39e93cu && fnv1a(o->key_up, 0x40) == 0xbbbc7bb6u
        && fnv1a(o->dialog, DIALOG_LEN) == o->dialog_fnv && fnv1a(o->update, 0x140) == o->update_fnv;
}

/* (V110FIXES: the answer kept: remote.c asks for the cable once a second) */
static usb_os_t const *known(void)
{
    static usb_os_t const *os;
    static bool looked;
    if(!looked) {
        looked = true;
        for(unsigned i = 0; i < sizeof usb_os / sizeof *usb_os; i++) if(check(&usb_os[i])) os = &usb_os[i];
    }
    return os;
}

/* V101GEOM3: a key that went down during a file call (its world switch lets the OS's keyboard driver run) stays "pressed"
   for the OS: the loader's list took it as its first key after "Exit CG100+?" and started CG100+ again */
void cg_os_keys_drop(void)
{
    if(known()) ((void (*)(void))(uintptr_t)known()->key_up)();
}

int cg_usb_cable(void)
{
    static int8_t was = -1;
    if(!known()) return -1;
    int in = (*(volatile uint8_t *)PORT & 2) != 0;
    if(in != was) {
        if(was >= 0 || in) cg_cable_note(in ? "cable in" : "cable out");
        was = (int8_t)in;
    }
    return in;
}

/* size bytes of RAM that needs no mapping, on a cache line: its address through the cache, 0 if there is none. raw: what to kfree() */
static uint32_t physical_raw(int size, void **raw)
{
    static char const *const arenas[] = { "_ld1", "_ld2", "_ostk" };
    for(unsigned i = 0; i < sizeof arenas / sizeof *arenas; i++) {
        void *p = kmalloc_get_arena(arenas[i]) ? kmalloc(size + 64, arenas[i]) : NULL;
        if((uintptr_t)p >> 29 == 4) { *raw = p; return ((uint32_t)(uintptr_t)p + 31) & ~31u; }
        if(p) kfree(p);
    }
    return 0;
}
/* ... kept for good */
static uint32_t physical(int size) { void *raw; return physical_raw(size, &raw); }
/* written: past the cache from here on */
static uint32_t uncached(uint32_t at, int size)
{
    for(uint32_t a = at; a < at + (uint32_t)size + 32; a += 32) __asm__ volatile("ocbp @%0" :: "r"(a) : "memory");
    __asm__ volatile("synco" ::: "memory");
    return (at & 0x1FFFFFFFu) | 0xA0000000u;
}

/* V200CABLE: the OS's function without its pop-up: CG100+ has asked already, in its own colours and place. A copy in RAM (as
   lib/power.c's PowerOff) in which the pop-up's call returns at once and "what was chosen" is 1, USB Flash. All the rest is the
   OS's own: its page, Preparing USB, the session, Updating Main Memory, its messages. Its branches stay inside the copy; every call
   goes by an address in it. 0: no room */
static uint32_t flash_only(usb_os_t const *o)
{
    static uint32_t at;
    static uint16_t const stub[] = { 0x000B, 0xE001,        /* rts; mov #1,r0 */
                                     0xE001, 0x000B, 0x2402 };  /* mov #1,r0; rts; mov.l r0,@r4 */
    if(!at) at = physical(DIALOG_LEN + sizeof stub);
    if(!at) return 0;
    uint8_t *d = (uint8_t *)(uintptr_t)at;
    uint32_t run = (at & 0x1FFFFFFFu) | 0xA0000000u;
    memcpy(d, (void const *)(uintptr_t)o->dialog, DIALOG_LEN);
    memcpy(d + DIALOG_LEN, stub, sizeof stub);
    *(uint32_t *)(void *)(d + o->popup) = run + DIALOG_LEN;
    *(uint32_t *)(void *)(d + o->chosen) = run + DIALOG_LEN + 4;
    return uncached(at, DIALOG_LEN + sizeof stub);
}

//--- The add-in's own pages (V210USBSCREENS, usbpages.S) --------------------------------

/* Casio's code draws its pages as it goes: tips, "Preparing USB", "Updating Main Memory", "Complete!". An add-in that has pages of its own
   (cg_usb_page) gets a session in which that code runs from copies in RAM, whole blocks of it, where only the addresses of what draws
   are others: usbpages.S's, which do nothing, put a finished page up, or note what Casio would have said. Everything else, all that
   talks to the computer or writes the storage, is called where it is, by the same addresses as ever. A block is copied only if all its
   bytes are the known ones, and in those the words changed are the calls' addresses and nothing else (tests/v210usbscreenstest.py looks) */
enum { B_ASK, B_SESSION, B_LOOP, B_FILES, BLOCKS };
typedef struct { uint32_t at; uint16_t len; uint32_t fnv; } block_t;
typedef struct {
    block_t block[BLOCKS];              /* the two functions of usb_os[]; prepare, wait, save; the wait; the files of the main memory */
    uint32_t putdisp, tips, popup, key;
    uint32_t session, prepare, loop, page, save;
    uint32_t inner;                     /* in B_FILES, called by its address: draws too */
    uint32_t progress, complete, terminated, error, failed;
} usb_pages_t;
/* the OS's busy sign, the ring of dots at the right of its status bar: off (8 bytes, the same in both). It comes on by itself, at a step of
   the key wait and of every look for AC. (What Casio calls before a long work, 02.20 0x8007E28A, is not it: that lets AC stop the work) */
#define BUSY_OFF     0x8005AECCu
#define BUSY_OFF_FNV 0xb576abe7u
static usb_pages_t const usb_pages[] = {        /* as usb_os[] */
    { { { 0x800E9310, 0x5F0, 0x02eed85e }, { 0x802A76C0, 0x610, 0x317bd073 }, { 0x802B6358, 0x3F4, 0x948d5526 }, { 0x802C3E9C, 0x634C, 0x0d97ec4e } },
      0x8007B4DE, 0x802A2404, 0x80306764, 0x8022D6A2,
      0x802A76C2, 0x802C4A70, 0x802B64C0, 0x802A2644, 0x802C65F2, 0x802C78A2,
      0x802FEBD8, 0x801B50EC, 0x80304546, 0x801B4FD6, 0x802C9B64 },
    { { { 0x800E7988, 0x584, 0xa192e585 }, { 0x802439FC, 0x610, 0x4fda3d08 }, { 0x80252690, 0x3F4, 0xb782b23c }, { 0x80260088, 0x6340, 0xa8bc9c51 } },
      0x8007A2D4, 0x8023E740, 0x802A1C80, 0x801D2BBA,
      0x802439FE, 0x80260C00, 0x802527F8, 0x8023E980, 0x802627D2, 0x80263A82,
      0x8029A534, 0x8015BB04, 0x8029FDA6, 0x8015B9EE, 0x80265D44 },
};
extern char const cg_usbpages_code[], cg_usbpages_words[], cg_usbpages_end[];
extern char const cg_up_nothing[], cg_up_one[], cg_up_key[], cg_up_progress[], cg_up_error[], cg_up_failed[], cg_up_complete[],
    cg_up_terminated[], cg_up_loop[], cg_up_save[];
typedef struct { uint32_t putdisp, busy_off, loop, save, on, saving, said; } words_t;

__attribute__((weak)) uint16_t const *cg_usb_page(cg_usb_kind_t kind, cg_usb_page_t page) { (void)kind; (void)page; return NULL; }
static int said;
int cg_usb_said(void) { return said; }

static void swap(uint32_t at, int len, uint32_t from, uint32_t to)
{
    for(uint32_t *p = (uint32_t *)(uintptr_t)at; len > 0; len -= 4, p++) if(*p == from) *p = to;
}

/* a page as usbpages.S reads it: the middle 384 columns, the first 216 rows, where the OS has its screen. NULL: count only */
static int pack(uint16_t const *frame, uint16_t *out)
{
    int n = 0, run = 0;
    uint16_t c = 0;
    for(int y = 0; y < 216; y++) for(int x = 0; x < 384; x++) {
        uint16_t p = frame[DWIDTH * y + (DWIDTH - 384) / 2 + x];
        if(run && p == c && run < 0xFFFF) { run++; continue; }
        if(run) { if(out) { out[n] = (uint16_t)run; out[n + 1] = c; } n += 2; }
        c = p;
        run = 1;
    }
    if(out) { out[n] = (uint16_t)run; out[n + 1] = c; }
    return n + 2;
}

typedef struct { void *code, *page[2]; uint32_t ask; words_t *words; } own_t;
static void own_free(own_t *w)
{
    for(int i = 0; i < 2; i++) if(w->page[i]) kfree(w->page[i]);
    if(w->code) kfree(w->code);
}
/* false: Casio's pages (no pages here, a byte that isn't known, no memory) */
static bool own_make(own_t *w, usb_os_t const *o, cg_usb_kind_t kind)
{
    usb_pages_t const *g = &usb_pages[o - usb_os];
    int const stubs = (int)(cg_usbpages_end - cg_usbpages_code), blocks = kind == CG_USB_FLASH ? BLOCKS : B_LOOP;
    uint32_t to[BLOCKS] = { 0 };
    int size = (stubs + 31) & ~31;
    *w = (own_t){ 0 };
    if(fnv1a(BUSY_OFF, 8) != BUSY_OFF_FNV) return false;
    for(int i = 0; i < blocks; i++) {
        if(fnv1a(g->block[i].at, g->block[i].len) != g->block[i].fnv) return false;
        size += (g->block[i].len + 31) & ~31;
    }
    uint32_t at = physical_raw(size, &w->code), s = at;
    if(!at) return false;
    memcpy((void *)(uintptr_t)s, cg_usbpages_code, stubs);
    w->words = (words_t *)(uintptr_t)(s + (uint32_t)(cg_usbpages_words - cg_usbpages_code));
    uint32_t a = s + (((uint32_t)stubs + 31) & ~31u);
    for(int i = 0; i < blocks; i++) {
        to[i] = a;
        memcpy((void *)(uintptr_t)a, (void const *)(uintptr_t)g->block[i].at, g->block[i].len);
        a += (g->block[i].len + 31u) & ~31u;
    }
#define STUB(NAME) (s + (uint32_t)(cg_up_##NAME - cg_usbpages_code))
#define MOVED(I, F) (to[I] + ((F) - g->block[I].at))
    struct { uint8_t block; uint32_t from, to; } const ch[] = {
        { B_ASK, g->popup, STUB(one) }, { B_ASK, g->key, STUB(key) }, { B_ASK, g->tips, STUB(nothing) },
        { B_ASK, g->putdisp, STUB(progress) }, { B_ASK, g->error, STUB(error) },
        { B_ASK, g->complete, STUB(complete) }, { B_ASK, g->terminated, STUB(terminated) }, { B_ASK, g->session, MOVED(B_SESSION, g->session) },
        { B_SESSION, g->putdisp, STUB(progress) },
        /* USB Flash alone from here */
        { B_SESSION, g->prepare, MOVED(B_FILES, g->prepare) }, { B_SESSION, g->loop, STUB(loop) }, { B_SESSION, g->save, STUB(save) },
        { B_LOOP, g->page, STUB(nothing) }, { B_FILES, g->progress, STUB(progress) }, { B_FILES, g->error, STUB(error) },
        { B_FILES, g->failed, STUB(failed) }, { B_FILES, g->inner, MOVED(B_FILES, g->inner) },
    };
    int const n = kind == CG_USB_FLASH ? (int)(sizeof ch / sizeof *ch) : 9;
    for(int i = 0; i < n; i++) swap(to[ch[i].block], g->block[ch[i].block].len, ch[i].from, ch[i].to);
    *w->words = (words_t){ g->putdisp, BUSY_OFF, 0, 0, 0, 0, 0 };
    if(kind == CG_USB_FLASH) {
        w->words->loop = MOVED(B_LOOP, g->loop);
        w->words->save = MOVED(B_FILES, g->save);
    }
    w->ask = MOVED(B_ASK, kind == CG_USB_FLASH ? o->dialog : o->update);
    /* the pages that come later, as they will be on the panel; then the one it starts from, which stays up until the first of them */
    bool ok = true;
    for(int i = 0; ok && i < (kind == CG_USB_FLASH ? 2 : 0); i++) {
        uint16_t const *f = cg_usb_page(kind, i ? CG_PAGE_SAVING : CG_PAGE_ON);
        int len = f ? pack(f, NULL) * 2 : 0;
        uint32_t p = f ? physical_raw(len, &w->page[i]) : 0;
        if(!(ok = p != 0)) break;
        pack(f, (uint16_t *)(uintptr_t)p);
        for(uint32_t l = p; l < p + (uint32_t)len + 32; l += 32) __asm__ volatile("ocbwb @%0" :: "r"(l) : "memory");
        *(i ? &w->words->saving : &w->words->on) = p;
    }
    ok = ok && cg_usb_page(kind, CG_PAGE_START);
    if(!ok) { cg_usb_page(kind, CG_PAGE_CASIO); own_free(w); return false; }
    /* run through the cache, as the parts of an add-in: written back, and nothing older in the instruction cache */
    for(uint32_t l = at; l < at + (uint32_t)size; l += 32) __asm__ volatile("ocbwb @%0" :: "r"(l) : "memory");
    __asm__ volatile("synco" ::: "memory");
    for(uint32_t l = at; l < at + (uint32_t)size; l += 32) __asm__ volatile("icbi @%0" :: "r"(l) : "memory");
    return true;
}

//--- An add-in that runs from flash (usbguard.S) ---------------------------------------

typedef struct {
    int (*call)(int); int arg; int pages; uint32_t const *table; uint16_t const *path;
    int (*open)(uint16_t const *, int); int (*close)(int); int (*block)(int, int, void **); void (*restart)(void);
    uint32_t sum;
} guard_t;
extern char const cg_usbguard_code[], cg_usbguard_end[];
extern char const cg_app_file[];                /* remote.c: this add-in's file */

/* the guard's struct, path and code in RAM that needs no mapping; its uncached address, 0 if there is no room */
static uint32_t guard_make(usb_os_t const *o, int (*call)(int), int arg)
{
#if defined(GINT_CU_FLASH)
    int code = (int)(cg_usbguard_end - cg_usbguard_code), len = (int)strlen(cg_app_file);
    if(!len || len > 31 || W32(o->warm_pool) != 0xFD8017C4u || fnv1a(RESTART, 0x54) != RESTART_FNV
       || fnv1a(o->open, 0x40) != 0x5e2c2f98u
       || fnv1a(o->block, 0x40) != 0x1f955619u) return 0;
    static uint32_t at;                         /* (kept: there is one, for every session) */
    int const need = (int)sizeof(guard_t) + 80 + code;
    if(!at) at = physical(need);
    if(!at) return 0;
    guard_t *g = (guard_t *)(uintptr_t)at;
    uint16_t *path = (uint16_t *)(g + 1);
    static char const root[] = "\\\\fls0\\";
    int n = 0;
    for(int i = 0; root[i]; i++) path[n++] = (uint8_t)root[i];
    for(int i = 0; i <= len; i++) path[n++] = (uint8_t)cg_app_file[i];
    memcpy((uint8_t *)path + 80, cg_usbguard_code, code);
    *g = (guard_t){ NULL, arg, cg_codemap_file_pages(), (uint32_t const *)(uintptr_t)gint_cu_flash_table, path,
        (void *)(uintptr_t)o->open, (void *)(uintptr_t)o->close, (void *)(uintptr_t)o->block, (void *)(uintptr_t)RESTART, 0 };
    guard_t *u = (guard_t *)(uintptr_t)uncached(at, need);
    uint32_t run = (uint32_t)(uintptr_t)u + sizeof *g + 80;
    ((int (*)(guard_t *))(uintptr_t)run)(u);    /* no call yet: the sum of the pages as they are */
    u->call = call;
    return run;
#else
    (void)o; (void)call; (void)arg;
    return 0;
#endif
}

/* What a session starts from: the add-in's frame (the middle 384 x 216 of its screen: an empty page, as Casio's) becomes the OS's
   screen, and goes on the panel where the OS has it, from the first row down. So nothing moves when the OS draws, and nothing of
   ours is left round it */
__attribute__((weak)) void cg_panel_plain(void) { dupdate(); }
static void page_to_os(void)
{
    uint16_t const *src = gint_vram + DWIDTH * ((DHEIGHT - 216) / 2) + (DWIDTH - 384) / 2;
    for(int y = 0; y < 216; y++) memcpy(OS_VRAM + 384 * y, src + DWIDTH * y, 384 * 2);
    memset(gint_vram, 0, DWIDTH * DHEIGHT * 2);
    for(int y = 0; y < 216; y++) memcpy(gint_vram + DWIDTH * y + (DWIDTH - 384) / 2, OS_VRAM + 384 * y, 384 * 2);
    cg_panel_plain();
}

/* The sessions. A new kind: its function here, a row in cgos/src/usblink.c */
bool cg_usb_session(cg_usb_kind_t kind)
{
    usb_os_t const *o = known();
    static char const *const began[] = { "Casio: USB Flash", "Casio: OS Update" }, *const ended[] = { "USB Flash ended", "OS Update ended" };
    if(cg_files_sandbox || !o || (kind != CG_USB_FLASH && kind != CG_USB_UPDATE && kind != CG_USB_RECEIVER && kind != CG_USB_VIEWER)) return false;
    if(kind == CG_USB_RECEIVER || kind == CG_USB_VIEWER) return cg_screen_start(kind == CG_USB_VIEWER);       /* none of Casio's code: it goes on beside the add-in */
    own_t w;
    bool const own = own_make(&w, o, kind);         /* V210USBSCREENS: with the add-in's pages, or Casio's */
    uint32_t f = own ? w.ask : kind == CG_USB_FLASH ? flash_only(o) : o->update, run = 0;
    int arg = kind == CG_USB_FLASH ? 0 : 4;
    said = 0;
    if(!f) return false;
    if(!own) page_to_os();  /* (first: an add-in in flash then reads its whole file, up to a second) */
    if(cg_flash_mode() && !(run = guard_make(o, (int (*)(int))(uintptr_t)f, arg))) { if(own) own_free(&w); return false; }
    /* no key held into it: the OS takes a key still down as pressed (02.20 0x8C0788C0) */
    key_wait_release();
    /* and a key held during an earlier file call (OK, opening My files: the
       OS's driver runs in every world switch and keeps it as pressed,
       REPORT-v1osapp.md) would answer its first question the same way: drop it */
    cg_os_keys_drop();
    cg_clock_os();          /* CLK1: the OS's own clock for its code (as lib/files.c) */
    cg_cable_casio(true);
    cg_cable_note(began[kind]);
    if(run) cg_os_run(GINT_CALL((void *)(uintptr_t)run,
        (void *)(uintptr_t)(((run - 80 - sizeof(guard_t)) & 0x1FFFFFFFu) | 0xA0000000u)));
    else cg_os_run(GINT_CALL((void *)(uintptr_t)f, arg));
    if(own) {
        said = (int)w.words->said;
        own_free(&w);
    }
    cg_cable_note(ended[kind]);
    cg_cable_casio(false);
    return true;
}
