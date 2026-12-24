/* CG100+ (V110G3D): 3D Graph's Graph tab: the picture's letters and numbers, turning and zooming it, Trace, Zoom,
   Rotate, Graph Solve (cross sections, the intersection and relationship of lines and planes) and Sketch.

   Measured on OS 02.20 (emulator): an arrow turns the picture 10 degrees; + and - change its scale 1024/n; any key
   but PGUP puts the tab bar away. The numbers stay by the same corners of the box however it is turned. Trace steps
   along the View Window's grids. Only lines and planes have an intersection or a relationship. */
#include "g3d.h"
#include "conic.h"
#include "settings.h"
#include "theme.h"
#include "vars.h"

#define NEXTBACK "\xE6\xE3: Next, \xE6\xE4: Back"
#define MOVE_CS "\xE6\xE3/\xE6\xE4: Move cross section"

extern uint32_t const psa_busy[4][22];
void gt_full_peek(void);

static bool tabs = true;                /* the tab bar is shown */
static bool check;                      /* a new graph: is any of it in the window */
static double mark[6];                  /* Intersection's line in the picture */

/* Sketch: dots and letters on the picture, until it moves */
#define NSK 40
typedef struct { int16_t x, y; char t[44]; } sk_t;
static sk_t *sk;
static int nsk;

static uint16_t *kept;                  /* the picture as it was last drawn */
static bool kept_ok;
static int kept_theme = -1;
#define PAGE (sizeof(uint16_t) * DWIDTH * DHEIGHT)
static void stale(void) { kept_ok = false; }

static double turn180(double a) { a = fmod(a, 360); return a > 180 ? a - 360 : a <= -180 ? a + 360 : a; }
static double turn360(double a) { a = fmod(a, 360); return a < 0 ? a + 360 : a; }

void g3_new_graph(void)
{
    g3_zoom = 18;
    g3_cross = -1;
    g3_mark_line = NULL;
    nsk = 0;
    tabs = check = true;
    stale();
}

//--- the letters and numbers ---------------------------------------------------------------

static void halo(int x, int y, osfont_t f, char const *t, bool on)
{
    if(on) for(int dy = -1; dy <= 1; dy++) for(int dx = -1; dx <= 1; dx++) if(dx || dy) os_text(FR_X + x + dx, FR_Y + y + dy, f, g3_page, t);
    os_text(FR_X + x, FR_Y + y, f, g3_ink, t);
}
static int8_t const off[3][2] = { { -6, 2 }, { -6, 5 }, { -13, -6 } };       /* with 3D Axes off: beside the edges' middles */
static char const *const letter[3] = { "\x90", "\xE6\xF0", "\xE6\xF2" };

/* a place in the box, -1..1 on each axis, on the frame (measured: the whole part of its place) */
static double v_hair = 4e-3;
static void spot(double x, double y, double z, double s, int ox, int oy, int *px, int *py)
{
    double u = s * (y * g3_ct - x * g3_st), v = s * ((x * g3_ct + y * g3_st) * g3_cp - z * g3_sp);
    *px = ox + (int)floor(u + 4e-3); *py = oy + (int)floor(v + v_hair);
}
static double lo_(int a) { return g3_vw[a == 2 ? VZ0 : a * 3]; }
static double hi_(int a) { return g3_vw[a == 2 ? VZ1 : a * 3 + 1]; }

