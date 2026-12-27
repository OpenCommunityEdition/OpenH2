/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_platform.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/sounds/import_sound_commands.h"
#include "tool/sounds/import_sounds.h"
#include "toolbox/file_helpers.h"
#include <float.h>
#include <math.h>
#include <mmreg.h>
#include <msacm.h>
#include <stddef.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "sounds\\import_sounds.cpp"

enum
{
	WAVE_FORMAT_XBOX_ADPCM = 0x69
};

enum
{
	XBOX_ADPCM_SAMPLES_PER_BLOCK = 64,
	XBOX_ADPCM_BLOCK_SIZE = 36,

	MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE = 32 * MEG,

	/* The end of the sound before its beginning, and the reverse, so that a loop compresses without a seam. */
	SEAMLESS_LEAD_IN_BYTES = 32 * 1024,
	SEAMLESS_LEAD_IN_COMPRESSED_BYTES = SEAMLESS_LEAD_IN_BYTES / (XBOX_ADPCM_SAMPLES_PER_BLOCK * sizeof(short)) * XBOX_ADPCM_BLOCK_SIZE,

	/* Long sounds become a chain of permutations. */
	SOUND_CHUNK_COMPRESSED_SIZE = 32 * 1024,
	SOUND_CHUNK_SAMPLE_COUNT = SOUND_CHUNK_COMPRESSED_SIZE / XBOX_ADPCM_BLOCK_SIZE * XBOX_ADPCM_SAMPLES_PER_BLOCK,
	MAXIMUM_UNCUT_SOUND_DATA_SIZE = 2 * SOUND_CHUNK_SAMPLE_COUNT * sizeof(short)
};

enum
{
	NUMBER_OF_SOUND_FILE_EXTENSIONS = 3,
	NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS = 5,
	MAXIMUM_FILES_PER_SOUND_DIRECTORY = 256
};

enum
{
	/* The tag of dir\name is dir\name\name. */
	_import_sound_add_directory_name_bit = 0,
	NUMBER_OF_IMPORT_SOUND_FLAGS
};

#define DEFAULT_SOUND_GAIN 0.75f
#define MINIMUM_MOUTH_APERTURE_RANGE 0.001f

/* ---------- macros */

/* Only the first error is reported. */
#define IMPORT_SOUND_ERROR(string) \
	do \
	{ \
		if (!import_sound_globals.error) \
		{ \
			import_sound_globals.error = string; \
		} \
	} while (0)

/* ---------- types */

typedef tag_reference *(*looping_sound_track_get_reference_proc)(looping_sound_track *track);
typedef void (*looping_sound_track_import_component_proc)(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, file_reference const *directory, long indent);

struct looping_sound_track_component
{
	char const *directory_name;
	looping_sound_track_import_component_proc import_component;
	looping_sound_track_get_reference_proc get_reference;
};

struct xbox_adpcm_wave_format
{
	WAVEFORMATEX format;
	byte extra[32];
};

struct s_import_sound_globals
{
	char const *error;
	short class_index;
	bool fit_to_compression_block_size;
	real gain;
	short compression;
	short encoding;
	short sample_rate;
	bool reimporting;
	bool new_tag;
	bool tag_saved;
	char tag_name[MAXIMUM_FILENAME_LENGTH + 1];
	byte *buffer;
	HMODULE acm_driver_module;
};

/* ---------- prototypes */

static void import_sound_from_file(file_reference *file, long tag_index, long indent);
static void import_sound_from_directory(file_reference const *directory, long tag_index, long indent);
static void import_pitch_range_from_directory(long tag_index, file_reference const *directory, char const *name, long indent);
static void import_permutation_from_file(long tag_index, short pitch_range_index, file_reference *file, long indent, unsigned long *permutation_flags);
static short import_permutation_from_file_loop(long tag_index, short pitch_range_index, sound_file_info const *info, short encoding, short sample_rate, byte *data, long size, char const *name, long indent, long *offset);
static void import_permutation_mouth_data(s_sound_permutation_info *permutation_info, void *data, long size, short encoding);
static void import_looping_sound_from_directory(file_reference const *directory, long indent);
static void import_looping_sound_track_from_directory(long tag_index, file_reference const *directory, long indent);
static void import_looping_sound_track_component_from_directory(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, file_reference const *directory, long indent);
static void import_looping_sound_track_details_from_directory(long tag_index, file_reference const *directory, long indent);
static void fix_range_for_permutation_change(sound_pitch_range *range, short permutation_index, bool deleted);
static byte *sound_wrap_seamless(byte *data, long size);
static long import_sound_begin(file_reference const *reference, unsigned long group_tag, unsigned long flags, long indent);
static void import_sound_end(long tag_index);
static void check_sound(long tag_index);
static void extend_samples_to_block_size(short *samples, long *sample_count, short block_size);
static void cut_samples_to_block_size(byte *data, long *sample_count, short channel_count, short block_size);
static bool cut_samples_chunk(byte *data, long *sample_count, long offset, long chunk_sample_count, short block_size, short channel_count);
static void load_acm_driver(void);
static void mmerror(unsigned int result, char const *string);
static void print_and_clear_error(long indent);
static long tag_block_find_element_with_name(tag_block const *block, char const *name);
static long tag_block_find_or_create_element_with_name(tag_block *block, char const *name, bool *created);
static bool sound_is_single_file(long tag_index);
static bool file_reference_from_sound_tag(long tag_index, file_reference *reference, bool directory);

/* ---------- globals */

static char const *details_directory_name = "details";
static char const *default_name = "|default|";

