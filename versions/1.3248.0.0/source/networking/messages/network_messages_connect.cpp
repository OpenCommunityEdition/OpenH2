#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_connect.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_messages_connect.cpp"

enum
{
	k_network_channel_flags_bits = 8,
	k_network_connect_refuse_reason_bits = 3,
	k_network_channel_closure_reason_bits = 5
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

class c_network_message_connect_closed
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- globals */

char const *k_connect_refuse_reason_strings[k_network_connect_refuse_reason_count] =
{
	"no-reason-given",
	"invalid-flags",
	"old-identifier",
	"unknown-stranger",
	"security-failed",
	"too-many-channels",
	"session-failed-to-add",
	"invalid-topology"
};

/* ---------- public code */

void c_network_message_connect_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_request const *message = static_cast<s_network_message_connect_request const *>(message_storage);

	match_assert(THIS_FILE, 49, message_storage_size==sizeof(struct s_network_message_connect_request));

	packet->push_structure("connect-request", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	packet->write_integer("identifier", message->channel_identifier, SIZEOF_BITS(unsigned long));
	packet->write_integer("flags", message->requested_channel_flags, k_network_channel_flags_bits);
	packet->pop_structure("connect-request", NONE);
}

bool c_network_message_connect_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_request *message = static_cast<s_network_message_connect_request *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 68, message_storage_size==sizeof(struct s_network_message_connect_request));

	packet->push_structure("connect-request", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(s_transport_secure_identifier));
	message->channel_identifier = packet->read_integer("identifier", SIZEOF_BITS(unsigned long));
	message->requested_channel_flags = packet->read_integer("flags", k_network_channel_flags_bits);
	packet->pop_structure("connect-request", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_connect_refuse::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_refuse const *message = static_cast<s_network_message_connect_refuse const *>(message_storage);

	match_assert(THIS_FILE, 90, message_storage_size==sizeof(struct s_network_message_connect_refuse));

	packet->push_structure("connect-refuse", NONE, 0);
	packet->write_integer("remote-identifier", message->remote_channel_identifier, SIZEOF_BITS(unsigned long));
	packet->write_integer("reason", message->connect_refuse_reason, k_network_connect_refuse_reason_bits);
	packet->pop_structure("connect-refuse", NONE);
}

bool c_network_message_connect_refuse::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_refuse *message = static_cast<s_network_message_connect_refuse *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 108, message_storage_size==sizeof(struct s_network_message_connect_refuse));

	packet->push_structure("connect-refuse", NONE, 0);
	message->remote_channel_identifier = packet->read_integer("remote-identifier", SIZEOF_BITS(unsigned long));
	message->connect_refuse_reason = static_cast<e_network_connect_refuse_reason>(packet->read_integer("reason", k_network_connect_refuse_reason_bits));
	packet->pop_structure("connect-refuse", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_connect_establish::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_establish const *message = static_cast<s_network_message_connect_establish const *>(message_storage);

	match_assert(THIS_FILE, 128, message_storage_size==sizeof(struct s_network_message_connect_establish));

	packet->push_structure("connect-establish", NONE, 0);
	packet->write_integer("remote-identifier", message->remote_channel_identifier, SIZEOF_BITS(unsigned long));
	packet->write_integer("identifier", message->channel_identifier, SIZEOF_BITS(unsigned long));
	packet->pop_structure("connect-establish", NONE);
}

bool c_network_message_connect_establish::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_establish *message = static_cast<s_network_message_connect_establish *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 145, message_storage_size==sizeof(struct s_network_message_connect_establish));

	packet->push_structure("connect-establish", NONE, 0);
	message->remote_channel_identifier = packet->read_integer("remote-identifier", SIZEOF_BITS(unsigned long));
	message->channel_identifier = packet->read_integer("identifier", SIZEOF_BITS(unsigned long));
	packet->pop_structure("connect-establish", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_connect_closed::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_connect_closed const *message = static_cast<s_network_message_connect_closed const *>(message_storage);

	match_assert(THIS_FILE, 165, message_storage_size==sizeof(struct s_network_message_connect_closed));

	packet->push_structure("connect-closed", NONE, 0);
	packet->write_integer("remote-identifier", message->remote_channel_identifier, SIZEOF_BITS(unsigned long));
	packet->write_integer("identifier", message->channel_identifier, SIZEOF_BITS(unsigned long));
	packet->write_integer("closure-reason", message->closure_reason, k_network_channel_closure_reason_bits);
	packet->pop_structure("connect-closed", NONE);
}

bool c_network_message_connect_closed::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_connect_closed *message = static_cast<s_network_message_connect_closed *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 184, message_storage_size==sizeof(struct s_network_message_connect_closed));

	packet->push_structure("connect-closed", NONE, 0);
	message->remote_channel_identifier = packet->read_integer("remote-identifier", SIZEOF_BITS(unsigned long));
	message->channel_identifier = packet->read_integer("identifier", SIZEOF_BITS(unsigned long));
	message->closure_reason = static_cast<e_network_channel_closure_reason>(packet->read_integer("closure-reason", k_network_channel_closure_reason_bits));
	packet->pop_structure("connect-closed", NONE);
	message_success = !packet->error_occurred();
	message_success = message_success && message->closure_reason >= 0 && message->closure_reason < k_network_channel_reason_count;

	return message_success;
}

void network_message_types_register_connect(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 203, message_collection);

	message_collection->register_message_type(
		_network_message_connect_request,
		"connect-request",
		0,
		sizeof(struct s_network_message_connect_request),
		sizeof(struct s_network_message_connect_request),
		c_network_message_connect_request::encode,
		c_network_message_connect_request::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_connect_refuse,
		"connect-refuse",
		0,
		sizeof(struct s_network_message_connect_refuse),
		sizeof(struct s_network_message_connect_refuse),
		c_network_message_connect_refuse::encode,
		c_network_message_connect_refuse::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_connect_establish,
		"connect-establish",
		0,
		sizeof(struct s_network_message_connect_establish),
		sizeof(struct s_network_message_connect_establish),
		c_network_message_connect_establish::encode,
		c_network_message_connect_establish::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_connect_closed,
		"connect-closed",
		0,
		sizeof(struct s_network_message_connect_closed),
		sizeof(struct s_network_message_connect_closed),
		c_network_message_connect_closed::encode,
		c_network_message_connect_closed::decode,
		NULL);
}

char const *network_message_connect_refuse_get_reason_string(long connect_refuse_reason)
{
	char const *reason_string = "<unknown>";

	if (connect_refuse_reason >= 0 && connect_refuse_reason < k_network_connect_refuse_reason_count)
	{
		reason_string = k_connect_refuse_reason_strings[connect_refuse_reason];
	}

	return reason_string;
}