static void labels(void)
{
    double s = 1024.0 / g3_zoom;
    int cx = at_mid_x(192), cy = at_mid_y(121), x, y;
    if(g3_label && (g3_box || g3_axes)) {
        char t[24];
        #define NUM(v) vars_element_text(v, t, sizeof t)
        #define W_ os_text_width(OSF_SMALL, t)
        if(g3_box) {
        spot(1, -1, 1, s, cx, cy, &x, &y); NUM(hi_(2)); halo(x - 2 - W_, y - 12, OSF_SMALL, t, true);
        spot(1, -1, -1, s, cx, cy, &x, &y); NUM(lo_(2)); halo(x - 2 - W_, y - 12, OSF_SMALL, t, true);
        NUM(lo_(1)); halo(x - 2 - W_, y + 2, OSF_SMALL, t, true);
        spot(1, 1, -1, s, cx, cy, &x, &y); NUM(hi_(1)); halo(x - 2 - W_, y + 2, OSF_SMALL, t, true);
        NUM(hi_(0)); halo(x + 2, y + 2, OSF_SMALL, t, true);
        spot(-1, 1, -1, s, cx, cy, &x, &y); NUM(lo_(0)); halo(x + 2, y + 2, OSF_SMALL, t, true);
        }
        double z[3];
        bool in[3];
        for(int a = 0; a < 3; a++) { z[a] = (-lo_(a) - hi_(a)) / (hi_(a) - lo_(a)); in[a] = z[a] >= -1 && z[a] <= 1; }
        for(int a = 0; a < 3; a++) {
            double p[3] = { z[0], z[1], z[2] };
            if(g3_axes) { p[a] = 1; if(!in[(a + 1) % 3] || !in[(a + 2) % 3]) continue; }
            else { static int8_t const mid[3][3] = { { 0, 1, -1 }, { 1, 0, -1 }, { 1, -1, 0 } }; for(int k = 0; k < 3; k++) p[k] = mid[a][k]; }
            v_hair = g3_axes ? -1e-6 : 4e-3;
            spot(p[0], p[1], p[2], s, cx, cy, &x, &y);
            v_hair = 4e-3;
            if(!g3_axes) {              /* the middle of the edge's two corners as they are drawn */
                int x1, y1, x2, y2;
                p[a] = -1; spot(p[0], p[1], p[2], s, cx, cy, &x1, &y1);
                p[a] = 1; spot(p[0], p[1], p[2], s, cx, cy, &x2, &y2);
                x = (x1 + x2) >> 1; y = (y1 + y2) >> 1;
            }
            if(!g3_axes) { x += off[a][0]; y += off[a][1]; }
            halo(x + 1, y - 3, OSF_MENU, letter[a], true);
        }
    }
    if(g3_axes) {               /* the small axes at the top right */
        int ox = at_right(339), oy = 59;
        for(int a = 0; a < 3; a++) {
            { double u = a ? a == 1 ? g3_ct : 0 : -g3_st, v = a == 2 ? g3_sp : -(a ? g3_st : g3_ct) * g3_cp;
              x = ox + (int)floor(23.5 * u + 1e-6); y = oy - (int)floor(23.5 * v + 1e-6); }     /* (measured) */
            int dx = x - ox, dy = y - oy, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
            for(int i = 0; i <= n; i++) {
                int px = n ? (2 * i * abs(dx) + n - 1) / (2 * n) : 0, py = n ? (2 * i * abs(dy) + n - 1) / (2 * n) : 0;
                dpixel(FR_X + (dx < 0 ? ox - px : ox + px), FR_Y + (dy < 0 ? oy - py : oy + py), g3_ink);
            }
            halo(x + 1, y - 3, OSF_MENU, letter[a], true);
        }
    }
}

//--- the screen ------------------------------------------------------------------------------

/* menu font with its shadow, in the picture's own colours */
static void readout(int x, int y, uint16_t c, char const *t)
{
    os_text(FR_X + x + 1, FR_Y + y + 1, OSF_MENU, g3_page, t);
    os_text(FR_X + x, FR_Y + y, OSF_MENU, c, t);
}

static bool raw = true;                 /* false: behind a popup */
static void picture(void)
{
    if(!kept) { kept = malloc(PAGE); kept_ok = false; }
    if(kept_theme != theme_cur) { kept_theme = theme_cur; kept_ok = false; }
    g3_page = theme_cur ? theme_map(OS_WHITE, 0) : OS_WHITE;
    g3_ink = theme_cur ? theme_map(OS_BLACK, 0) : OS_BLACK;
    os_clear();
    if(!kept_ok || !kept || !raw) {
        g3_axes = set_v[SI_3DAXES]; g3_box = set_v[SI_BOX]; g3_label = set_v[SI_3DLABEL];
        drect(FR_X, FR_Y + 23, FR_X + FR_W - 1, FR_Y + FR_H - 1, g3_page);
        g3_frame_only = !raw;
        g3_render();
        g3_frame_only = false;
        labels();
        uint16_t c = popup_colours[set_v[SI_PLOTCOL] % POPUP_COLOURS];
        for(int i = 0; i < nsk; i++) {
            if(sk[i].t[0]) os_text(FR_X + sk[i].x, FR_Y + sk[i].y, OSF_MENU, c, sk[i].t);
            else gt_dot3(sk[i].x, sk[i].y, c);
        }
        if(kept && raw) { memcpy(kept, gint_vram, PAGE); kept_ok = true; }
    }
    else memcpy(gint_vram, kept, PAGE);
    if(!theme_cur) return;
    if(raw) { theme_raw_rect(FR_X, FR_Y + 23, FR_X + FR_W - 1, FR_Y + (tabs ? TABS_ROW - 2 : FR_H - 1)); return; }
    for(int y = 23; y < FR_H; y++) for(int x = 0; x < FR_W; x++) {
        uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x];
        if(*p == g3_page) *p = OS_WHITE;
        else if(*p == g3_ink) *p = OS_BLACK;
    }
}
static void tab_bar(void)
{
    drect(FR_X, FR_Y + TABS_ROW - 1, FR_X + FR_W - 1, FR_Y + TABS_ROW - 1, OS_WHITE);
    g3_tabs(1);
}
/* the marks of the hidden tab bar are in the ink of the picture's page */
static void full_marks(bool all)
{
    if(all) gt_full_marks(); else gt_full_peek();
    if(theme_cur && raw) for(int y = FR_H - 3; y < FR_H; y++) for(int x = at_right(330); x < at_right(376) && x < FR_W; x++) {
        uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x];
        if(*p == OS_BLACK) *p = g3_ink;
    }
}

