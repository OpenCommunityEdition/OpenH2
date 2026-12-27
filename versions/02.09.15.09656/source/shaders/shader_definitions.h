#ifndef __SHADER_DEFINITIONS_H__
#define __SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SHADER_LIGHT_RESPONSE_DEFINITION_TAG 'slit'
#define SHADER_PASS_DEFINITION_TAG 'spas'
#define SHADER_TEMPLATE_DEFINITION_TAG 'stem'

enum e_shader_parameter_type
{
	_shader_parameter_type_bitmap = 0,
	_shader_parameter_type_value,
	_shader_parameter_type_color,
	_shader_parameter_type_switch,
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
	_shader_animation_type_bitmap_index,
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
	_shader_component_mask_x_uniform_scale,
	_shader_component_mask_y_uniform_scale,
	_shader_component_mask_z_uniform_scale,
	_shader_component_mask_w_uniform_scale,
	_shader_component_mask_xy_2d_scale,
	_shader_component_mask_zw_2d_scale,
	_shader_component_mask_xy_2d_translation,
	_shader_component_mask_zw_2d_translation,
	_shader_component_mask_xyzw_2d_simple_transform,
	_shader_component_mask_xyw_row1_2d_affine_transform,
	_shader_component_mask_xyw_row2_2d_affine_transform,
	_shader_component_mask_xyz_3d_scale,
	_shader_component_mask_xyz_3d_translation,
	_shader_component_mask_xyzw_row1_3d_affine_transform,
	_shader_component_mask_xyzw_row2_3d_affine_transform,
	_shader_component_mask_xyzw_row3_3d_affine_transform,
	k_shader_component_mask_count
};

enum e_shader_postprocess_layer
{
	_shader_postprocess_layer_texture_accumulate = 0,
	_shader_postprocess_layer_environment_map,
	_shader_postprocess_layer_self_illumination,
	_shader_postprocess_layer_overlay,
	_shader_postprocess_layer_transparent,
	_shader_postprocess_layer_lightmap_indirect,
	_shader_postprocess_layer_diffuse,
	_shader_postprocess_layer_specular,
	_shader_postprocess_layer_shadow_generate,
	_shader_postprocess_layer_shadow_apply,
	_shader_postprocess_layer_boom,
	_shader_postprocess_layer_fog,
	_shader_postprocess_layer_spherical_harmonics_prt,
	_shader_postprocess_layer_active_camo,
	_shader_postprocess_layer_water_edge_blend,
	_shader_postprocess_layer_decal,
	_shader_postprocess_layer_active_camo_stencil_modulate,
	_shader_postprocess_layer_hologram,
	_shader_postprocess_layer_light_albedo,
	k_shader_postprocess_layer_count
};

enum e_shader_texture_extern
{
	_shader_texture_extern_none = 0,
	_shader_texture_extern_vector_normalization,
	_shader_texture_extern_bump_accumulation,
	_shader_texture_extern_target_texture_accumulate,
	_shader_texture_extern_utility_buffer,
	_shader_texture_extern_target_frame_buffer,
	_shader_texture_extern_target_z,
	_shader_texture_extern_front_buffer,
	_shader_texture_extern_target_shadow,
	_shader_texture_extern_light_falloff,
	_shader_texture_extern_light_gel,
	_shader_texture_extern_lightmap,
	_shader_texture_extern_light_falloff_or_gel,
	_shader_texture_extern_shadow_buffer,
	_shader_texture_extern_gradient_separate,
	_shader_texture_extern_gradient_product,
	_shader_texture_extern_hud_bitmap,
	_shader_texture_extern_active_camo,
	_shader_texture_extern_texture_camera,
	_shader_texture_extern_water_reflection,
	_shader_texture_extern_water_refraction,
	_shader_texture_extern_auxiliary1,
	_shader_texture_extern_auxiliary2,
	_shader_texture_extern_particle_distortion,
	_shader_texture_extern_convolution1,
	_shader_texture_extern_convolution2,
	_shader_texture_extern_active_camo_bump,
	_shader_texture_extern_first_person_scope,
	k_shader_texture_extern_count
};

