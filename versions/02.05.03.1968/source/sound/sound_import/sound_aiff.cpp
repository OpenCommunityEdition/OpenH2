/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	AIFF_FORM_CHUNK_TYPE = 'FORM',
	AIFF_CONTAINER_TYPE = 'AIFF',
	AIFC_CONTAINER_TYPE = 'AIFC',
	AIFF_COMMON_CHUNK_TYPE = 'COMM',
	AIFF_SOUND_DATA_CHUNK_TYPE = 'SSND',
	AIFF_NO_COMPRESSION_TYPE = 'NONE',

	AIFF_EXTENDED_REAL_SIZE = 10
};

/* ---------- types */

struct aiff_container_chunk
{
	long chunk_type;
	long chunk_length;
	long container_type;
};

struct aiff_chunk
{
	long chunk_type;
	long chunk_length;
};

/* The offset and the block size of the samples are in front of them. */
struct aiff_sound_data_header
{
	long offset;
	long block_size;
};

#pragma pack(push, 2)
struct aiff_format_info_p1
{
	short channel_count;
	long sample_frame_count;
	short sample_size;
	byte sample_rate[AIFF_EXTENDED_REAL_SIZE];
	long compression_type;
};
#pragma pack(pop)

/* ---------- globals */

static byte_swap_code aiff_container_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition aiff_container_chunk_bs_definition =
{
	"aiff container chunk",
	sizeof(aiff_container_chunk),
	aiff_container_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code aiff_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition aiff_chunk_bs_definition =
{
	"aiff chunk",
	sizeof(aiff_chunk),
	aiff_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code aiff_format_info_p1_bs_codes[] =
{
	_begin_bs_array, 1,
	_2byte,
	_4byte,
	_2byte,
	AIFF_EXTENDED_REAL_SIZE,
	_4byte,
	_end_bs_array
};

static byte_swap_definition aiff_format_info_p1_bs_definition =
{
	"aiff format info p1",
	sizeof(aiff_format_info_p1),
	aiff_format_info_p1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte aiff_sample_rate_11k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0c, 0xac, 0x44 };
static byte aiff_sample_rate_22k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0d, 0xac, 0x44 };
static byte aiff_sample_rate_44k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0e, 0xac, 0x44 };

/* ---------- public code */

unsigned char sound_file_is_aiff(file_reference *file)
{
	unsigned char result = false;
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		aiff_container_chunk chunk;

		if (file_read_from_position(file, 0, sizeof(chunk), false, &chunk))
		{
			byte_swap_data(&aiff_container_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_FORM_CHUNK_TYPE
				&& (chunk.container_type == AIFF_CONTAINER_TYPE || chunk.container_type == AIFC_CONTAINER_TYPE))
			{
				result = true;
			}
		}

		file_close(file);
	}

	return result;
}

unsigned char sound_file_aiff_info_get(file_reference *file, sound_file_info *info)
{
	unsigned char success = false;
	long offset = sizeof(aiff_container_chunk);
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		aiff_chunk chunk;

		while (file_read_from_position(file, offset, sizeof(chunk), false, &chunk))
		{
			byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_COMMON_CHUNK_TYPE)
			{
				aiff_format_info_p1 format_info;

				offset += sizeof(chunk);

				if (file_read_from_position(file, offset, sizeof(format_info), false, &format_info))
				{
					byte_swap_data(&aiff_format_info_p1_bs_definition, &format_info, 1);

					if (!csmemcmp(aiff_sample_rate_11k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->samples_per_second = 11025;
						info->significant_bits_per_sample = format_info.sample_size;
						info->channel_count = format_info.channel_count;

						if (chunk.chunk_length == 18 || format_info.compression_type == AIFF_NO_COMPRESSION_TYPE)
						{
							success = true;
						}
					}
					else if (!csmemcmp(aiff_sample_rate_22k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->samples_per_second = 22050;
						info->significant_bits_per_sample = format_info.sample_size;
						info->channel_count = format_info.channel_count;

						if (chunk.chunk_length == 18 || format_info.compression_type == AIFF_NO_COMPRESSION_TYPE)
						{
							success = true;
						}
					}
					else if (!csmemcmp(aiff_sample_rate_44k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->samples_per_second = 44100;
						info->significant_bits_per_sample = format_info.sample_size;
						info->channel_count = format_info.channel_count;

						if (chunk.chunk_length == 18 || format_info.compression_type == AIFF_NO_COMPRESSION_TYPE)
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
				offset += sizeof(chunk) + ((chunk.chunk_length & 1) ? chunk.chunk_length + 1 : chunk.chunk_length);
			}
		}

		file_close(file);
	}

	return success;
}

unsigned char sound_file_aiff_raw_data_get(file_reference *file, long *size, void *buffer)
{
	unsigned char success = false;
	long offset = sizeof(aiff_container_chunk);
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		aiff_chunk chunk;

		while (file_read_from_position(file, offset, sizeof(chunk), false, &chunk))
		{
			byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_SOUND_DATA_CHUNK_TYPE)
			{
				*size = chunk.chunk_length - sizeof(aiff_sound_data_header);
				offset += sizeof(chunk) + sizeof(aiff_sound_data_header);

				if (!buffer || file_read_from_position(file, offset, *size, false, buffer))
				{
					success = true;
				}

				break;
			}
			else
			{
				offset += sizeof(chunk) + ((chunk.chunk_length & 1) ? chunk.chunk_length + 1 : chunk.chunk_length);
			}
		}

		file_close(file);

		if (success && buffer)
		{
			byte_swap_memory(buffer, *size >> 1, _2byte);
		}
	}

	return success;
}

void sound_file_aiff_format(sound_file_info const *info, long *size, void *buffer)
{
}
