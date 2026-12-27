#ifndef __EDITOR_HELPERS_H__
#define __EDITOR_HELPERS_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"

/* ---------- types */

/* The names of c_sorted_element_map and of the functions are not known; m_sort_filter and m_element_to_order_map are. */

class c_tag_block_sort_filter
{
public:
	virtual bool sorts_before(long element_index0, long element_index1) = 0;
	virtual bool includes(long element_index) = 0;
};

/* the elements of a list which are shown, in their order */
class c_sorted_element_map
{
public:
	void build(long const &element_count, c_tag_block_sort_filter *sort_filter);

	long size() const;
	long get_order(long element_index) const;
	long get_element_index(long order) const;

private:
	array_template<long> m_element_to_order_map;
	array_template<long> m_order_to_element_map;
};

#endif // __EDITOR_HELPERS_H__
