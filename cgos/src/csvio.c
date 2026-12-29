/* CG100+ (V1APPS): CSV files, as OS 02.20 reads and writes them for Calculate's
   Matrix tab and the Statistics lists (Tools > CSV > Load / Save As).

   Everything here was measured on the real OS (the fx-CG100 emulator with
   Casio's own OS 02.20, tests/v1apps_ref):
   - Reading. A UTF-8 byte order mark is skipped. Lines end with CR LF, LF or
     CR; a blank line is a row of zeros, a last line needs no end. A first
     line that starts with a quote is a header: left out (Statistics takes its
     quoted names as the lists' sub names when System > CSV Format > Import
     Sub Name is on; an unquoted one is then "Invalid Type"). A row has as
     many cells as separators, plus one when its last cell is not empty
     ("1,2," is two). A cell is [+-][digits][.digits][(e|E)[+-][digits]]
     with every part optional ("e5", "-" and "." are 0, "1e" is 1); anything
     else, a space too, is "CSV error in row r or column c" (data rows from 1;
     [0] [0] when there are none). 1E100 and over, and under 1E-99, are errors
     too. Past 999 rows or the caller's columns: "Invalid Data Size".
   - Decimal Separator Comma takes "," as the decimal mark too (with
     Semi-Colon separators: with Comma ones it still separates); "." always.
   - Writing: rows end with CR LF; a number has 10 significant digits, cut
     (not rounded), trailing zeros dropped, plain from 1E-9 to below 1E10, else
     "d.dddE+NN"; the decimal mark is "," only with Semi-Colon and Comma set. */
#include "os.h"
#include "osfont.h"
#include "settings.h"
#include "csvio.h"
#include "cudb.h"           /* V110FILES: MYF_DIR */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CSV_ROWS 999
#define CSV_NAME 8          /* File Name's length (measured) */
#define CSV_LIST 64         /* entries listed */

void csv_free(csv_data_t *d)
{
    free(d->v);
    free(d->len);
    d->v = NULL;
    d->len = NULL;
}

bool csv_import_subs(void) { return set_v[SI_CSVSUB]; }
static int sep_char(void) { return set_v[SI_CSVSEP] ? ';' : ','; }
static bool dec_comma(void) { return set_v[SI_CSVSEP] && set_v[SI_CSVDEC]; }

//--- Numbers ----------------------------------------------------------------------

/* One cell (n > 0 characters): false if the OS refuses it */
static bool cell_value(char const *s, int n, bool comma, double *out)
{
    int i = 0, nd = 0, dexp = 0;
    bool neg = false, sig = false;
    uint64_t m = 0;
    if(s[i] == '+' || s[i] == '-') neg = s[i++] == '-';
    while(i < n && s[i] >= '0' && s[i] <= '9') {
        int d = s[i++] - '0';
        if(sig || d) {
            sig = true;
            if(nd < 15) { m = m * 10 + d; nd++; }
            else dexp++;
        }
    }
    if(i < n && (s[i] == '.' || (comma && s[i] == ','))) {
        i++;
        while(i < n && s[i] >= '0' && s[i] <= '9') {
            int d = s[i++] - '0';
            if(sig || d) {
                sig = true;
                if(nd < 15) { m = m * 10 + d; nd++; dexp--; }
            }
            else dexp--;
        }
    }
    int ex = 0;
    if(i < n && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        bool eneg = false;
        if(i < n && (s[i] == '+' || s[i] == '-')) eneg = s[i++] == '-';
        while(i < n && s[i] >= '0' && s[i] <= '9') {
            if(ex < 10000) ex = ex * 10 + (s[i] - '0');
            i++;
        }
        if(eneg) ex = -ex;
    }
    if(i != n) return false;
    if(!m) { *out = 0; return true; }
    int sci = dexp + ex + nd - 1;
    if(sci > 99 || sci < -99) return false;
    double v = (double)m;
    int p = dexp + ex;
    v = p >= 0 ? v * pow(10, p) : v / pow(10, -p);
    *out = neg ? -v : v;
    return true;
}

