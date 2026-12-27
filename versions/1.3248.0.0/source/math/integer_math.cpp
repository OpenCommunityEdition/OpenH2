#include "cseries/cseries.h"
#include "math/integer_math.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\integer_math.cpp"

rectangle2d *set_rectangle2d(rectangle2d *rectangle, short x0, short y0, short x1, short y1)
{
	rectangle->x0 = x0;
	rectangle->y0 = y0;
	rectangle->x1 = x1;
	rectangle->y1 = y1;

	return rectangle;
}

point2d *set_point2d(point2d *point, short x, short y)
{
	point->n[0] = x;
	point->n[1] = y;
	return point;
}

point2d *offset_point2d(point2d *point, short dx, short dy)
{
	point->n[0] += dx;
	point->n[1] += dy;
	return point;
}

short rectangle2d_width(rectangle2d const *rectangle)
{
	return rectangle->x1 - rectangle->x0;
}

short rectangle2d_height(rectangle2d const *rectangle)
{
	return rectangle->y1 - rectangle->y0;
}

rectangle2d *scale_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short scale)
{
	short bounds_width = rectangle2d_width(bounds);
	short bounds_height = rectangle2d_height(bounds);
	short source_width = rectangle2d_width(source);
	short source_height = rectangle2d_height(source);
	rectangle2d new_rectangle;
	short new_width;
	short new_height;

	if (bounds_height * source_width > source_height * bounds_width)
	{
		new_width = bounds_width;
		new_height = (short)(new_width * source_height / source_width);
	}
	else
	{
		new_height = bounds_height;
		new_width = (short)(new_height * source_width / source_height);
	}

	new_width = (short)(short_fixed_to_long((short)(scale * new_width)));
	new_height = (short)(short_fixed_to_long((short)(scale * new_height)));
	set_rectangle2d(&new_rectangle, 0, 0, new_width, new_height);
	offset_rectangle2d(&new_rectangle, (short)(bounds->x0 + (bounds_width - new_width) / 2), (short)(bounds->y0 + (bounds_height - new_height) / 2));

	*destination = new_rectangle;

	return destination;
}

rectangle2d *inset_rectangle2d(rectangle2d *rectangle, short dx, short dy)
{
	rectangle->x0 += dx;
	rectangle->x1 -= dx;
	rectangle->y0 += dy;
	rectangle->y1 -= dy;
	return rectangle;
}

rectangle2d *offset_rectangle2d(rectangle2d *rectangle, short dx, short dy)
{
	rectangle->x0 += dx;
	rectangle->x1 += dx;
	rectangle->y0 += dy;
	rectangle->y1 += dy;
	return rectangle;
}

rectangle2d *adjust_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short mode)
{
	short bounds_width = rectangle2d_width(bounds);
	short bounds_height = rectangle2d_height(bounds);
	short source_width = rectangle2d_width(source);
	short source_height = rectangle2d_height(source);
	rectangle2d new_rectangle;

	new_rectangle = *source;
	switch (mode)
	{
	case _adjust_rectangle_center:
	{
		offset_rectangle2d(&new_rectangle,
			(short)(bounds->x0 + bounds_width / 2 - source_width / 2 - source->x0),
			(short)(bounds->y0 + bounds_height / 2 - source_height / 2 - source->y0));
	}
	break;
	case _adjust_rectangle_alert:
	{
		offset_rectangle2d(&new_rectangle,
			(short)(bounds->x0 + (bounds_width - source_width) / 2 - source->x0),
			(short)(bounds->y0 + (bounds_height - source_height) / 3 - source->y0));
	}
	break;
	default:
	{
		match_vwarn(THIS_FILE, 173, false,
			csnzprintf(temporary, sizeof(temporary), "adjust_rectangle2d() can't handle mode #%d", mode));
	}
	break;
	}

	*destination = new_rectangle;

	return destination;
}

bool intersect_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *intersection)
{
	rectangle2d new_rectangle;
	bool intersected = false;

	new_rectangle.x0 = MAX(r1->x0, r2->x0);
	new_rectangle.x1 = MIN(r1->x1, r2->x1);
	new_rectangle.y0 = MAX(r1->y0, r2->y0);
	new_rectangle.y1 = MIN(r1->y1, r2->y1);
	if (new_rectangle.x0 < new_rectangle.x1 && new_rectangle.y0 < new_rectangle.y1)
	{
		*intersection = new_rectangle;
		intersected = true;
	}
	else
	{
		csmemset(intersection, 0, sizeof(rectangle2d));
	}

	return intersected;
}

