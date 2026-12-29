/* CG100+ (FINCARDS): Financial with the + on: nine numbered cards; a form with every value on one screen, in plain
   words; an answer card; the money year by year. Part of fin.c (its state, solve() and tools() are shared); with the
   + off none of it is reached.

   Money paid out is negative in the formulas, as on the OS. The form says "you pay" or "you get" instead of the sign:
   LEFT and RIGHT change it, and a number typed without a minus takes it. */

enum { T_ANSWER = 4, T_BARS = 5 };      /* tab, after the OS's four */

static char const *const c_name[FM_MODES] = { "Simple interest", "Compound interest", "Cash flow", "Loan payments", "Convert rates",
    "Cost and profit", "Days and dates", "Depreciation", "Bonds" };
static char const *const c_what[FM_MODES] = { "Interest on the start amount only", "Savings or loans, interest on interest",
    "Is it worth it? Money in and out", "What each payment of a loan pays off", "Compare rates added at different times",
    "Cost price, selling price and margin", "Days between dates, or a date later", "What a thing is worth as it gets old",
    "What a bond costs and what it earns" };
/* each calculation's rows in plain words, in the order of its frow_t */
static char const *const c_row[FM_MODES][14] = {
    { "Number of days", "Interest per year", "Start amount", "Interest", "Total amount" },
    { "Number of payments", "Interest per year", "Start amount", "Regular payment", "End amount", "Payments made", "Interest added" },
    { "Interest per year", "Amounts are in", "Value today", "Rate of return", "Time to pay back", "Value at the end" },
    { "From payment", "To payment", "Number of payments", "Interest per year", "Loan amount", "Regular payment", "End amount",
      "Payments made", "Interest added", "Still to pay", "Interest in it", "Loan paid off by it", "Total interest", "Total paid off" },
    { "Times a year", "Real yearly rate", "Advertised rate" },
    { "Cost price", "Selling price", "Profit margin" },
    { "First date", "Second date", "Days to count", "Days between", "Date after", "Date before" },
    { "Years it lasts", "Rate (FP and DB)", "Price when new", "Value at the end", "Which year", "Months in year 1", "Fixed percent",
      "Sum of the digits", "Falling balance", "Loses each year", "That year", "Year after the last" },
    { "Date you buy", "Date it ends", "Paid at the end", "Coupon per year", "Price", "Yearly yield", "Interest so far", "Price with interest" } };

static bool c_pays[FV_COUNT] = { [FV_PV] = true, [FV_PMT] = true, [FV_PRC] = true };        /* the sign a 0 has */
static int c_btn;                       /* the answer card's lit button */
static int c_bar;                       /* the bar looked at */
static uint32_t c_typed;                /* the rows typed since the card was opened: a 0 there is meant */

/* money that is paid or got, on this form */
static bool c_signed(int v)
{
    return (v == FV_PV && mode != FM_DEPR && mode != FM_CASH) || v == FV_PMT || (v == FV_FV && mode != FM_DEPR) || v == FV_SI
        || (v >= FV_INT && v <= FV_SPRN) || v == FV_PRC || v == FV_BINT || v == FV_BCST;
}
static bool c_pay(int v) { return fin_v[v] ? fin_v[v] < 0 : c_pays[v]; }
static int c_wanted(void) { return modes[mode].item[item[mode]].row; }
/* the form's rows: what is typed, and the one wanted */
static bool c_shown(int i)
{
    int k = modes[mode].row[i].kind;
    return i == c_wanted() || k == R_NUM || k == R_DATE || k == R_LIST;
}
static int c_step(int i, int d)
{
    int n = modes[mode].nrow;
    do i = (i + d + n) % n; while(!c_shown(i));
    return i;
}
static void c_number(double v, int sig, char *t, int size) { if(v) ev_num_text(v, sig, (char)0x87, t, size); else strcpy(t, "0"); }
/* two places, as money is written; a very large or small one as it is */
static void c_money(double v, char *t, int size)
{
    if(fabs(v) >= 1e9 || (v && fabs(v) < 0.005)) { c_number(v, 8, t, size); return; }
    snprintf(t, size, "%s%.2f", v < 0 ? "\x87" : "", fin_round(fabs(v), 2));
    char *p = strstr(t, ".00");
    if(p) *p = 0;
}
static void c_date(fdate_t d, char *t, int size)
{
    char a[8], b[8];
    if(!d.y) { strcpy(t, "0"); return; }
    lang_nth(a, sizeof a, "Wed Thu Fri Sat Sun Mon Tue", (int)(fin_day(d) % 7));
    lang_nth(b, sizeof b, "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", d.m - 1);
    snprintf(t, size, "%s %d %s %d", a, d.d, b, d.y);
}
static void c_value(frow_t const *r, char *t, int size)
{
    if(r->kind == R_LIST) snprintf(t, size, "%s%d", TR(LANG_ID(2590, "List")), cash_list + 1);
    else if(r->kind == R_DATE || r->kind == R_DRES) c_date(fin_d[r->v], t, size);
    else c_number(c_signed(r->v) ? fabs(fin_v[r->v]) : fin_v[r->v], 10, t, size);
}
static bool c_percent(int v) { return v == FV_I || v == FV_IRR || v == FV_EFF || v == FV_APR || v == FV_MRG || v == FV_YLD || v == FV_CPN; }

