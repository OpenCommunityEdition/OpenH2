/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/runtime_state.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_effect_definitions.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_identifier_generator.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_effect_manager.cpp"

enum
{
	k_maximum_sound_effects = 16
};

enum e_sound_effect_source_type
{
	_sound_effect_source_manual = 0,
	_sound_effect_source_impulse,
	_sound_effect_source_looping,
	k_number_of_sound_effect_source_types
};

/* s_sound_effect_datum.flags */
enum
{
	_sound_effect_finished_bit = 0,
	_sound_effect_stop_abnormally_bit,
	_sound_effect_use_alternate_bit,
	_sound_effect_stop_tracking_bit,
	_sound_effect_source_stopped_bit,
	k_number_of_sound_effect_flags
};

enum e_sound_effect_refresh_state
{
	_sound_effect_refresh_start = 0,
	_sound_effect_refresh_update,
	_sound_effect_refresh_stop,
	k_number_of_sound_effect_refresh_states
};

/* ---------- macros */

#define sound_effect_get(index) (DATUM_GET(g_sound_effect_data, index, s_sound_effect_datum))

/* ---------- types */

struct s_sound_effect_datum
{
	bool finished() const
	{
		return TEST_BIT(flags, _sound_effect_finished_bit);
	}

	bool stopping_abnormally() const
	{
		return TEST_BIT(flags, _sound_effect_stop_abnormally_bit);
	}

	bool source_stopped() const
	{
		return TEST_BIT(flags, _sound_effect_source_stopped_bit);
	}

	long get_identifier(long sound_effect_index) const
	{
		return source_type == _sound_effect_source_manual ?
			create_sound_identifier(sound_effect_index, _sound_identifier_output_effect) :
			source_sound_identifier;
	}

	short identifier;
	byte flip_flop;
	c_enum<e_sound_effect_source_type, char, _sound_effect_source_manual, k_number_of_sound_effect_source_types> source_type;
	word flags;
	word playback_flags;
	long playback_controller_index;
	union
	{
		long source_sound_identifier;
		real scale;
	};
	s_sound_effect_definition const *sound_effect_definition;
};

/* Kept at the end of the track data of the sound that has the effect. */
struct s_sound_effect_track_data
{
	long sound_effect_index;
	s_sound_tracker const *original_tracker;
};

/* ---------- prototypes */

static bool sound_effect_track_and_update_internal(long sound_effect_index);
static void sound_effect_stop_internal(long sound_effect_index);
static void sound_effect_update_components_internal(long sound_effect_index, e_sound_effect_refresh_state effect_refresh_state);
static bool sound_effect_track_component_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source);
static bool sound_effect_track_origin_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source);
static void sound_effect_notify_origin_in_channel(long source_identifier, long definition_index, long sound_datum_index, void *update_data);
static void sound_effect_notify_origin_sound(long source_identifier, void const *update_data, long sound_definition_index, long pitch_range_index, s_sound_permutation const *playing_permutation, real estimated_seconds_playing);
static bool sound_effect_update_origin_sound_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters);
static void sound_effect_on_origin_sound_stop(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason);
static void sound_effect_on_origin_sound_scripted_stop(long source_identifier, long sound_datum_index);
static void sound_effect_get_source(long sound_effect_index, s_sound_source *source);
static void sound_effect_set_track_data(long sound_effect_index, s_sound_impulse_definition *impulse_definition);
static long sound_effect_new(s_sound_effect_definition const *sound_effect_definition);
static void sound_effect_delete(long sound_effect_index);
static s_sound_effect_track_data *sound_effect_get_track_data(void *sound_datum_track_data);
static s_sound_effect_track_data const *sound_effect_get_track_data_const(void const *sound_datum_track_data);
static bool sound_playback_has_sound_effect_components(long definition_index, long playback_designator, s_sound_effect_definition const **out_sound_effect_definition);