static char const *sound_file_extensions[NUMBER_OF_SOUND_FILE_EXTENSIONS] =
{
	"aif",
	"aiff",
	"wav"
};

static s_import_sound_globals import_sound_globals =
{
	NULL,
	NONE,
	false,
	-1.0f,
	NONE,
	NONE
};

static char const *data_directory_name = "data";

/* ---------- code */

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
	{ "alt_out", import_looping_sound_track_component_from_directory, looping_sound_track_get_reference<offsetof(looping_sound_track, alternate_stop_sound)> }
};

void initialize_import_sound_globals(void)
{
	load_acm_driver();

	import_sound_globals.error = NULL;
	import_sound_globals.compression = _sound_compression_xbox_adpcm;

	if (!import_sound_globals.buffer)
	{
		import_sound_globals.buffer = (byte *)match_malloc(THIS_FILE, 163, MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE);
	}
}

void import_sounds(file_reference const *reference, s_sound_import_parameters const *parameters)
{
	initialize_import_sound_globals();

	import_sound_globals.class_index = parameters->class_index;
	import_sound_globals.fit_to_compression_block_size = TEST_FLAG(FLAG(_sound_import_looping), parameters->import_type);

	match_vassert(THIS_FILE, 177, import_sound_globals.buffer, "can't allocate scratch space for sounds");

	if (import_sound_globals.compression >= 0 && import_sound_globals.compression <= NUMBER_OF_SOUND_COMPRESSION_TYPES)
	{
		switch (parameters->import_type)
		{
			case _sound_import_single_file:
			{
				file_reference sound_file;

				file_reference_copy(&sound_file, reference);
				import_sound_globals.gain = DEFAULT_SOUND_GAIN;
				import_sound_from_file(&sound_file, NONE, 0);
				break;
			}
			case _sound_import_single_layer:
				import_sound_globals.gain = DEFAULT_SOUND_GAIN;
				import_sound_from_directory(reference, NONE, 0);
				break;
			case _sound_import_multi_layer:
				import_sound_globals.gain = DEFAULT_SOUND_GAIN;
				import_sound_from_directory(reference, NONE, 0);
				break;
			case _sound_import_looping:
				import_sound_globals.fit_to_compression_block_size = true;
				import_sound_globals.gain = 0.0f;
				import_looping_sound_from_directory(reference, 0);
				break;
			default:
				match_vassert(THIS_FILE, 219, false, "unsupported sound import type");
				break;
		}

		if (import_sound_globals.error)
		{
			print_and_clear_error(0);
		}
	}
	else
	{
		error(_error_silent, "### invalid sound compression type.");
	}

	match_free(THIS_FILE, 232, import_sound_globals.buffer);
	import_sound_globals.buffer = NULL;
}

void reimport_sound_tag(unsigned long group_tag, char const *name)
{
	if (group_tag == SOUND_DEFINITION_TAG)
	{
		long tag_index = tag_load(SOUND_DEFINITION_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (tag_index != NONE)
		{
			sound_definition *sound = sound_definition_get(tag_index);
			file_reference reference;

			import_sound_globals.compression = _sound_compression_xbox_adpcm;
			import_sound_globals.class_index = NONE;
			import_sound_globals.reimporting = true;

			if (sound_is_single_file(tag_index))
			{
				if (file_reference_from_sound_tag(tag_index, &reference, false))
				{
					import_sound_from_file(&reference, tag_index, 0);
					goto done;
				}

				print_and_clear_error(0);
				error(_error_silent, "### will try to import as layered sound\r\n");
			}

			if (file_reference_from_sound_tag(tag_index, &reference, true))
			{
				import_sound_from_directory(&reference, tag_index, 0);
			}
			else
			{
				import_sound_globals.error = "could not find source directory for this tag";
			}
		}
	}

done:
	print_and_clear_error(0);
}

void count_sounds(char **arguments)
{
	char const *directory_name = arguments[0];
	long sound_count = 0;
	long total_permutation_count = 0;
	long class_index = string_list_find(arguments[0], NUMBER_OF_SOUND_CLASSES, sound_class_names);
	file_reference directory;
	file_reference file;
	file_last_modification_date date;

	if (class_index != NONE)
	{
		printf("counting sounds of class '%s'\r\n", arguments[0]);
		directory_name = "sound";
	}
	else
	{
		printf("unknown sound class, treating '%s' as a directory to search\r\n", arguments[0]);
	}

	file_reference_create(&directory, _file_reference_application_relative);
	file_reference_add_directory(&directory, tag_files_get_root_directory_path());
	file_reference_add_directory(&directory, directory_name);

	{
		c_file_finder file_finder(FLAG(_find_files_recursive_bit), &directory);

		while (file_finder.next(&file, &date))
		{
			char path[MAXIMUM_FILENAME_LENGTH + 1];
			char extension[MAXIMUM_FILENAME_LENGTH + 1];
			char *name;
			unsigned long group_tag;

			file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), path);
			csstrlwr(path);

			// without the root directory
			name = strchr(path, '\\');

			if (name)
			{
				name++;
			}

			file_reference_get_name(&file, FLAG(_name_extension_bit), extension);
			csstrlwr(extension);
			group_tag = group_name_to_group_tag(extension);

			if (name && group_tag == SOUND_DEFINITION_TAG)
			{
				long tag_index = tag_load(SOUND_DEFINITION_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (tag_index != NONE)
				{
					sound_definition *sound = sound_definition_get(tag_index);

					if (class_index == NONE || sound->class_index == class_index)
					{
						long permutation_count = 0;
						long pitch_range_index;

						for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
						{
							permutation_count += TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range)->actual_permutation_count;
						}

						sound_count++;
						total_permutation_count += permutation_count;
						printf("%3d permutations in sound %s\r\n", permutation_count, name);
					}

					tag_unload(tag_index);
				}
			}
		}
	}

	printf("%d permutations in %d sounds\r\n", total_permutation_count, sound_count);
}

