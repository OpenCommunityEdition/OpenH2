#ifndef __BEHAVIOR_SURPRISE_H__
#define __BEHAVIOR_SURPRISE_H__
#pragma once

/* ---------- forward declarations */

struct ai_information_data;
struct behavior_state;
struct joint_state_datum;

/* ---------- prototypes/BEHAVIOR_SURPRISE.CPP */

short behavior_surprise_get_desire(long actor_index);
long behavior_surprise_activate(long actor_index, behavior_state *data);
void behavior_surprise_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata);
short behavior_surprise_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_surprise_perform(long actor_index, behavior_state *data, joint_state_datum *jdata);
void behavior_surprise_update(long actor_index, behavior_state *state, joint_state_datum *jdata);
void behavior_surprise_control(long actor_index, behavior_state *data, joint_state_datum *jdata);
short behavior_surprise_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info);

#endif // __BEHAVIOR_SURPRISE_H__
