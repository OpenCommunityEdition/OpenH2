/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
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
#ifdef TAG_BUILD
#include "geometry/geometry_block.h"
#include "math/integer_math.h"
#include <algorithm>
#include <iterator>
#include <set>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_cache_file_definitions.cpp"

#ifdef TAG_BUILD
/* what a sound is in a cache file */
#define CACHE_FILE_SOUND_TAG '$#!+'
#endif

#ifdef TAG_BUILD

/* ---------- types */

/* An order for things that only have to be told apart. */
template<typename t_type>
struct s_memory_less
{
	bool operator()(t_type const &a, t_type const &b) const
	{
		return csmemcmp(&a, &b, sizeof(t_type)) < 0;
	}
};

typedef std::set<s_sound_definition_playback_parameters, s_memory_less<s_sound_definition_playback_parameters> > t_playback_parameters_set;
typedef std::set<s_sound_definition_scale_modifiers, s_memory_less<s_sound_definition_scale_modifiers> > t_scale_modifiers_set;
typedef std::set<s_cache_file_sound_pitch_range_parameters, s_memory_less<s_cache_file_sound_pitch_range_parameters> > t_pitch_range_parameters_set;
typedef std::set<string_id> t_string_id_set;
typedef std::set<s_sound_permutation_chunk, s_memory_less<s_sound_permutation_chunk> > t_chunk_set;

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

bool cache_file_sound_definitions_create_gestalt(void)
{
	bool success = false;
	s_sound_globals_definition *sound_globals = scenario_get_game_globals()->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition) : NULL;

	match_assert(THIS_FILE, 219, sound_globals);

	if (sound_globals)
	{
		sound_globals->runtime_gestalt_sound_definition_index = tag_new(SOUND_CACHE_FILE_GESTALT_TAG, "I've got a lovely bunch of coconuts");

		if (sound_globals->runtime_gestalt_sound_definition_index != NONE)
		{
			success = true;
		}
	}

	return success;
}

