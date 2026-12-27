#ifndef __BEHAVIOR_GUARD_H__
#define __BEHAVIOR_GUARD_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_GUARD.CPP */

short behavior_guard_get_desire(long actor_index);
short behavior_guard_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_guard_perform(long actor_index, behavior_state *data);
void behavior_guard_update(long actor_index, behavior_state *data);
void behavior_guard_control(long actor_index, behavior_state *data);
bool behavior_guard_activate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_GUARD_H__
