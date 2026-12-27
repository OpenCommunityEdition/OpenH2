#ifndef __REAL_MATH_TYPES_H__
#define __REAL_MATH_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

union real_euler_angles2d
{
	real n[2];
	struct
	{
		real yaw;
		real pitch;
	};
};

union real_euler_angles3d
{
	real n[3];
	struct
	{
		real yaw;
		real pitch;
		real roll;
	};
};

union real_point2d
{
	real n[2];
	struct
	{
		real x;
		real y;
	};
	struct
	{
		real u;
		real v;
	};
};

union real_point3d
{
	real n[3];
	struct
	{
		real x;
		real y;
		real z;
	};
	struct
	{
		real u;
		real v;
		real w;
	};
};

union real_vector2d
{
	real n[2];
	struct
	{
		real i;
		real j;
	};
};

union real_vector3d
{
	real n[3];
	struct
	{
		real i;
		real j;
		real k;
	};
};

union double_vector3d
{
	double n[3];
	struct
	{
		double i;
		double j;
		double k;
	};
};

union real_vector4d
{
	real n[4];
	struct
	{
		real i;
		real j;
		real k;
		real l;
	};
};

struct real_quaternion
{
	real_vector3d v;
	real w;
};

struct real_orientation
{
	real_quaternion rotation;
	real_point3d translation;
	real scale;
};

struct real_matrix3x3
{
	union
	{
		real n[3][3];
		real_vector3d basis[3];
		struct
		{
			real_vector3d forward;
			real_vector3d left;
			real_vector3d up;
		};
	};
};

struct real_matrix4x3
{
	real scale;
	union
	{
		real n[4][3];
		real_matrix3x3 matrix3x3;
		struct
		{
			real_vector3d basis[3];
			real_point3d origin;
		};
		struct
		{
			real_vector3d forward;
			real_vector3d left;
			real_vector3d up;
			real_point3d position;
		};
	};
};

struct real_plane2d
{
	real_vector2d n;
	real d;
};

struct real_plane3d
{
	real_vector3d n;
	real d;
};

union real_rectangle2d
{
	real n[4];
	real m[2][2];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
	};
};

union real_rectangle3d
{
	real n[6];
	real m[3][2];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
		real z0;
		real z1;
	};
};

#endif // __REAL_MATH_TYPES_H__
