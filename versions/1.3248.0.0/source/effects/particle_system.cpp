#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_emitter.h"
#include "effects/particle_location.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_model_definitions.h"
#include "physics/breakable_surfaces.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_sky.h"
#include "render/render_submit.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_system.cpp"

enum
{
	k_seconds_between_allocation_errors = 60
};

/* ---------- macros */

#define PARTICLE_SYSTEM_GET_INDEX(system) \
	(((system) - (c_particle_system *)(g_particle_system_data_array->data_ofs ? (byte *)g_particle_system_data_array + g_particle_system_data_array->data_ofs : NULL)) | ((system)->m_identifier << 16))

/* ---------- types */

struct s_particle_system_transparent_data
{
	c_particle_system const *system;
	c_particle_location *location;
};

/* ---------- globals */

s_data_array *c_particle_system::g_particle_system_data_array = NULL;
bool render_particles_use_visibility = false;
bool render_particles_render_bounding_sphere = false;
bool render_debug_emitters = false;
bool render_debug_locations = false;
bool render_debug_particles = false;

/* ---------- code */

void c_particle_system::initialize_for_new_structure_bsp()
{
	c_data_iterator<c_particle_system> iterator;

	iterator.begin(g_particle_system_data_array);
	while (iterator.next())
	{
		c_particle_system *system = iterator.get_datum();

		if (system->m_location.structure_bsp_index != global_structure_bsp_index_get())
		{
			location new_location;

			if (system->m_first_location_index != NONE)
			{
				c_particle_location *location = c_particle_location::get(system->m_first_location_index);

				scenario_location_from_point(&new_location, location->get_position());
			}
			else
			{
				scenario_location_clear(&new_location);
			}
			system->set_location(&new_location);
		}
	}
}

long c_particle_system::create(c_particle_system_definition const *definition, long effect_index, long tag_definition_index, unsigned long definition_index, long event_index)
{
	static profile_section profile_section_create = { "c_particle_system_create", NONE, true };
	c_profile_attribute_scoped profile_render_particles_scope(_profile_system_render, _profile_render_subsystem_particles);
	c_profile_section_scoped profile_scope_c_particle_system_create(&profile_section_create);
	long system_index = NONE;

#ifdef DEBUG
	switch (tag_get_group_tag(tag_definition_index))
	{
	case EFFECT_DEFINITION_TAG:
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
	case BREAKABLE_SURFACE_DEFINITION_TAG:
		break;
	default:
		match_unreachable(THIS_FILE, 263);
	}
#endif

	if (definition->get_allowed_to_create()
		&& definition->get_valid()
		&& (effect_index == NONE || effect_particle_system_cache_free_space(effect_index)))
	{
		system_index = datum_new(g_particle_system_data_array);
		if (system_index != NONE)
		{
			c_particle_system *system = get(system_index);

			system->m_flags = FLAG(_system_enabled_bit);
			SET_FLAG(system->m_flags, _system_update_particles_bit, true);
			SET_FLAG(system->m_flags, _system_glow_bit, definition->get_glow());
			SET_FLAG(system->m_flags, _system_cinematics_bit, definition->get_cinematics());
			SET_FLAG(system->m_flags, _system_looping_particle_bit, definition->get_looping_particle());
			for (long i = 0; i < k_random_seed_count_per_particle_system; i++)
			{
				system->m_random_seeds[i] = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 283, 0.0f, 1.0f);
			}
			system->m_effect_index = effect_index;
			system->m_tag_definition_index = tag_definition_index;
			system->m_next_sibling_index = NONE;
			system->m_previous_sibling_index = NONE;
			system->m_first_location_index = NONE;
			system->m_last_location_index = NONE;
			system->m_definition_index = (unsigned short)definition_index;
			system->m_event_index = event_index;
			system->m_first_attached_system_index = NONE;
			system->m_last_attached_system_index = NONE;
			system->m_parent_particle_system = NULL;
			system->m_parent_particle_index = NONE;
			system->m_tint_color = 0xFF808080;
		}
		else
		{
			static long last_error_time = -1000;

			if (game_time_get() - last_error_time > game_seconds_integer_to_ticks(k_seconds_between_allocation_errors))
			{
				error(_error_silent, "failed to allocate system");
				last_error_time = game_time_get();
			}
		}
	}

	if (system_index != NONE && effect_index != NONE && tag_get_group_tag(tag_definition_index) == EFFECT_DEFINITION_TAG)
	{
		effect_particle_system_cache_add(effect_index, definition, system_index);
	}

	return system_index;
}

