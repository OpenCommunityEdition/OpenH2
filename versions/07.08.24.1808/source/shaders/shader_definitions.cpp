/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "editor/function_editor_definitions.h"
#include "editor/material_string_editor.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_profile.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shader_validation.h"
#include "shaders/shaders.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\shaders\\shader_definitions.cpp"

enum
{
	k_number_of_shader_animation_property_types = 14,
	k_maximum_parameters_per_shader = 64,
	k_maximum_parameters_per_shader_template_category = 64,
	k_maximum_categories_per_shader_template = 16,
	k_maximum_pass_references_per_shader_template = 16,
	k_shader_level_of_detail_count = 8,
	k_maximum_textures_per_shader_pass_implementation = 8,
	k_maximum_vertex_shader_constants_per_shader_pass_implementation = 32,
	k_maximum_implementations_per_shader_pass = 32
};

/* ---------- prototypes */

bool shader_template_postprocess(long shader_template_index);
bool shader_pass_postprocess(long shader_pass_index);
static bool shader_postprocess(long shader_index, bool for_editing);
static bool shader_template_postprocess(long shader_template_index, bool for_editing);
static bool shader_pass_postprocess(long shader_pass_index, bool for_editing);
static bool shader_light_response_postprocess(long light_response_index, bool for_editing);

/* ---------- globals */

extern tag_reference_definition global_shader_light_response_reference;
extern tag_block_definition shader_postprocess_definition_new_block;
extern tag_block_definition shader_template_postprocess_definition_new_block;
extern tag_block_definition shader_pass_postprocess_definition_new_block;
extern enum_definition shader_pass_implementation_channels_enum;
extern enum_definition shader_pass_implementation_alpha_blend_enum;
extern enum_definition shader_pass_implementation_depth_enum;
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
extern tag_block_definition predicted_resource_block;
extern tag_block_definition shader_animation_property_block;

c_function_default_scalar_editor g_shader_animation_scalar_editor(&shader_animation_property_block);
c_function_default_color_editor g_shader_animation_color_editor(&shader_animation_property_block);

TAG_REFERENCE_DEFINITION(global_shader_reference, SHADER_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_shader_template_reference, SHADER_TEMPLATE_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_shader_pass_reference, SHADER_PASS_DEFINITION_TAG);

static TAG_DATA_DEFINITION(shader_text_definition, FLAG(_tag_data_is_text_bit) | FLAG(_tag_data_not_in_cache_file_bit), 0, UNSIGNED_SHORT_MAX, NULL, NULL);

TAG_FLAGS(shader_flags, 3)
{
	"water",
	"sort first",
	"no active camo"
};

TAG_ENUM(shader_lod_bias_enum, 7)
{
	"none",
	"4 times size",
	"2 times size",
	"1/2 size",
	"1/4 size",
	"never",
	"cinematic"
};

TAG_ENUM(shader_specular_type_enum, 4)
{
	"none",
	"default",
	"dull",
	"shiny"
};

TAG_ENUM(shader_lightmap_type_enum, 4)
{
	"diffuse",
	"default specular",
	"dull specular",
	"shiny specular"
};

