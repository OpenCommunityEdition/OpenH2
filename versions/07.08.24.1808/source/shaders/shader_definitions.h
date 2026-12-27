#ifndef __SHADER_DEFINITIONS_H__
#define __SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#ifdef TAG_BUILD
#include "shaders/shader_state_definitions.h"
#endif
#include "tag_files/tag_groups.h"

/* ---------- constants */

#ifdef TAG_BUILD
/* s_shader_definition.runtime_flags */
enum
{
	_shader_runtime_postprocessed_bit = 0,
	_shader_runtime_invalid_bit,
	_shader_runtime_transparent_bit
};
#endif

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
	_shader_bitmap_property_active_camo_bump_map = 4,
#ifdef TAG_BUILD
	k_shader_bitmap_property_count
#endif
};

enum e_shader_color_property
{
	_shader_color_property_lightmap_emissive_color = 0,
	_shader_color_property_lightmap_translucent_color,
#ifdef TAG_BUILD
	k_shader_color_property_count
#endif
};

enum e_shader_value_property
{
	_shader_value_property_lightmap_emissive_power = 0,
	_shader_value_property_lightmap_resolution_scale,
	_shader_value_property_lightmap_half_life,
	_shader_value_property_lightmap_diffuse_scale,
	_shader_value_property_lightmap_translucent_alpha,
	_shader_value_property_lightmap_foliage_scale,
#ifdef TAG_BUILD
	k_shader_value_property_count
#endif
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
	_shader_property_type_lightmap_half_life,
	_shader_property_type_lightmap_diffuse_scale,
	_shader_property_type_lightmap_alphatest_map,
	_shader_property_type_lightmap_translucent_map,
	_shader_property_type_lightmap_translucent_color,
	_shader_property_type_lightmap_translucent_alpha,
	_shader_property_type_active_camo_bump_map,
	_shader_property_type_lightmap_foliage_scale,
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
	_shader_framebuffer_blend_function_constant_color_blend,
	_shader_framebuffer_blend_function_inverse_constant_color_blend,
	_shader_framebuffer_blend_function_none,
	NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS
};

enum e_shader_template_flags
{
	_shader_template_force_active_camo_bit = 0,
#ifdef TAG_BUILD
	_shader_template_water_bit,
	_shader_template_foliage_bit,
	_shader_template_hide_standard_parameters_bit
#endif
};

#ifdef TAG_BUILD
/* s_shader_template_parameter.flags */
enum e_shader_template_parameter_flags
{
	_shader_template_parameter_animated_bit = 0,
	_shader_template_parameter_hide_bitmap_reference_bit
};

/* s_shader_template_parameter.bitmap_animation_flags */
enum e_shader_template_bitmap_animation_flags
{
	_shader_template_bitmap_animation_scale_uniform_bit = 0,
	_shader_template_bitmap_animation_scale_bit,
	_shader_template_bitmap_animation_translation_bit,
	_shader_template_bitmap_animation_rotation_bit,
	_shader_template_bitmap_animation_index_bit
};
#endif

/* How much larger or smaller than usual a shader appears, for its level of detail. */
enum e_shader_level_of_detail_bias
{
	_shader_level_of_detail_bias_none = 0,
	_shader_level_of_detail_bias_4x_size,
	_shader_level_of_detail_bias_2x_size,
	_shader_level_of_detail_bias_half_size,
	_shader_level_of_detail_bias_quarter_size,
	_shader_level_of_detail_bias_never,
	_shader_level_of_detail_bias_cinematic, /* as none, but twice the size in cinematics; the name is made up */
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
#ifdef TAG_BUILD
	word flags;
#endif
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
	word runtime_flags;
	word flags;
	tag_block parameters;
	tag_block postprocess_definition;
	long runtime_profile_taco;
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

#ifdef TAG_BUILD
/* The runtime flags of templates, light responses and passes are set by the postprocessing of the tags. */
enum
{
	_shader_template_runtime_postprocessed_bit = 0,
	_shader_template_runtime_invalid_bit
};

enum
{
	_shader_pass_runtime_postprocessed_bit = 0,
	_shader_pass_runtime_invalid_bit
};

enum
{
	_shader_light_response_runtime_postprocessed_bit = 0,
	_shader_light_response_runtime_invalid_bit
};

struct s_shader_light_response_definition
{
	tag_block categories;
	tag_block levels_of_detail;
	word runtime_flags;
	word pad;
};

#endif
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
	real bitmap_scale;
};

