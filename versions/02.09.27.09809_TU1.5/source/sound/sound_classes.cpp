/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_classes.cpp"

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

sound_class_datum *sound_class_data;
static bool sound_class_data_valid;
s_sound_class_debug_definition g_sound_class_debug_info[NUMBER_OF_SOUND_CLASSES];

/* ---------- public code */

sound_class_definition const *sound_class_get(short class_index)
{
	s_sound_globals_definition const *sound_globals = scenario_get_game_globals()->sound_globals.count != 0 ?
		TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition) :
		NULL;

	match_assert(THIS_FILE, 500, sound_globals);
	match_assert(THIS_FILE, 501, sound_globals->sound_classes_reference.index!=NONE);
	match_assert(THIS_FILE, 502, class_index>=0 && class_index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 503, sound_class_names[class_index][0]);

	s_sound_classes_definition const *sound_classes = (s_sound_classes_definition const *)tag_get(SOUND_CLASS_GROUP_TAG, sound_globals->sound_classes_reference.index);
	sound_class_definition const *definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, class_index, sound_class_definition);

	match_assert(THIS_FILE, 508, definition->maximum_number_per_definition<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 509, definition->maximum_number_per_object<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);
	match_assert(THIS_FILE, 510, TEST_BIT(definition->internal_flags, _sound_class_valid_bit));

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
			class_datum->seconds = FLOOR(time, 0.0f);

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

s_sound_class_debug_definition *sound_class_debug_get(short class_index)
{
	match_assert(THIS_FILE, 692, IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES-1));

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
				if (IN_RANGE(parameter_index, 0, sound_classes->sound_classes.count - 1))
				{
					sound_class_definition *class_definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, parameter_index, sound_class_definition);

					cache_files_enable_write_range(class_definition, sizeof(sound_class_definition));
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
	match_assert(THIS_FILE, 789, index>=0 && index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 790, sound_class_data_valid);
	match_assert(THIS_FILE, 791, sound_class_data);

	return &sound_class_data[index];
}
#endif