static void import_sound_from_file(file_reference *file, long tag_index, long indent)
{
	char extension[MAXIMUM_FILENAME_LENGTH + 1];

	file_reference_get_name(file, FLAG(_name_extension_bit), extension);

	if (string_list_find(extension, NUMBER_OF_SOUND_FILE_EXTENSIONS, sound_file_extensions) != NONE)
	{
		long new_tag_index = import_sound_begin(file, SOUND_DEFINITION_TAG, 0, indent);

		if (new_tag_index != NONE)
		{
			if (tag_index != NONE && new_tag_index != tag_index)
			{
				import_sound_globals.error = "sound file didn't match with original sound tag";
			}
			else
			{
				sound_definition *sound = sound_definition_get(new_tag_index);

				if (import_sound_globals.new_tag)
				{
					sound->gain = DEFAULT_SOUND_GAIN;

					if (import_sound_globals.class_index != NONE)
					{
						sound->class_index = import_sound_globals.class_index;
					}
				}

				if (sound->pitch_ranges.count > 1
					|| (sound->pitch_ranges.count == 1 && tag_block_find_element_with_name(&sound->pitch_ranges, default_name) != 0))
				{
					import_sound_globals.error = "cannot import one-shot sound over a layered sound";
				}
				else
				{
					sound_pitch_range *range;

					tag_block_resize(&sound->pitch_ranges, 1);
					range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, 0, sound_pitch_range);
					csstrnzcpy(range->name, default_name, sizeof(range->name));

					if (range->actual_permutation_count > 1)
					{
						import_sound_globals.error = "cannot import one-shot sound over a single-layered sound";
					}
					else
					{
						unsigned long permutation_flags = 0;

						SET_FLAG(sound->flags, _sound_definition_linked_permutations_bit, true);
						import_permutation_from_file(new_tag_index, 0, file, 1, &permutation_flags);
					}

					sound->import_type = _sound_import_type_single_shot;
				}
			}
		}

		import_sound_end(new_tag_index);
	}
	else
	{
		import_sound_globals.tag_saved = false;
	}
}

static void import_sound_from_directory(file_reference const *directory, long tag_index, long indent)
{
	long new_tag_index = import_sound_begin(directory, SOUND_DEFINITION_TAG, 0, indent);

	if (new_tag_index != NONE)
	{
		if (tag_index != NONE && new_tag_index != tag_index)
		{
			import_sound_globals.error = "sound file didn't match with original sound tag";
		}
		else
		{
			sound_definition *sound = sound_definition_get(new_tag_index);
			file_reference directories[MAXIMUM_FILES_PER_SOUND_DIRECTORY];
			short directory_count;
			short directory_index;

			if (import_sound_globals.new_tag)
			{
				sound->gain = import_sound_globals.gain;

				if (import_sound_globals.class_index != NONE)
				{
					sound->class_index = import_sound_globals.class_index;
				}
			}

			if (!TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit))
			{
				SET_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit, import_sound_globals.fit_to_compression_block_size);
			}

			directory_count = (short)find_files(FLAG(_find_files_enumerate_directories_bit), directory, MAXIMUM_FILES_PER_SOUND_DIRECTORY, directories);

			for (directory_index = 0; directory_index < directory_count; directory_index++)
			{
				char filename[MAXIMUM_FILENAME_LENGTH + 1];

				file_reference_get_name(&directories[directory_index], FLAG(_name_parent_directory_bit), filename);
				import_pitch_range_from_directory(new_tag_index, &directories[directory_index], filename, indent + 1);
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
	}

	import_sound_end(new_tag_index);
}

