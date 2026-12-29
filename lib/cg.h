/* cg.h: the shared base for Sayer's fx-CG100 add-ins.

   Start:   if(!cg_init()) return 1;
   Loop:    keys_update(); ...draw...; dupdate(); cg_sleep_ms(16);
   Finish:  cg_quit(); return 0;

   Drawing is gint's (gint/display.h): dclear, drect, dline, dpixel, dimage,
   dupdate. The screen is 396 x 224 (DWIDTH x DHEIGHT), colours are RGB565:
   C_RGB(r, g, b) with each part 0-31. Rules and background: ../README.md. */
#ifndef CG_H
#define CG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <gint/display.h>
#include "clock.h"     /* CLK1: the power modes (Battery Saver / Normal / Fast) */

//--- System ------------------------------------------------------------------

/* Checks the calculator and OS, protects the add-in's code pages against the
   OS (needed for files), starts the millisecond clock, waits for the launch
   key to be released. If it returns false, return from main() at once.
   Hold DEL while launching for a safe start (no page pinning). */
bool cg_init(void);
/* BOOT1: the loader started this add-in at power-on (its info list, tag 0x20) */
bool cg_power_on_start(void);
uint32_t cg_load_tag(uint32_t tag);     /* V103POWER: a loader info tag's value, 0 if absent */
/* Set true before cg_init() to list each start-up step on screen: if the
   add-in dies while starting, the last line names the step. */
extern bool cg_trace;
/* Waits for all keys to be released and stops the clock. Call before
   returning from main(). */
void cg_quit(void);
/* Milliseconds since cg_init() (one step per tick: 4 ms unless cg_tick_ms()
   changed it; pauses during file access). GINT1: on the CG100+ gint
   (GINT_CU) it is real time from a free-running 32768 Hz timer, file access
   and the OS's power-off included. */
uint32_t cg_ms(void);
/* V200G3D: microseconds, about 30 at a time whatever the tick is: for measuring how long a piece of work takes
   (it wraps after 71 minutes: only use differences) */
uint32_t cg_us(void);
void cg_sleep_ms(int ms);
/* V200POWER: a pause inside work (between an animation's frames): asleep for ms, less when a key goes down. While the key interrupt can't be used (a key is held) at most poll: look at the keys, call again.
   The tick goes on */
void cg_nap(int ms, int poll);
/* V200REAL: called before each sleep of a key wait, if set (CG100+: its watchdog, stall.c). Short, no OS calls */
extern void (*cg_idle_hook)(void);
/* BATLOG1: ms the CPU has slept since cg_init(): in the key waits (cg_idle,
   cg_idle_for) and cg_sleep_ms. cg_ms() minus this is the time it was awake
   (the OS's power-off is neither: count it apart). */
uint32_t cg_slept_ms(void);
/* BAT1: the clock's tick, in ms (4 by default: 250 wake-ups a second). Every
   tick wakes the CPU, so an add-in that waits for keys most of the time can
   slow it: CG100+ uses 16. 0 = back to 4. */
void cg_tick_ms(int ms);
/* V200SNAP: called at every tick, in its interrupt: only while the program works or sleeps in sleep(); the key waits'
   long sleeps have no tick. NULL: none */
extern void (*cg_tick_hook)(void);
/* BAT1: sleep until the clock's next tick (the CPU sleeps in between).
   key_wait() and key_wait_timeout() wait this way, one key scan per tick.
   It also looks after the remote link (closed while no cable is in). */
void cg_idle(void);
/* GINT1: sleep for up to ms (ms < 0: no deadline of the caller's own). On the
   CG100+ gint (GINT_CU, toolchain-gint1) nothing ticks while nobody presses a
   key: one timer for the deadline, and the key scanner's interrupt wakes it
   on a key (once that interrupt has been seen to work; until then, and while
   a key is held, it wakes every tick as cg_idle() does). On any other gint it
   is cg_idle(). key_wait() and key_wait_timeout() wait this way. */
void cg_idle_for(int ms);
void cg_keys_unsettled(void);   /* V200CATBACK (idle.h): somebody else had the keys: for a moment they are looked at every tick */
/* BAT1: send only this box of the VRAM to the display (corners included),
   e.g. a blinking cursor, instead of the whole frame with dupdate(). */
