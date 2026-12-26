/* ---------- headers */

#include "audio_output.h"

/* ---------- globals */

static SDL_AudioStream *stream;

/* ---------- public code */

bool audio_output_start(void)
{
	if (stream)
		return SDL_SetError("Audio output already open");

	SDL_AudioSpec format = { SDL_AUDIO_F32, k_output_channels, k_output_rate };
	stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, NULL, NULL);
	if (!stream)
		return false;
	if (!SDL_ResumeAudioStreamDevice(stream))
	{
		audio_output_stop();
		return false;
	}
	return true;
}

void audio_output_stop(void)
{
	if (stream)
		SDL_DestroyAudioStream(stream);
	stream = NULL;
}

SDL_AudioDeviceID audio_output_device(void)
{
	return stream ? SDL_GetAudioStreamDevice(stream) : 0;
}

bool audio_output_play(float const *samples, long frame_count)
{
	if (!stream || !samples || frame_count <= 0 || frame_count > k_output_frames)
		return SDL_SetError("Invalid audio output block");

	int queued = SDL_GetAudioStreamQueued(stream);
	if (queued < 0)
		return false;
	/* Limit queued input to four mixer blocks if the device stops consuming it. */
	int bytes = frame_count * k_output_channels * sizeof(float);
	if (queued + bytes > int(4 * k_output_frames * k_output_channels * sizeof(float)))
		return SDL_SetError("Audio output queue full");
	return SDL_PutAudioStreamData(stream, samples, bytes);
}
