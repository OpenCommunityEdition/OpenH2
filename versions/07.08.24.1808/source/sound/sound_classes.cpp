/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#endif
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#endif
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_classes.cpp"

enum
{
	_sound_class_disable_ducker_bit = 0
};

enum
{
	_sound_class_update_gain_bounds = 0
};

/* ---------- types */

struct sound_class_datum
{
	real_decibel desired_gain_db;
	real_decibel gain_db;
	real seconds;
	unsigned short flags;
	unsigned short pad;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static wchar_t *sound_class_format(long tag_index, tag_block *block, long class_index, wchar_t *string, long string_size);
static long sound_class_command_update_gain_bounds(long tag_index, __int64 offset);
static bool sound_classes_postprocess(long sound_classes_index, bool for_editing);
#endif

#ifdef DEBUG
static sound_class_datum *sound_class_datum_get(short index);
#else
#define sound_class_datum_get(index) (&sound_class_data[index])
#endif

/* ---------- globals */

char const *sound_class_names[NUMBER_OF_SOUND_CLASSES] =
{
	"projectile_impact",
	"projectile_detonation",
	"projectile_flyby",
	"",
	"weapon_fire",
	"weapon_ready",
	"weapon_reload",
	"weapon_empty",
	"weapon_charge",
	"weapon_overheat",
	"weapon_idle",
	"weapon_melee",
	"weapon_animation",
	"object_impacts",
	"particle_impacts",
	"",
	"",
	"",
	"unit_footsteps",
	"unit_dialog",
	"unit_animation",
	"",
	"vehicle_collision",
	"vehicle_engine",
	"vehicle_animation",
	"",
	"device_door",
	"",
	"device_machinery",
	"device_stationary",
	"",
	"",
	"music",
	"ambient_nature",
	"ambient_machinery",
	"",
	"huge_ass",
	"object_looping",
	"cinematic_music",
	"",
	"",
	"",
	"",
	"",
	"",
	"cortana_mission",
	"cortana_cinematic",
	"mission_dialog",
	"cinematic_dialog",
	"scripted_cinematic_foley",
	"game_event",
	"ui",
	"test",
	"multilingual_test"
};

#ifdef TAG_BUILD
/* the names of these three are guesses */
static real_decibel const k_default_gain_lower_bound_db = { -20.0f };
static real_decibel const k_dialog_reverb_gain_db = { -14.0f };
static real_decibel const k_vehicle_engine_reverb_gain_db = { -20.0f };

/* what a new tag of sound classes begins with */
static sound_class_definition const default_sound_class_definitions[NUMBER_OF_SOUND_CLASSES] =
{
	/* projectile_impact */
	{ 6, 4, 100, 0, 0, 4, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* projectile_detonation */
	{ 4, 1, 200, 0, 0, 5, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 8.0f, 120.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* projectile_flyby */
	{ 6, 4, 100, 0, 0, 4, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* weapon_fire */
	{ 8, 2, 0, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 4.0f, 70.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_ready */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_reload */
	{ 8, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_empty */
	{ 4, 1, 60, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_charge */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_overheat */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_idle */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_melee */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_animation */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* object_impacts */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* particle_impacts */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 1000, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* unit_footsteps */
	{ 4, 1, 200, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 10.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* unit_dialog */
	{ 4, 1, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_multilingual_bit), 0, 3, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unit_animation */
	{ 8, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* vehicle_collision */
	{ 4, 2, 400, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* vehicle_engine */
	{ 8, 3, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_vehicle_engine_reverb_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* vehicle_animation */
	{ 10, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* device_door */
	{ 4, 1, 100, 0, 0, 2, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 2, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* device_machinery */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* device_stationary */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* music */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* ambient_nature */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* ambient_machinery */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* huge_ass */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 100.0f, 300.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* object_looping */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cinematic_music */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 4, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* unused */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cortana_mission */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cortana_cinematic */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 5, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* mission_dialog */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cinematic_dialog */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* scripted_cinematic_foley */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* game_event */
	{ 4, 1, 100, 0, 0, 5, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* ui */
	{ 4, 1, 100, 0, 0, 5, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* test */
	{ 16, 16, 100, 0, 0, 0, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 1000.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* multilingual_test */
	{ 16, 16, 100, FLAG(_sound_class_multilingual_bit), 0, 0, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 1000.0f, k_unity_sound_gain_db, k_unity_sound_gain_db }
};
#endif

sound_class_datum *sound_class_data;
static bool sound_class_data_valid;
s_sound_class_debug_definition g_sound_class_debug_info[NUMBER_OF_SOUND_CLASSES];

#ifdef TAG_BUILD

TAG_FLAGS(sound_class_internal_flags, k_number_of_internal_sound_class_flags)
{
	"valid",
	"is speech",
	"scripted",
	"stops with object",
	"unused",
	"valid doppler factor",
	"valid obstruction factor",
	"multilingual"
};

TAG_FLAGS(sound_class_flags, k_number_of_external_sound_class_flags)
{
	"plays during pause",
	"dry stereo mix",
	"no object obstruction",
	"use center speaker unspatialized",
	"send (mono) to lfe",
	"deterministic",
	"use huge transmission",
	"always use speakers",
	"don't strip from main menu",
	"ignore stereo headroom",
	"loop fade out is linear",
	"stop when object dies",
	"allow cache file editing"
};

TAG_ENUM(sound_class_cache_miss_mode_enum, NUMBER_OF_SOUND_CACHE_MISS_MODES)
{
	"discard",
	"postpone"
};

TAG_ENUM(sound_class_stereo_playback_type_enum, k_number_of_sound_class_stereo_playback_types)
{
	"first person",
	"ambient"
};

TAG_BLOCK(sound_class_block, NUMBER_OF_SOUND_CLASSES, sizeof(sound_class_definition), NULL, sound_class_format, NULL)
{
	{ _field_short_integer, "max sounds per tag [1,16]#maximum number of sounds playing per individual sound tag" },
	{ _field_short_integer, "max sounds per object [1,16]#maximum number of sounds of this type playing on an object" },
	{ _field_long_integer, "preemption time:ms#replaces other instances after this many milliseconds" },
	{ _field_word_flags, "internal flags*", &sound_class_internal_flags },
	{ _field_word_flags, "flags", &sound_class_flags },
	{ _field_short_integer, "priority*" },
	{ _field_enum, "cache miss mode*", &sound_class_cache_miss_mode_enum },
	{ _field_real, "reverb gain:dB#how much reverb applies to this sound class", NULL, '+dB+' },
	{ _field_real, "override speaker gain:dB", NULL, '+dB+' },
	{ _field_real_bounds, "distance bounds" },
	{ _field_custom, "Update gain bounds", sound_class_command_update_gain_bounds, 'edit' },
	{ _field_real_bounds, "gain bounds:dB", NULL, '+dB+' },
	{ _field_real, "cutscene ducking:dB", NULL, '+dB+' },
	{ _field_real, "cutscene ducking fade in time:seconds" },
	{ _field_real, "cutscene ducking sustain time:seconds#how long this lasts after the cutscene ends" },
	{ _field_real, "cutscene ducking fade out time:seconds" },
	{ _field_real, "scripted dialog ducking:dB", NULL, '+dB+' },
	{ _field_real, "scripted dialog ducking fade in time:seconds" },
	{ _field_real, "scripted dialog ducking sustain time:seconds#how long this lasts after the scripted dialog ends" },
	{ _field_real, "scripted dialog ducking fade out time:seconds" },
	{ _field_real, "doppler factor" },
	{ _field_char_enum, "stereo playback type", &sound_class_stereo_playback_type_enum },
	FIELD_PAD(3),
	{ _field_real, "transmission multiplier" },
	{ _field_real, "obstruction max bend" },
	{ _field_real, "occlusion max bend" },
	FIELD_TERMINATOR
};

static tag_field sound_class_fields[] =
{
	{ _field_block, "sound classes", &sound_class_block },
	FIELD_TERMINATOR
};

static tag_field_set sound_classes_block_field_sets[] =
{
	TAG_FIELD_SET(sound_class_fields, 0, load_gain_and_pitch_fields, sizeof(s_sound_classes_definition)),
	TAG_FIELD_SET(sound_class_fields, 0, NULL, sizeof(s_sound_classes_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_classes_block, "sound_classes", 1, sound_classes_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(sound_classes, SOUND_CLASS_GROUP_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, sound_classes_postprocess, sound_classes_block);

#endif

/* ---------- public code */

#ifdef TAG_BUILD

static wchar_t *sound_class_format(long tag_index, tag_block *block, long class_index, wchar_t *string, long string_size)
{
	if (IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES))
	{
		csstrnzcpy(string, c_string_resource(sound_class_names[class_index]).c_str(), string_size);
	}
	else
	{
		csstrnzcpy(string, c_string_resource(1478).c_str(), string_size);
	}

	return string;
}

static bool sound_classes_postprocess(long sound_classes_index, bool for_editing)
{
	bool success = true;
	s_sound_classes_definition *sound_classes = (s_sound_classes_definition *)tag_get(SOUND_CLASS_GROUP_TAG, sound_classes_index);

	if (!for_editing || match_assert_return(THIS_FILE, 325, sound_classes)->sound_classes.count < NUMBER_OF_SOUND_CLASSES)
	{
		success = tag_block_resize(&sound_classes->sound_classes, NUMBER_OF_SOUND_CLASSES);
	}

	if (success)
	{
		for (long class_index = 0, class_count = MIN(NUMBER_OF_SOUND_CLASSES, sound_classes->sound_classes.count); class_index < class_count; class_index++)
		{
			sound_class_definition *definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, class_index, sound_class_definition);

			if (class_index < NUMBEROF(sound_class_names))
			{
				if (sound_class_names[class_index] && sound_class_names[class_index][0])
				{
					if (!TEST_BIT(definition->internal_flags, _sound_class_valid_bit))
					{
						*definition = default_sound_class_definitions[class_index];
					}

					if (!TEST_BIT(definition->internal_flags, _sound_class_valid_doppler_factor_bit))
					{
						definition->doppler_factor = TEST_BIT(default_sound_class_definitions[class_index].internal_flags, _sound_class_speech_bit) ? 0.0f : 1.0f;
					}

					if (!TEST_BIT(definition->internal_flags, _sound_class_valid_transmission_multiplier_bit))
					{
						definition->transmission_multiplier = 1.0f;
					}

					definition->internal_flags = default_sound_class_definitions[class_index].internal_flags;
					SET_BIT(definition->internal_flags, _sound_class_valid_bit, true);
					SET_BIT(definition->internal_flags, _sound_class_valid_doppler_factor_bit, true);
					SET_BIT(definition->internal_flags, _sound_class_valid_transmission_multiplier_bit, true);
				}
				else
				{
					SET_BIT(definition->internal_flags, _sound_class_valid_bit, false);
					SET_BIT(definition->internal_flags, _sound_class_valid_doppler_factor_bit, false);
					SET_BIT(definition->internal_flags, _sound_class_valid_transmission_multiplier_bit, false);
				}

				clamp_decibel_fields(sound_classes_index, sound_class_block.current_field_set->field_ptr, definition, sizeof(*definition));
			}
			else
			{
				error(_error_silent, "### ERROR: sound class index %d is not in [0,%d)", class_index, NUMBER_OF_SOUND_CLASSES);
				success = false;
			}
		}
	}

	return success;
}

bool sound_classes_tag_fixup(long sound_classes_index)
{
	return sound_classes_index != NONE && sound_classes_postprocess(sound_classes_index, false);
}

static long sound_class_command_update_gain_bounds(long tag_index, __int64 offset)
{
	long result = _tag_edit_command_done;

	result = _tag_edit_command_not_connected;

	return result;
}

#endif

sound_class_definition const *sound_class_get(short class_index)
{
	s_sound_globals_definition const *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

	match_assert(THIS_FILE, 512, sound_globals);
	match_assert(THIS_FILE, 513, sound_globals->sound_classes_reference.index!=NONE);
	match_assert(THIS_FILE, 514, class_index>=0 && class_index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 515, sound_class_names[class_index][0]);

	s_sound_classes_definition const *sound_classes = (s_sound_classes_definition const *)tag_get(SOUND_CLASS_GROUP_TAG, sound_globals->sound_classes_reference.index);
	sound_class_definition const *definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, class_index, sound_class_definition);

	match_assert(THIS_FILE, 520, definition);
	match_assert(THIS_FILE, 521, definition->maximum_number_per_definition<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 522, definition->maximum_number_per_object<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);
	match_assert(THIS_FILE, 523, TEST_BIT(definition->internal_flags, _sound_class_valid_bit));

	return definition;
}

void sound_classes_initialize(void)
{
	sound_class_data = (sound_class_datum *)game_state_malloc("sound classes", NULL, sizeof(sound_class_datum) * NUMBER_OF_SOUND_CLASSES);
	csmemset(sound_class_data, 0, sizeof(sound_class_datum) * NUMBER_OF_SOUND_CLASSES);
}

void sound_classes_initialize_for_new_map(void)
{
	sound_class_data_valid = true;

	for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		sound_class_datum *class_datum = sound_class_datum_get(class_index);

		class_datum->gain_db = k_unity_sound_gain_db;
		class_datum->desired_gain_db = k_unity_sound_gain_db;
		class_datum->seconds = 0.0f;
	}
}

void sound_classes_dispose_from_old_map(void)
{
	sound_class_data_valid = false;
}

void sound_classes_dispose(void)
{
	sound_class_data = NULL;
}

void sound_classes_update(real seconds_elapsed)
{
	if (seconds_elapsed > 0.0f)
	{
		for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			sound_class_datum *class_datum = sound_class_datum_get(class_index);

			if (class_datum->seconds > seconds_elapsed)
			{
				class_datum->gain_db = real_decibel_interpolate(_sound_gain_scale_linear, class_datum->gain_db, class_datum->desired_gain_db, seconds_elapsed / class_datum->seconds);
				class_datum->seconds -= seconds_elapsed;
			}
			else
			{
				class_datum->gain_db = class_datum->desired_gain_db;
				class_datum->seconds = 0.0f;
			}
		}
	}
}

bool sound_class_is_music(short class_index)
{
	return class_index == _sound_class_music || class_index == _sound_class_cinematic_music;
}

real_decibel sound_class_get_gain_db(short class_index)
{
	return sound_class_datum_get(class_index)->gain_db;
}

bool sound_class_get_ducker_enabled(short class_index)
{
	return !TEST_BIT(sound_class_datum_get(class_index)->flags, _sound_class_disable_ducker_bit);
}

void sound_class_set_gain(char const *substring, real gain, real time)
{
	sound_class_set_gain_db(substring, real_gain_to_decibels(gain), time);
}

void sound_class_set_gain_db(char const *substring, real_decibel gain_db, real time)
{
	for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_datum *class_datum = sound_class_datum_get(class_index);

			class_datum->desired_gain_db = pin_gain_db(gain_db);
			class_datum->seconds = MAX(0.0f, time);

			if (time == 0.0f)
			{
				class_datum->gain_db = class_datum->desired_gain_db;
			}
		}
	}
}

void scripting_sound_class_set_gain(char const *substring, real gain, short hs_ticks)
{
	sound_class_set_gain(substring, gain, hs_ticks_to_seconds(hs_ticks));
}

void scripting_sound_class_set_gain_db(char const *substring, real gain_in_decibels, short hs_ticks)
{
	sound_class_set_gain_db(substring, convert_real_to_decibels_direct(gain_in_decibels), hs_ticks_to_seconds(hs_ticks));
}

void scripting_sound_class_enable_ducker(char const *substring, bool enable_ducker)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_datum *class_datum = sound_class_datum_get(class_index);

			SET_BIT(class_datum->flags, _sound_class_disable_ducker_bit, !enable_ducker);
		}
	}
}

#ifdef TAG_BUILD
sound_class_definition const *sound_class_get_default(short class_index)
{
	match_assert(THIS_FILE, 696, IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES-1));

	return &default_sound_class_definitions[class_index];
}
#endif

s_sound_class_debug_definition *sound_class_debug_get(short class_index)
{
	match_assert(THIS_FILE, 706, IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES-1));

	return &g_sound_class_debug_info[class_index];
}

void sound_classes_show_in_channel_debug(char const *substring, bool show)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->suppress_channel_debug = !show;
		}
	}
}

void sound_classes_debug_sound_start(char const *substring, bool debug)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->dump_to_console = debug;
		}
	}
}

void debug_sound_classes_enable(char const *substring, unsigned char enabled)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->disabled = !enabled;
		}
	}
}

void sound_classes_definition_handle_parameter_update(long tag_index, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3)
{
	if (tag_index != NONE)
	{
		s_sound_classes_definition const *sound_classes = (s_sound_classes_definition const *)tag_get(SOUND_CLASS_GROUP_TAG, tag_index);

		switch (parameter_type)
		{
			case _sound_class_update_gain_bounds:
			{
				match_assert(THIS_FILE, 781, sound_classes);

				if (IN_RANGE(parameter_index, 0, sound_classes->sound_classes.count - 1))
				{
					sound_class_definition *class_definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, parameter_index, sound_class_definition);

					class_definition->gain_lower_bound_db = pin_gain_db(convert_real_to_decibels_direct(value1));
					class_definition->gain_upper_bound_db = pin_gain_db(convert_real_to_decibels_direct(value2));
				}

				break;
			}
		}
	}
}

/* ---------- private code */

#ifdef DEBUG
static sound_class_datum *sound_class_datum_get(short index)
{
	match_assert(THIS_FILE, 804, index>=0 && index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 805, sound_class_data_valid);
	match_assert(THIS_FILE, 806, sound_class_data);

	return &sound_class_data[index];
}
#endif
