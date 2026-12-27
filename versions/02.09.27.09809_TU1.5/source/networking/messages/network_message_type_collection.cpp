/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\messages\\network_message_type_collection.cpp"

/* ---------- types */

struct s_temporary_message_buffers
{
	byte message_a[k_network_message_maximum_size];
	byte message_b[k_network_message_maximum_size];
};

/* ---------- globals */

s_temporary_message_buffers *c_network_message_type_collection::m_temporary_message_buffer = NULL;

/* ---------- public code */

void c_network_message_type_collection::clear_message_types()
{
	csmemset(m_message_types, 0, sizeof(m_message_types));
}

void c_network_message_type_collection::register_message_type(
	long message_type,
	char const *message_type_name,
	long message_type_flags,
	long message_size,
	long message_size_maximum,
	t_encode_function encode_function,
	t_decode_function decode_function,
	t_compare_function compare_function)
{
	match_assert(THIS_FILE, 39, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 40, message_type_name);
	match_assert(THIS_FILE, 41, message_size>0 && message_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 42, message_size_maximum>0 && message_size_maximum<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 43, encode_function);
	match_assert(THIS_FILE, 44, decode_function);

	if (TEST_BIT(message_type_flags, _network_message_type_variable_length_bit))
	{
		match_assert(THIS_FILE, 48, message_size_maximum>message_size);
	}
	else
	{
		match_assert(THIS_FILE, 52, message_size_maximum==message_size);
	}

	s_message_type *type = &m_message_types[message_type];
	match_assert(THIS_FILE, 56, !type->initialized);

	type->name = message_type_name;
	type->flags = message_type_flags;
	type->message_size = message_size;
	type->message_size_maximum = message_size_maximum;
	type->encode_function = encode_function;
	type->decode_function = decode_function;
	type->compare_function = compare_function;
	type->initialized = true;
}

void c_network_message_type_collection::check_message_types() const
{
	for (long message_type_index = 0; message_type_index < k_network_message_type_count; message_type_index++)
	{
		match_assert(THIS_FILE, 79, m_message_types[message_type_index].initialized);
	}
}

char const *c_network_message_type_collection::get_message_type_name(long message_type) const
{
	char const *name = "<unknown>";

	if (message_type >= 0 && message_type < k_network_message_type_count && m_message_types[message_type].initialized)
	{
		name = m_message_types[message_type].name;
	}

	return name;
}

void c_network_message_type_collection::encode_message(c_bitstream *packet, long message_type, long message_storage_size, void const *message_storage) const
{
	s_message_type const *type_definition = &m_message_types[message_type];

	match_assert(THIS_FILE, 111, packet);
	match_assert(THIS_FILE, 112, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 113, type_definition->initialized);
	match_assert(THIS_FILE, 115, message_storage_size>=type_definition->message_size);
	match_assert(THIS_FILE, 116, message_storage_size<=type_definition->message_size_maximum);

	encode_message_header(packet, message_type, message_storage_size);

	match_assert(THIS_FILE, 122, type_definition->encode_function);

	type_definition->encode_function(packet, message_storage_size, message_storage);
}

bool c_network_message_type_collection::decode_message(c_bitstream *packet, long *message_type, long *message_storage_size, void *message_storage) const
{
	bool message_success = false;

	match_assert(THIS_FILE, 136, packet);
	match_assert(THIS_FILE, 137, message_type);
	match_assert(THIS_FILE, 138, message_storage_size);
	match_assert(THIS_FILE, 139, message_storage);

	if (decode_message_header(packet, message_type, message_storage_size))
	{
		s_message_type const *type_definition = &m_message_types[*message_type];

		match_assert(THIS_FILE, 147, *message_type>=0 && *message_type<k_network_message_type_count);
		match_assert(THIS_FILE, 148, type_definition->initialized);
		match_assert(THIS_FILE, 149, *message_storage_size>=0 && *message_storage_size<=k_network_message_maximum_size);
		match_assert(THIS_FILE, 150, *message_storage_size>=type_definition->message_size);
		match_assert(THIS_FILE, 151, *message_storage_size<=type_definition->message_size_maximum);

		csmemset(message_storage, 0, *message_storage_size);

		match_assert(THIS_FILE, 159, type_definition->decode_function);

		message_success = type_definition->decode_function(packet, *message_storage_size, message_storage);
	}

	return message_success;
}

bool c_network_message_type_collection::compare_messages(long message_type, long message_storage_size, void const *message1_storage, void const *message2_storage) const
{
	s_message_type const *type_definition = &m_message_types[message_type];
	bool messages_equal = true;

	match_assert(THIS_FILE, 176, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 177, type_definition->initialized);
	match_assert(THIS_FILE, 178, message_storage_size>=0 && message_storage_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 179, message_storage_size>=type_definition->message_size);
	match_assert(THIS_FILE, 180, message_storage_size<=type_definition->message_size_maximum);

	if (!m_temporary_message_buffer)
	{
		m_temporary_message_buffer = (s_temporary_message_buffers *)debug_malloc(
			sizeof(s_temporary_message_buffers),
			0,
			THIS_FILE,
			184,
			NULL,
			NULL,
			NULL);
	}

	if (m_temporary_message_buffer)
	{
		byte *temporary_message1 = m_temporary_message_buffer->message_a;
		byte *temporary_message2 = m_temporary_message_buffer->message_b;

		csmemcpy(m_temporary_message_buffer->message_a, message1_storage, message_storage_size);
		csmemcpy(m_temporary_message_buffer->message_b, message2_storage, message_storage_size);

		if (type_definition->compare_function)
		{
			messages_equal = messages_equal && type_definition->compare_function(message_storage_size, temporary_message1, temporary_message2);
		}
		messages_equal = messages_equal && csmemcmp(temporary_message1, temporary_message2, message_storage_size) == 0;

		if (!messages_equal && is_debugger_present())
		{
			for (long byte_index = 0; byte_index < message_storage_size; byte_index++)
			{
				if (temporary_message1[byte_index] != temporary_message2[byte_index])
				{
					__asm { int 3 }
				}
			}
		}
	}

	return messages_equal;
}

void c_network_message_type_collection::encode_message_header(c_bitstream *packet, long message_type, long message_storage_size) const
{
	s_message_type const *type_definition = &m_message_types[message_type];

	match_assert(THIS_FILE, 238, packet);
	match_assert(THIS_FILE, 239, message_type>=0 && message_type<k_network_message_type_count);

	packet->write_integer("type", message_type, 8);
	packet->write_integer("size", message_storage_size, 16);
	packet->write_identifier(type_definition->name);
}

bool c_network_message_type_collection::decode_message_header(c_bitstream *packet, long *message_type, long *message_storage_size) const
{
	bool success = false;

	match_assert(THIS_FILE, 258, packet);
	match_assert(THIS_FILE, 259, message_type);
	match_assert(THIS_FILE, 260, message_storage_size);

	*message_type = packet->read_integer("type", 8);
	*message_storage_size = packet->read_integer("size", 16);

	if (!packet->error_occurred() && *message_type >= 0 && *message_type < k_network_message_type_count)
	{
		s_message_type const *type_definition = &m_message_types[*message_type];

		if (type_definition->initialized
			&& *message_storage_size >= type_definition->message_size
			&& *message_storage_size <= type_definition->message_size_maximum)
		{
			packet->read_identifier(type_definition->name);
			success = !packet->error_occurred();
		}
	}

	return success;
}
