#ifndef __VOICE_XBOX_H__
#define __VOICE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/voice.h"

/* ---------- forward declarations */

struct s_xuid;

/* ---------- types */

/* how a voice is disguised; -1 turns an effect off */
struct s_voice_mask
{
	real specular_energy_weight;
	real pitch_scale;
	real whisper_value;
	real robotic_value;
};

/* ---------- prototypes */

void voice_update(void);
bool voice_device_is_connected(char controller_index);
bool voice_game_player_is_talking(s_xuid const *player);
void voice_device_set_processing_mode(char controller_index, e_voice_processing_mode mode);
e_voice_processing_mode voice_device_get_processing_mode(char controller_index);
void voice_set_voice_mask(char controller_index, s_voice_mask const *voice_mask);
void voice_get_voice_mask(char controller_index, s_voice_mask *voice_mask);
void voice_toggle_chat_to_game_player(char controller_index, s_xuid const *player, bool enable);
void voice_queue_received_packet(s_xuid const *sender, void *audio_data, long size);
void voice_register_speech_recognition_bank(void *speech_recognition_bank);

#endif // __VOICE_XBOX_H__
