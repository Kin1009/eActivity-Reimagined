/* V1PWR: \\fls0\CUHOOKS.BIN, the OS hook's file (Sayer, 15 Dec: "the OS hook":
   CG100+'s power-off screen when the calculator is switched off outside
   CG100+ too, so users reflash once for 1.0.0).

   The Casio Unlocked OS image (cu-loader, branch v1pwr) has a hook table at
   0xB01000 (layout 1, REPORT-v1pwr.md): the OS's two PowerOff(1) calls
   (SHIFT AC in GetKey, Auto Power Off) go to its stub, which (on batteries)
   reads this file, runs its power-off payload in the off
   message's own scratch and then switches off: PowerOff(0) when the payload
   answers 0. No file, or a stock image: the OS's own off, as ever.

   The file (all big-endian):
     +0  'CUHF', u16 layout 1, u16 entries (1), u32 0, u32 0
     +16 the entry: u16 id 1 (power-off), u16 flags 0, u32 offset 48, u32 size,
         u32 link 0x8C000000, u32 entry (link + offhook_entry), u32 FNV-1a 32
         of the payload, u32 what it was made of (V110FIXES: oshook.c's own, the hook does
         not read it), u32 0
     +48 the payload (offhook_bin, its mode word at +8 set: 1 the picture, 0
         black)

   V1HOOKS: the image's table also has id 2 (start: cu-loader's start hook, at
   a cold start of the OS, posts the key that runs the loader's power-on mode,
   which opens CUSTART.BIN's add-in). With Start in CG100+ On the file carries
   an entry with id 2 too (its other fields 0: it is only a switch), after id 1
   when both are wanted; Power-off Effect Casio with Start in CG100+ On is a
   file with only id 2. The payload then follows the n entries (offset 16 + 32 n).

   V101FIX: the start hook runs only when the OS itself starts (a cold start,
   or ON after an hour off), so with Start in CG100+ On a short off outside
   CG100+ came back to Casio's HOME. With the start hook in the image (id 2)
   and the power-off hook too (id 1), Start in CG100+ On now also sets the
   payload's HOOK_RESTART bit (0x100 in its mode word): the off takes the OS's
   own deep branch and ON starts the OS afresh, into CG100+ (hook/offhook.c).
   Power-off Effect Casio with it is an id 1 entry too, mode 2: the payload
   draws nothing and the OS shows its own off message. */
#include "oshook.h"
#include "os.h"
#include "settings.h"
#include "owner.h"
#include "inflate.h"
#include "lock.h"
#include "save.h"
#include <stdlib.h>
#include <string.h>
#ifndef M2_HOST
#include "cg.h"
#endif

#define HOOK_FILE "CUHOOKS.BIN"
#define HEAD 48

int file_read(char const *name, void *buf, int max);
int file_write(char const *name, void const *data, int size);
int file_delete(char const *name);

static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void put16(uint8_t *p, uint32_t v) { p[0] = v >> 8; p[1] = v; }

static int entries(int mode, bool start) { return (mode >= 0) + start; }

int oshook_size(int mode, bool start)
{
    int n = entries(mode, start);
    return n ? 16 + 32 * n + (mode >= 0 ? (int)offhook_len : 0) : 0;
}

/* V110FIXES: the payload, its mode and the name in one word, so that a start need not make the
   whole file to see that it is the same (it inflated and summed 21 KB) */
static uint32_t made_of(int mode, boot_owner_t const *own)
{
    uint32_t h = (offhook_sum ^ (uint32_t)mode) * 0x01000193 ^ offhook_len;
    if(own) for(unsigned i = 0; i < sizeof *own; i++) h = (h ^ ((uint8_t const *)own)[i]) * 0x01000193;
    return h;
}

/* the header and entries, without the payload's sum */
static void head(uint8_t *buf, int mode, bool start, boot_owner_t const *own)
{
    int n = entries(mode, start), pay = 16 + 32 * n;
    memset(buf, 0, pay);
    memcpy(buf, "CUHF", 4);
    put16(buf + 4, 1);
    put16(buf + 6, n);
    uint8_t *e = buf + 16;
    if(mode >= 0) {
        put16(e, 1);
        put16(e + 2, 0);
        put32(e + 4, pay);
        put32(e + 8, offhook_len);
        put32(e + 12, 0x8C000000);
        put32(e + 16, 0x8C000000 + offhook_entry);
        put32(e + 24, made_of(mode, own));
        e += 32;
    }
    if(start) put16(e, 2);
}

bool oshook_build(uint8_t *buf, int mode, bool start, boot_owner_t const *own)
{
    head(buf, mode, start, own);
    if(mode < 0) return true;
    uint8_t *p = buf + 16 + 32 * entries(mode, start);
    if(zinflate_packed(p, (int)offhook_len, offhook_z, (int)offhook_zlen) != (int)offhook_len) return false;
    put32(p + 8, mode);
    if(own) memcpy(p + offhook_owner, own, sizeof *own);
    uint32_t h = 0x811C9DC5;
    for(uint32_t i = 0; i < offhook_len; i++) h = (h ^ p[i]) * 0x01000193;
    put32(buf + 16 + 20, h);
    return true;
}

#ifdef M2_HOST
#include <stdlib.h>
/* SIM_OSHOOK: the ids the image has (1 id 1 only, as the v1pwr image; 2 id 2
   only; 3 both, as the v1hooks image) */
