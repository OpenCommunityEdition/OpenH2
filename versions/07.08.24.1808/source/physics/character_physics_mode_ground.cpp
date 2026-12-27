/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "game/game_time.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/physics_constants.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\character_physics_mode_ground.cpp"

/* ---------- prototypes */

static bool contact_point_within_range(real_point3d const *position, real collision_radius, bool localized_physics, real_vector3d const *localized_physics_velocity, bool airborne, c_havok_contact_point const *havok_contact_point);

/* ---------- globals */

static real const k_ground_adhesion_velocity = 0.234f;
static real const k_clipping_velocity_z_scale = 30.0f;
static real const k_collision_dot_velocity_scale = 1.0f; // this name and those of the second best contact point are ours
static real const k_minimum_contact_point_distance = -0.1f;
static real const k_minimum_localized_contact_point_distance = -0.25f;
static real const k_maximum_airborne_contact_point_distance = 0.1f;
static real const k_maximum_contact_point_distance = 0.2f;

static real k_maximum_simulation_velocity_reacceleration = 0.5f;

/* ---------- public code */

void c_character_physics_mode_ground_datum::initialize()
{
	m_last_time_animation_velocity = NONE;
	m_last_localized_physics_velocity = *global_zero_vector3d;
	m_ground_physics_update_ticks = 0;
	initialize_internal(true);
}

void c_character_physics_mode_ground_datum::initialize_internal(bool initialize_support_data)
{
	m_ground_plane = *global_up3d;
	m_ground_material_type = k_global_material_type_invalid;
	m_surface_index = NONE;
	m_landing_velocity = 0.0f;
	if (initialize_support_data)
	{
		m_support_object_index = NONE;
		m_support_havok_component_index = NONE;
		m_support_havok_component_rigid_body_index = NONE;
		m_support_havok_component_matrix = *global_identity4x3;
	}
}

void c_character_physics_mode_ground_datum::dispose()
{
}

void c_character_physics_mode_ground_datum::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	real_matrix3x3 forward_rotation;
	real_vector3d ground_linear_velocity;
	real_vector3d localized_physics_space_ground_linear_velocity;
	real_vector3d localized_physics_space_accleration;
	real_vector3d localized_velocity = physics_input->velocity;
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);

	m_support_havok_component_index = NONE;
	m_support_object_index = NONE;
	m_support_havok_component_rigid_body_index = NONE;

	forward_rotation = global_identity4x3->matrix3x3;
	ground_linear_velocity = *global_zero_vector3d;
	bool const on_conveyor = havok_component->get_rigid_body_conveyor_belt_state(0) != c_havok_component::_conveyor_belt_state_none;

	bool const localized_physics_space = update_localized_physics_space_linear_velocity(physics_input, &localized_physics_space_ground_linear_velocity, &localized_physics_space_accleration, &forward_rotation);
	bool const localized_space = !localized_physics_space && update_ground_velocity(physics_input, &ground_linear_velocity, &forward_rotation);

	if (localized_physics_space)
	{
		ground_linear_velocity = localized_physics_space_ground_linear_velocity;
		SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_in_physics_local_space_bit, true);
		physics_output->local_space_rotation = forward_rotation;
	}

	if (on_conveyor)
	{
		havok_component->get_rigid_body_conveyor_belt_velocity(0, &physics_output->ground.surface_velocity);
		subtract_vectors3d(&localized_velocity, &physics_output->ground.surface_velocity, &localized_velocity);
	}
	else if (localized_space || localized_physics_space)
	{
		physics_output->ground.surface_velocity = ground_linear_velocity;
		subtract_vectors3d(&localized_velocity, &ground_linear_velocity, &localized_velocity);
		physics_output->local_space_rotation = forward_rotation;
		if (localized_physics_space && m_ground_physics_update_ticks > 1)
		{
			add_vectors3d(&localized_velocity, &localized_physics_space_accleration, &localized_velocity);
		}
	}

	update_internal(physics_output, physics_input, localized_physics_space, &localized_velocity);

	if (on_conveyor)
	{
		add_vectors3d(&physics_output->new_velocity, &physics_output->ground.surface_velocity, &physics_output->new_velocity);
	}
	else if (localized_space || localized_physics_space)
	{
		add_vectors3d(&physics_output->new_velocity, &ground_linear_velocity, &physics_output->new_velocity);
		matrix3x3_transform_vector(&forward_rotation, &physics_output->forward, &physics_output->forward);
		matrix3x3_transform_vector(&forward_rotation, &physics_output->up, &physics_output->up);
	}

	m_ground_physics_update_ticks = MIN(m_ground_physics_update_ticks + 1, UNSIGNED_CHAR_MAX - 1);
}

