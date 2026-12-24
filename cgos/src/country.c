/* CGOS: System > Country (V200COUNTRY): country.h says what it changes.

   The OS keeps it in one word of its RAM beside the language's two (lang.c), and saves the three together, in its own
   off only (os_save_due, settings.c). Its setter
   (0x8029D366, OS 02.20; the same word in 02.00) writes the word and nothing else. Its numbers: 0 International,
   2 United Kingdom, 4 United States, 7 Portugal (1, 5 and 6 are other models' and other countries', not in the menu). */
#include "country.h"
#include "lang.h"
#include "settings.h"
#include <string.h>

uint8_t country_cur = CTRY_UK;

static uint8_t const os_number[CTRY_COUNT] = { 0, 7, 2, 4 };

/* SI_REGION: 0 United Kingdom (a CG100P.CFG from before 2.0.0: nothing moves for its owner), 1 the OS's country,
   whatever it is; 2 + n: country n, when the OS's RAM is not as expected */
#ifdef M2_HOST
int sim_os_country = 2;                 /* sim.c: the OS's */
int country_os_word(void) { return sim_os_country; }
static bool os_set(int w) { if(sim_os_country < 0) return false; sim_os_country = w; return true; }
#else
#define OS_COUNTRY ((uint32_t volatile *)0xFD801428)
/* lang_os: the language's words agree with the OS's image, so the RAM round them is laid out as known */
int country_os_word(void)
{
    if(lang_os() < 0) return -1;
    uint32_t w = *OS_COUNTRY;
    return w < 8 ? (int)w : -1;
}
static bool os_set(int w)
{
    if(country_os_word() < 0) return false;
    *OS_COUNTRY = (uint32_t)w;
    return true;
}
#endif

#ifdef M2_HOST
#include <stdlib.h>
static char const *cg_os_version(void) { char const *v = getenv("SIM_OSVER"); return v ? v : "02.20.0000"; }
#else
#include "cg.h"
#endif

/* fx-CG100 screenshots of both versions: the two orders are Casio's own */
bool country_os200(void)
{
    static int8_t is = -1;
    if(is < 0) is = !memcmp(cg_os_version(), "02.00", 5);
    return is;
}

void country_choose(int c)
{
    country_cur = (uint8_t)c;
    int before = country_os_word();
    set_v[SI_REGION] = os_set(os_number[c]) ? 1 : 2 + c;
    calc_save_settings();
    if(country_os_word() != before) os_save_due();
}

void country_start(bool fresh)
{
    int w = country_os_word(), s = set_v[SI_REGION];
    if(fresh && w >= 0) s = set_v[SI_REGION] = 1;
    country_cur = s >= 2 && s < 2 + CTRY_COUNT ? s - 2 : CTRY_UK;
    if(s != 1 || w < 0) return;
    country_cur = CTRY_INT;             /* (as the OS shows a number that has no order of its own) */
    for(int c = 0; c < CTRY_COUNT; c++) if(os_number[c] == w) country_cur = (uint8_t)c;
}
