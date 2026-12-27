/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_location.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/wind.h"
#ifdef TAG_BUILD
#include "cseries/sort.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\effects\\particle_movement_definitions.cpp"

enum
{
	k_states_shared_by_particles = c_particle_state::k_all_states & ~c_particle_state::k_particle_states,

	/* Updates that a particle skips after a collision test that found nothing in its way. */
	k_collision_countdown_reset = 5
};

/* A collision test looks this many updates ahead, so that the skipped ones are safe. */
static real const k_collision_test_updates = 6.0f;
static real const k_collision_test_fraction_per_update = 1.0f / k_collision_test_updates;

/* ---------- prototypes */

static c_particle const *calculate_closest_neighbor(c_particle *particle, long particle_list_head, c_particle_system const *system);
static void accumulate_separation_force(c_particle const *particle, c_particle const *neighbor, real separation_distance, real separation_weight, real_vector3d *force);
static void accumulate_cohesion_force(c_particle const *particle, real_point3d const *position, real cohesion_distance, real cohesion_weight, real_vector3d *acceleration);
static void accumulate_alignment_force(c_particle const *particle, c_particle const *neighbor, real alignment_weight, real_vector3d *acceleration);
static void accumulate_avoidance_force(c_particle const *particle, real avoidance_distance, real_vector3d *acceleration);

#ifdef TAG_BUILD

/* ---------- globals */

extern tag_struct_definition particle_property_scalar_struct_new;

GLOBAL_TAG_FLAGS(particle_physics_flags, c_particle_movement_definition::k_flag_count)
{
	"physics",
	"collide with structure",
	"collide with media",
	"collide with scenery",
	"collide with vehicles",
	"collide with bipeds",
	"swarm",
	"wind"
};

GLOBAL_TAG_ENUM(particle_controller_type_enum, c_particle_movement_definition::k_type_count)
{
	"physics",
	"collider",
	"swarm",
	"wind"
};

TAG_BLOCK(particle_controller_parameters, c_particle_movement_definition::k_flocking_parameter_count, sizeof(c_particle_controller_parameter), NULL, NULL, NULL)
{
	{ _field_long_integer, "parameter id" },
	{ _field_struct, "property", &particle_property_scalar_struct_new },
	FIELD_TERMINATOR
};

TAG_BLOCK(particle_controller, c_particle_movement_definition::k_type_count, sizeof(c_particle_controller), NULL, NULL, NULL)
{
	{ _field_enum, "type", &particle_controller_type_enum },
	FIELD_PAD(2),
	{ _field_block, "parameters", &particle_controller_parameters },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(particle_physics_template_reference, PARTICLE_MOVEMENT_DEFINITION_TAG);

TAG_GROUP(particle_physics, PARTICLE_MOVEMENT_DEFINITION_TAG, 1, sizeof(c_particle_movement_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, c_particle_movement_definition::postprocess)
{
	{ _field_tag_reference, "template", &particle_physics_template_reference },
	{ _field_long_flags, "flags", &particle_physics_flags },
	{ _field_block, "movements", &particle_controller },
	FIELD_TERMINATOR
};

/* the order in which the controllers of a definition work */
static long particle_controller_order[c_particle_movement_definition::k_type_count] =
{
	c_particle_movement_definition::_type_physics,
	c_particle_movement_definition::_type_wind,
	c_particle_movement_definition::_type_flocking,
	c_particle_movement_definition::_type_collider
};

#endif

/* ---------- code */

c_particle_controller_parameter const *c_particle_controller::get_parameter_list(void) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_parameters, 0, c_particle_controller_parameter const);
}

