#ifndef __SOUND_CACHE_FILE_DEFINITIONS_H__
#define __SOUND_CACHE_FILE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "cache/geometry_cache.h"

/* ---------- constants */

enum
{
	k_maximum_cache_file_sound_index = 128
};

/* ---------- forward declarations */

enum e_sound_compression;
enum e_sound_encoding;
enum e_sound_sample_rate;
enum string_id;
struct real_decibel;
struct s_cache_file_header;
struct s_platform_sound_playback_definition;
struct s_sound_definition_playback_parameters;
struct s_sound_definition_scale_modifiers;
struct s_sound_permutation_chunk;
struct s_sound_promotion_parameters;

/*
What the code calls a sound: the programs with tags work on the long structures of the tag files, see sound_definitions.h, the game on the short ones
of the cache file.
*/
#ifdef TAG_BUILD
struct s_sound_definition_extra_info;
struct s_sound_permutation;
struct s_sound_pitch_range;
struct sound_definition;
#else
typedef struct s_cache_file_sound_definition_extra_info s_sound_definition_extra_info;
typedef struct s_cache_file_sound_permutation s_sound_permutation;
typedef struct s_cache_file_sound_pitch_range s_sound_pitch_range;
typedef struct s_cache_file_sound_definition sound_definition;
#endif

/* ---------- types */

typedef c_enum<long, char, NONE, k_maximum_cache_file_sound_index> c_cache_file_sound_index;

struct s_sound_parameter_range_shorts
{
	short lower_bound;
	short upper_bound;
};

struct s_cache_file_sound_definition
{
	unsigned short flags;
	char class_index;
	c_enum<e_sound_sample_rate, char, 0, 3> sample_rate;
	c_enum<e_sound_encoding, char, 0, 3> encoding;
	c_enum<e_sound_compression, char, 0, 5> compression;
	short playback_index;
	short first_pitch_range_index;
	char pitch_range_count;
	c_cache_file_sound_index scale_index;
	c_cache_file_sound_index promotion_index;
	c_cache_file_sound_index custom_playback_index;
	short extra_info_index;
	long maximum_play_milliseconds;
};

struct s_cache_file_sound_pitch_range_parameters
{
	short natural_pitch;
	s_sound_parameter_range_shorts bend;
	s_sound_parameter_range_shorts runtime_bend;
};

struct s_cache_file_sound_pitch_range
{
#ifndef TAG_BUILD
	void set_last_permutation_index(sound_definition *owning_sound, short new_last_permutation_index);
	void set_discarded_permutation_index(sound_definition *owning_sound, short new_discarded_permutation_index);
	short get_last_permutation_index(sound_definition *owning_sound) const;
	short get_discarded_permutation_index(sound_definition *owning_sound) const;
	long get_first_deterministic_flag_index(sound_definition *owning_sound) const;
#endif

	short import_name_index;
	short pitch_range_parameter_index;
	char internal_runtime_last_permutation_index;
	char internal_runtime_discarded_permutation_index;
	unsigned short internal_first_flag_index;
	short first_permutation_index;
	short permutation_count;
};

struct s_cache_file_sound_permutation
{
	short import_name_index;
	unsigned short encoded_skip_fraction;
	char encoded_gain_db;
	c_enum<long, char, 0, k_maximum_cache_file_sound_index> permutation_info_index;
	unsigned short language_neutral_milliseconds;
	long sample_size;
	short first_chunk_index;
	short chunk_count;
};

struct s_cache_file_sound_definition_extra_info
{
	tag_block encoded_dialogue_section;
	geometry_block_info block_info;
};

struct s_sound_cache_file_gestalt_definition
{
	tag_block playback_parameters;                /* s_sound_definition_playback_parameters */
	tag_block scale_parameters;                   /* s_sound_definition_scale_modifiers */
	tag_block import_names;                       /* string_id */
	tag_block pitch_range_parameters;             /* s_cache_file_sound_pitch_range_parameters */
	tag_block pitch_ranges;                       /* s_cache_file_sound_pitch_range */
	tag_block permutations;                       /* s_cache_file_sound_permutation */
	tag_block custom_playbacks;                   /* s_platform_sound_playback_definition */
	tag_block encoded_pitch_range_permutation_flags; /* byte */
	tag_block chunks;                             /* s_sound_permutation_chunk */
	tag_block promotions;                         /* s_sound_promotion_parameters */
	tag_block extra_infos;                        /* s_cache_file_sound_definition_extra_info */
};

/* ---------- prototypes */

#ifdef TAG_BUILD
bool cache_file_sound_definitions_create_gestalt(s_cache_file_header *header, bool build_for_shared);
bool cache_file_sound_definitions_build_gestalt(s_cache_file_header *header, bool build_for_shared);
#endif
void cache_file_sound_definitions_dispose(void);
void cache_file_sound_definitions_initialize_for_new_map(void);
void cache_file_sound_definitions_dispose_from_old_map(void);
s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition);
s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition);
s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition);
long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range);
s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range);
s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range);
string_id sound_pitch_range_get_name(s_sound_pitch_range const *range);
s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound);
s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound);
long sound_permutation_get_chunk_count(s_sound_permutation const *permutation);
real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation);
s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound);
s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound);
#ifndef TAG_BUILD
s_sound_definition_extra_info *sound_cache_file_try_and_get_extra_info(long extra_info_index);
#endif
unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range);
void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags);
long sound_definition_get_pitch_range_count(sound_definition const *sound);
s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index);
long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range);
s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index);
s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index);
string_id sound_permutation_get_name(s_sound_permutation const *permutation);
real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation);

/* ---------- globals */

#ifdef TAG_BUILD
extern bool g_cache_file_sounds_are_editable;
extern tag_group sound_cache_file_gestalt_group;
extern tag_group cache_file_sound_group;
#endif

#endif // __SOUND_CACHE_FILE_DEFINITIONS_H__
