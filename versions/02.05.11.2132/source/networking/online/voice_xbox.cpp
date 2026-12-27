/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "networking/online/voice.h"
#include "networking/online/voice_xbox.h"
#include "networking/online/xhv_xbox.h"
#include "sound/sound_dsound_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\online\\voice_xbox.cpp"

enum
{
	k_maximum_remote_talkers = 15,
	k_maximum_compressed_voice_buffers = 5,
	k_voice_effects_start_index = 5
};

/* ---------- types */

class xbox_voice_engine :
	public ITitleXHV
{
public:
	xbox_voice_engine(void);

	void initialize(void);
	void dispose(void);
	void update(void);
	bool local_talker_voice_device_connected(char controller_index);
	bool game_player_is_talking(s_xuid const *player);
	void local_talker_set_processing_mode(char controller_index, e_voice_processing_mode mode);
	e_voice_processing_mode local_talker_get_processing_mode(char controller_index);
	void local_talker_set_voice_mask(char controller_index, s_voice_mask const *voice_mask);
	void local_talker_get_voice_mask(char controller_index, s_voice_mask *voice_mask);
	void toggle_chat_to_game_player(char controller_index, s_xuid const *player, bool enable);
	void queue_received_packet(s_xuid const *sender, void *audio_data, long size);
	void register_speech_recognition_bank(void *speech_recognition_bank);

	virtual long __stdcall LocalChatDataReady(dword dwPort, dword dwSize, void *pData);
	virtual long __stdcall CommunicatorStatusUpdate(dword dwPort, _XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus);
	virtual long __stdcall SpeechRecognized(dword dwPort, _XHV_SR_ITEM *pSRArray, dword dwSRItemsCount);

private:
	XHVEngine *m_engine;
	s_voice_mask m_voice_masks[k_number_of_controllers];
	e_voice_processing_mode m_processing_modes[k_number_of_controllers];
	bool m_voice_device_connected[k_number_of_controllers];
	bool m_initialized;
};

/* ---------- globals */

static xbox_voice_engine g_voice_engine;

/* ---------- public code */

void voice_initialize(void)
{
	g_voice_engine.initialize();
}

void voice_dispose(void)
{
	g_voice_engine.dispose();
}

void voice_update(void)
{
	g_voice_engine.update();
}

bool voice_device_is_connected(char controller_index)
{
	return g_voice_engine.local_talker_voice_device_connected(controller_index);
}

bool voice_game_player_is_talking(s_xuid const *player)
{
	return g_voice_engine.game_player_is_talking(player);
}

void voice_device_set_processing_mode(char controller_index, e_voice_processing_mode mode)
{
	g_voice_engine.local_talker_set_processing_mode(controller_index, mode);
}

e_voice_processing_mode voice_device_get_processing_mode(char controller_index)
{
	return g_voice_engine.local_talker_get_processing_mode(controller_index);
}

void voice_set_voice_mask(char controller_index, s_voice_mask const *voice_mask)
{
	g_voice_engine.local_talker_set_voice_mask(controller_index, voice_mask);
}

void voice_get_voice_mask(char controller_index, s_voice_mask *voice_mask)
{
	g_voice_engine.local_talker_get_voice_mask(controller_index, voice_mask);
}

void voice_toggle_chat_to_game_player(char controller_index, s_xuid const *player, bool enable)
{
	g_voice_engine.toggle_chat_to_game_player(controller_index, player, enable);
}

void voice_queue_received_packet(s_xuid const *sender, void *audio_data, long size)
{
	g_voice_engine.queue_received_packet(sender, audio_data, size);
}

void voice_register_speech_recognition_bank(void *speech_recognition_bank)
{
	g_voice_engine.register_speech_recognition_bank(speech_recognition_bank);
}

/* ---------- xbox_voice_engine */

xbox_voice_engine::xbox_voice_engine(void)
{
}