enum e_shader_bitmap_property
{
	_shader_bitmap_property_diffuse_map = 0,
	_shader_bitmap_property_lightmap_emissive_map,
	_shader_bitmap_property_lightmap_alphatest_map,
	_shader_bitmap_property_lightmap_translucent_map,
	_shader_bitmap_property_active_camo_bump_map = 4
};

enum e_shader_color_property
{
	_shader_color_property_lightmap_emissive_color = 0,
	_shader_color_property_lightmap_translucent_color
};

enum e_shader_value_property
{
	_shader_value_property_lightmap_emissive_power = 0,
	_shader_value_property_lightmap_resolution_scale,
	_shader_value_property_lightmap_half_life,
	_shader_value_property_lightmap_diffuse_scale,
	_shader_value_property_lightmap_translucent_alpha,
	_shader_value_property_lightmap_foliage_scale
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
	_shader_framebuffer_blend_function_constant_color_blend,
	_shader_framebuffer_blend_function_inverse_constant_color_blend,
	_shader_framebuffer_blend_function_none,
	NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS
};

enum e_shader_template_flags
{
	_shader_template_force_active_camo_bit = 0
};

/* How much larger or smaller than usual a shader appears, for its level of detail. */
enum e_shader_level_of_detail_bias
{
	_shader_level_of_detail_bias_none = 0,
	_shader_level_of_detail_bias_4x_size,
	_shader_level_of_detail_bias_2x_size,
	_shader_level_of_detail_bias_half_size,
	_shader_level_of_detail_bias_quarter_size,
	_shader_level_of_detail_bias_never,
	k_shader_level_of_detail_bias_count
};

/* s_shader_definition.flags */
enum e_shader_flags
{
	_shader_water_bit = 0,
	_shader_sort_first_bit,
	_shader_no_active_camo_bit
};

/* s_shader_pass_postprocess_implementation_new.required_texture_externs, a bit for every e_shader_texture_extern: these two are asked for */
enum
{
	_shader_pass_implementation_reflection_bit = _shader_texture_extern_water_reflection,
	_shader_pass_implementation_refraction_bit = _shader_texture_extern_water_refraction
};

/* ---------- types */

struct s_tag_block_index
{
	word start_index : 9;
	word count : 7;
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

struct s_shader_definition
{
	tag_reference shader_template;
	string_id material_name;
	tag_block runtime_properties;
	byte unknown14[2];
	word flags;
	tag_block parameters;
	tag_block postprocess_definition;
	byte unknown28[4];
	tag_block predicted_resources;
	tag_reference light_response;
	word level_of_detail_bias;
	word specular_type;
	word lightmap_type;
	word pad42;
	real lightmap_specular_brightness;
	real lightmap_ambient_bias;
	tag_block postprocess_properties;
	real added_depth_bias_offset;
	real added_depth_bias_slope_scale;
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
	byte unknown28[12];
};

struct s_shader_template_category
{
	string_id name;
	tag_block parameters;
};

struct s_shader_template
{
	tag_data documentation;
	string_id default_material_name;
	byte unknownc[2];
	word flags;
	tag_block properties;
	tag_block categories;
	tag_reference light_response;
	byte unknown28[24];
	tag_reference auxiliary1_shader;
	short auxiliary1_layer;
	byte unknown4a[2];
	tag_reference auxiliary2_shader;
	short auxiliary2_layer;
	byte unknown56[2];
	tag_block postprocess_definition;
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
	byte unknown28[4];
};

struct s_shader_pass
{
	tag_data documentation;
	tag_block parameters;
	byte unknown10[12];
	tag_block postprocess_definition;
};

#pragma pack(push, 2)

struct s_shader_template_postprocess_level_of_detail_new
{
	s_tag_block_index layers;
	unsigned long available_layer_flags;
	real projected_height_percentage;
};

struct s_shader_template_postprocess_pass_new
{
	tag_reference pass;
	s_tag_block_index implementations;
};

struct s_shader_template_postprocess_implementation_new
{
	s_tag_block_index bitmaps;
	s_tag_block_index pixel_constants;
	s_tag_block_index vertex_constants;
};

struct s_shader_pass_postprocess_implementation_new
{
	s_tag_block_index textures;
	s_tag_block_index render_states;
	s_tag_block_index texture_states;
	unsigned long pixel_shader[60]; /* a D3DPIXELSHADERDEF */
	s_tag_block_index ps_fragments;
	s_tag_block_index ps_permutations;
	s_tag_block_index ps_combiners;
	byte unknownfc[4];
	long vertex_shader_index;
	unsigned long required_color_externs[2];
	unsigned long required_value_externs[2];
	unsigned long required_switch_externs[1];
	unsigned long required_texture_externs;
	s_tag_block_index default_render_states;
	s_tag_block_index render_state_externs;
	s_tag_block_index texture_state_externs;
	s_tag_block_index pixel_constant_externs;
	s_tag_block_index vertex_constant_externs;

