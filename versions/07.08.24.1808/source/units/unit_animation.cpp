/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\unit_animation.cpp"

#define k_minimum_blend_ratio 0.0001f
#define k_maximum_blend_ratio 0.9999f

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- prototypes */

static e_unit_animation_key_frame_status unit_animation_get_key_frame_status(long unit_index, bool primary);
static bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag);
static void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix);
static void unit_animation_locate_auxilary_animations(long unit_index);
static void unit_animation_locate_constant_overlay(long unit_index);
static void unit_animation_update_impulses_on_mode_change(long unit_index);
static real unit_animation_compute_interpolation_time(bool changed_weapon, bool changed_seat, long old_state, long new_state, real minimum_interpolation_time);
static void unit_animation_report_missing_animation(long unit_index, string_id desired_seat, string_id desired_weapon_class, string_id desired_weapon_type, string_id desired_state);
static void reset_interpolators(long unit_index);
static bool update_interpolators(long unit_index);
static void process_weapon_ik(long unit_index, long weapon_index, long node_matrices_count, real_matrix4x3 *node_matrices);
static void process_mode_ik(long unit_index, long parent_object_index, long node_matrices_count, real_matrix4x3 *node_matrices);
static void process_all_ik_points(long hand_object_index, long grip_object_index, bool process_weapon_ik, real scale, c_animation_manager *animation_manager, ik_point_iterator *iterator, long node_matrix_count, real_matrix4x3 *node_matrices);

/* ---------- globals */

string_id debug_unit_animation_forced_seat = _string_id_invalid;
bool enable_eye_tracking = true;
bool unit_animation_report_missing_animations = false;
bool enable_player_transitions = false;

static long const ping_damage_types[k_unit_ping_count] =
{
	NONE,
	_animation_damage_type_soft_ping,
	_animation_damage_type_hard_ping,
	_animation_damage_type_soft_kill,
	_animation_damage_type_soft_kill,
	NONE,
	NONE,
	_animation_damage_type_hard_kill
};

static string_id const ping_state_names[k_unit_ping_count] =
{
	_string_id_invalid,
	_string_id_invalid,
	_string_id_h_ping,
	_string_id_landing_dead,
	_string_id_landing_dead,
	_string_id_airborne_dead,
	_string_id_landing_dead,
	_string_id_landing_dead
};

static string_id const ping_seat_names[k_unit_ping_count] =
{
	_string_id_invalid,
	_string_id_invalid,
	_string_id_invalid,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat
};

static s_matched_animation_state matched_movement_states[] =
{
	{ _string_id_move_front, _string_id_move_back },
	{ _string_id_move_back, _string_id_move_front },
	{ _string_id_move_left, _string_id_move_right },
	{ _string_id_move_right, _string_id_move_left }
};

static profile_section profile_section_unit_animation_update = { "unit_animation_update", NONE, true };

/* ---------- code */

string_id unit_animation_get_desired_seat(long unit_index, bool crouching, bool prevent_cache_delay)
{
	unit_datum *unit = unit_get(unit_index);
	string_id desired_seat = _string_id_current;

	switch (unit->unit.desired_animation_seat)
	{
	case _string_id_asleep:
		desired_seat = _string_id_asleep;
		break;
	case _string_id_patrol:
		desired_seat = crouching ? _string_id_crouch : _string_id_patrol;
		break;
	case _string_id_combat:
		desired_seat = crouching ? _string_id_crouch : _string_id_combat;
		break;
	case _string_id_flee:
		desired_seat = _string_id_flee;
		break;
	case _string_id_flaming:
		desired_seat = _string_id_flaming;
		break;
	case _string_id_stunned:
		desired_seat = _string_id_stunned;
		break;
	case _string_id_climb:
		desired_seat = _string_id_climb;
		break;
	case _string_id_berserk:
		desired_seat = _string_id_berserk;
		break;
	}

	return desired_seat;
}

void unit_animation_stop_animations(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 192, unit)->unit.animation_storage);
	long i;
	long j;

	unit_animation->cached_secondary_weapon_name = _string_id_invalid;
	unit_animation->cached_primary_weapon_class = _string_id_invalid;
	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
	unit_animation->overlay_channel.reset();

	for (i = 0; i < k_unit_auxilary_animation_count; i++)
	{
		unit_animation->auxilary_animation_ids[i].clear();
	}

	for (j = 0; j < k_total_acceleration_impulses; j++)
	{
		unit_animation->acceleration_animation_ids[j].clear();
	}

	unit_animation->flags.set(_unit_animation_showing_acceleration_bit, false);
}

void unit_animation_restore_graph(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 223, unit);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 225, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 227, unit)->object.animation_manager);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 229, unit_definition);
	long default_animation_graph_index = model_get_animation_graph_index(unit_definition->object.model.index);


	match_assert(THIS_FILE, 236, !TEST_FLAG(unit_animation->flags, _unit_animation_custom_bit));

	if (!animation_manager->compare_graph_indices(default_animation_graph_index))
	{
		animation_manager->reset_graph(default_animation_graph_index, unit_definition->object.model.index, true);
		animation_manager->reset_weapon();
		unit_animation_reset(unit_index);
	}
}

void unit_animation_reset(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 255, unit);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 256, unit)->unit.animation_storage);
	unit_definition *unit_definition;
	c_animation_manager *animation_manager;

	match_assert(THIS_FILE, 262, !TEST_FLAG(unit_animation->flags, _unit_animation_custom_bit));

	unit_animation_stop_animations(unit_index);

	unit_animation->flags.clear();
	unit_animation->animation_relative_object_index = NONE;
	csmemset(&unit_animation->aiming_screen_bounds, 0, sizeof(unit_animation->aiming_screen_bounds));
	csmemset(&unit_animation->looking_screen_bounds, 0, sizeof(unit_animation->looking_screen_bounds));
	unit_animation->blink_countdown = 0;

	unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 276, unit_definition);
	unit_animation->left_eye_bone_index = (short)model_find_node(unit_definition->object.model.index, _string_id_eye_left);
	unit_animation->right_eye_bone_index = (short)model_find_node(unit_definition->object.model.index, _string_id_eye_right);

	animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 281, unit)->object.animation_manager);
	if (animation_manager)
	{
		animation_manager->reset_weapon();
	}

	setup_emotional_data(unit_index);
	setup_lipsync_data(unit_index);
	reset_interpolators(unit_index);

	unit_animation->cached_primary_weapon_class = _string_id_invalid;
	unit_animation->cached_secondary_weapon_name = _string_id_invalid;
}

bool unit_animation_test_seat(long unit_index, string_id seat_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 303, unit)->object.animation_manager);

	return animation_manager->validate_mode(seat_name);
}

bool unit_animation_test_seat_and_state(long unit_index, string_id seat_name, string_id state_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 314, unit)->object.animation_manager);

	return animation_manager->find_goal(seat_name, _string_id_current, _string_id_current, state_name, 0);
}

bool unit_animation_test_seat_and_impulse(long unit_index, string_id seat_name, string_id impulse_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 325, unit)->object.animation_manager);

	if (seat_name == _string_id_current)
	{
		seat_name = animation_manager->get_mode_name();

		if (seat_name == _string_id_invalid)
		{
			seat_name = _string_id_combat;
		}
	}
	else if (seat_name == _string_id_default)
	{
		seat_name = _string_id_combat;
	}

	c_animation_id animation_id = animation_manager->get_graph()->find_overlay(seat_name, animation_manager->get_weapon_class_name(),
		animation_manager->get_weapon_type_name(), impulse_name, NULL, NULL, NULL);

	return animation_id.valid();
}

bool unit_animation_set_seat_weapons_and_state(long unit_index, string_id new_seat, string_id new_weapon_class, string_id new_weapon_type, string_id new_state, real minimum_interpolation_time, long animation_flags, bool force_interpolation)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 363, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 364, unit)->object.animation_manager);
	string_id previous_seat = animation_manager->get_mode_name();
	string_id previous_state = animation_manager->get_state_name();
	bool success = false;

	match_assert(THIS_FILE, 370, new_seat != _string_id_invalid);
	match_assert(THIS_FILE, 371, new_seat != _string_id_empty_string);
	match_assert(THIS_FILE, 372, new_state != _string_id_invalid);
	match_assert(THIS_FILE, 373, new_state != _string_id_empty_string);

	if (previous_state != _string_id_invalid)
	{
		if (previous_state == new_state || new_state == _string_id_current)
		{
			animation_flags |= FLAG(_transfer_relative_frame_position_bit);
		}
		else
		{
			string_id matched_state = find_matched_state(new_state, matched_movement_states, NUMBEROF(matched_movement_states));

			if (previous_state == matched_state)
			{
				animation_flags |= FLAG(_transfer_inverted_relative_frame_position_bit);
			}
		}
	}

	if (unit->unit.player_index != NONE && !enable_player_transitions)
	{
		animation_flags |= FLAG(_disable_transitions_bit);
	}

	if (new_seat == _string_id_current && new_state == _string_id_current)
	{
		success = true;
	}
	else
	{
		success = animation_manager->set_goal(new_seat, new_weapon_class, new_weapon_type, new_state, animation_flags, k_animation_playback_default_flags);
	}

	if (success)
	{
		bool changed_seat = (previous_seat != new_seat && new_seat != _string_id_current) || force_interpolation;
		bool changed_state = (previous_state != new_state && new_state != _string_id_current) || force_interpolation;

		if (changed_seat)
		{
			bool acceleration_screen_exists = false;

			unit_animation_update_impulses_on_mode_change(unit_index);
			acceleration_screen_exists = animation_manager->acceleration_screen_exists_in_current_mode();
			unit_animation->flags.set(_unit_animation_showing_acceleration_bit, acceleration_screen_exists);
		}

		if (changed_seat || changed_state)
		{
			real interpolation_time = unit_animation_compute_interpolation_time(false, changed_seat, previous_state, new_state, minimum_interpolation_time);

			if (interpolation_time > 0.0f && !animation_manager->interpolation_discouraged())
			{
				object_start_interpolation(unit_index, interpolation_time);
			}

			unit_animation_locate_auxilary_animations(unit_index);
		}
	}

	if (!success)
	{
		unit_animation_report_missing_animation(unit_index, new_seat, new_weapon_class, new_weapon_type, new_state);
	}

	return success;
}

bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, real minimum_interpolation_time, long animation_flags)
{
	return unit_animation_set_seat_weapons_and_state(unit_index, new_seat, _string_id_current, _string_id_current, new_state, minimum_interpolation_time, animation_flags, false);
}

string_id unit_animation_get_state(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 483, unit)->object.animation_manager);
	string_id current_state = _string_id_invalid;

	if (animation_manager->valid())
	{
		current_state = animation_manager->get_state_name();
	}

	return current_state;
}

bool unit_animation_get_seat_and_state(long unit_index, string_id *current_seat, string_id *current_state)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 501, unit)->object.animation_manager);
	bool success = false;

	match_assert(THIS_FILE, 504, current_seat);
	match_assert(THIS_FILE, 505, current_state);

	if (animation_manager->valid())
	{
		*current_seat = animation_manager->get_mode_name();
		*current_state = animation_manager->get_state_name();
		success = true;
	}
	else
	{
		*current_seat = _string_id_invalid;
		*current_state = _string_id_invalid;
	}

	return success;
}

real unit_animation_get_animation_time(long unit_index, real *animation_duration)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 528, unit)->object.animation_manager);

	if (animation_duration)
	{
		*animation_duration = animation_manager->get_state_animation_duration();
	}

	return animation_manager->get_state_animation_time();
}

e_unit_animation_key_frame_status unit_animation_get_primary_key_frame_status(long unit_index)
{
	return unit_animation_get_key_frame_status(unit_index, true);
}

