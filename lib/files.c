/* cg: files.

   Every OS file call runs inside one gint_world_switch() (the code pages
   stay mapped meanwhile: codemap.h). Paths and data handed to the OS live in P1 memory
   (0x8C......): the "_ld1" heap that MPM announces. A caller's buffer that is
   somewhere else is copied through a P1 bounce buffer. The approach is
   CGDoom's (src/gint/files.c), reduced to whole-file reads and writes. */
#include "cg.h"
#include "cable.h"
#include "codemap.h"

#include <gint/bfile.h>
#include <gint/cpu.h>
#include <gint/gint.h>
#include <gint/kmalloc.h>
#include <gint/usb.h>
#include <string.h>
#if defined(GINT_CU) && GINT_CU >= 1
#include <gint/cu.h>
#endif

#define ERR_NAME    -100   /* not an 8.3 name */
#define ERR_MEMORY  -101   /* no P1 memory for the transfer */
#define ERR_ARG     -102
#define ERR_SAVE    -110   /* not a save file, or damaged */
#define ERR_TOOBIG  -111   /* save is larger than the caller's buffer */

#define WRITE_CHUNK (32 << 10)

enum { OP_READ, OP_WRITE, OP_SIZE, OP_DELETE, OP_WRITE_PART, OP_READ_PART, OP_FIND, OP_MKDIR, OP_FINDALL, OP_RENAME,
    OP_CREATE, OP_WRITE_AT, OP_PAGES };     /* (cg.h has them too: CG_OP_READ ...) */
static bool op_writes(int op)
{
    return op == OP_WRITE || op == OP_WRITE_PART || op == OP_DELETE || op == OP_MKDIR || op == OP_RENAME || op == OP_CREATE || op == OP_WRITE_AT;
}
#define PATH_MAX_U16 100        /* V1APPS2: "\\fls0\" + three folders + a long name */

typedef struct {
    uint16_t path[PATH_MAX_U16];    /* V1APPS: "\\fls0\" + a folder + a long name (CSV files from a computer) */
    uint16_t path2[PATH_MAX_U16];   /* V1APPS2: OP_RENAME's new name */
    int op;
    uint8_t *buf;     /* P1 */
    int size;
    int offset, total;   /* OP_WRITE_PART (offset: OP_READ_PART too; both: OP_PAGES) */
    uint32_t *pages;     /* OP_PAGES (P1) */
    int result;
    uint16_t found[0x10b];          /* OP_FIND */
    struct BFile_FileInfo info;     /* OP_FIND */
    int step, handle, rc;           /* OP_FINDALL: how far it is */
    uint8_t rows[12];               /* ... and the keys as this call began */
} job_t;
enum { FIND_FIRST, FIND_NEXT, FIND_CLOSE, FIND_DONE };

static job_t *g_job;      /* P1 */
/* V200GIAC: int BFile_Block(int fd, int offset, void **p): where the 4 KiB of an open file that hold offset are in flash. gint has no
   name for it; the addresses are the Casio Unlocked loader's (cu-loader SPEC.md, "OS functions"), which runs large add-ins with it */
static int (*bfile_block(void))(int, int, void **)
{
    int api = cu_os_api();
    return (int (*)(int, int, void **))(uintptr_t)(api == 3 ? 0x80398A1Eu : api == 2 ? 0x80333CF2u : 0);
}
/* V200GIAC: cg.h */
char const *cg_file_watch;
bool cg_file_touched;
static bool same_name(char const *a, char const *b)     /* (storage makes no difference between capitals and small letters) */
{
    if(*a == '.') a++;      /* (a hidden ".NAME" and the plain NAME are one) */
    if(*b == '.') b++;
    for(; *a && (*a >= 'a' && *a <= 'z' ? *a - 32 : *a) == *b; a++, b++) ;
    return !*a && !*b;
}
/* V101CRASH: told of every call that failed (op: the numbers above, -1: no P1 memory), cg.h */
void (*cg_file_error)(int op, int rc, int size, char const *name);
static int g_os_calls;
/* V110POLISH: the app's own busy icon (cg.h) */
bool (*cg_file_busy)(int what);
/* The OS's "hourglass on" (OS 02.20: the word its setters at 0x8005AECC and 0x8005AED4 clear and set, read at
   0x8005AEE2 before it draws the icon on the panel), NULL on another OS: there the icon stays the OS's */