void c_particle_system::destroy(long particle_system_index)
{
	static profile_section profile_section_destroy = { "c_particle_system_destroy", NONE, true };
	c_profile_attribute_scoped profile_render_particles_scope(_profile_system_render, _profile_render_subsystem_particles);
	c_profile_section_scoped profile_scope_c_particle_system_destroy(&profile_section_destroy);
	c_particle_system *system = get(particle_system_index);

	match_vassert(THIS_FILE, 333, system->m_next_sibling_index == NONE && system->m_previous_sibling_index == NONE,
		"c_particle_system::destroy() - should call remove from list first");

	system->release_particles();
	for (long attached_index = system->m_first_attached_system_index; attached_index != NONE; )
	{
		c_particle_system *attached_system = get(attached_index);
		long next_attached_system_index = attached_system->get_next_sibling();

		attached_system->remove_from_list(&system->m_first_attached_system_index, &system->m_last_attached_system_index);
		destroy(attached_index);
		attached_index = next_attached_system_index;
	}

	if (system->m_effect_index != NONE && tag_get_group_tag(system->m_tag_definition_index) == EFFECT_DEFINITION_TAG)
	{
		effect_particle_system_cache_remove(system->m_effect_index, particle_system_index);
	}
	datum_delete(g_particle_system_data_array, particle_system_index);
}

bool c_particle_system::particle_iterator_new(s_particle_system_iterator *iterator)
{
	bool result = false;

	iterator->particle_index = NONE;
	iterator->particle = NULL;
	iterator->location_index = m_first_location_index;
	if (iterator->location_index != NONE)
	{
		c_particle_location *location = c_particle_location::get(iterator->location_index);

		iterator->emitter_index = location->get_first_emitter();
		if (iterator->emitter_index != NONE)
		{
			c_particle_emitter *emitter = c_particle_emitter::get(iterator->emitter_index);

			iterator->particle_index = emitter->get_particle_list();
			result = iterator->particle_index != NONE;
		}
	}

	return result;
}

bool c_particle_system::particle_iterator_next_particle(s_particle_system_iterator *iterator)
{
	bool result = false;

	if (iterator->particle_index != NONE)
	{
		c_particle *particle = c_particle::get(iterator->particle_index);

		iterator->particle = particle;
		iterator->particle_index = particle->m_next_particle;

		match_assert(THIS_FILE, 643, iterator->location_index!=NONE);
		match_assert(THIS_FILE, 644, iterator->emitter_index!=NONE);

		if (iterator->particle_index == NONE)
		{
			c_particle_location *location = c_particle_location::get(iterator->location_index);
			c_particle_emitter *emitter = c_particle_emitter::get(iterator->emitter_index);

			iterator->emitter_index = emitter->get_next_emitter();
			if (iterator->emitter_index == NONE)
			{
				iterator->location_index = location->get_next_location();
				if (iterator->location_index != NONE)
				{
					c_particle_location *next_location = c_particle_location::get(iterator->location_index);

					iterator->emitter_index = next_location->get_first_emitter();
					if (iterator->emitter_index != NONE)
					{
						c_particle_emitter *next_emitter = c_particle_emitter::get(iterator->emitter_index);

						iterator->particle_index = next_emitter->get_particle_list();
					}
				}
			}
			else
			{
				c_particle_emitter *next_emitter = c_particle_emitter::get(iterator->emitter_index);

				iterator->particle_index = next_emitter->get_particle_list();
			}
		}
		result = true;
	}

	return result;
}

