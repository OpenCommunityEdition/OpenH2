/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "cseries/cseries.h"
#include "scenario/fog_definitions.h"
#include "sound/sound_definitions.h"

/* ---------- prototypes */

static byte fog_postprocess(long tag_index, fog_definition *fog, byte for_editing);

/* ---------- globals */

static TAG_REFERENCE_DEFINITION(fog_wind_reference, 'wind');
static TAG_REFERENCE_DEFINITION(fog_sound_environment_reference, 'snde');

TAG_FLAGS(fog_flags_definition, NUMBER_OF_FOG_DEFINITION_FLAGS)
{
	"is water",
	"atmosphere dominant",
	"fog screen only"
};

TAG_FLAGS(fog_screen_flags_definition, NUMBER_OF_FOG_SCREEN_FLAGS)
{
	"no environment multipass",
	"no model multipass",
	"no texture-based falloff"
};

TAG_GROUP_FULL(fog, PLANAR_FOG_DEFINITION_TAG, 1, sizeof(fog_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, fog_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("FLAGS", "Setting <atmosphere dominant> prevents polygon popping when the atmospheric fog maximum density (in the sky tag) is 1 and the atmospheric fog opaque distance is less than the diameter of the map. However, this flag will cause artifacts when the camera goes below the fog plane - so it should only be used when the fog plane is close to the ground."),
	{ _field_long_flags, "flags", &fog_flags_definition },
	FIELD_PAD(4),
	FIELD_PAD(76),
	FIELD_EXPLANATION("DENSITY", ""),
	FIELD_PAD(4),
	{ _field_real_fraction, "maximum density:[0,1]#planar fog density is clamped to this value" },
	FIELD_PAD(4),
	{ _field_real, "opaque distance:world units#the fog becomes opaque at this distance from the viewer" },
	FIELD_PAD(4),
	{ _field_real, "opaque depth:world units#the fog becomes opaque at this distance from its surface" },
	FIELD_PAD(8),
	{ _field_real, "distance to water plane:world units#the fog becomes water at this distance from its surface" },
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_real_rgb_color, "color" },
	FIELD_EXPLANATION("SCREEN LAYERS", ""),
	{ _field_word_flags, "flags", &fog_screen_flags_definition },
	{ _field_short_integer, "layer count:[0,4]#0 layers disables the effect" },
	{ _field_real_bounds, "distance gradient:world units" },
	{ _field_real_fraction_bounds, "density gradient:[0,1]" },
	{ _field_real, "start distance from fog plane:world units#do NOT set this to the same value as maximum_depth" },
	FIELD_PAD(4),
	{ _field_rgb_color, "color#0 defaults to planar fog color" },
	{ _field_real_fraction, "rotation multiplier:[0,1]" },
	{ _field_real_fraction, "strafing multiplier:[0,1]" },
	{ _field_real_fraction, "zoom multiplier:[0,1]" },
	FIELD_PAD(8),
	{ _field_real, "map scale#0 defaults to 1" },
	{ _field_tag_reference, "map", &global_bitmap_reference },
	FIELD_EXPLANATION("SCREEN LAYER ANIMATION", ""),
	{ _field_real, "animation period:seconds" },
	FIELD_PAD(4),
	{ _field_real_bounds, "wind velocity:world units per second" },
	{ _field_real_bounds, "wind period:seconds#0 defaults to 1" },
	{ _field_real_fraction, "wind acceleration weight:[0,1]" },
	{ _field_real_fraction, "wind perpendicular weight:[0,1]" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("SOUND", ""),
	{ _field_tag_reference, "background sound", &global_looping_sound_reference },
	{ _field_tag_reference, "sound environment", &fog_sound_environment_reference },
	FIELD_PAD(120),
	FIELD_TERMINATOR
};

/* ---------- code */

static byte fog_postprocess(long tag_index, fog_definition *fog, byte for_editing)
{
	if (!for_editing)
	{
		if (fog->screen.layer_count <= 0)
		{
			fog->screen.layer_count = 0;
		}

		if (fog->screen.layer_count >= MAXIMUM_FOG_SCREEN_LAYERS)
		{
			fog->screen.layer_count = MAXIMUM_FOG_SCREEN_LAYERS;
		}

		if (fog->screen.wind_period_lower_bound == 0.f)
		{
			fog->screen.wind_period_lower_bound = 1.f;
		}

		if (fog->screen.wind_period_upper_bound == 0.f)
		{
			fog->screen.wind_period_upper_bound = 1.f;
		}
	}

	return true;
}
