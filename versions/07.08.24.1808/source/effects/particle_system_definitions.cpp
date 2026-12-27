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
#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\effects\\particle_system_definitions.cpp"

/* The least time in seconds that a particle lives. */
#define MINIMUM_PARTICLE_LIFESPAN 0.01f

#ifdef TAG_BUILD

/* ---------- types */

struct c_particle_system_definition_v1
{
	tag_reference m_particle;
	long m_location_index;
	unsigned short m_coordinate_system;
	unsigned short m_environment;
	unsigned short m_disposition;
	unsigned short m_camera_mode;
	short m_sort_bias;
	unsigned short m_flags;
	tag_block m_emitters;
};

/* ---------- globals */

extern enum_definition effect_dispositions;
extern enum_definition effect_environments;
extern enum_definition effect_camera_modes;
extern tag_block_definition effect_locations_block;
extern tag_struct_definition particle_property_scalar_struct_new;
extern tag_struct_definition particle_property_color_struct_new;

TAG_ENUM(particle_system_coordinate_system_enum, 3)
{
	"world",
	"local",
	"parent"
};

TAG_FLAGS(particle_system_flags, c_particle_system_definition::k_particle_system_flag_count)
{
	"glow",
	"cinematics",
	"looping particle",
	"disabled for debugging",
	"inherit effect velocity",
	"don't render system",
	"render when zoomed",
	"spread between ticks",
	"persistent particle",
	"expensive visibility"
};

TAG_ENUM(particle_emission_shape_enum, c_particle_emitter_definition::k_emission_shape_count)
{
	"sprayer",
	"disc",
	"globe",
	"implode",
	"tube",
	"halo",
	"impact contour",
	"impact area",
	"debris",
	"line"
};

static TAG_REFERENCE_DEFINITION(particle_emitter_physics_reference, PARTICLE_MOVEMENT_DEFINITION_TAG);

static unsigned long particle_system_particle_reference_group_tags[] = { PARTICLE_DEFINITION_TAG, PARTICLE_MODEL_DEFINITION_TAG, NONE };
static tag_reference_definition particle_system_particle_reference = { 0, NONE, particle_system_particle_reference_group_tags };

