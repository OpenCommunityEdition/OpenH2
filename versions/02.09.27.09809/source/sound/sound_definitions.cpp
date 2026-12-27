/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#ifdef TAG_BUILD
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files_windows.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#include "geometry/geometry_block.h"
#include "math/integer_math.h"
#include "networking/tools/remote_command.h"
#include "scenario/scenario.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_remote.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "toolbox/tag_helpers.h"
#include <math.h>
#include <stdlib.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_definitions.cpp"

enum
{
	_sound_definition_update_gain = 0,
	_sound_definition_update_override_location,
	_sound_definition_update_permutation_skip_fraction,
	_sound_definition_update_permutation_gain
};

#ifdef TAG_BUILD
#define SOUND_DIALOGUE_CONSTANTS_DEFINITION_TAG 'spk!'

/* the ids of the fields with gains and pitches */
#define DECIBEL_FIELD_ID '+dB+'
#define CENT_FIELD_ID 'cent'

enum
{
	k_cents_per_octave = 1200,

	/* a long sample is cut into chunks of the smaller size, the last of them takes what is left */
	k_minimum_sound_chunk_size = 32760,
	k_maximum_sound_chunk_size = 65520
};

#define k_language_default k_first_language

/* names of skip fractions */
static string_id const _string_id_secret = (string_id)0x0600079c;
#endif

#ifdef TAG_BUILD

/* ---------- types */

struct s_sound_globals_definition_v1
{
	tag_reference sound_classes_reference;
	tag_reference sound_effect_collection_reference;
	s_sound_first_person_sound_mix_definition first_person_mix;
	s_sound_stereo_surround_mix_definition surround_sound_mix;
};

struct s_sound_dialogue_constants_definition
{
	real almost_never;
	real rarely;
	real somewhat;
	real often;
	long unused[6];
};

struct s_sound_permutation_chunk_v1
{
	long file_offset;
	unsigned short sample_size;
	unsigned short flags;
	long unused[2];
};

struct s_old_sound_promotion_parameters
{
	tag_reference promotion_sound;
	short promotion_count;
	short pad;
	long unused[2];
};

struct sound_definition_v1
{
	unsigned long flags;
	short class_index;
	short sample_rate;
	short output_effect;
	short import_type;
	s_sound_definition_playback_parameters playback;
	s_sound_definition_scale_modifiers scale;
	short encoding;
	short compression;
	s_sound_promotion_parameters promotion;
	long unused[3];
	tag_block pitch_ranges;                       /* s_sound_pitch_range */
	tag_block platform_parameters;                /* s_sound_definition_custom_playback_definition */
	tag_block extra_infos;                        /* s_sound_definition_extra_info */
};

struct s_sound_definition_custom_playback_definition
{
	s_platform_sound_playback_definition playback;
	tag_block unused;
};

#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool load_sound_globals_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void handle_missing_sound_mix(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *p_replacement_tag_index);
static real tag_convert_to_decibels_from_gain(real gain);
static real tag_convert_to_gain_from_decibels(real decibels);
static real tag_convert_to_cents_from_pitch(real pitch);
static void byte_swap_sound_sample_data(s_sound_permutation_raw_info *raw_info, void *samples, long size);
static bool load_sound_permutation_chunk_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void sound_permutation_chunk_delete(tag_block *block, long chunk_index);
static bool sound_permutation_raw_info_postprocess(long tag_index, s_sound_permutation_raw_info *raw_info, bool for_editing);
static void sound_extra_info_delete(tag_block *block, long extra_info_index);
static tag_block *sound_permutation_info_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool sound_permutation_info_block_match(tag_field const *field, tag_block_definition const *block_definition);
static long sound_command_clear_distances(long tag_index);
static long sound_command_reset_distances(long tag_index);
static long sound_command_update_gain_bounds(long tag_index);
static long sound_command_update_skip_fraction(long tag_index, __int64 offset);
static long sound_command_update_permutation_gain(long tag_index, __int64 offset);
static long sound_command_update_location(long tag_index);
static long sound_get_bytes_from_samples(e_sound_encoding encoding, e_sound_compression compression, unsigned long sample_count);
static bool sound_playback_parameters_postprocess(long sound_definition_index, s_sound_definition_playback_parameters *playback, bool for_editing);
static void sound_scale_modifier_postprocess(s_sound_parameter_range *scale_modifier);
static bool sound_scale_modifiers_postprocess(long sound_definition_index, s_sound_definition_scale_modifiers *scale, bool for_editing);
static bool sound_permutation_block_postprocess(long tag_index, s_sound_permutation *permutation, bool for_editing);
static bool sound_permutation_names_out_of_order(void const *element0, void const *element1, void const *data);
static bool sound_pitch_range_postprocess(long tag_index, s_sound_pitch_range *range, bool for_editing);
static char *sound_pitch_range_format(long tag_index, tag_block *block, long pitch_range_index, char *string, long string_size);
static bool sound_pitch_range_postprocess_skip_fractions(long sound_definition_index, s_sound_pitch_range *range);
static void sound_definition_postprocess_runtime_bend_bounds(long sound_definition_index);
static bool sound_pitch_range_postprocess_languages(long sound_definition_index, s_sound_pitch_range *range);
static bool sound_permutation_postprocess(long sound_definition_index, s_sound_permutation *permutation);
static bool sound_definition_postprocess_dialogue(long sound_definition_index);
static bool sound_permutation_chunk_write_to_cache_file(void *user_data, void *samples, long sample_size, s_sound_permutation_chunk *chunk);
static bool sound_definition_postprocess(long sound_definition_index, bool for_editing);
static bool sound_definition_postprocess_for_sync(long sound_definition_index, c_tag_file_cache_writer *tag_file_cache);
static bool looping_sound_track_postprocess(long tag_index, looping_sound_track *track, bool for_editing);
static bool looping_sound_detail_postprocess(long tag_index, looping_sound_detail *detail, bool for_editing);
static void update_looping_sound_minimum_distance(tag_reference const *sound, real *minimum_distance);
static void update_looping_sound_maximum_distance(tag_reference const *sound, real *maximum_distance);
static bool looping_sound_components_synchronized(long looping_sound_definition_index, tag_reference const *primary_component, tag_reference const *secondary_component);
static bool looping_sound_definition_postprocess(long looping_sound_definition_index, bool for_editing);
static bool load_sound_permutation_raw_info(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_old_sound_promotion_parameters(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_sound_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static long sound_find_language_raw_info(tag_block const *raw_infos, e_language language);
static s_sound_permutation_raw_info *sound_try_and_get_language_raw_info(tag_block const *raw_infos, e_language language);
static long sound_permutation_get_language_milliseconds(long sound_definition_index, s_sound_pitch_range *range, s_sound_permutation const *permutation, e_language language);
#endif
static real sound_permutation_get_play_time(sound_definition *sound, s_sound_pitch_range *range, s_sound_permutation *permutation);
static long sound_get_permutation_raw_sample_size(sound_definition *sound, s_sound_permutation const *permutation);
static bool try_to_reset_permutations(s_sound_pitch_range *range, unsigned long *played_permutation_flags, short *last_played_permutation_index);
static void sound_validate_gain_bounds(long tag_index, s_sound_definition_playback_parameters *playback);

/* ---------- globals */

long const sound_sample_rate_samples_per_second[NUMBER_OF_SOUND_SAMPLE_RATES] =
{
	22050,
	44100,
	32000
};

static real const sound_encoding_oo_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1.0f,
	1.0f / 2,
	1.0f
};

static real const sound_compression_samples_per_byte[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	1.0f / 2,
	64.0f / 36,
	1.0f / 2,
	1.0f / 2,
	1.0f
};

static long const sound_compression_block_sizes[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	2,
	36,
	2,
	2,
	1
};

static long const sound_encoding_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1,
	2,
	1
};

static real const oo_unsigned_char_max = 1.0f / UNSIGNED_CHAR_MAX;

#ifdef TAG_BUILD

extern tag_block_definition g_null_block;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition simple_platform_sound_playback_struct;

tag_reference_definition global_sound_reference = { FLAG(_tag_reference_sound_bit), SOUND_DEFINITION_TAG };
tag_reference_definition global_looping_sound_reference = { FLAG(_tag_reference_sound_bit), LOOPING_SOUND_DEFINITION_TAG };

real_definition gain_decibel_definition = { tag_convert_to_decibels_from_gain, tag_convert_to_gain_from_decibels };
real_definition pitch_cent_definition = { tag_convert_to_cents_from_pitch, tag_convert_to_pitch_from_cents };

GLOBAL_TAG_BLOCK(sound_platform_sound_playback_block, 1, sizeof(s_sound_definition_custom_playback_definition), NULL, NULL, NULL)
{
	{ _field_struct, "playback definition", &simple_platform_sound_playback_struct },
	{ _field_block, "", &g_null_block },
	FIELD_TERMINATOR
};

TAG_GROUP(sound_dialogue_constants, SOUND_DIALOGUE_CONSTANTS_DEFINITION_TAG, 1, sizeof(s_sound_dialogue_constants_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("named playing fractions", "these values correspond to the named play fractions in the dialogue editor (It's really skip fractions, but who cares?)"),
	{ _field_real, "almost never" },
	{ _field_real, "rarely" },
	{ _field_real, "somewhat" },
	{ _field_real, "often" },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(sound_globals_sound_classes_reference, SOUND_CLASS_GROUP_TAG);

static TAG_REFERENCE_DEFINITION(sound_globals_sound_effects_reference, SOUND_EFFECT_COLLECTION_TAG);

static TAG_REFERENCE_DEFINITION(sound_globals_sound_mix_reference, SOUND_MIX_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sound_globals_sound_combat_dialogue_constants_reference, SOUND_DIALOGUE_CONSTANTS_DEFINITION_TAG);

TAG_STRUCT(sound_global_mix_struct, 'sngl', "", sizeof(s_sound_global_mix_configuration))
{
	{ _field_real, "mono unspatialized gain:dB" },
	{ _field_real, "stereo to 3d gain:dB" },
	{ _field_real, "rear surround to front stereo gain:dB" },
	FIELD_EXPLANATION("surround center mix", "for sounds that use the center speaker"),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "center speaker gain:dB" },
	FIELD_EXPLANATION("stereo center mix", "for sounds that use the center speaker"),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "center speaker gain:dB" },
	FIELD_EXPLANATION("more sound lovin'", "for sounds that use the center speaker"),
	{ _field_real, "stereo unspatialized gain:dB" },
	FIELD_EXPLANATION("last minute values", ""),
	{ _field_real, "solo player fade out delay: seconds" },
	{ _field_real, "solo player fade out time: seconds" },
	{ _field_real, "solo player fade in time: seconds" },
	{ _field_real, "game music fade out time: seconds" },
	FIELD_TERMINATOR
};

static tag_field sound_globals_fields_v1[] =
{
	{ _field_tag_reference, "sound classes", &sound_globals_sound_classes_reference },
	{ _field_tag_reference, "sound effects", &sound_globals_sound_effects_reference },
	FIELD_EXPLANATION("first person left side mix", "for first person sounds to the left of you"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person middle mix", "for first person sounds between your ears"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person right side mix", "for first person sounds to the right of you"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person stereo mix", ""),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "rear speaker gain:dB" },
	FIELD_EXPLANATION("ambient stereo mix", ""),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "rear speaker gain:dB" },
	FIELD_TERMINATOR
};

