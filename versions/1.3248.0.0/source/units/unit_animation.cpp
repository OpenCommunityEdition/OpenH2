#include "mcc/vista.h"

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

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_animation.cpp"

#define k_minimum_blend_ratio 0.0001f
#define k_maximum_blend_ratio 0.9999f

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- prototypes */

e_unit_animation_key_frame_status unit_animation_get_key_frame_status(long unit_index, bool primary);

bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag);
void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix);
void unit_animation_locate_constant_overlay(long unit_index);
__declspec(noinline) void reset_interpolators(long unit_index);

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

void unit_animation_restore_graph(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 242, unit);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 244, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 246, unit)->object.animation_manager);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 248, unit_definition);
	long default_animation_graph_index = model_get_animation_graph_index(unit_definition->object.model.index);

	match_assert(THIS_FILE, 253, !TEST_FLAG(unit_animation->flags, _unit_animation_custom_bit));

	if (!animation_manager->compare_graph_indices(default_animation_graph_index))
	{
		animation_manager->reset_graph(default_animation_graph_index, unit_definition->object.model.index, true);
		animation_manager->reset_weapon();
		unit_animation_reset(unit_index);
	}
}

void unit_animation_reset(long unit_index);

bool unit_animation_test_seat_and_state(long unit_index, string_id seat_name, string_id state_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 329, unit)->object.animation_manager);

	return animation_manager->find_goal(seat_name, _string_id_current, _string_id_current, state_name, 0);
}

bool unit_animation_set_seat_weapons_and_state(long unit_index, string_id new_seat, string_id new_weapon_class, string_id new_weapon_type, string_id new_state, real minimum_interpolation_time, long animation_flags, bool force_interpolation);

bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, real minimum_interpolation_time, long animation_flags)
{
	return unit_animation_set_seat_weapons_and_state(unit_index, new_seat, _string_id_current, _string_id_current, new_state, minimum_interpolation_time, animation_flags, false);
}

real unit_animation_get_animation_time(long unit_index, real *animation_duration)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 548, unit)->object.animation_manager);

	if (animation_duration)
	{
		*animation_duration = animation_manager->get_state_animation_duration();
	}

	return animation_manager->get_state_animation_time();
}

real unit_animation_get_primary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 612, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_primary_key_time();
}

real unit_animation_get_secondary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 622, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_secondary_key_time();
}

string_id unit_animation_get_action_name(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 677, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	string_id current_action_name = _string_id_invalid;

	if (animation_channel->valid())
	{
		current_action_name = animation_channel->get_impulse_name();
	}

	return current_action_name;
}

bool unit_animation_build_root_matrix_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, bool use_default_weapon_class, long search_flags, real_matrix4x3 *matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 724, unit)->object.animation_manager);
	c_animation_id animation_id;
	bool success = false;

	match_assert(THIS_FILE, 728, matrix);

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
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 765, unit)->object.animation_manager);
	c_animation_id animation_id;
	c_model_animation const *animation = NULL;

	match_assert(THIS_FILE, 769, keyframe_tick_count);
	match_assert(THIS_FILE, 770, keyframe_range);
	match_assert(THIS_FILE, 771, end_tick_count);
	match_assert(THIS_FILE, 772, end_range);

	animation_id = animation_manager->find_goal_animation_id(seat_name, _string_id_current, _string_id_current, state_name, FLAG(_allow_weapon_change_bit));

	if (animation_id.valid())
	{
		animation = animation_manager->get_animation(animation_id);
	}
	else
	{
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 783, unit)->unit.animation_storage);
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
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 828, unit)->object.animation_manager);
	c_animation_id result_id = animation_manager->find_goal_animation_id(seat_name, weapon_class_name, weapon_type_name, _string_id_idle, FLAG(_allow_default_state_bit));

	return result_id.valid();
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
				s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1148, unit)->unit.animation_storage);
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
					match_assert(THIS_FILE, 1175, new_animation);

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

bool unit_animation_action_loops(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1666, unit)->unit.animation_storage);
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

bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1926, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1927, unit)->object.animation_manager);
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

