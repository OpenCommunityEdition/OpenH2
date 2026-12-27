/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_test.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_messages_test.cpp"

/* ---------- types */

class c_network_message_test
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_test::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_test const *message = (s_network_message_test const *)message_storage;

	match_assert(THIS_FILE, 32, message_storage_size==sizeof(struct s_network_message_test));

	packet->push_structure("test", NONE, 0);
	packet->write_bool("in-sequence", message->in_sequence);
	packet->write_integer("id", message->identifier, 16);
	packet->pop_structure("test", NONE);
}

bool c_network_message_test::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_test *message = (s_network_message_test *)message_storage;
	bool message_success;

	match_assert(THIS_FILE, 50, message_storage_size==sizeof(struct s_network_message_test));

	packet->push_structure("test", NONE, 0);
	message->in_sequence = packet->read_bool("in-sequence");
	message->identifier = packet->read_integer("id", 16);
	packet->pop_structure("test", NONE);
	message_success = !packet->error_occurred();

	return message_success;
}

void network_message_types_register_test(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 68, message_collection);

	message_collection->register_message_type(
		_network_message_test,
		"test",
		0,
		sizeof(struct s_network_message_test),
		sizeof(struct s_network_message_test),
		c_network_message_test::encode,
		c_network_message_test::decode,
		NULL);
}
