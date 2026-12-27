#ifndef __ACTOR_TYPE_GRUNT_H__
#define __ACTOR_TYPE_GRUNT_H__
#pragma once

/* ---------- forward declarations */

struct ai_information_data;
struct behavior_state;
struct joint_state_datum;

/* ---------- prototypes/ACTOR_TYPE_GRUNT.CPP */

short behavior_scared_by_leader_get_desire(long actor_index);
short behavior_scared_by_leader_next(long actor_index, behavior_state *data, behavior_state *new_data);
long behavior_scared_by_leader_activate(long actor_index, behavior_state *data);
void behavior_scared_by_leader_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata);
bool behavior_scared_by_leader_perform(long actor_index, behavior_state *data, joint_state_datum *jdata);
void behavior_scared_by_leader_update(long actor_index, behavior_state *data, joint_state_datum *jdata);
void behavior_scared_by_leader_control(long actor_index, behavior_state *data, joint_state_datum *jdata);
short behavior_scared_by_leader_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *information);

#endif // __ACTOR_TYPE_GRUNT_H__
