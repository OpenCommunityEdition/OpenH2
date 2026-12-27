#ifndef __WEATHER_PHYSICS_H__
#define __WEATHER_PHYSICS_H__
#pragma once

/* ---------- headers */

#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- inline functions */

inline real f_random_01(void)
{
	return _real_random(get_local_random_seed_address(), NULL, "d:\\halo2\\main\\source\\render\\weather_physics.h", 10);
}

inline real f_random_minus1_to_1(void)
{
	return _real_random_range(get_local_random_seed_address(), NULL, "d:\\halo2\\main\\source\\render\\weather_physics.h", 15, -1.0f, 1.0f);
}

inline real f_random_walk(real value, real step, real minimum, real maximum)
{
	real result = f_random_minus1_to_1() * step + value;

	if (result < minimum)
	{
		return minimum;
	}
	if (result > maximum)
	{
		return maximum;
	}

	return result;
}

inline void f_wander_3d_fast(real step, real *x, real *y, real *z)
{
	*x = f_random_walk(*x, step, -1.0f, 1.0f);
	*y = f_random_walk(*y, step, -1.0f, 1.0f);
	*z = f_random_walk(*z, step, -1.0f, 1.0f);
}

/* ---------- types */

/* Part of the weather system's tag. The headings, pitches and strengths become unit vectors in postprocess. */
class c_wind_model
{
public:
	void initialize();
	void postprocess();
	void update();

	real get_gravity_constant()
	{
		return m_gravity_constant;
	}

	/* wander is the caller's random walk, one for each particle or plate */
	void get_wind_velocity_at_point(real_point3d const *point, real_vector3d *wander, real_vector3d *velocity)
	{
		f_wander_3d_fast(m_turbulence_step, &wander->k, &wander->i, &wander->j);
		velocity->i = wander->i * m_turbulence_scale.i + m_wind_velocity.i;
		velocity->j = wander->j * m_turbulence_scale.j + m_wind_velocity.j;
		velocity->k = wander->k * m_turbulence_scale.k + m_wind_velocity.k;
	}

private:
	real m_tiling_scale;

	real_vector3d m_primary_direction; /* heading, pitch and strength in the tag */
	real m_primary_rate_of_change;
	real m_primary_minimum_strength;
	real m_primary_strength;
	real m_primary_strength_fraction;
	real_vector3d m_wind_velocity;

	real_vector3d m_gust_direction; /* heading, pitch and strength in the tag */
	real m_gust_directional_rate_of_change;
	real m_gust_strength_rate_of_change;
	real m_gust_cone_angle;
	real m_gust_strength;
	real m_gust_cone_tangent;
	real m_gust_up_fraction;
	real m_gust_left_fraction;
	real m_gust_strength_fraction;
	real_vector3d m_gust_up;
	real_vector3d m_gust_left;
	real_vector3d m_gust_velocity;

	real m_turbulence_rate_of_change;
	real_vector3d m_turbulence_scale;
	real m_gravity_constant;
	tag_block m_wind_primitives;
	real m_turbulence_step;
};

#endif // __WEATHER_PHYSICS_H__