static e_unit_animation_key_frame_status unit_animation_get_key_frame_status(long unit_index, bool primary)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 541, unit)->object.animation_manager);
	e_unit_animation_key_frame_status status = _unit_animation_key_frame_status_none;

	if (animation_manager->valid())
	{
		c_model_animation const *animation = animation_manager->get_current_state_animation();
		long key_frame_index;

		match_assert(THIS_FILE, 549, animation);

		key_frame_index = primary ? animation->get_primary_key_frame_index() : animation->get_secondary_key_frame_index();

		if (key_frame_index == NONE)
		{
			status = _unit_animation_key_frame_status_none;
		}
		else
		{
			real animation_time = animation_manager->get_state_animation_time();
			long frame_index = real_to_long_round(animation_time * k_animation_frames_per_second);

			if (key_frame_index > frame_index)
			{
				status = _unit_animation_key_frame_status_future;
			}
			else
			{
				status = _unit_animation_key_frame_status_past;
			}
		}
	}

	return status;
}

e_unit_animation_key_frame_status unit_animation_get_secondary_key_frame_status(long unit_index)
{
	return unit_animation_get_key_frame_status(unit_index, false);
}

real unit_animation_get_primary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 592, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_primary_key_time();
}

real unit_animation_get_secondary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 602, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_secondary_key_time();
}

bool unit_animation_is_running_action_overlay(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 613, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	bool is_running_overlay = false;

	if (animation_channel->valid() && animation_channel->playing())
	{
		is_running_overlay = true;
	}
	else
	{
		animation_channel = &unit_animation->secondary_impulse_channel;

		if (animation_channel->valid() && animation_channel->playing())
		{
			is_running_overlay = true;
		}
	}

	return is_running_overlay;
}

bool unit_animation_is_running_damage_overlay(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 639, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->overlay_channel;
	bool is_running_overlay = false;

	if (animation_channel->valid() && animation_channel->playing() && unit_animation->flags.test(_unit_animation_playing_soft_ping_bit))
	{
		is_running_overlay = true;
	}

	return is_running_overlay;
}

string_id unit_animation_get_action_name(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 657, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	string_id current_action_name = _string_id_invalid;

	if (animation_channel->valid())
	{
		current_action_name = animation_channel->get_impulse_name();
	}

	return current_action_name;
}

bool unit_animation_set_animation_time(long unit_index, real animation_time, bool time_from_end)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 676, unit)->object.animation_manager);
	bool success = false;

	if (animation_manager->valid())
	{
		if (time_from_end)
		{
			animation_time = animation_manager->get_state_animation_duration() - animation_time;
		}

		animation_manager->set_state_animation_time(animation_time);
		success = true;
	}

	return success;
}

bool unit_animation_build_root_matrix_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, bool use_default_weapon_class, long search_flags, real_matrix4x3 *matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 704, unit)->object.animation_manager);
	c_animation_id animation_id;
	bool success = false;

	match_assert(THIS_FILE, 708, matrix);

	animation_id = animation_manager->find_goal_animation_id(seat_name, use_default_weapon_class ? _string_id_default : _string_id_current, _string_id_default, state_name, search_flags);

	if (animation_id.valid())
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);

		animation_manager->animation_get_root_matrix(animation_id, 0.0f, render_model, matrix);
		success = true;
	}

	return success;
}

bool unit_animation_range_and_ticks_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, short *keyframe_tick_count, real *keyframe_range, short *end_tick_count, real *end_range)
{
	bool success = false;

	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 747, unit)->object.animation_manager);
	c_animation_id animation_id;
	c_model_animation const *animation = NULL;

	match_assert(THIS_FILE, 751, keyframe_tick_count);
	match_assert(THIS_FILE, 752, keyframe_range);
	match_assert(THIS_FILE, 753, end_tick_count);
	match_assert(THIS_FILE, 754, end_range);

	animation_id = animation_manager->find_goal_animation_id(seat_name, _string_id_current, _string_id_current, state_name, FLAG(_allow_weapon_change_bit));

	if (animation_id.valid())
	{
		animation = animation_manager->get_animation(animation_id);
	}
	else
	{
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 765, unit)->unit.animation_storage);
		c_animation_channel animation_channel(unit_animation->primary_impulse_channel);

		if (animation_manager->setup_animation_channel_by_parallel_impulse(&animation_channel, _string_id_current, _string_id_current, state_name, k_animation_playback_default_flags) &&
			animation_channel.valid())
		{
			animation_id = animation_channel.get_animation_id();
			animation = animation_channel.get_animation();
		}
	}

	if (animation)
	{
		long key_frame_index = animation->get_primary_key_frame_index();
		long frame_count = animation->get_frame_count();

		animation_manager->get_graph()->get_xaxis_offsets(animation_id, keyframe_range, end_range);

		if (key_frame_index != NONE)
		{
			*keyframe_tick_count = (short)game_seconds_to_ticks_round((real)key_frame_index / k_animation_frames_per_second);
		}
		else
		{
			*keyframe_tick_count = NONE;
		}

		*end_tick_count = (short)game_seconds_to_ticks_round((real)frame_count / k_animation_frames_per_second);
		success = true;
	}

	return success;
}

bool unit_animation_test_weapon(long unit_index, string_id seat_name, string_id weapon_class_name, string_id weapon_type_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 810, unit)->object.animation_manager);
	c_animation_id result_id = animation_manager->find_goal_animation_id(seat_name, weapon_class_name, weapon_type_name, _string_id_idle, FLAG(_allow_default_state_bit));

	return result_id.valid();
}

bool unit_animation_set_weapon(long unit_index, string_id weapon_class_name, string_id weapon_type_name, bool primary_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 824, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 825, unit)->object.animation_manager);
	string_id previous_weapon_class = animation_manager->get_weapon_class_name();
	string_id previous_weapon_type = animation_manager->get_weapon_type_name();
	bool success = false;
	bool entering_dual_weapon_mode = !primary_weapon && weapon_type_name != _string_id_default;
	bool exiting_dual_weapon_mode = !primary_weapon && weapon_type_name == _string_id_default;

	if (unit->object.damage_flags.test(_object_dead_bit))
	{
		success = true;
	}
	else
	{
		string_id primary_weapon_name = weapon_type_name;

		if (entering_dual_weapon_mode)
		{
			weapon_class_name = _string_id_dual;
			primary_weapon_name = _string_id_current;
		}
		else if (exiting_dual_weapon_mode)
		{
			weapon_class_name = unit_animation->cached_primary_weapon_class;
			primary_weapon_name = _string_id_current;
		}

		success = animation_manager->set_goal(_string_id_current, weapon_class_name, primary_weapon_name, _string_id_current,
			FLAG(_allow_default_state_bit) | FLAG(_animation_not_required_bit) | FLAG(_transfer_relative_frame_position_bit), k_animation_playback_default_flags);

		if (success)
		{
			bool changed_weapon_class = previous_weapon_class != weapon_class_name && weapon_class_name != _string_id_current;
			bool changed_weapon_type = previous_weapon_type != primary_weapon_name && primary_weapon_name != _string_id_current;

			if (changed_weapon_class || changed_weapon_type)
			{
				string_id current_state = animation_manager->get_state_name();
				real interpolation_time = unit_animation_compute_interpolation_time(true, false, current_state, current_state, 0.0f);

				animation_manager->update_animation_channel_on_weapon_change(&unit_animation->primary_impulse_channel, _string_id_current, _string_id_current);
				animation_manager->update_animation_channel_on_weapon_change(&unit_animation->overlay_channel, _string_id_current, _string_id_current);

				if (interpolation_time > 0.0f && !animation_manager->interpolation_discouraged())
				{
					object_start_interpolation(unit_index, interpolation_time);
				}

				if (entering_dual_weapon_mode)
				{
					unit_animation->cached_primary_weapon_class = previous_weapon_class;
					unit_animation->cached_secondary_weapon_name = weapon_type_name;
					unit_animation->secondary_impulse_channel.reset();
					success = animation_manager->update_animation_channel_on_weapon_change(&unit_animation->secondary_impulse_channel, _string_id_dual, unit_animation->cached_secondary_weapon_name);
				}
				else if (exiting_dual_weapon_mode)
				{
					unit_animation->secondary_impulse_channel.reset();
					unit_animation->cached_secondary_weapon_name = _string_id_invalid;
					unit_animation->cached_primary_weapon_class = _string_id_invalid;
				}

				unit_animation_locate_auxilary_animations(unit_index);
			}
		}
	}

	return success;
}

bool unit_animation_set_ping_animation(long unit_index, long ping_type, short damage_direction, short damage_part, bool *set_impulse, short *actual_direction, short *actual_part)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 914, unit)->unit.animation_storage);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 916, unit)->object.animation_manager);
	c_animation_channel *animation_channel;
	string_id new_state = _string_id_invalid;
	string_id desired_seat = _string_id_invalid;
	string_id damage_name = _string_id_invalid;
	long damage_type;
	bool suppress_ping = false;
	bool result = false;

	match_assert(THIS_FILE, 925, ping_type>_unit_ping_none && ping_type<k_unit_ping_count);
	match_assert(THIS_FILE, 926, damage_direction>=0 && damage_direction<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);
	match_assert(THIS_FILE, 927, damage_part>=0 && damage_part<NUMBER_OF_DAMAGE_PARTS);
	match_assert(THIS_FILE, 928, set_impulse);
	match_assert(THIS_FILE, 929, actual_direction);
	match_assert(THIS_FILE, 930, actual_part);

	*set_impulse = false;
	new_state = ping_state_names[ping_type];
	desired_seat = ping_seat_names[ping_type];
	damage_type = ping_damage_types[ping_type];

	if (damage_type != NONE)
	{
		match_assert(THIS_FILE, 943, damage_type>=0 && damage_type<NUMBER_OF_ANIMATION_DAMAGE_TYPES);

		damage_name = damage_type_string_id_list[damage_type];
	}

	if (new_state != _string_id_invalid)
	{
		animation_channel = NULL;

		if (ping_type >= _unit_ping_death)
		{
			/* nothing stops a death */
		}
		else if (animation_manager->get_state_name() == _string_id_h_ping &&
			animation_manager->get_state_animation_time() > unit_definition->unit.hard_ping_minimum_interrupt_time)
		{
			/* the last ping has played for long enough */
		}
		else if (!unit_animation_state_interruptable(unit_index, new_state, true))
		{
			suppress_ping = true;
		}
		else if (unit_get_current_seat(unit_index) ||
			unit_action_get_current_posture(unit_index) != _unit_posture_none ||
			(object_get_type(unit_index) == _object_type_biped && biped_in_airborne_state(unit_index)))
		{
			suppress_ping = true;
		}

		if (damage_name != _string_id_invalid)
		{
			c_animation_channel temp_channel(*animation_manager->get_animation_channel());

			if (animation_manager->setup_animation_channel_by_death_or_damage(&temp_channel, damage_name, damage_direction, damage_part, NULL, NULL))
			{
			}
			else
			{
				suppress_ping = true;
			}
		}

		if (suppress_ping)
		{
			if (damage_name == _string_id_h_ping)
			{
				damage_name = _string_id_s_ping;
				new_state = _string_id_invalid;
				suppress_ping = false;
			}
			else if (damage_name == _string_id_h_kill)
			{
				damage_name = _string_id_s_kill;
				new_state = _string_id_invalid;
				suppress_ping = false;
			}
		}
	}

	if (new_state == _string_id_invalid)
	{
		animation_channel = &unit_animation->overlay_channel;

		if (unit_animation->flags.test(_unit_animation_playing_soft_ping_bit) &&
			animation_channel->valid() &&
			animation_channel->get_animation_time() <= unit_definition->unit.soft_ping_minimum_interrupt_time)
		{
			suppress_ping = true;
		}
	}

	if (!suppress_ping)
	{
		if (new_state != _string_id_invalid)
		{
			string_id new_seat = _string_id_current;
			long animation_flags = FLAG(_allow_default_state_bit);

			if (damage_name != _string_id_invalid)
			{
				animation_flags |= FLAG(_animation_not_required_bit) | FLAG(_do_not_play_animation_bit);
			}

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				/* seated units stay in their seat */
			}
			else if (desired_seat != _string_id_invalid)
			{
				new_seat = desired_seat;
			}

			result = unit_animation_set_seat_and_state(unit_index, new_seat, new_state, 0.0f, animation_flags);
		}

		if (damage_name != _string_id_invalid)
		{
			bool impulse_success = false;

			if (animation_channel)
			{
				impulse_success = animation_manager->setup_animation_channel_by_death_or_damage(animation_channel, damage_name, damage_direction, damage_part, actual_direction, actual_part);

				if (impulse_success)
				{
					unit_animation->flags.set(_unit_animation_playing_soft_ping_bit, true);
				}
			}
			else
			{
				impulse_success = animation_manager->set_goal_by_death_or_damage(damage_name, damage_direction, damage_part, actual_direction, actual_part);
			}

			if (impulse_success)
			{
				result = true;
				*set_impulse = true;
			}
			else
			{
				match_assert(THIS_FILE, 1101, new_state==_string_id_invalid);
			}
		}
	}

	return result;
}