static tag_field sound_globals_fields_v2[] =
{
	{ _field_tag_reference, "sound classes", &sound_globals_sound_classes_reference },
	{ _field_tag_reference, "sound effects", &sound_globals_sound_effects_reference },
	{ _field_tag_reference, "sound mix", &sound_globals_sound_mix_reference },
	{ _field_tag_reference, "sound combat dialogue constants", &sound_globals_sound_combat_dialogue_constants_reference },
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

static tag_field_set sound_globals_block_field_sets[] =
{
	TAG_FIELD_SET(sound_globals_fields_v1, 0, load_sound_globals_v1, sizeof(s_sound_globals_definition_v1)),
	TAG_FIELD_SET(sound_globals_fields_v2, 0, NULL, sizeof(s_sound_globals_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(sound_globals_block, "sound_globals_block", 1, sound_globals_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_FULL(sound_mix, SOUND_MIX_DEFINITION_TAG, 1, sizeof(s_sound_mix_configuration_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, NULL, NULL, NULL, handle_missing_sound_mix)
{
	FIELD_EXPLANATION("first person left side mix", "for first person sounds to the left of you"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person middle mix", "for first person sounds between your ears"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person right side mix", "for first person sounds to the right of you"),
	{ _field_real, "left stereo gain:dB" },
	{ _field_real, "right stereo gain:dB" },
	FIELD_EXPLANATION("first person stereo mix", ""),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "rear speaker gain:dB" },
	FIELD_EXPLANATION("ambient stereo mix", ""),
	{ _field_real, "front speaker gain:dB" },
	{ _field_real, "rear speaker gain:dB" },
	FIELD_EXPLANATION("global mix", ""),
	{ _field_struct, "global mix", &sound_global_mix_struct },
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(sound_flags, _sound_definition_dont_bother_with_lipsync_bit + 1)
{
	"fit to adpcm blocksize",
	"split long sound into permutations",
	"always spatialize#always play as 3d sound, even in first person",
	"never obstruct#disable occlusion/obstruction for this sound",
	"internal don't touch",
	"use huge sound transmission",
	"link count to owner unit",
	"pitch range is language",
	"don't use sound class speaker flag",
	"don't use lipsync data"
};

GLOBAL_TAG_ENUM(sound_compression_enum, NUMBER_OF_SOUND_COMPRESSION_TYPES)
{
	"none (big endian)",
	"xbox adpcm",
	"ima adpcm",
	"none (little endian)",
	"wma"
};

GLOBAL_TAG_ENUM(sound_encoding_enum, NUMBER_OF_SOUND_ENCODINGS)
{
	"mono",
	"stereo",
	"codec"
};

GLOBAL_TAG_ENUM(sound_sample_rate_enum, NUMBER_OF_SOUND_SAMPLE_RATES)
{
	"22kHz",
	"44kHz",
	"32kHz"
};

GLOBAL_TAG_ENUM(sound_output_effect_enum, k_number_of_sound_output_effects)
{
	"none",
	"output front speakers",
	"output rear speakers",
	"output center speakers"
};

GLOBAL_TAG_ENUM(sound_import_type_enum, k_number_of_sound_import_types)
{
	"unknown",
	"single-shot",
	"single-layer",
	"multi-layer"
};

GLOBAL_TAG_ENUM(sound_effects_directory_enum, k_number_of_sound_output_effects)
{
	"",
	"front_speakers",
	"rear_speakers",
	"center_speakers"
};

enum_definition sound_class_enum =
{
	NUMBER_OF_SOUND_CLASSES,
	sound_class_names
};

static TAG_DATA_DEFINITION(sound_samples, 1, 0, MAXIMUM_SOUND_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_sound_sample_data, NULL);

TAG_DATA_DEFINITION(sound_mouth_data, 0, 0, MAXIMUM_SOUND_MOUTH_DATA_SIZE, NULL, NULL);

TAG_DATA_DEFINITION(sound_lipsync_data, 0, 0, MAXIMUM_SOUND_LIPSYNC_DATA_SIZE, NULL, NULL);

static TAG_DATA_DEFINITION(generic_tag_data, 0, 0, MAX(MAXIMUM_SOUND_MOUTH_DATA_SIZE, MAXIMUM_SOUND_LIPSYNC_DATA_SIZE)*MAXIMUM_PITCH_RANGES_PER_SOUND*MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE, NULL, NULL);

static tag_field g_sound_permutation_chunk_fields_v1[] =
{
	{ _field_long_integer, "file offset*" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

static tag_field g_sound_permutation_chunk_fields_v2[] =
{
	{ _field_long_integer, "file offset*" },
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

static tag_field_set sound_permutation_chunk_block_field_sets[] =
{
	TAG_FIELD_SET(g_sound_permutation_chunk_fields_v1, 0, load_sound_permutation_chunk_v1, sizeof(s_sound_permutation_chunk_v1)),
	TAG_FIELD_SET(g_sound_permutation_chunk_fields_v2, 0, NULL, sizeof(s_sound_permutation_chunk))
};

TAG_BLOCK_WITH_FIELD_SETS(sound_permutation_chunk_block, "sound_permutation_chunk_block", MAXIMUM_CHUNKS_PER_PERMUTATION, sound_permutation_chunk_block_field_sets, NULL, NULL, sound_permutation_chunk_delete, NULL);

GLOBAL_TAG_BLOCK(sound_permutation_marker_block, MAXIMUM_MARKERS_PER_PERMUTATION, sizeof(s_sound_permutation_marker), NULL, NULL, NULL)
{
	{ _field_long_integer, "marker id*" },
	{ _field_string_id, "name^*" },
	{ _field_long_integer, "sample offset*" },
	FIELD_CUSTOM('mkpl'),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(sound_language_enum, k_language_count)
{
	"english",
	"japanese",
	"german",
	"french",
	"spanish",
	"italian",
	"korean",
	"chinese",
	"portuguese"
};

GLOBAL_TAG_BLOCK(sound_permutation_raw_info_block, 2*k_language_count, sizeof(s_sound_permutation_raw_info), sound_permutation_raw_info_postprocess, NULL, NULL)
{
	FIELD_CUSTOM('snpl'),
	{ _field_string_id, "skip fraction name" },
	{ _field_data, "", &sound_samples },
	{ _field_data, "", &sound_mouth_data },
	{ _field_data, "", &sound_lipsync_data },
	{ _field_block, "", &sound_permutation_marker_block },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_char_enum, "language*", &sound_language_enum },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

static tag_field sound_permutation_language_info_fields_v2[] =
{
	{ _field_block, "raw info block", &sound_permutation_raw_info_block },
	FIELD_TERMINATOR
};

static tag_field_set sound_definition_language_permutation_info_block_field_sets[] =
{
	TAG_FIELD_SET(sound_permutation_raw_info_block_fields, 0, load_sound_permutation_raw_info, sizeof(s_sound_permutation_raw_info)),
	TAG_FIELD_SET(sound_permutation_language_info_fields_v2, 0, NULL, sizeof(s_sound_definition_language_permutation_info))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_definition_language_permutation_info_block, "sound_definition_language_permutation_info_block", MAXIMUM_PITCH_RANGES_PER_SOUND*MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE*2, sound_definition_language_permutation_info_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(sound_permutation_dialogue_info_block, MAXIMUM_PITCH_RANGES_PER_SOUND*MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE, sizeof(s_sound_permutation_dialogue_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "mouth data offset" },
	{ _field_long_integer, "mouth data length" },
	{ _field_long_integer, "lipsync data offset" },
	{ _field_long_integer, "lipsync data length" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(sound_encoded_dialogue_section_block, 1, sizeof(s_sound_encoded_dialogue_section), NULL, NULL, NULL)
{
	{ _field_data, "encoded data", &generic_tag_data },
	{ _field_block, "sound dialogue info", &sound_permutation_dialogue_info_block },
	FIELD_TERMINATOR
};

static s_block_index_custom_search_definition sound_permutation_info_block_search_definition = { sound_permutation_info_block_search, sound_permutation_info_block_match };

GLOBAL_TAG_BLOCK(sound_permutations_block, MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE, sizeof(s_sound_permutation), sound_permutation_block_postprocess, NULL, NULL)
{
	FIELD_CUSTOM('snpl'),
	{ _field_string_id, "name*^#name of the file from which this sample was imported" },
	{ _field_custom, "Update skip fraction", sound_command_update_skip_fraction, 'edit' },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this permutation that are ignored (a different permutation is selected.)" },
	{ _field_custom, "Update gain", sound_command_update_permutation_gain, 'edit' },
	{ _field_real, "gain:dB#additional attenuation when played", NULL, '+dB+' },
	{ _field_long_integer, "" },
	{ _field_short_block_index_custom_search, "", &sound_permutation_info_block_search_definition },
	{ _field_short_integer, "" },
	{ _field_block, "", &sound_permutation_chunk_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(sound_pitch_range_block, MAXIMUM_PITCH_RANGES_PER_SOUND, sizeof(s_sound_pitch_range), sound_pitch_range_postprocess, sound_pitch_range_format, NULL)
{
	{ _field_string_id, "name*#the name of the imported pitch range directory" },
	FIELD_EXPLANATION("pitch control", "these settings control what pitches this set of samples represents. if there is only one pitch range, all three values are ignored."),
	{ _field_short_integer, "natural pitch:cents#the apparent pitch when these samples are played at their recorded pitch." },
	FIELD_PAD(2),
	{ _field_short_integer_bounds, "bend bounds:cents#the range of pitches that will be represented using this sample." },
	{ _field_short_integer_bounds, "", NULL, 'fn**' },
	FIELD_PAD(4),
	{ _field_block, "permutations*#permutations represent equivalent variations of this sound.", &sound_permutations_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_FLAGS(sound_override_location_flags, k_number_of_sound_override_location_bits)
{
	"override azimuth",
	"override 3d gain",
	"override speaker gain"
};

GLOBAL_TAG_STRUCT(sound_playback_parameters_struct, 'snpl', "", sizeof(s_sound_definition_playback_parameters))
{
	{ _field_custom, "Clear distances", sound_command_clear_distances, 'edit' },
	{ _field_custom, "Reset distances", sound_command_reset_distances, 'edit' },
	{ _field_real, "minimum distance:world units#the distance below which this sound no longer gets louder" },
	{ _field_real, "maximum distance:world units#the distance beyond which this sound is no longer audible" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this sound that will be ignored (0 means always play.)" },
	{ _field_real, "maximum bend per second:cents", NULL, 'cent' },
	FIELD_EXPLANATION("randomization", "these settings control random variation of volume and pitch.\n the second parameter gets clipped to the first."),
	{ _field_custom, "Update gain bounds", sound_command_update_gain_bounds, 'edit' },
	{ _field_real, "gain base:dB#sound's random gain will start here", NULL, '+dB+' },
	{ _field_real, "gain variance:dB#sound's gain will be randomly modulated within this range", NULL, '+dB+' },
	{ _field_short_integer_bounds, "random pitch bounds:cents#the sound's pitch will be modulated randomly within this range." },
	FIELD_EXPLANATION("directional sounds", "these settings allow sounds to be directional, fading as they turn away from the listener"),
	{ _field_angle, "inner cone angle:degrees#within the cone defined by this angle and the sound's direction, the sound plays with a gain of 1.0." },
	{ _field_angle, "outer cone angle:degrees#outside the cone defined by this angle and the sound's direction, the sound plays with a gain of OUTER CONE GAIN. (0 means the sound does not attenuate with direction.)" },
	{ _field_real, "outer cone gain:dB#the gain to use when the sound is directed away from the listener", NULL, '+dB+' },
	FIELD_EXPLANATION("SCRIPTED LOCATION OVERRIDE", "NOTE: this will only apply when the sound is started via script\nazimuth:\n    0 => front\n    90 => left\n    180 => back\n    270 => right\n"),
	{ _field_custom, "Update location", sound_command_update_location, 'edit' },
	{ _field_long_flags, "flags", &sound_override_location_flags },
	{ _field_angle, "azimuth" },
	{ _field_real, "positional gain:dB" },
	{ _field_real, "first person gain:dB" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(sound_scale_modifiers_struct, 'snsc', "", sizeof(s_sound_definition_scale_modifiers))
{
	FIELD_EXPLANATION("scale modifiers", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the values specified above. (0 values are ignored.)"),
	{ _field_real_bounds, "gain modifier:dB", NULL, '+dB+' },
	{ _field_short_integer_bounds, "pitch modifier:cents" },
	{ _field_real_fraction_bounds, "skip fraction modifier" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_promotion_rule_block, k_maximum_promotion_rules_per_sound, sizeof(s_sound_promotion_rule), NULL, NULL, NULL)
{
	{ _field_short_block_index, "pitch range^", &sound_pitch_range_block },
	{ _field_short_integer, "maximum playing count" },
	{ _field_real, "suppression time:seconds#time from when first permutation plays to when another sound from an equal or lower promotion can play" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_promotion_runtime_timer_block, k_maximum_promotion_rules_per_sound, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_extra_info_block, 1, sizeof(s_sound_definition_extra_info), NULL, NULL, sound_extra_info_delete)
{
	{ _field_block, "language permutation info", &sound_definition_language_permutation_info_block },
	{ _field_block, "encoded permutation section", &sound_encoded_dialogue_section_block },
	{ _field_struct, "geometry block info", &global_geometry_block_info_struct },
	FIELD_TERMINATOR
};

static tag_field sound_promotion_parameter_fields_v1[] =
{
	{ _field_tag_reference, "promotion sound", &global_sound_reference },
	{ _field_short_integer, "promotion count#when there are this many instances of the sound, promote to the new sound." },
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field sound_promotion_parameter_fields_v2[] =
{
	{ _field_block, "promotion rules", &sound_promotion_rule_block },
	{ _field_block, "", &sound_promotion_runtime_timer_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field_set sound_promotion_parameters_struct_block_field_sets[] =
{
	TAG_FIELD_SET(sound_promotion_parameter_fields_v1, 0, load_old_sound_promotion_parameters, sizeof(s_old_sound_promotion_parameters)),
	TAG_FIELD_SET(sound_promotion_parameter_fields_v2, 0, NULL, sizeof(s_sound_promotion_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_promotion_parameters_struct_block, "sound_promotion_parameters_struct", 1, sound_promotion_parameters_struct_block_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition sound_promotion_parameters_struct = { "sound_promotion_parameters_struct", 'snpr', "", &sound_promotion_parameters_struct_block };

static tag_field sound_definition_fields_v1[] =
{
	{ _field_long_flags, "flags", &sound_flags },
	{ _field_enum, "class", &sound_class_enum },
	{ _field_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_enum, "output effect", &sound_output_effect_enum },
	{ _field_enum, "import type*", &sound_import_type_enum },
	{ _field_struct, "playback", &sound_playback_parameters_struct },
	{ _field_struct, "scale", &sound_scale_modifiers_struct },
	FIELD_EXPLANATION("import properties", ""),
	{ _field_enum, "encoding*", &sound_encoding_enum },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_struct, "promotion", &sound_promotion_parameters_struct },
	FIELD_PAD(12),
	{ _field_block, "pitch ranges*#pitch ranges allow multiple samples to represent the same sound at different pitches", &sound_pitch_range_block },
	{ _field_block, "platform parameters", &sound_platform_sound_playback_block },
	{ _field_block, "", &sound_extra_info_block },
	FIELD_TERMINATOR
};

static tag_field sound_definition_fields_v2[] =
{
	{ _field_long_flags, "flags", &sound_flags },
	{ _field_char_enum, "class", &sound_class_enum },
	{ _field_char_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_char_enum, "", &sound_output_effect_enum },
	{ _field_char_enum, "import type*", &sound_import_type_enum },
	{ _field_struct, "playback", &sound_playback_parameters_struct },
	{ _field_struct, "scale", &sound_scale_modifiers_struct },
	FIELD_EXPLANATION("import properties", ""),
	FIELD_PAD(2),
	{ _field_char_enum, "encoding*", &sound_encoding_enum },
	{ _field_char_enum, "compression*", &sound_compression_enum },
	{ _field_struct, "promotion", &sound_promotion_parameters_struct },
	FIELD_PAD(12),
	{ _field_block, "pitch ranges*#pitch ranges allow multiple samples to represent the same sound at different pitches", &sound_pitch_range_block },
	{ _field_block, "platform parameters", &sound_platform_sound_playback_block },
	{ _field_block, "", &sound_extra_info_block },
	FIELD_TERMINATOR
};

/* a field set of another file */
#define TAG_FIELD_SET_COPY(field_set) \
	{ \
		(field_set).field_ptr, \
		(field_set).index, \
		(field_set).convert, \
		(field_set).unused, \
		(field_set).headerless_element_size, \
		(field_set).element_size, \
		(field_set).alignment_bits, \
		(field_set).parent_version, \
		(field_set).original_fields \
	}

static tag_field_set sound_definition_field_sets[] =
{
	TAG_FIELD_SET_COPY(old_sound_definition_field_set),
	TAG_FIELD_SET_COPY(large_sound_definition_field_sets[0]),
	TAG_FIELD_SET_COPY(large_sound_definition_field_sets[1]),
	TAG_FIELD_SET_COPY(large_sound_definition_field_sets[2]),
	TAG_FIELD_SET(sound_definition_fields_v1, 0, load_sound_definition_v1, sizeof(struct sound_definition_v1)),
	TAG_FIELD_SET(sound_definition_fields_v2, 0, NULL, sizeof(sound_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_block, "sound", 1, sound_definition_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_DEFINITION(sound, SOUND_DEFINITION_TAG, 4, FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_not_in_cache_file_bit), NONE, sound_definition_postprocess, NULL, sound_definition_postprocess_for_sync, 2, sound_block);

#include "sound/looping_sound_detail_definition.inl"
#include "sound/looping_sound_track_definition.inl"
#include "sound/looping_sound_definition.inl"

#endif

/* ---------- code */

static long sound_get_permutation_raw_sample_size(sound_definition *sound, s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 82, permutation);

	return permutation->sample_size;
}

#ifdef TAG_BUILD

static bool load_sound_globals_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 281, old_fields==sound_globals_fields_v1);
	match_assert(THIS_FILE, 282, new_fields==sound_globals_fields_v2);
	match_assert(THIS_FILE, 283, old_element_size==sizeof(s_sound_globals_definition_v1));
	match_assert(THIS_FILE, 284, new_element_size==sizeof(s_sound_globals_definition));

	s_sound_globals_definition_v1 *old_definition = (s_sound_globals_definition_v1 *)old_elements;
	s_sound_globals_definition *new_definition = (s_sound_globals_definition *)new_elements;

	reassign_tag_reference_and_memory(&new_definition->sound_classes_reference, &old_definition->sound_classes_reference);
	reassign_tag_reference_and_memory(&new_definition->sound_effect_collection_reference, &old_definition->sound_effect_collection_reference);
	tag_reference_set(&new_definition->sound_mix_reference, SOUND_MIX_DEFINITION_TAG, "sound\\sound_mix");

	return true;
}

static void handle_missing_sound_mix(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *p_replacement_tag_index)
{
	match_assert(THIS_FILE, 311, p_replacement_tag_index);

	tag_iterator sound_mix_iterator;

	tag_iterator_new(&sound_mix_iterator, SOUND_MIX_DEFINITION_TAG);
	*p_replacement_tag_index = tag_iterator_next(&sound_mix_iterator);

	if (*p_replacement_tag_index == NONE)
	{
		*p_replacement_tag_index = tag_new(SOUND_MIX_DEFINITION_TAG, "");

		if (*p_replacement_tag_index != NONE)
		{
			s_sound_mix_configuration_definition *sound_mix = (s_sound_mix_configuration_definition *)tag_get(SOUND_MIX_DEFINITION_TAG, *p_replacement_tag_index);

			sound_mix->first_person_mix.left_side_mix.left_stereo_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->first_person_mix.left_side_mix.right_stereo_mix = convert_real_to_decibels_direct(-3.0f);
			sound_mix->first_person_mix.middle_mix.left_stereo_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->first_person_mix.middle_mix.right_stereo_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->first_person_mix.right_side_mix.left_stereo_mix = convert_real_to_decibels_direct(-3.0f);
			sound_mix->first_person_mix.right_side_mix.right_stereo_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->surround_sound_mix.first_person_mix.front_surround_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->surround_sound_mix.first_person_mix.rear_surround_mix = convert_real_to_decibels_direct(-64.0f);
			sound_mix->surround_sound_mix.ambient_mix.front_surround_mix = convert_real_to_decibels_direct(0.0f);
			sound_mix->surround_sound_mix.ambient_mix.rear_surround_mix = convert_real_to_decibels_direct(-6.0f);
		}
	}
}

static real tag_convert_to_decibels_from_gain(real gain)
{
	real pinned_gain = PIN(gain, 0.0f, 1.0f);
	real decibels = k_maximum_sound_gain_db.to_real();

	if (gain > 0.0f)
	{
		decibels = log10(pinned_gain) * 20.0f;
		decibels = PIN(decibels, k_minimum_sound_gain_db.to_real(), k_maximum_sound_gain_db.to_real());
	}

	return decibels;
}

static real tag_convert_to_gain_from_decibels(real decibels)
{
	return decibels <= k_minimum_sound_gain_db.to_real() ? 0.0f : power_10(decibels / 20.0f);
}

/* The value is a gain still: convert_gain_and_pitch_fields makes decibels of it. */
real_decibel tag_convert_to_real_decibel(real gain)
{
	real_decibel legacy_gain_db;

	legacy_gain_db.db = gain;

	return legacy_gain_db;
}

static real tag_convert_to_cents_from_pitch(real pitch)
{
	return log(pitch == 0.0f ? 1.0f : pitch) * (k_cents_per_octave / k_ln2_gain);
}

void sound_byte_swap_samples(short compression, void *samples, long size)
{
	switch (compression)
	{
		case _sound_compression_none_be:
		{
			byte_swap_memory(samples, size / 2, _2byte);
			break;
		}
		case _sound_compression_xbox_adpcm:
		case _sound_compression_none_le:
		case _sound_compression_wma:
		{
			break;
		}
		default:
		{
			match_halt(THIS_FILE, 529);
			break;
		}
	}
}

static void byte_swap_sound_sample_data(s_sound_permutation_raw_info *raw_info, void *samples, long size)
{
	sound_byte_swap_samples(raw_info->compression, samples, size);
}

static bool load_sound_permutation_chunk_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 582, old_element_size==sizeof(s_sound_permutation_chunk_v1));
	match_assert(THIS_FILE, 583, old_count==1);
	match_assert(THIS_FILE, 585, new_element_size==sizeof(s_sound_permutation_chunk));
	match_assert(THIS_FILE, 586, new_count==1);

	s_sound_permutation_chunk_v1 const *old_chunk = (s_sound_permutation_chunk_v1 const *)old_elements;
	s_sound_permutation_chunk *new_chunk = (s_sound_permutation_chunk *)new_elements;

	new_chunk->set_flags(old_chunk->flags);
	new_chunk->set_sample_size(old_chunk->sample_size);
	new_chunk->file_offset = old_chunk->file_offset;
	new_chunk->cache_block_index = NONE;

	return true;
}

static tag_block *sound_permutation_info_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *language_permutation_infos = NULL;
	sound_definition *sound = sound_definition_get(tag_index);

	if (sound->extra_infos.count > 0)
	{
		language_permutation_infos = &sound_definition_get_extra_info(sound)->language_permutation_infos;
	}

	return language_permutation_infos;
}

static bool sound_permutation_info_block_match(tag_field const *field, tag_block_definition const *block_definition)
{
	return block_definition == &sound_definition_language_permutation_info_block;
}

static long sound_get_bytes_from_samples(e_sound_encoding encoding, e_sound_compression compression, unsigned long sample_count)
{
	long byte_count = 0;

	switch (compression)
	{
		case _sound_compression_none_be:
		case _sound_compression_none_le:
		{
			byte_count = sample_count * (encoding == _sound_encoding_stereo ? 2 : 1) * sizeof(short);
			break;
		}
		case _sound_compression_xbox_adpcm:
		{
			byte_count = sample_count / 64 * (encoding == _sound_encoding_stereo ? 2 * 36 : 36);
			break;
		}
	}

	return byte_count;
}

/* The names of the permutations' first language say how often they are skipped: "never" removes one. */
static bool sound_pitch_range_postprocess_skip_fractions(long sound_definition_index, s_sound_pitch_range *range)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);

	if (sound->extra_infos.count > 0)
	{
		s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);

		if (extra_info->language_permutation_infos.count > 0)
		{
			s_sound_dialogue_constants_definition const *dialogue_constants = NULL;
			s_game_globals const *game_globals = scenario_try_and_get_game_globals();
			c_static_flags<MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE> unused_permutations;

			if (game_globals != NULL)
			{
				s_sound_globals_definition const *sound_globals = game_globals->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->sound_globals, 0, s_sound_globals_definition) : NULL;

				if (sound_globals != NULL && sound_globals->sound_combat_dialogue_constants_reference.index != NONE)
				{
					dialogue_constants = (s_sound_dialogue_constants_definition const *)tag_get(SOUND_DIALOGUE_CONSTANTS_DEFINITION_TAG, sound_globals->sound_combat_dialogue_constants_reference.index);
				}
			}

			unused_permutations.clear();

			for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
				s_sound_definition_language_permutation_info const *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);

				if (permutation_info->raw_infos.count > 0)
				{
					string_id skip_fraction_name = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, 0, s_sound_permutation_raw_info)->skip_fraction_name;

					if (skip_fraction_name == _string_id_never || (skip_fraction_name == _string_id_empty_string && permutation->skip_fraction >= 1.0f))
					{
						unused_permutations.set(permutation_index, true);
					}
					else if (dialogue_constants != NULL)
					{
						switch (skip_fraction_name)
						{
							case _string_id_almost_never:
							{
								permutation->skip_fraction = dialogue_constants->almost_never;
								break;
							}
							case _string_id_rarely:
							{
								permutation->skip_fraction = dialogue_constants->rarely;
								break;
							}
							case _string_id_somewhat:
							{
								permutation->skip_fraction = dialogue_constants->somewhat;
								break;
							}
							case _string_id_often:
							{
								permutation->skip_fraction = dialogue_constants->often;
								break;
							}
							case _string_id_always:
							{
								permutation->skip_fraction = 0.0f;
								break;
							}
							case _string_id_secret:
							{
								permutation->skip_fraction = 1.0f;
								break;
							}
						}
					}
				}
			}

			tag_block_delete_elements(&range->permutations, unused_permutations.get_bits_direct());
		}
	}

	return range->permutations.count > 0;
}

/* Copies the sample of another permutation, or without one the first language of the permutation itself, for a language that has none. */
/* Looks for a sample of every language of the game, gives the current one a copy when it has none, and the permutations the time of the longest. */
static bool sound_pitch_range_postprocess_languages(long sound_definition_index, s_sound_pitch_range *range)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	bool success = true;

	if (sound_class_get_default(sound->class_index)->is_multilingual())
	{
		s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);
		e_language current_language = runtime_platform_get_language();
		c_static_flags<MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE> remap_permutations;
		c_static_array<c_static_flags<MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE>, k_language_count> available_permutations;

		remap_permutations.clear();
		csmemset(&available_permutations, 0, sizeof(available_permutations));

		for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
		{
			s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
			s_sound_definition_language_permutation_info const *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);
			c_flags<e_language, unsigned long, k_language_count> unused_languages;

			unused_languages.set_all();
			permutation->language_neutral_milliseconds = 0;

			for (long raw_info_index = 0; raw_info_index < permutation_info->raw_infos.count; raw_info_index++)
			{
				s_sound_permutation_raw_info const *raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, raw_info_index, s_sound_permutation_raw_info);
				long language_time_milliseconds = (long)sound_pitch_range_get_default_sample_time(sound, range, raw_info->samples.size);

				if (language_time_milliseconds > UNSIGNED_SHORT_MAX)
				{
					error(_error_category_localization, _error_silent, "sound '%s' permutation %s:%s for %s is longer than 65.5 seconds (%.2f seconds), clamping to 65.5 seconds",
						tag_get_name(sound_definition_index), string_id_get_string_const(range->name), string_id_get_string_const(permutation->import_name), get_language_display_name(raw_info->language), language_time_milliseconds * 0.001f);
					language_time_milliseconds = UNSIGNED_SHORT_MAX;
				}

				permutation->language_neutral_milliseconds = (unsigned short)MAX(permutation->language_neutral_milliseconds, language_time_milliseconds);
				unused_languages.set(raw_info->language, false);
				c_static_flags<MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE> &permutations = available_permutations[raw_info->language];

				permutations.set(permutation_index, true);
			}

			if (unused_languages.get_unsafe())
			{
				remap_permutations.set(permutation_index, true);
			}
		}

		for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
		{
			if (remap_permutations.test(permutation_index))
			{
				s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
				long original_milliseconds = permutation->language_neutral_milliseconds;

				for (e_language language = k_first_language; language < k_language_count; language = (e_language)(language + 1))
				{
					if (!available_permutations[language].test(permutation_index))
					{
						long best_permutation_index = NONE;
						long best_time_difference = LONG_MAX;
						long best_milliseconds = 0;

						for (long other_permutation_index = 0; other_permutation_index < range->permutations.count; other_permutation_index++)
						{
							if (available_permutations[language].test(other_permutation_index))
							{
								s_sound_permutation const *other_permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, other_permutation_index, s_sound_permutation);
								long milliseconds = sound_permutation_get_language_milliseconds(sound_definition_index, range, other_permutation, (e_language)language);

								if (milliseconds > 0)
								{
									long time_difference = abs(original_milliseconds - milliseconds);

									if (time_difference < best_time_difference)
									{
										best_permutation_index = other_permutation_index;
										best_time_difference = time_difference;
										best_milliseconds = milliseconds;
									}
								}
							}
						}

						permutation->language_neutral_milliseconds = (unsigned short)MAX(permutation->language_neutral_milliseconds, best_milliseconds);

						if (language == current_language)
						{
							s_sound_definition_extra_info *current_extra_info = TAG_BLOCK_GET_ELEMENT(&sound->extra_infos, 0, s_sound_definition_extra_info);
							s_sound_definition_language_permutation_info *permutation_info = TAG_BLOCK_GET_ELEMENT(&current_extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);
							long new_raw_info_index = tag_block_add_element(&permutation_info->raw_infos);

							if (new_raw_info_index != NONE)
							{
								s_sound_permutation_raw_info *new_raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, new_raw_info_index, s_sound_permutation_raw_info);
								long source_permutation_index = best_permutation_index != NONE ? best_permutation_index : permutation_index;
								e_language source_language = best_permutation_index != NONE ? language : k_language_default;

								match_assert(THIS_FILE, 1246, language!=k_language_default);

								s_sound_permutation const *source_permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, source_permutation_index, s_sound_permutation);
								s_sound_definition_language_permutation_info const *source_permutation_info = TAG_BLOCK_GET_ELEMENT(&current_extra_info->language_permutation_infos, source_permutation->permutation_info_index, s_sound_definition_language_permutation_info);
								long best_raw_info_index = sound_find_language_raw_info(&source_permutation_info->raw_infos, source_language);

								match_assert(THIS_FILE, 1252, best_raw_info_index!=NONE);

								s_sound_permutation_raw_info const *best_raw_info = TAG_BLOCK_GET_ELEMENT(&source_permutation_info->raw_infos, best_raw_info_index, s_sound_permutation_raw_info);

								duplicate_recursive_tag_block(&source_permutation_info->raw_infos, best_raw_info_index, &permutation_info->raw_infos, new_raw_info_index);

								/* data that is not in memory is not copied: the new one reads that of the old one */
								if (best_raw_info->samples.address == NULL)
								{
									new_raw_info->samples = best_raw_info->samples;
								}

								if (best_raw_info->lipsync_data.address == NULL)
								{
									new_raw_info->lipsync_data = best_raw_info->lipsync_data;
								}

								if (best_raw_info->mouth_data.address == NULL)
								{
									new_raw_info->mouth_data = best_raw_info->mouth_data;
								}

								new_raw_info->language = language;

								match_assert(THIS_FILE, 1279, new_raw_info->samples.size>0);
							}
							else
							{
								success = false;
							}
						}
					}
				}
			}
		}

		s_sound_definition_extra_info const *current_extra_info = TAG_BLOCK_GET_ELEMENT(&sound->extra_infos, 0, s_sound_definition_extra_info);

		for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
		{
			s_sound_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
			s_sound_definition_language_permutation_info *permutation_info = TAG_BLOCK_GET_ELEMENT(&current_extra_info->language_permutation_infos, permutation->permutation_info_index, s_sound_definition_language_permutation_info);

			for (long raw_info_index = 0; raw_info_index < permutation_info->raw_infos.count; raw_info_index++)
			{
				s_sound_permutation_raw_info const *raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, raw_info_index, s_sound_permutation_raw_info);
				long language_time_milliseconds = (long)sound_pitch_range_get_default_sample_time(sound, range, raw_info->samples.size);

				language_time_milliseconds = CEILING(language_time_milliseconds, UNSIGNED_SHORT_MAX);

				match_assert(THIS_FILE, 1305, language_time_milliseconds<=permutation->language_neutral_milliseconds);
			}

			s_sound_permutation_raw_info const *default_raw_info = sound_definition_get_permutation_raw_info(sound_definition_index, permutation->permutation_info_index, k_language_default);
			c_static_flags<2 * k_language_count> orphaned_raw_info;

			orphaned_raw_info.set_all();

			long current_raw_info_index = sound_find_language_raw_info(&permutation_info->raw_infos, current_language);

			if (current_raw_info_index != NONE)
			{
				s_sound_permutation_raw_info *current_raw_info = TAG_BLOCK_GET_ELEMENT(&permutation_info->raw_infos, current_raw_info_index, s_sound_permutation_raw_info);

				if (current_raw_info != default_raw_info)
				{
					current_raw_info->skip_fraction_name = default_raw_info->skip_fraction_name;
				}

				orphaned_raw_info.set(current_raw_info_index, false);
				tag_block_delete_elements(&permutation_info->raw_infos, orphaned_raw_info.get_bits_direct());
			}
			else
			{
				success = false;
			}
		}
	}

	return success;
}

s_sound_permutation_raw_info *sound_definition_get_current_permutation_raw_info(long sound_definition_index, long permutation_info_index)
{
	return sound_definition_get_permutation_raw_info(sound_definition_index, permutation_info_index, runtime_platform_get_language());
}

static bool sound_permutation_chunk_write_to_cache_file(void *user_data, void *samples, long sample_size, s_sound_permutation_chunk *chunk)
{
	if (dynamic_cache_file_is_open())
	{
		if (dynamic_cache_file_add_resource(samples, cache_file_round_up_read_size(sample_size), &chunk->file_offset))
		{
			chunk->set_flag(_sound_chunk_address_valid_bit, true);
		}
	}

	return !dynamic_cache_file_is_open() || chunk->test_flag(_sound_chunk_address_valid_bit);
}

/* Writes the samples and the dialogue of a sound into the cache of the tag files. */
static bool sound_definition_postprocess_for_sync(long sound_definition_index, c_tag_file_cache_writer *tag_file_cache)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	bool success;

	for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
	{
		s_sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

		if (sound_pitch_range_postprocess_languages(sound_definition_index, range))
		{
			for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
				s_sound_permutation_raw_info const *raw_info = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index);

				if (sound_permutation_postprocess(sound_definition_index, permutation))
				{
					long sample_offset = 0;
					byte const *samples = (byte const *)tag_data_get_pointer(&raw_info->samples, 0, raw_info->samples.size);

					for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
					{
						s_sound_permutation_chunk *chunk = TAG_BLOCK_GET_ELEMENT(&permutation->chunks, chunk_index, s_sound_permutation_chunk);

						sound_cache_sound_new(sound_definition_index, chunk, NULL, NULL);

						if (IN_RANGE(sample_offset, 0, raw_info->samples.size) && IN_RANGE(sample_offset + chunk->get_sample_size(), 0, raw_info->samples.size))
						{
							bool written = tag_file_cache->write(1, samples + sample_offset, chunk->get_sample_size(), &chunk->file_offset);

							match_assert(THIS_FILE, 1450, chunk->file_offset==tag_file_cache->round_up_read_size(chunk->file_offset));

							chunk->cache_block_index = NONE;

							if (!written)
							{
								success = false;
								goto done;
							}

							chunk->set_flag(_sound_chunk_address_valid_bit, written);
							sample_offset += chunk->get_sample_size();
						}
						else
						{
							error(_error_silent, "### WARNING not enough samples for sound permutation");

							success = false;
							goto done;
						}
					}
				}
				else
				{
					error(_error_category_sound, _error_silent, "### WARNING sound '%s' permutation %s:%s failed to postprocess correctly", tag_get_name(sound_definition_index), string_id_get_string_const(range->name), string_id_get_string_const(permutation->import_name));

					success = false;
					goto done;
				}
			}
		}
		else
		{
			error(_error_category_sound, _error_silent, "### WARNING sound '%s' range %s failed to postprocess correctly", tag_get_name(sound_definition_index), string_id_get_string_const(range->name));

			success = false;
			goto done;
		}
	}

	success = true;

	if (sound_definition_postprocess_dialogue(sound_definition_index))
	{
		if (sound->extra_infos.count)
		{
			s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);

			success &= geometry_section_prepare_for_cache(sound_definition_index, extra_info, sizeof(*extra_info), &extra_info->encoded_dialogue_section, &extra_info->block_info, 1, tag_file_cache);
		}
	}
	else
	{
		success = false;
	}

	if (success)
	{
		SET_BIT(sound->flags, _sound_definition_cache_data_stripped_bit, true);
	}

done:
	return success;
}

static bool sound_permutation_postprocess(long sound_definition_index, s_sound_permutation *permutation)
{
	sound_definition const *sound = sound_definition_get(sound_definition_index);
	bool success = true;

	permutation->skip_fraction = PIN(permutation->skip_fraction, 0.0f, 1.0f);
	permutation->gain_db = pin_gain_db(permutation->gain_db);

	if (permutation->chunks.count == 0)
	{
		s_sound_permutation_raw_info const *raw_info = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index);
		long part_index = 0;
		long previous_byte_offset = 0;

		/* the markers cut the samples into parts between which a looping sound can change */
		while (part_index < raw_info->markers.count + 1)
		{
			long part_size;

			if (part_index < raw_info->markers.count)
			{
				part_size = sound_get_bytes_from_samples(sound->encoding, sound->compression, TAG_BLOCK_GET_ELEMENT(&raw_info->markers, part_index, s_sound_permutation_marker)->sample_offset);
			}
			else
			{
				part_size = raw_info->samples.size;
			}

			part_size -= previous_byte_offset;

			if (part_size > 0)
			{
				long chunk_count = sound->encoding == _sound_encoding_codec || part_size <= k_maximum_sound_chunk_size ? 1 : (part_size + (k_minimum_sound_chunk_size - 1)) / k_minimum_sound_chunk_size - 1;
				long chunk_size = part_size <= k_maximum_sound_chunk_size ? k_maximum_sound_chunk_size : k_minimum_sound_chunk_size;
				long first_chunk_index = permutation->chunks.count;

				if (!tag_block_resize(&permutation->chunks, first_chunk_index + chunk_count))
				{
					success = false;
					break;
				}

				for (long chunk_index = 0; chunk_index < chunk_count; chunk_index++)
				{
					s_sound_permutation_chunk *chunk = TAG_BLOCK_GET_ELEMENT(&permutation->chunks, first_chunk_index + chunk_index, s_sound_permutation_chunk);

					chunk->set_sample_size(chunk_index != chunk_count - 1 ? chunk_size : part_size - chunk_index * chunk_size);
					chunk->set_flags(0);
					chunk->file_offset = raw_info->samples.stream_position + previous_byte_offset + chunk_index * chunk_size;
					chunk->cache_block_index = NONE;
				}

				if (part_index < raw_info->markers.count)
				{
					TAG_BLOCK_GET_ELEMENT(&permutation->chunks, first_chunk_index + chunk_count - 1, s_sound_permutation_chunk)->set_flag(_sound_chunk_can_transition_bit, true);
				}
			}

			previous_byte_offset += part_size;
			part_index++;
		}
	}

	return success;
}

/* Puts the mouth data and the lipsync data of all permutations into one section, which the geometry cache loads. */
static bool sound_definition_postprocess_dialogue(long sound_definition_index)
{
	bool success = false;
	sound_definition *sound = sound_definition_get(sound_definition_index);

	if (sound_class_get_default(sound->class_index)->is_speech())
	{
		s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);

		if (extra_info->language_permutation_infos.count <= 0)
		{
			return true;
		}

		if (tag_block_resize(&extra_info->encoded_dialogue_section, 1))
		{
			s_sound_encoded_dialogue_section *dialogue_section = TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);
			long mouth_data_size = 0;
			long lipsync_data_size = 0;

			for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
			{
				s_sound_pitch_range const *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

				for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
				{
					s_sound_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
					s_sound_permutation_raw_info const *raw_info = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index);

					mouth_data_size += raw_info->mouth_data.size;
					lipsync_data_size += align_up(raw_info->lipsync_data.size, 2);
				}
			}

			if (tag_block_resize(&dialogue_section->permutation_dialogue_info, extra_info->language_permutation_infos.count) && tag_data_resize(&dialogue_section->encoded_data, mouth_data_size + lipsync_data_size))
			{
				long lipsync_data_offset = 0;
				long mouth_data_offset = lipsync_data_size;

				for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
				{
					s_sound_pitch_range const *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

					for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
					{
						s_sound_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
						s_sound_permutation_raw_info *raw_info = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index);
						s_sound_permutation_dialogue_info *dialogue_info = TAG_BLOCK_GET_ELEMENT(&dialogue_section->permutation_dialogue_info, permutation->permutation_info_index, s_sound_permutation_dialogue_info);
						long mouth_size = raw_info->mouth_data.size;

						csmemcpy(tag_data_get_pointer(&dialogue_section->encoded_data, mouth_data_offset, mouth_size), tag_data_get_pointer(&raw_info->mouth_data, 0, mouth_size), mouth_size);
						dialogue_info->mouth_data_offset = mouth_data_offset;
						dialogue_info->mouth_data_size = mouth_size;
						mouth_data_offset += mouth_size;

						long lipsync_size = raw_info->lipsync_data.size;

						csmemcpy(tag_data_get_pointer(&dialogue_section->encoded_data, lipsync_data_offset, lipsync_size), tag_data_get_pointer(&raw_info->lipsync_data, 0, lipsync_size), lipsync_size);
						dialogue_info->lipsync_data_offset = lipsync_data_offset;
						dialogue_info->lipsync_data_size = lipsync_size;
						lipsync_data_offset += align_up(lipsync_size, 2);

						tag_data_resize(&raw_info->lipsync_data, 0);
						tag_data_resize(&raw_info->mouth_data, 0);
					}
				}

				success = true;
			}
		}

		geometry_block_info_initialize(&extra_info->block_info);
		success &= geometry_section_build_block_info(sound_definition_index, &extra_info->encoded_dialogue_section, &extra_info->block_info);
	}
	else if (TEST_BIT(sound->flags, _sound_definition_cache_data_stripped_bit) && sound->extra_infos.count > 0)
	{
		s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);

		tag_block_delete_all_elements(&extra_info->language_permutation_infos);
		success = geometry_section_verify_block_info(sound_definition_index, &extra_info->encoded_dialogue_section, &extra_info->block_info);
	}

	if (!success)
	{
		tag_block_delete_all_elements(&sound->extra_infos);
		return true;
	}

	return success;
}

