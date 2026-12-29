/* CG100+ (PY129): the storage as Python's scripts see it (mpy129.h's mpy_fs_...), with the + on.
   - "notes.txt", "/notes.txt", "Data/a.csv", "Data\\a.csv" and ".." are all taken; there is one folder to start from,
     the root, where the Editor keeps its files.
   - Shut to scripts: CG100+'s own files, what the loader keeps in the storage, every add-in, the OS's "@MainMem".
   - A file is replaced only once the new one is whole and read back: no room, or the power gone, and the old one is there.
   - Every call to the OS is made on CG100+'s own stack (py_app_call), not on the script's. */
#include "python.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../mpy129/mpy129.h"

int file_create(char const *name);      /* (lib/files.c) */
int file_write_at(char const *name, int offset, void const *data, int size);
#ifdef M2_HOST
#define cg_files_sandbox false          /* (lib/files.c: nothing is written; not in the simulator) */
#endif

#define NOENT  (-2)                     /* MicroPython's errno numbers (py/mperrno.h) */
#define EXIST  (-17)
#define NOTDIR (-20)
#define ISDIR  (-21)
#define INVAL  (-22)
#define FULL   (-28)
#define NOMEM  (-12)
#define NOTEMPTY (-39)
#define TMP ".cgt"                      /* NAME.cgt: the new NAME until it is whole */
#define CHUNK 32768
#define PIECE   4096                    /* written at a time: a key tapped inside one is seen by nobody, and 32 KB take half a second */
#define LISTED 600

bool py_files_changed;                  /* a script has changed the storage: the Editor looks at its file again */

/* (names that differ in capitals only are one file) */
static int ci_cmp(char const *a, char const *b)
{
    for(; ; a++, b++) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if(x != y || !x) return x - y;
    }
}

/* the storage's path of a script's: "" for the root. false: no such name is possible */
static bool path_of(char const *s, char *out)
{
    int n = 0, depth = 0;
    int at[8];
    if(!strncmp(s, "\\\\fls0\\", 7)) s += 7;
    while(*s) {
        while(*s == '/' || *s == '\\') s++;
        int l = (int)strcspn(s, "/\\");
        if(!l) break;
        if(l == 1 && *s == '.') { s++; continue; }
        if(l == 2 && s[0] == '.' && s[1] == '.') { if(depth) n = at[--depth]; s += 2; continue; }
        /* (a dot or a space at the end is not kept by the storage: it would be another file's name) */
        if(l > FILE_NAME_MAX || depth >= 4 || n + l + 1 > FX_PATH || *s == '.' || *s == ' ' || s[l - 1] == '.' || s[l - 1] == ' ') return false;
        for(int i = 0; i < l; i++) if((uint8_t)s[i] < ' ' || strchr(":*?\"<>|", s[i])) return false;
        at[depth++] = n;
        if(n) out[n++] = '\\';
        memcpy(out + n, s, l);
        n += l;
        s += l;
    }
    out[n] = 0;
    return true;
}
/* p starts with s, in any capitals */
static bool starts(char const *p, char const *s)
{
    for(; *s; p++, s++) if((*p >= 'a' && *p <= 'z' ? *p - 32 : *p) != *s) return false;
    return true;
}
static bool closed(char const *p)
{
    if(*p == '@') return true;
    int n = (int)strlen(p);
    if(n >= 4 && (starts(p + n - 4, ".G3A") || starts(p + n - 4, ".CGP"))) return true;     /* (add-ins, CG100+ and its parts among them) */
    if(strchr(p, '\\')) return false;       /* (all of the others are in the root) */
    static char const *const own[] = { "CG100P.", "CGOS.", "CUSTART.", "CUHOOKS.", "PUTPART.", "PUTROOM." };
    for(unsigned i = 0; i < sizeof own / sizeof *own; i++) if(starts(p, own[i])) return true;
    return false;
}

//--- a file written ---------------------------------------------------------------------------

