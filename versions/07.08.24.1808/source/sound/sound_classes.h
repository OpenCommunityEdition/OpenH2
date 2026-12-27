#ifndef __SOUND_CLASSES_H__
#define __SOUND_CLASSES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "sound/game_sound_definitions.h"

/* ---------- constants */

#define SOUND_CLASS_GROUP_TAG 'sncl'

enum e_sound_class
{
	_sound_class_projectile_impact = 0,
	_sound_class_projectile_detonation,
	_sound_class_projectile_flyby,
	_sound_class_projectile_detonation_lod,
	_sound_class_weapon_fire,
	_sound_class_weapon_ready,
	_sound_class_weapon_reload,
	_sound_class_weapon_empty,
	_sound_class_weapon_charge,
	_sound_class_weapon_overheat,
	_sound_class_weapon_idle,
	_sound_class_weapon_melee,
	_sound_class_weapon_animation,
	_sound_class_object_impacts,
	_sound_class_particle_impacts,
	_sound_class_weapon_fire_lod,
	_sound_class_effect_unused2,
	_sound_class_effect_unused3,
	_sound_class_footstep,
	_sound_class_unit_dialog,
	_sound_class_unit_animation,
	_sound_class_unit_unused1,
	_sound_class_vehicle_impact,
	_sound_class_vehicle_engine,
	_sound_class_vehicle_animation,
	_sound_class_vehicle_engine_lod,
	_sound_class_device_door,
	_sound_class_device_unused0,
	_sound_class_device_machinery,
	_sound_class_device_stationary,
	_sound_class_device_unused2,
	_sound_class_device_unused3,
	_sound_class_music,
	_sound_class_ambient_nature,
	_sound_class_ambient_machinery,
	_sound_class_ambient_stationary,
	_sound_class_huge_ass,
	_sound_class_object_looping,
	_sound_class_cinematic_music,
	_sound_class_player_unused,
	_sound_class_player_unused0,
	_sound_class_ambient_flock,
	_sound_class_no_pad,
	_sound_class_no_pad_stationary,
	_sound_class_scripted_unused,
	_sound_class_scripted_cortana_mission,
	_sound_class_scripted_cortana_gravemind_channel,
	_sound_class_scripted_mission_dialog,
	_sound_class_scripted_cinematic_dialog,
	_sound_class_scripted_cinematic_foley,
	_sound_class_game_event,
	_sound_class_ui,
	_sound_class_test,
	_sound_class_multilingual_test,
	NUMBER_OF_SOUND_CLASSES
};

enum e_sound_class_internal_flag
{
	_sound_class_valid_bit = 0,
	_sound_class_speech_bit,
	_sound_class_scripted_bit,
	_sound_class_stops_with_object_bit,
	_sound_class_unused_bit,
	_sound_class_valid_doppler_factor_bit,
	_sound_class_valid_transmission_multiplier_bit,
	_sound_class_multilingual_bit,
#ifdef TAG_BUILD
	k_number_of_internal_sound_class_flags
#endif
};

enum e_sound_class_external_flag
{
	_sound_class_plays_during_pause_bit = 0,
	_sound_class_dry_mix_bit,
	_sound_class_ignore_dynamic_object_obstruction_bit,
	_sound_class_use_center_speaker_unspatialized_bit,
	_sound_class_send_to_lfe_bit,
	_sound_class_deterministic_bit,
	_sound_class_use_huge_transmission_bit,
	_sound_class_always_have_speaker_output_bit,
	_sound_class_keep_in_main_menu_bit,
	_sound_class_ignore_stereo_headroom_bit,
	_sound_class_loop_fade_out_linear_bit,
	_sound_class_stops_with_object_death_bit,
	_sound_class_allow_cache_file_editing_bit,
	k_number_of_external_sound_class_flags
};

enum e_sound_class_stereo_playback_type
{
	_sound_class_stereo_first_person = 0,
	_sound_class_stereo_ambient,
	k_number_of_sound_class_stereo_playback_types
};

enum
{
	_sound_cache_miss_mode_discard = 0,
	_sound_cache_miss_mode_postpone,
	NUMBER_OF_SOUND_CACHE_MISS_MODES
};

enum e_sound_class_ducker
{
	_sound_class_ducker_cutscene = 0,
	_sound_class_ducker_scripted_dialog,
	k_number_of_sound_class_duckers,
	_sound_class_ducker_none = NONE
};

enum
{
	MAXIMUM_SOUND_INSTANCES_PER_DEFINITION = 16,
	MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION = 16
};

/* ---------- types */

struct s_sound_class_ducker
{
	real_decibel gain_db;
	real fade_in_time;
	real sustain_time;
	real fade_out_time;
};

struct sound_class_definition
{
	bool is_speech() const
	{
		return TEST_BIT(internal_flags, _sound_class_speech_bit);
	}

