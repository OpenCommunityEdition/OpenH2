/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_messages_connect.cpp"

enum
{
	k_network_channel_flags_bits = 8,
	k_network_connect_refuse_reason_bits = 3
};

/* ---------- types */

class c_network_message_connect_request
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_connect_refuse
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_connect_establish
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_connect_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_request const *message = static_cast<s_network_message_connect_request const *>(message_storage);

	match_assert(THIS_FILE, 29, message_storage_size==sizeof(struct s_network_message_connect_request));

	packet->write_identifier("connect-request");
	packet->write_integer("flags", message->requested_channel_flags, k_network_channel_flags_bits);
}

bool c_network_message_connect_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_request *message = static_cast<s_network_message_connect_request *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 45, message_storage_size==sizeof(struct s_network_message_connect_request));

	packet->read_identifier("connect-request");
	message->requested_channel_flags = packet->read_integer("flags", k_network_channel_flags_bits);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_connect_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_refuse const *message = static_cast<s_network_message_connect_refuse const *>(message_storage);

	match_assert(THIS_FILE, 63, message_storage_size==sizeof(struct s_network_message_connect_refuse));

	packet->write_identifier("connect-refuse");
	packet->write_integer("reason", message->connect_refuse_reason, k_network_connect_refuse_reason_bits);
}

bool c_network_message_connect_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_refuse *message = static_cast<s_network_message_connect_refuse *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 79, message_storage_size==sizeof(struct s_network_message_connect_refuse));

	packet->read_identifier("connect-refuse");
	message->connect_refuse_reason = (e_network_connect_refuse_reason)packet->read_integer("reason", k_network_connect_refuse_reason_bits);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_connect_establish::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	match_assert(THIS_FILE, 95, message_storage_size==sizeof(struct s_network_message_connect_establish));

	packet->write_identifier("connect-establish");
}

bool c_network_message_connect_establish::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	bool message_success;

	match_assert(THIS_FILE, 109, message_storage_size==sizeof(struct s_network_message_connect_establish));

	packet->read_identifier("connect-establish");
	message_success = !packet->error_occurred();

	return message_success;
}

void network_message_types_register_connect(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 123, message_collection);

	message_collection->register_message_type(
		_network_message_connect_request,
		"connect-request",
		0,
		sizeof(s_network_message_connect_request),
		c_network_message_connect_request::encode,
		c_network_message_connect_request::decode);
	message_collection->register_message_type(
		_network_message_connect_refuse,
		"connect-refuse",
		0,
		sizeof(s_network_message_connect_refuse),
		c_network_message_connect_refuse::encode,
		c_network_message_connect_refuse::decode);
	message_collection->register_message_type(
		_network_message_connect_establish,
		"connect-establish",
		0,
		sizeof(s_network_message_connect_establish),
		c_network_message_connect_establish::encode,
		c_network_message_connect_establish::decode);
}

char const *network_message_connect_refuse_get_reason_string(long connect_refuse_reason)
{
	char const *reason_string = "<unknown>";

	switch (connect_refuse_reason)
	{
	case _network_connect_refuse_reason_none:
		reason_string = "no-reason-given";
		break;

	case _network_connect_refuse_reason_invalid_channel_flags:
		reason_string = "invalid-flags";
		break;

	case _network_connect_refuse_reason_not_in_session:
		reason_string = "not-in-session";
		break;

	case _network_connect_refuse_reason_too_many_channels:
		reason_string = "too-many-channels";
		break;

	case _network_connect_refuse_reason_invalid_topology:
		reason_string = "invalid-topology";
		break;
	}

	return reason_string;
}