void csv_number(double x, bool comma, char *out)
{
    int n = 0;
    if(x == 0 || isnan(x) || isinf(x)) { strcpy(out, "0"); return; }
    if(x < 0) { out[n++] = '-'; x = -x; }
    /* 15 digits rounded (Casio's own precision), then the first 10 kept */
    int e = (int)floor(log10(x));
    long long const lim = 1000000000000000LL;
    long long m = (long long)(x / pow(10, e - 14) + 0.5);
    if(m >= lim) { e++; m = (long long)(x / pow(10, e - 14) + 0.5); }
    else if(m < lim / 10) { e--; m = (long long)(x / pow(10, e - 14) + 0.5); }
    if(m >= lim) { m /= 10; e++; }
    char d[16];
    for(int i = 14; i >= 0; i--) { d[i] = (char)('0' + m % 10); m /= 10; }
    int last = 9;
    while(last > 0 && d[last] == '0') last--;
    char dot = comma ? ',' : '.';
    if(e >= 10 || e < -9) {
        out[n++] = d[0];
        if(last > 0) { out[n++] = dot; for(int i = 1; i <= last; i++) out[n++] = d[i]; }
        out[n++] = 'E';
        out[n++] = e < 0 ? '-' : '+';
        int a = e < 0 ? -e : e;
        out[n++] = (char)('0' + a / 10);
        out[n++] = (char)('0' + a % 10);
    }
    else if(e >= 0) {
        for(int i = 0; i <= e; i++) out[n++] = d[i];
        if(last > e) { out[n++] = dot; for(int i = e + 1; i <= last; i++) out[n++] = d[i]; }
    }
    else {
        out[n++] = '0';
        out[n++] = dot;
        for(int i = 0; i < -e - 1; i++) out[n++] = '0';
        for(int i = 0; i <= last; i++) out[n++] = d[i];
    }
    out[n] = 0;
}

//--- Reading ----------------------------------------------------------------------

/* V1APPS2: the bytes come from a buffer (csv_parse) or from the file itself, read
   in pieces (CSV_CHUNK at a time), so a big file is never held whole in RAM: one
   line at a time is all the parser keeps (its longest line: a 999-column row). */
#define CSV_CHUNK 8192
typedef struct {
    char const *mem;            /* the bytes, or NULL: the file */
    char const *path;
    int size, pos;
    char *chunk;                /* the file's bytes [c0, c0 + cn) */
    int c0, cn;
    char *line;
    int lcap;
    bool fail;
} src_t;

int csv_buf_peak;               /* the largest buffer this file asked for (the tests) */
static void heap_log(char const *what);
static void *buf_alloc(size_t n)
{
    if((int)n > csv_buf_peak) csv_buf_peak = (int)n;
    return malloc(n);
}

static int src_byte(src_t *s, int i)
{
    if(i >= s->size || s->fail) return -1;
    if(s->mem) return (uint8_t)s->mem[i];
    if(i < s->c0 || i >= s->c0 + s->cn) {
        int k = file_read_part(s->path, i, s->chunk, CSV_CHUNK);
        if(k <= 0) { s->fail = true; return -1; }
        s->c0 = i;
        s->cn = k;
    }
    return (uint8_t)s->chunk[i - s->c0];
}

/* The next line, without its end (CR LF, LF or CR), in s->line; false at the end */
static bool src_line(src_t *s, int *len)
{
    if(s->pos >= s->size || s->fail) return false;
    int n = 0, b;
    while((b = src_byte(s, s->pos)) >= 0 && b != '\r' && b != '\n') {
        if(n + 1 >= s->lcap) {
            int cap = s->lcap ? 2 * s->lcap : 256;
            char *p = realloc(s->line, cap);
            if(!p) { s->fail = true; return false; }
            if(cap > csv_buf_peak) csv_buf_peak = cap;
            s->line = p;
            s->lcap = cap;
        }
        s->line[n++] = (char)b;
        s->pos++;
    }
    if(s->fail) return false;
    if(b == '\r') { s->pos++; if(src_byte(s, s->pos) == '\n') s->pos++; }
    else if(b == '\n') s->pos++;
    if(!s->line && !(s->line = buf_alloc(s->lcap = 256))) { s->fail = true; return false; }
    s->line[n] = 0;
    *len = n;
    return true;
}

