// Copyright 2014 Paul Sokolovsky.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

#include "re1.5.h"

// Matches: DSWdsw
#define MATCH_NAMED_CLASS_CHAR(c) (((c) | 0x20) == 'd' || ((c) | 0x24) == 'w')

#define INSERT_CODE(at, num, pc) \
    ((code ? memmove(code + at + num, code + at, pc - at) : 0), pc += num)
// (CG100+: a jump's distance has two bytes, high first: with one a longer pattern was "too complex")
#define REL(at, to) ((to) - (at) - 3)
#define EMIT(at, byte) (code ? (code[at] = byte) : (at))
#define EMIT_CHECKED(at, byte) (_emit_checked(at, code, byte, &err))
#define EMIT_JUMP(at, op, to) (_emit_jump(at, code, op, REL(at, to), &err))
#define PC (prog->bytelen)
#define PC_MAX 20000    // (CG100+: what a jump can reach, and a count of counts of counts ends)

static void _emit_checked(int at, char *code, int val, bool *err) {
    *err |= val != (int8_t)val;
    if (code) {
        code[at] = val;
    }
}

static void _emit_jump(int at, char *code, int op, int val, bool *err) {
    *err |= val != (int16_t)val;
    if (code) {
        code[at] = op;
        code[at + 1] = val >> 8;
        code[at + 2] = val;
    }
}

// (CG100+: x{n} x{n,} x{n,m} x{,m}, as Python's. Its last character's place, NULL: these are no counts, only characters. hi -1: no end)
static const char *_counts(const char *re, int *lo, int *hi) {
    int v[2] = { 0, -1 }, i = 0;
    bool any = false;
    for (re++; *re != '}'; re++) {
        if (*re >= '0' && *re <= '9') {
            v[i] = (v[i] < 0 ? 0 : v[i] > PC_MAX ? PC_MAX : v[i]) * 10 + *re - '0';
            any = true;
        } else if (*re == ',' && i == 0) {
            i = 1;
        } else {
            return NULL;
        }
    }
    *lo = v[0];
    *hi = i ? v[1] : v[0];
    return any || i ? re : NULL;
}

