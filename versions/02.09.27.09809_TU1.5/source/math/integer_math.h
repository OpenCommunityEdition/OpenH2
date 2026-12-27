#ifndef __INTEGER_MATH_H__
#define __INTEGER_MATH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_first_diagonal_direction = 0,
	_direction_northeast = 0,
	_direction_southeast = 1,
	_direction_southwest = 2,
	_direction_northwest = 3,
	k_diagonals_count = 4,
	k_last_diagonal_direction = 3,
	k_first_orthogonal_direction = 4,
	_direction_north = 4,
	_direction_east = 5,
	_direction_south = 6,
	_direction_west = 7,
	k_directions_count = 8,
	k_orthogonal_directions_count = 4,
	k_last_orthogonal_direction = 7,
	_direction_none = 8,
	k_total_directions_count = 9,
};

enum
{
	_adjust_rectangle_center = 0,
	_adjust_rectangle_alert = 1,
	adjust_rectangle_modes_count = 2,
};

/* ---------- types */

union short_bounds2d
{
	short n[2];
	struct
	{
		short min;
		short max;
	};
};

union point2d
{
	short n[2];
	struct
	{
		short x;
		short y;
	};
};

union long_point2d
{
	long n[2];
	struct
	{
		long x;
		long y;
	};
};

union long_point3d
{
	long n[3];
	struct
	{
		long x;
		long y;
		long z;
	};
};

union long_point4d
{
	long n[4];
	struct
	{
		long x;
		long y;
		long z;
		long w;
	};
};

union byte_rectangle3d
{
	unsigned char n[6];
	struct
	{
		unsigned char x0;
		unsigned char x1;
		unsigned char y0;
		unsigned char y1;
		unsigned char z0;
		unsigned char z1;
	};
};

union rectangle2d
{
	short n[4];
	short m[2][2];
	struct
	{
		short y0;
		short x0;
		short y1;
		short x1;
	};
};

union long_rectangle2d
{
	long n[4];
	long m[2][2];
	struct
	{
		long y0;
		long x0;
		long y1;
		long x1;
	};
};

union long_rectangle3d
{
	long n[6];
	struct
	{
		long x0;
		long y0;
		long z0;
		long x1;
		long y1;
		long z1;
	};
};

/* ---------- prototypes */

rectangle2d *set_rectangle2d(rectangle2d *rectangle, short x0, short y0, short x1, short y1);
point2d *set_point2d(point2d *point, short x, short y);
point2d *offset_point2d(point2d *point, short dx, short dy);
short rectangle2d_width(rectangle2d const *rectangle);
short rectangle2d_height(rectangle2d const *rectangle);
rectangle2d *scale_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short scale);
rectangle2d *inset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
rectangle2d *offset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
rectangle2d *adjust_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short mode);
bool intersect_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *intersection);
rectangle2d *rectangle2d_hull_from_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *hull);
bool point2d_in_rectangle2d(rectangle2d const *rectangle, point2d const *point);
bool interior_rectangle2d(rectangle2d const *outer, rectangle2d const *inner);
bool equal_rectangle2d(rectangle2d const *r1, rectangle2d const *r2);
bool equal_point2d(point2d const *p1, point2d const *p2);
bool is_power_of_2(unsigned long k);
short floor_log2(unsigned long k);
short ceiling_log2(unsigned long k);
unsigned long floor_power2(unsigned long x);
unsigned long ceiling_power2(unsigned long x);
unsigned long integer_square_root(unsigned long k);
bool bit_vector_and(long count, unsigned long const *v0, unsigned long const *v1, unsigned long *result);
void bit_vector_or(long count, unsigned long const *v0, unsigned long const *v1, unsigned long *result);
void bit_vector_not(long count, unsigned long const *vector, unsigned long *result);
long bit_vector_count_bits(unsigned long const *vector, long count);
long bit_vector_lowest_bit_set(unsigned long const *vector, long count);
long bit_vector_highest_bit_set(unsigned long const *vector, long count);
long lowest_bit_set(unsigned long flags);
long highest_bit_set(unsigned long flags);

/* ---------- globals */

extern short direction_delta_x[k_total_directions_count];
extern short direction_delta_y[k_total_directions_count];
extern short reversed_directions[k_total_directions_count];
extern point2d *global_integer_origin2d;

/* ---------- inline code */

inline long short_fixed_to_long(short f)
{
	long result = f >> 8;

	return result;
}

template <typename t_type>
inline unsigned long count_bits(t_type value)
{
	unsigned long count = value;

	count = ((count >> 1) & 0x55555555) + (count & 0x55555555);
	count = ((count >> 2) & 0x33333333) + (count & 0x33333333);
	count = ((count >> 4) & 0x0F0F0F0F) + (count & 0x0F0F0F0F);

	if (sizeof(t_type) > 1)
	{
		count = ((count >> 8) & 0x00FF00FF) + (count & 0x00FF00FF);

		if (sizeof(t_type) > 2)
		{
			count = ((count >> 16) & 0x0000FFFF) + (count & 0x0000FFFF);
		}
	}

	return count;
}

inline int least_significant_bit(int value)
{
	int bit;

	__asm
	{
		bsf ecx, value
		mov bit, ecx
	}

	return bit;
}

#endif // __INTEGER_MATH_H__
