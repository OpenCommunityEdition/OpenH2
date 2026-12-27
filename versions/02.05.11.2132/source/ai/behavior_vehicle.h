#ifndef __BEHAVIOR_VEHICLE_H__
#define __BEHAVIOR_VEHICLE_H__
#pragma once

/* ---------- forward declarations */

struct ai_information_data;
struct behavior_state;
struct joint_state_datum;
struct vehicle_state_data;

/* ---------- prototypes/BEHAVIOR_VEHICLE.CPP */

short vehicle_entry_get_impulse(long actor_index, behavior_state *state);
short vehicle_switch_seats_get_impulse(long actor_index, behavior_state *state);
void behavior_vehicle_setup_specific(long vehicle_index, short seat_index, vehicle_state_data *data);
short behavior_vehicle_get_desire(long actor_index);
short behavior_vehicle_next(long actor_index, behavior_state *state, behavior_state *new_data);
bool behavior_vehicle_perform(long actor_index, behavior_state *state, joint_state_datum *jdata);
void behavior_vehicle_update(long actor_index, behavior_state *state, joint_state_datum *jdata);
void behavior_vehicle_control(long actor_index, behavior_state *state, joint_state_datum *jdata);
long behavior_vehicle_activate(long actor_index, behavior_state *state);
void behavior_vehicle_deactivate(long actor_index, behavior_state *state, joint_state_datum *jdata);
short behavior_vehicle_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info);
long pickup_select_actor(long actor_index, long exclude_actor_index);
short behavior_vehicle_pickup_get_desire(long actor_index);
short behavior_vehicle_pickup_next(long actor_index, behavior_state *data, behavior_state *next_data);
bool behavior_vehicle_pickup_perform(long actor_index, behavior_state *data);
void behavior_vehicle_pickup_update(long actor_index, behavior_state *data);
void behavior_vehicle_pickup_control(long actor_index, behavior_state *data);
bool behavior_vehicle_pickup_activate(long actor_index, behavior_state *data);
short self_preserve_vehicle_exit_get_impulse(long actor_index, behavior_state *new_data);

#endif // __BEHAVIOR_VEHICLE_H__
