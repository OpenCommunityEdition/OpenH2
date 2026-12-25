/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_engine_xbox.h"
#include "networking/online/voice_xbox.h"
#include "sound/platform_sound_effects_xbox.h"

#include <stdarg.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\online\\voice_engine_xbox.cpp"

enum
{
	k_max_remote_talkers = 30,
	k_max_compressed_buffers = 5,
	k_max_voice_chat_remote_talkers = 15,
	k_voice_effects_start_index = 11,
	k_voice_out_of_sync_threshold = 32,
	k_voice_mail_header_size = 92,
};

/* ---------- prototypes */

static _XUID fake_xuid(long player_index);

/* ---------- globals */

static XHV_PROCESSING_MODE const k_xhv_processing_modes[k_number_of_voice_processing_modes] =
{
	_xhv_inactive_mode,
	_xhv_loopback_mode,
	_xhv_voicechat_mode,
	_xhv_voicemail_mode,
};

/* ---------- code */

c_xbox_voice_engine::c_xbox_voice_engine()
{
	m_initialized = false;
	m_xhv_engine = NULL;
}

void c_xbox_voice_engine::initialize(
	e_voice_engine_configuration configuration)
{
	match_assert(THIS_FILE, 73, configuration != _voice_engine_configuration_none);

	if (!m_initialized)
	{
		m_xhv_engine = NULL;
		m_configuration = configuration;
		initialize_voice_masks();
		initialize_controller_processing_modes();
		m_initialized = initialize_xhv();
	}
}

void c_xbox_voice_engine::dispose()
{
	if (m_initialized)
	{
		for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			long hr = m_xhv_engine->UnregisterLocalTalker(controller_index);
			if (SUCCEEDED(hr))
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: UnregisterLocalTalker() successful for controller #%d", controller_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: UnregisterLocalTalker() failed w/ 0x%08lX for controller [#%d]", hr, controller_index));
			}
		}

		if (TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
		{
			unregister_all_remote_talkers();
		}

		if (m_xhv_engine != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("Release", 106);
			m_xhv_engine->Release();
			xbox_memory_consumer_end();

			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV voice engine released"));

			m_xhv_engine = NULL;
		}
	}

	m_initialized = false;
}

bool c_xbox_voice_engine::initialized()
{
	return m_initialized;
}

void c_xbox_voice_engine::update()
{
	if (m_initialized)
	{
		csmemset(m_local_player_is_talking, 0, sizeof(m_local_player_is_talking));

		DEBUG_XBOX_MEMORY_CONSUMER("DoWork", 134);
		platform_sound_set_dsp_image_protection(true);
		long hr = m_xhv_engine->DoWork();
		platform_sound_set_dsp_image_protection(false);
		xbox_memory_consumer_end();

		if (!SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:voice: XHV DoWork() failed w/ error 0x%08lX", hr));
		}
	}
}

bool c_xbox_voice_engine::local_talker_voice_device_connected(
	e_controller_index controller_index)
{
	bool result = false;

	match_assert(THIS_FILE, 166, controller_index<k_number_of_controllers);

	if (m_initialized)
	{
		result = m_voice_device_connected[controller_index];
	}

	return result;
}

bool c_xbox_voice_engine::write_remote_talkers_to_string(
	c_static_string<256> *buffer)
{
	bool result = false;

	match_assert(THIS_FILE, 182, buffer);

	buffer->clear();

	if (m_initialized && TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
	{
		_XUID xuids[k_max_remote_talkers];
		dword num_remote_talkers;

		DEBUG_XBOX_MEMORY_CONSUMER("GetRemoteTalkers", 180);
		long hr = m_xhv_engine->GetRemoteTalkers(&num_remote_talkers, xuids);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			word remote_talker_mask = 0;

			buffer->print("rem.(%d):", num_remote_talkers);

			for (dword index = 0; index < num_remote_talkers; index++)
			{
				long player_index = (long)xuids[index].qwUserID;
				SET_FLAG(remote_talker_mask, player_index, true);
			}

			for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
			{
				buffer->append_print("%s", TEST_FLAG(remote_talker_mask, player_index) ? "1" : "0");
			}

			result = true;
		}
	}

	return result;
}