TAG_BLOCK(long_block, k_shader_bitmap_property_count, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "bitmap group index" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(shader_properties_block, "runtime properties", 1, sizeof(s_shader_properties), NULL, NULL, NULL)
{
	{ _field_tag_reference, "diffuse map*", &global_bitmap_reference },
	{ _field_tag_reference, "lightmap emissive map*", &global_bitmap_reference },
	{ _field_real_rgb_color, "lightmap emissive color*" },
	{ _field_real, "lightmap emissive power*" },
	{ _field_real, "lightmap resolution scale*" },
	{ _field_real, "lightmap half life*" },
	{ _field_real, "lightmap diffuse scale*" },
	{ _field_tag_reference, "alphatest map*", &global_bitmap_reference },
	{ _field_tag_reference, "translucent map*", &global_bitmap_reference },
	{ _field_real_rgb_color, "lightmap transparent color*" },
	{ _field_real, "lightmap transparent alpha*" },
	{ _field_real, "lightmap foliage scale*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(global_shader_parameter_type_enum, 4)
{
	"bitmap",
	"value",
	"color",
	"switch"
};

TAG_ENUM(shader_animation_property_type_enum, 14)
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
	"color",
	"bitmap index"
};

TAG_BLOCK_NAMED(shader_animation_property_block, "animation property", k_number_of_shader_animation_property_types, sizeof(s_shader_animation_property), NULL, NULL, NULL)
{
	{ _field_enum, "type^", &shader_animation_property_type_enum },
	FIELD_PAD(2),
	{ _field_string_id, "input name", NULL, 'fnin' },
	{ _field_string_id, "range name", NULL, 'fnir' },
	{ _field_real, "time period:seconds", NULL, 'fn**' },
	FIELD_EXPLANATION("FUNCTION", ""),
	{ _field_custom, "animation function", &g_shader_animation_scalar_editor, 'fned' },
	{ _field_struct, "function", &mapping_function },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_shader_parameter_block, "parameter", k_maximum_parameters_per_shader, sizeof(s_shader_parameter), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_enum, "type", &global_shader_parameter_type_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_real, "const value" },
	{ _field_real_rgb_color, "const color" },
	{ _field_block, "animation properties", &shader_animation_property_block },
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(shader, SHADER_DEFINITION_TAG, 1, sizeof(s_shader_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_postprocess, NULL, NULL, NULL, handle_missing_shader)
{
	{ _field_tag_reference, "template", &global_shader_template_reference },
	{ _field_string_id, "material name", &g_material_string_editor, 'sted' },
	{ _field_block, "runtime properties*", &shader_properties_block },
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &shader_flags },
	{ _field_block, "parameters", &global_shader_parameter_block },
	{ _field_block, "postprocess definition*", &shader_postprocess_definition_new_block },
	FIELD_PAD(4),
	FIELD_USELESS_PAD(12),
	{ _field_block, "predicted resources", &predicted_resource_block },
	{ _field_tag_reference, "light response", &global_shader_light_response_reference },
	{ _field_enum, "shader LOD bias", &shader_lod_bias_enum },
	{ _field_enum, "specular type", &shader_specular_type_enum },
	{ _field_enum, "lightmap type", &shader_lightmap_type_enum },
	FIELD_PAD(2),
	{ _field_real, "lightmap specular brightness" },
	{ _field_real, "lightmap ambient bias:[-1,1]" },
	{ _field_block, "postprocess properties", &long_block },
	{ _field_real, "Added depth bias offset" },
	{ _field_real, "Added depth bias slope scale" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_template_flags, 4)
{
	"force active-camo",
	"water",
	"foliage",
	"hide standard parameters"
};

TAG_ENUM(shader_template_property_enum, 14)
{
	"unused",
	"diffuse map",
	"lightmap emissive map",
	"lightmap emissive color",
	"lightmap emissive power",
	"lightmap resolution scale",
	"lightmap half life",
	"lightmap diffuse scale",
	"lightmap alphatest map",
	"lightmap translucent map",
	"lightmap translucent color",
	"lightmap translucent alpha",
	"active camo map",
	"lightmap foliage scale"
};

TAG_BLOCK_NAMED(shader_template_property_block, "property", k_number_of_shader_template_properties, sizeof(s_shader_template_property), NULL, NULL, NULL)
{
	{ _field_enum, "property^", &shader_template_property_enum },
	FIELD_PAD(2),
	{ _field_string_id, "parameter name" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_template_parameter_flags, 2)
{
	"animated",
	"hide bitmap reference"
};

TAG_ENUM(shader_template_parameter_bitmap_type_enum, 3)
{
	"2D",
	"3D",
	"cube map"
};

TAG_FLAGS(shader_template_parameter_bitmap_animation_flags, 5)
{
	"scale uniform",
	"scale",
	"translation",
	"rotation",
	"index"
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
	{ _field_real, "bitmap scale" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(shader_template_category_block, "category", k_maximum_categories_per_shader_template, sizeof(s_shader_template_category), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_block, "parameters", &shader_template_parameter_block },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_template_pass_reference_layer_enum, 19)
{
	"texaccum",
	"environment map",
	"self-illumination",
	"overlay",
	"transparent",
	"lightmap (indirect)",
	"diffuse",
	"specular",
	"shadow generate",
	"shadow apply",
	"bloom",
	"fog",
	"sh prt",
	"active camo",
	"water edge blend",
	"decal",
	"active camo stencil modulate",
	"hologram",
	"light albedo"
};

TAG_BLOCK_NAMED(shader_template_pass_reference_block, "pass", k_maximum_pass_references_per_shader_template, sizeof(s_shader_template_pass_reference), NULL, NULL, NULL)
{
	{ _field_enum, "layer", &shader_template_pass_reference_layer_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "pass^", &global_shader_pass_reference },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(shader_template_level_of_detail_block, k_shader_level_of_detail_count, sizeof(s_shader_template_level_of_detail), NULL, NULL, NULL)
{
	{ _field_real, "projected diameter:pixels" },
	{ _field_block, "pass", &shader_template_pass_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_template_runtime_external_light_response_index_block, UNSIGNED_SHORT_MAX, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_GROUP(shader_template, SHADER_TEMPLATE_DEFINITION_TAG, 1, sizeof(s_shader_template_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_template_postprocess)
{
	{ _field_data, "documentation", &shader_text_definition },
	{ _field_string_id, "default material name", &g_material_string_editor, 'sted' },
	FIELD_EXPLANATION("FLAGS", 
		"* Force active-camo: Should be used WITH CAUTION as this causes a backbuffer copy when this shader is rendered.\n"
		"* Water: ???\n"
		"* Foliage: Used with lightmapped foliage (two-sided lighting) shaders, affects importing but not rendering."),
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &shader_template_flags },
	{ _field_block, "properties", &shader_template_property_block },
	{ _field_block, "categories", &shader_template_category_block },
	FIELD_EXPLANATION("LIGHT RESPONSE", "Not used anymore."),
	{ _field_tag_reference, "light response", &global_shader_light_response_reference },
	{ _field_block, "LODs", &shader_template_level_of_detail_block },
	{ _field_block, "", &shader_template_runtime_external_light_response_index_block },
	{ _field_block, "", &shader_template_runtime_external_light_response_index_block },
	FIELD_EXPLANATION("RECURSIVE RENDERING", "Really cool stuff, ask Bernie."),
	{ _field_tag_reference, "aux-1 shader", &global_shader_reference },
	{ _field_enum, "aux-1 layer", &shader_template_pass_reference_layer_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "aux-2 shader", &global_shader_reference },
	{ _field_enum, "aux-2 layer", &shader_template_pass_reference_layer_enum },
	FIELD_PAD(2),
	{ _field_block, "postprocess definition*", &shader_template_postprocess_definition_new_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_pass_parameter_flags, 2)
{
	"no bitmap LOD",
	"required parameter"
};

TAG_ENUM(shader_pass_parameter_source_extern_enum, 94)
{
	"none",
	"GLOBAL eye forward vector (Z)",
	"GLOBAL eye right vector (X)",
	"GLOBAL eye up vector (Y)",
	"OBJECT change color primary",
	"OBJECT change color secondary",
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
	"LIGHTMAP object ambient factor",
	"LIGHTMAP object direct vector",
	"LIGHTMAP object direct color",
	"LIGHTMAP object indirect vector",
	"LIGHTMAP object indirect color",
	"OLD_FOG atmospheric color",
	"OLD_FOG atmospheric max density",
	"OLD_FOG planar color",
	"OLD_FOG planar max density",
	"OLD_FOG atmospheric-planar blend value",
	"OLD_FOG object atmospheric density",
	"OLD_FOG object planar density",
	"OLD_FOG object color",
	"OLD_FOG object density",
	"OBJECT model alpha",
	"OBJECT shadow alpha",
	"LIGHT overbrighten diffuse shift",
	"LIGHT overbrighten specular shift",
	"LIGHT diffuse contrast",
	"LIGHT specular gel",
	"SHADER specular type",
	"pad3",
	"pad3-scale",
	"pad thai",
	"taco salad",
	"anisotropic binormal",
	"OBJECT LIGHT shadow fade",
	"LIGHT shadow fade",
	"OLD_FOG atmospheric density",
	"OLD_FOG planar density",
	"OLD_FOG planar density invert",
	"OBJECT change color tertiary",
	"OBJECT change color quaternary",
	"LIGHTMAP object specular color",
	"SHADER lightmap type",
	"LIGHTMAP object ambient color",
	"SHADER lightmap specular brightness",
	"GLOBAL lightmap shadow darkening",
	"LIGHTMAP object env brightness",
	"FOG atmospheric max density",
	"FOG atmospheric color",
	"FOG atmospheric color adj",
	"FOG atmospheric-planar blend",
	"FOG atmospheric-planar blend adj inv",
	"FOG atmospheric-planar blend adj",
	"FOG secondary max density",
	"FOG secondary color",
	"FOG secondary color adj",
	"FOG atmospheric-secondary blend",
	"FOG atmospheric-secondary blend adj inv",
	"FOG atmospheric-secondary blend adj",
	"FOG sky density",
	"FOG sky color",
	"FOG sky color adj",
	"FOG planar max density",
	"FOG planar color",
	"FOG planar color adj",
	"FOG planar eye density",
	"FOG planar eye density adj inv",
	"FOG planar eye density adj",
	"HUD waypoint primary color",
	"HUD waypoint secondary color",
	"LIGHTMAP object specular color times one half",
	"LIGHT specular enabled",
	"LIGHT definition specular enabled",
	"OBJECT active camo amount",
	"OBJECT super camo amount",
	"HUD custom color 1",
	"HUD custom color 2",
	"HUD custom color 3",
	"HUD custom color 4",
	"OBJECT active camo RGB",
	"FOG patchy plane n(xyz)",
	"FOG patchy plane d(w)",
	"HUD global fade",
	"SCREEN EFFECT primary",
	"SCREEN EFFECT secondary"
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
	{ _field_enum, "source extern", &shader_pass_parameter_source_extern_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_pass_implementation_flags, 2)
{
	"delete from cache file",
	"critical"
};

TAG_ENUM(shader_pass_texture_source_extern_enum, 28)
{
	"none",
	"GLOBAL vector-normalization",
	"UNUSED",
	"GLOBAL target texaccum",
	"UNUSED",
	"GLOBAL target framebuffer",
	"GLOBAL target z",
	"UNUSED",
	"GLOBAL target shadow",
	"LIGHT falloff",
	"LIGHT gel",
	"LIGHTMAP",
	"UNUSED",
	"GLOBAL shadow buffer",
	"GLOBAL gradient separate",
	"GLOBAL gradient product",
	"HUD bitmap",
	"GLOBAL active camo",
	"GLOBAL texture camera",
	"GLOBAL water reflection",
	"GLOBAL water refraction",
	"GLOBAL aux1",
	"GLOBAL aux2",
	"GLOBAL particle distortion",
	"GLOBAL convolution1",
	"GLOBAL convolution2",
	"SHADER active camo bump",
	"FIRST-PERSON scope"
};

TAG_ENUM(shader_pass_texture_mode_enum, 19)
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

TAG_ENUM(shader_pass_texture_dot_mapping_enum, 8)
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
	{ _field_enum, "source extern", &shader_pass_texture_source_extern_enum },
	FIELD_PAD(2),
	FIELD_SKIP(2),
	{ _field_enum, "mode", &shader_pass_texture_mode_enum },
	FIELD_PAD(2),
	{ _field_enum, "dot mapping", &shader_pass_texture_dot_mapping_enum },
	{ _field_short_integer, "input stage:[0,3]" },
	FIELD_PAD(2),
	{ _field_block, "address state", &shader_texture_state_address_state_block },
	{ _field_block, "filter state", &shader_texture_state_filter_state_block },
	{ _field_block, "kill state", &shader_texture_state_kill_state_block },
	{ _field_block, "misc state", &shader_texture_state_misc_state_block },
	{ _field_block, "constants", &shader_texture_state_constant_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_vertex_shader_reference, 'vrtx');

TAG_ENUM(shader_pass_vertex_shader_constant_scale_by_texture_stage_enum, 5)
{
	"none",
	"stage 0",
	"stage 1",
	"stage 2",
	"stage 3"
};

TAG_ENUM(shader_pass_vertex_shader_constant_register_bank_enum, 2)
{
	"Vn [0,15]",
	"Cn [0,12]"
};

TAG_ENUM(shader_pass_vertex_shader_constant_component_mask_enum, 21)
{
	"x (value)",
	"y (value)",
	"z (value)",
	"w (value)",
	"xyz/rgb (color)",
	"x (uniform scale)",
	"y (uniform scale)",
	"z (uniform scale)",
	"w (uniform scale)",
	"xy (2D scale)",
	"zw (2D scale)",
	"xy (2D translation)",
	"zw (2D translation)",
	"xyzw (2D simple xform)",
	"xyw row1 (2D affine xform)",
	"xyw row2 (2D affine xform)",
	"xyz (3D scale)",
	"xyz (3D translation)",
	"xyzw row1 (3D affine xform)",
	"xyzw row2 (3D affine xform)",
	"xyzw row3 (3D affine xform)"
};

TAG_BLOCK_NAMED(shader_pass_vertex_shader_constant_block, "vs constant", k_maximum_vertex_shader_constants_per_shader_pass_implementation, sizeof(s_shader_pass_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "scale by texture stage", &shader_pass_vertex_shader_constant_scale_by_texture_stage_enum },
	{ _field_enum, "register bank", &shader_pass_vertex_shader_constant_register_bank_enum },
	{ _field_short_integer, "register index" },
	{ _field_enum, "component mask", &shader_pass_vertex_shader_constant_component_mask_enum },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_pixel_shader_reference, 'pixl');

TAG_BLOCK_NAMED(shader_pass_implementation_block, "implementation", k_maximum_implementations_per_shader_pass, sizeof(s_shader_pass_implementation), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_pass_implementation_flags },
	FIELD_PAD(2),
	{ _field_block, "textures", &shader_pass_texture_block },
	FIELD_EXPLANATION("VERTEX SHADER", ""),
	{ _field_tag_reference, "vertex shader", &global_vertex_shader_reference },
	{ _field_block, "vs constants", &shader_pass_vertex_shader_constant_block },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("PIXEL SHADER", ""),
	{ _field_data, "pixel shader code", &shader_text_definition },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("STATE", ""),
	{ _field_enum, "channels", &shader_pass_implementation_channels_enum },
	{ _field_enum, "alpha-blend", &shader_pass_implementation_alpha_blend_enum },
	{ _field_enum, "depth", &shader_pass_implementation_depth_enum },
	FIELD_PAD(2),
	{ _field_block, "channel state", &shader_state_channels_state_block },
	{ _field_block, "alpha-blend state", &shader_state_alpha_blend_state_block },
	{ _field_block, "alpha-test state", &shader_state_alpha_test_state_block },
	{ _field_block, "depth state", &shader_state_depth_state_block },
	{ _field_block, "cull state", &shader_state_cull_state_block },
	{ _field_block, "fill state", &shader_state_fill_state_block },
	{ _field_block, "misc state", &shader_state_misc_state_block },
	{ _field_block, "constants", &shader_state_constant_block },
	{ _field_tag_reference, "pixel shader", &global_pixel_shader_reference },
	FIELD_USELESS_PAD(224),
	FIELD_TERMINATOR
};

TAG_GROUP(shader_pass, SHADER_PASS_DEFINITION_TAG, 1, sizeof(s_shader_pass_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_pass_postprocess)
{
	{ _field_data, "documentation", &shader_text_definition },
	{ _field_block, "parameters", &shader_pass_parameter_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_block, "implementations", &shader_pass_implementation_block },
	{ _field_block, "postprocess definition*", &shader_pass_postprocess_definition_new_block },
	FIELD_TERMINATOR
};

TAG_GROUP(shader_light_response, SHADER_LIGHT_RESPONSE_DEFINITION_TAG, 2, sizeof(s_shader_light_response_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_light_response_postprocess)
{
	{ _field_block, "categories", &shader_template_category_block },
	{ _field_block, "shader LODs", &shader_template_level_of_detail_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

enum
{
	k_maximum_pixel_shader_constants_per_shader_pass_implementation = 32
};

/* no field uses these any more but the component mask, which the postprocessed constants have */

TAG_ENUM(shader_pass_texture_default_usage_enum, 8)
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

GLOBAL_TAG_ENUM(shader_pass_pixel_shader_constant_component_mask_enum, 5)
{
	"x (value)",
	"y (value)",
	"z (value)",
	"w (value)",
	"xyz/rgb (color)"
};

TAG_ENUM(shader_pass_pixel_shader_constant_combiner_enum, 9)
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

TAG_ENUM(shader_pass_pixel_shader_constant_register_enum, 2)
{
	"C0",
	"C1"
};

TAG_BLOCK_NAMED(shader_pass_pixel_shader_constant_block, "ps constant", k_maximum_pixel_shader_constants_per_shader_pass_implementation, sizeof(s_shader_pass_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source extern", &shader_pass_parameter_source_extern_enum },
	{ _field_enum, "combiner", &shader_pass_pixel_shader_constant_combiner_enum },
	{ _field_enum, "register", &shader_pass_pixel_shader_constant_register_enum },
	{ _field_enum, "component mask", &shader_pass_pixel_shader_constant_component_mask_enum },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool shader_postprocess(long shader_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		match_assert(THIS_FILE, 2702, shader);
		shader_postprocess_remove_unused_parameters(shader_index, &shader->parameters, shader->shader_template.index, shader->light_response.index);

		if (shader_validate(shader_index))
		{
			success = shader_postprocess_build(shader_index, &shader->parameters, shader->shader_template.index, shader->light_response.index, &shader->runtime_properties, &shader->postprocess_definition);
			bool transparent = shader_transparency_from_template(shader->shader_template.index);

			SET_FLAG(shader->runtime_flags, _shader_runtime_transparent_bit, transparent);
		}
		else
		{
			SET_FLAG(shader->runtime_flags, _shader_runtime_invalid_bit, true);
			success = false;
		}

		shader->runtime_profile_taco = NONE;
		rasterizer_profile_set_shader_dirty_flag();
		SET_FLAG(shader->runtime_flags, _shader_runtime_postprocessed_bit, true);
	}

	return success;
}

static bool shader_template_postprocess(long shader_template_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

		if (shader_template_validate(shader_template_index))
		{
			shader_template_postprocess(shader_template_index);
		}
		else
		{
			SET_FLAG(shader_template->runtime_flags, _shader_template_runtime_invalid_bit, true);
		}

		SET_FLAG(shader_template->runtime_flags, _shader_template_runtime_postprocessed_bit, true);
	}

	return success;
}

static bool shader_pass_postprocess(long shader_pass_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_shader_pass_definition *pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);

		shader_pass_postprocess_remove_unused_parameters(shader_pass_index);

		if (shader_pass_validate(shader_pass_index) && shader_pass_postprocess(shader_pass_index))
		{
		}
		else
		{
			SET_FLAG(pass->runtime_flags, _shader_pass_runtime_invalid_bit, true);
		}

		SET_FLAG(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit, true);
	}

	return success;
}

static bool shader_light_response_postprocess(long light_response_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_shader_light_response_definition *light_response = (s_shader_light_response_definition *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, light_response_index);

		if (shader_light_response_validate(light_response_index))
		{
		}
		else
		{
			SET_FLAG(light_response->runtime_flags, _shader_light_response_runtime_invalid_bit, true);
		}

		SET_FLAG(light_response->runtime_flags, _shader_light_response_runtime_postprocessed_bit, true);
	}

	return success;
}

#endif
