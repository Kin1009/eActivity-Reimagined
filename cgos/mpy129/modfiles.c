/* PY129: open() and the os module, over the storage (mpy_fs_...: src/py_fs.c, which keeps CG100+'s own files safe).
   A file is held whole in the scripts' memory: read when it is opened, and written as one when it is closed, flushed
   or the script ends. So the storage is written once and not at every write(), and a script that stops half way never
   leaves half a file. A file not closed (open("a.txt", "w").write("x")) is written before anything else looks at it,
   as in Python on a PC, where it is closed at once. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "py/runtime.h"
#include "py/stream.h"
#include "py/mperrno.h"
#include "py/objstr.h"
#include "py/cstack.h"
#include "mpy129.h"

typedef struct _file_t {
    mp_obj_base_t base;
    struct _file_t *next;               /* the ones open to write */
    char *path;
    char key[MPY_FS_KEY];
    char *b;
    size_t n, cap, pos;
    bool open, rd, wr, append, dirty, listed;
} file_t;
MP_REGISTER_ROOT_POINTER(void *mpy129_files);
#define FILES (MP_STATE_VM(mpy129_files))

static MP_NORETURN void fail(int r, char const *path)
{
    if(r == PYFS_STOPPED) {
        mpy129_poll();
        mp_handle_pending(true);        /* (KeyboardInterrupt) */
        r = -MP_EINTR;
    }
    if(r == PYFS_PROTECTED) mp_raise_msg_varg(&mp_type_OSError, MP_ERROR_TEXT("%s is protected"), path);
    mp_obj_t a[2] = { MP_OBJ_NEW_SMALL_INT(-r), mp_obj_new_str(path, strlen(path)) };
    nlr_raise(mp_obj_new_exception_args(&mp_type_OSError, 2, a));
}
static MP_NORETURN void cannot(file_t *f, bool write)
{
    if(!f->open) mp_raise_ValueError(MP_ERROR_TEXT("I/O operation on closed file"));
    mp_raise_msg(&mp_type_OSError, write ? MP_ERROR_TEXT("not writable: open it with \"w\" or \"a\"") : MP_ERROR_TEXT("not readable: open it with \"r\""));
}
static int ok(int r, char const *path) { if(r < 0) fail(r, path); return r; }

static void file_save(file_t *f)
{
    if(!f->dirty) return;
    f->dirty = false;                   /* (an error is told once) */
    ok(mpy_fs_write(f->path, f->b, (int)f->n), f->path);
}
static void list(file_t *f)
{
    if(f->listed) return;
    f->listed = true;
    f->next = FILES;
    FILES = f;
}
static void unlist(file_t *f)
{
    f->listed = false;
    for(file_t **p = (file_t **)&FILES; *p; p = &(*p)->next) if(*p == f) { *p = f->next; break; }
    f->next = NULL;
}
void mpy129_files_end(void)
{
    for(file_t *f = FILES; f; f = f->next) file_save(f);
}
/* Those not closed keep their memory while they are listed (open(n, "w").write(b) in a loop): over 64 KB they are written
   and taken off the list, so the ones the script has let go of are free again. One it still has is listed at its next write. */
static void make_room(void)
{
    size_t n = 0;
    for(file_t *f = FILES; f; f = f->next) n += f->cap + 200;
    if(n < 65536) return;
    while(FILES) {
        file_t *f = FILES;
        unlist(f);
        file_save(f);
    }
}
static void file_shut(file_t *f)
{
    f->open = false;
    unlist(f);
    file_save(f);
    m_del(char, f->b, f->cap);
    f->b = NULL;
    f->n = f->cap = f->pos = 0;
}
/* the files open to write that are this one, or (inside) in this folder: written; shut: and closed */
static void settle(char const *path, bool inside, bool shut)
{
    if(!FILES) return;
    char k[MPY_FS_KEY];
    if(!mpy_fs_key(path, k)) return;
    size_t l = strlen(k);
    for(file_t *f = FILES, *next; f; f = next) {
        next = f->next;
        if(strcmp(f->key, k) && !(inside && (!l || (!strncmp(f->key, k, l) && f->key[l] == '\\')))) continue;
        if(shut) file_shut(f);
        else file_save(f);
    }
}
void mpy129_files_settle(char const *path) { settle(path, false, false); }

