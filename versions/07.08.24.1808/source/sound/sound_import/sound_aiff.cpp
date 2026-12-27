/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "memory/byte_swapping.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"
#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_import\\sound_aiff.cpp"

enum
{
	AIFF_FORM_CHUNK_TYPE = 'FORM',
	AIFF_CONTAINER_TYPE = 'AIFF',
	AIFC_CONTAINER_TYPE = 'AIFC',
	AIFF_COMMON_CHUNK_TYPE = 'COMM',
	AIFF_SOUND_DATA_CHUNK_TYPE = 'SSND',
	AIFF_MARKER_CHUNK_TYPE = 'MARK',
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

struct aiff_marker_header
{
	word marker_count;
};

#pragma pack(pop)

#pragma pack(push, 1)
/* A marker has its name behind it, as a pascal string with an even size. */
struct aiff_marker
{
	short id;
	long position;
	byte name_length;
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

static byte_swap_code aiff_marker_header_bs_codes[] =
{
	_begin_bs_array, 1,
	_2byte,
	_end_bs_array
};

static byte_swap_definition aiff_marker_header_bs_definition =
{
	"aiff marker chunk",
	sizeof(aiff_marker_header),
	aiff_marker_header_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

static byte_swap_code aiff_marker_bs_codes[] =
{
	_begin_bs_array, 1,
	_2byte,
	_4byte,
	1,
	_end_bs_array
};

static byte_swap_definition aiff_marker_bs_definition =
{
	"aiff marker",
	sizeof(aiff_marker),
	aiff_marker_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	false
};

/* ---------- prototypes */

static long extended_real_to_long(void const *data);

/* ---------- public code */

unsigned char sound_file_is_aiff(s_file_reference *file)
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

unsigned char sound_file_aiff_info_get(s_file_reference *file, sound_file_info *info)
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

					long samples_per_second = extended_real_to_long(format_info.sample_rate);

					info->samples_per_second = samples_per_second;
					info->significant_bits_per_sample = format_info.sample_size;
					info->channel_count = format_info.channel_count;

					if (chunk.chunk_length == 18 || format_info.compression_type == AIFF_NO_COMPRESSION_TYPE)
					{
						success = true;
					}
				}

				break;
			}

			offset += sizeof(chunk) + ((chunk.chunk_length & 1) ? chunk.chunk_length + 1 : chunk.chunk_length);
		}

		file_close(file);
	}

	return success;
}

unsigned char sound_file_aiff_raw_data_get(s_file_reference *file, long *size, void *buffer)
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
				offset += sizeof(chunk) + sizeof(aiff_sound_data_header);
				*size = chunk.chunk_length - sizeof(aiff_sound_data_header);

				if (!buffer || file_read_from_position(file, offset, *size, false, buffer))
				{
					success = true;
				}

				break;
			}

			offset += sizeof(chunk) + ((chunk.chunk_length & 1) ? chunk.chunk_length + 1 : chunk.chunk_length);
		}

		file_close(file);
	}

	if (success && buffer)
	{
		byte_swap_memory(buffer, *size >> 1, _2byte);
	}

	return success;
}

unsigned char sound_file_aiff_markers_get(s_file_reference *file, array_template<sound_file_marker> *out_markers)
{
	unsigned char success = false;
	long offset = sizeof(aiff_container_chunk);
	unsigned long dwErrorCode = 0;

	match_assert(THIS_FILE, 277, out_markers);

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		aiff_chunk chunk;
		aiff_marker_header marker_chunk;

		while (file_read_from_position(file, offset, sizeof(chunk), true, &chunk))
		{
			byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_MARKER_CHUNK_TYPE)
			{
				offset += sizeof(chunk);

				/* an original bug: the file stays open when it cannot be read */
				if (!file_read_from_position(file, offset, sizeof(marker_chunk), false, &marker_chunk))
				{
					goto done;
				}

				offset += sizeof(marker_chunk);
				byte_swap_data(&aiff_marker_header_bs_definition, &marker_chunk, 1);

				for (long marker_index = 0; marker_index < marker_chunk.marker_count; marker_index++)
				{
					aiff_marker marker;
					long name_size;
					char marker_name_buffer[256];

					if (!file_read_from_position(file, offset, sizeof(marker), false, &marker))
					{
						break;
					}

					byte_swap_data(&aiff_marker_bs_definition, &marker, 1);
					offset += sizeof(marker);
					name_size = align_up(marker.name_length + 1, 1) - 1;

					if (!file_read_from_position(file, offset, name_size, false, marker_name_buffer))
					{
						goto done;
					}

					offset += name_size;
					marker_name_buffer[marker.name_length] = '\0';

					sound_file_marker &out_marker = out_markers->new_element();

					out_marker.id = marker.id;
					out_marker.position = marker.position;
					out_marker.name.set(marker_name_buffer);
				}

				success = true;
				break;
			}

			offset += sizeof(chunk) + ((chunk.chunk_length & 1) ? chunk.chunk_length + 1 : chunk.chunk_length);
		}

		file_close(file);
	}