/* A pass that the template draws in a layer. */
struct s_shader_template_pass_reference
{
	word layer;
	word pad2;
	tag_reference shader_pass;
	byte unknown14[12];
};

struct s_shader_template_level_of_detail
{
	real projected_diameter;
	tag_block passes;
};

struct s_shader_template_category
{
	string_id name;
	tag_block parameters;
};

struct s_shader_template_definition
{
	tag_data documentation;
	string_id default_material_name;
#ifdef TAG_BUILD
	word runtime_flags;
#else
	byte unknownc[2];
#endif
	word flags;
	tag_block properties;
	tag_block categories;
	tag_reference light_response;
	tag_block levels_of_detail;
	tag_block external_light_responses[2];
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
	word source_extern;
	word pad2a;
};

struct s_shader_pass_definition
{
	tag_data documentation;
	tag_block parameters;
#ifdef TAG_BUILD
	word runtime_flags;
	word pad12;
#else
	byte unknown10[4];
#endif
	tag_block implementations;
	tag_block postprocess_definition;
};

#ifdef TAG_BUILD
struct s_shader_pass_texture
{
	string_id source_parameter_name;
	word source_extern;
	word pad6;
	word unknown8;
	word mode;

	/* set when the tag is postprocessed */
	word bitmap_type;

	word dot_mapping;
	word input_stage;
	word pad12;
	s_shader_texture_state state;
};

/* Where a parameter of the shader goes in a vertex shader. */
struct s_shader_pass_constant
{
	string_id parameter_name;
	word scale_by_texture_stage;
	word register_bank;
	short register_index;
	word component_mask;
};

struct s_shader_pass_implementation
{
	word flags;
	word pad2;
	tag_block textures;
	tag_reference vertex_shader;
	tag_block vertex_shader_constants;
	tag_data pixel_shader_code;
	s_shader_state state;
	tag_reference pixel_shader;
};
#endif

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

/* the names of the fields of these four are not in the programs, they are ours */

/* The versions of a pixel shader, each compiled with other definitions. */
enum e_pixel_shader_version
{
	_pixel_shader_version_regular = 0,
	_pixel_shader_version_z_prime,
	MRT_pixel_shader, // this name is in the game
	k_pixel_shader_version_count
};

struct s_pixel_shader_constant_defaults
{
	unsigned long value;
};

struct s_pixel_shader
{
	s_pixel_shader_constant_defaults *get_constant_defaults(long index)
	{
		return TAG_BLOCK_GET_ELEMENT(&constant_defaults, index, s_pixel_shader_constant_defaults);
	}

#ifdef TAG_BUILD
	void set_code(long version, void const *data, long size)
	{
		void *address;

		tag_data_resize(&code[version], size);
		address = tag_data_get_address(&code[version]);
		csmemcpy(address, data, size);
	}
#endif

	unsigned long runtime_shaders[k_pixel_shader_version_count];
	tag_block constant_defaults;
	tag_data code[k_pixel_shader_version_count];
};

/* One of the switch externs that select the pixel shader, and what one step of its value adds to the index. */
struct s_pixel_shader_extern_map
{
	byte switch_parameter_index;
	byte case_scale;
};

struct s_pixel_shader_index
{
	byte shader_index;
};

struct s_shader_pass_postprocess_implementation_new
{
	s_pixel_shader_extern_map *get_pixel_shader_extern_map(long index)
	{
		return TAG_BLOCK_GET_ELEMENT(&pixel_shader_extern_map, index, s_pixel_shader_extern_map);
	}