static mp_uint_t file_read(mp_obj_t self, void *b, mp_uint_t n, int *err)
{
    file_t *f = MP_OBJ_TO_PTR(self);
    if(!f->open || !f->rd) cannot(f, false);
    if(f->pos >= f->n) return 0;
    if(n > f->n - f->pos) n = f->n - f->pos;
    memcpy(b, f->b + f->pos, n);
    f->pos += n;
    return n;
}
static mp_uint_t file_write(mp_obj_t self, void const *b, mp_uint_t n, int *err)
{
    file_t *f = MP_OBJ_TO_PTR(self);
    if(!f->open || !f->wr) cannot(f, true);
    if(f->append) f->pos = f->n;
    size_t end = f->pos + n;
    if(end > f->cap) {
        size_t c = end + end / 2 + 64;
        char *m = m_renew_maybe(char, f->b, f->cap, c, true);
        if(!m) m = m_renew(char, f->b, f->cap, c = end);        /* (a MemoryError: what is there stays) */
        f->b = m;
        f->cap = c;
    }
    if(f->pos > f->n) memset(f->b + f->n, 0, f->pos - f->n);
    memcpy(f->b + f->pos, b, n);
    f->pos = end;
    if(end > f->n) f->n = end;
    if(n) { f->dirty = true; list(f); }
    return n;
}
static mp_uint_t file_ioctl(mp_obj_t self, mp_uint_t what, uintptr_t arg, int *err)
{
    file_t *f = MP_OBJ_TO_PTR(self);
    if(what == MP_STREAM_CLOSE) {
        if(f->open) file_shut(f);
        return 0;
    }
    if(!f->open) cannot(f, false);
    if(what == MP_STREAM_FLUSH) { file_save(f); return 0; }
    if(what == MP_STREAM_SEEK) {
        struct mp_stream_seek_t *s = (struct mp_stream_seek_t *)arg;
        mp_off_t at = s->offset + (s->whence == MP_SEEK_CUR ? (mp_off_t)f->pos : s->whence == MP_SEEK_END ? (mp_off_t)f->n : 0);
        /* (a write far past the end would fill the memory with zeros) */
        if(at < 0 || at > (mp_off_t)f->n + 65536) { *err = MP_EINVAL; return MP_STREAM_ERROR; }
        f->pos = at;
        s->offset = at;
        return 0;
    }
    *err = MP_EINVAL;
    return MP_STREAM_ERROR;
}
static void file_print(mp_print_t const *print, mp_obj_t self, mp_print_kind_t kind)
{
    (void)kind;
    file_t *f = MP_OBJ_TO_PTR(self);
    mp_printf(print, "<%s file '%s'>", f->open ? "open" : "closed", f->path);
}

static mp_rom_map_elem_t const file_table[] = {
    { MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&mp_stream_read_obj) },
    { MP_ROM_QSTR(MP_QSTR_readinto), MP_ROM_PTR(&mp_stream_readinto_obj) },
    { MP_ROM_QSTR(MP_QSTR_readline), MP_ROM_PTR(&mp_stream_unbuffered_readline_obj) },
    { MP_ROM_QSTR(MP_QSTR_readlines), MP_ROM_PTR(&mp_stream_unbuffered_readlines_obj) },
    { MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&mp_stream_write_obj) },
    { MP_ROM_QSTR(MP_QSTR_flush), MP_ROM_PTR(&mp_stream_flush_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&mp_stream_close_obj) },
    { MP_ROM_QSTR(MP_QSTR_seek), MP_ROM_PTR(&mp_stream_seek_obj) },
    { MP_ROM_QSTR(MP_QSTR_tell), MP_ROM_PTR(&mp_stream_tell_obj) },
    { MP_ROM_QSTR(MP_QSTR___enter__), MP_ROM_PTR(&mp_identity_obj) },
    { MP_ROM_QSTR(MP_QSTR___exit__), MP_ROM_PTR(&mp_stream___exit___obj) },
};
static MP_DEFINE_CONST_DICT(file_dict, file_table);
static mp_stream_p_t const text_p = { .read = file_read, .write = file_write, .ioctl = file_ioctl, .is_text = true };
static mp_stream_p_t const bytes_p = { .read = file_read, .write = file_write, .ioctl = file_ioctl };
static MP_DEFINE_CONST_OBJ_TYPE(text_type, MP_QSTR_TextIOWrapper, MP_TYPE_FLAG_ITER_IS_STREAM,
    print, file_print, protocol, &text_p, locals_dict, &file_dict);
