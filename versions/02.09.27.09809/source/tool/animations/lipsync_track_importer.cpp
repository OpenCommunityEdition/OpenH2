/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/lipsync_track_importer.h"

#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "tool/string_parser.h"
#include "units/lipsync_animation.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\lipsync_track_importer.cpp"

enum
{
	k_lipsync_version_number = 2412,
	k_maximum_lipsync_targets = 26
};

/* ---------- structures */

/* the same as in units/lipsync_animation.cpp */
struct s_lipsync_header
{
	short track_count;
	short version_number;
	long unknown4;
	real key_time_scale;
	real inverse_key_time_scale;
};

struct s_lipsync_source_track
{
	short key_count;
	short first_key_index;
};

struct s_lipsync_source_key
{
	real time;
	real weight;
};

/* the sound as TalkBack describes it */
#pragma pack(push, 4)
struct s_talkback_sound_properties
{
	long size;
	long bits_per_sample;
	long sample_rate;
	double duration;
	long can_be_analyzed;
	long is_clipped;
	double decibel_range;
	long quality;
	long channel_count;
};
#pragma pack(pop)

struct s_talkback_analysis_settings
{
	long size;
	long frames_per_second;
	long unknown8;
	long unknownC;
	long unknown10;
};

/* ---------- prototypes */

/* TalkBack, a library that finds the shapes of the mouth in a sound. We do not have its header: the names are guesses. */
extern "C"
{
	long talkback_startup(char const *data_directory);
	long talkback_shutdown(void);
	long talkback_get_error_string(long error, long length, char *string);
	long talkback_convert_text(char const *text, unsigned long text_length, char *result);
	long talkback_get_sound_properties(char const *path, s_talkback_sound_properties *properties);
	long talkback_analyze(void **analysis, char const *path, char const *text, s_talkback_analysis_settings const *settings);
	long talkback_free_analysis(void **analysis);
	long talkback_get_speech_target_count(void *analysis, long *count);
	long talkback_get_speech_target_key_count(void *analysis, long target_index, long *count);
	long talkback_get_speech_target_key(void *analysis, long target_index, long key_index, double *time, double *weight, double *derivative_in, double *derivative_out);
	long talkback_get_gesture_count(void *analysis, long *count);
	long talkback_get_gesture_key_count(void *analysis, long gesture_index, long *count);
	long talkback_get_gesture_key(void *analysis, long gesture_index, long key_index, double *time, double *weight, double *derivative_in, double *derivative_out);
}

static void store_lipsync_data(tag_data *lipsync_data, s_lipsync_header const *header, array_template<s_lipsync_source_track> const *tracks, array_template<long> const *packed_keys);
static void file_reference_create_with_extension(s_file_reference *destination, s_file_reference const *source, char const *extension);
static bool talkback_check(long error);
static void add_lipsync_track(array_template<s_lipsync_source_track> *tracks, array_template<s_lipsync_source_key> *keys, s_lipsync_header const *header, array_template<long> *packed_keys, real maximum_weight, long target_index);
static bool import_lipsync_text_file(s_file_reference *file, tag_data *lipsync_data);
static bool import_lipsync_sound_file(s_file_reference const *file, tag_data *lipsync_data);

/* ---------- globals */

static real const k_lipsync_maximum_head_movement = 10.0f;

/* the targets the faces of the game have */
static bool const lipsync_target_used[k_maximum_lipsync_targets] =
{
	true, true, true, true, true, true, true, true, true, true, true, true, true,
	true, true, true, true, true, false, true, true, true, true, false, true, false
};

static real lipsync_head_movement_scale = 0.1f;

/* ---------- code */

static void store_lipsync_data(tag_data *lipsync_data, s_lipsync_header const *header, array_template<s_lipsync_source_track> const *tracks, array_template<long> const *packed_keys)
{
	long tracks_size = tracks->count * sizeof(s_lipsync_source_track);
	long keys_size = packed_keys->count * sizeof(long);
	s_lipsync_header *header_data;
	s_lipsync_source_track *track_data;
	long *key_data;

	tag_data_resize(lipsync_data, sizeof(*header) + tracks_size + keys_size);
	header_data = (s_lipsync_header *)lipsync_data->address;
	csmemcpy(header_data, header, sizeof(*header));
	header_data->track_count = (short)tracks->count;
	track_data = (s_lipsync_source_track *)(header_data + 1);
	csmemcpy(track_data, tracks->elements, tracks_size);
	key_data = (long *)((byte *)track_data + tracks_size);
	csmemcpy(key_data, packed_keys->elements, keys_size);
}

