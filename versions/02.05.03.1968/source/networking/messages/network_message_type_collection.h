#ifndef __NETWORK_MESSAGE_TYPE_COLLECTION_H__
#define __NETWORK_MESSAGE_TYPE_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/messages/network_messages.h"

/* ---------- constants */

enum
{
	k_network_message_maximum_size = 2048
};

enum e_network_message_type_flags
{
	_network_message_type_variable_length_bit = 0,
	k_number_of_network_message_type_flags
};

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

class c_network_message_type_collection
{
public:
	typedef void (*t_encode_function)(c_bitstream *packet, long message_storage_size, void const *message_storage);
	typedef bool (*t_decode_function)(c_bitstream *packet, long message_storage_size, void *message_storage);

	void clear_message_types();
	void register_message_type(
		long message_type,
		char const *message_type_name,
		long message_type_flags,
		long message_size,
		t_encode_function encode_function,
		t_decode_function decode_function);
	void check_message_types() const;
	char const *get_message_type_name(long message_type) const;
	void encode_message(c_bitstream *packet, long message_type, long message_storage_size, void const *message_storage) const;
	bool decode_message(c_bitstream *packet, long *message_type, long *message_storage_size, void *message_storage) const;

private:
	void encode_message_header(c_bitstream *packet, long message_type, long message_storage_size) const;
	bool decode_message_header(c_bitstream *packet, long *message_type, long *message_storage_size) const;

	struct s_message_type
	{
		bool initialized;
		char const *name;
		long flags;
		long message_size;
		t_encode_function encode_function;
		t_decode_function decode_function;
	};

	s_message_type m_message_types[k_network_message_type_count];
};

#endif // __NETWORK_MESSAGE_TYPE_COLLECTION_H__
