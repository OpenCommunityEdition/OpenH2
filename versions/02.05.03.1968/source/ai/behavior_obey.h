#ifndef __BEHAVIOR_OBEY_H__
#define __BEHAVIOR_OBEY_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_OBEY.CPP */

short behavior_obey_get_desire(long actor_index);
bool behavior_obey_activate(long actor_index, behavior_state *data);
void behavior_obey_deactivate(long actor_index, behavior_state *data);
short behavior_obey_next(long actor_index, behavior_state *data, behavior_state *next_data);
short behavior_obey_decide(long actor_index, short layer, behavior_state *new_state_data);

#endif // __BEHAVIOR_OBEY_H__
