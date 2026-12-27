#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "objects/object_early_movers.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_melee.h"

/* ---------- constants */

/* ---------- prototypes */

real calculate_maximum_speed_per_tick(real distance, bool uber_dash);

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

real calculate_maximum_speed_per_tick(real distance, bool uber_dash)
{
	real maximum_speed = uber_dash ? k_uber_dash_maximum_speed : k_maximum_speed;

	return _tmpl_PIN<real>((k_acceleration_ticks + k_deceleration_ticks) / (2.0f + k_acceleration_ticks + k_deceleration_ticks) * distance * 0.5f, _valid_real_epsilon, game_tick_length() * maximum_speed);
}

void c_character_physics_mode_melee_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (physics_input->melee.has_target && physics_input->melee.target_distance >= k_minimum_animation_distance)
	{
		physics_output->animation_state = s_character_physics_update_output_datum::_state_move_front;
	}
}

void c_character_physics_mode_melee_datum::set_maximum_distance(real maximum_distance)
{
	m_maximum_distance = maximum_distance;
}

void c_character_physics_mode_melee_datum::set_initial_aiming_vector(real_vector3d const *initial_aiming_vector)
{
	m_initial_aiming_vector = *initial_aiming_vector;
}

void c_character_physics_mode_melee_datum::dispose()
{
}

void c_character_physics_mode_melee_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *character_physics_move_input_datum)
{
}

void c_character_physics_mode_melee_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
}

bool c_character_physics_mode_melee_datum::has_target() const
{
	return m_has_target;
}