static void screen(void)
{
    picture();
    g3_status();
    if(tabs) tab_bar();
    else full_marks(true);
}
static void behind(void)
{
    raw = false;
    picture();
    raw = true;
    g3_status();
    if(tabs) tab_bar();
    else full_marks(false);
}
/* a tool's screen: its words in the status bar, no tab bar */
static void (*tool_text)(void);
static char const *tool_status;
static void tool_screen(void)
{
    bool t = tabs;
    tabs = false;
    picture();
    tabs = t;
    if(tool_status) gt_status_prompt(tool_status); else g3_status();
    tool_text();
}
static void behind_tool(void)
{
    uint16_t pg = 0, ik = 0;
    raw = false;
    bool t = tabs;
    tabs = false;
    picture();
    tabs = t;
    raw = true;
    pg = g3_page; ik = g3_ink;
    g3_page = OS_WHITE; g3_ink = OS_BLACK;
    if(tool_status) gt_status_prompt(tool_status); else g3_status();
    tool_text();
    g3_page = pg; g3_ink = ik;
}
static void at_right_end(int y, char const *t) { readout(at_right(379) - os_text_width(OSF_MENU, t), at_bottom(y), g3_ink, t); }

//--- turning it --------------------------------------------------------------------------------------

static void moved(void) { nsk = 0; stale(); }
/* the arrows; false: another key */
static bool turn_key(int k)
{
    if(k == K_LEFT) g3_theta = turn180(g3_theta + 10);
    else if(k == K_RIGHT) g3_theta = turn180(g3_theta - 10);
    else if(k == K_UP) g3_phi = turn360(g3_phi + 10);
    else if(k == K_DOWN) g3_phi = turn360(g3_phi - 10);
    else return false;
    moved();
    return true;
}
static bool zoom_key(int k)
{
    if(k != K_PLUS && k != K_MINUS) return false;
    int n = g3_zoom + (k == K_PLUS ? -1 : 1);
    if(n >= 1 && n <= 31) { g3_zoom = n; moved(); }
    return true;
}
/* 0, 1, 2: from the positive x, y, z direction (measured) */
static void view_from(int a)
{
    g3_theta = a == 1 ? 90 : a ? -90 : 0;
    g3_phi = a == 2 ? 0 : 90;
    moved();
}
static void zoom_original(void)
{
    g3_zoom = 18;
    g3_theta = g3_vw[VTH]; g3_phi = g3_vw[VPH];
    moved();
}
static void home_key(int k) { if(k == K_HOME) g3_go_home = true; }

/* two turns, 10 degrees every 340 ms as Casio's, in steps as small as the drawing keeps up with; AC: Break */
static void spin(int way)
{
    double t0 = g3_theta, p0 = g3_phi;
    uint32_t start = cg_ms();
    int at = 0, n = 0;
    tabs = false;
    nsk = 0;
    while(at < 720) {
        uint32_t due = start + (uint32_t)at * 34;
        int left = (int)(due - cg_ms()), step = 5;
        int k = key_wait_timeout(left > 0 ? left : 1);
        if(k == K_AC) { popup_message("Break", NULL, behind); return; }
        if(k == K_BACK || k == K_HOME) { home_key(k); return; }
        while(step < 20 && (int)(cg_ms() - due) > 34 * step) step += 5;
        at += step;
        if(at > 720) at = 720;
        double a = way & 1 ? -at : at;
        if(way < 2) g3_theta = turn180(t0 + a); else g3_phi = turn360(p0 - a);
        stale();
        picture();
        g3_status();
        for(int r = 0; r < 22; r++) for(int i = 0; i < 30; i++)
            if(psa_busy[n >> 1 & 3][r] >> (31 - i) & 1) dpixel(FR_X + 354 + i, FR_Y + 1 + r, OS_WHITE);
        n++;
        dupdate();
    }
}

//--- Trace -----------------------------------------------------------------------------------------------

static int tr_i, tr_a[G3_N], tr_b[G3_N];
static double tr_u, tr_v, tr_p[3];
static bool tr_ok;

