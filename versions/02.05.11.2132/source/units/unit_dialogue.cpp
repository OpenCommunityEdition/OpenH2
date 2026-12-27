/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\unit_dialogue.cpp"

/* ---------- prototypes */

static void unit_dialogue_setup(long unit_index);
static long unit_find_dialogue_variant(unit_definition *unit_definition, short variant_number);
static void unit_lose_speech(long unit_index, short play_type, unit_speech_item *speech_item);

/* ---------- globals */

short const global_speech_override_priorities[NUMBER_OF_UNIT_SPEECH_PRIORITIES] =
{
	_unit_speech_none,
	_unit_speech_none,
	_unit_speech_idle,
	_unit_speech_idle,
	_unit_speech_pain,
	_unit_speech_pain,
	_unit_speech_shout,
	_unit_speech_shout,
	_unit_speech_involuntary,
	_unit_speech_involuntary,
	_unit_speech_death
};

real const global_speech_queue_times[NUMBER_OF_UNIT_SPEECH_PRIORITIES] =
{
	0.0f,
	0.0f,
	0.0f,
	1.5f,
	3.0f,
	4.0f,
	REAL_MAX,
	3.0f,
	3.0f,
	3.0f,
	3.0f
};

char const *global_speech_priority_names[NUMBER_OF_UNIT_SPEECH_PRIORITIES] =
{
	"none",
	"idle",
	"pain",
	"talk",
	"communicate",
	"shout",
	"script",
	"involuntary",
	"exclaim",
	"scream",
	"death"
};

/* ---------- public code */

short unit_test_speech(long unit_index, short priority, bool allow_recursive_lookup, bool allow_queue, long *unit_last_speech_time, short *vocalization_type_reference, long *sound_definition_index_reference)
{
	unit_datum *unit = unit_get(unit_index);
	short result = _unit_play_speech_none;
	short vocalization_type;
	long sound_definition_index;

	match_assert(THIS_FILE, 133, vocalization_type_reference);
	match_assert(THIS_FILE, 134, sound_definition_index_reference);
	match_assert(THIS_FILE, 135, (priority >= 0) && (priority < NUMBER_OF_UNIT_SPEECH_PRIORITIES));

	vocalization_type = *vocalization_type_reference;
	sound_definition_index = *sound_definition_index_reference;

	if (sound_definition_index == NONE && unit->unit.dialogue_index != NONE && vocalization_type != NONE)
	{
		dialogue_definition *dialogue = dialogue_definition_get(unit->unit.dialogue_index);

		while (vocalization_type != NONE)
		{
			match_assert(THIS_FILE, 149, (vocalization_type >= 0) && (vocalization_type < NUMBER_OF_VOCALIZATION_TYPES));
			sound_definition_index = dialogue->vocalizations[vocalization_type].index;
			if (allow_recursive_lookup && sound_definition_index == NONE && !AI_BEHAVIOR(force_vocalizations))
			{
				vocalization_type = dialogue_vocalization_lookup[vocalization_type];
			}
			else
			{
				break;
			}
		}
	}

	if ((!TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || priority == _unit_speech_death) &&
		(AI_BEHAVIOR(force_vocalizations) || sound_definition_index != NONE))
	{
		short current_priority = unit->unit.speech.current.priority;

		if (current_priority == _unit_speech_none)
		{
			result = _unit_play_speech_immediate;
		}
		else
		{
			short overall_priority = MAX(current_priority, unit->unit.speech.queued.priority);
			bool interrupt = false;

			switch (priority)
			{
			case _unit_speech_pain:
			case _unit_speech_involuntary:
			case _unit_speech_death:
				if (unit->unit.speech.played && !unit->unit.speech.sound_timer && priority > overall_priority)
				{
					current_priority = _unit_speech_none;
					overall_priority = unit->unit.speech.queued.priority;
				}
				break;
			}

			if (priority >= _unit_speech_involuntary)
			{
				if (global_speech_override_priorities[priority] >= current_priority)
				{
					interrupt = true;
				}
				else if (priority == _unit_speech_involuntary)
				{
					if (*vocalization_type_reference == _vocalization_pain_falling && unit->unit.speech.current.vocalization_type == _vocalization_scream_fear)
					{
						interrupt = true;
					}
					else if (*vocalization_type_reference == _vocalization_pain_body_major && unit->unit.speech.current.vocalization_type == _vocalization_scream_pain)
					{
						interrupt = true;
					}
				}
			}

			if (global_speech_override_priorities[priority] >= overall_priority)
			{
				result = _unit_play_speech_immediate_dequeue;
			}
			else if (priority >= _unit_speech_involuntary && global_speech_override_priorities[priority] >= current_priority)
			{
				result = _unit_play_speech_immediate;
			}
			else if (allow_queue)
			{
				real queue_time = global_speech_queue_times[priority];
				bool queue;

				if (queue_time == 0.0f)
				{
					queue = false;
				}
				else if (queue_time == REAL_MAX)
				{
					queue = true;
				}
				else
				{
					short queue_ticks = (short)(queue_time * TICKS_PER_SECOND);

					queue = unit->unit.speech.sound_timer + unit->unit.speech.post_delay_timer < queue_ticks;
				}

				if (queue)
				{
					if (priority > overall_priority)
					{
						queue = true;
					}
					else if (priority > unit->unit.speech.queued.priority)
					{
						switch (current_priority)
						{
						case _unit_speech_pain:
						case _unit_speech_involuntary:
							queue = true;
							break;
						}

						if (priority == _unit_speech_scripted)
						{
							queue = true;
						}
					}
					else
					{
						queue = false;
					}
				}

				if (queue)
				{
					result = _unit_play_speech_queue;
				}
			}
		}
	}

	*vocalization_type_reference = vocalization_type;
	*sound_definition_index_reference = sound_definition_index;
	if (unit_last_speech_time)
	{
		*unit_last_speech_time = unit->unit.speech.last_speech_finished_time;
	}

	return result;
}

