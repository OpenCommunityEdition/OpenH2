#ifndef __COUNTING_ITERATOR_H__
#define __COUNTING_ITERATOR_H__
#pragma once

/* ---------- headers */

#include <iterator>

/* ---------- types */

/* counts the numbers of a range without storing them */
class counting_iterator : public std::iterator<std::forward_iterator_tag, unsigned long, unsigned long>
{
public:
	counting_iterator(unsigned long value) :
		value(value)
	{
	}

	unsigned long const& operator*() const
	{
		return value;
	}

	counting_iterator& operator++()
	{
		++value;

		return *this;
	}

	counting_iterator operator++(int)
	{
		return counting_iterator(value++);
	}

	bool operator==(counting_iterator const& other) const
	{
		return value == other.value;
	}

	bool operator!=(counting_iterator const& other) const
	{
		return value != other.value;
	}

private:
	unsigned long value;
};

inline counting_iterator make_counting_iterator(unsigned long const& value)
{
	return counting_iterator(value);
}

#endif // __COUNTING_ITERATOR_H__