bool unit_animation_set_custom_animation(long unit_index, long animation_graph_index, string_id animation_name, bool looping, bool hold_on_last_frame)
{
	bool success = false;

	if (object_has_animation_manager(unit_index))
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);

		if (graph)
		{
			c_animation_id desired_animation = graph->find_animation(animation_name);

			if (desired_animation.valid())
			{
				unit_datum *unit = unit_get(unit_index);
				s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1130, unit)->unit.animation_storage);
				unit_definition *unit_definition = unit_definition_get(unit->definition_index);
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1132, unit)->object.animation_manager);

				unit_stop_custom_animation(unit_index, _string_id_current);

				if (animation_manager->compare_graph_indices(animation_graph_index) ||
					animation_manager->reset_graph(animation_graph_index, unit_definition->object.model.index, true))
				{
					c_animation_id animation_id = animation_manager->find_animation(animation_name);
					c_animation_channel *animation_channel;

					unit_animation_reset(unit_index);

					long playback_flags = FLAG(_animation_playback_autoplay_bit) | FLAG(_animation_playback_custom_animation_bit);

					if (looping)
					{
						playback_flags |= FLAG(_animation_playback_loop_bit);
					}
					else
					{
						playback_flags &= ~FLAG(_animation_playback_loop_bit);
					}

					c_model_animation const *new_animation = animation_manager->get_animation(animation_id);
					match_assert(THIS_FILE, 1157, new_animation);

					if (new_animation->get_animation_type() != _animation_base)
					{
						animation_channel = &unit_animation->primary_impulse_channel;
						animation_channel->reset();
						success = animation_manager->setup_animation_channel_by_index(animation_channel, animation_id, playback_flags);
					}
					else
					{
						success = animation_manager->set_custom_goal(animation_id, playback_flags);

						if (success)
						{
							unit_animation->flags.set(_unit_animation_reattach_after_custom_animation_bit, !hold_on_last_frame);
						}
					}

					unit_animation_locate_constant_overlay(unit_index);
				}
			}
		}
	}

	return success;
}

bool unit_animation_state_interruptable(long unit_index, long new_state, bool urgent)
{
	bool interruptable = true;
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1200, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1201, unit)->object.animation_manager);
	bool weapon_allows_interruption = false;
	bool event_allows_interruption = false;

	if (unit->unit.player_index != NONE)
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapon_allows_interruption = weapon->weapon.state_timer <= 0;
		}

		weapon_index = unit_get_current_secondary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			if (weapon->weapon.state_timer > 0)
			{
				weapon_allows_interruption = false;
			}
		}

		if (animation_manager->get_animation_channel()->event_flags() & FLAG(_animation_frame_event_allow_interruption_bit))
		{
			event_allows_interruption = true;
		}
	}

	if (unit_is_in_entering_state(unit_index))
	{
		interruptable = event_allows_interruption;
	}
	else
	{
		switch (animation_manager->get_state_name())
		{
		case _string_id_climb_up:
		case _string_id_climb_down:
		case _string_id_resurrect_front:
		case _string_id_resurrect_back:
		case _string_id_thrash_front:
		case _string_id_thrash_back:
			interruptable = false;
			break;

		case _string_id_dive_front:
		case _string_id_dive_back:
		case _string_id_dive_left:
		case _string_id_dive_right:
		case _string_id_evade_left:
		case _string_id_evade_right:
		case _string_id_attach:
		case _string_id_detach:
		case _string_id_deploy:
		case _string_id_leap_land:
			interruptable = event_allows_interruption;
			break;

		case _string_id_throw_grenade:
		case _string_id_throw_overheated:
		case _string_id_leap_start:
		case _string_id_berserk:
		case _string_id_surprise_front:
		case _string_id_surprise_back:
		case _string_id_posing:
		case _string_id_ai_impulse:
		case _string_id_takeoff:
		case _string_id_smash_forward:
		case _string_id_smash_left:
		case _string_id_smash_right:
		case _string_id_shake_fist:
		case _string_id_cheer:
		case _string_id_taunt:
		case _string_id_brace:
		case _string_id_point:
		case _string_id_hold:
		case _string_id_wave:
		case _string_id_advance:
		case _string_id_fallback:
			if (new_state != _string_id_h_ping)
			{
				interruptable = event_allows_interruption;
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
				interruptable = event_allows_interruption;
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
			case _string_id_leap_land:
				interruptable = true;
				break;
			default:
				interruptable = event_allows_interruption;
				break;
			}
			break;

		case _string_id_exit:
		case _string_id_user_animation:
			interruptable = event_allows_interruption;
			break;

		case _string_id_turn_left:
		case _string_id_turn_right:
		case _string_id_opening:
		case _string_id_closing:
		case _string_id_emitting:
			if (new_state == _string_id_idle)
			{
				interruptable = urgent;
			}
			break;

		case _string_id_board:
		case _string_id_ejection:
			interruptable = event_allows_interruption;
			break;

		case _string_id_ready:
		case _string_id_melee:
		case _string_id_melee_airborne:
		case _string_id_leap_melee:
		case _string_id_melee_1sthit:
		case _string_id_melee_1sthit2idle:
		case _string_id_melee_2ndhit:
		case _string_id_melee_2ndhit2idle:
		case _string_id_melee_3rdhit:
		case _string_id_melee_lunge:
		case _string_id_melee_lunge_airborne:
		case _string_id_melee_back:
		case _string_id_melee_off_hand:
		case _string_id_melee_flurry:
		case _string_id_melee_tackle:
			interruptable = weapon_allows_interruption;
			break;
		}
	}

	c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;
	event_allows_interruption = false;

	if (unit->unit.player_index != NONE)
	{
		if (impulse_channel->event_flags() & FLAG(_animation_frame_event_allow_interruption_bit))
		{
			event_allows_interruption = true;
		}
	}

	switch (impulse_channel->get_impulse_name())
	{
	case _string_id_smash_forward:
	case _string_id_smash_left:
	case _string_id_smash_right:
		switch (new_state)
		{
		case _string_id_idle:
		case _string_id_turn_left:
		case _string_id_turn_right:
		case _string_id_move_front:
		case _string_id_move_back:
		case _string_id_move_left:
		case _string_id_move_right:
		case _string_id_land_soft:
		case _string_id_land_hard:
		case _string_id_leap_land:
		case _string_id_h_ping:
			interruptable = true;
			break;
		default:
			interruptable = event_allows_interruption;
			break;
		}
		break;

	case _string_id_throw_grenade:
	case _string_id_throw_overheated:
	case _string_id_melee:
	case _string_id_melee_airborne:
	case _string_id_leap_melee:
	case _string_id_melee_1sthit:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_3rdhit:
	case _string_id_melee_lunge:
	case _string_id_melee_lunge_airborne:
	case _string_id_melee_back:
	case _string_id_melee_off_hand:
	case _string_id_melee_flurry:
	case _string_id_melee_tackle:
		switch (new_state)
		{
		case _string_id_idle:
		case _string_id_turn_left:
		case _string_id_turn_right:
		case _string_id_move_front:
		case _string_id_move_back:
		case _string_id_move_left:
		case _string_id_move_right:
		case _string_id_land_soft:
		case _string_id_land_hard:
		case _string_id_leap_land:
		case _string_id_h_ping:
			interruptable = true;
			break;
		default:
			interruptable = weapon_allows_interruption;
			break;
		}
		break;
	}

	return interruptable;
}

bool unit_animation_prevents_impulse(long unit_index)
{
	bool busy = false;
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1488, unit)->unit.animation_storage);
	c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1490, unit)->object.animation_manager);
	string_id state_name = animation_manager->get_state_name();
	string_id impulse_name = impulse_channel->get_impulse_name();
	bool weapons_recovered = false;
	bool can_interrupt = false;

	if (unit->unit.player_index != NONE)
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapons_recovered = weapon->weapon.state_timer <= 0;
		}

		weapon_index = unit_get_current_secondary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			if (weapon->weapon.state_timer > 0)
			{
				weapons_recovered = false;
			}
		}

		if (TEST_BIT(animation_manager->get_animation_channel()->event_flags(), _animation_frame_event_allow_interruption_bit))
		{
			can_interrupt = true;
		}
	}

	if (unit_is_in_seat_transition(unit_index))
	{
		busy = true;
	}
	else
	{
		switch (state_name)
		{
		case _string_id_exit:
		case _string_id_hold:
		case _string_id_wave:
		case _string_id_board:
		case _string_id_cheer:
		case _string_id_taunt:
		case _string_id_brace:
		case _string_id_point:
		case _string_id_posing:
		case _string_id_h_ping:
		case _string_id_attach:
		case _string_id_detach:
		case _string_id_deploy:
		case _string_id_berserk:
		case _string_id_takeoff:
		case _string_id_advance:
		case _string_id_ejection:
		case _string_id_fallback:
		case _string_id_dive_back:
		case _string_id_dive_left:
		case _string_id_dive_front:
		case _string_id_dive_right:
		case _string_id_evade_left:
		case _string_id_leap_start:
		case _string_id_smash_left:
		case _string_id_shake_fist:
		case _string_id_evade_right:
		case _string_id_smash_right:
		case _string_id_thrash_back:
		case _string_id_landing_dead:
		case _string_id_thrash_front:
		case _string_id_surprise_back:
		case _string_id_airborne_dead:
		case _string_id_smash_forward:
		case _string_id_surprise_front:
		case _string_id_resurrect_back:
		case _string_id_ai_impulse:
		case _string_id_resurrect_front:
		case _string_id_melee_continuous:
			busy = !can_interrupt;
			break;

		case _string_id_melee:
		case _string_id_ready:
		case _string_id_leap_melee:
		case _string_id_melee_back:
		case _string_id_melee_lunge:
		case _string_id_melee_1sthit:
		case _string_id_melee_2ndhit:
		case _string_id_melee_3rdhit:
		case _string_id_melee_flurry:
		case _string_id_melee_tackle:
		case _string_id_throw_grenade:
		case _string_id_melee_airborne:
		case _string_id_melee_off_hand:
		case _string_id_throw_overheated:
		case _string_id_melee_1sthit2idle:
		case _string_id_melee_2ndhit2idle:
		case _string_id_melee_lunge_airborne:
			busy = !weapons_recovered;
			break;
		}
	}

	switch (impulse_name)
	{
	case _string_id_smash_left:
	case _string_id_smash_right:
	case _string_id_smash_forward:
		busy = !can_interrupt;
		break;

	case _string_id_melee:
	case _string_id_leap_melee:
	case _string_id_melee_back:
	case _string_id_melee_lunge:
	case _string_id_melee_1sthit:
	case _string_id_melee_2ndhit:
	case _string_id_melee_3rdhit:
	case _string_id_melee_flurry:
	case _string_id_melee_tackle:
	case _string_id_throw_grenade:
	case _string_id_melee_airborne:
	case _string_id_melee_off_hand:
	case _string_id_throw_overheated:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_lunge_airborne:
		busy = !weapons_recovered;
		break;
	}

	return busy;
}

bool unit_animation_action_loops(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1648, unit)->unit.animation_storage);
	c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;
	bool loops = false;

	switch (impulse_channel->get_impulse_name())
	{
	case _string_id_charged_1:
	case _string_id_charged_2:
	case _string_id_overheated:
	case _string_id_overheated_left:
		loops = true;
		break;
	}

	return loops;
}

