/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_state_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

static char const *shader_state_common_channels_enum_definition_strings[] =
{
	"all",
	"color only",
	"alpha only",
	"custom"
};

enum_definition shader_state_common_channels_enum_definition = { k_shader_state_channels_count, shader_state_common_channels_enum_definition_strings };

static char const *shader_state_common_alpha_blend_mode_enum_definition_strings[] =
{
	"disabled",
	"add",
	"multiply",
	"add src times dstalpha",
	"add src times srcalpha",
	"add dst times srcalpha inverse",
	"alpha blend",
	"custom"
};

enum_definition shader_state_common_alpha_blend_mode_enum_definition = { k_shader_state_alpha_blend_mode_count, shader_state_common_alpha_blend_mode_enum_definition_strings };

static char const *shader_state_common_depth_mode_enum_definition_strings[] =
{
	"disabled",
	"default opaque",
	"default opaque write",
	"default transparent",
	"custom"
};

enum_definition shader_state_common_depth_mode_enum_definition = { k_shader_state_depth_mode_count, shader_state_common_depth_mode_enum_definition_strings };

TAG_FLAGS(shader_state_channels_state_flags, k_shader_state_channel_count)
{
	"R",
	"G",
	"B",
	"A"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_channels_state_block, "channels", 1, sizeof(s_shader_state_channels_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_state_channels_state_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_state_alpha_blend_state_blend_function_enum, k_shader_state_blend_function_count)
{
	"add",
	"subtract",
	"reverse subtract",
	"min",
	"max",
	"add signed",
	"reverse subtract signed",
	"logic-op"
};

TAG_ENUM(shader_state_blend_factor_enum, k_shader_state_blend_factor_count)
{
	"zero",
	"one",
	"srccolor",
	"srccolor inverse",
	"srcalpha",
	"srcalpha inverse",
	"dstcolor",
	"dstcolor inverse",
	"dstalpha",
	"dstalpha inverse",
	"srcalpha saturate",
	"constant color",
	"constant color inverse",
	"constant alpha",
	"constant alpha inverse"
};

TAG_FLAGS(shader_state_alpha_blend_state_logic_op_flags, k_shader_state_logic_op_flag_count)
{
	"src=0 dst=0",
	"src=0 dst=1",
	"src=1 dst=0",
	"src=1 dst=1"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_alpha_blend_state_block, "alpha-blend state", 1, sizeof(s_shader_state_alpha_blend_state), NULL, NULL, NULL)
{
	{ _field_enum, "blend function", &shader_state_alpha_blend_state_blend_function_enum },
	{ _field_enum, "blend src factor", &shader_state_blend_factor_enum },
	{ _field_enum, "blend dst factor", &shader_state_blend_factor_enum },
	FIELD_PAD(2),
	{ _field_argb_color, "blend color" },
	{ _field_word_flags, "logic-op flags", &shader_state_alpha_blend_state_logic_op_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_state_alpha_test_state_flags, k_shader_state_alpha_test_flag_count)
{
	"alpha-test enabled",
	"sample-alpha to coverage",
	"sample-alpha to one"
};

TAG_ENUM(shader_state_compare_function_enum, k_shader_state_compare_function_count)
{
	"never",
	"less",
	"equal",
	"less or equal",
	"greater",
	"not equal",
	"greater or equal",
	"always"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_alpha_test_state_block, "alpha-test state", 1, sizeof(s_shader_state_alpha_test_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_state_alpha_test_state_flags },
	{ _field_enum, "alpha compare function", &shader_state_compare_function_enum },
	{ _field_char_integer, "alpha-test ref:[0,255]" },
	FIELD_PAD(3),
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_state_depth_state_mode_enum, k_shader_state_depth_buffer_mode_count)
{
	"use Z",
	"use W"
};

TAG_FLAGS(shader_state_depth_state_flags, k_shader_state_depth_flag_count)
{
	"depth write",
	"offset points",
	"offset lines",
	"offset triangles",
	"clip control don't cull primitive",
	"clip control clamp",
	"clip control ignore W sign"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_depth_state_block, "depth state", 1, sizeof(s_shader_state_depth_state), NULL, NULL, NULL)
{
	{ _field_enum, "mode", &shader_state_depth_state_mode_enum },
	{ _field_enum, "depth compare function", &shader_state_compare_function_enum },
	{ _field_word_flags, "flags", &shader_state_depth_state_flags },
	FIELD_PAD(2),
	{ _field_real, "z-slope scale" },
	{ _field_real, "z-slope offset" },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_state_cull_state_mode_enum, k_shader_state_cull_mode_count)
{
	"none",
	"CW",
	"CCW"
};

TAG_ENUM(shader_state_cull_state_front_face_enum, k_shader_state_front_face_count)
{
	"CW",
	"CCW"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_cull_state_block, "cull state", 1, sizeof(s_shader_state_cull_state), NULL, NULL, NULL)
{
	{ _field_enum, "mode", &shader_state_cull_state_mode_enum },
	{ _field_enum, "front face", &shader_state_cull_state_front_face_enum },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_state_fill_state_flags, k_shader_state_fill_flag_count)
{
	"flat shading",
	"edge antialiasing"
};

TAG_ENUM(shader_state_fill_state_fill_mode_enum, k_shader_state_fill_mode_count)
{
	"solid",
	"wireframe",
	"points"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_fill_state_block, "fill state", 1, sizeof(s_shader_state_fill_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_state_fill_state_flags },
	{ _field_enum, "fill mode", &shader_state_fill_state_fill_mode_enum },
	{ _field_enum, "back fill mode", &shader_state_fill_state_fill_mode_enum },
	FIELD_PAD(2),
	{ _field_real, "line width" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_state_misc_state_flags, k_shader_state_misc_flag_count)
{
	"YUV to RGB",
	"16-bit dither",
	"32-bit DXT1 noise"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_misc_state_block, "misc state", 1, sizeof(s_shader_state_misc_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_state_misc_state_flags },
	FIELD_PAD(2),
	{ _field_rgb_color, "fog color" },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_state_constant_constant_enum, k_number_of_shader_state_constants)
{
	"constant blend color",
	"constant blend alpha (value)",
	"alpha-test ref (value)",
	"z-slope scale (value)",
	"z-slope offset (value)",
	"line width (value)",
	"fog color"
};

GLOBAL_TAG_BLOCK_NAMED(shader_state_constant_block, "render state constant", k_number_of_shader_state_constants, sizeof(s_shader_state_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source override", &shader_pass_constant_override_enum_definition },
	{ _field_enum, "constant^", &shader_state_constant_constant_enum },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_texture_state_address_mode_enum, k_shader_texture_state_address_mode_count)
{
	"wrap",
	"mirror",
	"clamp",
	"border",
	"clamp to edge"
};

GLOBAL_TAG_BLOCK_NAMED(shader_texture_state_address_state_block, "address state", 1, sizeof(s_shader_texture_state_address_state), NULL, NULL, NULL)
{
	{ _field_enum, "U address mode", &shader_texture_state_address_mode_enum },
	{ _field_enum, "V address mode", &shader_texture_state_address_mode_enum },
	{ _field_enum, "W address mode", &shader_texture_state_address_mode_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_ENUM(shader_texture_state_filter_enum, k_shader_texture_state_filter_count)
{
	"none",
	"point sampled",
	"linear",
	"anisotropic",
	"quincunx",
	"gaussian cubic"
};

TAG_ENUM(shader_texture_state_filter_state_anisotropy_enum, k_shader_texture_state_anisotropy_count)
{
	"non anisotropic",
	"2-tap",
	"3-tap",
	"4-tap"
};

GLOBAL_TAG_BLOCK_NAMED(shader_texture_state_filter_state_block, "filter state", 1, sizeof(s_shader_texture_state_filter_state), NULL, NULL, NULL)
{
	{ _field_enum, "mag filter", &shader_texture_state_filter_enum },
	{ _field_enum, "min filter", &shader_texture_state_filter_enum },
	{ _field_enum, "mip filter", &shader_texture_state_filter_enum },
	FIELD_PAD(2),
	{ _field_real, "mipmap bias" },
	{ _field_short_integer, "max mipmap index#0 means all mipmap levels are used" },
	{ _field_enum, "anisotropy", &shader_texture_state_filter_state_anisotropy_enum },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_texture_state_kill_state_flags, k_shader_texture_state_kill_flag_count)
{
	"alpha kill"
};

TAG_ENUM(shader_texture_state_kill_state_colorkey_mode_enum, k_shader_texture_state_colorkey_mode_count)
{
	"disabled",
	"zero alpha",
	"zero ARGB",
	"kill"
};

GLOBAL_TAG_BLOCK_NAMED(shader_texture_state_kill_state_block, "kill state", 1, sizeof(s_shader_texture_state_kill_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_texture_state_kill_state_flags },
	FIELD_PAD(2),
	{ _field_enum, "colorkey mode", &shader_texture_state_kill_state_colorkey_mode_enum },
	FIELD_PAD(2),
	{ _field_rgb_color, "colorkey color" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_texture_state_misc_state_component_sign_flags, k_shader_texture_state_component_sign_flag_count)
{
	"R signed",
	"G signed",
	"B signed",
	"A signed"
};

GLOBAL_TAG_BLOCK_NAMED(shader_texture_state_misc_state_block, "misc state", 1, sizeof(s_shader_texture_state_misc_state), NULL, NULL, NULL)
{
	{ _field_word_flags, "component sign flags", &shader_texture_state_misc_state_component_sign_flags },
	FIELD_PAD(2),
	{ _field_argb_color, "border color" },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_texture_state_constant_constant_enum, k_number_of_shader_texture_state_constants)
{
	"mipmap bias (value)",
	"colorkey color",
	"border color",
	"border alpha (value)",
	"bumpenv mat[0][0]",
	"bumpenv mat[0][1]",
	"bumpenv mat[1][0]",
	"bumpenv mat[1][1]",
	"bumpenv lum scale (value)",
	"bumpenv lum offset (value)"
};

GLOBAL_TAG_BLOCK_NAMED(shader_texture_state_constant_block, "texture constant", k_number_of_shader_texture_state_constants, sizeof(s_shader_state_constant), NULL, NULL, NULL)
{
	{ _field_string_id, "source parameter" },
	{ _field_enum, "source override", &shader_pass_constant_override_enum_definition },
	{ _field_enum, "constant^", &shader_texture_state_constant_constant_enum },
	FIELD_USELESS_PAD(64),
	FIELD_TERMINATOR
};
