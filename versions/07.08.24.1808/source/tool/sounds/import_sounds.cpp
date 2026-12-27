/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "objects/object_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_import/sound_import.h"
#include "sound/sound_scenery.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/lipsync_track_importer.h"
#include "tool/sounds/import_sound_commands.h"
#include "tool/sounds/import_sounds.h"
#include "tool/sounds/windows_media_interfaces.h"
#include "toolbox/file_helpers.h"
#include "toolbox/tag_helpers.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <windows.h>
#include <mmreg.h>
#include <msacm.h>
#include <objbase.h>

/* ---------- constants */

#define THIS_FILE ".\\sounds\\import_sounds.cpp"

enum
{
	k_language_default = _language_english
};

enum
{
	ADPCM_SAMPLES_PER_BLOCK = 64,
	ADPCM_BLOCK_SIZE = 36,

	MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE = 64 * MEG,
	MAXIMUM_WAVE_FORMAT_EXTRA_BYTES = 32,

	/* The end of the sound before its beginning, and the reverse, so that a loop compresses without a seam. */
	SEAMLESS_LEAD_IN_BYTES = 64 * 1024,
	SEAMLESS_LEAD_IN_COMPRESSED_BYTES = SEAMLESS_LEAD_IN_BYTES / (ADPCM_SAMPLES_PER_BLOCK * sizeof(short)) * ADPCM_BLOCK_SIZE,

	/* The frames that fade into each other where a loop was cut. */
	CROSSFADE_FRAME_COUNT = 448
};

enum
{
	NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS = 7,
	NUMBER_OF_SPEAKER_NAMES = 4,
	MAXIMUM_FILES_PER_SOUND_DIRECTORY = 256,
	MAXIMUM_PERMUTATION_INFOS_PER_SOUND = 2 * MAXIMUM_PITCH_RANGES_PER_SOUND * MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE
};

enum
{
	/* The tag of dir\name is dir\name\name. */
	_import_sound_add_directory_name_bit = 0,
	NUMBER_OF_IMPORT_SOUND_FLAGS
};

#define MINIMUM_MOUTH_APERTURE_RANGE 0.001f
#define MOUTH_DATA_TICKS_PER_SECOND 30

/* ---------- macros */

/* Only the first error is reported. */
#define IMPORT_SOUND_ERROR(string) \
	{ \
		if (!import_sound_globals.error) \
		{ \
			import_sound_globals.error = string; \
		} \
	}

#define WMA_IMPORT_ERROR(string) \
	{ \
		success = false; \
		import_sound_globals.error = string; \
		goto done; \
	}

/* ---------- types */

/* what the tag keeps of WM_MEDIA_TYPE */
struct s_asf_header
{
	GUID majortype;
	GUID subtype;
	BOOL bFixedSizeSamples;
	BOOL bTemporalCompression;
	ULONG lSampleSize;
	GUID formattype;
	ULONG cbFormat;
};

typedef tag_reference *(*looping_sound_track_get_reference_proc)(looping_sound_track *track);
typedef void (*looping_sound_track_import_component_proc)(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, s_file_reference const *directory, long indent);

struct looping_sound_track_component
{
	char const *directory_name;
	looping_sound_track_import_component_proc import_component;
	looping_sound_track_get_reference_proc get_reference;
};

struct s_import_sound_globals
{
	char const *error;
	short class_index;
	bool fit_to_compression_block_size;
	real_decibel gain_db;
	short compression;
	short encoding;
	short sample_rate;
	bool has_speaker_tracks;
	bool reimporting;
	bool new_tag;
	bool tag_saved;
	char tag_name[k_maximum_filename_length];
	byte *buffer;
	byte *resample_buffer;
	byte *compressed_buffer;
	HMODULE acm_driver_module;
	long reference_count;
};

/* ---------- prototypes */

static void import_sound_from_file(s_file_reference const *file, long tag_index, long indent);
static void import_sound_from_directory(s_file_reference const *directory, long tag_index, long indent);
static void import_pitch_range_from_directory(long tag_index, s_file_reference const *directory, char const *name, long indent);
static void import_permutation_from_file(long tag_index, short pitch_range_index, s_file_reference const *file, long indent);
static bool import_permutation_language_from_file(long tag_index, short pitch_range_index, s_file_reference const *file, e_language language, long indent);
static short import_permutation_from_samples(long tag_index, short pitch_range_index, s_file_reference *file, sound_file_info const *info, short encoding, short sample_rate, byte *data, long size, char const *name, e_language language, long indent, bool resampled, real sample_rate_scale);
static short find_or_create_permutation(long tag_index, short pitch_range_index, char const *name, e_language language, long indent);
static void delete_permutation_language(long tag_index, short pitch_range_index, s_file_reference const *file, e_language language, long indent);
static void import_permutation_mouth_data(s_sound_permutation_raw_info *permutation_info, void *data, long size, short encoding);
static void import_looping_sound_from_directory(s_file_reference const *directory, long indent);
static void import_looping_sound_track_from_directory(long tag_index, s_file_reference const *directory, long indent);
static void import_looping_sound_track_component_from_directory(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, s_file_reference const *directory, long indent);
static void import_looping_sound_track_details_from_directory(long tag_index, s_file_reference const *directory, long indent);
static void import_music_from_directory(s_file_reference const *directory, long indent);
static void import_music_stem_from_file(long tag_index, char const *music_name, s_file_reference const *file, long indent);
static byte *sound_wrap_seamless(byte *data, long size);
static long import_sound_begin(s_file_reference const *reference, unsigned long group_tag, unsigned long flags, long indent);
static void import_sound_end(long tag_index);
static void check_sound(long tag_index);
static void delete_unused_permutation_infos(long tag_index);
static void extend_samples_to_block_size(short *samples, long *sample_count, short block_size);
static void cut_samples_to_block_size(short *samples, long *in_out_sample_count, s_sound_permutation_marker *markers, long marker_count, short block_size, short channel_count);
static void crossfade_samples(long channel_count, long frame_count, short const *from, short const *to, short *destination);
static void load_acm_driver(void);
static void mmerror(unsigned int result, wchar_t const *string);
static void print_and_clear_error(long indent);
static long tag_block_find_element_with_name(tag_block const *block, char const *name);
static long tag_block_find_or_create_element_with_name(tag_block *block, char const *name, bool *created);
static bool sound_is_single_file(long tag_index);
static bool file_reference_from_sound_tag(long tag_index, s_file_reference *reference, bool directory);
static void file_reference_create_localized(s_file_reference const *original_file_reference, s_file_reference *out_file_reference, e_language language);
static long find_output_effect(char const *name);
static char const *music_stem_get_speaker_name(char const *music_name, char const *stem_name);
static short sound_find_pitch_range_with_name(sound_definition const *sound, char const *name);
static short sound_pitch_range_find_permutation_with_name(s_sound_pitch_range const *range, char const *name);
static void import_permutation_lipsync(s_file_reference const *file, s_sound_permutation_raw_info *raw_info, void *data, long size, short encoding);
static bool import_wma_data(s_file_reference const *file, s_sound_permutation_raw_info *raw_info);
static bool resample_audio_data(void *data, long size, short encoding, long samples_per_second, long new_samples_per_second, void *resampled_data, long *resampled_size);
static bool file_is_wma(s_file_reference const *reference);

/* ---------- globals */

static char const *details_directory_name = "details";
static char const *default_name = "|default|";

static char const *speaker_names[NUMBER_OF_SPEAKER_NAMES] =
{
	"",
	"front",
	"rear",
	"center"
};

static char const *data_directory_name = "data";

static s_import_sound_globals import_sound_globals =
{
	NULL,
	NONE,
	false,
	k_maximum_sound_gain_db,
	NONE,
	NONE,
	NONE
};

/* ---------- code */

inline e_language &operator++(e_language &language)
{
	return language = (e_language)(language + 1);
}

template<long k_offset>
tag_reference *looping_sound_track_get_reference(looping_sound_track *track)
{
	return (tag_reference *)((byte *)track + k_offset);
}

static looping_sound_track_component const looping_sound_track_components[NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS] =
{
	{ "in", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, start_sound)> },
	{ "out", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, stop_sound)> },
	{ "loop", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, loop_sound)> },
	{ "alt_loop", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, alternate_loop_sound)> },
	{ "alt_out", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, alternate_stop_sound)> },
	{ "alt_trans_in", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, alternate_transition_in_sound)> },
	{ "alt_trans_out", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, alternate_transition_out_sound)> }
};

void initialize_import_sound_globals(s_sound_import_parameters const *parameters)
{
	match_assert(THIS_FILE, 205, import_sound_globals.reference_count>=0);

	if (!parameters || parameters->import_type != NUMBER_OF_SOUND_IMPORT_COMMANDS)
	{
		import_sound_globals.compression = _sound_compression_xbox_adpcm;
	}

	if (import_sound_globals.reference_count == 0)
	{
		load_acm_driver();

		if (!import_sound_globals.buffer)
		{
			import_sound_globals.buffer = (byte *)match_malloc(THIS_FILE, 219, MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE);
		}

		if (!import_sound_globals.resample_buffer)
		{
			import_sound_globals.resample_buffer = (byte *)match_malloc(THIS_FILE, 224, MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE);
		}

		if (!import_sound_globals.compressed_buffer)
		{
			import_sound_globals.compressed_buffer = (byte *)match_malloc(THIS_FILE, 229, MAXIMUM_SOUND_DATA_SIZE);
		}
	}

	import_sound_globals.reference_count++;
	import_sound_globals.error = NULL;
}

