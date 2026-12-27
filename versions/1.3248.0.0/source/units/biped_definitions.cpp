#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/biped_definitions_v1.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\biped_definitions.cpp"

/* ---------- public code */

void biped_definitions_fixup(long biped_definition_index)
{
	biped_definition *biped_definition = biped_definition_get(biped_definition_index);
	match_assert(THIS_FILE, 459, biped_definition);

	character_physics_definition_fixup(&biped_definition->biped.physics);
}