void cg_update_rect(int x0, int y0, int x1, int y1);

//--- The panel (lib/panel.c) --------------------------------------------------
/* V200TEAR: the glass is refreshed from the panel's memory, a row at a time from the top, about 60 times a second. dupdate(),
   cg_update_rect() and the calls below begin when the refresh can't meet the write on its way, so no picture is seen half old and
   half new (at most about half a refresh later; on a panel that doesn't say where its refresh is, at once). An add-in that uses the first two
   has nothing to do. Send one piece per picture: two pieces can be seen one refresh apart. */
/* rows of a full-width picture (its row 0 is fb), a multiple of 4 of them from a multiple of 4, by DMA. wait: until it is there, else
   panel's calls wait for it (don't draw into these rows before) */
void cg_panel_send(uint16_t const *fb, int y, int rows, bool wait);
/* before pixels sent another way: rows y0-y1 from the top in one go, each taking lo to hi ns */
void cg_panel_wait(int y0, int y1, int lo, int hi);
/* false: pictures go out at once, as without this file (to compare: tear/) */
void cg_panel_step(bool on);
/* how long a refresh is, in ms, rounded up: more pictures than one in this time are not seen (17 if not known) */
int cg_panel_ms(void);
/* watch the panel for two refreshes to learn its pace; done by itself in the first key wait. Once a session */
void cg_panel_learn(void);
typedef struct {
    int state;                  /* 1: in step; -1: the panel does not say its line; 0: not looked yet */
    int id, lines, ns, row_ns;  /* 0xDA; lines of a refresh, the blank ones too; ns a line; ns a row by DMA */
    uint32_t us, waits, waited; /* a refresh; how often a picture was timed, and us waited for it in all */
} cg_panel_info_t;
cg_panel_info_t cg_panel_info(void);
/* an add-in that also sends pictures from an interrupt has its own of these: the panel is the caller's until give (false: not now) */
bool cg_panel_take(void);
void cg_panel_give(void);
/* "02.20.0000" */
char const *cg_os_version(void);
/* Free heap in bytes (malloc can give about this much in total). */
size_t cg_ram_free(void);
/* Size of the add-in's code + data image in bytes. */
uint32_t cg_image_size(void);
/* Emergency exit: hold SHIFT + 7 + 3 + AC for 2 s and the add-in quits, even
   from an endless loop. On by default. */
void cg_kill_chord(bool enabled);
/* V101CRASH: the chord's abort() is meant (cgos/src/elog.c tells it from a crash's) */
extern volatile bool cg_abort_meant;

//--- Remote link --------------------------------------------------------------

/* With the calculator on USB, `cg100-remote` on the laptop takes screenshots
   and presses keys in the running add-in. cg_init() opens the link unless
   cg_remote is set to false first; cg_quit() closes it. Key presses arrive
   through keys_update() / key_wait() like real ones.
   BAT1: the USB module draws current while open, so the link is only open
   while a cable is in. V110FIXES: lib/linkplan.h has when. V200CABLE: and only from a
   key wait, if cg_link_wanted() (lib/cable.h: who has the cable). */
extern bool cg_remote;
bool cg_remote_start(void);
/* One block of cg100-remote's LZ format; returns the unpacked size or -1 */
int cg_lz_unpack(uint8_t const *s, int slen, uint8_t *dst, int dmax);
void cg_remote_stop(void);
bool cg_remote_connected(void);
/* ... and is being talked to: a message in the last two minutes, or a replay */
bool cg_remote_used(void);
/* CLK1: the USB module is powered (link open, host or not): never a raised clock */
bool cg_remote_open(void);
/* V110FIXES: around everything that enters the OS (a world switch): the USB module is off in
   between, whatever a host is doing. They nest; the link opens again by linkplan.h's rules */
void cg_remote_hold(void);
void cg_remote_release(void);
bool cg_remote_busy(void);      /* a host is talking: look every tick */
void cg_remote_row(uint16_t *dst, int y);   /* weak: a row of the panel as shown, for screenshots */

/* V110FIXES: what is running now, kept in RAM that survives a RESTART (elog.c gives the place): a hang
   writes nothing, so the next start says where it was. 0: nothing. No storage is written for it */
