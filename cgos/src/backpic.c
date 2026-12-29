/* BACKPIC: a picture of one's own behind every screen (Kin, 27 Dec: "faint pic on every screen"). Display Settings > Background lists the
   pictures in My files (.png, .bmp, .jpg). The one picked is decoded once, cut to the panel's 396 x 224 and written, in its own colours, to
   CG100P.BGP; from then on only that is read, at the start and after another theme was chosen, and theme_back (theme.c) fits it to the
   theme, as strong as Picture Level says. So a start costs one read, and the picture itself may be deleted from My files.
   The lists are backpick.c, in the Documents part. Not in Light, which is Casio's own look (nothing is mapped there), and not with the
   + off. No memory, or a file that isn't whole: no picture, nothing else. */
#include "os.h"
#include "backpic.h"
#include "explorer.h"
#include "parts.h"
#include "settings.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t *back_px;               /* what theme.c has, or NULL */
static bool reading, gave;              /* its file is being read into it; it was given to a part */
bphead_t back_head;                     /* the file's; magic 0: there is none */
bool back_head_read;

uint32_t back_sum(uint16_t const *px)
{
    uint32_t a = 1, b = 0;
    for(int i = 0; i < DWIDTH * DHEIGHT; i++) { a += px[i]; b += a; }
    return a ^ b << 7;
}

void back_head_get(void)
{
    if(back_head_read) return;
    back_head_read = true;
    if(file_size(BP_FILE) != (int)sizeof back_head + BP_BYTES || file_read_part(BP_FILE, 0, &back_head, sizeof back_head) != sizeof back_head
        || back_head.magic != BP_MAGIC) back_head.magic = 0;
    back_head.name[sizeof back_head.name - 1] = 0;
}

/* (here and not in backpick.c: Casio's file calls can't see a part's memory, and the file's name would be in it) */
void back_file_delete(void) { file_delete(BP_FILE); }
int back_file_write(int at, void const *p, int n) { return file_write_part(BP_FILE, at, p, n, (int)sizeof back_head + BP_BYTES); }

void back_none(void)
{
    theme_back(NULL, 0);
    free(back_px);
    back_px = NULL;
    gave = false;
}

int back_held(void) { return back_px && !reading ? BP_BYTES : 0; }
bool back_give(void)
{
    if(!back_held()) return false;
    back_none();
    return gave = true;
}
bool back_again(void)
{
    if(!gave || !parts_spare_room(BP_BYTES + 65536)) return false;      /* (and some for what reads it) */
    gave = false;
    back_load();
    return true;
}

void back_load(void)
{
    if(PIC_ON && os_extras) back_head_get();
    if(!PIC_ON || !os_extras || !theme_cur || !back_head.magic) { if(back_px) back_none(); return; }
    uint16_t *px = back_px ? back_px : malloc(BP_BYTES);
    if(!px) return;
    back_px = px;
    gave = false;
    reading = true;                     /* (reading takes memory too: not this) */
    bool ok = true;
    for(int at = 0; at < BP_BYTES && ok; at += BP_PART) {
        int n = BP_BYTES - at < BP_PART ? BP_BYTES - at : BP_PART;
        ok = file_read_part(BP_FILE, (int)sizeof back_head + at, (uint8_t *)px + at, n) == n;
    }
    reading = false;
    if(ok && back_sum(px) == back_head.sum) theme_back(px, set_v[SI_BACKPIC] >> 1);
    else back_none();
}

char const *back_name(void)
{
    static char s[2 * FILE_NAME_MAX + 2];
    if(!PIC_ON) return "Off";
    back_head_get();
    if(!back_head.magic) return "Off";
    fx_shown(back_head.name, s, sizeof s);
    return s;
}

bool back_on(void) { back_head_get(); return PIC_ON && back_head.magic; }
void back_pic_set(bool on) { set_v[SI_BACKPIC] = (uint8_t)((set_v[SI_BACKPIC] & ~1) | on); }       /* (the strength stays) */

/* the list's order; the setting's own is BACK_* */
uint8_t const back_strengths[BACK_STRENGTHS] = { BACK_SOFT, BACK_MEDIUM, BACK_STRONG };
static char const *const strength_names[BACK_STRENGTHS] = { "Soft", "Medium", "Strong" };

int back_strength_now(void)
{
    int i = 0;
    while(i < BACK_STRENGTHS - 1 && back_strengths[i] != set_v[SI_BACKPIC] >> 1) i++;
    return i;
}
char const *back_strength_name(int i) { return strength_names[i]; }
char const *back_strength(void) { return strength_names[back_strength_now()]; }