//--- the nine cards ---------------------------------------------------------------------------------

static void c_line(int x0, int y0, int x1, int y1, uint16_t c)      /* two pixels wide */
{
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    for(int i = 0; i <= n; i++) { int x = x0 + (x1 - x0) * i / n, y = y0 + (y1 - y0) * i / n; box(x, y, x + 1, y + 1, c); }
}
/* a picture for each, 22 x 19 */
static void c_pic(int k, int x, int y, uint16_t in)
{
    static uint8_t const bars[9][3] = { { 6, 10, 14 }, { 4, 9, 17 }, { 0 }, { 17, 10, 4 } };
    int b = y + 18;
    uint16_t c = OS_BLACK, a = in == OS_WHITE ? BLUE : OS_BLACK;     /* (blue on the lit card's fill is hard to read in some themes) */
    if(k < 4 && bars[k][0]) for(int i = 0; i < 3; i++) box(x + 8 * i, b - bars[k][i], x + 8 * i + 5, b, k ? a : c);
    if(k == 2) { box(x, y + 10, x + 22, y + 10, c); box(x + 1, y + 11, x + 5, b, RED); box(x + 9, y + 4, x + 13, y + 9, a); box(x + 17, y, x + 21, y + 9, a); }
    if(k == 4) {
        put(x - 2, y, OSF_MENU, a, "%");
        for(int i = 0; i < 2; i++) { int t = y + 6 + 7 * i; box(x + 13, t, x + 22, t + 1, c); c_line(i ? x + 13 : x + 18, i ? t : t - 3, i ? x + 16 : x + 21, i ? t + 3 : t, c); }
    }
    if(k == 5) { card_box(x, y + 4, x + 13, y + 17, 7, 2, c, in); card_box(x + 8, y + 1, x + 21, y + 14, 7, 2, a, in); box(x + 14, y + 5, x + 15, y + 10, a); }
    if(k == 6) { card_box(x + 1, y + 1, x + 21, b, 2, 1, c, in); box(x + 1, y + 2, x + 21, y + 6, a); for(int i = 0; i < 6; i++) box(x + 5 + i % 3 * 5, y + 9 + i / 3 * 4, x + 6 + i % 3 * 5, y + 10 + i / 3 * 4, c); }
    if(k == 7) { c_line(x + 2, y + 1, x + 8, y + 10, a); c_line(x + 8, y + 10, x + 20, y + 14, a); box(x, y, x, b, c); box(x, b, x + 21, b, c); }
    if(k == 8) { card_box(x + 1, y + 1, x + 21, b, 2, 1, c, in); box(x + 5, y + 5, x + 17, y + 5, c); box(x + 5, y + 8, x + 12, y + 8, c); card_box(x + 13, y + 10, x + 19, y + 16, 3, 1, a, a); }
}
static void c_list_draw(void)
{
    static char const *const h[] = { "EXE", "Open", "1-9", "Open that one", NULL };
    os_clear();
    status();
    card_head("Financial", NULL);
    for(int i = 0; i < FM_MODES; i++) {
        int x = at_mid_x(6 + i % 3 * 125), y = at_mid_y(27 + i / 3 * 48);
        bool on = i == lmode;
        card_frame(x, y, x + 121, y + 44, on, 23, FR_H - 1);
        card_number(x + 6, y + 6, i, OS_BLACK, on ? CARD_FILL : OS_WHITE, 23, FR_H - 1);
        c_pic(i, x + 50, y + 5, on ? CARD_FILL : OS_WHITE);
        card_say(x + 61, y + 29, OSF_SMALL, OS_BLACK, 1, c_name[i]);
    }
    card_say(at_mid_x(9), at_mid_y(172), OSF_MENU, OS_BLACK, 0, c_what[lmode]);
    card_hints(h);
}
static void c_open(int m)
{
    lmode = m;
    mode_to(m);
    tab = 1; srow = -2;
    c_typed = 0;
    /* (one memory for each letter: a loan is money got, whatever was saved before) */
    if(m == FM_AMT) { fin_v[FV_PV] = fabs(fin_v[FV_PV]); c_pays[FV_PV] = false; }
    else if(!fin_v[FV_PV]) c_pays[FV_PV] = true;
}
static void c_list(void)
{
    while(!go_home && !tab) {
        c_list_draw();
        dupdate();
        int k = key_wait(), n = card_key(k, FM_MODES);
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        keypad_mod_clear();
        if(n >= 0) os_key_last = K_EXE, c_open(n);       /* (as with EXE: its animation too) */
        else if(k == K_HOME || (k == K_BACK && os_from_search)) go_home = true;
        else if(k == K_UP) lmode = (lmode + 6) % 9;
        else if(k == K_DOWN) lmode = (lmode + 3) % 9;
        else if(k == K_LEFT) lmode = (lmode + 8) % 9;
        else if(k == K_RIGHT) lmode = (lmode + 1) % 9;
        else if(k == K_OK || k == K_EXE || k == K_NEXTTAB) c_open(lmode);
        else if(k == K_SETTINGS) {
            int c;
            uint8_t const *it = settings_items(SA_FIN, &c);
            settings_run(it, c, draw_list);
        }
    }
}

