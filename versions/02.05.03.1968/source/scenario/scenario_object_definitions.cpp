/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_controls.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "items/equipment.h"
#include "items/weapon_scenario_definitions.h"
#include "objects/light_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/scenery_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_object_definitions.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\scenario_object_definitions.cpp"

enum
{
	NUMBER_OF_OLD_SCENARIO_UNIT_FLAGS = 1
};

/* ---------- classes */

/* Converts the elements of a block from one version of its fields to the next. */
template<typename t_old_type, typename t_new_type, unsigned long k_old_version, unsigned long k_new_version>
class c_tag_field_set_translator
{
public:
	static bool translate_old_to_new_type(t_old_type *old_type, t_new_type *new_type);

	static bool load_old_type(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
	{
		match_assert(THIS_FILE, 55, old_count==new_count);
		match_assert(THIS_FILE, 56, old_count==1);

		if (version != k_old_version)
		{
			match_assert(THIS_FILE, 61, 0);
			return false;
		}

		if (old_size != sizeof(t_old_type))
		{
			match_assert(THIS_FILE, 68, 0);
			return false;
		}

		if (new_size != sizeof(t_new_type))
		{
			match_assert(THIS_FILE, 75, 0);
			return false;
		}

		return translate_old_to_new_type((t_old_type *)old_address, (t_new_type *)new_address);
	}
};

/* ---------- types */

/* Every kind of object in the first version of the scenario starts like this. */
struct s_old_scenario_object_datum
{
	short palette_entry_index;
	short name_index;
	word placement_flags;
	short variant_number;
	real_point3d position;
	real_euler_angles3d rotation;
	word on_bsp_flags;
	word misc_flags;
	long environment_object_index;
};

struct s_old_scenario_object_permutation
{
	unsigned long unused0[4];
	unsigned long unused1[4];
};

struct s_old_scenario_unit_datum
{
	real body_vitality;
	unsigned long flags;
	unsigned long unused[2];
};

struct s_old_scenario_scenery_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_scenario_scenery_datum scenery;
};

struct s_old_scenario_equipment_datum
{
	s_old_scenario_object_datum object;
};

struct s_old_scenario_weapon_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	short rounds_total;
	short rounds_loaded;
	word flags;
	word pad;
	unsigned long unused[3];
};

struct s_old_scenario_biped_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_old_scenario_unit_datum unit;
	unsigned long unused[8];
};

struct s_old_scenario_vehicle_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_old_scenario_unit_datum unit;
	unsigned long unused[8];
};

struct s_old_scenario_machine_datum
{
	s_old_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_machine_datum machine;
	unsigned long unused[3];
};

struct s_old_scenario_control_datum
{
	s_old_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_control_datum control;
	unsigned long unused[2];
};

struct s_old_scenario_light_fixture_datum
{
	s_old_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_light_fixture_datum light_fixture;
	unsigned long unused[4];
};

struct s_old_scenario_sound_scenery_datum
{
	s_old_scenario_object_datum object;
};

struct s_old_scenario_light
{
	s_old_scenario_object_datum object;
	s_scenario_light_datum light;
};

typedef c_tag_field_set_translator<s_old_scenario_scenery_datum, s_scenario_scenery, 0, 1> c_scenario_scenery_translator;
typedef c_tag_field_set_translator<s_old_scenario_equipment_datum, s_scenario_equipment, 0, 1> c_scenario_equipment_translator;
typedef c_tag_field_set_translator<s_old_scenario_weapon_datum, s_scenario_weapon, 0, 1> c_scenario_weapon_translator;
typedef c_tag_field_set_translator<s_old_scenario_biped_datum, s_scenario_biped, 0, 1> c_scenario_biped_translator;
typedef c_tag_field_set_translator<s_old_scenario_vehicle_datum, s_scenario_vehicle, 0, 1> c_scenario_vehicle_translator;
typedef c_tag_field_set_translator<s_old_scenario_machine_datum, s_scenario_machine, 0, 1> c_scenario_machine_translator;
typedef c_tag_field_set_translator<s_old_scenario_control_datum, s_scenario_control, 0, 1> c_scenario_control_translator;
typedef c_tag_field_set_translator<s_old_scenario_light_fixture_datum, s_scenario_light_fixture, 0, 1> c_scenario_light_fixture_translator;
typedef c_tag_field_set_translator<s_old_scenario_sound_scenery_datum, s_scenario_object, 0, 1> c_scenario_sound_scenery_translator;
typedef c_tag_field_set_translator<s_old_scenario_light, s_scenario_light, 0, 1> c_scenario_light_translator;

