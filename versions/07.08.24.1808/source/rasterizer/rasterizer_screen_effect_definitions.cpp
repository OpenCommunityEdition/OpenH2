/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_screen_effect_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static void rasterizer_screen_effect_convolution_construct(void *address);
static void rasterizer_screen_effect_pass_reference_construct(void *address);

/* ---------- globals */

extern tag_reference_definition global_shader_reference;

/* ---------- tag definitions */

static TAG_DATA_DEFINITION(rasterizer_screen_effect_text_definition, 6, 0, UNSIGNED_SHORT_MAX, NULL, NULL);

TAG_ENUM(rasterizer_screen_effect_stage_mode_enum, 5)
{
	"default",
	"viewport normalized",
	"viewport relative",
	"framebuffer relative",
	"zero"
};

TAG_FLAGS(rasterizer_screen_effect_stage_flags, 1)
{
	"xy scaled by z_far"
};

TAG_BLOCK_NAMED(rasterizer_screen_effect_texcoord_generation_advanced_control_block, "advanced control", 1, sizeof(s_rasterizer_screen_effect_texcoord_generation_advanced_control), NULL, NULL, NULL)
{
	{ _field_word_flags, "stage 0 flags", &rasterizer_screen_effect_stage_flags },
	{ _field_word_flags, "stage 1 flags", &rasterizer_screen_effect_stage_flags },
	{ _field_word_flags, "stage 2 flags", &rasterizer_screen_effect_stage_flags },
	{ _field_word_flags, "stage 3 flags", &rasterizer_screen_effect_stage_flags },
	{ _field_real_plane3d, "stage 0 offset" },
	{ _field_real_plane3d, "stage 1 offset" },
	{ _field_real_plane3d, "stage 2 offset" },
	{ _field_real_plane3d, "stage 3 offset" },
	FIELD_TERMINATOR
};

TAG_ENUM(rasterizer_screen_effect_target_enum, 5)
{
	"framebuffer",
	"texaccum",
	"texaccum small",
	"texaccum tiny",
	"copy fb to texaccum"
};

TAG_FLAGS(rasterizer_screen_effect_convolution_flags, 3)
{
	"only when primary is active",
	"only when secondary is active",
	"predator zoom"
};