	s_pixel_shader_index *get_pixel_shader_index(long index)
	{
		return TAG_BLOCK_GET_ELEMENT(&pixel_shader_indices, index, s_pixel_shader_index);
	}

	s_tag_block_index textures;
	s_tag_block_index render_states;
	s_tag_block_index texture_states;
	unsigned long pixel_shader[60]; /* a D3DPIXELSHADERDEF */
	s_tag_block_index ps_fragments;
	s_tag_block_index ps_permutations;
	s_tag_block_index ps_combiners;
	union
	{
		tag_reference vertex_shader;

		struct
		{
			byte unusedfc[sizeof(tag_reference) - sizeof(long)];
			long vertex_shader_index;
		};
	};
	unsigned long required_color_externs[2];
	unsigned long required_value_externs[2];
	unsigned long required_switch_externs[1];
	unsigned long required_texture_externs[1];
	s_tag_block_index default_render_states;
	s_tag_block_index render_state_externs;
	s_tag_block_index texture_state_externs;
	s_tag_block_index pixel_constant_externs;
	s_tag_block_index vertex_constant_externs;

	/* Nothing in the game reads these six, only the postprocessing of the tools. */
	s_tag_block_index ps_constants;
	s_tag_block_index vs_constants;
	s_tag_block_index ps_constant_info;
	s_tag_block_index vs_constant_info;
	s_tag_block_index render_state_info;
	s_tag_block_index texture_state_info;
	tag_block pixel_shaders;
	tag_block pixel_shader_extern_map;
	tag_block pixel_shader_indices;
};

#pragma pack(pop)

#pragma pack(push, 1)

struct s_render_state
{
	byte state_index;
	unsigned long value;
};

#pragma pack(pop)

#pragma pack(push, 1)

struct s_vertex_shader_constant_info
{
	word constant_index : 4;
	word register_bank : 1;
	word component_mask : 5;
	word transform_index : 3;
	word texture_stage_index : 3;
};

struct s_pixel_shader_constant_info
{
	byte constant_index : 5;
	byte component_mask : 3;
	byte scale_bias : 1;
	byte value_function : 3;
	byte pad : 4;
};

/* What a constant or state is, without what sets it. */
struct s_shader_constant_info
{
	union
	{
		s_vertex_shader_constant_info vertex_constant;
		s_pixel_shader_constant_info pixel_constant;

		struct
		{
			byte render_state;
			byte parameter_type;
			byte unused;
		} render_state;

		struct
		{
			byte texture_stage_index;
			byte texture_state;
			byte parameter_type;
		} texture_state;
	};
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
			s_shader_constant_info info;
			byte source_index;
		};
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
		return TAG_BLOCK_GET_ELEMENT(&layers, index, s_tag_block_index);
	}

	s_shader_template_postprocess_pass_new const *get_pass(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&passes, index, s_shader_template_postprocess_pass_new);
	}

	s_shader_template_postprocess_implementation_new const *get_implementation(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&implementations, index, s_shader_template_postprocess_implementation_new);
	}

	s_shader_template_postprocess_remapping_new const *get_remapping(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&remappings, index, s_shader_template_postprocess_remapping_new);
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

#pragma pack(push, 1)

/* the places of the first three states and of border_color, mipmap_lod_bias and color_sign are those of build_texture_states */
#pragma pack(push, 1)

/* the places of the first three states and of border_color, mipmap_lod_bias and color_sign are those of build_texture_states */
struct s_shader_pass_postprocess_texture_state
{
	byte unused_filter : 4;
	byte minification_filter : 4;
	byte magnification_filter : 4;
	byte mipmap_filter : 4;
	byte maximum_anisotropy : 4;
	byte maximum_mipmap_level : 4;
	union
	{
		struct
		{
			byte address_u;
			byte address_v;
			byte address_w;
		};

