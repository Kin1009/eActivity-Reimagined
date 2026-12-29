/* CG100+: Computer Science > Binary and Files, and Base-N > TOOLS: AQA A-level 7517, section 4.5 (BASEN1, V200CS). The screens
   are cs.c's. With SIM_VANILLA (the plain OS) Base-N's TOOLS does nothing.

   Each tool gives the answer first, then the Working an exam answer shows (place values, flipped bits, carries, the moved
   binary point...), rows of bits lined up column for column. A tool that cannot do what was typed says so plainly. */
#include "cs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define N_(x) (int)(sizeof x / sizeof *x)

/* the tools' numbers are SIM_BNTOOL's: new ones at the end */
enum { T_CONVERT, T_ARITH, T_FLOAT, T_FIXED, T_SHIFT, T_SIZE, T_CHECK, T_CHAR, T_BITS };

static cs_field_t const f_convert[] = {
    { "Number=", CF_TEXT, NULL, "" },
    { "Typed In", CF_CHOICE, "Denary|Binary|Hexadecimal", "0" },
    { "Bits=", CF_NUM, NULL, "8" },
    { "Binary Is", CF_CHOICE, "Two's Complement|Unsigned|Sign and Magnitude", "0" },
};
static cs_field_t const f_arith[] = {
    { "A=", CF_TEXT, NULL, "" },
    { "Do", CF_CHOICE, "A + B|A - B|A \xa9 B", "0" },
    { "B=", CF_TEXT, NULL, "" },
    { "Numbers", CF_CHOICE, "Unsigned|Two's Complement", "0" },
    { "Bits=", CF_NUM, NULL, "" },
    { "Typed In", CF_CHOICE, "Binary|Denary", "0" },
};
static cs_field_t const f_float[] = {
    { "Do", CF_CHOICE, "Binary to Denary|Denary to Binary|Normalise|Largest and Smallest|Absolute, Relative Error", "0" },
    { "Mantissa=", CF_TEXT, NULL, "" },
    { "Exponent=", CF_TEXT, NULL, "" },
    { "Number=", CF_TEXT, NULL, "" },
    { "Mantissa Bits=", CF_NUM, NULL, "8" },
    { "Exponent Bits=", CF_NUM, NULL, "4" },
    { "Stored As=", CF_TEXT, NULL, "" },
};
static cs_field_t const f_fixed[] = {
    { "Do", CF_CHOICE, "Binary to Denary|Denary to Binary", "0" },
    { "Number=", CF_TEXT, NULL, "" },
    { "Bits=", CF_NUM, NULL, "8" },
    { "After Point=", CF_NUM, NULL, "4" },
    { "Binary Is", CF_CHOICE, "Unsigned|Two's Complement", "0" },
};
static cs_field_t const f_shift[] = {
    { "Value=", CF_TEXT, NULL, "" },
    { "Do", CF_CHOICE, "Logical Shift Left|Logical Shift Right|Arithmetic Shift Left|Arithmetic Shift Right|"
        "Circular Shift Left|Circular Shift Right|AND Mask|OR Mask|XOR Mask", "1" },
    { "Places=", CF_NUM, NULL, "1" },
    { "Mask=", CF_TEXT, NULL, "" },
};
static cs_field_t const f_size[] = {
    { "Find", CF_CHOICE, "Sound File Size|Image File Size|Convert Units|Seconds of Sound|Sample Rate|Sample Resolution|Colours in an Image|"
        "Image Size from Colours", "0" },
    { "", CF_NUM, NULL, "" },
    { "", CF_NUM, NULL, "" },
    { "", CF_NUM, NULL, "" },
    { "Unit", CF_CHOICE, "bits|bytes|kB|KiB|MB|MiB|GB|GiB|TB|TiB", "1" },
};
static cs_field_t const f_check[] = {
    { "Find", CF_CHOICE, "Parity Bit|Majority Vote|Denary to BCD|BCD to Denary|ISBN-13 Check Digit|ISBN-10 Check Digit|Checksum", "0" },
    { "", CF_WORD, NULL, "" },
    { "Parity", CF_CHOICE, "Even|Odd", "0" },
    { "Divide By=", CF_NUM, NULL, "256" },
    { "Received=", CF_NUM, NULL, "" },
};
static cs_field_t const f_char[] = {
    { "Find", CF_CHOICE, "Code of a Character|Character of a Code", "0" },
    { "Character=", CF_WORD, NULL, "" },
    { "Code=", CF_TEXT, NULL, "" },
    { "Code In", CF_CHOICE, "Denary|Binary|Hexadecimal", "0" },
};
static cs_field_t const f_bits[] = {
    { "Find", CF_CHOICE, "Values n Bits Can Hold|Bits Needed|Memory from Address Bus|Split an Instruction", "0" },
    { "", CF_NUM, NULL, "" },
    { "", CF_NUM, NULL, "" },
    { "", CF_NUM, NULL, "" },
};

static char const *l_size(int i)
{
    static char const *const l[8][3] = {
        { "Sample Rate=", "Resolution=", "Seconds=" },
        { "Width=", "Height=", "Colour Depth=" },
        { "Value=", "", "" },
        { "Sample Rate=", "Resolution=", "File Size=" },
        { "Resolution=", "Seconds=", "File Size=" },
        { "Sample Rate=", "Seconds=", "File Size=" },
        { "Width=", "Height=", "File Size=" },
        { "Width=", "Height=", "Colours=" } };
    return i >= 1 && i <= 3 ? l[cs_opt(0)][i - 1] : NULL;
}
static char const *l_check(int i)
{
    static char const *const l[7] = { "Data Bits=", "Bits Received=", "Number=", "BCD=", "First 12 Digits=", "First 9 Digits=", "Data=" };
    return i == 1 ? l[cs_opt(0)] : NULL;
}
static char const *l_bits(int i)
{
    static char const *const l[4][3] = { { "Bits=", "", "" }, { "Different Values=", "", "" }, { "Address Lines=", "Word Length=", "" },
        { "Opcode Bits=", "Mode Bits=", "Operand Bits=" } };
    return i ? l[cs_opt(0)][i - 1] : NULL;
}
/* which rows the choices make use of */
static bool s_float(int i) { int c = cs_opt(0); return i == 1 || i == 2 ? c == 0 || c == 2 : i == 3 ? c == 1 || c == 4 : i == 4 || i == 5 ? c == 1 || c == 3 : i == 6 ? c == 4 : true; }
static bool s_fixed(int i) { return i == 2 || i == 3 ? cs_opt(0) == 1 : true; }
static bool s_shift(int i) { return i == 2 ? cs_opt(1) < 6 : i == 3 ? cs_opt(1) >= 6 : true; }
static bool s_size(int i) { int c = cs_opt(0); return i == 2 || i == 3 ? c != 2 : i == 4 ? c >= 2 && c <= 6 : true; }
static bool s_check(int i) { int c = cs_opt(0); return i == 2 ? c == 0 : i >= 3 ? c == 6 : true; }
static bool s_char(int i) { int c = cs_opt(0); return i == 1 ? c == 0 : i >= 2 ? c == 1 : true; }
static bool s_bits(int i) { int c = cs_opt(0); return i == 2 ? c >= 2 : i == 3 ? c == 3 : true; }

//--- Numbers as text -----------------------------------------------------------------

/* v's n low bits */
static void bits(uint64_t v, int n, char *out)
{
    for(int i = 0; i < n; i++) out[i] = (char)('0' + ((v >> (n - 1 - i)) & 1));
    out[n] = 0;
}

/* the same in groups of 4 from the right ("1101 1011") */
static void bits4(uint64_t v, int n, char *out)
{
    int k = 0;
    for(int i = 0; i < n; i++) {
        out[k++] = (char)('0' + ((v >> (n - 1 - i)) & 1));
        if((n - 1 - i) % 4 == 0 && i != n - 1) out[k++] = ' ';
    }
    out[k] = 0;
}

static void hex(uint64_t v, int n, char *out)
{
    int d = (n + 3) / 4;
    for(int i = 0; i < d; i++) {
        int x = (int)((v >> (4 * (d - 1 - i))) & 15);
        out[i] = (char)(x < 10 ? '0' + x : 'A' + x - 10);
    }
    out[d] = 0;
}

static void i64_text(int64_t v, char *out)
{
    char t[24];
    int n = 0;
    uint64_t u = v < 0 ? (uint64_t)(-(v + 1)) + 1 : (uint64_t)v;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while(u);
    int k = 0;
    if(v < 0) out[k++] = '-';
    while(n) out[k++] = t[--n];
    out[k] = 0;
}

static void num_text(double v, char *out);

/* v to 10 significant figures as "1.234567891©10^38" (sizes past what 15 digits show) */
static void sci_text(double v, char *out)
{
    bool neg = v < 0;
    if(neg) v = -v;
    int e = (int)floor(log10(v));
    double m = v / pow(10, e);
    if(m >= 9.9999999995) { m /= 10; e++; }
    if(m < 1) { m *= 10; e--; }
    char t[40], ex[12];
    num_text(floor(m * 1e9 + 0.5) / 1e9, t);
    i64_text(e, ex);
    sprintf(out, "%s%s\xa9" "10^%s", neg ? "-" : "", t, ex);
}

/* p / 2^q exactly, no trailing zeros; past 64 bits, 10 significant figures (and *rounded set) */
static bool rounded;
static void dyadic(int64_t p, int q, char *out)
{
    bool neg = p < 0;
    uint64_t u = neg ? (uint64_t)(-(p + 1)) + 1 : (uint64_t)p;
    int len = 0;
    while(len < 64 && (u >> len)) len++;
    if(u && ((q < 0 && len - q > 62) || q > 60)) {
        sci_text((double)p * ldexp(1, -q), out);
        rounded = true;
        return;
    }
    if(q < 0) { u <<= -q; q = 0; }
    uint64_t ip = q ? u >> q : u, fr = q ? u & ((1ull << q) - 1) : 0;
    char t[80];
    i64_text((int64_t)ip, t);
    int k = 0;
    if(neg && (ip || fr)) out[k++] = '-';
    strcpy(out + k, t);
    k += (int)strlen(t);
    if(fr) {
        out[k++] = '.';
        while(fr && k < 70) {           /* each step: one decimal digit, exactly */
            fr *= 10;
            out[k++] = (char)('0' + (fr >> q));
            fr &= (1ull << q) - 1;
        }
    }
    out[k] = 0;
}

