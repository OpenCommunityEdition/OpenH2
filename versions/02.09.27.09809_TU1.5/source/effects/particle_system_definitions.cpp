/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\particle_system_definitions.cpp"

/* The least time in seconds that a particle lives. */
#define MINIMUM_PARTICLE_LIFESPAN 0.01f

/* ---------- public code */

c_particle_movement_definition const *c_particle_emitter_definition::get_particle_movement(void) const
{
	if (m_particle_movement.index != NONE)
	{
		return c_particle_movement_definition::get(m_particle_movement.index);
	}
	else
	{
		return NULL;
	}
}

void c_particle_emitter_definition::initialize_particle(
	c_particle_state_list const *particle_states,
	c_particle *particle,
	c_particle_system const *system) const
{
	real lifespan = m_particle_lifespan.evaluate(particle_states);

	particle->m_inverse_lifespan = 1.0f / MAX(lifespan, MINIMUM_PARTICLE_LIFESPAN);
	particle->m_angular_velocity = m_particle_angular_velocity.evaluate(particle_states) * (1.0f / 360.0f);

	switch (m_emission_shape)
	{
	case _emission_shape_sprayer:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 72, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 73, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
			real sin_cone_angle = sine(cone_angle);

			particle->m_position.x = 0.0f;
			particle->m_position.y = 0.0f;
			particle->m_position.z = 0.0f;
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine(xy_angle) * sin_cone_angle;
			particle->m_velocity.k = cosine(xy_angle) * sin_cone_angle;
		}
		break;
	case _emission_shape_disc:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 90, 0.0f, 2.0f * _pi);
			real radius = m_emission_radius.evaluate(particle_states);

			particle->m_velocity.i = 0.0f;
			particle->m_velocity.j = sine(xy_angle);
			particle->m_velocity.k = cosine(xy_angle);
			particle->m_position.x = 0.0f;
			particle->m_position.y = particle->m_velocity.j * radius;
			particle->m_position.z = particle->m_velocity.k * radius;
		}
		break;
	case _emission_shape_globe:
		{
			real radius = m_emission_radius.evaluate(particle_states);

			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 107, &particle->m_velocity);
			particle->m_position.x = particle->m_velocity.i * radius;
			particle->m_position.y = particle->m_velocity.j * radius;
			particle->m_position.z = particle->m_velocity.k * radius;
		}
		break;
	case _emission_shape_implode:
		{
			real_vector3d dir;
			real radius;

			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 117, &dir);
			radius = m_emission_radius.evaluate(particle_states);
			particle->m_position.x = dir.i * radius;
			particle->m_position.y = dir.j * radius;
			particle->m_position.z = dir.k * radius;
			particle->m_velocity.i = -dir.i;
			particle->m_velocity.j = -dir.j;
			particle->m_velocity.k = -dir.k;
		}
		break;
	case _emission_shape_tube:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 136, 0.0f, 2.0f * _pi);
			real cone_angle = m_emission_angle.evaluate(particle_states) * k_degrees_to_radians;
			real radius = m_emission_radius.evaluate(particle_states);
			real sine_xy_angle = sine(xy_angle);
			real cosine_xy_angle = cosine(xy_angle);
			real sin_cone_angle = sine(cone_angle);

			particle->m_position.x = 0.0f;
			particle->m_position.y = sine_xy_angle * radius;
			particle->m_position.z = cosine_xy_angle * radius;
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine_xy_angle * sin_cone_angle;
			particle->m_velocity.k = cosine_xy_angle * sin_cone_angle;
		}
		break;
	case _emission_shape_halo:
		{
			real_vector3d dir;
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 157, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 158, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
			real sin_cone_angle = sine(cone_angle);
			real radius = m_emission_radius.evaluate(particle_states);

			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine(xy_angle) * sin_cone_angle;
			particle->m_velocity.k = cosine(xy_angle) * sin_cone_angle;
			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 169, &dir);
			particle->m_position.x = dir.i * radius;
			particle->m_position.y = dir.j * radius;
			particle->m_position.z = dir.k * radius;
		}
		break;
	case _emission_shape_rectangle_contour:
		{
			long effect_index = system->get_effect_index();
			real_point2d const *plane = effect_index != NONE ? effect_get_impact_size(system->get_effect_index()) : global_origin2d;
			real cone_angle = m_emission_angle.evaluate(particle_states) * k_degrees_to_radians;
			bool vertical = (real)(_random(get_local_random_seed_address(), NULL, THIS_FILE, 183) & 1) == 0.0f;

			particle->m_position.x = 0.0f;
			particle->m_velocity.i = cosine(cone_angle);

			if (vertical)
			{
				real y_sign = (_random(get_local_random_seed_address(), NULL, THIS_FILE, 190) & 1) ? -1.0f : 1.0f;

				particle->m_position.y = y_sign * plane->x;
				particle->m_position.z = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 192, -plane->y, plane->y);
				particle->m_velocity.j = sine(cone_angle) * y_sign;
				particle->m_velocity.k = 0.0f;
			}
			else
			{
				real z_sign = (_random(get_local_random_seed_address(), NULL, THIS_FILE, 199) & 1) ? -1.0f : 1.0f;

				particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 200, -plane->x, plane->x);
				particle->m_position.z = z_sign * plane->y;
				particle->m_velocity.j = 0.0f;
				particle->m_velocity.k = sine(cone_angle) * z_sign;
			}
		}
		break;
	case _emission_shape_rectangle_area:
		{
			long effect_index = system->get_effect_index();
			real_point2d const *plane = effect_index != NONE ? effect_get_impact_size(system->get_effect_index()) : global_origin2d;
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 213, 0.0f, 2.0f * _pi);
			real cone_angle = m_emission_angle.evaluate(particle_states) * k_degrees_to_radians;
			real sine_xy_angle = sine(xy_angle);
			real cosine_xy_angle = cosine(xy_angle);
			real sin_cone_angle = sine(cone_angle);

			particle->m_position.x = 0.0f;
			particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 221, -plane->x, plane->x);
			particle->m_position.z = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 222, -plane->y, plane->y);
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine_xy_angle * sin_cone_angle;
			particle->m_velocity.k = cosine_xy_angle * sin_cone_angle;
		}
		break;
	case _emission_shape_debris:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 233, 0.0f, 2.0f * _pi);
			real radius = m_emission_radius.evaluate(particle_states);
			real sine_xy_angle = sine(xy_angle);
			real cosine_xy_angle = cosine(xy_angle);

			radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 238, 0.0f, radius);
			particle->m_position.x = 0.0f;
			particle->m_position.y = sine_xy_angle * radius;
			particle->m_position.z = cosine_xy_angle * radius;
			particle->m_velocity.i = 0.0f;
			particle->m_velocity.j = 0.0f;
			particle->m_velocity.k = 1.0f;
		}
		break;
	case _emission_shape_line:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 254, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 255, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
			real sin_cone_angle = sine(cone_angle);
			real radius = m_emission_radius.evaluate(particle_states);

			particle->m_position.x = 0.0f;
			particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 261, -radius, radius);
			particle->m_position.z = 0.0f;
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine(xy_angle) * sin_cone_angle;
			particle->m_velocity.k = cosine(xy_angle) * sin_cone_angle;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 272);
		break;
	}

	approximate_normalize3d(&particle->m_velocity);
	scale_vector3d(&particle->m_velocity, m_particle_velocity.evaluate(particle_states), &particle->m_velocity);
}