static bool sound_definition_postprocess(long sound_definition_index, bool for_editing)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	bool success = true;

	if (for_editing)
	{
		SET_BIT(sound->flags, _sound_definition_cache_data_stripped_bit, false);
	}

	success &= sound_playback_parameters_postprocess(sound_definition_index, &sound->playback, for_editing);
	success &= sound_scale_modifiers_postprocess(sound_definition_index, &sound->scale, for_editing);

	if (!for_editing)
	{
		if (global_scenario_type_try_and_get() == _scenario_type_main_menu && !sound_class_get(sound->class_index)->keep_in_main_menu())
		{
			tag_suppress_load_errors(sound_definition_index);

			return false;
		}

		long average_play_milliseconds[MAXIMUM_PITCH_RANGES_PER_SOUND];

		if (sound->class_index < 0 || sound->class_index >= NUMBER_OF_SOUND_CLASSES || !sound_class_names[sound->class_index][0])
		{
			error(_error_category_sound, _error_silent, "### ERROR %s: sound has invalid class.", tag_get_name(sound_definition_index));
			success = false;
		}

		/* the longer way from one pitch to the other takes as long as before */
		if (sound->scale.pitch_bounds.lower_bound != sound->scale.pitch_bounds.upper_bound)
		{
			sound->playback.maximum_bend /= abs(sound->scale.pitch_bounds.lower_bound - sound->scale.pitch_bounds.upper_bound);
		}

		sound->maximum_play_milliseconds = 0;
		sound_definition_postprocess_runtime_bend_bounds(sound_definition_index);

		for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
		{
			s_sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

			if (!sound_pitch_range_postprocess_languages(sound_definition_index, range))
			{
				error(_error_category_sound, _error_silent, "### WARNING sound '%s' pitch range %s failed to postprocess correctly", tag_get_name(sound_definition_index), string_id_get_string_const(range->name));
				success = false;
			}			else
			{
				if (sound_pitch_range_postprocess_skip_fractions(sound_definition_index, range))
				{
					range->internal_runtime_permutation_flags = NONE;

					if (sound_class_get_default(sound->class_index)->is_deterministic())
					{
						range->set_first_deterministic_flag_index(sound, NONE);
					}
					else
					{
						range->internal_runtime_last_permutation_index = NONE;
						range->internal_runtime_discarded_permutation_index = NONE;
					}

					real total_play_milliseconds = 0.0f;

					for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
					{
						s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);
						long chunk_index;

						if (!TEST_BIT(sound->flags, _sound_definition_cache_data_stripped_bit))
						{
							if (sound_permutation_postprocess(sound_definition_index, permutation))
							{
								match_assert(THIS_FILE, 1718, permutation->chunks.count>0);

								for (chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
								{
									s_sound_permutation_chunk *chunk = TAG_BLOCK_GET_ELEMENT(&permutation->chunks, chunk_index, s_sound_permutation_chunk);

									sound_cache_sound_new(sound_definition_index, chunk, dynamic_cache_file_is_open() ? sound_permutation_chunk_write_to_cache_file : NULL, NULL);
								}

								permutation->sample_size = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index)->samples.size;
							}
							else
							{
								error(_error_category_sound, _error_silent, "### WARNING sound '%s' permutation %s:%s failed to postprocess correctly", tag_get_name(sound_definition_index), string_id_get_string_const(range->name), string_id_get_string_const(permutation->import_name));
								success = false;
							}
						}
						else
						{
							permutation->sample_size = 0;

							for (chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
							{
								s_sound_permutation_chunk *chunk = TAG_BLOCK_GET_ELEMENT(&permutation->chunks, chunk_index, s_sound_permutation_chunk);

								sound_cache_sound_new(sound_definition_index, chunk, NULL, NULL);
								permutation->sample_size += chunk->get_sample_size();
							}
						}

						long sample_size = permutation->sample_size;
						real play_milliseconds = sound_pitch_range_get_default_sample_time(sound, range, sample_size);

						total_play_milliseconds += play_milliseconds;
						sound->maximum_play_milliseconds = (long)MAX((real)sound->maximum_play_milliseconds, play_milliseconds);
						permutation->gain_db = pin_gain_db(permutation->gain_db);
					}

					average_play_milliseconds[range_index] = real_to_long_chop(total_play_milliseconds / MAX(range->permutations.count, 1));
				}
				else
				{
					success = false;
				}
			}

		}

		if (sound->promotion.rules.count > 0)
		{
			tag_block_resize(&sound->promotion.runtime_timers, sound->promotion.rules.count);

			unsigned long referenced_pitch_range_flags = 0;

			for (long rule_index = 0; rule_index < sound->promotion.rules.count; rule_index++)
			{
				s_sound_promotion_rule *rule = TAG_BLOCK_GET_ELEMENT(&sound->promotion.rules, rule_index, s_sound_promotion_rule);

				if (rule_index < sound->promotion.rules.count - 1)
				{
					if (rule->maximum_playing_count == 0)
					{
						error(_error_category_sound, _error_silent, "### WARNING sound '%s' promotion rule %d has a maximum play count of 0, will suppress later promotion rules", tag_get_name(sound_definition_index), rule_index);
					}
				}
				else if (rule->maximum_playing_count != 0)
				{
					error(_error_category_sound, _error_silent, "### WARNING sound '%s' last promotion rule %d has a maximum play count of %d, resetting to 0", tag_get_name(sound_definition_index), rule_index, rule->maximum_playing_count);
					rule->maximum_playing_count = 0;
				}

				if (rule->pitch_range_index != NONE && IN_RANGE(rule->pitch_range_index, 0, sound->pitch_ranges.count - 1))
				{
					SET_BIT(referenced_pitch_range_flags, rule->pitch_range_index, true);

					long average_milliseconds = average_play_milliseconds[rule->pitch_range_index];

					rule->impulse_promotion_time = average_milliseconds;
					rule->promotion_rollover_time = (long)(average_milliseconds * MAX(0.0f, rule->maximum_playing_count - 0.25f));
				}
				else
				{
					error(_error_category_sound, _error_silent, "### WARNING sound '%s' promotion rule %d does not reference any pitch range", tag_get_name(sound_definition_index), rule_index);
					rule->pitch_range_index = NONE;
					rule->impulse_promotion_time = 0;
				}

				*TAG_BLOCK_GET_ELEMENT(&sound->promotion.runtime_timers, rule_index, long) = 0;
			}

			if (referenced_pitch_range_flags != MASK(sound->pitch_ranges.count))
			{
				error(_error_category_sound, _error_silent, "### WARNING sound '%s' promotion rules do not reference all pitch ranges", tag_get_name(sound_definition_index));
			}
		}

		sound->promotion.runtime_active_promotion_index = NONE;
		sound->promotion.runtime_last_promotion_time = 0;
		sound->promotion.runtime_suppression_timeout = 0;

		if (sound->platform_parameters.count > 0)
		{
			s_sound_definition_custom_playback_definition *platform_playback = TAG_BLOCK_GET_ELEMENT(&sound->platform_parameters, 0, s_sound_definition_custom_playback_definition);

			if (platform_playback && platform_playback->playback.sound_effect.count > 0)
			{
				platform_sound_effect_postprocess(TAG_BLOCK_GET_ELEMENT(&platform_playback->playback.sound_effect, 0, s_platform_sound_effect_playback));
			}
		}

		sound_definition_postprocess_dialogue(sound_definition_index);
	}
	else
	{
		success &= tag_block_resize(&sound->extra_infos, 1);

		for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
		{
			s_sound_pitch_range const *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

			for (long permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				s_sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, s_sound_permutation);

				permutation->sample_size = sound_definition_get_current_permutation_raw_info(sound_definition_index, permutation->permutation_info_index)->samples.size;
			}
		}

		if (TEST_BIT(sound->compression, 9))
		{
			sound->compression = _sound_compression_none_le;
		}
	}

	return success;
}

