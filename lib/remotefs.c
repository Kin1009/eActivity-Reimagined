/* cg: the calculator's files over the remote link (V110FIXES).

   Sayer, 21 Dec: "link mode on CG+ is supposed to give full access". cg100-remote lists, reads and
   removes files while the add-in runs, with no USB Flash mode ("put" writes them: putrecv.c).

   A file call needs the link closed, so a request and its answer are two messages:
     "fs"  text: "ls FOLDER" (or "ls"), "get OFFSET NAME", "rm NAME"; answered "fs" at once,
           then the link closes, the call is made and the link opens again;
     "fsr" once the laptop has found the link again: the answer, kept in RAM until the next
           "fs": a "cg" / "fsr" message, a line of text up to a newline, then the bytes.
   "ls": a line per entry, "<size> NAME" or "- NAME" for a folder.
   "get": at most FS_PART bytes from OFFSET; "ok <bytes here> <the file's size>": the laptop asks on.
   Names are lib/files.c's: "CG100P.LOG", "Capt\\Capt01.bmp". */
#include "cg.h"
#include "remotefs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS_PART (128u << 10)
#define FS_LIST 128             /* entries in a listing */

static struct { char op; uint32_t at; char name[80]; } g_req;
static char g_text[40] = "error 1";
static uint8_t *g_data;
static uint32_t g_n;

bool fs_ask(char const *r)
{
    g_req.op = 0;
    uint32_t at = 0;
    char op;
    if(!strncmp(r, "ls", 2) && (r[2] == ' ' || !r[2])) { op = 'l'; r += r[2] ? 3 : 2; }
    else if(!strncmp(r, "rm ", 3)) { op = 'r'; r += 3; }
    else if(!strncmp(r, "get ", 4)) {
        op = 'g';
        char *e;
        at = strtoul(r + 4, &e, 10);
        if(e == r + 4 || *e != ' ') return false;
        r = e + 1;
    }
    else return false;
    if(strlen(r) >= sizeof g_req.name || (op != 'l' && !*r)) return false;
    strcpy(g_req.name, r);
    g_req.at = at;
    g_req.op = op;
    return true;
}

static void fail(int rc) { snprintf(g_text, sizeof g_text, "error %d", rc < 0 ? rc : 1); }

void fs_run(void)
{
    char op = g_req.op;
    g_req.op = 0;
    free(g_data);
    g_data = NULL;
    g_n = 0;
    if(op == 'r') {
        /* (lib's file_delete says 0 for a file that is not there: say so instead) */
        int rc = file_size(g_req.name);
        if(rc >= 0) rc = file_delete(g_req.name);
        if(rc < 0) fail(rc); else strcpy(g_text, "ok 0 0");
    }
    else if(op == 'g') {
        int size = file_size(g_req.name);
        if(size < 0) { fail(size); return; }
        uint32_t left = g_req.at < (uint32_t)size ? (uint32_t)size - g_req.at : 0;
        uint32_t want = left < FS_PART ? left : FS_PART;
        while(want && !(g_data = malloc(want))) want = want > 4096 ? want / 2 : 0;
        if(left && !want) { fail(-2); return; }
        int rc = want ? file_read_part(g_req.name, g_req.at, g_data, want) : 0;
        if(rc != (int)want) { free(g_data); g_data = NULL; fail(rc < 0 ? rc : -1); return; }
        g_n = want;
        snprintf(g_text, sizeof g_text, "ok %u %u", (unsigned)want, (unsigned)size);
    }
    else if(op == 'l') {
        file_find_t *e = malloc(FS_LIST * sizeof *e);
        g_data = malloc(FS_LIST * (FILE_NAME_MAX + 13));
        char pat[sizeof g_req.name + 2];
        snprintf(pat, sizeof pat, g_req.name[0] ? "%s\\*" : "%s*", g_req.name);
        int n = e && g_data ? file_find_all(pat, e, FS_LIST) : -2;
        for(int i = 0; i < n; i++) {
            char *d = (char *)g_data + g_n;
            g_n += e[i].folder ? sprintf(d, "- %s\n", e[i].name) : sprintf(d, "%d %s\n", (int)e[i].size, e[i].name);
        }
        free(e);
        if(n < 0) { free(g_data); g_data = NULL; g_n = 0; fail(n); return; }
        snprintf(g_text, sizeof g_text, "ok %u %d", (unsigned)g_n, n);
    }
}

char const *fs_answer(uint8_t const **data, uint32_t *n)
{
    *data = g_data;
    *n = g_n;
    return g_text;
}
