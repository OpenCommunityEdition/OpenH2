#ifndef __ACTIONS_H__
#define __ACTIONS_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;
union real_argb_color;
union real_vector2d;

/* ---------- prototypes/ACTIONS.CPP */

void actor_behavior_update(long actor_index);
void actor_behavior_control(long actor_index);
bool actor_action_handle_panic_from_surprise(long actor_index);
bool actor_action_handle_panic_from_damage(long actor_index);
bool actor_action_handle_panic_from_burning_to_death(long actor_index);
bool actor_action_handle_panic_from_attached_projectiles(long actor_index);
bool actor_action_handle_panic_from_attached_melee_attackers(long actor_index);
bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference);
bool actor_action_try_to_throw_grenade(long actor_index, bool known_trajectory);
bool actor_action_try_to_evade(long actor_index);
bool actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height);
bool actor_action_try_to_enter_vehicle(long actor_index, long vehicle_index, char const *seat_substring_name, short seat_desire_type, short precomputed_seat_count, short *precomputed_seat_indices, behavior_state *new_state_data);
bool actors_searching_same_position(long actor_index, long friend_actor_index);
real_argb_color const *actor_action_debug_color(long actor_index);

#endif // __ACTIONS_H__