static bool sound_playback_parameters_postprocess(long sound_definition_index, s_sound_definition_playback_parameters *playback, bool for_editing)
{
	if (!for_editing)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (IN_RANGE(sound->class_index, 0, NUMBER_OF_SOUND_CLASSES - 1))
		{
			SET_BIT(sound->flags, _sound_definition_use_class_minimum_distance_bit, playback->minimum_distance <= 0.0f);
			SET_BIT(sound->flags, _sound_definition_use_class_maximum_distance_bit, playback->maximum_distance <= 0.0f);
		}

		playback->maximum_bend = MAX(playback->maximum_bend, 0.0f);
		playback->inner_cone_angle = PIN(playback->inner_cone_angle, 0.0f, _pi);
		playback->outer_cone_angle = PIN(playback->outer_cone_angle, 0.0f, _pi);
		playback->outer_cone_gain_db = pin_gain_db(playback->outer_cone_gain_db);

		if (playback->outer_cone_angle == 0.0f || fabs(playback->outer_cone_gain_db.to_real()) < k_real_epsilon)
		{
			playback->inner_cone_angle = _pi;
			playback->outer_cone_angle = _pi;
			playback->outer_cone_gain_db = k_unity_sound_gain_db;
			SET_BIT(sound->flags, _sound_definition_no_directional_attenuation_bit, true);
		}

		playback->override_location.positional_gain_db = pin_gain_db(playback->override_location.positional_gain_db);
		playback->override_location.first_person_gain_db = pin_gain_db(playback->override_location.first_person_gain_db);
		sound_validate_gain_bounds(sound_definition_index, playback);
	}

	return true;
}

