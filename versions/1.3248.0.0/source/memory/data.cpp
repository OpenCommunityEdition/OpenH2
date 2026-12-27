#define CSERIES_ASSERT_ACTION_LOOP
#include "memory/data.h"
#include "memory/persist.h"
#include "saved_games/game_state_allocation.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\data.cpp"

#define LONG_MAX 0x7fffffffL
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_BIT(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void*)((byte*)(data) + (data)->data_ofs) : 0)
#define DATA_ARRAY_GET_BIT_VECTOR(data) ((data)->in_use_bit_vector_ofs ? (void*)((byte*)data + (data)->in_use_bit_vector_ofs) : 0)
#define match_data_get_header(line, array, index) ((s_datum_header *)((byte *)DATA_ARRAY_GET_DATA(match_assert_return(THIS_FILE, line, array)) + index*match_assert_return(THIS_FILE, line, array)->size))
#define match_datum_set_free(line, header) (match_assert_return(THIS_FILE, line, header)->identifier = 0)

long const k_unsigned_short_max = 0xFFFF;

extern "C" __declspec(dllimport) int __stdcall IsBadReadPtr(void const *pointer, size_t size);

inline size_t align_address(size_t address, long alignment_bits)
{
	size_t mask = (long)((1ULL << alignment_bits) - 1);

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return (void *)align_address((size_t)pointer, alignment_bits);
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

template<typename t_type>
__forceinline t_type *_assert_return(t_type *pointer, char const *string, char const *file, long line)
{
	match_vassert(file, line, pointer, string);
	return pointer;
}

#define match_assert_return(file, line, pointer) match_assert_return_expanded(file, line, pointer)
#define match_assert_return_expanded(file, line, pointer) _assert_return( pointer, #pointer, file, line )

enum
{
	DATA_ARRAY_SIGNATURE = 'd@t@',
	DATA_ITERATOR_SIGNATURE = 'iter',
	DATA_PERSIST_DATUM_SIGNATURE = '!@#$',
	DATA_PERSIST_FOOTER_SIGNATURE = 'd@ft',

	UNUSED_DATUM_PATTERN = 0xBA,
	FIRST_DATUM_IDENTIFIER = 0x8000
};

struct s_data_array_persist_header
{
	char name[32];
	long size;
	long count;
	long actual_count;
	long next_identifier;
	unsigned long signature;
};

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation, unsigned long *in_use_bit_vector);
static long data_next_absolute_index(s_data_array const *data, long absolute_index);
void data_set_protection(s_data_array const *data, long unproteced_element_count);

static void data_unprotect_all(s_data_array const *data)
{
	data_set_protection(data, data->maximum_count);
}

static void data_update_protection(s_data_array const *data)
{
	data_set_protection(data, data->count);
}

static bool data_should_verify_data_pattern(s_data_array const *data)
{
	bool result = TEST_BIT(data->flags, _data_array_verify_data_pattern_bit);

	return result;
}

static void data_seed_next_identifier(short *next_identifier, char const *name)
{
	byte *bytes = (byte *)next_identifier;

	for (long index = 0; index < sizeof(*next_identifier); index++)
	{
		bytes[index] = name[index];
	}
}

s_data_array *data_new(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	long allocation_size = data_allocation_size(maximum_count, size, alignment_bits);
	s_data_array *data = (s_data_array *)allocation->allocate(allocation_size, source_file, source_line, "data", NULL, name);

	if (data)
	{
		data_initialize(data, name, maximum_count, size, alignment_bits, allocation);
		SET_BIT(data->flags, _data_array_protection_bit, true);
	}

	return data;
}

s_data_array *data_new_disconnected(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 126, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) <= (LONG_MAX/(sizeof(long))-sizeof(s_data_array)));

	long allocation_size = sizeof(s_data_array) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long);
	s_data_array *data = (s_data_array *)allocation->allocate(allocation_size, source_file, source_line, "data", NULL, name);

	if (data)
	{
		unsigned long *in_use_bit_vector = (unsigned long *)offset_pointer(data, sizeof(s_data_array));

		data_initialize_disconnected(data, name, maximum_count, size, alignment_bits, allocation, in_use_bit_vector);
	}

	return data;
}

