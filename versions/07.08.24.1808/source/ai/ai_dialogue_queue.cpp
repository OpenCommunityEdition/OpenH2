/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/event_handling.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sound/game_sound_deterministic.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_dialogue_queue.cpp"

static real const k_min_vocalization_interval = 0.2f;

enum
{
	k_object_dialogue_mask = _object_mask_unit | _object_mask_projectile | _object_mask_creature,
	k_vocalization_name_length = 128,
	k_render_queue_string_length = 200
};

/* ---------- prototypes */

static bool queue_add_record(team_dialogue_state *dialogue_state, long new_record_index);
static void queued_vocalization_push_back(s_vocalization_record *record, s_vocalization_record *queued);
static bool dialogue_still_desirable(ai_dialogue_definitions *dialogue_globals, long record_index, bool *still_notify);
static bool high_priority_record(long record_index);
static bool queue_remove_record(team_dialogue_state *dialogue_state, long record_index);
static void record_delete(long record_index);
static void multi_deletion_mark(team_dialogue_state *dialogue_state, long root_record_index);
void multi_deletion_remove_marked(team_dialogue_state *dialogue_state);
static void ai_dialogue_queue_flush(short team_index);

/* ---------- public code */

void ai_dialogue_initialize_queues(void)
{
	for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
	{
		team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];

		dialogue_state->first_record_index = NONE;
		dialogue_state->queued_records = 0;
		dialogue_state->obsess_unit_index = NONE;
	}
}

real ai_dialogue_queue_unit_vocalization_weight(long unit_index, short vocalization_index)
{
	real weight = 1.0f;
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();

	if (dialogue_globals != NULL)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		team_dialogue_state *dialogue_state = team_dialogue_state_get(unit->unit.team_index);
		long record_index = dialogue_state->first_record_index;
		long prev_record_index;
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
		long desired_start_time = game_time_get() + game_seconds_to_ticks_round(vocalization->pre_delay);
		prev_record_index = NONE;

		while (record_index != NONE)
		{
			s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

			if (record->start_time > desired_start_time)
			{
				break;
			}

			prev_record_index = record_index;
			record_index = record->next_record_index;
		}

		if (prev_record_index != NONE)
		{
			s_vocalization_record *prev_record = DATUM_GET(vocalization_record_data, prev_record_index, s_vocalization_record);

			if (prev_record->speaker_unit_index == unit_index)
			{
				weight = 0.5f;
			}
		}
	}

	return weight;
}

long ai_queue_dialogue(long unit_index, short vocalization_index, long sound_definition_index, long desired_start_time, long responding_to_record_index, ai_information_packet *ai_packet)
{
	long new_record_index = datum_new(vocalization_record_data);

	if (new_record_index != NONE)
	{
		ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, new_record_index, s_vocalization_record);
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 103, dialogue_globals)->vocalizations, vocalization_index, struct vocalization);
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
		bool exhausted_permutations = false;
		bool allowed = true;

		record->next_record_index = NONE;
		record->speaker_unit_index = unit_index;
		record->vocalization_index = vocalization_index;
		record->sound_definition_index = sound_definition_index;
		record->same_team_response = false;
		record->dialogue_team_index = dialogue_team_get(unit->unit.team_index);

		if (responding_to_record_index != NONE)
		{
			s_vocalization_record *responding_to_record = DATUM_GET(vocalization_record_data, responding_to_record_index, s_vocalization_record);

			record->same_team_response = responding_to_record->dialogue_team_index == record->dialogue_team_index;
		}

		record->started = false;
		record->notified = false;
		record->responding_to_record_index = responding_to_record_index;
		record->remove = false;
		record->priority = vocalization->priority;

		game_sound_deterministic_pick_permutation(sound_definition_index, &record->deterministic_permutation, &exhausted_permutations);

		if (exhausted_permutations)
		{
			unsigned long permutation_state = 0;

			game_sound_deterministic_reset_timer(sound_definition_index, vocalization->sound_disallowed_delay * 60.0f);

			short permutation_count = game_sound_deterministic_get_permutation_state(sound_definition_index, &permutation_state);

			if (TEST_MASK(~permutation_state, FLAG_RANGE(0, permutation_count - 1)) && vocalization->priority < _dialogue_priority_act)
			{
				permutation_state = 0;
				game_sound_deterministic_set_permutation_state(sound_definition_index, permutation_state);
				allowed = false;
			}
		}

		if (allowed)
		{
			record->creation_time = desired_start_time + game_seconds_to_ticks_round(vocalization->pre_delay);
			record->start_time = record->creation_time;
			record->notification_delay = (short)game_seconds_to_ticks_round(vocalization->notification_delay);
			record->post_delay = (short)game_seconds_to_ticks_round(vocalization->post_delay);
			record->allowable_queue_delay = (short)game_seconds_to_ticks_round(vocalization->allowable_queue_delay);
			record->duration = (short)(unit_dialogue_get_speech_duration(record->priority, record->sound_definition_index, &record->deterministic_permutation) + record->post_delay);
			record->ai_packet = *ai_packet;

			if (responding_to_record_index != NONE && !record->same_team_response)
			{
				record->allowable_queue_delay = (short)game_seconds_to_ticks_round(0.25f);
			}

			record->variant_designator = unit_get_dialogue_variant(unit_index);

			team_dialogue_state *dialogue_state = team_dialogue_state_get(unit->unit.team_index);

			allowed = queue_add_record(dialogue_state, new_record_index);
		}

		if (!allowed)
		{
			datum_delete(vocalization_record_data, new_record_index);
			new_record_index = NONE;
		}
	}

	return new_record_index;
}

