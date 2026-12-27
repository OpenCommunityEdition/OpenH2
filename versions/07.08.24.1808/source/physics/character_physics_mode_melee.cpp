/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "objects/object_early_movers.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_melee.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\character_physics_mode_melee.cpp"

/* ---------- prototypes */

static real calculate_maximum_speed_per_tick(real distance, bool uber_dash);
static real calculate_standard_acceleration_per_tick(real maximum_speed_per_tick);
static real calculate_standard_deceleration_per_tick(real maximum_speed_per_tick);
static real calculate_distance_to_accelerate(real maximum_speed_per_tick);
static real calculate_distance_to_decelerate(real speed_per_tick, real deceleration_per_tick);
static real calculate_time_estimate(real maximum_speed_per_tick, real distance, real distance_to_accelerate, real distance_to_decelerate);

/* ---------- globals */

static real const k_maximum_melee_distance = 5.0f; // the name is ours
static real const k_maximum_speed = 8.0f;
static real const k_uber_dash_maximum_speed = 12.0f;
static real const k_acceleration_ticks = 3.0f;
static real const k_deceleration_ticks = 3.0f;
static real const k_minimum_animation_distance = 0.1f;

/* ---------- code */

void c_character_physics_mode_melee_datum::initialize()
{
	m_counter = 0;
	m_maximum_counter = 0;
	m_time_to_target = 0;
	m_uber_dash = false;
	m_has_target = false;
	m_limited_travel = false;
	m_target_distance = 0.0f;
	m_target_velocity_offset = *global_zero_vector3d;
	m_initial_target_velocity_dot_vector = 0.0f;
	m_target_position = *global_origin3d;
	m_target_vector = *global_zero_vector3d;
	m_started_decelerating = false;
	m_deceleration_speed = 0.0f;
	m_deceleration_distance = 0.0f;
	m_initial_position = *global_origin3d;
	m_maximum_distance = 0.0f;
	m_initial_aiming_vector = *global_forward3d;
}

void c_character_physics_mode_melee_datum::dispose()
{
}

void c_character_physics_mode_melee_datum::update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	real const maximum_target_speed = 2.5f;
	real_vector3d target_velocity = physics_input->melee.target_velocity;
	real_vector3d velocity = physics_input->velocity;
	bool has_early_mover;
	real_vector3d localized_velocity;

	has_early_mover = early_mover_local_space_velcotiy(physics_input->localized_physics_object_index, &localized_velocity, true);

	if (has_early_mover == true)
	{
		subtract_vectors3d(&velocity, &localized_velocity, &velocity);
		subtract_vectors3d(&target_velocity, &localized_velocity, &target_velocity);
	}

	limit3d(&target_velocity, maximum_target_speed);
	update_internal(physics_output, physics_input->melee.has_target, physics_input->melee.target_distance, &target_velocity, &physics_input->melee.target_position, &physics_input->aiming, &velocity, &physics_input->position);

	if (has_early_mover)
	{
		add_vectors3d(&physics_output->new_velocity, &localized_velocity, &physics_output->new_velocity);
	}
}

