#ifndef __BEHAVIOR_WANDER_H__
#define __BEHAVIOR_WANDER_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_WANDER.CPP */

short behavior_wander_get_desire(long actor_index);
bool behavior_wander_activate(long actor_index, behavior_state *data);
bool behavior_wander_perform(long actor_index, behavior_state *data);
void behavior_wander_control(long actor_index, behavior_state *data);
short behavior_wander_next(long actor_index, behavior_state *data, behavior_state *new_data);

#endif // __BEHAVIOR_WANDER_H__
