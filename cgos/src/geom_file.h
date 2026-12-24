/* V101GEOM3: Geometry's files (included by geom.c). TOOLS > File: Open, Save As and Delete, the drawings
   kept in Main Memory (CG100P.VAR, in geom.c's own form: nothing is lost), and Casio's own .g4m files
   (OS 02.20's Memory app: Main Memory > GEOM > Save As, Storage Memory > Load) written and read.

   Casio's format, worked out from 120 files its Geometry saved in cgemu --os (21 Dec 2026):
   - The file: 32 bytes of a header all but the size complemented (0x10: ~size; 0x1C: a check word made
     of the size's two low bytes), the group "@GEOM", 1 item, the group again and the item's name (8
     bytes each), 0xFE 0x00, the data's length (3 bytes), 4 zeros, then the data, padded to 4.
   - The data: 0x97 bytes of settings (gf_head: 0x2A the window, 0x63 vectors named, 0x6A points named,
     0x94 the next @ number), then every object, newest first; the drawn ones, oldest first; Steps and
     Times; the animations and traces.
   - A number: 20 BCD digits (the first 0), then the exponent + 1000 (+ 5000 when negative), BCD.
   - An object: its number, its kind, 6 bytes of look, its name, then what gf_spec lists. A pointer is the
     number of an object; the first time, the object itself follows it. 0: none, or the end of a list. */

typedef struct {
    uint8_t k, h, look;         /* kind; a small number (a transformation: 1 point reflection; a side's tick marks); look: 1 hidden, 2 selected,
                                   4 green (a copy a transformation made), 8 a helper line, 16 locked */
    int16_t g, ln, id;          /* the object of ours it is (-1: a helper); a list's length; its number in the file */
    int16_t p[6];
    double v[5];
    uint8_t nf, sk, mk, nn;     /* (a measurement) number format, what is measured, its kind; its name's length */
    uint8_t const *nm, *tx;     /* reading: its name; its text (after the length) */
} gnode_t;
static gnode_t *gn;
static int gnn, gncap;

/* what each kind holds. t: which kind of thing (points 7, lines 6, circles 5); n a number; p a pointer;
   P a list of pointers up to 0; M a transformation's matrix and its inverse; s text; q number format;
   U 4 bytes, H 2, b 1; C two counted lists; E an expression; A an attached angle's or a measurement's end; z zeros */
static char const *gf_spec(int k)
{
    static char const *const s[0x3b] = { [1] = "tnnnppppppz", [5] = "tnnnpppp", [6] = "tnnn", [7] = "tnnn", [8] = "C",
        [0x0a] = "tnnnppppH", [0x0b] = "tnnnppppz", [0x0d] = "tnnnppppz", [0x0f] = "tnnnsqHE", [0x11] = "s", [0x12] = "zzzzp",
        [0x15] = "M", [0x16] = "Mnn", [0x17] = "Mnnn", [0x18] = "MnnnU", [0x19] = "MnnnU", [0x1b] = "pp", [0x1c] = "pp", [0x1d] = "ppn",
        [0x1f] = "tnnnppppp", [0x20] = "tnnnpppppp", [0x21] = "ppnbU", [0x22] = "pznn", [0x25] = "pp", [0x28] = "pppzH", [0x29] = "pp",
        [0x2a] = "pppppp", [0x2b] = "ppppppb", [0x2c] = "pppppp", [0x2e] = "pp", [0x30] = "ppnn", [0x35] = "ppnnnn", [0x36] = "ppH", [0x37] = "pp",
        [0x38] = "ppH", [0x39] = "tnnnsqmPA", [0x3a] = "tnnnsq" };
    return k > 0 && k < 0x3b ? s[k] : NULL;
}

static int gf_node(int k, int g)
{
    if(gnn >= gncap) {
        gnode_t *q = realloc(gn, (gncap + 128) * sizeof *gn);
        if(!q) return -1;
        gn = q; gncap += 128;
    }
    gnode_t *o = &gn[gnn];
    memset(o, 0, sizeof *o);
    o->k = k; o->g = g;
    for(int i = 0; i < 6; i++) o->p[i] = -1;
    return gnn++;
}
static int gf_link(int k, int a, int b) { int i = gf_node(k, -1); if(i >= 0) { gn[i].p[0] = a; gn[i].p[1] = b; } return i; }

//--- Writing ------------------------------------------------------------------------------------------

static vpack_t *gw;
static int gf_ids;
static void b16(int v) { vp_u8(gw, v >> 8); vp_u8(gw, v); }
static void b32(uint32_t v) { b16(v >> 16); b16(v & 0xffff); }
static void bcd(double v)
{
    uint8_t b[12] = { 0 };
    if(fabs(v) >= 1e-90 && fabs(v) < 1e90) {
        char t[32];
        sprintf(t, "%.14e", fabs(v));       /* d.dddddddddddddde+xx */
        int e = 1000 + atoi(strchr(t, 'e') + 1) + (v < 0 ? 5000 : 0), j = 1;
        for(char const *p = t; *p != 'e'; p++) if(*p != '.') { b[j / 2] |= (*p - '0') << (j & 1 ? 0 : 4); j++; }
        b[10] = (e / 1000) << 4 | e / 100 % 10; b[11] = (e / 10 % 10) << 4 | e % 10;
    }
    vp_bytes(gw, b, 12);
}
static void btext(char const *s) { b16(strlen(s)); vp_bytes(gw, s, strlen(s)); }

/* a transformation's matrix (x, y, 1), row by row */
static void xf_matrix(gob_t const *f, bool inv, double *m)
{
    double x[3] = { 0, 1, 0 }, y[3] = { 0, 0, 1 };
    gob_t t = *f;
    if(f->n == XF_TRV) { gob_t const *a = &G->o[f->a]; t.n = XF_TRS; t.a = -1; t.t = a->x2 - a->x; t.u = a->y2 - a->y; }
    if(inv) {
        if(t.n == XF_ROT) t.t = -t.t;
        if(t.n == XF_DIL) t.t = 1 / t.t;
        if(t.n == XF_TRS) { t.t = -t.t; t.u = -t.u; }
    }
    for(int i = 0; i < 3; i++) xf_apply(&t, &x[i], &y[i]);
    double r[9] = { x[1] - x[0], x[2] - x[0], x[0], y[1] - y[0], y[2] - y[0], y[0], 0, 0, 1 };
    memcpy(m, r, sizeof r);
}

/* an ASCII function (the evaluator's words) in Casio's codes, and back */
static struct { char const *a; uint8_t c; } const gf_tok[] = { { "asin", 0x91 }, { "acos", 0x92 }, { "atan", 0x93 }, { "sin", 0x81 },
    { "cos", 0x82 }, { "tan", 0x83 }, { "ln", 0x85 }, { "log", 0x95 }, { "abs", 0x97 }, { "sqrt", 0x86 }, { "e^", 0xa5 }, { "pi", 0xd0 },
    { "x", 0x90 }, { "+", 0x89 }, { "-", 0x99 }, { "*", 0xa9 }, { "/", 0xb9 }, { "^", 0xa8 }, { "e", 0 } };
static bool func_out(char const *p, uint8_t *o, int *n)
{
    for(*n = 0; *p; ) {
        if(p[0] == '^' && p[1] == '2' && !(p[2] >= '0' && p[2] <= '9') && p[2] != '.') { o[(*n)++] = 0x8b; p += 2; continue; }
        if((*p >= '0' && *p <= '9') || *p == '.' || *p == '(' || *p == ')') { o[(*n)++] = *p++; continue; }
        unsigned i = 0;
        while(i < sizeof gf_tok / sizeof *gf_tok && strncmp(p, gf_tok[i].a, strlen(gf_tok[i].a))) i++;
        if(i >= sizeof gf_tok / sizeof *gf_tok) return false;
        p += strlen(gf_tok[i].a);
        if(gf_tok[i].c) o[(*n)++] = gf_tok[i].c;
        else { o[(*n)++] = 0xa5; o[(*n)++] = '1'; }         /* e: e^1 */
    }
    return true;
}
static bool func_in(uint8_t const *p, int n, char *o, int size)
{
    int j = 0;
    for(int k = 0; k < n; k++) {
        if(j > size - 6) return false;
        uint8_t c = p[k];
        if((c >= '0' && c <= '9') || c == '.' || c == '(' || c == ')') { o[j++] = c; continue; }
        if(c == 0x8b) { o[j++] = '^'; o[j++] = '2'; continue; }
        if(c == 0x87) c = 0x99;
        if(c == 0xa5) { o[j++] = 'e'; o[j++] = '^'; continue; }
        unsigned i = 0;
        while(i < sizeof gf_tok / sizeof *gf_tok && gf_tok[i].c != c) i++;
        if(i >= sizeof gf_tok / sizeof *gf_tok) return false;
        j += sprintf(o + j, "%s", gf_tok[i].a);
    }
    o[j] = 0;
    return true;
}
/* an expression's characters: ours, Casio's */
static char const *const gf_ex[7][2] = { { "+", "\x89" }, { "-", "\x99" }, { "\xE6\x4F", "\xD0" }, { "\xE5\xC2", "\x8B" }, { "\xA9", "\xA9" },
    { "\xB9", "\xB9" }, { "\x86", "\x86" } };
