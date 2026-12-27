#ifndef __STATIC_ARRAYS_H__
#define __STATIC_ARRAYS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "text/unicode.h"

#include <stdarg.h>
#include <string.h>

/* ---------- constants */

#define STATIC_ARRAYS_H "e:\\h2v\\main\\source\\memory\\static_arrays.h"

/* ---------- prototypes */

/* as in winnls.h and winbase.h, for the files that do not include windows.h */
extern "C" __declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int code_page, unsigned long flags, wchar_t const *wide_string, int wide_length, char *string, int length, char const *default_character, int *used_default_character);
extern "C" __declspec(dllimport) void __stdcall RaiseException(unsigned long exception_code, unsigned long exception_flags, unsigned long argument_count, unsigned long const *arguments);

/* ---------- globals */

/* invalid flags raise an exception in place of an assertion; the name is not known */
extern bool g_invalid_flags_raise_exception;

/* ---------- types */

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
		match_assert(STATIC_ARRAYS_H, 20, valid(index));

		return m_data[index];
	}

	t_type const &operator[](long index) const
	{
		match_assert(STATIC_ARRAYS_H, 19, valid(index));

		return m_data[index];
	}

	t_type *get_elements()
	{
		return m_data;
	}

	long get_count() const
	{
		return k_maximum_count;
	}

	long get_total_element_size() const
	{
		return sizeof(m_data);
	}

	void set_all(t_type value)
	{
		for (long index = 0; index < k_maximum_count; index++)
		{
			m_data[index] = value;
		}
	}

private:
	t_type m_data[k_maximum_count];
};

/* The original has one more class here: its operator[] asserts on line 38, and the copy of a value to all elements takes a reference. Only the model groups of render_visible_geometry.h use it. The names are guesses. */
template<typename t_type, long k_maximum_count>
class c_static_structure_array
{
public:
	bool valid(long index) const
	{
		return index >= 0 && index < k_maximum_count;
	}

	t_type &operator[](long index)
	{
		match_assert(STATIC_ARRAYS_H, 38, valid(index));

		return m_data[index];
	}

	void set_all(t_type const &value)
	{
		for (long index = 0; index < k_maximum_count; index++)
		{
			m_data[index] = value;
		}
	}

private:
	t_type m_data[k_maximum_count];
};

template<typename t_type, long k_maximum_count>
class c_static_stack
{
public:
	c_static_stack() :
		m_count(0)
	{
	}

	void clear()
	{
		m_count = 0;
	}

	long count() const
	{
		return m_count;
	}

	bool empty() const
	{
		match_assert(STATIC_ARRAYS_H, 57, valid());

		return m_count == 0;
	}

	bool full() const
	{
		match_assert(STATIC_ARRAYS_H, 58, valid());

		return m_count == k_maximum_count;
	}

	long push()
	{
		match_assert(STATIC_ARRAYS_H, 59, !full());

		return m_count++;
	}

	void push_back(t_type const &element)
	{
		*get(push()) = element;
	}

	void pop()
	{
		match_assert(STATIC_ARRAYS_H, 61, !empty());

		m_count--;
	}

	long top() const
	{
		match_assert(STATIC_ARRAYS_H, 62, !empty());

		return m_count - 1;
	}

	t_type const *get(long index) const
	{
		match_assert(STATIC_ARRAYS_H, 64, index>=0 && index<m_count && m_count<=k_maximum_count);

		return &m_elements[index];
	}

	t_type *get(long index)
	{
		match_assert(STATIC_ARRAYS_H, 65, index>=0 && index<m_count && m_count<=k_maximum_count);

		return &m_elements[index];
	}

	t_type *get_top()
	{
		return get(top());
	}

	t_type *get_elements()
	{
		return m_elements;
	}

	bool valid() const
	{
		return m_count >= 0 && m_count <= k_maximum_count;
	}

private:
	long m_count;
	t_type m_elements[k_maximum_count];
};

template<typename t_type, long k_maximum_count>
class c_static_stack_allocator
{
public:
	c_static_stack_allocator()
	{
		m_count = 0;
	}

	long count() const
	{
		return m_count;
	}

	long remaining() const
	{
		return k_maximum_count - count();
	}