bool unit_animation_state_loops(long unit_index)
{
	bool loops = true;
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1670, unit)->object.animation_manager);

	if (unit_is_in_entering_state(unit_index))
	{
		loops = false;
	}
	else
	{
		switch (animation_manager->get_state_name())
		{
		case _string_id_exit:
		case _string_id_hold:
		case _string_id_wave:
		case _string_id_melee:
		case _string_id_ready:
		case _string_id_board:
		case _string_id_cheer:
		case _string_id_taunt:
		case _string_id_brace:
		case _string_id_point:
		case _string_id_posing:
		case _string_id_h_ping:
		case _string_id_attach:
		case _string_id_detach:
		case _string_id_deploy:
		case _string_id_gesture:
		case _string_id_berserk:
		case _string_id_takeoff:
		case _string_id_advance:
		case _string_id_ejection:
		case _string_id_emitting:
		case _string_id_fallback:
		case _string_id_turn_left:
		case _string_id_dive_back:
		case _string_id_dive_left:
		case _string_id_land_soft:
		case _string_id_land_hard:
		case _string_id_turn_right:
		case _string_id_dive_front:
		case _string_id_dive_right:
		case _string_id_evade_left:
		case _string_id_leap_start:
		case _string_id_leap_melee:
		case _string_id_smash_left:
		case _string_id_melee_back:
		case _string_id_shake_fist:
		case _string_id_evade_right:
		case _string_id_smash_right:
		case _string_id_melee_lunge:
		case _string_id_melee_1sthit:
		case _string_id_melee_2ndhit:
		case _string_id_melee_3rdhit:
		case _string_id_melee_flurry:
		case _string_id_melee_tackle:
		case _string_id_throw_grenade:
		case _string_id_surprise_back:
		case _string_id_smash_forward:
		case _string_id_surprise_front:
		case _string_id_melee_airborne:
		case _string_id_resurrect_back:
		case _string_id_user_animation:
		case _string_id_ai_impulse:
		case _string_id_melee_off_hand:
		case _string_id_resurrect_front:
		case _string_id_throw_overheated:
		case _string_id_melee_1sthit2idle:
		case _string_id_melee_2ndhit2idle:
		case _string_id_melee_lunge_airborne:
			loops = false;
			break;
		}
	}

	return loops;
}

bool unit_animation_allows_weapon_ik(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1751, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1752, unit)->object.animation_manager);
	bool weapon_ik = true;

	switch (unit_animation->primary_impulse_channel.get_impulse_name())
	{
	case _string_id_invalid:
	case _string_id_fire_1:
	case _string_id_fire_2:
	case _string_id_chamber_1:
	case _string_id_chamber_2:
	case _string_id_charged_1:
	case _string_id_charged_2:
		break;

	case _string_id_melee:
	case _string_id_leap_melee:
	case _string_id_melee_back:
	case _string_id_melee_dash:
	case _string_id_melee_lunge:
	case _string_id_melee_1sthit:
	case _string_id_melee_2ndhit:
	case _string_id_melee_3rdhit:
	case _string_id_melee_flurry:
	case _string_id_melee_tackle:
	case _string_id_melee_airborne:
	case _string_id_melee_strike_1:
	case _string_id_melee_strike_2:
	case _string_id_melee_strike_3:
	case _string_id_melee_strike_4:
	case _string_id_melee_off_hand:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_dash_airborne:
	case _string_id_melee_lunge_airborne:
		break;

	default:
		weapon_ik = false;
		break;
	}

	if (unit_is_in_entering_state(unit_index))
	{
		weapon_ik = false;
	}
	else
	{
		switch (animation_manager->get_state_name())
		{
		case _string_id_exit:
		case _string_id_h_ping:
		case _string_id_leap_start:
		case _string_id_flying_back:
		case _string_id_flying_left:
		case _string_id_landing_dead:
		case _string_id_flying_front:
		case _string_id_flying_right:
		case _string_id_leap_airborne:
		case _string_id_airborne_dead:
		case _string_id_resurrect_back:
		case _string_id_user_animation:
		case _string_id_resurrect_front:
		case _string_id_melee_continuous:
			weapon_ik = false;
			break;
		}
	}

	if (!unit_animation_allows_playback_adjustment(unit_index, _disable_weapon_ik_bit))
	{
		weapon_ik = false;
	}

	return weapon_ik;
}

bool unit_animation_allows_vehicle_ik(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool vehicle_ik = false;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1852, unit)->object.animation_manager);
		string_id state_name = animation_manager->get_state_name();

		vehicle_ik = true;

		if (unit_is_in_entering_state(unit_index))
		{
			vehicle_ik = false;
		}
		else
		{
			switch (state_name)
			{
			case _string_id_exit:
			case _string_id_hold:
			case _string_id_wave:
			case _string_id_board:
			case _string_id_cheer:
			case _string_id_taunt:
			case _string_id_brace:
			case _string_id_point:
			case _string_id_h_ping:
			case _string_id_advance:
			case _string_id_ejection:
			case _string_id_fallback:
			case _string_id_shake_fist:
			case _string_id_landing_dead:
			case _string_id_surprise_back:
			case _string_id_airborne_dead:
			case _string_id_surprise_front:
			case _string_id_resurrect_back:
			case _string_id_ai_impulse:
			case _string_id_resurrect_front:
				vehicle_ik = false;
				break;
			}
		}

		if (!unit_animation_allows_playback_adjustment(unit_index, _disable_mode_ik_bit))
		{
			vehicle_ik = false;
		}
	}

	return vehicle_ik;
}

static bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1908, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1909, unit)->object.animation_manager);
	bool permitted = true;
	c_model_animation const *active_animation = animation_manager->get_current_state_animation();

	if (active_animation && TEST_BIT(active_animation->playback_flags, playback_flag))
	{
		permitted = false;
	}

	c_model_animation const *primary_impulse_animation = unit_animation->primary_impulse_channel.get_animation();

	if (primary_impulse_animation && TEST_BIT(primary_impulse_animation->playback_flags, playback_flag))
	{
		permitted = false;
	}

	return permitted;
}

bool unit_animation_update(long unit_index, unit_animation_control_data const *control_data)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1936, unit)->unit.animation_storage);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1938, unit)->object.animation_manager);
	bool need_new_state = false;
	bool force_interrupt = false;
	string_id desired_seat = _string_id_current;
	string_id desired_state = _string_id_current;
	bool urgent = false;
	long animation_flags = 0;
	bool needs_update = false;

	profile_enter(profile_section_unit_animation_update);

	needs_update |= update_interpolators(unit_index);

	if (control_data->mode_desired != _string_id_invalid && control_data->mode_desired != _string_id_empty_string)
	{
		desired_seat = control_data->mode_desired;
	}

	if (control_data->state_desired != _string_id_invalid && control_data->state_desired != _string_id_empty_string)
	{
		desired_state = control_data->state_desired;
		urgent = control_data->state_is_urgent;
	}

	if (unit->object.parent_object_index != NONE)
	{
	}
	else if (animation_manager->get_mode_name() == _string_id_ui)
	{
		desired_seat = _string_id_ui;
	}
	else if (unit->object.damage_flags.test(_object_dead_bit))
	{
		desired_seat = _string_id_combat;
	}
	else if (unit_action_get_current_posture(unit_index) != _unit_posture_none)
	{
		desired_state = _string_id_current;
	}
	else
	{
		if (desired_seat == _string_id_current)
		{
			desired_seat = unit_animation_get_desired_seat(unit_index, control_data->crouching, false);
		}

		if (unit->unit.flaming_death_delay > 0)
		{
			desired_seat = _string_id_flaming;
		}

		if (unit_animation->forced_animation_mode_name != _string_id_invalid)
		{
			desired_seat = unit_animation->forced_animation_mode_name;
		}

		if (debug_unit_animation_forced_seat != _string_id_invalid && unit->unit.player_index != NONE)
		{
			desired_seat = debug_unit_animation_forced_seat;
		}
	}

	{
		c_animation_channel const *state = animation_manager->get_animation_channel();

		if (state->valid())
		{
			object_datum *object = object_get(unit_index);
			long node_orientation_count;
			long original_node_orientation_count;
			real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, object, &match_assert_return(THIS_FILE, 2025, object)->object.node_orientations, sizeof(real_orientation), &node_orientation_count);
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, object, &match_assert_return(THIS_FILE, 2026, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			match_assert(THIS_FILE, 2029, original_node_orientation_count == node_orientation_count);

			animation_manager->update_state_animation(object_animation_callback, unit_index, node_orientation_count, original_node_orientations, node_orientations);

			string_id state_name = animation_manager->get_state_name();
			string_id seat_name = animation_manager->get_mode_name();

			if (state->event_flags())
			{
				unit_action_animation_event(unit_index, state_name, state->event_flags(), state->future_event_flags());
			}

			if (!animation_manager->paused() && state->playing() && state->get_animation()->get_frame_count() > 1)
			{
				needs_update = true;

				if (TEST_BIT(state->state_flags(), _animation_state_reached_last_frame_bit)
					|| TEST_BIT(state->state_flags(), _animation_state_change_requested_bit))
				{
					unsigned long playback_flags = state->playback_flags();

					if (TEST_BIT(playback_flags, _animation_playback_custom_animation_bit) && TEST_BIT(playback_flags, _animation_playback_loop_bit))
					{
						need_new_state = false;
					}
					else if (TEST_BIT(playback_flags, _animation_playback_custom_animation_bit)
						&& !unit_animation->flags.test(_unit_animation_reattach_after_custom_animation_bit))
					{
						need_new_state = false;
						animation_manager->pause_playback(true);
					}
					else
					{
						long next_seat = _string_id_current;
						long next_state = _string_id_current;

						unit_action_animation_finished(unit_index, state_name, &next_seat, &next_state);

						if (next_seat != _string_id_current || next_state != _string_id_current)
						{
							desired_seat = (string_id)next_seat;
							desired_state = (string_id)next_state;
							force_interrupt = true;
						}

						switch (state_name)
						{
						case _string_id_user_animation:
							unit_stop_custom_animation(unit_index, desired_seat);
							force_interrupt = true;
							break;

						case _string_id_opening:
						case _string_id_closing:
							animation_manager->pause_state_channel(true);
							break;

						case _string_id_airborne_dead:
							need_new_state = false;
							break;

						case _string_id_landing_dead:
						{
							bool destroy_unit = false;

							if (unit_definition->unit.flags.test(_unit_is_destroyed_after_dying_bit))
							{
								if (unit_animation_get_state(unit_index) == _string_id_airborne_dead && !unit->object.physics_flags.test(_object_at_rest_bit))
								{
								}
								else
								{
									destroy_unit = true;
								}
							}

#ifndef TAG_BUILD
							if (simulation_query_object_is_predicted(unit_index))
							{
								destroy_unit = false;
							}
#endif

							if (destroy_unit)
							{
								object_destroy(unit_index);
							}
							else
							{
								unit_animation->flags.set(_unit_animation_ignore_translation_bit, true);
								animation_manager->pause_playback(true);
							}
							break;
						}

						case _string_id_climb_up:
						case _string_id_climb_down:
							if (unit->object.object_identifier.get_type() == _object_type_biped)
							{
								long biped_index = unit_index;
								biped_datum *biped = biped_get(biped_index);
								biped_definition *definition = biped_definition_get(biped->definition_index);
								long node_index = definition->biped.runtime_pelvis_node_index;

								if (node_index != NONE)
								{
									real_vector3d origin_translation;
									c_animation_data animation_data;

									state->get_animation_data(&animation_data);

									if (animation_data.node_contains_animated_translation_data((short)node_index))
									{
										long adjusted_node_index = bit_vector_count_bits(animation_data.get_animated_translation_flags(), node_index + 1) - 1;
										real_matrix4x3 world_matrix;
										real_point3d starting_position;

										object_get_world_matrix(biped_index, &world_matrix);
										state->get_keyframe_translation(0.0f, (short)adjusted_node_index, (short)node_index, &starting_position);
										matrix4x3_transform_point(&world_matrix, &starting_position, &starting_position);
										vector_from_points3d(&starting_position, &object_get_node_matrix(biped_index, (short)node_index)->position, &origin_translation);
									}
									else
									{
										origin_translation = *global_zero_vector3d;
									}

									biped_sentinel_physics_translate_origin(unit_index, &origin_translation, !(desired_state == state_name && desired_seat == seat_name));
									need_new_state = desired_state != state_name;
								}
							}
							break;

						case _string_id_land_soft:
						case _string_id_land_hard:
						case _string_id_leap_land:
							if (unit->object.object_identifier.get_type() == _object_type_biped)
							{
								biped_stop_landing(unit_index);
								need_new_state = true;
							}
							break;
						}

						if (!unit_animation_state_loops(unit_index))
						{
							need_new_state = true;

							if (desired_state == _string_id_current)
							{
								desired_state = _string_id_idle;
							}
						}

						if (unit->object.parent_object_index != NONE && unit_is_in_entering_state(unit_index))
						{
							unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
							::unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
							unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2226, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

							if (parent_seat->flags.test(_unit_seat_boarding_bit) && parent_seat->boarding_seat != NONE)
							{
								animation_flags = FLAG(_animation_not_required_bit);
								desired_seat = _string_id_current;
								desired_state = _string_id_idle;
							}
						}
					}
				}
			}
		}
	}

	{
		bool animation_valid = animation_manager->get_animation_channel()->valid();
		bool change_requested = false;
		bool change_state = false;

		if (desired_seat != animation_manager->get_mode_name() && desired_seat != _string_id_current)
		{
			change_requested = true;
		}

		if (desired_state != animation_manager->get_state_name() && desired_state != _string_id_current)
		{
			change_requested = true;
		}

		if (need_new_state || !animation_valid)
		{
			change_state = true;
		}

		if (change_requested && (force_interrupt || unit_animation_state_interruptable(unit_index, desired_state, urgent)))
		{
			change_state = true;
		}

		if (change_state)
		{
			if (unit_animation_set_seat_and_state(unit_index, desired_seat, desired_state, 0.0f, animation_flags | (FLAG(_allow_weapon_change_bit) | FLAG(_allow_transition_delays_bit))))
			{
			}
			else if (((desired_state == _string_id_current && animation_manager->get_state_name() == _string_id_idle) || desired_state == _string_id_idle)
				&& !animation_manager->awaiting_transition())
			{
				animation_manager->reset_state_channels();
			}

			if (animation_manager->valid_impulse() && !animation_manager->state_channel_paused())
			{
				needs_update = true;
			}
		}
	}

	if (!animation_manager->paused())
	{
		c_animation_channel *overlay_channel = &unit_animation->overlay_channel;

		if (overlay_channel->valid())
		{
			animation_manager->update_animation_channel(overlay_channel, object_animation_callback, unit_index);

			if ((TEST_BIT(overlay_channel->state_flags(), _animation_state_reached_last_frame_bit)
				|| TEST_BIT(overlay_channel->state_flags(), _animation_state_change_requested_bit))
				&& unit_animation->flags.test(_unit_animation_playing_soft_ping_bit))
			{
				overlay_channel->reset();
				unit_animation->flags.set(_unit_animation_playing_soft_ping_bit, false);
				unit_animation_locate_constant_overlay(unit_index);
			}

			if (overlay_channel->valid() && overlay_channel->playing())
			{
				needs_update = true;
			}
		}
	}

	if (!animation_manager->paused())
	{
		c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;

		if (impulse_channel->valid())
		{
			animation_manager->update_animation_channel(impulse_channel, object_animation_callback, unit_index);

			string_id impulse_name = impulse_channel->get_impulse_name();

			if (impulse_channel->event_flags())
			{
				unit_action_animation_event(unit_index, impulse_name, impulse_channel->event_flags(), impulse_channel->future_event_flags());
			}

			if (TEST_BIT(impulse_channel->state_flags(), _animation_state_reached_last_frame_bit)
				|| TEST_BIT(impulse_channel->state_flags(), _animation_state_playback_complete_bit)
				|| TEST_BIT(impulse_channel->state_flags(), _animation_state_change_requested_bit))
			{
				unsigned long playback_flags = impulse_channel->playback_flags();

				if (TEST_BIT(playback_flags, _animation_playback_custom_animation_bit) && TEST_BIT(playback_flags, _animation_playback_loop_bit))
				{
				}
				else
				{
					if (impulse_channel->playing_custom_animation())
					{
						unit_stop_custom_animation(unit_index, animation_manager->get_mode_name());
					}

					unit_action_animation_finished(unit_index, impulse_name, NULL, NULL);

					if (impulse_channel->get_impulse_name() == impulse_name && !unit_animation_action_loops(unit_index))
					{
						impulse_channel->reset();

						if (unit->object.object_identifier.get_type() != _object_type_vehicle)
						{
							object_start_interpolation(unit_index, k_standard_interpolation_time);
						}
					}
				}
			}

			if (impulse_channel->valid() && impulse_channel->playing())
			{
				needs_update = true;
			}
		}
	}

	if (!animation_manager->paused())
	{
		c_animation_channel *impulse_channel = &unit_animation->secondary_impulse_channel;

		if (impulse_channel->valid())
		{
			animation_manager->update_animation_channel(impulse_channel, object_animation_callback, unit_index);

			string_id impulse_name = impulse_channel->get_impulse_name();

			if (impulse_channel->event_flags())
			{
				unit_action_animation_event(unit_index, impulse_name, impulse_channel->event_flags(), impulse_channel->future_event_flags());
			}

			if (TEST_BIT(impulse_channel->state_flags(), _animation_state_reached_last_frame_bit)
				|| TEST_BIT(impulse_channel->state_flags(), _animation_state_playback_complete_bit)
				|| TEST_BIT(impulse_channel->state_flags(), _animation_state_change_requested_bit))
			{
				unit_action_animation_finished(unit_index, impulse_name, NULL, NULL);

				if (impulse_channel->get_impulse_name() == impulse_name && !unit_animation_action_loops(unit_index))
				{
					impulse_channel->reset();

					if (unit->object.object_identifier.get_type() != _object_type_vehicle)
					{
						object_start_interpolation(unit_index, k_standard_interpolation_time / 2.0f);
					}
				}
			}

			if (impulse_channel->valid() && impulse_channel->playing())
			{
				needs_update = true;
			}
		}
	}

	needs_update |= unit_update_lipsync_state(unit_index);
	needs_update |= unit_update_emotional_state(unit_index);

	profile_exit(profile_section_unit_animation_update);

	return needs_update;
}