void ai_dialogue_queue_update(void)
{
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();
	long current_time = game_time_get();

	for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
	{
		team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];
		long record_index = dialogue_state->first_record_index;

		while (record_index != NONE)
		{
			s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

			if (!record->remove)
			{
				if (record->start_time < current_time)
				{
					if (!record->started)
					{
						struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 529, dialogue_globals)->vocalizations, record->vocalization_index, struct vocalization);
						bool still_notify = false;

						if (dialogue_still_desirable(dialogue_globals, record_index, &still_notify))
						{
							if (unit_test_speech(record->speaker_unit_index, record->priority, NONE, NULL, NULL))
							{
								unit_speech_item speech;

								speech.priority = vocalization->priority;
								speech.vocalization_index = record->vocalization_index;
								speech.sound_definition_index = record->sound_definition_index;
								speech.ai_notification_delay = record->notification_delay;
								speech.pause_time = record->post_delay;
								speech.vocalization_record_index = record_index;
								speech.ai = record->ai_packet;
								speech.deterministic_permutation = record->deterministic_permutation;

								unit_speak(record->speaker_unit_index, &speech);

								record->started = true;
							}
						}
						else
						{
							if (still_notify)
							{
								ai_dialogue_notify(record->speaker_unit_index, record->priority, NONE, NONE, &record->ai_packet);
							}

							multi_deletion_mark(dialogue_state, record_index);
						}
					}
				}
				else
				{
					break;
				}
			}

			record_index = record->next_record_index;
		}

		multi_deletion_remove_marked(dialogue_state);
	}
}

void ai_dialogue_queue_vocalization_notify(long unit_index, long record_index, ai_information_packet *ai_information)
{
	if (record_index != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

		record->notified = true;
	}
}

void ai_dialogue_queue_vocalization_finished(long unit_index, long record_index)
{
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

	if (record_index != NONE)
	{
		team_dialogue_state *dialogue_state = team_dialogue_state_get(unit->unit.team_index);

		if (queue_remove_record(dialogue_state, record_index))
		{
			record_delete(record_index);
		}
	}
}

void multi_deletion_remove_marked(team_dialogue_state *dialogue_state)
{
	long *prev_ref = &dialogue_state->first_record_index;

	while (*prev_ref != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, *prev_ref, s_vocalization_record);

		if (record->remove)
		{
			long next_record_index = record->next_record_index;

			record_delete(*prev_ref);

			*prev_ref = next_record_index;
			dialogue_state->queued_records--;
		}
		else
		{
			prev_ref = &record->next_record_index;
		}
	}
}