//--- the form ---------------------------------------------------------------------------------------

static bool c_typing_pay;
static char const *c_unit(frow_t const *r) { return r->kind != R_NUM ? NULL : c_percent(r->v) ? "%" : r->v == FV_PY || r->v == FV_CY ? "a year" : NULL; }
static void c_updown(int k) { (void)k; c_typing_pay = !c_typing_pay; }

#define C_ROWS 5
static void c_form_draw(void)
{
    fmode_t const *m = &modes[mode];
    int at = typing >= 0 ? typing : srow, list[14], n = 0, on = 0, want = c_wanted();
    for(int i = 0; i < m->nrow; i++) if(c_shown(i)) { if(i == at) on = n; list[n++] = i; }
    if(on < stop_) stop_ = on;
    if(on > stop_ + C_ROWS - 1) stop_ = on - C_ROWS + 1;
    if(stop_ > n - C_ROWS) stop_ = n > C_ROWS ? n - C_ROWS : 0;
    os_clear();
    status();
    card_head(c_name[mode], NULL);
    if(mode == FM_SI || mode == FM_DAYS || mode == FM_BOND) mark(at_right(344), set_v[SI_DAYS] ? MK_360 : MK_365);
    if(mode == FM_BOND) mark(at_right(306), set_v[SI_INTEREST] ? MK_SEMI : MK_ANNU);
    if(mode == FM_CMPD || mode == FM_AMT) mark(at_right(344), set_v[SI_PAYMENT] ? MK_END : MK_BGN);
    int R = at_right(n > C_ROWS ? 376 : 378), gap = 33 + FR_DB / C_ROWS;
    for(int k = 0; k < C_ROWS && stop_ + k < n; k++) {
        int i = list[stop_ + k], y = 25 + gap * k;
        frow_t const *r = &m->row[i];
        bool lit_ = i == at;
        char t[48], u[60];
        card_frame(5, y, R, y + 30, lit_, 23, FR_H - 1);
        bool sign = r->kind == R_NUM && c_signed(r->v);
        if(i == typing) {
            /* the number in the row, whole digits only; a long one has the row to itself */
            cursor_t const *c;
            expr_t const *e = conic_edit_line(&c);
            int w = 0, up, dn, from = 13 + os_text_width(OSF_MENU, c_row[mode][i]) + 8, tag = from - 1;
            char const *who = !sign ? NULL : c_typing_pay ? "you pay" : "you get";
            if(who) from += os_text_width(OSF_SMALL, who) + 9;
            if(!m2_empty(e)) m2_measure(e, &w, &up, &dn);
            if(from < 188) from = 188;
            if(w + 20 > R - 6 - from) from = 11;
            else {
                card_say(13, y + 7, OSF_MENU, OS_BLACK, 0, c_row[mode][i]);
                if(who) card_say(tag, y + 12, OSF_SMALL, OS_BLACK, 0, who);
            }
            card_box(from - 4, y + 3, R - 4, y + 27, 4, 1, OS_WHITE, OS_WHITE);
            card_field(from, y + 3, R - 6 - from, 24, e, c);
            continue;
        }
        int left = 13 + card_say(13, y + 7, OSF_MENU, OS_BLACK, 0, c_row[mode][i]) + 8, rx = R - 10;
        lang_last = true;
        char const *sym = i == want && r->kind != R_NUM ? m->item[item[mode]].text : r->label;
        put(left, y + 12, OSF_SMALL, OS_BLACK, sym);
        left += os_text_width(OSF_SMALL, sym) + 8;
        lang_last = false;
        if(i == want) {
            /* it is what the form works out */
            card_box(R - 114, y + 5, R - 7, y + 25, 6, 1, card_lit(), card_lit());
            card_say(R - 60, y + 7, OSF_MENU, card_lit_ink(), 1, "? Find this");
            continue;
        }
        c_value(r, t, sizeof t);
        if(sign) left += card_say(left, y + 12, OSF_SMALL, OS_BLACK, 0, c_pay(r->v) ? "you pay" : "you get") + 6;
        char const *unit = c_unit(r);
        snprintf(u, sizeof u, "%s%s%s", t, unit ? " " : "", unit ? unit : "");
        if(lit_ && (r->kind == R_DATE || r->kind == R_LIST)) { card_chevron(R - 14, y + 11, OS_BLACK, false); rx -= 10; }
        bool big = os_text_width(OSF_LARGE, u) <= rx - left;
        card_say(rx, y + (big ? 4 : 7), big ? OSF_LARGE : OSF_MENU, OS_BLACK, 2, u);
    }
    if(n > C_ROWS) thumb(25 + 163 * stop_ / n, 24 + 163 * (stop_ + C_ROWS) / n);
    static char const *const h_type[] = { "EXE", "Next", "BACK", "Leave it", "AC", "Clear", NULL },
        *const h_tpay[] = { "EXE", "Next", "UP", "Pay / get", "AC", "Clear", NULL },
        *const h_want[] = { "EXE", "Answer", "<>", "Find another", "TOOLS", "More", NULL },
        *const h_pay[] = { "EXE", "Next", "<>", "Pay / get", "~", "Answer", NULL },
        *const h_find[] = { "EXE", "Next", "VARIABLE", "Find this", "~", "Answer", NULL },
        *const h_date[] = { "EXE", "Change", "~", "Answer", "VARIABLE", "Find", NULL };
    frow_t const *r = &m->row[at < 0 ? 0 : at];
    card_hints(typing >= 0 ? r->kind == R_NUM && c_signed(r->v) ? h_tpay : h_type : at == want ? h_want : r->kind != R_NUM ? h_date : c_signed(r->v) ? h_pay : h_find);
}
static void c_draw(void);
static bool c_answer(void)
{
    if(!solve()) return false;
    c_btn = 0;
    tab = T_ANSWER;
    return true;
}
/* CRITDATAFIX: the first row the answer needs that is still 0 and wasn't typed as 0; -1: none. Rows it can do without aren't asked for */
static int c_missing(void)
{
    frow_t const *r = modes[mode].row;
    int want = c_wanted(), it = item[mode];
#define EMPTY(i) ((i) != want && !fin_v[r[i].v] && !(c_typed >> (i) & 1))
    if(mode == FM_CMPD) {
        if(EMPTY(0)) return 0;
        if(EMPTY(1)) return 1;
        /* money in and money out: finding n or I% takes two of the three */
        int have = 0, first = -1;
        for(int i = 2; i <= 4; i++) {
            if(i == want) continue;
            if(!EMPTY(i)) have++;
            else if(first < 0 || first == 3) first = i;     /* (a regular payment is asked for last) */
        }
        return have >= (want < 2 ? 2 : 1) ? -1 : first;
    }
    static uint16_t const need[FM_MODES] = { [FM_SI] = 7, [FM_CASH] = 0, [FM_AMT] = 0x3b, [FM_CNVT] = 7, [FM_COST] = 7, [FM_DEPR] = 5, [FM_BOND] = 0x38 };
    unsigned m = need[mode];
    if(mode == FM_DEPR && (it == 1 || it == 3)) m |= 2;     /* fixed percent, declining balance: the rate */
    if(mode == FM_DEPR && it == 4) m |= 8;
    if(mode == FM_BOND && it != 1) m &= it == 2 ? 8 : ~0x10u;       /* (the interest so far: the coupon alone) */
    if(mode == FM_DAYS && it) m |= 4;
    for(int i = 0; i < modes[mode].nrow; i++) if((m >> i & 1) && EMPTY(i)) return i;
#undef EMPTY
    return -1;
}
/* EXE on "? Find this" goes on to an empty row under it; from anywhere else, the row to fill is named */
static void c_ask(bool exe)
{
    int i = c_missing();
    if(i < 0) { c_answer(); return; }
    if(!exe || i < srow) popup_message("Fill in this row first:", c_row[mode][i], c_draw);
    srow = i;
}
static void c_find(int i) { item[mode] = (uint8_t)i; done = -1; }
static void c_form_edit(int first)
{
    int at = srow, v = modes[mode].row[at].v;
    double was = fin_v[v];
    bool pay = c_pay(v), sign = c_signed(v);
    if(sign && first < 0) fin_v[v] = fabs(was);         /* (edited as it is shown) */
    c_typing_pay = pay;
    conic_updown = sign ? c_updown : NULL;
    edit_row(first);
    conic_updown = NULL;
    pay = c_typing_pay;
    if(srow == at && at < modes[mode].nrow - 1) { fin_v[v] = was; return; }     /* (BACK) */
    c_typed |= 1u << at;
    if(sign && fin_v[v] < 0) pay = true;
    if(sign) { fin_v[v] = pay ? -fabs(fin_v[v]) : fin_v[v]; c_pays[v] = pay; if(!fin_v[v]) fin_v[v] = 0; }
    srow = at == c_step(0, -1) ? at : c_step(at, 1);
}
/* the list the amounts are in, in the row too */
static char const *c_list_ok(double v) { return v < 1 || v > 26 ? "Out of Domain" : v != floor(v) ? "Input value must be integer" : NULL; }
static void c_pick_list(int first)
{
    double v = cash_list + 1;
    typing = srow;
    conic_check = c_list_ok;
    conic_go_home = false;
    bool ok = conic_edit(&v, first, draw_setup);
    conic_check = NULL;
    typing = -1;
    if(conic_go_home) go_home = true;
    if(ok) { cash_list = (uint8_t)(v - 1); done = -1; srow = c_step(srow, 1); }
}
/* a date: day, month and year side by side (CRITDATAFIX: month first only where the Country says it is), the day of the week under them */
static void c_pick_date(int first)
{
    static char const *const name[3] = { "Month", "Day", "Year" }, *const h[] = { "EXE", "Next", "<>", "Move", "BACK", "Leave it", NULL },
        *const he[] = { "EXE", "Done", "<>", "Move", "BACK", "Leave it", NULL };
    fdate_t *d = &fin_d[modes[mode].row[srow].v];
    int const us = country_cur == CTRY_US, M = us ? 0 : 1, D = us ? 1 : 0;
    int v[3] = { us ? d->m : d->d, us ? d->d : d->m, d->y }, at = 0;
    bool fresh = true;                  /* (the next digit starts it again) */
    int k = first;
    while(1) {
        int n = k >= 0 && keypad_mod() != 2 && keypad_mod() != 3 ? card_key(k, 10) : -1;
        if(k == K_SHIFT || k == K_ALPHA) keypad_type(&(cursor_t){ NULL, 0 }, k);
        else if(k >= 0) keypad_mod_clear();
        if(n >= 0) { int g = (n + 1) % 10; if(fresh) v[at] = 0; if(v[at] < (at == 2 ? 1000 : 10)) v[at] = v[at] * 10 + g; fresh = false; }
        else if(k == K_AC) { v[at] = 0; fresh = false; }
        else if(k == K_DEL) { v[at] /= 10; fresh = false; }
        else if(k == K_LEFT || k == K_UP) { at = (at + 2) % 3; fresh = true; }
        else if(k == K_RIGHT || k == K_DOWN) { at = (at + 1) % 3; fresh = true; }
        else if(k == K_HOME) { go_home = true; return; }
        else if(k == K_BACK) return;
        fdate_t now = { (int16_t)v[2], (uint8_t)v[M], (uint8_t)v[D] };
        bool good = fin_date_ok(v[2], v[M], v[D]);
        if((k == K_EXE || k == K_OK) && first < -1) {
            if(at < 2) { at++; fresh = true; }
            else if(good) { *d = now; done = -1; srow = c_step(srow, 1); return; }
        }
        first = -2;
        os_clear();
        status();
        card_head(c_name[mode], NULL);
        card_say(12, 32, OSF_MENU, OS_BLACK, 0, c_row[mode][srow]);
        for(int i = 0, x = 12; i < 3; i++) {
            int w = i == 2 ? 96 : 62;
            char t[8] = "";
            if(v[i]) snprintf(t, sizeof t, "%d", v[i]);
            card_say(x + 4, 60, OSF_MENU, OS_BLACK, 0, name[i == M ? 0 : i == D ? 1 : 2]);
            card_frame(x, 80, x + w, 111, i == at, 23, FR_H - 1);
            put(x + 10, 84, OSF_MATH, OS_BLACK, t);
            if(i == at) card_cursor(x + 11 + os_text_width(OSF_MATH, t), 85, 18);
            x += w + 12;
        }
        char t[48];
        if(good) c_date(now, t, sizeof t);
        card_say(12, 126, OSF_MENU, OS_BLACK, 0, good ? t : "There is no such date");
        card_hints(at == 2 ? he : h);
        dupdate();
        k = key_wait();
    }
}
static void c_form(void)
{
    while(!go_home && tab == 1) {
        fmode_t const *m = &modes[mode];
        if(srow < 0 || srow >= m->nrow || !c_shown(srow)) srow = c_step(m->nrow - 1, 1);
        c_form_draw();
        dupdate();
        frow_t const *r = &m->row[srow];
        int want = c_wanted(), v = r->v;
        bool num = r->kind == R_NUM && srow != want;
        if(num) clip_offer_num(fin_v[v]);
        int k = key_wait();
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(k != K_VARIABLE && num && (field_popup_key(k) || eq_types_something(k))) { c_form_edit(k); continue; }
        keypad_mod_clear();
        bool ok = k == K_OK || k == K_EXE, digit = card_key(k, 10) >= 0, lr = k == K_LEFT || k == K_RIGHT;
        if(k == K_HOME) go_home = true;
        else if(k == K_UP) srow = c_step(srow, -1);
        else if(k == K_DOWN) srow = c_step(srow, 1);
        else if(k == K_PGUP) srow = c_step(m->nrow - 1, 1);
        else if(k == K_PGDOWN) srow = c_step(0, -1);
        else if(k == K_BACK && door && os_from_search) go_home = true;
        else if(k == K_BACK || k == K_PREVTAB) { tab = 0; lmode = mode; door = false; }
        else if(k == K_NEXTTAB || (ok && srow == want)) c_ask(ok);
        else if(k == K_TOOLS) { int was = mode; tools(); if(mode != was) srow = -2, c_typed = 0; }
        else if(k == K_SETTINGS) {
            int n;
            uint8_t const *it = settings_items(SA_FIN, &n);
            settings_run(it, n, draw_setup);
            done = -1;
        }
        else if(k == K_VARIABLE || (lr && srow == want)) {
            /* this row, if it can be found; else the next thing that can */
            int to = (item[mode] + (k == K_LEFT ? m->nitem - 1 : 1)) % m->nitem;
            for(int i = 0; i < m->nitem && srow != want; i++) if(m->item[i].row == srow) to = i;
            c_find(to);
            srow = c_wanted();
        }
        else if(num && lr && c_signed(v)) { c_pays[v] = !c_pay(v); if(fin_v[v]) fin_v[v] = -fin_v[v]; done = -1; }
        else if(num && (ok || k == K_RIGHT)) c_form_edit(-1);
        else if(r->kind == R_DATE && srow != want && (ok || k == K_RIGHT || digit)) c_pick_date(digit ? k : -1);
        else if(r->kind == R_LIST && srow != want && (ok || k == K_RIGHT || digit)) c_pick_list(digit ? k : -1);
    }
}