static uint32_t volatile *os_hourglass(void)
{
    return memcmp((void const *)0x80020020, "02.20.0000", 10) ? NULL : (uint32_t volatile *)0xFD801B24;
}

static bool is_p1(void const *p)
{
    uintptr_t a = (uintptr_t)p;
    return a >= 0x80000000u && a < 0xa0000000u;
}

static void *p1_alloc(size_t size)
{
    void *p = kmalloc(size, "_ld1");
    if(p && !is_p1(p)) {
        kfree(p);
        p = NULL;
    }
    if(!p && cg_file_error) cg_file_error(-1, ERR_MEMORY, (int)size, NULL);
    return p;
}

/* 8.3, from the characters the calculator's own Memory app keeps. */
static bool valid_83(char const *name, bool folder)
{
    int base = 0, ext = -1;
    if(!name)
        return false;
    for(char const *c = name; *c; c++) {
        if(*c == '.') {
            if(folder || ext >= 0 || base == 0)
                return false;
            ext = 0;
            continue;
        }
        bool ok = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z')
            || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-';
        if(!ok)
            return false;
        if(ext >= 0) {
            if(++ext > 3)
                return false;
        }
        else if(++base > 8)
            return false;
    }
    return base > 0 && ext != 0;
}

/* V1APPS: a long file name as a computer writes one ("my data 2024.csv"): up to
   FILE_NAME_MAX printable ASCII characters, none of the ones storage refuses */
static bool valid_long(char const *name)
{
    int n = 0;
    for(char const *c = name; *c; c++, n++) {
        uint8_t u = (uint8_t)*c;        /* V101FILES: Latin-1 letters too (file_find_all's names) */
        if(u < 0x20 || (u > 0x7e && u < 0xa0) || strchr("\\/:*?\"<>|", *c))
            return false;
    }
    /* (".name" is a file like any other, the Memory app's hidden ones; "." and ".." are folders' own) */
    return n > 0 && n <= FILE_NAME_MAX && name[0] != ' ' && strcmp(name, ".") && strcmp(name, "..");
}

/* KEYS1: a name in the root, or in a folder: "Capt\\Capt01.bmp". V1APPS2: up to
   three folders deep, as the Memory app makes them ("A\\B\\C\\NAME.EXT") */
#define FOLDER_DEPTH 3
static bool valid_path(char const *name, bool folder)
{
    if(!name)
        return false;
    char const *p = name, *sep;
    int depth = 0;
    while((sep = strchr(p, '\\'))) {
        char part[FILE_NAME_MAX + 1];
        int n = (int)(sep - p);
        if(n < 1 || n > FILE_NAME_MAX || ++depth > (folder ? FOLDER_DEPTH - 1 : FOLDER_DEPTH))
            return false;
        memcpy(part, p, n);
        part[n] = 0;
        /* V101FILES: a folder made on a computer may have a long name ("My files") */
        if(!valid_83(part, true) && !valid_long(part))
            return false;
        p = sep + 1;
    }
    return folder ? valid_83(p, true) || valid_long(p) : valid_83(p, false) || valid_long(p);
}
static bool valid_name(char const *name) { return valid_path(name, false); }
static bool valid_folder(char const *name) { return valid_path(name, true); }

/* BFile_Write in pieces of at most WRITE_CHUNK bytes. A piece counts as written when the OS answers
   its length or the file's new offset (the two file systems answer differently). V101TLB: written
   afresh (the earlier copy followed CGDoom's code). */
static int write_all(int fd, uint8_t const *data, int size)
{
    for(int done = 0; done < size; ) {
        int n = size - done < WRITE_CHUNK ? size - done : WRITE_CHUNK;
        int rc = BFile_Write(fd, data + done, n);
        if(rc < 0) return rc;
        if(rc != n && rc != done + n) return -1;
        done += n;
    }
    return 0;
}

