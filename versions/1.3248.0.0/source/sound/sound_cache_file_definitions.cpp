#define CSERIES_ASSERT_ACTION_LOOP
#include "cache/cache_file_memory_globals.h"
#include "sound/sound_cache_file_definitions.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_cache_file_definitions.cpp"
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define UNSIGNED_SHORT_MAX 65535
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)tag_block_get_element_with_size(block, index, sizeof(type)))

enum e_language
{
	k_language_count = 9
};

e_language get_active_language(void);
void debug_free(void *pointer, char const *file, long line);
real_decibel convert_real_to_decibels_direct(real gain_in_decibels);

struct s_sound_cache_file_gestalt_definition
{
	tag_block codecs;
	tag_block playback_parameters;
	tag_block scale_parameters;
	tag_block import_names;
	tag_block pitch_range_parameters;
	tag_block pitch_ranges;
	tag_block permutations;
	tag_block custom_playbacks;
	tag_block reflection_parameters;
	tag_block low_pass_cut_off_parameters;
	tag_block remastered_sound_references;
	tag_block encoded_pitch_range_permutation_flags;
	tag_block languages;
	tag_block promotions;
	tag_block extra_infos;
};

struct s_sound_language
{
	tag_block chunks;
};

bool sound_runtime_gestalt_initialize_merged(s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt);

struct s_sound_runtime_gestalt
{
	bool initialized;
	byte *buffer;
	s_sound_codec *codecs;
	long codecs_count;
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
	s_sound_reflection_parameters *reflection_parameters;
	long reflection_parameters_count;
	s_sound_low_pass_cut_off_parameters *low_pass_cut_off_parameters;
	long low_pass_cut_off_parameters_count;
	byte *encoded_pitch_range_permutation_flags;
	long encoded_pitch_range_permutation_flags_count;
	s_sound_permutation_chunk *chunks;
	long chunks_count;
	s_sound_promotion_parameters *promotions;
	long promotions_count;
	s_cache_file_sound_definition_extra_info *extra_infos;
	long extra_infos_count;
	s_remastered_sound_reference *remastered_sound_references;
	long remastered_sound_references_count;

	template<typename t_type,
		t_type *s_sound_runtime_gestalt::*TField,
		long s_sound_runtime_gestalt::*TFieldCount,
		tag_block s_sound_cache_file_gestalt_definition::*TBlock>
	void merge_block(byte *&buffer_position, s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
	{
		tag_block &shared_gestalt_block = shared_gestalt->*TBlock;
		tag_block &custom_gestalt_block = custom_gestalt->*TBlock;

		this->*TField = (t_type *)buffer_position;
		for (long i = 0; i < shared_gestalt_block.count; i++)
		{
			match_assert(THIS_FILE, 1387, i<this->*TFieldCount);
			t_type element = *TAG_BLOCK_GET_ELEMENT(&shared_gestalt_block, i, t_type);
			(this->*TField)[i] = element;
		}
		for (long i = 0; i < custom_gestalt_block.count; i++)
		{
			match_assert(THIS_FILE, 1392, i+shared_gestalt_block.count<this->*TFieldCount);
			t_type element = *TAG_BLOCK_GET_ELEMENT(&custom_gestalt_block, i, t_type);
			(this->*TField)[i + shared_gestalt_block.count] = element;
		}
		buffer_position += (this->*TFieldCount) * sizeof(t_type);
	}
};

template void s_sound_runtime_gestalt::merge_block<
	s_cache_file_sound_definition_extra_info,
	&s_sound_runtime_gestalt::extra_infos,
	&s_sound_runtime_gestalt::extra_infos_count,
	&s_sound_cache_file_gestalt_definition::extra_infos>(byte *&, s_sound_cache_file_gestalt_definition *, s_sound_cache_file_gestalt_definition *);

static_assert(sizeof(s_sound_runtime_gestalt) == 0x100);

static s_sound_runtime_gestalt g_sound_gestalt;

#define SOUND_GESTALT_REFERENCE_BLOCK(gestalt, block, type) \
	g_sound_gestalt.block##_count = (gestalt)->block.count; \
	g_sound_gestalt.block = g_sound_gestalt.block##_count > 0 ? TAG_BLOCK_GET_ELEMENT(&(gestalt)->block, 0, type) : NULL

void sound_runtime_gestalt_initialize(s_sound_cache_file_gestalt_definition *gestalt)
{
	match_assert(THIS_FILE, 1426, gestalt!=NULL);
	match_assert(THIS_FILE, 1427, !g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1428, g_sound_gestalt.buffer==NULL);

	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, codecs, s_sound_codec);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, playback_parameters, s_sound_definition_playback_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, scale_parameters, s_sound_definition_scale_modifiers);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, import_names, string_id);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_range_parameters, s_cache_file_sound_pitch_range_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_ranges, s_cache_file_sound_pitch_range);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, permutations, s_cache_file_sound_permutation);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, custom_playbacks, s_platform_sound_playback_definition);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, reflection_parameters, s_sound_reflection_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, low_pass_cut_off_parameters, s_sound_low_pass_cut_off_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, encoded_pitch_range_permutation_flags, byte);
	e_language active_language = get_active_language();
	s_sound_language *language = TAG_BLOCK_GET_ELEMENT(&gestalt->languages, active_language, s_sound_language);
	SOUND_GESTALT_REFERENCE_BLOCK(language, chunks, s_sound_permutation_chunk);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, promotions, s_sound_promotion_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, extra_infos, s_cache_file_sound_definition_extra_info);

	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, remastered_sound_references, s_remastered_sound_reference);

	g_sound_gestalt.buffer = NULL;
	g_sound_gestalt.initialized = true;
}


