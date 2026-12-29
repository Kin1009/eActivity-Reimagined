/* CG100+: Graph&Table, the Function tab, Settings and the app's key loop.
   (The app is gt_func.c, gt_graph.c, gt_table.c; gt.h has what they share.)

   Measured on OS 02.20 (scrape: Graph&Table/wf1/...):
   Function tab: status bar as the list tabs, a header image (rows 23-47),
   rows 24 px apart from L = 54: a colour box (x 4-33), "y" (E6F1) at x 40,
   the number at 58, "=" (or ":" when empty) at 76, the expression at 94;
   the list shows the defined functions and one empty row; the selected row
   is a black bar (x 0-378) with a "•••" button; the Draw Graph / Display
   Table buttons follow the last row. */
#include "parts.h"
#include "gt.h"
#include "theme.h"
#include "x_eqx.h"
#include "cas.h"
#include "vars.h"
#include "catalog.h"
#include "fn_fnmem.h"
#include "art.h"          /* OPT1: the shared pictures (art.c) */
#include "conic.h"

func_t gt_fn[NFUNC];
int gt_nfn;                 /* rows in use (defined functions) */
static int fsel, ftop;
int gt_tab;                 /* 0 Function, 1 Graph, 2 Table */
int gt_points_mode;           /* Graph tab showing the table: 1 points, 2 joined */
bool gt_show_vwin = true;     /* Settings > Show V-Win Settings */
bool gt_derivative;           /* Settings > Derivative */
/* V110DYNA: Dyna Graph's Function tab is this one (gt_dyna; dyna.c): its header, its Confirm button in place of the
   two here, the rows' Select kept apart (measured: a row stored in one app is on there and off in the other) */
bool gt_dyna;
uint32_t gt_sel[2];
int gt_dyna_tab;
static bool dyna_next;            /* gt_run was left by Confirm */
static bopti_image_t const *const styles[3] = { &img_gt_style_blue, &img_gt_style_red, &img_gt_style_green };


//--- Function tab ---------------------------------------------------------------

/* The type chosen in the Setup menu: new rows get it (manual: "It does not
   affect any function that has already been entered") */
static uint8_t new_type, new_rel;

/* V1APPS3 (measured, OS 02.20): the type names of Setup > Type and the header, the letters
   in the fonts' bold cells (r E5B2, X E5B3; y is E6F1); the 13th is CG100+'s */
static char const *const type_names[13] = { "\xE6\xF1=", "\xE5\xB2=", "Param", "\xE5\xB3=", "\xE6\xF1>", "\xE6\xF1<",
    "\xE6\xF1\x12", "\xE6\xF1\x10", "\xE5\xB3>", "\xE5\xB3<", "\xE5\xB3\x12", "\xE5\xB3\x10", "Equation" };
static int type_index(void)
{
    if(gt_dyna && (new_type > GT_PARAM || new_rel)) return 0;       /* (measured: y= there) */
    return new_type == GT_EQ ? 12 : new_rel ? (new_type == GT_X ? 7 : 3) + new_rel : new_type;
}

/* V1APPS3 (measured): a Param row is two lines, Xt and Yt, each lit, typed and
   entered on its own: EXE on Xt goes on to Yt, EXE on Yt to the next row. The
   empty row of a Param type shows both. */
static int fpart;              /* the lit line of a Param row: 0 Xt, 1 Yt */
static int edit_part;          /* the line being typed */
static bool editing_new;       /* typing a new row: no empty row after it yet */
static bool two_lines(int i)
{
    if(i < gt_nfn) return gt_fn[i].type == GT_PARAM && gt_fn[i].e2;
    return i == gt_nfn && !editing_new && new_type == GT_PARAM;
}
/* a row with something in it (a Param row: in either line) */
static bool row_filled(int i)
{
    if(i >= gt_nfn) return false;
    if(!m2_empty(gt_fn[i].e)) return true;
    return gt_fn[i].type == GT_PARAM && gt_fn[i].e2 && !m2_empty(gt_fn[i].e2);
}

/* "y1=", "r1=", "X1=", "Xt1=" / "Yt1=" (part 1 of a Param row), "y1>" ...
   in the maths font from x 40, one 18 px cell each; returns the expression's x */
static int row_label(int i, int part, int L, uint16_t col, bool filled)
{
    /* V1APPS3: r, X and Y are the maths font's bold cells (measured) */
    static char const *const names[5] = { "\xE6\xF1", "\xE5\xB2", "\xE5\xB3t", "\xE5\xB3", "Eq" };
    char t[12];
    func_t const *f = &gt_fn[i];
    int type = i < gt_nfn ? f->type : new_type, rel = i < gt_nfn ? f->rel : new_rel;
    snprintf(t, sizeof t, "%s%d", type == GT_PARAM && part ? "\xE5\xB4t" : names[type], i + 1);
    int x = os_text(FR_X + 40, FR_Y + L, OSF_MATH, col, t) - FR_X;
    char const *sign = !filled || type == GT_EQ ? ":" : rel ? gt_rel_text[rel] : "=";
    os_text(FR_X + x, FR_Y + L, OSF_MATH, col, sign);
    return x + 18;
}

/* A row's colour box shows its Line Style: the picture's own stroke is
   painted out and this one drawn (measured). Each entry: the box's line (0 =
   the second row of colour), the first column of the 32, the width. */
static void style_mark(int style, int L, int bot, uint16_t colour)
{
    static uint8_t const marks[4][9][3] = {
        { { 2, 19, 2 }, { 3, 18, 3 }, { 4, 17, 3 }, { 5, 16, 3 }, { 6, 15, 3 }, { 7, 14, 3 }, { 8, 13, 3 },
          { 9, 12, 3 }, { 10, 12, 2 } },                                                       /* Thick */
        { { 2, 19, 2 }, { 4, 17, 2 }, { 6, 15, 2 }, { 8, 13, 2 }, { 10, 11, 2 } },             /* Broken */
        { { 3, 18, 2 }, { 4, 18, 2 }, { 6, 15, 2 }, { 7, 15, 2 }, { 9, 12, 2 }, { 10, 12, 2 } },  /* Dot */
        { { 2, 20, 1 }, { 3, 19, 1 }, { 4, 18, 1 }, { 5, 17, 1 }, { 6, 16, 1 }, { 7, 15, 1 }, { 8, 14, 1 },
          { 9, 13, 1 }, { 10, 12, 1 } } };                                                     /* Thin */
    int top = L + 1;
    /* NB1: rows above the screen (a scrolled list) are skipped, not read before gint_vram[] */
    while(top < L + 12 && top < bot && (FR_Y + top < 0 || gint_vram[DWIDTH * (FR_Y + top) + FR_X + 10] != colour)) top++;
    if(colour == OS_BLACK || top >= L + 12) return;
    for(int k = 0; k < 13 && top + 1 + k <= bot; k++) {
        if(top + 1 + k < 48) continue;
        uint16_t *row = &gint_vram[DWIDTH * (FR_Y + top + 1 + k) + FR_X + 4];
        for(int x = 4; x < 28; x++)
            if(row[x] != OS_BLACK) row[x] = colour;
        for(int m = 0; m < 9; m++)
            if(marks[style - 1][m][2] && marks[style - 1][m][0] == k)
                for(int w = 0; w < marks[style - 1][m][2]; w++) row[marks[style - 1][m][1] + w] = OS_WHITE;
    }
}

/* Focus on the Function tab: -1 = the header (Viewing Setup), 0..rows-1 =
   the rows, rows = Draw Graph, rows + 1 = Display Table (DOWN goes round:
   measured order rows -> Draw Graph -> Display Table -> header -> y1). */
static int frows(void) { return editing_new ? gt_nfn : (gt_nfn + 1 < NFUNC ? gt_nfn + 1 : NFUNC); }

static void lin_row(int i, int L, bool s);      /* GT4 (below) */
/* V1APPS3: the line being typed scrolls sideways, the blue ◀ and ▶ at its cut ends; moving
   left it scrolls back while the cursor is left of x 318, as Calculate's line (measured) */
static void row_field(expr_t *e, cursor_t const *c, int x, int L, int bot)
{
    field_keep_x = at_right(318);
    field_lmark_dx = 2;
    field_line(e, c, x, at_right(377), L, 48, bot);
    field_keep_x = 0;
    field_lmark_dx = 1;
}

/* V1APPS3: pieces of a row, shared by the one-line rows and a Param row's two */
static void row_box(int i, int L, int bot, bool s)
{
    int ci = i == gt_select_held ? gt_colour_was : gt_fn[i].colour;
    if(!(i == gt_select_held ? gt_select_was : gt_fn[i].on)) {
        /* APPS1: a function not selected (Tools > Select, Statistics' Save Function): the
           same box with its outline and stroke in the colour, white inside, and on the
           black bar black around it (measured, OS 02.20) */
        dimage(FR_X + 4, FR_Y + L + 1, styles[0]);
        uint16_t col = popup_colours[ci];
        for(int r = L + 1; r < L + 22 && r <= bot; r++) {
            if(r < 48) continue;
            uint16_t *row = &gint_vram[DWIDTH * (FR_Y + r) + FR_X];
            int a = 4, z = 33;
            while(a <= 33 && row[a] != OS_BLACK) a++;
            while(z >= a && row[z] != OS_BLACK) z--;
            for(int x = 4; x <= 33; x++)
                if(x < a || x > z) { if(s) row[x] = OS_BLACK; }
                else row[x] = row[x] == 0x001f ? OS_WHITE : col;
        }
    }
    else {
        /* blue, red and green boxes are cut from the OS; another colour
           is the blue one recoloured (measured on magenta) */
        int k = ci == 2 ? 1 : ci == 4 ? 2 : 0;
        if(theme_graph_cb()) k = 0;     /* V110FILES: Colour-blind Safe: every box the blue one recoloured */
        dimage(FR_X + 4, FR_Y + L + 1, styles[k]);
        if(s)      /* on the black bar the outline is white (measured) */
            for(int r = L + 1; r < L + 22 && r <= bot; r++) {
                if(r < 48) continue;
                uint16_t *row = &gint_vram[DWIDTH * (FR_Y + r) + FR_X];
                int a = 4, z = 33;
                while(a <= 33 && row[a] != OS_BLACK) a++;
                while(z >= a && row[z] != OS_BLACK) z--;
                for(int x = 4; x <= 33; x++)
                    if(x < a || x > z) row[x] = OS_BLACK;
                    else if(row[x] == OS_BLACK) row[x] = OS_WHITE;
            }
        /* (V110DYNA: after the outline: a black box, the fifth row's colour, went all white on the bar) */
        if(k == 0 && ci != 1)
            for(int r = L + 1; r < L + 23 && r < FR_H; r++)
                for(int x = 4; x < 36; x++)
                    if(r >= 48 && gint_vram[DWIDTH * (FR_Y + r) + FR_X + x] == 0x001f)
                        gint_vram[DWIDTH * (FR_Y + r) + FR_X + x] = popup_colours[ci];
    }
    /* (measured: Dyna Graph shows an inequality's box plain) */
    if(gt_fn[i].style && !(gt_dyna && gt_fn[i].rel)) style_mark(gt_fn[i].style, L, bot, popup_colours[ci]);
}

/* a line's label and, when draw_e, its expression (s: on the black bar) */
static void row_text(int i, int part, int y, expr_t *e, bool s, bool filled, bool draw_e, int bot)
{
    int ex = row_label(i, part, y, s ? OS_WHITE : OS_BLACK, filled);
    if(draw_e) {
        /* APPS1: a row too long for the screen is cut at x 357 before the "..." disc of
           the selected row, at 360 on the others, which end in a blue arrow (measured) */
        int cy0, cy1, cx0, cx1, w, up, dn;
        m2_clip_get(&cy0, &cy1, &cx0, &cx1);
        m2_measure(e, &w, &up, &dn);
        bool over = ex + w > at_right(360);
        m2_clip_x(cx0, at_right(s ? 357 : 360));
        if(s) m2_draw_color(e, ex, y, OS_WHITE);
        else m2_draw(e, ex, y, NULL);
        m2_clip_x(cx0, cx1);
        if(over && !s) {
            static uint16_t const arrow[15] = { 0x6000, 0x7800, 0x7e00, 0x6f80, 0x63e0, 0x60f8,
                0x603e, 0x600f, 0x603e, 0x60f8, 0x63e0, 0x6f80, 0x7e00, 0x7800, 0x6000 };
            for(int r = 0; r < 15; r++) {
                int yy = y + 3 + r;
                if(yy < 48 || yy > bot) continue;
                for(int b = 0; b < 16; b++)       /* (its white is drawn too: it covers x 360) */
                    gint_vram[DWIDTH * (FR_Y + yy) + FR_X + at_right(360) + b] =
                        (arrow[r] >> (15 - b)) & 1 ? 0x001f : OS_WHITE;
            }
        }
    }
}

static bool fbar;                  /* V110DYNA: the list is longer than the screen: a scroll bar */
static void sel_bar(int y0, int y1, int bot)
{
    if(y0 < 48) y0 = 48;
    if(y1 > bot) y1 = bot;
    drect(FR_X, FR_Y + y0, FR_X + list_end(fbar), FR_Y + y1, OS_BLACK);     /* V101FIX: no scrollbar */
    theme_sel_rect(FR_X, FR_Y + y0, FR_X + list_end(fbar), FR_Y + y1);
}