static void sound_definition_postprocess_runtime_bend_bounds(long sound_definition_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	long lower_bound_neighbor[MAXIMUM_PITCH_RANGES_PER_SOUND];
	long upper_bound_neighbor[MAXIMUM_PITCH_RANGES_PER_SOUND];

	csmemset(lower_bound_neighbor, NONE, sizeof(lower_bound_neighbor));
	csmemset(upper_bound_neighbor, NONE, sizeof(upper_bound_neighbor));

	for (long range_index0 = 0; range_index0 < sound->pitch_ranges.count; range_index0++)
	{
		s_sound_pitch_range const *range0 = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index0, s_sound_pitch_range);

		for (long range_index1 = range_index0 + 1; range_index1 < sound->pitch_ranges.count; range_index1++)
		{
			s_sound_pitch_range const *range1 = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index1, s_sound_pitch_range);

			if (range0->bend.upper_bound != range1->bend.lower_bound && IN_RANGE(range1->bend.lower_bound, range0->bend.lower_bound, range0->bend.upper_bound))
			{
				if (upper_bound_neighbor[range_index0] != NONE || lower_bound_neighbor[range_index1] != NONE)
				{
					error(_error_category_sound, _error_silent, "### WARNING: SOUND '%s': more than two pitch ranges overlap the same pitch", tag_get_name(sound_definition_index));
				}

				upper_bound_neighbor[range_index0] = range_index1;
				lower_bound_neighbor[range_index1] = range_index0;
			}

			if (range1->bend.upper_bound != range0->bend.lower_bound && IN_RANGE(range0->bend.lower_bound, range1->bend.lower_bound, range1->bend.upper_bound))
			{
				if (upper_bound_neighbor[range_index1] != NONE || lower_bound_neighbor[range_index0] != NONE)
				{
					error(_error_category_sound, _error_silent, "### WARNING: SOUND '%s': more than two pitch ranges overlap the same pitch", tag_get_name(sound_definition_index));
				}

				upper_bound_neighbor[range_index1] = range_index0;
				lower_bound_neighbor[range_index0] = range_index1;
			}
		}
	}

	for (long range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
	{
		s_sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, range_index, s_sound_pitch_range);

		if (lower_bound_neighbor[range_index] != NONE)
		{
			range->runtime_bend.lower_bound = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, lower_bound_neighbor[range_index], s_sound_pitch_range)->bend.upper_bound;
			SET_BIT(sound->flags, _sound_definition_overlapping_pitch_ranges_bit, true);
		}
		else
		{
			range->runtime_bend.lower_bound = range->bend.lower_bound;
		}

		if (upper_bound_neighbor[range_index] != NONE)
		{
			range->runtime_bend.upper_bound = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, upper_bound_neighbor[range_index], s_sound_pitch_range)->bend.lower_bound;
			SET_BIT(sound->flags, _sound_definition_overlapping_pitch_ranges_bit, true);
		}
		else
		{
			range->runtime_bend.upper_bound = range->bend.upper_bound;
		}
	}
}

static void sound_scale_modifier_postprocess(s_sound_parameter_range *scale_modifier)
{
	match_assert(THIS_FILE, 2013, scale_modifier);

	scale_modifier->lower_bound = MAX(scale_modifier->lower_bound, 0.0f);
	scale_modifier->upper_bound = MAX(scale_modifier->upper_bound, 0.0f);

	if (scale_modifier->lower_bound == 0.0f && scale_modifier->upper_bound == 0.0f)
	{
		scale_modifier->lower_bound = scale_modifier->upper_bound = 1.0f;
	}
}

static bool sound_scale_modifiers_postprocess(long sound_definition_index, s_sound_definition_scale_modifiers *scale, bool for_editing)
{
	if (!for_editing)
	{
		sound_scale_modifier_postprocess(&scale->skip_fraction_bounds);
		scale->gain_bounds.lower_bound_db = pin_gain_db(scale->gain_bounds.lower_bound_db);
		scale->gain_bounds.upper_bound_db = pin_gain_db(scale->gain_bounds.upper_bound_db);
	}

	return true;
}

static bool sound_permutation_names_out_of_order(void const *element0, void const *element1, void const *data)
{
	s_sound_permutation const *permutation0 = (s_sound_permutation const *)element0;
	s_sound_permutation const *permutation1 = (s_sound_permutation const *)element1;
	string_id lhs_permutation_name = permutation0->import_name;
	string_id rhs_permutation_name = permutation1->import_name;

	if (lhs_permutation_name == _string_id_invalid)
	{
		lhs_permutation_name = _string_id_empty_string;
	}

	if (rhs_permutation_name == _string_id_invalid)
	{
		rhs_permutation_name = _string_id_empty_string;
	}

	return csstricmp(string_id_get_string_const(lhs_permutation_name), string_id_get_string_const(rhs_permutation_name)) > 0;
}

static bool sound_pitch_range_postprocess(long tag_index, s_sound_pitch_range *range, bool for_editing)
{
	if (!for_editing)
	{
		real lower_bound = MIN(range->bend.lower_bound, range->bend.upper_bound);
		short upper_bound = MAX(range->bend.lower_bound, range->bend.upper_bound);

		range->bend.lower_bound = (short)lower_bound;
		range->bend.upper_bound = upper_bound;
	}

	if (range->permutations.count)
	{
		qsort_elements(tag_block_get_element(&range->permutations, 0), range->permutations.count, sizeof(s_sound_permutation), sound_permutation_names_out_of_order, NULL);
	}

	return true;
}

static bool sound_permutation_block_postprocess(long tag_index, s_sound_permutation *permutation, bool for_editing)
{
	for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
	{
		TAG_BLOCK_GET_ELEMENT(&permutation->chunks, chunk_index, s_sound_permutation_chunk)->cache_block_index = NONE;
	}

	return true;
}

static char *sound_pitch_range_format(long tag_index, tag_block *block, long pitch_range_index, char *string, long string_size)
{
	s_sound_pitch_range const *range = TAG_BLOCK_GET_ELEMENT(block, pitch_range_index, s_sound_pitch_range);

	if (block->count == 1)
	{
		csstrnzcpy(string, "always played", string_size);
	}
	else
	{
		csnzprintf(string, string_size, "%s:%.2f to %.2f", string_id_get_string_const(range->name), range->bend.lower_bound, range->bend.upper_bound);
	}

	return string;
}

static void sound_permutation_chunk_delete(tag_block *block, long chunk_index)
{
	sound_cache_sound_delete(TAG_BLOCK_GET_ELEMENT(block, chunk_index, s_sound_permutation_chunk));
}

static bool sound_permutation_raw_info_postprocess(long tag_index, s_sound_permutation_raw_info *raw_info, bool for_editing)
{
	if (for_editing && raw_info->samples.address && raw_info->samples.size)
	{
		if (TEST_BIT(raw_info->compression, 9))
		{
			raw_info->compression = _sound_compression_none_le;
		}
	}

	return true;
}

static void sound_extra_info_delete(tag_block *block, long extra_info_index)
{
	s_sound_definition_extra_info *extra_info = TAG_BLOCK_GET_ELEMENT(block, extra_info_index, s_sound_definition_extra_info);

	if (extra_info->block_info.runtime_section_data_valid)
	{
		geometry_cache_block_delete(&extra_info->block_info);
	}
}

