#ifndef __HALF_TO_REAL_H__
#define __HALF_TO_REAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- inline code */

/* A header of its own, because bitmaps.obj and lightmaps_util.obj both have the function, and in front of their other code. The name of the
	header is ours. */

/* The exponent is in the low bits, below the mantissa: this is not the usual layout. */
inline real half_to_real(unsigned short y)
{
	long const k_mantissa_mask = 0x7fe0;
	long const k_exponent_mask = 0x1f;
	long const k_exponent_offset = 15;

	long in_sign = (y & 0x8000) >> 15;
	long in_mantissa = (y & k_mantissa_mask) >> 5;
	long in_exponent = (y & k_exponent_mask) - k_exponent_offset;

	long out_sign = in_sign;
	long out_mantissa = in_mantissa << 13;
	long out_exponent = in_exponent + 127;

	long result = (out_sign << 31) | (out_exponent << 23) | out_mantissa;

	return *(real *)&result;
}

#endif // __HALF_TO_REAL_H__
