#ifndef __BEHAVIOR_CROSSFIRE_H__
#define __BEHAVIOR_CROSSFIRE_H__
#pragma once

/* ---------- forward declarations */

struct ai_information_data;
struct behavior_state;
struct joint_state_datum;

/* ---------- prototypes/BEHAVIOR_CROSSFIRE.CPP */

short behavior_crossfire_get_desire(long actor_index);
short behavior_crossfire_next(long actor_index, behavior_state *data, behavior_state *new_data);
long behavior_crossfire_activate(long actor_index, behavior_state *data);
void behavior_crossfire_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata);
bool behavior_crossfire_perform(long actor_index, behavior_state *data, joint_state_datum *jdata);
void behavior_crossfire_update(long actor_index, behavior_state *data, joint_state_datum *jdata);
void behavior_crossfire_control(long actor_index, behavior_state *data, joint_state_datum *jdata);
short behavior_crossfire_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info);

#endif // __BEHAVIOR_CROSSFIRE_H__
