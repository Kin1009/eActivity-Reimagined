/* The late packs: all the constants (tables and text) of the files that CMakeLists.txt lists as LATE are in the add-in
   deflated, and unpacked to where the code expects them when their app is first used, not at the start.
   LATE(name); unpacks that pack, if it is not there. It can't fail: the room is there from the start (static RAM, or for SHARE and HEAP
   memory lib/codemap.c takes from the heap before main()), and so is the decoder's (zinflate_late).
   Every function that other files call, or whoever reads their tables, says it first (tests/latetest.py checks that:
   there the constants can't be read until then). In the simulator and the giac build the constants are as they are.

   The packs under SHARE take turns in one area (Solve a Question, or one of the science subjects). What makes that safe:
   - A pack always comes back to the same addresses with the same bytes, so what its own files keep of it (a form, a
     table's row) is good again whenever their code runs.
   - LATE(name) lasts until the function it is in returns: if a pack was at work outside, that one is put back then. So
     whatever a screen of one pack opens, its own constants are there when it goes on.
   - Nothing outside a pack's files may keep a pointer into it. What they need for longer is a copy: late_text(), and
     the names and search words of the science forms (sci.c, the index). tests/latetest.py looks for such pointers in
     all the memory at each change, and the pack that is not there can't be read.

   LATE_CODE: the machine code of a file may be in its pack too, behind the constants (30 % smaller there). The same rules make
   that safe, for a function is then one more thing in the pack: it is only called through a table of the pack (a form's calc,
   graph, sync; xa_calls, em_calls), by a function that is always there and has said LATE. So: no function of such a file is named in another file, none
   is given to anyone who keeps it, and none runs from an interrupt. lib/coldlink.py ends the build if anything outside the pack holds
   the address of a function in it; tests/latetest.py has it can't run until it is asked for. */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t *ram; int32_t *done; int32_t len, zlen, share; uint8_t const *z; uint8_t *code; } late_t;     /* (made by lib/coldlink.py) */
#if defined CG_COLD || defined CG_LATE_TEST
typedef struct { late_t const *was, *part; } late_in_t;
late_in_t late_enter(late_t const *p);                  /* (NULL: nothing to do); what was at work; a part (parts.h) is in use until late_leave */
void late_leave(late_in_t *in);
uint8_t *late_copy(late_t const *p);                    /* the pack in a block of the heap (free it), not in its place; NULL: no memory */
char const *late_text(char const *s);                   /* a copy of a name (63 letters at most), for 8 calls */
#define LATE_PACK(name) (&late_##name)
#define LATE_NAME2(a, b) a##b
#define LATE_NAME(a, b) LATE_NAME2(a, b)
#define LATE_TAKE(p) __attribute__((cleanup(late_leave))) late_in_t LATE_NAME(late_was, __LINE__) = late_enter(p)
#define LATE(name) extern late_t const late_##name; LATE_TAKE(&late_##name)
#else
#define LATE_PACK(name) ((late_t const *)NULL)
#define LATE_TAKE(p) do { } while(0)
#define LATE(name) do { } while(0)
#define late_copy(p) ((uint8_t *)NULL)
#define late_text(s) (s)
#endif

/* Those with a place of their own (not SHARE) are unpacked at the first quiet moments of the key wait, one at each (keywait.c), so the
   first letter of a search does not wait for them; whoever is quicker unpacks them by LATE() as ever. late_quiet: all are there. */
extern uint8_t late_quiet;
void late_step(void);
/* Their packed bytes and the text's are not read again after that, and they lie in the RAM the loader copied the add-in to: size bytes of
   it as uncached (P2) RAM for a DMA, from a multiple of 32; NULL: not yet, too much, or CG100+ runs from flash. One user: the first
   picture of the power-off (offfx.c). The loader copies the add-in again at every start */
void *packed_ram(uint32_t size);
