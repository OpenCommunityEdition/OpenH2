/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_dsound_xbox_source.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_dsound_xbox_source.cpp"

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

short c_platform_source_datum::get_state()
{
	return m_state;
}

void c_platform_source_datum::stop()
{
	m_sound = NULL;
	m_queued_sound = NULL;

	if (m_state != _sound_source_idle)
	{
		match_warn(THIS_FILE, 51, m_state!=_sound_source_stopping);

		m_stream->FlushEx(0, DSSTREAMFLUSHEX_ASYNC | DSSTREAMFLUSHEX_ENVELOPE);
		m_state = _sound_source_stopping;
	}
}

void c_platform_source_datum::queue_sound(sound_permutation const *sound)
{
	static profile_section profile_section_sound_source_pm_queue_sound = { "sound_source_pm_queue_sound", NONE, true };
	static profile_section profile_section_sound_source_fill = { "sound_source_fill", NONE, true };
	static profile_section profile_section_sound_source_verify = { "sound_source_verify", NONE, true };

	profile_enter(profile_section_sound_source_pm_queue_sound);
	m_packet_manager.queue_sound_permutation(sound, m_state);
	profile_exit(profile_section_sound_source_pm_queue_sound);

	switch (m_state)
	{
		case _sound_source_idle:
		{
			m_state = _sound_source_playing;
			m_sound = sound;

			if (m_queued_packet_count)
			{
				match_vwarn(THIS_FILE, 77, false, NULL);
			}

			m_queued_packet_count = 0;

			profile_enter(profile_section_sound_source_fill);
			fill(true);
			profile_exit(profile_section_sound_source_fill);
			break;
		}
		case _sound_source_playing:
		{
			m_state = _sound_source_full;
			m_queued_sound = sound;
			break;
		}
		case _sound_source_full:
		{
			m_queued_sound = sound;
			break;
		}
		default:
		{
			match_vwarn(THIS_FILE, 98, false, "bad DirectSound source state.");
			break;
		}
	}

	profile_enter(profile_section_sound_source_verify);
	match_assert(THIS_FILE, 102, m_packet_manager.verify_sound_permutations(m_sound, m_queued_sound));
	profile_exit(profile_section_sound_source_verify);
}

bool c_platform_source_datum::verify_sounds(sound_permutation const *sound, sound_permutation const *queued_sound)
{
	return m_packet_manager.verify_sound_permutations(m_sound, m_queued_sound) && sound == m_sound && queued_sound == m_queued_sound;
}

bool c_platform_source_datum::initialize(DSSTREAMDESC *stream_description, short channel_type)
{
	bool success = false;
	HRESULT hresult;

	m_channel_type = channel_type;
	m_sound = NULL;
	m_queued_sound = NULL;

	hresult = ((IDirectSound *)dsound_get())->CreateSoundStream(stream_description, &m_stream, NULL);

	if (SUCCEEDED(hresult))
	{
		success = true;
	}
	else
	{
		dsound_error_internal(hresult, "couldn't create sound stream.");
	}

	m_stream->SetHeadroom(0);

	{
		DSENVELOPEDESC envelope = { 0 };

		envelope.dwEG = DSEG_AMPLITUDE;
		envelope.dwMode = DSEG_MODE_HOLD;
		envelope.dwAttack = 9;
		envelope.dwRelease = 9;
		envelope.dwSustain = 255;
		m_stream->SetEG(&envelope);
	}

	m_packet_manager.initialize((char)stream_description->lpwfxFormat->nChannels);
	m_last_completed_packet_id = NONE;
	m_last_queued_packet_id = NONE;

	return success;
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
	match_assert(THIS_FILE, 176, m_state==_sound_source_idle || m_state==_sound_source_stopping);

	if (m_state == _sound_source_stopping)
	{
		while (!update_stopped_status(true))
		{
		}
	}

	if (m_queued_packet_count)
	{
		m_queued_packet_count = 0;
	}

	m_packet_manager.reset();
}

void c_platform_source_datum::pause_channel()
{
	if (m_state == _sound_source_stopping)
	{
		while (!update_stopped_status(true))
		{
		}
	}

	if (TEST_MASK(k_needs_packet_states, FLAG(m_state)))
	{
		m_stream->Discontinuity();
	}
}

void c_platform_source_datum::clear_channel()
{
	if (TEST_MASK(k_needs_packet_states, FLAG(m_state)))
	{
		m_stream->Flush();
		m_gain = 0.0f;
	}
}

void c_platform_source_datum::restart_channel()
{
	if (m_queued_packet_count)
	{
		m_queued_packet_count = 0;
	}

	if (TEST_MASK(k_needs_packet_states, FLAG(m_state)))
	{
		m_packet_manager.reset_state(m_last_completed_packet_id, m_sound, m_queued_sound, &m_last_queued_packet_id);
		fill(true);
	}
}