enum { CG_MARK_LINK = 1, CG_MARK_FILE, CG_MARK_BATTERY, CG_MARK_IDLE };
extern volatile uint32_t *cg_mark_at;
void cg_mark(int id);
/* V200REAL: counts every look at the keys (any of the functions below), for a watch over a program that hangs */
extern volatile uint32_t cg_key_looks;
/* V200SELFTEST: true: every key counts as up, the cable's too (keys_raw() still says how they are) */
extern bool cg_keys_off;

//--- Keys ---------------------------------------------------------------------

/* Codes are (row << 4) | (7 - column), read straight from the keyboard chip.
   gint's own key names are wrong for part of this keyboard: never use
   getkey() or keydown(). */
enum {
    K_ON = 0x91, K_HOME = 0x92, K_PREVTAB = 0x93, K_UP = 0x94, K_NEXTTAB = 0x95, K_PGUP = 0x96,
    K_SETTINGS = 0x81, K_BACK = 0x82, K_LEFT = 0x83, K_OK = 0x84, K_RIGHT = 0x85, K_PGDOWN = 0x86,
    K_SHIFT = 0x71, K_ALPHA = 0x72, K_VARIABLE = 0x73, K_DOWN = 0x74, K_CATALOG = 0x75, K_TOOLS = 0x76,
    K_XTT = 0x61, K_FRAC = 0x62, K_SQRT = 0x63, K_POW = 0x64, K_SQUARE = 0x65, K_EXP = 0x66,
    K_COMMA = 0x51, K_SIN = 0x52, K_COS = 0x53, K_TAN = 0x54, K_LPAR = 0x55, K_RPAR = 0x56,
    K_7 = 0x41, K_8 = 0x42, K_9 = 0x43, K_DEL = 0x44,
    K_4 = 0x31, K_5 = 0x32, K_6 = 0x33, K_MUL = 0x34, K_DIV = 0x35,
    K_1 = 0x21, K_2 = 0x22, K_3 = 0x23, K_PLUS = 0x24, K_MINUS = 0x25,
    K_0 = 0x11, K_DOT = 0x12, K_EXP10 = 0x13, K_FORMAT = 0x14, K_EXE = 0x15,
    K_AC = 0x07,
};

/* Read the keyboard. Call once per frame; the functions below answer from
   this reading. */
void keys_update(void);
bool key_down(int code);       /* held now */
bool key_pressed(int code);    /* went down since the last keys_update() */
bool key_released(int code);   /* went up since the last keys_update() */
/* Casio's auto-repeat, as OS 02.20 does it (EZ2, read from the OS's key
   interrupt handler at 0x8029AD5C; REPORT-ez2.md):
   - only the four cursor keys repeat (the handler checks for exactly those
     matrix places; the mode in which any key repeats, 0x8029B138, is never
     switched on). DEL, digits, EXE, OK and the menu keys give one press;
   - the first repeat comes 20 key-scan ticks after the press, then one every
     2 ticks while the OS waits for a key (every key wait sets this with
     0x8029B3B4(20, 2) through 0x8025F8FC). A tick is KEYSC's interval,
     KIUINTERVALREG = 200 (0x8029AB6A): 25 ms, Casio's key tick since the
     fx-9860 (Bkey_Set_RepeatTime counts in it), so 500 ms, then 50 ms
     (20 a second). The emulator cannot hold a key: the tick length is the
     one number still to be timed on the device (DEVICE-TODO.md).
   A gap of more than KEY_STALL_MS between two scans (the program was busy)
   restarts the wait (KEY_REPEAT_NEXT_MS once repeating), so a held key never
   fires a burst after a slow step (INP1). The repeats keep to their 50 ms
   on average whatever the scan tick (16 ms in CG100+: 48 or 64 ms apart). */
#define KEY_REPEAT_FIRST_MS 500
#define KEY_REPEAT_NEXT_MS  50
#define KEY_STALL_MS        100
/* V110DAILY: CG100+'s extras (key_accel, set by cgos's keywait.c): an arrow held on speeds up evenly,
   every 50 ms until it has been held KEY_ACCEL_FROM_MS, then each gap a little shorter, down to
   KEY_REPEAT_FAST_MS at KEY_ACCEL_TO_MS (20 a second to 33, no jumps). DEL keeps 50 ms. With the
   extras off, OS 02.20's own 500 / 50 ms. */