TAG_BLOCK_CONSTRUCTED(static, rasterizer_screen_effect_convolution_block, "convolution", k_maximum_convolutions_per_rasterizer_screen_effect_pass_reference, sizeof(s_rasterizer_screen_effect_convolution), NULL, NULL, rasterizer_screen_effect_convolution_construct, NULL)
{
	FIELD_EXPLANATION("CONVOLUTION", "Convolution blurs the target of this pass reference to the SCREEN EFFECT CONVOLUTION buffer, which is accessible in the shader system through a texture extern. It is not cheap especially for large convolution amounts, so please use it sparingly!! Note that the resolution will be clamped to 64x64 minimum and 768000 pixels total maximum."),
	{ _field_word_flags, "flags", &rasterizer_screen_effect_convolution_flags },
	FIELD_PAD(2),
	FIELD_PAD(64),
	{ _field_real, "convolution amount:[0,+inf)" },
	{ _field_real, "filter scale" },
	{ _field_real_fraction, "filter box factor:[0,1] not used for zoom" },
	{ _field_real, "zoom falloff radius" },
	{ _field_real, "zoom cutoff radius" },
	{ _field_real_fraction, "resolution scale:[0,1]" },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, rasterizer_screen_effect_pass_reference_block, "pass reference", k_maximum_pass_references_per_rasterizer_screen_effect, sizeof(s_rasterizer_screen_effect_pass_reference), NULL, NULL, rasterizer_screen_effect_pass_reference_construct, NULL)
{
	{ _field_data, "explanation", &rasterizer_screen_effect_text_definition },
	FIELD_EXPLANATION("IMPLEMENTATIONS", "Used to control which shader pass implementations are used depending on whether the primary and/or secondary external inputs are greater than zero. An implementation of -1 will not draw anything."),
	{ _field_short_integer, "layer pass index*:leave as -1 unless debugging" },
	FIELD_PAD(2),
	{ _field_char_integer, "primary=0 and secondary=0:implementation index" },
	{ _field_char_integer, "primary>0 and secondary=0:implementation index" },
	{ _field_char_integer, "primary=0 and secondary>0:implementation index" },
	{ _field_char_integer, "primary>0 and secondary>0:implementation index" },
	FIELD_PAD(64),
	FIELD_EXPLANATION("TEXCOORD GENERATION", 
		"* DEFAULT: Use for mask bitmaps that are mirrored and offset through the texcoords supplied to the screen effect (e.g. through the weapon HUD interface). The shader system must handle scaling.\n"
		"\n"
		"* VIEWPORT NORMALIZED: Use when copying from texaccum or some other buffer or when applying a texture that is not an interface mask (e.g. another kind of mask, a noise map, etc. which is not mirrored or offset through the weapon HUD interface). Texture coordinates will range from [0,1][0,1] within the viewport, and the shader system must handle scaling if the bitmap is a linear target or an interface bitmap.\n"
		"\n"
		"* VIEWPORT RELATIVE: Should not be used! This mode was necessary before we had he ability for the shader system to scale by texture resolution. Texture coordinates will range from [0,viewport_size_x][0,viewport_size_y] within the viewport.\n"
		"\n"
		"* FRAMEBUFFER RELATIVE: Use when copying from the framebuffer. Texture coordinates will range from [viewport_bounds.x0,viewport_bounds.x1][viewport_bounds.y0,viewport_bounds.y1] within the viewport. Let the shader system assume normalized [0,1] coordinate range.\n"
		"\n"
		"* ZERO: Use when doing dependent-z reads. Texture coordinates will be zero before applying offset (in advanced control block). Offset should be {1/(z_max-z_min), 0, -z_min/(z_max-z_min), 0} where z_min and z_max are in world units, and the \"xy scaled by z_far\" flag should be checked."),
	{ _field_enum, "stage 0 mode", &rasterizer_screen_effect_stage_mode_enum },
	{ _field_enum, "stage 1 mode", &rasterizer_screen_effect_stage_mode_enum },
	{ _field_enum, "stage 2 mode", &rasterizer_screen_effect_stage_mode_enum },
	{ _field_enum, "stage 3 mode", &rasterizer_screen_effect_stage_mode_enum },
	{ _field_block, "advanced control", &rasterizer_screen_effect_texcoord_generation_advanced_control_block },
	FIELD_EXPLANATION("TARGET", ""),
	{ _field_enum, "target", &rasterizer_screen_effect_target_enum },
	FIELD_PAD(2),
	FIELD_PAD(64),
	{ _field_block, "convolution", &rasterizer_screen_effect_convolution_block },
	FIELD_TERMINATOR
};

TAG_GROUP(screen_effect, SCREEN_EFFECT_DEFINITION_TAG, 4, sizeof(s_rasterizer_screen_effect_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("SCREEN EFFECT", "A screen effect is essentially a collection of pass references, each one corresponding to a shader pass reference from the template. Note that only shader passes in the TRANSPARENT layer are considered during screen effect rendering."),
	FIELD_PAD(64),
	{ _field_tag_reference, "shader", &global_shader_reference },
	FIELD_PAD(64),
	{ _field_block, "pass references", &rasterizer_screen_effect_pass_reference_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static void rasterizer_screen_effect_convolution_construct(void *address)
{
	s_rasterizer_screen_effect_convolution *convolution = (s_rasterizer_screen_effect_convolution *)address;

	convolution->flags = FLAG(_screen_effect_convolution_only_when_primary_active_bit);
	convolution->convolution_amount = 8.0f;
	convolution->filter_scale = 1.0f;
	convolution->filter_box_factor = 0.25f;
	convolution->resolution_scale = 0.5f;
}

static void rasterizer_screen_effect_pass_reference_construct(void *address)
{
	s_rasterizer_screen_effect_pass_reference *pass_reference = (s_rasterizer_screen_effect_pass_reference *)address;

	pass_reference->shader_pass_index = NONE;
}
