#pragma once

#include "cseries/cseries.h"

#define STATIC_ARRAYS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h"

template<typename t_type, long k_maximum_count>
class c_static_array
{
public:
	bool valid(long index) const
	{
		return index >= 0 && index < k_maximum_count;
	}

	t_type &operator[](long index)
	{
		match_assert(STATIC_ARRAYS_H, 32, valid(index));
		return m_data[index];
	}

private:
	t_type m_data[k_maximum_count];
};

template<typename t_type, long k_maximum_count>
class c_static_stack
{
public:
	void clear()
	{
		m_count = 0;
	}

	long count() const
	{
		return m_count;
	}

	bool valid() const
	{
		return m_count >= 0 && m_count <= k_maximum_count;
	}

	bool valid(long index) const
	{
		match_assert(STATIC_ARRAYS_H, 85, valid());
		return index >= 0 && index < m_count;
	}

	bool empty() const
	{
		match_assert(STATIC_ARRAYS_H, 86, valid());
		return m_count == 0;
	}

	bool full() const
	{
		match_assert(STATIC_ARRAYS_H, 87, valid());
		return m_count == k_maximum_count;
	}

	long push()
	{
		match_assert(STATIC_ARRAYS_H, 89, !full());
		return m_count++;
	}

	long top() const
	{
		match_assert(STATIC_ARRAYS_H, 92, !empty());
		return m_count - 1;
	}

	t_type *get(long index)
	{
		match_assert(STATIC_ARRAYS_H, 97, valid(index));
		return &m_elements[index];
	}

	t_type *get_top()
	{
		return get(top());
	}

private:
	long m_count;
	t_type m_elements[k_maximum_count];
};

template<typename t_type, typename t_storage, long k_maximum_count>
class c_flags
{
public:
	c_flags() : m_flags(0)
	{
	}

	void clear()
	{
		m_flags = 0;
	}

	bool valid_bit(t_type bit) const
	{
		return bit >= 0 && bit < k_maximum_count;
	}

	bool test(t_type bit) const
	{
		match_assert(STATIC_ARRAYS_H, 1454, valid_bit(bit));
		return (m_flags & ((t_storage)1 << bit)) != 0;
	}

	void set(t_type bit, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 1477, valid_bit(bit));
		if (value)
		{
			m_flags |= ((t_storage)1 << bit);
		}
		else
		{
			m_flags &= ~((t_storage)1 << bit);
		}
	}

	c_flags(t_storage flags) noexcept :
		m_flags(flags)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h", 1588, valid());
	}

	bool valid(void) const
	{
		return (m_flags & ~MASK(k_maximum_count)) == 0;
	}

private:
	t_storage m_flags;
};
