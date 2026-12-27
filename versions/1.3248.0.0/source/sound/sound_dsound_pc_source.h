#ifndef __SOUND_DSOUND_PC_SOURCE_H__
#define __SOUND_DSOUND_PC_SOURCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "math/real_math.h"
#include "sound/game_sound_definitions.h"
#include "sound/miles_sound_system.h"
#include "sound/platform_sound.h"
#pragma pack(push, 1)
struct WAVEFORMATEX
{
	unsigned short wFormatTag;
	unsigned short nChannels;
	unsigned long nSamplesPerSec;
	unsigned long nAvgBytesPerSec;
	unsigned short nBlockAlign;
	unsigned short wBitsPerSample;
	unsigned short cbSize;
};
#pragma pack(pop)

/* The names of the class and of most members are guesses; m_playing_chunk, m_queued_chunk, m_loaded_chunk,
and m_state are in the assertions. */

/* ---------- constants */

enum
{
	k_sound_source_buffer_count = 2,
	k_maximum_sound_source_channel_levels = 8
};

enum e_dsound_source_speaker_mode
{
	_dsound_source_speaker_mode_front = 0,
	_dsound_source_speaker_mode_all,
	_dsound_source_speaker_mode_center,
	_dsound_source_speaker_mode_rear,
	_dsound_source_speaker_mode_ambient,
	_dsound_source_speaker_mode_none
};

enum
{
	_dsound_source_initialized_bit = 0,
	_dsound_source_can_show_in_debug_bit,
	_dsound_source_weapon_sound_bit,
	_dsound_source_suppress_default_output_bit
};

enum
{
	_sound_source_buffer_starting = 0,
	_sound_source_buffer_playing,
	_sound_source_buffer_queued,
	_sound_source_buffer_finishing,
	_sound_source_buffer_changing_chunk,
	_sound_source_buffer_changed_chunk
};

/* ---------- forward declarations */

class c_sound_cache_debugger;
struct s_sound_permutation_chunk;

/* ---------- classes */

class c_dsound_source
{
public:
	bool initialize(WAVEFORMATEX const *format, short channel_type);
	void dispose();
	void stop();
	void pause_channel();
	void prepare_for_unpause(long start_offset);
	void queue_sound(s_sound_permutation_chunk const *sound);
	bool verify_sounds(s_sound_permutation_chunk const *playing_chunk, s_sound_permutation_chunk const *queued_chunk);
	void verify();
	void update();
	void signal_complete();
	long get_state();
	long get_channel_type();
	void debug_sound_cache(c_sound_cache_debugger *debugger);

	void initialize_3d();
	void update_3d(bool force);
	void update_volume(bool force);
	void set_low_pass_filter(long frequency);
	void set_speaker_levels(c_static_array<real_decibel, k_number_of_positional_speakers> const *gain_db);
	void set_speaker_mode(long speaker_mode, long lfe_mode);
	void set_parametric_eq(real center_frequency, real gain, long q_coefficient);
	void set_gain_block(real const *rail_gain, real const *midpoint_gain, real const *base_gain);
	void set_band_pass_filter(real filter_frequency_center, real filter_frequency_width, real mix);

	void set_initialized(bool initialized)
	{
		SET_FLAG(m_flags, _dsound_source_initialized_bit, initialized);
	}

	bool initialized() const
	{
		return TEST_FLAG(m_flags, _dsound_source_initialized_bit);
	}

	void set_can_show_in_debug(bool can_show_in_debug)
	{
		SET_FLAG(m_flags, _dsound_source_can_show_in_debug_bit, can_show_in_debug);
	}

	bool can_show_in_debug() const
	{
		return TEST_FLAG(m_flags, _dsound_source_can_show_in_debug_bit);
	}

	void set_3d_ready(bool ready)
	{
		m_3d_ready = ready;
	}

	bool get_3d_ready() const
	{
		return m_3d_ready;
	}

	bool is_weapon_sound() const
	{
		return TEST_FLAG(m_flags, _dsound_source_weapon_sound_bit);
	}

	bool is_mono() const
	{
		return m_format.nChannels == 1;
	}

	void set_position(real_point3d const *position)
	{
		m_position = *position;
	}

	void set_obstruction(real const *obstruction)
	{
		m_obstruction = *obstruction;
	}

	void set_occlusion(real const *occlusion)
	{
		m_occlusion = *occlusion;
	}

	void set_obstruction_speed(real const *speed)
	{
		m_obstruction_speed = *speed;
	}

	void set_occlusion_speed(real const *speed)
	{
		m_occlusion_speed = *speed;
	}

	void set_gain(real_decibel gain_db)
	{
		m_gain_db = gain_db;
	}

	void set_reverb_gain(real_decibel gain_db)
	{
		m_reverb_gain_db = gain_db;
	}

	void set_pitch(real pitch)
	{
		m_pitch = pitch;
		AIL_set_sample_playback_rate(m_sample, (long)(power_2(pitch / 4096.0f) * 48000.0f));
	}

private:
	void reset_properties();
	void reset_gain();
	void reset_reverb_and_speaker_mode(real_decibel gain_db);
	void reset_playback();
	void advance_buffer();
	void reset_sample();
	void dequeue_sound(s_sound_permutation_chunk *finished_sound);
	void release_loaded_chunk(long n);
	void load_empty_buffer(long buffer_index);
	void load_chunk(s_sound_permutation_chunk *chunk, long n, bool start);

public:
	char m_channel_type;                             /* e_sound_channel_type */
	s_sound_permutation_chunk *m_playing_chunk;
	s_sound_permutation_chunk *m_queued_chunk;
	long m_start_offset;
	s_sound_permutation_chunk *m_loaded_chunk[k_sound_source_buffer_count];
	long m_buffer_state;
	bool m_buffer_pending;
	long m_ready_buffer_index;
	bool m_complete;
	bool m_filters_set[3];
	WAVEFORMATEX m_format;
	HSAMPLE m_sample;
	HPROVIDER m_parametric_eq_filter;
	HPROVIDER m_band_pass_filter;
	HPROVIDER m_gain_block_filter;
	HPROVIDER m_low_pass_filter;
	bool m_low_pass_filter_set;
	bool m_playing_chunk_locked;
	bool m_queued_chunk_locked;
	real_decibel m_gain_db;
	real_decibel m_current_gain_db;
	real m_pitch;
	real_decibel m_reverb_gain_db;
	real_decibel m_current_reverb_gain_db;
	long m_speaker_mode;
	real_point3d m_position;
	real_point3d m_current_position;
	real m_obstruction;
	real m_current_obstruction;
	real m_occlusion;
	real m_current_occlusion;
	real m_occlusion_speed;
	real m_obstruction_speed;
	real m_channel_levels[k_maximum_sound_source_channel_levels];
	bool m_channel_levels_valid;
	bool m_3d_ready;
	char m_state;                                    /* e_platform_sound_source_state */
	byte m_flags;
	long m_pitch_offset;
	real m_playback_scale;
};

/* ---------- prototypes */

/* sound_dsound_pc.cpp */
HDIGDRIVER *dsound_get_stereo_driver(void);
HDIGDRIVER *dsound_get_mono_driver(void);
platform_sound_listener_properties const *dsound_get_listener(void);
long dsound_get_speaker_count(void);

#endif // __SOUND_DSOUND_PC_SOURCE_H__
