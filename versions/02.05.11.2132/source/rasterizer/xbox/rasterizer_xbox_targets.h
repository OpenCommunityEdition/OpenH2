#ifndef __RASTERIZER_XBOX_TARGETS_H__
#define __RASTERIZER_XBOX_TARGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_rasterizer_target
{
	_rasterizer_target_render_primary = 0,
	_rasterizer_target_render_secondary,
	_rasterizer_target_shadow_primary,
	_rasterizer_target_shadow_secondary,
	_rasterizer_target_z,
	_rasterizer_target_sun_glow_primary,
	_rasterizer_target_sun_glow_secondary,
	_rasterizer_target_bump_accumulate,
	_rasterizer_target_diffuse_accumulate,
	_rasterizer_target_texture_accumulate,
	_rasterizer_target_depth_of_field_near,
	_rasterizer_target_unused_11,
	_rasterizer_target_motion_sensor = 12,
	_rasterizer_target_unused_13,
	_rasterizer_target_unused_14,
	_rasterizer_target_water,
	_rasterizer_target_bloom_source,
	_rasterizer_target_bloom_target,
	_rasterizer_target_dynamic_environment_map_face0 = 18,
	_rasterizer_target_dynamic_environment_map_face1,
	_rasterizer_target_dynamic_environment_map_face2,
	_rasterizer_target_dynamic_environment_map_face3,
	_rasterizer_target_dynamic_environment_map_face4,
	_rasterizer_target_dynamic_environment_map_face5,

	NUMBER_OF_RASTERIZER_TARGETS
};

/* rasterizer_window_begin_parameters.rasterizer_target */
enum e_rasterizer_window_target
{
	_rasterizer_window_target_render_primary = 0,
	_rasterizer_window_target_render_secondary,
	_rasterizer_window_target_dynamic_environment_map
};

/* ---------- forward declarations */

struct D3DSurface;
struct D3DCubeTexture;
struct D3DVertexBuffer;

/* ---------- globals */

extern D3DSurface *global_d3d_surface_b;
extern D3DCubeTexture *global_d3d_texture_dynamic_cubemap;
extern D3DVertexBuffer *global_d3d_stream_bloom_source[];
extern D3DVertexBuffer *global_d3d_stream_bloom_position[];

#endif // __RASTERIZER_XBOX_TARGETS_H__
