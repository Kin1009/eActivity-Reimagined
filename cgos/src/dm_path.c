/* CG100+: Discrete, critical path analysis (dm.h; 7367 section DE): activity on node, floats, Gantt diagram, resource histogram, levelling. */
#include "dm.h"

static cs_sheet_t const s_acts = { "Activities", SH_ACTS, SK_ROWS, 26, 4, "LAct|NDuration|WPredecessors|NWorkers", "activity", "activities", NULL };
#define AN 26
typedef struct { char name[6]; num_t d, es, lf; int w; uint32_t pre; } act_t;
typedef struct { int n; act_t a[AN]; int order[AN]; num_t end; bool workers; } proj_t;

static bool read_acts(proj_t *p)
{
    int nr, nc, row[AN];
    cs_size(&s_acts, &nr, &nc);
    for(int r = 0; r < nr; r++) {
        char const *n = cs_cellat(&s_acts, r, 0), *d = cs_cellat(&s_acts, r, 1), *w = cs_cellat(&s_acts, r, 3);
        static char t[24];
        snprintf(t, sizeof t, "Row %d:", r + 1);
        if(!n[0] && !d[0] && !cs_cellat(&s_acts, r, 2)[0]) continue;
        act_t *a = &p->a[p->n];
        if(!n[0]) return cs_err(t, "Activity: its letter");
        for(int i = 0; i < p->n; i++) if(!strcmp(p->a[i].name, n)) return cs_err("Two activities are called", n);
        snprintf(a->name, 6, "%s", n);
        if(!dm_num(d, &a->d) || a->d < 0) return cs_err(t, "Duration: a number");
        num_t v = 1000;
        if(w[0]) { if(!dm_num(w, &v) || v < 0 || v % 1000 || v > 99000) return cs_err(t, "Workers: a whole number"); p->workers = true; }
        a->w = (int)(v / 1000);
        row[p->n++] = r;
    }
    if(!p->n) return cs_err("No activities typed yet", "OK on their row opens the table");
    for(int i = 0; i < p->n; i++) {
        char const *s = cs_cellat(&s_acts, row[i], 2);
        while(*s) {
            while(*s == ' ' || *s == ',') s++;
            int k = (int)strcspn(s, " ,"), j;
            if(!k) break;
            if(*s == '-') { s += k; continue; }
            for(j = 0; j < p->n; j++) if((int)strlen(p->a[j].name) == k && !strncmp(p->a[j].name, s, k)) break;
            if(j < p->n) p->a[i].pre |= 1u << j;
            else for(int c = 0; c < k; c++) {                    /* "AB": A and B */
                for(j = 0; j < p->n; j++) if(!p->a[j].name[1] && p->a[j].name[0] == s[c]) break;
                if(j == p->n) { static char m[40]; snprintf(m, sizeof m, "%s comes after %.1s:", p->a[i].name, s + c); return cs_err(m, "no such activity"); }
                p->a[i].pre |= 1u << j;
            }
            s += k;
        }
    }
    uint32_t done = 0;
    for(int k = 0; k < p->n; ) {
        int was = k;
        for(int i = 0; i < p->n; i++) if(!(done >> i & 1) && !(p->a[i].pre & ~done)) { done |= 1u << i; p->order[k++] = i; }
        if(k == was) { int i = 0; while(done >> i & 1) i++; return cs_err("They wait for each other in a circle:", p->a[i].name); }
    }
    return true;
}
/* forward and backward pass */
static num_t passes(proj_t *p)
{
    p->end = 0;
    for(int k = 0; k < p->n; k++) {
        act_t *a = &p->a[p->order[k]];
        a->es = 0;
        for(int j = 0; j < p->n; j++) if(a->pre >> j & 1 && p->a[j].es + p->a[j].d > a->es) a->es = p->a[j].es + p->a[j].d;
        if(a->es + a->d > p->end) p->end = a->es + a->d;
    }
    for(int k = p->n - 1; k >= 0; k--) {
        int i = p->order[k];
        p->a[i].lf = p->end;
        for(int j = 0; j < p->n; j++) if(p->a[j].pre >> i & 1 && p->a[j].lf - p->a[j].d < p->a[i].lf) p->a[i].lf = p->a[j].lf - p->a[j].d;
    }
    return p->end;
}
static num_t slack(act_t const *a) { return a->lf - a->d - a->es; }
static bool critical(act_t const *a) { return !slack(a); }
static char const *sep(proj_t const *p) { for(int i = 0; i < p->n; i++) if(p->a[i].name[1]) return "-"; return ""; }

