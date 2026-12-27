#pragma once

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "tag_files/string_ids.h"

struct real_decibel
{
	real value;

	real_decibel operator+(real_decibel const &other) const
	{
		return real_decibel(*this) += other;
	}

	real_decibel &operator+=(real_decibel const &other)
	{
		value += other.value;

		return *this;
	}

	bool operator>(real_decibel const &other) const
	{
		return value > other.value;
	}

	bool operator<(real_decibel const &other) const
	{
		return value < other.value;
	}

	real to_real() const
	{
		return value;
	}
};

struct s_cache_file_sound_definition
{
	word flags;
	char class_index;
	char codec_index;
	short remastered_sound_reference_index;
	short playback_index;
	short first_pitch_range_index;
	char pitch_range_count;
	char scale_index;
	char promotion_index;
	char custom_playback_index;
	short extra_info_index;
	long maximum_play_milliseconds;
	real minimum_audible_distance;
	short first_reflection_parameters_index;
	char reflection_parameters_count;
	char low_pass_cut_off_parameters_index;
};

typedef s_cache_file_sound_definition sound_definition;

enum
{
	_sound_class_multilingual_bit = 7,
	_sound_class_deterministic_bit = 5,
	_sound_class_allow_cache_file_editing_bit = 12
};

struct s_sound_low_pass_cut_off_parameters
{
	real minimum;
	real maximum;
	c_function_definition function;

	__declspec(noinline) bool is_default() const;
};

/* Partial layout shared by the map and sound accessors. */
struct sound_class_definition
{
	short maximum_number_per_definition;
	short maximum_number_per_object;
	long preemption_time;
	word internal_flags;
	word external_flags;
	byte unknown0C[0xC];
	real minimum_distance;
	real maximum_distance;
	real_decibel gain_lower_bound_db;
	real_decibel gain_upper_bound_db;
	byte unknown28[0x34];
	real minimum_audible_distance;
	s_sound_low_pass_cut_off_parameters low_pass_cut_off_parameters;
	tag_block duckers;

	bool is_multilingual() const
	{
		return (internal_flags & FLAG(_sound_class_multilingual_bit)) != 0;
	}

	bool is_deterministic() const
	{
		return (external_flags & FLAG(_sound_class_deterministic_bit)) != 0;
	}

	bool allow_cache_file_editing() const
	{
		return (external_flags & FLAG(_sound_class_allow_cache_file_editing_bit)) != 0;
	}
};

sound_class_definition const *sound_class_get(sound_definition const *sound);

struct s_sound_globals_definition
{
	tag_reference original_sound_classes_reference;
	tag_reference sound_classes_reference;
	byte unknown10[0x18];
	long runtime_gestalt_sound_definition_index;
};

struct s_game_globals
{
	byte unknown00[0xC0];
	tag_block sound_globals;
};

s_game_globals *scenario_get_game_globals(void);
void *tag_get(unsigned long group_tag, long index);
void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);

inline s_sound_globals_definition *game_globals_get_sound_globals(void)
{
	s_game_globals *gg = scenario_get_game_globals();
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_globals.h", 676, gg);
	return gg->sound_globals.count ? (s_sound_globals_definition *)tag_block_get_element_with_size(&gg->sound_globals, 0, sizeof(s_sound_globals_definition)) : NULL;
}

struct s_sound_parameter_range_shorts
{
	short lower_bound;
	short upper_bound;
};

struct s_sound_codec
{
	char sample_rate;
	char encoding;
	char compression;
};

struct s_cache_file_sound_pitch_range_parameters
{
	short natural_pitch;
	s_sound_parameter_range_shorts bend;
	s_sound_parameter_range_shorts runtime_bend;
};

struct s_cache_file_sound_pitch_range
{
	void set_last_permutation_index(sound_definition *owning_sound, short new_last_permutation_index);
	void set_discarded_permutation_index(sound_definition *owning_sound, short new_discarded_permutation_index);
	short get_last_permutation_index(sound_definition *owning_sound) const;
	short get_discarded_permutation_index(sound_definition *owning_sound) const;
	long get_first_deterministic_flag_index(sound_definition *owning_sound) const;

	short import_name_index;
	short pitch_range_parameter_index;
	char internal_runtime_last_permutation_index;
	char internal_runtime_discarded_permutation_index;
	unsigned short internal_first_flag_index;
	short first_permutation_index;
	short permutation_count;
};

