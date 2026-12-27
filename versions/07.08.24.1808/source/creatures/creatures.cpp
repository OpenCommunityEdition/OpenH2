/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai_creatures.h"
#endif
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

#define THIS_FILE "..\\creatures\\creatures.cpp"

static real const k_creature_attached_damage_interval = 0.2f;
#ifndef TAG_BUILD
static real const k_creature_impact_search_distance = 0.1f;
static real const k_creature_impact_bounce_restitution = 0.7f;
static real const k_creature_impact_bounce_minimum_velocity = 0.4f;
#endif
static real const k_creature_landing_time = 0.15f;
static real const k_creature_airborne_time = 0.15f;
static real const k_creature_climbing_time_scale = 3.0f;

#ifndef TAG_BUILD
enum
{
	k_creature_impact_collision_flags = FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_bipeds_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_front_facing_surfaces_bit)
		| FLAG(_collision_test_back_facing_surfaces_bit)
};
#endif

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

static bool creature_update_animation_desires(long creature_index, s_creature_animation_control *animation_control);
static void creature_update_movement_desires(long creature_index, s_creature_animation_control *animation_control, s_character_physics_update_output_datum::e_animation_state animation_state);
static void creature_update_animation_state(long creature_index, s_creature_animation_control const *animation_control);
static bool creature_animation_set_mode_and_state(long creature_index, string_id new_mode, string_id new_state, real interpolation_time, long state_change_flags);
static void creature_update_turning(long creature_index);
static real creature_animation_compute_interpolation_time(bool mode_different, long previous_state, long new_state, real minimum_time);
static bool creature_should_remain_active(long creature_index);
static bool creature_try_to_impact(long creature_index);
static void creature_cause_attached_damage(long creature_index);
#ifdef DEBUG
static void creature_verify_vectors(long creature_index, char const *description);
#else
#define creature_verify_vectors(creature_index, description) ((void)0)
#endif
static bool creature_vectors_are_valid(long creature_index);

/* ---------- code */

bool creature_new(long creature_index, object_placement_data *data, bool *out_of_memory)
{
	creature_datum *creature = creature_get(creature_index);
	creature_definition *creature_definition = creature_definition_get(creature->definition_index);

	match_assert(THIS_FILE, 104, creature_definition);

	bool success = true;

	creature->creature.team_index = NONE;
	creature->creature.airborne_ticks = 0;
	creature->creature.ground_ticks = 0;
	creature->creature.bank = 0.0f;
	creature->creature.physics.initialize(creature_index);

	if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
	{
		creature->creature.physics.set_mode(c_character_physics_component::_mode_flying);
	}
	else
	{
		creature->creature.flags.set(_creature_airborne_bit, true);
		creature->creature.flags.set(_creature_no_contact_with_ground_bit, true);
		creature->creature.physics.set_mode(c_character_physics_component::_mode_ground);
	}

	creature->creature.destroy_after_death_timer = 0;
	creature_control_clear(&creature->creature.control_data);

	success = success && object_has_animation_manager(creature_index);
	if (success)
	{
#ifndef TAG_BUILD
		if (data->ai_state_type != NONE)
		{
			match_assert(THIS_FILE, 142, data->ai_state_type>=0 && data->ai_state_type<k_ai_creature_state_type_count);
			match_assert(THIS_FILE, 143, data->ai_state_size>0);

			creature->creature.ai_state_type = data->ai_state_type;
			success = success && object_header_block_allocate(creature_index, offsetof(creature_datum, creature.ai_state_storage), data->ai_state_size, 0);
			creature = creature_get(creature_index);
		}
		else
		{
			creature->creature.ai_state_type = NONE;
		}

#endif
		if (success)
		{
			match_assert_valid_real_normal3d(THIS_FILE, 162, &creature->object.forward);

			creature->creature.team_index = data->creator_team_index;
			if (game_is_campaign() && (creature->creature.team_index == _campaign_team_default || creature->creature.team_index == NONE))
			{
				creature->creature.team_index = creature_definition->creature.default_team;
			}

			creature_animation_set_mode_and_state(creature_index, _string_id_default, _string_id_default, 0.0f, FLAG(_allow_default_state_bit));
			creature_verify_vectors(creature_index, "creation");
		}
		else
		{
			error(_error_category_objects, _error_silent, "creature '%s' unable to create AI state (type %d, size %d)", tag_get_name(creature->definition_index), data->ai_state_type, data->ai_state_size);
			*out_of_memory = true;
		}
	}
	else
	{
		error(_error_category_objects, _error_silent, "creature '%s' has no animation graph and cannot be created", tag_get_name(creature->definition_index));
	}

	return success;
}

