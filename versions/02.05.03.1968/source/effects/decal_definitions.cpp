/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\decal_definitions.cpp"

enum
{
	MINIMUM_DECAL_ANIMATION_SPEED = 1,
	MAXIMUM_DECAL_ANIMATION_SPEED = 120
};

/* ---------- prototypes */

static bool decal_definition_postprocess(long tag_index, decal_definition *definition, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_decal_reference, DECAL_DEFINITION_TAG);

TAG_FLAGS(decal_flags, NUMBER_OF_DECAL_DEFINITION_FLAGS)
{
	"geometry inherited by next decal in chain",
	"interpolate color in hsv",
	"...more colors",
	"no random rotation",
	"water effect",
	"SAPIEN- snap to axis",
	"SAPIEN- incremental counter",
	"animation loop",
	"preserve aspect"
};

TAG_ENUM(decal_type_enum, NUMBER_OF_DECAL_TYPES)
{
	"scratch",
	"splatter",
	"burn",
	"painted sign"
};

TAG_ENUM(decal_layer_enum, NUMBER_OF_DECAL_LAYERS)
{
	"primary",
	"secondary",
	"light",
	"alpha-tested",
	"water"
};

TAG_GROUP_FULL(decal, DECAL_DEFINITION_TAG, 1, sizeof(decal_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, decal_definition_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("decal",
		"A 'compound decal' is a chain of decals which are instantiated simultaneously. Compound decals are created by choosing a <next_decal_in_chain> below. NOTE: Do not attempt to create a circularly linked decal chain, i.e. A->B->C->A! Also, do not reference a decal from an effect if it is not the 'head' of the chain; for example an effect should not instantiate decal B if the chain was A->B->C. Compound decals can have seperate bitmaps, seperate framebuffer blend functions, and can be drawn in seperate layers. In addition, each decal in the chain can either inherit its parent's <radius>, rotation, <color>, <fade>, and <sequence> - or it can randomly choose its own. This behavior is controlled by the 'geometry_inherited_by_next_decal_in_chain' flag, below. \n"
		"\n"
		"The decal <type> (or layer) determines the drawing order of the decal with respect to the rest of the environment. Decals in the primary layer are drawn after the environment diffuse texture, hence they affect the already-lit texture of the surface. Decals in the secondary layer are drawn immediately after decals in the primary layer, so they 'cover up' the primary decals. Decals in the 'light' layer are drawn before the environment diffuse texture, hence they affect the accumulated diffuse light and only indirectly affect the lit texture."),
	{ _field_word_flags, "flags", &decal_flags },
	{ _field_enum, "type#controls how the decal wraps onto surface geometry", &decal_type_enum },
	{ _field_enum, "layer", &decal_layer_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "next decal in chain", &global_decal_reference },
	FIELD_EXPLANATION("radius and color", ""),
	{ _field_real_bounds, "radius:world units#0 defaults to 0.125" },
	FIELD_PAD(12),
	{ _field_real_fraction_bounds, "intensity:[0,1]#1 is fully visible, 0 is invisible" },
	{ _field_real_rgb_color, "color lower bounds" },
	{ _field_real_rgb_color, "color upper bounds" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("animation", ""),
	{ _field_short_integer, "animation loop frame" },
	{ _field_short_integer, "animation speed:[1,120] ticks per frame" },
	FIELD_PAD(28),
	{ _field_real_bounds, "lifetime:seconds" },
	{ _field_real_bounds, "decay time:seconds" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("shader", ""),
	FIELD_PAD(40),
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_enum, "framebuffer blend function", &shader_framebuffer_blend_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_tag_reference, "map", &global_bitmap_reference },
	FIELD_PAD(20),
	FIELD_EXPLANATION("sprite info", ""),
	{ _field_real, "maximum sprite extent:pixels*" },
	FIELD_PAD(4),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool decal_definition_postprocess(long tag_index, decal_definition *definition, bool for_editing)
{
	match_assert(THIS_FILE, 26, definition);

	if (!for_editing)
	{
		if (definition->intensity_lower_bounds == 0.0f && definition->intensity_upper_bounds == 0.0f)
		{
			definition->intensity_lower_bounds = definition->intensity_upper_bounds = 1.0f;
		}

		if (definition->lifetime_lower_bounds == 0.0f && definition->lifetime_upper_bounds > 0.0f)
		{
			definition->lifetime_lower_bounds = 1.0f / 32.0f;
		}

		if (definition->lifetime_upper_bounds < definition->lifetime_lower_bounds)
		{
			definition->lifetime_upper_bounds = definition->lifetime_lower_bounds;
		}

		if (definition->radius_lower_bounds == 0.0f)
		{
			definition->radius_lower_bounds = 0.125f;
		}

		if (definition->radius_upper_bounds < definition->radius_lower_bounds)
		{
			definition->radius_upper_bounds = definition->radius_lower_bounds;
		}

		definition->animation_speed = PIN(definition->animation_speed, MINIMUM_DECAL_ANIMATION_SPEED, MAXIMUM_DECAL_ANIMATION_SPEED);

		if (!csmemcmp(&definition->color_lower_bounds, global_real_rgb_black, sizeof(real_rgb_color)) &&
			!csmemcmp(&definition->color_upper_bounds, global_real_rgb_black, sizeof(real_rgb_color)))
		{
			definition->color_lower_bounds = *global_real_rgb_white;
			definition->color_upper_bounds = *global_real_rgb_white;
		}

		SET_FLAG(definition->flags, _decal_definition_water_effect_bit, definition->layer == _decal_layer_water);

		if (TEST_FLAG(definition->flags, _decal_definition_water_effect_bit))
		{
			definition->layer = _decal_layer_water;
		}
	}

	if (definition->shader.decal.map.index != NONE)
	{
		short bitmap_group_index = (short)definition->shader.decal.map.index;
		real maximum_sprite_extent = 0.0f;
		bitmap_group const *bitmap_group = bitmap_group_get(bitmap_group_index);

		for (short sequence_index = 0; sequence_index < bitmap_group->sequences.count; sequence_index++)
		{
			bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);

			for (short sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
			{
				bitmap_group_sprite const *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);

				maximum_sprite_extent = MAX(maximum_sprite_extent, bitmap->width * sprite->registration_point.x);
				maximum_sprite_extent = MAX(maximum_sprite_extent, bitmap->height * sprite->registration_point.y);
				maximum_sprite_extent = MAX(maximum_sprite_extent, bitmap->width * (sprite->bounds.x1 - sprite->bounds.x0 - sprite->registration_point.x));
				maximum_sprite_extent = MAX(maximum_sprite_extent, bitmap->height * (sprite->bounds.y1 - sprite->bounds.y0 - sprite->registration_point.y));
			}
		}

		definition->runtime_maximum_sprite_extent = maximum_sprite_extent;
	}
	else
	{
		definition->runtime_maximum_sprite_extent = 16.0f;
	}

	definition->runtime_incremental_counter = 0;

	return true;
}
