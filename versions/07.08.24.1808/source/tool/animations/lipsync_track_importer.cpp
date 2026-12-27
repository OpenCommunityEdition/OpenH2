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

struct s_lipsync_key
{
	short time;
	short weight;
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

/* ---------- prototypes */

static void file_reference_create_with_extension(s_file_reference *destination, s_file_reference const *source, char const *extension);
static bool import_lipsync_text_file(s_file_reference *file, tag_data *lipsync_data);
static void add_lipsync_track(s_lipsync_header const *header, array_template<s_lipsync_source_track> *tracks, array_template<s_lipsync_key> *packed_keys, array_template<s_lipsync_source_key> *keys, real maximum_weight, long target_index);
static void store_lipsync_data(s_lipsync_header const *header, array_template<s_lipsync_source_track> const *tracks, array_template<s_lipsync_key> const *packed_keys, tag_data *lipsync_data);
static bool import_lipsync_sound_file(s_file_reference const *file, tag_data *lipsync_data);

/* ---------- globals */

static real const k_lipsync_maximum_head_movement = 10.0f;

/* the targets the faces of the game have */
static bool const lipsync_target_used[k_maximum_lipsync_targets] =
{
	true, true, true, true, true, true, true, true, true, true, true, true, true,
	true, true, true, true, true, false, true, true, true, true, false, true, false
};

static real lipsync_head_movement_scale = 1.0f / k_lipsync_maximum_head_movement;

/* ---------- code */

bool import_lipsync_track(s_file_reference const *file, tag_data *lipsync_data)
{
	s_file_reference ltf_file_reference;

	file_reference_create_with_extension(&ltf_file_reference, file, "ltf");
	tag_data_resize(lipsync_data, 0);
	if (file_exists(&ltf_file_reference))
	{
		import_lipsync_text_file(&ltf_file_reference, lipsync_data);
	}
	else
	{
		import_lipsync_sound_file(file, lipsync_data);
	}

	return true;
}

static void file_reference_create_with_extension(s_file_reference *destination, s_file_reference const *source, char const *extension)
{
	char filename[256] = "";

	file_reference_get_name(source, FLAG(_name_filename_bit), filename);
	csstrnzcat(filename, ".", sizeof(filename));
	csstrnzcat(filename, extension, sizeof(filename));
	file_reference_copy(destination, source);
	file_reference_set_name(destination, filename);
}

/* the text files that the editor of TalkBack writes */
static bool import_lipsync_text_file(s_file_reference *file, tag_data *lipsync_data)
{
	unsigned long file_size;
	wchar_t *file_data = (wchar_t *)file_read_into_memory(file, &file_size);

	if (file_data)
	{
		wchar_t text[256];
		real real_value;
		long long_value;

		file_data[file_size - 1] = 0; // file_size counts bytes: a bug of the original

		c_string_parser string_parser;

		string_parser.set_token_delimiters(L"\n\r");
		string_parser.set_text(file_data);
		string_parser.get_string(text, NUMBEROF(text));

		if (wcsncmp(text, L"ltf", 3) == 0 && string_parser.get_real(&real_value) && real_value == 1.0f)
		{
			s_lipsync_header header;

			header.unknown4 = 0;
			header.track_count = 0;
			header.version_number = k_lipsync_version_number;
			header.key_time_scale = 0.0f;
			header.inverse_key_time_scale = 0.0f;

			if (string_parser.get_long(&long_value))
			{
				long phonemes_left = long_value;
				long index;
				real start;
				real end;

				while (phonemes_left > 0)
				{
					string_parser.get_string(text, NUMBEROF(text));
					swscanf_s(text, L"%i %f %f", &index, &start, &end);
					phonemes_left--;
				}

				real duration = end + 1.0f;
				long total_tracks;

				match_assert(THIS_FILE, 231, duration>0.0f);
				header.key_time_scale = SHORT_MAX / duration;
				header.inverse_key_time_scale = duration / SHORT_MAX;

				if (string_parser.get_long(&total_tracks) && total_tracks > 0)
				{
					array_template<s_lipsync_key> key_array;
					array_template<s_lipsync_source_track> track_array;
					long unused = 0; // so in the original

					for (long track_index = 0; track_index < total_tracks; track_index++)
					{
						long total_keys;

						string_parser.get_string(text, NUMBEROF(text));
						string_parser.get_long(&total_keys);

						array_template<s_lipsync_source_key> raw_keys;

						raw_keys.clear();

						real maximum_weight = 0.0f;

						if (total_keys > 0)
						{
							string_parser.set_token_delimiters(L"\n\r ");
							raw_keys.grow_fill(total_keys, 0);

							long key_index = 0;

							for (key_index = 0; key_index < total_keys; key_index++)
							{
								s_lipsync_source_key *key = raw_keys.get_element(key_index);

								string_parser.get_real(&key->time);
								string_parser.get_real(&key->weight);
								key->time *= 0.001f; /* from milliseconds */
								maximum_weight = MAX(maximum_weight, fabsf(key->weight));
							}
							string_parser.set_token_delimiters(L"\n\r");
						}

						add_lipsync_track(&header, &track_array, &key_array, &raw_keys, maximum_weight, track_index);
					}

					store_lipsync_data(&header, &track_array, &key_array, lipsync_data);
				}
			}
		}

		match_free(THIS_FILE, 305, file_data);
	}

	return true;
}

static void add_lipsync_track(s_lipsync_header const *header, array_template<s_lipsync_source_track> *tracks, array_template<s_lipsync_key> *packed_keys, array_template<s_lipsync_source_key> *keys, real maximum_weight, long target_index)
{
	if (target_index < k_maximum_lipsync_targets && lipsync_target_used[target_index])
	{
		long track_index = tracks->count;

		tracks->grow_fill(1, 0);

		s_lipsync_source_track *track = tracks->get_element(track_index);

		track->key_count = (short)keys->count;
		track->first_key_index = (short)packed_keys->count;

		/* the movements of the head */
		if (track_index == 18 || track_index == 19 || track_index == 20 || track_index == 21 || track_index == 22)
		{
			real scale = lipsync_head_movement_scale;

			if (maximum_weight > k_lipsync_maximum_head_movement)
			{
				scale = k_lipsync_maximum_head_movement / maximum_weight * scale;
			}
			for (long key_index = 0; key_index < keys->count; key_index++)
			{
				s_lipsync_source_key *key = keys->get_element(key_index);

				key->weight *= scale;
			}
		}

		if (track_index == 17 || track_index == 15 || track_index == 16)
		{
			for (long key_index = 0; key_index < keys->count; key_index++)
			{
				s_lipsync_source_key *key = keys->get_element(key_index);

				key->weight = PIN(key->weight, 0.0f, 1.0f);
			}
		}

		packed_keys->grow_fill(track->key_count, 0);
		for (long key_index = 0; key_index < track->key_count; key_index++)
		{
			s_lipsync_source_key const *key = keys->get_element(key_index);
			s_lipsync_key *packed_key = packed_keys->get_element(track->first_key_index + key_index);

			lipsync_pack_key_data(header, packed_key, key->time, key->weight);
		}
	}
}

static void store_lipsync_data(s_lipsync_header const *header, array_template<s_lipsync_source_track> const *tracks, array_template<s_lipsync_key> const *packed_keys, tag_data *lipsync_data)
{
	long tracks_size = tracks->count * sizeof(s_lipsync_source_track);
	long keys_size = packed_keys->count * sizeof(s_lipsync_key);

	tag_data_resize(lipsync_data, sizeof(*header) + tracks_size + keys_size);

	s_lipsync_header *header_data = (s_lipsync_header *)tag_data_get_address(lipsync_data);

	csmemcpy(header_data, header, sizeof(*header));
	header_data->track_count = (short)tracks->count;

	byte *track_data = (byte *)(header_data + 1);

	csmemcpy(track_data, tracks->elements, tracks_size);
	csmemcpy(track_data + tracks_size, packed_keys->elements, keys_size);
}

/* 2004 looked for the shapes of the mouth in the sound with TalkBack */
static bool import_lipsync_sound_file(s_file_reference const *file, tag_data *lipsync_data)
{
	return true;
}
