/* V1PWR: CG100+'s power-off outside CG100+ too, through the Casio Unlocked OS
   image's hook (cu-loader src/blob/hooks.S; hook/offhook.c) */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "boot.h"

/* the payload (offhook_bin.c, built by hook/build.sh) */
extern uint8_t const offhook_z[];       /* V110FIXES: a zlib stream of offhook_len bytes */
extern uint32_t const offhook_len, offhook_need, offhook_entry, offhook_zlen, offhook_sum, offhook_owner;

/* the ids the OS image's hook table has (layout 1, this OS version's), as a
   mask: 1 << 1 power-off, 1 << 2 start (V1HOOKS); 0 no table. The simulator:
   SIM_OSHOOK (1 power-off only, as the v1pwr image; 3 both) */
int oshook_present(void);

/* \\fls0\CUHOOKS.BIN as Display Settings > Power-off wants it: the payload with the style's
   mode; Casio (or the extras off) no file.
   V1HOOKS: and as Start in CG100+ wants it: On (with the extras) an entry with
   id 2, so the image's start hook opens CG100+ at a cold start.
   Written or deleted only when it differs (the header and its sum), and only
   when the image has the hook. At start and when the setting changes. */
void oshook_sync(void);
void oshook_begin(void);        /* V200SNAP: the same, a piece at a time */
bool oshook_step(void);         /* true while there is more */
bool oshook_busy(void);

/* V103POWER: why Start in CG100+ can't work here: 0 it can, 1 the OS image has
   no start hook (id 2), 2 the loader is older than it (the simulator: SIM_NOSTART=1
   or 2). System > CG100+ and the welcome tour say so (sys_start_no, sysapp.c)
   instead of a switch that does nothing; it stays Off. */
int oshook_start_no(void);

/* the file's bytes for a mode (1 the picture, 0 black, 2 nothing drawn: the OS's own off message, V200ANIM: 3 the packed
   picture still (still_n bytes) and 4 Your Screen, | the effect << 16;
   -1 no power-off entry; V101FIX: | 0x100: ON restarts the OS, into CG100+)
   and the start entry into buf (oshook_size() bytes, 0: no file); for the tests too */
int oshook_size(int mode, bool start, int still_n);
bool oshook_build(uint8_t *buf, int mode, bool start, boot_owner_t const *own, uint8_t const *still, int still_n);