/* ---------- macros */

#define DEFINE_SCENARIO_OBJECT_COPY(new_type, old_type) \
	void scenario_object_copy(new_type *new_object, old_type *old_object) \
	{ \
		new_object->header.palette_entry_index = old_object->object.palette_entry_index; \
		new_object->header.name_index = old_object->object.name_index; \
		new_object->object.placement_flags = old_object->object.placement_flags; \
		new_object->object.position = old_object->object.position; \
		new_object->object.rotation = old_object->object.rotation; \
		new_object->object.manual_bsp_flags = old_object->object.on_bsp_flags; \
		new_object->object.environment_object_index = old_object->object.environment_object_index; \
	}

#define DEFINE_SCENARIO_OBJECT_WITH_PERMUTATION_COPY(new_type, old_type) \
	void scenario_object_with_permutation_copy(new_type *new_object, old_type *old_object) \
	{ \
		scenario_object_copy(new_object, old_object); \
		csmemcpy(new_object->permutation.unused0, old_object->permutation.unused0, sizeof(old_object->permutation.unused0)); \
		csmemcpy(new_object->permutation.unused1, old_object->permutation.unused1, sizeof(old_object->permutation.unused1)); \
	}

#define DEFINE_SCENARIO_UNIT_COPY(new_type, old_type) \
	void scenario_unit_copy(new_type *new_object, old_type *old_object) \
	{ \
		scenario_object_with_permutation_copy(new_object, old_object); \
		new_object->unit.body_vitality = old_object->unit.body_vitality; \
		new_object->unit.flags = old_object->unit.flags; \
	}

#define DEFINE_SCENARIO_DEVICE_COPY(new_type, old_type) \
	void scenario_device_copy(new_type *new_object, old_type *old_object) \
	{ \
		scenario_object_copy(new_object, old_object); \
		new_object->device.power_group_index = old_object->device.power_group_index; \
		new_object->device.position_group_index = old_object->device.position_group_index; \
		new_object->device.flags = old_object->device.flags; \
	}

/* ---------- prototypes */

static bool scenery_placement_postprocess(long tag_index, s_scenario_scenery *scenery, bool for_editing);
static char *scenario_object_format_proc(long tag_index, tag_block *block, long element_index, char *string);

void scenario_object_copy(s_scenario_scenery *new_object, s_old_scenario_scenery_datum *old_object);
void scenario_object_copy(s_scenario_equipment *new_object, s_old_scenario_equipment_datum *old_object);
void scenario_object_copy(s_scenario_weapon *new_object, s_old_scenario_weapon_datum *old_object);
void scenario_object_copy(s_scenario_biped *new_object, s_old_scenario_biped_datum *old_object);
void scenario_object_copy(s_scenario_vehicle *new_object, s_old_scenario_vehicle_datum *old_object);
void scenario_object_copy(s_scenario_machine *new_object, s_old_scenario_machine_datum *old_object);
void scenario_object_copy(s_scenario_control *new_object, s_old_scenario_control_datum *old_object);
void scenario_object_copy(s_scenario_light_fixture *new_object, s_old_scenario_light_fixture_datum *old_object);
void scenario_object_copy(s_scenario_object *new_object, s_old_scenario_sound_scenery_datum *old_object);
void scenario_object_copy(s_scenario_light *new_object, s_old_scenario_light *old_object);

void scenario_object_with_permutation_copy(s_scenario_scenery *new_object, s_old_scenario_scenery_datum *old_object);
void scenario_object_with_permutation_copy(s_scenario_weapon *new_object, s_old_scenario_weapon_datum *old_object);
void scenario_object_with_permutation_copy(s_scenario_biped *new_object, s_old_scenario_biped_datum *old_object);
void scenario_object_with_permutation_copy(s_scenario_vehicle *new_object, s_old_scenario_vehicle_datum *old_object);

void scenario_unit_copy(s_scenario_biped *new_object, s_old_scenario_biped_datum *old_object);
void scenario_unit_copy(s_scenario_vehicle *new_object, s_old_scenario_vehicle_datum *old_object);

