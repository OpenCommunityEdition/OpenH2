#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_simulation_synchronous.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_messages_simulation_synchronous.cpp"

#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)

/* ---------- types */

struct player_action
{
	unsigned __int64 data[12];
};

struct simulation_update
{
	struct s_queue
	{
		unsigned __int64 data[5];
	};

	byte data[0x140];
	mutable s_queue first_queue;
	byte remaining_data[0x1488 - 0x168];
	mutable s_queue second_queue;
};

struct s_network_message_synchronous_update
{
	long my_number;
	struct simulation_update update;
};

struct s_network_message_synchronous_actions
{
	long action_number;
	long current_update_number;
	unsigned long valid_user_mask;
	player_action user_actions[k_number_of_users];
	unsigned long global_flags;
	long ack_start;
	unsigned long ack_mask[8];
};

static_assert(sizeof(s_network_message_synchronous_update) == 0x14B8);
static_assert(sizeof(s_network_message_synchronous_actions) == 0x1B8);

void simulation_update_encode(c_bitstream *packet, struct simulation_update const *update);
bool simulation_update_decode(c_bitstream *packet, struct simulation_update *update);
bool simulation_update_compare(struct simulation_update const *update1, struct simulation_update *update2);
void simulation_update_dispose(struct simulation_update *update);
void player_action_encode(c_bitstream *packet, player_action const *action);
bool player_action_decode(c_bitstream *packet, player_action *action);
bool player_action_compare(player_action const *action1, player_action *action2);

class c_network_message_synchronous_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
	static bool compare(long message_storage_size, void const *message1_storage, void *message2_storage);
	static void dispose(long message_storage_size, void *message_storage);
};

class c_network_message_synchronous_actions
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
	static bool compare(long message_storage_size, void const *message1_storage, void *message2_storage);
	static void dispose(long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_synchronous_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_update const *message = static_cast<s_network_message_synchronous_update const *>(message_storage);

	match_assert(THIS_FILE, 37, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	packet->push_structure("synchronous-update", NONE, 0);
	packet->write_integer("myNumber", message->my_number, LONG_BITS);
	simulation_update_encode(packet, &message->update);
	packet->pop_structure("synchronous-update", NONE);
}

bool c_network_message_synchronous_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_update *message = static_cast<s_network_message_synchronous_update *>(message_storage);
	bool message_success = true;
	bool update_decoded;

	match_assert(THIS_FILE, 57, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	packet->push_structure("synchronous-update", NONE, 0);
	message->my_number = packet->read_integer("myNumber", LONG_BITS);
	update_decoded = simulation_update_decode(packet, &message->update);
	packet->pop_structure("synchronous-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && update_decoded;

	if (update_decoded && !message_success)
	{
		simulation_update_dispose(&message->update);
	}

	return message_success;
}

bool c_network_message_synchronous_update::compare(long message_storage_size, void const *message1_storage, void *message2_storage)
{
	s_network_message_synchronous_update const *message1 = static_cast<s_network_message_synchronous_update const *>(message1_storage);
	s_network_message_synchronous_update *message2 = static_cast<s_network_message_synchronous_update *>(message2_storage);

	match_assert(THIS_FILE, 87, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	csmemset(&message1->update.second_queue, 0, sizeof(message1->update.second_queue));
	csmemset(&message2->update.second_queue, 0, sizeof(message2->update.second_queue));
	csmemset(&message1->update.first_queue, 0, sizeof(message1->update.first_queue));
	csmemset(&message2->update.first_queue, 0, sizeof(message2->update.first_queue));

	return simulation_update_compare(&message1->update, &message2->update);
}

void c_network_message_synchronous_update::dispose(long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_update *message = static_cast<s_network_message_synchronous_update *>(message_storage);

	match_assert(THIS_FILE, 105, message_storage_size==sizeof(struct s_network_message_synchronous_update));

	simulation_update_dispose(&message->update);
}

void c_network_message_synchronous_actions::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_synchronous_actions const *message = static_cast<s_network_message_synchronous_actions const *>(message_storage);
	long user_index;

	match_assert(THIS_FILE, 121, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

	packet->push_structure("synchronous-actions", NONE, 0);
	packet->write_integer("action-number", message->action_number, SIZEOF_BITS(message->action_number));
	packet->write_integer("current-update-number", message->current_update_number + 1, SIZEOF_BITS(message->current_update_number));
	packet->write_integer("user-flags", message->valid_user_mask, k_number_of_users);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (TEST_BIT(message->valid_user_mask, user_index))
		{
			player_action_encode(packet, &message->user_actions[user_index]);
		}
	}

	packet->write_integer("global-flags", message->global_flags, 3);
	packet->write_integer("ackStart", message->ack_start, LONG_BITS);
	packet->write_integer_array("ackMask", message->ack_mask);
	packet->pop_structure("synchronous-actions", NONE);
}

bool c_network_message_synchronous_actions::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_synchronous_actions *message = static_cast<s_network_message_synchronous_actions *>(message_storage);
	bool message_success = true;
	long user_index;

	match_assert(THIS_FILE, 155, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

	packet->push_structure("synchronous-actions", NONE, 0);
	message->action_number = packet->read_integer("action-number", SIZEOF_BITS(message->action_number));
	message->current_update_number = packet->read_integer("current-update-number", SIZEOF_BITS(message->current_update_number)) - 1;
	message->valid_user_mask = packet->read_integer("user-flags", k_number_of_users);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (TEST_BIT(message->valid_user_mask, user_index))
		{
			message_success = message_success && player_action_decode(packet, &message->user_actions[user_index]);
		}
	}

	message->global_flags = packet->read_integer("global-flags", 3);
	message->ack_start = packet->read_integer("ackStart", LONG_BITS);
	packet->read_integer_array("ackMask", message->ack_mask);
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

	match_assert(THIS_FILE, 193, message_storage_size==sizeof(struct s_network_message_synchronous_actions));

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

void c_network_message_synchronous_actions::dispose(long message_storage_size, void *message_storage)
{
}

void network_message_types_register_simulation_synchronous(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 329, message_collection);

	message_collection->register_message_type(
		_network_message_synchronous_update,
		"synchronous-update",
		0,
		sizeof(struct s_network_message_synchronous_update),
		sizeof(struct s_network_message_synchronous_update),
		c_network_message_synchronous_update::encode,
		c_network_message_synchronous_update::decode,
		c_network_message_synchronous_update::compare,
		c_network_message_synchronous_update::dispose);
	message_collection->register_message_type(
		_network_message_synchronous_actions,
		"synchronous-actions",
		0,
		sizeof(struct s_network_message_synchronous_actions),
		sizeof(struct s_network_message_synchronous_actions),
		c_network_message_synchronous_actions::encode,
		c_network_message_synchronous_actions::decode,
		c_network_message_synchronous_actions::compare,
		c_network_message_synchronous_actions::dispose);
}