void c_particle_system::add_to_list(long *head, long *tail)
{
	long system_index = PARTICLE_SYSTEM_GET_INDEX(this);

	m_next_sibling_index = NONE;
	if (*head == NONE)
	{
		*head = system_index;
	}
	if (*tail != NONE)
	{
		c_particle_system *previous_system = get(*tail);

		previous_system->m_next_sibling_index = system_index;
		m_previous_sibling_index = PARTICLE_SYSTEM_GET_INDEX(previous_system);
		*tail = system_index;
	}
	else
	{
		*tail = system_index;
		m_previous_sibling_index = NONE;
	}
}

void c_particle_system::remove_from_list(long *head, long *tail)
{
	long system_index = PARTICLE_SYSTEM_GET_INDEX(this);

	if (m_next_sibling_index != NONE)
	{
		c_particle_system *next_system = get(m_next_sibling_index);

		next_system->m_previous_sibling_index = m_previous_sibling_index;
	}
	if (m_previous_sibling_index != NONE)
	{
		c_particle_system *previous_system = get(m_previous_sibling_index);

		previous_system->m_next_sibling_index = m_next_sibling_index;
	}
	if (*head == system_index)
	{
		*head = m_next_sibling_index;
	}
	if (*tail == system_index)
	{
		*tail = m_previous_sibling_index;
	}
	m_next_sibling_index = NONE;
	m_previous_sibling_index = NONE;
}

void c_particle_system::set_location(location const *location_ptr)
{
	match_assert(THIS_FILE, 957, location_ptr!=NULL);

	m_location = *location_ptr;
	for (long attached_index = m_first_attached_system_index; attached_index != NONE; )
	{
		c_particle_system *attached_system = get(attached_index);

		attached_system->set_location(location_ptr);
		attached_index = attached_system->get_next_sibling();
	}
}

void c_particle_system::add_attached_system(long particle_system_index)
{
	c_particle_system *system = get(particle_system_index);

	system->add_to_list(&m_first_attached_system_index, &m_last_attached_system_index);
}

c_particle_system_definition const *c_particle_system::get_particle_system_definition() const
{
	switch (tag_get_group_tag(m_tag_definition_index))
	{
	case EFFECT_DEFINITION_TAG:
		{
			effect_definition const *effect_def = (effect_definition const *)tag_get(EFFECT_DEFINITION_TAG, m_tag_definition_index);
			effect_event_definition const *effect_event = TAG_BLOCK_GET_ELEMENT(&effect_def->events, m_event_index, effect_event_definition const);

			return TAG_BLOCK_GET_ELEMENT(&effect_event->particle_systems, m_definition_index, c_particle_system_definition const);
		}
		break;
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
		match_assert(THIS_FILE, 1024, m_parent_particle_system);

		return m_parent_particle_system->get_particle_definition_interface()->get_attached_system_definition(m_definition_index);
		break;
	case BREAKABLE_SURFACE_DEFINITION_TAG:
		{
			s_breakable_surface_definition const *breakable_surface = (s_breakable_surface_definition const *)tag_get(BREAKABLE_SURFACE_DEFINITION_TAG, m_tag_definition_index);

			return TAG_BLOCK_GET_ELEMENT(&breakable_surface->particle_effects, m_definition_index, c_particle_system_definition const);
		}
		break;
	default:
		return NULL;
	}
}

c_particle_definition_interface const *c_particle_system::get_particle_definition_interface() const
{
	c_particle_system_definition const *system_def = get_particle_system_definition();

	match_assert(THIS_FILE, 1043, system_def);

	return system_def->get_particle_definition_interface();
}

long c_particle_system::get_particle_definition_index() const
{
	c_particle_system_definition const *system_def = get_particle_system_definition();

	match_assert(THIS_FILE, 1051, system_def);

	return system_def->get_particle_definition_index();
}

real c_particle_system::get_exported_function(unsigned long index) const
{
	if (m_effect_index != NONE)
	{
		switch (index)
		{
		case 0:
			return effect_get_scale_a(m_effect_index);
			break;
		case 1:
			return effect_get_scale_b(m_effect_index);
			break;
		default:
			return 0.0f;
		}
	}
	else
	{
		return 0.0f;
	}
}

