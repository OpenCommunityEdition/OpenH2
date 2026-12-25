#ifndef __ACTOR_COMBAT_H__
#define __ACTOR_COMBAT_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	_actor_fire_target_none = 0,
	_actor_fire_target_prop,
	_actor_fire_target_manual_point,
	NUMBER_OF_ACTOR_FIRE_TARGET_TYPES
};

enum
{
	_firing_decision_disabled = 0,
	_firing_decision_animation_busy,
	_firing_decision_wrong_target,
	_firing_decision_no_target,
	_firing_decision_outside_active_region,
	_firing_decision_not_visible,
	_firing_decision_outside_range,
	_firing_decision_blocked,
	_firing_decision_first_burst_align,
	_firing_decision_first_burst_delay,
	_firing_decision_burst_pause_align,
	_firing_decision_burst_pause,
	_firing_decision_firing_wildly,
	_firing_decision_bursting,
	_firing_decision_in_midair,
	_firing_decision_not_crouching,
	_firing_decision_not_standing,
	_firing_decision_not_stationary,
	_firing_decision_underwater,
	_firing_decision_minimum_range,
	NUMBER_OF_FIRING_DECISIONS
};

/* ---------- forward declarations */

struct ai_point3d;
struct weapon_definition;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool actor_firing_blindly(long actor_index);
bool actor_aim_projectile(long actor_index, real_point3d const *origin, real_vector3d *vector, real *desired_velocity, real *error_reference, long *aim_unit_index_ref);
long actor_aim_grenade(long actor_index, real_point3d const *origin, real_vector3d *initial_velocity);
bool actor_combat_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_reference);
bool actor_weapon_aim(long actor_index, long weapon_index, short barrel_index, real_point3d const *origin, real_point3d const *target_point, bool lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, real *result_velocity, bool *result_linear);
weapon_definition *actor_get_weapon_definition(long actor_index);
bool actor_target_choose_target_marker(long actor_index, long object_index);
void actor_get_gun_position(long actor_index, bool primary_trigger, real_point3d *gun_position);
bool actor_combat_currently_firing_burst(long actor_index);
void actor_combat_update(long actor_index);
void actor_handle_projectile_impact(long projectile_index, long hit_object_index);
void actor_suppress_shooting(long actor_index, short ticks);
bool actor_firing_blocked(long actor_index);
bool actor_combat_find_grenade_target(long actor_index, real_point3d const *grenade_target, long grenade_target_prop_index, long *grenade_ignore_object_index);
bool actor_combat_plan_grenade_trajectory(long actor_index, short trajectory_type, ai_point3d const *grenade_target, long grenade_target_prop_index, long grenade_ignore_object_index, bool aim_at_prop);

#endif // __ACTOR_COMBAT_H__
