/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "cseries/debug_memory.h"
#include "memory/data.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\data.cpp"

enum
{
	DATA_ARRAY_SIGNATURE = 'd@t@',
	DATA_ITERATOR_SIGNATURE = 'iter',

	UNUSED_DATUM_PATTERN = 0xBA,
	FIRST_DATUM_IDENTIFIER = 0x8000,

	k_page_size = 4096
};

/* Checking every datum is too slow to be on all the time. */
static bool const k_data_verify_every_datum = false;

/* ---------- prototypes */

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size);
static long data_next_absolute_index(s_data_array const *data, long absolute_index);
bool memory_is_set(void *memory, byte value, long length);
static void data_verify_slow(s_data_array const *data);
static void datum_initialize(s_data_array *data, s_datum_header *header);
static void data_unprotect_all(s_data_array const *data);
static void data_update_protection(s_data_array const *data);
static void data_set_protection(s_data_array const *data, long unproteced_element_count);
static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference);
static void build_read_write_region(void *start, long count, void *interior_start, long interior_count, void **read_write_start_reference, long *read_write_count_reference);

/* ---------- code */

s_data_array *data_new_disconnected(char const *name, long maximum_count, long size)
{
	long allocation_size = sizeof(s_data_array);
	s_data_array *data = (s_data_array *)debug_malloc(allocation_size, 0, THIS_FILE, 46, "data", name, NULL);

	if (data)
	{
		data_initialize_disconnected(data, name, maximum_count, size);
	}

	return data;
}

s_data_array *data_new_with_allocator(char const *name, long maximum_count, long size, void *(*allocator)(unsigned int size))
{
	long allocation_size = data_allocation_size(maximum_count, size);
	s_data_array *data = NULL;

	if (allocator)
	{
		data = (s_data_array *)allocator(allocation_size);
	}
	else
	{
		data = (s_data_array *)debug_malloc(allocation_size, 0, THIS_FILE, 71, "data", name, NULL);
	}

	if (data)
	{
		data_initialize(data, name, maximum_count, size);
		SET_FLAG(data->flags, _data_array_protection_bit, true);
	}

	return data;
}

long data_allocation_size(long maximum_count, long size)
{
	return sizeof(s_data_array) + maximum_count * size + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long);
}

void data_connect(s_data_array *data, long maximum_count, void *datums)
{
	match_assert(THIS_FILE, 97, TEST_FLAG(data->flags, _data_array_disconnected_bit));

	SET_FLAG(data->flags, _data_array_disconnected_bit, false);
	data->maximum_count = maximum_count;
	data->data = datums;
	data->valid = true;
	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = data->maximum_count;

	/* seed the identifiers with the first two characters of the array's name */
	strncpy((char *)&data->next_identifier, data->name, sizeof(data->next_identifier));
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;

	data_unprotect_all(data);

	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + index * data->size);
		bool in_use = header->identifier ? true : false;

		if (!in_use)
		{
			csmemset(header, UNUSED_DATUM_PATTERN, data->size);
			header->identifier = 0;
		}

		if (data->in_use_bit_vector)
		{
			BIT_VECTOR_SET_FLAG(data->in_use_bit_vector, index, in_use);
		}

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
	match_assert(THIS_FILE, 155, !TEST_FLAG(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 156, SET_FLAG(data->flags, _data_array_can_disconnect_bit, true));

	data_unprotect_all(data);
	SET_FLAG(data->flags, _data_array_disconnected_bit, true);
	data->data = NULL;
	data->valid = false;
}

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size)
{
	match_assert(THIS_FILE, 173, maximum_count>0);
	match_assert(THIS_FILE, 174, size>0);
	match_assert(THIS_FILE, 175, name);
	match_assert(THIS_FILE, 176, data);

	csmemset(data, 0, sizeof(*data));
	strncpy(data->name, name, sizeof(data->name) - 1);
	data->maximum_count = maximum_count;
	data->size = size;
	data->signature = DATA_ARRAY_SIGNATURE;
	data->data = NULL;
	data->valid = false;
	data->in_use_bit_vector = NULL;
	SET_FLAG(data->flags, _data_array_disconnected_bit, true);
	SET_FLAG(data->flags, _data_array_can_disconnect_bit, true);
}

