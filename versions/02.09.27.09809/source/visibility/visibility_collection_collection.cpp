/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"

#ifndef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\visibility\\visibility_collection_collection.cpp"

enum
{
	k_overflows_between_error_messages = 256
};

/* ---------- public code */

c_index_collection::c_index_collection(long max_count)
{
	match_assert(THIS_FILE, 21, max_count<(SHORT_MAX-1));

	m_items = new long[max_count];
	m_flags = new word[max_count];
	m_max_count = max_count;
	m_bitvectors = new unsigned long *[max_count];
	m_region_cluster_memory_indices = new short[max_count];
}

c_index_collection::~c_index_collection()
{
	delete[] m_flags;
	m_flags = NULL;
	delete[] m_items;
	m_items = NULL;
	delete[] m_bitvectors;
	m_bitvectors = NULL;
	delete[] m_region_cluster_memory_indices;
	m_region_cluster_memory_indices = NULL;
}

long c_index_collection::collection_next_item()
{
	m_current_index++;

	return m_current_index < m_count ? m_items[m_current_index] : NONE;
}

long c_index_collection::get_item(short index)
{
	match_assert(THIS_FILE, 47, index>=0 && index<m_count);

	return m_items[index];
}

unsigned long *c_index_collection::get_bitvector(short index)
{
	match_assert(THIS_FILE, 53, index>=0 && index<m_count);

	return m_bitvectors[index];
}

short c_index_collection::get_region_cluster_memory_index(short index)
{
	match_assert(THIS_FILE, 60, index>=0 && index<m_count);

	return m_region_cluster_memory_indices[index];
}

bool c_index_collection::add_to_collection(long item, short flags, unsigned long *bitvector, short region_cluster_memory_index)
{
	static bool x_report_overflow = true;
	static long x_overflow_count = 0;
	bool added = false;

	if (m_count < m_max_count - 1)
	{
		m_items[m_count] = item;
		m_flags[m_count] = flags;
		m_bitvectors[m_count] = bitvector;
		m_region_cluster_memory_indices[m_count] = region_cluster_memory_index;
		m_count++;
		added = true;
	}
	else if (x_report_overflow)
	{
		error(_error_silent, "overflowed visibility index collection count %d", m_max_count);
		x_report_overflow = false;
	}
	else if (x_overflow_count++ > k_overflows_between_error_messages)
	{
		x_report_overflow = true;
		x_overflow_count = 0;
	}

	return added;
}

void c_index_collection::clear_collection()
{
	m_count = 0;
}

long *c_index_collection::get_array()
{
	return m_items;
}

void c_index_collection::function_iterator(void (*function)(long, short), long unused, long flags)
{
	short flags_mask = (short)flags;

	for (long index = 0; index < m_count; index++)
	{
		if ((flags_mask & m_flags[index]) || (flags & 0xFFFF) == 0xFFFF)
		{
			function(m_items[index], (short)flags);
		}
	}
}

short c_index_collection::contains_index(long item)
{
	for (long index = 0; index < m_count; index++)
	{
		if (m_items[index] == item)
		{
			return (short)index;
		}
	}

	return NONE;
}

void c_index_collection::swap_item(short first_index, short second_index)
{
	long temp_index = m_items[first_index];
	m_items[first_index] = m_items[second_index];
	m_items[second_index] = temp_index;

	short temp_flags = m_flags[first_index];
	m_flags[first_index] = m_flags[second_index];
	m_flags[second_index] = temp_flags;

	unsigned long *temp_bitvector = m_bitvectors[first_index];
	m_bitvectors[first_index] = m_bitvectors[second_index];
	m_bitvectors[second_index] = temp_bitvector;

	short temp_region_cluster_memory_index = m_region_cluster_memory_indices[first_index];
	m_region_cluster_memory_indices[first_index] = m_region_cluster_memory_indices[second_index];
	m_region_cluster_memory_indices[second_index] = temp_region_cluster_memory_index;
}
