#ifndef __BEHAVIOR_FLEE_H__
#define __BEHAVIOR_FLEE_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_FLEE.CPP */

short behavior_flee_get_desire(long actor_index);
bool behavior_flee_activate(long actor_index, behavior_state *state);
void behavior_flee_deactivate(long actor_index, behavior_state *data);
bool behavior_flee_blind_panic(short panic_type);
bool behavior_flee_perform(long actor_index, behavior_state *state);
void behavior_flee_update(long actor_index, behavior_state *state);
void behavior_flee_control(long actor_index, behavior_state *state);
short behavior_flee_next(long actor_index, behavior_state *data, behavior_state *next_data);

#endif // __BEHAVIOR_FLEE_H__
