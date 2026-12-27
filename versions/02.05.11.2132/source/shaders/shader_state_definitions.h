#ifndef __SHADER_STATE_DEFINITIONS_H__
#define __SHADER_STATE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_shader_state_channels
{
	_shader_state_channels_all = 0,
	_shader_state_channels_color_only,
	_shader_state_channels_alpha_only,
	_shader_state_channels_custom,
	k_shader_state_channels_count
};

enum e_shader_state_alpha_blend_mode
{
	_shader_state_alpha_blend_mode_disabled = 0,
	_shader_state_alpha_blend_mode_add,
	_shader_state_alpha_blend_mode_multiply,
	_shader_state_alpha_blend_mode_add_source_times_destination_alpha,
	_shader_state_alpha_blend_mode_add_source_times_source_alpha,
	_shader_state_alpha_blend_mode_add_destination_times_inverse_source_alpha,
	_shader_state_alpha_blend_mode_alpha_blend,
	_shader_state_alpha_blend_mode_custom,
	k_shader_state_alpha_blend_mode_count
};

enum e_shader_state_depth_mode
{
	_shader_state_depth_mode_disabled = 0,
	_shader_state_depth_mode_default_opaque,
	_shader_state_depth_mode_default_opaque_write,
	_shader_state_depth_mode_default_transparent,
	_shader_state_depth_mode_custom,
	k_shader_state_depth_mode_count
};

/* s_shader_state_channels_state.flags */
enum
{
	_shader_state_channel_red_bit = 0,
	_shader_state_channel_green_bit,
	_shader_state_channel_blue_bit,
	_shader_state_channel_alpha_bit,
	k_shader_state_channel_count
};

enum e_shader_state_blend_function
{
	_shader_state_blend_function_add = 0,
	_shader_state_blend_function_subtract,
	_shader_state_blend_function_reverse_subtract,
	_shader_state_blend_function_min,
	_shader_state_blend_function_max,
	_shader_state_blend_function_add_signed,
	_shader_state_blend_function_reverse_subtract_signed,
	_shader_state_blend_function_logic_op,
	k_shader_state_blend_function_count
};

enum e_shader_state_blend_factor
{
	_shader_state_blend_factor_zero = 0,
	_shader_state_blend_factor_one,
	_shader_state_blend_factor_source_color,
	_shader_state_blend_factor_inverse_source_color,
	_shader_state_blend_factor_source_alpha,
	_shader_state_blend_factor_inverse_source_alpha,
	_shader_state_blend_factor_destination_color,
	_shader_state_blend_factor_inverse_destination_color,
	_shader_state_blend_factor_destination_alpha,
	_shader_state_blend_factor_inverse_destination_alpha,
	_shader_state_blend_factor_source_alpha_saturate,
	_shader_state_blend_factor_constant_color,
	_shader_state_blend_factor_inverse_constant_color,
	_shader_state_blend_factor_constant_alpha,
	_shader_state_blend_factor_inverse_constant_alpha,
	k_shader_state_blend_factor_count
};

/* s_shader_state_alpha_blend_state.logic_op_flags */
enum
{
	k_shader_state_logic_op_flag_count = 4
};

/* s_shader_state_alpha_test_state.flags */
enum
{
	_shader_state_alpha_test_enabled_bit = 0,
	_shader_state_sample_alpha_to_coverage_bit,
	_shader_state_sample_alpha_to_one_bit,
	k_shader_state_alpha_test_flag_count
};

enum e_shader_state_compare_function
{
	_shader_state_compare_function_never = 0,
	_shader_state_compare_function_less,
	_shader_state_compare_function_equal,
	_shader_state_compare_function_less_or_equal,
	_shader_state_compare_function_greater,
	_shader_state_compare_function_not_equal,
	_shader_state_compare_function_greater_or_equal,
	_shader_state_compare_function_always,
	k_shader_state_compare_function_count
};

/* s_shader_state_depth_state.mode */
enum
{
	_shader_state_depth_buffer_mode_use_z = 0,
	_shader_state_depth_buffer_mode_use_w,
	k_shader_state_depth_buffer_mode_count
};

