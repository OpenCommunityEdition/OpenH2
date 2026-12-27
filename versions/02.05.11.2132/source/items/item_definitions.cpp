/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "items/item_definitions.h"
#include "math/real_math.h"
#include "sound/sound_definitions.h"

/* ---------- globals */

TAG_FLAGS(item_flags, NUMBER_OF_ITEM_DEFINITION_FLAGS)
{
	"always maintains z up",
	"destroyed by explosions",
	"unaffected by gravity"
};

TAG_ENUM(item_function_mode_enum, 1)
{
	"none"
};

TAG_GROUP(item, ITEM_DEFINITION_TAG, 2, sizeof(_item_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL)
{
	FIELD_EXPLANATION("$$$ ITEM $$$", ""),
	{ _field_long_flags, "flags", &item_flags },
	FIELD_EXPLANATION("message-index", "This sets which string from tags\\ui\\hud\\hud_item_messages.unicode_string_list to display."),
	{ _field_short_integer, "message index" },
	{ _field_short_integer, "sort order" },
	{ _field_real, "scale" },
	{ _field_short_integer, "hud message value scale" },
	FIELD_PAD(2),
	FIELD_PAD(16),
	{ _field_enum, "A in", &item_function_mode_enum },
	{ _field_enum, "B in", &item_function_mode_enum },
	{ _field_enum, "C in", &item_function_mode_enum },
	{ _field_enum, "D in", &item_function_mode_enum },
	FIELD_PAD(164),
	{ _field_tag_reference, "material effects", &global_material_effects_reference },
	{ _field_tag_reference, "collision sound", &global_sound_reference },
	FIELD_PAD(120),
	{ _field_real_bounds, "detonation delay:seconds" },
	{ _field_tag_reference, "detonating effect", &global_effect_reference },
	{ _field_tag_reference, "detonation effect", &global_effect_reference },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_item_reference, ITEM_DEFINITION_TAG);

TAG_BLOCK(item_permutation, 32, sizeof(item_permutation_definition), NULL, NULL, NULL)
{
	FIELD_PAD(32),
	{ _field_real, "weight#relatively how likely this item will be chosen" },
	{ _field_tag_reference, "item^#which item to ", &global_item_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_GROUP(item_collection, ITEM_COLLECTION_DEFINITION_TAG, 0, sizeof(item_collection_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "item permutations", &item_permutation },
	{ _field_short_integer, "spawn time (in seconds, 0 = default)" },
	FIELD_PAD(2),
	FIELD_PAD(76),
	FIELD_TERMINATOR
};