void data_initialize(s_data_array *data, char const *name, long maximum_count, long size)
{
	match_assert(THIS_FILE, 199, maximum_count>0);
	match_assert(THIS_FILE, 200, size>0);
	match_assert(THIS_FILE, 201, name);
	match_assert(THIS_FILE, 202, data);

	data_initialize_disconnected(data, name, maximum_count, size);

	data->flags = 0;
	data->data = data + 1;
	data->in_use_bit_vector = (unsigned long *)offset_pointer(data, sizeof(*data) + maximum_count * size);
	csmemset(data->in_use_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long));

	data_update_protection(data);
}

void data_dispose_with_deallocator(s_data_array *data, void (*deallocator)(void *pointer))
{
	data_verify(data);
	data_unprotect_all(data);
	csmemset(data, 0, sizeof(*data));

	if (deallocator)
	{
		deallocator(data);
	}
	else
	{
		debug_free(data, THIS_FILE, 232);
	}
}

void data_make_valid(s_data_array *data)
{
	data->valid = true;
	data_delete_all(data);
	data_verify(data);
}

void data_make_invalid(s_data_array *data)
{
	data_verify(data);
	data->valid = false;
}

long datum_new_at_index(s_data_array *data, long index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

	data_verify(data);
	match_assert(THIS_FILE, 267, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count && identifier)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

		if (DATUM_IS_FREE(header))
		{
			if (data->in_use_bit_vector)
			{
				BIT_VECTOR_SET_FLAG(data->in_use_bit_vector, absolute_index, true);
			}

			data->actual_count++;

			if (absolute_index >= data->count)
			{
				data->count = absolute_index + 1;
				data_update_protection(data);
			}

			datum_initialize(data, header);

			if (identifier)
			{
				header->identifier = (short)identifier;
			}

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

	return index;
}

long datum_new(s_data_array *data)
{
	long index = NONE;
	long absolute_index = NONE;
	long current_count;
	long current_index;

	match_assert(THIS_FILE, 316, !TEST_FLAG(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 317, data->data != NULL);

	data_verify(data);
	match_assert(THIS_FILE, 320, data->valid);

	current_count = data->count;

	if (data->in_use_bit_vector)
	{
		for (current_index = data->first_possibly_free_absolute_index; current_index < data->count; current_index++)
		{
			if (!BIT_VECTOR_TEST_FLAG(data->in_use_bit_vector, current_index))
			{
				absolute_index = current_index;
				break;
			}
		}
	}
	else
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + data->first_possibly_free_absolute_index * data->size);

		for (current_index = data->first_possibly_free_absolute_index; current_index < current_count; current_index++)
		{
			if (DATUM_IS_FREE(header))
			{
				absolute_index = current_index;
				break;
			}

			header = (s_datum_header *)offset_pointer(header, data->size);
		}
	}

	if (absolute_index == NONE && current_count < data->maximum_count)
	{
		absolute_index = current_count;
	}

	if (absolute_index != NONE)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

		if (data->in_use_bit_vector)
		{
			BIT_VECTOR_SET_FLAG(data->in_use_bit_vector, absolute_index, true);
		}

		data->actual_count++;
		data->first_possibly_free_absolute_index = absolute_index + 1;

		if (data->count <= absolute_index)
		{
			data->count = absolute_index + 1;
			data_update_protection(data);
		}

		match_assert(THIS_FILE, 377, DATUM_IS_FREE(header));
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

void datum_delete(s_data_array *data, long index)
{
	s_datum_header *header = (s_datum_header *)datum_get(data, index);
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);

	csmemset(header, UNUSED_DATUM_PATTERN, data->size);

	if (data->in_use_bit_vector)
	{
		BIT_VECTOR_SET_FLAG(data->in_use_bit_vector, absolute_index, false);
	}

	header->identifier = 0;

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

void data_delete_all(s_data_array *data)
{
	match_assert(THIS_FILE, 442, data->valid);

	data_unprotect_all(data);

	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = 0;

	strncpy((char *)&data->next_identifier, data->name, sizeof(data->next_identifier));
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;
	match_assert(THIS_FILE, 451, data->next_identifier < 0);

	csmemset(data->data, UNUSED_DATUM_PATTERN, data->maximum_count * data->size);

	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + index * data->size);

		header->identifier = 0;
	}

	if (data->in_use_bit_vector)
	{
		csmemset(data->in_use_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(data->maximum_count) * sizeof(unsigned long));
	}

	data_verify(data);
	data_update_protection(data);
}