bool creature_update(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	creature_definition *creature_definition = creature_definition_get(creature->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(creature_index, creature, &match_assert_return(THIS_FILE, 201, creature)->object.animation_manager);
	s_creature_animation_control animation_control;
	s_character_physics_update_input_datum physics_input;
	real_point3d position;
	real_vector3d translational_velocity;
	real movement_scale = 1.0f;
	bool awake = false;

	creature_verify_vectors(creature_index, "creature-update-begin");

	if (creature->object.havok_component_index != NONE)
	{
		s_character_physics_update_output_datum physics_output;

		object_get_origin(creature_index, &position);

		if (creature->creature.flags.test(_creature_actively_controlled_bit))
		{
			awake = true;
		}
		else
		{
			creature_control_clear(&creature->creature.control_data);
			creature->creature.control_data.forward = creature->object.forward;
			creature->creature.control_data.up = creature->object.up;
		}

		awake |= creature_update_animation_desires(creature_index, &animation_control);
		if (creature->object.parent_object_index == NONE)
		{
			creature_update_turning(creature_index);
		}

		object_get_velocities(creature_index, &translational_velocity, NULL);
		character_physics_update_input_datum_initialize(
			creature_index,
			&physics_input,
			&creature->creature.physics,
			&creature_definition->creature.physics,
			creature->object.havok_component_index,
			animation_manager,
			movement_scale,
			_havok_group_creatures,
			creature->object.physics_flags.test(_object_connected_to_physics_bit),
			false,
			true,
			false,
			creature->object.physics_flags.test(_object_at_rest_bit),
			creature->creature.flags.test(_creature_airborne_bit),
			creature->creature.flags.test(_creature_slipping_bit),
			false,
			global_gravity_get(),
			1.0f,
			&creature->creature.control_data.throttle,
			&position,
			&creature->object.forward,
			&creature->object.up,
			&creature->object.forward,
			&creature->object.forward,
			&translational_velocity,
			NULL);

		if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
		{
			character_physics_update_input_datum_initialize_flying(creature_index, &physics_input, &creature->creature.physics, creature->creature.bank, 0.0f);
			creature->creature.physics.snap_facing(&creature->object.forward, &creature->object.up, &physics_input);
		}
		else
		{
			character_physics_update_input_datum_initialize_ground(&physics_input, &creature->creature.physics, false, false, creature->creature.flags.test(_creature_effected_by_phantom_this_tick_bit), 0.0f, 0.0f);
		}

		creature->creature.physics.update(&physics_output, &physics_input);
		if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
		{
			creature->object.forward = physics_output.forward;
			creature->object.up = physics_output.up;
			creature->creature.physics.snap_facing(&creature->object.forward, &creature->object.up, &physics_input);
		}

		creature->creature.flags.set(_creature_moving_bit, magnitude_squared3d(&physics_input.desired_movement_speed) > 0.0f);

		bool remain_active = creature_should_remain_active(creature_index);
		object_set_desired_velocities(creature_index, &physics_output.new_velocity, NULL, remain_active);

		creature_update_movement_desires(creature_index, &animation_control, physics_output.animation_state);
		creature_update_animation_state(creature_index, &animation_control);

		if (!creature->object.damage_flags.test(_object_dead_bit)
			&& TEST_BIT(creature->creature.control_data.control_flags, _creature_control_impact_bipeds_bit)
			&& creature->object.parent_object_index == NONE)
		{
			creature_try_to_impact(creature_index);
		}

		if (creature->object.parent_object_index != NONE)
		{
			creature->creature.attached_damage_timer -= 1;
			if (creature->creature.attached_damage_timer == 0)
			{
				creature_cause_attached_damage(creature_index);
				creature->creature.attached_damage_timer = (char)game_seconds_to_ticks_round(k_creature_attached_damage_interval);
			}
			awake = true;
		}
		else
		{
			creature->creature.attached_damage_timer = NONE;
		}

		if (creature->object.damage_flags.test(_object_dead_bit) && creature->object.physics_flags.test(_object_at_rest_bit))
		{
			/* dead and at rest: nothing keeps it awake */
		}
		else
		{
			creature->object.last_motion_time = game_time_get();
			object_set_requires_motion(creature_index);
			awake = true;
		}

		if (creature->creature.destroy_after_death_timer != 0)
		{
			creature->creature.destroy_after_death_timer--;
			if (creature->creature.destroy_after_death_timer <= 0)
			{
				object_destroy(creature_index);
			}
			awake = true;
		}

		creature->creature.flags.set(_creature_effected_by_phantom_this_tick_bit, false);
	}

	creature_verify_vectors(creature_index, "pre-animation");

	return awake;
}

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
#ifdef TAG_BUILD
		)
	{
		/* the tools have no AI that aims the jump */
#else
		&& creature->creature.ai_state_type != NONE)
	{
		real_vector3d translational_velocity;

		if (ai_creature_aim_jump(creature_index, &translational_velocity))
		{
			object_set_velocities(creature_index, &translational_velocity, NULL);
			jumped = true;
		}
#endif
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

void creature_get_center_of_mass(long creature_index, real_point3d *center_of_mass)
{
	object_marker center_of_mass_marker;

	object_get_markers_by_string_id(creature_index, _string_id_body, &center_of_mass_marker, 1);
	*center_of_mass = center_of_mass_marker.matrix.position;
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

void creature_control_clear(s_creature_control_data *data)
{
	match_assert(THIS_FILE, 585, data);

	csmemset(data, 0, sizeof(*data));
	data->animation_mode = _string_id_combat;
	data->animation_state = _string_id_idle;
	data->forward = *global_forward3d;
	data->up = *global_up3d;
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

void creature_accelerate(long creature_index, real_vector3d const *acceleration)
{
	creature_datum *creature = creature_get(creature_index);
	creature_definition *creature_definition = creature_definition_get(creature->definition_index);
	real_vector3d actual_acceleration;
	real_vector3d new_velocity;
	real_vector3d translational_velocity;

	match_assert(THIS_FILE, 637, acceleration);

	actual_acceleration = *acceleration;
	object_set_at_rest(creature_index, false);
	object_get_velocities(creature_index, &translational_velocity, NULL);
	if (!creature->object.damage_flags.test(_object_dead_bit))
	{
		scale_vector3d(&actual_acceleration, 0.5f, &actual_acceleration);
	}

	/* The original adds the whole acceleration, actual_acceleration is not used. */
	add_vectors3d(&translational_velocity, acceleration, &new_velocity);

	if (creature->object.damage_flags.test(_object_dead_bit)
		|| match_assert_return(THIS_FILE, 654, creature_definition)->creature.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit)
		|| creature->creature.physics.get_mode() == c_character_physics_component::_mode_flying)
	{
		real_vector3d angular_acceleration_axis;

		normalize3d(cross_product3d(global_up3d, acceleration, &angular_acceleration_axis));
		point_from_line3d(
			(real_point3d *)&creature->object.angular_velocity,
			&angular_acceleration_axis,
			(_real_random(get_random_seed_address(), "creature-random-rotation", THIS_FILE, 662) * (0.5f * _pi) * magnitude3d(acceleration)),
			(real_point3d *)&creature->object.angular_velocity);
	}

	object_set_velocities(creature_index, &new_velocity, NULL);
}

void creature_effected_by_shape_phantom_this_tick(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	creature->creature.flags.set(_creature_effected_by_phantom_this_tick_bit, true);
}

void creature_damage_aftermath_compute(long creature_index, long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data)
{
	creature_datum *creature = creature_get(creature_index);

	if (TEST_BIT(being_damaged_flags, _object_being_damaged_body_depleted_bit))
	{
		creature_definition *creature_definition = creature_definition_get(creature->definition_index);

		match_assert(THIS_FILE, 691, creature_definition);

		if (MAX(creature_definition->creature.destroy_after_death_timer_min, creature_definition->creature.destroy_after_death_timer_max) > 0.0f)
		{
			real death_time = _real_random_range(get_random_seed_address(), "creature destroy-after-death timer", THIS_FILE, 695, creature_definition->creature.destroy_after_death_timer_min, creature_definition->creature.destroy_after_death_timer_max);

			creature->creature.destroy_after_death_timer = (short)game_seconds_to_ticks_round(death_time);
		}
#ifndef TAG_BUILD

		if (creature->creature.ai_state_type != NONE)
		{
			s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, result_data->damage_definition_index);
			damage_definition *damage_definition = &damage_effect_definition->damage;

			ai_handle_creature_death(creature_index, result_data->damage_owner.damage_owner_object_index, damage_definition->category);
		}
#endif
	}
}

void creature_damage_aftermath_apply(long creature_index, s_damage_aftermath_result_data const *result_data)
{
}

static bool creature_update_animation_desires(long creature_index, s_creature_animation_control *animation_control)
{
	creature_datum *creature = creature_get(creature_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(creature_index, creature, &match_assert_return(THIS_FILE, 727, creature)->object.animation_manager);
	bool awake = false;

	match_assert(THIS_FILE, 730, animation_control);

	csmemset(animation_control, 0, sizeof(*animation_control));
	animation_control->mode_name = _string_id_current;
	animation_control->state_name = _string_id_current;

	c_animation_channel const *primary_channel = animation_manager->get_animation_channel();
	if (primary_channel->valid())
	{
		object_datum *object = object_get(creature_index);
		long node_orientation_count;
		long original_node_orientation_count;
		real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(creature_index, object, &match_assert_return(THIS_FILE, 743, object)->object.node_orientations, sizeof(real_orientation), &node_orientation_count);
		real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(creature_index, object, &match_assert_return(THIS_FILE, 744, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
		string_id previous_state = animation_manager->get_state_name();

		animation_manager->update_state_animation(object_animation_callback, creature_index, node_orientation_count, original_node_orientations, node_orientations);

		if (primary_channel->playing()
			&& (TEST_BIT(primary_channel->state_flags(), _animation_state_reached_last_frame_bit) || TEST_BIT(primary_channel->state_flags(), _animation_state_change_requested_bit)))
		{
			switch (previous_state)
			{
			case _string_id_landing_dead:
				creature->creature.flags.set(_creature_ignore_translation_bit, true);
				animation_manager->pause_playback(true);
				break;
			}

			if (creature->creature.flags.test(_creature_action_playing_bit) && !creature->creature.flags.test(_creature_action_looping_bit))
			{
				creature->creature.flags.set(_creature_action_playing_bit, false);
				animation_control->action_finished = true;
#ifndef TAG_BUILD
				if (creature->creature.ai_state_type != NONE)
				{
					ai_creature_handle_action_finished(creature_index, animation_manager->get_mode_name(), animation_manager->get_state_name());
				}
#endif
			}

			awake = true;
		}
	}

	if (creature->object.damage_flags.test(_object_dead_bit))
	{
		/* the dead keep the animation they have */
	}
	else
	{
		animation_control->mode_name = creature->creature.control_data.animation_mode;
		animation_control->state_name = creature->creature.control_data.animation_state;

		if (TEST_BIT(creature->creature.control_data.control_flags, _creature_control_action_initiate_bit))
		{
			animation_control->action_initiated = true;
			animation_control->action_looping = TEST_BIT(creature->creature.control_data.control_flags, _creature_control_action_initiate_looping_bit);
			creature->creature.flags.set(_creature_action_playing_bit, true);
		}
		else if (creature->creature.flags.test(_creature_action_playing_bit)
			&& !TEST_BIT(creature->creature.control_data.control_flags, _creature_control_action_override_bit))
		{
			animation_control->state_name = animation_manager->get_state_name();
		}
		else
		{
			animation_control->movement_state = true;
		}

		awake = true;
	}

	return awake;
}

static void creature_update_movement_desires(long creature_index, s_creature_animation_control *animation_control, s_character_physics_update_output_datum::e_animation_state animation_state)
{
	match_assert(THIS_FILE, 832, animation_control);

	if (animation_control->movement_state)
	{
		creature_datum const *creature = creature_get(creature_index);
		bool handled = false;

		if (creature->creature.flags.test(_creature_airborne_bit)
			&& (creature->creature.physics.get_mode() == c_character_physics_component::_mode_ground
				|| creature->creature.physics.get_mode() == c_character_physics_component::_mode_dead)
			&& creature->object.parent_object_index == NONE)
		{
			if (creature->object.translational_velocity.k > 0.0f)
			{
				animation_control->state_name = _string_id_leap_airborne;
			}
			else
			{
				animation_control->state_name = _string_id_airborne;
			}
			handled = true;
		}

		if (!handled)
		{
			switch (animation_state)
			{
			case s_character_physics_update_output_datum::_state_none:
				break;
			case s_character_physics_update_output_datum::_state_idle:
				animation_control->state_name = _string_id_idle;
				break;
			case s_character_physics_update_output_datum::_state_move_right:
				animation_control->state_name = _string_id_move_right;
				break;
			case s_character_physics_update_output_datum::_state_move_left:
				animation_control->state_name = _string_id_move_left;
				break;
			case s_character_physics_update_output_datum::_state_move_front:
				animation_control->state_name = _string_id_move_front;
				break;
			case s_character_physics_update_output_datum::_state_move_back:
				animation_control->state_name = _string_id_move_back;
				break;
			}
		}
	}
}

static void creature_update_animation_state(long creature_index, s_creature_animation_control const *animation_control)
{
	creature_datum *creature = creature_get(creature_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(creature_index, creature, &match_assert_return(THIS_FILE, 892, creature)->object.animation_manager);
	bool animation_changed = false;

	match_assert(THIS_FILE, 895, animation_control);

	if (animation_control->mode_name != animation_manager->get_mode_name() && animation_control->mode_name != _string_id_current)
	{
		animation_changed = true;
	}

	if (animation_control->state_name != animation_manager->get_state_name() && animation_control->state_name != _string_id_current)
	{
		animation_changed = true;
	}

	if (animation_control->action_finished || !animation_manager->get_animation_channel()->valid())
	{
		animation_changed = true;
	}

	if (animation_changed)
	{
		if (creature_animation_set_mode_and_state(creature_index, animation_control->mode_name, animation_control->state_name, 0.0f, 0))
		{
			/* done */
		}
		else if (animation_control->state_name == _string_id_idle)
		{
			animation_manager->reset_state_channels();
		}
	}
}

static bool creature_animation_set_mode_and_state(long creature_index, string_id new_mode, string_id new_state, real interpolation_time, long state_change_flags)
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

static void creature_update_turning(long creature_index)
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

static bool creature_should_remain_active(long creature_index)
{
	creature_datum const *creature = creature_get(creature_index);
	bool remain_active = false;

	if (!creature->object.damage_flags.test(_object_dead_bit)
		&& (creature->creature.flags.test(_creature_airborne_bit) || creature->creature.flags.test(_creature_moving_bit)))
	{
		remain_active = true;
	}

	return remain_active;
}

static bool creature_try_to_impact(long creature_index)
{
#ifdef TAG_BUILD
	return true;
#else
	creature_datum *creature = creature_get(creature_index);

	long impact_biped_index = NONE;
	long impact_node_index;
	long impact_region_index;
	long impact_material_index;
	real_point3d impact_point;
	real_vector3d impact_normal;
	location impact_location;
	real_vector3d translational_velocity;

	match_assert(THIS_FILE, 1191, creature->object.parent_object_index==NONE);

	object_get_velocities(creature_index, &translational_velocity, NULL);

	{
		real_vector3d creature_vector;
		bool search = true;
		real velocity_magnitude = magnitude3d(&translational_velocity);

		if (velocity_magnitude > 0.0001f)
		{
			real search_distance = creature->object.bounding_sphere_radius + k_creature_impact_search_distance;

			scale_vector3d(&translational_velocity, search_distance / velocity_magnitude, &creature_vector);
		}
		else
		{
			search = false;
		}

		if (search)
		{
			long object_indices[16];
			long object_count;
			long object_num;
			real closest_collision_t = k_real_max;

			object_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_unit, &creature->object.location, &creature->object.bounding_sphere_center, creature->object.bounding_sphere_radius + k_creature_impact_search_distance, object_indices, NUMBEROF(object_indices));

			for (object_num = 0; object_num < object_count; object_num++)
			{
				unit_datum const *unit = (unit_datum const *)object_get_and_verify_type(object_indices[object_num], _object_mask_unit);

				if (!unit->object.damage_flags.test(_object_dead_bit) && game_team_is_enemy(creature->creature.team_index, unit->unit.team_index))
				{
					collision_result collision;

					if (object_test_vector(object_indices[object_num], k_creature_impact_collision_flags, &creature->object.bounding_sphere_center, &creature_vector, NONE, NONE, &collision)
						&& collision.type == _collision_result_object
						&& object_get_type(collision.object_index) == _object_type_biped)
					{
						if (collision.t < closest_collision_t)
						{
							impact_biped_index = collision.object_index;
							impact_node_index = collision.node_index;
							impact_region_index = collision.region_index;
							impact_material_index = collision.material_index;
							impact_point = collision.point;
							impact_normal = collision.plane.n;
							impact_location = collision.location;
							closest_collision_t = collision.t;
						}
					}
				}
			}
		}
	}

	if (impact_biped_index != NONE)
	{
		creature_definition const *creature_definition = creature_definition_get(creature->definition_index);
		long damage_definition_index = creature_definition->creature.impact_damage.index;
		object_datum const *biped = (object_datum const *)object_get_and_verify_type(impact_biped_index, _object_mask_biped);
		bool zapped = false;

		if (biped->object.shield_vitality > 0.0f)
		{
			zapped = creature_definition->creature.flags.test(_creature_definition_zapped_by_shields_bit);
			if (creature_definition->creature.impact_shield_damage.index != NONE)
			{
				damage_definition_index = creature_definition->creature.impact_shield_damage.index;
			}
		}

		if (damage_definition_index != NONE)
		{
			s_damage_data damage_data;

			damage_data_new(&damage_data, damage_definition_index);
			damage_compute_damage_owner_from_object_index(creature_index, &damage_data.damage_owner);
			damage_data.location = impact_location;
			damage_data.origin = impact_point;
			damage_data.epicenter = creature->object.bounding_sphere_center;
			object_cause_damage(&damage_data, impact_biped_index, (short)impact_node_index, (short)impact_region_index, (short)impact_material_index, &impact_normal);
		}

		if (zapped)
		{
			object_destroy(creature_index);
		}
		else if (creature_definition->creature.flags.test(_creature_definition_attach_upon_impact_bit))
		{
			real_vector3d new_forward;
			real_vector3d new_left;
			real_vector3d new_up;

			negate_vector3d(&impact_normal, &new_forward);
			real_vector3d_build_axes_from_vectors(&new_forward, &creature->object.up, &new_forward, &new_left, &new_up);
			object_set_position(creature_index, &impact_point, &new_forward, &new_up, &impact_location);
			object_attach_to_node(impact_biped_index, creature_index, (short)impact_node_index);
			creature->creature.attached_damage_timer = (char)game_seconds_to_ticks_round(k_creature_attached_damage_interval);
		}
		else
		{
			real_vector3d new_velocity;
			real impact_velocity = -dot_product3d(&translational_velocity, &impact_normal);
			real bounce_delta_velocity = MAX(k_creature_impact_bounce_minimum_velocity, (1.0f + k_creature_impact_bounce_restitution) * impact_velocity);

			point_from_line3d((real_point3d const *)&creature->object.translational_velocity, &impact_normal, bounce_delta_velocity, (real_point3d *)&new_velocity);
			object_set_velocities(creature_index, &new_velocity, NULL);
		}
	}

	return impact_biped_index != NONE;
#endif
}

static void creature_cause_attached_damage(long creature_index)
{
	creature_datum const *creature = creature_get(creature_index);
	creature_definition const *creature_definition = creature_definition_get(creature->definition_index);
	object_datum const *parent_object;
	long damage_definition_index;

	match_assert(THIS_FILE, 1347, creature_definition);

	parent_object = object_get(creature->object.parent_object_index);
	damage_definition_index = creature_definition->creature.impact_damage.index;

	if (parent_object->object.shield_vitality > 0.0f && creature_definition->creature.impact_shield_damage.index != NONE)
	{
		damage_definition_index = creature_definition->creature.impact_shield_damage.index;
	}

	if (damage_definition_index != NONE)
	{
		s_damage_data damage_data;

		damage_data_new(&damage_data, damage_definition_index);
		damage_compute_damage_owner_from_object_index(creature_index, &damage_data.damage_owner);
		damage_data.epicenter = creature->object.bounding_sphere_center;
		damage_data.origin = damage_data.epicenter;
		object_cause_damage(&damage_data, creature->object.parent_object_index, NONE, NONE, NONE, NULL);
	}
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
static void creature_verify_vectors(long creature_index, char const *description)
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

static bool creature_vectors_are_valid(long creature_index)
{
	creature_datum const *creature = creature_get(creature_index);
	bool valid = true;

	valid = valid && valid_real_vector3d_axes2(&creature->object.forward, &creature->object.up);
	valid = valid && valid_real_vector3d_axes2(&creature->creature.control_data.forward, &creature->creature.control_data.up);
	valid = valid && valid_real_vector3d(&creature->object.angular_velocity);
	valid = valid && valid_real_vector3d(&creature->creature.turning_velocity);

	return valid;
}
