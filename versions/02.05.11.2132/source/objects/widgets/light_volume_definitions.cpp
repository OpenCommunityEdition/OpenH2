/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "objects/object_definitions.h"
#include "objects/widgets/light_volume_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool light_volume_postprocess(long tag_index, light_volume_definition *definition, bool for_runtime);

/* ---------- globals */

TAG_BLOCK(light_volume_frame_block, MAXIMUM_FRAMES_PER_LIGHT_VOLUME, sizeof(light_volume_frame), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_real, "offset from marker:world units" },
	{ _field_real, "offset exponent#0 defaults to 1; >1 compresses light near marker, <1 compresses light near far end" },
	{ _field_real, "length:world units#0 causes light volume not to render" },
	FIELD_PAD(32),
	{ _field_real, "radius hither:world units#radius near the marker" },
	{ _field_real, "radius yon:world units#radius at far end of light volume" },
	{ _field_real, "radius exponent#0 defaults to 1; >1 values are more teardrop-shaped, <1 values are more pill-shaped" },
	FIELD_PAD(32),
	{ _field_real_argb_color, "tint color hither#tint color near the marker (alpha is brightness)" },
	{ _field_real_argb_color, "tint color yon#tint color at far end of light volume (alpha is brightness)" },
	{ _field_real, "tint color exponent#0 defaults to 1; affects tint color only, not brightness" },
	{ _field_real, "brightness exponent#0 defaults to 1" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_FLAGS(light_volume_flags, NUMBER_OF_LIGHT_VOLUME_FLAGS)
{
	"interpolate color in hsv",
	"...more colors"
};

TAG_GROUP_FULL(light_volume, LIGHT_VOLUME_DEFINITION_TAG, 1, sizeof(light_volume_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, light_volume_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("light volume", "Draws a sequence of glow bitmaps along a line. Can be used for contrail-type effects as well as volumetric lights."),
	{ _field_string, "attachment marker#the marker name that the light volume should be attached to" },
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &light_volume_flags },
	FIELD_PAD(16),
	FIELD_EXPLANATION("brightness scale", "Fades the effect in and out with distance, viewer angle, and external source."),
	{ _field_real, "near fade distance:world units#distance at which light volume is full brightness" },
	{ _field_real, "far fade distance:world units#distance at which light volume is zero brightness" },
	{ _field_real_fraction, "perpendicular brightness scale:[0,1]#brightness scale when viewed at a 90-degree angle" },
	{ _field_real_fraction, "parallel brightness scale:[0,1]#brightness scale when viewed directly" },
	{ _field_enum, "brightness scale source#scales brightness based on external value", &global_object_function_enum },
	FIELD_PAD(2),
	FIELD_PAD(20),
	FIELD_EXPLANATION("bitmaps", "Bitmap tag used to draw the light volume, repeated <count> times. Default is 'tags\\rasterizer_textures\\glow'. Note that sprite plates are not valid for light volumes."),
	{ _field_tag_reference, "map#NOT A SPRITE PLATE", &global_bitmap_reference },
	{ _field_short_integer, "sequence index" },
	{ _field_short_integer, "count#number of bitmaps to draw (0 causes light volume not to render)" },
	FIELD_PAD(72),
	FIELD_EXPLANATION("frame animation", "Frames are descriptions of the light volume at a particular point in time, interpolated by an external source. For example, a bolt of energy can be made to stretch out and grow thinner as it is fired from a weapon."),
	{ _field_enum, "frame animation source#interpolates between frames based on external value", &global_object_function_enum },
	FIELD_PAD(2),
	FIELD_PAD(36),
	FIELD_PAD(64),
	{ _field_block, "frames", &light_volume_frame_block },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

/* ---------- code */

static bool light_volume_postprocess(long tag_index, light_volume_definition *definition, bool for_runtime)
{
	if (!for_runtime)
	{
		short frame_index;

		for (frame_index = 0; frame_index < definition->frames.count; frame_index++)
		{
			light_volume_frame *frame = TAG_BLOCK_GET_ELEMENT(&definition->frames, frame_index, light_volume_frame);

			if (frame->offset_exponent <= 0.0f)
			{
				frame->offset_exponent = 1.0f;
			}

			if (frame->radius_exponent <= 0.0f)
			{
				frame->radius_exponent = 1.0f;
			}

			if (frame->color_exponent <= 0.0f)
			{
				frame->color_exponent = 1.0f;
			}

			if (frame->brightness_exponent <= 0.0f)
			{
				frame->brightness_exponent = 1.0f;
			}
		}

		if (definition->perpendicular_brightness_scale == 0.0f && definition->parallel_brightness_scale == 0.0f)
		{
			definition->perpendicular_brightness_scale = definition->parallel_brightness_scale = 1.0f;
		}
	}

	return true;
}
