#ifndef __PARTICLE_LOCATION_H__
#define __PARTICLE_LOCATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- forward declarations */

class c_particle_state_list;
class c_particle_system;
class c_particle_system_definition;

/* ---------- classes */

class c_particle_location
{
public:
	enum
	{
		k_maximum_particle_locations = 256
	};

	static void initialize_for_game(void);
	static void initialize_for_map(void);
	static void dispose_from_map(void);
	static void dispose_from_game(void);
	static long create(void);
	static void destroy(long location_index);

	static c_particle_location *get(long location_index)
	{
		return DATUM_GET(g_particle_location_data_array, location_index, c_particle_location);
	}

	void update(c_particle_system *parent_system, c_particle_system_definition const *system_def, real dt);
	void pulse(real dt, c_particle_system *parent_system, c_particle_state_list *particle_states, real_matrix4x3 const *parent_orientation, bool first_person);
	void pulse_location(c_particle_system *parent_system, real_matrix4x3 const *parent_orientation, bool first_person);
	void add_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, real_point3d const &position, real_vector3d const &velocity);
	void initialize(c_particle_system *parent_system, real_point3d const &position);
	long get_active_particle_count(void) const;
	void add_to_list(long *head, long *tail);
	void mark_as_visible(void);
	bool get_was_visible_last_frame(void) const;

	bool get_first_person(void) const
	{
		return m_first_person != 0;
	}

	real get_random_seed(void) const
	{
		return m_random_seed * (1.0f / UNSIGNED_CHAR_MAX);
	}

	long get_first_emitter(void) const
	{
		return m_emitter_list_head;
	}

	long get_next_location(void) const
	{
		return m_next_sibling_index;
	}

	real_point3d const *get_position(void) const
	{
		return &m_position;
	}

	real get_lod_amount(void) const
	{
		return m_lod_amount;
	}

	real_point3d const *get_bounding_sphere_center(void) const
	{
		return &m_bounding_sphere_center;
	}

	real get_bounding_sphere_radius(void) const
	{
		return m_bounding_sphere_radius;
	}

private:
	short m_identifier;
	byte m_first_person;
	byte m_random_seed;
	long m_emitter_list_head;
	long m_emitter_list_tail;
	long m_next_sibling_index;
	real_point3d m_position;
	real m_lod_amount;
	real_point3d m_bounding_sphere_center;
	real m_bounding_sphere_radius;
	long m_last_visible_frame_index;

	static s_data_array *g_particle_location_data_array;
};

#endif // __PARTICLE_LOCATION_H__
