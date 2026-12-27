/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifndef TAG_BUILD
#include "cache/physical_memory_map.h"
#endif
#include "cache/sound_cache.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "sound/game_sound_definitions.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifndef TAG_BUILD
#include "math/integer_math.h"
#else
#include "geometry/geometry_block.h"
#include "math/integer_math.h"
#include <algorithm>
#include <iterator>
#include <set>
#endif

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_cache_file_definitions.cpp"

#ifdef TAG_BUILD
/* what a sound is in a cache file */
#define CACHE_FILE_SOUND_TAG '$#!+'
#endif

#ifdef TAG_BUILD

/* ---------- types */

/* An order for things that only have to be told apart. */
class c_memcmp_compare
{
public:
	template<typename t_type>
	bool operator()(t_type const &a, t_type const &b) const
	{
		return csmemcmp(&a, &b, sizeof(t_type)) < 0;
	}
};

typedef std::set<s_sound_definition_playback_parameters, c_memcmp_compare> t_playback_parameters_set;
typedef std::set<s_sound_definition_scale_modifiers, c_memcmp_compare> t_scale_modifiers_set;
typedef std::set<s_cache_file_sound_pitch_range_parameters, c_memcmp_compare> t_pitch_range_parameters_set;
typedef std::set<string_id> t_string_id_set;
typedef std::set<s_sound_permutation_chunk, c_memcmp_compare> t_chunk_set;

/* ---------- globals */

/* the sounds of classes that can be edited in a cache file do not share their parameters with other sounds */
bool g_cache_file_sounds_are_editable = false;

extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition simple_platform_sound_playback_struct;

