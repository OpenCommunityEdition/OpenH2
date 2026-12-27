/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "memory/data.h"
#include "memory/persist.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\data.cpp"

enum
{
	DATA_ARRAY_SIGNATURE = 'd@t@',
	DATA_ITERATOR_SIGNATURE = 'iter',
	DATA_PERSIST_DATUM_SIGNATURE = '!@#$',
	DATA_PERSIST_FOOTER_SIGNATURE = 'd@ft',

	UNUSED_DATUM_PATTERN = 0xBA,
	FIRST_DATUM_IDENTIFIER = 0x8000
};

/* Checking every datum is too slow to be on all the time. */
static bool const k_data_verify_every_datum = false;

/* ---------- macros */

#define match_data_get_header(line, array, index) ((s_datum_header *)((byte *)match_assert_return(THIS_FILE, line, array)->data + index*match_assert_return(THIS_FILE, line, array)->size))
#define match_datum_set_free(line, header) (match_assert_return(THIS_FILE, line, header)->identifier = 0)

/* ---------- types */

struct s_data_array_persist_header
{
	c_static_string<32> name;
	long size;
	long count;
	long actual_count;
	long next_identifier;
	unsigned long signature;
};

/* ---------- prototypes */

extern "C" __declspec(dllimport) int __stdcall IsBadReadPtr(void const *pointer, unsigned int size);

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation, unsigned long *in_use_bit_vector);
static void datum_initialize(s_data_array *data, s_datum_header *header);
static long data_next_absolute_index(s_data_array const *data, long absolute_index);
static void data_verify_slow(s_data_array const *data);
static bool memory_is_set(void *memory, byte value, long length);
static void data_unprotect_all(s_data_array const *data);
static void data_update_protection(s_data_array const *data);
#ifdef DEBUG
static void data_set_protection(s_data_array const *data, long unproteced_element_count);
#else
#define data_set_protection(data, unproteced_element_count) ((void)0)
#endif
static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference);
static void build_read_write_region(void *start, long count, void *interior_start, long interior_count, void **read_write_start_reference, long *read_write_count_reference);
static bool data_should_verify_data_pattern(s_data_array const *data);
static void data_seed_next_identifier(short *next_identifier, char const *name);

/* ---------- globals */

static profile_section data_set_protection_section = { "data_set_protection", NONE, true };

/* ---------- code */

s_data_array *data_new(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	long allocation_size = data_allocation_size(maximum_count, size, alignment_bits);
	s_data_array *data = (s_data_array *)allocation->ALLOCATE(allocation_size, source_file, source_line, "data", NULL, name);

	if (data)
	{
		data_initialize(data, name, maximum_count, size, alignment_bits, allocation);
		SET_BIT(data->flags, _data_array_protection_bit, true);
	}

	return data;
}

s_data_array *data_new_disconnected(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 125, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) <= (LONG_MAX/(sizeof(long))-sizeof(s_data_array)));

	long allocation_size = sizeof(s_data_array) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long);
	s_data_array *data = (s_data_array *)allocation->ALLOCATE(allocation_size, source_file, source_line, "data", NULL, name);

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

	match_assert(THIS_FILE, 154, allocation != NULL);

	data_verify(data);
	data_unprotect_all(data);
	csmemset(data, 0, sizeof(*data));

	if (allocation)
	{
		allocation->DEALLOCATE(data, source_file, source_line);
	}
}

long data_allocation_size(long maximum_count, long size, long alignment_bits)
{
	match_assert(THIS_FILE, 179, maximum_count>0 && maximum_count<=k_unsigned_short_max);
	match_assert(THIS_FILE, 180, size>0);
	match_assert(THIS_FILE, 181, alignment_bits>=0);
	match_assert(THIS_FILE, 182, (size_t)size==align_address(size, alignment_bits));

	return sizeof(s_data_array) + maximum_count * size + FLAG(alignment_bits) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long) - 1;
}

void data_initialize(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation)
{
	void *datums = align_pointer(data + 1, alignment_bits);
	unsigned long *in_use_bit_vector = (unsigned long *)offset_pointer(datums, maximum_count * size);

	data_initialize_disconnected(data, name, maximum_count, size, alignment_bits, allocation, in_use_bit_vector);

	data->data = datums;
	SET_BIT(data->flags, _data_array_disconnected_bit, false);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, false);
	csmemset(data->in_use_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long));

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
	data->data = NULL;
	data->valid = false;
	data->in_use_bit_vector = in_use_bit_vector;
	data->allocation = allocation;
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, true);
}