static MP_DEFINE_CONST_OBJ_TYPE(bytes_type, MP_QSTR_FileIO, MP_TYPE_FLAG_ITER_IS_STREAM,
    print, file_print, protocol, &bytes_p, locals_dict, &file_dict);

/* os.chdir's folder, "" or "/A/B"; a script starts at the root (port.c). A name that does not start at the root is in it,
   for open() and os; an import is as before (a PC's sys.path does not follow chdir either) */
char mpy129_cwd[MPY_FS_KEY];
static char const *str(mp_obj_t o) { return mp_obj_str_get_str(o); }
static mp_obj_t text(char const *s, size_t n) { return mp_obj_new_str(s, n); }
static char const *at(mp_obj_t o)
{
    char const *s = str(o);
    if(!*mpy129_cwd || !*s || *s == '/' || *s == '\\') return s;
    vstr_t v;
    vstr_init(&v, strlen(mpy129_cwd) + strlen(s) + 2);
    vstr_add_str(&v, mpy129_cwd);
    vstr_add_char(&v, '/');
    vstr_add_str(&v, s);
    return vstr_null_terminated_str(&v);
}
/* from the root, with no ".", ".." or doubled slash: "/A/b.txt" */
static mp_obj_t absolute(mp_obj_t o)
{
    char const *s = at(o);
    if(!strncmp(s, "\\\\fls0\\", 7)) s += 7;
    vstr_t v;
    vstr_init(&v, strlen(s) + 2);
    while(*s) {
        while(*s == '/' || *s == '\\') s++;
        size_t l = strcspn(s, "/\\");
        if(l == 2 && s[0] == '.' && s[1] == '.') { while(v.len && v.buf[--v.len] != '/'); }
        else if(l && !(l == 1 && *s == '.')) { vstr_add_char(&v, '/'); vstr_add_strn(&v, s, l); }
        s += l;
    }
    if(!v.len) vstr_add_char(&v, '/');
    return mp_obj_new_str_from_vstr(&v);
}

