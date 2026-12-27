/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- definitions */

TAG_GROUP(sound_scenery, SOUND_SCENERY_DEFINITION_TAG, SOUND_SCENERY_DEFINITION_VERSION, sizeof(_sound_scenery_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL)
{
	FIELD_PAD(sizeof(_sound_scenery_definition)),
	FIELD_TERMINATOR
};

#endif
