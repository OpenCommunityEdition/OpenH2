#ifndef __DATA_PACKET_GROUPS_H__
#define __DATA_PACKET_GROUPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data_packets.h"

/* ---------- types */

struct data_packet_group_packet
{
	short packet_class;
	data_packet_definition *definition;
};

struct data_packet_group_definition
{
	char const *name;
	short packet_type_count;
	short packet_class_count;
	long maximum_decoded_packet_size;
	long maximum_encoded_packet_size;
	data_packet_group_packet *packets;
};

/* ---------- prototypes */

void data_packet_group_initialize(data_packet_group_definition *group_definition);
char *data_packet_groups_get_error(void);
byte data_packet_group_decode_packet(data_packet_group_definition *group_definition, void *decoded_packet, void *encoded_packet, short *encoded_packet_size, short *packet_type, short *packet_version, short expected_packet_class);
byte data_packet_group_encode_packet(data_packet_group_definition *group_definition, void *decoded_packet, void *encoded_packet, short *encoded_packet_size, short packet_type, short packet_version);
byte data_packet_group_append_packet_header(data_packet_group_definition *group_definition, void *encoded_packet, short *encoded_packet_size, short packet_type);

#endif // __DATA_PACKET_GROUPS_H__