void c_particle_controller::update_particles_physics(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
	c_particle_controller_parameter const *parameter_list = get_parameter_list();
	long particle_index = particle_list_head;
	c_particle_state_list state_list;
	real parameters[c_particle_movement_definition::k_physics_parameter_count] = { 0.0f, 0.0f, 0.0f };
	unsigned long constant_parameters = m_constant_parameters;

	state_list.set_particle_system(system);
	state_list.update_states(m_used_particle_states & k_states_shared_by_particles);

	for (long parameter_index = 0; parameter_index < NUMBEROF(parameters) && constant_parameters != 0; parameter_index++)
	{
		if (TEST_BIT(constant_parameters, parameter_index))
		{
			parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
			SET_BIT(constant_parameters, parameter_index, false);
			match_assert_valid_real(THIS_FILE, 131, parameters[parameter_index]);
		}
	}

	while (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);

		particle_index = particle->m_next_particle;

		if (particle->get_can_update())
		{
			state_list.set_particle(particle);
			state_list.update_states(m_used_particle_states & c_particle_state::k_particle_states);

			for (long parameter_index = 0; parameter_index < NUMBEROF(parameters); parameter_index++)
			{
				if (!TEST_BIT(m_constant_parameters, parameter_index))
				{
					parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
					match_assert_valid_real(THIS_FILE, 152, parameters[parameter_index]);
				}
			}

			real percentage_velocity_lost = delta_time * parameters[c_particle_movement_definition::_physics_parameter_air_friction];
			real percentage_angular_velocity_lost = delta_time * parameters[c_particle_movement_definition::_physics_parameter_rotational_friction];

			percentage_velocity_lost = PIN(percentage_velocity_lost, 0.0f, 1.0f);
			percentage_angular_velocity_lost = PIN(percentage_angular_velocity_lost, 0.0f, 1.0f);

			match_assert_valid_real_point3d(THIS_FILE, 162, &particle->m_position);
			match_assert_valid_real_vector3d(THIS_FILE, 163, &particle->m_velocity);

			particle->m_velocity.k -= global_gravity_get() * delta_time * parameters[c_particle_movement_definition::_physics_parameter_gravity];
			scale_vector3d(&particle->m_velocity, 1.0f - percentage_velocity_lost, &particle->m_velocity);
			particle->m_angular_velocity = (1.0f - percentage_angular_velocity_lost) * particle->m_angular_velocity;

			match_assert_valid_real_point3d(THIS_FILE, 171, &particle->m_position);
			match_assert_valid_real_vector3d(THIS_FILE, 172, &particle->m_velocity);

			c_particle::g_particle_information.m_physics_particle_count++;
		}
	}
}

