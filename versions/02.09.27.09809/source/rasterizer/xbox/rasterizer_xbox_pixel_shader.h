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

#endif

#endif // __RASTERIZER_XBOX_PIXEL_SHADER_H__