TAG_BLOCK_CONSTRUCTED(static, particle_system_emitter_definition_block, "particle_system_emitter_definition_block", c_particle_system_definition::k_maximum_emitters_per_definition, sizeof(c_particle_emitter_definition), c_particle_emitter_definition::postprocess, NULL, c_particle_emitter_definition::construct, NULL)
{
	{ _field_tag_reference, "particle physics", &particle_emitter_physics_reference },
	FIELD_EXPLANATION("particle emission rate (particles/tick)", ""),
	{ _field_struct, "particle emission rate", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("particle lifespan(seconds)", ""),
	{ _field_struct, "particle lifespan", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("particle velocity(world units/second)", ""),
	{ _field_struct, "particle velocity", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("particle angular velocity(degrees/second)", ""),
	{ _field_struct, "particle angular velocity", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("particle size(world units)", ""),
	{ _field_struct, "particle size", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("particle tint", ""),
	{ _field_struct, "particle tint", &particle_property_color_struct_new },
	FIELD_EXPLANATION("particle alpha", ""),
	{ _field_struct, "particle alpha", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("EMISSION SETTINGS", ""),
	{ _field_long_enum, "emission shape", &particle_emission_shape_enum },
	FIELD_EXPLANATION("emission radius(world units)", ""),
	{ _field_struct, "emission radius", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("emission angle(degrees)", ""),
	{ _field_struct, "emission angle", &particle_property_scalar_struct_new },
	{ _field_real_point3d, "translational offset" },
	{ _field_real_euler_angles2d, "relative direction#particle initial velocity direction relative to the location's forward" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field particle_system_definition_block_fields_v1[] =
{
	{ _field_tag_reference, "particle", &particle_system_particle_reference },
	{ _field_long_block_index, "location", &effect_locations_block },
	{ _field_enum, "coordinate system", &particle_system_coordinate_system_enum },
	{ _field_enum, "environment", &effect_environments },
	{ _field_enum, "disposition", &effect_dispositions },
	{ _field_enum, "camera mode", &effect_camera_modes },
	{ _field_short_integer, "sort bias#use values between -10 and 10 to move closer and farther from camera (positive is closer)" },
	{ _field_word_flags, "flags", &particle_system_flags },
	{ _field_block, "emitters", &particle_system_emitter_definition_block },
	FIELD_TERMINATOR
};

static tag_field particle_system_definition_block_fields_v2[] =
{
	{ _field_tag_reference, "particle", &particle_system_particle_reference },
	{ _field_long_block_index, "location", &effect_locations_block },
	{ _field_enum, "coordinate system", &particle_system_coordinate_system_enum },
	{ _field_enum, "environment", &effect_environments },
	{ _field_enum, "disposition", &effect_dispositions },
	{ _field_enum, "camera mode", &effect_camera_modes },
	{ _field_short_integer, "sort bias#use values between -10 and 10 to move closer and farther from camera (positive is closer)" },
	{ _field_word_flags, "flags", &particle_system_flags },
	{ _field_real, "LOD in distance#defaults to 0.0" },
	{ _field_real, "LOD feather in delta#defaults to 0.0" },
	FIELD_SKIP(4),
	{ _field_real, "LOD out distance#defaults to 30.0" },
	{ _field_real, "LOD feather out delta#defaults to 10.0" },
	FIELD_SKIP(4),
	{ _field_block, "emitters", &particle_system_emitter_definition_block },
	FIELD_TERMINATOR
};

static tag_field_set particle_system_definition_block_new_field_sets[] =
{
	TAG_FIELD_SET(particle_system_definition_block_fields_v1, 0, c_particle_system_definition::convert_v1, sizeof(c_particle_system_definition_v1)),
	TAG_FIELD_SET(particle_system_definition_block_fields_v2, 0, NULL, sizeof(c_particle_system_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(particle_system_definition_block_new, "particle_system_definition_block_new", c_particle_system_definition::k_maximum_particle_systems_per_block, particle_system_definition_block_new_field_sets, c_particle_system_definition::postprocess, c_particle_system_definition::format, NULL, NULL);

#endif

/* ---------- public code */

c_particle_movement_definition const *c_particle_emitter_definition::get_particle_movement(void) const
{
	if (m_particle_movement.index != NONE)
	{
		return c_particle_movement_definition::get(m_particle_movement.index);
	}

	return NULL;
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 78, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 79, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 96, 0.0f, 2.0f * _pi);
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

			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 113, &particle->m_velocity);
			particle->m_position.x = particle->m_velocity.i * radius;
			particle->m_position.y = particle->m_velocity.j * radius;
			particle->m_position.z = particle->m_velocity.k * radius;
		}
		break;
	case _emission_shape_implode:
		{
			real_vector3d dir;
			real radius;

			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 123, &dir);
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 142, 0.0f, 2.0f * _pi);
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 163, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 164, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
			real sin_cone_angle = sine(cone_angle);
			real_vector3d dir;
			real radius = m_emission_radius.evaluate(particle_states);

			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine(xy_angle) * sin_cone_angle;
			particle->m_velocity.k = cosine(xy_angle) * sin_cone_angle;
			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 175, &dir);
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
			bool vertical = (real)(_random(get_local_random_seed_address(), NULL, THIS_FILE, 189) & 1) == 0.0f;

			particle->m_position.x = 0.0f;
			particle->m_velocity.i = cosine(cone_angle);

			if (vertical)
			{
				real y_sign = (_random(get_local_random_seed_address(), NULL, THIS_FILE, 196) & 1) ? -1.0f : 1.0f;

				particle->m_position.y = y_sign * plane->x;
				particle->m_position.z = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 198, -plane->y, plane->y);
				particle->m_velocity.j = sine(cone_angle) * y_sign;
				particle->m_velocity.k = 0.0f;
			}
			else
			{
				real z_sign = (_random(get_local_random_seed_address(), NULL, THIS_FILE, 205) & 1) ? -1.0f : 1.0f;

				particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 206, -plane->x, plane->x);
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 219, 0.0f, 2.0f * _pi);
			real cone_angle = m_emission_angle.evaluate(particle_states) * k_degrees_to_radians;
			real sine_xy_angle = sine(xy_angle);
			real cosine_xy_angle = cosine(xy_angle);
			real sin_cone_angle = sine(cone_angle);

			particle->m_position.x = 0.0f;
			particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 227, -plane->x, plane->x);
			particle->m_position.z = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 228, -plane->y, plane->y);
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine_xy_angle * sin_cone_angle;
			particle->m_velocity.k = cosine_xy_angle * sin_cone_angle;
		}
		break;
	case _emission_shape_debris:
		{
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 239, 0.0f, 2.0f * _pi);
			real radius = m_emission_radius.evaluate(particle_states);
			real sine_xy_angle = sine(xy_angle);
			real cosine_xy_angle = cosine(xy_angle);

			radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 244, 0.0f, radius);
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
			real xy_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 260, 0.0f, 2.0f * _pi);
			real cone_angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 261, 0.0f, m_emission_angle.evaluate(particle_states) * k_degrees_to_radians);
			real sin_cone_angle = sine(cone_angle);
			real radius = m_emission_radius.evaluate(particle_states);

			particle->m_position.x = 0.0f;
			particle->m_position.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 267, -radius, radius);
			particle->m_position.z = 0.0f;
			particle->m_velocity.i = cosine(cone_angle);
			particle->m_velocity.j = sine(xy_angle) * sin_cone_angle;
			particle->m_velocity.k = cosine(xy_angle) * sin_cone_angle;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 278);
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

	if (direction_magnitude_squared > 0.0001f * 0.0001f)
	{
		scale_vector3d(&particle->m_velocity, approximate_reciprocal_square_root(direction_magnitude_squared) * m_particle_velocity.evaluate(particle_states), &particle->m_velocity);
	}
}

