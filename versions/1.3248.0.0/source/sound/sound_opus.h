#pragma once

#include "memory/ring_buffer.h"

struct OpusDecoder;

enum
{
	k_sound_opus_decoder_count = 128,
	k_sound_opus_sample_rate = 48000,
	SOUND_OPUS_FRAME_SAMPLES_COUNT = 240
};

struct s_sound_opus_state
{
	OpusDecoder *decoder = NULL;
	long channels = 0;
	long unknown0c;
	long use_count = 0;
};

struct s_sound_opus_globals
{
	~s_sound_opus_globals();
	int error;
	long unknown04;
	c_ring_buffer decoder_queue{k_sound_opus_decoder_count};
	long tag_indices[k_sound_opus_decoder_count];
	s_sound_opus_state states[k_sound_opus_decoder_count];
};

static_assert(sizeof(s_sound_opus_state) == 0x18);

extern s_sound_opus_globals sound_opus_globals;