void c_character_physics_mode_melee_datum::update_internal(s_character_physics_update_output_datum *physics_output, bool has_target, real distance, real_vector3d const *target_velocity, real_point3d const *target_position, real_vector3d const *aiming, real_vector3d const *velocity, real_point3d const *position)
{
	bool finished = false;

	if (has_target)
	{
		if (!m_has_target && distance > _valid_real_epsilon)
		{
			long const k_normal_padding_ticks = 1;
			long const k_uber_dash_padding_ticks = 7;
			real unlimited_target_distance = distance;
			real limited_target_distance = m_maximum_distance == 0.0f ? unlimited_target_distance : MIN(unlimited_target_distance, m_maximum_distance);
			real maximum_speed_per_tick = calculate_maximum_speed_per_tick(limited_target_distance, is_uber_dash());
			real standard_deceleration_per_tick = calculate_standard_deceleration_per_tick(maximum_speed_per_tick);
			real distance_to_accelerate = calculate_distance_to_accelerate(maximum_speed_per_tick);
			real distance_to_decelerate = calculate_distance_to_decelerate(maximum_speed_per_tick, standard_deceleration_per_tick);
			real time_estimate = calculate_time_estimate(maximum_speed_per_tick, limited_target_distance, distance_to_accelerate, distance_to_decelerate);
			real_vector3d initial_target_vector;
			real target_speed_fraction;
			real target_offset_magnitude;
			real vector_magnitude;
			real new_distance;
			real new_maximum_speed_per_tick;
			real new_standard_deceleration_per_tick;
			real new_distance_to_accelerate;
			real new_distance_to_decelerate;
			real new_time_estimate;

			m_initial_target_velocity_dot_vector = dot_product3d(target_velocity, aiming);
			vector_from_points3d(position, target_position, &initial_target_vector);
			target_speed_fraction = PIN(1.5f * m_initial_target_velocity_dot_vector, 0.0f, 2.5f) / 2.5f;
			target_offset_magnitude = magnitude3d(&initial_target_vector);
			if (target_offset_magnitude > _valid_real_epsilon)
			{
				scale_vector3d(&initial_target_vector, distance / target_offset_magnitude, &initial_target_vector);
			}
			scale_vector3d(target_velocity, target_speed_fraction * time_estimate * game_tick_length(), &m_target_velocity_offset);
			add_vectors3d(&initial_target_vector, &m_target_velocity_offset, &initial_target_vector);

			vector_magnitude = magnitude3d(&initial_target_vector);
			new_distance = m_maximum_distance == 0.0f ? vector_magnitude : MIN(vector_magnitude, m_maximum_distance);
			new_maximum_speed_per_tick = calculate_maximum_speed_per_tick(new_distance, is_uber_dash());
			new_standard_deceleration_per_tick = calculate_standard_deceleration_per_tick(new_maximum_speed_per_tick);
			new_distance_to_accelerate = calculate_distance_to_accelerate(new_maximum_speed_per_tick);
			new_distance_to_decelerate = calculate_distance_to_decelerate(new_maximum_speed_per_tick, new_standard_deceleration_per_tick);
			new_time_estimate = calculate_time_estimate(new_maximum_speed_per_tick, new_distance, new_distance_to_accelerate, new_distance_to_decelerate);

			m_limited_travel = m_maximum_distance != 0.0f && vector_magnitude > m_maximum_distance;
			m_initial_position = *position;
			m_target_distance = m_limited_travel ? m_maximum_distance : vector_magnitude;
			m_maximum_counter = (long)((real)(m_uber_dash ? k_uber_dash_padding_ticks : k_normal_padding_ticks) + new_time_estimate);
			m_has_target = true;

			if (vector_magnitude > _valid_real_epsilon)
			{
				point_from_line3d(position, &initial_target_vector, m_target_distance / vector_magnitude, &m_target_position);
			}
			else
			{
				m_target_position = *position;
			}

			vector_from_points3d(position, &m_target_position, &m_target_vector);
			if (normalize3d(&m_target_vector) == 0.0f)
			{
				m_target_vector = *aiming;
			}
		}

		if (m_has_target)
		{
			if (!m_limited_travel)
			{
				point_from_line3d(position, &m_target_vector, distance, &m_target_position);
				point_from_line3d(&m_target_position, &m_target_vector, 0.5f * PIN(m_initial_target_velocity_dot_vector, 0.0f, 2.5f) / 2.5f, &m_target_position);
			}

			vector_from_points3d(position, &m_target_position, &m_target_vector);
			if (normalize3d(&m_target_vector) == 0.0f)
			{
				m_target_vector = *aiming;
			}
		}

		if (dot_product3d(&m_target_vector, aiming) < 0.8660254f)
		{
			m_target_vector = *aiming;
		}
	}

	physics_output->new_velocity = *velocity;

	if (m_has_target)
	{
		real const maximum_speed_per_tick = calculate_maximum_speed_per_tick(m_target_distance, is_uber_dash());
		real standard_acceleration_per_tick = calculate_standard_acceleration_per_tick(maximum_speed_per_tick);
		real standard_deceleration_per_tick = calculate_standard_deceleration_per_tick(maximum_speed_per_tick);
		real counter = (real)m_counter;
		real current_speed_towards_target_per_tick = dot_product3d(&m_target_vector, velocity) * game_tick_length();
		real projected_distance_to_decelerate = calculate_distance_to_decelerate(maximum_speed_per_tick, standard_deceleration_per_tick);
		real_vector3d current_velocity_per_tick = m_counter == 0 ? *global_zero_vector3d : *velocity;
		real target_distance;
		real current_distance_to_decelerate = calculate_distance_to_decelerate(current_speed_towards_target_per_tick, standard_deceleration_per_tick);

		current_distance_to_decelerate = FLOOR(current_distance_to_decelerate, 0.0f);
		target_distance = distance3d(position, &m_target_position);
		scale_vector3d(&current_velocity_per_tick, game_tick_length(), &current_velocity_per_tick);

		if (maximum_speed_per_tick <= _valid_real_epsilon)
		{
			m_started_decelerating = true;
			finished = true;
			m_time_to_target = 0;
		}
		else if (m_started_decelerating || target_distance < current_distance_to_decelerate || m_maximum_counter - m_counter <= k_deceleration_ticks + 1.0f)
		{
			real desired_ending_speed = PIN(m_initial_target_velocity_dot_vector * 1.5, 0.75, 3.5) * game_tick_length();
			real velocity_magnitude = magnitude3d(&current_velocity_per_tick);
			real const k_sine_5_degrees = 0.087155744f;
			real_vector3d movement_vector = current_velocity_per_tick;
			real current_velocity_magnitude = normalize3d(&movement_vector);

			if (!m_started_decelerating)
			{
				m_started_decelerating = true;
				m_deceleration_speed = FLOOR(velocity_magnitude - desired_ending_speed, desired_ending_speed);
				m_deceleration_distance = FLOOR(target_distance, _valid_real_epsilon);
			}

			if (dot_product3d(&movement_vector, aiming) > k_sine_5_degrees * velocity_magnitude && current_velocity_magnitude != 0.0f)
			{
				real deceleration;

				match_assert(THIS_FILE, 283, k_deceleration_ticks>_valid_real_epsilon);
				match_assert(THIS_FILE, 284, m_started_decelerating);

				deceleration = m_deceleration_speed / (real)(k_deceleration_ticks + 1.0f);
				match_assert(THIS_FILE, 288, deceleration>0.0f);

				if (velocity_magnitude > _valid_real_epsilon)
				{
					point_from_line3d((real_point3d const *)&current_velocity_per_tick, &movement_vector, (-MIN(deceleration, velocity_magnitude)), (real_point3d *)&physics_output->new_velocity);
					scale_vector3d(&physics_output->new_velocity, game_seconds_to_ticks_real(1.0f), &physics_output->new_velocity);
					m_time_to_target = (long)(target_distance / projected_distance_to_decelerate - 0.5f);
				}
				else
				{
					finished = true;
					m_time_to_target = 0;
				}
			}
			else
			{
				real acceleration = (m_deceleration_speed + desired_ending_speed) / k_deceleration_ticks;

				point_from_line3d((real_point3d const *)&current_velocity_per_tick, &movement_vector, (-MIN(acceleration, velocity_magnitude)), (real_point3d *)&physics_output->new_velocity);
				if (velocity_magnitude - acceleration + _valid_real_epsilon < desired_ending_speed)
				{
					finished = true;
					m_time_to_target = 0;
				}
			}
		}
		else if (counter < 2.0f + k_acceleration_ticks)
		{
			real distance_left_to_accelerate;
			real remaining_distance;
			real time_estimate;

			match_assert(THIS_FILE, 321, k_acceleration_ticks>_valid_real_epsilon);

			point_from_line3d((real_point3d const *)&current_velocity_per_tick, &m_target_vector, MIN(standard_acceleration_per_tick, FLOOR(maximum_speed_per_tick - FLOOR(current_speed_towards_target_per_tick, 0.0f), 0.0f)), (real_point3d *)&physics_output->new_velocity);
			scale_vector3d(&physics_output->new_velocity, game_seconds_to_ticks_real(1.0f), &physics_output->new_velocity);
			match_assert(THIS_FILE, 328, maximum_speed_per_tick>=_valid_real_epsilon);

			distance_left_to_accelerate = 0.5f * maximum_speed_per_tick * (k_acceleration_ticks - counter - 0.5f);
			remaining_distance = target_distance - (distance_left_to_accelerate + projected_distance_to_decelerate);
			time_estimate = k_acceleration_ticks - counter + k_deceleration_ticks + remaining_distance / maximum_speed_per_tick;
			m_time_to_target = (long)(time_estimate + 0.5f);
		}
		else if (!m_started_decelerating)
		{
			physics_output->new_velocity = current_velocity_per_tick;
			scale_vector3d(&physics_output->new_velocity, game_seconds_to_ticks_real(1.0f), &physics_output->new_velocity);
			match_assert(THIS_FILE, 342, maximum_speed_per_tick>_valid_real_epsilon);

			m_time_to_target = (long)((target_distance - projected_distance_to_decelerate) / maximum_speed_per_tick + k_deceleration_ticks - 0.5f);
		}
	}

	m_counter++;
	match_assert(THIS_FILE, 353, m_has_target||m_time_to_target==0);

	SET_BIT(physics_output->flags, s_character_physics_update_output_datum::_mode_failed_bit, distance > k_maximum_melee_distance || finished || m_time_to_target <= 0 || m_counter >= m_maximum_counter + 6);
}

