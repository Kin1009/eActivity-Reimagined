/* CG100+ (GEOMBOX): Geometry with the + on. Part of geom.c, whose tools, figures and measurements it uses; with the +
   off none of it is reached.
   - an empty drawing asks what to draw: five numbered cards;
   - the status bar says what a tool wants next, a bubble by the pointer how long the line is so far;
   - what is selected is blue and thick, with a card that says what it is and its first measurement;
   - VARIABLE: its measurements side by side at the bottom: LEFT and RIGHT choose, a number changes, EXE locks;
   - TOOLS: every tool as a numbered picture, on five tabs;
   - the bottom bar says what the keys do now. */

#define B_BAR (at_bottom(193))          /* the bar of keys: the drawing ends above it */

//--- the status bar and the bar of keys -------------------------------------------------------------

static char const *const b_tool[T_FUNC] = { "Point", "Segment", "Line", "Ray", "Vector", "Circle", "Arc", "Semicircle",
    "Triangle", "Isosceles", "Rectangle", "Square", "Polygon", "n-gon", "f(x)" };
static char const *b_prompt(char *t, int size)
{
    if(msg[0]) return msg;
    if(grasp) return gpan ? "Move the drawing" : "Move it, then put it down";
    char const *p = tool_prompt(), *what = "";
    if(p) return p;
    if(tool == T_ZBOX) return npick ? "Zoom Box: the other corner" : "Zoom Box: put a corner";
    if(tool == T_PAN) return "Pan: take hold, then move";
    if(tool == T_SCROLL) return "Scroll: use the arrows";
    if(!tool || tool > T_NGON) return NULL;
    switch(tool) {
    case T_POINT: what = "put it"; break;
    case T_CIRC: case T_NGON: what = !npick ? "put the center" : tool == T_CIRC ? "now how wide" : "put a corner"; break;
    case T_ARC: what = !npick ? "put the center" : npick == 1 ? "put the start" : "put the end"; break;
    case T_TRI: case T_ISO: case T_RECT: case T_SQ: what = npick ? "now the opposite corner" : "put a corner"; break;
    case T_POLY:
        if(npick > 2) { snprintf(t, size, "Polygon: point %d, or back on the 1st", npick + 1); return t; }
        /* fall through */
    default: snprintf(t, size, "%s: put the %s point", b_tool[tool - 1], npick == 0 ? "1st" : npick == 1 ? "2nd" : "3rd"); return t;
    }
    snprintf(t, size, "%s: %s", b_tool[tool - 1], what);
    return t;
}
static void b_status(void)
{
    char t[64];
    os_status(&img_ps_status);
    char const *p = b_prompt(t, sizeof t);
    card_head(p ? p : "Geometry", no_word || anim_on || p ? NULL : angle_unit() ? "Rad" : "Deg");
}
static void b_hints(void)
{
    static char const *const h_empty[] = { "EXE", "Draw", "<>", "Choose", "TOOLS", "All tools", NULL },
        *const h_put[] = { "EXE", "Put", "1-9", "Jump", "BACK", "Stop", NULL },
        *const h_pick[] = { "EXE", "Choose", "BACK", "Stop", NULL },
        *const h_move[] = { "EXE", "Put down", "BACK", "Cancel", NULL },
        *const h_sel[] = { "VARIABLE", "Measure", "x,0,T", "Move", "DEL", "Delete", NULL },
        *const h_hv[] = { "EXE", "Select", "VARIABLE", "Measure", "TOOLS", "Tools", NULL },
        *const h_none[] = { "TOOLS", "Tools", "1-9", "Jump", "FORMAT", "See it all", NULL },
        *const h_box[] = { "0-9", "Change", "EXE", "Lock", "<>", "Next", "TOOLS", "More", NULL },
        *const h_shut[] = { "0-9", "Change", "EXE", "Unlock", "<>", "Next", NULL },
        *const h_look[] = { "<>", "Next", "BACK", "Close", NULL },
        *const h_name[] = { "EXE", "Change", "<>", "Next", "BACK", "Close", NULL },
        *const h_type[] = { "EXE", "Set it", "AC", "Clear", "BACK", "Leave it", NULL };
    int s[MSEL], ns, k[8], nk, ki, m = m_now(s, &ns, k, &nk, &ki);
    card_hints(mbox ? medit ? h_type : m_can(s, ns, m) ? m_shut(s, ns, m) ? h_shut : h_box : m == M_LABEL || m == M_TEXT || m == M_EXPR ? h_name : h_look : grasp ? h_move : tool == T_SCROLL ? h_pick + 2 : tool && tool_points(tool) ? h_put : tool ? h_pick
        : b_asks() ? h_empty : ns || nk ? h_sel : hv >= 0 ? h_hv : h_none);
}

