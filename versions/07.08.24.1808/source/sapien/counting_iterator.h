#ifndef __COUNTING_ITERATOR_H__
#define __COUNTING_ITERATOR_H__
#pragma once

/* ---------- headers */

#include <iterator>

/* ---------- types */

/* An iterator over the numbers themselves, to fill a map of indices with std::copy. The names are ours. */
template<typename t_type>
class counting_iterator : public std::iterator<std::forward_iterator_tag, t_type>
{
public:
	counting_iterator(t_type new_value) :
		value(new_value)
	{
	}

	counting_iterator &operator++()
	{
		value++;

		return *this;
	}

	t_type const &operator*() const
	{
		return value;
	}

	bool operator!=(counting_iterator const &other) const
	{
		return value != other.value;
	}

private:
	t_type value;
};

/* static: property_field_block_index_handler and editor_facade each have a copy for long */
template<typename t_type>
static counting_iterator<t_type> make_counting_iterator(t_type const &value)
{
	return counting_iterator<t_type>(value);
}

#endif // __COUNTING_ITERATOR_H__
