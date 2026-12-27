#ifndef __BEHAVIOR_INVESTIGATE_H__
#define __BEHAVIOR_INVESTIGATE_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_INVESTIGATE.CPP */

short behavior_investigate_get_desire(long actor_index);
bool behavior_investigate_activate(long actor_index, behavior_state *data);
short behavior_investigate_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool action_investigate_perform(long actor_index, behavior_state *data);
void action_investigate_update(long actor_index, behavior_state *state);
void action_investigate_control(long actor_index, behavior_state *state);

#endif // __BEHAVIOR_INVESTIGATE_H__
