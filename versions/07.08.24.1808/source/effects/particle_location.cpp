/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_emitter.h"
#include "effects/particle_location.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "..\\effects\\particle_location.cpp"

/* ---------- globals */

s_data_array *c_particle_location::g_particle_location_data_array;

/* ---------- public code */

void c_particle_location::initialize_for_game(void)
{
	match_vassert(THIS_FILE, 25, g_particle_location_data_array == NULL, "c_particle_location::initialize_for_game - already initialized");
	g_particle_location_data_array = data_new("particle_location", k_maximum_particle_locations, sizeof(c_particle_location), 0, THIS_FILE, 27, g_gamestate_allocation);
}

void c_particle_location::initialize_for_map(void)
{
	match_vassert(THIS_FILE, 33, g_particle_location_data_array != NULL, "c_particle_location::initialize_for_map - not initialized");
	data_make_valid(g_particle_location_data_array);
}

void c_particle_location::dispose_from_map(void)
{
	match_vassert(THIS_FILE, 41, g_particle_location_data_array != NULL, "c_particle_location::dispose_from_map - not initialized");
	data_make_invalid(g_particle_location_data_array);
}

void c_particle_location::dispose_from_game(void)
{
	match_vassert(THIS_FILE, 49, g_particle_location_data_array != NULL, "c_particle_location::dispose_from_game - not initialized");
	g_particle_location_data_array = NULL;
}

long c_particle_location::create(void)
{
	long datum_index = datum_new(g_particle_location_data_array);
	if (datum_index != NONE)
	{
		c_particle_location *location = get(datum_index);

		location->m_emitter_list_head = NONE;
		location->m_emitter_list_tail = NONE;
		location->m_next_sibling_index = NONE;
		location->m_position = *global_origin3d;
		location->m_bounding_sphere_center = *global_origin3d;
		location->m_bounding_sphere_radius = 0.5f;
		location->m_lod_amount = 1.0f;
		location->m_last_visible_frame_index = render_globals.frame_index;
		location->m_random_seed = (byte)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 73, 0, UNSIGNED_CHAR_MAX);
	}
	return datum_index;
}

void c_particle_location::destroy(long location_index)
{
	c_particle_location *location = get(location_index);
	long emitter_index = location->m_emitter_list_head;

	while (emitter_index != NONE)
	{
		c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);
		long next_emitter_index = emitter->get_next_emitter();

		c_particle_emitter::destroy(emitter_index);
		emitter_index = next_emitter_index;
	}
	datum_delete(g_particle_location_data_array, location_index);
}

void c_particle_location::update(c_particle_system *parent_system, c_particle_system_definition const *system_def, real dt)
{
	real_rectangle3d bounding_box;
	real_vector3d radius_vector;
	real maximum_particle_size = 0.0f;

	match_assert_valid_real_point3d(THIS_FILE, 110, &m_position);
	bounding_box.x0 = bounding_box.x1 = m_position.x;
	bounding_box.y0 = bounding_box.y1 = m_position.y;
	bounding_box.z0 = bounding_box.z1 = m_position.z;

	{
		long emitter_index = m_emitter_list_head;

		for (long emitter_loop_index = 0; emitter_index != NONE; emitter_loop_index++)
		{
			c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

			if (emitter_loop_index < system_def->get_emitter_count())
			{
				c_particle_emitter_definition const *emitter_def = system_def->get_emitter(emitter_loop_index);
				real particle_size = emitter_def->get_max_particle_size();

				maximum_particle_size = MAX(particle_size, maximum_particle_size);
			}
			emitter->update(parent_system, this, system_def, system_def->get_emitter(emitter_loop_index), dt, &bounding_box);
			emitter_index = emitter->get_next_emitter();
		}
	}

	if (!get_was_visible_last_frame() && !system_def->get_cinematics())
	{
		long emitter_index = m_emitter_list_head;

		for (long emitter_loop_index = 0; emitter_index != NONE; emitter_loop_index++)
		{
			c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

			emitter->release_particles();
			emitter_index = emitter->get_next_emitter();
		}
	}

	m_bounding_sphere_center.x = (bounding_box.x0 + bounding_box.x1) * 0.5f;
	m_bounding_sphere_center.y = (bounding_box.y0 + bounding_box.y1) * 0.5f;
	m_bounding_sphere_center.z = (bounding_box.z0 + bounding_box.z1) * 0.5f;
	radius_vector.i = bounding_box.x1 - m_bounding_sphere_center.x;
	radius_vector.j = bounding_box.y1 - m_bounding_sphere_center.y;
	radius_vector.k = bounding_box.z1 - m_bounding_sphere_center.z;
	m_bounding_sphere_radius = magnitude3d(&radius_vector) + maximum_particle_size * system_def->get_particle_definition_interface()->get_max_particle_radius();

	if (render_debug_locations)
	{
		render_debug_sphere(true, &m_bounding_sphere_center, m_bounding_sphere_radius, global_real_argb_blue);
	}
}

