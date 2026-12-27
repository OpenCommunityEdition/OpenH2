/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "math/function_definitions.h"
#include "editor/function_editor_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_profile.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_light_response_definitions.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shader_setup.h"
#include "shaders/shaders.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shader_definitions.cpp"

/* ---------- prototypes */

static bool shader_postprocess(long shader_index, bool for_editing);
static bool shader_template_postprocess(long shader_template_index, bool for_editing);
static bool shader_template_conversion_func(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool shader_pass_postprocess(long shader_pass_index, bool for_editing);

/* ---------- globals */

extern tag_block_definition shader_animation_property_block;

c_function_default_scalar_editor g_shader_animation_scalar_editor(&shader_animation_property_block);
c_function_default_color_editor g_shader_animation_color_editor(&shader_animation_property_block);

TAG_REFERENCE_DEFINITION(global_shader_reference, SHADER_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_shader_template_reference, SHADER_TEMPLATE_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_shader_pass_reference, SHADER_PASS_DEFINITION_TAG);

static TAG_DATA_DEFINITION(shader_text_definition, FLAG(_tag_data_is_text_bit) | FLAG(_tag_data_not_in_cache_file_bit), 0, UNSIGNED_SHORT_MAX, NULL, NULL);

TAG_FLAGS(shader_runtime_flags, k_shader_runtime_flag_count)
{
	"postprocessed",
	"transparent"
};

TAG_BLOCK_NAMED(shader_properties_block, "runtime properties", 1, sizeof(s_shader_runtime_properties), NULL, NULL, NULL)
{
	{ _field_tag_reference, "diffuse map*", &global_bitmap_reference },
	{ _field_tag_reference, "lightmap emissive map*", &global_bitmap_reference },
	{ _field_real_rgb_color, "lightmap emissive color*" },
	{ _field_real, "lightmap emissive power*" },
	{ _field_real, "lightmap resolution scale*" },
	FIELD_TERMINATOR
};

TAG_ENUM(global_shader_parameter_type_enum, k_shader_parameter_type_count)
{
	"bitmap",
	"value",
	"color"
};

TAG_ENUM(shader_animation_property_type_enum, k_shader_animation_type_count)
{
	"bitmap scale uniform",
	"bitmap scale x",
	"bitmap scale y",
	"bitmap scale z",
	"bitmap translation x",
	"bitmap translation y",
	"bitmap translation z",
	"bitmap rotation angle",
	"bitmap rotation axis x",
	"bitmap rotation axis y",
	"bitmap rotation axis z",
	"value",
	"color"
};

TAG_BLOCK_NAMED(shader_animation_property_block, "animation property", k_number_of_shader_animation_property_types, sizeof(s_shader_animation_property), NULL, NULL, NULL)
{
	{ _field_enum, "type^", &shader_animation_property_type_enum },
	FIELD_PAD(2),
	{ _field_string_id, "input name", NULL, 'fnin' },
	{ _field_string_id, "range name", NULL, 'fnir' },
	{ _field_real, "time period:seconds", NULL, 'fn**' },
	FIELD_USELESS_PAD(64),
	FIELD_EXPLANATION("FUNCTION", ""),
	{ _field_custom, "animation function", &g_shader_animation_scalar_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_shader_parameter_block, "parameter", k_maximum_parameters_per_shader, sizeof(s_shader_parameter), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_USELESS_PAD(20),
	{ _field_enum, "type", &global_shader_parameter_type_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_real, "const value" },
	{ _field_real_rgb_color, "const color" },
	{ _field_block, "animation properties", &shader_animation_property_block },
	FIELD_USELESS_PAD(52),
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(shader, SHADER_DEFINITION_TAG, 1, sizeof(s_shader_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_postprocess, NULL, NULL, NULL, handle_missing_shader)
{
	FIELD_USELESS_PAD(128),
	{ _field_tag_reference, "template", &global_shader_template_reference },
	FIELD_USELESS_PAD(108),
	{ _field_string_id, "material name" },
	{ _field_block, "runtime properties*", &shader_properties_block },
	{ _field_word_flags, "runtime flags*", &shader_runtime_flags },
	FIELD_PAD(2),
	{ _field_block, "parameters", &global_shader_parameter_block },
	{ _field_block, "postprocess lighting*", &global_shader_postprocess_global_lighting_block },
	FIELD_USELESS_PAD(112),
	{ _field_long_integer, "runtime profile taco*" },
	{ _field_block, "postprocess lighting lookup*", &global_shader_postprocess_global_lighting_lookup_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_template_runtime_flags, k_shader_template_runtime_flag_count)
{
	"postprocessed"
};

TAG_ENUM(shader_template_property_property_enum, k_number_of_shader_template_properties)
{
	"unused",
	"diffuse map",
	"lightmap emissive map",
	"lightmap emissive color",
	"lightmap emissive power",
	"lightmap resolution scale"
};

TAG_BLOCK_NAMED(shader_template_property_block, "property", k_number_of_shader_template_properties, sizeof(s_shader_template_property), NULL, NULL, NULL)
{
	{ _field_enum, "property^", &shader_template_property_property_enum },
	FIELD_PAD(2),
	{ _field_string_id, "parameter name" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_template_parameter_flags, k_shader_template_parameter_flag_count)
{
	"animated"
};

TAG_ENUM(shader_template_parameter_bitmap_type_enum, k_shader_bitmap_type_count)
{
	"2D",
	"3D",
	"cube map"
};

TAG_FLAGS(shader_template_parameter_bitmap_animation_flags, k_shader_template_bitmap_animation_flag_count)
{
	"scale uniform",
	"scale",
	"translation",
	"rotation"
};

TAG_BLOCK_NAMED(shader_template_parameter_block, "parameter", k_maximum_parameters_per_shader_template_category, sizeof(s_shader_template_parameter), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_data, "explanation", &shader_text_definition },
	{ _field_enum, "type", &global_shader_parameter_type_enum },
	{ _field_word_flags, "flags", &shader_template_parameter_flags },
	{ _field_tag_reference, "default bitmap", &global_bitmap_reference },
	{ _field_real, "default const value" },
	{ _field_real_rgb_color, "default const color" },
	{ _field_enum, "bitmap type", &shader_template_parameter_bitmap_type_enum },
	FIELD_PAD(2),
	{ _field_word_flags, "bitmap animation flags", &shader_template_parameter_bitmap_animation_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(56),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(shader_template_category_block, "category", k_maximum_categories_per_shader_template, sizeof(s_shader_template_category), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_USELESS_PAD(64),
	{ _field_block, "parameters", &shader_template_parameter_block },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_template_pass_reference_layer_enum, k_shader_template_layer_count)
{
	"bumpaccum",
	"texaccum",
	"environment map",
	"self-illumination",
	"overlay",
	"transparent"
};

TAG_BLOCK_NAMED(shader_template_mixer_block, "mixer", k_maximum_mixers_per_shader_template_pass, sizeof(s_shader_template_mixer), NULL, NULL, NULL)
{
	{ _field_string_id, "input parameter A" },
	{ _field_string_id, "input parameter B" },
	FIELD_USELESS_PAD(64),
	{ _field_string_id, "output parameter (A x B)^" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(shader_template_pass_reference_block, "pass", k_maximum_pass_references_per_shader_template, sizeof(s_shader_template_pass_reference), NULL, NULL, NULL)
{
	{ _field_enum, "layer", &shader_template_pass_reference_layer_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(64),
	{ _field_tag_reference, "pass^", &global_shader_pass_reference },
	FIELD_USELESS_PAD(64),
	{ _field_block, "mixers", &shader_template_mixer_block },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

static tag_field shader_template_definitions_fields_v1[] =
{
	{ _field_data, "documentation", &shader_text_definition },
	FIELD_USELESS_PAD(32),
	{ _field_string_id, "default material name" },
	{ _field_word_flags, "runtime flags*", &shader_template_runtime_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(12),
	{ _field_block, "properties", &shader_template_property_block },
	{ _field_block, "categories", &shader_template_category_block },
	FIELD_USELESS_PAD(48),
	FIELD_EXPLANATION("LIGHT RESPONSE", ""),
	{ _field_tag_reference, "light response", &global_shader_light_response_reference },
	{ _field_block, "passes", &shader_template_pass_reference_block },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

static char const *shader_template_global_lighting_model_enum_strings[] =
{
	"legacy",
	"bump lightmap, separate envmap",
	"bump lightmap, integrated envmap",
	"lightmap with integrated envmap",
	"lightmap"
};

enum_definition shader_template_global_lighting_model_enum = { k_shader_global_lighting_model_count, shader_template_global_lighting_model_enum_strings };

TAG_BLOCK(shader_template_global_lighting_model_block, k_shader_global_lighting_model_count, sizeof(s_shader_template_global_lighting_model_reference), NULL, global_lighting_format_proc, NULL)
{
	{ _field_enum, "lighting model", &shader_template_global_lighting_model_enum },
	FIELD_PAD(2),
	{ _field_block, "pass", &shader_template_pass_reference_block },
	FIELD_TERMINATOR
};

static tag_field shader_template_definitions_fields_v2[] =
{
	{ _field_data, "documentation", &shader_text_definition },
	FIELD_USELESS_PAD(32),
	{ _field_string_id, "default material name" },
	FIELD_PAD(4),
	{ _field_word_flags, "runtime flags*", &shader_template_runtime_flags },
	FIELD_PAD(2),
	{ _field_block, "properties", &shader_template_property_block },
	{ _field_block, "categories", &shader_template_category_block },
	FIELD_EXPLANATION("LIGHT RESPONSE", ""),
	{ _field_tag_reference, "light response", &global_shader_light_response_reference },
	{ _field_block, "global lighting", &shader_template_global_lighting_model_block },
	FIELD_TERMINATOR
};

static tag_field_set shader_template_field_sets[] =
{
	TAG_FIELD_SET(shader_template_definitions_fields_v1, 0, shader_template_conversion_func, sizeof(s_shader_template_definition_v1)),
	TAG_FIELD_SET(shader_template_definitions_fields_v2, 0, NULL, sizeof(s_shader_template_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(shader_template_block, "shader_template", 1, shader_template_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(shader_template, SHADER_TEMPLATE_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_template_postprocess, shader_template_block);

TAG_FLAGS(shader_pass_runtime_flags, k_shader_pass_runtime_flag_count)
{
	"postprocessed"
};

TAG_FLAGS(shader_pass_parameter_flags, k_shader_pass_parameter_flag_count)
{
	"no bitmap LOD",
	"required parameter"
};

TAG_BLOCK_NAMED(shader_pass_parameter_block, "parameter", k_maximum_parameters_per_shader, sizeof(s_shader_pass_parameter), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_data, "explanation", &shader_text_definition },
	{ _field_enum, "type", &global_shader_parameter_type_enum },
	{ _field_word_flags, "flags", &shader_pass_parameter_flags },
	{ _field_tag_reference, "default bitmap", &global_bitmap_reference },
	{ _field_real, "default const value" },
	{ _field_real_rgb_color, "default const color" },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_pass_implementation_target_enum, k_shader_pass_target_count)
{
	"bumpaccum",
	"texaccum",
	"utility",
	"lightaccum",
	"depth"
};

TAG_ENUM(shader_pass_texture_source_override_enum, k_shader_texture_extern_count)
{
	"",
	"GLOBAL vector-normalization",
	"GLOBAL target bumpaccum",
	"GLOBAL target texaccum",
	"GLOBAL target utility",
	"GLOBAL target lightaccum",
	"GLOBAL target z",
	"GLOBAL target frontbuffer",
	"GLOBAL target shadow",
	"LIGHT falloff",
	"LIGHT gel",
	"LIGHTMAP"
};

TAG_ENUM(shader_pass_texture_default_usage_enum, k_shader_texture_usage_count)
{
	"add",
	"multiply",
	"detail",
	"vector",
	"add (alpha=0)",
	"multiply (alpha=0)",
	"detail (alpha=0)",
	"vector (alpha=0)"
};

TAG_ENUM(shader_pass_texture_mode_enum, k_pixel_shader_texture_mode_count)
{
	"2D",
	"3D",
	"cube map",
	"passthrough",
	"texkill",
	"2D dependent AR",
	"2D dependent GB",
	"2D bumpenv",
	"2D bumpenv luminance",
	"3D BRDF",
	"dot product",
	"dot product 2D",
	"dot product 3D",
	"dot product cube map",
	"dot product ZW",
	"dot reflect diffuse",
	"dot reflect specular",
	"dot reflect specular const",
	"none"
};

TAG_ENUM(shader_pass_texture_dot_mapping_enum, k_pixel_shader_dot_mapping_count)
{
	"zero to one",
	"signed D3D",
	"signed GL",
	"signed NV",
	"HILO zero to one",
	"HILO signed hemisphere D3D",
	"HILO signed hemisphere GL",
	"HILO signed hemisphere NV"
};

TAG_BLOCK_NAMED(shader_pass_texture_block, "texture stage", k_maximum_textures_per_shader_pass_implementation, sizeof(s_shader_pass_texture), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source override", &shader_pass_texture_source_override_enum },
	FIELD_PAD(2),
	{ _field_enum, "default usage", &shader_pass_texture_default_usage_enum },
	{ _field_enum, "mode", &shader_pass_texture_mode_enum },
	FIELD_PAD(2),
	{ _field_enum, "dot mapping", &shader_pass_texture_dot_mapping_enum },
	{ _field_short_integer, "input stage:[0,3]" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(52),
	{ _field_block, "address state", &shader_texture_state_address_state_block },
	{ _field_block, "filter state", &shader_texture_state_filter_state_block },
	{ _field_block, "kill state", &shader_texture_state_kill_state_block },
	{ _field_block, "misc state", &shader_texture_state_misc_state_block },
	FIELD_USELESS_PAD(68),
	{ _field_block, "constants", &shader_texture_state_constant_block },
	FIELD_TERMINATOR
};

static char const *shader_pass_constant_override_enum_definition_strings[] =
{
	"",
	"GLOBAL eye forward vector (Z)",
	"GLOBAL eye right vector (X)",
	"GLOBAL eye up vector (Y)",
	"OBJECT change color A",
	"OBJECT change color B",
	"OBJECT function value",
	"LIGHT diffuse color",
	"LIGHT specular color",
	"LIGHT forward vector (Z)",
	"LIGHT right vector (X)",
	"LIGHT up vector (Y)",
	"LIGHT object-relative forward vector (Z)",
	"LIGHT object-relative right vector (X)",
	"LIGHT object-relative up vector (Y)",
	"LIGHT object falloff value",
	"LIGHT object gel color",
	"LIGHTMAP object ambient color",
	"LIGHTMAP object direct vector",
	"LIGHTMAP object direct color",
	"LIGHTMAP object indirect vector",
	"LIGHTMAP object indirect color",
	"FOG atmospheric color",
	"FOG atmospheric max density",
	"FOG planar color",
	"FOG planar max density",
	"FOG atmospheric-planar blend value",
	"FOG object atmospheric density",
	"FOG object planar density",
	"FOG object color",
	"FOG object density",
	"OBJECT model alpha",
	"OBJECT shadow alpha"
};

enum_definition shader_pass_constant_override_enum_definition = { k_shader_constant_extern_count, shader_pass_constant_override_enum_definition_strings };

TAG_ENUM(shader_pass_vertex_shader_constant_register_bank_enum, k_shader_constant_type_count)
{
	"Vn [0,15]",
	"Cn [-96,95]"
};

TAG_ENUM(shader_pass_vertex_shader_constant_component_mask_enum, k_shader_component_mask_count)
{
	"x (value)",
	"y (value)",
	"z (value)",
	"w (value)",
	"xyz/rgb (color)",
	"xy (2D scale)",
	"zw (2D scale)",
	"xyzw (2D simple xform)",
	"xyw row1 (2D affine xform)",
	"xyw row2 (2D affine xform)",
	"xyzw row1 (3D affine xform)",
	"xyzw row2 (3D affine xform)",
	"xyzw row3 (3D affine xform)"
};

TAG_BLOCK_NAMED(shader_pass_vertex_shader_constant_block, "vs constant", k_maximum_vertex_shader_constants_per_shader_pass_implementation, sizeof(s_shader_pass_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source override", &shader_pass_constant_override_enum_definition },
	{ _field_enum, "register bank", &shader_pass_vertex_shader_constant_register_bank_enum },
	{ _field_short_integer, "register index" },
	{ _field_enum, "component mask", &shader_pass_vertex_shader_constant_component_mask_enum },
	FIELD_USELESS_PAD(60),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_pass_implementation_hack_pixel_shader_enum, NUMBER_OF_PIXEL_SHADER_TYPES)
{
	"bump mode-1",
	"bump mode-2",
	"bump mode-3",
	"texaccum",
	"envmap",
	"envmap2",
	"light utility",
	"lightaccum",
	"texaccum2",
	"light util shiny",
	"light util dull",
	"self-illum",
	"transparent",
	"none (use custom code)"
};

TAG_ENUM(shader_pass_pixel_shader_constant_combiner_enum, k_shader_pixel_shader_combiner_count)
{
	"combiner 0",
	"combiner 1",
	"combiner 2",
	"combiner 3",
	"combiner 4",
	"combiner 5",
	"combiner 6",
	"combiner 7",
	"final combiner"
};

TAG_ENUM(shader_pass_pixel_shader_constant_register_enum, k_shader_pixel_shader_register_count)
{
	"C0",
	"C1"
};

TAG_ENUM(shader_pass_pixel_shader_constant_component_mask_enum, k_shader_pixel_shader_component_mask_count)
{
	"x (value)",
	"y (value)",
	"z (value)",
	"w (value)",
	"xyz/rgb (color)"
};

TAG_BLOCK_NAMED(shader_pass_pixel_shader_constant_block, "ps constant", k_maximum_pixel_shader_constants_per_shader_pass_implementation, sizeof(s_shader_pass_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source override", &shader_pass_constant_override_enum_definition },
	{ _field_enum, "combiner", &shader_pass_pixel_shader_constant_combiner_enum },
	{ _field_enum, "register", &shader_pass_pixel_shader_constant_register_enum },
	{ _field_enum, "component mask", &shader_pass_pixel_shader_constant_component_mask_enum },
	FIELD_USELESS_PAD(60),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(shader_pass_implementation_block, "implementation", k_maximum_implementations_per_shader_pass, sizeof(s_shader_pass_implementation), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(128),
	{ _field_enum, "target", &shader_pass_implementation_target_enum },
	FIELD_PAD(2),
	{ _field_block, "textures", &shader_pass_texture_block },
	FIELD_EXPLANATION("VERTEX SHADER", ""),
	FIELD_PAD(16),
	FIELD_USELESS_PAD(48),
	{ _field_block, "vs constants", &shader_pass_vertex_shader_constant_block },
	FIELD_EXPLANATION("PIXEL SHADER", ""),
	{ _field_enum, "hack pixel shader", &shader_pass_implementation_hack_pixel_shader_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(40),
	{ _field_data, "pixel shader code", &shader_text_definition },
	{ _field_block, "ps constants", &shader_pass_pixel_shader_constant_block },
	FIELD_EXPLANATION("STATE", ""),
	{ _field_enum, "channels", &shader_state_common_channels_enum_definition },
	{ _field_enum, "alpha-blend", &shader_state_common_alpha_blend_mode_enum_definition },
	{ _field_enum, "depth", &shader_state_common_depth_mode_enum_definition },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(128),
	{ _field_block, "channel state", &shader_state_channels_state_block },
	{ _field_block, "alpha-blend state", &shader_state_alpha_blend_state_block },
	{ _field_block, "alpha-test state", &shader_state_alpha_test_state_block },
	{ _field_block, "depth state", &shader_state_depth_state_block },
	{ _field_block, "cull state", &shader_state_cull_state_block },
	{ _field_block, "fill state", &shader_state_fill_state_block },
	{ _field_block, "misc state", &shader_state_misc_state_block },
	FIELD_USELESS_PAD(128),
	{ _field_block, "constants", &shader_state_constant_block },
	FIELD_USELESS_PAD(260),
	FIELD_PAD(240),
	FIELD_TERMINATOR
};

TAG_GROUP(shader_pass, SHADER_PASS_DEFINITION_TAG, 1, sizeof(s_shader_pass_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_pass_postprocess)
{
	{ _field_data, "documentation", &shader_text_definition },
	FIELD_USELESS_PAD(64),
	{ _field_block, "parameters", &shader_pass_parameter_block },
	{ _field_word_flags, "runtime flags*", &shader_pass_runtime_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(124),
	{ _field_block, "implementations", &shader_pass_implementation_block },
	{ _field_block, "postprocess implementations*", &global_shader_pass_postprocess_implementation_block },
	FIELD_USELESS_PAD(116),
	FIELD_TERMINATOR
};

/* ---------- public code */

char *global_lighting_format_proc(long tag_index, tag_block *block, long element_index, char *string)
{
	match_assert(THIS_FILE, 327, element_index>=0 && element_index<k_shader_global_lighting_model_count);
	strcpy(string, shader_template_global_lighting_model_enum_strings[element_index]);

	return string;
}

/* ---------- private code */

static bool shader_postprocess(long shader_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		if (shader->shader_template.index != NONE)
		{
			s_shader_runtime_properties *properties;
			string_id diffuse_map_name;
			string_id lightmap_emissive_map_name;
			string_id lightmap_emissive_color_name;
			string_id lightmap_emissive_power_name;
			string_id lightmap_resolution_scale_name;
			tag_reference const *diffuse_map;
			tag_reference const *lightmap_emissive_map;
			real_rgb_color const *lightmap_emissive_color;
			real const *lightmap_emissive_power;
			real const *lightmap_resolution_scale;

			tag_block_resize(&shader->runtime_properties, 1);
			properties = TAG_BLOCK_GET_ELEMENT(&shader->runtime_properties, 0, s_shader_runtime_properties);

			diffuse_map_name = shader_template_get_property_name(shader->shader_template.index, _shader_property_type_diffuse_map);
			lightmap_emissive_map_name = shader_template_get_property_name(shader->shader_template.index, _shader_property_type_lightmap_emissive_map);
			lightmap_emissive_color_name = shader_template_get_property_name(shader->shader_template.index, _shader_property_type_lightmap_emissive_color);
			lightmap_emissive_power_name = shader_template_get_property_name(shader->shader_template.index, _shader_property_type_lightmap_emissive_power);
			lightmap_resolution_scale_name = shader_template_get_property_name(shader->shader_template.index, _shader_property_type_lightmap_resolution_scale);

			diffuse_map = (tag_reference const *)shader_get_parameter_address_by_name(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, diffuse_map_name);
			lightmap_emissive_map = (tag_reference const *)shader_get_parameter_address_by_name(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, lightmap_emissive_map_name);
			lightmap_emissive_color = (real_rgb_color const *)shader_get_parameter_address_by_name(&shader->parameters, shader->shader_template.index, _shader_parameter_type_color, lightmap_emissive_color_name);
			lightmap_emissive_power = (real const *)shader_get_parameter_address_by_name(&shader->parameters, shader->shader_template.index, _shader_parameter_type_value, lightmap_emissive_power_name);
			lightmap_resolution_scale = (real const *)shader_get_parameter_address_by_name(&shader->parameters, shader->shader_template.index, _shader_parameter_type_value, lightmap_resolution_scale_name);

			if (diffuse_map && diffuse_map->index != NONE)
			{
				tag_reference_set(&properties->diffuse_map, BITMAP_GROUP_TAG, diffuse_map->name);
				properties->diffuse_map.index = diffuse_map->index;
			}

			if (lightmap_emissive_map && lightmap_emissive_map->index != NONE)
			{
				tag_reference_set(&properties->lightmap_emissive_map, BITMAP_GROUP_TAG, lightmap_emissive_map->name);
				properties->lightmap_emissive_map.index = lightmap_emissive_map->index;
			}

			if (lightmap_emissive_color)
			{
				properties->lightmap_emissive_color = *lightmap_emissive_color;
			}

			if (lightmap_emissive_power)
			{
				properties->lightmap_emissive_power = *lightmap_emissive_power;
			}

			if (lightmap_resolution_scale)
			{
				properties->lightmap_resolution_scale = *lightmap_resolution_scale;
			}

			success = shader_postprocess_build(&shader->parameters, (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index), &shader->postprocess_definition, &shader->lighting_model_indices);
			SET_FLAG(shader->runtime_flags, _shader_runtime_postprocessed_bit, true);
			SET_FLAG(shader->runtime_flags, _shader_runtime_transparent_bit, shader_transparency_from_template(shader->shader_template.index));
		}
		else
		{
			error(_error_silent, "### ERROR shader '%s' has no template!!", tag_get_name(shader_index));
			success = false;
		}

		shader->runtime_profile_taco = NONE;
		rasterizer_profile_set_shader_dirty_flag();
	}

	return success;
}

static bool shader_template_postprocess(long shader_template_index, bool for_editing)
{
	if (!for_editing)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

		SET_FLAG(shader_template->runtime_flags, _shader_template_runtime_postprocessed_bit, true);
	}

	return true;
}

/* The old passes become those of the first lighting model. */
static bool shader_template_conversion_func(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_shader_template_definition_v1 const *old_definition = (s_shader_template_definition_v1 const *)old_elements;
	s_shader_template_definition *new_definition = (s_shader_template_definition *)new_elements;
	s_shader_template_global_lighting_model_reference *lighting_model;

	tag_data_realloc(&new_definition->documentation, old_definition->documentation.size);
	csmemcpy(new_definition->documentation.address, old_definition->documentation.address, new_definition->documentation.size);
	duplicate_recursive_tag_block_elements(&old_definition->categories, &new_definition->categories);
	duplicate_recursive_tag_block_elements(&old_definition->properties, &new_definition->properties);
	tag_reference_set(&new_definition->light_response, old_definition->light_response.group_tag, old_definition->light_response.name);
	new_definition->light_response.index = old_definition->light_response.index;
	new_definition->default_material_name = old_definition->default_material_name;
	new_definition->runtime_flags = old_definition->runtime_flags;

	tag_block_resize(&new_definition->global_lighting_models, 1);
	lighting_model = TAG_BLOCK_GET_ELEMENT(&new_definition->global_lighting_models, 0, s_shader_template_global_lighting_model_reference);
	lighting_model->lighting_model = _shader_global_lighting_model_legacy;
	duplicate_recursive_tag_block_elements(&old_definition->passes, &lighting_model->passes);

	return true;
}

static bool shader_pass_postprocess(long shader_pass_index, bool for_editing)
{
	if (!for_editing)
	{
		s_shader_pass_definition *pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);

		shader_pass_postprocess_build_runtime_implementations(shader_pass_index);
		SET_FLAG(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit, true);

		if (pass->implementations.count > 0)
		{
			s_shader_pass_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, 0, s_shader_pass_implementation);
			XBOX_D3DPixelShaderDef *pixel_shader = (XBOX_D3DPixelShaderDef *)implementation->pixel_shader;

			csmemset(pixel_shader, 0, sizeof(*pixel_shader));

			if (implementation->pixel_shader_code.size > 1)
			{
				s_parse_combiner combiners[k_maximum_parse_combiners];
				long combiner_count = 0;

				if (parse_pixel_shader((char const *)implementation->pixel_shader_code.address, combiners, &combiner_count, false))
				{
					long texture_modes[k_pixel_shader_texture_stage_count] = { NONE, NONE, NONE, NONE };
					long dot_mappings[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };
					long input_stages[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };

					for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
					{
						s_shader_pass_texture *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);

						texture_modes[texture_index] = texture->mode;
						dot_mappings[texture_index] = texture->dot_mapping;
						input_stages[texture_index] = texture->input_stage;

						switch (texture->mode)
						{
						case _pixel_shader_texture_mode_2d:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_3d:
							texture->bitmap_type = _shader_bitmap_type_3d;
							break;
						case _pixel_shader_texture_mode_cube_map:
							texture->bitmap_type = _shader_bitmap_type_cube_map;
							break;
						case _pixel_shader_texture_mode_passthrough:
							texture->bitmap_type = NONE;
							break;
						case _pixel_shader_texture_mode_texkill:
							texture->bitmap_type = NONE;
							break;
						case _pixel_shader_texture_mode_2d_dependent_ar:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_2d_dependent_gb:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_2d_bumpenv:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_2d_bumpenv_luminance:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_3d_brdf:
							texture->bitmap_type = _shader_bitmap_type_3d;
							break;
						case _pixel_shader_texture_mode_dot_product:
							texture->bitmap_type = NONE;
							break;
						case _pixel_shader_texture_mode_dot_product_2d:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_dot_product_3d:
							texture->bitmap_type = _shader_bitmap_type_3d;
							break;
						case _pixel_shader_texture_mode_dot_product_cube_map:
							texture->bitmap_type = _shader_bitmap_type_cube_map;
							break;
						case _pixel_shader_texture_mode_dot_product_zw:
							texture->bitmap_type = _shader_bitmap_type_2d;
							break;
						case _pixel_shader_texture_mode_dot_reflect_diffuse:
							texture->bitmap_type = _shader_bitmap_type_cube_map;
							break;
						case _pixel_shader_texture_mode_dot_reflect_specular:
							texture->bitmap_type = _shader_bitmap_type_cube_map;
							break;
						case _pixel_shader_texture_mode_dot_reflect_specular_const:
							texture->bitmap_type = _shader_bitmap_type_cube_map;
							break;
						case _pixel_shader_texture_mode_none:
							texture->bitmap_type = NONE;
							break;
						default:
							match_unreachable(THIS_FILE, 1328);
						}
					}

					build_pixel_shader(combiners, combiner_count, texture_modes, dot_mappings, input_stages, pixel_shader);
				}
				else
				{
					build_default_pixel_shader(pixel_shader);
				}
			}
		}
	}

	return true;
}
