/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_dsound_xbox_packet_controller.h"
#include "sound/sound_dsound_xbox_source.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_dsound_xbox_source.cpp"

#define SAMPLES_PER_SECOND 48000.0f
#define SAMPLES_PER_ENVELOPE_BLOCK 512.0f

/* ---------- public code */

bool c_platform_source_datum::is_idle_async()
{
	bool idle;

	if (m_state == _sound_source_stopping)
	{
		idle = update_stopped_status(false);
	}
	else
	{
		idle = m_state == _sound_source_idle;
	}

	return idle;
}

long c_platform_source_datum::get_state()
{
	return m_state;
}

void c_platform_source_datum::stop()
{
	if (m_state != _sound_source_idle)
	{
		DWORD status;

		m_stream->GetStatus(&status);
		if (status & DSSTREAMSTATUS_PAUSED)
		{
			m_stream->Pause(DSSTREAMPAUSE_RESUME);
		}
		m_stream->FlushEx(0, DSSTREAMFLUSHEX_ASYNC | DSSTREAMFLUSHEX_ENVELOPE);
		m_packet_controller->flush();
		SET_FLAG(m_flags, _platform_source_flushing_bit, true);
	}
}

void c_platform_source_datum::signal_complete()
{
	SET_FLAG(m_flags, _platform_source_finished_bit, true);
}

void c_platform_source_datum::queue_sound(s_sound_permutation_chunk *new_sound)
{
	SET_FLAG(m_flags, _platform_source_finished_bit, false);

	switch (m_state)
	{
	case _sound_source_idle:
	case _sound_source_stopping:
		match_assert(THIS_FILE, 95, m_queued_sound_count==0);
		match_assert(THIS_FILE, 96, m_playing_sound_count==0);
		m_state = _sound_source_playing;
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 102, m_queued_sound_count==1);
		match_assert(THIS_FILE, 103, m_playing_sound_count<=1);
		m_state = _sound_source_full;
		break;

	case _sound_source_full:
		match_vassert(THIS_FILE, 108, false, "cannot queue into a full sound source");
		break;

	default:
		match_vwarn(THIS_FILE, 112, false, "bad DirectSound source state.");
		break;
	}

	if (m_queued_sound_count < k_maximum_queued_sounds)
	{
		sound_cache_sound_add_reference(new_sound);
		m_sound_queue[m_queued_sound_count] = new_sound;
		m_queued_sound_count += 1;
	}

	if (m_playing_sound_count == 0)
	{
		m_packet_controller->notify_first_packet(this);
	}
}

void c_platform_source_datum::dequeue_sound(s_sound_permutation_chunk *finished_sound)
{
	match_assert(THIS_FILE, 141, m_sound_queue[0]==finished_sound);
	match_assert(THIS_FILE, 143, m_playing_sound_count<=m_queued_sound_count);

	m_playing_sound_count -= 1;
	m_queued_sound_count -= 1;
	sound_cache_sound_finished(finished_sound);
	memmove_guarded(&m_sound_queue[0], &m_sound_queue[1], sizeof(m_sound_queue[0]) * m_queued_sound_count, m_sound_queue, sizeof(m_sound_queue));
	csmemset(&m_sound_queue[m_queued_sound_count], 0, sizeof(m_sound_queue[0]) * (NUMBEROF(m_sound_queue) - m_queued_sound_count));

	switch (m_queued_sound_count)
	{
	case 0:
		m_state = _sound_source_stopping;
		break;

	case 1:
		m_state = _sound_source_playing;
		break;

	default:
		match_vassert(THIS_FILE, 164, false, "sound source in bad state");
		break;
	}
}

bool c_platform_source_datum::verify_sounds(s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	return sound == m_sound_queue[0] && queued_sound == m_sound_queue[1];
}