void c_character_physics_mode_ground_datum::update_internal(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input, bool localize_airborne, real_vector3d const *localized_velocity)
{
	bool const climb_anything = physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit);
	bool const airborne = TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit);
	bool const slipping = TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_slipping_bit);
	bool const stunned = TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_stunned_bit);
	bool output_slipping = slipping;
	real velocity_x = 0.0f;
	real velocity_y = 0.0f;

	if (!TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_connected_to_physics_bit))
	{
		real_vector3d movement_speed;
		real_vector3d left;

		cross_product3d(&physics_input->up, &physics_input->ground.movement_forward, &left);
		scale_vector3d(&physics_input->desired_movement_speed, physics_input->movement_scale, &movement_speed);
		scale_vector3d(&physics_input->ground.movement_forward, movement_speed.i, &physics_output->new_velocity);
		point_from_line3d((real_point3d const *)&physics_output->new_velocity, &left, movement_speed.j, (real_point3d *)&physics_output->new_velocity);
		point_from_line3d((real_point3d const *)&physics_output->new_velocity, &physics_input->up, movement_speed.k, (real_point3d *)&physics_output->new_velocity);
		output_slipping = false;
	}
	else if (airborne)
	{
		real_vector2d desired_velocity;
		real_vector2d desired_velocity_delta;
		real_vector2d velocity_delta;

		desired_velocity.i = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.i - physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.j;
		desired_velocity.j = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.j + physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.i;
		scale_vector2d(&desired_velocity, physics_input->movement_scale, &desired_velocity);

		desired_velocity_delta.i = desired_velocity.i - localized_velocity->i;
		desired_velocity_delta.j = desired_velocity.j - localized_velocity->j;

		{
			real_vector2d acceleration_direction = desired_velocity_delta;
			real velocity_delta_magnitude = normalize2d(&acceleration_direction);
			real velocity_delta_maximum = game_tick_length() * physics_input->airborne_acceleration_maximum;

			if (velocity_delta_magnitude > velocity_delta_maximum)
			{
				scale_vector2d(&acceleration_direction, velocity_delta_maximum, &velocity_delta);
			}
			else
			{
				velocity_delta = desired_velocity_delta;
			}
		}

		physics_output->new_velocity.i = localized_velocity->i + velocity_delta.i;
		physics_output->new_velocity.j = localized_velocity->j + velocity_delta.j;
		physics_output->new_velocity.k = localized_velocity->k - game_tick_length() * physics_input->gravity;
	}
	else
	{
		real_vector3d desired_velocity;
		real_vector3d desired_velocity_delta;
		real_vector3d velocity_delta;
		bool acceleration_limited = false;

		{
			real desired_velocity_magnitude = magnitude3d(&physics_input->desired_movement_speed);
			real_vector3d desired_velocity_direction;

			if (climb_anything)
			{
				real_vector3d forward = physics_input->aiming;
				real_vector3d left;

				cross_product3d(&physics_input->ground.ground_plane, &forward, &left);
				if (normalize3d(&left) == 0.0f)
				{
					cross_product3d(&physics_input->ground.ground_plane, global_up3d, &left);
					if (normalize3d(&left) == 0.0f)
					{
						cross_product3d(&physics_input->ground.ground_plane, global_forward3d, &left);
						normalize3d(&left);
					}
				}

				cross_product3d(&left, &physics_input->ground.ground_plane, &forward);
				normalize3d(&forward);

				desired_velocity_direction.i = physics_input->desired_movement_speed.i * forward.i + physics_input->desired_movement_speed.j * left.i;
				desired_velocity_direction.j = physics_input->desired_movement_speed.i * forward.j + physics_input->desired_movement_speed.j * left.j;
				desired_velocity_direction.k = physics_input->desired_movement_speed.i * forward.k + physics_input->desired_movement_speed.j * left.k + physics_input->desired_movement_speed.k;
				normalize3d(&desired_velocity_direction);
			}
			else if (physics_input->ground.ground_plane.k > _valid_real_epsilon)
			{
				velocity_x = desired_velocity_direction.i = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.i - physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.j;
				velocity_y = desired_velocity_direction.j = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.j + physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.i;
				desired_velocity_direction.k = physics_input->desired_movement_speed.k - (desired_velocity_direction.i * physics_input->ground.ground_plane.i + desired_velocity_direction.j * physics_input->ground.ground_plane.j) / physics_input->ground.ground_plane.k;
				normalize3d(&desired_velocity_direction);
			}
			else
			{
				real_vector3d forward = physics_input->aiming;
				real_vector3d left;

				cross_product3d(global_up3d, &physics_input->aiming, &left);
				normalize3d(&left);

				point_from_line3d((real_point3d const *)&forward, &physics_input->ground.ground_plane, (-dot_product3d(&forward, &physics_input->ground.ground_plane)), (real_point3d *)&forward);
				point_from_line3d((real_point3d const *)&left, &physics_input->ground.ground_plane, (-dot_product3d(&left, &physics_input->ground.ground_plane)), (real_point3d *)&left);

				velocity_x = desired_velocity_direction.i = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.i - physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.j;
				velocity_y = desired_velocity_direction.j = physics_input->desired_movement_speed.i * physics_input->ground.movement_forward.j + physics_input->desired_movement_speed.j * physics_input->ground.movement_forward.i;

				desired_velocity_direction.i = physics_input->desired_movement_speed.i * forward.i + physics_input->desired_movement_speed.j * left.i;
				desired_velocity_direction.j = physics_input->desired_movement_speed.i * forward.j + physics_input->desired_movement_speed.j * left.j;
				desired_velocity_direction.k = physics_input->desired_movement_speed.i * forward.k + physics_input->desired_movement_speed.j * left.k + physics_input->desired_movement_speed.k;
				if (!climb_anything)
				{
					desired_velocity_direction.k *= 5.0f;
				}
				normalize3d(&desired_velocity_direction);
			}

			if (!climb_anything)
			{
				if (desired_velocity_direction.k <= physics_input->character_physics_definition->ground.runtime_downhill_k0)
				{
					desired_velocity_magnitude *= physics_input->character_physics_definition->ground.downhill_velocity_scale;
				}
				/* never true, it should compare with runtime_downhill_k1 */
				else if (desired_velocity_direction.k < physics_input->character_physics_definition->ground.runtime_downhill_k0)
				{
					desired_velocity_magnitude *= 1.0f + (physics_input->character_physics_definition->ground.downhill_velocity_scale - 1.0f) * (desired_velocity_direction.k - physics_input->character_physics_definition->ground.runtime_downhill_k0) / (physics_input->character_physics_definition->ground.runtime_downhill_k1 - physics_input->character_physics_definition->ground.runtime_downhill_k0);
				}
				else if (desired_velocity_direction.k >= physics_input->character_physics_definition->ground.runtime_uphill_k1)
				{
					desired_velocity_magnitude *= physics_input->character_physics_definition->ground.uphill_velocity_scale;
				}
				else if (desired_velocity_direction.k > physics_input->character_physics_definition->ground.runtime_uphill_k0)
				{
					desired_velocity_magnitude *= 1.0f + (physics_input->character_physics_definition->ground.uphill_velocity_scale - 1.0f) * (desired_velocity_direction.k - physics_input->character_physics_definition->ground.runtime_uphill_k0) / (physics_input->character_physics_definition->ground.runtime_uphill_k1 - physics_input->character_physics_definition->ground.runtime_uphill_k0);
				}
			}

			desired_velocity_magnitude *= physics_input->movement_scale;
			scale_vector3d(&desired_velocity_direction, desired_velocity_magnitude, &desired_velocity);
		}

		subtract_vectors3d(&desired_velocity, localized_velocity, &desired_velocity_delta);

		{
			real_vector3d acceleration_direction = desired_velocity_delta;
			real velocity_delta_magnitude = normalize3d(&acceleration_direction);
			real velocity_delta_maximum = game_tick_length() * physics_input->acceleration_maximum;

			if (velocity_delta_magnitude > velocity_delta_maximum)
			{
				scale_vector3d(&acceleration_direction, velocity_delta_maximum, &velocity_delta);
				acceleration_limited = true;
			}
			else
			{
				velocity_delta = desired_velocity_delta;
			}
		}

		if (!acceleration_limited)
		{
			output_slipping = false;
		}
		else if (climb_anything)
		{
			output_slipping = false;
		}

		if (!physics_input->ground.effected_by_phantom_this_tick && !character_ground_adhesion_forces_disabled())
		{
			point_from_line3d((real_point3d const *)&velocity_delta, &physics_input->ground.ground_plane, (-k_ground_adhesion_velocity), (real_point3d *)&velocity_delta);
		}

		if (stunned)
		{
			velocity_delta.i *= 1.0f - physics_input->ground.stun_fraction;
			velocity_delta.j *= 1.0f - physics_input->ground.stun_fraction;
		}

		if (output_slipping)
		{
			velocity_delta.k -= game_tick_length() * physics_input->gravity;
		}

		add_vectors3d(localized_velocity, &velocity_delta, &physics_output->new_velocity);
	}

	if (!physics_input->character_physics_definition->flags.test(s_character_physics_definition::_use_player_physics_bit)
		&& !TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit))
	{
		if (m_last_time_animation_velocity != NONE && game_time_get() - 1 == m_last_time_animation_velocity)
		{
			real_vector3d maximum_acceleration_vector;

			subtract_vectors3d(&physics_input->desired_movement_speed, &m_last_animation_velocity, &maximum_acceleration_vector);
			add_vectors3d(&maximum_acceleration_vector, &physics_output->ground.surface_velocity, &maximum_acceleration_vector);

			real const maximum_acceleration_magnitude = magnitude3d(&maximum_acceleration_vector);
			real_vector3d current_acceleration_vector;
			real_vector3d local_velocity_vector;

			subtract_vectors3d(&physics_input->velocity, &physics_output->ground.surface_velocity, &local_velocity_vector);
			subtract_vectors3d(&physics_output->new_velocity, &local_velocity_vector, &current_acceleration_vector);
			limit3d(&current_acceleration_vector, maximum_acceleration_magnitude + k_maximum_simulation_velocity_reacceleration);
			add_vectors3d(&local_velocity_vector, &current_acceleration_vector, &physics_output->new_velocity);
		}

		m_last_animation_velocity = physics_input->desired_movement_speed;
		m_last_time_animation_velocity = game_time_get();
	}

	SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_slipping_bit, output_slipping);
}