/* The header's quoted names; false: one is not quoted */
static bool header_names(char const *b, int i, int e, int sep, csv_data_t *d)
{
    for(int c = 0; i < e; c++) {
        if(b[i] != '"') return false;
        int j = i + 1, close = -1;
        for(int k = i + 1; k < e; k++)
            if(b[k] == '"' && (k + 1 == e || b[k + 1] == sep)) { close = k; break; }
        if(close < 0) return false;
        if(c < CSV_SUBS) {
            int m = close - j > 8 ? 8 : close - j;
            memcpy(d->sub[c], b + j, m);
            d->sub[c][m] = 0;
        }
        i = close + 1;
        if(i < e) i++;      /* the separator */
    }
    return true;
}

static int parse(src_t *s, int maxcols, bool subs, csv_data_t *d, int *erow, int *ecol)
{
    int sep = sep_char();
    bool comma = dec_comma();
    memset(d, 0, sizeof *d);
    *erow = *ecol = 0;
    int len;
    s->pos = 0;
    if(src_byte(s, 0) == 0xef && src_byte(s, 1) == 0xbb && src_byte(s, 2) == 0xbf) s->pos = 3;
    if(src_byte(s, s->pos) == '"') {
        if(!src_line(s, &len)) return CSV_MEMORY;
        d->header = true;
        if(subs && !header_names(s->line, 0, len, sep, d)) return CSV_TYPE;
    }
    /* First the size and every cell checked, in reading order */
    int start = s->pos, rows = 0, cols = 0;
    while(src_line(s, &len)) {
        char const *b = s->line;
        if(work_stop()) return CSV_STOP;
        if(++rows > CSV_ROWS) return CSV_SIZE;
        int seps = 0;
        for(int k = 0; k < len; k++) if(b[k] == sep) seps++;
        int cells = seps + (len > 0 && b[len - 1] != sep ? 1 : 0);
        for(int c = 0, k = 0; c < cells; c++) {
            int f = k;
            while(f < len && b[f] != sep) f++;
            if(c >= maxcols) return CSV_SIZE;
            double v;
            if(f > k && !cell_value(b + k, f - k, comma, &v)) { *erow = rows; *ecol = c + 1; return CSV_CELL; }
            k = f + 1;
        }
        if(cells > cols) cols = cells;
    }
    if(s->fail) return CSV_MEMORY;
    if(!rows || !cols) return CSV_CELL;
    d->v = calloc((size_t)rows * cols, sizeof *d->v);
    d->len = calloc(cols, sizeof *d->len);
    if(!d->v || !d->len) { csv_free(d); return CSV_MEMORY; }
    d->rows = rows;
    d->cols = cols;
    s->pos = start;
    for(int r = 0; r < rows; r++) {
        if(work_stop()) { csv_free(d); return CSV_STOP; }
        if(!src_line(s, &len)) { csv_free(d); return CSV_MEMORY; }
        char const *b = s->line;
        for(int c = 0, k = 0; k < len && c < cols; c++) {
            int f = k;
            while(f < len && b[f] != sep) f++;
            if(f > k) {
                cell_value(b + k, f - k, comma, &d->v[r * cols + c]);
                d->len[c] = (uint16_t)(r + 1);
            }
            k = f + 1;
        }
    }
    return CSV_OK;
}

int csv_parse(char const *b, int n, int maxcols, bool subs, csv_data_t *d, int *erow, int *ecol)
{
    src_t s = { .mem = b, .size = n };
    int rc = parse(&s, maxcols, subs, d, erow, ecol);
    free(s.line);
    return rc;
}

