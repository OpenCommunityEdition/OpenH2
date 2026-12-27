#ifndef __PARTICLE_SYSTEM_DEFINITIONS_H__
#define __PARTICLE_SYSTEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_property_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_definition_interface;
class c_particle_movement_definition;
class c_particle_state_list;
class c_particle_system;

/* ---------- classes */

class c_particle_emitter_definition
{
public:
	enum
	{
		_emission_shape_sprayer = 0,
		_emission_shape_disc,
		_emission_shape_globe,
		_emission_shape_implode,
		_emission_shape_tube,
		_emission_shape_halo,
		_emission_shape_rectangle_contour,
		_emission_shape_rectangle_area,
		_emission_shape_debris,
		_emission_shape_line,
		k_emission_shape_count
	};

	/* Bits of m_constant_properties: these do not change during the life of a particle. */
	enum
	{
		_emitter_property_particle_alpha = 0,
		_emitter_property_particle_tint,
		_emitter_property_particle_size
	};

#ifdef TAG_BUILD
	static void construct(c_particle_emitter_definition *definition);
	static bool postprocess(long tag_index, c_particle_emitter_definition *definition, bool for_editing);
#endif

	c_particle_movement_definition const *get_particle_movement(void) const;
	void initialize_particle(c_particle_state_list const *particle_states, c_particle *particle, c_particle_system const *system) const;
	void initialize_particle_simple(c_particle_state_list *particle_states, c_particle *particle, c_particle_system const *system, real_point3d const &position, real_vector3d const &direction) const;
	void evaluate_constant_particle_color(c_particle_state_list const *particle_states, real_argb_color *result) const;
	void evaluate_variable_particle_color(c_particle_state_list const *particle_states, real_argb_color *result) const;
	real get_max_particle_lifespan(void) const;
	real get_max_particle_size(void) const;
	real get_max_emission_rate(void) const;

	bool get_is_property_constant(long property_index) const
	{
		return TEST_BIT(m_constant_properties, property_index);
	}

	unsigned long get_used_particle_states(void) const
	{
		return m_used_particle_states;
	}

	real calc_particle_size(c_particle_state_list const *particle_states) const
	{
		return m_particle_size.evaluate(particle_states);
	}

	real_vector3d const &get_translational_offset(void) const
	{
		return m_translational_offset;
	}

	real_euler_angles2d const &get_rotation(void) const
	{
		return m_rotation;
	}

	real calc_emission_rate(c_particle_state_list const *particle_states) const
	{
		real particles_per_tick = m_emission_rate.evaluate(particle_states);

		return particles_per_tick * 30.0f;
	}

	long get_emission_shape(void) const
	{
		return m_emission_shape;
	}

private:
	tag_reference m_particle_movement;
	c_particle_property m_emission_rate;
	c_particle_property m_particle_lifespan;
	c_particle_property m_particle_velocity;
	c_particle_property m_particle_angular_velocity;
	c_particle_property m_particle_size;
	c_particle_property m_particle_tint;
	c_particle_property m_particle_alpha;
	long m_emission_shape;
	c_particle_property m_emission_radius;
	c_particle_property m_emission_angle;
	real_vector3d m_translational_offset;
	real_euler_angles2d m_rotation;
	unsigned long m_constant_properties;
	unsigned long m_used_particle_states;
};

class c_particle_system_definition
{
public:
	enum
	{
		_particle_system_glow_bit = 0,
		_particle_system_cinematics_bit,
		_particle_system_looping_particle_bit,
		_particle_system_disabled_for_debugging_bit,
		_particle_system_inherit_effect_velocity_bit,
		_particle_system_invisible_bit,
		_particle_system_render_when_zoomed_bit,
		_particle_system_spread_between_ticks_bit,
		_particle_system_persistent_particle_bit,
		_particle_system_expensive_visibility_bit,
		k_particle_system_flag_count
	};

#ifdef TAG_BUILD
	enum
	{
		k_maximum_emitters_per_definition = 8,
		k_maximum_particle_systems_per_block = 32
	};

	static bool convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
	static wchar_t *format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
	static bool postprocess(long tag_index, c_particle_system_definition *definition, bool for_editing);
#endif

	enum
	{
		_coordinate_system_world = 0,
		_coordinate_system_local,
		k_coordinate_system_count
	};

	c_particle_definition_interface const *get_particle_definition_interface(void) const;
	bool get_valid(void) const;

#ifdef TAG_BUILD
	long get_particle_index(void) const
	{
		return m_particle.index;
	}
#endif
	real calc_lod_amount(real distance) const;

	bool get_allowed_to_create(void) const
	{
		return !get_disabled_for_debugging();
	}

	long get_location_index(void) const
	{
		return m_location_index;
	}

#ifdef TAG_BUILD
	void set_location_index(long location_index)
	{
		m_location_index = location_index;
	}
#endif

	unsigned short get_coordinate_system(void) const
	{
		return m_coordinate_system;
	}

	unsigned short get_environment(void) const
	{
		return m_environment;
	}

	unsigned short get_disposition(void) const
	{
		return m_disposition;
	}

	unsigned short get_camera_mode(void) const
	{
		return m_camera_mode;
	}

	bool get_glow(void) const
	{
		return TEST_BIT(m_flags, _particle_system_glow_bit);
	}

	bool get_cinematics(void) const
	{
		return TEST_BIT(m_flags, _particle_system_cinematics_bit);
	}

	bool get_looping_particle(void) const
	{
		return TEST_BIT(m_flags, _particle_system_looping_particle_bit);
	}

	bool get_disabled_for_debugging(void) const
	{
		return TEST_BIT(m_flags, _particle_system_disabled_for_debugging_bit);
	}

	bool get_inherit_effect_velocity(void) const
	{
		return TEST_BIT(m_flags, _particle_system_inherit_effect_velocity_bit);
	}

	bool get_invisible(void) const
	{
		return TEST_BIT(m_flags, _particle_system_invisible_bit);
	}

	bool get_render_when_zoomed(void) const
	{
		return TEST_BIT(m_flags, _particle_system_render_when_zoomed_bit);
	}

	bool get_spread_between_ticks(void) const
	{
		return TEST_BIT(m_flags, _particle_system_spread_between_ticks_bit);
	}

	bool get_persistent_particle(void) const
	{
		return TEST_BIT(m_flags, _particle_system_persistent_particle_bit);
	}

	bool get_perform_expensive_visibility(void) const
	{
		return TEST_BIT(m_flags, _particle_system_expensive_visibility_bit);
	}

	short get_sort_bias(void) const
	{
		return m_sort_bias;
	}

	long get_particle_definition_index(void) const
	{
		return m_particle.index;
	}

	long get_emitter_count(void) const
	{
		return m_emitters.count;
	}

	c_particle_emitter_definition const *get_emitter(long emitter_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_emitters, emitter_index, c_particle_emitter_definition const);
	}

private:
	tag_reference m_particle;
	long m_location_index;
	unsigned short m_coordinate_system;
	unsigned short m_environment;
	unsigned short m_disposition;
	unsigned short m_camera_mode;
	short m_sort_bias;
	unsigned short m_flags;
	real m_lod_in_distance;
	real m_lod_in_feather_distance;
	real m_inverse_lod_in_feather_distance;
	real m_lod_out_distance;
	real m_lod_out_feather_distance;
	real m_inverse_lod_out_feather_distance;
	tag_block m_emitters;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition particle_system_definition_block_new;
#endif

#endif // __PARTICLE_SYSTEM_DEFINITIONS_H__
