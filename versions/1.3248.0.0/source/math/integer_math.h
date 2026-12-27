#pragma once

enum
{
	_adjust_rectangle_center = 0,
	_adjust_rectangle_alert = 1,
	adjust_rectangle_modes_count = 2,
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

inline long short_fixed_to_long(short f)
{
	long result = f >> 8;

	return result;
}

rectangle2d *offset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
