/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "effects/weather_particle_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "render/render_sprite.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static void weather_particle_type_definition_postprocess(weather_particle_type_definition *type, bool for_editing);
static bool weather_particle_system_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_weather_particle_system_reference, WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG);

TAG_ENUM(weather_particle_type_direction_source_enum, NUMBER_OF_WEATHER_PARTICLE_DIRECTION_SOURCE_TYPES)
{
	"from velocity",
	"from acceleration"
};

TAG_FLAGS(weather_particle_system_flags, NUMBER_OF_WEATHER_PARTICLE_SYSTEM_FLAGS)
{
	"none"
};

TAG_FLAGS(weather_particle_type_flags, NUMBER_OF_WEATHER_PARTICLE_TYPE_FLAGS)
{
	"interpolate colors in hsv",
	"... along long hue path",
	"random rotation"
};

TAG_BLOCK(weather_particle_type_block, MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES, sizeof(weather_particle_type_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &weather_particle_type_flags },
	{ _field_real, "fade-in start distance:world units#Particles begin to fade into visibility beyond this distance" },
	{ _field_real, "fade-in end distance:world units#Particles become fully visible beyond this distance" },
	{ _field_real, "fade-out start distance:world units#Particles begin to fade out of visibility beyond this distance" },
	{ _field_real, "fade-out end distance:world units#Particles become fully invisible beyond this distance" },
	{ _field_real, "fade-in start height:world units#Particles begin to fade into visibility above this height" },
	{ _field_real, "fade-in end height:world units#Particles become fully visible above this height" },
	{ _field_real, "fade-out start height:world units#Particles begin to fade out of visibility above this height" },
	{ _field_real, "fade-out end height:world units#Particles become fully invisible above this height" },
	FIELD_PAD(96),
	{ _field_real_bounds, "particle count:particles per cubic world unit" },
	{ _field_tag_reference, "physics", &global_point_physics_reference },
	FIELD_PAD(16),
	{ _field_real_bounds, "acceleration magnitude" },
	{ _field_real_fraction, "acceleration turning rate" },
	{ _field_real, "acceleration change rate" },
	FIELD_PAD(32),
	{ _field_real_bounds, "particle radius:world units" },
	{ _field_real_bounds, "animation rate:frames per second" },
	{ _field_angle_bounds, "rotation rate:degrees per second" },
	FIELD_PAD(32),
	{ _field_real_argb_color, "color lower bound" },
	{ _field_real_argb_color, "color upper bound" },
	FIELD_PAD(64),
	FIELD_EXPLANATION("SHADER", ""),
	{ _field_tag_reference, "sprite bitmap", &global_bitmap_reference },
	{ _field_enum, "render mode", &global_sprite_render_orientations_enum },
	{ _field_enum, "render direction source#Render modes that depend on an direction will use this vector.", &weather_particle_type_direction_source_enum },
	SHADER_EFFECT_FIELDS,
	FIELD_TERMINATOR
};

TAG_GROUP(weather_particle_system, WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG, 1, sizeof(weather_particle_system_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, weather_particle_system_postprocess)
{
	{ _field_long_flags, "flags", &weather_particle_system_flags },
	FIELD_PAD(32),
	{ _field_block, "particle types", &weather_particle_type_block },
	FIELD_TERMINATOR
};

/* ---------- private code */

static void weather_particle_type_definition_postprocess(weather_particle_type_definition *type, bool for_editing)
{
	if (!for_editing)
	{
		bitmap_group *bitmap = bitmap_group_get(type->bitmap.index);
		real maximum_size = -FLT_MAX;
		short sequence_index;

		type->distance_fadein_start = MAX(type->distance_fadein_start, 0.0f);
		type->distance_fadein_end = MAX(type->distance_fadein_end, type->distance_fadein_start);
		type->distance_fadeout_start = MAX(type->distance_fadeout_start, type->distance_fadein_end);
		type->distance_fadeout_end = MAX(type->distance_fadeout_end, type->distance_fadeout_start);
		if (type->distance_fadeout_end == 0.0f)
		{
			type->distance_fadeout_end = 1.0f;
		}

		if (type->height_fadein_end == 0.0f
			&& type->height_fadein_start == 0.0f
			&& type->height_fadeout_end == 0.0f
			&& type->height_fadeout_start == 0.0f)
		{
			type->height_fadein_start = type->height_fadein_end = -FLT_MAX;
			type->height_fadeout_start = type->height_fadeout_end = FLT_MAX;
		}

		type->shader.shader.type = _shader_type_effect;

		for (sequence_index = 0; sequence_index < bitmap->sequences.count; sequence_index++)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, sequence_index, bitmap_group_sequence);
			short sprite_index;

			for (sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data *sprite_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap->bitmaps, sprite->bitmap_index, bitmap_data);
				real width = (sprite->bounds.x1 - sprite->bounds.x0) * sprite_bitmap->width;
				real height = (sprite->bounds.y1 - sprite->bounds.y0) * sprite_bitmap->height;

				maximum_size = MAX(maximum_size, MAX(width, height));
			}
		}

		type->runtime_oo_width = maximum_size != 0.0f ? 1.0f / maximum_size : 1.0f;
	}
}

static bool weather_particle_system_postprocess(long tag_index, bool for_editing)
{
	weather_particle_system_definition *definition = weather_particle_system_definition_get(tag_index);

	if (!for_editing)
	{
		short type_index;

		for (type_index = 0; type_index < definition->particle_types.count; type_index++)
		{
			weather_particle_type_definition *type = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, weather_particle_type_definition);

			weather_particle_type_definition_postprocess(type, for_editing);
		}
	}

	return true;
}
