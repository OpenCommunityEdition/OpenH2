#ifndef __SHADER_DEFINITIONS_H__
#define __SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math_types.h"
#include "shaders/shader_state_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SHADER_PASS_DEFINITION_TAG 'spas'
#define SHADER_TEMPLATE_DEFINITION_TAG 'stem'

enum e_shader_parameter_type
{
	_shader_parameter_type_bitmap = 0,
	_shader_parameter_type_value,
	_shader_parameter_type_color,
	k_shader_parameter_type_count
};

enum e_shader_animation_type
{
	_shader_animation_type_bitmap_scale_uniform = 0,
	_shader_animation_type_bitmap_scale_x,
	_shader_animation_type_bitmap_scale_y,
	_shader_animation_type_bitmap_scale_z,
	_shader_animation_type_bitmap_translation_x,
	_shader_animation_type_bitmap_translation_y,
	_shader_animation_type_bitmap_translation_z,
	_shader_animation_type_bitmap_rotation_angle,
	_shader_animation_type_bitmap_rotation_axis_x,
	_shader_animation_type_bitmap_rotation_axis_y,
	_shader_animation_type_bitmap_rotation_axis_z,
	_shader_animation_type_value,
	_shader_animation_type_color,
	k_shader_animation_type_count
};

/* What a parameter writes to a constant. */
enum e_shader_component_mask
{
	_shader_component_mask_x_value = 0,
	_shader_component_mask_y_value,
	_shader_component_mask_z_value,
	_shader_component_mask_w_value,
	_shader_component_mask_xyz_rgb_color,
	_shader_component_mask_xy_2d_scale,
	_shader_component_mask_zw_2d_scale,
	_shader_component_mask_xyzw_2d_simple_transform,
	_shader_component_mask_xyw_row1_2d_affine_transform,
	_shader_component_mask_xyw_row2_2d_affine_transform,
	_shader_component_mask_xyzw_row1_3d_affine_transform,
	_shader_component_mask_xyzw_row2_3d_affine_transform,
	_shader_component_mask_xyzw_row3_3d_affine_transform,
	k_shader_component_mask_count
};

enum e_shader_texture_extern
{
	_shader_texture_extern_none = 0,
	_shader_texture_extern_vector_normalization,
	_shader_texture_extern_target_bump_accumulate,
	_shader_texture_extern_target_texture_accumulate,
	_shader_texture_extern_target_utility,
	_shader_texture_extern_target_light_accumulate,
	_shader_texture_extern_target_z,
	_shader_texture_extern_target_frontbuffer,
	_shader_texture_extern_target_shadow,
	_shader_texture_extern_light_falloff,
	_shader_texture_extern_light_gel,
	_shader_texture_extern_lightmap,
	k_shader_texture_extern_count
};

/* s_shader_template_property.type */
enum e_shader_property_type
{
	_shader_property_type_unused = 0,
	_shader_property_type_diffuse_map,
	_shader_property_type_lightmap_emissive_map,
	_shader_property_type_lightmap_emissive_color,
	_shader_property_type_lightmap_emissive_power,
	_shader_property_type_lightmap_resolution_scale,
	k_number_of_shader_template_properties
};

enum e_shader_framebuffer_blend_function
{
	_shader_framebuffer_blend_function_alpha_blend = 0,
	_shader_framebuffer_blend_function_multiply,
	_shader_framebuffer_blend_function_double_multiply,
	_shader_framebuffer_blend_function_add,
	_shader_framebuffer_blend_function_subtract,
	_shader_framebuffer_blend_function_component_min,
	_shader_framebuffer_blend_function_component_max,
	_shader_framebuffer_blend_function_alpha_multiply_add,
	NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS
};

/* A value that the game supplies, see rasterizer_shader_get_value_override. */
enum
{
	_shader_value_extern_object_function = 6,
	k_shader_constant_extern_count = 33
};

/* s_shader_pass_constant.type, of a vertex shader */
enum
{
	_shader_constant_type_vn = 0,
	_shader_constant_type_cn,
	k_shader_constant_type_count
};

/* s_shader_definition.runtime_flags */
enum
{
	_shader_runtime_postprocessed_bit = 0,
	_shader_runtime_transparent_bit,
	k_shader_runtime_flag_count
};

/* s_shader_template_definition.runtime_flags */
enum
{
	_shader_template_runtime_postprocessed_bit = 0,
	k_shader_template_runtime_flag_count
};

