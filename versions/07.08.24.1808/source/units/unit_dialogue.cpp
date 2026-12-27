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

#define THIS_FILE "..\\units\\unit_dialogue.cpp"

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

#ifndef TAG_BUILD
	if (!result && ai_debug.dialogue_test_mode)
	{
		ai_dialogue_definitions const *dialogue_globals = ai_dialogue_globals_get();
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 192, dialogue_globals)->vocalizations, vocalization_index, struct vocalization);

		if (vocalization->sample_line)
		{
			result = true;
		}
	}

#endif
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

#ifdef TAG_BUILD
	if (sound_definition_index != NONE || vocalization_index == NONE)
#else
	if (sound_definition_index != NONE || ai_debug.dialogue_test_mode || vocalization_index == NONE)
#endif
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

void unit_speak(long unit_index, unit_speech_item *speech_item)
{
	profile_enter(profile_section_unit_speak);

	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	match_assert(THIS_FILE, 318, speech_item);

	if (!unit->object.damage_flags.test(_object_dead_bit) || speech_item->priority == _dialogue_priority_death)
	{
		if (unit_speech->current.priority > _dialogue_priority_none)
		{
			unit_dialogue_interrupt(unit_index);
		}

		/* The original has an empty test here. */
		if (speech_item->sound_definition_index != NONE)
		{
		}

		unit_speech->current = *speech_item;
		unit_speech->played = false;
		unit_speech->notified_ai = false;
		unit_speech->finished = false;
		unit_speech->impulse_sound_index = NONE;
		unit_speech->post_delay_timer = unit_speech->current.pause_time;
		unit_speech->ai_delay_timer = unit_speech->current.ai_notification_delay;
		unit_speech->sound_timer = unit_dialogue_get_speech_duration(speech_item->priority, unit_speech->current.sound_definition_index, &speech_item->deterministic_permutation);

#ifndef TAG_BUILD
		if (unit_speech->current.sound_definition_index != NONE && !ai_globals->dialogue_enabled)
		{
			unit_speech->current.sound_definition_index = NONE;
		}
#endif
	}

	profile_exit(profile_section_unit_speak);
}

void unit_notify_impulse_sound(long unit_index, long sound_definition_index, long impulse_sound_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
	long lookup_definition_index = sound_definition_index;

	unit_test_speech(unit_index, _dialogue_priority_scripted, NONE, NULL, &lookup_definition_index);

	{
		unit_speech_item speech;

		csmemset(&speech, 0, sizeof(speech));
		speech.priority = _dialogue_priority_scripted;
		speech.vocalization_index = NONE;
		speech.sound_definition_index = sound_definition_index;
		speech.pause_time = (short)game_seconds_to_ticks_round(0.8f);
		speech.vocalization_record_index = NONE;
#ifndef TAG_BUILD
		ai_information_packet_new(&speech.ai);
#endif
		unit_speak(unit_index, &speech);
	}

	if (unit_speech->current.sound_definition_index == sound_definition_index)
	{
		unit_speech->impulse_sound_index = impulse_sound_index;
		unit_speech->played = true;
#ifndef TAG_BUILD
		ai_dialogue_started(unit_index, _dialogue_priority_scripted, NONE, NONE, &unit_speech->current.ai);
#endif
	}
}

bool unit_is_speaking(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	return unit_speech->current.priority > _dialogue_priority_none;
}

