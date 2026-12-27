/* ---------- headers */

#include "stdafx.h"
#include "sapien/bit_vector.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\bit_vector_inlines.cpp"

/* ---------- code */

/* The original does not set count before resize looks at it. */
bit_vector::bit_vector(unsigned long const *new_bits, long new_count)
{
	resize(new_count);
	memcpy_s(&bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long), new_bits, BIT_VECTOR_SIZE_IN_LONGS(new_count) * sizeof(long));
}

bit_vector::bit_vector(long count) :
	count(count)
{
	resize(this->count);
}

bit_vector::bit_vector(bit_vector const &source) :
	count(source.count)
{
	resize(count);

	if (count)
	{
		memcpy_s(&bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long), &source.bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
	}
}

long bit_vector::size() const
{
	return count;
}

void bit_vector::resize(long new_size)
{
	match_line_base(42);

	match_assert(THIS_FILE, __LINE__Var + 1, new_size>=0);

	if (count > new_size)
	{
		set_range(new_size, count - 1, false);
	}

	bits.resize(BIT_VECTOR_SIZE_IN_LONGS(new_size));
	count = new_size;
}

void bit_vector::insert(long index, bool value)
{
	match_line_base(56);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, size()));

	resize(size() + 1);

	if (index != size())
	{
		for (long flag_index = last_set_flag(); flag_index != NONE && flag_index >= index; flag_index = prev_set_flag(flag_index))
		{
			set_flag(flag_index + 1, true);
			set_flag(flag_index, false);
		}
	}

	set_flag(index, value);
}

void bit_vector::remove(long index)
{
	match_line_base(78);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, size()-1));

	if (index != size() - 1)
	{
		for (long flag_index = next_set_flag(index); flag_index != NONE; flag_index = next_set_flag(flag_index))
		{
			set_flag(flag_index - 1, true);
			set_flag(flag_index, false);
		}
	}

	resize(size() - 1);
}

void bit_vector::clear()
{
	if (count)
	{
		csmemset(&bits[0], 0, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
	}
}

void bit_vector::set()
{
	if (count)
	{
		csmemset(&bits[0], NONE, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
	}
}

bool bit_vector::operator[](long index) const
{
	match_line_base(115);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 3, &bits[0]), index);
}

bit_vector::assign_proxy bit_vector::operator[](long index)
{
	match_line_base(122);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, count-1));

	return assign_proxy(*this, index);
}

void bit_vector::set_flag(long index, bool value)
{
	match_line_base(129);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, count-1));

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 3, &bits[0]), index, value);
}

bool bit_vector::get_flag(long index) const
{
	match_line_base(136);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 3, &bits[0]), index);
}

bool bit_vector::toggle_flag(long index)
{
	match_line_base(144);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(index, 0, count-1));

	set_flag(index, !get_flag(index));

	return !get_flag(index);
}

long bit_vector::next_set_flag(long index) const
{
	if (index == NONE)
	{
		index = 0;
	}
	else
	{
		index++;
	}

	while (index < count && !get_flag(index))
	{
		index++;
	}

	if (index == count)
	{
		index = NONE;
	}

	return index;
}

long bit_vector::prev_set_flag(long index) const
{
	if (index == NONE)
	{
		index = count - 1;
	}
	else
	{
		index--;
	}

	while (index >= 0 && !get_flag(index))
	{
		index--;
	}

	return index;
}

long bit_vector::first_set_flag() const
{
	return next_set_flag(NONE);
}

long bit_vector::last_set_flag() const
{
	return prev_set_flag(NONE);
}

void bit_vector::set_range(long first_index, long last_index, bool value)
{
	match_line_base(239);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(first_index, 0, count-1));
	match_assert(THIS_FILE, __LINE__Var + 2, IN_RANGE(last_index, 0, count-1));

	unsigned long *elements = bits.begin();
	long first_long = first_index >> LONG_BITS_BITS;
	long last_long = last_index >> LONG_BITS_BITS;

	match_assert(THIS_FILE, __LINE__Var + 9, first_long>=0 && first_long<bits.size());
	match_assert(THIS_FILE, __LINE__Var + 10, last_long>=0 && last_long<bits.size());

	long first_bit = first_index & (LONG_BITS - 1);
	long last_bit = last_index & (LONG_BITS - 1);

	match_assert(THIS_FILE, __LINE__Var + 15, first_bit<LONG_BITS && last_bit<LONG_BITS);
	match_assert(THIS_FILE, __LINE__Var + 16, first_long<=last_long);

	long long_count = last_long - first_long;
	byte fill = value ? 0xFF : 0;

	csmemset(&elements[first_long + 1], fill, long_count * sizeof(long));

	if (first_long == last_long)
	{
		unsigned long mask = FLAG_RANGE(first_bit, last_bit);

		if (value)
		{
			elements[first_long] |= mask;
		}
		else
		{
			elements[first_long] &= ~mask;
		}
	}
	else
	{
		unsigned long first_mask = FLAG_RANGE(first_bit, LONG_BITS - 1);
		unsigned long last_mask = FLAG_RANGE(0, last_bit);

		if (value)
		{
			elements[first_long] |= first_mask;
			elements[last_long] |= last_mask;
		}
		else
		{
			elements[first_long] &= ~first_mask;
			elements[last_long] &= ~last_mask;
		}
	}
}

