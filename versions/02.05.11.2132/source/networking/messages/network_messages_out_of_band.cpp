/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_out_of_band.h"
#include "networking/session/network_session.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_messages_out_of_band.cpp"

enum
{
	k_network_qos_response_bits = 2,
	k_network_platform_bits = 2,
	k_network_session_type_bits = 1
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
	s_network_message_ping const *message = static_cast<s_network_message_ping const *>(message_storage);

	match_assert(THIS_FILE, 39, message_storage_size==sizeof(struct s_network_message_ping));

	packet->write_identifier("ping");
	packet->write_integer("id", message->unique_identifier, SIZEOF_BITS(word));
	packet->write_integer("timestamp", message->origin_timestamp, SIZEOF_BITS(dword));
	packet->write_bool("request_qos", message->request_qos);
}

bool c_network_message_ping::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_ping *message = static_cast<s_network_message_ping *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 57, message_storage_size==sizeof(struct s_network_message_ping));

	packet->read_identifier("ping");
	message->unique_identifier = (word)packet->read_integer("id", SIZEOF_BITS(word));
	message->origin_timestamp = packet->read_integer("timestamp", SIZEOF_BITS(dword));
	message->request_qos = packet->read_bool("request_qos");
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_pong::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_pong const *message = static_cast<s_network_message_pong const *>(message_storage);

	match_assert(THIS_FILE, 77, message_storage_size==sizeof(struct s_network_message_pong));

	packet->write_identifier("pong");
	packet->write_integer("id", message->unique_identifier, SIZEOF_BITS(word));
	packet->write_integer("timestamp", message->origin_timestamp, SIZEOF_BITS(dword));
	packet->write_integer("qos_response", message->qos_response, k_network_qos_response_bits);
}

bool c_network_message_pong::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_pong *message = static_cast<s_network_message_pong *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 95, message_storage_size==sizeof(struct s_network_message_pong));

	packet->read_identifier("pong");
	message->unique_identifier = (word)packet->read_integer("id", SIZEOF_BITS(word));
	message->origin_timestamp = packet->read_integer("timestamp", SIZEOF_BITS(dword));
	message->qos_response = (e_network_qos_response)packet->read_integer("qos_response", k_network_qos_response_bits);
	message_success = !packet->error_occurred();
	message_success = message_success && message->qos_response >= 0 && message->qos_response < k_network_qos_response_count;

	return message_success;
}

void c_network_message_broadcast_search::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_broadcast_search const *message = static_cast<s_network_message_broadcast_search const *>(message_storage);

	match_assert(THIS_FILE, 116, message_storage_size==sizeof(struct s_network_message_broadcast_search));
	match_assert(THIS_FILE, 117, message->protocol_version==k_network_protocol_version);

	packet->write_identifier("broadcast-search");
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_raw_data("nonce", message->search_nonce.data, sizeof(message->search_nonce));
}

bool c_network_message_broadcast_search::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_broadcast_search *message = static_cast<s_network_message_broadcast_search *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 134, message_storage_size==sizeof(struct s_network_message_broadcast_search));

	packet->read_identifier("broadcast-search");
	message->protocol_version = (word)packet->read_integer("protocol", SIZEOF_BITS(word));
	packet->read_raw_data("nonce", message->search_nonce.data, sizeof(message->search_nonce));
	message_success = !packet->error_occurred();

	return message_success;
}

void c_network_message_broadcast_reply::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_broadcast_reply const *message = static_cast<s_network_message_broadcast_reply const *>(message_storage);

	match_assert(THIS_FILE, 153, message_storage_size==sizeof(struct s_network_message_broadcast_reply));
	match_assert(THIS_FILE, 154, message->protocol_version==k_network_protocol_version);

	packet->write_identifier("broadcast-reply");
	packet->write_integer("protocol", message->protocol_version, SIZEOF_BITS(word));
	packet->write_integer("platform", message->platform, k_network_platform_bits);
	packet->write_integer("session-type", message->session_type, k_network_session_type_bits);
	packet->write_raw_data("search-nonce", message->search_nonce.data, sizeof(message->search_nonce));
	packet->write_raw_data("session-id", message->session_id.data, sizeof(message->session_id));
	packet->write_raw_data("key", message->session_key.data, sizeof(message->session_key));
	packet->write_raw_data("host-address", message->host_address.data, sizeof(message->host_address));
	packet->write_string_wchar("name", message->session_name, NUMBEROF(message->session_name));
	packet->write_string("map-name", message->map_name, sizeof(message->map_name));
	packet->write_integer("game-engine", message->game_engine, SIZEOF_BITS(short));
	packet->write_integer("num-machines", message->machine_count, SIZEOF_BITS(word));
	packet->write_integer("num-players", message->player_count, SIZEOF_BITS(word));
	packet->write_integer("max-players", message->maximum_player_count, SIZEOF_BITS(word));
	packet->write_integer("score-to-win", message->score_to_win, SIZEOF_BITS(short));
	packet->write_bool("open", message->open);
	packet->write_bool("teams", message->teams);
	packet->write_bool("terminator", message->terminator);
}

