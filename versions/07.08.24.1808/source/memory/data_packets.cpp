/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_encoding.h"
#include "memory/data_packets.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\data_packets.cpp"

/* ---------- prototypes */

static void _data_packet_verify(data_packet_definition *packet_definition, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference);
static void _data_packet_encode(data_packet_definition *packet_definition, data_encoding_state *encode_state, short version, void *original_buffer, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference);
static void _data_packet_decode(data_packet_definition *packet_definition, data_encoding_state *decode_state, short version, void *original_buffer, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference);

/* ---------- public code */

void data_packet_verify(data_packet_definition *packet_definition)
{
	match_assert(THIS_FILE, 29, packet_definition);
	match_assert(THIS_FILE, 30, packet_definition->size>=0);
	match_assert(THIS_FILE, 31, packet_definition->version>=0);
	match_assert(THIS_FILE, 32, packet_definition->name && packet_definition->fields);

	if (!packet_definition->initialized_flag)
	{
		short byte_count;
		short field_count;

		_data_packet_verify(packet_definition, &byte_count, packet_definition->fields, &field_count);
		match_vassert(THIS_FILE, 40, byte_count==packet_definition->size, csnzprintf(temporary, sizeof(temporary), "packet '%s' fields added up to #%d bytes but should have been #%d bytes.", packet_definition->name, byte_count, packet_definition->size));
		packet_definition->initialized_flag = true;
	}
}

byte data_packet_encode(data_packet_definition *packet_definition, short version, void *packet, void *buffer, short *buffer_size, short maximum_buffer_size)
{
	data_encoding_state encode_state;

	match_assert(THIS_FILE, 58, packet_definition);
	match_assert(THIS_FILE, 59, buffer && buffer_size);
	match_assert(THIS_FILE, 60, maximum_buffer_size>=0);

	data_packet_verify(packet_definition);
	data_encode_new(&encode_state, buffer, maximum_buffer_size);

	if (version == NONE)
	{
		version = packet_definition->version;
	}

	if (packet_definition->version > 0)
	{
		byte temp = (byte)version;

		data_encode_memory(&encode_state, &temp, 1, _1byte);
	}

	_data_packet_encode(packet_definition, &encode_state, version, packet, NULL, packet_definition->fields, NULL);
	*buffer_size = (short)encode_state.offset;

	return !encode_state.overflow_flag;
}

byte data_packet_decode(data_packet_definition *packet_definition, void *encoded_packet, short encoded_packet_size, void *decoded_packet, short *version_reference, short *actual_encoded_packet_size_reference)
{
	data_encoding_state decode_state;
	byte success = false;
	short version;

	match_assert(THIS_FILE, 92, encoded_packet);
	match_assert(THIS_FILE, 93, decoded_packet);
	match_assert(THIS_FILE, 94, encoded_packet_size>=0);

	data_packet_verify(packet_definition);
	data_decode_new(&decode_state, encoded_packet, encoded_packet_size);

	version = !packet_definition->version ? 0 : data_decode_byte(&decode_state);

	if (version <= packet_definition->version)
	{
		_data_packet_decode(packet_definition, &decode_state, version, decoded_packet, NULL, packet_definition->fields, NULL);

		if (!decode_state.overflow_flag)
		{
			success = true;
		}
	}

	if (version_reference)
	{
		*version_reference = version;
	}

	if (actual_encoded_packet_size_reference)
	{
		*actual_encoded_packet_size_reference = (short)decode_state.offset;
	}

	return success;
}

/* ---------- private code */

