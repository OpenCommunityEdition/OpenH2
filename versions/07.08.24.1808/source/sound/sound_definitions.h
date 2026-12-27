#ifndef __SOUND_DEFINITIONS_H__
#define __SOUND_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "sound/game_sound_definitions.h"
#include "sound/sound_cache_file_definitions.h"

/* ---------- constants */

#define SOUND_DEFINITIONS_H "e:\\h2v\\main\\source\\sound\\sound_definitions.h"

enum e_sound_definition_flags
{
	_sound_definition_fit_to_compression_block_size_bit = 0,
	_sound_definition_linked_permutations_bit,
	_sound_definition_always_spatialized_bit,
	_sound_definition_never_obstruct_bit,
	_sound_definition_cache_data_stripped_bit,
	_sound_definition_use_huge_sound_transmission_bit,
	_sound_definition_link_count_to_controlling_unit_bit,
	_sound_definition_pitch_range_is_language_bit,
	_sound_definition_disrespect_sound_class_speaker_bit,
	_sound_definition_dont_bother_with_lipsync_bit,

	/* Set for the definitions of a cache file. */
	_sound_definition_use_class_minimum_distance_bit,
	_sound_definition_use_class_maximum_distance_bit,
	_sound_definition_no_directional_attenuation_bit,
	_sound_definition_overlapping_pitch_ranges_bit,
	k_number_of_sound_definition_flags
};

enum e_sound_encoding
{
	_sound_encoding_mono = 0,
	_sound_encoding_stereo,
	_sound_encoding_codec,
	NUMBER_OF_SOUND_ENCODINGS
};

enum e_sound_compression
{
	_sound_compression_none_be = 0,
	_sound_compression_xbox_adpcm,
	_sound_compression_ima_adpcm,
	_sound_compression_none_le,
	_sound_compression_wma,
	NUMBER_OF_SOUND_COMPRESSION_TYPES
};

enum
{
	k_sound_permutation_first_chunk_index = 0
};

enum e_sound_override_location_bit
{
	_sound_override_location_azimuth_bit = 0,
	_sound_override_location_positional_gain_bit,
	_sound_override_location_first_person_gain_bit,
	k_number_of_sound_override_location_bits,

	_sound_override_location_first_bit = _sound_override_location_azimuth_bit,
	_sound_override_location_last_bit = _sound_override_location_first_person_gain_bit
};

enum e_looping_sound_track_flags
{
	_fade_in_at_start_bit = 0,
	_fade_out_at_stop_bit,
	_fade_in_alternate_bit,
	_track_use_as_surround_master_control_bit,
	_fade_out_at_alt_stop_bit,
	NUMBER_OF_LOOPING_SOUND_TRACK_FLAGS
};

enum e_looping_sound_detail_flags
{
	_detail_dont_play_with_alternate_bit = 0,
	_detail_dont_play_without_alternate_bit,
	_detail_start_immediately_bit,
	NUMBER_OF_LOOPING_SOUND_DETAIL_FLAGS
};

enum e_looping_sound_flags
{
	_looping_sound_deafening_bit = 0,
	_looping_sound_fake_impulse_sound_bit = 1,
	_looping_sound_stops_music_bit,
	_looping_sound_always_spatialized_bit,
	_looping_sound_synchronize_bit,
	_looping_sound_synchronize_tracks_bit,
	_looping_sound_fake_spatialized_bit,
	_looping_sound_combine_all_3d_instances_bit,
	NUMBER_OF_LOOPING_SOUND_FLAGS
};

enum
{
	MAXIMUM_PITCH_RANGES_PER_SOUND = 9,
#ifdef TAG_BUILD
	MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE = 32,
	MAXIMUM_CHUNKS_PER_PERMUTATION = SHORT_MAX,
	MAXIMUM_MARKERS_PER_PERMUTATION = UNSIGNED_SHORT_MAX,
	MAXIMUM_SOUND_DATA_SIZE = 16 * MEG,
	MAXIMUM_SOUND_MOUTH_DATA_SIZE = 8 * 1024,
	MAXIMUM_SOUND_LIPSYNC_DATA_SIZE = 1 * MEG,
	k_maximum_promotion_rules_per_sound = MAXIMUM_PITCH_RANGES_PER_SOUND
#endif
};

#ifdef TAG_BUILD
enum
{
	MAXIMUM_TRACKS_PER_LOOPING_SOUND = 3,
	MAXIMUM_DETAIL_SOUNDS_PER_LOOPING_SOUND = 12
};
#endif

