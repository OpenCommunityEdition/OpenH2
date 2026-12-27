/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/sky_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_LIGHTS_PER_SKY = 8,
	MAXIMUM_SHADER_FUNCTIONS_PER_SKY = 8,
	MAXIMUM_ANIMATIONS_PER_SKY = 8
};

/* ---------- types */

struct s_sky_patchy_fog
{
	real_rgb_color color;
	byte unused0[12];
	real density_lower_bound;
	real density_upper_bound;
	real distance_lower_bound;
	real distance_upper_bound;
	byte unused1[32];
	tag_reference patchy_fog;
};

/* ---------- definitions of other files */

extern tag_reference_definition global_animation_graph_reference;
extern bool g_cache_file_build_in_progress;

/* ---------- prototypes */

static bool sky_cubemap_postprocess(long tag_index, void *element, bool for_editing);
static bool sky_postprocess(long tag_index, s_sky_definition *sky, bool for_editing);

/* ---------- globals */

static TAG_REFERENCE_DEFINITION(sky_render_model_reference, RENDER_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_patchy_fog_patchy_fog_reference, PATCHY_FOG_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_light_lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_cubemap_reference, BITMAP_GROUP_TAG);

TAG_BLOCK(sky_atmospheric_fog_block, 1, sizeof(s_sky_atmospheric_fog), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	{ _field_real_fraction, "maximum density:[0,1]#fog density is clamped to this value" },
	{ _field_real, "start distance:world units#before this distance there is no fog" },
	{ _field_real, "opaque distance:world units#the fog becomes opaque (maximum density) at this distance from the viewer" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_fog_block, 1, sizeof(s_sky_fog), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	{ _field_real_fraction, "density:[0,1]#fog density is clamped to this value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_patchy_fog_block, 1, sizeof(s_sky_patchy_fog), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	FIELD_PAD(12),
	{ _field_real_fraction_bounds, "density:[0,1]" },
	{ _field_real_bounds, "distance:world units" },
	FIELD_PAD(32),
	{ _field_tag_reference, "patchy fog", &sky_patchy_fog_patchy_fog_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_light_fog_block, 1, sizeof(s_sky_light_fog), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	{ _field_real_fraction, "maximum density:[0,1]#fog density is clamped to this value" },
	{ _field_real, "start distance:world units#before this distance there is no fog" },
	{ _field_real, "opaque distance:world units#the fog becomes opaque (maximum density) at this distance from the viewer" },
	FIELD_EXPLANATION("FOG INFLUENCES", ""),
	{ _field_angle_bounds, "cone:degrees" },
	{ _field_real_fraction, "atmospheric fog influence:[0,1]" },
	{ _field_real_fraction, "secondary fog influence:[0,1]" },
	{ _field_real_fraction, "sky fog influence:[0,1]" },
	FIELD_TERMINATOR
};

TAG_FLAGS(sky_radiosity_light_flags, 4)
{
	"affects exteriors",
	"affects interiors",
	"direct illumination in lightmaps",
	"indirect illumination in lightmaps"
};

TAG_BLOCK(sky_radiosity_light_block, 1, sizeof(s_sky_radiosity_light), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &sky_radiosity_light_flags },
	{ _field_real_rgb_color, "color#light color" },
	{ _field_real, "power:[0,+inf]#light power from 0 to infinity" },
	{ _field_real, "test distance:world units#the length of the ray for shadow testing" },
	FIELD_PAD(12),
	{ _field_angle, "diameter:degrees#angular diameter of the light source in the sky" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_light_block, MAXIMUM_LIGHTS_PER_SKY, sizeof(s_sky_light), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "direction vector" },
	{ _field_real_euler_angles2d, "direction" },
	{ _field_tag_reference, "lens flare", &sky_light_lens_flare_reference },
	{ _field_block, "fog", &sky_light_fog_block },
	{ _field_block, "fog opposite", &sky_light_fog_block },
	{ _field_block, "radiosity", &sky_radiosity_light_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_shader_function_block, MAXIMUM_SHADER_FUNCTIONS_PER_SKY, sizeof(s_sky_shader_function), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string, "global function name^#the global function that controls this shader value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_animation_block, MAXIMUM_ANIMATIONS_PER_SKY, sizeof(s_sky_animation), NULL, NULL, NULL)
{
	{ _field_short_integer, "animation index#the index of the animation in the animation graph" },
	FIELD_PAD(2),
	{ _field_real, "period:seconds" },
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_cubemap_block, 1, sizeof(s_sky_cubemap), sky_cubemap_postprocess, NULL, NULL)
{
	{ _field_tag_reference, "cubemap reference", &sky_cubemap_reference },
	{ _field_real, "power scale#0 defaults to 1" },
	FIELD_TERMINATOR
};

TAG_FLAGS(sky_flags, 6)
{
	"fixed in worldspace",
	"depreciated",
	"sky casts light from below",
	"disable sky in lightmaps",
	"fog only affects containing clusters",
	"use clear color"
};

TAG_GROUP_FULL(sky, SKY_DEFINITION_TAG, 1, sizeof(s_sky_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, sky_postprocess, NULL, NULL, NULL)
{
	{ _field_tag_reference, "render model", &sky_render_model_reference },
	{ _field_tag_reference, "animation graph", &global_animation_graph_reference },
	{ _field_long_flags, "flags", &sky_flags },
	{ _field_real, "render model scale#multiplier to scale the model's geometry up or down by (zero defaults to 'standard', 0.03)" },
	{ _field_real, "movement scale#how much the sky moves to remain centered on the player (zero defaults to 1.0, which means no parallax)" },
	{ _field_block, "cubemap", &sky_cubemap_block },
	FIELD_EXPLANATION("AMBIENT LIGHT", ""),
	{ _field_real_rgb_color, "indoor ambient color#the indoor ambient light color" },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "outdoor ambient color#the indoor ambient light color" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("FOG", ""),
	{ _field_real, "fog spread distance:world units#how far fog spreads into adjacent clusters" },
	{ _field_block, "atmospheric fog", &sky_atmospheric_fog_block },
	{ _field_block, "secondary fog", &sky_atmospheric_fog_block },
	{ _field_block, "sky fog", &sky_fog_block },
	{ _field_block, "patchy fog", &sky_patchy_fog_block },
	FIELD_EXPLANATION("BLOOM OVERRIDE", ""),
	{ _field_real_fraction, "amount:[0,1]" },
	{ _field_real_fraction, "threshold:[0,1]" },
	{ _field_real_fraction, "brightness:[0,1]" },
	{ _field_real, "gamma power" },
	{ _field_block, "lights", &sky_light_block },
	FIELD_EXPLANATION("ROTATION", ""),
	{ _field_angle, "global sky rotation" },
	{ _field_block, "shader functions", &sky_shader_function_block },
	{ _field_block, "animations", &sky_animation_block },
	FIELD_PAD(12),
	{ _field_real_rgb_color, "clear color" },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool sky_cubemap_postprocess(long tag_index, void *element, bool for_editing)
{
	if (g_cache_file_build_in_progress)
	{
		s_sky_cubemap *cubemap = (s_sky_cubemap *)element;

		tag_reference_set(&cubemap->bitmap, BITMAP_GROUP_TAG, "");
	}

	return true;
}

static bool sky_postprocess(long tag_index, s_sky_definition *sky, bool for_editing)
{
	if (!for_editing)
	{
		if (TEST_BIT(sky->flags, _sky_fixed_in_worldspace_bit))
		{
			sky->movement_scale = 0.0f;
			sky->render_model_scale = 1.0f;
		}
		else
		{
			if (sky->movement_scale == 0.0f)
			{
				sky->movement_scale = 1.0f;
			}

			if (sky->render_model_scale == 0.0f)
			{
				sky->render_model_scale = 0.03f;
			}
		}
	}

	return true;
}