TAG_BLOCK(sound_gestalt_playback_block, SHORT_MAX, sizeof(s_sound_definition_playback_parameters), NULL, NULL, NULL)
{
	{ _field_struct, "", &sound_playback_parameters_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_scale_block, SHORT_MAX, sizeof(s_sound_definition_scale_modifiers), NULL, NULL, NULL)
{
	{ _field_struct, "", &sound_scale_modifiers_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_import_names_block, SHORT_MAX, sizeof(string_id), NULL, NULL, NULL)
{
	{ _field_string_id, "import name^" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_pitch_range_parameters_block, SHORT_MAX, sizeof(s_cache_file_sound_pitch_range_parameters), NULL, NULL, NULL)
{
	{ _field_short_integer, "natural pitch:cents" },
	{ _field_short_integer_bounds, "bend bounds:cents#the range of pitches that will be represented using this sample." },
	{ _field_short_integer_bounds, "max gain pitch bounds:cents" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_permutations_block, SHORT_MAX, sizeof(s_cache_file_sound_permutation), NULL, NULL, NULL)
{
	{ _field_short_block_index, "name^", &sound_gestalt_import_names_block },
	{ _field_short_integer, "encoded skip fraction" },
	{ _field_char_integer, "encoded gain:dB" },
	{ _field_char_integer, "permutation info index" },
	{ _field_short_integer, "language neutral time:ms" },
	{ _field_long_integer, "sample size" },
	{ _field_short_block_index, "first chunk", &sound_permutation_chunk_block },
	{ _field_short_integer, "chunk count" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_pitch_ranges_block, SHORT_MAX, sizeof(s_cache_file_sound_pitch_range), NULL, NULL, NULL)
{
	{ _field_short_block_index, "name^", &sound_gestalt_import_names_block },
	{ _field_short_block_index, "parameters", &sound_gestalt_pitch_range_parameters_block },
	{ _field_short_integer, "encoded permutation data" },
	{ _field_short_integer, "first runtime permutation flag index" },
	{ _field_short_block_index, "first permutation", &sound_gestalt_permutations_block },
	{ _field_short_integer, "permutation count" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_custom_playback_block, SHORT_MAX, sizeof(s_platform_sound_playback_definition), NULL, NULL, NULL)
{
	{ _field_struct, "playback definition", &simple_platform_sound_playback_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_runtime_permutation_bit_vector_block, SHORT_MAX, sizeof(char), NULL, NULL, NULL)
{
	{ _field_char_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_promotions_block, SHORT_MAX, sizeof(s_sound_promotion_parameters), NULL, NULL, NULL)
{
	{ _field_struct, "", &sound_promotion_parameters_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_gestalt_extra_info_block, SHORT_MAX, sizeof(s_cache_file_sound_definition_extra_info), NULL, NULL, NULL)
{
	{ _field_block, "encoded permutation section", &sound_encoded_dialogue_section_block },
	{ _field_struct, "geometry block info", &global_geometry_block_info_struct },
	FIELD_TERMINATOR
};

TAG_GROUP(sound_cache_file_gestalt, SOUND_CACHE_FILE_GESTALT_TAG, 1, sizeof(s_sound_cache_file_gestalt_definition), 0, NONE, NULL)
{
	{ _field_block, "playbacks", &sound_gestalt_playback_block },
	{ _field_block, "scales", &sound_gestalt_scale_block },
	{ _field_block, "import names", &sound_gestalt_import_names_block },
	{ _field_block, "pitch range parameters", &sound_gestalt_pitch_range_parameters_block },
	{ _field_block, "pitch ranges", &sound_gestalt_pitch_ranges_block },
	{ _field_block, "permutations", &sound_gestalt_permutations_block },
	{ _field_block, "custom playbacks", &sound_gestalt_custom_playback_block },
	{ _field_block, "runtime permutation flags", &sound_gestalt_runtime_permutation_bit_vector_block },
	{ _field_block, "chunks", &sound_permutation_chunk_block },
	{ _field_block, "promotions", &sound_gestalt_promotions_block },
	{ _field_block, "extra infos", &sound_gestalt_extra_info_block },
	FIELD_TERMINATOR
};

TAG_GROUP(cache_file_sound, CACHE_FILE_SOUND_TAG, 1, sizeof(s_cache_file_sound_definition), 0, NONE, NULL)
{
	{ _field_word_flags, "flags", &sound_flags },
	{ _field_char_enum, "sound class*", &sound_class_enum },
	{ _field_char_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_char_enum, "encoding*", &sound_encoding_enum },
	{ _field_char_enum, "compression*", &sound_compression_enum },
	{ _field_short_integer, "playback index" },
	{ _field_short_integer, "first pitch range index" },
	{ _field_char_integer, "pitch range count" },
	{ _field_char_integer, "scale index" },
	{ _field_char_integer, "promotion index" },
	{ _field_char_integer, "custom playback index" },
	{ _field_short_integer, "extra info index" },
	{ _field_long_integer, "maximum play time:ms" },
	FIELD_TERMINATOR
};

/* ---------- public code */

bool cache_file_sound_definitions_create_gestalt(s_cache_file_header *header, bool build_for_shared)
{
	bool success = false;

	if (!build_for_shared)
	{
		s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

		match_assert(THIS_FILE, 226, sound_globals);

		if (sound_globals)
		{
			sound_globals->runtime_gestalt_sound_definition_index = tag_new(SOUND_CACHE_FILE_GESTALT_TAG, "I've got a lovely bunch of coconuts");

			if (sound_globals->runtime_gestalt_sound_definition_index != NONE)
			{
				success = true;
			}
		}

		header->custom_sound_gestalt_index = NONE;
	}
	else
	{
		long shared_gestalt_index;

		match_assert(THIS_FILE, 241, header);
		shared_gestalt_index = tag_new(SOUND_CACHE_FILE_GESTALT_TAG, "I've got a lovely bunch of coconuts");
		match_assert(THIS_FILE, 245, shared_gestalt_index!=NONE);
		match_assert(THIS_FILE, 246, DATUM_INDEX_TO_ABSOLUTE_INDEX(shared_gestalt_index)>=FIRST_SHARED_TAG_INSTANCE_INDEX);

		header->custom_sound_gestalt_index = tag_new(SOUND_CACHE_FILE_GESTALT_TAG, "I've got custom multiplayer coconuts, and I don't know why!");

		if (header->custom_sound_gestalt_index != NONE)
		{
			success = true;
		}
	}

	return success;
}

/* Collects the parts of all sounds in the gestalt, equal ones only once, and puts the packed definitions into the tags of the sounds. */
bool cache_file_sound_definitions_build_gestalt(s_cache_file_header *header, bool build_for_shared)
{
	bool success = false;
	long gestalt_index = NONE;

	if (!build_for_shared)
	{
		s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

		match_assert(THIS_FILE, 270, sound_globals);

		if (sound_globals)
		{
			gestalt_index = sound_globals->runtime_gestalt_sound_definition_index;
		}
	}
	else
	{
		match_assert(THIS_FILE, 279, header);
		gestalt_index = header->custom_sound_gestalt_index;
	}

	if (gestalt_index != NONE)
	{
		s_sound_cache_file_gestalt_definition *gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, gestalt_index);
		t_playback_parameters_set playback_set;
		t_scale_modifiers_set scale_set;
		t_pitch_range_parameters_set pitch_range_gestalt_set;
		t_string_id_set import_names_set;
		t_chunk_set chunk_set; /* never filled; that its elements are chunks is a guess from their size */
		long pitch_range_count = 0;
		long permutation_count = 0;
		long chunk_count = 0;
		long custom_playback_count = 0;
		long promotion_count = 0;
		long extra_info_count = 0;
		long editable_playback_count = 0;
		long editable_scale_count = 0;
		long permutation_flag_count = 0;
		{
			tag_iterator iterator;

			tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

			long sound_definition_index;

			while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
			{
				/* the sounds of the shared maps are not taken again */
				if (build_for_shared && DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
				{
					break;
				}

				sound_definition *sound = sound_definition_get(sound_definition_index);

				if (g_cache_file_sounds_are_editable && sound_class_get(sound->class_index)->allow_cache_file_editing())
				{
					editable_scale_count++;
					editable_playback_count++;
				}
				else
				{
					playback_set.insert(sound->playback);
					scale_set.insert(sound->scale);
				}

				pitch_range_count += sound->pitch_ranges.count;

				for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
				{
					s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);
					s_cache_file_sound_pitch_range_parameters pitch_range_gestalt;

					pitch_range_gestalt.natural_pitch = range->natural_pitch;
					pitch_range_gestalt.bend = range->bend;
					pitch_range_gestalt.runtime_bend = range->runtime_bend;
					pitch_range_gestalt_set.insert(pitch_range_gestalt);
					import_names_set.insert(range->name);
					permutation_count += range->permutations.count;

					if (!sound_class_get(sound->class_index)->is_deterministic() && range->permutations.count > 1)
					{
						permutation_flag_count += align_up(range->permutations.count, 3);
					}

					for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
					{
						s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

						import_names_set.insert(permutation->import_name);
						chunk_count += permutation->chunks.count;
					}
				}

				if (sound_definition_try_and_get_extra_info(sound))
				{
					extra_info_count++;
				}

				if (sound_definition_try_and_get_promotion_parameters(sound))
				{
					promotion_count++;
				}

				if (sound_definition_try_and_get_platform_playback(sound))
				{
					custom_playback_count++;
				}
			}
		}

		if (tag_block_resize(&gestalt->playback_parameters, playback_set.size() + editable_playback_count)
			&& tag_block_resize(&gestalt->scale_parameters, scale_set.size() + editable_scale_count)
			&& tag_block_resize(&gestalt->import_names, import_names_set.size())
			&& tag_block_resize(&gestalt->pitch_range_parameters, pitch_range_gestalt_set.size())
			&& tag_block_resize(&gestalt->pitch_ranges, pitch_range_count)
			&& tag_block_resize(&gestalt->permutations, permutation_count)
			&& tag_block_resize(&gestalt->custom_playbacks, custom_playback_count)
			&& tag_block_resize(&gestalt->encoded_pitch_range_permutation_flags, permutation_flag_count / CHAR_BITS)
			&& tag_block_resize(&gestalt->chunks, chunk_count)
			&& tag_block_resize(&gestalt->promotions, promotion_count)
			&& tag_block_resize(&gestalt->extra_infos, extra_info_count))
		{
			if (gestalt->playback_parameters.count)
			{
				std::copy(playback_set.begin(), playback_set.end(), TAG_BLOCK_GET_RANGE(&gestalt->playback_parameters, 0, playback_set.size(), s_sound_definition_playback_parameters));
			}

			if (gestalt->scale_parameters.count)
			{
				std::copy(scale_set.begin(), scale_set.end(), TAG_BLOCK_GET_RANGE(&gestalt->scale_parameters, 0, scale_set.size(), s_sound_definition_scale_modifiers));
			}

			if (gestalt->import_names.count)
			{
				std::copy(import_names_set.begin(), import_names_set.end(), TAG_BLOCK_GET_RANGE(&gestalt->import_names, 0, import_names_set.size(), string_id));
			}

			if (gestalt->pitch_range_parameters.count)
			{
				std::copy(pitch_range_gestalt_set.begin(), pitch_range_gestalt_set.end(), TAG_BLOCK_GET_RANGE(&gestalt->pitch_range_parameters, 0, pitch_range_gestalt_set.size(), s_cache_file_sound_pitch_range_parameters));
			}

			tag_iterator iterator;

			tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

			long sound_definition_index;
			long next_playback_index = playback_set.size();
			long next_scale_index = scale_set.size();
			long next_pitch_range_index = 0;
			long next_permutation_index = 0;
			long next_chunk_index = 0;
			long next_custom_playback_index = 0;
			long next_promotion_index = 0;
			long next_extra_info_index = 0;
			long next_permutation_flag_index = 0;

			while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
			{
				/* the sounds of the shared maps are not taken again */
				if (build_for_shared && DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
				{
					break;
				}

				sound_definition *sound = sound_definition_get(sound_definition_index);
				bool editable = g_cache_file_sounds_are_editable && sound_class_get(sound->class_index)->allow_cache_file_editing();
				s_cache_file_sound_definition cached_sound;

				cached_sound.flags = (unsigned short)sound->flags;
				cached_sound.class_index = sound->class_index;
				cached_sound.sample_rate = sound->sample_rate;
				cached_sound.encoding = sound->encoding;
				cached_sound.compression = sound->compression;
				cached_sound.maximum_play_milliseconds = sound->maximum_play_milliseconds;

				if (!editable)
				{
					unsigned long playback_index = std::distance(playback_set.begin(), playback_set.find(sound->playback));

					if (playback_index>=playback_set.size())
					{
						match_vassert(THIS_FILE, 479, false, "unaccounted playback parameter");

						goto done;
					}

					cached_sound.playback_index = (short)playback_index;
				}
				else
				{
					*TAG_BLOCK_GET_ELEMENT(&gestalt->playback_parameters, next_playback_index, s_sound_definition_playback_parameters) = sound->playback;
					cached_sound.playback_index = (short)next_playback_index++;
				}

				if (!editable)
				{
					unsigned long scale_index = std::distance(scale_set.begin(), scale_set.find(sound->scale));

					if (scale_index>=scale_set.size())
					{
						match_vassert(THIS_FILE, 498, false, "unaccounted scale parameter");

						goto done;
					}

					cached_sound.scale_index = scale_index;
				}
				else
				{
					*TAG_BLOCK_GET_ELEMENT(&gestalt->scale_parameters, next_scale_index, s_sound_definition_scale_modifiers) = sound->scale;
					cached_sound.scale_index = next_scale_index;
					next_scale_index++;
				}

				cached_sound.first_pitch_range_index = (short)next_pitch_range_index;
				cached_sound.pitch_range_count = (char)sound->pitch_ranges.count;

				for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++, next_pitch_range_index++)
				{
					s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);
					s_cache_file_sound_pitch_range *packed_range = TAG_BLOCK_GET_ELEMENT(&gestalt->pitch_ranges, next_pitch_range_index, s_cache_file_sound_pitch_range);
					s_cache_file_sound_pitch_range_parameters pitch_range_gestalt;

					pitch_range_gestalt.natural_pitch = range->natural_pitch;
					pitch_range_gestalt.bend = range->bend;
					pitch_range_gestalt.runtime_bend = range->runtime_bend;

					unsigned long parameter_index = std::distance(pitch_range_gestalt_set.begin(), pitch_range_gestalt_set.find(pitch_range_gestalt));

					if (parameter_index>=pitch_range_gestalt_set.size())
					{
						match_vassert(THIS_FILE, 528, false, "unaccounted pitch range parameter");

						goto done;
					}

					packed_range->pitch_range_parameter_index = (short)parameter_index;

					unsigned long range_name_index = std::distance(import_names_set.begin(), import_names_set.find(range->name));

					if (range_name_index>=import_names_set.size())
					{
						match_vassert(THIS_FILE, 540, false, "unaccounted pitch range name");

						goto done;
					}

					packed_range->import_name_index = (short)range_name_index;
					packed_range->first_permutation_index = (short)next_permutation_index;
					packed_range->permutation_count = (short)range->permutations.count;

					if (!sound_class_get(sound->class_index)->is_deterministic() && range->permutations.count > 1)
					{
						packed_range->internal_first_flag_index = (unsigned short)next_permutation_flag_index;
						next_permutation_flag_index += align_up(range->permutations.count, 3);
						packed_range->internal_runtime_last_permutation_index = NONE;
						packed_range->internal_runtime_discarded_permutation_index = NONE;
					}
					else
					{
						packed_range->internal_first_flag_index = (unsigned short)range->get_first_deterministic_flag_index(sound);
					}

					for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++, next_permutation_index++)
					{
						s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
						s_cache_file_sound_permutation *packed_permutation = TAG_BLOCK_GET_ELEMENT(&gestalt->permutations, next_permutation_index, s_cache_file_sound_permutation);
						unsigned long permutation_name_index = std::distance(import_names_set.begin(), import_names_set.find(permutation->import_name));

						if (permutation_name_index>=import_names_set.size())
						{
							match_vassert(THIS_FILE, 573, false, "unaccounted permutation name");

							goto done;
						}

						packed_permutation->import_name_index = (short)permutation_name_index;
						packed_permutation->encoded_skip_fraction = (unsigned short)PIN((long)(permutation->skip_fraction * UNSIGNED_SHORT_MAX), 0, UNSIGNED_SHORT_MAX);
						packed_permutation->encoded_gain_db = (char)permutation->gain_db.to_real();
						packed_permutation->permutation_info_index = permutation->permutation_info_index;
						packed_permutation->language_neutral_milliseconds = permutation->language_neutral_milliseconds;
						packed_permutation->sample_size = permutation->sample_size;
						packed_permutation->first_chunk_index = (short)next_chunk_index;
						packed_permutation->chunk_count = (short)permutation->chunks.count;

						for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++, next_chunk_index++)
						{
							s_sound_permutation_chunk const *chunk = sound_permutation_get_chunk(permutation, chunk_index);

							s_sound_permutation_chunk *packed_chunk = TAG_BLOCK_GET_ELEMENT(&gestalt->chunks, next_chunk_index, s_sound_permutation_chunk);

							*packed_chunk = *chunk;
						}

						if (next_chunk_index!=packed_permutation->first_chunk_index+packed_permutation->chunk_count)
						{
							match_vassert(THIS_FILE, 597, false, "mismatch in chunks");

							goto done;
						}
					}

					if (next_permutation_index!=packed_range->first_permutation_index+packed_range->permutation_count)
					{
						match_vassert(THIS_FILE, 604, false, "mismatch in permutations");

						goto done;
					}
				}

				s_sound_definition_extra_info *extra_info = sound_definition_try_and_get_extra_info(sound);

				if (extra_info)
				{
					s_cache_file_sound_definition_extra_info *packed_extra_info = TAG_BLOCK_GET_ELEMENT(&gestalt->extra_infos, next_extra_info_index, s_cache_file_sound_definition_extra_info);

					/* the gestalt takes over the blocks */
					packed_extra_info->block_info = extra_info->block_info;
					packed_extra_info->encoded_dialogue_section = extra_info->encoded_dialogue_section;
					tag_block_initialize(&extra_info->block_info.resources, extra_info->block_info.resources.definition);
					geometry_block_info_initialize(&extra_info->block_info);
					tag_block_initialize(&extra_info->encoded_dialogue_section, extra_info->encoded_dialogue_section.definition);
					tag_block_delete_all_elements(&extra_info->language_permutation_infos);
					cached_sound.extra_info_index = (short)next_extra_info_index++;
				}
				else
				{
					cached_sound.extra_info_index = NONE;
				}

				if (sound_definition_try_and_get_promotion_parameters(sound))
				{
					tag_block fake_promotion_block;

					tag_block_initialize(&fake_promotion_block, gestalt->promotions.definition);
					fake_promotion_block.offset_from_base_address = tag_address_to_offset(sound_definition_try_and_get_promotion_parameters(sound));
					fake_promotion_block.count = 1;
					duplicate_recursive_tag_block(&fake_promotion_block, 0, &gestalt->promotions, next_promotion_index);
					cached_sound.promotion_index = next_promotion_index;
					next_promotion_index++;
				}
				else
				{
					cached_sound.promotion_index = NONE;
				}

				if (sound_definition_try_and_get_platform_playback(sound))
				{
					tag_block fake_playback_block;

					tag_block_initialize(&fake_playback_block, gestalt->custom_playbacks.definition);
					fake_playback_block.offset_from_base_address = tag_address_to_offset(sound_definition_try_and_get_platform_playback(sound));
					fake_playback_block.count = 1;
					duplicate_recursive_tag_block(&fake_playback_block, 0, &gestalt->custom_playbacks, next_custom_playback_index);
					cached_sound.custom_playback_index = next_custom_playback_index;
					next_custom_playback_index++;
				}
				else
				{
					cached_sound.custom_playback_index = NONE;
				}

				tag_block *root_block = tag_get_root_block(sound_definition_index);
				tag_group const *packed_group = tag_group_get(CACHE_FILE_SOUND_TAG);

				tag_block_delete_all_elements(root_block);
				tag_block_initialize(root_block, packed_group->header_block_definition);

				if (!tag_block_resize(root_block, 1))
				{
					goto done;
				}

				*TAG_BLOCK_GET_ELEMENT(root_block, 0, s_cache_file_sound_definition) = cached_sound;
			}

			success = true;
		}
	}

done:
	return success;
}

#endif // TAG_BUILD

#ifndef TAG_BUILD

/* ---------- macros */

/* A block of the only gestalt is used where it lies. */
#define SOUND_GESTALT_REFERENCE_BLOCK(gestalt, block, type) \
	g_sound_gestalt.block##_count = (gestalt)->block.count; \
	g_sound_gestalt.block = g_sound_gestalt.block##_count > 0 ? TAG_BLOCK_GET_ELEMENT(&(gestalt)->block, 0, type) : NULL

/* What the custom gestalt has in common with the shared one is mapped to the shared elements, the rest behind them. */
#define SOUND_GESTALT_BUILD_MAP(block, type, map, unique_count, equal) \
	if (custom_gestalt->block.count > 0) \
	{ \
		map = new long[custom_gestalt->block.count]; \
		\
		if (!map) \
		{ \
			goto done; \
		} \
		\
		for (long i = 0; i < custom_gestalt->block.count; i++) \
		{ \
			bool found = false; \
			\
			for (long j = 0; j < shared_gestalt->block.count; j++) \
			{ \
				if (equal(TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, j, type), TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type))) \
				{ \
					map[i] = j; \
					found = true; \
					break; \
				} \
			} \
			\
			if (!found) \
			{ \
				map[i] = shared_gestalt->block.count + unique_count; \
				unique_count++; \
			} \
		} \
	}

#define SOUND_GESTALT_ELEMENTS_EQUAL(a, b) (csmemcmp(a, b, sizeof(*(a))) == 0)
#define SOUND_GESTALT_VALUES_EQUAL(a, b) (*(a) == *(b))

#define SOUND_GESTALT_MERGE_MAPPED_BLOCK(line, block, type, map) \
	g_sound_gestalt.block = (type *)buffer_position; \
	for (long i = 0; i < shared_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i<g_sound_gestalt.block##_count); \
		g_sound_gestalt.block[i] = *TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, i, type); \
	} \
	for (long i = 0; i < custom_gestalt->block.count; i++) \
	{ \
		long mapped_index = map[i]; \
		if (mapped_index >= shared_gestalt->block.count) \
		{ \
			match_assert(THIS_FILE, line, mapped_index<g_sound_gestalt.block##_count); \
			type const *element = TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type); \
			g_sound_gestalt.block[mapped_index] = *element; \
		} \
	} \
	buffer_position += g_sound_gestalt.block##_count * sizeof(type)

#define SOUND_GESTALT_MERGE_BLOCK(line, block, type) \
	g_sound_gestalt.block = (type *)buffer_position; \
	for (long i = 0; i < shared_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i<g_sound_gestalt.block##_count); \
		type const *element = TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, i, type); \
		g_sound_gestalt.block[i] = *element; \
	} \
	for (long i = 0; i < custom_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i+shared_gestalt->block.count<g_sound_gestalt.block##_count); \
		type const *element = TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type); \
		g_sound_gestalt.block[i + shared_gestalt->block.count] = *element; \
	} \
	buffer_position += g_sound_gestalt.block##_count * sizeof(type)

