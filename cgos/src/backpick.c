/* BACKPIC: the lists of Display Settings > Background and Picture Level, and the picture made ready (backpic.c says how). In the part of
   the Documents, which show pictures too: only sysapp.c calls it, after PART_READY(docs) */
#include "os.h"
#include "backpic.h"
#include "cudb.h"
#include "doc.h"
#include "explorer.h"
#include "settings.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BP_LIST  60

void back_choose_strength(void (*behind)(void))
{
    char const *names[BACK_STRENGTHS];
    for(int i = 0; i < BACK_STRENGTHS; i++) names[i] = back_strength_name(i);
    int const now = back_strength_now(), p = popup_choose_at("Picture Level:", names, BACK_STRENGTHS, now, behind);
    if(p < 0 || p == now) return;
    set_v[SI_BACKPIC] = (uint8_t)(back_strengths[p] << 1 | PIC_ON);
    calc_save_settings();
    back_load();
}

static void (*under)(void);

/* the picture f of My files made ready and written: 0, or a line that says why not is on show already */
static bool back_make(file_find_t const *f)
{
    char path[FX_PATH + 1];
    snprintf(path, sizeof path, "My files\\%s", f->name);
    /* as wide as the panel; a picture that is then too low, as high as it */
    cimg_t im = { 0 };
    int rc = df_picture(path, DWIDTH, 4096, &im);
    if(rc == CI_OK && im.h < DHEIGHT && im.fh > im.h) {
        free(im.px);
        im.px = NULL;
        rc = df_picture(path, 4096, DHEIGHT, &im);
    }
    uint16_t *px = rc == CI_OK ? malloc(BP_BYTES) : NULL;
    if(rc == CI_OK && !px) { free(im.px); rc = CI_MEMORY; }
    if(rc != CI_OK) {
        if(rc != CI_STOPPED)
            popup_message(rc == CI_MEMORY ? "Not enough memory" : rc == CI_DAMAGED ? "This picture is damaged" : "Can't open this picture", NULL, under);
        return false;
    }
    /* its middle, to fill the panel (a small one is made larger) */
    int sw = im.w, sh = im.h;
    if(sw * DHEIGHT > sh * DWIDTH) sw = sh * DWIDTH / DHEIGHT;
    else sh = sw * DHEIGHT / DWIDTH;
    if(sw < 1) sw = 1;
    if(sh < 1) sh = 1;
    int const ox = (im.w - sw) / 2, oy = (im.h - sh) / 2;
    for(int y = 0; y < DHEIGHT; y++) {
        uint16_t const *row = im.px + (oy + y * sh / DHEIGHT) * im.w + ox;
        for(int x = 0; x < DWIDTH; x++) px[DWIDTH * y + x] = row[x * sw / DWIDTH];
    }
    free(im.px);
    bphead_t h = { BP_MAGIC, back_sum(px), f->size, "" };
    snprintf(h.name, sizeof h.name, "%s", f->name);
    char s[2 * FILE_NAME_MAX + 2];
    fx_shown(f->name, s, sizeof s);
    /* (the power may go while it is written: then the sum is wrong, and there is no picture) */
    back_file_delete();
    int r = back_file_write(0, &h, sizeof h);
    for(int at = 0; at < BP_BYTES && r >= 0; at += BP_PART) {
        int n = BP_BYTES - at < BP_PART ? BP_BYTES - at : BP_PART;
        under();
        popup_progress(s, (int)(1000LL * at / BP_BYTES));
        dupdate();
        r = back_file_write((int)sizeof h + at, (uint8_t *)px + at, n);
    }
    free(px);
    back_head_read = false;
    if(r >= 0) return true;
    back_file_delete();
    popup_message("Not enough storage", NULL, under);
    return false;
}

void back_choose(void (*behind)(void))
{
    under = behind;
    back_head_get();
    file_find_t *f = malloc(200 * sizeof *f);
    popitem_t *it = calloc(BP_LIST + 2, sizeof *it);
    char (*t)[2 * FILE_NAME_MAX + 2] = malloc((BP_LIST + 1) * sizeof *t);
    int found = f && it && t ? df_find("My files\\*", f, 200) : -1, k = 0, first = 1;
    bool const on = back_on();
    if(found < 0 && !(f && it && t)) {
        free(f); free(it); free(t);
        popup_message("Not enough memory", NULL, behind);
        return;
    }
    it[0] = (popitem_t){ "Off", NULL, on ? 0 : POP_CHECK };
    if(back_head.magic) {                    /* the one that is ready, there or not in My files */
        fx_shown(back_head.name, t[BP_LIST], sizeof *t);
        it[first++] = (popitem_t){ t[BP_LIST], NULL, POP_RAW | (on ? POP_CHECK : 0) };
    }
    for(int i = 0; i < found && k < BP_LIST; i++) {
        int raw;
        if(f[i].folder || f[i].cut || cudb_kind_of(f[i].name, true, &raw) < 0 || raw != RAW_PIC) continue;
        if(back_head.magic && !strcmp(f[i].name, back_head.name) && f[i].size == back_head.size) continue;
        fx_shown(f[i].name, t[k], sizeof *t);
        it[first + k] = (popitem_t){ t[k], NULL, POP_RAW };
        f[k++] = f[i];
    }
    if(!k && !back_head.magic) popup_message("No pictures in My files", "(.png, .jpg or .bmp).", behind);
    else {
        int r = popup_list("Background", it, first + k, on ? 1 : 0, behind);
        bool ok = r >= 0;
        if(r >= first) {
            back_none();                /* (its memory is wanted for the new one) */
            ok = back_make(&f[r - first]);
            back_head_get();
        }
        if(ok) back_pic_set(r > 0);
        if(r >= first && !back_head.magic) back_pic_set(false);    /* (the old one is gone too) */
        if(r >= 0) {
            calc_save_settings();
            back_load();
        }
        if(ok && r > 0 && !theme_cur) popup_message("Light has no background.", "Choose another Theme to see it.", behind);
    }
    free(f); free(it); free(t);
}