/* a formula's point; the letters it uses are put back */
static bool point_at(int i, double u, double v, double *p)
{
    static uint8_t const used[4] = { 18, 19, 23, 24 };
    for(int k = 0; k < 4; k++) gt_vars_spare[k] = ev_vars[used[k]];
    bool ok = g3_at(i, u, v, p);
    for(int k = 0; k < 4; k++) ev_vars[used[k]] = gt_vars_spare[k];
    return ok;
}
static void trace_grid(void)
{
    g3_grid_at(tr_i, tr_a[tr_i], tr_b[tr_i], &tr_u, &tr_v);
    tr_ok = point_at(tr_i, tr_u, tr_v, tr_p);
}
static void value_line(int y, char const *n, double v, bool ok)
{
    char t[40], e[24] = "ERROR";
    if(ok) vars_element_text(fabs(v) < 1e-13 ? 0 : v, e, sizeof e);
    snprintf(t, sizeof t, "%s=%s", n, e);
    readout(0, at_bottom(y), g3_ink, t);
}
static void names(int i, int *y)
{
    char t[210];
    int in;
    for(int l = 0; l < 3; l++) {
        g3_row_name(i, t, sizeof t, l);
        if(!t[0]) break;
        uint16_t c = g3_fn[i].line ? popup_colours[g3_fn[i].line] : g3_ink;
        if(theme_cur) c = theme_map(g3_fn[i].line ? c : OS_BLACK, 0);     /* (words: readable on the theme's page) */
        in = g3_fn[i].type == G3_PARAM || g3_fn[i].type == G3_XROT || g3_fn[i].type == G3_YROT ? os_text_width(OSF_MENU, "1: ") + 1 : 0;       /* (measured) */
        if(in && !l) { readout(in, *y, c, t + 3); t[2] = 0; readout(0, *y, c, t); }
        else readout(in, *y, c, t);
        *y += 18;
    }
}
/* a graph is traced from its middle, also when the next one is asked for (measured) */
static void trace_start(void)
{
    tr_a[tr_i] = (g3_grid_steps(tr_i, false) + 1) / 2;
    tr_b[tr_i] = (g3_grid_steps(tr_i, true) + 1) / 2;
    trace_grid();
}
static void trace_text(void)
{
    static char const *const nm[5] = { "X", "Y", "Z", "S", "T" };
    int y = 24, px, py, rows = g3_fn[tr_i].type == G3_PARAM ? 5 : 3;
    names(tr_i, &y);
    if(tr_ok && g3_project(tr_p, &px, &py)) gt_pointer(px, py, 0xf81f);
    at_right_end(150, "TRACE");
    for(int k = 0; k < rows; k++) value_line(rows == 5 ? 96 + 18 * k : 132 + 18 * k, nm[k], k < 3 ? tr_p[k] : k == 3 ? tr_u : tr_v, tr_ok || k > 2);
}
static void confirm_art(int i, int y, bool sel) { if(i == 2) conic_pill(at_mid_x(259), at_mid_y(y) + popup_drop - 3, 88, "Confirm", sel); }
/* a value typed: "X:", then the form with both (measured) */
static void trace_value(int first)
{
    static char const *const nm[4] = { "X:", "Y:", "S:", "T:" };
    int o = g3_fn[tr_i].type == G3_PARAM ? 2 : 0, sel = 0;
    double v[2] = { 0, 0 };         /* (measured: not the pointer's) */
    char t[2][24];
    popitem_t it[3];
    bool typed = first >= 0;
    popup_fit = 3;
    popup_drop = 26;
    gt_form_art = confirm_art;
    while(1) {
        for(int k = 0; k < 2; k++) { gt_value_text(v[k], t[k], 24); it[k] = (popitem_t){ nm[o + k], t[k], POP_VALUE }; }
        it[2] = (popitem_t){ "", NULL, POP_PILL };
        if(!typed) sel = gt_form_run("Enter Value", it, 3, sel, behind_tool);
        else popup_typed = first;
        if(sel < 0) { home_key(popup_exit_key); break; }
        if(sel == 2) {
            tr_u = v[0]; tr_v = v[1];
            tr_ok = point_at(tr_i, tr_u, tr_v, tr_p);
            break;
        }
        gt_form = (gt_form_t){ "Enter Value", it, 3, sel, behind_tool };
        bool ok = gt_form_edit(nm[o + sel], &v[sel]);
        if(ok) sel++;
        else if(typed) break;
        typed = false;
    }
    popup_fit = popup_drop = 0;
    gt_form_art = NULL;
}
static bool digit(int k) { return k == K_0 || k == K_1 || k == K_2 || k == K_3 || k == K_4 || k == K_5 || k == K_6 || k == K_7 || k == K_8 || k == K_9 || k == K_DOT; }

static void trace(void)
{
    tool_status = NEXTBACK;
    tool_text = trace_text;
    tabs = false;
    for(int i = G3_N - 1; i >= 0; i--) if(g3_drawn(i)) tr_i = i;
    trace_start();
    while(!g3_go_home) {
        tool_screen();
        dupdate();
        int k = key_wait();
        bool line = g3_fn[tr_i].type == G3_LINE, second = (k == K_UP || k == K_DOWN) && !line;
        if(line && (k == K_LEFT || k == K_RIGHT)) continue;     /* a line's are \xe2\x96\xb2 and \xe2\x96\xbc alone (measured) */
        int n = g3_grid_steps(tr_i, second), *at = second ? &tr_b[tr_i] : &tr_a[tr_i];
        if(k == K_BACK || k == K_AC || k == K_HOME) { home_key(k); break; }
        if(k == K_PGUP || k == K_PGDOWN) { do tr_i = (tr_i + (k == K_PGUP ? 1 : G3_N - 1)) % G3_N; while(!g3_drawn(tr_i)); trace_start(); }
        if((k == K_RIGHT || k == K_UP) && *at < n) { ++*at; trace_grid(); }
        if((k == K_LEFT || k == K_DOWN) && *at > 0) { --*at; trace_grid(); }
        if(digit(k) && (g3_fn[tr_i].type == G3_Z || g3_fn[tr_i].type == G3_PARAM)) trace_value(k);
    }
}