void c_character_physics_mode_ground_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit))
	{
		bool aligned = false;
		real_vector3d rotation_axis;
		real_vector3d new_up = *get_ground_plane();

		cross_product3d(&physics_input->up, &new_up, &rotation_axis);
		if (normalize3d(&rotation_axis) == 0.0f)
		{
			if (dot_product3d(&physics_input->up, &new_up) > 0.0f)
			{
				aligned = true;
			}
			else
			{
				rotation_axis = physics_input->up;
			}
		}

		if (!aligned)
		{
			real_vector3d rotated_up = physics_input->up;
			real_vector3d continuing_rotation_axis;
			real rotation_angle = (300.0f * k_degrees_to_radians) * game_tick_length();
			real sine_rotation_angle = sine(rotation_angle);
			real cosine_rotation_angle = cosine(rotation_angle);

			rotate_vector_about_axis(&rotated_up, &rotation_axis, sine_rotation_angle, cosine_rotation_angle);
			cross_product3d(&rotated_up, &new_up, &continuing_rotation_axis);
			if (dot_product3d(&rotation_axis, &continuing_rotation_axis) > 0.0f)
			{
				new_up = rotated_up;
			}
		}

		{
			real_vector3d new_right;
			real_vector3d new_forward;

			cross_product3d(&physics_input->forward, &new_up, &new_right);
			cross_product3d(&new_up, &new_right, &new_forward);
			if (normalize3d(&new_forward) == 0.0f)
			{
				cross_product3d(&new_up, &physics_input->up, &new_right);
				cross_product3d(&new_up, &new_right, &new_forward);
				if (normalize3d(&new_forward) == 0.0f)
				{
					new_up = *global_up3d;
					new_forward = *global_forward3d;
				}
			}

			*forward = new_forward;
			*up = new_up;
		}
	}
	else
	{
		*forward = physics_input->forward;
		*up = *global_up3d;
		forward->k = 0.0f;
		if (normalize3d(forward) == 0.0f)
		{
			*forward = *global_forward3d;
		}
	}
}

