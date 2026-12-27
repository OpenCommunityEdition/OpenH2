#ifndef __ANGLE_CONVERSIONS_H__
#define __ANGLE_CONVERSIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- code */

inline real radians_to_degrees(real angle)
{
	return angle * 57.29578f;
}

inline real degrees_to_radians(real angle)
{
	return angle * 0.017453292f;
}

#endif // __ANGLE_CONVERSIONS_H__