void scenario_device_copy(s_scenario_machine *new_object, s_old_scenario_machine_datum *old_object);
void scenario_device_copy(s_scenario_control *new_object, s_old_scenario_control_datum *old_object);
void scenario_device_copy(s_scenario_light_fixture *new_object, s_old_scenario_light_fixture_datum *old_object);

/* ---------- translators */

template<>
bool c_scenario_scenery_translator::translate_old_to_new_type(s_old_scenario_scenery_datum *old_scenery, s_scenario_scenery *new_scenery)
{
	scenario_object_with_permutation_copy(new_scenery, old_scenery);
	new_scenery->scenery.pathfinding_flags = old_scenery->scenery.pathfinding_flags;
	new_scenery->scenery.pathfinding_object_index = old_scenery->scenery.pathfinding_object_index;
	new_scenery->scenery.object_index = old_scenery->scenery.object_index;
	new_scenery->scenery.pathfinding_policy = old_scenery->scenery.pathfinding_policy;
	new_scenery->scenery.lightmapping_policy = old_scenery->scenery.lightmapping_policy;

	return true;
}

template<>
bool c_scenario_equipment_translator::translate_old_to_new_type(s_old_scenario_equipment_datum *old_equipment, s_scenario_equipment *new_equipment)
{
	scenario_object_copy(new_equipment, old_equipment);
	new_equipment->equipment.flags = old_equipment->object.misc_flags;

	return true;
}

template<>
bool c_scenario_weapon_translator::translate_old_to_new_type(s_old_scenario_weapon_datum *old_weapon, s_scenario_weapon *new_weapon)
{
	scenario_object_with_permutation_copy(new_weapon, old_weapon);
	new_weapon->weapon.rounds_loaded = old_weapon->rounds_loaded;
	new_weapon->weapon.rounds_total = old_weapon->rounds_total;
	new_weapon->weapon.flags = old_weapon->flags;

	return true;
}

template<>
bool c_scenario_biped_translator::translate_old_to_new_type(s_old_scenario_biped_datum *old_biped, s_scenario_biped *new_biped)
{
	scenario_unit_copy(new_biped, old_biped);

	return true;
}

template<>
bool c_scenario_vehicle_translator::translate_old_to_new_type(s_old_scenario_vehicle_datum *old_vehicle, s_scenario_vehicle *new_vehicle)
{
	scenario_unit_copy(new_vehicle, old_vehicle);

	return true;
}

template<>
bool c_scenario_machine_translator::translate_old_to_new_type(s_old_scenario_machine_datum *old_machine, s_scenario_machine *new_machine)
{
	scenario_device_copy(new_machine, old_machine);
	new_machine->machine.flags = old_machine->machine.flags;

	return true;
}

template<>
bool c_scenario_control_translator::translate_old_to_new_type(s_old_scenario_control_datum *old_control, s_scenario_control *new_control)
{
	scenario_device_copy(new_control, old_control);
	new_control->control.flags = old_control->control.flags;
	new_control->control.hud_override_string_list_index = old_control->control.hud_override_string_list_index;

	return true;
}

template<>
bool c_scenario_light_fixture_translator::translate_old_to_new_type(s_old_scenario_light_fixture_datum *old_light_fixture, s_scenario_light_fixture *new_light_fixture)
{
	scenario_device_copy(new_light_fixture, old_light_fixture);
	new_light_fixture->light_fixture.color = old_light_fixture->light_fixture.color;
	new_light_fixture->light_fixture.intensity = old_light_fixture->light_fixture.intensity;
	new_light_fixture->light_fixture.falloff_angle = old_light_fixture->light_fixture.falloff_angle;
	new_light_fixture->light_fixture.cutoff_angle = old_light_fixture->light_fixture.cutoff_angle;

	return true;
}

template<>
bool c_scenario_sound_scenery_translator::translate_old_to_new_type(s_old_scenario_sound_scenery_datum *old_sound_scenery, s_scenario_object *new_sound_scenery)
{
	scenario_object_copy(new_sound_scenery, old_sound_scenery);

	return true;
}