/* The file itself, read in pieces */
static int parse_file(char const *path, int maxcols, bool subs, csv_data_t *d, int *erow, int *ecol)
{
    memset(d, 0, sizeof *d);
    *erow = *ecol = 0;
    src_t s = { .path = path, .size = file_size(path) };
    if(s.size < 0) return CSV_MEMORY;
    if(s.size && !(s.chunk = buf_alloc(CSV_CHUNK))) return CSV_MEMORY;
    int rc = parse(&s, maxcols, subs, d, erow, ecol);
    free(s.chunk);
    free(s.line);
    return rc;
}

//--- The file lists ---------------------------------------------------------------

typedef struct {
    char name[FILE_NAME_MAX + 1];
    char label[FILE_NAME_MAX + 2];  /* "\x04NAME" / "\x05NAME.csv", as the OS shows it */
    bool folder;
} entry_t;

static int ci_cmp(char const *a, char const *b)
{
    for(;; a++, b++) {
        int x = (*a >= 'a' && *a <= 'z') ? *a - 32 : (uint8_t)*a;
        int y = (*b >= 'a' && *b <= 'z') ? *b - 32 : (uint8_t)*b;
        if(x != y || !x) return x - y;
    }
}

static bool is_csv(char const *s)
{
    char const *dot = strrchr(s, '.');
    return dot && !ci_cmp(dot, ".csv");
}

/* A long name as the OS lists it: its short form ("verylongname.csv" is
   "verylo~1.csv", measured). V110FILES: with CG100+'s extras on, the name as it
   is when the row has room for it (a file copied into My files from a computer,
   "Revision results.csv", is found by its own name) */
#define SHOWN_FULL 26
static void shown_name(char const *name, char *out)
{
    char const *dot = strrchr(name, '.');
    int base = dot ? (int)(dot - name) : (int)strlen(name);
    if(os_extras && (int)strlen(name) <= SHOWN_FULL) { strcpy(out, name); return; }
    if(base <= 8) { strncpy(out, name, 20); out[20] = 0; return; }
    memcpy(out, name, 6);
    strcpy(out + 6, "~1");
    if(dot) { strncpy(out + 8, dot, 5); out[13] = 0; }
}

static int by_name(void const *a, void const *b)
{
    entry_t const *x = a, *y = b;
    if(x->folder != y->folder) return x->folder ? -1 : 1;
    return ci_cmp(x->label + 1, y->label + 1);
}

/* folder NULL: the root's folders (all; csv: its .csv files too); else the
   .csv files in that folder */
/* V1APPS2: the lists' arrays live on the heap while a CSV dialog is open (8 KB
   of static RAM the giac build has not got) */
static entry_t *entries;
static popitem_t *list_items;
static file_find_t *found_f;
static void lists_put(void)
{
    free(entries);
    free(list_items);
    free(found_f);
    entries = NULL;
    list_items = NULL;
    found_f = NULL;
}
static bool lists_get(void)
{
    entries = malloc(CSV_LIST * sizeof *entries);
    list_items = malloc(CSV_LIST * sizeof *list_items);
    found_f = malloc(CSV_LIST * sizeof *found_f);
    if(entries && list_items && found_f) return true;
    lists_put();
    return false;
}

static int list_entries(char const *folder, bool csv, entry_t *out, int max)
{
    file_find_t *f = found_f;
    char pat[16];
    snprintf(pat, sizeof pat, "%s%s*", folder ? folder : "", folder ? "\\" : "");
    int n = file_find(pat, f, CSV_LIST), k = 0;
    for(int i = 0; i < n && k < max; i++) {
        if(f[i].name[0] == '@' || f[i].name[0] == '.') continue;     /* the OS's own (@MainMem) */
        if(f[i].folder ? folder != NULL : !csv || !is_csv(f[i].name)) continue;
        entry_t *e = &out[k++];
        strcpy(e->name, f[i].name);
        e->folder = f[i].folder;
        e->label[0] = e->folder ? '\x04' : '\x05';
        shown_name(f[i].name, e->label + 1);
    }
    qsort(out, k, sizeof *out, by_name);
    return k;
}

