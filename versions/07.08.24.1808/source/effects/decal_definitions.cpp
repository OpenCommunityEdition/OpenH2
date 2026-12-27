/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "math/color_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\effects\\decal_definitions.cpp"

/* ---------- prototypes */

static bool decal_definition_postprocess(long tag_index, decal_definition *definition, bool for_editing);
static void decal_definition_construct(void *element);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_decal_reference, DECAL_DEFINITION_TAG);

TAG_FLAGS(decal_flags, NUMBER_OF_DECAL_DEFINITION_FLAGS)
{
	"geometry inherited by next decal in chain",
	"interpolate color in hsv",
	"...more colors",
	"no random rotation",
	"UNUSED",
	"SAPIEN- snap to axis",
	"SAPIEN- incremental counter",
	"UNUSED",
	"preserve aspect",
	"UNUSED"
};

TAG_ENUM(decal_type_enum, NUMBER_OF_DECAL_TYPES)
{
	"scratch",
	"splatter",
	"burn",
	"painted sign"
};

TAG_ENUM(decal_layer_enum, k_decal_layer_count)
{
	"lit alpha-blend prelight",
	"lit alpha-blend",
	"double multiply",
	"multiply",
	"max",
	"add",
	"error"
};

TAG_BLOCK_WITH_FIELDS_FULL(static, decal_block, "decal", decal_block_fields, 1, sizeof(struct decal_definition), 0, decal_definition_postprocess, NULL, decal_definition_construct, NULL, NULL);

TAG_GROUP_WITH_BLOCK(decal, DECAL_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, decal_block);