void unit_speak(long unit_index, short play_type, unit_speech_item *speech_item)
{
	static profile_section profile_section_unit_speak = { "unit_speak", NONE, true };

	profile_enter(profile_section_unit_speak);

	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 309, speech_item);

	if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || speech_item->priority == _unit_speech_death)
	{
		if (play_type >= _unit_play_speech_immediate)
		{
			if (unit->unit.speech.current.priority > _unit_speech_none && !unit->unit.speech.played)
			{
				unit_lose_speech(unit_index, _unit_play_speech_immediate, &unit->unit.speech.current);
			}

			unit->unit.speech.current = *speech_item;

			if (false)
			{
				/* switched off, and nothing is left of it */
			}

			if (play_type == _unit_play_speech_immediate_dequeue && unit->unit.speech.queued.priority > _unit_speech_none)
			{
				if (unit->unit.speech.queued.priority > _unit_speech_none && speech_item != &unit->unit.speech.queued)
				{
					unit_lose_speech(unit_index, _unit_play_speech_queue, &unit->unit.speech.queued);
				}

				unit->unit.speech.queued.priority = _unit_speech_none;
			}

			unit->unit.speech.played = false;
			unit->unit.speech.notified_ai = false;
			unit->unit.speech.finished = false;
			unit->unit.speech.impulse_sound_index = NONE;
			unit->unit.speech.pre_delay_timer = unit->unit.speech.current.delay_time;
			unit->unit.speech.post_delay_timer = unit->unit.speech.current.pause_time;
			unit->unit.speech.ai_delay_timer = unit->unit.speech.current.ai_notification_delay;

			if (unit->unit.speech.current.sound_definition_index != NONE)
			{
				sound_definition *sound = sound_definition_get(unit->unit.speech.current.sound_definition_index);

				unit->unit.speech.sound_timer = (TICKS_PER_SECOND * sound->runtime_maximum_play_time) / 1000;
			}
			else
			{
				match_assert(THIS_FILE, 362, AI_BEHAVIOR(force_vocalizations));
				unit->unit.speech.sound_timer = 45;
			}
		}
		else if (play_type == _unit_play_speech_queue)
		{
			match_assert(THIS_FILE, 368, unit->unit.speech.current.priority > _unit_speech_none);
			unit->unit.speech.queued = *speech_item;
		}
	}

	profile_exit(profile_section_unit_speak);
}