//--- a tool's picture, half as big (22 x 20) --------------------------------------------------------

__attribute__((optimize("O2")))
static void b_icon(int k, int x, int y, bool half, bool on)
{
    /* drawn, read back and put as the darkest of each 2 x 2: a thin line stays */
    int const w = 22, h = 20, X = FR_X + x, Y = FR_Y + y;
    static uint16_t keep[40][44];
    uint16_t *v = gint_vram + DWIDTH * Y + X;
    for(int j = 0; j < 40; j++) memcpy(keep[j], v + DWIDTH * j, sizeof keep[j]);
    dsubimage(X, Y, &img_geom_icons, 0, k * 40, 44, 40, DIMAGE_NONE);
    if(!half) {                             /* (V103PERF: in one go, nothing to compare) */
        for(int j = 0; j < 40; j++, v += DWIDTH) for(int i = 0; i < 44; i++) {
            uint16_t c = v[i];
            if(on && (c >> 11) < 12 && (c >> 5 & 63) < 24 && (c & 31) > 15) c = OS_BLACK;
            v[i] = (c & 0xe71c) == 0xe71c || i + j < 6 || i + 39 - j < 6 ? keep[j][i] : c;
        }
        return;
    }
    static uint16_t out[40][44];
    int const n = 2;
    for(int j = 0; j < h; j++) for(int i = 0; i < w; i++) {
        uint16_t c = OS_WHITE;
        int best = 1 << 20;
        for(int b = n * j; b < n * j + n; b++) for(int a = n * i; a < n * i + n; a++) {
            if(a + b < 6 || a + 39 - b < 6) continue;           /* (not the tab's corners, white here) */
            uint16_t d = v[DWIDTH * b + a];
            int l = (d >> 11) * 2 + (d >> 5 & 63) * 2 + (d & 31);
            if(l < best) { best = l; c = d; }
        }
        if(on && (c >> 11) < 12 && (c >> 5 & 63) < 24 && (c & 31) > 15) c = OS_BLACK;     /* (blue on the lit card: hard to read in some themes) */
        out[j][i] = c;
    }
    for(int j = 0; j < 40; j++) memcpy(v + DWIDTH * j, keep[j], sizeof keep[j]);
    for(int j = 0; j < h; j++) for(int i = 0; i < w; i++) if((out[j][i] & 0xe71c) != 0xe71c) v[DWIDTH * j + i] = out[j][i];
}

//--- nothing drawn yet: what do you want to draw? ---------------------------------------------------