/* open(name, mode="r"); encoding and newline are taken and not looked at */
static mp_obj_t mpy129_open(size_t na, mp_obj_t const *a, mp_map_t *kw)
{
    enum { A_file, A_mode, A_buffering, A_encoding, A_errors, A_newline };
    static mp_arg_t const args[] = {
        { MP_QSTR_file, MP_ARG_REQUIRED | MP_ARG_OBJ, { .u_obj = MP_OBJ_NULL } },
        { MP_QSTR_mode, MP_ARG_OBJ, { .u_obj = MP_ROM_QSTR(MP_QSTR_r) } },
        { MP_QSTR_buffering, MP_ARG_OBJ, { .u_rom_obj = MP_ROM_NONE } },
        { MP_QSTR_encoding, MP_ARG_OBJ, { .u_rom_obj = MP_ROM_NONE } },
        { MP_QSTR_errors, MP_ARG_OBJ, { .u_rom_obj = MP_ROM_NONE } },
        { MP_QSTR_newline, MP_ARG_OBJ, { .u_rom_obj = MP_ROM_NONE } },
    };
    mp_arg_val_t v[MP_ARRAY_SIZE(args)];
    mp_arg_parse_all(na, a, kw, MP_ARRAY_SIZE(args), args, v);
    char const *path = at(v[A_file].u_obj), *mode = mp_obj_str_get_str(v[A_mode].u_obj);
    char how = 0;
    bool plus = false, bin = false, text = false, bad = false;
    for(char const *m = mode; *m; m++) {
        if(strchr("rwax", *m)) { bad |= how != 0; how = *m; }
        else if(*m == '+') { bad |= plus; plus = true; }
        else if(*m == 'b') { bad |= bin; bin = true; }
        else if(*m == 't') { bad |= text; text = true; }
        else bad = true;
    }
    if(bad || !how || (bin && text)) mp_raise_ValueError(MP_ERROR_TEXT("mode: r, w, a or x, with b or + after it"));

    file_t *f = mp_obj_malloc(file_t, bin ? &bytes_type : &text_type);
    f->next = NULL;
    size_t l = strlen(path) + 1;
    f->path = m_new(char, l);
    memcpy(f->path, path, l);
    f->b = NULL;
    f->n = f->cap = f->pos = 0;
    f->rd = how == 'r' || plus;
    f->wr = how != 'r' || plus;
    f->append = how == 'a';
    f->listed = false;
    f->dirty = false;
    f->open = true;
    if(mpy_fs_closed(path)) fail(PYFS_PROTECTED, path);
    make_room();
    settle(path, false, false);         /* (also before "w": if the new one does not fit, this one is there) */
    int size, r = mpy_fs_stat(path, &size);
    if(r == PYFS_FOLDER) fail(-MP_EISDIR, path);
    if(r < 0 && r != -MP_ENOENT) fail(r, path);
    if(r == PYFS_FILE && how == 'x') fail(-MP_EEXIST, path);
    if(r < 0 && how == 'r') fail(-MP_ENOENT, path);
    if(f->wr) ok(mpy_fs_can_write(path), path);
    if(r == PYFS_FILE && (how == 'r' || how == 'a')) {
        f->b = m_new(char, size + 1);   /* (first, so that no memory is a MemoryError with nothing left behind) */
        f->cap = size + 1;
        char *t;
        int n;
        ok(mpy_fs_read(path, &t, &n), path);
        if(n > size) n = size;
        if(!bin && !f->wr) {            /* a text only read: CR LF is one end of line */
            for(int i = 0; i < n; i++) if(t[i] != '\r' || (i + 1 < n && t[i + 1] != '\n')) f->b[f->n++] = t[i];
        }
        else { memcpy(f->b, t, n); f->n = n; }
        free(t);
        if(how == 'a') f->pos = f->n;
    }
    else f->dirty = true;               /* a new or emptied file is there even with nothing written */
    if(f->wr) {
        if(!mpy_fs_key(path, f->key)) fail(-MP_EINVAL, path);
        list(f);
    }
    return MP_OBJ_FROM_PTR(f);
}
MP_DEFINE_CONST_FUN_OBJ_KW(mp_builtin_open_obj, 1, mpy129_open);

//--- os ------------------------------------------------------------------------------------------