void cache_file_sound_definitions_dispose_from_old_map(void)
{
	if (g_sound_gestalt.initialized)
	{
		if (g_sound_gestalt.buffer)
		{
			debug_free(g_sound_gestalt.buffer, THIS_FILE, 2007);
		}
		csmemset(&g_sound_gestalt, 0, sizeof(g_sound_gestalt));
	}
}

static long align_up(long value, long bits)
{
	long mask = (1 << bits) - 1;
	return (value + mask) & ~mask;
}

s_localized_sound_permutation const *sound_permutation_get_localized(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2408, permutation);
	match_assert(THIS_FILE, 2409, permutation->language_specific_chunks.count==k_language_count);

	e_language active_language = get_active_language();
	return TAG_BLOCK_GET_ELEMENT(&permutation->language_specific_chunks, active_language, s_localized_sound_permutation);
}

long sound_definition_get_encoding(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2080, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].encoding;
}

long sound_definition_get_compression(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2089, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].compression;
}

long sound_definition_get_sample_rate(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2098, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].sample_rate;
}

s_remastered_sound_reference *sound_definition_try_and_get_remastered_sound_reference(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2107, g_sound_gestalt.initialized);

	short index = sound->remastered_sound_reference_index;
	return index >= 0 && index < g_sound_gestalt.remastered_sound_references_count ? &g_sound_gestalt.remastered_sound_references[index] : NULL;
}

bool sound_definition_has_reflection_parameters(sound_definition const *sound)
{
	return sound->reflection_parameters_count > 0;
}

s_sound_reflection_parameters *sound_definition_get_reflection_parameters(sound_definition const *sound, long *count)
{
	if (count)
	{
		*count = 0;
	}
	if (sound_definition_has_reflection_parameters(sound))
	{
		match_assert(THIS_FILE, 2132, g_sound_gestalt.initialized);
		if (count)
		{
			*count = sound->reflection_parameters_count;
		}
		return &g_sound_gestalt.reflection_parameters[sound->first_reflection_parameters_index];
	}

	return NULL;
}

s_sound_low_pass_cut_off_parameters *sound_definition_try_and_get_low_pass_cut_off_parameters(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2143, g_sound_gestalt.initialized);
	char index = sound->low_pass_cut_off_parameters_index;
	return index >= 0 && index < g_sound_gestalt.low_pass_cut_off_parameters_count ? &g_sound_gestalt.low_pass_cut_off_parameters[index] : NULL;
}

long sound_cache_file_get_extra_info_count(void)
{
	match_assert(THIS_FILE, 2341, g_sound_gestalt.initialized);
	return g_sound_gestalt.extra_infos_count;
}