	/* Nothing in the game reads the rest. */
	s_tag_block_index ps_constants;
	s_tag_block_index vs_constants;
	s_tag_block_index ps_constant_info;
	s_tag_block_index vs_constant_info;
	s_tag_block_index render_state_info;
	s_tag_block_index texture_state_info;
};

#pragma pack(pop)

#pragma pack(push, 1)

struct s_render_state
{
	byte state_index;
	unsigned long value;
};

#pragma pack(pop)

/* Where a parameter of the shader goes. */
struct s_shader_template_postprocess_remapping_new
{
	union
	{
		struct
		{
			byte transform_index;
			byte unused[2];
			byte source_index;
		} bitmap;

		struct
		{
			word constant_index : 4;
			word register_bank : 1;
			word component_mask : 5;
			word transform_index : 3;
			word texture_stage_index : 3;
			byte unused;
			byte source_index;
		} vertex_constant;

		struct
		{
			word fragment_index : 3;
			word permutation_index : 3;
			word combiner_stage_index : 4;
			word constant_index : 1;
			word pad : 5;
			byte component_mask : 3;
			byte value_function : 3;
			byte pad2 : 2;
			byte source_index;
		} pixel_constant;
	};
};

struct s_shader_template_postprocess_definition_new
{
	s_shader_template_postprocess_level_of_detail_new const *get_level_of_detail(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&levels_of_detail, index, s_shader_template_postprocess_level_of_detail_new);
	}

	s_tag_block_index const *get_layer(long index) const
	{
		return (s_tag_block_index const *)layers.address + index;
	}

	s_shader_template_postprocess_pass_new const *get_pass(long index) const
	{
		return (s_shader_template_postprocess_pass_new const *)passes.address + index;
	}

	s_shader_template_postprocess_implementation_new const *get_implementation(long index) const
	{
		return (s_shader_template_postprocess_implementation_new const *)implementations.address + index;
	}

	s_shader_template_postprocess_remapping_new const *get_remapping(long index) const
	{
		return (s_shader_template_postprocess_remapping_new const *)remappings.address + index;
	}

	tag_block levels_of_detail;
	tag_block layers;
	tag_block passes;
	tag_block implementations;
	tag_block remappings;
};

struct s_shader_pass_postprocess_texture_new
{
	char bitmap_parameter_index;
	char texture_extern_index;
	byte texture_stage_index;
	byte flags;
};

struct s_shader_pass_postprocess_texture_state
{
	byte unused_filter : 4;
	byte minification_filter : 4;
	byte magnification_filter : 4;
	byte mipmap_filter : 4;
	byte alpha_kill : 4;
	byte color_key_operation : 4;
	byte maximum_anisotropy : 4;
	byte maximum_mipmap_level : 4;
	byte address_u;
	byte address_v;
	byte address_w;
	unsigned long border_color;
	unsigned long color_key_color;
	unsigned long color_sign;
	unsigned long mipmap_lod_bias;
};

