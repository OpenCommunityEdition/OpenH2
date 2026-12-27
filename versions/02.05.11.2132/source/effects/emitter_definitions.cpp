/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/emitter_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definitions.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_variable_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\emitter_definitions.cpp"

/* ---------- globals */

c_emission_shape::t_initialize_fn c_emission_shape::g_initialize_fn[k_emission_shape_count] =
{
	initialize_particle_sprayer,
	initialize_particle_disc,
	initialize_particle_globe,
	initialize_particle_implode,
	initialize_particle_tube
};

c_particle_movement::t_movement_fn c_particle_movement::g_movement_fn[k_movement_type_count] =
{
	update_particles_physics,
	update_particles_collider
};

#ifdef TAG_BUILD
TAG_ENUM(emission_shape_type_enum, c_emission_shape::k_emission_shape_count)
{
	"sprayer",
	"disc",
	"globe",
	"implode",
	"tube"
};

TAG_BLOCK(emission_shape_block, c_emitter_definition::k_emission_shape_count, sizeof(c_emission_shape), NULL, NULL, NULL)
{
	{ _field_enum, "type", &emission_shape_type_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("RADIUS", "world units"),
	{ _field_struct, "radius#world units", &particle_property_scalar_struct },
	FIELD_EXPLANATION("CONE ANGLE", "Enter angle in degrees"),
	{ _field_struct, "cone angle#degrees", &particle_property_scalar_struct },
	FIELD_TERMINATOR
};

TAG_ENUM(particle_movement_type_enum, c_particle_movement::k_movement_type_count)
{
	"physics",
	"collider"
};

TAG_FLAGS(particle_movement_collision_flags, c_particle_movement::k_movement_flag_count)
{
	"Intersect Media",
	"Intersect Vehicles",
	"Intersect Scenery",
	"Intersect Bipeds"
};

TAG_BLOCK(particle_movement_block, c_emitter_definition::k_particle_movement_count, sizeof(c_particle_movement), NULL, NULL, NULL)
{
	{ _field_enum, "type", &particle_movement_type_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("GRAVITY", "scalar times default gravity (ie. 0.0- no gravity, 1.0- default gravity, 2.0- double gravity)"),
	{ _field_struct, "gravity#scalar times default gravity", &particle_property_scalar_struct },
	{ _field_long_flags, "Collision flags", &particle_movement_collision_flags },
	FIELD_EXPLANATION("FRICTION", "What percentage of speed of particle lost upon collision 0-1"),
	{ _field_struct, "friction#0= do not slow at all in collision, 1= stop after collision", &particle_property_scalar_struct },
	FIELD_EXPLANATION("ELASTICITY", "What percentage of speed retained upon collision 0-1"),
	{ _field_struct, "elasticity", &particle_property_scalar_struct },
	FIELD_EXPLANATION("AIR FRICTION", "Makes a particle slow as it travels through the air (% speed lost per second) 0-no friction, 1-stop particle completely"),
	{ _field_struct, "elasticity", &particle_property_scalar_struct },
	FIELD_TERMINATOR
};

TAG_GROUP(emitter_tag, EMITTER_DEFINITION_TAG, 1, sizeof(c_emitter_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_integer, "max particle count" },
	{ _field_real_bounds, "level of detail falloff->cutoff#world units" },
	{ _field_block, "variables", &particle_variable_block },
	FIELD_EXPLANATION("LIFESPAN", "in seconds"),
	{ _field_struct, "emitter lifespan#(in seconds) used for looping emitters to control time elapsed between cycling.  If 0, then all particles will be emitted at once and looping will be disabled.", &particle_property_scalar_struct },
	FIELD_EXPLANATION("EMISSION RATE", "particles per second"),
	{ _field_struct, "particle emission rate#(in particles per second)", &particle_property_scalar_struct },
	FIELD_EXPLANATION("PARTICLE VELOCITY", "in world units per second"),
	{ _field_struct, "particle velocity#(world units per second of particles when emitted", &particle_property_scalar_struct },
	{ _field_block, "emission shapes", &emission_shape_block },
	{ _field_block, "particle movement", &particle_movement_block },
	{ _field_block, "events", &particle_event_block },
	{ _field_block, "particle systems", &particle_system_definition_block },
	FIELD_TERMINATOR
};
#endif

/* ---------- public code */

void c_emission_shape::initialize_particle(c_particle_system const *system, c_particle *particle) const
{
	match_vassert(THIS_FILE, 75, m_type < k_emission_shape_count, "c_emission_shape::initialize_particle - invalid emission shape type");

	g_initialize_fn[m_type](this, system, particle);
}

/* ---------- private code */

void c_emission_shape::initialize_particle_sprayer(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle)
{
	real random_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 85, 0.0f, 2.0f * _pi);
	real phi = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 86, 0.0f, shape->m_angle.evaluate(system->get_variables()) * (_pi / 180.0f));
	real sine_phi = sine(phi);

	particle->m_velocity.i += cosine(phi);
	particle->m_velocity.j += sine(random_angle) * sine_phi;
	particle->m_velocity.k += cosine(random_angle) * sine_phi;
}

