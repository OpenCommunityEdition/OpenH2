/* ---------- headers */

#include "stdafx.h"
#include "sapien/bit_vector.h"

/* ---------- constants */

#define THIS_FILE ".\\bit_vector_inlines.cpp"

/* ---------- code */

bit_vector::bit_vector(long count) :
	count(count)
{
	resize(count);
}

bit_vector::bit_vector(bit_vector const &source) :
	count(source.count)
{
	resize(count);

	if (count)
	{
		csmemcpy(&bits[0], &source.bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
	}
}

long bit_vector::size() const
{
	return count;
}

void bit_vector::resize(long new_size)
{
	match_assert(THIS_FILE, 43, new_size>=0);

	if (count > new_size)
	{
		set_range(new_size, count - 1, false);
	}

	bits.resize(BIT_VECTOR_SIZE_IN_LONGS(new_size));
	count = new_size;
}

void bit_vector::insert(long index, bool value)
{
	match_assert(THIS_FILE, 57, IN_RANGE(index, 0, size()));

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
	match_assert(THIS_FILE, 79, IN_RANGE(index, 0, size()-1));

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
	match_assert(THIS_FILE, 116, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(&bits[0], index);
}

bit_vector::assign_proxy bit_vector::operator[](long index)
{
	match_assert(THIS_FILE, 123, IN_RANGE(index, 0, count-1));

	return assign_proxy(*this, index);
}

void bit_vector::set_flag(long index, bool value)
{
	match_assert(THIS_FILE, 130, IN_RANGE(index, 0, count-1));

	BIT_VECTOR_SET_FLAG(&bits[0], index, value);
}

bool bit_vector::get_flag(long index) const
{
	match_assert(THIS_FILE, 137, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(&bits[0], index);
}

bool bit_vector::toggle_flag(long index)
{
	match_assert(THIS_FILE, 145, IN_RANGE(index, 0, count-1));

	set_flag(index, !get_flag(index));

	return !get_flag(index);
}

long bit_vector::next_set_flag(long index) const
{
	index = index == NONE ? 0 : index + 1;

	for (; index < count; index++)
	{
		if (get_flag(index))
		{
			break;
		}
	}

	if (index == count)
	{
		index = NONE;
	}

	return index;
}

long bit_vector::prev_set_flag(long index) const
{
	index = index == NONE ? count - 1 : index - 1;

	for (; index >= 0; index--)
	{
		if (get_flag(index))
		{
			break;
		}
	}

	return index;
}

long bit_vector::first_set_flag() const
{
	long index;

	for (index = 0; index < count; index++)
	{
		if (get_flag(index))
		{
			break;
		}
	}

	return index == count ? NONE : index;
}

long bit_vector::last_set_flag() const
{
	long index;

	for (index = count - 1; index >= 0; index--)
	{
		if (get_flag(index))
		{
			break;
		}
	}

	return index;
}

void bit_vector::set_range(long first_index, long last_index, bool value)
{
	match_assert(THIS_FILE, 240, IN_RANGE(first_index, 0, count-1));
	match_assert(THIS_FILE, 241, IN_RANGE(last_index, 0, count-1));

	unsigned long *elements = bits.begin();
	long first_long = first_index >> LONG_BITS_BITS;
	long last_long = last_index >> LONG_BITS_BITS;

	match_assert(THIS_FILE, 248, first_long>=0 && first_long<bits.size());
	match_assert(THIS_FILE, 249, last_long>=0 && last_long<bits.size());

	long first_bit = first_index & (LONG_BITS - 1);
	long last_bit = last_index & (LONG_BITS - 1);

	match_assert(THIS_FILE, 254, first_bit<LONG_BITS && last_bit<LONG_BITS);
	match_assert(THIS_FILE, 255, first_long<=last_long);

	csmemset(&elements[first_long + 1], (byte)(value ? NONE : 0), (last_long - first_long) * sizeof(long));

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
	match_assert(THIS_FILE, 301, IN_RANGE(first_index, 0, count-1));
	match_assert(THIS_FILE, 302, IN_RANGE(last_index, 0, count-1));

	unsigned long *elements = bits.begin();
	long first_long = first_index >> LONG_BITS_BITS;
	long last_long = last_index >> LONG_BITS_BITS;

	match_assert(THIS_FILE, 309, first_long>=0 && first_long<bits.size());
	match_assert(THIS_FILE, 310, last_long>=0 && last_long<bits.size());

	long first_bit = first_index & (LONG_BITS - 1);
	long last_bit = last_index & (LONG_BITS - 1);

	match_assert(THIS_FILE, 314, first_bit<=last_bit);
	match_assert(THIS_FILE, 316, first_long<=last_long);

	long last_full_long = last_long - (last_bit > 0);
	long long_count = last_long - first_long;

	while (long_count-- > 0)
	{
		elements[last_full_long - long_count - 1] = ~elements[last_full_long - long_count - 1];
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
	first_index = MAX(first_index - 1, NONE);

	long flag_count = 0;

	for (long index = next_set_flag(first_index); index != NONE && index <= last_index; index = next_set_flag(index))
	{
		flag_count++;
	}

	return flag_count;
}

void bit_vector::set_bits_direct(unsigned long *new_bits, long new_count)
{
	resize(new_count);
	csmemcpy(&bits[0], new_bits, BIT_VECTOR_SIZE_IN_LONGS(new_count) * sizeof(long));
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
			csmemcpy(&bits[0], &source.bits[0], BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
		}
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