	bool is_scripted() const
	{
		return TEST_BIT(internal_flags, _sound_class_scripted_bit);
	}

	bool is_multilingual() const
	{
		return TEST_BIT(internal_flags, _sound_class_multilingual_bit);
	}

	bool stops_with_object() const
	{
		return TEST_BIT(internal_flags, _sound_class_stops_with_object_bit);
	}

	bool plays_during_pause() const
	{
		return TEST_BIT(external_flags, _sound_class_plays_during_pause_bit);
	}

	bool dry_mix() const
	{
		return TEST_BIT(external_flags, _sound_class_dry_mix_bit);
	}

	bool ignore_object_obstruction() const
	{
		return TEST_BIT(external_flags, _sound_class_ignore_dynamic_object_obstruction_bit);
	}

	bool use_center_speaker_unspatialized() const
	{
		return TEST_BIT(external_flags, _sound_class_use_center_speaker_unspatialized_bit);
	}

	bool is_deterministic() const
	{
		return TEST_BIT(external_flags, _sound_class_deterministic_bit);
	}

	bool use_huge_transmission() const
	{
		return TEST_BIT(external_flags, _sound_class_use_huge_transmission_bit);
	}

	bool always_use_speakers() const
	{
		return TEST_BIT(external_flags, _sound_class_always_have_speaker_output_bit);
	}

	bool keep_in_main_menu() const
	{
		return TEST_BIT(external_flags, _sound_class_keep_in_main_menu_bit);
	}

	bool ignore_stereo_headroom() const
	{
		return TEST_BIT(external_flags, _sound_class_ignore_stereo_headroom_bit);
	}

	bool loop_fade_out_linear() const
	{
		return TEST_BIT(external_flags, _sound_class_loop_fade_out_linear_bit);
	}

	bool stop_when_object_dies() const
	{
		return TEST_BIT(external_flags, _sound_class_stops_with_object_death_bit);
	}

	bool allow_cache_file_editing() const
	{
		return TEST_BIT(external_flags, _sound_class_allow_cache_file_editing_bit);
	}

	bool stops_when_attached_to_object() const
	{
		return is_speech() || stops_with_object() || stop_when_object_dies();
	}

	bool is_scripted_speech() const
	{
		return is_speech() && is_scripted();
	}

	short maximum_number_per_definition;
	short maximum_number_per_object;
	long preemption_time;
	unsigned short internal_flags;
	unsigned short external_flags;
	short priority;
	short cache_miss_mode;
	real_decibel reverb_gain_db;
	real_decibel speaker_gain_db;
	real minimum_distance;
	real maximum_distance;
	real_decibel gain_lower_bound_db;
	real_decibel gain_upper_bound_db;
	s_sound_class_ducker duckers[k_number_of_sound_class_duckers];
	real doppler_factor;
	c_enum<e_sound_class_stereo_playback_type, char, 0, k_number_of_sound_class_stereo_playback_types> stereo_playback_type;
	byte pad[3];
	real transmission_multiplier;
	real obstruction_maximum_bend;
	real occlusion_maximum_bend;
};

struct s_sound_classes_definition
{
	tag_block sound_classes;
};

struct s_sound_class_debug_definition
{
	bool disabled;
	bool suppress_channel_debug;
	bool dump_to_console;
};

/* ---------- prototypes */

sound_class_definition const *sound_class_get(short class_index);
void sound_classes_initialize(void);
void sound_classes_initialize_for_new_map(void);
void sound_classes_dispose_from_old_map(void);
void sound_classes_dispose(void);
void sound_classes_update(real seconds_elapsed);
bool sound_class_is_music(short class_index);
real_decibel sound_class_get_gain_db(short class_index);
bool sound_class_get_ducker_enabled(short class_index);
void sound_class_set_gain(char const *substring, real gain, real time);
void sound_class_set_gain_db(char const *substring, real_decibel gain_db, real time);
void scripting_sound_class_set_gain(char const *substring, real gain, short hs_ticks);
void scripting_sound_class_set_gain_db(char const *substring, real gain_in_decibels, short hs_ticks);
void scripting_sound_class_enable_ducker(char const *substring, bool enable_ducker);
#ifdef TAG_BUILD
bool sound_classes_tag_fixup(long sound_classes_index);
sound_class_definition const *sound_class_get_default(short class_index);
#endif
s_sound_class_debug_definition *sound_class_debug_get(short class_index);
void sound_classes_show_in_channel_debug(char const *substring, bool show);
void sound_classes_debug_sound_start(char const *substring, bool debug);
void debug_sound_classes_enable(char const *substring, unsigned char enabled);
void sound_classes_definition_handle_parameter_update(long tag_index, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3);

/* ---------- globals */

extern char const *sound_class_names[NUMBER_OF_SOUND_CLASSES];
#ifdef TAG_BUILD
extern tag_group sound_classes_group;
#endif

#endif // __SOUND_CLASSES_H__