/* ---------- types */

/* The gestalt of the shared map, or of that and the one of a custom map merged into a buffer. */
struct s_sound_runtime_gestalt
{
	bool initialized;
	s_sound_definition_playback_parameters *playback_parameters;
	long playback_parameters_count;
	s_sound_definition_scale_modifiers *scale_parameters;
	long scale_parameters_count;
	string_id *import_names;
	long import_names_count;
	s_cache_file_sound_pitch_range_parameters *pitch_range_parameters;
	long pitch_range_parameters_count;
	s_cache_file_sound_pitch_range *pitch_ranges;
	long pitch_ranges_count;
	s_cache_file_sound_permutation *permutations;
	long permutations_count;
	s_platform_sound_playback_definition *custom_playbacks;
	long custom_playbacks_count;
	byte *encoded_pitch_range_permutation_flags;
	long encoded_pitch_range_permutation_flags_count;
	s_sound_permutation_chunk *chunks;
	long chunks_count;
	s_sound_promotion_parameters *promotions;
	long promotions_count;
	s_cache_file_sound_definition_extra_info *extra_infos;
	long extra_infos_count;
	byte *buffer;
};

/* ---------- constants */

enum
{
	/* as in game_sound_deterministic.cpp */
	k_maximum_deterministic_sound_flags = 50176,
	k_sound_delay_timer_bits = 5
};