#define KEY_REPEAT_FAST_MS  30
#define KEY_ACCEL_FROM_MS   1500
#define KEY_ACCEL_TO_MS     2500
extern bool key_accel;
static inline int key_repeat_gap(int held_ms, bool accel)
{
    if(!accel || held_ms <= KEY_ACCEL_FROM_MS) return KEY_REPEAT_NEXT_MS;
    if(held_ms >= KEY_ACCEL_TO_MS) return KEY_REPEAT_FAST_MS;
    return KEY_REPEAT_NEXT_MS - (KEY_REPEAT_NEXT_MS - KEY_REPEAT_FAST_MS) * (held_ms - KEY_ACCEL_FROM_MS)
        / (KEY_ACCEL_TO_MS - KEY_ACCEL_FROM_MS);
}
/* V200HOLD: with key_accel, a key that does not repeat by itself (PAGE UP, PAGE DOWN, + and - as zoom) repeats when the
   program asks for it, each time it was given the key and did something that can go on: the next one comes
   KEY_HOLD_FIRST_MS after the press, then every KEY_HOLD_NEXT_MS, if the key is still down. Not asked (the end of the
   list, a screen where the key is a switch): the key stays one press. */
#define KEY_HOLD_FIRST_MS 400
#define KEY_HOLD_NEXT_MS  150
void key_hold_on(void);
/* V200CATBACK: with key_type_repeats (off unless the program sets it), a key that typed something goes on typing while it is held, as on
   a PC: the program calls key_type_on(the key) each time it has typed it. DEL's delay and pace (KEY_REPEAT_FIRST_MS, KEY_REPEAT_NEXT_MS):
   an ordinary press is let go long before. One at a time: a repeat that is due while the program still draws is one, not several */
extern bool key_type_repeats;
void key_type_on(int code);
void key_type_off(void);
bool key_repeats(int code);
/* KEYS1: set by the program: DEL repeats too (keys.c) */
extern bool key_del_repeats;
/* Like key_pressed(), and then again and again while the key stays held
   (only for the keys key_repeats() names). For cursors and lists. */
bool key_repeat(int code);
/* EZ2: when the last key key_wait() / key_wait_timeout() gave was a repeat,
   how long (ms) that key has been held since it went down; 0 for a fresh
   press. Graph&Table pans further the longer an arrow is held. */
int key_held_ms(void);
/* V200GLIDE: ms until the repeat of the key being held is due (0: it is due), -1: no key is repeating, or it was let go
   (as key_fresh_down() or keys_update() last saw it). What a program does for show between two repeats ends in that time */
int key_repeat_left(void);
extern uint32_t key_last_at;     /* V110FIXES: cg_ms() of the last press (0: none) */
/* Code of a key that was just pressed, or -1. */
int key_any_pressed(void);
bool key_any_down(void);
/* V200SNAP: the matrix this moment (12 rows; from an interrupt too), a key in it, and: these were down already, any
   other key down at the next scan is a new press */
void keys_raw(uint8_t rows[12]);
extern uint8_t cg_start_keys[12];       /* V200SELFTEST: what was down as cg_init() began to wait for the release */
bool key_in(uint8_t const rows[12], int code);
void keys_known(uint8_t const rows[12]);
void keys_seen(uint8_t rows[12]);      /* V200CATBACK: as the last scan found it */
bool key_fresh_down(void);       /* V110MYTHEME: a key went down since the last key wait; it stays the next key */
/* Wait for the next key press (with repeat) and return its code. */
int key_wait(void);
/* The same, but gives up after ms milliseconds and returns -1 (for blinking). */
int key_wait_timeout(int ms);
/* Wait (at most 3 s) until every key is up. */
void key_wait_release(void);
/* "EXE", "sin", "7"... for a code; "?" if unknown. */
char const *key_name(int code);

//--- Text ---------------------------------------------------------------------

/* Four fonts with ASCII, Latin-1, Greek, arrows and maths symbols. Write the
   symbols straight into strings: "θ = π/3, √2 ≈ 1.414". */