/* s_shader_template_parameter.flags */
enum
{
	_shader_template_parameter_animated_bit = 0,
	k_shader_template_parameter_flag_count
};

/* s_shader_template_pass_reference.layer */
enum e_shader_template_layer
{
	_shader_template_layer_bump_accumulate = 0,
	_shader_template_layer_texture_accumulate,
	_shader_template_layer_environment_map,
	_shader_template_layer_self_illumination,
	_shader_template_layer_overlay,
	_shader_template_layer_transparent,
	k_shader_template_layer_count
};

enum e_shader_global_lighting_model
{
	_shader_global_lighting_model_legacy = 0,
	_shader_global_lighting_model_bump_lightmap_separate_envmap,
	_shader_global_lighting_model_bump_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap,
	k_shader_global_lighting_model_count
};

/* s_shader_pass_definition.runtime_flags */
enum
{
	_shader_pass_runtime_postprocessed_bit = 0,
	k_shader_pass_runtime_flag_count
};

/* s_shader_template_parameter.bitmap_animation_flags */
enum
{
	_shader_template_bitmap_animation_scale_uniform_bit = 0,
	_shader_template_bitmap_animation_scale_bit,
	_shader_template_bitmap_animation_translation_bit,
	_shader_template_bitmap_animation_rotation_bit,
	k_shader_template_bitmap_animation_flag_count
};

/* s_shader_pass_implementation.target */
enum e_shader_pass_target
{
	_shader_pass_target_bump_accumulate = 0,
	_shader_pass_target_texture_accumulate,
	_shader_pass_target_utility,
	_shader_pass_target_light_accumulate,
	_shader_pass_target_depth,
	k_shader_pass_target_count
};

/* s_shader_pass_constant.type and register_index, of a pixel shader */
enum
{
	k_shader_pixel_shader_combiner_count = 9,
	k_shader_pixel_shader_register_count = 2,
	k_shader_pixel_shader_component_mask_count = _shader_component_mask_xyz_rgb_color + 1
};

/* s_shader_pass_parameter.flags */
enum
{
	_shader_pass_parameter_no_bitmap_lod_bit = 0,
	_shader_pass_parameter_required_bit,
	k_shader_pass_parameter_flag_count
};

/* s_shader_pass_texture.bitmap_type */
enum e_shader_bitmap_type
{
	_shader_bitmap_type_2d = 0,
	_shader_bitmap_type_3d,
	_shader_bitmap_type_cube_map,
	k_shader_bitmap_type_count
};

/* s_shader_pass_texture.default_usage */
enum e_shader_texture_usage
{
	_shader_texture_usage_add = 0,
	_shader_texture_usage_multiply,
	_shader_texture_usage_detail,
	_shader_texture_usage_vector,
	_shader_texture_usage_add_zero_alpha,
	_shader_texture_usage_multiply_zero_alpha,
	_shader_texture_usage_detail_zero_alpha,
	_shader_texture_usage_vector_zero_alpha,
	k_shader_texture_usage_count
};

enum
{
	k_maximum_parameters_per_shader = 64,
	k_number_of_shader_animation_property_types = k_shader_animation_type_count,
	k_maximum_parameters_per_shader_template_category = 64,
	k_maximum_categories_per_shader_template = 16,
	k_maximum_mixers_per_shader_template_pass = 16,
	k_maximum_pass_references_per_shader_template = 16,
	k_maximum_textures_per_shader_pass_implementation = 4,
	k_maximum_vertex_shader_constants_per_shader_pass_implementation = 32,
	k_maximum_pixel_shader_constants_per_shader_pass_implementation = 32,
	k_maximum_implementations_per_shader_pass = 16
};

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct enum_definition;
struct tag_block_definition;
struct tag_group;
struct tag_reference_definition;
#endif

/* ---------- types */

struct s_shader_runtime_constant
{
	long register_index;
	long type;
	real values[4];
};

struct s_shader_animation_property
{
	word type;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_parameter
{
	string_id name;
	word type;
	tag_reference bitmap;
	real value;
	real_rgb_color color;
	tag_block animation_properties;
};

/* Values of the parameters that the template has properties for. */
struct s_shader_runtime_properties
{
	tag_reference diffuse_map;
	tag_reference lightmap_emissive_map;
	real_rgb_color lightmap_emissive_color;
	real lightmap_emissive_power;
	real lightmap_resolution_scale;
};

struct s_shader_definition
{
	tag_reference shader_template;
	string_id material_name;
	tag_block runtime_properties;                 /* s_shader_runtime_properties */
	word runtime_flags;
	word pad22;
	tag_block parameters;                         /* s_shader_parameter */

