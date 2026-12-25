#ifndef __DATA_ENCODING_H__
#define __DATA_ENCODING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct byte_swap_definition;

/* ---------- types */

struct data_encoding_state
{
	void *buffer;
	long offset;
	long buffer_size;
	byte overflow_flag;
};

/* ---------- prototypes */

void data_encode_new(data_encoding_state *state, void *buffer, long buffer_size);
byte data_encode_memory(data_encoding_state *state, void *buffer, short count, long code);
byte data_encode_integer(data_encoding_state *state, long value, long maximum_value);
byte data_encode_structures(data_encoding_state *state, void *source_structures, short structure_count, byte_swap_definition *bs_definition);
byte data_encode_array(data_encoding_state *state, long element_count_size, void *source_array, long element_count, byte_swap_definition *bs_definition);
byte data_encode_string(data_encoding_state *state, char *source_string, short maximum_string_length);
void data_decode_new(data_encoding_state *state, void *buffer, long buffer_size);
void *data_decode_structures(data_encoding_state *state, short structure_count, byte_swap_definition *bs_definition);
void *data_decode_memory(data_encoding_state *state, short count, long code);
byte data_decode_byte(data_encoding_state *state);
short data_decode_short(data_encoding_state *state);
long data_decode_long(data_encoding_state *state);
unsigned __int64 data_decode_int64(data_encoding_state *state);
long data_decode_integer(data_encoding_state *state, long maximum_value);
void *data_decode_array(data_encoding_state *state, long element_count_size, long *element_count_reference, long maximum_element_count, byte_swap_definition *bs_definition);
char *data_decode_string(data_encoding_state *state, short maximum_string_length);

#endif // __DATA_ENCODING_H__