void data_dispose(s_data_array *data, char const *source_file, long source_line)
{
	c_allocation_base *allocation = data->allocation;

	data_verify(data);
	data_unprotect_all(data);
	csmemset(data, 0, sizeof(*data));

	if (allocation)
	{
		allocation->deallocate(data, source_file, source_line);
	}
}

long data_allocation_size(long maximum_count, long size, long alignment_bits)
{
	match_assert(THIS_FILE, 179, maximum_count>0 && maximum_count<=k_unsigned_short_max);
	match_assert(THIS_FILE, 180, size>0);
	match_assert(THIS_FILE, 181, alignment_bits>=0);
	match_assert(THIS_FILE, 182, (size_t)size==align_address(size, alignment_bits));

	return sizeof(s_data_array) + maximum_count * size + (1ULL << alignment_bits) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long) - 1;
}

void data_initialize(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation)
{
	void *datums = align_pointer(data + 1, alignment_bits);
	unsigned long *in_use_bit_vector = (unsigned long *)offset_pointer(datums, maximum_count * size);

	data_initialize_disconnected(data, name, maximum_count, size, alignment_bits, allocation, in_use_bit_vector);

	data->data_ofs = (byte *)datums - (byte *)data;
	SET_BIT(data->flags, _data_array_disconnected_bit, false);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, false);
	csmemset(DATA_ARRAY_GET_BIT_VECTOR(data), 0, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long));

	data_update_protection(data);
}

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation, unsigned long *in_use_bit_vector)
{
	match_assert(THIS_FILE, 219, data);
	match_assert(THIS_FILE, 220, name);
	match_assert(THIS_FILE, 221, maximum_count>0 && maximum_count<=k_unsigned_short_max);
	match_assert(THIS_FILE, 222, size>0);
	match_assert(THIS_FILE, 223, alignment_bits>=0);
	match_assert(THIS_FILE, 224, (size_t)size==align_address(size, alignment_bits));
	match_assert(THIS_FILE, 225, allocation);
	match_assert(THIS_FILE, 226, in_use_bit_vector);

	csmemset(data, 0, sizeof(*data));
	csstrnzcpy(data->name, name, sizeof(data->name));
	data->maximum_count = maximum_count;
	data->size = size;
	data->alignment_bits = (byte)alignment_bits;
	data->signature = DATA_ARRAY_SIGNATURE;
	data->data_ofs = 0;
	data->valid = false;
	data->in_use_bit_vector_ofs = (byte *)in_use_bit_vector - (byte *)data;
	if (allocation != g_gamestate_allocation)
	{
		data->allocation = allocation;
	}
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, true);
	SET_BIT(data->flags, _data_array_verify_data_pattern_bit, true);
}

void data_connect(s_data_array *data, long maximum_count, void *datums)
{
	match_assert(THIS_FILE, 256, TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 257, datums==align_pointer(datums, data->alignment_bits));
	match_assert(THIS_FILE, 258, DATA_ARRAY_GET_BIT_VECTOR(data));

	SET_BIT(data->flags, _data_array_disconnected_bit, false);
	match_assert(THIS_FILE, 263, datums);
	data->maximum_count = maximum_count;
	data->data_ofs = (byte *)datums - (byte *)data;
	data->valid = true;
	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = data->maximum_count;

	/* seed the identifiers with the first two characters of the array's name */
	data_seed_next_identifier(&data->next_identifier, data->name);
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;
	data->isolated_next_identifier = ~data->next_identifier | FIRST_DATUM_IDENTIFIER;

	data_unprotect_all(data);

	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = match_data_get_header(286, data, index);
		bool in_use = header->identifier ? true : false;

		if (data_should_verify_data_pattern(data) && !in_use)
		{
			csmemset(header, UNUSED_DATUM_PATTERN, data->size);
			match_datum_set_free(294, header);
		}

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 298, DATA_ARRAY_GET_BIT_VECTOR(data)), index, in_use);

		if (in_use)
		{
			data->count = index + 1;
			data->actual_count++;
		}
		else if (index < data->first_possibly_free_absolute_index)
		{
			data->first_possibly_free_absolute_index = index;
		}
	}

	data_update_protection(data);
}