void unit_animation_preprocess_node_orientations(long unit_index, c_static_flags<255> const *node_mask, long node_orientations_count, real_orientation *node_orientations)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2480, unit)->unit.animation_storage);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2482, unit)->object.animation_manager);
	c_model_animation_graph const *graph = animation_manager->get_graph();
	render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);
	c_animation_channel temp_channel;

	match_assert(THIS_FILE, 2487, render_model->nodes.count>=node_orientations_count);

	{
		c_animation_channel *primary_impulse_channel = &unit_animation->primary_impulse_channel;

		if (primary_impulse_channel->valid())
		{
			primary_impulse_channel->apply_node_orientations(render_model, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}
	}

	{
		c_animation_channel *secondary_impulse_channel = &unit_animation->secondary_impulse_channel;

		if (secondary_impulse_channel->valid())
		{
			secondary_impulse_channel->apply_node_orientations(render_model, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}
	}

	{
		c_animation_channel *overlay_channel = &unit_animation->overlay_channel;

		if (overlay_channel->valid())
		{
			unit_seat *seat = unit_get_current_seat(unit_index);

			if (unit_is_soft_pinging(unit_index) && seat && seat->ping_scale > 0.0f)
			{
				overlay_channel->apply_weighted_node_orientations(NULL, seat->ping_scale, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
			}
			else
			{
				overlay_channel->apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
			}
		}
	}

	if (unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_arm_offsets].valid())
	{
		if (animation_manager->setup_animation_channel_by_index(&temp_channel, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_arm_offsets], FLAG(_animation_playback_right_arm_only_bit)))
		{
			temp_channel.apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}
	}

	if (unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_arm_offsets].valid())
	{
		if (animation_manager->setup_animation_channel_by_index(&temp_channel, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_arm_offsets], FLAG(_animation_playback_left_arm_only_bit)))
		{
			temp_channel.apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}
	}

	unit_verify_vectors(unit_index, "unit-preprocess-nodes");
	unit_animation->flags.set(_unit_animation_aiming_with_euler_screen_bit, false);
	unit_animation->flags.set(_unit_animation_looking_with_euler_screen_bit, false);

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit) && animation_manager->valid_graph())
	{
		if (unit->unit.mouth_aperture > 0.0f && !unit_can_animate_lipsync(unit_index))
		{
			c_animation_id animation_id = animation_manager->find_mouth_aperature_animation();

			if (animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, animation_id, 0))
			{
				temp_channel.apply_weighted_node_orientations(render_model, unit->unit.mouth_aperture, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
			}
		}

		if (animation_manager->get_state_name() != _string_id_user_animation)
		{
			if (unit_animation->flags.test(_unit_animation_showing_acceleration_bit))
			{
				for (long axis = 0; axis < k_total_acceleration_impulses; axis++)
				{
					c_animation_id animation_id = unit_animation->acceleration_animation_ids[axis];

					if (animation_id.valid())
					{
						real fraction = unit->unit.seat_acceleration.n[axis];

						fraction = (fraction * 0.5f) + 0.5f;
						fraction = PIN(fraction, 0.0f, 1.0f);

						if (!realcmp(fraction, 0.5f) && animation_manager->setup_animation_channel_by_index(&temp_channel, animation_id, 0))
						{
							temp_channel.apply_node_orientations_at_fractional_time(render_model, fraction, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
						}
					}
				}
			}

			if (!unit_definition->unit.flags.test(_unit_has_no_aiming_bit))
			{
				real_matrix4x3 world_matrix;
				real_euler_angles2d relative_aiming_angles = *global_zero_angles2d;
				real_euler_angles2d relative_looking_angles;
				real_vector3d relative_aiming_vector;
				real_vector3d relative_looking_vector;

				world_matrix.scale = 1.0f;
				object_get_orientation(unit_index, &world_matrix.forward, &world_matrix.up);
				cross_product3d(&world_matrix.up, &world_matrix.forward, &world_matrix.left);
				world_matrix.position = *global_origin3d;

				bool allow_screen = false;
				c_animation_id weapon_up_id = unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_up];
				c_animation_id weapon_down_id = unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_down];

				if (weapon_up_id.valid() || weapon_down_id.valid())
				{
					animation_aiming_screen_bounds const *weapon_up_bounds = NULL;
					animation_aiming_screen_bounds const *weapon_down_bounds = NULL;

					if (weapon_up_id.valid())
					{
						weapon_up_bounds = graph->get_blend_screen_bounds(weapon_up_id);
					}

					if (weapon_down_id.valid())
					{
						weapon_down_bounds = graph->get_blend_screen_bounds(weapon_down_id);
					}

					if (weapon_up_bounds || weapon_down_bounds)
					{
						match_assert_valid_real_normal3d(THIS_FILE, 2671, &unit->unit.aiming_vector);
						matrix4x3_inverse_transform_normal(&world_matrix, &unit->unit.aiming_vector, &relative_aiming_vector);
						match_assert_valid_real_vector3d(THIS_FILE, 2675, &relative_aiming_vector);
						euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_aiming_vector);
						match_assert_valid_real(THIS_FILE, 2677, relative_aiming_angles.pitch);
						match_assert_valid_real(THIS_FILE, 2678, relative_aiming_angles.yaw);

						unit_animation->flags.set(_unit_animation_aiming_with_euler_screen_bit, true);

						if (weapon_up_bounds)
						{
							unit_animation->aiming_screen_bounds.x0 = -weapon_up_bounds->negative_yaw_delta * weapon_up_bounds->negative_yaw_frame_count;
							unit_animation->aiming_screen_bounds.x1 = weapon_up_bounds->positive_yaw_frame_count * weapon_up_bounds->positive_yaw_delta;
							unit_animation->aiming_screen_bounds.y0 = -weapon_up_bounds->negative_pitch_delta * weapon_up_bounds->negative_pitch_frame_count;
							unit_animation->aiming_screen_bounds.y1 = weapon_up_bounds->positive_pitch_frame_count * weapon_up_bounds->positive_pitch_delta;
						}
						else if (weapon_down_bounds)
						{
							unit_animation->aiming_screen_bounds.x0 = -weapon_down_bounds->negative_yaw_delta * weapon_down_bounds->negative_yaw_frame_count;
							unit_animation->aiming_screen_bounds.x1 = weapon_down_bounds->positive_yaw_frame_count * weapon_down_bounds->positive_yaw_delta;
							unit_animation->aiming_screen_bounds.y0 = -weapon_down_bounds->negative_pitch_delta * weapon_down_bounds->negative_pitch_frame_count;
							unit_animation->aiming_screen_bounds.y1 = weapon_down_bounds->positive_pitch_frame_count * weapon_down_bounds->positive_pitch_delta;
						}

						allow_screen = unit_animation_allows_playback_adjustment(unit_index, _disable_weapon_aiming_screen_bit);

						string_id state_name = animation_manager->get_state_name();

						if ((state_name == _string_id_opening || state_name == _string_id_closing) && !animation_manager->state_channel_paused())
						{
							allow_screen = false;
						}

						bool aiming_forward = realcmp(relative_aiming_angles.pitch, 0.0f) && realcmp(relative_aiming_angles.yaw, 0.0f);

						if (unit_animation->aim_screen_interpolator.enabled())
						{
							real ratio = unit_animation->aim_screen_interpolator.get_ratio();
							real weapon_down_ratio = unit_animation->lower_weapon_interpolator.get_ratio();
							c_animation_channel weapon_up_animation_channel;
							c_animation_channel weapon_down_animation_channel;

							animation_manager->setup_animation_channel_by_index(&weapon_up_animation_channel, weapon_up_id, 0);
							animation_manager->setup_animation_channel_by_index(&weapon_down_animation_channel, weapon_down_id, 0);

							if (ratio > k_minimum_blend_ratio)
							{
								if (weapon_up_bounds && weapon_down_bounds)
								{
									real weapon_up_scale = (1.0f - weapon_down_ratio) * ratio;
									real weapon_down_scale = weapon_down_ratio * ratio;

									if (weapon_up_scale < k_minimum_blend_ratio)
									{
										weapon_up_scale = 0.0f;
										weapon_down_scale = 1.0f;
									}

									if (weapon_down_scale < k_minimum_blend_ratio)
									{
										weapon_up_scale = 1.0f;
										weapon_down_scale = 0.0f;
									}

									if (weapon_up_scale > k_minimum_blend_ratio && (weapon_up_scale < k_maximum_blend_ratio || !aiming_forward))
									{
										weapon_up_animation_channel.apply_weighted_blend_screen_node_orientations(relative_aiming_angles.yaw, relative_aiming_angles.pitch, weapon_up_scale, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
									}

									if (weapon_down_scale > k_minimum_blend_ratio)
									{
										weapon_down_animation_channel.apply_weighted_blend_screen_node_orientations(relative_aiming_angles.yaw, relative_aiming_angles.pitch, weapon_down_scale, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
									}
								}
								else if (weapon_up_bounds)
								{
									if (ratio < k_maximum_blend_ratio || !aiming_forward)
									{
										weapon_up_animation_channel.apply_weighted_blend_screen_node_orientations(relative_aiming_angles.yaw, relative_aiming_angles.pitch, ratio, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
									}
								}
								else if (weapon_down_bounds)
								{
									weapon_down_animation_channel.apply_weighted_blend_screen_node_orientations(relative_aiming_angles.yaw, relative_aiming_angles.pitch, ratio, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
								}
							}
						}
					}
				}

				unit_animation->aim_screen_interpolator.set_status(allow_screen, allow_screen ? k_standard_interpolation_time : k_standard_interpolation_time / 2.0f);

				allow_screen = false;

				if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE && unit->unit.player_index == NONE)
				{
				}
				else
				{
					c_animation_id looking_screen_id = unit_animation->auxilary_animation_ids[_unit_auxilary_animation_look];

					if (looking_screen_id.valid())
					{
						animation_manager->setup_animation_channel_by_index(&temp_channel, looking_screen_id, 0);

						if (temp_channel.valid())
						{
							animation_aiming_screen_bounds const *look_bounds = graph->get_blend_screen_bounds(looking_screen_id);

							if (look_bounds)
							{
								match_assert_valid_real_normal3d(THIS_FILE, 2841, &unit->unit.looking_vector);
								matrix4x3_inverse_transform_normal(&world_matrix, &unit->unit.looking_vector, &relative_looking_vector);
								match_assert_valid_real_vector3d(THIS_FILE, 2843, &relative_looking_vector);
								euler_angles2d_from_vector3d(&relative_looking_angles, &relative_looking_vector);
								relative_looking_angles.yaw = relative_looking_angles.yaw - relative_aiming_angles.yaw;
								relative_looking_angles.pitch = relative_looking_angles.pitch - relative_aiming_angles.pitch;
								match_assert_valid_real(THIS_FILE, 2850, relative_looking_angles.yaw);
								match_assert_valid_real(THIS_FILE, 2851, relative_looking_angles.pitch);

								unit_animation->flags.set(_unit_animation_looking_with_euler_screen_bit, true);
								unit_animation->looking_screen_bounds.x0 = -look_bounds->negative_yaw_delta * look_bounds->negative_yaw_frame_count;
								unit_animation->looking_screen_bounds.x1 = look_bounds->positive_yaw_frame_count * look_bounds->positive_yaw_delta;
								unit_animation->looking_screen_bounds.y0 = -look_bounds->negative_pitch_delta * look_bounds->negative_pitch_frame_count;
								unit_animation->looking_screen_bounds.y1 = look_bounds->positive_pitch_frame_count * look_bounds->positive_pitch_delta;

								allow_screen = unit_animation_allows_playback_adjustment(unit_index, _disable_look_aiming_screen_bit);

								if (unit_animation->look_screen_interpolator.enabled())
								{
									real look_weight = unit_animation->look_screen_interpolator.get_ratio();

									if (look_weight > k_minimum_blend_ratio
										&& (look_weight < k_maximum_blend_ratio || !realcmp(relative_looking_angles.yaw, 0.0f) || !realcmp(relative_looking_angles.pitch, 0.0f)))
									{
										temp_channel.apply_weighted_blend_screen_node_orientations(relative_looking_angles.yaw, relative_looking_angles.pitch, look_weight, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
									}
								}
							}
						}
					}
				}

				unit_animation->look_screen_interpolator.set_status(allow_screen, allow_screen ? k_standard_interpolation_time : k_standard_interpolation_time / 2.0f);
			}
		}
	}

	bool is_dual_wielding = unit_is_dual_wielding(unit_index);

	if (!is_dual_wielding)
	{
		if (unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip].valid())
		{
			long playback_flags = 0;

			if (unit_animation->weapon_ik_interpolator.enabled() && unit_animation->weapon_ik_interpolator.get_ratio() < k_minimum_blend_ratio)
			{
				playback_flags = FLAG(_animation_playback_right_arm_only_bit);
			}

			if (animation_manager->setup_animation_channel_by_index(&temp_channel, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip], playback_flags))
			{
				temp_channel.apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
			}
		}
	}
	else
	{
		if (unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip].valid()
			&& animation_manager->setup_animation_channel_by_index(&temp_channel, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip], FLAG(_animation_playback_right_arm_only_bit)))
		{
			temp_channel.apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}

		if (unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_grip].valid()
			&& animation_manager->setup_animation_channel_by_index(&temp_channel, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_grip], FLAG(_animation_playback_left_arm_only_bit)))
		{
			temp_channel.apply_node_orientations(NULL, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, unit_index);
		}
	}
}

