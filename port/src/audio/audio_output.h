#ifndef __AUDIO_OUTPUT_H__
#define __AUDIO_OUTPUT_H__
#pragma once

/* ---------- headers */

#include <SDL3/SDL.h>

/* ---------- constants */

enum
{
	k_output_rate = 48000,
	k_output_channels = 2,
	k_output_frames = 480
};

/* ---------- prototypes */

bool audio_output_start(void);
void audio_output_stop(void);
void audio_output_event(SDL_AudioDeviceEvent const &event);
SDL_AudioDeviceID audio_output_device(void);
bool audio_output_play(float const *samples, long frame_count);

#endif
