#ifndef __RASTERIZER_SCREEN_EFFECT_DEFINITIONS_H__
#define __RASTERIZER_SCREEN_EFFECT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SCREEN_EFFECT_DEFINITION_TAG 'egor'

enum
{
	k_screen_effect_texture_stage_count = 4,
	k_maximum_convolutions_per_rasterizer_screen_effect_pass_reference = 2,
	k_maximum_pass_references_per_rasterizer_screen_effect = 8
};

/* s_rasterizer_screen_effect_pass_reference.target */
enum
{
	_screen_effect_target_framebuffer = 0,
	_screen_effect_target_texaccum,
	_screen_effect_target_texaccum_small,
	_screen_effect_target_texaccum_tiny,
	_screen_effect_target_copy_framebuffer_to_texaccum
};

/* s_rasterizer_screen_effect_pass_reference.texcoord_generation */
enum
{
	_screen_effect_texcoord_default = 0,
	_screen_effect_texcoord_viewport_normalized,
	_screen_effect_texcoord_viewport_relative,
	_screen_effect_texcoord_framebuffer_relative,
	_screen_effect_texcoord_zero
};

/* s_rasterizer_screen_effect_texcoord_generation_advanced_control.flags */
enum
{
	_screen_effect_texcoord_scaled_by_z_far_bit = 0
};

/* s_rasterizer_screen_effect_convolution.flags */
enum
{
	_screen_effect_convolution_only_when_primary_active_bit = 0,
	_screen_effect_convolution_only_when_secondary_active_bit,
	_screen_effect_convolution_zoom_bit
};

/* ---------- types */

struct s_rasterizer_screen_effect_texcoord_generation_advanced_control
{
	word flags[k_screen_effect_texture_stage_count];
	real_vector4d offsets[k_screen_effect_texture_stage_count];
};

struct s_rasterizer_screen_effect_convolution
{
	word flags;
	byte unused[0x42];
	real convolution_amount;
	real filter_scale;
	real filter_box_factor;
	real zoom_falloff_radius;
	real zoom_cutoff_radius;
	real resolution_scale;
};

struct s_rasterizer_screen_effect_pass_reference
{
	tag_data explanation;
	short shader_pass_index;
	word pad;
	char primary_off_secondary_off_implementation_index;
	char primary_on_secondary_off_implementation_index;
	char primary_off_secondary_on_implementation_index;
	char primary_on_secondary_on_implementation_index;
	byte unused0[0x40];
	word texcoord_generation[k_screen_effect_texture_stage_count];

	/* s_rasterizer_screen_effect_texcoord_generation_advanced_control */
	tag_block texcoord_offsets;

	word target;
	byte unused1[0x42];

	/* s_rasterizer_screen_effect_convolution */
	tag_block convolutions;
};

struct s_rasterizer_screen_effect_definition
{
	byte unused0[0x40];
	tag_reference shader;
	byte unused1[0x40];

	/* s_rasterizer_screen_effect_pass_reference */
	tag_block passes;
};

#endif // __RASTERIZER_SCREEN_EFFECT_DEFINITIONS_H__