void dispose_import_sound_globals(void)
{
	match_assert(THIS_FILE, 242, import_sound_globals.reference_count>0);

	if (--import_sound_globals.reference_count == 0)
	{
		match_free(THIS_FILE, 247, import_sound_globals.buffer);
		match_free(THIS_FILE, 248, import_sound_globals.resample_buffer);
		match_free(THIS_FILE, 249, import_sound_globals.compressed_buffer);
		import_sound_globals.buffer = NULL;
		import_sound_globals.resample_buffer = NULL;
		import_sound_globals.compressed_buffer = NULL;
	}
}

void import_sounds(s_file_reference const *reference, s_sound_import_parameters const *parameters)
{
	initialize_import_sound_globals(parameters);

	import_sound_globals.class_index = parameters->class_index;
	import_sound_globals.fit_to_compression_block_size = TEST_FLAG(FLAG(_sound_import_looping), parameters->import_type);
	import_sound_globals.has_speaker_tracks = false;

	match_vassert(THIS_FILE, 269, import_sound_globals.buffer, "can't allocate scratch space for sounds");

	if (import_sound_globals.compression >= 0 && import_sound_globals.compression <= NUMBER_OF_SOUND_COMPRESSION_TYPES)
	{
		switch (parameters->import_type)
		{
			case _sound_import_single_file:
			{
				s_file_reference sound_file;

				file_reference_copy(&sound_file, reference);
				import_sound_globals.gain_db = k_half_power_sound_gain_db;
				import_sound_from_file(&sound_file, NONE, 0);
				break;
			}
			case _sound_import_single_layer:
				import_sound_globals.gain_db = k_half_power_sound_gain_db;
				import_sound_from_directory(reference, NONE, 0);
				break;
			case _sound_import_multi_layer:
				import_sound_globals.gain_db = k_half_power_sound_gain_db;
				import_sound_from_directory(reference, NONE, 0);
				break;
			case _sound_import_looping:
			case _sound_import_looping_scenery:
				import_sound_globals.fit_to_compression_block_size = true;
				import_sound_globals.gain_db = k_maximum_sound_gain_db;
				import_looping_sound_from_directory(reference, 0);

				if (parameters->import_type == _sound_import_looping_scenery && import_sound_globals.tag_saved)
				{
					long tag_index = import_sound_begin(reference, SOUND_SCENERY_DEFINITION_TAG, FLAG(_import_sound_add_directory_name_bit), 0);

					if (tag_index != NONE)
					{
						sound_scenery_definition *sound_scenery_definition = sound_scenery_definition_get(tag_index);
						char const *name = tag_get_name(tag_index);
						bool found = false;

						for (long attachment_index = 0; attachment_index < sound_scenery_definition->object.attachments.count; attachment_index++)
						{
							object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 327, sound_scenery_definition)->object.attachments, attachment_index, object_attachment_definition);

							if (attachment->type.group_tag == LOOPING_SOUND_DEFINITION_TAG && csstricmp(attachment->type.name, name) == 0)
							{
								found = true;
								break;
							}
						}

						if (!found)
						{
							long attachment_index = tag_block_add_element(&sound_scenery_definition->object.attachments);

							if (attachment_index != NONE)
							{
								wprintf(c_string_resource(3892).c_str(), 4, c_string_converter(name).get_wide(), tag_group_get(LOOPING_SOUND_DEFINITION_TAG)->name);
								object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 342, sound_scenery_definition)->object.attachments, attachment_index, object_attachment_definition);

								tag_reference_set(&attachment->type, LOOPING_SOUND_DEFINITION_TAG, name);
							}
							else
							{
								import_sound_globals.error = "couldn't add attachment to sound scenery";
							}
						}

						import_sound_end(tag_index);
					}
				}
				break;
			case _sound_import_music:
				import_sound_globals.gain_db = k_maximum_sound_gain_db;
				import_music_from_directory(reference, 0);
				break;
			default:
				match_vassert(THIS_FILE, 365, false, "unsupported sound import type");
				break;
		}

		if (import_sound_globals.error)
		{
			print_and_clear_error(0);
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3893).c_str());
	}

	dispose_import_sound_globals();
}

static void import_sound_from_directory(s_file_reference const *directory, long tag_index, long indent)
{
	long new_tag_index = import_sound_begin(directory, SOUND_DEFINITION_TAG, 0, indent);

	if (new_tag_index != NONE)
	{
		if (tag_index == NONE || new_tag_index == tag_index)
		{
			s_file_reference *directories = new s_file_reference[MAXIMUM_FILES_PER_SOUND_DIRECTORY];
			sound_definition *sound = sound_definition_get(new_tag_index);

			try
			{
				if (import_sound_globals.new_tag)
				{
					sound->playback.gain_base_db = import_sound_globals.gain_db;
					sound->playback.gain_attenuation_range_db = k_unity_sound_gain_db;

					if (import_sound_globals.class_index != NONE)
					{
						sound->class_index = (char)import_sound_globals.class_index;
					}
				}

				if (!TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit))
				{
					SET_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit, import_sound_globals.fit_to_compression_block_size);
				}

				short directory_count = (short)find_files(FLAG(_find_files_enumerate_directories_bit), directory, MAXIMUM_FILES_PER_SOUND_DIRECTORY, directories);

				for (short directory_index = 0; directory_index < directory_count; directory_index++)
				{
					/* an original bug: this is lost, and what is deleted below is an element of the array */
					s_file_reference *pitch_range_directory = new s_file_reference;
					char filename[k_maximum_filename_length];

					pitch_range_directory = &directories[directory_index];
					file_reference_get_name(pitch_range_directory, FLAG(_name_parent_directory_bit), filename);
					csstrnlwr(filename, sizeof(filename));
					import_pitch_range_from_directory(new_tag_index, pitch_range_directory, filename, indent + 1);
					delete pitch_range_directory;
				}

				if (directory_count == 0)
				{
					import_pitch_range_from_directory(new_tag_index, directory, NULL, indent + 1);
					sound->import_type = _sound_import_type_single_layer;
				}
				else
				{
					sound->import_type = _sound_import_type_multi_layer;
				}
			}
			catch (...)
			{
				delete sound;
				delete[] directories;
				throw;
			}

			/* another one: the definition belongs to the tag */
			delete sound;
			delete[] directories;
		}
		else
		{
			import_sound_globals.error = "sound file didn't match with original sound tag";
		}
	}

	import_sound_end(new_tag_index);
}

static void import_sound_from_file(s_file_reference const *file, long tag_index, long indent)
{
	if (file_is_sound(file))
	{
		long new_tag_index = import_sound_begin(file, SOUND_DEFINITION_TAG, 0, indent);

		if (new_tag_index != NONE)
		{
			if (tag_index == NONE || new_tag_index == tag_index)
			{
				sound_definition *sound = sound_definition_get(new_tag_index);

				if (import_sound_globals.new_tag)
				{
					sound->playback.gain_base_db = import_sound_globals.gain_db;
					sound->playback.gain_attenuation_range_db = k_unity_sound_gain_db;

					if (import_sound_globals.class_index != NONE)
					{
						sound->class_index = (char)import_sound_globals.class_index;
					}
				}

				if (sound->pitch_ranges.count > 1
					|| (sound->pitch_ranges.count == 1 && tag_block_find_element_with_name(&sound->pitch_ranges, default_name) != 0))
				{
					import_sound_globals.error = "cannot import one-shot sound over a layered sound";
				}
				else
				{
					s_sound_pitch_range *range;

					tag_block_resize(&sound->pitch_ranges, 1);
					range = sound_definition_get_pitch_range(sound, 0);
					range->name = string_id_new(default_name);

					if (range->permutations.count > 1)
					{
						import_sound_globals.error = "cannot import one-shot sound over a single-layered sound";
					}
					else
					{
						SET_FLAG(sound->flags, _sound_definition_linked_permutations_bit, true);
						import_permutation_from_file(new_tag_index, 0, file, 1);
					}

					sound->import_type = _sound_import_type_single_shot;
				}
			}
			else
			{
				import_sound_globals.error = "sound file didn't match with original sound tag";
			}
		}

		import_sound_end(new_tag_index);
	}
	else
	{
		import_sound_globals.tag_saved = false;
	}
}

static void import_looping_sound_from_directory(s_file_reference const *directory, long indent)
{
	s_file_reference track_directory;
	long tag_index = import_sound_begin(directory, LOOPING_SOUND_DEFINITION_TAG, FLAG(_import_sound_add_directory_name_bit), indent);

	if (tag_index != NONE)
	{
		c_file_finder track_finder(FLAG(_find_files_enumerate_directories_bit), directory);

		while (!import_sound_globals.error && track_finder.next(&track_directory, NULL))
		{
			char track_name[k_maximum_filename_length];

			file_reference_get_name(&track_directory, FLAG(_name_parent_directory_bit), track_name);
			csstrnlwr(track_name, sizeof(track_name));

			if (csstricmp(track_name, details_directory_name) == 0)
			{
				import_looping_sound_track_details_from_directory(tag_index, &track_directory, indent + 1);
			}
			else
			{
				import_looping_sound_track_from_directory(tag_index, &track_directory, indent + 1);
			}
		}
	}

	if (import_sound_globals.has_speaker_tracks)
	{
		looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);

		SET_FLAG(looping_sound->flags, _looping_sound_synchronize_bit, true);
		SET_FLAG(looping_sound->flags, _looping_sound_synchronize_tracks_bit, true);
	}

	import_sound_end(tag_index);
}