done:
	return success;
}

void sound_file_aiff_write(s_file_reference *file, sound_file_info const *info, long size, void *buffer)
{
	unsigned long dwErrorCode = 0;

	if (file_open(file, FLAG(_permission_write_bit), &dwErrorCode))
	{
		long offset = sizeof(aiff_container_chunk);
		aiff_chunk chunk;
		aiff_format_info_p1 format_info;
		aiff_container_chunk header;

		chunk.chunk_type = AIFF_COMMON_CHUNK_TYPE;
		chunk.chunk_length = sizeof(format_info);
		byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);
		file_write_to_position(file, offset, sizeof(chunk), &chunk);
		offset += sizeof(chunk);

		format_info.sample_size = info->significant_bits_per_sample;
		format_info.channel_count = info->channel_count;
		format_info.compression_type = AIFF_NO_COMPRESSION_TYPE;

		switch (info->samples_per_second)
		{
		case 11025:
			csmemcpy(format_info.sample_rate, aiff_sample_rate_11k, sizeof(format_info.sample_rate));
			break;
		case 22050:
			csmemcpy(format_info.sample_rate, aiff_sample_rate_22k, sizeof(format_info.sample_rate));
			break;
		case 44100:
			csmemcpy(format_info.sample_rate, aiff_sample_rate_44k, sizeof(format_info.sample_rate));
			break;
		}

		format_info.sample_frame_count = size / (info->channel_count * info->significant_bits_per_sample / CHAR_BITS);
		byte_swap_data(&aiff_format_info_p1_bs_definition, &format_info, 1);
		file_write_to_position(file, offset, sizeof(format_info), &format_info);
		offset += sizeof(format_info);

		chunk.chunk_type = AIFF_SOUND_DATA_CHUNK_TYPE;
		chunk.chunk_length = size + sizeof(aiff_sound_data_header);
		byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);
		file_write_to_position(file, offset, sizeof(chunk), &chunk);
		offset += sizeof(chunk) + sizeof(aiff_sound_data_header);

		/* the samples are swapped where they are, and swapped back */
		byte_swap_memory(buffer, size >> 1, _2byte);
		file_write_to_position(file, offset, size, buffer);
		byte_swap_memory(buffer, size >> 1, _2byte);
		offset += size;

		header.chunk_type = AIFF_FORM_CHUNK_TYPE;
		header.chunk_length = offset - sizeof(aiff_chunk);
		header.container_type = AIFF_CONTAINER_TYPE;
		byte_swap_data(&aiff_container_chunk_bs_definition, &header, 1);
		file_write_to_position(file, 0, sizeof(header), &header);

		file_close(file);
	}
}

/* It is called for each parameter and does nothing. The name is ours. */
template<typename t_type>
inline t_type const &unused_parameter(t_type const &parameter)
{
	return parameter;
}

void sound_file_aiff_format(sound_file_info const *info, long *size, void *buffer)
{
	unused_parameter(info);
	unused_parameter(size);
	unused_parameter(buffer);
}

/* ---------- private code */

#define UNSIGNED_TO_DOUBLE(u) (((double)((long)((u) - 2147483647L - 1))) + 2147483648.0)

/* ConvertFromIeeeExtended of Apple's machine-independent I/O routines for IEEE floating-point numbers (1988-1991) */
static long extended_real_to_long(void const *data)
{
	byte const *bytes = (byte const *)data;
	double f;
	long exponent = ((bytes[0] & 0x7F) << 8) | (bytes[1] & 0xFF);
	unsigned long high_mantissa = ((unsigned long)(bytes[2] & 0xFF) << 24)
		| ((unsigned long)(bytes[3] & 0xFF) << 16)
		| ((unsigned long)(bytes[4] & 0xFF) << 8)
		| ((unsigned long)(bytes[5] & 0xFF));
	unsigned long low_mantissa = ((unsigned long)(bytes[6] & 0xFF) << 24)
		| ((unsigned long)(bytes[7] & 0xFF) << 16)
		| ((unsigned long)(bytes[8] & 0xFF) << 8)
		| ((unsigned long)(bytes[9] & 0xFF));

	if (exponent == 0 && high_mantissa == 0 && low_mantissa == 0)
	{
		f = 0;
	}
	else
	{
		if (exponent == 0x7FFF)
		{
			f = HUGE_VAL;
		}
		else
		{
			exponent -= 16383;
			f = ldexp(UNSIGNED_TO_DOUBLE(high_mantissa), exponent -= 31);
			f += ldexp(UNSIGNED_TO_DOUBLE(low_mantissa), exponent -= 32);
		}
	}

	if (bytes[0] & 0x80)
	{
		return (long)-f;
	}
	else
	{
		return (long)f;
	}
}
