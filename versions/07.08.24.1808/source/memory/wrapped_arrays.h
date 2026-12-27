#ifndef __WRAPPED_ARRAYS_H__
#define __WRAPPED_ARRAYS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"

/* ---------- constants */

#define WRAPPED_ARRAYS_H "e:\\h2v\\main\\source\\memory\\wrapped_arrays.h"

/* ---------- classes */

/* An array that is somewhere else. */
template<typename t_type>
class c_wrapped_array
{
public:
	c_wrapped_array(t_type *elements, long element_count) :
		m_elements(elements),
		m_element_count(element_count)
	{
		match_assert(WRAPPED_ARRAYS_H, 81, m_element_count>=0);
	}

	bool valid(long index) const
	{
		return index >= 0 && index < m_element_count;
	}

	t_type &operator[](long index)
	{
		match_assert(WRAPPED_ARRAYS_H, 87, valid(index));
		return m_elements[index];
	}

	long count(void) const
	{
		return m_element_count;
	}

private:
	t_type *m_elements;
	long m_element_count;
};

#endif // __WRAPPED_ARRAYS_H__
