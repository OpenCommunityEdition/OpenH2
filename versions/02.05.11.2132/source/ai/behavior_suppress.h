#ifndef __BEHAVIOR_SUPPRESS_H__
#define __BEHAVIOR_SUPPRESS_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_SUPPRESS.CPP */

short behavior_suppress_get_desire(long actor_index);
bool behavior_suppress_activate(long actor_index, behavior_state *data);
short behavior_suppress_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_suppress_perform(long actor_index, behavior_state *data);
void behavior_suppress_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_SUPPRESS_H__