static void file_reference_create_with_extension(s_file_reference *destination, s_file_reference const *source, char const *extension)
{
	char name[256] = "";

	file_reference_get_name(source, FLAG(_name_filename_bit), name);
	csstrnzcat(name, ".", sizeof(name));
	csstrnzcat(name, extension, sizeof(name));
	file_reference_copy(destination, source);
	file_reference_set_name(destination, name);
}

static bool talkback_check(long error)
{
	if (error)
	{
		char message[128] = "";

		talkback_get_error_string(error, sizeof(message), message);
		printf("TalkBack error: %s\n", message);
		return false;
	}

	return true;
}

static void add_lipsync_track(array_template<s_lipsync_source_track> *tracks, array_template<s_lipsync_source_key> *keys, s_lipsync_header const *header, array_template<long> *packed_keys, real maximum_weight, long target_index)
{
	if (target_index < k_maximum_lipsync_targets && lipsync_target_used[target_index])
	{
		long track_index = tracks->count;
		s_lipsync_source_track *track;
		long i;

		tracks->grow_fill(1, 0);
		track = tracks->get_element(track_index);
		track->key_count = (short)keys->count;
		track->first_key_index = (short)packed_keys->count;

		/* the movements of the head */
		if (track_index == 18 || track_index == 19 || track_index == 20 || track_index == 21 || track_index == 22)
		{
			real scale = lipsync_head_movement_scale;

			if (maximum_weight > k_lipsync_maximum_head_movement)
			{
				scale = lipsync_head_movement_scale / maximum_weight * k_lipsync_maximum_head_movement;
			}
			for (i = 0; i < keys->count; i++)
			{
				s_lipsync_source_key *key = keys->get_element(i);

				key->weight *= scale;
			}
		}

		if (track_index == 17 || track_index == 15 || track_index == 16)
		{
			for (i = 0; i < keys->count; i++)
			{
				s_lipsync_source_key *key = keys->get_element(i);

				key->weight = PIN(key->weight, 0.0f, 1.0f);
			}
		}

		packed_keys->grow_fill(track->key_count, 0);
		for (i = 0; i < track->key_count; i++)
		{
			s_lipsync_source_key const *key = keys->get_element(i);

			lipsync_pack_key_data(header, (s_lipsync_key *)packed_keys->get_element(track->first_key_index + i), key->time, key->weight);
		}
	}
}