void c_character_physics_mode_ground_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->throttle.i != 0.0f || physics_input->throttle.j != 0.0f || physics_input->throttle.k != 0.0f)
	{
		if (fabs(physics_input->throttle.i) < fabs(physics_input->throttle.j))
		{
			if (physics_input->throttle.j < 0.0f)
			{
				physics_output->animation_state = s_character_physics_update_output_datum::_state_move_right;
			}
			else
			{
				physics_output->animation_state = s_character_physics_update_output_datum::_state_move_left;
			}
		}
		else if (physics_input->throttle.i < 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_move_back;
		}
		else
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_move_front;
		}
	}
}

void c_character_physics_mode_ground_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	bool const do_not_calculate_ground_plane = TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_running_custom_animation_with_no_translation_bit)
		|| (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_at_rest_bit) && !TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit))
		|| TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_recovering_from_jump_bit)
		|| TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_jumped_bit);
	bool const has_localized_physics_velocity = magnitude3d(&m_last_localized_physics_velocity) != 0.0f;

	SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, false);

	if (!do_not_calculate_ground_plane)
	{
		real_vector3d const *linear_velocity_input = havok_component->get_rigid_body_pre_simulation_linear_velocity(0);

		initialize_internal(false);

		short ground_contact_point_index = NONE;
		bool ground_collision_is_simple = false;
		bool has_physics_only_collision = false;
		real ground_collision_k = k_real_min;
		real ground_collision_dot_vel = k_real_min;
		long most_upward_contact_point_index = NONE;
		real most_upward_dot = k_real_min;
		bool const climbs_anything = physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit);

		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);
			real_vector3d const *normal = havok_contact_point->get_normal();
			real collision_dot_vel = -dot_product3d(linear_velocity_input, normal);
			real throttled_aiming_dot_normal = -dot_product3d(&physics_input->aiming, normal) * physics_input->throttle.i;
			bool const collision_is_physics_only = havok_contact_point->is_physics_only_surface();
			bool const surface_is_climbable = (climbs_anything || havok_contact_point->is_surface_climbable()) && throttled_aiming_dot_normal >= -k_valid_real_epsilon;

			if (normal->k > most_upward_dot)
			{
				most_upward_contact_point_index = contact_point_index;
				most_upward_dot = normal->k;
			}

			if (havok_contact_point->get_contact_havok_component_index() != NONE || collision_dot_vel > 0.0f)
			{
				bool replace = false;

				if (surface_is_climbable && !climbs_anything && linear_velocity_input->i * normal->i + linear_velocity_input->j * normal->j > 0.5f)
				{
					replace = false;
				}
				else if (surface_is_climbable && !ground_collision_is_simple)
				{
					replace = true;
				}
				else if (surface_is_climbable)
				{
					replace = collision_dot_vel > ground_collision_dot_vel;
				}
				else if (collision_is_physics_only)
				{
					if (!has_physics_only_collision)
					{
						replace = true;
					}
					else
					{
						replace = normal->k > ground_collision_k;
					}
				}
				else if (!ground_collision_is_simple && !has_physics_only_collision)
				{
					replace = normal->k > ground_collision_k;
				}

				if (replace)
				{
					if (!surface_is_climbable || !realcmp(havok_contact_point->get_instantaneous_acceleration_applied(), 0.0f))
					{
						ground_contact_point_index = contact_point_index;
						ground_collision_is_simple = surface_is_climbable;
						ground_collision_k = normal->k;
						ground_collision_dot_vel = collision_dot_vel;
						has_physics_only_collision = collision_is_physics_only;
					}
				}
			}
		}

		if (ground_contact_point_index != NONE && ground_collision_is_simple)
		{
			c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(ground_contact_point_index);
			real_vector3d normal = *havok_contact_point->get_normal();

			normalize3d_with_default(&normal, global_up3d);
			set_contact(physics_input->havok_component_index, ground_contact_point_index, &normal);
		}
		else
		{
			real_vector3d ground_plane;
			long primary_contact_point_index;

			if (calculate_ground_contact(physics_input, has_localized_physics_velocity, linear_velocity_input, &ground_plane, &primary_contact_point_index, &m_landing_velocity, &physics_output->ground.bumped_object_index))
			{
				set_contact(physics_input->havok_component_index, most_upward_contact_point_index, &ground_plane);
				if (ground_contact_point_index != NONE)
				{
					if (m_landing_velocity > 0.0f)
					{
						SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_landed_bit, true);
					}

					if (!ground_collision_is_simple)
					{
						physics_output->ground.ground_contact_point_index = ground_contact_point_index;
					}
				}
			}
			else
			{
				SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, true);
			}
		}
	}
	else
	{
		bool jumped = TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_jumped_bit)
			|| TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_recovering_from_jump_bit);

		if (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit) || jumped)
		{
			initialize_internal(false);
		}

		if (jumped)
		{
			SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, true);
		}
	}

	if (!havok_component->is_active())
	{
		SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, false);
	}

	if (physics_input->localized_physics_in_use_object_index == NONE)
	{
		m_last_localized_physics_velocity = *global_zero_vector3d;
		if (!TEST_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit)
			&& physics_output->ground.ground_contact_point_index != NONE)
		{
			c_havok_contact_point const *contact_point = havok_component->get_contact_point(physics_output->ground.ground_contact_point_index);

			if (contact_point->get_contact_point_object_index() == physics_input->localized_physics_object_index
				&& physics_input->localized_physics_in_use_object_index == NONE)
			{
				physics_output->localized_physics_in_use_object_index = physics_input->localized_physics_object_index;
				m_last_localized_physics_velocity = *global_zero_vector3d;
			}
		}
	}
}

