/* The app table: one entry per HOME cell, in HOME order. An app that is not
   built yet has no run function (NULL here: apps.c, app_coming); building it
   means adding a file that defines it, nothing else. */
#pragma once
#include "os.h"

typedef struct {
    char const *sim;              /* SIM_APP name in the simulator */
    os_next_t (*run)(void);
} app_t;
extern app_t const apps[APP_COUNT];

os_next_t numineq_run(void);
os_next_t recur_run(void);
os_next_t conic_run(void);
os_next_t g3d_run(void);
void g3_preset(int t);          /* its next opening starts at a new row's template (0 Line - 4 Cone) */
os_next_t dyna_run(void);
os_next_t sheet_run(void);
os_next_t db_run(void);
os_next_t python_run(void);
os_next_t basen_run(void);
os_next_t fin_run(void);
os_next_t geom_run(void);
os_next_t fin_main(void), geom_main(void);      /* ... themselves, in CGAPPS.CGP; the two above say so when it isn't installed */
/* (geom_file_load with n 0: 2 if one of that name is there) */
/* V101GEOM3: Geometry's files for the Memory app (geom_file.h): how many (the drawing itself last, "@IMAGE"),
   each as one of Casio's .g4m files (malloc'd), and one of those into Main Memory (1 done, 0 not Geometry's,
   -1 no memory) */
int geom_files(void);
char const *geom_file_name(int i);
int geom_file_size(int i);
void geom_file_delete(int i);
uint8_t *geom_file_g4m(int i, uint32_t *n);
int geom_file_load(uint8_t const *f, int n);
os_next_t probsim_run(void);
os_next_t probsim_main(void);                   /* ... itself, in CGPROB.CGP */
bool app_missing(int app) __attribute__((weak));      /* home.c (eActivity has no HOME): + on and its part file is not in storage */
os_next_t memory_run(void);
os_next_t exam_run(void);
os_next_t econ_run(void);