/* ---------- prototypes */

static void sound_runtime_gestalt_initialize(s_sound_cache_file_gestalt_definition *gestalt);
static bool sound_runtime_gestalt_initialize_merged(s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt);

/* ---------- globals */

static s_sound_runtime_gestalt g_sound_gestalt;

/* ---------- private code */

/* Except for g_sound_gestalt and its members, the names of what builds the gestalt at run time are guesses. */
static void sound_runtime_gestalt_initialize(s_sound_cache_file_gestalt_definition *gestalt)
{
	match_assert(THIS_FILE, 738, gestalt!=NULL);
	match_assert(THIS_FILE, 739, !g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 740, g_sound_gestalt.buffer==NULL);

	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, playback_parameters, s_sound_definition_playback_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, scale_parameters, s_sound_definition_scale_modifiers);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, import_names, string_id);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_range_parameters, s_cache_file_sound_pitch_range_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_ranges, s_cache_file_sound_pitch_range);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, permutations, s_cache_file_sound_permutation);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, custom_playbacks, s_platform_sound_playback_definition);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, encoded_pitch_range_permutation_flags, byte);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, chunks, s_sound_permutation_chunk);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, promotions, s_sound_promotion_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, extra_infos, s_cache_file_sound_definition_extra_info);

	g_sound_gestalt.buffer = NULL;
	g_sound_gestalt.initialized = true;
}