//--- Draw Cross Section -----------------------------------------------------------------------------------------

static void cross_text(void)
{
    char t[32], v[24], w[12];
    vars_element_text(g3_cross_at, v, sizeof v);
    snprintf(t, sizeof t, "%c=%s", "XYZ"[g3_cross], v);
    readout(12, at_bottom(168), g3_ink, t);
    snprintf(w, sizeof w, "CROSS %c", "XYZ"[g3_cross]);
    at_right_end(168, w);
}
/* View From x, y, z and Zoom Original: the tools of a tool (measured) */
static void view_menu(void)
{
    static popitem_t const it[4] = { { "View From pos x Direction", NULL, 0 }, { "View From pos y Direction", NULL, 0 }, { "View From pos z Direction", NULL, 0 }, { "Zoom Original", NULL, 0 } };
    int r = popup_list("Tools", it, 4, 0, behind_tool);
    if(r < 0) home_key(popup_exit_key);
    else if(r < 3) view_from(r);
    else zoom_original();
}
static void cross_section(int a)
{
    g3_cross = a;
    g3_cross_at = (lo_(a) + hi_(a)) / 2;
    g3_mark_line = NULL;
    tool_status = MOVE_CS;
    tool_text = cross_text;
    tabs = false;
    stale();
    while(!g3_go_home) {
        tool_screen();
        dupdate();
        int k = key_wait();
        double step = (hi_(a) - lo_(a)) / 24;
        if(k == K_BACK || k == K_AC || k == K_HOME) { home_key(k); break; }
        if(turn_key(k) || (!digit(k) && zoom_key(k))) continue;
        if(k == K_PGUP || k == K_PGDOWN) {
            double v = gt_clean(g3_cross_at + (k == K_PGUP ? step : -step), hi_(a) - lo_(a));
            if(v >= lo_(a) - step / 100 && v <= hi_(a) + step / 100) { g3_cross_at = v; stale(); }
        }
        if(k == K_TOOLS) view_menu();
        if(digit(k)) {
            char l[20];
            double v = g3_cross_at;
            snprintf(l, sizeof l, "Enter %c-Value:", "XYZ"[a]);
            expr_t *e = m2_new(NULL, 0, false);
            for(int first = k; popup_input(l, e, behind_tool, first); first = -2) {
                char s[128];
                if(m2_empty(e)) continue;
                m2_to_ascii(e, s, sizeof s);
                if(!ev_value(s, &v)) popup_message(ev_message(ev_value_err ? ev_value_err : EV_SYNTAX), NULL, behind_tool);
                else if(v < lo_(a) || v > hi_(a)) popup_message("Out of Domain", NULL, behind_tool);
                else { g3_cross_at = v; stale(); break; }
            }
            m2_free(e);
        }
    }
}

//--- Intersection and Relationship -----------------------------------------------------------------------------------

static bool solid(int i) { return g3_drawn(i) && (g3_fn[i].type == G3_LINE || g3_fn[i].type == G3_PLANE); }
static int pr_a, pr_b, pr_n;            /* the pair looked at, and how many there are */
static bool pr_rel;
enum { R_NONE, R_POINT, R_LINE, R_SAME };
static int res;
static double r_p[3], r_d[3];
static char const *r_word;