void ai_dialogue_queue_vocalization_interrupted(long unit_index, long record_index)
{
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

	if (record_index != NONE)
	{
		team_dialogue_state *dialogue_state = team_dialogue_state_get(unit->unit.team_index);
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

		if (!record->notified)
		{
			if (high_priority_record(record_index))
			{
				ai_dialogue_notify(record->speaker_unit_index, record->priority, NONE, NONE, &record->ai_packet);
			}

			multi_deletion_mark(dialogue_state, record_index);
		}
		else
		{
			record->remove = true;
		}

		multi_deletion_remove_marked(dialogue_state);
	}
}

void ai_dialogue_queue_handle_unit_death(long unit_index)
{
	unit_datum *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
	team_dialogue_state *dialogue_state = team_dialogue_state_get(unit->unit.team_index);
	long record_index = dialogue_state->first_record_index;

	while (record_index != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);
		long next_record_index = record->next_record_index;

		if (record->speaker_unit_index == unit_index)
		{
			if (queue_remove_record(dialogue_state, record_index))
			{
				record_delete(record_index);
			}
		}

		record_index = next_record_index;
	}
}

void ai_dialogue_queue_handle_object_deleted(long object_deleted_index)
{
	if (TEST_BIT(k_object_dialogue_mask, object_get_type(object_deleted_index)))
	{
		for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
		{
			team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];
			long record_index = dialogue_state->first_record_index;

			while (record_index != NONE)
			{
				s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);
				long next_record_index = record->next_record_index;

				if (record->speaker_unit_index == object_deleted_index || record->ai_packet.listener_object_index == object_deleted_index)
				{
					if (queue_remove_record(dialogue_state, record_index))
					{
						record_delete(record_index);
					}
				}

				record_index = next_record_index;
			}
		}
	}
}

void ai_dialogue_queue_obsess(long unit_index)
{
	bool obsess = game_is_lost();

	for (short team_index = 0; team_index < k_dialogue_team_count; team_index++)
	{
		ai_dialogue_queue_flush(team_index);

		team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];

		if (obsess)
		{
			dialogue_state->obsess_unit_index = unit_index;
		}
	}
}

void ai_dialogue_render_queue(void)
{
	real_rectangle2d bounds = render.projection.projection_bounds;
	real_point3d position;
	real_vector3d offset;
	char name[k_render_queue_string_length];

	bounds.x0 *= 0.9f;
	bounds.x1 *= 0.9f;
	bounds.y0 *= 0.9f;
	bounds.y1 *= 0.9f;

	set_real_point3d(&position, bounds.x0, bounds.y1, -1.0f);
	set_real_vector3d(&offset, 0.0f, 0.08f * bounds.x0, 0.0f);
	matrix4x3_transform_point(&render.projection.view_to_world, &position, &position);
	matrix4x3_transform_vector(&render.projection.view_to_world, &offset, &offset);

	short team_index = (short)PIN(ai_debug.render_dialogue_queue_team, 0, k_dialogue_team_count - 1);
	team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];
	long record_index = dialogue_state->first_record_index;

	while (record_index != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);
		long permutation_index = record->deterministic_permutation.permutation_index;
		char vocalization_name[k_vocalization_name_length];
		real_argb_color const *color;

		vocalization_get_name(record->vocalization_index, vocalization_name, sizeof(vocalization_name));
		csnzprintf(
			name,
			sizeof(name),
			"%d  %d: %s   (%s %i)",
			record->creation_time,
			record->start_time,
			vocalization_get_line(record->vocalization_index),
			vocalization_name,
			permutation_index);

		if (record->notified)
		{
			match_assert(THIS_FILE, 843, record->started);
			color = global_real_argb_green;
		}
		else if (record->started)
		{
			color = global_real_argb_yellow;
		}
		else
		{
			color = global_real_argb_red;
		}

		render_debug_string_at_point(&position, name, color);
		point_from_line3d(&position, &offset, 1.0f, &position);

		record_index = record->next_record_index;
	}
}

/* ---------- private code */