static void import_looping_sound_track_from_directory(long tag_index, s_file_reference const *directory, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	char track_name[k_maximum_filename_length];
	bool creating_track;
	long track_index;

	file_reference_get_name(directory, FLAG(_name_parent_directory_bit), track_name);
	csstrnlwr(track_name, sizeof(track_name));
	creating_track = false;
	track_index = tag_block_find_or_create_element_with_name(&looping_sound->tracks, track_name, &creating_track);

	if (track_index != NONE)
	{
		looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, track_index, looping_sound_track);

		if (creating_track)
		{
			long output_effect = find_output_effect(track_name);

			if (output_effect != NONE)
			{
				track->output_effect = (unsigned short)output_effect;
			}

			track->gain_db = k_half_power_sound_gain_db;
		}

		if (FLAG(track->output_effect) & (FLAG(_sound_output_effect_front_speakers) | FLAG(_sound_output_effect_rear_speakers) | FLAG(_sound_output_effect_center_speakers)))
		{
			import_sound_globals.has_speaker_tracks = true;
		}

		wprintf(c_string_resource(3894).c_str(), 4 * indent, L"", creating_track ? c_string_resource(0x139b) : c_string_resource(3895), track_name);

		s_file_reference track_component_directory;
		c_file_finder component_finder(FLAG(_find_files_enumerate_directories_bit), directory);

		while (!import_sound_globals.error && component_finder.next(&track_component_directory, NULL))
		{
			char component_name[k_maximum_filename_length];

			file_reference_get_name(&track_component_directory, FLAG(_name_parent_directory_bit), component_name);
			csstrnlwr(component_name, sizeof(component_name));

			long component_count = NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS;
			long component_index;

			for (component_index = 0; component_index < component_count; component_index++)
			{
				looping_sound_track_component const *component = &looping_sound_track_components[component_index];

				if (csstricmp(component_name, component->directory_name) == 0)
				{
					break;
				}
			}

			if (IN_RANGE(component_index, 0, component_count - 1))
			{
				import_sound_globals.fit_to_compression_block_size = strstr(component_name, "out") == NULL;

				looping_sound_track_component const *component = &looping_sound_track_components[component_index];

				wprintf(c_string_resource(3896).c_str(), 4 * (indent + 1), c_string_converter(component->directory_name).get_wide(), track_name);
				component->import_component(tag_index, track_index, component->get_reference, &track_component_directory, indent + 1);
			}
		}
	}
	else
	{
		import_sound_globals.error = "couldn't add track";
	}
}

static long find_output_effect(char const *name)
{
	long output_effect = string_list_find(name, sound_effects_directory_enum.count, sound_effects_directory_enum.strings);

	if (output_effect == NONE)
	{
		output_effect = string_list_find(name, NUMBER_OF_SPEAKER_NAMES, speaker_names);
	}

	return output_effect;
}

static void import_looping_sound_track_component_from_directory(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, s_file_reference const *directory, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, track_index, looping_sound_track);

	import_sound_from_directory(directory, NONE, indent + 1);

	if (!import_sound_globals.error && import_sound_globals.tag_saved)
	{
		tag_reference *reference = get_reference(track);

		tag_reference_set(reference, SOUND_DEFINITION_TAG, import_sound_globals.tag_name);
	}
}

static void import_looping_sound_track_details_from_directory(long tag_index, s_file_reference const *directory, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	s_file_reference detail_file_reference;
	c_file_finder detail_finder(FLAG(_find_files_enumerate_directories_bit) | FLAG(_find_files_enumerate_files_with_directories_bit), directory);

	while (!import_sound_globals.error && detail_finder.next(&detail_file_reference, NULL))
	{
		char detail_name[k_maximum_filename_length];

		if (file_is_directory(&detail_file_reference))
		{
			file_reference_get_name(&detail_file_reference, FLAG(_name_parent_directory_bit), detail_name);
			csstrnlwr(detail_name, sizeof(detail_name));
			import_sound_from_directory(&detail_file_reference, NONE, indent + 1);
		}
		else
		{
			file_reference_get_name(&detail_file_reference, FLAG(_name_filename_bit), detail_name);
			csstrnlwr(detail_name, sizeof(detail_name));
			import_sound_from_file(&detail_file_reference, NONE, indent + 1);
		}

		if (!import_sound_globals.error && import_sound_globals.tag_saved)
		{
			bool added_detail;
			long detail_index = tag_block_find_or_create_element_with_name(&looping_sound->details, detail_name, &added_detail);

			if (detail_index != NONE)
			{
				looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&looping_sound->details, detail_index, looping_sound_detail);

				tag_reference_set(&detail->sound, SOUND_DEFINITION_TAG, import_sound_globals.tag_name);
			}
			else
			{
				import_sound_globals.error = "couldn't add detail sound to track";
			}
		}
	}
}

static void import_music_from_directory(s_file_reference const *directory, long indent)
{
	long tag_index = import_sound_begin(directory, LOOPING_SOUND_DEFINITION_TAG, FLAG(_import_sound_add_directory_name_bit), indent);

	if (tag_index != NONE)
	{
		c_file_finder stem_finder(0, directory);
		s_file_reference stem_reference;

		while (!import_sound_globals.error && stem_finder.next(&stem_reference, NULL))
		{
			import_music_stem_from_file(tag_index, tag_name_strip_path(tag_get_name(tag_index)), &stem_reference, indent + 1);
		}
	}

	import_sound_end(tag_index);
}

static void import_music_stem_from_file(long tag_index, char const *music_name, s_file_reference const *file, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	char track_name[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_filename_bit), track_name);
	csstrnlwr(track_name, sizeof(track_name));

	char const *speaker_name = music_stem_get_speaker_name(music_name, track_name);

	if (speaker_name)
	{
		bool creating_track = false;
		long track_index = tag_block_find_or_create_element_with_name(&looping_sound->tracks, track_name, &creating_track);

		if (track_index != NONE)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, track_index, looping_sound_track);

			if (creating_track)
			{
				long output_effect = find_output_effect(speaker_name);

				if (output_effect != NONE)
				{
					track->output_effect = (unsigned short)output_effect;
				}

				track->gain_db = k_half_power_sound_gain_db;
			}

			s_file_reference import_file;

			wprintf(c_string_resource(3897).c_str(), 4 * indent, creating_track ? c_string_resource(0x139b) : c_string_resource(3895), track_name);
			file_reference_copy(&import_file, file);
			import_sound_from_file(&import_file, NONE, indent + 1);

			if (!import_sound_globals.error && import_sound_globals.tag_saved)
			{
				tag_reference_set(&track->loop_sound, SOUND_DEFINITION_TAG, import_sound_globals.tag_name);
			}
		}
		else
		{
			import_sound_globals.error = "couldn't add stem";
		}
	}
}

/* The files of a piece of music are named after it and after the speakers they are for: name_front, name_rear. */
static char const *music_stem_get_speaker_name(char const *music_name, char const *stem_name)
{
	char const *separator = strrchr(stem_name, '_');
	char const *speaker_name;

	if (separator && strstr(stem_name, music_name))
	{
		speaker_name = separator + 1;
	}
	else
	{
		speaker_name = NULL;
	}

	return speaker_name;
}

void reimport_sound_tag(unsigned long group_tag, char const *name)
{
	if (group_tag == SOUND_DEFINITION_TAG)
	{
		long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (tag_index != NONE)
		{
			sound_definition *sound = sound_definition_get(tag_index);

			import_sound_globals.class_index = NONE;
			import_sound_globals.reimporting = true;

			bool single_file = sound_is_single_file(tag_index);

			if (single_file)
			{
				s_file_reference sound_reference;

				if (file_reference_from_sound_tag(tag_index, &sound_reference, false))
				{
					import_sound_from_file(&sound_reference, tag_index, 0);
				}
				else
				{
					single_file = false;
					print_and_clear_error(0);
					error(_error_silent, c_string_resource(3898).c_str());
				}
			}

			if (!single_file)
			{
				s_file_reference sound_reference;

				if (file_reference_from_sound_tag(tag_index, &sound_reference, true))
				{
					import_sound_from_directory(&sound_reference, tag_index, 0);
				}
				else
				{
					import_sound_globals.error = "could not find source directory for this tag";
				}
			}
		}
	}

	if (import_sound_globals.error)
	{
		print_and_clear_error(0);
	}

	string_id_reset();
	tag_groups_unload_all();
}