/* a double, up to 10 significant figures, no trailing zeros */
static void num_text(double v, char *out)
{
    if(v == 0) { strcpy(out, "0"); return; }
    if(v == floor(v) && fabs(v) < 1e15) { i64_text((int64_t)v, out); return; }
    if(fabs(v) >= 1e15 || fabs(v) < 1e-9) { sci_text(v, out); return; }
    bool neg = v < 0;
    if(neg) v = -v;
    int e = (int)floor(log10(v));
    int dp = 9 - e;                      /* decimal places for 10 s.f. */
    if(dp < 0) dp = 0;
    if(dp > 15) dp = 15;
    double scale = pow(10, dp);
    double r = floor(v * scale + 0.5);
    char t[40];
    i64_text((int64_t)r, t);
    int len = (int)strlen(t);
    char o[48];
    int k = 0;
    if(neg) o[k++] = '-';
    if(len <= dp) {
        o[k++] = '0'; o[k++] = '.';
        for(int i = 0; i < dp - len; i++) o[k++] = '0';
        memcpy(o + k, t, len); k += len;
    }
    else {
        memcpy(o + k, t, len - dp); k += len - dp;
        if(dp) { o[k++] = '.'; memcpy(o + k, t + len - dp, dp); k += dp; }
    }
    o[k] = 0;
    if(strchr(o, '.')) {
        while(o[k - 1] == '0') o[--k] = 0;
        if(o[k - 1] == '.') o[--k] = 0;
    }
    strcpy(out, o);
}


/* a double to 4 significant figures (errors) */
static void sf4(double v, char *out)
{
    if(v == 0) { strcpy(out, "0"); return; }
    int e = (int)floor(log10(fabs(v)));
    double p = pow(10, 3 - e);
    num_text(floor(fabs(v) * p + 0.5000000001) / p * (v < 0 ? -1 : 1), out);
}

//--- Reading what was typed --------------------------------------------------------

static void strip(char const *s, char *out)       /* without spaces */
{
    int k = 0;
    for(; *s; s++) if(*s != ' ') out[k++] = *s;
    out[k] = 0;
}

/* binary digits: the value and how many; false if empty, too long or not 0/1 */
static bool read_bin(char const *s, uint64_t *v, int *n)
{
    char t[CS_VLEN];
    strip(s, t);
    int len = (int)strlen(t);
    if(len == 0 || len > 32) return false;
    uint64_t x = 0;
    for(int i = 0; i < len; i++) {
        if(t[i] != '0' && t[i] != '1') return false;
        x = x * 2 + (uint64_t)(t[i] - '0');
    }
    *v = x; *n = len;
    return true;
}

static bool read_int(char const *s, int64_t *v)
{
    char t[CS_VLEN];
    strip(s, t);
    char const *p = t;
    bool neg = *p == '-';
    if(neg) p++;
    if(!*p || strlen(p) > 15) return false;
    int64_t x = 0;
    for(; *p; p++) {
        if(*p < '0' || *p > '9') return false;
        x = x * 10 + (*p - '0');
    }
    *v = neg ? -x : x;
    return true;
}

static bool read_hex(char const *s, uint64_t *v, int *n)
{
    char t[CS_VLEN];
    strip(s, t);
    int len = (int)strlen(t);
    if(len == 0 || len > 8) return false;
    uint64_t x = 0;
    for(int i = 0; i < len; i++) {
        int d = t[i] >= '0' && t[i] <= '9' ? t[i] - '0' : t[i] >= 'A' && t[i] <= 'F' ? t[i] - 'A' + 10 : -1;
        if(d < 0) return false;
        x = x * 16 + (uint64_t)d;
    }
    *v = x; *n = len;
    return true;
}

/* a decimal like -6.75 or .5: exactly as p / 10^q */
static bool read_dec(char const *s, double *v)
{
    char t[CS_VLEN];
    strip(s, t);
    char const *p = t;
    bool neg = *p == '-';
    if(neg) p++;
    if(!*p) return false;
    double x = 0, scale = 1;            /* digits as a whole number, then one division: exact when it can be */
    bool point = false, digit = false;
    int nd = 0;
    for(; *p; p++) {
        if(*p == '.') { if(point) return false; point = true; continue; }
        if(*p < '0' || *p > '9') return false;
        digit = true;
        if(++nd > 15) return false;
        x = x * 10 + (*p - '0');
        if(point) scale *= 10;
    }
    if(!digit) return false;
    x /= scale;
    *v = neg ? -x : x;
    return true;
}

static bool read_num(int i, int64_t *v) { return read_int(cs_txt(i), v); }


//--- Tool: convert a number -----------------------------------------------------------

static char const *const mode_name[3] = { "two's complement", "unsigned", "sign and magnitude" };

static void range_line(int n, int mode)
{
    char a[24], b[24];
    int64_t lo, hi;
    if(mode == 1) { lo = 0; hi = (int64_t)((1ull << n) - 1); }
    else if(mode == 0) { lo = -(int64_t)(1ull << (n - 1)); hi = (int64_t)(1ull << (n - 1)) - 1; }
    else { lo = -((int64_t)(1ull << (n - 1)) - 1); hi = (int64_t)(1ull << (n - 1)) - 1; }
    i64_text(lo, a); i64_text(hi, b);
    cs_note("Range of %d-bit %s: %s to %s", n, mode_name[mode], a, b);
}

/* place values over the bits (8 or fewer), then the sum of those set */
static void place_table(uint64_t v, int n, int mode)
{
    char row1[CS_LW + 1] = "", row2[CS_LW + 1] = "", t[12];
    if(n <= 8) {
        for(int i = 0; i < n; i++) {
            int64_t pv = (int64_t)1 << (n - 1 - i);
            if(i == 0 && mode == 0) pv = -pv;
            if(i == 0 && mode == 2) { strcat(row1, "sign"); }
            else { i64_text(pv, t); snprintf(row1 + strlen(row1), 6, "%4s", t); }
            snprintf(row2 + strlen(row2), 6, "%4c", (int)('0' + ((v >> (n - 1 - i)) & 1)));
        }
        cs_put(0, row1);
        cs_put(0, row2);
    }
}

static void sum_line(uint64_t v, int n, int mode, int64_t value)
{
    char s[200] = "", t[24];
    int k = 0;
    for(int i = 0; i < n; i++) {
        if(!((v >> (n - 1 - i)) & 1)) continue;
        if(i == 0 && mode == 2) continue;
        int64_t pv = (int64_t)1 << (n - 1 - i);
        if(i == 0 && mode == 0) pv = -pv;
        i64_text(pv, t);
        CS_APP(s, k, "%s%s", k ? (pv < 0 ? " - " : " + ") : "", pv < 0 && k ? t + 1 : t);
    }
    i64_text(value, t);
    if(n > 16) { cs_say("= %s", t); return; }
    if(!k) strcpy(s, "0");
    if(mode == 2 && (v >> (n - 1)) & 1) cs_say("Sign bit 1: negative. Magnitude = %s, so %s", s, t);
    else if(mode == 2) cs_say("Sign bit 0: positive. %s = %s", s, t);
    else cs_say("= %s = %s", s, t);
}

static int64_t value_of(uint64_t v, int n, int mode)
{
    bool top = (v >> (n - 1)) & 1;
    if(mode == 1 || !top) return (int64_t)v;
    if(mode == 0) return (int64_t)v - (int64_t)(1ull << n);
    return -(int64_t)(v & ((1ull << (n - 1)) - 1));
}

static void hex_line(uint64_t v, int n)
{
    char h[12], b[48], t[200] = "";
    hex(v, n, h);
    int d = (n + 3) / 4, k = 0;
    for(int i = 0; i < d; i++) {
        bits((v >> (4 * (d - 1 - i))) & 15, 4, b);
        CS_APP(t, k, "%s%s=%c", i ? ", " : "", b, h[i]);
    }
    cs_say("Hex, 4 bits a digit: %s", t);
}