static int n_entries;
static char const *list_title, *list_more;
static void (*list_under)(void);
static int list_sel;

static void fill_items(void)
{
    for(int i = 0; i < n_entries; i++)
        list_items[i] = (popitem_t){ entries[i].label, NULL, entries[i].folder ? POP_CHEVRON : 0 };
}

/* the list as it is, dimmed under a dialog */
static void list_behind(void)
{
    bool wf = popup_whole_frame, tl = popup_title_left;
    char const *tm = popup_title_more;
    popup_whole_frame = popup_title_left = true;
    popup_title_more = list_more ? list_more : "";
    popup_draw(list_title, list_items, n_entries, list_sel, list_under);
    popup_whole_frame = wf;
    popup_title_left = tl;
    popup_title_more = tm;
}

static int run_list(char const *title, char const *more, int sel, void (*behind)(void))
{
    bool wf = popup_whole_frame, tl = popup_title_left;
    char const *tm = popup_title_more;
    popup_whole_frame = popup_title_left = true;
    popup_title_more = more ? more : "";       /* (the title in blue) */
    list_title = title;
    list_more = more;
    list_under = behind;
    int r = popup_list(title, list_items, n_entries, sel, behind);
    popup_whole_frame = wf;
    popup_title_left = tl;
    popup_title_more = tm;
    list_sel = r < 0 ? sel : r;
    return r;
}

/* The file's progress panel over the list (the OS's, while it reads or
   writes); dimmed under the dialog that follows */
static char prog_name[FILE_NAME_MAX + 8];
static int prog_permille;
static char const *prog_ask;      /* the overwrite question it follows, left under it (measured) */
static char const *const ask_ok[2] = { "OK", "Cancel" };
static void prog_behind(void)
{
    list_behind();
    popup_dim();
    if(prog_ask) {
        popup_ask_draw(prog_ask, ask_ok, 2, 0);
        popup_dim();
    }
    popup_progress(prog_name, prog_permille);
}
/* the list, with File Name's status icon still shown (measured) */
static void ask_behind(void)
{
    list_behind();
    if(popup_fn_icon) dsubimage(FR_X + 16, FR_Y, popup_fn_icon, 0, 0, 23, 23, DIMAGE_NONE);
}
static void show_progress(char const *name, int permille)
{
    snprintf(prog_name, sizeof prog_name, "%s", name);
    prog_permille = permille;
    prog_behind();
    work_icon_keep();
    dupdate();
}

//--- Load -------------------------------------------------------------------------

