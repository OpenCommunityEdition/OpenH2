/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_import\\sound_wave.cpp"

enum
{
	RIFF_CHUNK_TYPE = 'RIFF',
	WAVE_CONTAINER_TYPE = 'WAVE',
	WAVE_FORMAT_CHUNK_TYPE = 'fmt ',
	WAVE_DATA_CHUNK_TYPE = 'data',

	WAVE_FORMAT_TAG_PCM = 1,
	WAVE_8BIT_SAMPLE_BIAS = 0x8080
};

/* ---------- types */

struct riff_container_chunk
{
	long chunk_type;
	long chunk_length;
	long container_type;
};

#pragma pack(push, 2)
struct riff_chunk
{
	short format_tag;
	short channel_count;
	long samples_per_second;
	long average_bytes_per_second;
	short block_alignment;
	short bits_per_sample;
	short extra_size;
};
#pragma pack(pop)

/* ---------- globals */

static byte_swap_code riff_container_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition riff_container_chunk_bs_definition =
{
	"riff container chunk",
	sizeof(riff_container_chunk),
	riff_container_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code riff_chunk_type_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_end_bs_array
};

static byte_swap_definition riff_chunk_type_bs_definition =
{
	"riff chunk type",
	sizeof(long),
	riff_chunk_type_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code riff_chunk_length_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_end_bs_array
};

static byte_swap_definition riff_chunk_length_bs_definition =
{
	"riff chunk length",
	sizeof(long),
	riff_chunk_length_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code riff_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
	_2byte,
	_2byte,
	_4byte,
	_4byte,
	_2byte,
	_2byte,
	_2byte,
	_end_bs_array
};

static byte_swap_definition riff_chunk_bs_definition =
{
	"riff chunk",
	sizeof(riff_chunk),
	riff_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

/* ---------- public code */

unsigned char sound_file_is_wave(file_reference *file)
{
	unsigned char result = false;
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		riff_container_chunk chunk;

		if (file_read_from_position(file, 0, sizeof(chunk), false, &chunk))
		{
			byte_swap_data(&riff_container_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == RIFF_CHUNK_TYPE && chunk.container_type == WAVE_CONTAINER_TYPE)
			{
				result = true;
			}
		}

		file_close(file);
	}

	return result;
}

unsigned char sound_file_wave_info_get(file_reference *file, sound_file_info *info)
{
	unsigned char success = false;
	long offset = sizeof(riff_container_chunk);
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		long chunk_type;
		long chunk_length;

		while (file_read_from_position(file, offset, sizeof(chunk_type), false, &chunk_type))
		{
			offset += sizeof(chunk_type);

			if (file_read_from_position(file, offset, sizeof(chunk_length), false, &chunk_length))
			{
				byte_swap_data(&riff_chunk_type_bs_definition, &chunk_type, 1);

				if (chunk_type == WAVE_FORMAT_CHUNK_TYPE)
				{
					riff_chunk format_info;

					offset += sizeof(chunk_length);

					if (file_read_from_position(file, offset, sizeof(format_info), false, &format_info))
					{
						if (format_info.samples_per_second == 11025
							|| format_info.samples_per_second == 22050
							|| format_info.samples_per_second == 44100)
						{
							info->samples_per_second = format_info.samples_per_second;
							info->channel_count = format_info.channel_count;
							info->significant_bits_per_sample = format_info.bits_per_sample;

							if (format_info.format_tag == WAVE_FORMAT_TAG_PCM)
							{
								success = true;
							}
						}
						else
						{
							info->samples_per_second = NONE;
						}
					}

					break;
				}
				else
				{
					offset += sizeof(chunk_length) + ((chunk_length & 1) ? chunk_length + 1 : chunk_length);
				}
			}
		}

		file_close(file);
	}

	return success;
}

unsigned char sound_file_wave_raw_data_get(file_reference *file, long *size, void *buffer)
{
	unsigned char success = false;
	long offset = sizeof(riff_container_chunk);
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		long chunk_type;
		long chunk_length;

		while (file_read_from_position(file, offset, sizeof(chunk_type), false, &chunk_type))
		{
			offset += sizeof(chunk_type);

			if (file_read_from_position(file, offset, sizeof(chunk_length), false, &chunk_length))
			{
				byte_swap_data(&riff_chunk_type_bs_definition, &chunk_type, 1);

				if (chunk_type == WAVE_DATA_CHUNK_TYPE)
				{
					*size = chunk_length;
					offset += sizeof(chunk_length);

					if (!buffer || file_read_from_position(file, offset, chunk_length, false, buffer))
					{
						success = true;
					}

					break;
				}
				else
				{
					offset += sizeof(chunk_length) + ((chunk_length & 1) ? chunk_length + 1 : chunk_length);
				}
			}
		}

		file_close(file);
	}

	return success;
}

void sound_file_wave_format(sound_file_info const *info, long *size, void *buffer)
{
	if (info->significant_bits_per_sample == 8)
	{
		long sample_index = *size - 1;
		byte *source = (byte *)buffer + sample_index;
		short *destination = (short *)buffer + sample_index;

		while (sample_index-- >= 0)
		{
			long sample = (*source << 8) + *source;

			sample -= WAVE_8BIT_SAMPLE_BIAS;
			*destination = (short)sample;
			destination--;
			source--;
		}

		*size <<= 1;
	}
	else
	{
		match_assert(THIS_FILE, 283, info->significant_bits_per_sample==16);
	}
}
