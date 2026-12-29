/* V200REAL: the heap when it runs short (memroom.c) */
#ifndef MEMROOM_H
#define MEMROOM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void mem_start(void);       /* at the start: from then on a malloc that would fail closes idle parts */

/* One area of the heap as it is now, counted block by block. false: there is no area i (0 on), or no more */
typedef struct {
    char const *name;
    uint32_t start, end, free, largest;     /* bytes; largest: the biggest block that malloc could give */
    int blocks;                             /* in use */
    bool whole;                             /* the chain of blocks is as it should be: false says something wrote over it */
} mem_area_t;
bool mem_area(int i, mem_area_t *out);
bool mem_big(mem_area_t *out);              /* the area the parts lie in, "_ld1" */
uint32_t mem_smallest(uint32_t least);      /* ... its smallest free block of at least so many bytes, 0: none */
uint32_t mem_largest(void);                 /* of all the areas */
uint32_t mem_refused(void);                 /* the last request that got nothing (its bytes; 0: none yet) */

#endif