void xbox_voice_engine::initialize(void)
{
	_DSEFFECTIMAGEDESC *effect_image = dsound_xbox_get_effect_image();
	bool success = false;
	char controller_index;
	long hr;

	m_engine = NULL;

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		m_voice_masks[controller_index].specular_energy_weight =
			m_voice_masks[controller_index].pitch_scale =
			m_voice_masks[controller_index].whisper_value =
			m_voice_masks[controller_index].robotic_value = XHV_VOICE_MASK_PARAM_DISABLED;
		m_processing_modes[controller_index] = _voice_processing_mode_loopback;
	}

	m_initialized = false;

	if (effect_image != NULL)
	{
		_XHV_RUNTIME_PARAMS runtime_params;

		runtime_params.dwMaxLocalTalkers = k_number_of_controllers;
		runtime_params.dwMaxRemoteTalkers = k_maximum_remote_talkers;
		runtime_params.dwMaxCompressedBuffers = k_maximum_compressed_voice_buffers;
		runtime_params.dwFlags = 0;
		runtime_params.pEffectImageDesc = effect_image;
		runtime_params.dwEffectsStartIndex = k_voice_effects_start_index;

		DEBUG_XBOX_MEMORY_CONSUMER("XHVEngineCreate", 209);
		hr = XHVEngineCreate(&runtime_params, &m_engine);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("EnableProcessingMode", 215);
			hr = m_engine->EnableProcessingMode(_xhv_loopback_mode);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				DEBUG_XBOX_MEMORY_CONSUMER("EnableProcessingMode", 221);
				hr = m_engine->EnableProcessingMode(_xhv_voicechat_mode);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					DEBUG_XBOX_MEMORY_CONSUMER("SetCallbackInterface", 227);
					hr = m_engine->SetCallbackInterface(this);
					xbox_memory_consumer_end();

					if (hr >= 0)
					{
						XHV_PROCESSING_MODE const processing_modes[k_number_of_voice_processing_modes] =
						{
							_xhv_inactive_mode,
							_xhv_loopback_mode,
							_xhv_voicechat_mode,
							_xhv_sr_mode
						};
						_XHV_LOCAL_TALKER_STATUS talker_status;

						for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
							controller_index != k_no_controller;
							controller_index = user_interface_controller_get_next_controller(controller_index))
						{
							DEBUG_XBOX_MEMORY_CONSUMER("RegisterLocalTalker", 248);
							hr = m_engine->RegisterLocalTalker(controller_index);
							xbox_memory_consumer_end();
							match_vassert(THIS_FILE, 251, hr >= 0, "SUCCEEDED(hr)");
							DEBUG_XBOX_MEMORY_CONSUMER("SetProcessingMode", 252);
							hr = m_engine->SetProcessingMode(controller_index, processing_modes[m_processing_modes[controller_index]]);
							xbox_memory_consumer_end();
							match_vassert(THIS_FILE, 255, hr >= 0, "SUCCEEDED(hr)");

							DEBUG_XBOX_MEMORY_CONSUMER("GetLocalTalkerStatus", 257);
							hr = m_engine->GetLocalTalkerStatus(controller_index, &talker_status);
							xbox_memory_consumer_end();
							match_vassert(THIS_FILE, 260, hr >= 0, "SUCCEEDED(hr)");
							m_voice_device_connected[controller_index] = talker_status.communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_INSERTED;
						}

						success = true;
					}
				}
			}
		}

		match_vassert(THIS_FILE, 271, success, "failed to initialize XHV voice engine");
		m_initialized = success;
	}
}

void xbox_voice_engine::dispose(void)
{
	if (m_initialized)
	{
		char controller_index;

		for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
			controller_index != k_no_controller;
			controller_index = user_interface_controller_get_next_controller(controller_index))
		{
			m_engine->UnregisterLocalTalker(controller_index);
		}

		if (m_engine != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("Release", 291);
			m_engine->Release();
			xbox_memory_consumer_end();
			m_engine = NULL;
		}
	}

	m_initialized = false;
}

void xbox_voice_engine::update(void)
{
	if (m_initialized)
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("DoWork", 310);
		hr = m_engine->DoWork();
		xbox_memory_consumer_end();
		match_vassert(THIS_FILE, 314, hr >= 0, "SUCCEEDED(hr)");
	}
}

bool xbox_voice_engine::local_talker_voice_device_connected(char controller_index)
{
	match_assert(THIS_FILE, 323, controller_index<k_number_of_controllers);

	return m_voice_device_connected[controller_index];
}

bool xbox_voice_engine::game_player_is_talking(s_xuid const *player)
{
	bool result = false;

	if (m_initialized)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("IsTalking", 335);
		result = m_engine->IsTalking(*(_XUID const *)player) ? true : false;
		xbox_memory_consumer_end();
	}

	return result;
}

void xbox_voice_engine::local_talker_set_processing_mode(char controller_index, e_voice_processing_mode mode)
{
	long hr;

	match_assert(THIS_FILE, 347, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 348, mode<k_number_of_voice_processing_modes);

	if (m_initialized)
	{
		XHV_PROCESSING_MODE const processing_modes[k_number_of_voice_processing_modes] =
		{
			_xhv_inactive_mode,
			_xhv_loopback_mode,
			_xhv_voicechat_mode,
			_xhv_sr_mode
		};

		DEBUG_XBOX_MEMORY_CONSUMER("SetProcessingMode", 361);
		hr = m_engine->SetProcessingMode(controller_index, processing_modes[mode]);
		xbox_memory_consumer_end();

		if (hr < 0)
		{
			error(_error_silent, "SetProcessingMode() failed for controller #%ld", controller_index);
		}
	}
}