static int b_ask;                       /* the lit card, or -1: put away with BACK */
static int8_t const b_first[5] = { T_TRI, T_CIRC, T_SEG, T_RECT, T_POINT };
static bool b_asks(void) { if(G->n) b_ask = 0; return !G->n && !tool && !mbox && !grasp && b_ask >= 0 && !anim_on; }
static void b_ask_draw(void)
{
    int x0 = at_mid_x(6), y0 = at_bottom(103);
    card_box(x0, y0, x0 + 371, y0 + 87, 7, 1, CARD_EDGE, OS_WHITE);
    card_say(x0 + 10, y0 + 4, OSF_MENU, OS_BLACK, 0, "What do you want to draw?");
    for(int i = 0; i < 5; i++) {
        int x = x0 + 6 + 73 * i, y = y0 + 24;
        bool on = i == b_ask;
        card_frame(x, y, x + 67, y + 58, on, 23, FR_H - 1);
        b_icon(b_first[i] - 1, x + 14, y + 2, false, on);
        card_number(x + 4, y + 4, i, OS_BLACK, on ? CARD_FILL : OS_WHITE, 23, FR_H - 1);
        card_say(x + 34, y + 44, OSF_SMALL, OS_BLACK, 1, b_tool[b_first[i] - 1]);
    }
}
static bool b_ask_key(int k)
{
    if(!b_asks()) return false;
    int n = card_key(k, 5);
    if(k == K_OK || k == K_EXE) n = b_ask;
    if(n >= 0) { b_ask = n; set_tool(b_first[n]); return true; }
    if(k == K_LEFT || k == K_RIGHT) { b_ask = (b_ask + (k == K_LEFT ? 4 : 1)) % 5; return true; }
    if(k == K_BACK && !os_from_search) { b_ask = -1; return true; }
    return k == K_UP || k == K_DOWN;
}

//--- on the drawing ---------------------------------------------------------------------------------

/* squared paper, under everything (Grid is Off in Settings; its On and Line are Casio's own) */
static bool b_grid = true;
static void b_paper(void)
{
    if(!b_grid || set_get(SI_GEO_GRID) != 1) return;
    double sp = 1, sx, sy;
    while(sp * vs < 14) sp *= sp * vs * 5 < 14 ? 5 : 2;
    while(sp * vs > 60) sp /= 2;
    for(double x = floor(s2wx(0) / sp) * sp; x <= s2wx(FR_W); x += sp) { w2s(x, 0, &sx, &sy); bar((int)floor(sx + .5), TOP, (int)floor(sx + .5), B_BAR - 1, 0xdefb); }
    for(double y = floor(s2wy(B_BAR) / sp) * sp; y <= s2wy(TOP); y += sp) { w2s(0, y, &sx, &sy); if(sy >= TOP) bar(0, (int)floor(sy + .5), FR_W - 1, (int)floor(sy + .5), 0xdefb); }
}
static void b_bubble(int x, int y, char const *t)
{
    int w = os_text_width(OSF_MENU, t) + 14;
    if(x + w > FR_W - 3) { x = FR_W - 4 - w; y = my + 28; if(y + 23 > B_BAR) y = my - 34; }     /* (under the arrow, or over it: not on the line) */
    if(x < 2) x = 2;
    if(y < TOP + 3) y = TOP + 3;
    if(y + 21 > B_BAR - 2) y = B_BAR - 24;
    card_box(x, y, x + w, y + 21, 6, 1, BLUE, OS_WHITE);
    card_say(x + 7, y + 2, OSF_MENU, BLUE, 0, t);
}
static void b_num(double v, char *t, int size)
{
    snprintf(t, size, "%.2f", v);
    char *p = strchr(t, '.');
    if(p && !strcmp(p, ".00")) *p = 0;
}
/* the figure so far: its last side, its radius, the box it is in */
static void b_live(void)
{
    if(!npick || !tool || tool > T_NGON) return;
    int k = tool == T_ARC ? 0 : npick - 1;
    double x = pick[k] >= 0 ? G->o[pick[k]].x : pkx[k], y = pick[k] >= 0 ? G->o[pick[k]].y : pky[k], X = s2wx(mx), Y = s2wy(my);
    char t[48], a[20], b[20];
    b_num(hypot(X - x, Y - y), a, sizeof a);
    if(tool == T_LINE || tool == T_RAY) { if(X == x) return; b_num((Y - y) / (X - x), a, sizeof a); }
    if(tool >= T_TRI && tool <= T_SQ) { b_num(fabs(X - x), a, sizeof a); b_num(fabs(Y - y), b, sizeof b); snprintf(t, sizeof t, "%s \xA9 %s", a, b); }
    else snprintf(t, sizeof t, "%s %s", TR(tool == T_LINE || tool == T_RAY ? "Slope" : tool == T_CIRC || tool == T_ARC || tool == T_NGON ? "Radius"
        : tool == T_SEMI ? "Diameter" : "Length"), a);
    b_bubble(mx + 18, my - 6, t);
}