bool c_xbox_voice_engine::remote_game_player_has_voice(
	long player_index)
{
	bool result = false;

	if (m_initialized && TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
	{
		_XUID xuids[k_max_remote_talkers];
		dword num_remote_talkers;

		DEBUG_XBOX_MEMORY_CONSUMER("GetRemoteTalkers", 221);
		long hr = m_xhv_engine->GetRemoteTalkers(&num_remote_talkers, xuids);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			_XUID target_xuid = fake_xuid(player_index);

			for (dword index = 0; !result && index < num_remote_talkers; index++)
			{
				result = target_xuid.qwUserID == xuids[index].qwUserID &&
					(target_xuid.dwUserFlags & XONLINE_USER_GUEST_MASK) == (xuids[index].dwUserFlags & XONLINE_USER_GUEST_MASK);
			}
		}
	}

	return result;
}

static _XUID fake_xuid(
	long player_index)
{
	_XUID xuid;

	csmemset(&xuid, 0, sizeof(xuid));
	xuid.qwUserID = player_index;

	return xuid;
}

bool c_xbox_voice_engine::remote_player_is_talking(
	long player_index)
{
	bool result = false;

	if (m_initialized && TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
	{
		DEBUG_XBOX_MEMORY_CONSUMER("IsTalking", 247);
		result = m_xhv_engine->IsTalking(fake_xuid(player_index)) == 0 ? false : true;
		xbox_memory_consumer_end();
	}

	return result;
}

bool c_xbox_voice_engine::local_player_is_talking(
	e_controller_index controller_index)
{
	bool result = false;

	match_assert(THIS_FILE, 272, IN_RANGE(controller_index, _controller0, _controller3));

	if (m_initialized)
	{
		result = m_local_player_is_talking[controller_index];
	}

	return result;
}

bool c_xbox_voice_engine::voice_mail_active(
	e_controller_index controller_index)
{
	bool result = false;

	match_assert(THIS_FILE, 287, IN_RANGE(controller_index, _controller0, _controller3));

	if (m_initialized)
	{
		result = m_voice_mail_active[controller_index];
	}

	return result;
}

void c_xbox_voice_engine::local_talker_set_processing_mode(
	e_controller_index controller_index,
	e_voice_processing_mode mode)
{
	match_assert(THIS_FILE, 301, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 302, mode<k_number_of_voice_processing_modes);

	if (m_initialized)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("SetProcessingMode", 296);
		long hr = m_xhv_engine->SetProcessingMode(controller_index, k_xhv_processing_modes[mode]);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV SetProcessingMode succeeded for controller #%d", controller_index));

			m_controller_processing_modes[controller_index] = mode;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV SetProcessingMode() failed w/ 0x%08lX for controller [#%ld]", hr, controller_index));
		}
	}
}

e_voice_processing_mode c_xbox_voice_engine::local_talker_get_processing_mode(
	e_controller_index controller_index)
{
	match_assert(THIS_FILE, 330, controller_index<k_number_of_controllers);

	return m_initialized ? m_controller_processing_modes[controller_index] : _voice_processing_mode_inactive;
}

void c_xbox_voice_engine::local_talker_set_voice_mask(
	e_controller_index controller_index,
	s_voice_mask const *voice_mask)
{
	match_assert(THIS_FILE, 339, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 340, voice_mask!=NULL);

	if (m_initialized)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("SetVoiceMask", 334);
		long hr = m_xhv_engine->SetVoiceMask(controller_index, &voice_mask->xhv_voice_mask);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			csmemcpy(&m_voice_masks[controller_index], voice_mask, sizeof(s_voice_mask));

			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV SetVoiceMask succeeded for controller #%d", controller_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice XHV SetVoiceMask() failed w/ 0x%08lX for controller [#%ld]", hr, controller_index));
		}
	}
}