extern font_t font_s;      /* small, 13 px lines */
extern font_t font_m;      /* normal, 17 px lines */
extern font_t font_l;      /* large bold, 23 px lines */
extern font_t font_mono;   /* fixed width, 14 px lines */

/* printf-style text with its top-left corner at (x, y). Returns the x just
   after the text. */
int text(int x, int y, int color, font_t const *font, char const *fmt, ...);
/* Same, centred on x / ending at x. */
void text_center(int x, int y, int color, font_t const *font, char const *fmt, ...);
void text_right(int x, int y, int color, font_t const *font, char const *fmt, ...);
int text_width(font_t const *font, char const *str);
int text_height(font_t const *font);
/* Word-wrapped text in a column of the given width; "\n" starts a new line.
   Returns the y below the last line. */
int text_wrap(int x, int y, int width, int color, font_t const *font, char const *str);

//--- Screens ------------------------------------------------------------------

#define CG_BG      C_WHITE
#define CG_FG      C_BLACK
#define CG_BAR     C_RGB(3, 4, 6)       /* title bar */
#define CG_ACCENT  C_RGB(31, 14, 2)     /* selection */
#define CG_DIM     C_RGB(12, 12, 12)

/* Clears the screen and draws the title bar. Content starts at y = 30. */
void ui_frame(char const *title);
/* A line of help at the bottom of the screen. */
void ui_hint(char const *hint);
/* A list to pick from. Up/down move, OK or EXE picks, BACK leaves.
   Returns the index picked, or -1. start = item selected at first. */
int ui_menu(char const *title, char const *const *items, int count, int start);
/* A message; waits for OK, EXE or BACK. */
void ui_message(char const *title, char const *text);
/* A question; OK or EXE = true, BACK = false. */
bool ui_confirm(char const *title, char const *text);

//--- 18-bit colour (optional) -------------------------------------------------

/* V110COLOUR: 262,144 colours instead of 65,536: red and blue get 64 steps as green has, so gradients, photos and
   greys band half as much. Only for add-ins that call these; the code is not even linked into the others.

     if(!cg_colour18_begin()) return 1;               a second frame buffer (260 KiB); false: no memory
     cg_colour18_pixel(x, y, 0xFF8040);               draw into it, colours are 0xRRGGBB
     cg_colour18_update();                            show it
     cg_colour18_end();                               free the buffer

   Text and gint's drawing: draw into gint's own screen as always, then copy it over with cg_colour18_from_vram().
   dupdate() shows gint's screen as before and can be mixed with cg_colour18_update() freely: each frame on the panel
   is whichever was sent last. The same for ui_message(), ui_menu(), files, SHIFT AC and leaving: the panel is in the
   OS's 16-bit format at every moment except inside the update itself, so there is nothing to switch back.

   Cost: a frame is 266,112 bytes against dupdate()'s 177,408, so 1.5 times its time to send, and the CPU waits for it
   (dupdate() returns while the DMA works). Interrupts wait up to a seventh of that. Redraw little and send only the
   rows that changed. Each part's low 2 bits are not shown (the panel has 6 bits a part).
   cg100-remote's shot shows gint's screen, not this one. */
extern uint8_t *cg_colour18_vram;       /* DWIDTH x DHEIGHT pixels of 3 bytes, R, G, B; NULL before begin */
bool cg_colour18_begin(void);
void cg_colour18_end(void);
void cg_colour18_update(void);
/* Rows y0 to y1 only, rounded out to whole blocks of 8 rows */
void cg_colour18_update_rows(int y0, int y1);
static inline void cg_colour18_pixel(int x, int y, uint32_t rgb)   /* (x, y) must be on the screen */
{
    uint8_t *p = cg_colour18_vram + (DWIDTH * y + x) * 3;
    p[0] = (uint8_t)(rgb >> 16);
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)rgb;
}
void cg_colour18_rect(int x0, int y0, int x1, int y1, uint32_t rgb);
/* A box of gint's screen into the buffer; pixels of the colour skip are left out (-1: none) */
void cg_colour18_from_vram(int x0, int y0, int x1, int y1, int skip);
/* What the panel answered at begin. ok false: a panel without this format (none is known in an fx-CG100): the same
   calls work and show 16-bit colour. */
