#ifndef __BEHAVIOR_UNCOVER_H__
#define __BEHAVIOR_UNCOVER_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_UNCOVER.CPP */

short behavior_uncover_get_desire(long actor_index);
bool behavior_uncover_activate(long actor_index, behavior_state *state);
void behavior_uncover_deactivate(long actor_index, behavior_state *data);
bool action_uncover_perform(long actor_index, behavior_state *state);
void action_uncover_update(long actor_index, behavior_state *state);
void action_uncover_control(long actor_index, behavior_state *state);
short behavior_uncover_next(long actor_index, behavior_state *data, behavior_state *next_data);

#endif // __BEHAVIOR_UNCOVER_H__