static int gf_conv(char const *p, int n, int from, char *o, int size)
{
    int j = 0;
    for(int i = 0; i < n && j < size - 3; ) {
        int k = 0;
        while(k < 7 && strncmp(p + i, gf_ex[k][from], strlen(gf_ex[k][from]))) k++;
        if(k < 7) { j += sprintf(o + j, "%s", gf_ex[k][!from]); i += strlen(gf_ex[k][from]); }
        else o[j++] = p[i++];
    }
    o[j] = 0;
    return j;
}

/* our measurement kinds as Casio's numbers; Casio's name of what is measured */
static uint8_t const gf_mk[] = { 0, 1, 2, 5, 4, 6, 8, 7, 12, 27, 8, 4, 0, 22, 0, 0, 0 };

static void gf_out(int i);
static void gf_ptr(int i)
{
    if(i < 0) { b16(0); return; }
    if(gn[i].id) { b16(gn[i].id); return; }
    gf_out(i);
}
static void gf_out(int i)
{
    gnode_t o = gn[i];
    gob_t const *g = o.g >= 0 ? &G->o[o.g] : NULL;
    int k = o.k;
    gn[i].id = ++gf_ids;
    b16(gf_ids); b16(k);
    /* the look: how free it is (c8 free, c4 on a curve, c0 fixed), hidden (04), selected (46) */
    bool drawn = g && k != 0x35 && (k < 0x15 || k > 0x2f);
    uint8_t at[6] = { 0xc8, 0x40, 0x20, 0x06, 0x40, drawn ? 0x64 : 0x30 };
    if(k == 7) { at[4] = 0xc0; at[1] = 0xc8; if(g && g->k != GK_PT) { at[1] = 0x48; if(g->k == GK_ON) at[0] = 0xc4; if(g->k == GK_INT) at[0] = 0xc0; } }
    if(k == 1 || k == 5) { at[0] = 0xc0; at[1] = 0x88; }
    if(k == 8 || k == 0x0f || k == 0x11 || k == 0x3a || k == 0x12) at[0] = 0x88;
    if(k == 0x1b || k == 0x1c || k == 0x1d || k == 0x21 || k == 0x35) at[0] = 0xc4;
    if(k == 6 || k == 0x0a || k == 0x39 || (k >= 0x15 && k <= 0x19) || k == 0x2a || k == 0x2c) at[1] = 0xc0;
    if(k == 0x0b || k == 0x0d) at[1] = 0xc8;
    if(k == 0x39) at[5] = 0x64;
    if(o.look & 4) { at[4] = 0x49; at[5] = 0x54; }
    if(k == 0x22) at[0] = 0xc4;
    if(o.look & 16) {       /* locked */
        if(k == 7) at[3] |= 1;
        else if(k == 5) at[1] |= 0x40;
        else at[1] |= 2;
    }
    if(o.look & 1) at[3] &= ~2;
    if(o.look & 2) at[3] |= 0x40;
    char s[80] = "";
    if(k == 0x39 || k == 0x0f) sprintf(s, "%d", o.h);           /* its @ number */
    else if(g && drawn && k != 0x11 && k != 0x3a) label_text(g, s);
    if(s[0] && k != 0x39 && k != 0x0f) at[1] |= 8;          /* (its name shows) */
    vp_bytes(gw, at, 6);
    btext(s);
    int nn = 0, np = 0;
    for(char const *c = gf_spec(k); *c; c++) switch(*c) {
    case 't': b16(k == 1 || k == 5 ? 5 : k == 6 || k == 0x0a || k == 0x0b || k == 0x0d ? 6 : 7); break;
    case 'n': bcd(o.v[nn++]); break;
    case 'p': gf_ptr(o.p[np++]); break;
    case 'P': for(int j = 0; j < 6 && o.p[j] >= 0; j++) gf_ptr(o.p[j]); b16(0); break;
    case 'z': b16(0); break;
    case 'H': b16(o.h); break;
    case 'U': b32(o.h); break;
    case 'b': vp_u8(gw, k == 0x21 ? (o.look & 16 ? 0x80 : o.h == 1 ? 0x40 : 0) : 0); break;
    case 'm': b32(o.sk); b32(o.mk); break;
    case 'C': b16(o.ln); for(int j = 0; j < o.ln; j++) gf_ptr(o.p[j]); b16(o.h); if(o.h) gf_ptr(o.p[5]); break;
    case 'q': {
        uint8_t q[9] = { g && g->nf ? (g->nf <= 2 ? 4 * (g->nf - 1) : 0x40 + 4 * (g->nf - 3)) : 0x48 };
        vp_bytes(gw, q, 9);
        break;
    }
    case 's':
        if(k == 0x11) { uint8_t t[2 * GSTR]; int n; func_out(G->s[g->c], t, &n); b16(n); vp_bytes(gw, t, n); break; }
        if(k == 0x3a) snprintf(s, sizeof s, "%s", G->s[g->c]);
        else if(g && g->k != GK_ANG) meas_label(g, s);
        else s[0] = 0;
        btext(s);
        break;
    case 'M': {
        double m[9];
        for(int t = 0; t < 2; t++) { xf_matrix(g, t, m); for(int j = 0; j < 9; j++) bcd(m[j]); }
        break;
    }
    case 'E': {             /* text up to an @ number, 1 and that measurement, ... the last text, 0 */
        char t[80];
        char const *p = G->s[g->c], *from = p;
        while(1) {
            int id = 0;
            while(*p && *p != '@') p++;
            if(*p) { id = atoi(++p); while(*p >= '0' && *p <= '9') p++; if(*p == 'X' || *p == 'Y') p++; }
            int m = -1;
            for(int j = 0; j < G->n && id && m < 0; j++) if(G->o[j].id == id) for(int q = 0; q < gnn && m < 0; q++) if(gn[q].g == j && gn[q].k != 0x35) m = q;
            gf_conv(from, p - from, 0, t, sizeof t);
            btext(t);
            from = p;
            b16(m >= 0);
            if(m < 0) break;
            gf_ptr(m);
        }
        b32(0);
        break;
    }
    case 'A':
        if(o.sk != 17) break;
        b32(0);
        b32(o.nf);
        if(o.nf == 2) { b16(0); gf_ptr(o.p[5]); }       /* an attached angle: the arc's own object */
        if(o.nf == 1) {
            static uint8_t const e[24] = { [8] = 0x8c, 0x1e, 0, 0, 0x04, 0x80, [20] = 0x8c, 0x1e, 0x10, 0x01 };
            gf_ptr(o.p[5]); b16(0); b32(o.ln); vp_bytes(gw, e, 24);
        }
        break;
    }
}

static void line_eq(gob_t const *o, double *v)          /* ax + by + c = 0, the length of (a, b) one */
{
    double dx = o->x2 - o->x, dy = o->y2 - o->y, l = hypot(dx, dy);
    if(l == 0) { dx = l = 1; }
    v[0] = -dy / l; v[1] = dx / l; v[2] = -(v[0] * o->x + v[1] * o->y);
}
static int gf_of(int g) { for(int i = 0; i < gnn; i++) if(gn[i].g == g) return i; return -1; }