static real calculate_maximum_speed_per_tick(real distance, bool uber_dash)
{
	real maximum_speed = uber_dash ? k_uber_dash_maximum_speed : k_maximum_speed;

	return _tmpl_PIN<real>((k_acceleration_ticks + k_deceleration_ticks) / (2.0f + k_acceleration_ticks + k_deceleration_ticks) * distance * 0.5f, _valid_real_epsilon, game_tick_length() * maximum_speed);
}

static real calculate_standard_acceleration_per_tick(real maximum_speed_per_tick)
{
	return maximum_speed_per_tick / k_acceleration_ticks;
}

static real calculate_standard_deceleration_per_tick(real maximum_speed_per_tick)
{
	return maximum_speed_per_tick / k_deceleration_ticks;
}

static real calculate_distance_to_accelerate(real maximum_speed_per_tick)
{
	return ((k_acceleration_ticks + 1.0f) * maximum_speed_per_tick) / 2.0f;
}

static real calculate_distance_to_decelerate(real speed_per_tick, real deceleration_per_tick)
{
	return ((speed_per_tick - deceleration_per_tick) * k_deceleration_ticks) / 2.0f;
}

static real calculate_time_estimate(real maximum_speed_per_tick, real distance, real distance_to_accelerate, real distance_to_decelerate)
{
	real time_estimate = k_acceleration_ticks + k_deceleration_ticks;

	distance = FLOOR(distance - distance_to_accelerate - distance_to_decelerate, 0.0f);
	if (maximum_speed_per_tick > _valid_real_epsilon)
	{
		time_estimate += distance / maximum_speed_per_tick;
	}

	return time_estimate;
}

void c_character_physics_mode_melee_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *character_physics_move_input_datum)
{
}

void c_character_physics_mode_melee_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->melee.has_target && physics_input->melee.target_distance >= k_minimum_animation_distance)
	{
		physics_output->animation_state = s_character_physics_update_output_datum::_state_move_front;
	}
}

void c_character_physics_mode_melee_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
}

long c_character_physics_mode_melee_datum::get_time_to_target() const
{
	return m_time_to_target;
}

void c_character_physics_mode_melee_datum::set_maximum_distance(real maximum_distance)
{
	m_maximum_distance = maximum_distance;
}

void c_character_physics_mode_melee_datum::set_uber_dash(bool uber_dash)
{
	m_uber_dash = uber_dash;
}

bool c_character_physics_mode_melee_datum::is_uber_dash() const
{
	return m_uber_dash;
}

bool c_character_physics_mode_melee_datum::has_target() const
{
	return m_has_target;
}

void c_character_physics_mode_melee_datum::set_initial_aiming_vector(real_vector3d const *initial_aiming_vector)
{
	m_initial_aiming_vector = *initial_aiming_vector;
}

real_vector3d const *c_character_physics_mode_melee_datum::get_initial_aiming_vector() const
{
	return &m_initial_aiming_vector;
}
