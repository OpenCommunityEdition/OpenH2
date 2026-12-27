/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_message_type_collection.cpp"

/* ---------- public code */

void c_network_message_type_collection::clear_message_types()
{
	csmemset(m_message_types, 0, sizeof(m_message_types));
}

void c_network_message_type_collection::register_message_type(long message_type, char const *message_type_name, long message_type_flags, long message_size, t_encode_function encode_function, t_decode_function decode_function)
{
	match_assert(THIS_FILE, 33, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 34, message_type_name);
	match_assert(THIS_FILE, 35, message_size>0 && message_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 36, encode_function);
	match_assert(THIS_FILE, 37, decode_function);

	s_message_type *type = &m_message_types[message_type];
	match_assert(THIS_FILE, 40, !type->initialized);

	type->name = message_type_name;
	type->flags = message_type_flags;
	type->message_size = message_size;
	type->encode_function = encode_function;
	type->decode_function = decode_function;
	type->initialized = true;
}

void c_network_message_type_collection::check_message_types() const
{
	for (long message_type_index = 0; message_type_index < k_network_message_type_count; message_type_index++)
	{
		match_assert(THIS_FILE, 61, m_message_types[message_type_index].initialized);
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

	match_assert(THIS_FILE, 93, packet);
	match_assert(THIS_FILE, 94, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 95, type_definition->initialized);

	if (TEST_BIT(type_definition->flags, _network_message_type_variable_length_bit))
	{
		match_assert(THIS_FILE, 99, message_storage_size<=type_definition->message_size);
	}
	else
	{
		match_assert(THIS_FILE, 103, message_storage_size==type_definition->message_size);
	}

	encode_message_header(packet, message_type, message_storage_size);

	match_assert(THIS_FILE, 110, type_definition->encode_function);

	type_definition->encode_function(packet, message_storage_size, message_storage);
}

bool c_network_message_type_collection::decode_message(c_bitstream *packet, long *message_type, long *message_storage_size, void *message_storage) const
{
	bool message_success = false;

	match_assert(THIS_FILE, 124, packet);
	match_assert(THIS_FILE, 125, message_type);
	match_assert(THIS_FILE, 126, message_storage_size);
	match_assert(THIS_FILE, 127, message_storage);

	if (decode_message_header(packet, message_type, message_storage_size))
	{
		s_message_type const *type_definition = &m_message_types[*message_type];

		match_assert(THIS_FILE, 135, *message_type>=0 && *message_type<k_network_message_type_count);
		match_assert(THIS_FILE, 136, type_definition->initialized);
		match_assert(THIS_FILE, 139, type_definition->decode_function);

		message_success = type_definition->decode_function(packet, *message_storage_size, message_storage);
	}

	return message_success;
}

void c_network_message_type_collection::encode_message_header(c_bitstream *packet, long message_type, long message_storage_size) const
{
	s_message_type const *type_definition = &m_message_types[message_type];

	match_assert(THIS_FILE, 154, packet);
	match_assert(THIS_FILE, 155, message_type>=0 && message_type<k_network_message_type_count);

	packet->write_integer("type", message_type, 8);
	packet->write_integer("size", message_storage_size, 20);
	packet->write_identifier(type_definition->name);
}

bool c_network_message_type_collection::decode_message_header(c_bitstream *packet, long *message_type, long *message_storage_size) const
{
	bool success = false;

	match_assert(THIS_FILE, 174, packet);
	match_assert(THIS_FILE, 175, message_type);
	match_assert(THIS_FILE, 176, message_storage_size);

	*message_type = packet->read_integer("type", 8);
	*message_storage_size = packet->read_integer("size", 20);

	if (!packet->error_occurred() && *message_type >= 0 && *message_type < k_network_message_type_count)
	{
		s_message_type const *type_definition = &m_message_types[*message_type];

		if (type_definition->initialized)
		{
			bool message_size_valid;

			if (TEST_BIT(type_definition->flags, _network_message_type_variable_length_bit))
			{
				message_size_valid = *message_storage_size <= type_definition->message_size;
			}
			else
			{
				message_size_valid = *message_storage_size == type_definition->message_size;
			}

			if (message_size_valid)
			{
				packet->read_identifier(type_definition->name);
				success = !packet->error_occurred();
			}
		}
	}

	return success;
}
