/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_emitter.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_location.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\effects\\particle_emitter.cpp"

enum
{
	k_maximum_collision_countdown = 5,
	k_maximum_colliding_particles = 40,
	k_colliding_particles_warning_interval = 5000
};

enum
{
	_particle_movement_collision_flags =
		FLAG(c_particle_movement_definition::_flag_collide_with_structure) |
		FLAG(c_particle_movement_definition::_flag_collide_with_media) |
		FLAG(c_particle_movement_definition::_flag_collide_with_scenery) |
		FLAG(c_particle_movement_definition::_flag_collide_with_vehicles) |
		FLAG(c_particle_movement_definition::_flag_collide_with_bipeds)
};

/* ---------- globals */

s_data_array *c_particle_emitter::g_particle_emitter_data_array;

/* ---------- public code */

void c_particle_emitter::initialize_for_game(void)
{
	match_vassert(THIS_FILE, 32, g_particle_emitter_data_array == NULL, "c_particle_emitter::initialize_for_game - already initialized");
	g_particle_emitter_data_array = data_new("particle_emitter", k_maximum_particle_emitters, sizeof(c_particle_emitter), 0, THIS_FILE, 34, g_gamestate_allocation);
}

void c_particle_emitter::initialize_for_map(void)
{
	match_vassert(THIS_FILE, 40, g_particle_emitter_data_array != NULL, "c_particle_emitter::initialize_for_map - not initialized");
	data_make_valid(g_particle_emitter_data_array);
}

void c_particle_emitter::dispose_from_map(void)
{
	match_vassert(THIS_FILE, 48, g_particle_emitter_data_array != NULL, "c_particle_emitter::dispose_from_map - not initialized");
	data_make_invalid(g_particle_emitter_data_array);
}

void c_particle_emitter::dispose_from_game(void)
{
	match_vassert(THIS_FILE, 56, g_particle_emitter_data_array != NULL, "c_particle_emitter::dispose_from_game - not initialized");
	g_particle_emitter_data_array = NULL;
}

long c_particle_emitter::create(void)
{
	long emitter_index = datum_new(g_particle_emitter_data_array);
	if (emitter_index != NONE)
	{
		c_particle_emitter *emitter = get(emitter_index);

		emitter->m_next_sibling_index = NONE;
		emitter->m_particle_count = 0;
		emitter->m_particle_list_head = NONE;
		emitter->m_particle_accumulator = 0.0f;
	}
	return emitter_index;
}

void c_particle_emitter::destroy(long emitter_index)
{
	c_particle_emitter *emitter = get(emitter_index);

	emitter->release_particles();
	datum_delete(g_particle_emitter_data_array, emitter_index);
}

