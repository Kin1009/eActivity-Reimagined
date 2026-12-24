/* CGOS: CG100+'s own words in the OS's languages (V200LANG: the machine; the words: V200LANGTEXT).

   A line is the English text and its French, Spanish, Portuguese, Italian and Dutch, in the OS's character codes
   (e acute E6 0A: tools/langlist.py writes them from UTF-8). Lines in strcmp's order. A text with numbers or names
   in it is a pattern: %d takes a number (a sign and digits), %s anything; they come in the same order in every
   language ("Row %d of %d"). NULL: English for now. */
#include "lang.h"
#include <string.h>

typedef struct { char const *en, *t[LANG_COUNT - 1]; } own_t;

static own_t const own[] = {
#include "lang_own.inc"
    { NULL, { NULL } }
};
#define OWN ((int)(sizeof own / sizeof *own) - 1)

/* s against pattern p; the pieces' places in at (up to 6). 1: it matches */
static bool match(char const *p, char const *s, char const **at, int *len, int n)
{
    while(*p) {
        if(p[0] == '%' && (p[1] == 'd' || p[1] == 's')) {
            bool num = p[1] == 'd';
            p += 2;
            if(n == 6) return false;
            int l = 0;
            if(num) {
                if(s[l] == '-') l++;
                while(s[l] >= '0' && s[l] <= '9') l++;
                if(!l || (l == 1 && s[0] == '-')) return false;
                at[n] = s; len[n] = l;
                s += l; n++;
                continue;
            }
            for(l = (int)strlen(s); l > 0; l--) {
                at[n] = s; len[n] = l;
                if(match(p, s + l, at, len, n + 1)) return true;
            }
            return false;
        }
        if(*p++ != *s++) return false;
    }
    if(*s) return false;
    if(n < 6) at[n] = NULL;
    return true;
}

char const *lang_own(char const *en, int lang)
{
    int lo = 0, hi = OWN - 1;
    while(lo <= hi) {
        int m = (lo + hi) / 2, c = strcmp(own[m].en, en);
        if(!c) return own[m].t[lang - 1];
        if(c < 0) lo = m + 1; else hi = m - 1;
    }
    for(int i = 0; i < OWN; i++) {
        char const *p = strchr(own[i].en, '%');
        if(!p || strncmp(own[i].en, en, (size_t)(p - own[i].en))) continue;
        char const *at[7]; int len[7];
        if(!own[i].t[lang - 1] || !match(own[i].en, en, at, len, 0)) continue;
        static char out[16][96];
        static int turn;
        char *o = out[turn = (turn + 1) & 15];
        int n = 0, k = 0;
        for(char const *t = own[i].t[lang - 1]; *t && n < 95; t++)
            if(t[0] == '%' && (t[1] == 'd' || t[1] == 's')) {
                for(int j = 0; j < len[k] && n < 95; j++) o[n++] = at[k][j];
                k++; t++;
            }
            else o[n++] = *t;
        o[n] = 0;
        return o;
    }
    return NULL;
}