void c_particle_controller::update_particles_collider(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time, unsigned long flags) const
{
	c_particle_controller_parameter const *parameter_list = get_parameter_list();
	c_particle_definition_interface const *particle_def = system->get_particle_definition_interface();
	long particle_index = particle_list_head;
	c_particle_state_list state_list;
	real parameters[c_particle_movement_definition::k_collider_parameter_count] = { 0.0f, 0.0f };
	unsigned long constant_parameters = m_constant_parameters;

	state_list.set_particle_system(system);
	state_list.update_states(m_used_particle_states & k_states_shared_by_particles);

	for (long parameter_index = 0; parameter_index < NUMBEROF(parameters) && constant_parameters != 0; parameter_index++)
	{
		if (TEST_BIT(constant_parameters, parameter_index))
		{
			parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
			SET_BIT(constant_parameters, parameter_index, false);
		}
	}

	while (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);

		particle_index = particle->m_next_particle;

		if (particle->get_can_update())
		{
			c_particle::g_particle_information.m_collision_particle_count++;

			if (particle->m_collision_countdown == 0)
			{
				unsigned long collision_flags = FLAG(_collision_test_front_facing_surfaces_bit);

				state_list.set_particle(particle);
				state_list.update_states(m_used_particle_states & c_particle_state::k_particle_states);

				SET_BIT(collision_flags, _collision_test_structure_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_structure));
				SET_BIT(collision_flags, _collision_test_instanced_geometry_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_structure));
				SET_BIT(collision_flags, _collision_test_media_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_media));
				SET_BIT(collision_flags, _collision_test_objects_vehicles_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_vehicles));
				SET_BIT(collision_flags, _collision_test_objects_scenery_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_scenery));
				SET_BIT(collision_flags, _collision_test_objects_bipeds_bit, TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_bipeds));

				if (TEST_MASK(collision_flags, FLAG(_collision_test_objects_bipeds_bit) | FLAG(_collision_test_objects_vehicles_bit) | FLAG(_collision_test_objects_scenery_bit)))
				{
					SET_BIT(collision_flags, _collision_test_objects_bit, true);
				}

				/* Vehicles and bipeds are not in this test, but physics is. */
				if (!TEST_BIT(flags, c_particle_movement_definition::_flag_physics) &&
					!TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_structure) &&
					!TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_media) &&
					!TEST_BIT(flags, c_particle_movement_definition::_flag_collide_with_scenery))
				{
					SET_BIT(particle->m_flags, c_particle::_particle_flag_colliding_bit, false);
				}
				else
				{
					collision_log_begin_user(THIS_FILE, 250, _collision_user_particles);

					collision_result collision;
					real_vector3d displacement;
					real_point3d position = particle->m_position;

					match_assert_valid_real_point3d(THIS_FILE, 256, &particle->m_position);
					match_assert_valid_real_vector3d(THIS_FILE, 257, &particle->m_velocity);

					displacement.i = particle->m_velocity.i * delta_time * 2.0f * k_collision_test_updates;
					displacement.j = particle->m_velocity.j * delta_time * 2.0f * k_collision_test_updates;
					displacement.k = particle->m_velocity.k * delta_time * 2.0f * k_collision_test_updates;
					position.x -= particle->m_velocity.i * delta_time;
					position.y -= particle->m_velocity.j * delta_time;
					position.z -= particle->m_velocity.k * delta_time;

					c_particle::g_particle_information.m_colliding_particle_count++;

					if (collision_test_vector(collision_flags, &position, &displacement, NONE, NONE, &collision))
					{
						if (collision.t < k_collision_test_fraction_per_update)
						{
							for (long parameter_index = 0; parameter_index < NUMBEROF(parameters) && constant_parameters != 0; parameter_index++)
							{
								if (TEST_BIT(constant_parameters, parameter_index))
								{
									parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
									SET_BIT(constant_parameters, parameter_index, false);
								}
							}

							real_vector3d velocity_parallel;
							real_vector3d velocity_perpendicular;
							real friction = 1.0f - parameters[c_particle_movement_definition::_collider_parameter_friction];
							real elasticity = parameters[c_particle_movement_definition::_collider_parameter_elasticity];
							real push_out_distance = 0.005f;
							c_particle_collision_event event_info;

							component_vectors_from_normal3d(&particle->m_velocity, &collision.plane.n, &velocity_parallel, &velocity_perpendicular);

							particle->m_position.x = push_out_distance * collision.plane.n.i + collision.point.x;
							particle->m_position.y = push_out_distance * collision.plane.n.j + collision.point.y;
							particle->m_position.z = push_out_distance * collision.plane.n.k + collision.point.z;

							event_info.initialize(&particle->m_position, &particle->m_velocity, &collision.plane.n, collision.global_material_type);

							particle->m_velocity.i = friction * velocity_perpendicular.i - elasticity * velocity_parallel.i;
							particle->m_velocity.j = friction * velocity_perpendicular.j - elasticity * velocity_parallel.j;
							particle->m_velocity.k = friction * velocity_perpendicular.k - elasticity * velocity_parallel.k;
							particle->m_angular_velocity = particle->m_angular_velocity * friction;

							if (!TEST_BIT(particle->m_flags, c_particle::_particle_flag_colliding_bit))
							{
								c_particle_system_definition const *system_def = system->get_particle_system_definition();

								if (system_def->get_camera_mode() != _effect_camera_mode_first_person_only && particle_def->get_collision_effect() != NONE)
								{
									particle->play_effect(system->get_particle_definition_index(), particle_def->get_collision_effect_type(), particle_def->get_collision_effect(), &event_info);
								}

								SET_BIT(particle->m_flags, c_particle::_particle_flag_colliding_bit, true);
							}

							SET_BIT(particle->m_flags, c_particle::_particle_flag_potentially_at_rest_bit, collision.plane.n.k > 0.8f);

							if ((collision.type == _collision_result_structure && particle_def->get_particle_dies_on_structure_collision()) ||
								(collision.type == _collision_result_instanced_geometry && particle_def->get_particle_dies_on_structure_collision()) ||
								(collision.type == _collision_result_media && particle_def->get_particle_dies_on_media_collision()))
							{
								particle->kill();
							}

							match_assert_valid_real_point3d(THIS_FILE, 337, &particle->m_position);
							match_assert_valid_real_vector3d(THIS_FILE, 338, &particle->m_velocity);
						}
						else
						{
							particle->m_collision_countdown = 0;
						}
					}
					else
					{
						particle->m_collision_countdown = k_collision_countdown_reset;
						SET_BIT(particle->m_flags, c_particle::_particle_flag_colliding_bit, false);
					}

					collision_log_end_user(THIS_FILE, 353);
				}
			}
			else
			{
				particle->m_collision_countdown--;
			}
		}
	}
}