/* ---------- globals */

s_data_array *g_sound_effect_data;

static s_sound_tracker const g_sound_effect_origin_tracker =
{
	sound_effect_track_origin_sound,
	sound_effect_notify_origin_in_channel,
	sound_effect_notify_origin_sound,
	sound_effect_update_origin_sound_output_properties,
	sound_effect_on_origin_sound_stop,
	sound_effect_on_origin_sound_scripted_stop,
	NULL,
	NULL
};

static s_sound_tracker const g_sound_effect_component_tracker =
{
	sound_effect_track_component_sound,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL
};

static e_looping_sound_refresh_state const k_effect_to_loop_refresh_map[k_number_of_sound_effect_refresh_states] =
{
	_looping_sound_refresh_start,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop
};

static e_looping_sound_refresh_state const k_game_loop_to_loop_refresh_map[k_number_of_game_looping_sound_states] =
{
	_looping_sound_refresh_start,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop,
	_looping_sound_refresh_stop
};

/* ---------- public code */

void sound_effect_manager_refresh_from_loop(long loop_definition_index, long looping_sound_index, long controller_identifier, unsigned long playback_flags, e_looping_sound_refresh_state refresh_state)
{
}

void sound_effect_manager_loop_stopped(long loop_definition_index, long looping_sound_index, long controller_identifier)
{
}

void sound_effect_manager_loop_inaudible(long loop_definition_index, long looping_sound_index, long controller_identifier)
{
}

long sound_effect_manager_create_impulse(long sound_definition_index, s_sound_impulse_definition *in_out_impulse_definition)
{
	long new_sound_index = NONE;
	long new_sound_effect_index = NONE;
	long playback_designator = TEST_BIT(in_out_impulse_definition->valid_flags, _sound_impulse_playback_designator_valid_bit) ? in_out_impulse_definition->playback_designator : NONE;

	{
		s_sound_effect_definition const *sound_effect_definition = NULL;

		if (sound_playback_has_sound_effect_components(sound_definition_index, playback_designator, &sound_effect_definition))
		{
			new_sound_effect_index = sound_effect_new(sound_effect_definition);
		}
	}

	if (new_sound_effect_index != NONE)
	{
		s_platform_sound_playback_definition const *playback = game_sound_get_platform_playback_definition(sound_definition_index, playback_designator);

		if (playback != NULL && playback->flags.test(_platform_sound_playback_radio_hack_bit))
		{
			in_out_impulse_definition->source.flags.set(_sound_source_radioize_hack_bit, true);
		}

		sound_effect_set_track_data(new_sound_effect_index, in_out_impulse_definition);
		new_sound_index = sound_impulse_new(sound_definition_index, in_out_impulse_definition, NULL);

		if (new_sound_index != NONE)
		{
			s_sound_effect_datum *sound_effect = sound_effect_get(new_sound_effect_index);

			sound_effect->source_type = _sound_effect_source_impulse;
			sound_effect->source_sound_identifier = new_sound_index;
			sound_effect->playback_flags = (word)in_out_impulse_definition->sound_playback_flags;
			sound_effect_update_components_internal(new_sound_effect_index, _sound_effect_refresh_start);
		}
		else
		{
			sound_effect_delete(new_sound_effect_index);
		}
	}
	else
	{
		new_sound_index = sound_impulse_new(sound_definition_index, in_out_impulse_definition, NULL);
	}

	return new_sound_index;
}

long sound_effect_manager_create_manual(long playback_designator, real scale, unsigned long playback_flags)
{
	long sound_effect_index = NONE;
	s_sound_effect_definition const *sound_effect_definition = NULL;

	if (sound_playback_has_sound_effect_components(NONE, playback_designator, &sound_effect_definition))
	{
		sound_effect_index = sound_effect_new(sound_effect_definition);

		if (sound_effect_index != NONE)
		{
			s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

			sound_effect->source_type = _sound_effect_source_manual;
			sound_effect_manager_set_scale_manual(sound_effect_index, scale);
			sound_effect->playback_flags = (word)playback_flags;
			sound_effect_update_components_internal(sound_effect_index, _sound_effect_refresh_start);
		}
	}

	return sound_effect_index;
}