void c_character_physics_mode_ground_datum::set_contact(long havok_component_index, long contact_point_index, real_vector3d const *ground_plane)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);

	m_ground_plane = *ground_plane;
	if (contact_point_index != NONE)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);

		m_ground_material_type = havok_contact_point->get_global_material_type_b();
	}
	else
	{
		m_ground_material_type = k_global_material_type_default;
	}

	match_assert(THIS_FILE, 749, realcmp(magnitude3d(&m_ground_plane), 1.0f));
}

c_global_material_type c_character_physics_mode_ground_datum::get_ground_material_type() const
{
	return m_ground_material_type;
}

real_vector3d const *c_character_physics_mode_ground_datum::get_ground_plane() const
{
	return &m_ground_plane;
}

bool c_character_physics_mode_ground_datum::has_ground_plane() const
{
	return m_ground_material_type != k_global_material_type_invalid;
}

bool c_character_physics_mode_ground_datum::update_localized_physics_space_linear_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation)
{
	bool has_velocity = false;

	if (physics_input->localized_physics_in_use_object_index != NONE
		&& object_is_valid_early_mover(physics_input->localized_physics_in_use_object_index, false))
	{
		object_datum const *contact_object = object_get(physics_input->localized_physics_in_use_object_index);

		has_velocity = calculate_localized_physics_space_linear_velocity(
			contact_object->object.havok_component_index,
			m_support_havok_component_rigid_body_index,
			&physics_input->position,
			&physics_input->ground.last_support_havok_component_matrix,
			&m_support_havok_component_matrix,
			&m_last_localized_physics_velocity,
			linear_velocity,
			space_acceleration,
			rotation);
	}

	return has_velocity;
}

bool c_character_physics_mode_ground_datum::update_ground_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_matrix3x3 *rotation)
{
	bool has_velocity = false;
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	real best_score = k_real_min;
	long best_contact_point_index = NONE;
	real const collision_center_z = physics_input->position.z + physics_input->character_physics_definition->collision_radius;

	match_assert(THIS_FILE, 796, linear_velocity!=NULL);
	match_assert(THIS_FILE, 797, rotation!=NULL);

	for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);
		real_point3d const *position = havok_contact_point->get_position();

		if (position->z < collision_center_z - k_valid_real_epsilon
			&& contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, false, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_airborne_bit), havok_contact_point))
		{
			real dot_normal = dot_product3d(havok_contact_point->get_normal(), &physics_input->ground.ground_plane);

			if (dot_normal > 0.8660254f)
			{
				real const score = dot_normal;

				if (score > best_score)
				{
					best_score = score;
					best_contact_point_index = contact_point_index;
				}
			}
		}
	}

	if (best_contact_point_index != NONE)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(best_contact_point_index);
		long const contact_point_havok_component_index = havok_contact_point->get_contact_havok_component_index();

		if (contact_point_havok_component_index != NONE)
		{
			c_havok_component *contact_havok_component = havok_component_get(contact_point_havok_component_index);
			long const rigid_body_index = havok_contact_point->get_rigid_body_index_b();
			real_matrix4x3 current_transform;

			contact_havok_component->get_rigid_body_transform(rigid_body_index, &current_transform);

			if (contact_point_havok_component_index == physics_input->ground.last_support_havok_component_index)
			{
				if (havok_contact_point->get_contact_point_object_index() != NONE
					&& TEST_MASK(FLAG(object_get_type(havok_contact_point->get_contact_point_object_index())), _object_mask_vehicle)
					&& vehicle_is_stopped(havok_contact_point->get_contact_point_object_index()))
				{
					/* stopped vehicles do not carry us along */
				}
				else
				{
					real_matrix4x3 matrix_b_inverse;
					real_matrix4x3 translation_matrix;

					matrix4x3_inverse(&current_transform, &matrix_b_inverse);
					matrix4x3_multiply(&physics_input->ground.last_support_havok_component_matrix, &matrix_b_inverse, &translation_matrix);
					contact_havok_component->get_rigid_body_linear_velocity_at_point(havok_contact_point->get_rigid_body_index_b(), linear_velocity, &physics_input->position);
					matrix4x3_inverse(&translation_matrix, &translation_matrix);
					*rotation = translation_matrix.matrix3x3;
					has_velocity = true;
				}
			}

			m_support_havok_component_matrix = current_transform;
			m_support_havok_component_index = contact_point_havok_component_index;
			m_support_object_index = havok_contact_point->get_contact_point_object_index();
			m_support_havok_component_rigid_body_index = havok_contact_point->get_rigid_body_index_b();
		}
	}

	return has_velocity;
}