void unit_animation_preprocess_root_node_matrix(long unit_index, real_matrix4x3 *node_matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2979, unit)->unit.animation_storage);

	match_assert(THIS_FILE, 2981, node_matrix);

	if (unit_animation->animation_relative_object_index != NONE)
	{
		object_datum *relative_object = object_try_and_get(unit_animation->animation_relative_object_index);

		if (relative_object)
		{
			real_matrix4x3 *relative_node_matrix = object_get_node_matrix(unit_animation->animation_relative_object_index, 0);

			matrix4x3_multiply(relative_node_matrix, node_matrix, node_matrix);
		}
	}
}

void unit_enable_eye_tracking(long unit_index, bool setting)
{
	unit_datum *unit = unit_get(unit_index);

	if (setting)
	{
		if (unit->unit.left_eye_node == NONE || unit->unit.right_eye_node == NONE)
		{
			error(_error_category_objects, _error_silent, "unit '%s' has no eye nodes and cannot enable tracking", tag_get_name(unit->definition_index));
			setting = false;
		}
	}

	unit->unit.flags.set(_unit_enable_eye_tracking_bit, setting);
}

void unit_animation_postprocess_node_matrices(long unit_index, long node_matrix_count, real_matrix4x3 *node_matrices)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 3068, unit);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3069, unit)->unit.animation_storage);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 3071, unit_definition);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3072, unit)->object.animation_manager);

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit) && animation_manager->valid())
	{
		match_assert(THIS_FILE, 3076, unit_animation);

		bool vehicle_ik = unit_animation_allows_vehicle_ik(unit_index);
		bool weapon_ik = unit_animation_allows_weapon_ik(unit_index);

		if (unit_is_dual_wielding(unit_index))
		{
			weapon_ik = false;
		}

		unit_animation->mode_ik_interpolator.set_status(vehicle_ik, vehicle_ik ? k_standard_interpolation_time : k_standard_interpolation_time / 4.0f);
		unit_animation->weapon_ik_interpolator.set_status(weapon_ik, weapon_ik ? k_standard_interpolation_time : k_standard_interpolation_time / 4.0f);

		process_mode_ik(unit_index, unit->object.parent_object_index, node_matrix_count, node_matrices);

		if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE && animation_manager->weapon_is_valid())
		{
			process_weapon_ik(unit_index, unit_get_current_primary_weapon(unit_index), node_matrix_count, node_matrices);
			unit_animation->flags.set(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, false);
		}
	}
}

bool unit_animation_eye_tracking_in_progress(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 3114, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 3116, unit_definition);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3117, unit)->object.animation_manager);
	bool result = false;

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit)
		&& animation_manager->valid()
		&& enable_eye_tracking
		&& (TEST_BIT_64(unit->unit.control_flags, _unit_control_gaze_bit) || unit->unit.flags.test(_unit_enable_eye_tracking_bit))
		&& (unit->unit.left_eye_node != NONE || unit->unit.right_eye_node != NONE))
	{
		result = true;
	}

	return result;
}

