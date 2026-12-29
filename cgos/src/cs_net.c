/* CG100+: Computer Science > Networks, Ciphers (AQA 7517, 4.5.6.9, 4.5.6.10 and 4.9; cs.h): IP addresses and subnet masks, bit
   rates, the Caesar and Vernam ciphers, run-length and dictionary compression. */
#include "cs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)

//--- IP addresses -------------------------------------------------------------------------------------

static cs_field_t const f_ip[] = { { "IP Address=", CF_TEXT, NULL, "" }, { "Mask/Bits=", CF_TEXT, NULL, "255.255.255.0" }, { "Other IP=", CF_TEXT, NULL, "" } };
static bool dotted(char const *s, uint32_t *v)
{
    uint32_t r = 0;
    for(int i = 0; i < 4; i++) {
        int n = 0, x = 0;
        while(*s >= '0' && *s <= '9' && n < 4) { x = 10 * x + *s++ - '0'; n++; }
        if(!n || n > 3 || x > 255) return false;
        r = r << 8 | (uint32_t)x;
        if(i < 3 ? *s++ != '.' : *s != 0) return false;
    }
    *v = r;
    return true;
}
static char const *ipt(uint32_t v)
{
    static char t[4][20];
    static int k;
    k = (k + 1) % 4;
    snprintf(t[k], 20, "%d.%d.%d.%d", (int)(v >> 24), (int)(v >> 16 & 255), (int)(v >> 8 & 255), (int)(v & 255));
    return t[k];
}
static void ipbits(char const *lab, uint32_t v)
{
    char t[40];
    int k = 0;
    for(int i = 31; i >= 0; i--) { t[k++] = (char)('0' + (v >> i & 1)); if(i % 8 == 0 && i) t[k++] = '.'; }
    t[k] = 0;
    cs_say("%s", lab);
    cs_put(0, t);
}
static bool run_ip(void)
{
    uint32_t ip, mask, other;
    long n;
    if(!dotted(cs_txt(0), &ip)) return cs_err("IP Address: four numbers,", "0 to 255, e.g. 192.168.2.3");
    if(cs_int(cs_txt(1), &n)) { if(n < 1 || n > 32) return cs_err("Bits: 1 to 32", NULL); mask = n == 32 ? ~0u : ~(~0u >> n); }
    else if(!dotted(cs_txt(1), &mask)) return cs_err("Mask: 255.255.255.0, or how", "many bits the network ID has");
    if(!mask || (~mask & (~mask + 1))) return cs_err("Not a subnet mask:", "in binary it is 1s, then 0s");
    int ones = __builtin_popcount(mask), hb = 32 - ones;
    uint32_t net = ip & mask;
    cs_answer("Network ID %s", ipt(net));
    if(cs_txt(2)[0]) {
        if(!dotted(cs_txt(2), &other)) return cs_err("Other IP: four numbers,", "0 to 255");
        cs_answer((other & mask) == net ? "Same subnet: sent directly" : "Another subnet: sent to the router");
    }
    cs_working();
    ipbits("IP address:", ip);
    char l[60];
    snprintf(l, sizeof l, "Subnet mask %s:", ipt(mask));
    ipbits(l, mask);
    snprintf(l, sizeof l, "AND, network ID %s:", ipt(net));
    ipbits(l, net);
    if(cs_txt(2)[0]) {
        cs_say("%s AND the mask = %s", ipt(other), ipt(other & mask));
        cs_note((other & mask) == net ? "The same network ID: on the same subnet, so the packet goes straight there" : "A different network ID: not on this subnet, so the packet goes to the router (the gateway)");
    }
    cs_say("Network ID: %d bits. Host ID: %d bits", ones, hb);
    if(hb >= 2) {
        double all = ldexp(1, hb);
        cs_say("Hosts: 2^%d - 2 = %.0f", hb, all - 2);
        cs_say("From %s to %s", ipt(net + 1), ipt((net | ~mask) - 1));
        cs_say("Broadcast address: %s", ipt(net | ~mask));
        cs_note("- 2: all 0s is the network itself, all 1s is the broadcast address");
    }
    uint32_t a = ip >> 24, b = ip >> 16 & 255;
    if(a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168)) cs_note("A private (non-routable) address: NAT swaps it for the router's public one");
    return true;
}

//--- Bit rate -----------------------------------------------------------------------------------------