void c_xbox_voice_engine::local_talker_get_voice_mask(
	e_controller_index controller_index,
	s_voice_mask *voice_mask)
{
	match_assert(THIS_FILE, 368, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 369, voice_mask!=NULL);

	if (m_initialized)
	{
		csmemcpy(voice_mask, &m_voice_masks[controller_index], sizeof(s_voice_mask));
	}
	else
	{
		voice_mask->xhv_voice_mask.fRoboticValue = XHV_VOICE_MASK_PARAM_DISABLED;
		voice_mask->xhv_voice_mask.fWhisperValue = XHV_VOICE_MASK_PARAM_DISABLED;
		voice_mask->xhv_voice_mask.fPitchScale = XHV_VOICE_MASK_PARAM_DISABLED;
		voice_mask->xhv_voice_mask.fSpecEnergyWeight = XHV_VOICE_MASK_PARAM_DISABLED;
	}
}

void c_xbox_voice_engine::set_playback_priority(
	long source_player_index,
	long destination_index,
	long priority)
{
	match_assert(THIS_FILE, 388, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 389, IN_RANGE(destination_index, _controller0, _controller3) || (destination_index == XHV_PLAYBACK_TO_SPEAKERS));
	match_assert(THIS_FILE, 391, IN_RANGE(priority, XHV_PLAYBACK_PRIORITY_MAX, XHV_PLAYBACK_PRIORITY_MIN) || (priority == XHV_PLAYBACK_PRIORITY_NEVER));

	if (m_initialized)
	{
		m_xhv_engine->SetPlaybackPriority(fake_xuid(source_player_index), destination_index, priority);
	}
}

void c_xbox_voice_engine::set_mix_bin_mapping(
	long source_player_index,
	long destination_index,
	_DSMIXBINS const *mix_bin)
{
	match_assert(THIS_FILE, 406, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 407, IN_RANGE(destination_index, _controller0, _controller3) || (destination_index == XHV_PLAYBACK_TO_SPEAKERS));
	match_assert(THIS_FILE, 408, mix_bin);

	if (m_initialized)
	{
		m_xhv_engine->SetMixBinMapping(fake_xuid(source_player_index), destination_index, mix_bin);
	}
}

void c_xbox_voice_engine::set_mix_bin_volumes(
	long source_player_index,
	_DSMIXBINS const *mix_bin)
{
	match_assert(THIS_FILE, 422, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 423, mix_bin);

	if (m_initialized)
	{
		long hr = m_xhv_engine->SetMixBinVolumes(fake_xuid(source_player_index), mix_bin);
		if (!SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:xbox_voice: failed in SetMixBinVolumes"));
		}
	}
}

void c_xbox_voice_engine::unregister_all_remote_talkers()
{
	if (m_initialized && TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
	{
		_XUID xuids[k_max_remote_talkers];
		dword num_remote_talkers;

		DEBUG_XBOX_MEMORY_CONSUMER("GetRemoteTalkers", 435);
		long hr = m_xhv_engine->GetRemoteTalkers(&num_remote_talkers, xuids);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			for (dword index = 0; index < num_remote_talkers; index++)
			{
				long player_index = (long)xuids[index].qwUserID;
				toggle_chat_to_game_player(player_index, false);
			}
		}
	}
}

bool c_xbox_voice_engine::toggle_chat_to_game_player(
	long player_index,
	bool enable)
{
	bool result = false;

	if (m_initialized && TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
	{
		long hr;

		if (enable)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("RegisterRemoteTalker", 466);
			hr = m_xhv_engine->RegisterRemoteTalker(fake_xuid(player_index));
			xbox_memory_consumer_end();

			if (SUCCEEDED(hr))
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV RegisterRemoteTalker succeeded"));
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV RegisterRemoteTalker failed [0x%08lX], remote player %d", hr, player_index));
			}
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("UnregisterRemoteTalker", 482);
			hr = m_xhv_engine->UnregisterRemoteTalker(fake_xuid(player_index));
			xbox_memory_consumer_end();

			if (SUCCEEDED(hr))
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV UnregisterRemoteTalker succeeded"));
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV UnregisterRemoteTalker failed w/ 0x%08lX", hr));
			}
		}
	}

	return result;
}

