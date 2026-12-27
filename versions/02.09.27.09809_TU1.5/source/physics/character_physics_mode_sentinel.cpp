/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/havok_component.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\character_physics_mode_sentinel.cpp"

/* ---------- public code */

void c_character_physics_mode_sentinel_datum::initialize(bool climbing, real_point3d const *sentinel_physics_position)
{
	match_assert(THIS_FILE, 20, sentinel_physics_position!=NULL);

	m_accumulated_sentinel_physics_translation = *global_zero_vector3d;
	m_sentinel_physics_position = *sentinel_physics_position;
	m_accumulated_sentinel_physics_translation_flag = false;
	m_sentinel_velocity = *global_zero_vector3d;
	m_climbing = climbing;
	m_animation_id.clear();
}

void c_character_physics_mode_sentinel_datum::dispose(long object_index)
{
	real_matrix4x3 transform;
	c_havok_component *havok_component = havok_component_get(object_get(object_index)->object.havok_component_index);
	havok_component->calculate_object_transform(&transform);

	match_assert(THIS_FILE, 40, object_get(object_index)->object.parent_object_index==NONE);
	if (object_get(object_index)->object.parent_object_index == NONE)
	{
		object_set_position(object_index, &transform.origin, NULL, NULL, NULL);
	}

	real sentinel_velocity_magnitude = normalize3d(&m_sentinel_velocity);
	if (sentinel_velocity_magnitude > 1.0f)
	{
		real_vector3d linear_velocity;
		havok_component->get_rigid_body_linear_velocity(0, &linear_velocity);

		real dot_control_velocity = dot_product3d(&linear_velocity, &m_sentinel_velocity);
		if (dot_control_velocity > 1.0f)
		{
			real_vector3d difference_velocity;
			real_vector3d translational_velocity;

			scale_vector3d(&m_sentinel_velocity, MIN(dot_control_velocity, sentinel_velocity_magnitude - 1.0f), &difference_velocity);
			subtract_vectors3d(&linear_velocity, &difference_velocity, &translational_velocity);
			havok_component->set_rigid_body_linear_velocity(0, &translational_velocity);
		}
	}
}

void c_character_physics_mode_sentinel_datum::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	update_origin(physics_output, physics_input);

	real_point3d new_position;
	point_from_line3d(&physics_input->sentinel.animation_position, &physics_input->sentinel.desired_velocity, (game_tick_length()), &new_position);

	real_vector3d desired_movement;
	vector_from_points3d(&physics_input->sentinel.position, &new_position, &desired_movement);

	real_vector3d desired_velocity;
	scale_vector3d(&desired_movement, (real)game_tick_rate(), &desired_velocity);

	real_vector3d velocity_difference;
	subtract_vectors3d(&desired_velocity, &physics_input->sentinel.desired_velocity, &velocity_difference);

	real velocity_difference_squared = magnitude_squared3d(&velocity_difference);
	real maximum_instantaneous_acceleration = 0.5f * game_tick_length();
	match_assert(THIS_FILE, 89, maximum_instantaneous_acceleration>_valid_real_epsilon);

	if (velocity_difference_squared < SQR(maximum_instantaneous_acceleration) ||
		m_animation_id != physics_input->sentinel.animation_id)
	{
		physics_output->new_velocity = desired_velocity;
	}
	else
	{
		real_vector3d sentinel_acceleration;
		scale_vector3d(&velocity_difference, maximum_instantaneous_acceleration / (game_tick_length() * square_root(velocity_difference_squared)), &sentinel_acceleration);
		add_vectors3d(&physics_input->sentinel.desired_velocity, &sentinel_acceleration, &physics_output->new_velocity);
	}

	m_sentinel_velocity = physics_input->sentinel.desired_velocity;
	m_animation_id = physics_input->sentinel.animation_id;
}

void c_character_physics_mode_sentinel_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	m_sentinel_physics_position = physics_input->sentinel.sentinel_physics_position;
}

void c_character_physics_mode_sentinel_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (is_climbing())
	{
		if (physics_input->throttle.k < 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_climb_down;
		}
		else if (physics_input->throttle.k > 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_climb_up;
		}
		else
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_idle;
		}
	}
}

bool c_character_physics_mode_sentinel_datum::is_climbing() const
{
	return m_climbing;
}

void c_character_physics_mode_sentinel_datum::update_origin(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 152, physics_output!=NULL);
	match_assert(THIS_FILE, 153, physics_input!=NULL);

	if (m_animation_id != physics_input->sentinel.animation_id)
	{
	}
	else
	{
		real lag_squared = distance_squared3d(&physics_input->sentinel.animation_position, &physics_input->sentinel.position);
		if (lag_squared > 0.1f * 0.1f && !debug_objects_sentinel_physics_ignore_lag)
		{
			SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_mode_failed_bit, true);
		}
	}

	if (m_accumulated_sentinel_physics_translation_flag)
	{
		point_from_line3d(&physics_input->position, &m_accumulated_sentinel_physics_translation, 1.0f, &physics_output->sentinel.translated_origin);
		physics_output->sentinel.is_origin_translated_flag = true;
		m_accumulated_sentinel_physics_translation_flag = false;
	}
}

void c_character_physics_mode_sentinel_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
}

void c_character_physics_mode_sentinel_datum::set_accumulated_sentinel_physics_translation(real_vector3d const *translation)
{
	match_assert(THIS_FILE, 195, translation!=NULL);

	m_accumulated_sentinel_physics_translation_flag = true;
	m_accumulated_sentinel_physics_translation = *translation;
}

real_point3d const *c_character_physics_mode_sentinel_datum::get_sentinel_physics_position() const
{
	return &m_sentinel_physics_position;
}