static bool queue_add_record(team_dialogue_state *dialogue_state, long new_record_index)
{
	s_vocalization_record *record = DATUM_GET(vocalization_record_data, new_record_index, s_vocalization_record);
	bool result = false;
	bool allowed = true;

	if (dialogue_state->obsess_unit_index != NONE)
	{
		allowed = false;

		if (record->speaker_unit_index == dialogue_state->obsess_unit_index
			|| record->ai_packet.listener_object_index == dialogue_state->obsess_unit_index)
		{
			allowed = true;
		}
	}

	if (allowed)
	{
		s_vocalization_record *current_record;
		long record_index = dialogue_state->first_record_index;
		long prev_record_index = NONE;
		long next_record_index = NONE;

		while (record_index != NONE)
		{
			current_record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

			queued_vocalization_push_back(record, current_record);

			if (record->start_time <= current_record->start_time)
			{
				next_record_index = record_index;
				break;
			}

			prev_record_index = record_index;
			record_index = current_record->next_record_index;
		}

		bool pass = false;

		if (record->start_time - record->creation_time <= record->allowable_queue_delay)
		{
			if (record->same_team_response
				&& record->responding_to_record_index != NONE
				&& record->responding_to_record_index != prev_record_index)
			{
				pass = false;
			}
			else
			{
				pass = true;
			}
		}
		else
		{
			pass = false;
		}

		if (pass)
		{
			s_vocalization_record *prev_record = (prev_record_index != NONE)
				? DATUM_GET(vocalization_record_data, prev_record_index, s_vocalization_record)
				: NULL;
			s_vocalization_record *next_record = (next_record_index != NONE)
				? DATUM_GET(vocalization_record_data, next_record_index, s_vocalization_record)
				: NULL;

			if (prev_record != NULL)
			{
				prev_record->next_record_index = new_record_index;
			}
			else
			{
				dialogue_state->first_record_index = new_record_index;
			}

			record->next_record_index = next_record_index;
			dialogue_state->queued_records++;

			if (next_record_index != NONE)
			{
				prev_record = DATUM_GET(vocalization_record_data, new_record_index, s_vocalization_record);

				long *next_ref = &prev_record->next_record_index;

				while (next_record_index != NONE)
				{
					next_record = DATUM_GET(vocalization_record_data, next_record_index, s_vocalization_record);

					next_record->start_time = _tmpl_FLOOR(next_record->start_time, prev_record->start_time + game_seconds_to_ticks_round(k_min_vocalization_interval));

					queued_vocalization_push_back(next_record, prev_record);

					if (next_record->remove)
					{
						/* already marked for removal */
					}
					else if (next_record->start_time - next_record->creation_time > next_record->allowable_queue_delay
						|| (next_record->same_team_response
							&& next_record->responding_to_record_index != NONE
							&& next_record->responding_to_record_index != prev_record_index))
					{
						multi_deletion_mark(dialogue_state, next_record_index);
					}
					else
					{
						prev_record = next_record;
						prev_record_index = next_record_index;
					}

					next_record_index = next_record->next_record_index;
				}
			}

			result = true;
		}
	}

	multi_deletion_remove_marked(dialogue_state);

	return result;
}

static void queued_vocalization_push_back(s_vocalization_record *record, s_vocalization_record *queued)
{
	ai_dialogue_definitions *dialogue_globals = ai_dialogue_globals_get();

	if (record->start_time >= queued->start_time && record->start_time < queued->start_time + queued->duration)
	{
		bool subsequent = false;
		bool simultaneous = abs(record->start_time - queued->start_time) < 3;
		match_assert(THIS_FILE, 198, dialogue_globals);
		struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, record->vocalization_index, struct vocalization);

		if (queued->started
			&& queued->speaker_unit_index == record->speaker_unit_index
			&& record->priority < _dialogue_priority_react)
		{
			subsequent = true;
		}
		else if (vocalization->overlap_priority >= queued->priority)
		{
			subsequent = false;
		}
		else if (!queued->started
			&& record->priority > queued->priority
			&& simultaneous)
		{
			subsequent = false;
		}
		else if (!queued->started
			&& record->priority == queued->priority
			&& simultaneous
			&& record->responding_to_record_index != NONE
			&& queued->responding_to_record_index == NONE)
		{
			subsequent = false;
		}
		else
		{
			subsequent = true;
		}

		if (subsequent)
		{
			record->start_time = queued->start_time + queued->duration + game_seconds_to_ticks_round(k_min_vocalization_interval);
		}
	}
}

