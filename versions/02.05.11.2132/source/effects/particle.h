#ifndef __PARTICLE_H__
#define __PARTICLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct memory_pool;
struct real_matrix4x3;

/* ---------- types */

struct s_particle_information
{
	long m_system_count;
	long m_allocated_particle_count;
	long m_active_particle_count;
	long m_physics_particle_count;
	long m_colliding_particle_count;
};

/* ---------- classes */

class c_particle
{
public:
	enum
	{
		k_random_seed_count_per_particle = 2,
		k_max_particles = 4096
	};

	enum
	{
		_particle_flag_deleted_bit = 0,
		_particle_flag_colliding_bit,
		k_particle_flag_count
	};

	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	static c_particle *allocate(unsigned long particle_count);
	static void deallocate(c_particle *particles);

	void update_attached_systems(long effect_index, real_matrix4x3 const *world_orientation);

	unsigned long m_flags;
	real m_age;
	real m_inverse_lifespan;
	real m_emission_time;
	real m_random_seeds[k_random_seed_count_per_particle];
	real_point3d m_position;
	real_vector3d m_velocity;
	long m_first_attached_system_index;
	long m_last_attached_system_index;
	byte unknown38[0x4];

	static s_particle_information g_particle_information;

private:
	static memory_pool *g_memory_pool;
};

#endif // __PARTICLE_H__