/* A constant or state that the game supplies. */
struct s_shader_pass_postprocess_extern_new
{
	union
	{
		struct
		{
			word constant_index : 4;
			word register_bank : 1;
			word component_mask : 5;
			word pad : 3;
			word texture_stage_index : 3;
			byte unused;
			byte extern_index;
		} vertex_constant;

		struct
		{
			word fragment_index : 3;
			word permutation_index : 3;
			word combiner_stage_index : 4;
			word constant_index : 1;
			word scale_bias : 1;
			word pad : 4;
			byte component_mask : 3;
			byte value_function : 3;
			byte pad2 : 2;
			byte extern_index;
		} pixel_constant;

		struct
		{
			byte render_state;
			byte parameter_type;
			byte unused;
			byte extern_index;
		} render_state;

		struct
		{
			byte texture_stage_index;
			byte texture_state;
			byte parameter_type;
			byte extern_index;
		} texture_state;
	};
};

struct s_pixel_shader_fragment
{
	short switch_parameter_index;
	s_tag_block_index permutations;
};

struct s_pixel_shader_permutation_new
{
	short enum_index;
	word flags;
	s_tag_block_index combiners;
};

struct s_pixel_shader_combiner
{
	unsigned long rgb_inputs;
	unsigned long rgb_outputs;
	unsigned long alpha_inputs;
	unsigned long alpha_outputs;
	unsigned long constant0;
	unsigned long constant1;
	byte unknown18[8];
};

struct s_shader_pass_postprocess_definition_new
{
	s_shader_pass_postprocess_implementation_new const *get_implementation(long index) const
	{
		return (s_shader_pass_postprocess_implementation_new const *)implementations.address + index;
	}

	s_shader_pass_postprocess_texture_new const *get_texture(long index) const
	{
		return (s_shader_pass_postprocess_texture_new const *)textures.address + index;
	}

	s_render_state const *get_render_state(long index) const
	{
		return (s_render_state const *)render_states.address + index;
	}

	s_shader_pass_postprocess_texture_state const *get_texture_state(long index) const
	{
		return (s_shader_pass_postprocess_texture_state const *)texture_states.address + index;
	}

	s_pixel_shader_fragment const *get_ps_fragment(long index) const
	{
		return (s_pixel_shader_fragment const *)ps_fragments.address + index;
	}

	s_pixel_shader_permutation_new const *get_ps_permutation(long index) const
	{
		return (s_pixel_shader_permutation_new const *)ps_permutations.address + index;
	}

	s_pixel_shader_combiner const *get_ps_combiner(long index) const
	{
		return (s_pixel_shader_combiner const *)ps_combiners.address + index;
	}

	s_shader_pass_postprocess_extern_new const *get_extern(long index) const
	{
		return (s_shader_pass_postprocess_extern_new const *)externs.address + index;
	}

	tag_block implementations;
	tag_block textures;
	tag_block render_states;
	tag_block texture_states;
	tag_block ps_fragments;
	tag_block ps_permutations;
	tag_block ps_combiners;
	tag_block externs;

	tag_block constants;
	tag_block constant_info;

	tag_block old_implementations;
};

struct s_shader_postprocess_bitmap_new
{
	long bitmap_group_index;
	long bitmap_index;
	real log_bitmap_dimension;
};

#pragma pack(push, 2)

struct s_shader_postprocess_level_of_detail_new
{
	unsigned long available_layer_flags;
	s_tag_block_index layers;
};

#pragma pack(pop)

struct s_shader_postprocess_implementation_new
{
	s_tag_block_index bitmap_transforms;
	s_tag_block_index render_states;
	s_tag_block_index texture_states;
	s_tag_block_index pixel_constants;
	s_tag_block_index vertex_constants;
};

struct s_shader_postprocess_overlay_new
{
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_postprocess_overlay_reference
{
	short overlay_index;
	short type;
};

struct s_shader_postprocess_animated_parameter
{
	s_tag_block_index overlay_references;
};

/* What an animated parameter writes to. */
struct s_shader_postprocess_animated_parameter_reference
{
	union
	{
		struct
		{
			byte transform_index;
			byte unused[2];
			byte parameter_index;
		} bitmap;