bool c_character_physics_mode_ground_datum::calculate_ground_contact(s_character_physics_move_input_datum const *physics_input, bool has_localized_physics_velocity, real_vector3d const *linear_velocity_input, real_vector3d *ground_plane, long *primary_contact_point_index, real *landing_velocity, long *bumped_object_index)
{
	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	long const k_maximum_clip_planes_count = 3;
	long plane_count = 0;
	long planes[k_maximum_clip_planes_count];
	real_vector3d clipping_velocity;
	real_vector3d normalized_clipping_velocity;
	real_vector3d linear_velocity = *linear_velocity_input;

	*landing_velocity = 0.0f;
	*ground_plane = *global_up3d;
	*primary_contact_point_index = NONE;
	*bumped_object_index = NONE;

	match_assert(THIS_FILE, 899, linear_velocity_input!=NULL);

	if (has_localized_physics_velocity || physics_input->localized_physics_object_index != NONE)
	{
		if (!has_localized_physics_velocity)
		{
			real_vector3d early_mover_local_space_velocity;

			match_assert(THIS_FILE, 908, physics_input->localized_physics_object_index!=NONE);
			if (early_mover_local_space_velcotiy(physics_input->localized_physics_object_index, &early_mover_local_space_velocity, true))
			{
				subtract_vectors3d(&linear_velocity, &early_mover_local_space_velocity, &linear_velocity);
			}
		}
		else
		{
			subtract_vectors3d(&linear_velocity, &m_last_localized_physics_velocity, &linear_velocity);
		}
	}

	normalized_clipping_velocity = linear_velocity;

	if (physics_input->ground.last_support_havok_component_index != NONE)
	{
		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);
			bool const havok_support_contact = physics_input->ground.last_support_havok_component_index == havok_contact_point->get_contact_havok_component_index();

			if (havok_support_contact
				&& havok_contact_point->get_normal()->k > physics_input->character_physics_definition->ground.runtime_minimum_normal_k
				&& contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, has_localized_physics_velocity, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit), havok_contact_point))
			{
				scale_vector3d(havok_contact_point->get_normal(), -1.0f, &normalized_clipping_velocity);
				break;
			}
		}
	}

	if (physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit))
	{
		if (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit))
		{
			subtract_vectors3d(&normalized_clipping_velocity, get_ground_plane(), &normalized_clipping_velocity);
		}
	}
	else
	{
		if (!TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit))
		{
			if (physics_input->localized_physics_in_use_object_index == physics_input->localized_physics_object_index)
			{
				normalized_clipping_velocity = *global_down3d;
			}
			else if (normalized_clipping_velocity.k < 0.0f)
			{
				normalized_clipping_velocity.k *= k_clipping_velocity_z_scale;
			}
		}

		if (TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit))
		{
			subtract_vectors3d(&normalized_clipping_velocity, get_ground_plane(), &normalized_clipping_velocity);
		}
		else if (magnitude_squared3d(&physics_input->throttle) == 0.0f)
		{
			normalized_clipping_velocity = *global_down3d;
		}
	}

	if (normalize3d(&normalized_clipping_velocity) != 0.0f)
	{
		clipping_velocity = normalized_clipping_velocity;

		for (long plane_iteration_index = 0; plane_iteration_index < k_maximum_clip_planes_count; plane_iteration_index++)
		{
			real best_collision_dot_velocity = k_real_max;
			long best_contact_point_index = NONE;
			real second_best_collision_dot_velocity = k_real_max;
			long second_best_contact_point_index = NONE;

			for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);
				real_vector3d const *normal = havok_contact_point->get_normal();
				static real_vector3d inverse_normal;

				negate_vector3d(normal, &inverse_normal);

				bool const normal_opposes_ground_plane = realcmp(0.0f, magnitude_squared3d(add_vectors3d(&inverse_normal, get_ground_plane(), &inverse_normal))) ? true : false;

				if (contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, has_localized_physics_velocity, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit), havok_contact_point)
					&& (!TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit)
						|| physics_input->ground.last_support_havok_component_index == NONE
						|| physics_input->ground.last_support_havok_component_index == havok_contact_point->get_contact_havok_component_index()))
				{
					real const maximum_collision_dot_velocity = -0.025f;
					real collision_dot_velocity = dot_product3d(&clipping_velocity, normal);
					bool normal_opposes_velocity = realcmp(collision_dot_velocity, -1.0f);

					if ((!normal_opposes_velocity && contact_point_index != 0) || (normal_opposes_velocity && !normal_opposes_ground_plane))
					{
						collision_dot_velocity *= k_collision_dot_velocity_scale;
					}

					if (collision_dot_velocity < maximum_collision_dot_velocity && collision_dot_velocity < best_collision_dot_velocity)
					{
						best_collision_dot_velocity = collision_dot_velocity;
						best_contact_point_index = contact_point_index;
					}

					if (collision_dot_velocity < maximum_collision_dot_velocity && collision_dot_velocity > best_collision_dot_velocity && collision_dot_velocity < second_best_collision_dot_velocity)
					{
						second_best_collision_dot_velocity = collision_dot_velocity;
						second_best_contact_point_index = contact_point_index;
					}
				}
			}

			if (best_contact_point_index == NONE
				&& plane_count == 0
				&& physics_input->character_physics_definition->flags.test(s_character_physics_definition::_climb_any_surface_bit)
				&& havok_component->get_contact_point_count() != 0)
			{
				c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(0);

				best_collision_dot_velocity = -1.0f;
				best_contact_point_index = 0;
				scale_vector3d(havok_contact_point->get_normal(), -1.0f, &normalized_clipping_velocity);
				clipping_velocity = normalized_clipping_velocity;
			}

			if (best_contact_point_index == NONE)
			{
				break;
			}
			else
			{
				c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(best_contact_point_index);

				match_assert(THIS_FILE, 1056, IN_RANGE(plane_count, 0, k_maximum_clip_planes_count-1));
				*primary_contact_point_index = best_contact_point_index;
				planes[plane_count++] = best_contact_point_index;

				switch (plane_count)
				{
				case 1:
				{
					if (second_best_contact_point_index == NONE)
					{
						real_vector3d clipping_velocity_normal_compoennt;

						scale_vector3d(havok_contact_point->get_normal(), best_collision_dot_velocity, &clipping_velocity_normal_compoennt);
						subtract_vectors3d(&normalized_clipping_velocity, &clipping_velocity_normal_compoennt, &clipping_velocity);
					}
					else
					{
						real_vector3d clip_line_vector;

						cross_product3d(havok_component->get_contact_point(best_contact_point_index)->get_normal(), havok_component->get_contact_point(second_best_contact_point_index)->get_normal(), &clip_line_vector);
						normalize3d(&clip_line_vector);

						if (realcmp(magnitude3d(&clip_line_vector), 0.0f))
						{
							real_vector3d clipping_velocity_normal_compoennt;

							scale_vector3d(havok_contact_point->get_normal(), best_collision_dot_velocity, &clipping_velocity_normal_compoennt);
							subtract_vectors3d(&normalized_clipping_velocity, &clipping_velocity_normal_compoennt, &clipping_velocity);
						}

						real const collision_dot_velocity = dot_product3d(&normalized_clipping_velocity, &clip_line_vector);

						scale_vector3d(&clip_line_vector, collision_dot_velocity, &clipping_velocity);
					}
				}
				break;
				case 2:
				{
					real_vector3d clip_line_vector;

					cross_product3d(havok_component->get_contact_point(planes[0])->get_normal(), havok_component->get_contact_point(planes[1])->get_normal(), &clip_line_vector);
					normalize3d(&clip_line_vector);
					match_assert(THIS_FILE, 1100, !realcmp(magnitude3d(&clip_line_vector), 0.0f));

					real const collision_dot_velocity = dot_product3d(&normalized_clipping_velocity, &clip_line_vector);

					scale_vector3d(&clip_line_vector, collision_dot_velocity, &clipping_velocity);
				}
				break;
				case 3:
					break;
				default:
					match_unreachable(THIS_FILE, 1111);
					break;
				}
			}
		}

		build_composite_ground_plane(physics_input, has_localized_physics_velocity, &normalized_clipping_velocity, planes, plane_count, ground_plane);
	}

	bool const in_airborne_state = TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit);
	real const collision_center_z = physics_input->position.z + physics_input->character_physics_definition->collision_radius;

	for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(contact_point_index);

		if (contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, has_localized_physics_velocity, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit), havok_contact_point))
		{
			real_vector3d const *normal = havok_contact_point->get_normal();
			real_point3d const *position = havok_contact_point->get_position();
			real collision_dot_velocity = -dot_product3d(&linear_velocity, normal);

			if (in_airborne_state && position->z < collision_center_z - k_valid_real_epsilon && collision_dot_velocity > *landing_velocity)
			{
				*landing_velocity = collision_dot_velocity;
			}
		}

		if (havok_contact_point->get_contact_point_object_index() != NONE)
		{
			if (*bumped_object_index == NONE
				|| TEST_MASK(FLAG(object_get_type(havok_contact_point->get_contact_point_object_index())), _object_mask_biped))
			{
				*bumped_object_index = havok_contact_point->get_contact_point_object_index();
			}
		}
	}

	match_assert(THIS_FILE, 1158, realcmp(magnitude3d(ground_plane), 1.0f));

	return plane_count != 0 && ground_plane->k > physics_input->character_physics_definition->ground.runtime_minimum_normal_k;
}