	t_type *allocate(long count)
	{
		match_assert(STATIC_ARRAYS_H, 89, remaining()>=count);

		t_type *result = &m_elements[m_count];
		m_count = m_count + count;

		return result;
	}

	t_type *reallocate(t_type *elements, long count)
	{
		deallocate(elements);

		return allocate(count);
	}

	void deallocate(t_type *elements)
	{
		long index = elements - m_elements;

		match_assert(STATIC_ARRAYS_H, 91, index>=0&&index<m_count);

		m_count = index;
	}

private:
	long m_count;
	t_type m_elements[k_maximum_count];
};

template<typename t_type, typename t_storage_type, long k_minimum_value, long k_maximum_value_plus_one>
class c_enum
{
public:
	c_enum &operator=(t_type value)
	{
		m_value = (t_storage_type)value;

		return *this;
	}

	operator t_type() const
	{
		return (t_type)m_value;
	}

	bool operator==(t_type value) const
	{
		return value == (t_type)m_value;
	}

	bool in_range() const
	{
		return m_value >= k_minimum_value && m_value < k_maximum_value_plus_one;
	}

	void set_raw_value(t_storage_type value)
	{
		m_value = value;
	}

private:
	t_storage_type m_value;
};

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
		match_assert(STATIC_ARRAYS_H, 623, valid_bit(bit));

		bool result = TEST_FLAG(m_flags, bit);

		return result;
	}

	bool test_range(t_type start_bit, t_type end_bit) const
	{
		match_assert(STATIC_ARRAYS_H, 634, valid_bit(start_bit) && valid_bit(end_bit) && (start_bit <= end_bit));

		unsigned long mask = MASK(end_bit + 1 - start_bit) << start_bit;
		bool result = TEST_MASK(m_flags, mask);

		return result;
	}

	void set(t_type bit, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 646, valid_bit(bit));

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
		match_assert(STATIC_ARRAYS_H, 664, valid_bit(bit));

		m_flags ^= FLAG(bit);
	}

	bool valid() const
	{
		bool result = (m_flags >> (k_maximum_count - 1)) <= 1;

		return result;
	}

	bool operator==(c_flags_no_init const &other) const
	{
		return m_flags == other.m_flags;
	}

	t_storage_type get_unsafe() const
	{
		return m_flags;
	}

	/* whether set_unsafe would accept these */
	bool valid_flags(t_storage_type flags) const
	{
		return (flags >> (k_maximum_count - 1)) <= 1;
	}

	void set_unsafe(t_storage_type flags)
	{
		m_flags = flags;

#ifdef TAG_BUILD
		if (g_invalid_flags_raise_exception)
		{
			if (!valid())
			{
				if (is_debugger_present())
				{
					debug_break();
				}

				RaiseException(0xC1000011, 0, 0, NULL);
			}
		}
		else
		{
			match_assert(STATIC_ARRAYS_H, 727, (valid()));
		}
#else
		match_assert(STATIC_ARRAYS_H, 731, valid());
#endif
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
		match_assert(STATIC_ARRAYS_H, 770, count>=0 && count<=k_maximum_count);

		csmemset(m_flags, value, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
	}

	void clear()
	{
		csmemset(m_flags, 0, sizeof(m_flags));
	}

	void clear_range(long count)
	{
		match_assert(STATIC_ARRAYS_H, 887, (count >= 0) && (count <= k_maximum_count));

		csmemset(m_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
	}

	void set_all()
	{
		csmemset(m_flags, -1, sizeof(m_flags));
	}

	void set_range(long count)
	{
		match_assert(STATIC_ARRAYS_H, 876, (count >= 0) && (count <= k_maximum_count));

		csmemset(m_flags, -1, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
	}

	void and_range(c_static_flags const *vector_a, c_static_flags const *vector_b, long count)
	{
		unsigned long const *bits_a = vector_a->get_bits_direct();
		unsigned long const *bits_b = vector_b->get_bits_direct();

		match_assert(STATIC_ARRAYS_H, 843, (count >= 0) && (count <= k_maximum_count));

		for (long long_index = 0; long_index < BIT_VECTOR_SIZE_IN_LONGS(count); long_index++)
		{
			m_flags[long_index] = bits_a[long_index] & bits_b[long_index];
		}
	}

	void copy(c_static_flags const *vector_a)
	{
		match_assert(STATIC_ARRAYS_H, 898, vector_a);

		csmemcpy(m_flags, vector_a->m_flags, sizeof(m_flags));
	}

	void and(c_static_flags const *vector_a)
	{
		match_assert(STATIC_ARRAYS_H, 909, vector_a);

		long word_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
		for (long i = 0; i < word_count; i++)
		{
			m_flags[i] = m_flags[i] & vector_a->m_flags[i];
		}
	}

	void invert_bits()
	{
		long word_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
		for (long i = 0; i < word_count; i++)
		{
			m_flags[i] = ~m_flags[i];
		}

		/* an original bug: this should be k_maximum_count, so too many bits of the last long are cleared */
		long remaining_bits = word_count & (LONG_BITS - 1);
		unsigned long mask = 0xffffffff;
		if (remaining_bits > 0)
		{
			mask >>= LONG_BITS - remaining_bits;
		}

		m_flags[word_count - 1] = m_flags[word_count - 1] & mask;
	}

	void keep_range(long count)
	{
		match_assert(STATIC_ARRAYS_H, 958, count>=0 && count<=k_maximum_count);

		long last_flag = BIT_VECTOR_SIZE_IN_LONGS(count) - 1;
		long flag_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
		for (long flag_index = last_flag + 1; flag_index < flag_count; flag_index++)
		{
			match_assert(STATIC_ARRAYS_H, 965, flag_index >= 0 && flag_index < _countof(m_flags));

			m_flags[flag_index] = 0;
		}

		long remaining_bits = count & (LONG_BITS - 1);
		long mask = NONE;
		if (remaining_bits > 0)
		{
			mask >>= LONG_BITS - remaining_bits;

			match_assert(STATIC_ARRAYS_H, 975, last_flag >=0 && last_flag < _countof(m_flags));

			m_flags[last_flag] = m_flags[last_flag] & mask;
		}
	}

	bool is_clear() const
	{
		bool result = true;
		long word_count = BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count);
		for (long i = 0; i < word_count; i++)
		{
			result = result & (m_flags[i] == 0);
		}

		return result;
	}

	void set(long index, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 781, index>=0 && index<k_maximum_count);

		BIT_VECTOR_SET_FLAG(match_assert_return(STATIC_ARRAYS_H, 782, m_flags), index, value);
	}

	bool test(long index) const;

	unsigned long const *get_bits_direct() const
	{
		return m_flags;
	}

	void set_bits_direct_destructive(long count, unsigned long const *bits)
	{
		match_assert(STATIC_ARRAYS_H, 813, IN_RANGE(count, 0, k_maximum_count));

		csmemcpy(m_flags, bits, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
	}

	long highest_bit_set_in_range(long count) const
	{
		match_assert(STATIC_ARRAYS_H, 1033, count>=0 && count<=k_maximum_count);

		return bit_vector_highest_bit_set(m_flags, count);
	}

	long count_bits_set() const
	{
		return bit_vector_count_bits(m_flags, k_maximum_count);
	}

	unsigned long *get_writable_bits_direct()
	{
		return m_flags;
	}

	static long const MAX_COUNT = k_maximum_count;

private:
	unsigned long m_flags[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_count)];
};

