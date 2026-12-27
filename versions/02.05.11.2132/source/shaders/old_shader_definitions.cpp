/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/old_shader_definitions.h"
#include "math/real_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

#ifdef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/periodic_functions.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\old_shader_definitions.cpp"

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool shader_postprocess(long shader_index, bool for_editing);
static void shader_screen_postprocess(shader *base_shader, bool for_editing);
static void shader_effect_postprocess(shader *base_shader, bool for_editing);
static void shader_decal_postprocess(shader *base_shader, bool for_editing);
static void shader_model_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_water_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_glass_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_meter_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_plasma_postprocess(shader *base_shader, bool for_editing);
static void shader_environment_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_generic_postprocess(shader *base_shader, bool for_editing);
static void shader_transparent_chicago_postprocess(shader *base_shader, bool for_editing);
static void shader_stencilshadow_postprocess(shader *base_shader, bool for_editing);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

static unsigned long const shader_group_tags[NUMBER_OF_SHADER_TYPES] =
{
	SHADER_SCREEN_DEFINITION_TAG,
	(unsigned long)NONE,
	SHADER_DECAL_DEFINITION_TAG,
	SHADER_ENVIRONMENT_DEFINITION_TAG,
	SHADER_MODEL_DEFINITION_TAG,
	SHADER_TRANSPARENT_GENERIC_DEFINITION_TAG,
	SHADER_TRANSPARENT_CHICAGO_DEFINITION_TAG,
	SHADER_TRANSPARENT_WATER_DEFINITION_TAG,
	SHADER_TRANSPARENT_GLASS_DEFINITION_TAG,
	SHADER_TRANSPARENT_METER_DEFINITION_TAG,
	SHADER_TRANSPARENT_PLASMA_DEFINITION_TAG,
	SHADER_STENCILSHADOW_DEFINITION_TAG
};

/* the one that is being postprocessed, for the debugger */
static char *shader_name;

static char const *shader_bump_map_flags_definition_strings[] =
{
	"no anisotropic filter"
};

flags_definition shader_bump_map_flags_definition = { NUMBER_OF_SHADER_BUMP_MAP_FLAGS, shader_bump_map_flags_definition_strings };

TAG_ENUM(shader_environment_gloss_enum, 12)
{
	"default (normal)",
	"(1) stupidly wide",
	"(2) very very wide",
	"(3) very wide",
	"(4) wide",
	"(5) sorta wide",
	"(6) kinda wide",
	"(8) normal",
	"(9) kinda narrow",
	"(10) narrow",
	"(12) very narrow",
	"(16) stupidly narrow"
};

TAG_ENUM(shader_environment_fresnel_enum, 2)
{
	"corrected",
	"uncorrected (linear)"
};

static char const *shader_framebuffer_blend_functions_enum_strings[] =
{
	"alpha blend",
	"multiply",
	"double multiply",
	"add",
	"subtract",
	"component min",
	"component max",
	"alpha-multiply add"
};

enum_definition shader_framebuffer_blend_functions_enum = { NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS, shader_framebuffer_blend_functions_enum_strings };

static char const *shader_framebuffer_fade_modes_enum_strings[] =
{
	"none",
	"fade when perpendicular",
	"fade when parallel"
};

enum_definition shader_framebuffer_fade_modes_enum = { NUMBER_OF_SHADER_FRAMEBUFFER_FADE_MODES, shader_framebuffer_fade_modes_enum_strings };

char const *shader_type_names[NUMBER_OF_SHADER_TYPES] =
{
	"screen",
	"effect",
	"decal",
	"environment",
	"model",
	"transparent generic",
	"transparent chicago",
	"transparent water",
	"transparent glass",
	"transparent meter",
	"transparent plasma",
	"stencilshadow"
};

/* no field uses these two any more */
TAG_FLAGS(shader_radiosity_flags, 3)
{
	"simple parameterization#lightmap texture parametrization should correspond to diffuse texture parametrization",
	"ignore normals#light independent of normals (trees)",
	"transparent lit"
};

TAG_ENUM(shader_detail_level_enum, 4)
{
	"high",
	"medium",
	"low",
	"turd"
};

TAG_FLAGS(old_shader_flags, 0)
{
	"none"
};

