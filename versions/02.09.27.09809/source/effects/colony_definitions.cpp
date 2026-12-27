/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/colony_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool colony_definition_postprocess(long tag_index, bool for_editing);

/* ---------- definitions */

static TAG_REFERENCE_DEFINITION(colony_map_reference, BITMAP_GROUP_TAG);

TAG_FLAGS(colony_flags, 1)
{
	"unused"
};

TAG_GROUP(colony, COLONY_DEFINITION_TAG, 4, sizeof(struct colony_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, colony_definition_postprocess)
{
	{ _field_word_flags, "flags", &colony_flags },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_real_bounds, "radius" },
	FIELD_PAD(12),
	{ _field_real_argb_color, "debug color" },
	{ _field_tag_reference, "base map", &colony_map_reference },
	{ _field_tag_reference, "detail map", &colony_map_reference },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool colony_definition_postprocess(long tag_index, bool for_editing)
{
	return true;
}

#endif // TAG_BUILD