void data_connect(s_data_array *data, long maximum_count, void *datums)
{
	match_assert(THIS_FILE, 256, TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 257, datums==align_pointer(datums, data->alignment_bits));
	match_assert(THIS_FILE, 258, data->in_use_bit_vector);

	SET_BIT(data->flags, _data_array_disconnected_bit, false);
	data->maximum_count = maximum_count;
	data->data = datums;
	data->valid = true;
	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = data->maximum_count;

	/* seed the identifiers with the first two characters of the array's name */
	data_seed_next_identifier(&data->next_identifier, data->name);
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;

	data_unprotect_all(data);

	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = match_data_get_header(283, data, index);
		bool in_use = header->identifier ? true : false;

		if (data_should_verify_data_pattern(data) && !in_use)
		{
			csmemset(header, UNUSED_DATUM_PATTERN, data->size);
			match_datum_set_free(291, header);
		}

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 295, data->in_use_bit_vector), index, in_use);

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
	match_assert(THIS_FILE, 319, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 320, SET_BIT(data->flags, _data_array_can_disconnect_bit, true));

	data_unprotect_all(data);
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	data->data = NULL;
	data->valid = false;
}

void data_make_valid(s_data_array *data)
{
	match_assert(THIS_FILE, 334, data);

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

	match_assert(THIS_FILE, 362, src->size == dst->size);
	match_assert(THIS_FILE, 363, src->maximum_count == dst->maximum_count);

	/* an original bug: for NONE this reads far outside of the bit vector and always finds NONE, so nothing is copied */
	for (index = data_next_absolute_index(src, NONE);
		index != NONE;
		index = data_next_absolute_index(src, index))
	{
		s_datum_header *src_datum = match_data_get_header(367, src, index);
		s_datum_header *dst_datum = match_data_get_header(368, dst, index);

		if (!DATUM_IS_FREE(dst_datum))
		{
			datum_delete(dst, BUILD_DATUM_INDEX(dst_datum->identifier, index));
		}

		if (!DATUM_IS_FREE(src_datum))
		{
			datum_new_at_index(dst, BUILD_DATUM_INDEX(src_datum->identifier, index));
			match_assert(THIS_FILE, 380, dst_datum->identifier == src_datum->identifier);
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

	match_assert(THIS_FILE, 404, persist_stream);

	if (persist_stream)
	{
		s_data_array_persist_header persist_header;

		persist_header.name.set(data->name);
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

			void *datum = match_data_get_header(431, data, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));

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

	match_assert(THIS_FILE, 481, persist_stream);

	if (persist_stream)
	{
		s_data_array_persist_header persist_header;

		if (!persist_stream->read(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		if (!persist_header.name.is_equal(data->name))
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

			void *datum = match_data_get_header(543, data, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index));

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
		result = true;
	}

done:
	return result;
}

void data_delete_all(s_data_array *data)
{
	match_assert(THIS_FILE, 590, data);
	match_assert(THIS_FILE, 591, data->valid);
	match_assert(THIS_FILE, 592, data->in_use_bit_vector);

	data_unprotect_all(data);

	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = 0;

	data_seed_next_identifier(&data->next_identifier, data->name);
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;
	match_assert(THIS_FILE, 603, data->next_identifier < 0);

	if (data_should_verify_data_pattern(data))
	{
		csmemset(data->data, UNUSED_DATUM_PATTERN, data->maximum_count * data->size);
	}

	for (long index = 0; index < data->maximum_count; index++)
	{
		match_datum_set_free(611, match_data_get_header(611, data, index));
	}

	csmemset(data->in_use_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(data->maximum_count) * sizeof(unsigned long));

	data_verify(data);
	data_update_protection(data);
}

long datum_new(s_data_array *data)
{
	long index = NONE;
	long absolute_index = NONE;

	match_assert(THIS_FILE, 629, data);
	match_assert(THIS_FILE, 630, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 631, data->data != NULL);

	data_verify(data);
	match_assert(THIS_FILE, 634, data->valid);

	long current_count = data->count;

	for (long current_index = data->first_possibly_free_absolute_index; current_index < data->count; current_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 643, data->in_use_bit_vector), current_index))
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
		s_datum_header *header = match_data_get_header(658, data, absolute_index);

		match_assert(THIS_FILE, 659, DATUM_IS_FREE(header));

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 661, data->in_use_bit_vector), absolute_index, true);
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

	match_assert(THIS_FILE, 698, identifier!=0);

	data_verify(data);
	match_assert(THIS_FILE, 701, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count)
	{
		s_datum_header *header = match_data_get_header(705, data, absolute_index);

		if (DATUM_IS_FREE(header))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 709, data->in_use_bit_vector), absolute_index, true);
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

	match_assert(THIS_FILE, 734, index==NONE || index==requested_index);

	return index;
}