void c_particle_emitter::update(c_particle_system *parent_system, c_particle_location *parent_location, c_particle_system_definition const *system_def, c_particle_emitter_definition const *emitter_def, real dt, real_rectangle3d *bounds)
{
	match_assert(THIS_FILE, 101, parent_system!=NULL);
	match_assert(THIS_FILE, 102, system_def!=NULL);
	match_assert(THIS_FILE, 103, emitter_def!=NULL);

	c_particle_movement_definition const *particle_movement = emitter_def->get_particle_movement();
	c_particle_definition_interface const *particle_def = system_def->get_particle_definition_interface();

	if (render_debug_emitters)
	{
		real_matrix4x3 matrix;

		matrix.matrix3x3 = m_orientation;
		matrix.position = m_position;
		matrix.scale = 1.0f;
		render_debug_matrix(true, &matrix, 0.5f);
	}

	if (parent_system->get_update_particles())
	{
		long particle_index = m_particle_list_head;
		c_particle *previous_particle = NULL;
		bool particle_expired = false;

		while (particle_index != NONE)
		{
			c_particle *particle = c_particle::get(particle_index);
			long next_particle_index = particle->m_next_particle;

			match_assert(THIS_FILE, 135, TEST_BIT(particle->m_flags, c_particle::_particle_flag_spawned_bit));

			particle->m_age += dt * particle->m_inverse_lifespan;
			if (particle->m_age > 1.0f)
			{
				if (!(parent_system->get_looping_particle() && parent_system->get_enabled()))
				{
					if (!(system_def->get_persistent_particle() && parent_location->get_lod_amount() > 0.0f))
					{
						particle->kill();
						particle_expired = true;
					}
					else
					{
						particle->m_age -= (real)real_to_long_chop(particle->m_age);
					}
				}
				else
				{
					particle->m_age -= (real)real_to_long_chop(particle->m_age);
				}
			}

			if (particle->get_can_update())
			{
				if (!TEST_BIT(particle->m_flags, c_particle::_particle_flag_potentially_at_rest_bit)
					|| magnitude_squared3d(&particle->m_velocity) > 0.0625f)
				{
					SET_BIT(particle->m_flags, c_particle::_particle_flag_potentially_at_rest_bit, false);
					match_assert_valid_real_point3d(THIS_FILE, 169, &particle->m_position);
					match_assert_valid_real_vector3d(THIS_FILE, 170, &particle->m_velocity);
					particle->m_position.x += dt * particle->m_velocity.i;
					particle->m_position.y += dt * particle->m_velocity.j;
					particle->m_position.z += dt * particle->m_velocity.k;
					particle->m_rotation += dt * particle->m_angular_velocity;

					if (render_debug_particles)
					{
						real_point3d world_position = particle->m_position;
						real_vector3d world_velocity = particle->m_velocity;

						if (system_def->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
						{
							matrix3x3_transform_vector(&m_orientation, (real_vector3d const *)&world_position, (real_vector3d *)&world_position);
							world_position.x += m_position.x;
							world_position.y += m_position.y;
							world_position.z += m_position.z;
							matrix3x3_transform_vector(&m_orientation, &world_velocity, &world_velocity);
						}
						if (realcmp(magnitude3d(&world_velocity), 0.0f))
						{
							world_velocity.i = 0.01f;
						}
						render_debug_vector(true, &world_position, &world_velocity, MAX(dt * 2.0f, 0.01f), global_real_argb_red);
					}
				}
				else
				{
					SET_BIT(particle->m_flags, c_particle::_particle_flag_at_rest_bit, true);
				}
			}
			else if (particle->get_is_at_rest() && particle_def->get_particle_dies_at_rest())
			{
				particle->kill();
			}

			if (!particle->get_is_deleted())
			{
				previous_particle = particle;
				match_assert_valid_real_point3d(THIS_FILE, 221, &particle->m_position);
				bounds->x0 = MIN(bounds->x0, particle->m_position.x);
				bounds->y0 = MIN(bounds->y0, particle->m_position.y);
				bounds->z0 = MIN(bounds->z0, particle->m_position.z);
				bounds->x1 = MAX(bounds->x1, particle->m_position.x);
				bounds->y1 = MAX(bounds->y1, particle->m_position.y);
				bounds->z1 = MAX(bounds->z1, particle->m_position.z);
			}
			else
			{
				kill_particle(parent_system, particle);
				c_particle::deallocate(particle_index);
				if (previous_particle != NULL)
				{
					previous_particle->m_next_particle = next_particle_index;
				}
				else
				{
					m_particle_list_head = next_particle_index;
				}
			}
			particle_index = next_particle_index;
		}

		if (particle_movement != NULL && m_particle_list_head != NONE)
		{
			particle_movement->update_particles(parent_system, parent_location, m_particle_list_head, dt);

			if (TEST_MASK(particle_movement->get_flags(), _particle_movement_collision_flags)
				&& m_particle_count >= k_maximum_colliding_particles)
			{
				static unsigned long last_warning_time = 0;

				if (system_milliseconds() - last_warning_time > k_colliding_particles_warning_interval)
				{
					last_warning_time = system_milliseconds();
					error(_error_category_effects, _error_silent, "WARNING: particle system '%s' has %d colliding particles",
						tag_get_name(parent_system->get_tag_definition_index()), m_particle_count);
				}
			}
		}

		if (system_def->get_glow() && particle_expired)
		{
			parent_system->set_update_particles(false);
		}
	}

	c_particle::g_particle_information.m_emitter_count++;
	c_particle::g_particle_information.m_active_particle_count += m_particle_count;
	c_particle::g_particle_information.m_allocated_particle_count += m_particle_count;
}

/* The original compiled this function without optimization in its release versions as well. */
#pragma optimize("", off)
void c_particle_emitter::pulse(real dt, c_particle_system *parent_system, c_particle_emitter_definition const *emitter_def, c_particle_state_list *particle_states, real_matrix4x3 const *parent_orientation, unsigned long tint_color)
{
	c_particle_system_definition const *system_def = parent_system->get_particle_system_definition();
	real scale = 1.0f;

	m_previous_position = m_position;

	if (parent_orientation != NULL)
	{
		real_euler_angles2d const &rotation = emitter_def->get_rotation();
		real_vector3d translational_offset;

		if (parent_system->get_in_sky())
		{
			scale = parent_orientation->scale;
		}
		match_assert(THIS_FILE, 310, IN_RANGE(parent_orientation->scale, 0.0f, 1024.0f*1024.f));

		m_orientation.forward = parent_orientation->forward;
		m_orientation.left = parent_orientation->left;
		m_orientation.up = parent_orientation->up;
		m_position = parent_orientation->position;
		m_position.x *= scale;
		m_position.y *= scale;
		m_position.z *= scale;
		matrix3x3_transform_vector(&m_orientation, &emitter_def->get_translational_offset(), &translational_offset);
		if (!realcmp(rotation.pitch, 0.0f) || !realcmp(rotation.yaw, 0.0f))
		{
			real_matrix3x3 rotate_matrix;

			matrix3x3_from_angles(&rotate_matrix, rotation.yaw, rotation.pitch, 0.0f);
			matrix3x3_multiply(&m_orientation, &rotate_matrix, &m_orientation);
		}
		m_position.x += translational_offset.i;
		m_position.y += translational_offset.j;
		m_position.z += translational_offset.k;
	}

	if (!system_def->get_looping_particle() || m_particle_list_head == NONE)
	{
		m_particle_accumulator += emitter_def->calc_emission_rate(particle_states) * dt;
	}

	if (m_particle_accumulator + 0.0001f >= 1.0f)
	{
		real particle_t = 0.0f;
		real particle_t_delta;

		if (parent_system->get_was_pulsed() && parent_system->get_particle_system_definition()->get_spread_between_ticks())
		{
			particle_t_delta = 1.0f / m_particle_accumulator;
			particle_t = 0.0f;
		}
		else
		{
			particle_t_delta = 0.0f;
			particle_t = 1.0f;
			dt = 0.0f;
		}

		while (m_particle_accumulator + 0.0001f >= 1.0f)
		{
			m_particle_accumulator -= 1.0f;
			spawn_particle(particle_states, parent_system, emitter_def, tint_color, particle_t, dt, scale);
			particle_t += particle_t_delta;
		}
	}
}
#pragma optimize("", on)

void c_particle_emitter::pulse_location(c_particle_emitter_definition const *emitter_def, real_matrix4x3 const *parent_orientation)
{
	if (parent_orientation != NULL)
	{
		real_euler_angles2d const &rotation = emitter_def->get_rotation();
		real_vector3d translational_offset;

		m_orientation.forward = parent_orientation->forward;
		m_orientation.left = parent_orientation->left;
		m_orientation.up = parent_orientation->up;
		m_position = parent_orientation->position;
		matrix3x3_transform_vector(&m_orientation, &emitter_def->get_translational_offset(), &translational_offset);
		if (!realcmp(rotation.pitch, 0.0f) || !realcmp(rotation.yaw, 0.0f))
		{
			real_matrix3x3 rotate_matrix;

			matrix3x3_from_angles(&rotate_matrix, rotation.yaw, rotation.pitch, 0.0f);
			matrix3x3_multiply(&m_orientation, &rotate_matrix, &m_orientation);
		}
		m_position.x += translational_offset.i;
		m_position.y += translational_offset.j;
		m_position.z += translational_offset.k;
	}
}

void c_particle_emitter::spawn_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, c_particle_emitter_definition const *emitter_def, unsigned long tint_color, real particle_t, real dt, real scale)
{
	long effect_index = parent_system->get_effect_index();

	if (effect_index == NONE || effect_get_visible(effect_index))
	{
		long particle_index = c_particle::allocate();
		if (particle_index != NONE)
		{
			c_particle *particle = c_particle::get(particle_index);
			c_particle_system_definition const *system_def = parent_system->get_particle_system_definition();

			particle->m_next_particle = m_particle_list_head;
			m_particle_list_head = particle_index;
			particle->m_flags = FLAG(c_particle::_particle_flag_spawned_bit);
			particle->m_collision_countdown = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 434, 0, k_maximum_collision_countdown);
			particle->m_age = 0.0f;
			particle->m_random_seed[0] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 436, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
			particle->m_random_seed[1] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 437, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
			particle->m_random_seed[2] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 438, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
			particle->m_random_seed[3] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 439, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
			particle->m_emission_time = parent_system->get_age();
			particle_states->set_particle(particle);
			particle_states->update_states(c_particle_state::k_particle_states);
			emitter_def->initialize_particle(particle_states, particle, parent_system);

			match_assert_valid_real(THIS_FILE, 448, scale);
			match_assert_valid_real_point3d(THIS_FILE, 449, &particle->m_position);
			match_assert_valid_real_vector3d(THIS_FILE, 450, &particle->m_velocity);

			particle->m_position.x *= scale;
			particle->m_position.y *= scale;
			particle->m_position.z *= scale;
			particle->m_age += dt * particle_t * particle->m_inverse_lifespan;

			if (system_def->get_coordinate_system() == c_particle_system_definition::_coordinate_system_world)
			{
				real_vector3d const *effect_velocity = effect_index != NONE ? effect_get_velocity(parent_system->get_effect_index()) : global_zero_vector3d;
				real_point3d particle_position;

				points_interpolate(&m_previous_position, &m_position, particle_t, &particle_position);
				matrix3x3_transform_vector(&m_orientation, (real_vector3d const *)&particle->m_position, (real_vector3d *)&particle->m_position);
				particle->m_position.x += particle_position.x;
				particle->m_position.y += particle_position.y;
				particle->m_position.z += particle_position.z;
				matrix3x3_transform_vector(&m_orientation, &particle->m_velocity, &particle->m_velocity);

				if (emitter_def->get_emission_shape() == c_particle_emitter_definition::_emission_shape_debris)
				{
					real_vector3d displacement;
					collision_result collision;
					real_point3d position = particle->m_position;

					set_real_vector3d(&displacement, 0.0f, 0.0f, -1.0f);
					position.z += 1.0f;

					collision_log_begin_user(THIS_FILE, 480, _collision_user_particles);
					if (collision_test_vector(
						FLAG(_collision_test_structure_bit) |
						FLAG(_collision_test_instanced_geometry_bit) |
						FLAG(_collision_test_front_facing_surfaces_bit),
						&position, &displacement, NONE, NONE, &collision))
					{
						real push_out_distance = 0.005f;

						point_from_line3d(&collision.point, &collision.plane.n, push_out_distance, &particle->m_position);
						particle->m_velocity = collision.plane.n;
						SET_BIT(particle->m_flags, c_particle::_particle_flag_at_rest_bit, true);
						SET_BIT(particle->m_flags, c_particle::_particle_flag_colliding_bit, true);
					}
					else
					{
						particle->kill();
					}
					collision_log_end_user(THIS_FILE, 498);
				}

				if (system_def->get_inherit_effect_velocity())
				{
					particle->m_velocity.i += effect_velocity->i;
					particle->m_velocity.j += effect_velocity->j;
					particle->m_velocity.k += effect_velocity->k;
				}
			}
			else
			{
				real scaled_delta_time = (1.0f - particle_t) * dt;

				particle->m_position.x += particle->m_velocity.i * scaled_delta_time;
				particle->m_position.y += particle->m_velocity.j * scaled_delta_time;
				particle->m_position.z += particle->m_velocity.k * scaled_delta_time;
			}

			particle->m_tint_color = tint_color;
			m_particle_count++;

			{
				c_particle_definition_interface const *particle_def = system_def->get_particle_definition_interface();
				c_particle_collision_event event_info;

				for (long attached_system_loop_index = 0; attached_system_loop_index < particle_def->get_attached_system_count(); attached_system_loop_index++)
				{
					long attached_system_index = c_particle_system::create(
						particle_def->get_attached_system_definition(attached_system_loop_index),
						parent_system->get_effect_index(),
						system_def->get_particle_definition_index(),
						attached_system_loop_index,
						NONE);

					/* The interface is shared: creating a system can have changed the definition it is for. */
					particle_def = system_def->get_particle_definition_interface();
					if (attached_system_index != NONE)
					{
						c_particle_system *attached_system = c_particle_system::get(attached_system_index);

						parent_system->add_attached_system(attached_system_index);
						attached_system->attach_to_particle(parent_system, particle_index);
						attached_system->restart(particle->m_inverse_lifespan > 0.0f ? 1.0f / particle->m_inverse_lifespan : 0.0f);
					}
				}

				if (particle_def->get_birth_effect() != NONE)
				{
					event_info.initialize(&particle->m_position, &particle->m_velocity, global_up3d, c_global_material_type::_base_type_default);
					particle->play_effect(parent_system->get_particle_definition_index(), particle_def->get_birth_effect_type(), particle_def->get_birth_effect(), &event_info);
				}
			}
		}
	}
}

