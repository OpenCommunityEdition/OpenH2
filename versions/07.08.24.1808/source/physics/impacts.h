#ifndef __IMPACTS_H__
#define __IMPACTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "physics/physics_model_definitions.h"

/* ---------- constants */

#define IMPACTS_H "e:\\h2v\\main\\source\\physics\\impacts.h"

enum
{
	k_maximum_impacts_per_havok_component = 15
};

/* ---------- macros */

#define impact_get(impact_datum_index) (DATUM_GET(g_impact_data, impact_datum_index, c_impact))

/* ---------- forward declarations */

struct s_data_array;
struct s_sound_location;

/* ---------- types */

class c_impact
{
public:
	enum e_states
	{
		_state_collision = 0,
		_state_contact,
		_first_looping_state,
		_state_rolling = _first_looping_state,
		_state_grinding,
		_last_looping_state = _state_grinding,

		k_state_count
	};

	enum
	{
		k_maximum_impact_count = 32
	};

	enum e_flags
	{
		_flag_active_bit = 0,
		_flag_havok_component_b_is_dominant_bit,

		k_flag_count
	};

	struct s_contact_description
	{
		bool new_contact;
		long havok_component_index_a;
		long rigid_body_index_a;
		c_global_material_type global_material_a;
		long havok_component_index_b;
		long rigid_body_index_b;
		c_global_material_type global_material_b;
		real_point3d world_space_position;
		real_vector3d normal;
		long vehicle_friction_point_index;
		bool vehicle_friction_point_sound_only;
		s_physics_model_constraint_reference constraint_reference;
	};

	static void initialize_contact_description(s_contact_description *description, bool new_contact, long havok_component_index_a, long rigid_body_index_a, c_global_material_type global_material_a, long havok_component_index_b, long rigid_body_index_b, c_global_material_type global_material_b, real_point3d const *world_space_position, real_vector3d const *normal, long vehicle_friction_point_index, s_physics_model_constraint_reference const *constraint_reference)
	{
		match_assert(IMPACTS_H, 271, description != NULL);
		match_assert(IMPACTS_H, 272, world_space_position != NULL);
		match_assert(IMPACTS_H, 273, normal != NULL);

		description->new_contact = new_contact;
		description->havok_component_index_a = havok_component_index_a;
		description->rigid_body_index_a = rigid_body_index_a;
		description->global_material_a = global_material_a;
		description->havok_component_index_b = havok_component_index_b;
		description->rigid_body_index_b = rigid_body_index_b;
		description->global_material_b = global_material_b;
		description->world_space_position = *world_space_position;
		description->normal = *normal;
		description->vehicle_friction_point_index = vehicle_friction_point_index;
		description->vehicle_friction_point_sound_only = false;

		if (constraint_reference == NULL)
		{
			description->constraint_reference.constraint_type = NONE;
			description->constraint_reference.constraint_type_index = NONE;
		}
		else
		{
			description->constraint_reference = *constraint_reference;
		}
	}

	bool includes_point(s_contact_description const *contact_description, bool spatial_check);
	static bool included_in_impact_material(long havok_component_index, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2);
	static bool included_in_impact_type(long havok_component_index_a1, long havok_component_index_a2, long havok_component_index_b1, long havok_component_index_b2, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2, long vehicle_friction_point_index_a, long vehicle_friction_point_index_b, bool vehicle_friction_point_sound_only_a, bool vehicle_friction_point_sound_only_b, long constraint_type_index_a, long constraint_type_index_b);
	static bool included_in_impact_space(real_point3d const *position_a, real_vector3d const *normal_a, real_point3d const *position_b, real_vector3d const *normal_b, real *distance_squared);
	static bool passes_the_biped_test(long havok_component_index_a, long havok_component_index_b, real_point3d const *position, real_vector3d const *normal);
	long get_reference_count() const;
	void add_reference(long impact_datum_index);
	void remove_reference(long impact_datum_index);
	c_global_material_type get_global_material_index_a() const;
	c_global_material_type get_global_material_index_b() const;
	e_states get_state() const;
	long get_vehicle_friction_point_index() const;
	bool get_vehicle_friction_point_sound_only() const;
	void calculate_effect_parameters(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b, real_point3d *rectangle_center, real_vector3d *rectangle_forward, real_vector3d *rectangle_up, real_vector3d *rectangle_left, real *half_x_dimension, real *half_y_dimension, bool render_debug);

	long get_havok_component_index_a() const
	{
		return m_havok_component_index_a;
	}

	long get_havok_component_index_b() const
	{
		match_assert(IMPACTS_H, 309, get_reference_count()!=0);
		return m_havok_component_index_b;
	}

	bool is_between_pair_of_dynamic_rigid_bodies() const
	{
		return m_havok_component_index_b != NONE;
	}

