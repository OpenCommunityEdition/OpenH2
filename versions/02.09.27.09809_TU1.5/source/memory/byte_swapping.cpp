/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\byte_swapping.cpp"

/* ---------- prototypes */

static void _byte_swap_data(byte_swap_definition *definition, void *data, byte_swap_code const *codes, long *total_size_in_bytes, long *total_size_in_codes);

/* ---------- globals */

static byte_swap_code byte_bs_codes[] = { _begin_bs_array, 1, sizeof(byte), _end_bs_array };
byte_swap_definition byte_bs_definition = { "byte", sizeof(byte), byte_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code word_bs_codes[] = { _begin_bs_array, 1, sizeof(word), _end_bs_array };
byte_swap_definition word_bs_definition = { "word", sizeof(word), word_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code long_bs_codes[] = { _begin_bs_array, 1, sizeof(long), _end_bs_array };
byte_swap_definition long_bs_definition = { "long", sizeof(long), long_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code int64_bs_codes[] = { _begin_bs_array, 1, sizeof(__int64), _end_bs_array };
byte_swap_definition int64_bs_definition = { "int64", sizeof(__int64), int64_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

/* ---------- private code */

static __forceinline unsigned short byte_swap_value(unsigned short const &value)
{
	return SWAP2(value);
}

static __forceinline unsigned long byte_swap_value(unsigned long const &value)
{
	return SWAP4(value);
}

static __forceinline unsigned __int64 byte_swap_value(unsigned __int64 const &value)
{
	return SWAP8(value);
}

/* ---------- public code */

void byte_swap_data_explicit(char const *name, long size, byte_swap_code const *codes, long data_count, void *data)
{
	byte_swap_definition byte_swap_definition;

	match_assert(THIS_FILE, 35, codes);
	match_assert(THIS_FILE, 36, data_count>=0);
	match_assert(THIS_FILE, 37, size>=0);

	byte_swap_definition.name = name;
	byte_swap_definition.size = size;
	byte_swap_definition.codes = codes;
	byte_swap_definition.signature = BYTE_SWAP_DEFINITION_SIGNATURE;
	byte_swap_definition.verified = data ? true : false;

	byte_swap_data(&byte_swap_definition, data, data_count);
}

long byte_swap_codes_size(char const *name, byte_swap_code const *codes)
{
	byte_swap_definition definition;
	long size_in_bytes;
	long size_in_codes;

	definition.name = name;
	definition.size = 0;
	definition.codes = codes;
	definition.signature = BYTE_SWAP_DEFINITION_SIGNATURE;

	_byte_swap_data(&definition, NULL, codes, &size_in_bytes, &size_in_codes);

	return size_in_bytes;
}

void byte_swap_data(byte_swap_definition *definition, void *data, long data_count)
{
	match_assert(THIS_FILE, 72, definition);

#ifdef DEBUG
	if (!definition->verified && definition->size >= 0)
	{
		long size_in_bytes;
		long size_in_codes;

		_byte_swap_data(definition, NULL, definition->codes, &size_in_bytes, &size_in_codes);
		match_vassert(THIS_FILE, 83, size_in_bytes==definition->size,
			csnzprintf(temporary, sizeof(temporary), "%s bs data @%p is #%d but should be #%d bytes", definition->name, definition, size_in_bytes, definition->size));

		definition->verified = true;
	}
#endif

	if (data)
	{
		for (long data_index = 0; data_index < data_count; data_index++)
		{
			_byte_swap_data(definition, (byte *)data + data_index * definition->size, definition->codes, NULL, NULL);
		}
	}
}

void byte_swap_memory(void *memory, long count, byte_swap_code code)
{
	match_assert(THIS_FILE, 108, memory);
	match_assert(THIS_FILE, 109, count>=0);
	match_assert(THIS_FILE, 110, code==_2byte || code==_4byte || code==_8byte);

	switch (code)
	{
	case _2byte:
		{
			unsigned short *data = (unsigned short *)memory;

			while (count-- > 0)
			{
				*data = byte_swap_value(*data);
				data++;
			}
		}
		break;
	case _4byte:
		{
			unsigned long *data = (unsigned long *)memory;

			while (count-- > 0)
			{
				*data = byte_swap_value(*data);
				data++;
			}
		}
		break;
	case _8byte:
		{
			unsigned __int64 *data = (unsigned __int64 *)memory;

			while (count-- > 0)
			{
				*data = byte_swap_value(*data);
				data++;
			}
		}
		break;
	}
}

/* ---------- private code */

static void _byte_swap_data(byte_swap_definition *definition, void *data, byte_swap_code const *codes, long *total_size_in_bytes, long *total_size_in_codes)
{
	long size_in_bytes;
	long codes_index;
	long array_size;
	long array_index;

	match_vassert(THIS_FILE, 171, definition->signature==BYTE_SWAP_DEFINITION_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "%s bs data has bad signature", definition->name));
	match_vassert(THIS_FILE, 176, codes[0]==_begin_bs_array,
		csnzprintf(temporary, sizeof(temporary), "%s bs data @%p.#0 has bad start #%d", definition->name, codes, definition->codes[0]));

	array_size = codes[1];
	match_vassert(THIS_FILE, 182, array_size>=0,
		csnzprintf(temporary, sizeof(temporary), "%s bs data @%p.#1 has invalid array size #%d", definition->name, codes, array_size));

	size_in_bytes = 0;

	for (array_index = 0; array_index < array_size; array_index++)
	{
		bool done;

		codes_index = 2;
		done = false;

		while (!done)
		{
			byte_swap_code code = codes[codes_index];

			switch (code)
			{
			case _2byte:
				{
					if (data)
					{
						unsigned short *p = (unsigned short *)((byte *)data + size_in_bytes);

						*p = byte_swap_value(*p);
					}

					codes_index++;
					size_in_bytes += sizeof(unsigned short);
				}
				break;
			case _4byte:
				{
					if (data)
					{
						unsigned long *p = (unsigned long *)((byte *)data + size_in_bytes);

						*p = byte_swap_value(*p);
					}

					codes_index++;
					size_in_bytes += sizeof(unsigned long);
				}
				break;
			case _8byte:
				{
					if (data)
					{
						unsigned __int64 *p = (unsigned __int64 *)((byte *)data + size_in_bytes);

						*p = byte_swap_value(*p);
					}

					codes_index++;
					size_in_bytes += sizeof(unsigned __int64);
				}
				break;
			case _begin_bs_array:
				{
					long recursive_size_in_bytes;
					long recursive_size_in_codes;

					_byte_swap_data(definition, data ? (byte *)data + size_in_bytes : NULL, &codes[codes_index], &recursive_size_in_bytes, &recursive_size_in_codes);
					codes_index += recursive_size_in_codes;
					size_in_bytes += recursive_size_in_bytes;
				}
				break;
			case _end_bs_array:
				{
					codes_index++;
					done = true;
				}
				break;
			case _extern_bs_definition:
				{
					byte_swap_definition *recursive_definition = (byte_swap_definition *)codes[codes_index + 1];
					long recursive_size_in_bytes;

					_byte_swap_data(recursive_definition, data ? (byte *)data + size_in_bytes : NULL, recursive_definition->codes, &recursive_size_in_bytes, NULL);
					codes_index += 2;
					size_in_bytes += recursive_size_in_bytes;
				}
				break;
			default:
				{
					if (code > 0)
					{
						codes_index++;
						size_in_bytes += code;
					}
					else
					{
						match_vassert(THIS_FILE, 290, false,
							csnzprintf(temporary, sizeof(temporary), "%s bs @%p.#%d has invalid code #%d", definition->name, codes, codes_index, code));
					}
				}
				break;
			}
		}
	}

	if (total_size_in_bytes)
	{
		*total_size_in_bytes = size_in_bytes;
	}

	if (total_size_in_codes)
	{
		*total_size_in_codes = codes_index;
	}
}