static bool run_convert(void)
{
    int given = cs_opt(1), mode = cs_opt(3);
    int64_t n64;
    char b[48], h[12], s[24];
    if(given == 0) {
        int64_t x;
        if(!read_int(cs_txt(0), &x)) return cs_err("Number: a whole number", "in denary, e.g. -37");
        if(!read_num(2, &n64) || n64 < 1 || n64 > 32) return cs_err("Bits: 1 to 32", NULL);
        int n = (int)n64;
        if(mode == 2 && n < 2) return cs_err("Sign and magnitude needs", "2 bits or more");
        int64_t lo = mode == 1 ? 0 : mode == 0 ? -(int64_t)(1ull << (n - 1)) : -((int64_t)(1ull << (n - 1)) - 1);
        int64_t hi = mode == 1 ? (int64_t)((1ull << n) - 1) : (int64_t)(1ull << (n - 1)) - 1;
        i64_text(x, s);
        /* CRITSUBJECTSFIX: 200 is 11001000, 8 bits: only as two's complement it doesn't fit, and that is said beside it */
        bool plain = mode == 0 && x > hi && x <= (int64_t)((1ull << n) - 1);
        if(plain) { mode = 1; lo = 0; hi = x; }
        if(x < lo || x > hi) {
            cs_answer("%s does not fit in %d bits", s, n);
            range_line(n, mode);
            return true;
        }
        uint64_t v = mode == 2 && x < 0 ? (1ull << (n - 1)) | (uint64_t)(-x) : (uint64_t)x & ((n == 64 ? 0 : 1ull << n) - 1);
        bits4(v, n, b);
        hex(v, n, h);
        cs_answer("%s = %s", s, b);
        cs_answer("Hex: %s", h);
        if(plain) cs_say("In %d-bit two's complement it does not fit: that ends at %lld", n, (long long)((1ull << (n - 1)) - 1));
        cs_working();
        if(x < 0 && mode == 0) {
            char p[48], f[48];
            bits((uint64_t)(-x), n, p);
            bits(~(uint64_t)(-x) & ((1ull << n) - 1), n, f);
            char ps[24];
            i64_text(-x, ps);
            cs_note("%s in binary, then flip every bit and add 1:", ps);
            bits(v, n, b);
            cs_row(ps, p, n);
            cs_row("Flip", f, n);
            cs_row("Add 1", b, n);
            cs_note("Check with the place values:");
        }
        else if(x < 0 && mode == 2) {
            char m[48], ps[24];
            bits((uint64_t)(-x), n - 1, m);
            i64_text(-x, ps);
            cs_say("Sign bit 1 (negative), then %s in %d bits: %s", ps, n - 1, m);
        }
        place_table(v, n, mode);
        sum_line(v, n, mode, x);
        hex_line(v, n);
        range_line(n, mode);
        return true;
    }
    uint64_t v;
    int n;
    if(given == 1) {
        if(!read_bin(cs_txt(0), &v, &n)) return cs_err("Number: binary digits", "0 and 1, at most 32");
    }
    else {
        int d;
        if(!read_hex(cs_txt(0), &v, &d)) return cs_err("Number: hex digits 0-9, A-F", "(A-F: the top row of maths keys)");
        n = 4 * d;
    }
    if(mode == 2 && n < 2) return cs_err("Sign and magnitude needs", "2 bits or more");
    int64_t x = value_of(v, n, mode);
    i64_text(x, s);
    bits4(v, n, b);
    hex(v, n, h);
    if(given == 2) cs_answer("%s hex = %s", h, s);
    else cs_answer("%s = %s", b, s);
    if(given == 1) cs_answer("Hex: %s", h);
    else cs_answer("Binary: %s", b);
    cs_working();
    if(given == 2) hex_line(v, n);
    cs_note("As %d-bit %s:", n, mode_name[mode]);
    place_table(v, n, mode);
    sum_line(v, n, mode, x);
    if(given == 1) hex_line(v, n);
    range_line(n, mode);
    return true;
}

//--- Tool: binary arithmetic ----------------------------------------------------------


static bool run_arith(void)
{
    int op = cs_opt(1), mode = cs_opt(3) == 1 ? 0 : 1;      /* mode as convert's: 0 two's, 1 unsigned */
    uint64_t a, b;
    int na, nb;
    int64_t n64;
    bool den = cs_opt(5);
    if(den) {                                   /* typed in denary: in Bits (8 if empty) first */
        int64_t x[2];
        if(!read_int(cs_txt(0), &x[0]) || !read_int(cs_txt(2), &x[1])) return cs_err("A and B: whole numbers", "(denary)");
        if(!cs_txt(4)[0]) n64 = 8;
        else if(!read_num(4, &n64) || n64 < 2 || n64 > 16) return cs_err("Bits: 2 to 16", "(empty: 8)");
        na = nb = (int)n64;
        for(int i = 0; i < 2; i++) {
            int64_t lo = mode ? 0 : -((int64_t)1 << (na - 1)), hi = mode ? ((int64_t)1 << na) - 1 : ((int64_t)1 << (na - 1)) - 1;
            if(x[i] < lo || x[i] > hi) return cs_err(i ? "B does not fit in Bits" : "A does not fit in Bits", x[i] < 0 && mode ? "Negative: choose two's complement" : NULL);
        }
        a = (uint64_t)x[0] & ((1ull << na) - 1);
        b = (uint64_t)x[1] & ((1ull << nb) - 1);
    }
    else {
    if(!read_bin(cs_txt(0), &a, &na)) return cs_err("A: binary digits", "0 and 1, at most 32");
    if(!read_bin(cs_txt(2), &b, &nb)) return cs_err("B: binary digits", "0 and 1, at most 32");
    }
    int n = na > nb ? na : nb;
    if(cs_txt(4)[0]) {
        if(!read_num(4, &n64) || n64 < 1 || n64 > 16) return cs_err("Bits: 1 to 16", "(empty: as typed)");
        if(n64 < n) return cs_err("A or B has more digits", "than Bits");
        n = (int)n64;
    }
    if(n > 16) return cs_err("At most 16 bits here", NULL);
    /* the shorter one is widened: 0s in front, or copies of its sign bit (two's complement) */
    if(mode == 0) {
        if(na < n && (a >> (na - 1)) & 1) a |= ((1ull << n) - 1) & ~((1ull << na) - 1);
        if(nb < n && (b >> (nb - 1)) & 1) b |= ((1ull << n) - 1) & ~((1ull << nb) - 1);
    }
    uint64_t mask = (1ull << n) - 1;
    char sa[48], sb[48], sr[48], d1[24], d2[24], d3[24];
    int64_t va = value_of(a, n, mode), vb = value_of(b, n, mode);
    i64_text(va, d1); i64_text(vb, d2);
    bits(a, n, sa); bits(b, n, sb);
    if(op == 2) {                               /* multiply: shift and add */
        uint64_t p = a * b;
        int w = 2 * n;
        bits(p, w, sr);
        char sp[48];
        int pn = 0;
        while(pn < w - 1 && !((p >> (w - 1 - pn)) & 1)) pn++;
        bits(p, w - pn, sp);
        i64_text((int64_t)a * (int64_t)b, d3);
        bool fits = !cs_txt(4)[0] || p <= mask;
        if(cs_txt(4)[0] && fits) { bits(p, n, sr); cs_answer("A \xa9 B = %s (%s)", sr, d3); }
        else cs_answer("A \xa9 B = %s (%s)", sp, d3);
        if(!fits) cs_answer("Overflow: needs %d bits, more than %d", w - pn, n);
        cs_working();
        if(mode == 0) cs_note("Worked as unsigned numbers (AQA multiplies unsigned binary)");
        cs_row("", sa, n + 4);
        cs_row("\xa9", sb, n + 4);
        int shown = 0;
        for(int k = 0; k < n; k++) {
            if(!((b >> k) & 1)) continue;
            char pp[48], lab[12];
            bits(a << k, n + k, pp);
            snprintf(lab, sizeof lab, "<<%d", k);
            cs_row(lab, pp, n + 4);
            shown++;
        }
        if(!shown) cs_say("B is 0, so the product is 0");
        bits(p, w - pn > 0 ? w - pn : 1, sp);
        cs_row("Sum", sp, n + 4);
        cs_note("Each 1 in B adds A shifted left by its place");
        i64_text((int64_t)a, d1); i64_text((int64_t)b, d2);
    cs_say("Check: %s \xa9 %s = %s", d1, d2, d3);
        return true;
    }
    uint64_t bb = b;
    if(op == 1) bb = (~b + 1) & mask;           /* A - B = A + (-B) */
    uint64_t sum = a + bb;
    uint64_t carry = 0;                          /* the carry into each column (bit k: into column k) */
    for(int k = 1; k <= n; k++) {
        uint64_t lo = ((a & ((1ull << k) - 1)) + (bb & ((1ull << k) - 1))) >> k;
        if(lo & 1) carry |= 1ull << k;
    }
    bool cout = (sum >> n) & 1;
    uint64_t r = sum & mask;
    int64_t vr = value_of(r, n, mode);
    i64_text(vr, d3);
    bool over;
    if(mode == 1) over = op == 0 ? cout : a < b;
    else {
        bool sa1 = (a >> (n - 1)) & 1, sb1 = (bb >> (n - 1)) & 1, sr1 = (r >> (n - 1)) & 1;
        over = sa1 == sb1 && sr1 != sa1;
    }
    bits(r, n, sr);
    bool whole = over && mode == 1 && op == 0 && !cs_txt(4)[0];         /* CRITSUBJECTSFIX: no Bits given: the whole sum, nothing is lost */
    if(whole) {
        char full[48];
        bits(sum, n + 1, full);
        i64_text((int64_t)sum, d3);
        cs_answer("A + B = %s (%s)", full, d3);
        cs_answer("Kept in %d bits: %s, overflow", n, sr);
    }
    else if(over) cs_answer("A %c B = %s", op ? '-' : '+', sr);
    else cs_answer("A %c B = %s (%s)", op ? '-' : '+', sr, d3);
    if(over && !whole) {
        if(mode == 1 && op == 1) cs_answer("Not possible: A < B (negative)");
        else if(mode == 1) cs_answer("Overflow: the carry out needs bit %d", n + 1);
        else cs_answer("Overflow: the sign bit is wrong");
    }
    cs_working();
    if(den) { cs_row(d1, sa, n + 2); cs_row(d2, sb, n + 2); }
    if(op == 1) {
        char f[48], m[48];
        bits(~b & mask, n, f);
        bits(bb, n, m);
        cs_note("Subtract by adding -B: flip B's bits, add 1");
        cs_row("B", sb, n + 2);
        cs_row("Flip", f, n + 2);
        cs_row("Add 1", m, n + 2);
    }
    /* the carries over the columns: top[0] the carry out of the left bit, top[n - k] the carry into bit k */
    char top[48];
    for(int j = 0; j <= n; j++) top[j] = ' ';
    for(int k = 1; k <= n; k++) if((carry >> k) & 1) top[n - k] = '1';
    top[n + 1] = 0;
    cs_row("Carry", top, n + 2);
    {
        char m[48];
        bits(bb, n, m);
        cs_row("", sa, n + 2);
        cs_row(op ? "+ (-B)" : "+", m, n + 2);
        char full[48];
        bits(sum, n + 1, full);
        if(!cout) full[0] = ' ';
        cs_row("=", full, n + 2);
    }
    if(cout) {
        if(op == 1 || mode == 0) cs_note("The carry out of the left bit is discarded");
        else if(whole) cs_note("The carry out of the left bit is the sum's first digit. In %d bits it is lost: overflow", n);
        else cs_note("The carry out of the left bit is lost: overflow");
    }
    if(mode == 0) {
        int64_t real = op ? va - vb : va + vb;
        char rs[24];
        i64_text(real, rs);
        if(over) {
            cs_say("Check: %s %c %s = %s, out of range", d1, op ? '-' : '+', d2, rs);
            cs_note("Overflow: two numbers of the same sign gave an answer of the other sign");
        }
        else cs_say("Check: %s %c %s = %s", d1, op ? '-' : '+', d2, rs);
    }
    else {
        int64_t real = op ? (int64_t)a - (int64_t)b : (int64_t)a + (int64_t)b;
        char rs[24];
        i64_text(real, rs);
        cs_say("Check: %s %c %s = %s", d1, op ? '-' : '+', d2, rs);
    }
    range_line(n, mode);
    return true;
}

