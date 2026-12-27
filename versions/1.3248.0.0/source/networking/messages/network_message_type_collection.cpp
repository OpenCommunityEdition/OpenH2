#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_type_collection.cpp"

#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
extern "C" int memcmp(void const *a, void const *b, size_t size);
void debug_free(void *pointer, char const *source_file, long source_line);

/* ---------- types */

struct s_temporary_message_buffers
{
	static void *operator new(size_t size, char const *file, long line) noexcept
	{
		return debug_malloc(size, 0, file, line, NULL, NULL, NULL);
	}

	byte message_a[k_network_message_maximum_size];
	byte message_b[k_network_message_maximum_size];
};

/* ---------- globals */

s_temporary_message_buffers *c_network_message_type_collection::m_temporary_message_buffer = NULL;

/* ---------- public code */

void c_network_message_type_collection::clear_message_types()
{
	csmemset(m_message_types, 0, sizeof(m_message_types));

	if (m_temporary_message_buffer)
	{
		debug_free(m_temporary_message_buffer, THIS_FILE, 26);
		m_temporary_message_buffer = NULL;
	}
}

void c_network_message_type_collection::register_message_type(
	long message_type,
	char const *message_type_name,
	long message_type_flags,
	long message_size,
	long message_size_maximum,
	t_encode_function encode_function,
	t_decode_function decode_function,
	t_compare_function compare_function,
	t_dispose_function dispose_function)
{
	match_assert(THIS_FILE, 48, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 49, message_type_name);
	match_assert(THIS_FILE, 50, message_size>0 && message_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 51, message_size_maximum>0 && message_size_maximum<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 52, encode_function);
	match_assert(THIS_FILE, 53, decode_function);

	if (TEST_BIT(message_type_flags, _network_message_type_variable_length_bit))
	{
		match_assert(THIS_FILE, 57, message_size_maximum>message_size);
	}
	else
	{
		match_assert(THIS_FILE, 61, message_size_maximum==message_size);
	}

	s_message_type *type = &m_message_types[message_type];
	match_assert(THIS_FILE, 65, !type->initialized);

	type->name = message_type_name;
	type->flags = message_type_flags;
	type->message_size = message_size;
	type->message_size_maximum = message_size_maximum;
	type->encode_function = encode_function;
	type->decode_function = decode_function;
	type->compare_function = compare_function;
	type->dispose_function = dispose_function;
	type->initialized = true;
}

void c_network_message_type_collection::check_message_types() const
{
	for (long message_type_index = 0; message_type_index < k_network_message_type_count; message_type_index++)
	{
		match_assert(THIS_FILE, 89, m_message_types[message_type_index].initialized);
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

	match_assert(THIS_FILE, 121, packet);
	match_assert(THIS_FILE, 122, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 123, type_definition->initialized);
	match_assert(THIS_FILE, 125, message_storage_size>=type_definition->message_size);
	match_assert(THIS_FILE, 126, message_storage_size<=type_definition->message_size_maximum);

	encode_message_header(packet, message_type, message_storage_size);

	t_encode_function encode = type_definition->encode_function;
	if (!encode)
	{
		match_vassert(THIS_FILE, 132, false, "type_definition->encode_function");
		encode = type_definition->encode_function;
	}
	encode(packet, message_storage_size, message_storage);
}

void c_network_message_type_collection::dispose_message(long message_type, long message_storage_size, void *message_storage) const
{
	s_message_type const *type_definition = &m_message_types[message_type];

	match_assert(THIS_FILE, 184, message_type>=0 && message_type<k_network_message_type_count);

	if (type_definition->dispose_function)
	{
		type_definition->dispose_function(message_storage_size, message_storage);
	}
}

bool c_network_message_type_collection::compare_messages(long message_type, long message_storage_size, void const *message1_storage, void const *message2_storage) const
{
	s_message_type const *type_definition = &m_message_types[message_type];
	bool messages_equal = true;

	match_assert(THIS_FILE, 211, message_type>=0 && message_type<k_network_message_type_count);
	match_assert(THIS_FILE, 212, type_definition->initialized);
	match_assert(THIS_FILE, 213, message_storage_size>=0 && message_storage_size<=k_network_message_maximum_size);
	match_assert(THIS_FILE, 214, message_storage_size>=type_definition->message_size);
	match_assert(THIS_FILE, 215, message_storage_size<=type_definition->message_size_maximum);

	if (!m_temporary_message_buffer)
	{
		m_temporary_message_buffer = new (THIS_FILE, 219) s_temporary_message_buffers;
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
		messages_equal = messages_equal && memcmp(temporary_message1, temporary_message2, message_storage_size) == 0;

		if (!messages_equal && is_debugger_present())
		{
			for (long byte_index = 0; byte_index < message_storage_size; byte_index++)
			{
				if (temporary_message1[byte_index] != temporary_message2[byte_index])
				{
					__debugbreak();
				}
			}
		}
	}

	return messages_equal;
}

void c_network_message_type_collection::encode_message_header(c_bitstream *packet, long message_type, long message_storage_size) const
{
	s_message_type const *type_definition = &m_message_types[message_type];

	match_assert(THIS_FILE, 273, packet);
	match_assert(THIS_FILE, 274, message_type>=0 && message_type<k_network_message_type_count);

	packet->write_integer("type", message_type, 8);
	packet->write_integer("size", message_storage_size, 16);
	packet->write_identifier(type_definition->name);
}

bool c_network_message_type_collection::decode_message_header(c_bitstream *packet, long *message_type, long *message_storage_size) const
{
	bool success = false;

	match_assert(THIS_FILE, 293, packet);
	match_assert(THIS_FILE, 294, message_type);
	match_assert(THIS_FILE, 295, message_storage_size);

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