static char const *b_kind_name(int m, int ns)
{
    static char const *const n[] = { "", "Position", "Length", "Slope", "Equation", "Radius", "Circumference", "Area", "Angle", "Perimeter", "Arc length", "Vector", "Name",
        "Other angle", "Same length?", "On it?", "Expression", "Text" };
    return m == M_LEN && ns > 1 ? "Distance" : n[m];
}
/* what is selected, in words: "Segment AC" */
static void b_name(int const *s, int ns, char *t, int size)
{
    static char const *const n[GK_NK] = { [GK_PT] = "Point", [GK_ON] = "Point", [GK_MID] = "Midpoint", [GK_INT] = "Crossing", [GK_XPT] = "Point",
        [GK_SEG] = "Segment", [GK_LINE] = "Line", [GK_RAY] = "Ray", [GK_VEC] = "Vector", [GK_PBIS] = "Bisector", [GK_PERP] = "Perpendicular",
        [GK_PAR] = "Parallel", [GK_ABIS] = "Bisector", [GK_TAN] = "Tangent", [GK_CIRC] = "Circle", [GK_ARC] = "Arc", [GK_SEMI] = "Semicircle",
        [GK_POLY] = "Shape", [GK_TEXT] = "Text", [GK_FUNC] = "Function", [GK_MEAS] = "Measurement", [GK_EXPR] = "Expression", [GK_ANG] = "Angle" };
    gob_t const *o = &G->o[s[0]];
    if(ns > 1) { snprintf(t, size, "%d selected", ns); return; }
    if(o->k == GK_POLY && (o->n == 3 || o->n == 4)) { snprintf(t, size, "%s", o->n == 3 ? "Triangle" : "4 sides"); return; }
    char a[36] = "", b[36] = "";
    if(pt_kind(o->k)) label_text(o, a);
    else if((o->k == GK_SEG || o->k == GK_LINE || o->k == GK_RAY || o->k == GK_VEC) && o->a >= 0 && o->b >= 0) { label_text(&G->o[o->a], a); label_text(&G->o[o->b], b); }
    if(strlen(a) + strlen(b) > 8) a[0] = b[0] = 0;
    snprintf(t, size, "%s%s%s%s", n[o->k] ? n[o->k] : "", a[0] || b[0] ? " " : "", a, b);
}
/* t made to fit w pixels in font f: ".." where it was cut */
static void b_fit(char *t, osfont_t f, int w)
{
    if(os_text_width(f, t) <= w) return;
    w -= os_text_width(f, "..");
    while(t[0] && os_text_width(f, t) > w) {
        int i = 0, l = 0;
        while(t[i]) { l = i; int c = 1; math_cell((unsigned char const *)t + i, &c); i += c; }
        t[l] = 0;
    }
    strcat(t, "..");
}
/* the value as the cards show it: so many places, the unit after it */
static bool b_value(int *s, int ns, int m, char *t, int places)
{
    int keep = m_fmt;
    bool words = m == M_EQN || m == M_LABEL || m == M_TEXT || m == M_EXPR;
    if(!words) m_fmt = places + 2;
    bool ok = m_text(s, ns, m, t);
    m_fmt = keep;
    if(!strcmp(t, "0")) ok = m_text(s, ns, m, t);       /* (a tiny one is not 0) */
    if(!ok) { t[0] = 0; return false; }
    neg_sign(t, m);
    if(t[0]) strcat(t, m_unit(m));
    return true;
}
static void b_info(void)
{
    int s[MSEL], ns, k[8], nk, ki, m = m_now(s, &ns, k, &nk, &ki), all[MSEL], n = sel_list(all, MSEL);
    if(!n || tool || grasp) return;
    if(m == M_LABEL) m = k[0];
    char name[64], t[96] = "", ex[24];
    b_name(ns ? s : all, ns ? ns : n, name, sizeof name);
    bool val = m && m != M_LABEL && b_value(s, ns, m, t, 4) && t[0];
    osfont_t f = OSF_MENU;
    if(os_text_width(f, t) > 150 && !strchr(t, '\xE5')) f = OSF_NARROW;
    b_fit(t, f, 170);
    int w = os_text_width(OSF_MENU, name), v = os_text_width(f, t), x1 = at_right(378), y = 28;
    bool exact = val && m_exact(s, ns, m, ex);
    if(exact) v += 10 + os_text_width(OSF_MENU, ex);
    if(v > w) w = v;
    if(w < 70) w = 70;
    int x0 = x1 - w - 20;
    if(mx > x0 - 14 && my < y + 60) { x0 = 5; x1 = x0 + w + 20; }       /* (not over the pointer) */
    card_box(x0, y, x1, y + (val ? 54 : 25), 6, 1, CARD_EDGE, OS_WHITE);
    bar(x0 + 4, y + 6, x0 + 6, y + (val ? 48 : 19), BLUE);
    card_say(x0 + 13, y + 4, OSF_MENU, OS_BLACK, 0, name);
    if(!val) return;
    card_say(x0 + 13, y + 22, OSF_SMALL, OS_BLACK, 0, b_kind_name(m, ns));
    int xe = x0 + 13 + card_say(x0 + 13, y + 34, f, BLUE, 0, t);
    if(exact) card_say(xe + 10, y + 34, OSF_MENU, OS_BLACK, 0, ex);
}

