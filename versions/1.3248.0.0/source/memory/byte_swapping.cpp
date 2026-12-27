#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\byte_swapping.cpp"

/* ---------- prototypes */

static void _byte_swap_data(byte_swap_definition *definition, void *data, byte_swap_code const *codes, __int64 *total_size_in_bytes, __int64 *total_size_in_codes);

/* ---------- globals */

static byte_swap_code byte_bs_codes[] = { _begin_bs_array, 1, sizeof(byte), _end_bs_array };
byte_swap_definition byte_bs_definition = { "byte", sizeof(byte), byte_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code word_bs_codes[] = { _begin_bs_array, 1, sizeof(word), _end_bs_array };
byte_swap_definition word_bs_definition = { "word", sizeof(word), word_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code long_bs_codes[] = { _begin_bs_array, 1, sizeof(long), _end_bs_array };
byte_swap_definition long_bs_definition = { "long", sizeof(long), long_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code int64_bs_codes[] = { _begin_bs_array, 1, sizeof(__int64), _end_bs_array };
byte_swap_definition int64_bs_definition = { "int64", sizeof(__int64), int64_bs_codes, BYTE_SWAP_DEFINITION_SIGNATURE };

/* ---------- public code */

void byte_swap_data_explicit(char const *name, long size, byte_swap_code const *codes, long data_count, void *data)
{
	byte_swap_definition byte_swap_definition;

	match_assert(THIS_FILE, 69, codes);
	match_assert(THIS_FILE, 70, data_count>=0);
	match_assert(THIS_FILE, 71, size>=0);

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
	__int64 size_in_bytes;
	__int64 size_in_codes;

	definition.name = name;
	definition.size = 0;
	definition.codes = codes;
	definition.signature = BYTE_SWAP_DEFINITION_SIGNATURE;

	_byte_swap_data(&definition, NULL, codes, &size_in_bytes, &size_in_codes);

	return size_in_bytes;
}

void byte_swap_data(byte_swap_definition *definition, void *data, long data_count)
{
	match_assert(THIS_FILE, 106, definition);

	if (!definition->verified && definition->size >= 0)
	{
		__int64 size_in_bytes;
		__int64 size_in_codes;

		_byte_swap_data(definition, NULL, definition->codes, &size_in_bytes, &size_in_codes);
		match_vassert(THIS_FILE, 117, size_in_bytes==definition->size,
			csnzprintf(temporary, sizeof(temporary), "%s bs data @%p is #%d but should be #%d bytes", definition->name, definition, size_in_bytes, definition->size));

		definition->verified = true;
	}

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
	match_assert(THIS_FILE, 142, memory);
	match_assert(THIS_FILE, 143, count>=0);
	match_assert(THIS_FILE, 144, code==_2byte || code==_4byte || code==_8byte);

	switch (code)
	{
	case _2byte:
		{
			unsigned short *data = (unsigned short *)memory;

			while (count-- > 0)
			{
				unsigned short value = *data;
				*data = (value << 8) | (value >> 8);
				data++;
			}
		}
		break;
	case _4byte:
		{
			unsigned long *data = (unsigned long *)memory;

			while (count-- > 0)
			{
				*data = SWAP4(*data);
				data++;
			}
		}
		break;
	case _8byte:
		{
			unsigned __int64 *data = (unsigned __int64 *)memory;

			while (count-- > 0)
			{
				*data = SWAP8(*data);
				data++;
			}
		}
		break;
	}
}

/* ---------- private code */

static void _byte_swap_data(byte_swap_definition *definition, void *data, byte_swap_code const *codes, __int64 *total_size_in_bytes, __int64 *total_size_in_codes)
{
	__int64 size_in_bytes;
	__int64 codes_index = -1;
	__int64 array_size;
	__int64 array_index;

	match_vassert(THIS_FILE, 205, definition->signature==BYTE_SWAP_DEFINITION_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "%s bs data has bad signature", definition->name));
	match_vassert(THIS_FILE, 210, codes[0]==_begin_bs_array,
		csnzprintf(temporary, sizeof(temporary), "%s bs data @%p.#0 has bad start #%d", definition->name, codes, definition->codes[0]));

	array_size = codes[1];
	match_vassert(THIS_FILE, 216, array_size>=0,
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
						unsigned short q = *p;

						q = SWAP2(q);
						*p = q;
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
						unsigned long q = *p;

						q = SWAP4(q);
						*p = q;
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
						unsigned __int64 q = *p;

						q = SWAP8(q);
						*p = q;
					}

					codes_index++;
					size_in_bytes += sizeof(unsigned __int64);
				}
				break;
			case _begin_bs_array:
				{
					__int64 recursive_size_in_bytes;
					__int64 recursive_size_in_codes;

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
					__int64 recursive_size_in_bytes;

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
						match_vassert(THIS_FILE, 325, false,
							csnzprintf(temporary, sizeof(temporary), "%s bs @%p.#%d has invalid code #%d", definition->name, codes, codes_index, code));
					}
				}
				break;
			}
		}
	}

	if (total_size_in_bytes)
	{
		match_assert(THIS_FILE, 333, size_in_bytes != -1);
		*total_size_in_bytes = size_in_bytes;
	}

	if (total_size_in_codes)
	{
		__int64 size_in_codes = codes_index;
		match_assert(THIS_FILE, 338, size_in_codes != -1);
		*total_size_in_codes = size_in_codes;
	}
}