		byte address[3];
	};
	byte unused6;
	unsigned long border_color;
	real mipmap_lod_bias;
	byte unusedf[5];
	unsigned long color_sign;
};

#pragma pack(pop)

#pragma pack(pop)

/* A constant or state that the game supplies. */
struct s_shader_pass_postprocess_extern_new
{
	s_shader_constant_info info;
	byte extern_index;
};

#pragma pack(push, 1)

struct s_pixel_shader_fragment
{
	char switch_parameter_index;
	s_tag_block_index permutations;
};

#pragma pack(pop)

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
	byte color_register_pointer_indices[4];
	byte alpha_register_pointer_indices[4];
};

#ifdef TAG_BUILD
/* What a parameter of a shader pass writes to a constant or a state. */
#pragma pack(push, 1)

struct s_shader_pass_postprocess_constant_new
{
	string_id parameter_name;
	byte component_mask;
	byte scale_by_texture_stage;
	byte function_index;
};

struct s_shader_pass_postprocess_constant_info_new
{
	string_id parameter_name;
	s_shader_constant_info info;
};

#pragma pack(pop)
#endif

struct s_shader_pass_postprocess_definition_new
{
	s_shader_pass_postprocess_implementation_new const *get_implementation(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&implementations, index, s_shader_pass_postprocess_implementation_new);
	}

	s_shader_pass_postprocess_texture_new const *get_texture(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&textures, index, s_shader_pass_postprocess_texture_new);
	}

	s_render_state const *get_render_state(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&render_states, index, s_render_state);
	}

	s_shader_pass_postprocess_texture_state const *get_texture_state(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&texture_states, index, s_shader_pass_postprocess_texture_state);
	}

	s_pixel_shader_fragment const *get_ps_fragment(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&ps_fragments, index, s_pixel_shader_fragment);
	}

	s_pixel_shader_permutation_new const *get_ps_permutation(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&ps_permutations, index, s_pixel_shader_permutation_new);
	}

	s_pixel_shader_combiner const *get_ps_combiner(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&ps_combiners, index, s_pixel_shader_combiner);
	}

	s_shader_pass_postprocess_extern_new const *get_extern(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&externs, index, s_shader_pass_postprocess_extern_new);
	}

#ifdef TAG_BUILD
	s_shader_pass_postprocess_constant_new const *get_constant(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&constants, index, s_shader_pass_postprocess_constant_new);
	}

	s_shader_pass_postprocess_constant_info_new const *get_constant_info(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&constant_info, index, s_shader_pass_postprocess_constant_info_new);
	}
#endif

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
			s_shader_constant_info info;
			byte parameter_index;
		};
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
		return TAG_BLOCK_GET_ELEMENT(&bitmaps, index, s_shader_postprocess_bitmap_new);
	}

	unsigned long const *get_pixel_constant(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&pixel_constants, index, unsigned long);
	}

	real_vector4d const *get_vertex_constant(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&vertex_constants, index, real_vector4d);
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

#ifdef TAG_BUILD

/* The postprocessed shaders of before, which only the programs with tags know. */

#pragma pack(push, 1)

struct s_extern_reference
{
	char parameter_index;
	char extern_index;
};

struct s_texture_stage_state
{
	byte state_index;
	byte stage_index;
	unsigned long value;
};

struct s_render_state_parameter
{
	char parameter_index;
	byte parameter_type;
	byte state_index;
};

struct s_texture_stage_state_parameter
{
	char parameter_index;
	byte parameter_type;
	byte state_index;
	byte stage_index;
};

struct s_texture
{
	byte stage_index;
	char parameter_index;
	byte extern_index;
	byte flags;
};

struct s_vertex_shader_constant
{
	byte register_index;
	char parameter_index;
	byte component_mask;
	char scale_by_texture_stage;
};

struct s_shader_gpu_state
{
	tag_block render_states;
	tag_block texture_stage_states;
	tag_block render_state_parameters;
	tag_block texture_stage_state_parameters;
	tag_block textures;
	tag_block vn_constants;
	tag_block cn_constants;
};