e_voice_processing_mode xbox_voice_engine::local_talker_get_processing_mode(char controller_index)
{
	match_assert(THIS_FILE, 377, controller_index<k_number_of_controllers);

	return m_initialized ? m_processing_modes[controller_index] : _voice_processing_mode_inactive;
}

void xbox_voice_engine::local_talker_set_voice_mask(char controller_index, s_voice_mask const *voice_mask)
{
	match_assert(THIS_FILE, 386, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 387, voice_mask!=NULL);

	if (m_initialized)
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("SetVoiceMask", 393);
		hr = m_engine->SetVoiceMask(controller_index, (_XHV_VOICE_MASK const *)voice_mask);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			csmemcpy(&m_voice_masks[controller_index], voice_mask, sizeof(m_voice_masks[controller_index]));
		}
		else
		{
			error(_error_silent, "SetVoiceMask() failed for controller #%ld", controller_index);
		}
	}
}

void xbox_voice_engine::local_talker_get_voice_mask(char controller_index, s_voice_mask *voice_mask)
{
	match_assert(THIS_FILE, 414, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 415, voice_mask!=NULL);

	if (m_initialized)
	{
		csmemcpy(voice_mask, &m_voice_masks[controller_index], sizeof(*voice_mask));
	}
	else
	{
		voice_mask->specular_energy_weight =
			voice_mask->pitch_scale =
			voice_mask->whisper_value =
			voice_mask->robotic_value = XHV_VOICE_MASK_PARAM_DISABLED;
	}
}

void xbox_voice_engine::toggle_chat_to_game_player(char controller_index, s_xuid const *player, bool enable)
{
	match_assert(THIS_FILE, 434, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 435, player!=NULL);

	if (m_initialized)
	{
		long hr;

		if (enable)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("RegisterRemoteTalker", 443);
			hr = m_engine->RegisterRemoteTalker(*(_XUID const *)player);
			xbox_memory_consumer_end();

			if (hr < 0)
			{
				error(_error_silent, "RegisterRemoteTalker() failed for controller #%ld", controller_index);
			}
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("UnregisterRemoteTalker", 454);
			hr = m_engine->UnregisterRemoteTalker(*(_XUID const *)player);
			xbox_memory_consumer_end();

			if (hr < 0)
			{
				error(_error_silent, "UnregisterRemoteTalker() failed for controller #%ld", controller_index);
			}
		}
	}
}

void xbox_voice_engine::queue_received_packet(s_xuid const *sender, void *audio_data, long size)
{
	match_assert(THIS_FILE, 473, sender!=NULL);
	match_assert(THIS_FILE, 474, audio_data!=NULL);
	match_assert(THIS_FILE, 475, size>0);

	if (m_initialized)
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("SubmitIncomingVoicePacket", 481);
		hr = m_engine->SubmitIncomingVoicePacket(*(_XUID const *)sender, audio_data, size);
		xbox_memory_consumer_end();

		if (hr < 0)
		{
			error(_error_silent, "SubmitIncomingVoicePacket() failed");
		}
	}
}

void xbox_voice_engine::register_speech_recognition_bank(void *speech_recognition_bank)
{
	match_assert(THIS_FILE, 497, speech_recognition_bank!=NULL);
	match_assert(THIS_FILE, 498, (DWORD)speech_recognition_bank%sizeof(DWORD)==0);

	if (m_initialized)
	{
		long hr;

		DEBUG_XBOX_MEMORY_CONSUMER("RegisterSpeechRecognitionBank", 504);
		hr = m_engine->RegisterSpeechRecognitionBank(speech_recognition_bank);
		xbox_memory_consumer_end();

		if (hr < 0)
		{
			error(_error_silent, "RegisterSpeechRecognitionBank() failed");
		}
	}
}

long xbox_voice_engine::CommunicatorStatusUpdate(dword dwPort, _XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus)
{
	match_assert(THIS_FILE, 522, dwPort<k_number_of_controllers);

	if (communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_INSERTED)
	{
		console_printf("voice device connected to controller #%d", dwPort);
		m_voice_device_connected[dwPort] = true;
	}
	else if (communicatorStatus == XHV_VOICE_COMMUNICATOR_STATUS_REMOVED)
	{
		console_printf("voice device disconnected from controller #%d", dwPort);
		m_voice_device_connected[dwPort] = false;
	}

	return S_OK;
}

long xbox_voice_engine::LocalChatDataReady(dword dwPort, dword dwSize, void *pData)
{
	return S_OK;
}

long xbox_voice_engine::SpeechRecognized(dword dwPort, _XHV_SR_ITEM *pSRArray, dword dwSRItemsCount)
{
	return E_NOTIMPL;
}