void c_particle_emitter_definition::initialize_particle_simple(
	c_particle_state_list *particle_states,
	c_particle *particle,
	c_particle_system const *system,
	real_point3d const &position,
	real_vector3d const &direction) const
{
	real lifespan = m_particle_lifespan.evaluate(particle_states);
	real direction_magnitude_squared = magnitude_squared3d(&direction);

	particle->m_inverse_lifespan = 1.0f / MAX(lifespan, MINIMUM_PARTICLE_LIFESPAN);
	particle->m_angular_velocity = m_particle_angular_velocity.evaluate(particle_states) * (1.0f / 360.0f);
	particle->m_position = position;
	particle->m_velocity = direction;

	if (direction_magnitude_squared > k_real_epsilon * k_real_epsilon)
	{
		real inverse_direction_magnitude = approximate_reciprocal_square_root(direction_magnitude_squared);

		scale_vector3d(&particle->m_velocity, m_particle_velocity.evaluate(particle_states) * inverse_direction_magnitude, &particle->m_velocity);
	}
}

void c_particle_emitter_definition::evaluate_constant_particle_color(
	c_particle_state_list const *particle_states,
	real_argb_color *result) const
{
	match_assert(THIS_FILE, 308, result!=NULL);

	if (TEST_BIT(m_constant_properties, _emitter_property_particle_alpha))
	{
		result->alpha = m_particle_alpha.evaluate(particle_states);
	}

	if (TEST_BIT(m_constant_properties, _emitter_property_particle_tint))
	{
		m_particle_tint.evaluate_color(particle_states, &result->rgb);
	}
}

void c_particle_emitter_definition::evaluate_variable_particle_color(
	c_particle_state_list const *particle_states,
	real_argb_color *result) const
{
	match_assert(THIS_FILE, 325, result!=NULL);

	if (!TEST_BIT(m_constant_properties, _emitter_property_particle_alpha))
	{
		result->alpha = m_particle_alpha.evaluate(particle_states);
	}

	if (!TEST_BIT(m_constant_properties, _emitter_property_particle_tint))
	{
		m_particle_tint.evaluate_color(particle_states, &result->rgb);
	}
}

real c_particle_emitter_definition::get_max_particle_lifespan(void) const
{
	c_function_definition const &definition = m_particle_lifespan.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

real c_particle_emitter_definition::get_max_particle_size(void) const
{
	c_function_definition const &definition = m_particle_size.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

real c_particle_emitter_definition::get_max_emission_rate(void) const
{
	c_function_definition const &definition = m_emission_rate.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

c_particle_definition_interface const *c_particle_system_definition::get_particle_definition_interface(void) const
{
	return c_particle_definition_interface::get(m_particle.index);
}

bool c_particle_system_definition::get_valid(void) const
{
	return m_particle.index != NONE && c_particle_definition_interface::get(m_particle.index) && m_emitters.count > 0;
}

real c_particle_system_definition::calc_lod_amount(
	real distance) const
{
	real result = 0.0f;

	if (!cinematic_in_progress())
	{
		if (distance > m_lod_in_distance && distance < m_lod_out_distance)
		{
			if (distance < m_lod_in_distance + m_lod_in_feather_distance)
			{
				result = (distance - m_lod_in_distance) * m_inverse_lod_in_feather_distance;
			}
			else if (distance > m_lod_out_distance - m_lod_out_feather_distance)
			{
				result = (m_lod_out_distance - distance) * m_inverse_lod_out_feather_distance;
			}
			else
			{
				result = 1.0f;
			}
		}
	}
	else
	{
		result = 1.0f;
	}

	return result;
}
