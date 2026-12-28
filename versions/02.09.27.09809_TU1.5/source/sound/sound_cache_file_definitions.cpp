/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: runtime sound state can share tag storage. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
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

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_cache_file_definitions.cpp"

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

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(s_cache_file_sound_definition const *definition)
{
	match_assert(THIS_FILE, 665, g_sound_gestalt);
	match_assert(THIS_FILE, 666, definition);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->playback_parameters, definition->playback_index, s_sound_definition_playback_parameters);
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(s_cache_file_sound_definition *definition)
{
	match_assert(THIS_FILE, 673, g_sound_gestalt);
	match_assert(THIS_FILE, 674, definition);

	return sound_class_get(definition->class_index)->allow_cache_file_editing() ? TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->playback_parameters, definition->playback_index, s_sound_definition_playback_parameters) : NULL;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(s_cache_file_sound_definition const *definition)
{
	match_assert(THIS_FILE, 683, g_sound_gestalt);
	match_assert(THIS_FILE, 684, definition);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->scale_parameters, definition->scale_index, s_sound_definition_scale_modifiers);
}

long sound_pitch_range_get_natural_pitch(s_cache_file_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 691, g_sound_gestalt);
	match_assert(THIS_FILE, 692, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return pitch_range_parameters->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_cache_file_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 701, g_sound_gestalt);
	match_assert(THIS_FILE, 702, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return &pitch_range_parameters->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_cache_file_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 711, g_sound_gestalt);
	match_assert(THIS_FILE, 712, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_range_parameters, pitch_range->pitch_range_parameter_index, s_cache_file_sound_pitch_range_parameters);
	return &pitch_range_parameters->runtime_bend;
}

s_cache_file_sound_pitch_range *sound_definition_get_pitch_range(s_cache_file_sound_definition *sound, long index)
{
	match_assert(THIS_FILE, 722, g_sound_gestalt);
	match_assert(THIS_FILE, 723, sound);
	match_assert(THIS_FILE, 724, IN_RANGE(index, 0, sound->pitch_range_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->pitch_ranges, index + sound->first_pitch_range_index, s_cache_file_sound_pitch_range);
}

s_cache_file_sound_permutation *sound_pitch_range_get_permutation(s_cache_file_sound_pitch_range *range, long index)
{
	match_assert(THIS_FILE, 732, g_sound_gestalt);
	match_assert(THIS_FILE, 733, range);
	match_assert(THIS_FILE, 734, IN_RANGE(index, 0, range->permutation_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->permutations, index + range->first_permutation_index, s_cache_file_sound_permutation);
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_cache_file_sound_permutation *permutation, long index)
{
	match_assert(THIS_FILE, 743, g_sound_gestalt);
	match_assert(THIS_FILE, 744, permutation);
	match_assert(THIS_FILE, 745, IN_RANGE(index, 0, permutation->chunk_count-1));

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->chunks, index + permutation->first_chunk_index, s_sound_permutation_chunk);
}

string_id sound_pitch_range_get_name(s_cache_file_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 753, g_sound_gestalt);
	match_assert(THIS_FILE, 754, range);

	return *TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->import_names, range->import_name_index, string_id);
}

string_id sound_permutation_get_name(s_cache_file_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 761, g_sound_gestalt);
	match_assert(THIS_FILE, 762, permutation);

	return *TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->import_names, permutation->import_name_index, string_id);
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(s_cache_file_sound_definition *sound)
{
	match_assert(THIS_FILE, 770, g_sound_gestalt);
	match_assert(THIS_FILE, 771, sound);

#ifdef OPENH2_NATIVE
	/* port: the promotion caller updates one runtime timer for every rule. */
	long index = sound->promotion_index;
	if (index == NONE)
		return NULL;
	if (index < 0 || index >= g_sound_gestalt->promotions.count ||
		!cache_file_tag_block_valid<s_sound_promotion_parameters>(g_sound_gestalt->promotions))
		throw std::runtime_error("Invalid sound promotion");

	s_sound_promotion_parameters *promotion = TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->promotions, index, s_sound_promotion_parameters);
	if (!promotion->rules.count || promotion->rules.count != promotion->runtime_timers.count ||
		!cache_file_tag_block_valid<s_sound_promotion_rule>(promotion->rules) ||
		!cache_file_tag_block_valid<long>(promotion->runtime_timers))
		throw std::runtime_error("Invalid sound promotion timers");
	return promotion;
#else
	return (long)sound->promotion_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->promotions, sound->promotion_index, s_sound_promotion_parameters);
