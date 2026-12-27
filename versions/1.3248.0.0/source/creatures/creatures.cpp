#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_creatures.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_utilities.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_constants.h"
#include "render/render_debug.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/units.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\creatures\\creatures.cpp"

static real const k_creature_attached_damage_interval = 0.2f;
static real const k_creature_impact_search_distance = 0.1f;
static real const k_creature_impact_bounce_restitution = 0.7f;
static real const k_creature_impact_bounce_minimum_velocity = 0.4f;
static real const k_creature_landing_time = 0.15f;
static real const k_creature_airborne_time = 0.15f;
static real const k_creature_climbing_time_scale = 3.0f;

enum
{
	k_creature_impact_collision_flags = FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_bipeds_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_front_facing_surfaces_bit)
		| FLAG(_collision_test_back_facing_surfaces_bit)
};

/* ---------- types */

struct s_creature_animation_control
{
	string_id mode_name;
	string_id state_name;
	bool movement_state;
	bool action_initiated;
	bool action_looping;
	bool action_finished;
};

/* ---------- prototypes */

bool creature_animation_set_mode_and_state(long creature_index, string_id new_mode, string_id new_state, real interpolation_time, long state_change_flags);
void creature_update_turning(long creature_index);
static real creature_animation_compute_interpolation_time(bool mode_different, long previous_state, long new_state, real minimum_time);
#ifdef DEBUG
void creature_verify_vectors(long creature_index, char const *description);
#else
#define creature_verify_vectors(creature_index, description) ((void)0)
#endif
bool creature_vectors_are_valid(long creature_index);

/* ---------- code */

bool creature_move_update_airborne(long creature_index)
{
	return true;
}

bool creature_move_update_jumping(long creature_index)
{
	bool jumped = false;
	creature_datum *creature = creature_get(creature_index);

	if (TEST_BIT(creature->creature.control_data.control_flags, _creature_control_action_jump_bit)
		&& !creature->creature.flags.test(_creature_airborne_bit)
		&& creature->creature.ai_state_type != NONE)
	{
		real_vector3d translational_velocity;

		if (ai_creature_aim_jump(creature_index, &translational_velocity))
		{
			object_set_velocities(creature_index, &translational_velocity, NULL);
			jumped = true;
		}
	}

	return jumped;
}

void creature_move(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	if (creature->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, creature->object.havok_component_index, c_havok_component);
		creature_definition *creature_definition = creature_definition_get(creature->definition_index);
		long ultimate_parent_index = object_get_ultimate_parent(creature_index);
		object_datum *ultimate_parent_object = object_get(ultimate_parent_index);
		s_character_physics_move_input_datum physics_input;
		real_point3d position;
		bool jumped;

		if (!ultimate_parent_object->object.physics_flags.test(_object_at_rest_bit) && scenario_kill_trigger_volume_test_object(creature_index))
		{
			creature->object.damage_flags.set(_object_die_act_of_god_bit, true);
		}

		object_get_origin(creature_index, &position);
		creature_move_update_airborne(creature_index);
		jumped = creature_move_update_jumping(creature_index);

		if (havok_component->is_active() || jumped || !creature->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			s_character_physics_move_output_datum physics_output;

			character_physics_move_input_datum_initialize(
				&physics_input,
				&creature->creature.physics,
				&creature_definition->creature.physics,
				creature->object.havok_component_index,
				creature->object.physics_flags.test(_object_in_local_physics_bit) || creature->object.physics_flags.test(_object_was_in_local_physics_bit) ? creature->object.local_physics_space_object_index : NONE,
				creature->object.physics_flags.test(_object_at_rest_bit),
				creature->creature.flags.test(_creature_airborne_bit),
				false,
				false,
				jumped,
				&position,
				&creature->object.forward,
				&creature->creature.control_data.throttle);

			if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
			{
				character_physics_move_input_datum_initialize_flying(&physics_input, &creature->creature.physics);
			}
			else
			{
				character_physics_move_input_datum_initialize_ground(&physics_input, &creature->creature.physics);
			}

			creature->creature.physics.move(&physics_output, &physics_input);

			if (TEST_BIT(physics_output.flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit))
			{
				creature->creature.airborne_ticks = MIN(creature->creature.airborne_ticks + 1, UNSIGNED_CHAR_MAX - 1);
				creature->creature.ground_ticks = 0;
			}
			else
			{
				creature->creature.airborne_ticks = 0;
				creature->creature.ground_ticks = MIN(creature->creature.ground_ticks + 1, UNSIGNED_CHAR_MAX - 1);
			}

			creature->creature.flags.set(_creature_slipping_bit, TEST_BIT(physics_output.flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit));
			creature->creature.flags.set(_creature_no_contact_with_ground_bit, TEST_BIT(physics_output.flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit));

			if (creature->creature.flags.test(_creature_airborne_bit))
			{
				real landing_time = k_creature_landing_time * (creature_definition->creature.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit) ? k_creature_climbing_time_scale : 1.0f);

				if (game_ticks_to_seconds(creature->creature.ground_ticks) > landing_time)
				{
					creature->creature.flags.set(_creature_airborne_bit, false);
				}
			}
			else
			{
				real airborne_time = k_creature_airborne_time * (creature_definition->creature.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit) ? k_creature_climbing_time_scale : 1.0f);

				if (jumped || game_ticks_to_seconds(creature->creature.airborne_ticks) > airborne_time)
				{
					creature->creature.flags.set(_creature_airborne_bit, true);
				}
			}
		}
	}
}