static void import_pitch_range_from_directory(long tag_index, s_file_reference const *directory, char const *name, long indent)
{
	/* an original bug: lost at once, and at the end the definition of the tag is deleted in its place */
	sound_definition *sound = new sound_definition;
	short pitch_range_index;

	sound = sound_definition_get(tag_index);
	pitch_range_index = NONE;

	if (!name)
	{
		if (sound->pitch_ranges.count == 1)
		{
			pitch_range_index = 0;
		}
		else if (sound->pitch_ranges.count > 1)
		{
			IMPORT_SOUND_ERROR("cannot import a sound without pitch ranges over an old sound with pitch ranges.");
		}
	}
	else
	{
		pitch_range_index = sound_find_pitch_range_with_name(sound, name);
	}

	if (!import_sound_globals.error)
	{
		char range_name[TAG_STRING_LENGTH + 1];

		SET_FLAG(sound->flags, _sound_definition_linked_permutations_bit, true);
		csstrnzcpy(range_name, name ? name : default_name, sizeof(range_name));
		wprintf(c_string_resource(3899).c_str(), 4 * indent, pitch_range_index == NONE ? c_string_resource(0x139b) : c_string_resource(3895), range_name);

		if (pitch_range_index == NONE)
		{
			pitch_range_index = (short)tag_block_add_element(&sound->pitch_ranges);
		}

		if (pitch_range_index != NONE)
		{
			s_file_reference *files = new s_file_reference[MAXIMUM_FILES_PER_SOUND_DIRECTORY];
			s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
			long file_count = find_files(0, directory, MAXIMUM_FILES_PER_SOUND_DIRECTORY, files);
			long unused = 0; // the original has a variable here that is not used

			range->name = string_id_new(range_name);

			unsigned long unused_permutation_flags = NONE;

			// delete the permutations whose files are gone
			for (long file_index = 0; file_index < file_count; file_index++)
			{
				s_file_reference *file = &files[file_index];

				if (file_is_sound(file))
				{
					char filename[k_maximum_filename_length];

					file_reference_get_name(file, FLAG(_name_filename_bit), filename);
					csstrnlwr(filename, sizeof(filename));

					long permutation_index = tag_block_find_element_with_name(&range->permutations, filename);

					if (permutation_index != NONE)
					{
						SET_FLAG(unused_permutation_flags, permutation_index, false);
					}
				}
			}

			tag_block_delete_elements_and_adjust_indexes(tag_index, &range->permutations, &unused_permutation_flags);

			for (long file_index = 0; file_index < file_count; file_index++)
			{
				s_file_reference *file = &files[file_index];

				if (file_is_sound(file))
				{
					import_permutation_from_file(tag_index, pitch_range_index, file, indent);
				}
			}

			delete[] files;
		}
		else
		{
			IMPORT_SOUND_ERROR("couldn't create pitch range.");
		}
	}

	delete sound;
}

static long import_sound_begin(s_file_reference const *reference, unsigned long group_tag, unsigned long flags, long indent)
{
	long tag_index;
	char name[k_maximum_filename_length];
	char const *tag_name;

	file_reference_get_name(reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), name);
	csstrnlwr(name, sizeof(name));

	if (TEST_FLAG(flags, _import_sound_add_directory_name_bit))
	{
		char tag_file_name[k_maximum_filename_length] = "\\";

		csstrnzcat(tag_file_name, tag_name_strip_path(name), sizeof(tag_file_name));
		csstrnzcat(name, tag_file_name, sizeof(name));
	}

	// without the data directory
	tag_name = &name[strlen(data_directory_name) + 1];
	wprintf(c_string_resource(3900).c_str(), 4 * indent, c_string_converter(tag_name).get_wide(), tag_group_get(group_tag)->name);

	tag_index = tag_load(group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	import_sound_globals.new_tag = tag_index == NONE;

	if (tag_index == NONE)
	{
		tag_index = tag_new(group_tag, tag_name);
	}

	if (file_is_wma(reference))
	{
		import_sound_globals.compression = _sound_compression_wma;
	}
	else
	{
		import_sound_globals.compression = _sound_compression_xbox_adpcm;
	}

	import_sound_globals.encoding = NONE;
	import_sound_globals.sample_rate = NONE;
	import_sound_globals.tag_saved = false;

	if (tag_index == NONE)
	{
		import_sound_globals.error = "couldn't create tag.";
	}

	return tag_index;
}

