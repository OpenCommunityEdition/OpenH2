#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/messages/network_messages.h"

/* ---------- constants */

enum
{
	k_network_message_maximum_size = 0xFFFF
};

enum e_network_message_type_flags
{
	_network_message_type_variable_length_bit = 0,
	k_number_of_network_message_type_flags
};

/* ---------- forward declarations */

class c_bitstream;
struct s_temporary_message_buffers;

/* ---------- types */

class c_network_message_type_collection
{
public:
	typedef void (*t_encode_function)(c_bitstream *packet, long message_storage_size, void const *message_storage);
	typedef bool (*t_decode_function)(c_bitstream *packet, long message_storage_size, void *message_storage);
	typedef bool (*t_compare_function)(long message_storage_size, void const *message1_storage, void *message2_storage);

	typedef void (*t_dispose_function)(long message_storage_size, void *message_storage);

	void clear_message_types();
	void register_message_type(
		long message_type,
		char const *message_type_name,
		long message_type_flags,
		long message_size,
		long message_size_maximum,
		t_encode_function encode_function,
		t_decode_function decode_function,
		t_compare_function compare_function,
		t_dispose_function dispose_function = NULL);
	void check_message_types() const;
	char const *get_message_type_name(long message_type) const;
	void encode_message(c_bitstream *packet, long message_type, long message_storage_size, void const *message_storage) const;
	bool decode_message(c_bitstream *packet, long *message_type, long *message_storage_size, void *message_storage) const;
	void dispose_message(long message_type, long message_storage_size, void *message_storage) const;
	bool compare_messages(long message_type, long message_storage_size, void const *message1_storage, void const *message2_storage) const;

private:
	friend class c_network_message_queue;
	void encode_message_header(c_bitstream *packet, long message_type, long message_storage_size) const;
	bool decode_message_header(c_bitstream *packet, long *message_type, long *message_storage_size) const;

	struct s_message_type
	{
		bool initialized;
		char const *name;
		long flags;
		long message_size;
		long message_size_maximum;
		t_encode_function encode_function;
		t_decode_function decode_function;
		t_compare_function compare_function;
		t_dispose_function dispose_function;
	};

	s_message_type m_message_types[k_network_message_type_count];

	static s_temporary_message_buffers *m_temporary_message_buffer;
};
