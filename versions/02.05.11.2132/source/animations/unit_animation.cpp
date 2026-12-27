/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\animations\\unit_animation.cpp"

#define UNIT_INTERPOLATION_FRAMES 6.0f

/* ---------- prototypes */

static void unit_animation_test_for_acceleration_screens(long unit_index);

/* ---------- code */

bool unit_animation_reset_aiming_screen(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation2_state_definition *state;

	unit->object.animation.get_stage_classes(NULL, &state, NULL);

	string_id state_name = state != NULL ? state->m_name : _string_id_invalid;
	long aiming_screen_index = unit_animation_get_aiming_screen_index(state_name);

	return unit->object.animation.find_parallel_impulse(&unit->unit.animation.aiming_screen, &unit->unit.animation.weapon, (string_id)aiming_screen_index);
}

bool unit_animation_reset_looking_screen(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->object.animation.find_parallel_impulse(&unit->unit.animation.looking_screen, &unit->unit.animation.weapon, _string_id_look);
}

void unit_animation_update_impulses_on_weapon_change(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation2_graph_navigator *navigator = &unit->object.animation;
	c_animation2_weapon_navigator *weapon_navigator = &unit->unit.animation.weapon;

	unit->unit.animation.action.update_on_weapon_navigator_change(navigator, weapon_navigator);
	unit->unit.animation.aiming_screen.update_on_weapon_navigator_change(navigator, weapon_navigator);
	unit->unit.animation.emotion.update_on_weapon_navigator_change(navigator, weapon_navigator);
	unit->unit.animation.soft_ping.update_on_weapon_navigator_change(navigator, weapon_navigator);
	unit->unit.animation.overlay_action.update_on_weapon_navigator_change(navigator, weapon_navigator);
	unit->object.animation.m_impulse.update_on_weapon_navigator_change(navigator, weapon_navigator);
}

void unit_animation_update_impulses_on_graph_change(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation2_graph_navigator *navigator = &unit->object.animation;
	c_animation2_weapon_navigator *weapon_navigator = &unit->unit.animation.weapon;

	weapon_navigator->sync_with_mode(navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.action, weapon_navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.aiming_screen, weapon_navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.looking_screen, weapon_navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.emotion, weapon_navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.soft_ping, weapon_navigator);
	navigator->update_impulse_navigator(&unit->unit.animation.overlay_action, weapon_navigator);
}

bool unit_animation_find_parallel_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator, string_id impulse_name)
{
	match_assert(THIS_FILE, 0x4a, impulse_navigator);

	unit_datum *unit = unit_get(unit_index);

	return unit->object.animation.find_parallel_impulse(impulse_navigator, &unit->unit.animation.weapon, impulse_name);
}

void unit_animation_set_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator, long impulse_index)
{
	match_assert(THIS_FILE, 0x55, impulse_navigator);

	unit_datum *unit = unit_get(unit_index);

	impulse_navigator->set_impulse(&unit->object.animation, &unit->unit.animation.weapon, impulse_index);
}

bool unit_animation_next_impulse(long unit_index, string_id impulse_name)
{
	unit_datum *unit = unit_get(unit_index);
	real interpolation_duration = 0.0f;
	bool result = unit->object.animation.next_impulse(&unit->unit.animation.weapon, impulse_name, &interpolation_duration);

	if (result)
	{
		object_start_interpolation(unit_index, (short)interpolation_duration);
	}

	return result;
}

bool unit_animation_default_impulse(long unit_index, string_id impulse_name)
{
	unit_datum *unit = unit_get(unit_index);

	unit->object.animation.jump_to_goal();

	return unit_animation_next_impulse(unit_index, impulse_name);
}

bool unit_animation_callback_impulse(long unit_index, c_animation2_impulse_navigator *impulse_navigator)
{
	match_assert(THIS_FILE, 0x7c, impulse_navigator);

	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	c_animation2_impulse_definition *impulse;
	animation const *animation;

	impulse_navigator->get_classes(&unit->object.animation, &impulse, &animation);

	if (impulse != NULL)
	{
		string_id impulse_name = impulse->m_name;
	}

	return result;
}

bool unit_animation_callback_transition(long unit_index, bool mode_changed, bool state_changed)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	c_animation2_graph_definition *graph;
	c_animation2_rig_definition *rig;
	c_animation2_mode_definition *mode;
	c_animation2_state_definition *state;
	c_animation2_transition_definition *transition;

	unit->object.animation.get_graph_classes(&graph, &rig);
	unit->object.animation.get_stage_classes(&mode, &state, &transition);

	if (mode_changed && mode != NULL)
	{
		unit_animation_reset_looking_screen(unit_index);
	}

	if (state_changed && state != NULL)
	{
		unit_animation_reset_aiming_screen(unit_index);
	}

	return result;
}

