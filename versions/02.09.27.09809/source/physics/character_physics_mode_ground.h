#ifndef __CHARACTER_PHYSICS_MODE_GROUND_H__
#define __CHARACTER_PHYSICS_MODE_GROUND_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct s_character_physics_move_input_datum;
struct s_character_physics_move_output_datum;
struct s_character_physics_update_input_datum;
struct s_character_physics_update_output_datum;

/* ---------- types */

class c_character_physics_mode_ground_datum
{
public:
	void initialize();
	void dispose();
	void update(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input);
	void update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input);
	void move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input);
	c_global_material_type get_ground_material_type() const;
	real_vector3d const *get_ground_plane() const;
	bool has_ground_plane() const;
	long get_support_havok_component_index() const;
	long get_support_object_index() const;
	long get_support_rigid_body_index() const;
	real_matrix4x3 const *get_support_havok_component_matrix() const;
	real get_landing_velocity();

private:
	void initialize_internal(bool initialize_support_data);
	void update_internal(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input, bool localize_airborne, real_vector3d const *localized_velocity);
	void set_contact(long havok_component_index, long contact_point_index, real_vector3d const *ground_plane);
	bool update_localized_physics_space_linear_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation);
	bool update_ground_velocity(s_character_physics_update_input_datum const *physics_input, real_vector3d *linear_velocity, real_matrix3x3 *rotation);
	bool calculate_ground_contact(s_character_physics_move_input_datum const *physics_input, bool has_localized_physics_velocity, real_vector3d const *linear_velocity_input, real_vector3d *ground_plane, long *primary_contact_point_index, real *landing_velocity, long *bumped_object_index);
	void build_composite_ground_plane(s_character_physics_move_input_datum const *physics_input, bool has_localized_physics_velocity, real_vector3d const *normalized_clipping_velocity, long const *planes, long plane_count, real_vector3d *ground_plane);

	real_vector3d m_last_localized_physics_velocity;
	long m_last_time_animation_velocity;
	real_vector3d m_last_animation_velocity;
	long m_support_havok_component_index;
	long m_support_havok_component_rigid_body_index;
	real_matrix4x3 m_support_havok_component_matrix;
	long m_surface_index;
	long m_support_object_index;
	c_global_material_type m_ground_material_type;
	byte m_ground_physics_update_ticks;
	real_vector3d m_ground_plane;
	real m_landing_velocity;
};

#endif // __CHARACTER_PHYSICS_MODE_GROUND_H__