//--- Tool: floating point ---------------------------------------------------------------

/* "0.1101000": the mantissa's bits with the point after the first */
static void mant_text(uint64_t m, int mb, char *out)
{
    char b[48];
    bits(m, mb, b);
    out[0] = b[0]; out[1] = '.';
    strcpy(out + 2, b + 1);
}

static void range_float(int mb, int eb)
{
    int emax = (1 << (eb - 1)) - 1, emin = -(1 << (eb - 1));
    char t[80], e1[12], e2[12];
    i64_text(emax, e1); i64_text(emin, e2);
    /* largest: (1 - 2^-(mb-1)) * 2^emax; smallest positive normalised: 0.5 * 2^emin; most negative: -1 * 2^emax */
    int64_t p = ((int64_t)1 << (mb - 1)) - 1;
    dyadic(p, mb - 1 - emax, t);
    cs_note("Largest: 0.1...1 \xa9 2^%s = %s", e1, t);
    dyadic(1, 1 - emin, t);
    cs_note("Smallest positive normalised: 0.10...0 \xa9 2^%s = %s", e2, t);
    dyadic(-1, -emax, t);
    cs_note("Most negative: 1.0...0 \xa9 2^%s = %s", e1, t);
    cs_note("More mantissa bits: more precision; more exponent bits: more range");
}

static bool normalised(uint64_t m, int mb)
{
    return ((m >> (mb - 1)) & 1) != ((m >> (mb - 2)) & 1);
}

/* the mantissa (mb bits, two's complement, point after bit 1) with the point moved e places right */
static void moved(uint64_t m, int mb, int e, char *out)
{
    char b[80];
    int lead = e < 0 ? -e : 0;          /* sign bits added in front */
    int k = 0;
    char sign = (char)('0' + ((m >> (mb - 1)) & 1));
    for(int i = 0; i < lead; i++) b[k++] = sign;
    char mbits[48];
    bits(m, mb, mbits);
    for(int i = 0; i < mb; i++) b[k++] = mbits[i];
    int tail = 1 + e - mb;              /* 0s after, when the point moves past the end */
    for(int i = 0; i < tail; i++) b[k++] = '0';
    b[k] = 0;
    int point = lead + 1 + e;           /* digits before the point */
    if(point < 1) point = 1;
    int o = 0;
    for(int i = 0; i < k; i++) {
        if(i == point) out[o++] = '.';
        out[o++] = b[i];
    }
    if(point >= k) { out[o++] = '.'; out[o++] = '0'; }
    out[o] = 0;
}

