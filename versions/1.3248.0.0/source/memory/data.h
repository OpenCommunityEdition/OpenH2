#pragma once

#include "cseries/cseries.h"

#define DATUM_INDEX_TO_ABSOLUTE_INDEX(index) ((index) & 0xFFFF)
#define DATUM_INDEX_TO_IDENTIFIER(index) ((index) >> 16)
#define BUILD_DATUM_INDEX(identifier, absolute_index) (((identifier) << 16) | (absolute_index))
#define DATUM_IS_FREE(header) ((header)->identifier == 0)

enum
{
	_data_array_can_disconnect_bit = 0,
	_data_array_disconnected_bit,
	_data_array_protection_bit,
	_data_array_verify_data_pattern_bit
};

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
	unsigned char alignment_bits;
	bool valid;
	unsigned short flags;
	unsigned long signature;
	c_allocation_base *allocation;
	long first_possibly_free_absolute_index;
	long count;
	long actual_count;
	short next_identifier;
	short isolated_next_identifier;
	__int64 data_ofs;
	__int64 in_use_bit_vector_ofs;
};

struct s_data_iterator
{
	s_data_array *data;
	long index;
	long absolute_index;
	unsigned long signature;
};

static_assert(sizeof(s_data_array) == 0x58, "s_data_array");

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
long datum_new_in_range(s_data_array *data, long minimum_index, long count_indices, bool isolated);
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

void *datum_get(s_data_array *data, long index);
void *datum_get_absolute(s_data_array *data, long absolute_index);
void data_verify(s_data_array const *data);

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