	void update(long impact_datum_index);
	void update_state(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b);
	void queue_collision(real scale);
	void update_effects(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b);
	bool can_impulse_state_interupt_looping_state(long looping_state, real looping_scale, long impulse_state, real impulse_scale);
	void update_score();
	bool is_managing_effect() const;
	bool recently_played_impulse_effect() const;
	void update_looping_sound(s_sound_location *sound_source, real *scale);
	void update_vehicle_impact(long impact_datum_index, s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking);
	void update_vehicle_impact_sound_only(long impact_datum_index);
	void render_debug(long impact_datum_index);
	real_point3d const *get_world_space_position() const;
	real_vector3d const *get_normal() const;
	real get_score() const;
	static real calculate_score(real_point3d const *position, e_states state);

private:
	friend long impact_new(s_contact_description const *contact_description, e_states state);
	friend void impact_delete(long impact_datum_index);
	friend void impacts_update();
	friend void impacts_quicksort();

	void calculate_impact_matrix(long havok_component_index, real_matrix3x3 *matrix);
	void calculate_rigid_body_indexes(long impact_datum_index, long *rigid_body_index_a, long *rigid_body_index_b);
	void update_rigid_body_space_positions(real_point3d const *world_space_position, long rigid_body_index_a, long rigid_body_index_b);
	static bool is_b_dominant_body(long havok_component_index_a, long havok_component_index_b);
	static void get_material_effects(long havok_component_index, long vehicle_friction_point_index, real_vector3d const *normal, e_sweetener_size sweetener_size, bool is_between_pair_of_dynamic_rigid_bodies, real_point3d const *origin, c_global_material_type object_material_type, c_global_material_type surface_material_type, e_states state, long *sound_definition_index, long *effect_definition_index, long *sweetener_sound_definition_index, long *sweetener_effect_definition_index, long *secondary_sound_definition_index, long *secondary_effect_definition_index);
	void get_material_effects(real_point3d const *origin, c_global_material_type global_material_index_a, c_global_material_type global_material_index_b, e_states state, long *sound_definition_index, long *effect_definition_index, long *sweetener_sound_definition_index, long *sweetener_effect_definition_index, long *secondary_sound_definition_index, long *secondary_effect_definition_index);
	void halt_managed_effects(bool halt_visual_effects, bool halt_sound_effects);
	static real get_impact_state_score_scale(e_states state);

	short identifier;
	byte m_flags;
	char m_score_sorted_order;
	real m_score;
	short m_reference_count;
	char m_ticks_unreferenced;
	char m_sweetener_size;
	char m_state;
	char m_vehicle_friction_point_index;
	bool m_vehicle_friction_point_sound_only;
	bool m_vehicle_friction_point_breaking;
	char m_ticks_at_collision_state;
	bool m_queued_collision;
	real m_best_collision_scale;
	real m_queued_collision_scale;
	char m_ticks_at_impulse_effect_state;
	char m_looping_effect_state;
	char m_ticks_at_looping_effect_state;
	char m_desired_looping_effect_state;
	char m_ticks_desiring_looping_effect_state;
	long m_havok_component_index_a;
	long m_havok_component_index_b;
	c_global_material_type m_global_material_index_a;
	c_global_material_type m_global_material_index_b;
	long m_looping_sound_index_a;
	long m_looping_sound_index_b;
	long m_effect_index_a;
	long m_effect_index_b;
	real m_collision_magnitude;
	real m_grinding_magnitude;
	real m_grinding_scale;
	real m_rolling_scale;
	real_vector3d m_effect_direction;
	real_vector3d m_normal;
	real_point3d m_world_space_position;
	real_point3d m_rigid_body_space_position_a;
	real_point3d m_rigid_body_space_position_b;
	real m_last_pre_simulation_velocity_squared_maximum;
	char m_last_pre_simulation_velocity_squared_age;
	char m_ticks_at_looping_state;
	long m_last_collision_effect_game_time;
	real m_last_collision_effect_scale;
	s_physics_model_constraint_reference m_constraint_reference;
};

/* ---------- prototypes */

void impacts_update();
void impacts_initialize();
void impacts_dispose();
void impacts_initialize_global_allocations();
void impacts_dispose_global_allocations();
void impacts_initialize_for_new_map();
void impacts_dispose_from_old_map();
void impacts_initialize_for_new_structure_bsp();
void impacts_dispose_from_old_structure_bsp();
void impacts_flush();
void impacts_render_debug();
void impacts_create_constraint_impacts_for_havok_component(long havok_component_index);
long impact_array_impact_count(long impact_array_index);
long impact_array_impact_get(long impact_array_index, long impact_array_impact_index);
void impact_delete(long impact_datum_index);
long impacts_get_highest_score_datum_index();
void impacts_pop_highest_score_datum_index();
long impact_new(c_impact::s_contact_description const *contact_description, c_impact::e_states state);
long impact_array_new();
void impact_array_delete(long impact_array_index);
void impact_array_add_impact(long impact_array_index, long impact_datum_index);
void impact_array_remove_impact(long impact_array_index, long impact_datum_index);

/* ---------- globals */

extern s_data_array *g_impact_data;

#endif // __IMPACTS_H__