static void more_disc(int L)
{
    for(int r = L < 48 ? 48 - L : 0; r < 24; r++)
        for(int b = 0; b < 25; b++)
            if((more_icon[r] >> (31 - b)) & 1)
                gint_vram[DWIDTH * (FR_Y + L + r) + FR_X + at_right(354) + b] = OS_WHITE;
}

/* a Param row: Xt at L (its top t0), Yt at l2 (its top t2); only the lit line is on the
   bar, only the line being typed is in the row's colour; the box stays by Xt unless Xt
   is being typed, and the other line shows ":" until the row has been entered (measured) */
static void param_row(int i, int L, int t0, int l2, int t2, int d1, int d2, int bot, int editing,
    cursor_t const *edit)
{
    int sp = editing < 0 && i == fsel ? fpart : -1, ep = i == editing ? edit_part : -1;
    bool committed = i < gt_nfn && !(i == editing && editing_new);
    if(sp == 0) sel_bar(t0, L + d1 + 2, bot);
    if(sp == 1) sel_bar(t2, l2 + d2 + 2, bot);
    if(committed && ep != 0) row_box(i, L, bot, sp == 0);
    expr_t const *top = edit ? edit->e : NULL;
    while(top && top->parent) top = top->parent;
    for(int part = 0; part < 2; part++) {
        int y = part ? l2 : L;
        expr_t *e = i < gt_nfn ? (part ? gt_fn[i].e2 : gt_fn[i].e) : NULL;
        if(part == ep) {
            int ex = row_label(i, part, y, gt_fcol(i), true);
            row_field(e, top && top == e ? edit : NULL, ex, y, bot);
            continue;
        }
        row_text(i, part, y, e, sp == part, committed, e && !m2_empty(e), bot);
    }
    if(sp >= 0) more_disc(sp ? l2 : L);
}

void gt_draw_functions(cursor_t const *edit, int editing)
{
    os_clear();
    int rows = frows();
    int bot = at_bottom(192);               /* the row above the tab bar */
    /* lay out: rows stack like Calculate's lines from top 48, then the buttons */
    int tops[NFUNC + 1], Ls[NFUNC], downs[NFUNC], L2[NFUNC], down1[NFUNC], tops2[NFUNC], down2[NFUNC];
    int top = 48, w, up, down;
    int const blk = gt_dyna ? 24 : 48;      /* the buttons */
    if(!(fsel >= 0 && fsel < rows && two_lines(fsel))) fpart = 0;
    for(int i = 0; i < rows; i++) {
        bool two = two_lines(i);
        bool filled = i < gt_nfn && (!m2_empty(gt_fn[i].e) || i == editing);
        up = 0; down = 21;
        if(two ? i < gt_nfn && (!m2_empty(gt_fn[i].e) || (i == editing && edit_part == 0)) : filled) m2_measure(gt_fn[i].e, &w, &up, &down);
        if(filled && gt_lin_kind(i, NULL)) { up = 0; down = 69; }     /* GT4: "1:Line" and its values (measured: 72 rows) */
        tops[i] = top; Ls[i] = top + up; downs[i] = down1[i] = down;
        top = Ls[i] + down + 3;
        if(two) {           /* the Yt line (V1APPS3: the empty row's too) */
            up = 0; down = 21;
            if(i < gt_nfn && (!m2_empty(gt_fn[i].e2) || (i == editing && edit_part == 1))) m2_measure(gt_fn[i].e2, &w, &up, &down);
            tops2[i] = top;
            L2[i] = top + up;
            down2[i] = down;
            downs[i] = L2[i] + down - Ls[i];
            top = L2[i] + down + 3;
        }
        else L2[i] = -1;
    }
    tops[rows] = top;                       /* the buttons block (47 rows) */
    /* scroll so the focused item is visible (rows 48..bot) */
    int fy0 = 48, fy1 = 71;
    int fl = editing >= 0 ? editing : fsel, fp = editing >= 0 ? edit_part : fpart;
    if(fl >= 0 && fl < rows && L2[fl] >= 0) {          /* V1APPS3: a Param row's line */
        if(fp) { fy0 = tops2[fl]; fy1 = L2[fl] + down2[fl] + 2; }
        else { fy0 = tops[fl]; fy1 = Ls[fl] + down1[fl] + 2; }
    }
    else if(editing >= 0) { fy0 = tops[editing]; fy1 = Ls[editing] + downs[editing] + 2; }
    else if(fsel >= 0 && fsel < rows) { fy0 = tops[fsel]; fy1 = Ls[fsel] + downs[fsel] + 2; }
    else if(fsel == rows) { fy0 = tops[rows]; fy1 = tops[rows] + 23; }
    else if(fsel == rows + 1) { fy0 = tops[rows] + 24; fy1 = tops[rows] + 47; }   /* measured: block bottom at 190 */
    static int scroll;
    if(fsel == -1 && editing < 0) scroll = 0;
    if(fy1 - scroll > bot - 1) scroll = fy1 - bot + 1;      /* (V110DYNA, measured: the lit row ends at 191) */
    if(fy0 - scroll < 48) scroll = fy0 - 48;
    if(scroll < 0) scroll = 0;
    /* V110DYNA (measured, both apps): the thumb at the right, in lines of 24: shown when the rows and the
       buttons are more than the screen's six lines, however tall the rows are */
    int all = (tops[rows] - 48 + blk + 23) / 24, view = (bot - 47) / 24;
    int lines = rows + blk / 24;
    for(int i = 0; i < rows; i++) lines += two_lines(i);
    fbar = lines > view;

    m2_clip(48, bot);
    for(int i = 0; i < rows; i++) {
        int L = Ls[i] - scroll, t0 = tops[i] - scroll;
        if(t0 > bot || L + downs[i] < 48) continue;       /* (V200EDGES: t0, not L: a fraction's top shows before its line does) */
        if(L2[i] >= 0) {
            param_row(i, L, t0, L2[i] - scroll, tops2[i] - scroll, down1[i], down2[i], bot, editing, edit);
            continue;
        }
        bool s = (editing < 0 && i == fsel), filled = i < gt_nfn && (!m2_empty(gt_fn[i].e) || i == editing);
        if(s) {
            int y0 = t0 < 48 ? 48 : t0, y1 = L + downs[i] + 2 > bot ? bot : L + downs[i] + 2;
            drect(FR_X, FR_Y + y0, FR_X + list_end(fbar), FR_Y + y1, OS_BLACK);     /* V101FIX */
            theme_sel_rect(FR_X, FR_Y + y0, FR_X + list_end(fbar), FR_Y + y1);
        }
        int l2 = L2[i] < 0 ? -1 : L2[i] - scroll;
        if(i == editing) {
            int ex = row_label(i, 0, L, gt_fcol(i), true);
            /* EZ1: the cursor may be inside a template (a power's exponent...): its row is its top */
            expr_t const *top = edit ? edit->e : NULL;
            while(top && top->parent) top = top->parent;
            row_field(gt_fn[i].e, top == gt_fn[i].e ? edit : NULL, ex, L, bot);
            if(l2 >= 0) {
                ex = row_label(i, 1, l2, gt_fcol(i), true);
                m2_draw(gt_fn[i].e2, ex, l2, top && top == gt_fn[i].e2 ? edit : NULL);
            }
            continue;
        }
        if(filled) row_box(i, L, bot, s);
        for(int part = 0; part < 2; part++) {
            int y = part ? l2 : L;
            if(part && y < 0) break;        /* (V200EDGES: not a tall row's own line, far above the page while its foot shows) */
            if(filled && i != editing && gt_lin_kind(i, NULL)) { lin_row(i, L, s); break; }     /* GT4 */
            expr_t *e = part ? gt_fn[i].e2 : i < gt_nfn ? gt_fn[i].e : NULL;
            row_text(i, part, y, e, s, filled, filled, bot);
        }
        if(s) more_disc(L);
    }
    m2_clip(0, FR_H - 1);
    int by = tops[rows] - scroll;
    if(by <= bot && gt_dyna) conic_pill(at_right(291), by, 88, "Confirm", editing < 0 && fsel == rows);
    else if(by <= bot) {
        bopti_image_t const *bi = (editing < 0 && fsel == rows) ? &img_gt_buttons_draw
            : (editing < 0 && fsel == rows + 1) ? &img_gt_buttons_table : &img_gt_buttons;
        dimage(FR_X + at_right(240), FR_Y + by, bi);
        int lit = editing < 0 && fsel >= rows ? fsel - rows : -1;      /* 0 Draw Graph, 1 Display Table */
        if(lit >= 0) theme_sel_pill(FR_X + at_right(240), FR_Y + by + 24 * lit, FR_X + FR_W - 1,
                                    FR_Y + (by + 24 * lit + 23 < bot ? by + 24 * lit + 23 : bot));
    }
    if(fbar) {
        int h = bot - 49, at = (scroll + 23) / 24, y0 = 48 + at * h / all, y1 = 47 + (at + view) * h / all;
        drect(FR_X + LIST_SB_X, FR_Y + y0, FR_X + LIST_SB_X, FR_Y + y1, OS_BLACK);
        drect(FR_X + LIST_SB_X - 1, FR_Y + y0 + 1, FR_X + LIST_SB_X + 1, FR_Y + y1 - 1, OS_BLACK);
    }
    if(gt_dyna) dyna_status();
    else os_status(&img_status_list);
    keypad_mod_icon(FR_X + 16, FR_Y);      /* KEYS1: SHIFT, ALPHA, alpha lock or CLIP (measured) */
    bool hs = editing < 0 && fsel == -1;
    os_strip(23, hs ? &img_gt_header_sel : &img_gt_header, OS_SPLIT);
    if(hs) theme_sel_pill(FR_X, FR_Y + 24, FR_X + FR_W - 1, FR_Y + 47);     /* (its black ends short of the edge) */
    if(type_index()) {
        /* V1APPS3: the header names the type new rows get (measured: menu font at x 61, row 27;
           the picture is "Type: y="): its colours are read from the picture */
        uint16_t bg = gint_vram[DWIDTH * (FR_Y + 35) + FR_X + 100], fg = gint_vram[DWIDTH * (FR_Y + 30) + FR_X + 50];
        drect(FR_X + 61, FR_Y + 26, FR_X + 188, FR_Y + 45, bg);
        os_text(FR_X + 61 + os_text_width(OSF_MENU, "Type") - os_text_raw_width(OSF_MENU, "Type"), FR_Y + 27, OSF_MENU, fg, type_names[type_index()]);
    }
    /* the list is clipped at row 191: row 192 stays white above the tabs */
    drect(FR_X, FR_Y + bot, FR_X + FR_W - 1, FR_Y + bot, OS_WHITE);
    if(gt_dyna) conic_tabs2(0, "Function", "Setup");
    else os_tabs(&img_gt_tabs_func);
    /* V200EDGES: a row or the buttons cut by the page can reach past the whole frame: its black edge again */
    if(FR_Y > 0) {
        drect(FR_X, 0, FR_X + FR_W - 1, FR_Y - 1, OS_BLACK);
        drect(FR_X, FR_Y + FR_H, FR_X + FR_W - 1, DHEIGHT - 1, OS_BLACK);
    }
}

/* V110IMPLICIT: where an Equation row's relation (=, >, <, >=, <=: SHIFT ( and the Catalog's Symbol list) is,
   at the top level; -1: none, or two. *rel: gt_rel_text's index */
static uint16_t const rel_codes[5] = { '=', '>', '<', 0x12, 0x10 };
static bool opens(uint16_t c)
{
    if(c == '(' || c == '[' || c == '{') return true;
    if(c < TOK_BASE && !(c >= 0xD000 && c < 0xE000)) return false;
    char const *t = m2_token_text(c);
    return t && *t && t[strlen(t) - 1] == '(';
}
/* how many there are outside brackets, the first two in at[] and rel[] */
static int row_rels(expr_t const *e, int at[2], int rel[2])
{
    int n = 0, depth = 0;
    for(int k = 0; e && k < e->n; k++) {
        item_t const *it = &e->it[k];
        if(it->kind != IT_CHAR) continue;
        if(opens(it->code)) depth++;
        else if(it->code == ')' || it->code == ']' || it->code == '}') { if(depth) depth--; }
        else if(!depth)
            for(int r = 0; r < 5; r++) if(it->code == rel_codes[r]) { if(n < 2) { at[n] = k; rel[n] = r; } n++; }
    }
    return n;
}
int gt_eq_rel(expr_t const *e, int *rel)
{
    int at[2], r[2];
    if(row_rels(e, at, r) != 1) return -1;      /* two: leave it */
    if(rel) *rel = r[0];
    return at[0];
}
void gt_eq_symbol(expr_t *e, int rel)
{
    int at = gt_eq_rel(e, NULL);
    if(at >= 0) e->it[at].code = rel_codes[rel];
}

/* V1GRAPH (+): a y= row typed with an "=", as a question prints its curve. y=2x+1 (or 2x+1=y) keeps the side
   that isn't y; anything else (x^2+y^2=4, (x-2)^2+(y+3)^2=13) becomes an Equation row, which draws it, where
   Casio's OS says Syntax ERROR. V110IMPLICIT: the same with <, >, <=, >=: y<2x+1 (or 2x+1>y) is a y< row,
   x^2+y^2<=9 an Equation row shaded as an inequality. With + off the row stays as typed (Syntax ERROR when
   drawn, as the OS) */
