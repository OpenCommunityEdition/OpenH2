#ifndef __CHARACTER_PHYSICS_MODE_MELEE_H__
#define __CHARACTER_PHYSICS_MODE_MELEE_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct s_character_physics_move_input_datum;
struct s_character_physics_move_output_datum;
struct s_character_physics_update_input_datum;
struct s_character_physics_update_output_datum;

/* ---------- types */

class c_character_physics_mode_melee_datum
{
public:
	void initialize();
	void dispose();
	void update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *character_physics_move_input_datum);
	void update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input);
	long get_time_to_target() const;
	void set_maximum_distance(real maximum_distance);
	void set_uber_dash(bool uber_dash);
	bool is_uber_dash() const;
	bool has_target() const;
	void set_initial_aiming_vector(real_vector3d const *initial_aiming_vector);
	real_vector3d const *get_initial_aiming_vector() const;

private:
	void update_internal(s_character_physics_update_output_datum *physics_output, bool has_target, real distance, real_vector3d const *target_velocity, real_point3d const *target_position, real_vector3d const *aiming, real_vector3d const *velocity, real_point3d const *position);

	long m_time_to_target;
	long m_counter;
	long m_maximum_counter;
	bool m_uber_dash;
	bool m_has_target;
	bool m_limited_travel;
	real_point3d m_initial_position;
	real_vector3d m_target_velocity_offset;
	real m_initial_target_velocity_dot_vector;
	real m_target_distance;
	real_point3d m_target_position;
	real_vector3d m_target_vector;
	real m_maximum_distance;
	bool m_started_decelerating;
	real m_deceleration_speed;
	real m_deceleration_distance;
	real_vector3d m_initial_aiming_vector;
};

#endif // __CHARACTER_PHYSICS_MODE_MELEE_H__
