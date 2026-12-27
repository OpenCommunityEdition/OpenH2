/* ---------- headers */

#include "stdafx.h"
#include "sapien/bit_vector.h"

/* ---------- constants */

#define THIS_FILE "bit_vector_inlines.cpp"

/* ---------- code */

bit_vector::assign_proxy bit_vector::operator[](long index)
{
	match_assert(THIS_FILE, 72, IN_RANGE(index, 0, count-1));

	return assign_proxy(*this, index);
}

void bit_vector::resize(long new_count)
{
	bits.resize(BIT_VECTOR_SIZE_IN_LONGS(new_count));
	count = new_count;
}

void bit_vector::toggle_range(long first_index, long last_index)
{
	match_assert(THIS_FILE, 252, IN_RANGE(first_index, 0, count-1));
	match_assert(THIS_FILE, 253, IN_RANGE(last_index, 0, count-1));

	unsigned long *elements = bits.begin();
	long first_long = first_index >> LONG_BITS_BITS;
	long last_long = last_index >> LONG_BITS_BITS;

	match_assert(THIS_FILE, 260, first_long>=0 && first_long<bits.size());
	match_assert(THIS_FILE, 261, last_long>=0 && last_long<bits.size());

	long first_bit = first_index & (LONG_BITS - 1);
	long last_bit = last_index & (LONG_BITS - 1);

	match_assert(THIS_FILE, 265, first_bit<=last_bit);
	match_assert(THIS_FILE, 267, first_long<=last_long);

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
		csmemcpy(&bits[0], &source.bits[0], BIT_VECTOR_SIZE_IN_BYTES(count));
	}
}

bit_vector &bit_vector::operator=(bit_vector const &source)
{
	if (&source != this)
	{
		count = source.count;
		resize(count);

		if (count)
		{
			csmemcpy(&bits[0], &source.bits[0], BIT_VECTOR_SIZE_IN_BYTES(count));
		}
	}

	return *this;
}

void bit_vector::clear()
{
	if (count)
	{
		csmemset(&bits[0], 0, BIT_VECTOR_SIZE_IN_BYTES(count));
	}
}

void bit_vector::set()
{
	if (count)
	{
		csmemset(&bits[0], NONE, BIT_VECTOR_SIZE_IN_BYTES(count));
	}
}

bool bit_vector::operator[](long index) const
{
	match_assert(THIS_FILE, 65, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(&bits[0], index);
}

void bit_vector::set_flag(long index, bool value)
{
	match_assert(THIS_FILE, 79, IN_RANGE(index, 0, count-1));

	BIT_VECTOR_SET_FLAG(&bits[0], index, value);
}

bool bit_vector::get_flag(long index) const
{
	match_assert(THIS_FILE, 86, IN_RANGE(index, 0, count-1));

	return BIT_VECTOR_TEST_FLAG(&bits[0], index);
}

bool bit_vector::toggle_flag(long index)
{
	match_assert(THIS_FILE, 94, IN_RANGE(index, 0, count-1));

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
	csmemcpy(&bits[0], new_bits, BIT_VECTOR_SIZE_IN_BYTES(new_count));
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

unsigned long const *bit_vector::get_bits_direct() const
{
	return bits.begin();
}

long bit_vector::size() const
{
	return count;
}