void sound_effect_manager_set_scale_manual(long sound_effect_index, real scale)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 369, sound_effect->source_type==_sound_effect_source_manual);

	sound_effect->scale = scale;
}

void sound_effect_manager_stop_manual(long sound_effect_index)
{
	sound_effect_stop_internal(sound_effect_index);
}

void sound_effects_update(void)
{
	c_data_iterator<s_sound_effect_datum> sound_effect_iterator;

	sound_effect_iterator.begin(g_sound_effect_data);
	while (sound_effect_iterator.next())
	{
		long sound_effect_index = sound_effect_iterator.get_index();
		s_sound_effect_datum const *sound_effect = sound_effect_iterator.get_datum();

		if (sound_effect->finished())
		{
			sound_effect_delete(sound_effect_index);
		}
		else if (sound_effect_track_and_update_internal(sound_effect_index))
		{
			sound_effect_update_components_internal(sound_effect_index, _sound_effect_refresh_update);
		}
	}
}

bool sound_effect_manager_initialize(void)
{
	match_assert(THIS_FILE, 407, !g_sound_effect_data);

	g_sound_effect_data = runtime_state_data_new("sounds effects", k_maximum_sound_effects, sizeof(s_sound_effect_datum));
	if (g_sound_effect_data != NULL)
	{
		data_make_valid(g_sound_effect_data);
	}

	return g_sound_effect_data != NULL;
}

void sound_effect_manager_dispose_from_old_map(void)
{
	if (g_sound_effect_data != NULL)
	{
		match_assert(THIS_FILE, 422, g_sound_effect_data->actual_count==0);
	}
}

void sound_effect_manager_dispose(void)
{
	if (g_sound_effect_data != NULL)
	{
		g_sound_effect_data = NULL;
	}
}

void sound_effect_manager_stop_all(void)
{
	c_data_iterator<s_sound_effect_datum> sound_effect_iterator;

	sound_effect_iterator.begin(g_sound_effect_data);
	while (sound_effect_iterator.next())
	{
		sound_effect_delete(sound_effect_iterator.get_index());
	}
}

/* ---------- private code */

static bool sound_effect_track_and_update_internal(long sound_effect_index)
{
	bool update_components = false;
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 459, !sound_effect->finished());

	switch (sound_effect->source_type)
	{
	case _sound_effect_source_impulse:
		if (!TEST_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit) && !TEST_BIT(sound_effect->flags, _sound_effect_source_stopped_bit))
		{
			match_assert(THIS_FILE, 467, sound_effect->get_identifier(sound_effect_index)!=NONE);

			sound_datum *source_sound = sound_get(sound_effect->source_sound_identifier);
			s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data(source_sound->track_data);
			c_sound_datum_flags fake_sound_datum_flags;

			update_components = sound_track_and_update(sound_effect->source_sound_identifier, effect_track_data->original_tracker, &fake_sound_datum_flags);

			if (fake_sound_datum_flags.test(_sound_stop_tracking_bit))
			{
				SET_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit, true);
			}
		}
		else
		{
			update_components = true;
		}
		break;

	case _sound_effect_source_looping:
		match_assert(THIS_FILE, 489, sound_effect->get_identifier(sound_effect_index)!=NONE);
		update_components = false;
		break;

	case _sound_effect_source_manual:
		update_components = !TEST_BIT(sound_effect->flags, _sound_effect_source_stopped_bit);
		break;

	default:
		match_vwarn(THIS_FILE, 498, false, NULL);
		break;
	}

	return update_components;
}

