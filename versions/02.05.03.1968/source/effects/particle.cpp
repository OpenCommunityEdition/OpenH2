/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle.h"
#include "effects/particle_system.h"
#include "math/real_math.h"
#include "memory/memory_pool.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\particle.cpp"

/* ---------- globals */

s_particle_information c_particle::g_particle_information;
memory_pool *c_particle::g_memory_pool = NULL;

/* ---------- public code */

void c_particle::initialize_for_game()
{
	match_vassert(THIS_FILE, 27, g_memory_pool == NULL, "c_particle::initialize_for_map()- called before dispose called");
	g_memory_pool = game_state_memory_pool_new("particles", k_max_particles * sizeof(c_particle));
	match_vassert(THIS_FILE, 31, g_memory_pool != NULL, "c_particle::initialize_for_map()- failed to allocate memory pool");
	memory_pool_toggle_reference_tracking(g_memory_pool, false);
}

void c_particle::initialize_for_map()
{
	memory_pool_clear(g_memory_pool);
}

void c_particle::dispose_from_map()
{
	memory_pool_clear(g_memory_pool);
}

void c_particle::dispose_from_game()
{
	g_memory_pool = NULL;
}

c_particle *c_particle::allocate(unsigned long particle_count)
{
	c_particle *particles;

	match_vassert(THIS_FILE, 58, g_memory_pool != NULL, "c_particle::allocate()- must call c_particle::initialize_for_map first");

	particles = NULL;
	if (particle_count > 0)
	{
		if (!memory_pool_block_allocate(g_memory_pool, (void **)&particles, particle_count * sizeof(c_particle)))
		{
			particles = NULL;
		}
	}

	return particles;
}

void c_particle::deallocate(c_particle *particles)
{
	match_vassert(THIS_FILE, 78, g_memory_pool != NULL, "c_particle::deallocate()- must call c_particle::initialize_for_map first");

	if (particles != NULL)
	{
		void *reference = particles;

		memory_pool_block_free(g_memory_pool, &reference);
	}
}

void c_particle::update_attached_systems(long effect_index, real_matrix4x3 const *world_orientation)
{
	if (m_first_attached_system_index != NONE)
	{
		real_vector3d forward = m_velocity;
		real_matrix4x3 matrix;

		normalize3d(&forward);
		matrix4x3_rotation_from_vectors(&matrix, &forward, global_up3d);
		cross_product3d(&matrix.forward, &matrix.left, &matrix.up);
		matrix.position = m_position;

		long particle_system_index = m_first_attached_system_index;

		while (particle_system_index != NONE)
		{
			c_particle_system *particle_system = c_particle_system::get(particle_system_index);
			long next_particle_system_index = particle_system->get_next_sibling();

			if (!particle_system->update(&matrix, 1.0f))
			{
				particle_system->remove_from_list(&m_first_attached_system_index, &m_last_attached_system_index);
				c_particle_system::destroy(particle_system_index);
			}

			particle_system_index = next_particle_system_index;
		}
	}
}