long datum_new_at_absolute_index(s_data_array *data, long absolute_index)
{
	long index;

	match_assert(THIS_FILE, 746, DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index)==absolute_index);
	match_assert(THIS_FILE, 747, DATUM_INDEX_TO_IDENTIFIER(absolute_index)==0);

	data_verify(data);
	match_assert(THIS_FILE, 750, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count)
	{
		s_datum_header *header = match_data_get_header(754, data, absolute_index);

		if (DATUM_IS_FREE(header))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 758, data->in_use_bit_vector), absolute_index, true);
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

	match_assert(THIS_FILE, 781, index==NONE || DATUM_INDEX_TO_ABSOLUTE_INDEX(index)==absolute_index);

	return index;
}

static void datum_initialize(s_data_array *data, s_datum_header *header)
{
	match_assert(THIS_FILE, 790, !IsBadReadPtr(data, sizeof(*data)));
	match_assert(THIS_FILE, 791, !IsBadReadPtr(header, data->size));

	if (data_should_verify_data_pattern(data))
	{
		byte *bytes = (byte *)header;
		long byte_index;

		for (byte_index = sizeof(s_datum_header); byte_index < data->size; byte_index++)
		{
			match_vassert(THIS_FILE, 805, bytes[byte_index] == UNUSED_DATUM_PATTERN,
				csnzprintf(temporary, sizeof(temporary), "%s index #%d isn't as free as it should be (something is writing to an unused datum)",
					data->name,
					(byte *)header - (byte *)data->data));
		}
	}

	csmemset(header, 0, data->size);
	match_assert(THIS_FILE, 810, data->next_identifier!=0);
	header->identifier = data->next_identifier++;

	if (data->next_identifier == NONE)
	{
		data->next_identifier = FIRST_DATUM_IDENTIFIER;
	}
}

void datum_delete(s_data_array *data, long index)
{
	s_datum_header *header = (s_datum_header *)datum_get(data, index);
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);

	if (data_should_verify_data_pattern(data))
	{
		csmemset(header, UNUSED_DATUM_PATTERN, data->size);
	}

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 832, data->in_use_bit_vector), absolute_index, false);
	match_datum_set_free(833, header);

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

#ifdef DEBUG
void *datum_get(s_data_array *data, long index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	s_datum_header *header = match_data_get_header(867, data, absolute_index);

	match_assert(THIS_FILE, 869, data);
	match_assert(THIS_FILE, 870, data->valid);
	match_vassert(THIS_FILE, 872, index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 873, DATUM_INDEX_TO_IDENTIFIER(index) != 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get() with an absolute index #%d", data->name, index));

	if (absolute_index < 0 || absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 878, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is out of range (%d)", data->name, absolute_index, index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 883, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is unused", data->name, absolute_index, index));
	}

	if (header->identifier != DATUM_INDEX_TO_IDENTIFIER(index))
	{
		match_vassert(THIS_FILE, 888, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is changed, should be 0x%x", data->name, absolute_index, index, BUILD_DATUM_INDEX(header->identifier, absolute_index)));
	}

	match_assert(THIS_FILE, 891, header==align_pointer(header, data->alignment_bits));

	return header;
}

void *datum_get_absolute(s_data_array *data, long absolute_index)
{
	s_datum_header *header = match_data_get_header(903, data, absolute_index);

	match_assert(THIS_FILE, 905, data);
	match_assert(THIS_FILE, 906, data->valid);
	match_vassert(THIS_FILE, 908, absolute_index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 909, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get_absolute() with a non absolute index #%d", data->name, absolute_index));

	if (absolute_index < 0 || absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 914, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is out of range (%d)", data->name, absolute_index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 919, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is unused", data->name, absolute_index));
	}

	match_assert(THIS_FILE, 922, header==align_pointer(header, data->alignment_bits));

	return header;
}
#endif

