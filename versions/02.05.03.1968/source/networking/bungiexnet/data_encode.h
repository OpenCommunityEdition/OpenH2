#ifndef __DATA_ENCODE_H__
#define __DATA_ENCODE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"

/* ---------- constants */

/* The encoding of a structure is a list of these, _encode_end is the last one. */
enum
{
	_encode_byte = 0,
	_encode_word,
	_encode_dword,
	_encode_qword,
	_encode_float,
	_encode_double,
	_encode_ascii_string,                            /* the next word is the maximum number of characters */
	_encode_utf16_string,
	_encode_utf32_string,
	_encode_pad,                                     /* the next word is the number of bytes */
	_encode_raw,
	_encode_array,                                   /* a word with the number of elements, the next word is the maximum; ends with _encode_end */
	_encode_end,
	k_number_of_encoding_tokens
};

/* ---------- prototypes */

bool data_encode(void *structure, long structure_size, word *encoding, void *encoded_buffer, long *encoded_buffer_size, bool byte_swap);
bool data_decode(void *structure, long structure_size, word *encoding, void *encoded_buffer, long encoded_buffer_size, bool byte_swap);

/* ---------- public code */

inline real BYTE_SWAPPED_FLOAT_PTR(real *value)
{
	dword swapped_value = SWAP4(*(dword *)value);

	return *(real *)&swapped_value;
}

inline double BYTE_SWAPPED_DOUBLE_PTR(double *value)
{
	unsigned __int64 swapped_value = SWAP8(*(unsigned __int64 *)value);

	return *(double *)&swapped_value;
}

#endif // __DATA_ENCODE_H__
