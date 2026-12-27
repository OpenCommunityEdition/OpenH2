#ifndef __PIXEL_SHADER_BUILDER_H__
#define __PIXEL_SHADER_BUILDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"

/* ---------- constants */

enum
{
	k_pixel_shader_texture_stage_count = 4
};

enum e_pixel_shader_texture_mode
{
	_pixel_shader_texture_mode_2d = 0,
	_pixel_shader_texture_mode_3d,
	_pixel_shader_texture_mode_cube_map,
	_pixel_shader_texture_mode_passthrough,
	_pixel_shader_texture_mode_texkill,
	_pixel_shader_texture_mode_2d_dependent_ar,
	_pixel_shader_texture_mode_2d_dependent_gb,
	_pixel_shader_texture_mode_2d_bumpenv,
	_pixel_shader_texture_mode_2d_bumpenv_luminance,
	_pixel_shader_texture_mode_3d_brdf,
	_pixel_shader_texture_mode_dot_product,
	_pixel_shader_texture_mode_dot_product_2d,
	_pixel_shader_texture_mode_dot_product_3d,
	_pixel_shader_texture_mode_dot_product_cube_map,
	_pixel_shader_texture_mode_dot_product_zw,
	_pixel_shader_texture_mode_dot_reflect_diffuse,
	_pixel_shader_texture_mode_dot_reflect_specular,
	_pixel_shader_texture_mode_dot_reflect_specular_const,
	_pixel_shader_texture_mode_none,
	k_pixel_shader_texture_mode_count
};

enum e_pixel_shader_dot_mapping
{
	_pixel_shader_dot_mapping_zero_to_one = 0,
	_pixel_shader_dot_mapping_signed_d3d,
	_pixel_shader_dot_mapping_signed_gl,
	_pixel_shader_dot_mapping_signed_nv,
	_pixel_shader_dot_mapping_hilo_zero_to_one,
	_pixel_shader_dot_mapping_hilo_signed_hemisphere_d3d,
	_pixel_shader_dot_mapping_hilo_signed_hemisphere_gl,
	_pixel_shader_dot_mapping_hilo_signed_hemisphere_nv,
	k_pixel_shader_dot_mapping_count
};

/* ---------- forward declarations */

struct XBOX_D3DPixelShaderDef;

/* ---------- prototypes */

/* The arrays have an element for each texture stage. */
void build_pixel_shader_texture_stages(long const *texture_modes, long const *texture_dot_mappings, long const *texture_input_stages, XBOX_D3DPixelShaderDef *result);
void build_pixel_shader(s_parse_combiner const *combiners, long combiner_count, XBOX_D3DPixelShaderDef *result);
void build_default_pixel_shader(XBOX_D3DPixelShaderDef *result);
void build_pixel_shader_register(e_parse_register register_index, e_parse_register_mapping register_mapping, byte *result);

#ifndef _XBOX
char const *debug_pixel_shader_register_mapping(long input);
char const *debug_pixel_shader_register(long input);
char const *debug_pixel_shader_register_channel(long input, bool alpha);
#endif

#endif // __PIXEL_SHADER_BUILDER_H__