static long sound_command_clear_distances(long tag_index)
{
	sound_definition *sound = sound_definition_get(tag_index);

	sound->playback.minimum_distance = 0.0f;
	sound->playback.maximum_distance = 0.0f;

	return _tag_edit_command_changed_tag;
}

static long sound_command_reset_distances(long tag_index)
{
	sound_definition *sound = sound_definition_get(tag_index);
	long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));

	if (globals_index != NONE)
	{
		s_game_globals *globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
		s_sound_globals_definition const *sound_globals = globals->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&globals->sound_globals, 0, s_sound_globals_definition) : NULL;
		long sound_classes_index = sound_globals ? tag_load(sound_globals->sound_classes_reference.group_tag, sound_globals->sound_classes_reference.name, FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit)) : NONE;

		if (sound_classes_index != NONE)
		{
			s_sound_classes_definition const *sound_classes = (s_sound_classes_definition const *)tag_get(SOUND_CLASS_GROUP_TAG, sound_classes_index);
			sound_class_definition const *class_definition = TAG_BLOCK_GET_ELEMENT(&sound_classes->sound_classes, sound->class_index, sound_class_definition);

			sound->playback.minimum_distance = class_definition->minimum_distance;
			sound->playback.maximum_distance = class_definition->maximum_distance;
			tag_unload(sound_classes_index);
		}
		else
		{
			sound_class_definition const *class_definition = sound_class_get_default(sound->class_index);

			sound->playback.minimum_distance = class_definition->minimum_distance;
			sound->playback.maximum_distance = class_definition->maximum_distance;
		}

		tag_unload(globals_index);
	}

	return _tag_edit_command_changed_tag;
}

static long sound_command_update_gain_bounds(long tag_index)
{
	long result = _tag_edit_command_done;

	if (remote_command_connected())
	{
		sound_definition const *sound = sound_definition_get(tag_index);

		remote_sound_set_tag_parameter(tag_index, _sound_definition_update_gain, NONE, NONE, sound->playback.gain_base_db.to_real(), sound->playback.gain_attenuation_range_db.to_real(), 0.0f);
	}
	else
	{
		result = _tag_edit_command_not_connected;
	}

	return result;
}

static long sound_command_update_skip_fraction(long tag_index, __int64 offset)
{
	long result = _tag_edit_command_done;

	if (remote_command_connected())
	{
		s_tag_block_offset_result permutation_result;

		if (tag_find_block_from_offset(tag_index, offset, &permutation_result) && permutation_result.block && IN_RANGE(permutation_result.element_index, 0, permutation_result.block->count - 1) && permutation_result.block->definition == &sound_permutations_block)
		{
			s_tag_block_offset_result pitch_range_result;

			if (tag_find_block_from_offset(tag_index, permutation_result.block_offset, &pitch_range_result) && pitch_range_result.block && IN_RANGE(pitch_range_result.element_index, 0, pitch_range_result.block->count - 1) && pitch_range_result.block->definition == &sound_pitch_range_block)
			{
				remote_sound_set_tag_parameter(tag_index, _sound_definition_update_permutation_skip_fraction, pitch_range_result.element_index, permutation_result.element_index, TAG_BLOCK_GET_ELEMENT(permutation_result.block, permutation_result.element_index, s_sound_permutation)->skip_fraction, 0.0f, 0.0f);
			}
		}
	}
	else
	{
		result = _tag_edit_command_not_connected;
	}

	return result;
}

static long sound_command_update_permutation_gain(long tag_index, __int64 offset)
{
	long result = _tag_edit_command_done;

	if (remote_command_connected())
	{
		s_tag_block_offset_result permutation_result;

		if (tag_find_block_from_offset(tag_index, offset, &permutation_result) && permutation_result.block && IN_RANGE(permutation_result.element_index, 0, permutation_result.block->count - 1) && permutation_result.block->definition == &sound_permutations_block)
		{
			s_tag_block_offset_result pitch_range_result;

			if (tag_find_block_from_offset(tag_index, permutation_result.block_offset, &pitch_range_result) && pitch_range_result.block && IN_RANGE(pitch_range_result.element_index, 0, pitch_range_result.block->count - 1) && pitch_range_result.block->definition == &sound_pitch_range_block)
			{
				remote_sound_set_tag_parameter(tag_index, _sound_definition_update_permutation_gain, pitch_range_result.element_index, permutation_result.element_index, TAG_BLOCK_GET_ELEMENT(permutation_result.block, permutation_result.element_index, s_sound_permutation)->gain_db.to_real(), 0.0f, 0.0f);
			}
		}
	}
	else
	{
		result = _tag_edit_command_not_connected;
	}

	return result;
}

static long sound_command_update_location(long tag_index)
{
	long result = _tag_edit_command_done;

	if (remote_command_connected())
	{
		sound_definition const *sound = sound_definition_get(tag_index);

		remote_sound_set_tag_parameter(tag_index, _sound_definition_update_override_location, sound->playback.override_location.override_flags.get_unsafe(), NONE, sound->playback.override_location.azimuth, sound->playback.override_location.positional_gain_db.to_real(), sound->playback.override_location.first_person_gain_db.to_real());
	}
	else
	{
		result = _tag_edit_command_not_connected;
	}

	return result;
}

static bool looping_sound_track_postprocess(long tag_index, looping_sound_track *track, bool for_editing)
{
	if (!for_editing)
	{
		track->gain_db = pin_gain_db(track->gain_db);
		track->fade_in_duration = MAX(0.0f, track->fade_in_duration);
		track->fade_out_duration = MAX(0.0f, track->fade_out_duration);
		track->alternate_crossfade_duration = MAX(0.0f, track->alternate_crossfade_duration);
	}

	return true;
}

static bool looping_sound_detail_postprocess(long tag_index, looping_sound_detail *detail, bool for_editing)
{
	if (!for_editing)
	{
		detail->gain_db = pin_gain_db(detail->gain_db);
		detail->period_lower_bound = MAX(0.0f, detail->period_lower_bound);
		detail->period_upper_bound = MAX(0.0f, detail->period_upper_bound);

		if (detail->theta_lower_bound == 0.0f && detail->theta_upper_bound == 0.0f)
		{
			detail->theta_lower_bound = -_pi;
			detail->theta_upper_bound = _pi;
		}

		if (detail->phi_lower_bound == 0.0f && detail->phi_upper_bound == 0.0f)
		{
			detail->phi_lower_bound = -0.5f * _pi;
			detail->phi_upper_bound = 0.5f * _pi;
		}

		detail->distance_lower_bound = MAX(0.0f, detail->distance_lower_bound);
		detail->distance_upper_bound = MAX(0.0f, detail->distance_upper_bound);
	}

	return true;
}

static void update_looping_sound_minimum_distance(tag_reference const *sound, real *minimum_distance)
{
	if (sound->index != NONE)
	{
		*minimum_distance = MIN(sound_definition_get_minimum_distance(sound->index), *minimum_distance);
	}
}

static void update_looping_sound_maximum_distance(tag_reference const *sound, real *maximum_distance)
{
	if (sound->index != NONE)
	{
		*maximum_distance = MAX(sound_definition_get_maximum_distance(sound->index), *maximum_distance);
	}
}

/* Whether two sounds that play at the same time last equally long. */
static bool looping_sound_components_synchronized(long looping_sound_definition_index, tag_reference const *primary_component, tag_reference const *secondary_component)
{
	bool synchronized = true;

	match_assert(THIS_FILE, 2538, primary_component);
	match_assert(THIS_FILE, 2539, secondary_component);

	if (primary_component->index != secondary_component->index)
	{
		if (primary_component->index != NONE && secondary_component->index != NONE)
		{
			sound_definition const *primary_sound = sound_definition_get(primary_component->index);
			sound_definition const *secondary_sound = sound_definition_get(secondary_component->index);

			if (primary_sound->pitch_ranges.count == secondary_sound->pitch_ranges.count)
			{
				long pitch_range_count = primary_sound->pitch_ranges.count;

				for (long range_index = 0; range_index < pitch_range_count; range_index++)
				{
					s_sound_pitch_range const *primary_range = TAG_BLOCK_GET_ELEMENT(&primary_sound->pitch_ranges, range_index, s_sound_pitch_range);
					s_sound_pitch_range const *secondary_range = TAG_BLOCK_GET_ELEMENT(&secondary_sound->pitch_ranges, range_index, s_sound_pitch_range);

					if (primary_sound->pitch_ranges.count != 1
						&& (primary_range->natural_pitch != secondary_range->natural_pitch
							|| primary_range->bend.lower_bound != secondary_range->bend.lower_bound
							|| primary_range->bend.upper_bound != secondary_range->bend.upper_bound))
					{
						error(_error_category_sound, _error_silent, "### WARNING looping sound '%s' components pitch ranges '%s:%s' and '%s:%s' will not play at the same pitch",
							tag_get_name(looping_sound_definition_index), primary_component->name, string_id_get_string_const(primary_range->name), secondary_component->name, string_id_get_string_const(secondary_range->name));
						synchronized = false;
					}
					else
					{
						long permutation_count = primary_range->permutations.count;

						if (permutation_count == secondary_range->permutations.count)
						{
							for (long permutation_index = 0; permutation_index < permutation_count; permutation_index++)
							{
								s_sound_permutation const *primary_permutation = TAG_BLOCK_GET_ELEMENT(&primary_range->permutations, permutation_index, s_sound_permutation);
								s_sound_permutation const *secondary_permutation = TAG_BLOCK_GET_ELEMENT(&secondary_range->permutations, permutation_index, s_sound_permutation);
								long primary_sample_size = sound_get_permutation_raw_sample_size((sound_definition *)primary_sound, primary_permutation);
								long secondary_sample_size = sound_get_permutation_raw_sample_size((sound_definition *)secondary_sound, secondary_permutation);

								if (primary_sample_size != secondary_sample_size)
								{
									error(_error_category_sound, _error_silent, "### WARNING looping sound '%s' components '%s' and '%s' permutations '%s:%s' and '%s:%s' have different sample lengths (%d vs %d)",
										tag_get_name(looping_sound_definition_index), primary_component->name, secondary_component->name, string_id_get_string_const(primary_range->name), string_id_get_string_const(primary_permutation->import_name),
										string_id_get_string_const(secondary_range->name), string_id_get_string_const(secondary_permutation->import_name), primary_sample_size, secondary_sample_size);
									synchronized = false;
								}

								if (primary_permutation->skip_fraction != secondary_permutation->skip_fraction)
								{
									error(_error_category_sound, _error_silent, "### WARNING looping sound '%s' components permutations '%s:%s:%s' and '%s:%s:%s' have different skip fractions (%f vs %f)",
										tag_get_name(looping_sound_definition_index), primary_component->name, string_id_get_string_const(primary_range->name), string_id_get_string_const(primary_permutation->import_name),
										secondary_component->name, string_id_get_string_const(secondary_range->name), string_id_get_string_const(secondary_permutation->import_name), primary_permutation->skip_fraction, secondary_permutation->skip_fraction);
									synchronized = false;
								}
							}
						}
						else
						{
							error(_error_category_sound, _error_silent, "### WARNING looping sound '%s' components pitch ranges '%s:%s' and '%s:%s' have different permutation counts (%d vs %d)",
								tag_get_name(looping_sound_definition_index), primary_component->name, string_id_get_string_const(primary_range->name), secondary_component->name, string_id_get_string_const(secondary_range->name), permutation_count, secondary_range->permutations.count);
							synchronized = false;
						}
					}
				}
			}
			else
			{
				error(_error_category_sound, _error_silent, "### WARNING looping sound '%s' components '%s' and '%s' do not have the same number of pitch ranges (%d vs %d)",
					tag_get_name(looping_sound_definition_index), primary_component->name, secondary_component->name, primary_sound->pitch_ranges.count, secondary_sound->pitch_ranges.count);
				synchronized = false;
			}
		}
		else
		{
			synchronized = false;
		}
	}

	return synchronized;
}

static bool looping_sound_definition_postprocess(long looping_sound_definition_index, bool for_editing)
{
	looping_sound_definition *sound = looping_sound_definition_get(looping_sound_definition_index);
	long first_surround_track_index = NONE;
	long master_track_index = NONE;
	bool master_track_found = false;

	for (long track_index = 0; track_index < sound->tracks.count; track_index++)
	{
		looping_sound_track const *track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, track_index, looping_sound_track);

		if (looping_sound_track_is_surround(track))
		{
			if (first_surround_track_index == NONE)
			{
				first_surround_track_index = track_index;
			}

			if (TEST_BIT(track->flags, _track_use_as_surround_master_control_bit))
			{
				master_track_found = true;

				if (master_track_index == NONE)
				{
					master_track_index = track_index;
				}
				else
				{
					error(_error_category_sound, _error_silent, "### ERROR '%s': looping_sound has multiple master surround sound tracks, defaulting to use track %d as master", tag_get_name(looping_sound_definition_index), master_track_index);
				}
			}
		}
	}

	if (!master_track_found && first_surround_track_index != NONE)
	{
		looping_sound_track *first_surround_track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, first_surround_track_index, looping_sound_track);

		SET_BIT(first_surround_track->flags, _track_use_as_surround_master_control_bit, true);
		master_track_index = first_surround_track_index;
	}

	if (TEST_BIT(sound->flags, _looping_sound_synchronize_tracks_bit))
	{
		bool synchronized = true;
		looping_sound_track const *first_track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, 0, looping_sound_track);

		for (long track_index = 1; track_index < sound->tracks.count; track_index++)
		{
			looping_sound_track const *track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, track_index, looping_sound_track);

			synchronized = looping_sound_components_synchronized(looping_sound_definition_index, &first_track->start_sound, &track->start_sound) && synchronized;
			synchronized = looping_sound_components_synchronized(looping_sound_definition_index, &first_track->loop_sound, &track->loop_sound) && synchronized;
			synchronized = looping_sound_components_synchronized(looping_sound_definition_index, &first_track->stop_sound, &track->stop_sound) && synchronized;
			synchronized = looping_sound_components_synchronized(looping_sound_definition_index, &first_track->alternate_loop_sound, &track->alternate_loop_sound) && synchronized;
			synchronized = looping_sound_components_synchronized(looping_sound_definition_index, &first_track->alternate_stop_sound, &track->alternate_stop_sound) && synchronized;
		}

		if (!synchronized)
		{
			error(_error_category_sound, _error_silent, "### WARNING looping_sound %s will go out of sync", tag_get_name(looping_sound_definition_index));
		}
	}

	if (!for_editing)
	{
		sound->runtime_maximum_distance = 0.001f;
		sound->runtime_minimum_distance = k_real_max;

		for (long track_index = 0; track_index < sound->tracks.count; track_index++)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, track_index, looping_sound_track);

			update_looping_sound_maximum_distance(&track->start_sound, &sound->runtime_maximum_distance);
			update_looping_sound_maximum_distance(&track->loop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_maximum_distance(&track->stop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_maximum_distance(&track->alternate_loop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_maximum_distance(&track->alternate_stop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_minimum_distance(&track->loop_sound, &sound->runtime_minimum_distance);
			update_looping_sound_minimum_distance(&track->alternate_loop_sound, &sound->runtime_minimum_distance);

			/* all surround tracks play like the master */
			if (master_track_index != NONE && track_index != master_track_index && looping_sound_track_is_surround(track))
			{
				looping_sound_track const *master_track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, master_track_index, looping_sound_track);

				track->flags = master_track->flags & ~FLAG(_track_use_as_surround_master_control_bit);
				track->gain_db = master_track->gain_db;
				track->fade_in_duration = master_track->fade_in_duration;
				track->fade_out_duration = master_track->fade_out_duration;
				track->alternate_crossfade_duration = master_track->alternate_crossfade_duration;
			}
		}

		for (short detail_index = 0; detail_index < sound->details.count; detail_index++)
		{
			looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&sound->details, detail_index, looping_sound_detail);

			update_looping_sound_minimum_distance(&detail->sound, &sound->runtime_minimum_distance);
			update_looping_sound_maximum_distance(&detail->sound, &sound->runtime_maximum_distance);

			if (fabs(detail->period_lower_bound) < k_real_epsilon && fabs(detail->period_upper_bound) < k_real_epsilon && detail->sound.index != NONE)
			{
				real period = sound_definition_get(detail->sound.index)->maximum_play_milliseconds * 0.001f;

				error(_error_category_sound, _error_silent, "### WARNING: looping sound '%s' detail '%s' has a period bound of [0.0, 0.0], resetting to [%.2f, %.2f]", tag_get_name(looping_sound_definition_index), string_id_get_string_const(detail->name), period, period);
				detail->period_lower_bound = period;
				detail->period_upper_bound = period;
			}
		}

		sound->runtime_minimum_distance = MIN(sound->runtime_minimum_distance, sound->runtime_maximum_distance);
	}

	return true;
}

