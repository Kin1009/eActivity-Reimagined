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
   Run from flash (the loader's flash mode, the giac build) the loader already does all of this and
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

#endif