static void _data_packet_verify(data_packet_definition *packet_definition, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference)
{
	data_packet_field *field = first_field;
	short byte_count = 0;

	while (field->type != __pack_end)
	{
		short size = 0;

		match_vassert(THIS_FILE, 139, field->type>=0 && field->type<NUMBER_OF_PACKET_FIELD_TYPES, csnzprintf(temporary, sizeof(temporary), "unknown field type in packet '%s' (probably missing '__pack_pack_end')", packet_definition->name));
		match_vassert(THIS_FILE, 141, field->count>0, csnzprintf(temporary, sizeof(temporary), "field has negative or zero count in packet '%s'", packet_definition->name));

		if (packet_definition->version >= field->first_version && (packet_definition->version <= field->last_version || field->last_version == 0))
		{
			switch (field->type)
			{
			case __pack_pad:
			case __pack_char:
				size = field->count;
				break;
			case __pack_short:
				size = field->count * sizeof(short);
				break;
			case __pack_long:
				size = field->count * sizeof(long);
				break;
			case __pack_int64:
				size = field->count * sizeof(unsigned __int64);
				break;
			case __pack_string:
				size = field->count + 1;
				break;
			case __pack_data:
				size = field->count + sizeof(short);
				break;
			case __pack_fixed_data:
				size = field->count;
				break;
			case __pack_array:
				{
					short local_byte_count;
					short field_count;

					_data_packet_verify(packet_definition, &local_byte_count, field + 1, &field_count);
					size = local_byte_count * field->count + sizeof(short);
					field += field_count;
				}
				break;
			case __pack_end:
				size = 0;
				break;
			default:
				match_vassert(THIS_FILE, 190, false, "halt()");
			}
		}

		field->size = size;
		byte_count += size;
		field++;
	}

	if (field_count_reference)
	{
		*field_count_reference = field - first_field + 1;
	}

	if (byte_count_reference)
	{
		*byte_count_reference = byte_count;
	}
}

static void _data_packet_encode(data_packet_definition *packet_definition, data_encoding_state *encode_state, short version, void *original_buffer, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference)
{
	data_packet_field *field = first_field;
	byte *buffer = (byte *)original_buffer;

	while (field->type != __pack_end)
	{
		if (version >= field->first_version && (version <= field->last_version || field->last_version == 0))
		{
			switch (field->type)
			{
			case __pack_pad:
				break;
			case __pack_char:
				data_encode_memory(encode_state, buffer, field->count, _1byte);
				break;
			case __pack_short:
				data_encode_memory(encode_state, buffer, field->count, _2byte);
				break;
			case __pack_long:
				data_encode_memory(encode_state, buffer, field->count, _4byte);
				break;
			case __pack_int64:
				data_encode_memory(encode_state, buffer, field->count, _8byte);
				break;
			case __pack_string:
				data_encode_string(encode_state, (char *)buffer, field->count);
				break;
			case __pack_data:
				{
					byte *data_buffer = buffer;
					short data_size = *(short *)data_buffer;

					data_buffer += sizeof(short);
					match_assert(THIS_FILE, 252, data_size>=0 && data_size<=field->count);

					if (data_size < 0 || data_size > field->count)
					{
						data_size = 0;
					}

					data_encode_integer(encode_state, data_size, field->count);
					data_encode_memory(encode_state, data_buffer, data_size, _1byte);
				}
				break;
			case __pack_fixed_data:
				data_encode_memory(encode_state, buffer, field->count, _1byte);
				break;
			case __pack_array:
				{
					short element_count = *(short *)buffer;
					short element_index;
					byte *array_buffer = buffer + sizeof(short);
					short byte_count;
					short field_count;

					_data_packet_verify(packet_definition, NULL, field + 1, &field_count);
					match_assert(THIS_FILE, 280, element_count>=0 && element_count<=field->count);

					if (element_count < 0 || element_count > field->count)
					{
						element_count = 0;
					}

					data_encode_integer(encode_state, element_count, field->count);

					for (element_index = 0; element_index < element_count; element_index++)
					{
						_data_packet_encode(packet_definition, encode_state, version, array_buffer, &byte_count, field + 1, NULL);
						array_buffer += byte_count;
					}

					field += field_count;
				}
				break;
			default:
				match_vassert(THIS_FILE, 296, false, "halt()");
			}
		}
		else
		{
			switch (field->type)
			{
			case __pack_pad:
				break;
			case __pack_char:
			case __pack_short:
			case __pack_long:
			case __pack_int64:
			case __pack_fixed_data:
				data_encode_memory(encode_state, NULL, field->count, _1byte);
				break;
			case __pack_string:
				{
					byte temp = 0;

					data_encode_memory(encode_state, &temp, 1, _1byte);
				}
				break;
			case __pack_data:
			case __pack_array:
				data_encode_integer(encode_state, 0, field->count);
				break;
			default:
				match_vassert(THIS_FILE, 323, false, "halt()");
			}
		}

		buffer = (byte *)offset_pointer(buffer, field->size);
		field++;
	}

	if (field_count_reference)
	{
		*field_count_reference = field - first_field + 1;
	}

	if (byte_count_reference)
	{
		*byte_count_reference = buffer - (byte *)original_buffer;
	}
}

