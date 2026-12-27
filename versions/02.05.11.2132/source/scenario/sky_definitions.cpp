/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/sky_definitions.h"

/* ---------- prototypes */

static bool sky_postprocess(long tag_index, sky *sky, bool for_editing);

/* ---------- globals */

static TAG_REFERENCE_DEFINITION(sky_render_model_reference, RENDER_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

static TAG_REFERENCE_DEFINITION(sky_fog_reference, PLANAR_FOG_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(sky_cubemap_reference, BITMAP_GROUP_TAG);

TAG_BLOCK(sky_shader_function_block, MAXIMUM_SHADER_FUNCTIONS_PER_SKY, sizeof(sky_shader_function), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_string, "global function name^#the global function that controls this shader value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_animation_block, MAXIMUM_ANIMATIONS_PER_SKY, sizeof(sky_animation), NULL, NULL, NULL)
{
	{ _field_short_integer, "animation index#the index of the animation in the animation graph" },
	FIELD_PAD(2),
	{ _field_real, "period:seconds" },
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_BLOCK(sky_cubemap_block, MAXIMUM_CUBEMAPS_PER_SKY, sizeof(sky_cube_map), NULL, NULL, NULL)
{
	{ _field_tag_reference, "cubemap reference", &sky_cubemap_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(sky_light_flags_definition, NUMBER_OF_SKY_RADIOSITY_LIGHT_FLAGS)
{
	"affects exteriors",
	"affects interiors",
	"direct illumination in lightmaps",
	"indirect illumination in lightmaps"
};

TAG_BLOCK(sky_light_block, MAXIMUM_LIGHTS_PER_SKY, sizeof(sky_light), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("LENS FLARE", ""),
	{ _field_tag_reference, "lens flare", &sky_lens_flare_reference },
	{ _field_string, "lens flare marker name#the lens flare for this light will be attached to the specified marker in the model" },
	FIELD_PAD(28),
	FIELD_EXPLANATION("RADIOSITY", "these parameters control how the light illuminates the world."),
	{ _field_long_flags, "flags", &sky_light_flags_definition },
	{ _field_real_rgb_color, "color#light color" },
	{ _field_real, "power#light power from 0 to infinity" },
	{ _field_real, "test distance#the length of the ray for shadow testing." },
	FIELD_PAD(4),
	{ _field_real_euler_angles2d, "direction#direction toward the light source in the sky." },
	{ _field_angle, "diameter#angular diameter of the light source in the sky." },
	FIELD_TERMINATOR
};

TAG_FLAGS(sky_flags_definition, NUMBER_OF_SKY_FLAGS)
{
	"fixed in worldspace",
	"depreciated",
	"sky casts light from below",
	"disable sky in lightmaps"
};

TAG_GROUP_FULL(sky, SKY_DEFINITION_TAG, 1, sizeof(sky), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, sky_postprocess, NULL, NULL, NULL)
{
	{ _field_tag_reference, "render model", &sky_render_model_reference },
	{ _field_tag_reference, "animation_graph", &sky_animation_graph_reference },
	{ _field_long_flags, "flags", &sky_flags_definition },
	{ _field_real, "model scale#multiplier to scale the model's geometry up or down by (zero defaults to 'standard', 0.03)" },
	{ _field_real, "movement scale#how much the sky moves to remain centered on the player (zero defaults to 1.0, which means no parallax)" },
	{ _field_block, "cubemap", &sky_cubemap_block },
	{ _field_real_rgb_color, "indoor ambient color#the indoor ambient light color" },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "outdoor ambient color#the indoor ambient light color" },
	FIELD_PAD(4),
	{ _field_real_rgb_color, "outdoor fog color" },
	FIELD_PAD(8),
	{ _field_real_fraction, "outdoor fog maximum density:[0,1]#density at opaque distance - 0 defaults to 1" },
	{ _field_real, "outdoor fog start distance:world units#below this distance there is no fog" },
	{ _field_real, "outdoor fog opaque distance:world units#beyond this distance surfaces are completely fogged" },
	{ _field_real_rgb_color, "indoor fog color" },
	FIELD_PAD(8),
	{ _field_real_fraction, "indoor fog maximum density:[0,1]#density at opaque distance - 0 defaults to 1" },
	{ _field_real, "indoor fog start distance:world units#below this distance there is no fog" },
	{ _field_real, "indoor fog opaque distance:world units#beyond this distance surfaces are completely fogged" },
	{ _field_tag_reference, "indoor fog screen#used for FOG SCREEN only; not used for planar fog", &sky_fog_reference },
	FIELD_PAD(4),
	{ _field_block, "shader functions", &sky_shader_function_block },
	{ _field_block, "animations", &sky_animation_block },
	{ _field_block, "lights", &sky_light_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool sky_postprocess(long tag_index, sky *sky, bool for_editing)
{
	if (!for_editing)
	{
		if (sky->outdoor_fog.maximum_density == 0.f)
		{
			sky->outdoor_fog.maximum_density = 1.f;
		}

		if (sky->indoor_fog.maximum_density == 0.f)
		{
			sky->indoor_fog.maximum_density = 1.f;
		}

		if (TEST_FLAG(sky->flags, _sky_fixed_in_worldspace_bit))
		{
			sky->movement_scale = 0.f;
			sky->model_scale = 1.f;
		}
		else
		{
			if (sky->movement_scale == 0.f)
			{
				sky->movement_scale = 1.f;
			}

			if (sky->model_scale == 0.f)
			{
				sky->model_scale = 0.03f;
			}
		}
	}

	return true;
}