/* Collects the parts of all sounds in the gestalt, equal ones only once, and puts the packed definitions into the tags of the sounds. */
bool cache_file_sound_definitions_build_gestalt(void)
{
	bool success = false;
	s_sound_globals_definition *sound_globals = scenario_get_game_globals()->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition) : NULL;

	match_assert(THIS_FILE, 238, sound_globals);

	if (sound_globals && sound_globals->runtime_gestalt_sound_definition_index != NONE)
	{
		s_sound_cache_file_gestalt_definition *gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, sound_globals->runtime_gestalt_sound_definition_index);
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

			for (long sound_definition_index = tag_iterator_next(&iterator); sound_definition_index != NONE; sound_definition_index = tag_iterator_next(&iterator))
			{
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
					short natural_pitch = range->natural_pitch;
					s_sound_parameter_range_shorts bend = range->bend;
					s_sound_parameter_range_shorts runtime_bend = range->runtime_bend;
					s_cache_file_sound_pitch_range_parameters parameters;

					parameters.natural_pitch = natural_pitch;
					parameters.bend = bend;
					parameters.runtime_bend = runtime_bend;
					pitch_range_gestalt_set.insert(parameters);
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

		bool unique_blocks_resized = tag_block_resize(&gestalt->playback_parameters, playback_set.size() + editable_playback_count)
			&& tag_block_resize(&gestalt->scale_parameters, scale_set.size() + editable_scale_count)
			&& tag_block_resize(&gestalt->import_names, import_names_set.size())
			&& tag_block_resize(&gestalt->pitch_range_parameters, pitch_range_gestalt_set.size());

		if (unique_blocks_resized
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

			long next_playback_index = playback_set.size();
			long next_scale_index = scale_set.size();
			long next_pitch_range_index = 0;
			long next_permutation_index = 0;
			long next_chunk_index = 0;
			long next_custom_playback_index = 0;
			long next_promotion_index = 0;
			long next_extra_info_index = 0;
			long next_permutation_flag_index = 0;

			for (long sound_definition_index = tag_iterator_next(&iterator); sound_definition_index != NONE; sound_definition_index = tag_iterator_next(&iterator))
			{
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
						match_vassert(THIS_FILE, 428, false, "unaccounted playback parameter");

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
						match_vassert(THIS_FILE, 447, false, "unaccounted scale parameter");

						goto done;
					}

					cached_sound.scale_index = scale_index;
				}
				else
				{
					*TAG_BLOCK_GET_ELEMENT(&gestalt->scale_parameters, next_scale_index, s_sound_definition_scale_modifiers) = sound->scale;
					cached_sound.scale_index = next_scale_index++;
				}

				cached_sound.first_pitch_range_index = (short)next_pitch_range_index;
				cached_sound.pitch_range_count = (char)sound->pitch_ranges.count;

				for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++, next_pitch_range_index++)
				{
					s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);
					s_cache_file_sound_pitch_range *packed_range = TAG_BLOCK_GET_ELEMENT(&gestalt->pitch_ranges, next_pitch_range_index, s_cache_file_sound_pitch_range);
					s_sound_parameter_range_shorts runtime_bend = range->runtime_bend;
					short natural_pitch = range->natural_pitch;
					s_sound_parameter_range_shorts bend = range->bend;
					s_cache_file_sound_pitch_range_parameters parameters;

					parameters.natural_pitch = natural_pitch;
					parameters.bend = bend;
					parameters.runtime_bend = runtime_bend;

					unsigned long parameter_index = std::distance(pitch_range_gestalt_set.begin(), pitch_range_gestalt_set.find(parameters));

					if (parameter_index>=pitch_range_gestalt_set.size())
					{
						match_vassert(THIS_FILE, 477, false, "unaccounted pitch range parameter");

						goto done;
					}

					packed_range->pitch_range_parameter_index = (short)parameter_index;

					unsigned long range_name_index = std::distance(import_names_set.begin(), import_names_set.find(range->name));

					if (range_name_index>=import_names_set.size())
					{
						match_vassert(THIS_FILE, 489, false, "unaccounted pitch range name");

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
							match_vassert(THIS_FILE, 522, false, "unaccounted permutation name");

							goto done;
						}

						packed_permutation->import_name_index = (short)permutation_name_index;

						long encoded_skip_fraction = (long)(permutation->skip_fraction * UNSIGNED_SHORT_MAX);

						packed_permutation->encoded_skip_fraction = (unsigned short)PIN(encoded_skip_fraction, 0, UNSIGNED_SHORT_MAX);
						packed_permutation->encoded_gain_db = (char)permutation->gain_db.to_real();
						packed_permutation->permutation_info_index = permutation->permutation_info_index;
						packed_permutation->language_neutral_milliseconds = permutation->language_neutral_milliseconds;
						packed_permutation->sample_size = permutation->sample_size;
						packed_permutation->first_chunk_index = (short)next_chunk_index;
						packed_permutation->chunk_count = (short)permutation->chunks.count;

						for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++, next_chunk_index++)
						{
							s_sound_permutation_chunk const *chunk = sound_permutation_get_chunk(permutation, chunk_index);

							*TAG_BLOCK_GET_ELEMENT(&gestalt->chunks, next_chunk_index, s_sound_permutation_chunk) = *chunk;
						}

						if (next_chunk_index!=packed_permutation->first_chunk_index+packed_permutation->chunk_count)
						{
							match_vassert(THIS_FILE, 546, false, "mismatch in chunks");

							goto done;
						}
					}

					if (next_permutation_index!=packed_range->first_permutation_index+packed_range->permutation_count)
					{
						match_vassert(THIS_FILE, 553, false, "mismatch in permutations");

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
					fake_promotion_block.address = sound_definition_try_and_get_promotion_parameters(sound);
					fake_promotion_block.count = 1;
					duplicate_recursive_tag_block(&fake_promotion_block, 0, &gestalt->promotions, next_promotion_index);
					cached_sound.promotion_index = next_promotion_index++;
				}
				else
				{
					cached_sound.promotion_index = NONE;
				}

				if (sound_definition_try_and_get_platform_playback(sound))
				{
					tag_block fake_playback_block;

					tag_block_initialize(&fake_playback_block, gestalt->custom_playbacks.definition);
					fake_playback_block.address = (void *)sound_definition_try_and_get_platform_playback(sound);
					fake_playback_block.count = 1;
					duplicate_recursive_tag_block(&fake_playback_block, 0, &gestalt->custom_playbacks, next_custom_playback_index);
					cached_sound.custom_playback_index = next_custom_playback_index++;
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

/* ---------- globals */

s_sound_cache_file_gestalt_definition *g_sound_gestalt = NULL;

/* ---------- public code */

void cache_file_sound_definitions_initialize_for_new_map(void)
{
	s_sound_globals_definition *sound_globals = scenario_get_game_globals()->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition) : NULL;

	match_assert(THIS_FILE, 648, sound_globals);
	match_assert(THIS_FILE, 649, sound_globals->runtime_gestalt_sound_definition_index!=NONE);

	g_sound_gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, sound_globals->runtime_gestalt_sound_definition_index);
}

void cache_file_sound_definitions_dispose_from_old_map(void)
{
	g_sound_gestalt = NULL;
}

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition)
{
	match_assert(THIS_FILE, 665, g_sound_gestalt);
	match_assert(THIS_FILE, 666, definition);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->playback_parameters, definition->playback_index, s_sound_definition_playback_parameters);
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition)
{
	match_assert(THIS_FILE, 673, g_sound_gestalt);
	match_assert(THIS_FILE, 674, definition);

	return sound_class_get(definition->class_index)->allow_cache_file_editing() ? TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->playback_parameters, definition->playback_index, s_sound_definition_playback_parameters) : NULL;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition)
{
	match_assert(THIS_FILE, 683, g_sound_gestalt);
	match_assert(THIS_FILE, 684, definition);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->scale_parameters, definition->scale_index, s_sound_definition_scale_modifiers);
}