void creature_get_head_position(long creature_index, real_point3d *head_position)
{
	object_marker head_marker;

	if (object_get_markers_by_string_id(creature_index, _string_id_head, &head_marker, 1) > 0)
	{
		*head_position = head_marker.matrix.position;
	}
	else
	{
		creature_datum *creature = creature_get(creature_index);

		*head_position = creature->object.bounding_sphere_center;
	}
}

void creature_get_facing_vector(long creature_index, real_vector3d *facing_vector)
{
	object_get_orientation(creature_index, facing_vector, NULL);
}

bool creature_is_busy(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	return creature->creature.flags.test(_creature_action_playing_bit);
}

void creature_control(long creature_index, s_creature_control_data const *data)
{
	creature_datum *creature = creature_get(creature_index);

	match_assert(THIS_FILE, 574, data);

	creature_control_verify(data);
	creature->creature.control_data = *data;
}

void creature_control_verify(s_creature_control_data const *data)
{
	match_assert(THIS_FILE, 599, data);
	match_assert(THIS_FILE, 601, VALID_BITS(data->control_flags, k_creature_control_flags_count));
	match_assert(THIS_FILE, 602, data->turning_speed>=0 && data->turning_speed<k_creature_turning_speeds_count);
	match_assert_valid_real_vector3d(THIS_FILE, 603, &data->throttle);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 604, &data->forward, &data->up);
}

void creature_set_actively_controlled(long creature_index, bool actively_controlled)
{
	creature_datum *creature = creature_get(creature_index);

	if (creature->object.damage_flags.test(_object_dead_bit))
	{
		actively_controlled = false;
	}
	creature->creature.flags.set(_creature_actively_controlled_bit, actively_controlled);
}

void creature_effected_by_shape_phantom_this_tick(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	creature->creature.flags.set(_creature_effected_by_phantom_this_tick_bit, true);
}

