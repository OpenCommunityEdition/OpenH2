/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "game/game_globals.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\material_effect_definitions.cpp"

/* ---------- prototypes */

static char *material_effect_material_format(long tag_index, tag_block *block, long material_index, char *string);
static char *material_effect_format(long tag_index, tag_block *block, long event_index, char *string);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_material_effects_reference, MATERIAL_EFFECTS_DEFINITION_TAG);

char const *material_effect_names[NUMBER_OF_MATERIAL_EFFECT_TYPES] =
{
	"walk",
	"run",
	"sliding",
	"shuffle",
	"jump",
	"jump land",
	"biped unused1",
	"biped unused2",
	"impact",
	"vehicle tire slip",
	"vehicle chassis slip",
	"vehicle unused 1",
	"vehicle unused 2"
};

TAG_BLOCK(material_effect_material_block, NUMBER_OF_MATERIAL_TYPES, sizeof(material_effect_material), NULL, material_effect_material_format, NULL)
{
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK(material_effect_block, NUMBER_OF_MATERIAL_EFFECT_TYPES, sizeof(material_effect), NULL, material_effect_format, NULL)
{
	{ _field_block, "materials", &material_effect_material_block },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_GROUP(material_effects, MATERIAL_EFFECTS_DEFINITION_TAG, 1, sizeof(material_effects_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "effects", &material_effect_block },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

/* ---------- private code */

static char *material_effect_material_format(long tag_index, tag_block *block, long material_index, char *string)
{
	match_assert(THIS_FILE, 28, material_index>=0 && material_index<NUMBER_OF_MATERIAL_TYPES);

	return strcpy(string, global_material_type_strings[material_index]);
}

static char *material_effect_format(long tag_index, tag_block *block, long event_index, char *string)
{
	match_assert(THIS_FILE, 58, event_index>=0 && event_index<NUMBER_OF_MATERIAL_EFFECT_TYPES);

	return strcpy(string, material_effect_names[event_index]);
}