static void _data_packet_decode(data_packet_definition *packet_definition, data_encoding_state *decode_state, short version, void *original_buffer, short *byte_count_reference, data_packet_field *first_field, short *field_count_reference)
{
	data_packet_field *field = first_field;
	byte *buffer = (byte *)original_buffer;

	while (field->type != __pack_end)
	{
		if (version >= field->first_version && (version <= field->last_version || field->last_version == 0))
		{
			switch (field->type)
			{
				break; // the original has a jump here that nothing reaches
			case __pack_char:
				{
					void *result = data_decode_memory(decode_state, field->count, _1byte);

					if (result)
					{
						csmemcpy(buffer, result, field->count);
					}
				}
				break;
			case __pack_short:
				{
					void *result = data_decode_memory(decode_state, field->count, _2byte);

					if (result)
					{
						csmemcpy(buffer, result, field->count * sizeof(short));
					}
				}
				break;
			case __pack_long:
				{
					void *result = data_decode_memory(decode_state, field->count, _4byte);

					if (result)
					{
						csmemcpy(buffer, result, field->count * sizeof(long));
					}
				}
				break;
			case __pack_int64:
				{
					void *result = data_decode_memory(decode_state, field->count, _8byte);

					if (result)
					{
						csmemcpy(buffer, result, field->count * sizeof(unsigned __int64));
					}
				}
				break;
			case __pack_string:
				{
					char *result = data_decode_string(decode_state, field->count);

					if (result)
					{
						csstrnzcpy((char *)buffer, result, field->count);
					}
				}
				break;
			case __pack_data:
				{
					byte *data_buffer = buffer;
					short data_size = (short)data_decode_integer(decode_state, field->count);
					void *result;

					*(short *)data_buffer = data_size;
					data_buffer += sizeof(short);
					result = data_decode_memory(decode_state, data_size, _1byte);

					if (result)
					{
						csmemcpy(data_buffer, result, data_size);
					}
				}
				break;
			case __pack_fixed_data:
				{
					void *result = data_decode_memory(decode_state, field->count, _1byte);

					if (result)
					{
						csmemcpy(buffer, result, field->count);
					}
				}
				break;
			case __pack_array:
				{
					short element_count = (short)data_decode_integer(decode_state, field->count);
					short byte_count;
					short field_count;

					_data_packet_verify(packet_definition, NULL, field + 1, &field_count);

					if (element_count < 0 || element_count > field->count)
					{
						element_count = 0;
					}

					*(short *)buffer = element_count;

					{
						void *array_buffer = buffer + sizeof(short);
						short element_index;

						for (element_index = 0; element_index < element_count; element_index++)
						{
							_data_packet_decode(packet_definition, decode_state, version, array_buffer, &byte_count, field + 1, NULL);
							array_buffer = offset_pointer(array_buffer, byte_count);
						}
					}

					field += field_count;
				}
				break;
			}
		}
		else
		{
			csmemset(buffer, 0, field->size);
		}

		buffer = (byte *)offset_pointer(buffer, field->size);
		field++;
	}

	if (field_count_reference)
	{
		*field_count_reference = field - first_field + 1;
	}

	if (byte_count_reference)
	{
		*byte_count_reference = buffer - (byte *)original_buffer;
	}
}