bool c_platform_source_datum::initialize(DSSTREAMDESC *stream_description, c_platform_source_packet_controller *packet_controller, short channel_type)
{
	bool success;
	HRESULT hresult;

	match_assert(THIS_FILE, 185, packet_controller);

	m_packet_controller = packet_controller;
	m_packet_controller->set_owner(this);

	success = false;
	match_vassert(THIS_FILE, 199, !(stream_description->dwFlags & DSSTREAMCAPS_ACCURATENOTIFY), "Sound streams cannot use ACCURATENOTIFY");
	stream_description->dwFlags |= DSSTREAMCAPS_NOCOALESCE;

	hresult = dsound_get()->CreateSoundStream(stream_description, &m_stream, NULL);
	if (SUCCEEDED(hresult))
	{
		success = true;
	}
	else
	{
		dsound_error_internal(hresult, "couldn't create sound stream.");
	}

	/* an original bug: without a check: when the stream could not be created, this can crash */
	m_stream->SetHeadroom(0);

	m_channel_type = channel_type == _sound_channel_source_codec ? _sound_channel_source_stereo : channel_type;
	m_playing_sound_count = 0;
	m_queued_sound_count = 0;
	m_hardware_synch_id = NONE;
	csmemset(m_sound_queue, 0, sizeof(m_sound_queue));

	return success;
}

e_sound_channel_type c_platform_source_datum::get_sound_channel_type() const
{
	return (e_sound_channel_type)m_channel_type;
}

void c_platform_source_datum::dispose()
{
	if (m_stream)
	{
		m_stream->Release();
		m_stream = NULL;
	}
}

void c_platform_source_datum::flush()
{
	match_assert(THIS_FILE, 249, m_state==_sound_source_idle || m_state==_sound_source_stopping);

	if (m_state == _sound_source_stopping)
	{
		while (!update_stopped_status(true))
		{
		}
	}

	if (m_playing_sound_count != 0)
	{
		error(_error_silent, "DirectSound: you're screwed if you try to save and quit -- the devil.");
		m_playing_sound_count = 0;
	}

	if (m_queued_sound_count != 0)
	{
		error(_error_silent, "DirectSound: you're definitely screwed if you try to save and quit -- the devil.");
		m_queued_sound_count = 0;
	}
}

void c_platform_source_datum::initialize_channel(long hardware_synch_id)
{
	m_hardware_synch_id = hardware_synch_id;
	m_start_offset = 0;

	if (m_hardware_synch_id != NONE)
	{
		m_stream->Pause(DSSTREAMPAUSE_PAUSE);
	}
	else
	{
		m_stream->Pause(DSSTREAMPAUSE_RESUME);
	}

	set_envelope(0.0f, 0.1f);
}

void c_platform_source_datum::pause_channel()
{
	set_envelope(0.0f, 0.25f);

	if (m_state == _sound_source_stopping)
	{
		while (!update_stopped_status(true))
		{
		}
	}

	stop();
}

void c_platform_source_datum::prepare_for_unpause(long start_offset)
{
	m_start_offset = MAX(start_offset, 0);

	if (m_hardware_synch_id != NONE)
	{
		m_stream->Pause(DSSTREAMPAUSE_PAUSE);
	}

	set_envelope(0.1f, 0.1f);
}

void c_platform_source_datum::set_envelope(real attack_time, real release_time)
{
	DSENVELOPEDESC envelope = { 0 };

	envelope.dwEG = DSEG_AMPLITUDE;
	envelope.dwMode = DSEG_MODE_ATTACK;
	envelope.dwAttack = (DWORD)(SAMPLES_PER_SECOND * attack_time / SAMPLES_PER_ENVELOPE_BLOCK);
	envelope.dwRelease = (DWORD)(SAMPLES_PER_SECOND * release_time / SAMPLES_PER_ENVELOPE_BLOCK);
	envelope.dwSustain = DSEG_SUSTAIN_MAX;

	m_stream->SetEG(&envelope);
}

void c_platform_source_datum::clear_channel()
{
	match_warn(THIS_FILE, 347, TEST_BIT(k_needs_packet_states, m_state) || m_state!=_sound_source_idle || (m_queued_sound_count==0 && m_playing_sound_count==0));

	disable_busy_wait_warning(true);
	SET_FLAG(m_flags, _platform_source_flushing_bit, true);
	update_stopped_status(true);
	disable_busy_wait_warning(false);

	m_gain_db = k_minimum_sound_gain_db;
}

void c_platform_source_datum::restart_channel()
{
}

