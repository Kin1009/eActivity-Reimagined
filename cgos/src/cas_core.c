/* V200CORE: what the core keeps of the symbolic maths, whose own files (cas*.c but this and eqroots.c) are a part (parts.h): which
   lines are its business, Ans while it is closed, and whether it can be opened. A plain sum never opens it */
#include "cas.h"
#include "parts.h"
#include "eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* For the exact forms the core adds to an answer or a graph's readout: false, and no message, where the part isn't there
   (the answer stays the decimal) */
bool cas_here(void) { return PART_QUIET(cas) && cas_init(0, 0, 0); }

/* the arena back to the heap (220,000 bytes); the next cas_init makes it again. No cx is good after it. (Here: HOME asks each time, and
   that must not open the part) */
void cas_free(void)
{
    if(!cas_nodes) return;
    free(cas_nodes); free(cas_kids); free(cas_nums);
    cas_nodes = NULL; cas_kids = NULL; cas_nums = NULL;
    cas_gen++;
}

/* NOV1FIX3: the line is a CG+ command (its arguments read in printed notation, calc.c) */
bool cas_is_command(char const *ascii)
{
    part_kept_t const *k = PART_KEPT(cas_cmds);
    for(int i = 0; i < k->n; i++) if(!strncmp(ascii, k->text[i], strlen(k->text[i]))) return true;
    return false;
}

/* what cas_cmd.c knows of the line it read last: a plain line after it clears it */
extern bool cas_typed_logs, cas_work_ascending, cas_work_posfirst;
extern int cas_work_recip;

bool cas_line(char const *ascii, struct expr *out, int *code)
{
    if(cas_is_command(ascii) || !strncmp(ascii, "giac(", 5) || (cas_ans_symbolic() && strstr(ascii, "Ans"))) {
        if(PART_QUIET(cas)) return cas_line_run(ascii, out, code);
        static char why[80];
        if(PART_STATE(cas) == PART_DAMAGED) snprintf(why, sizeof why, "A-level Maths is damaged:\n%s", PART_REPAIR);
        else snprintf(why, sizeof why, "Can't open A-level Maths:\n%s", PART_WHY(cas));
        *code = EV_MATH;
        ev_reason = why;
        cas_reason_show = true;
        return true;
    }
    cas_typed_logs = cas_work_ascending = cas_work_posfirst = false;
    cas_work_recip = 0;
    cas_show_logb = false;
    cas_note[0] = 0;
    cas_area_note[0] = cas_area_note_dec[0] = 0;
    cas_area_n = 0;
    cas_last = 0;
    cas_work_reset();
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    cas_reason_show = false;
    return false;
}

/* SAVE1: the symbolic Ans in CG100P.VAR (vars.c calls these). The bytes are
   cas_ans_buf's, a number's p and q little-endian; a restore walks them first
   (types, operand counts, sizes, depth) and keeps nothing it cannot read whole. */
static int64_t ans_i64(uint8_t const *b) { uint64_t v = 0; for(int k = 7; k >= 0; k--) v = v << 8 | b[k]; return (int64_t)v; }

/* power: the operand is an exponent (kept small: the display works out degrees in int) */
static int ans_check_in(uint8_t const *b, int len, int at, int depth, bool power)
{
    if(depth > 60 || at < 0 || at + 4 > len) return -1;
    int t = b[at], sub = b[at + 1], n = b[at + 2] | b[at + 3] << 8;
    at += 4;
    if(t == C_NUM || t == C_FLT) {
        if(at + 16 > len) return -1;
        if(t == C_NUM) {
            int64_t p = ans_i64(b + at), q = ans_i64(b + at + 8), lim = power ? 1000 : (int64_t)1 << 53;
            if(q <= 0 || p > lim || p < -lim || q > lim) return -1;
        }
        else if(power) return -1;
        return at + 16;
    }
    if(t == C_SYM) return n == 0 && sub < S_COUNT ? at : -1;
    if(t > C_LIST || n > 64 || (t == C_FN && (n != 1 || sub >= F_COUNT)) || (t == C_POW && n != 2)
       || (t == C_REL && (n != 2 || sub > R_NE)) || ((t == C_MUL || t == C_ADD) && n < 1)) return -1;
    for(int i = 0; i < n && at >= 0; i++) at = ans_check_in(b, len, at, depth + 1, t == C_POW && i == 1);
    return at;
}
static int ans_check(uint8_t const *b, int len, int at, int depth) { return ans_check_in(b, len, at, depth, false); }

/* this machine's numbers to little-endian or back (the same reversal) */
static void ans_order(uint8_t *b, int len, int at)
{
    uint16_t one = 1;
    if(*(uint8_t *)&one == 1) return;
    while(at >= 0 && at + 4 <= len) {
        int t = b[at];
        at += 4;
        if(t == C_NUM || t == C_FLT) {
            for(int h = 0; h < 16; h += 8)
                for(int k = 0; k < 4; k++) { uint8_t x = b[at + h + k]; b[at + h + k] = b[at + h + 7 - k]; b[at + h + 7 - k] = x; }
            at += 16;
        }
    }
}

int cas_ans_export(uint8_t *out, int size)
{
    if(cas_ans_len <= 0 || cas_ans_len > size) return 0;
    memcpy(out, cas_ans_buf, cas_ans_len);
    ans_order(out, cas_ans_len, 0);
    return cas_ans_len;
}

void cas_ans_import(uint8_t const *d, int n)
{
    if(n <= 0 || n > (int)sizeof cas_ans_buf || ans_check(d, n, 0, 0) != n) return;     /* checked as stored (little-endian) */
    memcpy(cas_ans_buf, d, n);
    ans_order(cas_ans_buf, n, 0);
    cas_ans_len = n;
}

/* V200STOP: Ans as it is now is kept, until the next cas_ans_keep(); cas_ans_back(): it is that again (a stopped line) */
static uint8_t *ans_was;
static int ans_was_len = -1;
void cas_ans_keep(void)
{
    free(ans_was);
    ans_was = cas_ans_len > 0 ? malloc(cas_ans_len) : NULL;
    ans_was_len = cas_ans_len > 0 && !ans_was ? -2 : cas_ans_len;
    if(ans_was) memcpy(ans_was, cas_ans_buf, cas_ans_len);
}
void cas_ans_back(void)
{
    cas_ans_len = ans_was_len;
    if(ans_was) memcpy(cas_ans_buf, ans_was, cas_ans_len);
}
