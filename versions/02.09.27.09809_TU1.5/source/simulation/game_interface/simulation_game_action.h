#ifndef __SIMULATION_GAME_ACTION_H__
#define __SIMULATION_GAME_ACTION_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_object_constants.h"

/* ---------- constants */

enum e_simulation_query_control_type
{
	_simulation_query_control_motion = 0,
	_simulation_query_control_weapon,
	k_simulation_query_control_count
};

/* ---------- forward declarations */

enum e_damage_section_response_type;
enum e_vehicle_trick_type;
struct collision_result;
struct object_placement_data;
struct s_damage_aftermath_result_data;
union real_point3d;
union real_vector3d;
struct s_unit_player_melee_damage_target;
struct s_damage_data;
struct s_game_engine_event_data;

/* ---------- prototypes */

void simulation_action_object_update(long object_index, unsigned long flags);
void simulation_action_object_force_update(long object_index, unsigned long flags);
void simulation_action_object_create(long object_index);
void simulation_action_object_delete(long object_index);
bool simulation_query_object_is_predicted(long object_index);
void simulation_action_projectile_impact(bool detonation_timer_started, long projectile_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, collision_result const *collision);
void simulation_action_projectile_attached(long projectile_index, long parent_object_index, short parent_node_index, real_point3d const *position, location const *location);
void simulation_action_projectile_detonate(long projectile_index, unsigned long effect_flags, c_global_material_type const *hit_material_type, real_vector3d const *hit_normal);
void simulation_action_pickup_ammo(long unit_index, long item_definition_index, long weapon_definition_index, long ammo_count);
void simulation_action_weapon_state_update(long weapon_index);
void simulation_request_pickup_ammo(long unit_index, long weapon_index, long item_index);
void simulation_action_weapon_fire(long weapon_index, long barrel_index, long impact_object_index, long predicted_impact_node_index, real_point3d *predicted_impact_position);
bool simulation_query_object_placement(object_placement_data const *placement_data);
void simulation_action_damage_section_response(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type);
void simulation_action_damage_aftermath(long object_index, s_damage_aftermath_result_data const *result_data);
bool simulation_get_object_interpolated_position(long object_index, real_point3d *position_out);
bool simulation_get_object_interpolated_orientation(long object_index, real_vector3d *forward_out, real_vector3d *up_out);
void simulation_update_object_interpolation(long object_index);
void simulation_action_actor_died(long unit_index);
void simulation_action_pickup_equipment(long unit_index, long equipment_index);
void simulation_action_pickup_weapon(long unit_index, long weapon_definition_index);
void simulation_request_pickup_equipment(long unit_index, long equipment_index);
void simulation_request_vehicle_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type);
bool simulation_request_player_attach(long unit_index, long player_index);
void simulation_request_player_detach(long unit_index);
bool simulation_request_actor_create(long unit_index, long simulation_actor_index);
void simulation_request_actor_delete(long unit_index);
bool simulation_query_local_predictive_control(long object_index, long query_type);
void simulation_action_unit_grenade_initiate(long unit_index);
void simulation_action_unit_melee_initiate(long unit_index, long target_object_index, long player_melee_type);
void simulation_request_unit_grenade_release(long unit_index, short grenade_type, real_point3d const *aiming_origin, real_vector3d const *aiming_vector);
void simulation_action_unit_exit_vehicle(long unit_index);
void simulation_action_unit_board_vehicle(long unit_index);
void simulation_request_unit_melee_damage(long unit_index, long damage_definition_index, s_unit_player_melee_damage_target const *damage_target);
void simulation_action_game_engine_player_update(short player_absolute_index, unsigned long flags);
void simulation_action_pickup_powerup(long unit_index, long equipment_index);
void simulation_request_pickup_weapon(long unit_index, long weapon_index, short add_weapon_mode);
void simulation_request_put_away_weapon(long unit_index, short weapon_set_index);
void simulation_request_drop_weapon(long unit_index, short weapon_set_index);
void simulation_request_flip_vehicle(long unit_index, long vehicle_index);
void simulation_request_touch_device(long unit_index, long device_index);
void simulation_request_unit_enter_vehicle(long unit_index, long vehicle_index, short seat_index);
void simulation_action_unit_reload(long unit_index);
void simulation_request_pickup_powerup(long unit_index, long equipment_index);
void simulation_request_unit_exit_vehicle(long unit_index);
void simulation_request_player_boot(long booted_player_index, long booting_player_index);
void simulation_action_actor_create(long unit_index);
void simulation_action_game_engine_globals_create();
void simulation_action_game_engine_globals_delete();
void simulation_action_game_statborg_create();
void simulation_action_game_statborg_delete();
void simulation_action_game_engine_player_create(short player_absolute_index);
void simulation_action_game_engine_player_delete(short player_absolute_index);
void simulation_action_game_engine_globals_update(unsigned long flags);
void simulation_action_weapon_effect(long weapon_index, real_point3d const *position, long effect_type);
void simulation_action_multiplayer_event(s_game_engine_event_data *in_event_data);
void simulation_action_teleporter_blocked(long unit_index);
void simulation_action_game_statborg_update(unsigned long flags);
void simulation_action_breakable_surface_damage(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index);
void simulation_action_breakable_surface_update(long instanced_geometry_instance_index, long breakable_surface_index);
void simulation_action_breakable_surface_group_create(long group_index);
void simulation_disable_object_interpolation(long object_index);
void simulation_action_apply_predicted_object(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity);
void simulation_set_object_position_for_interpolation(long object_index, real_point3d const *position);
void simulation_set_object_orientation_for_interpolation(long object_index, real_vector3d const *forward, real_vector3d const *up);
void simulation_action_object_detach_from_entity_and_delete(long object_index);

#endif // __SIMULATION_GAME_ACTION_H__