static void row_relation(int i)            /* (Dyna Graph's; Graph&Table's rows: row_knows) */
{
    func_t *g = &gt_fn[i];
    if(!os_extras || g->type != GT_Y || g->rel || !g->e) return;
    expr_t *e = g->e;
    int rel = 0, eq = gt_eq_rel(e, &rel);
    if(eq <= 0 || eq >= e->n - 1 || (gt_dyna && rel)) return;
    char l[160], r[160];
    expr_t *L = m2_copy_range(e, 0, eq), *R = m2_copy_range(e, eq + 1, e->n);
    if(!L || !R) { m2_free(L); m2_free(R); return; }
    m2_to_ascii(L, l, sizeof l);
    m2_to_ascii(R, r, sizeof r);
    m2_free(L); m2_free(R);
    if(!strcmp(l, "Y") && !strchr(r, 'Y')) m2_delete_range(e, 0, eq + 1);
    else if(!strcmp(r, "Y") && !strchr(l, 'Y')) { m2_delete_range(e, eq, e->n); if(rel) rel = ((rel - 1) ^ 1) + 1; }
    else g->type = GT_EQ;
    g->rel = rel;
}

/* CRITGRAPHFIX (+): the row knows what it is, whatever Setup > Type says, as a student types it from the question. What runs through
   it: x, y, θ or T. Only x (or a number in an Equation row): y=. Only y: X=. Only θ: r=. y=..., x=..., r=...: that type, the other side
   kept; any other relation, or 1<x<3: an Equation row. (cos(T),sin(T)): Param. A y= row's stored letters stay letters */
enum { V_X = 1, V_Y = 2, V_TH = 4, V_T = 8, V_R = 16 };
static int row_vars(expr_t const *e, int from, int to)
{
    int v = 0;
    for(int k = from; k < to; k++) {
        item_t const *it = &e->it[k];
        if(it->kind == IT_CHAR) v |= it->code == 0x90 ? V_X : it->code == 'Y' ? V_Y : it->code == 0xE647 ? V_TH : it->code == 'T' ? V_T : it->code == 'R' ? V_R : 0;
        expr_t const *sub[4] = { it->a, it->b, it->c, it->d };
        for(int q = 0; q < 4; q++) if(sub[q]) v |= row_vars(sub[q], 0, sub[q]->n);
    }
    return v;
}
/* the comma of (x,y): one, in the only pair of brackets round it all; -1: not a point */
static int row_pair(expr_t const *e)
{
    int depth = 0, at = -1;
    for(int k = 0; k < e->n; k++) {
        item_t const *it = &e->it[k];
        if(it->kind == IT_CHAR && opens(it->code)) depth++;
        else if(it->kind == IT_CHAR && (it->code == ')' || it->code == ']' || it->code == '}')) { if(!--depth && k < e->n - 1) return -1; }
        else if(it->kind == IT_CHAR && it->code == ',' && depth == 1) { if(at >= 0) return -1; at = k; }
        if(!k && !(it->kind == IT_CHAR && it->code == '(')) return -1;
    }
    return at;
}
/* in an r=, Param or X= row the x key types that row's own letter, so x comes from ALPHA: it is meant as x there, and in what has a
   relation; alone in a y= row it is the stored letter, as in Casio's OS */
static bool has_big_x(expr_t const *e)
{
    for(int k = 0; k < e->n; k++) {
        item_t const *it = &e->it[k];
        if(it->kind == IT_CHAR && it->code == 'X') return true;
        expr_t const *sub[4] = { it->a, it->b, it->c, it->d };
        for(int q = 0; q < 4; q++) if(sub[q] && has_big_x(sub[q])) return true;
    }
    return false;
}
static void row_x(int type, expr_t *e)
{
    int at[2], rel[2];
    if(!os_extras || gt_dyna || !has_big_x(e) || row_vars(e, 0, e->n) & (V_X | V_TH | V_T)) return;
    if(type != GT_Y || row_rels(e, at, rel)) gt_letter_swap(e, 'X', 0x90);
}
/* x and y with nothing said about them: x^2+y^2 */
static bool row_half(expr_t const *e)
{
    int at[2], rel[2];
    return os_extras && !gt_dyna && !row_rels(e, at, rel) && (row_vars(e, 0, e->n) & (V_X | V_Y)) == (V_X | V_Y) && row_pair(e) < 0;
}
static void row_type(int i, int type, int rel)
{
    func_t *g = &gt_fn[i];
    g->type = type;
    g->rel = rel;
    if(type != GT_PARAM && g->e2) { m2_free(g->e2); g->e2 = NULL; }
}
/* true: a pair for a Param row, both lines are in */
static bool row_knows(int i)
{
    func_t *g = &gt_fn[i];
    if(gt_dyna) { row_relation(i); return false; }
    if(!os_extras || m2_empty(g->e) || (g->type == GT_PARAM && g->e2 && !m2_empty(g->e2)) || gt_lin_kind(i, NULL)) return false;
    expr_t *e = g->e;
    row_x(g->type, e);
    int at[2], rel[2], n = row_rels(e, at, rel), v = row_vars(e, 0, e->n);
    if(!n) {
        int c = row_pair(e);
        if(c >= 0) {
            if((v & (V_T | V_X | V_Y | V_TH)) != V_T) return false;
            int end = e->n - (e->it[e->n - 1].kind == IT_CHAR && e->it[e->n - 1].code == ')');
            expr_t *a = m2_copy_range(e, 1, c), *b = m2_copy_range(e, c + 1, end);
            if(!a || !b || m2_empty(a) || m2_empty(b)) { m2_free(a); m2_free(b); return false; }
            m2_free(e);
            if(g->e2) m2_free(g->e2);
            g->e = a; g->e2 = b;
            g->type = GT_PARAM; g->rel = 0;
            return true;
        }
        int run = v & (V_X | V_Y | V_TH), t = g->type;
        if(run == V_X && !(t == GT_PARAM && v & V_T)) t = GT_Y;
        else if(run == V_Y && !(t == GT_PARAM && v & V_T)) t = GT_X;
        else if(run == V_TH) t = GT_R;
        else if(!run && t == GT_EQ) t = GT_Y;
        if(t != g->type) row_type(i, t, t == GT_R || g->type == GT_EQ ? 0 : g->rel);
        return false;
    }
    if(at[0] <= 0 || at[n > 1] >= e->n - 1 || n > 2) return false;
    if(n == 2) {        /* 1<x<3 */
        if(v & (V_X | V_Y)) row_type(i, GT_EQ, gt_strict(rel[0]) ? rel[0] : rel[1]);         /* (1<x>3: Syntax ERROR when drawn) */
        return false;
    }
    /* one side alone: its letter, and what is on the other */
    for(int side = 0; side < 2; side++) {
        int one = side ? at[0] + 1 : 0, a = side ? 0 : at[0] + 1, b = side ? at[0] : e->n;
        if((side ? e->n - one : at[0]) != 1 || e->it[one].kind != IT_CHAR) continue;
        int who = row_vars(e, one, one + 1), other = row_vars(e, a, b) & ~V_T, t;
        if(e->it[one].code == 0xE5B2) who = V_R;
        if(who == V_Y && !(other & (V_Y | V_TH))) t = GT_Y;
        else if(who == V_X && !(other & (V_X | V_TH))) t = GT_X;
        else if(who == V_R && !rel[0] && !(other & (V_X | V_Y | V_R))) t = GT_R;
        else continue;
        int r = rel[0] && side ? ((rel[0] - 1) ^ 1) + 1 : rel[0];
        m2_delete_range(e, side ? at[0] : 0, side ? e->n : at[0] + 1);
        row_type(i, t, r);
        return false;
    }
    row_type(i, GT_EQ, rel[0]);
    return false;
}
/* Measured, OS 02.20: a row entered with < or > has a broken edge, whatever its style was; <=, >= and = keep theirs. (One that was <
   and is typed over with =, + on: whole again) */
static bool row_strict(int i) { return gt_strict(gt_fn[i].rel); }
static void rows_know(void)
{
    for(int i = 0; i < gt_nfn && os_extras && !gt_dyna; i++) if(gt_fn[i].on) {
        bool was = row_strict(i);
        row_knows(i);
        if(!was && row_strict(i) && gt_fn[i].style == GT_NORMAL) gt_fn[i].style = GT_BROKEN;
    }
}

/* The header's Setup menu (emulator, OS 02.20): Type (the type for new
   rows: a list of 12 with a check, opening on it), View Window, Set Table
   Domain; BACK from a list goes back to Setup */
static void setup(void)
{
    char const *const *types = type_names;
    int ntypes = os_extras ? 13 : 12;
    int cur = type_index(), sel = 0;
    if(gt_dyna) ntypes = 3;            /* (measured: y=, r=, Param) */
    while(1) {
        popitem_t const it[3] = { { "Type", types[cur], POP_CHEVRON }, { "View Window", NULL, 0 },
                                  { "Set Table Domain", NULL, 0 } };
        sel = popup_list("Setup", it, gt_dyna ? 2 : 3, sel, gt_behind_func);
        if(sel < 0) return;
        if(sel == 1 && (gt_dyna || !os_extras)) { gt_view_window(gt_behind_func, false); return; }      /* (measured: no Draw here, in both apps) */
        if(sel == 1) { if(gt_view_window(gt_behind_func, true)) { gt_tab = 1; gt_points_mode = 0; } return; }
        if(sel == 2) { gt_table_domain(gt_behind_func); return; }      /* (V110AUDITGRAPH, measured) */
        popitem_t o[13];
        for(int i = 0; i < 13; i++) o[i] = (popitem_t){ types[i], NULL, POP_CHECK_ANY | (i == cur ? POP_CHECK : 0) };
        int c = popup_list("Setup > Type", o, ntypes, 0, gt_behind_func);      /* (measured: on y=, whatever has the tick) */
        if(c < 0) continue;
        cur = c;
        new_type = c == 12 ? GT_EQ : c < 4 ? c : c < 8 ? GT_Y : GT_X;
        new_rel = c < 4 || c == 12 ? 0 : (c - 4) % 4 + 1;
        return;
    }
}

/* Take row i out (DEL, Tools > Delete > Delete Formula) */
static void fn_delete(int i)
{
    m2_free(gt_fn[i].e);
    if(gt_fn[i].e2) m2_free(gt_fn[i].e2);
    if(gt_dyna && i < gt_nfn - 1) {      /* V110DYNA (measured): the rows under it keep their numbers there */
        gt_fn[i] = (func_t){ .e = m2_new(NULL, 0, false), .colour = GT_CYCLE[i % NCOL] };
        return;
    }
    for(int a = 0; a < 2; a++) {
        uint32_t low = (1u << i) - 1;
        gt_sel[a] = (gt_sel[a] & low) | (gt_sel[a] >> 1 & ~low);
    }
    memmove(gt_fn + i, gt_fn + i + 1, sizeof *gt_fn * (gt_nfn - i - 1));
    gt_fn[--gt_nfn] = (func_t){ 0 };        /* V200REAL: nothing left in a row that is no more (Recall and View Window look at all) */
    while(gt_dyna && gt_nfn && !row_filled(gt_nfn - 1)) fn_delete(gt_nfn - 1);
}

/* V110DYNA: row i was stored: on in this app, off in the other */
bool gt_dyna_can(int i)
{
    func_t const *f = &gt_fn[i];
    return !f->rel && (f->type <= GT_PARAM || (os_extras && f->type == GT_EQ));
}
static void stored(int i)
{
    if(gt_dyna) gt_fn[i].on = gt_dyna_can(i);
    gt_sel[!gt_dyna] &= ~(1u << i);
}