void unit_notify_impulse_sound(long unit_index, long sound_definition_index, long impulse_sound_index)
{
	unit_datum *unit = unit_get(unit_index);
	short play_type;

	{
		short vocalization_type = NONE;
		long lookup_definition_index = sound_definition_index;

		play_type = unit_test_speech(unit_index, _unit_speech_scripted, false, false, NULL, &vocalization_type, &lookup_definition_index);
		play_type = MAX(play_type, _unit_play_speech_immediate);
	}

	{
		unit_speech_item speech;

		csmemset(&speech, 0, sizeof(speech));
		speech.priority = _unit_speech_scripted;
		speech.vocalization_type = NONE;
		speech.sound_definition_index = sound_definition_index;
		speech.pause_time = 24;
		ai_communication_packet_new(&speech.ai);
		unit_speak(unit_index, play_type, &speech);
	}

	if (unit->unit.speech.current.sound_definition_index == sound_definition_index)
	{
		unit->unit.speech.impulse_sound_index = impulse_sound_index;
		unit->unit.speech.played = true;
		unit->unit.speech.pre_delay_timer = 0;
		ai_communication_started(unit_index, _unit_speech_scripted, NONE, &unit->unit.speech.current.ai);
	}
}

bool unit_is_speaking(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.speech.current.priority > _unit_speech_none;
}

bool unit_make_damage_sound(long unit_index, damage_data *damage_data, bool died, bool died_instantly, real body_damage, real shield_damage)
{
	unit_datum *unit = unit_get(unit_index);
	bool spoke = false;

	if (unit->unit.dialogue_index != NONE)
	{
		short vocalization_type = NONE;
		short damage_category = _damage_category_none;
		bool pain_body = unit->object.recent_body_damage > 0.0f;
		bool pain_major = unit->object.recent_body_damage >= 0.6f;
		bool involuntary = false;

		if (damage_data && damage_data->definition_index != NONE)
		{
			damage_effect_definition *damage_effect = damage_effect_definition_get(damage_data->definition_index);
			damage_category = damage_effect->damage.category;
		}

		if (died)
		{
			long actor_index = (unit->unit.swarm_actor_index != NONE) ? unit->unit.swarm_actor_index : unit->unit.actor_index;
			bool violent = false;
			bool flying = false;

			if (damage_data->definition_index != NONE)
			{
				damage_effect_definition *damage_effect = damage_effect_definition_get(damage_data->definition_index);
				flying = damage_effect->damage.instantaneous_acceleration >= 2.0f;
			}

			if (actor_index != NONE)
			{
				actor_datum *actor = actor_get(actor_index);
				violent = actor->state.combat_status >= _actor_combat_status_definite;
			}
			else
			{
				if (unit->object.recent_body_damage > body_damage + 0.2f)
				{
					violent = true;
				}
			}

			if (damage_category == _damage_category_falling)
			{
				vocalization_type = _vocalization_death_falling;
			}
			else if (damage_category == _damage_category_flame)
			{
				vocalization_type = _vocalization_death_agonizing;
			}
			else if (flying)
			{
				vocalization_type = _vocalization_death_flying;
			}
			else if (!violent)
			{
				vocalization_type = _vocalization_death_quiet;
			}
			else if (died_instantly)
			{
				vocalization_type = _vocalization_death_instant;
			}
			else
			{
				vocalization_type = _vocalization_death_violent;
			}

			involuntary = true;
		}
		else if (!unit->unit.speech.damage_major_timer)
		{
			if (damage_category == _damage_category_falling)
			{
				involuntary = true;
				vocalization_type = _vocalization_pain_falling;
			}
			else if (pain_major)
			{
				involuntary = true;
				vocalization_type = _vocalization_pain_body_major;
			}
			else if (!unit->unit.speech.damage_minor_timer && unit->unit.speech.damage_minor_sounds < 3)
			{
				if (unit->unit.speech.current.priority == _unit_speech_none || _real_random(get_global_local_random_seed_address(), THIS_FILE, 540) < 0.4f)
				{
					vocalization_type = pain_body ? _vocalization_pain_body : _vocalization_pain_shield;
				}
			}
		}

		if (vocalization_type != NONE)
		{
			long sound_definition_index = NONE;
			short priority = died ? _unit_speech_death : (involuntary ? _unit_speech_involuntary : _unit_speech_pain);
			short play_type = unit_test_speech(unit_index, priority, true, false, NULL, &vocalization_type, &sound_definition_index);

			if (ai_debug.disable_wounded_sounds)
			{
				play_type = _unit_play_speech_none;
			}

			if (play_type > _unit_play_speech_none)
			{
				unit_speech_item speech;

				csmemset(&speech, 0, sizeof(speech));
				speech.priority = priority;
				speech.vocalization_type = vocalization_type;
				speech.sound_definition_index = sound_definition_index;
				speech.pause_time = 7;
				ai_communication_packet_new(&speech.ai);
				unit_speak(unit_index, play_type, &speech);
				spoke = true;
			}
		}

		if (spoke)
		{
			if (pain_major)
			{
				unit->unit.speech.damage_major_timer = 60;
			}
			else
			{
				unit->unit.speech.damage_minor_timer = 30;
				unit->unit.speech.damage_minor_decay_timer = 22;
				unit->unit.speech.damage_minor_sounds++;
			}
		}
	}

	return spoke;
}