static void import_sound_end(long tag_index)
{
	if (tag_index != NONE)
	{
		if (!import_sound_globals.error)
		{
			check_sound(tag_index);
		}

		if (!import_sound_globals.error)
		{
			switch (tag_get_group_tag(tag_index))
			{
				case SOUND_DEFINITION_TAG:
				{
					sound_definition *sound = sound_definition_get(tag_index);

					sound->encoding = (e_sound_encoding)(import_sound_globals.encoding == NONE ? _sound_encoding_mono : import_sound_globals.encoding);
					sound->compression = (e_sound_compression)import_sound_globals.compression;
					sound->sample_rate = (e_sound_sample_rate)import_sound_globals.sample_rate;
					delete_unused_permutation_infos(tag_index);
					break;
				}
			}

			tag_save(tag_index);
			csstrnzcpy(import_sound_globals.tag_name, tag_get_name(tag_index), sizeof(import_sound_globals.tag_name));
			import_sound_globals.tag_saved = true;
		}
		else
		{
			error(_error_silent, c_string_resource(3901).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
		}

		tag_unload(tag_index);
	}
}

static void check_sound(long tag_index)
{
	switch (tag_get_group_tag(tag_index))
	{
		case SOUND_DEFINITION_TAG:
		{
			sound_definition *sound = sound_definition_get(tag_index);
			long permutation_count = 0;

			for (long pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
			{
				permutation_count += sound_definition_get_pitch_range(sound, pitch_range_index)->permutations.count;
			}

			if (permutation_count == 0)
			{
				import_sound_globals.error = "sound imported with no permutations... (the sound tag will not be saved)";
			}
			break;
		}
	}
}

static void delete_unused_permutation_infos(long tag_index)
{
	sound_definition *sound = sound_definition_get(tag_index);
	c_static_flags<MAXIMUM_PERMUTATION_INFOS_PER_SOUND> orphaned_info_elements;

	orphaned_info_elements.set_all();

	for (long pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
	{
		s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);

		for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
		{
			s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

			orphaned_info_elements.set(permutation->permutation_info_index, false);
		}
	}

	s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);

	tag_block_delete_elements_and_adjust_indexes(tag_index, &extra_info->language_permutation_infos, orphaned_info_elements.get_bits_direct());
}

/* Imports the file and the files of the same name in the data directories of the other languages. */
static void import_permutation_from_file(long tag_index, short pitch_range_index, s_file_reference const *file, long indent)
{
	sound_definition *sound = sound_definition_get(tag_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	char filename[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_filename_bit), filename);
	csstrnlwr(filename, sizeof(filename));

	if (import_permutation_language_from_file(tag_index, pitch_range_index, file, k_first_language, indent)
		&& sound_class_get_default(sound->class_index)->is_multilingual())
	{
		for (e_language language = k_first_language; language < k_language_count; ++language)
		{
			if (language != k_language_default)
			{
				s_file_reference language_permutation_file;

				file_reference_create_localized(file, &language_permutation_file, language);

				if (file_exists(&language_permutation_file))
				{
					console_printf("%*simporting %s permutation", 4 * indent, "", get_language_display_name(language));

					if (!import_permutation_language_from_file(tag_index, pitch_range_index, &language_permutation_file, language, indent + 1))
					{
						char full_filename[k_maximum_filename_length];

						error(_error_silent, c_string_resource(3902).c_str(), c_string_converter(get_language_display_name(language)).get_wide(), c_string_converter(file_reference_get_fullpath(&language_permutation_file, full_filename)).get_wide(), import_sound_globals.error);
					}
				}
				else
				{
					s_file_reference language_permutation_directory;

					console_printf("%*s%s permutation does not exist", 4 * indent, "", get_language_display_name(language));
					file_reference_create(&language_permutation_directory, NONE);
					file_reference_copy(&language_permutation_directory, &language_permutation_file);
					file_reference_remove_name(&language_permutation_directory);

					if (file_exists(&language_permutation_directory))
					{
						delete_permutation_language(tag_index, pitch_range_index, &language_permutation_file, language, indent);
					}
				}

				import_sound_globals.error = NULL;
			}
		}
	}
}

/* The file of another language: the same path below the data directory of that language. */
static void file_reference_create_localized(s_file_reference const *original_file_reference, s_file_reference *out_file_reference, e_language language)
{
	char language_directory[k_maximum_filename_length];
	char original_path[k_maximum_filename_length];

	match_assert(THIS_FILE, 1227, original_file_reference);
	match_assert(THIS_FILE, 1228, out_file_reference);

	get_localized_data_directory_name(language, language_directory, sizeof(language_directory));
	file_reference_get_fullpath(original_file_reference, original_path);

	c_static_string<k_maximum_filename_length> new_language_path;

	new_language_path.print("%s%s", language_directory, strchr(original_path, '\\'));
	file_reference_create_from_path(out_file_reference, new_language_path.get_string(), false);
}

static bool import_permutation_language_from_file(long tag_index, short pitch_range_index, s_file_reference const *file, e_language language, long indent)
{
	bool success = false;
	sound_definition *sound = sound_definition_get(tag_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	char filename[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_filename_bit), filename);
	csstrnlwr(filename, sizeof(filename));

	if (!file_is_wma(file))
	{
		sound_file_info info;

		if (sound_file_info_get(&info, (s_file_reference *)file))
		{
			short sample_rate_index;
			short sample_rate = NONE;

			for (sample_rate_index = 0; sample_rate_index < NUMBER_OF_SOUND_SAMPLE_RATES; sample_rate_index++)
			{
				if (info.samples_per_second == sound_samples_per_second(sample_rate_index))
				{
					sample_rate = sample_rate_index == _sound_sample_rate_32k ? _sound_sample_rate_44k : sample_rate_index;
					break;
				}
			}

			if (import_sound_globals.sample_rate == NONE || import_sound_globals.sample_rate == sample_rate)
			{
				import_sound_globals.sample_rate = sample_rate;

				if (info.significant_bits_per_sample == 16)
				{
					short encoding;

					switch (info.channel_count)
					{
						case 1:
							encoding = _sound_encoding_mono;
							break;
						case 2:
							encoding = _sound_encoding_stereo;
							break;
						default:
							encoding = NONE;
							break;
					}

					if (encoding != NONE)
					{
						byte *data = import_sound_globals.buffer;
						long data_length = 0;

						if (import_sound_globals.encoding == NONE)
						{
							import_sound_globals.encoding = encoding;
						}

						if (sound_raw_sample_data_get((s_file_reference *)file, &info, &data_length, NULL)
							&& data_length <= MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE
							&& sound_raw_sample_data_get((s_file_reference *)file, &info, &data_length, data))
						{
							bool resampled = false;
							real sample_rate_scale = 1.0f;

							if (info.samples_per_second == 32000)
							{
								match_vassert(THIS_FILE, 1320, import_sound_globals.resample_buffer, "can't allocate scratch space for sound resampling");

								long resample_size = MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE;

								if (resample_audio_data(data, data_length, encoding, 32000, 44100, import_sound_globals.resample_buffer, &resample_size))
								{
									info.samples_per_second = 44100;
									data_length = resample_size;
									resampled = true;
									sample_rate_scale = 44100.0f / 32000.0f;
									data = import_sound_globals.resample_buffer;
								}
								else
								{
									error(_error_silent, c_string_resource(3903).c_str());
								}
							}

							if (info.samples_per_second == sound_samples_per_second(sample_rate))
							{
								short permutation_index = import_permutation_from_samples(tag_index, pitch_range_index, (s_file_reference *)file, &info, encoding, sample_rate, data, data_length, filename, language, indent + 1, resampled, sample_rate_scale);

								if (permutation_index != NONE && sound_class_get_default(sound->class_index)->is_speech())
								{
									import_permutation_lipsync(file, sound_definition_get_permutation_raw_info(tag_index, sound_pitch_range_get_permutation(range, permutation_index)->permutation_info_index, language), data, data_length, encoding);
									import_permutation_mouth_data(sound_definition_get_permutation_raw_info(tag_index, sound_pitch_range_get_permutation(range, permutation_index)->permutation_info_index, language), data, data_length, encoding);
								}

								success = true;
							}
							else
							{
								IMPORT_SOUND_ERROR("all permutations must have the same sample rate; failed to resample 32 KHz to 44.1 KHz.");
							}
						}
					}
					else
					{
						IMPORT_SOUND_ERROR("channel must be mono or stereo.");
					}
				}
				else
				{
					IMPORT_SOUND_ERROR("sound must be 16-bit.");
				}
			}
			else
			{
				IMPORT_SOUND_ERROR("all permutations must have the same sample rate.");
			}
		}
		else
		{
			if (!import_sound_globals.error)
			{
				if (!file_exists(file))
				{
					import_sound_globals.error = "source file doesn't exist.";
				}
				else
				{
					import_sound_globals.error = "error reading from file";
				}
			}
		}
	}
	else
	{
		/* an original bug: lost at once */
		sound_definition *sound = new sound_definition;

		sound = sound_definition_get(tag_index);

		s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
		short permutation_index = find_or_create_permutation(tag_index, pitch_range_index, filename, language, indent);

		if (permutation_index != NONE)
		{
			s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
			s_sound_permutation_raw_info *raw_info = sound_definition_get_current_permutation_raw_info(tag_index, permutation->permutation_info_index);

			tag_data_resize(&raw_info->mouth_data, 0);
			tag_block_delete_all_elements(&raw_info->markers);
			import_sound_globals.sample_rate = _sound_sample_rate_44k;

			if (import_sound_globals.encoding == NONE)
			{
				import_sound_globals.encoding = 2;
			}

			if (import_sound_globals.encoding == NONE || import_sound_globals.encoding == 2)
			{
				if (import_wma_data(file, raw_info))
				{
					success = true;
				}
				else
				{
					IMPORT_SOUND_ERROR("couldn't read in wma data");
				}
			}
			else
			{
				IMPORT_SOUND_ERROR("all permutations must have the same encoding. (mono or stereo)");
			}

			if (import_sound_globals.error && language == k_language_default)
			{
				tag_block_delete_element(&range->permutations, permutation_index);
				permutation_index = NONE;
			}
		}
		else
		{
			IMPORT_SOUND_ERROR("couldn't create permutation.");
		}
	}

	return success;
}

/* The data of the tag: a header with the format of the wave, the format itself and the compressed samples. */
static bool import_wma_data(s_file_reference const *file, s_sound_permutation_raw_info *raw_info)
{
	bool success = true;
	IWMStreamConfig *pStreamConfig = NULL;
	IWMMediaProps *pMediaProps = NULL;
	IWMProfile *pProfile = NULL;
	IWMSyncReader *pReader = NULL;
	INSSBuffer *pSample = NULL;
	byte *media_type_buffer = NULL;
	bool reader_open = false;
	s_asf_header asf_header = { 0 };
	bool com_initialized = false;
	HRESULT result;

	result = CoInitialize(NULL);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to initialize COM");
	}

	com_initialized = true;
	result = WMCreateSyncReader(NULL, 0, &pReader);

	if (FAILED(result))
	{
		success = false;
		import_sound_globals.error = "failed to create WMSyncReader";
		pReader = NULL;
		goto done;
	}

	char fullpath[MAX_PATH + 1];

	file_reference_get_fullpath(file, fullpath);

	wchar_t wfullpath[MAX_PATH + 1];
	int wfullpath_length = MultiByteToWideChar(CP_ACP, 0, fullpath, -1, wfullpath, MAX_PATH + 1);

	if (wfullpath_length == 0)
	{
		WMA_IMPORT_ERROR("failed to convert filename from ANSI to Unicode");
	}

	result = pReader->Open(wfullpath);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to open wma file in WMSyncReader");
	}

	reader_open = true;

	WORD audio_stream = 1;
	WMT_STREAM_SELECTION wmtSS = WMT_ON;

	result = pReader->SetStreamsSelected(1, &audio_stream, &wmtSS);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to select audio stream");
	}

	result = pReader->SetReadStreamSamples(audio_stream, TRUE);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to set read compressed samples");
	}

	result = pReader->QueryInterface(IID_IWMProfile, (void **)&pProfile);

	if (FAILED(result))
	{
		pProfile = NULL;
		success = false;
		import_sound_globals.error = "failed to get WMProfile";
		goto done;
	}

	result = pProfile->GetStream(0, &pStreamConfig);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to get Media StreamConfig");
	}

	result = pStreamConfig->QueryInterface(IID_IWMMediaProps, (void **)&pMediaProps);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to get MediaProps");
	}

	DWORD cbType = 0;

	result = pMediaProps->GetMediaType(NULL, &cbType);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to get MediaType");
	}

	media_type_buffer = new byte[cbType];

	if (!media_type_buffer)
	{
		WMA_IMPORT_ERROR("Out of memory");
	}

	csmemset(media_type_buffer, 0, cbType);
	result = pMediaProps->GetMediaType((WM_MEDIA_TYPE *)media_type_buffer, &cbType);

	if (FAILED(result))
	{
		WMA_IMPORT_ERROR("failed to get MediaType");
	}

	WM_MEDIA_TYPE *media_type = (WM_MEDIA_TYPE *)media_type_buffer;

	asf_header.majortype = media_type->majortype;
	asf_header.subtype = media_type->subtype;
	asf_header.bFixedSizeSamples = media_type->bFixedSizeSamples;
	asf_header.bTemporalCompression = media_type->bTemporalCompression;
	asf_header.lSampleSize = media_type->lSampleSize;
	asf_header.formattype = media_type->formattype;
	asf_header.cbFormat = media_type->cbFormat;

	if (asf_header.cbFormat > 256)
	{
		WMA_IMPORT_ERROR("format descriptor is unexpectedly large");
	}

	byte *buffer = import_sound_globals.buffer;
	unsigned long space_left = MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE;
	long size = 0;

	csmemcpy(buffer + size, &asf_header, sizeof(asf_header));
	space_left -= sizeof(asf_header);
	size += sizeof(asf_header);
	csmemcpy(buffer + size, media_type->pbFormat, media_type->cbFormat);
	space_left -= media_type->cbFormat;
	size += media_type->cbFormat;

	for (;;)
	{
		QWORD cnsSampleTime = 0;
		QWORD cnsDuration = 0;
		DWORD dwFlags = 0;
		DWORD dwOutputNum = 0;
		WORD wStreamNum = 0;

		result = pReader->GetNextSample(audio_stream, &pSample, &cnsSampleTime, &cnsDuration, &dwFlags, &dwOutputNum, &wStreamNum);

		if (FAILED(result))
		{
			pSample = NULL;

			if (result == NS_E_NO_MORE_SAMPLES)
			{
				result = S_OK;
				break;
			}

			WMA_IMPORT_ERROR("failed to read a sample");
		}

		BYTE *p = NULL;
		DWORD len = 0;

		result = pSample->GetBufferAndLength(&p, &len);

		if (FAILED(result))
		{
			WMA_IMPORT_ERROR("failed to fetch sample buffer");
		}

		if (len % media_type->lSampleSize != 0)
		{
			WMA_IMPORT_ERROR("sound sample size is wrong");
		}

		if (space_left <= len)
		{
			WMA_IMPORT_ERROR("sound too large to import");
		}

		csmemcpy(buffer + size, p, len);
		size += len;
		space_left -= len;
		pSample->Release();
		pSample = NULL;
	}

	if (size > MAXIMUM_SOUND_DATA_SIZE)
	{
		WMA_IMPORT_ERROR("sound sample size too large for game");
	}

	if (!tag_data_resize(&raw_info->samples, size))
	{
		WMA_IMPORT_ERROR("couldn't allocate tag_data");
	}

	csmemcpy(tag_data_get_address(&raw_info->samples), import_sound_globals.buffer, raw_info->samples.size);