static bool same(char const *path, char const *b, int n)
{
    if(file_size(path) != n) return false;
    char *t = malloc(CHUNK);
    bool ok = t != NULL;
    for(int at = 0; ok && at < n; at += CHUNK) {
        int k = n - at > CHUNK ? CHUNK : n - at;
        ok = file_read_part(path, at, t, k) == k && !memcmp(t, b + at, k);
    }
    free(t);
    return ok;
}
/* path is not there: the bytes b written to it and read back, or no such file */
static int write_new(char const *path, char const *b, int n)
{
    /* (a long one grows: made at its size at once, the OS fills it with zeros first, 200 KB in 1.6 s with no key seen) */
    int r = n <= PIECE ? file_write_exact(path, b, n) : file_create(path);
    for(int at = 0; n > PIECE && at < n && r >= 0; at += PIECE) {
        r = at ? file_write_part_exact(path, at, b + at, n - at > PIECE ? PIECE : n - at, n) : file_write_at(path, 0, b, PIECE);
        if(r >= 0 && py_ac()) r = PYFS_STOPPED;     /* (a long one takes seconds) */
    }
    if(r >= 0 && !cg_files_sandbox && !same(path, b, n)) r = -1;
    if(r < 0) file_delete(path);
    return r < 0 ? r : 0;
}
static int save(char const *path, char const *b, int n)
{
    if(file_size(path) < 0) return write_new(path, b, n);
    char tmp[FX_PATH + sizeof TMP];
    snprintf(tmp, sizeof tmp, "%s" TMP, path);          /* (may_write has seen that it fits) */
    file_delete(tmp);
    int r = write_new(tmp, b, n);
    if(r < 0) return r;
    if(file_delete(path) < 0) { file_delete(tmp); return -1; }
    return file_rename(tmp, path) < 0 && !cg_files_sandbox ? -1 : 0;        /* (NAME.cgt is whole: kind_whole) */
}

/* the folder a path is in, and the name in it */
static char const *parent(char const *p, char *dir)
{
    char const *l = strrchr(p, '\\');
    int n = l ? (int)(l - p) : 0;
    memcpy(dir, p, n);
    dir[n] = 0;
    return l ? l + 1 : p;
}
static int entries(char const *dir, file_find_t **e)
{
    char pat[FX_PATH + 3];
    snprintf(pat, sizeof pat, "%s%s*", dir, *dir ? "\\" : "");
    *e = malloc(LISTED * sizeof **e);
    if(!*e) return NOMEM;
    int n = file_find_all(pat, *e, LISTED);
    return n < 0 ? 0 : n;               /* (an empty folder) */
}
/* (the folder is listed: whether a name opens does not tell a file from a folder). p gets the name's own capitals */
static int kind_of(char *p, int *size)
{
    *size = 0;
    if(!*p) return PYFS_FOLDER;
    char dir[FX_PATH + 1];
    char const *name = parent(p, dir);
    file_find_t *e;
    int n = entries(dir, &e), r = n < 0 ? n : NOENT;
    for(int i = 0; i < n; i++)
        if(!e[i].cut && !ci_cmp(e[i].name, name)) {
            r = e[i].folder ? PYFS_FOLDER : PYFS_FILE;
            *size = (int)e[i].size;
            memcpy(p + (name - p), e[i].name, strlen(name));
            break;
        }
    free(e);
    return r;
}
/* ... and a file whose replacement was cut short by the power is its new one, whole */
static int kind_whole(char *p, int *size)
{
    int r = kind_of(p, size);
    if(r != NOENT || strlen(p) + strlen(TMP) > FX_PATH) return r;
    char t[FX_PATH + 1];
    snprintf(t, sizeof t, "%s" TMP, p);
    if(kind_of(t, size) != PYFS_FILE || file_rename(t, p) < 0) { *size = 0; return NOENT; }
    return PYFS_FILE;
}

static struct { char const *a, *b; char *data; int n; } q;      /* what is asked, and the answer */