void c_character_physics_mode_ground_datum::build_composite_ground_plane(s_character_physics_move_input_datum const *physics_input, bool has_localized_physics_velocity, real_vector3d const *normalized_clipping_velocity, long const *planes, long plane_count, real_vector3d *ground_plane)
{
	match_assert(THIS_FILE, 1171, planes != NULL);
	match_assert(THIS_FILE, 1172, ground_plane != NULL);

	c_havok_component *havok_component = havok_component_get(physics_input->havok_component_index);
	real downmost_clip_k = 0.0f;
	long downmost_clip_index = NONE;

	match_assert(THIS_FILE, 1178, realcmp(magnitude3d(normalized_clipping_velocity), 1.0f));

	for (long clip_index = 0; clip_index < plane_count; clip_index++)
	{
		c_havok_contact_point const *havok_contact_point = havok_component->get_contact_point(planes[clip_index]);

		if (downmost_clip_k > havok_contact_point->get_normal()->k
			&& havok_contact_point->get_normal()->k > -0.999f
			&& contact_point_within_range(&physics_input->position, physics_input->character_physics_definition->collision_radius, has_localized_physics_velocity, &m_last_localized_physics_velocity, TEST_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit), havok_contact_point))
		{
			downmost_clip_k = havok_contact_point->get_normal()->k;
			downmost_clip_index = clip_index;
		}
	}

	*ground_plane = *global_up3d;

	switch (plane_count)
	{
	case 1:
		*ground_plane = *havok_component->get_contact_point(planes[0])->get_normal();
		break;
	case 2:
	{
		real_vector3d const *normal_0 = havok_component->get_contact_point(planes[0])->get_normal();
		real_vector3d const *normal_1 = havok_component->get_contact_point(planes[1])->get_normal();

		if (downmost_clip_index != NONE)
		{
			real_vector3d const *downmost_clip_normal = havok_component->get_contact_point(planes[downmost_clip_index])->get_normal();
			real_vector3d clip_line_vector;

			cross_product3d(normal_0, normal_1, &clip_line_vector);
			if (downmost_clip_index == 0)
			{
				cross_product3d(&clip_line_vector, downmost_clip_normal, ground_plane);
			}
			else
			{
				cross_product3d(downmost_clip_normal, &clip_line_vector, ground_plane);
			}
		}
		else
		{
			real_vector3d bisecting_vector;

			add_vectors3d(normal_0, normal_1, &bisecting_vector);
			normalize3d(&bisecting_vector);
			if (dot_product3d(normal_0, normalized_clipping_velocity) < dot_product3d(&bisecting_vector, normalized_clipping_velocity))
			{
				*ground_plane = *normal_0;
			}
			else
			{
				*ground_plane = bisecting_vector;
			}
		}
	}
	break;
	case 3:
		if (downmost_clip_index != NONE)
		{
			real_vector3d const *downmost_clip_plane_normal = havok_component->get_contact_point(planes[downmost_clip_index])->get_normal();

			point_from_line3d((real_point3d const *)global_up3d, downmost_clip_plane_normal, (-downmost_clip_plane_normal->k), (real_point3d *)ground_plane);
		}
		else
		{
			*ground_plane = *global_up3d;
		}
		break;
	default:
		break;
	}

	normalize3d_with_default(ground_plane, global_up3d);
}