void c_particle_controller::update_particles_flocking(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
	c_particle_controller_parameter const *parameters = get_parameter_list();
	long particle_index = particle_list_head;
	c_particle_state_list state_list;

	state_list.set_particle_system(system);
	state_list.update_states(m_used_particle_states & k_states_shared_by_particles);

	while (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);

		state_list.set_particle(particle);
		state_list.update_states(m_used_particle_states & c_particle_state::k_particle_states);

		particle_index = particle->m_next_particle;

		c_particle const *closest_neighbor = calculate_closest_neighbor(particle, particle_list_head, system);
		real minimum_velocity = parameters[c_particle_movement_definition::_flocking_parameter_minimum_velocity].get_property().evaluate(&state_list);
		real maximum_velocity = parameters[c_particle_movement_definition::_flocking_parameter_maximum_velocity].get_property().evaluate(&state_list);
		real max_acceleration = parameters[c_particle_movement_definition::_flocking_parameter_maximum_acceleration].get_property().evaluate(&state_list);
		real new_velocity_magnitude_squared;
		real acceleration_magnitude;
		real_vector3d acceleration;
		real_vector3d old_vel;

		acceleration.i = 0.0f;
		acceleration.j = 0.0f;
		acceleration.k = 0.0f;

		if (closest_neighbor)
		{
			accumulate_separation_force(particle, closest_neighbor,
				parameters[c_particle_movement_definition::_flocking_parameter_separation_distance].get_property().evaluate(&state_list),
				parameters[c_particle_movement_definition::_flocking_parameter_separation_weight].get_property().evaluate(&state_list),
				&acceleration);
			accumulate_alignment_force(particle, closest_neighbor,
				parameters[c_particle_movement_definition::_flocking_parameter_alignment_weight].get_property().evaluate(&state_list),
				&acceleration);
		}

		accumulate_cohesion_force(particle, location->get_position(),
			parameters[c_particle_movement_definition::_flocking_parameter_cohesion_distance].get_property().evaluate(&state_list),
			parameters[c_particle_movement_definition::_flocking_parameter_cohesion_weight].get_property().evaluate(&state_list),
			&acceleration);
		accumulate_avoidance_force(particle,
			parameters[c_particle_movement_definition::_flocking_parameter_avoidance_distance].get_property().evaluate(&state_list),
			&acceleration);

		scale_vector3d(&acceleration, delta_time, &acceleration);

		acceleration_magnitude = approximate_square_root(dot_product3d(&acceleration, &acceleration));

		if (acceleration_magnitude > max_acceleration)
		{
			approximate_normalize3d(&acceleration);
			scale_vector3d(&acceleration, max_acceleration, &acceleration);
		}

		old_vel = particle->m_velocity;
		scale_vector3d(&old_vel, 0.75f, &old_vel);
		add_vectors3d(&particle->m_velocity, &acceleration, &particle->m_velocity);
		scale_vector3d(&particle->m_velocity, 0.25f, &particle->m_velocity);
		add_vectors3d(&particle->m_velocity, &old_vel, &particle->m_velocity);

		new_velocity_magnitude_squared = dot_product3d(&particle->m_velocity, &particle->m_velocity);

		if (new_velocity_magnitude_squared > maximum_velocity * maximum_velocity)
		{
			approximate_normalize3d(&particle->m_velocity);
			scale_vector3d(&particle->m_velocity, maximum_velocity, &particle->m_velocity);
		}
		else if (new_velocity_magnitude_squared < minimum_velocity * minimum_velocity)
		{
			approximate_normalize3d(&particle->m_velocity);
			scale_vector3d(&particle->m_velocity, minimum_velocity, &particle->m_velocity);
		}
	}
}