bool c_network_message_broadcast_reply::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_broadcast_reply *message = static_cast<s_network_message_broadcast_reply *>(message_storage);
	bool message_success;

	match_assert(THIS_FILE, 191, message_storage_size==sizeof(struct s_network_message_broadcast_reply));

	packet->read_identifier("broadcast-reply");
	message->protocol_version = (word)packet->read_integer("protocol", SIZEOF_BITS(word));
	message->platform = (word)packet->read_integer("platform", k_network_platform_bits);
	message->session_type = (word)packet->read_integer("session-type", k_network_session_type_bits);
	packet->read_raw_data("search-nonce", message->search_nonce.data, sizeof(message->search_nonce));
	packet->read_raw_data("session-id", message->session_id.data, sizeof(message->session_id));
	packet->read_raw_data("key", message->session_key.data, sizeof(message->session_key));
	packet->read_raw_data("host-address", message->host_address.data, sizeof(message->host_address));
	packet->read_string_wchar("name", message->session_name, NUMBEROF(message->session_name));
	packet->read_string("map-name", message->map_name, sizeof(message->map_name));
	message->game_engine = (short)packet->read_integer("game-engine", SIZEOF_BITS(short));
	message->machine_count = (word)packet->read_integer("num-machines", SIZEOF_BITS(word));
	message->player_count = (word)packet->read_integer("num-players", SIZEOF_BITS(word));
	message->maximum_player_count = (word)packet->read_integer("max-players", SIZEOF_BITS(word));
	message->score_to_win = (short)packet->read_integer("score-to-win", SIZEOF_BITS(short));
	message->open = packet->read_bool("open");
	message->teams = packet->read_bool("teams");
	message->terminator = packet->read_bool("terminator");
	message_success = !packet->error_occurred();
	message_success = message_success && message->platform >= 0 && message->platform < k_transport_platform_count;
	message_success = message_success && message->session_type >= 0 && message->session_type < k_network_session_type_count;
	message_success = message_success && message->game_engine >= 0 && message->game_engine < NUMBER_OF_GAME_ENGINES;
	message_success = message_success && message->machine_count > 0 && message->machine_count <= k_network_maximum_machines_per_session;
	message_success = message_success && message->player_count >= 0 && message->player_count <= k_network_maximum_players_per_session;
	message_success = message_success && message->maximum_player_count > 0 && message->maximum_player_count <= k_network_maximum_players_per_session;
	message_success = message_success && message->score_to_win > 0;

	return message_success;
}

void network_message_types_register_out_of_band(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 233, message_collection);

	message_collection->register_message_type(
		_network_message_ping,
		"ping",
		0,
		sizeof(s_network_message_ping),
		c_network_message_ping::encode,
		c_network_message_ping::decode);
	message_collection->register_message_type(
		_network_message_pong,
		"pong",
		0,
		sizeof(s_network_message_pong),
		c_network_message_pong::encode,
		c_network_message_pong::decode);
	message_collection->register_message_type(
		_network_message_broadcast_search,
		"broadcast-search",
		0,
		sizeof(s_network_message_broadcast_search),
		c_network_message_broadcast_search::encode,
		c_network_message_broadcast_search::decode);
	message_collection->register_message_type(
		_network_message_broadcast_reply,
		"broadcast-reply",
		0,
		sizeof(s_network_message_broadcast_reply),
		c_network_message_broadcast_reply::encode,
		c_network_message_broadcast_reply::decode);
}