done:
	if (media_type_buffer)
	{
		delete[] media_type_buffer;
		media_type_buffer = NULL;
	}

	if (pSample)
	{
		pSample->Release();
		pSample = NULL;
	}

	if (pMediaProps)
	{
		pMediaProps->Release();
		pMediaProps = NULL;
	}

	if (pStreamConfig)
	{
		pStreamConfig->Release();
		pStreamConfig = NULL;
	}

	if (pProfile)
	{
		pProfile->Release();
		pProfile = NULL;
	}

	if (reader_open)
	{
		pReader->Close();
		reader_open = false;
	}

	if (pReader)
	{
		pReader->Release();
		pReader = NULL;
	}

	if (com_initialized)
	{
		CoUninitialize();
		com_initialized = false;
	}

	return success;
}

static void delete_permutation_language(long tag_index, short pitch_range_index, s_file_reference const *file, e_language language, long indent)
{
	char permutation_name[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_filename_bit), permutation_name);
	csstrnlwr(permutation_name, sizeof(permutation_name));

	sound_definition *sound = sound_definition_get(tag_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	short permutation_index = sound_pitch_range_find_permutation_with_name(range, permutation_name);

	if (permutation_index != NONE)
	{
		s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
		s_sound_definition_language_permutation_info *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);

		for (long raw_info_index = 0; raw_info_index < permutation_info->raw_infos.count; raw_info_index++)
		{
			s_sound_permutation_raw_info const *raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, raw_info_index, s_sound_permutation_raw_info);

			if (raw_info->language == language)
			{
				console_printf("%*s deleting old %s permutation", 4 * indent, "", get_language_display_name(language));
				tag_block_delete_element_and_adjust_indexes(tag_index, &permutation_info->raw_infos, raw_info_index);
				break;
			}
		}
	}
}

static short import_permutation_from_samples(long tag_index, short pitch_range_index, s_file_reference *file, sound_file_info const *info, short encoding, short sample_rate, byte *data, long size, char const *name, e_language language, long indent, bool resampled, real sample_rate_scale)
{
	sound_definition *sound = sound_definition_get(tag_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	short permutation_index = find_or_create_permutation(tag_index, pitch_range_index, name, language, indent);

	if (permutation_index != NONE)
	{
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
		s_sound_permutation_raw_info *raw_info = sound_definition_get_permutation_raw_info(tag_index, permutation->permutation_info_index, language);

		tag_data_resize(&raw_info->mouth_data, 0);
		tag_data_resize(&raw_info->lipsync_data, 0);

		{
			array_template<sound_file_marker> markers;

			if (sound_file_markers_get(file, &markers))
			{
				tag_block_resize(&raw_info->markers, markers.count);

				for (long marker_index = 0; marker_index < markers.count; marker_index++)
				{
					s_sound_permutation_marker *marker = TAG_BLOCK_GET_ELEMENT(&raw_info->markers, marker_index, s_sound_permutation_marker);
					sound_file_marker *file_marker = &markers.element(marker_index);

					marker->marker_id = file_marker->id;
					marker->name = string_id_new(file_marker->name);

					if (resampled)
					{
						marker->sample_offset = PIN(real_to_long_round((unsigned long)file_marker->position * sample_rate_scale), 0, size / 2);
					}
					else
					{
						marker->sample_offset = file_marker->position;
					}
				}
			}
			else
			{
				tag_block_delete_all_elements(&raw_info->markers);
			}
		}

		if (import_sound_globals.encoding == NONE || import_sound_globals.encoding == encoding)
		{
			long sample_count = size / 2;
			short *samples = (short *)sound_wrap_seamless(data, size);
			long uncompressed_size;

			if (TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit) || raw_info->markers.count > 0)
			{
				cut_samples_to_block_size(samples, &sample_count, (s_sound_permutation_marker *)tag_block_get_address(&raw_info->markers), raw_info->markers.count, info->channel_count * ADPCM_SAMPLES_PER_BLOCK, info->channel_count);
			}
			else
			{
				extend_samples_to_block_size(samples, &sample_count, info->channel_count * ADPCM_SAMPLES_PER_BLOCK);
			}

			uncompressed_size = sample_count * sizeof(short);
			raw_info->compression = import_sound_globals.compression;

			switch (import_sound_globals.compression)
			{
				case _sound_compression_none_le:
					if (tag_data_resize(&raw_info->samples, uncompressed_size))
					{
						csmemcpy(tag_data_get_address(&raw_info->samples), samples, uncompressed_size);
					}
					else
					{
						IMPORT_SOUND_ERROR("couldn't allocate tag_data");
					}
					break;
				case _sound_compression_xbox_adpcm:
				{
					long compressed_size = compress_audio_data(samples, sample_count, encoding, sample_rate, import_sound_globals.compressed_buffer, TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit), TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit));

					if (uncompressed_size * ((real)ADPCM_BLOCK_SIZE / (ADPCM_SAMPLES_PER_BLOCK * sizeof(short))) > MAXIMUM_SOUND_DATA_SIZE)
					{
						error(_error_silent, c_string_resource(3904).c_str(), permutation->import_name);
					}

					if (tag_data_resize(&raw_info->samples, compressed_size))
					{
						csmemcpy(tag_data_get_pointer(&raw_info->samples, 0, compressed_size), import_sound_globals.compressed_buffer, compressed_size);
					}
					else
					{
						IMPORT_SOUND_ERROR("couldn't allocate tag_data");
					}
					break;
				}
				default:
					match_vassert(THIS_FILE, 1922, false, "invalid compression type");
					break;
			}
		}
		else
		{
			IMPORT_SOUND_ERROR("all permutations must have the same encoding. (mono or stereo)");
		}

		if (import_sound_globals.error && language == k_language_default)
		{
			tag_block_delete_element(&range->permutations, permutation_index);
			permutation_index = NONE;
		}
	}
	else
	{
		IMPORT_SOUND_ERROR("couldn't create permutation.");
	}

	return permutation_index;
}

static byte *sound_wrap_seamless(byte *data, long size)
{
	match_assert(THIS_FILE, 986, size+2*SEAMLESS_LEAD_IN_BYTES<=MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE);

	byte *seamless_data = data + SEAMLESS_LEAD_IN_BYTES;

	csmemmove(seamless_data, data, size);

	if (size >= SEAMLESS_LEAD_IN_BYTES)
	{
		csmemcpy(seamless_data + size, seamless_data, SEAMLESS_LEAD_IN_BYTES);
		csmemcpy(data, seamless_data + size - SEAMLESS_LEAD_IN_BYTES, SEAMLESS_LEAD_IN_BYTES);
	}
	else
	{
		unsigned short missing_bytes = SEAMLESS_LEAD_IN_BYTES - size;

		csmemcpy(seamless_data + size, seamless_data, size);
		csmemset(seamless_data + size + size, 0, missing_bytes);
		csmemset(data, 0, missing_bytes);
		csmemcpy(data + missing_bytes, seamless_data, size);
	}

	return seamless_data;
}

static short find_or_create_permutation(long tag_index, short pitch_range_index, char const *name, e_language language, long indent)
{
	sound_definition *sound = sound_definition_get(tag_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	short permutation_index = NONE;
	char permutation_name[TAG_STRING_LENGTH + 1];

	csstrnzcpy(permutation_name, name ? name : default_name, sizeof(permutation_name));
	permutation_index = sound_pitch_range_find_permutation_with_name(range, permutation_name);
	wprintf(c_string_resource(3905).c_str(), 4 * indent, permutation_index == NONE ? c_string_resource(0x139b) : c_string_resource(3895), permutation_name);

	if (permutation_index == NONE && range->permutations.count < MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE)
	{
		match_assert(THIS_FILE, 1969, language==k_language_default);
		permutation_index = (short)tag_block_add_element(&range->permutations);
	}

	if (permutation_index != NONE)
	{
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

		if (language == k_language_default)
		{
			permutation->import_name = string_id_new(permutation_name);
			match_assert(THIS_FILE, 1982, permutation->import_name!=_string_id_empty_string);
		}
		else
		{
			match_assert(THIS_FILE, 1986, permutation->import_name==string_id_exists(permutation_name));
		}

		if (permutation->permutation_info_index == NONE)
		{
			s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);

			permutation->permutation_info_index = (short)tag_block_add_element(&extra_info->language_permutation_infos);
		}

		if (permutation->permutation_info_index != NONE)
		{
			s_sound_permutation_raw_info *raw_info = sound_definition_try_and_get_permutation_raw_info(tag_index, permutation->permutation_info_index, language);

			if (!raw_info)
			{
				s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);
				s_sound_definition_language_permutation_info *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);
				long raw_info_index = tag_block_add_element(&permutation_info->raw_infos);

				if (raw_info_index != NONE)
				{
					s_sound_permutation_raw_info *new_raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, raw_info_index, s_sound_permutation_raw_info);

					new_raw_info->language = language;
					console_printf("%*sadding language %s", 4 * indent, "", get_language_display_name(language));
				}
				else
				{
					permutation_index = NONE;
					import_sound_globals.error = "couldn't add language to sound permutation";
				}
			}
		}
	}

	return permutation_index;
}

static short sound_find_pitch_range_with_name(sound_definition const *sound, char const *name)
{
	short pitch_range_index = (short)tag_block_find_element_with_name(&sound->pitch_ranges, name);

	return pitch_range_index;
}

