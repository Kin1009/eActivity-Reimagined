/* V200REAL: memory that runs short is taken back from the parts nothing runs in, whoever asks for it.

   An open part (parts.h) keeps its memory until something needs it. Only opening another part, and Python, used to
   ask for it back; every other malloc() got nothing while more than a megabyte lay in parts that were only open: 3D
   Graph drew an empty box, Python said "Memory ERROR", a picture that could not be unpacked was drawn from address 0.
   So the area the parts lie in ("_ld1", the big one) gets a malloc of its own here: gint's, and when that has
   nothing, the other areas, then the part used least recently is closed, and again. (Through the area's own functions, not by the
   linker's --wrap: gint is link-time optimised with the rest, and its malloc() went past a wrapped kmalloc().)

   Not from an interrupt or with interrupts off (SR.IMASK or SR.BL set: closing a part changes the page table), and not
   when all that could be closed would not be enough. A part with code running in it, or its tables in use, is never
   closed (parts.c, busy). */
#include "memroom.h"
#include "parts.h"
#include <string.h>

#ifndef M2_HOST
#include <gint/kmalloc.h>

static uint32_t refused;
static void *(*heap_malloc)(size_t, void *), *(*heap_realloc)(void *, size_t, void *);     /* gint's (the same two for every area) */
/* Tests only: 1 closes every idle part at each request, so that whoever keeps an address in one is found out */
uint8_t volatile mem_stress;

static bool quiet_place(void)
{
    uint32_t sr;
    __asm__("stc sr, %0" : "=r"(sr));
    return !(sr & 0x100000F0u);
}

static void *elsewhere(size_t size)
{
    static char const *const names[] = { "_ld2", "_ld3", "_ld4" };
    void *p = NULL;
    for(int i = 0; i < 3 && !p; i++) {
        kmalloc_arena_t *a = kmalloc_get_arena(names[i]);
        if(a) p = a->malloc(size, a->data);         /* (kfree finds the area by the address) */
    }
    return p;
}

static bool can_help(size_t size)
{
    mem_area_t a;
    return quiet_place() && mem_big(&a) && a.free + parts_idle() >= size;
}

static void *room_malloc(size_t size, void *data)
{
    if(mem_stress && quiet_place()) while(parts_close_one()) { }
    void *p = heap_malloc(size, data);
    if(p) return p;
    p = elsewhere(size);
    if(!p && can_help(size)) while(!p && parts_close_one()) p = heap_malloc(size, data);
    if(!p) refused = size;
    return p;
}

/* A block that can't grow in its own area: gint's krealloc() then takes a new one anywhere and copies, but never frees the old one,
   which is lost until CG100+ ends (and it reads past the old one's end). So it is done here, for every area */
static void *room_realloc(void *was, size_t size, void *data)
{
    void *p = heap_realloc(was, size, data);
    if(p || !(p = kmalloc(size, NULL))) return p;
    uint32_t had = ((uint32_t const *)was)[-1] & 0xFFFFFFu;     /* (its bytes: the word before it, as in mem_area) */
    memcpy(p, was, had < size ? had : size);
    kfree(was);
    return p;
}

void mem_start(void)
{
    static char const *const names[] = { "_uram", "_ld1", "_ld2", "_ld3", "_ld4" };
    kmalloc_arena_t *big = kmalloc_get_arena("_ld1");
    if(!big || heap_malloc) return;
    heap_malloc = big->malloc;
    heap_realloc = big->realloc;
    big->malloc = room_malloc;
    for(int i = 0; i < 5; i++) {
        kmalloc_arena_t *a = kmalloc_get_arena(names[i]);
        if(a && a->realloc == heap_realloc) a->realloc = room_realloc;
    }
}

uint32_t mem_refused(void) { return refused; }

static uint32_t least_, smallest;
/* gint's heap (its kmalloc/arena_gint.c): 16 list heads and a pointer, 7 words of statistics, then block after block, each a word
   (bit 26 the last, bit 25 in use, bits 0-23 its bytes) and its bytes. Only read, and never outside the area: a crash asks too */
bool mem_area(int i, mem_area_t *out)
{
    static char const *const names[] = { "_uram", "_ld1", "_ld2", "_ld3", "_ld4" };
    for(int k = 0; k < 5; k++) {
        kmalloc_arena_t *a = kmalloc_get_arena(names[k]);
        if(!a || i--) continue;
        uint32_t lo = (uint32_t)(uintptr_t)a->start, hi = (uint32_t)(uintptr_t)a->end, at = lo + 24 * 4;
        *out = (mem_area_t){ names[k], lo, hi, 0, 0, 0, false };
        if((lo & 3) || lo < 0x8C000000u || hi > 0x8C800000u || hi <= at) return true;
        while(at + 4 <= hi) {
            uint32_t v = *(uint32_t const *)(uintptr_t)at, n = v & 0xFFFFFFu;
            if((n & 3) || n > hi - at - 4) return true;
            if(v & 1u << 25) out->blocks++;
            else { out->free += n; if(n > out->largest) out->largest = n; if(n >= least_ && (!smallest || n < smallest)) smallest = n; }
            at += 4 + n;
            if(v & 1u << 26) { out->whole = at == hi; return true; }
        }
        return true;
    }
    return false;
}
#else
static uint32_t least_, smallest;
void mem_start(void) { }
uint32_t mem_refused(void) { return 0; }
bool mem_area(int i, mem_area_t *out) { (void)i; (void)out; return false; }
#endif

uint32_t mem_smallest(uint32_t least)
{
    mem_area_t a;
    least_ = least;
    smallest = 0;
    return mem_big(&a) ? smallest : 0;
}
bool mem_big(mem_area_t *out)
{
    smallest = 0;
    for(int i = 0; mem_area(i, out); i++) { if(!strcmp(out->name, "_ld1")) return true; smallest = 0; }
    return false;
}
uint32_t mem_largest(void)
{
    mem_area_t a;
    uint32_t n = 0;
    for(int i = 0; mem_area(i, &a); i++) if(a.largest > n) n = a.largest;
    return n;
}