//--- VARIABLE: the measurements ---------------------------------------------------------------------

static void b_lock(int x, int y, bool shut)
{
    bar(x, y + 6, x + 10, y + 13, OS_BLACK);
    bar(x + 2, y + 1, x + 3, y + 6, OS_BLACK);
    bar(x + 7, y + 1, x + 8, y + (shut ? 6 : 3), OS_BLACK);
    bar(x + 3, y, x + 7, y + 1, OS_BLACK);
}
/* a dialog's number in a strip under the drawing (cards.c). label: Casio's, "[3~12]:", "List[1~26]:", "x Minimum:" */
static void b_entry(char const *title, char const *label, expr_t const *e, cursor_t const *c)
{
    static char const *const h[] = { "EXE", "Done", "BACK", "Leave it", "AC", "Clear", NULL };
    char name[40], what[48];
    int lo, hi, tall = card_tall(e);
    snprintf(name, sizeof name, "%s", title);
    char *inf = strchr(name, 1);
    if(inf) { *inf = 0; if((inf = strchr(name, '('))) *inf = 0; }
    char const *b = strchr(label, '[');
    if(b && sscanf(b, "[%d~%d]", &lo, &hi) == 2) snprintf(what, sizeof what, inf ? "%d to %d (0: till AC)" : "%d to %d", lo, hi);
    else { snprintf(what, sizeof what, "%s", label); int n = (int)strlen(what); if(n && what[n - 1] == ':') what[n - 1] = 0; }
    int ask_ = b_ask;                                   /* (the first cards stay away) */
    b_ask = -1;
    behind();
    b_ask = ask_;
    card_field(at_mid_x(16), card_strip(name, what, tall), CARD_STRIP_W, tall, e, c);
    card_hints(h);
}
/* what is typed over a measurement: the whole strip */
static void b_measure_type(int m, int ns)
{
    int y = card_strip(b_kind_name(m, ns), NULL, 24), x = at_mid_x(16), from = 0;
    char t[96], pre[32];
    osfont_t f = m == M_EXPR ? OSF_MENU : OSF_MATH;
    memcpy(pre, mtx, mcur); pre[mcur] = 0;              /* what fits, the cursor in it */
    while(os_text_width(f, box_text(pre + from, t, sizeof t)) > CARD_STRIP_W - 6) from += tok_len(pre + from);
    int at = x + os_text_width(f, t) + 1;
    box_text(mtx + from, t, sizeof t);
    b_fit(t, f, CARD_STRIP_W - 2);
    card_say(x, y + (f == OSF_MENU ? 3 : 0), f, OS_BLACK, 0, t);
    char next[4] = "";
    memcpy(next, mtx + mcur, mtx[mcur] ? tok_len(mtx + mcur) : 0);
    int wide = *next ? os_text_width(f, box_text(next, t, sizeof t)) : 0;
    if(!in_popup) card_cursor(at, y + 1, wide ? wide : 18);
}
static void b_measure(void)
{
    int s[MSEL], ns, k[8], nk, ki, m = m_now(s, &ns, k, &nk, &ki);
    int x0 = at_mid_x(4), y0 = at_bottom(136);
    char t[96], ex[24];
    if(!medit) card_box(x0, y0, x0 + 375, y0 + 55, 7, 1, CARD_EDGE, OS_WHITE);
    if(!nk) { card_say(x0 + 12, y0 + 19, OSF_MENU, OS_BLACK, 0, "Nothing to measure here"); return; }
    if(medit) { b_measure_type(m, ns); return; }
    /* the lit one is wider, and so is an equation */
    int sum = 0, wt[8];
    for(int i = 0; i < nk; i++) sum += wt[i] = i == ki ? 11 : k[i] == M_EQN || k[i] == M_XY || k[i] == M_VEC ? 6 : k[i] == M_LABEL ? 3 : 4;
    int room = 375 - 10 - 5 * (nk - 1), x = x0 + 5;
    for(int i = 0; i < nk; i++) {
        int w = i == nk - 1 ? x0 + 370 - x : room * wt[i] / sum, y = y0 + 5;
        bool on = i == ki;
        card_frame(x, y, x + w, y + 45, on, 23, FR_H - 1);
        snprintf(t, sizeof t, "%s", b_kind_name(k[i], ns));
        int we = on && m_exact(s, ns, m, ex) ? os_text_width(OSF_MENU, ex) + 8 : 0;      /* its exact form on the right */
        b_fit(t, OSF_SMALL, w - 10 - we);
        card_say(x + 7, y + 6, OSF_SMALL, OS_BLACK, 0, t);
        {
            bool lk = on && m_can(s, ns, m);
            int r = w - 12 - (lk ? 16 : 0);
            b_value(s, ns, k[i], t, 4);
            if(os_text_width(OSF_NARROW, t) > r) b_value(s, ns, k[i], t, 2);
            osfont_t f = os_text_width(OSF_MENU, t) > r && !strchr(t, '\xE5') ? OSF_NARROW : OSF_MENU;     /* (the narrow font has no small 2) */
            b_fit(t, f, r);
            for(int b = 0; b <= on; b++) card_say(x + 7 + b, y + 22, f, OS_BLACK, 0, t);
            if(lk) b_lock(x + w - 17, y + 23, m_shut(s, ns, m));
            if(we) card_say(x + w - 6, y + 3, OSF_MENU, OS_BLACK, 2, ex);
        }
        x += w + 5;
    }
}
static void b_shut(void) { mbox = mraise = medit = mdeg = false; mfocus = 0; qlev = 2; }
/* VARIABLE on the drawing: what is selected, else what is under the pointer */
static void b_open(void)
{
    int s[1];
    if(!sel_list(s, 1)) {
        if(hv < 0) { say("Point at something first"); return; }
        select_one(hv, true);
    }
    mbox = mraise = true;
    mfocus = 2;
}
/* a key while the measurements are up: true, it is done here; else mbox_key types with it */
static bool b_measure_key(int k)
{
    int s[MSEL], ns, kk[8], nk, ki, m = m_now(s, &ns, kk, &nk, &ki);
    mfocus = 2;
    if(medit) {
        if(k == K_UP) return true;              /* (Casio's shuts the entry) */
        return false;
    }
    if(!nk || k == K_BACK || k == K_VARIABLE || k == K_AC) { b_shut(); return k != K_HOME && k != K_TOOLS; }
    if(k == K_LEFT || k == K_RIGHT) { mkind = (ki + (k == K_LEFT ? nk - 1 : 1)) % nk; return true; }
    if(k == K_UP || k == K_DOWN) return true;
    if((k == K_OK || k == K_EXE) && m != M_LABEL && m != M_TEXT && m != M_EXPR) {
        if(!m_can(s, ns, m)) return true;
        remember();
        if(m_locked(s, ns, m)) lock_put_off(s, ns, m);
        else lock_shut_at(s, ns, m);
        return true;
    }
    if(k == K_TOOLS) {
        /* what Casio's box has in its right-hand menu */
        static char const *const it[2] = { "Put it on the drawing", "Add Table" };
        int r = popup_menu("Measurement", it, G->A.na ? 2 : 1, behind);
        if(r < 0) { if(popup_exit_key == K_HOME) go_home = true; return true; }
        mmenu_pick(s, ns, m, r ? 0 : G->A.na ? 1 : 0);
        if(!r) b_shut();
        return true;
    }
    return false;
}