void c_particle_system::pulse_start(real start_time, real delta_time, unsigned long lightmap_color, unsigned long diffuse_color, s_particle_system_pulse *pulse)
{
	pulse->start_time = start_time;
	pulse->delta_time = delta_time;
	pulse->location_index = m_first_location_index;

	c_particle_definition_interface const *definition = get_particle_definition_interface();

	match_assert(THIS_FILE, 1166, definition);

	update_tint_color(definition->get_particle_lightmap_lit(), definition->get_particle_tint_from_diffuse_texture(), lightmap_color, diffuse_color);
}

void c_particle_system::pulse(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person)
{
	c_particle_state_list particle_states;

	enable();
	SET_FLAG(m_flags, _system_pulsed_bit, true);
	if (pulse->location_index == NONE)
	{
		pulse->location_index = c_particle_location::create();
		if (pulse->location_index != NONE)
		{
			c_particle_location *new_location = c_particle_location::get(pulse->location_index);

			new_location->add_to_list(&m_first_location_index, &m_last_location_index);
			new_location->initialize(this, matrix->position);
		}
		else
		{
			static real last_error_time = -5.0f;
			real time = game_ticks_to_seconds((real)game_time_get());

			if (time - last_error_time > 5.0f)
			{
				last_error_time = time;
				error(_error_silent, "WARNING: failed to allocate particle location");
			}
			return;
		}
	}

	m_age = (pulse->start_time + pulse->delta_time) * m_inverse_duration;

	c_particle_location *location = c_particle_location::get(pulse->location_index);

	particle_states.set_particle_system(this);
	particle_states.set_particle_location(location);
	particle_states.update_states(c_particle_state::k_all_states);
	location->pulse(pulse->delta_time, this, &particle_states, matrix, first_person);
	pulse->location_index = location->get_next_location();
}

void c_particle_system::pulse_location(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person)
{
	if (pulse->location_index != NONE)
	{
		c_particle_location *location = c_particle_location::get(pulse->location_index);

		location->pulse_location(this, matrix, first_person);
		pulse->location_index = location->get_next_location();
	}
}

long c_particle_system::get_active_particle_count() const
{
	long particle_count = 0;

	for (long location_index = m_first_location_index; location_index != NONE; )
	{
		c_particle_location const *location = c_particle_location::get(location_index);

		particle_count += location->get_active_particle_count();
		location_index = location->get_next_location();
	}

	return particle_count;
}

void c_particle_system::release_particles()
{
	for (long location_index = m_first_location_index; location_index != NONE; )
	{
		c_particle_location *location = c_particle_location::get(location_index);
		long next_location_index = location->get_next_location();

		c_particle_location::destroy(location_index);
		location_index = next_location_index;
	}
	m_first_location_index = NONE;
	m_last_location_index = NONE;
}

real c_particle_system::get_scale() const
{
	real scale = 1.0f;

	if (get_in_sky())
	{
		scale = render_sky_get_scale();
	}

	return scale;
}

void c_particle_system::update_tint_color(bool lightmap_lit, bool tint_from_diffuse_texture, unsigned long lightmap_color, unsigned long diffuse_color)
{
	if (lightmap_lit || tint_from_diffuse_texture)
	{
		if (lightmap_lit && tint_from_diffuse_texture)
		{
			real_rgb_color real_lightmap_color;
			real_rgb_color real_diffuse_color;

			pixel32_to_real_rgb_color(lightmap_color, &real_lightmap_color);
			pixel32_to_real_rgb_color(diffuse_color, &real_diffuse_color);
			real_lightmap_color.red *= real_diffuse_color.red;
			real_lightmap_color.green *= real_diffuse_color.green;
			real_lightmap_color.blue *= real_diffuse_color.blue;
			m_tint_color = real_rgb_color_to_pixel32(&real_lightmap_color);
		}
		else if (lightmap_lit)
		{
			m_tint_color = lightmap_color;
		}
		else
		{
			real_rgb_color real_diffuse_color;

			pixel32_to_real_rgb_color(diffuse_color, &real_diffuse_color);
			real_diffuse_color.red *= 0.5f;
			real_diffuse_color.green *= 0.5f;
			real_diffuse_color.blue *= 0.5f;
			m_tint_color = real_rgb_color_to_pixel32(&real_diffuse_color);
		}
	}
}