/* figure G as Casio's item data into w; false: too big for the memory left */
static bool g4m_data(vpack_t *w)
{
    extern uint8_t const gf_head[0x97];
    gw = w;
    gn = NULL; gnn = gncap = gf_ids = 0;
    gf_ids = 1;
    eval_all();
    bool ok = true;
    for(int i = 0; i < G->n && ok; i++) {
        gob_t const *o = &G->o[i];
        int a = o->a >= 0 && o->k != GK_POLY ? gf_of(o->a) : -1, b = o->b >= 0 ? gf_of(o->b) : -1, j = -1;
        int c = o->c >= 0 && (o->k == GK_ARC || o->k == GK_ABIS || o->k == GK_MEAS) ? gf_of(o->c) : -1;
        static uint8_t const kk[GK_NK] = { 7, 7, 7, 7, 7, 0x0a, 6, 0x0b, 0x0d, 6, 6, 6, 6, 6, 5, 1, 1, 0, 0, 0x3a, 0x11, 0x39, 0x0f, 0x39 };
        int k = kk[o->k];
        if(o->k == GK_POLY || (o->fl & F_BAD)) continue;            /* (a polygon is its sides) */
        if(o->k == GK_LOCK) {
            gob_t const *p = &G->o[o->a];
            if(o->mk == M_RAD && p->k == GK_CIRC) { gn[a].look |= 16; continue; }       /* (a bit of the circle's own) */
            int l = o->mk == M_ANGLE ? gf_link(0x21, a, b) : o->mk == M_SLOPE ? gf_link(0x22, a, -1) : pt_kind(p->k) ? gf_link(0x1d, a, b) :
                    gf_link(o->mk == M_VEC ? 0x30 : 0x1d, gf_of(p->a), gf_of(p->b));
            if(l < 0) { ok = false; break; }
            gnode_t *q = &gn[l];
            q->look = 16;
            q->v[0] = o->t; q->v[1] = o->u;
            if(o->mk == M_ANGLE) { while(q->v[0] <= -M_PI) q->v[0] += 2 * M_PI; while(q->v[0] > M_PI) q->v[0] -= 2 * M_PI; }
            if(o->mk == M_SLOPE) { q->v[0] = cos(o->t); q->v[1] = sin(o->t); }
            continue;
        }
        if(o->k == GK_XF) k = o->n == XF_REFL ? 0x17 : o->n == XF_TRV ? 0x16 : o->n == XF_TRS ? 0x15 : o->n == XF_DIL ? 0x19 : 0x18;
        if(o->k == GK_FUNC) { uint8_t t[2 * GSTR]; int n; if(!func_out(G->s[o->c], t, &n)) continue; }
        if(o->k == GK_MEAS && a < 0 && (G->o[o->a].k != GK_POLY || G->o[o->a].n > 5)) continue;
        if((j = gf_node(k, i)) < 0) { ok = false; break; }
#define N gn[j]
        N.look = (o->fl & F_HIDE ? 1 : 0) | (o->fl & F_SEL ? 2 : 0) | (o->fl & F_GREEN ? 4 : 0);
        N.v[0] = o->x; N.v[1] = o->y;
        int l = -1, m = -1;
        switch(o->k) {
        case GK_ON: gf_link(0x1b, j, a); break;
        case GK_INT: gf_link(0x1b, j, a); gf_link(0x1b, j, b); break;
        case GK_MID:
            l = gf_link(0x2c, a, b);
            if(l < 0) break;
            gn[l].p[2] = j;
            for(int t = 0; t < 3; t++) { m = gf_link(0x2e, l, gn[l].p[t]); if(l < gnn) gn[l].p[3 + t] = m; }
            break;
        case GK_XPT:
            l = gf_link(0x28, b, j); m = gf_link(0x28, b, a);
            if(m >= 0) { gn[l].p[2] = m; gn[m].p[2] = l; gn[m].h = 1; }
            break;
        case GK_SEG: case GK_RAY: case GK_VEC:
            line_eq(o, N.v);
            N.p[0] = a; N.p[1] = b;
            l = gf_link(0x1b, a, j); m = gf_link(0x1b, b, j);
            N.p[2] = l; N.p[3] = m;
            /* (a side of a rectangle, a square ...: its tick marks) */
            for(int q = 0; q < G->n && o->k == GK_SEG; q++) if(G->o[q].k == GK_POLY && G->o[q].c > 0)
                for(int t = 0; t < G->o[q].n && t < 8; t++)
                    if(G->v[G->o[q].a + t] == o->a && G->v[G->o[q].a + (t + 1) % G->o[q].n] == o->b) N.h = G->o[q].c >> 2 * t & 3;
            break;
        case GK_LINE: line_eq(o, N.v); gf_link(0x1b, a, j); gf_link(0x1b, b, j); break;
        case GK_PERP: case GK_PAR:
            line_eq(o, N.v);
            gf_link(0x1b, a, j);
            l = gf_link(0x21, b, j);
            if(l >= 0) { gn[l].h = o->k == GK_PERP ? 1 : 2; gn[l].v[0] = o->k == GK_PERP ? M_PI / 2 : 0; }
            break;
        case GK_TAN: line_eq(o, N.v); gf_link(0x1b, b, j); gf_link(0x1c, j, a); break;
        case GK_PBIS: case GK_ABIS:
            line_eq(o, N.v);
            if(o->k == GK_ABIS) {       /* of the two sides B A and B C: they are there, or go in hidden */
                int s2[2], e[2] = { o->a, o->c };
                for(int t = 0; t < 2; t++) {
                    s2[t] = -1;
                    for(int q = 0; q < i; q++) if(G->o[q].k == GK_SEG && ((G->o[q].a == o->b && G->o[q].b == e[t]) || (G->o[q].b == o->b && G->o[q].a == e[t]))) s2[t] = gf_of(q);
                    if(s2[t] < 0 && (s2[t] = gf_node(0x0a, -1)) >= 0) {
                        gob_t h = { .x = G->o[o->b].x, .y = G->o[o->b].y, .x2 = G->o[e[t]].x, .y2 = G->o[e[t]].y };
                        int q = s2[t];
                        line_eq(&h, gn[q].v);
                        gn[q].look = 1; gn[q].p[0] = b; gn[q].p[1] = t ? c : a;
                        m = gf_link(0x1b, b, q); gn[q].p[2] = m;
                        m = gf_link(0x1b, t ? c : a, q); gn[q].p[3] = m;
                    }
                }
                a = s2[0]; b = s2[1];
            }
            l = gf_link(o->k == GK_PBIS ? 0x2a : 0x2b, a, b);
            if(l < 0) break;
            m = o->k == GK_PBIS ? 3 : 2;            /* (its line after its three links' places: 2a A B line; 2b seg seg line) */
            gn[l].p[2] = j;
            for(int t = 0; t < 3; t++) { m = gf_link(0x2e, l, gn[l].p[t]); if(m >= 0) gn[l].p[3 + t] = m; }
            break;
        case GK_SEMI: case GK_ARC: case GK_CIRC: {
            int ce = a, p1 = b, p2 = c;
            if(o->k == GK_SEMI) {           /* its centre: a hidden midpoint */
                p1 = a; p2 = b;
                ce = gf_node(7, -1); l = gf_link(0x2c, a, b);
                if(l < 0) break;
                gn[ce].look = 1; gn[ce].v[0] = o->x; gn[ce].v[1] = o->y;
                gn[l].p[2] = ce;
                for(int t = 0; t < 3; t++) { m = gf_link(0x2e, l, gn[l].p[t]); if(m >= 0) gn[l].p[3 + t] = m; }
            }
            N.v[2] = o->r;
            N.p[0] = ce; N.p[1] = p1;
            l = gf_link(0x25, ce, j); m = gf_link(0x1b, p1, j);
            N.p[2] = l; N.p[3] = m;
            if(k == 1) { N.p[4] = p2; m = gf_link(0x1b, p2, j); N.p[5] = m; }
            for(int q = 0; q < i; q++) if(o->k == GK_SEMI && G->o[q].k == GK_SEG && G->o[q].a == o->a && G->o[q].b == o->b) gn[j].ln = gf_of(q);
            if(o->k == GK_SEMI && !gn[j].ln && (l = gf_node(0x0a, -1)) >= 0) {       /* its straight side: a line the OS keeps too */
                gob_t h = { .x = G->o[o->a].x, .y = G->o[o->a].y, .x2 = G->o[o->b].x, .y2 = G->o[o->b].y };
                line_eq(&h, gn[l].v);
                gn[l].p[0] = a; gn[l].p[1] = b;
                m = gf_link(0x1b, a, l); gn[l].p[2] = m;
                m = gf_link(0x1b, b, l); gn[l].p[3] = m;
                gn[j].ln = l;
            }
            break;
        }
        case GK_XF:
            N.v[0] = o->a >= 0 ? G->o[o->a].x : 0; N.v[1] = o->a >= 0 ? G->o[o->a].y : 0;
            N.v[2] = o->n == XF_PREF ? M_PI : o->t; N.h = o->n == XF_PREF;
            if(o->n == XF_REFL) line_eq(&G->o[o->a], N.v);
            if(o->n == XF_TRV) { N.v[0] = G->o[o->a].x2 - G->o[o->a].x; N.v[1] = G->o[o->a].y2 - G->o[o->a].y; }
            if(a >= 0) gf_link(0x29, j, a);
            break;
        case GK_MEAS: case GK_ANG: {
            N.v[0] = o->t; N.v[1] = o->u; N.h = o->id;
            N.p[0] = a; N.p[1] = b;
            gob_t const *A = &G->o[o->a], *B = o->b >= 0 ? &G->o[o->b] : NULL;
            N.mk = o->k == GK_ANG ? 12 : gf_mk[o->mk];
            N.sk = !B ? pt_kind(A->k) ? 7 : A->k == GK_SEG ? 1 : A->k == GK_VEC ? 2 : ln_kind(A->k) ? 3 : 4
                : pt_kind(A->k) && pt_kind(B->k) ? 18 : !pt_kind(A->k) && !pt_kind(B->k) ? 17 : 13;
            if(c >= 0 || A->k == GK_POLY || (A->k == GK_SEMI && (o->mk == M_PERIM || o->mk == M_AREA))) {        /* a group: three points; a figure's points (and its arc) */
                N.sk = 6;
                l = gf_node(8, -1);
                if(l < 0) break;
                gn[l].ln = c >= 0 ? 3 : A->k == GK_SEMI ? 2 : A->n;
                if(c >= 0) { gn[l].p[0] = a; gn[l].p[1] = b; gn[l].p[2] = c; }
                else for(int t = 0; t < gn[l].ln; t++) gn[l].p[t] = gf_of(A->k == GK_SEMI ? t ? A->b : A->a : G->v[A->a + t]);
                if(A->k == GK_SEMI) { gn[l].h = 1; gn[l].p[5] = a; }
                N.p[0] = l; N.p[1] = -1;
            }
            if(o->k == GK_ANG) {
                double ux, uy, wx, wy;
                ang_arms(o, &ux, &uy, &wx, &wy);
                double p = atan2(uy, ux), q = atan2(wy, wx);
                if(q - p > M_PI) q -= 2 * M_PI;
                if(p - q > M_PI) p -= 2 * M_PI;
                N.v[0] = o->x + ANG_L * cos((p + q) / 2) / vs; N.v[1] = o->y + ANG_L * sin((p + q) / 2) / vs;
                N.nf = 2;
                l = gf_node(0x39, -1);
                if(l < 0) break;
                N.p[5] = l;
                gn[l].p[0] = a; gn[l].p[1] = b; gn[l].p[5] = j; gn[l].sk = 17; gn[l].mk = 12; gn[l].nf = 1; gn[l].ln = o->n;
            }
            break;
        }
        case GK_EXPR: N.h = o->id; N.v[0] = o->t; N.v[1] = o->u; break;
        case GK_TEXT: N.v[0] = o->t; N.v[1] = o->u; break;
        }
        if(o->k == GK_PT && (o->fl & F_LOCK)) N.look |= 16;
#undef N
    }
    int an[AMAX], tr[TRMAX], ntr = 0, nd = gnn;
    for(int i = 0; i < G->A.na && ok; i++) {
        an[i] = gf_link(0x35, gf_of(G->A.a[i].p), gf_of(G->A.a[i].c));
        if(an[i] < 0) { ok = false; break; }
        gnode_t *q = &gn[an[i]];
        q->v[0] = G->o[G->A.a[i].p].t; q->v[1] = G->A.a[i].t0; q->v[2] = G->A.a[i].t1;
    }
    for(int i = 0; i < G->A.ntr && ok; i++)
        for(int j = 0; j < G->A.na; j++) if(G->A.a[j].p == G->A.tr[i]) { tr[ntr++] = gf_link(0x12, an[j], -1); break; }
    if(!gn && G->n) ok = false;
    if(ok) {
        uint8_t h[0x97];
        memcpy(h, gf_head, sizeof h);
        int nv = 0;
        for(int i = 0; i < G->n; i++) if(G->o[i].k == GK_VEC) nv++;
        h[0x63] = nv >> 8; h[0x64] = nv; h[0x6a] = G->nlab >> 8; h[0x6b] = G->nlab;
        h[0x94] = (G->ids + 1) >> 8; h[0x95] = G->ids + 1;
        vp_bytes(w, h, 0x2a);
        bcd(vcx - 191 / vs); bcd(vcy - 95 / vs); bcd(vcx + 192 / vs); bcd(vcy + 96 / vs);
        vp_bytes(w, h + 0x5a, 0x97 - 0x5a);
        for(int i = gnn - 1; i >= 0; i--) if(gn[i].k != 0x39 || gn[i].nf != 1) gf_ptr(i);     /* (an arc comes with its angle) */
        b16(0); vp_u8(w, 3);
        for(int z = -1; z < 2; z++) for(int i = 0; i < nd; i++) if(gn[i].g >= 0 && G->o[gn[i].g].z == z && G->o[gn[i].g].k != GK_XF) {
            if(gn[i].k == 0x39 && gn[i].nf == 2) b16(gn[gn[i].p[5]].id);
            b16(gn[i].id);
        }
        b16(0); b16(G->A.steps ? G->A.steps : 20); b16(G->A.times ? G->A.times - 1 : 10); vp_u8(w, 3);
        for(int i = 0; i < G->A.na; i++) b16(gn[an[i]].id);
        b16(0); b16(ntr);
        for(int i = 0; i < ntr; i++) { b16(gn[gn[gn[tr[i]].p[0]].p[0]].id); b16(gn[tr[i]].id); }
        b16(0);
        while(w->n & 3) vp_u8(w, 0);
    }
    free(gn);
    gn = NULL;
    return ok && !w->fail;
}
/* the settings a drawing starts with, as a new one's file has them */
uint8_t const gf_head[0x97] = {
    0x00, 0x01, 0x00, 0xce, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x40,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xfe, 0x00, 0x00,
    0x00, 0x01, 0x07, 0x64, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x60, 0x00, 0x07, 0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x03, 0x84,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x01, 0x00, 0x01, 0x76, 0x00, 0x00, 0x00, 0x02, 0x00,
    0x00, 0x72, 0x00, 0x06, 0x00, 0x02, 0x00, 0x00, 0x41, 0x00, 0x1a, 0x00, 0x01, 0x00, 0x01, 0x4c, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x43, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x75, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x58, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0x59, 0x00, 0x00, 0x00, 0x04, 0x00, 0x01, 0x03,
};

