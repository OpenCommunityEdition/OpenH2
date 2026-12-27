/*
VERLET.H

particles and springs in two dimensions, moved with Verlet's method.
*/

#ifndef __VERLET_H__
#define __VERLET_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

#include <vector>

/* ---------- types */

struct s_verlet_particle
{
	real_point2d position;
	real_point2d previous_position;
	real_vector2d acceleration;
};

struct s_verlet_spring
{
	long particle_index0;
	long particle_index1;
	real rest_length;
	real length;
};

class c_verlet_system
{
public:
	long add_particle(real_point2d const *position);
	long add_spring(long particle_index0, long particle_index1, real rest_length);
	void clear_accelerations();
	void relax_springs(long iteration_count);
	void move_particles(real delta_time);

private:
	std::vector<s_verlet_particle> m_particles;
	std::vector<s_verlet_spring> m_springs;
};

#endif // __VERLET_H__