static void sound_effect_stop_internal(long sound_effect_index)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	SET_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit, true);
	SET_BIT(sound_effect->flags, _sound_effect_source_stopped_bit, true);
	sound_effect_update_components_internal(sound_effect_index, _sound_effect_refresh_stop);
	SET_BIT(sound_effect->flags, _sound_effect_finished_bit, true);
}

static void sound_effect_update_components_internal(long sound_effect_index, e_sound_effect_refresh_state effect_refresh_state)
{
	s_sound_effect_datum const *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 521, !TEST_BIT(sound_effect->flags, _sound_effect_finished_bit));

	c_sound_playback_controller const *controller = sound_playback_controller_get(sound_effect->playback_controller_index);
	long controller_identifier = controller->get_identifier();
	s_sound_source effect_source;
	s_game_looping_sound_parameters loop_parameters;

	effect_source.cylinder_height = 0.0f;
	sound_effect_get_source(sound_effect_index, &effect_source);

	if (sound_effect->source_type == _sound_effect_source_looping)
	{
		game_looping_sound_get_parameters(sound_effect->get_identifier(sound_effect_index), &loop_parameters);
	}

	match_assert(THIS_FILE, 537, IN_RANGE(effect_refresh_state, 0, k_number_of_sound_effect_refresh_states-1));

	s_sound_effect_definition const *sound_effect_definition = sound_effect->sound_effect_definition;

	for (long component_index = 0; component_index < sound_effect_definition->component_sounds.count; component_index++)
	{
		s_sound_effect_component_definition const *component = TAG_BLOCK_GET_ELEMENT(&sound_effect_definition->component_sounds, component_index, s_sound_effect_component_definition const);

		if (component->sound.index != NONE)
		{
			switch (component->sound.group_tag)
			{
			case LOOPING_SOUND_DEFINITION_TAG:
			{
				looping_sound_definition const *loop_definition = (looping_sound_definition const *)tag_get(LOOPING_SOUND_DEFINITION_TAG, component->sound.index);

				match_assert(THIS_FILE, 552, loop_definition);

				bool use_source_loop_parameters = TEST_BIT(component->flags, _sound_effect_component_transition_with_origin_looping_sound_bit) && sound_effect->source_type == _sound_effect_source_looping;

				if (use_source_loop_parameters)
				{
					match_assert(THIS_FILE, 560, IN_RANGE(loop_parameters.loop_state, 0, k_number_of_game_looping_sound_states-1));
				}
				else
				{
					match_assert(THIS_FILE, 564, IN_RANGE(effect_refresh_state, 0, k_number_of_sound_effect_refresh_states-1));
				}

				e_looping_sound_refresh_state loop_refresh_state = use_source_loop_parameters ?
					k_game_loop_to_loop_refresh_map[loop_parameters.loop_state] :
					k_effect_to_loop_refresh_map[effect_refresh_state];
				bool use_alternate = use_source_loop_parameters ?
					loop_parameters.use_alternate :
					TEST_BIT(component->flags, _sound_effect_component_play_as_alternate_bit) ||
						(sound_effect->source_stopped() && sound_effect->stopping_abnormally() && TEST_BIT(component->flags, _sound_effect_component_treat_abnormal_termination_as_alternate_bit));
				unsigned long playback_flags = sound_effect->playback_flags;

				if (TEST_BIT(loop_definition->flags, _looping_sound_always_spatialized_bit))
				{
					SET_BIT(playback_flags, _sound_playback_first_person_bit, false);
				}

				if (TEST_BIT(loop_definition->flags, _looping_sound_fake_spatialized_bit))
				{
					SET_BIT(playback_flags, _sound_playback_3d_bit, false);
				}

				unsigned long loop_flags = 0;

				SET_BIT(loop_flags, _looping_sound_use_alternate_bit, use_alternate);
				SET_BIT(loop_flags, _looping_sound_play_to_completion_bit, effect_refresh_state == _sound_effect_refresh_stop);

				s_sound_source effect_loop_source = effect_source;

				effect_loop_source.gain_db += component->gain_db;
				sound_refresh_looping(component->sound.index, playback_flags, sound_effect->get_identifier(sound_effect_index), controller_identifier, &effect_loop_source, loop_refresh_state, loop_flags, 0.0f);
				break;
			}

			case SOUND_DEFINITION_TAG:
				if ((effect_refresh_state == _sound_effect_refresh_start && !TEST_BIT(component->flags, _sound_effect_component_dont_play_at_start_bit)) ||
					(effect_refresh_state == _sound_effect_refresh_stop && TEST_BIT(component->flags, _sound_effect_component_play_on_stop_bit)))
				{
					long definition_index = component->sound.index;
					s_sound_impulse_definition component_impulse_definition;

					component_impulse_definition.valid_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit) | FLAG(_sound_impulse_controller_valid_bit);
					component_impulse_definition.sound_playback_flags = sound_effect->playback_flags;
					component_impulse_definition.source = effect_source;

					if (effect_refresh_state != _sound_effect_refresh_stop)
					{
						component_impulse_definition.controller_identifier = controller_identifier;
						SET_BIT(component_impulse_definition.valid_flags, _sound_impulse_tracking_valid_bit, true);
						component_impulse_definition.sound_tracker = &g_sound_effect_component_tracker;
						csmemset(component_impulse_definition.track_data, 0, sizeof(component_impulse_definition.track_data));
						component_impulse_definition.track_data_size = MAXIMUM_SOUND_CALLBACK_DATA;

						s_sound_effect_track_data *track_data = sound_effect_get_track_data(component_impulse_definition.track_data);

						track_data->sound_effect_index = sound_effect_index;
					}

					component_impulse_definition.additional_gain_db = component->gain_db;
					SET_BIT(component_impulse_definition.valid_flags, _sound_impulse_additional_gain_valid_bit, true);
					sound_impulse_new(definition_index, &component_impulse_definition, NULL);
				}
				break;
			}
		}
	}
}

