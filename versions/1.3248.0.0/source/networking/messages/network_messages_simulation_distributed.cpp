#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_simulation_distributed.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_messages_simulation_distributed.cpp"

void game_results_incremental_update_encode(c_bitstream *bitstream, s_game_results_incremental_update const *incremental_update);
bool game_results_incremental_update_decode(c_bitstream *bitstream, s_game_results_incremental_update *incremental_update);

/* ---------- types */

class c_network_message_distributed_game_results
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_distributed_game_results::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_distributed_game_results const *message = static_cast<s_network_message_distributed_game_results const *>(message_storage);

	match_assert(THIS_FILE, 28, message_storage_size==sizeof(struct s_network_message_distributed_game_results));

	packet->write_raw_data("establishment-identifier", &message->establishment_identifier, SIZEOF_BITS(message->establishment_identifier));
	packet->write_raw_data("update-number", &message->update_number, SIZEOF_BITS(message->update_number));
	game_results_incremental_update_encode(packet, &message->incremental_update);
}

bool c_network_message_distributed_game_results::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_distributed_game_results *message = static_cast<s_network_message_distributed_game_results *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 46, message_storage_size==sizeof(s_network_message_distributed_game_results));

	packet->read_raw_data("establishment-identifier", &message->establishment_identifier, SIZEOF_BITS(message->establishment_identifier));
	packet->read_raw_data("update-number", &message->update_number, SIZEOF_BITS(message->update_number));
	message_success = message_success && game_results_incremental_update_decode(packet, &message->incremental_update);

	return message_success;
}

void network_message_types_register_simulation_distributed(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 61, message_collection);

	message_collection->register_message_type(
		_network_message_distributed_game_results,
		"game-results",
		0,
		sizeof(s_network_message_distributed_game_results),
		sizeof(s_network_message_distributed_game_results),
		c_network_message_distributed_game_results::encode,
		c_network_message_distributed_game_results::decode,
		NULL);
}
