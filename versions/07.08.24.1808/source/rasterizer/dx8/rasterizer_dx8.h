#ifndef __RASTERIZER_DX8_H__
#define __RASTERIZER_DX8_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "math/real_math.h"
#include "rasterizer/dx8/rasterizer_dx8_vertex_shaders.h"

/* ---------- constants */

enum
{
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 2
};

/* the constants of the vertex shaders */
enum
{
	VSH_CONSTANTS__VIEWPROJ_OFFSET = 0,
#ifdef TAG_BUILD
	VSH_CONSTANTS__VIEWPROJ_COUNT = 5,
#else
	VSH_CONSTANTS__VIEWPROJ_COUNT = 6,
	VSH_CONSTANTS__FOG_OFFSET = 6,
	VSH_CONSTANTS__FOG_COUNT = 2,
#endif
	VSH_CONSTANTS__TEXSCALE_OFFSET = 8,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3,
#ifdef TAG_BUILD
	VSH_CONSTANTS__FAKELIGHT_OFFSET = 5,
#else
	VSH_CONSTANTS__FAKELIGHT_OFFSET = 11,
#endif
	VSH_CONSTANTS__FAKELIGHT_COUNT = 4,
#ifdef TAG_BUILD
	VSH_CONSTANTS__NODEMATRIX_OFFSET = 9,
#else
	VSH_CONSTANTS__NODEMATRIX_OFFSET = 22,
#endif
#ifdef TAG_BUILD
	VSH_CONSTANTS__INVERSE_OFFSET = 91,
#else
	VSH_CONSTANTS__INVERSE_OFFSET = 88,
#endif
	VSH_CONSTANTS__INVERSE_COUNT = 3,
	VSH_CONSTANTS__SCREENPROJ_OFFSET = 91,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

/* the vertex shaders read each part of a vertex from a stream of its own */
enum
{
	_rasterizer_vertex_stream_position = 0,
	_rasterizer_vertex_stream_node_weights,
	_rasterizer_vertex_stream_texcoord,
	_rasterizer_vertex_stream_tangent_space
};

/* ---------- prototypes */

void rasterizer_set_vertex_shader(short vertex_shader_index);

/* ---------- globals */

#ifdef TAG_BUILD
extern IDirect3D8 *global_d3d_object;
#endif
extern IDirect3DDevice8 *global_d3d_device;
extern D3DCAPS8 global_d3d_caps;

#endif // __RASTERIZER_DX8_H__
