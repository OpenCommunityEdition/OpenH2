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

#define SOUND_DEFINITIONS_H "..\\..\\source\\sound\\sound_definitions.h"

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
	MAXIMUM_PITCH_RANGES_PER_SOUND = 9
};

/* ---------- macros */

#define SOUND_MIX_DEFINITION_TAG 'snmx'

#define sound_definition_get(index) ((s_cache_file_sound_definition *)tag_get(SOUND_DEFINITION_TAG, index))

#define looping_sound_definition_get(index) ((looping_sound_definition *)tag_get(LOOPING_SOUND_DEFINITION_TAG, index))

/* ---------- forward declarations */

struct s_cache_file_sound_definition;
struct s_cache_file_sound_permutation;
struct s_cache_file_sound_pitch_range;
struct s_sound_permutation_chunk;

/* ---------- types */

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
	c_flags_no_init<e_sound_override_location_bit, unsigned long, k_number_of_sound_override_location_bits> override_flags;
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

/* Only the start. */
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
long sound_get_byte_offset_from_chunk_index(s_cache_file_sound_permutation *permutation, long current_chunk_index);
long sound_get_byte_offset_from_time_offset(e_sound_compression compression, e_sound_encoding encoding, e_sound_sample_rate sample_rate, real time_offset);
real sound_pitch_range_get_default_sample_time(s_cache_file_sound_definition *sound, s_cache_file_sound_pitch_range *range, long uncompressed_sample_count);
real sound_definition_get_permutation_language_neutral_play_time(long sound_definition_index, long pitch_range_index, long permutation_index);
real sound_definition_get_permutation_play_time(long sound_definition_index, long pitch_range_index, long permutation_index, real playback_pitch);
real sound_definition_get_maximum_distance(long sound_definition_index);
real sound_definition_get_minimum_distance(long sound_definition_index);
real_decibel sound_definition_get_scale_gain_lower_bound(s_cache_file_sound_definition const *definition);
real_decibel sound_definition_get_scale_gain_upper_bound(s_cache_file_sound_definition const *definition);
real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short range_index, short permutation_index, short estimated_tick_index);
byte const *sound_permutation_dialogue_info_get_mouth_aperture(long sound_definition_index, s_sound_permutation_dialogue_info const *dialogue_info, short tick_index);
byte *sound_permutation_get_mouth_aperture(s_sound_permutation_raw_info const *permutation_info, short tick_index);
short sound_definition_get_pitch_range_from_promotion_index(s_cache_file_sound_definition *sound, long promotion_rule_index);
short sound_definition_find_pitch_range_by_pitch(s_cache_file_sound_definition *sound, real pitch, short old_range_index);
s_sound_override_playback_location const *sound_definition_try_and_get_override_location(s_cache_file_sound_definition *sound);
short sound_definition_next_permutation(s_cache_file_sound_definition *sound, short pitch_range_index);
short sound_definition_next_permutation_deterministic(s_cache_file_sound_definition *sound, short pitch_range_index, short looping_last_permutation_index, unsigned long *range_permutation_flags, unsigned long *in_out_random_seed, bool *exhausted_permutations, bool invert_skip_fractions);
short sound_permutation_get_next_chunk_index(s_cache_file_sound_permutation const *permutation, short current_chunk_index);
void sound_definition_handle_parameter_update(long tag_index, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3);
char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *chunk);
long sound_permutation_chunk_get_debug_index(s_sound_permutation_chunk *chunk);

#ifdef DEBUG
inline long sound_samples_per_second(short sample_rate);
#endif

/* ---------- globals */

extern long const sound_sample_rate_samples_per_second[];

/* ---------- inline code */

#ifdef DEBUG
inline long sound_samples_per_second(short sample_rate)
{
	match_assert(SOUND_DEFINITIONS_H, 761, IN_RANGE(sample_rate, 0, NUMBER_OF_SOUND_SAMPLE_RATES-1));

	return sound_sample_rate_samples_per_second[sample_rate];
}
#else
#define sound_samples_per_second(sample_rate) (sound_sample_rate_samples_per_second[sample_rate])
#endif

#endif // __SOUND_DEFINITIONS_H__
