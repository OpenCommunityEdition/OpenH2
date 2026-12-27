/* ---------- headers */

#include "cseries/cseries.h"
#include "items/equipment.h"
#include "items/item_definitions.h"
#include "math/real_math.h"
#include "sound/sound_definitions.h"
#include "units/units.h"

/* ---------- globals */

static char const *grenade_type_names[k_unit_grenade_types_count] =
{
	"human fragmentation",
	"covenant plasma"
};

enum_definition global_grenade_type_enum = { k_unit_grenade_types_count, grenade_type_names };

TAG_ENUM(equipment_powerup_type_enum, NUMBER_OF_EQUIPMENT_POWERUPS)
{
	"none",
	"double speed",
	"over shield",
	"active camouflage",
	"full-spectrum vision",
	"health",
	"grenade"
};

TAG_GROUP(equipment, EQUIPMENT_DEFINITION_TAG, 2, sizeof(struct _equipment_definition), FLAG(_tag_group_can_be_reloaded_bit), ITEM_DEFINITION_TAG, NULL)
{
	{ _field_enum, "powerup type", &equipment_powerup_type_enum },
	{ _field_enum, "grenade type", &global_grenade_type_enum },
	{ _field_real, "powerup time:seconds" },
	{ _field_tag_reference, "pickup sound", &global_sound_reference },
	FIELD_USELESS_PAD(144),
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_equipment_reference, EQUIPMENT_DEFINITION_TAG);