void unit_animation_preprocess_root_node_matrix(long unit_index, real_matrix4x3 *node_matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3007, unit)->unit.animation_storage);

	match_assert(THIS_FILE, 3009, node_matrix);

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

void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix)
{
	match_assert(THIS_FILE, 3031, focus_point);
	match_assert(THIS_FILE, 3032, eye_matrix);

	real_vector3d eye_space_vector;
	real_matrix4x3 normalized_eye_matrix;
	real_matrix4x3 eye_rotation;
	static real k_yaw_angle_bounds = 30.0f * k_degrees_to_radians;
	static real k_pitch_angle_bounds = 15.0f * k_degrees_to_radians;

	match_assert(THIS_FILE, 3046, focus_point);
	match_assert(THIS_FILE, 3047, eye_matrix);
	match_assert(THIS_FILE, 3048, head_matrix);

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

void reset_interpolators(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3730, unit)->unit.animation_storage);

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

void unit_animation_raise_weapon(long unit_index, real interpolation_time)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3915, unit)->unit.animation_storage);

		unit_animation->lower_weapon_interpolator.set_status(false, interpolation_time);
	}
}

bool unit_animation_weapon_raised(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3938, unit)->unit.animation_storage);

	return !unit_animation->lower_weapon_interpolator.enabled()
		|| (unit_animation->lower_weapon_interpolator.interpolating_off() && unit_animation->lower_weapon_interpolator.finished());
}

void unit_animation_locate_auxilary_animations(long unit_index);
extern real const k_short_interpolation_time;

real unit_animation_compute_interpolation_time(bool changed_weapon, bool changed_seat, long old_state, long new_state, real minimum_interpolation_time)
{
	real interpolation_time = k_standard_interpolation_time;

	if (new_state == _string_id_land_hard || new_state == _string_id_land_soft || new_state == _string_id_leap_land)
	{
		interpolation_time = k_short_interpolation_time;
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


bool unit_animation_test_seat_and_impulse(long unit_index, string_id seat_name, string_id impulse_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 340, unit)->object.animation_manager);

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

bool unit_animation_is_running_action_overlay(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 633, unit)->unit.animation_storage);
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
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 659, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->overlay_channel;
	bool is_running_overlay = false;

	if (animation_channel->valid() && animation_channel->playing() && unit_animation->flags.test(_unit_animation_playing_soft_ping_bit))
	{
		is_running_overlay = true;
	}

	return is_running_overlay;
}

bool unit_animation_set_animation_time(long unit_index, real animation_time, bool time_from_end)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 696, unit)->object.animation_manager);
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

bool unit_animation_set_weapon(long unit_index, string_id weapon_class_name, string_id weapon_type_name, bool primary_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 842, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 843, unit)->object.animation_manager);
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

bool unit_animation_eye_tracking_in_progress(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 3152, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 3154, unit_definition);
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
	match_assert(THIS_FILE, 3183, node_matrices);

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
				match_assert_valid_real_point3d(THIS_FILE, 3211, focus_point);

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

void unit_animation_stop_parallel_impulses(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4146, unit)->unit.animation_storage);

	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
}

void unit_jump_to_end_of_current_state_animation(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4266, unit)->object.animation_manager);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4267, unit)->unit.animation_storage);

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

e_unit_animation_key_frame_status unit_animation_get_primary_key_frame_status(long unit_index);


bool unit_animation_test_seat(long unit_index, string_id seat_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 318, unit)->object.animation_manager);

	return animation_manager->validate_mode(seat_name);
}

string_id unit_animation_get_state(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 503, unit)->object.animation_manager);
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
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 521, unit)->object.animation_manager);
	bool success = false;

	match_assert(THIS_FILE, 524, current_seat);
	match_assert(THIS_FILE, 525, current_state);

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

bool unit_animation_allows_weapon_ik(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1769, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1770, unit)->object.animation_manager);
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

bool unit_animation_start_action(long unit_index, string_id action_name, e_unit_weapon_config weapon_config, real interpolation_time, c_animation_channel const **animation_channel_reference)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3985, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3986, unit)->object.animation_manager);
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
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4033, unit)->object.animation_manager);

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
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4052, unit)->object.animation_manager);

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
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4069, unit)->unit.animation_storage);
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

