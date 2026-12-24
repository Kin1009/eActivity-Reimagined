/* CG100+: a letter where a tool wants a number (letters.h) */
#include "letters.h"
#include "eval.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

char const lt_why[] = "Type a number here, not a letter";
bool lt_ask;
static uint32_t used;

void lt_begin(void) { used = 0; }

int lt_value(char const *ascii, double *v)
{
    if(!ev_value(ascii, v)) {
        /* K/A or ln K with nothing stored: the letter is why, not the value it came to */
        int err = ev_value_err;
        uint32_t m = err == EV_SYNTAX ? 0 : ev_letters(ascii);
        ev_value_err = err;
        for(int i = 0; i < 29; i++) if((m >> i & 1) && ev_vars[i].d == 0 && !ev_vars[i].im && !ev_vars[i].kind) return LT_LETTER;
        return LT_BAD;
    }
    uint32_t m = ev_letters(ascii);
    for(int i = 0; i < 29; i++) if((m >> i & 1) && ev_vars[i].d == 0) return LT_LETTER;
    used |= m;
    return LT_OK;
}

static char const *note(uint32_t m, char const *end)
{
    static char t[64];
    int n = 0;
    t[0] = 0;
    for(int i = 0; i < 29; i++) {
        if(!(m >> i & 1)) continue;
        char v[32], name[3] = { (char)('A' + i), 0, 0 };
        if(i == 26) strcpy(name, "x");
        if(i == 27) strcpy(name, "\xe6\x47");
        if(i == 28) strcpy(name, "r");
        ev_num_text(ev_vars[i].d, 10, '\x87', v, sizeof v);
        /* (more than fit: "..."; a field with that many letters is no question's) */
        if(n + strlen(v) + 8 + strlen(end) >= sizeof t) { n += snprintf(t + n, sizeof t - n, "..."); break; }
        n += snprintf(t + n, sizeof t - n, "%s%s=%s", n ? ", " : "", name, v);
    }
    if(n) snprintf(t + n, sizeof t - n, "%s", end);
    return t;
}
char const *lt_note(void) { return note(used, " (stored)"); }

char const *lt_note_of(char const *ascii, unsigned but)
{
    uint32_t m = ev_letters(ascii) & ~but, zero = 0;
    for(int i = 0; i < 29; i++) if((m >> i & 1) && ev_vars[i].d == 0) zero |= 1u << i;
    return zero ? note(zero, " (nothing stored)") : note(m, " (stored)");
}
