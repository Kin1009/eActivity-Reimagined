#!/usr/bin/env python3
"""Big flat images, LZ-packed into src/packed_assets.c (about 5x smaller than
fxconv's p8 data). CG100+ unpacks them into RAM once at start (assets_unpack()
in main.c); the images keep their usual img_* names, so the apps don't change.
Run after changing one of the PNGs:  python3 tools/mkpacked.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import lzpack, zlib, deflate
from PIL import Image

# V110DAILY: images kept as one zlib stream instead of LZ blocks (the block's length has its top bit set;
# assets_unpack inflates it with inflate.c's zinflate). HOME's lit cells: 28,867 B of LZ, 7,733 B of zlib,
# about 20 ms more at a cold start (never at power-on, which resumes in RAM). It made room in the 2 MiB.
# V110IMPLICIT: Statistics' and Equation's tab bars the same way (9,195 + 6,291 B of LZ, 1,827 + 1,596 of zlib).
# V110LEARN: seven more pictures not on HOME the same way (Prob Sim's icons and tabs, Distribution's,
# Memory's and Equation's icons, Spreadsheet's and Recursion's tabs): 17,294 B less, for Database > Formulae.
# V110MERGE: home_sel brought into the v110search merge (v110search alone went 7,036 B past 2 MiB); with v110files
# the build was 1,144 B past again: the six that save the most for their size (57 KB raw, 9.5 KB saved; the
# decoder is about as fast as LZ per byte since V110MERGE, so the start costs about the same).
# V110MERGE2: both sets (v110learn's seven and V110MERGE's), the union.
ZLIB = {'home_sel', 'stat_tabs', 'eq_tabs', 'ps_icons', 'dist_icons', 'mem_icons', 'ps_tabs', 'sheet_tabs', 'eq_icons',
        'recur_tabs', 'dist_tail', 'dist_poptail'}
# V110GEOM: Geometry's tool pictures (room for its code came from Database's pictures: tools/mkdb.py).
ZLIB |= {'geom_icons', 'geom_kinds'}
# V110CONIC: 27 more, for Conic Graphs' code (Distribution's and Graph&Table's tab bars and buttons, Calculate's
# status and tab bars...), with the raw pictures (mkraw.py) and Prob Sim's sprites (mkpsanim.py) zlib too.
ZLIB |= {'dist_status_res', 'dist_tabs_setup', 'dist_tabs_results', 'dist_tabs_select',
         'gt_buttons', 'gt_buttons_table', 'gt_buttons_draw', 'gt_tabs_func', 'gt_tabs_graph', 'gt_tabs_table',
         'gt_status_select', 'gt_status_trace', 'gt_header', 'gt_header_sel', 'bl_z',
         'calc_tabs', 'tabs_vec', 'tabs_mat', 'eq_status_abi', 'calc_status', 'calc_status_deg', 'calc_status_gra',
         'recur_execute', 'dist_execute', 'eq_execute', 'status_list', 'capt_box'}
# V110GEOM: unpacked when Geometry first opens (assets_unpack_lazy), not at start: inflating them there
# made CG100+'s HOME 10-15 ms later after ON (v103powertest)
LAZY = {'geom_icons', 'geom_kinds'}
# V101GEOM2: Geometry's Animate (Edit Animations, the table, Store) went 7,160 B past 2 MiB: the eight that save the
# most and are not HOME's (HOME's own three stay LZ: the ON path), 10,226 B less. As zlib they made CG100+'s HOME
# 5-15 ms later after ON (v103powertest), so each is unpacked only when it is first drawn (assets_unpack_img):
# System's Backlight, Language and Country pages, Spreadsheet's status bar, Memory's tabs, Distribution's full bar
ONE = {'bl_a', 'sys_lang_art', 'sheet_status', 'sys_country_art2', 'sys_country_art', 'mem_tabs_main',
       'mem_tabs_smem', 'dist_status_full'}
# V110POLISH: the pictures of the rows added to Equation's and Distribution's lists (tools/mkxqicons.py)
ONE |= {'link_pics', 'home_subj'}       # V200KINFIX: Link's pictures (tools/mklink.py); V200SUBJ: only who takes one of those subjects sees them
ZLIB |= ONE
# V110CONIC: ... and with the start freed of the apps' pictures (REST), HOME's own strips and the small LZ ones too
ZLIB |= {'home_u0', 'home_u1', 'home_u2', 'home_solve', 'home_link', 'home_cas', 'home_notes', 'stat_status', 'dist_status', 'eq_continue', 'gt_lin_pick1s',
         'gt_lin_text2', 'gt_lin_pick1', 'gt_lin_pick2s', 'gt_lin_icon1', 'gt_lin_icon2', 'gt_lin_text1', 'gt_lin_pick2'}
# V110CONIC: every other zlib picture that HOME does not draw is unpacked right after HOME's first frame, while it
# waits for a key, or before a resumed app or the welcome tour (assets_unpack_rest: home.c, main.c, onboard.c):
# at start only HOME's first screen (home_u2, its last cells, is drawn after a scroll) and the LZ ones
# V110FMMECH: and of the lit cells (home_sel, 129 KB) only the one HOME opens on: home_lit.png is home_sel.png's first
# cell, Calculate's (home.c)
ZLIB |= {'home_lit'}
REST = ZLIB - ONE - LAZY - {'home_lit', 'home_u0', 'home_u1', 'home_solve'}

NAMES = ['home_u0', 'home_u1', 'home_u2', 'home_lit', 'home_sel', 'dist_icons',
         'statusbar_home', 'calc_status', 'calc_tabs', 'mod_shift', 'mod_alpha', 'mod_alock',
         'calc_status_deg', 'calc_status_gra', 'tabs_vec', 'tabs_mat', 'status_list',
         'gt_header', 'gt_tabs_func', 'gt_tabs_graph', 'gt_buttons', 'gt_style_blue',
         'gt_style_red', 'gt_style_green', 'gt_status_trace', 'gt_status_select', 'gt_tabs_table',
         'gt_buttons_draw', 'gt_buttons_table', 'gt_header_sel', 'sys_status',
         'dist_status', 'dist_status_res', 'dist_status_full', 'dist_tabs_select', 'dist_tabs_setup',
         'dist_tabs_results', 'dist_corner', 'bl_a', 'bl_z', 'dist_tail', 'dist_poptail', 'dist_execute',
         'eq_status_abi', 'eq_tabs', 'eq_icons', 'eq_execute', 'eq_continue',
         'stat_status', 'stat_tabs', 'recur_tabs', 'recur_execute',
         'gt_lin_pick1', 'gt_lin_pick1s', 'gt_lin_pick2', 'gt_lin_pick2s', 'gt_lin_icon1', 'gt_lin_icon2', 'gt_lin_text1', 'gt_lin_text2', 'gt_lin_lab_m', 'gt_lin_lab_x1', 'gt_lin_lab_y1',
         'mod_clip', 'capt_box', 'sys_lang_art', 'sys_country_art', 'sys_country_art2',
         'mem_status', 'mem_tabs_main', 'mem_tabs_smem', 'mem_icons',
         'sheet_status', 'sheet_tabs',     # V101SHEET: the Spreadsheet's status bars and tab bars
         'home_solve', 'home_link', 'home_cas', 'home_notes', 'link_pics', 'home_subj',      # V200SUBJ: the subjects' cells (tools/mksubjects.py)
         'ps_status', 'ps_tabs', 'ps_icons',
         'geom_icons', 'geom_kinds']   # V110GEOM: Geometry's tool pictures, its measurement kinds   # V101PROBSIM: Prob Sim's status bar, tab bars, activity icons   # V1APPS2: the Memory app   # KEYS1: SHIFT 0's status icon, SHIFT x10's box   # GT4: Linear Equation
ROOT = os.path.dirname(HERE)

def rgb565(p):
    r, g, b = p[:3]
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

out = ['/* Generated by tools/mkpacked.py: do not edit. */',
       '#include <gint/display.h>', '#include <stdint.h>', '#include <stdlib.h>', '#include "inflate.h"', '',
       'int cg_lz_unpack(uint8_t const *s, int slen, uint8_t *dst, int dmax);', '']
table = []
total = [0, 0]
seen_pal, seen_lz = {}, {}
for n in NAMES:
    im = Image.open(os.path.join(ROOT, 'assets', n + '.png')).convert('RGB')
    w, h = im.size
    px = [rgb565(p) for p in im.getdata()]
    pal = {}
    for c in px:
        if c not in pal:
            pal[c] = len(pal)
    assert len(pal) <= 256, n
    if len(pal) <= 16:                        # P4: high nibble first, rows padded to a byte
        fmt, stride, count = 'IMAGE_P4_RGB565', (w + 1) // 2, 16
        idx = bytearray(stride * h)
        for y in range(h):
            for x in range(w):
                v = pal[px[y * w + x]]
                idx[y * stride + x // 2] |= v << 4 if x % 2 == 0 else v
    else:                                     # P8 stores index - 128
        fmt, stride, count = 'IMAGE_P8_RGB565', w, len(pal)
        idx = bytearray((pal[c] - 128) & 0xff for c in px)
    blocks = b''
    nblk = 0
    if n in ZLIB:
        z = deflate.pack(idx)
        assert zlib.decompress(z) == bytes(idx)
        blocks = (len(z) | 0x80000000).to_bytes(4, 'big') + len(idx).to_bytes(4, 'big') + z
    for i in range(0, len(idx) if n not in ZLIB else 0, 32768):
        raw = bytes(idx[i:i + 32768])
        c = lzpack.pack_block(raw)
        assert lzpack.unpack_block(c, len(raw)) == raw
        blocks += len(c).to_bytes(4, 'big') + len(raw).to_bytes(4, 'big') + c
        nblk += 1
    pals = [c for c, _ in sorted(pal.items(), key=lambda kv: kv[1])]
    pals += [0] * (count - len(pals))
    # OPT1: an image whose palette or packed pixels match an earlier one's uses
    # that one's array (status_list = stat_status, gt_lin_pick1s = gt_lin_icon1)
    pkey = tuple(pals)
    if pkey in seen_pal:
        pn = seen_pal[pkey]
    else:
        pn = seen_pal[pkey] = n
        out.append('static uint16_t const pal_%s[%d] = {%s};' % (n, len(pals), ','.join('0x%04x' % c for c in pals)))
    if blocks in seen_lz:
        ln = seen_lz[blocks]
    else:
        ln = seen_lz[blocks] = n
        out.append('static uint8_t const lz_%s[%d] = {%s};' % (n, len(blocks), ','.join(str(b) for b in blocks)))
    out.append('bopti_image_t img_%s = { %s, IMAGE_FLAGS_PALETTE_RO, %d, %d, %d, %d, NULL, (uint16_t *)pal_%s };'
               % (n, fmt, count, w, h, stride, pn))
    out.append('')
    table.append((n, ln, len(blocks)))
    total[0] += len(idx); total[1] += len(blocks)

print('%d images: %d -> %d bytes' % (len(NAMES), total[0], total[1]))
out.append('static struct { bopti_image_t *img; uint8_t const *lz; int size; } const packed[] = {')
table.sort(key=lambda t: 3 if t[0] in LAZY else 2 if t[0] in ONE else 1 if t[0] in REST else 0)    # (at start; REST; ONE; LAZY)
for n, ln, size in table:
    out.append('    { &img_%s, lz_%s, %d },' % (n, ln, size))
out.append('};')
out.append('#define NPACKED (int)(sizeof packed / sizeof *packed)')
out.append('#define NLAZY %d       /* V110GEOM: the last ones: assets_unpack_lazy */' % sum(1 for t in table if t[0] in LAZY))
out.append('#define NONE %d        /* V101GEOM2: the ones before them: assets_unpack_img */' % sum(1 for t in table if t[0] in ONE))
out.append('#define NREST %d       /* V110CONIC: the ones before those: assets_unpack_rest */' % sum(1 for t in table if t[0] in REST))
out.append('''
/* Unpack images k0..k1-1 into RAM; false if memory or data is bad (the images
   then stay empty and draw nothing). */
static int unpack_range(int k0, int k1)
{
    int ok = 1;
    for(int k = k0; k < k1; k++) {
        bopti_image_t *img = packed[k].img;
        if(img->data) continue;
        int size = img->stride * img->height;
        uint8_t *d = malloc(size);
        if(!d) { ok = 0; continue; }
        uint8_t const *s = packed[k].lz, *se = s + packed[k].size;
        int at = 0;
        while(s + 8 <= se) {
            uint32_t c32 = ((uint32_t)s[0] << 24) | (s[1] << 16) | (s[2] << 8) | s[3];
            int clen = (int)(c32 & 0x7fffffff), z = c32 >> 31;     /* V110DAILY: top bit: a zlib stream */
            int rlen = (s[4] << 24) | (s[5] << 16) | (s[6] << 8) | s[7];
            s += 8;
            if(clen > se - s || rlen > size - at
               || (z ? zinflate_packed(d + at, rlen, s, clen) : cg_lz_unpack(s, clen, d + at, rlen)) != rlen) { at = -1; break; }
            s += clen; at += rlen;
        }
        if(at != size) { free(d); ok = 0; continue; }
        img->data = d;
        img->flags |= IMAGE_FLAGS_DATA_ALLOC;
    }
    return ok;
}
/* every image but the lazy ones (at start) */
int assets_unpack(void) { return unpack_range(0, NPACKED - NLAZY - NONE - NREST); }
/* V110CONIC: ... and the apps' zlib ones, once HOME is on the screen (or before an app that opens without it) */
int cold_unpack(void);      /* coldstr.c (V110FIN) */
void rawpack_init(void);    /* rawpack.c */
int assets_unpack_rest(void)
{
    rawpack_init();         /* V110FMMECH: the popups' panels and System's icons (once): HOME's first frame has none */
    return cold_unpack() & unpack_range(NPACKED - NLAZY - NONE - NREST, NPACKED - NLAZY - NONE);
}
/* V101GEOM2: one of the ONE ones, when it is first drawn (nothing for the others) */
int assets_unpack_img(bopti_image_t const *img)
{
    for(int k = NPACKED - NLAZY - NONE; k < NPACKED - NLAZY; k++) if(packed[k].img == img) return unpack_range(k, k + 1);
    return 1;
}
/* V110GEOM: ... and those (Geometry, when it opens; once) */
int assets_unpack_lazy(void) { return unpack_range(NPACKED - NLAZY, NPACKED); }''')
open(os.path.join(ROOT, 'src', 'packed_assets.c'), 'w').write('\n'.join(out) + '\n')