//--- Reading ------------------------------------------------------------------------------------------

static uint8_t const *gr;       /* the data left */
static int grn;
static bool gbad;
static uint8_t const *rtake(int n) { static uint8_t const z[24]; if(gbad || grn < n) { gbad = true; return z; } gr += n; grn -= n; return gr - n; }
static int r16(void) { uint8_t const *p = rtake(2); return p[0] << 8 | p[1]; }
static uint32_t r32(void) { uint32_t a = r16(); return a << 16 | r16(); }
static double rnum(void)
{
    uint8_t const *b = rtake(12);
    if(!b[0] && !b[1]) return 0;
    double m = 0;
    for(int j = 1; j < 16; j++) m = m * 10 + ((j & 1 ? b[j / 2] : b[j / 2] >> 4) & 15);
    int e = (b[10] >> 4) * 1000 + (b[10] & 15) * 100 + (b[11] >> 4) * 10 + (b[11] & 15);
    bool neg = e >= 5000;
    if(neg) e -= 5000;
    e -= 1000 + 14;
    m = e < 0 ? m / pow(10, -e) : m * pow(10, e);
    return neg ? -m : m;
}
static uint8_t const *rtext(int *n) { *n = r16(); return rtake(*n); }
static int rdeep;
/* the object a pointer gives: its node, -1 none */
static int gf_in(void)
{
    int id = r16();
    if(!id || gbad) return -1;
    for(int i = 0; i < gnn; i++) if(gn[i].id == id) return i;
    int k = r16(), n;
    char const *sp = gf_spec(k);
    int j = sp && gnn < 1500 && rdeep < 600 ? gf_node(k, -1) : -1;
    if(j < 0) { gbad = true; return -1; }
    rdeep++;
    gn[j].id = id;
    uint8_t const *at = rtake(6);
    gn[j].look = (at[3] & 2 ? 0 : 1) | (at[3] & 0x40 ? 2 : 0) | (at[4] == 0x49 && at[5] == 0x54 ? 4 : 0) | (at[5] == 0x30 ? 8 : 0) |
                 ((k == 7 && (at[3] & 1)) || (k == 5 && (at[1] & 0x40)) ? 16 : 0);
    gn[j].nm = rtext(&n); gn[j].nn = n > 255 ? 255 : n;
    int nn = 0, np = 0;
    for(char const *c = sp; *c && !gbad; c++) switch(*c) {
    case 't': case 'z': r16(); break;
    case 'n': { double d = rnum(); if(nn < 5) gn[j].v[nn++] = d; break; }
    case 'p': { int q = gf_in(); gn[j].p[np++] = q; break; }
    case 'P': { int q; while((q = gf_in()) >= 0) if(np < 5) gn[j].p[np++] = q; break; }
    case 'H': gn[j].h = r16(); break;
    case 'U': gn[j].h = r32(); break;
    case 'b': gn[j].sk = rtake(1)[0]; break;
    case 'm': gn[j].sk = r32(); gn[j].mk = r32(); break;
    case 'C':
        for(int t = 0; t < 2; t++) {
            n = r16();
            if(!t) gn[j].ln = n;
            for(int i = 0; i < n && !gbad; i++) { int q = gf_in(); if(!t && i < 5) gn[j].p[i] = q; if(t && !i) gn[j].p[5] = q; }
        }
        break;
    case 'q': n = rtake(9)[0]; gn[j].nf = n < 0x40 ? n / 4 + 1 : (n - 0x40) / 4 + 3; break;
    case 's': { uint8_t const *t = rtext(&n); gn[j].tx = t; gn[j].ln = n; break; }
    case 'M': for(int i = 0; i < 18; i++) { double d = rnum(); if(i == 2 || i == 5) gn[j].v[nn++] = d; } break;
    case 'E':
    {
        char *t = calloc(1, 80);        /* (its pieces put together; let go at the end) */
        int len = 0;
        if(!t) gbad = true;
        while(!gbad) {
            uint8_t const *p = rtext(&n);
            if(n <= 32 - len) len += gf_conv((char const *)p, n, 1, t + len, 40);
            if(!r16()) break;
            gf_in();
        }
        r32();
        gn[j].tx = (uint8_t *)t; gn[j].ln = len;
        break;
    }
    case 'A':
        if(gn[j].sk != 17) break;
        r32();
        n = r32();
        gn[j].h = n;
        if(n == 2) { r16(); int q = gf_in(); gn[j].p[5] = q; }
        if(n == 1) { gf_in(); r16(); gn[j].ln = r32(); rtake(24); }
        break;
    }
    rdeep--;
    return j;
}