int oshook_present(void)
{
    char const *s = getenv("SIM_OSHOOK");
    return s ? (atoi(s) & 3) << 1 : 0;
}
#else
int oshook_present(void)
{
    /* the table, read from flash (P1), as the stub has it (hooks.S) */
    uint8_t const *t = (uint8_t const *)0x80B01000;
    if(memcmp(t, "CUHK", 4) || t[4] != 0 || t[5] != 1) return 0;
    char const *v = cg_os_version();
    uint32_t want = !memcmp(v, "02.20.0000", 10) ? 0x0220 : !memcmp(v, "02.00.0000", 10) ? 0x0200 : 0;
    uint32_t tag = (uint32_t)t[8] << 24 | t[9] << 16 | t[10] << 8 | t[11];
    if(!want || tag != want) return 0;
    int slots = t[6] << 8 | t[7], ids = 0;
    for(int i = 0; i < slots && i < 16; i++)
        if(t[16 + 16 * i] == 0 && (t[17 + 16 * i] == 1 || t[17 + 16 * i] == 2))
            ids |= 1 << t[17 + 16 * i];             /* id 1: power-off; V1HOOKS: id 2: start */
    return ids;
}
#endif

/* V103POWER: why Start in CG100+ can't work here, 0 when it can. 1: the OS image
   has no start hook (id 2): an OS from before Casio Unlocked 1.0 (Add apps and
   Update CG100+ never flash the OS). 2: the loader (mpm.bin) is from before the
   start hook: its menu would come up at power-on instead of CG100+. It is told by
   the hand-over tag (0x21, V1OSAPP, 18 Dec), which every loader since the start hook
   (V1HOOKS, 17 Dec) passes on 02.20 and 02.00. Either way the setting did nothing,
   silently. The simulator: SIM_NOSTART=1 or 2, else 0. */
int oshook_start_no(void)
{
#ifdef M2_HOST
    char const *s = getenv("SIM_NOSTART");
    return s ? (atoi(s) == 2 ? 2 : 1) : 0;
#else
    if(!(oshook_present() & 4)) return 1;
    return cg_load_tag(0x21) ? 0 : 2;
#endif
}

/* V200SNAP: written a piece at a time (save.c): 20 KB in one call held the keys for half a second. The old file goes
   first, and the header is written last: one cut short has none, so the hook leaves it alone and the next start
   makes it again. Under way from oshook_begin() until oshook_step() says false */
static savefile_t hook_file = { .name = HOOK_FILE, .exact = true };
bool oshook_busy(void) { return save_busy(&hook_file); }
bool oshook_step(void) { return save_step(&hook_file) > 0; }

void oshook_begin(void)
{
    if(!oshook_present()) return;
    int ids = oshook_present();
    int v = set_v[SI_OSSAVE] ? 2 : set_v[SI_OFFANIM];    /* V200COUNTRY: the OS's own off, which saves (os_save_due) */
    bool start = (ids & 4) && settings_start_on();      /* LOCK: with a password, the extras off too */
    bool restart = start && (ids & 2);       /* V101FIX: ON after any off outside CG100+ opens it */
    /* LOCK: Casio's own off then: with a password every off restarts the OS, and only that off keeps
       Casio's lists and variables through it (the emulator, 02.00: Statistics' List 1 was empty after
       the other). The extras off: likewise */
    if(!os_extras || lock_exists()) v = 2;
    int mode = (ids & 2) && (v != 2 || restart) ? (v == 2 ? 2 : v == 1) : -1;
    if(restart) mode |= 0x100;
    bool want = mode >= 0 || start;
    boot_owner_t *own = mode >= 0 && (mode & 0xff) == 1 ? owner_picture(true) : NULL;
    /* the same: the header and entries, but the sum (what the payload is made of is in them) */
    int cmp = want ? 16 + 32 * entries(mode, start) : 0;
    uint8_t got[16 + 64], is[16 + 64];
    int n = file_read(HOOK_FILE, got, want ? cmp : (int)sizeof got);
    if(want) head(is, mode, start, own);
    if(want && mode >= 0 && n == cmp) memcpy(is + 36, got + 36, 4);
    int size = oshook_size(mode, start);
    bool redo = want ? n != cmp || memcmp(got, is, cmp) : n >= 0;
    uint8_t *buf = want ? malloc(SAVE_CAP(size)) : NULL;
    if(!redo && mode >= 0 && buf) {         /* the power went in its last write: the sum in the header tells (the hook looks too) */
        uint32_t h = 0x811C9DC5;
        int all = file_read(HOOK_FILE, buf, size);
        for(int i = size - (int)offhook_len; i < all; i++) h = (h ^ buf[i]) * 0x01000193;
        put32(is + 36, h);
        redo = all != size || memcmp(got, is, cmp);
    }
    if(redo) {
        if(!want || (buf && oshook_build(buf, mode, start, own))) {
            cg_remote_hold();
            if(n >= 0) file_delete(HOOK_FILE);
            cg_remote_release();
            save_forget(&hook_file);
            if(want) { save_begin(&hook_file, buf, size); buf = NULL; }
        }
    }
    free(buf);
    free(own);
}

void oshook_sync(void)
{
    cg_remote_hold();
    oshook_begin();
    while(oshook_step()) {}
    cg_remote_release();
}
