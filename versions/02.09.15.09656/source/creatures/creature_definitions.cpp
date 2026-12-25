/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- public code */

void creature_definitions_fixup(long creature_definition_index)
{
	creature_definition *creature = creature_definition_get(creature_definition_index);

	character_physics_definition_fixup(&creature->creature.physics);
}