static c_particle const *calculate_closest_neighbor(c_particle *particle, long particle_list_head, c_particle_system const *system)
{
	long particle_index = particle_list_head;
	real closest_distance_squared = 0.0f;
	c_particle const *closest_neighbor = NULL;
	real_vector3d direction = particle->m_velocity;

	approximate_normalize3d(&direction);

	while (particle_index != NONE)
	{
		c_particle const *neighbor = c_particle::get(particle_index);

		particle_index = neighbor->m_next_particle;

		if (neighbor != particle)
		{
			real_vector3d delta;

			vector_from_points3d(&neighbor->m_position, &particle->m_position, &delta);

			real distance_squared = dot_product3d(&delta, &delta);

			if (distance_squared < closest_distance_squared || closest_neighbor == NULL)
			{
				closest_neighbor = neighbor;
				closest_distance_squared = distance_squared;
			}
		}
	}

	return closest_neighbor;
}

static void accumulate_separation_force(c_particle const *particle, c_particle const *neighbor, real separation_distance, real separation_weight, real_vector3d *force)
{
	match_assert(THIS_FILE, 424, force!=NULL);

	if (!realcmp(separation_weight, 0.0f))
	{
		real_vector3d delta;

		vector_from_points3d(&neighbor->m_position, &particle->m_position, &delta);

		real distance_squared = dot_product3d(&delta, &delta);
		real ratio = approximate_square_root(distance_squared) / MAX(separation_distance, 0.1f);

		vector_from_points3d(&particle->m_position, &neighbor->m_position, &delta);
		approximate_normalize3d(&delta);

		if (ratio < 1.0f)
		{
			scale_vector3d(&delta, -ratio * separation_weight, &delta);
		}
		else
		{
			scale_vector3d(&delta, separation_weight, &delta);
		}

		add_vectors3d(force, &delta, force);
	}
}

static void accumulate_cohesion_force(c_particle const *particle, real_point3d const *position, real cohesion_distance, real cohesion_weight, real_vector3d *acceleration)
{
	if (cohesion_distance > 0.0f)
	{
		real_vector3d delta;

		vector_from_points3d(&particle->m_position, position, &delta);

		real distance = dot_product3d(&delta, &delta);

		distance = approximate_square_root(distance);
		cohesion_weight = distance / cohesion_distance * cohesion_weight;

		approximate_normalize3d(&delta);
		scale_vector3d(&delta, cohesion_weight, &delta);
		add_vectors3d(acceleration, &delta, acceleration);
	}
}

static void accumulate_alignment_force(c_particle const *particle, c_particle const *neighbor, real alignment_weight, real_vector3d *acceleration)
{
	real_vector3d delta;
	real_vector3d direction = particle->m_velocity;
	real_vector3d neighbor_direction = neighbor->m_velocity;

	approximate_normalize3d(&direction);
	approximate_normalize3d(&neighbor_direction);
	subtract_vectors3d(&neighbor_direction, &direction, &delta);
	scale_vector3d(&delta, alignment_weight, &delta);
	add_vectors3d(acceleration, &delta, acceleration);
}

static void accumulate_avoidance_force(c_particle const *particle, real avoidance_distance, real_vector3d *acceleration)
{
	unsigned long collision_flags = FLAG(_collision_test_front_facing_surfaces_bit);

	SET_BIT(collision_flags, _collision_test_structure_bit, true);
	SET_BIT(collision_flags, _collision_test_instanced_geometry_bit, true);

	collision_log_begin_user(THIS_FILE, 522, _collision_user_particles);

	collision_result collision;
	real_vector3d displacement = particle->m_velocity;

	approximate_normalize3d(&displacement);
	scale_vector3d(&displacement, avoidance_distance, &displacement);

	if (collision_test_vector(collision_flags, &particle->m_position, &displacement, NONE, NONE, &collision))
	{
		real_point3d new_pos;
		real_point3d target_location;
		real push_out_distance = 0.1f;

		new_pos.x = particle->m_position.x + particle->m_velocity.i;
		new_pos.y = particle->m_position.y + particle->m_velocity.j;
		new_pos.z = particle->m_position.z + particle->m_velocity.k;
		target_location.x = push_out_distance * collision.plane.n.i + collision.point.x;
		target_location.y = push_out_distance * collision.plane.n.j + collision.point.y;
		target_location.z = push_out_distance * collision.plane.n.k + collision.point.z;

		acceleration->i += collision.plane.n.i;
		acceleration->j += collision.plane.n.j;
		acceleration->k += collision.plane.n.k;
	}

	collision_log_end_user(THIS_FILE, 578);
}