static void import_looping_sound_from_directory(file_reference const *directory, long indent)
{
	long tag_index = import_sound_begin(directory, LOOPING_SOUND_DEFINITION_TAG, FLAG(_import_sound_add_directory_name_bit), indent);

	if (tag_index != NONE)
	{
		c_file_finder track_finder(FLAG(_find_files_enumerate_directories_bit), directory);
		file_reference track_directory;

		while (!import_sound_globals.error && track_finder.next(&track_directory, NULL))
		{
			char track_name[MAXIMUM_FILENAME_LENGTH + 1];

			file_reference_get_name(&track_directory, FLAG(_name_parent_directory_bit), track_name);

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

	import_sound_end(tag_index);
}

static void import_looping_sound_track_from_directory(long tag_index, file_reference const *directory, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	char track_name[MAXIMUM_FILENAME_LENGTH + 1];
	bool creating_track;
	long track_index;

	file_reference_get_name(directory, FLAG(_name_parent_directory_bit), track_name);
	creating_track = false;
	track_index = tag_block_find_or_create_element_with_name(&looping_sound->tracks, track_name, &creating_track);

	if (track_index != NONE)
	{
		looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, track_index, looping_sound_track);

		if (creating_track)
		{
			long output_effect = string_list_find(track_name, sound_effects_directory_enum.count, sound_effects_directory_enum.strings);

			if (output_effect != NONE)
			{
				track->output_effect = (short)output_effect;
			}

			track->gain = DEFAULT_SOUND_GAIN;
		}

		printf("%*s%s track '%s'\r\n", 4 * indent, "", creating_track ? "adding" : "updating", track_name);

		c_file_finder component_finder(FLAG(_find_files_enumerate_directories_bit), directory);
		file_reference track_component_directory;

		while (!import_sound_globals.error && component_finder.next(&track_component_directory, NULL))
		{
			char component_name[MAXIMUM_FILENAME_LENGTH + 1];
			long component_index;

			file_reference_get_name(&track_component_directory, FLAG(_name_parent_directory_bit), component_name);

			for (component_index = 0; component_index < NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS; component_index++)
			{
				if (csstricmp(component_name, looping_sound_track_components[component_index].directory_name) == 0)
				{
					break;
				}
			}

			if (IN_RANGE(component_index, 0, NUMBER_OF_LOOPING_SOUND_TRACK_COMPONENTS - 1))
			{
				looping_sound_track_component const *component = &looping_sound_track_components[component_index];

				printf("%*supdating %s component for track '%s'\r\n", 4 * (indent + 1), "", component->directory_name, track_name);
				component->import_component(tag_index, track_index, component->get_reference, &track_component_directory, indent + 1);
			}
		}
	}
	else
	{
		import_sound_globals.error = "couldn't add track";
	}
}

static void import_looping_sound_track_component_from_directory(long tag_index, long track_index, looping_sound_track_get_reference_proc get_reference, file_reference const *directory, long indent)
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

static void import_looping_sound_track_details_from_directory(long tag_index, file_reference const *directory, long indent)
{
	looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);
	c_file_finder detail_finder(FLAG(_find_files_enumerate_directories_bit) | FLAG(_find_files_enumerate_files_with_directories_bit), directory);
	file_reference detail_file_reference;

	while (!import_sound_globals.error && detail_finder.next(&detail_file_reference, NULL))
	{
		char detail_name[MAXIMUM_FILENAME_LENGTH + 1];

		if (file_is_directory(&detail_file_reference))
		{
			file_reference_get_name(&detail_file_reference, FLAG(_name_parent_directory_bit), detail_name);
			import_sound_from_directory(&detail_file_reference, NONE, indent + 1);
		}
		else
		{
			file_reference_get_name(&detail_file_reference, FLAG(_name_filename_bit), detail_name);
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

static void import_pitch_range_from_directory(long tag_index, file_reference const *directory, char const *name, long indent)
{
	sound_definition *sound = sound_definition_get(tag_index);
	short pitch_range_index = NONE;

	if (!name)
	{
		if (sound->pitch_ranges.count == 1)
		{
			pitch_range_index = 0;
		}
		else if (sound->pitch_ranges.count > 1)
		{
			IMPORT_SOUND_ERROR("cannot import a sound without pitch ranges over an old sound with pitch ranges.");
			return;
		}
	}
	else
	{
		pitch_range_index = (short)tag_block_find_element_with_name(&sound->pitch_ranges, name);
	}

	if (!import_sound_globals.error)
	{
		char range_name[32];

		SET_FLAG(sound->flags, _sound_definition_linked_permutations_bit, true);
		csstrnzcpy(range_name, name ? name : default_name, sizeof(range_name));
		printf("%*s%s pitch range '%s'\r\n", 4 * indent, "", pitch_range_index == NONE ? "adding" : "updating", range_name);

		if (pitch_range_index == NONE)
		{
			pitch_range_index = (short)tag_block_add_element(&sound->pitch_ranges);
		}

		if (pitch_range_index != NONE)
		{
			sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
			unsigned long permutation_flags = 0;
			file_reference files[MAXIMUM_FILES_PER_SOUND_DIRECTORY];
			short file_count = (short)find_files(0, directory, MAXIMUM_FILES_PER_SOUND_DIRECTORY, files);
			short file_index;
			short permutation_index;
			short old_permutation_index;

			sound_pitch_range_fix_for_linked_permutations(tag_index, pitch_range_index);
			tag_block_resize(&range->permutations, range->actual_permutation_count);
			csstrnzcpy(range->name, range_name, sizeof(range->name));

			for (file_index = 0; file_index < file_count; file_index++)
			{
				char extension[MAXIMUM_FILENAME_LENGTH + 1];

				file_reference_get_name(&files[file_index], FLAG(_name_extension_bit), extension);

				if (string_list_find(extension, NUMBER_OF_SOUND_FILE_EXTENSIONS, sound_file_extensions) != NONE)
				{
					import_permutation_from_file(tag_index, pitch_range_index, &files[file_index], indent, &permutation_flags);
				}
			}

			// delete the permutations whose files are gone
			for (old_permutation_index = 0, permutation_index = 0; permutation_index < range->actual_permutation_count; old_permutation_index++)
			{
				if (!TEST_FLAG(permutation_flags, old_permutation_index))
				{
					fix_range_for_permutation_change(range, permutation_index, true);
					range->actual_permutation_count--;
					tag_block_delete_element(&range->permutations, permutation_index);
				}
				else
				{
					permutation_index++;
				}
			}
		}
		else
		{
			IMPORT_SOUND_ERROR("couldn't create pitch range.");
		}
	}
}

static void import_permutation_from_file(long tag_index, short pitch_range_index, file_reference *file, long indent, unsigned long *permutation_flags)
{
	sound_definition *sound = sound_definition_get(tag_index);
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
	char filename[MAXIMUM_FILENAME_LENGTH + 1];
	sound_file_info info;
	long size;

	file_reference_get_name(file, FLAG(_name_filename_bit), filename);

	if (sound_file_info_get(&info, file))
	{
		short sample_rate;

		for (sample_rate = 0; sample_rate < NUMBER_OF_SOUND_SAMPLE_RATES; sample_rate++)
		{
			if (info.samples_per_second == sound_samples_per_second(sample_rate))
			{
				break;
			}
		}

		if (sample_rate < NUMBER_OF_SOUND_SAMPLE_RATES)
		{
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

						size = 0;

						import_sound_globals.encoding = encoding;

						if (sound_raw_sample_data_get(file, &info, &size, NULL)
							&& size <= MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE
							&& sound_raw_sample_data_get(file, &info, &size, data))
						{
							short permutation_index = NONE;

							data = sound_wrap_seamless(data, size);

							if (size <= MAXIMUM_UNCUT_SOUND_DATA_SIZE)
							{
								short new_permutation_index = import_permutation_from_file_loop(tag_index, pitch_range_index, &info, encoding, sample_rate, data, size, filename, indent + 1, NULL);

								if (new_permutation_index != NONE)
								{
									SET_FLAG(*permutation_flags, new_permutation_index, true);

									if (new_permutation_index == range->actual_permutation_count)
									{
										range->actual_permutation_count++;
									}

									permutation_index = new_permutation_index;
								}
							}
							else
							{
								long offset = 0;
								short new_permutation_index = import_permutation_from_file_loop(tag_index, pitch_range_index, &info, encoding, sample_rate, data, size, filename, indent + 1, &offset);

								progress_new("compressing sound");

								if (new_permutation_index != NONE)
								{
									short last_permutation_index = new_permutation_index;
									unsigned long file_size;

									file_get_size(file, &file_size);
									SET_FLAG(*permutation_flags, new_permutation_index, true);

									if (new_permutation_index == range->actual_permutation_count)
									{
										range->actual_permutation_count++;
									}

									permutation_index = new_permutation_index;

									while (offset && new_permutation_index != NONE)
									{
										long progress = offset;

										progress_update(progress, size);
										new_permutation_index = import_permutation_from_file_loop(tag_index, pitch_range_index, &info, encoding, sample_rate, data, size, filename, indent + 1, &offset);

										if (new_permutation_index != NONE)
										{
											TAG_BLOCK_GET_ELEMENT(&range->permutations, last_permutation_index, sound_permutation)->next_permutation_index = new_permutation_index;
											last_permutation_index = new_permutation_index;
										}

										progress = MAX(progress, offset);
										progress_update(progress, size);
									}
								}

								progress_done();
							}

							if (sound_class_get(sound->class_index)->speech)
							{
								if (sample_rate != _sound_sample_rate_44k)
								{
									error(_error_silent, "### WARNING sound '%s' needs to be 44k", tag_get_name(tag_index));
								}

								if (permutation_index == range->permutation_infos.count)
								{
									tag_block_add_element(&range->permutation_infos);
								}

								import_permutation_mouth_data(TAG_BLOCK_GET_ELEMENT(&range->permutation_infos, permutation_index, s_sound_permutation_info), data, size, encoding);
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
			IMPORT_SOUND_ERROR("sample rate must be 22050Hz or 44100Hz");
		}
	}
	else
	{
		IMPORT_SOUND_ERROR(file_exists(file) ? "source file doesn't exist." : "error reading from file");
	}
}

static byte *sound_wrap_seamless(byte *data, long size)
{
	match_assert(THIS_FILE, 819, size+2*SEAMLESS_LEAD_IN_BYTES<MAXIMUM_INTERMEDIATE_SOUND_DATA_SIZE);

	csmemmove(data + SEAMLESS_LEAD_IN_BYTES, data, size);
	csmemmove(data, data + size, SEAMLESS_LEAD_IN_BYTES);
	csmemmove(data + size + SEAMLESS_LEAD_IN_BYTES, data + SEAMLESS_LEAD_IN_BYTES, SEAMLESS_LEAD_IN_BYTES);

	return data + SEAMLESS_LEAD_IN_BYTES;
}

static long import_sound_begin(file_reference const *reference, unsigned long group_tag, unsigned long flags, long indent)
{
	char name[MAXIMUM_FILENAME_LENGTH + 1];
	char const *tag_name;
	long tag_index;

	file_reference_get_name(reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), name);

	if (TEST_FLAG(flags, _import_sound_add_directory_name_bit))
	{
		char tag_file_name[MAXIMUM_FILENAME_LENGTH + 1] = "\\";

		csstrnzcat(tag_file_name, tag_name_strip_path(name), sizeof(tag_file_name));
		csstrnzcat(name, tag_file_name, sizeof(name));
	}

	// without the data directory
	tag_name = &name[strlen(data_directory_name) + 1];
	printf("%*s--- importing %s ---\r\n", 4 * indent, "", tag_name);

	tag_index = tag_load(group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	import_sound_globals.new_tag = tag_index == NONE;

	if (tag_index == NONE)
	{
		tag_index = tag_new(group_tag, tag_name);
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

static void check_sound(long tag_index)
{
	if (tag_get_group_tag(tag_index) == SOUND_DEFINITION_TAG)
	{
		sound_definition *sound = sound_definition_get(tag_index);
		long permutation_count = 0;
		long pitch_range_index;

		for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
		{
			permutation_count += TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range)->actual_permutation_count;
		}

		if (permutation_count == 0)
		{
			import_sound_globals.error = "sound imported with no permutations... (the sound tag will not be saved)";
		}
	}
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
			if (tag_get_group_tag(tag_index) == SOUND_DEFINITION_TAG)
			{
				sound_definition *sound = sound_definition_get(tag_index);

				sound->encoding = import_sound_globals.encoding == NONE ? _sound_encoding_mono : import_sound_globals.encoding;
				sound->compression = import_sound_globals.compression;
				sound->sample_rate = import_sound_globals.sample_rate;
			}

			tag_save(tag_index);
			csstrnzcpy(import_sound_globals.tag_name, tag_get_name(tag_index), sizeof(import_sound_globals.tag_name));
			import_sound_globals.tag_saved = true;
		}
		else
		{
			error(_error_silent, "### import failed on %s, will not save changes", tag_get_name(tag_index));
		}

		tag_unload(tag_index);
	}
}

static BOOL CALLBACK format_enum_callback(HACMDRIVERID driver, LPACMFORMATDETAILS format_details, DWORD instance, DWORD support_flags)
{
	return false;
}

long compress_audio_data(void *data, long sample_count, short encoding, short sample_rate, void *compressed_data, bool lead_in, bool lead_out)
{
	WAVEFORMATEX uncompressed_format;
	xbox_adpcm_wave_format destination_format;
	HACMSTREAM stream;
	long compressed_size = 0;
	MMRESULT result;

	uncompressed_format.wFormatTag = WAVE_FORMAT_PCM;
	uncompressed_format.wBitsPerSample = 16;
	uncompressed_format.nChannels = encoding == _sound_encoding_stereo ? 2 : 1;
	uncompressed_format.nBlockAlign = uncompressed_format.nChannels * sizeof(short);
	uncompressed_format.nSamplesPerSec = sound_samples_per_second(sample_rate);
	uncompressed_format.nAvgBytesPerSec = uncompressed_format.nBlockAlign * sound_samples_per_second(sample_rate);
	uncompressed_format.cbSize = 0;

	destination_format.format = uncompressed_format;

	{
		ACMFORMATDETAILS format_details;

		csmemset(&format_details, 0, sizeof(format_details));
		format_details.cbStruct = sizeof(format_details);
		format_details.dwFormatIndex = 1;
		destination_format.format.wFormatTag = format_details.dwFormatTag = WAVE_FORMAT_XBOX_ADPCM;
		format_details.pwfx = &destination_format.format;
		format_details.cbwfx = sizeof(destination_format);

		result = acmFormatEnum(NULL, &format_details, format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC);

		if (result)
		{
			mmerror(result, "couldn't enumerate format.");
		}
	}

	result = acmStreamOpen(&stream, NULL, &uncompressed_format, &destination_format.format, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME);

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
				mmerror(result, "couldn't convert audio data.");
			}
		}
		else
		{
			mmerror(result, "couldn't prepare handle.");
		}
	}
	else
	{
		mmerror(result, "couldn't open stream.");
	}

	return compressed_size;
}

static void fix_range_for_permutation_change(sound_pitch_range *range, short permutation_index, bool deleted)
{
	short index;

	for (index = 0; index < range->permutations.count; index++)
	{
		sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, index, sound_permutation);

		if ((permutation->next_permutation_index != NONE && deleted) ? permutation->next_permutation_index > permutation_index : permutation->next_permutation_index >= permutation_index)
		{
			permutation->next_permutation_index += deleted ? -1 : 1;
		}
	}
}

