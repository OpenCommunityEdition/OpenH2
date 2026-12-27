#ifndef __VISIBILITY_COLLECTION_COLLECTION_H__
#define __VISIBILITY_COLLECTION_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"

/* ---------- constants */

#define VISIBILITY_COLLECTION_COLLECTION_H "e:\\h2v\\main\\source\\visibility\\visibility_collection_collection.h"

/* the flags of an item of a c_index_collection */
enum
{
	_visible_item_not_rendered_bit = 0,
	_visible_item_sky_bit = 9,
	_visible_item_in_planar_fog_bit,
	_visible_item_fully_visible_bit,
	_visible_item_lit_bit,
	_visible_item_shadow_casting_bit,
	_visible_item_in_far_bit,
	_visible_item_in_near_bit
};

/* ---------- types */

class c_index_collection
{
public:
	c_index_collection(long max_count);
	~c_index_collection();

	long collection_next_item();
	long get_item(short index);
	unsigned long *get_bitvector(short index);
	short get_region_cluster_memory_index(short index);
	bool add_to_collection(long item, short flags, unsigned long *bitvector, short region_cluster_memory_index);
	void clear_collection();
	long *get_array();
	void function_iterator(void (*function)(long, short), long unused, long flags);
	short contains_index(long item);
	void swap_item(short first_index, short second_index);

	short const get_count()
	{
		return m_count;
	}

	short const get_flags(short index)
	{
		match_assert(VISIBILITY_COLLECTION_COLLECTION_H, 39, index>=0 && index<m_count);

		return m_flags[index];
	}

	void set_flags(short index, short flags)
	{
		match_assert(VISIBILITY_COLLECTION_COLLECTION_H, 41, index>=0 && index<m_count);

		m_flags[index] = flags;
	}

private:
	long m_max_count;
	unsigned short m_count;
	short m_current_index;
	word *m_flags;
	long *m_items;
	unsigned long **m_bitvectors;
	short *m_region_cluster_memory_indices;
};

#endif // __VISIBILITY_COLLECTION_COLLECTION_H__