bool unit_scream(long unit_index, short scream_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	short vocalization_type;

	match_assert(THIS_FILE, 614, (scream_type >= 0) && (scream_type < NUMBER_OF_UNIT_SCREAM_TYPES));

	switch (scream_type)
	{
	case _unit_scream_falling:
		vocalization_type = _vocalization_scream_fear;
		break;
	case _unit_scream_grenade_attached_to_us:
		if (_real_random(get_global_random_seed_address(), THIS_FILE, 623) < 0.5f)
		{
			vocalization_type = _vocalization_hurt_enemy_grenade;
			break;
		}
	case _unit_scream_burning_to_death:
		vocalization_type = _vocalization_scream_pain;
		break;
	case _unit_scream_destroyed_limb:
		vocalization_type = _vocalization_maimed_limb;
		break;
	case _unit_scream_destroyed_head:
		vocalization_type = _vocalization_maimed_head;
		break;
	case _unit_scream_resurrection:
		vocalization_type = _vocalization_resurrect;
		break;
	default:
		match_unreachable(THIS_FILE, 650);
	}

	if (unit->unit.dialogue_index != NONE)
	{
		dialogue_definition *dialogue = dialogue_definition_get(unit->unit.dialogue_index);
		long sound_definition_index = dialogue->vocalizations[vocalization_type].index;

		if (sound_definition_index != NONE)
		{
			short play_type = unit_test_speech(unit_index, _unit_speech_scream, true, false, NULL, &vocalization_type, &sound_definition_index);

			if (play_type > _unit_play_speech_none)
			{
				unit_speech_item speech;

				csmemset(&speech, 0, sizeof(speech));
				speech.priority = _unit_speech_scream;
				speech.vocalization_type = vocalization_type;
				speech.sound_definition_index = sound_definition_index;
				speech.pause_time = 7;
				ai_communication_packet_new(&speech.ai);
				unit_speak(unit_index, play_type, &speech);
				result = true;
			}
		}
	}

	return result;
}