static int16_t *gord;               /* each node's place in the drawn list (-1: not in it) */
static bool gf_defines(int l)       /* link l (point on a curve) is one the curve is made by */
{
    gnode_t const *c = &gn[gn[l].p[1]];
    int pt = gn[l].p[0];
    if(c->k == 5 || c->k == 1) return c->p[1] == pt || (c->k == 1 && c->p[4] == pt);
    if(c->k != 6) return c->p[0] == pt || c->p[1] == pt;
    int most = 2, li = gn[l].p[1];
    for(int i = 0; i < gnn; i++) {
        if((gn[i].k == 0x21 || gn[i].k == 0x1c) && gn[i].p[gn[i].k == 0x21] == li) most = 1;
        if((gn[i].k == 0x2a || gn[i].k == 0x2b) && gn[i].p[2] == li) most = 0;
    }
    if(gord[pt] > gord[li]) return false;           /* (its own points were there before it) */
    for(int i = 0; i < gnn; i++) if(gn[i].k == 0x1b && gn[i].p[1] == li && i != l && gord[gn[i].p[0]] < gord[pt]) most--;
    return most > 0;
}
static int gf_make(int i);
static int gf_add(int j, int k, int a, int b, int c, double t, double u)
{
    int g = add(k, a, b, c, t, u);
    if(g < 0) { gbad = true; return -1; }
    gob_t *o = &G->o[g];
    if(o->lab) { o->lab = 0; G->nlab--; }
    if(gn[j].look & 1) o->fl |= F_HIDE;
    if(gn[j].look & 2) o->fl |= F_SEL;
    if(gn[j].look & 4) o->fl |= F_GREEN;
    gn[j].g = g;
    eval_all();
    return g;
}
static int gf_text(int g, uint8_t const *p, int n, int max)
{
    int j = new_str();
    if(j < 0) return -1;
    if(n > max) n = max;
    memcpy(G->s[j], p, n); G->s[j][n] = 0;
    if(g >= 0) G->o[g].ls = j + 1;
    return j;
}
static int gf_string(int g, uint8_t const *p, int n) { return gf_text(g, p, n, 31); }
static int gf_free(double x, double y) { int g = add(GK_PT, -1, -1, -1, x, y); if(g >= 0) { G->o[g].lab = 0; G->nlab--; G->o[g].fl |= F_HIDE; } else gbad = true; return g; }
static int gf_point(int i)
{
    double x = gn[i].v[0], y = gn[i].v[1];
    int cu[2], nc = 0;
    for(int l = 0; l < gnn && !gbad; l++) {
        gnode_t q = gn[l];
        if(q.k == 0x2c && q.p[2] == i) { int a = gf_make(q.p[0]), b = gf_make(q.p[1]); if(a >= 0 && b >= 0) return gf_add(i, GK_MID, a, b, -1, 0, 0); }
        if(q.k == 0x28 && q.p[1] == i && !q.h && q.p[2] >= 0) {
            int a = gf_make(gn[q.p[2]].p[1]), f = gf_make(q.p[0]);
            if(a >= 0 && f >= 0) return gf_add(i, GK_XPT, a, f, -1, 0, 0);
        }
        if(q.k == 0x1b && q.p[0] == i && q.p[1] >= 0 && nc < 2 && !gf_defines(l)) { int c = gf_make(q.p[1]); if(c >= 0) cu[nc++] = c; }
    }
    if(gbad) return -1;
    if(nc == 2) {
        if(cu[0] > cu[1]) { int t = cu[0]; cu[0] = cu[1]; cu[1] = t; }
        double xs[2], ys[2];
        int m = meet(&G->o[cu[0]], &G->o[cu[1]], xs, ys);
        if(m) return gf_add(i, GK_INT, cu[0], cu[1], m == 2 && dist(x, y, xs[1], ys[1]) < dist(x, y, xs[0], ys[0]), 0, 0);
    }
    if(nc) return gf_add(i, GK_ON, cu[0], -1, -1, on_t(&G->o[cu[0]], x, y), 0);
    return gf_add(i, GK_PT, -1, -1, -1, x, y);
}
static int gf_line(int i)
{
    int p[2], n = 0;
    for(int l = 0; l < gnn && !gbad; l++) {
        gnode_t q = gn[l];
        if(q.k == 0x21 && q.p[1] == i && fabs(fabs(q.v[0]) - M_PI / 4) > M_PI / 4 - 1e-9) {        /* perpendicular, parallel */
            int b = gf_make(q.p[0]), a = -1;
            for(int m = 0; m < gnn && a < 0; m++) if(gn[m].k == 0x1b && gn[m].p[1] == i && gf_defines(m)) a = gf_make(gn[m].p[0]);
            if(a >= 0 && b >= 0) return gf_add(i, fabs(q.v[0]) > 1 ? GK_PERP : GK_PAR, a, b, -1, 0, 0);
        }
        if(q.k == 0x2a && q.p[2] == i) { int a = gf_make(q.p[0]), b = gf_make(q.p[1]); if(a >= 0 && b >= 0) return gf_add(i, GK_PBIS, a, b, -1, 0, 0); }
        if(q.k == 0x2b && q.p[2] == i) {
            int s = gf_make(q.p[0]), t = gf_make(q.p[1]);
            if(s >= 0 && t >= 0 && seg_like(G->o[s].k) && seg_like(G->o[t].k)) {
                int a = G->o[s].a, b = G->o[s].b, c = G->o[t].a, d = G->o[t].b;
                if(a == c || a == d) { int e = a; a = b; b = e; }
                if(b == d) { int e = c; c = d; d = e; }
                if(b == c) {            /* (the angle a b d, the way round its bisector is drawn) */
                    int g = gf_add(i, GK_ABIS, a, b, d, 0, 0);
                    if(g >= 0 && two_angle(&G->o[g], &G->o[s]) > M_PI / 2 + 1e-9) { G->o[g].a = d; G->o[g].c = a; }
                    return g;
                }
            }
        }
        if(q.k == 0x1c && q.p[0] == i) {
            int c = gf_make(q.p[1]), a = -1;
            for(int m = 0; m < gnn && a < 0; m++) if(gn[m].k == 0x1b && gn[m].p[1] == i && gf_defines(m)) a = gf_make(gn[m].p[0]);
            if(a >= 0 && c >= 0) return gf_add(i, GK_TAN, c, a, -1, 0, 0);
        }
    }
    for(int m = 0; m < gnn && n < 2 && !gbad; m++) if(gn[m].k == 0x1b && gn[m].p[1] == i && gf_defines(m)) if((p[n] = gf_make(gn[m].p[0])) >= 0) n++;
    if(gbad) return -1;
    double const *v = gn[i].v;              /* (made some way we do not have: two hidden points on it) */
    while(n < 2) { p[n] = gf_free(-v[0] * v[2] + v[1] * n * 2, -v[1] * v[2] - v[0] * n * 2); n++; }
    if(p[0] > p[1]) { int t = p[0]; p[0] = p[1]; p[1] = t; }
    return gbad ? -1 : gf_add(i, GK_LINE, p[0], p[1], -1, 0, 0);
}
static int gf_make(int i)
{
    if(i < 0 || gbad) return -1;
    if(gn[i].g >= 0) return gn[i].g;
    if(gn[i].g == -2) return -1;            /* (made from itself) */
    gn[i].g = -2;
    gnode_t n = gn[i];
    int g = -1;
    switch(n.k) {
    case 7: g = gf_point(i); break;
    case 6: g = gf_line(i); break;
    case 0x0a: case 0x0b: case 0x0d: case 5: {
        int a = gf_make(n.p[0]), b = gf_make(n.p[1]);
        if(a >= 0 && b >= 0) g = gf_add(i, n.k == 5 ? GK_CIRC : n.k == 0x0a ? GK_SEG : n.k == 0x0b ? GK_RAY : GK_VEC, a, b, -1, 0, 0);
        break;
    }
    case 1: {
        int a = gf_make(n.p[0]), b = gf_make(n.p[1]), c = gf_make(n.p[4]);
        if(a < 0 || b < 0 || c < 0) break;
        if(G->o[a].k == GK_MID && (G->o[a].fl & F_HIDE) && G->o[a].a == b && G->o[a].b == c) g = gf_add(i, GK_SEMI, b, c, -1, 0, 0);
        else g = gf_add(i, GK_ARC, a, b, c, 0, 0);
        break;
    }
    case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: {
        int a = -1;
        for(int l = 0; l < gnn && a < 0; l++) if(gn[l].k == 0x29 && gn[l].p[0] == i) a = gf_make(gn[l].p[1]);
        static uint8_t const xk[5] = { XF_TRS, XF_TRV, XF_REFL, XF_ROT, XF_DIL };
        if(a < 0 && n.k >= 0x18) a = gf_free(n.v[2], n.v[3]);
        if(a < 0 && n.k > 0x15) break;
        g = gf_add(i, GK_XF, a, -1, -1, n.k == 0x15 ? n.v[0] : n.v[4], n.k == 0x15 ? n.v[1] : 0);
        if(g >= 0) G->o[g].n = n.k == 0x18 && n.h ? XF_PREF : xk[n.k - 0x15];
        break;
    }
    case 0x3a: case 0x11: case 0x0f: {
        char t[GSTR] = "";
        if(n.k == 0x3a) memcpy(t, n.tx, n.ln > 31 ? 31 : n.ln);
        else if(n.k == 0x11) { if(!func_in(n.tx, n.ln, t, GSTR)) break; }
        else memcpy(t, n.tx, n.ln > 31 ? 31 : n.ln);
        int s = gf_text(-1, (uint8_t const *)t, strlen(t), n.k == 0x11 ? GSTR - 1 : 31);
        if(s < 0) break;
        g = gf_add(i, n.k == 0x3a ? GK_TEXT : n.k == 0x11 ? GK_FUNC : GK_EXPR, -1, -1, s, n.v[0], n.v[1]);
        break;
    }
    case 0x39: {
        if(n.sk == 17 && n.h == 1) break;           /* (an attached angle's arc) */
        int q[3] = { -1, -1, -1 };
        gnode_t const *f = &n;
        if(n.p[0] >= 0 && gn[n.p[0]].k == 8) f = &gn[n.p[0]];
        if(f != &n && f->ln == 2 && f->p[5] >= 0) q[0] = gf_make(f->p[5]);
        else if(f != &n && f->ln != 3) break;
        else for(int t = 0; t < (n.sk == 4 ? 1 : 3); t++) q[t] = gf_make(f->p[t]);
        if(q[0] < 0) break;
        bool ang = n.sk == 17 && n.h == 2;
        int m = 0;
        while(m < (int)sizeof gf_mk && gf_mk[m] != n.mk) m++;
        if(n.mk == 4 && n.sk == 2) m = M_VEC;
        if(m >= (int)sizeof gf_mk) break;
        g = gf_add(i, ang ? GK_ANG : GK_MEAS, q[0], q[1], q[2], n.v[0], n.v[1]);
        if(g < 0) break;
        if(ang) G->o[g].n = n.p[5] >= 0 ? gn[n.p[5]].ln & 3 : 0;
        else {
            char s[40];
            G->o[g].mk = m;
            meas_label(&G->o[g], s);
            if((int)strlen(s) != n.ln || memcmp(s, n.tx, n.ln)) gf_string(g, n.tx, n.ln);
        }
        break;
    }
    }
    gn[i].g = g < 0 ? -2 : g;
    if(g < 0) return -1;
    gob_t *o = &G->o[g];
    if(n.k == 0x39 || n.k == 0x0f) {
        o->nf = n.nf == 5 || n.nf > 12 ? 0 : n.nf;
        for(int t = 0; t < n.nn; t++) o->id = o->id * 10 + (n.nm[t] & 15);
        if(o->id > G->ids) G->ids = o->id;
        return g;
    }
    if(!n.nn || n.k == 0x3a || n.k == 0x11 || (n.k >= 0x15 && n.k <= 0x19)) return g;
    /* its name: letters and dashes as ours, or its own */
    bool vec = n.k == 0x0d;
    int L = 0, t = 0, dash = 0;
    char a0 = vec ? 'r' : 'A';
    if(vec || n.k == 7) while(t < n.nn && t < 3 && n.nm[t] >= a0 && n.nm[t] < a0 + (vec ? 6 : 26)) L = L * (vec ? 6 : 26) + n.nm[t++] - a0 + 1;
    if(L) while(t < n.nn && n.nm[t] == '\'' && dash < 3) { t++; dash++; }
    if(L && t == n.nn && L < 0xfff) { o->lab = L | dash << 12; if(!vec && L > G->nlab) G->nlab = L; }
    else gf_string(g, n.nm, n.nn);
    return g;
}