typedef struct {
    bool ok;
    uint8_t panel;                      /* its ID: 50 or 82 */
    uint8_t before, set18, set16;       /* its format read back: as found, set to 18 bits (6), set back (5) */
} cg_colour18_info_t;
cg_colour18_info_t cg_colour18_info(void);

//--- Files --------------------------------------------------------------------

/* Files live in the root of the calculator's storage. Names are 8.3 ("SCORES.DAT").
   Each call hands control to the OS for a moment (tens of ms; writes can take
   longer): never call these every frame. Negative results are errors:
   -1 = no such file, -100.. = this library refused (bad name, no memory). */

/* Reads up to max bytes; returns the number read. */
int file_read(char const *name, void *buf, int max);
/* Reads up to size bytes starting at offset (for streaming a big file);
   returns the number read, 0 at or past the end. */
int file_read_part(char const *name, int offset, void *buf, int size);
/* V200GIAC: where a file is in flash, for something that is used in place: pages[0..n-1] the addresses of its 4 KiB pieces from offset (a
   multiple of 4096) on, as many as it has; its first size bytes in head. Both in P1 memory. The file's size, or negative. The OS moves files when
   storage is written: the addresses are good until the next call of the OS, and no longer (cg_codemap_pages, codemap.h) */
int file_pages(char const *name, void *head, int size, int offset, uint32_t *pages, int n);
/* ... and for whoever has read such a file through once: a file's name (or NULL), and true once a call here has written, renamed or deleted it
   (set it false again yourself). A computer's changes over the cable don't come through here */
extern char const *cg_file_watch;
extern bool cg_file_touched;
/* Storage files matching a pattern ("*.g3a"), in the OS's order, as MPM
   lists add-ins. Returns how many were written to out, or an error. */
#define FILE_NAME_MAX 40
typedef struct { char name[FILE_NAME_MAX + 1]; uint32_t size; } file_entry_t;
int file_list(char const *pattern, file_entry_t *out, int max);
/* V1APPS: every entry matching a pattern ("*", "DATA\\*"), folders included and of
   any size, in the OS's order; names up to FILE_NAME_MAX characters (longer ones
   are left out). Returns how many were written to out, or an error. */
#define FILE_NAME_MAX 40
typedef struct { char name[FILE_NAME_MAX + 1]; bool folder; uint32_t size; uint8_t cut; } file_find_t;
int file_find(char const *pattern, file_find_t *out, int max);
/* V101FILES: the same, with the names file_find leaves out: a name over FILE_NAME_MAX
   characters comes cut (cut 1), one with a character over U+00FF has '?' for it
   (cut 2); neither can be opened. Other names come as Latin-1 (U+0000-U+00FF). */
int file_find_all(char const *pattern, file_find_t *out, int max);
/* V1APPS: file_write with exactly size bytes (no pad byte for an odd size), for
   files read by other programs (CSV) */
int file_write_exact(char const *name, void const *data, int size);
/* Creates or replaces the file. Sizes are rounded up to an even number of
   bytes (an OS limit). Returns 0 or an error. */
int file_write(char const *name, void const *data, int size);
/* A big file in parts: offset 0 first (creates it with size total), then the
   rest in order; even part sizes except the last. Use for files over ~64 KB. */
int file_write_part(char const *name, int offset, void const *data, int size, int total);
/* V200SNAP: an empty file made anew; and size bytes (even, at an even place, its end at most) written into a file as
   it stands: at its end it grows. Each is one short storage call: storage is written 4 KB at a time, so a whole
   4 KB at a multiple of 4096 costs least (a file made with its size costs that for every 512 bytes: the OS fills
   it with zeros in steps of 512). 0 or an error. */
int file_create(char const *name);
int file_write_at(char const *name, int offset, void const *data, int size);
/* V1APPS2: the same with exactly total bytes (no pad byte; parts even but the last),
   for a big file read by other programs (CSV) */
int file_write_part_exact(char const *name, int offset, void const *data, int size, int total);
/* Size in bytes, or an error. */
int file_size(char const *name);
int file_delete(char const *name);
/* KEYS1: a folder (fine if it is there already); names may then be
   "FOLDER\\NAME.EXT". V1APPS2: folders up to three deep ("A\\B\\C\\NAME.EXT") */
