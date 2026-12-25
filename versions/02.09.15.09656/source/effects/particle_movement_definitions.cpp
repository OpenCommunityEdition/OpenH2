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

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\effects\\particle_movement_definitions.cpp"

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
					real_point3d position = particle->m_position;
					real_vector3d displacement;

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

							real friction = 1.0f - parameters[c_particle_movement_definition::_collider_parameter_friction];
							real elasticity = parameters[c_particle_movement_definition::_collider_parameter_elasticity];
							real push_out_distance = 0.005f;
							real_vector3d velocity_parallel;
							real_vector3d velocity_perpendicular;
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
		real_vector3d accumulated_force = { 0.0f, 0.0f, 0.0f };

		if (closest_neighbor)
		{
			accumulate_separation_force(particle, closest_neighbor,
				parameters[c_particle_movement_definition::_flocking_parameter_separation_distance].get_property().evaluate(&state_list),
				parameters[c_particle_movement_definition::_flocking_parameter_separation_weight].get_property().evaluate(&state_list),
				&accumulated_force);
			accumulate_alignment_force(particle, closest_neighbor,
				parameters[c_particle_movement_definition::_flocking_parameter_alignment_weight].get_property().evaluate(&state_list),
				&accumulated_force);
		}

		accumulate_cohesion_force(particle, location->get_position(),
			parameters[c_particle_movement_definition::_flocking_parameter_cohesion_distance].get_property().evaluate(&state_list),
			parameters[c_particle_movement_definition::_flocking_parameter_cohesion_weight].get_property().evaluate(&state_list),
			&accumulated_force);
		accumulate_avoidance_force(particle,
			parameters[c_particle_movement_definition::_flocking_parameter_avoidance_distance].get_property().evaluate(&state_list),
			&accumulated_force);

		scale_vector3d(&accumulated_force, delta_time, &accumulated_force);

		real acceleration_magnitude = approximate_square_root(dot_product3d(&accumulated_force, &accumulated_force));

		if (acceleration_magnitude > max_acceleration)
		{
			approximate_normalize3d(&accumulated_force);
			scale_vector3d(&accumulated_force, max_acceleration, &accumulated_force);
		}

		real_vector3d old_vel = particle->m_velocity;

		scale_vector3d(&old_vel, 0.75f, &old_vel);
		add_vectors3d(&particle->m_velocity, &accumulated_force, &particle->m_velocity);
		scale_vector3d(&particle->m_velocity, 0.25f, &particle->m_velocity);
		add_vectors3d(&particle->m_velocity, &old_vel, &particle->m_velocity);

		real new_velocity_magnitude_squared = dot_product3d(&particle->m_velocity, &particle->m_velocity);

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
	real_vector3d direction = particle->m_velocity;
	real_vector3d neighbor_direction = neighbor->m_velocity;
	real_vector3d delta;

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
		real push_out_distance = 0.1f;
		real_point3d target_location;
		real_point3d new_position;

		target_location.x = particle->m_position.x + particle->m_velocity.i;
		target_location.y = particle->m_position.y + particle->m_velocity.j;
		target_location.z = particle->m_position.z + particle->m_velocity.k;
		new_position.x = push_out_distance * collision.plane.n.i + collision.point.x;
		new_position.y = push_out_distance * collision.plane.n.j + collision.point.y;
		new_position.z = push_out_distance * collision.plane.n.k + collision.point.z;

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

			real_vector3d wind;
			real_vector3d scaled_wind;
			real wind_scale;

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