/* A custom map has sounds of its own and uses those of the shared map: both work on one gestalt. */
static bool sound_runtime_gestalt_initialize_merged(s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
{
	match_assert(THIS_FILE, 869, shared_gestalt!=NULL);
	match_assert(THIS_FILE, 870, custom_gestalt!=NULL);
	match_assert(THIS_FILE, 871, !g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 872, g_sound_gestalt.buffer==NULL);

	bool success = false;
	long *playback_map = NULL;
	long *scale_map = NULL;
	long *pitch_range_parameters_map = NULL;
	long *import_names_map = NULL;
	long unique_playback_count = 0;
	long unique_scale_count = 0;
	long unique_pitch_range_parameters_count = 0;
	long unique_import_names_count = 0;

	SOUND_GESTALT_BUILD_MAP(playback_parameters, s_sound_definition_playback_parameters, playback_map, unique_playback_count, SOUND_GESTALT_ELEMENTS_EQUAL);
	SOUND_GESTALT_BUILD_MAP(scale_parameters, s_sound_definition_scale_modifiers, scale_map, unique_scale_count, SOUND_GESTALT_ELEMENTS_EQUAL);
	SOUND_GESTALT_BUILD_MAP(pitch_range_parameters, s_cache_file_sound_pitch_range_parameters, pitch_range_parameters_map, unique_pitch_range_parameters_count, SOUND_GESTALT_ELEMENTS_EQUAL);
	SOUND_GESTALT_BUILD_MAP(import_names, string_id, import_names_map, unique_import_names_count, SOUND_GESTALT_VALUES_EQUAL);

	{
		g_sound_gestalt.playback_parameters_count = shared_gestalt->playback_parameters.count + unique_playback_count;
		g_sound_gestalt.scale_parameters_count = shared_gestalt->scale_parameters.count + unique_scale_count;
		g_sound_gestalt.import_names_count = shared_gestalt->import_names.count + unique_import_names_count;
		g_sound_gestalt.pitch_range_parameters_count = shared_gestalt->pitch_range_parameters.count + unique_pitch_range_parameters_count;
		g_sound_gestalt.pitch_ranges_count = shared_gestalt->pitch_ranges.count + custom_gestalt->pitch_ranges.count;
		g_sound_gestalt.permutations_count = shared_gestalt->permutations.count + custom_gestalt->permutations.count;
		g_sound_gestalt.custom_playbacks_count = shared_gestalt->custom_playbacks.count + custom_gestalt->custom_playbacks.count;
		g_sound_gestalt.encoded_pitch_range_permutation_flags_count = shared_gestalt->encoded_pitch_range_permutation_flags.count + custom_gestalt->encoded_pitch_range_permutation_flags.count;
		g_sound_gestalt.chunks_count = shared_gestalt->chunks.count + custom_gestalt->chunks.count;
		g_sound_gestalt.promotions_count = shared_gestalt->promotions.count + custom_gestalt->promotions.count;
		g_sound_gestalt.extra_infos_count = shared_gestalt->extra_infos.count + custom_gestalt->extra_infos.count;

		long buffer_size = g_sound_gestalt.playback_parameters_count * sizeof(s_sound_definition_playback_parameters)
			+ g_sound_gestalt.scale_parameters_count * sizeof(s_sound_definition_scale_modifiers)
			+ g_sound_gestalt.import_names_count * sizeof(string_id)
			+ g_sound_gestalt.pitch_range_parameters_count * sizeof(s_cache_file_sound_pitch_range_parameters)
			+ g_sound_gestalt.pitch_ranges_count * sizeof(s_cache_file_sound_pitch_range)
			+ g_sound_gestalt.permutations_count * sizeof(s_cache_file_sound_permutation)
			+ g_sound_gestalt.custom_playbacks_count * sizeof(s_platform_sound_playback_definition)
			+ g_sound_gestalt.encoded_pitch_range_permutation_flags_count * sizeof(byte)
			+ g_sound_gestalt.chunks_count * sizeof(s_sound_permutation_chunk)
			+ g_sound_gestalt.promotions_count * sizeof(s_sound_promotion_parameters)
			+ g_sound_gestalt.extra_infos_count * sizeof(s_cache_file_sound_definition_extra_info);

		if (buffer_size > 0)
		{
			byte *buffer = (byte *)_physical_memory_malloc(_memory_stage_level_initialize, "merged sound gestalt", buffer_size, 0, THIS_FILE, 1058);

			if (buffer)
			{
				byte *buffer_position = buffer;
				long next_deterministic_flag_index;
				long sound_definition_index;
				tag_iterator iterator;

				SOUND_GESTALT_MERGE_MAPPED_BLOCK(1109, playback_parameters, s_sound_definition_playback_parameters, playback_map);
				SOUND_GESTALT_MERGE_MAPPED_BLOCK(1110, scale_parameters, s_sound_definition_scale_modifiers, scale_map);
				SOUND_GESTALT_MERGE_MAPPED_BLOCK(1111, import_names, string_id, import_names_map);
				SOUND_GESTALT_MERGE_MAPPED_BLOCK(1112, pitch_range_parameters, s_cache_file_sound_pitch_range_parameters, pitch_range_parameters_map);
				SOUND_GESTALT_MERGE_BLOCK(1113, pitch_ranges, s_cache_file_sound_pitch_range);
				SOUND_GESTALT_MERGE_BLOCK(1114, permutations, s_cache_file_sound_permutation);
				SOUND_GESTALT_MERGE_BLOCK(1115, custom_playbacks, s_platform_sound_playback_definition);
				SOUND_GESTALT_MERGE_BLOCK(1116, encoded_pitch_range_permutation_flags, byte);
				SOUND_GESTALT_MERGE_BLOCK(1117, chunks, s_sound_permutation_chunk);
				SOUND_GESTALT_MERGE_BLOCK(1118, promotions, s_sound_promotion_parameters);
				SOUND_GESTALT_MERGE_BLOCK(1119, extra_infos, s_cache_file_sound_definition_extra_info);

				/* the flags of the deterministic sounds are handed out again, for the sounds of both maps */
				next_deterministic_flag_index = 0;
				tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

				while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
				{
					long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index);
					s_cache_file_sound_definition *sound = (s_cache_file_sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);

					for (long i = 0; i < sound->pitch_range_count; i++)
					{
						long first_pitch_range_index = sound->first_pitch_range_index;

						if (absolute_index < FIRST_SHARED_TAG_INSTANCE_INDEX)
						{
							first_pitch_range_index += shared_gestalt->pitch_ranges.count;
						}

						s_cache_file_sound_pitch_range *pitch_range = &g_sound_gestalt.pitch_ranges[first_pitch_range_index + i];

						if (pitch_range->internal_first_flag_index != (unsigned short)NONE)
						{
							if (sound_class_get(sound->class_index)->is_deterministic())
							{
								long permutation_count_bits = ceiling_log2(pitch_range->permutation_count);
								long flag_count = pitch_range->permutation_count + permutation_count_bits + k_sound_delay_timer_bits;

								if (next_deterministic_flag_index + flag_count <= k_maximum_deterministic_sound_flags)
								{
									pitch_range->internal_first_flag_index = (unsigned short)next_deterministic_flag_index;
									next_deterministic_flag_index += flag_count;
								}
								else
								{
									pitch_range->internal_first_flag_index = (unsigned short)NONE;
								}
							}
							else if (absolute_index < FIRST_SHARED_TAG_INSTANCE_INDEX)
							{
								match_assert(THIS_FILE, 1180, (pitch_range->internal_first_flag_index/CHAR_BITS)<custom_gestalt->encoded_pitch_range_permutation_flags.count);
								pitch_range->internal_first_flag_index += (unsigned short)(shared_gestalt->encoded_pitch_range_permutation_flags.count * CHAR_BITS);
							}
						}
					}
				}

				for (long i = shared_gestalt->pitch_ranges.count; i < g_sound_gestalt.pitch_ranges_count; i++)
				{
					s_cache_file_sound_pitch_range *pitch_range = &g_sound_gestalt.pitch_ranges[i];

					if (pitch_range->import_name_index != NONE)
					{
						match_assert(THIS_FILE, 1197, pitch_range->import_name_index>=0);
						match_assert(THIS_FILE, 1198, pitch_range->import_name_index<custom_gestalt->import_names.count);
						pitch_range->import_name_index = (short)import_names_map[pitch_range->import_name_index];
					}

					if (pitch_range->pitch_range_parameter_index != NONE)
					{
						match_assert(THIS_FILE, 1204, pitch_range->pitch_range_parameter_index>=0);
						match_assert(THIS_FILE, 1205, pitch_range->pitch_range_parameter_index<custom_gestalt->pitch_range_parameters.count);
						pitch_range->pitch_range_parameter_index = (short)pitch_range_parameters_map[pitch_range->pitch_range_parameter_index];
					}

					if (pitch_range->first_permutation_index != NONE)
					{
						match_assert(THIS_FILE, 1211, pitch_range->first_permutation_index>=0);
						match_assert(THIS_FILE, 1212, pitch_range->first_permutation_index<custom_gestalt->permutations.count);
						pitch_range->first_permutation_index += (short)shared_gestalt->permutations.count;
					}
				}

				for (long i = shared_gestalt->permutations.count; i < g_sound_gestalt.permutations_count; i++)
				{
					s_cache_file_sound_permutation *permutation = &g_sound_gestalt.permutations[i];

					if (permutation->import_name_index != NONE)
					{
						match_assert(THIS_FILE, 1224, permutation->import_name_index>=0);
						match_assert(THIS_FILE, 1225, permutation->import_name_index<custom_gestalt->import_names.count);
						permutation->import_name_index = (short)import_names_map[permutation->import_name_index];
					}

					if (permutation->first_chunk_index != NONE)
					{
						match_assert(THIS_FILE, 1231, permutation->first_chunk_index>=0);
						match_assert(THIS_FILE, 1232, permutation->first_chunk_index<custom_gestalt->chunks.count);
						permutation->first_chunk_index += (short)shared_gestalt->chunks.count;
					}
				}

				tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

				while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
				{
					if (DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
					{
						break;
					}

					s_cache_file_sound_definition *sound = (s_cache_file_sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);

					if (sound->playback_index != NONE)
					{
						match_assert(THIS_FILE, 1254, sound->playback_index>=0);
						match_assert(THIS_FILE, 1255, sound->playback_index<custom_gestalt->playback_parameters.count);
						sound->playback_index = (short)playback_map[sound->playback_index];
					}

					if (sound->scale_index != NONE)
					{
						match_assert(THIS_FILE, 1261, sound->scale_index>=0);
						match_assert(THIS_FILE, 1262, sound->scale_index<custom_gestalt->scale_parameters.count);
						sound->scale_index = scale_map[sound->scale_index];
					}

					if (sound->first_pitch_range_index != NONE)
					{
						match_assert(THIS_FILE, 1268, sound->first_pitch_range_index>=0);
						match_assert(THIS_FILE, 1269, sound->first_pitch_range_index<custom_gestalt->pitch_ranges.count);
						sound->first_pitch_range_index += (short)shared_gestalt->pitch_ranges.count;
					}

					if (sound->promotion_index != NONE)
					{
						match_assert(THIS_FILE, 1275, sound->promotion_index>=0);
						match_assert(THIS_FILE, 1276, sound->promotion_index<custom_gestalt->promotions.count);
						sound->promotion_index = sound->promotion_index + shared_gestalt->promotions.count;
					}

					if (sound->custom_playback_index != NONE)
					{
						match_assert(THIS_FILE, 1282, sound->custom_playback_index>=0);
						match_assert(THIS_FILE, 1283, sound->custom_playback_index<custom_gestalt->custom_playbacks.count);
						sound->custom_playback_index = sound->custom_playback_index + shared_gestalt->custom_playbacks.count;
					}

					if (sound->extra_info_index != NONE)
					{
						match_assert(THIS_FILE, 1289, sound->extra_info_index>=0);
						match_assert(THIS_FILE, 1290, sound->extra_info_index<custom_gestalt->extra_infos.count);
						sound->extra_info_index += (short)shared_gestalt->extra_infos.count;
					}
				}

				g_sound_gestalt.buffer = buffer;
				g_sound_gestalt.initialized = true;
				success = true;
			}
		}
	}

done:
	if (playback_map)
	{
		delete[] playback_map;
	}

	if (scale_map)
	{
		delete[] scale_map;
	}

	if (pitch_range_parameters_map)
	{
		delete[] pitch_range_parameters_map;
	}

	if (import_names_map)
	{
		delete[] import_names_map;
	}

	return success;
}

/* ---------- public code */

void cache_file_sound_definitions_dispose(void)
{
	if (g_sound_gestalt.initialized)
	{
		if (g_sound_gestalt.buffer)
		{
			match_physical_memory_free(THIS_FILE, 1343, g_sound_gestalt.buffer);
		}

		csmemset(&g_sound_gestalt, 0, sizeof(g_sound_gestalt));
	}
}

void cache_file_sound_definitions_initialize_for_new_map(void)
{
	cache_file_sound_definitions_dispose();

	s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

	match_assert(THIS_FILE, 1358, sound_globals);
	match_assert(THIS_FILE, 1359, sound_globals->runtime_gestalt_sound_definition_index!=NONE);

	s_sound_cache_file_gestalt_definition *shared_gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, sound_globals->runtime_gestalt_sound_definition_index);

	if (g_cache_file_memory_globals.header.custom_sound_gestalt_index != NONE)
	{
		s_sound_cache_file_gestalt_definition *custom_gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, g_cache_file_memory_globals.header.custom_sound_gestalt_index);

		if (!sound_runtime_gestalt_initialize_merged(shared_gestalt, custom_gestalt))
		{
			tag_iterator iterator;
			long sound_definition_index;

			sound_runtime_gestalt_initialize(shared_gestalt);
			tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

			while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
			{
				/* a mistake of the original: it never gets the sound, so this writes to address 0 */
				s_cache_file_sound_definition *sound = NULL;

				if (DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
				{
					break;
				}

				sound->playback_index = NONE;
				sound->scale_index = NONE;
				sound->promotion_index = NONE;
				sound->first_pitch_range_index = NONE;
				sound->custom_playback_index = NONE;
				sound->extra_info_index = NONE;
			}
		}
	}
	else
	{
		sound_runtime_gestalt_initialize(shared_gestalt);
	}
}

