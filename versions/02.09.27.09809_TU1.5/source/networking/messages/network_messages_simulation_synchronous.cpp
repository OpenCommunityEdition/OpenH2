/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_update.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_messages_simulation_synchronous.cpp"

/* ---------- types */

class c_network_message_synchronous_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
	static bool compare(long message_storage_size, void const *message1_storage, void *message2_storage);
};

class c_network_message_synchronous_actions
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
	static bool compare(long message_storage_size, void const *message1_storage, void *message2_storage);
};

class c_network_message_synchronous_join
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_synchronous_gamestate
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_synchronous_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_update const *message = static_cast<s_network_message_synchronous_update const *>(message_storage);

	match_assert(THIS_FILE, 37, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	packet->push_structure("synchronous-update", NONE, 0);
	simulation_update_encode(packet, &message->update);
	packet->pop_structure("synchronous-update", NONE);
}

bool c_network_message_synchronous_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_update *message = static_cast<s_network_message_synchronous_update *>(message_storage);
	bool message_success = true;
	bool update_decoded;

	match_assert(THIS_FILE, 56, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	packet->push_structure("synchronous-update", NONE, 0);
	update_decoded = simulation_update_decode(packet, &message->update);
	packet->pop_structure("synchronous-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && update_decoded;

	return message_success;
}

bool c_network_message_synchronous_update::compare(long message_storage_size, void const *message1_storage, void *message2_storage)
{
	s_network_message_synchronous_update const *message1 = static_cast<s_network_message_synchronous_update const *>(message1_storage);
	s_network_message_synchronous_update *message2 = static_cast<s_network_message_synchronous_update *>(message2_storage);

	match_assert(THIS_FILE, 78, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	return simulation_update_compare(&message1->update, &message2->update);
}

void c_network_message_synchronous_actions::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_actions const *message = static_cast<s_network_message_synchronous_actions const *>(message_storage);
	long user_index;

	match_assert(THIS_FILE, 92, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

	packet->push_structure("synchronous-actions", NONE, 0);
	packet->write_integer("action-number", message->action_number, SIZEOF_BITS(message->action_number));
	packet->write_integer("current-update-number", message->current_update_number + 1, SIZEOF_BITS(message->current_update_number));
	packet->write_bool("out-of-sync", message->out_of_sync);
	packet->write_integer("user-flags", message->valid_user_mask, k_number_of_users);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (TEST_BIT(message->valid_user_mask, user_index))
		{
			player_action_encode(packet, &message->user_actions[user_index]);
		}
	}

	packet->pop_structure("synchronous-actions", NONE);
}

bool c_network_message_synchronous_actions::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_actions *message = static_cast<s_network_message_synchronous_actions *>(message_storage);
	bool message_success = true;
	long user_index;

	match_assert(THIS_FILE, 122, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

	packet->push_structure("synchronous-actions", NONE, 0);
	message->action_number = packet->read_integer("action-number", SIZEOF_BITS(message->action_number));
	message->current_update_number = packet->read_integer("current-update-number", SIZEOF_BITS(message->current_update_number)) - 1;
	message->out_of_sync = packet->read_bool("out-of-sync");
	message->valid_user_mask = packet->read_integer("user-flags", k_number_of_users);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (TEST_BIT(message->valid_user_mask, user_index))
		{
			message_success = message_success && player_action_decode(packet, &message->user_actions[user_index]);
		}
	}

	packet->pop_structure("synchronous-actions", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->action_number >= 0;
	message_success = message_success && message->current_update_number >= NONE;

	return message_success;
}

bool c_network_message_synchronous_actions::compare(long message_storage_size, void const *message1_storage, void *message2_storage)
{
	s_network_message_synchronous_actions const *message1 = static_cast<s_network_message_synchronous_actions const *>(message1_storage);
	s_network_message_synchronous_actions *message2 = static_cast<s_network_message_synchronous_actions *>(message2_storage);
	bool messages_equal = true;

	match_assert(THIS_FILE, 157, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

	if (message1->valid_user_mask == message2->valid_user_mask)
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (TEST_BIT(message1->valid_user_mask, user_index))
			{
				messages_equal = messages_equal && player_action_compare(&message1->user_actions[user_index], &message2->user_actions[user_index]);
			}
		}
	}
	else
	{
		messages_equal = false;
	}

	return messages_equal;
}