void c_xbox_voice_engine::queue_received_packet(
	long player_index,
	void *audio_data,
	long size)
{
	match_assert(THIS_FILE, 518, audio_data!=NULL);
	match_assert(THIS_FILE, 519, size>0);

	if (m_initialized)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("SubmitIncomingVoicePacket", 513);
		long hr = m_xhv_engine->SubmitIncomingVoicePacket(fake_xuid(player_index), audio_data, size);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHV SubmitIncomingVoicePacket succeeded"));
		}
		else
		{
			unsigned long crc = 0;
			c_static_string<128> modes;

			crc_new(&crc);
			crc_checksum_buffer(&crc, audio_data, size);

			modes.set("voice_modes:");
			for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
				controller_index != k_no_controller;
				controller_index = user_interface_controller_get_next_controller(controller_index))
			{
				e_voice_processing_mode mode = local_talker_get_processing_mode(controller_index);
				modes.append_print("(c#%d %d)", controller_index, mode);
			}

			NETWORK_EVENT(_network_event_level_error, (
				"online:voice: XHV SubmitIncomingVoicePacket failed [0x%08lX %d %d crc:0x%08lX %s]",
				hr,
				player_index,
				size,
				crc,
				modes.get_string()));
		}
	}
}

void c_xbox_voice_engine::voice_mail_playback_begin(
	e_controller_index controller_index,
	void const *buffer,
	long buffer_size,
	bool play_to_speaker)
{
	match_assert(THIS_FILE, 570, 0<=controller_index && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 571, buffer!=NULL);
	match_assert(THIS_FILE, 572, buffer_size>0);

	if (m_initialized &&
		local_talker_get_processing_mode(controller_index) == _voice_processing_mode_voicemail &&
		voice_message_header_valid(buffer, buffer_size))
	{
		bool can_play = true;
		if (!play_to_speaker)
		{
			can_play = local_talker_voice_device_connected(controller_index);
		}

		if (can_play)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("VoiceMailPlay", 574);
			long hr = m_xhv_engine->VoiceMailPlay(controller_index, buffer_size, (byte const *)buffer, play_to_speaker);
			xbox_memory_consumer_end();

			if (SUCCEEDED(hr))
			{
				console_printf(
					"voice mail playback started (controller #%d, %d bytes) %s",
					controller_index,
					buffer_size,
					play_to_speaker ? "to speaker" : "to headset");
				m_voice_mail_active[controller_index] = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV VoiceMailPlay failed w/ [0x%08lX] for controller [#%d]", hr, controller_index));
			}
		}
	}
}

void c_xbox_voice_engine::voice_mail_playback_end(
	e_controller_index controller_index)
{
	match_assert(THIS_FILE, 613, 0<=controller_index && controller_index<k_number_of_controllers);

	if (m_initialized && local_talker_get_processing_mode(controller_index) == _voice_processing_mode_voicemail)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("VoiceMailStop", 605);
		long hr = m_xhv_engine->VoiceMailStop(controller_index);
		xbox_memory_consumer_end();

		if (!SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV VoiceMailStop failed w/ 0x%08lX for controller [#%d]", hr, controller_index));
		}
	}

	m_voice_mail_active[controller_index] = false;
}

long c_xbox_voice_engine::voice_mail_calculate_required_buffer_size_for_message(
	long duration_milliseconds)
{
	long result = 0;

	if (m_initialized)
	{
		result = ((duration_milliseconds * 2 * 625) / 1000) + k_voice_mail_header_size;
	}

	return result;
}