void cache_file_sound_definitions_dispose_from_old_map(void)
{
	cache_file_sound_definitions_dispose();
}

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition)
{
	match_assert(THIS_FILE, 1414, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1415, definition);

	return &g_sound_gestalt.playback_parameters[definition->playback_index];
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition)
{
	match_assert(THIS_FILE, 1422, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1423, definition);

	return sound_class_get(definition->class_index)->allow_cache_file_editing() ? &g_sound_gestalt.playback_parameters[definition->playback_index] : NULL;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition)
{
	match_assert(THIS_FILE, 1432, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1433, definition);

	return &g_sound_gestalt.scale_parameters[definition->scale_index];
}

long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 1440, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1441, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];

	match_assert(THIS_FILE, 1444, pitch_range_parameters);

	return pitch_range_parameters->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 1451, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1452, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 1461, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1462, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->runtime_bend;
}

s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index)
{
	match_assert(THIS_FILE, 1472, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1473, sound);
	match_assert(THIS_FILE, 1474, IN_RANGE(index, 0, sound->pitch_range_count-1));

	return &g_sound_gestalt.pitch_ranges[index + sound->first_pitch_range_index];
}

s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index)
{
	match_assert(THIS_FILE, 1482, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1483, range);
	match_assert(THIS_FILE, 1484, IN_RANGE(index, 0, range->permutation_count-1));

	return &g_sound_gestalt.permutations[index + range->first_permutation_index];
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index)
{
	match_assert(THIS_FILE, 1493, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1494, permutation);
	match_assert(THIS_FILE, 1495, IN_RANGE(index, 0, permutation->chunk_count-1));

	return &g_sound_gestalt.chunks[index + permutation->first_chunk_index];
}

