#ifndef __BEHAVIOR_STUNNED_H__
#define __BEHAVIOR_STUNNED_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_STUNNED.CPP */

short behavior_stunned_get_desire(long actor_index);
bool behavior_stunned_activate(long actor_index, behavior_state *data);
bool behavior_stunned_perform(long actor_index, behavior_state *data);
void behavior_stunned_update(long actor_index, behavior_state *data);
void behavior_stunned_control(long actor_index, behavior_state *data);
short behavior_stunned_next(long actor_index, behavior_state *data, behavior_state *new_data);

#endif // __BEHAVIOR_STUNNED_H__