static int npaths;
static void crit_paths(proj_t const *p, int i, int *way, int n)
{
    way[n++] = i;
    act_t const *a = &p->a[i];
    if(a->es + a->d == p->end) {
        char t[120] = "";
        int k = 0;
        if(npaths++ < 6) { for(int j = 0; j < n; j++) CS_APP(t, k, "%s%s", k ? sep(p) : "", p->a[way[j]].name); cs_answer("Critical path: %s", t); }
    }
    for(int j = 0; j < p->n; j++) if(p->a[j].pre >> i & 1 && critical(&p->a[j]) && p->a[j].es == a->es + a->d) crit_paths(p, j, way, n);
}
static void say_acts(proj_t const *p, uint32_t set, char *t, int size)
{
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < p->n; i++) if(set >> i & 1 && k < size) k += snprintf(t + k, size - k, "%s%s", k ? ", " : "", p->a[i].name);
}
static num_t nice(num_t end, int most)          /* a step for the time axis */
{
    static int const s[] = { 1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 5000, 10000 };
    for(int i = 0; i < 15; i++) if(end <= (num_t)s[i] * 1000 * most) return (num_t)s[i] * 1000;
    return end;
}
#define AX 26
#define AW 330
static int tx(proj_t const *p, num_t t, num_t end) { (void)p; return AX + (int)(t * AW / (end ? end : 1)); }
static void axis(proj_t const *p, int y, num_t end)
{
    num_t st = nice(end, 8);
    cs_pline(AX, y, AX + AW + 6, y, PC_BLACK);
    for(num_t t = 0; t <= end; t += st) { int x = tx(p, t, end); char *s = dm_str(t); cs_pline(x, y, x, y + 3, PC_BLACK); cs_ptext(x - 5 * (int)strlen(s), y + 3, PC_BLACK, "%s", s); }
}
static void box(int x0, int y0, int x1, int y1, int fill, char const *s)
{
    cs_prect(x0, y0, x1, y1, PC_BLACK);
    if(x1 - x0 > 1) cs_prect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, fill);
    int w = 10 * (int)strlen(s);
    if(w + 1 < x1 - x0 && y1 - y0 >= 13) cs_ptext((x0 + x1 - w) / 2 + 1, (y0 + y1) / 2 - 8, PC_BLACK, "%s", s);
}
/* the network, activities on nodes, from left to right */
static void draw_net(proj_t const *p)
{
    int lay[AN], many = 0, in[AN] = { 0 }, x[AN], y[AN], most = 0, h;
    for(int k = 0; k < p->n; k++) { int i = p->order[k]; lay[i] = 0; for(int j = 0; j < p->n; j++) if(p->a[i].pre >> j & 1 && lay[j] >= lay[i]) lay[i] = lay[j] + 1; if(lay[i] > many) many = lay[i]; }
    for(int i = 0; i < p->n; i++) y[i] = in[lay[i]]++;
    for(int l = 0; l <= many; l++) if(in[l] > most) most = in[l];
    h = most * 36 + 14;
    if(h > 166) h = 166;
    for(int i = 0; i < p->n; i++) { x[i] = many ? 14 + lay[i] * 338 / many : 180; y[i] = h * (2 * y[i] + 1) / (2 * in[lay[i]]) + (in[lay[i]] == 1 && most > 1 && lay[i] & 1 ? 9 : 0); }
    cs_pic(h + 4);
    for(int i = 0; i < p->n; i++) for(int j = 0; j < p->n; j++) if(p->a[i].pre >> j & 1) {
        bool c = critical(&p->a[i]) && critical(&p->a[j]) && p->a[j].es + p->a[j].d == p->a[i].es;
        cs_pline(x[j], y[j], x[i], y[i], c ? PC_RED : PC_GREY);
        int mx = (x[j] + 3 * x[i]) / 4, my = (y[j] + 3 * y[i]) / 4;            /* which way: a dot near the end */
        cs_prect(mx - 1, my - 1, mx + 1, my + 1, c ? PC_RED : PC_BLACK);
    }
    for(int i = 0; i < p->n; i++) { int w = 5 * (int)strlen(p->a[i].name) + 4; box(x[i] - w, y[i] - 9, x[i] + w, y[i] + 9, critical(&p->a[i]) ? PC_FILL : PC_FILL, p->a[i].name); }
    cs_pic_end();
}
static void gantt(proj_t const *p)
{
    int row[AN], rows = 0;
    num_t upto[AN] = { 0 };
    int crows = 0;
    for(int k = 0; k < p->n; k++) { int i = p->order[k]; if(!critical(&p->a[i])) continue; int r = 0; while(r < crows && upto[r] > p->a[i].es) r++; if(r == crows) crows++; upto[r] = p->a[i].es + p->a[i].d; row[i] = r; }
    rows = crows;
    for(int k = 0; k < p->n; k++) { int i = p->order[k]; if(!critical(&p->a[i])) row[i] = rows++; }
    int rh = rows * 18 > 240 ? 240 / rows : 18;
    cs_pic(rows * rh + 24);
    for(int i = 0; i < p->n; i++) {
        act_t const *a = &p->a[i];
        int y = row[i] * rh, x0 = tx(p, a->es, p->end), x1 = tx(p, a->es + a->d, p->end), x2 = tx(p, a->lf, p->end);
        if(x2 > x1) { cs_pline(x1, y + 3, x2, y + 3, PC_GREY); cs_pline(x1, y + rh - 5, x2, y + rh - 5, PC_GREY); cs_pline(x2, y + 3, x2, y + rh - 5, PC_GREY); }
        box(x0, y + 1, x1, y + rh - 3, PC_FILL, a->name);
        if(10 * (int)strlen(a->name) + 1 >= x1 - x0 && rh >= 16) cs_ptext(x0 - 10 * (int)strlen(a->name) - 1 < 0 ? x2 + 3 : x0 - 10 * (int)strlen(a->name) - 1, y + 1, PC_BLUE, "%s", a->name);
    }
    axis(p, rows * rh, p->end);
    cs_pic_end();
}