void data_disconnect(s_data_array *data)
{
	match_assert(THIS_FILE, 322, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 323, SET_BIT(data->flags, _data_array_can_disconnect_bit, true));

	data_unprotect_all(data);
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	data->data_ofs = 0;
	data->valid = false;
}

void data_make_valid(s_data_array *data)
{
	match_assert(THIS_FILE, 337, data);

	data->valid = true;
	data_delete_all(data);
	data_verify(data);
}

void data_make_invalid(s_data_array *data)
{
	data_verify(data);
	data->valid = false;
}

void data_copy(s_data_array const *src, s_data_array *dst)
{
	long size = src->size;
	long index;

	match_assert(THIS_FILE, 365, src->size == dst->size);
	match_assert(THIS_FILE, 366, src->maximum_count == dst->maximum_count);

	/* The initial NONE argument fails the range check, so the loop never copies any datums. */
	for (index = data_next_absolute_index(src, NONE);
		index != NONE;
		index = data_next_absolute_index(src, index))
	{
		s_datum_header *src_datum = match_data_get_header(370, src, index);
		s_datum_header *dst_datum = match_data_get_header(371, dst, index);

		if (!DATUM_IS_FREE(dst_datum))
		{
			datum_delete(dst, BUILD_DATUM_INDEX(dst_datum->identifier, index));
		}

		if (!DATUM_IS_FREE(src_datum))
		{
			datum_new_at_index(dst, BUILD_DATUM_INDEX(src_datum->identifier, index));
			match_assert(THIS_FILE, 383, dst_datum->identifier == src_datum->identifier);
			csmemcpy(dst_datum, src_datum, size);
		}
	}
}

long data_persist_compact_size(s_data_array const *data)
{
	return sizeof(s_data_array_persist_header) + data->actual_count * (sizeof(long) + data->size + sizeof(unsigned long)) + sizeof(unsigned long);
}

