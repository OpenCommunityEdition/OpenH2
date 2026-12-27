#ifndef __BEHAVIOR_AVOID_H__
#define __BEHAVIOR_AVOID_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_AVOID.CPP */

short behavior_avoid_get_desire(long actor_index);
short behavior_avoid_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_avoid_perform(long actor_index, behavior_state *data);
void behavior_avoid_update(long actor_index, behavior_state *data);
void behavior_avoid_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_AVOID_H__
