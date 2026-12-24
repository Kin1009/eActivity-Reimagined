/* V200BOOT: Auto Power Off and Backlight with more choices than Casio's (Sayer, 22 Dec 2026).
   Casio's OS has 10 or 60 min and 30 s, 1 or 3 min, in its own RAM (keywait.c, os_casio_*), and nothing else
   is ever written there. With CG100+'s extras the exact time is CG100+'s own (SI_OFFTIME, SI_DIMTIME) and
   Casio's OS gets the nearest it has, for its own screens and apps. With the extras off, Casio's alone count.

   Which one is newer: SI_CASIOTIMES keeps what CG100+ left in Casio's RAM. Something else there at a start was
   picked on Casio's own Power Properties screen: it wins. One case looks the same and is not: Casio's OS puts its
   times in flash only as it powers off (cgemu, OS 02.20), so after a reset or a battery pulled out before the first
   off they are the old ones again. Until that off (or until CG100+ is left, when Casio's screen can be reached)
   PT_UNSAVED is set and the times from before are kept beside it: those ones back are not a new choice. */
#include "os.h"
#include "settings.h"

char const *const pt_off_names[PT_OFFS] = { "1 Min.", "2 Min.", "5 Min.", "10 Min.", "15 Min.", "30 Min.",
    "1 Hour", "2 Hours", "3 Hours" };
char const *const pt_dim_names[PT_DIMS] = { "10 Sec.", "20 Sec.", "30 Sec.", "1 Min.", "2 Min.", "3 Min.",
    "5 Min.", "10 Min." };
static int const off_s[PT_OFFS] = { 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800 };
static int const dim_s[PT_DIMS] = { 10, 20, 30, 60, 120, 180, 300, 600 };
/* the nearest Casio has (as far from two of them: the shorter) */
static uint8_t const off_casio[PT_OFFS] = { 0, 0, 0, 0, 0, 0, 1, 1, 1 };
static uint8_t const dim_casio[PT_DIMS] = { 0, 0, 0, 1, 1, 2, 2, 2 };
static int const casio_off_ms[2] = { 600000, 3600000 }, casio_dim_ms[3] = { 30000, 60000, 180000 };

/* SI_CASIOTIMES: what CG100+ left there (bits 0-2), what was there before it (3-5) */
#define PT_UNSAVED 0x40
#define PT_VALID   0x80
#define OFF_BIT(c) ((c) & 1)
#define DIM_BITS(c) ((c) >> 1 & 3)

static int casio_code(void)
{
    int o = os_casio_off_ms(), d = os_casio_dim_ms(), k = 0;
    while(k < 3 && casio_dim_ms[k] != d) k++;           /* (3: none of Casio's) */
    return (o == casio_off_ms[1]) | k << 1;
}

static bool own(int item, int n) { return os_extras && set_v[item] >= 1 && set_v[item] <= n; }

int os_off_ms(void)
{
    return own(SI_OFFTIME, PT_OFFS) ? off_s[set_v[SI_OFFTIME] - 1] * 1000 : os_casio_off_ms();
}

/* never longer than Auto Power Off, as Casio's setter has it (02.20 0x8029CD54) */
int os_dim_ms(void)
{
    int d = own(SI_DIMTIME, PT_DIMS) ? dim_s[set_v[SI_DIMTIME] - 1] * 1000 : os_casio_dim_ms(), o = os_off_ms();
    return os_extras && d > o ? o : d;
}

static int find(int ms, int const *s, int n, int other)
{
    for(int i = 0; i < n; i++) if(s[i] * 1000 == ms) return i;
    return other;
}
int pt_off(void) { return find(os_off_ms(), off_s, PT_OFFS, 3); }
int pt_dim(void) { return find(os_dim_ms(), dim_s, PT_DIMS, 2); }

/* Casio's OS given the nearest, and what it now has kept */
static void tell_casio(void)
{
    int was = casio_code(), b = set_v[SI_CASIOTIMES];
    if(!(b & PT_VALID) || !(b & PT_UNSAVED)) b = was << 3;
    int o = set_v[SI_OFFTIME], d = set_v[SI_DIMTIME];
    if(o && OFF_BIT(was) != off_casio[o - 1]) os_casio_set_off_ms(casio_off_ms[off_casio[o - 1]]);
    if(d && DIM_BITS(was) != dim_casio[d - 1]) os_casio_set_dim_ms(casio_dim_ms[dim_casio[d - 1]]);
    set_v[SI_CASIOTIMES] = (uint8_t)(PT_VALID | PT_UNSAVED | (b & 0x38) | casio_code());
}

bool pt_set_off(int i)
{
    int dim = os_dim_ms();
    set_v[SI_OFFTIME] = (uint8_t)(i + 1);
    bool cut = dim > off_s[i] * 1000;
    if(cut) set_v[SI_DIMTIME] = (uint8_t)(find(off_s[i] * 1000, dim_s, PT_DIMS, 0) + 1);
    tell_casio();
    calc_save_settings();
    return cut;
}

bool pt_set_dim(int i)
{
    bool cut = dim_s[i] * 1000 > os_off_ms();
    if(cut) i = find(os_off_ms(), dim_s, PT_DIMS, 0);
    set_v[SI_DIMTIME] = (uint8_t)(i + 1);
    tell_casio();
    calc_save_settings();
    return cut;
}

/* At a start, the settings just loaded */
void pt_start(void)
{
    int b = set_v[SI_CASIOTIMES], now;
    if(!(b & PT_VALID)) { set_v[SI_OFFTIME] = set_v[SI_DIMTIME] = 0; return; }
    if(!os_casio_known() || (now = casio_code()) == (b & 7)) return;
    if((b & PT_UNSAVED) && now == (b >> 3 & 7)) {
        if(os_extras) tell_casio();     /* the OS started again before its off: ours again */
        return;
    }
    if(OFF_BIT(now) != OFF_BIT(b)) set_v[SI_OFFTIME] = 0;
    if(DIM_BITS(now) != DIM_BITS(b)) set_v[SI_DIMTIME] = 0;
    set_v[SI_CASIOTIMES] = (uint8_t)(PT_VALID | now << 3 | now);
    calc_save_settings();
}

/* Before an off and as CG100+ is left (settings_flush() comes next) */
void pt_settled(void)
{
    if(!(set_v[SI_CASIOTIMES] & PT_UNSAVED)) return;
    set_v[SI_CASIOTIMES] &= (uint8_t)~PT_UNSAVED;
    calc_save_settings();
}
