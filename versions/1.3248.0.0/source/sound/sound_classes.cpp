#define CSERIES_ASSERT_ACTION_LOOP
#include "sound/sound_cache_file_definitions.h"

#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_BIT(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)tag_block_get_element_with_size(block, index, sizeof(type)))
#define SOUND_CLASS_GROUP_TAG 'sncl'

enum
{
	_sound_class_music = 32,
	_sound_class_cinematic_music = 38,
	_sound_class_valid_bit = 0,
	_sound_use_original_classes_bit = 11,
	NUMBER_OF_SOUND_CLASSES = 54,
	MAXIMUM_SOUND_INSTANCES_PER_DEFINITION = 16,
	MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION = 16
};

enum e_sound_gain_scale_type
{
	_sound_gain_scale_linear = 0
};

struct s_sound_classes_definition
{
	tag_block sound_classes;
};

struct s_sound_class_debug_definition
{
	bool disabled;
	bool suppress_channel_debug;
	bool dump_to_console;
};

struct s_sound_class_ducker
{
	short class_index;
	short pad;
	real_decibel gain_db;
	real attack;
	real hold;
	real release;
};

extern "C" char *strstr(char const *string, char const *substring);
void *game_state_malloc(char const *name, char const *description, size_t size);
real hs_ticks_to_seconds(long ticks);
real_decibel real_gain_to_decibels(real gain);
real_decibel convert_real_to_decibels_direct(real gain_in_decibels);
real_decibel pin_gain_db(real_decibel gain_db);
real_decibel real_decibel_interpolate(e_sound_gain_scale_type scale_type, real_decibel start_gain, real_decibel end_gain, real t);
void sound_class_set_gain_db(char const *substring, real_decibel gain_db, real time);
extern real_decibel const k_maximum_sound_gain_db;

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_classes.cpp"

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
	bool active;
	real active_seconds;
	real inactive_seconds;
	real ducker_transition;
};

/* ---------- prototypes */

sound_class_datum *sound_class_datum_get(short index);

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
	"weapon_fire_lod",
	"weapon_fire_lod_far",
	"lfe",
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
	"reflection",
	"reflection_lod",
	"reflection_lod_far",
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

sound_class_datum *sound_class_data;
static bool sound_class_data_valid;
static char g_debug_sound_channel_substring[256];
s_sound_class_debug_definition g_sound_class_debug_info[NUMBER_OF_SOUND_CLASSES];

/* ---------- public code */

sound_class_definition const *sound_class_get(sound_definition const *sound)
{
	s_sound_globals_definition const *sound_globals = game_globals_get_sound_globals();

	match_assert(THIS_FILE, 893, sound_globals);
	match_assert(THIS_FILE, 894, sound_globals->sound_classes_reference.index!=NONE);

	s_sound_classes_definition const *sound_classes = (s_sound_classes_definition const *)tag_get(SOUND_CLASS_GROUP_TAG,
		TEST_BIT(sound->flags, _sound_use_original_classes_bit) ? sound_globals->original_sound_classes_reference.index : sound_globals->sound_classes_reference.index);
	sound_class_definition const *definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, sound->class_index, sound_class_definition);

	match_assert(THIS_FILE, 901, definition);
	match_assert(THIS_FILE, 902, definition->maximum_number_per_definition<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 903, definition->maximum_number_per_object<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);
	match_assert(THIS_FILE, 904, TEST_BIT(definition->internal_flags, _sound_class_valid_bit));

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

		class_datum->gain_db = k_maximum_sound_gain_db;
		class_datum->desired_gain_db = k_maximum_sound_gain_db;
		class_datum->seconds = 0.0f;
		class_datum->active = false;
		class_datum->active_seconds = 0.0f;
		class_datum->inactive_seconds = 0.0f;
		class_datum->ducker_transition = 1.0f;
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

#pragma inline_depth(0)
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

			if (class_datum->active)
			{
				class_datum->active_seconds += seconds_elapsed;
				class_datum->inactive_seconds = 0.0f;
			}
			else
			{
				class_datum->inactive_seconds += seconds_elapsed;
				class_datum->active_seconds = 0.0f;
			}

			class_datum->ducker_transition = MAX(0.0f, class_datum->ducker_transition - seconds_elapsed);
		}
	}
}
#pragma inline_depth()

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
			class_datum->ducker_transition = 1.0f;
		}
	}
}

void sound_class_reset_active_flags(void)
{
	for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		sound_class_datum_get(class_index)->active = false;
	}
}

void sound_class_set_active(short class_index)
{
	sound_class_datum_get(class_index)->active = true;
}

real_decibel sound_class_get_ducker_gain_db(sound_definition const *sound)
{
	real_decibel result = { 0.0f };
	sound_class_definition const *definition = sound_class_get(sound);
	for (long index = 0; index < definition->duckers.count; index++)
	{
		s_sound_class_ducker const *ducker = TAG_BLOCK_GET_ELEMENT(&definition->duckers, index, s_sound_class_ducker);
		sound_class_datum *source = sound_class_datum_get(ducker->class_index);
		real_decibel gain;
		if (source->active)
		{
			if (ducker->attack > 0.001f && ducker->attack > source->active_seconds)
			{
				gain = real_decibel_interpolate(_sound_gain_scale_linear, k_maximum_sound_gain_db, ducker->gain_db, source->active_seconds / ducker->attack);
			}
			else
			{
				gain = ducker->gain_db;
			}
		}
		else if (ducker->hold > 0.001f && ducker->hold > source->inactive_seconds)
		{
			gain = ducker->gain_db;
		}
		else if (ducker->release > 0.001f && ducker->release + ducker->hold > source->inactive_seconds)
		{
			gain = real_decibel_interpolate(_sound_gain_scale_linear, ducker->gain_db, k_maximum_sound_gain_db, source->inactive_seconds / ducker->release);
		}
		else
		{
			gain.value = 0.0f;
		}

		if (result.value > gain.value)
		{
			result = gain;
		}
	}

	sound_class_datum *datum = sound_class_datum_get(sound->class_index);
	if (datum->ducker_transition > 0.001f)
	{
		bool enabled = sound_class_get_ducker_enabled(sound->class_index);
		real t = 1.0f - datum->ducker_transition;
		if (enabled)
		{
			result = real_decibel_interpolate(_sound_gain_scale_linear, k_maximum_sound_gain_db, result, t);
		}
		else
		{
			result = real_decibel_interpolate(_sound_gain_scale_linear, result, k_maximum_sound_gain_db, t);
		}
	}

	return result;
}

s_sound_class_debug_definition *sound_class_debug_get(short class_index)
{
	match_assert(THIS_FILE, 1214, IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES-1));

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
				match_assert(THIS_FILE, 1296, sound_classes);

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

sound_class_datum *sound_class_datum_get(short index)
{
	match_assert(THIS_FILE, 1319, index>=0 && index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 1320, sound_class_data_valid);
	match_assert(THIS_FILE, 1321, sound_class_data);

	return &sound_class_data[index];
}

void debug_sound_channels_by_substring(char const *substring)
{
	csstrnzcpy(g_debug_sound_channel_substring, substring, sizeof(g_debug_sound_channel_substring));
}
