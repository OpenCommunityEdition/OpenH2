#ifndef __RASTERIZER_DX9_VERTEX_SHADERS_H__
#define __RASTERIZER_DX9_VERTEX_SHADERS_H__
#pragma once

/* ---------- headers */

#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- constants */

/* 17 in 2004. rasterizer_dx9_text.cpp uses the second one; that the first one is the one of rasterizer_dx9_debug.cpp is a guess. */
enum
{
	_vertex_shader_debug= 0,
	_vertex_shader_screen,
	NUMBER_OF_VERTEX_SHADERS
};

/* ---------- types */

struct vertex_shader_desc
{
	IDirect3DVertexShader9 *shader;
	unsigned long const *code;
};

/* ---------- globals */

extern vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

#endif // __RASTERIZER_DX9_VERTEX_SHADERS_H__