void c_xbox_voice_engine::voice_mail_recording_start(
	e_controller_index controller_index,
	long maximum_message_time_milliseconds,
	void *buffer,
	long buffer_size,
	dword *out_buffer_size,
	dword *out_duration_milliseconds)
{
	match_assert(THIS_FILE, 654, 0<=controller_index && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 656, k_minimum_voice_message_duration_milliseconds<=maximum_message_time_milliseconds && maximum_message_time_milliseconds<=k_maximum_voice_message_duration_milliseconds);
	match_assert(THIS_FILE, 657, buffer!=NULL);
	match_assert(THIS_FILE, 658, buffer_size>=voice_mail_calculate_required_buffer_size_for_message(maximum_message_time_milliseconds));
	match_assert(THIS_FILE, 659, out_buffer_size!=NULL);
	match_assert(THIS_FILE, 660, out_duration_milliseconds!=NULL);

	*out_buffer_size = 0;
	*out_duration_milliseconds = 0;
	csmemset(buffer, 0, buffer_size);

	if (m_initialized &&
		local_talker_get_processing_mode(controller_index) == _voice_processing_mode_voicemail &&
		local_talker_voice_device_connected(controller_index))
	{
		m_voice_mail_out_buffer_sizes[controller_index] = NULL;
		m_voice_mail_out_durations[controller_index] = NULL;

		DEBUG_XBOX_MEMORY_CONSUMER("VoiceMailRecord", 656);
		long hr = m_xhv_engine->VoiceMailRecord(controller_index, maximum_message_time_milliseconds, buffer_size, (byte *)buffer);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			m_voice_mail_out_buffer_sizes[controller_index] = out_buffer_size;
			m_voice_mail_out_durations[controller_index] = out_duration_milliseconds;
			m_voice_mail_active[controller_index] = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV VoiceMailRecord failed w/ 0x%08lX for controller [#%d]", hr, controller_index));
		}
	}
}

void c_xbox_voice_engine::voice_mail_recording_stop(
	e_controller_index controller_index)
{
	match_assert(THIS_FILE, 700, 0<=controller_index && controller_index<k_number_of_controllers);

	if (m_initialized &&
		local_talker_get_processing_mode(controller_index) == _voice_processing_mode_voicemail &&
		local_talker_voice_device_connected(controller_index))
	{
		DEBUG_XBOX_MEMORY_CONSUMER("VoiceMailStop", 687);
		long hr = m_xhv_engine->VoiceMailStop(controller_index);
		xbox_memory_consumer_end();

		if (!SUCCEEDED(hr))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV VoiceMailStop failed w/ 0x%08lX for controller [#%d]", hr, controller_index));
		}
	}

	m_voice_mail_active[controller_index] = false;
}

long __stdcall c_xbox_voice_engine::CommunicatorStatusUpdate(
	dword dwPort,
	_XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus)
{
	match_assert(THIS_FILE, 726, dwPort<k_number_of_controllers);

	if (communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_INSERTED)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("online:voice: voice device connected to controller #%d", dwPort));
		m_voice_device_connected[dwPort] = true;
	}
	else if (communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_REMOVED)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("online:voice: voice device disconnected from controller #%d", dwPort));
		m_voice_device_connected[dwPort] = false;
	}

	return 0;
}

long __stdcall c_xbox_voice_engine::LocalChatDataReady(
	dword dwPort,
	dword dwSize,
	void *pData)
{
	match_assert(THIS_FILE, 748, 0<=dwPort && dwPort<k_number_of_controllers);

	if (dwSize > 0)
	{
		m_local_player_is_talking[dwPort] = true;
		network_queue_local_voice_packet_for_sending((e_controller_index)dwPort, pData, dwSize);
	}

	return 0;
}

long __stdcall c_xbox_voice_engine::MicrophoneRawDataReady(
	dword dwLocalPort,
	dword dwSize,
	void *pData,
	int *pVoiceDetected)
{
	return E_NOTIMPL;
}

long __stdcall c_xbox_voice_engine::SpeechRecognized(
	dword dwLocalPort,
	_XHV_SR_ITEM *pSRArray,
	dword dwSRItemsCount)
{
	return E_NOTIMPL;
}

long __stdcall c_xbox_voice_engine::VoiceMailDataReady(
	dword dwLocalPort,
	dword dwDuration,
	dword dwSize)
{
	console_printf("%ld bytes of voice mail data (%ld ms) is ready on controller #%d", dwSize, dwDuration, dwLocalPort);

	if (m_voice_mail_out_buffer_sizes[dwLocalPort] != NULL)
	{
		*m_voice_mail_out_buffer_sizes[dwLocalPort] = dwSize;
	}

	if (m_voice_mail_out_durations[dwLocalPort] != NULL)
	{
		*m_voice_mail_out_durations[dwLocalPort] = dwDuration;
	}

	m_voice_mail_active[dwLocalPort] = false;

	return 0;
}

