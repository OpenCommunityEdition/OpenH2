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

struct weapon_definition;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool actor_firing_blindly(long actor_index);
long actor_aim_projectile(long actor_index, real_point3d const *origin, real_vector3d *vector, real *error_reference);
long actor_aim_grenade(long actor_index, real_point3d const *origin, real_vector3d *vector);
bool actor_combat_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_reference);
weapon_definition *actor_get_weapon_definition(long actor_index);
bool actor_combat_currently_firing_burst(long actor_index);
void actor_combat_update(long actor_index);
bool actor_combat_find_grenade_target(long actor_index, real_point3d const *grenade_target, long grenade_target_prop_index, long *grenade_ignore_object_index);
bool actor_combat_plan_grenade_trajectory(long actor_index, short trajectory_type, real_point3d const *grenade_target, long grenade_target_prop_index, long grenade_ignore_object_index);
void actor_combat_fire_wildly(long actor_index, long fire_ticks);
void actor_combat_disable_bursts(long actor_index, long disable_timer);

#endif // __ACTOR_COMBAT_H__