//--- TOOLS ------------------------------------------------------------------------------------------

/* each card: its name, its picture (-1 none), what it is in TOOLS' own lists (row * 16 + item) or one of ours */
typedef struct { char const *name; int8_t icon; uint8_t does; } bcard_t;
static bcard_t const b_draw[] = { { "Point", 0, 0x00 }, { "Segment", 1, 0x01 }, { "Line", 2, 0x02 }, { "Ray", 3, 0x03 }, { "Vector", 4, 0x04 },
    { "Circle", 5, 0x05 }, { "Arc", 6, 0x06 }, { "Semicircle", 7, 0x07 }, { "Triangle", 8, 0x10 }, { "Isosceles", 9, 0x11 },
    { "Rectangle", 10, 0x12 }, { "Square", 11, 0x13 }, { "Polygon", 12, 0x14 }, { "n-gon", 13, 0x15 }, { "f(x)", 14, 0x16 } };
static bcard_t const b_build[] = { { "Bisector", 21, 0x70 }, { "Right angle", 22, 0x71 }, { "Midpoint", 23, 0x72 }, { "Crossing", 24, 0x73 },
    { "Half angle", 25, 0x74 }, { "Parallel", 26, 0x75 }, { "Tangent", 27, 0x76 }, { "Show angle", 28, 0x77 } };
