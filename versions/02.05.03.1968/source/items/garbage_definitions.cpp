/* ---------- headers */

#include "cseries/cseries.h"
#include "items/garbage_definitions.h"
#include "items/item_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"

/* ---------- globals */

TAG_GROUP(garbage, GARBAGE_DEFINITION_TAG, 1, sizeof(_garbage_definition), 0, ITEM_DEFINITION_TAG, NULL)
{
	FIELD_PAD(168),
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_garbage_reference, GARBAGE_DEFINITION_TAG);