void *datum_try_and_get(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 935, data);
	match_assert(THIS_FILE, 936, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		match_vassert(THIS_FILE, 943, identifier != 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an absolute index #%d", data->name, index));
		match_vassert(THIS_FILE, 944, absolute_index >= 0 && absolute_index < data->maximum_count,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an index 0x%08X outside maximum range [0, %d)", data->name, index, data->maximum_count));

		if (absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(948, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 958, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_unsafe(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 973, data);
	match_assert(THIS_FILE, 974, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(984, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 994, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_absolute(s_data_array const *data, long absolute_index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1005, data);
	match_assert(THIS_FILE, 1006, data->valid);

	if (absolute_index != NONE)
	{
		match_vassert(THIS_FILE, 1010, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get_absolute() with a non absolute index #%d (0x%x)", data->name, DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index), absolute_index));

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1015, data, absolute_index);

			if (!DATUM_IS_FREE(header))
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1024, result==align_pointer(result, data->alignment_bits));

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
	match_assert(THIS_FILE, 1050, data->valid);

	iterator->data = data;
	iterator->absolute_index = NONE;
	iterator->index = NONE;
#ifdef DEBUG
	iterator->signature = (unsigned long)data ^ DATA_ITERATOR_SIGNATURE;
#endif
}

void *data_iterator_next(s_data_iterator *iterator)
{
	long next_absolute_index;
	void *result;
	s_data_array *data = iterator->data;

	match_vassert(THIS_FILE, 1072, iterator->signature == ((unsigned long)iterator->data ^ DATA_ITERATOR_SIGNATURE), "uninitialized iterator passed to iterator_next()");

	data_verify(data);
	match_assert(THIS_FILE, 1076, data->valid);

	next_absolute_index = data_next_absolute_index(data, iterator->absolute_index + 1);

	if (next_absolute_index != NONE)
	{
		s_datum_header *header = match_data_get_header(1082, data, next_absolute_index);

		iterator->absolute_index = next_absolute_index;
		iterator->index = BUILD_DATUM_INDEX(header->identifier, next_absolute_index);
		result = header;

		match_assert(THIS_FILE, 1088, iterator->index != NONE);
	}
	else
	{
		iterator->absolute_index = iterator->data->maximum_count;
		iterator->index = NONE;
		result = NULL;
	}

	match_assert(THIS_FILE, 1097, ((result == NULL) && (iterator->index == NONE)) || ((result != NULL) && (iterator->index != NONE)));

	return result;
}

long data_next_index(s_data_array *data, long index)
{
	long absolute_index = index == NONE ? 0 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) + 1;
	long next_absolute_index = data_next_absolute_index(data, absolute_index);

	return datum_absolute_index_to_index(data, next_absolute_index);
}

/* Finds the first bit that is set, from absolute_index on. */
static long data_next_absolute_index(s_data_array const *data, long absolute_index)
{
	__asm
	{
		mov ecx, data
		mov eax, absolute_index
		mov edx, [ecx]s_data_array.in_use_bit_vector
		mov ecx, [ecx]s_data_array.count
		cmp eax, ecx
		jge not_found

		; the rest of the first long
		push ecx
		mov ecx, eax
		shr eax, LONG_BITS_BITS
		mov ebx, [edx + eax * 4]
		and ecx, LONG_BITS - 1
		shr ebx, cl
		bsf ebx, ebx
		jnz found_in_first_long

		; the longs after it
		pop ecx
		sub ecx, 1
		sar ecx, LONG_BITS_BITS
		sub ecx, eax
		jbe not_found

	next_long:
		inc eax
		mov ebx, [edx + eax * 4]
		bsf ebx, ebx
		loopz next_long
		jnz found

	not_found:
		mov eax, NONE
		jmp done

	found:
		shl eax, LONG_BITS_BITS
		add eax, ebx
		jmp done

	found_in_first_long:
		shl eax, LONG_BITS_BITS
		add eax, ebx
		add eax, ecx
		pop ecx

	done:
	}
}

long data_last_index(s_data_array *data)
{
	long index = NONE;
	long test;

	match_assert(THIS_FILE, 1200, data->valid);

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
	match_assert(THIS_FILE, 1218, data->valid);

	long absolute_index = index == NONE ? data->count - 1 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) - 1;

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		s_datum_header *header = match_data_get_header(1224, data, absolute_index);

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

#ifdef DEBUG
void data_verify(s_data_array const *data)
{
	match_assert(THIS_FILE, 1291, data);

	if (data->signature == DATA_ARRAY_SIGNATURE &&
		data->maximum_count >= 0 &&
		data->count >= 0 &&
		data->count <= data->maximum_count &&
		data->first_possibly_free_absolute_index >= 0 &&
		data->first_possibly_free_absolute_index <= data->maximum_count &&
		data->actual_count >= 0 &&
		data->actual_count <= data->count &&
		(TEST_BIT(data->flags, _data_array_disconnected_bit) || data->data) &&
		data->in_use_bit_vector)
	{
		if (k_data_verify_every_datum)
		{
			data_verify_slow(data);
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1308, false,
			csnzprintf(temporary, sizeof(temporary), "%s data array @%p is bad or not allocated", data->name, data));
	}
}
#endif

static void data_verify_slow(s_data_array const *data)
{
	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = match_data_get_header(1271, data, index);

		if (DATUM_IS_FREE(header))
		{
			bool memory_is_bad_data_pattern = memory_is_set(header + 1, UNUSED_DATUM_PATTERN, data->size - sizeof(*header));

			match_vassert(THIS_FILE, 1276, memory_is_bad_data_pattern,
				csnzprintf(temporary, sizeof(temporary), "%s index #%d isn't as free as it should be (something is writing to an unused datum)", data->name, index));
			match_vassert(THIS_FILE, 1277, !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1277, data->in_use_bit_vector), index), "!BIT_VECTOR_TEST_FLAG(data->in_use_bit_vector, index)");
		}
		else
		{
			match_vassert(THIS_FILE, 1281, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1281, data->in_use_bit_vector), index), "BIT_VECTOR_TEST_FLAG(data->in_use_bit_vector, index)");
		}
	}
}