static bool sound_effect_track_component_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(track_data);
	s_sound_effect_datum const *sound_effect = (s_sound_effect_datum const *)datum_try_and_get(g_sound_effect_data, effect_track_data->sound_effect_index);
	bool continue_playing = sound_effect != NULL && !sound_effect->finished();

	if (continue_playing && sound_effect != NULL && !sound_effect->source_stopped())
	{
		sound_effect_get_source(effect_track_data->sound_effect_index, source);
	}

	return continue_playing;
}

static bool sound_effect_track_origin_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(track_data);
	s_sound_effect_datum const *sound_effect = sound_effect_get(effect_track_data->sound_effect_index);

	bool continue_playing = !sound_effect->source_stopped();

	if (continue_playing)
	{
		sound_effect_get_source(effect_track_data->sound_effect_index, source);
	}

	return continue_playing;
}

static void sound_effect_notify_origin_in_channel(long source_identifier, long definition_index, long sound_datum_index, void *update_data)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->notify_channel_proc != NULL)
	{
		effect_track_data->original_tracker->notify_channel_proc(source_identifier, definition_index, sound_datum_index, update_data);
	}
}

static void sound_effect_notify_origin_sound(long source_identifier, void const *update_data, long sound_definition_index, long pitch_range_index, s_sound_permutation const *playing_permutation, real estimated_seconds_playing)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->notify_proc != NULL)
	{
		effect_track_data->original_tracker->notify_proc(source_identifier, update_data, sound_definition_index, pitch_range_index, playing_permutation, estimated_seconds_playing);
	}
}

static bool sound_effect_update_origin_sound_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters)
{
	bool updated = false;
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->update_output_proc != NULL)
	{
		updated = effect_track_data->original_tracker->update_output_proc(source_identifier, definition_index, update_data, output_parameters);
	}

	return updated;
}

