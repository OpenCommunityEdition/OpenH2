/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "units/biped_definitions.h"

/* ---------- public code */

void biped_definitions_fixup(long biped_definition_index)
{
	biped_definition *definition = biped_definition_get(biped_definition_index);

	character_physics_definition_fixup(&definition->biped.physics);
}