/* Casio's item data as a figure in G (emptied first), its window in *cx, *cy, *s: false when it is not one
   Geometry saved */
static bool g4m_read(uint8_t const *d, int n, double *cx, double *cy, double *s)
{
    memset(G, 0, sizeof *G);
    gn = NULL; gnn = gncap = rdeep = 0;
    gbad = n < 0x97 || d[0x22] != 0;
    if(gbad) return false;
    gr = d + 0x2a; grn = n - 0x2a;
    double x0 = rnum(), y0 = rnum(), x1 = rnum(), y1 = rnum();
    if(!(x1 > x0)) return false;
    *s = 383 / (x1 - x0); *cx = x0 + 191 / *s; *cy = (y0 + y1) / 2 - .5 / *s;         /* (saved with the box up: a lower window, the same middle) */
    gr = d + 0x97; grn = n - 0x97;
    while(gf_in() >= 0) {}
    int e = rtake(1)[0], no = 0;
    if(e != 3 || !(gord = malloc((gnn + 1) * sizeof *gord))) gbad = true;
    int16_t *lst = malloc((gnn + 1) * sizeof *lst);
    if(!lst) gbad = true;
    if(!gbad) for(int i = 0; i < gnn; i++) gord[i] = -1;
    for(int id; !gbad && (id = r16()); )
        for(int i = 0; i < gnn; i++) if(gn[i].id == id && no < gnn && gord[i] < 0) { gord[i] = no; lst[no++] = i; }
    int steps = r16(), times = r16();
    rtake(1);
    G->A.steps = steps == 20 || steps > 99 ? 0 : steps; G->A.times = times == 10 || times > 100 ? 0 : times + 1;
    uint8_t const *at = gr;
    int atn = grn;
    for(int i = 0; i < no && !gbad; i++) if(gn[lst[i]].k != 0x0a || !(gn[gn[lst[i]].p[1]].look & 1)) gf_make(lst[i]);
    gr = at; grn = atn;
    for(int id; !gbad && (id = r16()); )
        for(int i = 0; i < gnn; i++) if(gn[i].id == id && gn[i].k == 0x35 && G->A.na < AMAX) {
            int p = gf_make(gn[i].p[0]), c = gf_make(gn[i].p[1]);
            if(p >= 0 && c >= 0) G->A.a[G->A.na++] = (ganim_t){ p, c, gn[i].v[1], gn[i].v[2] };
        }
    for(int k = gbad ? 0 : r16(); k > 0 && !gbad; k--) {
        int id = r16();
        r16();
        for(int i = 0; i < gnn; i++) if(gn[i].id == id && gn[i].k == 7 && gn[i].g >= 0 && G->A.ntr < TRMAX) G->A.tr[G->A.ntr++] = gn[i].g;
    }
    /* the locks. (A rectangle's right angles are angles kept too: more than one are left out, its corners go free.) */
    int right = 0;
#define RIGHT(q) ((q).k == 0x21 && fabs(remainder((q).v[0], M_PI / 2)) < 1e-9)
    for(int i = 0; i < gnn && !gbad; i++) if(RIGHT(gn[i]) && (gn[i].sk & 0x80)) right++;
    for(int i = 0; i < gnn && !gbad; i++) {
        gnode_t const q = gn[i];
        int s[2] = { q.p[0] < 0 ? -1 : gn[q.p[0]].g, q.p[1] < 0 ? -1 : gn[q.p[1]].g }, on = -1;
        if((q.k == 7 || q.k == 5) && (q.look & 16) && q.g >= 0) { s[0] = q.g; lock_shut_at(s, 1, q.k == 7 ? M_XY : M_RAD); }
        if(q.k == 0x22 && s[0] >= 0) lock_shut_at(s, 1, M_SLOPE);
        if(s[0] < 0 || s[1] < 0) continue;
        if(q.k == 0x21 && (q.sk & 0x80) && !(right > 1 && RIGHT(q))) lock_shut_at(s, 2, M_ANGLE);
        if(q.k != 0x30 && !(q.k == 0x1d && q.v[0] > 0)) continue;
        for(int j = 0; j < G->n; j++) {
            gob_t const *o = &G->o[j];
            if((seg_like(o->k) || o->k == GK_CIRC) && ((o->a == s[0] && o->b == s[1]) || (o->a == s[1] && o->b == s[0]))) on = j;
        }
        if(on >= 0) lock_shut_at(&on, 1, q.k == 0x30 ? M_VEC : G->o[on].k == GK_CIRC ? M_RAD : M_LEN);
        else if(q.k == 0x1d) lock_shut_at(s, 2, M_LEN);
    }
    /* closed runs of sides are polygons (their area) */
    for(int i = 0; i < G->n && !gbad; i++) {
        int16_t v[17];
        int m = 0, at_ = -1, last = i, nx_;
        if(G->o[i].k != GK_SEG) continue;
        v[m++] = G->o[i].a; at_ = G->o[i].b;
        while(at_ != v[0] && m < 16) {
            int nx = -1, deg = 0;
            for(int j = 0; j < G->n; j++) if(G->o[j].k == GK_SEG && (G->o[j].a == at_ || G->o[j].b == at_)) { deg++; if(j != last) nx = j; }
            if(deg != 2 || nx < i) { m = 0; break; }        /* (each found once, from its first side) */
            v[m++] = at_;
            at_ = G->o[nx].a == at_ ? G->o[nx].b : G->o[nx].a;
            last = nx;
        }
        if(m < 3 || at_ != v[0] || (nx_ = add_poly(v, m)) < 0) continue;
        gob_t *o = &G->o[nx_];
        o->c = 0;
        for(int j = 0; j < gnn; j++) if(gn[j].k == 0x0a && gn[j].g >= 0)
            for(int t = 0; t < m && t < 8; t++) {
                int a = v[t], b = v[(t + 1) % m];
                gob_t const *q = &G->o[gn[j].g];
                if((q->a == a && q->b == b) || (q->a == b && q->b == a)) o->c |= (gn[j].h & 3) << 2 * t;
            }
    }
    for(int i = 0; i < gnn; i++) if(gn[i].k == 0x0f) free((void *)gn[i].tx);
    free(gord); free(lst); free(gn);
    gn = NULL; gord = NULL;
    eval_all();
    return !gbad;
}