#ifdef TAG_BUILD
enum e_sound_output_effect
{
	_sound_output_effect_none = 0,
	_sound_output_effect_front_speakers,
	_sound_output_effect_rear_speakers,
	_sound_output_effect_center_speakers,
	k_number_of_sound_output_effects
};

enum e_sound_import_type
{
	_sound_import_type_unknown = 0,
	_sound_import_type_single_shot,
	_sound_import_type_single_layer,
	_sound_import_type_multi_layer,
	k_number_of_sound_import_types
};
#endif

enum e_sound_chunk_flag_bit
{
	_sound_chunk_address_valid_bit = 0,
	_sound_chunk_can_transition_bit,
	k_number_of_sound_chunk_flags
};

/* ---------- macros */

#define MAX_INDEX_WITH_BITS(bits) MASK(bits)
#define LONG_DESIGNATOR_PRIMARY_INDEX_BITS(secondary_index_bits, has_flag) (LONG_BITS - (secondary_index_bits) - (has_flag))

#define SOUND_MIX_DEFINITION_TAG 'snmx'

#define sound_definition_get(index) ((sound_definition *)tag_get(SOUND_DEFINITION_TAG, index))

#define looping_sound_definition_get(index) ((looping_sound_definition *)tag_get(LOOPING_SOUND_DEFINITION_TAG, index))

/* ---------- forward declarations */

/* cache/xbox_sound_cache.cpp; the name is a guess */
long xbox_adpcm_get_decompressed_size(long size);

/* ---------- types */

/* A long made of a primary index, a secondary index and a flag. */
template<long k_secondary_index_bits, long k_has_flag>
class c_long_designator
{
public:
	enum
	{
		k_primary_index_bits = LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, k_has_flag)
	};

	void set(long primary_index, long secondary_index, bool flag)
	{
		m_designator = k_has_flag ?
			(primary_index & MASK(LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 1)))
				| ((secondary_index << LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 1)) & (MASK(k_secondary_index_bits) << LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 1)))
				| (flag ? FLAG(LONG_BITS - 1) : 0) :
			(primary_index & MASK(LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 0)))
				| ((secondary_index << LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 0)) & (MASK(k_secondary_index_bits) << LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, 0)));
	}

	long get_primary_index() const
	{
		return m_designator & MASK(k_primary_index_bits);
	}

	long get_secondary_index() const
	{
		return get_secondary_index_internal();
	}

	bool get_flag() const
	{
		return TEST_BIT(m_designator, LONG_BITS - 1);
	}

	void set_primary_index(long new_primary_index)
	{
		match_assert(SOUND_DEFINITIONS_H, 69, IN_RANGE(new_primary_index, 0, MAX_INDEX_WITH_BITS(LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, k_has_flag))));

		set(new_primary_index, get_secondary_index_internal(), get_flag());
	}

	void set_secondary_index(long new_secondary_index)
	{
		match_assert(SOUND_DEFINITIONS_H, 78, IN_RANGE(new_secondary_index, 0, MAX_INDEX_WITH_BITS(LONG_DESIGNATOR_PRIMARY_INDEX_BITS(k_secondary_index_bits, k_has_flag))));

		set(get_primary_index(), new_secondary_index, get_flag());
	}

private:
	long get_secondary_index_internal() const
	{
		return (m_designator & ((unsigned long)MASK(k_secondary_index_bits) << k_primary_index_bits)) >> k_primary_index_bits;
	}

	long m_designator;
};

class c_sound_chunk_flags_and_sample_size : private c_long_designator<2, 0>
{
public:
	long get_sample_size() const
	{
		return get_primary_index();
	}

	long get_flags() const
	{
		return get_secondary_index();
	}

	void set_sample_size(long new_sample_size)
	{
		set_primary_index(new_sample_size);
	}

	void set_flags(long new_flags)
	{
		set_secondary_index(new_flags);
	}

	void clear_flags()
	{
		set(get_primary_index(), 0, false);
	}
};

struct s_sound_permutation_chunk
{
	long get_sample_size() const
	{
		return chunk_size_and_flags.get_sample_size();
	}

	/* of a sound in Xbox ADPCM: 36 bytes hold 64 samples */
	long get_decompressed_size() const
	{
		match_assert(SOUND_DEFINITIONS_H, 290, chunk_size_and_flags.get_sample_size()%36==0);

		return xbox_adpcm_get_decompressed_size(chunk_size_and_flags.get_sample_size());
	}