/* the text files that TalkBack's own editor writes */
static bool import_lipsync_text_file(s_file_reference *file, tag_data *lipsync_data)
{
	unsigned long file_size;
	char *file_data = (char *)file_read_into_memory(file, &file_size);

	if (file_data)
	{
		file_data[file_size - 1] = '\0';

		c_string_parser string_parser;
		char text[256];
		real real_value;

		string_parser.set_token_delimiters("\n\r");
		string_parser.set_text(file_data);
		string_parser.get_string(text, sizeof(text));

		if (strncmp(text, "ltf", 3) == 0 && string_parser.get_real(&real_value) && real_value == 1.0f)
		{
			s_lipsync_header header;
			long long_value;

			header.unknown4 = 0;
			header.track_count = 0;
			header.version_number = k_lipsync_version_number;
			header.key_time_scale = 0.0f;
			header.inverse_key_time_scale = 0.0f;

			if (string_parser.get_long(&long_value))
			{
				long index;
				real start;
				real end;
				real duration;
				long total_tracks;

				for (long phonemes_left = long_value; phonemes_left > 0; phonemes_left--)
				{
					string_parser.get_string(text, sizeof(text));
					sscanf(text, "%i %f %f", &index, &start, &end);
				}

				duration = end + 1.0f;
				match_assert(THIS_FILE, 228, duration>0.0f);
				header.key_time_scale = SHORT_MAX / duration;
				header.inverse_key_time_scale = duration / SHORT_MAX;

				if (string_parser.get_long(&total_tracks) && total_tracks > 0)
				{
					array_template<long> key_array;
					array_template<s_lipsync_source_track> track_array;

					for (long track_index = 0; track_index < total_tracks; track_index++)
					{
						long total_keys;

						string_parser.get_string(text, sizeof(text));
						string_parser.get_long(&total_keys);

						array_template<s_lipsync_source_key> raw_keys;
						real maximum_weight;

						raw_keys.clear();
						maximum_weight = 0.0f;

						if (total_keys > 0)
						{
							string_parser.set_token_delimiters("\n\r ");
							raw_keys.grow_fill(total_keys, 0);
							for (long key_index = 0; key_index < total_keys; key_index++)
							{
								s_lipsync_source_key *key = raw_keys.get_element(key_index);

								string_parser.get_real(&key->time);
								string_parser.get_real(&key->weight);
								key->time *= 0.001f; /* from milliseconds */
								maximum_weight = MAX(maximum_weight, (real)fabs(key->weight));
							}
							string_parser.set_token_delimiters("\n\r");
						}

						add_lipsync_track(&track_array, &raw_keys, &header, &key_array, maximum_weight, track_index);
					}

					store_lipsync_data(lipsync_data, &header, &track_array, &key_array);
				}
			}
		}

		match_free(THIS_FILE, 302, file_data);
	}

	return true;
}

