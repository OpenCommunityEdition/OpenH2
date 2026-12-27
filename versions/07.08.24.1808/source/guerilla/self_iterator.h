#ifndef __SELF_ITERATOR_H__
#define __SELF_ITERATOR_H__
#pragma once

/* ---------- headers */

#include <iterator>

/* ---------- types */

/* an iterator over consecutive numbers, whose elements are the numbers themselves */
template<class t_type>
class self_iterator : public std::iterator<std::input_iterator_tag, t_type>
{
public:
	self_iterator(t_type value) :
		m_value(value)
	{
	}

	t_type& operator*()
	{
		return m_value;
	}

	self_iterator& operator++()
	{
		++m_value;

		return *this;
	}

	bool operator==(const self_iterator& other) const
	{
		return m_value == other.m_value;
	}

	bool operator!=(const self_iterator& other) const
	{
		return m_value != other.m_value;
	}

private:
	t_type m_value;
};

/* own name */
template<class t_type>
inline self_iterator<t_type> make_self_iterator(const t_type& value)
{
	return self_iterator<t_type>(value);
}

#endif // __SELF_ITERATOR_H__