	long get_flags() const
	{
		return chunk_size_and_flags.get_flags();
	}

	bool test_flag(e_sound_chunk_flag_bit flag) const
	{
		return TEST_BIT(get_flags(), flag);
	}

	void set_sample_size(long new_sample_size)
	{
		chunk_size_and_flags.set_sample_size(new_sample_size);
	}

	void set_flags(long new_flags)
	{
		chunk_size_and_flags.set_flags(new_flags);
	}

	void clear_flags()
	{
		chunk_size_and_flags.clear_flags();
	}

	void set_flag(e_sound_chunk_flag_bit flag, bool value)
	{
		long flags = get_flags();

		SET_BIT(flags, flag, value);
		set_flags(flags);
	}

	long file_offset;
	c_sound_chunk_flags_and_sample_size chunk_size_and_flags;
	long cache_block_index;
};

struct s_sound_globals_definition
{
	tag_reference sound_classes_reference;
	tag_reference sound_effect_collection_reference;
	tag_reference sound_mix_reference;
	tag_reference sound_combat_dialogue_constants_reference;
	long runtime_gestalt_sound_definition_index;
};

struct s_sound_parameter_range
{
	real lower_bound;
	real upper_bound;
};

struct s_sound_parameter_range_decibels
{
	real_decibel lower_bound_db;
	real_decibel upper_bound_db;
};

struct s_sound_override_playback_location
{
	c_flags<e_sound_override_location_bit, unsigned long, k_number_of_sound_override_location_bits> override_flags;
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
	s_sound_parameter_range_decibels gain_bounds;
	s_sound_parameter_range_shorts pitch_bounds;
	s_sound_parameter_range skip_fraction_bounds;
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

#ifndef TAG_BUILD
/* Only the start. */
#endif
struct s_sound_permutation_raw_info
{
	string_id skip_fraction_name;
	tag_data samples;
	tag_data mouth_data;
	tag_data lipsync_data;
#ifdef TAG_BUILD
	tag_block markers;                            /* s_sound_permutation_marker */
	short compression;
	c_enum<e_language, char, 0, k_language_count> language;
	char pad;
#endif
};

#ifdef TAG_BUILD
struct s_sound_permutation_marker
{
	long marker_id;
	string_id name;
	long sample_offset;
};

struct s_sound_definition_language_permutation_info
{
	tag_block raw_infos;                          /* s_sound_permutation_raw_info */
};
#endif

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

#ifdef TAG_BUILD
/* What the sounds of the tag files are made of; the cache files have the short ones of sound_cache_file_definitions.h. */
struct s_sound_definition_extra_info
{
	tag_block language_permutation_infos;         /* s_sound_definition_language_permutation_info */
	tag_block encoded_dialogue_section;           /* s_sound_encoded_dialogue_section */
	geometry_block_info block_info;
};

struct s_sound_permutation
{
	string_id import_name;
	real skip_fraction;
	real_decibel gain_db;
	long sample_size;
	short permutation_info_index;
	unsigned short language_neutral_milliseconds;
	tag_block chunks;                             /* s_sound_permutation_chunk */
};

struct s_sound_pitch_range
{
	void set_first_deterministic_flag_index(sound_definition *owning_sound, long new_first_deterministic_flag_index);
	void set_last_permutation_index(sound_definition *owning_sound, short new_last_permutation_index);
	void set_discarded_permutation_index(sound_definition *owning_sound, short new_discarded_permutation_index);
	short get_last_permutation_index(sound_definition *owning_sound) const;
	short get_discarded_permutation_index(sound_definition *owning_sound) const;
	long get_first_deterministic_flag_index(sound_definition *owning_sound) const;

