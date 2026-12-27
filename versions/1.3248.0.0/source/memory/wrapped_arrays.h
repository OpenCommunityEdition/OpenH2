#pragma once

#include "cseries/cseries.h"

#define WRAPPED_ARRAYS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"

template<typename t_type>
class c_wrapped_array
{
public:
	bool valid_index(long index) const
	{
		return (unsigned long)index < (unsigned long)m_element_count;
	}

	t_type &operator[](long index)
	{
		match_assert(WRAPPED_ARRAYS_H, 34, valid_index(index));
		return m_elements[index];
	}

	t_type const &operator[](long index) const
	{
		match_assert(WRAPPED_ARRAYS_H, 40, valid_index(index));
		return m_elements[index];
	}

	t_type *get_element(long index)
	{
		match_assert(WRAPPED_ARRAYS_H, 66, valid_index(index));
		return &m_elements[index];
	}

	void clear()
	{
		m_elements = NULL;
		m_element_count = 0;
	}

	long count(void) const
	{
		return m_element_count;
	}

	t_type *begin(void) const
	{
		return m_elements;
	}

private:
	long m_element_count;
	t_type *m_elements;
};
