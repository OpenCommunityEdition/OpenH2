#ifndef __PLATFORM_SOUND_EFFECT_DEFINITIONS_H__
#define __PLATFORM_SOUND_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "memory/static_arrays.h"
#include "sound/game_sound_definitions.h"
#include "tag_files/tag_groups.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_maximum_platform_dsp_effect_dwords = 256,
	k_maximum_platform_dsp_effect_storage_dwords = 131,
	k_maximum_high_level_effect_parameters = 12,
	k_maximum_platform_sound_effects = 8,
	k_maximum_platform_sound_effect_components = 16
};

enum e_platform_sound_playback_bit
{
	_platform_sound_playback_radio_hack_bit = 0,
	k_number_of_platform_sound_playback_bits
};

enum e_platform_sound_effect_input
{
	_platform_sound_effect_input_zero = 0,
	_platform_sound_effect_input_time,
	_platform_sound_effect_input_scale,
	_platform_sound_effect_input_rolloff,
	k_number_of_platform_sound_effect_inputs
};

enum e_platform_sound_effect_component_type
{
	_platform_sound_effect_component_integer = 0,
	_platform_sound_effect_component_real,
	k_number_of_platform_sound_effect_component_types
};

enum e_platform_sound_effect_flags
{
	_platform_sound_effect_high_level_bit = 0, // the data goes through XAudioSetEffectData
	_platform_sound_effect_disabled_bit
};

/* An effect that supports 3d positioning runs once for each of the speakers. */
enum e_platform_sound_effect_speaker_type
{
	_platform_sound_effect_speaker_none = -1,
	_platform_sound_effect_speaker_front_left = 0,
	_platform_sound_effect_speaker_front_right,
	_platform_sound_effect_speaker_back_left,
	_platform_sound_effect_speaker_back_right,
	k_number_of_platform_sound_effect_speakers
};

enum e_sound_filter_type
{
	_sound_filter_parametric_eq = 0,
	_sound_filter_dls2,
	_sound_filter_both,
	k_number_of_sound_filter_types
};

enum e_sound_mixbin
{
	_sound_mixbin_front_left = 0,
	_sound_mixbin_front_right,
	_sound_mixbin_back_left,
	_sound_mixbin_back_right,
	_sound_mixbin_center,
	_sound_mixbin_low_frequency,
	_sound_mixbin_reverb,
	_sound_mixbin_3d_front_left,
	_sound_mixbin_3d_front_right,
	_sound_mixbin_3d_back_left,
	_sound_mixbin_3d_back_right,
	_sound_mixbin_default_left,
	_sound_mixbin_default_right,
	k_number_of_sound_mixbins
};

/* ---------- macros */

#define SOUND_EFFECT_COLLECTION_TAG 'sfx+'

/* ---------- forward declarations */

/* DirectSound's own, see dsound.h */
#ifdef OPENH2_NATIVE
/* port: the TU high-level effect has a four-byte type before twelve parameters. */
enum _DSFX_EFFECT_TYPE : int;
#else
enum _DSFX_EFFECT_TYPE;
#endif

/* ---------- types */

struct s_platform_sound_source_filter
{
	e_sound_filter_type filter_type;
	long filter_width;
	s_sound_playback_parameter left_filter_frequency;
	s_sound_playback_parameter left_filter_gain_db;
	s_sound_playback_parameter right_filter_frequency;
	s_sound_playback_parameter right_filter_gain_db;
};

struct s_platform_sound_mixbin
{
	e_sound_mixbin mixbin;
	real_decibel gain_db;
};

struct s_platform_sound_source_pitch_lfo
{
	s_sound_playback_parameter delay;
	s_sound_playback_parameter frequency;
	s_sound_playback_parameter pitch_modulation;
};

struct s_platform_sound_source_filter_lfo
{
	s_sound_playback_parameter delay;
	s_sound_playback_parameter frequency;
	s_sound_playback_parameter cutoff_modulation;
	s_sound_playback_parameter gain_modulation;
};

/* What the DSP gets, before the values. Also a part of the templates. */
struct s_platform_sound_effect_header
{
	unsigned long dsp_effect_index_flags;
	unsigned long flags;
	unsigned short initial_offset;
	unsigned short effect_size;
};

/* Laid out like DirectSound's DSFX_HIGH_LEVEL_EFFECT_DESCRIPTION. */
struct s_dsound_effect_high_level_definition
{
	_DSFX_EFFECT_TYPE effect_type;
	union
	{
		long integer_value;
		real real_value;
	} parameters[k_maximum_high_level_effect_parameters];
};

struct s_platform_sound_effect_data
{
	s_platform_sound_effect_header header;
	union
	{
		dword effect_state[1];
		s_dsound_effect_high_level_definition high_level;
	};
};