void unit_dialogue_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (TEST_FLAG(unit->unit.flags, _unit_must_set_up_dialogue_bit))
	{
		unit_dialogue_setup(unit_index);
		SET_FLAG(unit->unit.flags, _unit_must_set_up_dialogue_bit, false);
	}

	if (unit->unit.speech.damage_minor_decay_timer > 0 && !--unit->unit.speech.damage_minor_decay_timer && unit->unit.speech.damage_minor_sounds > 0)
	{
		unit->unit.speech.damage_minor_sounds--;
		unit->unit.speech.damage_minor_decay_timer = 22;
	}

	if (unit->unit.speech.damage_minor_timer > 0)
	{
		unit->unit.speech.damage_minor_timer--;
	}

	if (unit->unit.speech.damage_minor_timer > 0)
	{
		unit->unit.speech.damage_minor_timer--;
	}

	if (unit->unit.speech.current.priority > _unit_speech_none)
	{
		if (unit->unit.speech.pre_delay_timer > 0)
		{
			unit->unit.speech.pre_delay_timer--;
		}
		else
		{
			if (!unit->unit.speech.played)
			{
				object_marker head_marker;
				short node_index;
				real_point3d node_position;
				real_vector3d node_forward;

				if (object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1))
				{
					node_index = head_marker.node_index;
					node_position = head_marker.node_matrix.position;
					node_forward = head_marker.node_matrix.forward;
				}
				else
				{
					node_index = 0;
					node_position = *global_origin3d;
					node_forward = *global_forward3d;
				}

				if (unit->unit.speech.current.sound_definition_index != NONE)
				{
					unit->unit.speech.impulse_sound_index = object_impulse_sound_new(unit_index, unit->unit.speech.current.sound_definition_index, node_index, &node_position, &node_forward, 1.0f);
				}

				ai_communication_started(unit_index, unit->unit.speech.current.priority, unit->unit.speech.current.vocalization_type, &unit->unit.speech.current.ai);
				unit->unit.speech.played = true;
			}

			if (unit->unit.speech.ai_delay_timer > 0)
			{
				unit->unit.speech.ai_delay_timer--;
			}

			if (unit->unit.speech.sound_timer > 0)
			{
				match_assert(THIS_FILE, 771, unit->unit.speech.current.priority > _unit_speech_none);
				if (!--unit->unit.speech.sound_timer)
				{
					unit->unit.speech.impulse_sound_index = NONE;
				}
			}
			else
			{
				if (!unit->unit.speech.finished)
				{
					ai_communication_finished(unit_index, unit->unit.speech.current.priority, unit->unit.speech.current.vocalization_type, false, NONE, &unit->unit.speech.current.ai);
					unit->unit.speech.finished = true;
				}

				if (unit->unit.speech.post_delay_timer > 0)
				{
					unit->unit.speech.post_delay_timer--;
				}

				if (!unit->unit.speech.post_delay_timer)
				{
					unit->unit.speech.ai_delay_timer = 0;
				}
			}
		}
	}

	if (!unit->unit.speech.ai_delay_timer && !unit->unit.speech.notified_ai)
	{
		ai_communication_notify(unit_index, unit->unit.speech.current.priority, unit->unit.speech.current.vocalization_type, &unit->unit.speech.current.ai);
		unit->unit.speech.notified_ai = true;
	}

	if (unit->unit.speech.current.priority > _unit_speech_none && !unit->unit.speech.sound_timer && !unit->unit.speech.post_delay_timer)
	{
		unit->unit.speech.current.priority = _unit_speech_none;
	}

	if (unit->unit.speech.current.priority == _unit_speech_none && unit->unit.speech.queued.priority > _unit_speech_none)
	{
		unit_speak(unit_index, _unit_play_speech_immediate_dequeue, &unit->unit.speech.queued);
	}
}

void unit_dialogue_determine_variant(long unit_index)
{
}

char const *unit_get_speech_priority_name(short priority)
{
	char const *name = "<error>";

	if (priority >= 0 && priority < NUMBER_OF_UNIT_SPEECH_PRIORITIES)
	{
		name = global_speech_priority_names[priority];
	}

	return name;
}

