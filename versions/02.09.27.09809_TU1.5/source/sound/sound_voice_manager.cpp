/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/runtime_state.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_voice_manager.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_voice_manager.cpp"

/* ---------- macros */

#define sound_voice_get(voice_index) (DATUM_GET(g_voice_data, voice_index, s_sound_voice_datum))

/* ---------- types */

struct s_sound_voice_datum : s_datum_header
{
	short hardware_voice_index;
	c_enum<char, e_sound_class, _sound_class_projectile_impact, NUMBER_OF_SOUND_CLASSES> sound_class_index;
	bool dont_obstruct;
	short reference_count;
	long source_identifier;
	s_sound_tracker const *tracker;
	byte track_data[MAXIMUM_SOUND_CALLBACK_DATA];
	unsigned long last_render_time;
	s_sound_location location;
};

/* ---------- prototypes */

static bool sound_matches_voice(sound_datum const *sound, s_sound_voice_datum const *voice_datum);
static bool sound_classes_match_for_voice(long lhs_class_index, long rhs_class_index);

/* ---------- globals */

s_data_array *g_voice_data;

/* ---------- public code */

bool sound_voice_manager_initialize(s_sound_preferences const *preferences)
{
	bool success = false;

	g_voice_data = runtime_state_data_new("sound voices", preferences->physical_3d_voice_count, sizeof(s_sound_voice_datum));
	if (g_voice_data != NULL)
	{
		data_make_valid(g_voice_data);
		success = true;
	}

	return success;
}

void sound_voice_manager_initialize_for_new_structure_bsp(void)
{
	c_data_iterator<s_sound_voice_datum> voice_iterator;

	voice_iterator.begin(g_voice_data);
	while (voice_iterator.next())
	{
		s_sound_location *voice_location = &voice_iterator.get_datum()->location;

		scenario_location_from_point(&voice_location->game_location, &voice_location->position);
	}
}

void sound_voice_manager_dispose_from_old_map(void)
{
}

void sound_voice_manager_dispose(void)
{
	if (g_voice_data != NULL)
	{
		data_make_invalid(g_voice_data);
		g_voice_data = NULL;
	}
}

long sound_voice_manager_find_or_create_voice(sound_datum const *sound)
{
	long voice_index = NONE;
	c_data_iterator<s_sound_voice_datum> voice_iterator;

	voice_iterator.begin(g_voice_data);
	while (voice_iterator.next())
	{
		s_sound_voice_datum *voice_datum = voice_iterator.get_datum();

		if (sound_matches_voice(sound, voice_datum))
		{
			voice_index = voice_iterator.get_index();
			break;
		}
	}

	if (voice_index == NONE && g_voice_data->actual_count < g_voice_data->maximum_count)
	{
		short hardware_voice_index = sound_manager_allocate_hardware_voice();

		if (hardware_voice_index != NONE)
		{
			voice_index = datum_new(g_voice_data);
			if (voice_index != NONE)
			{
				s_sound_voice_datum *new_voice_datum = sound_voice_get(voice_index);
				s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);

				new_voice_datum->reference_count = 0;
				new_voice_datum->last_render_time = NONE;
				new_voice_datum->sound_class_index = definition->class_index;
				new_voice_datum->dont_obstruct = sound->source.flags.test(_sound_source_dont_obstruct_bit);
				new_voice_datum->location = sound->source.location;
				csmemcpy(new_voice_datum->track_data, sound->track_data, sizeof(new_voice_datum->track_data));
				new_voice_datum->source_identifier = sound->source_identifier;
				new_voice_datum->hardware_voice_index = hardware_voice_index;
				new_voice_datum->tracker = sound->tracker;
			}
			else
			{
				sound_manager_free_hardware_voice(hardware_voice_index);
			}
		}
	}

	if (voice_index != NONE)
	{
		s_sound_voice_datum *voice_datum = sound_voice_get(voice_index);

		match_assert(THIS_FILE, 156, IN_RANGE(voice_datum->reference_count, 0, SHORT_MAX-1));
		voice_datum->reference_count += 1;
	}

	return voice_index;
}

short sound_voice_manager_get_hardware_voice(long voice_index)
{
	return sound_voice_get(voice_index)->hardware_voice_index;
}

bool sound_voice_manager_update_voice(long voice_index, sound_datum const *sound, bool *out_first_time)
{
	match_assert(THIS_FILE, 174, out_first_time);

	bool updated = false;
	s_sound_voice_datum *voice_datum = sound_voice_get(voice_index);
	unsigned long current_render_time = sound_render_time();

	*out_first_time = voice_datum->last_render_time == NONE;
	if (voice_datum->last_render_time != current_render_time)
	{
		voice_datum->location = sound->source.location;
		voice_datum->last_render_time = current_render_time;
		updated = true;
	}

	return updated;
}

void sound_voice_manager_release_voice(long voice_index)
{
	if (voice_index != NONE)
	{
		s_sound_voice_datum *voice_datum = sound_voice_get(voice_index);

		match_assert(THIS_FILE, 198, IN_RANGE(voice_datum->reference_count, 1, SHORT_MAX));
		voice_datum->reference_count -= 1;
		if (voice_datum->reference_count == 0)
		{
			sound_manager_free_hardware_voice(voice_datum->hardware_voice_index);
			datum_delete(g_voice_data, voice_index);
		}
	}
}

/* ---------- private code */

static bool sound_matches_voice(sound_datum const *sound, s_sound_voice_datum const *voice_datum)
{
	static bool always_fail;
	bool matches = false;

	if (voice_datum->tracker == sound->tracker &&
		voice_datum->dont_obstruct == sound->source.flags.test(_sound_source_dont_obstruct_bit) &&
		sound_classes_match_for_voice(voice_datum->sound_class_index, (sound_definition_get(sound->definition_index))->class_index))
	{
		if (voice_datum->tracker != NULL)
		{
			matches = voice_datum->source_identifier == sound->source_identifier &&
				voice_datum->tracker->is_equivalent_track_data_proc != NULL &&
				voice_datum->tracker->is_equivalent_track_data_proc(sound->track_data, voice_datum->track_data);
		}
		else
		{
			s_sound_location const *sound_location = &sound->source.location;

			matches = sound_location->game_location.cluster_index == voice_datum->location.game_location.cluster_index &&
				sound_location->game_location.leaf_index == voice_datum->location.game_location.leaf_index &&
				realcmp(sound_location->position.x, voice_datum->location.position.x) &&
				realcmp(sound_location->position.y, voice_datum->location.position.y) &&
				realcmp(sound_location->position.z, voice_datum->location.position.z) &&
				realcmp(sound_location->translational_velocity.i, voice_datum->location.translational_velocity.i) &&
				realcmp(sound_location->translational_velocity.j, voice_datum->location.translational_velocity.j) &&
				realcmp(sound_location->translational_velocity.k, voice_datum->location.translational_velocity.k);
		}
	}

	return matches && !always_fail;
}

static bool sound_classes_match_for_voice(long lhs_class_index, long rhs_class_index)
{
	return lhs_class_index == rhs_class_index ||
		(sound_class_get(lhs_class_index)->reverb_gain_db == sound_class_get(rhs_class_index)->reverb_gain_db &&
		realcmp(sound_class_get(lhs_class_index)->transmission_multiplier, sound_class_get(rhs_class_index)->transmission_multiplier));
}
