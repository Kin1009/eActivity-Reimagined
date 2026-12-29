/* V200REAL: a freeze ends in a record and a way out.

   On a calculator that hangs there is nothing to see and nothing to send: RESTART, and the next start knows no more than
   that. So a timer of its own looks every 2 s whether anybody has looked at the keys (lib/keys.c counts), or some
   work has said on the screen that it goes on (busy.c). If not for 20 s:
   - a record for CG100P.LOG (elog.c): the calls that lead to where it hangs, the app, the memory, the last keys
   - the bottom of the screen says so. AC leaves CG100+; the record is written at the next start. If the program goes on
     by itself the message goes with the next key wait, and the record says that too.
   A key wait puts the look off before it sleeps (rest): a waiting screen costs no wake-up for it.
   Its interrupt has a level over the USB module's (8), where a calculator hung on 24 Dec, and it runs on in the key wait's
   sleep, where the clock's own tick is stopped. Nothing helps in Casio's OS (its own
   interrupts are in charge then: lib/cg.h, cg_mark) or with all interrupts off. */
#include "os.h"
#include "stall.h"

#ifndef M2_HOST
#include "elog.h"
#include "osfont.h"
#include "keepscr.h"
#include <gint/cpu.h>
#include <gint/drivers/r61524.h>
#include <gint/intc.h>
#include <gint/mpu/tmu.h>
#include <gint/timer.h>
#include <stdlib.h>
#include <string.h>

#define LOOK_MS 2000
#define STILL_MS 20000              /* so long without a key looked at */
#define AC_MS   30
#define LEVEL   10                  /* its interrupt's; USB: 8 */
#define TICKS(ms) ((ms) * 32768 / 1000)
#define BOX_H   40
#define KEYSC ((volatile uint16_t *)0xa44b0000)

extern bool volatile work_in_giac;
uint32_t volatile stall_alive;
static enum { RUNS, TOLD, WENT_ON } volatile state;
static int timer = -1;
static uint32_t looks_were, at;
static int still;
static bool ac_was;

/* (an ETMU takes a write only between two of its 32768 Hz steps) */
static void count_from(uint32_t t)
{
    for(int i = 0; i < 100 && SH7305_ETMU[timer - 3].TCNT != t; i++) SH7305_ETMU[timer - 3].TCNT = t;
}
static void every(uint32_t t)
{
    timer_reload(timer, t);
    count_from(t);
}

/* a key wait is about to sleep: the next look is put off, so that it does not wake the calculator every 2 s for nothing.
   If the sleep does not end (an interrupt that hangs) it still comes */
static void rest(void)
{
    if(state != TOLD && SH7305_ETMU[timer - 3].TCNT < TICKS(LOOK_MS)) count_from(TICKS(2 * LOOK_MS));
}

/* over the bottom of the panel, by the CPU; VRAM is as it was after it */
static void tell(void)
{
    int y = DHEIGHT - BOX_H, size = BOX_H * DWIDTH * 2;
    uint16_t *row = gint_vram + DWIDTH * y;
    void *keep = keep_spare(size);
    if(keep) memcpy(keep, row, size);
    for(int i = 0; i < BOX_H * DWIDTH; i++) row[i] = i < DWIDTH * 2 ? OS_WHITE : OS_BLACK;
    os_text(10, y + 5, OSF_MENU, OS_WHITE, "CG100+ is not answering");
    os_text(10, y + 22, OSF_MENU, OS_WHITE, "AC: leave CG100+");
    r61524_display(gint_vram, y, BOX_H, R61524_CPU);
    if(keep) memcpy(row, keep, size);
}

static int look(void)
{
    uint32_t n = cg_key_looks + stall_alive, now = cg_ms();
    int gone = (int)(now - at);
    at = now;
    if(n != looks_were || work_in_giac) {   /* (giac's own AC: keywait.c) */
        looks_were = n;
        still = 0;
        if(state == TOLD) { state = WENT_ON; every(TICKS(LOOK_MS)); }
        return TIMER_CONTINUE;
    }
    if(state != TOLD) {
        /* (an off, or a long call of the OS, is one look late: not that long without a key) */
        still += gone > 2 * LOOK_MS ? 2 * LOOK_MS : gone;
        if(still < STILL_MS) return TIMER_CONTINUE;
        elog_stall(__builtin_frame_address(0));
        tell();
        ac_was = true;
        state = TOLD;
        every(TICKS(AC_MS));
        return TIMER_CONTINUE;
    }
    bool ac = KEYSC[0] & 1;                 /* row 0, column 0 */
    if(ac && !ac_was) {
        /* out of whatever interrupt this is in: the way back to the loader waits for some of its own */
        intc_priority(INTC_USB, 0);
        timer_stop(timer);
        cpu_sr_t sr = cpu_getSR();
        sr.IMASK = 0;
        cpu_setSR(sr);
        abort();
    }
    ac_was = ac;
    return TIMER_CONTINUE;
}

void stall_start(void)
{
    static uint8_t const names[] = { INTC_ETMU_TUNI0, INTC_ETMU_TUNI1, INTC_ETMU_TUNI2, INTC_ETMU_TUNI3, INTC_ETMU_TUNI4, INTC_ETMU_TUNI5 };
    timer = timer_configure(TIMER_ETMU, LOOK_MS * 1000, GINT_CALL(look));
    if(timer < 3) return;
    intc_priority(names[timer - 3], LEVEL);
    looks_were = cg_key_looks;
    at = cg_ms();
    timer_start(timer);
    cg_idle_hook = rest;
}

void stall_back(void)
{
    if(state != WENT_ON) return;
    state = RUNS;
    elog_error("... and went on by itself");
    dupdate();
}
#else
void stall_start(void) {}
void stall_back(void) {}
#endif
