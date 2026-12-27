#ifndef __ACTOR_STRUCTURES_H__
#define __ACTOR_STRUCTURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_actor_mode
{
	_actor_mode_braindead = 0,
	_actor_mode_asleep,
	_actor_mode_awake,
	_actor_mode_alert,
	_actor_mode_combat,
	_actor_mode_retreat,
	NUMBER_OF_ACTOR_MODES
};

enum e_actor_fire_state
{
	_actor_fire_state_none = 0,
	_actor_fire_state_holding,
	_actor_fire_state_bursting,
	_actor_fire_state_pausing,
	_actor_fire_state_wild,
	NUMBER_OF_ACTOR_FIRE_STATES
};

enum e_direction_specification_type
{
	_direction_specification_movement = 0,
	_direction_specification_prop,
	_direction_specification_target,
	_direction_specification_point,
	_direction_specification_vector,
	_direction_specification_danger,
	_direction_specification_object,
	NUMBER_OF_DIRECTION_SPECIFICATION_TYPES
};

enum e_destination_type
{
	_destination_none = 0,
	_destination_halt,
	_destination_raw_location,
	_destination_raw_airborne_location,
	_destination_firing_position,
	_destination_airborne_firing_position,
	_destination_perch,
	_destination_prop,
	NUMBER_OF_DESTINATION_TYPES
};

enum e_path_status
{
	_path_status_undefined = 0,
	_path_status_executing,
	_path_status_finished,
	_path_status_failed,
	_path_status_pending,
	k_path_status_count
};

enum e_pathfinding_mode
{
	_pathfinding_mode_sectors = 0,
	_pathfinding_mode_flying,
	_pathfinding_mode_perch_jump,
	k_pathfinding_mode_count
};

enum e_actor_facing
{
	_actor_facing_forward = 0,
	_actor_facing_backward,
	_actor_facing_left,
	_actor_facing_right,
	NUMBER_OF_ACTOR_FACINGS
};

enum e_actor_evade_direction
{
	_actor_evade_left = 0,
	_actor_evade_right,
	_actor_evade_forward,
	_actor_evade_back,
	_actor_evade_random_side,
	NUMBER_OF_ACTOR_EVADE_DIRECTIONS
};

/* ---------- types */

struct direction_specification
{
	short type;
	union
	{
		long prop_index;
		long object_index;
		real_point3d point;
		real_vector3d vector;
	};
};

struct actor_destination_orders
{
	short destination_type;
	bool keep_moving;
	real scripted_goal_throttle;
	real scripted_speed;
	union
	{
		struct
		{
			ai_point3d point;
			long sector_index;
		} raw;
		struct
		{
			firing_position_ref firing_position_index;
			bool hit_waypoint;
		} firing_position;
		struct
		{
			long prop_index;
		} prop;
	};
	real destination_tolerance;
	real path_destination_tolerance;
	bool desired_facing_go_by;
	bool desired_facing_valid;
	real_vector3d desired_facing;
	long ignore_target_object_index;
	bool arrive_at_cover;
};

#endif // __ACTOR_STRUCTURES_H__