/* Not marked inline: some callers of the original call it. */
template<long k_maximum_count>
bool c_static_flags<k_maximum_count>::test(long index) const
{
	match_assert(STATIC_ARRAYS_H, 789, index>=0 && index<k_maximum_count);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(STATIC_ARRAYS_H, 791, m_flags), index);
}

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	c_static_string(char const *string)
	{
		set(string);
	}

	c_static_string(wchar_t const *string)
	{
		set(string);
	}

	void clear()
	{
		m_string[0] = '\0';
	}

	bool is_empty() const
	{
		bool empty = m_string[0] == '\0';

		return empty;
	}

	bool is_equal(char const *string) const
	{
		bool equal = strcmp_debug(m_string, string) == 0;

		return equal;
	}

	long length() const
	{
		return csstrnlen(m_string, k_maximum_count - 1);
	}

	char const *get_string() const
	{
		return m_string;
	}

	operator char const *() const
	{
		return m_string;
	}

	long index_of(char const *string) const
	{
		return next_index_of(string, 0);
	}

	long next_index_of(char const *string, long index) const
	{
		long result = NONE;

		match_assert(STATIC_ARRAYS_H, 430, string);

		if (index >= 0 && index < length())
		{
			char const *substring = strstr(&m_string[index], string);
			if (substring != NULL)
			{
				result = substring - get_string();
			}
		}

		return result;
	}

	bool substring(long index, long count, c_static_string<k_maximum_count> *destination) const
	{
		bool success = false;

		if (index >= 0 && count > 0 && index + count >= count && index + count <= length())
		{
			csstrnzcpy(destination->m_string, get_string() + index, MIN(count + 1, k_maximum_count));
			success = true;
		}

		return success;
	}

	void set(char const *string)
	{
		csstrnzcpy(m_string, string, k_maximum_count);
	}

	void set(wchar_t const *string)
	{
		/* 65001 is CP_UTF8 */
		WideCharToMultiByte(65001, 0, string, -1, m_string, k_maximum_count, NULL, NULL);
	}