bool unit_make_damage_sound(long unit_index, long damage_effect_definition_index, bool died, bool died_instantly, real body_damage, real shield_damage)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
	short vocalization_type = NONE;
	bool spoke = false;
	bool pain_major = false;
	bool pain_medium = false;

	{
		short damage_category = _damage_category_none;
		bool flaming_override = false;

		if (damage_effect_definition_index != NONE)
		{
			s_damage_effect_definition const *damage_definition = damage_effect_definition_get(damage_effect_definition_index);
			match_assert(THIS_FILE, 439, damage_definition);

			damage_category = damage_definition->damage.category;
			flaming_override = TEST_BIT(damage_definition->damage.flags, _damage_causes_flaming_death_bit);
		}

		if (died)
		{
			long actor_index = unit->unit.actor_index;
			bool violent = false;
			bool flying = false;

			if (damage_effect_definition_index != NONE)
			{
				s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(damage_effect_definition_index);

				flying = damage_effect_definition->damage.instantaneous_acceleration >= 2.0f;
			}

			/* what the ai makes of all this is gone from the tools, the tests stayed */
			if (actor_index != NONE)
			{
#ifndef TAG_BUILD
				actor_datum const *actor = actor_get(actor_index);

				violent = actor->state.combat_status >= _actor_combat_status_definite;
#endif
			}
			else if (unit->object.recent_body_damage > body_damage + 0.2f)
			{
				violent = true;
			}

			if (damage_category == _damage_category_flame || flaming_override)
			{
#ifndef TAG_BUILD
				vocalization_type = _vocalization_death_tormented;
#endif
			}
			else if (damage_category == _damage_category_falling)
			{
				if (game_is_predicted())
				{
#ifndef TAG_BUILD
					vocalization_type = _vocalization_death_default;
#endif
				}
#ifndef TAG_BUILD
				else
				{
					vocalization_type = _vocalization_death_impact;
				}
#endif
			}
#ifndef TAG_BUILD
			else if (damage_category == _damage_category_grenade || damage_category == _damage_category_highexplosive || damage_category == _damage_category_vehicle)
			{
				vocalization_type = _vocalization_death_massive;
			}
			else if (!violent && damage_category == _damage_category_melee)
			{
				vocalization_type = _vocalization_death_silent;
			}
			else if (died_instantly)
			{
				vocalization_type = _vocalization_death_headshot;
			}
			else
			{
				vocalization_type = _vocalization_death_default;
			}
#endif
		}
		else if (unit_speech->damage_major_timer == 0)
		{
			bool pain_body = unit->object.recent_body_damage > 0.0f;
			long unit_ping_type;

			unit_check_ping_thresholds(unit_index, shield_damage, body_damage, &unit_ping_type);
			pain_medium = unit_ping_type == _unit_ping_soft;
			pain_major = unit_ping_type == _unit_ping_hard;

			if (damage_category == _damage_category_falling)
			{
#ifndef TAG_BUILD
				vocalization_type = _vocalization_pain_impact;
#endif
			}
			else if (pain_major)
			{
				if (pain_body)
				{
					real chance = _real_random(get_random_seed_address(), "unit-play-body-pain-sound", THIS_FILE, 550);

					if (chance < k_chance_of_playing_pain_medium_on_major_damage)
					{
#ifndef TAG_BUILD
						vocalization_type = _vocalization_pain_medium;
#endif
					}
#ifndef TAG_BUILD
					else
					{
						vocalization_type = _vocalization_pain_major;
					}
#endif
				}
#ifndef TAG_BUILD
				else
				{
					vocalization_type = _vocalization_pain_shield;
				}
#endif
			}
			else if (unit_speech->damage_minor_timer == 0 && unit_speech->damage_minor_sounds < k_maximum_damage_minor_sounds)
			{
				if (unit_speech->current.priority == _dialogue_priority_none
					|| _real_random(get_random_seed_address(), "unit-minor-damage-chance", THIS_FILE, 575) < 0.4f)
				{
					if (pain_body)
					{
#ifndef TAG_BUILD
						vocalization_type = _vocalization_pain_default;
#endif
					}
#ifndef TAG_BUILD
					else
					{
						vocalization_type = _vocalization_pain_shield;
					}
#endif
				}
			}
		}

		if (vocalization_type != NONE)
		{
#ifndef TAG_BUILD
			short vocalization_index = NONE;
			long sound_definition_index = NONE;
			short priority = died ? _dialogue_priority_death : _dialogue_priority_involuntary;

			vocalization_index = ai_dialogue_get_involuntary_vocalization_index(vocalization_type);

			if (vocalization_index != NONE && unit_test_speech(unit_index, priority, vocalization_index, NULL, &sound_definition_index))
			{
				unit_speech_item speech;

				csmemset(&speech, 0, sizeof(speech));
				speech.priority = priority;
				speech.vocalization_index = vocalization_index;
				speech.sound_definition_index = sound_definition_index;
				speech.pause_time = (short)game_seconds_to_ticks_round(0.25f);
				speech.vocalization_record_index = NONE;
				ai_information_packet_new(&speech.ai);
				unit_speak(unit_index, &speech);
				spoke = true;
			}
#endif
		}
	}

	if (spoke)
	{
		if (pain_major)
		{
			unit_speech->damage_major_timer = (short)game_seconds_to_ticks_round(2.0f);
		}
		else
		{
			unit_speech->damage_minor_timer = (short)game_seconds_to_ticks_round(0.5f);
			unit_speech->damage_minor_decay_timer = (short)game_seconds_to_ticks_round(1.5f);
			unit_speech->damage_minor_sounds++;

			if (unit_speech->damage_minor_sounds == k_maximum_damage_minor_sounds)
			{
				unit_speech->damage_minor_timer = (short)game_seconds_to_ticks_round(2.0f);
			}
		}
	}

	return spoke;
}

bool unit_scream(long unit_index, short scream_type, short vocalization_index, ai_information_packet *ai_packet)
{
	return unit_scream(unit_index, scream_type, vocalization_index, _dialogue_priority_scream, ai_packet);
}

