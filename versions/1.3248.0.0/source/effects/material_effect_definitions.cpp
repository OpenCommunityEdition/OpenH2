#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\material_effect_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	NUMBER_OF_MATERIAL_TYPES = 33,
	k_material_effect_v1_type_count = 14,
	k_maximum_material_effect_blocks = 500
};

/* ---------- forward declarations */

class c_material_string_editor;

/* ---------- prototypes */

inline ENUM_POSTFIX_INCREMENT(e_effect_type)

c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type);
e_scenario_type global_scenario_type_get(void);

static wchar_t *material_effect_format(long tag_index, tag_block *block, long event_index, wchar_t *string, long string_size);

/* ---------- globals */

extern c_material_string_editor g_material_string_editor;

static char const *material_effect_names[k_material_effect_type_count] =
{
	"walk",
	"run",
	"sliding",
	"shuffle",
	"jump",
	"jump land",
	"sprint",
	"body fall",
	"bipde unused 1",
	"bipde unused 2",
	"collision small",
	"collision medium",
	"collision large",
	"grinding",
	"rolling",
	"impact/detonate (projectile)",
	"fizzle (projectile)",
	"overpenetrate (projectile)",
	"attach (projectile)",
	"bounce (projectile)",
	"ricochet/bounce dud (projectile)"
};

static unsigned long material_effect_or_sound_reference_group_tags[] = { SOUND_DEFINITION_TAG, LOOPING_SOUND_DEFINITION_TAG, EFFECT_DEFINITION_TAG, NONE };
static tag_reference_definition material_effect_or_sound_reference = { 4, NONE, material_effect_or_sound_reference_group_tags };

TAG_REFERENCE_DEFINITION(global_material_effects_reference, MATERIAL_EFFECTS_DEFINITION_TAG);

static unsigned long material_effect_sound_reference_group_tags[] = { SOUND_DEFINITION_TAG, LOOPING_SOUND_DEFINITION_TAG, NONE };
static tag_reference_definition material_effect_sound_reference = { 4, NONE, material_effect_sound_reference_group_tags };

/* The default material comes first, one without a name last. */

#endif // TAG_BUILD

/* ---------- public code */

e_effect_type get_collision_material_effect_type_from_sweetener_size(long sweetener_size)
{
	match_assert(THIS_FILE, 837, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));

	return (e_effect_type)(sweetener_size + _material_effect_collision_small);
}