#endif
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(s_cache_file_sound_definition *sound)
{
	match_assert(THIS_FILE, 780, g_sound_gestalt);
	match_assert(THIS_FILE, 781, sound);

	return (long)sound->custom_playback_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->custom_playbacks, sound->custom_playback_index, s_platform_sound_playback_definition);
}

long sound_definition_get_pitch_range_count(s_cache_file_sound_definition const *sound)
{
	match_assert(THIS_FILE, 790, g_sound_gestalt);
	match_assert(THIS_FILE, 791, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_cache_file_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 798, g_sound_gestalt);
	match_assert(THIS_FILE, 799, range);

	return range->permutation_count;
}

long sound_permutation_get_chunk_count(s_cache_file_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 806, g_sound_gestalt);
	match_assert(THIS_FILE, 807, permutation);

	return permutation->chunk_count;
}

real_decibel sound_permutation_get_gain_db(s_cache_file_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 814, g_sound_gestalt);
	match_assert(THIS_FILE, 815, permutation);

	return convert_real_to_decibels_direct((real)permutation->encoded_gain_db);
}

real sound_permutation_get_skip_fraction(s_cache_file_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 822, g_sound_gestalt);
	match_assert(THIS_FILE, 823, permutation);

	return (real)permutation->encoded_skip_fraction / UNSIGNED_SHORT_MAX;
}

s_cache_file_sound_definition_extra_info *sound_definition_try_and_get_extra_info(s_cache_file_sound_definition *sound)
{
	match_assert(THIS_FILE, 830, g_sound_gestalt);
	match_assert(THIS_FILE, 831, sound);

	return sound->extra_info_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->extra_infos, sound->extra_info_index, s_cache_file_sound_definition_extra_info);
}

s_cache_file_sound_definition_extra_info *sound_definition_get_extra_info(s_cache_file_sound_definition *sound)
{
	match_assert(THIS_FILE, 840, g_sound_gestalt);
	match_assert(THIS_FILE, 841, sound);

	return TAG_BLOCK_GET_ELEMENT(&g_sound_gestalt->extra_infos, sound->extra_info_index, s_cache_file_sound_definition_extra_info);
}

#ifdef OPENH2_NATIVE
/* port: only non-deterministic sounds use the byte-aligned flag table. */
static void sound_pitch_range_check_runtime_flags(s_cache_file_sound_pitch_range const *range)
{
	tag_block const &flags = g_sound_gestalt->encoded_pitch_range_permutation_flags;
	long first = range->internal_first_flag_index / CHAR_BITS;
	long count = sound_pitch_range_get_permutation_count(range);
	if (count > LONG_BITS || range->internal_first_flag_index % CHAR_BITS ||
		!cache_file_tag_block_valid<byte>(flags) || first >= flags.count ||
		(count + CHAR_BITS - 1) / CHAR_BITS > flags.count - first)
		throw std::runtime_error("Invalid sound permutation flags");
}
#endif

unsigned long sound_pitch_range_get_runtime_permutation_flags(s_cache_file_sound_definition const *definition, s_cache_file_sound_pitch_range const *range)
{
	unsigned long runtime_permutation_flags = 0;
	match_assert(THIS_FILE, 851, g_sound_gestalt);
	match_assert(THIS_FILE, 852, definition);
	match_assert(THIS_FILE, 853, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
#ifdef OPENH2_NATIVE
		/* port: validate the complete transfer before touching the flags. */
		sound_pitch_range_check_runtime_flags(range);
#endif
		match_assert(THIS_FILE, 858, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte const *internal_runtime_flags = TAG_BLOCK_GET_RANGE(&g_sound_gestalt->encoded_pitch_range_permutation_flags, range->internal_first_flag_index / CHAR_BITS, flag_byte_count, byte);
		csmemcpy(&runtime_permutation_flags, internal_runtime_flags, flag_byte_count);
	}
	return runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(s_cache_file_sound_definition const *definition, s_cache_file_sound_pitch_range const *range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 872, g_sound_gestalt);
	match_assert(THIS_FILE, 873, definition);
	match_assert(THIS_FILE, 874, range);

	if (!sound_class_get(definition->class_index)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
#ifdef OPENH2_NATIVE
		/* port: validate the complete transfer before touching the flags. */
		sound_pitch_range_check_runtime_flags(range);
#endif
		match_assert(THIS_FILE, 879, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte *internal_runtime_flags = TAG_BLOCK_GET_RANGE(&g_sound_gestalt->encoded_pitch_range_permutation_flags, range->internal_first_flag_index / CHAR_BITS, flag_byte_count, byte);
		csmemcpy(internal_runtime_flags, &permutation_flags, flag_byte_count);
	}
}