template<>
bool c_scenario_light_translator::translate_old_to_new_type(s_old_scenario_light *old_light, s_scenario_light *new_light)
{
	scenario_object_copy(new_light, old_light);
	new_light->device.flags = 0;
	new_light->device.position_group_index = NONE;
	new_light->device.power_group_index = NONE;
	new_light->light.type = old_light->light.type;
	new_light->light.flags = old_light->light.flags;
	new_light->light.lightmap_type = old_light->light.lightmap_type;
	new_light->light.lightmap_flags = old_light->light.lightmap_flags;
	new_light->light.target_point = old_light->light.target_point;
	new_light->light.width = old_light->light.width;
	new_light->light.height_scale = old_light->light.height_scale;
	new_light->light.field_of_view = old_light->light.field_of_view;
	new_light->light.near_distance = old_light->light.near_distance;
	new_light->light.falloff_distance = old_light->light.falloff_distance;
	new_light->light.cutoff_distance = old_light->light.cutoff_distance;

	return true;
}

/* ---------- globals */

TAG_FLAGS(scenario_object_placement_flags_definition, k_scenario_object_placement_flags_count)
{
	"not automatically",
	"unused",
	"unused",
	"unused",
	"lock type to env. object",
	"lock transform to env. object"
};

TAG_FLAGS(scenario_object_mirrored_flags_definition, 1)
{
	"mirrored"
};

TAG_STRUCT(scenario_object_datum_struct, 'sobj', "", sizeof(s_scenario_object_datum))
{
	{ _field_long_flags, "placement flags", &scenario_object_placement_flags_definition },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	{ _field_real, "scale", NULL, 'scal' },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_object_permutation_struct, 'sper', "", sizeof(s_scenario_object_permutation))
{
	{ _field_string_id, "variant name" },
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_scenery_pathfinding_flags_definition, NUMBER_OF_SCENARIO_SCENERY_PATHFINDING_FLAGS)
{
	"Create pathfinding data",
	"Cut out of environment"
};

TAG_ENUM(scenario_scenery_pathfinding_policy_enum_definition, NUMBER_OF_SCENARIO_SCENERY_PATHFINDING_POLICIES)
{
	"Tag Default",
	"Pathfinding OFF",
	"Pathfinding ON"
};

TAG_ENUM(scenario_scenery_lightmapping_policy_enum_definition, NUMBER_OF_SCENARIO_SCENERY_LIGHTMAPPING_POLICIES)
{
	"dynamic",
	"per-object (not implemented)",
	"per-vertex",
	"per-pixel"
};

static TAG_REFERENCE_DEFINITION(scenario_scenery_palette_reference, SCENERY_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_scenery_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_scenery_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_scenery_datum_struct, 'ssct', "", sizeof(s_scenario_scenery_datum))
{
	{ _field_word_flags, "Pathfinding flags", &scenario_scenery_pathfinding_flags_definition },
	{ _field_short_integer, "Pathfinding object index" },
	{ _field_long_integer, "Runtime scenery object" },
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &scenario_scenery_lightmapping_policy_enum_definition },
	FIELD_TERMINATOR
};

tag_field scenario_scenery_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_word_flags, "Pathfinding flags", &scenario_scenery_pathfinding_flags_definition },
	{ _field_short_integer, "Pathfinding object index" },
	{ _field_long_integer, "Runtime scenery object" },
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &scenario_scenery_lightmapping_policy_enum_definition },
	FIELD_TERMINATOR
};

tag_field scenario_scenery_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "scenery data", &scenario_scenery_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_scenery_field_sets[] =
{
	TAG_FIELD_SET(scenario_scenery_fields_v1, 0, c_scenario_scenery_translator::load_old_type, sizeof(s_old_scenario_scenery_datum)),
	TAG_FIELD_SET(scenario_scenery_fields_v2, 1, NULL, sizeof(s_scenario_scenery))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_scenery_block, "scenario_scenery_block", MAXIMUM_SCENERY_DATUMS_PER_SCENARIO, scenario_scenery_field_sets, scenery_placement_postprocess, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_equipment_flags_definition, NUMBER_OF_SCENARIO_EQUIPMENT_FLAGS)
{
	"initially at rest (doesn't fall)",
	"obsolete",
	"does accelerate (moves due to explosions)"
};