static bool confirm(char const *question)
{
    static char const *const yn[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;
    bool ok = popup_ask(question, yn, 2, gt_behind_func) == 0;
    popup_ask_title_y = 45;
    return ok;
}

static void delete_all(void)
{
    if(!confirm("Delete All?")) return;         /* (measured: it asks with nothing to delete too) */
    while(gt_nfn) fn_delete(gt_nfn - 1);
    fsel = ftop = 0;
}

//--- V110DAILY: Undo / Redo on the Function tab (undo.c): the lit row, then every row (type, relation, style,
//    colour, on, its expressions), packed as the app records pack them (vars.h vp_expr)
#include "undo.h"
static void *gtu_snap(int *size)
{
    vpack_t w;
    memset(&w, 0, sizeof w);
    vp_u8(&w, fsel + 1); vp_u8(&w, fpart); vp_u8(&w, gt_nfn);
    for(int i = 0; i < gt_nfn; i++) {
        func_t const *f = &gt_fn[i];
        uint8_t a[5] = { f->on << gt_dyna | (gt_sel[!gt_dyna] >> i & 1) << !gt_dyna, f->rel, f->style, f->colour, f->type };
        vp_bytes(&w, a, 5);
        vp_expr(&w, f->e);
        vp_expr(&w, f->e2);
    }
    if(w.fail) { free(w.p); return NULL; }
    *size = w.n;
    return w.p;
}
static void fn_save(void);
static void gtu_put(void const *d, int size)
{
    vread_t r = { d, size, 0, false };
    int s = vr_u8(&r) - 1, p = vr_u8(&r), n = vr_u8(&r);
    while(gt_nfn) fn_delete(gt_nfn - 1);
    for(int i = 0; i < n && i < NFUNC && !r.bad; i++) {
        uint8_t a[5] = { 0 };
        vr_bytes(&r, a, 5);
        gt_sel[!gt_dyna] = (gt_sel[!gt_dyna] & ~(1u << i)) | (uint32_t)(a[0] >> !gt_dyna & 1) << i;
        gt_fn[i] = (func_t){ .on = a[0] >> gt_dyna & 1, .rel = a[1], .style = a[2], .colour = a[3], .type = a[4] };
        gt_fn[i].e = vr_expr(&r);
        gt_fn[i].e2 = vr_expr(&r);
        if(!gt_fn[i].e) gt_fn[i].e = m2_new(NULL, 0, false);
        gt_nfn = i + 1;
    }
    fsel = s; fpart = p;
    fn_save();
    gt_table_reload();
}
static undo_grid_t const gt_undo = { gtu_snap, gtu_put, 2 };

//--- the function memories (vars.h): gt_fn is the copy the app works on --------

static void fn_load(void)
{
    dyna_load();                /* V110DYNA: Dyna Graph's switches */
    while(gt_nfn) {
        func_t *f = &gt_fn[--gt_nfn];
        m2_free(f->e);
        if(f->e2) m2_free(f->e2);
        *f = (func_t){ 0 };
    }
    int n = NFUNC;
    while(n && vars_fn_empty(n - 1)) n--;
    for(int i = 0; i < n; i++) {
        vars_fnattr_t a = vars_fn_attr(i);
        if(vars_fn_empty(i)) { a = (vars_fnattr_t){ GT_Y, 0, 0, GT_CYCLE[i % NCOL], 1 }; gt_sel[1] &= ~(1u << i); }
        gt_sel[0] = (gt_sel[0] & ~(1u << i)) | (uint32_t)!!a.on << i;
        func_t *f = &gt_fn[i];
        f->type = a.type;
        f->rel = a.rel < 5 ? a.rel : 0;
        f->style = a.style < 5 ? a.style : 0;
        f->colour = a.colour % POPUP_COLOURS;
        f->on = gt_sel[gt_dyna] >> i & 1;
        f->e = vars_fn_expr(i, 0);
        if(!f->e) f->e = m2_new(NULL, 0, false);
        f->e2 = vars_fn_expr(i, 1);
        if(!f->e2 && a.type == GT_PARAM) f->e2 = m2_new(NULL, 0, false);
    }
    gt_nfn = n;
}

void gt_fn_reload(void) { fn_load(); }

static void fn_save(void)
{
    for(int i = 0; i < gt_nfn; i++) {
        uint32_t *s = &gt_sel[gt_dyna];
        *s = (*s & ~(1u << i)) | (uint32_t)gt_fn[i].on << i;
    }
    if(!gt_dyna) dyna_touch();
    for(int i = 0; i < NFUNC; i++) {
        func_t const *f = &gt_fn[i];
        if(i < gt_nfn)
            vars_set_fn(i, (vars_fnattr_t){ f->type, f->rel, f->style, f->colour, gt_sel[0] >> i & 1 }, f->e,
                        f->e2);
        else vars_clear_fn(i);
    }
}

/* The VARIABLE key: the shared menu over this app (its frames dim the whole
   frame). Its Function list reads the memories: fn_save() comes first, before
   a row is half typed. */
static void variables(cursor_t *c, void (*behind)(void))
{
    varmenu_whole_frame = true;
    varmenu_run(c, behind);
    varmenu_whole_frame = false;
}

static void (*catalog_under)(void);
static void catalog_screen(void)
{
    catalog_under();
    /* the whole-frame popups (popup.c) cover one more pixel of the tab's
       lettering than the Catalog's cut panel does (measured) */
    dpixel(FR_X + at_mid_x(290), FR_Y + at_mid_y(199), OS_BLACK);
}
static void catalog(cursor_t *c, void (*behind)(void))
{
    catalog_under = behind;
    catalog_behind = catalog_screen;
    popup_whole_frame = false;
    catalog_run(c, 4);
    popup_whole_frame = true;
}

/* The row being typed, behind the popup */
static cursor_t const *row_cursor;
static int row_editing;
static void behind_row(void) { gt_draw_functions(row_cursor, row_editing); }

/* a new, empty row of the type chosen in Setup, at the end */
static int new_row(void)
{
    gt_fn[gt_nfn] = (func_t){ .e = m2_new(NULL, 0, false),
        .e2 = new_type == GT_PARAM ? m2_new(NULL, 0, false) : NULL,
        .on = true, .type = new_type, .rel = new_rel, .colour = GT_CYCLE[gt_nfn % NCOL] };
    gt_sel[!gt_dyna] &= ~(1u << gt_nfn);
    return gt_nfn++;
}

/* V1APPS3 (measured, OS 02.20): an entered row has its open brackets closed at its end:
   sin(x+cos(x becomes sin(x+cos(x)), cos(T becomes cos(T) */
void gt_close_brackets(expr_t *e)
{
    if(!e) return;
    int depth = 0;
    for(int k = 0; k < e->n; k++) {
        item_t const *it = &e->it[k];
        if(it->a) gt_close_brackets(it->a);
        if(it->b) gt_close_brackets(it->b);
        if(it->c) gt_close_brackets(it->c);
        if(it->d) gt_close_brackets(it->d);
        if(it->kind != IT_CHAR) continue;
        if(it->code == '(') depth++;
        else if(it->code == ')') { if(depth) depth--; }
        else if(it->code >= TOK_BASE || (it->code >= 0xD000 && it->code < 0xE000)) {
            char const *t = m2_token_text(it->code);
            if(t && *t && t[strlen(t) - 1] == '(') depth++;
        }
    }
    cursor_t c = { e, e->n };
    while(depth-- > 0) m2_insert_char(&c, ')');
}

/* V110AUDIT: the functions go to their memories on a pause and at a power off too, as the other apps' records do
   (they went only when the app was left: a RESTART after the off lost them). Not the row being typed: edit_row
   saved the list before it. */
/* V110AUDITGRAPH (measured): the Function tab, then the Graph tab again with nothing entered or changed in between:
   the graph as it was left, its sketches, points and shading too, without the View Window first. After the Table tab,
   or a row entered again as it was, it asks. 0: ask */
static uint32_t fresh;
static bool row_typing;
void gt_fn_pack(void) { if(!row_typing && fnmem_rows) fn_save(); }     /* (fnmem_rows: the app is open; it is called once more as the app is left) */

/* first: the key that starts the row afresh, or -1. K_VARIABLE: the menu
   opens over the list, and a pick starts the row with that name (measured);
   nothing picked, nothing happens. */
static bool tools_next;             /* APPFIX: TOOLS ended the typing (+ on): the screen's TOOLS next */
/* V110AUDITGRAPH (measured): HOME in the middle of a row, then the app again: the row is still being typed (it was
   lost). What was typed waits here; the row in the list is what it was */
#define FIRST_DRAFT -3
static struct { expr_t *e; int row, part, pos; uint8_t type; bool dyna; } draft;
static void draft_keep(int i, int part, expr_t const *e, cursor_t const *c)
{
    m2_free(draft.e);
    draft.e = m2_empty(e) ? NULL : m2_copy(e, NULL, 0);
    draft.row = i; draft.part = part; draft.pos = c->e == e ? c->pos : e->n;
    draft.type = gt_fn[i].type; draft.dyna = gt_dyna;
}
static void edit_row_in(int i, int first);
static void edit_row(int i, int first)
{
    fn_save();
    row_typing = true;
    edit_row_in(i, first);
    row_typing = false;
}
static void edit_row_in(int i, int first)
{
    char picked[48] = "";
    uint16_t pick_code[48];                 /* a pick made of characters and tokens only: kept as it is */
    int pick_n = -1, pick_at = 0;
    if(first == K_VARIABLE || first == K_CATALOG) {
        expr_t *e = m2_new(NULL, 0, false);
        cursor_t c = { e, 0 };
        if(first == K_CATALOG) catalog(&c, gt_behind_func);
        else variables(&c, gt_behind_func);
        m2_to_linear(e, picked, sizeof picked);
        /* a function's name stays one token (sin(, GCD(, expand( ...), the cursor where the Catalog left it */
        if(first == K_CATALOG && c.e == e && e->n <= 48) {
            pick_n = e->n;
            pick_at = c.pos;
            for(int k = 0; k < e->n; k++) {
                if(e->it[k].kind != IT_CHAR) { pick_n = -1; break; }
                pick_code[k] = e->it[k].code;
            }
        }
        m2_free(e);
        if(!picked[0]) return;
    }
    if(i >= gt_nfn) {
        if(gt_nfn >= NFUNC) return;
        i = new_row();
        editing_new = true;
    }
    /* BACK cancels: the row goes back to what it was (manual, "To edit a function") */
    bool cancelled = false;
    /* V1APPS3: a Param row's line is typed alone (measured) */
    bool two = gt_fn[i].type == GT_PARAM && gt_fn[i].e2;
    int p0 = two ? fpart : 0, p1 = two ? fpart + 1 : 2;
    if(first == FIRST_DRAFT && !two) p0 = draft.part;
    for(int part = p0; part < p1 && !cancelled; part++) {
        expr_t **ep = part ? &gt_fn[i].e2 : &gt_fn[i].e;
        if(!*ep) break;
        edit_part = part;
        cursor_t c = { *ep, first == -2 && part == p0 ? 0 : (*ep)->n };     /* INP2: -2 (RIGHT, OK, EXE): at the start (measured) */
        expr_t *saved = m2_copy(*ep, NULL, 0);
        if(first == FIRST_DRAFT && part == p0) {
            m2_free(*ep);
            *ep = draft.e;
            draft.e = NULL;
            c = (cursor_t){ *ep, draft.pos };
        }
        if(first >= 0 && part == p0) {
            /* typing on a row starts it afresh with that key */
            m2_clear(*ep);
            c.pos = 0;
            if(pick_n >= 0) {
                for(int k = 0; k < pick_n; k++) m2_insert_char(&c, pick_code[k]);
                c.pos = pick_at;
            }
            else if(picked[0]) m2_insert_string(&c, picked);
            else if(first == K_XTT && !keypad_mod()) { m2_insert_string(&c, (char const *[]){ "\x90", "\xE6\x47", "T", "Y", "\x90" }[gt_fn[i].type]); os_typed(); }
            else keypad_type(&c, first);
            if(!os_extras && first != K_DOT && m2_empty(*ep)) { m2_free(*ep); *ep = saved; cancelled = true; break; }      /* V110KEYS (measured): → types nothing: the row stays lit */
        }
        while(1) {
            gt_draw_functions(&c, i);
            dupdate();
            int k = key_wait();
            tools_next = k == K_TOOLS && os_extras;     /* APPFIX: TOOLS while typing: as EXE, then TOOLS */
            if(tools_next) k = K_EXE;
            /* V110AUDITGRAPH (measured): EXE on nothing does nothing; the row is deleted with DEL, left with BACK */
            if(k == K_EXE || k == K_OK) {
                if(m2_empty(*ep)) { if(!tools_next) continue; cancelled = true; break; }
                bool whole = !part && !(two && !m2_empty(gt_fn[i].e2));
                if(whole) row_x(gt_fn[i].type, *ep);
                if(whole && row_half(*ep)) {      /* CRITGRAPHFIX: Syntax ERROR, a tab later, before */
                    row_cursor = &c;
                    row_editing = i;
                    popup_message("Add = and the other side", "as x\xE5\xC2+y\xE5\xC2=9", behind_row);
                    c.e = *ep;
                    c.pos = c.e->n;
                    continue;
                }
                break;
            }
            if(k == K_AC) { m2_clear(*ep); c.e = *ep; c.pos = 0; continue; }
            if(k == K_HOME) draft_keep(i, part, *ep, &c);
            if(k == K_BACK || k == K_HOME) { cancelled = true; break; }
            /* the variable key types the row type's variable: x, theta, T or Y */
            if(k == K_XTT && !keypad_mod() && m2_in_exp10(&c)) continue;
            if(k == K_XTT && !keypad_mod()) { m2_insert_string(&c, (char const *[]){ "\x90", "\xE6\x47", "T", "Y", "\x90" }[gt_fn[i].type]); os_typed(); continue; }
            if(k == K_VARIABLE || k == K_CATALOG) {
                row_cursor = &c;
                row_editing = i;
                if(k == K_CATALOG) catalog(&c, behind_row);
                else variables(&c, behind_row);
                continue;
            }
            /* APPFIX: with the + on, SETTINGS opens over the row being typed (Casio's ignores it) */
            if(k == K_SETTINGS && os_extras) {
                row_cursor = &c;
                row_editing = i;
                gt_setup_menu(behind_row);
                continue;
            }
            /* (measured) LEFT at the start goes to the end, RIGHT at the end to the start */
            if(!keypad_mod() && c.e == *ep && ((k == K_LEFT && !c.pos) || (k == K_RIGHT && c.pos == c.e->n))) { c.pos = c.pos ? 0 : c.e->n; continue; }
            keypad_type(&c, k);
        }
        if(cancelled && saved) { m2_free(*ep); *ep = saved; saved = NULL; }
        if(!cancelled && !gt_lin_kind(i, NULL)) { gt_close_brackets(*ep); m2_as_stored(*ep); }
        if(saved) m2_free(saved);
    }
    editing_new = false;
    edit_part = 0;
    bool pair = false;
    if(!cancelled) {
        bool was = row_strict(i);
        pair = row_knows(i);
        if(gt_fn[i].type != GT_PARAM) two = false;
        if(row_strict(i)) gt_fn[i].style = GT_BROKEN;
        else if(was && gt_fn[i].style == GT_BROKEN) gt_fn[i].style = GT_NORMAL;
        stored(i);
        fresh = 0;
    }
    if(!row_filled(i) && i == gt_nfn - 1) fn_delete(i);
    else if(!cancelled && two && p0 == 0 && !pair) { fsel = i; fpart = 1; }      /* V1APPS3: Xt entered: on to Yt */
    else if(!cancelled && fsel < NFUNC - 1) { fsel = i + 1; fpart = 0; }
}



/* V110AUDITGRAPH (+ on): with no y= graph drawn (only an equation, r=...) ∫dx, Key Points and Inverse did nothing */
static bool no_y_graph(bool needed)
{
    if(!needed || !os_extras || gt_first_graph() >= 0) return false;
    popup_message("No Graph", "Type a y= function first", gt_behind_graph);
    gt_graph_full = true;
    return true;
}

/* The Graph tab's Tools. BACK in a submenu goes back to the Tools list
   with its row still lit (measured). */
static void graph_tools(void)
{
    /* EZ2: CG100+'s Explore (an 8th row) is gone: holding an arrow pans as fast (gt_graph_key),
       Graph Solve has the exact points and their Working (TOOLS on a result) */
    static popitem_t const tools[7] = { { "View Window", NULL, 0 },
        { "Graph Solve", NULL, POP_CHEVRON }, { "Trace", NULL, 0 }, { "Modify", NULL, 0 },
        { "Zoom", NULL, POP_CHEVRON }, { "Sketch", NULL, POP_CHEVRON }, { "Pan", NULL, 0 } };
    popitem_t gs[10] = { { "Root", NULL, 0 }, { "Maximum Value", NULL, 0 },
        { "Minimum Value", NULL, 0 }, { "Intersection", NULL, 0 }, { "\xe6\xbb" "d\x90", NULL, POP_CHEVRON },
        { "y-Intercept", NULL, 0 }, { "x-Cal", NULL, 0 }, { "y-Cal", NULL, 0 },
        { "Range", NULL, 0 },           /* HOMES4 (CG100+ extras): x_eqx.c */
        { "Key Points", NULL, 0 } };    /* V110TRACE (CG100+ extras): every point labelled, gt_keypoints */
    static popitem_t const sl[11] = { { "Clear Screen", NULL, 0 }, { "Tangent Line", NULL, 0 },
        { "Normal Line", NULL, 0 }, { "Inverse", NULL, 0 }, { "Plot", NULL, 0 }, { "Line", NULL, 0 },
        { "Circle", NULL, 0 }, { "Vertical Line", NULL, 0 }, { "Horizontal Line", NULL, 0 },
        { "Pen", NULL, 0 }, { "Text", NULL, 0 } };
    /* V110AUDITGRAPH (measured): Graph Points' Tools has no Graph Solve and no Modify */
    static popitem_t const pts[5] = { { "View Window", NULL, 0 }, { "Trace", NULL, 0 }, { "Zoom", NULL, POP_CHEVRON },
        { "Sketch", NULL, POP_CHEVRON }, { "Pan", NULL, 0 } };
    static uint8_t const pt[5] = { 0, 2, 4, 5, 6 };
    int t = 0, row = 0;
    while((row = popup_list("Tools", gt_points_mode ? pts : tools, gt_points_mode ? 5 : 7, row, gt_behind_graph)) >= 0) {
        t = gt_points_mode ? pt[row] : row;
        gt_hold_graph();
        if(t == 0) {
            gt_vw_preset = false;
            gt_view_window(gt_behind_tool, false);
            gt_graph_full = true;
            if(gt_vw_preset) gt_tab = 0;     /* a preset drops the graph (measured) */
        }
        if(t == 1) {
            if(os_extras && solve_off()) gs[8].flags |= POP_OFF;
            if(lang_cur) gs[8].label = "Range of f";      /* V200LANGTEXT: the OS's word for "Range" is an interval's */
            int s = popup_list("Tools > Graph Solve", gs, os_extras ? 10 : 8, 0, gt_behind_graph);
            if(s < 0) continue;
            if(no_y_graph(s == 4 || s == 9)) return;
            if(s == 9) { gt_keypoints(); gt_graph_full = true; return; }
            if(s == 8) { xq_home = xq_gt(1, gt_first_graph(), gt_behind_graph); gt_graph_full = true; return; }
            gt_gsolve(s);
            gt_graph_full = true;
            if(gt_gsolve_none) { gt_tab = 0; fsel = gt_nfn; }     /* V1GRAPH: after Not Found (measured) */
        }
        if(t == 2) gt_trace();
        if(t == 3 && !gt_modify_run()) {
            popup_message("Equation does not", "have a parameter.", gt_behind_modify);
            gt_tab = 0;              /* (measured: OK lands on the empty row) */
            fsel = gt_nfn;
        }
        if(t == 3 && gt_tab == 1) gt_graph_full = true;
        if(t == 4) {
            if(!gt_zoom_menu(gt_behind_graph)) continue;
            gt_graph_full = true;
        }
        if(t == 5) {
            int s = popup_list("Tools > Sketch", sl, 11, 0, gt_behind_graph);
            if(s < 0) continue;
            if(no_y_graph(s == 3)) return;
            gt_sketch(s);
            gt_graph_full = true;
            if(s == 0) gt_nmark = 0;
        }
        if(t == 6) { gt_pan(); gt_graph_full = true; }
        return;
    }
}


/* Tools > Built-In Function n goes into row i (measured: the cursor moves on
   to the next row). Each is typed as its keys would type it; A-D are the keys
   that carry those letters under ALPHA. */
static void built_in(int i, int n)
{
#define LET(k) K_ALPHA, k
#define A_ LET(K_XTT)
#define B_ LET(K_FRAC)
#define C_ LET(K_SQRT)
#define D_ LET(K_POW)
    static uint8_t const typed[7][24] = {
        { A_, K_XTT, K_PLUS, B_ },
        { A_, K_LPAR, K_XTT, K_MINUS, B_, K_RPAR, K_SQUARE, K_PLUS, C_ },
        { A_, K_XTT, K_SQUARE, K_PLUS, B_, K_XTT, K_PLUS, C_ },
        { A_, K_XTT, K_POW, K_3, K_RIGHT, K_PLUS, B_, K_XTT, K_SQUARE, K_PLUS, C_, K_XTT, K_PLUS, D_ },
        { A_, K_SIN, B_, K_XTT, K_PLUS, C_, K_RPAR },
        { A_, K_COS, B_, K_XTT, K_PLUS, C_, K_RPAR },
        { A_, K_TAN, B_, K_XTT, K_PLUS, C_, K_RPAR },
    };
#undef LET
#undef A_
#undef B_
#undef C_
#undef D_
    if(i < 0 || i >= frows()) return;
    if(i >= gt_nfn) {
        if(gt_nfn >= NFUNC) return;
        i = new_row();
    }
    expr_t *e = gt_fn[i].e;
    m2_clear(e);
    cursor_t c = { e, 0 };
    for(int k = 0; k < 24 && typed[n][k]; k++) {
        if(typed[n][k] == K_XTT && !keypad_mod()) m2_insert_string(&c, "\x90");
        else keypad_type(&c, typed[n][k]);
    }
    stored(i);
    if(i < NFUNC - 1) fsel = i + 1;
}

/* Modify > Tools > Copy: graph from's formula into memory to */
void gt_fn_copy(int from, int to)
{
    while(gt_nfn <= to) new_row();
    m2_free(gt_fn[to].e);
    gt_fn[to].e = m2_copy(gt_fn[from].e, NULL, 0);
}

/* GT4: y1 in a row reads the rows as they are being edited (fn_fnmem.h) */
static expr_t const *gt_rows(int f, int part, int *type)
{
    if(f >= gt_nfn) return NULL;
    *type = gt_fn[f].type;
    return part ? gt_fn[f].e2 : gt_fn[f].e;
}

//--- GT4: Tools > Linear Equation (templates) -------------------------------------
/* Measured (emulator, 1 Dec): a full-screen pick of two templates, ax+by+c=0
   and y-y1=m(x-x1), then their coefficients (a, b, c / m, x1, y1, each 0 at
   first: typing replaces the value, EXE goes on to the next, then Execute).
   The row shows "1:Line" over the template with the values on lines. b=0 is
   an X= row (manual). The row keeps its formula in e (so y1 in Calculate
   works on it) and "template,v1,v2,v3" in e2, which the shared store saves. */
extern bopti_image_t img_gt_lin_pick1, img_gt_lin_pick1s, img_gt_lin_pick2, img_gt_lin_pick2s,
    img_gt_lin_icon1, img_gt_lin_icon2, img_gt_lin_text1, img_gt_lin_text2, img_calc_status, img_eq_execute, img_dist_execute,
    img_gt_lin_lab_m, img_gt_lin_lab_x1, img_gt_lin_lab_y1;
static uint32_t const lin_pencil[15] = { 0x00180000, 0x003c0000, 0x001e0000, 0x00ce0000, 0x01e40000,
    0x03f00000, 0x07f00000, 0x0fe00000, 0x1fc00000, 0x3f800000, 0x7f000000, 0xfe000000,
    0xfc000000, 0xf8000000, 0xf0000000 };      /* (dist.c's) */

/* V1APPS3 (measured): the templates' status bar is the list's without its printer icon */
static void lin_status(void)
{
    os_status(&img_status_list);
    drect(FR_X + 171, FR_Y + 4, FR_X + 187, FR_Y + 16, gint_vram[DWIDTH * (FR_Y + 10) + FR_X + 169]);
}

/* black and white swapped in a box (text cut from the OS, on a black bar) */
static void lin_swap(int x, int y, int w, int h)
{
    for(int r = y; r < y + h; r++)
        for(int c = x; c < x + w; c++) {
            uint16_t *p = &gint_vram[DWIDTH * (FR_Y + r) + FR_X + c];
            *p = *p == OS_BLACK ? OS_WHITE : OS_BLACK;
        }
}

/* row i's template (1 or 2) and its three values; 0: not a template row */
int gt_lin_kind(int i, double *v)
{
    if(i < 0 || i >= gt_nfn || !gt_fn[i].e2 || m2_empty(gt_fn[i].e2)) return 0;
    if(gt_fn[i].type != GT_Y && gt_fn[i].type != GT_X) return 0;
    char a[128];
    m2_to_ascii(gt_fn[i].e2, a, sizeof a);
    int k = a[0] - '0';
    if((k != 1 && k != 2) || a[1] != ',') return 0;
    char *p = a + 2;
    for(int j = 0; j < 3; j++) {
        char *q = strchr(p, ',');
        if(q) *q = 0;
        double d = 0;
        if(v) v[j] = ev_value(p, &d) ? d : 0;
        if(!q && j < 2) return 0;
        p = q ? q + 1 : p;
    }
    return k;
}

static void lin_num(double v, char *out, int size) { ev_num_text(v, 10, (char)0x87, out, size); }

/* the row on the Function tab: "1:Line" and the values on their lines */
static void lin_row(int i, int L, bool s)
{
    double v[3];
    int k = gt_lin_kind(i, v);
    uint16_t fg = s ? OS_WHITE : OS_BLACK;
    char t[24];
    snprintf(t, sizeof t, "%d:Line", i + 1);
    os_text(FR_X + 58, FR_Y + L, OSF_MATH, fg, t);
    static short const ul1[3] = { 43, 135, 227 }, ul2[3] = { 67, 151, 255 };
    short const *ul = k == 1 ? ul1 : ul2;
    int ty = L + 33;
    for(int j = 0; j < 3; j++) {
        drect(FR_X + ul[j], FR_Y + L + 51, FR_X + ul[j] + 71, FR_Y + L + 51, fg);
        /* (template 2 shows y1, m, x1 in that order) */
        lin_num(v[k == 1 ? j : (j == 0 ? 2 : j == 1 ? 0 : 1)], t, sizeof t);
        int w = os_text_width(OSF_MENU, t);
        os_text(FR_X + ul[j] + 36 - w / 2, FR_Y + ty, OSF_MENU, fg, t);
    }
    if(k == 1) {
        os_text(FR_X + 115, FR_Y + ty, OSF_MENU, fg, "\x90+");         /* V1APPS3 (measured): the variables' x and y */
        os_text(FR_X + 207, FR_Y + ty, OSF_MENU, fg, "\xE6\xF0+");
        os_text(FR_X + 299, FR_Y + ty, OSF_MENU, fg, "=0");
    }
    else {
        os_text(FR_X + 43, FR_Y + ty, OSF_MENU, fg, "\xE6\xF0-");
        os_text(FR_X + 139, FR_Y + ty, OSF_MENU, fg, "=");
        os_text(FR_X + 223, FR_Y + ty, OSF_MENU, fg, "(\x90-");
        os_text(FR_X + 327, FR_Y + ty, OSF_MENU, fg, ")");
    }
}

static int lin_pick(void)
{
    int sel = 0;
    key_wait_release();
    while(1) {
        os_clear();
        for(int r = 0; r < 2; r++) {
            int top = 48 + 48 * r;
            bool s = r == sel;
            if(s) { drect(FR_X, FR_Y + top, FR_X + list_end(false), FR_Y + top + 47, OS_BLACK);     /* V101FIX */
                    theme_sel_rect(FR_X, FR_Y + top, FR_X + list_end(false), FR_Y + top + 47); }
            bopti_image_t const *t = r ? &img_gt_lin_text2 : &img_gt_lin_text1;
            dimage(FR_X + 19, FR_Y + top + 16, t);
            if(s) lin_swap(19, top + 16, t->width, t->height);
            dimage(FR_X + 305, FR_Y + top + 4, r ? (s ? &img_gt_lin_pick2s : &img_gt_lin_pick2) : (s ? &img_gt_lin_pick1s : &img_gt_lin_pick1));
        }
        os_text(FR_X + 0, FR_Y + 24, OSF_MATH, 0x001f, "Linear Equation");     /* V1APPS3 (measured: row 24) */
        lin_status();
        os_tabs(&img_gt_tabs_func);
        dupdate();
        int k = key_wait();
        if(k == K_UP || k == K_DOWN) sel ^= 1;
        if(k == K_OK || k == K_EXE) return sel + 1;
        if(k == K_BACK || k == K_AC || k == K_HOME) return 0;
    }
}

/* the line in the template's picture is the row's colour (V110AUDITGRAPH, measured: red for y2) */
static void lin_recolour(int x, int y, int w, int h, uint16_t col)
{
    for(int r = 0; r < h; r++)
        for(int c = 0; c < w; c++) {
            uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + x + c];
            if(*p == 0x001f) *p = col;
        }
}

