/* CGOS: System > Country (V200COUNTRY): country.h says what it changes.

   The OS keeps it in one word of its RAM beside the language's two (lang.c), and saves the three together, in its own
   off only (os_save_due, settings.c). Its setter
   (0x8029D366, OS 02.20; the same word in 02.00) writes the word and nothing else. Its numbers: 0 International,
   2 United Kingdom, 4 United States, 7 Portugal (1, 5 and 6 are other models' and other countries', not in the menu). */
#include "country.h"
#include "lang.h"
#include "settings.h"
#include "os.h"
#include <stdlib.h>
#include <string.h>

uint8_t country_cur = CTRY_UK;

static uint8_t const os_number[CTRY_COUNT] = { 0, 7, 2, 4 };

/* SI_REGION: 0 (a CG100P.CFG from before 2.0.0) and 1: the OS's country, whatever it is; 2 + n: country n, when the
   OS's RAM is not as expected; CHOSEN + 4 * w + n: country n, chosen here over the OS's w, until the OS has saved it */
#define CHOSEN 16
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

bool country_os200(void)
{
    static int8_t is = -1;      /* (asked once: HOME asks for every cell's place) */
    if(is < 0) {
#ifdef M2_HOST
        char const *v = getenv("SIM_OSVER");
#else
        char const *v = cg_os_version();
#endif
        is = v && !memcmp(v, "02.00", 5);
    }
    return is;
}

bool home_has(int app) { return app != ECON5 || !country_os200(); }

void country_choose(int c)
{
    country_cur = (uint8_t)c;
    int before = country_os_word();
    if(!os_set(os_number[c])) set_v[SI_REGION] = 2 + c;
    else if(country_os_word() == before) { if(set_v[SI_REGION] < CHOSEN) set_v[SI_REGION] = 1; }
    else {
        /* (chosen twice before the OS saved: what it still has in its flash is the first one's) */
        int s = set_v[SI_REGION], old = s >= CHOSEN && (set_v[SI_OSSAVE] & 1) ? (s - CHOSEN) / 4 : before;
        set_v[SI_REGION] = (uint8_t)(CHOSEN + 4 * old + c);
        os_save_due();
    }
    calc_save_settings();
}

void country_start(bool fresh)
{
    int w = country_os_word(), s = set_v[SI_REGION];
    if((fresh || s == 0) && w >= 0) s = set_v[SI_REGION] = 1;
    if(s >= CHOSEN) {
        int c = (s - CHOSEN) % 4, old = (s - CHOSEN) / 4;
        /* RESTART or a battery change came before the OS's own off: its RAM is as it was, so what was chosen is put back */
        if((set_v[SI_OSSAVE] & 1) && w == old && os_set(os_number[c])) w = os_number[c];
        if(!(set_v[SI_OSSAVE] & 1)) set_v[SI_REGION] = 1;
        s = 1;
    }
    country_cur = s >= 2 && s < 2 + CTRY_COUNT ? s - 2 : CTRY_UK;
    if(s != 1 || w < 0) return;
    country_cur = CTRY_INT;             /* (as the OS shows a number that has no order of its own) */
    for(int c = 0; c < CTRY_COUNT; c++) if(os_number[c] == w) country_cur = (uint8_t)c;
}
