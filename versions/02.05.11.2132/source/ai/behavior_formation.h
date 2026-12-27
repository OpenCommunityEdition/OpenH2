#ifndef __BEHAVIOR_FORMATION_H__
#define __BEHAVIOR_FORMATION_H__
#pragma once

/* ---------- forward declarations */

struct ai_information_data;
struct behavior_state;
struct joint_state_datum;
union real_vector2d;

/* ---------- prototypes/BEHAVIOR_FORMATION.CPP */

short behavior_formation_get_desire(long actor_index);
short behavior_formation_next(long actor_index, behavior_state *data, behavior_state *new_data);
long behavior_formation_activate(long actor_index, behavior_state *data);
bool behavior_formation_perform(long actor_index, behavior_state *data, joint_state_datum *jdata);
bool formation_can_fire_on_target(long actor_index, short position_index, short formation_type, real_vector2d *facing, real_vector2d *left);
void behavior_formation_control(long actor_index, behavior_state *data, joint_state_datum *jdata);
short behavior_formation_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info);

#endif // __BEHAVIOR_FORMATION_H__