void c_particle_emitter::add_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, real_point3d const &position, real_vector3d const &velocity, unsigned long tint_color)
{
	long particle_index = c_particle::allocate();
	if (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);
		c_particle_system_definition const *system_def = parent_system->get_particle_system_definition();
		c_particle_emitter_definition const *emitter_def = system_def->get_emitter(0);

		particle->m_next_particle = m_particle_list_head;
		m_particle_list_head = particle_index;
		particle->m_flags = FLAG(c_particle::_particle_flag_spawned_bit);
		particle->m_collision_countdown = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 573, 0, k_maximum_collision_countdown);
		particle->m_age = 0.0f;
		particle->m_random_seed[0] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 575, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
		particle->m_random_seed[1] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 576, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
		particle->m_random_seed[2] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 577, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
		particle->m_random_seed[3] = (unsigned short)real_to_long_chop(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 578, 0.0f, 1.0f) * UNSIGNED_SHORT_MAX);
		particle->m_emission_time = parent_system->get_age();
		particle->m_rotation = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 580, 0.0f, 1.0f);
		particle_states->set_particle(particle);
		particle_states->update_states(c_particle_state::k_particle_states);
		emitter_def->initialize_particle_simple(particle_states, particle, parent_system, position, velocity);
		particle->m_tint_color = tint_color;
		m_particle_count++;

		{
			c_particle_definition_interface const *particle_def = system_def->get_particle_definition_interface();

			for (long attached_system_loop_index = 0; attached_system_loop_index < particle_def->get_attached_system_count(); attached_system_loop_index++)
			{
				long attached_system_index = c_particle_system::create(
					particle_def->get_attached_system_definition(attached_system_loop_index),
					parent_system->get_effect_index(),
					system_def->get_particle_definition_index(),
					attached_system_loop_index,
					NONE);

				particle_def = system_def->get_particle_definition_interface();
				if (attached_system_index != NONE)
				{
					c_particle_system *attached_system = c_particle_system::get(attached_system_index);

					parent_system->add_attached_system(attached_system_index);
					attached_system->attach_to_particle(parent_system, particle_index);
					attached_system->restart(particle->m_inverse_lifespan > 0.0f ? 1.0f / particle->m_inverse_lifespan : 0.0f);
				}
			}
		}
	}
}