/* s_shader_state_depth_state.flags */
enum
{
	_shader_state_depth_write_bit = 0,
	_shader_state_depth_offset_points_bit,
	_shader_state_depth_offset_lines_bit,
	_shader_state_depth_offset_triangles_bit,
	_shader_state_depth_clip_control_dont_cull_primitive_bit,
	_shader_state_depth_clip_control_clamp_bit,
	_shader_state_depth_clip_control_ignore_w_sign_bit,
	k_shader_state_depth_flag_count
};

enum e_shader_state_cull_mode
{
	_shader_state_cull_mode_none = 0,
	_shader_state_cull_mode_cw,
	_shader_state_cull_mode_ccw,
	k_shader_state_cull_mode_count
};

enum e_shader_state_front_face
{
	_shader_state_front_face_cw = 0,
	_shader_state_front_face_ccw,
	k_shader_state_front_face_count
};

/* s_shader_state_fill_state.flags */
enum
{
	_shader_state_fill_flat_shading_bit = 0,
	_shader_state_fill_edge_antialiasing_bit,
	k_shader_state_fill_flag_count
};

enum e_shader_state_fill_mode
{
	_shader_state_fill_mode_solid = 0,
	_shader_state_fill_mode_wireframe,
	_shader_state_fill_mode_points,
	k_shader_state_fill_mode_count
};

/* s_shader_state_misc_state.flags */
enum
{
	_shader_state_misc_yuv_to_rgb_bit = 0,
	_shader_state_misc_16_bit_dither_bit,
	_shader_state_misc_32_bit_dxt1_noise_bit,
	k_shader_state_misc_flag_count
};

/* s_shader_state_constant.constant, of a render state */
enum e_shader_state_constant
{
	_shader_state_constant_blend_color = 0,
	_shader_state_constant_blend_alpha,
	_shader_state_constant_alpha_test_reference,
	_shader_state_constant_z_slope_scale,
	_shader_state_constant_z_slope_offset,
	_shader_state_constant_line_width,
	_shader_state_constant_fog_color,
	k_number_of_shader_state_constants
};

enum e_shader_texture_state_address_mode
{
	_shader_texture_state_address_mode_wrap = 0,
	_shader_texture_state_address_mode_mirror,
	_shader_texture_state_address_mode_clamp,
	_shader_texture_state_address_mode_border,
	_shader_texture_state_address_mode_clamp_to_edge,
	k_shader_texture_state_address_mode_count
};

enum e_shader_texture_state_filter
{
	_shader_texture_state_filter_none = 0,
	_shader_texture_state_filter_point,
	_shader_texture_state_filter_linear,
	_shader_texture_state_filter_anisotropic,
	_shader_texture_state_filter_quincunx,
	_shader_texture_state_filter_gaussian_cubic,
	k_shader_texture_state_filter_count
};

enum e_shader_texture_state_anisotropy
{
	_shader_texture_state_anisotropy_none = 0,
	_shader_texture_state_anisotropy_2_tap,
	_shader_texture_state_anisotropy_3_tap,
	_shader_texture_state_anisotropy_4_tap,
	k_shader_texture_state_anisotropy_count
};

/* s_shader_texture_state_kill_state.flags */
enum
{
	_shader_texture_state_alpha_kill_bit = 0,
	k_shader_texture_state_kill_flag_count
};

enum e_shader_texture_state_colorkey_mode
{
	_shader_texture_state_colorkey_mode_disabled = 0,
	_shader_texture_state_colorkey_mode_zero_alpha,
	_shader_texture_state_colorkey_mode_zero_argb,
	_shader_texture_state_colorkey_mode_kill,
	k_shader_texture_state_colorkey_mode_count
};

/* s_shader_texture_state_misc_state.component_sign_flags */
enum
{
	k_shader_texture_state_component_sign_flag_count = 4
};

/* s_shader_state_constant.constant, of a texture state */
enum e_shader_texture_state_constant
{
	_shader_texture_state_constant_mipmap_bias = 0,
	_shader_texture_state_constant_colorkey_color,
	_shader_texture_state_constant_border_color,
	_shader_texture_state_constant_border_alpha,
	_shader_texture_state_constant_bumpenv_matrix_00,
	_shader_texture_state_constant_bumpenv_matrix_01,
	_shader_texture_state_constant_bumpenv_matrix_10,
	_shader_texture_state_constant_bumpenv_matrix_11,
	_shader_texture_state_constant_bumpenv_luminance_scale,
	_shader_texture_state_constant_bumpenv_luminance_offset,
	k_number_of_shader_texture_state_constants
};

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct enum_definition;
struct tag_block_definition;
#endif

