/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "effects/particle.h"
#include "effects/particle_definitions.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_system.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\particle_event_definitions.cpp"

/* ---------- globals */

static string_id const g_marker_names[c_particle_event_information::k_marker_count] =
{
	_string_id_normal,
	_string_id_incident,
	_string_id_negative_incident,
	_string_id_reflection,
	_string_id_gravity
};

#ifdef TAG_BUILD
static char const *particle_event_names[c_particle_event_definition::k_event_type_count] =
{
	"on expire",
	"on birth",
	"on collide",
	"on pulse",
	"on broken link"
};

TAG_ENUM(particle_action_type_enum, c_particle_action_definition::k_action_count)
{
	"pulse",
	"kill",
	"spawn system",
	"spawn effect",
	"pulse children",
	"pulse parent"
};

TAG_FLAGS(particle_action_kill_flags, c_particle_action_definition::k_action_kill_flag_count)
{
	"orphan children"
};

static unsigned long const particle_action_effect_group_tags[] =
{
	EFFECT_DEFINITION_TAG,
	SOUND_DEFINITION_TAG,
	MATERIAL_EFFECTS_DEFINITION_TAG,
	NONE
};

static tag_reference_definition particle_action_effect_reference = { 0, NONE, particle_action_effect_group_tags };

TAG_BLOCK(particle_action_block, c_particle_action_definition::k_maximum_actions_per_event, sizeof(c_particle_action_definition), NULL, NULL, NULL)
{
	{ _field_enum, "type", &particle_action_type_enum },
	{ _field_word_flags, "kill flags", &particle_action_kill_flags },
	{ _field_short_block_index, "particle system", &particle_system_definition_block },
	FIELD_PAD(2),
	{ _field_tag_reference, "effect", &particle_action_effect_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(particle_event_block, c_particle_event_definition::k_event_type_count, sizeof(c_particle_event_definition), NULL, c_particle_event_definition::format_proc, NULL)
{
	FIELD_PAD(20),
	{ _field_block, "actions", &particle_action_block },
	FIELD_TERMINATOR
};
#endif

/* ---------- public code */

void c_particle_action_definition::run(c_particle_system *system, c_particle *particle, c_particle_event_information const *information) const
{
	switch (m_type)
	{
	case _action_fire_particle_event:
		{
			c_particle_definition const *definition = system->get_particle_definition();

			definition->fire_event(system, particle, _particle_event_user, information);
		}
		break;
	case _action_kill:
		system->kill_particle(particle);
		break;
	case _action_spawn_system:
		{
			c_particle_definition const *definition = system->get_particle_definition();

			if (m_particle_system_index >= 0 && m_particle_system_index < definition->get_particle_system_count())
			{
				long particle_system_index = c_particle_system::create(definition->get_particle_system_definition(m_particle_system_index), system->get_effect_index(), m_particle_system_index, NONE);

				if (particle_system_index != NONE)
				{
					c_particle_system *particle_system = c_particle_system::get(particle_system_index);

					particle_system->add_to_list(&particle->m_first_attached_system_index, &particle->m_last_attached_system_index);
				}
			}
		}
		break;
	case _action_play_effect:
		if (m_effect.index != NONE)
		{
			switch (m_effect.group_tag)
			{
			case EFFECT_DEFINITION_TAG:
				spawn_effect(particle, information);
				break;
			case SOUND_DEFINITION_TAG:
				spawn_sound(particle, information);
				break;
			case MATERIAL_EFFECTS_DEFINITION_TAG:
				spawn_material_effect(particle, information);
				break;
			}
		}
		break;
	case _action_fire_attached_system_event:
		{
			long attached_index = particle->m_first_attached_system_index;

			while (attached_index != NONE)
			{
				c_particle_system *attached_system = c_particle_system::get(attached_index);

				attached_index = attached_system->get_next_sibling();
				attached_system->fire_event(_particle_event_user);
			}
		}
		break;
	case _action_fire_system_event:
		system->fire_event(_particle_event_user);
		break;
	}
}

void c_particle_action_definition::run(c_particle_system *system) const
{
	switch (m_type)
	{
	case _action_fire_particle_event:
		system->fire_event(_particle_event_user);
		break;
	case _action_kill:
		system->disable();
		break;
	}
}

void c_particle_action_definition::spawn_effect(c_particle const *particle, c_particle_event_information const *information) const
{
	if (information != NULL)
	{
		real_point3d marker_points[c_particle_event_information::k_marker_count];

		for (long i = 0; i < c_particle_event_information::k_marker_count; i++)
		{
			marker_points[i] = *information->get_marker_point();
		}

		effect_new_unattached_from_markers(m_effect.index, NONE, NULL, c_particle_event_information::k_marker_count, c_particle_event_information::get_marker_names(), marker_points, information->get_marker_vectors(), 1.0f, 1.0f, NULL, NULL, false);
	}
	else
	{
		real_point3d marker_points[c_particle_event_information::k_marker_count];
		real_vector3d marker_vectors[c_particle_event_information::k_marker_count];

		for (long i = 0; i < c_particle_event_information::k_marker_count; i++)
		{
			marker_points[i] = particle->m_position;
			marker_vectors[i] = particle->m_velocity;
		}

		marker_vectors[c_particle_event_information::_marker_gravity] = *global_down3d;
		marker_vectors[c_particle_event_information::_marker_incident].i *= -1.0f;
		marker_vectors[c_particle_event_information::_marker_incident].j *= -1.0f;
		marker_vectors[c_particle_event_information::_marker_incident].k *= -1.0f;
		marker_vectors[c_particle_event_information::_marker_reflection].i *= -1.0f;
		marker_vectors[c_particle_event_information::_marker_reflection].j *= -1.0f;
		marker_vectors[c_particle_event_information::_marker_reflection].k *= -1.0f;

		effect_new_unattached_from_markers(m_effect.index, NONE, NULL, c_particle_event_information::k_marker_count, c_particle_event_information::get_marker_names(), marker_points, marker_vectors, 1.0f, 1.0f, NULL, NULL, false);
	}
}

void c_particle_action_definition::spawn_sound(c_particle const *particle, c_particle_event_information const *information) const
{
	sound_location location;

	location.position = particle->m_position;
	location.forward = *global_forward3d;
	location.translational_velocity = *global_zero_vector3d;
	scenario_location_from_point(&location.game_location, &location.position);

	unattached_impulse_sound_new(m_effect.index, &location, 1.0f);
}

void c_particle_action_definition::spawn_material_effect(c_particle const *particle, c_particle_event_information const *information) const
{
	location location;

	scenario_location_from_point(&location, &particle->m_position);

	if (information != NULL)
	{
		s_global_material_index material_index;

		material_index.index = information->get_material_index();
		material_effect_new(m_effect.index, _material_effect_impact, global_material_index_get_old_material_type(material_index), &particle->m_position, information->get_marker_vectors(), &location, 1.0f);
	}
	else
	{
		material_effect_new(m_effect.index, _material_effect_impact, NONE, &particle->m_position, global_up3d, &location, 1.0f);
	}
}

void c_particle_event_information::initialize_collision_event(real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, long material_index)
{
	match_assert(THIS_FILE, 308, position != NULL);
	match_assert(THIS_FILE, 309, direction != NULL);
	match_assert(THIS_FILE, 310, normal != NULL);

	m_marker_point = *position;
	m_marker_vectors[_marker_gravity] = *global_down3d;
	m_marker_vectors[_marker_negative_incident] = *direction;
	scale_vector3d(direction, -1.0f, &m_marker_vectors[_marker_incident]);
	m_marker_vectors[_marker_normal] = *normal;
	reflect_vector3d(direction, normal, &m_marker_vectors[_marker_reflection]);
	m_material_index = material_index;
}

string_id const *c_particle_event_information::get_marker_names(void)
{
	return g_marker_names;
}

void c_particle_event_definition::run(c_particle_system *system, c_particle *particle, c_particle_event_information const *information) const
{
	for (long i = 0; i < m_actions.count; i++)
	{
		c_particle_action_definition const *action = TAG_BLOCK_GET_ELEMENT(&m_actions, i, c_particle_action_definition const);

		action->run(system, particle, information);
	}
}

void c_particle_event_definition::run(c_particle_system *system) const
{
	for (long i = 0; i < m_actions.count; i++)
	{
		c_particle_action_definition const *action = TAG_BLOCK_GET_ELEMENT(&m_actions, i, c_particle_action_definition const);

		action->run(system);
	}
}

#ifdef TAG_BUILD
char *c_particle_event_definition::format_proc(long tag_index, tag_block *block, long event_index, char *string)
{
	match_vassert(THIS_FILE, 416, event_index < k_event_type_count && event_index >= 0, "c_particle_event_definition::format_proc - invalid index received");
	strcpy(string, particle_event_names[event_index]);

	return string;
}
#endif
