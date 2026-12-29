/* CG100+: Discrete (dm.h), a part of its own (CGDISC.CGP): its topics, on Computer Science's screens (cs.h). The only way in is
   through here: cs.c has the topics while one of these two calls runs, and keeps nothing of them. */
#include "dm.h"
#include "coldstr.h"

static cs_topic_t const *const topics[] = { &dm_nets, &dm_flows, &dm_paths, &dm_lp, &dm_games, &dm_graphs, &dm_more };      /* (compsci.c has them in this order too) */
cs_subject_t const dm_subject = { "Discrete", topics, (int)(sizeof topics / sizeof *topics) };

bool dm_run(void) { LATE(disc); return cs_run_for(&dm_subject); }
bool dm_open_tool(int i) { LATE(disc); return cs_open_for(&dm_subject, i); }