/* OP_FINDALL, in the OS world: the folder opened, one name, or the folder closed. false: that was the last */
static bool find_step(job_t *j)
{
    if(j->step == FIND_CLOSE) {
        BFile_FindClose(j->handle);
        j->step = FIND_DONE;
        return false;
    }
    if(j->step == FIND_FIRST) {
        j->handle = -1;
        j->rc = BFile_FindFirst(j->path, &j->handle, j->found, &j->info);
    }
    else {
        int k = 0, wide = 0;
        while(k < 0x10a && j->found[k]) { if(j->found[k] > 0xff) wide = 1; k++; }
        /* (a longer name could not be opened here: V101FILES file_find_all lists it, cut) */
        if(k <= FILE_NAME_MAX || j->offset) {
            file_find_t *e = (file_find_t *)j->buf + j->result++;
            int m = k <= FILE_NAME_MAX ? k : FILE_NAME_MAX;
            for(int i = 0; i < m; i++) e->name[i] = j->found[i] > 0xff ? '?' : (char)j->found[i];
            e->name[m] = 0;
            e->folder = j->info.type == 0x00;
            e->size = j->info.file_size;
            e->cut = k > FILE_NAME_MAX ? 1 : wide ? 2 : 0;
        }
        j->rc = BFile_FindNext(j->handle, j->found, &j->info);
    }
    j->step = j->rc == 0 && j->result < j->size ? FIND_NEXT : FIND_CLOSE;
    return true;
}