long __stdcall c_xbox_voice_engine::VoiceMailStopped(
	dword dwLocalPort)
{
	console_printf("voice mail stopped on controller #%d", dwLocalPort);

	match_assert(THIS_FILE, 810, dwLocalPort<NUMBEROF(m_voice_mail_active));

	m_voice_mail_active[dwLocalPort] = false;

	return 0;
}

void c_xbox_voice_engine::initialize_voice_masks()
{
	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		m_voice_masks[controller_index].xhv_voice_mask.fRoboticValue = XHV_VOICE_MASK_PARAM_DISABLED;
		m_voice_masks[controller_index].xhv_voice_mask.fWhisperValue = XHV_VOICE_MASK_PARAM_DISABLED;
		m_voice_masks[controller_index].xhv_voice_mask.fPitchScale = XHV_VOICE_MASK_PARAM_DISABLED;
		m_voice_masks[controller_index].xhv_voice_mask.fSpecEnergyWeight = XHV_VOICE_MASK_PARAM_DISABLED;
	}
}

void c_xbox_voice_engine::initialize_controller_processing_modes()
{
	e_controller_index controller_index = k_no_controller;
	e_voice_processing_mode processing_mode = _voice_processing_mode_inactive;

	switch (m_configuration)
	{
	case _voice_engine_configuration_voice_mail:
		processing_mode = _voice_processing_mode_voicemail;
		break;

	case _voice_engine_configuration_voice_chat:
		processing_mode = _voice_processing_mode_voicechat;
		break;

	default:
		match_vassert(THIS_FILE, 847, false, "invalid processing mode");
		match_unreachable(THIS_FILE, 848);
		break;
	}

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		m_controller_processing_modes[controller_index] = processing_mode;
	}
}

bool c_xbox_voice_engine::initialize_xhv_runtime_params(
	_XHV_RUNTIME_PARAMS *xhv_runtime_params)
{
	bool success = false;
	_DSEFFECTIMAGEDESC *effects_image = platform_sound_xbox_get_effect_image();

	if (effects_image == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to get the effects image from platform_sound_xbox_get_effect_image()"));
	}
	else
	{
		dword remote_talkers = 0;
		dword max_compressed_buffers = 0;

		match_assert(THIS_FILE, 877, xhv_runtime_params);

		csmemset(xhv_runtime_params, 0, sizeof(_XHV_RUNTIME_PARAMS));

		if (m_configuration == _voice_engine_configuration_voice_chat)
		{
			remote_talkers = k_max_voice_chat_remote_talkers;
			max_compressed_buffers = k_max_compressed_buffers;
		}

		xhv_runtime_params->dwMaxLocalTalkers = k_number_of_controllers;
		xhv_runtime_params->dwMaxRemoteTalkers = remote_talkers;
		xhv_runtime_params->dwMaxCompressedBuffers = max_compressed_buffers;
		xhv_runtime_params->dwFlags = 0;
		xhv_runtime_params->pEffectImageDesc = effects_image;
		xhv_runtime_params->dwEffectsStartIndex = k_voice_effects_start_index;
		xhv_runtime_params->dwOutOfSyncThreshold = k_voice_out_of_sync_threshold;
		xhv_runtime_params->bCustomVADProvided = 0;
		xhv_runtime_params->bHeadphoneAlwaysOn = 0;

		success = true;
	}

	return success;
}