void c_platform_source_datum::verify_channel()
{
	switch (m_state)
	{
	case _sound_source_idle:
	case _sound_source_stopping:
		match_assert(THIS_FILE, 376, m_queued_sound_count==0);
		match_assert(THIS_FILE, 377, m_playing_sound_count==0);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 381, m_queued_sound_count==1);
		match_assert(THIS_FILE, 382, m_playing_sound_count<=1);
		break;

	case _sound_source_full:
		match_assert(THIS_FILE, 386, m_queued_sound_count==2);
		match_assert(THIS_FILE, 387, m_playing_sound_count<=2);
		break;

	default:
		match_vassert(THIS_FILE, 391, false, "bad DirectSound source state.");
		break;
	}
}

bool c_platform_source_datum::update_stopped_status(bool force_stop)
{
	bool stopped = false;
	DWORD status;

	match_assert(THIS_FILE, 403, force_stop || m_state==_sound_source_stopping);

	m_stream->GetStatus(&status);
	stopped = !(status & DSSTREAMSTATUS_PLAYING);

	if (stopped || force_stop)
	{
		if (force_stop)
		{
			disable_busy_wait_warning(true);
		}
		m_stream->Flush();
		if (force_stop)
		{
			disable_busy_wait_warning(false);
		}
		m_packet_controller->flush();

		match_assert(THIS_FILE, 427, m_playing_sound_count==0);

		m_state = _sound_source_idle;
		release_sound_data();
		SET_FLAG(m_flags, _platform_source_flushing_bit, false);
	}

	return stopped || force_stop;
}

bool c_platform_source_datum::can_queue_packets()
{
	bool result = false;

	if (TEST_BIT(k_needs_packet_states, m_state))
	{
		DWORD status;
		HRESULT hresult = m_stream->GetStatus(&status);

		if (SUCCEEDED(hresult))
		{
			result = (status & DSSTREAMSTATUS_READY) != 0;
		}
		else
		{
			error(_error_silent, "DSOUND(%x): couldn't get channel status.", hresult);
		}
	}

	return result;
}

void c_platform_source_datum::fill()
{
	bool packets_queued = false;

	while (can_queue_packets())
	{
		if (queue_packet(packets_queued))
		{
			packets_queued = true;
		}
		else
		{
			break;
		}
	}

	if (packets_queued)
	{
		m_stream->Discontinuity();
	}
}

bool c_platform_source_datum::queue_packet(bool more_packets_queued)
{
	bool success = false;

	if (m_packet_controller->more_sound_data_available(this, more_packets_queued))
	{
		XMEDIAPACKET packet;

		if (m_packet_controller->acquire_packet(this, &packet))
		{
			HRESULT hresult = m_stream->Process(&packet, NULL);

			success = SUCCEEDED(hresult);
			if (success)
			{
				m_packet_controller->success_packet(this, &packet);
			}
			else
			{
				m_packet_controller->failed_packet(this, &packet);
			}
		}
	}

	return success;
}

void c_platform_source_datum::debug_sound_cache(c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 519, m_playing_sound_count<=m_queued_sound_count);

	for (long queue_index = 0; queue_index < m_queued_sound_count; queue_index++)
	{
		debugger->add_reference(m_sound_queue[queue_index]);
	}

	m_packet_controller->debug_hardware_references(this, debugger);
}

void c_platform_source_datum::completion_callback(void *packet_context, unsigned long status)
{
	m_packet_controller->finished_packet(this, packet_context, status);

	if (status == XMEDIAPACKET_STATUS_SUCCESS && !flushing() && !finished())
	{
		fill();
	}

	if (status == XMEDIAPACKET_STATUS_SUCCESS || status == XMEDIAPACKET_STATUS_FLUSHED)
	{
	}
	else if (status == XMEDIAPACKET_STATUS_FAILURE)
	{
		error(_error_silent, "DSOUND: completion status is failure.");
	}
	else if (status == XMEDIAPACKET_STATUS_PENDING)
	{
		error(_error_silent, "DSOUND: completion status is pending.");
	}
	else
	{
		error(_error_silent, "DSOUND: completion status is undefined.");
	}
}

void c_platform_source_datum::release_sound_data()
{
	while (m_queued_sound_count > 0)
	{
		sound_cache_sound_finished(m_sound_queue[m_queued_sound_count - 1]);
		m_queued_sound_count -= 1;
	}
}
