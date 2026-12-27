#ifndef __BITMAP_MACROS_H__
#define __BITMAP_MACROS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	ALPHA_BITS = 8,
	ALPHA_ONE = MASK(ALPHA_BITS),
	PIXEL16_555_COMPONENT_BITS = 5,
	PIXEL16_565_RED_COMPONENT_BITS = 5,
	PIXEL16_565_GREEN_COMPONENT_BITS = 6,
	PIXEL16_565_BLUE_COMPONENT_BITS = 5,
	PIXEL16_4444_COMPONENT_BITS = 4,
	PIXEL32_COMPONENT_BITS = 8,
	PIXEL32_MAXIMUM_COMPONENT = 1 << PIXEL32_COMPONENT_BITS,
	PIXEL32_COMPONENT_MASK = MASK(PIXEL32_COMPONENT_BITS),
	PIXEL32_ONE_HALF = PIXEL32_COMPONENT_MASK / 2
};

/* ---------- macros */

#define PIXEL32_ALPHA(pixel) ((pixel) >> 24)
#define PIXEL32_RED(pixel) (((pixel) >> 16) & 0xff)
#define PIXEL32_GREEN(pixel) (((pixel) >> 8) & 0xff)
#define PIXEL32_BLUE(pixel) ((pixel) & 0xff)
#define PIXEL32_FROM_ARGB(alpha, red, green, blue) (((alpha) << 24) | ((red) << 16) | ((green) << 8) | (blue))

#define PIXEL32_ALPHA_MASK 0xff000000
#define PIXEL32_RGB_MASK 0x00ffffff
#define PIXEL32_ALPHA_BITS(pixel) ((pixel) & PIXEL32_ALPHA_MASK)
#define PIXEL32_RGB_BITS(pixel) ((pixel) & PIXEL32_RGB_MASK)

#define ROUNDED_SHIFT_RIGHT(value, shift) (((value) + (1 << ((shift) - 1))) >> (shift))

/* The five bits of these are shifted the wrong way: only the tiff files use them. */
#define PIXEL16_1555_RED(pixel) ((((pixel) >> 10) << 3) | (((pixel) >> 10) << 2))
#define PIXEL16_1555_GREEN(pixel) (((((pixel) >> 5) & 0x1f) << 3) | ((((pixel) >> 5) & 0x1f) << 2))
#define PIXEL16_1555_BLUE(pixel) ((((pixel) & 0x1f) << 3) | (((pixel) & 0x1f) << 2))

#define PIXEL16_565_RED(pixel) ((((pixel) >> 11) << 3) | (((pixel) >> 11) >> 2))
#define PIXEL16_565_GREEN(pixel) (((((pixel) >> 5) & 0x3f) << 2) | ((((pixel) >> 5) & 0x3f) >> 4))
#define PIXEL16_565_BLUE(pixel) ((((pixel) & 0x1f) << 3) | (((pixel) & 0x1f) >> 2))

#define PIXEL16_4444_ALPHA(pixel) (((((pixel) >> 12) & 0xf) << 4) | (((pixel) >> 12) & 0xf))
#define PIXEL16_4444_RED(pixel) (((((pixel) >> 8) & 0xf) << 4) | (((pixel) >> 8) & 0xf))
#define PIXEL16_4444_GREEN(pixel) (((((pixel) >> 4) & 0xf) << 4) | (((pixel) >> 4) & 0xf))
#define PIXEL16_4444_BLUE(pixel) ((((pixel) & 0xf) << 4) | ((pixel) & 0xf))

#define PIXEL16_A8Y8_ALPHA(pixel) ((pixel) >> 8)
#define PIXEL16_1555_TO_PIXEL32(pixel) \
	PIXEL32_FROM_ARGB( \
		(((pixel) >> 15) & 0x1) * 0xff, \
		((((pixel) >> 10) & 0x1f) << 3) | ((((pixel) >> 10) & 0x1f) >> 2), \
		((((pixel) >> 5) & 0x1f) << 3) | ((((pixel) >> 5) & 0x1f) >> 2), \
		(((pixel) & 0x1f) << 3) | (((pixel) & 0x1f) >> 2))
#define PIXEL16_565_TO_PIXEL32(pixel) \
	PIXEL32_FROM_ARGB( \
		0xff, \
		(((pixel) >> 11) << 3) | (((pixel) >> 11) >> 2), \
		((((pixel) >> 5) & 0x3f) << 2) | ((((pixel) >> 5) & 0x3f) >> 4), \
		(((pixel) & 0x1f) << 3) | (((pixel) & 0x1f) >> 2))
#define PIXEL16_4444_TO_PIXEL32(pixel) \
	PIXEL32_FROM_ARGB( \
		((((pixel) >> 12) & 0xf) << 4) | (((pixel) >> 12) & 0xf), \
		((((pixel) >> 8) & 0xf) << 4) | (((pixel) >> 8) & 0xf), \
		((((pixel) >> 4) & 0xf) << 4) | (((pixel) >> 4) & 0xf), \
		(((pixel) & 0xf) << 4) | ((pixel) & 0xf))

#define PIXEL32_TO_PIXEL16_565(pixel) \
	((((((PIXEL32_RED(pixel) & 0xf8) << 5) | (PIXEL32_GREEN(pixel) & 0xfc)) << 3) | (PIXEL32_BLUE(pixel) >> 3)))
#define PIXEL32_TO_PIXEL16_1555(pixel) \
	((((((((PIXEL32_ALPHA_BITS(pixel) ? 0x80 : 0) << 1) | (PIXEL32_RED(pixel) & 0xf8)) << 5) | (PIXEL32_GREEN(pixel) & 0xf8)) << 2) | (PIXEL32_BLUE(pixel) >> 3)))
#define PIXEL32_TO_PIXEL16_4444(pixel) \
	((((((PIXEL32_ALPHA(pixel) >> 4) << 8) | (PIXEL32_RED(pixel) & 0xf0)) << 4) | (PIXEL32_GREEN(pixel) & 0xf0) | (PIXEL32_BLUE(pixel) >> 4)))
#define PIXEL32_TO_PIXEL16_A8Y8(pixel) ((word)((pixel) >> 16))

#endif // __BITMAP_MACROS_H__