void data_iterator_begin(s_data_iterator *iterator, s_data_array *data)
{
	data_verify(data);
	match_assert(THIS_FILE, 480, data->valid);

	iterator->data = data;
	iterator->absolute_index = NONE;
	iterator->index = NONE;
#ifdef DEBUG
	iterator->signature = (unsigned long)data ^ DATA_ITERATOR_SIGNATURE;
#endif
}

/* Finds the first datum in use, from absolute_index on. */
static long data_next_absolute_index(s_data_array const *data, long absolute_index)
{
	long result = NONE;

	data_verify(data);
	match_assert(THIS_FILE, 501, data->valid);

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		unsigned long *in_use_bit_vector = data->in_use_bit_vector;

		if (in_use_bit_vector)
		{
			do
			{
				if (BIT_VECTOR_TEST_FLAG(in_use_bit_vector, absolute_index))
				{
					result = absolute_index;
					break;
				}

				absolute_index++;
			}
			while (absolute_index < data->count);
		}
		else
		{
			s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

			do
			{
				if (!DATUM_IS_FREE(header))
				{
					result = absolute_index;
					break;
				}

				absolute_index++;
				header = (s_datum_header *)offset_pointer(header, data->size);
			}
			while (absolute_index < data->count);
		}
	}

	return result;
}

void *data_iterator_next(s_data_iterator *iterator)
{
	void *result;
	long next_absolute_index;
	s_data_array *data = iterator->data;

#ifdef DEBUG
	match_vassert(THIS_FILE, 552, iterator->signature == ((unsigned long)iterator->data ^ DATA_ITERATOR_SIGNATURE), "uninitialized iterator passed to iterator_next()");
#endif

	data_verify(data);
	match_assert(THIS_FILE, 555, data->valid);

	next_absolute_index = data_next_absolute_index(iterator->data, iterator->absolute_index == NONE ? 0 : iterator->absolute_index + 1);

	if (next_absolute_index != NONE)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + next_absolute_index * data->size);

		iterator->absolute_index = next_absolute_index;
		iterator->index = BUILD_DATUM_INDEX(header->identifier, next_absolute_index);
		result = header;

		match_assert(THIS_FILE, 567, iterator->index != NONE);
	}
	else
	{
		iterator->absolute_index = iterator->data->maximum_count;
		iterator->index = NONE;
		result = NULL;
	}

	match_assert(THIS_FILE, 576, ((result == NULL) && (iterator->index == NONE)) || ((result != NULL) && (iterator->index != NONE)));

	return result;
}

long data_last_index(s_data_array *data)
{
	long test;
	long index = NONE;

	match_assert(THIS_FILE, 587, data->valid);

	while ((test = data_next_index(data, index)) != NONE)
	{
		index = test;
	}

	return index;
}

long data_next_index(s_data_array *data, long index)
{
	long next_index;
	long absolute_index;
	long next_absolute_index;

	match_assert(THIS_FILE, 601, data->valid);

	next_index = NONE;
	absolute_index = index == NONE ? 0 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) + 1;
	next_absolute_index = data_next_absolute_index(data, absolute_index);

	if (next_absolute_index != NONE)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + next_absolute_index * data->size);

		next_index = BUILD_DATUM_INDEX(header->identifier, next_absolute_index);
	}

	return next_index;
}

long data_previous_index(s_data_array *data, long index)
{
	long prev_index = NONE;
	long absolute_index;

	data_verify(data);
	match_assert(THIS_FILE, 625, data->valid);

	absolute_index = index == NONE ? data->count - 1 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) - 1;

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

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

