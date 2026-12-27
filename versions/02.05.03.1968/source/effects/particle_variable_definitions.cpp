/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle.h"
#include "effects/particle_system.h"
#include "effects/particle_variable_definitions.h"
#include "game/game_time.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- globals */

TAG_ENUM(particle_variable_input_enum, c_particle_variable_definition::k_variable_input_count)
{
	"particle age",
	"particle emission time",
	"particle random seed 1",
	"particle random seed 2",
	"emitter age",
	"emitter random seed 1",
	"emitter random seed 2",
	"emitter lod",
	"game time",
	"effect a scale",
	"effect b scale"
};

TAG_FLAGS(particle_variable_flags, c_particle_variable_definition::k_variable_flag_count)
{
	"round result"
};

GLOBAL_TAG_BLOCK(particle_variable_block, c_particle_variable_definition::k_max_variables, sizeof(c_particle_variable_definition), NULL, c_particle_variable_definition::format_proc, NULL)
{
	{ _field_string_id, "name" },
	{ _field_long_flags, "flags", &particle_variable_flags },
	{ _field_enum, "input game state", &particle_variable_input_enum },
	FIELD_PAD(2),
	{ _field_real, "rounding split#if output of function is less than this, result is 0, if greater result is 1" },
	{ _field_string_id, "game state name" },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

real c_particle_variable_definition::calculate(c_particle_system const *system, c_particle const *particle, real const *variables, unsigned long variable_count) const
{
	real result = 0.0f;
	real input = 0.0f;

	switch (m_input_type)
	{
	case _variable_input_particle_age:
		if (particle != NULL)
		{
			input = particle->m_age;
		}
		break;
	case _variable_input_particle_emission_time:
		if (particle != NULL)
		{
			input = particle->m_emission_time;
		}
		break;
	case _variable_input_particle_random_seed_1:
	case _variable_input_particle_random_seed_2:
		if (particle != NULL)
		{
			input = particle->m_random_seeds[m_input_type - _variable_input_particle_random_seed_1];
		}
		break;
	case _variable_input_system_age:
		if (system != NULL)
		{
			input = system->get_age();
		}
		break;
	case _variable_input_system_random_seed_1:
	case _variable_input_system_random_seed_2:
		if (system != NULL)
		{
			input = system->get_random_seed(m_input_type - _variable_input_system_random_seed_1);
		}
		break;
	case _variable_input_system_lod:
		if (system != NULL)
		{
			input = system->get_lod();
		}
		break;
	case _variable_input_game_time:
		input = game_time_get() * (1.0f / TICKS_PER_SECOND);
		break;
	case _variable_input_effect_scale_a:
		input = system->get_exported_function(0);
		break;
	case _variable_input_effect_scale_b:
		input = system->get_exported_function(1);
		break;
	}

	result = m_function.evaluate(input, 0.0f);

	if (TEST_FLAG(m_flags, _variable_threshold_bit))
	{
		result = result <= m_threshold ? 0.0f : 1.0f;
	}

	return result;
}

#ifdef TAG_BUILD

char *c_particle_variable_definition::format_proc(long tag_index, tag_block *block, long element_index, char *string)
{
	c_particle_variable_definition const *definition = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_variable_definition);

	return string_id_get_string(definition->m_name, string);
}

#endif // TAG_BUILD