bool data_persist(s_data_array const *data, c_persist_stream *persist_stream, c_datum_persister *persister)
{
	bool result = false;

	match_assert(THIS_FILE, 407, persist_stream);

	if (persist_stream)
	{
		s_data_array_persist_header persist_header;

		persist_header.name[0] = 0;
		csstrnzcpy(persist_header.name, data->name, sizeof(persist_header.name));
		persist_header.count = data->count;
		persist_header.actual_count = data->actual_count;
		persist_header.size = data->size;
		persist_header.next_identifier = data->next_identifier;
		persist_header.signature = data->signature;

		if (!persist_stream->write(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		for (long datum_index = data_next_index((s_data_array *)data, NONE), count = 1;
			datum_index != NONE;
			datum_index = data_next_index((s_data_array *)data, datum_index), count++)
		{
			if (count > data->actual_count)
			{
				goto done;
			}

			void *datum = match_data_get_header(434, data, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));

			if (!persist_stream->write(&datum_index, sizeof(datum_index)))
			{
				goto done;
			}

			if (persister)
			{
				if (!persister->persist(datum, persist_stream))
				{
					goto done;
				}
			}
			else if (!persist_stream->write(datum, data->size))
			{
				goto done;
			}

			{
				unsigned long datum_footer_tag = DATA_PERSIST_DATUM_SIGNATURE;

				if (!persist_stream->write(&datum_footer_tag, sizeof(datum_footer_tag)))
				{
					goto done;
				}
			}
		}

		{
			unsigned long data_array_footer_tag = DATA_PERSIST_FOOTER_SIGNATURE;

			if (!persist_stream->write(&data_array_footer_tag, sizeof(data_array_footer_tag)))
			{
				goto done;
			}
		}

		result = true;
	}

done:
	return result;
}

bool data_restore(s_data_array *data, c_persist_stream *persist_stream, c_datum_persister *persister)
{
	bool result = false;

	match_assert(THIS_FILE, 484, persist_stream);

	if (persist_stream)
	{
		s_data_array_persist_header persist_header;

		persist_header.name[0] = 0;
		if (!persist_stream->read(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		if (strcmp_debug(persist_header.name, data->name) != 0)
		{
			goto done;
		}

		if (persist_header.signature != data->signature)
		{
			goto done;
		}

		if (persist_header.size != data->size)
		{
			goto done;
		}

		if (persist_header.count > data->maximum_count)
		{
			goto done;
		}

		if (persist_header.actual_count > persist_header.count)
		{
			goto done;
		}

		if (data->valid)
		{
			data_delete_all(data);
		}
		else
		{
			data_make_valid(data);
		}

		for (long datum_count = 0; datum_count < persist_header.actual_count; datum_count++)
		{
			long datum_index;

			if (!persist_stream->read(&datum_index, sizeof(datum_index)))
			{
				goto done;
			}

			long actual_index = datum_new_at_index(data, datum_index);

			if (actual_index == NONE || datum_index != actual_index)
			{
				goto done;
			}

			void *datum = match_data_get_header(546, data, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));

			if (persister)
			{
				if (!persister->restore(datum, persist_stream))
				{
					goto done;
				}
			}
			else if (!persist_stream->read(datum, data->size))
			{
				goto done;
			}

			{
				unsigned long datum_footer_tag;

				if (!persist_stream->read(&datum_footer_tag, sizeof(datum_footer_tag)) || datum_footer_tag != DATA_PERSIST_DATUM_SIGNATURE)
				{
					goto done;
				}
			}
		}

		{
			unsigned long data_array_footer_tag;

			if (!persist_stream->read(&data_array_footer_tag, sizeof(data_array_footer_tag)) || data_array_footer_tag != DATA_PERSIST_FOOTER_SIGNATURE)
			{
				goto done;
			}
		}

		data->next_identifier = (short)persist_header.next_identifier;
		data->isolated_next_identifier = ~data->next_identifier | FIRST_DATUM_IDENTIFIER;
		result = true;
	}

done:
	return result;
}

void data_delete_all(s_data_array *data)
{
	match_assert(THIS_FILE, 595, data);
	match_assert(THIS_FILE, 596, data->valid);
	match_assert(THIS_FILE, 597, DATA_ARRAY_GET_BIT_VECTOR(data));

	data_unprotect_all(data);

	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = 0;

	data_seed_next_identifier(&data->next_identifier, data->name);
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;
	data->isolated_next_identifier = ~data->next_identifier | FIRST_DATUM_IDENTIFIER;

	if (data_should_verify_data_pattern(data))
	{
		csmemset(DATA_ARRAY_GET_DATA(data), UNUSED_DATUM_PATTERN, data->maximum_count * data->size);
	}

	for (long index = 0; index < data->maximum_count; index++)
	{
		match_datum_set_free(618, match_data_get_header(618, data, index));
	}

	csmemset(DATA_ARRAY_GET_BIT_VECTOR(data), 0, BIT_VECTOR_SIZE_IN_LONGS(data->maximum_count) * sizeof(unsigned long));

	data_verify(data);
	data_update_protection(data);
}

static void datum_initialize(s_data_array *data, s_datum_header *header);
static void datum_initialize_isolated(s_data_array *data, s_datum_header *header);

long datum_new(s_data_array *data)
{
	long index = NONE;
	long absolute_index = NONE;

	match_assert(THIS_FILE, 636, data);
	match_assert(THIS_FILE, 637, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 638, DATA_ARRAY_GET_DATA(data) != NULL);

	data_verify(data);
	match_assert(THIS_FILE, 641, data->valid);

	long current_count = data->count;

	for (long current_index = data->first_possibly_free_absolute_index; current_index < data->count; current_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 650, DATA_ARRAY_GET_BIT_VECTOR(data)), current_index))
		{
			absolute_index = current_index;
			break;
		}
	}

	if (absolute_index == NONE && current_count < data->maximum_count)
	{
		absolute_index = current_count;
	}

	if (absolute_index != NONE)
	{
		s_datum_header *header = match_data_get_header(665, data, absolute_index);

		match_assert(THIS_FILE, 666, DATUM_IS_FREE(header));

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 668, DATA_ARRAY_GET_BIT_VECTOR(data)), absolute_index, true);
		data->actual_count++;
		data->first_possibly_free_absolute_index = absolute_index + 1;

		if (data->count <= absolute_index)
		{
			data->count = absolute_index + 1;
			data_update_protection(data);
		}

		datum_initialize(data, header);
		index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
	}

	if (index != NONE)
	{
		/* datum_get checks the new index */
		void *result = datum_get(data, index);
	}

	return index;
}