static bool load_sound_permutation_raw_info(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 2731, version==0);
	match_assert(THIS_FILE, 2732, old_element_size==sizeof(s_sound_permutation_raw_info));
	match_assert(THIS_FILE, 2733, old_count==1);
	match_assert(THIS_FILE, 2735, new_element_size==sizeof(s_sound_definition_language_permutation_info));
	match_assert(THIS_FILE, 2736, new_count==1);

	s_sound_permutation_raw_info const *old_raw_info = (s_sound_permutation_raw_info const *)old_elements;
	s_sound_definition_language_permutation_info *new_permutation_info = (s_sound_definition_language_permutation_info *)new_elements;

	if (tag_block_resize(&new_permutation_info->raw_infos, 1))
	{
		*TAG_BLOCK_GET_ELEMENT(&new_permutation_info->raw_infos, 0, s_sound_permutation_raw_info) = *old_raw_info;

		return true;
	}

	return false;
}

static bool load_old_sound_promotion_parameters(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 2762, version==0);
	match_assert(THIS_FILE, 2763, old_element_size==sizeof(s_old_sound_promotion_parameters));
	match_assert(THIS_FILE, 2764, old_count==1);
	match_assert(THIS_FILE, 2766, new_element_size==sizeof(s_sound_promotion_parameters));
	match_assert(THIS_FILE, 2767, new_count==1);

	destroy_tag_reference(&((s_old_sound_promotion_parameters *)old_elements)->promotion_sound);

	return true;
}

static bool load_sound_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 2786, old_element_size==sizeof(sound_definition_v1));
	match_assert(THIS_FILE, 2787, old_count==1);
	match_assert(THIS_FILE, 2789, new_element_size==sizeof(sound_definition));
	match_assert(THIS_FILE, 2790, new_count==1);

	sound_definition_v1 *old_definition = (sound_definition_v1 *)old_elements;
	sound_definition *new_definition = (sound_definition *)new_elements;

	new_definition->flags = old_definition->flags;
	new_definition->class_index = (char)old_definition->class_index;
	new_definition->sample_rate = (e_sound_sample_rate)old_definition->sample_rate;
	new_definition->import_type = (char)old_definition->import_type;
	new_definition->playback = old_definition->playback;
	new_definition->scale = old_definition->scale;
	new_definition->encoding = (e_sound_encoding)old_definition->encoding;
	new_definition->compression = (e_sound_compression)old_definition->compression;
	new_definition->promotion = old_definition->promotion;
	tag_block_move(&new_definition->pitch_ranges, &old_definition->pitch_ranges);
	tag_block_move(&new_definition->platform_parameters, &old_definition->platform_parameters);
	tag_block_move(&new_definition->extra_infos, &old_definition->extra_infos);

	return true;
}

void clamp_decibel_fields(long tag_index, tag_field const *fields, void *element_address, long element_size)
{
	match_assert(THIS_FILE, 2830, fields);
	match_assert(THIS_FILE, 2831, element_address);

	tag_field_scan_state decibel_field_state;

	tag_field_scan_state_new(&decibel_field_state, fields, element_address);
	tag_field_scan_state_add_field_type(&decibel_field_state, _field_real);
	tag_field_scan_state_add_field_type(&decibel_field_state, _field_real_bounds);
	tag_field_scan_state_add_field_type(&decibel_field_state, _field_block);

	while (tag_field_scan(&decibel_field_state))
	{
		match_assert(THIS_FILE, 2840, IN_RANGE(decibel_field_state.base_address_offset, 0, element_size-tag_field_size(decibel_field_state.field)));

		if (decibel_field_state.field->id == DECIBEL_FIELD_ID)
		{
			switch (decibel_field_state.field->type)
			{
				case _field_real:
				{
					real value = tag_field_get_real(decibel_field_state.field, decibel_field_state.address, 0);

					if (value > 0.0f)
					{
						error(_error_category_tags, _error_silent, "clamping dB value '%s' in tag %s.%s to 0 dB (from %.2f dB)", decibel_field_state.field->name, tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name, value);
						tag_field_set_real(decibel_field_state.field, decibel_field_state.address, 0, 0.0f);
					}
					break;
				}
				case _field_real_bounds:
				{
					real lower_bound = tag_field_get_real(decibel_field_state.field, decibel_field_state.address, 0);
					real upper_bound = tag_field_get_real(decibel_field_state.field, decibel_field_state.address, 1);

					if (lower_bound > k_maximum_sound_gain_db.to_real() || upper_bound > k_maximum_sound_gain_db.to_real())
					{
						error(_error_category_tags, _error_silent, "clamping dB range '%s' in tag %s.%s to [%.2f, %.2f] dB (from [%.2f, %.2f] dB)", decibel_field_state.field->name, tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name,
							CEILING(lower_bound, k_maximum_sound_gain_db.to_real()), CEILING(upper_bound, k_maximum_sound_gain_db.to_real()), lower_bound, upper_bound);
						tag_field_set_real(decibel_field_state.field, decibel_field_state.address, 0, CEILING(lower_bound, k_maximum_sound_gain_db.to_real()));
						tag_field_set_real(decibel_field_state.field, decibel_field_state.address, 1, CEILING(upper_bound, k_maximum_sound_gain_db.to_real()));
					}
					break;
				}
				case _field_block:
				{
					tag_block *block = (tag_block *)decibel_field_state.address;

					for (long element_index = 0; element_index < block->count; element_index++)
					{
						void *element = tag_block_get_element(block, element_index);

						clamp_decibel_fields(tag_index, block->definition->current_field_set->field_ptr, element, block->definition->current_field_set->element_size);
					}
					break;
				}
			}
		}
	}
}

/* load procedure for groups whose fields only got other units */
bool load_gain_and_pitch_fields(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 2919, old_count==1);
	match_assert(THIS_FILE, 2920, new_count==1);
	match_assert(THIS_FILE, 2921, old_count==new_count);
	match_assert(THIS_FILE, 2922, old_element_size==new_element_size);

	csmemcpy(new_elements, old_elements, new_element_size);

	return convert_gain_and_pitch_fields(new_fields, new_elements, new_element_size);
}

/* For files from before the fields of gains and pitches had decibels and cents: looks for the ids of these fields, in the blocks too. */
bool convert_gain_and_pitch_fields(tag_field const *fields, void *element, long element_size)
{
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, element);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		if (state.field->type == _field_block)
		{
			tag_block *block = (tag_block *)state.address;

			for (long element_index = 0; element_index < block->count; element_index++)
			{
				convert_gain_and_pitch_fields(block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index), block->definition->current_field_set->element_size);
			}
		}
		else if (state.field->id == DECIBEL_FIELD_ID)
		{
			match_assert(THIS_FILE, 2952, state.field->definition!=&gain_decibel_definition);

			switch (state.field->type)
			{
				case _field_real_bounds:
				{
					real value = tag_field_get_real(state.field, state.address, 1);

					tag_field_set_real(state.field, state.address, 1, tag_convert_to_decibels_from_gain(value));
				}
				case _field_real:
				{
					real value = tag_field_get_real(state.field, state.address, 0);

					tag_field_set_real(state.field, state.address, 0, tag_convert_to_decibels_from_gain(value));
					break;
				}
				default:
				{
					match_halt(THIS_FILE, 2970);
					break;
				}
			}
		}
		else if (state.field->id == CENT_FIELD_ID)
		{
			match_assert(THIS_FILE, 2975, state.field->definition!=&pitch_cent_definition);

			switch (state.field->type)
			{
				case _field_real_bounds:
				{
					real value = tag_field_get_real(state.field, state.address, 1);

					tag_field_set_real(state.field, state.address, 1, tag_convert_to_cents_from_pitch(value));
				}
				case _field_real:
				{
					real value = tag_field_get_real(state.field, state.address, 0);

					tag_field_set_real(state.field, state.address, 0, tag_convert_to_cents_from_pitch(value));
					break;
				}
				default:
				{
					match_halt(THIS_FILE, 2993);
					break;
				}
			}
		}
	}

	return true;
}

bool convert_pitch_fields(tag_field const *fields, void *element, long element_size)
{
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, element);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		if (state.field->type == _field_block)
		{
			tag_block *block = (tag_block *)state.address;

			for (long element_index = 0; element_index < block->count; element_index++)
			{
				convert_gain_and_pitch_fields(block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index), block->definition->current_field_set->element_size);
			}
		}
		else if (state.field->id == CENT_FIELD_ID)
		{
			match_assert(THIS_FILE, 3025, state.field->definition!=&pitch_cent_definition);

			switch (state.field->type)
			{
				case _field_real_bounds:
				{
					real value = tag_field_get_real(state.field, state.address, 1);

					tag_field_set_real(state.field, state.address, 1, tag_convert_to_cents_from_pitch(value));
				}
				case _field_real:
				{
					real value = tag_field_get_real(state.field, state.address, 0);

					tag_field_set_real(state.field, state.address, 0, tag_convert_to_cents_from_pitch(value));
					break;
				}
				default:
				{
					match_halt(THIS_FILE, 3043);
					break;
				}
			}
		}
	}

	return true;
}

s_sound_permutation_raw_info *sound_definition_try_and_get_permutation_raw_info(long sound_definition_index, long permutation_info_index, e_language language)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);
	s_sound_definition_language_permutation_info const *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation_info_index, s_sound_definition_language_permutation_info);

	return sound_class_get_default(sound->class_index)->is_multilingual() ?
		sound_try_and_get_language_raw_info(&permutation_info->raw_infos, language) :
		sound_try_and_get_language_raw_info(&permutation_info->raw_infos, k_language_default);
}

s_sound_permutation_raw_info *sound_definition_get_permutation_raw_info(long sound_definition_index, long permutation_info_index, e_language language)
{
	s_sound_permutation_raw_info *raw_info = sound_definition_try_and_get_permutation_raw_info(sound_definition_index, permutation_info_index, language);

	match_assert(THIS_FILE, 3082, raw_info);

	return raw_info;
}

long sound_definition_add_permutation_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 3090, sound);

	s_sound_definition_extra_info *extra_info = sound_definition_get_extra_info(sound);
	long new_permutation_info_index = tag_block_add_element(&extra_info->language_permutation_infos);

	if (new_permutation_info_index != NONE)
	{
		long new_raw_info_index = tag_block_add_element(&TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, new_permutation_info_index, s_sound_definition_language_permutation_info)->raw_infos);

		match_assert(THIS_FILE, 3098, new_raw_info_index!=NONE);
	}

	return new_permutation_info_index;
}

s_sound_permutation_raw_info *sound_definition_get_default_permutation_raw_info(sound_definition *sound, long permutation_info_index)
{
	match_assert(THIS_FILE, 3108, sound);

	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);
	s_sound_definition_language_permutation_info const *permutation_info = TAG_BLOCK_GET_ELEMENT(&extra_info->language_permutation_infos, permutation_info_index, s_sound_definition_language_permutation_info);
	s_sound_permutation_raw_info *raw_info = sound_try_and_get_language_raw_info(&permutation_info->raw_infos, k_language_default);

	match_assert(THIS_FILE, 3112, raw_info);

	return raw_info;
}

static long sound_permutation_get_language_milliseconds(long sound_definition_index, s_sound_pitch_range *range, s_sound_permutation const *permutation, e_language language)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_permutation_raw_info const *raw_info = sound_definition_try_and_get_permutation_raw_info(sound_definition_index, permutation->permutation_info_index, language);

	return (long)(raw_info != NULL ? sound_pitch_range_get_default_sample_time(sound, range, raw_info->samples.size) : 0.0f);
}

static long sound_find_language_raw_info(tag_block const *raw_infos, e_language language)
{
	long result = NONE;

	for (long raw_info_index = 0; raw_info_index < raw_infos->count; raw_info_index++)
	{
		s_sound_permutation_raw_info const *raw_info = TAG_BLOCK_GET_ELEMENT(raw_infos, raw_info_index, s_sound_permutation_raw_info);

		if (raw_info->language == language)
		{
			result = raw_info_index;
			break;
		}
	}

	return result;
}

