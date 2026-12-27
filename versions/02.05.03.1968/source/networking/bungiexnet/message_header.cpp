/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "networking/bungiexnet/message_header.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\bungiexnet\\message_header.cpp"

/* ---------- public code */

message_header *create_message(byte type, void const *data, word data_size, void *buffer, word buffer_size)
{
	message_header *msg = NULL;
	short message_size = data_size + sizeof(message_header);

	match_assert(THIS_FILE, 28, data_size >= 0);
	match_assert(THIS_FILE, 29, buffer != NULL);

	if (buffer_size >= message_size && type > 0 && type < NUMBER_OF_MESSAGE_TYPES && message_size >= 0 && message_size <= MAXIMUM_MESSAGE_SIZE)
	{
		msg = (message_header *)buffer;
		build_message_header(msg, message_size, type, 0);

		if (data)
		{
			csmemcpy(msg + 1, data, data_size);
		}
	}

	return msg;
}

void build_message_header(message_header *msg, word length, byte type, byte flags)
{
	match_assert(THIS_FILE, 54, msg);

	match_assert(THIS_FILE, 56, (0<=(length)) && ((length)<=MAXIMUM_MESSAGE_SIZE));
	SET_MESSAGE_SIZE(*msg, length);

	match_assert(THIS_FILE, 57, (0<(type)) && ((type)<NUMBER_OF_MESSAGE_TYPES));
	SET_MESSAGE_TYPE(*msg, type);

	match_assert(THIS_FILE, 58, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
	SET_MESSAGE_FLAGS(*msg, flags);
}

void byte_swap_message_header(message_header *header, int desired_order)
{
	match_assert(THIS_FILE, 67, header);

	if (desired_order == _byte_order_network)
	{
		*header = SWAP2(*header);
	}
	else if (desired_order == _byte_order_host)
	{
		*header = SWAP2(*header);
	}
	else
	{
		match_assert(THIS_FILE, 81, !"bad value for byte order");
	}
}