void c_particle_controller::update_particles_wind(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
	c_particle_controller_parameter const *parameter_list = get_parameter_list();
	long particle_index = particle_list_head;
	c_particle_state_list state_list;
	real parameters[c_particle_movement_definition::k_wind_parameter_count] = { 0.0f, 0.0f, 0.0f };
	unsigned long constant_parameters = m_constant_parameters;

	state_list.set_particle_system(system);
	state_list.update_states(m_used_particle_states & k_states_shared_by_particles);

	for (long parameter_index = 0; parameter_index < NUMBEROF(parameters) && constant_parameters != 0; parameter_index++)
	{
		if (TEST_BIT(constant_parameters, parameter_index))
		{
			parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
			SET_BIT(constant_parameters, parameter_index, false);
			match_assert_valid_real(THIS_FILE, 694, parameters[parameter_index]);
		}
	}

	while (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);

		particle_index = particle->m_next_particle;

		if (particle->get_can_update())
		{
			real_vector3d wind;
			real wind_scale;
			real_vector3d scaled_wind;

			state_list.set_particle(particle);
			state_list.update_states(m_used_particle_states & c_particle_state::k_particle_states);

			for (long parameter_index = 0; parameter_index < NUMBEROF(parameters); parameter_index++)
			{
				if (!TEST_BIT(m_constant_parameters, parameter_index))
				{
					parameters[parameter_index] = parameter_list[parameter_index].get_property().evaluate(&state_list);
					match_assert_valid_real(THIS_FILE, 719, parameters[parameter_index]);
				}
			}

			scenario_get_wind(system->get_location(), &particle->m_position, &wind, 0);

			wind_scale = periodic_function_evaluate(_periodic_function_wander, (real)game_time_get() * game_tick_length() + delta_time * parameters[c_particle_movement_definition::_wind_parameter_wind_spread]);
			wind_scale = wind_scale - 0.5f;
			wind_scale = wind_scale * delta_time;

			particle->m_angular_velocity += wind_scale * parameters[c_particle_movement_definition::_wind_parameter_wind_angular_acceleration];
			scale_vector3d(&wind, wind_scale * parameters[c_particle_movement_definition::_wind_parameter_wind_scale], &scaled_wind);
			add_vectors3d(&particle->m_velocity, &scaled_wind, &particle->m_velocity);
		}
	}
}

void c_particle_controller::update_particles_debris(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
}

void c_particle_movement_definition::update_particles(c_particle_system const *system, c_particle_location const *location, long particle_list_head, real delta_time) const
{
	for (long controller_index = 0; controller_index < m_controllers.count; controller_index++)
	{
		c_particle_controller const *controller = get_controller_by_index(controller_index);

		controller->update_particles(system, location, particle_list_head, delta_time, m_flags);
	}
}

c_particle_controller const *c_particle_movement_definition::get_controller_by_index(long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_controllers, index, c_particle_controller const);
}

#ifdef TAG_BUILD

c_particle_controller_parameter *c_particle_controller::find_parameter(
	long parameter_id)
{
	c_particle_controller_parameter *result = NULL;

	for (long parameter_index = 0; parameter_index < m_parameters.count; parameter_index++)
	{
		c_particle_controller_parameter *parameter = get_parameter(parameter_index);

		if (parameter->get_parameter_id() == parameter_id)
		{
			result = parameter;
			break;
		}
	}

	return result;
}

