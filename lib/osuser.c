/* cg: the calculator's User Name (V110FIXES; Sayer, 21 Dec: "what does the User Name feature of CG+
   even do??": it kept a copy of its own that nothing read).

   OS 02.20: PowerOff(1)'s message (0x8030753E) shows two lines at its bottom right, the name and the
   organization, from the record 0x803087D2 finds: the last one in a log in its own flash sector,
   0xA0BE0000, 2048 records of 64 bytes. A record is the half-word 0x0FFF when complete (0xFFFF:
   free), two bytes, then the organization, the name and a password (an older calculator's: this
   page leaves it) of 20 bytes each. The page's own code (0x803A10B2) adds a record with 0x8030872A(record),
   which erases the sector when it is full: that function is what writes here too, and only when its
   bytes, with the reader's and the eraser's, are the stock ones. */
#include "osuser.h"
#include <string.h>

#define LOG_SIZE 0x20000u

uint8_t const *cg_user_last(uint8_t const *log)
{
    uint8_t const *last = NULL;
    for(uint32_t i = 0; i < LOG_SIZE; i += 64) {
        uint8_t const *r = log + i;
        if(r[0] == 0x0F && r[1] == 0xFF) { last = r; continue; }
        bool free = true;
        for(int k = 0; k < 64 && free; k++) free = r[k] == 0xFF;
        if(free) break;
    }
    return last;
}

#ifndef CG_USER_HOST
#include "cg.h"
#include <gint/gint.h>
#include <gint/kmalloc.h>

int gint_cg100_get_CASIOWIN_API(void);
#define USER_LOG ((uint8_t const *)0xA0BE0000u)
#define USER_ADD 0x8030872Au

static uint32_t fnv1a(uint32_t a, uint32_t n)
{
    uint32_t h = 0x811C9DC5u;
    for(uint8_t const *p = (uint8_t const *)a; n--; p++) h = (h ^ *p) * 0x01000193u;
    return h;
}

static bool known(void)
{
    char const *v = cg_os_version();
    return v && !memcmp(v, "02.20.0000", 10) && gint_cg100_get_CASIOWIN_API() == 3
        && fnv1a(USER_ADD, 0x24A) == 0x0D708F40u && fnv1a(0x80307FE6u, 0xBE) == 0x73C931E6u;
}

bool cg_user_read(char name[CG_USER_MAX], char org[CG_USER_MAX])
{
    name[0] = org[0] = 0;
    uint8_t const *r = known() ? cg_user_last(USER_LOG) : NULL;
    if(!r) return false;
    memcpy(org, r + 4, CG_USER_MAX);
    memcpy(name, r + 24, CG_USER_MAX);
    org[CG_USER_MAX - 1] = name[CG_USER_MAX - 1] = 0;
    return true;
}

bool cg_user_write(char const *name, char const *org)
{
    char n[CG_USER_MAX], o[CG_USER_MAX];
    if(!known()) return false;
    cg_user_read(n, o);
    if(!strcmp(n, name) && !strcmp(o, org)) return true;
    if(cg_files_sandbox) return false;
    /* (physical RAM: the OS runs without this add-in's pages) */
    uint8_t *r = kmalloc(64, "_ld1");
    if(!r) return false;
    uint8_t const *old = cg_user_last(USER_LOG);
    memset(r, 0, 64);
    if(old) memcpy(r + 44, old + 44, 20);
    strncpy((char *)r + 4, org, CG_USER_MAX - 1);
    strncpy((char *)r + 24, name, CG_USER_MAX - 1);
    cg_clock_os();
    cg_remote_hold();
    cg_mark(CG_MARK_FILE);
    int ok = gint_world_switch(GINT_CALL((void *)USER_ADD, (void *)r));
    cg_mark(0);
    cg_remote_release();
    kfree(r);
    return ok == 1;
}
#endif
