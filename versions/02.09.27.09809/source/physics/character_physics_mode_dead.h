#ifndef __CHARACTER_PHYSICS_MODE_DEAD_H__
#define __CHARACTER_PHYSICS_MODE_DEAD_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct s_character_physics_move_input_datum;
struct s_character_physics_move_output_datum;
struct s_character_physics_update_input_datum;
struct s_character_physics_update_output_datum;

/* ---------- types */

class c_character_physics_mode_dead_datum
{
public:
	void initialize();
	void notify_entered_ragdoll();
	real get_ragdoll_transition_fraction();
	real get_ragdoll_z_offset_fraction();
	void dispose();
	void update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	bool can_relax() const;
	bool on_relaxable_surface() const;
	void snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input);
	void update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void exit_localized_resting_physics(long object_index);
	long get_localized_resting_physics_object();
	void set_death_node_acceleration(long death_node_index, real_vector3d const *death_node_acceleration);
	bool get_death_node_acceleration(long *node_index, real_vector3d *death_node_acceleration);
	void move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input);
	void notify_off_ground();
	long get_dead_size() const;
	real_vector3d const *get_resting_surface_normal() const;

private:
	real_vector3d m_resting_surface_normal;
	byte m_on_restable_slope_ticks;
	byte m_contact_with_ground_ticks;
	byte m_relaxation_ticks;
	byte m_active_ticks;
	byte m_near_zero_velocity_ticks;
	bool m_on_fixed_surface;
	bool m_on_conveyor_belt;
	byte m_dead_size;
	long m_localized_resting_physics_object_index;
	long m_localized_resting_physics_node_index;
	real_matrix4x3 m_localized_resting_physics_matrix;
	real_vector3d m_local_physics_last_velocity;
	long m_z_transition_start_time;
	long m_time_of_death_node_acceleration;
	long m_death_node_index;
	real_vector3d m_death_node_acceleration;
};

#endif // __CHARACTER_PHYSICS_MODE_DEAD_H__