static s_sound_permutation_raw_info *sound_try_and_get_language_raw_info(tag_block const *raw_infos, e_language language)
{
	s_sound_permutation_raw_info *raw_info = NULL;
	long raw_info_index = sound_find_language_raw_info(raw_infos, language);

	if (raw_info_index != NONE)
	{
		raw_info = TAG_BLOCK_GET_ELEMENT(raw_infos, raw_info_index, s_sound_permutation_raw_info);
	}

	return raw_info;
}

void s_sound_pitch_range::set_first_deterministic_flag_index(sound_definition *owning_sound, long new_first_deterministic_flag_index)
{
	match_assert(THIS_FILE, 3155, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	if (sound_is_deterministic)
	{
		internal_first_flag_index = (unsigned short)(new_first_deterministic_flag_index == NONE ? UNSIGNED_SHORT_MAX : new_first_deterministic_flag_index);
	}
}

#endif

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
	match_assert(THIS_FILE, 3222, IN_RANGE(compression, 0, NUMBER_OF_SOUND_COMPRESSION_TYPES-1));
	match_assert(THIS_FILE, 3223, IN_RANGE(encoding, 0, NUMBER_OF_SOUND_ENCODINGS));

	return real_to_long_chop((real)sound_samples_per_second(sample_rate) * time_offset / sound_compression_samples_per_byte[compression] / sound_encoding_oo_channel_counts[encoding] / sound_compression_block_sizes[compression] / sound_encoding_channel_counts[encoding]) * sound_compression_block_sizes[compression] * sound_encoding_channel_counts[encoding];
}

real sound_pitch_range_get_default_sample_time(sound_definition *sound, s_sound_pitch_range *range, long uncompressed_sample_count)
{
	match_assert(THIS_FILE, 3239, sound->encoding>=0 && sound->encoding<NUMBER_OF_SOUND_ENCODINGS);
	match_assert(THIS_FILE, 3240, sound->compression>=0 && sound->compression<NUMBER_OF_SOUND_COMPRESSION_TYPES);

	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);
	s_sound_definition_scale_modifiers const *scale_modifiers = sound_definition_get_scale_modifiers(sound);
	long natural_pitch = sound_pitch_range_get_natural_pitch(range);
	real minimum_playback_rate = tag_convert_to_pitch_from_cents((real)(MIN(playback->pitch_bounds.lower_bound, playback->pitch_bounds.upper_bound) + MIN(scale_modifiers->pitch_bounds.lower_bound, scale_modifiers->pitch_bounds.upper_bound)));
	real natural_playback_rate = tag_convert_to_pitch_from_cents((real)natural_pitch);

	return uncompressed_sample_count * 1000.0f * sound_encoding_oo_channel_counts[sound->encoding] * sound_compression_samples_per_byte[sound->compression] * natural_playback_rate / (sound_samples_per_second(sound->sample_rate) * minimum_playback_rate);
}

static real sound_permutation_get_play_time(sound_definition *sound, s_sound_pitch_range *range, s_sound_permutation *permutation)
{
	long uncompressed_sample_count = sound_get_permutation_raw_sample_size(sound, permutation);

	return sound_pitch_range_get_default_sample_time(sound, range, uncompressed_sample_count);
}

real sound_definition_get_permutation_language_neutral_play_time(long sound_definition_index, long pitch_range_index, long permutation_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return permutation->language_neutral_milliseconds;
}

real sound_definition_get_permutation_play_time(long sound_definition_index, long pitch_range_index, long permutation_index, real playback_pitch)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return sound_permutation_get_play_time(sound, range, permutation) * tag_convert_to_pitch_from_cents(playback_pitch - sound_pitch_range_get_natural_pitch(range));
}

#ifdef TAG_BUILD

/* The cache files have their own of these, see sound_cache_file_definitions.cpp. */

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition)
{
	match_assert(THIS_FILE, 3324, definition);

	return &definition->playback;
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition)
{
	match_assert(THIS_FILE, 3331, definition);

	return &definition->playback;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition)
{
	match_assert(THIS_FILE, 3338, definition);

	return &definition->scale;
}

long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 3345, pitch_range);

	return pitch_range->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 3352, pitch_range);

	return &pitch_range->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 3359, pitch_range);

	return &pitch_range->runtime_bend;
}

s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index)
{
	return TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, index, s_sound_pitch_range);
}

s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index)
{
	return TAG_BLOCK_GET_ELEMENT(&range->permutations, index, s_sound_permutation);
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index)
{
	return TAG_BLOCK_GET_ELEMENT(&permutation->chunks, index, s_sound_permutation_chunk);
}

string_id sound_pitch_range_get_name(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 3387, range);

	return range->name;
}

string_id sound_permutation_get_name(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 3394, permutation);

	return permutation->import_name;
}

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 3401, sound);

	return sound->pitch_ranges.count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 3408, range);

	return range->permutations.count;
}

long sound_permutation_get_chunk_count(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 3415, permutation);

	return permutation->chunks.count;
}

real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 3422, permutation);

	return permutation->gain_db;
}

real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 3429, permutation);

	return permutation->skip_fraction;
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound)
{
	match_assert(THIS_FILE, 3436, sound);

	return sound->promotion.rules.count > 0 ? &sound->promotion : NULL;
}

s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 3443, sound);

	return TAG_BLOCK_GET_ELEMENT(&sound->extra_infos, 0, s_sound_definition_extra_info);
}

s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 3450, sound);

	return sound->extra_infos.count > 0 ? sound_definition_get_extra_info(sound) : NULL;
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound)
{
	match_assert(THIS_FILE, 3460, sound);

	return sound->platform_parameters.count > 0 ? &TAG_BLOCK_GET_ELEMENT(&sound->platform_parameters, 0, s_sound_definition_custom_playback_definition)->playback : NULL;
}

unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 3468, definition);
	match_assert(THIS_FILE, 3469, pitch_range);

	return sound_class_get(definition->class_index)->is_deterministic() ? 0 : pitch_range->internal_runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *pitch_range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 3480, definition);
	match_assert(THIS_FILE, 3481, pitch_range);

	if (!sound_class_get(definition->class_index)->is_deterministic())
	{
		((s_sound_pitch_range *)pitch_range)->internal_runtime_permutation_flags = permutation_flags;
	}
}

#endif

real sound_definition_get_maximum_distance(long sound_definition_index)
{
	sound_definition const *definition = sound_definition_get(sound_definition_index);

	return TEST_BIT(definition->flags, _sound_definition_use_class_maximum_distance_bit) ?
		sound_class_get(definition->class_index)->maximum_distance :
		sound_definition_get_playback_parameters(definition)->maximum_distance;
}

real sound_definition_get_minimum_distance(long sound_definition_index)
{
	sound_definition const *definition = sound_definition_get(sound_definition_index);

	return TEST_BIT(definition->flags, _sound_definition_use_class_minimum_distance_bit) ?
		sound_class_get(definition->class_index)->minimum_distance :
		sound_definition_get_playback_parameters(definition)->minimum_distance;
}

real_decibel sound_definition_get_scale_gain_lower_bound(sound_definition const *definition)
{
	real_decibel sound_class_gain_lower_bound_db = sound_class_get(definition->class_index)->gain_lower_bound_db;
	real_decibel sound_definition_gain_lower_bound_db = sound_definition_get_scale_modifiers(definition)->gain_bounds.lower_bound_db;

	return sound_class_gain_lower_bound_db + sound_definition_gain_lower_bound_db;
}

real_decibel sound_definition_get_scale_gain_upper_bound(sound_definition const *definition)
{
	real_decibel sound_class_gain_upper_bound_db = sound_class_get(definition->class_index)->gain_upper_bound_db;
	real_decibel sound_definition_gain_upper_bound_db = sound_definition_get_scale_modifiers(definition)->gain_bounds.upper_bound_db;

	return sound_class_gain_upper_bound_db + sound_definition_gain_upper_bound_db;
}

real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short range_index, short permutation_index, short estimated_tick_index)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

	if (IN_RANGE(permutation_index, 0, sound_pitch_range_get_permutation_count(range) - 1))
	{
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
		s_sound_permutation_dialogue_info const *dialogue_info = sound_definition_get_permutation_dialogue_info(sound_definition_index, permutation->permutation_info_index);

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
	match_assert(THIS_FILE, 3564, dialogue_info);
	match_assert(THIS_FILE, 3565, IN_RANGE(tick_index, 0, dialogue_info->mouth_data_size-1));

	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);
	s_sound_encoded_dialogue_section const *dialogue_section = TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);

	return TAG_DATA_GET_POINTER(&dialogue_section->encoded_data, tick_index + dialogue_info->mouth_data_offset, sizeof(byte), byte const);
}

byte *sound_permutation_get_mouth_aperture(s_sound_permutation_raw_info const *permutation_info, short tick_index)
{
	match_assert(THIS_FILE, 3578, tick_index>=0 && tick_index<permutation_info->mouth_data.size);

	return &((byte *)permutation_info->mouth_data.address)[tick_index];
}

short sound_definition_get_pitch_range_from_promotion_index(sound_definition *sound, long promotion_rule_index)
{
	short pitch_range_index = 0;

	match_assert(THIS_FILE, 3588, sound);

	s_sound_promotion_parameters const *promotion = sound_definition_try_and_get_promotion_parameters(sound);

	match_assert(THIS_FILE, 3591, promotion);

	if (promotion != NULL)
	{
		s_sound_promotion_rule const *rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, promotion_rule_index, s_sound_promotion_rule);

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

		if (IN_RANGE(pitch, (real)runtime_bend->lower_bound, (real)runtime_bend->upper_bound) && sound_pitch_range_get_permutation_count(range) > 0)
		{
			best_range_index = old_range_index;
		}
	}

	if (best_range_index == NONE)
	{
		short range_index;
		real best_range_error = k_real_max;

		for (range_index = 0; range_index < pitch_range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);

			if (sound_pitch_range_get_permutation_count(range) > 0)
			{
				s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

				if (IN_RANGE(pitch, (real)runtime_bend->lower_bound, (real)runtime_bend->upper_bound))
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

static bool try_to_reset_permutations(s_sound_pitch_range *range, unsigned long *played_permutation_flags, short *last_played_permutation_index)
{
	bool reset = false;

	match_assert(THIS_FILE, 3678, last_played_permutation_index);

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

s_sound_override_playback_location const *sound_definition_try_and_get_override_location(sound_definition *sound)
{
	match_assert(THIS_FILE, 3703, sound);

	s_sound_override_playback_location const *override_location = NULL;
	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);

	if (playback->override_location.override_flags.test_range(_sound_override_location_first_bit, _sound_override_location_last_bit))
	{
		override_location = &playback->override_location;
	}

	return override_location;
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
	short permutation_index;
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	long permutation_count = sound_pitch_range_get_permutation_count(range);

	if (exhausted_permutations != NULL)
	{
		*exhausted_permutations = false;
	}

	match_assert(THIS_FILE, 3762, permutation_count);

	{
		long maximum_failure_count = permutation_count * 2;
		long failure_count = 0;

		while (true)
		{
			permutation_index = _random_range(in_out_random_seed, NULL, THIS_FILE, 3777, 0, (short)permutation_count);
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

				if (_real_random(in_out_random_seed, NULL, THIS_FILE, 3797) >= skip_fraction)
				{
					break;
				}

				failure_count++;

				if (failure_count == maximum_failure_count)
				{
					break;
				}
			}
		}
	}

	return permutation_index;
}

short sound_permutation_get_next_chunk_index(s_sound_permutation const *permutation, short current_chunk_index)
{
	return permutation != NULL && current_chunk_index < sound_permutation_get_chunk_count(permutation) - 1 ? current_chunk_index + 1 : NONE;
}

void s_sound_pitch_range::set_last_permutation_index(sound_definition *owning_sound, short new_last_permutation_index)
{
	match_assert(THIS_FILE, 3845, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	if (!sound_is_deterministic)
	{
		internal_runtime_last_permutation_index = (char)new_last_permutation_index;
	}
}

void s_sound_pitch_range::set_discarded_permutation_index(sound_definition *owning_sound, short new_discarded_permutation_index)
{
	match_assert(THIS_FILE, 3860, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	if (!sound_is_deterministic)
	{
		internal_runtime_discarded_permutation_index = (char)new_discarded_permutation_index;
	}
}

short s_sound_pitch_range::get_last_permutation_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 3874, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	return !sound_is_deterministic ? internal_runtime_last_permutation_index : NONE;
}

short s_sound_pitch_range::get_discarded_permutation_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 3885, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	return !sound_is_deterministic ? internal_runtime_discarded_permutation_index : NONE;
}

long s_sound_pitch_range::get_first_deterministic_flag_index(sound_definition *owning_sound) const
{
	match_assert(THIS_FILE, 3896, owning_sound);

	bool sound_is_deterministic = sound_class_get(owning_sound->class_index)->is_deterministic();

	return sound_is_deterministic ? (internal_first_flag_index == (unsigned short)NONE ? NONE : internal_first_flag_index) : NONE;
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

				if (IN_RANGE(chunk, sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index), sound_permutation_get_chunk(permutation, chunk_count - 1)))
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

				if (IN_RANGE(chunk, sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index), sound_permutation_get_chunk(permutation, chunk_count - 1)))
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
					playback->gain_attenuation_range_db = pin_gain_db(convert_real_to_decibels_direct(-fabs(value2)));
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
#ifdef TAG_BUILD
				case _sound_definition_update_permutation_skip_fraction:
				case _sound_definition_update_permutation_gain:
				{
					long pitch_range_count = sound_definition_get_pitch_range_count(definition);

					if (IN_RANGE(parameter_index, 0, pitch_range_count - 1))
					{
						s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, parameter_index);

						long permutation_count = sound_pitch_range_get_permutation_count(range);

						if (IN_RANGE(parameter_sub_index, 0, permutation_count - 1))
						{
							s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, parameter_sub_index);

							switch (parameter_type)
							{
								case _sound_definition_update_permutation_skip_fraction:
								{
									permutation->skip_fraction = PIN(value1, 0.0f, 1.0f);
									break;
								}
								case _sound_definition_update_permutation_gain:
								{
									permutation->gain_db = pin_gain_db(convert_real_to_decibels_direct(value1));
									break;
								}
							}
						}
					}

					break;
				}
#endif
			}
		}
		else
		{
			error(_error_category_sound, _error_silent, "sound: '%s' cannot be updated", tag_get_name(tag_index));
		}
	}
}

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