bool creature_animation_set_mode_and_state(long creature_index, string_id new_mode, string_id new_state, real interpolation_time, long state_change_flags)
{
	creature_datum *creature = creature_get(creature_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(creature_index, creature, &match_assert_return(THIS_FILE, 946, creature)->object.animation_manager);
	string_id previous_mode = animation_manager->get_mode_name();
	string_id previous_state = animation_manager->get_state_name();
	bool success = false;

	match_assert(THIS_FILE, 952, new_mode != _string_id_invalid);
	match_assert(THIS_FILE, 953, new_mode != _string_id_empty_string);
	match_assert(THIS_FILE, 954, new_state != _string_id_invalid);
	match_assert(THIS_FILE, 955, new_state != _string_id_empty_string);

	if (new_mode == _string_id_current && new_state == _string_id_current)
	{
		success = true;
	}
	else
	{
		success = animation_manager->set_goal(new_mode, _string_id_current, _string_id_current, new_state, state_change_flags, k_animation_playback_default_flags);
	}

	if (success)
	{
		bool mode_different = previous_mode != new_mode && new_mode != _string_id_current;
		bool state_different = previous_state != new_state && new_state != _string_id_current;

		if (mode_different || state_different)
		{
			real new_interpolation_time = creature_animation_compute_interpolation_time(mode_different, previous_state, new_state, interpolation_time);
			if (new_interpolation_time > 0.0f)
			{
				object_start_interpolation(creature_index, new_interpolation_time);
			}
		}
	}

	return success;
}

void creature_update_turning(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	creature_definition const *creature_definition = creature_definition_get(creature->definition_index);

	creature_verify_vectors(creature_index, "pre-turning");

	if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
	{
		character_physics_flying_update_turning(creature_index, &creature_definition->creature.physics.flying, &creature->creature.control_data.forward, &creature->creature.control_data.throttle, 0.9f, &creature->creature.bank);
	}
	else
	{
		real angular_velocity_limit = creature_definition->creature.turning_velocity_maximum;
		real angular_acceleration_limit = creature_definition->creature.turning_acceleration_maximum;
		real_vector3d new_facing_vector;
		real_vector3d new_turning_velocity;

		if (creature->creature.control_data.turning_speed == _creature_turning_speed_casual)
		{
			angular_velocity_limit *= creature_definition->creature.casual_turning_modifier;
			angular_acceleration_limit *= creature_definition->creature.casual_turning_modifier;
		}

		if (angular_velocity_limit == 0.0f && angular_acceleration_limit == 0.0f)
		{
			new_facing_vector = creature->creature.control_data.forward;
			new_turning_velocity = *global_zero_vector3d;
		}
		else
		{
			creature_get_facing_vector(creature_index, &new_facing_vector);
			new_turning_velocity = creature->creature.turning_velocity;
			angular_accelerate_to_position(&new_facing_vector, &creature->creature.control_data.forward, game_tick_length(), &new_turning_velocity, angular_velocity_limit, angular_acceleration_limit);
		}

		{
			real_vector3d forward;
			real_vector3d old_forward;
			real_vector3d old_left;
			real_vector3d up;
			real_vector3d new_up;
			real_vector3d left;
			real_vector3d pitch_turning_velocity = *global_zero_vector3d;

			object_get_orientation(creature_index, NULL, &up);
			real_vector3d_build_axes_from_vectors(&new_facing_vector, &creature->creature.control_data.up, &forward, &left, &new_up);
			real_vector3d_build_axes_from_vectors(&new_facing_vector, &up, &old_forward, &old_left, &up);

			if (angle_between_vectors3d(&new_up, &up) > game_tick_length() * angular_velocity_limit)
			{
				angular_accelerate_to_position(&up, &new_up, game_tick_length(), &pitch_turning_velocity, angular_velocity_limit, 2.0f * angular_acceleration_limit);
				real_vector3d_build_axes_from_vectors(&new_facing_vector, &up, &old_forward, &old_left, &up);
			}
			else
			{
				up = new_up;
			}

			{
				real_point3d position = creature->object.relative_position;

				object_type_fix_transform(creature_index, &position, &forward, &up);
				match_assert_valid_real_vector3d_axes2(THIS_FILE, 1069, &forward, &up);

				real up_delta = dot_product3d(&up, &creature->object.up);
				real forward_delta = dot_product3d(&forward, &creature->object.forward);

				if (up_delta < 0.9999f || forward_delta < 0.9999f)
				{
					creature->object.up = up;
					creature->object.forward = forward;
					object_set_requires_motion(creature_index);
				}
			}

			creature->creature.turning_velocity = new_turning_velocity;
		}

		creature_verify_vectors(creature_index, "post-turning");
	}
}

static real creature_animation_compute_interpolation_time(bool mode_different, long previous_state, long new_state, real minimum_time)
{
	real interpolation_time = k_standard_interpolation_time;

	if (mode_different)
	{
		interpolation_time = k_standard_interpolation_time;
	}

	if (previous_state == _string_id_idle
		&& (new_state == _string_id_move_front
			|| new_state == _string_id_move_back
			|| new_state == _string_id_move_left
			|| new_state == _string_id_move_right))
	{
		interpolation_time = k_standard_interpolation_time;
	}

	if ((previous_state == _string_id_move_front
			|| previous_state == _string_id_move_back
			|| previous_state == _string_id_move_left
			|| previous_state == _string_id_move_right)
		&& (new_state == _string_id_move_front
			|| new_state == _string_id_move_back
			|| new_state == _string_id_move_left
			|| new_state == _string_id_move_right
			|| new_state == _string_id_idle))
	{
		interpolation_time = k_standard_interpolation_time;
	}

	interpolation_time = MAX(interpolation_time, minimum_time);

	return interpolation_time;
}

void creature_render_debug(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	creature_definition const *creature_definition = creature_definition_get(creature->definition_index);

	if (debug_objects_ground_plane
		&& creature->object.parent_object_index == NONE
		&& !creature->creature.flags.test(_creature_airborne_bit)
		&& creature->creature.physics.get_mode() == c_character_physics_component::_mode_ground)
	{
		real_point3d position;

		match_assert(THIS_FILE, 1395, creature_definition);
		object_get_origin(creature_index, &position);
		point_from_line3d(&position, creature->creature.physics.get_mode_ground()->get_ground_plane(), -creature_definition->creature.physics.collision_radius, &position);

		render_debug_circle(true, &position, creature->creature.physics.get_mode_ground()->get_ground_plane(), 0.3f, global_real_argb_darkgreen);
		render_debug_circle(true, &position, creature->creature.physics.get_mode_ground()->get_ground_plane(), 0.325f, global_real_argb_darkgreen);
	}

	if (debug_objects_movement_mode)
	{
		real_point3d origin;
		char const *movement_mode = NULL;

		object_get_origin(creature_index, &origin);
		origin.z += 0.25f;

		switch (creature->creature.physics.get_mode())
		{
		case c_character_physics_component::_mode_ground:
			movement_mode = "ground";
			break;
		case c_character_physics_component::_mode_flying:
			movement_mode = "flying";
			break;
		case c_character_physics_component::_mode_dead:
			movement_mode = "dead";
			break;
		case c_character_physics_component::_mode_posture:
			movement_mode = "posture";
			break;
		case c_character_physics_component::_mode_climbing:
			movement_mode = "climbing";
			break;
		case c_character_physics_component::_mode_melee:
			movement_mode = "melee";
			break;
		default:
			match_unreachable(THIS_FILE, 1434);
			break;
		}

		render_debug_string_at_point(&origin, movement_mode, global_real_argb_blue);
	}
}

#ifdef DEBUG
void creature_verify_vectors(long creature_index, char const *description)
{
	if (!creature_vectors_are_valid(creature_index))
	{
		creature_datum const *creature = creature_get(creature_index);

		error(_error_silent, "**** creature_verify_vectors: problems with %s at location %s", object_describe(creature_index), description);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			creature->object.relative_position.x, creature->object.relative_position.y, creature->object.relative_position.z,
			creature->object.forward.i, creature->object.forward.j, creature->object.forward.k,
			creature->object.up.i, creature->object.up.j, creature->object.up.k);
		error(_error_silent, "  desired fwd %f %f %f up %f %f %f, ang-vel %f %f %f turning %f %f %f",
			creature->creature.control_data.forward.i, creature->creature.control_data.forward.j, creature->creature.control_data.forward.k,
			creature->creature.control_data.up.i, creature->creature.control_data.up.j, creature->creature.control_data.up.k,
			creature->object.angular_velocity.i, creature->object.angular_velocity.j, creature->object.angular_velocity.k,
			creature->creature.turning_velocity.i, creature->creature.turning_velocity.j, creature->creature.turning_velocity.k);
		error(_error_silent, "  warning, hex dump follows...");
		error(_error_silent, "  object: pos %08X %08X %08X, fwd %08X %08X %08X, up %08X %08X %08X",
			*(long const *)&creature->object.relative_position.x, *(long const *)&creature->object.relative_position.y, *(long const *)&creature->object.relative_position.z,
			*(long const *)&creature->object.forward.i, *(long const *)&creature->object.forward.j, *(long const *)&creature->object.forward.k,
			*(long const *)&creature->object.up.i, *(long const *)&creature->object.up.j, *(long const *)&creature->object.up.k);
		error(_error_silent, "  desired fwd %08X %08X %08X up %08X %08X %08X, ang-vel %08X %08X %08X turning 0x%08X %08X %08X",
			*(long const *)&creature->creature.control_data.forward.i, *(long const *)&creature->creature.control_data.forward.j, *(long const *)&creature->creature.control_data.forward.k,
			*(long const *)&creature->creature.control_data.up.i, *(long const *)&creature->creature.control_data.up.j, *(long const *)&creature->creature.control_data.up.k,
			*(long const *)&creature->object.angular_velocity.i, *(long const *)&creature->object.angular_velocity.j, *(long const *)&creature->object.angular_velocity.k,
			*(long const *)&creature->creature.turning_velocity.i, *(long const *)&creature->creature.turning_velocity.j, *(long const *)&creature->creature.turning_velocity.k);

		match_vassert(THIS_FILE, 1490, creature_vectors_are_valid(creature_index), "creature_verify_vectors FAILURE, see above for details");
	}
}
#endif

bool creature_vectors_are_valid(long creature_index)
{
	creature_datum const *creature = creature_get(creature_index);
	bool valid = true;

	valid = valid && valid_real_vector3d_axes2(&creature->object.forward, &creature->object.up);
	valid = valid && valid_real_vector3d_axes2(&creature->creature.control_data.forward, &creature->creature.control_data.up);
	valid = valid && valid_real_vector3d(&creature->object.angular_velocity);
	valid = valid && valid_real_vector3d(&creature->creature.turning_velocity);

	return valid;
}