		struct
		{
			word constant_index : 4;
			word register_bank : 1;
			word component_mask : 5;
			word transform_index : 3;
			word texture_stage_index : 3;
			byte unused;
			byte parameter_index;
		} vertex_constant;

		struct
		{
			word fragment_index : 3;
			word permutation_index : 3;
			word combiner_stage_index : 4;
			word constant_index : 1;
			word pad : 5;
			byte component_mask : 3;
			byte value_function : 3;
			byte pad2 : 2;
			byte parameter_index;
		} pixel_constant;

		struct
		{
			byte render_state;
			byte parameter_type;
			byte unused;
			byte parameter_index;
		} render_state;

		struct
		{
			byte texture_stage_index;
			byte texture_state;
			byte parameter_type;
			byte parameter_index;
		} texture_state;
	};
};

struct s_shader_postprocess_bitmap_property
{
	short bitmap_index;
	short animated_parameter_index;
};

struct s_shader_postprocess_color_property
{
	real_rgb_color color;
};

struct s_shader_postprocess_value_property
{
	real value;
};

struct s_shader_postprocess_definition_new
{
	s_shader_postprocess_bitmap_new const *get_bitmap(long index) const
	{
		return (s_shader_postprocess_bitmap_new const *)bitmaps.address + index;
	}

	unsigned long const *get_pixel_constant(long index) const
	{
		return (unsigned long const *)pixel_constants.address + index;
	}

	real_vector4d const *get_vertex_constant(long index) const
	{
		return (real_vector4d const *)vertex_constants.address + index;
	}

	s_shader_postprocess_level_of_detail_new const *get_level_of_detail(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&levels_of_detail, index, s_shader_postprocess_level_of_detail_new);
	}

	s_tag_block_index const *get_layer(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&layers, index, s_tag_block_index);
	}

	s_tag_block_index const *get_pass(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&passes, index, s_tag_block_index);
	}

	s_shader_postprocess_implementation_new const *get_implementation(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&implementations, index, s_shader_postprocess_implementation_new);
	}

	s_shader_postprocess_overlay_new const *get_overlay(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&overlays, index, s_shader_postprocess_overlay_new);
	}

	s_shader_postprocess_overlay_reference const *get_overlay_reference(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&overlay_references, index, s_shader_postprocess_overlay_reference);
	}

	s_shader_postprocess_animated_parameter const *get_parameter(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&parameters, index, s_shader_postprocess_animated_parameter);
	}

	s_shader_postprocess_animated_parameter_reference const *get_parameter_reference(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&animated_parameter_references, index, s_shader_postprocess_animated_parameter_reference);
	}

	s_shader_postprocess_bitmap_property const *get_bitmap_property(e_shader_bitmap_property property) const
	{
		return TAG_BLOCK_GET_ELEMENT(&bitmap_properties, property, s_shader_postprocess_bitmap_property);
	}

	s_shader_postprocess_color_property const *get_color_property(e_shader_color_property property) const
	{
		return TAG_BLOCK_GET_ELEMENT(&color_properties, property, s_shader_postprocess_color_property);
	}

	s_shader_postprocess_value_property const *get_value_property(e_shader_value_property property) const
	{
		return TAG_BLOCK_GET_ELEMENT(&value_properties, property, s_shader_postprocess_value_property);
	}

	long shader_template_index;
	tag_block bitmaps;
	tag_block pixel_constants;
	tag_block vertex_constants;
	tag_block levels_of_detail;
	tag_block layers;
	tag_block passes;
	tag_block implementations;
	tag_block overlays;
	tag_block overlay_references;
	tag_block parameters;
	tag_block animated_parameter_references;
	tag_block bitmap_properties;
	tag_block color_properties;
	tag_block value_properties;
	tag_block old_levels_of_detail;
};

#endif // __SHADER_DEFINITIONS_H__