static cs_field_t const f_rate[] = { { "Find", CF_CHOICE, "Bit Rate from Baud Rate|Time to Send a File|Fastest Bit Rate Needed", "0" }, { "", CF_NUM, NULL, "" }, { "", CF_NUM, NULL, "" },
    { "File In", CF_CHOICE, "bits|bytes|kB|KiB|MB|MiB|GB|GiB", "4" }, { "Rate In", CF_CHOICE, "bit/s|kbit/s|Mbit/s|Gbit/s", "2" } };
static bool s_rate(int i) { int c = cs_opt(0); return i == 3 ? c > 0 : i == 4 ? c == 1 : true; }
static char const *l_rate(int i)
{
    static char const *const l[3][2] = { { "Baud Rate=", "Different Signals=" }, { "File Size=", "Bit Rate=" }, { "File Size=", "Seconds=" } };
    return i == 1 || i == 2 ? l[cs_opt(0)][i - 1] : NULL;
}
static bool rnum(int i, double *v) { char *e; char const *s = cs_txt(i); *v = strtod(s, &e); return *s && *s != '-' && !*e && *v > 0; }
static bool run_rate(void)
{
    double a, b;
    if(!rnum(1, &a) || !rnum(2, &b)) return cs_err("Fill in both", "with numbers more than 0");
    if(!cs_opt(0)) {
        int n = 0;
        while(n < 40 && ldexp(1, n + 1) <= b) n++;
        if(b < 2 || ldexp(1, n) != b) return cs_err("Different Signals: 2, 4, 8, 16...", "(a power of 2)");
        cs_answer("Bit rate %.10g bit/s", a * n);
        cs_working();
        cs_say("%.0f different signals = 2^%d: %d bit%s in each signal", b, n, n, n == 1 ? "" : "s");
        cs_say("Bit rate = baud rate \xa9 bits per signal");
        cs_say("= %.10g \xa9 %d = %.10g bit/s", a, n, a * n);
        cs_note("Baud rate: signal changes a second. Bit rate: bits a second. Bandwidth: the range of frequencies the medium can carry; more bandwidth, a higher bit rate");
        return true;
    }
    static double const m[] = { 1, 8, 8e3, 8192, 8e6, 8388608, 8e9, 8589934592.0 };
    double all = a * m[cs_opt(3)];
    if(cs_opt(0) == 1) {
        double r = b * pow(1000, cs_opt(4));
        char t[24];
        cs_num(t, sizeof t, all / r);
        cs_answer("%s seconds", t);
        cs_working();
        cs_say("File: %.15g bits", all);
        cs_say("Rate: %.15g bit/s", r);
        cs_say("Time = bits \xb9 bit rate = %s s", t);
        if(all / r > 120) cs_say("= %.4g minutes", all / r / 60);
        cs_note("Latency, the delay before the first bit arrives, is added to it");
        return true;
    }
    char t[24];
    cs_num(t, sizeof t, all / b / 1e6);
    cs_answer("%s Mbit/s", t);
    cs_working();
    cs_say("File: %.15g bits", all);
    cs_say("Bit rate = bits \xb9 seconds = %.10g bit/s", all / b);
    return true;
}

//--- Ciphers ------------------------------------------------------------------------------------------

static cs_field_t const f_caesar[] = { { "Text:", CF_WORD, NULL, "" }, { "Do", CF_CHOICE, "Encrypt|Decrypt|Try Every Key", "0" }, { "Key=", CF_NUM, NULL, "3" } };
static bool s_caesar(int i) { return i != 2 || cs_opt(1) != 2; }
static void caesar(char const *s, int k, char *o)
{
    for(; *s; s++) *o++ = *s >= 'A' && *s <= 'Z' ? (char)('A' + (*s - 'A' + k + 26) % 26) : *s;
    *o = 0;
}
static bool run_caesar(void)
{
    char o[CS_VLEN], al[27], sh[27];
    long k;
    if(!cs_txt(0)[0]) return cs_err("Type the text", "ALPHA, then a letter's key");
    if(cs_opt(1) == 2) {
        cs_note("The one that reads as words is the message:");
        for(int i = 1; i < 26; i++) { caesar(cs_txt(0), -i, o); cs_say("%d%s %s", i, i < 10 ? " " : "", o); }
        cs_note("Only 25 keys: a Caesar cipher is broken by trying them all, or by counting letters (E is the commonest in English)");
        return true;
    }
    if(!cs_int(cs_txt(2), &k) || k < -25 || k > 25) return cs_err("Key: how many places,", "1 to 25");
    int d = cs_opt(1) ? -(int)k : (int)k;
    d = (d + 26) % 26;
    caesar(cs_txt(0), d, o);
    cs_answer("%s", o);
    cs_working();
    for(int i = 0; i < 26; i++) { al[i] = (char)('A' + i); sh[i] = (char)('A' + (i + d) % 26); }
    al[26] = sh[26] = 0;
    cs_put(0, al);
    cs_put(0, sh);
    cs_note(cs_opt(1) ? "Each letter goes back %ld; before A it goes on from Z" : "Each letter goes on %ld; past Z it goes on from A", k);
    cs_note(cs_opt(1) ? "In code: ((code - 65 - key + 26) MOD 26) + 65" : "In code: ((code - 65 + key) MOD 26) + 65");
    return true;
}