long datum_new_at_index(s_data_array *data, long requested_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(requested_index);
	long identifier = DATUM_INDEX_TO_IDENTIFIER(requested_index);
	long index;

	match_assert(THIS_FILE, 705, identifier!=0);

	data_verify(data);
	match_assert(THIS_FILE, 708, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count)
	{
		s_datum_header *header = match_data_get_header(712, data, absolute_index);

		if (DATUM_IS_FREE(header))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 716, DATA_ARRAY_GET_BIT_VECTOR(data)), absolute_index, true);
			data->actual_count++;

			if (absolute_index >= data->count)
			{
				data->count = absolute_index + 1;
				data_update_protection(data);
			}

			datum_initialize(data, header);
			header->identifier = identifier;
			index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
		}
		else
		{
			index = NONE;
		}
	}
	else
	{
		index = NONE;
	}

	match_assert(THIS_FILE, 741, index==NONE || index==requested_index);

	return index;
}

long datum_new_at_absolute_index(s_data_array *data, long absolute_index)
{
	long index;

	match_assert(THIS_FILE, 753, DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index)==absolute_index);
	match_assert(THIS_FILE, 754, DATUM_INDEX_TO_IDENTIFIER(absolute_index)==0);

	data_verify(data);
	match_assert(THIS_FILE, 757, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count)
	{
		s_datum_header *header = match_data_get_header(761, data, absolute_index);

		if (DATUM_IS_FREE(header))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 765, DATA_ARRAY_GET_BIT_VECTOR(data)), absolute_index, true);
			data->actual_count++;

			if (absolute_index >= data->count)
			{
				data->count = absolute_index + 1;
				data_update_protection(data);
			}

			datum_initialize(data, header);
			index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
		}
		else
		{
			index = NONE;
		}
	}
	else
	{
		index = NONE;
	}

	match_assert(THIS_FILE, 788, index==NONE || DATUM_INDEX_TO_ABSOLUTE_INDEX(index)==absolute_index);

	return index;
}

long datum_new_in_range(s_data_array *data, long minimum_index, long count_indices, bool isolated)
{
	long index = NONE;
	long absolute_index = NONE;

	match_assert(THIS_FILE, 803, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 804, DATA_ARRAY_GET_DATA(data) != NULL);

	data_verify(data);
	match_assert(THIS_FILE, 807, data->valid);
	match_assert(THIS_FILE, 808, minimum_index+count_indices<=data->maximum_count);

	long maximum_index = minimum_index + count_indices;
	long current_count = maximum_index < data->count ? maximum_index : data->count;
	long current_index;

	for (current_index = minimum_index; current_index < current_count; current_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 817, DATA_ARRAY_GET_BIT_VECTOR(data)), current_index))
		{
			absolute_index = current_index;
			break;
		}
	}

	if (absolute_index == NONE && current_index < maximum_index)
	{
		absolute_index = current_index;
	}

	if (absolute_index != NONE)
	{
		s_datum_header *header = match_data_get_header(833, data, absolute_index);

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 835, DATA_ARRAY_GET_BIT_VECTOR(data)), absolute_index, true);
		data->actual_count++;

		if (data->count <= absolute_index)
		{
			data->count = absolute_index + 1;
			data_update_protection(data);
		}

		match_assert(THIS_FILE, 844, DATUM_IS_FREE(header));
		if (isolated)
		{
			datum_initialize_isolated(data, header);
		}
		else
		{
			datum_initialize(data, header);
		}

		index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
	}

	if (index != NONE)
	{
		datum_get(data, index);
	}

	return index;
}

// Inferred name. MCC separates clearing a datum from assigning its identifier.
static void datum_initialize_data(s_data_array *data, s_datum_header *header)
{
	match_assert(THIS_FILE, 874, !IsBadReadPtr(data, sizeof(*data)));
	match_assert(THIS_FILE, 875, !IsBadReadPtr(header, data->size));

	if (data_should_verify_data_pattern(data))
	{
		byte *bytes = (byte *)header;
		long byte_index;

		for (byte_index = sizeof(s_datum_header); byte_index < data->size; byte_index++)
		{
			match_vassert(THIS_FILE, 889, bytes[byte_index] == UNUSED_DATUM_PATTERN,
				csnzprintf(temporary, sizeof(temporary), "%s index #%d isn't as free as it should be (something is writing to an unused datum)",
					data->name,
					(long)((byte *)header - (byte *)DATA_ARRAY_GET_DATA(data))));
		}
	}

	csmemset(header, 0, data->size);
}