static bool load_in(csv_data_t *d, int maxcols, bool subs, void (*behind)(void));
bool csv_load(csv_data_t *d, int maxcols, bool subs, void (*behind)(void))
{
    if(!lists_get()) return false;
    bool r = load_in(d, maxcols, subs, behind);
    lists_put();
    return r;
}
static bool load_in(csv_data_t *d, int maxcols, bool subs, void (*behind)(void))
{
    prog_ask = NULL;
    char folder[FILE_NAME_MAX + 1] = "";
    char more[FILE_NAME_MAX + 3];
    int root_sel = 0, sel = 0;
    bool mine = os_extras;          /* V110FILES: My files lit first (what a computer put there) */
    memset(d, 0, sizeof *d);
    while(1) {
        n_entries = list_entries(folder[0] ? folder : NULL, true, entries, CSV_LIST);
        fill_items();
        if(mine) {
            mine = false;
            for(int i = 0; i < n_entries; i++) if(entries[i].folder && !ci_cmp(entries[i].name, MYF_DIR)) sel = i;
        }
        if(folder[0]) snprintf(more, sizeof more, " \\%s", folder);
        int r = run_list("Load", folder[0] ? more : NULL, sel, behind);
        if(r < 0) {
            if(folder[0] && popup_exit_key != K_AC) { folder[0] = 0; sel = root_sel; continue; }
            return false;
        }
        if(entries[r].folder) { strcpy(folder, entries[r].name); root_sel = r; sel = 0; continue; }
        char path[2 * FILE_NAME_MAX + 2];
        snprintf(path, sizeof path, "%s%s%s", folder, folder[0] ? "\\" : "", entries[r].name);
        int er, ec, rc;
        show_progress(entries[r].label + 1, 0);
        work_begin();                       /* V200STOP */
        rc = parse_file(path, maxcols, subs, d, &er, &ec);
        int how = work_end();
        if(how) { if(rc == CSV_OK) csv_free(d); work_break(how, list_behind); continue; }
        heap_log("load");
        if(rc == CSV_OK) return true;
        /* (measured: over the list, the progress panel gone; but over the panel
           for a sub-name row it could not read) */
        if(rc == CSV_CELL) popup_csv_error(er, ec, list_behind);
        else popup_message(rc == CSV_SIZE ? "Invalid Data Size" : rc == CSV_TYPE ? "Invalid Type"
            : "Memory ERROR", NULL, rc == CSV_TYPE ? prog_behind : list_behind);
        csv_free(d);
        return false;
    }
}

//--- Save As ----------------------------------------------------------------------

/* V1APPS2: the file is written in pieces of CSV_CHUNK bytes (even, as the OS wants
   every part but the last), from a first pass that only counts its size: the
   file is never held whole in RAM */
typedef struct {
    char const *path, *shown;
    char *buf;
    int n, off, total, rc;
    bool counting;
} out_t;

static void out_flush(out_t *w)
{
    if(!w->n) return;
    if(w->rc >= 0) w->rc = file_write_part_exact(w->path, w->off, w->buf, w->n, w->total);
    w->off += w->n;
    w->n = 0;
    if(w->rc >= 0 && w->off < w->total) show_progress(w->shown, (int)((long long)w->off * 1000 / w->total));
}

static void out_put(out_t *w, char const *s, int n)
{
    if(w->counting) { w->total += n; return; }
    while(n > 0) {
        int k = CSV_CHUNK - w->n < n ? CSV_CHUNK - w->n : n;
        memcpy(w->buf + w->n, s, k);
        w->n += k;
        s += k;
        n -= k;
        if(w->n == CSV_CHUNK) out_flush(w);
    }
}

static void emit(out_t *w, int rows, int cols, bool (*cell)(int r, int c, double *v), char const *const *subs)
{
    char sep = (char)sep_char(), t[32];
    bool comma = dec_comma();
    if(subs) {
        for(int c = 0; c < cols; c++) {
            if(c) out_put(w, &sep, 1);
            out_put(w, "\"", 1);
            out_put(w, subs[c], (int)strlen(subs[c]));
            out_put(w, "\"", 1);
        }
        out_put(w, "\r\n", 2);
    }
    for(int r = 0; r < rows; r++) {
        for(int c = 0; c < cols; c++) {
            if(c) out_put(w, &sep, 1);
            double v;
            if(cell(r, c, &v)) { csv_number(v, comma, t); out_put(w, t, (int)strlen(t)); }
        }
        out_put(w, "\r\n", 2);
    }
}

static int write_csv(char const *path, char const *shown, int rows, int cols,
                     bool (*cell)(int r, int c, double *v), char const *const *subs)
{
    out_t w = { .path = path, .shown = shown, .counting = true };
    emit(&w, rows, cols, cell, subs);
    w.counting = false;
    if(!(w.buf = buf_alloc(CSV_CHUNK))) return -1;
    emit(&w, rows, cols, cell, subs);
    out_flush(&w);
    free(w.buf);
    if(w.rc < 0) file_delete(path);         /* no half-written file left behind */
    return w.rc;
}