long c_character_physics_mode_ground_datum::get_support_havok_component_index() const
{
	return m_support_havok_component_index;
}

long c_character_physics_mode_ground_datum::get_support_object_index() const
{
	return m_support_object_index;
}

long c_character_physics_mode_ground_datum::get_support_rigid_body_index() const
{
	return m_support_havok_component_rigid_body_index;
}

real_matrix4x3 const *c_character_physics_mode_ground_datum::get_support_havok_component_matrix() const
{
	return &m_support_havok_component_matrix;
}

real c_character_physics_mode_ground_datum::get_landing_velocity()
{
	return m_landing_velocity;
}

/* ---------- private code */

static bool contact_point_within_range(real_point3d const *position, real collision_radius, bool localized_physics, real_vector3d const *localized_physics_velocity, bool airborne, c_havok_contact_point const *havok_contact_point)
{
	match_assert(THIS_FILE, 1302, position!=NULL);
	match_assert(THIS_FILE, 1303, havok_contact_point!=NULL);
	match_assert(THIS_FILE, 1304, localized_physics_velocity!=NULL);

	real const collision_center_z = position->z + collision_radius;
	bool within_range;

	if (position->z < collision_center_z - k_valid_real_epsilon)
	{
		real_vector3d range_vector;
		real_point3d offset_position;
		real_point3d contact_point_position = *havok_contact_point->get_position();

		if (localized_physics)
		{
			point_from_line3d(&contact_point_position, localized_physics_velocity, (game_tick_length()), &contact_point_position);
		}

		set_real_point3d(&offset_position, position->x, position->y, position->z + collision_radius);
		vector_from_points3d(&offset_position, &contact_point_position, &range_vector);

		real distance = magnitude3d(&range_vector) - collision_radius;

		within_range = PIN(distance,
			localized_physics ? k_minimum_localized_contact_point_distance : k_minimum_contact_point_distance,
			airborne ? k_maximum_airborne_contact_point_distance : k_maximum_contact_point_distance) == distance;
	}
	else
	{
		within_range = _tmpl_IN_RANGE<real>(havok_contact_point->get_distance(), k_minimum_contact_point_distance, get_havok_constants()->havok_collision_tolerance);
	}

	return within_range;
}