static void datum_initialize(s_data_array *data, s_datum_header *header)
{
	datum_initialize_data(data, header);
	match_assert(THIS_FILE, 903, data->next_identifier!=0);

	if (data->next_identifier == NONE)
	{
		data->next_identifier = FIRST_DATUM_IDENTIFIER;
	}

	header->identifier = data->next_identifier++;
}

static void datum_initialize_isolated(s_data_array *data, s_datum_header *header)
{
	datum_initialize_data(data, header);
	match_assert(THIS_FILE, 921, data->isolated_next_identifier!=0);

	if (data->isolated_next_identifier == NONE)
	{
		data->isolated_next_identifier = FIRST_DATUM_IDENTIFIER;
	}

	header->identifier = data->isolated_next_identifier++;
}

void datum_delete(s_data_array *data, long index)
{
	s_datum_header *header = (s_datum_header *)datum_get(data, index);
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);

	if (data_should_verify_data_pattern(data))
	{
		csmemset(header, UNUSED_DATUM_PATTERN, data->size);
	}

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 946, DATA_ARRAY_GET_BIT_VECTOR(data)), absolute_index, false);
	match_datum_set_free(947, header);

	if (absolute_index < data->first_possibly_free_absolute_index)
	{
		data->first_possibly_free_absolute_index = absolute_index;
	}

	if (absolute_index + 1 == data->count)
	{
		do
		{
			header = (s_datum_header *)offset_pointer(header, -data->size);
			data->count--;
		}
		while (data->count > 0 && DATUM_IS_FREE(header));

		data_update_protection(data);
	}

	data->actual_count--;
}

void *datum_get(s_data_array *data, long index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	s_datum_header *header = match_data_get_header(981, data, absolute_index);

	match_assert(THIS_FILE, 983, data);
	match_assert(THIS_FILE, 984, data->valid);
	match_vassert(THIS_FILE, 986, index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 987, DATUM_INDEX_TO_IDENTIFIER(index) != 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get() with an absolute index #%d", data->name, index));

	if (absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 992, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is out of range (%d)", data->name, absolute_index, index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 997, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is unused", data->name, absolute_index, index));
	}

	if (header->identifier != DATUM_INDEX_TO_IDENTIFIER(index))
	{
		match_vassert(THIS_FILE, 1002, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is changed, should be 0x%x", data->name, absolute_index, index, BUILD_DATUM_INDEX(header->identifier, absolute_index)));
	}

	match_assert(THIS_FILE, 1005, header==align_pointer(header, data->alignment_bits));

	return header;
}

void *datum_get_absolute(s_data_array *data, long absolute_index)
{
	s_datum_header *header = match_data_get_header(1017, data, absolute_index);

	match_assert(THIS_FILE, 1019, data);
	match_assert(THIS_FILE, 1020, data->valid);
	match_vassert(THIS_FILE, 1022, absolute_index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 1023, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get_absolute() with a non absolute index #%d", data->name, absolute_index));

	if (absolute_index < 0 || absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 1028, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is out of range (%d)", data->name, absolute_index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 1033, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is unused", data->name, absolute_index));
	}

	match_assert(THIS_FILE, 1036, header==align_pointer(header, data->alignment_bits));

	return header;
}