static int do_stat(void)
{
    char p[FX_PATH + 1];
    if(!path_of(q.a, p)) return NOENT;
    /* (MPYLOAD: every import that isn't a .py asks for its .mpy too, which is seldom there: two opens, not two lists of the folder) */
    int n = (int)strlen(p);
    if(n > 4 && starts(p + n - 4, ".MPY") && n + strlen(TMP) <= FX_PATH && file_size(p) < 0) {
        char t[FX_PATH + 1];
        snprintf(t, sizeof t, "%s" TMP, p);
        if(file_size(t) < 0) { q.n = 0; return NOENT; }
    }
    return closed(p) ? kind_of(p, &q.n) : kind_whole(p, &q.n);
}
static int do_read(void)
{
    char p[FX_PATH + 1];
    if(!path_of(q.a, p)) return NOENT;
    if(closed(p)) return PYFS_PROTECTED;
    int size, r = kind_whole(p, &size);
    if(r != PYFS_FILE) return r == PYFS_FOLDER ? ISDIR : r;
    q.data = malloc(size + 1);
    if(!q.data) return NOMEM;
    q.n = size ? file_read(p, q.data, size) : 0;
    if(q.n < 0) { free(q.data); q.data = NULL; return -5; }
    return 0;
}
static int may_write(char const *p)
{
    if(!*p) return ISDIR;
    if(closed(p)) return PYFS_PROTECTED;
    char dir[FX_PATH + 1];
    int size, depth = 0;
    for(char const *s = p; *s; s++) depth += *s == '\\';
    /* (room for NAME.cgt beside it: save) */
    if(depth > 3 || strlen(parent(p, dir)) + strlen(TMP) > FILE_NAME_MAX || strlen(p) + strlen(TMP) > FX_PATH) return INVAL;
    int r = kind_of(dir, &size);
    return r == PYFS_FOLDER ? 0 : r == PYFS_FILE ? NOTDIR : r;
}
static int do_can_write(void)
{
    char p[FX_PATH + 1];
    return path_of(q.a, p) ? may_write(p) : INVAL;
}
static int do_write(void)
{
    char p[FX_PATH + 1];
    int size, r = path_of(q.a, p) ? may_write(p) : INVAL;
    if(r < 0) return r;
    if(kind_whole(p, &size) == PYFS_FOLDER) return ISDIR;
    py_files_changed = true;
    r = save(p, q.n ? q.data : "", q.n);
    return r == PYFS_STOPPED ? r : r < 0 ? FULL : 0;
}
static int do_remove(void)
{
    char p[FX_PATH + 1];
    int size;
    if(!path_of(q.a, p)) return NOENT;
    if(closed(p)) return PYFS_PROTECTED;
    int r = kind_whole(p, &size);
    if(r != PYFS_FILE) return r == PYFS_FOLDER ? ISDIR : r;
    py_files_changed = true;
    if(strlen(p) + strlen(TMP) <= FX_PATH) {        /* (a write the power cut short would come back as the file: kind_whole) */
        char t[FX_PATH + 1];
        snprintf(t, sizeof t, "%s" TMP, p);
        file_delete(t);
    }
    return file_delete(p) < 0 ? -5 : 0;
}
static int do_mkdir(void)
{
    char p[FX_PATH + 1], dir[FX_PATH + 1];
    int size, depth = 1;
    if(!path_of(q.a, p)) return INVAL;
    if(closed(p)) return PYFS_PROTECTED;
    if(kind_whole(p, &size) > 0) return EXIST;
    for(char const *s = p; *s; s++) depth += *s == '\\';
    if(depth > 3) return INVAL;         /* (folders go three deep) */
    parent(p, dir);
    if(kind_of(dir, &size) != PYFS_FOLDER) return NOENT;
    return file_mkdir(p) < 0 ? FULL : 0;
}
static int do_rmdir(void)
{
    char p[FX_PATH + 1];
    int size;
    if(!path_of(q.a, p)) return NOENT;
    if(!*p) return INVAL;
    if(closed(p)) return PYFS_PROTECTED;
    int r = kind_of(p, &size);
    if(r != PYFS_FOLDER) return r == PYFS_FILE ? NOTDIR : r;
    file_find_t *e;
    int n = entries(p, &e), left = n < 0;
    for(int i = 0; i < n; i++) left += strcmp(e[i].name, ".") && strcmp(e[i].name, "..");
    free(e);
    if(left) return NOTEMPTY;
    return file_delete(p) < 0 ? -5 : 0;
}
static int do_rename(void)
{
    char a[FX_PATH + 1], b[FX_PATH + 1], da[FX_PATH + 1], db[FX_PATH + 1];
    int size;
    if(!path_of(q.a, a)) return NOENT;
    if(!path_of(q.b, b) || !*a) return INVAL;
    if(closed(a) || closed(b)) return PYFS_PROTECTED;
    int r = kind_whole(a, &size), w = may_write(b);
    if(r < 0) return r;
    if(w < 0) return w;
    if(ci_cmp(a, b) && kind_whole(b, &size) > 0) return EXIST;
    parent(a, da);
    parent(b, db);
    /* a folder keeps its place: what is in it could end up too deep or its paths too long to open */
    if(r == PYFS_FOLDER && (ci_cmp(da, db) || strlen(b) > strlen(a))) {
        file_find_t *e;
        int n = entries(a, &e);
        free(e);
        if(n || ci_cmp(da, db)) return INVAL;
    }
    py_files_changed = true;
    return file_rename(a, b) < 0 ? -5 : 0;
}
static int do_list(void)
{
    char p[FX_PATH + 1];
    int size;
    if(!path_of(q.a, p)) return NOENT;
    if(*p == '@') return PYFS_PROTECTED;
    int r = kind_of(p, &size);
    if(r != PYFS_FOLDER) return r == PYFS_FILE ? NOTDIR : r;
    file_find_t *e;
    int n = entries(p, &e), k = 0, at = 0;
    if(n < 0) return n;
    q.data = malloc(n * (FILE_NAME_MAX + 2) + 1);
    for(int i = 0; q.data && i < n; i++) {
        /* (the OS's own and hidden ones, and names that cannot be opened: as Memory's list) */
        if(e[i].cut || e[i].name[0] == '@' || e[i].name[0] == '.') continue;
        strcpy(q.data + at, e[i].name);
        if(e[i].folder) strcat(q.data + at, "/");          /* (os.walk; listdir takes it off) */
        at += (int)strlen(q.data + at) + 1;
        k++;
    }
    free(e);
    return q.data ? k : NOMEM;
}