static void sound_effect_on_origin_sound_stop(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason)
{
	if (reason != _sound_stopped_all)
	{
		sound_datum const *sound = sound_get(sound_datum_index);
		s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(sound->track_data);
		s_sound_effect_datum *sound_effect = sound_effect_get(effect_track_data->sound_effect_index);

		match_assert(THIS_FILE, 776, sound_effect->source_type==_sound_effect_source_impulse);
		match_assert(THIS_FILE, 777, sound_effect->get_identifier(effect_track_data->sound_effect_index)==sound_datum_index);

		if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->on_stop_proc != NULL)
		{
			effect_track_data->original_tracker->on_stop_proc(source_identifier, sound_datum_index, reason);
		}

		SET_BIT(sound_effect->flags, _sound_effect_stop_abnormally_bit, reason != _sound_stopped_ended);

		sound_effect_stop_internal(effect_track_data->sound_effect_index);
	}
}

static void sound_effect_on_origin_sound_scripted_stop(long source_identifier, long sound_datum_index)
{
	sound_effect_on_origin_sound_stop(source_identifier, sound_datum_index, _sound_stopped_scripting);

	sound_datum *sound = sound_get(sound_datum_index);
	s_sound_effect_track_data *effect_track_data = sound_effect_get_track_data(sound->track_data);

	sound->tracker = effect_track_data->original_tracker;
	csmemset(effect_track_data, 0, sizeof(s_sound_effect_track_data));
}

static void sound_effect_get_source(long sound_effect_index, s_sound_source *source)
{
	s_sound_effect_datum const *sound_effect = sound_effect_get(sound_effect_index);

	switch (sound_effect->source_type)
	{
	case _sound_effect_source_impulse:
	{
		sound_datum const *source_sound = sound_get(sound_effect->get_identifier(sound_effect_index));

		if (source != &source_sound->source)
		{
			*source = source_sound->source;

			if (source->flags.test(_sound_source_radioize_hack_bit))
			{
				source->override_minimum_distance = sound_source_get_minimum_distance(&source_sound->source, source_sound->definition_index);
				source->flags.set(_sound_source_overrides_minimum_distance_bit, true);
				source->override_maximum_distance = sound_source_get_maximum_distance(&source_sound->source, source_sound->definition_index);
				source->flags.set(_sound_source_overrides_maximum_distance_bit, true);
				source->flags.set(_sound_source_invert_rolloff_bit, true);
			}
		}
		break;
	}

	case _sound_effect_source_looping:
		game_looping_sound_get_source(sound_effect->get_identifier(sound_effect_index), source);
		source->default_spatialization_mode = _sound_spatialization_mode_none;
		break;

	case _sound_effect_source_manual:
		source->default_spatialization_mode = _sound_spatialization_mode_none;
		source->spatialization_mode = _sound_spatialization_mode_none;
		source->scale = sound_effect->scale;
		source->gain_db = k_maximum_sound_gain_db;
		break;

	default:
		match_vwarn(THIS_FILE, 859, false, NULL);
		break;
	}
}

