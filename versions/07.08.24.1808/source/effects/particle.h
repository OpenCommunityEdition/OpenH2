#ifndef __PARTICLE_H__
#define __PARTICLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- forward declarations */

struct s_effect_vector;
class c_particle_collision_event;

/* ---------- types */

struct s_particle_information
{
	long m_emitter_count;
	long m_allocated_particle_count;
	long m_active_particle_count;
	long m_physics_particle_count;
	long m_colliding_particle_count;
	long m_collision_particle_count;
};

/* ---------- classes */

class c_particle
{
public:
	enum
	{
		k_random_seed_count_per_particle = 4,
		k_max_particles = 1024
	};

	enum
	{
		_particle_flag_deleted_bit = 0,
		_particle_flag_colliding_bit,
		_particle_flag_spawned_bit,
		_particle_flag_at_rest_bit,
		_particle_flag_potentially_at_rest_bit,
		k_particle_flag_count
	};

	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	static long allocate()
	{
		return datum_new(g_memory_pool);
	}

	static void deallocate(long particle_index)
	{
		datum_delete(g_memory_pool, particle_index);
	}

	static c_particle *get(long particle_index)
	{
		return DATUM_GET(g_memory_pool, particle_index, c_particle);
	}

	static c_particle *try_get(long particle_index)
	{
		return (c_particle *)datum_try_and_get(g_memory_pool, particle_index);
	}

	void play_effect(long particle_definition_index, unsigned long effect_type, long effect_index, c_particle_collision_event const *collision_event) const;
	void build_common_effect_vectors(c_particle_collision_event const *collision_event, s_effect_vector *effect_vectors) const;

	void kill()
	{
		SET_FLAG(m_flags, _particle_flag_deleted_bit, true);
	}

	bool get_is_deleted() const
	{
		return TEST_FLAG(m_flags, _particle_flag_deleted_bit);
	}

	bool get_is_at_rest() const
	{
		return TEST_FLAG(m_flags, _particle_flag_at_rest_bit);
	}

	bool get_can_update() const
	{
		return !TEST_MASK(m_flags, FLAG(_particle_flag_deleted_bit) | FLAG(_particle_flag_at_rest_bit)) && m_age <= 1.0f;
	}

	short m_identifier;
	unsigned short m_flags : 13;
	unsigned short m_collision_countdown : 3;
	long m_next_particle;
	real m_age;
	real m_inverse_lifespan;
	real m_emission_time;
	unsigned short m_random_seed[k_random_seed_count_per_particle];
	real_point3d m_position;
	real_vector3d m_velocity;
	real m_angular_velocity;
	real m_rotation;
	pixel32 m_tint_color;

	static s_particle_information g_particle_information;

private:
	real calculate_effect_scale() const;
	void spawn_effect(long effect_definition_index, c_particle_collision_event const *collision_event) const;
	void spawn_sound(long sound_definition_index, c_particle_collision_event const *collision_event) const;
	void spawn_material_effect(long particle_definition_index, long material_effects_definition_index, c_particle_collision_event const *collision_event) const;

	static s_data_array *g_memory_pool;
};

#endif // __PARTICLE_H__