//--- the answer -------------------------------------------------------------------------------------

enum { B_WORK, B_BARS, B_GRAPH, B_CHANGE };
static double c_rate(void) { return pow(1 + fin_v[FV_I] / 100 / fin_v[FV_CY], fin_v[FV_CY] / fin_v[FV_PY]) - 1; }
/* savings: money goes in at the start or at each payment, and none comes out before the end */
static bool c_savings(void)
{
    return mode == FM_CMPD && fin_v[FV_n] >= 1 && fin_v[FV_PV] <= 0 && fin_v[FV_PMT] <= 0 && fin_v[FV_FV] > 0 && c_rate() >= 0;
}
static int c_buttons(int *b)
{
    int n = 0;
    if(fin_can_work(mode, item[mode])) b[n++] = B_WORK;
    if(c_savings()) b[n++] = B_BARS;
    else if(has_graph(mode) && !(mode == FM_DEPR && item[mode] == 4)) b[n++] = B_GRAPH;
    b[n++] = B_CHANGE;
    return n;
}
/* a result with "you pay" or "you get" before it, right-aligned */
static void c_line_of(int y, int i)
{
    frow_t const *r = &modes[mode].row[i];
    char t[48], u[80];
    c_value(r, t, sizeof t);
    snprintf(u, sizeof u, "%s%s", t, c_percent(r->v) && r->kind <= R_RES ? " %" : "");
    card_say(14, y, OSF_MENU, OS_BLACK, 0, c_row[mode][i]);
    card_say(at_right(370), y, OSF_MENU, BLUE, 2, u);
}
static void c_answer_draw(void)
{
    fmode_t const *m = &modes[mode];
    int w = c_wanted(), y = 116;
    frow_t const *r = &m->row[w];
    char t[64], u[100];
    os_clear();
    status();
    card_head(c_name[mode], NULL);
    int R = at_right(377), M = (6 + R) / 2;
    card_box(6, 28, R, 110, 7, 3, OS_BLACK, CARD_FILL);
    card_say(18, 35, OSF_MENU, OS_BLACK, 0, mode == FM_DEPR && item[mode] < 4 ? m->item[item[mode]].name : c_row[mode][w]);
    bool date = r->kind == R_DRES, pc = !date && c_percent(r->v), sign = !date && c_signed(r->v) && fin_v[r->v];
    if(sign && !(mode == FM_AMT && item[mode] == 0)) card_say(R - 11, 35, OSF_MENU, OS_BLACK, 2, c_pay(r->v) ? "you pay" : "you get");
    if(date) c_value(r, t, sizeof t);
    else {
        double v = sign ? fabs(fin_v[r->v]) : fin_v[r->v];
        bool plain = pc || r->v == FV_n || r->v == FV_DD || r->v == FV_PBP || r->v == FV_J;
        if(plain) c_number(v, 6, t, sizeof t - 2); else c_money(v, t, sizeof t - 2);
        if(pc) strcat(t, "%");
    }
    /* (drawn twice, one apart: bold) */
    for(int b = 0; b < 2; b++) card_say(M + b, 56, OSF_MATH, OS_BLACK, 1, t);
    if(!date) {
        c_number(fin_v[r->v], 10, u, 40);
        snprintf(t, sizeof t, "%s = %s", r->kind == R_NUM || mode == FM_DEPR ? r->label : m->item[item[mode]].text, u);
        lang_last = true;
        put(M - os_text_width(OSF_MENU, t) / 2, 86, OSF_MENU, OS_BLACK, t);
        lang_last = false;
    }
    if(mode == FM_CMPD) {
        /* what is left when all that is paid is taken from all that is got */
        double n = fin_v[FV_n], net = fin_v[FV_PV] + n * fin_v[FV_PMT] + fin_v[FV_FV];
        char a[24], b[24];
        c_number(n, 6, a, sizeof a);
        c_number(fin_v[FV_I], 6, b, sizeof b);
        double py = fin_v[FV_PY];
        char yr[24];
        c_number(py ? n / py : 0, 4, yr, sizeof yr);
        snprintf(t, sizeof t, "At %s%% a year for %s year%s", b, yr, !strcmp(yr, "1") ? "" : "s");
        card_say(14, y, OSF_MENU, OS_BLACK, 0, t);
        c_money(fabs(net), a, sizeof a);
        int x = 14 + card_say(14, y + 20, OSF_MENU, OS_BLACK, 0, net < 0 ? "you pay " : "you get ");
        x += card_say(x, y + 20, OSF_MENU, BLUE, 0, a);
        card_say(x, y + 20, OSF_MENU, OS_BLACK, 0, net < 0 ? " more than you get" : " more than you pay");
    }
    else if(mode == FM_DEPR && item[mode] == 0) { c_line_of(y, 10); c_line_of(y + 20, 11); }
    else if(mode == FM_DAYS) { c_line_of(y, 0); c_line_of(y + 20, item[mode] ? 2 : 1); }
    else if(mode == FM_AMT) {
        int i = item[mode], a = (int)fin_v[FV_PM1], z = (int)fin_v[FV_PM2];
        if(i == 0) snprintf(t, sizeof t, "After payment %d", z);
        else if(i < 3) snprintf(t, sizeof t, "In payment %d", a);
        else snprintf(t, sizeof t, "From payment %d to payment %d", a, z);
        card_say(14, y, OSF_MENU, OS_BLACK, 0, t);
    }
    else {
        /* the numbers it came from, the first that fit in two lines */
        u[0] = 0;
        for(int i = 0; i < m->nrow; i++) {
            frow_t const *q = &m->row[i];
            if(i == w || q->kind != R_NUM || !fin_v[q->v]) continue;
            char one[64];
            c_value(q, t, 24);
            snprintf(one, sizeof one, "%s %s%s", TR(c_row[mode][i]), t, c_percent(q->v) ? "%" : "");
            card_say(14, y, OSF_MENU, OS_BLACK, 0, one);
            y += 20;
            if(y > 136) break;
        }
    }
    static char const *const name[4] = { "Working", "Graph", "Graph", "Change" };
    int b[4], n = c_buttons(b);
    if(c_btn >= n) c_btn = 0;
    for(int i = 0; i < n; i++) {
        int x = at_mid_x(192 - (125 * n - 4) / 2 + 125 * i), Y = at_bottom(161);
        bool on = i == c_btn;
        card_frame(x, Y, x + 120, Y + 26, on, 23, FR_H - 1);
        char const *s = b[i] == B_GRAPH && mode == FM_DEPR ? "Table" : name[b[i]];
        int nw = popup_num_dx() ? 0 : 19, X = x + (121 - nw - os_text_width(OSF_MENU, s)) / 2;
        card_number(X, Y + 6, i, OS_BLACK, on ? CARD_FILL : OS_WHITE, 23, FR_H - 1);
        card_say(X + nw, Y + 5, OSF_MENU, OS_BLACK, 0, s);
    }
    static char const *const h[] = { "EXE", "Open", "<>", "Choose", "BACK", "Numbers", NULL };
    card_hints(h);
}
static void c_answer_tab(void)
{
    while(!go_home && tab == T_ANSWER) {
        int b[4], n = c_buttons(b);
        c_answer_draw();
        dupdate();
        fmode_t const *m = &modes[mode];
        if(m->row[c_wanted()].kind <= R_RES) clip_offer_num(fin_v[m->row[c_wanted()].v]);
        int k = key_wait(), pick = card_key(k, n), was = mode;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        keypad_mod_clear();
        if(k == K_OK || k == K_EXE) pick = c_btn;
        if(k == K_NEXTTAB) { for(int i = 0; i < n; i++) if(b[i] == B_BARS || b[i] == B_GRAPH) pick = i; }
        if(pick >= 0) {
            c_btn = pick;
            if(b[pick] == B_WORK) show_work();
            else if(b[pick] == B_CHANGE) tab = 1;
            else if(b[pick] == B_BARS) { c_bar = 99; tab = T_BARS; }
            else if(scale()) { tab = mode == FM_DEPR ? 2 : 3; trow = tcol = ttop = 0; }
        }
        else if(k == K_HOME) go_home = true;
        else if(k == K_LEFT) c_btn = (c_btn + n - 1) % n;
        else if(k == K_RIGHT) c_btn = (c_btn + 1) % n;
        else if(k == K_BACK || k == K_PREVTAB) tab = 1;
        else if(k == K_TOOLS) tools();
        else if(k == K_SETTINGS) {
            int c;
            uint8_t const *it = settings_items(SA_FIN, &c);
            settings_run(it, c, draw_setup);
            done = -1;
        }
        if(done != mode || mode != was) { tab = tab == T_ANSWER ? 1 : tab; if(mode != was) srow = -2, c_typed = 0; }
    }
}