static const char *_compilecode(const char *re, ByteProg *prog, int sizecode)
{
    char *code = sizecode ? NULL : prog->insts;
    bool err = false;
    int start = PC;
    int term = PC;
    int alt_label = 0;

    re1_5_stack_chk();

    for (; *re && *re != ')'; re++) {
        switch (*re) {
        case '\\':
            re++;
            if (!*re) return NULL; // Trailing backslash
            if (MATCH_NAMED_CLASS_CHAR(*re)) {
                term = PC;
                EMIT(PC++, NamedClass);
                EMIT(PC++, *re);
                prog->len++;
                break;
            }
            MP_FALLTHROUGH
        default:
        character:
            term = PC;
            EMIT(PC++, Char);
            EMIT(PC++, *re);
            prog->len++;
            break;
        case '.':
            term = PC;
            EMIT(PC++, Any);
            prog->len++;
            break;
        case '[': {
            int cnt;
            term = PC;
            re++;
            if (*re == '^') {
                EMIT(PC++, ClassNot);
                re++;
            } else {
                EMIT(PC++, Class);
            }
            PC++; // Skip # of pair byte
            prog->len++;
            for (cnt = 0; *re != ']'; re++, cnt++) {
                char c = *re;
                if (c == '\\') {
                    ++re;
                    c = *re;
                    if (MATCH_NAMED_CLASS_CHAR(c)) {
                        c = RE15_CLASS_NAMED_CLASS_INDICATOR;
                        goto emit_char_pair;
                    }
                }
                if (!c) return NULL;
                if (re[1] == '-' && re[2] != ']') {
                    re += 2;
                }
            emit_char_pair:
                EMIT(PC++, c);
                EMIT(PC++, *re);
            }
            EMIT_CHECKED(term + 1, cnt);
            break;
        }
        case '(': {
            term = PC;
            int sub = 0;
            int capture = re[1] != '?' || re[2] != ':';

            if (capture) {
                sub = ++prog->sub;
                EMIT(PC++, Save);
                EMIT_CHECKED(PC++, 2 * sub);
                prog->len++;
            } else {
                    re += 2;
            }

            re = _compilecode(re + 1, prog, sizecode);
            if (re == NULL || *re != ')') return NULL; // error, or no matching paren

            if (capture) {
                EMIT(PC++, Save);
                EMIT_CHECKED(PC++, 2 * sub + 1);
                prog->len++;
            }

            break;
        }
        case '?':
        case '*':
        case '+':
        case '{': {
            // (CG100+: all of them are lo to hi times: the code of what is repeated is copied, a Split before each that may be left out)
            int lo = *re == '+', hi = *re == '?' ? 1 : -1;
            if (*re == '{') {
                const char *last = _counts(re, &lo, &hi);
                if (!last) goto character;
                if (hi >= 0 && hi < lo) return NULL;
                re = last;
            }
            if (PC == term) return NULL; // nothing to repeat
            int skip = Split, again = RSplit, len = PC - term;
            if (re[1] == '?') {
                skip = RSplit;
                again = Split;
                re++;
            }
            int from = term;    // the code to copy
            if (lo == 0 && hi == 0) {
                PC = term;
            } else if (lo == 0 && hi < 0) {
                INSERT_CODE(term, 3, PC);
                EMIT_JUMP(PC, Jmp, term);
                PC += 3;
                EMIT_JUMP(term, skip, PC);
            } else {
                int more = hi < 0 ? 0 : hi - lo, first = PC;
                if (lo == 0) {
                    INSERT_CODE(term, 3, PC);
                    first = term;
                    from = term + 3;
                    more--;
                }
                if (len * (lo + more) > PC_MAX || lo + more > PC_MAX) return NULL;
                for (int i = 1; i < lo; i++, PC += len) {
                    if (code) memcpy(code + PC, code + from, len);
                }
                if (lo) first = PC;
                if (hi < 0) {
                    EMIT_JUMP(PC, again, PC - len);
                    PC += 3;
                }
                for (int i = 0; i < more; i++, PC += len + 3) {
                    if (code) memcpy(code + PC + 3, code + from, len);
                }
                for (int at = first; hi >= 0 && at < PC; at += len + 3) {
                    EMIT_JUMP(at, skip, PC);
                }
            }
            if (PC > PC_MAX) return NULL;
            term = PC;
            break;
        }
        case '|':
            if (alt_label) {
                EMIT_JUMP(alt_label, Jmp, PC);
            }
            INSERT_CODE(start, 3, PC);
            alt_label = PC;
            PC += 3;
            EMIT_JUMP(start, Split, PC);
            prog->len += 2;
            term = PC;
            break;
        case '^':
            EMIT(PC++, Bol);
            prog->len++;
            term = PC;
            break;
        case '$':
            EMIT(PC++, Eol);
            prog->len++;
            term = PC;
            break;
        }
    }

    if (alt_label) {
        EMIT_JUMP(alt_label, Jmp, PC);
    }
    return err ? NULL : re;
}

int re1_5_sizecode(const char *re)
{
    ByteProg dummyprog = {
         // Save 0, Save 1, Match; more bytes for "search" (vs "match") prefix code
        .bytelen = 5 + NON_ANCHORED_PREFIX
    };

    if (_compilecode(re, &dummyprog, /*sizecode*/1) == NULL) return -1;

    return dummyprog.bytelen;
}

int re1_5_compilecode(ByteProg *prog, const char *re)
{
    prog->len = 0;
    prog->bytelen = 0;
    prog->sub = 0;

    // Add code to implement non-anchored operation ("search"),
    // for anchored operation ("match"), this code will be just skipped.
    // TODO: Implement search in much more efficient manner
    prog->insts[prog->bytelen++] = RSplit;
    prog->insts[prog->bytelen++] = 0;
    prog->insts[prog->bytelen++] = 4;
    prog->insts[prog->bytelen++] = Any;
    prog->insts[prog->bytelen++] = Jmp;
    prog->insts[prog->bytelen++] = -1;
    prog->insts[prog->bytelen++] = -7;
    prog->len += 3;

    prog->insts[prog->bytelen++] = Save;
    prog->insts[prog->bytelen++] = 0;
    prog->len++;

    re = _compilecode(re, prog, /*sizecode*/0);
    if (re == NULL || *re) return 1;

    prog->insts[prog->bytelen++] = Save;
    prog->insts[prog->bytelen++] = 1;
    prog->len++;

    prog->insts[prog->bytelen++] = Match;
    prog->len++;

    return 0;
}

#if 0
int main(int argc, char *argv[])
{
    int pc = 0;
    ByteProg *code = re1_5_compilecode(argv[1]);
    re1_5_dumpcode(code);
}
#endif
