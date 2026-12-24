/* CG100+ (V1APPS2): the Memory app (memory.c). The apps' own groups of Main
   Memory show once the app has been used, as OS 02.20's do: main.c marks an app
   opened, Num Ineq a degree chosen (RAM only; memory.c also reads the apps' saved state). */
#pragma once

enum { MEM_SYSTEM = 1, MEM_DIST = 2, MEM_RECUR = 4, MEM_TABLE = 8, MEM_YDATA = 16,
       MEM_NUMINEQ = 32, MEM_STAT = 64, MEM_YSTAT = 128 };
void memory_mark(unsigned bits);
void memory_app_opened(int app);    /* main.c: the app's index (apps.h) */

/* memory.c's drawing, for explorer.c */
#include <stdbool.h>
#include <stdint.h>
void mem_count_free(void);              /* storage counted again */
uint32_t mem_free(void);
void mem_status(void);
void mem_tabs(void);
char const *mem_type(char const *name);
void mem_size_text(uint32_t n, char *out);
void mem_row(int y, char const *name, int size, bool folder, bool lit, bool sb);
void mem_scrollbar(int n, int first);
void mem_load_g4m(char const *path, int size, void (*behind)(void));
