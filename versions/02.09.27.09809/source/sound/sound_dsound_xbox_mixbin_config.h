#ifndef __SOUND_DSOUND_XBOX_MIXBIN_CONFIG_H__
#define __SOUND_DSOUND_XBOX_MIXBIN_CONFIG_H__
#pragma once

/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "sound/game_sound_definitions.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effects_xbox.h"

/* ---------- constants */

enum
{
	k_number_of_dsound_mixbins = DSMIXBIN_COUNT
};

enum e_dsound_speaker_voice
{
	_dsound_speaker_voice_left = 0,
	_dsound_speaker_voice_right,
	_dsound_speaker_voice_reverb,
	k_number_of_dsound_speaker_voices
};

enum e_dsound_source_volume_bit
{
	_dsound_source_volume_default_output_bit = 0,
	_dsound_source_volume_3d_output_bit,
	_dsound_source_volume_use_center_channel_bit,
	_dsound_source_volume_bypass_global_effects_bit,
	_dsound_source_volume_ambient_mix_bit,
	_dsound_source_volume_override_speaker_output_bit,
	_dsound_source_volume_ignore_stereo_headroom_bit,
	k_number_of_dsound_source_volume_flags
};

/* ---------- types */

struct s_dsound_sound_mix_config
{
	s_sound_surround_mix_definition first_person_mix;
	s_sound_surround_mix_definition stereo_mix;
	s_sound_global_mix_configuration global_mix;
};

/* The voices that the output of the first person sounds and of the reverb goes through. */
struct s_dsound_speaker_config
{
	unsigned long mixbins[k_number_of_dsound_speaker_voices];
	IDirectSoundBuffer *speaker_voices[k_number_of_dsound_speaker_voices];
	IDirectSoundBuffer *spatialized_voices[k_number_of_dsound_speaker_voices];
};

struct s_speaker_reverb_definition
{
	DSI3DL2BUFFER reverb;
	long filter_frequency;
	real filter_gain;
};

struct s_platform_sound_source_volumes
{
	c_flags<e_dsound_source_volume_bit, unsigned long, k_number_of_dsound_source_volume_flags> flags;
	real_decibel first_person_gain_db;
	real_decibel reverb_gain_db;
	real_decibel left_stereo_mix_db;
	real_decibel right_stereo_mix_db;
	real_decibel output_3d_gain_db;
	c_static_array<real_decibel, k_number_of_positional_speakers> override_speaker_gain_db;
};

/* ---------- classes */

/* Decides which mixbins the sounds are played to. */
class c_dsound_mixbin_config
{
public:
	virtual void initialize(s_dsound_sound_mix_config const *sound_mix_config, s_dsound_speaker_config const *speaker_config, bool supermix_enabled) = 0;
	virtual void dispose() = 0;
	virtual void set_speaker_reverb(s_speaker_reverb_definition const *speaker_reverb, bool supermix_enabled) = 0;
	virtual void setup_source_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins) = 0;
	virtual void setup_voice_mixbins(e_dsound_mixbin voice_mixbin, long channel_type, real_decibel gain_db, c_platform_sound_mixbins *mixbins) = 0;
	virtual void setup_speaker_mixbins(s_platform_sound_source_properties const *source_properties, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins) = 0;
	virtual void setup_override_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins) = 0;
};

#endif // __SOUND_DSOUND_XBOX_MIXBIN_CONFIG_H__