TAG_GROUP_FULL(old_shader, OLD_SHADER_DEFINITION_TAG, 1, sizeof(_shader), FLAG(_tag_group_can_be_reloaded_bit), NONE, shader_postprocess, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_PAD(32),
	FIELD_EXPLANATION("physics properties", ""),
	{ _field_word_flags, "flags", &old_shader_flags },
	{ _field_enum, "material type", &global_material_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_environment_flags, NUMBER_OF_SHADER_ENVIRONMENT_FLAGS)
{
	"alpha-tested",
	"bump map is specular mask",
	"true atmospheric fog",
	"no diffuse or specular bloom"
};

TAG_ENUM(shader_environment_type_enum, NUMBER_OF_SHADER_ENVIRONMENT_TYPES)
{
	"normal",
	"blended",
	"blended base specular"
};

TAG_ENUM(shader_environment_detail_map_function_enum, NUMBER_OF_SHADER_ENVIRONMENT_DETAIL_FUNCTIONS)
{
	"double/biased multiply",
	"multiply",
	"double/biased add"
};

TAG_FLAGS(shader_environment_flags_2, NUMBER_OF_SHADER_ENVIRONMENT_DIFFUSE_FLAGS)
{
	"rescale detail maps",
	"rescale bump map"
};

static char const *shader_environment_self_illumination_flags_strings[] =
{
	"unfiltered",
	"casts light into lightmap"
};

flags_definition shader_environment_self_illumination_flags = { NUMBER_OF_SHADER_ENVIRONMENT_SELF_ILLUMINATION_FLAGS, shader_environment_self_illumination_flags_strings };

TAG_FLAGS(shader_environment_flags_3, NUMBER_OF_SHADER_ENVIRONMENT_SPECULAR_FLAGS)
{
	"overbright",
	"extra-shiny",
	"lightmap is specular"
};

TAG_FLAGS(shader_environment_flags_4, NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_FLAGS)
{
	"dynamic mirror"
};

TAG_ENUM(shader_environment_type_enum_2, NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_TYPES)
{
	"bumped cube-map",
	"flat cube-map",
	"bumped radiosity"
};

static TAG_REFERENCE_DEFINITION(shader_environment_new_shader_reference, SHADER_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(shader_environment_new_shader_template_reference, SHADER_TEMPLATE_DEFINITION_TAG);

TAG_GROUP_FULL(shader_environment, SHADER_ENVIRONMENT_DEFINITION_TAG, 2, sizeof(_shader_environment), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("environment shader", "Setting <true atmospheric fog> enables per-pixel atmospheric fog (for models) but disables point/spot lights, planar fog, and the ability to control the atmospheric fog density for this shader."),
	{ _field_word_flags, "flags", &shader_environment_flags },
	FIELD_EXPLANATION("environment shader type", 
		"Controls how diffuse maps are combined:\n"
		"\n"
		"NORMAL:\n"
		"Secondary detail map alpha controls blend between primary and secondary detail map. Specular mask is alpha of blended primary and secondary detail map alpha multiplied by alpha of micro detail map.\n"
		"\n"
		"BLENDED:\n"
		"Base map alpha controls blend between primary and secondary detail map. Specular mask is alpha of blended primary and secondary detail map alpha multiplied by alpha of micro detail map.\n"
		"\n"
		"BLENDED BASE SPECULAR:\n"
		"Same as BLENDED, except specular mask is alpha is base map times alpha of micro detail map."),
	{ _field_enum, "type", &shader_environment_type_enum },
	FIELD_EXPLANATION("lens flares", ""),
	{ _field_real, "lens flare spacing:world units#0 places a single lens flare" },
	{ _field_tag_reference, "lens flare", &global_lens_flare_reference },
	FIELD_EXPLANATION("lightmap options", "0.0 defaults to 1.0.  a lightmap scale of 2.0 means that this material's lightmaps will be twice as detailed as other surfaces"),
	{ _field_real, "lightmap density scale" },
	FIELD_EXPLANATION("new shader template", ""),
	{ _field_tag_reference, "new shader template", &shader_environment_new_shader_template_reference },
	FIELD_PAD(24),
	FIELD_EXPLANATION("diffuse properties", ""),
	{ _field_word_flags, "flags", &shader_environment_flags_2 },
	FIELD_PAD(2),
	FIELD_PAD(24),
	{ _field_tag_reference, "base map", &global_bitmap_reference },
	FIELD_PAD(24),
	{ _field_enum, "detail map function#affects primary and secondary detail maps", &shader_environment_detail_map_function_enum },
	FIELD_PAD(2),
	{ _field_real, "primary detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "primary detail map", &global_bitmap_reference },
	{ _field_real, "secondary detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "secondary detail map", &global_bitmap_reference },
	FIELD_PAD(24),
	{ _field_enum, "micro detail map function", &shader_environment_detail_map_function_enum },
	FIELD_PAD(2),
	{ _field_real, "micro detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "micro detail map", &global_bitmap_reference },
	{ _field_real_rgb_color, "material color#modulates incoming diffuse light, including lightmaps, but excluding self-illumination and specular effects" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("bump properties", "Perforated (alpha-tested) shaders use alpha in bump map."),
	{ _field_word_flags, "bump map flags", &shader_bump_map_flags_definition },
	FIELD_PAD(2),
	{ _field_real, "bump map scale" },
	{ _field_tag_reference, "bump map", &global_bitmap_reference },
	FIELD_PAD(8),
	FIELD_PAD(16),
	FIELD_EXPLANATION("texture scrolling animation", "Scrolls all 2D maps simultaneously."),
	{ _field_enum, "u-animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "u-animation period:seconds" },
	{ _field_real, "u-animation scale:base map repeats" },
	{ _field_enum, "v-animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "v-animation period:seconds" },
	{ _field_real, "v-animation scale:base map repeats" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("self-illumination properties", 
		"There are three self-illumination effects which are added together. Each effect has an <on color>, used when the shader is active, and an <off color>, used when the shader is not active. The self-illumination map is used as follows:\n"
		"* RED: primary mask\n"
		"* GREEN: secondary mask\n"
		"* BLUE: plasma mask\n"
		"* ALPHA: plasma animation reference\n"
		"\n"
		"Each effect also has an animation <function>, <period> and <phase>, used when the shader is active. The primary and secondary effects simply modulate the <on color> by the animation value to produce an animation color, and then blend between the animation color and the <off color> based on the shader's activation level, and finally modulate by the mask.\n"
		"\n"
		"The plasma shader compares the animation value with the alpha channel of the map (the plasma animation reference) and produces a high value when they are similar and a dark value when they are different. This value modulates the <plasma on color> to produce a plasma animation color, and the rest proceeds just like the primary and secondary effects."),
	{ _field_word_flags, "flags", &shader_environment_self_illumination_flags },
	FIELD_PAD(2),
	{ _field_real, "radiosity power scale" },
	FIELD_PAD(20),
	{ _field_real_rgb_color, "primary on color" },
	{ _field_real_rgb_color, "primary off color" },
	{ _field_enum, "primary animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "primary animation period:seconds#0 defaults to 1" },
	{ _field_real, "primary animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real_rgb_color, "secondary on color" },
	{ _field_real_rgb_color, "secondary off color" },
	{ _field_enum, "secondary animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "secondary animation period:seconds#0 defaults to 1" },
	{ _field_real, "secondary animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real_rgb_color, "plasma on color" },
	{ _field_real_rgb_color, "plasma off color" },
	{ _field_enum, "plasma animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "plasma animation period:seconds#0 defaults to 1" },
	{ _field_real, "plasma animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real, "map scale#0 defaults to 1" },
	{ _field_tag_reference, "map", &global_bitmap_reference },
	{ _field_real_rgb_color, "bloom mask" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("specular properties", 
		"Controls dynamic specular highlights. The highlight is modulated by <brightness> as well as a blend between <perpendicular color> and <parallel color>.\n"
		"\n"
		"Set <brightness> to zero to disable."),
	{ _field_word_flags, "flags", &shader_environment_flags_3 },
	FIELD_PAD(2),
	{ _field_enum, "gloss", &shader_environment_gloss_enum },
	{ _field_enum, "fresnel", &shader_environment_fresnel_enum },
	{ _field_real, "diffuse bloom response" },
	{ _field_real, "specular bloom response" },
	FIELD_PAD(4),
	{ _field_real_fraction, "brightness:[0,1]#0 is no specular hilights" },
	FIELD_PAD(20),
	{ _field_real_rgb_color, "perpendicular color#hilight color when viewed perpendicularly" },
	{ _field_real_rgb_color, "parallel color#hilight color when viewed at a glancing angle" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("reflection properties", 
		"Controls environment cube map reflections. The color of the cube map is \"tinted\" by a blend between <perpendicular color> and <parallel color> from the SPECULAR PROPERTIES above, and then modulated by a blend between <perpendicular brightness> and <parallel brightness>.\n"
		"\n"
		"BUMPED CUBE MAP:\n"
		"This type of reflection uses the shader's bump map (if it exists) to affect the reflection, as well as the perpendicular and parallel brightness (i.e. the \"fresnel\" effect).\n"
		"\n"
		"FLAT CUBE MAP:\n"
		"This is the fastest type of reflection. The bump map is used to attenuate the fresnel effect, but the reflection image itself is not bumped.\n"
		"\n"
		"Clear <reflection cube map> or set both <perpendicular brightness> and <parallel brightness> to zero to disable."),
	{ _field_word_flags, "flags", &shader_environment_flags_4 },
	{ _field_enum, "type", &shader_environment_type_enum_2 },
	{ _field_real_fraction, "lightmap brightness scale:[0,1]#reflection brightness when lightmap brightness is 1" },
	FIELD_PAD(28),
	{ _field_real_fraction, "perpendicular brightness:[0,1]#brightness when viewed perpendicularly" },
	{ _field_real_fraction, "parallel brightness:[0,1]#brightness when viewed at a glancing angle" },
	FIELD_PAD(16),
	FIELD_PAD(8),
	FIELD_PAD(16),
	{ _field_tag_reference, "reflection cube map", &global_bitmap_reference },
	{ _field_tag_reference, "new shader", &shader_environment_new_shader_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_model_flags, NUMBER_OF_SHADER_MODEL_FLAGS)
{
	"detail after reflection",
	"two-sided",
	"not alpha-tested",
	"alpha-blended decal",
	"true atmospheric fog"
};

TAG_ENUM(shader_model_detail_function_enum, NUMBER_OF_SHADER_MODEL_DETAIL_FUNCTIONS)
{
	"double/biased multiply",
	"multiply",
	"double/biased add"
};

TAG_ENUM(shader_model_detail_mask_enum, NUMBER_OF_SHADER_MODEL_DETAIL_MASKS)
{
	"none",
	"reflection mask inverse",
	"reflection mask",
	"self-illumination mask inverse",
	"self-illumination mask",
	"change-color mask inverse",
	"change-color mask",
	"multipurpose map alpha inverse",
	"multipurpose map alpha"
};

TAG_FLAGS(shader_model_flags_2, NUMBER_OF_SHADER_MODEL_SELF_ILLUMINATION_FLAGS)
{
	"no random phase"
};

TAG_GROUP_FULL(shader_model, SHADER_MODEL_DEFINITION_TAG, 2, sizeof(_shader_model), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("model shader", "Setting <true atmospheric fog> enables per-pixel atmospheric fog but disables point/spot lights, planar fog, and the ability to control the atmospheric fog density for this shader."),
	{ _field_word_flags, "flags", &shader_model_flags },
	FIELD_PAD(2),
	FIELD_PAD(12),
	{ _field_real_fraction, "translucency#amount of light that can illuminate the shader from behind" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("change color", "Change color is used to recolor the diffuse map, it affects pixels based on the BLUE channel of the multipurpose map."),
	{ _field_enum, "change color source", &global_object_change_color_enum },
	FIELD_PAD(2),
	FIELD_PAD(28),
	FIELD_EXPLANATION("self-illumination", "Self-illumination adds diffuse light to pixels based on the GREEN channel of the multipurpose map. The external self-illumination color referenced by <color source> is modulated by the self-illumination animation."),
	{ _field_word_flags, "flags", &shader_model_flags_2 },
	FIELD_PAD(2),
	{ _field_enum, "color source", &global_object_change_color_enum },
	{ _field_enum, "animation function", &global_periodic_functions_enum },
	{ _field_real, "animation period:seconds" },
	{ _field_real_rgb_color, "animation color lower bound" },
	{ _field_real_rgb_color, "animation color upper bound" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("maps", 
		"Base map alpha is used for alpha-testing.\n"
		"\n"
		"Multipurpose map is used for the following:\n"
		"* RED: specular reflection mask (modulates reflections)\n"
		"* GREEN: self-illumination mask (adds to diffuse light)\n"
		"* BLUE: primary change color mask (recolors diffuse map)\n"
		"* ALPHA: auxiliary mask\n"
		"\n"
		"Note that when DXT1 compressed color-key textures are used for the multipurpose map (as they should be normally), the alpha channel is 1-bit and any non-zero alpha pixels must have zero-color, therefore the secondary change color mask cannot affect pixels already affected by any of the other channels.\n"
		"\n"
		"Detail map affects diffuse map, and optionally affects reflection if <detail after reflection> flag is set."),
	{ _field_real, "map u-scale#0 defaults to 1; scales all 2D maps simultaneously" },
	{ _field_real, "map v-scale#0 defaults to 1; scales all 2D maps simultaneously" },
	{ _field_tag_reference, "base map", &global_bitmap_reference },
	FIELD_PAD(8),
	{ _field_tag_reference, "multipurpose map", &global_bitmap_reference },
	FIELD_PAD(8),
	{ _field_enum, "detail function#controls how detail map is applied to diffuse map", &shader_model_detail_function_enum },
	{ _field_enum, "detail mask#controls how detail map is masked", &shader_model_detail_mask_enum },
	{ _field_real, "detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "detail map", &global_bitmap_reference },
	{ _field_real, "detail map v-scale#0 defaults to 1 (applied on top of detail map scale above)" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("texture scrolling animation", "Scrolls all 2D maps simultaneously."),
	{ _field_enum, "u-animation source", &global_object_function_enum },
	{ _field_enum, "u-animation function", &global_periodic_functions_enum },
	{ _field_real, "u-animation period:seconds#0 defaults to 1" },
	{ _field_real, "u-animation phase" },
	{ _field_real, "u-animation scale:repeats#0 defaults to 1" },
	{ _field_enum, "v-animation source", &global_object_function_enum },
	{ _field_enum, "v-animation function", &global_periodic_functions_enum },
	{ _field_real, "v-animation period:seconds#0 defaults to 1" },
	{ _field_real, "v-animation phase" },
	{ _field_real, "v-animation scale:repeats#0 defaults to 1" },
	{ _field_enum, "rotation-animation source", &global_object_function_enum },
	{ _field_enum, "rotation-animation function", &global_periodic_functions_enum },
	{ _field_real, "rotation-animation period:seconds#0 defaults to 1" },
	{ _field_real, "rotation-animation phase" },
	{ _field_real, "rotation-animation scale:degrees#0 defaults to 360" },
	{ _field_real_point2d, "rotation-animation center" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("reflection properties", ""),
	{ _field_real, "reflection falloff distance:world units#distance at which the reflection begins to fade out" },
	{ _field_real, "reflection cutoff distance:world units#distance at which the reflection fades out entirely (0 means no cutoff)" },
	{ _field_real_fraction, "perpendicular brightness:[0,1]#reflection brightness when viewed perpendicularly" },
	{ _field_real_rgb_color, "perpendicular tint color#reflection tint color when viewed perpendicularly" },
	{ _field_real_fraction, "parallel brightness:[0,1]#reflection brightness when viewed at a glancing angle" },
	{ _field_real_rgb_color, "parallel tint color#reflection tint color when viewed at a glancing angle" },
	{ _field_tag_reference, "reflection cube map", &global_bitmap_reference },
	FIELD_PAD(16),
	FIELD_PAD(4),
	FIELD_PAD(16),
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static char const *shader_effect_flags_strings[] =
{
	"sort bias",
	"nonlinear tint",
	"don't overdraw fp weapon"
};

flags_definition shader_effect_flags = { NUMBER_OF_SHADER_EFFECT_FLAGS, shader_effect_flags_strings };

static char const *shader_effect_secondary_map_anchors_enum_strings[] =
{
	"with primary",
	"with screen space",
	"zsprite"
};

enum_definition shader_effect_secondary_map_anchors_enum = { NUMBER_OF_SHADER_EFFECT_SECONDARY_MAP_ANCHORS, shader_effect_secondary_map_anchors_enum_strings };

static char const *shader_effect_map_flags_strings[] =
{
	"unfiltered"
};

flags_definition shader_effect_map_flags = { NUMBER_OF_SHADER_EFFECT_MAP_USER_FLAGS, shader_effect_map_flags_strings };

TAG_REFERENCE_DEFINITION(global_shader_reference_old, OLD_SHADER_DEFINITION_TAG);

TAG_BLOCK(shader_transparent_layer_block, MAXIMUM_EXTRA_LAYERS_PER_SHADER_TRANSPARENT, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "shader", &global_shader_reference_old },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_transparent_generic_map_flags, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_MAP_FLAGS)
{
	"unfiltered",
	"u-clamped",
	"v-clamped"
};

TAG_BLOCK(shader_transparent_generic_map_block, MAXIMUM_MAPS_PER_SHADER_TRANSPARENT_GENERIC, sizeof(shader_transparent_generic_map), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_transparent_generic_map_flags },
	{ _field_char_integer, "cinematic layer#which of the cinematic_layers controls the alpha of this map" },
	FIELD_PAD(1),
	{ _field_real, "map u-offset" },
	{ _field_real, "map v-offset" },
	{ _field_real, "map u-scale#0 defaults to 1" },
	{ _field_real, "map v-scale#0 defaults to 1" },
	FIELD_PAD(8),
	{ _field_tag_reference, "map", &global_bitmap_reference },
	FIELD_PAD(24),
	{ _field_tag_reference, "new shader", &shader_environment_new_shader_reference },
	{ _field_tag_reference, "new shader template", &shader_environment_new_shader_template_reference },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_transparent_generic_stage_flags, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_FLAGS)
{
	"color mux",
	"alpha mux",
	"A-out controls color0 animation",
	"colors from cinematic layers"
};

TAG_ENUM(shader_transparent_generic_stage_input_a_enum, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS)
{
	"zero",
	"one",
	"one half",
	"negative one",
	"negative one half",
	"map color 0",
	"map color 1",
	"map color 2",
	"map color 3",
	"vertex color 0 / diffuse light",
	"vertex color 1 / fade(perpendicular)",
	"scratch color 0",
	"scratch color 1",
	"constant color 0",
	"constant color 1",
	"map alpha 0",
	"map alpha 1",
	"map alpha 2",
	"map alpha 3",
	"vertex alpha 0 / fade(none)",
	"vertex alpha 1 / fade(perpendicular)",
	"scratch alpha 0",
	"scratch alpha 1",
	"constant alpha 0",
	"constant alpha 1"
};

TAG_ENUM(shader_transparent_generic_stage_input_a_enum_2, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS)
{
	"zero",
	"one",
	"one half",
	"negative one",
	"negative one half",
	"map alpha 0",
	"map alpha 1",
	"map alpha 2",
	"map alpha 3",
	"vertex alpha 0 / fade(none)",
	"vertex alpha 1 / fade(perpendicular)",
	"scratch alpha 0",
	"scratch alpha 1",
	"constant alpha 0",
	"constant alpha 1",
	"map blue 0",
	"map blue 1",
	"map blue 2",
	"map blue 3",
	"vertex blue 0 / blue light",
	"vertex blue 1 / fade(parallel)",
	"scratch blue 0",
	"scratch blue 1",
	"constant blue 0",
	"constant blue 1"
};

TAG_ENUM(shader_transparent_generic_stage_input_a_mapping_enum, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS)
{
	"clamp(x)",
	"1 - clamp(x)",
	"2*clamp(x) - 1",
	"1 - 2*clamp(x)",
	"clamp(x) - 1/2",
	"1/2 - clamp(x)",
	"x",
	"-x"
};

TAG_ENUM(shader_transparent_generic_stage_output_ab_enum, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS)
{
	"discard",
	"scratch color 0 / final color",
	"scratch color 1",
	"vertex color 0",
	"vertex color 1",
	"map color 0",
	"map color 1",
	"map color 2",
	"map color 3"
};

TAG_ENUM(shader_transparent_generic_stage_output_ab_enum_2, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS)
{
	"discard",
	"scratch alpha 0 / final alpha",
	"scratch alpha 1",
	"vertex alpha 0 / fog",
	"vertex alpha 1",
	"map alpha 0",
	"map alpha 1",
	"map alpha 2",
	"map alpha 3"
};

TAG_ENUM(shader_transparent_generic_stage_output_ab_function_enum, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_FUNCTIONS)
{
	"multiply",
	"dot product"
};

TAG_ENUM(shader_transparent_generic_stage_output_mapping_enum, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS)
{
	"identity",
	"scale by 1/2",
	"scale by 2",
	"scale by 4",
	"bias by -1/2",
	"expand normal"
};

TAG_BLOCK(shader_transparent_generic_stage_block, MAXIMUM_STAGES_PER_SHADER_TRANSPARENT_GENERIC, sizeof(shader_transparent_generic_stage), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_transparent_generic_stage_flags },
	FIELD_PAD(2),
	FIELD_EXPLANATION("constants and animation", "Constant color 0 is animated in exactly the same way as the self-illumination color of the model shader, except that it has an alpha component in addition to the RGB components. Constant color 1 is just a constant."),
	{ _field_enum, "color0 source", &global_object_change_color_enum },
	{ _field_enum, "color0 animation function", &global_periodic_functions_enum },
	{ _field_real, "color0 animation period:seconds#0 defaults to 1" },
	{ _field_real_argb_color, "color0 animation lower bound" },
	{ _field_real_argb_color, "color0 animation upper bound" },
	{ _field_real_argb_color, "color1" },
	FIELD_EXPLANATION("color inputs", ""),
	{ _field_enum, "input A", &shader_transparent_generic_stage_input_a_enum },
	{ _field_enum, "input A mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input B", &shader_transparent_generic_stage_input_a_enum },
	{ _field_enum, "input B mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input C", &shader_transparent_generic_stage_input_a_enum },
	{ _field_enum, "input C mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input D", &shader_transparent_generic_stage_input_a_enum },
	{ _field_enum, "input D mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	FIELD_EXPLANATION("color outputs", ""),
	{ _field_enum, "output AB", &shader_transparent_generic_stage_output_ab_enum },
	{ _field_enum, "output AB function", &shader_transparent_generic_stage_output_ab_function_enum },
	{ _field_enum, "output CD", &shader_transparent_generic_stage_output_ab_enum },
	{ _field_enum, "output CD function", &shader_transparent_generic_stage_output_ab_function_enum },
	{ _field_enum, "output AB CD mux/sum", &shader_transparent_generic_stage_output_ab_enum },
	{ _field_enum, "output mapping", &shader_transparent_generic_stage_output_mapping_enum },
	FIELD_EXPLANATION("alpha inputs", ""),
	{ _field_enum, "input A", &shader_transparent_generic_stage_input_a_enum_2 },
	{ _field_enum, "input A mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input B", &shader_transparent_generic_stage_input_a_enum_2 },
	{ _field_enum, "input B mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input C", &shader_transparent_generic_stage_input_a_enum_2 },
	{ _field_enum, "input C mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	{ _field_enum, "input D", &shader_transparent_generic_stage_input_a_enum_2 },
	{ _field_enum, "input D mapping", &shader_transparent_generic_stage_input_a_mapping_enum },
	FIELD_EXPLANATION("alpha outputs", ""),
	{ _field_enum, "output AB", &shader_transparent_generic_stage_output_ab_enum_2 },
	{ _field_enum, "output CD", &shader_transparent_generic_stage_output_ab_enum_2 },
	{ _field_enum, "output AB CD mux/sum", &shader_transparent_generic_stage_output_ab_enum_2 },
	{ _field_enum, "output mapping", &shader_transparent_generic_stage_output_mapping_enum },
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_transparent_generic_flags, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_USER_FLAGS)
{
	"alpha-tested",
	"decal",
	"two-sided"
};

TAG_FLAGS(shader_transparent_generic_radiosity_flags, NUMBER_OF_SHADER_TRANSPARENT_GENERIC_RADIOSITY_FLAGS)
{
	"casts light into lightmaps"
};

static char const *shader_transparent_generic_types_strings[] =
{
	"2D map",
	"first map is reflection cube map",
	"first map is viewer normal map"
};

enum_definition shader_transparent_generic_types = { NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES, shader_transparent_generic_types_strings };

TAG_GROUP_FULL(shader_transparent_generic, SHADER_TRANSPARENT_GENERIC_DEFINITION_TAG, 1, sizeof(_shader_transparent_generic), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("generic transparent shader", ""),
	FIELD_PAD(1),
	{ _field_byte_flags, "flags", &shader_transparent_generic_flags },
	{ _field_enum, "first map type", &shader_transparent_generic_types },
	{ _field_enum, "framebuffer blend function", &shader_framebuffer_blend_functions_enum },
	FIELD_EXPLANATION("lightmapping", "for power scale, 0.0 defaults to 1.0"),
	{ _field_byte_flags, "radiosity flags", &shader_transparent_generic_radiosity_flags },
	FIELD_PAD(1),
	{ _field_real, "radiosity power scale" },
	FIELD_EXPLANATION("lens flares", ""),
	{ _field_real, "lens flare spacing:world units#0 places a single lens flare" },
	{ _field_tag_reference, "lens flare", &global_lens_flare_reference },
	{ _field_block, "extra layers", &shader_transparent_layer_block },
	{ _field_block, "maps", &shader_transparent_generic_map_block },
	{ _field_block, "stages", &shader_transparent_generic_stage_block },
	FIELD_TERMINATOR
};

TAG_ENUM(shader_transparent_chicago_map_flags, NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_MAP_USER_FLAGS)
{
	"unfiltered",
	"alpha replicate",
	"u-clamped",
	"v-clamped"
};

TAG_ENUM(shader_transparent_chicago_map_color_function_enum, NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_MAP_FUNCTIONS)
{
	"current",
	"next map",
	"multiply",
	"double-multiply",
	"add",
	"add-signed current",
	"add-signed next map",
	"subtract current",
	"subtract next map",
	"blend current alpha",
	"blend current alpha-inverse",
	"blend next map alpha",
	"blend next map alpha-inverse"
};

TAG_BLOCK(shader_transparent_chicago_map_block, MAXIMUM_MAPS_PER_SHADER_TRANSPARENT_CHICAGO, sizeof(shader_transparent_chicago_map), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_transparent_chicago_map_flags },
	FIELD_PAD(2),
	FIELD_PAD(40),
	{ _field_enum, "color function#ignored for last map", &shader_transparent_chicago_map_color_function_enum },
	{ _field_enum, "alpha function#ignored for last map", &shader_transparent_chicago_map_color_function_enum },
	FIELD_PAD(36),
	{ _field_real, "map u-scale#0 defaults to 1" },
	{ _field_real, "map v-scale#0 defaults to 1" },
	{ _field_real, "map u-offset" },
	{ _field_real, "map v-offset" },
	FIELD_PAD(8),
	{ _field_tag_reference, "map^", &global_bitmap_reference },
	FIELD_PAD(96),
	FIELD_TERMINATOR
};

/* the field uses those of the generic shader instead */
TAG_FLAGS(shader_transparent_chicago_flags, 3)
{
	"alpha-tested",
	"decal",
	"two-sided"
};

TAG_ENUM(shader_transparent_chicago_first_map_type_enum, NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES)
{
	"2D map",
	"first map is reflection cube map",
	"first map is viewer normal map"
};

TAG_GROUP_FULL(shader_transparent_chicago, SHADER_TRANSPARENT_CHICAGO_DEFINITION_TAG, 1, sizeof(_shader_transparent_chicago), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("chicago shader", ""),
	FIELD_PAD(1),
	{ _field_byte_flags, "flags", &shader_transparent_generic_flags },
	{ _field_enum, "first map type", &shader_transparent_chicago_first_map_type_enum },
	{ _field_enum, "framebuffer blend function", &shader_framebuffer_blend_functions_enum },
	FIELD_PAD(6),
	FIELD_EXPLANATION("lens flares", ""),
	{ _field_real, "lens flare spacing:world units#0 places a single lens flare" },
	{ _field_tag_reference, "lens flare", &global_lens_flare_reference },
	{ _field_block, "extra layers", &shader_transparent_layer_block },
	{ _field_block, "maps", &shader_transparent_chicago_map_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_transparent_water_ripple_block, MAXIMUM_RIPPLES_PER_SHADER_TRANSPARENT_WATER, sizeof(shader_transparent_water_ripple), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_real_fraction, "contribution factor:[0,1]#0 defaults to 1" },
	FIELD_PAD(32),
	{ _field_angle, "animation angle:[0,360]" },
	{ _field_real, "animation velocity" },
	{ _field_real_vector2d, "map offset" },
	{ _field_short_integer, "map repeats#0 defaults to 1" },
	{ _field_short_integer, "map index#index into ripple maps" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_transparent_water_flags, NUMBER_OF_SHADER_TRANSPARENT_WATER_FLAGS)
{
	"base map alpha modulates reflection",
	"base map color modulates background",
	"atmospheric fog",
	"draw before fog"
};

TAG_GROUP_FULL(shader_transparent_water, SHADER_TRANSPARENT_WATER_DEFINITION_TAG, 2, sizeof(_shader_transparent_water), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("water shader", "Base map color modulates the background, while base map alpha modulates reflection brightness. Both of these effects can be independently enables and disabled. Note that if the <base map alpha modulates reflection> flag is not set, then the perpendicular/parallel brightness has no effect (but the perpendicular/parallel tint color DOES has an effect)."),
	{ _field_word_flags, "flags", &shader_transparent_water_flags },
	FIELD_PAD(2),
	FIELD_PAD(32),
	{ _field_tag_reference, "base map#controls reflection brightness and background tint", &global_bitmap_reference },
	FIELD_PAD(16),
	{ _field_real_fraction, "view perpendicular brightness:[0,1]" },
	{ _field_real_rgb_color, "view perpendicular tint color" },
	{ _field_real_fraction, "view parallel brightness:[0,1]#0 defaults to 1" },
	{ _field_real_rgb_color, "view parallel tint color" },
	FIELD_PAD(16),
	{ _field_tag_reference, "reflection map:[0,1]", &global_bitmap_reference },
	FIELD_PAD(16),
	{ _field_angle, "ripple animation angle:[0,360]" },
	{ _field_real, "ripple animation velocity" },
	{ _field_real, "ripple scale#0 defaults to 1" },
	{ _field_tag_reference, "ripple maps", &global_bitmap_reference },
	{ _field_short_integer, "ripple mipmap levels#0 defaults to 1" },
	FIELD_PAD(2),
	{ _field_real_fraction, "ripple mipmap fade factor:[0,1]#flatness of last mipmap" },
	{ _field_real, "ripple mipmap detail bias" },
	FIELD_PAD(64),
	{ _field_block, "ripples", &shader_transparent_water_ripple_block },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_transparent_glass_flags, NUMBER_OF_SHADER_TRANSPARENT_GLASS_FLAGS)
{
	"alpha-tested",
	"decal",
	"two-sided",
	"bump map is specular mask"
};

TAG_ENUM(shader_transparent_glass_reflection_type_enum, NUMBER_OF_SHADER_TRANSPARENT_GLASS_REFLECTION_TYPES)
{
	"bumped cube-map",
	"flat cube-map",
	"dynamic mirror"
};

TAG_GROUP_FULL(shader_transparent_glass, SHADER_TRANSPARENT_GLASS_DEFINITION_TAG, 1, sizeof(_shader_transparent_glass), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("glass shader", ""),
	{ _field_word_flags, "flags", &shader_transparent_glass_flags },
	FIELD_PAD(2),
	FIELD_EXPLANATION("background tint properties", "Background pixels are multiplied by the tint map and constant tint color."),
	FIELD_PAD(40),
	{ _field_real_rgb_color, "background tint color" },
	{ _field_real, "background tint map scale#0 defaults to 1" },
	{ _field_tag_reference, "background tint map", &global_bitmap_reference },
	FIELD_PAD(20),
	FIELD_EXPLANATION("reflection properties", "Reflection maps are multiplied by fresnel terms (glancing angles cause reflections to disappear) and then added to the background. The primary reflection map is textured normally, while the secondary reflection map is magnified."),
	FIELD_PAD(2),
	{ _field_enum, "reflection type", &shader_transparent_glass_reflection_type_enum },
	{ _field_real_fraction, "perpendicular brightness:[0,1]" },
	{ _field_real_rgb_color, "perpendicular tint color" },
	{ _field_real_fraction, "parallel brightness:[0,1]" },
	{ _field_real_rgb_color, "parallel tint color" },
	{ _field_tag_reference, "reflection map", &global_bitmap_reference },
	{ _field_real, "bump map scale" },
	{ _field_tag_reference, "bump map", &global_bitmap_reference },
	FIELD_PAD(128),
	FIELD_EXPLANATION("diffuse properties", "Diffuse lights are accumulated in monochrome and then alpha-blended with diffuse map and diffuse detail map. The color is determined by double-multiplying both maps and multiplying with the accumulated light, the result being alpha-blended into the framebuffer. The opacity is determined by multiplying both map's alpha channels. Since this effect is alpha-blended, it covers up tinting and reflection on pixels with high opacity."),
	FIELD_PAD(4),
	{ _field_real, "diffuse map scale#0 defaults to 1" },
	{ _field_tag_reference, "diffuse map", &global_bitmap_reference },
	{ _field_real, "diffuse detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "diffuse detail map", &global_bitmap_reference },
	FIELD_PAD(28),
	FIELD_EXPLANATION("specular properties", "Specular lights are accumulated in monochrome and then alpha-blended with diffuse map and diffuse detail map. The color is determined by double-multiplying both maps and multiplying with the accumulated light, the result being alpha-blended into the framebuffer. The opacity is determined by multiplying both map's alpha channels. Since this effect is alpha-blended, it covers up tinting, reflection and diffuse texture on pixels with high opacity."),
	FIELD_PAD(4),
	{ _field_real, "specular map scale#0 defaults to 1" },
	{ _field_tag_reference, "specular map", &global_bitmap_reference },
	{ _field_real, "specular detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "specular detail map", &global_bitmap_reference },
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_FLAGS(shader_transparent_meter_flags, NUMBER_OF_SHADER_TRANSPARENT_METER_FLAGS)
{
	"decal",
	"two-sided",
	"flash color is negative",
	"tint mode-2",
	"unfiltered"
};

TAG_GROUP_FULL(shader_transparent_meter, SHADER_TRANSPARENT_METER_DEFINITION_TAG, 1, sizeof(_shader_transparent_meter), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("meter shader", ""),
	{ _field_word_flags, "flags", &shader_transparent_meter_flags },
	FIELD_PAD(2),
	FIELD_PAD(32),
	{ _field_tag_reference, "map", &global_bitmap_reference },
	FIELD_PAD(32),
	FIELD_EXPLANATION("colors", ""),
	{ _field_real_rgb_color, "gradient min color" },
	{ _field_real_rgb_color, "gradient max color" },
	{ _field_real_rgb_color, "background color" },
	{ _field_real_rgb_color, "flash color" },
	{ _field_real_rgb_color, "tint color#modulates framebuffer color unless map alpha is zero" },
	{ _field_real_fraction, "meter transparency:[0,1]#used only when 'tint mode-2' is set" },
	{ _field_real_fraction, "background transparency:[0,1]#used only when 'tint mode-2' is set" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("external function sources", ""),
	{ _field_enum, "meter brightness source#overall meter brightness (default is 1)", &global_object_function_enum },
	{ _field_enum, "flash brightness source#brightness of flash (default is 1)", &global_object_function_enum },
	{ _field_enum, "value source#position of flash leading edge (default is 1)", &global_object_function_enum },
	{ _field_enum, "gradient source#high color leading edge (default is 1)", &global_object_function_enum },
	{ _field_enum, "flash-extension source#position of flash extension leading edge (default is 1)", &global_object_function_enum },
	FIELD_PAD(2),
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(shader_transparent_plasma, SHADER_TRANSPARENT_PLASMA_DEFINITION_TAG, 1, sizeof(_shader_transparent_plasma), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_old_shader)
{
	FIELD_EXPLANATION("plasma shader", ""),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_EXPLANATION("intensity", "Controls how bright the plasma is."),
	{ _field_enum, "intensity source", &global_object_function_enum },
	FIELD_PAD(2),
	{ _field_real, "intensity exponent#0 defaults to 1" },
	FIELD_EXPLANATION("offset", "Controls how far the plasma energy extends from the model geometry."),
	{ _field_enum, "offset source", &global_object_function_enum },
	FIELD_PAD(2),
	{ _field_real, "offset amount:world units" },
	{ _field_real, "offset exponent#0 defaults to 1" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("color", "Controls the tint color and Fresnel brightness effects."),
	{ _field_real_fraction, "perpendicular brightness:[0,1]" },
	{ _field_real_rgb_color, "perpendicular tint color" },
	{ _field_real_fraction, "parallel brightness:[0,1]" },
	{ _field_real_rgb_color, "parallel tint color" },
	{ _field_enum, "tint color source#modulates perpendicular and parallel colors above", &global_object_change_color_enum },
	FIELD_PAD(2),
	FIELD_PAD(32),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(16),
	FIELD_EXPLANATION("primary noise map", ""),
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_real, "primary animation period:seconds" },
	{ _field_real_vector3d, "primary animation direction" },
	{ _field_real, "primary noise map scale" },
	{ _field_tag_reference, "primary noise map", &global_bitmap_reference },
	FIELD_PAD(32),
	FIELD_EXPLANATION("secondary noise map", ""),
	FIELD_PAD(4),
	{ _field_real, "secondary animation period:seconds" },
	{ _field_real_vector3d, "secondary animation direction" },
	{ _field_real, "secondary noise map scale" },
	{ _field_tag_reference, "secondary noise map", &global_bitmap_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static char const *shader_stencilshadow_flags_strings[] =
{
	"alpha-tested",
	"unused",
	"use dynamic cubemap",
	"cinematic env-map attenuation",
	"cinematic env-map properties",
	"no diffuse or specular bloom",
	"fake alpha trick"
};

flags_definition shader_stencilshadow_flags = { NUMBER_OF_SHADER_STENCILSHADOW_FLAGS, shader_stencilshadow_flags_strings };

TAG_BLOCK(shader_stencilshadow_self_illumination_block, NUMBER_OF_SHADER_STENCILSHADOW_SELF_ILLUMINATION_PROPERTIES, sizeof(shader_environment_self_illumination_properties), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &shader_environment_self_illumination_flags },
	FIELD_PAD(2),
	FIELD_PAD(24),
	{ _field_real_rgb_color, "primary on color" },
	{ _field_real_rgb_color, "primary off color" },
	{ _field_enum, "primary animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "primary animation period:seconds#0 defaults to 1" },
	{ _field_real, "primary animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real_rgb_color, "secondary on color" },
	{ _field_real_rgb_color, "secondary off color" },
	{ _field_enum, "secondary animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "secondary animation period:seconds#0 defaults to 1" },
	{ _field_real, "secondary animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real_rgb_color, "plasma on color" },
	{ _field_real_rgb_color, "plasma off color" },
	{ _field_enum, "plasma animation function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "plasma animation period:seconds#0 defaults to 1" },
	{ _field_real, "plasma animation phase:seconds" },
	FIELD_PAD(24),
	{ _field_real, "map scale#0 defaults to 1" },
	{ _field_tag_reference, "map", &global_bitmap_reference },
	{ _field_real_rgb_color, "bloom mask" },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_GROUP(shader_stencilshadow, SHADER_STENCILSHADOW_DEFINITION_TAG, 1, sizeof(_shader_stencilshadow), FLAG(_tag_group_can_be_reloaded_bit), OLD_SHADER_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("stencilshadow shader", ""),
	{ _field_word_flags, "flags", &shader_stencilshadow_flags },
	FIELD_PAD(2),
	FIELD_PAD(96),
	{ _field_tag_reference, "change color map#red channel is primary changecolor mask", &global_bitmap_reference },
	{ _field_word_flags, "bump map flags", &shader_bump_map_flags_definition },
	FIELD_PAD(2),
	{ _field_real_vector2d, "bump map scale#0 defaults to 1" },
	{ _field_tag_reference, "bump map#alpha is alpha-test", &global_bitmap_reference },
	{ _field_tag_reference, "base map#alpha is specular mask", &global_bitmap_reference },
	{ _field_real_vector2d, "detail map scale#0 defaults to 1" },
	{ _field_tag_reference, "detail map#rgb double-multiplies base map rgb", &global_bitmap_reference },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "self-illumination color#modulates self-illumination map" },
	{ _field_tag_reference, "self-illumination map#diffuse self-illumination (alpha is not used)", &global_bitmap_reference },
	FIELD_EXPLANATION("Reflection Properties", 
		"All objects using the stencilshader use bumpy environment mapping\n"
		"\n"
		"The environment map is darkened by the specular mask.\n"
		"The brightness/tint color parameters work like they did for the\n"
		"Halo1 model shader, except now they be bumped."),
	{ _field_tag_reference, "environment map#environment map (alpha is not used)", &global_bitmap_reference },
	{ _field_real, "perpendicular brightness:[0,1]" },
	{ _field_real_rgb_color, "perpendicular tint color" },
	{ _field_real, "parallel brightness:[0,1]" },
	{ _field_real_rgb_color, "parallel tint color" },
	FIELD_EXPLANATION("Specular Properties", 
		"These values are just like the environment-map \"Reflection Properties\" above.\n"
		"\n"
		"If you want specular to use the same values as the environment map, leave all\n"
		"of these values zero. (If you really want zero specular reflection, just set\n"
		"the colors to white and the brightness to zero.)"),
	{ _field_real, "perpendicular brightness:[0,1]" },
	{ _field_real_rgb_color, "perpendicular tint color" },
	{ _field_real, "parallel brightness:[0,1]" },
	{ _field_real_rgb_color, "parallel tint color" },
	{ _field_enum, "gloss", &shader_environment_gloss_enum },
	{ _field_enum, "fresnel", &shader_environment_fresnel_enum },
	FIELD_EXPLANATION("New Self Illumination Properties", 
		"These are the same self-illumination properties that existed in the halo1 environment shader,\n"
		"and should behave the same way.  Talk to Cuban if you have any issues."),
	{ _field_block, "self illumination properties", &shader_stencilshadow_self_illumination_block },
	{ _field_real, "diffuse bloom response" },
	{ _field_real, "specular bloom response" },
	{ _field_tag_reference, "new shader", &shader_environment_new_shader_reference },
	{ _field_tag_reference, "new shader template", &shader_environment_new_shader_template_reference },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

/* shader_effect global_shader_effect_additive at 7d3a60 */

/* shader_effect global_shader_effect_alpha_blended at 7d3b18 */

#endif

shader_effect global_shader_effect_additive =
{
	{
		{ 0 },
		{ 0 },
		_shader_type_effect,
		0
	},
	{
		0,
		_shader_framebuffer_blend_function_add,
		_shader_framebuffer_fade_mode_none,
		0,
		{ 0 },
		{ BITMAP_GROUP_TAG, "", 0, NONE }
	}
};

shader_effect global_shader_effect_alpha_blended =
{
	{
		{ 0 },
		{ 0 },
		_shader_type_effect,
		0
	},
	{
		0,
		_shader_framebuffer_blend_function_alpha_blend,
		_shader_framebuffer_fade_mode_none,
		0,
		{ 0 },
		{ BITMAP_GROUP_TAG, "", 0, NONE }
	}
};

/* ---------- code */

#ifdef TAG_BUILD

static void shader_screen_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_effect_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_decal_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_model_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_transparent_water_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_transparent_glass_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_transparent_meter_postprocess(shader *base_shader, bool for_editing)
{
}

static void shader_transparent_plasma_postprocess(shader *base_shader, bool for_editing)
{
}

#endif

#ifdef DEBUG
shader *shader_get_and_verify_type(shader const *shader, short shader_type)
{
	match_assert(THIS_FILE, 2447, shader);
	match_assert(THIS_FILE, 2448, shader->base.type==shader_type);

	return (struct shader *)shader;
}
#endif

#ifdef TAG_BUILD

/* ---------- private code */

static bool shader_postprocess(long shader_index, bool for_editing)
{
	bool success = true;
	shader *shader = (struct shader *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index);
	unsigned long group_tag;

	shader_name = tag_get_name(shader_index);
	shader->base.type = NONE;
	group_tag = tag_get_group_tag(shader_index);

	for (short shader_type = 0; shader_type < NUMBER_OF_SHADER_TYPES; shader_type++)
	{
		if (group_tag == shader_group_tags[shader_type])
		{
			shader->base.type = shader_type;
			break;
		}
	}

	switch (shader->base.type)
	{
	case _shader_type_screen:
		shader_screen_postprocess(shader, for_editing);
		break;
	case _shader_type_effect:
		shader_effect_postprocess(shader, for_editing);
		break;
	case _shader_type_decal:
		shader_decal_postprocess(shader, for_editing);
		break;
	case _shader_type_model:
		shader_model_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_water:
		shader_transparent_water_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_glass:
		shader_transparent_glass_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_meter:
		shader_transparent_meter_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_plasma:
		shader_transparent_plasma_postprocess(shader, for_editing);
		break;
	case _shader_type_environment:
		shader_environment_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_generic:
		shader_transparent_generic_postprocess(shader, for_editing);
		break;
	case _shader_type_transparent_chicago:
		shader_transparent_chicago_postprocess(shader, for_editing);
		break;
	case _shader_type_stencilshadow:
		shader_stencilshadow_postprocess(shader, for_editing);
		break;
	default:
		error(_error_silent, "### ERROR unsupported shader type");
		success = false;
		break;
	}

	return success;
}

static void shader_environment_postprocess(shader *base_shader, bool for_editing)
{
	shader_environment *environment_shader = (shader_environment *)shader_get_and_verify_type(base_shader, _shader_type_environment);

	if (!for_editing)
	{
		if (environment_shader->environment.diffuse.primary_detail_map_scale == 0.0f)
		{
			environment_shader->environment.diffuse.primary_detail_map_scale = 1.0f;
		}

		if (environment_shader->environment.diffuse.secondary_detail_map_scale == 0.0f)
		{
			environment_shader->environment.diffuse.secondary_detail_map_scale = 1.0f;
		}

		if (environment_shader->environment.diffuse.micro_detail_map_scale == 0.0f)
		{
			environment_shader->environment.diffuse.micro_detail_map_scale = 1.0f;
		}

		if (environment_shader->environment.diffuse.material_color.red == 0.0f && environment_shader->environment.diffuse.material_color.green == 0.0f && environment_shader->environment.diffuse.material_color.blue == 0.0f)
		{
			environment_shader->environment.diffuse.material_color = *global_real_rgb_white;
		}

		if (environment_shader->environment.diffuse.bump_map_scale == 0.0f)
		{
			environment_shader->environment.diffuse.bump_map_scale = 1.0f;
		}

		if (environment_shader->environment.self_illumination.map_scale == 0.0f)
		{
			environment_shader->environment.self_illumination.map_scale = 1.0f;
		}

		if (environment_shader->environment.self_illumination.primary_animation_period == 0.0f)
		{
			environment_shader->environment.self_illumination.primary_animation_period = 1.0f;
		}

		if (environment_shader->environment.self_illumination.secondary_animation_period == 0.0f)
		{
			environment_shader->environment.self_illumination.secondary_animation_period = 1.0f;
		}

		if (environment_shader->environment.self_illumination.plasma_animation_period == 0.0f)
		{
			environment_shader->environment.self_illumination.plasma_animation_period = 1.0f;
		}

		if (environment_shader->environment.diffuse.u_animation_scale == 0.0f)
		{
			environment_shader->environment.diffuse.u_animation_scale = 1.0f;
		}

		if (environment_shader->environment.diffuse.u_animation_period == 0.0f)
		{
			environment_shader->environment.diffuse.u_animation_period = 1.0f;
		}

		if (environment_shader->environment.diffuse.v_animation_scale == 0.0f)
		{
			environment_shader->environment.diffuse.v_animation_scale = 1.0f;
		}

		if (environment_shader->environment.diffuse.v_animation_period == 0.0f)
		{
			environment_shader->environment.diffuse.v_animation_period = 1.0f;
		}

		environment_shader->environment.reflection.view_parallel_brightness = PIN(environment_shader->environment.reflection.view_parallel_brightness, 0.0f, 1.0f);
		environment_shader->environment.reflection.view_perpendicular_brightness = PIN(environment_shader->environment.reflection.view_perpendicular_brightness, 0.0f, 1.0f);

		if (environment_shader->environment.specular.bloom_diffuse == 0.0f && environment_shader->environment.specular.bloom_specular == 0.0f)
		{
			environment_shader->environment.specular.bloom_diffuse = 1.0f;

			if (environment_shader->environment.specular.brightness > 0.0f)
			{
				environment_shader->environment.specular.bloom_specular = 1.0f;
			}
		}
	}

	set_real_vector2d(&environment_shader->environment.diffuse.runtime_bump_map_scale, environment_shader->environment.diffuse.bump_map_scale, environment_shader->environment.diffuse.bump_map_scale);

	if (TEST_FLAG(environment_shader->environment.diffuse.flags, _shader_environment_diffuse_rescale_bump_map_bit) && environment_shader->environment.diffuse.bump_map.index != NONE && environment_shader->environment.diffuse.base_map.index != NONE)
	{
		bitmap_group const *bump_group = bitmap_group_get(environment_shader->environment.diffuse.bump_map.index);
		bitmap_group const *base_group = bitmap_group_get(environment_shader->environment.diffuse.base_map.index);

		if (bump_group && bump_group->bitmaps.count > 0 && base_group && base_group->bitmaps.count > 0)
		{
			bitmap_data const *bump_map = TAG_BLOCK_GET_ELEMENT(&bump_group->bitmaps, 0, bitmap_data);
			bitmap_data const *base_map = TAG_BLOCK_GET_ELEMENT(&bump_group->bitmaps, 0, bitmap_data);

			environment_shader->environment.diffuse.runtime_bump_map_scale.i *= (real)bump_map->width / (real)base_map->width;
			environment_shader->environment.diffuse.runtime_bump_map_scale.j *= (real)bump_map->height / (real)base_map->height;
		}
	}
}

static void shader_transparent_generic_postprocess(shader *base_shader, bool for_editing)
{
	_shader_transparent_generic *generic = &((shader_transparent_generic *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;

	if (!for_editing)
	{
		short stage_index;
		short map_index;

		for (stage_index = 0; stage_index < generic->stages.count; stage_index++)
		{
			shader_transparent_generic_stage *stage = TAG_BLOCK_GET_ELEMENT(&generic->stages, stage_index, shader_transparent_generic_stage);

			if (stage->constant_color0_animation_period == 0.0f)
			{
				stage->constant_color0_animation_period = 1.0f;
			}
		}

		for (map_index = 0; map_index < generic->maps.count; map_index++)
		{
			shader_transparent_generic_map *map = TAG_BLOCK_GET_ELEMENT(&generic->maps, map_index, shader_transparent_generic_map);

			map->cinematic_layer = PIN(map->cinematic_layer, 0, 31);

			if (map->scale.i == 0.0f)
			{
				map->scale.i = map->scale.j;
			}

			if (map->scale.j == 0.0f)
			{
				map->scale.j = map->scale.i;
			}

			if (map->scale.i == 0.0f && map->scale.j == 0.0f)
			{
				map->scale.i = map->scale.j = 1.0f;
			}
		}
	}
}

static void shader_transparent_chicago_postprocess(shader *base_shader, bool for_editing)
{
	_shader_transparent_chicago *chicago = &((shader_transparent_chicago *)shader_get_and_verify_type(base_shader, _shader_type_transparent_chicago))->chicago;

	if (!for_editing)
	{
		for (short map_index = 0; map_index < chicago->maps.count; map_index++)
		{
			shader_transparent_chicago_map *map = TAG_BLOCK_GET_ELEMENT(&chicago->maps, map_index, shader_transparent_chicago_map);

			if (map->scale.i == 0.0f)
			{
				map->scale.i = map->scale.j;
			}

			if (map->scale.j == 0.0f)
			{
				map->scale.j = map->scale.i;
			}

			if (map->scale.i == 0.0f && map->scale.j == 0.0f)
			{
				map->scale.i = map->scale.j = 1.0f;
			}
		}
	}
}

static void shader_stencilshadow_postprocess(shader *base_shader, bool for_editing)
{
	shader_stencilshadow *stencilshadow_shader = (shader_stencilshadow *)shader_get_and_verify_type(base_shader, _shader_type_stencilshadow);

	if (!for_editing)
	{
		if (stencilshadow_shader->stencilshadow.bump_map_scale.i == 0.0f)
		{
			stencilshadow_shader->stencilshadow.bump_map_scale.i = 1.0f;
		}

		if (stencilshadow_shader->stencilshadow.bump_map_scale.j == 0.0f)
		{
			stencilshadow_shader->stencilshadow.bump_map_scale.j = stencilshadow_shader->stencilshadow.bump_map_scale.i;
		}

		if (stencilshadow_shader->stencilshadow.detail_map_scale.i == 0.0f)
		{
			stencilshadow_shader->stencilshadow.detail_map_scale.i = 1.0f;
		}

		if (stencilshadow_shader->stencilshadow.detail_map_scale.j == 0.0f)
		{
			stencilshadow_shader->stencilshadow.detail_map_scale.j = stencilshadow_shader->stencilshadow.detail_map_scale.i;
		}

		if (stencilshadow_shader->stencilshadow.specular_view_perpendicular_color.red == 0.0f && stencilshadow_shader->stencilshadow.specular_view_perpendicular_color.green == 0.0f && stencilshadow_shader->stencilshadow.specular_view_perpendicular_color.blue == 0.0f && stencilshadow_shader->stencilshadow.specular_view_perpendicular_brightness == 0.0f &&
			stencilshadow_shader->stencilshadow.specular_view_parallel_color.red == 0.0f && stencilshadow_shader->stencilshadow.specular_view_parallel_color.green == 0.0f && stencilshadow_shader->stencilshadow.specular_view_parallel_color.blue == 0.0f && stencilshadow_shader->stencilshadow.specular_view_parallel_brightness == 0.0f)
		{
			if (stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_color.red == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_color.green == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_color.blue == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_brightness == 0.0f &&
				stencilshadow_shader->stencilshadow.environment_map_view_parallel_color.red == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_parallel_color.green == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_parallel_color.blue == 0.0f && stencilshadow_shader->stencilshadow.environment_map_view_parallel_brightness == 0.0f)
			{
				stencilshadow_shader->stencilshadow.specular_view_perpendicular_color = *global_real_rgb_white;
				stencilshadow_shader->stencilshadow.specular_view_perpendicular_brightness = 1.0f;
				stencilshadow_shader->stencilshadow.specular_view_parallel_color = *global_real_rgb_white;
				stencilshadow_shader->stencilshadow.specular_view_parallel_brightness = 1.0f;
			}
			else
			{
				stencilshadow_shader->stencilshadow.specular_view_perpendicular_color = stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_color;
				stencilshadow_shader->stencilshadow.specular_view_perpendicular_brightness = stencilshadow_shader->stencilshadow.environment_map_view_perpendicular_brightness;
				stencilshadow_shader->stencilshadow.specular_view_parallel_color = stencilshadow_shader->stencilshadow.environment_map_view_parallel_color;
				stencilshadow_shader->stencilshadow.specular_view_parallel_brightness = stencilshadow_shader->stencilshadow.environment_map_view_parallel_brightness;
			}
		}

		if (stencilshadow_shader->stencilshadow.self_illuminations.count)
		{
			shader_environment_self_illumination_properties *self_illumination = TAG_BLOCK_GET_ELEMENT(&stencilshadow_shader->stencilshadow.self_illuminations, 0, shader_environment_self_illumination_properties);

			if (self_illumination->map_scale == 0.0f)
			{
				self_illumination->map_scale = 1.0f;
			}

			if (self_illumination->primary_animation_period == 0.0f)
			{
				self_illumination->primary_animation_period = 1.0f;
			}

			if (self_illumination->secondary_animation_period == 0.0f)
			{
				self_illumination->secondary_animation_period = 1.0f;
			}

			if (self_illumination->plasma_animation_period == 0.0f)
			{
				self_illumination->plasma_animation_period = 1.0f;
			}

			if (stencilshadow_shader->stencilshadow.self_illuminations.count)
			{
				shader_environment_self_illumination_properties *self_illumination = TAG_BLOCK_GET_ELEMENT(&stencilshadow_shader->stencilshadow.self_illuminations, 0, shader_environment_self_illumination_properties);

				if (self_illumination->map_scale == 0.0f)
				{
					self_illumination->map_scale = 1.0f;
				}

				if (self_illumination->primary_animation_period == 0.0f)
				{
					self_illumination->primary_animation_period = 1.0f;
				}

				if (self_illumination->secondary_animation_period == 0.0f)
				{
					self_illumination->secondary_animation_period = 1.0f;
				}

				if (self_illumination->plasma_animation_period == 0.0f)
				{
					self_illumination->plasma_animation_period = 1.0f;
				}
			}
		}

		if (stencilshadow_shader->stencilshadow.bloom_diffuse == 0.0f && stencilshadow_shader->stencilshadow.bloom_specular == 0.0f)
		{
			stencilshadow_shader->stencilshadow.bloom_diffuse = 1.0f;

			if (stencilshadow_shader->stencilshadow.specular_view_perpendicular_brightness > 0.0f || stencilshadow_shader->stencilshadow.specular_view_parallel_brightness > 0.0f)
			{
				stencilshadow_shader->stencilshadow.bloom_specular = 1.0f;
			}
		}
	}
}

#endif
