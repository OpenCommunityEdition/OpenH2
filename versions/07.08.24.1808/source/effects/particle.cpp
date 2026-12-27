/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_event_definitions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "..\\effects\\particle.cpp"

/* ---------- globals */

s_particle_information c_particle::g_particle_information;
s_data_array *c_particle::g_memory_pool = NULL;

/* ---------- public code */

void c_particle::initialize_for_game()
{
	match_vassert(THIS_FILE, 36, g_memory_pool == NULL, "c_particle::initialize_for_map()- called before dispose called");
	g_memory_pool = data_new("particles", k_max_particles, sizeof(c_particle), 0, THIS_FILE, 38, g_gamestate_allocation);
	match_vassert(THIS_FILE, 40, g_memory_pool != NULL, "c_particle::initialize_for_map()- failed to allocate memory pool");
}

void c_particle::initialize_for_map()
{
	data_make_valid(g_memory_pool);
}

void c_particle::dispose_from_map()
{
	data_make_invalid(g_memory_pool);
}

void c_particle::dispose_from_game()
{
	g_memory_pool = NULL;
}

void c_particle::play_effect(long particle_definition_index, unsigned long effect_type, long effect_index, c_particle_collision_event const *collision_event) const
{
	if (effect_index != NONE)
	{
		switch (effect_type)
		{
		case EFFECT_DEFINITION_TAG:
			spawn_effect(effect_index, collision_event);
			break;
		case SOUND_DEFINITION_TAG:
			spawn_sound(effect_index, collision_event);
			break;
		case MATERIAL_EFFECTS_DEFINITION_TAG:
			spawn_material_effect(particle_definition_index, effect_index, collision_event);
			break;
		}
	}
}

real c_particle::calculate_effect_scale() const
{
	static real const k_minimum_particle_velocity = 0.5f;
	static real const k_maximum_particle_velocity = 1.5f;

	real scale = (magnitude3d(&m_velocity) - k_minimum_particle_velocity) / (k_maximum_particle_velocity - k_minimum_particle_velocity);

	return PIN(scale, 0.0f, 1.0f);
}

void c_particle::build_common_effect_vectors(c_particle_collision_event const *collision_event, s_effect_vector *effect_vectors) const
{
	if (collision_event)
	{
		::build_common_effect_vectors(collision_event->get_collision_point(), collision_event->get_collision_forward(), collision_event->get_collision_normal(), effect_vectors);
	}
	else
	{
		real_point3d position = m_position;
		real_vector3d normal = *global_up3d;
		real_vector3d forward = m_velocity;

		normalize3d_with_default(&forward, global_down3d);
		::build_common_effect_vectors(&position, &forward, &normal, effect_vectors);
	}
}

void c_particle::spawn_effect(long effect_definition_index, c_particle_collision_event const *collision_event) const
{
	s_effect_vector effect_vectors[k_common_effect_vector_count];

	build_common_effect_vectors(collision_event, effect_vectors);
	effect_new_unattached_from_markers(effect_definition_index, NULL, NULL, k_common_effect_vector_count, effect_vectors, calculate_effect_scale(), _effect_not_deterministic);
}

void c_particle::spawn_sound(long sound_definition_index, c_particle_collision_event const *collision_event) const
{
	s_sound_location location;

	location.position = m_position;
	location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
	location.translational_velocity = *global_zero_vector3d;
	scenario_location_from_point(&location.game_location, &location.position);
	unattached_impulse_sound_new(sound_definition_index, &location, calculate_effect_scale());
}

void c_particle::spawn_material_effect(long particle_definition_index, long material_effects_definition_index, c_particle_collision_event const *collision_event) const
{
	location location;

	scenario_location_from_point(&location, &m_position);
	if (collision_event)
	{
		c_particle_definition_interface const *definition = c_particle_definition_interface::get(particle_definition_index);

		match_assert(THIS_FILE, 166, definition);

		e_sweetener_size sweetener_size = definition->get_has_sweetener() ? _small_sweetener : _no_sweetener;
		c_global_material_type type = collision_event->get_material_type();

		material_effect_new(material_effects_definition_index, NONE, _material_effect_collision_small, sweetener_size, type, collision_event->get_collision_point(), collision_event->get_collision_forward(), collision_event->get_collision_normal(), &location, calculate_effect_scale());
	}
}