string_id sound_pitch_range_get_name(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 1503, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1504, range);

	return g_sound_gestalt.import_names[range->import_name_index];
}

string_id sound_permutation_get_name(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 1511, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1512, permutation);

	return g_sound_gestalt.import_names[permutation->import_name_index];
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound)
{
	match_assert(THIS_FILE, 1520, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1521, sound);

	return (long)sound->promotion_index == NONE ? NULL : &g_sound_gestalt.promotions[sound->promotion_index];
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound)
{
	match_assert(THIS_FILE, 1530, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1531, sound);

	return (long)sound->custom_playback_index == NONE ? NULL : &g_sound_gestalt.custom_playbacks[sound->custom_playback_index];
}

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 1540, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1541, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 1548, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1549, range);

	return range->permutation_count;
}

long sound_permutation_get_chunk_count(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 1556, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1557, permutation);

	return permutation->chunk_count;
}

real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 1564, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1565, permutation);

	return convert_real_to_decibels_direct((real)permutation->encoded_gain_db);
}

real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 1572, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1573, permutation);

	return (real)permutation->encoded_skip_fraction / UNSIGNED_SHORT_MAX;
}

s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 1580, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1581, sound);

	return sound->extra_info_index == NONE ? NULL : &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

/* nobody calls it: the name is a guess */
s_sound_definition_extra_info *sound_cache_file_try_and_get_extra_info(long extra_info_index)
{
	match_assert(THIS_FILE, 1590, g_sound_gestalt.initialized);

	return extra_info_index >= g_sound_gestalt.extra_infos_count ? NULL : &g_sound_gestalt.extra_infos[extra_info_index];
}

s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 1599, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1600, sound);

	return &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range)
{
	unsigned long runtime_permutation_flags = 0;
	match_assert(THIS_FILE, 1610, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1611, definition);
	match_assert(THIS_FILE, 1612, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 1617, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte const *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(&runtime_permutation_flags, internal_runtime_flags, flag_byte_count);
	}
	return runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 1631, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1632, definition);
	match_assert(THIS_FILE, 1633, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 1638, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(internal_runtime_flags, &permutation_flags, flag_byte_count);
	}
}

#endif // !TAG_BUILD