/* Runs in the OS world. Keep it to OS calls and plain memory access. */
static int os_job(void *arg)
{
    job_t *j = arg;
    int fd, rc;

    switch(j->op) {
    case OP_SIZE:
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd < 0) { j->result = fd; break; }
        j->result = BFile_Size(fd);
        BFile_Close(fd);
        break;

    case OP_READ:
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd < 0) { j->result = fd; break; }
        rc = BFile_Size(fd);
        if(rc >= 0) {
            int fsize = rc, n = (fsize < j->size) ? fsize : j->size;
            if(n > 0) {
                rc = BFile_Read(fd, j->buf, n, 0);
                /* Bytes read, or bytes remaining, depending on the OS */
                rc = (rc == n || (rc >= 0 && rc == fsize - n)) ? n
                   : (rc < 0) ? rc : -1;
            }
            else rc = 0;
        }
        j->result = rc;
        BFile_Close(fd);
        break;

    case OP_READ_PART:
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd < 0) { j->result = fd; break; }
        rc = BFile_Size(fd);
        if(rc >= 0) {
            /* Never ask for more than is there (Fugue pads with zeros) */
            int left = rc - j->offset, n = (left < j->size) ? left : j->size;
            if(n > 0) {
                rc = BFile_Read(fd, j->buf, n, j->offset);
                /* Bytes read, or bytes remaining, depending on the OS */
                rc = (rc == n || (rc >= 0 && rc == left - n)) ? n
                   : (rc < 0) ? rc : -1;
            }
            else rc = 0;
        }
        j->result = rc;
        BFile_Close(fd);
        break;

    case OP_PAGES: {        /* V200GIAC: the file's first bytes, and where each 4 KiB from offset on are */
        int (*block)(int, int, void **) = bfile_block();
        if(!block) { j->result = ERR_ARG; break; }
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd < 0) { j->result = fd; break; }
        int fsize = BFile_Size(fd);
        rc = fsize < 0 ? fsize : fsize < j->size ? ERR_ARG : BFile_Read(fd, j->buf, j->size, 0);
        for(int i = 0; i < j->total && rc >= 0 && j->offset + i * 4096 < fsize; i++) {
            void *p = NULL;
            rc = block(fd, j->offset + i * 4096, &p);
            if(rc >= 0 && !p) rc = -1;
            j->pages[i] = (uint32_t)(uintptr_t)p;
        }
        j->result = rc < 0 ? rc : fsize;
        BFile_Close(fd);
        break;
    }

    case OP_WRITE: {
        int existing = -1;
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd >= 0) {
            existing = BFile_Size(fd);
            BFile_Close(fd);
        }
        /* Same size: overwrite in place (fast, nothing moves in storage) */
        if(existing == j->size && j->size > 0) {
            fd = BFile_Open(j->path, BFile_WriteOnly);
            if(fd >= 0) {
                rc = write_all(fd, j->buf, j->size);
                BFile_Close(fd);
                if(rc >= 0) { j->result = 0; break; }
            }
        }
        if(existing >= 0) {
            rc = BFile_Remove(j->path);
            if(rc < 0 && rc != BFile_EntryNotFound) { j->result = rc; break; }
        }
        int size = j->size;
        rc = BFile_Create(j->path, BFile_File, &size);
        if(rc >= 0) {
            fd = BFile_Open(j->path, BFile_WriteOnly);
            rc = (fd < 0) ? fd : (j->size > 0) ? write_all(fd, j->buf, j->size) : 0;
            if(fd >= 0)
                BFile_Close(fd);
        }
        if(rc < 0)
            BFile_Remove(j->path);   /* no half-written file left behind */
        j->result = (rc < 0) ? rc : 0;
        break;
    }

    case OP_WRITE_PART: {
        /* offset 0: a new file of the total size; then each part in place */
        if(j->offset == 0) {
            rc = BFile_Remove(j->path);
            if(rc < 0 && rc != BFile_EntryNotFound) { j->result = rc; break; }
            int total = j->total;
            rc = BFile_Create(j->path, BFile_File, &total);
            if(rc < 0) { j->result = rc; break; }
        }
        fd = BFile_Open(j->path, BFile_WriteOnly);
        if(fd < 0) { j->result = fd; break; }
        if(j->offset) BFile_Seek(fd, j->offset);
        rc = write_all(fd, j->buf, j->size);
        BFile_Close(fd);
        j->result = (rc < 0) ? rc : 0;
        break;
    }

    case OP_CREATE: {       /* V200SNAP: a new file, empty: OP_WRITE_AT makes it longer */
        rc = BFile_Remove(j->path);
        if(rc < 0 && rc != BFile_EntryNotFound) { j->result = rc; break; }
        int total = 0;
        rc = BFile_Create(j->path, BFile_File, &total);
        j->result = rc < 0 ? rc : 0;
        break;
    }
    case OP_WRITE_AT:       /* V200SNAP: in place; at the end the file grows */
        fd = BFile_Open(j->path, BFile_WriteOnly);
        if(fd < 0) { j->result = fd; break; }
        if(j->offset) BFile_Seek(fd, j->offset);
        rc = write_all(fd, j->buf, j->size);
        BFile_Close(fd);
        j->result = (rc < 0) ? rc : 0;
        break;

    case OP_FIND: {
        /* MPM's own filter and order (FindAddins), so list positions agree */
        int h = -1, n = 0;
        rc = BFile_FindFirst(j->path, &h, j->found, &j->info);
        while(rc == 0 && n < j->size) {
            if(j->info.type != 0x00 && j->info.file_size >= 0x7002) {
                file_entry_t *e = (file_entry_t *)j->buf + n;
                int k = 0;
                for(; k < FILE_NAME_MAX && j->found[k]; k++) e->name[k] = (char)j->found[k];
                e->name[k] = 0;
                e->size = j->info.file_size;
                n++;
            }
            rc = BFile_FindNext(h, j->found, &j->info);
        }
        BFile_FindClose(h);
        j->result = n;
        break;
    }

    case OP_FINDALL:
        /* V1APPS: every entry, folders too, in the OS's order (the CSV file lists).
           Opening and closing a folder can take 80 ms each, and a key tapped inside one call was seen by nobody. So it is in steps,
           and when the keys are not as they were at the start, it goes back (os_call looks at them) and is called again for the rest.
           Only then: a call costs 3 ms */
        while(find_step(j)) {
            uint8_t rows[12];
            keys_raw(rows);
            if(memcmp(rows, j->rows, sizeof rows)) break;
        }
        break;

    case OP_DELETE:
        rc = BFile_Remove(j->path);
        j->result = (rc >= 0 || rc == BFile_EntryNotFound) ? 0 : rc;
        break;

    case OP_RENAME:         /* V1APPS2: Storage Memory's Rename Folder */
        rc = BFile_Rename(j->path, j->path2);
        j->result = rc >= 0 ? 0 : rc;
        break;

    case OP_MKDIR:          /* KEYS1: a folder (one that is there already is fine) */
        fd = BFile_Open(j->path, BFile_ReadOnly);
        if(fd >= 0) { BFile_Close(fd); j->result = 0; break; }
        rc = BFile_Create(j->path, BFile_Folder, NULL);
        j->result = rc >= 0 ? 0 : rc;
        break;
    }
    return 0;
}