static int call(int (*f)(void), char const *a, char const *b)
{
    q.a = a;
    q.b = b;
    return py_app_call(f);
}
int mpy_fs_stat(char const *path, int *size)
{
    if(py_rom_file(path, size)) return PYFS_FILE;           /* turtle, matplotlib.pyplot: Casio's, in the OS */
    if(!strcmp(path, "matplotlib") && py_rom_file("matplotlib\\pyplot.py", size)) { *size = 0; return PYFS_FOLDER; }
    int r = call(do_stat, path, NULL);
    *size = q.n;
    return r;
}
int mpy_fs_read(char const *path, char **data, int *n)
{
    q.data = NULL;
    int r = call(do_read, path, NULL);
    *data = q.data;
    *n = q.n;
    return r;
}
int mpy_fs_write(char const *path, char const *data, int n)
{
    q.data = (char *)data;
    q.n = n;
    return call(do_write, path, NULL);
}
int mpy_fs_can_write(char const *path) { return call(do_can_write, path, NULL); }
int mpy_fs_remove(char const *path) { return call(do_remove, path, NULL); }
int mpy_fs_mkdir(char const *path) { return call(do_mkdir, path, NULL); }
int mpy_fs_rmdir(char const *path) { return call(do_rmdir, path, NULL); }
int mpy_fs_rename(char const *from, char const *to) { return call(do_rename, from, to); }
int mpy_fs_list(char const *path, char **names)
{
    q.data = NULL;
    int r = call(do_list, path, NULL);
    *names = q.data;
    return r;
}

/* a path's one spelling: two names with the same are one file */
bool mpy_fs_key(char const *path, char out[MPY_FS_KEY])
{
    _Static_assert(MPY_FS_KEY > FX_PATH, "");
    if(!path_of(path, out)) return false;
    for(char *s = out; *s; s++) if(*s >= 'A' && *s <= 'Z') *s += 32;
    return true;
}

/* a script may not touch it */
bool mpy_fs_closed(char const *path) { char p[FX_PATH + 1]; return path_of(path, p) && closed(p); }

/* an import's file, as the storage names it: "lib/a.py" is lib\a.py */
bool py_fs_path(char const *path, char *out) { return path_of(path, out) && !closed(out); }