static double dot3(double const *a, double const *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void crs(double const *a, double const *b, double *n)
{
    double c[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    memcpy(n, c, sizeof c);
}
static double len(double const *a) { return sqrt(dot3(a, a)); }
/* nothing beside what it was worked out from */
static bool nil(double v, double of) { return fabs(v) <= 1e-9 * of; }

static void two_lines(double const *p, double const *q)
{
    double n[3], w[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] }, m[3];
    double const *u = p + 3, *v = q + 3;
    crs(u, v, n);
    crs(w, v, m);
    double big = len(u) * len(v), far = len(p) + len(q) + 1e-300;
    if(nil(len(n), big)) {
        res = nil(len(m), far * len(v)) ? R_SAME : R_NONE;
        r_word = res ? "COINCIDENT" : "PARALLEL";
        return;
    }
    bool square = nil(dot3(u, v), big);
    if(!nil(dot3(w, n), far * big)) { res = R_NONE; r_word = "SKEW LINES"; return; }
    double t = dot3(m, n) / dot3(n, n);
    for(int k = 0; k < 3; k++) r_p[k] = p[k] + t * u[k];
    res = R_POINT;
    r_word = square ? "ORTHOGONAL" : "INTERSECT";
}
static void line_plane(double const *l, double const *n)
{
    double d = dot3(n, l + 3), e = dot3(n, l) + n[3], big = len(n) * len(l + 3);
    if(nil(d, big)) {
        bool on = nil(e, len(n) * len(l) + fabs(n[3]) + 1e-300);
        res = on ? R_SAME : R_NONE;
        r_word = on ? "ON THE PLANE" : "PARALLEL";
        return;
    }
    double c[3];
    crs(n, l + 3, c);
    for(int k = 0; k < 3; k++) r_p[k] = l[k] - e / d * l[3 + k];
    res = R_POINT;
    r_word = nil(len(c), big) ? "ORTHOGONAL" : "INTERSECT";
}
static void two_planes(double const *a, double const *b)
{
    crs(a, b, r_d);
    double big = len(a) * len(b);
    if(nil(len(r_d), big)) {
        int k = 0;
        for(int j = 1; j < 3; j++) if(fabs(a[j]) > fabs(a[k])) k = j;
        bool same = nil(a[3] * b[k] - b[3] * a[k], fabs(a[3] * b[k]) + fabs(b[3] * a[k]) + 1e-300);
        res = same ? R_SAME : R_NONE;
        r_word = same ? "COINCIDENT" : "PARALLEL";
        return;
    }
    /* (measured: the point with z = 0, or y = 0, or x = 0) */
    int k = 2;
    while(k && nil(r_d[k], len(r_d))) k--;
    int i = (k + 1) % 3, j = (k + 2) % 3;
    double det = a[i] * b[j] - a[j] * b[i];
    r_p[k] = 0;
    r_p[i] = (a[j] * b[3] - b[j] * a[3]) / det;
    r_p[j] = (b[i] * a[3] - a[i] * b[3]) / det;
    res = R_LINE;
    r_word = nil(dot3(a, b), big) ? "ORTHOGONAL" : "INTERSECT";
}

/* the part of a line in the box, for the picture */
static bool in_box(double const *p, double const *d, double *o)
{
    double t0 = -1e300, t1 = 1e300;
    for(int k = 0; k < 3; k++) {
        if(nil(d[k], len(d))) { if(p[k] < lo_(k) || p[k] > hi_(k)) return false; continue; }
        double a = (lo_(k) - p[k]) / d[k], b = (hi_(k) - p[k]) / d[k];
        t0 = fmax(t0, fmin(a, b)); t1 = fmin(t1, fmax(a, b));
    }
    if(!(t0 < t1)) return false;
    for(int k = 0; k < 3; k++) { o[k] = p[k] + t0 * d[k]; o[3 + k] = p[k] + t1 * d[k]; }
    return true;
}

static void solve_pair(void)
{
    double p[6], q[6];
    g3_shape(&g3_fn[pr_a], p); g3_shape(&g3_fn[pr_b], q);
    bool la = g3_fn[pr_a].type == G3_LINE, lb = g3_fn[pr_b].type == G3_LINE;
    if(la && lb) two_lines(p, q);
    else if(la) line_plane(p, q);
    else if(lb) line_plane(q, p);
    else two_planes(p, q);
    for(int k = 0; k < 3; k++) if(fabs(r_p[k]) < 1e-12) r_p[k] = 0;
    double const *was = g3_mark_line;
    g3_mark_line = !pr_rel && res == R_LINE && in_box(r_p, r_d, mark) ? mark : NULL;
    if(was || g3_mark_line) stale();
}
/* the next pair of lines and planes (d 1) or the one before */
static void next_pair(int d)
{
    static uint8_t const pr[3][2] = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
    int at = pr_a + pr_b - 1;
    do at = (at + 3 + d) % 3; while(!solid(pr[at][0]) || !solid(pr[at][1]));
    pr_a = pr[at][0]; pr_b = pr[at][1];
    solve_pair();
}

/* CG100+: a coordinate that is a fraction and no short decimal as one: 1/3, -22/7 (Casio: 0.3333) */
static bool fraction_text(double v, char *t, int size)
{
    double w = fabs(v);
    if(!os_extras || w > 9999 || fabs(w * 1e4 - rint(w * 1e4)) < 1e-7) return false;
    for(int q = 3; q < 1000; q++) {
        double p = rint(w * q);
        if(fabs(w * q - p) > 1e-9 * q) continue;
        snprintf(t, size, "%s%d/%d", v < 0 ? "\x87" : "", (int)p, q);
        return true;
    }
    return false;
}
/* "X=-1+1T" (measured: 1T, not T; a coordinate that does not change without it) */
static void line_text(int k, char *t, int size)
{
    char p[24], d[24];
    if(!fraction_text(r_p[k], p, sizeof p)) vars_element_text(r_p[k], p, sizeof p);
    double v = fabs(r_d[k]) < 1e-12 * len(r_d) ? 0 : r_d[k];
    vars_element_text(v, d, sizeof d);
    if(v == 0) snprintf(t, size, "%c=%s", "XYZ"[k], p);
    else if(r_p[k] == 0) snprintf(t, size, "%c=%sT", "XYZ"[k], d);
    else snprintf(t, size, "%c=%s%s%sT", "XYZ"[k], p, v > 0 ? "+" : "", d);
}
static void pair_text(void)
{
    int y = 24, px, py;
    names(pr_a, &y);
    names(pr_b, &y);
    if(pr_rel) { readout(0, at_bottom(150), g3_ink, r_word); at_right_end(150, "RELATION"); return; }
    at_right_end(150, "INTERSECT");
    if(res == R_NONE || res == R_SAME) { readout(0, at_bottom(150), g3_ink, res ? "COINCIDENT" : "NOT FOUND"); return; }
    if(res == R_POINT && g3_project(r_p, &px, &py)) gt_pointer(px, py, 0xf81f);
    for(int k = 0; k < 3; k++) {
        char t[64];
        if(res == R_LINE) { line_text(k, t, sizeof t); readout(0, at_bottom(132 + 18 * k), g3_ink, t); }
        else if(fraction_text(r_p[k], t + 2, sizeof t - 2)) { t[0] = "XYZ"[k]; t[1] = '='; readout(0, at_bottom(132 + 18 * k), g3_ink, t); }
        else value_line(132 + 18 * k, k == 0 ? "X" : k == 1 ? "Y" : "Z", r_p[k], true);
    }
}
static void need_two(char const *what)
{
    bool first = true;
    key_wait_release();
    while(1) {
        popup_under(behind, &first);
        popup_frame(62, 104);
        os_text(OS_X + 43, OS_Y + 76, OSF_MENU, OS_BLACK, what);
        os_text(OS_X + 43, OS_Y + 94, OSF_MENU, OS_BLACK, "two or more objects.");
        popup_row(138, true, false, false);
        popup_badge(40, 136, 0, true);
        os_text(OS_X + 67 + popup_num_dx(), OS_Y + 138, OSF_MENU, OS_WHITE, "OK");
        dupdate();
        int k = key_wait();
        home_key(k);
        if(k == K_OK || k == K_EXE || k == K_1 || k == K_BACK || k == K_AC || k == K_HOME) return;
    }
}
static void pairs(bool rel)
{
    int n = 0;
    for(int i = 0; i < G3_N; i++) n += solid(i);
    if(n < 2) {
        need_two(rel ? "Relationship requires" : "Intersection requires");
        return;
    }
    pr_rel = rel;
    pr_n = n;
    pr_a = 1; pr_b = 2;                 /* (the pair before the first) */
    tool_status = n > 2 ? NEXTBACK : NULL;
    tool_text = pair_text;
    tabs = false;
    next_pair(1);
    while(!g3_go_home) {
        tool_screen();
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) { home_key(k); break; }
        if(turn_key(k) || zoom_key(k)) continue;
        if((k == K_PGUP || k == K_PGDOWN) && n > 2) next_pair(k == K_PGUP ? 1 : -1);
    }
}