//--- the money, year by year ------------------------------------------------------------------------

/* after k payments: what there is; what was put in */
static double c_after(double k, double *in)
{
    double i = c_rate(), g = pow(1 + i, k), pv = -fin_v[FV_PV], pmt = -fin_v[FV_PMT];
    *in = pv + k * pmt;
    return pv * g + (i ? pmt * (g - 1) / i * (fin_begin ? 1 + i : 1) : k * pmt);
}
static void c_bars_draw(void)
{
    /* a bar a year, or as many as fit with the last at the end */
    double n = fin_v[FV_n], py = fin_v[FV_PY], in, top, years = n / py;
    bool yearly = years >= 2;
    double units = yearly ? years : n;
    int nb = units > 10 ? 10 : (int)ceil(units);
    if(c_bar > nb) c_bar = nb;
    top = c_after(n, &in);
    if(in > top) top = in;
    int x0 = 10, x1 = at_right(373), y0 = 72, y1 = at_bottom(172), w = (x1 - x0) / (nb + 1);
    char t[64], a[24], b[24];
    os_clear();
    status();
    double at_c = units * c_bar / nb;
    c_number(at_c, 4, a, sizeof a);
    double v = c_after(yearly ? at_c * py : at_c, &in);
    c_money(v, b, sizeof b);
    snprintf(t, sizeof t, "After %s %s%s: %s", a, yearly ? "year" : "payment", !strcmp(a, "1") ? "" : "s", b);
    card_head(t, NULL);
    c_money(in, a, sizeof a);
    c_money(v - in, b, sizeof b);
    box(14, 33, 23, 42, CARD_EDGE);
    int x = 28 + card_say(28, 29, OSF_MENU, OS_BLACK, 0, "Paid in ");
    x += card_say(x, 29, OSF_MENU, OS_BLACK, 0, a) + 16;
    box(x, 33, x + 9, 42, BLUE);
    x += 14 + card_say(x + 14, 29, OSF_MENU, OS_BLACK, 0, "Interest ");
    card_say(x, 29, OSF_MENU, BLUE, 0, b);
    for(int i = 0; i <= nb; i++) {
        double u = units * i / nb, V = c_after(yearly ? u * py : u, &in);
        int h = (int)((y1 - y0) * V / top + .5), p = (int)((y1 - y0) * in / top + .5), X = x0 + i * w + 3, E = X + w - 7;
        if(i == c_bar) card_box(X - 3, y1 - h - 16, E + 3, at_bottom(188), 4, 1, OS_BLACK, OS_WHITE);
        if(p > 0) box(X, y1 - p, E, y1 - 1, CARD_EDGE);
        if(h > p) box(X, y1 - h, E, y1 - p - 1, BLUE);
        c_number(u, 3, t, sizeof t);
        card_say((X + E) / 2 + 1, y1 + 3, OSF_SMALL, OS_BLACK, 1, t);
        snprintf(t, sizeof t, "%.0f", fin_round(V, 0));
        if(V < 1e6 && (nb <= 6 || i == c_bar) && os_text_width(OSF_SMALL, t) <= w) card_say((X + E) / 2 + 1, y1 - h - 13, OSF_SMALL, OS_BLACK, 1, t);
    }
    box(x0, y1, x1, y1, OS_BLACK);
    static char const *const h[] = { "<>", "Year", "BACK", "Answer", "~", "Money in and out", NULL };
    card_hints(h);
}
static void c_bars_tab(void)
{
    while(!go_home && tab == T_BARS) {
        c_bars_draw();
        dupdate();
        int k = key_wait();
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        keypad_mod_clear();
        if(k == K_HOME) go_home = true;
        else if(k == K_LEFT) { if(c_bar) c_bar--; }
        else if(k == K_RIGHT) c_bar++;                  /* (cut to the last when drawn) */
        else if(k == K_BACK || k == K_PREVTAB) tab = T_ANSWER;
        else if(k == K_NEXTTAB && scale()) tab = 3;
    }
}

/* what is behind a popup, an error, a value being typed */
static void c_draw(void) { if(tab == T_ANSWER) c_answer_draw(); else if(tab == T_BARS) c_bars_draw(); else c_form_draw(); }
static void c_run(void)
{
    if(tab == 0) c_list();
    else if(tab == 1) c_form();
    else if(tab == T_ANSWER) c_answer_tab();
    else c_bars_tab();
}
