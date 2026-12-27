#ifndef __RASTERIZER_XBOX_PIXEL_SHADER_H__
#define __RASTERIZER_XBOX_PIXEL_SHADER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifdef _XBOX
#include <xtl.h>

/* ---------- types */

struct pixel_shader
{
	D3DPIXELSHADERDEF definition;
};

/* ---------- globals */

/* The variable hides the type: write struct pixel_shader for the type after this. */
extern pixel_shader pixel_shader;

#else

#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"

/* ---------- types */

struct pixel_shader
{
	XBOX_D3DPixelShaderDef definition;
};

/* ---------- globals */

/* still filled in 2007 by a few functions; nothing draws with it */
extern pixel_shader pixel_shader;

#endif

#endif // __RASTERIZER_XBOX_PIXEL_SHADER_H__