long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 691, g_sound_gestalt);
	match_assert(THIS_FILE, 692, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return pitch_range_parameters->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 701, g_sound_gestalt);
	match_assert(THIS_FILE, 702, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return &pitch_range_parameters->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 711, g_sound_gestalt);
	match_assert(THIS_FILE, 712, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return &pitch_range_parameters->runtime_bend;
}

s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index)
{
	match_assert(THIS_FILE, 722, g_sound_gestalt);
	match_assert(THIS_FILE, 723, sound);
	match_assert(THIS_FILE, 724, IN_RANGE(index, 0, sound->pitch_range_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_ranges, index + sound->first_pitch_range_index, s_sound_pitch_range);
}

s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index)
{
	match_assert(THIS_FILE, 732, g_sound_gestalt);
	match_assert(THIS_FILE, 733, range);
	match_assert(THIS_FILE, 734, IN_RANGE(index, 0, range->permutation_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->permutations, index + range->first_permutation_index, s_sound_permutation);
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index)
{
	match_assert(THIS_FILE, 743, g_sound_gestalt);
	match_assert(THIS_FILE, 744, permutation);
	match_assert(THIS_FILE, 745, IN_RANGE(index, 0, permutation->chunk_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->chunks, index + permutation->first_chunk_index, s_sound_permutation_chunk);
}

string_id sound_pitch_range_get_name(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 753, g_sound_gestalt);
	match_assert(THIS_FILE, 754, range);

	return *TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->import_names, range->import_name_index, string_id);
}

string_id sound_permutation_get_name(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 761, g_sound_gestalt);
	match_assert(THIS_FILE, 762, permutation);

	return *TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->import_names, permutation->import_name_index, string_id);
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound)
{
	match_assert(THIS_FILE, 770, g_sound_gestalt);
	match_assert(THIS_FILE, 771, sound);

	return (long)sound->promotion_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->promotions, sound->promotion_index, s_sound_promotion_parameters);
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound)
{
	match_assert(THIS_FILE, 780, g_sound_gestalt);
	match_assert(THIS_FILE, 781, sound);

	return (long)sound->custom_playback_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->custom_playbacks, sound->custom_playback_index, s_platform_sound_playback_definition);
}

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 790, g_sound_gestalt);
	match_assert(THIS_FILE, 791, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 798, g_sound_gestalt);
	match_assert(THIS_FILE, 799, range);

	return range->permutation_count;
}

long sound_permutation_get_chunk_count(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 806, g_sound_gestalt);
	match_assert(THIS_FILE, 807, permutation);

	return permutation->chunk_count;
}

real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 814, g_sound_gestalt);
	match_assert(THIS_FILE, 815, permutation);

	return convert_real_to_decibels_direct((real)permutation->encoded_gain_db);
}

real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 822, g_sound_gestalt);
	match_assert(THIS_FILE, 823, permutation);

	return (real)permutation->encoded_skip_fraction / UNSIGNED_SHORT_MAX;
}

s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 830, g_sound_gestalt);
	match_assert(THIS_FILE, 831, sound);

	return sound->extra_info_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->extra_infos, sound->extra_info_index, s_sound_definition_extra_info);
}

s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 840, g_sound_gestalt);
	match_assert(THIS_FILE, 841, sound);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->extra_infos, sound->extra_info_index, s_sound_definition_extra_info);
}

unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range)
{
	unsigned long runtime_permutation_flags = 0;
	match_assert(THIS_FILE, 851, g_sound_gestalt);
	match_assert(THIS_FILE, 852, definition);
	match_assert(THIS_FILE, 853, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 858, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte const *internal_runtime_flags = TAG_BLOCK_GET_RANGE(&g_sound_gestalt->encoded_pitch_range_permutation_flags, range->internal_first_flag_index / CHAR_BITS, flag_byte_count, byte);
		csmemcpy(&runtime_permutation_flags, internal_runtime_flags, flag_byte_count);
	}
	return runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 872, g_sound_gestalt);
	match_assert(THIS_FILE, 873, definition);
	match_assert(THIS_FILE, 874, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 879, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte *internal_runtime_flags = TAG_BLOCK_GET_RANGE(&g_sound_gestalt->encoded_pitch_range_permutation_flags, range->internal_first_flag_index / CHAR_BITS, flag_byte_count, byte);
		csmemcpy(internal_runtime_flags, &permutation_flags, flag_byte_count);
	}
}

#endif // !TAG_BUILD