#ifdef STATIC_STRING_HAS_VPRINT
	/* only for cache_file_builder.cpp: one more declaration here changes the registers of functions in many other files */
	void vprint(char const *format, va_list arguments)
	{
		cvsnzprintf(m_string, k_maximum_count, format, arguments);
	}
#endif

	char const *append(char const *string)
	{
		csstrnzcat(m_string, string, k_maximum_count);
		return m_string;
	}

	char const *print(char const *format, ...)
	{
		va_list arglist;

		match_assert(STATIC_ARRAYS_H, 354, format);

		va_start(arglist, format);
		cvsnzprintf(m_string, k_maximum_count, k_maximum_count, format, arglist);
		va_end(arglist);

		return m_string;
	}

	char const *append_print(char const *format, ...)
	{
		va_list arglist;
		long current_length = length();

		match_assert(STATIC_ARRAYS_H, 381, format);
		match_assert(STATIC_ARRAYS_H, 382, current_length>=0 && current_length<NUMBEROF(m_string));

		va_start(arglist, format);
		cvsnzprintf(m_string + current_length, k_maximum_count - current_length, format, arglist);
		va_end(arglist);

		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

template<long k_maximum_count>
class c_static_wchar_string
{
public:
	c_static_wchar_string()
	{
		m_string[0] = L'\0';
	}

	c_static_wchar_string(wchar_t const *string)
	{
		set(string);
	}

	/* Only web_events.cpp is known to use this one. It is hidden from the other files, because one more declaration here changes the registers in some forty functions. */
#ifdef STATIC_WCHAR_STRING_FROM_CHAR
	c_static_wchar_string(char const *string)
	{
		set_char(string);
	}
#endif

	void clear()
	{
		m_string[0] = L'\0';
	}

	long length() const
	{
		return ustrnlen(m_string, k_maximum_count - 1);
	}

	wchar_t const *get_string() const
	{
		return m_string;
	}

	operator wchar_t const *() const
	{
		return m_string;
	}

	void set(wchar_t const *string)
	{
		ustrnzcpy(m_string, string, k_maximum_count);
	}

	void set_char(char const *string)
	{
		ascii_string_to_wchar_string(string, m_string, k_maximum_count);
	}

	wchar_t const *append(wchar_t const *string)
	{
		ustrnzcat(m_string, string, k_maximum_count);
		m_string[k_maximum_count - 1] = L'\0';

		return m_string;
	}

	wchar_t const *print(wchar_t const *format, ...)
	{
		va_list arglist;

		match_assert(STATIC_ARRAYS_H, 592, format);

		va_start(arglist, format);
		uvsnzprintf(m_string, k_maximum_count, format, arglist);
		va_end(arglist);

		return m_string;
	}

	wchar_t const *append_print(wchar_t const *format, ...)
	{
		va_list arglist;
		long current_length = length();

		match_assert(STATIC_ARRAYS_H, 555, format);
		match_assert(STATIC_ARRAYS_H, 556, current_length>=0 && current_length<NUMBEROF(m_string));

		va_start(arglist, format);
		uvsnzprintf(m_string + current_length, k_maximum_count - current_length, format, arglist);
		va_end(arglist);

		return m_string;
	}

private:
	wchar_t m_string[k_maximum_count];
};

/* ---------- globals */

extern c_static_string<256> g_temporary_string;

#endif // __STATIC_ARRAYS_H__
