/* Vietnam's school science and maths, grades 9 to 12: the grades, (for science) the three sciences, the pages.
   The text is data (vnsch_data.h); the pages are read on the sciences' reading screen (sci.c). */
#include "vnsch.h"
#include "os.h"
#include "sci.h"
#include <stdint.h>

typedef struct { char const *name, *text; } vn_page_t;              /* sentences divided by \037 */
typedef struct { char const *name; vn_page_t const *pages; uint8_t n; } vn_group_t;
typedef struct { char const *name; vn_group_t const *groups; uint8_t n; } vn_grade_t;
#include "vnsch_data.h"

static vn_grade_t const *grades;            /* what the list on show is of */
static vn_grade_t const *grade;
static vn_group_t const *group;
static char const *old_row;
static int ngrades;

static char const *grade_name(int i, bool list) { (void)list; return i < ngrades ? grades[i].name : old_row; }
static char const *group_name(int i, bool list) { (void)list; return grade->groups[i].name; }
static char const *page_name(int i, bool list) { (void)list; return group->pages[i].name; }

/* a group's pages; true: HOME */
static bool pages(char const *title)
{
    int at = 0, top = 0;
    while(1) {
        int p = menu_list(title, page_name, group->n, &at, &top);
        if(p < 0) return p == -2;
        if(sci_note_page(group->pages[at].name, group->pages[at].text)) return true;
    }
}

int vn_open(bool maths, bool old)
{
    static int at[2], top[2];
    ngrades = maths ? (int)(sizeof vn_math / sizeof *vn_math) : (int)(sizeof vn_sci / sizeof *vn_sci);
    old_row = maths ? VN_OLD_MATH : VN_OLD_SCI;
    while(1) {
        grades = maths ? vn_math : vn_sci;
        int p = menu_list(maths ? VN_MATH : VN_SCI, grade_name, ngrades + old, &at[maths], &top[maths]);
        if(p < 0) return p == -2 ? VN_HOME : VN_BACK;
        if(at[maths] >= ngrades) return VN_OLD;
        grade = &grades[at[maths]];
        if(grade->n == 1) {                 /* maths: no choice of subject */
            group = grade->groups;
            if(pages(grade->name)) return VN_HOME;
            continue;
        }
        int g = 0, gt = 0;
        while(1) {
            int s = menu_list(grade->name, group_name, grade->n, &g, &gt);
            if(s == -2) return VN_HOME;
            if(s < 0) break;
            group = &grade->groups[g];
            if(pages(group->name)) return VN_HOME;
        }
    }
}