static bool memory_is_set(void *memory, byte value, long length)
{
	bool is_equal = true;
	byte *byte_memory = (byte *)memory;
	long index;

	for (index = 0; index < length; index++)
	{
		if (byte_memory[index] != value)
		{
			is_equal = false;
			break;
		}
	}

	return is_equal;
}

static void data_unprotect_all(s_data_array const *data)
{
	data_set_protection(data, data->maximum_count);
}

static void data_update_protection(s_data_array const *data)
{
	data_set_protection(data, data->count);
}

#ifdef DEBUG
static void data_set_protection(s_data_array const *data, long unproteced_element_count)
{
	c_profile_section_scoped profile_scope_data_set_protection(&data_set_protection_section);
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
		match_assert(THIS_FILE, 1419, !TEST_BIT(data->flags, _data_array_disconnected_bit));
		match_assert(THIS_FILE, 1420, data->data);
		match_assert(THIS_FILE, 1421, data->size > 0);
		match_assert(THIS_FILE, 1422, data->maximum_count > 0);
		match_assert(THIS_FILE, 1423, unproteced_element_count >= 0);
		match_assert(THIS_FILE, 1424, unproteced_element_count <= data->maximum_count);

		build_interior_region(data->data, data->size * data->maximum_count, &interior_start, &interior_count);
		build_read_write_region(data->data, data->size * unproteced_element_count, interior_start, interior_count, &read_write_start, &read_write_count);

		void *no_access_start = offset_pointer(interior_start, read_write_count);
		long no_access_count = interior_count - read_write_count;

		match_assert(THIS_FILE, 1438, interior_count >= read_write_count);

		memory_set_protection(no_access_start, no_access_count, _memory_protection_noaccess);
		memory_set_protection(read_write_start, read_write_count, _memory_protection_readwrite);
	}
}
#endif

static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference)
{
	unsigned long interior_start = ((unsigned long)start + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	long bytes_rounded_up = interior_start - (unsigned long)start;
	long interior_count = count;

	match_assert(THIS_FILE, 1344, (bytes_rounded_up >= 0) && (bytes_rounded_up < k_physical_memory_page_size));

	interior_count -= bytes_rounded_up;
	interior_count = MAX(interior_count, 0);
	interior_count &= ~k_physical_memory_page_mask;

	match_assert(THIS_FILE, 1353, (interior_start & k_physical_memory_page_mask) == 0);

	*interior_start_reference = (void *)interior_start;
	*interior_count_reference = interior_count;
}

static void build_read_write_region(void *start, long count, void *interior_start, long interior_count, void **read_write_start_reference, long *read_write_count_reference)
{
	long bytes_rounded_up = (unsigned long)interior_start - (unsigned long)start;
	unsigned long read_write_start = (unsigned long)interior_start;
	long read_write_count = count;

	read_write_count -= bytes_rounded_up;
	read_write_count = MAX(read_write_count, 0);
	read_write_count = (read_write_count + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;

	match_assert(THIS_FILE, 1385, (interior_count + k_physical_memory_page_size) >= (read_write_count));

	read_write_count = MIN(read_write_count, interior_count);

	match_assert(THIS_FILE, 1388, (read_write_start & k_physical_memory_page_mask) == 0);

	*read_write_start_reference = (void *)read_write_start;
	*read_write_count_reference = read_write_count;
}

static bool data_should_verify_data_pattern(s_data_array const *data)
{
	bool result = TEST_BIT(data->flags, _data_array_verify_data_pattern_bit);

	return result;
}

/* the name is a guess: the first characters of the array's name are the first identifier */
static void data_seed_next_identifier(short *next_identifier, char const *name)
{
	byte *bytes = (byte *)next_identifier;

	for (long index = 0; index < sizeof(*next_identifier); index++)
	{
		bytes[index] = name[index];
	}
}
