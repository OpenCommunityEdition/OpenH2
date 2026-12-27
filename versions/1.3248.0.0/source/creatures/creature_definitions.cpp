#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\creatures\\creature_definitions.cpp"

/* ---------- public code */

void creature_definitions_fixup(long creature_definition_index)
{
	creature_definition *creature_definition = creature_definition_get(creature_definition_index);

	match_assert(THIS_FILE, 142, creature_definition);

	character_physics_definition_fixup(&creature_definition->creature.physics);
}
