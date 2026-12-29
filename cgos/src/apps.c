/* The app table and the stubs for apps that are not built yet. */
#include "apps.h"
#include "parts.h"

bool os_extras = true;
char const cg_app_name[] = "CG100+";

char const *const app_names[APP_COUNT] = {
    "Calculate", "Equation", "Distribution", "Statistics", "Graph&Table",
    "Num Ineq", "Recursion", "Conic Graphs", "3D Graph", "Dyna Graph",
    "Spreadsheet", "Database", "Python", "Base-N", "Financial", "Geometry",
    "Prob Sim", "Memory", "System", "Exam Mode", "E-CON5",
};

/* An app that is not built yet has no run function (V101FIX: CG100+ never leaves itself for Casio's own): these two
   may be missing from the build; adding a file that defines one is all it takes.
   V200KINFIX: opening it says so in a pop-up over HOME (Kin1009's idea; it was a white page of its own) */
os_next_t exam_run(void) __attribute__((weak));
os_next_t econ_run(void) __attribute__((weak));

bool app_coming(int app, void (*behind)(void))
{
    if(apps[app].run) return false;
    popup_message(app_names[app], "Coming in a future update.", behind);
    return true;
}

/* These are in parts (docs/ARCHITECTURE.md): the first two in one, Prob Sim in its own */
os_next_t fin_run(void) { return PART_READY(apps, NULL) ? fin_main() : GO_HOME; }
os_next_t geom_run(void) { return PART_READY(apps, NULL) ? geom_main() : GO_HOME; }
os_next_t probsim_run(void) { return PART_READY(probsim, NULL) ? probsim_main() : GO_HOME; }

app_t const apps[APP_COUNT] = {
    {"calc", calc_run}, {"equation", eq_run}, {"dist", dist_run}, {"stat", stat_run}, {"gt", gt_run},
    {"numineq", numineq_run}, {"recur", recur_run}, {"conic", conic_run}, {"g3d", g3d_run}, {"dyna", dyna_run},
    {"sheet", sheet_run}, {"db", db_run}, {"python", python_run}, {"basen", basen_run}, {"fin", fin_run},
    {"geom", geom_run}, {"probsim", probsim_run}, {"memory", memory_run}, {"sys", sys_run},
    {"exam", exam_run}, {"econ", econ_run},
};