/* the coefficients: rows 0-2, 3 = Execute; true: Execute */
static bool lin_entry(int tpl, double *v, int colour)
{
    static char const *const n1[3] = { "a", "b", "c" };
    static bopti_image_t const *const n2[3] = { &img_gt_lin_lab_m, &img_gt_lin_lab_x1, &img_gt_lin_lab_y1 };
    int sel = 0, ed = -1;
    expr_t *e = NULL;
    cursor_t c = { NULL, 0 };
    key_wait_release();
    while(1) {
        os_clear();
        /* the header: the row's colour box, the template, its picture */
        int ci = colour, kb = ci == 2 ? 1 : ci == 4 ? 2 : 0;
        dimage(FR_X + 4, FR_Y + 37, styles[kb]);
        bopti_image_t const *t = tpl == 1 ? &img_gt_lin_text1 : &img_gt_lin_text2;
        dimage(FR_X + 41, FR_Y + 40, t);
        bopti_image_t const *ic = tpl == 1 ? &img_gt_lin_icon1 : &img_gt_lin_icon2;
        dimage(FR_X + 306, FR_Y + 26, ic);
        if(popup_colours[ci] != 0x001f) lin_recolour(306, 26, ic->width, ic->height, popup_colours[ci]);
        for(int j = 0; j < 3; j++) {
            int y = 72 + 24 * j;
            bool s = j == sel && ed < 0;
            uint16_t fg = s ? OS_WHITE : OS_BLACK;
            if(s) { drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);       /* V1APPS3 (measured: to x 377); V101FIX: the whole width */
                    theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23); }
            int x = 72;
            if(tpl == 1) {
                char l[16];
                snprintf(l, sizeof l, "%s=", n1[j]);
                x = os_text(FR_X + 18, FR_Y + y, OSF_MATH, fg, l) - FR_X;
            }
            else {          /* "x1 =": the maths font's subscript, cut from the OS */
                dimage(FR_X + 18, FR_Y + y, n2[j]);
                if(s) lin_swap(18, y, n2[j]->width, n2[j]->height);
            }
            if(j == ed) { m2_no_box = true; m2_draw(e, x, y, &c); m2_no_box = false; }
            else {
                char num[24];
                lin_num(v[j], num, sizeof num);
                os_text(FR_X + x, FR_Y + y, OSF_MATH, fg, num);
            }
            if(s) for(int r = 0; r < 15; r++)
                for(int b = 0; b < 15; b++)
                    if((lin_pencil[r] >> (31 - b)) & 1) gint_vram[DWIDTH * (FR_Y + y + 4 + r) + FR_X + at_right(362) + b] = OS_WHITE;
        }
        if(sel == 3 && ed < 0) {
            dsubimage(FR_X + at_right(289), FR_Y + 144, &img_dist_execute, 0, 24, 92, 24, DIMAGE_NONE);
            theme_sel_pill(FR_X + at_right(289), FR_Y + 144, FR_X + at_right(289) + 91, FR_Y + 167);
        }
        else dsubimage(FR_X + at_right(289), FR_Y + 144, &img_eq_execute, 0, 0, 90, 24, DIMAGE_NONE);
        lin_status();
        os_tabs(&img_gt_tabs_func);
        dupdate();
        int k = key_wait();
        if(ed >= 0) {
            if(k == K_EXE || k == K_OK) {
                char a[128];
                double d;
                m2_to_ascii(e, a, sizeof a);
                if(m2_empty(e)) continue;
                if(!ev_value(a, &d)) { popup_message(ev_message(ev_value_err), NULL, NULL); continue; }
                v[ed] = d;
                m2_free(e); e = NULL; ed = -1;
                sel++;
                continue;
            }
            if(k == K_BACK) { m2_free(e); e = NULL; ed = -1; continue; }
            if(k == K_AC) { m2_free(e); e = m2_new(NULL, 0, false); c = (cursor_t){ e, 0 }; continue; }
            if(k == K_LEFT) m2_left(&c);
            else if(k == K_RIGHT) m2_right(&c);
            else if(k == K_DEL) m2_delete(&c);
            else keypad_type(&c, k);
            continue;
        }
        if(k == K_UP) sel = list_step(k, sel, 4);
        if(k == K_DOWN) sel = list_step(k, sel, 4);
        if(k == K_BACK || k == K_HOME) return false;
        if(sel == 3 && (k == K_OK || k == K_EXE)) return true;
        if(sel < 3) {
            /* V110AUDITGRAPH (measured): EXE and OK open the value, the cursor before it; DEL does nothing */
            if(k == K_OK || k == K_EXE) {
                char old[24];
                lin_num(v[sel], old, sizeof old);
                e = m2_new(NULL, 0, false);
                c = (cursor_t){ e, 0 };
                m2_insert_string(&c, old);
                c = (cursor_t){ e, 0 };
                ed = sel;
                continue;
            }
            if(k == K_DEL || k == K_AC) continue;
            expr_t *ne = m2_new(NULL, 0, false);
            cursor_t nc = { ne, 0 };
            if(keypad_type(&nc, k)) { e = ne; c = nc; ed = sel; }
            else m2_free(ne);
        }
    }
}