void *datum_try_and_get(s_data_array *data, long index)
{
	void *result = NULL;

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		match_assert(THIS_FILE, 661, data->valid);
		match_assert(THIS_FILE, 662, identifier || !TEST_FLAG(data->flags, _data_array_identifier_zero_invalid_bit));

		if (absolute_index >= 0 && absolute_index < data->maximum_count)
		{
			s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

			if (!DATUM_IS_FREE(header) && (!identifier || header->identifier == identifier))
			{
				result = header;
			}
		}
	}

	return result;
}

void *datum_get(s_data_array *data, long index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

	match_assert(THIS_FILE, 716, data->valid);
	match_assert(THIS_FILE, 717, identifier || !TEST_FLAG(data->flags, _data_array_identifier_zero_invalid_bit));

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + absolute_index * data->size);

		if (!DATUM_IS_FREE(header) && (!identifier || identifier == header->identifier))
		{
			return header;
		}
	}

	match_vassert(THIS_FILE, 733, index != NONE, csprintf(temporary, "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 735, false, csprintf(temporary, "%s index #%d (0x%x) is unused or changed", data->name, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), index));

	return NULL;
}

bool memory_is_set(void *memory, byte value, long length)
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

void data_verify(s_data_array const *data)
{
	match_assert(THIS_FILE, 794, data);

	if (data->signature == DATA_ARRAY_SIGNATURE &&
		data->maximum_count >= 0 &&
		data->count >= 0 &&
		data->count <= data->maximum_count &&
		data->first_possibly_free_absolute_index >= 0 &&
		data->first_possibly_free_absolute_index <= data->maximum_count &&
		data->actual_count >= 0 &&
		data->actual_count <= data->count &&
		(TEST_FLAG(data->flags, _data_array_disconnected_bit) || data->data))
	{
		if (k_data_verify_every_datum)
		{
			data_verify_slow(data);
		}
	}
	else
	{
		match_vassert(THIS_FILE, 810, false, csprintf(temporary, "%s data array @%p is bad or not allocated", data->name, data));
	}
}

static void data_verify_slow(s_data_array const *data)
{
	for (long index = 0; index < data->maximum_count; index++)
	{
		s_datum_header *header = (s_datum_header *)((byte *)data->data + index * data->size);

		if (DATUM_IS_FREE(header))
		{
			bool memory_is_bad_data_pattern = memory_is_set(header + 1, UNUSED_DATUM_PATTERN, data->size - sizeof(*header));

			match_vassert(THIS_FILE, 772, memory_is_bad_data_pattern,
				csprintf(temporary, "%s index #%d isn't as free as it should be (something is writing to an unused datum)", data->name, index));

			if (data->in_use_bit_vector)
			{
				match_assert(THIS_FILE, 776, !BIT_VECTOR_TEST_FLAG(data->in_use_bit_vector, index));
			}
		}
		else
		{
			if (data->in_use_bit_vector)
			{
				match_assert(THIS_FILE, 783, BIT_VECTOR_TEST_FLAG(data->in_use_bit_vector, index));
			}
		}
	}
}

static void datum_initialize(s_data_array *data, s_datum_header *header)
{
	byte *bytes;
	long byte_index;

	match_assert(THIS_FILE, 824, !IsBadReadPtr(data, sizeof(*data)));
	match_assert(THIS_FILE, 825, !IsBadReadPtr(header, data->size));

	bytes = (byte *)header;

	for (byte_index = sizeof(s_datum_header); byte_index < data->size; byte_index++)
	{
		match_vassert(THIS_FILE, 837, bytes[byte_index] == UNUSED_DATUM_PATTERN,
			csprintf(temporary, "%s index #%d isn't as free as it should be (something is writing to an unused datum)", data->name, (byte *)header - (byte *)data->data));
	}

	csmemset(header, 0, data->size);
	match_assert(THIS_FILE, 843, data->next_identifier != 0);
	header->identifier = data->next_identifier;
	data->next_identifier++;

	if (data->next_identifier == 0)
	{
		data->next_identifier = FIRST_DATUM_IDENTIFIER;
	}
}

void data_copy(s_data_array const *src, s_data_array *dst)
{
	long index;
	long size = src->size;

	match_assert(THIS_FILE, 860, src->size == dst->size);
	match_assert(THIS_FILE, 861, src->maximum_count == dst->maximum_count);

	/* an original bug: NONE is no valid absolute index, so this finds nothing and nothing is copied */
	for (index = data_next_absolute_index(src, NONE);
		index != NONE;
		index = data_next_absolute_index(src, index))
	{
		s_datum_header *src_datum = (s_datum_header *)((byte *)src->data + index * size);
		s_datum_header *dst_datum = (s_datum_header *)((byte *)dst->data + index * size);

		if (!DATUM_IS_FREE(dst_datum))
		{
			datum_delete(dst, BUILD_DATUM_INDEX(dst_datum->identifier, index));
		}

		if (!DATUM_IS_FREE(src_datum))
		{
			datum_new_at_index(dst, BUILD_DATUM_INDEX(src_datum->identifier, index));
			match_assert(THIS_FILE, 878, dst_datum->identifier == src_datum->identifier);
			csmemcpy(dst_datum, src_datum, size);
		}
	}
}

static void data_unprotect_all(s_data_array const *data)
{
	data_set_protection(data, data->maximum_count);
}

static void data_update_protection(s_data_array const *data)
{
	data_set_protection(data, data->count);
}

static void data_set_protection(s_data_array const *data, long unproteced_element_count)
{
	void *interior_start;
	long interior_count;
	void *read_write_start;
	long read_write_count;

	if (!TEST_FLAG(data->flags, _data_array_protection_bit))
	{
		/* this array is not protected */
	}
	else if (TEST_FLAG(data->flags, _data_array_can_disconnect_bit))
	{
		/* the memory of the datums is not the array's own */
	}
	else
	{
		void *no_access_start;
		long no_access_count;

		match_assert(THIS_FILE, 990, !TEST_FLAG(data->flags, _data_array_disconnected_bit));
		match_assert(THIS_FILE, 991, data->data);
		match_assert(THIS_FILE, 992, data->size > 0);
		match_assert(THIS_FILE, 993, data->maximum_count > 0);
		match_assert(THIS_FILE, 994, unproteced_element_count >= 0);
		match_assert(THIS_FILE, 995, unproteced_element_count <= data->maximum_count);

		build_interior_region(data->data, data->size * data->maximum_count, &interior_start, &interior_count);
		build_read_write_region(data->data, data->size * unproteced_element_count, interior_start, interior_count, &read_write_start, &read_write_count);

		no_access_start = offset_pointer(interior_start, read_write_count);
		no_access_count = interior_count - read_write_count;

		match_assert(THIS_FILE, 1009, interior_count >= read_write_count);

		memory_set_protection(no_access_start, no_access_count, _memory_protection_noaccess);
		memory_set_protection(read_write_start, read_write_count, _memory_protection_readwrite);
	}
}

static void build_interior_region(void *start, long count, void **interior_start_reference, long *interior_count_reference)
{
	unsigned long interior_start = ((unsigned long)start + (k_page_size - 1)) & ~(k_page_size - 1);
	long bytes_rounded_up = interior_start - (unsigned long)start;
	long interior_count = count;

	match_assert(THIS_FILE, 918, (bytes_rounded_up >= 0) && (bytes_rounded_up < k_page_size));

	interior_count -= bytes_rounded_up;
	interior_count = MAX(interior_count, 0);
	interior_count &= ~(k_page_size - 1);

	match_assert(THIS_FILE, 927, (interior_start & (k_page_size - 1)) == 0);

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
	read_write_count = (read_write_count + (k_page_size - 1)) & ~(k_page_size - 1);

	match_assert(THIS_FILE, 957, (interior_count + k_page_size) >= (read_write_count));

	read_write_count = MIN(read_write_count, interior_count);

	match_assert(THIS_FILE, 960, (read_write_start & (k_page_size - 1)) == 0);

	*read_write_start_reference = (void *)read_write_start;
	*read_write_count_reference = read_write_count;
}