//--- Sketch ------------------------------------------------------------------------------------------------------------

static int pt_x, pt_y;
static char const *pt_word;
static void sketch_text(void)
{
    at_right_end(150, pt_word);
    gt_pointer(pt_x, pt_y, popup_colours[set_v[SI_PLOTCOL] % POPUP_COLOURS]);
}
static bool step_pointer(int k)
{
    int dx = k == K_RIGHT ? 3 : k == K_LEFT ? -3 : 0, dy = k == K_DOWN ? 3 : k == K_UP ? -3 : 0;
    if(!dx && !dy) return false;
    if(pt_x + dx >= PX0 && pt_x + dx <= PX1) pt_x += dx;
    if(pt_y + dy >= PY0 && pt_y + dy <= PY1) pt_y += dy;
    return true;
}
static bool add_sketch(int x, int y)
{
    if(!sk && !(sk = malloc(NSK * sizeof *sk))) return false;
    if(nsk == NSK) return false;
    sk[nsk++] = (sk_t){ x, y, "" };
    stale();
    return true;
}
static void sketch(bool text)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    int live = -1;
    pt_x = at_mid_x(192); pt_y = at_mid_y(120);
    pt_word = text ? "Text" : "Plot";
    tool_status = text ? NULL : "Select Plot point";
    tool_text = sketch_text;
    tabs = false;
    while(!g3_go_home) {
        tool_screen();
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) { home_key(k); break; }
        if(step_pointer(k)) { live = -1; continue; }
        if(k == K_OK || k == K_EXE) {
            if(!text) add_sketch(pt_x, pt_y);
            live = -1;
            continue;
        }
        if(!text) continue;
        if(live < 0) { m2_clear(e); c = (cursor_t){ e, 0 }; }
        if(!keypad_type(&c, k) || m2_empty(e)) continue;
        if(live < 0) { if(!add_sketch(pt_x + 1, pt_y)) continue; live = nsk - 1; }
        m2_to_linear(e, sk[live].t, sizeof sk[live].t);
        pt_x = sk[live].x - 1 + os_text_width(OSF_MENU, sk[live].t);
        if(pt_x > PX1) pt_x = PX1;
        stale();
    }
    m2_free(e);
}

