/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"
#include "networking/online/voice_xbox.h"

/* ---------- code */

void voice_initialize(void)
{
}

void voice_dispose(void)
{
}

void voice_update(void)
{
}

bool voice_device_is_connected(char controller_index)
{
	return false;
}

bool voice_game_player_is_talking(s_xuid const *player)
{
	return false;
}

void voice_device_set_processing_mode(char controller_index, e_voice_processing_mode mode)
{
}

e_voice_processing_mode voice_device_get_processing_mode(char controller_index)
{
	return _voice_processing_mode_inactive;
}

void voice_set_voice_mask(char controller_index, s_voice_mask const *voice_mask)
{
}

void voice_get_voice_mask(char controller_index, s_voice_mask *voice_mask)
{
	voice_mask->specular_energy_weight = voice_mask->pitch_scale = voice_mask->whisper_value = voice_mask->robotic_value = -1.0f;
}

void voice_toggle_chat_to_game_player(char controller_index, s_xuid const *player, bool enable)
{
}

void voice_queue_received_packet(s_xuid const *sender, void *audio_data, long size)
{
}

void voice_register_speech_recognition_bank(void *speech_recognition_bank)
{
}