short unit_get_speech_priority_by_name(char const *name)
{
	short priority = _unit_speech_none;
	short speech_priority_index;

	for (speech_priority_index = 0; speech_priority_index < NUMBER_OF_UNIT_SPEECH_PRIORITIES; speech_priority_index++)
	{
		if (!strcmp(global_speech_priority_names[speech_priority_index], name))
		{
			priority = speech_priority_index;
			break;
		}
	}

	return priority;
}

char *unit_describe_speech(long unit_index, bool verbose, short buffer_length, char *buffer)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.speech.current.priority == _unit_speech_none)
	{
		_snprintf(buffer, buffer_length, "<none>");
	}
	else
	{
		char const *sound_name = "<none>";

		if (unit->unit.speech.current.sound_definition_index != NONE)
		{
			sound_name = tag_get_name(unit->unit.speech.current.sound_definition_index);
		}

		if (verbose)
		{
			short count = 2;
			char const *separator = sound_name;

			while (count > 0 && separator)
			{
				separator = strchr(separator, '\\');
				if (separator)
				{
					sound_name = ++separator;
				}
			}
		}
		else
		{
			char const *separator = strrchr(sound_name, '\\');

			if (separator)
			{
				sound_name = separator + 1;
			}
		}

		if (unit->unit.speech.current.vocalization_type == NONE)
		{
			_snprintf(buffer, buffer_length, "%s", sound_name);
		}
		else if (verbose)
		{
			_snprintf(buffer, buffer_length, "%s %s", dialogue_get_vocalization_name(unit->unit.speech.current.vocalization_type, false), sound_name);
		}
		else
		{
			_snprintf(buffer, buffer_length, "%s", dialogue_get_vocalization_name(unit->unit.speech.current.vocalization_type, false));
		}
	}

	return buffer;
}

/* ---------- private code */

static void unit_dialogue_setup(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *definition = unit_definition_get(unit->definition_index);
	long dialogue_index = NONE;

	if (dialogue_index == NONE)
	{
		dialogue_index = unit_find_dialogue_variant(definition, 0);
	}

	if (dialogue_index == NONE)
	{
		dialogue_index = unit_find_dialogue_variant(definition, NONE);
	}

	unit->unit.dialogue_index = dialogue_index;
}

static long unit_find_dialogue_variant(unit_definition *unit_definition, short variant_number)
{
	long dialogue_index = NONE;
	short available_indices[MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT];
	short available_count = 0;

	for (short variant_index = 0; variant_index < unit_definition->unit.dialogue_variants.count; variant_index++)
	{
		dialogue_variant_definition *variant = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.dialogue_variants, variant_index, struct dialogue_variant_definition);

		if (variant_number == NONE || variant->variant_number == variant_number)
		{
			available_indices[available_count++] = variant_index;
		}
	}

	if (available_count > 0)
	{
		short chosen_index = available_count == 1 ? available_indices[0] : available_indices[_random_range(get_global_random_seed_address(), THIS_FILE, 1047, 0, available_count)];
		dialogue_variant_definition *dialogue_variant = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.dialogue_variants, chosen_index, dialogue_variant_definition);

		dialogue_index = dialogue_variant->dialogue_variant.index;
	}

	return dialogue_index;
}

static void unit_lose_speech(long unit_index, short play_type, unit_speech_item *speech_item)
{
	match_assert(THIS_FILE, 1065, speech_item);

	if (ai_debug.print_lost_speech)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		char const *speech_name;

		if (speech_item->vocalization_type != NONE)
		{
			speech_name = dialogue_get_vocalization_name(speech_item->vocalization_type, false);
		}
		else if (speech_item->sound_definition_index != NONE)
		{
			char const *separator;

			speech_name = tag_get_name(speech_item->sound_definition_index);
			separator = strrchr(speech_name, '\\');
			if (separator)
			{
				speech_name = separator + 1;
			}
		}
		else
		{
			speech_name = "<unknown>";
		}

		console_printf("%s: lost %s speech %s", tag_name_strip_path(tag_get_name(unit_definition->object.model.index)), (play_type == _unit_play_speech_immediate) ? "waiting" : "queued", speech_name);
	}
}
