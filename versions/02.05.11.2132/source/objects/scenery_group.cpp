/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/scenery_definitions.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_ENUM(scenery_pathfinding_policy_enum, 2)
{
	"Pathfinding OFF",
	"Pathfinding ON"
};

TAG_FLAGS(scenery_flags, 1)
{
	"physically simulates#stimulates?"
};

TAG_GROUP_FULL(scenery, SCENERY_DEFINITION_TAG, 1, sizeof(_scenery_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL, NULL, NULL, NULL, handle_missing_scenery)
{
	FIELD_EXPLANATION("Pathfinding", "Indicate whether, by default, we should create pathfinding data for this type of scenery"),
	{ _field_enum, "pathfinding policy", &scenery_pathfinding_policy_enum },
	{ _field_word_flags, "flags", &scenery_flags },
	FIELD_PAD(124),
	FIELD_TERMINATOR
};