/* The OS call with the USB link open freezes the calculator (seen when
   CG100+ started with the cable in and read the add-in list). Close the
   link around every OS call and open it again after. */
static void os_call(job_t *job)
{
    cg_clock_os();          /* CLK1: no flash access at a raised clock: the OS's first */
    cg_remote_hold();       /* V110FIXES: also while a host is still asking who this is (cable.c) */
    cg_mark(CG_MARK_FILE);
#if defined(GINT_CU) && GINT_CU >= 1
    uint64_t t0 = cu_clock_us();    /* GINT1: each OS call goes in the crash log */
#endif
#ifdef CG_CODEMAP_TEST
    cg_codemap_test();      /* tests only: the OS call runs with none of the code mapped */
#endif
    bool writes = op_writes(job->op);
    uint32_t volatile *hg = cg_file_busy && cg_file_busy(writes) ? os_hourglass() : NULL;
    uint32_t hg_was = 0;
    if(hg) { hg_was = *hg; *hg = 0; }
    cg_os_run(GINT_CALL(os_job, (void *)job));
    cg_keys_unsettled();
    if(cg_tick_hook) {      /* V200CATBACK: no tick came while the OS had the calculator: a key pressed meanwhile is seen now */
        cpu_atomic_start();
        cg_tick_hook();
        cpu_atomic_end();
    }
    if(hg) *hg = hg_was;
    if(cg_file_busy) cg_file_busy(-1);
    g_os_calls++;
#if defined(GINT_CU) && GINT_CU >= 1
    cu_log("file op %d: %d, %u us", job->op, job->result, (unsigned)(cu_clock_us() - t0));
#endif
    cg_mark(0);
    cg_remote_release();
}

/* RIG1: while the TR's rig replays keys (remote.c "sandbox"), nothing is
   written: writes and deletes say they worked and touch nothing, so the
   student's files stay as they were. The rig ends it with a restart, which
   reads everything back from storage. */
bool cg_files_sandbox;

/* V200SELFTEST (cg.h): somebody else answers the calls */
int (*cg_file_fake)(cg_file_call_t const *c);
static char const *g_to;        /* OP_RENAME's new name, for it */

static int run(int op, char const *name, uint8_t *p1buf, int size)
{
    if(!valid_name(name))
        return ERR_NAME;
    if(cg_file_fake) {
        cg_file_call_t c = { op, name, g_to, p1buf, size, g_job ? g_job->offset : 0, g_job ? g_job->total : 0 };
        int rc = cg_file_fake(&c);
        if(rc < 0 && rc != CG_FILE_REAL && cg_file_error) cg_file_error(op, rc, size, name);
        if(rc != CG_FILE_REAL) return rc;
    }
    if(cg_files_sandbox && op_writes(op))
        return 0;
    if(cg_file_watch && op_writes(op) && same_name(name, cg_file_watch)) cg_file_touched = true;
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;

    static char const prefix[] = "\\\\fls0\\";
    int n = 0;
    for(int i = 0; prefix[i]; i++)
        g_job->path[n++] = (uint8_t)prefix[i];
    for(int i = 0; name[i]; i++)
        g_job->path[n++] = (uint8_t)name[i];
    g_job->path[n] = 0;

    g_job->op = op;
    g_job->buf = p1buf;
    g_job->size = size;
    g_job->result = -1;

    os_call(g_job);
    int rc = g_job->result;
    if(rc < 0 && cg_file_error) cg_file_error(op, rc, size, name);
    return rc;
}