void c_particle_location::pulse(real dt, c_particle_system *parent_system, c_particle_state_list *particle_states, real_matrix4x3 const *parent_orientation, bool first_person)
{
	long emitter_index = m_emitter_list_head;
	c_particle_system_definition const *system_definition = parent_system->get_particle_system_definition();

	match_assert(THIS_FILE, 170, system_definition);

	long emitter_count = system_definition->get_emitter_count();

	match_assert_valid_real_point3d(THIS_FILE, 175, &parent_orientation->position);
	m_position = parent_orientation->position;
	m_first_person = first_person;

	if (!first_person)
	{
		m_lod_amount = 0.0f;
		for (long user_index = 0; user_index < players_user_active_count(); user_index++)
		{
			s_observer_result const *observer = observer_get_camera(user_index);
			real distance = distance3d(&observer->position, &m_position) * observer->field_of_view_scale;
			real lod_amount = system_definition->calc_lod_amount(distance);

			m_lod_amount = MAX(m_lod_amount, MAX(lod_amount, parent_system->get_in_sky() ? 1.0f : 0.0f));
		}
	}
	else
	{
		m_lod_amount = 1.0f;
	}
	particle_states->set_state_value(c_particle_state::_location_lod, m_lod_amount);

	for (long emitter_loop_index = 0; emitter_loop_index < emitter_count; emitter_loop_index++)
	{
		if (emitter_index == NONE)
		{
			emitter_index = c_particle_emitter::create();
			if (emitter_index != NONE)
			{
				c_particle_emitter *new_emitter = c_particle_emitter::get(emitter_index);

				new_emitter->add_to_list(&m_emitter_list_head, &m_emitter_list_tail);
			}
			else
			{
				static real last_warning_time = -5.0f;
				real time = game_ticks_to_seconds((real)game_time_get());

				if (time - last_warning_time > 5.0f)
				{
					last_warning_time = time;
					error(_error_silent, "WARNING: failed to allocate particle emitter");
				}
				break;
			}
		}

		c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

		emitter->pulse(dt, parent_system, system_definition->get_emitter(emitter_loop_index), particle_states, parent_orientation, parent_system->get_tint_color());
		emitter_index = emitter->get_next_emitter();
	}
}

void c_particle_location::pulse_location(c_particle_system *parent_system, real_matrix4x3 const *parent_orientation, bool first_person)
{
	long emitter_index = m_emitter_list_head;
	c_particle_system_definition const *system_definition = parent_system->get_particle_system_definition();

	match_assert(THIS_FILE, 243, system_definition);

	long emitter_def_index = 0;

	m_first_person = first_person;
	while (emitter_index != NONE && emitter_def_index < system_definition->get_emitter_count())
	{
		c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

		emitter->pulse_location(system_definition->get_emitter(emitter_def_index), parent_orientation);
		emitter_index = emitter->get_next_emitter();
		emitter_def_index++;
	}
}

void c_particle_location::add_particle(c_particle_state_list *particle_states, c_particle_system *parent_system, real_point3d const &position, real_vector3d const &velocity)
{
	if (m_emitter_list_head == NONE)
	{
		long emitter_index = c_particle_emitter::create();
		if (emitter_index != NONE)
		{
			c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

			emitter->add_to_list(&m_emitter_list_head, &m_emitter_list_tail);
		}
		else
		{
			static real last_warning_time = -5.0f;
			real time = game_ticks_to_seconds((real)game_time_get());

			if (time - last_warning_time > 5.0f)
			{
				last_warning_time = time;
				error(_error_silent, "WARNING: failed to allocate particle emitter");
			}
			return;
		}
	}

	if (m_emitter_list_head != NONE)
	{
		c_particle_emitter *emitter = c_particle_emitter::get(m_emitter_list_head);

		emitter->add_particle(particle_states, parent_system, position, velocity, parent_system->get_tint_color());
	}
}

void c_particle_location::initialize(c_particle_system *parent_system, real_point3d const &position)
{
	match_assert_valid_real_point3d(THIS_FILE, 302, &position);
	m_position = position;
}

long c_particle_location::get_active_particle_count(void) const
{
	long emitter_index = m_emitter_list_head;
	long particle_count = 0;

	while (emitter_index != NONE)
	{
		c_particle_emitter *emitter = c_particle_emitter::get(emitter_index);

		particle_count += emitter->get_particle_count();
		emitter_index = emitter->get_next_emitter();
	}
	return particle_count;
}

void c_particle_location::add_to_list(long *head, long *tail)
{
	long self = (this - (c_particle_location *)g_particle_location_data_array->data) | (m_identifier << 16);

	m_next_sibling_index = NONE;
	if (*head == NONE)
	{
		*head = self;
	}
	if (*tail != NONE)
	{
		c_particle_location *previous = get(*tail);

		previous->m_next_sibling_index = self;
	}
	*tail = self;
}

void c_particle_location::mark_as_visible(void)
{
	m_last_visible_frame_index = render_globals.frame_index;
}

bool c_particle_location::get_was_visible_last_frame(void) const
{
	return m_last_visible_frame_index + 1 >= render_globals.frame_index;
}
