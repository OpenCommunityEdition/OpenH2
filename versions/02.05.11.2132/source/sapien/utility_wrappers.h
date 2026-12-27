#ifndef __UTILITY_WRAPPERS_H__
#define __UTILITY_WRAPPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- constants */

/* property_field_factory.cpp included this header by its full path. */
#ifndef UTILITY_WRAPPERS_H
#define UTILITY_WRAPPERS_H "..\\..\\source\\sapien\\utility_wrappers.h"
#endif

/* ---------- types */

/* A dynamic_array whose elements have a type. Constructors and destructors of the elements are not called. */
template<typename t_type>
struct dynamic_array_wrapper : public dynamic_array
{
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
		t_type *retval = (t_type *)dynamic_array_get_element(this, index, sizeof(t_type));

		match_assert(UTILITY_WRAPPERS_H, 120, retval);

		return *retval;
	}

	t_type const &operator[](long index) const
	{
		t_type const *retval = (t_type const *)dynamic_array_get_element(this, index, sizeof(t_type));

		match_assert(UTILITY_WRAPPERS_H, 127, retval);

		return *retval;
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

	void resize(long new_count)
	{
		dynamic_array_resize(this, new_count);
	}

	void push_back(t_type const &value)
	{
		(*this)[dynamic_array_add_element(this)] = value;
	}

	void erase(iterator iter)
	{
		dynamic_array_delete_element(this, iter - begin());
	}
};

#endif // __UTILITY_WRAPPERS_H__