rectangle2d *rectangle2d_hull_from_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *hull)
{
	hull->x0 = MIN(r1->x0, r2->x0);
	hull->x1 = MAX(r1->x1, r2->x1);
	hull->y0 = MIN(r1->y0, r2->y0);
	hull->y1 = MAX(r1->y1, r2->y1);

	return hull;
}

bool point2d_in_rectangle2d(rectangle2d const *rectangle, point2d const *point)
{
	bool inside = false;

	if (point->n[0] >= rectangle->x0 &&
		point->n[0] < rectangle->x1 &&
		point->n[1] >= rectangle->y0 &&
		point->n[1] < rectangle->y1)
	{
		inside = true;
	}

	return inside;
}

bool interior_rectangle2d(rectangle2d const *outer, rectangle2d const *inner)
{
	return inner->x0 >= outer->x0 && inner->x1 <= outer->x1 && inner->y0 >= outer->y0 && inner->y1 <= outer->y1;
}

bool equal_rectangle2d(rectangle2d const *r1, rectangle2d const *r2)
{
	return r1->x0 == r2->x0 && r1->x1 == r2->x1 && r1->y0 == r2->y0 && r1->y1 == r2->y1;
}

bool equal_point2d(point2d const *p1, point2d const *p2)
{
	return p1->n[0] == p2->n[0] && p1->n[1] == p2->n[1];
}

bool is_power_of_2(unsigned long k)
{
	return ((k - 1) & k) == 0;
}

short floor_log2(unsigned long k)
{
	short bit_index = 0;

	if (k > 0)
	{
		unsigned long k_prime = k;

		for (bit_index = 0; k_prime != 1; k_prime >>= 1, bit_index += 1)
		{
		}
	}

	return bit_index;
}

short ceiling_log2(unsigned long k)
{
	short bit_index = 0;

	if (k > 1)
	{
		unsigned long k_prime = k - 1;

		for (bit_index = 0; k_prime != 1; k_prime >>= 1, bit_index += 1)
		{
		}
	}

	return bit_index + 1;
}

unsigned long floor_power2(unsigned long x)
{
	unsigned long k;

	for (k = 1; k * 2 <= x; k *= 2)
	{
	}

	return k;
}

unsigned long ceiling_power2(unsigned long x)
{
	unsigned long k;

	for (k = 1; k < x; k <<= 1)
	{
	}

	return k;
}

unsigned long integer_square_root(unsigned long k)
{
	unsigned long r = 0;
	unsigned long nr;
	unsigned long m = 0x40000000;

	do
	{
		nr = r + m;

		if (nr <= k)
		{
			k -= nr;
			r = nr + m;
		}

		r >>= 1;
		m >>= 2;
	} while (m != 0);

	if (k > r)
	{
		r++;
	}

	return r;
}

bool bit_vector_and(long count, unsigned long const *v0, unsigned long const *v1, unsigned long *result)
{
	bool non_zero_intersection = false;
	long index;

	match_assert(THIS_FILE, 462, v0 && v1);

	for (index = BIT_VECTOR_SIZE_IN_LONGS(count) - 1; index >= 0; index--)
	{
		unsigned long intersection = v0[index] & v1[index];

		if (result)
		{
			result[index] = intersection;
		}

		if (intersection)
		{
			non_zero_intersection = true;
		}
	}

	return non_zero_intersection;
}

void bit_vector_or(long count, unsigned long const *v0, unsigned long const *v1, unsigned long *result)
{
	long index;

	match_assert(THIS_FILE, 483, v0 && v1);
	match_assert(THIS_FILE, 484, result);

	for (index = BIT_VECTOR_SIZE_IN_LONGS(count) - 1; index >= 0; index--)
	{
		result[index] = v0[index] | v1[index];
	}
}

