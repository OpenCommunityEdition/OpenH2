#ifndef __HAVOK_CONSTANTS_H__
#define __HAVOK_CONSTANTS_H__
#pragma once

/* ---------- constants */

enum e_havok_group
{
	_havok_group_environment = 1,
	_havok_group_only_collide_with_environment,
	_havok_group_crates,
	_havok_group_small_crates,
	_havok_group_super_collidable_crates,
	_havok_group_machines,
	_havok_group_machines_without_environment,
	_havok_group_keyframed_machines,
	_havok_group_bipeds,
	_havok_group_dead_bipeds,
	_havok_group_ragdoll_bipeds,
	_havok_group_vehicles,
	_havok_group_vehicle_friction_points,
	_havok_group_vehicles_without_environment,
	_havok_group_creatures
};

#endif // __HAVOK_CONSTANTS_H__
