/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/emitter_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definitions.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\particle_system.cpp"

/* ---------- macros */

#define PARTICLE_SYSTEM_GET_INDEX(system) \
	(((system) - (c_particle_system *)g_particle_system_data_array->data) | ((system)->m_identifier << 16))

/* ---------- prototypes */

static void particle_system_render_transparent(unsigned char *render_func_data);
static void particle_system_render_opaque(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long user_data);

/* ---------- globals */

s_data_array *c_particle_system::g_particle_system_data_array = NULL;

bool render_debug_emitters = false;
bool render_debug_particles = false;

/* ---------- code */

void c_particle_system::auto_start()
{
}

void c_particle_system::initialize_for_game()
{
	match_vassert(THIS_FILE, 69, g_particle_system_data_array == NULL, "c_particle_system::initialize_for_game - already initialized");
	g_particle_system_data_array = game_state_data_new("particle_system", k_max_allowed, sizeof(c_particle_system));
	c_particle::initialize_for_game();
}

void c_particle_system::initialize_for_map()
{
	match_vassert(THIS_FILE, 78, g_particle_system_data_array != NULL, "c_particle_system::initialize_for_map - not initialized");
	data_make_valid(g_particle_system_data_array);
	c_particle::initialize_for_map();
}

void c_particle_system::dispose_from_map()
{
	match_vassert(THIS_FILE, 87, g_particle_system_data_array != NULL, "c_particle_system::dispose_from_map - not initialized");
	c_particle::dispose_from_map();
	data_make_invalid(g_particle_system_data_array);
}

void c_particle_system::dispose_from_game()
{
	match_vassert(THIS_FILE, 97, g_particle_system_data_array != NULL, "c_particle_system::dispose_from_game - not initialized");
	c_particle::dispose_from_game();
	g_particle_system_data_array = NULL;
}

long c_particle_system::create(c_particle_system_definition const *definition, long effect_index, unsigned long definition_index, long event_index)
{
	long system_index;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_particles);

	system_index = NONE;
	if (definition->get_allowed_to_create() && definition->get_valid())
	{
		system_index = datum_new(g_particle_system_data_array);
		if (system_index != NONE)
		{
			c_particle_system *system = get(system_index);
			c_emitter_definition const *emitter_def;

			system->m_particle_count = 0;
			system->m_insertion_index = 0;
			system->m_deletion_index = 0;
			system->m_flags = FLAG(_system_enabled_bit);
			system->initialize(definition);

			emitter_def = c_emitter_definition::get(definition->get_emitter_def());
			system->m_duration = emitter_def->calc_lifespan(system);
			system->m_inverse_duration = 1.0f / MAX(system->m_duration, 1.0f);
			system->m_lod = 1.0f;
			if (!realcmp(system->m_duration, 0.0f))
			{
				system->m_particles_to_emit = 0.0f;
			}
			else
			{
				system->m_particles_to_emit = (real)emitter_def->get_max_particle_count();
			}
			for (long i = 0; i < k_random_seed_count_per_particle_system; i++)
			{
				system->m_random_seeds[i] = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 150, 0.0f, 1.0f);
			}
			system->m_effect_index = effect_index;
			system->m_next_sibling_index = NONE;
			system->m_previous_sibling_index = NONE;
			system->m_location_index = NONE;

			system->m_particles_ptr = c_particle::allocate(emitter_def->get_max_particle_count());
#ifdef TAG_BUILD
			system->m_allocated_particle_count = emitter_def->get_max_particle_count();
			system->m_definition_index = definition_index;
			system->m_event_index = event_index;
#endif
			if (system->m_particles_ptr == NULL)
			{
				datum_delete(g_particle_system_data_array, system_index);
				system_index = NONE;
			}
		}
	}

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_particles);

	return system_index;
}

void c_particle_system::destroy(long particle_system_index)
{
	c_particle_system *system;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_particles);

	system = get(particle_system_index);
	match_vassert(THIS_FILE, 189, system->m_next_sibling_index == NONE && system->m_previous_sibling_index == NONE,
		"c_particle_system::destroy() - should call remove from list first");

	if (system->m_particles_ptr != NULL)
	{
		c_particle::deallocate(system->m_particles_ptr);
		system->m_particles_ptr = NULL;
	}
	datum_delete(g_particle_system_data_array, particle_system_index);

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_particles);
}

void c_particle_system::initialize(c_particle_system_definition const *definition)
{
	m_emitter_definition_index = definition->get_emitter_def();
	m_particle_definition_index = definition->get_particle_def();
	SET_FLAG(m_flags, _system_looping_bit, definition->get_looping());
	SET_FLAG(m_flags, _system_update_particles_bit, true);
	SET_FLAG(m_flags, _system_glow_bit, definition->get_glow());
	m_coordinate_system = definition->get_coordinate_system();
	m_age = -definition->get_start_offset();
	m_emitter_offset = definition->get_emitter_offset();
#ifdef TAG_BUILD
	m_definition = *definition;
#endif
}