static bcard_t const b_move[] = { { "Drag", 35, BX_MOVE }, { "Reflect", 29, 0x80 }, { "Slide by", 30, 0x81 }, { "Slide along", 31, 0x82 }, { "Turn", 32, 0x83 },
    { "Resize", 33, 0x84 }, { "Half turn", 34, 0x85 }, { "Animate", -1, 0x9f } };
static bcard_t const b_view[] = { { "See it all", 20, 0x56 }, { "Zoom in", 18, 0x54 }, { "Zoom out", 19, 0x55 }, { "Zoom box", 15, 0x51 }, { "Pan", 16, 0x52 },
    { "Scroll", 17, 0x53 }, { "Window", -1, 0x50 }, { "Grid", -1, BX_GRID }, { "Hide", -1, 0x25 }, { "Show all", -1, 0x24 },
    { "To front", -1, 0x30 }, { "To back", -1, 0x31 }, { "Pick texts", -1, 0x32 }, { "Add text", -1, 0x20 }, { "Expression", -1, 0x21 } };
static bcard_t const b_file[] = { { "New", -1, 0x40 }, { "Open", -1, 0x41 }, { "Save as", -1, 0x42 }, { "Delete file", -1, 0x43 }, { "Undo", -1, 0x60 },
    { "Select all", -1, 0x61 }, { "Select none", -1, 0x62 }, { "Whole shape", -1, 0x63 }, { "Delete", -1, 0x64 }, { "Clear all", -1, 0x65 },
    { "Unlock", -1, 0x23 }, { "Digits", -1, 0x22 }, { "Area", -1, 0x26 }, { "Keys", -1, 0xaf }, { "Settings", -1, BX_SETTINGS } };