static TAG_REFERENCE_DEFINITION(scenario_equipment_palette_reference, EQUIPMENT_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_equipment_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_equipment_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_equipment_datum_struct, 'seqt', "", sizeof(s_scenario_equipment_datum))
{
	{ _field_long_flags, "equipment flags", &scenario_equipment_flags_definition },
	FIELD_TERMINATOR
};

tag_field scenario_equipment_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_equipment_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_TERMINATOR
};

tag_field scenario_equipment_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_equipment_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "equipment data", &scenario_equipment_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_equipment_field_sets[] =
{
	TAG_FIELD_SET(scenario_equipment_fields_v1, 0, c_scenario_equipment_translator::load_old_type, sizeof(s_old_scenario_equipment_datum)),
	TAG_FIELD_SET(scenario_equipment_fields_v2, 1, NULL, sizeof(s_scenario_equipment))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_equipment_block, "scenario_equipment_block", MAXIMUM_EQUIPMENT_DATUMS_PER_SCENARIO, scenario_equipment_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_weapon_flags_definition, k_scenario_weapon_flags_count)
{
	"initially at rest (doesn't fall)",
	"obsolete",
	"does accelerate (moves due to explosions)"
};

static TAG_REFERENCE_DEFINITION(scenario_weapon_palette_reference, WEAPON_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_weapon_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_weapon_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_weapon_datum_struct, 'swpt', "", sizeof(s_scenario_weapon_datum))
{
	{ _field_short_integer, "rounds left" },
	{ _field_short_integer, "rounds loaded" },
	{ _field_long_flags, "flags", &scenario_weapon_flags_definition },
	FIELD_TERMINATOR
};

tag_field scenario_weapon_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_weapon_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_short_integer, "rounds left" },
	{ _field_short_integer, "rounds loaded" },
	{ _field_word_flags, "flags", &scenario_weapon_flags_definition },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

tag_field scenario_weapon_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_weapon_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "weapon data", &scenario_weapon_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_weapon_field_sets[] =
{
	TAG_FIELD_SET(scenario_weapon_fields_v1, 0, c_scenario_weapon_translator::load_old_type, sizeof(s_old_scenario_weapon_datum)),
	TAG_FIELD_SET(scenario_weapon_fields_v2, 1, NULL, sizeof(s_scenario_weapon))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_weapon_block, "scenario_weapon_block", MAXIMUM_WEAPON_DATUMS_PER_SCENARIO, scenario_weapon_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_unit_flags_definition, NUMBER_OF_OLD_SCENARIO_UNIT_FLAGS)
{
	"dead"
};

TAG_STRUCT(old_scenario_unit_struct, 'sust', "", sizeof(s_old_scenario_unit_datum))
{
	{ _field_real, "body vitality:[0,1]" },
	{ _field_long_flags, "flags", &scenario_unit_flags_definition },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_unit_struct, 'sunt', "", sizeof(s_scenario_unit_datum))
{
	{ _field_real, "body vitality:[0,1]" },
	{ _field_long_flags, "flags", &scenario_unit_flags_definition },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_biped_palette_reference, BIPED_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_biped_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_biped_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

tag_field scenario_biped_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_biped_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_struct, "unit data", &old_scenario_unit_struct },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

tag_field scenario_biped_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_biped_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "unit data", &scenario_unit_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_biped_field_sets[] =
{
	TAG_FIELD_SET(scenario_biped_fields_v1, 0, c_scenario_biped_translator::load_old_type, sizeof(s_old_scenario_biped_datum)),
	TAG_FIELD_SET(scenario_biped_fields_v2, 1, NULL, sizeof(s_scenario_biped))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_biped_block, "scenario_biped_block", MAXIMUM_BIPED_DATUMS_PER_SCENARIO, scenario_biped_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_vehicle_palette_reference, VEHICLE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_vehicle_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_vehicle_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

tag_field scenario_vehicle_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_vehicle_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_struct, "unit data", &old_scenario_unit_struct },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

tag_field scenario_vehicle_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_vehicle_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "unit data", &scenario_unit_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_vehicle_field_sets[] =
{
	TAG_FIELD_SET(scenario_vehicle_fields_v1, 0, c_scenario_vehicle_translator::load_old_type, sizeof(s_old_scenario_vehicle_datum)),
	TAG_FIELD_SET(scenario_vehicle_fields_v2, 1, NULL, sizeof(s_scenario_vehicle))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_vehicle_block, "scenario_vehicle_block", MAXIMUM_VEHICLE_DATUMS_PER_SCENARIO, scenario_vehicle_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_device_group_flags_definition, NUMBER_OF_SCENARIO_DEVICE_GROUP_FLAGS)
{
	"can change only once"
};

