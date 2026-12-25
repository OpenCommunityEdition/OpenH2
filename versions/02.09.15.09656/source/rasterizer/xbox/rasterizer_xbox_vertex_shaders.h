#ifndef __RASTERIZER_XBOX_VERTEX_SHADERS_H__
#define __RASTERIZER_XBOX_VERTEX_SHADERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_vertex_shader_screen = 0,

	NUMBER_OF_VERTEX_SHADERS
};

/* the constants of the vertex shaders that are written in assembly */
enum
{
	VSH_CONSTANTS__INVERSE_XFORM_START_INDEX = 78,
	VSH_CONSTANTS__INVERSE_XFORM_COUNT = 3,
	VSH_CONSTANTS__SCREENPROJ_START_INDEX = 81,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,
	VSH_CONSTANTS__SCREENPROJ2_START_INDEX = 86,
	VSH_CONSTANTS__SCREENPROJ2_COUNT = 6
};

/* ---------- macros */

/* the vertex data register of the position, which ends a vertex */
#define VSDE_VERTEX 0

/* ---------- types */

struct vertex_shader_desc
{
	unsigned long const *declaration;
	unsigned long const *code;
	unsigned long handle;
	unsigned long size;
	long vertex_declaration_index;
};

/* ---------- globals */

extern vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

#endif // __RASTERIZER_XBOX_VERTEX_SHADERS_H__