static bool run_float(void)
{
    int mode = cs_opt(0);
    char ms[64], es[24], vs[80], t1[80];
    if(mode == 3) {
        int64_t mb64, eb64;
        if(!read_num(4, &mb64) || mb64 < 2 || mb64 > 24) return cs_err("Mantissa Bits: 2 to 24", NULL);
        if(!read_num(5, &eb64) || eb64 < 2 || eb64 > 8) return cs_err("Exponent Bits: 2 to 8", NULL);
        int mb = (int)mb64, eb = (int)eb64, top = (1 << (eb - 1)) - 1, low = -(1 << (eb - 1));
        int64_t big = ((int64_t)1 << (mb - 1)) - 1;
        dyadic(big, mb - 1 - top, vs); cs_answer("Largest: %s", vs);
        dyadic(-1, -top, vs); cs_answer("Most negative: %s", vs);
        cs_working();
        bits((uint64_t)top, eb, es);
        cs_say("Largest exponent %s = %d", es, top);
        mant_text((uint64_t)big, mb, ms); dyadic(big, mb - 1, t1); dyadic(big, mb - 1 - top, vs);
        cs_say("Largest mantissa %s = %s", ms, t1);
        cs_say("Largest = %s \xa9 2^%d = %s", t1, top, vs);
        mant_text((uint64_t)1 << (mb - 1), mb, ms); dyadic(-1, -top, vs);
        cs_say("Most negative mantissa %s = -1", ms);
        cs_say("Most negative = -1 \xa9 2^%d = %s", top, vs);
        bits((uint64_t)low & ((1ull << eb) - 1), eb, es);
        mant_text((uint64_t)1 << (mb - 2), mb, ms); dyadic(1, 1 - low, vs);
        cs_say("Smallest positive, normalised: %s, exponent %s = %d", ms, es, low);
        cs_say("= 0.5 \xa9 2^%s%d = %s", low < 0 ? "-" : "", low < 0 ? -low : low, vs);
        cs_note("More mantissa bits: more precision; more exponent bits: more range");
        return true;
    }
    if(mode == 4) {
        double a, b;
        if(!read_dec(cs_txt(3), &a) || a == 0) return cs_err("Number: the exact value", "(not 0)");
        if(!read_dec(cs_txt(6), &b)) return cs_err("Stored As: the value stored", "in denary");
        char x1[48], x2[48], p[48];
        strip(cs_txt(3), x1); strip(cs_txt(6), x2);
        double d = fabs(a - b);
        snprintf(vs, sizeof vs, "%.10g", d); sf4(d / fabs(a), t1); snprintf(p, sizeof p, "%.2f", d / fabs(a) * 100);
        cs_answer("Absolute error %s", vs);
        cs_answer("Relative error %s = %s%%", t1, p);
        cs_working();
        cs_say("Absolute error = |%s - %s| = %s", x1, x2, vs);
        cs_say("Relative error = %s \xb9 %s = %s", vs, x1[0] == '-' ? x1 + 1 : x1, t1);
        cs_say("\xa9 100 = %s%% (2 decimal places)", p);
        cs_note("Relative error compares the error with the size of the number: 1 out in 10 matters more than 1 out in 1000000");
        return true;
    }
    if(mode != 1) {
        uint64_t m, e;
        int mb, eb;
        char mt[CS_VLEN];                       /* CRITSUBJECTSFIX: with its point too, as the working writes it: 0.1101000 */
        strip(cs_txt(1), mt);
        if(mt[0] && mt[1] == '.') memmove(mt + 1, mt + 2, strlen(mt + 1));
        else if(strchr(mt, '.')) return cs_err("Mantissa: its point goes", "after the first digit");
        if(!read_bin(mt, &m, &mb) || mb < 2 || mb > 24) return cs_err("Mantissa: 2 to 24 binary digits", "(two's complement)");
        if(!read_bin(cs_txt(2), &e, &eb) || eb < 2 || eb > 8) return cs_err("Exponent: 2 to 8 binary digits", "(two's complement)");
        int64_t mi = value_of(m, mb, 0), ei = value_of(e, eb, 0);
        mant_text(m, mb, ms);
        bits(e, eb, es);
        if(mode == 2) {                         /* normalise */
            if(mi == 0) {
                cs_answer("0 cannot be normalised");
                cs_note("Its mantissa is all 0s: no 01 or 10 to move to the front");
                return true;
            }
            int k = 0;
            uint64_t mm = m;
            while(!normalised(mm, mb)) { mm = (mm << 1) & ((1ull << mb) - 1); k++; }
            int64_t ne = ei - k, emin = -(1 << (eb - 1));
            char nm[64], ne_s[24], nes[24];
            mant_text(mm, mb, nm);
            if(ne < emin) {
                cs_answer("Cannot normalise in %d exponent bits", eb);
                i64_text(ne, ne_s);
                cs_note("The exponent would be %s: underflow", ne_s);
                return true;
            }
            bits((uint64_t)ne & ((1ull << eb) - 1), eb, nes);
            cs_answer("Mantissa %s", nm);
            cs_answer("Exponent %s", nes);
            cs_working();
            if(!k) cs_say("Already normalised: it starts %c%c", ms[0], ms[2]);
            else {
                cs_say("Not normalised: it starts %c%c", ms[0], ms[2]);
                cs_note("Normalised starts 01 (positive) or 10 (negative)");
                cs_say("Move the bits %d left: %s", k, nm);
                i64_text(ei, t1);
                i64_text(ne, ne_s);
                cs_say("Exponent %s - %d = %s: %s", t1, k, ne_s, nes);
                cs_note("Bits moved left: the exponent goes down by as many");
            }
            dyadic(mi, mb - 1 - (int)ei, vs);
            cs_say("Value unchanged: %s", vs);
            return true;
        }
        dyadic(mi, mb - 1 - (int)ei, vs);
        cs_answer("Value = %s", vs);
        cs_working();
        char mv[48], ev[24];
        dyadic(mi, mb - 1, mv);
        i64_text(ei, ev);
        /* the mantissa's place values */
        char s[200] = "", pv[40];              /* (V200CRASH: 0. and up to 23 places) */
        int k = 0;
        for(int i = 0; i < mb; i++) {
            if(!((m >> (mb - 1 - i)) & 1)) continue;
            if(i == 0) { CS_APP(s, k, "-1"); continue; }
            dyadic(1, i, pv);
            CS_APP(s, k, "%s%s", k ? " + " : "", pv);
        }
        if(!k) strcpy(s, "0");
        int ones = 0;
        for(int i = 0; i < mb; i++) ones += (m >> i) & 1;
        if(ones > 8) cs_say("Mantissa %s = %s", ms, mv);
        else cs_say("Mantissa %s = %s = %s", ms, s, mv);
        cs_say("Exponent %s = %s", es, ev);
        if(ei >= -16 && ei <= 16) {
            moved(m, mb, (int)ei, t1);
            cs_say("Move the point %d %s: %s", (int)(ei < 0 ? -ei : ei), ei < 0 ? "left" : "right", t1);
        }
        cs_say("= %s \xa9 2^%s = %s", mv, ev, vs);
        if(normalised(m, mb)) cs_note("Normalised: it starts %c%c", ms[0], ms[2]);
        else cs_note("Not normalised: it starts %c%c (normalised: 01 or 10)", ms[0], ms[2]);
        return true;
    }
    double x;
    int64_t mb64, eb64;
    if(!read_dec(cs_txt(3), &x)) return cs_err("Number: a decimal", "e.g. 6.75 or -0.1");
    if(!read_num(4, &mb64) || mb64 < 2 || mb64 > 24) return cs_err("Mantissa Bits: 2 to 24", NULL);
    if(!read_num(5, &eb64) || eb64 < 2 || eb64 > 8) return cs_err("Exponent Bits: 2 to 8", NULL);
    int mb = (int)mb64, eb = (int)eb64, f = mb - 1;
    int emax = (1 << (eb - 1)) - 1, emin = -(1 << (eb - 1));
    char xs[48];
    strip(cs_txt(3), xs);
    if(x == 0) {
        cs_answer("Mantissa %s", (bits(0, mb, ms), mant_text(0, mb, ms), ms));
        cs_answer("Exponent %s", (bits(0, eb, es), es));
        cs_note("0 is all 0s; it cannot be normalised");
        return true;
    }
    /* as AQA works it: the positive number normalised (0.1...), then for a negative one the
       mantissa's two's complement; 1.1000... (a power of 2) then moves left one more */
    int e = 0;
    double ax = fabs(x);
    while(ax >= 1) { ax /= 2; e++; }
    while(ax < 0.5) { ax *= 2; e--; }
    int64_t mp = (int64_t)floor(ax * ldexp(1, f) + 0.5);
    if(mp >= ((int64_t)1 << f)) { e++; mp >>= 1; }     /* rounded up to 1.0 */
    int ep = e;
    int64_t mi = x < 0 ? -mp : mp;
    bool pow2 = x < 0 && mp == ((int64_t)1 << (f - 1));
    if(pow2) { mi = -((int64_t)1 << f); e--; }
    if(e > emax) {
        cs_answer("Overflow: too large for %d exponent bits", eb);
        range_float(mb, eb);
        return true;
    }
    if(e < emin) {
        cs_answer("Underflow: too small for %d exponent bits", eb);
        range_float(mb, eb);
        return true;
    }
    uint64_t m = (uint64_t)mi & ((1ull << mb) - 1);
    mant_text(m, mb, ms);
    bits((uint64_t)e & ((1ull << eb) - 1), eb, es);
    double stored = (double)mi * ldexp(1, e - f);
    cs_answer("Mantissa %s", ms);
    cs_answer("Exponent %s", es);
    cs_working();
    char pm[64], pe[12];
    mant_text((uint64_t)mp, mb, pm);
    i64_text(ep, pe);
    /* |x| in binary: whole part, point, up to the stored bits and a few more */
    {
        double w = floor(fabs(x)), fr = fabs(x) - w;
        char wb[80] = "", fb[48] = "";
        uint64_t wi = (uint64_t)w;
        if(wi) { int nb = 0; while((wi >> nb) > 1) nb++; bits(wi, nb + 1, wb); }
        else strcpy(wb, "0");
        int k = 0;
        while(fr > 0 && k < 16) { fr *= 2; fb[k++] = fr >= 1 ? '1' : '0'; if(fr >= 1) fr -= 1; }
        fb[k] = 0;
        cs_say("%s%s = %s%s%s%s", x < 0 ? "-" : "", xs[0] == '-' ? xs + 1 : xs, x < 0 ? "-" : "", wb, k ? "." : "", fb);
        if(fr > 0) cs_note("(its binary goes on: it cannot be stored exactly)");
    }
    char ev[12], mv[48];
    i64_text(e, ev);
    dyadic(mi, f, mv);
    cs_say("Point moved to start 0.1: %s \xa9 2^%s", pm, pe);
    if(x < 0) {
        char fl[64], neg[64];
        mant_text(~(uint64_t)mp & ((1ull << mb) - 1), mb, fl);
        mant_text((uint64_t)(-mp) & ((1ull << mb) - 1), mb, neg);
        cs_say("Negative: flip the mantissa %s, add 1: %s", fl, neg);
        if(pow2) cs_say("It starts 11: move left 1 (1.0000...), exponent %s - 1 = %s", pe, ev);
    }
    cs_say("Mantissa %s (%d bits) = %s", ms, mb, mv);
    cs_say("Exponent %s = %s (%d-bit two's complement)", es, ev, eb);
    char st[80];
    dyadic(mi, f - e, st);
    if(stored != x) {
        cs_say("Stored value: %s (nearest that fits)", st);
        char ae[48], re[48];
        snprintf(ae, sizeof ae, "%.10g", fabs(stored - x));
        sf4(fabs(stored - x) / fabs(x), re);
        cs_say("Absolute error = |%s - %s| = %s", st, xs, ae);
        char rp[48];
        sf4(fabs(stored - x) / fabs(x) * 100, rp);
        cs_say("Relative error = %s \xb9 %s = %s (%s%%)", ae, xs[0] == '-' ? xs + 1 : xs, re, rp);
    }
    else cs_say("Stored exactly: %s", st);
    range_float(mb, eb);
    return true;
}

//--- Tool: fixed point -----------------------------------------------------------------

static bool run_fixed(void)
{
    int mode = cs_opt(0), sign = cs_opt(4) == 1 ? 0 : 1;     /* 0 two's, 1 unsigned */
    char b[64], s[80], vs[80];
    if(mode == 0) {
        char in[CS_VLEN];
        strip(cs_txt(1), in);
        char const *dot = strchr(in, '.');
        int after = dot ? (int)strlen(dot + 1) : -1;
        if(!dot) return cs_err("Number: binary with its point", "e.g. 0101.1010");
        char digits[CS_VLEN];
        int k = 0;
        for(char const *p = in; *p; p++) if(*p != '.') digits[k++] = *p;
        digits[k] = 0;
        uint64_t v;
        int n;
        if(!read_bin(digits, &v, &n)) return cs_err("Number: binary digits", "0 and 1, and one point");
        int64_t iv = value_of(v, n, sign);
        dyadic(iv, after, vs);
        cs_answer("%s = %s", in, vs);
        cs_working();
        /* place values: 2^(n-after-1) ... 2^-after */
        char row1[200] = "";
        int r = 0;
        for(int i = 0; i < n; i++) {
            if(!((v >> (n - 1 - i)) & 1)) continue;
            int p = n - after - 1 - i;
            char pv[40];                /* (V200CRASH: 0. and up to 32 places) */
            if(p >= 0) i64_text((int64_t)1 << p, pv); else dyadic(1, -p, pv);
            bool neg = i == 0 && sign == 0;
            CS_APP(row1, r, "%s%s", r ? (neg ? " - " : " + ") : (neg ? "-" : ""), pv);
        }
        if(!r) strcpy(row1, "0");
        int ones = 0;
        for(int i = 0; i < n; i++) ones += (v >> i) & 1;
        cs_note("Place values: ..., 4, 2, 1 . 0.5, 0.25, 0.125, ...%s", sign == 0 ? " (left bit negative)" : "");
        if(ones <= 8) cs_say("= %s = %s", row1, vs);
        dyadic(1, after, s);
        cs_note("Precision: steps of %s (1 \xb9 2^%d)", s, after);
        return true;
    }
    double x;
    int64_t n64, a64;
    if(!read_dec(cs_txt(1), &x)) return cs_err("Number: a decimal", "e.g. 5.625");
    if(!read_num(2, &n64) || n64 < 2 || n64 > 32) return cs_err("Bits: 2 to 32", NULL);
    if(!read_num(3, &a64) || a64 < 0 || a64 >= n64) return cs_err("After Point: 0 to Bits - 1", NULL);
    int n = (int)n64, f = (int)a64;
    double scaled = x * ldexp(1, f);
    int64_t q = (int64_t)floor(scaled + 0.5);
    int64_t lo = sign == 1 ? 0 : -((int64_t)1 << (n - 1)), hi = sign == 1 ? ((int64_t)1 << n) - 1 : ((int64_t)1 << (n - 1)) - 1;
    char xs[48];
    strip(cs_txt(1), xs);
    if(q < lo || q > hi) {
        char l1[48], l2[48];
        dyadic(lo, f, l1); dyadic(hi, f, l2);
        cs_answer("%s does not fit", xs);
        cs_note("Range: %s to %s", l1, l2);
        return true;
    }
    uint64_t v = (uint64_t)q & ((1ull << n) - 1);
    bits(v, n, b);
    char pt[64];
    int k = 0;
    for(int i = 0; i < n; i++) { if(i == n - f) pt[k++] = '.'; pt[k++] = b[i]; }
    pt[k] = 0;
    cs_answer("%s = %s", xs, pt);
    cs_working();
    if(q < 0) {
        char p[48], fl[48];
        uint64_t pos = (uint64_t)(-q);
        bits(pos, n, p);
        bits(~pos & ((1ull << n) - 1), n, fl);
        dyadic(-q, f, s);
        cs_note("%s in binary (point ignored), then flip every bit and add 1:", s);
        cs_row(s, p, n);
        cs_row("Flip", fl, n);
        cs_row("Add 1", b, n);
    }
    else {
        char row1[200] = "";
        int r = 0;
        for(int i = 0; i < n; i++) {
            if(!((v >> (n - 1 - i)) & 1)) continue;
            int p = n - f - 1 - i;
            char pv[40];                /* (V200CRASH: 0. and up to 32 places) */
            if(p >= 0) i64_text((int64_t)1 << p, pv); else dyadic(1, -p, pv);
            CS_APP(row1, r, "%s%s", r ? " + " : "", pv);
        }
        if(!r) strcpy(row1, "0");
        dyadic(q, f, vs);
        int ones = 0;
        for(int i = 0; i < n; i++) ones += (v >> i) & 1;
        if(ones <= 8) cs_say("%s = %s", vs, row1);
    }
    dyadic(q, f, vs);
    if((double)q != scaled) {
        char ae[48], re[48];
        cs_say("Not exact: nearest is %s", vs);
        snprintf(ae, sizeof ae, "%.10g", fabs((double)q / ldexp(1, f) - x));
        cs_say("Absolute error = %s", ae);
        sf4(fabs((double)q / ldexp(1, f) - x) / fabs(x), re);
        cs_say("Relative error = %s \xb9 %s = %s", ae, xs[0] == '-' ? xs + 1 : xs, re);
    }
    dyadic(1, f, s);
    cs_note("Precision: steps of %s", s);
    {
        char l1[48], l2[48];
        dyadic(lo, f, l1); dyadic(hi, f, l2);
        cs_note("Range: %s to %s", l1, l2);
    }
    return true;
}

