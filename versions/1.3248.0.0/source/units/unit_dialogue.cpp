#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/event_handling.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "sound/game_sound.h"
#include "sound/game_sound_deterministic.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_dialogue.cpp"

enum
{
	k_maximum_damage_minor_sounds = 3
};

static real const k_chance_of_playing_pain_medium_on_major_damage = 0.6667f;

/* ---------- globals */

static profile_section profile_section_unit_speak = { "unit_speak", NONE, true };

/* ---------- public code */

string_id unit_get_dialogue_variant(long unit_index)
{
	string_id result = _string_id_empty_string;
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->dialogue_index != NONE)
	{
		s_dialogue_definition const *dialogue_definition = dialogue_definition_get(unit_speech->dialogue_index);
		match_assert(THIS_FILE, 143, dialogue_definition);

		result = dialogue_definition->designator;
	}

	return result;
}

long unit_get_dialogue(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	return unit_speech->dialogue_index;
}

bool unit_can_vocalize(long unit_index, short vocalization_index, long *sound_definition_index_ref)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
	long sound_definition_index = NONE;
	bool result = false;

	if (unit_speech->dialogue_index != NONE)
	{
		s_dialogue_definition const *dialogue_definition = dialogue_definition_get(unit_speech->dialogue_index);

		if (vocalization_index >= 0 && vocalization_index < match_assert_return(THIS_FILE, 173, dialogue_definition)->vocalizations.count)
		{
			s_vocalization_sound *sound_ref = TAG_BLOCK_GET_ELEMENT(&dialogue_definition->vocalizations, vocalization_index, s_vocalization_sound);

			sound_definition_index = sound_ref->sound.index;

			if (sound_definition_index != NONE)
			{
				result = !game_sound_deterministic_sound_delayed(sound_definition_index);
			}
		}
	}

	if (*sound_definition_index_ref)
	{
		*sound_definition_index_ref = sound_definition_index;
	}

	if (!result && ai_debug.dialogue_test_mode)
	{
		ai_dialogue_definitions const *dialogue_globals = ai_dialogue_globals_get();
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 192, dialogue_globals)->vocalizations, vocalization_index, struct vocalization);

		if (vocalization->sample_line)
		{
			result = true;
		}
	}

	return result;
}

bool unit_test_speech(long unit_index, short priority, short vocalization_index, long *unit_last_speech_time, long *sound_definition_index_reference)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
	bool result = false;
	long sound_definition_index = NONE;

	if (sound_definition_index_reference)
	{
		sound_definition_index = *sound_definition_index_reference;
	}

	if (sound_definition_index == NONE && vocalization_index != NONE)
	{
		unit_can_vocalize(unit_index, vocalization_index, &sound_definition_index);
	}

	if (sound_definition_index != NONE || ai_debug.dialogue_test_mode || vocalization_index == NONE)
	{
		if (!unit->object.damage_flags.test(_object_dead_bit) || priority == _dialogue_priority_death)
		{
			short current_priority = unit_speech->current.priority;

			if (current_priority == _dialogue_priority_none)
			{
				result = true;
			}
			else
			{
				switch (priority)
				{
				case _dialogue_priority_involuntary:
					if (current_priority >= _dialogue_priority_act && !unit_speech->notified_ai)
					{
						result = false;
					}
					else
					{
						result = priority > current_priority;
					}
					break;
				case _dialogue_priority_scream:
				case _dialogue_priority_scripted:
					result = priority >= current_priority;
					break;
				default:
					result = priority > current_priority;
					break;
				}
			}
		}
	}

	if (sound_definition_index_reference)
	{
		*sound_definition_index_reference = sound_definition_index;
	}

	if (unit_last_speech_time)
	{
		*unit_last_speech_time = unit_speech->last_speech_finished_time;
	}

	return result;
}

short unit_dialogue_get_speech_duration(short priority, long sound_definition_index, s_game_sound_deterministic_permutation const *deterministic_permutation)
{
	short result;

	match_assert(THIS_FILE, 291, deterministic_permutation);

	if (sound_definition_index != NONE)
	{
		result = (short)game_seconds_to_ticks_round(game_sound_deterministic_get_permutation_playing_time(sound_definition_index, deterministic_permutation));
	}
	else if (priority == _dialogue_priority_involuntary)
	{
		result = (short)game_seconds_to_ticks_round(0.5f);
	}
	else
	{
		result = (short)game_seconds_to_ticks_round(1.5f);
	}

	return result;
}

bool unit_is_speaking(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	return unit_speech->current.priority > _dialogue_priority_none;
}

__declspec(noinline) void unit_dialogue_interrupt(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->current.vocalization_record_index != NONE)
	{
		ai_dialogue_queue_vocalization_interrupted(unit_index, unit_speech->current.vocalization_record_index);
	}

	unit_speech->current.priority = _dialogue_priority_none;
}

void unit_dialogue_handle_unit_death(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->current.priority > _dialogue_priority_none && unit_speech->current.priority < _dialogue_priority_death)
	{
		unit_dialogue_interrupt(unit_index);
	}
}

char *unit_describe_speech(long unit_index, bool verbose, short buffer_length, char *buffer)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->current.priority == _dialogue_priority_none)
	{
		csnzprintf(buffer, buffer_length, "<none>");
	}
	else
	{
		char const *name = "<none>";

		if (unit_speech->current.sound_definition_index != NONE)
		{
			name = tag_get_name(unit_speech->current.sound_definition_index);
		}

		if (verbose)
		{
			short strip = 2;
			char const *separator = name;

			while (strip > 0 && separator)
			{
				separator = strchr(separator, '\\');

				if (separator)
				{
					separator++;
					name = separator;
				}
			}
		}
		else
		{
			char const *separator = strrchr(name, '\\');

			if (separator)
			{
				name = separator + 1;
			}
		}

		if (unit_speech->current.vocalization_index == NONE)
		{
			csnzprintf(buffer, buffer_length, "%s", name);
		}
	}

	return buffer;
}

void unit_dialogue_set(long unit_index, long dialogue_index, string_id designator)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	unit_speech->dialogue_index = dialogue_index;
	unit_speech->designator = designator;
}

void unit_dialogue_setup(long unit_index, string_id variant_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
	struct unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 999, unit_definition);
	s_model_definition const *model = model_definition_get(unit_definition->object.model.index);

	unit_speech->dialogue_index = model->default_dialogue.index;
	unit_speech->dialogue_effect_id = model->default_dialogue_sound_effect_id;

	for (short variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		if (variant->name == variant_name && variant->dialogue.index != NONE)
		{
			s_dialogue_definition const *dialogue = dialogue_definition_get(variant->dialogue.index);

			unit_dialogue_set(unit_index, variant->dialogue.index, dialogue->designator);

			if (variant->dialogue_sound_effect_id != 0 && variant->dialogue_sound_effect_id != NONE)
			{
				unit_speech->dialogue_effect_id = variant->dialogue_sound_effect_id;
			}

			break;
		}
		else if (variant->dialogue.index != NONE && unit_speech->dialogue_index == NONE)
		{
			s_dialogue_definition const *dialogue = dialogue_definition_get(variant->dialogue.index);

			unit_dialogue_set(unit_index, variant->dialogue.index, dialogue->designator);

			if (variant->dialogue_sound_effect_id != 0 && variant->dialogue_sound_effect_id != NONE)
			{
				unit_speech->dialogue_effect_id = variant->dialogue_sound_effect_id;
			}
		}
	}
}