void c_particle_emitter_definition::evaluate_constant_particle_color(
	c_particle_state_list const *particle_states,
	real_argb_color *result) const
{
	match_assert(THIS_FILE, 314, result!=NULL);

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
	match_assert(THIS_FILE, 331, result!=NULL);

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

#ifdef TAG_BUILD

void c_particle_emitter_definition::construct(
	c_particle_emitter_definition *definition)
{
	c_particle_emitter_definition *emitter = definition;

	emitter->m_emission_rate.get_function().set_function_type(c_function_definition::_function_type_constant);
	particle_property_set_constant(&emitter->m_emission_rate, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 1.0f, 1.0f);
	emitter->m_emission_rate.set_output_modifier(c_particle_property::_output_modifier_multiply, c_particle_state::_location_lod);
	particle_property_set_constant(&emitter->m_particle_lifespan, c_particle_state::_system_age, c_particle_state::_system_random_seed_2, 2.0f, 2.0f);
	particle_property_set_constant(&emitter->m_particle_velocity, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 0.5f, 0.5f);
	particle_property_set_constant(&emitter->m_particle_angular_velocity, c_particle_state::_system_age, c_particle_state::_system_random_seed_2, 0.0f, 0.0f);
	particle_property_set_constant(&emitter->m_particle_size, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 0.25f, 0.25f);
	particle_property_set_constant(&emitter->m_particle_tint, c_particle_state::_system_age, c_particle_state::_system_random_seed_2, 0.0f, 1.0f);
	emitter->m_particle_tint.get_function().set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
	emitter->m_particle_tint.get_function().set_color(0, 0xffffffff);
	emitter->m_particle_tint.get_function().set_color(1, 0xffffffff);
	emitter->m_particle_tint.get_function().set_color(2, 0xffffffff);
	emitter->m_particle_tint.get_function().set_color(3, 0xffffffff);
	particle_property_set_constant(&emitter->m_particle_alpha, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 1.0f, 1.0f);
	particle_property_set_constant(&emitter->m_emission_radius, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 0.0f, 0.0f);
	particle_property_set_constant(&emitter->m_emission_angle, c_particle_state::_system_age, c_particle_state::_system_random_seed_1, 0.0f, 0.0f);
}

bool c_particle_emitter_definition::postprocess(
	long tag_index,
	c_particle_emitter_definition *definition,
	bool for_editing)
{
	c_particle_emitter_definition *emitter = definition;

	if (!for_editing)
	{
		/* the emission rate twice, as in the original */
		emitter->m_emission_rate.postprocess(true);
		emitter->m_emission_rate.postprocess(true);
		emitter->m_particle_lifespan.postprocess(true);
		emitter->m_particle_velocity.postprocess(true);
		emitter->m_particle_angular_velocity.postprocess(true);
		emitter->m_particle_size.postprocess(true);
		emitter->m_particle_tint.postprocess(false);
		emitter->m_particle_alpha.postprocess(true);
		emitter->m_emission_radius.postprocess(true);
		emitter->m_emission_angle.postprocess(true);

		emitter->m_constant_properties = 0;
		SET_BIT(emitter->m_constant_properties, _emitter_property_particle_alpha, emitter->m_particle_alpha.same_for_all_particles());
		SET_BIT(emitter->m_constant_properties, _emitter_property_particle_tint, emitter->m_particle_tint.same_for_all_particles());
		SET_BIT(emitter->m_constant_properties, _emitter_property_particle_size, emitter->m_particle_size.same_for_all_particles());

		emitter->m_used_particle_states = 0;
		emitter->m_used_particle_states |= emitter->m_particle_alpha.get_used_particle_states();
		emitter->m_used_particle_states |= emitter->m_particle_tint.get_used_particle_states();
		emitter->m_used_particle_states |= emitter->m_particle_size.get_used_particle_states();
	}

	return true;
}

bool c_particle_system_definition::convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	c_particle_system_definition_v1 *old_definition = (c_particle_system_definition_v1 *)old_elements;
	c_particle_system_definition *new_definition = (c_particle_system_definition *)new_elements;

	tag_block_move(&new_definition->m_emitters, &old_definition->m_emitters);
	new_definition->m_camera_mode = old_definition->m_camera_mode;
	new_definition->m_coordinate_system = old_definition->m_coordinate_system;
	new_definition->m_disposition = old_definition->m_disposition;
	new_definition->m_environment = old_definition->m_environment;
	new_definition->m_flags = old_definition->m_flags;
	new_definition->m_location_index = old_definition->m_location_index;
	new_definition->m_sort_bias = old_definition->m_sort_bias;
	tag_reference_set(&new_definition->m_particle, old_definition->m_particle.group_tag, old_definition->m_particle.name);

	return true;
}