bool unit_scream(long unit_index, short scream_type, short vocalization_index, short priority, ai_information_packet *ai_packet)
{
	bool result = false;

	if (vocalization_index == NONE)
	{
		match_assert(THIS_FILE, 671, scream_type != NONE);
#ifndef TAG_BUILD

		vocalization_index = ai_dialogue_get_involuntary_vocalization_index(scream_type);
#endif
	}

	if (vocalization_index != NONE)
	{
		long sound_definition_index = NONE;

		if (unit_test_speech(unit_index, priority, vocalization_index, NULL, &sound_definition_index))
		{
			unit_speech_item speech;

			csmemset(&speech, 0, sizeof(speech));
			speech.priority = priority;
			speech.vocalization_index = vocalization_index;
			speech.sound_definition_index = sound_definition_index;
			speech.pause_time = (short)game_seconds_to_ticks_round(0.25f);
			speech.vocalization_record_index = NONE;

#ifndef TAG_BUILD
			if (ai_packet)
			{
				speech.ai = *ai_packet;
			}
			else
			{
				ai_information_packet_new(&speech.ai);
			}

#endif
			unit_speak(unit_index, &speech);
			result = true;
		}
	}

	return result;
}

void unit_dialogue_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->damage_minor_decay_timer > 0)
	{
		unit_speech->damage_minor_decay_timer--;

		if (unit_speech->damage_minor_decay_timer == 0 && unit_speech->damage_minor_sounds > 0)
		{
			unit_speech->damage_minor_sounds--;
			unit_speech->damage_minor_decay_timer = (short)game_seconds_to_ticks_round(1.5f);
		}
	}

	if (unit_speech->damage_major_timer > 0)
	{
		unit_speech->damage_major_timer--;
	}

	if (unit_speech->damage_minor_timer > 0)
	{
		unit_speech->damage_minor_timer--;
	}

	if (unit_speech->current.priority > _dialogue_priority_none)
	{
		if (!unit_speech->played)
		{
			if (unit_speech->current.sound_definition_index != NONE)
			{
				string_id vocalization_effect_label = unit_speech->dialogue_effect_id;

				if (unit_speech->current.vocalization_record_index == NONE)
				{
					game_sound_deterministic_pick_permutation(unit_speech->current.sound_definition_index, &unit_speech->current.deterministic_permutation, NULL);
				}

				unit_speech->impulse_sound_index = c_game_sound_impulse_parameters(unit_speech->current.sound_definition_index, 1.0f)
					.set_playback_label(vocalization_effect_label)
					.set_deterministic_permutation(&unit_speech->current.deterministic_permutation)
					.submit_attached_sound_from_marker(unit_index, _string_id_head);

				insert_unit_dialogue_data_mine_event(unit_index, unit_speech, unit_speech->impulse_sound_index != NONE);
			}

#ifndef TAG_BUILD
			ai_dialogue_started(unit_index, unit_speech->current.priority, unit_speech->current.vocalization_index, unit_speech->current.vocalization_record_index, &unit_speech->current.ai);
#endif
			unit_speech->played = true;
		}

		if (unit_speech->ai_delay_timer > 0)
		{
			unit_speech->ai_delay_timer--;
		}

		if (unit_speech->sound_timer > 0)
		{
			match_assert(THIS_FILE, 786, unit_speech->current.priority > _dialogue_priority_none);

			unit_speech->sound_timer--;

			if (unit_speech->sound_timer == 0)
			{
				unit_speech->impulse_sound_index = NONE;
			}
		}
		else
		{
			if (!unit_speech->finished)
			{
				unit_speech->finished = true;
			}

			if (unit_speech->post_delay_timer > 0)
			{
				unit_speech->post_delay_timer--;
			}
		}
	}

	if (unit_speech->current.priority > _dialogue_priority_none && unit_speech->ai_delay_timer == 0 && !unit_speech->notified_ai)
	{
#ifndef TAG_BUILD
		ai_dialogue_notify(unit_index, unit_speech->current.priority, unit_speech->current.vocalization_index, unit_speech->current.vocalization_record_index, &unit_speech->current.ai);
#endif
		unit_speech->notified_ai = true;
	}

	if (unit_speech->current.priority > _dialogue_priority_none && unit_speech->sound_timer == 0 && unit_speech->post_delay_timer == 0)
	{
		if (!unit_speech->notified_ai)
		{
#ifndef TAG_BUILD
			ai_dialogue_notify(unit_index, unit_speech->current.priority, unit_speech->current.vocalization_index, unit_speech->current.vocalization_record_index, &unit_speech->current.ai);
#endif
			unit_speech->notified_ai = true;
		}

#ifndef TAG_BUILD
		ai_dialogue_finished(unit_index, unit_speech->current.priority, unit_speech->current.vocalization_index, unit_speech->current.vocalization_record_index, &unit_speech->current.ai);
#endif
		unit_speech->current.priority = _dialogue_priority_none;
	}

	interpolate_scalar(&unit->unit.mouth_aperture, 0.0f, 0.1f);
}

void unit_dialogue_interrupt(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

	if (unit_speech->current.vocalization_record_index != NONE)
	{
#ifndef TAG_BUILD
		ai_dialogue_queue_vocalization_interrupted(unit_index, unit_speech->current.vocalization_record_index);
#endif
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
	match_assert(THIS_FILE, 996, unit_definition);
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
