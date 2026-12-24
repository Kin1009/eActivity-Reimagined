/* cg: the add-in's code pages, kept mapped while the OS runs (V101TLB). See codemap.h. */
#include "codemap.h"
#include "cg.h"
#include "clock.h"

#if defined(GINT_CU_FLASH)
#include <gint/cpu.h>
#include <gint/drivers.h>
#include <gint/drivers/states.h>
#include <gint/kmalloc.h>
#include <gint/mmu.h>
#include <gint/gint.h>
#include <string.h>

#define BASE      0x00300000u
#define PTEL_4K   0x17Cu        /* V | SZ0 | PR=3 | C | D (the loader's) */
#define PTEL_64K  0x1ECu        /* V | SZ1 | PR=3 | C | D */
#define PPN_MASK  0x1FFFFC00u
#define BLOB_SIZE 0x800
#define LEAVE     0x640         /* codemap.S */
#define D_OFF     0x7C0
enum { D_OSVBR, D_TABLE, D_PAGES, D_URC, D_MISSES, D_PTEL64, D_N64, D_SR, D_PR };

extern char const cg_codemap_blob[], cg_codemap_blob_end[];
extern uint32_t *gint_load_info;            /* gint-cu kernel.c: the loader's tag/value list */
extern gint_world_t gint_world_os;          /* gint: the OS world's saved driver states */
extern gint_driver_t drv_cpu;

static uint32_t *g_table;
static int g_pages;
static uint8_t *g_blob;                     /* P2 address of the 1 KiB-aligned copy, or NULL */
static bool g_os_side;
static uint32_t g_phys;                     /* physical address of the code (RAM) */

static uint32_t volatile *data(void)
{
    return (uint32_t volatile *)(g_blob + D_OFF);
}

/* gint's saved state of the CPU driver in the OS world: its VBR is what the OS gets back at every
   switch out of gint (cpu.c's hsave/hrestore) */
static cpu_state_t *os_cpu_state(void)
{
    if(!gint_world_os) return NULL;
    for(int i = 0; i < gint_driver_count(); i++)
        if(&gint_drivers[i] == &drv_cpu) return gint_world_os[i];
    return NULL;
}

/* The physical address the loader copied the code to: its tag 0x11 (free RAM end: the code address,
   cu-loader SPEC "Launching an add-in" step 6), checked against every 64 KiB page still in the UTLB.
   Without the tag, the first page found there. 0 if neither says. */
static uint32_t code_phys(uint32_t size)
{
    uint32_t tag = 0, found = 0;
    for(int i = 0; gint_load_info && gint_load_info[i]; i += 2)
        if(gint_load_info[i] == 0x11) tag = gint_load_info[i + 1] & 0x1FFFFFFFu;
    for(uint32_t off = 0; off < size; off += 0x10000) {
        uint32_t ps = 0, p = mmu_translate(BASE + off, &ps);
        if(p == (uint32_t)-1) continue;
        uint32_t base = (p & 0x1FFFFFFFu) - off;
        if(tag && base != tag) return 0;    /* not the loader's map: leave it alone */
        if(!found) found = base;
    }
    return tag ? tag : found;
}

static void writeback(void const *p, size_t n)
{
    uintptr_t a = (uintptr_t)p & ~31u, e = (uintptr_t)p + n;
    for(; a < e; a += 32) __asm__ volatile("ocbwb @%0" :: "r"(a) : "memory");
    __asm__ volatile("synco" ::: "memory");
}

