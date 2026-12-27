#ifndef __COLOR_MATH_H__
#define __COLOR_MATH_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_rgb_colors_interpolate_in_hsv_space_bit = 0,
	_rgb_colors_interpolate_along_farthest_hue_path_bit,
	NUMBER_OF_RGB_COLORS_INTERPOLATE_FLAGS,
};

enum e_global_color
{
	_global_color_white,
	_global_color_grey,
	_global_color_black,
	_global_color_red,
	_global_color_green,
	_global_color_blue,
	_global_color_cyan,
	_global_color_yellow,
	_global_color_magenta,
	_global_color_pink,
	_global_color_lightblue,
	_global_color_orange,
	_global_color_purple,
	_global_color_aqua,
	_global_color_darkgreen,
	_global_color_salmon,
	_global_color_violet,
	k_number_of_global_colors,
};

/* ---------- macros */

#define match_assert_valid_real_rgb_color(file, line, color) \
	match_vassert(file, line, valid_real_rgb_color(color), \
		csprintf(temporary, "%s: assert_valid_real_rgb_color(%f, %f, %f)", \
			#color, (color)->red, (color)->green, (color)->blue))

#define match_assert_valid_real_argb_color(file, line, color) \
	match_vassert(file, line, valid_real_argb_color(color), \
		csprintf(temporary, "%s: assert_valid_real_argb_color(%f, %f, %f, %f)", \
			#color, (color)->alpha, (color)->red, (color)->green, (color)->blue))

/* ---------- types */

typedef unsigned long pixel32;

union byte_rgb_color
{
	unsigned char n[3];
	struct
	{
		unsigned char red;
		unsigned char green;
		unsigned char blue;
	};
};

union rgb_color
{
	unsigned short n[3];
	struct
	{
		unsigned short red;
		unsigned short green;
		unsigned short blue;
	};
};

union real_rgb_color
{
	real n[3];
	struct
	{
		real red;
		real green;
		real blue;
	};
};

union byte_argb_color
{
	unsigned char n[4];
	unsigned long integer;
	struct
	{
		unsigned char alpha;
		union
		{
			byte_rgb_color rgb;
			struct
			{
				unsigned char red;
				unsigned char green;
				unsigned char blue;
			};
		};
	};
};

union argb_color
{
	unsigned short n[4];
	struct
	{
		unsigned short alpha;
		union
		{
			rgb_color rgb;
			struct
			{
				unsigned short red;
				unsigned short green;
				unsigned short blue;
			};
		};
	};
};

union real_argb_color
{
	real n[4];
	struct
	{
		real alpha;
		union
		{
			real_rgb_color rgb;
			struct
			{
				real red;
				real green;
				real blue;
			};
		};
	};
};

union hsv_color
{
	unsigned short n[3];
	struct
	{
		unsigned short hue;
		unsigned short saturation;
		unsigned short value;
	};
};

union real_hsv_color
{
	real n[3];
	struct
	{
		real hue;
		real saturation;
		real value;
	};
};

/* ---------- prototypes */

real real_rgb_color_brightness(real_rgb_color const *color);
hsv_color *rgb_color_to_hsv_color(rgb_color const *rgb, hsv_color *hsv);
rgb_color *hsv_color_to_rgb_color(hsv_color const *hsv, rgb_color *rgb);
real_hsv_color *real_rgb_color_to_real_hsv_color(real_rgb_color const *rgb, real_hsv_color *hsv);
real_rgb_color *real_hsv_color_to_real_rgb_color(real_hsv_color const *hsv, real_rgb_color *rgb);
real_argb_color *argb_color_to_real_argb_color(argb_color const *argb, real_argb_color *real_argb);
real_rgb_color *rgb_color_to_real_rgb_color(rgb_color const *rgb, real_rgb_color *real_rgb);
real_argb_color *pixel32_to_real_argb_color(unsigned long pixel, real_argb_color *color);
real_rgb_color *pixel32_to_real_rgb_color(unsigned long pixel, real_rgb_color *color);
real_rgb_color *rgb_colors_interpolate(real_rgb_color *rgb_result, unsigned long flags, real_rgb_color const *rgb_lower_bound, real_rgb_color const *rgb_upper_bound, real u);
real_rgb_color *rgb_colors_interpolate_and_scale(real_rgb_color *rgb_result, unsigned long flags, real_argb_color const *argb_lower_bound, real_argb_color const *argb_upper_bound, real_rgb_color const *rgb_scale, real u);
unsigned long __cdecl real_argb_color_to_pixel32(real_argb_color const *color);
unsigned long __cdecl real_rgb_color_to_pixel32(real_rgb_color const *color);
unsigned long __cdecl real_a_rgb_color_to_pixel32(real alpha, real_rgb_color const *color);
unsigned long __cdecl real_alpha_to_pixel32(real alpha);
unsigned long real_alpha_intensity_to_pixel32(real alpha, real intensity);

/* ---------- globals */

/* These are defined in cseries.cpp. */
extern real_argb_color const *global_real_argb_color_table;
extern long const global_real_argb_color_table_size;

extern real_argb_color const *global_real_argb_white;
extern real_argb_color const *global_real_argb_grey;
extern real_argb_color const *global_real_argb_black;
extern real_argb_color const *global_real_argb_red;
extern real_argb_color const *global_real_argb_green;
extern real_argb_color const *global_real_argb_blue;
extern real_argb_color const *global_real_argb_cyan;
extern real_argb_color const *global_real_argb_yellow;
extern real_argb_color const *global_real_argb_magenta;
extern real_argb_color const *global_real_argb_pink;
extern real_argb_color const *global_real_argb_lightblue;
extern real_argb_color const *global_real_argb_orange;
extern real_argb_color const *global_real_argb_purple;
extern real_argb_color const *global_real_argb_aqua;
extern real_argb_color const *global_real_argb_darkgreen;
extern real_argb_color const *global_real_argb_salmon;
extern real_argb_color const *global_real_argb_violet;

extern real_rgb_color const *global_real_rgb_white;
extern real_rgb_color const *global_real_rgb_grey;
extern real_rgb_color const *global_real_rgb_black;
extern real_rgb_color const *global_real_rgb_red;
extern real_rgb_color const *global_real_rgb_green;
extern real_rgb_color const *global_real_rgb_blue;
extern real_rgb_color const *global_real_rgb_cyan;
extern real_rgb_color const *global_real_rgb_yellow;
extern real_rgb_color const *global_real_rgb_magenta;
extern real_rgb_color const *global_real_rgb_pink;
extern real_rgb_color const *global_real_rgb_lightblue;
extern real_rgb_color const *global_real_rgb_orange;
extern real_rgb_color const *global_real_rgb_purple;
extern real_rgb_color const *global_real_rgb_aqua;
extern real_rgb_color const *global_real_rgb_darkgreen;
extern real_rgb_color const *global_real_rgb_salmon;
extern real_rgb_color const *global_real_rgb_violet;

#endif // __COLOR_MATH_H__