void c_particle_system::submit_systems(long scene_type)
{
	if (render_particle_systems_enabled)
	{
		long system_index;

		for (system_index = data_next_index(g_particle_system_data_array, NONE);
			system_index != NONE;
			system_index = data_next_index(g_particle_system_data_array, system_index))
		{
			c_particle_system *system = get(system_index);

			if (BIT_VECTOR_TEST_FLAG(render_visibility.cluster_bitvector, system->m_location.cluster_index))
			{
				c_particle_definition const *particle_def = system->get_particle_definition();
				tag_block const *layers = particle_def->get_runtime_postprocess_layers(0);
				s_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(layers, _render_layer_transparent, s_shader_postprocess_layer const);

				if (layer->passes.count > 0)
				{
					if (scene_type == 0)
					{
						c_particle_system const *data = system;

						rasterizer_submit_transparent_geometry(particle_system_render_transparent, &data, sizeof(data), &system->m_world_orientation.position, NULL);
					}
				}
				else
				{
					render_submit_dynamic_geometry(scene_type, system->m_particle_definition_index, 0, particle_system_render_opaque, system_index);
				}
			}
		}
	}
}

static void particle_system_render_transparent(unsigned char *render_func_data)
{
	c_particle_system const **data;

	rasterizer_shader_submit_initialize();
	data = (c_particle_system const **)render_func_data;
	(*data)->render(_render_layer_transparent, 0);
}

static void particle_system_render_opaque(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long user_data)
{
	c_particle_system const *system = c_particle_system::get(user_data);

	system->render(layer_index, pass_index);
}

bool c_particle_system::update(real_matrix4x3 const *world_orientation, real delta_time)
{
	static profile_section profile_section_update = { "c_particle_system_update", NONE, true };
	c_emitter_definition const *emitter_def;
	c_particle_definition const *particle_def;

	profile_enter(profile_section_update);
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_particles);

	if (get_looping())
	{
		if (render_visibility_location_visible_in_frame(&m_location))
		{
			if (m_particles_ptr == NULL)
			{
				allocate_particles();
			}
		}
		else if (m_particles_ptr != NULL)
		{
			release_particles();
		}
	}

	emitter_def = c_emitter_definition::get(m_emitter_definition_index);
	particle_def = c_particle_definition::get(m_particle_definition_index);

	if (world_orientation != NULL)
	{
		real_vector3d offset;

		m_world_orientation = *world_orientation;
		offset.i = m_emitter_offset.k;
		offset.j = m_emitter_offset.j;
		offset.k = m_emitter_offset.i;
		matrix4x3_transform_vector(world_orientation, &offset, &offset);
		m_world_orientation.position.x += offset.i;
		m_world_orientation.position.y += offset.j;
		m_world_orientation.position.z += offset.k;
	}

#ifdef TAG_BUILD
	if (m_allocated_particle_count != emitter_def->get_max_particle_count())
	{
		unsigned long particle_index = m_deletion_index;
		unsigned long remaining_count = m_particle_count;

		while (remaining_count > 0)
		{
			particle_index++;
			if (particle_index >= emitter_def->get_max_particle_count())
			{
				particle_index = 0;
			}
			remaining_count--;
		}

		if (m_allocated_particle_count < emitter_def->get_max_particle_count())
		{
			if (m_particles_ptr != NULL)
			{
				c_particle::deallocate(m_particles_ptr);
			}
			m_allocated_particle_count = emitter_def->get_max_particle_count();
			m_particles_ptr = c_particle::allocate(emitter_def->get_max_particle_count());
			if (m_particles_ptr == NULL)
			{
				m_allocated_particle_count = 0;
			}
		}
		m_particle_count = 0;
		m_insertion_index = 0;
		m_deletion_index = 0;
	}

	if (render_debug_emitters)
	{
		OLD_render_debug_matrix(false, &m_world_orientation, 0.5f);
	}