void *datum_try_and_get(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1049, data);
	match_assert(THIS_FILE, 1050, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		match_vassert(THIS_FILE, 1057, identifier != 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an absolute index #%d", data->name, index));
		match_vassert(THIS_FILE, 1058, absolute_index >= 0 && absolute_index < data->maximum_count,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an index 0x%08X outside maximum range [0, %d)", data->name, index, data->maximum_count));

		if (absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1062, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1072, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_absolute(s_data_array const *data, long absolute_index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1119, data);
	match_assert(THIS_FILE, 1120, data->valid);

	if (absolute_index != NONE)
	{
		match_vassert(THIS_FILE, 1124, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get_absolute() with a non absolute index #%d (0x%x)", data->name, DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index), absolute_index));

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1129, data, absolute_index);

			if (!DATUM_IS_FREE(header))
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1138, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_unsafe(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1087, data);
	match_assert(THIS_FILE, 1088, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1098, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1108, result==align_pointer(result, data->alignment_bits));

	return result;
}

long datum_absolute_index_to_index(s_data_array *data, long absolute_index)
{
	long index = NONE;

	if (absolute_index != NONE)
	{
		s_datum_header *header = (s_datum_header *)datum_get_absolute(data, absolute_index);

		index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
	}

	return index;
}

void data_iterator_begin(s_data_iterator *iterator, s_data_array *data)
{
	data_verify(data);
	match_assert(THIS_FILE, 1164, data->valid);

	iterator->data = data;
	iterator->absolute_index = NONE;
	iterator->index = NONE;
	iterator->signature = (unsigned long)(size_t)data ^ DATA_ITERATOR_SIGNATURE;
}

void *data_iterator_next(s_data_iterator *iterator)
{
	long next_absolute_index;
	void *result;
	s_data_array *data = iterator->data;

	match_vassert(THIS_FILE, 1186, iterator->signature == ((unsigned long)(size_t)iterator->data ^ DATA_ITERATOR_SIGNATURE), "uninitialized iterator passed to iterator_next()");

	data_verify(data);
	match_assert(THIS_FILE, 1190, data->valid);

	next_absolute_index = data_next_absolute_index(data, iterator->absolute_index + 1);

	if (next_absolute_index != NONE)
	{
		s_datum_header *header = match_data_get_header(1196, data, next_absolute_index);

		iterator->absolute_index = next_absolute_index;
		iterator->index = BUILD_DATUM_INDEX(header->identifier, next_absolute_index);
		result = header;

		match_assert(THIS_FILE, 1202, iterator->index != NONE);
	}
	else
	{
		iterator->absolute_index = iterator->data->maximum_count;
		iterator->index = NONE;
		result = NULL;
	}

	match_assert(THIS_FILE, 1211, ((result == NULL) && (iterator->index == NONE)) || ((result != NULL) && (iterator->index != NONE)));

	return result;
}

long data_next_index(s_data_array *data, long index)
{
	long absolute_index = index == NONE ? 0 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) + 1;
	long next_absolute_index = data_next_absolute_index(data, absolute_index);

	return datum_absolute_index_to_index(data, next_absolute_index);
}

static long data_next_absolute_index(s_data_array const *data, long absolute_index)
{
	long result = NONE;

	data_verify(data);
	match_assert(THIS_FILE, 1234, data->valid);

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		void *bit_vector = DATA_ARRAY_GET_BIT_VECTOR(data);
		for (; absolute_index < data->count; absolute_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1243, bit_vector), absolute_index))
			{
				result = absolute_index;
				break;
			}
		}
	}

	return result;
}

long data_last_index(s_data_array *data)
{
	long index = NONE;
	long test;

	match_assert(THIS_FILE, 1314, data->valid);

	while ((test = data_next_index(data, index)) != NONE)
	{
		index = test;
	}

	return index;
}

long data_previous_index(s_data_array *data, long index)
{
	long prev_index = NONE;

	data_verify(data);
	match_assert(THIS_FILE, 1332, data->valid);

	long absolute_index = (index == NONE ? data->count : DATUM_INDEX_TO_ABSOLUTE_INDEX(index)) - 1;

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		s_datum_header *header = match_data_get_header(1338, data, absolute_index);

		do
		{
			if (!DATUM_IS_FREE(header))
			{
				prev_index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
				break;
			}

			header = (s_datum_header *)offset_pointer(header, -data->size);
		}
		while (absolute_index-- >= 0);
	}

	return prev_index;
}