static short import_permutation_from_file_loop(long tag_index, short pitch_range_index, sound_file_info const *info, short encoding, short sample_rate, byte *data, long size, char const *name, long indent, long *offset)
{
	sound_definition *sound = sound_definition_get(tag_index);
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
	char permutation_name[32];
	short permutation_index;

	csstrnzcpy(permutation_name, name ? name : default_name, sizeof(permutation_name));
	permutation_index = (short)tag_block_find_element_with_name(&range->permutations, permutation_name);

	if (!offset || !*offset)
	{
		printf("%*s%s permutation '%s'\r\n", 4 * indent, "", permutation_index == NONE ? "adding" : "updating", permutation_name);
	}

	if (permutation_index == NONE || (offset && *offset))
	{
		if (range->actual_permutation_count < MAXIMUM_PERMUTATIONS_PER_RANDOM_PITCH_RANGE)
		{
			if (offset && *offset)
			{
				permutation_index = (short)tag_block_add_element(&range->permutations);
			}
			else
			{
				fix_range_for_permutation_change(range, range->actual_permutation_count, false);
				permutation_index = (short)tag_block_insert_element(&range->permutations, range->actual_permutation_count);
			}
		}
	}

	if (permutation_index != NONE)
	{
		sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation);

		csstrnzcpy(permutation->name, permutation_name, sizeof(permutation->name));
		permutation->next_permutation_index = NONE;
		tag_data_resize(&permutation->mouth_data, 0);

		if (import_sound_globals.encoding == NONE || import_sound_globals.encoding == encoding)
		{
			long sample_count = size >> 1;
			bool first = !offset || !*offset;
			bool last = true;
			long uncompressed_size;

			if (offset)
			{
				if (cut_samples_chunk(data, &sample_count, *offset, SOUND_CHUNK_SAMPLE_COUNT, info->channel_count * SOUND_COMPRESSION_BLOCK_SIZE, info->channel_count))
				{
					*offset = 0;
				}
				else
				{
					*offset += sample_count * sizeof(short);
					last = false;
				}
			}

			if (last)
			{
				if (TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit))
				{
					cut_samples_to_block_size(data, &sample_count, info->channel_count, info->channel_count * SOUND_COMPRESSION_BLOCK_SIZE);
				}
				else
				{
					extend_samples_to_block_size((short *)data, &sample_count, info->channel_count * SOUND_COMPRESSION_BLOCK_SIZE);
				}
			}

			permutation->duplicate_compression = import_sound_globals.compression;
			uncompressed_size = sample_count * sizeof(short);

			switch (import_sound_globals.compression)
			{
				case _sound_compression_none_little_endian:
					if (tag_data_resize(&permutation->samples, uncompressed_size))
					{
						csmemcpy(permutation->samples.address, data, uncompressed_size);
					}
					else
					{
						IMPORT_SOUND_ERROR("couldn't allocate tag_data");
					}
					break;
				case _sound_compression_xbox_adpcm:
					if (tag_data_resize(&permutation->samples, MAXIMUM_SOUND_DATA_SIZE))
					{
						long compressed_size = compress_audio_data(data, sample_count, encoding, sample_rate, permutation->samples.address, !first || TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit), !last || TEST_FLAG(sound->flags, _sound_definition_fit_to_compression_block_size_bit));

						if (uncompressed_size * ((real)XBOX_ADPCM_BLOCK_SIZE / (XBOX_ADPCM_SAMPLES_PER_BLOCK * sizeof(short))) > MAXIMUM_SOUND_DATA_SIZE)
						{
							error(_error_silent, "### WARNING sound permutation %s imported but is too large to stuff into a single permutation. You should probably split it up.", permutation->name);
						}

						tag_data_resize(&permutation->samples, compressed_size);
					}
					else
					{
						IMPORT_SOUND_ERROR("couldn't allocate tag_data");
					}
					break;
				default:
					match_vassert(THIS_FILE, 1244, false, "invalid compression type");
					break;
			}
		}
		else
		{
			IMPORT_SOUND_ERROR("all permutations must have the same encoding. (mono or stereo)");
		}
	}
	else
	{
		IMPORT_SOUND_ERROR("couldn't create permutation.");
	}

	if (import_sound_globals.error)
	{
		tag_block_delete_element(&range->permutations, permutation_index);
		permutation_index = NONE;
	}

	return permutation_index;
}

