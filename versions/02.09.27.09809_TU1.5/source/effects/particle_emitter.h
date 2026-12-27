#ifndef __PARTICLE_EMITTER_H__
#define __PARTICLE_EMITTER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_emitter_definition;
class c_particle_location;
class c_particle_state_list;
class c_particle_system;
class c_particle_system_definition;

/* ---------- classes */

class c_particle_emitter
{
public:
	enum
	{
		k_maximum_particle_emitters = 256
	};

	static void initialize_for_game(void);
	static void initialize_for_map(void);
	static void dispose_from_map(void);
	static void dispose_from_game(void);
	static long create(void);
	static void destroy(long emitter_index);

	static c_particle_emitter *get(long emitter_index)
	{
		return DATUM_GET(g_particle_emitter_data_array, emitter_index, c_particle_emitter);
	}

	void update(c_particle_system *parent_system, c_particle_location *parent_location, c_particle_system_definition const *system_def, c_particle_emitter_definition const *emitter_def, real dt, real_rectangle3d *bounds);
	void pulse(real dt, c_particle_system *parent_system, c_particle_emitter_definition const *emitter_def, c_particle_state_list *particle_states, real_matrix4x3 const *parent_orientation, unsigned long tint_color);
	void pulse_location(c_particle_emitter_definition const *emitter_def, real_matrix4x3 const *parent_orientation);
	void add_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, real_point3d const &position, real_vector3d const &velocity, unsigned long tint_color);
	void kill_particle(c_particle_system *parent_system, c_particle *particle);
	void release_particles(void);
	void add_to_list(long *head, long *tail);
	void get_render_orientation(real_matrix3x3 const **orientation, real_point3d const **position, bool first_person, real_matrix3x3 *orientation_buffer, real_point3d *position_buffer) const;

	unsigned short get_particle_count(void) const
	{
		return m_particle_count;
	}

	long get_particle_list(void) const
	{
		return m_particle_list_head;
	}

	long get_next_emitter(void) const
	{
		return m_next_sibling_index;
	}

	real_matrix3x3 const *get_orientation(void) const
	{
		return &m_orientation;
	}

	real_point3d const *get_position(void) const
	{
		return &m_position;
	}

private:
	void spawn_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, c_particle_emitter_definition const *emitter_def, unsigned long tint_color, real particle_t, real dt, real scale);

	short m_identifier;
	unsigned short m_particle_count;
	long m_particle_list_head;
	long m_next_sibling_index;
	real m_particle_accumulator;
	real_matrix3x3 m_orientation;
	real_point3d m_position;
	real_point3d m_previous_position;

	static s_data_array *g_particle_emitter_data_array;
};

#endif // __PARTICLE_EMITTER_H__
