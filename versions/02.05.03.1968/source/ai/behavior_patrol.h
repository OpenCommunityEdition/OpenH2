#ifndef __BEHAVIOR_PATROL_H__
#define __BEHAVIOR_PATROL_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_PATROL.CPP */

short behavior_patrol_get_desire(long actor_index);
bool behavior_patrol_activate(long actor_index, behavior_state *data);
bool behavior_patrol_perform(long actor_index, behavior_state *state);
void behavior_patrol_control(long actor_index, behavior_state *state);
short behavior_patrol_next(long actor_index, behavior_state *data, behavior_state *new_data);

#endif // __BEHAVIOR_PATROL_H__