//--- Tool: shifts and masks --------------------------------------------------------------

static bool run_shift(void)
{
    int op = cs_opt(1);
    uint64_t v;
    int n;
    if(!read_bin(cs_txt(0), &v, &n)) return cs_err("Value: binary digits", "0 and 1, at most 32");
    uint64_t mask = (1ull << n) - 1, r;
    char sv[48], sr[48], sm[48], d1[24], d2[24];
    bits(v, n, sv);
    static char const *const name[9] = { "LSL", "LSR", "ASL", "ASR", "Circ L", "Circ R", "AND", "OR", "XOR" };
    if(op >= 6) {
        uint64_t m;
        int nm;
        if(!read_bin(cs_txt(3), &m, &nm)) return cs_err("Mask: binary digits", "0 and 1");
        if(nm > n) return cs_err("The mask has more bits", "than the value");
        r = op == 6 ? v & m : op == 7 ? v | m : v ^ m;
        bits(m, n, sm);
        if(n > 16) { char g[48]; bits4(r, n, g); cs_answer("Result %s", g); }
        else { bits(r, n, sr); cs_answer("Result %s", sr); }
        bits(r, n, sr);
        cs_working();
        cs_row("Value", sv, n);
        cs_row(name[op], sm, n);
        cs_row("Result", sr, n);
        if(op == 6) cs_note("AND: a 0 in the mask clears the bit (0), a 1 keeps it");
        if(op == 7) cs_note("OR: a 1 in the mask sets the bit (1), a 0 keeps it");
        if(op == 8) cs_note("XOR: a 1 in the mask flips (toggles) the bit, a 0 keeps it");
        return true;
    }
    int64_t k64;
    if(!read_num(2, &k64) || k64 < 0 || k64 > n) return cs_err("Places: 0 to the number", "of bits");
    int k = (int)k64;
    char lost[48] = "";
    switch(op) {
    case 0: case 2:
        r = (v << k) & mask;
        if(k) bits(v >> (n - k), k, lost);
        break;
    case 1:
        r = v >> k;
        if(k) bits(v & ((1ull << k) - 1), k, lost);
        break;
    case 3: {
        int64_t sv64 = value_of(v, n, 0);
        r = (uint64_t)(sv64 >> k) & mask;
        if(k) bits(v & ((1ull << k) - 1), k, lost);
        break;
    }
    case 4: r = k % n ? ((v << (k % n)) | (v >> (n - k % n))) & mask : v; break;
    default: r = k % n ? ((v >> (k % n)) | (v << (n - k % n))) & mask : v; break;
    }
    if(n > 16) { char g[48]; bits4(r, n, g); cs_answer("Result %s", g); }
    else { bits(r, n, sr); cs_answer("Result %s", sr); }
    bits(r, n, sr);
    cs_working();
    char lab[16];
    snprintf(lab, sizeof lab, "%s %d", name[op], k);
    cs_row("Value", sv, n);
    cs_row(lab, sr, n);
    if(lost[0]) cs_say("Bits off the %s end (lost): %s", op == 0 || op == 2 ? "left" : "right", lost);
    switch(op) {
    case 0: cs_note("Logical left: 0s come in on the right"); break;
    case 1: cs_note("Logical right: 0s come in on the left"); break;
    case 2: cs_note("Arithmetic left: as logical left; if the sign bit changes, overflow"); break;
    case 3: cs_note("Arithmetic right: copies of the sign bit come in on the left (keeps the sign)"); break;
    default: cs_note("Circular: the bits that go off one end come in at the other"); break;
    }
    if(op == 0 || op == 2) {
        i64_text((int64_t)value_of(v, n, op == 2 ? 0 : 1), d1);
        i64_text((int64_t)value_of(r, n, op == 2 ? 0 : 1), d2);
        bool lost1 = op == 0 ? (k && (v >> (n - k))) : (value_of(v, n, 0) * ((int64_t)1 << k) != value_of(r, n, 0));
        if(lost1) cs_say("%s \xa9 2^%d does not fit: %s (overflow)", d1, k, d2);
        else { char pw[24]; i64_text((int64_t)1 << k, pw); cs_say("Multiplies by 2^%d: %s \xa9 %s = %s", k, d1, pw, d2); }
    }
    if(op == 1 || op == 3) {
        i64_text((int64_t)value_of(v, n, op == 3 ? 0 : 1), d1);
        i64_text((int64_t)value_of(r, n, op == 3 ? 0 : 1), d2);
        char pw[24]; i64_text((int64_t)1 << k, pw);
        cs_say("Divides by 2^%d, rounding down: %s \xb9 %s = %s", k, d1, pw, d2);
    }
    return true;
}

//--- Tool: file sizes and units ------------------------------------------------------------

static void sizes(double bitsv)
{
    char t[48];
    static char const *const u[10] = { "bits", "bytes", "kB", "KiB", "MB", "MiB", "GB", "GiB", "TB", "TiB" };
    num_text(bitsv, t); cs_say("= %s bits", t);
    num_text(bitsv / 8, t); cs_say("= %s bytes (\xb9 8)", t);
    for(int i = 2; i < 10; i++) {
        int p = i / 2;                  /* kilo .. tera */
        double d = i % 2 ? pow(1024, p) : pow(1000, p);
        num_text(bitsv / 8 / d, t);
        cs_say("= %s %s (\xb9 %s%s)", t, u[i], i % 2 ? "1024" : "1000", p > 1 ? (p == 2 ? "^2" : p == 3 ? "^3" : "^4") : "");
    }
    (void)u;
}

