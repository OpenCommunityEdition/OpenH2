#ifndef __VOICE_ENGINE_XBOX_H__
#define __VOICE_ENGINE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/static_arrays.h"
#include "networking/online/voice.h"
#include "networking/online/xhv_xbox.h"

/* ---------- types */

struct s_voice_mask
{
	_XHV_VOICE_MASK xhv_voice_mask;
};

class c_xbox_voice_engine : public ITitleXHV
{
public:
	c_xbox_voice_engine();
	void initialize(e_voice_engine_configuration configuration);
	void dispose();
	bool initialized();
	void update();
	bool local_talker_voice_device_connected(e_controller_index controller_index);
	bool write_remote_talkers_to_string(c_static_string<256> *buffer);
	bool remote_game_player_has_voice(long player_index);
	bool remote_player_is_talking(long player_index);
	bool local_player_is_talking(e_controller_index controller_index);
	bool voice_mail_active(e_controller_index controller_index);
	void local_talker_set_processing_mode(e_controller_index controller_index, e_voice_processing_mode mode);
	e_voice_processing_mode local_talker_get_processing_mode(e_controller_index controller_index);
	void local_talker_set_voice_mask(e_controller_index controller_index, s_voice_mask const *voice_mask);
	void local_talker_get_voice_mask(e_controller_index controller_index, s_voice_mask *voice_mask);
	void set_playback_priority(long source_player_index, long destination_index, long priority);
	void set_mix_bin_mapping(long source_player_index, long destination_index, _DSMIXBINS const *mix_bin);
	void set_mix_bin_volumes(long source_player_index, _DSMIXBINS const *mix_bin);
	void unregister_all_remote_talkers();
	bool toggle_chat_to_game_player(long player_index, bool enable);
	void queue_received_packet(long player_index, void *audio_data, long size);
	void voice_mail_playback_begin(e_controller_index controller_index, void const *buffer, long buffer_size, bool play_to_speaker);
	void voice_mail_playback_end(e_controller_index controller_index);
	long voice_mail_calculate_required_buffer_size_for_message(long duration_milliseconds);
	void voice_mail_recording_start(e_controller_index controller_index, long maximum_message_time_milliseconds, void *buffer, long buffer_size, dword *out_buffer_size, dword *out_duration_milliseconds);
	void voice_mail_recording_stop(e_controller_index controller_index);

	virtual long __stdcall CommunicatorStatusUpdate(dword dwPort, _XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus);
	virtual long __stdcall LocalChatDataReady(dword dwPort, dword dwSize, void *pData);
	virtual long __stdcall MicrophoneRawDataReady(dword dwLocalPort, dword dwSize, void *pData, int *pVoiceDetected);
	virtual long __stdcall SpeechRecognized(dword dwLocalPort, _XHV_SR_ITEM *pSRArray, dword dwSRItemsCount);
	virtual long __stdcall VoiceMailDataReady(dword dwLocalPort, dword dwDuration, dword dwSize);
	virtual long __stdcall VoiceMailStopped(dword dwLocalPort);

private:
	void initialize_voice_masks();
	void initialize_controller_processing_modes();
	bool initialize_xhv_runtime_params(_XHV_RUNTIME_PARAMS *xhv_runtime_params);
	void initialize_configuration_processing_mode_mask();
	bool initialize_xhv();

	bool m_initialized;
	e_voice_engine_configuration m_configuration;
	dword m_voice_engine_configuration_processing_mode_mask;
	XHVEngine *m_xhv_engine;
	s_voice_mask m_voice_masks[k_number_of_controllers];
	e_voice_processing_mode m_controller_processing_modes[k_number_of_controllers];
	bool m_voice_device_connected[k_number_of_controllers];
	dword *m_voice_mail_out_buffer_sizes[k_number_of_controllers];
	dword *m_voice_mail_out_durations[k_number_of_controllers];
	bool m_voice_mail_active[k_number_of_controllers];
	bool m_local_player_is_talking[k_number_of_controllers];
};

/* ---------- globals */

static XHV_PROCESSING_MODE const k_xhv_processing_modes[k_number_of_voice_processing_modes] =
{
	_xhv_inactive_mode,
	_xhv_loopback_mode,
	_xhv_voicechat_mode,
	_xhv_voicemail_mode,
};

extern c_xbox_voice_engine g_voice_engine;

#endif // __VOICE_ENGINE_XBOX_H__
