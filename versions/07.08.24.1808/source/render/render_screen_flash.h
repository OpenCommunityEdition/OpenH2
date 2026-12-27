#ifndef __RENDER_SCREEN_FLASH_H__
#define __RENDER_SCREEN_FLASH_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"

/* ---------- constants */

enum
{
	_render_screen_flash_type_none = 0,
	_render_screen_flash_type_lighten,
	_render_screen_flash_type_darken,
	_render_screen_flash_type_max,
	_render_screen_flash_type_min,
	_render_screen_flash_type_invert,
	_render_screen_flash_type_tint,
	NUMBER_OF_RENDER_SCREEN_FLASH_TYPES
};

/* ---------- types */

struct render_screen_flash
{
	long type;
	real intensity;
	real_argb_color color;
};

#endif // __RENDER_SCREEN_FLASH_H__