/* the names in a folder, a folder's with "/" after it (py_fs.c), into two lists; dirs NULL: all into files */
static int names(char const *path, mp_obj_t dirs, mp_obj_t files)
{
    char *t;
    settle(path, true, false);
    int n = mpy_fs_list(path, &t);
    if(n < 0) return n;
    nlr_buf_t nlr;
    if(nlr_push(&nlr) == 0) {
        char const *s = t;
        for(int i = 0; i < n; i++, s += strlen(s) + 1) {
            size_t l = strlen(s);
            bool folder = l && s[l - 1] == '/';
            mp_obj_list_append(folder && dirs ? dirs : files, text(s, l - folder));
        }
        nlr_pop();
        free(t);
        return n;
    }
    free(t);
    nlr_jump(nlr.ret_val);
}
static mp_obj_t os_listdir(size_t na, mp_obj_t const *a)
{
    char const *path = na ? at(a[0]) : mpy129_cwd;
    mp_obj_t l = mp_obj_new_list(0, NULL);
    ok(names(path, MP_OBJ_NULL, l), path);
    return l;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(os_listdir_obj, 0, 1, os_listdir);
static mp_obj_t os_remove(mp_obj_t o) { char const *p = at(o); settle(p, false, true); ok(mpy_fs_remove(p), p); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_1(os_remove_obj, os_remove);
static mp_obj_t os_mkdir(mp_obj_t o) { char const *p = at(o); ok(mpy_fs_mkdir(p), p); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_1(os_mkdir_obj, os_mkdir);
static mp_obj_t os_rmdir(mp_obj_t o) { char const *p = at(o); settle(p, true, false); ok(mpy_fs_rmdir(p), p); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_1(os_rmdir_obj, os_rmdir);
static mp_obj_t os_rename(mp_obj_t o, mp_obj_t to)
{
    char const *p = at(o), *q = at(to);
    settle(p, true, true);
    settle(q, false, false);
    ok(mpy_fs_rename(p, q), p);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(os_rename_obj, os_rename);
/* rename, over a file that is there: that one is deleted first, when everything says the rename will go through */
static mp_obj_t os_replace(mp_obj_t o, mp_obj_t to)
{
    char const *p = at(o), *q = at(to);
    settle(p, true, true);
    settle(q, false, true);
    if(mpy_fs_closed(p)) fail(PYFS_PROTECTED, p);
    if(mpy_fs_closed(q)) fail(PYFS_PROTECTED, q);
    int size, from = ok(mpy_fs_stat(p, &size), p), there = mpy_fs_stat(q, &size);
    char a[MPY_FS_KEY], b[MPY_FS_KEY];
    if(there == PYFS_FOLDER && from == PYFS_FILE) fail(-MP_EISDIR, q);
    if(there == PYFS_FILE && from == PYFS_FILE && mpy_fs_key(p, a) && mpy_fs_key(q, b) && strcmp(a, b)) {
        ok(mpy_fs_can_write(q), q);
        ok(mpy_fs_remove(q), q);
    }
    ok(mpy_fs_rename(p, q), p);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(os_replace_obj, os_replace);
static mp_obj_t os_getcwd(void) { return *mpy129_cwd ? text(mpy129_cwd, strlen(mpy129_cwd)) : MP_OBJ_NEW_QSTR(MP_QSTR__slash_); }
static MP_DEFINE_CONST_FUN_OBJ_0(os_getcwd_obj, os_getcwd);
static mp_obj_t os_chdir(mp_obj_t o)
{
    char const *p = at(o);
    int size;
    if(mpy_fs_closed(p)) fail(PYFS_PROTECTED, p);
    if(ok(mpy_fs_stat(p, &size), p) != PYFS_FOLDER) fail(-MP_ENOTDIR, p);
    char const *full = str(absolute(o));
    if(strlen(full) >= sizeof mpy129_cwd) fail(-MP_EINVAL, p);
    strcpy(mpy129_cwd, full[1] ? full : "");
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_chdir_obj, os_chdir);
/* makedirs(name, mode=0o777, exist_ok=False) */
static mp_obj_t os_makedirs(size_t na, mp_obj_t const *a, mp_map_t *kw)
{
    mp_map_elem_t *e = mp_map_lookup(kw, MP_OBJ_NEW_QSTR(MP_QSTR_exist_ok), MP_MAP_LOOKUP);
    bool exist_ok = e ? mp_obj_is_true(e->value) : na > 2 && mp_obj_is_true(a[2]);
    char const *full = str(absolute(a[0]));
    size_t l = strlen(full);
    char *p = m_new(char, l + 1);
    memcpy(p, full, l + 1);
    for(size_t i = 1; i <= l; i++) {
        if(p[i] && p[i] != '/') continue;
        char was = p[i];
        p[i] = 0;
        int size, r = mpy_fs_stat(p, &size);
        if(r == -MP_ENOENT) ok(mpy_fs_mkdir(p), p);
        else if(ok(r, p) != PYFS_FOLDER) fail(was ? -MP_ENOTDIR : -MP_EEXIST, p);
        else if(!was && !exist_ok) fail(-MP_EEXIST, p);
        p[i] = was;
    }
    if(!full[1] && !exist_ok) fail(-MP_EEXIST, full);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(os_makedirs_obj, 1, os_makedirs);
static mp_obj_t os_sync(void) { mpy129_files_end(); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(os_sync_obj, os_sync);
static mp_obj_t os_stat(mp_obj_t o)
{
    static qstr const fields[] = { MP_QSTR_st_mode, MP_QSTR_st_ino, MP_QSTR_st_dev, MP_QSTR_st_nlink, MP_QSTR_st_uid,
                                   MP_QSTR_st_gid, MP_QSTR_st_size, MP_QSTR_st_atime, MP_QSTR_st_mtime, MP_QSTR_st_ctime };
    char const *p = at(o);
    settle(p, false, false);
    int size = 0, r = ok(mpy_fs_stat(p, &size), p);
    mp_obj_t t[10];
    for(int i = 0; i < 10; i++) t[i] = MP_OBJ_NEW_SMALL_INT(0);        /* (the storage keeps no times) */
    t[0] = MP_OBJ_NEW_SMALL_INT(r == PYFS_FOLDER ? 0x4000 : 0x8000);
    t[6] = MP_OBJ_NEW_SMALL_INT(size);
    return mp_obj_new_attrtuple(fields, 10, t);
}
static MP_DEFINE_CONST_FUN_OBJ_1(os_stat_obj, os_stat);

//--- os.walk

/* "a" and "b": "a/b" */
static mp_obj_t under(mp_obj_t dir, mp_obj_t name)
{
    char const *d = str(dir);
    vstr_t v;
    vstr_init(&v, 32);
    vstr_add_str(&v, d);
    if(v.len && v.buf[v.len - 1] != '/') vstr_add_char(&v, '/');
    vstr_add_str(&v, str(name));
    return mp_obj_new_str_from_vstr(&v);
}
/* (dir, dirs, files) of a folder; MP_OBJ_NULL: it cannot be listed (left out, as on a PC) */
static mp_obj_t level(mp_obj_t dir)
{
    mp_obj_t t[3] = { dir, mp_obj_new_list(0, NULL), mp_obj_new_list(0, NULL) };
    if(names(at(dir), t[1], t[2]) < 0) return MP_OBJ_NULL;
    return mp_obj_new_tuple(3, t);
}
typedef struct {
    mp_obj_base_t base;
    mp_fun_1_t iternext;
    mp_obj_t todo, last;                /* folders to come; the one just given, whose dirs the script may have cut */
} walk_t;
static mp_obj_t walk_next(mp_obj_t self)
{
    walk_t *w = MP_OBJ_TO_PTR(self);
    if(w->last != MP_OBJ_NULL) {
        mp_obj_t *t, *d;
        size_t n;
        mp_obj_get_array_fixed_n(w->last, 3, &t);
        mp_obj_get_array(t[1], &n, &d);
        while(n--) mp_obj_list_append(w->todo, under(t[0], d[n]));
        w->last = MP_OBJ_NULL;
    }
    size_t n;
    mp_obj_t *d;
    while(mp_obj_get_array(w->todo, &n, &d), n) {
        mp_obj_t r = level(mp_obj_subscr(w->todo, MP_OBJ_NEW_SMALL_INT(-1), MP_OBJ_SENTINEL));
        mp_obj_subscr(w->todo, MP_OBJ_NEW_SMALL_INT(-1), MP_OBJ_NULL);     /* del todo[-1] */
        if(r != MP_OBJ_NULL) return w->last = r;
        mpy129_work(64);
    }
    return MP_OBJ_STOP_ITERATION;
}
/* bottom up: what is under a folder before it, so that a whole tree can be deleted */
static void walk_up(mp_obj_t dir, mp_obj_t out)
{
    mp_cstack_check();
    mp_obj_t r = level(dir), *t, *d;
    if(r == MP_OBJ_NULL) return;
    size_t n;
    mp_obj_get_array_fixed_n(r, 3, &t);
    mp_obj_get_array(t[1], &n, &d);
    for(size_t i = 0; i < n; i++) walk_up(under(dir, d[i]), out);
    mp_obj_list_append(out, r);
}
/* walk(top, topdown=True) */
static mp_obj_t os_walk(size_t na, mp_obj_t const *a, mp_map_t *kw)
{
    mp_map_elem_t *e = mp_map_lookup(kw, MP_OBJ_NEW_QSTR(MP_QSTR_topdown), MP_MAP_LOOKUP);
    if(!(e ? mp_obj_is_true(e->value) : na < 2 || mp_obj_is_true(a[1]))) {
        mp_obj_t out = mp_obj_new_list(0, NULL);
        walk_up(a[0], out);
        return mp_getiter(out, NULL);
    }
    walk_t *w = mp_obj_malloc(walk_t, &mp_type_polymorph_iter);
    w->iternext = walk_next;
    w->todo = mp_obj_new_list(1, (mp_obj_t *)a);
    w->last = MP_OBJ_NULL;
    return MP_OBJ_FROM_PTR(w);
}
static MP_DEFINE_CONST_FUN_OBJ_KW(os_walk_obj, 1, os_walk);

//--- os.path

static int kind(mp_obj_t o) { char const *p = at(o); int n; settle(p, false, false); return mpy_fs_stat(p, &n); }
static mp_obj_t path_exists(mp_obj_t p) { return mp_obj_new_bool(kind(p) > 0); }
static MP_DEFINE_CONST_FUN_OBJ_1(path_exists_obj, path_exists);
static mp_obj_t path_isfile(mp_obj_t p) { return mp_obj_new_bool(kind(p) == PYFS_FILE); }
static MP_DEFINE_CONST_FUN_OBJ_1(path_isfile_obj, path_isfile);
static mp_obj_t path_isdir(mp_obj_t p) { return mp_obj_new_bool(kind(p) == PYFS_FOLDER); }
static MP_DEFINE_CONST_FUN_OBJ_1(path_isdir_obj, path_isdir);
static mp_obj_t path_getsize(mp_obj_t o) { char const *p = at(o); int n = 0; settle(p, false, false); ok(mpy_fs_stat(p, &n), p); return MP_OBJ_NEW_SMALL_INT(n); }
static MP_DEFINE_CONST_FUN_OBJ_1(path_getsize_obj, path_getsize);
static MP_DEFINE_CONST_FUN_OBJ_1(path_abspath_obj, absolute);
static mp_obj_t path_basename(mp_obj_t p)
{
    char const *s = str(p), *l = strrchr(s, '/');
    l = l ? l + 1 : s;
    return text(l, strlen(l));
}
static MP_DEFINE_CONST_FUN_OBJ_1(path_basename_obj, path_basename);
static mp_obj_t path_dirname(mp_obj_t p)
{
    char const *s = str(p), *l = strrchr(s, '/');
    return text(s, !l ? 0 : l == s ? 1 : (size_t)(l - s));
}
static MP_DEFINE_CONST_FUN_OBJ_1(path_dirname_obj, path_dirname);
static mp_obj_t path_splitext(mp_obj_t p)
{
    char const *s = str(p), *b = strrchr(s, '/'), *d;
    b = b ? b + 1 : s;
    while(*b == '.') b++;               /* (".x" is a name, no ending) */
    d = strrchr(b, '.');
    if(!d) d = s + strlen(s);
    mp_obj_t t[2] = { text(s, d - s), text(d, strlen(d)) };
    return mp_obj_new_tuple(2, t);
}
static MP_DEFINE_CONST_FUN_OBJ_1(path_splitext_obj, path_splitext);
static mp_obj_t path_join(size_t na, mp_obj_t const *a)
{
    vstr_t v;
    vstr_init(&v, 32);
    for(size_t i = 0; i < na; i++) {
        char const *s = str(a[i]);
        if(*s == '/') vstr_reset(&v);
        else if(v.len && v.buf[v.len - 1] != '/') vstr_add_char(&v, '/');
        vstr_add_str(&v, s);
    }
    return mp_obj_new_str_from_vstr(&v);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR(path_join_obj, 1, path_join);
static mp_obj_t path_split(mp_obj_t p)
{
    mp_obj_t t[2] = { path_dirname(p), path_basename(p) };
    return mp_obj_new_tuple(2, t);
}
static MP_DEFINE_CONST_FUN_OBJ_1(path_split_obj, path_split);
static mp_rom_map_elem_t const path_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_path) },
    { MP_ROM_QSTR(MP_QSTR_sep), MP_ROM_QSTR(MP_QSTR__slash_) },
    { MP_ROM_QSTR(MP_QSTR_exists), MP_ROM_PTR(&path_exists_obj) },
    { MP_ROM_QSTR(MP_QSTR_isfile), MP_ROM_PTR(&path_isfile_obj) },
    { MP_ROM_QSTR(MP_QSTR_isdir), MP_ROM_PTR(&path_isdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_getsize), MP_ROM_PTR(&path_getsize_obj) },
    { MP_ROM_QSTR(MP_QSTR_basename), MP_ROM_PTR(&path_basename_obj) },
    { MP_ROM_QSTR(MP_QSTR_dirname), MP_ROM_PTR(&path_dirname_obj) },
    { MP_ROM_QSTR(MP_QSTR_split), MP_ROM_PTR(&path_split_obj) },
    { MP_ROM_QSTR(MP_QSTR_splitext), MP_ROM_PTR(&path_splitext_obj) },
    { MP_ROM_QSTR(MP_QSTR_abspath), MP_ROM_PTR(&path_abspath_obj) },
    { MP_ROM_QSTR(MP_QSTR_join), MP_ROM_PTR(&path_join_obj) },
};
static MP_DEFINE_CONST_DICT(path_dict, path_table);
static mp_obj_module_t const path_module = { .base = { &mp_type_module }, .globals = (mp_obj_dict_t *)&path_dict };

static mp_rom_map_elem_t const os_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_os) },
    { MP_ROM_QSTR(MP_QSTR_name), MP_ROM_QSTR(MP_QSTR_cg100) },
    { MP_ROM_QSTR(MP_QSTR_sep), MP_ROM_QSTR(MP_QSTR__slash_) },
    { MP_ROM_QSTR(MP_QSTR_path), MP_ROM_PTR(&path_module) },
    { MP_ROM_QSTR(MP_QSTR_listdir), MP_ROM_PTR(&os_listdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_remove), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_unlink), MP_ROM_PTR(&os_remove_obj) },
    { MP_ROM_QSTR(MP_QSTR_mkdir), MP_ROM_PTR(&os_mkdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_rmdir), MP_ROM_PTR(&os_rmdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_rename), MP_ROM_PTR(&os_rename_obj) },
    { MP_ROM_QSTR(MP_QSTR_stat), MP_ROM_PTR(&os_stat_obj) },
    { MP_ROM_QSTR(MP_QSTR_getcwd), MP_ROM_PTR(&os_getcwd_obj) },
    { MP_ROM_QSTR(MP_QSTR_chdir), MP_ROM_PTR(&os_chdir_obj) },
    { MP_ROM_QSTR(MP_QSTR_replace), MP_ROM_PTR(&os_replace_obj) },
    { MP_ROM_QSTR(MP_QSTR_makedirs), MP_ROM_PTR(&os_makedirs_obj) },
    { MP_ROM_QSTR(MP_QSTR_walk), MP_ROM_PTR(&os_walk_obj) },
    { MP_ROM_QSTR(MP_QSTR_sync), MP_ROM_PTR(&os_sync_obj) },
};
static MP_DEFINE_CONST_DICT(os_dict, os_table);
mp_obj_module_t const mpy129_module_os = { .base = { &mp_type_module }, .globals = (mp_obj_dict_t *)&os_dict };
MP_REGISTER_EXTENSIBLE_MODULE(MP_QSTR_os, mpy129_module_os);