#endif

	m_age += delta_time * m_inverse_duration;
	if (m_age >= 1.0f)
	{
		if (TEST_FLAG(m_flags, _system_looping_bit))
		{
			m_duration = emitter_def->calc_lifespan(this);
			m_inverse_duration = 1.0f / MAX(m_duration, 1.0f);
			m_age -= 1.0f;
		}
		else if (!realcmp(m_duration, 0.0f))
		{
			disable();
		}
	}

	emitter_def->update_variables(this, NULL);

	match_vassert(THIS_FILE, 391, m_deletion_index < emitter_def->get_max_particle_count(), "c_particle_system::update - m_deletion_index invalid");

	if (m_particles_ptr != NULL && get_update_particles())
	{
		unsigned long particle_index = m_deletion_index;
		unsigned long remaining_count = m_particle_count;

		while (remaining_count > 0)
		{
			c_particle *particle = &m_particles_ptr[particle_index];

			if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit))
			{
				particle->m_age += delta_time * m_particles_ptr[particle_index].m_inverse_lifespan;
				particle->m_position.x += delta_time * m_particles_ptr[particle_index].m_velocity.i;
				particle->m_position.y += delta_time * m_particles_ptr[particle_index].m_velocity.j;
				particle->m_position.z += delta_time * m_particles_ptr[particle_index].m_velocity.k;
				particle->update_attached_systems(m_effect_index, &m_world_orientation);
				remaining_count--;
			}

			if (render_debug_particles && m_particles_ptr[particle_index].m_age < 1.0f)
			{
				real_point3d origin = m_particles_ptr[particle_index].m_position;
				real_vector3d direction = m_particles_ptr[particle_index].m_velocity;

				if (m_coordinate_system != c_particle_system_definition::_coordinate_system_world)
				{
					matrix4x3_transform_point(&m_world_orientation, &origin, &origin);
					matrix4x3_transform_vector(&m_world_orientation, &direction, &direction);
				}
				render_debug_vector(&origin, &direction, 5.0f, global_real_argb_red);
			}

			particle_index++;
			if (particle_index >= emitter_def->get_max_particle_count())
			{
				particle_index = 0;
			}
		}

		while (m_particle_count > 0 && m_particles_ptr[m_deletion_index].m_age >= 1.0f)
		{
			particle_def->fire_event(this, &m_particles_ptr[m_deletion_index], _particle_event_death, NULL);
			kill_particle(&m_particles_ptr[m_deletion_index]);
			m_deletion_index++;
			if (m_deletion_index >= emitter_def->get_max_particle_count())
			{
				m_deletion_index = 0;
			}
		}

		emitter_def->update_particles(this, m_particles_ptr, m_deletion_index, m_particle_count, emitter_def->get_max_particle_count());

		if (m_age >= 0.0f && m_particle_count < emitter_def->get_max_particle_count() && get_enabled())
		{
			m_particles_to_emit += emitter_def->calc_emission_rate(this) * delta_time;
			while (m_particles_to_emit > 1.0f && m_particle_count < emitter_def->get_max_particle_count())
			{
				m_particles_to_emit -= 1.0f;
				spawn_particle();
			}
		}

		if (TEST_FLAG(m_flags, _system_glow_bit)
			&& m_particle_count > 0
			&& (m_particles_ptr[m_deletion_index].m_age + m_particles_ptr[m_deletion_index].m_inverse_lifespan >= 1.0f
				|| m_particle_count >= emitter_def->get_max_particle_count()))
		{
			SET_FLAG(m_flags, _system_update_particles_bit, false);
		}
	}

	c_particle::g_particle_information.m_system_count++;
	c_particle::g_particle_information.m_active_particle_count += m_particle_count;
	c_particle::g_particle_information.m_allocated_particle_count += emitter_def->get_max_particle_count();

	if (realcmp(m_duration, 0.0f))
	{
		disable();
	}

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_particles);
	profile_exit(profile_section_update);

	return get_active();
}

void c_particle_system::render(long layer_index, long pass_index) const
{
	static profile_section profile_section_render = { "c_particle_system_render", NONE, true };
	c_emitter_definition const *emitter_def;
	c_particle_definition const *particle_def;
	long first_particle_index;
	long particle_count;

	profile_enter(profile_section_render);
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_particles);

	emitter_def = c_emitter_definition::get(m_emitter_definition_index);
	particle_def = c_particle_definition::get(m_particle_definition_index);
	first_particle_index = m_deletion_index;
	particle_count = m_particle_count;
	particle_def->render_particles(this, m_particles_ptr, m_particle_definition_index, layer_index, pass_index, (unsigned short)first_particle_index, (unsigned short)particle_count, (unsigned short)emitter_def->get_max_particle_count());

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_particles);
	profile_exit(profile_section_render);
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