static bool dialogue_still_desirable(ai_dialogue_definitions *dialogue_globals, long record_index, bool *still_notify)
{
	bool result = false;
	long current_time = game_time_get();
	s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);
	struct vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 443, dialogue_globals)->vocalizations, record->vocalization_index, struct vocalization);

	if (still_notify != NULL)
	{
		*still_notify = false;
	}

	if (!ai_globals_dialogue_enabled())
	{
		result = false;
	}
	else if (current_time - record->creation_time <= game_seconds_to_ticks_round(match_assert_return(THIS_FILE, 451, vocalization)->allowable_queue_delay))
	{
		result = true;

		unit_datum *unit = (unit_datum *)object_get_and_verify_type(record->speaker_unit_index, _object_mask_unit);

		if (unit->object.damage_flags.test(_object_dead_bit))
		{
			result = false;
		}
		else if (unit->unit.actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);

			if (actor->state.combat_status > vocalization->max_combat_status)
			{
				result = false;
			}
			else if (current_time - actor->meta.spawn_time < game_seconds_integer_to_ticks(3))
			{
				result = false;
			}
			else if (record->ai_packet.dialogue_index >= 0 &&
				record->ai_packet.dialogue_index < k_dialogue_type_count &&
				record->ai_packet.listener_object_index != NONE)
			{
				switch (record->ai_packet.dialogue_index)
				{
				case _dialogue_curse:
				case _dialogue_threaten:
				case _dialogue_strike:
				case _dialogue_gloat:
				case _dialogue_betray:
				case _dialogue_forgive:
				case _dialogue_reanimate:
					{
						object_datum *listener_object = (object_datum *)object_try_and_get_and_verify_type(record->ai_packet.listener_object_index, _object_mask_all);

						if (listener_object == NULL || listener_object->object.damage_flags.test(_object_dead_bit))
						{
							result = false;
						}
					}
					break;
				}
			}
		}
	}

	if (!result && still_notify != NULL)
	{
		*still_notify = high_priority_record(record_index);
	}

	return result;
}

static bool high_priority_record(long record_index)
{
	s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);
	bool high = false;

	if (record->ai_packet.information_data.information_type != _ai_information_none)
	{
		high = true;
	}

	return high;
}

static bool queue_remove_record(team_dialogue_state *dialogue_state, long record_index)
{
	bool result = false;

	long *temp_record_index = &dialogue_state->first_record_index;

	while (*temp_record_index != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, *temp_record_index, s_vocalization_record);

		if (*temp_record_index == record_index)
		{
			*temp_record_index = record->next_record_index;
			result = true;
			break;
		}

		temp_record_index = &record->next_record_index;
	}

	if (result)
	{
		dialogue_state->queued_records--;
		match_assert(THIS_FILE, 398, dialogue_state->queued_records >= 0);
	}

	return result;
}

static void record_delete(long record_index)
{
	s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

	if (record->speaker_unit_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(record->speaker_unit_index, _object_mask_unit);
		s_unit_speech *speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(record->speaker_unit_index, unit, &unit->unit.speech_storage);

		if (speech->current.vocalization_record_index == record_index)
		{
			speech->current.vocalization_record_index = NONE;
		}
	}

	datum_delete(vocalization_record_data, record_index);
}

static void multi_deletion_mark(team_dialogue_state *dialogue_state, long root_record_index)
{
	s_vocalization_record *root_record = DATUM_GET(vocalization_record_data, root_record_index, s_vocalization_record);
	long record_index = root_record->next_record_index;

	root_record->remove = true;

	while (record_index != NONE)
	{
		s_vocalization_record *queued = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

		if (queued->responding_to_record_index != NONE)
		{
			s_vocalization_record *original = (s_vocalization_record *)datum_try_and_get(vocalization_record_data, queued->responding_to_record_index);

			if (original != NULL && original->remove)
			{
				queued->remove = true;
			}
		}

		record_index = queued->next_record_index;
	}
}

static void ai_dialogue_queue_flush(short team_index)
{
	team_dialogue_state *dialogue_state = &g_team_dialogue_state[team_index];
	long record_index = dialogue_state->first_record_index;

	while (record_index != NONE)
	{
		s_vocalization_record *record = DATUM_GET(vocalization_record_data, record_index, s_vocalization_record);

		record->remove = true;
		record_index = record->next_record_index;
	}

	multi_deletion_remove_marked(dialogue_state);
}
