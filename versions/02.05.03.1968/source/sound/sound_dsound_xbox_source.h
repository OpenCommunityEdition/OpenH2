#ifndef __SOUND_DSOUND_XBOX_SOURCE_H__
#define __SOUND_DSOUND_XBOX_SOURCE_H__
#pragma once

/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "sound/platform_sound.h"
#include "sound/sound_dsound_xbox_packets.h"

/* ---------- constants */

enum
{
	k_maximum_queued_packets = 4
};

/* ---------- classes */

/* A DirectSound stream and the sounds that are queued on it. */
class c_platform_source_datum
{
public:
	bool is_idle_async();
	short get_state();
	void stop();
	void queue_sound(sound_permutation const *sound);
	bool verify_sounds(sound_permutation const *sound, sound_permutation const *queued_sound);
	bool initialize(DSSTREAMDESC *stream_description, short channel_type);
	void dispose();
	void flush();
	void pause_channel();
	void clear_channel();
	void restart_channel();
	void verify_channel();
	bool update_stopped_status(bool force_stop);
	void fill(bool not_in_callback);
	void completion_callback(void *packet_context, unsigned long status, bool paused);

	short m_state;
	short m_queued_packet_count;
	short m_channel_type;
	bool m_properties_valid;
	real m_gain;
	real m_pitch;
	real m_first_person_gain;
	real m_output_3d_gain;
	real m_reverb_damping_factor;
	sound_permutation const *m_sound;
	sound_permutation const *m_queued_sound;
	IDirectSoundStream *m_stream;
	unsigned long m_last_completed_packet_id;
	unsigned long m_last_queued_packet_id;
	c_sound_packet_manager m_packet_manager;
	long m_hardware_synch_id;

private:
	bool can_queue_packets();
	bool fetch_packets();
	bool queue_packet(bool not_in_callback);
	bool packets_available();
	unsigned long get_next_packet_id();
};

#endif // __SOUND_DSOUND_XBOX_SOURCE_H__
