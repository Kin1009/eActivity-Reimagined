/* V200READING: a page that is read: notes, a method, a result with its working (os.h).

   Its title is the page's first line. DOWN takes it off the top with the rest, and what is read then has the whole screen under the
   status bar; at the top it is back. A place is a number of lines: 0 the title, 1 the first line of the text at the top of the
   screen, and so on. So nothing is ever cut in half at the top, and one press is one line, as before */
#include "os.h"
#include "theme.h"

int read_line(read_page_t const *r, int p) { return p && !r->stays ? p - 1 : p; }
int read_y(read_page_t const *r, int p) { return p && !r->stays ? READ_TOP + 2 : r->body; }       /* (2: a root or a tall bracket stands a pixel over its line, and the status bar is black) */

int read_fits(read_page_t const *r, int p)
{
    int i = read_line(r, p), i0 = i, y = read_y(r, p);
    while(i < r->n && y + r->high(i) <= r->end) y += r->high(i++);
    return i > i0 || i >= r->n ? i : i + 1;
}

int read_last(read_page_t const *r)
{
    if(!r->n || read_fits(r, 0) >= r->n) return 0;
    int i = r->n, y = read_y(r, 1);
    while(i > 0 && y + r->high(i - 1) <= r->end) y += r->high(--i);
    if(i == r->n) i--;                      /* (a line higher than the page) */
    return r->stays ? i : i + 1;
}

int read_key(read_page_t const *r, int k, int p)
{
    int const last = read_last(r), was = p;
    if(k == K_UP) p--;
    if(k == K_DOWN) p++;
    if(k == K_PGDOWN) {                     /* the last whole line is the next page's first */
        p = read_fits(r, p) - 1 + !r->stays;
        if(p <= was) p = was + 1;
    }
    if(k == K_PGUP) {                       /* the first line on show is the last whole one of the page before */
        int i = read_line(r, p);
        while(p > 0 && read_fits(r, p - 1) > i) p--;
        if(p == was) p--;
    }
    if(p > last) p = last;
    if(p < 0) p = 0;
    page_on(k, p, last + 1);
    return p;
}

void read_bar(read_page_t const *r, int p)
{
    if(!read_last(r)) return;
    int const t = !r->stays, y = t ? READ_TOP : r->body, track = r->end - 2 - y, all = r->n + t;
    int y0 = y + track * p / all, y1 = y + track * (read_fits(r, p) + t) / all - 1, x = FR_X + LIST_SB_X;
    if(y1 < y0 + 3) y1 = y0 + 3;
    drect(x, FR_Y + y0, x, FR_Y + y1, OS_BLACK);
    drect(x - 1, FR_Y + y0 + 1, x + 1, FR_Y + y1 - 1, OS_BLACK);
}