static tag_field decal_block_fields[] =
{
	FIELD_EXPLANATION("DECAL", 
		"There are several \"layers\" which decals can be placed into, these layers are drawn in a specific order relative to the shader layers and each layer has its own specific blending mode. In general, the decal bitmap's alpha channel will be used as an opacity mask if it exists.\n"
		"\n"
		"* LIT ALPHA-BLEND PRELIGHT: Decals in this layer are lit by the lightmap but are \"faded out\" by dynamic lights. What this means is that dynamic lights hitting them will cause them to disappear, sort of. This layer is rendered immediately before lightmap shadows (and before dynamic lights).\n"
		"\n"
		"* LIT ALPHA-BLEND: Decals in this layer are lit by the lightmap but are NOT lit by dynamic lights. What this means is that if the decal exists in an area that has dark lightmapping but bright dynamic lighting, the decal will appear dark. This layer is rendered immediately after dynamic lights, and all subsequent decal layers are rendered after this one in order.\n"
		"\n"
		"* DOUBLE MULTIPLY: Decals in this layer will double-multiply the color in the framebuffer. Gray pixels in the decal bitmap will be transparent (black darkens, white brightens). The decal color in the tag does NOT do anything!!\n"
		"\n"
		"* MULTIPLY: Decals in this layer will multiply the color in the framebuffer. White pixels in the decal bitmap will be transparent. The decal color (in the decal tag) does NOT do anything!!\n"
		"\n"
		"* MAX: Decals in this layer will perform a component-wise max operation on the framebuffer, replacing color values with whichever is higher. Black pixels in the decal bitmap will be transparent.\n"
		"\n"
		"* ADD: Decals in this layer will perform an addition operation on the framebuffer, replacing color values with the sum of the two. Black pixels in the decal bitmap will be transparent.\n"
		"\n"
		"* ERROR: Decals in this layer will render bright red and show through geometry!\n"
		"\n"
		"A compound decal is a chain of decals which are instantiated simultaneously. Compound decals are created by referencing another decal tag in the 'next_decal_in_chain' field below. Do not attempt to create a circularly linked decal chain, i.e. A->B->C->A! This will cause problems and probably hang the game. Also, do not reference a decal from an effect if it is not the head of the chain; for example an effect should not instantiate decal B if the chain was A->B->C. Compound decals can have seperate bitmaps, etc., and can be drawn in seperate layers. In addition, we used to have the ability for each decal in the chain can either inherit its parent's radius, rotation, color, etc. - or it can randomly choose its own. This behavior was controlled by the 'geometry_inherited_by_next_decal_in_chain' flag, below but it's currently broken."),
	{ _field_word_flags, "flags", &decal_flags },
	{ _field_enum, "type#controls how the decal wraps onto surface geometry", &decal_type_enum },
	{ _field_enum, "layer", &decal_layer_enum },
	{ _field_short_integer, "max overlapping count" },
	{ _field_tag_reference, "next decal in chain", &global_decal_reference },
	{ _field_real_bounds, "radius:world units#0 defaults to 0.125" },
	{ _field_real, "radius overlap rejection:muliplier" },
	FIELD_USELESS_PAD(16),
	{ _field_real_rgb_color, "color lower bounds" },
	{ _field_real_rgb_color, "color upper bounds" },
	FIELD_USELESS_PAD(12),
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(28),
	{ _field_real_bounds, "lifetime:seconds" },
	{ _field_real_bounds, "decay time:seconds" },
	FIELD_USELESS_PAD(12),
	FIELD_PAD(40),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_PAD(20),
	{ _field_real, "maximum sprite extent:pixels*" },
	FIELD_PAD(4),
	FIELD_USELESS_PAD(8),
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool decal_definition_postprocess(long tag_index, decal_definition *definition, bool for_editing)
{
	match_assert(THIS_FILE, 26, definition);

	if (!for_editing)
	{
		if (definition->layer == _decal_layer_error)
		{
			error(_error_log, "### ERROR decal \"%s\" had something seriously wrong!!", tag_get_name(tag_index));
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

		if (!csmemcmp(&definition->color_lower_bounds, global_real_rgb_black, sizeof(real_rgb_color)) &&
			!csmemcmp(&definition->color_upper_bounds, global_real_rgb_black, sizeof(real_rgb_color)))
		{
			definition->color_lower_bounds = *global_real_rgb_white;
			definition->color_upper_bounds = *global_real_rgb_white;
		}
	}

	if (definition->shader.map.index != NONE)
	{
		real maximum_sprite_extent = 0.0f;
		short bitmap_group_index = (short)definition->shader.map.index;
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);

		match_assert(THIS_FILE, 74, bitmap_group);

		for (short sequence_index = 0; sequence_index < bitmap_group->sequences.count; sequence_index++)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 79, bitmap_group)->sequences, sequence_index, bitmap_group_sequence);

			for (short sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 84, sequence)->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 85, bitmap_group)->bitmaps, sprite->bitmap_index, bitmap_data);

				maximum_sprite_extent = MAX(maximum_sprite_extent, (sprite->registration_point.x) * bitmap->width);
				maximum_sprite_extent = MAX(maximum_sprite_extent, (sprite->registration_point.y) * bitmap->height);
				maximum_sprite_extent = MAX(maximum_sprite_extent, (sprite->bounds.x1 - sprite->bounds.x0 - sprite->registration_point.x) * bitmap->width);
				maximum_sprite_extent = MAX(maximum_sprite_extent, (sprite->bounds.y1 - sprite->bounds.y0 - sprite->registration_point.y) * bitmap->height);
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

static void decal_definition_construct(void *element)
{
	decal_definition *definition = (decal_definition *)element;

	definition->maximum_overlapping_count = 8;
	definition->radius_overlap_rejection = 0.75f;
	definition->layer = _decal_layer_double_multiply;
	definition->radius_lower_bounds = 0.1f;
	definition->radius_upper_bounds = 0.1f;
	definition->color_lower_bounds = global_real_argb_white->rgb;
	definition->color_upper_bounds = global_real_argb_white->rgb;
	definition->lifetime_lower_bounds = 10.0f;
	definition->lifetime_upper_bounds = 10.0f;
	definition->decay_time_lower_bounds = 1.0f;
	definition->decay_time_upper_bounds = 1.0f;
}

#endif // TAG_BUILD