struct s_localized_sound_permutation
{
	unsigned long uncompressed_sample_size;
	short first_chunk_index;
	short chunk_count;
};

struct s_cache_file_sound_permutation
{
	short import_name_index;
	unsigned short encoded_skip_fraction;
	char encoded_gain_db;
	char permutation_info_index;
	unsigned short language_neutral_milliseconds;
	tag_block language_specific_chunks;
};

typedef s_cache_file_sound_permutation s_sound_permutation;
typedef s_cache_file_sound_pitch_range s_sound_pitch_range;

struct s_sound_override_flags
{
	unsigned long bits;

	bool valid() const
	{
		return (bits & ~MASK(3)) == 0;
	}

	__declspec(noinline) void set_unsafe(unsigned long value);
};

struct s_sound_override_playback_location
{
	s_sound_override_flags override_flags;
	real azimuth;
	real_decibel positional_gain_db;
	real_decibel first_person_gain_db;
};

struct s_sound_definition_playback_parameters
{
	real minimum_distance;
	real maximum_distance;
	real skip_fraction;
	real maximum_bend;
	real_decibel gain_base_db;
	real_decibel gain_attenuation_range_db;
	s_sound_parameter_range_shorts pitch_bounds;
	real inner_cone_angle;
	real outer_cone_angle;
	real_decibel outer_cone_gain_db;
	s_sound_override_playback_location override_location;
};
struct s_sound_definition_scale_modifiers
{
	struct
	{
		real_decibel lower_bound_db;
		real_decibel upper_bound_db;
	} gain_bounds;
	s_sound_parameter_range_shorts pitch_bounds;
	real skip_fraction_bounds[2];
};

struct s_platform_sound_playback_definition { byte data[0x34]; };
struct s_sound_reflection_parameters { byte data[16]; };
struct s_remastered_sound_reference { byte data[8]; };
struct s_sound_permutation_chunk
{
	long file_offset;
	long chunk_size_and_flags;
	long uncompressed_sample_size;
	long cache_block_index;

	long get_sample_size() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_definitions.h", 334, uncompressed_sample_size > 0);
		return uncompressed_sample_size;
	}
};

struct s_sound_promotion_rule
{
	short pitch_range_index;
	short maximum_playing_count;
	real playback_suppression_time;
	long promotion_rollover_time;
	long impulse_promotion_time;
};

struct s_sound_promotion_parameters
{
	tag_block rules;
	tag_block runtime_timers;
	long runtime_active_promotion_index;
	long runtime_last_promotion_time;
	long runtime_suppression_timeout;
};
struct s_cache_file_sound_definition_extra_info
{
	tag_block encoded_dialogue_section;
	byte unknown08[0x144];
};
typedef s_cache_file_sound_definition_extra_info s_sound_definition_extra_info;

struct s_sound_permutation_raw_info
{
	string_id skip_fraction_name;
	tag_data samples;
	tag_data mouth_data;
	tag_data lipsync_data;
};

struct s_sound_permutation_dialogue_info
{
	long mouth_data_offset;
	long mouth_data_size;
	long lipsync_data_offset;
	long lipsync_data_size;
};

struct s_sound_encoded_dialogue_section
{
	tag_data encoded_data;
	tag_block permutation_dialogue_info;
};

s_localized_sound_permutation const *sound_permutation_get_localized(s_sound_permutation const *permutation);
long sound_definition_get_encoding(sound_definition const *sound);
long sound_definition_get_compression(sound_definition const *sound);
long sound_definition_get_sample_rate(sound_definition const *sound);
s_remastered_sound_reference *sound_definition_try_and_get_remastered_sound_reference(sound_definition const *sound);
bool sound_definition_has_reflection_parameters(sound_definition const *sound);
s_sound_reflection_parameters *sound_definition_get_reflection_parameters(sound_definition const *sound, long *count);
s_sound_low_pass_cut_off_parameters *sound_definition_try_and_get_low_pass_cut_off_parameters(sound_definition const *sound);
s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition);
s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition);
s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition);
long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range);
s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range);
s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range);
s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index);
s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index);
s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index);
string_id sound_pitch_range_get_name(s_sound_pitch_range const *range);
string_id sound_permutation_get_name(s_sound_permutation const *permutation);
s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound);
s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound);
long sound_definition_get_pitch_range_count(sound_definition const *sound);
long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range);
long sound_permutation_get_chunk_count(s_sound_permutation const *permutation);
real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation);
real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation);
s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound);
s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound);
unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range);
void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags);