short unit_animation_compute_interpolation_frame_count(long old_state, long new_state)
{
	short result = 6;

	if ((new_state == _string_id_idle || new_state == _string_id_turn_left || new_state == _string_id_turn_right) &&
		(old_state == _string_id_idle || old_state == _string_id_turn_left || old_state == _string_id_turn_right))
	{
		result = 1;
	}

	if (new_state == _string_id_land_hard || new_state == _string_id_land_soft)
	{
		result = 2;
	}

	return result;
}

bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, bool use_default_weapon)
{
	bool result = true;

	if (new_seat != _string_id_invalid && new_seat != _string_id_empty_string)
	{
		result &= unit_animation_set_seat(unit_index, new_seat, use_default_weapon);
	}

	if (new_state != _string_id_invalid && new_state != _string_id_empty_string)
	{
		result &= unit_animation_set_state(unit_index, new_state);
	}

	return result;
}

bool unit_animation_set_seat(long unit_index, string_id new_seat, bool use_default_weapon)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (new_seat == unit->object.animation.get_mode_name())
	{
		result = true;
	}
	else if (new_seat != _string_id_empty_string && new_seat != _string_id_invalid)
	{
		long old_mode_index = unit->object.animation.get_mode_index();

		if (unit->object.animation.set_goal_mode(new_seat, true))
		{
			result = true;
			unit->object.animation.jump_to_goal();
		}

		if (result)
		{
			long current_mode_index = unit->object.animation.get_mode_index();
			real duration = 0.0f;

			if (old_mode_index != current_mode_index)
			{
				result = unit->unit.animation.weapon.sync_with_mode(&unit->object.animation);

				if (!result && use_default_weapon)
				{
					c_animation2_mode_definition *mode = unit->object.animation.get_graph()->get_mode(current_mode_index);

					result = unit->unit.animation.weapon.set_weapon(&unit->object.animation, mode->m_default_weapon_type_name);
				}
			}

			if (result && old_mode_index != current_mode_index)
			{
				result = unit->unit.animation.weapon.sync_with_mode(&unit->object.animation);

				if (!result && use_default_weapon)
				{
					c_animation2_mode_definition *mode = unit->object.animation.get_graph()->get_mode(current_mode_index);

					result = unit->unit.animation.weapon.set_weapon(&unit->object.animation, mode->m_default_weapon_type_name);
				}
			}

			unit->object.animation.next_impulse(&unit->unit.animation.weapon, _string_id_default, &duration);
			unit_animation_update_impulses_on_graph_change(unit_index);
			object_start_interpolation(unit_index, (short)MAX(UNIT_INTERPOLATION_FRAMES, duration));
			unit_animation_reset_aiming_screen(unit_index);
			unit_animation_reset_looking_screen(unit_index);
		}
	}

	unit_animation_test_for_acceleration_screens(unit_index);

	return result;
}

static void unit_animation_test_for_acceleration_screens(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit, false);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long mode_index = unit->object.animation.get_mode_index();
		c_animation2_mode_definition *mode = unit->object.animation.get_graph()->get_mode(mode_index);

		if (mode != NULL)
		{
			bool found = false;

			for (long axis = 0; axis < 3; axis++)
			{
				found |= mode->acceleration_impulse_index(axis) != NONE;
			}

			SET_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit, found);
		}
	}
}

bool unit_animation_validate_impulse(long unit_index)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.animation.m_impulse.get_impulse_name(&unit->object.animation) == _string_id_invalid)
	{
		real duration;

		unit->object.animation.next_impulse(&unit->unit.animation.weapon, _string_id_default, &duration);
		unit_animation_update_impulses_on_graph_change(unit_index);
		object_start_interpolation(unit_index, (short)MAX(UNIT_INTERPOLATION_FRAMES, duration));
		result = true;
	}

	return result;
}

bool unit_animation_set_state(long unit_index, string_id new_state)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	real duration = 0.0f;

	if (new_state != _string_id_empty_string &&
		new_state != _string_id_invalid &&
		new_state != unit->object.animation.get_state_name())
	{
		result = unit->object.animation.set_goal_state(new_state, true);

		if (result)
		{
			unit->object.animation.jump_to_goal();
			unit->object.animation.next_impulse(&unit->unit.animation.weapon, _string_id_default, &duration);
			unit_animation_reset_aiming_screen(unit_index);
			duration = MAX(duration, unit_animation_compute_interpolation_frame_count(unit->object.animation.get_state_name(), new_state));
			duration = MAX(duration, UNIT_INTERPOLATION_FRAMES);

			if (duration > 0.0f)
			{
				object_start_interpolation(unit_index, (short)duration);
			}
		}
	}

	unit_animation_test_for_acceleration_screens(unit_index);

	return result;
}

