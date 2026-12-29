/* cg: the add-in's code pages, kept mapped while the OS runs (V101TLB).

   The Casio Unlocked loader copies an add-in of up to 3.4 MiB to RAM and maps it at 0x00300000 with
   64 KiB TLB entries. The OS's own TLB-miss handler doesn't know those pages, so once the OS has
   replaced one of the entries (it does, during file calls and other OS calls), the next instruction
   fetched from that page would go to the OS's handler and crash.

   codemap.c fixes that with gint-cu's flash-mode machinery and two small pieces of our own:
   - a page table of the RAM copy (one PTEL per 4 KiB page, as the loader's flash mode gives one):
     gint-cu's TLB-miss handler maps the pages from it while gint runs;
   - an exception table (codemap.S) that the OS world runs under instead of the OS's own: a TLB miss
     on one of the add-in's pages is mapped from the same table, everything else goes straight on to
     the OS's handlers;
   - at exit, every page is mapped again as the loader left it (64 KiB entries) and the OS's own
     exception table is put back, before gint hands the calculator back.
   Run from flash (the loader's flash mode, for one over 3.4 MiB) the loader already does all of this and
   codemap does nothing. */
#ifndef CG_CODEMAP_H
#define CG_CODEMAP_H

#include <stdbool.h>
#include <stdint.h>

/* At start-up, before any OS call. safe (DEL held): the table only, the OS world keeps its own
   exception table. Returns true when the pages are covered. */
bool cg_codemap_init(bool safe, uint32_t image_size);
/* At exit (sys.c's destructor): the loader's mapping back, the OS's exception table back. */
void cg_codemap_quit(void);
/* The physical address of the code when the loader copied it to RAM and the table above is on, else 0 (from flash) */
uint32_t cg_codemap_phys(void);
/* From flash: the pages that are the add-in's file, without the parts' (gint_cu_flash_pages counts those too) */
int cg_codemap_file_pages(void);

typedef struct {
    int pages;          /* 4 KiB pages in the table (0: not set up) */
    bool os_side;       /* the OS world runs under codemap.S's table */
    uint32_t misses;    /* pages codemap.S mapped while the OS ran */
} cg_codemap_stats_t;
cg_codemap_stats_t cg_codemap_stats(void);

#ifdef CG_CODEMAP_TEST
/* Tests only: drop the code's TLB entries and switch to the OS world (codemap.c) */
void cg_codemap_test(void);
#endif

/* V200CORE: the pages of a part (PARTS in cg100.cmake), whose addresses the linker gave: with mem (from the heap, whole pages, on a
   page) they are that memory from now on, with NULL they are empty again and the memory can be freed. false: this add-in runs from
   flash, or has no such addresses. Whoever writes code there: ocbwb, synco, icbi, as ever */
bool cg_codemap_part(void *addr, uint32_t size, void *mem);
/* V201CACHE: where in a block of memory (CG_PLACE - 1 bytes longer than what it is for) the memory for addr has to begin.
   The data cache finds a line by bits 5 to 12 of its address and knows it by its place in RAM. The OS's flush (0x80020474: before
   every power-off, and our cu_cache_flush before each sum of giac's) reads the place from the line and writes back at that address:
   a line whose two addresses differ in bit 12 is not found, stays unwritten, and is then thrown away with the rest. So memory that
   is written at a second address has the same bit 12 at both. An emulator without caches can't show it (Sayer's calculator,
   26 Dec: 9 x 9 in CAS had a wrong answer, then a crash). cg_codemap_part takes no other memory. */
#define CG_PLACE 0x2000u
static inline uint8_t *cg_codemap_place(void const *addr, void *raw)
{
    return (uint8_t *)raw + (((uint32_t)(uintptr_t)addr - (uint32_t)(uintptr_t)raw) & (CG_PLACE - 1));
}
/* V200GIAC: n pages of 4 KiB from addr on (behind every part's addresses) are these pieces of a file in flash (file_pages, cg.h); NULL: they
   are empty again. The OS moves files whenever it writes storage, so they are good until the next call of the OS and have to be
   empty by then: whoever uses them asks where they are before every use (cgos/src/giac_run.c). false: no memory for the table */
bool cg_codemap_pages(void *addr, int n, uint32_t const *pages);

#endif
