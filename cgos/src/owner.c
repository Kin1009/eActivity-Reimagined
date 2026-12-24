/* V110FIXES: owner.h. Casio's power-off message has the name and the organization at its bottom right (cgemu,
   02.20: right edges at x 381, capitals' tops at y 180 and 199): CG100+'s picture has them in the
   same place and letters, in white. */
#include "owner.h"
#include "os.h"
#include "osfont.h"
#include "offfx.h"
#include <stdlib.h>
#include <string.h>

int file_read(char const *name, void *buf, int max);
int file_write(char const *name, void const *data, int size);
int file_delete(char const *name);
/* CG100+'s own copy: to 1.0.4, and still on an OS whose record is not known (lib/osuser.c knows 02.20) */
#define OLD_FILE "CG100P.USR"

static void old_read(char *name, char *org)
{
    char b[2 * OWNER_MAX];
    if(file_read(OLD_FILE, b, sizeof b) != (int)sizeof b) return;
    memcpy(name, b, OWNER_MAX);
    memcpy(org, b + OWNER_MAX, OWNER_MAX);
    name[OWNER_MAX - 1] = org[OWNER_MAX - 1] = 0;
}

static bool old_write(char const *name, char const *org)
{
    char b[2 * OWNER_MAX], got[2 * OWNER_MAX];
    memset(b, 0, sizeof b);
    strncpy(b, name, OWNER_MAX - 1);
    strncpy(b + OWNER_MAX, org, OWNER_MAX - 1);
    if(file_read(OLD_FILE, got, sizeof got) == (int)sizeof got && !memcmp(got, b, sizeof b)) return true;
    file_write(OLD_FILE, b, sizeof b);
    return file_read(OLD_FILE, got, sizeof got) == (int)sizeof got && !memcmp(got, b, sizeof b);
}

#ifdef M2_HOST
/* the simulator has no OS: the old file stands in for its record */
static bool cg_user_read(char *name, char *org) { (void)name; (void)org; return false; }
static bool cg_user_write(char const *name, char const *org) { (void)name; (void)org; return false; }
#else
#include "osuser.h"
#endif
static bool from_old;
void owner_read(char name[OWNER_MAX], char org[OWNER_MAX])
{
    name[0] = org[0] = 0;
    from_old = false;
    /* a name set in CG100+ before it used the OS's: the OS gets it when the page is left */
    if(cg_user_read(name, org)) return;
    old_read(name, org);
    from_old = name[0] || org[0];
}
bool owner_write(char const *name, char const *org)
{
    if(!cg_user_write(name, org)) return old_write(name, org);
    if(from_old) { from_old = false; file_delete(OLD_FILE); }
    return true;
}

/* V200SNAP: written: the power-off's picture is made again (offfx.c) */
void owner_changed(void) { off_prep_drop(); }

boot_owner_t *owner_picture(bool keep)
{
    char t[2][OWNER_MAX];
    owner_read(t[0], t[1]);
    if(!t[0][0] && !t[1][0]) return NULL;
    boot_owner_t *o = calloc(1, sizeof *o);
    size_t n = OWNER_W * 2;
    uint16_t *was = keep ? malloc(n * OWNER_H) : NULL;
    if(!o || (keep && !was)) { free(o); free(was); return NULL; }
    for(int y = 0; y < OWNER_H; y++) {
        uint16_t *v = gint_vram + (OWNER_Y + y) * DWIDTH + OWNER_X;
        if(was) memcpy(was + y * OWNER_W, v, n);
        memset(v, 0, n);
    }
    for(int i = 0; i < 2; i++) {
        int w = os_text_width(OSF_MENU, t[i]);
        os_text(OWNER_X + (w < OWNER_W ? OWNER_W - w : 0), OWNER_Y + 19 * i - 1, OSF_MENU, 0xffff, t[i]);
    }
    o->x0 = OWNER_W;
    for(int y = 0; y < OWNER_H; y++) {
        uint16_t *v = gint_vram + (OWNER_Y + y) * DWIDTH + OWNER_X;
        for(int x = 0; x < OWNER_W; x++)
            if(v[x]) {
                o->bits[y][x >> 3] |= 0x80 >> (x & 7);
                if(x < o->x0) o->x0 = x;
                if(x >= o->x1) o->x1 = x + 1;
            }
        if(was) memcpy(v, was + y * OWNER_W, n);
    }
    free(was);
    return o;
}