	string_id name;
	short natural_pitch;
	union
	{
		struct
		{
			char internal_runtime_last_permutation_index;
			char internal_runtime_discarded_permutation_index;
		};
		unsigned short internal_first_flag_index;
	};
	s_sound_parameter_range_shorts bend;
	s_sound_parameter_range_shorts runtime_bend;
	unsigned long internal_runtime_permutation_flags;
	tag_block permutations;                       /* s_sound_permutation */
};

struct sound_definition
{
	unsigned long flags;
	char class_index;
	c_enum<e_sound_sample_rate, char, 0, 3> sample_rate;
	char output_effect;
	byte import_type;
	s_sound_definition_playback_parameters playback;
	s_sound_definition_scale_modifiers scale;
	short pad0;
	c_enum<e_sound_encoding, char, 0, 3> encoding;
	c_enum<e_sound_compression, char, 0, 5> compression;
	s_sound_promotion_parameters promotion;
	long maximum_play_milliseconds;
	long unknown80[2];
	tag_block pitch_ranges;                       /* s_sound_pitch_range */
	tag_block platform_parameters;                /* s_sound_definition_custom_playback_definition */
	tag_block extra_infos;                        /* s_sound_definition_extra_info */
};
#endif

struct looping_sound_track
{
	string_id name;
	unsigned long flags;
	real_decibel gain_db;
	real fade_in_duration;
	real fade_out_duration;
	tag_reference start_sound;
	tag_reference loop_sound;
	tag_reference stop_sound;
	tag_reference alternate_loop_sound;
	tag_reference alternate_stop_sound;
	unsigned short output_effect;
	unsigned short pad;
	tag_reference alternate_transition_in_sound;
	tag_reference alternate_transition_out_sound;
	real alternate_crossfade_duration;
	real alternate_fade_out_duration;
};

struct looping_sound_detail
{
	string_id name;
	tag_reference sound;
	real period_lower_bound;
	real period_upper_bound;
	real_decibel gain_db;
	unsigned long flags;
	real theta_lower_bound;
	real theta_upper_bound;
	real phi_lower_bound;
	real phi_upper_bound;
	real distance_lower_bound;
	real distance_upper_bound;
};

struct looping_sound_definition
{
	unsigned long flags;
	real music_play_time;
	real unused_marty_love;
	real runtime_minimum_distance;
	real runtime_maximum_distance;
	tag_reference continuous_damage_effect;
	tag_block tracks;
	tag_block details;
};

struct s_sound_first_person_sound_mix_definition
{
	s_sound_stereo_mix_definition left_side_mix;
	s_sound_stereo_mix_definition middle_mix;
	s_sound_stereo_mix_definition right_side_mix;
};

struct s_sound_stereo_surround_mix_definition
{
	s_sound_surround_mix_definition first_person_mix;
	s_sound_surround_mix_definition ambient_mix;
};

struct s_sound_mix_configuration_definition
{
	s_sound_first_person_sound_mix_definition first_person_mix;
	s_sound_stereo_surround_mix_definition surround_sound_mix;
	s_sound_global_mix_configuration global_mix;
};

/* ---------- prototypes */

s_sound_encoded_dialogue_section *sound_definition_get_encoded_dialogue_section(long sound_definition_index);
s_sound_permutation_dialogue_info const *sound_definition_get_permutation_dialogue_info(long sound_definition_index, long permutation_info_index);
real tag_convert_to_pitch_from_cents(real cents);
long sound_get_byte_offset_from_chunk_index(s_sound_permutation *permutation, long current_chunk_index);
long sound_get_byte_offset_from_time_offset(e_sound_compression compression, e_sound_encoding encoding, e_sound_sample_rate sample_rate, real time_offset);
real sound_pitch_range_get_default_sample_time(sound_definition *sound, s_sound_pitch_range *range, long uncompressed_sample_count);
real sound_definition_get_permutation_language_neutral_play_time(long sound_definition_index, long pitch_range_index, long permutation_index);
real sound_definition_get_permutation_play_time(long sound_definition_index, long pitch_range_index, long permutation_index, real playback_pitch);
real sound_definition_get_maximum_distance(long sound_definition_index);
real sound_definition_get_minimum_distance(long sound_definition_index);
real_decibel sound_definition_get_scale_gain_lower_bound(sound_definition const *definition);
real_decibel sound_definition_get_scale_gain_upper_bound(sound_definition const *definition);
real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short range_index, short permutation_index, short estimated_tick_index);
byte const *sound_permutation_dialogue_info_get_mouth_aperture(long sound_definition_index, s_sound_permutation_dialogue_info const *dialogue_info, short tick_index);
byte *sound_permutation_get_mouth_aperture(s_sound_permutation_raw_info const *permutation_info, short tick_index);
short sound_definition_get_pitch_range_from_promotion_index(sound_definition *sound, long promotion_rule_index);
short sound_definition_find_pitch_range_by_pitch(sound_definition *sound, real pitch, short old_range_index);
s_sound_override_playback_location const *sound_definition_try_and_get_override_location(sound_definition *sound);
short sound_definition_next_permutation(sound_definition *sound, short pitch_range_index);
short sound_definition_next_permutation_deterministic(sound_definition *sound, short pitch_range_index, short looping_last_permutation_index, unsigned long *range_permutation_flags, unsigned long *in_out_random_seed, bool *exhausted_permutations, bool invert_skip_fractions);
short sound_permutation_get_next_chunk_index(s_sound_permutation const *permutation, short current_chunk_index);
void sound_definition_handle_parameter_update(long tag_index, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3);
char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *chunk);
long sound_permutation_chunk_get_debug_index(s_sound_permutation_chunk *chunk);