//--- The files ----------------------------------------------------------------------------------------

#define GFILES 20
#define GF_NAME 8
typedef struct { char name[GF_NAME + 1]; uint8_t *blob; uint32_t n; int size; } gfile_t;     /* size: as Casio's Memory shows it */
static gfile_t *gfs;                /* (heap: the giac build's static RAM) */
static int ngfs;

/* the figure in G as Casio's data (malloc'd: vpack's), its length in *n; NULL: no memory */
static uint8_t *g4m_make(uint32_t *n)
{
    vpack_t w;
    memset(&w, 0, sizeof w);
    if(!g4m_data(&w)) { free(w.p); return NULL; }
    *n = w.n;
    return w.p;
}
static int gf_find(char const *nm) { for(int i = 0; i < ngfs; i++) if(!strcmp(gfs[i].name, nm)) return i; return -1; }
static void gf_drop(int i) { free(gfs[i].blob); gfs[i] = gfs[--ngfs]; }
static bool gf_put(char const *nm)          /* G and its view under this name */
{
    int i = gf_find(nm);
    if(!gfs) gfs = malloc(GFILES * sizeof *gfs);
    if(!gfs || (i < 0 && ngfs >= GFILES)) return false;
    uint32_t cn = 0;
    uint8_t *c = g4m_make(&cn);
    free(c);
    vpack_t w;
    vp_begin(&w, GEOM_STATE);
    fig_pack(&w, true);
    if(w.fail) { free(w.p); return false; }
    if(i >= 0) free(gfs[i].blob);
    else i = ngfs++;
    snprintf(gfs[i].name, sizeof gfs[i].name, "%s", nm);
    gfs[i].blob = w.p; gfs[i].n = w.n; gfs[i].size = (int)cn + 20;
    return true;
}
/* file i into F (its view in v: x, y, scale) */
static bool gf_get(int i, gfig_t *F, double *v)
{
    vread_t r = { gfs[i].blob, gfs[i].n, 1, false };
    int x, y, mb;
    return fig_read(&r, gfs[i].blob[0], F, &v[0], &v[1], &v[2], &x, &y, &mb) && vr_done(&r);
}