void c_emission_shape::initialize_particle_disc(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle)
{
	real random_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 101, 0.0f, 2.0f * _pi);

	particle->m_velocity.j += sine(random_angle);
	particle->m_velocity.k += cosine(random_angle);
}

void c_emission_shape::initialize_particle_globe(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle)
{
	real_vector3d direction;

	_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 115, &direction);
	particle->m_velocity.i += direction.k;
	particle->m_velocity.j += direction.j;
	particle->m_velocity.k += direction.i;
}

void c_emission_shape::initialize_particle_implode(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle)
{
	real_vector3d unit_vector;
	real radius;

	_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 128, &unit_vector);
	radius = shape->m_radius.evaluate(system->get_variables());
	particle->m_position.x += unit_vector.i * radius;
	particle->m_position.y += unit_vector.j * radius;
	particle->m_position.z += unit_vector.k * radius;
	particle->m_velocity.i -= unit_vector.i;
	particle->m_velocity.j -= unit_vector.j;
	particle->m_velocity.k -= unit_vector.k;
}

void c_emission_shape::initialize_particle_tube(c_emission_shape const *shape, c_particle_system const *system, c_particle *particle)
{
	real random_angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 150, 0.0f, 2.0f * _pi);
	real phi = shape->m_angle.evaluate(system->get_variables()) * (_pi / 180.0f);
	real radius = shape->m_radius.evaluate(system->get_variables());
	real sine_random_angle = sine(random_angle);
	real cosine_random_angle = cosine(random_angle);
	real sine_phi = sine(phi);

	particle->m_position.z += cosine_random_angle * radius;
	particle->m_position.y += sine_random_angle * radius;
	particle->m_velocity.k += cosine_random_angle * sine_phi;
	particle->m_velocity.j += sine_random_angle * sine_phi;
	particle->m_velocity.i += cosine(phi);
}

/* ---------- public code */

void c_particle_movement::update_particles(c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const
{
	match_vassert(THIS_FILE, 225, m_type < k_movement_type_count, "c_particle_movement::update_particles - invalid movement type");

	g_movement_fn[m_type](this, system, particles, first_particle_index, particle_count, max_particle_count);
}

/* ---------- private code */

void c_particle_movement::update_particles_physics(c_particle_movement const *movement, c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count)
{
	c_emitter_definition const *emitter = system->get_emitter_definition();

	c_particle::g_particle_information.m_physics_particle_count += particle_count;
	while (particle_count > 0)
	{
		if (first_particle_index == max_particle_count)
		{
			first_particle_index = 0;
		}

		c_particle *particle = &particles[first_particle_index];

		if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit))
		{
			emitter->update_variables(system, particle);
			particle->m_velocity.k -= movement->m_gravity.evaluate(system->get_variables()) * global_gravity;
			scale_vector3d(&particle->m_velocity, 1.0f - movement->m_air_friction.evaluate(system->get_variables()) * (1.0f / 30.0f), &particle->m_velocity);
			particle_count--;
		}

		first_particle_index++;
	}
}