static bool import_lipsync_sound_file(s_file_reference const *file, tag_data *lipsync_data)
{
	void *analysis;
	char *file_text = NULL;
	char *text = NULL;
	unsigned long file_text_size = 0;
	s_talkback_analysis_settings settings;
	s_talkback_sound_properties properties;
	s_file_reference text_file;
	char sound_path[256];

	settings.size = sizeof(settings);
	settings.frames_per_second = 30;
	settings.unknown8 = 0;
	settings.unknownC = NONE;
	settings.unknown10 = 0;

	/* what is said, from a file beside the sound */
	file_reference_get_fullpath(file, sound_path);
	file_reference_create_with_extension(&text_file, file, "txt");
	if (file_exists(&text_file))
	{
		file_text = (char *)file_read_into_memory_with_null_padding(&text_file, &file_text_size, 2);
		if (file_text && file_text_size > 2)
		{
			if (*(word *)file_text == 0xFEFF || *(word *)file_text == 0xFFFE)
			{
				error(_error_silent, "unicode text file encountered, unable to parse.");
			}
			else
			{
				unsigned long text_size = file_text_size + 8;

				text = (char *)match_malloc(THIS_FILE, 375, text_size);
				if (text)
				{
					csmemset(text, 0, text_size);
					if (!talkback_check(talkback_convert_text(file_text, file_text_size, text)))
					{
						match_free(THIS_FILE, 387, text);
						text = NULL;
					}
				}
			}
		}
	}

	printf("Initializing TalkBack...\n");
	if (talkback_check(talkback_startup("./data/lipsync_data")))
	{
		properties.size = sizeof(properties);
		if (talkback_check(talkback_get_sound_properties(sound_path, &properties)))
		{
			s_lipsync_header header;
			real duration;

			printf("SOUND PROPERTIES\n");
			printf(" channels       : %i\n", properties.channel_count);
			printf(" bits per sample: %i\n", properties.bits_per_sample);
			printf(" sample rate    : %i\n", properties.sample_rate);
			printf(" duration       : %f\n", properties.duration);
			printf(" can be analyzed: %s\n", properties.can_be_analyzed ? "yes" : "no");
			printf(" clipped        : %s\n", properties.is_clipped ? "yes" : "no");
			printf(" decibel range  : %f\n", properties.decibel_range);
			printf(" quality        : %i (%s)\n", properties.quality, properties.quality > 45 ? "good" : "poor");
			printf(" text           : %.58s%s\n", text ? text : "none", "");

			duration = (real)(properties.duration + 1.0);
			match_assert(THIS_FILE, 429, duration>0.0f);
			header.unknown4 = 0;
			header.track_count = 0;
			header.version_number = k_lipsync_version_number;
			header.key_time_scale = SHORT_MAX / duration;
			header.inverse_key_time_scale = duration / SHORT_MAX;

			analysis = NULL;
			printf("Analyzing with custom configuration...\n");
			if (talkback_check(talkback_analyze(&analysis, sound_path, text, &settings)))
			{
				long count;

				printf("Extracting speech target keys...\n");
				count = 0;
				talkback_check(talkback_get_speech_target_count(analysis, &count));
				if (count > 0)
				{
					array_template<s_lipsync_source_track> tracks;
					array_template<long> packed_keys;
					long target_count;

					for (long target_index = 0; target_index < count; target_index++)
					{
						long key_count = 0;

						if (!talkback_check(talkback_get_speech_target_key_count(analysis, target_index, &key_count)))
						{
							goto done;
						}

						array_template<s_lipsync_source_key> keys;
						real maximum_weight;

						keys.clear();
						keys.grow_fill(key_count, 0);
						maximum_weight = 0.0f;
						for (long key_index = 0; key_index < key_count; key_index++)
						{
							s_lipsync_source_key *key = keys.get_element(key_index);
							double time = 0.0;
							double weight = 0.0;
							double derivative_in = 0.0;
							double derivative_out = 0.0;

							if (!talkback_check(talkback_get_speech_target_key(analysis, target_index, key_index, &time, &weight, &derivative_in, &derivative_out)))
							{
								goto done;
							}
							key->time = (real)time;
							key->weight = (real)weight;
							maximum_weight = MAX(maximum_weight, (real)fabs(key->weight));
						}

						add_lipsync_track(&tracks, &keys, &header, &packed_keys, maximum_weight, target_index);
					}

					target_count = count;
					puts("Extracting gesture keys...");
					count = 0;
					if (!talkback_check(talkback_get_gesture_count(analysis, &count)))
					{
						goto done;
					}

					for (long gesture_index = 0; gesture_index < count; gesture_index++)
					{
						long key_count = 0;

						if (!talkback_check(talkback_get_gesture_key_count(analysis, gesture_index, &key_count)))
						{
							goto done;
						}

						array_template<s_lipsync_source_key> keys;
						real maximum_weight;

						keys.clear();
						keys.grow_fill(key_count, 0);
						maximum_weight = 0.0f;
						for (long key_index = 0; key_index < key_count; key_index++)
						{
							s_lipsync_source_key *key = keys.get_element(key_index);
							double time = 0.0;
							double weight = 0.0;
							double derivative_in = 0.0;
							double derivative_out = 0.0;

							if (!talkback_check(talkback_get_gesture_key(analysis, gesture_index, key_index, &time, &weight, &derivative_in, &derivative_out)))
							{
								goto done;
							}
							key->time = (real)time;
							key->weight = (real)weight;
							maximum_weight = MAX(maximum_weight, (real)fabs(key->weight));
						}

						long track_index = target_count + gesture_index;

						add_lipsync_track(&tracks, &keys, &header, &packed_keys, maximum_weight, track_index);
					}

					store_lipsync_data(lipsync_data, &header, &tracks, &packed_keys);
				}
			}
		}
	}

done:
	if (text)
	{
		match_free(THIS_FILE, 572, text);
	}
	if (file_text)
	{
		match_free(THIS_FILE, 576, file_text);
	}

	printf("Freeing the analysis...\n");
	talkback_check(talkback_free_analysis(&analysis));
	printf("Shutting down TalkBack...\n");
	talkback_check(talkback_shutdown());

	return false;
}

bool import_lipsync_track(s_file_reference const *file, tag_data *lipsync_data)
{
	s_file_reference text_file;

	file_reference_create_with_extension(&text_file, file, "ltf");
	tag_data_resize(lipsync_data, 0);
	if (file_exists(&text_file))
	{
		import_lipsync_text_file(&text_file, lipsync_data);
	}
	else
	{
		import_lipsync_sound_file(file, lipsync_data);
	}

	return true;
}
