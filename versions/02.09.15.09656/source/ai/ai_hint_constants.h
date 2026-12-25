#ifndef __AI_HINT_CONSTANTS_H__
#define __AI_HINT_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_hint_type_intersection = 0,
	_hint_type_jump,
	_hint_type_climb,
	_hint_type_vault,
	_hint_type_mount,
	_hint_type_hoist,
	_hint_type_wall_jump,
	_hint_type_breakable_floor,
	k_hint_type_count
};

enum
{
	_jump_height_down_bit = 0,
	_jump_height_step_bit,
	_jump_height_crouch_bit,
	_jump_height_stand_bit,
	_jump_height_storey_bit,
	_jump_height_tower_bit,
	k_jump_height_count
};

enum
{
	_vault_height_step_bit = 0,
	_vault_height_crouch_bit,
	k_vault_height_count
};

enum
{
	_climb_hint_mode_in = 0,
	_climb_hint_mode_default,
	_climb_hint_mode_out,
	_climb_hint_mode_perch,
	k_climb_hint_mode_count
};

enum
{
	_climb_hint_hoist_step_bit = 0,
	_climb_hint_hoist_crouch_bit,
	_climb_hint_hoist_stand_bit,
	k_climb_hint_hoist_count
};

enum
{
	_jump_control_magic_lift_bit = 0,
	k_jump_control_flags_count
};

#endif // __AI_HINT_CONSTANTS_H__