#ifdef DEBUG
inline long sound_samples_per_second(short sample_rate);
#endif

#ifdef TAG_BUILD
void sound_byte_swap_samples(short compression, void *samples, long size);
real_decibel tag_convert_to_real_decibel(real gain);
s_sound_permutation_raw_info *sound_definition_try_and_get_permutation_raw_info(long sound_definition_index, long permutation_info_index, e_language language);
s_sound_permutation_raw_info *sound_definition_get_permutation_raw_info(long sound_definition_index, long permutation_info_index, e_language language);
s_sound_permutation_raw_info *sound_definition_get_current_permutation_raw_info(long sound_definition_index, long permutation_info_index);
s_sound_permutation_raw_info *sound_definition_get_default_permutation_raw_info(sound_definition *sound, long permutation_info_index);
long sound_definition_add_permutation_info(sound_definition *sound);
void clamp_decibel_fields(long tag_index, tag_field const *fields, void *element_address, long element_size);
bool convert_gain_and_pitch_fields(tag_field const *fields, void *element, long element_size);
bool convert_pitch_fields(tag_field const *fields, void *element, long element_size);
bool load_gain_and_pitch_fields(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
#endif

/* ---------- globals */

extern long const sound_sample_rate_samples_per_second[];

#ifdef TAG_BUILD
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_looping_sound_reference;
extern real_definition gain_decibel_definition;
extern real_definition pitch_cent_definition;
extern flags_definition sound_flags;
extern flags_definition sound_override_location_flags;
extern enum_definition sound_class_enum;
extern enum_definition sound_compression_enum;
extern enum_definition sound_encoding_enum;
extern enum_definition sound_sample_rate_enum;
extern enum_definition sound_output_effect_enum;
extern enum_definition sound_import_type_enum;
extern enum_definition sound_effects_directory_enum;
extern tag_data_definition sound_mouth_data;
extern tag_data_definition sound_lipsync_data;
extern tag_field_set old_sound_definition_field_set; /* old_sound_definitions.cpp */
extern tag_field_set large_sound_definition_field_sets[3]; /* old_sound_definitions_v2.cpp */
extern tag_block_definition sound_globals_block;
extern tag_block_definition sound_permutation_chunk_block;
extern tag_block_definition sound_permutation_marker_block;
extern tag_block_definition sound_platform_sound_playback_block;
extern tag_block_definition sound_encoded_dialogue_section_block;
extern tag_block_definition sound_permutations_block;
extern tag_block_definition sound_pitch_range_block;
extern tag_struct_definition sound_playback_parameters_struct;
extern tag_struct_definition sound_scale_modifiers_struct;
extern tag_struct_definition sound_promotion_parameters_struct;
extern tag_group sound_dialogue_constants_group;
extern tag_group sound_mix_group;
extern tag_group sound_group;
extern tag_group sound_looping_group;
#endif

/* ---------- inline code */

#ifdef TAG_BUILD
#define looping_sound_track_is_surround(track) \
	TEST_MASK(FLAG((track)->output_effect), FLAG(_sound_output_effect_front_speakers) | FLAG(_sound_output_effect_rear_speakers) | FLAG(_sound_output_effect_center_speakers))
#endif

#ifdef DEBUG
inline long sound_samples_per_second(short sample_rate)
{
	match_assert(SOUND_DEFINITIONS_H, 771, IN_RANGE(sample_rate, 0, NUMBER_OF_SOUND_SAMPLE_RATES-1));

	return sound_sample_rate_samples_per_second[sample_rate];
}
#else
#define sound_samples_per_second(sample_rate) (sound_sample_rate_samples_per_second[sample_rate])
#endif

#endif // __SOUND_DEFINITIONS_H__