struct s_shader_gpu_state_reference
{
	s_tag_block_index render_states;
	s_tag_block_index texture_stage_states;
	s_tag_block_index render_state_parameters;
	s_tag_block_index texture_stage_state_parameters;
	s_tag_block_index textures;
	s_tag_block_index vn_constants;
	s_tag_block_index cn_constants;
};

struct s_pixel_shader_constant
{
	char parameter_index;
	byte combiner_index;
	byte register_index;
	byte component_mask;
	byte value_function;
	byte flags;
};

struct s_pixel_shader_permutation
{
	short enum_index;
	word flags;
	s_tag_block_index constants;
	s_tag_block_index combiners;
	unsigned long value_parameter_flags;
	unsigned long color_parameter_flags;
};

struct s_shader_pass_postprocess_implementation
{
	s_shader_gpu_state gpu_state;
	s_shader_gpu_state_reference gpu_constant_state;
	s_shader_gpu_state_reference gpu_volatile_state;
	s_shader_gpu_state_reference gpu_default_state;
	tag_reference vertex_shader;
	unsigned long required_value_externs[2];
	unsigned long required_color_externs[2];
	unsigned long required_switch_externs[1];
	unsigned long required_texture_externs[1];
	tag_block value_externs;
	tag_block color_externs;
	tag_block switch_externs;
	short bitmap_parameter_count;
	word padcc;
	unsigned long pixel_shader[60]; /* a D3DPIXELSHADERDEF */
	tag_block ps_fragments;
	tag_block ps_permutations;
	tag_block ps_combiners;
	tag_block ps_constants;
	unsigned long value_parameter_flags;
	unsigned long color_parameter_flags;
};

struct s_shader_postprocess_bitmap
{
	char parameter_index;
	byte flags;
	long bitmap_group_index;
	real log_bitmap_dimension;
};

struct s_shader_postprocess_bitmap_transform
{
	char parameter_index;
	byte bitmap_transform_index;
	real value;
};

struct s_shader_postprocess_value
{
	char parameter_index;
	real value;
};

struct s_shader_postprocess_color
{
	char parameter_index;
	real_rgb_color color;
};

struct s_shader_postprocess_bitmap_transform_overlay
{
	char parameter_index;
	byte transform_index;
	byte animation_property_type;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_postprocess_value_overlay
{
	char parameter_index;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_postprocess_color_overlay
{
	char parameter_index;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_vertex_shader_constant
{
	byte register_index;
	byte register_bank;
	real_vector4d data;
};

struct s_shader_postprocess_layer
{
	s_tag_block_index passes;
};

struct s_shader_postprocess_pass
{
	tag_reference shader_pass;
	s_tag_block_index implementations;
};

struct s_shader_postprocess_implementation
{
	s_shader_gpu_state_reference gpu_constant_state;
	s_shader_gpu_state_reference gpu_volatile_state;
	s_tag_block_index bitmaps;
	s_tag_block_index bitmap_transforms;
	s_tag_block_index values;
	s_tag_block_index colors;
	s_tag_block_index bitmap_transform_overlays;
	s_tag_block_index value_overlays;
	s_tag_block_index color_overlays;
	s_tag_block_index vertex_shader_constants;
};

struct s_shader_postprocess_level_of_detail
{
	real projected_height_percentage;
	unsigned long available_layer_flags;
	tag_block layers;
	tag_block passes;
	tag_block implementations;
	tag_block bitmaps;
	tag_block bitmap_transforms;
	tag_block values;
	tag_block colors;
	tag_block bitmap_transform_overlays;
	tag_block value_overlays;
	tag_block color_overlays;
	tag_block vertex_shader_constants;
	s_shader_gpu_state gpu_state;
};

#pragma pack(pop)

#endif // TAG_BUILD

#endif // __SHADER_DEFINITIONS_H__