GLOBAL_TAG_BLOCK(device_group_block, MAXIMUM_DEVICE_GROUPS_PER_SCENARIO, sizeof(scenario_device_group), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real, "initial value:[0,1]" },
	{ _field_long_flags, "flags", &scenario_device_group_flags_definition },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_device_flags_definition, NUMBER_OF_SCENARIO_DEVICE_DATUM_FLAGS)
{
	"initially open (1.0)",
	"initially off (0.0)",
	"can change only once",
	"position reversed",
	"not usable from any side"
};

TAG_STRUCT(old_scenario_device_struct, 'sdst', "", sizeof(s_scenario_device_datum))
{
	{ _field_short_block_index, "power group", &device_group_block },
	{ _field_short_block_index, "position group", &device_group_block },
	{ _field_long_flags, "flags", &scenario_device_flags_definition },
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_device_struct, 'sdvt', "", sizeof(s_scenario_device_datum))
{
	{ _field_short_block_index, "power group", &device_group_block },
	{ _field_short_block_index, "position group", &device_group_block },
	{ _field_long_flags, "flags", &scenario_device_flags_definition },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_machine_flags_definition, NUMBER_OF_SCENARIO_MACHINE_FLAGS)
{
	"does not operate automatically",
	"one-sided",
	"never appears locked",
	"opened by melee attack"
};

static TAG_REFERENCE_DEFINITION(scenario_machine_palette_reference, MACHINE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_machine_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_machine_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_machine_struct, 'smht', "", sizeof(s_scenario_machine_datum))
{
	{ _field_long_flags, "flags", &scenario_machine_flags_definition },
	FIELD_TERMINATOR
};

tag_field scenario_machine_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_machine_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_long_flags, "flags", &scenario_machine_flags_definition },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

tag_field scenario_machine_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_machine_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "machine data", &scenario_machine_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_machine_field_sets[] =
{
	TAG_FIELD_SET(scenario_machine_fields_v1, 0, c_scenario_machine_translator::load_old_type, sizeof(s_old_scenario_machine_datum)),
	TAG_FIELD_SET(scenario_machine_fields_v2, 1, NULL, sizeof(s_scenario_machine))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_machine_block, "scenario_machine_block", MAXIMUM_MACHINE_DATUMS_PER_SCENARIO, scenario_machine_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_control_flags_definition, NUMBER_OF_SCENARIO_CONTROL_DATUM_FLAGS)
{
	"usable from both sides"
};

static TAG_REFERENCE_DEFINITION(scenario_control_palette_reference, CONTROL_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_control_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_control_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_control_struct, 'sctt', "", sizeof(s_scenario_control_datum))
{
	{ _field_long_flags, "flags", &scenario_control_flags_definition },
	{ _field_short_integer, "*DON'T TOUCH THIS", NULL, 'ugh@' },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

tag_field scenario_control_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_control_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_long_flags, "flags", &scenario_control_flags_definition },
	{ _field_short_integer, "*DON'T TOUCH THIS" },
	FIELD_CUSTOM('ugh@'),
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

tag_field scenario_control_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_control_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "control data", &scenario_control_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_control_field_sets[] =
{
	TAG_FIELD_SET(scenario_control_fields_v1, 0, c_scenario_control_translator::load_old_type, sizeof(s_old_scenario_control_datum)),
	TAG_FIELD_SET(scenario_control_fields_v2, 1, NULL, sizeof(s_scenario_control))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_control_block, "scenario_control_block", MAXIMUM_CONTROL_DATUMS_PER_SCENARIO, scenario_control_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_light_fixture_palette_reference, LIGHT_FIXTURE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_light_fixture_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_light_fixture_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_light_fixture_struct, 'slft', "", sizeof(s_scenario_light_fixture_datum))
{
	{ _field_real_rgb_color, "color" },
	{ _field_real, "intensity" },
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_TERMINATOR
};

tag_field scenario_light_fixture_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_light_fixture_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_real_rgb_color, "color" },
	{ _field_real, "intensity" },
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

