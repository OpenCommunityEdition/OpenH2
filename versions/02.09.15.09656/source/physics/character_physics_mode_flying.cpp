/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_flying.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\physics\\character_physics_mode_flying.cpp"

/* ---------- globals */

static real const k_turning_disabled_duration = 1.5f;

/* ---------- public code */

void c_character_physics_mode_flying_datum::initialize()
{
	m_turning_disabled_counter = 0;
	m_uprighting_angular_velocity = *global_zero_vector3d;
}

void c_character_physics_mode_flying_datum::dispose()
{
}

void c_character_physics_mode_flying_datum::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	real_vector3d desired_velocity;
	real_vector3d desired_velocity_delta;
	real_vector3d clamped_velocity_delta;

	{
		real_vector3d up_vector;
		real_vector3d movement_speed;
		real_vector3d left_vector;

		real_vector3d_build_axes_from_forward(&physics_input->forward, &left_vector, &up_vector);
		scale_vector3d(&physics_input->desired_movement_speed, physics_input->movement_scale, &movement_speed);
		scale_vector3d(&physics_input->forward, movement_speed.i, &desired_velocity);
		point_from_line3d((real_point3d const *)&desired_velocity, &left_vector, movement_speed.j, (real_point3d *)&desired_velocity);
		point_from_line3d((real_point3d const *)&desired_velocity, &up_vector, movement_speed.k, (real_point3d *)&desired_velocity);
	}

	subtract_vectors3d(&desired_velocity, &physics_input->velocity, &desired_velocity_delta);

	{
		real_vector3d acceleration_direction = desired_velocity_delta;
		real velocity_delta_magnitude = normalize3d(&acceleration_direction);
		real velocity_delta_maximum = game_tick_length() * physics_input->acceleration_maximum;

		if (velocity_delta_magnitude > velocity_delta_maximum)
		{
			scale_vector3d(&acceleration_direction, velocity_delta_maximum, &clamped_velocity_delta);
		}
		else
		{
			clamped_velocity_delta = desired_velocity_delta;
		}
	}

	add_vectors3d(&physics_input->velocity, &clamped_velocity_delta, &physics_output->new_velocity);

	m_turning_disabled_counter = MAX(0, m_turning_disabled_counter - 1);
}

void c_character_physics_mode_flying_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	if (is_turning_disabled())
	{
		real_rectangle2d facing_bounds;

		*up = physics_input->up;
		*forward = physics_input->forward;

		facing_bounds.x0 = -_pi;
		facing_bounds.x1 = _pi;
		facing_bounds.y0 = -_pi;
		facing_bounds.y1 = _pi;

		unit_euler_aiming_update(
			NULL,
			up,
			global_up3d,
			game_tick_length(),
			&m_uprighting_angular_velocity,
			&facing_bounds,
			physics_input->character_physics_definition->flying.flying_angular_velocity,
			physics_input->character_physics_definition->flying.flying_angular_acceleration);

		{
			real_vector3d axis = m_uprighting_angular_velocity;
			real const angle = normalize3d(&axis) * game_tick_length();
			real const cosine_angle = cosine(angle);
			real const sine_angle = sine(angle);
			real_vector3d forward_up_component;

			rotate_vector_about_axis(up, &axis, sine_angle, cosine_angle);

			scale_vector3d(up, dot_product3d(up, forward), &forward_up_component);
			subtract_vectors3d(forward, &forward_up_component, forward);

			if (normalize3d(forward) == 0.0f)
			{
				*up = *global_up3d;
				*forward = *global_forward3d;
			}

			if (angle == 0.0f)
			{
				m_turning_disabled_counter = 0;
			}
		}
	}
	else
	{
		match_assert_valid_real_normal3d(THIS_FILE, 129, forward);

		real_vector3d new_right;
		real_vector3d new_up;

		cross_product3d(forward, global_up3d, &new_right);
		cross_product3d(&new_right, forward, &new_up);

		if (normalize3d(&new_up) == 0.0f)
		{
			new_up = *global_forward3d;
			new_right = *global_left3d;
		}

		{
			real const bank_cosine = cosine(physics_input->flying.bank);
			real const bank_sine = sine(physics_input->flying.bank);

			scale_vector3d(&new_up, bank_cosine, &new_up);
			normalize3d(&new_right);
			point_from_line3d((real_point3d const *)&new_up, &new_right, bank_sine, (real_point3d *)up);
		}

		normalize3d(forward);

		{
			real_vector3d up_forward_component;

			scale_vector3d(forward, dot_product3d(forward, up), &up_forward_component);
			subtract_vectors3d(up, &up_forward_component, up);
		}

		normalize3d(up);
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 163, forward, up);
}

void c_character_physics_mode_flying_datum::update_animation(s_character_physics_update_output_datum *character_physics_update_output_datum, s_character_physics_update_input_datum const *character_physics_update_input_datum)
{
	character_physics_update_output_datum->animation_state = s_character_physics_update_output_datum::_state_idle;
	if (fabs(character_physics_update_input_datum->throttle.i) < fabs(character_physics_update_input_datum->throttle.j))
	{
		if (character_physics_update_input_datum->throttle.j < -0.0001f)
		{
			character_physics_update_output_datum->animation_state = s_character_physics_update_output_datum::_state_move_right;
		}
		else if (character_physics_update_input_datum->throttle.j > 0.0001f)
		{
			character_physics_update_output_datum->animation_state = s_character_physics_update_output_datum::_state_move_left;
		}
	}
	else
	{
		if (character_physics_update_input_datum->throttle.i < -0.0001f)
		{
			character_physics_update_output_datum->animation_state = s_character_physics_update_output_datum::_state_move_back;
		}
		else if (character_physics_update_input_datum->throttle.i > 0.0001f)
		{
			character_physics_update_output_datum->animation_state = s_character_physics_update_output_datum::_state_move_front;
		}
	}
}

void c_character_physics_mode_flying_datum::move(s_character_physics_move_output_datum *character_physics_move_output_datum, s_character_physics_move_input_datum const *character_physics_move_input_datum)
{
}

void c_character_physics_mode_flying_datum::disable_turning()
{
	m_turning_disabled_counter = game_seconds_to_ticks_round(k_turning_disabled_duration);
	m_uprighting_angular_velocity = *global_zero_vector3d;
	match_assert(THIS_FILE, 213, m_turning_disabled_counter>=1);
}

bool c_character_physics_mode_flying_datum::is_turning_disabled() const
{
	return m_turning_disabled_counter > 0;
}
