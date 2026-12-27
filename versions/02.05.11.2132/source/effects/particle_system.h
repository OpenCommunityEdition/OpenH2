#ifndef __PARTICLE_SYSTEM_H__
#define __PARTICLE_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/emitter_definitions.h"
#include "effects/particle_definitions.h"
#include "effects/particle_system_definitions.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

class c_particle;

/* ---------- classes */

class c_particle_system
{
public:
	enum
	{
		k_random_seed_count_per_particle_system = 2,
		k_max_variables = 16,
		k_max_allowed = 128
	};

	enum
	{
		_system_enabled_bit = 0,
		_system_looping_bit,
		_system_orphaned_bit,
		_system_update_particles_bit,
		_system_glow_bit
	};

	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	static long create(c_particle_system_definition const *definition, long effect_index, unsigned long definition_index, long event_index);
	static void destroy(long particle_system_index);

	static c_particle_system *get(long particle_system_index)
	{
		return DATUM_GET(g_particle_system_data_array, particle_system_index, c_particle_system);
	}

	static void submit_systems(long scene_type);

	void initialize(c_particle_system_definition const *definition);
	bool update(real_matrix4x3 const *world_orientation, real delta_time);
	void render(long layer_index, long pass_index) const;

	void add_to_list(long *head, long *tail);
	void remove_from_list(long *head, long *tail);

	void fire_event(unsigned short event_index);
	void kill_particle(c_particle *particle);
	void orphan();

	c_emitter_definition const *get_emitter_definition() const;
	c_particle_definition const *get_particle_definition() const;
	unsigned long get_variable_count() const;
	real get_exported_function(unsigned long index) const;

	void enable()
	{
		SET_FLAG(m_flags, _system_enabled_bit, true);
	}

	void disable()
	{
		SET_FLAG(m_flags, _system_enabled_bit, false);
	}

	bool get_enabled() const
	{
		return TEST_FLAG(m_flags, _system_enabled_bit);
	}

	bool get_looping() const
	{
		return TEST_FLAG(m_flags, _system_looping_bit);
	}

	bool get_is_orphaned() const
	{
		return TEST_FLAG(m_flags, _system_orphaned_bit);
	}

	bool get_update_particles() const
	{
		return TEST_FLAG(m_flags, _system_update_particles_bit);
	}

	bool get_active() const
	{
		return m_particle_count > 0 && get_update_particles() || get_enabled();
	}

	unsigned short get_coordinate_system() const
	{
		return m_coordinate_system;
	}

	long get_effect_index() const
	{
		return m_effect_index;
	}

	real get_age() const
	{
		return m_age;
	}

	real get_lod() const
	{
		return m_lod;
	}

	real get_random_seed(unsigned long index) const
	{
		match_assert("c:\\prophets\\source\\effects\\particle_system.h", 204, index < k_random_seed_count_per_particle_system);

		return m_random_seeds[index];
	}

	real const *get_variables() const
	{
		return m_variables;
	}

	void set_variable(unsigned long index, real value)
	{
		m_variables[index] = value;
	}

	real_matrix4x3 const *get_world_orientation() const
	{
		return &m_world_orientation;
	}

	long get_next_sibling() const
	{
		return m_next_sibling_index;
	}

	long get_previous_sibling() const
	{
		return m_previous_sibling_index;
	}

	/* Which of the effect's locations the system belongs to. */
	long get_location_index() const
	{
		return m_location_index;
	}

	void set_location_index(long location_index)
	{
		m_location_index = location_index;
	}

	void set_location(location const *location_ptr)
	{
		match_assert("c:\\prophets\\source\\effects\\particle_system.h", 242, location_ptr!=NULL);

		m_location = *location_ptr;
	}

	/* The definition the system was created from: in the editor it may change while the system runs. */
	unsigned long get_definition_index() const
	{
		return m_definition_index;
	}

	long get_event_index() const
	{
		return m_event_index;
	}

	c_particle_system_definition const *get_definition() const
	{
		return &m_definition;
	}

private:
	void auto_start();
	void spawn_particle();
	void allocate_particles();
	void release_particles();

	short m_identifier;
	unsigned short m_insertion_index;
	unsigned short m_deletion_index;
	unsigned short m_particle_count;
	unsigned short m_flags;
	unsigned short m_coordinate_system;
	c_particle *m_particles_ptr;
	long m_emitter_definition_index;
	long m_particle_definition_index;
	long m_effect_index;
	real m_age;
	real m_inverse_duration;
	real m_duration;
	real m_lod;
	real m_particles_to_emit;
	real m_random_seeds[k_random_seed_count_per_particle_system];
	real m_variables[k_max_variables];
	real_matrix4x3 m_world_orientation;
	real_vector3d m_emitter_offset;
	long m_next_sibling_index;
	long m_previous_sibling_index;
	long m_location_index;
	location m_location;
	unsigned long m_unused_pad;
	unsigned long m_allocated_particle_count;
	unsigned long m_definition_index;
	long m_event_index;
	c_particle_system_definition m_definition;

	static s_data_array *g_particle_system_data_array;
};

/* ---------- prototypes */

void render_particles(void);

/* ---------- globals */

extern bool render_debug_emitters;
extern bool render_debug_particles;
extern bool render_particle_systems_enabled;

#endif // __PARTICLE_SYSTEM_H__