void c_xbox_voice_engine::initialize_configuration_processing_mode_mask()
{
	m_voice_engine_configuration_processing_mode_mask = 0;

	switch (m_configuration)
	{
	case _voice_engine_configuration_voice_mail:
		m_voice_engine_configuration_processing_mode_mask =
			FLAG(_voice_processing_mode_inactive) |
			FLAG(_voice_processing_mode_loopback) |
			FLAG(_voice_processing_mode_voicemail);
		break;

	case _voice_engine_configuration_voice_chat:
		m_voice_engine_configuration_processing_mode_mask =
			FLAG(_voice_processing_mode_inactive) |
			FLAG(_voice_processing_mode_loopback) |
			FLAG(_voice_processing_mode_voicechat) |
			FLAG(_voice_processing_mode_voicemail);
		break;

	default:
		match_vassert(THIS_FILE, 917, false, "invalid processing mode");
		match_unreachable(THIS_FILE, 918);
		break;
	}
}

bool c_xbox_voice_engine::initialize_xhv()
{
	bool success = false;
	_XHV_RUNTIME_PARAMS xhv_runtime_params;

	success = initialize_xhv_runtime_params(&xhv_runtime_params);
	if (!success)
	{
		NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to initialize XHV runtime params"));
	}
	else
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XHVEngineCreate", 924);
		long hr = XHVEngineCreate(&xhv_runtime_params, &m_xhv_engine);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			initialize_configuration_processing_mode_mask();

			match_assert(THIS_FILE, 950, m_voice_engine_configuration_processing_mode_mask);

			for (dword mode = 0; mode < k_number_of_voice_processing_modes; mode++)
			{
				if (TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, mode))
				{
					DEBUG_XBOX_MEMORY_CONSUMER("EnableProcessingMode", 936);
					hr = m_xhv_engine->EnableProcessingMode(k_xhv_processing_modes[mode]);
					xbox_memory_consumer_end();

					match_assert(THIS_FILE, 958, SUCCEEDED(hr));
				}
			}

			if (SUCCEEDED(hr))
			{
				DEBUG_XBOX_MEMORY_CONSUMER("SetCallbackInterface", 945);
				hr = m_xhv_engine->SetCallbackInterface(this);
				xbox_memory_consumer_end();

				if (TEST_FLAG(m_voice_engine_configuration_processing_mode_mask, _voice_processing_mode_voicechat))
				{
					m_xhv_engine->SetMaxPlaybackStreamsCount(k_max_voice_chat_remote_talkers);
				}

				if (SUCCEEDED(hr))
				{
					e_controller_index controller_index = k_no_controller;

					for (controller_index = first_controller();
						controller_index != k_no_controller;
						controller_index = next_controller(controller_index))
					{
						_XHV_LOCAL_TALKER_STATUS status;

						DEBUG_XBOX_MEMORY_CONSUMER("RegisterLocalTalker", 966);
						hr = m_xhv_engine->RegisterLocalTalker(controller_index);
						xbox_memory_consumer_end();

						match_assert(THIS_FILE, 988, SUCCEEDED(hr));

						DEBUG_XBOX_MEMORY_CONSUMER("SetProcessingMode", 970);
						hr = m_xhv_engine->SetProcessingMode(controller_index, k_xhv_processing_modes[m_controller_processing_modes[controller_index]]);
						xbox_memory_consumer_end();

						match_assert(THIS_FILE, 992, SUCCEEDED(hr));

						DEBUG_XBOX_MEMORY_CONSUMER("GetLocalTalkerStatus", 975);
						hr = m_xhv_engine->GetLocalTalkerStatus(controller_index, &status);
						xbox_memory_consumer_end();

						match_assert(THIS_FILE, 997, SUCCEEDED(hr));

						m_voice_device_connected[controller_index] = (status.communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_INSERTED);
						m_local_player_is_talking[controller_index] = false;
						m_voice_mail_active[controller_index] = false;

						NETWORK_EVENT(_network_event_level_verbose, (
							"online:voice: voice initialized for controller #%d: device is %s",
							controller_index,
							m_voice_device_connected[controller_index] ? "CONNECTED" : "NOT CONNECTED"));
					}

					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:voice: XHV SetCallbackInterface() failed w/ 0x%08lX", hr));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:voice: failed to enable processing modes w/ 0x%08lX", hr));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:voice: XHVEngineCreate failed w/ 0x%08lX", hr));
		}
	}

	return success;
}
