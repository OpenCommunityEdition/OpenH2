#ifndef __UTILITY_WRAPPERS_H__
#define __UTILITY_WRAPPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

/* property_field_factory.cpp included this header by its full path. */
#ifndef UTILITY_WRAPPERS_H
#define UTILITY_WRAPPERS_H "e:\\h2v\\main\\source\\h2sapien\\utility_wrappers.h"
#endif

enum e_iterator_direction
{
	_iterator_direction_forward = 0,
	_iterator_direction_backward
};

/* ---------- types */

/* A dynamic_array whose elements have a type. Constructors and destructors of the elements are not called. */
template<typename t_type>
class dynamic_array_wrapper : public dynamic_array
{
public:
	typedef t_type *iterator;
	typedef t_type const *const_iterator;
	typedef t_type &reference;
	typedef t_type const &const_reference;

	dynamic_array_wrapper()
	{
		dynamic_array_new(this, sizeof(t_type));
	}

	dynamic_array_wrapper(dynamic_array_wrapper<t_type> const &other)
	{
		dynamic_array_new(this, sizeof(t_type));
		dynamic_array_resize(this, other.count);

		if (other.count)
		{
			csmemcpy(elements, other.elements, other.count * sizeof(t_type));
		}
	}

	~dynamic_array_wrapper()
	{
		dynamic_array_delete(this);
	}

	t_type &operator[](long index)
	{
		t_type *retval = get_element(index);

		match_assert(UTILITY_WRAPPERS_H, 119, retval);

		return *retval;
	}

	t_type const &operator[](long index) const
	{
		t_type const *retval = get_element(index);

		match_assert(UTILITY_WRAPPERS_H, 126, retval);

		return *retval;
	}

	t_type *get_element(long index) const
	{
		return (t_type *)dynamic_array_get_element(this, index, sizeof(t_type));
	}

	long add_element()
	{
		return dynamic_array_add_element(this);
	}

	void delete_element(long index)
	{
		dynamic_array_delete_element(this, index);
	}

	void swap_elements(dynamic_array_wrapper<t_type> &other)
	{
		dynamic_array_swap_elements(this, &other);
	}

	iterator begin()
	{
		return (iterator)elements;
	}

	const_iterator begin() const
	{
		return (const_iterator)elements;
	}

	iterator end()
	{
		return (iterator)elements + count;
	}

	const_iterator end() const
	{
		return (const_iterator)elements + count;
	}

	long size() const
	{
		return count;
	}

	bool resize(long new_count)
	{
		return dynamic_array_resize(this, new_count);
	}

	void push_back(t_type const &value)
	{
		(*this)[add_element()] = value;
	}

	void erase(iterator iter)
	{
		dynamic_array_delete_element(this, iter - begin());
	}
};

/* Goes through the flags of a vector that are set: next() is called before each of them. */
template<typename t_bit_vector>
class set_flag_iterator
{
public:
	set_flag_iterator(t_bit_vector const &new_flags, long new_direction = _iterator_direction_forward) :
		index(NONE),
		flags(&new_flags),
		direction(new_direction)
	{
	}

	void reset()
	{
		index = NONE;
	}

	long get_index() const
	{
		return index;
	}

	bool next()
	{
		switch (direction)
		{
		case _iterator_direction_forward:
			index = flags->next_set_flag(index);
			break;
		case _iterator_direction_backward:
			index = flags->prev_set_flag(index);
			break;
		default:
			match_unreachable(UTILITY_WRAPPERS_H, 244);
			break;
		}

		return index != NONE;
	}

private:
	long index;
	t_bit_vector const *flags;
	long direction;
};

#endif // __UTILITY_WRAPPERS_H__