wchar_t *c_particle_system_definition::format(
	long tag_index,
	tag_block *block,
	long element_index,
	wchar_t *string,
	long string_size)
{
	c_particle_system_definition const *definition = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_system_definition const);

	if (strlen(definition->m_particle.name) > 0)
	{
		csstrnzcpy(string, c_string_converter(tag_name_strip_path(definition->m_particle.name)).get_wide(), string_size);
	}

	return string;
}

bool c_particle_system_definition::postprocess(
	long tag_index,
	c_particle_system_definition *definition,
	bool for_editing)
{
	if (!for_editing)
	{
		c_particle_system_definition *particle_system = definition;

		if (realcmp(particle_system->m_lod_out_distance, 0.0f))
		{
			particle_system->m_lod_out_distance = 30.0f;
		}

		if (realcmp(particle_system->m_lod_out_feather_distance, 0.0f))
		{
			particle_system->m_lod_out_feather_distance = 10.0f;
		}

		if (particle_system->get_camera_mode() == 0)
		{
			/* the more particles there are, the farther away they fade in */
			real total_emission_rate = 0.0f;
			real density = 0.0f;
			real minimum_emission_rate = 2.0f;
			real maximum_emission_rate = 5.0f;

			for (long emitter_index = 0; emitter_index < particle_system->get_emitter_count(); emitter_index++)
			{
				total_emission_rate += particle_system->get_emitter(emitter_index)->get_max_emission_rate();
			}

			density = (total_emission_rate - minimum_emission_rate) / (maximum_emission_rate - minimum_emission_rate);
			density = PIN(density, 0.0f, 1.0f);

			if (realcmp(particle_system->m_lod_in_distance, 0.0f))
			{
				particle_system->m_lod_in_distance = -0.1f * density;
			}

			if (realcmp(particle_system->m_lod_in_feather_distance, 0.0f))
			{
				particle_system->m_lod_in_feather_distance = density * 3.0f + 1.0f * (1.0f - density);
			}
		}

		particle_system->m_inverse_lod_in_feather_distance = !realcmp(particle_system->m_lod_in_feather_distance, 0.0f) ? 1.0f / particle_system->m_lod_in_feather_distance : 1.0f;
		particle_system->m_inverse_lod_out_feather_distance = !realcmp(particle_system->m_lod_out_feather_distance, 0.0f) ? 1.0f / particle_system->m_lod_out_feather_distance : 1.0f;
	}

	return true;
}

#endif
