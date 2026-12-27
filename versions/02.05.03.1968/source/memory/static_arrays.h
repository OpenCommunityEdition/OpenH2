#ifndef __STATIC_ARRAYS_H__
#define __STATIC_ARRAYS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- constants */

#define STATIC_ARRAYS_H "..\\..\\source\\memory\\static_arrays.h"

/* ---------- types */

template<typename t_type, typename t_storage_type, long k_maximum_count>
class c_flags_no_init
{
public:
	void clear()
	{
		m_flags = 0;
	}

	void set_all()
	{
		/* an original bug: this sets one bit too many, and valid() is false after it */
		m_flags = MASK(k_maximum_count + 1);
	}

	bool valid_bit(t_type bit) const
	{
		bool result = bit >= 0 && bit < k_maximum_count;

		return result;
	}

	bool test(t_type bit) const
	{
		match_assert(STATIC_ARRAYS_H, 585, valid_bit(bit));

		bool result = TEST_FLAG(m_flags, bit);

		return result;
	}

	void set(t_type bit, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 608, valid_bit(bit));

		if (value)
		{
			m_flags |= FLAG(bit);
		}
		else
		{
			m_flags &= ~FLAG(bit);
		}
	}

	void toggle(t_type bit)
	{
		match_assert(STATIC_ARRAYS_H, 626, valid_bit(bit));

		m_flags ^= FLAG(bit);
	}

	bool valid() const
	{
		bool result = (m_flags >> k_maximum_count) == 0;

		return result;
	}

	bool operator==(c_flags_no_init const &other) const
	{
		return m_flags == other.m_flags;
	}

private:
	t_storage_type m_flags;
};

template<typename t_type, typename t_storage_type, long k_maximum_count>
class c_flags : public c_flags_no_init<t_type, t_storage_type, k_maximum_count>
{
public:
	c_flags()
	{
		clear();
	}
};

template<long k_maximum_count>
class c_static_flags
{
public:
	c_static_flags()
	{
	}

	c_static_flags(long count, byte value)
	{
		fill(count, value);
	}

	void fill(long count, byte value)
	{
		match_assert(STATIC_ARRAYS_H, 714, count>=0 && count<=k_maximum_count);

		csmemset(m_flags, value, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
	}

	void clear()
	{
		csmemset(m_flags, 0, sizeof(m_flags));
	}

	void set_all()
	{
		csmemset(m_flags, -1, sizeof(m_flags));
	}

	void copy(c_static_flags const *source)
	{
		csmemcpy(m_flags, source->m_flags, sizeof(m_flags));
	}

	void and(c_static_flags const *vector_a)
	{
		match_assert(STATIC_ARRAYS_H, 851, vector_a);

		long word_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
		for (long i = 0; i < word_count; i++)
		{
			m_flags[i] = m_flags[i] & vector_a->m_flags[i];
		}
	}

	void set(long index, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 725, index>=0 && index<k_maximum_count);

		BIT_VECTOR_SET_FLAG(m_flags, index, value);
	}

	bool test(long index) const;

private:
	unsigned long m_flags[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count)];
};

template<long k_maximum_count>
bool c_static_flags<k_maximum_count>::test(long index) const
{
	match_assert(STATIC_ARRAYS_H, 733, index>=0 && index<k_maximum_count);

	return BIT_VECTOR_TEST_FLAG(m_flags, index);
}

#endif // __STATIC_ARRAYS_H__