void c_platform_source_datum::verify_channel()
{
	match_assert(THIS_FILE, 261, m_packet_manager.verify_sound_permutations(m_sound, m_queued_sound));
}

bool c_platform_source_datum::update_stopped_status(bool force_stop)
{
	bool stopped = false;
	DWORD status;

	match_assert(THIS_FILE, 270, m_state==_sound_source_stopping);

	m_stream->GetStatus(&status);
	stopped = !(status & DSSTREAMSTATUS_PLAYING);

	if (stopped || force_stop)
	{
		m_stream->Flush();
		m_stream->SetOutputBuffer(NULL);
		m_hardware_synch_id = NONE;
		m_state = _sound_source_idle;
		m_packet_manager.reset();
		m_last_completed_packet_id = NONE;
		m_last_queued_packet_id = NONE;
	}

	return stopped || force_stop;
}

bool c_platform_source_datum::can_queue_packets()
{
	bool result = false;

	if (TEST_MASK(k_needs_packet_states, FLAG(m_state)))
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

bool c_platform_source_datum::fetch_packets()
{
	return false;
}

void c_platform_source_datum::fill(bool not_in_callback)
{
	while (can_queue_packets())
	{
		if (queue_packet(not_in_callback))
		{
		}
		else
		{
			break;
		}
	}

	if (not_in_callback)
	{
		fetch_packets();
	}
}

bool c_platform_source_datum::queue_packet(bool not_in_callback)
{
	bool success = false;

	if (m_queued_packet_count < k_maximum_queued_packets && packets_available())
	{
		unsigned long packet_id = get_next_packet_id();

		if (packet_id != NONE && m_packet_manager.packet_is_available(packet_id))
		{
			s_sound_packet sound_packet;
			XMEDIAPACKET packet;
			HRESULT hresult;

			m_packet_manager.acquire_sound_packet(packet_id, &sound_packet);
			packet.pvBuffer = sound_packet.data;
			packet.pdwCompletedSize = NULL;
			packet.pdwStatus = NULL;
			packet.pContext = (void *)packet_id;
			packet.prtTimestamp = NULL;
			packet.dwMaxSize = sound_packet.size;

			if (!sound_packet.more_packets && m_state == _sound_source_full)
			{
				m_state = _sound_source_playing;
				m_sound = m_queued_sound;
				m_queued_sound = NULL;
			}

			if (packet.dwMaxSize)
			{
				hresult = m_stream->Process(&packet, NULL);

				if (SUCCEEDED(hresult))
				{
					m_last_queued_packet_id = packet_id;
					m_queued_packet_count += 1;
					success = true;
				}
				else
				{
					m_packet_manager.release_sound_packet(packet_id, true);
					error(_error_silent, "DSOUND(%x): couldn't queue sound packet.", hresult);
				}
			}

			if (m_packet_manager.packet_id_is_last(m_last_queued_packet_id))
			{
				if (sound_packet.more_packets)
				{
					error(_error_silent, "stream is going to starve... :(");
				}

				m_stream->Discontinuity();
			}
		}
	}

	return success;
}

bool c_platform_source_datum::packets_available()
{
	return m_last_queued_packet_id == NONE || !m_packet_manager.packet_id_is_last(m_last_queued_packet_id);
}

unsigned long c_platform_source_datum::get_next_packet_id()
{
	unsigned long packet_id = NONE;

	if (m_last_queued_packet_id == NONE)
	{
		packet_id = m_packet_manager.request_first_packet_id();
	}
	else
	{
		packet_id = m_packet_manager.request_next_packet_id(m_last_queued_packet_id);
	}

	return packet_id;
}

void c_platform_source_datum::completion_callback(void *packet_context, unsigned long status, bool paused)
{
	unsigned long packet_id = (unsigned long)packet_context;

	if (status == XMEDIAPACKET_STATUS_SUCCESS || status == XMEDIAPACKET_STATUS_FLUSHED)
	{
		m_queued_packet_count -= 1;
		m_packet_manager.release_sound_packet(packet_id, !paused);
		m_last_completed_packet_id = packet_id;

		if (!paused)
		{
			if (!m_queued_packet_count)
			{
				m_hardware_synch_id = NONE;
				m_state = _sound_source_idle;
				m_packet_manager.reset();
				m_last_completed_packet_id = NONE;
				m_last_queued_packet_id = NONE;
			}
			else if (status != XMEDIAPACKET_STATUS_FLUSHED)
			{
				fill(false);
			}
		}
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