static cs_field_t const f_cpa[] = { { "Activities:", CF_SHEET, NULL, "", &s_acts }, { "Change activity:", CF_NODES, NULL, "" }, { "Its new duration=", CF_NUM, NULL, "" }, { "Shorten one by=", CF_NUM, NULL, "" } };
static bool s_cpa(int i) { return i != 2 || cs_txt(1)[0]; }
static bool run_cpa(void)
{
    proj_t *p = cs_mem((int)sizeof *p), *q = cs_mem((int)sizeof *q);
    if(!p || !q || !read_acts(p)) return false;
    int ch = -1;
    num_t nd = 0, cut = 0;
    if(cs_txt(1)[0]) {
        for(int i = 0; i < p->n; i++) if(!strcmp(p->a[i].name, cs_txt(1))) ch = i;
        if(ch < 0) return cs_err("Change: no such activity", cs_txt(1));
        if(!dm_num(cs_txt(2), &nd) || nd < 0) return cs_err("Its new duration: a number", NULL);
    }
    if(cs_txt(3)[0] && (!dm_num(cs_txt(3), &cut) || cut <= 0)) return cs_err("Shorten one by: a number", NULL);
    passes(p);
    char t[200], u[160];
    uint32_t crit = 0;
    for(int i = 0; i < p->n; i++) if(critical(&p->a[i])) crit |= 1u << i;
    cs_answer("Minimum completion time: %s", dm_str(p->end));
    npaths = 0;
    int way[AN];
    for(int i = 0; i < p->n; i++) if(critical(&p->a[i]) && !p->a[i].es && !p->a[i].pre) crit_paths(p, i, way, 0);
    say_acts(p, crit, t, sizeof t);
    cs_answer("Critical activities: %s", t);
    if(ch >= 0) {
        *q = *p;
        q->a[ch].d = nd;
        passes(q);
        num_t more = q->end - p->end;
        if(more) cs_answer("%s = %s: %s, %s %s", p->a[ch].name, dm_str(nd), dm_str(q->end), dm_str(more < 0 ? -more : more), more < 0 ? "shorter" : "longer");
        else cs_answer("%s = %s: still %s", p->a[ch].name, dm_str(nd), dm_str(p->end));
    }
    cs_working();
    cs_note("Earliest start, latest finish");
    cs_tab(5);
    cs_cell("Act"); cs_cell("Earliest"); cs_cell("Dur"); cs_cell("Latest"); cs_cell("Float");
    for(int i = 0; i < p->n; i++) { act_t *a = &p->a[i]; cs_cell("%s", a->name); cs_cell("%s", dm_str(a->es)); cs_cell("%s", dm_str(a->d)); cs_cell("%s", dm_str(a->lf)); if(critical(a)) cs_cell("0 critical"); else cs_cell("%s", dm_str(slack(a))); }
    cs_tab_end();
    cs_say("Float = latest finish - duration - earliest start. Critical: float 0");
    draw_net(p);
    cs_note("Forward: earliest start = largest earliest finish before it");
    for(int k = 0; k < p->n; k++) {
        act_t *a = &p->a[p->order[k]];
        int c = 0, m = 0;
        t[0] = 0;
        for(int j = 0; j < p->n; j++) if(a->pre >> j & 1) { CS_APP(t, m, "%s%s + %s", c ? ", " : "", dm_str(p->a[j].es), dm_str(p->a[j].d)); c++; }
        if(!c) cs_say("%s: 0 (nothing before it)", a->name); else if(c == 1) cs_say("%s: %s = %s", a->name, t, dm_str(a->es)); else cs_say("%s: largest of %s = %s", a->name, t, dm_str(a->es));
    }
    cs_note("Backward: latest finish = smallest latest start after it");
    for(int k = p->n - 1; k >= 0; k--) {
        int i = p->order[k], c = 0, m = 0;
        t[0] = 0;
        for(int j = 0; j < p->n; j++) if(p->a[j].pre >> i & 1) { CS_APP(t, m, "%s%s - %s", c ? ", " : "", dm_str(p->a[j].lf), dm_str(p->a[j].d)); c++; }
        if(!c) cs_say("%s: %s (the end)", p->a[i].name, dm_str(p->end)); else if(c == 1) cs_say("%s: %s = %s", p->a[i].name, t, dm_str(p->a[i].lf)); else cs_say("%s: smallest of %s = %s", p->a[i].name, t, dm_str(p->a[i].lf));
    }
    if(ch >= 0) {
        cs_note("With %s = %s", p->a[ch].name, dm_str(nd));
        cs_tab(4);
        cs_cell("Act"); cs_cell("Earliest"); cs_cell("Latest"); cs_cell("Float");
        for(int i = 0; i < p->n; i++) {
            act_t *a = &p->a[i], *b = &q->a[i];
            cs_cell("%s", a->name);
            if(a->es == b->es) cs_cell("%s", dm_str(b->es)); else cs_cell("%s (%s)", dm_str(b->es), dm_str(a->es));
            if(a->lf == b->lf) cs_cell("%s", dm_str(b->lf)); else cs_cell("%s (%s)", dm_str(b->lf), dm_str(a->lf));
            cs_cell("%s", dm_str(slack(b)));
        }
        cs_tab_end();
        cs_say("(in brackets: what it was)");
        if(nd > p->a[ch].d) cs_say("%s has a float of %s and takes %s longer%s", p->a[ch].name, dm_str(slack(&p->a[ch])), dm_str(nd - p->a[ch].d), q->end == p->end ? ": no delay to the project" : "");
    }
    if(cut) {
        cs_note("One activity shortened by %s", dm_str(cut));
        num_t best = p->end;
        uint32_t who = 0;
        for(int i = 0; i < p->n; i++) if(critical(&p->a[i])) {
            *q = *p;
            q->a[i].d = q->a[i].d > cut ? q->a[i].d - cut : 0;
            passes(q);
            cs_say("%s: %s", p->a[i].name, dm_str(q->end));
            if(q->end < best) { best = q->end; who = 0; }
            if(q->end == best && best < p->end) who |= 1u << i;
        }
        say_acts(p, who, u, sizeof u);
        if(who) cs_say("Choose %s: the project is %s shorter, %s", u, dm_str(p->end - best), dm_str(best)); else cs_say("None makes the project shorter: another critical path stays as long");
        cs_say("(shortening one that is not critical changes nothing)");
    }
    cs_note("Gantt (cascade) diagram: critical on top, floats in grey");
    gantt(p);
    return true;
}

