/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "sound/xbox_adpcm.h"

/* The names in this file are ours, except those of the two step indexes. */

/* ---------- constants */

enum
{
	XBOX_ADPCM_BITS_PER_SAMPLE = 4,
	XBOX_ADPCM_SAMPLES_PER_BLOCK = 64,
	XBOX_ADPCM_STEP_COUNT = 89
};

/* ---------- types */

typedef int (*xbox_adpcm_decode_proc)(byte const *source, short *destination, unsigned long block_count, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right);

/* ---------- prototypes */

static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block);
static int xbox_adpcm_decode_mono(byte const *source, short *destination, unsigned long block_count, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right);
static long xbox_adpcm_get_next_step_index(long code, long step_index);
static int xbox_adpcm_step_index_valid(long step_index);
static long xbox_adpcm_decode_sample(long code, long predicted_sample, long step_size);
static int xbox_adpcm_decode_stereo(byte const *source, short *destination, unsigned long block_count, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right);

/* ---------- globals */

static short const step_index_changes[16] =
{
	-1, -1, -1, -1, 2, 4, 6, 8,
	-1, -1, -1, -1, 2, 4, 6, 8
};

static short const step_sizes[XBOX_ADPCM_STEP_COUNT] =
{
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
	19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
	130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
	337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
	876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
	2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
	5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

/* by number of channels - 1 */
static xbox_adpcm_decode_proc const decode_procs[2] =
{
	xbox_adpcm_decode_mono,
	xbox_adpcm_decode_stereo
};

static xbox_adpcm_decode_proc g_decode_proc;

/* ---------- public code */

long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count)
{
	long block_count;
	long decompressed_size;
	long block_alignment;
	long decompressed_block_size;
	long result;

	block_alignment = xbox_adpcm_get_block_alignment((short)channel_count, XBOX_ADPCM_SAMPLES_PER_BLOCK);
	decompressed_block_size = channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * SHORT_BITS / CHAR_BITS;
	block_count = compressed_size / block_alignment;
	decompressed_size = decompressed_block_size * block_count;
	result = decompressed_size;
	*samples_size = decompressed_size;

	if (samples)
	{
		long step_index_left;
		long step_index_right;

		g_decode_proc = decode_procs[channel_count - 1];
		step_index_left = step_index_right = 0;

		if (!g_decode_proc((byte const *)compressed_data, (short *)samples, block_count, block_alignment, XBOX_ADPCM_SAMPLES_PER_BLOCK, &step_index_left, &step_index_right))
		{
			error(_error_silent, "Failed to decompress XBOX ADPCM tag.\n");
			return NONE;
		}

		result = 0;
	}

	return result;
}

/* ---------- private code */

static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block)
{
	word bits_per_sample = channel_count * XBOX_ADPCM_BITS_PER_SAMPLE;
	word header_size = channel_count * sizeof(long);
	word block_alignment = samples_per_block - 1;

	/* the samples behind the header, rounded up to whole groups of eight bytes */
	block_alignment *= bits_per_sample;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment *= 8;
	block_alignment += header_size;

	return block_alignment;
}

static int xbox_adpcm_decode_mono(byte const *source, short *destination, unsigned long block_count, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right)
{
	int success = TRUE;
	byte const *block;
	unsigned long samples_left;
	byte codes;
	long step_size;
	long code;
	long predicted_sample;
	long step_index;
	unsigned long header;

	while (block_count--)
	{
		block = source;
		samples_left = samples_per_block - 1;

		header = *(unsigned long const *)block;
		block += sizeof(unsigned long);
		predicted_sample = (short)LOWORD(header);
		step_index = (byte)((header >> 16) & 0xffff);

		if (!xbox_adpcm_step_index_valid(step_index))
		{
			success = FALSE;
			break;
		}

		*destination++ = (short)predicted_sample;

		while (samples_left)
		{
			codes = *block++;

			code = codes & 0xf;
			step_size = step_sizes[step_index];
			predicted_sample = xbox_adpcm_decode_sample(code, predicted_sample, step_size);
			step_index = xbox_adpcm_get_next_step_index(code, step_index);
			*destination++ = (short)predicted_sample;

			if (--samples_left)
			{
				code = codes >> 4;
				step_size = step_sizes[step_index];
				predicted_sample = xbox_adpcm_decode_sample(code, predicted_sample, step_size);
				step_index = xbox_adpcm_get_next_step_index(code, step_index);
				*destination++ = (short)predicted_sample;
				samples_left--;
			}
		}

		source += block_alignment;
	}

	return success;
}

