#define CSERIES_ASSERT_ACTION_LOOP
#include "sound/sound_cache_file_definitions.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "tag_files/tag_groups.h"

#define SOUND_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_definitions.h"
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_BIT(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define FLAG_RANGE(first_bit, last_bit) ((((FLAG((last_bit) - (first_bit)) - 1) * 2) | 1) << (first_bit))
#define TEST_MASK(flags, mask) (((flags) & (mask)) != 0)
#define sound_definition_get(index) ((sound_definition *)tag_get('snd!', index))
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)tag_block_get_element_with_size(block, index, sizeof(type)))
#define TAG_DATA_GET_POINTER(data, offset, size, type) ((type *)tag_data_get_pointer(data, offset, size))

template<typename t_type>
inline bool _tmpl_IN_RANGE(t_type value, t_type begin, t_type end)
{
	return IN_RANGE(value, begin, end);
}

enum e_sound_encoding
{
	NUMBER_OF_SOUND_ENCODINGS = 4
};

enum e_sound_compression
{
	NUMBER_OF_SOUND_COMPRESSION_TYPES = 6
};

enum e_sound_sample_rate
{
	NUMBER_OF_SOUND_SAMPLE_RATES = 4
};

enum
{
	k_sound_permutation_first_chunk_index = 0,
	k_number_of_sound_override_location_bits = 3,
	_sound_definition_use_class_minimum_distance_bit = 12,
	_sound_definition_use_class_maximum_distance_bit = 13
};

extern "C" real expf(real);
long sound_cache_sound_get_owner_tag_index(s_sound_permutation_chunk *chunk);
short sound_definition_next_permutation_deterministic(sound_definition *sound, short pitch_range_index, short looping_last_permutation_index, unsigned long *range_permutation_flags, unsigned long *in_out_random_seed, bool *exhausted_permutations, bool invert_skip_fractions);
byte const *sound_permutation_dialogue_info_get_mouth_aperture(long sound_definition_index, s_sound_permutation_dialogue_info const *dialogue_info, short tick_index);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_definitions.cpp"

enum
{
	_sound_definition_update_gain = 0,
	_sound_definition_update_override_location,
	_sound_definition_update_permutation_skip_fraction,
	_sound_definition_update_permutation_gain
};

/* ---------- globals */

long const sound_sample_rate_samples_per_second[NUMBER_OF_SOUND_SAMPLE_RATES] =
{
	22050, 44100, 32000, 48000
};

static real const sound_encoding_oo_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1.0f, 1.0f / 2, 1.0f, 1.0f / 4
};

static real const sound_compression_samples_per_byte[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	0.5f, 0.5f, 0.5f, 0.5f, 1.0f, 0.5f
};

static long const sound_compression_block_sizes[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	2, 2, 2, 2, 2, 2
};

static long const sound_encoding_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1, 2, 1, 4
};

static long const k_sound_encoding_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1, 2, 2, 4
};

static real const oo_unsigned_char_max = 1.0f / UNSIGNED_CHAR_MAX;

long sound_samples_per_second(short sample_rate)
{
	match_assert(SOUND_DEFINITIONS_H, 961, IN_RANGE(sample_rate, 0, NUMBER_OF_SOUND_SAMPLE_RATES-1));

	return sound_sample_rate_samples_per_second[sample_rate];
}

long sound_encoding_get_channel_count(e_sound_encoding encoding)
{
	match_assert(THIS_FILE, 4974, VALID_INDEX(encoding, NUMBEROF(k_sound_encoding_channel_counts)));
	return k_sound_encoding_channel_counts[encoding];
}

static long real_to_long_chop(real x)
{
	long shift = 23 - (((*(long *)&x & 0x7FFFFFFF) >> 23) - 127);
	long result;

	result = ((*(long *)&x & 0x7FFFFF) | 0x800000) >> shift;
	result = (result ^ (*(long *)&x >> 31)) - (*(long *)&x >> 31);
	result &= ~((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31);

	return result;
}

static real power_2(real x)
{
	return expf(x * 0.69314718f);
}

s_sound_encoded_dialogue_section *sound_definition_get_encoded_dialogue_section(long sound_definition_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);

	return TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);
}