void c_particle_movement::update_particles_collider(c_particle_movement const *movement, c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count)
{
	real dt = 1.0f;
	real variables[c_particle_definition::k_max_variables];
	c_particle_definition const *definition = system->get_particle_definition();
	c_emitter_definition const *emitter = system->get_emitter_definition();

	c_particle::g_particle_information.m_colliding_particle_count += particle_count;
	while (particle_count > 0)
	{
		if (first_particle_index == max_particle_count)
		{
			first_particle_index = 0;
		}

		c_particle *particle = &particles[first_particle_index];

		if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit))
		{
			real radius;
			unsigned long collision_flags;
			real_vector3d delta;
			collision_result collision;

			definition->update_variables(system, particle, variables);
			emitter->update_variables(system, particle);
			radius = definition->calc_radius(variables);

			collision_flags = FLAG(_collision_test_front_facing_surfaces_bit);
			SET_FLAG(collision_flags, _collision_test_structure_bit, true);
			SET_FLAG(collision_flags, _collision_test_media_bit, TEST_FLAG(movement->m_flags, _movement_collide_with_media_bit));
			SET_FLAG(collision_flags, _collision_test_objects_vehicles_bit, TEST_FLAG(movement->m_flags, _movement_collide_with_vehicles_bit));
			SET_FLAG(collision_flags, _collision_test_objects_scenery_bit, TEST_FLAG(movement->m_flags, _movement_collide_with_scenery_bit));
			SET_FLAG(collision_flags, _collision_test_objects_bipeds_bit, TEST_FLAG(movement->m_flags, _movement_collide_with_bipeds_bit));

			collision_log_begin_user(THIS_FILE, 320, _collision_user_point_physics);

			delta.i = particle->m_velocity.i * dt;
			delta.j = particle->m_velocity.j * dt;
			delta.k = particle->m_velocity.k * dt;
			if (collision_test_vector(collision_flags, &particle->m_position, &delta, NONE, &collision))
			{
				real friction_coefficient = 1.0f - movement->m_friction.evaluate(system->get_variables());
				real elasticity = movement->m_elasticity.evaluate(system->get_variables());
				c_particle_event_information event_information;
				real_vector3d parallel;
				real_vector3d perpendicular;
				real clamped_radius = MIN(radius, 0.005f);

				component_vectors_from_normal3d(&particle->m_velocity, &collision.plane.n, &perpendicular, &parallel);
				particle->m_position.x = clamped_radius * collision.plane.n.i + collision.point.x;
				particle->m_position.y = clamped_radius * collision.plane.n.j + collision.point.y;
				particle->m_position.z = clamped_radius * collision.plane.n.k + collision.point.z;
				event_information.initialize_collision_event(&particle->m_position, &particle->m_velocity, &collision.plane.n, collision.global_material_index.index);
				particle->m_velocity.i = friction_coefficient * parallel.i - elasticity * perpendicular.i;
				particle->m_velocity.j = friction_coefficient * parallel.j - elasticity * perpendicular.j;
				particle->m_velocity.k = friction_coefficient * parallel.k - elasticity * perpendicular.k;

				if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_colliding_bit))
				{
					definition->fire_event(system, particle, _particle_event_collision, &event_information);
					SET_FLAG(particle->m_flags, c_particle::_particle_flag_colliding_bit, true);
				}
			}
			else
			{
				SET_FLAG(particle->m_flags, c_particle::_particle_flag_colliding_bit, false);
			}

			collision_log_end_user(THIS_FILE, 369);

			particle_count--;
		}

		first_particle_index++;
	}
}

/* ---------- public code */

void c_emitter_definition::update_variables(c_particle_system *system, c_particle const *particle) const
{
	if (m_variables.count > 0)
	{
		c_particle_variable_definition const *variable = TAG_BLOCK_GET_ELEMENT(&m_variables, 0, c_particle_variable_definition const);
		real const *variables = system->get_variables();

		for (long variable_index = 0; variable_index < m_variables.count; variable_index++)
		{
			system->set_variable(variable_index, variable->calculate(system, particle, variables, m_variables.count));
			variable++;
		}
	}
	else
	{
		system->set_variable(0, system->get_age());
	}
}

void c_emitter_definition::initialize_particle(c_particle_system const *system, c_particle *particle) const
{
	particle->m_position = *global_origin3d;
	particle->m_velocity = *global_zero_vector3d;

	for (long shape_index = 0; shape_index < m_emission_shapes.count; shape_index++)
	{
		c_emission_shape const *shape = TAG_BLOCK_GET_ELEMENT(&m_emission_shapes, shape_index, c_emission_shape const);

		shape->initialize_particle(system, particle);
	}

	scale_vector3d(&particle->m_velocity, ((m_particle_velocity.evaluate(system->get_variables())) * (1.0f / 30.0f)), &particle->m_velocity);
}

void c_emitter_definition::update_particles(c_particle_system *system, c_particle *particles, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const
{
	for (long movement_index = 0; movement_index < m_particle_movements.count; movement_index++)
	{
		c_particle_movement const *movement = TAG_BLOCK_GET_ELEMENT(&m_particle_movements, movement_index, c_particle_movement const);

		movement->update_particles(system, particles, first_particle_index, particle_count, max_particle_count);
	}
}

real c_emitter_definition::calc_emission_rate(c_particle_system const *system) const
{
	return m_emission_rate.evaluate(system->get_variables()) * (1.0f / 30.0f);
}

real c_emitter_definition::calc_lifespan(c_particle_system const *system) const
{
	return m_lifespan.evaluate(system->get_variables()) * 30.0f;
}

void c_emitter_definition::fire_event(c_particle_system *system, unsigned short event_index) const
{
	if (event_index < m_events.count)
	{
		c_particle_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&m_events, event_index, c_particle_event_definition const);

		event->run(system);
	}
}
