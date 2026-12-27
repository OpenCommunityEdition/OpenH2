/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "items/item_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\items\\item_definitions.cpp"

enum
{
	k_maximum_predicted_bitmaps_per_item = 8
};

/* ---------- prototypes */

static bool item_postprocess(long tag_index, bool for_editing);

/* ---------- tag definitions */

TAG_FLAGS(item_flags, k_item_definition_flags_count)
{
	"always maintains z up",
	"destroyed by explosions",
	"unaffected by gravity"
};

/* no field uses it */
static tag_field item_detonation_damage_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field item_detonation_damage_fields_v2[] =
{
	{ _field_tag_reference, "detonation damage effect", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set item_detonation_damage_struct_block_field_sets[2] =
{
	TAG_FIELD_SET(item_detonation_damage_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(item_detonation_damage_fields_v2, 0, NULL, sizeof(struct tag_reference))
};

static TAG_BLOCK_DEFINITION(item_detonation_damage_struct_block, "item_detonation_damage_struct", 1, item_detonation_damage_struct_block_field_sets, NULL, NULL, NULL, NULL, NULL);

static tag_struct_definition item_detonation_damage_struct = { "item_detonation_damage_struct", 'masd', "", &item_detonation_damage_struct_block };

TAG_BLOCK(predicted_bitmaps_block, 8, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_TERMINATOR
};

TAG_GROUP(item, ITEM_DEFINITION_TAG, 2, sizeof(struct _item_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, item_postprocess)
{
	FIELD_EXPLANATION("$$$ ITEM $$$", ""),
	{ _field_long_flags, "flags", &item_flags },
	{ _field_short_integer, "OLD message index" },
	{ _field_short_integer, "sort order" },
	{ _field_real, "multiplayer on-ground scale" },
	{ _field_real, "campaign on-ground scale" },
	FIELD_EXPLANATION("NEW hud messages", "everything you need to display shite"),
	{ _field_string_id, "pickup message" },
	{ _field_string_id, "swap message" },
	{ _field_string_id, "pickup or dual msg" },
	{ _field_string_id, "swap or dual msg" },
	{ _field_string_id, "dual-only msg" },
	{ _field_string_id, "picked up msg" },
	{ _field_string_id, "singluar quantity msg" },
	{ _field_string_id, "plural quantity msg" },
	{ _field_string_id, "switch-to msg" },
	{ _field_string_id, "switch-to from ai msg" },
	FIELD_USELESS_PAD(148),
	{ _field_tag_reference, "UNUSED*", &global_material_effects_reference },
	{ _field_tag_reference, "collision sound", &global_sound_reference },
	{ _field_block, "predicted bitmaps", &predicted_bitmaps_block },
	FIELD_USELESS_PAD(92),
	{ _field_tag_reference, "detonation damage effect", &global_damage_reference },
	{ _field_real_bounds, "detonation delay:seconds" },
	{ _field_tag_reference, "detonating effect", &global_effect_reference },
	{ _field_tag_reference, "detonation effect", &global_effect_reference },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_item_reference, ITEM_DEFINITION_TAG);

TAG_BLOCK(item_permutation, 32, sizeof(struct item_permutation_definition), NULL, NULL, NULL)
{
	FIELD_USELESS_PAD(32),
	{ _field_real, "weight#relatively how likely this item will be chosen" },
	{ _field_tag_reference, "item^#which item to ", &global_item_reference },
	{ _field_string_id, "variant name" },
	FIELD_USELESS_PAD(28),
	FIELD_TERMINATOR
};

TAG_GROUP(item_collection, ITEM_COLLECTION_DEFINITION_TAG, 0, sizeof(struct item_collection_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "item permutations", &item_permutation },
	{ _field_short_integer, "spawn time (in seconds, 0 = default)" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(76),
	FIELD_TERMINATOR
};

/* ---------- private code */

/* The material effects of an item were once a field of the item itself, now every object has them. */
static bool item_postprocess(long tag_index, bool for_editing)
{
	item_definition *item_definition = item_definition_get(tag_index);
	match_assert(THIS_FILE, 44, item_definition);

	if (item_definition->item.unused.name_length && item_definition->object.material_effects.name_length)
	{
		error(_error_category_objects, _error_delayed, "material effect tag references were set in both spots for item tag %s", tag_get_name(tag_index));
	}

	if (item_definition->item.unused.name_length && !item_definition->object.material_effects.name_length)
	{
		tag_reference_set(&item_definition->object.material_effects, MATERIAL_EFFECTS_DEFINITION_TAG, item_definition->item.unused.name);
		item_definition->object.material_effects.index = item_definition->item.unused.index;
	}

	tag_reference_set(&item_definition->item.unused, MATERIAL_EFFECTS_DEFINITION_TAG, "");

	return true;
}
