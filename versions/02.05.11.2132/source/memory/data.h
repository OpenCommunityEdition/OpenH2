#ifndef __DATA_H__
#define __DATA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define DATUM_INDEX_TO_ABSOLUTE_INDEX(index) ((index) & 0xFFFF)
#define DATUM_INDEX_TO_IDENTIFIER(index) ((index) >> 16)
#define BUILD_DATUM_INDEX(identifier, absolute_index) ((absolute_index) | ((identifier) << 16))
#define DATUM_IS_FREE(header) ((header)->identifier == 0)

#ifdef DEBUG
#define DATUM_GET(data, index, type) ((type *)datum_get(data, index))
#else
#define DATUM_GET(array, index, type) (&((type *)(array)->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(index)])
#endif

enum
{
	_data_array_identifier_zero_invalid_bit = 0,
	_data_array_can_disconnect_bit,
	_data_array_disconnected_bit,
	_data_array_protection_bit
};

/* ---------- types */

struct s_datum_header
{
	short identifier;
};

struct s_data_array
{
	char name[32];
	long maximum_count;
	long size;
	bool valid;
	short flags;
	unsigned long signature;
	long first_possibly_free_absolute_index;
	long count;
	long actual_count;
	short next_identifier;
	void *data;
	unsigned long *in_use_bit_vector;
};

struct s_data_iterator
{
	s_data_array *data;
	long index;
	long absolute_index;
#ifdef DEBUG
	unsigned long signature;
#endif
};

/* ---------- prototypes */

s_data_array *data_new_disconnected(char const *name, long maximum_count, long size);
s_data_array *data_new_with_allocator(char const *name, long maximum_count, long size, void *(*allocator)(unsigned int size));
long data_allocation_size(long maximum_count, long size);
void data_connect(s_data_array *data, long maximum_count, void *datums);
void data_disconnect(s_data_array *data);
void data_initialize(s_data_array *data, char const *name, long maximum_count, long size);
void data_dispose_with_deallocator(s_data_array *data, void (*deallocator)(void *pointer));
void data_make_valid(s_data_array *data);
void data_make_invalid(s_data_array *data);
long datum_new_at_index(s_data_array *data, long index);
long datum_new(s_data_array *data);
void datum_delete(s_data_array *data, long index);
void data_delete_all(s_data_array *data);
void data_iterator_begin(s_data_iterator *iterator, s_data_array *data);
void *data_iterator_next(s_data_iterator *iterator);
long data_last_index(s_data_array *data);
long data_next_index(s_data_array *data, long index);
long data_previous_index(s_data_array *data, long index);
void *datum_try_and_get(s_data_array *data, long index);
void *datum_get(s_data_array *data, long index);
void data_verify(s_data_array const *data);
void data_copy(s_data_array const *src, s_data_array *dst);

/* ---------- inline code */

inline s_data_array *data_new(char const *name, long maximum_count, long size)
{
	s_data_array *data = data_new_with_allocator(name, maximum_count, size, NULL);

	return data;
}

inline void data_dispose(s_data_array *data)
{
	data_dispose_with_deallocator(data, NULL);
}

inline void datum_clear(void *datum, long size)
{
	csmemset((byte *)datum + sizeof(s_datum_header), 0, size - sizeof(s_datum_header));
}

/* ---------- templates */

template<typename t_type>
class c_data_iterator
{
public:
	void begin(s_data_array *data)
	{
		data_iterator_begin(&m_iterator, data);
	}

	bool next()
	{
		m_datum = (t_type *)data_iterator_next(&m_iterator);
		return m_datum != NULL;
	}

	t_type *get_datum()
	{
		return m_datum;
	}

	long get_index()
	{
		return m_iterator.index;
	}

	t_type *m_datum;
	s_data_iterator m_iterator;
};

#endif // __DATA_H__