#define B_TAB(x) { x, sizeof x / sizeof x[0] }
static struct { bcard_t const *c; int n; } const b_tabs[5] = { B_TAB(b_draw), B_TAB(b_build), B_TAB(b_move), B_TAB(b_view), B_TAB(b_file) };
static int b_tab;
static uint8_t b_at[5];                 /* each tab's lit card */

static void b_card(int i, bool on)
{
    bcard_t const *c = &b_tabs[b_tab].c[i];
    int x = at_mid_x(10 + i % 5 * 73), y = at_mid_y(53 + i / 5 * 45);
    card_frame(x, y, x + 69, y + 42, on, 0, FR_H - 1);
    if(c->icon >= 0) b_icon(c->icon, x + 26, y + 5, true, on);
    card_number(x + 4, y + 4, i, OS_BLACK, on ? CARD_FILL : OS_WHITE, 0, FR_H - 1);
    card_say(x + 35, y + (c->icon >= 0 ? 28 : 23), OSF_SMALL, OS_BLACK, 1, lang_fit(c->name, OSF_SMALL, 62));
}
static void b_tools_draw(void)
{
    static char const *const name[5] = { "Draw", "Build", "Move", "View", "File" };
    static char const *const h[] = { "EXE", "Use it", "~", "Next page", "BACK", "Close", NULL };
    int x0 = at_mid_x(4), y0 = at_mid_y(26), x = x0 + 8;
    theme_popup_rect(FR_X + x0, FR_Y + y0, FR_X + x0 + 375, FR_Y + y0 + 164);
    card_box(x0, y0, x0 + 375, y0 + 164, 7, 2, OS_BLACK, OS_WHITE);
    for(int i = 0; i < 5; i++) {
        char const *nm = lang_fit(name[i], OSF_MENU, 40);       /* in a language: the short word, so all five are on the row */
        int w = os_text_width(OSF_MENU, nm) + (lang_cur ? 14 : 20);
        if(i == b_tab) card_box(x, y0 + 5, x + w, y0 + 23, 4, 1, card_lit(), card_lit());
        card_say(x + w / 2 + 1, y0 + 5, OSF_MENU, i == b_tab ? card_lit_ink() : OS_BLACK, 1, nm);
        x += w + 6;
    }
    for(int i = 0; i < b_tabs[b_tab].n; i++) b_card(i, i == b_at[b_tab]);
    card_hints(h);
}
static int b_tools(void)                /* what was picked (a card's does), or -1 */
{
    bool under = true, all = true;
    key_wait_release();
    while(1) {
        int n = b_tabs[b_tab].n, at = b_at[b_tab];
        if(all) { popup_under(behind, &under); b_tools_draw(); keypad_mod_icon(FR_X + 16, FR_Y); }
        dupdate();
        all = true;
        int k = key_wait(), pick = card_key(k, n), to = at;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        keypad_mod_clear();
        if(k == K_OK || k == K_EXE) pick = at;
        if(pick >= 0) { b_at[b_tab] = pick; key_wait_release(); return b_tabs[b_tab].c[pick].does; }
        if(k == K_HOME) go_home = true;
        if(k == K_HOME || k == K_BACK || k == K_AC || k == K_TOOLS) { key_wait_release(); popup_exit_key = k; return -1; }
        if(k == K_NEXTTAB || k == K_PGDOWN) { b_tab = (b_tab + 1) % 5; continue; }
        if(k == K_PREVTAB || k == K_PGUP) { b_tab = (b_tab + 4) % 5; continue; }
        if(k == K_LEFT) to = (at + n - 1) % n;
        if(k == K_RIGHT) to = (at + 1) % n;
        if(k == K_UP) { to = at - 5; if(to < 0) for(to = at; to + 5 < n; to += 5) {} }
        if(k == K_DOWN) to = at + 5 < n ? at + 5 : at % 5;
        /* (only the two cards that change: the pictures take time) */
        if(to != at) { b_at[b_tab] = to; b_card(at, false); b_card(to, true); }
        all = false;
    }
}
