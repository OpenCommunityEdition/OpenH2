/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_simulation.h"
#include "simulation/simulation_view.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_messages_simulation.cpp"

/* ---------- types */

class c_network_message_view_establishment
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_player_acknowledge
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_view_establishment::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_view_establishment const *message = static_cast<s_network_message_view_establishment const *>(message_storage);

	match_assert(THIS_FILE, 30, message_storage_size==sizeof(struct s_network_message_view_establishment));
	match_assert(THIS_FILE, 31, message->establishment_mode>=0 && message->establishment_mode<k_simulation_view_establishment_mode_count);
	match_assert(THIS_FILE, 32, message->establishment_identifier==NONE || message->establishment_identifier>=0);

	packet->push_structure("view-establishment", NONE, 0);
	packet->write_integer("establishment-mode", message->establishment_mode, k_simulation_view_establishment_mode_bits);
	packet->write_bool("establishment-identifier-exists", message->establishment_identifier != NONE);
	if (message->establishment_identifier != NONE)
	{
		packet->write_integer("establishment-identifier", message->establishment_identifier, SIZEOF_BITS(message->establishment_identifier));
	}
	packet->pop_structure("view-establishment", NONE);
}

bool c_network_message_view_establishment::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_view_establishment *message = static_cast<s_network_message_view_establishment *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 55, message_storage_size==sizeof(struct s_network_message_view_establishment));

	packet->push_structure("view-establishment", NONE, 0);
	message->establishment_mode = static_cast<e_simulation_view_establishment_mode>(packet->read_integer("establishment-mode", k_simulation_view_establishment_mode_bits));
	if (packet->read_bool("establishment-identifier-exists"))
	{
		message->establishment_identifier = packet->read_integer("establishment-identifier", SIZEOF_BITS(message->establishment_identifier));
	}
	else
	{
		message->establishment_identifier = NONE;
	}
	packet->pop_structure("view-establishment", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->establishment_mode >= 0 && message->establishment_mode < k_simulation_view_establishment_mode_count;
	message_success = message_success && (message->establishment_identifier == NONE || message->establishment_identifier >= 0);

	return message_success;
}

void c_network_message_player_acknowledge::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_player_acknowledge const *message = static_cast<s_network_message_player_acknowledge const *>(message_storage);
	long player_index;

	match_assert(THIS_FILE, 86, message_storage_size==sizeof(struct s_network_message_player_acknowledge));
	match_assert(THIS_FILE, 87, (message->player_in_game_mask & ~message->player_valid_mask)==0);

	packet->push_structure("player-acknowledge", NONE, 0);
	packet->write_integer("player-valid-mask", message->player_valid_mask, k_maximum_players);
	packet->write_integer("player-in-game-mask", message->player_in_game_mask, k_maximum_players);

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(message->player_valid_mask, player_index))
		{
			packet->write_raw_data("player-identifier", &message->player_identifiers[player_index], SIZEOF_BITS(message->player_identifiers[player_index]));
		}
	}

	packet->pop_structure("player-acknowledge", NONE);
}

bool c_network_message_player_acknowledge::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_player_acknowledge *message = static_cast<s_network_message_player_acknowledge *>(message_storage);
	bool message_success = true;
	long player_index;

	match_assert(THIS_FILE, 117, message_storage_size==sizeof(struct s_network_message_player_acknowledge));

	packet->push_structure("player-acknowledge", NONE, 0);
	message->player_valid_mask = packet->read_integer("player-valid-mask", k_maximum_players);
	message->player_in_game_mask = packet->read_integer("player-in-game-mask", k_maximum_players);

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(message->player_valid_mask, player_index))
		{
			packet->read_raw_data("player-identifier", &message->player_identifiers[player_index], SIZEOF_BITS(message->player_identifiers[player_index]));
		}
	}

	packet->pop_structure("player-acknowledge", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->player_in_game_mask & ~message->player_valid_mask) == 0;

	return message_success;
}

void network_message_types_register_simulation(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 145, message_collection);

	message_collection->register_message_type(
		_network_message_view_establishment,
		"view-establishment",
		0,
		sizeof(struct s_network_message_view_establishment),
		sizeof(struct s_network_message_view_establishment),
		c_network_message_view_establishment::encode,
		c_network_message_view_establishment::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_player_acknowledge,
		"player-acknowledge",
		0,
		sizeof(struct s_network_message_player_acknowledge),
		sizeof(struct s_network_message_player_acknowledge),
		c_network_message_player_acknowledge::encode,
		c_network_message_player_acknowledge::decode,
		NULL);
}