static void import_permutation_mouth_data(s_sound_permutation_info *permutation_info, void *data, long size, short encoding)
{
	long sample_count = size / 2;
	long samples_per_tick = sound_sample_rate_samples_per_second[_sound_sample_rate_44k] / TICKS_PER_SECOND;

	if (encoding == _sound_encoding_stereo)
	{
		samples_per_tick *= 2;
	}

	if (tag_data_resize(&permutation_info->mouth_data, (long)ceil((real)sample_count / samples_per_tick)))
	{
		short const *sample = (short const *)data;
		real total = 0.0f;
		real maximum = -FLT_MAX;
		real minimum = FLT_MAX;
		real average;
		real middle;
		short tick_index;

		for (tick_index = 0; tick_index < permutation_info->mouth_data.size; tick_index++)
		{
			byte *mouth_aperture = sound_permutation_get_mouth_aperture(permutation_info, tick_index);
			real sum = 0.0f;
			real aperture;
			short sample_index;

			for (sample_index = 0; sample_index < samples_per_tick && sample < (short const *)((byte *)data + size); sample_index++)
			{
				sum += (real)fabs((real)*sample++);
			}

			*mouth_aperture = (byte)(sum * UNSIGNED_CHAR_MAX / (sample_index * SHORT_MAX));
			aperture = *mouth_aperture;
			total += aperture;

			if (aperture > maximum)
			{
				maximum = aperture;
			}

			if (aperture < minimum)
			{
				minimum = aperture;
			}
		}

		average = total / permutation_info->mouth_data.size;
		minimum = PIN(average - (maximum - average), 0.0f, 255.0f);
		middle = (average + maximum) * 0.5f;

		for (tick_index = 0; tick_index < permutation_info->mouth_data.size; tick_index++)
		{
			byte *mouth_aperture = sound_permutation_get_mouth_aperture(permutation_info, tick_index);
			real range = middle - minimum;

			*mouth_aperture = (byte)PIN((*mouth_aperture - minimum) / MAX(range, MINIMUM_MOUTH_APERTURE_RANGE) * 255.0f, 0.0f, 255.0f);
		}
	}
}