s_sound_permutation_dialogue_info const *sound_definition_get_permutation_dialogue_info(long sound_definition_index, long permutation_info_index)
{
	s_sound_encoded_dialogue_section const *dialogue_section = sound_definition_get_encoded_dialogue_section(sound_definition_index);

	return TAG_BLOCK_GET_ELEMENT(&dialogue_section->permutation_dialogue_info, permutation_info_index, s_sound_permutation_dialogue_info);
}

real tag_convert_to_pitch_from_cents(real cents)
{
	real pitch = power_2(cents / 1200.0f);

	return pitch;
}

long sound_get_byte_offset_from_chunk_index(s_sound_permutation *permutation, long current_chunk_index)
{
	long byte_offset = 0;

	for (long chunk_index = 0; chunk_index < current_chunk_index; chunk_index++)
	{
		s_sound_permutation_chunk const *chunk = sound_permutation_get_chunk(permutation, chunk_index);

		byte_offset += chunk->get_sample_size();
	}

	return byte_offset;
}

long sound_get_byte_offset_from_time_offset(e_sound_compression compression, e_sound_encoding encoding, e_sound_sample_rate sample_rate, real time_offset)
{
	match_assert(THIS_FILE, 3974, IN_RANGE(compression, 0, NUMBER_OF_SOUND_COMPRESSION_TYPES-1));
	match_assert(THIS_FILE, 3975, IN_RANGE(encoding, 0, NUMBER_OF_SOUND_ENCODINGS));

	return real_to_long_chop((real)sound_samples_per_second(sample_rate) * time_offset / sound_compression_samples_per_byte[compression] / sound_encoding_oo_channel_counts[encoding] / sound_compression_block_sizes[compression] / sound_encoding_channel_counts[encoding]) * sound_compression_block_sizes[compression] * sound_encoding_channel_counts[encoding];
}

real sound_pitch_range_get_default_sample_time(sound_definition *sound, s_sound_pitch_range *range, long uncompressed_sample_count)
{
	long sound_encoding = sound_definition_get_encoding(sound);
	long sound_compression = sound_definition_get_compression(sound);

	match_assert(THIS_FILE, 3994, sound_encoding>=0 && sound_encoding<NUMBER_OF_SOUND_ENCODINGS);
	match_assert(THIS_FILE, 3995, sound_compression>=0 && sound_compression<NUMBER_OF_SOUND_COMPRESSION_TYPES);

	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);
	s_sound_definition_scale_modifiers const *scale_modifiers = sound_definition_get_scale_modifiers(sound);
	long natural_pitch = sound_pitch_range_get_natural_pitch(range);
	real minimum_playback_rate = tag_convert_to_pitch_from_cents((real)(MIN(playback->pitch_bounds.lower_bound, playback->pitch_bounds.upper_bound) + MIN(scale_modifiers->pitch_bounds.lower_bound, scale_modifiers->pitch_bounds.upper_bound)));
	real natural_playback_rate = tag_convert_to_pitch_from_cents((real)natural_pitch);

	return uncompressed_sample_count * 1000.0f * sound_encoding_oo_channel_counts[sound_encoding] * sound_compression_samples_per_byte[sound_compression] * natural_playback_rate / (sound_samples_per_second(sound_definition_get_sample_rate(sound)) * minimum_playback_rate);
}

real sound_permutation_get_play_time(sound_definition *sound, s_sound_pitch_range *range, s_sound_permutation *permutation)
{
	match_assert(THIS_FILE, 83, permutation);
	s_localized_sound_permutation const *localized_permutation = sound_permutation_get_localized(permutation);
	match_assert(THIS_FILE, 87, localized_permutation->uncompressed_sample_size > 0);

	return sound_pitch_range_get_default_sample_time(sound, range, localized_permutation->uncompressed_sample_size);
}

real sound_definition_get_permutation_language_neutral_play_time(long sound_definition_index, long pitch_range_index, long permutation_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4042, sound);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return permutation->language_neutral_milliseconds;
}

real sound_definition_get_permutation_play_time(long sound_definition_index, long pitch_range_index, long permutation_index, real playback_pitch)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4057, sound);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return sound_permutation_get_play_time(sound, range, permutation) * tag_convert_to_pitch_from_cents(playback_pitch - sound_pitch_range_get_natural_pitch(range));
}