c_particle_controller_parameter *c_particle_controller::add_parameter(
	long parameter_id)
{
	c_particle_controller_parameter *parameter = find_parameter(parameter_id);

	if (!parameter)
	{
		long parameter_index = tag_block_add_element(&m_parameters);

		if (parameter_index != NONE)
		{
			parameter = get_parameter(parameter_index);
			parameter->set_parameter_id(parameter_id);
		}
	}

	return parameter;
}

void c_particle_controller::delete_parameter(
	long parameter_id)
{
	for (long parameter_index = 0; parameter_index < m_parameters.count; parameter_index++)
	{
		c_particle_controller_parameter *parameter = get_parameter(parameter_index);

		if (parameter->get_parameter_id() == parameter_id)
		{
			tag_block_delete_element(&m_parameters, parameter_index);
			break;
		}
	}
}

bool __cdecl c_particle_controller_parameter::sort_function(
	void const *a,
	void const *b,
	void const *data)
{
	c_particle_controller_parameter const *parameter_a = (c_particle_controller_parameter const *)a;
	c_particle_controller_parameter const *parameter_b = (c_particle_controller_parameter const *)b;

	return parameter_a->get_parameter_id() > parameter_b->get_parameter_id();
}

void c_particle_controller::sort_parameters(void)
{
	if (m_parameters.count > 0)
	{
		qsort_elements(TAG_BLOCK_GET_ELEMENT(&m_parameters, 0, c_particle_controller_parameter), m_parameters.count, sizeof(c_particle_controller_parameter), c_particle_controller_parameter::sort_function, NULL);
	}
}

void c_particle_controller::postprocess(void)
{
	m_constant_parameters = 0;
	m_used_particle_states = 0;

	for (long parameter_index = 0; parameter_index < m_parameters.count; parameter_index++)
	{
		c_particle_controller_parameter *parameter = get_parameter(parameter_index);

		parameter->get_property().postprocess(true);
		SET_BIT(m_constant_parameters, parameter->get_parameter_id(), parameter->get_property().same_for_all_particles());
		m_used_particle_states |= parameter->get_property().get_used_particle_states();
	}
}

c_particle_controller *c_particle_movement_definition::find_controller(
	long type)
{
	c_particle_controller *result = NULL;

	for (long controller_index = 0; controller_index < m_controllers.count; controller_index++)
	{
		c_particle_controller *controller = TAG_BLOCK_GET_ELEMENT(&m_controllers, controller_index, c_particle_controller);

		if (controller->get_type() == type)
		{
			result = controller;
			break;
		}
	}

	return result;
}

c_particle_property *c_particle_movement_definition::find_property(
	long type,
	long parameter_id)
{
	c_particle_property *property = NULL;
	c_particle_controller *controller = find_controller(type);

	if (controller)
	{
		c_particle_controller_parameter *parameter = controller->find_parameter(parameter_id);

		if (parameter)
		{
			property = &parameter->get_property();
		}
	}

	return property;
}

c_particle_property *c_particle_movement_definition::find_template_property(
	long type,
	long parameter_id)
{
	c_particle_property *property = NULL;

	resolve_tag_reference(&m_template);

	if (m_template.index != NONE)
	{
		c_particle_movement_definition *definition = get_writable(m_template.index);

		property = definition->find_property(type, parameter_id);
		if (!property)
		{
			property = definition->find_template_property(type, parameter_id);
		}
	}

	return property;
}

/* A new property begins with the value of the template. */
c_particle_property *c_particle_movement_definition::add_property(
	long type,
	long parameter_id)
{
	c_particle_property *property = NULL;
	c_particle_controller *controller = find_controller(type);

	if (!controller)
	{
		long controller_index = tag_block_add_element(&m_controllers);

		if (controller_index != NONE)
		{
			controller = TAG_BLOCK_GET_ELEMENT(&m_controllers, controller_index, c_particle_controller);
			controller->set_type(type);
		}
	}

	if (controller)
	{
		c_particle_controller_parameter *parameter = controller->find_parameter(parameter_id);

		if (!parameter)
		{
			parameter = controller->add_parameter(parameter_id);

			if (parameter)
			{
				c_particle_property const *template_property = find_template_property(type, parameter_id);

				if (template_property)
				{
					parameter->get_property().duplicate(template_property);
				}
				else
				{
					c_function_definition &function = parameter->get_property().get_function();

					function.set_function_type(c_function_definition::_function_type_constant);
					function.set_ranged(false);
					function.set_clamp_range_min(1.0f);
					function.set_clamp_range_max(1.0f);
				}
			}
		}

		if (parameter)
		{
			property = &parameter->get_property();
		}
	}

	return property;
}