static void extend_samples_to_block_size(short *samples, long *sample_count, short block_size)
{
	long new_sample_count = (long)ceil((real)*sample_count / block_size) * block_size;
	long padding_sample_count = new_sample_count - *sample_count;

	if (padding_sample_count)
	{
		csmemset(&samples[*sample_count], 0, padding_sample_count * sizeof(short));
	}

	*sample_count = new_sample_count;
}

static void cut_samples_to_block_size(byte *data, long *sample_count, short channel_count, short block_size)
{
	long new_sample_count = (long)floor((real)*sample_count / block_size) * block_size;
	long clipped_sample_count = *sample_count - new_sample_count;
	short frame_size = channel_count * sizeof(short);
	long frame_count = *sample_count / channel_count;
	long clipped_frame_count = clipped_sample_count / channel_count;

	match_assert(THIS_FILE, 1424, EVEN(clipped_sample_count) || channel_count==1);

	// drop frames all over the sound, so that its end still fits its beginning
	if (clipped_frame_count)
	{
		long interval = frame_count / clipped_frame_count;
		byte *destination = data;
		long frame_index;

		for (frame_index = 0; frame_index < frame_count; frame_index++)
		{
			if (frame_index % interval != interval - 1)
			{
				csmemmove(destination, data, frame_size);
				destination += frame_size;
			}

			data += frame_size;
		}
	}

	csmemmove(data + new_sample_count * sizeof(short), data + *sample_count * sizeof(short), SEAMLESS_LEAD_IN_BYTES);
	*sample_count = new_sample_count;
}