real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short range_index, short permutation_index, short estimated_tick_index)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4407, definition);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

	if (_tmpl_IN_RANGE<int>(permutation_index, 0, sound_pitch_range_get_permutation_count(range) - 1))
	{
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
		s_sound_permutation_dialogue_info const *dialogue_info = sound_definition_get_permutation_dialogue_info(sound_definition_index, permutation->permutation_info_index);
		match_assert(THIS_FILE, 4415, dialogue_info);

		if (dialogue_info->mouth_data_size > 0)
		{
			estimated_tick_index = (short)PIN(estimated_tick_index, 0, dialogue_info->mouth_data_size - 1);

			return *sound_permutation_dialogue_info_get_mouth_aperture(sound_definition_index, dialogue_info, estimated_tick_index) * oo_unsigned_char_max;
		}
	}

	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	error(_error_silent, "but how can you speak if you have no mouth data? (permutation %s)", string_id_get_string_const(sound_permutation_get_name(permutation)));

	return 0.0f;
}

byte const *sound_permutation_dialogue_info_get_mouth_aperture(long sound_definition_index, s_sound_permutation_dialogue_info const *dialogue_info, short tick_index)
{
	match_assert(THIS_FILE, 4436, dialogue_info);
	match_assert(THIS_FILE, 4437, IN_RANGE(tick_index, 0, dialogue_info->mouth_data_size-1));

	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);
	s_sound_encoded_dialogue_section const *dialogue_section = TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);

	return TAG_DATA_GET_POINTER(&dialogue_section->encoded_data, tick_index + dialogue_info->mouth_data_offset, sizeof(byte), byte const);
}

byte *sound_permutation_get_mouth_aperture(s_sound_permutation_raw_info const *permutation_info, short tick_index)
{
	match_assert(THIS_FILE, 4450, tick_index>=0 && tick_index<permutation_info->mouth_data.size);

	return (byte *)tag_data_get_pointer(&permutation_info->mouth_data, tick_index, sizeof(byte));
}

short sound_definition_get_pitch_range_from_promotion_index(sound_definition *sound, long promotion_rule_index)
{
	short pitch_range_index = 0;

	match_assert(THIS_FILE, 4462, sound);

	s_sound_promotion_parameters const *promotion = sound_definition_try_and_get_promotion_parameters(sound);

	match_assert(THIS_FILE, 4465, promotion);

	if (promotion != NULL)
	{
		s_sound_promotion_rule const *rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, promotion_rule_index, s_sound_promotion_rule);
		match_assert(THIS_FILE, 4471, rule);

		if (rule->pitch_range_index != NONE)
		{
			pitch_range_index = rule->pitch_range_index;
		}
	}

	return pitch_range_index;
}

short sound_definition_find_pitch_range_by_pitch(sound_definition *sound, real pitch, short old_range_index)
{
	short best_range_index = NONE;
	long pitch_range_count = sound_definition_get_pitch_range_count(sound);

	if (old_range_index != NONE && old_range_index < pitch_range_count)
	{
		s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, old_range_index);
		s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

		if (IN_RANGE(pitch, runtime_bend->lower_bound, runtime_bend->upper_bound) && sound_pitch_range_get_permutation_count(range) > 0)
		{
			best_range_index = old_range_index;
		}
	}

	if (best_range_index == NONE)
	{
		real best_range_error = k_real_max;
		short range_index;

		for (range_index = 0; range_index < pitch_range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);

			if (sound_pitch_range_get_permutation_count(range) > 0)
			{
				s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

				if (IN_RANGE(pitch, runtime_bend->lower_bound, runtime_bend->upper_bound))
				{
					best_range_index = range_index;
					break;
				}
				else
				{
					s_sound_parameter_range_shorts const *bend = sound_pitch_range_get_bend_bounds(range);
					real pitch_error;

					if (bend->upper_bound < pitch)
					{
						pitch_error = pitch - bend->upper_bound;
					}
					else
					{
						pitch_error = bend->lower_bound - pitch;
					}

					if (pitch_error < best_range_error)
					{
						best_range_index = range_index;
						best_range_error = pitch_error;
					}
				}
			}
		}
	}

	return best_range_index;
}

s_sound_override_playback_location const *sound_definition_try_and_get_override_location(sound_definition *sound)
{
	match_assert(THIS_FILE, 4578, sound);

	s_sound_override_playback_location const *override_location = NULL;
	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);
	match_assert(THIS_FILE, 4582, playback);

	if (playback->override_location.override_flags.bits & MASK(k_number_of_sound_override_location_bits))
	{
		override_location = &playback->override_location;
	}

	return override_location;
}

