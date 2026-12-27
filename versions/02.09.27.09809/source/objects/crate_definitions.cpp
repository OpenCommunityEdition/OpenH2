/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/crate_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_FLAGS(crate_flags, k_number_of_crate_definition_flags)
{
	"does not block AOE"
};

TAG_GROUP(crate, CRATE_DEFINITION_TAG, 1, sizeof(struct _crate_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL)
{
	{ _field_word_flags, "flags", &crate_flags },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(124),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(crate_export_functions, 3)
{
	"phantom_power",
	"phantom_speed",
	"phantom_on"
};
