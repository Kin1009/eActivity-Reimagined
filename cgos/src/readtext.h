/* V200FONT: the letters of what is read: notes, results in lines, Help (docs/cudb.md, docs/ARCHITECTURE.md).

   CASIO's fonts in three sizes: the narrow one, the menus' and Calculate's large letters set close ([+] and [-] on every page that uses this). With
   the + off: the menu font only. Menus, titles, lists and maths: os_text and math2d.

       rt_page();                                  first in a page's layout and in its drawing
       h = rt_high();                              a line's height
       rt_text(x, y, colour, text, bold);          y: the line's top row; the text as it is drawn (TR() for our own English)
       rt_sign();                                  last in the drawing: which size, after [+] or [-]
       if(rt_key(k)) lay the page out again        in its keys
       it[n++] = rt_item();  ...  rt_choose(behind)    Text Size in its TOOLS, if rt_sized() */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "os.h"

enum { RT_SMALL, RT_NORMAL, RT_LARGE, RT_SIZES };
void rt_page(void);
bool rt_sized(void);                    /* it has the three sizes: the + is on (after rt_page) */
int rt_size(void);                      /* RT_* */
void rt_at_most(int size);              /* a table too wide for the page: no letters above that size, until RT_LARGE is said again */
int rt_high(void);                      /* 18, 20, 26 */
int rt_base(void);                      /* the base line, from a line's top */
int rt_text(int x, int y, uint16_t color, char const *s, bool bold);       /* panel coordinates, as os_text; gives the width */
int rt_width(char const *s, bool bold);
bool rt_key(int k);                     /* [+] or [-], taken; true: another size, lay it out again */
int rt_hold(int at);                    /* the place (a page's own number) at the first of several size keys in a row: up and down again is where it was */
/* V210NOTES: the words in a drawing: the narrow letters whatever size is chosen, for a drawing's places are fixed */
#define RT_LABEL_H 16
int rt_label(int x, int y, uint16_t color, char const *s, bool bold);
int rt_label_width(char const *s, bool bold);
void rt_sign(void);
popitem_t rt_item(void);
bool rt_choose(void (*behind)(void));   /* true: another size */
bool rt_tools(int k, void (*behind)(void));     /* a page with nothing else in its TOOLS: [+], [-] and TOOLS, taken; true: another size */