static bool run_size(void)
{
    int find = cs_opt(0);
    double a, b, c;
    char s1[48], s2[48], s3[48], r[48];
    static double const mult[10] = { 1, 8, 8e3, 8192, 8e6, 8388608, 8e9, 8589934592.0, 8e12, 8796093022208.0 };
    static char const *const u[10] = { "bits", "bytes", "kB", "KiB", "MB", "MiB", "GB", "GiB", "TB", "TiB" };
    if(find >= 3 && find <= 6) {            /* the size known: what makes it up */
        if(!read_dec(cs_txt(1), &a) || !read_dec(cs_txt(2), &b) || !read_dec(cs_txt(3), &c) || a <= 0 || b <= 0 || c <= 0)
            return cs_err("Fill in all three", "with numbers more than 0");
        int k = cs_opt(4);
        double all = c * mult[k], x = all / (a * b);
        num_text(a, s1); num_text(b, s2); num_text(c, s3);
        static char const *const what[4] = { "Seconds", "Sample rate", "Resolution", "Colour depth" };
        static char const *const by[4] = { "sample rate \xa9 resolution", "resolution \xa9 seconds", "sample rate \xa9 seconds", "width \xa9 height" };
        num_text(x, r);
        bool deep = find == 6;
        double whole = floor(x + 1e-9);
        if(deep || find == 5) {
            if(whole < 1) return cs_err("The size is too small:", "less than 1 bit for each");
            num_text(whole, r);
        }
        if(deep && whole <= 48) {
            char cols[48];
            num_text(pow(2, whole), cols);
            cs_answer("%s colours at most", cols);
            cs_answer("Colour depth %s bits", r);
        }
        else cs_answer("%s = %s%s", what[find - 3], r, find == 3 ? " s" : find == 4 ? " Hz" : " bits");
        cs_working();
        char t[48];
        num_text(all, t);
        if(k == 0) cs_say("Size = %s bits", t);
        else if(k == 1) cs_say("Size = %s \xa9 8 = %s bits", s3, t);
        else { char m[48]; num_text(mult[k] / 8, m); cs_say("Size = %s \xa9 %s \xa9 8 = %s bits", s3, m, t); }
        cs_say("%s = size \xb9 (%s)", what[find - 3], by[find - 3]);
        num_text(x, r);
        cs_say("= %s \xb9 (%s \xa9 %s) = %s", t, s1, s2, r);
        if((deep || find == 5) && whole != x) { num_text(whole, r); cs_say("Whole bits: %s", r); }
        if(deep && whole <= 48) { char cols[48]; num_text(pow(2, whole), cols); num_text(whole, r); cs_say("Colours = 2^%s = %s", r, cols); }
        cs_note(deep ? "Colour depth: the bits for one pixel; n bits give 2^n colours" : "Resolution: the bits for one sample; Hz: samples a second");
        return true;
    }
    if(find == 7) {                         /* the size of an image from how many colours it has */
        if(!read_dec(cs_txt(1), &a) || !read_dec(cs_txt(2), &b) || !read_dec(cs_txt(3), &c) || a <= 0 || b <= 0 || c < 2 || c > 4e9)
            return cs_err("Fill in all three", "(Colours: 2 or more)");
        int depth = 0;
        while(ldexp(1, depth) < c) depth++;
        num_text(a, s1); num_text(b, s2); num_text(c, s3);
        double all = a * b * depth;
        char kb[48];
        num_text(all, r); num_text(all / 8000, kb);
        cs_answer("%s bits = %s kB", r, kb);
        cs_working();
        char p2[48];
        num_text(ldexp(1, depth), p2);
        cs_say("Colour depth: 2^%d = %s, enough for %s colours: %d bits", depth, p2, s3, depth);
        cs_say("Size = width \xa9 height \xa9 colour depth");
        cs_say("= %s \xa9 %s \xa9 %d", s1, s2, depth);
        sizes(all);
        return true;
    }
    if(find == 2) {
        if(!read_dec(cs_txt(1), &a) || a < 0) return cs_err("Value: a number", NULL);
        int k = cs_opt(4);
        num_text(a, s1);
        num_text(a * mult[k] / 8, s2);
        cs_answer("%s %s = %s bytes", s1, u[k], s2);
        cs_working();
        cs_note("kilo, mega, giga, tera: \xa9 1000 each; kibi, mebi, gibi, tebi: \xa9 1024 each. 1 byte = 8 bits");
        sizes(a * mult[k]);
        return true;
    }
    if(!read_dec(cs_txt(1), &a) || !read_dec(cs_txt(2), &b) || !read_dec(cs_txt(3), &c) || a < 0 || b < 0 || c < 0)
        return cs_err("Fill in all three", "with numbers");
    num_text(a, s1); num_text(b, s2); num_text(c, s3);
    double bitsv = a * b * c;
    num_text(bitsv, r);
    if(find == 0) {
        char kb[48];
        num_text(bitsv / 8 / 1000, kb);
        cs_answer("%s bits = %s kB", r, kb);
        cs_working();
        cs_say("Size = sample rate \xa9 resolution \xa9 seconds");
        cs_say("= %s \xa9 %s \xa9 %s", s1, s2, s3);
        cs_note("(Hz = samples a second; resolution in bits a sample)");
    }
    else {
        char kb[48];
        num_text(bitsv / 8 / 1000, kb);
        cs_answer("%s bits = %s kB", r, kb);
        cs_working();
        cs_say("Size = width \xa9 height \xa9 colour depth");
        cs_say("= %s \xa9 %s \xa9 %s", s1, s2, s3);
        if(c == floor(c) && c <= 48) {
            char cols[48];
            num_text(pow(2, c), cols);
            cs_note("Colours: 2^%s = %s", s3, cols);
        }
        cs_note("(colour depth in bits a pixel; metadata not counted)");
    }
    sizes(bitsv);
    return true;
}

//--- Tool: parity, majority vote, BCD, check digits -------------------------------------------

static bool run_check(void)
{
    int find = cs_opt(0);
    char in[CS_VLEN], b[48];
    strip(cs_txt(1), in);
    if(find == 6) {
        static char it[40][20];
        int n = cs_list(cs_txt(1), it, 40);
        int64_t m, got = -1, sum = 0, x;
        if(n < 1) return cs_err("Data: numbers with commas", "e.g. 72,101,108 (at most 40)");
        if(!read_num(3, &m) || m < 2 || m > 1000000000) return cs_err("Divide By: 2 or more", "(256 for a checksum of 1 byte)");
        if(cs_txt(4)[0] && (!read_num(4, &got) || got < 0)) return cs_err("Received: the checksum sent", "(or empty)");
        char w2[300] = "", s[24], q[24], c[24];
        int k = 0;
        for(int i = 0; i < n; i++) {
            if(!read_int(it[i], &x) || x < 0 || x > 1000000000) return cs_err("Data: whole numbers", "0 or more, commas between");
            sum += x;
            CS_APP(w2, k, "%s%s", k ? " + " : "", it[i]);
        }
        i64_text(sum, s); i64_text(m, q); i64_text(sum % m, c);
        cs_answer("Checksum %s", c);
        if(got >= 0) cs_answer(got == sum % m ? "It matches: no error found" : "It does not match: an error");
        cs_working();
        cs_say("%s = %s", w2, s);
        cs_say("%s mod %s = %s", s, q, c);
        if(got >= 0) { char g[24]; i64_text(got, g); cs_say("Received %s, worked out %s: %s", g, c, got == sum % m ? "the same" : "different, so the data was changed: send it again"); }
        cs_note("The sender works it out from the data and sends it with the packet. The receiver does the same sum on what arrives: different = an error, ask for it again");
        cs_note("Not found: errors that cancel out, or two values swapped");
        return true;
    }
    if(find == 0) {
        uint64_t v;
        int n;
        if(!read_bin(in, &v, &n)) return cs_err("Data Bits: binary digits", "0 and 1");
        int ones = 0;
        for(int i = 0; i < n; i++) ones += (v >> i) & 1;
        bool even = cs_opt(2) == 0;
        int p = even ? ones % 2 : !(ones % 2);
        bits(v, n, b);
        cs_answer("Parity bit %d", p);
        cs_answer("With it in front: %d%s", p, b);
        cs_working();
        cs_say("1s in %s: %d (%s)", b, ones, ones % 2 ? "odd" : "even");
        if(even) cs_say("Even parity: the 1s in all the bits must be even, so the parity bit is %d", p);
        else cs_say("Odd parity: the 1s in all the bits must be odd, so the parity bit is %d", p);
        cs_note("A check counts the 1s again: wrong count = an error (two flipped bits are not seen)");
        return true;
    }
    if(find == 1) {
        uint64_t v;
        int n;
        if(!read_bin(in, &v, &n)) return cs_err("Bits Received: binary digits", "0 and 1");
        if(n % 3) return cs_err("Bits Received: each bit sent", "3 times (a multiple of 3)");
        char out[16], groups[200] = "";
        int k = 0, g = 0;
        for(int i = 0; i < n; i += 3) {
            int a = (v >> (n - 1 - i)) & 1, bb = (v >> (n - 2 - i)) & 1, c = (v >> (n - 3 - i)) & 1;
            int m = a + bb + c >= 2;
            out[g++] = (char)('0' + m);
            CS_APP(groups, k, "%s%d%d%d>%d%s", k ? " " : "", a, bb, c, m, (a == bb && bb == c) ? "" : "*");
        }
        out[g] = 0;
        cs_answer("Data: %s", out);
        cs_working();
        cs_say("Each group of 3 gives the bit most of them are:");
        cs_say("%s", groups);
        cs_note("* a group that disagreed: an error corrected");
        return true;
    }
    if(find == 2) {
        int64_t x;
        if(!read_int(in, &x) || x < 0) return cs_err("Number: a whole number", "0 or more (denary)");
        char ds[24], out[200] = "", work[200] = "";
        i64_text(x, ds);
        int k = 0, w = 0;
        for(char const *p = ds; *p; p++) {
            bits((uint64_t)(*p - '0'), 4, b);
            CS_APP(out, k, "%s%s", k ? " " : "", b);
            CS_APP(work, w, "%s%c=%s", w ? ", " : "", *p, b);
        }
        cs_answer("BCD: %s", out);
        cs_working();
        cs_say("Each denary digit in 4 bits: %s", work);
        cs_note("BCD codes each digit on its own (not the whole number in binary)");
        return true;
    }
    if(find == 3) {
        uint64_t v;
        int n;
        if(!read_bin(in, &v, &n)) return cs_err("BCD: binary digits", "0 and 1");
        if(n % 4) return cs_err("BCD: groups of 4 bits", NULL);
        char out[16], work[200] = "";
        int w = 0;
        for(int i = 0; i < n; i += 4) {
            int d = (int)((v >> (n - 4 - i)) & 15);
            if(d > 9) return cs_err("Not BCD: a group is", "more than 9 (1010 to 1111)");
            out[i / 4] = (char)('0' + d);
            bits((uint64_t)d, 4, b);
            CS_APP(work, w, "%s%s=%d", w ? ", " : "", b, d);
        }
        out[n / 4] = 0;
        cs_answer("Denary: %s", out);
        cs_working();
        cs_say("Each 4 bits is one digit: %s", work);
        return true;
    }
    int need = find == 4 ? 12 : 9;
    if((int)strlen(in) != need) return cs_err(find == 4 ? "Type the first 12 digits" : "Type the first 9 digits", NULL);
    for(int i = 0; i < need; i++) if(in[i] < '0' || in[i] > '9') return cs_err("Digits 0-9 only", NULL);
    int sum = 0;
    char work[200] = "";
    int w = 0;
    for(int i = 0; i < need; i++) {
        int d = in[i] - '0', wt = find == 4 ? (i % 2 ? 3 : 1) : 10 - i;
        sum += d * wt;
        CS_APP(work, w, "%s%d\xa9%d", w ? "+" : "", d, wt);
    }
    if(find == 4) {
        int c = (10 - sum % 10) % 10;
        cs_answer("Check digit %d", c);
        cs_answer("ISBN %s%d", in, c);
        cs_working();
        cs_note("Weights 1, 3, 1, 3, ...; the total with the check digit is a multiple of 10");
        cs_say("%s = %d", work, sum);
        cs_say("%d mod 10 = %d; (10 - %d) mod 10 = %d", sum, sum % 10, sum % 10, c);
    }
    else {
        int c = (11 - sum % 11) % 11;
        cs_answer("Check digit %c", c == 10 ? 'X' : '0' + c);
        cs_answer("ISBN %s%c", in, c == 10 ? 'X' : '0' + c);
        cs_working();
        cs_note("Weights 10, 9, ..., 2; the total with the check digit (weight 1) is a multiple of 11");
        cs_say("%s = %d", work, sum);
        cs_say("%d mod 11 = %d; (11 - %d) mod 11 = %d%s", sum, sum % 11, sum % 11, c, c == 10 ? " (written X)" : "");
    }
    cs_note("A receiver works the same sum: a different digit = an error");
    return true;
}