void bit_vector::toggle_range(long first_index, long last_index)
{
	match_line_base(300);

	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(first_index, 0, count-1));
	match_assert(THIS_FILE, __LINE__Var + 2, IN_RANGE(last_index, 0, count-1));

	unsigned long *elements = bits.begin();
	long first_long = first_index >> LONG_BITS_BITS;
	long last_long = last_index >> LONG_BITS_BITS;

	match_assert(THIS_FILE, __LINE__Var + 9, first_long>=0 && first_long<bits.size());
	match_assert(THIS_FILE, __LINE__Var + 10, last_long>=0 && last_long<bits.size());

	long first_bit = first_index & (LONG_BITS - 1);
	long last_bit = last_index & (LONG_BITS - 1);

	match_assert(THIS_FILE, __LINE__Var + 14, first_bit<=last_bit);
	match_assert(THIS_FILE, __LINE__Var + 16, first_long<=last_long);

	long last_full_long = last_long - (last_bit > 0);
	long long_count = last_long - first_long;

	while (long_count-- > 0)
	{
		elements[last_full_long - 1 - long_count] ^= NONE;
	}

	if (first_long == last_long)
	{
		elements[first_long] ^= FLAG_RANGE(first_bit, last_bit);
	}
	else
	{
		elements[first_long] ^= FLAG_RANGE(first_bit, LONG_BITS - 1);
		elements[last_long] ^= FLAG_RANGE(0, last_bit);
	}
}

long bit_vector::set_flag_count() const
{
	long index = NONE;
	long flag_count = 0;

	while ((index = next_set_flag(index)) != NONE)
	{
		flag_count++;
	}

	return flag_count;
}

long bit_vector::set_flag_count_range(long first_index, long last_index) const
{
	long index = MAX(first_index - 1, NONE);
	long flag_count = 0;

	for (index = next_set_flag(index); index != NONE && index <= last_index; index = next_set_flag(index))
	{
		flag_count++;
	}

	return flag_count;
}

void bit_vector::set_bits_direct(unsigned long const *new_bits, long new_count)
{
	resize(new_count);
	memcpy_s(&bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long), new_bits, BIT_VECTOR_SIZE_IN_LONGS(new_count) * sizeof(long));
}

unsigned long const *bit_vector::get_bits_direct() const
{
	return bits.begin();
}

bit_vector &bit_vector::operator=(bit_vector const &source)
{
	if (&source != this)
	{
		count = source.count;
		resize(count);

		if (count)
		{
			memcpy_s(&bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long), &source.bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
		}
	}

	return *this;
}

bit_vector &bit_vector::operator&=(bit_vector const &source)
{
	unsigned long *destination = bits.begin();
	unsigned long *destination_end = bits.end();
	unsigned long const *other = source.bits.begin();
	unsigned long const *other_end = source.bits.end();

	while (destination != destination_end && other != other_end)
	{
		*destination++ &= *other++;
	}

	return *this;
}

bit_vector &bit_vector::operator|=(bit_vector const &source)
{
	unsigned long *destination = bits.begin();
	unsigned long *destination_end = bits.end();
	unsigned long const *other = source.bits.begin();
	unsigned long const *other_end = source.bits.end();

	while (destination != destination_end && other != other_end)
	{
		*destination++ |= *other++;
	}

	return *this;
}

bit_vector &bit_vector::operator^=(bit_vector const &source)
{
	unsigned long *destination = bits.begin();
	unsigned long *destination_end = bits.end();
	unsigned long const *other = source.bits.begin();
	unsigned long const *other_end = source.bits.end();

	while (destination != destination_end && other != other_end)
	{
		*destination++ ^= *other++;
	}

	return *this;
}
