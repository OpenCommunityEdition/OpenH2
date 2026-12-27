#ifndef __BEHAVIOR_NULL_H__
#define __BEHAVIOR_NULL_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_NULL.CPP */

short behavior_null_get_desire(long actor_index);
short behavior_null_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_null_perform(long actor_index, behavior_state *data);
void behavior_null_update(long actor_index, behavior_state *data);
void behavior_null_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_NULL_H__