static short sound_pitch_range_find_permutation_with_name(s_sound_pitch_range const *range, char const *name)
{
	short permutation_index = (short)tag_block_find_element_with_name(&range->permutations, name);

	return permutation_index;
}

static void import_permutation_lipsync(s_file_reference const *file, s_sound_permutation_raw_info *raw_info, void *data, long size, short encoding)
{
	if (file && raw_info)
	{
		import_lipsync_track(file, &raw_info->lipsync_data);
	}
}

static void import_permutation_mouth_data(s_sound_permutation_raw_info *permutation_info, void *data, long size, short encoding)
{
	long sample_count = size / 2;
	long samples_per_tick = sound_samples_per_second(_sound_sample_rate_44k) / MOUTH_DATA_TICKS_PER_SECOND;

	if (encoding == _sound_encoding_stereo)
	{
		samples_per_tick *= 2;
	}

	if (tag_data_resize(&permutation_info->mouth_data, (long)ceil((real)sample_count / samples_per_tick)))
	{
		short tick_index;
		short const *sample = (short const *)data;
		real average = 0.0f;
		real maximum = REAL_MIN;
		real minimum = REAL_MAX;

		for (tick_index = 0; tick_index < permutation_info->mouth_data.size; tick_index++)
		{
			byte *mouth_aperture = sound_permutation_get_mouth_aperture(permutation_info, tick_index);
			real sum = 0.0f;
			short sample_index;

			for (sample_index = 0; sample_index < samples_per_tick && sample < (short const *)((byte *)data + size); sample_index++)
			{
				sum += abs(*sample);
				sample++;
			}

			*mouth_aperture = (byte)(sum * UNSIGNED_CHAR_MAX / (sample_index * SHORT_MAX));
			average += *mouth_aperture;

			if (*mouth_aperture > maximum)
			{
				maximum = *mouth_aperture;
			}

			if (*mouth_aperture < minimum)
			{
				minimum = *mouth_aperture;
			}
		}

		average /= permutation_info->mouth_data.size;
		minimum = PIN(average - (maximum - average), 0.0f, 255.0f);
		maximum = (maximum + average) * 0.5f;

		for (tick_index = 0; tick_index < permutation_info->mouth_data.size; tick_index++)
		{
			byte *mouth_aperture = sound_permutation_get_mouth_aperture(permutation_info, tick_index);

			*mouth_aperture = (byte)PIN((*mouth_aperture - minimum) / MAX(maximum - minimum, MINIMUM_MOUTH_APERTURE_RANGE) * 255.0f, 0.0f, 255.0f);
		}
	}
}

static void extend_samples_to_block_size(short *samples, long *sample_count, short block_size)
{
	long block_count = (*sample_count + block_size - 1) / block_size;
	long new_sample_count = block_size * block_count;
	long added_sample_count = new_sample_count - *sample_count;

	if (added_sample_count != 0)
	{
		csmemset(&samples[*sample_count], 0, added_sample_count * sizeof(short));
	}

	*sample_count = new_sample_count;
}

/* Every part between two markers gets whole blocks: frames are dropped all over the part. */
static void cut_samples_to_block_size(short *samples, long *in_out_sample_count, s_sound_permutation_marker *markers, long marker_count, short block_size, short channel_count)
{
	short frame_size = channel_count * sizeof(short);
	long frame_count = *in_out_sample_count / channel_count;

	match_assert(THIS_FILE, 2214, *in_out_sample_count%channel_count==0);

	long input_frame_index = 0;
	long output_frame_index = 0;
	byte *output = (byte *)samples;
	byte *input = (byte *)samples;

	for (long marker_index = 0; marker_index < marker_count + 1; marker_index++)
	{
		long part_frame_count = (marker_index < marker_count ? markers[marker_index].sample_offset : frame_count) - input_frame_index;
		long block_count = part_frame_count / block_size;
		long new_part_frame_count = block_size * block_count;
		long dropped_frame_count = part_frame_count - new_part_frame_count;

		if (dropped_frame_count != 0 || marker_index < marker_count)
		{
			long interval = dropped_frame_count == 0 ? LONG_MAX : part_frame_count / dropped_frame_count;
			byte *input_iterator = input + frame_size * input_frame_index;
			byte *output_iterator = output + frame_size * output_frame_index;

			match_assert(THIS_FILE, 2245, input_iterator>=output_iterator);

			for (long frame_index = 0; frame_index < part_frame_count; frame_index++)
			{
				if (frame_index % interval != interval - 1)
				{
					csmemmove(output_iterator, input_iterator, frame_size);
					output_iterator += frame_size;
				}

				input_iterator += frame_size;
			}
		}

		input_frame_index += part_frame_count;
		output_frame_index += new_part_frame_count;

		if (marker_index < marker_count)
		{
			markers[marker_index].sample_offset = output_frame_index;
		}
	}

	for (long marker_index = 0; marker_index < marker_count; marker_index++)
	{
		long fade_sample_index = channel_count * (markers[marker_index].sample_offset - CROSSFADE_FRAME_COUNT);
		short *fade_out = &samples[fade_sample_index];
		short *samples_end = &samples[channel_count * output_frame_index];

		crossfade_samples(channel_count, CROSSFADE_FRAME_COUNT, fade_out, samples_end - channel_count * CROSSFADE_FRAME_COUNT, fade_out);
		crossfade_samples(channel_count, CROSSFADE_FRAME_COUNT, samples, fade_out + channel_count * CROSSFADE_FRAME_COUNT, fade_out + channel_count * CROSSFADE_FRAME_COUNT);
	}

	csmemmove((byte *)samples + frame_size * output_frame_index, (byte *)samples + frame_size * frame_count, SEAMLESS_LEAD_IN_BYTES);
	*in_out_sample_count = channel_count * output_frame_index;
}

static void crossfade_samples(long channel_count, long frame_count, short const *from, short const *to, short *destination)
{
	for (long sample_index = 0; sample_index < channel_count * frame_count; sample_index++)
	{
		real t = (real)(sample_index / channel_count) / frame_count;
		short *destination_sample = &destination[sample_index];
		short const *from_sample = &from[sample_index];
		short const *to_sample = &to[sample_index];
		long sample = (long)interpolate_linear(*from_sample, *to_sample, t);

		sample = PIN(sample, SHORT_MIN, SHORT_MAX);
		*destination_sample = (short)sample;
	}
}

static void load_acm_driver(void)
{
	if (!import_sound_globals.acm_driver_module)
	{
		wchar_t buffer[MAX_PATH + 1];

		import_sound_globals.acm_driver_module = LoadLibraryW(L"bin\\xbadpcm.acm");
		GetModuleFileNameW(import_sound_globals.acm_driver_module, buffer, MAX_PATH);

		if (import_sound_globals.acm_driver_module)
		{
			FARPROC driver_proc = GetProcAddress(import_sound_globals.acm_driver_module, "DriverProc");

			if (driver_proc)
			{
				HACMDRIVERID driver_id = NULL;
				MMRESULT result = acmDriverAddW(&driver_id, import_sound_globals.acm_driver_module, (LPARAM)driver_proc, 0, ACM_DRIVERADDF_FUNCTION);
			}
		}
	}
}

static BOOL CALLBACK adpcm_format_enum_callback(HACMDRIVERID driver, LPACMFORMATDETAILSW format_details, DWORD instance, DWORD support_flags)
{
	bool result = false;

	return result;
}

long compress_audio_data(void *data, long sample_count, short encoding, short sample_rate, void *compressed_data, bool lead_in, bool lead_out)
{
	long compressed_size = 0;
	MMRESULT result;
	HACMSTREAM stream;
	WAVEFORMATEX uncompressed_format;
	byte compressed_format_storage[sizeof(WAVEFORMATEX) + MAXIMUM_WAVE_FORMAT_EXTRA_BYTES];
	WAVEFORMATEX *compressed_format = (WAVEFORMATEX *)compressed_format_storage;

	uncompressed_format.wFormatTag = WAVE_FORMAT_PCM;
	uncompressed_format.wBitsPerSample = 16;
	uncompressed_format.nChannels = encoding == _sound_encoding_stereo ? 2 : 1;
	uncompressed_format.nBlockAlign = uncompressed_format.wBitsPerSample / CHAR_BIT * uncompressed_format.nChannels;
	uncompressed_format.nSamplesPerSec = sound_samples_per_second(sample_rate);
	uncompressed_format.nAvgBytesPerSec = sound_samples_per_second(sample_rate) * uncompressed_format.nBlockAlign;
	uncompressed_format.cbSize = 0;
	*compressed_format = uncompressed_format;

	ACMFORMATDETAILSW format_details;

	csmemset(&format_details, 0, sizeof(format_details));
	format_details.cbStruct = sizeof(format_details);
	format_details.dwFormatIndex = 1;
	format_details.dwFormatTag = WAVE_FORMAT_ADPCM;
	format_details.pwfx = compressed_format;
	format_details.cbwfx = sizeof(compressed_format_storage);
	compressed_format->wFormatTag = WAVE_FORMAT_ADPCM;

	result = acmFormatEnumW(NULL, &format_details, adpcm_format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC);

	if (result)
	{
		mmerror(result, c_string_resource(3906).c_str());
	}

	result = acmStreamOpen(&stream, NULL, &uncompressed_format, compressed_format, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME);

	if (!result)
	{
		ACMSTREAMHEADER header;

		csmemset(&header, 0, sizeof(header));
		header.cbStruct = sizeof(header);
		header.cbSrcLength = sample_count * sizeof(short);
		header.pbSrc = (byte *)data;
		header.cbDstLength = MAXIMUM_SOUND_DATA_SIZE;
		header.pbDst = (byte *)compressed_data;

		if (lead_in)
		{
			header.cbSrcLength += SEAMLESS_LEAD_IN_BYTES;
			header.pbSrc -= SEAMLESS_LEAD_IN_BYTES;
		}

		if (lead_out)
		{
			header.cbSrcLength += SEAMLESS_LEAD_IN_BYTES;
		}

		result = acmStreamPrepareHeader(stream, &header, 0);

		if (!result)
		{
			result = acmStreamConvert(stream, &header, ACM_STREAMCONVERTF_START | ACM_STREAMCONVERTF_END);

			if (!result)
			{
				compressed_size = header.cbDstLengthUsed;
				acmStreamClose(stream, 0);

				if (lead_in)
				{
					csmemmove(compressed_data, (byte *)compressed_data + SEAMLESS_LEAD_IN_COMPRESSED_BYTES, compressed_size - SEAMLESS_LEAD_IN_COMPRESSED_BYTES);
					compressed_size -= SEAMLESS_LEAD_IN_COMPRESSED_BYTES;
				}

				if (lead_out)
				{
					compressed_size -= SEAMLESS_LEAD_IN_COMPRESSED_BYTES;
				}
			}
			else
			{
				mmerror(result, c_string_resource(3907).c_str());
			}

			result = acmStreamUnprepareHeader(stream, &header, 0);

			if (result)
			{
				mmerror(result, c_string_resource(3908).c_str());
			}
		}
		else
		{
			mmerror(result, c_string_resource(3909).c_str());
		}
	}
	else
	{
		mmerror(result, c_string_resource(3910).c_str());
	}

	return compressed_size;
}

