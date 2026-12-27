#include "sound_opus.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_opus.cpp"

extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);

extern "C" OpusDecoder *opus_decoder_create(long sample_rate, int channels, int *error);
extern "C" void opus_decoder_destroy(OpusDecoder *decoder);
extern "C" int opus_decoder_ctl(OpusDecoder *decoder, int request, ...);

long sound_opus_frame_size(long channels)
{
	return channels * SOUND_OPUS_FRAME_SAMPLES_COUNT * (long)sizeof(short);
}

long sound_align_sample_size(long size, long channels)
{
	long frame_size = sound_opus_frame_size(channels);

	return (size + frame_size - 1) / frame_size * frame_size;
}

bool sound_opus_destroy_decoder(s_sound_opus_state *state)
{
	opus_decoder_destroy(state->decoder);
	return true;
}

bool sound_opus_create_decoder(long channels, s_sound_opus_state *state)
{
	state->decoder = opus_decoder_create(k_sound_opus_sample_rate, channels, &sound_opus_globals.error);
	if (sound_opus_globals.error)
	{
		return false;
	}

	opus_decoder_ctl(state->decoder, 4024, -1000);
	state->channels = channels;
	return true;
}

long sound_opus_add_decoder(long tag_index, long channels)
{
	long index = sound_opus_globals.decoder_queue.add_element();

	sound_opus_globals.tag_indices[index] = tag_index;
	sound_opus_globals.states[index].use_count = 0;
	sound_opus_create_decoder(channels, &sound_opus_globals.states[index]);
	return index;
}

long sound_opus_find_decoder(long tag_index)
{
	long index = sound_opus_globals.decoder_queue.first_element();

	for (long i = 0; i < sound_opus_globals.decoder_queue.count();)
	{
		if (sound_opus_globals.tag_indices[index] == tag_index)
		{
			return index;
		}

		i++;
		index = (index + 1) % sound_opus_globals.decoder_queue.size();
	}

	return NONE;
}

long sound_opus_remove_decoder()
{
	long index = sound_opus_globals.decoder_queue.remove_element();

	sound_opus_destroy_decoder(&sound_opus_globals.states[index]);
	sound_opus_globals.tag_indices[index] = NONE;
	sound_opus_globals.states[index] = s_sound_opus_state();
	return index;
}

void sound_opus_dispose_from_old_map()
{
	sound_opus_globals.decoder_queue.clear();
	// MCC clears 128 bytes here, one quarter of the index array.
	memset(sound_opus_globals.tag_indices, 0, k_sound_opus_decoder_count);

	for (unsigned long i = 0; i < k_sound_opus_decoder_count; i++)
	{
		if (sound_opus_globals.states[i].decoder)
		{
			sound_opus_destroy_decoder(&sound_opus_globals.states[i]);
			sound_opus_globals.states[i].decoder = NULL;
		}
		sound_opus_globals.states[i].channels = 0;
		sound_opus_globals.states[i].use_count = 0;
	}
}

void sound_opus_release_decoder(long idx)
{
	static unsigned long thread_id = GetCurrentThreadId();

	match_assert(THIS_FILE, 162, GetCurrentThreadId() == thread_id);
	match_assert(THIS_FILE, 163, idx != -1);

	sound_opus_destroy_decoder(&sound_opus_globals.states[idx]);
	sound_opus_globals.states[idx] = sound_opus_globals.states[sound_opus_globals.decoder_queue.first_element()];
	sound_opus_globals.tag_indices[idx] = sound_opus_globals.tag_indices[sound_opus_globals.decoder_queue.first_element()];
	sound_opus_globals.states[sound_opus_globals.decoder_queue.first_element()] = s_sound_opus_state();
	sound_opus_globals.tag_indices[sound_opus_globals.decoder_queue.first_element()] = NONE;
	sound_opus_globals.decoder_queue.remove_element();
}

extern "C" int opus_decode(OpusDecoder *decoder, byte const *data, long length, short *pcm, int frame_size, int decode_fec);

bool sound_opus_decode(s_sound_opus_state *decoder_state, byte const *encoded_data, long encoded_data_size, long channels,
	void *out_pcm, long out_pcm_data_size_max, long *out_pcm_data_size, long *encoded_size_processed)
{
	s_sound_opus_state &state = *decoder_state;
	match_assert(THIS_FILE, 501, state.decoder);

	byte const *in_data = encoded_data;
	byte *out_data = (byte *)out_pcm;
	*out_pcm_data_size = 0;

	do
	{
		short frame_size_bytes = *(short const *)in_data;
		bool last_frame = frame_size_bytes < 0;
		if (frame_size_bytes < 0)
		{
			frame_size_bytes = -frame_size_bytes;
		}

		match_assert(THIS_FILE, 528, out_pcm_data_size_max - *out_pcm_data_size >= frame_size_bytes);
		long n_decoded_samples = opus_decode(state.decoder, in_data + 2, frame_size_bytes, (short *)out_data, SOUND_OPUS_FRAME_SAMPLES_COUNT, 0);
		match_assert(THIS_FILE, 531, n_decoded_samples == SOUND_OPUS_FRAME_SAMPLES_COUNT);
		if (n_decoded_samples < 0)
		{
			match_assert(THIS_FILE, 533, false);
			return false;
		}

		long decoded_size = n_decoded_samples * channels * (long)sizeof(short);

		in_data += frame_size_bytes + 2;
		out_data += decoded_size;
		*out_pcm_data_size += decoded_size;

		if (last_frame)
		{
			*encoded_size_processed = (long)(in_data - encoded_data);
			return true;
		}
		if (*out_pcm_data_size == out_pcm_data_size_max)
		{
			*encoded_size_processed = (long)(in_data - encoded_data);
			return true;
		}
		if (*out_pcm_data_size > out_pcm_data_size_max)
		{
			match_assert(THIS_FILE, 557, false);
			return true;
		}
	}
	while (in_data - encoded_data < encoded_data_size);

	match_assert(THIS_FILE, 563, in_data - encoded_data == encoded_data_size);
	*encoded_size_processed = encoded_data_size;
	return true;
}

s_sound_opus_globals::~s_sound_opus_globals()
{
	sound_opus_dispose_from_old_map();
}

s_sound_opus_globals sound_opus_globals;