/* SIM_HEAPLOG=1 (the tests): the largest buffer a load or save asked for */
static void heap_log(char const *what)
{
#ifdef M2_HOST
    if(getenv("SIM_HEAPLOG")) fprintf(stderr, "CSVBUF %s %d\n", what, csv_buf_peak);
#else
    (void)what;
#endif
}

static bool save_in(char const *name, int rows, int cols, bool (*cell)(int r, int c, double *v),
                    char const *const *subs, void (*behind)(void));
/* V101GEOM3: any file by the same dialogs (Memory's Save As): these bytes, this ending */
static char const *raw_ext;
static void const *raw_data;
bool raw_save(char const *name, char const *ext, void const *d, int n, void (*behind)(void))
{
    if(!lists_get()) return false;
    raw_ext = ext; raw_data = d;
    bool r = save_in(name, n, 0, NULL, NULL, behind);
    raw_ext = NULL;
    lists_put();
    return r;
}
bool csv_save(char const *name, int rows, int cols, bool (*cell)(int r, int c, double *v),
              char const *const *subs, void (*behind)(void))
{
    if(!lists_get()) return false;
    bool r = save_in(name, rows, cols, cell, subs, behind);
    lists_put();
    return r;
}
static bool save_in(char const *name, int rows, int cols, bool (*cell)(int r, int c, double *v),
                    char const *const *subs, void (*behind)(void))
{
    char fname[CSV_NAME + 1];
    char more[16];
    int sel = 0;
    /* V110FILES: with CG100+'s extras on, My files is there and lit first: what is saved there is
       found in Database > My files, and on a computer in the "My files" folder (Casio Unlocked copies
       new and changed tables back). The plain OS lights ROOT */
    bool mine = os_extras;
    if(mine) file_mkdir(MYF_DIR);
    while(1) {
        /* The folders: ROOT, then each (its own list: the one folder) */
        n_entries = list_entries(NULL, false, entries + 1, CSV_LIST - 1) + 1;
        entries[0] = (entry_t){ "", "ROOT", true };
        fill_items();
        list_items[0].flags = 0;
        if(mine) {
            mine = false;
            for(int i = 1; i < n_entries; i++) if(!ci_cmp(entries[i].name, MYF_DIR)) sel = i;
        }
        int r = run_list("Save", NULL, sel, behind);
        if(r < 0) return false;
        sel = r;
        char folder[FILE_NAME_MAX + 1] = "";
        if(r > 0) {
            strcpy(folder, entries[r].name);
            snprintf(more, sizeof more, " \\%s", folder);
            n_entries = 1;
            list_items[0] = (popitem_t){ folder, NULL, 0 };
            if(run_list("Save", more, 0, behind) < 0) continue;
        }
        snprintf(fname, sizeof fname, "%s", name);
        if(!popup_filename("File Name:", fname, CSV_NAME, list_behind)) continue;
        char path[FILE_NAME_MAX + 16], shown[24];
        snprintf(path, sizeof path, "%s%s%s%s", folder, folder[0] ? "\\" : "", fname, raw_ext ? raw_ext : ".csv");
        snprintf(shown, sizeof shown, "%s%s", fname, raw_ext ? raw_ext : ".csv");
        static char q[64];
        prog_ask = NULL;
        if(file_size(path) >= 0) {
            snprintf(q, sizeof q, "[%s]\nAlready Exists\nOverwrite OK?", shown);
            if(popup_ask(q, ask_ok, 2, ask_behind) != 0) continue;
            prog_ask = q;
        }
        show_progress(shown, 0);
        int rc = raw_ext ? file_write_exact(path, raw_data, rows) : write_csv(path, shown, rows, cols, cell, subs);
        heap_log("save");
        prog_permille = 1000;
        if(rc < 0) { popup_message("Memory ERROR", NULL, prog_behind); return false; }
        popup_complete("Complete!", prog_behind);
        return true;
    }
}