tag_field scenario_light_fixture_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_light_fixture_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "light_fixture data", &scenario_light_fixture_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_light_fixture_field_sets[] =
{
	TAG_FIELD_SET(scenario_light_fixture_fields_v1, 0, c_scenario_light_fixture_translator::load_old_type, sizeof(s_old_scenario_light_fixture_datum)),
	TAG_FIELD_SET(scenario_light_fixture_fields_v2, 1, NULL, sizeof(s_scenario_light_fixture))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_light_fixture_block, "scenario_light_fixture_block", MAXIMUM_LIGHT_FIXTURE_DATUMS_PER_SCENARIO, scenario_light_fixture_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_sound_scenery_palette_reference, SOUND_SCENERY_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_sound_scenery_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_sound_scenery_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

tag_field scenario_sound_scenery_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_sound_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	FIELD_TERMINATOR
};

tag_field scenario_sound_scenery_fields_v2[] =
{
	{ _field_short_block_index, "type", &scenario_sound_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_sound_scenery_field_sets[] =
{
	TAG_FIELD_SET(scenario_sound_scenery_fields_v1, 0, c_scenario_sound_scenery_translator::load_old_type, sizeof(s_old_scenario_sound_scenery_datum)),
	TAG_FIELD_SET(scenario_sound_scenery_fields_v2, 1, NULL, sizeof(s_scenario_object))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_sound_scenery_block, "scenario_sound_scenery_block", MAXIMUM_SOUND_SCENERY_DATUMS_PER_SCENARIO, scenario_sound_scenery_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

GLOBAL_TAG_FLAGS(scenario_light_flags_definition, NUMBER_OF_SCENARIO_LIGHT_FLAGS)
{
	"custom geometry",
	"unused"
};

GLOBAL_TAG_FLAGS(scenario_light_lightmap_flags_definition, NUMBER_OF_SCENARIO_LIGHT_LIGHTMAP_FLAGS)
{
	"unused"
};

GLOBAL_TAG_ENUM(scenario_light_lightmap_type_enum_definition, k_number_of_scenario_light_lightmap_types)
{
	"use light tag setting",
	"dynamic only",
	"dynamic with lightmaps",
	"lightmaps only"
};

static TAG_REFERENCE_DEFINITION(scenario_light_palette_reference, LIGHT_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_light_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_light_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_light_struct, 'slit', "", sizeof(s_scenario_light_datum))
{
	{ _field_enum, "type", &light_type_enum_definition },
	{ _field_word_flags, "flags", &scenario_light_flags_definition },
	{ _field_enum, "lightmap type", &scenario_light_lightmap_type_enum_definition },
	{ _field_word_flags, "lightmap flags", &scenario_light_lightmap_flags_definition },
	FIELD_PAD(124),
	{ _field_real_point3d, "target point*" },
	{ _field_real, "width:world units*" },
	{ _field_real, "height scale:world units*" },
	{ _field_angle, "field of view:degrees*" },
	FIELD_PAD(4),
	{ _field_real, "falloff distance:world units*" },
	{ _field_real, "cutoff distance:world units (from far plane)*" },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

tag_field scenario_light_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_light_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &scenario_environment_object_block },
	{ _field_enum, "type", &light_type_enum_definition },
	{ _field_word_flags, "flags", &scenario_light_flags_definition },
	{ _field_enum, "lightmap type", &scenario_light_lightmap_type_enum_definition },
	{ _field_word_flags, "lightmap flags", &scenario_light_lightmap_flags_definition },
	FIELD_PAD(124),
	{ _field_real_point3d, "target point*" },
	{ _field_real, "width:world units*" },
	{ _field_real, "height scale:world units*" },
	{ _field_angle, "field of view:degrees*" },
	FIELD_PAD(4),
	{ _field_real, "falloff distance:world units*" },
	{ _field_real, "cutoff distance:world units (from far plane)*" },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

tag_field scenario_light_fields_v2[] =
{
	FIELD_EXPLANATION("~controls", "some descriptive text will go here... eventually"),
	FIELD_CUSTOM('lflg'),
	FIELD_CUSTOM('allg'),
	{ _field_short_block_index, "type", &scenario_light_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "light data", &scenario_light_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_light_field_sets[] =
{
	TAG_FIELD_SET(scenario_light_fields_v1, 0, c_scenario_light_translator::load_old_type, sizeof(s_old_scenario_light)),
	TAG_FIELD_SET(scenario_light_fields_v2, 1, NULL, sizeof(s_scenario_light))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_light_block, "scenario_light_block", MAXIMUM_LIGHTS_PER_SCENARIO, scenario_light_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

/* ---------- code */

static bool scenery_placement_postprocess(long tag_index, s_scenario_scenery *scenery, bool for_editing)
{
	if (TEST_FLAG(scenery->scenery.pathfinding_flags, _scenario_scenery_create_pathfinding_data_bit))
	{
		scenery->scenery.pathfinding_policy = _scenario_scenery_pathfinding_static;
	}

	scenery->scenery.pathfinding_flags = 0;
	scenery->scenery.object_index = NONE;

	return true;
}

static char *scenario_object_format_proc(long tag_index, tag_block *block, long element_index, char *string)
{
	s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element(block, element_index);
	char const *name;
	short length;

	if (scenario_object->header.name_index != NONE && tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		scenario *scenario = scenario_get(tag_index);

		if (scenario_object->header.name_index < scenario->object_names.count)
		{
			name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, scenario_object->header.name_index, scenario_object_name)->name;
		}
		else
		{
			name = "<invalid name>";
		}
	}
	else
	{
		name = "";
	}

	length = sprintf(string, "%s ", name);

	if (scenario_object->header.palette_entry_index != NONE)
	{
		c_tag_field_scanner scanner(block->definition->current_field_set->field_ptr, scenario_object);

		scanner.add_scan_type(_field_short_block_index);
		scanner.add_scan_type(_field_short_block_index_custom_search);
		scanner.add_scan_type(_field_long_block_index);
		scanner.add_scan_type(_field_long_block_index_custom_search);

		while (scanner.next())
		{
			if (scanner.address() == scenario_object)
			{
				break;
			}
		}

		if (scanner.address() == scenario_object)
		{
			tag_block *palette = tag_block_index_resolve(tag_index, scanner.field(), scenario_object, &scenario_object);

			if (scenario_object->header.palette_entry_index < palette->count)
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);

				name = strrchr(palette_entry->reference.name, '\\');
				name = name ? name + 1 : palette_entry->reference.name;
			}
			else
			{
				name = "BAD";
			}
		}
		else
		{
			name = "<unknown>";
		}
	}
	else
	{
		name = "NONE";
	}

	sprintf(string + length, name);

	return string;
}

DEFINE_SCENARIO_OBJECT_COPY(s_scenario_scenery, s_old_scenario_scenery_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_equipment, s_old_scenario_equipment_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_weapon, s_old_scenario_weapon_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_biped, s_old_scenario_biped_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_vehicle, s_old_scenario_vehicle_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_machine, s_old_scenario_machine_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_control, s_old_scenario_control_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_light_fixture, s_old_scenario_light_fixture_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_object, s_old_scenario_sound_scenery_datum)
DEFINE_SCENARIO_OBJECT_COPY(s_scenario_light, s_old_scenario_light)

DEFINE_SCENARIO_OBJECT_WITH_PERMUTATION_COPY(s_scenario_scenery, s_old_scenario_scenery_datum)
DEFINE_SCENARIO_OBJECT_WITH_PERMUTATION_COPY(s_scenario_weapon, s_old_scenario_weapon_datum)
DEFINE_SCENARIO_OBJECT_WITH_PERMUTATION_COPY(s_scenario_biped, s_old_scenario_biped_datum)
DEFINE_SCENARIO_OBJECT_WITH_PERMUTATION_COPY(s_scenario_vehicle, s_old_scenario_vehicle_datum)

DEFINE_SCENARIO_UNIT_COPY(s_scenario_biped, s_old_scenario_biped_datum)
DEFINE_SCENARIO_UNIT_COPY(s_scenario_vehicle, s_old_scenario_vehicle_datum)

DEFINE_SCENARIO_DEVICE_COPY(s_scenario_machine, s_old_scenario_machine_datum)
DEFINE_SCENARIO_DEVICE_COPY(s_scenario_control, s_old_scenario_control_datum)
DEFINE_SCENARIO_DEVICE_COPY(s_scenario_light_fixture, s_old_scenario_light_fixture_datum)
