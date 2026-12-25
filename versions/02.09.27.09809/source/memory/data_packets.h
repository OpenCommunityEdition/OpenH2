#ifndef __DATA_PACKETS_H__
#define __DATA_PACKETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	__pack_pad = 0,
	__pack_char,
	__pack_short,
	__pack_long,
	__pack_int64,
	__pack_string,
	__pack_data,
	__pack_array,
	__pack_fixed_data,
	__pack_end,
	NUMBER_OF_PACKET_FIELD_TYPES,
};

/* ---------- types */

struct data_packet_field
{
	short type;
	short count;
	short first_version;
	short last_version;
	short size;
};

struct data_packet_definition
{
	char const *name;
	unsigned long flags;
	short size;
	short version;
	data_packet_field *fields;
	byte initialized_flag;
};

/* ---------- prototypes */

void data_packet_verify(data_packet_definition *packet_definition);
byte data_packet_encode(data_packet_definition *packet_definition, short version, void *packet, void *buffer, short *buffer_size, short maximum_buffer_size);
byte data_packet_decode(data_packet_definition *packet_definition, void *encoded_packet, short encoded_packet_size, void *decoded_packet, short *version_reference, short *actual_encoded_packet_size_reference);

#endif // __DATA_PACKETS_H__