//--- Tool: character codes ------------------------------------------------------------------

static char const *const ctrl[33] = { "NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "BEL", "BS (backspace)", "TAB",
    "LF (new line)", "VT", "FF", "CR (return)", "SO", "SI", "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB",
    "CAN", "EM", "SUB", "ESC (escape)", "FS", "GS", "RS", "US", "space" };

static void code_lines(int c)
{
    char b[48], h[12];
    bits((uint64_t)c, c < 128 ? 7 : c < 256 ? 8 : 16, b);
    hex((uint64_t)c, c < 256 ? 8 : 16, h);
    cs_say("Denary %d, hex %s", c, h);
    cs_say("Binary %s%s", b, c < 128 ? " (7-bit ASCII)" : "");
    if(c < 128) {
        bits((uint64_t)c, 8, b);
        cs_say("In a byte: %s", b);
    }
    cs_say("Unicode U+%04X%s", c, c < 128 ? " (the first 128 are ASCII's)" : "");
    if(c >= 'A' && c <= 'Z') cs_note("Lower case: add 32 (%c = %d)", c + 32, c + 32);
    if(c >= 'a' && c <= 'z') cs_note("Upper case: take 32 (%c = %d)", c - 32, c - 32);
    if(c >= '0' && c <= '9') cs_note("The digit's code is not its value: '%c' = %d", c, c);
}

static bool run_char(void)
{
    if(cs_opt(0) == 0) {
        char const *s = cs_txt(1);
        if(!s[0]) return cs_err("Character: type one", "(letters: ALPHA then the key)");
        int c = (unsigned char)s[0];
        if(s[1]) return cs_err("One character only", NULL);
        if(c == 0xA9 || c == 0xB9 || c == 0x87) c = c == 0xA9 ? '*' : c == 0xB9 ? '/' : '-';
        cs_answer("'%c' = %d", c, c);
        cs_working();
        code_lines(c);
        return true;
    }
    uint64_t v;
    int n;
    int64_t x;
    int in = cs_opt(3);
    if(in == 0) { if(!read_int(cs_txt(2), &x) || x < 0 || x > 0xffff) return cs_err("Code: 0 to 65535", NULL); }
    else if(in == 1) { if(!read_bin(cs_txt(2), &v, &n) || v > 0xffff) return cs_err("Code: binary digits", "0 and 1"); x = (int64_t)v; }
    else { if(!read_hex(cs_txt(2), &v, &n) || v > 0xffff) return cs_err("Code: hex digits", "0-9, A-F"); x = (int64_t)v; }
    int c = (int)x;
    if(c < 33 || c == 127) cs_answer("%d = %s", c, c == 127 ? "DEL" : ctrl[c]);
    else if(c < 127) cs_answer("%d = '%c'", c, c);
    else cs_answer("%d: not ASCII (0 to 127)", c);
    cs_working();
    code_lines(c);
    if(c < 32 || c == 127) cs_note("0-31 and 127: control codes, not printed");
    return true;
}

//--- Tool: how many values, the memory an address bus reaches, an instruction's parts -------------------

static bool run_bits(void)
{
    int find = cs_opt(0);
    int64_t a, b = 0, c = 0;
    char t[48], s[48];
    if(!read_num(1, &a) || a < 0) return cs_err("Fill in the numbers", "(whole numbers)");
    if(find == 1) {
        if(a < 1) return cs_err("Different Values: 1 or more", NULL);
        int n = 0;
        while(n < 62 && ((int64_t)1 << n) < a) n++;
        num_text((double)a, s);
        cs_answer("%d bit%s", n, n == 1 ? "" : "s");
        cs_working();
        if(n) { num_text(ldexp(1, n - 1), t); cs_say("2^%d = %s: %s", n - 1, t, "not enough"); }
        num_text(ldexp(1, n), t);
        cs_say("2^%d = %s: enough for %s", n, t, s);
        return true;
    }
    if(a > 64) return cs_err("At most 64 bits here", NULL);
    num_text(ldexp(1, (int)a), t);
    if(find == 0) {
        if(a < 1) return cs_err("Bits: 1 or more", NULL);
        cs_answer("%s different values", t);
        cs_working();
        cs_say("2^%d = %s", (int)a, t);
        num_text(ldexp(1, (int)a) - 1, s);
        cs_say("Unsigned: 0 to %s", s);
        if(a > 1) {
            char m[48];
            num_text(ldexp(1, (int)a - 1), m);
            num_text(ldexp(1, (int)a - 1) - 1, s);
            cs_say("Two's complement: -%s to %s", m, s);
        }
        cs_note("One more bit: twice as many values");
        return true;
    }
    if(!read_num(2, &b) || b < 0 || b > 64) return cs_err(find == 2 ? "Word Length: bits in a location" : "Mode Bits: 0 or more", NULL);
    if(find == 2) {
        if(a < 1 || b < 1) return cs_err("1 or more of each", NULL);
        cs_answer("%s memory locations", t);
        double all = ldexp(1, (int)a) * (double)b;
        num_text(all / 8, s);
        cs_answer("%s bytes", s);
        static char const *const un[] = { "KiB", "MiB", "GiB", "TiB" };
        for(int i = 3; i >= 0; i--) if(all / 8 >= ldexp(1, 10 * (i + 1))) { num_text(ldexp(all / 8, -10 * (i + 1)), s); cs_answer("%s %s", s, un[i]); break; }
        cs_working();
        cs_say("Addresses: 2^%d = %s", (int)a, t);
        cs_say("Each location holds %d bits", (int)b);
        num_text(all, s);
        cs_say("%s \xa9 %d = %s bits", t, (int)b, s);
        sizes(all);
        cs_note("One more address line: twice the memory. A wider data bus: more bits moved at a time, not more memory");
        return true;
    }
    if(!read_num(3, &c) || c < 0 || c > 64 || a < 1) return cs_err("Operand Bits: 0 to 64", NULL);
    cs_answer("%s different opcodes", t);
    num_text(ldexp(1, (int)c), s);
    cs_answer("Operand: %s values or addresses", s);
    cs_working();
    cs_say("Instruction: %d + %d + %d = %d bits", (int)a, (int)b, (int)c, (int)(a + b + c));
    cs_say("Opcode %d bits: 2^%d = %s instructions", (int)a, (int)a, t);
    if(b) { num_text(ldexp(1, (int)b), t); cs_say("Addressing mode %d bit%s: 2^%d = %s modes", (int)b, b == 1 ? "" : "s", (int)b, t); }
    cs_say("Operand %d bits: 2^%d = %s", (int)c, (int)c, s);
    if(c) { num_text(ldexp(1, (int)c) - 1, t); cs_say("Immediate: a value from 0 to %s", t); cs_say("Direct: an address from 0 to %s", t); }
    return true;
}

static cs_tool_t const tools[] = {
    [T_CONVERT] = { "Binary, Denary, Hex", "Convert a Number", "number base bases convert conversion decimal hexadecimal two's twos complement sign magnitude unsigned signed", N_(f_convert), f_convert, run_convert, .list = "Binary, Hex" },
    [T_ARITH] = { "Binary +, -, \xa9", "Binary Arithmetic", "binary addition subtraction multiplication add subtract multiply two's twos complement carry overflow", N_(f_arith), f_arith, run_arith },
    [T_FLOAT] = { "Floating Point", "Floating Point", "mantissa exponent normalise normalised normalized normalisation underflow overflow absolute relative rounding error precision range", N_(f_float), f_float, run_float, s_float },
    [T_FIXED] = { "Fixed Point", "Fixed Point", "binary fraction point", N_(f_fixed), f_fixed, run_fixed, s_fixed },
    [T_SHIFT] = { "Shifts and Masks", "Shifts and Masks", "bitwise logical arithmetic circular shift mask and or xor", N_(f_shift), f_shift, run_shift, s_shift },
    [T_SIZE] = { "File Size, Units", "File Size and Units", "sound image bitmap sample sampling rate resolution colour depth colours pixels storage kibibyte mebibyte gibibyte kilobyte megabyte gigabyte bytes duration recording", N_(f_size), f_size, run_size, s_size, l_size },
    [T_CHECK] = { "Parity, Checksum, Digits", "Error Checking", "parity bit majority voting check digit checksum bcd isbn error detection correction", N_(f_check), f_check, run_check, s_check, l_check, .list = "Parity, Checksum" },
    [T_CHAR] = { "Character Codes (ASCII)", "Character Codes", "ascii unicode character code", N_(f_char), f_char, run_char, s_char, .list = "Character Codes" },
    [T_BITS] = { "Bits, Buses, Opcodes", "Bits, Buses, Opcodes", "address bus data bus width word length opcode operand instruction addressable memory locations how many bits values", N_(f_bits), f_bits, run_bits, s_bits, l_bits, .list = "Buses, Opcodes" },
};
cs_topic_t const cs_basen = { "Binary, Files, Bits", N_(tools), tools, .list = "Binary, Files" };
CS_KEEP(cs_basen);