void unit_animation_apply_eye_tracking(long unit_index, c_static_flags<255> const *adjustable_nodes, long total_matrices, real_matrix4x3 *node_matrices)
{
	match_assert(THIS_FILE, 3145, node_matrices);

	if (unit_animation_eye_tracking_in_progress(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		real_point3d const *focus_point = NULL;

		if (TEST_BIT_64(unit->unit.control_flags, _unit_control_gaze_bit))
		{
			focus_point = &unit->unit.gaze_position;
		}
		else if (unit->unit.flags.test(_unit_enable_eye_tracking_bit))
		{
			long user_index = players_first_active_user();

			if (user_index != NONE)
			{
				s_observer_result const *observer = observer_get_camera(user_index);

				focus_point = &observer->position;
			}
		}

		if (focus_point)
		{
			object_marker marker;

			if (object_get_markers_by_string_id(unit_index, _string_id_head, &marker, 1) > 0)
			{
				match_assert_valid_real_point3d(THIS_FILE, 3173, focus_point);

				if (unit->unit.left_eye_node >= 0 && unit->unit.left_eye_node < total_matrices
					&& (!adjustable_nodes || adjustable_nodes->test(unit->unit.left_eye_node)))
				{
					aim_eye_matrix_at_world_point(focus_point, &node_matrices[unit->unit.left_eye_node], &marker.matrix);
				}

				if (unit->unit.right_eye_node >= 0 && unit->unit.right_eye_node < total_matrices
					&& (!adjustable_nodes || adjustable_nodes->test(unit->unit.right_eye_node)))
				{
					aim_eye_matrix_at_world_point(focus_point, &node_matrices[unit->unit.right_eye_node], &marker.matrix);
				}
			}
		}
	}
}

#ifdef DEBUG
static void unit_animation_locate_auxilary_animations(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3201, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3202, unit)->object.animation_manager);

	if (animation_manager)
	{
		string_id weapon_up_aiming_screen_name = _string_id_invalid;
		string_id weapon_down_aiming_screen_name = _string_id_invalid;
		string_id state_name = animation_manager->get_state_name();
		string_id primary_weapon_class = animation_manager->get_weapon_class_name();
		string_id primary_weapon_type = animation_manager->get_weapon_type_name();
		string_id secondary_weapon_class = _string_id_dual;
		string_id secondary_weapon_type = unit_animation->cached_secondary_weapon_name;

		switch (state_name)
		{
		case _string_id_idle:
		case _string_id_turn_left:
		case _string_id_turn_right:
		case _string_id_airborne:
		case _string_id_land_soft:
		case _string_id_land_hard:
		case _string_id_leap_land:
		case _string_id_flying_front:
		case _string_id_flying_back:
		case _string_id_flying_left:
		case _string_id_flying_right:
		case _string_id_opening:
		case _string_id_closing:
			weapon_up_aiming_screen_name = _string_id_aim_still_up;
			weapon_down_aiming_screen_name = _string_id_aim_still_down;
			break;

		case _string_id_move_front:
		case _string_id_move_back:
		case _string_id_move_left:
		case _string_id_move_right:
		case _string_id_slide_front:
		case _string_id_slide_back:
		case _string_id_slide_left:
		case _string_id_slide_right:
		case _string_id_evade_left:
		case _string_id_evade_right:
		case _string_id_stunned_front:
		case _string_id_stunned_back:
		case _string_id_stunned_left:
		case _string_id_stunned_right:
			weapon_up_aiming_screen_name = _string_id_aim_move_up;
			weapon_down_aiming_screen_name = _string_id_aim_move_down;
			break;

		case _string_id_enter:
		case _string_id_exit:
			if (unit->object.parent_object_index == NONE)
			{
				weapon_up_aiming_screen_name = _string_id_aim_still_up;
				weapon_down_aiming_screen_name = _string_id_aim_still_down;
			}
			break;
		}

		unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_up] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, weapon_up_aiming_screen_name);
		unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_down] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, weapon_down_aiming_screen_name);
		unit_animation->auxilary_animation_ids[_unit_auxilary_animation_look] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, _string_id_look);

		if (primary_weapon_class == _string_id_dual)
		{
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_arm_offsets] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, _string_id_arm_offsets);
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_arm_offsets] = animation_manager->find_impulse_or_state_animation_id(secondary_weapon_class, secondary_weapon_type, _string_id_arm_offsets);
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, _string_id_grip);
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_grip] = animation_manager->find_impulse_or_state_animation_id(secondary_weapon_class, secondary_weapon_type, _string_id_grip);
		}
		else
		{
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_arm_offsets].clear();
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_arm_offsets].clear();
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, _string_id_grip);
			unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_grip] = animation_manager->find_impulse_or_state_animation_id(primary_weapon_class, primary_weapon_type, _string_id_grip);
		}

		unit_animation_locate_constant_overlay(unit_index);

		bool acceleration_screen_exists = false;

		for (long axis_index = 0; axis_index < k_total_acceleration_impulses; axis_index++)
		{
			unit_animation->acceleration_animation_ids[axis_index] = animation_manager->find_acceleration_axis_animation(axis_index);

			if (unit_animation->acceleration_animation_ids[axis_index].valid())
			{
				acceleration_screen_exists = true;
			}
		}

		unit_animation->flags.set(_unit_animation_showing_acceleration_bit, acceleration_screen_exists);
	}
}

static void unit_animation_update_impulses_on_mode_change(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3476, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3477, unit)->object.animation_manager);

	animation_manager->update_animation_channel_on_graph_change(&unit_animation->primary_impulse_channel, _string_id_current, _string_id_current);
	animation_manager->update_animation_channel_on_graph_change(&unit_animation->overlay_channel, _string_id_current, _string_id_current);
	animation_manager->update_animation_channel_on_graph_change(&unit_animation->secondary_impulse_channel, _string_id_dual, unit_animation->cached_secondary_weapon_name);
}

static real unit_animation_compute_interpolation_time(bool changed_weapon, bool changed_seat, long old_state, long new_state, real minimum_interpolation_time)
{
	real interpolation_time = k_standard_interpolation_time;

	if (new_state == _string_id_land_hard || new_state == _string_id_land_soft || new_state == _string_id_leap_land)
	{
		interpolation_time = k_standard_interpolation_time / 2.0f;
	}

	if (changed_seat || changed_weapon)
	{
		interpolation_time = k_standard_interpolation_time;
	}

	if (old_state == _string_id_idle
		&& (new_state == _string_id_move_front || new_state == _string_id_move_back || new_state == _string_id_move_left || new_state == _string_id_move_right))
	{
		interpolation_time = k_standard_interpolation_time;
	}

	if ((old_state == _string_id_move_front || old_state == _string_id_move_back || old_state == _string_id_move_left || old_state == _string_id_move_right)
		&& (new_state == _string_id_move_front || new_state == _string_id_move_back || new_state == _string_id_move_left || new_state == _string_id_move_right || new_state == _string_id_idle))
	{
		interpolation_time = k_standard_interpolation_time;
	}

	interpolation_time = MAX(interpolation_time, minimum_interpolation_time);

	return interpolation_time;
}

bool unit_animation_handle_graph_change(long unit_index)
{
	unit_stop_custom_animation(unit_index, _string_id_current);
	unit_animation_reset(unit_index);
	unit_animation_update_impulses_on_mode_change(unit_index);

	return true;
}
#endif

static void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix)
{
	match_assert(THIS_FILE, 3003, focus_point);
	match_assert(THIS_FILE, 3004, eye_matrix);

	real_vector3d eye_space_vector;
	real_matrix4x3 normalized_eye_matrix;
	real_matrix4x3 eye_rotation;
	static real k_yaw_angle_bounds = 30.0f * k_degrees_to_radians;
	static real k_pitch_angle_bounds = 15.0f * k_degrees_to_radians;

	match_assert(THIS_FILE, 3018, focus_point);
	match_assert(THIS_FILE, 3019, eye_matrix);
	match_assert(THIS_FILE, 3020, head_matrix);

	real eye_scale = eye_matrix->scale;
	real_euler_angles2d euler_angles;
	matrix4x3_from_point_and_vectors(&normalized_eye_matrix, &eye_matrix->position, &head_matrix->forward, &head_matrix->up);
	matrix4x3_inverse_transform_point(&normalized_eye_matrix, focus_point, (real_point3d *)&eye_space_vector);
	approximate_normalize3d(&eye_space_vector);
	euler_angles2d_from_vector3d(&euler_angles, &eye_space_vector);
	euler_angles.yaw = PIN(euler_angles.yaw, -k_yaw_angle_bounds, k_yaw_angle_bounds);
	euler_angles.pitch = PIN(euler_angles.pitch, -k_pitch_angle_bounds, k_pitch_angle_bounds);
	matrix4x3_rotation_from_angles(&eye_rotation, euler_angles.yaw, euler_angles.pitch, 0.0f);
	matrix4x3_multiply(&normalized_eye_matrix, &eye_rotation, eye_matrix);
	eye_matrix->scale = eye_scale;
}

void append_animation_name(char const *prefix, char const *suffix, char *debug_string, int string_size, c_model_animation_graph const *graph, c_animation_id animation_id)
{
	if (animation_id.valid())
	{
		c_model_animation const *animation = graph->get_animation(animation_id);

		csnzappendf(debug_string, string_size, "%s= %s %s", prefix, animation->get_name(), suffix);
	}
	else
	{
		csnzappendf(debug_string, string_size, "%s= <none> %s", prefix, suffix);
	}
}

void unit_animation_render_debug(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3600, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3601, unit)->object.animation_manager);
	long const k_max_string_size = 512;
	char tempstring[k_max_string_size];
	c_model_animation_graph const *animation_graph;
	real lower_weapon_ratio;
	real_point3d head_point;

	if (!animation_manager->get_animation_channel()->valid())
	{
		unit_render_debug_indicator(unit_index, global_real_argb_yellow);
	}

	csstrnzcpy(tempstring, "", k_max_string_size);
	animation_manager->append_debug_string(tempstring, k_max_string_size);
	unit_animation->primary_impulse_channel.append_debug_string("over", "\r\n", tempstring, k_max_string_size);
	unit_animation->secondary_impulse_channel.append_debug_string("l over", "\r\n", tempstring, k_max_string_size);
	unit_animation->overlay_channel.append_debug_string("aux", "\r\n", tempstring, k_max_string_size);

	animation_graph = animation_manager->get_graph();
	append_animation_name("look", "\r\n", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_look]);

	lower_weapon_ratio = unit_animation->lower_weapon_interpolator.enabled() ? unit_animation->lower_weapon_interpolator.get_ratio() : 0.0f;
	append_animation_name("aim up", "", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_up]);
	csnzappendf(tempstring, k_max_string_size, " (%.02f) \r\n", 1.0f - lower_weapon_ratio);
	append_animation_name("aim down", "", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_aim_weapon_down]);
	csnzappendf(tempstring, k_max_string_size, " (%.02f) \r\n", lower_weapon_ratio);

	append_animation_name("weapon_offset", "\r\n", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_arm_offsets]);
	append_animation_name("l weapon_offset", "\r\n", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_arm_offsets]);
	append_animation_name("weapon_grip", "\r\n", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_primary_grip]);
	append_animation_name("l weapon_grip", "\r\n", tempstring, k_max_string_size, animation_graph, unit_animation->auxilary_animation_ids[_unit_auxilary_animation_secondary_grip]);

	if (unit_animation->flags.test(_unit_animation_showing_acceleration_bit))
	{
		csnzappendf(tempstring, k_max_string_size, "accel= i:%.04f  j:%.04f  k:%.04f \r\n",
			unit->unit.seat_acceleration.i,
			unit->unit.seat_acceleration.j,
			unit->unit.seat_acceleration.k);
	}

	if (unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		vehicle_render_debug_animation_channels(unit_index, tempstring, k_max_string_size);
	}

	if (animation_manager->get_animation_channel()->valid() && animation_manager->paused())
	{
		csnzappendf(tempstring, k_max_string_size, "(NOT ANIMATING)\n");
	}

	unit_get_head_position(unit_index, &head_point);
	render_debug_string_at_point(&head_point, tempstring, global_real_argb_green);
}

void unit_animation_set_forced_seat(string_id seat_id)
{
	debug_unit_animation_forced_seat = seat_id;
}

static void reset_interpolators(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3692, unit)->unit.animation_storage);

	unit_animation->weapon_ik_interpolator.disable();
	unit_animation->mode_ik_interpolator.disable();
	unit_animation->lower_weapon_interpolator.disable();
	unit_animation->look_screen_interpolator.disable();
	unit_animation->aim_screen_interpolator.disable();

	unit_animation->weapon_ik_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->mode_ik_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->lower_weapon_interpolator.set_interpolation_type(k_heavy_ease_in_out_interpolation);
	unit_animation->look_screen_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->aim_screen_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
}

static bool update_interpolators(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3713, unit)->unit.animation_storage);
	bool awake = false;

	awake |= unit_animation->weapon_ik_interpolator.update();
	awake |= unit_animation->mode_ik_interpolator.update();
	awake |= unit_animation->lower_weapon_interpolator.update();
	awake |= unit_animation->look_screen_interpolator.update();
	awake |= unit_animation->aim_screen_interpolator.update();

	return awake;
}

static void process_weapon_ik(long unit_index, long weapon_index, long node_matrices_count, real_matrix4x3 *node_matrices)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3807, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3808, unit)->object.animation_manager);

	if (animation_manager->valid() && weapon_index != NONE && unit_animation->weapon_ik_interpolator.enabled())
	{
		real ratio = unit_animation->weapon_ik_interpolator.get_ratio();

		if (!realcmp(ratio, 0.0f))
		{
			ik_point_iterator iterator;

			process_all_ik_points(unit_index, weapon_index, true, ratio, animation_manager, &iterator, node_matrices_count, node_matrices);
		}
	}
}