void c_particle_system::spawn_particle()
{
	c_emitter_definition const *emitter_def = c_emitter_definition::get(m_emitter_definition_index);
	c_particle_definition const *particle_def = c_particle_definition::get(m_particle_definition_index);
	c_particle *particle;
	real variables[c_particle_definition::k_max_variables];

	match_vassert(THIS_FILE, 610, m_insertion_index < emitter_def->get_max_particle_count(), "c_particle_system::spawn_particle - invalid insertion_index");

	particle = &m_particles_ptr[m_insertion_index];
	particle->m_flags = 0;
	particle->m_age = 0.0f;
	particle->m_random_seeds[0] = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 617, 0.0f, 1.0f);
	particle->m_random_seeds[1] = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 618, 0.0f, 1.0f);
	particle->m_emission_time = m_age;
	particle_def->update_variables(this, particle, variables);
	emitter_def->update_variables(this, particle);
	particle->m_inverse_lifespan = 1.0f / MAX(particle_def->calc_lifespan(variables), 1.0f);
	particle->m_first_attached_system_index = NONE;
	particle->m_last_attached_system_index = NONE;
	emitter_def->initialize_particle(this, particle);

	if (m_coordinate_system == c_particle_system_definition::_coordinate_system_world)
	{
		matrix4x3_transform_point(&m_world_orientation, &particle->m_position, &particle->m_position);
		matrix4x3_transform_vector(&m_world_orientation, &particle->m_velocity, &particle->m_velocity);
	}

	particle_def->fire_event(this, particle, _particle_event_birth, NULL);

	m_insertion_index++;
	if (m_insertion_index >= emitter_def->get_max_particle_count())
	{
		m_insertion_index = 0;
	}
	m_particle_count++;
}

unsigned long c_particle_system::get_variable_count() const
{
	c_emitter_definition const *emitter_def = c_emitter_definition::get(m_emitter_definition_index);

	return emitter_def->get_variable_count();
}

void c_particle_system::fire_event(unsigned short event_index)
{
	c_emitter_definition const *emitter_def = c_emitter_definition::get(m_emitter_definition_index);

	emitter_def->fire_event(this, event_index);
}

void c_particle_system::kill_particle(c_particle *particle)
{
	long attached_index;

	if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit))
	{
		m_particle_count--;
		SET_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit, true);
	}

	attached_index = particle->m_first_attached_system_index;
	while (attached_index != NONE)
	{
		c_particle_system *attached_system = get(attached_index);
		long next_attached_system_index = attached_system->get_next_sibling();

		attached_system->remove_from_list(&particle->m_first_attached_system_index, &particle->m_last_attached_system_index);
		attached_system->disable();
		attached_system->orphan();
		effect_add_particle_system(m_effect_index, attached_index);
		attached_index = next_attached_system_index;
	}

	particle->m_first_attached_system_index = NONE;
	particle->m_last_attached_system_index = NONE;
}

void c_particle_system::orphan()
{
	SET_FLAG(m_flags, _system_orphaned_bit, true);
}

c_emitter_definition const *c_particle_system::get_emitter_definition() const
{
	return c_emitter_definition::get(m_emitter_definition_index);
}

c_particle_definition const *c_particle_system::get_particle_definition() const
{
	return c_particle_definition::get(m_particle_definition_index);
}

void c_particle_system::allocate_particles()
{
	c_emitter_definition const *emitter_def = get_emitter_definition();

	match_assert(THIS_FILE, 724, m_particles_ptr==NULL);

	m_particles_ptr = c_particle::allocate(emitter_def->get_max_particle_count());
	m_particle_count = 0;
	m_insertion_index = 0;
	m_deletion_index = 0;
}

void c_particle_system::release_particles()
{
	c_emitter_definition const *emitter_def = get_emitter_definition();
	unsigned long particle_index;
	unsigned long particle_count;

	match_assert(THIS_FILE, 736, m_particles_ptr!=NULL);

	particle_index = m_deletion_index;
	particle_count = m_particle_count;
	while (particle_count > 0)
	{
		c_particle *particle = &m_particles_ptr[particle_index];

		if (!TEST_FLAG(particle->m_flags, c_particle::_particle_flag_deleted_bit))
		{
			long attached_index = particle->m_first_attached_system_index;

			while (attached_index != NONE)
			{
				c_particle_system *attached_system = get(attached_index);
				long next_attached_system_index = attached_system->get_next_sibling();

				attached_system->release_particles();
				attached_system->remove_from_list(&particle->m_first_attached_system_index, &particle->m_last_attached_system_index);
				destroy(attached_index);
				attached_index = next_attached_system_index;
			}
			particle_count--;
		}

		particle_index++;
		if (particle_index >= emitter_def->get_max_particle_count())
		{
			particle_index = 0;
		}
	}

	c_particle::deallocate(m_particles_ptr);
	m_particles_ptr = NULL;
	m_insertion_index = 0;
	m_deletion_index = 0;
	m_particle_count = 0;
}

real c_particle_system::get_exported_function(unsigned long index) const
{
	switch (index)
	{
	case 0:
		return effect_get_scale_a(m_effect_index);
	case 1:
		return effect_get_scale_b(m_effect_index);
	}

	return 0.0f;
}
