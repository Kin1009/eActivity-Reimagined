/* BACKPIC: Display Settings > Background: a picture of one's own behind every screen (backpic.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* the picture shown as the settings and the theme say, or taken away. After theme_set (which takes it away), and never at every key:
   it reads a file */
void back_load(void);
/* MEMKEEP: its bytes if a part that finds no memory can have them, and that done (parts.c). back_again: HOME has it again, when there is
   room; true: it was read, and all of the screen is to be drawn */
int back_held(void);
bool back_give(void);
bool back_again(void);
/* the row's value: "Off", or the picture's name */
char const *back_name(void);
/* Picture Level: its row is there while a picture is on */
bool back_on(void);
char const *back_strength(void);
/* the rows' lists, backpick.c: PART_READY(docs) first */
void back_choose_strength(void (*behind)(void));
/* the row's list: Off and the pictures in My files */
void back_choose(void (*behind)(void));

/* --- between backpic.c and backpick.c */
#define BP_FILE  "CG100P.BGP"
#define BP_MAGIC 0x43474250u            /* "CGBP" */
#define BP_BYTES (DWIDTH * DHEIGHT * 2)
#define BP_PART  16384
#define PIC_ON   (set_v[SI_BACKPIC] & 1)

/* the file: this, then the picture. 64 bytes; the picture's name and size in My files, to know it again */
typedef struct { uint32_t magic, sum, size; char name[52]; } bphead_t;
_Static_assert(sizeof(bphead_t) == 64, "");
extern bphead_t back_head;              /* the file's; magic 0: there is none */
extern bool back_head_read;
void back_head_get(void);
uint32_t back_sum(uint16_t const *px);
void back_none(void);
void back_file_delete(void);
int back_file_write(int at, void const *p, int n);     /* p on the heap or the stack, not a constant of a part */
void back_pic_set(bool on);
extern uint8_t const back_strengths[];
int back_strength_now(void);
char const *back_strength_name(int i);