int file_mkdir(char const *name);
/* V1APPS2: a folder or file renamed ("DATA" to "OLD", "A\\B" to "A\\C"); 0 or an error */
int file_rename(char const *from, char const *to);
/* V101CRASH: called (when set) after every storage call that failed, with the call's number (files.c's OP_*, or -1:
   no memory for the transfer), its error, the size and the name: CG100+'s error log (cgos/src/elog.c) */
extern void (*cg_file_error)(int op, int rc, int size, char const *name);
/* V110POLISH: called (when set) about each OS storage call: 1 it will write, 0 it only reads or looks, -1 it is over.
   True: the app shows its own busy icon, the OS's hourglass (drawn by the OS on the panel itself) stays off */
extern bool (*cg_file_busy)(int what);
/* RIG1: true while the rig replays keys over the cable: writes and deletes do
   nothing and return 0 (lib/remote.c "sandbox"; a restart ends it) */
extern bool cg_files_sandbox;
/* V200SELFTEST: while this is set it is asked first about every call here, and what it returns is the call's answer (nothing reaches
   storage then), unless that is CG_FILE_REAL. buf, size, offset, total as the call has them (an even size, where the OS wants one);
   CG_OP_FIND and CG_OP_FINDALL: name is the pattern, buf the caller's array, size its places */
enum { CG_OP_READ, CG_OP_WRITE, CG_OP_SIZE, CG_OP_DELETE, CG_OP_WRITE_PART, CG_OP_READ_PART, CG_OP_FIND, CG_OP_MKDIR, CG_OP_FINDALL,
    CG_OP_RENAME, CG_OP_CREATE, CG_OP_WRITE_AT, CG_OP_PAGES };
typedef struct { int op; char const *name, *to; void *buf; int size, offset, total; } cg_file_call_t;
#define CG_FILE_REAL (-32768)
extern int (*cg_file_fake)(cg_file_call_t const *c);

/* Save data with a length and a checksum, so a damaged or foreign file is
   refused instead of loaded. save_read() returns the size, or an error
   (-110 = not a save file or damaged, -111 = larger than max). */
int save_write(char const *name, void const *data, int size);
int save_read(char const *name, void *buf, int max);

/* Numbers for a diagnostics screen. V101TLB: the code pages are mapped on demand from a page
   table (codemap.h), nothing is pinned or repaired any more: pinned and repairs stay 0. */
typedef struct {
    int pages;        /* 4 KiB code pages in the table (0 from flash: the loader's) */
    int pinned;       /* (0) */
    int repairs;      /* (0) */
    int misses;       /* pages mapped again while the OS ran */
    int os_calls;     /* file operations so far */
    bool safe_start;  /* DEL was held at launch: the OS world keeps its own exception table */
} cg_protect_t;
cg_protect_t cg_protect_info(void);

/* FLASH1: true when the Casio Unlocked loader runs this add-in from flash (it was too big
   to copy to RAM): its code pages are 4 KiB flash blocks that gint-cu maps on demand
   (GINT_CU_FLASH), and the add-in's own file can't be written while it runs. V101TLB: an add-in
   copied to RAM gets a page table too (codemap.c), so "a table" is not "from flash": the table's
   first page is in flash (physical below 0x0C000000) only in flash mode. Always false with a gint
   without GINT_CU_FLASH. */
#if defined(__has_include)
#if __has_include(<gint/config.h>)        /* (not in the host builds of lib/ files: tests/gint1test.py) */
#include <gint/config.h>
#endif
#endif
#if defined(GINT_CU) && GINT_CU >= 1
#include <gint/cu.h>
#endif
#if defined(GINT_CU_FLASH)
static inline bool cg_flash_mode(void)
{
    return gint_cu_flash_pages != 0 && gint_cu_flash_table != 0
        && (*(uint32_t const *)(uintptr_t)gint_cu_flash_table & 0x1FFFFC00u) < 0x0C000000u;
}
#else
static inline bool cg_flash_mode(void) { return false; }
#endif

#endif /* CG_H */
