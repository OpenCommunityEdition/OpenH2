/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle.h"
#include "effects/particle_location.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"

/* ---------- constants */

long const k_random_seed_maximum = UNSIGNED_SHORT_MAX;

/* ---------- public code */

real c_particle_state::calculate(long state_index, c_particle_system const *system, c_particle_location const *location, c_particle const *particle)
{
	real result = 0.0f;

	switch (state_index)
	{
	case _particle_age:
		if (particle)
		{
			result = particle->m_age;
		}
		break;
	case _particle_emit_time:
		if (particle)
		{
			result = particle->m_emission_time;
		}
		break;
	case _particle_random_seed_1:
	case _particle_random_seed_2:
		if (particle)
		{
			result = (real)particle->m_random_seed[state_index - _particle_random_seed_1] * (1.0f / (real)k_random_seed_maximum);
		}
		break;
	case _particle_random_seed_3:
	case _particle_random_seed_4:
		if (particle)
		{
			result = (real)particle->m_random_seed[state_index - _particle_random_seed_3 + 2] * (1.0f / (real)k_random_seed_maximum);
		}
		break;
	case _system_age:
		if (system)
		{
			result = system->get_age();
		}
		break;
	case _system_random_seed_1:
	case _system_random_seed_2:
		if (system)
		{
			result = system->get_random_seed(state_index - _system_random_seed_1);
		}
		break;
	case _location_lod:
		if (location)
		{
			result = location->get_lod_amount();
		}
		break;
	case _game_time:
		result = game_ticks_to_seconds((real)game_time_get());
		break;
	case _effect_scale_a:
		result = system->get_exported_function(0);
		break;
	case _effect_scale_b:
		result = system->get_exported_function(1);
		break;
	case _particle_rotation:
		if (particle)
		{
			result = particle->m_rotation - (real)real_to_long_chop(particle->m_rotation);
			if (result < 0.0f)
			{
				result = result + 1.0f;
			}
		}
		break;
	case _particle_rotation_dot_eye_forward:
		if (particle && location)
		{
			real_vector3d camera_to_particle;

			vector_from_points3d(&global_window_parameters.camera.position, &particle->m_position, &camera_to_particle);
			fast_normalize3d(&camera_to_particle);
			result = dot_product3d(&camera_to_particle, &global_window_parameters.camera.forward) * particle->m_rotation;
			result = result - (real)real_to_long_chop(result);
			if (result < 0.0f)
			{
				result = result + 1.0f;
			}
		}
		break;
	case _particle_rotation_dot_eye_left:
		if (particle && location)
		{
			real_vector3d camera_to_particle;
			real_vector3d eye_left;

			vector_from_points3d(&global_window_parameters.camera.position, &particle->m_position, &camera_to_particle);
			cross_product3d(&global_window_parameters.camera.up, &global_window_parameters.camera.forward, &eye_left);
			fast_normalize3d(&camera_to_particle);
			result = dot_product3d(&camera_to_particle, &eye_left) * particle->m_rotation;
			result = result - (real)real_to_long_chop(result);
			if (result < 0.0f)
			{
				result = result + 1.0f;
			}
		}
		break;
	case _location_random_seed:
		if (location)
		{
			result = location->get_random_seed();
		}
		break;
	}

	return result;
}
