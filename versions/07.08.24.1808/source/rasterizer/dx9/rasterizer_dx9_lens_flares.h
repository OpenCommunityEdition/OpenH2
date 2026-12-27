#ifndef __RASTERIZER_DX9_LENS_FLARES_H__
#define __RASTERIZER_DX9_LENS_FLARES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- constants */

/* The pixel shaders of rasterizer_lens_flares.cpp. Only _shader_sun_clear has its name from the program. */
enum
{
	_shader_lens_flare0 = 0,
	_shader_sun_clear,
	_shader_sun_texture,
	_shader_lens_flare3,
	_shader_sun_glow,

	k_lens_flare_pixel_shader_count
};

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

long rasterizer_sun_glow_occlude(long lens_flare_index, real_point3d const *point, long rasterizer_target);
long rasterizer_sun_glow_draw(long lens_flare_index, real_point3d const *point, long rasterizer_target);

/* ---------- globals */

extern IDirect3DPixelShader9 *lens_flare_pixel_shaders[k_lens_flare_pixel_shader_count];

#endif // __RASTERIZER_DX9_LENS_FLARES_H__
