#ifndef __BIT_VECTOR_H__
#define __BIT_VECTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/utility_wrappers.h"

/* ---------- types */

/* A set of flags whose number is known at run time, e.g. which items of a view are selected. */
class bit_vector
{
public:
	/* What operator[] returns for a vector that can change: assigning to it sets the flag. */
	struct assign_proxy
	{
		assign_proxy(bit_vector &vector, long index) :
			vector(vector),
			index(index)
		{
		}

		assign_proxy &operator=(bool value)
		{
			vector.set_flag(index, value);

			return *this;
		}

		operator bool() const
		{
			return vector.get_flag(index);
		}

		bit_vector &vector;
		long index;
	};

	bit_vector(unsigned long const *new_bits, long new_count);
	bit_vector(long count = 0);
	bit_vector(bit_vector const &source);

	~bit_vector()
	{
	}

	bit_vector &operator=(bit_vector const &source);
	bit_vector &operator&=(bit_vector const &source);
	bit_vector &operator|=(bit_vector const &source);
	bit_vector &operator^=(bit_vector const &source);

	bool operator[](long index) const;
	assign_proxy operator[](long index);

	long size() const;

	void resize(long new_size);
	void insert(long index, bool value);
	void remove(long index);
	void clear();
	void set();

	void set_flag(long index, bool value);
	bool get_flag(long index) const;
	bool toggle_flag(long index);
	void set_range(long first_index, long last_index, bool value);
	void toggle_range(long first_index, long last_index);

	long next_set_flag(long index) const;
	long prev_set_flag(long index) const;
	long first_set_flag() const;
	long last_set_flag() const;
	long set_flag_count() const;
	long set_flag_count_range(long first_index, long last_index) const;

	void set_bits_direct(unsigned long const *new_bits, long new_count);
	unsigned long const *get_bits_direct() const;

private:
	dynamic_array_wrapper<unsigned long> bits;
	long count;
};

#endif // __BIT_VECTOR_H__
