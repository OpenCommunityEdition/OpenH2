#ifndef __SHADER_POSTPROCESS_H__
#define __SHADER_POSTPROCESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_shader_template_parameter.bitmap_animation_flags */
enum e_shader_bitmap_animation_flags
{
	_shader_bitmap_animation_scale_uniform_bit = 0,
	_shader_bitmap_animation_scale_bit,
	_shader_bitmap_animation_translation_bit,
	_shader_bitmap_animation_rotation_bit,
	_shader_bitmap_animation_index_bit
};

/* s_shader_parameter.flags */
enum e_shader_parameter_flags
{
	_shader_parameter_animation_is_constant_bit = 0
};

/* ---------- types */

/* s_shader_definition.runtime_properties */
struct s_shader_properties
{
	tag_reference diffuse_map;
	tag_reference lightmap_emissive_map;
	real_rgb_color lightmap_emissive_color;
	real lightmap_emissive_power;
	real lightmap_resolution_scale;
	real lightmap_half_life;
	real lightmap_diffuse_scale;
	tag_reference alphatest_map;
	tag_reference translucent_map;
	real_rgb_color lightmap_translucent_color;
	real lightmap_translucent_alpha;
	real lightmap_foliage_scale;
};

/* ---------- prototypes */

bool shader_postprocess_build(long shader_index, tag_block const *shader_parameter_block, long shader_template_index, long light_response_index, tag_block *result_property_block, tag_block *result);
void shader_postprocess_remove_unused_parameters(long shader_index, tag_block *shader_parameter_block, long shader_template_index, long light_response_index);
void shader_pass_postprocess_remove_unused_parameters(long shader_pass_index);

#endif // __SHADER_POSTPROCESS_H__