/* ---------- types */

struct s_shader_state_channels_state
{
	word flags;
	word pad2;
};

struct s_shader_state_alpha_blend_state
{
	word blend_function;
	word source_blend_factor;
	word destination_blend_factor;
	word pad6;
	unsigned long blend_color;
	word logic_op_flags;
	word pade;
};

struct s_shader_state_alpha_test_state
{
	word flags;
	word compare_function;
	byte reference;
	byte pad5[3];
};

struct s_shader_state_depth_state
{
	word mode;
	word compare_function;
	word flags;
	word pad6;
	real z_slope_scale;
	real z_slope_offset;
};

struct s_shader_state_cull_state
{
	word mode;
	word front_face;
};

struct s_shader_state_fill_state
{
	word flags;
	word fill_mode;
	word back_fill_mode;
	word pad6;
	real line_width;
};

struct s_shader_state_misc_state
{
	word flags;
	word pad2;
	unsigned long fog_color;
};

struct s_shader_state_constant
{
	string_id source_parameter_name;
	word source_extern;
	word constant;
};

/* Each block has an element when its state is not one of the common ones. */
struct s_shader_state
{
	word channels;
	word alpha_blend_mode;
	word depth_mode;
	word pad6;
	tag_block channels_state;                     /* s_shader_state_channels_state */
	tag_block alpha_blend_state;                  /* s_shader_state_alpha_blend_state */
	tag_block alpha_test_state;                   /* s_shader_state_alpha_test_state */
	tag_block depth_state;                        /* s_shader_state_depth_state */
	tag_block cull_state;                         /* s_shader_state_cull_state */
	tag_block fill_state;                         /* s_shader_state_fill_state */
	tag_block misc_state;                         /* s_shader_state_misc_state */
	tag_block constants;                          /* s_shader_state_constant */
};

struct s_shader_texture_state_address_state
{
	word u_address_mode;
	word v_address_mode;
	word w_address_mode;
	word pad6;
};

struct s_shader_texture_state_filter_state
{
	word mag_filter;
	word min_filter;
	word mip_filter;
	word pad6;
	real mipmap_bias;

	/* 0: all of them */
	short maximum_mipmap_index;

	word anisotropy;
};

struct s_shader_texture_state_kill_state
{
	word flags;
	word pad2;
	word colorkey_mode;
	word pad6;
	unsigned long colorkey_color;
};

struct s_shader_texture_state_misc_state
{
	word component_sign_flags;
	word pad2;
	unsigned long border_color;
};

struct s_shader_texture_state
{
	tag_block address_state;                      /* s_shader_texture_state_address_state */
	tag_block filter_state;                       /* s_shader_texture_state_filter_state */
	tag_block kill_state;                         /* s_shader_texture_state_kill_state */
	tag_block misc_state;                         /* s_shader_texture_state_misc_state */
	tag_block constants;                          /* s_shader_state_constant */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern enum_definition shader_state_common_channels_enum_definition;
extern enum_definition shader_state_common_alpha_blend_mode_enum_definition;
extern enum_definition shader_state_common_depth_mode_enum_definition;
extern tag_block_definition shader_state_channels_state_block;
extern tag_block_definition shader_state_alpha_blend_state_block;
extern tag_block_definition shader_state_alpha_test_state_block;
extern tag_block_definition shader_state_depth_state_block;
extern tag_block_definition shader_state_cull_state_block;
extern tag_block_definition shader_state_fill_state_block;
extern tag_block_definition shader_state_misc_state_block;
extern tag_block_definition shader_state_constant_block;
extern tag_block_definition shader_texture_state_address_state_block;
extern tag_block_definition shader_texture_state_filter_state_block;
extern tag_block_definition shader_texture_state_kill_state_block;
extern tag_block_definition shader_texture_state_misc_state_block;
extern tag_block_definition shader_texture_state_constant_block;
#endif

#endif // __SHADER_STATE_DEFINITIONS_H__