bool unit_animation_allows_gunner_control(long unit_index)
{
	bool result = true;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4340, unit)->object.animation_manager);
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

e_unit_animation_key_frame_status unit_animation_get_primary_key_frame_status(long unit_index)
{
	return unit_animation_get_key_frame_status(unit_index, true);
}

e_unit_animation_key_frame_status unit_animation_get_key_frame_status(long unit_index, bool primary)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 561, unit)->object.animation_manager);
	e_unit_animation_key_frame_status status = _unit_animation_key_frame_status_none;

	if (animation_manager->valid())
	{
		c_model_animation const *animation = animation_manager->get_current_state_animation();
		long key_frame_index;

		match_assert(THIS_FILE, 569, animation);

		key_frame_index = primary ? animation->get_primary_key_frame_index() : animation->get_secondary_key_frame_index();

		if (key_frame_index == NONE)
		{
			status = _unit_animation_key_frame_status_none;
		}
		else
		{
			real animation_time = animation_manager->get_state_animation_time();
			real frame = animation_time * k_animation_frames_per_second;
			long frame_index = frame >= 0.0f ? (long)(frame + 0.5f) : (long)(frame - 0.5f);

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

bool unit_animation_state_interruptable(long unit_index, long new_state, bool urgent)
{
	bool interruptable = true;
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1218, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1219, unit)->object.animation_manager);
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
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1506, unit)->unit.animation_storage);
	c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1508, unit)->object.animation_manager);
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

bool unit_animation_state_loops(long unit_index)
{
	bool loops = true;
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1688, unit)->object.animation_manager);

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

void unit_animation_locate_auxilary_animations(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3239, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3240, unit)->object.animation_manager);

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

void unit_animation_render_debug(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3638, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3639, unit)->object.animation_manager);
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

void process_all_ik_points(long hand_object_index, long grip_object_index, bool process_weapon_ik, real scale, c_animation_manager *animation_manager, ik_point_iterator *iterator, long node_matrix_count, real_matrix4x3 *node_matrices)
{
	if (hand_object_index != NONE && grip_object_index != NONE && scale > 0.0f && animation_manager->get_total_graph_nodes())
	{
		object_datum *hand_object = object_get(hand_object_index);
		object_definition *hand_object_definition = object_definition_get(hand_object->definition_index);
		s_model_definition *hand_model = model_definition_get(hand_object_definition->object.model.index);
		long total_nodes = animation_manager->get_total_graph_nodes();
		unsigned long ik_node_flags[BIT_VECTOR_SIZE_IN_LONGS(k_max_nodes_per_animation)];
		bool keep_searching = true;

		memset(ik_node_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));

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

void unit_animation_locate_constant_overlay(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4246, unit)->object.animation_manager);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4247, unit)->unit.animation_storage);
	bool success = animation_manager->setup_animation_channel_by_parallel_impulse(&unit_animation->overlay_channel, _string_id_current, _string_id_current, _string_id_constant_overlay, k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit));

	if (success)
	{
		unit_animation->flags.set(_unit_animation_playing_soft_ping_bit, false);
	}
}

void unit_animation_stop_animations(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 213, unit)->unit.animation_storage);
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

void unit_animation_lower_weapon(long unit_index, real interpolation_time)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3928, unit)->unit.animation_storage);

		unit_animation->lower_weapon_interpolator.set_status(true, interpolation_time);
	}
}

bool unit_animation_weapon_lowered(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3949, unit)->unit.animation_storage);

	return unit_animation->lower_weapon_interpolator.interpolating_on() && unit_animation->lower_weapon_interpolator.finished();
}

real unit_animation_weapon_height(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3959, unit)->unit.animation_storage);

	return unit_animation->lower_weapon_interpolator.get_ratio();
}

bool unit_animation_is_active(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3968, unit)->object.animation_manager);

	return animation_manager && animation_manager->valid() && !animation_manager->paused() && !animation_manager->state_channel_paused();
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
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4186, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4187, unit)->object.animation_manager);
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
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4218, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4219, unit)->object.animation_manager);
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