void c_network_message_synchronous_join::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_join const *message = static_cast<s_network_message_synchronous_join const *>(message_storage);

	match_assert(THIS_FILE, 188, message_storage_size==sizeof(struct s_network_message_synchronous_join));
	match_assert(THIS_FILE, 189, message->next_update_number>=0);

	packet->push_structure("synchronous-join", NONE, 0);
	packet->write_integer("next-update-number", message->next_update_number, SIZEOF_BITS(message->next_update_number));
	packet->pop_structure("synchronous-join", NONE);
}

bool c_network_message_synchronous_join::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_join *message = static_cast<s_network_message_synchronous_join *>(message_storage);
	bool message_success = true;

	match_assert(THIS_FILE, 207, message_storage_size==sizeof(struct s_network_message_synchronous_join));

	packet->push_structure("synchronous-join", NONE, 0);
	message->next_update_number = packet->read_integer("next-update-number", SIZEOF_BITS(message->next_update_number));
	packet->pop_structure("synchronous-join", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->next_update_number >= 0;

	return message_success;
}

void c_network_message_synchronous_gamestate::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_gamestate const *message = static_cast<s_network_message_synchronous_gamestate const *>(message_storage);
	void const *gamestate_data = offset_pointer(message_storage, sizeof(struct s_network_message_synchronous_gamestate));

	match_assert(THIS_FILE, 228, message->gamestate_offset>=0);
	match_assert(THIS_FILE, 229, message->gamestate_size>=0 && message->gamestate_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 230, message_storage_size==(long)sizeof(struct s_network_message_synchronous_gamestate)+message->gamestate_size);

	packet->push_structure("synchronous-gamestate", NONE, 0);
	packet->write_integer("gamestate-offset", message->gamestate_offset, 23);
	packet->write_integer("gamestate-size", message->gamestate_size, 13);
	if (message->gamestate_size > 0)
	{
		packet->write_raw_data("gamestate-data", gamestate_data, message->gamestate_size * CHAR_BITS);
	}
	packet->pop_structure("synchronous-gamestate", NONE);
}

bool c_network_message_synchronous_gamestate::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_gamestate *message = static_cast<s_network_message_synchronous_gamestate *>(message_storage);
	void *gamestate_data = offset_pointer(message_storage, sizeof(struct s_network_message_synchronous_gamestate));
	bool message_success = true;

	match_assert(THIS_FILE, 256, message_storage_size>=sizeof(struct s_network_message_synchronous_gamestate));

	packet->push_structure("synchronous-gamestate", NONE, 0);
	message->gamestate_offset = packet->read_integer("gamestate-offset", 23);
	message->gamestate_size = packet->read_integer("gamestate-size", 13);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->gamestate_offset >= 0;
	message_success = message_success && message->gamestate_size >= 0 && message->gamestate_size <= k_network_message_maximum_size;
	message_success = message_success && message_storage_size == (long)sizeof(struct s_network_message_synchronous_gamestate) + message->gamestate_size;

	if (message_success && message->gamestate_size > 0)
	{
		packet->read_raw_data("gamestate-data", gamestate_data, message->gamestate_size * CHAR_BITS);
		message_success = message_success && !packet->error_occurred();
	}

	packet->pop_structure("synchronous-gamestate", NONE);

	return message_success;
}

void network_message_types_register_simulation_synchronous(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 285, message_collection);

	message_collection->register_message_type(
		_network_message_synchronous_update,
		"synchronous-update",
		0,
		sizeof(struct s_network_message_synchronous_update),
		sizeof(struct s_network_message_synchronous_update),
		c_network_message_synchronous_update::encode,
		c_network_message_synchronous_update::decode,
		c_network_message_synchronous_update::compare);
	message_collection->register_message_type(
		_network_message_synchronous_actions,
		"synchronous-actions",
		0,
		sizeof(struct s_network_message_synchronous_actions),
		sizeof(struct s_network_message_synchronous_actions),
		c_network_message_synchronous_actions::encode,
		c_network_message_synchronous_actions::decode,
		c_network_message_synchronous_actions::compare);
	message_collection->register_message_type(
		_network_message_synchronous_join,
		"synchronous-join",
		0,
		sizeof(struct s_network_message_synchronous_join),
		sizeof(struct s_network_message_synchronous_join),
		c_network_message_synchronous_join::encode,
		c_network_message_synchronous_join::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_synchronous_gamestate,
		"synchronous-gamestate",
		FLAG(_network_message_type_variable_length_bit),
		sizeof(struct s_network_message_synchronous_gamestate),
		k_network_message_maximum_size,
		c_network_message_synchronous_gamestate::encode,
		c_network_message_synchronous_gamestate::decode,
		NULL);
}