static void mmerror(unsigned int result, wchar_t const *string)
{
	/* an original bug: the text is freed at the end of this line */
	wchar_t const *name = c_string_resource(3911).c_str();

	switch (result)
	{
		case ACMERR_NOTPOSSIBLE:
			name = L"ACMERR_NOTPOSSIBLE";
			break;
		case MMSYSERR_INVALFLAG:
			name = L"MMSYSERR_INVALFLAG";
			break;
		case MMSYSERR_INVALHANDLE:
			name = L"MMSYSERR_INVALHANDLE";
			break;
		case MMSYSERR_INVALPARAM:
			name = L"MMSYSERR_INVALPARAM";
			break;
		case MMSYSERR_NOMEM:
			name = L"MMSYSERR_NOMEM";
			break;
	}

	error(_error_silent, c_string_converter(c_string_resource(3912).c_str()).get_wide(), string, name, result);
}

static void print_and_clear_error(long indent)
{
	if (import_sound_globals.error)
	{
		error(_error_silent, c_string_resource(3913).c_str(), 4 * indent, import_sound_globals.error);
		import_sound_globals.error = NULL;
	}
}

static long tag_block_find_element_with_name(tag_block const *block, char const *name)
{
	c_tag_field_scanner name_scanner(block->definition->current_field_set->field_ptr, NULL);

	name_scanner.add_scan_type(_field_string);
	name_scanner.add_scan_type(_field_long_string);
	name_scanner.add_scan_type(_field_string_id);
	name_scanner.add_scan_type(_field_old_string_id);

	bool found_first_string_field = name_scanner.next();

	match_assert(THIS_FILE, 2508, found_first_string_field);

	string_id name_id = string_id_new(name);
	long element_count = block->count;
	long element_index;
	bool found = false;

	match_assert(THIS_FILE, 2516, name_id!=_string_id_invalid);

	for (element_index = 0; element_index < block->count; element_index++)
	{
		void *element = tag_block_get_element(block, element_index);
		void *field = offset_pointer(element, name_scanner.offset());

		found = name_id == string_id_exists(tag_field_get_string_const(name_scanner.field(), field));
		if (found)
		{
			break;
		}
	}

	if (!found)
	{
		element_index = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 2537, IN_RANGE(element_index, 0, element_count-1));
	}

	return element_index;
}

static long tag_block_find_or_create_element_with_name(tag_block *block, char const *name, bool *created)
{
	long element_index = tag_block_find_element_with_name(block, name);

	if (created)
	{
		*created = false;
	}

	if (element_index == NONE)
	{
		element_index = tag_block_add_element(block);

		if (element_index != NONE)
		{
			short first_field_type = (short)block->definition->current_field_set->field_ptr->type;
			void *element;

			match_assert(THIS_FILE, 2565, first_field_type==_field_string || first_field_type==_field_long_string || first_field_type==_field_string_id);

			element = tag_block_get_element(block, element_index);

			switch (first_field_type)
			{
				case _field_string:
					csstrnzcpy((char *)element, name, TAG_STRING_LENGTH + 1);
					break;
				case _field_long_string:
					csstrnzcpy((char *)element, name, k_maximum_filename_length);
					break;
				case _field_string_id:
					*(string_id *)element = string_id_new(name);
					break;
			}

			if (created)
			{
				*created = true;
			}
		}
	}

	return element_index;
}

static bool sound_is_single_file(long tag_index)
{
	bool single_file = false;
	sound_definition *sound = sound_definition_get(tag_index);

	if (sound->import_type != _sound_import_type_unknown)
	{
		single_file = sound->import_type == _sound_import_type_single_shot;
	}
	else if (sound->pitch_ranges.count == 1 && tag_block_find_element_with_name(&sound->pitch_ranges, default_name) == 0)
	{
		s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);

		if (pitch_range->permutations.count == 1)
		{
			single_file = true;
		}
	}

	return single_file;
}

static bool file_reference_from_sound_tag(long tag_index, s_file_reference *reference, bool directory)
{
	bool found = false;
	s_file_reference sound_reference;

	file_reference_create(&sound_reference, _file_reference_application_relative);
	file_reference_add_directory(&sound_reference, data_directory_name);
	file_reference_add_directory(&sound_reference, tag_get_name(tag_index));

	if (!directory && sound_is_single_file(tag_index))
	{
		char sound_name_spec[k_maximum_filename_length];

		csnzprintf(sound_name_spec, sizeof(sound_name_spec), "%s.*", tag_name_strip_path(tag_get_name(tag_index)));
		file_reference_remove_directory(&sound_reference);

		c_file_finder sound_file_finder(0, &sound_reference, sound_name_spec);

		while (sound_file_finder.next(&sound_reference, NULL))
		{
			if (file_is_sound(&sound_reference))
			{
				found = true;
				break;
			}
		}
	}
	else
	{
		found = true;
	}

	if (found)
	{
		file_reference_copy(reference, &sound_reference);
	}

	return found;
}

bool file_is_sound(s_file_reference const *reference)
{
	sound_file_info info;
	s_file_reference import_file;

	file_reference_copy(&import_file, reference);

	return sound_file_info_get(&info, &import_file) || file_is_wma(&import_file);
}

static bool file_is_wma(s_file_reference const *reference)
{
	char extension[k_maximum_filename_length];

	return csstricmp(file_reference_get_name(reference, FLAG(_name_extension_bit), extension), "wma") == 0;
}

static bool resample_audio_data(void *data, long size, short encoding, long samples_per_second, long new_samples_per_second, void *resampled_data, long *resampled_size)
{
	bool header_prepared = false;
	bool stream_open = false;
	MMRESULT result;
	HACMSTREAM stream;
	WAVEFORMATEX input_format = { 0 };
	WAVEFORMATEX output_format = { 0 };
	ACMSTREAMHEADER header = { 0 };

	input_format.wFormatTag = WAVE_FORMAT_PCM;
	input_format.wBitsPerSample = 16;
	input_format.nChannels = encoding == _sound_encoding_stereo ? 2 : 1;
	input_format.nBlockAlign = input_format.wBitsPerSample / CHAR_BIT * input_format.nChannels;
	input_format.nSamplesPerSec = samples_per_second;
	input_format.nAvgBytesPerSec = input_format.nBlockAlign * samples_per_second;
	input_format.cbSize = 0;
	output_format = input_format;
	output_format.nSamplesPerSec = new_samples_per_second;
	output_format.nAvgBytesPerSec = output_format.nBlockAlign * new_samples_per_second;

	result = acmStreamOpen(&stream, NULL, &input_format, &output_format, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME);

	if (!result)
	{
		stream_open = true;
		header.cbStruct = sizeof(header);
		header.cbSrcLength = size;
		header.pbSrc = (byte *)data;
		header.cbDstLength = *resampled_size;
		header.pbDst = (byte *)resampled_data;
		result = acmStreamPrepareHeader(stream, &header, 0);

		if (!result)
		{
			header_prepared = true;
			result = acmStreamConvert(stream, &header, ACM_STREAMCONVERTF_START | ACM_STREAMCONVERTF_END);

			if (!result)
			{
				*resampled_size = header.cbDstLengthUsed;
				acmStreamClose(stream, 0);
			}
			else
			{
				mmerror(result, c_string_resource(3914).c_str());
			}
		}
		else
		{
			mmerror(result, c_string_resource(3915).c_str());
		}
	}
	else
	{
		mmerror(result, c_string_resource(3916).c_str());
	}

	if (header_prepared)
	{
		acmStreamUnprepareHeader(stream, &header, 0);
	}

	if (stream_open)
	{
		acmStreamClose(stream, 0);
	}

	return result == 0;
}