bool cg_codemap_init(bool safe, uint32_t image_size)
{
    if(gint_cu_flash_pages) return true;    /* the loader's flash mode: it maps the pages */
    uint32_t phys = code_phys(image_size);
    if(!phys || phys < 0x0C000000u) return false;
    int pages = (int)((image_size + 0xFFF) >> 12);

    /* the table, in P1 RAM (read by the miss handlers with SR.BL = 1: never through the TLB) */
    uint32_t *t = kmalloc(pages * 4, "_ld1");
    if(!t) return false;
    for(int i = 0; i < pages; i++)
        t[i] = ((phys + ((uint32_t)i << 12)) & PPN_MASK) | PTEL_4K;
    writeback(t, pages * 4);
    g_table = t;
    g_pages = pages;
    g_phys = phys;

    /* gint's world: gint-cu's TLB-miss handler maps from the table from now on */
    gint_cu_flash_table = (uint32_t)(uintptr_t)t;
    gint_cu_flash_pages = (uint32_t)pages;

    /* the OS's world: codemap.S's copy, 1 KiB-aligned, run from P2 */
    uint8_t *raw = kmalloc(BLOB_SIZE + 0x400 + 64, "_ld1");
    if(!raw) return true;
    uint8_t *p1 = (uint8_t *)(((uintptr_t)raw + 32 + 0x3FF) & ~(uintptr_t)0x3FF);
    memcpy(p1, cg_codemap_blob, BLOB_SIZE);
    uint32_t *d = (uint32_t *)(p1 + D_OFF);
    d[D_TABLE] = (uint32_t)(uintptr_t)t;
    d[D_PAGES] = (uint32_t)pages;
    d[D_URC] = 0;
    d[D_MISSES] = 0;
    /* at exit: the image's 64 KiB pages as the loader maps them (only if it put them on 64 KiB) */
    uint32_t n64 = (image_size + 0xFFFF) >> 16;
    if(n64 > 54) n64 = 54;
    d[D_PTEL64] = (phys & PPN_MASK) | PTEL_64K;
    d[D_N64] = (phys & 0xFFFF) ? 0 : n64;
    g_blob = (uint8_t *)(((uintptr_t)p1 & 0x1FFFFFFFu) | 0xA0000000u);

    cpu_state_t *s = os_cpu_state();
    if(safe || !s) {
        writeback(p1, BLOB_SIZE);
        return true;
    }
    d[D_OSVBR] = s->VBR;
    writeback(p1, BLOB_SIZE);
    s->VBR = (uint32_t)(uintptr_t)g_blob;   /* the OS world runs under it from the next switch */
    g_os_side = true;
    return true;
}

void cg_codemap_quit(void)
{
    if(!g_blob) return;
    /* the loader's 64 KiB pages, so the few instructions gint runs after handing the OS its own
       exception table back (kquit, start's return) can't miss; then that table back */
    ((void (*)(void *))(g_blob + LEAVE))(g_blob);
    cpu_state_t *s = os_cpu_state();
    if(g_os_side && s && s->VBR == (uint32_t)(uintptr_t)g_blob)
        s->VBR = data()[D_OSVBR];
    g_os_side = false;
    g_blob = NULL;
}

#ifdef CG_CODEMAP_TEST
/* Tests only (lib/codemap.S): every TLB entry of the code dropped, then a world switch whose OS-world
   callback sits on a page of its own, so codemap.S has to map at least that page. */
void cg_codemap_test_drop(uint32_t first, uint32_t end);
__attribute__((noinline, aligned(4096))) static int test_cb(void)
{
    return 0x5A;
}
void cg_codemap_test(void)
{
    if(!g_os_side) return;
    uint32_t a = (uint32_t)(uintptr_t)&cg_codemap_test_drop - BASE + g_phys;
    ((void (*)(uint32_t, uint32_t))(uintptr_t)(a | 0xA0000000u))(BASE, BASE + ((uint32_t)g_pages << 12));
    cg_clock_os();          /* CLK1: as before every OS-world call */
    gint_world_switch(GINT_CALL(test_cb));
}
#endif

cg_codemap_stats_t cg_codemap_stats(void)
{
    return (cg_codemap_stats_t){
        .pages = g_pages,
        .os_side = g_os_side,
        .misses = g_blob ? data()[D_MISSES] : 0,
    };
}

#else   /* a gint without GINT_CU_FLASH (host builds of lib files): nothing to map */

bool cg_codemap_init(bool safe, uint32_t image_size) { (void)safe; (void)image_size; return false; }
void cg_codemap_quit(void) {}
cg_codemap_stats_t cg_codemap_stats(void) { return (cg_codemap_stats_t){ 0 }; }

#endif