int file_size(char const *name)
{
    return run(OP_SIZE, name, NULL, 0);
}

int file_delete(char const *name)
{
    return run(OP_DELETE, name, NULL, 0);
}

int file_mkdir(char const *name)
{
    return valid_folder(name) ? run(OP_MKDIR, name, NULL, 0) : ERR_NAME;
}

/* V1APPS2: a folder or a file renamed (Storage Memory's Rename Folder) */
int file_rename(char const *from, char const *to)
{
    if(!(valid_name(to) || valid_folder(to)))
        return ERR_NAME;
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;
    static char const prefix[] = "\\\\fls0\\";
    int n = 0;
    for(int i = 0; prefix[i]; i++) g_job->path2[n++] = (uint8_t)prefix[i];
    for(int i = 0; to[i] && n < PATH_MAX_U16 - 1; i++) g_job->path2[n++] = (uint8_t)to[i];
    g_job->path2[n] = 0;
    if(cg_file_watch && same_name(to, cg_file_watch)) cg_file_touched = true;
    g_to = to;
    return run(OP_RENAME, from, NULL, 0);
}

int file_read(char const *name, void *buf, int max)
{
    if(!buf || max < 0)
        return ERR_ARG;
    if(max == 0)
        return 0;
    if(is_p1(buf))
        return run(OP_READ, name, buf, max);

    uint8_t *bounce = p1_alloc(max);
    if(!bounce)
        return ERR_MEMORY;
    int rc = run(OP_READ, name, bounce, max);
    if(rc > 0)
        memcpy(buf, bounce, rc);
    kfree(bounce);
    return rc;
}

/* Part of a file, for streaming: up to size bytes from offset. */
int file_read_part(char const *name, int offset, void *buf, int size)
{
    if(!buf || offset < 0 || size < 0)
        return ERR_ARG;
    if(size == 0)
        return 0;
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;
    g_job->offset = offset;
    if(is_p1(buf))
        return run(OP_READ_PART, name, buf, size);

    uint8_t *bounce = p1_alloc(size);
    if(!bounce)
        return ERR_MEMORY;
    int rc = run(OP_READ_PART, name, bounce, size);
    if(rc > 0)
        memcpy(buf, bounce, rc);
    kfree(bounce);
    return rc;
}

/* V200GIAC: cg.h */
int file_pages(char const *name, void *head, int size, int offset, uint32_t *pages, int n)
{
    if(!is_p1(head) || !is_p1(pages) || size <= 0 || offset & 4095)
        return ERR_ARG;
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;
    g_job->offset = offset;
    g_job->total = n;
    g_job->pages = pages;
    return run(OP_PAGES, name, head, size);
}

int file_write(char const *name, void const *data, int size)
{
    if(size < 0 || (size > 0 && !data))
        return ERR_ARG;
    /* The OS writes even sizes only: pad with one zero byte */
    int even = (size + 1) & ~1;
    uint8_t *bounce = NULL;
    if(even > 0) {
        bounce = p1_alloc(even);
        if(!bounce)
            return ERR_MEMORY;
        memcpy(bounce, data, size);
        if(even > size)
            bounce[size] = 0;
    }
    int rc = run(OP_WRITE, name, bounce, even);
    kfree(bounce);
    return rc;
}

/* A big file written in parts (each its own OS call, so neither the P1
   bounce buffer nor the time spent in the OS grows with the file): call with
   offset 0 first (creates the file of size total), then the following parts
   in order. Sizes must be even except the last part. */
int file_write_part(char const *name, int offset, void const *data, int size, int total)
{
    if(size < 0 || offset < 0 || total < offset + size)
        return ERR_ARG;
    int even = (size + 1) & ~1;
    uint8_t *bounce = p1_alloc(even > 0 ? even : 2);
    if(!bounce)
        return ERR_MEMORY;
    memcpy(bounce, data, size);
    if(even > size) bounce[size] = 0;
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job))) { kfree(bounce); return ERR_MEMORY; }
    g_job->offset = offset;
    g_job->total = (total + 1) & ~1;
    int rc = run(OP_WRITE_PART, name, bounce, even);
    kfree(bounce);
    return rc;
}