static cs_field_t const f_vern[] = { { "Text:", CF_WORD, NULL, "" }, { "Text Is", CF_CHOICE, "Letters|Binary", "0" }, { "Key:", CF_WORD, NULL, "" }, { "Key Is", CF_CHOICE, "Letters|Binary", "0" }, { "Code", CF_CHOICE, "7-bit ASCII|8-bit ASCII|5-bit, A=0", "0" } };
static bool s_vern(int i) { return i != 4 || !cs_opt(1) || !cs_opt(3); }
/* to bits; the number, -1: said why */
static int vbits(char const *s, bool bin, int w, char *o, int size)
{
    int n = 0;
    for(; *s; s++) {
        if(*s == ' ' && bin) continue;
        if(bin) { if(*s != '0' && *s != '1') { cs_err("Binary: 0s and 1s", NULL); return -1; } if(n < size - 1) o[n++] = *s; continue; }
        int c = w == 5 ? *s - 'A' : *s;
        if(w == 5 && (c < 0 || c > 25)) { cs_err("5-bit: letters A to Z only", NULL); return -1; }
        for(int b = w - 1; b >= 0; b--) if(n < size - 1) o[n++] = (char)('0' + (c >> b & 1));
    }
    o[n] = 0;
    return n;
}
static bool run_vern(void)
{
    static char p[CS_VLEN * 8 + 1], k[CS_VLEN * 8 + 1];
    static int const wd[3] = { 7, 8, 5 };
    int w = wd[cs_opt(4)];
    if(cs_opt(1) && cs_opt(3)) w = 8;
    if(!cs_txt(0)[0] || !cs_txt(2)[0]) return cs_err("Type the text and the key", NULL);
    int n = vbits(cs_txt(0), cs_opt(1), w, p, sizeof p), m = n < 0 ? -1 : vbits(cs_txt(2), cs_opt(3), w, k, sizeof k);
    if(m < 0) return false;
    if(m < n) return cs_err("The key must be at least", "as long as the text");
    char o[CS_VLEN * 8 + 1];
    for(int i = 0; i < n; i++) o[i] = p[i] == k[i] ? '0' : '1';
    o[n] = 0;
    bool whole = n % w == 0 && !(cs_opt(1) && cs_opt(3));
    char ch[CS_VLEN + 1] = "";
    bool seen = whole;
    for(int i = 0; whole && i < n / w; i++) {
        int c = 0;
        for(int b = 0; b < w; b++) c = 2 * c + o[i * w + b] - '0';
        if(w == 5) c += 'A';
        ch[i] = (char)c; ch[i + 1] = 0;
        if(c < 32 || c > 126 || (w == 5 && c > 'Z')) seen = false;
    }
    if(n <= 32) cs_answer("%s", o);
    else {                                               /* too long for one row: in groups, a character each */
        char g[CS_VLEN * 9 + 1];
        int j = 0;
        for(int i = 0; i < n; i++) { if(i && i % w == 0) g[j++] = ' '; g[j++] = o[i]; }
        g[j] = 0;
        cs_answer("%s", g);
    }
    if(seen) cs_answer("As characters: %s", ch);
    cs_working();
    for(int i = 0; i < n; i += w) {
        char a[10], b[10], c[10], l[20] = "Text", kl[20] = "Key";
        int z = n - i < w ? n - i : w;
        memcpy(a, p + i, z); a[z] = 0;
        memcpy(b, k + i, z); b[z] = 0;
        memcpy(c, o + i, z); c[z] = 0;
        if(!cs_opt(1)) snprintf(l, sizeof l, "Text %c", cs_txt(0)[i / w]);
        if(!cs_opt(3)) snprintf(kl, sizeof kl, "Key %c", cs_txt(2)[i / w]);
        cs_row(l, a, 10);
        cs_row(kl, b, 10);
        cs_row("XOR", c, 10);
        if(i + w < n) cs_put(0, "");
    }
    cs_note("XOR: 1 where the bits differ. The same key on the result gives the text back");
    cs_note("Perfect security only if the key is truly random, at least as long as the text, used once and kept secret (a one-time pad)");
    return true;
}