/* The storage holds one s_platform_sound_effect_data after another. */
struct s_platform_sound_dsp_effect_header
{
	long effect_count;
	dword effect_data_storage[k_maximum_platform_dsp_effect_storage_dwords];
};

struct s_platform_sound_effect_hardware_format_storage
{
	s_platform_sound_dsp_effect_header dsp_effect_header;
};

struct s_platform_sound_effect_component
{
	e_platform_sound_effect_component_type type;
	real default_value;
	real minimum_value;
	real maximum_value;
};

struct s_platform_sound_effect_template
{
	string_id dsp_effect_name;
	s_platform_sound_effect_header effect_header;
	tag_block components; /* s_platform_sound_effect_component */
};

struct s_platform_sound_effect_template_collection
{
	tag_block effect_templates; /* s_platform_sound_effect_template */
	string_id input_dsp_effect_name;
};

struct s_platform_sound_additional_input
{
	string_id dsp_effect_name;
	c_function_definition low_frequency_sound;
	real time_period;
};

struct s_sound_effect_template_definition
{
	byte unknown00[0xc];
	tag_block additional_sound_inputs; /* s_platform_sound_additional_input */
	tag_block template_collections;    /* s_platform_sound_effect_template_collection */
};

struct s_platform_sound_effect_function_input
{
	c_enum<e_platform_sound_effect_input, short, 0, k_number_of_platform_sound_effect_inputs> input;
	c_enum<e_platform_sound_effect_input, short, 0, k_number_of_platform_sound_effect_inputs> range_input;
	c_function_definition function;
	real time_period;
};

/* Which of the two kinds of input a component gets, and its index. */
struct s_platform_sound_effect_override_descriptor
{
	char function_input : 1;
	char input_index : 7;
};

struct s_platform_sound_effect_definition
{
	tag_block function_inputs; /* s_platform_sound_effect_function_input */
	tag_block constant_inputs; /* real */
	tag_block overrides;       /* s_platform_sound_effect_override_descriptor */
	c_flags_no_init<unsigned long, unsigned long, k_maximum_platform_sound_effect_components> input_overrides;
};

struct s_platform_sound_effect_collection
{
	tag_block sound_effects;       /* s_platform_sound_effect_definition */
	tag_block low_frequency_input; /* s_platform_sound_effect_function_input */
	c_flags_no_init<unsigned long, unsigned long, k_maximum_platform_sound_effects> sound_effect_overrides;
};

struct s_platform_sound_effect_playback
{
	tag_reference sound_effect_template;
	tag_block components;
	tag_block template_overrides;
	tag_data hardware_format_data;
	tag_block platform_sound_effect_collections; /* s_platform_sound_effect_collection */
};

struct s_platform_sound_playback_definition
{
	tag_block override_mixbins; /* s_platform_sound_mixbin */
	c_flags_no_init<e_platform_sound_playback_bit, unsigned long, k_number_of_platform_sound_playback_bits> flags;
	byte unknown0c[8];
	tag_block filter;       /* s_platform_sound_source_filter */
	tag_block pitch_lfo;    /* s_platform_sound_source_pitch_lfo */
	tag_block filter_lfo;   /* s_platform_sound_source_filter_lfo */
	tag_block sound_effect; /* s_platform_sound_effect_playback */
};

struct s_platform_sound_playback_named_definition
{
	string_id name;
	s_platform_sound_playback_definition playback;
};

struct s_platform_sound_playback_submit_parameters
{
	unsigned long playback_random_seed;
	real playback_scale;
	s_platform_sound_mixbin const *override_mixbins;
	long mixbin_count;
	s_platform_sound_source_filter const *filter;
	s_platform_sound_source_pitch_lfo const *pitch_lfo;
	s_platform_sound_source_filter_lfo const *filter_lfo;
	unsigned long dsp_effect_data[k_maximum_platform_dsp_effect_dwords];
	long dsp_effect_size;
};

struct s_platform_sound_global_effect_submit_parameters
{
	unsigned long dsp_effect_data[k_maximum_platform_dsp_effect_dwords];
	long dsp_effect_size;
};

struct s_platform_sound_effect_input_parameters
{
	c_static_array<real, k_number_of_platform_sound_effect_inputs> inputs;
	real_point3d local_position;
};

/* The identifier tells whether the oscillator's buffer has to be filled again. */
struct s_platform_sound_low_frequency_output_definition
{
	short oscillator_index;
	short mixbin_index;
	real time_period;
	c_function_definition const *function;
	long function_identifier;
};

struct s_platform_sound_playback_collection
{
	tag_block playback_collection; /* s_platform_sound_playback_named_definition */
};

#endif // __PLATFORM_SOUND_EFFECT_DEFINITIONS_H__