/* Tools > Linear Equation (templates) on row f (a new row when f is the empty one) */
static void linear_equation(int f)
{
    double v[3] = { 0, 0, 0 };
    int tpl = gt_lin_kind(f, v);
    bool picked = !tpl;
    if(f < 0 || f >= NFUNC) return;
    int colour = f < gt_nfn ? gt_fn[f].colour : (uint8_t)GT_CYCLE[f % NCOL];
    while(1) {
        if(picked) {
            tpl = lin_pick();
            if(!tpl) return;
            v[0] = v[1] = v[2] = 0;
        }
        if(lin_entry(tpl, v, colour)) break;
        if(!picked) return;             /* (measured: from a new line, BACK goes back to the two templates) */
    }
    char form[160], co[128], a[3][32];
    for(int j = 0; j < 3; j++) snprintf(a[j], sizeof a[j], "%.12g", v[j]);
    snprintf(co, sizeof co, "%d,%s,%s,%s", tpl, a[0], a[1], a[2]);
    int type = GT_Y;
    if(tpl == 1 && v[1] != 0) snprintf(form, sizeof form, "(-(%s)x-(%s))/(%s)", a[0], a[2], a[1]);
    else if(tpl == 1) { type = GT_X; snprintf(form, sizeof form, "-(%s)/(%s)", a[2], a[0]); }
    else snprintf(form, sizeof form, "(%s)(x-(%s))+(%s)", a[0], a[1], a[2]);
    while(gt_nfn <= f) {             /* the row is new */
        func_t *n = &gt_fn[gt_nfn];
        *n = (func_t){ m2_new(NULL, 0, false), NULL, true, 0, 0, (uint8_t)GT_CYCLE[gt_nfn % NCOL], GT_Y };
        gt_nfn++;
    }
    func_t *g = &gt_fn[f];
    m2_free(g->e);
    if(g->e2) m2_free(g->e2);
    g->e = m2_new(NULL, 0, false);
    cursor_t c1 = { g->e, 0 };
    m2_insert_string(&c1, form);
    g->e2 = m2_new(NULL, 0, false);
    cursor_t c2 = { g->e2, 0 };
    m2_insert_string(&c2, co);
    g->type = type;
    g->rel = 0;
    g->on = true;
    fn_save();
}

/* V110DYNA: Confirm, and the next tab the same (measured): a row on, with a letter to vary */
static bool dyna_ready(void)
{
    bool on = false, let = false;
    for(int i = 0; i < gt_nfn; i++) if(gt_fn[i].on && row_filled(i)) { on = true; if(gt_letter_set(i) & DYNA_LETTERS) let = true; }
    if(!let) popup_message(on ? "No Variable" : "No item is selected", NULL, gt_behind_func);
    return let;
}
/* V110AUDITGRAPH (measured, OS 02.20): the Graph and Table tabs with no row on: "No item is selected", and the
   Function tab stays (it was an empty graph or a table of x alone); the Table tab with x from an empty list: "No Data" */