short sound_permutation_get_next_chunk_index(s_sound_permutation const *permutation, short current_chunk_index)
{
	return permutation != NULL && current_chunk_index < sound_permutation_get_chunk_count(permutation) - 1 ? current_chunk_index + 1 : NONE;
}

char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *chunk)
{
	string_id name = _string_id_empty_string;
	long owner_tag_index = sound_cache_sound_get_owner_tag_index(chunk);

	if (owner_tag_index != NONE)
	{
		sound_definition *definition = sound_definition_get(owner_tag_index);

		for (long range_index = 0, range_count = sound_definition_get_pitch_range_count(definition); range_index < range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

			for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(range); permutation_index < permutation_count; permutation_index++)
			{
				s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
				long chunk_count = sound_permutation_get_chunk_count(permutation);

				if (_tmpl_IN_RANGE<s_sound_permutation_chunk *>(chunk, sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index), sound_permutation_get_chunk(permutation, chunk_count - 1)))
				{
					name = sound_permutation_get_name(permutation);
					goto found_permutation;
				}
			}
		}
	}

found_permutation:
	return string_id_get_string_const(name);
}

real sound_definition_get_maximum_distance(long sound_definition_index)
{
	sound_definition const *definition = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4335, definition);

	return TEST_BIT(definition->flags, _sound_definition_use_class_maximum_distance_bit) ?
		sound_class_get(definition)->maximum_distance :
		sound_definition_get_playback_parameters(definition)->maximum_distance;
}

real sound_definition_get_minimum_distance(long sound_definition_index)
{
	sound_definition const *definition = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4346, definition);

	return TEST_BIT(definition->flags, _sound_definition_use_class_minimum_distance_bit) ?
		sound_class_get(definition)->minimum_distance :
		sound_definition_get_playback_parameters(definition)->minimum_distance;
}

real_decibel sound_definition_get_scale_gain_lower_bound(sound_definition const *definition)
{
	real_decibel sound_class_gain_lower_bound_db = sound_class_get(definition)->gain_lower_bound_db;
	real_decibel sound_definition_gain_lower_bound_db = sound_definition_get_scale_modifiers(definition)->gain_bounds.lower_bound_db;

	return sound_class_gain_lower_bound_db + sound_definition_gain_lower_bound_db;
}

real_decibel sound_definition_get_scale_gain_upper_bound(sound_definition const *definition)
{
	real_decibel sound_class_gain_upper_bound_db = sound_class_get(definition)->gain_upper_bound_db;
	real_decibel sound_definition_gain_upper_bound_db = sound_definition_get_scale_modifiers(definition)->gain_bounds.upper_bound_db;

	return sound_class_gain_upper_bound_db + sound_definition_gain_upper_bound_db;
}

static bool try_to_reset_permutations(s_sound_pitch_range *range, unsigned long *played_permutation_flags, short *last_played_permutation_index)
{
	bool reset = false;

	if (!TEST_MASK(~*played_permutation_flags, FLAG_RANGE(0, sound_pitch_range_get_permutation_count(range) - 1)))
	{
		*played_permutation_flags = 0;

		bool multiple_permutations = sound_pitch_range_get_permutation_count(range) > 1;

		if (multiple_permutations && *last_played_permutation_index != NONE)
		{
			SET_BIT(*played_permutation_flags, *last_played_permutation_index, true);
		}

		*last_played_permutation_index = NONE;
		reset = true;
	}

	return reset;
}

short sound_definition_next_permutation(sound_definition *sound, short pitch_range_index)
{
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	short next_permutation_index = NONE;

	if (range->get_discarded_permutation_index(sound) != NONE)
	{
		next_permutation_index = range->get_discarded_permutation_index(sound);
		range->set_discarded_permutation_index(sound, NONE);
		range->set_last_permutation_index(sound, next_permutation_index);
	}
	else
	{
		unsigned long runtime_permutation_flags = sound_pitch_range_get_runtime_permutation_flags(sound, range);

		next_permutation_index = sound_definition_next_permutation_deterministic(sound, pitch_range_index, range->get_last_permutation_index(sound), &runtime_permutation_flags, get_local_random_seed_address(), NULL, false);
		sound_pitch_range_set_runtime_permutation_flags(sound, range, runtime_permutation_flags);
		range->set_last_permutation_index(sound, next_permutation_index);
	}

	return next_permutation_index;
}