static void process_all_ik_points(long hand_object_index, long grip_object_index, bool process_weapon_ik, real scale, c_animation_manager *animation_manager, ik_point_iterator *iterator, long node_matrix_count, real_matrix4x3 *node_matrices)
{
	if (hand_object_index != NONE && grip_object_index != NONE && scale > 0.0f && animation_manager->get_total_graph_nodes())
	{
		object_datum *hand_object = object_get(hand_object_index);
		object_definition *hand_object_definition = object_definition_get(hand_object->definition_index);
		s_model_definition *hand_model = model_definition_get(hand_object_definition->object.model.index);
		long total_nodes = animation_manager->get_total_graph_nodes();
		unsigned long ik_node_flags[BIT_VECTOR_SIZE_IN_LONGS(k_max_nodes_per_animation)];
		bool keep_searching = true;

		csmemset(ik_node_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));

		while (keep_searching)
		{
			if (process_weapon_ik)
			{
				keep_searching = animation_manager->find_next_weapon_ik_point(iterator);
			}
			else
			{
				keep_searching = animation_manager->find_next_mode_ik_point(iterator);
			}

			if (keep_searching
				&& iterator->attach_to_marker_name != _string_id_invalid
				&& iterator->attach_to_marker_name != _string_id_empty_string
				&& iterator->marker_name != _string_id_invalid
				&& iterator->marker_name != _string_id_empty_string)
			{
				object_marker hand_marker;
				object_marker grip_marker;

				if (object_get_markers_by_string_id(hand_object_index, iterator->marker_name, &hand_marker, 1)
					&& !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3775, ik_node_flags), hand_marker.node_index))
				{
					if (object_get_markers_by_string_id(grip_object_index, iterator->attach_to_marker_name, &grip_marker, 1))
					{
						render_model_apply_two_bone_ik(hand_model->render_model.index, hand_marker.node_index, &hand_marker.node_matrix, &grip_marker.matrix, scale, node_matrix_count, node_matrices);
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3790, ik_node_flags), hand_marker.node_index, true);
					}
				}
			}
		}
	}
}

static void process_mode_ik(long unit_index, long parent_object_index, long node_matrices_count, real_matrix4x3 *node_matrices)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3842, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3843, unit)->object.animation_manager);

	if (animation_manager->valid() && parent_object_index != NONE && unit_animation->mode_ik_interpolator.enabled())
	{
		real ratio = unit_animation->mode_ik_interpolator.get_ratio();

		if (!realcmp(ratio, 0.0f))
		{
			ik_point_iterator iterator;

			process_all_ik_points(unit_index, parent_object_index, false, ratio, animation_manager, &iterator, node_matrices_count, node_matrices);
		}
	}
}

void unit_animation_raise_weapon(long unit_index, real interpolation_time)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3877, unit)->unit.animation_storage);

		unit_animation->lower_weapon_interpolator.set_status(false, interpolation_time);
	}
}

void unit_animation_lower_weapon(long unit_index, real interpolation_time)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3890, unit)->unit.animation_storage);

		unit_animation->lower_weapon_interpolator.set_status(true, interpolation_time);
	}
}

bool unit_animation_weapon_raised(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3900, unit)->unit.animation_storage);

	return !unit_animation->lower_weapon_interpolator.enabled()
		|| (unit_animation->lower_weapon_interpolator.interpolating_off() && unit_animation->lower_weapon_interpolator.finished());
}

bool unit_animation_weapon_lowered(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3911, unit)->unit.animation_storage);

	return unit_animation->lower_weapon_interpolator.interpolating_on() && unit_animation->lower_weapon_interpolator.finished();
}

real unit_animation_weapon_height(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3921, unit)->unit.animation_storage);

	return unit_animation->lower_weapon_interpolator.get_ratio();
}

bool unit_animation_is_active(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3930, unit)->object.animation_manager);

	return animation_manager && animation_manager->valid() && !animation_manager->paused() && !animation_manager->state_channel_paused();
}

bool unit_animation_start_action(long unit_index, string_id action_name, e_unit_weapon_config weapon_config, real interpolation_time, c_animation_channel const **animation_channel_reference)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3947, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3948, unit)->object.animation_manager);
	c_animation_channel *animation_channel = weapon_config == k_unit_animation_secondary_weapon_only ? &unit_animation->secondary_impulse_channel : &unit_animation->primary_impulse_channel;
	bool result = false;
	string_id weapon_class = _string_id_current;
	string_id weapon_type = _string_id_current;

	if (weapon_config == k_unit_animation_dual_weapon_only || weapon_config == k_unit_animation_secondary_weapon_only)
	{
		weapon_class = _string_id_dual;
		weapon_type = unit_animation->cached_secondary_weapon_name;
	}
	else if (weapon_config == k_unit_animation_primary_weapon_only && animation_manager->get_weapon_class_name() == _string_id_dual)
	{
		weapon_class = unit_animation->cached_primary_weapon_class;
		weapon_type = _string_id_current;
	}

	bool old_animation_allows_interpolation = animation_channel->animation_allows_interpolation_out();

	if (animation_manager->setup_animation_channel_by_parallel_impulse(animation_channel, weapon_class, weapon_type, action_name, k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit)))
	{
		if (interpolation_time > 0.0f && old_animation_allows_interpolation && animation_channel->animation_allows_interpolation_in())
		{
			object_start_interpolation(unit_index, interpolation_time);
		}

		if (animation_channel_reference)
		{
			*animation_channel_reference = animation_channel;
		}

		result = true;
	}

	if (!result)
	{
		string_id current_seat;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state) && current_state == action_name)
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3995, unit)->object.animation_manager);

			if (animation_channel_reference)
			{
				*animation_channel_reference = animation_manager->get_animation_channel();
			}

			result = true;
		}

		if (!result && unit_animation_set_seat_and_state(unit_index, _string_id_current, action_name, interpolation_time, 0))
		{
			if (animation_channel_reference)
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4014, unit)->object.animation_manager);

				*animation_channel_reference = animation_manager->get_animation_channel();
			}

			result = true;
		}
	}

	return result;
}

bool unit_animation_is_running_action(long unit_index, string_id action_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4031, unit)->unit.animation_storage);
	bool result = false;

	if (unit_animation->primary_impulse_channel.get_impulse_name() == action_name)
	{
		result = true;
	}
	else if (unit_animation->secondary_impulse_channel.get_impulse_name() == action_name)
	{
		result = true;
	}
	else
	{
		string_id current_seat;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state) && current_state == action_name)
		{
			result = true;
		}
	}

	return result;
}

bool unit_animation_stop_action(long unit_index, string_id action_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4062, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	bool result = false;

	if (animation_channel->get_impulse_name() == action_name)
	{
		animation_channel->reset();
		object_start_interpolation(unit_index, k_standard_interpolation_time);
		result = true;
	}

	if (!result)
	{
		animation_channel = &unit_animation->secondary_impulse_channel;

		if (animation_channel->get_impulse_name() == action_name)
		{
			animation_channel->reset();
			object_start_interpolation(unit_index, k_standard_interpolation_time);
			result = true;
		}
	}

	if (!result)
	{
		string_id current_seat;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state) && current_state == action_name)
		{
			unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_default, 0.0f, 0);
			result = true;
		}
	}

	return result;
}

void unit_animation_stop_parallel_impulses(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4108, unit)->unit.animation_storage);

	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
}

bool unit_animation_validate_animation(long unit_index, long animation_name, long mode_name, e_unit_weapon_config weapon_config)
{
	bool result = false;

	if (unit_animation_validate_parallel_impulse(unit_index, animation_name, weapon_config))
	{
		result = true;
	}
	else if (unit_animation_validate_state(unit_index, animation_name, weapon_config))
	{
		result = true;
	}

	return result;
}

bool unit_animation_validate_state(long unit_index, long state_name, e_unit_weapon_config weapon_config)
{
	bool valid = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4148, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4149, unit)->object.animation_manager);
	string_id weapon_class = _string_id_current;
	string_id weapon_type = _string_id_current;

	if (weapon_config == k_unit_animation_dual_weapon_only || weapon_config == k_unit_animation_secondary_weapon_only)
	{
		weapon_class = _string_id_dual;
		weapon_type = unit_animation->cached_secondary_weapon_name;
	}
	else if (weapon_config == k_unit_animation_primary_weapon_only && animation_manager->get_weapon_class_name() == _string_id_dual)
	{
		weapon_class = unit_animation->cached_primary_weapon_class;
		weapon_type = _string_id_current;
	}

	valid = animation_manager->validate_state(weapon_class, weapon_type, (string_id)state_name);

	return valid;
}

bool unit_animation_validate_parallel_impulse(long unit_index, long impulse_name, e_unit_weapon_config weapon_config)
{
	bool valid = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4180, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4181, unit)->object.animation_manager);
	c_animation_channel temp_player;
	string_id weapon_class = _string_id_current;
	string_id weapon_type = _string_id_current;

	if (weapon_config == k_unit_animation_dual_weapon_only || weapon_config == k_unit_animation_secondary_weapon_only)
	{
		weapon_class = _string_id_dual;
		weapon_type = unit_animation->cached_secondary_weapon_name;
	}
	else if (weapon_config == k_unit_animation_primary_weapon_only && animation_manager->get_weapon_class_name() == _string_id_dual)
	{
		weapon_class = unit_animation->cached_primary_weapon_class;
		weapon_type = _string_id_current;
	}

	valid = animation_manager->setup_animation_channel_by_parallel_impulse(&temp_player, weapon_class, weapon_type, (string_id)impulse_name, 0);

	return valid;
}

static void unit_animation_locate_constant_overlay(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4208, unit)->object.animation_manager);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4209, unit)->unit.animation_storage);
	bool success = animation_manager->setup_animation_channel_by_parallel_impulse(&unit_animation->overlay_channel, _string_id_current, _string_id_current, _string_id_constant_overlay, k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit));

	if (success)
	{
		unit_animation->flags.set(_unit_animation_playing_soft_ping_bit, false);
	}
}

void unit_jump_to_end_of_current_state_animation(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4228, unit)->object.animation_manager);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4229, unit)->unit.animation_storage);

	animation_manager->go_to_end_of_state_animation();
	reset_interpolators(unit_index);
	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
	unit_animation->overlay_channel.reset();

	for (long i = 0; i < k_unit_auxilary_animation_count; i++)
	{
		unit_animation->auxilary_animation_ids[i].clear();
	}
}

static void unit_animation_report_missing_animation(long unit_index, string_id desired_seat, string_id desired_weapon_class, string_id desired_weapon_type, string_id desired_state)
{
	if (unit_animation_report_missing_animations)
	{
		unit_datum const *unit = unit_get(unit_index);

		if (!TEST_MASK(FLAG(unit->object.object_identifier.get_type()), _object_mask_vehicle) || desired_state != _string_id_idle)
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4262, unit)->object.animation_manager);

			if (!animation_manager->awaiting_transition())
			{
				string_id requested_seat = desired_seat == _string_id_current ? animation_manager->get_mode_name() : desired_seat;
				string_id requested_weapon_class = desired_weapon_class == _string_id_current ? animation_manager->get_weapon_class_name() : desired_weapon_class;
				string_id requested_weapon_type = desired_weapon_type == _string_id_current ? animation_manager->get_weapon_type_name() : desired_weapon_type;
				string_id requested_state = desired_state == _string_id_current ? animation_manager->get_state_name() : desired_state;

				error(_error_category_animation, _error_silent, "unit %s animation %s:%s:%s:%s failed",
					tag_name_strip_path(tag_get_name(unit->definition_index)),
					string_id_get_string_const(requested_seat),
					string_id_get_string_const(requested_weapon_class),
					string_id_get_string_const(requested_weapon_type),
					string_id_get_string_const(requested_state));
			}
		}
	}
}

bool unit_animation_allows_gunner_control(long unit_index)
{
	bool result = true;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4302, unit)->object.animation_manager);
		string_id state_name = animation_manager->get_state_name();

		if (!animation_manager->state_channel_finished())
		{
			if (state_name == _string_id_opening && unit_animation_get_primary_key_frame_status(unit_index) != _unit_animation_key_frame_status_future)
			{
				result = false;
			}

			if (state_name == _string_id_closing && unit_animation_get_primary_key_frame_status(unit_index) != _unit_animation_key_frame_status_past)
			{
				result = false;
			}
		}
	}

	return result;
}
