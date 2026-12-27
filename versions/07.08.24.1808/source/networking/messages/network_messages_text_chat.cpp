/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_text_chat.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\messages\\network_messages_text_chat.cpp"

/* ---------- types */

class c_network_message_text_chat
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_text_chat::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_text_chat const *message = (s_network_message_text_chat const *)message_storage;

	match_assert(THIS_FILE, 26, message_storage_size==sizeof(struct s_network_message_text_chat));

	packet->push_structure("text-chat", NONE, 0);
	packet->write_raw_data("session-id", &message->header.session_id, SIZEOF_BITS(message->header.session_id));
	packet->write_integer("routed-players", message->header.routed_players, LONG_BITS);
	packet->write_integer("metadata", message->payload.metadata, 8);
	packet->write_bool("source-is-server", message->payload.source_is_server);
	if (!message->payload.source_is_server)
	{
		packet->write_raw_data("source-player", &message->payload.source_player, SIZEOF_BITS(message->payload.source_player));
	}
	packet->write_integer("destination-player-count", message->payload.destination_player_count, 8);
	for (unsigned long player_index = 0; player_index < message->payload.destination_player_count; player_index++)
	{
		packet->write_raw_data("destination-player", &message->payload.destination_players[player_index], SIZEOF_BITS(message->payload.destination_players[player_index]));
	}
	packet->write_string_wchar("text", message->payload.text, k_network_text_chat_maximum_length);
	packet->pop_structure("text-chat", NONE);
}

bool c_network_message_text_chat::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_text_chat *message = (s_network_message_text_chat *)message_storage;

	match_assert(THIS_FILE, 61, message_storage_size==sizeof(struct s_network_message_text_chat));

	packet->push_structure("text-chat", NONE, 0);
	packet->read_raw_data("session-id", &message->header.session_id, SIZEOF_BITS(message->header.session_id));
	message->header.routed_players = packet->read_integer("routed-players", LONG_BITS);
	message->payload.metadata = packet->read_integer("metadata", 8);
	message->payload.source_is_server = packet->read_bool("source-is-server");
	if (!message->payload.source_is_server)
	{
		packet->read_raw_data("source-player", &message->payload.source_player, SIZEOF_BITS(message->payload.source_player));
	}
	message->payload.destination_player_count = packet->read_integer("destination-player-count", 8);
	if (message->payload.destination_player_count <= k_network_maximum_players_per_session)
	{
		for (unsigned long player_index = 0; player_index < message->payload.destination_player_count; player_index++)
		{
			packet->read_raw_data("destination-player", &message->payload.destination_players[player_index], SIZEOF_BITS(message->payload.destination_players[player_index]));
		}
		packet->read_string_wchar("text", message->payload.text, k_network_text_chat_maximum_length);
		packet->pop_structure("text-chat", NONE);

		bool message_success = !packet->error_occurred();

		return message_success;
	}

	return false;
}

void network_message_types_register_text_chat(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 102, message_collection);

	message_collection->register_message_type(
		_network_message_text_chat,
		"text chat",
		0,
		sizeof(struct s_network_message_text_chat),
		sizeof(struct s_network_message_text_chat),
		c_network_message_text_chat::encode,
		c_network_message_text_chat::decode,
		NULL);
}