	/* s_shader_postprocess_global_lighting_model */
	tag_block postprocess_definition;

	long runtime_profile_taco;

	/* long, by global lighting model */
	tag_block lighting_model_indices;
};

struct s_shader_template_property
{
	word type;
	string_id parameter_name;
};

struct s_shader_template_parameter
{
	string_id name;
	tag_data explanation;
	word type;
	word flags;
	tag_reference default_bitmap;
	real default_value;
	real_rgb_color default_color;
	word bitmap_type;
	word pad3e;
	word bitmap_animation_flags;
	word pad42;
};

struct s_shader_template_category
{
	string_id name;
	tag_block parameters;                         /* s_shader_template_parameter */
};

struct s_shader_template_mixer
{
	string_id input_parameter_names[2];
	string_id output_parameter_name;
};

struct s_shader_template_pass_reference
{
	word layer;
	word pad2;
	tag_reference shader_pass;
	tag_block mixers;                             /* s_shader_template_mixer */
};

struct s_shader_template_global_lighting_model_reference
{
	word lighting_model;
	word pad2;
	tag_block passes;                             /* s_shader_template_pass_reference */
};

/* A template of the time before lighting models. */
struct s_shader_template_definition_v1
{
	tag_data documentation;
	string_id default_material_name;
	word runtime_flags;
	word pad1a;
	tag_block properties;
	tag_block categories;
	tag_reference light_response;
	tag_block passes;                             /* s_shader_template_pass_reference */
};

struct s_shader_template_definition
{
	tag_data documentation;
	string_id default_material_name;
	long pad18;
	word runtime_flags;
	word pad1e;
	tag_block properties;                         /* s_shader_template_property */
	tag_block categories;                         /* s_shader_template_category */
	tag_reference light_response;
	tag_block global_lighting_models;             /* s_shader_template_global_lighting_model_reference */
};

struct s_shader_pass_parameter
{
	string_id name;
	tag_data explanation;
	word type;
	word flags;
	tag_reference default_bitmap;
	real default_value;
	real_rgb_color default_color;
};

struct s_shader_pass_definition
{
	tag_data documentation;
	tag_block parameters;                         /* s_shader_pass_parameter */
	word runtime_flags;
	word pad22;
	tag_block implementations;                    /* s_shader_pass_implementation */
	tag_block postprocess_implementations;        /* s_shader_pass_postprocess_implementation */
};

struct s_shader_pass_texture
{
	string_id source_parameter_name;
	word source_extern;
	word pad6;
	word default_usage;
	word mode;

	/* set when the tag is postprocessed */
	short bitmap_type;

	word dot_mapping;
	word input_stage;
	word pad12;
	s_shader_texture_state state;
};

/* Where a parameter of the shader, or a value of the game, goes. */
struct s_shader_pass_constant
{
	string_id parameter_name;
	word source_extern;

	/* the bank of registers of a vertex shader, the combiner of a pixel shader */
	word type;

	short register_index;
	word component_mask;
};

struct s_shader_pass_implementation
{
	word target;
	word pad2;
	tag_block textures;                           /* s_shader_pass_texture */
	byte pad10[16];
	tag_block vertex_shader_constants;            /* s_shader_pass_constant */
	word hack_pixel_shader;
	word pad2e;
	tag_data pixel_shader_code;
	tag_block pixel_shader_constants;             /* s_shader_pass_constant */
	s_shader_state state;
	unsigned long pixel_shader[60];
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_shader_reference;
extern tag_reference_definition global_shader_template_reference;
extern tag_reference_definition global_shader_pass_reference;
extern tag_block_definition global_shader_parameter_block;
extern enum_definition shader_template_global_lighting_model_enum;
extern enum_definition shader_pass_constant_override_enum_definition;
extern tag_group shader_group;
extern tag_group shader_template_group;
extern tag_group shader_pass_group;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
char *global_lighting_format_proc(long tag_index, tag_block *block, long element_index, char *string);
#endif

#include "shaders/shader_postprocess_definitions.h"

#endif // __SHADER_DEFINITIONS_H__
