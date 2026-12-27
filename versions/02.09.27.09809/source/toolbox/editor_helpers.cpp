/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/editor_helpers.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\toolbox\\editor_helpers.cpp"

/* ---------- types */

struct s_sort_filter_predicate
{
	s_sort_filter_predicate(c_tag_block_sort_filter *sort_filter) :
		m_sort_filter(sort_filter)
	{
		match_assert(THIS_FILE, 12, m_sort_filter);
	}

	bool operator()(long element_index0, long element_index1) const
	{
		return m_sort_filter->sorts_before(element_index0, element_index1);
	}

	c_tag_block_sort_filter *m_sort_filter;
};

/* ---------- code */

long c_sorted_element_map::size() const
{
	return m_order_to_element_map.count;
}

long c_sorted_element_map::get_order(long element_index) const
{
	return m_element_to_order_map.element(element_index);
}

long c_sorted_element_map::get_element_index(long order) const
{
	return m_order_to_element_map.element(order);
}

void c_sorted_element_map::build(long const &element_count, c_tag_block_sort_filter *sort_filter)
{
	m_order_to_element_map.resize(0);

	long count = element_count;
	for (long element_index = 0; element_index < count; element_index++)
	{
		if (sort_filter->includes(element_index))
		{
			m_order_to_element_map.new_element() = element_index;
		}
	}

	std::stable_sort(m_order_to_element_map.begin(), m_order_to_element_map.end(), s_sort_filter_predicate(sort_filter));

	m_element_to_order_map.resize_fill(element_count, 0);
	std::fill(m_element_to_order_map.begin(), m_element_to_order_map.end(), NONE);

	long order_count = m_order_to_element_map.count;
	for (long order_index = 0; order_index < order_count; order_index++)
	{
		long forward_map_index = m_order_to_element_map.element(order_index);

		if (forward_map_index != NONE)
		{
			match_assert(THIS_FILE, 66, m_element_to_order_map.is_valid_index(forward_map_index));
			m_element_to_order_map.element(forward_map_index) = order_index;
		}
	}
}
