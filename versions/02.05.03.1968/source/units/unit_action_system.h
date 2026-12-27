#ifndef __UNIT_ACTION_SYSTEM_H__
#define __UNIT_ACTION_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

/* unit_action_request.type */
enum
{
	_unit_action_none = NONE,
	_unit_action_grenade = 0,
	_unit_action_vehicle_enter,
	_unit_action_vehicle_exit,
	_unit_action_vehicle_exit_immediate,
	_unit_action_unused4,
	_unit_action_unused5,
	_unit_action_weapon_primary_recoil,
	_unit_action_weapon_secondary_recoil,
	_unit_action_weapon_primary_chamber,
	_unit_action_weapon_secondary_chamber,
	_unit_action_weapon_primary_reload,
	_unit_action_weapon_secondary_reload,
	_unit_action_weapon_primary_charged,
	_unit_action_weapon_secondary_charged,
	_unit_action_weapon_ready,
	_unit_action_weapon_switch,
	_unit_action_weapon_drop,
	_unit_action_open,
	_unit_action_close,
	_unit_action_ai_impulse,
	_unit_action_melee,
	_unit_action_vehicle_board,
	_unit_action_vehicle_ejection,
	NUMBER_OF_UNIT_ACTIONS
};

/* s_unit_action_state.throw_state */
enum
{
	_throw_idle = 0,
	_throw_wind_up,
	_throw_in_hand,
	_throw_ending,
	NUMBER_OF_THROW_STATES
};

/* ---------- types */

struct unit_action_request
{
	short type;
	union
	{
		struct
		{
			long vehicle_index;
			short seat_index;
		} vehicle_enter;
		struct
		{
			short weapon_index;
		} weapon_ready;
		struct
		{
			long animation_name;
			bool valid_alignment;
			real_vector2d alignment;
		} ai_impulse;
		struct
		{
			long animation_name;
		} melee;
		struct
		{
			bool kill;
		} vehicle_ejection;
	};
};

/* One of these for each kind of action. */
struct unit_action_definition
{
	bool (*submit)(long unit_index, unit_action_request &request);
	bool (*update)(long unit_index);
	void (*finished)(long unit_index);
	void (*interrupt)(long unit_index);
};

/* What the actions of a unit keep in it. */
struct s_unit_action_state
{
	unsigned long executing_actions[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_UNIT_ACTIONS)];
	char throw_state;
	byte throw_ticks;
	short throw_full_power_ticks;
	long throw_object_index;
	bool ejection_kill;
};

/* ---------- prototypes */

bool unit_action_exit_seat(long unit_index);
bool grenade_update(long unit_index);
void grenade_interrupt(long unit_index);
bool unit_action_weapon_switch_update(long unit_index);
bool unit_action_ai_impulse(long unit_index, long animation_name, real_vector2d *alignment_vector);
bool unit_action_test_impulse(long unit_index, long animation_name);
void unit_action_update(long unit_index);
void unit_action_finished(long unit_index, short action_type);
void unit_action_interrupted(long unit_index, short action_type);
bool unit_action_executing(long unit_index, short action_type);
bool unit_action_submit(long unit_index, short action_type);
bool unit_action_submit_impulse(long unit_index, long animation_name, real_vector2d *alignment_vector);
bool unit_action_submit(long unit_index, unit_action_request &request);

/* ---------- globals */

extern unit_action_definition *global_unit_action_list[NUMBER_OF_UNIT_ACTIONS];

#endif // __UNIT_ACTION_SYSTEM_H__