//--- Compression --------------------------------------------------------------------------------------

static cs_field_t const f_comp[] = { { "Data:", CF_WORD, NULL, "" }, { "More:", CF_WORD, NULL, "" }, { "Method", CF_CHOICE, "Run-Length Encoding|Dictionary (Words)", "0" }, { "Bits for a Value=", CF_NUM, NULL, "8" }, { "Bits for a Run=", CF_NUM, NULL, "8" } };
static bool s_comp(int i) { return i != 4 || !cs_opt(2); }
static bool run_comp(void)
{
    static char d[2 * CS_VLEN + 1];
    long vb, rb;
    char const *a0 = cs_txt(0), *a1 = cs_txt(1);
    /* (the numbers go on in More: with a comma between, unless Data was filled to its end, where a number may be cut in two) */
    bool sep = a1[0] && strchr(a0, ',') && strlen(a0) < CS_VLEN - 1 && a0[strlen(a0) - 1] != ',' && a1[0] != ',';
    snprintf(d, sizeof d, "%s%s%s", a0, sep ? "," : "", a1);
    int n = (int)strlen(d);
    if(!n) return cs_err("Type the data", cs_opt(2) ? "words with spaces: ALPHA, then the . key" : "AAABBBBBC, or 24,24,253,7,7");
    if(!cs_int(cs_txt(3), &vb) || vb < 1 || vb > 64) return cs_err("Bits for a Value: 1 to 64", "(a character: 8)");
    char t[500] = "", u[500] = "";
    int k = 0, k2 = 0;
    if(!cs_opt(2)) {
        if(!cs_int(cs_txt(4), &rb) || rb < 1 || rb > 32) return cs_err("Bits for a Run: 1 to 32", NULL);
        if(strchr(d, ',')) {                             /* values with commas between: the colours of pixels */
            char const *v[2 * CS_VLEN];
            int vl[2 * CS_VLEN], nv = 0, runs = 0;
            for(char const *p = d; *p; ) {
                while(*p == ' ' || *p == ',') p++;
                if(!*p) break;
                v[nv] = p;
                vl[nv] = (int)strcspn(p, ", ");
                p += vl[nv++];
            }
            if(!nv) return cs_err("Type the data", "e.g. 24,24,24,253,7,7");
            char w[1000] = "";
            for(int i = 0; i < nv; ) {
                int j = i;
                while(j < nv && vl[j] == vl[i] && !strncmp(v[j], v[i], vl[i])) j++;
                for(int left = j - i; left > 0; runs++) {
                    int most = rb >= 16 ? 65535 : (1 << rb) - 1, one = left > most ? most : left;
                    char x[CS_VLEN * 2 + 1];
                    memcpy(x, v[i], vl[i]);
                    x[vl[i]] = 0;
                    CS_APP(w, k, "%s%d, %s", k ? ", " : "", one, x);
                    left -= one;
                }
                i = j;
            }
            long was = nv * vb, now = runs * (vb + rb);
            if(vb % 8 == 0 && rb % 8 == 0) cs_answer("Before %ld bytes, after %ld bytes", was / 8, now / 8);
            cs_answer("%s", w);
            cs_working();
            cs_say("%d runs: how many times it comes in a row, then the value", runs);
            cs_say("Before: %d values \xa9 %ld = %ld bits", nv, vb, was);
            cs_say("After: %d \xa9 (%ld + %ld) = %ld bits", runs, rb, vb, now);
            if(now < was) cs_say("Saved %ld bits, %.3g%%", was - now, 100.0 * (was - now) / was);
            else cs_say("Not smaller: most runs are too short, a run of 1 takes twice the room");
            cs_note("Lossless: the data comes back exactly. Good for long runs of one value (a drawing), bad for photos and text");
            return true;
        }
        int runs = 0, longest = 0;
        for(int i = 0; i < n; ) {
            int j = i;
            while(j < n && d[j] == d[i]) j++;
            int left = j - i;
            if(left > longest) longest = left;
            while(left > 0) {                           /* a run too long for its bits is written as two */
                int most = rb >= 16 ? 65535 : (1 << rb) - 1, one = left > most ? most : left;
                CS_APP(t, k, "%s%c %d", k ? ", " : "", d[i], one);
                CS_APP(u, k2, "%d%c", one, d[i]);
                left -= one;
                runs++;
            }
            i = j;
        }
        long was = n * vb, now = runs * (vb + rb);
        cs_answer("%s", t);
        cs_working();
        cs_say("%d runs: a value and how many times it comes in a row (also written %s)", runs, u);
        cs_say("Before: %d \xa9 %ld = %ld bits", n, vb, was);
        cs_say("After: %d \xa9 (%ld + %ld) = %ld bits", runs, vb, rb, now);
        if(now < was) cs_say("Saved %ld bits, %.3g%%", was - now, 100.0 * (was - now) / was);
        else cs_say("Not smaller: the runs are too short");
        cs_note("Lossless: the data comes back exactly. Good for long runs of one value (a drawing), bad for photos and text");
        return true;
    }
    char const *w[24];
    int len[24], nw = 0, words = 0;
    for(char const *p = d; *p; ) {
        while(*p == ' ') p++;
        if(!*p) break;
        int l = (int)strcspn(p, " "), at = -1;
        for(int i = 0; i < nw; i++) if(len[i] == l && !strncmp(w[i], p, l)) at = i;
        if(at < 0) { if(nw == 24) return cs_err("At most 24 different words", NULL); w[at = nw] = p; len[nw++] = l; }
        CS_APP(t, k, "%s%d", k ? " " : "", at + 1);
        words++;
        p += l;
    }
    int bits = 1, chars = 0;
    while((1 << bits) < nw) bits++;
    cs_answer("%s", t);
    cs_working();
    cs_tab(2);
    cs_cell("Token"); cs_cell("Word");
    for(int i = 0; i < nw; i++) { char a[CS_VLEN * 2]; memcpy(a, w[i], len[i]); a[len[i]] = 0; cs_cell("%d", i + 1); cs_cell("%s", a); chars += len[i]; }
    cs_tab_end();
    cs_say("Before: %d characters \xa9 %ld = %ld bits", n, vb, n * vb);
    cs_say("%d words, %d different: %d bits a token are enough", words, nw, bits);
    cs_say("After: %d \xa9 %d + the dictionary, %d \xa9 %ld = %ld bits", words, bits, chars, vb, words * bits + chars * vb);
    cs_note("Good for text: the same words come again, but not next to each other, where run-length encoding would need them");
    cs_note("The dictionary has to be sent too, so a short text can get larger. Lossless: the text comes back exactly");
    return true;
}

