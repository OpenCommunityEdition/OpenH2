#ifndef __RASTERIZER_DX9_SCREEN_EFFECT_H__
#define __RASTERIZER_DX9_SCREEN_EFFECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The pixel shaders of rasterizer_dx9_screen_effect.cpp. Only _shader_flash and the count have their names from the program. */
enum
{
	_shader_flash = 0,
	_shader_screen_effect_bloom_composite,
	_shader_screen_effect2,
	_shader_screen_effect3,
	_shader_screen_effect4,
	_shader_screen_effect5,

	_NUM_rasterizer_dx9_screen_effect
};

/* ---------- prototypes */

void rasterizer_screen_effect_initialize(void);
void rasterizer_screen_effect_dispose(void);
void rasterizer_screen_effect_set_pixel_shader(long shader_index);

#endif // __RASTERIZER_DX9_SCREEN_EFFECT_H__