/* V200SNAP: save.c's two: a file of a size (even) made, and part of one written where it is. */
int file_create(char const *name)
{
    return run(OP_CREATE, name, NULL, 0);
}

int file_write_at(char const *name, int offset, void const *data, int size)
{
    if(size <= 0 || (size & 1) || offset < 0 || (offset & 1) || !data) return ERR_ARG;
    uint8_t *bounce = p1_alloc(size);
    if(!bounce) return ERR_MEMORY;
    memcpy(bounce, data, size);
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job))) { kfree(bounce); return ERR_MEMORY; }
    g_job->offset = offset;
    int rc = run(OP_WRITE_AT, name, bounce, size);
    kfree(bounce);
    return rc;
}

/* V1APPS2: file_write_part with exactly total bytes (no pad byte): a big CSV
   file written in pieces. Every part but the last must have an even size. */
int file_write_part_exact(char const *name, int offset, void const *data, int size, int total)
{
    if(size < 0 || offset < 0 || total < offset + size || (size > 0 && !data))
        return ERR_ARG;
    uint8_t *bounce = p1_alloc(size > 0 ? size : 2);
    if(!bounce)
        return ERR_MEMORY;
    if(size > 0) memcpy(bounce, data, size);
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job))) { kfree(bounce); return ERR_MEMORY; }
    g_job->offset = offset;
    g_job->total = total;
    int rc = run(OP_WRITE_PART, name, bounce, size);
    kfree(bounce);
    return rc;
}

//--- Saves: "CGSV", length, checksum, data ---

typedef struct {
    char magic[4];
    uint32_t size;
    uint32_t sum;
} save_head_t;