/* every file by name; the one chosen, -1: none (EXIT), or nothing to choose */
static char const *gp_title;
static popitem_t gp_it[GFILES];
static char gp_nm[GFILES][GF_NAME + 2];
static int gp_n, gp_sel;
static int gf_byname(void const *a, void const *b) { return strcmp((char const *)a, (char const *)b); }
static void gp_look(bool on)
{
    static bool wf, tl;
    static char const *tm;
    if(on) { wf = popup_whole_frame; tl = popup_title_left; tm = popup_title_more; }
    popup_whole_frame = on ? true : wf;
    popup_title_left = on ? true : tl;
    popup_title_more = on ? "" : tm;
    popup_bar_end = on ? 346 : 0;
    no_word = on;                       /* (cgemu: no angle word under them) */
}
static void gp_behind(void)
{
    gp_look(true);
    popup_draw(gp_title, gp_it, gp_n, gp_sel, behind);
    gp_look(false);
    popup_bar_end = 346;
}
static int gf_pick(char const *title, int n)
{
    gp_n = n; gp_title = title; gp_sel = 0;
    for(int i = 0; i < n; i++) { gp_nm[i][0] = '\x06'; strcpy(gp_nm[i] + 1, gfs[i].name); }
    qsort(gp_nm, gp_n, sizeof *gp_nm, gf_byname);
    for(int i = 0; i < gp_n; i++) gp_it[i] = (popitem_t){ gp_nm[i], NULL, 0 };
    gp_look(true);
    int r = popup_list(title, gp_it, gp_n, 0, behind);
    gp_look(false);
    if(r < 0) { if(popup_exit_key == K_HOME) go_home = true; return -1; }
    gp_sel = r;
    return gf_find(gp_nm[r] + 1);
}
/* a question over the list (cgemu: its title on row 49) */
static bool gf_ask(char const *q)
{
    static char const *const ok[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;
    popup_ask_stretched = true;
    popup_bar_end = 346;
    int r = popup_ask(q, ok, 2, gp_behind);
    popup_bar_end = 0;
    popup_ask_stretched = false;
    popup_ask_title_y = 45;
    return r == 0;
}

/* the file chosen, after the question (Cancel there: the list again, cgemu); -1: none. Storage Memory's own files
   are pictures for the background: none here */
static int gf_where(char const *title, char const *list, char const *q)
{
    static char const *const it[2] = { "Main Memory", "Storage Memory" };
    popup_bar_end = 346;
    int r = menu(title, it, 2, 0, -1, 0);
    popup_bar_end = 0;
    if(r < 0) return -1;
    while(1) {
        int i = gf_pick(list, r ? 0 : ngfs);
        if(i < 0 || !q || gf_ask(q)) return i;
    }
}
static void file_open(void)
{
    int i = gf_where("Tools > File > Open", "Load", G->n ? "Clear current image?" : NULL);
    if(i < 0) return;
    gfig_t *F = malloc(sizeof *F);
    double v[3];
    if(F && gf_get(i, F, v)) {
        undo_there = false;
        memcpy(G, F, sizeof *F);
        vcx = v[0]; vcy = v[1]; vs = v[2];
        mx = OX; my = OY; mbox = mraise = false; mfocus = 0; mkind = -1;
        trace_clear();
        set_tool(T_NONE);
        eval_all();
    }
    else popup_message("Memory ERROR", NULL, behind);
    free(F);
}
static void again_behind(void)
{
    popup_filename_again();
    dsubimage(FR_X + 16, FR_Y, &img_mod_alock, 0, 0, 23, 23, DIMAGE_NONE);
}
static void file_save(void)
{
    char nm[GF_NAME + 1] = "";
    char const *t = "Save to Main Memory";
    while(1) {
        no_word = true;
        popup_filename_title = t;
        bool ok = popup_filename("Geometry File Name:", nm, GF_NAME, behind);
        popup_filename_title = NULL;
        if(ok && gf_find(nm) >= 0) {
            static char const *const yes[2] = { "OK", "Cancel" };
            char q[48];
            snprintf(q, sizeof q, "[%s]\nAlready Exists\nOverwrite OK?", nm);
            popup_bar_end = 346;
            int r = popup_ask(q, yes, 2, again_behind);
            popup_bar_end = 0;
            if(r != 0) { t = "Save As"; continue; }         /* (cgemu: the name again) */
        }
        no_word = false;
        if(ok && !gf_put(nm)) popup_message("Memory ERROR", NULL, behind);
        return;
    }
}
static void file_delete_(void)
{
    int i = gf_where("Tools > File > Delete", "Delete", "Delete Geometry File?");
    if(i >= 0) gf_drop(i);
}

//--- For the Memory app: the group GEOM ------------------------------------------------------------------

/* files by name, then the drawing itself ("@IMAGE", as the OS keeps it): how many (0: Geometry never opened) */
int geom_files(void)
{
    if(!geom_load()) return 0;
    if(ngfs > 1) qsort(gfs, ngfs, sizeof *gfs, gf_byname);
    return opened || G->n || ngfs ? ngfs + 1 : 0;
}
char const *geom_file_name(int i) { return i < ngfs ? gfs[i].name : "@IMAGE"; }
int geom_file_size(int i)
{
    if(i < ngfs) return gfs[i].size;
    if(!image_size) { uint32_t n = 0; free(g4m_make(&n)); image_size = (int)n + 20; }
    return image_size;
}
void geom_file_delete(int i)
{
    if(i < ngfs) gf_drop(i);
    else { clear_all(); opened = false; }
    image_size = 0;
    geom_pack();
}
/* file i as one of Casio's .g4m files (malloc'd), its size in *n */
uint8_t *geom_file_g4m(int i, uint32_t *n)
{
    gfig_t *keep = G, *F = NULL;
    double v[3] = { vcx, vcy, vs };
    if(i < ngfs) {
        F = malloc(sizeof *F);
        if(!F || !gf_get(i, F, v)) { free(F); return NULL; }
        G = F;
    }
    double k[3] = { vcx, vcy, vs };
    vcx = v[0]; vcy = v[1]; vs = v[2];
    uint32_t dn = 0;
    uint8_t *d = g4m_make(&dn);
    G = keep; vcx = k[0]; vcy = k[1]; vs = k[2];
    free(F);
    uint8_t *f = d ? calloc(1, 0x4c + dn) : NULL;
    if(f) {
        static uint8_t const h[16] = { 0xaa, 0xac, 0xbd, 0xaf, 0x90, 0x88, 0x9a, 0x8d, 0x31, 0xff, 0xef, 0xff, 0xdf, 0xff, 0x00, 0xfe };
        uint32_t z = 0x4c + dn, c = ~z;
        memcpy(f, h, 16);
        for(int j = 0; j < 4; j++) f[0x10 + j] = c >> (24 - 8 * j);
        f[0x1c] = ~((z & 255) + (z >> 8 & 255) + 0x49); f[0x1d] = ~((z & 255) + 0xe9);
        f[0x1e] = 0xff; f[0x1f] = 0xfe;
        strcpy((char *)f + 0x20, "@GEOM"); f[0x33] = 1; strcpy((char *)f + 0x34, "@GEOM");
        memcpy(f + 0x3c, geom_file_name(i), strlen(geom_file_name(i)));
        f[0x44] = 0xfe; f[0x46] = dn >> 16; f[0x47] = dn >> 8; f[0x48] = dn;
        memcpy(f + 0x4c, d, dn);
        *n = z;
    }
    free(d);
    return f;
}
/* a .g4m file of Geometry's into Main Memory: 1 done, 0 not one of Geometry's, -1 no memory */
int geom_file_load(uint8_t const *f, int n)
{
    if(!n) return geom_load() && !memcmp(f + 0x34, "@GEOM", 6) && memchr(f + 0x3c, 0, GF_NAME) && gf_find((char const *)f + 0x3c) >= 0 ? 2 : 0;
    if(n < 0x4c + 0x97 || f[0] != 0xaa || f[1] != 0xac || memcmp(f + 0x34, "@GEOM", 6)) return 0;
    if(!geom_load()) return -1;
    char nm[GF_NAME + 1] = "";
    memcpy(nm, f + 0x3c, GF_NAME);
    int dn = f[0x46] << 16 | f[0x47] << 8 | f[0x48];
    if(dn > n - 0x4c) return 0;
    gfig_t *keep = G, *F = malloc(sizeof *F);
    if(!F) return -1;
    double k[3] = { vcx, vcy, vs }, v[3];
    G = F;
    int r = g4m_read(f + 0x4c, dn, &v[0], &v[1], &v[2]);
    if(r) {
        vcx = v[0]; vcy = v[1]; vs = v[2];
        if(!strcmp(nm, "@IMAGE")) { for(int i = 0; i < F->n; i++) F->o[i].fl &= ~F_SEL; memcpy(keep, F, sizeof *F); memcpy(k, v, sizeof k); }
        else if(!gf_put(nm)) r = -1;
    }
    G = keep; vcx = k[0]; vcy = k[1]; vs = k[2];
    free(F);
    image_size = 0;
    if(r == 1) geom_pack();
    return r;
}