void bit_vector_not(long count, unsigned long const *vector, unsigned long *result)
{
	long index;

	match_assert(THIS_FILE, 501, vector && result);

	for (index = BIT_VECTOR_SIZE_IN_LONGS(count) - 1; index >= 0; index--)
	{
		result[index] = ~vector[index];
	}
}

long lowest_bit_set(unsigned long flags);
long highest_bit_set(unsigned long flags);

template <typename t_type>
inline unsigned long count_bits(t_type value)
{
	unsigned __int64 count = value;

	count = ((count >> 1) & 0x5555555555555555ULL) + (count & 0x5555555555555555ULL);
	count = ((count >> 2) & 0x3333333333333333ULL) + (count & 0x3333333333333333ULL);
	count = ((count >> 4) & 0x0F0F0F0F0F0F0F0FULL) + (count & 0x0F0F0F0F0F0F0F0FULL);

	if (sizeof(t_type) > 1)
	{
		count = ((count >> 8) & 0x00FF00FF00FF00FFULL) + (count & 0x00FF00FF00FF00FFULL);

		if (sizeof(t_type) > 2)
		{
			count = ((count >> 16) & 0x0000FFFF) + (count & 0x0000FFFF);
		}
	}

	return (unsigned long)count;
}

long bit_vector_count_bits(unsigned long const *vector, long count)
{
	match_assert(THIS_FILE, 515, vector);

	long long_count = BIT_VECTOR_SIZE_IN_LONGS(count);
	long index;
	long result = 0;

	for (index = 0; index < long_count - 1; index++)
	{
		result += count_bits(vector[index]);
	}

	long bits_in_last_long = count & (LONG_BITS - 1);
	unsigned long mask = 0xFFFFFFFFUL;
	if (bits_in_last_long > 0)
	{
		mask >>= LONG_BITS - bits_in_last_long;
	}

	long final_long = vector[long_count - 1] & mask;
	result += count_bits(final_long);

	return result;
}

long bit_vector_lowest_bit_set(unsigned long const *vector, long count)
{
	match_assert(THIS_FILE, 544, vector);

	long long_count = BIT_VECTOR_SIZE_IN_LONGS(count);
	long index;
	long result = NONE;

	for (index = 0; result == NONE && index < long_count - 1; index++)
	{
		result = lowest_bit_set(vector[index]);
		if (result >= 0)
		{
			result += LONG_BITS * index;
		}
	}

	if (result == NONE)
	{
		long bits_in_last_long = count & (LONG_BITS - 1);
		unsigned long mask = 0xFFFFFFFFUL;
		if (bits_in_last_long > 0)
		{
			mask >>= LONG_BITS - bits_in_last_long;
		}

		unsigned long final_long = vector[long_count - 1] & mask;
		result = lowest_bit_set(final_long);
		if (result >= 0)
		{
			result += LONG_BITS * (long_count - 1);
		}
	}

	return result;
}

long bit_vector_highest_bit_set(unsigned long const *vector, long count)
{
	match_assert(THIS_FILE, 584, vector);

	long last_index = BIT_VECTOR_SIZE_IN_LONGS(count) - 1;
	long index;
	long result = NONE;

	long bits_in_last_long = count & (LONG_BITS - 1);
	unsigned long mask = 0xFFFFFFFFUL;
	if (bits_in_last_long > 0)
	{
		mask >>= LONG_BITS - bits_in_last_long;
	}

	unsigned long final_long = vector[last_index] & mask;
	result = highest_bit_set(final_long);
	if (result >= 0)
	{
		result += LONG_BITS * last_index;
	}

	if (result == NONE)
	{
		for (index = last_index - 1; result == NONE && index >= 0; index--)
		{
			result = highest_bit_set(vector[index]);
			if (result >= 0)
			{
				result = LONG_BITS * index + result;
			}
		}
	}

	return result;
}

long lowest_bit_set(unsigned long flags)
{
	long result = NONE;

	if (flags)
	{
		result = 0;
		while (!(flags & (1UL << result)))
		{
			match_assert(THIS_FILE, 633, result<LONG_BITS);
			result++;
		}
	}

	return result;
}

long highest_bit_set(unsigned long flags)
{
	long result = NONE;

	if (flags)
	{
		result = LONG_BITS - 1;
		while (!(flags & (1UL << result)))
		{
			result--;
		}
	}

	return result;
}