short sound_definition_next_permutation_deterministic(sound_definition *sound, short pitch_range_index, short looping_last_permutation_index, unsigned long *range_permutation_flags, unsigned long *in_out_random_seed, bool *exhausted_permutations, bool invert_skip_fractions)
{
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	short permutation_index;
	long permutation_count = sound_pitch_range_get_permutation_count(range);

	if (exhausted_permutations != NULL)
	{
		*exhausted_permutations = false;
	}

	match_assert(THIS_FILE, 4638, permutation_count);

	{
		long maximum_failure_count = permutation_count * 2;
		long failure_count = 0;

		while (true)
		{
			permutation_index = _random_range(in_out_random_seed, NULL, THIS_FILE, 4653, 0, (short)permutation_count);
			try_to_reset_permutations(range, range_permutation_flags, &looping_last_permutation_index);

			if (!TEST_BIT(*range_permutation_flags, permutation_index))
			{
				SET_BIT(*range_permutation_flags, permutation_index, true);

				if (exhausted_permutations != NULL && !TEST_MASK(~*range_permutation_flags, FLAG_RANGE(0, permutation_count - 1)))
				{
					*exhausted_permutations = true;
				}

				real skip_fraction = sound_permutation_get_skip_fraction(sound_pitch_range_get_permutation(range, permutation_index));

				if (invert_skip_fractions && skip_fraction >= 0.5f)
				{
					skip_fraction = 1.0f - skip_fraction;
				}

				if (skip_fraction <= _real_random(in_out_random_seed, NULL, THIS_FILE, 4673))
				{
					break;
				}
				else
				{
					failure_count++;

					if (failure_count == maximum_failure_count)
					{
						break;
					}
				}
			}
		}
	}

	return permutation_index;
}

void s_sound_pitch_range::set_last_permutation_index(sound_definition *owning_sound, short new_last_permutation_index)
{
	match_assert(THIS_FILE, 4721, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound)->is_deterministic();

	if (!sound_is_deterministic)
	{
		internal_runtime_last_permutation_index = (char)new_last_permutation_index;
	}
}

void s_sound_pitch_range::set_discarded_permutation_index(sound_definition *owning_sound, short new_discarded_permutation_index)
{
	match_assert(THIS_FILE, 4736, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound)->is_deterministic();

	if (!sound_is_deterministic)
	{
		internal_runtime_discarded_permutation_index = (char)new_discarded_permutation_index;
	}
}

short s_sound_pitch_range::get_last_permutation_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 4750, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound)->is_deterministic();

	return !sound_is_deterministic ? internal_runtime_last_permutation_index : NONE;
}

short s_sound_pitch_range::get_discarded_permutation_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 4761, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound)->is_deterministic();

	return !sound_is_deterministic ? internal_runtime_discarded_permutation_index : NONE;
}

long s_sound_pitch_range::get_first_deterministic_flag_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 4772, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound)->is_deterministic();

	return sound_is_deterministic ? (internal_first_flag_index == (unsigned short)NONE ? NONE : internal_first_flag_index) : NONE;
}

long sound_permutation_chunk_get_debug_index(s_sound_permutation_chunk *chunk)
{
	long chunk_index = NONE;
	long owner_tag_index = sound_cache_sound_get_owner_tag_index(chunk);

	if (owner_tag_index != NONE)
	{
		sound_definition *definition = sound_definition_get(owner_tag_index);

		for (long range_index = 0, range_count = sound_definition_get_pitch_range_count(definition); range_index < range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

			for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(range); permutation_index < permutation_count; permutation_index++)
			{
				s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
				long chunk_count = sound_permutation_get_chunk_count(permutation);

				if (_tmpl_IN_RANGE<s_sound_permutation_chunk *>(chunk, sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index), sound_permutation_get_chunk(permutation, chunk_count - 1)))
				{
					chunk_index = chunk - sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index);
					goto found_permutation;
				}
			}
		}
	}

found_permutation:
	return chunk_index;
}


s_sound_low_pass_cut_off_parameters const *sound_definition_get_low_pass_cut_off_parameters(sound_definition const *definition)
{
	s_sound_low_pass_cut_off_parameters const *parameters = sound_definition_try_and_get_low_pass_cut_off_parameters(definition);
	if (parameters && !parameters->is_default())
	{
		return parameters;
	}

	return &sound_class_get(definition)->low_pass_cut_off_parameters;
}

