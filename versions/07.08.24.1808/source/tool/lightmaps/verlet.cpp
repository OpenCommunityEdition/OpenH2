/*
VERLET.CPP

particles and springs in two dimensions, moved with Verlet's method.

Nobody calls this code. The two structures have their names in the program, as the arguments of std::vector; the names of the file, the class, its functions and the fields are ours.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/lightmaps/verlet.h"

/* ---------- code */

long c_verlet_system::add_particle(real_point2d const *position)
{
	s_verlet_particle particle;

	particle.position = *position;
	particle.previous_position = *position;
	particle.acceleration = *global_zero_vector2d;
	m_particles.push_back(particle);

	return m_particles.size() - 1;
}

long c_verlet_system::add_spring(long particle_index0, long particle_index1, real rest_length)
{
	s_verlet_spring spring;

	spring.particle_index0 = particle_index0;
	spring.particle_index1 = particle_index1;
	spring.rest_length = rest_length;
	m_springs.push_back(spring);

	return m_springs.size() - 1;
}

void c_verlet_system::clear_accelerations()
{
	long particle_count = m_particles.size();

	for (long particle_index = 0; particle_index < particle_count; particle_index++)
	{
		m_particles[particle_index].acceleration = *global_zero_vector2d;
	}
}

void c_verlet_system::relax_springs(long iteration_count)
{
	for (long iteration_index = 0; iteration_index < iteration_count; iteration_index++)
	{
		long spring_count = m_springs.size();

		for (long spring_index = 0; spring_index < spring_count; spring_index++)
		{
			s_verlet_spring *spring = &m_springs[spring_index];
			s_verlet_particle *particle0 = &m_particles[spring->particle_index0];
			s_verlet_particle *particle1 = &m_particles[spring->particle_index1];
			real_vector2d delta;

			vector_from_points2d(&particle0->position, &particle1->position, &delta);

			real length = magnitude2d(&delta);
			real difference = (length - spring->rest_length) / length;

			particle0->position.x += delta.i * 0.5f * difference;
			particle0->position.y += delta.j * 0.5f * difference;
			particle1->position.x -= delta.i * 0.5f * difference;
			particle1->position.y -= delta.j * 0.5f * difference;
		}
	}

	long spring_count = m_springs.size();

	for (long spring_index = 0; spring_index < spring_count; spring_index++)
	{
		s_verlet_spring *spring = &m_springs[spring_index];
		s_verlet_particle *particle0 = &m_particles[spring->particle_index0];
		s_verlet_particle *particle1 = &m_particles[spring->particle_index1];
		real_vector2d delta;

		vector_from_points2d(&particle0->position, &particle1->position, &delta);
		spring->length = magnitude2d(&delta);
	}
}

/* The original forgets to add the old position, too. */
void c_verlet_system::move_particles(real delta_time)
{
	long particle_count = m_particles.size();

	for (long particle_index = 0; particle_index < particle_count; particle_index++)
	{
		s_verlet_particle *particle = &m_particles[particle_index];
		real_point2d pos_temp = particle->position;

		particle->position.x = particle->position.x - particle->previous_position.x + particle->acceleration.i * delta_time * delta_time;
		particle->position.y = particle->position.y - particle->previous_position.y + particle->acceleration.j * delta_time * delta_time;
		particle->previous_position = pos_temp;
	}
}
