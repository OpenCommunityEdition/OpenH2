#ifndef __BITMAPS_INLINES_H__
#define __BITMAPS_INLINES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define BITMAPS_INLINES_H "..\\..\\source\\bitmaps\\bitmaps_inlines.h"

/* ---------- inline code */

inline unsigned long __cdecl real_argb_color_to_pixel32(real_argb_color const *color)
{
	real multiplier = 255.0f;
	long b, g, r, a;
	unsigned long result = 0;

	match_assert_valid_real_argb_color(BITMAPS_INLINES_H, 99, color);

	__asm
	{
		mov edx, color
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld dword ptr [edx + 12]
		fld multiplier
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp b
		fistp g
		fistp r
		fistp a
		mov edx, b
		mov ebx, g
		mov ecx, r
		mov eax, a
		shl ebx, 8
		shl ecx, 16
		shl eax, 24
		or edx, ebx
		or edx, ecx
		or edx, eax
		mov result, edx
	}

#ifdef DEBUG
	{
		unsigned long verify;

		/* The same conversion again, with every channel masked. */
		__asm
		{
			mov edx, color
			fld dword ptr [edx]
			fld dword ptr [edx + 4]
			fld dword ptr [edx + 8]
			fld dword ptr [edx + 12]
			fld multiplier
			fmul st(4), st
			fmul st(3), st
			fmul st(2), st
			fmulp st(1), st
			fistp verify
			and verify, UNSIGNED_CHAR_MAX
			mov edx, verify
			fistp verify
			and verify, UNSIGNED_CHAR_MAX
			shl verify, 8
			or edx, verify
			fistp verify
			and verify, UNSIGNED_CHAR_MAX
			shl verify, 16
			or edx, verify
			fistp verify
			shl verify, 24
			or edx, verify
			mov verify, edx
		}

		match_assert(BITMAPS_INLINES_H, 198, verify == result);
	}
#endif

	return result;
}

inline unsigned long __cdecl real_rgb_color_to_pixel32(real_rgb_color const *color)
{
	real scale = 255.0f;
	unsigned long result = 0;

	match_assert_valid_real_rgb_color(BITMAPS_INLINES_H, 211, color);

	__asm
	{
		mov edx, color
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld scale
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, UNSIGNED_CHAR_MAX
		mov edx, result
		fistp result
		and result, UNSIGNED_CHAR_MAX
		shl result, 8
		or edx, result
		fistp result
		and result, UNSIGNED_CHAR_MAX
		shl result, 16
		or edx, result
		mov result, edx
	}

	return result;
}

inline unsigned long __cdecl real_a_rgb_color_to_pixel32(real alpha, real_rgb_color const *color)
{
	real scale = 255.0f;
	unsigned long result = 0;

	match_assert(BITMAPS_INLINES_H, 253, alpha>=0.0f && alpha<=1.0f);
	match_assert_valid_real_rgb_color(BITMAPS_INLINES_H, 254, color);

	__asm
	{
		mov edx, color
		fld alpha
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld scale
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, UNSIGNED_CHAR_MAX
		mov edx, result
		fistp result
		and result, UNSIGNED_CHAR_MAX
		shl result, 8
		or edx, result
		fistp result
		and result, UNSIGNED_CHAR_MAX
		shl result, 16
		or edx, result
		fistp result
		shl result, 24
		or edx, result
		mov result, edx
	}

	return result;
}

inline unsigned long __cdecl real_alpha_to_pixel32(real alpha)
{
	real scale = 255.0f;
	unsigned long result = 0;

	match_assert(BITMAPS_INLINES_H, 301, alpha>=0.0f && alpha<=1.0f);

	__asm
	{
		fld alpha
		fld scale
		fmulp st(1), st
		fistp result
		shl result, 24
	}

	return result;
}

inline unsigned long real_alpha_intensity_to_pixel32(real alpha, real intensity)
{
	unsigned long pixel = 0;
	real_argb_color color;

	match_assert(BITMAPS_INLINES_H, 344, alpha>=0.0f && alpha<=1.0f);
	match_assert(BITMAPS_INLINES_H, 345, intensity>=0.0f && intensity<=1.0f);

	color.alpha = alpha;
	color.red = intensity;
	color.green = intensity;
	color.blue = intensity;

	pixel = real_argb_color_to_pixel32(&color);

	return pixel;
}

#endif // __BITMAPS_INLINES_H__