static cs_tool_t const tools[] = {
    { "IP Address, Subnet", "IP and Subnet Mask", "ip address subnet mask network id host broadcast ipv4 router private", N_(f_ip), f_ip, run_ip, NULL, NULL, "192.168.37.9;20;192.168.50.1" },
    { "Bit Rate, Baud Rate", "Bit Rate", "bit rate baud rate bandwidth latency transmission time data signals", N_(f_rate), f_rate, run_rate, s_rate, l_rate, "0;1200;16;4;2", .list = "Bit and Baud Rate" },
    { "Caesar Cipher", "Caesar Cipher", "caesar cipher encryption encrypt decrypt key plaintext ciphertext", N_(f_caesar), f_caesar, run_caesar, s_caesar, NULL, "HELLO;0;3" },
    { "Vernam Cipher", "Vernam Cipher", "vernam cipher one-time pad xor encryption encrypt decrypt perfect security", N_(f_vern), f_vern, run_vern, s_vern, NULL, "HI;0;QZ;0;0" },
    { "Compression", "Compression", "run length encoding rle dictionary compression lossless lossy", N_(f_comp), f_comp, run_comp, s_comp, NULL, "WWWWBBBWWWWWWB;;0;8;8" },
};
cs_topic_t const cs_net = { "Networks, Ciphers", N_(tools), tools };
CS_KEEP(cs_net);