void cache_file_sound_definitions_initialize_for_new_map(void)
{
	cache_file_sound_definitions_dispose_from_old_map();

	s_sound_globals_definition *sound_globals = game_globals_get_sound_globals();

	match_assert(THIS_FILE, 2022, sound_globals);
	match_assert(THIS_FILE, 2023, sound_globals->runtime_gestalt_sound_definition_index!=NONE);

	s_sound_cache_file_gestalt_definition *shared_gestalt = (s_sound_cache_file_gestalt_definition *)tag_get('ugh!', sound_globals->runtime_gestalt_sound_definition_index);
	long custom_index = g_cache_file_memory_globals.header->custom_sound_gestalt_index;
	if (custom_index == NONE || !sound_runtime_gestalt_initialize_merged(shared_gestalt, (s_sound_cache_file_gestalt_definition *)tag_get('ugh!', custom_index)))
	{
		sound_runtime_gestalt_initialize(shared_gestalt);
	}
}

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition)
{
	match_assert(THIS_FILE, 2156, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2157, definition);

	return &g_sound_gestalt.playback_parameters[definition->playback_index];
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition)
{
	match_assert(THIS_FILE, 2164, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2165, definition);

	return sound_class_get(definition)->allow_cache_file_editing() ? &g_sound_gestalt.playback_parameters[definition->playback_index] : NULL;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition)
{
	match_assert(THIS_FILE, 2174, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2175, definition);

	return &g_sound_gestalt.scale_parameters[definition->scale_index];
}

long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2182, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2183, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];

	match_assert(THIS_FILE, 2186, pitch_range_parameters);

	return pitch_range_parameters->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2193, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2194, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2203, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2204, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->runtime_bend;
}

s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index)
{
	match_assert(THIS_FILE, 2214, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2215, sound);
	match_assert(THIS_FILE, 2216, IN_RANGE(index, 0, sound->pitch_range_count-1));

	return &g_sound_gestalt.pitch_ranges[index + sound->first_pitch_range_index];
}

s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index)
{
	match_assert(THIS_FILE, 2224, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2225, range);
	match_assert(THIS_FILE, 2226, IN_RANGE(index, 0, range->permutation_count-1));

	return &g_sound_gestalt.permutations[index + range->first_permutation_index];
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index)
{
	match_assert(THIS_FILE, 2235, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2236, permutation);
	s_localized_sound_permutation const *localized_permutation = sound_permutation_get_localized(permutation);
	match_assert(THIS_FILE, 2240, IN_RANGE(index, 0, localized_permutation->chunk_count-1));

	return &g_sound_gestalt.chunks[index + localized_permutation->first_chunk_index];
}

string_id sound_pitch_range_get_name(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 2248, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2249, range);

	return g_sound_gestalt.import_names[range->import_name_index];
}

string_id sound_permutation_get_name(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2256, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2257, permutation);

	return g_sound_gestalt.import_names[permutation->import_name_index];
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound)
{
	match_assert(THIS_FILE, 2265, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2266, sound);

	return (long)sound->promotion_index == NONE ? NULL : &g_sound_gestalt.promotions[sound->promotion_index];
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound)
{
	match_assert(THIS_FILE, 2275, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2276, sound);

	return (long)sound->custom_playback_index == NONE ? NULL : &g_sound_gestalt.custom_playbacks[sound->custom_playback_index];
}

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2285, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2286, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 2293, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2294, range);

	return range->permutation_count;
}

long sound_permutation_get_chunk_count(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2301, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2302, permutation);

	return sound_permutation_get_localized(permutation)->chunk_count;
}

real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2316, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2317, permutation);

	return convert_real_to_decibels_direct((real)permutation->encoded_gain_db);
}

real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2324, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2325, permutation);

	return (real)permutation->encoded_skip_fraction / UNSIGNED_SHORT_MAX;
}

s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 2332, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2333, sound);

	return sound->extra_info_index == NONE ? NULL : &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

/* nobody calls it: the name is a guess */
s_sound_definition_extra_info *sound_cache_file_try_and_get_extra_info(long extra_info_index)
{
	match_assert(THIS_FILE, 2349, g_sound_gestalt.initialized);

	return extra_info_index >= g_sound_gestalt.extra_infos_count ? NULL : &g_sound_gestalt.extra_infos[extra_info_index];
}

s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 2358, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2359, sound);

	return &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range)
{
	unsigned long runtime_permutation_flags = 0;
	match_assert(THIS_FILE, 2369, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2370, definition);
	match_assert(THIS_FILE, 2371, range);

	if (!sound_class_get(definition)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 2376, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte const *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(&runtime_permutation_flags, internal_runtime_flags, flag_byte_count);
	}
	return runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 2390, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2391, definition);
	match_assert(THIS_FILE, 2392, range);

	if (!sound_class_get(definition)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 2397, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(internal_runtime_flags, &permutation_flags, flag_byte_count);
	}
}