void data_verify(s_data_array const *data)
{
	match_assert(THIS_FILE, 1405, data);

	if (!(data->signature == DATA_ARRAY_SIGNATURE &&
		data->maximum_count >= 0 &&
		data->count >= 0 &&
		data->count <= data->maximum_count &&
		data->first_possibly_free_absolute_index >= 0 &&
		data->first_possibly_free_absolute_index <= data->maximum_count &&
		data->actual_count >= 0 &&
		data->actual_count <= data->count &&
		(TEST_BIT(data->flags, _data_array_disconnected_bit) || DATA_ARRAY_GET_DATA(data)) &&
		DATA_ARRAY_GET_BIT_VECTOR(data)))
	{
		match_vassert(THIS_FILE, 1422, false,
			csnzprintf(temporary, sizeof(temporary), "%s data array @%p is bad or not allocated", data->name, data));
	}
}

enum
{
	k_physical_memory_page_size = 4096,
	k_physical_memory_page_mask = k_physical_memory_page_size - 1
};

enum e_memory_protection
{
	_memory_protection_noaccess = 0,
	_memory_protection_readonly,
	_memory_protection_readwrite
};

void memory_set_protection(void *address, long size, e_memory_protection protection);
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference);
static void build_read_write_region(void *start, long count, void *interior_start, long interior_count, void **read_write_start_reference, long *read_write_count_reference);

void data_set_protection(s_data_array const *data, long unproteced_element_count)
{
	c_profile_section_scoped profile_scope_data_set_protection(L"data_set_protection");
	void *interior_start;
	long interior_count;
	void *read_write_start;
	long read_write_count;

	if (!TEST_BIT(data->flags, _data_array_protection_bit))
	{
		/* this array is not protected */
	}
	else if (TEST_BIT(data->flags, _data_array_can_disconnect_bit))
	{
		/* the memory of the datums is not the array's own */
	}
	else
	{
		match_assert(THIS_FILE, 1533, !TEST_BIT(data->flags, _data_array_disconnected_bit));
		match_assert(THIS_FILE, 1534, DATA_ARRAY_GET_DATA(data));
		match_assert(THIS_FILE, 1535, data->size > 0);
		match_assert(THIS_FILE, 1536, data->maximum_count > 0);
		match_assert(THIS_FILE, 1537, unproteced_element_count >= 0);
		match_assert(THIS_FILE, 1538, unproteced_element_count <= data->maximum_count);

		build_interior_region(DATA_ARRAY_GET_DATA(data), data->size * data->maximum_count, &interior_start, &interior_count);
		build_read_write_region(DATA_ARRAY_GET_DATA(data), data->size * unproteced_element_count, interior_start, interior_count, &read_write_start, &read_write_count);

		void *no_access_start = offset_pointer(interior_start, read_write_count);
		long no_access_count = interior_count - read_write_count;

		match_assert(THIS_FILE, 1552, interior_count >= read_write_count);

		memory_set_protection(no_access_start, no_access_count, _memory_protection_noaccess);
		memory_set_protection(read_write_start, read_write_count, _memory_protection_readwrite);
	}
}

static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference)
{
	size_t interior_start = ((size_t)start + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	long bytes_rounded_up = interior_start - (size_t)start;
	long interior_count = count;

	match_assert(THIS_FILE, 1458, (bytes_rounded_up >= 0) && (bytes_rounded_up < k_physical_memory_page_size));

	interior_count -= bytes_rounded_up;
	interior_count = MAX(interior_count, 0);
	interior_count &= ~k_physical_memory_page_mask;

	match_assert(THIS_FILE, 1467, (interior_start & k_physical_memory_page_mask) == 0);

	*interior_start_reference = (void *)interior_start;
	*interior_count_reference = interior_count;
}

static void build_read_write_region(void *start, long count, void *interior_start, long interior_count, void **read_write_start_reference, long *read_write_count_reference)
{
	long bytes_rounded_up = (size_t)interior_start - (size_t)start;
	size_t read_write_start = (size_t)interior_start;
	long read_write_count = count;

	read_write_count -= bytes_rounded_up;
	read_write_count = MAX(read_write_count, 0);
	read_write_count = (read_write_count + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;

	match_assert(THIS_FILE, 1499, (interior_count + k_physical_memory_page_size) >= (read_write_count));

	read_write_count = MIN(read_write_count, interior_count);

	match_assert(THIS_FILE, 1502, (read_write_start & k_physical_memory_page_mask) == 0);

	*read_write_start_reference = (void *)read_write_start;
	*read_write_count_reference = read_write_count;
}