static void sound_effect_set_track_data(long sound_effect_index, s_sound_impulse_definition *impulse_definition)
{
	match_assert(THIS_FILE, 869, sound_effect_index!=NONE);

	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 873, !TEST_BIT(impulse_definition->valid_flags, _sound_impulse_tracking_valid_bit) || impulse_definition->track_data_size+sizeof(s_sound_effect_track_data)<=MAXIMUM_SOUND_CALLBACK_DATA);

	impulse_definition->track_data_size = MAXIMUM_SOUND_CALLBACK_DATA;

	s_sound_effect_track_data *track_data = sound_effect_get_track_data(impulse_definition->track_data);

	if (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_tracking_valid_bit))
	{
		track_data->original_tracker = impulse_definition->sound_tracker;
	}
	else
	{
		SET_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit, true);
		track_data->original_tracker = NULL;
	}

	track_data->sound_effect_index = sound_effect_index;

	impulse_definition->sound_tracker = &g_sound_effect_origin_tracker;
	SET_BIT(impulse_definition->valid_flags, _sound_impulse_tracking_valid_bit, true);

	if (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_controller_valid_bit))
	{
		long controller_identifier = impulse_definition->controller_identifier;

		sound_effect->playback_controller_index = sound_playback_controller_find_add_reference(controller_identifier);
	}
	else
	{
		long controller_identifier = create_sound_identifier(sound_effect_index, _sound_identifier_output_effect);

		sound_effect->playback_controller_index = sound_playback_controller_find_or_create(controller_identifier);
		if (sound_effect->playback_controller_index != NONE)
		{
			impulse_definition->controller_identifier = controller_identifier;
			SET_BIT(impulse_definition->valid_flags, _sound_impulse_controller_valid_bit, true);
		}
	}
}

static long sound_effect_new(s_sound_effect_definition const *sound_effect_definition)
{
	long sound_effect_index = NONE;

	match_assert(THIS_FILE, 921, sound_effect_definition);

	if (sound_effect_definition->component_sounds.count != 0)
	{
		sound_effect_index = datum_new(g_sound_effect_data);

		if (sound_effect_index != NONE)
		{
			s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

			sound_effect->sound_effect_definition = sound_effect_definition;
			sound_effect->playback_controller_index = NONE;
		}
	}

	return sound_effect_index;
}

static void sound_effect_delete(long sound_effect_index)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	if (sound_effect->playback_controller_index != NONE)
	{
		sound_playback_controller_release_reference(sound_effect->playback_controller_index);
		sound_effect->playback_controller_index = NONE;
	}

	datum_delete(g_sound_effect_data, sound_effect_index);
}

static s_sound_effect_track_data *sound_effect_get_track_data(void *sound_datum_track_data)
{
	match_assert(THIS_FILE, 956, sound_datum_track_data);

	return (s_sound_effect_track_data *)offset_pointer(sound_datum_track_data, MAXIMUM_SOUND_CALLBACK_DATA - sizeof(s_sound_effect_track_data));
}

static s_sound_effect_track_data const *sound_effect_get_track_data_const(void const *sound_datum_track_data)
{
	match_assert(THIS_FILE, 963, sound_datum_track_data);

	return (s_sound_effect_track_data const *)offset_pointer(sound_datum_track_data, MAXIMUM_SOUND_CALLBACK_DATA - sizeof(s_sound_effect_track_data));
}

static bool sound_playback_has_sound_effect_components(long definition_index, long playback_designator, s_sound_effect_definition const **out_sound_effect_definition)
{
	bool has_components = false;
	s_platform_sound_playback_definition const *active_playback_definition = game_sound_get_platform_playback_definition(definition_index, playback_designator);
	s_platform_sound_playback_definition const *default_playback = game_sound_get_default_platform_playback_definition(definition_index);
	s_platform_sound_playback_definition const *playback = NULL;

	match_assert(THIS_FILE, 976, out_sound_effect_definition);

	if (active_playback_definition != NULL && active_playback_definition->sound_effect.count != 0)
	{
		playback = active_playback_definition;
	}
	else if (playback_designator == NONE && default_playback != NULL && default_playback->sound_effect.count != 0)
	{
		playback = default_playback;
	}

	if (playback != NULL)
	{
		s_sound_effect_definition const *sound_effect = active_playback_definition->sound_effect.count > 0 ? TAG_BLOCK_GET_ELEMENT(&active_playback_definition->sound_effect, 0, s_sound_effect_definition const) : NULL;

		if (sound_effect != NULL)
		{
			has_components = sound_effect->component_sounds.count > 0;
			*out_sound_effect_definition = sound_effect;
		}
	}

	return has_components;
}