void c_particle_movement_definition::delete_property(
	long type,
	long parameter_id)
{
	c_particle_controller *controller = find_controller(type);

	if (controller)
	{
		controller->delete_parameter(parameter_id);
	}
}

void c_particle_movement_definition::sort_properties(
	long type)
{
	c_particle_controller *controller = find_controller(type);

	if (controller)
	{
		controller->sort_parameters();
	}
}

bool __cdecl c_particle_controller::sort_function(
	void const *a,
	void const *b,
	void const *data)
{
	c_particle_controller const *controller_a = (c_particle_controller const *)a;
	c_particle_controller const *controller_b = (c_particle_controller const *)b;
	long order_a = 0;
	long order_b = 0;

	while (particle_controller_order[order_a] != controller_a->get_type() && order_a < NUMBEROF(particle_controller_order))
	{
		order_a++;
	}

	while (particle_controller_order[order_b] != controller_b->get_type() && order_b < NUMBEROF(particle_controller_order))
	{
		order_b++;
	}

	return order_a > order_b;
}

void c_particle_movement_definition::sort_controllers(void)
{
	if (m_controllers.count > 0)
	{
		qsort_elements(TAG_BLOCK_GET_ELEMENT(&m_controllers, 0, c_particle_controller), m_controllers.count, sizeof(c_particle_controller), c_particle_controller::sort_function, NULL);
	}
}

/* The flags say which controllers there are: adds and removes them with all their parameters. */
bool c_particle_movement_definition::postprocess(
	long tag_index,
	bool for_editing)
{
	if (!for_editing)
	{
		c_particle_movement_definition *particle_movement = get_writable(tag_index);

		match_assert(THIS_FILE, 1055, particle_movement);

		unsigned long const type_flags[c_particle_movement_definition::k_type_count] =
		{
			FLAG(_flag_physics),
			FLAG(_flag_collide_with_structure) | FLAG(_flag_collide_with_media) | FLAG(_flag_collide_with_scenery) | FLAG(_flag_collide_with_vehicles) | FLAG(_flag_collide_with_bipeds),
			FLAG(_flag_flocking),
			FLAG(_flag_wind)
		};
		unsigned long const parameter_count[c_particle_movement_definition::k_type_count] =
		{
			k_physics_parameter_count,
			k_collider_parameter_count,
			k_flocking_parameter_count,
			k_wind_parameter_count
		};

		for (long type = 0; type < c_particle_movement_definition::k_type_count; type++)
		{
			if (TEST_MASK(type_flags[type], particle_movement->m_flags))
			{
				if (!particle_movement->find_controller(type))
				{
					long controller_index = tag_block_add_element(&particle_movement->m_controllers);

					if (controller_index != NONE)
					{
						c_particle_controller *controller = TAG_BLOCK_GET_ELEMENT(&particle_movement->m_controllers, controller_index, c_particle_controller);

						controller->set_type(type);
					}
				}

				for (unsigned long parameter_id = 0; parameter_id < parameter_count[type]; parameter_id++)
				{
					particle_movement->add_property(type, parameter_id);
				}

				particle_movement->sort_properties(type);
				particle_movement->find_controller(type)->postprocess();
			}
			else
			{
				c_particle_controller *controller = particle_movement->find_controller(type);
				c_particle_controller *controllers = (c_particle_controller *)tag_block_get_address(&particle_movement->m_controllers);

				if (controller && controllers)
				{
					tag_block_delete_element(&particle_movement->m_controllers, controller - controllers);
				}
			}
		}

		particle_movement->sort_controllers();
	}

	return true;
}

#endif