static bool cut_samples_chunk(byte *data, long *sample_count, long offset, long chunk_sample_count, short block_size, short channel_count)
{
	long offset_sample_count = offset >> 1;
	bool last = false;

	if (*sample_count - offset_sample_count <= chunk_sample_count + block_size * channel_count)
	{
		last = true;
		chunk_sample_count = *sample_count - offset_sample_count;
	}

	csmemmove(data - SEAMLESS_LEAD_IN_BYTES, data + offset - SEAMLESS_LEAD_IN_BYTES, chunk_sample_count * sizeof(short) + 2 * SEAMLESS_LEAD_IN_BYTES);
	*sample_count = chunk_sample_count;

	return last;
}

static void load_acm_driver(void)
{
	if (!import_sound_globals.acm_driver_module)
	{
		char buffer[MAX_PATH + 1];

		import_sound_globals.acm_driver_module = LoadLibrary("bin\\xbadpcm.acm");
		GetModuleFileName(import_sound_globals.acm_driver_module, buffer, MAX_PATH);

		if (import_sound_globals.acm_driver_module)
		{
			FARPROC driver_proc = GetProcAddress(import_sound_globals.acm_driver_module, "DriverProc");

			if (driver_proc)
			{
				HACMDRIVERID driver_id = NULL;

				acmDriverAdd(&driver_id, import_sound_globals.acm_driver_module, (LPARAM)driver_proc, 0, ACM_DRIVERADDF_FUNCTION);
			}
		}
	}
}

static void mmerror(unsigned int result, char const *string)
{
	char const *name = "<unknown error>";

	switch (result)
	{
		case MMSYSERR_NOMEM:
			name = "MMSYSERR_NOMEM";
			break;
		case MMSYSERR_INVALHANDLE:
			name = "MMSYSERR_INVALHANDLE";
			break;
		case MMSYSERR_INVALFLAG:
			name = "MMSYSERR_INVALFLAG";
			break;
		case ACMERR_NOTPOSSIBLE:
			name = "ACMERR_NOTPOSSIBLE";
			break;
		case MMSYSERR_INVALPARAM:
			name = "MMSYSERR_INVALPARAM";
			break;
	}

	error(_error_silent, "MM:  '%s' (%s#%d)", string, name, result);
}

static void print_and_clear_error(long indent)
{
	if (import_sound_globals.error)
	{
		error(_error_silent, "%*s### failed to import sound: %s\r\n", 4 * indent, "", import_sound_globals.error);
		import_sound_globals.error = NULL;
	}
}

static long tag_block_find_element_with_name(tag_block const *block, char const *name)
{
	short first_field_type = block->definition->current_field_set->field_ptr->type;
	string_id name_id;
	long element_count;
	long element_index;

	match_assert(THIS_FILE, 1669, first_field_type==_field_string || first_field_type==_field_long_string || first_field_type==_field_string_id);

	name_id = string_id_new(name);
	element_count = block->count;

	match_assert(THIS_FILE, 1676, name_id!=_string_id_invalid);

	for (element_index = 0; element_index < block->count; element_index++)
	{
		void *element = tag_block_get_element(block, element_index);
		bool found = false;

		switch (first_field_type)
		{
			case _field_string:
			case _field_long_string:
				found = name_id == string_id_exists((char const *)element);
				break;
			case _field_string_id:
				found = name_id == *(string_id *)element;
				break;
		}

		if (found)
		{
			match_assert(THIS_FILE, 1705, IN_RANGE(element_index, 0, element_count-1));

			return element_index;
		}
	}

	return NONE;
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
			short first_field_type = block->definition->current_field_set->field_ptr->type;
			void *element;

			match_assert(THIS_FILE, 1733, first_field_type==_field_string || first_field_type==_field_long_string || first_field_type==_field_string_id);

			element = tag_block_get_element(block, element_index);

			switch (first_field_type)
			{
				case _field_string:
					csstrnzcpy((char *)element, name, TAG_STRING_LENGTH + 1);
					break;
				case _field_long_string:
					csstrnzcpy((char *)element, name, MAXIMUM_FILENAME_LENGTH + 1);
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
		sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, 0, sound_pitch_range);

		if (range->actual_permutation_count == 1 || range->permutations.count == 1)
		{
			single_file = true;
		}
	}

	return single_file;
}

static bool file_reference_from_sound_tag(long tag_index, file_reference *reference, bool directory)
{
	bool found = false;
	file_reference sound_reference;

	file_reference_create(&sound_reference, _file_reference_application_relative);
	file_reference_add_directory(&sound_reference, data_directory_name);
	file_reference_add_directory(&sound_reference, tag_get_name(tag_index));

	if (!directory && sound_is_single_file(tag_index))
	{
		char name[MAXIMUM_FILENAME_LENGTH + 1];
		long name_length;
		long extension_index;

		csstrnzcpy(name, tag_name_strip_path(tag_get_name(tag_index)), sizeof(name));
		name_length = strlen(name);
		file_reference_remove_directory(&sound_reference);

		for (extension_index = 0; extension_index < NUMBER_OF_SOUND_FILE_EXTENSIONS; extension_index++)
		{
			sound_file_info info;

			name[name_length] = '\0';
			csstrnzcat(name, ".", sizeof(name));
			csstrnzcat(name, sound_file_extensions[extension_index], sizeof(name));
			file_reference_set_name(&sound_reference, name);

			if (sound_file_info_get(&info, &sound_reference))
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
