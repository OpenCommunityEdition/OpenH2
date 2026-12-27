/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/byte_swapping.h"
#include "networking/bungiexnet/data_encode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\bungiexnet\\data_encode.cpp"

/* ---------- prototypes */

static long encode_next_element_recursive(word *encoding, byte *source, byte *destination, byte *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static long calculate_array_encoding_size(word *encoding, long *size);
static bool encode_byte(byte *source, byte *destination, byte *source_end, long *bytes_read, long *bytes_written);
static bool encode_word(word *source, word *destination, word *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_dword(dword *source, dword *destination, dword *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_qword(unsigned __int64 *source, unsigned __int64 *destination, unsigned __int64 *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_float(real *source, real *destination, real *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_double(double *source, double *destination, double *source_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_ascii_string(char *source, char *destination, char *source_end, word maximum_length, long *bytes_read, long *bytes_written);
static bool encode_utf16_string(word *source, word *destination, word *source_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap);
static bool encode_utf32_string(dword *source, dword *destination, dword *source_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap);
static long decode_next_element_recursive(word *encoding, byte *source, byte *destination, byte *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_byte(byte *source, byte *destination, byte *destination_end, long *bytes_read, long *bytes_written);
static bool decode_word(word *source, word *destination, word *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_dword(dword *source, dword *destination, dword *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_qword(unsigned __int64 *source, unsigned __int64 *destination, unsigned __int64 *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_float(real *source, real *destination, real *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_double(double *source, double *destination, double *destination_end, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_ascii_string(char *source, char *destination, char *destination_end, word maximum_length, long *bytes_read, long *bytes_written);
static bool decode_utf16_string(word *source, word *destination, word *destination_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap);
static bool decode_utf32_string(dword *source, dword *destination, dword *destination_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap);

/* ---------- public code */

bool data_encode(void *structure, long structure_size, word *encoding, void *encoded_buffer, long *encoded_buffer_size, bool byte_swap)
{
	bool success;

	match_assert(THIS_FILE, 84, structure != NULL);
	match_assert(THIS_FILE, 85, encoding != NULL);
	match_assert(THIS_FILE, 86, encoded_buffer != NULL);
	match_assert(THIS_FILE, 87, encoded_buffer_size != NULL);

	if (*encoded_buffer_size >= structure_size)
	{
		byte *source_cursor = (byte *)structure;
		byte *destination_cursor = (byte *)encoded_buffer;
		byte *source_end = source_cursor + structure_size;

		success = true;

		while (*encoding != _encode_end)
		{
			long bytes_read;
			long bytes_written;
			long tokens_consumed = encode_next_element_recursive(encoding, source_cursor, destination_cursor, source_end, &bytes_read, &bytes_written, byte_swap);

			if (tokens_consumed > 0)
			{
				encoding += tokens_consumed;
				source_cursor += bytes_read;
				destination_cursor += bytes_written;
			}
			else
			{
				success = false;
				break;
			}
		}

		if (success)
		{
			if (source_cursor == (byte *)structure + structure_size)
			{
				*encoded_buffer_size = destination_cursor - (byte *)encoded_buffer;
			}
			else
			{
				error(_error_silent, "encoding/structure size mismatch (structure= #%ld bytes, encoded #%ld bytes)", structure_size, source_cursor - (byte *)structure);
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "encoding error: data_encode() failed: encoded buffer size must be >= unencoded structure size");
		success = false;
	}

	return success;
}

bool data_decode(void *structure, long structure_size, word *encoding, void *encoded_buffer, long encoded_buffer_size, bool byte_swap)
{
	bool success;

	match_assert(THIS_FILE, 148, structure != NULL);
	match_assert(THIS_FILE, 149, encoding != NULL);
	match_assert(THIS_FILE, 150, encoded_buffer != NULL);
	match_assert(THIS_FILE, 151, encoded_buffer_size > 0);

	if (encoded_buffer_size <= structure_size)
	{
		byte *source_cursor = (byte *)encoded_buffer;
		byte *destination_cursor = (byte *)structure;
		byte *destination_end_position = (byte *)structure + structure_size;

		success = true;

		while (*encoding != _encode_end)
		{
			long bytes_read;
			long bytes_written;
			long tokens_consumed = decode_next_element_recursive(encoding, source_cursor, destination_cursor, destination_end_position, &bytes_read, &bytes_written, byte_swap);

			if (tokens_consumed > 0)
			{
				encoding += tokens_consumed;
				source_cursor += bytes_read;
				destination_cursor += bytes_written;
			}
			else
			{
				success = false;
				break;
			}
		}

		if (success)
		{
			if (destination_cursor != (byte *)structure + structure_size || source_cursor != (byte *)encoded_buffer + encoded_buffer_size)
			{
				error(_error_silent, "decoding error: encoding/structure size mismatch (structure= #%ld bytes, encoded buffer size= #%ld bytes, decoded #%ld bytes into #%ld bytes of the structure)", structure_size, encoded_buffer_size, source_cursor - (byte *)encoded_buffer, destination_cursor - (byte *)structure);
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "data_decode(): insufficient space to decode data");
		success = false;
	}

	return success;
}

/* ---------- private code */

static long encode_next_element_recursive(word *encoding, byte *source, byte *destination, byte *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	long result;

	switch (*encoding)
	{
	case _encode_byte:
		result = encode_byte(source, destination, source_end, bytes_read, bytes_written) ? 1 : 0;
		break;
	case _encode_word:
		result = encode_word((word *)source, (word *)destination, (word *)source_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_dword:
		result = encode_dword((dword *)source, (dword *)destination, (dword *)source_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_qword:
		result = encode_qword((unsigned __int64 *)source, (unsigned __int64 *)destination, (unsigned __int64 *)source_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_float:
		result = encode_float((real *)source, (real *)destination, (real *)source_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_double:
		result = encode_double((double *)source, (double *)destination, (double *)source_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_ascii_string:
		result = encode_ascii_string((char *)source, (char *)destination, (char *)source_end, encoding[1], bytes_read, bytes_written) ? 2 : 0;
		break;
	case _encode_utf16_string:
		result = encode_utf16_string((word *)source, (word *)destination, (word *)source_end, encoding[1], bytes_read, bytes_written, byte_swap) ? 2 : 0;
		break;
	case _encode_utf32_string:
		result = encode_utf32_string((dword *)source, (dword *)destination, (dword *)source_end, encoding[1], bytes_read, bytes_written, byte_swap) ? 2 : 0;
		break;
	case _encode_pad:
		if (source + encoding[1] <= source_end)
		{
			*bytes_read = encoding[1];
			*bytes_written = 0;
			result = 2;
		}
		else
		{
			error(_error_silent, "number of _encode_pad tokens would exceed the size of the unencoded structure");
			result = 0;
		}
		break;
	case _encode_raw:
		if (source + encoding[1] <= source_end)
		{
			csmemcpy(destination, source, encoding[1]);
			*bytes_written = encoding[1];
			*bytes_read = *bytes_written;
			result = 2;
		}
		else
		{
			error(_error_silent, "_encode_raw size would exceed the size of the unencoded structure");
			result = 0;
		}
		break;
	case _encode_array:
		if (source + sizeof(word) > source_end)
		{
			error(_error_silent, "failed to encode array, unable to read array count from unencoded struct");
			result = 0;
		}
		else
		{
			word maximum_element_count = *++encoding;
			word array_count = *(word *)source;

			*(word *)destination = byte_swap ? SWAP2(array_count) : array_count;
			source += sizeof(word);
			destination += sizeof(word);
			encoding++;
			result = 2;
			*bytes_written = sizeof(word);
			*bytes_read = sizeof(word);

			word element_index;
			word *array_encoding;

			for (element_index = 0; element_index < array_count && result; element_index++)
			{
				long token_count;
				long member_bytes_read;
				long member_bytes_written;

				for (array_encoding = encoding; *array_encoding != _encode_end; array_encoding += token_count)
				{
					token_count = encode_next_element_recursive(array_encoding, source, destination, source_end, &member_bytes_read, &member_bytes_written, byte_swap);

					if (token_count > 0)
					{
						source += member_bytes_read;
						*bytes_written += member_bytes_written;
						destination += member_bytes_written;
					}
					else
					{
						error(_error_silent, "failed to encode array member data elements");
						result = 0;
						break;
					}
				}
			}

			if (result > 0)
			{
				long element_size;

				result += calculate_array_encoding_size(encoding, &element_size);
				*bytes_read += maximum_element_count * element_size;
			}
		}
		break;
	case _encode_end:
		error(_error_silent, "unexpected _encode_end token encountered");
		break;
	default:
		error(_error_silent, "invalid encoding specifier '%c'", *encoding);
		result = 0;
		break;
	}

	return result;
}

static long calculate_array_encoding_size(word *encoding, long *size)
{
	long token_count;
	word *first_encoding;

	*size = 0;
	token_count = 0;

	/* While it looks for the end, token_count is the depth of nested arrays. */
	for (first_encoding = encoding; token_count >= 0; encoding++)
	{
		switch (*encoding)
		{
		case _encode_byte:
			*size += sizeof(byte);
			break;
		case _encode_word:
			*size += sizeof(word);
			break;
		case _encode_dword:
			*size += sizeof(dword);
			break;
		case _encode_qword:
			*size += sizeof(unsigned __int64);
			break;
		case _encode_float:
			*size += sizeof(real);
			break;
		case _encode_double:
			*size += sizeof(double);
			break;
		case _encode_ascii_string:
			encoding++;
			*size += *encoding;
			break;
		case _encode_utf16_string:
			encoding++;
			*size += *encoding * sizeof(word);
			break;
		case _encode_utf32_string:
			encoding++;
			*size += *encoding * sizeof(dword);
			break;
		case _encode_pad:
			encoding++;
			*size += *encoding;
			break;
		case _encode_raw:
			encoding++;
			*size += *encoding;
			break;
		case _encode_array:
			token_count++;
			break;
		case _encode_end:
			token_count--;
			break;
		default:
			match_assert(THIS_FILE, 232, !"unknown encoding token type");
			break;
		}
	}

	token_count = encoding - first_encoding;

	return token_count;
}

static bool encode_byte(byte *source, byte *destination, byte *source_end, long *bytes_read, long *bytes_written)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_byte() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_word(word *source, word *destination, word *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = byte_swap ? SWAP2(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_word() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_dword(dword *source, dword *destination, dword *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = byte_swap ? SWAP4(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_dword() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_qword(unsigned __int64 *source, unsigned __int64 *destination, unsigned __int64 *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = byte_swap ? SWAP8(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_qword() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_float(real *source, real *destination, real *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = byte_swap ? BYTE_SWAPPED_FLOAT_PTR(source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_float() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_double(double *source, double *destination, double *source_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + 1 <= source_end)
	{
		*destination = byte_swap ? BYTE_SWAPPED_DOUBLE_PTR(source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "encode_double() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_ascii_string(char *source, char *destination, char *source_end, word maximum_length, long *bytes_read, long *bytes_written)
{
	bool result;

	if (source + maximum_length <= source_end)
	{
		byte *length = (byte *)destination++;

		*length = 0;
		result = true;

		while (*source != 0)
		{
			if (source == source_end || *length == 0xFE)
			{
				error(_error_silent, "error encoding ascii string; string was too long, or not properly terminated");
				result = false;
				break;
			}

			*destination++ = *source++;
			(*length)++;
		}

		if (result)
		{
			*bytes_read = maximum_length;
			*bytes_written = *length + 1;
		}
	}
	else
	{
		error(_error_silent, "encode_ascii_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_utf16_string(word *source, word *destination, word *source_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + maximum_length <= source_end)
	{
		word *length = destination++;

		*length = 0;
		result = true;

		while (*source != 0)
		{
			if (source == source_end || *length == 0xFFFE)
			{
				error(_error_silent, "error encoding utf16 string; string was too long, or not properly terminated");
				result = false;
				break;
			}

			*destination++ = byte_swap ? SWAP2(*source) : *source;
			source++;
			(*length)++;
		}

		if (result)
		{
			*bytes_read = maximum_length * sizeof(word);
			*bytes_written = (*length + 1) * sizeof(word);

			if (byte_swap)
			{
				*length = SWAP2(*length);
			}
		}
	}
	else
	{
		error(_error_silent, "encode_utf16_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool encode_utf32_string(dword *source, dword *destination, dword *source_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (source + maximum_length <= source_end)
	{
		dword *length = destination++;

		*length = 0;
		result = true;

		while (*source != 0)
		{
			if (source == source_end || *length == 0xFFFE)
			{
				error(_error_silent, "error encoding utf32 string; string was too long, or not properly terminated");
				result = false;
				break;
			}

			*destination++ = byte_swap ? SWAP4(*source) : *source;
			source++;
			(*length)++;
		}

		if (result)
		{
			*bytes_read = maximum_length * sizeof(dword);
			*bytes_written = (*length + 1) * sizeof(dword);

			if (byte_swap)
			{
				*length = SWAP4(*length);
			}
		}
	}
	else
	{
		error(_error_silent, "encode_utf32_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static long decode_next_element_recursive(word *encoding, byte *source, byte *destination, byte *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	long result;

	switch (*encoding)
	{
	case _encode_byte:
		result = decode_byte(source, destination, destination_end, bytes_read, bytes_written) ? 1 : 0;
		break;
	case _encode_word:
		result = decode_word((word *)source, (word *)destination, (word *)destination_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_dword:
		result = decode_dword((dword *)source, (dword *)destination, (dword *)destination_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_qword:
		result = decode_qword((unsigned __int64 *)source, (unsigned __int64 *)destination, (unsigned __int64 *)destination_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_float:
		result = decode_float((real *)source, (real *)destination, (real *)destination_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_double:
		result = decode_double((double *)source, (double *)destination, (double *)destination_end, bytes_read, bytes_written, byte_swap) ? 1 : 0;
		break;
	case _encode_ascii_string:
		result = decode_ascii_string((char *)source, (char *)destination, (char *)destination_end, encoding[1], bytes_read, bytes_written) ? 2 : 0;
		break;
	case _encode_utf16_string:
		result = decode_utf16_string((word *)source, (word *)destination, (word *)destination_end, encoding[1], bytes_read, bytes_written, byte_swap) ? 2 : 0;
		break;
	case _encode_utf32_string:
		result = decode_utf32_string((dword *)source, (dword *)destination, (dword *)destination_end, encoding[1], bytes_read, bytes_written, byte_swap) ? 2 : 0;
		break;
	case _encode_pad:
		if (destination + encoding[1] <= destination_end)
		{
			*bytes_read = 0;
			*bytes_written = encoding[1];
			result = 2;
		}
		else
		{
			error(_error_silent, "number of _encode_pad tokens would exceed the size of the unencoded structure");
			result = 0;
		}
		break;
	case _encode_raw:
		if (destination + encoding[1] <= destination_end)
		{
			csmemcpy(destination, source, encoding[1]);
			*bytes_written = encoding[1];
			*bytes_read = *bytes_written;
			result = 2;
		}
		else
		{
			error(_error_silent, "_encode_raw size would exceed the size of the unencoded structure");
			result = 0;
		}
		break;
	case _encode_array:
		if (destination + sizeof(word) > destination_end)
		{
			error(_error_silent, "failed to decode array, unable to read array count from unencoded struct");
			result = 0;
		}
		else
		{
			word maximum_element_count = *++encoding;
			word array_count = byte_swap ? SWAP2(*(word *)source) : *(word *)source;

			*(word *)destination = array_count;
			source += sizeof(word);
			destination += sizeof(word);
			encoding++;
			result = 2;
			*bytes_written = sizeof(word);
			*bytes_read = sizeof(word);

			word element_index;
			word *array_encoding;

			for (element_index = 0; element_index < array_count && result; element_index++)
			{
				long token_count;
				long member_bytes_read;
				long member_bytes_written;

				for (array_encoding = encoding; *array_encoding != _encode_end; array_encoding += token_count)
				{
					token_count = decode_next_element_recursive(array_encoding, source, destination, destination_end, &member_bytes_read, &member_bytes_written, byte_swap);

					if (token_count > 0)
					{
						*bytes_read += member_bytes_read;
						source += member_bytes_read;
						destination += member_bytes_written;
					}
					else
					{
						error(_error_silent, "failed to decode array member data elements");
						result = 0;
						break;
					}
				}
			}

			if (result > 0)
			{
				long element_size;

				result += calculate_array_encoding_size(encoding, &element_size);
				*bytes_written += maximum_element_count * element_size;
			}
		}
		break;
	case _encode_end:
		error(_error_silent, "unexpected _encode_end token encountered");
		break;
	default:
		error(_error_silent, "invalid encoding specifier '%c'", *encoding);
		result = 0;
		break;
	}

	return result;
}

static bool decode_byte(byte *source, byte *destination, byte *destination_end, long *bytes_read, long *bytes_written)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_byte() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_word(word *source, word *destination, word *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = byte_swap ? SWAP2(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_word() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_dword(dword *source, dword *destination, dword *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = byte_swap ? SWAP4(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_dword() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_qword(unsigned __int64 *source, unsigned __int64 *destination, unsigned __int64 *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = byte_swap ? SWAP8(*source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_qword() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_float(real *source, real *destination, real *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = byte_swap ? BYTE_SWAPPED_FLOAT_PTR(source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_float() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_double(double *source, double *destination, double *destination_end, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + 1 <= destination_end)
	{
		*destination = byte_swap ? BYTE_SWAPPED_DOUBLE_PTR(source) : *source;
		*bytes_read = sizeof(*source);
		*bytes_written = sizeof(*destination);
		result = true;
	}
	else
	{
		error(_error_silent, "decode_double() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_ascii_string(char *source, char *destination, char *destination_end, word maximum_length, long *bytes_read, long *bytes_written)
{
	bool result;

	if (destination + maximum_length <= destination_end)
	{
		byte length = *source++;

		if (length < maximum_length)
		{
			byte index;

			result = true;

			for (index = 0; index < length; index++)
			{
				*destination++ = *source++;
			}

			*destination = 0;
			*bytes_read = length + 1;
			*bytes_written = maximum_length;
		}
		else
		{
			error(_error_silent, "error decoding ascii string; length > maximum string length");
			result = false;
		}
	}
	else
	{
		error(_error_silent, "decode_ascii_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_utf16_string(word *source, word *destination, word *destination_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + maximum_length <= destination_end)
	{
		word length = byte_swap ? SWAP2(*source) : *source;

		if (length < maximum_length)
		{
			word index;

			result = true;

			for (index = 0; index < length; index++)
			{
				source++;
				*destination++ = byte_swap ? SWAP2(*source) : *source;
			}

			*destination = 0;
			*bytes_read = (length + 1) * sizeof(word);
			*bytes_written = maximum_length * sizeof(word);
		}
		else
		{
			error(_error_silent, "error decoding utf16 string; length > maximum string length");
			result = false;
		}
	}
	else
	{
		error(_error_silent, "decode_utf16_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}

static bool decode_utf32_string(dword *source, dword *destination, dword *destination_end, word maximum_length, long *bytes_read, long *bytes_written, bool byte_swap)
{
	bool result;

	if (destination + maximum_length <= destination_end)
	{
		dword length = byte_swap ? SWAP4(*source) : *source;

		if (length < maximum_length)
		{
			dword index;

			result = true;

			for (index = 0; index < length; index++)
			{
				source++;
				*destination++ = byte_swap ? SWAP4(*source) : *source;
			}

			*destination = 0;
			*bytes_read = (length + 1) * sizeof(dword);
			*bytes_written = maximum_length * sizeof(dword);
		}
		else
		{
			error(_error_silent, "error decoding utf32 string; length > maximum string length");
			result = false;
		}
	}
	else
	{
		error(_error_silent, "decode_utf32_string() failed: would have exceeded struct size");
		result = false;
	}

	return result;
}
