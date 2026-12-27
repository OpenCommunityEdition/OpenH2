#ifndef __RASTERIZER_XBOX_TARGETS_H__
#define __RASTERIZER_XBOX_TARGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* As in 2004 without its two targets for depth of field, which uses the first two for convolutions now. The last one is new. */
enum e_rasterizer_target
{
	_rasterizer_target_render_primary = 0,
	_rasterizer_target_texture_accumulate,
	_rasterizer_target_dynamic_environment_map,
	_rasterizer_target_z,
	_rasterizer_target_display,
	_rasterizer_target_bloom_primary,
	_rasterizer_target_bloom_secondary,
	_rasterizer_target_shadow_buffer,
	_rasterizer_target_shadow_primary,
	_rasterizer_target_shadow_secondary,
	_rasterizer_target_shadow_tertiary,
	_rasterizer_target_auxiliary1,
	_rasterizer_target_dynamic_gamma,
	_rasterizer_target_autoexposure_gamma_lut,
	_rasterizer_target_sun_glow_primary,
	_rasterizer_target_sun_glow_secondary,
	_rasterizer_target_render_secondary,
	_rasterizer_target_active_camo,
	_rasterizer_target_texture_camera,
	_rasterizer_target_water_reflection,
	_rasterizer_target_water_refraction,
	_rasterizer_target_particle_distortion,
	_rasterizer_target_z_texture,
	_rasterizer_target_convolution0,
	_rasterizer_target_convolution1,
	_rasterizer_target_convolution2,
	_rasterizer_target_motion_sensor = 27,
	_rasterizer_target_dynamic_environment_map_face0 = 31,
	_rasterizer_target_dynamic_environment_map_face1,
	_rasterizer_target_dynamic_environment_map_face2,
	_rasterizer_target_dynamic_environment_map_face3,
	_rasterizer_target_dynamic_environment_map_face4,
	_rasterizer_target_dynamic_environment_map_face5,
	_rasterizer_target_render_resolved,

	k_rasterizer_target_count
};

/* ---------- forward declarations */

struct IDirect3DSurface9;
struct IDirect3DTexture9;

/* ---------- prototypes */

void rasterizer_target_set_resolution(long rasterizer_target, long width, long height);
bool rasterizer_target_is_usable(long rasterizer_target);
bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y);
void rasterizer_target_deallocate_from_texture_cache(long rasterizer_target);
IDirect3DTexture9 *rasterizer_target_get_d3d_texture(long rasterizer_target);
IDirect3DSurface9 *rasterizer_target_get_d3d_surface(long rasterizer_target);
IDirect3DSurface9 *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index);
long rasterizer_target_get_mipmap_count(long rasterizer_target);
bool rasterizer_target_is_allocated(long rasterizer_target);
bool rasterizer_target_allocate_from_texture_cache(long rasterizer_target, long width, long height);
bool rasterizer_targets_initialize(void);
void rasterizer_targets_idle(void);

#endif // __RASTERIZER_XBOX_TARGETS_H__