static bool tab_refused(int tab)
{
    bool on = false;
    for(int i = 0; i < gt_nfn; i++) if(gt_fn[i].on && row_filled(i)) on = true;
    if(on) rows_know();
    if(on && !(tab == 2 && gt_table_no_data())) return false;
    popup_message(on ? "No Data" : "No item is selected", NULL, gt_behind_func);
    return true;
}
extern bool gt_home_next;      /* gt_table.c */
static bool gt_shift;          /* GT5: SHIFT pressed where it types nothing */
os_next_t gt_run(void)
{
    popup_whole_frame = true;
    key_wait_release();
    fn_load();
    fnmem_rows = gt_rows;                   /* GT4 */
    gt_table_reload();
    if(fsel > frows() + !gt_dyna) fsel = 0;
    if(!os_extras && !gt_dyna && os_last_app != os_cur_app) fsel = fpart = ftop = gt_tab = 0;       /* V110KEYS (measured): its first row again after another app */
    fresh = 0;
    if(!gt_dyna) { gt_dyna_tab = 0; vars_app_hook(gt_fn_pack); gt_setup_load(); }
    if(draft.e && draft.dyna == gt_dyna) {
        int i = draft.row;
        bool there = i < gt_nfn ? gt_fn[i].type == draft.type && (!draft.part || gt_fn[i].e2) : i == gt_nfn && i < NFUNC && new_type == draft.type && !draft.part;
        if(there && !gt_tab) { fsel = i; fpart = draft.part; edit_row(i, FIRST_DRAFT); }
        else { m2_free(draft.e); draft.e = NULL; }
    }
    bool undo_due = false;
    int last_tab = gt_tab;
    while(1) {
        if(undo_due) { undo_due = false; undo_grid_done(&gt_undo); }      /* V110DAILY */
        fnmem_forget();                     /* GT4: a row may have changed */
        fnmem_stack_hit = false;
        gt_dim_hit = false;
        gt_syntax_hit = false;
        if(work_left()) {                   /* V200STOP (measured): AC while a graph is worked out: the Function tab, the cursor where it was */
stopped:    gt_pan_quick = gt_slow = false;
            gt_points_mode = 0;
            gt_graph_full = false;
            gt_nmark = 0;
            gt_sketch_clear();
            fresh = 0;
            gt_tab = 0;
        }
        gt_graph_keep(gt_tab == 1);
        if(gt_tab == 0) gt_draw_functions(NULL, -1);
        else if(gt_tab == 1) {
            gt_key_stops = os_extras && !gt_pan_quick;      /* V200EQFAST (a held arrow's next one doesn't end a quick frame) */
            gt_stopped = false;
            gt_graph_screen();
            gt_key_stops = false;
        }
        else gt_draw_table();
        if(work_left()) goto stopped;
        if(gt_tab == 1 && fnmem_stack_hit) {         /* GT4: y1 inside itself: the OS's popup over what was drawn, then the Function tab (measured) */
            fnmem_stack_hit = false;
            popup_message("Stack ERROR", NULL, gt_draw_bare);
            gt_graph_keep(false);
            gt_tab = 0;
            fsel = ftop = 0;
            continue;
        }
        if(gt_tab == 1 && gt_syntax_hit) {     /* V1GRAPH: a row that can't be read: the OS's panel, then the Function tab, the cursor where it was (measured) */
            gt_syntax_hit = false;
            popup_message("Syntax ERROR", NULL, gt_draw_bare);
            gt_graph_keep(false);
            gt_tab = 0;
            continue;
        }
        if(gt_tab == 1 && gt_dim_hit) {     /* APPS1: {1,2,3}x+{1,2}: the same, the cursor where it was (measured) */
            gt_dim_hit = false;
            popup_message("Dimension ERROR", NULL, gt_draw_bare);
            gt_graph_keep(false);
            gt_tab = 0;
            continue;
        }
        int k;
        if(gt_tab == 1 && gt_stopped) {     /* V200EQFAST: a key ended the drawing: the key first */
            gt_pan_quick = false;
            k = key_wait_timeout(GT_TAP_MS);
            if(k < 0) continue;
            goto have_key;
        }
        dupdate();
        bool came = gt_tab == 1 && last_tab != 1;       /* CRITGRAPHFIX: the graph was just opened */
        last_tab = gt_tab;
        int said = came ? gt_empty_check() : 0;
        if(said) { if(said == 2) last_tab = 0; continue; }
        if(gt_pan_quick) {
            /* EZ2: a held arrow's quick frame: nothing within GT_QUIET_MS (the repeats come
               every 50 ms) means it was let go, and the exact frame is drawn */
            k = key_wait_timeout(key_held_ms() ? GT_QUIET_MS : GT_TAP_MS);
            gt_pan_quick = false;
            if(k < 0) continue;
        }
        else if(gt_home_next) { k = K_HOME; gt_home_next = false; }
        else k = tools_next ? K_TOOLS : key_wait();
        tools_next = false;
have_key:
        if(k == K_HOME || (k == K_BACK && os_from_search && gt_tab == 0 && !keypad_mod())) {     /* V110SEARCH: opened from HOME's search: BACK here is the results again */
            gt_paste_clear(); gt_graph_keep(false); fn_save(); fnmem_rows = NULL; return GO_HOME;
        }
        /* GT5 (CG100+): SHIFT SETTINGS swaps Degree and Radian on every tab: the
           status bar at once, the graph redrawn (a Trig window becomes the new
           unit's), the table worked out again. (SHIFT on a row starts typing
           there: the row's own line handles it, see keypad_type) */
        bool shift_was = gt_shift;          /* KEYS1: SHIFT . on the Graph tab */
        {
            bool was = gt_shift;
            gt_shift = k == K_SHIFT && !was && !(gt_tab == 0 && fsel >= 0 && fsel < frows());
            if(k == K_SETTINGS && os_extras && (was || keypad_mod() == 1 /* MOD_SHIFT */)) {
                if(keypad_mod() == 1) keypad_type(NULL, K_SHIFT);     /* (a table line's SHIFT is used up) */
                gt_shift = false;
                gt_angle_toggle();
                if(gt_tab == 2) gt_table_ready();
                continue;
            }
        }
        if(gt_dyna && k == K_PREVTAB) continue;
        if(gt_dyna && (k == K_NEXTTAB || (fsel == frows() && (k == K_OK || k == K_EXE)))) {
            keypad_mod_clear();
            if(!dyna_ready()) continue;
            fn_save();
            dyna_next = true;
            return GO_HOME;
        }
        if(k == K_NEXTTAB || k == K_PREVTAB || k == K_BACK) gt_paste_clear();     /* KEYS1: the tab is left */
        if(k == K_NEXTTAB || k == K_PREVTAB) {
            /* V110AUDITGRAPH (measured): Graph Points is the Table tab: on is Function, back is the Graph tab, whose
               View Window is over the points; BACK there, the points again */
            int pts = gt_tab == 1 ? gt_points_mode : 0;
            if(pts) gt_tab = 2;
            int from_tab = gt_tab;
            if(!gt_tab && tab_refused(k == K_NEXTTAB ? 1 : 2)) continue;
            gt_tab = (gt_tab + (k == K_NEXTTAB ? 1 : 2)) % 3;
            if(gt_tab == 1 && fresh && fresh == gt_picture_key()) { fresh = 0; gt_graph_full = false; continue; }
            fresh = from_tab == 1 && !gt_tab && !gt_points_mode ? gt_picture_key() : 0;
            if(fresh) { gt_graph_full = false; continue; }
            gt_points_mode = 0;
            bool was_full = gt_graph_full;      /* GT4: the graph behind Invalid Graph Type */
            gt_graph_full = false;
            gt_nmark = 0;
            gt_sketch_clear();
            /* INP2 (measured): BACK on the View Window goes back to the tab it came from */
            if(gt_tab == 1 && gt_show_vwin) {
                /* (measured: over the tab it came from) */
                gt_points_mode = pts;
                bool draw = gt_view_window(pts ? gt_behind_graph : from_tab == 2 ? gt_draw_table : gt_behind_func, true);
                if(!draw) { gt_tab = pts ? 1 : from_tab; gt_graph_full = pts; continue; }
                gt_points_mode = 0;
            }
            else if(gt_tab == 1 && k == K_NEXTTAB) gt_range_check();
            if(gt_tab == 2 && gt_table_invalid()) {       /* GT4 (measured: over the tab it came from, then the Function tab) */
                gt_graph_full = was_full;
                popup_message("Invalid Graph Type", gt_table_invalid_why(), k == K_NEXTTAB ? gt_graph_screen : gt_behind_func);
                gt_graph_full = false;
                gt_tab = 0;
                continue;
            }
            if(gt_tab == 2) gt_table_ready();
            gt_split_pts = 0; gt_split_graph_on = false;       /* GT4: nothing drawn in the half window at first (measured) */
            continue;
        }
        if(gt_tab == 2 && gt_set.with_table && gt_split_graph_on) {     /* GT4: the graph window is active */
            gt_split_key(k);           /* V1APPS3 */
            continue;
        }
        if(gt_tab == 2) {
            if(k == K_TOOLS) gt_tab = gt_table_tools();
            else if(k == K_SETTINGS) gt_setup_menu(gt_draw_table);
            else if(k == K_BACK) gt_tab = 0;
            else gt_table_key(k);
            continue;
        }
        if(gt_tab == 0 && (k == K_UNDO || k == K_REDO)) { undo_grid(&gt_undo, k); continue; }     /* V110DAILY */
        if(gt_tab == 0 && k != K_UP && k != K_DOWN && k != K_LEFT && k != K_RIGHT && k != K_SHIFT && k != K_ALPHA
           && k != K_SETTINGS && k != K_BACK) { undo_grid_save(&gt_undo); undo_due = true; }
        if(gt_tab == 0 && (gt_dyna || !os_extras) && k == K_TOOLS && (fsel < 0 || fsel >= frows())) continue;      /* (measured in both apps) */
        if(gt_tab == 0 && k == K_TOOLS) {
            int r = gt_func_tools(fsel, gt_behind_func);
            if(r == 1 && fsel >= 0 && fsel < frows() && confirm("Delete Formula?") && fsel < gt_nfn) fn_delete(fsel);     /* (measured: asks here too) */
            if(r == 2) delete_all();
            if(r >= 10 && r < 17) built_in(fsel, r - 10);
            if(r == 20 && fsel >= 0 && fsel < frows()) linear_equation(fsel);      /* GT4 */
            if(xq_home) { m2_free(xq_draw_e); xq_draw_e = NULL; xq_home = false; gt_graph_keep(false); fn_save(); fnmem_rows = NULL; return GO_HOME; }     /* HOMES4 */
            if(xq_draw_e) {
                /* PFIX2: Inverse / Composite > Draw: the answer in a new y= row, then the graph */
                if(gt_nfn < NFUNC) {
                    int i = gt_nfn++;
                    gt_fn[i] = (func_t){ .e = xq_draw_e, .e2 = NULL, .on = true, .type = GT_Y, .rel = 0, .colour = GT_CYCLE[i % NCOL] };
                    fsel = i;
                    fn_save();
                    gt_tab = 1; gt_points_mode = 0; gt_graph_full = false; gt_nmark = 0; gt_sketch_clear();
                    if(!gt_show_vwin) gt_range_check();
                }
                else m2_free(xq_draw_e);
                xq_draw_e = NULL;
            }
            continue;
        }
        /* DEL and AC on the list ask first (measured) */
        if(gt_tab == 0 && k != K_SHIFT && k != K_ALPHA
           && (k == K_UP || k == K_DOWN || k == K_OK || k == K_EXE || k == K_LEFT || k == K_RIGHT
               || k == K_TOOLS || k == K_BACK || k == K_SETTINGS || k == K_VARIABLE || (k == K_CATALOG && !(os_extras && keypad_mod() == 1))
               || (k == K_FORMAT && keypad_mod() != 2) || k == K_PGUP || k == K_PGDOWN || k == K_DEL || k == K_AC
               || fsel < 0 || fsel >= frows()))
            keypad_mod_clear();             /* KEYS1: a key that types nothing takes SHIFT/ALPHA off */
        if(gt_tab == 0 && k == K_DEL) {
            if(fsel >= 0 && fsel < frows() && confirm("Delete Formula?") && fsel < gt_nfn) fn_delete(fsel);
            continue;
        }
        if(gt_tab == 0 && k == K_AC) { delete_all(); continue; }
        if(gt_tab == 0 && !os_extras && (k == K_VARIABLE || k == K_CATALOG) && (fsel < 0 || fsel >= frows())) continue;   /* V110KEYS (measured) */
        if(gt_tab == 0 && k == K_VARIABLE) {
            if(fsel >= 0 && fsel < frows()) edit_row(fsel, K_VARIABLE);
            else {          /* the header and the buttons: nowhere to put it */
                fn_save();
                expr_t *e = m2_new(NULL, 0, false);
                cursor_t c = { e, 0 };
                variables(&c, gt_behind_func);
                m2_free(e);
            }
            continue;
        }
        if(gt_tab == 0 && k == K_CATALOG) {
            if(fsel >= 0 && fsel < frows()) edit_row(fsel, K_CATALOG);
            else {
                expr_t *e = m2_new(NULL, 0, false);
                cursor_t c = { e, 0 };
                catalog(&c, gt_behind_func);
                m2_free(e);
            }
            continue;
        }
        if(gt_dyna && k == K_SETTINGS) { dyna_settings(gt_behind_func); continue; }
        if(gt_tab == 0 && k == K_SETTINGS) { gt_setup_menu(gt_behind_func); continue; }
        if(gt_tab == 0) {
            int rows = frows();
            /* V1APPS3: a Param row's Xt and Yt are lit one at a time (measured) */
            bool two = fsel >= 0 && fsel < rows && two_lines(fsel);
            if(k == K_DOWN && two && fpart == 0) { fpart = 1; continue; }
            if(k == K_UP && two && fpart == 1) { fpart = 0; continue; }
            if(k == K_DOWN) { fsel = fsel >= rows + !gt_dyna ? -1 : fsel + 1; fpart = 0; }
            if(k == K_UP) {
                fsel = fsel <= -1 ? rows + !gt_dyna : fsel - 1;
                fpart = fsel >= 0 && fsel < rows && two_lines(fsel);
            }
            /* V110KEYS (measured): the page keys go to the header and to the last button */
            if(k == K_PGUP) { fsel = -1; fpart = 0; continue; }
            if(k == K_PGDOWN) { fsel = rows + !gt_dyna; fpart = 0; continue; }
            if(fsel >= rows && (k == K_OK || k == K_EXE) && tab_refused(fsel - rows + 1)) continue;
            if(fsel == rows && (k == K_OK || k == K_EXE)) {
                if(fresh && fresh == gt_picture_key()) { fresh = 0; gt_tab = 1; gt_graph_full = false; continue; }
                fresh = 0;
                /* V1APPS3 (measured, OS 02.20): Draw Graph shows the View Window first, as the Graph tab does */
                if(gt_show_vwin && !gt_view_window(gt_behind_func, true)) continue;
                gt_tab = 1; gt_points_mode = 0; gt_graph_full = false; gt_nmark = 0; gt_sketch_clear(); if(!gt_show_vwin) gt_range_check(); continue;
            }
            if(fsel == rows + 1 && (k == K_OK || k == K_EXE) && gt_table_invalid()) { popup_message("Invalid Graph Type", gt_table_invalid_why(), gt_behind_func); continue; }   /* GT4 */
            if(fsel == rows + 1 && (k == K_OK || k == K_EXE)) { gt_tab = 2; gt_table_ready(); gt_trow = gt_ttop = gt_tcol = 0; continue; }
            if(fsel == -1 && (k == K_OK || k == K_EXE || k == K_RIGHT)) { setup(); continue; }
            if(fsel < 0 || fsel >= rows) continue;
            /* KEYS1 (measured): SHIFT or ALPHA on a row shows its indicator and the row stays
               selected; the next key starts the row with its shifted function */
            if(k == K_SHIFT || k == K_ALPHA) { keypad_type(NULL, k); continue; }
            if(k == K_0 && keypad_mod() == 1 /* MOD_SHIFT */) { keypad_mod_clear(); continue; }     /* V110KEYS (measured): no CLIP here */
            if((k == K_OK || k == K_EXE) && gt_lin_kind(fsel, NULL)) { linear_equation(fsel); continue; }    /* GT4 (measured: OK opens the values) */
            if(k == K_OK || k == K_EXE || k == K_RIGHT || k == K_LEFT) edit_row(fsel, k == K_LEFT ? -1 : -2);   /* manual: l, r or E; INP2 (measured): LEFT at the end, RIGHT and OK at the start */
            else if(k != K_UP && k != K_DOWN && k != K_TOOLS && k != K_BACK
                    && k != K_SETTINGS && k != K_VARIABLE && k != K_CATALOG && (k != K_FORMAT || keypad_mod() == 2 /* MOD_ALPHA: Ans */)
                    && k != K_PGUP && k != K_PGDOWN)
                edit_row(fsel, k);
        }
        else if(k == K_BACK) { if(!gt_points_mode) fresh = gt_picture_key(); gt_tab = gt_points_mode ? 2 : 0; gt_points_mode = 0; }
        else if(k == K_TOOLS) {
            graph_tools();
            gt_graph_full = true;
            if(xq_home) { xq_home = false; gt_graph_keep(false); fn_save(); fnmem_rows = NULL; return GO_HOME; }     /* HOMES4 */
        }
        else if(k == K_SETTINGS) {
            gt_setup_t was = gt_set;
            int angle = ev_angle;
            bool der = gt_derivative, vwin = gt_show_vwin;
            gt_setup_menu(gt_behind_graph);
            gt_graph_full = true;
            /* a setting changed: the graph is dropped (measured) */
            if(memcmp(&was, &gt_set, sizeof was) || angle != ev_angle || der != gt_derivative
               || vwin != gt_show_vwin) gt_tab = 0;
        }
        else if(k == K_DOT && shift_was) {     /* KEYS1: PASTE: the clipboard's function drawn too */
            gt_paste_graph(clip_get());
            gt_graph_full = true;
        }
        else if(k == K_SHIFT && os_shift_unused) gt_graph_full = true;
        else if(k != K_SHIFT && k != K_ALPHA) gt_graph_key(k);
    }
}



