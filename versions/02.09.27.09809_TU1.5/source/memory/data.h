#ifndef __DATA_H__
#define __DATA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define DATUM_INDEX_TO_ABSOLUTE_INDEX(index) ((index) & 0xFFFF)
#define DATUM_INDEX_TO_IDENTIFIER(index) ((index) >> 16)
#define BUILD_DATUM_INDEX(identifier, absolute_index) (((identifier) << 16) | (absolute_index))
#define DATUM_IS_FREE(header) ((header)->identifier == 0)

#ifdef DEBUG
#define DATUM_GET(data, index, type) ((type *)datum_get(data, index))
#define DATUM_GET_ABSOLUTE(data, absolute_index, type) ((type *)datum_get_absolute(data, absolute_index))
#else
#define datum_get(array, index) ((void *)((byte *)(array)->data + DATUM_INDEX_TO_ABSOLUTE_INDEX(index) * (array)->size))
#define datum_get_absolute(array, absolute_index) ((void *)((byte *)(array)->data + (absolute_index) * (array)->size))
#define DATUM_GET(array, index, type) (&((type *)(array)->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(index)])
#define DATUM_GET_ABSOLUTE(array, absolute_index, type) (&((type *)(array)->data)[absolute_index])
#endif

enum
{
	_data_array_can_disconnect_bit = 0,
	_data_array_disconnected_bit,
	_data_array_protection_bit,
	_data_array_verify_data_pattern_bit
};

/* ---------- macros */

#ifndef DEBUG
// Release versions leave out where the allocation was made, in the calls as in the function itself.
#define data_new(name, maximum_count, size, alignment_bits, file, line, allocation) data_new(name, maximum_count, size, alignment_bits, allocation)
#define data_new_disconnected(name, maximum_count, size, alignment_bits, file, line, allocation) data_new_disconnected(name, maximum_count, size, alignment_bits, allocation)
#define data_dispose(data, file, line) data_dispose(data)
#define data_verify(data) ((void)0)
#endif

/* ---------- forward declarations */

class c_allocation_base;
class c_persist_stream;
class c_datum_persister;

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
	byte alignment_bits;
	bool valid;
	word flags;
	unsigned long signature;
	c_allocation_base *allocation;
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

s_data_array *data_new(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation);
s_data_array *data_new_disconnected(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation);
void data_dispose(s_data_array *data, char const *source_file, long source_line);
long data_allocation_size(long maximum_count, long size, long alignment_bits);
void data_initialize(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation);
void data_connect(s_data_array *data, long maximum_count, void *datums);
void data_disconnect(s_data_array *data);
void data_make_valid(s_data_array *data);
void data_make_invalid(s_data_array *data);
void data_copy(s_data_array const *src, s_data_array *dst);
long data_persist_compact_size(s_data_array const *data);
bool data_persist(s_data_array const *data, c_persist_stream *persist_stream, c_datum_persister *persister);
bool data_restore(s_data_array *data, c_persist_stream *persist_stream, c_datum_persister *persister);
void data_delete_all(s_data_array *data);
long datum_new(s_data_array *data);
long datum_new_at_index(s_data_array *data, long requested_index);
long datum_new_at_absolute_index(s_data_array *data, long absolute_index);
void datum_delete(s_data_array *data, long index);
void *datum_try_and_get(s_data_array const *data, long index);
void *datum_try_and_get_unsafe(s_data_array const *data, long index);
void *datum_try_and_get_absolute(s_data_array const *data, long absolute_index);
long datum_absolute_index_to_index(s_data_array *data, long absolute_index);
void data_iterator_begin(s_data_iterator *iterator, s_data_array *data);
void *data_iterator_next(s_data_iterator *iterator);
long data_next_index(s_data_array *data, long index);
long data_last_index(s_data_array *data);
long data_previous_index(s_data_array *data, long index);

#ifdef DEBUG
void *datum_get(s_data_array *data, long index);
void *datum_get_absolute(s_data_array *data, long absolute_index);
void data_verify(s_data_array const *data);
#endif

/* ---------- inline code */

inline void datum_clear(void *datum, long size)
{
	csmemset(offset_pointer(datum, sizeof(s_datum_header)), 0, size - sizeof(s_datum_header));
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

	t_type *get_datum() const
	{
		return m_datum;
	}

	long get_index() const
	{
		return m_iterator.index;
	}

	short get_absolute_index() const
	{
		return (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(m_iterator.index);
	}

	t_type *m_datum;
	s_data_iterator m_iterator;
};

#endif // __DATA_H__