static long xbox_adpcm_get_next_step_index(long code, long step_index)
{
	if ((step_index += step_index_changes[code]) < 0)
	{
		step_index = 0;
	}
	else if (step_index >= NUMBEROF(step_sizes))
	{
		step_index = NUMBEROF(step_sizes) - 1;
	}

	return step_index;
}

static int xbox_adpcm_step_index_valid(long step_index)
{
	return step_index >= 0 && step_index < NUMBEROF(step_sizes);
}

static long xbox_adpcm_decode_sample(long code, long predicted_sample, long step_size)
{
	long difference = step_size >> 3;
	long sample;

	if (code & 4)
	{
		difference += step_size;
	}

	if (code & 2)
	{
		difference += step_size >> 1;
	}

	if (code & 1)
	{
		difference += step_size >> 2;
	}

	if (code & 8)
	{
		difference = -difference;
	}

	sample = predicted_sample + difference;

	if ((short)sample != sample)
	{
		if (sample < SHRT_MIN)
		{
			sample = SHRT_MIN;
		}
		else
		{
			sample = SHRT_MAX;
		}
	}

	return sample;
}

static int xbox_adpcm_decode_stereo(byte const *source, short *destination, unsigned long block_count, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right)
{
	int success = TRUE;
	byte const *block;
	unsigned long samples_left;
	unsigned long sample_count;
	long step_size;
	unsigned long header;
	unsigned long left_codes;
	unsigned long right_codes;
	long left_code;
	long left_predicted_sample;
	long left_step_index;
	long right_code;
	long right_predicted_sample;
	long right_step_index;

	while (block_count--)
	{
		block = source;
		samples_left = samples_per_block - 1;

		header = *(unsigned long const *)block;
		block += sizeof(unsigned long);
		left_predicted_sample = (short)LOWORD(header);
		left_step_index = (byte)((header >> 16) & 0xffff);

		if (!xbox_adpcm_step_index_valid(left_step_index))
		{
			success = FALSE;
			break;
		}

		header = *(unsigned long const *)block;
		block += sizeof(unsigned long);
		right_predicted_sample = (short)LOWORD(header);
		right_step_index = (byte)((header >> 16) & 0xffff);

		if (!xbox_adpcm_step_index_valid(right_step_index))
		{
			success = FALSE;
			break;
		}

		*(long *)destination = MAKELONG(left_predicted_sample, right_predicted_sample);
		destination += 2;

		while (samples_left)
		{
			left_codes = *(unsigned long const *)block;
			block += sizeof(unsigned long);
			right_codes = *(unsigned long const *)block;
			block += sizeof(unsigned long);

			sample_count = samples_left < 8 ? samples_left : 8;

			for (unsigned long sample_index = 0; sample_index < sample_count; sample_index++)
			{
				left_code = left_codes & 0xf;
				step_size = step_sizes[left_step_index];
				left_predicted_sample = xbox_adpcm_decode_sample(left_code, left_predicted_sample, step_size);
				left_step_index = xbox_adpcm_get_next_step_index(left_code, left_step_index);

				right_code = right_codes & 0xf;
				step_size = step_sizes[right_step_index];
				right_predicted_sample = xbox_adpcm_decode_sample(right_code, right_predicted_sample, step_size);
				right_step_index = xbox_adpcm_get_next_step_index(right_code, right_step_index);

				*(long *)destination = MAKELONG(left_predicted_sample, right_predicted_sample);
				destination += 2;

				left_codes >>= 4;
				right_codes >>= 4;
			}

			samples_left -= sample_count;
		}

		source += block_alignment;
	}

	return success;
}