//--- V110DYNA: Dyna Graph's way in and out ----------------------------------------------
static struct { uint8_t type, rel; } gt_was;
void gt_dyna_load(void)
{
    if(!gt_dyna) {
        fsel = ftop = fpart = gt_tab = 0;     /* (measured: each app opens on row 1 after the other) */
        gt_dyna = true;
    }
    fn_load();
    fnmem_rows = gt_rows;
    fnmem_forget();
}
bool gt_dyna_func(void)
{
    dyna_next = false;
    gt_was.type = new_type; gt_was.rel = new_rel;
    if(new_type > GT_PARAM || new_rel) new_type = new_rel = 0;
    uint8_t t = new_type;
    gt_run();
    if(new_type == t) { new_type = gt_was.type; new_rel = gt_was.rel; }      /* no other type picked: Graph&Table's stays */
    return dyna_next;
}
void gt_dyna_leave(void)
{
    fn_save();
    gt_dyna = false;
    fsel = ftop = fpart = 0;
    fnmem_rows = NULL;
}

//--- UX2 (CG100+): an Equation row's exact solutions ------------------------------------

void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */

/* Tools > Solve on an Equation row: in x alone, its solutions (solve(, then
   trigsolve( over one turn); with Y in it, Y made the subject. The answer and
   the method lines are shown in the Working viewer under the equation. */
void gt_eq_solve(int f, void (*under)(void))
{
    char *a = malloc(600);
    if(!a) return;
    char *cmd = a + 256;
    m2_to_ascii(gt_fn[f].e, a, 256);
    bool has_y = strchr(a, 'Y') != NULL;
    expr_t *res = m2_new(NULL, 0, false);
    int code = EV_SYNTAX;
    snprintf(cmd, 340, has_y ? "solve(%s,Y)" : "solve(%s)", a);
    bool ok = cas_line(cmd, res, &code) && !code;
    if(!ok && !has_y) {
        m2_clear(res);
        snprintf(cmd, 340, "trigsolve(%s)", a);
        code = EV_SYNTAX;
        ok = cas_line(cmd, res, &code) && !code;
    }
    free(a);
    if(!ok) {
        m2_free(res);
        popup_message("Cannot solve this", "equation exactly.", under);
        return;
    }
    cursor_t c = { res, 0 };
    if(cas_last) m2_insert_string(&c, has_y ? "Y=" : "\x90=");       /* (words stand alone: No Solution, True for every x) */
    int n = cas_work_nrows;
    expr_t **rows = malloc((n + 1) * sizeof *rows);
    if(rows) {
        rows[0] = res;
        for(int i = 0; i < n; i++) rows[i + 1] = cas_work_rows[i];
        working_view(gt_fn[f].e, rows, n + 1);
        free(rows);
    }
    for(int i = 0; i < n; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    m2_free(res);
}

//--- EACT3: the graph or the table on an eActivity card ---------------------------------
#include "eact_live.h"
double gt_nice_scale(double v);
extern bool gt_sketch_off;
int gt_live_cols(int *out, int max);
void gt_live_col(livecard_t *l, int c, int col);

static int by_value(void const *a, void const *b)
{
    double x = *(double const *)a, y = *(double const *)b;
    return (x > y) - (x < y);
}
/* the x range stays; y from the values without their far ends (a pole, a steep power), the x axis in it */
void gt_live_fit(void)
{
    enum { STEP = 6, MAX = 4 * (GW / STEP + 1) };
    double *v = malloc(MAX * sizeof *v);
    int n = 0;
    if(!v) return;
    fn_load();
    fnmem_rows = gt_rows;
    fnmem_forget();
    for(int i = 0; i < gt_nfn; i++) {
        if(!gt_yfn(i)) continue;
        for(int c = GX0; c <= GX1 && n < MAX; c += STEP) {
            bool ok;
            double y = gt_fval(i, gt_col_x(c), &ok);
            if(ok && isfinite(y)) v[n++] = y;
        }
    }
    fnmem_rows = NULL;
    if(n > 4) {
        qsort(v, n, sizeof *v, by_value);
        double lo = v[n / 12], hi = v[n - 1 - n / 6];
        if(hi - lo > 4 * (v[n / 2] - lo) + 8 && v[n / 2] > lo) hi = lo + 4 * (v[n / 2] - lo) + 8;
        if(lo > 0) lo = 0;
        if(hi < 0) hi = 0;
        if(hi - lo < 1e-9) { lo -= 3.1; hi += 3.1; }
        double pad = (hi - lo) / 6;
        gt_ymin = lo - pad;
        gt_ymax = hi + pad;
        /* to two digits: the window's own form shows these */
        double u = pow(10, floor(log10(gt_ymax - gt_ymin)) - 1);
        gt_ymin = floor(gt_ymin / u) * u;
        gt_ymax = ceil(gt_ymax / u) * u;
        gt_yscl = 1;
        double const px = GH / (gt_ymax - gt_ymin);
        for(int i = 0; i < 40 && gt_yscl * px < 18; i++) gt_yscl = gt_nice_scale(gt_yscl * 2.5);
        for(int i = 0; i < 40 && gt_yscl * px > 60; i++) gt_yscl = gt_nice_scale(gt_yscl / 2.2);
    }
    free(v);
}

bool gt_live(livecard_t *l, int view)
{
    value_t *keep = malloc(sizeof(value_t) * 26);      /* (drawing leaves X, R, T and theta changed) */
    if(!keep) { snprintf(l->why, sizeof l->why, "Memory ERROR"); return false; }
    memcpy(keep, ev_vars, sizeof(value_t) * 26);
    fn_load();
    fnmem_rows = gt_rows;
    fnmem_forget();
    fnmem_stack_hit = gt_dim_hit = gt_syntax_hit = false;
    gt_setup_t const set = gt_set;
    int const marks = gt_nmark, s1 = gt_shade_fn, s2 = gt_shade_fn2, points = gt_points_mode, member = gt_member;
    bool const guide = gt_guide_on, full = os_full_screen, dyna = gt_dyna, split = gt_split_live;
    gt_dyna = false;
    gt_setup_load();
    int f = -1;
    for(int i = gt_nfn - 1; i >= 0; i--) if(gt_fn[i].on && !m2_empty(gt_fn[i].e)) f = i;
    if(f < 0) {
        snprintf(l->why, sizeof l->why, gt_nfn ? "No graph is switched on" : "No graph yet");
        goto done;
    }
    static char const *const side[] = { "y", "r", "Xt", "X", "" };
    int const ty = gt_fn[f].type;
    l->colour = gt_fcol(f);
    if(ty < GT_EQ) {
        char const *rel = gt_fn[f].rel && gt_fn[f].rel < 5 ? gt_rel_text[gt_fn[f].rel] : "=";
        snprintf(l->name, sizeof l->name, "%s%d%s", side[ty], f + 1, rel);
    }
    l->e = m2_copy(gt_fn[f].e, NULL, 0);
    if(view != LV_TABLE) {
        /* the same window on the card's fewer rows: more of y drawn, and only the middle rows shown */
        double const w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
        double mid = (gt_ymin + gt_ymax) / 2, half = (gt_ymax - gt_ymin) / 2 * GH / (LIVE_H - 4);
        gt_ymin = mid - half;
        gt_ymax = mid + half;
        for(int i = 0; i < 20 && gt_yscl > 0 && gt_yscl * GH / (2 * half) < 15; i++) gt_yscl = gt_nice_scale(gt_yscl * 2.5);
        gt_set.axes = GT_AXES_SCALE;
        gt_set.label = false;           /* (the axes' letters would be cut) */
        gt_set.with_table = false;
        gt_nmark = gt_points_mode = gt_member = 0;
        gt_shade_fn = gt_shade_fn2 = -1;
        gt_guide_on = gt_split_live = os_full_screen = false;
        gt_sketch_off = true;
        gt_graph_keep(false);
        gt_draw_bare();
        gt_sketch_off = false;
        l->kind = LIVE_PICTURE;
        l->h = LIVE_H;
        l->y0 = (int16_t)((GY0 + GY1 - LIVE_H) / 2);
        snprintf(l->xn, sizeof l->xn, "\x90=");
        snprintf(l->yn, sizeof l->yn, "y=");
        if(gt_yfn(f)) {
            int best = 0;
            double near = 1e300;
            for(int c = GX0 + 3; c < GX1 - 3 && l->n < LIVE_PTS; c += 3) {
                bool ok;
                double x = gt_clean(gt_col_x(c), gt_xmax - gt_xmin), y = gt_fval(f, x, &ok);
                if(!ok || !isfinite(y)) continue;
                int r = gt_sy(y);
                if(r < l->y0 || r >= l->y0 + LIVE_H) continue;
                l->px[l->n] = (int16_t)c;
                l->py[l->n] = (int16_t)r;
                l->x[l->n] = x;
                l->y[l->n] = y;
                if(fabs(c - (GX0 + GX1) / 2.0) < near) { near = fabs(c - (GX0 + GX1) / 2.0); best = l->n; }
                l->n++;
            }
            l->first = (int16_t)best;
        }
        gt_xmin = w[0]; gt_xmax = w[1]; gt_xscl = w[2]; gt_ymin = w[3]; gt_ymax = w[4]; gt_yscl = w[5];
    }
    else if(gt_table_invalid()) snprintf(l->why, sizeof l->why, "This graph has no table");
    else {
        int col[LIVE_COLS], n = gt_live_cols(col, LIVE_COLS - 1);
        l->kind = LIVE_TABLE;
        l->ncol = (uint8_t)(n + 1);
        gt_live_col(l, 0, -1);
        for(int c = 0; c < n; c++) gt_live_col(l, c + 1, col[c]);
    }
    char const *why = fnmem_stack_hit ? "Stack ERROR" : gt_syntax_hit ? "Syntax ERROR" : gt_dim_hit ? "Dimension ERROR" : NULL;
    if(why) { l->kind = LIVE_NONE; snprintf(l->why, sizeof l->why, "%s", why); }
done:
    fnmem_stack_hit = gt_dim_hit = gt_syntax_hit = false;
    fnmem_rows = NULL;
    fnmem_forget();
    gt_set = set;
    gt_nmark = marks; gt_shade_fn = s1; gt_shade_fn2 = s2; gt_points_mode = points; gt_member = member;
    gt_guide_on = guide; os_full_screen = full; gt_dyna = dyna; gt_split_live = split;
    memcpy(ev_vars, keep, sizeof(value_t) * 26);
    free(keep);
    return l->kind != LIVE_NONE;
}

void gt_live_put(expr_t const *e)
{
    bool const dyna = gt_dyna;
    gt_dyna = false;
    fn_load();
    int f = -1;
    for(int i = gt_nfn - 1; i >= 0; i--) if(gt_fn[i].on && !m2_empty(gt_fn[i].e)) f = i;
    expr_t *c = m2_copy(e, NULL, 0);
    if(c && f < 0 && gt_nfn < NFUNC) {
        f = gt_nfn++;
        gt_fn[f] = (func_t){ .e = m2_new(NULL, 0, false), .on = true, .type = GT_Y, .colour = GT_CYCLE[f % NCOL] };
    }
    if(c && f >= 0) {
        gt_close_brackets(c);
        m2_free(gt_fn[f].e);
        gt_fn[f].e = c;
        fn_save();
    }
    else m2_free(c);
    gt_dyna = dyna;
}