//--- Workers ------------------------------------------------------------------------------------------

/* each activity a block as high as its workers; st: when it starts */
static int histogram(proj_t const *p, num_t const *st, num_t end, int limit, bool draw)
{
    int peak = 0, h[AN], order[AN];
    for(int i = 0; i < p->n; i++) { int s = 0; for(int j = 0; j < p->n; j++) if(st[j] <= st[i] && st[i] < st[j] + p->a[j].d) s += p->a[j].w; if(s > peak) peak = s; order[i] = i; }
    if(!draw) return peak;
    /* critical ones at the bottom, then by start; each at the lowest level free all its time */
    for(int i = 1; i < p->n; i++) for(int j = i; j; j--) {
        act_t const *a = &p->a[order[j - 1]], *b = &p->a[order[j]];
        int ca = critical(a), cb = critical(b);
        if(ca > cb || (ca == cb && st[order[j - 1]] <= st[order[j]])) break;
        int x = order[j]; order[j] = order[j - 1]; order[j - 1] = x;
    }
    int top = peak;
    for(int k = 0; k < p->n; k++) {
        int i = order[k];
        for(h[i] = 0; ; h[i]++) {
            bool ok = true;
            for(int m = 0; m < k && ok; m++) { int j = order[m]; if(st[j] < st[i] + p->a[i].d && st[i] < st[j] + p->a[j].d && h[j] < h[i] + p->a[i].w && h[i] < h[j] + p->a[j].w) ok = false; }
            if(ok) break;
        }
        if(h[i] + p->a[i].w > top) top = h[i] + p->a[i].w;
    }
    bool split = top > peak;                    /* the blocks don't fit under the outline: the outline alone */
    if(split) top = peak;
    int u = 150 / (top ? top : 1);
    if(u > 22) u = 22;
    if(u < 2) u = 2;
    int H = top * u;
    cs_pic(H + 28);
    if(!split) for(int i = 0; i < p->n; i++) { if(p->a[i].w && p->a[i].d) box(tx(p, st[i], end), H - (h[i] + p->a[i].w) * u + 4, tx(p, st[i] + p->a[i].d, end), H - h[i] * u + 4, PC_FILL, p->a[i].name); }
    else {
        /* pieces, from each start or finish to the next: the activities on top of each other, a letter in the widest piece */
        num_t widest[AN] = { 0 };
        int put[AN];
        for(int i = 0; i < p->n; i++) { h[i] = -1; put[i] = -1; }
        for(int pass = 0; pass < 2; pass++) for(num_t a = 0, b; a < end; a = b) {
            b = end;
            for(int j = 0; j < p->n; j++) { if(st[j] > a && st[j] < b) b = st[j]; if(st[j] + p->a[j].d > a && st[j] + p->a[j].d < b) b = st[j] + p->a[j].d; }
            for(int k = 0, s = 0; k < p->n; k++) {
                int i = order[k];
                act_t const *c = &p->a[i];
                if(!c->w || st[i] > a || st[i] + c->d <= a) continue;
                int x0 = tx(p, a, end), x1 = tx(p, b, end), y0 = H - (s + c->w) * u + 4, y1 = H - s * u + 4;
                if(!pass) {
                    cs_prect(x0, y0, x1, y1, PC_BLACK);
                    cs_prect(x0 + (st[i] == a || h[i] != s), y0 + 1, x1 - (st[i] + c->d == b), y1 - 1, PC_FILL);       /* (no line across one that goes on) */
                    if(b - a > widest[i]) widest[i] = b - a;
                    h[i] = s;
                }
                else if(put[i] < 0 && b - a == widest[i]) { int z = 10 * (int)strlen(c->name); if(z < x1 - x0 && u * c->w >= 13) cs_ptext((x0 + x1 - z) / 2 + 1, (y0 + y1) / 2 - 8, PC_BLACK, "%s", c->name); put[i] = 1; }
                s += c->w;
            }
        }
    }
    int sty = top <= 10 ? 1 : top <= 20 ? 2 : 5;
    for(int s = sty; s <= top; s += sty) if(u * sty >= 14 || s % (2 * sty) == 0) { cs_pline(AX - 3, H - s * u + 4, AX, H - s * u + 4, PC_BLACK); cs_ptext(s > 9 ? 0 : 10, H - s * u - 4, PC_BLACK, "%d", s); }
    if(limit && limit <= top) cs_pline(AX, H - limit * u + 4, AX + AW, H - limit * u + 4, PC_RED);
    cs_pline(AX, 0, AX, H + 4, PC_BLACK);
    axis(p, H + 4, end);
    cs_pic_end();
    return peak;
}
/* at most k workers: activities taken in the order of a rule, each as soon as it can be; the time it ends */
static num_t fit(proj_t const *p, int k, int rule, num_t *st)
{
    uint32_t done = 0;
    num_t end = 0;
    for(int c = 0; c < p->n; c++) {
        int b = -1;
        num_t kb = 0;
        for(int i = 0; i < p->n; i++) if(!(done >> i & 1) && !(p->a[i].pre & ~done)) {
            act_t const *a = &p->a[i];
            num_t key = rule == 0 ? a->lf - a->d : rule == 1 ? a->lf : rule == 2 ? a->es : -a->d;
            if(b < 0 || key < kb) { b = i; kb = key; }
        }
        act_t const *a = &p->a[b];
        num_t t = 0;
        for(int j = 0; j < p->n; j++) if(a->pre >> j & 1 && st[j] + p->a[j].d > t) t = st[j] + p->a[j].d;
        while(1) {                              /* the first time from t on with room for all its duration */
            num_t clash = -1;
            for(int e = -1; e < p->n && clash < 0; e++) {
                num_t at = e < 0 ? t : st[e];
                if(e >= 0 && (!(done >> e & 1) || at < t || at >= t + a->d)) continue;
                int s = a->w;
                num_t first = -1;
                for(int j = 0; j < p->n; j++) if(done >> j & 1 && st[j] <= at && at < st[j] + p->a[j].d) { s += p->a[j].w; if(first < 0 || st[j] + p->a[j].d < first) first = st[j] + p->a[j].d; }
                if(s > k && first >= 0) clash = first;
            }
            if(clash < 0) break;
            t = clash;
        }
        st[b] = t;
        done |= 1u << b;
        if(t + a->d > end) end = t + a->d;
    }
    return end;
}
static num_t best_fit(proj_t const *p, int k, num_t *st)
{
    num_t t[AN], best = -1;
    for(int r = 0; r < 4; r++) { num_t e = fit(p, k, r, t); if(best < 0 || e < best) { best = e; memcpy(st, t, sizeof t); } }
    return best;
}
static cs_field_t const f_res[] = { { "Activities:", CF_SHEET, NULL, "", &s_acts }, { "Workers available=", CF_NUM, NULL, "" } };
static bool run_res(void)
{
    proj_t *p = cs_mem((int)sizeof *p);
    if(!p || !read_acts(p)) return false;
    long k = 0;
    if(cs_txt(1)[0] && (!cs_int(cs_txt(1), &k) || k < 1)) return cs_err("Workers: a whole number", "(empty: the fewest)");
    passes(p);
    num_t es[AN], st[AN], work = 0;
    int widest = 0;
    for(int i = 0; i < p->n; i++) { es[i] = p->a[i].es; work += p->a[i].d * p->a[i].w; if(p->a[i].w > widest) widest = p->a[i].w; }
    if(!p->end) return cs_err("Every duration is 0", NULL);
    int peak = histogram(p, es, p->end, 0, false), least = (int)((work + p->end - 1) / p->end);
    if(k && k < widest) return cs_err("One activity needs more", "workers than there are");
    if(least < widest) least = widest;
    int need = least;
    while(need < peak && best_fit(p, need, st) > p->end) need++;
    cs_answer("Time %s, up to %d workers at once", dm_str(p->end), peak);
    num_t end = 0;
    if(k) { end = best_fit(p, (int)k, st); cs_answer("With %ld: time %s", k, dm_str(end)); if(end > p->end) cs_answer("%s longer than with enough workers", dm_str(end - p->end)); else cs_answer("No delay"); }
    else cs_answer("Levelled: %d workers can do it in %s", need, dm_str(p->end));
    cs_working();
    if(!p->workers) cs_note("(one worker for each activity)");
    cs_note("Resource histogram, each at its earliest start");
    histogram(p, es, p->end, (int)k, true);
    if(!k) { k = need; end = need < peak ? best_fit(p, need, st) : p->end; if(need >= peak) memcpy(st, es, sizeof es); }
    cs_note("Levelled: at most %ld at once", k);
    if(k >= peak) memcpy(st, es, sizeof es);
    histogram(p, st, end, (int)k, true);
    cs_tab(4);
    cs_cell("Act"); cs_cell("Start"); cs_cell("Finish"); cs_cell(" ");
    for(int i = 0; i < p->n; i++) {
        act_t const *a = &p->a[i];
        cs_cell("%s", a->name); cs_cell("%s", dm_str(st[i])); cs_cell("%s", dm_str(st[i] + a->d));
        num_t d = st[i] - a->es;
        if(!d) cs_cell(" "); else if(d <= slack(a)) cs_cell("%s later, in its float", dm_str(d)); else cs_cell("%s later: a delay", dm_str(d));
    }
    cs_tab_end();
    cs_say("Work: durations x workers add up to %s", dm_str(work));
    num_t low = (work + k * 1000 - 1000) / (k * 1000) * 1000;
    cs_say("%s / %s = %s: fewer than %d workers can't do it in time", dm_str(work), dm_str(p->end), rat_str(rat(work, p->end)), least);
    if(end > p->end) {
        bool whole = true;
        for(int i = 0; i < p->n; i++) if(p->a[i].d % 1000) whole = false;
        bool sure = end * k == work || (whole && end == low);
        cs_say(sure ? "%ld workers can't be quicker than %s: it is the least" : "Found by taking those that must start first, first. For %ld workers %s is the best of the ways tried", k, dm_str(end));
    }
    return true;
}
#define EX_ACTS "A:3::1/B:5::2/C:4:A:1/D:6:A:1/E:2:B,C:2/F:5:D,E:1/G:3:E:1"
static cs_tool_t const tools[] = {
    { "Critical Path", "Critical Path", "critical path analysis activity network precedence table predecessors earliest start latest finish float gantt cascade diagram minimum completion time duration project delay", 4, f_cpa, run_cpa, s_cpa, NULL, EX_ACTS ";;;" },
    { "Workers, Histogram", "Workers, Histogram", "resource histogram levelling resource levelled workers available gantt schedule project critical path", 2, f_res, run_res, NULL, NULL, EX_ACTS ";2" },
};
cs_topic_t const dm_paths = { "Critical Path Analysis", (int)(sizeof tools / sizeof *tools), tools, .list = "Critical Paths" };
CS_KEEP(dm_paths);