void s_sound_override_flags::set_unsafe(unsigned long value)
{
	bits = value;
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h", 1588, valid());
}

real_decibel real_decibel_difference(real_decibel gain1, real_decibel gain2);
real_decibel pin_gain_db(real_decibel gain_db);
real_decibel convert_real_to_decibels_direct(real gain_in_decibels);
static real_decibel const k_maximum_sound_gain_db = { 0.0f };
static real_decibel const k_minimum_sound_gain_db = { -64.0f };

static void sound_validate_gain_bounds(long tag_index, s_sound_definition_playback_parameters *playback)
{
	bool adjusted_gain_bounds = false;
	real_decibel gain_lower_bound = real_decibel_difference(playback->gain_attenuation_range_db, playback->gain_base_db);
	real_decibel gain_upper_bound = playback->gain_base_db + playback->gain_attenuation_range_db;
	real_decibel max_gain = MAX(gain_lower_bound, gain_upper_bound);
	real_decibel min_gain = MIN(gain_lower_bound, gain_upper_bound);
	real_decibel clamped_max_gain = pin_gain_db(max_gain);
	real_decibel clamped_min_gain = pin_gain_db(min_gain);

	playback->gain_base_db = clamped_max_gain;
	playback->gain_attenuation_range_db = real_decibel_difference(clamped_max_gain, clamped_min_gain);

	if (max_gain > k_maximum_sound_gain_db)
	{
		adjusted_gain_bounds = true;
		error(_error_category_sound, _error_delayed, "sound '%s' maximum gain is too large: %.2fdB, should be <= 0.0dB", tag_get_name(tag_index), max_gain.to_real());
	}

	if (min_gain < k_minimum_sound_gain_db)
	{
		adjusted_gain_bounds = true;
		error(_error_category_sound, _error_delayed, "sound '%s' minimum gain is too small: %.2fdB, should be >= -64.0dB", tag_get_name(tag_index), min_gain.to_real());
	}

	if (adjusted_gain_bounds)
	{
		error(_error_category_sound, _error_delayed, "sound '%s' gain bounds clamped to: [%.2fdB, %.2fdB]", tag_get_name(tag_index), clamped_min_gain.to_real(), clamped_max_gain.to_real());
	}
}

void sound_definition_handle_parameter_update(long tag_index, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3)
{
	if (tag_index != NONE)
	{
		sound_definition *definition = sound_definition_get(tag_index);
		s_sound_definition_playback_parameters *playback = sound_definition_try_and_get_mutable_playback_parameters(definition);

		if (playback != NULL)
		{
			switch (parameter_type)
			{
				case _sound_definition_update_gain:
				{
					playback->gain_base_db = pin_gain_db(convert_real_to_decibels_direct(value1));
					playback->gain_attenuation_range_db = pin_gain_db(convert_real_to_decibels_direct(-(real)fabs(value2)));
					sound_validate_gain_bounds(tag_index, playback);
					break;
				}
				case _sound_definition_update_override_location:
				{
					unsigned long override_flags = parameter_index & MASK(k_number_of_sound_override_location_bits);

					playback->override_location.override_flags.set_unsafe(override_flags);
					playback->override_location.azimuth = value1;
					playback->override_location.positional_gain_db = pin_gain_db(convert_real_to_decibels_direct(value2));
					playback->override_location.first_person_gain_db = pin_gain_db(convert_real_to_decibels_direct(value3));
					break;
				}
			}
		}
		else
		{
			error(_error_category_sound, _error_silent, "sound: '%s' cannot be updated", tag_get_name(tag_index));
		}
	}
}


real sound_definition_get_minimum_audible_distance(long sound_definition_index)
{
	sound_definition const *definition = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4357, definition);

	return definition->minimum_audible_distance > 0.0f ? definition->minimum_audible_distance : sound_class_get(definition)->minimum_audible_distance;
}

bool s_sound_low_pass_cut_off_parameters::is_default() const
{
	return minimum == 0.0f && maximum == 1.0f &&
		function.get_function_type() == c_function_definition::_function_type_constant &&
		function.evaluate_and_map_to_output_range(minimum, 0.0f) == 0.0f;
}