static uint32_t checksum(uint8_t const *p, int n)
{
    uint32_t a = 1, b = 0;   /* Adler-32 */
    for(int i = 0; i < n; i++) {
        a = (a + p[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

int save_write(char const *name, void const *data, int size)
{
    if(size < 0 || (size > 0 && !data))
        return ERR_ARG;
    int total = ((int)sizeof(save_head_t) + size + 1) & ~1;
    uint8_t *buf = p1_alloc(total);
    if(!buf)
        return ERR_MEMORY;

    save_head_t head = { { 'C', 'G', 'S', 'V' }, (uint32_t)size, checksum(data, size) };
    memcpy(buf, &head, sizeof head);
    memcpy(buf + sizeof head, data, size);
    if(total > (int)sizeof head + size)
        buf[total - 1] = 0;

    int rc = valid_name(name) ? run(OP_WRITE, name, buf, total) : ERR_NAME;
    kfree(buf);
    return rc;
}

int save_read(char const *name, void *out, int max)
{
    if(!out || max < 0)
        return ERR_ARG;
    int total = (int)sizeof(save_head_t) + max + 1;
    uint8_t *buf = p1_alloc(total);
    if(!buf)
        return ERR_MEMORY;

    int rc = run(OP_READ, name, buf, total);
    if(rc >= 0) {
        save_head_t head;
        if(rc < (int)sizeof head)
            rc = ERR_SAVE;
        else {
            memcpy(&head, buf, sizeof head);
            int have = rc - (int)sizeof head;
            if(memcmp(head.magic, "CGSV", 4))
                rc = ERR_SAVE;
            else if(head.size > (uint32_t)max)
                rc = ERR_TOOBIG;
            else if((int)head.size > have
                || checksum(buf + sizeof head, head.size) != head.sum)
                rc = ERR_SAVE;
            else {
                memcpy(out, buf + sizeof head, head.size);
                rc = (int)head.size;
            }
        }
    }
    kfree(buf);
    return rc;
}

cg_protect_t cg_protect_info(void)
{
    /* V101TLB: nothing is pinned or repaired any more: the pages are mapped on demand
       (codemap.h; from flash, by the loader) */
    cg_codemap_stats_t s = cg_codemap_stats();
    return (cg_protect_t){
        .pages = s.pages,
        .misses = (int)s.misses,
        .os_calls = g_os_calls,
        .safe_start = s.pages && !s.os_side,
    };
}

/* The storage files matching a pattern such as "*.g3a" (folders and files
   shorter than a g3a header left out, as MPM does), in the OS's order */
int file_list(char const *pattern, file_entry_t *out, int max)
{
    if(max <= 0)
        return 0;
    if(cg_file_fake) {
        int rc = cg_file_fake(&(cg_file_call_t){ OP_FIND, pattern, NULL, out, max, 0, 0 });
        if(rc != CG_FILE_REAL) return rc;
    }
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;
    uint8_t *buf = p1_alloc(max * sizeof(file_entry_t));
    if(!buf)
        return ERR_MEMORY;
    static char const prefix[] = "\\\\fls0\\";
    int n = 0;
    for(int i = 0; prefix[i]; i++) g_job->path[n++] = (uint8_t)prefix[i];
    for(int i = 0; pattern[i] && n < PATH_MAX_U16 - 1; i++) g_job->path[n++] = (uint8_t)pattern[i];
    g_job->path[n] = 0;
    g_job->op = OP_FIND;
    g_job->buf = buf;
    g_job->size = max;
    g_job->result = -1;
    os_call(g_job);
    int rc = g_job->result;
    if(rc > 0) memcpy(out, buf, rc * sizeof(file_entry_t));
    kfree(buf);
    return rc;
}

/* V1APPS: every entry matching a pattern ("*", "DATA\\*"), folders included,
   whatever its size, in the OS's order */
static int find_all(char const *pattern, file_find_t *out, int max, bool cut);
int file_find(char const *pattern, file_find_t *out, int max) { return find_all(pattern, out, max, false); }
/* V101FILES: the same with the names file_find leaves out, cut (file_find_t.cut) */
int file_find_all(char const *pattern, file_find_t *out, int max) { return find_all(pattern, out, max, true); }
static int find_all(char const *pattern, file_find_t *out, int max, bool cut)
{
    if(max <= 0)
        return 0;
    if(cg_file_fake) {
        int rc = cg_file_fake(&(cg_file_call_t){ OP_FINDALL, pattern, NULL, out, max, cut, 0 });
        if(rc != CG_FILE_REAL) return rc;
    }
    if(!g_job && !(g_job = p1_alloc(sizeof *g_job)))
        return ERR_MEMORY;
    uint8_t *buf = p1_alloc(max * sizeof(file_find_t));
    if(!buf)
        return ERR_MEMORY;
    static char const prefix[] = "\\\\fls0\\";
    int n = 0;
    for(int i = 0; prefix[i]; i++) g_job->path[n++] = (uint8_t)prefix[i];
    for(int i = 0; pattern[i] && n < PATH_MAX_U16 - 1; i++) g_job->path[n++] = (uint8_t)pattern[i];
    g_job->path[n] = 0;
    g_job->op = OP_FINDALL;
    g_job->offset = cut;
    g_job->buf = buf;
    g_job->size = max;
    g_job->result = 0;
    for(g_job->step = FIND_FIRST; g_job->step != FIND_DONE; ) {
        keys_raw(g_job->rows);
        os_call(g_job);
    }
    int rc = g_job->result;
    if(rc > 0) memcpy(out, buf, rc * sizeof(file_find_t));
    kfree(buf);
    return rc;
}

/* V1APPS: file_write without the pad byte, for a file whose every byte is read
   elsewhere (a CSV file: the OS's own Save As writes odd sizes) */
int file_write_exact(char const *name, void const *data, int size)
{
    if(size < 0 || (size > 0 && !data))
        return ERR_ARG;
    uint8_t *bounce = NULL;
    if(size > 0) {
        bounce = p1_alloc(size);
        if(!bounce)
            return ERR_MEMORY;
        memcpy(bounce, data, size);
    }
    int rc = run(OP_WRITE, name, bounce, size);
    kfree(bounce);
    return rc;
}