//--- Tools ----------------------------------------------------------------------------------------------------------------

/* a View Window or an angle was changed: the picture again */
static void after_window(void)
{
    if(g3_go_home) return;
    if(!g3_is_live()) { if(!g3_make(behind)) return; g3_cross = -1; g3_mark_line = NULL; }
    else { g3_theta = g3_vw[VTH]; g3_phi = g3_vw[VPH]; }
    moved();
}

static void tools(void)
{
    static popitem_t const it[6] = { { "View Window", NULL, 0 }, { "Graph Solve", NULL, POP_CHEVRON }, { "Trace", NULL, 0 },
        { "Zoom", NULL, POP_CHEVRON }, { "Rotate", NULL, POP_CHEVRON }, { "Sketch", NULL, POP_CHEVRON } };
    static popitem_t const gs[3] = { { "Draw Cross Section", NULL, POP_CHEVRON }, { "Intersection", NULL, 0 }, { "Relationship", NULL, 0 } };
    static popitem_t const cs[3] = { { "Cross X", NULL, 0 }, { "Cross Y", NULL, 0 }, { "Cross Z", NULL, 0 } };
    static popitem_t const zm[6] = { { "Zoom In", NULL, 0 }, { "Zoom Out", NULL, 0 }, { "View From pos x Direction", NULL, 0 },
        { "View From pos y Direction", NULL, 0 }, { "View From pos z Direction", NULL, 0 }, { "Zoom Original", NULL, 0 } };
    static popitem_t const rt[4] = { { "Left\xE6\x91Right", NULL, 0 }, { "Right\xE6\x91Left", NULL, 0 }, { "Top\xE6\x91""Bottom", NULL, 0 }, { "Bottom\xE6\x91Top", NULL, 0 } };
    static popitem_t const sm[3] = { { "Clear Screen", NULL, 0 }, { "Plot", NULL, 0 }, { "Text", NULL, 0 } };
    int t = 0;
    while((t = popup_list("Tools", it, 6, t, behind)) >= 0) {
        if(t == 0) { tabs = false; g3_view_window(behind, false, true); after_window(); return; }
        if(t == 1) {
            int s = 0;
            while((s = popup_list("Tools > Graph Solve", gs, 3, s, behind)) >= 0) {
                if(s) { pairs(s == 2); return; }
                gt_dots_title(94);
                int c = popup_list("\xe6\x9e > Draw Cross Section", cs, 3, 0, behind);
                gt_dots_title(0);
                if(c >= 0) { cross_section(c); return; }
                if(popup_exit_key != K_BACK) break;
            }
        }
        if(t == 2) { trace(); return; }
        if(t == 3) {
            int s = popup_list("Tools > Zoom", zm, 6, 0, behind);
            if(s >= 0) {
                tabs = false;
                if(s < 2) zoom_key(s ? K_MINUS : K_PLUS);
                else if(s < 5) view_from(s - 2);
                else zoom_original();
                return;
            }
        }
        if(t == 4) {
            int s = popup_list("Tools > Rotate", rt, 4, 0, behind);
            if(s >= 0) { spin(s); return; }
        }
        if(t == 5) {
            int s = popup_list("Tools > Sketch", sm, 3, 0, behind);
            if(s >= 0) { tabs = false; if(s) sketch(s == 2); else { nsk = 0; stale(); } return; }
        }
        if(popup_exit_key != K_BACK) break;
    }
    home_key(popup_exit_key);
}

/* Show V-Win Settings off and nothing in the box (measured) */
static void range_check(void)
{
    if(set_v[SI_VWIN] || g3_anything()) return;
    static char const *const two[2] = { "View Window", "Cancel" };
    int r = gt_range_warning(two, 2, behind);
    if(r == 0) { g3_view_window(behind, false, true); after_window(); }
    else tabs = false;
}

void g3_graph_tab(void)
{
    if(check) { check = false; range_check(); }
    while(!g3_go_home && g3_is_live()) {
        screen();
        dupdate();
        int k = key_wait();
        if(k == K_SHIFT && os_shift_unused) tabs = false;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        keypad_mod_clear();
        if(k == K_HOME) g3_go_home = true;
        else if(k == K_NEXTTAB || k == K_PREVTAB || k == K_BACK) break;
        else if(k == K_SETTINGS) {
            g3_settings(behind);
            if(!g3_is_live()) break;
        }
        else if(k == K_TOOLS) tools();
        else if(k == K_PGUP) tabs = true;
        else { tabs = false; if(!turn_key(k)) zoom_key(k); }
    }
    if(kept) { free(kept); kept = NULL; }
}
