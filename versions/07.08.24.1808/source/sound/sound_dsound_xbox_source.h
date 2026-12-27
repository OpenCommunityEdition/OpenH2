#ifndef __SOUND_DSOUND_XBOX_SOURCE_H__
#define __SOUND_DSOUND_XBOX_SOURCE_H__
#pragma once

/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "sound/platform_sound.h"
#include "sound/sound_preferences.h"

/* ---------- forward declarations */

class c_platform_source_packet_controller;
class c_sound_cache_debugger;
struct s_sound_permutation_chunk;

/* ---------- classes */

/* A DirectSound stream and the sounds that are queued on it. */
class c_platform_source_datum
{
public:
	enum
	{
		k_maximum_queued_sounds = 2
	};

	enum e_platform_source_bit
	{
		_platform_source_initialized_bit = 0,
		_platform_source_can_show_in_debug_bit,
		_platform_source_flushing_bit,
		_platform_source_finished_bit,
		_platform_source_in_use_bit,
		_platform_source_suppress_default_output_bit,
		k_number_of_platform_source_flags
	};

	bool initialize(DSSTREAMDESC *stream_description, c_platform_source_packet_controller *packet_controller, short channel_type);
	void dispose();
	void flush();

	bool is_idle_async();
	long get_state();
	e_sound_channel_type get_sound_channel_type() const;
	void stop();
	void signal_complete();

	void queue_sound(s_sound_permutation_chunk *new_sound);
	void dequeue_sound(s_sound_permutation_chunk *finished_sound);
	bool verify_sounds(s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound);

	void initialize_channel(long hardware_synch_id);
	void pause_channel();
	void prepare_for_unpause(long start_offset);
	void clear_channel();
	void restart_channel();
	void verify_channel();
	bool update_stopped_status(bool force_stop);
	void fill();
	void debug_sound_cache(c_sound_cache_debugger *debugger);
	void completion_callback(void *packet_context, unsigned long status);

	void set_initialized(bool initialized)
	{
		SET_FLAG(m_flags, _platform_source_initialized_bit, initialized);
	}

	bool initialized() const
	{
		return TEST_FLAG(m_flags, _platform_source_initialized_bit);
	}

	void set_can_show_in_debug(bool can_show_in_debug)
	{
		SET_FLAG(m_flags, _platform_source_can_show_in_debug_bit, can_show_in_debug);
	}

	bool can_show_in_debug() const
	{
		return TEST_FLAG(m_flags, _platform_source_can_show_in_debug_bit);
	}

	bool flushing() const
	{
		return TEST_FLAG(m_flags, _platform_source_flushing_bit);
	}

	bool finished() const
	{
		return TEST_FLAG(m_flags, _platform_source_finished_bit);
	}

	char m_output_voice_index;
	char m_state : 3;
	char m_channel_type : 3;
	char m_queued_sound_count : 3;
	char m_playing_sound_count : 3;
	byte m_flags;
	real m_playback_scale;
	long m_pitch;
	real_decibel m_gain_db;
	real_decibel m_first_person_gain_db;
	real_decibel m_output_3d_gain_db;
	real_decibel m_reverb_gain_db;
	s_sound_permutation_chunk *m_sound_queue[k_maximum_queued_sounds];
	IDirectSoundStream *m_stream;
	long m_hardware_synch_id;
	long m_start_offset;
	c_platform_source_packet_controller *m_packet_controller;

private:
	void set_envelope(real attack_time, real release_time);
	bool can_queue_packets();
	bool queue_packet(bool more_packets_queued);
	void release_sound_data();
};

/* ---------- globals */

extern "C" BOOL g_fDirectSoundDisableBusyWaitWarning;

/* ---------- inline code */

inline void disable_busy_wait_warning(bool disable)
{
	g_fDirectSoundDisableBusyWaitWarning = disable;
}

#endif // __SOUND_DSOUND_XBOX_SOURCE_H__