void c_particle_emitter::kill_particle(c_particle_system *parent_system, c_particle *particle)
{
	c_particle_definition_interface const *particle_def = parent_system->get_particle_definition_interface();

	match_assert(THIS_FILE, 621, TEST_BIT(particle->m_flags, c_particle::_particle_flag_spawned_bit));

	if (particle_def->get_death_effect() != NONE)
	{
		particle->play_effect(parent_system->get_particle_definition_index(), particle_def->get_death_effect_type(), particle_def->get_death_effect(), NULL);
	}
	particle->m_next_particle = NONE;
	m_particle_count--;
}

void c_particle_emitter::release_particles(void)
{
	long particle_index = m_particle_list_head;

	while (particle_index != NONE)
	{
		c_particle *particle = c_particle::get(particle_index);
		long next_particle_index = particle->m_next_particle;

		c_particle::deallocate(particle_index);
		particle_index = next_particle_index;
	}
	m_particle_count = 0;
	m_particle_list_head = NONE;
}

void c_particle_emitter::add_to_list(long *head, long *tail)
{
	long self = (this - (c_particle_emitter *)g_particle_emitter_data_array->data) | (m_identifier << 16);

	m_next_sibling_index = NONE;
	if (*head == NONE)
	{
		*head = self;
	}
	if (*tail != NONE)
	{
		c_particle_emitter *previous = get(*tail);

		previous->m_next_sibling_index = self;
	}
	*tail = self;
}

void c_particle_emitter::get_render_orientation(real_matrix3x3 const **orientation, real_point3d const **position, bool first_person, real_matrix3x3 *orientation_buffer, real_point3d *position_buffer) const
{
	if (first_person)
	{
		real_matrix3x3 camera_matrix;

		*orientation_buffer = m_orientation;
		*position_buffer = m_position;
		matrix3x3_from_forward_and_up(&camera_matrix, &global_window_parameters.camera.forward, &global_window_parameters.camera.up);
		matrix3x3_multiply(&camera_matrix, orientation_buffer, orientation_buffer);
		matrix3x3_transform_vector(&camera_matrix, (real_vector3d const *)position_buffer, (real_vector3d *)position_buffer);
		position_buffer->x += global_window_parameters.camera.position.x;
		position_buffer->y += global_window_parameters.camera.position.y;
		position_buffer->z += global_window_parameters.camera.position.z;
		*orientation = orientation_buffer;
		*position = position_buffer;
	}
	else
	{
		*orientation = get_orientation();
		*position = get_position();
	}
}
