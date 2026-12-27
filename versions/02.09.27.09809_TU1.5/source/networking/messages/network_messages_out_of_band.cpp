/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_out_of_band.h"
#include "networking/network_game_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_messages_out_of_band.cpp"

enum
{
	k_network_qos_response_bits = 2
};

/* ---------- types */

class c_network_message_ping
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_pong
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_broadcast_search
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_broadcast_reply
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_ping::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_ping const *message = (s_network_message_ping const *)message_storage;

	match_assert(THIS_FILE, 34, message_storage_size==sizeof(struct s_network_message_ping));

	packet->push_structure("ping", NONE, 0);
	packet->write_integer("id", message->unique_identifier, SIZEOF_BITS(word));
	packet->write_integer("timestamp", message->origin_timestamp, SIZEOF_BITS(dword));
	packet->write_bool("request_qos", message->request_qos);
	packet->pop_structure("ping", NONE);
}

bool c_network_message_ping::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_ping *message = (s_network_message_ping *)message_storage;
	bool message_success;

	match_assert(THIS_FILE, 53, message_storage_size==sizeof(struct s_network_message_ping));

	packet->push_structure("ping", NONE, 0);
	message->unique_identifier = (word)packet->read_integer("id", SIZEOF_BITS(word));
	message->origin_timestamp = packet->read_integer("timestamp", SIZEOF_BITS(dword));
	message->request_qos = packet->read_bool("request_qos");
	packet->pop_structure("ping", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_pong::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_pong const *message = (s_network_message_pong const *)message_storage;

	match_assert(THIS_FILE, 74, message_storage_size==sizeof(struct s_network_message_pong));

	packet->push_structure("pong", NONE, 0);
	packet->write_integer("id", message->unique_identifier, SIZEOF_BITS(word));
	packet->write_integer("timestamp", message->origin_timestamp, SIZEOF_BITS(dword));
	packet->write_integer("qos_response", message->qos_response, k_network_qos_response_bits);
	packet->pop_structure("pong", NONE);
}

bool c_network_message_pong::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_pong *message = (s_network_message_pong *)message_storage;
	bool message_success;

	match_assert(THIS_FILE, 93, message_storage_size==sizeof(struct s_network_message_pong));

	packet->push_structure("pong", NONE, 0);
	message->unique_identifier = (word)packet->read_integer("id", SIZEOF_BITS(word));
	message->origin_timestamp = packet->read_integer("timestamp", SIZEOF_BITS(dword));
	message->qos_response = (e_network_qos_response)packet->read_integer("qos_response", k_network_qos_response_bits);
	packet->pop_structure("pong", NONE);
	message_success = !packet->error_occurred();
	message_success = message_success && message->qos_response >= 0 && message->qos_response < k_network_qos_response_count;

	return message_success;
}

void c_network_message_broadcast_search::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_broadcast_search const *message = (s_network_message_broadcast_search const *)message_storage;

	match_assert(THIS_FILE, 115, message_storage_size==sizeof(struct s_network_message_broadcast_search));
	match_assert(THIS_FILE, 116, message->protocol_version==k_network_protocol_version);

	packet->push_structure("broadcast-search", NONE, 0);
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_raw_data("nonce", &message->search_nonce, SIZEOF_BITS(message->search_nonce));
	packet->pop_structure("broadcast-search", NONE);
}

bool c_network_message_broadcast_search::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_broadcast_search *message = (s_network_message_broadcast_search *)message_storage;
	bool message_success;

	match_assert(THIS_FILE, 134, message_storage_size==sizeof(struct s_network_message_broadcast_search));

	packet->push_structure("broadcast-search", NONE, 0);
	message->protocol_version = (word)packet->read_integer("protocol", SIZEOF_BITS(word));
	packet->read_raw_data("nonce", &message->search_nonce, SIZEOF_BITS(message->search_nonce));
	packet->pop_structure("broadcast-search", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_broadcast_reply::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_broadcast_reply const *message = (s_network_message_broadcast_reply const *)message_storage;

	match_assert(THIS_FILE, 154, message_storage_size==sizeof(struct s_network_message_broadcast_reply));
	match_assert(THIS_FILE, 155, message->protocol_version==k_network_protocol_version);

	packet->push_structure("broadcast-reply", NONE, 0);
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_raw_data("search-nonce", &message->search_nonce, SIZEOF_BITS(message->search_nonce));
	squad_status_encode(packet, &message->status_data);
	packet->pop_structure("broadcast-reply", NONE);
}

bool c_network_message_broadcast_reply::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_broadcast_reply *message = (s_network_message_broadcast_reply *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 176, message_storage_size==sizeof(struct s_network_message_broadcast_reply));

	packet->push_structure("broadcast-reply", NONE, 0);
	message->protocol_version = (word)packet->read_integer("protocol", SIZEOF_BITS(word));
	packet->read_raw_data("search-nonce", &message->search_nonce, SIZEOF_BITS(message->search_nonce));
	message_success = message_success && squad_status_decode(packet, &message->status_data);
	packet->pop_structure("broadcast-reply", NONE);
	message_success = message_success && !packet->error_occurred();

	return message_success;
}

void network_message_types_register_out_of_band(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 196, message_collection);

	message_collection->register_message_type(
		_network_message_ping,
		"ping",
		0,
		sizeof(struct s_network_message_ping),
		sizeof(struct s_network_message_ping),
		c_network_message_ping::encode,
		c_network_message_ping::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_pong,
		"pong",
		0,
		sizeof(struct s_network_message_pong),
		sizeof(struct s_network_message_pong),
		c_network_message_pong::encode,
		c_network_message_pong::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_broadcast_search,
		"broadcast-search",
		0,
		sizeof(struct s_network_message_broadcast_search),
		sizeof(struct s_network_message_broadcast_search),
		c_network_message_broadcast_search::encode,
		c_network_message_broadcast_search::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_broadcast_reply,
		"broadcast-reply",
		0,
		sizeof(struct s_network_message_broadcast_reply),
		sizeof(struct s_network_message_broadcast_reply),
		c_network_message_broadcast_reply::encode,
		c_network_message_broadcast_reply::decode,
		NULL);
}