bool unit_animation_state_interruptable(long unit_index, long new_state)
{
	bool interruptable = true;
	unit_datum *unit = unit_get(unit_index);

	switch (unit->object.animation.get_state_name())
	{
	case _string_id_dive_front:
	case _string_id_dive_back:
	case _string_id_dive_left:
	case _string_id_dive_right:
	case _string_id_evade_left:
	case _string_id_evade_right:
		interruptable = false;
		break;

	case _string_id_leap_start:
	case _string_id_ai_impulse:
	case _string_id_resurrect_front:
	case _string_id_resurrect_back:
		if (new_state != _string_id_h_ping)
		{
			interruptable = false;
		}
		break;

	case _string_id_s_kill:
	case _string_id_h_kill:
	case _string_id_landing_dead:
	case _string_id_airborne_dead:
		switch (new_state)
		{
		case _string_id_landing_dead:
		case _string_id_airborne_dead:
			interruptable = true;
			break;
		default:
			interruptable = false;
			break;
		}
		break;

	case _string_id_h_ping:
		switch (new_state)
		{
		case _string_id_s_kill:
		case _string_id_h_kill:
		case _string_id_landing_dead:
		case _string_id_airborne_dead:
		case _string_id_land_soft:
		case _string_id_land_hard:
			interruptable = true;
			break;
		default:
			interruptable = false;
			break;
		}
		break;

	case _string_id_enter:
	case _string_id_exit:
	case _string_id_user_animation:
		interruptable = false;
		break;

	case _string_id_turn_left:
	case _string_id_turn_right:
	case _string_id_opening:
	case _string_id_closing:
		if (new_state == _string_id_idle)
		{
			interruptable = false;
		}
		break;

	case _string_id_board:
	case _string_id_ejection:
		interruptable = false;
		break;
	}

	switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
	{
	case _string_id_throw_grenade:
	case _string_id_melee:
	case _string_id_melee_airborne:
	case _string_id_leap_melee:
	case _string_id_melee_1sthit:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_3rdhit:
		switch (new_state)
		{
		case _string_id_idle:
		case _string_id_turn_left:
		case _string_id_turn_right:
		case _string_id_move_front:
		case _string_id_move_back:
		case _string_id_move_left:
		case _string_id_move_right:
		case _string_id_h_ping:
			interruptable = true;
			break;
		default:
			interruptable = false;
			break;
		}
		break;
	}

	return interruptable;
}

bool unit_animation_busy(long unit_index)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	switch (unit->object.animation.get_state_name())
	{
	case _string_id_h_ping:
	case _string_id_landing_dead:
	case _string_id_airborne_dead:
	case _string_id_enter:
	case _string_id_exit:
	case _string_id_board:
	case _string_id_ejection:
	case _string_id_ai_impulse:
	case _string_id_melee_continuous:
	case _string_id_resurrect_front:
	case _string_id_resurrect_back:
	case _string_id_leap_start:
	case _string_id_dive_front:
	case _string_id_dive_back:
	case _string_id_dive_left:
	case _string_id_dive_right:
	case _string_id_evade_left:
	case _string_id_evade_right:
		result = true;
		break;
	}

	switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
	{
	case _string_id_throw_grenade:
	case _string_id_melee:
	case _string_id_melee_airborne:
	case _string_id_leap_melee:
	case _string_id_melee_1sthit:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_3rdhit:
		result = true;
		break;
	}

	return result;
}

bool unit_animation_action_loops(long unit_index)
{
	bool loops = false;
	unit_datum *unit = unit_get(unit_index);

	switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
	{
	case _string_id_charged_1:
	case _string_id_charged_2:
		loops = true;
		break;
	}

	return loops;
}

bool unit_animation_state_loops(long unit_index)
{
	bool loops = true;
	unit_datum *unit = unit_get(unit_index);

	switch (unit->object.animation.get_state_name())
	{
	case _string_id_gesture:
	case _string_id_turn_left:
	case _string_id_turn_right:
	case _string_id_h_ping:
	case _string_id_enter:
	case _string_id_exit:
	case _string_id_board:
	case _string_id_ejection:
	case _string_id_user_animation:
	case _string_id_ai_impulse:
	case _string_id_resurrect_front:
	case _string_id_resurrect_back:
	case _string_id_leap_start:
	case _string_id_dive_front:
	case _string_id_dive_back:
	case _string_id_dive_left:
	case _string_id_dive_right:
	case _string_id_evade_left:
	case _string_id_evade_right:
		loops = false;
		break;
	}

	return loops;
}

long unit_animation_get_aiming_screen_index(long state_name)
{
	long result = _string_id_invalid;

	switch (state_name)
	{
	case _string_id_idle:
	case _string_id_turn_left:
	case _string_id_turn_right:
	case _string_id_airborne:
	case _string_id_land_soft:
	case _string_id_land_hard:
	case _string_id_opening:
	case _string_id_closing:
	case _string_id_flying_front:
	case _string_id_flying_back:
	case _string_id_flying_left:
	case _string_id_flying_right:
		result = _string_id_aim_still;
		break;

	case _string_id_move_front:
	case _string_id_move_back:
	case _string_id_move_left:
	case _string_id_move_right:
	case _string_id_slide_front:
	case _string_id_slide_back:
	case _string_id_slide_left:
	case _string_id_slide_right:
	case _string_id_stunned_front:
	case _string_id_stunned_back:
	case _string_id_stunned_left:
	case _string_id_stunned_right:
	case _string_id_evade_left:
	case _string_id_evade_right:
		result = _string_id_aim_move;
		break;
	}

	return result;
}
